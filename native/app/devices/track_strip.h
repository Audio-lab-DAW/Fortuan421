// Fortuan Native (task WLP stream 3): the track strip at the left of the devices dock, in the web app's look.
// Name (click = pick another track), Gain (the track's trim), the volume fader with its level meter, Pan, Width,
// the volume read-out, M / S / record / phase, Mono, Bass mono, FX on, A / B. One view draws it all (one paint, hit
// areas), the meter is a MeterView child so it joins the window's one meter pass.
#pragma once
#include <functional>
#include <string>
#include <utility>

#include "arrange/split_pan.h"
#include "core/ui/materials.h"
#include "value.h"

namespace fn::dev {

class TrackStrip : public ui::View {
 public:
  TrackStrip();
  void setTrack(const fm::Value& t, int index);  // the track's value (from the song), -1 = none
  void setLevel(float l, float r) { if (fMeter) fMeter->setLevel(l, r); }
  ui::MeterView* meter() const { return fMeter; }

  // out (the dock wires them to the app)
  std::function<void()> onPick;                                          // the name: the track menu
  std::function<void(const char* key, double v, bool commit)> onNum;     // "vol" | "pan": live while dragging, commit on release
  std::function<void(const char* key, fm::Value v)> onKey;               // "trim" | "width" | "phase": one step, new scene
  std::function<void(const char* key)> onToggle;                         // "mute" | "solo"
  std::function<void(bool other)> onRecord;  // other: Cmd / Ctrl was held
  std::function<void(char act)> onAB;                                    // 'a' / 'b' = switch, 'c' = copy to the other
  std::function<bool()> armed;  // the record button is lit
  std::function<std::pair<double, double>(double vol, double pan)> autoNow;  // where the track's volume and pan stand at the playhead: its lanes' values, or the two given
  ui::ArrangeScreen* screen = nullptr;  // where a split pan is moved, and the pan's right-click menu
  void follow();                // automation moved them: show it (paints only when a number or the fader changes)
  std::function<void()> onFxOn;                                          // all the track's devices on / off

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override { fHot = -1; if (hovered() && delay) delay(); invalidate(); }
  std::function<std::string()> delay;  // how late the whole track is, for the tip of its name
  std::string describe() const override { return "track strip " + fName; }

  // the parts (local rects; tests click them)
  enum Part { None = -1, Name, Gain, Fader, Pan, Width, Readout, Mute, Solo, Rec, Phase, Mono, BassMono, FxOn, A, B, AtoB, kParts };
  SkRect rect(Part p) const;
  Part partAt(SkPoint p) const;
  SkRect splitBox() const { const SkRect r = rect(Pan); return SkRect::MakeLTRB(r.left() + 30, r.top(), r.right(), r.bottom()); }
  // shown values
  double vol() const { return fLiveVol >= 0 ? fLiveVol : fNowVol; }
  bool muted() const { return fMute; }
  double pan() const { return fLivePan > -2 ? fLivePan : fNowPan; }
  double trim() const { return fLiveTrim > -99 ? fLiveTrim : fTrim; }
  double widthPct() const { return fLiveWidth >= 0 ? fLiveWidth : fWidth; }

 private:
  void drag(SkPoint p, bool commit);
  int fIndex = -1;
  std::string fName;
  SkColor fColor = 0xff7a8bff;
  double fVol = 0.8, fPan = 0, fTrim = 0, fWidth = 100;
  double fNowVol = 0.8, fNowPan = 0;  // shown: the lane's value while the volume or pan is automated, else fVol, fPan
  double fLiveVol = -1, fLivePan = -9, fLiveTrim = -100, fLiveWidth = -1;
  bool fMute = false, fSolo = false, fPhase = false, fFxOn = true, fHasFx = false, fBassMono = false, fB = false;
  double fBassHz = 120;
  bool fMaster = false;  // the Master: its level, meter and Bass mono only
  bool shows(Part p) const { return !fMaster || p == Name || p == Fader || p == Readout || p == BassMono; }
  void bassMenu();
  void setBass(bool on, double hz);
  Part fDrag = None;
  bool fSplit = false;            // split stereo pan: two places in the box
  ui::SplitPan fSplitHand;
  ui::SplitPan::Sides fSides;     // as painted last
  int fHot = -1;
  SkPoint fDown{0, 0};
  double fStart = 0;
  ui::MeterView* fMeter = nullptr;
};

// fader law shared with the Mixer: position 0..1 <-> linear gain 0..2 (+6 dB at the top, 0 dB at 0.707)
float stripFaderPos(double gain);
double stripFaderGain(float pos);

}  // namespace fn::dev
