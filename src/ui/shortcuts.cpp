#include "app.h"

void keys() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) return;
    auto hit = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    if (hit(ImGuiKey_Space)) togglePlay();
    if (recording) return;
    if (mtMode) { mtKeys(); return; }
    if (hit(ImGuiKey_L)) looping = !looping;
    if (hit(ImGuiKey_R)) { if (recording) record(); else recDialogOpen = true; }
    if (hit(ImGuiKey_Home)) rewindAll();
    if (hit(ImGuiKey_Delete)) deleteSel();
    if (!io.KeyCtrl) return;
    if (hit(ImGuiKey_T)) { stop(); newDoc(); }
    if (hit(ImGuiKey_W)) askClose(current);
    if (hit(ImGuiKey_O)) wantOpen = true;
    if (hit(ImGuiKey_S)) { if (io.KeyShift) wantSaveAs = length(D().song) > 0; else doSave(); }
    if (hit(ImGuiKey_Q)) askQuit();
    if (hit(ImGuiKey_A)) selectAll();
    if (hit(ImGuiKey_X)) cutSel();
    if (hit(ImGuiKey_C)) copySel();
    if (hit(ImGuiKey_V)) paste();
    if (hit(ImGuiKey_Z)) history(D().undo, D().redo);
    if (hit(ImGuiKey_Y)) history(D().redo, D().undo);
}

void mtKeys() {
    ImGuiIO& io = ImGui::GetIO();
    auto hit = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    if (hit(ImGuiKey_L)) { looping = !looping; if (playing) { mtStop(); mtPlay(); } }
    if (hit(ImGuiKey_R)) { if (recording) record(); else recDialogOpen = true; }
    if (hit(ImGuiKey_Home)) rewindAll();
    if (hit(ImGuiKey_Delete)) mtDelete();
    if (hit(ImGuiKey_Enter) && hasSel()) editClip(tracks[selTrack].clips[selClip].doc);
    if (!io.KeyCtrl) { if (hit(ImGuiKey_S)) splitClip(); return; }
    if (hit(ImGuiKey_Z)) mtHistory(mtUndo, mtRedo);
    if (hit(ImGuiKey_X)) mtCut();
    if (hit(ImGuiKey_A)) mtSelectAll();
    if (hit(ImGuiKey_Y)) mtHistory(mtRedo, mtUndo);
    if (hit(ImGuiKey_C)) mtCopy();
    if (hit(ImGuiKey_V)) mtPasteAt(cursorFrame());
    if (hit(ImGuiKey_D)) mtDuplicate();
    if (hit(ImGuiKey_T)) { mtSnapshot(); addTrack(); }
    if (hit(ImGuiKey_S)) mtSave(io.KeyShift);
    if (hit(ImGuiKey_O) && !mtModified) askFile(false, loadProject, "");
    if (hit(ImGuiKey_I)) askFile(false, importWav, "");
    if (hit(ImGuiKey_E)) askFile(true, exportMix, "mix.wav");
    if (hit(ImGuiKey_Q)) askQuit();
}
