#include "app.h"

// ---------- playback ----------
void audioCallback(void*, Uint8* stream, int bytes) {
    float* out = (float*)stream;
    size_t want = bytes / 8, done = 0;
    SDL_memset(stream, 0, bytes);
    stamp = SDL_GetPerformanceCounter();
    uint64_t before = fed;
    size_t counted = 0;                                   // frames of this block taken by the count-in
    if (playing && mtPlaying) counted = done = countInBlock(out, want);
    while (playing && done < want) {
        size_t at = playPos;
        if (at >= playEnd) {
            if ((looping || previewLoop) && playEnd > playStart) { playPos = playStart; continue; }
            playing = false; break;
        }
        size_t pos = 0, copied = 0;
        if (mtPlaying) { copied = std::min(want - done, playEnd - at); mixInto(out + done * 2, voices, at, copied); }
        else for (auto& c : playing_song) {
            if (at < pos + c.len) {
                copied = std::min({want - done, pos + c.len - at, playEnd - at});
                memcpy(out + done * 2, c.src->data() + (c.start + at - pos) * 2, copied * 8);
                break;
            }
            pos += c.len;
        }
        if (!copied) { playing = false; break; }
        {   // live volume on the selection being turned with the knob
            size_t lo2 = std::max(at, liveA.load()), hi2 = std::min(at + copied, liveB.load());
            float g = liveGain.load();
            if (g != 1.0f)
                for (size_t f = lo2; f < hi2; f++) { out[(done + f - at) * 2] *= g; out[(done + f - at) * 2 + 1] *= g; }
        }
        done += copied; playPos = at + copied;
    }
    size_t played = done - counted;
    lastBlock = played; fed = before + played;
    float gain = std::pow(10.0f, monitorDb / 20.0f);
    for (size_t i = 0; i < done * 2; i++) out[i] = std::clamp(out[i] * gain, -1.0f, 1.0f);
    // channel mutes, and the master meters that the editor shows
    float pl = 0, pr = 0;
    bool mL = muteL, mR = muteR;
    for (size_t i = 0; i < done; i++) {
        float l = mL ? 0.0f : out[i * 2], r = mR ? 0.0f : out[i * 2 + 1];
        out[i * 2] = l; out[i * 2 + 1] = r;
        pl = std::max(pl, std::fabs(l)); pr = std::max(pr, std::fabs(r));
    }
    raisePeak(masterL, pl); raisePeak(masterR, pr);
    if (playing && mtPlaying && played) songClicks(out + counted * 2, played, playPos - played);
}

bool ensureDevice(int rate) {
    if (devRate == rate) return true;
    if (dev) SDL_CloseAudioDevice(dev);
    SDL_AudioSpec want{};
    want.freq = rate; want.format = AUDIO_F32SYS; want.channels = 2;
    want.samples = DEVICE_FRAMES; want.callback = audioCallback;
    dev = SDL_OpenAudioDevice(outDevName.empty() ? nullptr : outDevName.c_str(), 0, &want, nullptr, 0);
    if (!dev && !outDevName.empty()) {             // the chosen device is gone: fall back to the default
        dev = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
        status = "Output device not found, using the system default";
    }
    devRate = dev ? rate : 0;
    if (!dev) { status = SDL_GetError(); return false; }
    SDL_PauseAudioDevice(dev, 0);
    return true;
}

void play() {
    Doc& d = D();
    size_t total = length(d.song);
    if (recording || !total) return;
    stop();
    if (!ensureDevice(d.rate)) return;
    SDL_LockAudioDevice(dev);
    playing_song = d.song;
    mtPlaying = false; startOff = 0;
    playStart = d.selA < total ? d.selA : 0;
    playEnd = d.selB > d.selA ? d.selB : total;
    playPos = playStart; fed = lastBlock = 0; stamp = SDL_GetPerformanceCounter(); playing = true;
    SDL_UnlockAudioDevice(dev);
}

void stop() {
    if (dev) SDL_LockAudioDevice(dev);
    playing = false;
    previewLoop = false;
    countLeft = 0;
    if (dev) SDL_UnlockAudioDevice(dev);
}

void togglePlay() { if (playing || recording) stopAll(); else if (mtMode) mtPlay(); else play(); }

void rewindAll()  { stopAll(); if (mtMode) head = 0; else D().selA = D().selB = 0; }

size_t cursorFrame() {
    if (mtMode && !playing) return head;
    if (!mtMode && recording) return take.size() / 2;
    if (!playing) return D().selA;
    // Glide between audio blocks using the clock, so the playhead moves smoothly
    double since = (double)(SDL_GetPerformanceCounter() - stamp) / SDL_GetPerformanceFrequency() * devRate;
    double heard = (double)fed - (double)lastBlock - DEVICE_FRAMES + std::min(since, (double)DEVICE_FRAMES);
    size_t h = (size_t)std::max(heard, 0.0), len = playEnd - playStart;
    h += startOff;
    return looping && !recording && len ? playStart + h % len : playStart + std::min(h, len);
}

// A looping editor playback keeps going when the selection changes: the loop jumps to the new region.
void retargetLoop(size_t a, size_t b) {
    if (!playing || mtPlaying || !looping || recording || b <= a || !dev) return;
    SDL_LockAudioDevice(dev);
    playStart = a; playEnd = b; playPos = a; startOff = 0;
    fed = lastBlock = 0; stamp = SDL_GetPerformanceCounter();
    SDL_UnlockAudioDevice(dev);
}
