#include "app.h"

// ---------- playback ----------
void audioCallback(void*, Uint8* stream, int bytes) {
    float* out = (float*)stream;
    size_t want = bytes / 8, done = 0;
    SDL_memset(stream, 0, bytes);
    stamp = SDL_GetPerformanceCounter();
    uint64_t before = fed;
    while (playing && done < want) {
        size_t at = playPos;
        if (at >= playEnd) {
            if (looping && playEnd > playStart) { playPos = playStart; continue; }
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
        done += copied; playPos = at + copied;
    }
    lastBlock = done; fed = before + done;
    float gain = std::pow(10.0f, monitorDb / 20.0f);
    for (size_t i = 0; i < done * 2; i++) out[i] = std::clamp(out[i] * gain, -1.0f, 1.0f);
}

bool ensureDevice(int rate) {
    if (devRate == rate) return true;
    if (dev) SDL_CloseAudioDevice(dev);
    SDL_AudioSpec want{};
    want.freq = rate; want.format = AUDIO_F32SYS; want.channels = 2;
    want.samples = DEVICE_FRAMES; want.callback = audioCallback;
    dev = SDL_OpenAudioDevice(nullptr, 0, &want, nullptr, 0);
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
