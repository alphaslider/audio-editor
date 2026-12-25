// Algorithmic reverb: a Freeverb-style network of comb and all-pass filters, with seven room presets.
#include "effect.h"

namespace {
struct Room { float size, damp, predelayMs; };
const Room ROOMS[7] = {
    {0.70f, 0.50f, 0},    // Small Room
    {0.82f, 0.40f, 12},   // Large Room
    {0.88f, 0.30f, 25},   // Hall
    {0.94f, 0.20f, 40},   // Cathedral
    {0.75f, 0.10f, 4},    // Plate
    {0.80f, 0.45f, 15},   // Chamber
    {0.96f, 0.60f, 60}};  // Ambient Wash
const int COMB_TAPS[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};   // at 44.1 kHz
const int ALLPASS_TAPS[4] = {556, 441, 341, 225};
struct Comb { std::vector<float> buf; size_t idx = 0; float store = 0; };
struct Allpass { std::vector<float> buf; size_t idx = 0; };

void render(std::vector<float>& a, int rate, const Room& r, float mix, float decayTrim) {
    std::vector<float> dry(a);                       // read the original input, write the output
    float scale = rate / 44100.0f;
    float size = std::clamp(r.size + decayTrim * 0.5f, 0.0f, 0.985f);
    size_t n = dry.size() / 2, pre = (size_t)(r.predelayMs * rate / 1000.0f);
    for (int ch = 0; ch < 2; ch++) {
        float spread = ch * 23 * scale;              // the right side is slightly longer, for width
        std::vector<Comb> combs(8);
        for (int k = 0; k < 8; k++) combs[k].buf.assign((size_t)(COMB_TAPS[k] * scale + spread) + 1, 0.0f);
        std::vector<Allpass> aps(4);
        for (int k = 0; k < 4; k++) aps[k].buf.assign((size_t)(ALLPASS_TAPS[k] * scale + spread) + 1, 0.0f);
        for (size_t i = 0; i < n; i++) {
            float x = i >= pre ? dry[(i - pre) * 2 + ch] : 0.0f;
            float in = x * 0.015f, sum = 0;
            for (auto& c : combs) {
                float y = c.buf[c.idx];
                c.store = y * (1 - r.damp) + c.store * r.damp;     // damping: darker tails
                c.buf[c.idx] = in + c.store * size;
                if (++c.idx >= c.buf.size()) c.idx = 0;
                sum += y;
            }
            float out = sum;
            for (auto& ap : aps) {
                float bo = ap.buf[ap.idx];
                ap.buf[ap.idx] = out + bo * 0.5f;
                if (++ap.idx >= ap.buf.size()) ap.idx = 0;
                out = bo - out;
            }
            a[i * 2 + ch] = dry[i * 2 + ch] * (1 - mix) + out * 3.0f * mix;
        }
    }
}

template <int K> void run(std::vector<float>& a, int rate, const float* v) { render(a, rate, ROOMS[K], v[0], v[1]); }
template <int K> size_t tailOf(int rate, const float*) { return (size_t)(rate * (2 + 4 * ROOMS[K].size)); }
}  // namespace

static RegisterEffect r0({"Reverb - Small Room",   {{"Mix", 0, 1, 0.35f}, {"Decay", -0.2f, 0.1f, 0}}, &run<0>, &tailOf<0>});
static RegisterEffect r1({"Reverb - Large Room",   {{"Mix", 0, 1, 0.35f}, {"Decay", -0.2f, 0.1f, 0}}, &run<1>, &tailOf<1>});
static RegisterEffect r2({"Reverb - Hall",         {{"Mix", 0, 1, 0.35f}, {"Decay", -0.2f, 0.1f, 0}}, &run<2>, &tailOf<2>});
static RegisterEffect r3({"Reverb - Cathedral",    {{"Mix", 0, 1, 0.35f}, {"Decay", -0.2f, 0.1f, 0}}, &run<3>, &tailOf<3>});
static RegisterEffect r4({"Reverb - Plate",        {{"Mix", 0, 1, 0.35f}, {"Decay", -0.2f, 0.1f, 0}}, &run<4>, &tailOf<4>});
static RegisterEffect r5({"Reverb - Chamber",      {{"Mix", 0, 1, 0.35f}, {"Decay", -0.2f, 0.1f, 0}}, &run<5>, &tailOf<5>});
static RegisterEffect r6({"Reverb - Ambient Wash", {{"Mix", 0, 1, 0.35f}, {"Decay", -0.2f, 0.1f, 0}}, &run<6>, &tailOf<6>});
