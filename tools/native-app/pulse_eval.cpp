// Fortuan Native (task CPT): how often findPulse (native/app/midiwin/pulse.h) finds the tempo of made-up playing.
// Not part of the build or the checks: a bench for whoever tunes pulse.cpp. Numbers in docs/native-ui/capture-chordmatch.md.
//   g++ -O2 -std=c++20 -Inative/app tools/native-app/pulse_eval.cpp native/app/midiwin/pulse.cpp -o /tmp/pulse_eval
//   /tmp/pulse_eval [most the tempo drifts, 0.04] [phrases of each kind, 150] [v = a line for each kind]
// Nine kinds of rhythm, 70 to 170 bpm, 2 to 16 bars, each press 6 to 22 ms off. "empty" = an empty song (any tempo from
// 60 to 200), "song" = beside a song whose tempo is 7 % under to 8 % over the played one. ok = the tempo it was made at,
// oct = half or double, none = no beat found, the rest = another tempo (x1.5 = one and a half times, ...).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <string>
#include <vector>

#include "midiwin/pulse.h"

using namespace fn::midiwin;

static std::mt19937 R(5);
static double U(double a, double b) { return std::uniform_real_distribution<double>(a, b)(R); }
static double bell(double s) { return std::normal_distribution<double>(0, s)(R); }

struct Played { std::vector<double> t, pos; };

static Played phrase(double bpm, const std::string& kind, int bars, double offSec, double drift) {
  const double beat = 60 / bpm;
  std::vector<double> pos;
  for (int b = 0; b < bars * 4; ++b) {
    std::vector<double> st;
    if (kind == "quarters") st = {0};
    else if (kind == "eighths") st = {0, 0.5};
    else if (kind == "16ths") st = {0, 0.25, 0.5, 0.75};
    else if (kind == "mixed") { const double c[4] = {0, 0.25, 0.5, 0.75}, pr[4] = {0.75, 0.2, 0.6, 0.25}; for (int i = 0; i < 4; ++i) if (U(0, 1) < pr[i]) st.push_back(c[i]); }
    else if (kind == "syncopated") { const double c[3] = {0, 0.5, 0.75}, pr[3] = {0.45, 0.55, 0.4}; for (int i = 0; i < 3; ++i) if (U(0, 1) < pr[i]) st.push_back(c[i]); }
    else if (kind == "triplets") { if (U(0, 1) < 0.6) st = {0, 1 / 3., 2 / 3.}; else st = {0}; }
    else if (kind == "halves") { if (b % 2 == 0) st = {0}; }
    else if (kind == "tune") { const double r = U(0, 1); if (r < 0.45) st = {0}; else if (r < 0.8) st = {0, 0.5}; else if (r < 0.9) st = {0.5}; }
    else if (kind == "chords") { if (b % 4 == 0 || b % 4 == 2 || U(0, 1) < 0.3) st = {0}; else if (U(0, 1) < 0.3) st = {0.5}; }
    for (double s : st) pos.push_back(b + s);
  }
  Played ph;
  if (pos.size() < 2) return ph;
  const double L = pos.back() + 1;
  for (double p : pos) { ph.pos.push_back(p); ph.t.push_back(3.7 + p * beat * (1 + drift * p / L / 2) + bell(offSec)); }
  for (size_t i = 1; i < ph.t.size(); ++i) if (ph.t[i] < ph.t[i - 1]) ph.t[i] = ph.t[i - 1] + 0.001;
  return ph;
}

static const char* kindOf(double found, double real) {
  const struct { double m; const char* n; } M[] = {{1, "ok"}, {2, "oct"}, {0.5, "oct"}, {1.5, "x1.5"}, {2 / 3., "x.67"}, {4 / 3., "x1.33"}, {0.75, "x.75"}};
  for (auto& m : M) if (std::fabs(found / (real * m.m) - 1) < 0.025) return m.n;
  return "other";
}

int main(int argc, char** argv) {
  const double maxDrift = argc > 1 ? atof(argv[1]) : 0.04;
  const int N = argc > 2 ? atoi(argv[2]) : 150;
  const char* kinds[] = {"quarters", "eighths", "16ths", "mixed", "syncopated", "triplets", "halves", "tune", "chords"};
  const int barsOf[] = {2, 4, 8, 16};
  double ms = 0;
  int calls = 0;
  for (int mode = 0; mode < 2; ++mode) {
    std::map<std::string, int> tot;
    int n = 0, placed = 0, placedOk = 0;
    for (const char* kind : kinds) {
      std::map<std::string, int> c;
      for (int i = 0; i < N; ++i) {
        const double bpm = U(70, 170), pick = U(0, 1), offSec = U(0.006, 0.022), drift = U(-maxDrift, maxDrift);
        const int bars = barsOf[pick < 0.3 ? 0 : pick < 0.6 ? 1 : pick < 0.9 ? 2 : 3];
        const Played ph = phrase(bpm, kind, bars, offSec, drift);
        if (ph.t.size() < 6) continue;
        PulseRange r;
        if (mode == 1) { const double song = bpm * U(0.93, 1.08); r = {song * 0.87, song * 1.15, song, 0.3}; }
        const auto t0 = std::chrono::steady_clock::now();
        const Pulse p = findPulse(ph.t, r);
        ms += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        ++calls;
        ++n;
        const double real = bpm / (1 + drift / 2 * (ph.pos.back() / (ph.pos.back() + 1)));  // on average, with the drift
        const std::string k = p.found ? kindOf(p.bpm, real) : "none";
        c[k]++;
        tot[k]++;
        if (p.found && (k == "ok" || k == "oct")) {
          const double f = p.bpm / bpm > 1.5 ? 2 : p.bpm / bpm < 0.75 ? 0.5 : 1;
          for (size_t j = 0; j < ph.t.size(); ++j) {  // every note against its true place, counted from the first
            const double want = (ph.pos[j] - ph.pos[0]) * f, got = p.at[j] - p.at[0];
            ++placed;
            if (std::fabs(want - got) < 0.125 * f) ++placedOk;
          }
        }
      }
      if (argc > 3) { printf("%s %-10s", mode ? "song " : "empty", kind); for (auto& x : c) printf(" %s:%d", x.first.c_str(), x.second); printf("\n"); }
    }
    printf("%s n=%d", mode ? "song " : "empty", n);
    for (auto& x : tot) printf(" %s:%d", x.first.c_str(), x.second);
    printf("  right or half/double %.3f  notes within an eighth of a beat %.3f\n", (tot["ok"] + tot["oct"]) / (double)n, placedOk / (double)std::max(1, placed));
  }
  int taken = 0;  // playing without a beat: notes at any moment
  for (int i = 0; i < 300; ++i) {
    const int n = (int)U(6, 30);
    const double len = U(4, 16);
    std::vector<double> t;
    for (int j = 0; j < n; ++j) t.push_back(U(0, len));
    std::sort(t.begin(), t.end());
    taken += findPulse(t).found;
  }
  printf("playing without a beat taken for one: %d of 300\n%.2f ms a phrase\n", taken, ms / std::max(1, calls));
  return 0;
}
