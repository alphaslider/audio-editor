#include "dsp/eq.h"
#include <algorithm>
#include <cmath>
#include <complex>

// Band 0 is a low shelf, bands 1-3 are peaks, band 4 is a high shelf. Each band is (freq, dB, Q).
void eqDesign(EqRunner& r, const float* v, int rate) {
    for (int k = 0; k < EQ_BANDS; k++) {
        double f = std::clamp((double)v[k * 3], 10.0, rate * 0.45), dB = v[k * 3 + 1], q = std::max(0.05, (double)v[k * 3 + 2]);
        double A = std::pow(10.0, dB / 40), w = 2 * M_PI * f / rate, cw = std::cos(w), sw = std::sin(w);
        double alpha = sw / (2 * q), b0, b1, b2, a0, a1, a2;
        if (k == 0) {
            double sa = 2 * std::sqrt(A) * alpha;
            b0 = A * ((A + 1) - (A - 1) * cw + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sa);
            a0 = (A + 1) + (A - 1) * cw + sa; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sa;
        } else if (k == EQ_BANDS - 1) {
            double sa = 2 * std::sqrt(A) * alpha;
            b0 = A * ((A + 1) + (A - 1) * cw + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sa);
            a0 = (A + 1) - (A - 1) * cw + sa; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sa;
        } else {
            b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
            a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A;
        }
        r.b0[k] = b0 / a0; r.b1[k] = b1 / a0; r.b2[k] = b2 / a0; r.a1[k] = a1 / a0; r.a2[k] = a2 / a0;
    }
}

void eqRun(EqRunner& r, float* buf, size_t frames) {
    for (int k = 0; k < EQ_BANDS; k++)                       // the bands run in series, one after another
        for (int ch = 0; ch < 2; ch++) {
            double z1 = r.z1[k][ch], z2 = r.z2[k][ch];
            for (size_t i = 0; i < frames; i++) {
                double x = buf[i * 2 + ch];
                double y = r.b0[k] * x + z1;
                z1 = r.b1[k] * x - r.a1[k] * y + z2;
                z2 = r.b2[k] * x - r.a2[k] * y;
                buf[i * 2 + ch] = (float)y;
            }
            r.z1[k][ch] = z1; r.z2[k][ch] = z2;
        }
}

void eqResetState(EqRunner& r) {
    for (int k = 0; k < EQ_BANDS; k++) for (int ch = 0; ch < 2; ch++) r.z1[k][ch] = r.z2[k][ch] = 0;
}

bool eqIsFlat(const float* v) {
    for (int k = 0; k < EQ_BANDS; k++) if (std::fabs(v[k * 3 + 1]) > 1e-6f) return false;
    return true;
}

double eqResponseDb(const float* v, double hz, int rate) {
    EqRunner r; eqDesign(r, v, rate);
    double w = 2 * M_PI * hz / rate, total = 0;
    for (int k = 0; k < EQ_BANDS; k++) {
        std::complex<double> z1 = std::polar(1.0, -w), z2 = std::polar(1.0, -2 * w);
        std::complex<double> num = r.b0[k] + r.b1[k] * z1 + r.b2[k] * z2;
        std::complex<double> den = 1.0 + r.a1[k] * z1 + r.a2[k] * z2;
        total += 20 * std::log10(std::max(std::abs(num) / std::abs(den), 1e-9));
    }
    return total;
}
