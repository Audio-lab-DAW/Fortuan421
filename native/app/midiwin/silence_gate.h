// Fortuan Native (task NGP, worker caphold; Ilja's task CPH, 21 Dec 2026): the Capture window's sound buffer stops writing
// after 1.5 s of silence, so its lane holds still until sound comes back (the web's al-retro worklet gate). Positions are
// counted in written samples, not in time. Pure: put it in front of any ring with push(l, r, frames), such as the engine's
// al::np::Retro (native/engine/mix/np_retro.h), on the device's thread: gatedPush(ring, gate, l, r, frames).
#pragma once
#include <cmath>
#include <cstdint>

namespace fn::midiwin {

struct SilenceGate {
  double rate = 48000;
  float floorAmp = 2e-4f;  // -74 dBFS
  double holdSec = 1.5;
  uint64_t silent = 0;    // frames below the floor in a row
  uint64_t written = 0;   // frames let through so far: the lane's position counter

  uint64_t hold() const { return (uint64_t)std::llround(holdSec * rate); }
  // true = write this block (counts it); false = the buffer holds still
  bool pass(const float* l, const float* r, int frames) {
    if (frames <= 0) return false;
    float q = 0;
    for (int k = 0; k < frames; ++k) {
      float x = std::fabs(l[k]), y = std::fabs(r ? r[k] : l[k]);
      if (x > q) q = x;
      if (y > q) q = y;
    }
    if (q < floorAmp) {
      silent += (uint64_t)frames;
      if (silent > hold()) return false;
    } else {
      silent = 0;
    }
    written += (uint64_t)frames;
    return true;
  }
  bool active() const { return silent <= hold(); }  // the lane is moving
  void reset() { silent = 0; written = 0; }
};

template <class Ring>
inline bool gatedPush(Ring& ring, SilenceGate& g, const float* l, const float* r, int frames) {
  if (!g.pass(l, r, frames)) return false;
  ring.push(l, r ? r : l, frames);
  return true;
}

}  // namespace fn::midiwin
