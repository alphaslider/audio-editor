// Track EQ: a floating window with a live curve, five bands and presets. Drag it by its title bar.
#include "app.h"
#include "dsp/eq.h"

int eqTrack = -1;

void eqOpen(int t) { eqTrack = t; }

void eqWindow() {
    if (eqTrack < 0 || eqTrack >= (int)tracks.size()) { eqTrack = -1; return; }
    Track& t = tracks[eqTrack];
    static const char* names[EQ_BANDS] = {"Low shelf", "Band 2", "Band 3", "Band 4", "High shelf"};
    static char presetPath[1024] = "";
    static int lastTrack = -1;
    if (presetPath[0] == 0 || lastTrack != eqTrack) {        // default preset path, per track
        std::snprintf(presetPath, sizeof presetPath, "%s/track-eq.ctfx", presetDir().c_str());
        lastTrack = eqTrack;
    }

    bool open = true;
    ImGui::SetNextWindowSize(ImVec2(470, 0), ImGuiCond_FirstUseEver);
    std::string title = "EQ - " + t.name + "###trackeq";     // ### keeps the window's place when the name changes
    bool show = ImGui::Begin(title.c_str(), &open, ImGuiWindowFlags_AlwaysAutoResize);
    if (show) {
        if (ImGui::Checkbox("EQ on", &t.eq.on)) mtModified = true;
        ImGui::SameLine(120);
        if (ImGui::Button("Flat")) { mtSnapshot(); EqSettings def; std::copy(def.v, def.v + EQ_PARAMS, t.eq.v); }

        // the curve: drag the dots or draw on it
        bool started = false, changed = false;
        EqSettings before = t.eq;
        changed = eqCurve("curve", t.eq.v, SR, t.eq.on, &started);
        if (started) { EqSettings now = t.eq; t.eq = before; mtSnapshot(); t.eq = now; }   // undo goes back to before the drag
        if (changed) { t.eq.on = true; mtModified = true; }
        ImGui::TextDisabled("Drag dots or draw. Wheel = Q. Double-click = zero.");
        if (ImGui::Button(playing ? "Stop##eq" : "Play##eq")) togglePlay();

        // bands: frequency, gain, Q
        for (int k = 0; k < EQ_BANDS; k++) {
            ImGui::PushID(k);
            ImGui::TextUnformatted(names[k]); ImGui::SameLine(96);
            ImGui::SetNextItemWidth(118);
            if (ImGui::SliderFloat("##hz", &t.eq.v[k * 3], EQ_HZ[k][0], EQ_HZ[k][1], "%.0f Hz", ImGuiSliderFlags_Logarithmic)) { mtModified = true; t.eq.on = true; }
            if (ImGui::IsItemActivated()) mtSnapshot();
            ImGui::SameLine();
            ImGui::SetNextItemWidth(118);
            if (ImGui::SliderFloat("##db", &t.eq.v[k * 3 + 1], -18, 18, "%.1f dB")) { mtModified = true; t.eq.on = true; }
            if (ImGui::IsItemActivated()) mtSnapshot();
            ImGui::SameLine();
            ImGui::SetNextItemWidth(104);
            if (ImGui::SliderFloat("##q", &t.eq.v[k * 3 + 2], 0.1f, EQ_QMAX[k], "Q %.2f", ImGuiSliderFlags_Logarithmic)) { mtModified = true; t.eq.on = true; }
            if (ImGui::IsItemActivated()) mtSnapshot();
            ImGui::PopID();
        }

        // presets: plain .ctfx files, the same ones the wave-editor EQ uses
        ImGui::Separator();
        ImGui::TextUnformatted("Preset (.ctfx)");
        ImGui::SetNextItemWidth(360);
        ImGui::InputText("##eqpreset", presetPath, sizeof presetPath);
        ImGui::SameLine();
        if (ImGui::Button("Save")) {
            std::string path = presetPath;
            status = savePreset(path, "Parametric EQ", t.eq.v, EQ_PARAMS) ? "Saved preset " + path : "Could not save " + path;
        }
        ImGui::SameLine();
        if (ImGui::Button("Load")) {
            std::string err;
            mtSnapshot();
            if (loadPreset(presetPath, "Parametric EQ", t.eq.v, EQ_PARAMS, err)) { mtModified = true; status = "Loaded preset"; }
            else status = err;
        }
    }
    ImGui::End();
    if (!open) eqTrack = -1;
}
