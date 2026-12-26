// Controller vibration driven by the game's own health bars.
// The game keeps the two health values in RAM: word 0x5E50 = P1 (left bar), 0x5E44 = P2 (right bar); 161 = full, 0 outside fights.
// A hit makes the bar drain by 1 point per frame, so a hit = a drain that starts after >= 3 quiet frames. Stronger pulses fire when the
// same drain reaches 12 and 24 points. The first ~1.5 s of a fight is ignored (the bars animate while filling).
#pragma once
#include <stdint.h>

struct RumbleEvent { int player = -1; int strength = 0; int ms = 0; };   // strength 1..100, player 0/1, player < 0 = nothing

struct Rumble {
    int prev[2] = {0, 0}, quiet[2] = {99, 99}, drained[2] = {0, 0};
    int armed = 0;
    RumbleEvent ev[4];
    // call once per emulated frame with the RAM words; returns the number of events written to ev[]
    int update(const uint16_t *ram)
    {
        int h[2] = {ram[0x5e50], ram[0x5e44]};
        int n = 0;
        if (h[0] == 0 && h[1] == 0) { armed = 0; for (int p = 0; p < 2; p++) { prev[p] = 0; quiet[p] = 99; drained[p] = 0; } return 0; }
        if (h[0] > 161 || h[1] > 161) { for (int p = 0; p < 2; p++) { prev[p] = h[p]; quiet[p] = 99; drained[p] = 0; } return 0; }   // not a health pair
        armed++;
        for (int p = 0; p < 2; p++) {
            int d = prev[p] - h[p];
            if (d > 0) {
                if (quiet[p] >= 3) drained[p] = 0;                                   // a new hit starts
                bool fresh = quiet[p] >= 3;
                int before = drained[p]; drained[p] += d; quiet[p] = 0;
                if (armed >= 90) {
                    if (h[p] == 0 && h[1 - p] > 0) ev[n++] = {p, 100, 450};          // knocked out
                    else if (fresh) ev[n++] = {p, 45, 120};
                    else if (before < 12 && drained[p] >= 12) ev[n++] = {p, 75, 180};
                    else if (before < 24 && drained[p] >= 24) ev[n++] = {p, 100, 250};
                }
            } else {
                if (d < 0) drained[p] = 0;                                           // bar refilling
                if (quiet[p] < 99) quiet[p]++;
            }
            prev[p] = h[p];
        }
        return n;
    }
};
