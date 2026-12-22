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

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "song/engine.h"

namespace fn::song { class Song; }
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

// a button drawn in the page's look (its label child stays hidden; Button keeps clicks, keys, tips and on/off)
class WebButton : public Button {
 public:
  enum Style { Seg, Lcd, Plain, Tab };
  WebButton(std::string text, const Icon* icon, std::function<void()> onClick = {});
  Style style = Seg;
  SkColor ink = 0xff8a8e99;       // icon / text colour
  SkColor onInk = 0;              // colour while on (0 = ink)
  SkColor litTop = 0, litBot = 0; // the face while on (0 = the page's blue)
  SkColor textInk = 0xffe8f1ff;   // a label next to an icon (the page's <b>)
  bool chevron = false, caps = false, first = false, showText = true;
  float textSize = 11;
  int textWeight = 600;
  std::function<bool()> onFn;     // on/off read when drawn (a command's checked state)
  std::function<void(SkCanvas*, const Ctx&, const SkRect&)> extra;  // more drawing (the capture box, the logo)
  ~WebButton() override;
  void paint(SkCanvas* c, const Ctx& x) override;
  std::string describe() const override { return fLabel->text().empty() ? tip : fLabel->text(); }
  static float lampPower;  // task WLP: the web light engine, 20% dimmer (0 = no light: the lightest look)

 private:
  void light(SkCanvas* c, bool on, float rad);
  const Icon* fIcon;
  int fLamp = 0;
  float fPower = -1;
};

// the page's .cb button group: one rounded face, the buttons side by side with hairlines between
class WebGroup : public View {
 public:
  explicit WebGroup(bool top) : fTop(top) { row(); padding(1); clips = false; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint) const override { return false; }

 private:
  bool fTop;
};

// the page's .lcd: a dark sunk-in read-out
void drawLcd(SkCanvas* c, const SkRect& r, float radius = 9);

// loop start / end read-out (bars. beats. sixteenths. ticks)
class LocatorLcd : public View {
 public:
  LocatorLcd(ArrangeScreen* s, bool end) : fS(s), fEnd(end) { width(124); height(28); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;  // drag up/down: whole bars
  std::string describe() const override { return fEnd ? "loop end" : "loop start"; }

 private:
  ArrangeScreen* fS;
  bool fEnd;
  float fY0 = 0;
  double fB0 = 0;
};

// the tempo read-out: drag, arrows and typing as the native number field, drawn as the page's LCD
class TempoLcd : public NumberField {
 public:
  TempoLcd() : NumberField(120, 20, 999, "BPM", 2) { width(48); height(28); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 1 && onMenu) { onMenu({winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
    return NumberField::pointer(e, p);
  }
  std::function<void(SkPoint)> onMenu;  // task RST-A: right-click
};

// a time in seconds as the clock shows it: hms 00:01:02.345, ms 1:02.345, tc 00:01:02:10 (30 frames a second)
std::string clockText(double seconds, const std::string& format);

// BAR position (with the sixteenths ruler) and the time, side by side (the page's .lcd.mdtk pair)
class ArrClock : public View {
 public:
  ArrClock() { width(236); height(28); outset = 0; }
  void set(double beat, const song::Song* song);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::function<void(SkPoint)> onMenu;
  void setFormat(const std::string& f) { fFormat = f; }
  const std::string& format() const { return fFormat; }
  const std::string& timeText() const { return fTime; }
  const std::string& barText() const { return fBars; }

 private:
  std::string fBars, fTime, fFormat = "hms";
  int fSix = 0, fCells = 16, fPer = 4;  // sixteenths in the bar, and in one of its beats
};

// the native CPU meter (Ilja kept it: "much simpler"): CPU and one number, refreshed at most once a second by the app
class CpuMeter : public Button {
 public:
  CpuMeter() : Button("") { width(74); height(28); fLabel->setHidden(true); }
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
  double fAt = -1;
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
  bool pointer(const PointerEvent& e, SkPoint p) override;  // the top edge: drag to make it taller or shorter
  View* overviewPane() const { return fOvPane; }
  bool gridStereo = true, numsStereo = true, gridSpec = true;
  bool heatWave = true, beatWave = true, barsWave = true, clipWave = true;  // task WLP: the web Map's wave switches
  double lastBeat = -1;
  float panelHeight = 110;

 private:
  ArrangeScreen* fS;
  View *fStereo = nullptr, *fSpec = nullptr, *fWave = nullptr, *fLevels = nullptr, *fOvPane = nullptr;
  MeterView *fScope = nullptr, *fL = nullptr, *fR = nullptr;
  HistoryView *fSpecH = nullptr, *fWaveH = nullptr;
  float fLufsM = -70, fLufsS = -70, fLufsI = -70, fCorr = 0, fPeakDb = -200;
  double fISum = 0;
  int fIN = 0;
  bool fResize = false;
  float fY0 = 0, fH0 = 0;
  SkRect levelsRect() const;
  friend class MapToggle;
};

}  // namespace fn::ui
