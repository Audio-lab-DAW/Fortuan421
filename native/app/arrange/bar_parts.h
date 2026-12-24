// Fortuan Native (Ilja, 23 Dec 2026): the transport bar after his picks from the proposal page.
//   - BottomBar: one row of smoked glass with no outline, with a left, a centre and a right part. As a Settings choice it
//     shows as three islands; the arrangement then shows and takes the pointer between them.
//   - PlayStop: Play and Stop in one button; the triangle turns into a square while the song plays.
//   - AskButton: the assistant as a speech bubble that says "Ask" under the pointer.
//   - AutoPill: Back to automation, Record automation and how it writes in one pill; a part shows only while it is needed.
//   - BarShelf / ShelfGrip: a second row that comes up on demand. It holds the switches that left the bar, and what a narrow
//     window has no room for.
//   - MapHandle: a tab grown out of the bar's edge that shows and hides the Map.
//   - DockGrip: a slim grip at the song start; near it a small Dock button appears.
// Cost (docs/perf/cpu-rules.md): nothing here owns a timer. A part moves on the window's frame clock (animate, Tween) only
// while it changes, paints its own small rectangle, and asks for no frame at rest. No light engine, no see-through faces.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "core/ui/anim.h"

namespace fn::ui {

class BottomBar : public View {
 public:
  static constexpr float kH = 42, kPad = 8, kRadius = 13;
  static constexpr float kJoin = 18;  // the least room between two islands' parts: the islands stand 10 points apart
  BottomBar();
  // A window too narrow for everything: these parts take their small form or go to the second row, one after the other,
  // until the bar fits. Nothing is lost.
  // saves = the points it frees; measure (if set) = what it would free now, asked before it folds
  struct Fold { float saves; std::function<void(bool)> set; bool on = false; std::function<float()> measure; };
  std::vector<Fold> folds;
  View *gapL = nullptr, *gapR = nullptr;  // the free room between the islands
  View* stretchy = nullptr;               // a part whose room is wider than what it shows at rest (the assistant)
  std::function<float()> stretchW;        // how wide it shows now
  // The stretchy part grows into the free room after its island, so only while it is the island's last part. Told when
  // that changes (the user moved a part behind it, or away again).
  std::function<void(bool last)> stretchLast;
  bool stretchIsLast() const;
  float stretchRest = 0;                  // how wide it shows at rest
  // A part that stands alone in the free room between the left part of the bar and the centre, in the middle of it (Capture:
  // Ilja, 24 Dec 2026, "let's have it floating ... in the middle"). Only while its place is the first after that gap: moved
  // anywhere else in "Customise the buttons" it is a part like the others.
  View* floater = nullptr;
  bool floats() const;
  int isleOf(const View* part) const;     // 0 left, 1 centre, 2 right; -1: not on the bar
  bool mayFold = true;                    // Settings > Look > Shrink the transport bar
  // Settings > Look > Bar as three islands. Off (the standard, Ilja 24 Dec 2026): one bar from edge to edge; its
  // left, centre and right part stand as on the islands, with free room between them.
  bool islands = false;
  std::vector<SkRect> isles() const;      // the glass panes, own points: the three islands, or the one bar
  int wanted() const;                     // how many folds the bar needs at its width
  int folded() const { int n = 0; for (auto& f : folds) n += f.on; return n; }
  bool tick(double) override;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint p) const override;

 private:
  struct Room { float left, after; };  // the left gap, and the room between the floating part and the centre
  Room wantRoom() const;   // the widths that put the middle island in the middle of the window
  bool leftOff() const;    // the left gap is not where it should be
  Room fRoom{-1, 0};
  bool fStretchLast = true;
};

class PlayStop : public WebButton {
 public:
  explicit PlayStop(std::function<void()> click);
  float square() const { return fAt.to; }  // 1 = the square (playing)
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fAt.end(); }
  void settle();  // the shape of the state right now, without the morph (the benchmark, before it measures a still screen)
  std::string describe() const override { return fOn ? "Stop" : "Play"; }

 private:
  Glide fAt;
  bool fWas = false;
  double fNow = 0;
};

// the metronome at the left end of the tempo box (Ilja's pick BP5): its arm swings in time while it is on and the song plays
class MetroButton : public WebButton {
 public:
  explicit MetroButton(std::function<void()> click);
  void beatAt(double beat, bool swing);  // from the playhead's step, 30 a second at most: no frames of its own
  float arm() const { return fArm; }     // degrees from upright
  void paint(SkCanvas* c, const Ctx& x) override;

 private:
  static constexpr float kRest = 28;
  float fArm = kRest;
};

// the dark screen the metronome and the tempo stand in
class TempoBox : public View {
 public:
  TempoBox();
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return "tempo box"; }
};

class AskButton : public WebButton {
 public:
  static constexpr float kRest = 40, kOpen = 68;  // its width at rest and under the pointer
  AskButton(const Icon* axolotl, std::function<void()> click);
  float shown() const;  // the width it shows now
  // The last part of its island: its room is kOpen and the bubble grows into it under the pointer. With a part behind it:
  // its room is kRest, the bubble keeps its size and the word takes the axolotl's place (no layout, nothing moves).
  void setGrows(bool on);
  bool grows() const { return fGrows; }
  std::function<void()> moved;  // its width changed: the island follows
  void paint(SkCanvas* c, const Ctx& x) override;
  void hoverChanged() override;
  bool tick(double now) override;
  void stilled() override { fOpen.end(); }
  bool hitSelf(SkPoint p) const override { return p.x() <= shown() + 2; }
  std::string describe() const override { return "Ask the assistant"; }

 private:
  const Icon* fIcon;
  Glide fOpen;
  double fNow = 0;
  bool fGrows = true;
};

// Back | arm | mode. Back shows while a lane is off (a knob was moved by hand); the mode shows while it records.
class AutoPill : public WebGroup {
 public:
  AutoPill();
  WebButton *back = nullptr, *arm = nullptr, *mode = nullptr;
  std::function<int()> lanesOff;
  std::function<bool()> armed;
  std::function<bool(const char* id)> userHides;  // the user hid this control (ui.hide.<id>)
  std::function<void()> resized;
  void sync(bool force = false);  // shows the parts that are needed now, and is as wide as they are

 private:
  float fW = -1;
};

// The second row: a solid tray that lies over everything beside the bar's middle (a child of the window's root, as the
// Map while it peeks). The strip itself is nothing; its tray holds the buttons and wraps when the window is narrow.
class BarShelf : public View {
 public:
  static constexpr float kH = 38;
  BarShelf();
  View* tray() const { return fTray; }
  void open(bool on);
  bool isOpen() const { return fOpen; }
  bool pinned = false;  // opened by a click on the grip: it stays until the next click
  bool tick(double now) override;
  void stilled() override { fFade.end(); alpha = fFade.to; if (!fOpen) setHidden(true); }
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return "second row of the transport bar"; }
  void covers(std::vector<SkRRect>& out) const override;

 private:
  View* fTray = nullptr;
  bool fOpen = false;
  Glide fFade;
};

class ShelfGrip : public View {
 public:
  // a wide place to rest the pointer on, and a faint line in it (Ilja, 24 Dec 2026: bigger, but less visible)
  static constexpr float kW = 112, kTall = 10, kLine = 64;
  ShelfGrip();
  std::function<void()> onClick;
  bool lit = false;    // the row is up
  bool below = false;  // the bar is above the tracks: the grip is at its lower edge
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override { invalidate(); }
  std::string describe() const override { return "more buttons"; }
};

class MapHandle : public View {
 public:
  // Ilja's pick MT1 (24 Dec 2026): a taller tab in the bar's colour that grows out of the bar's edge towards the Map, and
  // stays there whether the Map shows, is hidden or is only up under the pointer. It only clicks: the Map's height is the
  // Map's whole edge (pick MR1, ArrMapPanel). kHid: hidden with no room beyond the bar, it stands in the bar's free edge.
  static constexpr float kW = 36, kTall = 14, kHid = 8;
  static constexpr float kOnEdge = 3;  // no bar beside the Map: this much of it stands before the Map's edge
  MapHandle();
  std::function<void()> onClick;
  std::function<void(SkPoint)> onMenu;
  bool open = false;      // the Map shows
  bool atTop = false;     // the Map is above the tracks
  bool keeps = false;     // the Map is only up under the pointer: a click keeps it
  bool lowRound = false;  // it hangs down from what it belongs to: its lower corners are the free ones
  bool inBar = false;     // it stands inside the bar's free edge
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  bool tick(double now) override;
  void stilled() override { fT0 = -1; }
  bool nodding() const { return fT0 >= 0; }
  std::string describe() const override { return keeps ? "keep the Map" : open ? "hide the Map" : "show the Map"; }
  void covers(std::vector<SkRRect>& out) const override { out.push_back(SkRRect::MakeRectXY(winRect(), 5, 5)); }

 private:
  static constexpr double kNods = 2 / 1.4;  // seconds: it nods twice, then rests
  double fT0 = -1, fNow = 0;
  bool fDown = false;
};

// The loop dock's one handle (Ilja, 24 Dec 2026: "a thin grip at the left edge of the tracks", and "an easy, intuitive way to
// close it again"). Closed, it is a thin line in the gap beside the track headers, always there, also while the song is
// scrolled; the pointer by it brings its Dock button. Open, it stands on the dock's right edge as a tab with an arrow that
// points back: the same handle closes what it opened. A drag pulls the dock out or pushes it away.
// It never lies on the song: closed, the grip is left of the song start's line and only its button, which comes and goes with
// the pointer, stands over the clips; open, it is on the dock's side of that line.
class DockGrip : public View {
 public:
  static constexpr float kW = 88, kTall = 44, kLine = 5, kTab = 13;  // kLine: the thin grip's room, kTab: the open one's
  explicit DockGrip(const Icon* dock);
  std::function<void()> onClick;
  std::function<void(int phase, float dx)> onDrag;  // 0 begins, 1 moves (window points from where it began), 2 lets go
  std::function<bool()> isOpen;
  bool open() const { return isOpen && isOpen(); }
  bool dragged() const { return fDrag; }
  void show(bool on);     // off: the song start is out of view. Nothing is laid out for it
  bool shown() const { return fShown; }
  void setNear(bool on);  // the pointer is on the grip: the button shows
  bool isNear() const { return fNear; }
  SkRect gripRect() const;  // window points: the grip alone
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool tick(double now) override;
  void stilled() override { fShow.end(); }
  bool hitSelf(SkPoint p) const override { return fShown && (fNear || (open() ? p.x() >= kW - kTab : p.x() < kLine)); }
  std::string describe() const override { return "loop dock grip"; }
  void covers(std::vector<SkRRect>& out) const override;

 private:
  const Icon* fIcon;
  bool fNear = false, fShown = false, fDown = false, fDrag = false;
  float fDownX = 0;
  Glide fShow;
  double fNow = 0;
};

}  // namespace fn::ui
