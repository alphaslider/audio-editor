#include "app.h"

void buildVoices(std::vector<Voice>& out) {
    bool anySolo = false;
    for (auto& t : tracks) anySolo |= t.solo;
    out.clear();
    for (int ti = 0; ti < (int)tracks.size(); ti++) {
        Track& t = tracks[ti];
        if (t.mute || (anySolo && !t.solo)) continue;
        float g = std::pow(10.0f, t.db / 20.0f);
        for (auto& c : t.clips) {
            float gl = g * std::min(1.0f, 1 - t.pan), gr = g * std::min(1.0f, 1 + t.pan);
            if (c.stretchLen)                                   // rendered already: plays from its start
                out.push_back({stretchedAudio(c), c.start, gl, gr, ti, 0, c.stretchLen});
            else
                out.push_back({cached(*c.doc).audio, c.start, gl, gr, ti, c.trimIn, clipLen(c)});
            out.back().eq = t.eq; out.back().run = t.run;
        }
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
    for (auto& t : tracks) eqResetState(*t.run);
    if (loop) { playStart = a; playEnd = b; playPos = head >= a && head < b ? head : a; }
    else { playStart = head < end || recording ? head : 0; playPos = playStart;
           playEnd = recording ? SIZE_MAX / 2 : end; }
    startOff = playPos - playStart;
    fed = lastBlock = 0; stamp = SDL_GetPerformanceCounter(); playing = true;
    SDL_UnlockAudioDevice(dev);
}

void mtStop() { if (playing && mtPlaying) head = cursorFrame(); stop(); }

static void mixVoice(float* out, const Voice& v, size_t at, size_t n) {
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

// Voices arrive grouped by track. A track with its EQ on is summed on its own, EQ'd, then added to the mix.
void mixInto(float* out, const std::vector<Voice>& vs, size_t at, size_t n) {
    static std::vector<float> bus;
    size_t i = 0;
    while (i < vs.size()) {
        int ti = vs[i].track;
        size_t j = i + 1;
        while (j < vs.size() && vs[j].track == ti) j++;
        bool eq = vs[i].run && vs[i].eq.on && !eqIsFlat(vs[i].eq.v);
        if (!eq) {
            for (size_t k = i; k < j; k++) mixVoice(out, vs[k], at, n);
        } else {
            bus.assign(n * 2, 0.0f);
            for (size_t k = i; k < j; k++) mixVoice(bus.data(), vs[k], at, n);
            eqDesign(*vs[i].run, vs[i].eq.v, SR);
            eqRun(*vs[i].run, bus.data(), n);
            for (size_t x = 0; x < n * 2; x++) out[x] += bus[x];
        }
        i = j;
    }
}

bool exportMix(const char* path) {
    size_t n = projectEnd();
    std::vector<float> mix(n * 2, 0);
    std::vector<Voice> vs; buildVoices(vs);
    std::map<int, std::shared_ptr<EqRunner>> fresh;            // export starts with clean filters of its own
    for (auto& v : vs) { auto& r = fresh[v.track]; if (!r) r = std::make_shared<EqRunner>(); v.run = r; }
    mixInto(mix.data(), vs, 0, n);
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
