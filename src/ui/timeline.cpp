// Multitrack timeline: ruler, track headers, VU meters, clips, and rectangle selection.
#include "app.h"

static const float RULER_H = 22, VU_LANE = HEADER_W + 26;

// Track rows have their own heights. These give each track's top edge, and the track under a height.
static float trackTop(int t) { float y = 0; for (int i = 0; i < t; i++) y += tracks[i].height; return y; }
static int trackAt(float y) {
    for (int i = 0; i < (int)tracks.size(); i++) if (y < trackTop(i + 1)) return i;
    return (int)tracks.size() - 1;
}

static float needleL[64], needleR[64];              // VU needles, falling slowly
static bool rectMaybe = false, rectDrag = false;
static ImVec2 rectA;
static size_t pendingHead = 0;
static int dragT = -1, dragC = -1;
static double grab = 0;
static bool moved = false;
static size_t dragOrigStart = 0;
// trimming by dragging a clip's end: which clip, which edge, and the window it started with
static int trimT = -1, trimC = -1;
static bool trimLeft = false, trimMoved = false;
static size_t trimStart0 = 0, trimIn0 = 0, trimLen0 = 0, trimVis0 = 0, trimFull = 0;
static const float EDGE_PX = 6;
struct Origin { Doc* doc; size_t start; };
static std::vector<Origin> dragOrigins;

ImU32 trackColour(int t) {
    return tracks[t].colour ? tracks[t].colour : PALETTE[t % PALETTE_N];
}

// One VU bar: LED segments, green to amber to red, with a falling needle.
void vuBar(ImDrawList* d, ImVec2 a, ImVec2 b, float& needle, float peak) {
    float fall = std::pow(10.0f, -90.0f * ImGui::GetIO().DeltaTime / 20.0f);    // 90 dB a second at any frame rate
    needle = std::max(peak, needle * fall);
    float db = 20.0f * std::log10(std::max(needle, 1e-5f));
    float level = std::clamp((db + 48.0f) / 48.0f, 0.0f, 1.0f);
    d->AddRectFilled(a, b, LO);
    for (float y = b.y - 3; y > a.y + 1; y -= 4) {
        float seg = (b.y - y) / (b.y - a.y);
        float segDb = seg * 48.0f - 48.0f;
        ImU32 c = seg > level ? IM_COL32(28, 32, 30, 255) : segDb > -3 ? RED : segDb > -9 ? AMBER : GREEN;
        d->AddRectFilled(ImVec2(a.x + 1, y - 2), ImVec2(b.x - 1, y), c);
    }
}

void timelineView() {
    ImGui::Checkbox("Snap", &snap); ImGui::SameLine();
    ImGui::Checkbox("Time stretch", &timeStretch); ImGui::SameLine();
    // steppers: the +/- buttons change by the step, typing works too
    ImGui::SetNextItemWidth(105); ImGui::InputFloat("BPM", &bpm, 1.0f, 10.0f, "%.1f"); bpm = std::clamp(bpm, 40.0f, 240.0f); ImGui::SameLine();
    if (ImGui::Button("Find BPM")) {
        if (hasSel()) { Buffer a = clipAudio(tracks[selTrack].clips[selClip]); detectTempo(a->data(), a->size() / 2, SR); }
        else status = "Click a clip first";
    }
    ImGui::SameLine(); if (ImGui::Button("/2")) bpm = std::max(40.0f, bpm / 2);
    ImGui::SameLine(); if (ImGui::Button("x2")) bpm = std::min(240.0f, bpm * 2);
    ImGui::SameLine(); ImGui::SetNextItemWidth(130);
    if (ImGui::Combo("Click", &metroMode, "Off\0On\0Count-in only\0")) savePrefs();
    ImGui::SetNextItemWidth(90); ImGui::InputFloat("Zoom", &pps, 10.0f, 50.0f, "%.0f"); pps = std::clamp(pps, 10.0f, 600.0f);
    float total = (float)std::max(projectEnd(), cursorFrame()) / SR + 10;

    ImDrawList* d = ImGui::GetWindowDrawList();
    ImVec2 origin = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x;
    float laneX = origin.x + VU_LANE;
    if (playing) {                                  // follow the playhead
        float sec = (float)cursorFrame() / SR, laneW = std::max(width - VU_LANE - 14, 10.0f);
        if (sec > scrollSec + laneW / pps * 0.9f || sec < scrollSec) scrollSec = std::max(0.0f, sec - laneW / pps * 0.1f);
    }
    auto xOf = [&](double f) { return laneX + (float)((f / SR - scrollSec) * pps); };
    auto frameAt = [&](float x) { return std::max(0.0, (double)((x - laneX) / pps + scrollSec) * SR); };

    // ruler: click moves the playhead, drag makes a loop region
    ImGui::SetCursorScreenPos(ImVec2(laneX, origin.y));
    ImGui::InvisibleButton("ruler", ImVec2(std::max(width - VU_LANE, 10.0f), RULER_H));
    static size_t anchor = 0;
    if (ImGui::IsItemActivated() && !recording) { mtStop(); anchor = head = snapped(frameAt(ImGui::GetIO().MousePos.x)); loopA = loopB = 0; }
    if (ImGui::IsItemActive() && !recording) {
        size_t at = snapped(frameAt(ImGui::GetIO().MousePos.x));
        if (at != anchor) { loopA = std::min(anchor, at); loopB = std::max(anchor, at); }
    }
    ImU32 rulerTop = shade(METAL, 1.25f), rulerBot = shade(METAL, 0.8f);
    d->AddRectFilledMultiColor(ImVec2(laneX, origin.y), ImVec2(origin.x + width, origin.y + RULER_H), rulerTop, rulerTop, rulerBot, rulerBot);
    if (loopB > loopA)
        d->AddRectFilled(ImVec2(std::max(laneX, xOf(loopA)), origin.y), ImVec2(std::max(laneX, xOf(loopB)), origin.y + RULER_H), IM_COL32(170, 115, 30, 255));
    int step = pps > 60 ? 1 : pps > 25 ? 5 : 10;
    for (int s = ((int)scrollSec / step) * step; xOf((double)s * SR) < origin.x + width; s += step) {
        float x = xOf((double)s * SR);
        if (x < laneX) continue;
        d->AddRectFilled(ImVec2(x, origin.y + 14), ImVec2(x + 1, origin.y + RULER_H), LABEL);
        d->AddText(ImVec2(x + 3, origin.y + 2), LABEL, (std::to_string(s) + "s").c_str());
    }
    bevel(d, ImVec2(laneX, origin.y), ImVec2(origin.x + width, origin.y + RULER_H), false);
    float px = xOf(cursorFrame());
    if (px >= laneX && px <= origin.x + width)
        d->AddTriangleFilled(ImVec2(px - 5, origin.y), ImVec2(px + 5, origin.y), ImVec2(px, origin.y + 8), AMBER);

    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + RULER_H + 4));
    ImGui::BeginChild("tracks", ImVec2(0, 0), false, ImGuiWindowFlags_NoScrollWithMouse);
    d = ImGui::GetWindowDrawList();
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows)) {
        ImGuiIO& io = ImGui::GetIO();
        if (io.KeyCtrl && io.MouseWheel) pps = std::clamp(pps * (io.MouseWheel > 0 ? 1.25f : 0.8f), 10.0f, 600.0f);
        else if (io.KeyShift) scrollSec = std::max(0.0f, scrollSec - io.MouseWheel * 100 / pps);
        else ImGui::SetScrollY(ImGui::GetScrollY() - io.MouseWheel * 40);
    }
    ImVec2 top = ImGui::GetCursorScreenPos();
    for (int t = 0; t < (int)tracks.size(); t++) {
        Track& tr = tracks[t];
        int vt = std::min(t, 63);
        float h = tr.height;
        ImVec2 a(top.x, top.y + trackTop(t)), b(top.x + HEADER_W - 4, a.y + h - 4);
        ImGui::PushID(t);
        trackHeader(t, a, b);

        // VU meter between the header and the lane
        ImVec2 va(b.x + 6, a.y + 2), vb(b.x + 24, b.y - 2);
        float mid = (va.x + vb.x) / 2, pl = vuL[vt].exchange(0), pr = vuR[vt].exchange(0);
        if (recording && t == armed && !takePeaks.empty()) {
            auto pk = takePeaks.back();
            pl = pr = std::max(std::fabs(pk.first), std::fabs(pk.second));
        }
        vuBar(d, va, ImVec2(mid - 1, vb.y), needleL[vt], pl);
        vuBar(d, ImVec2(mid + 1, va.y), vb, needleR[vt], pr);

        ImVec2 la(laneX, a.y), lb(top.x + width - 14, b.y);
        d->AddRectFilled(la, lb, t % 2 ? IM_COL32(16, 24, 21, 255) : LCD);
        d->PushClipRect(la, lb, true);
        double beat = 60.0 / bpm * SR;
        if (beat / SR * pps > 8)
            for (double f = std::floor(frameAt(laneX) / beat) * beat; xOf(f) < lb.x; f += beat)
                d->AddRectFilled(ImVec2(xOf(f), la.y), ImVec2(xOf(f) + 1, lb.y), IM_COL32(38, 52, 46, 255));

        // min/max peaks, one per 256 frames, for audio starting at `start`
        // `origin` is the timeline frame where the audio's first frame would sit (a trimmed clip starts before its window)
        // `scale` is source frames per timeline frame (1 unless the clip is stretched)
        auto wave = [&](const std::vector<std::pair<float, float>>& peaks, double origin, double scale, float x0, float x1, ImU32 colour) {
            float wmid = (a.y + b.y) / 2 + 6, amp = (h - 26) / 2;
            for (float x = std::max(x0, laneX); x < std::min(x1, lb.x); x += 1) {
                double f0 = ((double)frameAt(x) - origin) * scale, f1 = ((double)frameAt(x + 1) - origin) * scale;
                size_t from = f0 > 0 ? (size_t)f0 / 256 : 0, to = f1 > 0 ? (size_t)f1 / 256 : 0;
                float lo = 0, hi = 0;
                for (size_t p = from; p <= to && p < peaks.size(); p++) { lo = std::min(lo, peaks[p].first); hi = std::max(hi, peaks[p].second); }
                d->AddRectFilled(ImVec2(x, wmid - std::min(hi, 1.0f) * amp), ImVec2(x + 1, wmid - std::max(lo, -1.0f) * amp + 1), colour);
            }
        };
        ImU32 col = trackColour(t);
        for (int i = 0; i < (int)tr.clips.size(); i++) {
            TClip& c = tr.clips[i];
            float x0 = xOf(c.start), x1 = std::max(x0 + 4, xOf(c.start + clipLen(c)));
            if (x1 < laneX || x0 > lb.x) continue;
            bool sel = (t == selTrack && i == selClip) || isGroupedDoc(c.doc.get());
            d->AddRectFilledMultiColor(ImVec2(x0, a.y + 2), ImVec2(x1, b.y - 2),
                                       shade(col, 0.8f), shade(col, 0.8f), shade(col, 0.38f), shade(col, 0.38f));
            double r = c.stretchLen ? (double)winLen(c) / c.stretchLen : 1.0;     // source frames per timeline frame
            wave(cached(*c.doc).peaks, c.start - c.trimIn / r, r, x0, x1, shade(col, 1.45f));
            d->AddText(ImVec2(std::max(x0, laneX) + 4, a.y + 5), LABEL, c.doc->name.c_str());
            if (sel) d->AddRect(ImVec2(x0, a.y + 1), ImVec2(x1, b.y - 1), IM_COL32(255, 236, 170, 255), 0, 0, 2.0f);
            else bevel(d, ImVec2(x0, a.y + 2), ImVec2(x1, b.y - 2), false);
        }
        if (recording && t == armed) {
            float x0 = xOf(recAt), x1 = xOf(recAt + take.size() / 2);
            d->AddRectFilled(ImVec2(x0, a.y + 2), ImVec2(x1, b.y - 2), IM_COL32(80, 24, 22, 255));
            wave(takePeaks, (double)recAt, 1.0, x0, x1, IM_COL32(255, 110, 95, 255));
        }
        d->PopClipRect();
        bevel(d, la, lb, true);

        // lane input: click a clip, drag to move it, click empty space to start a rectangle
        ImGui::SetCursorScreenPos(la);
        ImGui::InvisibleButton("lane", ImVec2(std::max(lb.x - la.x, 10.0f), h - 4));
        // a clip's end, within a few pixels: which clip (-1 for none) and whether it is the left end
        auto edgeAt = [&](float mx, bool& left) -> int {
            for (int i = 0; i < (int)tr.clips.size(); i++) {
                float x0 = xOf(tr.clips[i].start), x1 = xOf(tr.clips[i].start + clipLen(tr.clips[i]));
                if (std::fabs(mx - x0) <= EDGE_PX) { left = true; return i; }
                if (std::fabs(mx - x1) <= EDGE_PX) { left = false; return i; }
            }
            return -1;
        };
        bool nearLeft = false;
        if (ImGui::IsItemHovered() && edgeAt(ImGui::GetIO().MousePos.x, nearLeft) >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        if (ImGui::IsItemActivated() && !recording) {
            ImGuiIO& io = ImGui::GetIO();
            bool left = false;
            int edge = edgeAt(io.MousePos.x, left);
            if (edge >= 0) {                        // drag an end: left trims, right stretches; the audio itself is never cut
                TClip& c = tr.clips[edge];
                trimT = t; trimC = edge; trimLeft = left; trimMoved = false;
                trimStart0 = c.start; trimIn0 = c.trimIn; trimLen0 = winLen(c); trimVis0 = clipLen(c);
                trimFull = cached(*c.doc).audio->size() / 2;
                selTrack = t; selClip = edge; groupSel.assign(1, c.doc.get());
            } else {
            double at = frameAt(io.MousePos.x);
            int hit = -1;
            for (int i = (int)tr.clips.size() - 1; i >= 0 && hit < 0; i--)
                if (at >= tr.clips[i].start && at < tr.clips[i].start + clipLen(tr.clips[i])) hit = i;
            if (hit >= 0) {
                Doc* dd = tr.clips[hit].doc.get();
                if (io.KeyCtrl) toggleGroup(dd);
                else if (!isGroupedDoc(dd)) groupSel.assign(1, dd);
                selTrack = t; selClip = hit;
                if (ImGui::IsMouseDoubleClicked(0) && !io.KeyCtrl) { bakeClip(tr.clips[hit]); editClip(tr.clips[hit].doc); }
                else { dragT = t; dragC = hit; grab = at - tr.clips[hit].start; moved = false; }
            } else {
                rectMaybe = true; rectDrag = false; rectA = io.MousePos;
                pendingHead = snapped(at);
                if (!io.KeyCtrl) { groupSel.clear(); selClip = -1; }
            }
            }
        }
        // bottom edge: drag to change this track's height
        ImGui::SetCursorScreenPos(ImVec2(top.x, b.y));
        ImGui::InvisibleButton("resize", ImVec2(std::max(lb.x - top.x, 10.0f), 4));
        bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive();
        if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
        if (ImGui::IsItemActive()) { tr.height = std::clamp(tr.height + ImGui::GetIO().MouseDelta.y, 60.0f, 240.0f); mtModified = true; }
        d->AddRectFilled(ImVec2(top.x, b.y + 1), ImVec2(lb.x, b.y + 3), hot ? AMBER : shade(METAL, 0.7f));
        ImGui::PopID();
    }

    // rectangle selection: drawn while dragging, applied on release
    if (rectMaybe) {
        ImVec2 m = ImGui::GetIO().MousePos;
        if (ImGui::IsMouseDown(0)) {
            if (!rectDrag && std::fabs(m.x - rectA.x) + std::fabs(m.y - rectA.y) > 4) rectDrag = true;
            if (rectDrag) {
                ImVec2 p0(std::max(laneX, std::min(rectA.x, m.x)), std::min(rectA.y, m.y));
                ImVec2 p1(std::max(laneX, std::max(rectA.x, m.x)), std::max(rectA.y, m.y));
                d->AddRectFilled(p0, p1, IM_COL32(90, 150, 230, 50));
                d->AddRect(p0, p1, IM_COL32(150, 196, 255, 255), 0, 0, 1.5f);
            }
        } else {
            if (rectDrag) {
                double f0 = frameAt(std::max(laneX, std::min(rectA.x, m.x))), f1 = frameAt(std::max(laneX, std::max(rectA.x, m.x)));
                int t0 = trackAt(std::min(rectA.y, m.y) - top.y), t1 = trackAt(std::max(rectA.y, m.y) - top.y);
                groupSel.clear();
                for (int t = t0; t <= t1; t++)
                    for (auto& c : tracks[t].clips)
                        if ((double)c.start < f1 && (double)(c.start + clipLen(c)) > f0) groupSel.push_back(c.doc.get());
                if (!groupSel.empty()) { selTrack = t0; selClip = -1; }
                status = std::to_string(groupSel.size()) + " clip(s) selected";
            } else {
                mtStop(); head = pendingHead;
            }
            rectMaybe = rectDrag = false;
        }
    }

    // clip dragging: one clip moves between tracks; a group moves together in time
    if (dragT >= 0) {
        ImGuiIO& io = ImGui::GetIO();
        if (!ImGui::IsMouseDown(0)) dragT = -1;
        else if (moved || ImGui::IsMouseDragging(0)) {
            if (!moved) {
                stop(); mtSnapshot(); moved = true;
                dragOrigins.clear();
                for (auto& t : tracks) for (auto& c : t.clips)
                    if (isGroupedDoc(c.doc.get())) dragOrigins.push_back({c.doc.get(), c.start});
                dragOrigStart = tracks[dragT].clips[dragC].start;
            }
            size_t ns = snapped(frameAt(io.MousePos.x) - grab);
            if (groupSel.size() > 1 && isGroupedDoc(tracks[dragT].clips[dragC].doc.get())) {
                long long delta = (long long)ns - (long long)dragOrigStart;
                for (auto& o : dragOrigins)
                    for (auto& t : tracks) for (auto& c : t.clips)
                        if (c.doc.get() == o.doc) c.start = (size_t)std::max(0LL, (long long)o.start + delta);
            } else {
                int to = trackAt(io.MousePos.y - top.y);
                TClip c = tracks[dragT].clips[dragC];
                c.start = ns;
                if (to != dragT) {
                    tracks[dragT].clips.erase(tracks[dragT].clips.begin() + dragC);
                    tracks[to].clips.push_back(c); dragT = to; dragC = (int)tracks[to].clips.size() - 1;
                } else tracks[dragT].clips[dragC] = c;
                selTrack = dragT; selClip = dragC;
            }
        }
    }

    // trimming: the dragged end follows the mouse; the window moves, the audio does not
    if (trimT >= 0) {
        if (!ImGui::IsMouseDown(0)) trimT = -1;
        else {
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
            if (!trimMoved) { stop(); mtSnapshot(); trimMoved = true; }
            TClip& c = tracks[trimT].clips[trimC];
            long long f = (long long)snapped(frameAt(ImGui::GetIO().MousePos.x));
            if (trimLeft) {
                // cut the start: the window and the stretched length shrink together, so the speed stays the same
                double r0 = (double)trimLen0 / std::max<size_t>(1, trimVis0);
                long long lo = -(long long)std::min((double)trimIn0 / r0, (double)trimStart0), hi = (long long)trimVis0 - 1;
                long long delta = std::clamp(f - (long long)trimStart0, lo, hi);
                long long sd = std::llround(delta * r0);
                long long win = std::max(1LL, (long long)trimLen0 - sd);
                c.start = (size_t)((long long)trimStart0 + delta);
                c.trimIn = (size_t)std::max(0LL, (long long)trimIn0 + sd);
                c.trimLen = (size_t)win;
                long long vis = (long long)trimVis0 - delta;
                c.stretchLen = vis == win ? 0 : (size_t)vis;
            } else {
                if (timeStretch) {
                    // stretch: the window plays across the length the mouse sets (snapped to the grid if Snap is on), pitch kept
                    long long vis = std::clamp(f - (long long)trimStart0, std::max(1LL, (long long)trimLen0 / 8), (long long)trimLen0 * 8);
                    c.stretchLen = vis == (long long)trimLen0 ? 0 : (size_t)vis;
                    c.keepPitch = true;
                } else {
                    // truncate: cut the end at the mouse, no stretch
                    c.stretchLen = 0;
                    c.trimLen = (size_t)std::clamp(f - (long long)trimStart0, 1LL, (long long)(trimFull - trimIn0));
                }
            }
            mtModified = true;
        }
    }

    float x = xOf(cursorFrame());
    float rowsH = trackTop((int)tracks.size());
    if (x >= laneX) d->AddRectFilled(ImVec2(x, top.y), ImVec2(x + 1.5f, top.y + rowsH), AMBER);
    // horizontal scroll bar under the lanes: a real child window with its own bar, kept in step with scrollSec
    float barH = ImGui::GetStyle().ScrollbarSize + 2;
    ImGui::SetCursorScreenPos(ImVec2(laneX, top.y + rowsH));
    float barW = std::max(10.0f, top.x + width - 14 - laneX);      // the lanes' width
    ImGui::BeginChild("hscroll", ImVec2(barW, barH), false,
                      ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::Dummy(ImVec2(std::max(barW, total * pps), 1));
    static float lastBarX = 0;
    float cur = ImGui::GetScrollX();
    if (std::fabs(cur - lastBarX) > 0.5f) scrollSec = std::max(0.0f, cur / pps);   // the bar was dragged
    ImGui::SetScrollX(scrollSec * pps);
    lastBarX = scrollSec * pps;
    ImGui::EndChild();
    ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + rowsH + barH));
    ImGui::Dummy(ImVec2(1, 1));
    ImGui::EndChild();
    refreshVoices();
}
