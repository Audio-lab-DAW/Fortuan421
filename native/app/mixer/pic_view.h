// Fortuan Native: the Mixer's pictures that are drawn from a look at the sound (Ilja's picks of 23 Dec 2026):
//   Tone    three bands, as tall as the low, the middle and the high part are loud
//   Clash   the same, with the channel that fights it: its bands as dashed lines, red where both are strong
//   Punch   how hard it hits against how loud it stays: the body, the hit on top of it, and the gap in dB
//   Ride    the level over the last seconds and the band it should stay in; red where it leaves the band
//   Spectrum  every pitch from low to high, as one curve
//   Stereo  the stereoscope, in one of eight kinds (Scope). Large as the picture, small in the pan screen.
// The scrolling ones (Wave, Spectrogram) are HistoryViews, the EQ curve is drawn by the strip.
// A picture moves only while there is sound and until it has come to rest, as often as the Mixer's levels (MixerRate),
// and asks for a redraw only when what it shows has changed.
#pragma once
#include <string>
#include <vector>

#include "core/ui/pic_colors.h"
#include "core/ui/view.h"

namespace fn::ui {

class PicView : public View {
 public:
  enum Kind { Spectrum, Stereo, Tone, Clash, Punch, Ride };
  // the eight stereo pictures (the Mixer's setting mixer.stereoPicture); Cross is the standard
  enum Scope { Dots, Outline, Rays, Cross, Bar, Curve, Time, Pitch, kScopes };
  static const char* scopeId(int s);    // dots, outline, rays, cross, bar, curve, time, pitch
  static const char* scopeName(int s);
  static const char* scopeTip(int s);
  static int scopeOf(const std::string& id);  // unknown = Cross
  PicView();
  ~PicView() override;
  struct Look {
    PicScheme colors = PicScheme::Default;
    SkColor track = 0xff888888;
    SkColor ground = 0xff0b0c10;        // what it stands on (the picture's well)
    int scope = Cross;
    bool grid = false, trail = false, phase = false;  // Stereo: more lines, fading trails (Dots, Cross), the phase / balance / width read-out
    bool inPan = false;                 // in the pan screen: fewer marks, no ground of its own, no words
    bool plain = false;                 // no red for what is out of phase (the Map in black and white)
    bool operator==(const Look& o) const {
      return colors == o.colors && track == o.track && ground == o.ground && scope == o.scope && grid == o.grid && trail == o.trail && phase == o.phase && inPan == o.inPan && plain == o.plain;
    }
  };
  void set(Kind k, const Look& l);
  Kind kind() const { return fKind; }
  const Look& look() const { return fLook; }
  // one look at the channel's meter: linear peaks, the average (below 0 = not measured), the last frames
  void push(float l, float r, float rms, const std::vector<int8_t>& scope);
  // Clash: the channel that sits in the same place. band = its three levels 0..1, at = the band they fight in (-1 = they do not)
  struct Rival {
    std::string name;
    float band[3] = {0, 0, 0};
    int at = -1;
    bool operator==(const Rival& o) const { return name == o.name && at == o.at && band[0] == o.band[0] && band[1] == o.band[1] && band[2] == o.band[2]; }
  };
  void setRival(const Rival& r);
  const Rival& rival() const { return fRival; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fMoving = false; }
  bool hitSelf(SkPoint) const override { return false; }
  // the stereo picture in a box w x h: its zero point and how far it reaches to each side and up (and down)
  struct StereoBox { float cx, cy, rx, ry; };
  static StereoBox boxOf(int scope, float w, float h);
  StereoBox stereoBox(float w, float h) const { return boxOf(fLook.scope, w, h); }
  // the still part of a stereo picture (ground, rings, lines) in the box w x h at the canvas's origin; kept as a picture
  // per size. The pan screens whose dots are drawn with the levels (Dots, Cross) get their lines from here.
  static void drawGround(SkCanvas* c, const Ctx& x, const Look& l, float w, float h);
  // tests
  bool moving() const { return fMoving; }
  int frames = 0;
  float correlation() const { return fCorr; }
  float width01() const { return fWide; }
  float balance() const { return fBal; }
  int dots() const { int n = 0; for (auto& d : fDots) n += (int)d.size(); return n; }
  float tone(int band) const { return fTone[band < 0 ? 0 : band > 2 ? 2 : band]; }  // 0..1 on the meters' scale
  float body() const { return fBody; }      // Punch: the average and the held hit, linear
  float hit() const { return fHit; }
  float punchDb() const;                    // the gap between them
  int ridePoints() const { return (int)fRide.size(); }
  int rideOut() const;                      // how many of them are outside the band
  float place(int i) const { return fPlace[i < 0 ? 0 : i >= kPlaces ? kPlaces - 1 : i]; }  // tests: how much sound there is at a place
  static constexpr int kPlaces = 45;        // places from far left (out of phase) over left, middle, right to far right
  static constexpr int kPitches = 20;       // By pitch: bands from low to high
  static constexpr int kRide = 40;          // Ride: points, one every 0.2 s

 private:
  void step(float dt);
  void stereoStep(float pk);
  void paintSpectrum(SkCanvas* c, const Ctx& x);
  void paintTone(SkCanvas* c, const Ctx& x);
  void paintPunch(SkCanvas* c, const Ctx& x);
  void paintRide(SkCanvas* c, const Ctx& x);
  void paintStereo(SkCanvas* c, const Ctx& x);
  static void paintGround(SkCanvas* c, const Ctx& x, const Look& l, float w, float h);
  SkColor ink(const Ctx& x, float v = 0.6f) const;                 // the stereo pictures' colour
  Kind fKind = Spectrum, fKindWas = Spectrum;
  Look fLook;
  bool fMoving = false, fDirty = false, fFed = false;
  double fLast = -1, fPushed = -9;
  float fL = 0, fR = 0, fRms = -1;            // the last peaks and average (linear)
  float fBand[kPicBands] = {}, fBandTo[kPicBands] = {};  // as shown, and as the last look measured it
  float fTone[3] = {0, 0, 0}, fToneTo[3] = {0, 0, 0};
  float fLv = 0;                              // the level, 0..1 on the meters' scale, eased
  float fBody = 0, fHit = 0;                  // Punch
  double fHitAt = -9;
  std::vector<float> fRide;                   // Ride: dB, oldest first (below -90 = silence)
  double fRidePow = 0, fRideT = 0;            // the power and the time gathered for the next point
  int fRideN = 0;
  double fT = 0;                              // the picture's own clock: stands still while it rests
  std::vector<int8_t> fScope;
  bool fNew = false;                          // fScope came since the last step
  struct Dot { float x, y, v; bool out; };    // across and up (-1..1), loudness 0..1, out of phase
  std::vector<std::vector<Dot>> fDots;        // the newest looks first (a short afterglow, longer with trails)
  float fCorr = 0, fWide = 0, fBal = 0, fSpread = 0;
  float fCorrTo = 0, fWideTo = 0, fBalTo = 0, fSpreadTo = 0;  // what the last look measured
  float fPlace[kPlaces] = {};                 // Outline, Rays, Curve: how much sound at each place, 0..1
  std::vector<std::vector<uint8_t>> fRows;    // Over time: the newest row first
  int fRowIn = 0;
  float fPitchLv[kPitches] = {}, fPitchWide[kPitches] = {}, fPitchLean[kPitches] = {};
  Rival fRival;
};

}  // namespace fn::ui
