#include "effect.h"

static void run(std::vector<float>& a, int, const float* v) {
    float peak = 0;
    for (float s : a) peak = std::max(peak, std::fabs(s));
    if (peak <= 0) return;
    float g = std::pow(10.0f, v[0] / 20) / peak;
    for (float& s : a) s *= g;
}
static RegisterEffect reg({"Normalize", {{"peak dB", -12, 0, -1}}, run});
