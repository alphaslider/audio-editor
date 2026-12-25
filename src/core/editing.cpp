#include "app.h"

void copySel() {
    Doc& d = D();
    if (d.selB > d.selA) { clipboard = {slice(d.song, d.selA, d.selB), d.rate, d.channels}; status = "Copied"; }
}

void deleteSel() { if (D().selB > D().selA) replace(D().selA, D().selB, {}, D().channels); }

void cutSel()    { copySel(); deleteSel(); }

void paste() {
    if (clipboard.clips.empty()) return;
    Doc& d = D();
    bool empty = d.song.empty();
    if (empty) d.rate = clipboard.rate;           // empty tab takes the clipboard's format
    Timeline ins = clipboard.clips;
    if (clipboard.rate != d.rate) {               // different sample rate: convert
        std::vector<float> flat;
        for (auto& c : ins)
            flat.insert(flat.end(), c.src->begin() + c.start * 2, c.src->begin() + (c.start + c.len) * 2);
        Buffer b = convert(flat.data(), flat.size() * 4, AUDIO_F32SYS, 2, clipboard.rate, d.rate);
        if (!b) return;
        ins = {{b, 0, b->size() / 2}};
    }
    replace(d.selA, d.selB, ins, empty ? clipboard.channels : std::max(d.channels, clipboard.channels));
}

void selectAll()  { stop(); D().selA = 0; D().selB = length(D().song); }
