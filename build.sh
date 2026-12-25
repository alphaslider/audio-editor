#!/bin/sh
# sh build.sh        build ./editor
# sh build.sh test   build and run the tests
# First time only: sudo apt install build-essential git libsdl2-dev
set -e
cd "$(dirname "$0")"
[ -d imgui ] || git clone --depth 1 --branch v1.91.5 https://github.com/ocornut/imgui.git
mkdir -p obj
FLAGS="-std=c++17 -O2 -Isrc -Iimgui -Iimgui/backends $(sdl2-config --cflags)"
OBJS=""
for f in $(find src -name '*.cpp' | sort) imgui/imgui.cpp imgui/imgui_draw.cpp imgui/imgui_tables.cpp \
         imgui/imgui_widgets.cpp imgui/backends/imgui_impl_sdl2.cpp imgui/backends/imgui_impl_sdlrenderer2.cpp; do
    o="obj/$(echo "${f%.cpp}" | tr / _).o"
    OBJS="$OBJS $o"
    if [ ! -f "$o" ] || [ "$f" -nt "$o" ] || [ -n "$(find src -name '*.h' -newer "$o")" ]; then
        echo "Compiling $f"
        g++ $FLAGS -c "$f" -o "$o"
    fi
done
g++ $OBJS -o editor $(sdl2-config --libs)
if [ "$1" = test ]; then
    g++ $FLAGS -DSDL_MAIN_HANDLED tests/test_main.cpp $(echo $OBJS | sed 's|obj/src_main.o||') -o obj/tests $(sdl2-config --libs)
    SDL_AUDIODRIVER=dummy ./obj/tests
else
    echo "Done. Run: ./editor"
fi
