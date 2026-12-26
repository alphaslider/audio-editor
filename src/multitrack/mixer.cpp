#include "app.h"

void buildVoices(std::vector<Voice>& out) {
    bool anySolo = false;
    for (auto& t : tracks) anySolo |= t.solo;
    out.clear();
    for (int ti = 0; ti < (int)tracks.size(); ti++) {
        Track& t = tracks[ti];
        if (t.mute || (anySolo && !t.solo)) continue;
        float g = std::pow(10.0f, t.db / 20.0f);
        for (auto& c : t.clips)
            out.push_back({cached(*c.doc).audio, c.start, g * std::min(1.0f, 1 - t.pan), g * std::min(1.0f, 1 + t.pan), ti,
                           c.trimIn, clipLen(c)});
    }
}

void refreshVoices() {                     // live mute, solo, level and pan
    if (!playing || !mtPlaying) return;
    std::vector<Voice> next; buildVoices(next);
    SDL_LockAudioDevice(dev); voices.swap(next); SDL_UnlockAudioDevice(dev);
}

void mtPlay() {
    stop();
    size_t end = projectEnd();
    if (!recording && !end) return;
    if (!ensureDevice(SR)) return;
    std::vector<Voice> next; buildVoices(next);
    bool loop = looping && !recording;
    size_t a = 0, b = end;
    if (loopB > loopA) { a = loopA; b = loopB; }
    SDL_LockAudioDevice(dev);
    voices.swap(next); mtPlaying = true;
    if (loop) { playStart = a; playEnd = b; playPos = head >= a && head < b ? head : a; }
    else { playStart = head < end || recording ? head : 0; playPos = playStart;
           playEnd = recording ? SIZE_MAX / 2 : end; }
    startOff = playPos - playStart;
    fed = lastBlock = 0; stamp = SDL_GetPerformanceCounter(); playing = true;
    SDL_UnlockAudioDevice(dev);
}

void mtStop() { if (playing && mtPlaying) head = cursorFrame(); stop(); }

void mixInto(float* out, const std::vector<Voice>& vs, size_t at, size_t n) {
    for (auto& v : vs) {
        size_t end = v.start + v.len;
        size_t lo = std::max(at, v.start), hi = std::min(at + n, end);
        float pl = 0, pr = 0;
        for (size_t i = lo; i < hi; i++) {
            size_t k = (i - v.start + v.skip) * 2;
            float l = (*v.audio)[k] * v.l, r = (*v.audio)[k + 1] * v.r;
            out[(i - at) * 2] += l; out[(i - at) * 2 + 1] += r;
            pl = std::max(pl, std::fabs(l)); pr = std::max(pr, std::fabs(r));
        }
        if (v.track >= 0 && v.track < 64) { raisePeak(vuL[v.track], pl); raisePeak(vuR[v.track], pr); }
    }
}

bool exportMix(const char* path) {
    size_t n = projectEnd();
    std::vector<float> mix(n * 2, 0);
    std::vector<Voice> vs; buildVoices(vs); mixInto(mix.data(), vs, 0, n);
    float peak = 0; for (float v : mix) peak = std::max(peak, std::fabs(v));
    if (peak > 1) for (float& v : mix) v /= peak;                  // never clip the export
    bool ok = n && writeWav(path, mix.data(), n, 2, SR, false);
    status = ok ? std::string("Exported ") + path : "Export failed";
    return ok;
}

void mtFinishTake() {
    recording = false; stop();
    if (take.empty()) { status = "Nothing was recorded. Check microphone access."; return; }
    quantize(take, recFormat.bits);
    size_t lag = DEVICE_FRAMES + 1024, frames = take.size() / 2;   // rough latency correction
    size_t skip = recAt >= lag ? 0 : std::min(lag - recAt, frames);
    Buffer buf = toSessionRate(take, micRate);                      // multitrack plays at the session rate
    skip = skip * SR / micRate;
    frames = buf->size() / 2;
    mtSnapshot();
    tracks[armed].clips.push_back({makeDoc(tracks[armed].name + " take", {{buf, skip, frames - skip}}, SR, micChannels > 1 ? 2 : 1),
                                   recAt >= lag ? recAt - lag : 0});
    selTrack = armed; selClip = (int)tracks[armed].clips.size() - 1; head = recAt;
    status = "Take added to " + tracks[armed].name;
}
