#include "effect.h"

static void run(std::vector<float>& a, int rate, const float* v) {
    size_t gap = (size_t)(v[0] * rate / 1000) * 2;
    if (!gap) return;
    std::vector<float> wet(a.size(), 0.0f);
    for (size_t i = gap; i < a.size(); i++) wet[i] = a[i - gap] + wet[i - gap] * v[1];
    for (size_t i = 0; i < a.size(); i++) a[i] += wet[i] * v[2];
}
static RegisterEffect reg({"Delay", {{"ms", 20, 1000, 250}, {"feedback", 0, 0.9f, 0.4f}, {"mix", 0, 1, 0.4f}}, run});
