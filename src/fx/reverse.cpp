#include "effect.h"

static void run(std::vector<float>& a, int, const float*) {
    size_t n = a.size() / 2;
    for (size_t i = 0; i < n / 2; i++) {
        std::swap(a[i * 2], a[(n - 1 - i) * 2]);
        std::swap(a[i * 2 + 1], a[(n - 1 - i) * 2 + 1]);
    }
}
static RegisterEffect reg({"Reverse", {}, run});
