#include "app.h"

bool saveProject(const char* path) {
    std::string p = path;
    if (std::filesystem::path(p).extension() != ".zip") p += ".zip";
    std::vector<ZipEntry> files;
    std::ostringstream o;
    o << "bpm " << bpm << "\n";
    int n = 0;
    for (auto& t : tracks) {
        o << "track " << t.db << " " << t.pan << " " << t.mute << " " << t.solo << " " << t.name << "\n";
        o << "trackcolour " << t.colour << "\n";
        o << "trackheight " << t.height << "\n";
        for (auto& c : t.clips) {
            std::vector<float> flat;
            for (auto& k : c.doc->song)
                flat.insert(flat.end(), k.src->begin() + k.start * 2, k.src->begin() + (k.start + k.len) * 2);
            if (flat.empty()) continue;
            std::string file = "clips/" + std::to_string(++n) + ".wav";
            files.push_back({file, wavBytes(flat.data(), flat.size() / 2, c.doc->channels, c.doc->rate, true)});
            o << "clip " << c.start << " " << file << " " << c.doc->name << "\n";
        }
    }
    files.push_back({"project.txt", o.str()});
    if (!writeZip(p, files)) { status = "Project save failed"; return false; }
    for (auto& t : tracks) for (auto& c : t.clips) c.doc->modified = false;
    projectPath = p; mtModified = false; status = "Saved project " + p;
    return true;
}

bool loadProject(const char* path) {
    std::map<std::string, std::string> files;
    if (!readZip(path, files) || !files.count("project.txt")) { status = "Not a project zip"; return false; }
    std::istringstream f(files["project.txt"]);
    std::vector<Track> next; std::string line; float tempo = 120;
    while (std::getline(f, line)) {
        std::istringstream in(line); std::string kind; in >> kind;
        if (kind == "bpm") in >> tempo;
        if (kind == "track") { Track t; in >> t.db >> t.pan >> t.mute >> t.solo; std::getline(in >> std::ws, t.name); next.push_back(t); }
        if (kind == "trackcolour" && !next.empty()) in >> next.back().colour;
        if (kind == "trackheight" && !next.empty()) in >> next.back().height;
        if (kind == "clip" && !next.empty()) {
            size_t start; std::string file, name; in >> start >> file; std::getline(in >> std::ws, name);
            const std::string& wav = files[file];
            SDL_AudioSpec spec; Uint8* data; Uint32 bytes;
            if (wav.empty() || !SDL_LoadWAV_RW(SDL_RWFromConstMem(wav.data(), (int)wav.size()), 1, &spec, &data, &bytes)) {
                status = "Missing clip " + file; return false; }
            Buffer buf = convert(data, bytes, spec.format, spec.channels, spec.freq, spec.freq);
            SDL_FreeWAV(data);
            if (!buf) return false;
            next.back().clips.push_back({makeDoc(name, {{buf, 0, buf->size() / 2}}, spec.freq, spec.channels == 1 ? 1 : 2), start});
        }
    }
    if (next.empty()) { status = "Not a project file"; return false; }
    mtInit(); tracks = next; bpm = tempo; projectPath = path; status = std::string("Opened ") + path;
    return true;
}
