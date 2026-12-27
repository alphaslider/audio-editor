// Metronome: heard only, mixed in after everything else, never recorded or exported.
#include "app.h"

std::atomic<int> clickMode{0};                // what the audio thread should do (copied from the setting)
std::atomic<double> clickBeat{24000};         // frames per beat
std::atomic<float> clickGain{0.5f};
std::atomic<size_t> countLeft{0};             // count-in frames still to play before the timeline moves
static size_t countTotal = 0;

static void addClicks(float* out, size_t n, size_t pos) {
    double beat = clickBeat;
    float gain = clickGain;
    for (size_t i = 0; i < n; i++) {
        double at = (double)(pos + i), in = std::fmod(at, beat);
        if (in >= 1500) continue;
        bool first = (long long)(at / beat + 1e-6) % 4 == 0;
        float s = (float)(std::sin(2 * M_PI * (first ? 1600 : 1000) * in / SR) * std::exp(-in / 300)) * gain;
        out[i * 2] = std::clamp(out[i * 2] + s, -1.0f, 1.0f);
        out[i * 2 + 1] = std::clamp(out[i * 2 + 1] + s, -1.0f, 1.0f);
    }
}

// Plays as much of the count-in as fits; returns how many frames of this block it used
size_t countInBlock(float* out, size_t want) {
    size_t left = countLeft;
    if (!left) return 0;
    size_t n = std::min(want, left);
    addClicks(out, n, countTotal - left);
    countLeft = left - n;
    return n;
}

void songClicks(float* out, size_t n, size_t at) { if (clickMode == 1) addClicks(out, n, at); }

void updateClick() {
    clickMode = metroMode;
    clickBeat = 60.0 / std::max(20.0f, bpm) * SR;
    clickGain = metroVol;
}

// One bar of clicks. Returns its length in frames.
size_t startCountIn() {
    updateClick();
    countTotal = (size_t)(clickBeat * 4);
    return countTotal;
}
