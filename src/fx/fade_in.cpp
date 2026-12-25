#include "effect.h"

static void run(std::vector<float>& a, int, const float*) {
    size_t n = a.size() / 2;
    for (size_t i = 0; i < n; i++) { a[i * 2] *= (float)i / n; a[i * 2 + 1] *= (float)i / n; }
}
static RegisterEffect reg({"Fade In", {}, run});
