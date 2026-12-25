// VCA compressor: feed-forward, stereo-linked, soft knee, with attack and release smoothing.
// Built to the character of classic VCA dynamics units. It does not copy any product's circuit.
#include "effect.h"

static void run(std::vector<float>& a, int rate, const float* v) {
    float thr = v[0], ratio = v[1], knee = v[4];
    float attack = std::exp(-1.0f / (v[2] * 0.001f * rate));
    float release = std::exp(-1.0f / (v[3] * 0.001f * rate));
    float makeup = std::pow(10.0f, v[5] / 20.0f);
    float gain = 0;                                          // smoothed gain reduction in dB, never above 0
    for (size_t i = 0; i + 1 < a.size(); i += 2) {
        float level = std::max(std::fabs(a[i]), std::fabs(a[i + 1]));
        float over = 20.0f * std::log10(std::max(level, 1e-6f)) - thr;
        float target;
        if (knee > 0 && 2 * over > -knee && 2 * over < knee) {
            float x = over + knee / 2;                       // inside the soft knee
            target = (1 / ratio - 1) * x * x / (2 * knee);
        } else {
            target = over > 0 ? over * (1 / ratio - 1) : 0;
        }
        float c = target < gain ? attack : release;          // more reduction uses the fast attack
        gain = c * gain + (1 - c) * target;
        float g = std::pow(10.0f, gain / 20.0f) * makeup;
        a[i] *= g; a[i + 1] *= g;
    }
}
static RegisterEffect reg({"Compressor (VCA)",
    {{"Threshold dB", -60, 0, -18}, {"Ratio", 1, 20, 4}, {"Attack ms", 0.1f, 100, 5},
     {"Release ms", 10, 1000, 120}, {"Knee dB", 0, 12, 6}, {"Makeup dB", 0, 24, 6}}, run});
