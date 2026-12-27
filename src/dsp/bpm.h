// Tempo detection from the rhythm of a selection. Returns 0 if it can't tell.
#pragma once
#include <cstddef>
double findBpm(const float* stereo, size_t frames, int rate);
