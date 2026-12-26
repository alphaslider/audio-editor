// New Recording dialog: channels, sample rate and bit depth, chosen before the mic opens.
#include "app.h"

bool recDialogOpen = false;
bool sessionSpecsSet = false;          // multitrack: the session specs were chosen (first record or Options)
static bool dialogStarts = true;       // false when the dialog only edits the session specs

static const int RATES[] = {8000, 11025, 16000, 22050, 32000, 44100, 48000, 88200, 96000, 192000};
static const char* RATE_NAMES[] = {"8000 Hz", "11025 Hz", "16000 Hz", "22050 Hz", "32000 Hz",
                                   "44100 Hz", "48000 Hz", "88200 Hz", "96000 Hz", "192000 Hz"};
static const int DEPTHS[] = {4, 8, 12, 16, 24, 32};
static const char* DEPTH_NAMES[] = {"4-bit", "8-bit", "12-bit", "16-bit", "24-bit", "32-bit float"};

template <size_t N> static int indexOf(const int (&values)[N], int v) {
    for (size_t i = 0; i < N; i++) if (values[i] == v) return (int)i;
    return 0;
}

// The record button and R: in multitrack, only the first take asks for the session specs
void startRecording() {
    if (recording || (mtMode && sessionSpecsSet)) { record(); return; }
    dialogStarts = true;
    recDialogOpen = true;
}

void openSessionSpecs() {
    dialogStarts = false;
    recDialogOpen = true;
}

void recordDialog() {
    static RecFormat staged;
    if (recDialogOpen) {                     // copy the last choice in each time the dialog opens
        recDialogOpen = false;
        staged = recFormat;
        ImGui::OpenPopup(dialogStarts ? "New Recording" : "Session Specs");
    }
    ImGui::SetNextWindowSize(ImVec2(380, 0), ImGuiCond_Appearing);
    const char* title = dialogStarts ? "New Recording" : "Session Specs";
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;

    ImGui::TextUnformatted("Channels");
    ImGui::SameLine(130);
    ImGui::RadioButton("Mono", &staged.channels, 1);
    ImGui::SameLine();
    ImGui::RadioButton("Stereo", &staged.channels, 2);

    if (!mtMode) {                           // multitrack always runs at one session rate, so no choice there
        int ri = indexOf(RATES, staged.rate);
        ImGui::TextUnformatted("Sample rate");
        ImGui::SameLine(130);
        ImGui::SetNextItemWidth(160);
        if (ImGui::Combo("##rate", &ri, RATE_NAMES, IM_ARRAYSIZE(RATE_NAMES))) staged.rate = RATES[ri];
    }

    int di = indexOf(DEPTHS, staged.bits);
    ImGui::TextUnformatted("Bit depth");
    ImGui::SameLine(130);
    ImGui::SetNextItemWidth(160);
    if (ImGui::Combo("##depth", &di, DEPTH_NAMES, IM_ARRAYSIZE(DEPTH_NAMES))) staged.bits = DEPTHS[di];

    ImGui::Spacing();
    ImGui::TextDisabled(mtMode ? "Multitrack runs at 48 kHz for every take and import." : "The editor records and plays at the rate you choose.");
    ImGui::TextDisabled("Low bit depths add the grit of that resolution; 32-bit float is full quality.");
    ImGui::Separator();
    if (ImGui::Button(dialogStarts ? "Start recording" : "OK", ImVec2(150, 0))) {
        recFormat = staged;
        if (mtMode) sessionSpecsSet = true;
        if (dialogStarts) record();
        ImGui::CloseCurrentPopup();
    }
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(100, 0))) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}
