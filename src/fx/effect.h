// An effect is a name, up to MAX_PARAMS knobs, and a function that changes stereo audio in place.
// To add one, drop a .cpp file in src/fx/ that registers itself. Nothing else needs editing.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

constexpr int MAX_PARAMS = 16;
struct Param { const char* name; float min, max, def; };

struct Effect {
    const char* name;
    std::vector<Param> params;                                                   // up to MAX_PARAMS
    void (*process)(std::vector<float>& audio, int rate, const float* values);   // interleaved L R
    size_t (*tail)(int rate, const float* values) = nullptr;                     // frames a reverb rings on for
    bool (*loadFile)(const char* path) = nullptr;                                // optional, e.g. impulse responses
    const char* (*info)() = nullptr;                                             // optional status line in the popup
};

std::vector<Effect>& effects();
struct RegisterEffect { RegisterEffect(Effect e); };
