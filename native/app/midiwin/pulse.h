// Fortuan Native (task CPT, Ilja 24 Dec 2026: "improve Capture as much as possible"): the beat in free playing. When the
// song stands, the notes of a phrase only have seconds. findPulse looks for the steady beat the player kept, so the phrase
// can land on the bars (and an empty song can take the tempo that was played), as Ableton's Capture does in an empty set.
// Pure logic: no window, no song, no clock. docs/native-ui/capture-chordmatch.md, "The tempo of free playing".
//
// How: every tempo in the range is tried as a grid of four steps a beat (straight) and of three (triplets). A grid is
// scored by how likely the playing is on it: a note on the beat is cheap, one between the beats costs more, an empty beat
// costs a little, a note that fits no step costs a lot. The best grid then follows the playing note by note, so a player
// who speeds up or slows down stays on it.
#pragma once
#include <vector>

namespace fn::midiwin {

struct Pulse {
  bool found = false;
  double bpm = 0;          // the tempo that was played, on average
  int per = 4;             // steps of the grid in one beat: 4 = straight, 3 = triplets
  double sure = 0;         // 0..1: how well the playing fits a steady beat
  double score = 0;        // the same, raw: how much better the beat explains an event than no beat does
  double onBeat = 0;       // the share of its notes on a beat or a half beat
  double cover = 0;        // the share of its beats that have a note
  std::vector<double> at;  // for every press handed in: its place in beats, counted from the beat at or before the first
  // the same playing counted at another level: 2 = twice the tempo, 0.5 = half
  Pulse scaled(double f) const {
    Pulse p = *this;
    p.bpm *= f;
    for (double& b : p.at) b *= f;
    return p;
  }
};

struct PulseRange {
  double lo = 60, hi = 200;  // bpm
  double centre = 110;       // the tempo a tie goes to
  double width = 0.5;        // how fast the pull to the centre fades, in octaves
};

// presses: the seconds of every note press, oldest first
Pulse findPulse(const std::vector<double>& presses, const PulseRange& r = {});

}  // namespace fn::midiwin
