// Fortuan Native (task WLP stream 1, Ilja 21 Dec 2026): the web app's frame around the arrangement, in the native app.
//   - the top tab bar: song tab, ＋, Samples, the status line, Grid, Overlap, the two tool picks, Auto, Archive,
//     undo/redo, Time Machine, help, notices (the page's #ptabs)
//   - the bottom transport bar: logo, assistant, loop start/end, home/cycle/stop/play/record, capture, keyboard,
//     tempo, metronome, BAR position, time, follow, Map, the Arrangement/Clips/Live switch, Dock, LATENCY, the native
//     Mixer button and the native CPU meter (the page's #tr, with the parts Ilja kept from the native app)
//   - the Map panel under it: stereo picture, spectrum, the song's wave, dBFS/LUFS levels, the song overview with its
//     automation strip (the page's #mapw)
// Look only: every control runs what the native app already does. Drawing rules (docs/perf/cpu-rules.md): no timers,
// the pictures take the engine's meter lines (30 a second, only while they change), the overview is one SkPicture.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "arrange/map_wave.h"
#include "core/ui/anim.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "song/engine.h"

namespace fn::song { class Song; struct Section; }
namespace fn::ui {

class ArrangeScreen;

// an icon as the page's SVG: path data in a square view box; stroke width 0 = filled
struct IconPart {
  const char* d;
  float stroke;  // 0 = fill
  float alpha = 1;
};
struct Icon {
  float box = 16;
  std::vector<IconPart> parts;
};
void drawIcon(SkCanvas* c, const Icon& ic, const SkRect& r, SkColor col);
const Icon& chevronIcon();  // the small arrow of a button with a list

// a button drawn in the page's look (its label child stays hidden; Button keeps clicks, keys, tips and on/off)
struct BarPicture;
// another picture the user chose for this button (arrange/bar_pics.h), null = its own
struct BarLook {
  const BarPicture* picture = nullptr;
  float t = 0;  // seconds it has moved, 0 = it stands
};
bool drawWorn(SkCanvas* c, const BarLook& l, const SkRect& box, SkColor ink);  // false = there is none: the button draws its own

class WebButton : public Button {
 public:
  enum Style { Seg, Lcd, Plain, Tab };
  WebButton(std::string text, const Icon* icon, std::function<void()> onClick = {});
  Style style = Seg;
  BarLook worn;
  SkColor ink = 0xff8a8e99;       // icon / text colour
  SkColor onInk = 0;              // colour while on (0 = ink)
  SkColor litTop = 0, litBot = 0; // the face while on (0 = the page's blue)
  SkColor textInk = 0xffe8f1ff;   // a label next to an icon (the page's <b>)
  bool chevron = false, first = false, showText = true;
  // an icon with its name in very small text under it (Ilja, 24 Dec 2026: the bar's switches as icons, "maybe with very
  // small text"). The name is the button's text.
  bool stacked = false;
  SkColor tinyInk = 0xffa3a7b3;
  const Icon* icon() const { return fIcon; }
  bool pictured = false;          // it draws its picture itself (picture() below; arrange/live_icons.h)
  void setIcon(const Icon* i) { if (i != fIcon) { fIcon = i; invalidate(); } }
  float textSize = 11;
  int textWeight = 600;
  std::function<bool()> onFn;     // on/off read when drawn (a command's checked state)
  std::function<void(SkCanvas*, const Ctx&, const SkRect&)> extra;  // more drawing (the capture box, the logo)
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return fLabel->text().empty() ? tip : fLabel->text(); }
  void drawPicture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const { picture(c, x, r, ink); }  // its picture somewhere else
  // takes part in the light engine: shines while on, catches the light of its neighbours. Off on the top bar, the tools over
  // the tracks and the bottom bar: flat faces only (Ilja, 22 and 23 Dec 2026)
  bool lit = false;
  // where it stands in the flat look: on its group's control grey (Own), on a bar with no face until the pointer is over it
  // (Ghost), or in a sunk row where the chosen one is a solid block (Well)
  enum Ground { Own, Ghost, Well };
  Ground ground = Own;
  // the flat look: the face while on is a tint of its colour and not the solid colour, so that a red mark on it stays red
  bool tinted = false;
  SkColor signOn = 0;  // the flat look: its icon on the solid face (0 = white or black, whichever can be read)

 protected:
  virtual void picture(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor ink) const;  // in the icon's place
  void drawFlat(SkCanvas* c, const Ctx& x, bool on);  // all of it in the flat look, on or off
  SkRect flatCell() const;  // its face there: as high as its group, the first one and the last one up to the group's ends

 private:
  void flatPaint(SkCanvas* c, const Theme& th, bool on);
  SkColor flatOn(const Theme& th) const;  // its solid colour while on
  void content(SkCanvas* c, const Ctx& x, bool on);
  void light(SkCanvas* c, const Ctx& x, bool on, float rad);
  const Icon* fIcon;
};

// the page's .cb button group: one rounded face, the buttons side by side with hairlines between
class WebGroup : public View {
 public:
  explicit WebGroup(bool top) : fTop(top) { row(); padding(1); clips = false; card = top ? 5 : 4; }
  void paint(SkCanvas* c, const Ctx& x) override;
  WebButton::Ground ground = WebButton::Own;  // the flat look: what its buttons stand on
  bool hitSelf(SkPoint) const override { return false; }
  bool bare = false;  // no face: what is in it stands on the bar itself

 private:
  bool fTop;
};

// task EASE: the grey line in the top bar: what the thing under the pointer does, else the sound engine's state. " · "
// divides the hint; a part that begins with "Shift: ", "Mod: " or "Alt: " is bright while that key is held
class HintLine : public View {
 public:
  HintLine();
  const std::string& text() const { return fStatus; }
  void setText(const std::string& status);
  void setHint(const std::string& hint, uint32_t mods);
  const std::string& hint() const { return fHint; }
  bool on = true;  // Settings > General: off = only the engine's state
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return fHint.empty() ? fStatus : fHint; }

 private:
  std::string fStatus, fHint;
  uint32_t fMods = 0;
};

// the page's .lcd: a dark sunk-in read-out
void drawLcd(SkCanvas* c, const SkRect& r, float radius = 9);

// loop start / end read-out (bars. beats. sixteenths. ticks)
class LocatorLcd : public View {
 public:
  LocatorLcd(ArrangeScreen* s, bool end) : fS(s), fEnd(end) { height(28); cursor = Cursor::SizeV; card = 9; themeChanged(); }
  void themeChanged() override { width(flatLook() ? kFlatW : kW); }
  static constexpr float kW = 124, kFlatW = 92;  // the flat look has no box around it
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;  // drag up/down: whole bars
  std::string describe() const override { return fEnd ? "loop end" : "loop start"; }
  double beat() const;
  const song::Section* part() const;  // the part of the song (section) it lies in, null = none
  std::function<void(SkPoint)> onMenu;  // right-click
  // where the part's colour shows: a dot before its name, a short line at the outer end, or the flag alone
  enum Look { Dot, Line, Flag };
  static int look;

 private:
  void paintFlat(SkCanvas* c, const Ctx& x);
  ArrangeScreen* fS;
  bool fEnd;
  float fY0 = 0;
  double fB0 = 0;
};

// the tempo read-out: drag, arrows and typing as the native number field, drawn as the page's LCD
class TempoLcd : public NumberField {
 public:
  // the web app's tempo box with − and + beside the number (one BPM a click; the middle drags or types as before)
  // The number (Ilja, 24 Dec 2026: "doesn't flicker and move around", the decimals "smaller and faded", "more precise"):
  // the whole number large, always three decimals behind it, smaller and fainter, and every digit in a place of its own,
  // so nothing moves whatever the tempo is. A drag on the whole number moves whole BPM and leaves the decimals alone, a
  // drag on the decimals moves hundredths; Shift makes either ten times finer.
  TempoLcd() : NumberField(120, 20, 999, "BPM", kDecimals) { screen = true; width(92); height(32); step = 1; }
  static constexpr int kDecimals = 3;
  bool boxed = false;  // it stands in a box that draws the screen (with the metronome beside it)
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fShown = -1; fTickAt = -1; fDrawn = -1; fOpen.end(); }
  float opened() const { return fOpen.to; }  // 1 = −, + and the ruler show (under the pointer, while it is changed)
  double shown() const { return fShown < 0 ? value() : fShown; }  // where the ruler stands now (it glides to the tempo)
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::function<void(SkPoint)> onMenu;  // task RST-A: right-click
  std::string hintAt(SkPoint) const override;
  std::function<void()> onGrab, onDrop;  // a drag starts and ends (one undo step)
  bool dragging() const;                 // the number is held: nothing else may write into it
  float pointX() const { return fPointX; }  // where the decimals start, from the box's left edge
  static constexpr float kStepW = 15;
  int hot = 0;  // -1 / 1: the pointer is over − / +

 private:
  double fShown = -1;   // the tempo the ruler shows; -1 = the tempo itself
  double fTickAt = -1;  // the last step's time
  double fDrawn = -1;   // where the ruler stood in the last picture
  enum Part { None, Whole, Decimals };
  Part fHeld = None, fOver = None;
  double fFrom = 0, fBy = 1;  // the drag: the tempo it counts from and what one step is worth
  float fFromY = 0, fPointX = 46;
  Glide fOpen;
  double fNow = 0;
};

// a time in seconds as the clock shows it: hms 00:01:02.345, ms 1:02.345, tc 00:01:02:10 (30 frames a second)
std::string clockText(double seconds, const std::string& format);

// BAR position and the time, T+ (Ilja's picks PT4 and PT2, 23 Dec 2026). Wide: two boxes side by side, a small word under
// every number saying what it counts (bar, beat, 16th, tick; h, min, sec, ms). A window with less room: both stacked in one
// box, the bars on top. The tick strips at the foot of the boxes scroll with the playhead in both forms.
class ArrClock : public View {
 public:
  static constexpr float kBarW = 132, kTimeW = 146, kBetween = 5, kWide = kBarW + kBetween + kTimeW, kStack = 138, kTall = 32;
  ArrClock();
  BarLook worn;  // the sign before the time
  void setStacked(bool on);
  bool stacked() const { return fStacked; }
  std::function<void()> onBar;  // a click on the BAR box
  void set(double beat, const song::Song* song);
  // T+ while the song stands; while it plays a moon goes round its planet, once in four bars, and the one becomes the other
  void playing(bool on);
  float orbit() const { return fOrbit.to; }
  void settle() { fOrbit.end(); fOrbit.w.dur = 0; invalidate(); }  // the sign takes its end shape at once
  void stilled() override { fOrbit.end(); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;  // rolls the tick strips toward the playhead (only while they still have a way to go)
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::function<void(SkPoint)> onMenu;
  void setFormat(const std::string& f) { fFormat = f; }
  const std::string& format() const { return fFormat; }
  const std::string& timeText() const { return fTime; }
  const std::string& barText() const { return fBars; }

 private:
  std::string fBars, fTime, fFormat = "hms";
  int fSix = 0, fCells = 16, fPer = 4;  // sixteenths in the bar, and in one of its beats
  // the web app's tick strips under both boxes (10 points a beat, a long tick every bar) scroll with the playhead: they
  // roll by how far it moved, at most 3 points a frame (bigger steps would look like jitter or like running backwards)
  double fPrev = -1, fPend = 0, fPos = 0;
  float stripSpan() const { return std::max(2.5f, fCells * 2.5f); }  // one bar in points
  double fBeat = 0, fNow = 0;
  Glide fOrbit;
  SkRect signRect() const;
  bool fStacked = false;
  View* fBarBox = nullptr;
  void stripRects(SkRect& a, SkRect& b) const;
};

// the native CPU meter (Ilja, 22 Dec: no box, floating text): CPU and one number, refreshed at most once a second by the app
class CpuMeter : public Button {
 public:
  bool small = false;  // a narrow window: the number only
  static constexpr float kArrow = 17, kWide = 64 + kArrow;  // the small arrow at its right end (Ilja, 24 Dec 2026, as in Ableton)
  std::function<void()> onArrow;  // everything that has to do with the load; a right-click anywhere on it does the same
  SkRect arrowRect() const { const SkRect b = bounds(); return SkRect::MakeLTRB(b.right() - kArrow, b.top(), b.right(), b.bottom()); }
  bool pointer(const PointerEvent& e, SkPoint p) override;
  CpuMeter() : Button("") { width(kWide); height(28); fLabel->setHidden(true); }
  void set(double pct) { int v = (int)std::lround(pct); if (v != fV) { fV = v; invalidate(); } }
  int value() const { return fV; }  // -1 = nothing to measure
  // the engine's load, 0..100 (-1 = none); asked at most once a second: while frames are drawn and a few seconds after Stop
  std::function<double()> read;
  void sample(bool playing);
  std::function<bool()> playing;
  void wake(double) override { sample(playing && playing()); }
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return "CPU " + (fV < 0 ? std::string("-") : std::to_string(fV) + "%"); }

 private:
  int fV = -1, fLeft = 0;
  bool fOnArrow = false, fHotArrow = false;
  double fAt = -1;
};

// MIDI In / Out Display (Settings > Record and MIDI): two small words with a light each. In: a message came from a keyboard or
// controller. Out: one went to a control surface, or the MIDI clock runs. Drawn again only when a light goes on or off.
class MidiLights : public Button {
 public:
  static constexpr float kW = 40, kLit = 0.14f;  // seconds a light stays on after the last message
  MidiLights() : Button("") { width(kW); height(28); fLabel->setHidden(true); menuMark = false; }
  void light(bool out);
  bool lit(bool out) const { return fOn[out]; }
  void wake(double now) override;
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return "MIDI In / Out lights"; }

 private:
  double fAt[2] = {-10, -10};
  bool fOn[2] = {false, false};
};

// One row of the Map's switches (Ilja, 23 Dec 2026): not to be seen until the pointer is on it or near it. It keeps its room
// and the switches keep their state; only the look fades.
class MapChips : public View {
 public:
  void show(bool on);
  bool shown() const { return fOn; }
  // How clear its switches are drawn: kRest while the pointer is elsewhere (Ilja, 25 Dec 2026: "faint as to know that there
  // are buttons there"), 1 near them. They mix it into their own colours: no see-through layer over a picture that moves.
  static constexpr float kRest = 0.38f;
  float strength() const { return fClear; }
  static float of(const View* chip) { return static_cast<const MapChips*>(chip->parent())->fClear; }
  void heldBy(View* menu) { fMenu = menu; }  // a drop-down of the row is open: the row stays until it closes
  bool held() const { return fMenu && window() && window()->hasLayer(fMenu); }
  bool tick(double now) override;
  bool hitSelf(SkPoint) const override { return false; }

 private:
  bool fOn = false;
  float fClear = kRest;
  double fAt = -1;
  const View* fMenu = nullptr;
};

// The Spectrum's button in the Map's lower left corner (Ilja, 24 Dec 2026: "a small icon in the corner of the map ... easy to
// find and click"): quiet until the pointer is over the Map, blue while the spectrum is open. The whole corner takes the click.
class MapCorner : public WebButton {
 public:
  static constexpr float kW = 26, kTall = 20, kIn = 4;
  MapCorner(const Icon* icon, std::function<void()> click);
  void setClear(bool on) { if (on != fClear) { fClear = on; invalidate(); } }
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return "Spectrum in the Map"; }

 private:
  bool fClear = false;
};

// the bottom Map panel (the page's #mapw)
class ArrMapPanel : public View {
 public:
  explicit ArrMapPanel(ArrangeScreen* s);
  void master(const song::Meter& m);  // the master's meter lines (from the screen's meter step)
  bool wantsScopes() const;           // the stereo picture and spectrum need the meter lines' frames
  void songChanged();
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  // Ilja's pick MR1 (24 Dec 2026): the Map's whole edge towards the tracks sizes it. The edge lights up under the pointer,
  // a drag far past the smallest height hides the Map, a double-click brings the normal height back. Its tab only clicks.
  static constexpr float kEdge = 5;     // points of the edge that take the drag
  static constexpr float kMinH = 60, kMaxH = 320, kNormalH = 110;
  static constexpr float kLetGo = 40;   // this far past the smallest height: letting go hides it
  bool onEdge(SkPoint p) const { return fAtTop ? p.y() > bounds().height() - kEdge : p.y() < kEdge; }
  bool edgeLit() const { return fEdgeHot || fResize; }
  bool hidesOnUp() const { return fResize && fWillHide; }
  std::function<void()> onHideDrag;     // let go far past the smallest height
  Cursor cursorAt(SkPoint p, uint32_t) const override { return onEdge(p) || fResize ? Cursor::SizeV : Cursor::None; }
  std::string hintAt(SkPoint p) const override { return fWillHide ? "Let go: hide the Map" : onEdge(p) || fResize ? "Drag: make the Map taller or lower · Far past the smallest: hide it · Double-click: normal height" : ""; }
  bool pointer(const PointerEvent& e, SkPoint p) override;  // its edge towards the tracks
  View* overviewPane() const { return fOvPane; }
  MapCorner* specButton() const { return fCorner; }
  bool heatStereo = true, gridStereo = true, numsStereo = true;
  bool trackSpec = true, scrollSpec = false;  // task MWV: the selected tracks over the master; the scrolling picture instead of the line
  MapWave* wave() const { return fWaveV; }
  MapSpectrum* spectrum() const { return fSpecV; }
  void playheadMoved();
  void pointerAt(SkPoint p, bool inside);  // window points: shows the rows of switches the pointer is near, hides the others
  void clearOfTab(float under);  // the Map's tab hangs this far into the Map from above: the wave's row stands under it
  const std::vector<MapChips*>& chipRows() const { return fChips; }  // stereo, spectrum, wave
  // the Map's switches and choices as text, kept with the app's settings
  std::string state() const;
  void applyState(const std::string& s);
  std::function<void(const std::string&)> onState;
  float panelHeight = 110;
  void setPanelHeight(float h);
  void setAtTop(bool on);  // above the tracks: the edge to drag is the lower one
  std::function<void(float)> onHeight;  // after a drag

 private:
  ArrangeScreen* fS;
  View *fStereo = nullptr, *fSpec = nullptr, *fWave = nullptr, *fLevels = nullptr, *fOvPane = nullptr;
  MeterView *fScope = nullptr, *fL = nullptr, *fR = nullptr;
  HistoryView* fSpecH = nullptr;
  MapWave* fWaveV = nullptr;
  MapSpectrum* fSpecV = nullptr;
  std::vector<MapChips*> fChips;
  float fUnderTab = 0;
  MapCorner* fCorner = nullptr;
  View *fPlaceBtn = nullptr, *fStyleBtn = nullptr;
  void sync(bool keep);
  std::vector<MenuItem> placeItems(), styleItems();
  void waveMenu(SkPoint at);
  void specMenu(SkPoint at);
  float fLufsM = -70, fLufsS = -70, fLufsI = -70, fCorr = 0, fPeakDb = -200;
  bool fResize = false, fAtTop = false, fEdgeHot = false, fWillHide = false;
  float fY0 = 0, fH0 = 0;
  SkRect levelsRect() const;
  friend class MapToggle;
};

}  // namespace fn::ui
