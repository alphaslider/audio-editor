#include "app.h"

bool load(const char* path) {
    SDL_AudioSpec spec; Uint8* data; Uint32 bytes;
    if (!SDL_LoadWAV(path, &spec, &data, &bytes)) { status = SDL_GetError(); return false; }
    Buffer buf = convert(data, bytes, spec.format, spec.channels, spec.freq, spec.freq);
    SDL_FreeWAV(data);
    if (!buf) { status = SDL_GetError(); return false; }
    stop();
    if (!blank(D())) newDoc();
    Doc& d = D();
    d.song = { {buf, 0, buf->size() / 2} };
    d.rate = spec.freq; d.channels = spec.channels == 1 ? 1 : 2; d.version++;
    d.selA = d.selB = 0;
    d.name = std::filesystem::path(path).filename().string(); selectTab = d.id;
    status = std::string("Opened ") + path;
    return true;
}

bool save(const char* path) {
    Doc& d = D();
    FILE* f = fopen(path, "wb");
    if (!f) { status = "Could not write that file"; return false; }
    auto u16 = [&](Uint16 v) { v = SDL_SwapLE16(v); fwrite(&v, 2, 1, f); };
    auto u32 = [&](Uint32 v) { v = SDL_SwapLE32(v); fwrite(&v, 4, 1, f); };
    int ch = d.channels;
    Uint32 bytes = (Uint32)(length(d.song) * 2 * ch);
    fputs("RIFF", f); u32(36 + bytes); fputs("WAVEfmt ", f);
    u32(16); u16(1); u16(ch); u32(d.rate); u32(d.rate * 2 * ch); u16(2 * ch); u16(16);
    fputs("data", f); u32(bytes);
    for (auto& c : d.song)
        for (size_t i = c.start; i < c.start + c.len; i++)
            for (int k = 0; k < ch; k++)
                u16((Uint16)(Sint16)(std::clamp((*c.src)[i * 2 + k], -1.0f, 1.0f) * 32767));
    bool ok = !ferror(f);
    ok = fclose(f) == 0 && ok;
    status = ok ? std::string("Saved ") + path : "Save failed";
    if (ok) { d.savePath = path; d.modified = false; d.name = std::filesystem::path(path).filename().string(); selectTab = d.id; }
    return ok;
}

std::string wavBytes(const float* data, size_t frames, int ch, int rate, bool asFloat) {
    std::string out;
    auto put = [&](uint32_t v, int n) { for (int i = 0; i < n; i++) out += (char)(v >> (8 * i)); };
    int size = asFloat ? 4 : 2;
    uint32_t bytes = (uint32_t)(frames * ch * size);
    out.reserve(bytes + 44);
    out += "RIFF"; put(36 + bytes, 4); out += "WAVEfmt ";
    put(16, 4); put(asFloat ? 3 : 1, 2); put(ch, 2); put(rate, 4); put(rate * ch * size, 4); put(ch * size, 2); put(size * 8, 2);
    out += "data"; put(bytes, 4);
    for (size_t i = 0; i < frames; i++)
        for (int k = 0; k < ch; k++) {
            float v = data[i * 2 + k];
            if (asFloat) { uint32_t u; memcpy(&u, &v, 4); put(u, 4); }
            else put((uint16_t)(int16_t)(std::clamp(v, -1.0f, 1.0f) * 32767), 2);
        }
    return out;
}

bool writeWav(const std::string& path, const float* data, size_t frames, int ch, int rate, bool asFloat) {
    std::ofstream f(path, std::ios::binary);
    f << wavBytes(data, frames, ch, rate, asFloat); f.close();
    return (bool)f;
}
