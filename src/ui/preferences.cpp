// Preferences dialog: name prompts, and which audio devices the editor uses.
#include "app.h"
#include <vector>

bool prefsOpen = false;
static std::vector<std::string> outNames, inNames;   // device lists, refreshed when the dialog opens

static std::vector<std::string> devices(int capture) {
    std::vector<std::string> names;
    int n = SDL_GetNumAudioDevices(capture);
    for (int i = 0; i < n; i++) if (const char* s = SDL_GetAudioDeviceName(i, capture)) names.push_back(s);
    return names;
}

// Combo over "System default" + the devices SDL can see. Returns true when the choice changes.
static bool devicePicker(const char* label, const char* id, std::string& value, const std::vector<std::string>& names) {
    int idx = 0;
    for (size_t i = 0; i < names.size(); i++) if (names[i] == value) idx = (int)i + 1;
    std::string preview = value.empty() ? "System default" : (idx ? value : value + " (not found)");
    ImGui::TextUnformatted(label);
    ImGui::SameLine(150);
    ImGui::SetNextItemWidth(420);
    bool changed = false;
    if (ImGui::BeginCombo(id, preview.c_str())) {
        if (ImGui::Selectable("System default", value.empty())) { value.clear(); changed = true; }
        for (size_t i = 0; i < names.size(); i++)
            if (ImGui::Selectable(names[i].c_str(), (int)i + 1 == idx)) { value = names[i]; changed = true; }
        ImGui::EndCombo();
    }
    return changed;
}

void preferencesDialog() {
    if (prefsOpen) {
        prefsOpen = false;
        outNames = devices(0); inNames = devices(1);
        ImGui::OpenPopup("Preferences");
    }
    ImGui::SetNextWindowSize(ImVec2(620, 0), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("Preferences", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextUnformatted("Multitrack");
    ImGui::Separator();
    if (ImGui::Checkbox("Ask for a name when adding a track", &askTrackName)) savePrefs();

    ImGui::SetNextItemWidth(160);
    ImGui::SliderFloat("Metronome volume", &metroVol, 0.0f, 1.0f, "%.2f");
    if (ImGui::IsItemDeactivatedAfterEdit()) savePrefs();

    ImGui::Spacing();
    ImGui::TextUnformatted("Autosave");
    ImGui::Separator();
    if (ImGui::Checkbox("Autosave unsaved work", &autosaveOn)) savePrefs();
    ImGui::SetNextItemWidth(120);
    if (ImGui::InputInt("Minutes between saves", &autosaveMins)) { autosaveMins = std::clamp(autosaveMins, 1, 30); savePrefs(); }
    ImGui::TextDisabled("Copies go to ~/.config/cool-edit/autosave. Your own files are not touched.");

    ImGui::Spacing();
    ImGui::TextUnformatted("Audio devices");
    ImGui::Separator();
    if (devicePicker("Output (playback)", "##out", outDevName, outNames)) { devRate = 0; savePrefs(); }
    if (devicePicker("Input (recording)", "##in", inDevName, inNames)) savePrefs();
    ImGui::TextDisabled("Changes apply the next time you play or record.");
    ImGui::TextDisabled("USB soundcards appear here when the system can see them.");
    if (ImGui::Button("Refresh device list")) { outNames = devices(0); inNames = devices(1); }

    ImGui::Separator();
    if (ImGui::Button("Close", ImVec2(120, 0))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}
