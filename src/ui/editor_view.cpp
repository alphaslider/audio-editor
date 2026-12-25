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

// ---------- waveform ----------
void waveform() {
    static std::vector<float> lo[2], hi[2];
    static int cacheDoc = -1, cacheVersion = -1;
    Doc& doc = D();
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImVec2 outer = ImGui::GetCursorScreenPos(), room = ImGui::GetContentRegionAvail();
    ImVec2 end(outer.x + std::max(room.x, 100.0f), outer.y + std::max(room.y, 150.0f));
    panel(d, outer, end);
    ImVec2 p(outer.x + 28, outer.y + 26), size(end.x - outer.x - 56, end.y - outer.y - 62);
    int w = (int)size.x;
    int lanes = recording ? (micChannels > 1 ? 2 : 1) : doc.channels;
    size_t total = recording ? take.size() / 2 : length(doc.song);
    size_t window = (size_t)micRate * 10;         // live view shows the last 10 seconds

    if (recording) {
        for (int k = 0; k < 2; k++) { lo[k].assign(w, 0); hi[k].assign(w, 0); }
        size_t first = total > window ? total - window : 0;
        for (size_t i = first; i < total; i++) {
            int x = std::min(w - 1, (int)((double)(i + window - total) / window * w));
            for (int k = 0; k < 2; k++) {
                lo[k][x] = std::min(lo[k][x], take[i * 2 + k]); hi[k][x] = std::max(hi[k][x], take[i * 2 + k]);
            }
        }
        cacheDoc = -1;
    } else if (cacheDoc != doc.id || cacheVersion != doc.version || (int)lo[0].size() != w) {
        for (int k = 0; k < 2; k++) { lo[k].assign(w, 0); hi[k].assign(w, 0); }
        size_t pos = 0;
        for (auto& c : doc.song) {
            for (size_t i = 0; i < c.len; i++) {
                int x = std::min(w - 1, (int)((double)(pos + i) / total * w));
                for (int k = 0; k < 2; k++) {
                    float v = (*c.src)[(c.start + i) * 2 + k];
                    lo[k][x] = std::min(lo[k][x], v); hi[k][x] = std::max(hi[k][x], v);
                }
            }
            pos += c.len;
        }
        cacheDoc = doc.id; cacheVersion = doc.version;
    }

    ImGui::SetCursorScreenPos(p);
    ImGui::InvisibleButton("wave", size);
    if (!recording && total && ImGui::IsItemActive()) {
        static size_t anchor = 0;
        double t = std::clamp((ImGui::GetIO().MousePos.x - p.x) / size.x, 0.0f, 1.0f);
        size_t at = (size_t)(t * total);
        if (ImGui::IsItemActivated()) { anchor = at; stop(); }
        doc.selA = std::min(anchor, at); doc.selB = std::max(anchor, at);
    }

    ImVec2 q(p.x + size.x, p.y + size.y);
    d->AddRectFilled(p, q, LCD);
    auto xOf = [&](size_t f) { return p.x + (total ? (float)((double)f / total) * size.x : 0); };
    if (!recording && doc.selB > doc.selA)
        d->AddRectFilled(ImVec2(xOf(doc.selA), p.y), ImVec2(xOf(doc.selB), q.y), IM_COL32(60, 82, 120, 255));
    float laneH = size.y / lanes;
    for (int k = 0; k < lanes; k++) {
        float mid = p.y + laneH * (k + 0.5f), amp = laneH / 2 - 4;
        d->AddRectFilled(ImVec2(p.x, mid), ImVec2(q.x, mid + 1), IM_COL32(60, 90, 75, 255));
        for (int x = 0; x < w; x++)
            d->AddRectFilled(ImVec2(p.x + x, mid - std::min(hi[k][x], 1.0f) * amp),
                             ImVec2(p.x + x + 1, mid - std::max(lo[k][x], -1.0f) * amp + 1),
                             recording ? RED : GREEN);
        if (lanes == 2) d->AddText(ImVec2(p.x + 5, p.y + laneH * k + 4), LABEL, k ? "R" : "L");
    }
    if (lanes == 2) d->AddRectFilled(ImVec2(p.x, p.y + laneH - 1), ImVec2(q.x, p.y + laneH + 1), METAL);
    bevel(d, p, q, true);
    float cx = recording ? q.x - 3 : xOf(cursorFrame());
    d->AddRectFilled(ImVec2(cx, p.y), ImVec2(cx + 1.5f, q.y), AMBER);

    int rate = recording ? micRate : doc.rate;
    char info[200];
    snprintf(info, sizeof info, "%s   %d Hz   Length %.2fs   Selected %.2fs",
             lanes == 2 ? "STEREO" : "MONO", rate, (double)total / rate,
             recording ? 0.0 : (double)(doc.selB - doc.selA) / rate);
    d->AddText(ImVec2(p.x, q.y + 10), LABEL, info);
}
