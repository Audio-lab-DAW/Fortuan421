// Fortuan Native: the one quantize edit behind the note editor's quantize controls (always there, in its second row of
// tools) and the Quantize panel (quantize_window.cpp). Both change the same settings (PianoRoll::q) and work on the same
// notes, so what one does the other shows and goes on with.
// The result is always worked out again from the notes as they were when a control first touched them (`base`), so moving a
// control back undoes it. New notes or another selection: it starts again from those, and nothing changes until a control
// is used. Every change is heard at once, and one move of a control is one undo step (PianoRoll::commitQuant).
#pragma once
#include <string>
#include <vector>

#include "pianoroll/note_ops.h"

namespace fn::ui {

class PianoRoll;

class QuantEdit {
 public:
  explicit QuantEdit(PianoRoll* r) : fR(r) {}
  enum Found { Same, Notes, Clip };
  Found rebase();          // the notes, the selection or the clip may have changed elsewhere: start again from what is there now
  void stale() { fStale = true; }  // the notes were edited by something else
  bool busy() const { return fMine; }

  void moved(bool done = true);  // a control that says where notes go: with the strength at 0 it would do nothing, so it goes to the last one used
  void edit(bool done);          // works the notes out again and writes them; done = the control was let go
  void setStrength(int percent, bool done);
  void all();                    // the Quantize button of the panel: 100 %, from 0 the strength used last
  void take(const pr::QOpts& o, const pr::QLen& l);  // ready-made or kept settings
  void mark();                   // Revert goes back to the notes of now
  void revert();
  bool reverts() const;
  std::vector<pr::Note> result(int strength, std::vector<char>& sel, bool timing) const;
  static std::vector<char> mask(std::vector<char> sel, size_t n);  // which of n notes it works on: the selected ones, all when none is

  std::vector<pr::Note> base;
  std::vector<char> baseSel, chosen;
  pr::QLen len;        // lengths and loudness start neutral for every new selection
  int str = 0;         // the strength these notes have now
  bool timed = false;  // a control for the timing was used on them

 private:
  PianoRoll* fR;
  std::vector<pr::Note> fLast, fOpen;
  std::vector<char> fLastSel;
  std::string fClip;
  int fOpenAmount = 0;
  bool fMine = false, fDirty = false, fStale = true;
};

}  // namespace fn::ui
