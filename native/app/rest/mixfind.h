// Fortuan Native (task W1-E): what the Mix check finds. Pure: the measurements of one pass (dsp/al_mixmeasure.h) and a few
// facts about the tracks in, one sorted list out. Every finding names a place in the song (Show me) and, where a change is
// safe to make, that change (Fix). No drawing, no song edits here (mixcheck.cpp does them).
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "../dsp/al_mixmeasure.h"
#include "song/tempo.h"

namespace fn::rest {

constexpr int kLowBands = 18;                  // the measurement's bands up to about 500 Hz: where clashes are looked for

struct TrackInfo {                             // what the findings need to know about a track of the song
  std::string id, name;
  bool bus = false;                            // a group or a return: its sound is already counted in its members
  double vol = 1, trim = 0, width = 100;       // fader (linear), Gain in dB, width in %
  bool volLane = false;                        // its fader is automated
  std::vector<std::pair<std::string, std::string>> devices;  // id, shown name
};

struct MixSnap {                               // one pass, with what every view needs worked out once (off the UI thread)
  al::mm::Result r;
  double from = 0, to = 0, bpm = 120;          // beats
  std::string what;                            // "the loop" | "the whole song"
  double tookSec = 0;
  struct Per {
    bool silent = true;                        // nothing reaches the mix
    double peakDb = -140, outPeakDb = -140;    // before / after the fader
    double lufs = -120, outLufs = -120;        // loudness of the track alone, before / after the fader
    double monoLossDb = 0, lowHz = 0;          // what the sum to mono takes away; where its low end begins
    std::vector<float> env;                    // the low wave's level per 25 ms (linear)
    float envMax = 0;
    std::vector<float> low;                    // per spectrum x kLowBands: power in the mix
  };
  std::vector<Per> per;                        // as r.tracks
  // the frequency map: mapNt columns x the measurement's bands; which track is loudest there (-1 none) and how loud all are
  int mapNt = 0;
  double mapSec = 0;                           // seconds per column
  std::vector<int16_t> mapOwn;                 // an index into r.tracks
  std::vector<float> mapDb;
  std::vector<int> mapOf;                      // the tracks in the map
  float mapLevel(int track, int col, int band) const;                  // one of them there, in the mix, dB
  std::vector<float> mapLevels(const std::vector<int>& tracks) const;  // some of them added up, every cell
  song::SigMap sigs;                           // and its bars
  song::TempoMap tempo;                        // the song's tempo changes then
  double beatAt(double sec) const { return tempo.on() ? tempo.beatOf(tempo.secOf(from) + sec) : from + sec * bpm / 60; }
  double secAt(double beat) const { return tempo.on() ? tempo.span(from, beat) : (beat - from) * 60 / bpm; }
  int find(const std::string& id) const { for (size_t i = 0; i < r.tracks.size(); ++i) if (r.tracks[i].id == id) return (int)i; return -1; }
};
// fills `per` from `r`, and the map over the tracks in `mapOf` (ids: the tracks that make sound themselves, not the groups)
void prepare(MixSnap& m, const std::vector<std::string>& mapOf = {});

struct Finding {
  enum Fix { None, TrimDown, Fit, Width, LowCut, Dip };
  std::string kind;                            // headroom clipped hot clash mono highpass tune balance quiet
  std::string title, detail;
  std::vector<std::string> tracks;             // the first one is selected by Show me ("" = the master)
  double weight = 0;                           // the list's order: higher first
  double beat = -1;                            // where to hear it (-1 = everywhere)
  Fix fix = None;
  std::string fixText;                         // what Fix does
  double amount = 0, hz = 0;                   // dB, % or Hz as `fix` needs them
};
const char* kindName(const std::string& kind); // the filter chips' names

struct Clip0 { std::string track; int hits = 0; double beat = 0; float peak = 0; };  // the clip log, per track
std::vector<Finding> findAll(const MixSnap& m, const std::vector<TrackInfo>& tracks, const std::vector<Clip0>& clipped);

// kick and bass: the strongest low pitch of a track in its loudest 0.4 s, and how much two low ends sound together (0..1)
double lowPitch(const al::mm::Track& t, double lo, double hi);
double together(const MixSnap::Per& a, const MixSnap::Per& b, double* worstSec = nullptr);
// "Kick" and "Bass" by the tracks' names (-1 = none); an index into `tracks`
int kickOf(const std::vector<TrackInfo>& tracks);
int bassOf(const std::vector<TrackInfo>& tracks);
std::string mixReport(const MixSnap& m, const std::vector<TrackInfo>& tracks);  // a short table as text (the assistant)

}  // namespace fn::rest
