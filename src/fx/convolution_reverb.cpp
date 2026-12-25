// Convolution reverb: convolves the audio with a loaded impulse response (a recording of a room).
// Uses FFT overlap-add, so long responses are fast enough to use.
#include "effect.h"
#include <SDL.h>
#include <complex>
#include <filesystem>

namespace {
std::vector<float> ir[2];                 // impulse response, left and right
int irRate = 0;
std::string irText = "No impulse response loaded";

bool load(const char* path) {
    SDL_AudioSpec spec; Uint8* data; Uint32 bytes;
    if (!SDL_LoadWAV(path, &spec, &data, &bytes)) return false;
    SDL_AudioStream* s = SDL_NewAudioStream(spec.format, spec.channels, spec.freq, AUDIO_F32SYS, 2, spec.freq);
    bool ok = s && SDL_AudioStreamPut(s, data, (int)bytes) == 0 && SDL_AudioStreamFlush(s) == 0;
    SDL_FreeWAV(data);
    if (!ok) { if (s) SDL_FreeAudioStream(s); return false; }
    int got = SDL_AudioStreamAvailable(s);
    std::vector<float> inter(got / sizeof(float));
    SDL_AudioStreamGet(s, inter.data(), got);
    SDL_FreeAudioStream(s);
    size_t n = inter.size() / 2;
    if (!n) return false;
    for (int k = 0; k < 2; k++) {
        ir[k].resize(n);
        for (size_t i = 0; i < n; i++) ir[k][i] = inter[i * 2 + k];
    }
    irRate = spec.freq;
    irText = "Impulse: " + std::filesystem::path(path).filename().string();
    return true;
}

const char* info() { return irText.c_str(); }

// Iterative radix-2 FFT, in place. Size must be a power of two.
void fft(std::vector<std::complex<double>>& a, bool inverse) {
    size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        double angle = 2 * 3.14159265358979 / len * (inverse ? -1 : 1);
        std::complex<double> step(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1);
            for (size_t j = 0; j < len / 2; j++) {
                std::complex<double> u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v; a[i + j + len / 2] = u - v;
                w *= step;
            }
        }
    }
    if (inverse) for (auto& x : a) x /= (double)n;
}

// Linear convolution of x with h, by overlap-add in blocks as long as h
std::vector<float> convolve(const std::vector<float>& x, const std::vector<float>& h) {
    size_t n = x.size(), L = h.size();
    std::vector<float> y(n + L, 0.0f);
    if (!n || !L) return y;
    size_t B = 1;
    while (B < L) B <<= 1;
    size_t N = 2 * B;
    std::vector<std::complex<double>> H(N), X(N);
    for (size_t i = 0; i < L; i++) H[i] = h[i];
    fft(H, false);
    for (size_t s = 0; s < n; s += B) {
        std::fill(X.begin(), X.end(), 0.0);
        size_t m = std::min(B, n - s);
        for (size_t i = 0; i < m; i++) X[i] = x[s + i];
        fft(X, false);
        for (size_t i = 0; i < N; i++) X[i] *= H[i];
        fft(X, true);
        for (size_t i = 0; i < N && s + i < y.size(); i++) y[s + i] += (float)X[i].real();
    }
    y.resize(n);
    return y;
}

// Linear resampling so the impulse response matches the document's rate
std::vector<float> resampled(const std::vector<float>& x, int from, int to) {
    if (from == to || x.empty()) return x;
    size_t m = (size_t)std::llround((double)x.size() * to / from);
    std::vector<float> out(m);
    for (size_t i = 0; i < m; i++) {
        double pos = (double)i * from / to;
        size_t k = (size_t)pos;
        float t = (float)(pos - k);
        float a = x[k], b = k + 1 < x.size() ? x[k + 1] : 0.0f;
        out[i] = a + (b - a) * t;
    }
    return out;
}

void run(std::vector<float>& a, int rate, const float* v) {
    if (ir[0].empty()) return;                      // nothing loaded: leave the audio alone
    float mix = v[0], level = std::pow(10.0f, v[1] / 20.0f);
    size_t n = a.size() / 2;
    std::vector<float> dry(a);
    for (int ch = 0; ch < 2; ch++) {
        std::vector<float> x(n);
        for (size_t i = 0; i < n; i++) x[i] = dry[i * 2 + ch];
        std::vector<float> y = convolve(x, resampled(ir[ch], irRate, rate));
        for (size_t i = 0; i < n; i++) a[i * 2 + ch] = dry[i * 2 + ch] * (1 - mix) + y[i] * level * mix;
    }
}

size_t tail(int rate, const float*) {
    if (ir[0].empty() || irRate <= 0) return 0;
    return (size_t)((double)ir[0].size() * rate / irRate);
}
}  // namespace

static RegisterEffect reg({"Convolution Reverb", {{"Mix", 0, 1, 0.6f}, {"Level dB", -24, 12, 0}}, run, tail, load, info});
