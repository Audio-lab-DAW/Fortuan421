// Fortuan Native: the Stage window of Live (Ilja, 25 Dec 2026; docs/native-ui/live-stage.md): a floating window to play a song
// from, readable from a step back. The playing part and the next one with its countdown, large part buttons, a Hold button per
// track, and under them the 8 macros, the XY pad and the Fill key of the part that plays. It works from an ArrangeScreen alone.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/part_macros.h"

namespace fn::ui {
class ArrangeScreen;

class StageHead;
class StageParts;
class StageHolds;
class StagePad;
class StageFill;
class WinTab;

class LiveStage : public Box {
 public:
  static constexpr float kMinW = 928, kMinH = 480;
  explicit LiveStage(ArrangeScreen* s);
  ~LiveStage() override;
  void sync();                 // the song, or what plays, waits and is held, changed
  void hands();                // a macro, the pad, the Fill or the mapping changed
  void beatTo(double beat);    // the playhead moved
  void close();
  void setSize(float w, float h);
  bool key(const KeyEvent& e) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t) const override;
  std::string describe() const override { return "Stage"; }

  void take(int part);         // a macro of this part is in the hand (-1: let go): it stays the one that shows
  int part() const;            // whose macros show: the part that plays, or the one it was set to
  void setPart(const std::string& id);  // "" = follow what plays
  const std::string& pinned() const { return fPin; }
  // for the tests
  StageHead* head() const { return fHead; }
  StageParts* parts() const { return fParts; }
  StageHolds* holds() const { return fHolds; }
  StagePad* pad() const { return fPad; }
  StageFill* fill() const { return fFill; }
  Dial* dial(int m) const { return fDials[(size_t)m]; }
  Button* mapButton(int m) const { return fMaps[(size_t)m]; }  // 0..7, 8 and 9 the pad's sides, 10 the Fill
  Button* partButton() const { return fPart; }
  Button* glideButton() const { return fGlide; }
  Button* mixButton() const { return fMix; }

 private:
  SkRect grip() const;
  void partItems(SkPoint at);
  void glideItems(SkPoint at);
  ArrangeScreen* fS;
  StageHead* fHead = nullptr;
  StageParts* fParts = nullptr;
  StageHolds* fHolds = nullptr;
  StagePad* fPad = nullptr;
  StageFill* fFill = nullptr;
  Button *fPart = nullptr, *fGlide = nullptr, *fMix = nullptr;
  std::vector<Dial*> fDials;
  std::vector<Button*> fMaps;
  std::string fPin, fHand;     // the part it was set to; the one in the hand
  float fW, fH;
  bool fSizing = false;
  SkPoint fFrom{0, 0};
  float fW0 = 0, fH0 = 0;
  static float sW, sH;         // the size it had last
};

// The part that plays, the next one and how long until it takes over
class StageHead : public View {
 public:
  explicit StageHead(ArrangeScreen* s);
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOverlay(SkCanvas* c, const Ctx& x) override;
  SkRect overlayArea() const override { return line(); }
  void beatTo(double beat);
  // what the countdown says: bars until the last bar, then its beats; "" = nothing waits
  std::string count(std::string* unit = nullptr) const;
  std::string next() const;    // the name of the part that comes

 private:
  SkRect line() const;
  ArrangeScreen* fS;
  std::string fCount, fBar;
  LinePos fLine;
};

class StageParts : public View {
 public:
  explicit StageParts(ArrangeScreen* s) : fS(s) { clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  std::string hintAt(SkPoint p) const override;
  int count() const;
  SkRect rect(int n) const;    // the n-th part; n = count(): the plus

 private:
  void grid(int n, int& cols, int& rows) const;
  int at(SkPoint p) const;
  ArrangeScreen* fS;
  int fHot = -1;
};

class StageHolds : public View {
 public:
  explicit StageHolds(ArrangeScreen* s) : fS(s) { clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  std::string hintAt(SkPoint p) const override;
  std::vector<int> tracks() const;
  SkRect rect(int n) const;    // the n-th of tracks()
  static int rows(int n, float w);
  static constexpr float kRow = 32, kGap = 4, kWord = 46;  // kWord: "Hold" in front of them

 private:
  int at(SkPoint p) const;
  ArrangeScreen* fS;
  int fHot = -1;
};

class StagePad : public View {
 public:
  StagePad(LiveStage* w, ArrangeScreen* s) : fW(w), fS(s) {}
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void knobSpots(std::vector<KnobSpot>& out) const override;
  std::string hintAt(SkPoint) const override { return "Drag: both sides of the pad at once · Mod: only one of them"; }

 private:
  LiveStage* fW;
  ArrangeScreen* fS;
  bool fHeld = false;
  int fOnly = -1;
  SkPoint fFrom{0, 0};
};

class StageFill : public View {
 public:
  explicit StageFill(ArrangeScreen* s) : fS(s) {}
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void knobSpots(std::vector<KnobSpot>& out) const override { out.push_back({"lm:fill", bounds()}); }
  std::string hintAt(SkPoint) const override { return "Hold: the Fill (key 0) · It lets go by itself when the next part takes over"; }

 private:
  ArrangeScreen* fS;
};

// The small window while knobs are mapped to a macro: its name, its knobs and between which places each one goes. The same
// window lists what a part's own mix holds (kMixKey)
class MapSheet : public Box {
 public:
  explicit MapSheet(ArrangeScreen* s);
  void sync();
  bool key(const KeyEvent& e) override;
  std::string describe() const override { return "Mapping"; }
  View* rows() const { return fRows; }
  TextField* name() const { return fName; }

 private:
  ArrangeScreen* fS;
  ScrollView* fScroll;
  View* fRows;
  View* fTools;                // a part's own mix: store all, forget all
  Label* fSay;
  TextField* fName;
  WinTab* fTab;
  std::string fKey;            // what the rows were made for
  int fM = -1;
};

// one macro of a part, for every window that shows it (this one, the Push window's Live setup)
void showHand(ArrangeScreen* s, Dial* d, int part, int m);           // name, value and chance on its dial
void openHandMenu(ArrangeScreen* s, int part, int m, SkPoint at);
void copyHands(ArrangeScreen* s, int part);                          // all of them to every other part

LiveStage* stageOf(ArrangeScreen* s);   // the open one, or null
LiveStage* openStage(ArrangeScreen* s);
void toggleStage(ArrangeScreen* s);

}  // namespace fn::ui
