// Reads WAV or MP3 into stereo float. MP3 decoding is dr_mp3 (public domain), included in this folder.
#include "app.h"
#define DR_MP3_IMPLEMENTATION
#include "dr_mp3.h"

Buffer readAudio(const char* path, int outRate, int& channels, int& rate) {
    if (!SDL_strcasecmp(std::filesystem::path(path).extension().string().c_str(), ".mp3")) {
        drmp3_config cfg{};
        drmp3_uint64 frames = 0;
        float* data = drmp3_open_file_and_read_pcm_frames_f32(path, &cfg, &frames, nullptr);
        if (!data || !frames || !cfg.channels) { drmp3_free(data, nullptr); status = "Could not read that MP3"; return nullptr; }
        channels = cfg.channels == 1 ? 1 : 2; rate = cfg.sampleRate;
        Buffer buf = convert(data, (size_t)frames * cfg.channels * sizeof(float), AUDIO_F32SYS, cfg.channels, rate,
                             outRate ? outRate : rate);
        drmp3_free(data, nullptr);
        if (!buf) status = SDL_GetError();
        return buf;
    }
    SDL_AudioSpec spec; Uint8* data; Uint32 bytes;
    if (!SDL_LoadWAV(path, &spec, &data, &bytes)) { status = SDL_GetError(); return nullptr; }
    channels = spec.channels == 1 ? 1 : 2; rate = spec.freq;
    Buffer buf = convert(data, bytes, spec.format, spec.channels, spec.freq, outRate ? outRate : spec.freq);
    SDL_FreeWAV(data);
    if (!buf) status = SDL_GetError();
    return buf;
}
