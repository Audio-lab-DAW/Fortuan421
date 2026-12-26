// Fortuan Native (task NUI stage 5): the shared materials every screen is dressed with. One owner per kind of look:
// - Light engine: lamps are numbers (position, colour, power, reach). Raised controls get a bevel band facing the lamp,
//   sunk-in screens a lit far wall, panels a soft pool; all of it is ONE runtime shader (SkSL, runs on the GPU; the CPU
//   raster backend runs the same program in tests). Relight = change a lamp's power: only receivers within the lamp's
//   reach are redrawn, and only receivers that are painted (on screen) are ever lit.
// - Textures: the page's grain (device bodies) and paper (Mixer) as tiles made once per process, drawn as repeating
//   image shaders (no per-frame work).
// - Glass: a view that blurs what is under it (backdrop filter in one saveLayer). The window widens any dirty area that
//   touches a glass view to the whole glass plus the blur's reach, so partial frames equal a full redraw.
// - Dial rows: the group a row of dials stands in. It draws nothing since the flat design language (24 Dec 2026).
// - Meters: level bars, peak holds and stereoscopes never draw themselves. A painted meter hands its numbers to the
//   window's meter pass, which draws every meter of the dirty area in ONE drawVertices call after the tree. Values are
//   taken at most 30 times a second (one gate per window), the playhead and drags are not limited by it.
// Nothing here owns a timer, loop or canvas (docs/perf/cpu-rules.md): it all runs on the window's frame clock.
#pragma once
#include <deque>
#include <unordered_map>
#include <vector>

#include "core/ui/pic_colors.h"
#include "core/ui/anim.h"
#include "core/ui/widgets.h"
#include "include/core/SkColor.h"
#include "include/core/SkM44.h"
#include "include/core/SkRRect.h"
#include "include/core/SkRefCnt.h"
#include "include/core/SkSurface.h"

class SkImage;
class SkRuntimeEffect;

namespace fn::ui {

// ----------------------------------------------------------------------------------------------------- light engine
struct Lamp {
  SkPoint at{0, 0};       // window points (centre of the lamp)
  SkColor color = 0xff3b78e0;
  float power = 0;        // 0 = off; 1 = a lit button; above 1 = brighter
  float spread = 34;      // falloff distance s in points: brightness = power / (1 + (d / s)^3)
  float reach() const { return spread * 6; }  // the shader fades the light out from 3 to 6 spreads
};

class LightEngine {
 public:
  explicit LightEngine(Window& w) : fWin(w) {}
  int addLamp(const Lamp& l);
  void removeLamp(int id);
  const Lamp* lamp(int id) const;
  // relight: a number changes; receivers within reach of the old or new place are redrawn, nothing else
  void setPower(int id, float power);
  void move(int id, SkPoint at);
  void setColor(int id, SkColor c);

  // drawing (called from a view's paint, local points). `raised` = bevel band facing the lamp; sunk-in = far wall lit
  void band(SkCanvas* c, View* v, const SkRRect& rr, bool raised, float width = 1.4f, int skipLamp = 0);
  void pool(SkCanvas* c, View* v, const SkRRect& rr, float strength = 0.10f);  // soft light on a surface

  // ---- lamps of flat buttons (class Lit below): each view hands in the lit buttons it draws, as rectangles in its own
  // points; the engine finds their place when it draws, so a scrolled or hidden view never leaves a light behind
  struct Spec {
    SkRect r;       // the lit button
    SkColor color;
    bool operator==(const Spec& o) const { return r == o.r && color == o.color; }
  };
  static constexpr float kPower = 1.08f;  // the full strength: 35% more than the .8 of 22 Dec (Ilja, 23 Dec 2026)
  static float power;  // the light of every button lamp; 0 = no light (Settings > Performance > the lightest look)
  void setSpecs(View* v, std::vector<Spec> s, const SkRect& redrawn);
  void gather(View* v, std::vector<Spec>& out) const;  // the lamps that shine into v (same room), in v's points
  void received(View* v);                              // v draws edges that catch light
  int specCount() const { int n = 0; for (auto& [v, o] : fOwn) n += (int)o.s.size(); return n; }
  bool lampAt(SkPoint win) const {  // tests: is the button at this place of the window a lamp
    for (auto& [v, o] : fOwn)
      for (auto& s : o.s) if (s.r.makeOffset(o.at.x(), o.at.y()).contains(win.x(), win.y())) return true;
    return false;
  }

  // tests and the HUD
  int lampCount() const { return (int)fLamps.size(); }
  int receiverCount() const { return (int)fRecv.size(); }
  int lastRelit = 0;        // receivers invalidated by the last relight
  uint64_t bandsDrawn = 0, lampsSkipped = 0;
  void forget(View* v);

 private:
  void relight(const Lamp& before, const Lamp& after);
  void draw(SkCanvas* c, View* v, const SkRRect& rr, int mode, float width, float strength, int skip = 0);
  Window& fWin;
  std::unordered_map<int, Lamp> fLamps;  // id -> lamp
  int fNext = 1;
  std::unordered_map<View*, SkRect> fRecv;  // painted receivers and their window rect at the last paint
  struct Own { std::vector<Spec> s; SkPoint at; };
  void relightAround(View* v, const Own& o, const SkRect& redrawn);
  std::unordered_map<View*, Own> fOwn;      // view -> its lit buttons, and where the view was
};

// The light of one view during one paint (task LGT, Ilja 22 Dec 2026: "put them all back"). A view that draws buttons makes one, tells it
// which are lit, then draws: halo() on its background, button() for every button, screen() on sunk-in boxes.
//   Lit lit(this, c, x);  lit.lamp(rect, colour);  lit.ready();  ... background ...  lit.halo(area);  lit.button(...);
// A lit button does not glow on the surface around it (Ilja, 24 Dec 2026: "I don't want any glow at all. I just want it to
// cast light on nearby buttons like we have now"): raised buttons near it catch the light on the edge that faces it, sunk-in
// boxes on their far wall. Drawn only inside the area being redrawn, only next to a lamp, only when something changes.
class Lit {
 public:
  Lit(View* v, SkCanvas* c, const Ctx& x) : fV(v), fC(c), fX(x) {}
  void lamp(const SkRect& r, SkColor color) { if (!r.isEmpty()) fOwn.push_back({r, color}); }
  void dress(const Theme* t) { fDress = t; }  // the buttons from here on stand on a row in its track's colour (null: on the panel)
  void ready();
  void halo(const SkRect& area, float strength = 1);  // the glow around the view's own lamps; strength < 1 = a quieter place (the Mixer)
  void button(const SkRect& r, Face f);
  // the light on a raised control's edge; on = its face is lit itself (its own light drowns most of what falls on it)
  void edge(const SkRect& r, float radius, bool on = false);
  void screen(const SkRect& r, float radius);  // the light on a sunk-in box's walls
  static constexpr float kHalo = 20;           // the room around a lamp that is drawn again with it, points (the glow reached this far)
  // The strengths, each times LightEngine::power (Ilja, 22 Dec 2026). The glow was .88 of the lamp's colour at the button's edge: 80% weaker = .176.
  // Light caught by an edge was .805 at the lamp: 20% weaker = .644. A sunk-in black screen gives back .6 of what a
  // button's edge does, a button that is lit itself .35 (its own light drowns what falls on it).
  // The glow is off since 24 Dec 2026 (Ilja: no glow at all, only the light that falls on the buttons beside it); halo() then draws nothing.
  // The edge is the only light left, so it carries a little more: .8 of the lamp where the two buttons almost touch (it was .644 with the glow).
  static constexpr float kGlow = 0, kCast = 0.8f, kScreen = 0.6f, kOnFace = 0.35f;
  static constexpr float kEdge = 1;  // the lit line on an edge: one point wide, sharp on both sides (Ilja, 24 Dec 2026: "only light up the edges", no fade)
  static int stale;  // tests: buttons drawn off while named a lamp (a glow that would stay behind); must stay 0
  // tests: buttons drawn on that were not named a lamp, so they shine on nothing (Ilja, 26 Dec 2026: "make sure no buttons
  // are missed"); must stay 0. darkLog: the first of them, as "view class @ left,top" (set darkKeep to collect them)
  static int dark;
  static bool darkKeep;
  static std::vector<std::string> darkLog;

 private:
  const Theme* fDress = nullptr;
  void draw(const SkRect& r, float radius, int mode, float reflects);
  View* fV;
  SkCanvas* fC;
  const Ctx& fX;
  std::vector<LightEngine::Spec> fOwn, fNear;
  bool fGathered = false;
};

// ----------------------------------------------------------------------------------------------------- textures
enum class Texture { Grain, Paper };
// draws the tile pattern over rr, `amount` 0..1 (the page's .16 Mixer paper, device grain ~.5); nothing in the flat look
extern bool texturesOn;  // false = the lightest look (Settings > Performance)
void drawTexture(SkCanvas* c, const SkRRect& rr, Texture t, float amount = 0.5f);

// sunk-in well (track screens, meter wells): crisp dark top wall, short cast shadow, lit bottom lip; in the flat look one
// flat grey, the theme's `display`
void drawWell(SkCanvas* c, const Theme& th, const SkRRect& rr, SkColor fill);

// ----------------------------------------------------------------------------------------------------- meters
class MeterView;
class MeterPass {
 public:
  void submit(MeterView* m, SkCanvas* c);  // from MeterView::paint: device matrix + clip of this paint
  void flush(SkCanvas* c, const Theme& th);  // after the tree of one dirty area: one drawVertices for all
  void beginRect() { fQ.clear(); }
  size_t pending() const { return fQ.size(); }  // meters submitted and not drawn yet
  // tests / HUD
  int lastMeters = 0, lastQuads = 0, draws = 0;
  uint64_t totalQuads = 0;

 private:
  struct Item { MeterView* m; SkM44 mat; SkIRect clip; };
  std::vector<Item> fQ;
  std::vector<SkPoint> fPos;
  std::vector<SkColor> fCol;
  std::vector<size_t> fLines;
};

// How often the Mixer's levels and pictures move (Ilja, 23 Dec 2026: as fast as the screen shows frames, unless set lower in
// Settings > Performance). The sound engine measures 60 times a second; between two measurements a level falls, a peak
// line sinks and a picture scrolls or moves on with every frame. Everything else that follows the sound keeps the window's
// beat (Window::beat: at most 60 a second, all of it in the same frames).
struct MixerRate {
  static double hz;  // 0 = every frame the screen shows (the window's frame limit still applies), else times a second
  // a Mixer view that last moved at `last`: is it its turn in the frame of time t? (up to 60 a second: on the beat)
  static bool due(Window* w, double t, double last);
};

class MeterView : public View {
 public:
  // Reduction: how far the sound is turned down, from the top. Sign: a thin bar from the left in one colour, as long as an
  // effect does much right now (the Mixer's live effect signs). Cut: where a clipper cuts, over the top of a level: a line
  // at `zero` of the height (setColumn) that is always there, and a wash of its colour above it, as strong as the level
  // given. Sign and Cut draw no ground and take their colour from setColumn.
  enum Kind { Bar, StereoBar, Scope, Reduction, Sign, Cut };
  explicit MeterView(Kind k = Bar, float w = 6, float h = 90);
  Kind kind() const { return fKind; }
  // values from the engine; shown at most 30 times a second (the gate is the window's, so meters change together)
  void setLevel(float l, float r = -1);           // 0..1 (r < 0: mono)
  void setScope(const std::vector<SkPoint>& lr);  // side/mid points -1..1; none = the sound stopped
  // Scope: the last pictures stay and fade out, so the shape can be read while it moves (0 = only the newest). They step
  // when a new picture comes and take no frames of their own; after the sound stops they fade out and the view rests.
  int ghosts = 0;
  static int maxGhosts;  // Settings > Performance > Lightest look lowers it
  // Scope as the pan strip's picture, laid over the strip's own box: across = side -1..1, up from the bottom = middle 0..1
  // (below 0: more side than middle, drawn red)
  bool folded = false;
  bool fillBox = false;  // Scope: as wide and as high as the view, not a square in its middle
  bool ownGround = false;   // Scope: what it stands on draws the ground and the lines (the Mixer's pan screen)
  bool marksPhase = false;  // Scope: dots with more difference than middle (out of phase) are red
  void clearScope() { fClouds.clear(); fPendScope.clear(); fHasPend = false; }  // while hidden: nothing old when it shows again
  size_t clouds() const { return fClouds.size(); }  // tests: pictures on screen now
  float shownLevel(int ch = 0) const { return fShown[ch]; }
  float peak(int ch = 0) const { return fPeak[ch]; }
  void setPeaksForTest(float l, float r) { fPeak[0] = l; fPeak[1] = r; }  // tests: only the two lines
  void paint(SkCanvas* c, const Ctx& x) override;
  void wake(double now) override;
  void stilled() override { fWaking = false; }
  bool hitSelf(SkPoint) const override { return false; }
  // what the pass draws, in local points (the pass maps it with the paint's matrix)
  // lines = which of them are thin lines (the peaks): the pass gives every one the same whole number of device pixels
  void quads(const Theme& th, std::vector<SkRect>& r, std::vector<SkColor>& top, std::vector<SkColor>& bot, std::vector<size_t>* lines = nullptr) const;
  bool evenSides() const { return fKind == StereoBar && fSegOn <= 0; }  // left and right get the same whole width
  float given(int ch = 0) const { return fPend[ch]; }                   // the level last set
  // the Mixer's fader designs: one bar's width (0 = both fill the view), segments (lit / gap height, 0 = a plain bar),
  // and how the level colours the bar: a gradient, stepped zones, or all of it in the colour of the level now
  enum Tint { Gradient, Steps, Whole, Column, Own };
  // Own (the tracks' levels, Ilja 26 Dec 2026: LV6 PK3): the track's colour, yellow from -9 dB and red from -3 dB up. One line over
  // both bars at the highest level; what it stands on draws the ground.
  void setOwn(SkColor colour);
  bool own() const { return fTint == Own; }
  void setLook(float bar, float segOn, float segGap, int tint);
  // Column (the Mixer's standard level, Ilja 23 Dec 2026): one colour, the channel's. The peak is drawn light, the average
  // solid over it, what is over 0 dB white, the highest level of the last moment as a tick, and left of the bars a thin
  // line from the quietest to the loudest moment of the last seconds (lead = the room it has, 0 = no line).
  void setColumn(SkColor colour, float lead, float zero = 60.f / 66);
  void setAverage(float l, float r = -1);  // 0..1, the same scale as setLevel
  float average(int ch = 0) const { return fAvg[ch]; }
  float rangeLow() const { return fLo; }   // tests: the line's ends, 0..1 (low > high = no line yet)
  float rangeHigh() const { return fHi; }
  enum class Dots { Accent, Heat, White } dots = Dots::Accent;  // the scope's colours (Heat, White: the Map's stereo picture)
  bool roundSteps = false;  // Column in steps: small dots instead of bricks
  static float fall;     // how fast a level falls back, of the meter's height a second (0 = at once)
  static bool holdPeaks;  // the thin line at the highest level
  static double rate;  // meter frames per second (30)
  // The song stands and its sound is ending: what falls or fades now moves twice as often. While it plays the playhead
  // carries the eye and the levels jump anyway; after Stop their fall is all that moves, and 30 steps a second show.
  static bool settling;
  static double rateNow() { return settling && rate >= 30 ? std::max(rate, 60.0) : rate; }
  static double gapNow() { return 1 / (settling && rate >= 30 ? 60.0 : 30.0) - 0.002; }  // for what has a clock of its own
  bool mixer = false;  // one of the Mixer's: it moves MixerRate::hz times a second, not `rate`
  bool across = false;  // Column lying down: silence at the left, loud at the right
  // The tracks' levels (Ilja, 26 Dec 2026): in place of the two peak lines one small arrow left of the level, at the louder side
  bool arrow = false;
  bool over() const { return fOver; }  // it went over 0 dB: a red mark at the top, until it is taken away
  void setOver(bool on) { if (on != fOver) { fOver = on; invalidate(); } }
  static constexpr float kArrowW = 3.25f, kArrowH = 5, kArrowGap = 1.5f, kOverH = 3;
  bool bare = false;   // no ground of its own behind the level: what it stands on draws it

 private:
  void column(const Theme& th, const SkRect& b, std::vector<SkRect>& r, std::vector<SkColor>& top, std::vector<SkColor>& bot, std::vector<size_t>* lines) const;
  void take(double now);
  Kind fKind;
  float fBar = 0, fSegOn = 0, fSegGap = 0;
  int fTint = Gradient;
  float fPend[2] = {0, 0}, fShown[2] = {0, 0}, fPeak[2] = {0, 0};
  SkColor fColumn = 0xffffffff;
  float fZero = 60.f / 66;  // where 0 dB stands on the scale its levels are given in
  float fLead = 0, fAvgPend[2] = {0, 0}, fAvg[2] = {0, 0};
  static constexpr int kSpan = 12;        // quarter seconds the range line looks back
  float fSpan[kSpan] = {}, fLo = 1, fHi = 0;
  int fSpanN = 0;
  double fSpanAt = -1;                     // the quarter second the newest entry is for
  static constexpr double kPeakHold = 1.2;  // seconds a peak line stands before it comes down
  double fPeakT[2] = {0, 0};
  std::vector<SkPoint> fPendScope;
  std::deque<std::vector<SkPoint>> fClouds;  // the newest first
  bool fHasPend = false, fWaking = false, fOver = false;
  double fLast = -1;  // the slot it last moved in; for one of the Mixer's, the time
};


// task NPF: a scrolling picture of what a track played: Wave (left peaks up, right down), Field (where the sound sits
// left/right and how wide, over time) or Spectrum (a spectrogram: 64 pitches a column, drawn smooth from one to the next,
// and each column calmed a little by the one before it). One column per engine meter line, none
// lost (song::Meter::cols). The columns are drawn once each into a small ring image on the graphics card; every
// display frame draws that image as one quad, moved by a sub-pixel amount that follows the measured column rate, so it
// scrolls smoothly at the screen's rate (capped by `fps`) whatever the data rate, and costs one image draw per view.
// The ring is this view's own small surface: the only canvas here, made when it is first shown, dropped when hidden.
class HistoryView : public View {
 public:
  enum Kind { Wave, Field, Spectrum };
  explicit HistoryView(Kind k = Wave, float w = 60, float h = 30);
  Kind kind() const { return fKind; }
  void setKind(Kind k);
  // one column: peaks 0..1 (shown on the meters' dB scale) and the line's frames (interleaved L R, scaled to their peak)
  void push(float l, float r, const std::vector<int8_t>& scope, uint8_t mark = 0);
  // task WLP: the web Map's view switches. mark bits per column: 1 a beat, 2 a bar, 4 the sound clipped
  enum Mark : uint8_t { kBeat = 1, kBar = 2, kClip = 4, kHit = 8, kClipL = 16, kClipR = 32 };
  bool showBeat = true, showBar = true, showClip = true, heat = true, hold = true;
  // the old app's wave: heat colour by the column's loudness (level ^ heatPow, 16 steps: 0.7 on the Map, 0.5 in the
  // Mixer), and on the Map the height is the level itself (linear) instead of the meters' dB scale
  float heatPow = 0.5f;
  bool linear = false;
  // the Mixer's colour schemes (Default = as above) and the wave's look: 0 filled, 1 its outline, 2 an outline over a soft fill
  void setColors(PicScheme s, SkColor track, int waveStyle = 0);
  // the Mixer's wave: a line on every hit, a red mark on the side that clipped, the centre line
  void setMarks(bool hits, bool clips, bool centre);
  int hitsSeen() const { int n = 0; for (const Col& c : fRing) n += (c.mark & kHit) != 0; return n; }  // tests
  PicScheme scheme() const { return fScheme; }
  static SkColor heatColor(float v);  // 0..1: dark blue, blue, turquoise, yellow, orange, red (the old app's heat map)
  void clear();
  void paint(SkCanvas* c, const Ctx& x) override;
  void themeChanged() override { fSurf.reset(); }
  bool tick(double now) override;
  void stilled() override { fTicking = false; }
  bool hitSelf(SkPoint) const override { return false; }
  // tests / HUD
  uint64_t pushed() const { return fCount; }
  int columnsDrawn = 0, frames = 0;
  double position() const { return fPos; }
  static double fps;  // scroll frames a second (60; the window's frame limit still applies)
  bool mixer = false;  // one of the Mixer's: it scrolls MixerRate::hz times a second, not `fps`
  static const char* kindName(Kind k);

 private:
  static constexpr int kBands = kPicBands;
  PicScheme fScheme = PicScheme::Default;
  SkColor fTrack = 0xff888888;
  int fWaveStyle = 0;
  bool fHits = false, fClips = false, fCentre = false;
  struct Col { float a = 0, b = 0, c = 0; float band[kBands]; uint8_t mark = 0; uint8_t fine[kPicFine]; };  // fine: the spectrogram's rows
  void drawCol(SkCanvas* rc, const Col& col, float x0, float w, float h, const Theme& th) const;
  Kind fKind;
  std::vector<Col> fRing;  // the newest columns (ring, slot = index % size)
  uint64_t fCount = 0, fDrawn = 0;  // columns pushed / drawn into the image
  double fPos = 0, fRate = 40, fLastPush = -1, fLastTick = -1, fLastInval = -1;
  bool fTicking = false;
  sk_sp<SkSurface> fSurf;
  float fScale = 0;
  SkColor fBg = 0;
  double fRateT0 = -1;
  uint64_t fRateN0 = 0;
};

// ----------------------------------------------------------------------------------------------------- per window
struct Materials {
  explicit Materials(Window& w) : light(w) {}
  LightEngine light;
  MeterPass meters;
  struct Backdrop { View* v; float reach; };
  std::vector<Backdrop> backdrops;  // glass views: dirty areas touching them grow to the whole glass + reach
  void addBackdrop(View* v, float reach);
  void forget(View* v);
};

// ----------------------------------------------------------------------------------------------------- views
// a button that is lit by the lamps around it and is a lamp itself while on (the page's blue latched button)
class LitButton : public Button {
 public:
  LitButton(std::string text, std::function<void()> onClick = {}, SkColor lampColor = 0xff3b78e0);
  ~LitButton() override;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void setLit(bool on);
  int lampId() const { return fLamp; }

 private:
  void placeLamp();
  SkColor fLampColor;
  int fLamp = 0;
  Tween fGlow;
  float fTarget = 0;
  bool fStart = false;
};

// a textured device body / panel that takes the lamps' pool and grain
class MatPanel : public View {
 public:
  explicit MatPanel(Texture t = Texture::Grain, float radius = 6) : fTex(t), fRadius(radius) {}
  float texAmount = 0.5f;
  bool takesLight = true;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint) const override { return true; }

 private:
  Texture fTex;
  float fRadius;
};

// frosted glass: blurs what is under it, tint, lit top edge, faint grain
class Glass : public View {
 public:
  explicit Glass(float radius = 10, float blur = 12);
  ~Glass() override;
  float tint = 0.3f;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;  // drag to move (demo / floating panels)
  bool draggable = false;
  bool hitSelf(SkPoint) const override { return true; }

 private:
  float fRadius, fBlur;
  bool fDrag = false;
  SkPoint fGrab{0, 0};
};

// A row of dials. Until 24 Dec 2026 it was a sunk-in screen lit by its dials; in the flat design language (Ilja's
// picks, docs/native-ui/design-language.md) dials stand on the panel and nothing glows, so it draws nothing: it is the
// group that holds them, with the room around them it always had.
class DialRow : public View {
 public:
  DialRow();
  Dial* addDial(const std::string& name, SkColor color = 0, float size = Dial::kStd);
  // the same, in a view inside this row (a column of dials)
  Dial* addDialIn(View* into, const std::string& name, SkColor color = 0, float size = Dial::kStd);
  SkColor colorOf(const Dial* d) const;
  bool hitSelf(SkPoint) const override { return false; }

 private:
  std::vector<std::pair<Dial*, SkColor>> fDials;
};

// a sunk-in screen holding meters (track header / Mixer well look)
class MeterWell : public View {
 public:
  MeterWell() { padding(3); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint) const override { return false; }
};

}  // namespace fn::ui
