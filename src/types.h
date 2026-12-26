// Data types shared by every module.
#pragma once
#include <SDL.h>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using Buffer = std::shared_ptr<const std::vector<float>>;
struct Clip { Buffer src; size_t start, len; };
using Timeline = std::vector<Clip>;
struct State { Timeline song; int channels; size_t frontTrim = 0; };
struct Doc {
    int id = 0, channels = 2, rate = 44100, version = 0;
    std::string name, savePath;
    Timeline song;
    std::vector<State> undo, redo;
    size_t selA = 0, selB = 0;                    // equal = just a cursor
    size_t frontTrim = 0;                         // frames cut from the start, so timeline clips stay in time
    bool modified = false;
};
struct Voice { Buffer audio; size_t start; float l, r; int track; size_t skip = 0, len = 0; };
enum Icon { REWIND, STOP, PLAY, LOOP, REC };
// Multitrack mode. Every timeline clip is an editor document (Doc), so edits show up in both places.
// A clip plays a window of its document: trimIn frames in, trimLen frames long (0 = to the end).
// Trimming moves the window, so the audio itself is never changed.
struct TClip { std::shared_ptr<Doc> doc; size_t start; size_t trimIn = 0, trimLen = 0; };
struct MtClipEntry { int trackOff; size_t startOff; std::shared_ptr<Doc> doc; };
          struct Track { std::string name; float db = 0, pan = 0; bool mute = false, solo = false; std::vector<TClip> clips; uint32_t colour = 0; float height = 76; };
struct Cache { int version = -1; Buffer audio; std::vector<std::pair<float, float>> peaks; };
struct ClipboardData { Timeline clips; int rate = 44100, channels = 2; };
struct ZipEntry { std::string name, data; };
