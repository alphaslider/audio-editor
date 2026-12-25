#include "app.h"

void bevel(ImDrawList* d, ImVec2 a, ImVec2 b, bool sunk) {
    ImU32 top = sunk ? LO : HI, bottom = sunk ? HI : LO;
    for (int i = 0; i < 2; i++) {
        d->AddRectFilled(ImVec2(a.x + i, a.y + i), ImVec2(b.x - i, a.y + i + 1), top);
        d->AddRectFilled(ImVec2(a.x + i, a.y + i), ImVec2(a.x + i + 1, b.y - i), top);
        d->AddRectFilled(ImVec2(a.x + i, b.y - i - 1), ImVec2(b.x - i, b.y - i), bottom);
        d->AddRectFilled(ImVec2(b.x - i - 1, a.y + i), ImVec2(b.x - i, b.y - i), bottom);
    }
}

void screw(ImDrawList* d, ImVec2 c) {
    d->AddCircleFilled(c, 6, LO);
    d->AddCircleFilled(c, 4.8f, IM_COL32(112, 114, 120, 255));
    d->AddCircle(c, 4.8f, HI);
    d->AddLine(ImVec2(c.x - 3, c.y - 2), ImVec2(c.x + 3, c.y + 2), LO, 1.5f);
}

void panel(ImDrawList* d, ImVec2 a, ImVec2 b) {
    d->AddRectFilled(a, b, METAL);
    for (float y = a.y + 2; y < b.y - 2; y += 3)          // brushed metal grain
        d->AddRectFilled(ImVec2(a.x + 2, y), ImVec2(b.x - 2, y + 1), IM_COL32(255, 255, 255, 9));
    bevel(d, a, b, false);
    for (float x : {a.x + 13, b.x - 13})
        for (float y : {a.y + 13, b.y - 13}) screw(d, ImVec2(x, y));
}

void style() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = s.ChildRounding = s.FrameRounding = s.PopupRounding =
        s.ScrollbarRounding = s.GrabRounding = s.TabRounding = 0;
    ImVec4* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.11f, 0.11f, 0.12f, 1);
    c[ImGuiCol_MenuBarBg] = c[ImGuiCol_Button] = ImVec4(0.23f, 0.24f, 0.26f, 1);
    c[ImGuiCol_Tab] = ImVec4(0.17f, 0.18f, 0.20f, 1);
    c[ImGuiCol_TabSelected] = c[ImGuiCol_TabHovered] = ImVec4(0.34f, 0.35f, 0.38f, 1);
    c[ImGuiCol_HeaderHovered] = c[ImGuiCol_Header] = c[ImGuiCol_ButtonHovered] = ImVec4(0.45f, 0.32f, 0.10f, 1);

    ImGuiIO& io = ImGui::GetIO();
    const char* ttf = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf";
    if (std::filesystem::exists(ttf)) {
        io.Fonts->AddFontFromFileTTF(ttf, 15);
        bigFont = io.Fonts->AddFontFromFileTTF(ttf, 30);
    } else {
        ImFontConfig big; big.SizePixels = 26;
        io.Fonts->AddFontDefault();
        bigFont = io.Fonts->AddFontDefault(&big);
    }
}
