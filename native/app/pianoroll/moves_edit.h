// Fortuan Native: the one edit behind the small windows Arpeggiate, Shuffle, Speed up / slow down and Flam (moves_window.cpp)
// and the curve that lies over the notes while the speed window is open (moves_canvas.cpp). The result is always worked out
// again from the notes as they were when a control first touched them (`base`), as the Quantize panel does it (quant_edit.h).
// Other notes or another selection: it starts again from those, and nothing changes until a control is used. Undo and redo
// go through its own steps without losing the base. One move of a control is one undo step.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "pianoroll/note_moves.h"

namespace fn::ui {

class PianoRoll;

class MoveEdit {
 public:
  enum Kind { None, Arpeggio, Shuffle, Speed, Flam };
  enum What { Pitches, Loudness, Lengths };
  explicit MoveEdit(PianoRoll* r) : fR(r) {}

  Kind kind = None;       // whose window is open
  pr::Arp arp;            // kept while the app runs; the curve and the orders belong to the notes in hand
  pr::Flam flam;
  pr::Warp curve;
  pr::Shuffle order;

  void start(Kind k);     // its window opens; None = it closed
  void apply(bool done);  // works the notes out again and writes them; done = the control was let go
  void again(What w);     // Shuffle: another order
  void straight();        // Speed: as they were
  void putBack();
  bool changed();         // the notes or the selection may be others now; true = it started again
  bool made() const { return !fSteps.empty(); }  // it did something to these notes
  int chords() const { return fChords; }
  int noRoom() const { return fNoRoom; }
  std::pair<double, double> span() const;        // of the notes in hand as they were, clip beats; empty = none

 private:
  struct Step { std::vector<pr::Note> notes; std::vector<char> sel; pr::Arp arp; pr::Flam flam; pr::Warp curve; pr::Shuffle order; };
  void drop();
  void take();
  const char* label() const;
  PianoRoll* fR;
  std::string fClips;
  std::vector<pr::Note> fBase;
  std::vector<char> fBaseSel;
  Step fNow;                 // what it made last, also while a control still moves
  std::vector<Step> fSteps;  // what it made of the base, for undo and redo
  int fChords = 0, fNoRoom = 0, fLoads = 0;
  unsigned fSeed = 0;
  bool fMine = false, fLive = false;
};

}  // namespace fn::ui
