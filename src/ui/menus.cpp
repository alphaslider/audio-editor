#include "app.h"

void menus() {
    bool has = length(D().song) > 0, sel = D().selB > D().selA;
    if (!ImGui::BeginMainMenuBar()) return;
    if (mtMode) { mtMenus(); ImGui::EndMainMenuBar(); return; }
    if (ImGui::BeginMenu("File", !recording)) {
        if (ImGui::MenuItem("New Tab", "Ctrl+T")) { stop(); newDoc(); }
        if (ImGui::MenuItem("Open...", "Ctrl+O")) wantOpen = true;
        if (ImGui::MenuItem("Save", "Ctrl+S", false, has)) doSave();
        if (ImGui::MenuItem("Save As...", "Ctrl+Shift+S", false, has)) wantSaveAs = true;
        if (ImGui::MenuItem("Close Tab", "Ctrl+W")) askClose(current);
        ImGui::Separator();
        if (ImGui::MenuItem("Quit", "Ctrl+Q")) askQuit();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit", !recording)) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !D().undo.empty())) history(D().undo, D().redo);
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !D().redo.empty())) history(D().redo, D().undo);
        ImGui::Separator();
        if (ImGui::MenuItem("Cut", "Ctrl+X", false, sel)) cutSel();
        if (ImGui::MenuItem("Copy", "Ctrl+C", false, sel)) copySel();
        if (ImGui::MenuItem("Paste", "Ctrl+V", false, !clipboard.clips.empty())) paste();
        if (ImGui::MenuItem("Delete", "Del", false, sel)) deleteSel();
        ImGui::Separator();
        if (ImGui::MenuItem("Select All", "Ctrl+A", false, has)) selectAll();
        ImGui::EndMenu();
    }
    fxMenu();
    if (ImGui::BeginMenu("Options", !recording)) {
        if (ImGui::MenuItem("Preferences...")) prefsOpen = true;
        if (ImGui::MenuItem("Autosave", nullptr, &autosaveOn)) savePrefs();
        if (ImGui::BeginMenu("Wave Colour")) {
            ImVec4 c = ImGui::ColorConvertU32ToFloat4(waveColour ? waveColour : GREEN);
            ImGui::SetNextItemWidth(220);
            if (ImGui::ColorPicker3("##wave", &c.x, ImGuiColorEditFlags_PickerHueWheel | ImGuiColorEditFlags_NoSidePreview |
                                                    ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel))
                waveColour = ImGui::ColorConvertFloat4ToU32(c);
            if (ImGui::IsItemDeactivatedAfterEdit()) savePrefs();
            if (ImGui::MenuItem("Default green")) { waveColour = 0; savePrefs(); }
            ImGui::EndMenu();
        }
        ImGui::EndMenu();
    }
    ImGui::EndMainMenuBar();
}

void mtMenus() {
    if (ImGui::BeginMenu("File", !recording)) {
        if (ImGui::MenuItem("New Project", nullptr, false, !mtModified)) mtInit();
        if (ImGui::MenuItem("Open Project...", "Ctrl+O", false, !mtModified)) askFile(false, loadProject, "");
        if (ImGui::MenuItem("Save Project", "Ctrl+S")) mtSave(false);
        if (ImGui::MenuItem("Save Project As...", "Ctrl+Shift+S")) mtSave(true);
        ImGui::Separator();
        if (ImGui::MenuItem("Import WAV or MP3 to Track...", "Ctrl+I")) askFile(false, importWav, "");
        if (ImGui::MenuItem("Export Mixdown...", "Ctrl+E", false, projectEnd() > 0)) askFile(true, exportMix, "mix.wav");
        if (ImGui::MenuItem("Quit", "Ctrl+Q")) askQuit();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit", !recording)) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !mtUndo.empty())) mtHistory(mtUndo, mtRedo);
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !mtRedo.empty())) mtHistory(mtRedo, mtUndo);
        ImGui::Separator();
        if (ImGui::MenuItem("Edit Clip", "Enter", false, hasSel())) { bakeClip(tracks[selTrack].clips[selClip]); editClip(tracks[selTrack].clips[selClip].doc); }
        if (ImGui::MenuItem("Split at Playhead", "S", false, hasSel())) splitClip();
        if (ImGui::MenuItem("Cut Clips", "Ctrl+X", false, hasSelection())) mtCut();
        if (ImGui::MenuItem("Copy Clips", "Ctrl+C", false, hasSelection())) mtCopy();
        if (ImGui::MenuItem("Paste at Playhead", "Ctrl+V", false, !mtClip.empty())) mtPasteAt(cursorFrame());
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, hasSelection())) mtDuplicate();
        if (ImGui::MenuItem("Delete Clips", "Del", false, hasSelection())) mtDelete();
        ImGui::Separator();
        if (ImGui::MenuItem("Select All Clips", "Ctrl+A")) mtSelectAll();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Track", !recording)) {
        if (ImGui::MenuItem("Add Track", "Ctrl+T")) requestNewTrack();
        if (ImGui::MenuItem("Delete Selected Track", nullptr, false, tracks.size() > 1)) deleteTrack();
        ImGui::Separator();
        if (ImGui::MenuItem("EQ for Selected Track...", nullptr, false, selTrack >= 0)) eqOpen(selTrack);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Options", !recording)) {
        if (ImGui::MenuItem("Session Specs...", nullptr, false, !recording)) openSessionSpecs();
        if (ImGui::MenuItem("Preferences...")) prefsOpen = true;
        if (ImGui::MenuItem("Autosave", nullptr, &autosaveOn)) savePrefs();
        std::error_code ec;
        if (ImGui::MenuItem("Recover Autosaved Project", nullptr, false,
                            !mtModified && std::filesystem::exists(recoveredProject(), ec)))
            if (loadProject(recoveredProject().c_str())) { projectPath.clear(); mtModified = true; }
        ImGui::EndMenu();
    }
}

void doSave() {
    if (!length(D().song)) return;
    if (D().savePath.empty()) wantSaveAs = true; else save(D().savePath.c_str());
}

void mtSave(bool as) {
    if (!as && !projectPath.empty()) saveProject(projectPath.c_str());
    else askFile(true, saveProject, projectPath.empty() ? "song.zip" : projectPath);
}

void removeTab(int i) {
    stop();
    docs.erase(docs.begin() + i);
    if (docs.empty()) newDoc();
    current = std::min(i, (int)docs.size() - 1); selectTab = D().id;
}

void askClose(int i) { if (recording) return; if (docs[i]->modified) closing = i; else removeTab(i); }

void askQuit() {
    stopAll();
    for (auto& d : docs) if (d->modified) { wantQuit = true; return; }
    if (unsavedProject()) { wantQuit = true; return; }
    quit = true;
}

void askFile(bool saving, std::function<bool(const char*)> action, const std::string& suggest) {
    dialogAction = action; dialogSuggest = suggest; (saving ? wantSaveAs : wantOpen) = true;
}
