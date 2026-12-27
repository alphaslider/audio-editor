#include "app.h"

// Button pictures: assets/transport.bmp next to the program. Columns are rewind, stop, play, loop, record,
// metronome; rows are normal, hover, pressed, on. Edit that file to reskin. Without it the buttons are drawn.
static SDL_Texture* buttonSheet() {
    static SDL_Texture* tex = nullptr;
    static bool tried = false;
    if (tried || !uiRenderer) return tex;
    tried = true;
    char* base = SDL_GetBasePath();
    std::string path = std::string(base ? base : "") + "assets/transport.bmp";
    SDL_free(base);
    if (SDL_Surface* s = SDL_LoadBMP(path.c_str())) {
        tex = SDL_CreateTextureFromSurface(uiRenderer, s);
        if (tex) SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
        SDL_FreeSurface(s);
    }
    return tex;
}

bool transportButton(const char* id, Icon icon, const char* tip, bool lit, ImVec2 at) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(at);
    ImGui::InvisibleButton(id, ImVec2(38, 32));
    bool clicked = ImGui::IsItemActivated(), down = ImGui::IsItemActive();
    ImGui::SetItemTooltip("%s", tip);
    ImVec2 a = at, b(at.x + 38, at.y + 32), c(at.x + 19, at.y + 18 + (down ? 1 : 0));
    if (SDL_Texture* sheet = buttonSheet()) {
        int col = icon == REWIND ? 0 : icon == STOP ? 1 : icon == PLAY ? 2 : icon == LOOP ? 3 : 4;
        int row = down ? 2 : lit ? 3 : ImGui::IsItemHovered() ? 1 : 0;
        d->AddImage((ImTextureID)(intptr_t)sheet, a, b, ImVec2(col / 6.0f, row / 4.0f), ImVec2((col + 1) / 6.0f, (row + 1) / 4.0f));
        return clicked;
    }
    d->AddRectFilledMultiColor(a, b, IM_COL32(100, 102, 108, 255), IM_COL32(100, 102, 108, 255),
                               IM_COL32(62, 64, 70, 255), IM_COL32(62, 64, 70, 255));
    bevel(d, a, b, down);
    d->AddRectFilled(ImVec2(c.x - 7, a.y + 3), ImVec2(c.x + 7, a.y + 5), lit ? (icon == REC ? RED : AMBER) : LO);
    ImU32 ink = icon == REC ? RED : lit ? AMBER : IM_COL32(228, 230, 234, 255);
    if (icon == PLAY) d->AddTriangleFilled(ImVec2(c.x - 4, c.y - 6), ImVec2(c.x + 7, c.y), ImVec2(c.x - 4, c.y + 6), ink);
    if (icon == STOP) d->AddRectFilled(ImVec2(c.x - 5, c.y - 5), ImVec2(c.x + 5, c.y + 5), ink);
    if (icon == REC) d->AddCircleFilled(c, 6, ink);
    if (icon == REWIND) {
        d->AddRectFilled(ImVec2(c.x - 7, c.y - 5), ImVec2(c.x - 5, c.y + 5), ink);
        d->AddTriangleFilled(ImVec2(c.x - 4, c.y), ImVec2(c.x + 6, c.y - 6), ImVec2(c.x + 6, c.y + 6), ink);
    }
    if (icon == LOOP) {
        d->AddRect(ImVec2(c.x - 8, c.y - 4), ImVec2(c.x + 8, c.y + 5), ink, 0, 0, 2.0f);
        d->AddTriangleFilled(ImVec2(c.x - 2, c.y - 8), ImVec2(c.x + 4, c.y - 4), ImVec2(c.x - 2, c.y), ink);
    }
    return clicked;
}

void transport() {
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImVec2 a = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x, h = 52;
    panel(d, a, ImVec2(a.x + width, a.y + h));
    float x = a.x + 30, y = a.y + 10;
    if (transportButton("rew", REWIND, "Return to zero (Home)", false, ImVec2(x, y))) rewindAll();
    if (transportButton("stop", STOP, "Stop", false, ImVec2(x + 42, y))) stopAll();
    if (transportButton("play", PLAY, "Play (Space)", playing, ImVec2(x + 84, y))) { if (!recording) { if (mtMode) mtPlay(); else play(); } }
    if (transportButton("loop", LOOP, "Loop (L)", looping, ImVec2(x + 126, y))) { looping = !looping; if (mtMode && playing && !recording) { mtStop(); mtPlay(); } }
    if (transportButton("rec", REC, "Record (R)", recording, ImVec2(x + 168, y))) startRecording();

    int rate = mtMode ? 48000 : recording ? micRate : D().rate;
    timeDisplay(d, ImVec2(x + 222, y), (double)cursorFrame() / rate, recording);

    ImGui::SetCursorScreenPos(ImVec2(x + 398, y + 6));
    ImGui::SetNextItemWidth(120);
    float db = monitorDb;
    if (ImGui::SliderFloat("##monitor", &db, -36.0f, 0.0f, "vol %.0f dB")) monitorDb = db;
    ImGui::SetCursorScreenPos(ImVec2(a.x + width - 136, y + 3));
    if (ImGui::Button(mtMode ? "EDITOR" : "MULTITRACK", ImVec2(106, 26)) && !recording) { stopAll(); mtMode = !mtMode; }
    ImGui::SetCursorScreenPos(a);
    ImGui::Dummy(ImVec2(width, h));
}
