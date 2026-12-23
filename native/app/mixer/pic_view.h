// Fortuan Native: four of the Mixer's channel pictures: level bars, a spectrum, the stereo dots with a grid, trails, a polar
// view and the phase / balance / width read-out (without any of these the dots are a plain MeterView), and the fun pictures (fireflies, liquid,
// kaleidoscope, bouncing balls, particle fountain), as in the old app. The scrolling ones are HistoryViews.
// It moves only while there is sound and until the picture has come to rest; at most 30 pictures a second.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/ui/pic_colors.h"
#include "core/ui/view.h"

namespace fn::ui {

class PicView : public View {
 public:
  enum Kind { Levels, Bars, Fun, Stereo };
  enum Anim { Fly, Liquid, Kaleido, Balls, Fountain, kAnims };
  static const char* animId(int a);     // fly, liq, kal, ball, fount (the old app's names)
  static const char* animName(int a);
  static int animOf(const std::string& id);
  PicView();
  ~PicView() override;
  struct Look {
    PicScheme colors = PicScheme::Default;
    SkColor track = 0xff888888;
    bool hold = true, ticks = true;     // Levels: the peak line, the dB ticks
    bool caps = true, mirror = true;    // Bars: peak caps, both ways from the centre
    bool grid = false, trail = false, phase = false, polar = false;  // Stereo
    bool operator==(const Look& o) const { return colors == o.colors && track == o.track && hold == o.hold && ticks == o.ticks && caps == o.caps && mirror == o.mirror &&
             grid == o.grid && trail == o.trail && phase == o.phase && polar == o.polar; }
  };
  void set(Kind k, Anim a, const Look& l);
  Kind kind() const { return fKind; }
  Anim anim() const { return fAnim; }
  const Look& look() const { return fLook; }
  void push(float l, float r, const std::vector<int8_t>& scope);  // one look at the channel's meter (linear peaks)
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fMoving = false; }
  bool hitSelf(SkPoint) const override { return false; }
  // the stereo picture in a box w x h: its zero point and how far it reaches to each side and up (and down)
  struct StereoBox { float cx, cy, rx, ry; };
  StereoBox stereoBox(float w, float h) const;
  // tests
  bool moving() const { return fMoving; }
  int frames = 0;
  float level() const { return fLv; }
  float correlation() const { return fCorr; }
  float width01() const { return fWide; }
  float balance() const { return fBal; }
  int dots() const { int n = 0; for (auto& d : fDots) n += (int)d.size(); return n; }

 private:
  struct State;  // the fun pictures' own things (flies, balls, particles)
  void step(float dt);
  void paintLevels(SkCanvas* c, const Ctx& x);
  void paintBars(SkCanvas* c, const Ctx& x);
  void paintFun(SkCanvas* c, const Ctx& x);
  void paintStereo(SkCanvas* c, const Ctx& x);
  void paintStereoGround(SkCanvas* c, const Ctx& x, float w, float h) const;
  void stereoGround(SkCanvas* c, const Ctx& x, float w, float h) const;  // the same, kept as a picture
  SkColor funColor(int i, float v) const;
  Kind fKind = Levels;
  Anim fAnim = Fly;
  Look fLook;
  bool fMoving = false;
  double fLast = -1, fPushed = -9;
  float fL = 0, fR = 0;                       // the last peaks (linear)
  float fShowL = 0, fShowR = 0;               // the bars, 0..1 on the meters' scale
  float fHoldL = 0, fHoldR = 0;
  double fHoldTL = -9, fHoldTR = -9;
  float fBand[kPicBands] = {}, fCap[kPicBands] = {};
  float fLv = 0, fBal = 0;                    // the fun pictures: level and side, eased
  bool fHit = false;
  float fPrev = 0;
  double fT = 0;                              // the picture's own clock: stands still while it rests
  std::vector<int8_t> fScope;
  bool fNew = false;                          // fScope came since the last step
  struct Dot { float x, y, v; };              // side and middle -1..1 (polar: across and up 0..1), loudness 0..1
  std::vector<std::vector<Dot>> fDots;        // the newest looks first (a short afterglow, longer with trails)
  float fCorr = 0, fWide = 0;
  std::unique_ptr<State> fS;
};

}  // namespace fn::ui
