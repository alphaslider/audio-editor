#include "effect.h"

static void run(std::vector<float>& a, int, const float* v) {
    float g = std::pow(10.0f, v[0] / 20);
    for (float& s : a) s *= g;
}
static RegisterEffect reg({"Gain", {{"dB", -24, 24, 3}}, run});
