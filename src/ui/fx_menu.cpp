// FX menu, settings popup, preview and apply. Lists whatever is registered in src/fx/.
#include "app.h"
#include "../fx/effect.h"

static int chosen = -1;
static float values[MAX_PARAMS];
static bool openPopup = false;
static char irPath[1024] = "";               // impulse response path typed into the popup
static std::string irStatus;                 // result of the last load, shown in the popup
static char presetPath[1024] = "";           // .ctfx preset path typed into the popup

// A convolution reverb reports "No impulse response loaded" until a file is in place
static bool missingFile(const Effect& e) {
    return e.loadFile && e.info && std::string(e.info()).rfind("No impulse", 0) == 0;
}

// Loads an impulse response into the effect and reports the result
static bool loadImpulse(const Effect& e, const char* path) {
    if (e.loadFile(path)) { irStatus = std::string("Loaded ") + path; status = irStatus; return true; }
    irStatus = std::string("Could not read ") + path + " (it must be a WAV file)";
    status = irStatus;
    return false;
}

// Called by the file dialog. The Effect popup is reopened afterwards, so the two never nest.
static bool browseImpulse(const char* path) {
    bool ok = loadImpulse(effects()[chosen], path);
    openPopup = true;
    return ok;
}

// The target is the selection, or the whole file if nothing is selected
static bool target(size_t& a, size_t& b) {
    Doc& d = D();
    size_t total = length(d.song);
    a = d.selA; b = d.selB;
    if (b <= a) { a = 0; b = total; }
    return b > a;
}
static size_t tailFor(const Effect& e, const float* v) { return e.tail ? e.tail(D().rate, v) : 0; }

// Copies the target plus room for the effect's tail, and runs the effect on it
static std::shared_ptr<std::vector<float>> render(const Effect& e, const float* v, size_t a, size_t b, size_t tail) {
    Doc& d = D();
    auto audio = std::make_shared<std::vector<float>>();
    for (auto& c : slice(d.song, a, b))
        audio->insert(audio->end(), c.src->begin() + c.start * 2, c.src->begin() + (c.start + c.len) * 2);
    std::vector<float> dry(*audio);                 // the original, before the effect
    audio->resize(audio->size() + tail * 2, 0.0f);
    e.process(*audio, d.rate, v);
    // a muted channel is left alone by the effect (and gets no tail)
    size_t n = dry.size() / 2;
    for (size_t i = 0; i < audio->size() / 2; i++)
        for (int ch = 0; ch < 2; ch++) {
            if (!(ch == 0 ? muteL.load() : muteR.load())) continue;
            (*audio)[i * 2 + ch] = i < n ? dry[i * 2 + ch] : 0.0f;
        }
    return audio;
}

// Replaces the target with the result. A reverb's tail makes the file longer, so later audio moves along.
void applyEffect(const Effect& e, const float* v) {
    size_t a, b;
    if (!target(a, b)) return;
    size_t tail = tailFor(e, v);
    auto audio = render(e, v, a, b, tail);
    int channels = D().channels;
    replace(a, b, {{audio, 0, audio->size() / 2}}, channels);
    D().selA = a;
    D().selB = a + audio->size() / 2 - tail;
    status = std::string("Applied ") + e.name;
}

// Live preview: loops the effected audio (up to 10 seconds of it) and re-renders while the settings change
static bool live = false;
static float heard[MAX_PARAMS];
static Uint64 lastRender = 0;
static double renderMs = 0;

static std::shared_ptr<std::vector<float>> renderPreview(const Effect& e, const float* v) {
    size_t a, b;
    if (!target(a, b)) return nullptr;
    Doc& d = D();
    if (d.selB <= d.selA && d.selA < b) a = d.selA;                     // no selection: start at the cursor
    b = std::min(b, a + (size_t)d.rate * 10);
    Uint64 t0 = SDL_GetPerformanceCounter();
    auto audio = render(e, v, a, b, std::min(tailFor(e, v), (size_t)d.rate * 3));
    lastRender = SDL_GetPerformanceCounter();
    renderMs = (lastRender - t0) * 1000.0 / SDL_GetPerformanceFrequency();
    std::copy(v, v + MAX_PARAMS, heard);
    return audio;
}

static void preview(const Effect& e, const float* v) {
    if (missingFile(e)) { status = "Load an impulse response first"; return; }
    stop();
    auto audio = renderPreview(e, v);
    if (!audio) { status = "Nothing to preview"; return; }
    if (!ensureDevice(D().rate)) return;
    size_t len = audio->size() / 2;
    SDL_LockAudioDevice(dev);
    playing_song = {{audio, 0, len}};
    playStart = 0; playEnd = len; playPos = 0;
    mtPlaying = false; startOff = 0;
    fed = lastBlock = 0; stamp = SDL_GetPerformanceCounter();
    previewLoop = true; playing = true; live = true;
    SDL_UnlockAudioDevice(dev);
    status = std::string("Previewing ") + e.name;
}

// While the preview runs, swap in a fresh render when a knob has moved. Playback carries on where it was.
static void refreshPreview(const Effect& e, const float* v) {
    if (!playing || !previewLoop) { live = false; return; }
    if (std::equal(v, v + MAX_PARAMS, heard)) return;
    double since = (SDL_GetPerformanceCounter() - lastRender) * 1000.0 / SDL_GetPerformanceFrequency();
    if (since < std::max(50.0, renderMs * 2)) return;                   // slow effects update less often
    auto audio = renderPreview(e, v);
    if (!audio || audio->empty()) return;
    size_t len = audio->size() / 2;
    SDL_LockAudioDevice(dev);
    playing_song = {{audio, 0, len}};
    playEnd = len;
    if (playPos >= len) playPos = 0;
    SDL_UnlockAudioDevice(dev);
}

void fxMenu() {
    if (!ImGui::BeginMenu("FX", !recording && length(D().song) > 0)) return;
    for (int i = 0; i < (int)effects().size(); i++)
        if (ImGui::MenuItem(effects()[i].name)) {
            chosen = i; openPopup = true;
            std::snprintf(presetPath, sizeof presetPath, "%s/%s.ctfx", presetDir().c_str(), effects()[i].name);
            for (size_t p = 0; p < effects()[i].params.size() && p < MAX_PARAMS; p++)
                values[p] = effects()[i].params[p].def;
        }
    ImGui::EndMenu();
}

void fxPopup() {
    if (openPopup) { ImGui::OpenPopup("Effect"); openPopup = false; }
    if (!ImGui::BeginPopupModal("Effect", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    const Effect& e = effects()[chosen];
    ImGui::TextUnformatted(e.name);
    ImGui::TextDisabled(D().selB > D().selA ? "Applies to the selection" : "Applies to the whole file");
    if (std::string(e.name) == "Parametric EQ") {
        eqCurve("fxcurve", values, D().rate, true, nullptr);
        ImGui::TextDisabled("Drag dots or draw. Wheel = Q. Double-click = zero.");
    }
    for (size_t p = 0; p < e.params.size() && p < MAX_PARAMS; p++)
        ImGui::SliderFloat(e.params[p].name, &values[p], e.params[p].min, e.params[p].max, "%.2f");
    if (e.info) ImGui::TextDisabled("%s", e.info());
    ImGui::Separator();
    ImGui::TextUnformatted("Preset (.ctfx)");
    ImGui::SetNextItemWidth(360);
    ImGui::InputText("##fxpreset", presetPath, sizeof presetPath);
    ImGui::SameLine();
    if (ImGui::Button("Save##fx")) {
        std::string path = presetPath;
        status = savePreset(path, e.name, values, (int)e.params.size()) ? "Saved preset " + path : "Could not save " + path;
    }
    ImGui::SameLine();
    if (ImGui::Button("Load##fx")) {
        std::string err;
        if (loadPreset(presetPath, e.name, values, (int)e.params.size(), err)) status = "Loaded preset";
        else status = err;
    }
    if (muteL && muteR) ImGui::TextDisabled("Both channels are muted: the effect will skip them");
    else if (muteL || muteR) ImGui::TextDisabled("%s channel is muted: the effect will skip it", muteL ? "Left" : "Right");
    if (e.loadFile) {
        ImGui::Separator();
        ImGui::TextUnformatted("Impulse response (WAV file)");
        ImGui::SetNextItemWidth(360);
        ImGui::InputText("##ir", irPath, sizeof irPath);
        ImGui::SameLine();
        if (ImGui::Button("Load")) loadImpulse(e, irPath);
        ImGui::SameLine();
        if (ImGui::Button("Browse...")) {        // closes this popup; the file dialog reopens it
            ImGui::CloseCurrentPopup();
            askFile(false, browseImpulse, "");
        }
        if (!irStatus.empty()) ImGui::TextDisabled("%s", irStatus.c_str());
    }
    ImGui::Separator();
    if (live) refreshPreview(e, values);
    if (ImGui::Button("Preview")) preview(e, values);
    ImGui::SameLine();
    if (ImGui::Button("Stop")) stop();
    ImGui::SameLine();
    if (ImGui::Button("Apply")) {
        if (missingFile(e)) status = "Load an impulse response first";
        else { stop(); applyEffect(e, values); ImGui::CloseCurrentPopup(); }
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) { stop(); ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
}
