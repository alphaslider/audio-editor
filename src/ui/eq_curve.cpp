// The EQ curve you can shape with the mouse. Drag a dot to move a band (frequency and gain), drag across
// empty space to draw the gains, scroll over a dot to change its Q, double-click a dot to zero it.
#include "app.h"
#include "dsp/eq.h"

const float EQ_HZ[5][2] = {{20, 400}, {40, 8000}, {100, 12000}, {500, 16000}, {2000, 20000}};
const float EQ_QMAX[5] = {4, 10, 10, 10, 4};

bool eqCurve(const char* id, float* v, int rate, bool lit, bool* started) {
    static int grabbed = -1;                                 // band being dragged, -1 = drawing
    ImVec2 p = ImGui::GetCursorScreenPos(), sz(440, 150);
    float midY = p.y + sz.y / 2;
    ImGui::InvisibleButton(id, sz);
    auto xOf = [&](double hz) { return p.x + (float)(std::log10(hz / 20) / 3) * sz.x; };
    auto yOf = [&](double db) { return midY - (float)std::clamp(db, -18.0, 18.0) / 18 * (sz.y / 2 - 5); };
    ImVec2 m = ImGui::GetIO().MousePos;
    float mouseDb = std::clamp((midY - m.y) / (sz.y / 2 - 5) * 18, -18.0f, 18.0f);
    double mouseHz = 20 * std::pow(1000.0, std::clamp((m.x - p.x) / sz.x, 0.0f, 1.0f));

    int over = -1; float best = 14 * 14;
    for (int k = 0; k < EQ_BANDS; k++) {
        float dx = m.x - xOf(v[k * 3]), dy = m.y - yOf(v[k * 3 + 1]);
        if (dx * dx + dy * dy < best) { best = dx * dx + dy * dy; over = k; }
    }
    bool changed = false;
    if (started) *started = ImGui::IsItemActivated();
    if (ImGui::IsItemActivated()) grabbed = over;
    if (ImGui::IsItemActive()) {
        if (grabbed >= 0) {                                  // move one band
            float hz = std::clamp((float)mouseHz, EQ_HZ[grabbed][0], EQ_HZ[grabbed][1]);
            if (hz != v[grabbed * 3] || mouseDb != v[grabbed * 3 + 1]) {
                v[grabbed * 3] = hz; v[grabbed * 3 + 1] = mouseDb; changed = true;
            }
        } else if (grabbed == -1) {                          // draw: the nearest band follows the pencil
            int near = 0;
            for (int k = 1; k < EQ_BANDS; k++)
                if (std::fabs(m.x - xOf(v[k * 3])) < std::fabs(m.x - xOf(v[near * 3]))) near = k;
            if (v[near * 3 + 1] != mouseDb) { v[near * 3 + 1] = mouseDb; changed = true; }
        }
    }
    if (ImGui::IsItemHovered() && over >= 0) {
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);        // the wheel changes Q, not the window scroll
        float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0) { v[over * 3 + 2] = std::clamp(v[over * 3 + 2] * std::pow(1.2f, wheel), 0.1f, EQ_QMAX[over]); changed = true; }
        if (ImGui::IsMouseDoubleClicked(0)) { v[over * 3 + 1] = 0; changed = true; grabbed = -2; }
    }

    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(p, ImVec2(p.x + sz.x, p.y + sz.y), IM_COL32(16, 24, 21, 255));
    for (float db : {-12.0f, -6.0f, 0.0f, 6.0f, 12.0f})
        d->AddLine(ImVec2(p.x, yOf(db)), ImVec2(p.x + sz.x, yOf(db)),
                   db == 0 ? IM_COL32(90, 120, 105, 255) : IM_COL32(38, 52, 46, 255));
    for (float f : {100.0f, 1000.0f, 10000.0f})
        d->AddLine(ImVec2(xOf(f), p.y), ImVec2(xOf(f), p.y + sz.y), IM_COL32(38, 52, 46, 255));
    std::vector<ImVec2> pts;
    for (float x = 0; x <= sz.x; x += 2)
        pts.push_back(ImVec2(p.x + x, yOf(eqResponseDb(v, 20 * std::pow(1000.0, x / sz.x), rate))));
    d->AddPolyline(pts.data(), (int)pts.size(), lit ? GREEN : IM_COL32(90, 110, 100, 255), 0, 2.0f);
    for (int k = 0; k < EQ_BANDS; k++) {
        ImVec2 c(xOf(v[k * 3]), yOf(v[k * 3 + 1]));
        d->AddCircleFilled(c, 6, k == over ? IM_COL32(255, 236, 170, 255) : IM_COL32(230, 160, 60, 255));
        d->AddCircle(c, 6, IM_COL32(0, 0, 0, 255));
    }
    return changed;
}
