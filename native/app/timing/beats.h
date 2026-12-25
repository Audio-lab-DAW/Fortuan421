// Fortuan Native: the beats in a recording that was played freely, for "Make the tempo follow this clip" (timing/follow_window.cpp,
// song/tempo_follow.cpp). Capture's findPulse (midiwin/pulse.h) says which tempo a player kept at the start; here the beat is
// then followed through the whole recording, however far the player speeds up or slows down. Pure logic: no window, no song.
//
// How: every press (a note, or a hit heard in the sound) is a small hill on a time line. The path of beats that crosses the
// highest hills with the smoothest tempo is found for the whole recording at once, so a rest or a wrong note bends nothing.
#pragma once
#include <cstddef>
#include <vector>

namespace fn::timing {

struct Press {
  double t = 0;    // seconds
  double w = 1;    // how strong
  double low = 0;  // how much of it is bass (a bar mostly starts with bass)
};

struct BeatAsk {
  double bpm = 0;            // the tempo looked for (0 = found in the playing)
  int bar = 4;               // beats in a bar, for the guess where beat 1 is
  std::vector<double> pins;  // beats set by hand, in seconds: the path goes through them
};

struct Beats {
  bool found = false;
  double bpm = 0;          // on average
  std::vector<double> at;  // seconds of every beat, rising
  int one = 0;             // a beat that is probably beat 1 of a bar
};

std::vector<Press> pressesIn(const float* L, const float* R, size_t n, double sr);  // the hits in a sound
Beats findBeats(const std::vector<Press>& presses, const BeatAsk& ask = {});        // presses in time order

}  // namespace fn::timing
