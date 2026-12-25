#include "effect.h"

static void run(std::vector<float>& a, int rate, const float* v) {
    float k = 1 - std::exp(-6.2831853f * v[0] / rate), y[2] = {0, 0};
    for (size_t i = 0; i < a.size(); i++) a[i] = y[i & 1] += k * (a[i] - y[i & 1]);
}
static RegisterEffect reg({"Low Pass", {{"Hz", 100, 12000, 2000}}, run});
