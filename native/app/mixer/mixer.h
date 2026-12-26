// Fortuan Native (task NUI stage 8): the Mixer. A panel that floats over the arrangement (top under the overview), its
// bottom border drags its height smoothly; strips left to right, the Master pinned on the right.
//
// A strip is ONE view that paints itself (name, effect slots with short names, sends with pre/post, output, the pan
// screen, fader, M/S) and hit-tests its own parts; only its meter and its stereo picture are child views, and those are
// drawn by the window's one meter pass (stage 5), 30 times a second. So a playing frame with the Mixer open redraws the
// meter boxes only; a fader drag redraws one strip. Nothing here owns a timer, loop or canvas (docs/perf/cpu-rules.md).
//
// Ilja's rules kept: the Master shrinks to a fader with the levels inside it when the Mixer is short; the bottom border
// resizes smoothly (the layout follows every pointer move); each strip has its own width (grip on its right edge,
// double-click = back to the Mixer's width, saved as t.mxw); Level meters view (mixer/levels.cpp); settings pop-up; add-effect grid.
// Values move live through the engine's 'params' command while dragging and go into the song on release.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "mixer/impact.h"
#include "arrange/split_pan.h"
#include "include/core/SkPicture.h"
#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "mixer/pic_view.h"
#include "include/core/SkPath.h"
#include "song/engine.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;
class CableLane;
class FocusPane;
class StagePane;
class StagePanel;
class MixerPanel;

struct MixerOpts {
  // The views of the Mixer, chosen on its pill (docs/native-ui/mixer.md, "The Focus view"). kViews is how many the pill
  // offers. The Level meters view (`meters`) is a switch over all of them.
  enum View { kConsole = 0, kFocus = 1, kStage = 2 };
  static constexpr int kViews = 3;
  static const char* viewId(int v);    // as the settings keep it
  static const char* viewName(int v);
  static int viewOf(const std::string& id);
  int view = kConsole;
  // the Stage view: from where one looks at the room (RoomCam::View), how it is turned, how large it is, and whether the
  // first echoes of the picked sound are drawn (mixer/stage.h)
  int stCam = 0;
  float stYaw = 0.62f, stPitch = 0.46f, stZoom = 1;
  bool stEcho = true;
  bool fx = true, sends = false, out = true;  // sections shown in the strips (task WLP4: sends off by default, Settings > Sends)
  bool meters = false;                       // Level meters view: big meters and their numbers, every channel in view (mixer/levels.cpp)
  bool compact = false;                      // narrow strips, per-strip widths ignored
  float stripW = 88;                         // the Mixer's strip width (Narrow 64, Normal 88, Wide 120)
  // The picture over each channel's effects, nine of them (Ilja, 23 Dec 2026). Four tell you something: Tone, Clash, Punch,
  // Ride. Five show the sound: Wave, Spectrum, Spectrogram, EQ curve, Stereoscope. A channel can have its own (song:
  // Track::mxv), chosen with a right-click on the picture. The numbers are kept in the settings (mixer.picture is the
  // number + 1); 2, 4 and 6 were Stereo field, Level meters and Fun, which are gone (picLive says what stands in their place).
  enum Pic { kStereo = 0, kWave = 1, kSgram = 3, kSpec = 5, kEq = 7, kTone = 8, kClash = 9, kPunch = 10, kRide = 11 };
  static constexpr int kPics = 12;
  static constexpr int kPicOrder[9] = {kTone, kClash, kPunch, kRide, kWave, kSpec, kSgram, kEq, kStereo};  // the first four are the first half of the menu
  static int picLive(int p) { return p == 2 ? kStereo : p == 4 || p == 6 || p < 0 || p >= kPics ? kWave : p; }
  int pic = kWave;
  // the stereo picture (PicView::Scope: Dots, Outline, Rays, Cross, Bar, Curve, Over time, By pitch): small in every pan
  // screen, large as the Stereoscope picture. Cross is the standard.
  int scope = 3;
  PicScheme picCol[kPics] = {};              // the colours of each picture (Default: the channel's colour; the stereoscope: blue, red out of phase)
  int waveStyle = 0;                         // 0 filled, 1 outline, 2 both
  bool waveHits = false, waveClip = false, waveCentre = false;             // Wave: a line on every hit, clipping marks, centre line
  bool stGrid = false, stTrail = false, stPhase = false;                   // Stereoscope: more lines, trails, the phase read-out
  // Settings > Mixer (core/app_settings.cpp keeps these and the ones above in step with the settings)
  float masterW = 108;                       // the Master strip's width
  bool number = true;                        // the channel number in front of the name
  bool picture = true, pan = true, buttons = true, scale = true;  // the picture, the pan box, M / S, the dB numbers
  bool loudness = true;                      // LUFS and peak on the Master
  // the calm Mixer's choices (Ilja, 25 Dec 2026)
  // what the levels show: peak and average, only one of them, the slow VU, the broadcast PPM, or peak and average with K-14's mark
  enum Shows { kPeakRms, kPeakOnly, kRmsOnly, kVu, kPpm, kK14, kShowKinds };
  static const char* showsId(int k) { static const char* const n[] = {"both", "peak", "rms", "vu", "ppm", "k14"}; return n[k < 0 || k >= kShowKinds ? 0 : k]; }
  static int showsOf(const std::string& id) { for (int k = 0; k < kShowKinds; ++k) if (id == showsId(k)) return k; return 0; }
  static const char* numbersId(int k) { static const char* const n[] = {"faint", "small", "marks", "three"}; return n[k < 0 || k > 3 ? 0 : k]; }
  static int numbersOf(const std::string& id) { for (int k = 0; k < 4; ++k) if (id == numbersId(k)) return k; return 0; }
  static const char* ghostId(int k) { static const char* const n[] = {"flat", "fading", "colour", "path", "off"}; return n[k < 0 || k > 4 ? 0 : k]; }
  static int ghostOf(const std::string& id) { for (int k = 0; k < 5; ++k) if (id == ghostId(k)) return k; return 0; }
  static const char* panId(int k) { static const char* const n[] = {"auto", "slider", "half", "full", "under", "arc", "bar"}; return n[k < 0 || k > 6 ? 1 : k]; }
  static int panOf(const std::string& id) { for (int k = 0; k < 7; ++k) if (id == panId(k)) return k; return 1; }
  int shows = kPeakRms;
  enum Numbers { kFaint, kSmall, kMarked, kThree };
  int numbers = kFaint;                      // the dB numbers beside a level
  enum Ghost { kGhostFlat, kGhostFading, kGhostColour, kGhostPath, kGhostOff };
  int ghost = kGhostFlat;                    // the trace behind a pan that automation or a modulator moves
  int fader = 7;                             // the fader and meter design (mixer/fader_looks.h; 7 = Column, the standard)
  bool sendPre = false;                      // new sends start before the fader
  bool reduction = true;                     // a thin bar beside the fader: how far the channel's effects turn it down
  bool signs = true;                         // live effect signs: a bar on an effect's tile for what it does right now (mixer.effectSigns)
  bool peak = true;                          // the highest peak of each channel as a small number over its level
  bool value = true;                         // the fader's setting in dB as a number under it
  bool groupBand = false;                    // a second colour band on the channels of a group
  bool notes = false;                        // a line of the channel's note under its name (Ilja: off by default)
  bool clashMarks = true;                    // on every picture: the number of the channel that fights this one
  int panKind = 1;                           // 0 automatic, 1 the line in the pan screen, 2 half dial, 3 full dial, 4 slider under the screen, 5 arc, 6 width bar
  float faderH = 0;                          // the faders' height, 0 = all the room there is (the picture takes the rest)
  bool pinMaster = true;                     // the Master stays in view; off = it scrolls with the channels
  bool sendsOnOpen = false, clipFlash = true;
  bool truePeak = false, target = false, stereo = false;  // more read-outs on the Master
  std::string loudTarget = "spot";           // the id of the loudness target (loudTargets())
  bool cables = false;                       // the lane with the cables under the channels (mixer/cables.h)
  int cableHide = 0;                         // hidden kinds: 1 sends, 2 outputs, 4 sidechains
  bool cableSel = false, cableCurved = false;
  int fall = 0;                              // how fast the levels fall: 0 at once, 1 normal, 2 slow
  bool peakHold = true;                      // a line at the highest level of the last moment
  bool nameLow = false;                      // the name keys at the foot of the channels instead of on top (mixer.names)
  bool impact = false;                       // how much of the processor each channel needs, at its foot (mixer/impact.h, mixer.impact)
  int tileLook = 0;                          // how the effect tiles look (strip::TileLook, mixer.tileLook)
};

// the effect tiles' five looks as the settings name them (mixer.tileLook), in strip::TileLook's order
inline constexpr const char* kTileLookIds[5] = {"tiles", "well", "edge", "picture", "line"};
inline int tileLookOf(const std::string& id) {
  for (int i = 0; i < 5; ++i) if (id == kTileLookIds[i]) return i;
  return 0;
}

// effects the add-effect grid offers (made from the page's tables, mixer/fx_table.inc)
struct FxInfo {
  const char* type;
  const char* name;
  const char* shortName;
  std::vector<std::pair<std::string, double>> defaults;
};
const std::vector<FxInfo>& fxCatalogue();
const FxInfo* fxInfo(const std::string& type);
std::string fxShortName(const std::string& type);  // the mixer's short name (SDL_FX), max 7 characters
std::string fxBrief(const std::string& type);  // the same, "" for a device without one (a plug-in)
std::vector<std::pair<std::string, std::vector<std::string>>> fxCategories();

// fader law: position 0..1 <-> linear gain 0..2 (+6 dB at the top, 0 dB at 0.707)
float faderPos(double gain);
double faderGain(float pos);
std::string dbText(double gain);
// the mixer as it stands: {tracks: {id: {vol, pan, mute, solo, sends, pre, fx: {id: {on, p}}}}, master}; settings false =
// without the effects' settings (p), for the Mixer's history
fm::Value mixCapture(song::Song* S, bool settings = true);
std::unique_ptr<View> makeCompareBar(MixerPanel* p);  // mixer/compare.cpp
std::unique_ptr<View> makeBlindCover(MixerPanel* p);


class MixerStrip : public View {
 public:
  MixerStrip(MixerPanel* p, int track);  // track -1 = the Master
  int track() const { return fTrack; }
  bool master() const { return fTrack < 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;  // ease/cursors.cpp
  std::string hintAt(SkPoint p) const override;              // ease/hints.cpp
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override;
  void wake(double now) override;  // the ghost behind a moving pan has run out
  void knobSpots(std::vector<KnobSpot>& out) const override;
  void place(float h);  // lays out its parts for the strip height h (meters and scope are child views)
  void meter(const song::Meter& m);
  MeterView* meterView() const { return fMeter; }
  MeterView* reductionView() const { return fRed; }  // hidden when nothing on the track turns it down
  // The live effect signs (docs/native-ui/mixer.md, "Live effect signs"): a thin bar along the lower edge of an effect's
  // tile (in an opened channel: under the effect's name), as long as the effect does much right now, in the colour of what
  // it does (strip::signColor). Each is a small level view drawn by the window's one meter pass.
  MeterView* signView(int fx) const;                 // the sign of the effect at that place of the chain, null = it shows none
  MeterView* cutView() const { return fCut && !fCut->hidden() ? fCut : nullptr; }  // the Master: where its Clipper cuts, over the top of the level
  int liveEqs() const { return (int)fLiveEq.size(); }  // its Pro EQs with a band that reacts
  int eqGlyphsDrawn = 0;                             // tests: how often a reacting EQ's small curve was worked out
  int tileRedraws = 0;                               // tests: redraws that reached the effect tiles only (a sign moved)
  HistoryView* historyView() const { return fHist; }
  PicView* picView() const { return fPicView; }
  PicView* panPic() const { return fPanPic; }  // the pan screen's stereo picture when it is not dots (those: panScope)
  bool panPlain() const { return fPanPlain; }  // the pan is a plain line: the large stereoscope is this channel's picture
  float tone(int band) const { return fToneAvg[band]; }  // low, middle, high over the last second, 0..1 (only while a Clash picture shows)
  int picture() const;     // which picture this strip shows (MixerOpts::pic), -1 = none
  SkRect capRect() const;  // the fader cap, local (empty in the Level meters view)
  bool shortMaster() const { return fShortMaster; }
  float stripW() const { return fW; }
  float askedW() const;  // the width it should have now (also while its edge is dragged)
  float lufsM() const { return fLufsM; }

  // part rectangles (local points) for tests
  enum Part { None, Name, Fold, Arm, Pic, FxSlot, FxAdd, Send, SendPre, Out, Pan, Fader, Mute, Solo, Grip,
              // the Master's listening buttons, and its read-outs (the guard, VCA, snapshots, routing, the mono map and the two
              // mixes are in the ⚙ menu; A and B are on the pill)
              Mono, Dim, Swap, GuardReset, Peak, Clip, TruePk, Target,
              Throw,    // a return: hold it to send the selected track into it
              Note,     // the note under the name (Settings > Mixer > Notes)
              Scale,    // the dB numbers beside the level: a click opens the level
              Impact_,  // the performance impact (mixer/impact.cpp): a click lists what in the channel needs how much
              More };   // the opened section's own controls (index: MixerStrip::moreAt)
  struct Hit { Part part = None; int index = -1; };
  Hit hit(SkPoint p) const;
  std::string helpAt(SkPoint p, SkRect* area) const override;  // arrange/tutorial.cpp
  SkRect faderRect() const { return fFader; }
  std::vector<std::pair<std::string, SkRect>> parts() const;  // the parts with a name at the left of the channels
  SkRect panRect() const { return fPan; }
  void placeNow(double& mid, double& wide) const;  // where it sits and how wide it is now, -1..1 and 0..1 (mixer/pan_screen.cpp)
  SkRect fxRect(int i) const;
  SkRect sendRect(int i) const;
  SkRect outRect() const { return fOut; }
  SkRect muteRect() const { return fMute; }
  SkRect soloRect() const { return fSolo; }
  SkRect armRect() const { return fArm; }
  SkRect foldRect() const;
  SkRect nameRect() const { return fName; }
  SkRect throwRect() const { return fThrowR; }
  SkRect gripRect() const;
  SkRect picRect() const { return fPic; }
  SkRect noteRect() const { return fNote; }
  // the performance impact (mixer/impact.cpp); most = the % of a core a full bar stands for
  SkRect impactRect() const { return fImpact; }
  void impactIn(double most);
  struct Shown {
    std::string pct = "\u2013", name;
    float inst = 0, fx = 0;  // where the instrument's and the whole bar end, points
    int heat = 0;
    bool frozen = false, gaps = false;
    bool operator==(const Shown& o) const { return pct == o.pct && name == o.name && inst == o.inst && fx == o.fx && heat == o.heat && frozen == o.frozen && gaps == o.gaps; }
  };
  const Shown& impactShown() const { return fShown; }
  std::string impactHint() const;
  int impactDraws = 0;  // tests: how often its picture changed
  SkRect clashMarkRect() const;                     // the Clash mark at the picture's upper right corner (empty = no picture)
  static void glyph(SkCanvas* c, const std::string& fxType, const SkRect& r, SkColor ink);  // an effect's small picture (console.cpp)
  // ---- an opened channel (mixer/open_strip.cpp). A click on the picture, an effect, a send or the level's numbers opens
  // that section of the channel: it stands 134 points wide and shows the section's larger controls. One channel at a time.
  int openSec() const { return fOpen; }             // MixerPanel::Sec, 0 = this channel is not the opened one
  SkRect moreRect() const { return fMore; }         // the opened section's box (effects, sends), empty = none
  SkRect levelReadsRect() const { return fOpenReads; }  // Peak, Average, Range, Comp beside the level of an opened channel
  struct MoreAt { enum Kind { Nothing, Inst, Head, Dot, Dial, SendDial, SendPre, AddFx, AddSend } kind = Nothing; int index = -1, dial = -1; };
  MoreAt moreAt(SkPoint p) const;
  SkRect headRect(int fx) const;                    // an effect's name row in the opened effects
  // the part of an opened channel's effects box that scrolls when they do not all fit, empty = the channel's effects are not
  // opened; how far it is scrolled, and how far it can be (0 = all of them fit)
  SkRect openListRect() const { return fOpenList; }
  float openScroll() const;
  float openScrollMax() const { return std::max(0.f, fOpenAll - fOpenList.height()); }
  bool scrollOpen(float dy);                        // false = nothing to scroll
  SkRect dialRect(int fx, int k) const;             // its k-th dial (empty: it shows no dials, or has fewer)
  SkRect sendDialRect(int i) const;
  int dialsOf(int fx) const;                        // how many dials that effect shows now (0 = only its name)
  std::string dialId(int fx, int k) const;          // the knob it turns (song/knobs.h)
  SkRect peakRect() const { return fPeak; }
  // Level meters view: the average, the volume (drag it) and, on the Master, the loudness read-outs
  SkRect averageRect() const { return fAvg; }
  SkRect volumeRect() const { return fNum; }
  SkRect readsRect() const { return fReads; }
  float average() const { return fAvgShown; }  // linear
  int readsDrawn = 0;  // tests: how often a number of the levels view was asked to change
  SkRect truePeakRect() const { return fTruePk; }
  SkRect targetRect() const { return fTarget; }
  MeterView* panScope() const { return fPanScope; }
  bool flashing() const { return fFlashT > 0; }
  float truePeak() const { return fTpMax; }  // the highest since its reset (linear)
  SkRect clipRect() const;  // the Master's clip light
  int eqDrawn = 0;  // tests: how often the EQ curve was worked out
  SkRect toolRect(Part p) const;  // the Master's Mono, Dim, L/R and the guard's read-out (empty when it is not shown)

 private:
  friend class MixerPanel;
  const song::Track* trk() const;
  double gain() const;
  void setGain(double g, bool commit);
  void setPan(double p, bool commit);
  void fxMenu(int slot, SkPoint at);
  bool hiddenFxMenu(SkPoint at);
  void outMenu();  // under its output
  bool slim() const;                          // the Focus view: a channel is one row (mixer/row.cpp)
  void placeRow();
  void paintRow(SkCanvas* c, const Ctx& x, class Lit& lit);
  void paintRowOver(SkCanvas* c, const Ctx& x);
  float along(SkPoint p) const { return slim() ? -p.x() : p.y(); }  // along the fader: less = louder
  float faderLong() const { return std::max(1.f, slim() ? fFader.width() : fFader.height()); }
  void paintOut(SkCanvas* c, const Ctx& x);   // where it goes: the target's dot, its name, an arrow
  std::vector<SkRect> fChips;                 // a row's effects
  SkRect fFold = SkRect::MakeEmpty();         // a group's arrow at the left of its row
  const MixerOpts& opt() const;               // what this channel shows: the Mixer's options, or the slim ones
  void faderMenu(SkPoint at);  // the fader and meter designs
  // the Level meters view (mixer/levels.cpp)
  // the Console view (mixer/console.cpp): the look Ilja picked on 23 Dec 2026
  void placeConsole();
  void paintConsole(SkCanvas* c, const Ctx& x, class Lit& lit);
  void paintConsoleOver(SkCanvas* c, const Ctx& x);
  void paintKey(SkCanvas* c, const Ctx& x, bool selected);
  SkRect columnRect() const { return fCol; }  // the level's well (tests)
  bool selected() const;                      // the channel is one of the selected tracks (the Master: it is the selected one)
  SkRect fCol{0, 0, 0, 0};
  SkRect fFxBlock{0, 0, 0, 0}, fLevelBlock{0, 0, 0, 0};  // the two faint greys behind the effects and the level
  float fMid = 0;                             // the middle of the level's bars
  struct ColumnInks columnInks(const Ctx& x) const;
  bool fOnGrip = false;                       // the pointer is on the edge that sets the width
  // the pan's ghost: where the pan was in the last moments, while automation or a modulator moves it
  struct PanAt { double t; float pan; };
  std::vector<PanAt> fPanWas;
  bool fPanMoves = false;
  float fPanSeen = -9, fPanLo = 1, fPanHi = -1;
  void panStep();
  void paintGhost(SkCanvas* c, const Ctx& x, const SkRect& box, float pan) const;
  double panShown() const;                    // the pan as it is now, automation and modulators too
  // the pan's box dragged up or down: how wide the sound is (its left and right channel's places, arrange/split_pan.h)
  int fPanAxis = 0;                           // 0 not known yet, 1 sideways = the pan, 2 up and down = the width
  float fWide0 = 1, fWideMid = 0, fDownY = 0;
  double fLiveWide = -1;
  double wideNow() const;                     // 0..1
  void setWide(double w, bool commit);
  SkRect fImpact{0, 0, 0, 0};
  Shown fShown;
  void paintImpact(SkCanvas* c, const Ctx& x);
  SkRect fNote{0, 0, 0, 0};
  // the opened channel
  int fOpen = 0;
  SkRect fMore{0, 0, 0, 0}, fOpenReads{0, 0, 0, 0};
  struct OpenFx { SkRect head; std::vector<SkRect> dials; std::vector<std::string> pids, names; };
  std::vector<OpenFx> fOpenFx;
  SkRect fOpenInst{0, 0, 0, 0}, fOpenAdd{0, 0, 0, 0};
  std::vector<SkRect> fOpenSends;                   // a row per return: its dial, its name and amount, before / after
  SkRect fOpenList{0, 0, 0, 0};                     // where the instrument and the effects' rows show: the box without + effect
  float fOpenAll = 0, fOpenBoxMax = 1e6f;           // how high all of them are; how high the box may be
  float fOpenY = 0;
  int fOpenDialed = 0;                              // as last laid out, for a scroll
  bool openShows(const SkRect& r) const { return r.top() >= fOpenList.top() - 0.5f && r.bottom() <= fOpenList.bottom() + 0.5f; }  // a whole row in view
  void gatherOpen();                                // the knobs each effect shows as dials
  float layOpenFx(float y, int dialed, bool apply);  // apply false: the height with every row, true: its bottom, no higher than fOpenBoxMax
  float openFxHeight(int dialed);                   // the effects' box with that many effects showing dials
  float openSendsHeight(int rows) const;
  float placeOpen(float y, int n);                  // lays the opened section's box out from y (n: effects with dials, or sends); its bottom
  void dialMove(const PointerEvent& e, SkPoint p);
  void dialUp();
  void paintOpen(SkCanvas* c, const Ctx& x, class Lit& lit);
  void paintOpenReads(SkCanvas* c, const Ctx& x);
  void openReads(const song::Meter& m);             // four times a second
  bool moreDown(const PointerEvent& e, SkPoint p);
  void drawDial(SkCanvas* c, const Ctx& x, const SkRect& cell, float size, double n, const std::string& label, SkColor col, bool held) const;
  std::string fDialPid;                             // the effect dial in the hand
  int fDialFx = -1, fDialK = -1;
  double fDialN = 0;
  bool fSendDial = false;                           // the send in the hand is taken by its dial (it turns up and down)
  bool fSendName = false;                           // pressed on a send's name: a click opens the sends, a drag sets the amount
  Part fDownPart = None;                            // what the press that may open a section was on
  double fOpenT = -9, fOpenMT = -1, fOpenPow = 0;
  float fOpenPk = -99, fOpenAvg = -99, fOpenRange = 0, fOpenComp = 0, fOpenHi = -99, fOpenLo = 99;  // as shown (dB)
  float fNeedle = 0, fShare[2] = {1, 1};               // VU and PPM: where the level stands, and each side's share of it
  double fColPow = 0, fColT = -1;             // the column's average: the power lately, and when it was last fed
  float fCapW = 0;                            // the cap line's width
  bool fHair = false;                         // a hairline at its right edge: the next channel is in the same group
  void placeLevels();
  void paintLevels(SkCanvas* c, const Ctx& x, class Lit& lit);
  void paintLevelsOver(SkCanvas* c, const Ctx& x);
  void levelNumbers(const song::Meter& m);  // the numbers follow four times a second, so they can be read
  void paintName(SkCanvas* c, const Ctx& x, const std::string& name, float nx, float room, SkColor ink);
  SkRect readRow(int i) const;              // a row of the Master's read-outs, empty = no room for it
  enum Read { ReadSong, ReadRange, ReadTrue, ReadTarget, ReadStereo, kReads };
  SkRect fAvg{0, 0, 0, 0}, fReads{0, 0, 0, 0};
  double fAvgPow = 0, fAvgT = -1, fNumT = -9;
  float fAvgShown = 0, fLufsI = -70, fLra = 0;
  const struct FaderLook* look() const;  // null = Flat bars, drawn by the strip itself
  MixerPanel* fP;
  int fTrack;
  float fW = 88, fH = 300;
  bool fShortMaster = false;
  // parts
  SkRect fThrowR{0, 0, 0, 0};
  SkRect fName, fFxArea, fSendArea, fOut, fPan, fFader, fMute, fSolo, fArm, fLoud, fPic, fPeak, fNum, fTruePk, fTarget, fStereo;
  float fTpMax = 0;
  double fFlashT = 0;       // since when it flashes red (it clipped), 0 = not
  float fPanPk = 0;         // the pan box's stereoscope: the recent peak it is scaled to
  float fBal = -9;          // where the sound really sits, -1..1 (-9 = silence)
  int panKind() const;
  SkRect panScreen() const;  // the part of the pan's box with the stereo picture, empty = this kind has none
  void paintPanGround(SkCanvas* c, const Ctx& x);
  void wideDown(float y);
  void paintPan(SkCanvas* c, const Ctx& x);
  void targetMenu();
  SkRect fMonoR{0, 0, 0, 0}, fDimR{0, 0, 0, 0}, fSwapR{0, 0, 0, 0};  // the Master's listening buttons
  SkRect fGuardRst{0, 0, 0, 0};  // while the headroom guard is on: how far it turned the Master down; a click puts it back
  int fFxRows = 0, fSendRows = 0, fInstRow = 0;  // fInstRow 1 = the instrument chip is the first row of the inserts
  SkRect fLevels{0, 0, 0, 0};                     // where a design draws the two levels
  std::string fInst;                              // the instrument's type (chip), "" = none
  MeterView *fMeter = nullptr, *fPanScope = nullptr, *fRed = nullptr;
  std::vector<MeterView*> fSigns;            // the live signs: as many as were ever needed at once, the spare ones hidden
  std::vector<int> fSignFx;                  // the effect each stands for (its place in the chain), -1 = spare
  MeterView* fCut = nullptr;                 // the Master's Clipper over the level
  int fCutFx = -1;
  float fCutTop = 1;                         // the Clipper's ceiling times its output, linear
  float fCutAt = -1;                         // where its line stands on the level, 0..1 of the height
  // a Pro EQ with a band that reacts: its bands, and how far they moved when its small curve and the EQ picture were last drawn
  struct LiveEq { int fx = -1; std::string id; std::vector<dev::Band> bands; std::vector<float> shown; };
  std::vector<LiveEq> fLiveEq;
  void placeSigns();
  void signsIn();                            // the signs take the screen's new values
  const LiveEq* liveEq(int fx) const { for (const LiveEq& q : fLiveEq) if (q.fx == fx) return &q; return nullptr; }
  void paintTiles(SkCanvas* c, const Ctx& x, SkColor col);
  void drawLiveEq(SkCanvas* c, const SkRect& r, const LiveEq& q, bool on);  // its small curve, where the other effects have their kind's picture
  HistoryView* fHist = nullptr;
  PicView *fPicView = nullptr, *fPanPic = nullptr;
  bool fPanPlain = false;
  float fToneAvg[3] = {0, 0, 0};
  double fToneT = -1;
  int fRival = -1, fRivalAt = -1;            // Clash: the channel that fights this one, and in which band (-1 = none)
  float fHitAvg = 0;                         // the wave's hits: the level lately, columns since the last hit
  int fHitGap = 0;
  bool fEqOn = false;
  void drawEq(SkCanvas* c, const Ctx& x);
  sk_sp<SkPicture> fEqPic;   // the EQ curve, drawn again only when the track's effects, the size or the theme change
  fm::Value fEqOf;
  SkRect fEqRect = SkRect::MakeEmpty();
  std::string fEqTheme;
  uint32_t fEqCol = 0;
  // drags
  Part fDrag = None;
  int fDragIndex = -1;
  SplitPan fSplit;  // a split pan in the hand (arrange/split_pan.h)
  float fGrab = 0, fStartV = 0;
  double fLiveGain = -1, fLivePan = -9, fLiveSend = -1;
  std::string fSendOf;  // the return fLiveSend goes to while the send of another selected channel is in the hand
  double sendShown(int index, const std::string& ret) const;
  bool fTouching = false;
  // Touch / Latch (stage 7b): while the transport records automation, or the lane has automation, a fader or pan
  // move goes through ArrangeScreen::touchParam (it writes the lane, or turns it off, and the value); true = it did
  bool touch(const char* key, double laneV, bool commit);
  float fLiveW = 0;
  float fL = 0, fR = 0;  // the last levels (linear), for the fall after a stop
  float fCorr = 0, fTp = 0, fLufsM = -70, fLufsS = -70;
  SkPoint fDownAt{0, 0};
  bool fScrolling = false;
  // the mouse wheel over a control: one undo step per turn of the wheel, and the value it stands at (not rounded)
  void wheel(Hit h, float by);
  Hit fWheelOn;
  double fWheelT = -9, fWheelV = 0;
  bool fCabling = false;  // the press became a drag (a cable, an effect, or the strips themselves)
  bool fSoftNum = false;  // the press is on the volume's number: a click types it
  void typeGain();
  bool fSoft = false;     // a slim channel: the press on the level is not a drag yet, and may stay a click that selects
  bool fWasOnly = false;  // the press was on the name of the only selected channel: letting go deselects it
};

class MixerPanel : public View {
 public:
  explicit MixerPanel(ArrangeScreen* s);
  ArrangeScreen* screen() const { return fS; }
  song::Song* song() const;
  song::Engine& engine();

  // the pictures: their names in the song (the old app's) and the menu of a right-click on one (track -1 = the Master)
  static const char* picId(int pic);
  static int picOf(const std::string& id);  // -1 = not a picture
  static const char* picName(int pic);
  static const char* picTip(int pic);
  // the picture menu, in two halves (mixer/pic_menu.cpp): the four that tell you something, the five that show the sound.
  // track -1 = the Master, -2 = every channel (the pill's Picture button)
  View* openPictures(int track, SkPoint at);
  void picMenu(int track, SkPoint at) { openPictures(track, at); }
  void choosePicture(int track, int pic);   // pic -1 = none (every channel), or like the Mixer again (one channel)
  int pictureOf(int track) const;           // what that menu shows as chosen (-1 = none)
  std::vector<MenuItem> picItems(int track, bool all);  // the same as a plain list, with the colours and looks; all = for every channel
  std::vector<MenuItem> picLookItems(int track, bool all);  // only what stands under the pictures: colours, look, stereo picture, own pictures
  void menuLook(SkCanvas* c, SkPoint at, const std::string& look) const;
  std::vector<MenuItem> scopeItems();       // the eight stereo pictures, each with its small picture, a tick on the one in use
  bool clashShown() const;                  // a channel shows the Clash picture: every channel measures its three bands
  bool clashMarked() const;                 // Clash marks are on and a channel shows a picture: the same measuring
  bool clashLive = false;                   // one of the two, kept by placeAll (the meters ask it for every channel)
  void songChanged();         // the track list may have changed: strips again (only values while a strip is held)
  bool holdStrips = false;
  void reductionsIn();        // the gain reduction bars take the screen's new values
  void valuesChanged();       // a value changed (mute, solo, vol...) outside the Mixer: redraw the strips
  void open(bool on);
  void setPanelHeight(float h);
  float panelHeight() const { return fHeight; }  // without the tab, which stands on top of it
  SkPath outline(float inset) const;             // the window and its tab in one shape
  // task MFL: the Mixer floats over the arrangement like the web Mixer: moved by its tab (top right), resized by its
  // bottom and right edges and the corner; place = top-left inside the arrangement screen
  SkSize room() const;  // what it may fill: the arrangement screen and what the devices cover below it, down to the transport bar
  void moveTo(float x, float y);
  void setPlace(float x, float y, float w, float h);  // a saved place (w 0 = as wide as its channels, or as the arrangement allows)
  std::function<void(float x, float y, float w, float h)> onPlace;  // after a move or resize: AppCore saves it
  float savedWidth() const { return fW; }
  void setPanelWidth(float w);
  SkPoint place() const { return {fX, fY}; }
  float panelWidth() const;
  SkRect floatRect() const;   // the window with its tab, window points; right after a change too, before the next layout
  float fullWidth() const;    // every channel and the Master: the window is never wider
  void fitWidth();            // a channel's width changed: the window follows
  SkRect tabRect() const;     // the tab (local), the only place that moves the window
  SkRect rightGrip() const;   // the right edge (local)
  int moves = 0;
  void optsChanged();         // after MixerOpts changed: widths and parts again
  MixerOpts opts;
  std::function<void(const MixerOpts&)> onOpts;  // AppCore keeps them in the settings
  std::function<void(const std::string&)> runCmd;  // AppCore: runs a registry command (the Master's Fit to headroom)
  std::function<std::vector<ui::MenuItem>(int track, const std::string& fxId)> modeItems;  // AppCore: a merged device's modes
  std::function<void(int track, const std::string& fxId)> goDevice;  // AppCore: shows a track's devices, at one of them
  std::function<void(const std::string& trackId, const std::string& fxId)> openDuck;  // AppCore: a Ducker's sidechain window
  // the Master's checks (AppCore: they change what is heard, never the song or the export)
  std::function<bool(MixerStrip::Part)> checkOn;
  std::function<void(MixerStrip::Part)> toggleCheck;
  // the performance impact of the channels (mixer/impact.cpp)
  ui::Impact impact;
  std::function<void(int track, bool on)> freeze;  // AppCore: freezes or unfreezes a track (its command asks and tells)
  void impactStep(bool hurry = false);             // the app calls it with every frame; it reads twice a second, and only while it is shown
  void impactShow();
  std::vector<int> impactOf(int track) const;      // the tracks a channel stands for: a folded group shows what is in it
  double impactPct(int track) const;
  std::vector<MenuItem> heaviestItems(int most);   // rows: the tracks that need the most (also in the menu of the CPU read-out)
  void impactMenu(int track, SkPoint at);          // track -1 = the Master
  int wellRows() const { return fWellRows; }       // inserts rows every strip shows, so the outputs line up

  // meters from the engine (30 a second, the arrangement's gate); idle = not playing, levels fall
  void metersIn(const std::vector<std::pair<std::string, song::Meter>>& m);
  void clashStep();           // four times a second while a Clash picture shows: who fights whom
  int rivalOf(int track) const;  // tests: the channel that fights this one (-1 = none)
  bool metersIdle(float k = 0.6f);  // true while something still falls; k = what is left of a level (1 = the engine told it just now)

  // live values to the engine while a control moves (no new scene)
  void live(const std::string& node, const char* k, double v, const std::string& from = {});
  void commit(bool reload);   // a change went into the song: headers redraw, the engine reloads when needed
  float stripWidth(int track) const;
  int levelsNameRows() const;  // Level meters view: rows for the names under the numbers, when the channels are thin
  void showStrips(int first, int last);  // scrolls until these tracks' strips are in view (the first one wins)

  // the add-effect grid for a track (-1 = the Master); at = where it opens
  void openAddEffect(int track, SkPoint at);
  std::function<void(int track)> browsePlugins;  // the grid's VST3 tile: the browser with the plug-ins, for that track
  // A/B on the Master: two mixes (volume, pan, mute, solo) to flip between; the one you leave keeps its settings
  // Selecting (Ilja, 23 Dec 2026): the Mixer's selection is the arrangement's track selection. A click on a name selects
  // that channel alone, Shift adds or removes one, a click on the only selected channel deselects it.
  bool isSelected(int track) const;
  void selectOnly(int track);
  void selectToggle(int track);
  void selectNone();
  // Two or more selected channels move their faders together, by the same share (the same dB), their pans and sends by the same way
  std::vector<int> linkedTo(int track) const;         // the other selected channels when `track` is one of several
  void linkStart(int track, const std::string& key = "vol");  // "vol", "pan" or a return's id (the send to it): held on this channel, -1 = nothing goes along
  void linkMove(int track, double to, bool commit, bool all = false);  // the held one stands at `to` now; all = the others go there too
  int linked() const;                                  // how many channels move together now (0 = none)
  std::vector<int> passed(int track, int part, SkPoint at) const;  // Mute, Solo or record held on `track`, the pointer at x of the window
  // The two mixes are in the song (S.mxab {cur, other, names}): the one that is on is the song's own mixer, the other one
  // is kept beside it, so a saved song opens with both. A switch is one undo step. (mixer/compare.cpp)
  int mixAB() const;       // 0 = A, 1 = B
  void switchMix(int to);  // at once
  void pickMix(int pos);   // the pill's two buttons: A and B, or 1 and 2 in a blind test; waits for the bar line when asked to
  void copyMix();          // the mix that is on, into the other slot
  int mixDiffer() const;   // how many channels (the Master is one) stand differently in the two mixes
  std::string mixName(int k) const;
  void setMixName(int k, const std::string& name);  // "" = Mix A / Mix B again
  float mixLufs(int k) const;                       // its loudness as measured while it played (-99 = not heard yet)
  // the compare bar under the pill, opened by the square arrow
  bool compareOpen() const { return fCmpOpen; }
  void setCompare(bool open);
  View* compareBar() const { return fCmpBar; }
  SkRect compareRect(const char* part) const;      // tests: "a", "b", "copy", "match", "blind", "bar", "keep", "differ" (window points)
  std::string compareText() const;                  // what stands at the bar's left end ("6 channels differ between A and B")
  bool matchOn() const { return fMatch; }           // Match loudness: the louder mix is turned down while listening, never in the song
  void setMatch(bool on);
  float matchDb() const;                            // how far the mix that is on is turned down now (0 or less)
  bool matchCan() const { return fMatchCan; }
  std::function<void(bool)> onBlind;                // AppCore: the Blind test went on or off (the strip beside the devices covers itself)
  std::function<void()> onRecall;                   // AppCore: a whole mix was put back (a switch, a line of the history): the strip beside the devices reads its track again
  std::function<bool()> sendListen;                 // AppCore: tells the engine's listening stage (it reads matchDb()); false = it may not turn down
  View* blindCover() const { return fBlindView; }   // what stands in the channels' place meanwhile
  bool blind() const { return fBlind; }             // Blind test: the two buttons are 1 and 2 in an order nobody knows, the channels are covered
  void setBlind(bool on);
  int blindMix(int pos) const { return fBlindSwap ? 1 - pos : pos; }  // tests: the mix behind button 1 or 2
  bool onBar() const { return fOnBar; }             // Switch on the bar: a switch waits for the next bar line while the song plays
  void setOnBar(bool on);
  int mixWaiting() const { return fWaitMix; }       // the mix that comes at the next bar line, -1 = none
  void keepVersion(const std::string& name);        // the mix that is on becomes a snapshot ("" = its own name)
  void askVersion();                                // asks for the name first
  void mixLoudnessIn(float lufsS, bool playing);    // from the Master's meter
  // Ref: the reference song instead of the mix, at the same loudness (rest/references.cpp)
  bool refShown() const { return fRefShown; }       // the reference sounds: the channels step back, the Master's key names it
  std::function<std::string()> refName;             // AppCore: the reference compared to
  void refChanged();                                // looks whether the reference sounds now
  // the Mixer's own history: every move made on the mixer, newest first; a click on a line goes back to it
  struct Step { std::string text; fm::Value mix; std::string key; double at = 0; };  // key: the one control it moved ("" = several)
  const std::vector<Step>& history() const { return fHist; }
  int historyAt() const { return fHistAt; }         // the step the mixer stands at
  void historyGo(int i);                            // one undo step
  View* openHistory(SkPoint at);
  void noteStep(const char* what = nullptr, bool outside = false);  // outside: an undo, or a move made somewhere else        // after a change: a new line when the mix differs from the last one
  // notes on channels (Settings > Mixer > Notes, off by default): t.note in the song
  void editNote(int track, const SkPoint* at = nullptr);  // at = where the line opens (window points), null = under the channel's note
  View* notePop() const;                            // while one is being written
  // ---- the views (mixer/focus.cpp)
  int view() const { return opts.meters ? -1 : opts.view; }  // -1 = the Level meters view
  void setView(int v);
  bool focusView() const { return view() == MixerOpts::kFocus; }
  FocusPane* focusPane() const { return fPane; }             // the large panel; hidden in the other views
  static constexpr float kRowH = 24;                         // a channel's row in the Focus view
  static constexpr float kRowHead = 20, kRowGap = 6;         // the names over the columns; the room over the panel
  static constexpr float kRowRest = 15 + 6 - kRowHead - kRowGap;  // the rows and the panel together: the channels' height in the Console and this
  void paintRowHead(SkCanvas* c, const Ctx& x) const;
  void clampScroll();         // never scrolled past the last channel
  void rowInSight(int track);
  float focusHeight(float bodyH) const;                      // the panel under the rows
  View* viewButton(int v) const { return v >= 0 && v < MixerOpts::kViews ? (View*)fViewBtn[v] : nullptr; }
  void effectMenu(int track, int slot, SkPoint at);          // the menus a channel has, opened from the panel (window points)
  void outputMenu(int track, SkPoint at);
  std::vector<MenuItem> outputItems(int track);
  void sendMenu(int track, const std::string& ret, SkPoint at);
  // ---- the Stage view (mixer/stage.h, docs/native-ui/mixer.md)
  bool stageView() const { return view() == MixerOpts::kStage; }
  bool wideView() const { return focusView() || stageView(); }  // one large panel fills what the channels leave: any width goes
  View* oneViewButton() const { return (View*)fOneView; }  // in a narrow Mixer: the view that is on, a click offers the three
  StagePane* stagePane() const { return fStage; }
  StagePanel* stagePanel() const { return fSide; }
  int takeShown() { return std::exchange(fShowTrack, -1); }  // the channel to scroll to after another view was chosen
  int pickedSound() const;                                   // the channel beside the room: the selected one, else the last one (-1 = none)
  void stageFacts();                                         // the panel beside the room shows what changed in it
  double gainNow(int track) const;                           // a channel's volume and pan as its strip shows them, in the hand too
  double panNow(int track) const;
  void showLive(int track, double gain, double pan);         // a drag in the room: what its strip shows meanwhile (-1 and -9: the song's again)
  float levelNow(int track) const;                           // its level (linear)
  void playheadMoved();                                      // the arrangement's playhead stands somewhere else
  // "Fader moves it": while Space is on, a channel's volume moves its place nearer or further away and its pan turns it round
  // the listener, in the undo step of the fader. to: gain and pan (-9 = not this one); how: 0 = heard only, 1 = into the song
  // while the hand still moves, 2 = into the song, done
  void alongBegin(int track);
  void along(int track, double gain, double pan, int how);
  void alongEnd(int track);
  bool alongAt(int track, double& x, double& y) const;       // where it is meanwhile (metres from the ears)
  void clashCheck();                                         // the picture in the panel changed: who measures, who fights whom
  // one opened channel: its section shows more (mixer/open_strip.cpp)
  enum Sec { kSecNone = 0, kSecPic, kSecFx, kSecSends, kSecLevel };
  void openSection(int track, int sec, int fx = -1);  // the same again, or sec 0, closes it; fx = the effect that was clicked
  int openTrack() const { return view() == MixerOpts::kConsole || stageView() ? fOpenAt : -1; }  // -1 = none
  int openSec() const { return openTrack() < 0 ? 0 : fOpenSec; }
  int openFx() const { return fOpenFxAt; }
  float openScroll = 0;        // the opened effects' box: how far it is scrolled (one channel is open at a time)
  bool openReveal = false;     // the effect that was clicked is brought into view with the next layout
  bool openedJustNow() const { return window() && now() - fOpenedT < 0.6; }  // by the click before this one
  void openLater(int track, int sec, int fx = -1);  // from a click on a channel: after the click, because the widths change
  std::string rivalName(int track) const;           // how a Clash picture and a Clash mark name a channel: its number, or the start of its name
  std::vector<MenuItem> newReturnItems(int track);  // "New reverb return, send this track" and the same with a delay
  // your own channel presets: a channel's effects, sends and pan, put onto another one (core/track_presets.cpp)
  struct ChannelPresets {
    std::function<std::vector<std::string>()> names;
    std::function<void(const std::string& name)> apply, remove;  // apply: onto the selected channels, one undo step
    std::function<void()> save;                                  // asks for a name
  };
  ChannelPresets presets;
  void openSettings(SkPoint at);  // the ⚙ menu (mixer_menu.cpp): beside the Mixer it stays open while one works here
  bool settingsOpen() const;
  void closeSettings();
  void settingsFollow();          // an option, the place or the size changed: the open menu shows it and steps aside
  // a group's channels behind one box: tracks first..last, from / seen = the first and last one that shows (-1 = none)
  struct GroupRun { int group, first, last, from, seen; };
  const std::vector<GroupRun>& groupRuns() const { return fRuns; }
  SkRect groupBox(int run) const;  // in the strips area, before its scrolling
  void startGroupWidth(int run);   // the box's right edge resizes all its channels together
  void dragGroupWidth(float dx);
  void endGroupWidth();
  void resetGroupWidth(int run);
  // the tab's speaker button: the volume of the output the sound plays through (AppCore: core/sound_page.cpp)
  struct OutputInfo { std::string name; float volume = 1; bool own = false, bluetooth = false; };  // own = Fortuan's level before the device: a fixed or a Bluetooth one
  std::function<OutputInfo()> output;
  std::function<void(float)> setOutput;
  std::function<void()> askOutput;  // look at the device again; outputChanged() follows
  void openVolume();
  void outputChanged();
  View* volumeSlider() const;       // while it is open
  View* showButton() const { return (View*)fShowBtn; }  // the title's Show menu
  std::vector<MenuItem> showItems();
  bool masterStands() const { return fMaster && fPinned && !fMaster->hidden(); }
  static constexpr float kNamesW = 20;                  // the parts' names left of the channels
  float namesW() const;
  float sides() const;                                  // both edges, and the names
  // A press outside closes the history or the volume without the Mixer hearing of it; the next window may get the same
  // address, so hasLayer() alone would take it for them.
  void popGone(const View* v) { if (fHistPop == v) fHistPop = nullptr; if (fVol == v) fVol = nullptr; }
  View* compareButton() const { return (View*)fCmpBtn; }    // the square arrow that opens the compare bar
  View* refButton() const { return (View*)fRefBtn; }
  View* mixButton(int k) const { return (View*)fMixBtn[k]; }  // A and B on the pill
  View* linkedMark() const { return (View*)fLinkBtn; }      // "2 linked" on the pill, hidden with fewer than two
  void paintMasterPanel(SkCanvas* c, float left, const SkPath& win) const;
  void paintMasterBox(SkCanvas* c, const SkRect& r) const;  // the Master's own thin outline, around its frame r
  void resetWidths();             // strips made wider or narrower by hand follow the Mixer again
  std::vector<MenuItem> faderItems();  // the fader and meter designs, a tick on the one in use
  bool audible(int track) const;

  void paint(SkCanvas* c, const Ctx& x) override;
  Cursor cursorAt(SkPoint p, uint32_t) const override { return fResizing || resizeGrip().makeOutset(0, 2).contains(p.x(), p.y()) ? Cursor::SizeV : Cursor::None; }
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void covers(std::vector<SkRRect>& out) const override;  // the outline: a playhead goes on down to the window beside the tab
  bool hitSelf(SkPoint p) const override;  // not beside the tab: the arrangement shows and works there

  // tests
  const std::vector<MixerStrip*>& strips() const { return fStrips; }
  MixerStrip* master() const { return fMaster; }
  View* stripsArea() const { return fArea; }
  void focusStrip(int track);  // scrolls to the track's channel and lights it up for a moment (-1 = Master)
  SkRect stripRect(int track) const;  // where this channel is, window points (-1 = Master; empty = none)
  bool glassOn() const;  // Settings > Look > Theme > Glass windows
  bool focused(int track) const { return fFocusOn && track == fFocus; }
  void wake(double now) override;
  SkRect resizeGrip() const;

  // ---- part 2: cables, VCA faders, snapshots, routing map, headroom guard (mixer_tools.cpp)
  // a cable dragged from a strip's output: onto a group or return = its output goes there; with Alt = a send to a return
  void cableMove(int fromTrack, SkPoint win);
  void cableEnd(int fromTrack, SkPoint win, bool send);
  MixerStrip* stripAt(SkPoint win) const;
  int trackUnder(SkPoint win) const;  // the same as a track: -1 = the Master, -2 = no strip there
  // an effect dragged by its row: a line shows where it lands; Alt or Shift = a copy
  void fxDragMove(int fromTrack, int slot, SkPoint win, bool copy);
  void fxDragEnd(int fromTrack, int slot, SkPoint win, bool copy);
  bool fxDragging() const { return fDropOn; }
  void foldLater(int track);
  void scrollStrips(float dx);  // the row of strips follows a drag on empty space
  View* openVca();
  View* openSnapshots();
  void stripMoved(int track);                  // its fader or pan glides between two sections' mixes (-1 = the Master)
  View* openRouting();
  void setGuard(bool on);
  void resetGuard();
  bool guardOn() const;
  float guardDb() const { return fGuardG; }
  void guardStep(const song::Meter& master);  // from the meters: turns the master down slowly near the red
  void guardStopped();                         // playing stopped: the turn-down goes into the song
  void masterLive();                           // the master's level (fader + guard) to the engine
  void paintOver(SkCanvas* c, const Ctx& x) override;
  void setCables(bool on);                     // the lane with the cables; the Mixer grows so the channels keep their size
  CableLane* cableLane() const { return fLane; }
  float channelsHeight() const { return fBodyH; }  // without the lane with the cables
  void dragCable(SkPoint fromWin, SkPoint toWin, SkColor col);  // the cable in the hand (window points), col 0 = none
  void markStrips(int a, int b, SkColor col);  // an outline around two channels (-1 = Master, -2 = none)
  // the highest level of each channel (linear) until it is reset by a click; "@master" = the Master
  float peakOf(const std::string& id) const { auto i = fPeaks.find(id); return i == fPeaks.end() ? 0 : i->second; }
  bool notePeak(const std::string& id, float v);  // true = its number changed
  void resetPeak(const std::string& id);          // "" = all
  int cablesMade = 0;
  int resizes = 0, rebuilds = 0;
  View* lastLayer = nullptr;

 private:
  friend class MixerStrip;
  FocusPane* fPane = nullptr;
  StagePane* fStage = nullptr;
  StagePanel* fSide = nullptr;
  std::string fSoundId;                      // the channel beside the room
  bool fStripThere = true;                   // it has room there
  float fStageW = 0;
  bool fImpactOn = false;
  int fShowTrack = -1;                       // a channel to scroll to, once it is laid out
  struct Along { int track; double x, y, z, k, x1, y1; bool vol, pan, stop; };  // k: distance times volume, which stays the same
  std::vector<Along> fAlong;
  void placeStage(float bodyH);
  void showChannels();                       // which channels show in this view
  float sideWidth() const;
  Button* fViewBtn[MixerOpts::kViews] = {};
  Button* fOneView = nullptr;  // stands in for the three in a narrow Mixer
  MixerOpts fSlim;                           // opts as the slim channels show them (slimOpts)
  void slimOpts();
  float focusWidth() const;                  // the panel's width, 0 = it is not shown
  // compare (mixer/compare.cpp)
  bool fCmpOpen = false, fMatch = true, fBlind = false, fBlindSwap = false, fOnBar = false;
  View *fCmpBar = nullptr, *fBlindView = nullptr, *fTextPop = nullptr;
  int fWaitMix = -1, fMixSeen = 0, fDifferSeen = -1;
  double fWaitBeat = 0, fWaitLast = 0;
  song::Song* fHistSong = nullptr;
  double fMixPow[2] = {0, 0}, fMixW[2] = {0, 0};  // each mix's loudness while it played: power, and how many seconds of it were heard (up to ten)
  // The loudness of the mix that is not on belongs to what that mix holds. A copy writes it anew and an undo or a redo of
  // the copy puts another one there: mixHeardLook gives each its own loudness back (or none), and a new song starts with none.
  struct MixHeard { fm::Value of; double pow = 0, w = 0; };
  std::vector<MixHeard> fMixKept;     // what the other mix held before and after the last copies, with its loudness
  fm::Value fMixOtherOf;              // the other mix as last seen
  int fMixCurOf = 0;
  const void* fMixSong = nullptr;
  void mixHeardLook();
  double fMixSince = -1, fMixT = -9;
  bool fMatchCan = true;                     // false: nothing may stand between the Master and the converter (Settings > Audio, bit perfect)
  float fMatchDb = 0;
  void doSwitch(int to);
  void compareChanged();                     // the bar and the pill's buttons show the new state
  Button *fShowBtn = nullptr, *fCmpBtn = nullptr, *fRefBtn = nullptr;
  std::vector<Step> fHist;
  int fHistAt = -1;
  bool fHistBusy = false;
  View* fHistPop = nullptr;
  std::string fOpenId;                       // the opened channel's track id
  int fOpenSec = 0, fOpenFxAt = -1, fOpenAt = -1;  // fOpenAt: where that track is now (-1 = gone)
  struct { int track = -2, sec = 0, fx = -1; } fOpenWant;
  double fOpenedT = -9;                      // when a click on an effect opened it: a second click then goes to the device
  bool fRefShown = false;
  void rebuild();
  void placeAll();
  std::vector<GroupRun> fRuns;
  int fSizing = -1;             // the group whose edge is held, and its channels' widths then
  std::vector<float> fSizeW;
  void setWidths(int first, const std::vector<float>& w);
  Button *fLinkBtn = nullptr, *fMixBtn[2] = {nullptr, nullptr};
  std::vector<std::pair<int, double>> fLink;  // the linked channels and their value when the held one was taken
  int fLinkOf = -1;                           // the channel that is held, and its value then
  double fLinkFrom = 1;
  std::string fLinkKey;
  bool fLinkWait = false, fLinkLanes = false;  // the held one writes automation; the others' automation is off
  size_t fLinkSteps = 0;
  void setGaps();                             // the room between the channels, as the view draws its groups
  View* fVol = nullptr;
  View* fSettings = nullptr;    // the ⚙ menu, see settingsOpen()
  ArrangeScreen* fS;
  int fFocus = -1;
  bool fFocusOn = false;
  double fFocusEnd = 0;
  View *fHeader = nullptr, *fBody = nullptr, *fArea = nullptr;
  Button *fSetBtn = nullptr;
  std::vector<MixerStrip*> fStrips;
  MixerStrip* fMaster = nullptr;
  bool fPinned = true;
  float fHeight = 420, fDragH0 = 0, fDragY0 = 0;
  float fX = 10, fY = 86, fW = 0;  // fW 0 = as wide as its channels (or as the arrangement allows)
  float fDragX0 = 0, fDragW0 = 0, fGrabX = 0, fGrabY = 0;
  bool fResizing = false, fResizingW = false, fMoving = false;
  void clampPlace();
  float rowWidth() const;     // the channels with their gaps
  float rowTail() const;
  template <class W> float rowOf(W width) const;
  float handWidth(int track) const;    // a channel's width in the normal view
  float levelWidth(int track) const;   // and in the Level meters view: the channels share the window
  float levelsMaster() const;
  float rowRoom() const;      // what the window shows of that row
  static constexpr float kLeastW = 240;     // the window is never narrower: its pills at their shortest fit in it
  void setWidth();            // the window's width, and its pills to it
  float compareTakes() const; // the room the compare bar takes from the channels: none, one row or two
  float fCmpTook = 0, fBodyH = 0;
  SkRect toolRect(const View* b) const;     // where a button of the pill is, or the "…" button it went into (window points)
  float masterWidth() const;
  // task CTX: the arrangement got another size: from the place and size the user gave it, as much as fits now
  void fitArea();
  void wish() { fWish = {fX, fY, fW, fHeight}; }
  struct { float x = 10, y = 86, w = 0, h = 420; } fWish;
  SkSize fFitFor{0, 0};
  bool tick(double now) override;
  bool masterPinned() const;
  void paintCable(SkCanvas* c, const Ctx& x);
  int fWellRows = 3;
  std::vector<float> fFall;  // per strip (and master last) shown level while falling after a stop
  Button *fGuardBtn = nullptr;
  bool dropAt(SkPoint win, int fromTrack, int slot, bool copy, int& track, int& at, SkRect& line) const;
  void fxDropDirty();
  int fFoldTrack = -1;
  bool fDropOn = false, fDropOk = false;
  SkRect fDropLine = SkRect::MakeEmpty();
  std::string fDropText;
  bool fCableOn = false;
  SkPoint fCableA{0, 0}, fCableB{0, 0};
  float fGuardG = 0, fGuardSaved = 0;
  void cableDirty();
  SkColor fCableCol = 0;
  CableLane* fLane = nullptr;
  View* fNames = nullptr;
  bool fCablesShown = false;
  float fCableGrew = -1;  // how much the Mixer grew for the lane (-1 = it was open at the start)
  int fMarkA = -2, fMarkB = -2;
  SkColor fMarkCol = 0;
  SkRect markRect(int t) const;
  std::map<std::string, float> fPeaks;
  double fClashT = -1;
};

}  // namespace fn::ui
