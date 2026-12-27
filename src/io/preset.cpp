// .ctfx presets: plain text, so they can be read and shared. Holds the effect's name and its values.
//   ctfx 1
//   effect Parametric EQ
//   param 0 80
#include "app.h"

std::string presetDir() {
    const char* home = std::getenv("HOME");
    return std::string(home ? home : ".") + "/.config/cool-edit/presets";
}

static std::string withExt(const std::string& path) {
    return std::filesystem::path(path).extension() == ".ctfx" ? path : path + ".ctfx";
}

bool savePreset(const std::string& path, const std::string& effect, const float* v, int n) {
    std::string p = withExt(path);
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(p).parent_path(), ec);
    std::ofstream out(p, std::ios::trunc);
    if (!out) return false;
    out << "ctfx 1\neffect " << effect << "\n";
    for (int i = 0; i < n; i++) out << "param " << i << " " << v[i] << "\n";
    return (bool)out;
}

bool loadPreset(const std::string& path, const std::string& effect, float* v, int n, std::string& err) {
    std::string p = withExt(path);
    std::ifstream in(p);
    if (!in) { err = "Could not open " + p; return false; }
    std::string line, name;
    bool header = false;
    while (std::getline(in, line)) {
        std::istringstream s(line);
        std::string kind; s >> kind;
        if (kind == "ctfx") header = true;
        else if (kind == "effect") std::getline(s >> std::ws, name);
        else if (kind == "param") { int i = -1; float x = 0; if (s >> i >> x && i >= 0 && i < n) v[i] = x; }
    }
    if (!header) { err = p + " is not a .ctfx preset"; return false; }
    if (name != effect) { err = "That preset is for " + name; return false; }
    return true;
}
