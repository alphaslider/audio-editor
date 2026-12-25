#include "effect.h"

static void run(std::vector<float>& a, int, const float* v) {
    float norm = std::tanh(v[0]);
    for (float& s : a) s = std::tanh(s * v[0]) / norm;
}
static RegisterEffect reg({"Drive", {{"amount", 1, 20, 4}}, run});
