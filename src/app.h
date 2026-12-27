// Shared includes, constants, global state and function list.
#pragma once
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <climits>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include "imgui.h"
#include "types.h"

// ---- constants and colours ----
inline const ImU32 METAL = IM_COL32(192, 192, 192, 255), HI = IM_COL32(255, 255, 255, 255),
                   LO = IM_COL32(128, 128, 128, 255), LABEL = IM_COL32(0, 0, 0, 255),
                   AMBER = IM_COL32(0, 0, 128, 255), RED = IM_COL32(200, 0, 0, 255),
                   LCD = IM_COL32(10, 16, 14, 255), GREEN = IM_COL32(110, 240, 170, 255);
inline const int SR = 48000;
inline const float HEADER_W = 196;
inline const int PALETTE_N = 12;
inline const ImU32 PALETTE[PALETTE_N] = {
    IM_COL32(230, 90, 70, 255), IM_COL32(240, 150, 60, 255), IM_COL32(235, 200, 70, 255), IM_COL32(150, 210, 80, 255),
    IM_COL32(90, 200, 120, 255), IM_COL32(70, 190, 190, 255), IM_COL32(80, 150, 230, 255), IM_COL32(110, 110, 220, 255),
    IM_COL32(170, 120, 220, 255), IM_COL32(230, 110, 170, 255), IM_COL32(150, 150, 160, 255), IM_COL32(170, 120, 80, 255)};
// Brighten (k > 1) or darken (k < 1) a colour, keeping its alpha
inline ImU32 shade(ImU32 c, float k) {
    ImVec4 v = ImGui::ColorConvertU32ToFloat4(c);
    return ImGui::ColorConvertFloat4ToU32(ImVec4(std::min(v.x * k, 1.0f), std::min(v.y * k, 1.0f), std::min(v.z * k, 1.0f), v.w));
}

// ---- global state (defined in state.cpp) ----
extern std::vector<std::shared_ptr<Doc>> docs;
extern int current, nextId, selectTab;
extern std::string status;
extern SDL_AudioDeviceID dev, mic;
extern int devRate;
extern std::atomic<bool> playing, looping;
extern std::atomic<bool> previewLoop;          // an effect preview repeats until stopped
extern std::atomic<size_t> playPos;
extern Timeline playing_song;
extern size_t playStart, playEnd;
extern std::atomic<float> monitorDb;
extern int DEVICE_FRAMES;
extern std::atomic<uint64_t> fed, stamp, lastBlock;
extern bool recording;
extern std::vector<float> take;
extern int micChannels, micRate;
extern std::vector<Voice> voices;
extern bool mtMode;
extern std::atomic<bool> mtPlaying;
extern size_t startOff, head, recAt;
extern std::function<bool(const char*)> dialogAction;
extern std::string dialogSuggest;
extern ImFont* bigFont;
extern bool wantOpen, wantSaveAs, wantQuit, quit;
extern int closing;
extern std::vector<Track> tracks;
extern std::vector<std::vector<Track>> mtUndo, mtRedo;
extern int armed, selTrack, selClip;
extern size_t loopA, loopB;
extern float pps, scrollSec, bpm;
extern bool snap, mtModified;
extern std::vector<MtClipEntry> mtClip;
extern std::vector<Doc*> groupSel;
extern std::atomic<float> vuL[64], vuR[64];
extern std::string projectPath;
extern std::map<int, Cache> cache;
extern std::vector<std::pair<float, float>> takePeaks;
extern ClipboardData clipboard;

// ---- functions ----
struct Effect;
Doc& D();
size_t length(const Timeline& t);
Timeline slice(const Timeline& t, size_t a, size_t b);
Doc& newDoc();
bool blank(const Doc& d);
void replace(size_t a, size_t b, const Timeline& ins, int channels);
void history(std::vector<State>& from, std::vector<State>& to);
void copySel();
void deleteSel();
void cutSel();
void paste();
void selectAll();
Buffer convert(const void* data, size_t bytes, SDL_AudioFormat fmt, int ch, int from, int to);
bool load(const char* path);
bool save(const char* path);
std::string wavBytes(const float* data, size_t frames, int ch, int rate, bool asFloat);
bool writeWav(const std::string& path, const float* data, size_t frames, int ch, int rate, bool asFloat);
bool saveProject(const char* path);
bool loadProject(const char* path);
void audioCallback(void*, Uint8* stream, int bytes);
bool ensureDevice(int rate);
void play();
void stop();
void togglePlay();
void rewindAll();
size_t cursorFrame();
void pollMic();
void finishTake();
void stopAll();
void record();
Cache& cached(const Doc& d);
size_t clipLen(const TClip& c);
size_t winLen(const TClip& c);                   // the source window's length, before any stretch
Buffer stretchedAudio(const TClip& c);           // the window rendered across stretchLen frames (cached)
extern bool timeStretch;                        // the toolbar toggle: on = dragging a right end stretches, off = truncates
size_t projectEnd();
std::shared_ptr<Doc> makeDoc(const std::string& name, const Timeline& song, int rate, int channels);
bool hasSel();
void addTrack();
void mtInit();
void mtSnapshot();
void mtHistory(std::vector<std::vector<Track>>& from, std::vector<std::vector<Track>>& to);
void splitClip();
void mtCopy();
void mtPasteAt(size_t at);
void mtDelete();
void mtDuplicate();
void deleteTrack();
void editClip(std::shared_ptr<Doc> doc);
bool importWav(const char* path);
bool unsavedProject();
size_t snapped(double frames);
void buildVoices(std::vector<Voice>& out);
void refreshVoices();
void mtPlay();
void mtStop();
void mixInto(float* out, const std::vector<Voice>& vs, size_t at, size_t n);
bool exportMix(const char* path);
void mtFinishTake();
void bevel(ImDrawList* d, ImVec2 a, ImVec2 b, bool sunk);
void screw(ImDrawList* d, ImVec2 c);
void panel(ImDrawList* d, ImVec2 a, ImVec2 b);
void style();
bool transportButton(const char* id, Icon icon, const char* tip, bool lit, ImVec2 at);
void transport();
void timelineView();
void tabs();
void waveform();
void menus();
void mtMenus();
void doSave();
void mtSave(bool as);
void removeTab(int i);
void askClose(int i);
void askQuit();
void askFile(bool saving, std::function<bool(const char*)> action, const std::string& suggest);
void confirmDialogs();
void fileDialog();
void keys();
void mtKeys();
void timeDisplay(ImDrawList* d, ImVec2 at, double seconds, bool hot);
void trackHeader(int t, ImVec2 a, ImVec2 b);
bool writeZip(const std::string& path, const std::vector<ZipEntry>& files);
bool readZip(const std::string& path, std::map<std::string, std::string>& files);
void applyEffect(const Effect& e, const float* values);
void fxMenu();
void fxPopup();

// ---- editor volume knob, channel mutes and master meters (set by the audio thread) ----
extern std::atomic<float> liveGain, masterL, masterR;
extern bool simOn;
extern ImVec2 simKnob, simWaveA, simWaveB;
void simView(float sec, float at);
float simScroll();
extern std::atomic<size_t> liveA, liveB;
extern std::atomic<bool> muteL, muteR;
inline void raisePeak(std::atomic<float>& a, float v) {    // lock-free max, safe on the audio thread
    float cur = a.load();
    while (v > cur && !a.compare_exchange_weak(cur, v)) {}
}
void vuBar(ImDrawList* d, ImVec2 a, ImVec2 b, float& needle, float peak);
bool knob(const char* id, const char* name, float* v, float lo, float hi, float reset, const char* fmt);

// ---- multitrack selection, clipboard and meters ----
ImU32 trackColour(int t);
bool isGroupedDoc(Doc* d);
void toggleGroup(Doc* d);
bool hasSelection();
void mtSelectAll();
void mtCut();

// Recording format and conversions (engine/format.cpp) and the New Recording dialog (ui/record_dialog.cpp)
struct RecFormat { int channels = 2; int rate = 48000; int bits = 32; };
extern RecFormat recFormat;
extern bool recDialogOpen, sessionSpecsSet;
void startRecording();
void openSessionSpecs();
void quantize(std::vector<float>& s, int bits);
std::shared_ptr<std::vector<float>> toSessionRate(std::vector<float>& in, int from);
void recordDialog();
void retargetLoop(size_t a, size_t b);
void insertSelectionToTrack();
// Track names (ui/track_name.cpp)
extern bool askTrackName;
void requestNewTrack();
void requestRename(int t);
void trackNameDialog();
// Preferences (core/prefs.cpp, ui/preferences.cpp)
extern std::string outDevName, inDevName;
extern bool prefsOpen;
void loadPrefs();
void savePrefs();
void preferencesDialog();
// Non-destructive trim (multitrack/arrangement.cpp)
Buffer clipAudio(const TClip& c);
void bakeClip(TClip& c);

// Multitrack EQ window and .ctfx presets (shared by the track EQ and the wave-editor FX popup)
extern int eqTrack;                              // track shown in the EQ window, -1 for none
void eqOpen(int t);
void eqWindow();
std::string presetDir();
bool savePreset(const std::string& path, const std::string& effect, const float* v, int n);
bool loadPreset(const std::string& path, const std::string& effect, float* v, int n, std::string& err);

// The draggable EQ curve, used by the track EQ window and the wave-editor EQ
extern const float EQ_HZ[5][2], EQ_QMAX[5];
bool eqCurve(const char* id, float* v, int rate, bool lit, bool* started);

extern SDL_Renderer* uiRenderer;                 // for loading the button pictures

// MP3 / WAV reading
Buffer readAudio(const char* path, int outRate, int& channels, int& rate);   // outRate 0 keeps the file's rate
// Metronome
extern int metroMode;                            // 0 off, 1 on (with count-in), 2 count-in only
extern float metroVol;
extern std::atomic<size_t> countLeft;
extern size_t micSkip;                           // mic frames to drop while the count-in plays
size_t countInBlock(float* out, size_t want);
void songClicks(float* out, size_t n, size_t at);
void updateClick();
size_t startCountIn();
// Autosave
extern bool autosaveOn;
extern int autosaveMins;
bool writeProject(const std::string& path);
std::string recoveredProject();
void autosaveStart();
void autosaveNow();
void autosaveTick();
// Editor wave colour
extern unsigned waveColour;
// Tempo of a stretch of audio, shown and put in the BPM box
void detectTempo(const float* stereo, size_t frames, int rate);
