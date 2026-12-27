#include "app.h"
#include <string>
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"

int main(int argc, char** argv) {
    SDL_setenv("PULSE_LATENCY_MSEC", "45", 0);
    if (const char* b = getenv("EDITOR_BUFFER")) DEVICE_FRAMES = std::clamp(atoi(b), 256, 8192) ;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
    SDL_Window* win = SDL_CreateWindow("Audio Editor", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       1000, 500, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* ren = win ? SDL_CreateRenderer(win, -1, getenv("SMOKE_TEST") ? SDL_RENDERER_SOFTWARE : 0) : nullptr;
    if (!ren) { fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
    uiRenderer = ren;
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    style();
    ImGui_ImplSDL2_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer2_Init(ren);

    simOn = getenv("SIM") != nullptr;
    loadPrefs();
    if (!getenv("SMOKE_TEST")) autosaveStart();
    newDoc(); mtInit();
    for (int i = 1; i < argc; i++) load(argv[i]);
    if (getenv("MT")) { mtMode = true; importWav("st.wav"); selTrack = 1; head = SR; importWav("t.wav"); head = 0; selTrack = 0; }

    int frames = getenv("SMOKE_TEST") ? 5 : -1;
    while (!quit && frames != 0) {
        if (frames > 0) frames--;
        SDL_Event e;
        static int burst = 3;                     // frames to draw right away after input
        bool busy = playing || recording || ImGui::IsAnyMouseDown();
        bool got = SDL_WaitEventTimeout(&e, frames > 0 || burst > 0 ? 1 : busy ? 8 : 100);
        if (got) burst = 3; else if (burst > 0) burst--;
        for (; got; got = SDL_PollEvent(&e)) {
            ImGui_ImplSDL2_ProcessEvent(&e);
            if (e.type == SDL_QUIT) askQuit();
        }
        pollMic();
        if (simOn && std::string(getenv("SIM")) == "drag") {   // drag past the right edge: the view should page
            static int sf = 0;
            ImGuiIO& io = ImGui::GetIO();
            sf++;
            fprintf(stderr, "drag %2d scroll=%.3f selB=%zu mouse=(%.0f,%.0f)\n", sf, simScroll(), D().selB, io.MousePos.x, io.MousePos.y);
            float midY = (simWaveA.y + simWaveB.y) / 2;
            if (sf == 2) { simView(0.5f, 0.0f); D().selA = D().selB = 0; }
            if (sf == 4) io.AddMousePosEvent(simWaveA.x + 20, midY);
            if (sf == 5) io.AddMouseButtonEvent(0, true);
            if (sf >= 6 && sf <= 14) io.AddMousePosEvent(simWaveB.x + 60, midY);
            if (sf == 15) io.AddMouseButtonEvent(0, false);
            if (sf == 17) quit = true;
        } else if (simOn) {                       // scripted knob test (env SIM): press, drag up, release
            static int sf = 0;
            ImGuiIO& io = ImGui::GetIO();
            sf++;
            float peak = 0;
            for (auto& c : D().song) for (size_t i = c.start * 2; i < (c.start + c.len) * 2; i++) peak = std::max(peak, std::fabs((*c.src)[i]));
            fprintf(stderr, "step %2d sel=%zu..%zu live=%.3f peak=%.3f knob=(%.0f,%.0f) down=%d\n",
                    sf, D().selA, D().selB, liveGain.load(), peak, simKnob.x, simKnob.y, (int)io.MouseDown[0]);
            if (sf == 2) { D().selA = 0; D().selB = length(D().song) / 2; }
            if (sf == 4) io.AddMousePosEvent(simKnob.x, simKnob.y);
            if (sf == 5) io.AddMouseButtonEvent(0, true);
            if (sf == 7) io.AddMousePosEvent(simKnob.x, simKnob.y - 40);
            if (sf == 9) io.AddMousePosEvent(simKnob.x, simKnob.y - 80);
            if (sf == 11) io.AddMouseButtonEvent(0, false);
            if (sf == 13) quit = true;
        }
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        updateClick();
        autosaveTick();
        menus();
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("main", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                      ImGuiWindowFlags_NoBringToFrontOnFocus);
        keys();
        transport();
        if (mtMode) timelineView(); else { tabs(); waveform(); }
        if (!status.empty()) ImGui::GetForegroundDrawList()->AddText(ImVec2(300, 2), LABEL, status.c_str());
        fileDialog();
        confirmDialogs();
        recordDialog();
        trackNameDialog();
        preferencesDialog();
        eqWindow();
        ImGui::End();

        ImGui::Render();
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), ren);
        if (frames == 0 && getenv("SHOT")) {
            int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
            SDL_Surface* sh = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
            SDL_RenderReadPixels(ren, nullptr, SDL_PIXELFORMAT_ARGB8888, sh->pixels, sh->pitch);
            SDL_SaveBMP(sh, getenv("SHOT")); SDL_FreeSurface(sh);
        }
        SDL_RenderPresent(ren);
        SDL_Delay(4);                             // cap the frame rate
    }
    if (mic) SDL_CloseAudioDevice(mic);
    if (dev) SDL_CloseAudioDevice(dev);
    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
}
