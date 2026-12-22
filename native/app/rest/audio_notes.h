// Fortuan Native: notes and chords out of a clip's audio, the web app's Convert to MIDI (a2mNotes) and "Chords from this
// clip" (gnmAnalyse / gnmResult). Pure functions over 421Thalamus's a2m analysis; the windows are in clip_windows.cpp.
#pragma once
#include <string>
#include <vector>

#include "../../engine/jobs/aj_pitch.h"

namespace fn::rest {

struct A2mSettings {
  std::string mode = "melody";  // melody | chords | drums
  double thr = -42, conf = 35, minL = 70, merge = 40, smooth = 3, lo = 36, hi = 96, poly = 4, peak = 30, harm = 60, onset = 35;
  bool oct = true, qe = true, dyn = true, legato = false, keySnap = false;
  std::string q = "1/16", scale = "minor", inst = "pluck";
  double qs = 100, velf = 90, tr = 0;
  int key = 0;
};
struct HeardNote { double s = 0, l = 0.25, v = 0.8; int p = 60; };  // beats from the clip's start

struct Heard {  // the analysis of one clip's used audio
  al::aj::A2m a;
  double sr = 22050, spb = 0.5, len = 4;  // the analysed rate; seconds per beat; the clip's length in beats
  std::vector<float> x;                   // the mono sound that was analysed
};
Heard hear(const std::vector<std::vector<float>>& ch, double sr, double spb, double lenBeats);
std::vector<HeardNote> audioNotes(const Heard& h, const A2mSettings& p, std::vector<float>* curve = nullptr);
double gridBeats(const std::string& q);  // "1/16" -> 0.25, "off" -> 0

struct HeardChord { double b = 0, l = 4; int r = 0; std::string q = "maj"; };  // song beats
std::vector<HeardChord> audioChords(const Heard& h, double start);

// the tempo of a recording that has a beat (guessBpm), 0 = none; the time of the first beat (warpBeats)
double guessBpm(const std::vector<float>& x, double sr);
double beatPhase(const std::vector<float>& x, double sr, double bpm);

}  // namespace fn::rest
