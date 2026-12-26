#include "app.h"

void bevel(ImDrawList* d, ImVec2 a, ImVec2 b, bool sunk) {
    ImU32 top = sunk ? LO : HI, bottom = sunk ? HI : LO;
    for (int i = 0; i < 2; i++) {                 // classic two-step bevel
        d->AddRectFilled(ImVec2(a.x + i, a.y + i), ImVec2(b.x - i, a.y + i + 1), top);
        d->AddRectFilled(ImVec2(a.x + i, a.y + i), ImVec2(a.x + i + 1, b.y - i), top);
        d->AddRectFilled(ImVec2(a.x + i, b.y - i - 1), ImVec2(b.x - i, b.y - i), bottom);
        d->AddRectFilled(ImVec2(b.x - i - 1, a.y + i), ImVec2(b.x - i, b.y - i), bottom);
    }
}

void screw(ImDrawList*, ImVec2) {}   // no decorative screws in the classic look

void panel(ImDrawList* d, ImVec2 a, ImVec2 b) {
    d->AddRectFilled(a, b, METAL);
    bevel(d, a, b, false);
}

void style() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = s.ChildRounding = s.FrameRounding = s.PopupRounding =
        s.ScrollbarRounding = s.GrabRounding = s.TabRounding = 0;
    ImVec4* c = s.Colors;
    const ImVec4 face(0.75f, 0.75f, 0.75f, 1), white(1, 1, 1, 1), dark(0.5f, 0.5f, 0.5f, 1), black(0, 0, 0, 1),
                 navy(0, 0, 0.5f, 1);
    c[ImGuiCol_WindowBg] = c[ImGuiCol_ChildBg] = c[ImGuiCol_PopupBg] = c[ImGuiCol_MenuBarBg] = face;
    c[ImGuiCol_Text] = black;
    c[ImGuiCol_TextDisabled] = dark;
    c[ImGuiCol_Border] = dark;
    c[ImGuiCol_FrameBg] = white;
    c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_FrameBgActive] = ImVec4(0.92f, 0.92f, 0.92f, 1);
    c[ImGuiCol_Button] = face;
    c[ImGuiCol_ButtonHovered] = ImVec4(0.84f, 0.84f, 0.84f, 1);
    c[ImGuiCol_ButtonActive] = dark;
    c[ImGuiCol_Tab] = face;
    c[ImGuiCol_TabSelected] = c[ImGuiCol_TabHovered] = white;
    c[ImGuiCol_Header] = c[ImGuiCol_HeaderHovered] = c[ImGuiCol_HeaderActive] = navy;
    c[ImGuiCol_TextSelectedBg] = navy;
    c[ImGuiCol_ScrollbarBg] = ImVec4(0.88f, 0.88f, 0.88f, 1);
    c[ImGuiCol_ScrollbarGrab] = face;
    c[ImGuiCol_SliderGrab] = navy;
    c[ImGuiCol_CheckMark] = black;
    s.FrameBorderSize = 1; s.WindowBorderSize = 1; s.PopupBorderSize = 1;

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
