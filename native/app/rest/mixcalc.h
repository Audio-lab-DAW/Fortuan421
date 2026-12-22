// Fortuan Native (task W1-E): the sums behind the mix windows (mixwin.cpp), as the old app did them: gain staging, mono loss,
// tracks that cancel each other, low ends nobody needs, the kick's pitch curve, what makes a peak. Pure: measurements and
// numbers in, numbers out.
#pragma once
#include <string>
#include <vector>

#include "rest/mixfind.h"

namespace fn::rest {

double hzOf(double midi);
double midiOf(double hz);
std::string noteText(double midi);             // "F#1 +12 c" (C4 = 60)
std::string hzText(double hz);                 // "80 Hz", "1.2 kHz"

// ---- the steps of a track's path
struct Step {
  enum Kind { Source, Device, Off, Fader, Dest } kind = Source;
  std::string id, name;                        // the device's
  double rms = -140, peak = -140, delta = 0;   // dB; delta = against the step before
  bool rise = false, drop = false;             // the biggest one (3 dB at least)
};
struct SlotInfo { std::string id, name; bool on = true; };
std::vector<Step> journey(const al::mm::Track& t, const std::string& source, const std::vector<SlotInfo>& devices, const std::string& into);

struct GainNote { enum Kind { Master, Hot, Quiet, Low } kind = Hot; std::string text, tip; double peak = 0; };
std::vector<GainNote> gainNotes(const std::string& track, const std::vector<Step>& steps);

// ---- mono
struct MonoRow {
  float loss[al::mm::kBandsN] = {}, weight[al::mm::kBandsN] = {};  // dB lost in mono; 0..1 how much the band matters
  double total = 0, worst = 0, lo = 0, hi = 0; // dB; the worst stretch and its edges in Hz (worst 0 = none)
};
MonoRow monoRow(const al::mm::Track& t);
struct Cancel { int a = 0, b = 0; double lo = 0, hi = 0, mono = 0, stereo = 0; };  // indices into `tracks`; dB together against apart
std::vector<Cancel> cancels(const al::mm::Result& r, const std::vector<int>& tracks);  // the 8 loudest, pair by pair

double shareBelow(const al::mm::Track& t, double hz);  // 0..1: how much of its power lies under hz

// ---- the kick
struct KickPt { double ms, hz, amp; };
struct KickCurve {
  bool ok = false, exact = false;
  std::string label;                           // where it was read from
  std::vector<KickPt> curve;
  double endHz = 0, lo = 0, hi = 0, lifeMs = 0;
  std::vector<double> hits;                    // seconds into the pass (measured kicks)
};
KickCurve kickFromKnobs(double tune, double start, double sweep, double bend, double len, double tail, const std::string& label);
KickCurve kickFromSound(const al::mm::Track& t);
struct Pair { enum State { Tuned, Clash, Apart } state = Apart; double off = 0, beatHz = 0; };
Pair kickAgainst(double kickHz, double bassHz);

// ---- one peak of the mix
struct PeakPart { int track = 0; double share = 0, peakDb = -140; };
struct PeakWhy { bool ok = false; double sec = 0, peak = 0, peakDb = -140, truePeakDb = -140, rest = 0; std::vector<PeakPart> parts; };
PeakWhy whyPeak(const al::mm::Result& r, const std::vector<int>& tracks);  // needs the wave (a pass of up to 3 s)

}  // namespace fn::rest
