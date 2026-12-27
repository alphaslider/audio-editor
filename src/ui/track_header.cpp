// The control strip to the left of each track: colour stripe, name, M S R, colour picker, VOL and PAN knobs.
#include "app.h"

static bool toggle(const char* label, bool on, ImU32 colour, const char* tip) {
    ImGui::PushStyleColor(ImGuiCol_Button, on ? colour : IM_COL32(34, 36, 40, 255));
    ImGui::PushStyleColor(ImGuiCol_Text, on ? IM_COL32(255, 255, 255, 255) : IM_COL32(215, 220, 225, 255));   // light on the dark button
    bool hit = ImGui::Button(label, ImVec2(22, 22));
    ImGui::PopStyleColor(2);
    ImGui::SetItemTooltip("%s", tip);
    return hit;
}

// Rotary knob: drag up or down to turn, double-click to reset.
bool knob(const char* id, const char* name, float* v, float lo, float hi, float reset, const char* fmt) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetCursorScreenPos(), c(p.x + 15, p.y + 15);
    ImGui::InvisibleButton(id, ImVec2(30, 30));
    bool changed = false;
    if (ImGui::IsItemActive() && ImGui::GetIO().MouseDelta.y != 0) {
        *v = std::clamp(*v - ImGui::GetIO().MouseDelta.y * (hi - lo) / 150, lo, hi); changed = true;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) { *v = reset; changed = true; }
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) ImGui::SetTooltip(fmt, *v);
    float angle = (0.75f + 1.5f * (*v - lo) / (hi - lo)) * 3.14159265f;
    d->AddCircleFilled(c, 13, LO);
    d->AddCircleFilled(c, 10.5f, shade(METAL, 1.6f));
    d->AddCircle(c, 10.5f, HI);
    d->AddLine(c, ImVec2(c.x + std::cos(angle) * 10, c.y + std::sin(angle) * 10), AMBER, 2.5f);
    d->AddText(ImVec2(c.x - ImGui::CalcTextSize(name).x / 2, p.y + 30), LABEL, name);
    return changed;
}

void trackHeader(int t, ImVec2 a, ImVec2 b) {
    Track& tr = tracks[t];
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImU32 col = trackColour(t);
    bool selected = t == selTrack;

    // brushed-metal gradient, selected tint, colour stripe
    d->AddRectFilledMultiColor(a, b, shade(METAL, 1.2f), shade(METAL, 1.2f), shade(METAL, 0.78f), shade(METAL, 0.78f));
    if (selected) d->AddRectFilled(a, b, IM_COL32(255, 190, 80, 30));
    d->AddRectFilled(a, ImVec2(a.x + 6, b.y), col);
    d->AddRectFilled(ImVec2(a.x + 6, a.y), ImVec2(a.x + 8, b.y), shade(col, 1.35f));
    bevel(d, a, b, false);

    ImGui::SetCursorScreenPos(ImVec2(a.x + 14, a.y + 8));
    ImGui::TextUnformatted(tr.name.c_str());
    if (ImGui::IsItemClicked()) { selTrack = t; selClip = -1; groupSel.clear(); }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) requestRename(t);

    ImGui::SetCursorScreenPos(ImVec2(a.x + 14, a.y + 38));
    if (toggle("M", tr.mute, IM_COL32(190, 130, 20, 255), "Mute")) { tr.mute = !tr.mute; mtModified = true; }
    ImGui::SameLine(0, 3);
    if (toggle("S", tr.solo, IM_COL32(40, 140, 80, 255), "Solo")) { tr.solo = !tr.solo; mtModified = true; }
    ImGui::SameLine(0, 3);
    if (toggle("R", armed == t, IM_COL32(200, 50, 40, 255), "Record to this track") && !recording) armed = selTrack = t;

    // colour picker: a square beside M S R
    ImGui::SameLine(0, 9);
    ImVec2 sw = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("swatch", ImVec2(22, 22));
    ImGui::SetItemTooltip("Track colour");
    if (ImGui::IsItemClicked()) ImGui::OpenPopup("palette");
    d->AddRectFilled(sw, ImVec2(sw.x + 22, sw.y + 22), LO);
    d->AddRectFilled(ImVec2(sw.x + 2, sw.y + 2), ImVec2(sw.x + 20, sw.y + 20), col);
    bevel(d, sw, ImVec2(sw.x + 22, sw.y + 22), false);
    if (ImGui::BeginPopup("palette")) {
        ImGui::TextUnformatted(("Colour for " + tr.name).c_str());
        ImVec4 c = ImGui::ColorConvertU32ToFloat4(col);
        ImGui::SetNextItemWidth(200);
        if (ImGui::ColorPicker3("##wheel", &c.x, ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview |
                                                 ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel)) {
            tr.colour = ImGui::ColorConvertFloat4ToU32(c); mtModified = true;
        }
        ImGui::EndPopup();
    }

    ImGui::SetCursorScreenPos(ImVec2(b.x - 70, a.y + 14));
    mtModified |= knob("vol", "VOL", &tr.db, -36, 6, 0, "%.1f dB");
    ImGui::SetCursorScreenPos(ImVec2(b.x - 36, a.y + 14));
    mtModified |= knob("pan", "PAN", &tr.pan, -1, 1, 0, "pan %.2f");
}
