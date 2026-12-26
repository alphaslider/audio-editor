// Track names: the prompt when adding a track, and renaming by double-clicking a track's name.
#include "app.h"
#include <cstdio>

static bool newOpen = false, renameOpen = false;
static int renameIdx = -1;
static char nameBuf[64] = "";

void requestNewTrack() {
    if (!askTrackName) { mtSnapshot(); addTrack(); return; }
    snprintf(nameBuf, sizeof nameBuf, "Track %zu", tracks.size() + 1);
    newOpen = true;
}

void requestRename(int t) {
    if (t < 0 || t >= (int)tracks.size()) return;
    renameIdx = t;
    snprintf(nameBuf, sizeof nameBuf, "%s", tracks[t].name.c_str());
    renameOpen = true;
}

void trackNameDialog() {
    if (newOpen) { newOpen = false; ImGui::OpenPopup("New Track"); }
    if (renameOpen) { renameOpen = false; ImGui::OpenPopup("Rename Track"); }

    if (ImGui::BeginPopupModal("New Track", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Name the new track");
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        bool enter = ImGui::InputText("##newname", nameBuf, sizeof nameBuf, ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::Button("Create", ImVec2(100, 0)) || enter) {
            mtSnapshot(); addTrack();
            if (nameBuf[0]) tracks.back().name = nameBuf;
            selTrack = (int)tracks.size() - 1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }

    if (ImGui::BeginPopupModal("Rename Track", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Rename track");
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        bool enter = ImGui::InputText("##rename", nameBuf, sizeof nameBuf, ImGuiInputTextFlags_EnterReturnsTrue);
        if (ImGui::Button("Rename", ImVec2(100, 0)) || enter) {
            if (renameIdx >= 0 && renameIdx < (int)tracks.size() && nameBuf[0]) {
                mtSnapshot(); tracks[renameIdx].name = nameBuf;
            }
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(100, 0))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
