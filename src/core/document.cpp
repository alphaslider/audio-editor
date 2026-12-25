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

void replace(size_t a, size_t b, const Timeline& ins, int channels) {
    stop();
    Doc& d = D();
    d.undo.push_back({d.song, d.channels}); d.redo.clear();
    Timeline out = slice(d.song, 0, a), tail = slice(d.song, b, length(d.song));
    out.insert(out.end(), ins.begin(), ins.end());
    out.insert(out.end(), tail.begin(), tail.end());
    d.song = out; d.channels = channels;
    d.selA = d.selB = a + length(ins); d.version++; d.modified = true;
}

void history(std::vector<State>& from, std::vector<State>& to) {
    if (from.empty()) return;
    stop();
    Doc& d = D();
    to.push_back({d.song, d.channels});
    d.song = from.back().song; d.channels = from.back().channels; from.pop_back();
    d.selA = d.selB = 0; d.version++; d.modified = true;
}
