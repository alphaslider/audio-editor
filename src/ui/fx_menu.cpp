// FX menu, settings popup, preview and apply. Lists whatever is registered in src/fx/.
#include "app.h"
#include "../fx/effect.h"

static int chosen = -1;
static float values[MAX_PARAMS];
static bool openPopup = false;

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
    audio->resize(audio->size() + tail * 2, 0.0f);
    e.process(*audio, d.rate, v);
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

// Plays the result without changing the document
static void preview(const Effect& e, const float* v) {
    size_t a, b;
    if (!target(a, b)) { status = "Nothing to preview"; return; }
    Doc& d = D();
    size_t tail = tailFor(e, v);
    auto audio = render(e, v, a, b, tail);
    stop();
    if (!ensureDevice(d.rate)) return;
    size_t len = audio->size() / 2;
    SDL_LockAudioDevice(dev);
    playing_song = {{audio, 0, len}};
    playStart = 0; playEnd = len; playPos = 0;
    mtPlaying = false; startOff = 0;
    fed = lastBlock = 0; stamp = SDL_GetPerformanceCounter();
    playing = true;
    SDL_UnlockAudioDevice(dev);
    status = std::string("Previewing ") + e.name;
}

void fxMenu() {
    if (!ImGui::BeginMenu("FX", !recording && length(D().song) > 0)) return;
    for (int i = 0; i < (int)effects().size(); i++)
        if (ImGui::MenuItem(effects()[i].name)) {
            chosen = i; openPopup = true;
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
    for (size_t p = 0; p < e.params.size() && p < MAX_PARAMS; p++)
        ImGui::SliderFloat(e.params[p].name, &values[p], e.params[p].min, e.params[p].max, "%.2f");
    if (e.info) ImGui::TextDisabled("%s", e.info());
    if (e.loadFile && ImGui::Button("Load impulse response...")) askFile(false, e.loadFile, "");
    ImGui::Separator();
    if (ImGui::Button("Preview")) preview(e, values);
    ImGui::SameLine();
    if (ImGui::Button("Stop")) stop();
    ImGui::SameLine();
    if (ImGui::Button("Apply")) { stop(); applyEffect(e, values); ImGui::CloseCurrentPopup(); }
    ImGui::SameLine();
    if (ImGui::Button("Cancel")) { stop(); ImGui::CloseCurrentPopup(); }
    ImGui::EndPopup();
}
