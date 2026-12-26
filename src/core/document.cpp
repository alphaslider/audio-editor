#include "app.h"

Doc& D() { return *docs[current]; }

size_t length(const Timeline& t) { size_t n = 0; for (auto& c : t) n += c.len; return n; }

Timeline slice(const Timeline& t, size_t a, size_t b) {
    Timeline out; size_t pos = 0;
    for (auto& c : t) {
        size_t lo = std::max(a, pos), hi = std::min(b, pos + c.len);
        if (lo < hi) out.push_back({c.src, c.start + lo - pos, hi - lo});
        pos += c.len;
    }
    return out;
}

Doc& newDoc() {
    auto d = std::make_shared<Doc>();
    d->id = nextId++; d->name = "Untitled " + std::to_string(d->id);
    docs.push_back(std::move(d));
    current = (int)docs.size() - 1; selectTab = D().id;
    return D();
}

bool blank(const Doc& d) { return d.song.empty() && d.undo.empty() && !d.modified; }

// Timeline clips that use this document move with its start: when frames are cut from the start,
// the audio that remains stays exactly where it was on the multitrack timeline.
static void followFrontTrim(Doc& d, size_t before, size_t after) {
    if (before == after) return;
    long long shift = ((long long)after - (long long)before) * SR / d.rate;
    for (auto& t : tracks)
        for (auto& c : t.clips)
            if (c.doc.get() == &d) c.start = (size_t)std::max(0LL, (long long)c.start + shift);
}

void replace(size_t a, size_t b, const Timeline& ins, int channels) {
    stop();
    Doc& d = D();
    size_t before = d.frontTrim;
    d.undo.push_back({d.song, d.channels, d.frontTrim}); d.redo.clear();
    Timeline out = slice(d.song, 0, a), tail = slice(d.song, b, length(d.song));
    out.insert(out.end(), ins.begin(), ins.end());
    out.insert(out.end(), tail.begin(), tail.end());
    d.song = out; d.channels = channels;
    if (a == 0 && ins.empty()) d.frontTrim += b;        // cut from the very start
    followFrontTrim(d, before, d.frontTrim);
    d.selA = d.selB = a + length(ins); d.version++; d.modified = true;
}

void history(std::vector<State>& from, std::vector<State>& to) {
    if (from.empty()) return;
    stop();
    Doc& d = D();
    size_t before = d.frontTrim;
    to.push_back({d.song, d.channels, d.frontTrim});
    d.song = from.back().song; d.channels = from.back().channels; d.frontTrim = from.back().frontTrim; from.pop_back();
    followFrontTrim(d, before, d.frontTrim);
    d.selA = d.selB = 0; d.version++; d.modified = true;
}
