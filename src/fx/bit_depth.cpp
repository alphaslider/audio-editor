// Bit depth reducer: rounds each sample to an n-bit level, for lo-fi grit or a deliberate crush.
#include "effect.h"

static void run(std::vector<float>& a, int, const float* v) {
    double levels = (double)(1 << (std::clamp((int)std::lround(v[0]), 2, 24) - 1));
    for (float& s : a) {
        double q = std::clamp(std::round(std::clamp((double)s, -1.0, 1.0) * levels), -levels, levels - 1) / levels;
        s = (float)q;
    }
}
static RegisterEffect reg({"Bit Depth", {{"bits", 2, 16, 8}}, run});
