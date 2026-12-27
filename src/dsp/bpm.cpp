// Onsets (jumps in loudness) are compared with themselves at every beat length from 60 to 200 BPM.
// A tightly cut loop is also a whole number of beats long, so matching lengths are preferred.
#include "dsp/bpm.h"
#include <algorithm>
#include <cmath>
#include <vector>

double findBpm(const float* a, size_t frames, int rate) {
    const size_t hop = 256;
    size_t n = frames / hop;
    double fps = (double)rate / hop;
    if (n < fps * 1.5) return 0;                               // too short to have a tempo
    std::vector<double> on(n, 0);
    double prevLow = 0, prevHigh = 0, low = 0, k = 1 - std::exp(-2 * M_PI * 200 / rate);
    for (size_t f = 0; f < n; f++) {
        double el = 0, eh = 0;
        for (size_t i = f * hop; i < (f + 1) * hop; i++) {
            double x = 0.5 * (a[2 * i] + a[2 * i + 1]);
            low += k * (x - low);
            el += low * low; eh += (x - low) * (x - low);
        }
        double l = std::log(1e-6 + el), h = std::log(1e-6 + eh);
        if (f) on[f] = std::max(0.0, l - prevLow) + std::max(0.0, h - prevHigh);
        prevLow = l; prevHigh = h;
    }
    double mean = 0; for (double v : on) mean += v; mean /= n;
    for (double& v : on) v -= mean;
    auto corr = [&](double bpm) {                               // at one and two beats' distance
        double sum = 0;
        for (int mult : {1, 2, 4}) {
            double lag = 60.0 / bpm * fps * mult;
            size_t l = (size_t)lag; double fr = lag - l, c = 0;
            if (l + 2 >= n) continue;
            for (size_t i = 0; i + l + 1 < n; i++) c += on[i] * (on[i + l] * (1 - fr) + on[i + l + 1] * fr);
            sum += c / (n - l - 1);
        }
        return sum;
    };
    auto weight = [](double bpm) { double d = std::log2(bpm / 105.0); return std::exp(-0.5 * d * d / 0.5); };
    double best = 0, bestScore = 0;
    for (double b = 60; b <= 200; b += 0.25) { double s = corr(b) * weight(b); if (s > bestScore) { bestScore = s; best = b; } }
    if (!best) return 0;
    double secs = (double)frames / rate, snapped = 0, snappedScore = 0;
    for (int beats = 2; beats <= 128; beats++) {               // tempos that make the loop a whole number of beats
        double b = beats * 60.0 / secs;
        if (std::fabs(b - best) / best > 0.025) continue;
        double s = corr(b) * weight(b) * (beats % 4 == 0 ? 1.15 : 1.0);
        if (s > snappedScore) { snappedScore = s; snapped = b; }
    }
    return snappedScore > bestScore * 0.6 ? snapped : best;
}
