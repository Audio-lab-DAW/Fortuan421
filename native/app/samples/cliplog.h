// Fortuan Native (task NGP samples): the clip log behind the Where it clipped window (the page's CLG, #clgPop).
// Every meter period in which a track (or the master) went over 0 dBFS is one hit; hits are grouped per track and bar
// (at most 200 places, the oldest go first). The master's level is kept as one byte per quarter-note beat for the
// window's waveform. The log is fed from the engine's meter lines (ArrangeScreen::onMeters: track ids, and "@master"
// once the engine reports the master, as stage 8's meters do); nothing here reads audio or owns a timer.
#pragma once
#include "song/tempo.h"
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace fn::smp {

struct ClipPlace {
  std::string track;     // track id, or "@master"
  int bar = 1;           // 1-based
  int hits = 0;
  float peak = 0;        // loudest linear peak seen there
  double firstBeat = 0;  // where it first clipped (beats)
  uint64_t seq = 0;      // last hit order (newest = highest)
};

class ClipLog {
 public:
  static constexpr size_t kMax = 200;
  static constexpr float kOver = 1.0f;   // linear: 0 dBFS
  song::SigMap bars;                     // the song's bars (4/4 until someone sets them)

  // one meter reading at `beat`: peak = max(L, R)
  void feed(const std::string& track, float peak, double beat);
  void feedMaster(float peak, double beat) { feed("@master", peak, beat); }

  const std::vector<ClipPlace>& places() const { return fP; }   // in the order first seen
  std::vector<ClipPlace> newestFirst() const;
  int hits(const std::string& track) const;                       // all hits of one track
  int total() const;
  // the master's waveform: one byte per beat, 0..255 = 0..1.275 linear (255 = over), size = beats seen so far
  const std::vector<uint8_t>& masterWave() const { return fWave; }
  void clear();
  std::function<void()> onClear;
  uint64_t version() const { return fVer; }

 private:
  std::vector<ClipPlace> fP;
  std::vector<uint8_t> fWave;
  uint64_t fSeq = 0, fVer = 1;
};

}  // namespace fn::smp
