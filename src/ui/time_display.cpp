// Seven-segment clock, drawn with polygons so no font is needed.
#include "app.h"

static void digit(ImDrawList* d, ImVec2 p, int n, ImU32 on) {
    static const unsigned char SEG[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const float w = 12, h = 22, t = 2.6f, m = h / 2;
    const ImVec4 bar[7] = {{1, 0, w - 1, t}, {w - t, 1, w, m}, {w - t, m, w, h - 1}, {1, h - t, w - 1, h},
                           {0, m, t, h - 1}, {0, 1, t, m}, {1, m - t / 2, w - 1, m + t / 2}};
    for (int i = 0; i < 7; i++)
        d->AddRectFilled(ImVec2(p.x + bar[i].x, p.y + bar[i].y), ImVec2(p.x + bar[i].z, p.y + bar[i].w),
                         (SEG[n] >> i) & 1 ? on : IM_COL32(255, 255, 255, 14));
}

void timeDisplay(ImDrawList* d, ImVec2 at, double seconds, bool hot) {
    ImVec2 end(at.x + 164, at.y + 32);
    d->AddRectFilled(at, end, LCD);
    bevel(d, at, end, true);
    long ms = (long)(seconds * 1000);
    char text[16];
    snprintf(text, sizeof text, "%02ld:%02ld.%03ld", ms / 60000 % 100, ms / 1000 % 60, ms % 1000);
    ImU32 on = hot ? IM_COL32(255, 80, 70, 255) : IM_COL32(150, 255, 195, 255);
    float x = at.x + 12;
    for (const char* c = text; *c; c++) {
        if (*c >= '0' && *c <= '9') { digit(d, ImVec2(x, at.y + 5), *c - '0', on); x += 17; }
        else {
            if (*c == ':') d->AddRectFilled(ImVec2(x, at.y + 11), ImVec2(x + 3, at.y + 14), on);
            d->AddRectFilled(ImVec2(x, at.y + (*c == ':' ? 19 : 24)), ImVec2(x + 3, at.y + (*c == ':' ? 22 : 27)), on);
            x += 8;
        }
    }
}
