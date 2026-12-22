// Fortuan Native (task NUI stage 15): the mix analyser behind the assistant's measured checks and the analysis commands
// (the page's AMX, NI views: gain staging, clashes, mono loss, high-pass hints, energy): per track peak, loudness
// (BS.1770 K-weighting, 400 ms blocks, gated), crest, nine bands, lowest busy frequency, centroid, width and mono loss.
// Only runs when asked (Ilja: mix analysis never by itself).
#pragma once
#include <string>
#include <vector>

#include "ai/audio.h"

namespace fn::ai {

constexpr int kBands = 9;
extern const double kBandEdges[kBands + 1];  // Hz: 20 60 120 250 500 1k 2k 4k 8k 20k
extern const char* kBandNames[kBands];       // sub, bass, low-mid, ...

struct TrackStats {
  std::string id, name;
  bool silent = true;
  double peakDb = -120, lufs = -120, crest = 0, lowHz = 0, centroid = 0, width = 0, monoLossDb = 0;
  double bands[kBands] = {};  // dB, energy share of the track per band (relative to its loudest band = 0)
  double bandAbs[kBands] = {};  // dB absolute (for clashes)
};

struct Finding {
  std::string kind;   // "hot", "quiet", "clash", "mono", "highpass", "headroom", "balance"
  std::string text;   // plain words with numbers (Ilja: technical language with numbers)
  std::vector<std::string> tracks;
  double amount = 0;
};

TrackStats measure(const Audio& a, const std::string& id = "", const std::string& name = "");
double integratedLufs(const Audio& a);
std::vector<std::vector<float>> kWeighted(const Audio& a);  // the channels through the BS.1770 K-weighting
// All findings over the tracks and the mix (master may be empty).
std::vector<Finding> findings(const std::vector<TrackStats>& tracks, const TrackStats* master);
std::string report(const std::vector<TrackStats>& tracks, const TrackStats* master);  // a short table as text

}  // namespace fn::ai
