#include "app.h"

void confirmDialogs() {
    fxPopup();
    if (closing >= 0) ImGui::OpenPopup("Close tab?");
    if (ImGui::BeginPopupModal("Close tab?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("%s has unsaved changes.", docs[std::max(closing, 0)]->name.c_str());
        if (ImGui::Button("Discard")) { removeTab(closing); closing = -1; ImGui::CloseCurrentPopup(); }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) { closing = -1; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
    if (wantQuit) { ImGui::OpenPopup("Quit?"); wantQuit = false; }
    if (ImGui::BeginPopupModal("Quit?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("There are unsaved changes.");
        if (ImGui::Button("Quit anyway")) quit = true;
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

void fileDialog() {
    namespace fs = std::filesystem;
    static bool saving = false;
    static char name[1024] = "";
    static fs::path folder = fs::current_path();
    if (wantOpen || wantSaveAs) {
        saving = wantSaveAs; wantOpen = wantSaveAs = false;
        snprintf(name, sizeof name, "%s", saving ? (D().savePath.empty() ? (folder / "output.wav").string().c_str() : D().savePath.c_str()) : "");
        if (dialogAction) snprintf(name, sizeof name, "%s", !saving || dialogSuggest.empty() ? "" : (folder / dialogSuggest).string().c_str());
        ImGui::OpenPopup("File");
    }
    ImGui::SetNextWindowSize(ImVec2(520, 360), ImGuiCond_Appearing);
    if (!ImGui::BeginPopupModal("File")) return;
    ImGui::TextUnformatted(saving ? "Save as" : "Open");
    ImGui::BeginChild("list", ImVec2(0, -60), true);
    std::error_code ec;
    if (ImGui::Selectable("[..]", false, ImGuiSelectableFlags_DontClosePopups)) folder = folder.parent_path();
    std::vector<fs::path> entries;
    for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) entries.push_back(it->path());
    std::sort(entries.begin(), entries.end());
    for (auto& e : entries) {
        std::string file = e.filename().string(), ext = e.extension().string();
        bool isDir = fs::is_directory(e, ec);
        if (file.empty() || file[0] == '.' || (!isDir && SDL_strcasecmp(ext.c_str(), ".wav") && SDL_strcasecmp(ext.c_str(), ".mp3") && ext != ".zip")) continue;
        if (ImGui::Selectable((isDir ? "[" + file + "]" : file).c_str(), false, ImGuiSelectableFlags_DontClosePopups)) {
            if (isDir) folder = e; else snprintf(name, sizeof name, "%s", e.string().c_str());
        }
    }
    ImGui::EndChild();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputText("##name", name, sizeof name);
    if (ImGui::Button(saving ? "Save" : "Open") && name[0])
        if (dialogAction ? dialogAction(name) : saving ? save(name) : load(name)) { dialogAction = nullptr; ImGui::CloseCurrentPopup(); }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) { dialogAction = nullptr; ImGui::CloseCurrentPopup(); }
    ImGui::SameLine(); ImGui::TextUnformatted(status.c_str());
    ImGui::EndPopup();
}
