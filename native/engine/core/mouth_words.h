// SPDX-License-Identifier: GPL-3.0-or-later
// What a mouth says (25 Dec 2026): short words as places of the tongue, the lips and the nose in time, for the instrument and the effect Throat.
// A place is only where the mouth wants to go; it gets there as a real one does, slowly and on its own way (Limbs).
#pragma once
#include "tract.h"

namespace al {
namespace tract {

struct Key { float t, front, open, lips, tip, nose, voice; };       // t 0..1 of the word; voice: how much the folds sound
struct Word { const char* id; int n; Key k[9]; };
// the order is the order of the choice in tools/native-lab/creative_g5.py; the last one, "chat", is made up as it goes
inline const Word* words(int& count) {
    static const Word W[] = {
        {"wow", 4, {{0, 0, .05f, .35f, 0, 0, 1}, {.32f, .15f, 1, .6f, 0, 0, 1}, {.55f, .15f, 1, .6f, 0, 0, 1}, {.9f, 0, .05f, .35f, 0, 0, 1}}},
        {"yeah", 3, {{0, 1, 0, .5f, 0, 0, 1}, {.28f, .92f, .6f, .6f, 0, 0, 1}, {.7f, .6f, .9f, .6f, 0, 0, 1}}},
        {"ohah", 2, {{0, 0, .45f, .45f, 0, 0, 1}, {.5f, .15f, 1, .65f, 0, 0, 1}}},
        {"ayee", 2, {{0, .92f, .6f, .55f, 0, 0, 1}, {.5f, 1, 0, .6f, 0, 0, 1}}},
        {"aeiou", 5, {{0, .1f, 1, .6f, 0, 0, 1}, {.2f, .95f, .5f, .55f, 0, 0, 1}, {.4f, 1, 0, .6f, 0, 0, 1}, {.6f, 0, .5f, .5f, 0, 0, 1}, {.8f, 0, 0, .5f, 0, 0, 1}}},
        {"wah", 3, {{0, .1f, .35f, .16f, 0, 0, 1}, {.3f, .15f, 1, .75f, 0, 0, 1}, {.8f, .1f, .35f, .16f, 0, 0, 1}}},
        {"lala", 3, {{0, .3f, .8f, .55f, .96f, 0, .75f}, {.2f, .15f, 1, .6f, 0, 0, 1}, {.86f, .3f, .8f, .55f, .96f, 0, .75f}}},
        {"mama", 4, {{0, .2f, .8f, 0, 0, 1, .8f}, {.26f, .15f, 1, .6f, 0, .3f, 1}, {.5f, .15f, 1, .65f, 0, 0, 1}, {.88f, .2f, .8f, 0, 0, 1, .8f}}},
        {"nana", 4, {{0, .4f, .7f, .55f, 1, 1, .8f}, {.26f, .15f, 1, .6f, 0, .3f, 1}, {.5f, .15f, 1, .65f, 0, 0, 1}, {.88f, .4f, .7f, .55f, 1, 1, .8f}}},
        {"baba", 4, {{0, .2f, .8f, 0, 0, 0, .25f}, {.13f, .2f, .8f, 0, 0, 0, .5f}, {.17f, .15f, 1, .65f, 0, 0, 1}, {.9f, .2f, .8f, 0, 0, 0, .25f}}},
        {"yoyo", 3, {{0, 1, 0, .55f, 0, 0, 1}, {.3f, 0, .5f, .45f, 0, 0, 1}, {.85f, 1, 0, .55f, 0, 0, 1}}},
        {"om", 4, {{0, .1f, .9f, .6f, 0, 0, 1}, {.25f, 0, .4f, .42f, 0, .1f, 1}, {.55f, 0, .2f, .3f, 0, .4f, 1}, {.75f, 0, .3f, 0, 0, 1, 1}}},
        {"hush", 4, {{0, .15f, .9f, .6f, 0, 0, .15f}, {.3f, .6f, .4f, .5f, .5f, 0, 0}, {.5f, .75f, .25f, .45f, .86f, 0, 0}, {.95f, .15f, .9f, .6f, 0, 0, .15f}}},
        {"chat", 0, {}},
    };
    count = (int)(sizeof W / sizeof W[0]); return W;
}
inline uint32_t dice(uint32_t a) { a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; return a ^ (a >> 16); }
// where the mouth wants to be at place x (0.. ; every whole number is another time round) of word w
inline void say(int w, double x, uint32_t seed, Mouth& m, double& voice) {
    int count; const Word* W = words(count); w = std::max(0, std::min(count - 1, w)); const double r = std::floor(x), u = x - r; const Word& q = W[w];
    if (q.n) { int i = q.n - 1; while (i > 0 && q.k[i].t > u) i--; const Key& k = q.k[i]; m.front = k.front; m.open = k.open; m.lips = k.lips; m.tip = k.tip; m.nose = k.nose; voice = k.voice; return; }
    // chat: four syllables a round, each a consonant and a vowel out of the dice
    const double s = u * 4; const uint32_t h = dice(seed * 7919u + (uint32_t)(r * 4 + std::floor(s)) + 1); const double in = s - std::floor(s); const int con = (int)(h % 7); static const float V[6][3] = {{1, 0, .55f}, {.95f, .5f, .55f}, {.15f, 1, .62f}, {0, .5f, .48f}, {0, 0, .5f}, {.5f, .5f, .5f}};
    const float* v = V[(h >> 8) % 6]; m.front = v[0]; m.open = v[1]; m.lips = v[2]; m.tip = m.nose = 0; voice = 1;
    if (in < .3) { if (con == 1) { m.lips = 0; voice = .35; } else if (con == 2) { m.tip = .98; voice = .6; } else if (con == 3) { m.lips = 0; m.nose = 1; voice = .8; } else if (con == 4) { m.tip = 1; m.nose = 1; voice = .8; } else if (con == 5) { m.tip = .86; voice = 0; } else if (con == 6) { m.front = 1; m.open = 0; } }
}

// Tongue, lips and palate as weights on springs (no overshoot): each has its own slowness, `slide` 1 as when speaking
struct Limbs {
    Mouth at; double voice = 1; double v[7] = {}; bool first = true;
    static void one(double& x, double& v, double to, double tau, double dt) { const double w = 2 / std::max(1e-4, tau), q = w * dt, e = 1 / (1 + q + .48 * q * q + .235 * q * q * q), d = x - to, t = (v + w * d) * dt; v = (v - w * t) * e; x = to + (d + t) * e; }
    void go(const Mouth& to, double vo, double slide, double dt) {
        if (first) { at = to; voice = vo; for (double& q : v) q = 0; first = false; return; }
        one(at.front, v[0], to.front, .075 * slide, dt); one(at.open, v[1], to.open, .075 * slide, dt); one(at.lips, v[2], to.lips, .055 * slide, dt); one(at.tip, v[3], to.tip, .045 * slide, dt);
        one(at.nose, v[4], to.nose, .085 * slide, dt); one(at.squeeze, v[5], to.squeeze, .1 * slide, dt); one(voice, v[6], vo, .03, dt);
    }
};

}  // namespace tract
}  // namespace al
