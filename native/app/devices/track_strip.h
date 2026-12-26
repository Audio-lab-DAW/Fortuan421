// Fortuan Native: the channel panel of the shown track, at the left of the devices dock (Ilja's picks of 25 Dec 2026, code
// LY1 ST5 LV3 CM1 HD2 LT2 F1 F2 F4 F5 F6 F8 F12; docs/native-ui/devices.md "The channel panel").
//   left    the level: two bars in the track's colour, the fader as a white line across them, its number, the orange bar
//           that shows what the compressors take away
//   right   M S record input, the stereo picture (the Fan), the input monitor Off | Auto | In, Gain, two sends, one switch Dry | A | B
// One view draws it and takes the mouse. The parts that move with the sound are views of their own, so only they are drawn
// again: the two bars and the orange bar are MeterViews (the window's one meter pass), the Fan steps on the window's beat.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "arrange/split_pan.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "value.h"

namespace fn::dev {

class StereoFan;

class TrackStrip : public ui::View {
 public:
  TrackStrip();
  // the track's value (from the song), -1 = none. tracks: all of them, for the names of its sends and its output
  void setTrack(const fm::Value& t, int index, const fm::Value& tracks = fm::Value());
  // what the track sounds like now: its two peaks, the average of the louder side (below 0 = not measured) and how alike
  // left and right are (-1..1)
  void heard(float l, float r, float average = -1, float alike = 1);
  // what goes into its devices now (dB, over about a second) and its peak: Auto gain listens to that when the Gain sits before them
  void source(float dB, float peak);
  void setReduction(float dB);  // what its effects take away now, all together
  ui::MeterView* meter() const { return fMeter; }
  StereoFan* fan() const { return fFan; }

  // the parts (local rects; tests click them)
  enum Part { None = -1, Name, Slim, Out, Fader, Readout, Mute, Solo, Rec, MonOff, MonAuto, MonIn, Pan, Width, BassMono, Input, Gain, AutoGain, Phase,
              Send0, Send1, Pre0, Pre1, NewSend, Dry, A, B, Even, Loud, CheckMono, CheckDim, CheckSwap, kParts };

  // out (the dock wires them to the app)
  std::function<void()> onPick;                                       // the name, right-click: the list of tracks
  std::function<void(const std::string&)> onRename;
  std::function<void(const char* key, double v, bool commit)> onNum;  // "vol" | "pan": live while dragging, commit on release
  std::function<void(const char* key, fm::Value v)> onKey;            // "phase" | "bmono" | "trimIn" (the Gain sits before the devices): one step, new scene
  std::function<void(const char* key)> onToggle;                      // "mute" | "solo" | "soloOther"
  std::function<void(bool other)> onRecord;                           // other: Cmd / Ctrl was held
  std::function<void(char act)> onAB;                                 // 'a' / 'b' = switch, 'c' = copy to the other, 'o' = take the other's
  std::function<void()> onEven;                                       // "=": Dry, A and B equally loud, on / off
  std::function<void()> onFxOn;                                       // all the track's effects on / off
  std::function<void(const std::string& ret, double v, int phase)> onSend;  // phase 0 taken, 1 moved, 2 let go, 3 one step (the wheel, a number)
  std::function<void(const char* key, double v, int phase)> onOwn;    // "gain" (dB) | "width" (%): the same phases
  std::function<void(const std::string& ret, bool pre)> onSendPre;
  std::function<void(const std::string& ret)> onSendOff;
  std::function<void(SkPoint at)> onOut, onInput, onNewSend, onArmMenu, onListenMenu;  // their menus, window points
  std::function<void(int mode)> onListen;                             // a tab of the input monitor: 0 off, 1 auto, 2 in
  std::function<void(bool)> onSlim;
  std::function<void(int which)> onCheck;                             // the Master's Mono, Dim, L/R: 0, 1, 2
  // a value's right-click menu: `own` are the entries of the value itself, the dock puts the lane and the modulators before them
  std::function<void(const std::string& pid, std::vector<ui::MenuItem> own, SkPoint at)> onMenu;
  std::function<void(const std::string& pid)> onLane;                 // a click on an automation dot
  std::function<void(const std::string&)> say;                        // one line for the person

  // in
  std::function<bool()> even;                                         // "=" is lit
  std::function<bool()> armed;                                        // the record button is lit
  std::function<int()> listens;                                       // the input monitor: -1 none, 0 off, 1 auto, 2 in
  std::function<bool()> hears;                                        // the input is heard right now: its tab is lit
  std::function<std::string()> input;                                 // "1", "1+2": what an audio track records
  std::function<bool(int which)> checkOn;
  std::function<int(const std::string& pid)> moves;                   // what moves a value: 0 nothing, 1 its lane, 2 a lane that is switched off, 3 a modulator
  std::function<double(const std::string& pid)> knobAt;               // where a send, the Gain or the Width stands now, 0..1 (-1 = as in the song)
  std::function<std::pair<double, double>(double vol, double pan)> autoNow;  // volume and pan at the playhead: their lanes' values, or the two given
  std::function<std::string()> delay;                                 // how late the whole track is, for the tip of its name
  ui::ArrangeScreen* screen = nullptr;                                // where a split pan is moved
  void follow();                                                      // automation moved them: show it (paints only what changed)
  void movesChanged();                                                // a lane or a modulator came or went

  void setSlim(bool on);  // 52 points wide: the level, M and S
  bool slim() const { return fSlim; }
  void setTurnsDown(bool on);          // the track has a compressor or the like: the orange bar shows
  void setLoudness(float lufs, float target, float range);  // the Master
  void setCovered(bool on);            // the Mixer's Blind test: nothing here says which mix is on
  void flush();                        // a value that still waits (the wheel) goes into the song now

  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOver(SkCanvas* c, const ui::Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void wake(double now) override;
  void hoverChanged() override;
  std::string describe() const override { return "track strip " + fName; }

  SkRect rect(Part p) const { return p > None && p < kParts ? fR[p] : SkRect::MakeEmpty(); }
  Part partAt(SkPoint p) const;
  SkRect splitBox() const;  // where a split pan's two brackets stand, inside the stereo picture
  static constexpr float kWide = 198, kSlim = 52, kHigh = 214;

  // shown values
  double vol() const { return fLiveVol >= 0 ? fLiveVol : fNowVol; }
  bool muted() const { return fMute; }
  double pan() const { return fLivePan > -2 ? fLivePan : fNowPan; }
  double trim() const { return fLiveTrim > -99 ? fLiveTrim : fNowTrim; }
  bool gainFront() const { return fFront; }  // the Gain sits before the devices
  double widthPct() const { return fLiveWidth >= 0 ? fLiveWidth : fNowWidth; }
  bool bassOn() const { return fLiveBass >= 0 ? fLiveBass > 0 : fBassMono; }
  double bassHz() const { return fLiveBass > 0 ? fLiveBass : fBassHz; }
  double send(int row) const;
  std::string pidOf(Part p) const;       // a value's id in the song (song/knobs.h), "" = it has none
  int moving(Part p) const { return p == Fader ? fMoves[0] : p == Pan ? fMoves[1] : p == Send0 ? fMoves[2] : p == Send1 ? fMoves[3] : p == Gain ? fMoves[4] : p == Width ? fMoves[5] : 0; }  // as `moves` told
  bool listening() const { return fAuto.on; }  // Auto gain is listening
  const ui::View* field() const { return fField; }  // tests: the line a number or a name is typed in

 private:
  friend class StereoFan;
  struct SendRow { std::string id, name; SkColor color = 0; double level = 0, now = 0, live = -1; bool pre = false; };
  void place();
  int sends() const { return (int)std::min<size_t>(2, fSends.size()); }
  int sendOf(Part p) const { return p == Send0 || p == Pre0 ? 0 : p == Send1 || p == Pre1 ? 1 : -1; }
  bool isValue(Part p) const;
  double valueOf(Part p) const;          // on the hand's scale: 0..1, the width and Gain in their own numbers
  void setValue(Part p, double v, int phase);  // 1 while it moves, 2 let go, 3 one step
  double defaultOf(Part p) const;
  std::string textOf(Part p) const;      // "-3.2", "L20", "120"
  bool take(Part p, const std::string& typed);  // a typed or pasted number
  SkRect numberRect(Part p) const;       // where its number stands: a click there types one
  SkRect dotRect(Part p) const;
  Part dotAt(SkPoint p) const;
  void type(Part p);
  void rename();
  void openField(const std::string& text, SkRect r, std::function<void(const std::string&)> done);
  void menu(Part p, SkPoint at);
  void click(Part p, SkPoint at, uint32_t mods);
  void drag(SkPoint d);
  void setBass(bool on, double hz);
  void autoGain(float l, float r, float average);
  float fSrcDb = -120, fSrcPeak = 0;
  double fSrcAt = -10;
  void drawLevel(SkCanvas* c, const ui::Ctx& x, ui::Lit& lit);
  void drawSend(SkCanvas* c, const ui::Ctx& x, ui::Lit& lit, int row);
  void drawMaster(SkCanvas* c, const ui::Ctx& x, ui::Lit& lit);
  void drawDot(SkCanvas* c, const ui::Ctx& x, Part p);
  bool shows(Part p) const { return !rect(p).isEmpty(); }
  bool hot(Part p) const { return fDrag == p || (fDrag == None && fHot == p); }
  SkPoint windowAt(SkPoint p) const;

  SkRect fR[kParts];
  SkRect fLevel = SkRect::MakeEmpty();   // the two bars
  SkRect fLoudBox = SkRect::MakeEmpty();
  int fIndex = -1;
  std::string fName, fId, fKind, fOut;
  SkColor fColor = 0, fOutColor = 0;
  double fVol = 0.8, fPan = 0, fTrim = 0, fWidth = 100;
  double fNowVol = 0.8, fNowPan = 0, fNowTrim = 0, fNowWidth = 100;  // shown: the lane's value while it is automated, else the song's
  bool fFront = true;
  double fLiveVol = -1, fLivePan = -9, fLiveTrim = -100, fLiveWidth = -1, fLiveBass = -1;  // in the hand (fLiveBass 0 = off)
  bool fMute = false, fSolo = false, fPhase = false, fFxOn = true, fHasFx = false, fBassMono = false, fB = false;
  double fBassHz = 120;
  bool fMaster = false, fSlim = false, fDown = false, fCovered = false, fSplit = false;
  std::vector<SendRow> fSends;           // the first two show: what the track sends to, then the song's other returns
  static constexpr Part kMoving[6] = {Fader, Pan, Send0, Send1, Gain, Width};
  int fMoves[6] = {};                    // what moves them
  void askMoves();
  float fAverage = 0;                    // the last average heard
  std::string fShown;                    // a return picked for the second row, by id
  float fLufs = -120, fTarget = -14, fRange = 0;

  Part fDrag = None, fHot = None;
  int fSide = 0;                         // the Fan's side in the hand: -1 left, 1 right, 0 its number
  bool fMoved = false;
  SkPoint fAt{0, 0}, fGone{0, 0};        // the pointer, and how far the hand went (less with Shift)
  double fStart = 0;
  Part fLate = None;                     // turned by the wheel: written when the wheel rests
  double fLateAt = 0;
  ui::SplitPan fSplitHand;
  ui::SplitPan::Sides fSides;            // as painted last

  struct { bool on = false; double secs = 0, sum = 0, last = -1; float peak = 0; int n = 0; } fAuto;
  int fLamp = -1;                        // how high the level's light stands, in steps
  double fLampAt = -1;
  ui::MeterView* fMeter = nullptr;
  ui::MeterView* fRed = nullptr;
  float fReduction = 0;  // dB, what the bar was last told
  StereoFan* fFan = nullptr;
  ui::View* fField = nullptr;
};

// The stereo picture of the channel panel, seen from where you sit: it opens with the width and turns with the pan. The
// dim wedge is the room the sound may take, orange where that is wider than the recording; the bright shape is the sound as
// it is now, worked out from its two levels and how alike they are, so it costs the engine nothing.
class StereoFan : public ui::View {
 public:
  explicit StereoFan(TrackStrip* s) : fS(s) {}
  void heard(float l, float r, float alike);
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void wake(double now) override;
  bool hitSelf(SkPoint) const override { return false; }  // the panel has the mouse

  struct Place { float at, half, in, l, r; };  // middle, half of its width, the part of that up to 100 %, both ends: -1..1
  static Place place(double pan, double width);
  float radius() const;
  SkPoint foot() const;                       // where the listener sits
  SkPoint spot(float u, float share = 1) const;  // a place -1..1 on the arc, or nearer to the listener
  float loud() const { return fLoud; }        // tests: 0..1
  float spread() const;                       // tests: how wide the shape is now, 0 = one line

 private:
  void step(double t);
  float reach(float u) const;                 // how far the sound goes towards u, 0..1
  TrackStrip* fS;
  float fPend[3] = {0, 0, 1}, fSeen[3] = {0, 0, 1}, fLoud = 0;
  bool fNew = false;
  double fLast = -1;
};

// fader law shared with the Mixer: position 0..1 <-> linear gain 0..2 (+6 dB at the top, 0 dB at 0.707)
float stripFaderPos(double gain);
double stripFaderGain(float pos);

}  // namespace fn::dev
