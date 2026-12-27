// Autosave: every few minutes, unsaved work is copied to ~/.config/cool-edit/autosave/current.
// Your own files are never touched. At start-up the previous run's copy moves to .../recovered.
#include "app.h"

static std::string root() {
    const char* home = std::getenv("HOME");
    return std::string(home ? home : ".") + "/.config/cool-edit/autosave";
}
std::string recoveredProject() { return root() + "/recovered/project.zip"; }

void autosaveStart() {
    std::error_code ec;
    if (!std::filesystem::exists(root() + "/current", ec)) return;
    std::filesystem::remove_all(root() + "/recovered", ec);
    std::filesystem::rename(root() + "/current", root() + "/recovered", ec);
}

void autosaveNow() {
    std::string dir = root() + "/current";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec) { status = "Autosave failed"; return; }
    int made = 0;
    if (unsavedProject()) made += writeProject(dir + "/project.zip");
    for (auto& d : docs) {
        if (!d->modified || !length(d->song)) continue;
        std::vector<float> flat;
        for (auto& c : d->song) flat.insert(flat.end(), c.src->begin() + c.start * 2, c.src->begin() + (c.start + c.len) * 2);
        made += writeWav(dir + "/wave-" + std::to_string(d->id) + ".wav", flat.data(), flat.size() / 2, d->channels, d->rate, true);
    }
    if (made) status = "Autosaved";
}

void autosaveTick() {
    static Uint32 last = SDL_GetTicks();
    if (!autosaveOn || recording) return;
    if (SDL_GetTicks() - last < (Uint32)std::max(1, autosaveMins) * 60000u) return;
    last = SDL_GetTicks();
    autosaveNow();
}
