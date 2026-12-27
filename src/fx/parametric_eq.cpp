// Parametric EQ for the wave editor. Its values are the same 15 settings the multitrack EQ window uses,
// so a preset saved from one works in the other.
#include "effect.h"
#include "dsp/eq.h"

static void run(std::vector<float>& a, int rate, const float* v) {
    EqRunner r;
    eqDesign(r, v, rate);
    eqRun(r, a.data(), a.size() / 2);
}

static RegisterEffect reg({"Parametric EQ", {
    {"Low Hz", 20, 400, 80},       {"Low dB", -18, 18, 0},   {"Low Q", 0.1f, 4, 0.7f},
    {"Band 2 Hz", 40, 8000, 400},  {"Band 2 dB", -18, 18, 0}, {"Band 2 Q", 0.1f, 10, 1},
    {"Band 3 Hz", 100, 12000, 1000}, {"Band 3 dB", -18, 18, 0}, {"Band 3 Q", 0.1f, 10, 1},
    {"Band 4 Hz", 500, 16000, 3000}, {"Band 4 dB", -18, 18, 0}, {"Band 4 Q", 0.1f, 10, 1},
    {"High Hz", 2000, 20000, 10000}, {"High dB", -18, 18, 0}, {"High Q", 0.1f, 4, 0.7f}}, run});
