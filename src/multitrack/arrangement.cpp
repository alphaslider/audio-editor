#include "app.h"

Cache& cached(const Doc& d) {              // flat stereo at the session rate
    Cache& c = cache[d.id];
    if (c.version == d.version) return c;
    auto flat = std::make_shared<std::vector<float>>();
    for (auto& k : d.song)
        flat->insert(flat->end(), k.src->begin() + k.start * 2, k.src->begin() + (k.start + k.len) * 2);
    c.audio = flat;
    if (d.rate != SR && !flat->empty())
        if (Buffer b = convert(flat->data(), flat->size() * 4, AUDIO_F32SYS, 2, d.rate, SR)) c.audio = b;
    c.peaks.assign((c.audio->size() / 2 + 255) / 256, {0.f, 0.f});
    for (size_t i = 0; i < c.audio->size(); i++) {
        auto& p = c.peaks[i / 512]; float v = (*c.audio)[i];
        p.first = std::min(p.first, v); p.second = std::max(p.second, v);
    }
    c.version = d.version;
    return c;
}

bool timeStretch = true;

size_t winLen(const TClip& c) {
    size_t full = cached(*c.doc).audio->size() / 2;
    if (c.trimIn >= full) return 0;
    size_t avail = full - c.trimIn;
    return c.trimLen ? std::min(c.trimLen, avail) : avail;
}

// How long the clip plays on the timeline: its window, or the stretched length.
size_t clipLen(const TClip& c) { return c.stretchLen ? c.stretchLen : winLen(c); }

// Resampling: read the input at a steady rate, so pitch follows speed.
static Buffer resampleTo(const std::vector<float>& in, size_t outN) {
    auto out = std::make_shared<std::vector<float>>(outN * 2, 0.f);
    size_t n = in.size() / 2;
    if (!n || !outN) return out;
    double r = (double)n / outN;
    for (size_t i = 0; i < outN; i++) {
        double p = i * r; size_t j = (size_t)p; float f = (float)(p - j);
        size_t j1 = std::min(j + 1, n - 1);
        for (int ch = 0; ch < 2; ch++) (*out)[i * 2 + ch] = in[j * 2 + ch] * (1 - f) + in[j1 * 2 + ch] * f;
    }
    return out;
}

// WSOLA time stretch: Hann-windowed chunks overlap-added at a fixed output hop. Each chunk is read
// from wherever in the input it lines up best with the previous one, so pitch stays put.
static Buffer wsolaTo(const std::vector<float>& in, size_t outN) {
    const size_t S = 256, W = 2 * S, D = 128;                       // hop, window, search range (frames)
    size_t n = in.size() / 2;
    if (n < W + D || !outN) return resampleTo(in, outN);
    std::vector<float> mono(n), hann(W);
    for (size_t i = 0; i < n; i++) mono[i] = 0.5f * (in[2 * i] + in[2 * i + 1]);
    for (size_t i = 0; i < W; i++) hann[i] = 0.5f - 0.5f * std::cos(2 * M_PI * i / W);
    auto out = std::make_shared<std::vector<float>>(outN * 2, 0.f);
    double r = (double)n / outN;
    size_t nat = 0;                                                  // where the previous chunk's continuation starts
    for (size_t o = 0; o < outN; o += S) {
        long long target = (long long)(o * r), q = target;
        if (o) {
            double best = -1e300;
            for (long long c = target - (long long)D; c <= target + (long long)D; c++) {
                if (c < 0 || c + (long long)W > (long long)n) continue;
                double dot = 0;
                for (size_t i = 0; i < S; i++) dot += mono[nat + i] * mono[c + i];
                if (dot > best) { best = dot; q = c; }
            }
        }
        q = std::clamp(q, 0LL, (long long)(n - W));
        nat = (size_t)q + S;
        for (size_t i = 0; i < W && o + i < outN; i++) {
            float w = hann[i];
            (*out)[(o + i) * 2] += w * in[((size_t)q + i) * 2];
            (*out)[(o + i) * 2 + 1] += w * in[((size_t)q + i) * 2 + 1];
        }
    }
    return out;
}

// The window rendered across stretchLen frames. Results are cached, so drawing and mixing reuse them.
Buffer stretchedAudio(const TClip& c) {
    struct Entry { Buffer src, out; size_t trimIn, n, outN; bool keep; };
    static std::vector<Entry> made;
    Buffer all = cached(*c.doc).audio;
    size_t n = winLen(c), outN = c.stretchLen;
    for (auto& e : made)
        if (e.src == all && e.trimIn == c.trimIn && e.n == n && e.outN == outN && e.keep == c.keepPitch) return e.out;
    std::vector<float> win(all->begin() + c.trimIn * 2, all->begin() + (c.trimIn + n) * 2);
    Buffer out = c.keepPitch ? wsolaTo(win, outN) : resampleTo(win, outN);
    made.push_back({all, out, c.trimIn, n, outN, c.keepPitch});
    if (made.size() > 64) made.erase(made.begin());
    return out;
}

// The audio a clip plays, at the session rate: the whole document, its trimmed window, or the stretched window.
Buffer clipAudio(const TClip& c) {
    if (c.stretchLen) return stretchedAudio(c);
    Buffer all = cached(*c.doc).audio;
    size_t n = winLen(c);
    if (c.trimIn == 0 && n == all->size() / 2) return all;
    return std::make_shared<std::vector<float>>(all->begin() + c.trimIn * 2, all->begin() + (c.trimIn + n) * 2);
}

// Makes the clip's audio a document of its own, so editing, splitting and saving see just what plays.
void bakeClip(TClip& c) {
    if (!c.stretchLen && c.trimIn == 0 && c.trimLen == 0) return;
    Buffer a = clipAudio(c);
    c.doc = makeDoc(c.doc->name, {{a, 0, a->size() / 2}}, SR, c.doc->channels);
    c.trimIn = c.trimLen = c.stretchLen = 0;
}

size_t projectEnd() {
    size_t e = 0;
    for (auto& t : tracks) for (auto& c : t.clips) e = std::max(e, c.start + clipLen(c));
    return e;
}

std::shared_ptr<Doc> makeDoc(const std::string& name, const Timeline& song, int rate, int channels) {
    auto d = std::make_shared<Doc>();
    d->id = nextId++; d->name = name; d->song = song; d->rate = rate; d->channels = channels;
    return d;
}

bool hasSel() { return selTrack >= 0 && selTrack < (int)tracks.size() && selClip >= 0 && selClip < (int)tracks[selTrack].clips.size(); }

void addTrack() { tracks.push_back({"Track " + std::to_string(tracks.size() + 1)}); }

void mtInit() {
    stop(); tracks.clear(); mtUndo.clear(); mtRedo.clear(); projectPath.clear(); sessionSpecsSet = false;
    for (int i = 0; i < 4; i++) addTrack();
    armed = selTrack = 0; selClip = -1; groupSel.clear(); head = loopA = loopB = 0; mtModified = false;
}

void mtSnapshot() { mtUndo.push_back(tracks); mtRedo.clear(); mtModified = true; }

void mtHistory(std::vector<std::vector<Track>>& from, std::vector<std::vector<Track>>& to) {
    if (from.empty()) return;
    stop(); to.push_back(tracks); tracks = from.back(); from.pop_back();
    selClip = -1; groupSel.clear(); mtModified = true;
    selTrack = std::min(selTrack, (int)tracks.size() - 1); armed = std::min(armed, (int)tracks.size() - 1);
}

void splitClip() {
    if (!hasSel()) return;
    size_t at = cursorFrame();
    bakeClip(tracks[selTrack].clips[selClip]);
    TClip c = tracks[selTrack].clips[selClip];
    if (at <= c.start || at >= c.start + clipLen(c)) { status = "Put the playhead inside the clip to split"; return; }
    size_t total = length(c.doc->song);
    size_t cut = std::min(total, (size_t)((double)(at - c.start) * c.doc->rate / SR));
    stop(); mtSnapshot();
    groupSel.clear(); tracks[selTrack].clips[selClip] = {makeDoc(c.doc->name, slice(c.doc->song, 0, cut), c.doc->rate, c.doc->channels), c.start};
    tracks[selTrack].clips.push_back({makeDoc(c.doc->name, slice(c.doc->song, cut, total), c.doc->rate, c.doc->channels), at});
}

// ---- selection groups: rectangle select, ctrl-click, and group clipboard ----
bool isGroupedDoc(Doc* d) { return std::find(groupSel.begin(), groupSel.end(), d) != groupSel.end(); }
void toggleGroup(Doc* d) {
    auto it = std::find(groupSel.begin(), groupSel.end(), d);
    if (it != groupSel.end()) groupSel.erase(it); else groupSel.push_back(d);
}
bool hasSelection() { return !groupSel.empty() || hasSel(); }
void mtSelectAll() {
    groupSel.clear();
    for (auto& t : tracks) for (auto& c : t.clips) groupSel.push_back(c.doc.get());
    selClip = -1;
}
// Copies the selected clips, keeping their positions relative to each other
// A copy of a clip's visible audio, as a document of its own
static std::shared_ptr<Doc> copyOf(const TClip& c) {
    Buffer a = clipAudio(c);
    return makeDoc(c.doc->name, {{a, 0, a->size() / 2}}, SR, c.doc->channels);
}

void mtCopy() {
    mtClip.clear();
    if (!groupSel.empty()) {
        int minT = INT_MAX; size_t minS = SIZE_MAX;
        for (int t = 0; t < (int)tracks.size(); t++)
            for (auto& c : tracks[t].clips)
                if (isGroupedDoc(c.doc.get())) { minT = std::min(minT, t); minS = std::min(minS, c.start); }
        for (int t = 0; t < (int)tracks.size(); t++)
            for (auto& c : tracks[t].clips)
                if (isGroupedDoc(c.doc.get())) mtClip.push_back({t - minT, c.start - minS, copyOf(c)});
    } else if (hasSel()) {
        mtClip.push_back({0, 0, copyOf(tracks[selTrack].clips[selClip])});
    }
}
// Pastes the clipboard at `at`, on the selected track and the tracks below it
void mtPasteAt(size_t at) {
    if (mtClip.empty()) return;
    stop(); mtSnapshot();
    groupSel.clear();
    for (auto& e : mtClip) {
        int t = std::clamp(selTrack + e.trackOff, 0, (int)tracks.size() - 1);
        Doc& d = *e.doc;
        auto copy = makeDoc(d.name, d.song, d.rate, d.channels);
        tracks[t].clips.push_back({copy, at + e.startOff});
        groupSel.push_back(copy.get());
    }
    selClip = -1;
}
void mtDelete() {
    if (groupSel.empty()) {
        if (!hasSel()) return;
        stop(); mtSnapshot();
        tracks[selTrack].clips.erase(tracks[selTrack].clips.begin() + selClip); selClip = -1;
        return;
    }
    stop(); mtSnapshot();
    for (auto& t : tracks)
        t.clips.erase(std::remove_if(t.clips.begin(), t.clips.end(),
                                     [](const TClip& c) { return isGroupedDoc(c.doc.get()); }), t.clips.end());
    groupSel.clear(); selClip = -1;
}
void mtCut() { if (hasSelection()) { mtCopy(); mtDelete(); } }
void mtDuplicate() {
    if (!hasSelection()) return;
    size_t end = 0;
    for (int t = 0; t < (int)tracks.size(); t++)
        for (int i = 0; i < (int)tracks[t].clips.size(); i++) {
            TClip& c = tracks[t].clips[i];
            bool in = !groupSel.empty() ? isGroupedDoc(c.doc.get()) : (t == selTrack && i == selClip);
            if (in) end = std::max(end, c.start + clipLen(c));
        }
    mtCopy();
    mtPasteAt(end);
}
void deleteTrack() {
    if (tracks.size() < 2 || recording) return;
    stop(); mtSnapshot(); tracks.erase(tracks.begin() + selTrack);
    selTrack = std::min(selTrack, (int)tracks.size() - 1); armed = std::min(armed, (int)tracks.size() - 1); selClip = -1;
}

// Open a clip in the editor. It is the same document, so changes appear in the timeline.
void editClip(std::shared_ptr<Doc> doc) {
    mtStop();
    int i = 0;
    while (i < (int)docs.size() && docs[i] != doc) i++;
    if (i == (int)docs.size()) docs.push_back(doc);
    current = i; selectTab = doc->id; mtMode = false;
}

bool importWav(const char* path) {
    int channels = 2, rate = SR;
    Buffer buf = readAudio(path, SR, channels, rate);                // any rate, 48 kHz session
    if (!buf) return false;
    mtSnapshot();
    tracks[selTrack].clips.push_back({makeDoc(std::filesystem::path(path).filename().string(),
        {{buf, 0, buf->size() / 2}}, SR, channels), head});
    selClip = (int)tracks[selTrack].clips.size() - 1;
    return true;
}

bool unsavedProject() {
    for (auto& t : tracks) for (auto& c : t.clips) if (c.doc->modified) return true;
    return mtModified;
}

size_t snapped(double frames) {
    frames = std::max(frames, 0.0);
    if (snap) { double beat = 60.0 / bpm * SR / 4; frames = std::round(frames / beat) * beat; }  // 1/16 notes
    return (size_t)frames;
}

// Copies the editor selection (or the whole file) into the selected track at the multitrack playhead.
// The audio is taken at the session rate, so it plays at the right speed in multitrack.
void insertSelectionToTrack() {
    Doc& d = D();
    size_t total = length(d.song);
    if (!total) return;
    bool sel = d.selB > d.selA;
    size_t a = sel ? d.selA : 0, b = sel ? d.selB : total;
    Buffer all = cached(d).audio;                       // flat stereo, already at the session rate
    size_t a2 = a * SR / d.rate, b2 = std::min(b * SR / d.rate, all->size() / 2);
    if (b2 <= a2) return;
    auto clip = std::make_shared<std::vector<float>>(all->begin() + a2 * 2, all->begin() + b2 * 2);
    if (tracks.empty()) addTrack();
    if (selTrack < 0 || selTrack >= (int)tracks.size()) selTrack = 0;
    mtSnapshot();
    size_t pos = sel ? head : head + d.frontTrim * SR / d.rate;     // a whole file keeps its original timing
    tracks[selTrack].clips.push_back({makeDoc(d.name + " clip", {{clip, 0, clip->size() / 2}}, SR, d.channels), pos});
    selClip = (int)tracks[selTrack].clips.size() - 1;
    status = (sel ? "Selection" : "File") + std::string(" inserted in ") + tracks[selTrack].name + " at the playhead";
    stop();
    mtMode = true;
    groupSel.assign(1, tracks[selTrack].clips[selClip].doc.get());
    scrollSec = std::max(0.0f, (float)pos / SR - 1.0f);        // the new clip is on screen
}
