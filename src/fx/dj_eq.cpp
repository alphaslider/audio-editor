// 3 band DJ EQ: low, mid and high, split at 250 Hz and 2.5 kHz with Linkwitz-Riley crossovers,
// so all three at 0 dB add back to a flat response. Fully down kills the band.
#include "effect.h"

namespace {
struct Biquad {
    double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    double run(double x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};
// Butterworth low or high pass; two in series make one Linkwitz-Riley slope
struct Slope {
    Biquad a, b;
    Slope(double hz, int rate, bool high) {
        double w = 6.283185307179586 * hz / rate, cw = std::cos(w), alpha = std::sin(w) / (2 * 0.70710678);
        double k = high ? (1 + cw) / 2 : (1 - cw) / 2, a0 = 1 + alpha;
        a = {k / a0, (high ? -2 * k : 2 * k) / a0, k / a0, -2 * cw / a0, (1 - alpha) / a0};
        b = a;
    }
    double run(double x) { return b.run(a.run(x)); }
};
}

static void run(std::vector<float>& audio, int rate, const float* v) {
    double g[3];
    for (int i = 0; i < 3; i++) g[i] = v[i] <= -59.5f ? 0.0 : std::pow(10.0, v[i] / 20.0);
    double lo = 250, hi = std::min(2500.0, rate * 0.4);
    for (int ch = 0; ch < 2; ch++) {
        Slope low(lo, rate, false), rest(lo, rate, true), mid(hi, rate, false), top(hi, rate, true);
        Slope lowA(hi, rate, false), lowB(hi, rate, true);       // gives the low band the same phase as the others
        for (size_t i = ch; i < audio.size(); i += 2) {
            double x = audio[i], l = low.run(x), r = rest.run(x);
            l = lowA.run(l) + lowB.run(l);
            audio[i] = (float)(g[0] * l + g[1] * mid.run(r) + g[2] * top.run(r));
        }
    }
}
static RegisterEffect reg({"3 Band DJ EQ", {{"Low dB", -60, 6, 0}, {"Mid dB", -60, 6, 0}, {"High dB", -60, 6, 0}}, run});
