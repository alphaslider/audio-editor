# Audio Editor

A WAV editor and multitrack recorder in C++17, using SDL2 and Dear ImGui.

## Build

    sudo apt install build-essential git libsdl2-dev
    sh build.sh
    ./editor

`sh build.sh test` runs the tests.

## Layout

    src/core/        documents, undo, cut/copy/paste
    src/engine/      playback and recording
    src/multitrack/  arrangement and mixer
    src/io/          WAV, ZIP and project files
    src/fx/          one file per effect
    src/ui/          transport, timeline, editor view, menus
    tests/           headless tests

## Adding an effect

Copy `src/fx/gain.cpp`, change the name, knobs and `run` function, then rebuild.
It shows up in the FX menu by itself.
