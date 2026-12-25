#include "app.h"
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
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    style();
    ImGui_ImplSDL2_InitForSDLRenderer(win, ren);
    ImGui_ImplSDLRenderer2_Init(ren);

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
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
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
