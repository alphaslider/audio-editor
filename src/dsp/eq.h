// Parametric EQ: a low shelf, three peaking bands and a high shelf (RBJ cookbook biquads).
// Settings are 15 values: frequency Hz, gain dB and Q for each band, in that order.
#pragma once
#include <cstddef>

constexpr int EQ_BANDS = 5, EQ_PARAMS = 15;

struct EqSettings {
    bool on = false;
    float v[EQ_PARAMS] = {80, 0, 0.7f, 400, 0, 1, 1000, 0, 1, 3000, 0, 1, 10000, 0, 0.7f};
};

// Coefficients and filter memory for one EQ chain. The memory carries across blocks so playback is smooth.
struct EqRunner {
    double b0[EQ_BANDS] = {1, 1, 1, 1, 1}, b1[EQ_BANDS] = {}, b2[EQ_BANDS] = {}, a1[EQ_BANDS] = {}, a2[EQ_BANDS] = {};
    double z1[EQ_BANDS][2] = {}, z2[EQ_BANDS][2] = {};
};

void eqDesign(EqRunner& r, const float* v, int rate);    // sets coefficients, keeps the memory
void eqRun(EqRunner& r, float* buf, size_t frames);      // interleaved stereo, in place
void eqResetState(EqRunner& r);                          // clears the memory (on play start)
bool eqIsFlat(const float* v);                           // every gain is zero: nothing to do
double eqResponseDb(const float* v, double hz, int rate); // gain at one frequency, for the curve
