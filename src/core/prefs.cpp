// Preferences, saved between sessions in ~/.config/cool-edit/prefs.txt as simple key=value lines.
#include "app.h"
#include <filesystem>
#include <fstream>

bool askTrackName = true;     // ask for a name when adding a track
std::string outDevName, inDevName;   // audio device names; empty = system default

static std::string prefsPath() {
    const char* home = getenv("HOME");
    return std::string(home ? home : ".") + "/.config/cool-edit/prefs.txt";
}

void loadPrefs() {
    std::ifstream in(prefsPath());
    std::string line;
    while (std::getline(in, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq), v = line.substr(eq + 1);
        if (k == "askTrackName") askTrackName = v == "1";
        else if (k == "outDev") outDevName = v;
        else if (k == "inDev") inDevName = v;
        else if (k == "autosave") autosaveOn = v == "1";
        else if (k == "autosaveMins") autosaveMins = std::clamp(atoi(v.c_str()), 1, 30);
        else if (k == "metro") metroMode = std::clamp(atoi(v.c_str()), 0, 2);
        else if (k == "metroVol") metroVol = std::clamp((float)atof(v.c_str()), 0.0f, 1.0f);
        else if (k == "waveColour") waveColour = (unsigned)strtoul(v.c_str(), nullptr, 10);
    }
}

void savePrefs() {
    try {
        std::filesystem::create_directories(std::filesystem::path(prefsPath()).parent_path());
        std::ofstream out(prefsPath(), std::ios::trunc);
        out << "askTrackName=" << (askTrackName ? 1 : 0) << "\n"
            << "outDev=" << outDevName << "\n"
            << "inDev=" << inDevName << "\n"
            << "autosave=" << (autosaveOn ? 1 : 0) << "\n"
            << "autosaveMins=" << autosaveMins << "\n"
            << "metro=" << metroMode << "\n"
            << "metroVol=" << metroVol << "\n"
            << "waveColour=" << waveColour << "\n";
    } catch (...) {
        status = "Could not save preferences";
    }
}
