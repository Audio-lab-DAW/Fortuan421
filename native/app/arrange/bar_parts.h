// Fortuan Native (Ilja, 23 Dec 2026): the transport bar after his picks from the proposal page.
//   - BottomBar: one row of smoked glass with no outline, with a left, a centre and a right part. As a Settings choice it
//     shows as three islands; the arrangement then shows and takes the pointer between them.
//   - PlayStop: Play and Stop in one button; the triangle turns into a square while the song plays.
//   - AskButton: the assistant as a speech bubble that says "Ask" under the pointer.
//   - AutoPill: Back to automation, Record automation and how it writes in one pill; a part shows only while it is needed.
//   - BarShelf / ShelfGrip: a second row that comes up on demand. It holds the switches that left the bar, and what a narrow
//     window has no room for.
//   - MapHandle: a tab grown out of the bar's edge that shows and hides the Map.
// Cost (docs/perf/cpu-rules.md): nothing here owns a timer. A part moves on the window's frame clock (animate, Tween) only
// while it changes, paints its own small rectangle, and asks for no frame at rest. No light engine, no see-through faces.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "arrange/live_icons.h"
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
  void glassPanes(std::vector<SkRRect>& out) const override;
  std::vector<SkRect> isles() const;      // the glass panes, own points: the three islands, or the one bar
  int wanted() const;                     // how many folds the bar needs at its width
  int folded() const { int n = 0; for (auto& f : folds) n += f.on; return n; }
  bool tick(double) override;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint p) const override;
  std::function<void()> onEmptyRight;     // a right-click that no part of the bar took
  bool pointer(const PointerEvent& e, SkPoint p) override;

 private:
  struct Room { float left, after; };  // the left gap, and the room between the floating part and the centre
  Room wantRoom() const;   // the widths that put the middle island in the middle of the window
  bool leftOff() const;    // the left gap is not where it should be
  Room fRoom{-1, 0};
  bool fStretchLast = true;
};

// The transport's buttons that can be on (Ilja's picks B4 and W2, 25 Dec 2026). What runs, Play and Record, is a solid block
// of its colour; what is only switched on, the loop, a soft tint of it. It fades in and out within a tenth of a second and
// has the same size on and off. Play and Record have a strip along the bottom in a darker tone that shows something real.
class TransportButton : public WebButton {
 public:
  using WebButton::WebButton;
  float lit() const { return fLit.to; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fLit.end(); }
  virtual void settle();  // the state right now, without the way there (the benchmark, before it measures a still screen)
  static constexpr double kFade = 0.12;

 protected:
  virtual void over(SkCanvas*, const Ctx&, bool /*on*/) {}  // drawn on the face: its own sign, its strip
  // a piece of the strip, from..to = 0..1 of the button's width; strong = the part that counts
  void strip(SkCanvas* c, const Ctx& x, float from, float to, bool strong) const;
  void strip(SkCanvas* c, const Ctx& x, float from, float to, SkColor col) const;

 private:
  Glide fLit;
  bool fWasLit = false;
};

class PlayStop : public TransportButton {
 public:
  explicit PlayStop(std::function<void()> click);
  float square() const { return fAt.to; }  // 1 = the square (playing)
  void beatAt(int beat, int of);           // the song is in this beat of a bar with so many; 0 = it stands
  int beat() const { return fBeat; }
  int beats() const { return fOf; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { TransportButton::stilled(); fAt.end(); }
  void settle() override;
  std::string describe() const override { return fOn ? "Stop" : "Play"; }

 private:
  void over(SkCanvas* c, const Ctx& x, bool on) override;
  Glide fAt;
  bool fWas = false;
  int fBeat = 0, fOf = 0;
};

class RecordButton : public TransportButton {
 public:
  RecordButton(const Icon* icon, std::function<void()> click) : TransportButton("", icon, std::move(click)) {}
  void levelAt(float v);  // 0..1, the loudest track that records
  float level() const { return fLevel; }
  // the input while nothing records: 0..1, below 0 = none is open. A very faint strip says that the microphone works
  void heardAt(float v);
  float heard() const { return fHeard; }
  void paint(SkCanvas* c, const Ctx& x) override;

 private:
  void over(SkCanvas* c, const Ctx& x, bool on) override;
  float fLevel = 0, fHeard = -1;
};

// The loop (Ilja's picks 4 and 15, 25 Dec 2026): one wide loop that runs into its own arrow, on a soft tint of the
// ruler's loop. While the song plays inside the loop the tint gets stronger from the left as far as the pass has come, and the
// arrow runs round the sign, one turn a bar.
class LoopButton : public TransportButton {
 public:
  explicit LoopButton(std::function<void()> click);
  // from the playhead's step, 30 a second at most: no frames of its own. pass 0..1 through the loop, below 0 = not looping
  // now; turns = how often the arrow goes round in one pass (whole, so it is back at its place when the song jumps)
  void passAt(double pass, int turns);
  float filled() const { return fFill; }  // points of its face, 0 = at rest
  float turned() const { return fTurn; }  // 0..1 of the way round
  void paint(SkCanvas* c, const Ctx& x) override;

 private:
  void over(SkCanvas* c, const Ctx& x, bool on) override;
  float fFill = 0, fTurn = 0;
};

// The keyboard piano (Ilja's pick "Second appears", 26 Dec 2026): one button, on = the computer's keys play notes. Only while
// they do, a smaller one for the window with the keys slides out at its right. The part keeps the room of both, so nothing on
// the bar moves and the main button stays under the pointer; only its face grows.
class KeysPart : public WebGroup {
 public:
  explicit KeysPart(const Icon* window);
  static constexpr float kMain = 32, kSecond = 24;
  static constexpr double kSlide = 0.16;
  KeysButton* play;
  WebButton* win;
  bool isOpen() const { return fOut.to > 0; }
  float out() const { return fE; }     // 0..1 of the way
  SkRect windowPlace() const;          // the window button's place, or the main one's while the keys do not play; window points
  SkRect face() const override;
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override;

 private:
  bool plays() const { return play->onFn && play->onFn(); }
  void slideTo(float e);
  Glide fOut;
  float fE = 0;
  bool fDrawn = false;                 // the first picture shows the state, without a way there
  View* fRoom;                         // cuts the second button off while it slides
};

// the metronome at the left end of the tempo box (Ilja's pick BP5): its arm swings in time while it is on and the song plays
class MetroButton : public WebButton {
 public:
  explicit MetroButton(std::function<void()> click);
  void beatAt(double beat, bool swing);  // from the playhead's step, 30 a second at most: no frames of its own
  float arm() const { return fArm; }     // degrees from upright
  void paint(SkCanvas* c, const Ctx& x) override;
  void hoverChanged() override;          // it swings over and back once
  bool tick(double now) override;
  void stilled() override { fHover = false; fArm = kRest; }
  static constexpr double kOnce = 1.0;   // seconds for that swing

 private:
  static constexpr float kRest = 28, kWide = 36;
  void to(float a);
  float fArm = kRest;
  bool fSwing = false, fHover = false;   // with the song; once, under the pointer
  double fFrom = -1;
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
  explicit AskButton(std::function<void()> click);
  float shown() const;  // the width it shows now
  // The last part of its island: its room is kOpen and the bubble grows into it under the pointer. With a part behind it:
  // its room is kRest, the bubble keeps its size and the word takes the axolotl's place (no layout, nothing moves).
  void setGrows(bool on);
  bool grows() const { return fGrows; }
  std::function<void()> moved;  // its width changed: the island follows
  void paint(SkCanvas* c, const Ctx& x) override;
  void hoverChanged() override;
  bool tick(double now) override;
  void stilled() override { fOpen.end(); fMove = fDrawn = -1; fMoves = false; }
  // the axolotl blinks, looks around and moves its gills once: a few times a minute (Ilja, 25 Dec 2026), never all the time
  void stir();
  bool stirs() const { return fMoves; }
  bool hitSelf(SkPoint p) const override { return p.x() <= shown() + 2; }
  std::string describe() const override { return "Ask the assistant"; }

 private:
  void animal(SkCanvas* c, float cy, SkColor ink) const;
  Glide fOpen;
  double fNow = 0, fMove = -1, fDrawn = -1;  // when the move began, and its last picture
  bool fMoves = false;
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
  MapSide side = MapSide::Bottom;  // where the Map is: beside the tracks the tab stands upright
  bool keeps = false;     // the Map is only up under the pointer: a click keeps it
  bool lowRound = false;  // it hangs down from what it belongs to: its lower corners are the free ones (upright: its right ones)
  bool inBar = false;     // it stands inside the bar's free edge
  // Faint until the pointer comes near it (Ilja, 25 Dec 2026). Mixed into its colours, so it needs no layer of its own.
  static constexpr float kRest = 0.38f, kNear = 24;
  void setNear(bool on);
  float strength() const { return fClear.at(fNow); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  bool tick(double now) override;
  void stilled() override { fT0 = -1; fClear.end(); }
  bool nodding() const { return fT0 >= 0; }
  std::string describe() const override { return keeps ? "keep the Map" : open ? "hide the Map" : "show the Map"; }
  void covers(std::vector<SkRRect>& out) const override { if (strength() >= 1) out.push_back(SkRRect::MakeRectXY(winRect(), 5, 5)); }

 private:
  static constexpr double kNods = 2 / 1.4;  // seconds: it nods twice, then rests
  double fT0 = -1, fNow = 0;
  bool fDown = false;
  bool fRested = false;  // it has nodded since the pointer came
  Glide fClear{Tween{kRest, kRest}, kRest};
};

}  // namespace fn::ui
