// "Find BPM": works out the tempo and puts it in the multitrack BPM box.
#include "app.h"
#include "dsp/bpm.h"

void detectTempo(const float* stereo, size_t frames, int rate) {
    double found = findBpm(stereo, frames, rate);
    if (found <= 0) { status = "Couldn't find a tempo. Select a longer loop with a clear beat."; return; }
    while (found > 190) found /= 2;
    while (found < 60) found *= 2;
    bpm = (float)std::clamp(found, 40.0, 240.0);
    char text[96];
    std::snprintf(text, sizeof text, "Tempo %.1f BPM (half/double: use /2 x2 in multitrack)", found);
    status = text;
}
