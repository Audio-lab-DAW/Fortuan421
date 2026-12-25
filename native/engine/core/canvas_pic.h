// SPDX-License-Identifier: GPL-3.0-or-later
// Canvas's picture (25 Dec 2026), for the instrument (native/instruments/canvs.cpp) and the app, which paints on it. std only.
//
//   Sheet     512 columns of 192 rows, the lowest row first; a place holds how loud (0..31, 1.5 dB apart) and where between left and right (seven places),
//             or "wiped": there a sound that was dropped in is silent too
//   text      the sheet as the song keeps it: "C1" and base64 of runs, a row after the other; "@name" is one of the pictures drawn here
//   Brush     one stroke of the brush, the same for the mouse, the drawn pictures and a photo
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace al {
namespace canvas {

constexpr int W = 512, H = 192; constexpr uint8_t kWiped = 0x80;
inline int levelOf(uint8_t c) { return c & 31; }
inline int sideOf(uint8_t c) { const int s = c >> 5; return s == 4 ? 0 : s > 4 ? s - 8 : s; }   // -3 left .. 3 right
inline uint8_t cell(int level, int side) { level = std::min(31, std::max(0, level)); return level ? (uint8_t)(level | ((std::min(3, std::max(-3, side)) & 7) << 5)) : (uint8_t)0; }
inline float loudness(int level) { return level ? (float)std::pow(10.0, (level - 31) * 1.5 / 20) : 0.f; }

inline double chance(uint32_t n) { n = (n ^ 61u) ^ (n >> 16); n *= 9u; n ^= n >> 4; n *= 0x27d4eb2du; n ^= n >> 15; return n * 2.3283064365386963e-10; }

struct Sheet {
    std::vector<uint8_t> c = std::vector<uint8_t>((size_t)W * H, 0);
    uint8_t& at(int x, int r) { return c[(size_t)r * W + (size_t)x]; }
    uint8_t at(int x, int r) const { return c[(size_t)r * W + (size_t)x]; }
    void clear() { std::fill(c.begin(), c.end(), (uint8_t)0); }
    bool empty() const { for (uint8_t v : c) if (v) return false; return true; }
};

// ---- the text
namespace text {
inline const char* letters() { return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"; }
// a run: 0..127 = so many + 1 places as they are; 128..254 = so many - 125 times the next one; 255, a, b, v: a * 256 + b times v
struct Out {
    std::string s; uint32_t acc = 0; int bits = 0;
    void put(uint8_t v) { acc = acc << 8 | v; bits += 8; while (bits >= 6) { bits -= 6; s += letters()[acc >> bits & 63]; } }
    void end() { if (bits) { s += letters()[acc << (6 - bits) & 63]; bits = 0; } }
};
}  // namespace text

inline std::string encode(const Sheet& q) {
    text::Out o; o.s = "C1"; const uint8_t* p = q.c.data(); const size_t n = q.c.size();
    for (size_t i = 0; i < n;) {
        size_t run = 1; while (i + run < n && run < 65535 && p[i + run] == p[i]) run++;
        if (run >= 130) { o.put(255); o.put((uint8_t)(run >> 8)); o.put((uint8_t)run); o.put(p[i]); i += run; continue; }
        if (run >= 3) { o.put((uint8_t)(run + 125 - (run + 125 > 254 ? run + 125 - 254 : 0))); o.put(p[i]); i += std::min<size_t>(run, 129); continue; }
        size_t m = i + run; while (m < n && m - i < 128 && !(m + 2 < n && p[m] == p[m + 1] && p[m] == p[m + 2])) m++;
        m = std::min(m, i + 128); o.put((uint8_t)(m - i - 1)); for (; i < m; i++) o.put(p[i]);
    }
    o.end(); return o.s;
}
// into W * H places, nothing allocated; false: no picture of ours (the places are left empty)
inline bool decode(const std::string& s, uint8_t* cells) {
    const size_t n = (size_t)W * H; std::memset(cells, 0, n);
    if (s.size() < 2 || s[0] != 'C' || s[1] != '1') return false;
    size_t i = 2, at = 0; uint32_t acc = 0; int bits = 0;
    auto get = [&]() -> int {
        while (bits < 8) { if (i >= s.size()) return -1; const char ch = s[i++]; const int v = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= 'a' && ch <= 'z' ? ch - 'a' + 26 : ch >= '0' && ch <= '9' ? ch - '0' + 52 : ch == '-' ? 62 : ch == '_' ? 63 : -1; if (v < 0) return -1; acc = acc << 6 | (uint32_t)v; bits += 6; }
        bits -= 8; return (int)(acc >> bits & 255);
    };
    while (at < n) {
        const int t = get(); if (t < 0) break;
        if (t < 128) { for (int k = 0; k <= t; k++) { const int v = get(); if (v < 0 || at >= n) return at > 0; cells[at++] = (uint8_t)v; } continue; }
        size_t run = (size_t)t - 125; if (t == 255) { const int a = get(), b = get(); if (a < 0 || b < 0) break; run = (size_t)a * 256 + (size_t)b; }
        const int v = get(); if (v < 0) break; run = std::min(run, n - at); std::memset(cells + at, v, run); at += run;
    }
    return true;
}

// ---- the brush: a stroke from one place to the next. In columns and rows, so a stroke is as sharp as the sheet
struct Brush { double size = 2; int level = 26, side = 0; bool wipe = false, soft = false; double flat = 1; };   // size: rows across; flat: how many columns a row's width is
inline void stroke(uint8_t* c, double x0, double y0, double x1, double y1, const Brush& b) {
    const double r = std::max(.5, b.size * .5), rx = r * b.flat, dx = (x1 - x0) / b.flat, dy = y1 - y0, l2 = dx * dx + dy * dy;
    const int a0 = std::max(0, (int)std::floor(std::min(x0, x1) - rx)), a1 = std::min(W - 1, (int)std::ceil(std::max(x0, x1) + rx)), r0 = std::max(0, (int)std::floor(std::min(y0, y1) - r)), r1 = std::min(H - 1, (int)std::ceil(std::max(y0, y1) + r));
    for (int y = r0; y <= r1; y++) for (int x = a0; x <= a1; x++) {
        const double px = (x + .5 - x0) / b.flat, py = y + .5 - y0, u = l2 > 0 ? std::min(1., std::max(0., (px * dx + py * dy) / l2)) : 0, ex = px - u * dx, ey = py - u * dy, d = std::sqrt(ex * ex + ey * ey);
        if (d > r) continue;
        uint8_t& q = c[(size_t)y * W + (size_t)x];
        if (b.wipe) { q = kWiped; continue; }
        const int v = b.soft ? (int)std::lround(b.level - 14 * (d / r) * (d / r)) : b.level;
        if (v > levelOf(q) || !b.soft || d < .5 * r) q = cell(std::max(1, v), b.side);
    }
}

// ---- the pictures drawn here. Rows are half semitones from C1 (note 24) up to C9
struct Draw {
    uint8_t* c;
    static double row(double note) { return (note - 24) * 2 + .5; }
    void dot(int x, int y, double v, int side) { if (x < 0 || x >= W || y < 0 || y >= H || v < 1) return; uint8_t& q = c[(size_t)y * W + (size_t)x]; if (v > levelOf(q)) q = cell((int)std::lround(v), side); }
    // a tone from x0 to x1 (0..1): from one note to another, from one loudness to another; bend: how the way between is curved
    void tone(double x0, double x1, double n0, double n1, double v0, double v1, int side = 0, double thick = 1, double bend = 1) {
        const int a = (int)std::lround(x0 * W), b = std::max(a + 1, (int)std::lround(x1 * W));
        for (int x = std::max(0, a); x < std::min(W, b); x++) { const double u = (double)(x - a) / (b - a), y = row(n0 + (n1 - n0) * std::pow(u, bend)), v = v0 + (v1 - v0) * u; const int lo = (int)std::floor(y - thick * .5 + .5), n = std::max(1, (int)std::lround(thick)); for (int k = 0; k < n; k++) dot(x, thick < 1.5 ? (int)std::floor(y) : lo + k, v, side); }
    }
    void harmonics(double x0, double x1, double note, int n, double v0, double v1, double fall, int side = 0) { for (int h = 1; h <= n; h++) tone(x0, x1, note + 12 * std::log2((double)h), note + 12 * std::log2((double)h), v0 - fall * std::log2((double)h), v1 - fall * 1.6 * std::log2((double)h), side ? side : h == 1 ? 0 : (h & 1 ? 1 : -1) * (h % 3)); }
};

struct Named { const char *id, *name; };
inline const Named* names(int& n) {
    static const Named N[] = {{"421", "4:2:1"}, {"mountains", "Mountains"}, {"rain", "Rain"}, {"stars", "Stars"}, {"sunrise", "Sunrise"}, {"weave", "Weave"}, {"birds", "Birds"}, {"bars", "Four chords"}, {"bell", "Bell"}, {"string", "String"},
        {"pulse", "Pulse"}, {"stairs", "Stairs"}, {"waves", "Waves"}, {"river", "River"}, {"city", "City"}, {"spiral", "Spiral"}, {"bass", "Bass line"}, {"mouth", "Mouth"}, {"fall", "Falling"}, {"rise", "Rising"}, {"net", "Net"}, {"organ", "Organ"}, {"pluck", "Pluck"}, {"brass", "Brass"}, {"low", "Low drone"}, {"glass", "Glass"}, {"moon", "Moon"}, {"empty", "Empty sheet"}};
    n = (int)(sizeof N / sizeof N[0]); return N;
}
inline bool drawn(const std::string& id, uint8_t* cells) {
    std::memset(cells, 0, (size_t)W * H); Draw d{cells}; const double pi = 3.14159265358979; static const int kPent[5] = {0, 3, 5, 7, 10};
    auto pent = [](int k) { return 12 * (int)std::floor(k / 5.0) + kPent[((k % 5) + 5) % 5]; };
    if (id == "empty") return true;
    if (id == "421") {   // the name, five dots wide a letter, every dot a held note of the chord
        static const char* G[5] = {"X  X.XXX.  X", "X  X.  X. XX", "XXXX. XX.  X", "   X.X  .  X", "   X.XXX. XXX"};
        static const int notes[5] = {84, 79, 75, 72, 67};
        for (int r = 0; r < 5; r++) { int k = 0; for (const char* p = G[r]; *p; p++, k++) if (*p == 'X') { const double x = .06 + k * .07; for (int t = -2; t <= 2; t++) d.tone(x, x + .062, notes[r] + t * .5, notes[r] + t * .5, t ? 12 : 29, t ? 8 : 24, (k - 6) / 2); } }
        d.tone(.06, .94, 36, 36, 25, 25); d.tone(.06, .94, 48, 48, 21, 21); return true;
    }
    if (id == "mountains") {
        for (int m = 0; m < 3; m++) for (int x = 0; x < W; x++) { const double u = (double)x / W; double y = 0, a = 1; for (int o = 0; o < 5; o++, a *= .5) { const double f = (2 << o) * (1 + m * .5), p = u * f; const int i = (int)p; const double g = p - i, s = g * g * (3 - 2 * g); y += a * ((1 - s) * chance((uint32_t)(i % (int)f + o * 97 + m * 977)) + s * chance((uint32_t)((i + 1) % (int)f + o * 97 + m * 977))); }
            const double n = 40 + m * 17 + y * 14; for (int k = 0; k < 9 - m * 2; k++) d.dot(x, (int)Draw::row(n) - k * 5, 29 - k * 2.6 - m * 3, m - 1); }
        return true;
    }
    if (id == "rain") { for (int i = 0; i < 150; i++) { const double x = std::floor(chance((uint32_t)i * 3 + 1) * 64) / 64, n = 48 + pent((int)(chance((uint32_t)i * 7 + 2) * 20)), v = 14 + 16 * chance((uint32_t)i * 5 + 3); d.tone(x, x + .012 + .03 * chance((uint32_t)i + 900), n, n, v, v - 9, (int)std::lround(chance((uint32_t)i * 11 + 4) * 6 - 3)); } return true; }
    if (id == "stars") { for (int i = 0; i < 90; i++) { const double x = chance((uint32_t)i * 13 + 1), n = 72 + pent((int)(chance((uint32_t)i * 17 + 2) * 18)), v = 12 + 18 * std::pow(chance((uint32_t)i * 19 + 3), 2); d.tone(x, x + .006, n, n, v, v, (int)std::lround(chance((uint32_t)i * 23 + 4) * 6 - 3)); } for (int k = 0; k < 4; k++) d.tone(0, 1, 48 + pent(k * 2), 48 + pent(k * 2), 13, 13, k - 1); return true; }
    if (id == "sunrise") { for (int i = 0; i < 22; i++) { const double to = 36 + pent(i); d.tone(.02 + .003 * i, .86, 48, to, 12, 27 - i * .5, (i % 7) - 3, 1, .8 + .5 * (i % 3)); d.tone(.86, 1, to, to, 27 - i * .5, 18 - i * .5, (i % 7) - 3); } return true; }
    if (id == "weave") { for (int i = 0; i < 12; i++) { const double a = 40 + pent(i), b = 40 + pent(17 - i); d.tone(0, .5, a, b, 24, 24, i % 3 - 1, 1, 1); d.tone(.5, 1, b, a, 24, 24, 1 - i % 3, 1, 1); } return true; }
    if (id == "birds") { for (int i = 0; i < 26; i++) { const double x = std::floor(chance((uint32_t)i * 29 + 5) * 48) / 48, n = 86 + 24 * chance((uint32_t)i * 31 + 1); const int k = 1 + (int)(4 * chance((uint32_t)i * 37 + 2)), s = (int)std::lround(chance((uint32_t)i * 41) * 6 - 3); for (int j = 0; j < k; j++) { const double z = x + j * .016, up = 3 + 7 * chance((uint32_t)(i * 43 + j)); d.tone(z, z + .005, n, n + up, 22, 28, s, 1); d.tone(z + .005, z + .012, n + up, n - 2, 28, 14, s, 1); } } return true; }
    if (id == "bars") { static const int C[4][5] = {{45, 57, 60, 64, 71}, {41, 57, 60, 64, 67}, {48, 55, 60, 64, 71}, {43, 55, 59, 62, 69}}; for (int k = 0; k < 4; k++) for (int i = 0; i < 5; i++) { const double x = k * .25; d.tone(x, x + .245, C[k][i], C[k][i], i ? 25 : 28, i ? 22 : 25, i ? (i % 2 ? i / 2 + 1 : -i / 2) : 0); d.tone(x + .03 * i, x + .245, C[k][i] + 12, C[k][i] + 12, 6, 19, i % 3 - 1); d.tone(x + .1, x + .245, C[k][i] + 24, C[k][i] + 24, 2, 14, 1 - i % 3); } return true; }
    if (id == "bell") { static const double R[] = {.5, 1, 1.19, 1.5, 2, 2.51, 2.66, 3.01, 4.02, 5.33, 6.7, 8.2}, V[] = {23, 27, 25, 22, 29, 18, 20, 21, 20, 18, 15, 13}, T[] = {1, .92, .7, .62, .5, .4, .36, .3, .24, .17, .12, .08}; for (int i = 0; i < 12; i++) d.tone(0, T[i], 60 + 12 * std::log2(R[i]), 60 + 12 * std::log2(R[i]), V[i], 2, i % 7 - 3); return true; }
    if (id == "string" || id == "brass" || id == "pluck") {
        const bool pl = id == "pluck", br = id == "brass";
        for (int h = 1; h <= 28; h++) { const double n = 60 + 12 * std::log2((double)h), v = 30 - 3.4 * std::log2((double)h) - (h > 1 && h % 7 == 0 ? 3 : 0); const int s = h < 2 ? 0 : (h & 1 ? 1 : -1) * (h % 4);
            if (pl) d.tone(0, std::max(.02, .8 / std::pow((double)h, .85)), n, n, v + (h % 3 ? 0 : -4), 1, s);
            else if (br) { d.tone(.006 * std::log2((double)h) * 4, .2, n, n, v - 9, v, s); d.tone(.2, .9, n, n, v, v - 3 * std::log2((double)h) * .4, s); d.tone(.9, 1, n, n, v - 3, 2, s); }
            else for (int k = 0; k < 8; k++) { const double w = 2.2 * chance((uint32_t)(h * 51 + k)), z = 2.2 * chance((uint32_t)(h * 51 + (k + 1) % 8)); d.tone(k / 8.0, (k + 1) / 8.0, n, n, v - w, v - z, s); } }
        return true;
    }
    if (id == "pulse") { static const int B[16] = {3, 0, 1, 2, 0, 3, 0, 1, 2, 0, 3, 0, 1, 2, 3, 1}; static const int N[6] = {48, 60, 63, 67, 70, 74}; for (int k = 0; k < 16; k++) if (B[k]) for (int i = 0; i < 6; i++) { const double l = B[k] == 3 ? .045 : .022; for (int h = 1; h < 5; h++) d.tone(k / 16.0, k / 16.0 + l / std::sqrt((double)h), N[i] + 12 * std::log2((double)h), N[i] + 12 * std::log2((double)h), 22 + 2.5 * B[k] - 3.4 * h, 10 - h, i % 7 - 3); } return true; }
    if (id == "stairs") { for (int k = 0; k < 16; k++) { const double x = k / 16.0, n = 48 + pent((k * 3) % 11 + (k > 7 ? 2 : 0)); d.tone(x, x + .05, n, n, 29, 14, k % 5 - 2); d.tone(x, x + .03, n + 12, n + 12, 23, 6, 2 - k % 5); d.tone(x, x + .018, n + 19, n + 19, 19, 3, 0); d.tone(x, x + .012, n + 28, n + 28, 15, 2, 1); } return true; }
    if (id == "waves") { for (int i = 0; i < 7; i++) for (int x = 0; x < W; x++) { const double u = (double)x / W, n = 45 + pent(i * 2) + (1.5 + i * .6) * std::sin(2 * pi * (u * (1 + i % 3) + i * .17)); d.dot(x, (int)Draw::row(n), 23 + 6 * std::sin(2 * pi * (u * (2 + i % 2) + i * .31)) - i * .8, i % 7 - 3); } return true; }
    if (id == "river") { for (int i = 0; i < 700; i++) { const double x = chance((uint32_t)i * 3 + 11), g = (chance((uint32_t)i * 5 + 12) + chance((uint32_t)i * 7 + 13) + chance((uint32_t)i * 11 + 14)) / 1.5 - 1, n = 74 + 9 * std::sin(2 * pi * x) + 5 * std::sin(6 * pi * x + 1) + 17 * g; d.tone(x, x + .02 + .05 * chance((uint32_t)i + 77), n, n, 10 + 15 * (1 - std::fabs(g)), 6, (int)std::lround(3 * g * 1.6)); } return true; }
    if (id == "city") { double x = 0; for (int i = 0; x < 1; i++) { const double w = .03 + .05 * chance((uint32_t)i * 3 + 8), top = 44 + pent(3 + (int)(13 * chance((uint32_t)i * 7 + 9))); for (double n = 36; n <= top; n += 1) if (std::fmod(n, 12) == 0 || std::fmod(n, 12) == 7 || n == top || (std::fmod(n, 12) == 3 && n > 50)) d.tone(x, x + w * .86, n, n, n == top ? 28 : 18, n == top ? 25 : 14, i % 7 - 3); x += w; } return true; }
    if (id == "spiral") { for (int k = 0; k < 2600; k++) { const double u = k / 2600.0, a = u * 2 * pi * 4.5, r = .06 + .9 * u; d.dot((int)(W * (.5 + .48 * r * std::cos(a))), (int)(H * .5 + H * .44 * r * std::sin(a)), 28 - 9 * u, (int)std::lround(3 * std::cos(a))); } return true; }
    if (id == "bass") { static const int N[16] = {0, -1, 0, 12, -1, 0, -1, 3, 0, -1, 0, 12, -1, 10, 7, 3}; for (int k = 0; k < 16; k++) if (N[k] >= 0) for (int h = 1; h <= 9; h++) { const double n = 36 + N[k] + 12 * std::log2((double)h), x = k / 16.0; d.tone(x, x + .042 / (1 + .14 * (h - 1)), n, n, 31 - 2.6 * (h - 1), 22 - 3 * (h - 1), h < 3 ? 0 : h % 2 ? 1 : -1); } return true; }
    if (id == "mouth") {   // a voice at C3: where the mouth lets the overtones through moves from ah to ee to oh and back
        static const double F[5][3] = {{730, 1090, 2440}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}, {730, 1090, 2440}};
        for (int x = 0; x < W; x++) { const double u = 4.0 * x / W; const int k = std::min(3, (int)u); const double g = u - k, s = g * g * (3 - 2 * g); for (int h = 1; h <= 40; h++) { const double hz = 130.81 * h; double v = -30; for (int f = 0; f < 3; f++) { const double c = F[k][f] + (F[k + 1][f] - F[k][f]) * s, w = 70 + 50 * f; v = std::max(v, -4.0 * f + 10 * std::log10(1 / (1 + std::pow((hz - c) / w, 2) * .35))); } d.dot(x, (int)Draw::row(48 + 12 * std::log2((double)h)), 30 + std::max(-26.0, v) / 1.5 - 1.2 * std::log2((double)h), h % 5 - 2); } }
        return true;
    }
    if (id == "fall") { for (int i = 0; i < 16; i++) d.tone(i * .045, std::min(1.0, .3 + i * .05), 108 - i, 36 + pent(i % 6), 27, 10, i % 7 - 3, 1, .7); return true; }
    if (id == "rise") { for (int i = 0; i < 14; i++) { d.tone(0, 1, 30 + i * 1.5, 60 + pent(i), 7, 27 - i * .4, i % 7 - 3, 1, 2.2); } for (int i = 0; i < 180; i++) { const double x = std::pow(chance((uint32_t)i * 3 + 5), .5), n = 70 + 45 * x * chance((uint32_t)i * 5 + 6); d.tone(x, x + .012, n, n, 4 + 18 * x, 3, (int)std::lround(6 * chance((uint32_t)i * 9) - 3)); } return true; }
    if (id == "net") { for (int i = 0; i < 9; i++) d.tone(0, 1, 40 + pent(i * 2), 40 + pent(i * 2), 15, 15, i % 7 - 3); for (int k = 0; k < 16; k += 2) for (int i = 0; i < 9; i++) if (chance((uint32_t)(k * 13 + i)) > .45) d.tone(k / 16.0, k / 16.0 + .02, 40 + pent(i * 2), 40 + pent(i * 2), 29, 17, i % 7 - 3); return true; }
    if (id == "organ") { static const double R[] = {.5, 1, 1.5, 2, 3, 4, 5, 6, 8}, V[] = {25, 29, 20, 26, 22, 21, 14, 16, 18}; for (int i = 0; i < 9; i++) d.tone(0, 1, 60 + 12 * std::log2(R[i]), 60 + 12 * std::log2(R[i]), V[i], V[i], i % 5 - 2); return true; }
    if (id == "low") { for (int h = 1; h <= 20; h++) for (int k = 0; k < 6; k++) { const double n = 36 + 12 * std::log2((double)h), a = 28 - 2.6 * std::log2((double)h) - 9 * chance((uint32_t)(h * 7 + k)) * (h > 2), b = 28 - 2.6 * std::log2((double)h) - 9 * chance((uint32_t)(h * 7 + (k + 1) % 6)) * (h > 2); d.tone(k / 6.0, (k + 1) / 6.0, n, n, a, b, h < 3 ? 0 : h % 7 - 3); } return true; }
    if (id == "glass") { for (int i = 0; i < 24; i++) { const double x = std::floor(chance((uint32_t)i * 3 + 21) * 32) / 32, n = 72 + pent((int)(chance((uint32_t)i * 7 + 22) * 12)); static const double R[4] = {1, 2.32, 4.25, 6.63}; for (int j = 0; j < 4; j++) d.tone(x, x + .2 / (1 + j * 1.4), n + 12 * std::log2(R[j]), n + 12 * std::log2(R[j]), 27 - j * 5, 2, i % 7 - 3); } return true; }
    if (id == "moon") { for (int x = 0; x < W; x++) for (int y = 0; y < H; y++) { const double u = (x + .5) / W * 2 - 1, v = (y + .5 - 82) / 62, a = u * u * 1.35 + v * v, b = (u - .34) * (u - .34) * 1.35 + (v - .16) * (v - .16); if (a < 1 && b > .72 && y % 4 == 1) d.dot(x, y, 12 + 15 * std::sqrt(1 - a) + 4 * chance((uint32_t)(y * 77 + x / 24)), (int)std::lround(u * 3)); } return true; }
    return false;
}
inline bool open(const std::string& s, uint8_t* cells) { if (!s.empty() && s[0] == '@') return drawn(s.substr(1), cells); if (s.empty()) return drawn("421", cells); return decode(s, cells); }

}  // namespace canvas
}  // namespace al
