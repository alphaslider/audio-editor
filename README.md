# Audio Editor (Cool Tools Pro)

A wave editor and multitrack recorder for Linux in C++17, using SDL2 and Dear ImGui.
Version 28.

![The wave editor](Screenshot%202026-12-27%2010.57.11%20AM.png)

## Features

**Wave editor**
- Record mono or stereo, from 4-bit to 32-bit float, at a choice of sample rates
- Open WAV and MP3, save WAV, tabs, undo and redo, cut, copy and paste
- Effects with live looping preview, including a parametric EQ and a 3 band DJ EQ
- Find BPM from a selection, wave colour wheel, L/R mute

**Multitrack**
- Tracks with volume, pan, mute, solo, colour wheel and VU meters
- Drag the left end of a clip to trim it; drag the right end to time stretch or trim
- Snap to the beat, loop region, metronome with count-in
- Parametric EQ per track, with a curve you can drag or draw
- Project zip files and WAV mixdown export

**Also**
- Autosave with project recovery
- Effect presets saved as `.ctfx` files
- Choice of audio input and output devices

## Build

On Debian, Ubuntu or a Chromebook:

    sudo apt install build-essential git libsdl2-dev
    sh build.sh
    ./editor

The first build downloads Dear ImGui, so it needs internet. `sh build.sh test` runs the tests.

## Layout

    src/core/        documents, undo, editing, preferences, autosave
    src/engine/      playback, recording, metronome
    src/multitrack/  arrangement and mixer
    src/dsp/         EQ and tempo detection
    src/io/          WAV, MP3, ZIP, project and preset files
    src/fx/          one file per effect
    src/ui/          transport, timeline, editor view, menus
    assets/          transport button pictures
    tests/           headless tests

## Adding an effect

Copy `src/fx/gain.cpp`, change the name, knobs and `run` function, then rebuild.
It shows up in the FX menu by itself.

## Credits

[Dear ImGui](https://github.com/ocornut/imgui), [SDL2](https://libsdl.org) and
[dr_mp3](https://github.com/mackron/dr_libs) by David Reid.
