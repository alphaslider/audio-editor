#include "app.h"
#include "../src/fx/effect.h"
#undef NDEBUG
#include <cassert>

int main() {
    SDL_Init(SDL_INIT_AUDIO);
    monitorDb = 0;
    newDoc(); mtInit(); mtMode = true; snap = false;

    // make a one second test tone
    std::vector<float> tone(96000);
    for (size_t i = 0; i < tone.size(); i++) tone[i] = 0.5f * std::sin(i / 40.0f);
    assert(writeWav("test_tone.wav", tone.data(), 48000, 2, 48000, false));
    assert(importWav("test_tone.wav") && projectEnd() == 48000);

    selTrack = 0; selClip = 0; head = 24000; splitClip();
    assert(tracks[0].clips.size() == 2 && projectEnd() == 48000);

    assert(saveProject("test_song") && loadProject("test_song.zip"));
    assert(tracks[0].clips.size() == 2 && projectEnd() == 48000);

    editClip(tracks[0].clips[0].doc);
    assert(effects().size() >= 16);
    for (auto& e : effects()) {
        float v[MAX_PARAMS] = {0};
        for (size_t i = 0; i < e.params.size(); i++) v[i] = e.params[i].def;
        D().selA = D().selB = 0;
        size_t before = length(D().song);
        applyEffect(e, v);
        size_t tail = e.tail ? e.tail(48000, v) : 0;
        assert(length(D().song) == before + tail);
        float peak = 0;
        for (auto& c : D().song) for (size_t i = 0; i < c.len * 2; i++) peak = std::max(peak, std::fabs((*c.src)[c.start * 2 + i]));
        assert(std::isfinite(peak) && peak < 4.0f);
        history(D().undo, D().redo);
        assert(length(D().song) == before);
    }
    while (!D().undo.empty()) history(D().undo, D().redo);

    // a muted channel is left alone by an effect
    const Effect* gainFx = nullptr;
    for (auto& e : effects()) if (std::string(e.name) == "Gain") gainFx = &e;
    assert(gainFx);
    D().selA = D().selB = 0;
    size_t n0 = length(D().song);
    std::vector<float> pre(n0 * 2);
    size_t p = 0;
    for (auto& c : D().song) for (size_t i = 0; i < c.len * 2; i++) pre[p++] = (*c.src)[c.start * 2 + i];
    muteL = true;
    float gv[MAX_PARAMS] = {6.0f};
    applyEffect(*gainFx, gv);
    muteL = false;
    std::vector<float> post;
    for (auto& c : D().song) for (size_t i = 0; i < c.len * 2; i++) post.push_back((*c.src)[c.start * 2 + i]);
    bool leftSame = true, rightChanged = false;
    for (size_t i = 0; i < n0; i++) {
        if (std::fabs(post[i * 2] - pre[i * 2]) > 1e-6f) leftSame = false;
        if (std::fabs(post[i * 2 + 1] - pre[i * 2 + 1]) > 1e-4f) rightChanged = true;
    }
    assert(leftSame && rightChanged);
    history(D().undo, D().redo);

    // convolution: a unit impulse plus a half-level echo 50 frames later
    std::vector<float> ir(100 * 2, 0.0f);
    ir[0] = 1; ir[1] = 1; ir[100] = 0.5f; ir[101] = 0.5f;
    assert(writeWav("imp.wav", ir.data(), 100, 2, 48000, false));
    const Effect* conv = nullptr;
    for (auto& e : effects()) if (std::string(e.name) == "Convolution Reverb") conv = &e;
    assert(conv && conv->loadFile("imp.wav") && conv->info());
    D().selA = D().selB = 0;
    size_t before = length(D().song);
    float cv[MAX_PARAMS] = {1.0f, 0.0f};
    applyEffect(*conv, cv);
    assert(length(D().song) == before + 100);
    std::remove("imp.wav");
    history(D().undo, D().redo);

    mtMode = true; head = 0; record();
    if (recording) {
        SDL_Delay(400); pollMic();
        assert(!takePeaks.empty());                // live waveform data exists while recording
        stopAll();
    }
    // group select, copy, paste, delete, cut
    size_t all = 0; for (auto& t : tracks) all += t.clips.size();
    groupSel.clear(); for (auto& t : tracks) for (auto& c : t.clips) groupSel.push_back(c.doc.get());
    mtCopy(); selTrack = 0; mtPasteAt(96000);
    size_t after = 0; for (auto& t : tracks) after += t.clips.size();
    assert(after == all * 2 && groupSel.size() == all);
    mtDelete();
    size_t back = 0; for (auto& t : tracks) back += t.clips.size();
    assert(back == all);
    groupSel.clear(); for (auto& t : tracks) for (auto& c : t.clips) groupSel.push_back(c.doc.get());
    mtCut(); size_t none = 0; for (auto& t : tracks) none += t.clips.size();
    assert(none == 0 && !mtClip.empty());

    // track colour survives a project save and load
    mtInit(); importWav("test_tone.wav"); tracks[0].colour = PALETTE[3];
    assert(saveProject("colour_song") && loadProject("colour_song.zip") && tracks[0].colour == PALETTE[3]);
    std::remove("colour_song.zip");
    // VU meters rise while audio is mixed
    mtInit(); importWav("test_tone.wav"); tracks[0].colour = PALETTE[0];
    std::vector<Voice> vs; buildVoices(vs); assert(!vs.empty());
    float out[2048] = {0};
    mixInto(out, vs, 0, 1024);
    assert(vuL[vs[0].track].load() > 0.1f);
    std::remove("test_tone.wav"); std::remove("test_song.zip");
    puts("all tests passed");
}
