// Fortuan Native: the measurements behind the assistant's measured skills (skills_listen*.cpp): one track or the whole mix as
// it is heard, which sounds hide each other, how kick and bass add up, what a voice needs, where a part should ride, and the
// tone of a mix against a reference. Pure functions over audio; they run on a job thread.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ai/audio.h"

namespace fn::ai {

constexpr int kZones = 9;
struct Zone { const char* name; double lo, hi; };
extern const Zone kZone[kZones];  // sub, bass, low-mid, mud, boxy, presence, edge, brilliance, air

struct Heard {
  std::string id, name, role;
  double peak = -120, rms = -120, crest = 0;   // dBFS, dB
  double lufs = -70, mom = -70;                // integrated; the loudest moments (400 ms, 95th percentile)
  double loud = -120;                          // the loud parts' RMS (400 ms, 90th percentile)
  double band[kZones], den[kZones];            // dB per zone while it sounds: summed, and per spectrum line
  int top[kZones];                             // the strongest frequency in each zone
  double low = 0, cent = 0;                    // strongest frequency 30 to 250 Hz; the middle of the spectrum
  double lowShare = 0;                         // share of the energy under 60 Hz
  double frac = 0;                             // how much of the time it sounds
  std::vector<uint8_t> act;                    // per 4096 samples: does it sound?
  // stereo
  double corr = 1, drop = 0;                   // correlation; dB lost when folded to mono (negative)
  double side = -120, sideLow = -120;          // side against mid, all and under 150 Hz
  double lowPow = 0, highPow = 0;              // power of the middle under and over 150 Hz
  double phone = 0;                            // dB left on a speaker with nothing under 150 Hz
  bool silent() const { return lufs < -60; }
  Heard();
};
Heard hear(const Audio& a);
// louder or quieter by d dB, without listening again
void shift(Heard& h, double d);

struct Clash { int a = 0, b = 0, zone = 0; double gap = 0, score = 0; };
std::vector<Clash> clashes(const std::vector<Heard>& t);  // the strongest first, one per pair, eight at most

// 24 dB per octave
std::vector<float> lowpass(const std::vector<float>& x, double sr, double hz);
std::vector<float> highpass(const std::vector<float>& x, double sr, double hz);
double dbPow(double p);                                   // 10 log10, -120 for nothing
double percentile(std::vector<double> v, double p);
Audio monoOf(const Audio& a);                             // both channels the middle

// kick against bass under 150 Hz, where the kick hits: the level of the sum against the two powers side by side (dB)
struct PhaseWay { bool flip = false; double ms = 0, db = 0; };
struct Phase { bool ok = false; double corr = 0; PhaseWay asIs, flip, nudge, both, best; };  // nudge: the bass later by ms
Phase kickBass(const Audio& kick, const Audio& bass, double maxMs);

// what a recorded voice needs
struct VoiceTake {
  double f0 = 150, hp = 100, mud = 0, mid = 0, presence = 0, air = 0, sibHz = 6500, sibDb = 0, sibThr = -30, peak = -10, med = -20, lufs = -70;
  bool lower = true;
  std::vector<std::pair<double, double>> rings;           // resonances: Hz, dB over their surroundings
};
VoiceTake voiceOf(const Audio& a);
double phraseLevel(const Audio& a);                       // the median 300 ms level (dB)

// moving a part's level towards its median loudness
struct Ride { std::vector<std::pair<double, double>> pts; double target = -70, spread = 0; bool ok = false; };  // seconds, dB
Ride rideOf(const Audio& a, double amount, double range);
double spreadOf(const Audio& a);                          // quiet to loud phrases (10th to 90th percentile), LU

// tone in third octaves, 31 Hz to 16 kHz, middle and side
constexpr int kThirds = 28;
struct Tone { double lufs = -70, peak = -120; double mid[kThirds] = {}, side[kThirds] = {}; bool mono = false, ok = false; double plr() const { return peak - lufs; } };
Tone toneOf(const Audio& a);

}  // namespace fn::ai
