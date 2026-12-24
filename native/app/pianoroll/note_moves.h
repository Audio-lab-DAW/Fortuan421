// Fortuan Native: moves that rewrite the selected notes (Ilja's picks of 24 Dec 2026, numbers 20, 21, 22 and 27): a chord
// becomes an arpeggio, pitches (loudness, lengths) change places, the notes get faster or slower towards the end, small
// notes come before the hits. Pure functions over one clip's notes; `sel` is parallel to `ns`, none selected = every note.
// They always start from the notes as they were before the move, so its controls can be changed as often as you like.
// The panel, the undo steps and the curve on the notes: moves_edit.h.
#pragma once
#include <vector>

#include "pianoroll/note_ops.h"

namespace fn::pr {

struct Arp {
  enum Order { Up, Down, UpDown, Played };
  int order = Up;
  double step = 0.25;  // beats from one note to the next
  int gate = 100;      // how much of a step a note lasts, percent
};
// notes that start together (or strummed) and sound together are a chord; it is played note by note for as long as it lasts,
// at most until the next chord. Single notes stay. Returns how many chords it found.
int arpeggiate(std::vector<Note>& ns, std::vector<char>& sel, const Arp& a);

// Which note gets which pitch, velocity or length; the starts stay. 0 = leave that one as it is, any other number = another
// order. Two notes that start together never get the same pitch while there is an order without that.
struct Shuffle { unsigned pitch = 0, vel = 0, len = 0; };
void shuffle(std::vector<Note>& ns, const std::vector<char>& sel, const Shuffle& s);

// The curve over the notes: across = where they go, up = where they were. (x, y) is the handle of the curve between the two
// corners, 0..1; the middle of the curve is halfway between the handle and the diagonal. Below the diagonal = faster to the end.
struct Warp {
  double x = 0.5, y = 0.5;
  static constexpr double kLeast = 0.08;     // the handle keeps this far from the sides: no place where time stands still
  bool lengths = true;                       // the lengths follow too
  bool straight() const { return x == y; }
  double at(double was) const;               // 0..1 in, 0..1 out; the ends stay
  void amount(double a);                     // -1 slower .. 1 faster towards the end
  double amount() const;
};
void warp(std::vector<Note>& ns, const std::vector<char>& sel, const Warp& w);

struct Flam {
  int count = 1;        // small notes before each note
  double early = 25;    // ms from one to the next
  int soft = 50;        // their velocity, percent of the note's
  int semis = 0;        // their pitch from the note's
};
// first = the first beat that is heard: what has no room behind it is left out. An earlier note of the same pitch that still
// sounds ends where the small notes begin. Returns how many notes got none.
int flam(std::vector<Note>& ns, std::vector<char>& sel, const Flam& f, double bpm, double first);

}  // namespace fn::pr
