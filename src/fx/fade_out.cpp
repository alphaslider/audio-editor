#include "effect.h"

static void run(std::vector<float>& a, int, const float*) {
    size_t n = a.size() / 2;
    for (size_t i = 0; i < n; i++) { float g = (float)(n - 1 - i) / n; a[i * 2] *= g; a[i * 2 + 1] *= g; }
}
static RegisterEffect reg({"Fade Out", {}, run});
