// Plays the presets of one instrument type to WAV files and prints what they are like: for listening, and for the hand that makes them.
//   meldo_render inst_presets.json TYPE DIR [preset ...]     48 kHz, 24 bit; each by its group: chords, a line, a bass line, a phrase
// Build: g++ -O2 -std=c++17 tools/native-lab/meldo_render.cpp native/instruments/meldo.cpp -o /tmp/meldo_render
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst; using al::JValue; using al::parseJson;
struct N { double t, d; int k; double v; };
static std::vector<N> notes(const std::string& g, double& end) {
    std::vector<N> o; const double b = 60.0 / 120;
    auto chord = [&](double t, double d, std::initializer_list<int> k, double v = .75) { for (int q : k) o.push_back({t * b, d * b, q, v}); };
    if (g == "Pad" || g == "Strings" || g == "Texture" || g == "Init") { chord(0, 7.5, {45, 52, 60, 64}); chord(8, 7.5, {41, 53, 57, 60}); end = 20 * b; }
    else if (g == "Bass" || g == "Sub bass") { const int k[] = {33, 33, 45, 33, 36, 33, 31, 43}; for (int i = 0; i < 32; i++) if (i % 4) o.push_back({i * b / 4, b / 5, k[i % 8], i % 4 == 2 ? .95 : .7}); end = 9 * b; }
    else if (g == "Arp") { chord(0, 7.8, {57, 60, 64, 69}, .7); if (true) { o.clear(); const int k[] = {57, 60, 64, 69, 72, 69, 64, 60}; for (int i = 0; i < 32; i++) o.push_back({i * b / 4, b / 4.5, k[i % 8] - (i >= 16 ? 4 : 0), i % 3 ? .65 : .9}); } end = 11 * b; }
    else if (g == "Lead" || g == "Brass") { const double t[] = {0, 1, 1.5, 2, 3, 4, 5, 5.5, 6}, d[] = {.95, .45, .45, .9, .9, .95, .45, .45, 2}; const int k[] = {57, 60, 62, 64, 62, 57, 55, 60, 57}; for (int i = 0; i < 9; i++) o.push_back({t[i] * b, d[i] * b, k[i], i % 2 ? .55 : .95}); end = 10 * b; }
    else if (g == "FX") { chord(0, 15, {45}); end = 20 * b; }
    else { chord(0, .5, {57, 60, 64}); chord(1.5, .5, {57, 60, 64}, .6); chord(2.5, .5, {55, 59, 62}, .9); chord(4, 1.8, {53, 57, 60}); chord(6, 1.8, {52, 55, 59, 71}, .6); end = 12 * b; }
    return o;
}
int main(int c, char** a) {
    if (c < 4) return 1;
    std::ifstream f(a[1]); std::stringstream ss; ss << f.rdbuf(); JValue all; std::string err; if (!parseJson(ss.str(), all, err)) return 2;
    const JValue& list = all[a[2]]["list"];
    printf("%-14s %6s %6s %6s | %s\n", "preset", "rms", "peak", "ms/s", "dB under the loudest band: -100 -250 -700 -2k -6k -20k   side");
    for (const JValue& p : list.a) {
        const std::string id = p["id"].s; if (c > 4) { bool in = false; for (int i = 4; i < c; i++) in |= id == a[i]; if (!in) continue; }
        auto I = makeInstrument(a[2]); I->prepare(48000); I->setTempo(120); I->setJson(p["p"]); I->prepare(48000); I->setTempo(120);
        double end; const std::vector<N> n = notes(p["g"].s, end); const long T = (long)(end * 48000); std::vector<float> L((size_t)T), R((size_t)T);
        const auto t0 = std::chrono::steady_clock::now();
        for (long q = 0; q < T; q += 256) { const int m = (int)std::min<long>(256, T - q); for (const N& z : n) { const long on = (long)(z.t * 48000), off = (long)((z.t + z.d) * 48000); if (on >= q && on < q + m) I->noteOn((int)(on - q), z.k, z.v, off - on); if (off >= q && off < q + m) I->noteOff((int)(off - q), z.k); } I->songBeat(q / 48000.0 * 2, 2 / 48000.0, true); I->process(&L[(size_t)q], &R[(size_t)q], m); }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / end;
        double e = 0, pk = 0, side = 0, bnd[6] = {}, z[5] = {}; const double fr[5] = {100, 250, 700, 2000, 6000}; int bad = 0;
        for (long i = 0; i < T; i++) { const double x = L[(size_t)i], y = R[(size_t)i], m = (x + y) / 2; if (!std::isfinite(x)) bad++; e += (x * x + y * y) / 2; side += (x - y) * (x - y) / 4; pk = std::max({pk, std::fabs(x), std::fabs(y)}); double was = 0; for (int j = 0; j < 5; j++) { z[j] += (m - z[j]) * (1 - std::exp(-6.283 * fr[j] / 48000)); bnd[j] += (z[j] - was) * (z[j] - was); was = z[j]; } bnd[5] += (m - was) * (m - was); }
        double top = 1e-12; for (double q : bnd) top = std::max(top, q);
        printf("%-14s %6.1f %6.1f %6.1f |", id.c_str(), 10 * std::log10(e / T + 1e-12), 20 * std::log10(pk + 1e-9), ms); for (double q : bnd) printf(" %4.0f", 10 * std::log10(q / top + 1e-12)); printf("   %4.0f%s\n", 10 * std::log10(side / (e + 1e-12) + 1e-12), bad ? "  BAD NUMBERS" : "");
        if (std::strcmp(a[3], "-")) { FILE* w = std::fopen((std::string(a[3]) + "/" + id + ".wav").c_str(), "wb"); if (!w) return 3; const uint32_t bytes = (uint32_t)T * 6; auto u4 = [&](uint32_t v) { std::fwrite(&v, 4, 1, w); }; auto u2 = [&](uint16_t v) { std::fwrite(&v, 2, 1, w); };
            std::fwrite("RIFF", 1, 4, w); u4(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, w); u4(16); u2(1); u2(2); u4(48000); u4(288000); u2(6); u2(24); std::fwrite("data", 1, 4, w); u4(bytes);
            for (long i = 0; i < T; i++) for (float v : {L[(size_t)i], R[(size_t)i]}) { const int32_t s = (int32_t)std::lround(std::max(-1.f, std::min(1.f, v)) * 8388607); std::fwrite(&s, 3, 1, w); } std::fclose(w); }
    }
}
