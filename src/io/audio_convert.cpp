#include "app.h"

// Convert any audio to stereo float at the given rate
Buffer convert(const void* data, size_t bytes, SDL_AudioFormat fmt, int ch, int from, int to) {
    SDL_AudioStream* s = SDL_NewAudioStream(fmt, ch, from, AUDIO_F32SYS, 2, from);
    if (!s) return nullptr;
    SDL_AudioStreamPut(s, data, (int)bytes); SDL_AudioStreamFlush(s);
    auto out = std::make_shared<std::vector<float>>(SDL_AudioStreamAvailable(s) / sizeof(float));
    SDL_AudioStreamGet(s, out->data(), (int)(out->size() * sizeof(float)));
    SDL_FreeAudioStream(s);
    if (from == to || out->empty()) return out;
    // Resample here (cubic), so no samples get lost from the end of a clip
    long n = (long)(out->size() / 2), m = (long)std::llround((double)n * to / from);
    auto res = std::make_shared<std::vector<float>>(m * 2);
    for (long i = 0; i < m; i++) {
        double pos = (double)i * from / to;
        long k = (long)pos; float t = (float)(pos - k);
        for (int c = 0; c < 2; c++) {
            auto at = [&](long x) { return (*out)[std::clamp(x, 0L, n - 1) * 2 + c]; };
            float a = at(k - 1), b = at(k), d = at(k + 1), e = at(k + 2);
            (*res)[i * 2 + c] = b + 0.5f * t * (d - a + t * (2*a - 5*b + 4*d - e + t * (3 * (b - d) + e - a)));
        }
    }
    return res;
}
