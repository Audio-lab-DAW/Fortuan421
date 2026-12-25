// Fortuan Native: the note editor's controls (Ilja's picks of 23 Dec 2026: islands on top, boxes at the right, one bar at
// the clip's foot with the boxes inside its track). One set of controls, two places for each:
//   NoteBar    the keys. In the window: named groups Tools, Grid, Key, Timing and Show along its top, beside the pill. In
//              the clip: one bar that is the clip's own foot; what it has no room for goes into More.
//   NoteBoxes  Clip, Key, Selected (typed numbers) and Note tools. In the window: the column at the right. In the clip:
//              inside the open track's own header; what does not fit goes into the bar's More, from the bottom up.
// Laid out by hand from the host (window_host.cpp, place()); painted on changes only (docs/perf/cpu-rules.md).
#pragma once
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "pianoroll/piano_roll.h"
#include "pianoroll/pic_look.h"
#include "song/tempo.h"

namespace fn::ui {

// a key: a flat button, in the accent colour while on. Its name is always there (tests, screen readers); `bare` shows
// the icon only.
class NoteKey : public PicPill {
 public:
  enum Join { Alone, Left, Right };  // two keys that belong together share an edge
  NoteKey(Ic ic, std::string name, bool drop, std::function<void()> click);
  NoteKey* bare(bool on = true);
  float keyW() const;
  void laidOut() override;  // as its text needs, also before the first layout
  Join join = Alone;
  void paint(SkCanvas* c, const Ctx& x) override;

 private:
  bool fBare = false;
};

class NoteBar : public View {
 public:
  explicit NoteBar(PianoRoll* r);
  static constexpr float kFootCorner = 5;  // in the clip: the clip's corners
  static constexpr float kIsleH = 42, kGap = 17;  // a group's height, and what is between two
  static constexpr float kKeyH = 22, kPadX = 10, kTitleH = 16, kTop = 3;  // a key's height, the bar's sides, a group's name over its keys, above all
  // the window's groups in `w` points; the gear and the X take `winW` at the right end of the first row; returns their height
  float layWindow(float w, float winW, float lead);  // lead: the room of the window's name, before the first group
  // the clip's bar: as wide as the clip, or as it needs when `room` allows that; returns its width
  float layClip(float clipW, float room);
  int fold() const { return fFold; }
  void refresh();
  NoteKey* keyNamed(const std::string& name) const;  // tests
  bool hitSelf(SkPoint) const override { return fClip; }  // between the keys: the window, which moves
  void covers(std::vector<SkRRect>& out) const override;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint) override { return e.kind == PointerEvent::Down; }
  const std::vector<SkRect>& isles() const { return fIsles; }

  NoteKey *tool[PianoRoll::kTools] = {}, *capture, *step, *snap, *triplet, *key, *lock, *chord, *foldKey, *quant, *adv, *ghost, *link, *sound,
      *more, *window_, *shut;
  Slider *strength, *swing;

 private:
  enum Group { Tools, Grid, Key, Timing, Show, Win, kGroups };
  struct Item { View* v; int group; float w; };  // w = 0: as wide as its text
  float widthOf(const Item& i) const;
  float clipNeed(int fold);
  void clipFold(int fold);
  std::vector<View*> clipRow() const;
  NoteKey* make(int group, Ic ic, const char* name, bool drop, bool bare, std::function<void()> f, const std::string& tip);
  PianoRoll* fR;
  std::vector<Item> fItems;
  std::vector<SkRect> fIsles;    // the window: where each group stands
  std::vector<const char*> fNames;
  std::pair<float, float> fFree{0, 0};  // the room between the tools and Window
  std::vector<float> fLines;     // hairlines between groups (x), in the clip and inside an island
  bool fClip = true;
  int fFold = 0;
};

class NoteBoxes;

// a number of the selected notes: typed, stepped with the arrows; Tab goes on to the next, Enter back to the notes
class NoteField : public TextField {
 public:
  enum What { Pitch, Start, Length, Velocity, Name };
  NoteField(NoteBoxes* b, What w);
  const What what;
  void show(const std::string& text, bool on, float fill = -1);  // what the notes have now; fill 0..1 = a level behind it
  bool key(const KeyEvent& e) override;
  void focusChanged() override;
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string hintAt(SkPoint) const override;
  void done();  // takes what was typed

 private:
  NoteBoxes* fB;
  std::string fShown;
  float fFill = -1;
};

class NoteBoxes : public View {
 public:
  enum Host { Window, Track, Pop };
  NoteBoxes(PianoRoll* r, Host h);
  // places the boxes in `w` points and leaves out from the bottom what `room` has no place for; returns the height
  float lay(float w, float room);
  bool has(int box) const { return fOn[box]; }
  enum Which { Clip, Keys, Selected, NoteTools, kBoxes };
  void refresh();       // the keys, the clip
  void refreshNotes();  // the selection
  void step(NoteField* f, int dir, bool big);
  void take(NoteField* f, const std::string& text);
  void next(NoteField* f, int dir);
  void bring(View* v);  // scrolls the column until all of v is in sight
  PianoRoll* roll() const { return fR; }
  NoteField* field(NoteField::What w) const { return fField[w]; }
  NoteKey* note(int win) const;  // a key of Note tools, -1 = Generate, -2 = Shape
  NoteKey *key = nullptr, *lock = nullptr, *chord = nullptr, *foldKey = nullptr, *loop = nullptr, *bars = nullptr, *version = nullptr;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint) override { return fHost != Pop && e.kind == PointerEvent::Down; }
  std::string describe() const override { return "Selected notes"; }

 private:
  NoteKey* make(Ic ic, const char* name, bool drop, bool bare, std::function<void()> f, const std::string& tip);
  PianoRoll* fR;
  Host fHost;
  bool fOn[kBoxes] = {};
  SkRect fBox[kBoxes];
  NoteField* fField[5] = {};
  Label* fNames[4] = {};
  Label* fClipName = nullptr;
  std::vector<std::pair<int, NoteKey*>> fTools;
  std::string fTitle;  // "Selected · 3 notes"
};

}  // namespace fn::ui

namespace fn::pr {
// what the fields show and read; empty = not readable
std::optional<int> readPitch(const std::string& text, int now);              // "C#3", "Db3", "F" (the octave stays), "61"
std::string lengthText(double beats);                                          // "1/8", "3/16", "1/8T", "2 bars", "0.37"
std::optional<double> readLength(const std::string& text);                     // the same, and "1/8t", "1/4d", a number = beats
std::string startText(double beat, double clipStart, const song::SigMap& s);   // bar.beat.sixteenth from the clip's start
std::optional<double> readStart(const std::string& text, double clipStart, const song::SigMap& s);
std::string barsName(double bars);                                               // "4 bars", "1 bar", "1.5 bars"
std::optional<double> readStep(const std::string& text, bool notes);          // "+2", "-1/16" (notes = a length), else empty
}  // namespace fn::pr
