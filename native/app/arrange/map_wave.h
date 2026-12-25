// Fortuan Native (task MWV, Ilja 22 Dec 2026): the Map's scrolling wave and spectrum as they were in the web app.
//   MapWave: the song's wave kept by song position as it plays (480 columns a beat), so the view follows the playhead,
//     can be dragged back and zoomed, and a part played again is drawn again. Heat colours, beat and bar lines with bar
//     numbers, clip marks, Follow, where the playhead sits (end, middle, beginning, off), seven looks. The standard one
//     is the double wave: the peaks faint, the loudness solid over them in heat colours (Ilja's pick WA2, 25 Dec 2026).
//   MapSpectrum: the master's spectrum (20 Hz - 20 kHz, 72 dB, tilted 4.5 dB/octave) in six looks, coloured from low to
//     high; the standard one is a line in the range it moved in during the last seconds (FR3). The dotted
//     average-and-hold line, the selected tracks and the reference in their own colours, a piano strip that names the
//     strongest notes.
// Cost (docs/perf/cpu-rules.md): each wave column is drawn once into one small ring image, a frame is one image drawn in
// whole pixels plus the few new columns; no timers; nothing runs while the song stands still and the view has settled.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/ui/view.h"
#include "include/core/SkSurface.h"

namespace fn::ui {

class ArrangeScreen;

class MapWave : public View {
 public:
  explicit MapWave(ArrangeScreen* s);
  enum Style { Double, Half, Plain, Bands, Sides, Line, Outline, kStyles };
  enum Place { End, Middle, Beginning, Off };  // where the playhead sits; Off = no line, scrolls as End
  bool mono = false, beatLines = false, barLines = true, clipMarks = true, follow = true;
  Style style = Double;
  Place place = End;
  float numbersY = 27;  // the bar numbers stand here, under the row of switches (ArrMapPanel::clearOfTab)
  const View* switches = nullptr;  // that row, beside this view in the same pane
  double zoom = 1;  // 1 = 90 points a second (0.08 .. 60)
  static const char* styleName(int s);
  static const char* styleSub(int s);
  static const char* placeName(int p);
  // the master's newest samples (interleaved L R), which end where the playhead is now
  void record(const std::vector<int16_t>& lr, double rate, bool playing, double now);
  void clear();        // another song
  void setFollow(bool on);
  void changed();      // a switch, the style, the place or the zoom changed: draw everything again
  void playheadMoved();
  void zoomBy(double f, float atX);
  void pan(float dx);
  double beatAt(float x) const { return fA + (x - anchorX()) * beatsPerPt(zoom); }
  float xOf(double beat) const { return anchorX() + float((beat - fA) / beatsPerPt(zoom)); }
  std::function<void(SkPoint)> onMenu;  // right click
  std::function<void()> onKeep;  // the zoom changed by hand: keep it
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fTicking = false; }
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  std::string describe() const override { return "song wave"; }
  // tests
  bool hasSound(double beat) const;
  bool live() const { return fLive; }
  int columnsDrawn = 0, frames = 0;

 private:
  // f: 1 = there is sound data, 2 = it clips; rms = the average level of the last moment; lo, md, hi = the three parts of
  // the sound; l, r = the two sides (0..255)
  struct Cell { int8_t mn = 0, mx = 0, mid = 0; uint8_t f = 0, rms = 0, lo = 0, md = 0, hi = 0, l = 0, r = 0; };
  static constexpr int kBeat = 480, kSec = 960, kChunk = 4096;
  struct Tape {
    std::unordered_map<int64_t, std::unique_ptr<std::array<Cell, kChunk>>> chunks;
    double pos = -1;  // columns, where the recording is
    int64_t cur = INT64_MIN;
    float mn = 0, mx = 0, mid = 0, amax = 0, l = 0, r = 0;
    float sq = 0, lp[2] = {0, 0}, hp[2] = {0, 0}, env[3] = {0, 0, 0};  // the running average and the three filters
    const Cell* at(int64_t c) const;
    void put(int64_t c, const Cell& v);
  };
  struct Col { float mn = 0, mx = 0, mid = 0, a = 0, rms = 0, lo = 0, md = 0, hi = 0, l = 0, r = 0; bool has = false, clip = false; };
  Tape& tape() { return fLive ? fLiveT : fSongT; }
  const Tape& tape() const { return fLive ? fLiveT : fSongT; }
  int perUnit() const { return fLive ? kSec : kBeat; }
  double beatsPerPt(double z) const;  // seconds a point in the live view
  double head() const;                // the playhead (beats), or the newest sound of the live view (seconds)
  float anchorX() const;
  Col column(int64_t k, double cpp) const;
  void drawColumn(SkCanvas* c, int64_t k, double cpp, float x0, float h) const;
  void setLive(bool on);
  void wakeUp();
  ArrangeScreen* fS;
  Tape fSongT, fLiveT;
  bool fLive = false;
  double fA = 0, fStill = 0, fOff = 0, fHead = -1;  // shown anchor beat; anchor with Follow off; dragged away by (beats)
  bool fTail = false;                 // the song's own sound after a stop: not a live recording
  double fLiveFrom = 0;               // the playhead when the live view came
  double fLastPlay = -10, fLastTick = -1, fLastDraw = -1;
  bool fTicking = false;
  // the ring: one slot per wave column, `fSlot` says which column it holds
  sk_sp<SkSurface> fSurf;
  std::vector<int64_t> fSlot;
  double fCpp = 0;
  int64_t fDirtyA = INT64_MAX, fDirtyB = INT64_MIN;  // recorded since the last paint (tape columns)
  bool fAll = true;
  enum class Drag { None, Pan, Head } fDrag = Drag::None;
  float fX = 0;
  bool fResume = false;
};

class MapSpectrum : public View {
 public:
  MapSpectrum();
  enum Style { Range, Line, Filled, Bars, Sides, Scroll, kStyles };  // Scroll: the panel shows its scrolling picture instead
  static const char* styleName(int s);
  static const char* styleSub(int s);
  static SkColor pitchColor(float u);  // 0 = the lowest pitch .. 1 = the highest
  Style style = Range;
  bool grid = true, hold = true, keys = false, mono = false;
  float top = 17;  // the row of switches stands above the curve
  // the reference song's average: dB in thirds of an octave from 31.5 Hz up; drawn at the mix's own loudness
  struct Ref { std::string name; std::vector<float> db; };
  void setRef(const Ref& r);
  bool refShown() const { return !fRef.db.empty(); }
  struct Source { std::string id; SkColor color; };
  // the first is the master; the rest are the watched tracks
  void sources(const std::vector<Source>& s);
  void feed(const std::string& id, const std::vector<int16_t>& s, int channels, double rate, double now);
  void clear();
  std::function<void(SkPoint)> onMenu;  // right click
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fTicking = false; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down || e.button != 1 || !onMenu) return false;
    onMenu({winRect().left() + p.x(), winRect().top() + p.y()});
    return true;
  }
  std::string describe() const override { return "spectrum"; }
  // tests
  struct Peak { double hz; float db; std::string name; };
  const std::vector<Peak>& peaks() const { return fPeaks; }
  int spectra = 0;

 private:
  static constexpr int kN = 8192;
  struct Trace {
    Source src;
    std::vector<float> ring = std::vector<float>(kN, 0.f);
    size_t w = 0;
    double last = -10;
    bool fresh = false;
    std::vector<float> avg, held;  // dB per point of the width
  };
  static constexpr int kPast = 16;  // half seconds the range looks back
  void past(double now);
  void paintRef(SkCanvas* c, const Ctx& x, float W, const std::function<float(float)>& Y);
  std::vector<float> fMin[kPast], fMax[kPast], fSlow;
  int fPastAt = 0, fPastN = 0;
  double fPastT = -1;
  Trace fSide;                       // left minus right (Sides)
  Ref fRef;
  void analyse(Trace& t, bool master, double dt);
  std::vector<Trace> fT;
  double fRate = 48000, fLastTick = -1, fPeakT = -1;
  float fTop = 0;
  double fLow = 0;
  bool fTopSet = false, fTicking = false;
  std::vector<Peak> fPeaks;
};

}  // namespace fn::ui
