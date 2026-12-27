#include "app.h"

void pollMic() {
    if (!recording) return;
    float in[2048];
    Uint32 got;
    while ((got = SDL_DequeueAudio(mic, in, sizeof in)) > 0)
        for (size_t i = 0; i + micChannels <= got / 4; i += micChannels) {
            if (micSkip) { micSkip--; continue; }                 // still counting in
            float l = in[i], r = in[i + (micChannels > 1 ? 1 : 0)];
            if (take.size() / 2 % 256 == 0) takePeaks.push_back({0.f, 0.f});   // live drawing data
            takePeaks.back().first = std::min({takePeaks.back().first, l, r});
            takePeaks.back().second = std::max({takePeaks.back().second, l, r});
            take.push_back(l); take.push_back(r);
        }
}

void finishTake() {
    if (mtMode) { mtFinishTake(); return; }
    recording = false;
    if (take.empty()) { status = "Nothing was recorded. Check microphone access."; return; }
    if (!blank(D())) newDoc();
    Doc& d = D();
    d.rate = micRate;
    quantize(take, recFormat.bits);
    auto buf = std::make_shared<std::vector<float>>(std::move(take));
    take.clear();
    replace(0, 0, {{buf, 0, buf->size() / 2}}, micChannels > 1 ? 2 : 1);
    d.selA = d.selB = 0; selectTab = d.id;
    status = micChannels > 1 ? "Recorded in stereo" : "Recorded in mono";
}

void stopAll() {
    if (!recording) { if (mtMode) mtStop(); else stop(); return; }
    stop();
    SDL_PauseAudioDevice(mic, 1);
    pollMic();
    SDL_CloseAudioDevice(mic); mic = 0;
    finishTake();
}

void record() {
    if (recording) { stopAll(); return; }
    stop();
    SDL_AudioSpec want{}, got{};
    want.freq = mtMode ? SR : recFormat.rate; want.format = AUDIO_F32SYS; want.channels = recFormat.channels; want.samples = 1024;
    mic = SDL_OpenAudioDevice(inDevName.empty() ? nullptr : inDevName.c_str(), 1, &want, &got, 0);   // SDL converts to the wanted format
    if (!mic && !inDevName.empty()) mic = SDL_OpenAudioDevice(nullptr, 1, &want, &got, 0);          // fall back to the default input
    if (!mic) {                                    // fallback: take whatever the device offers, as stereo
        want.channels = 2;
        mic = SDL_OpenAudioDevice(nullptr, 1, &want, &got, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE | SDL_AUDIO_ALLOW_CHANNELS_CHANGE);
    }
    if (!mic) { status = std::string("No microphone: ") + SDL_GetError(); return; }
    micChannels = got.channels == 1 ? 1 : 2; micRate = got.freq;
    take.clear(); takePeaks.clear(); recording = true; status = "Recording...";
    SDL_PauseAudioDevice(mic, 0);
    micSkip = 0;
    if (mtMode) {
        recAt = head;
        if (metroMode && ensureDevice(SR)) {         // one bar of clicks first; the song and the take wait
            SDL_LockAudioDevice(dev);                // so the song can't start before the count is set
            mtPlay();
            size_t n = startCountIn();
            countLeft = n;
            micSkip = (size_t)((double)n * micRate / SR);
            SDL_ClearQueuedAudio(mic);
            SDL_UnlockAudioDevice(dev);
            status = "Count-in...";
        } else mtPlay();
    }
}
