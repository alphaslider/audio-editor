// Recording format (chosen in the New Recording dialog) and the sample conversions behind it.
#include "app.h"

RecFormat recFormat;

// Rounds every sample to the nearest level of an n-bit integer, so low bit depths sound like low bit depths.
// 32-bit float is kept as it is.
void quantize(std::vector<float>& s, int bits) {
    if (bits >= 32 || bits < 2) return;
    double levels = (double)(1 << (bits - 1));
    for (float& v : s) {
        double q = std::round(std::clamp((double)v, -1.0, 1.0) * levels) / levels;
        v = (float)std::clamp(q, -1.0, 1.0 - 1.0 / levels);
    }
}

// Converts an interleaved stereo take to the session rate, so every clip plays at the same speed.
// Consumes the input.
std::shared_ptr<std::vector<float>> toSessionRate(std::vector<float>& in, int from) {
    if (from == SR) return std::make_shared<std::vector<float>>(std::move(in));
    Buffer out = convert(in.data(), in.size() * sizeof(float), AUDIO_F32SYS, 2, from, SR);
    in.clear();
    return std::make_shared<std::vector<float>>(*out);
}
