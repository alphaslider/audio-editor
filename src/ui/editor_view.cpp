#include "app.h"

void tabs() {
    int want = selectTab; selectTab = -1;
    int closeAsk = -1;
    if (!ImGui::BeginTabBar("docs", ImGuiTabBarFlags_AutoSelectNewTabs)) return;
    for (int i = 0; i < (int)docs.size(); i++) {
        Doc& d = *docs[i];
        std::string label = d.name + (d.modified ? " *" : "") + "###doc" + std::to_string(d.id);
        bool open = true;
        ImGui::BeginDisabled(recording && i != current);
        if (ImGui::BeginTabItem(label.c_str(), &open, want == d.id ? ImGuiTabItemFlags_SetSelected : 0)) {
            if (want < 0 && current != i && !recording) { stop(); current = i; }
            ImGui::EndTabItem();
        }
        ImGui::EndDisabled();
        if (!open) closeAsk = i;
    }
    if (ImGui::TabItemButton("+", ImGuiTabItemFlags_Trailing) && !recording) { stop(); newDoc(); }
    ImGui::EndTabBar();
    if (closeAsk >= 0) askClose(closeAsk);
}

// ---------- waveform (editor mode) ----------
static float visibleSec = 0;                 // zoom window in seconds; 0 means fit the whole file
static float edScroll = 0;                  // left edge of the window, in seconds
static const float MUTE_GUTTER = 26;         // width of the slim mute column left of the wave
bool simOn = false;                          // scripted test harness (env SIM)
ImVec2 simKnob;                              // where the knob is drawn, for the harness
ImVec2 simWaveA, simWaveB;                   // top-left and bottom-right of the wave, for the harness
void simView(float sec, float at) { visibleSec = sec; edScroll = at; }
float simScroll() { return edScroll; }
static float gainDb = 0;                     // selection volume knob; live while it is turned, baked on release
static const float GUTTER = 34, SCROLL_H = 14;

// Peaks for the frames [f0, f1) squeezed into w columns
static void computePeaks(const Doc& doc, double f0, double f1, int w, std::vector<float>* lo, std::vector<float>* hi) {
    for (int k = 0; k < 2; k++) { lo[k].assign(w, 0); hi[k].assign(w, 0); }
    double fpp = (f1 - f0) / w;
    size_t pos = 0;
    for (auto& c : doc.song) {
        size_t a = (size_t)std::max(f0, (double)pos), b = (size_t)std::min(f1, (double)(pos + c.len));
        for (size_t f = a; f < b; f++) {
            int x = std::clamp((int)((f - f0) / fpp), 0, w - 1);
            size_t i = c.start + (f - pos);
            for (int k = 0; k < 2; k++) {
                float v = (*c.src)[i * 2 + k];
                lo[k][x] = std::min(lo[k][x], v); hi[k][x] = std::max(hi[k][x], v);
            }
        }
        pos += c.len;
    }
}

// Writes the volume knob's change into the selection, as one undo step
static void bakeGain() {
    Doc& d = D();
    size_t total = length(d.song);
    size_t a = liveA, b = std::min<size_t>(liveB, total);
    float g = liveGain;
    if (b <= a || g == 1.0f) return;
    auto audio = std::make_shared<std::vector<float>>();
    for (auto& c : slice(d.song, a, b))
        audio->insert(audio->end(), c.src->begin() + c.start * 2, c.src->begin() + (c.start + c.len) * 2);
    for (size_t i = 0; i < audio->size(); i++) {         // muted channels keep their level
        bool muted = (i & 1) ? muteR.load() : muteL.load();
        if (!muted) (*audio)[i] *= g;
    }
    int channels = d.channels;
    replace(a, b, {{audio, 0, audio->size() / 2}}, channels);
    D().selA = a; D().selB = b;
    status = "Volume applied to selection";
}

void waveform() {
    static std::vector<float> lo[2], hi[2];
    static int cacheDoc = -1, cacheVersion = -1, cacheW = -1;
    static double cacheF0 = -1, cacheF1 = -1;
    static float needleL = 0, needleR = 0;
    static size_t anchor = 0;
    Doc& doc = D();
    size_t total = recording ? take.size() / 2 : length(doc.song);
    int rate = recording ? micRate : doc.rate;
    double totalSec = std::max((double)total / rate, 0.05);

    // controls row
    // small square toggle: amber when muted-on, sunk while pressed
    auto muteButton = [](ImDrawList* dl, const char* id, const char* label, std::atomic<bool>& on, ImVec2 a, ImVec2 b) {
        ImGui::SetCursorScreenPos(a);
        ImGui::InvisibleButton(id, ImVec2(b.x - a.x, b.y - a.y));
        if (ImGui::IsItemActivated()) on = !on;
        bool down = ImGui::IsItemActive();
        dl->AddRectFilled(a, b, on ? AMBER : shade(METAL, 0.85f));
        bevel(dl, a, b, down || on);
        ImVec2 ts = ImGui::CalcTextSize(label);
        dl->AddText(ImVec2((a.x + b.x - ts.x) / 2, (a.y + b.y - ts.y) / 2), on ? IM_COL32(30, 20, 0, 255) : LABEL, label);
    };
    if (!recording && ImGui::Button("Select All")) { if (!looping) stop(); doc.selA = 0; doc.selB = total; retargetLoop(0, total); }
    ImGui::SameLine();
    if (ImGui::Button("Fit")) { visibleSec = 0; edScroll = 0; }
    ImGui::SameLine();
    if (!recording && ImGui::Button("To Track")) insertSelectionToTrack();
    ImGui::SameLine();
    if (!recording && ImGui::Button("Find BPM") && length(D().song)) {
        Doc& doc = D();
        size_t a = doc.selA, b = doc.selB;
        if (b <= a) { a = 0; b = length(doc.song); }
        std::vector<float> flat;
        for (auto& c : slice(doc.song, a, b))
            flat.insert(flat.end(), c.src->begin() + c.start * 2, c.src->begin() + (c.start + c.len) * 2);
        detectTempo(flat.data(), flat.size() / 2, doc.rate);
    }
    ImGui::SameLine();
    float vis = visibleSec > 0 ? std::min<float>(visibleSec, (float)totalSec) : (float)totalSec;
    ImGui::SetNextItemWidth(150);
    if (ImGui::SliderFloat("Zoom", &vis, 0.02f, (float)totalSec, "%.2f s", ImGuiSliderFlags_Logarithmic)) visibleSec = vis;
    ImGui::SameLine();
    ImGui::TextDisabled("ctrl+wheel: zoom   shift+wheel: scroll   dbl-click: select all");

    double visS = std::clamp((double)vis, 0.02, totalSec);
    edScroll = std::clamp(edScroll, 0.0f, (float)std::max(0.0, totalSec - visS));
    if (playing && !recording) {                 // keep the playhead on screen
        double c = (double)cursorFrame() / rate;
        if (c < edScroll || c > edScroll + visS) edScroll = (float)std::clamp(c - visS * 0.1, 0.0, std::max(0.0, totalSec - visS));
    }

    // panel
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImVec2 outer = ImGui::GetCursorScreenPos(), room = ImGui::GetContentRegionAvail();
    ImVec2 end(outer.x + std::max(room.x, 100.0f), outer.y + std::max(room.y, 150.0f));
    panel(d, outer, end);
    ImVec2 p(outer.x + 28 + MUTE_GUTTER, outer.y + 26);
    ImVec2 size(end.x - outer.x - 28 - MUTE_GUTTER - GUTTER - 14, end.y - outer.y - 26 - SCROLL_H - 52);
    ImVec2 q(p.x + size.x, p.y + size.y);
    int w = std::max(1, (int)size.x);
    // mute L / R: a slim gutter left of the wave, the pair centred vertically on it
    float midY = p.y + size.y / 2;
    muteButton(d, "muteL", "L", muteL, ImVec2(p.x - 22, midY - 23), ImVec2(p.x - 4, midY - 3));
    muteButton(d, "muteR", "R", muteR, ImVec2(p.x - 22, midY + 3), ImVec2(p.x - 4, midY + 23));
    int lanes = recording ? (micChannels > 1 ? 2 : 1) : doc.channels;

    double f0 = edScroll * rate, f1 = f0 + visS * rate;
    if (recording) {
        size_t window = (size_t)micRate * 10;    // the live view shows the last 10 seconds
        for (int k = 0; k < 2; k++) { lo[k].assign(w, 0); hi[k].assign(w, 0); }
        size_t first = total > window ? total - window : 0;
        for (size_t i = first; i < total; i++) {
            int x = std::min(w - 1, (int)((double)(i + window - total) / window * w));
            for (int k = 0; k < 2; k++) {
                lo[k][x] = std::min(lo[k][x], take[i * 2 + k]); hi[k][x] = std::max(hi[k][x], take[i * 2 + k]);
            }
        }
        cacheDoc = -1;
    } else if (cacheDoc != doc.id || cacheVersion != doc.version || cacheW != w || cacheF0 != f0 || cacheF1 != f1) {
        computePeaks(doc, f0, f1, w, lo, hi);
        cacheDoc = doc.id; cacheVersion = doc.version; cacheW = w; cacheF0 = f0; cacheF1 = f1;
    }

    if (simOn) { simWaveA = p; simWaveB = q; }
    auto xOf = [&](double f) { return p.x + (float)((f - f0) / (f1 - f0) * size.x); };
    auto frameAt = [&](float x) { return f0 + (double)(x - p.x) / size.x * (f1 - f0); };

    // volume knob in the top-right corner of the selection. It is interacted with before the
    // wave's input button (so the wave cannot take the click) and drawn on a higher channel.
    bool hasSel = !recording && doc.selB > doc.selA;
    bool knobShown = hasSel && doc.selB >= f0 && doc.selA <= f1;
    d->ChannelsSplit(2);
    d->ChannelsSetCurrent(1);
    if (knobShown) {
        float kx = std::max(p.x, std::min(xOf(doc.selB), q.x) - 22), ky = p.y + 4;
        if (simOn) simKnob = ImVec2(kx + 15, ky + 15);
        ImGui::SetCursorScreenPos(ImVec2(kx, ky));
        bool changed = knob("selgain", "", &gainDb, -24, 12, 0, "%+.1f dB");
        if (changed || ImGui::IsItemActive()) {
            liveA = doc.selA; liveB = doc.selB;
            liveGain = std::pow(10.0f, gainDb / 20.0f);
        }
        if (ImGui::IsItemDeactivated()) {
            bakeGain();
            gainDb = 0; liveGain = 1.0f; liveA = 0; liveB = 0;
        }
    }
    d->ChannelsSetCurrent(0);

    // input: drag to select, double-click to select everything
    ImGui::SetCursorScreenPos(p);
    ImGui::InvisibleButton("wave", size);
    bool hover = ImGui::IsItemHovered();
    if (!recording && total) {
        if (ImGui::IsItemActivated()) {
            anchor = (size_t)std::clamp(frameAt(ImGui::GetIO().MousePos.x), 0.0, (double)total);
            if (!looping) stop();                 // a looping playback follows the new selection instead
        }
        if (ImGui::IsItemActive()) {
            float mx = ImGui::GetIO().MousePos.x;   // past either edge: scroll the view along
            float over = mx > q.x ? mx - q.x : mx < p.x ? mx - p.x : 0.0f;
            if (over != 0) edScroll = std::clamp(edScroll + over / size.x * (float)visS * 0.15f, 0.0f,
                                                 (float)std::max(0.0, totalSec - visS));
            size_t at = (size_t)std::clamp(frameAt(mx), 0.0, (double)total);
            doc.selA = std::min(anchor, at); doc.selB = std::max(anchor, at);
            retargetLoop(doc.selA, doc.selB);
        }
        if (hover && ImGui::IsMouseDoubleClicked(0)) { if (!looping) stop(); doc.selA = 0; doc.selB = total; retargetLoop(0, total); }
    }
    if (hover) {
        ImGuiIO& io = ImGui::GetIO();
        if (io.KeyCtrl && io.MouseWheel) visibleSec = (float)std::clamp(visS * (io.MouseWheel > 0 ? 0.8 : 1.25), 0.02, totalSec);
        else if (io.KeyShift && io.MouseWheel) edScroll -= io.MouseWheel * (float)visS * 0.1f;
    }

    // waveform, with the selection scaled by the live volume knob
    d->AddRectFilled(p, q, LCD);
    if (hasSel && doc.selB >= f0 && doc.selA <= f1)
        d->AddRectFilled(ImVec2(std::max(p.x, xOf(doc.selA)), p.y), ImVec2(std::min(q.x, xOf(doc.selB)), q.y), IM_COL32(60, 82, 120, 255));
    float laneH = size.y / lanes;
    for (int ln = 0; ln < lanes; ln++) {
        float mid = p.y + laneH * (ln + 0.5f), amp = laneH / 2 - 4;
        d->AddRectFilled(ImVec2(p.x, mid), ImVec2(q.x, mid + 1), IM_COL32(60, 90, 75, 255));
        bool laneMuted = !recording && (ln == 0 ? muteL.load() : muteR.load());   // a muted side is dimmed
        for (int x = 0; x < w; x++) {
            double frame = f0 + x * (f1 - f0) / w;
            float k = hasSel && frame >= doc.selA && frame < doc.selB ? liveGain.load() : 1.0f;
            d->AddRectFilled(ImVec2(p.x + x, mid - std::min(hi[ln][x] * k, 1.0f) * amp),
                             ImVec2(p.x + x + 1, mid - std::max(lo[ln][x] * k, -1.0f) * amp + 1),
                             recording ? RED : laneMuted ? shade(waveColour ? waveColour : GREEN, 0.4f) : waveColour ? waveColour : GREEN);
        }
        if (laneMuted) d->AddRectFilled(ImVec2(p.x, p.y + laneH * ln), ImVec2(q.x, p.y + laneH * (ln + 1)), IM_COL32(0, 0, 0, 120));
        if (lanes == 2) d->AddText(ImVec2(p.x + 5, p.y + laneH * ln + 4), IM_COL32(190, 255, 215, 255), ln ? "R" : "L");
    }
    if (lanes == 2) d->AddRectFilled(ImVec2(p.x, p.y + laneH - 1), ImVec2(q.x, p.y + laneH + 1), METAL);
    bevel(d, p, q, true);
    float cx = recording ? q.x - 3 : xOf((double)cursorFrame());
    if (cx >= p.x && cx <= q.x) d->AddRectFilled(ImVec2(cx, p.y), ImVec2(cx + 1.5f, q.y), AMBER);

    // VU gutter to the right of the waveform
    float pl = masterL.exchange(0), pr = masterR.exchange(0);
    if (recording && !takePeaks.empty()) {
        auto pk = takePeaks.back();
        pl = pr = std::max(std::fabs(pk.first), std::fabs(pk.second));
    }
    float gx = q.x + 8;
    vuBar(d, ImVec2(gx, p.y), ImVec2(gx + 10, q.y), needleL, pl);
    vuBar(d, ImVec2(gx + 12, p.y), ImVec2(gx + 22, q.y), needleR, pr);

    // horizontal scroll bar under the waveform
    float sy = q.y + 6;
    d->AddRectFilled(ImVec2(p.x, sy), ImVec2(q.x, sy + SCROLL_H), LO);
    if (total) {
        float t0 = p.x + (float)(f0 / total * size.x);
        float t1 = p.x + (float)(std::min((double)total, f1) / total * size.x);
        t1 = std::max(t1, t0 + 12);
        d->AddRectFilledMultiColor(ImVec2(t0, sy + 1), ImVec2(t1, sy + SCROLL_H - 1),
                                   shade(METAL, 1.5f), shade(METAL, 1.5f), shade(METAL, 0.9f), shade(METAL, 0.9f));
        bevel(d, ImVec2(t0, sy), ImVec2(t1, sy + SCROLL_H), false);
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x, sy));
    ImGui::InvisibleButton("hscroll", ImVec2(size.x, SCROLL_H));
    if (ImGui::IsItemActive() && total)
        edScroll = (float)(((ImGui::GetIO().MousePos.x - p.x) / size.x) * totalSec - visS / 2);

    // status line
    int shownRate = recording ? micRate : doc.rate;
    char info[220];
    snprintf(info, sizeof info, "%s   %d Hz   Length %.2fs   Selected %.2fs   Zoom %.2fs",
             lanes == 2 ? "STEREO" : "MONO", shownRate, (double)total / shownRate,
             recording ? 0.0 : (double)(doc.selB - doc.selA) / shownRate, visS);
    d->AddText(ImVec2(p.x, q.y + 26), LABEL, info);
    ImGui::SetCursorScreenPos(outer);
    ImGui::Dummy(end.x - outer.x > 0 ? ImVec2(end.x - outer.x, end.y - outer.y) : ImVec2(1, 1));
    d->ChannelsMerge();
}
