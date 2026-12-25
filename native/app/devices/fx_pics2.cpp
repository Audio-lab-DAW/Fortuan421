// Fortuan Native: more effects with a picture you can take hold of (Ilja, 22 Dec 2026: change things on the visual
// part). The same touch engine as fx_pics.cpp: a picture says how it is drawn and where its grab points are. Pure
// functions of the device's values: nothing is drawn while nothing changes, and nothing here has a timer.
//   Filters          what the filter lets through over the frequencies. The dot on the curve is the cutoff (left and
//   (Low-pass,       right) and the resonance (up and down); the Auto Filter also shows how far its LFO sweeps
//   Auto, Filter)
//   Limiter          level in to level out: the gain lifts the line, the ceiling stops it
//   Gate             level in to level out: under the threshold the sound falls to the floor (or along the ratio)
//   Drive            the bend the sound goes through: more drive bends it harder, the bias moves it off the middle
//   Glue Compressor  the level curve with the threshold and the make-up on it
//   Chorus, Phaser   the wave that moves the sound: how long one wave is and how deep it goes
//   Bitcrusher       one wave on its steps: up and down the bit depth, left and right how long a sample is held
//   De-Esser         what is taken away at the band: where, how much at most, how wide
//   Transient Shaper one hit: its spike and what rings after it
//   Utility          the sound as a beam: reach is gain, direction pan, fan width
//   Comb             the pitches it rings at: the first one, their height, where they fade
//   Multiband, Stereo Imager, OTT   the spectrum in parts, the lines between them, a bar and a mark per part
//   Sidechain        the level over two beats: how far it drops, how soon it is back
//   Frequency Shifter  a sound's partials, all moved by the same number of Hz
//   Pitch & Formant  a voice's partials under the shape of the mouth: each moves by itself
//   Resonance Suppressor  peaks pressed towards the smooth line between two limits
//   Tape Stop        the tape's speed falling to a stop
//   Bounce Delay     every bounce at its time and level, and the side it stands on
//   Blur             one hit, its four copies and how they go round again
//   Clouds           two seconds of sound with the grains read from it: where, how long, how high
//   Pitch Correction a voice a little off and where the correction takes it, over the notes of the scale
//   Vocoder          the voice's shape and the bands that carry it
//   Drum Bus         what the bus adds over the frequencies: body, crunch, boom, and where the top is cut
//   Prism            how much later each frequency arrives
//   LFO Shaper, Volume Shaper, Multi Shaper   the curve itself, to draw: points to move, rings that bend a piece, a
//                    double-click for a new point (the Multi Shaper: the one of its four chosen beside the picture)
//   Step FX          sixteen steps and a row for each effect: a click lights a step, its bar is the amount
//   (Tape Stop also has its row of steps: when it is on)
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <set>

#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"
#include "devices/pass_mix.h"
#include "devices/pic_tools.h"
#include "devices/vol_shape.h"

#define al fn_pic_al  // the engine's own curves, under the app's own names (see inst_sound.cpp)
#include "../../engine/core/plate_tones.h"
#include "../../engine/core/sat_curves.h"
#include "../../engine/core/tape_read.h"
#undef al

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {

// ================================================================================================= Filters
struct FiltBox {
  float L, R, T, B;
  double f, fLo, fHi, q, sweep = 0;
  std::string qk, kind = "lp", own;  // own: a model of 25 Dec 2026 (engine/core/filter_models.h)
  double ty = 0, dirt = 0, skin = 0;
  ParamDef qp;
  bool steep = false, hasQ = false;
  FiltBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 24; B = z.height() - 20;
    f = v("freq", 1000); fLo = lo(d, "freq", 20); fHi = hi(d, "freq", 20000);
    qk = d.param("q") ? "q" : "res";
    if (const ParamDef* p = d.param(qk)) { qp = *p; hasQ = true; }
    const double raw = v(qk.c_str(), 1);
    q = qp.unit == "%" ? .5 + raw / 100 * 11.5 : std::max(.1, raw);  // the peak's sharpness the curve is drawn with
    if (d.type == "afilt") {
      const std::string t = v.text("type", "lp12");
      kind = t.rfind("lp", 0) == 0 ? "lp" : t.rfind("hp", 0) == 0 ? "hp" : t == "formant" ? "bp" : t;
      steep = t == "lp24" || t == "hp24";
      sweep = v("lamt", 0);
      if (t == "dial") own = t;
    } else if (d.type == "filter2") {
      const std::string m = v.text("model", "ladder");
      kind = m == "comb" || m == "formant" ? "bp" : v.text("mode", "lp");
      steep = m == "ladder" || m == "diode" || m == "svf24";
      if (m == "dial" || m == "crunch" || m == "switched" || m == "ring") { own = m; kind = m == "ring" ? "bp" : "lp"; }
    }
    ty = clampd(v("ty", 0) / 100, 0, 1); dirt = clampd(v("dirt", 50) / 100, 0, 1); skin = clampd(v("mat", 0) / 100, 0, 1);
    if (!own.empty() && qp.unit == "%") q = .7071 * std::exp(raw / 100 * 2.4);
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float y(double db) const { return T + (B - T) * (float)((24 - clampd(db, -60, 24)) / 66); }  // under -42 dB it leaves the picture
  // what a broken filter does to its curve: Crunch tears it above the cutoff, Switched holds it in steps (as wide as its clock is slow)
  double rough(int i) const {
    if (own == "crunch") return dirt * 7 * std::sin(i * 2.1 + std::sin(i * .7) * 3) * clampd((20 * std::pow(1000., i / 160.) / f - .25) * 1.4, 0, 1);
    if (own != "switched") return 0;
    const int n = 2 + (int)std::round(dirt * 7);
    return db(20 * std::pow(1000., i / n * n / 160.)) - db(20 * std::pow(1000., i / 160.));
  }
  double db(double hz) const {
    const double w = hz / f, w2 = w * w, den = std::sqrt((1 - w2) * (1 - w2) + w2 / (q * q));
    double m = 1;
    if (own == "dial") m = passMix((float)ty).gain((float)w, (float)q);
    else if (kind == "hp") m = w2 / den * (steep ? w2 / std::sqrt(1 + w2 * w2) : 1);
    else if (kind == "bp") m = (w / q) / den;
    else if (kind == "notch") m = std::fabs(1 - w2) / den;
    else if (kind == "peak") m = 1 + std::min(4., q) * (w / q) / den;
    else m = 1 / den * (steep ? 1 / std::sqrt(1 + w2 * w2) : 1);
    return 20 * std::log10(std::max(1e-4, m));
  }
  // Ring in key: tone i of its plate or skin, and how high its line stands
  double tone(int i) const { return f * std::pow(fn_pic_al::plate::ratios(false)[i], 1 - skin) * std::pow(fn_pic_al::plate::ratios(true)[i], skin); }
  float toneY(int i) const { return B - (B - T) * (float)((.35 + .65 * std::fabs(std::sin(1.9 + i * 2.399963))) * std::pow(tone(i) / f, -.3 - .4 * skin)); }
  float dotY() const { return own == "ring" ? toneY(0) : std::clamp(y(db(f)), T + 5, B - 5); }
};

// the lines of Ring in key; `lit`: how brightly each one rings now, on the note it really stands on (null: the still picture)
void ringLines(SkCanvas* c, const FiltBox& F, SkColor col, const double* lit = nullptr, const float* notes = nullptr) {
  for (int i = 0; i < 32; ++i) {
    const double hz = notes ? 440 * std::pow(2., (notes[i] - 69) / 12) : F.tone(i);
    if (hz > 20000 || hz < 20) continue;
    vline(c, F.x(hz), F.toneY(i), F.B, stroke(withAlpha(col, lit ? .35f : .55f), 1.2f));
    if (lit && lit[i] > .02) vline(c, F.x(hz), F.toneY(i), F.B, stroke(white((float)(.9 * lit[i])), 1.8f));
  }
}

void filtPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  FiltBox F(a.d, v, z);
  const SkColor col = a.col;
  for (double hz : {100., 1000., 10000.}) {
    vline(c, F.x(hz), F.T, F.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", F.x(hz) + 2, F.B + 11, white(.24f), 8);
  }
  hline(c, F.y(0), F.L, F.R, stroke(white(.12f), 1, true, 2, 3));
  hline(c, F.B, F.L, F.R, stroke(white(.12f), 1));
  if (F.own == "ring") {
    if (!a.under) ringLines(c, F, col);
    vline(c, F.x(F.f), F.dotY(), F.B, stroke(col, 2));
    const float w = text(c, a, F.skin < .01 ? "Plate" : F.skin > .99 ? "Skin" : "Plate and skin", F.L, 13, col, 9.5f, 0, true);
    text(c, a, "from " + hzText(F.f), F.L + w + 6, 13, white(.5f), 9);
    return;
  }
  if (F.sweep > .5) {  // how far the LFO carries the cutoff: up to four octaves each way (dev_filt.h: 4800 cents)
    const double oct = F.sweep / 100 * 4;
    c->drawRRect(cornered(SkRect::MakeLTRB(F.x(F.f / std::pow(2., oct)), F.B - 4, F.x(F.f * std::pow(2., oct)), F.B - 1), 1.5f), fill(withAlpha(kSoft, .55f)));
  }
  SkPathBuilder p;
  for (int i = 0; i <= 160; ++i) {
    const double hz = 20 * std::pow(1000., i / 160.);
    const float X = F.x(hz), Y = F.y(F.db(hz) + F.rough(i));
    if (i && F.own == "switched") p.lineTo(X, F.y(F.db(20 * std::pow(1000., (i - 1) / 160.)) + F.rough(i - 1)));  // it holds, then steps
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(F.L, F.T - 2, F.R, F.B - 1));
  area(c, p, F.L, F.R, F.B, down(F.T, F.B, withAlpha(col, .32f), withAlpha(col, .03f)), stroke(col, 2));
  c->restore();
  vline(c, F.x(F.f), F.dotY(), F.B, stroke(withAlpha(col, .4f), 1, true, 3, 3));
  const ParamDef* t = F.own == "dial" ? a.d.param("ty") : nullptr;
  const float w = text(c, a, t ? t->format(F.ty * 100) : F.own == "crunch" ? "Crunches" : F.own == "switched" ? "Steps" : "Passes", F.L, 13, col, 9.5f, 0, true);
  text(c, a, hzText(F.f), F.L + std::max(44.f, w + 6), 13, white(.5f), 9);
}

// Ring in key while it rings: every tone as bright as it sounds
bool ringTold(const std::vector<float>& r) {
  if (r.size() < 64) return false;
  for (size_t i = 32; i < 64; ++i) if (r[i] > kQuiet) return true;
  return false;
}
void ringMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const FiltBox F(a.d, V{a.d, a.s}, z);
  const auto& r = a.heard->report;
  if (r.size() < 64 || F.own != "ring") return;
  std::vector<Drop> x(32);
  for (size_t i = 0; i < 32; ++i) x[i] = {clampd((dbOf(r[32 + i]) + 54) / 44, 0, 1), 3};
  const auto& q = falling(a, x);
  ringLines(c, F, a.col, q.data(), r.data());
}

void filtHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  FiltBox F(d, v, z);
  const std::string qk = F.qk;
  const double raw = v(qk.c_str(), 1);
  std::vector<std::string> keys{"freq"};
  if (F.hasQ) keys.push_back(qk);
  // left and right: the cutoff, where the pointer is. Up and down: the resonance, by how far it moved
  o.push_back(handle("cut", F.x(F.f), F.dotY(), d.color, "Cutoff " + hzText(F.f) + (F.hasQ ? " \xC2\xB7 " + F.qp.label + " " + F.qp.format(raw) : std::string()), keys,
                     [F, qk, raw](DeviceState& s, SkPoint p, SkPoint by) {
                       s.v["freq"] = clampd(F.hz(p.x()), F.fLo, F.fHi);
                       if (F.hasQ) s.v[qk] = clampd(F.qp.fromNorm(clampd(F.qp.toNorm(raw) - by.y() / (F.B - F.T) * 1.3, 0, 1)), F.qp.lo, F.qp.hi);
                     }));
  if (F.own == "dial") {  // the Type, along the top: Low, Band, High, Notch
    const ParamDef* t = d.param("ty");
    PicHandle h = handle("type", F.L + (F.R - F.L) * (float)F.ty, F.T + 2, kSoft, "Type " + (t ? t->format(F.ty * 100) : std::string()), {"ty"},
                         [F](DeviceState& s, SkPoint p, SkPoint) { s.v["ty"] = clampd((p.x() - F.L) / (F.R - F.L), 0, 1) * 100; });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
  if (d.param("lamt")) {  // the far end of the LFO's sweep
    const double oct = std::max(.06, F.sweep / 100 * 4);
    PicHandle h = handle("sweep", F.x(F.f * std::pow(2., oct)), F.B - 2, kSoft, "LFO amount " + pct(F.sweep), {"lamt"},
                         [F](DeviceState& s, SkPoint p, SkPoint) { s.v["lamt"] = clampd(std::log2(std::max(1e-6, F.hz(p.x()) / F.f)) / 4 * 100, 0, 100); });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
}

// ================================================================================================= level in to level out
// One square for the three devices that are a line of level in against level out: the Limiter, the Gate and the Glue
// Compressor. lo..hi dB on both sides.
struct LevBox {
  float L, T, S;
  double lo, hi;
  LevBox(SkSize z, double lo_, double hi_) : lo(lo_), hi(hi_) {
    S = std::min(z.width() - 20, z.height() - 22 - 16);
    L = (z.width() - S) / 2; T = 22;
  }
  float x(double db) const { return L + S * (float)((clampd(db, lo, hi) - lo) / (hi - lo)); }
  float y(double db) const { return T + S * (float)((hi - clampd(db, lo, hi)) / (hi - lo)); }
  double atX(float px) const { return lo + clampd((px - L) / S, 0, 1) * (hi - lo); }
  double atY(float py) const { return hi - clampd((py - T) / S, 0, 1) * (hi - lo); }
};

template <class F>
void levelCurve(SkCanvas* c, const PicArgs& a, const LevBox& B, const char* title, const std::string& says, F out) {
  const SkColor col = a.col;
  for (int i = 1; i < 4; ++i) {
    const double g = B.lo + (B.hi - B.lo) * i / 4;
    vline(c, B.x(g), B.T, B.T + B.S, stroke(white(.05f), 1));
    hline(c, B.y(g), B.L, B.L + B.S, stroke(white(.05f), 1));
  }
  c->drawRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S), stroke(white(.1f), 1));
  c->drawLine(B.x(B.lo), B.y(B.lo), B.x(B.hi), B.y(B.hi), stroke(white(.16f), 1, true, 2, 3));  // no change
  SkPathBuilder p;
  for (int i = 0; i <= 160; ++i) {
    const double in = B.lo + (B.hi - B.lo) * i / 160.;
    const float X = B.x(in), Y = B.y(out(in));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->save();
  c->clipRect(SkRect::MakeXYWH(B.L, B.T, B.S, B.S));
  area(c, p, B.L, B.L + B.S, B.T + B.S, down(B.T, B.T + B.S, withAlpha(col, .30f), withAlpha(col, .02f)), stroke(col, 2));
  c->restore();
  const float w = text(c, a, title, B.L, 13, col, 9.5f, 0, true);
  text(c, a, says, B.L + w + 6, 13, white(.5f), 9);
  text(c, a, "in \xE2\x86\x92", B.L + B.S, B.T + B.S + 11, white(.32f), 8, 2);
}

// ---- Limiter
struct LimBox : LevBox {
  double gain, ceil;
  LimBox(const V& v, SkSize z) : LevBox(z, -36, 6) { gain = v("gain", 0); ceil = v("ceil", -.3); }
  double out(double in) const { return std::min(in + gain, ceil); }
};

void limPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  LimBox B(v, z);
  hline(c, B.y(B.ceil), B.L, B.L + B.S, stroke(withAlpha(kAmber, .6f), 1, true, 3, 3));
  levelCurve(c, a, B, "Level", fmt("+%.1f dB into %.1f dB", B.gain, B.ceil), [&](double in) { return B.out(in); });
}

void limHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  LimBox B(v, z);
  const double cLo = lo(d, "ceil", -12), cHi = hi(d, "ceil", 0), gLo = lo(d, "gain", 0), gHi = hi(d, "gain", 24);
  o.push_back(handle("ceil", B.x(2), B.y(B.ceil), kAmber, fmt("Ceiling %.1f dB", B.ceil), {"ceil"},
                     [B, cLo, cHi](DeviceState& s, SkPoint p, SkPoint) { s.v["ceil"] = clampd(B.atY(p.y()), cLo, cHi); }));
  const double at = -30;  // a point low on the line: lifting it is more gain
  o.push_back(handle("gain", B.x(at), B.y(B.out(at)), d.color, fmt("Gain +%.1f dB", B.gain), {"gain"},
                     [B, at, gLo, gHi](DeviceState& s, SkPoint p, SkPoint) { s.v["gain"] = clampd(B.atY(p.y()) - at, gLo, gHi); }));
}

// the engine tells {the peak behind the gain, the peak that comes out, the lowest gain}
bool limTold(const std::vector<float>& r) { return r.size() >= 3 && r[0] > kQuiet; }
void limMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const LimBox B(V{a.d, a.s}, z);
  const auto& q = falling(a, {{dbOf(a.heard->rep(0)), 40}, {-dbOf(a.heard->rep(2, 1)), 40}});
  liveSpot(c, B.x(q[0] - B.gain), B.y(q[0]), B.y(q[0] - q[1]));
  liveDb(c, a, q[1], B.L + B.S - 4, B.T + B.S - 6);
}

// ---- Gate
struct GateBox : LevBox {
  double thr, hyst, floor, ratio;
  bool expander;
  GateBox(const V& v, SkSize z) : LevBox(z, -80, 0) {
    thr = v("thr", -40); hyst = v("hyst", 4); floor = v("floor", -80); ratio = v("ratio", 2);
    expander = v.text("mode", "gate") == "expander";
  }
  double out(double in) const {
    if (in >= thr) return in;
    return expander ? std::max(in + floor, thr + (in - thr) * ratio) : in + floor;
  }
  double low() const { return std::max(-76., thr - 14); }  // where the second grab point sits on the line
};

void gatePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  GateBox B(v, z);
  c->drawRect(SkRect::MakeLTRB(B.x(-80), B.T, B.x(B.thr), B.T + B.S), fill(white(.03f)));  // closed
  vline(c, B.x(B.thr), B.T, B.T + B.S, stroke(withAlpha(a.col, .45f), 1, true, 3, 3));
  if (B.hyst > .2) vline(c, B.x(B.thr - B.hyst), B.T, B.T + B.S, stroke(withAlpha(kSoft, .4f), 1, true, 1, 3));
  levelCurve(c, a, B, B.expander ? "Expander" : "Gate", fmt("opens at %.0f dB", B.thr), [&](double in) { return B.out(in); });
}

void gateHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  GateBox B(v, z);
  const double tLo = lo(d, "thr", -80), tHi = hi(d, "thr", 0);
  o.push_back(handle("thr", B.x(B.thr), B.y(B.thr), d.color, fmt("Threshold %.1f dB", B.thr), {"thr"},
                     [B, tLo, tHi](DeviceState& s, SkPoint p, SkPoint) { s.v["thr"] = clampd(B.atX(p.x()), tLo, tHi); }));
  const double at = B.low();
  if (B.expander) {
    const double rLo = lo(d, "ratio", 1.1), rHi = hi(d, "ratio", 10);
    o.push_back(handle("ratio", B.x(at), B.y(B.out(at)), kAmber, fmt("Ratio %.1f:1", B.ratio), {"ratio"},
                       [B, at, rLo, rHi](DeviceState& s, SkPoint p, SkPoint) { s.v["ratio"] = clampd((B.thr - B.atY(p.y())) / std::max(1., B.thr - at), rLo, rHi); }));
  } else {
    const double fLo = lo(d, "floor", -80), fHi = hi(d, "floor", 0);
    o.push_back(handle("floor", B.x(at), B.y(B.out(at)), kAmber, fmt("Floor %.0f dB", B.floor), {"floor"},
                       [B, at, fLo, fHi](DeviceState& s, SkPoint p, SkPoint) { s.v["floor"] = clampd(B.atY(p.y()) - at, fLo, fHi); }));
  }
  const double hHi = hi(d, "hyst", 24);
  PicHandle h = handle("hyst", B.x(B.thr - B.hyst), B.T + B.S - 3, kSoft, fmt("Hysteresis %.1f dB: closes this much lower", B.hyst), {"hyst"},
                       [B, hHi](DeviceState& s, SkPoint p, SkPoint) { s.v["hyst"] = clampd(B.thr - B.atX(p.x()), 0, hHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// the engine tells {the level it listens to in dB, the lowest gain, whether it was open}: green while it lets the sound through
bool gateTold(const std::vector<float>& r) { return r.size() >= 3 && r[0] > -79; }
void gateMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const GateBox B(V{a.d, a.s}, z);
  const bool open = a.heard->rep(2) > .5;
  const auto& q = falling(a, {{a.heard->rep(0), 60}, {open ? 0. : -dbOf(a.heard->rep(1, 1)), 400}});
  liveSpot(c, B.x(q[0]), B.y(q[0]), B.y(q[0] - q[1]), open ? kTone : SK_ColorWHITE);
  text(c, a, open ? "open" : fmt("%.0f dB", -q[1]), B.L + B.S - 4, B.T + B.S - 6, open ? kTone : kAmber, 9.5f, 2, true);
}

// ---- Glue Compressor
struct GlueBox : LevBox {
  double thr, ratio, makeup, range;
  GlueBox(const V& v, SkSize z) : LevBox(z, -48, 12) {
    thr = v("thr", -10); makeup = v("makeup", 0); range = v("range", 24);
    ratio = std::max(1., std::atof(v.text("ratio", "4").c_str()));
  }
  double out(double in) const {  // before make-up: over the threshold along the ratio, never more than Range down
    if (in <= thr) return in;
    return std::max(in - range, thr + (in - thr) / ratio);
  }
};

void gluePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  GlueBox B(v, z);
  c->drawRect(SkRect::MakeLTRB(B.x(B.thr), B.T, B.L + B.S, B.T + B.S), fill(withAlpha(a.col, .07f)));
  vline(c, B.x(B.thr), B.T, B.T + B.S, stroke(withAlpha(a.col, .45f), 1, true, 3, 3));
  levelCurve(c, a, B, "Level", fmt("%.0f : 1 over %.0f dB", B.ratio, B.thr), [&](double in) { return B.out(in) + B.makeup; });
}

void glueHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  GlueBox B(v, z);
  const double tLo = lo(d, "thr", -40), tHi = hi(d, "thr", 0), mLo = lo(d, "makeup", 0), mHi = hi(d, "makeup", 24);
  o.push_back(handle("thr", B.x(B.thr), B.y(B.thr + B.makeup), d.color, fmt("Threshold %.1f dB", B.thr), {"thr"},
                     [B, tLo, tHi](DeviceState& s, SkPoint p, SkPoint) { s.v["thr"] = clampd(B.atX(p.x()), tLo, tHi); }));
  const double at = -42;  // a point low on the line: lifting it is more make-up
  PicHandle h = handle("makeup", B.x(at), B.y(at + B.makeup), kAmber, fmt("Make-up +%.1f dB", B.makeup), {"makeup"},
                       [B, at, mLo, mHi](DeviceState& s, SkPoint p, SkPoint) { s.v["makeup"] = clampd(B.atY(p.y()) - at, mLo, mHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// the engine tells {what it turns down in dB (0 or below), the peak in, the peak out}
bool glueTold(const std::vector<float>& r) { return r.size() >= 3 && r[1] > kQuiet; }
void glueMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const GlueBox B(V{a.d, a.s}, z);
  const auto& q = falling(a, {{dbOf(a.heard->rep(1)), 40}, {-a.heard->rep(0), 40}});
  liveSpot(c, B.x(q[0]), B.y(q[0] + B.makeup), B.y(q[0] - q[1] + B.makeup));
  liveDb(c, a, q[1], B.L + B.S - 4, B.T + B.S - 6);
}

// ================================================================================================= Drive
// One wave as it comes in (thin) and as it leaves (bold), bent by the engine's own curve with its own make-up (sat_curves.h):
// the Drive makes its sides steeper, the Bias treats its halves differently, each Curve bends in its own way. What the engine
// takes off again for the louder sound is not drawn. While sound passes the wave is as high as the sound is.
struct DriveBox {
  float L, R, T, B;
  double drive, bias, gain, push, up;
  int curve;
  static constexpr double kRest = .5;  // the example's peak: -6 dB
  DriveBox(const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 24; B = z.height() - 12;
    drive = clampd(v("drive", 30), 0, 100); bias = clampd(v("bias", 0), -100, 100);
    static const char* const N[10] = {"tube", "tape", "soft", "rational", "fuzz", "diode", "sine", "clip", "fold", "rectify"};
    const std::string m = v.text("mode", "rational");
    curve = 3;
    for (int i = 0; i < 10; ++i) if (m == N[i]) curve = i;
    gain = .05 + 1.5 * drive; push = 2 * bias / 100; up = fn_pic_al::sat::norm(curve, gain);
  }
  double out(double in) const { return (fn_pic_al::sat::fN(curve, gain * in + push) - fn_pic_al::sat::fN(curve, push)) * up; }
  float x(double t) const { return L + (R - L) * (float)t; }  // t 0..1: one wave
  float y(double v) const { return (T + B) / 2 - (B - T) / 2 * .92f * (float)clampd(v, -1.08, 1.08); }
  double side() const {  // where the wave going up has come to seven tenths of its height
    const double most = std::fabs(out(kRest));
    for (int i = 1; i < 250; ++i) if (std::fabs(out(kRest * std::sin(i / 1000. * 6.283185307))) >= .7 * most) return i / 1000.;
    return .125;
  }
  SkPath wave(double peak, bool bent) const {
    SkPathBuilder p;
    const int n = bent && curve == 8 ? 720 : 240;  // the Fold turns many times
    for (int i = 0; i <= n; ++i) {
      const double t = (double)i / n, in = peak * std::sin(t * 6.283185307);
      if (i) p.lineTo(x(t), y(bent ? out(in) : in)); else p.moveTo(x(t), y(bent ? out(in) : in));
    }
    return p.detach();
  }
};

void drivePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  DriveBox W(v, z);
  hline(c, W.y(0), W.L, W.R, stroke(white(.14f), 1));
  for (double e : {-1., 1.}) hline(c, W.y(e), W.L, W.R, stroke(white(.08f), 1, true, 2, 3));  // full scale
  if (!a.under) {
    SkPathBuilder p(W.wave(DriveBox::kRest, true));
    p.lineTo(W.R, W.y(0)).lineTo(W.L, W.y(0)).close();
    c->drawPath(p.detach(), fill(withAlpha(a.col, .14f)));
    c->drawPath(W.wave(DriveBox::kRest, false), stroke(white(.38f), 1));
    c->drawPath(W.wave(DriveBox::kRest, true), stroke(a.col, 2));
  } else {
    c->drawPath(W.wave(DriveBox::kRest, true), stroke(withAlpha(a.col, .3f), 1));  // the example the grab points stand on
  }
  std::string m = v.text("mode", "rational");
  if (const ChoiceDef* q = a.d.choice("mode")) for (auto& [id, name] : q->opts) if (id == m) m = name;
  const float w = text(c, a, "One wave", W.L, 13, a.col, 9.5f, 0, true);
  text(c, a, m + " " + pct(W.drive), W.L + w + 6, 13, white(.5f), 9);
}

void driveHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  DriveBox W(v, z);
  const double dLo = lo(d, "drive", 0), dHi = hi(d, "drive", 100), bLo = lo(d, "bias", -100), bHi = hi(d, "bias", 100);
  const double at = W.side();  // on the wave's side: up or to the left makes it steeper
  o.push_back(handle("drive", W.x(at), W.y(W.out(DriveBox::kRest * std::sin(at * 6.283185307))), d.color, "Drive " + pct(W.drive), {"drive"},
                     [W, dLo, dHi](DeviceState& s, SkPoint, SkPoint by) { s.v["drive"] = clampd(W.drive - (by.y() + by.x()) / (W.B - W.T) * 160, dLo, dHi); }));
  PicHandle h = handle("bias", W.x(.5 + W.bias / 100 * .2), W.y(0), kSoft, fmt("Bias %+.0f%%", W.bias), {"bias"},
                       [W, bLo, bHi](DeviceState& s, SkPoint, SkPoint by) { s.v["bias"] = clampd(W.bias + by.x() / (W.R - W.L) / .2 * 100, bLo, bHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}
// the engine tells {.., .., the peak of the sound that goes into the curve}: the wave at the height the sound has now
bool driveTold(const std::vector<float>& r) { return r.size() >= 3 && r[2] > .001f; }
void driveMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const DriveBox W(V{a.d, a.s}, z);
  const double peak = std::min(1.08, std::pow(10, falling(a, {{dbOf(a.heard->rep(2) / W.gain), 40}})[0] / 20));
  c->drawPath(W.wave(peak, false), stroke(white(.45f), 1));
  c->drawPath(W.wave(peak, true), stroke(a.col, 2));
}

// ================================================================================================= Chorus, Phaser
// The wave that moves the sound. The faster it is, the more waves fit the picture; the deeper, the higher they are.
struct WaveBox {
  float L, R, T, B, mid, amp;
  double rate, depth, n, waves;
  ParamDef rp;
  WaveBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 20;
    mid = (T + B) / 2; amp = (B - T) / 2 - 4;
    rate = v("rate", .5); depth = v("depth", 50);
    if (const ParamDef* p = d.param("rate")) rp = *p;
    n = rp.toNorm(rate);
    waves = 1 + 7 * n;  // one wave across the picture at the slowest, eight at the fastest
  }
  float endOfFirst() const { return L + (R - L) * (float)(1 / waves); }
  double normAt(float px) const { return clampd(((R - L) / std::max(1.f, px - L) - 1) / 7, 0, 1); }
  float top() const { return mid - amp * (float)(depth / 100); }
};

void wavePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  WaveBox W(a.d, v, z);
  const SkColor col = a.col;
  const bool tri = v.text("shape", "sine") == "triangle";
  hline(c, W.mid, W.L, W.R, stroke(white(.12f), 1, true, 2, 3));
  hline(c, W.mid - W.amp, W.L, W.R, stroke(white(.05f), 1));
  hline(c, W.mid + W.amp, W.L, W.R, stroke(white(.05f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= 240; ++i) {
    const double u = i / 240. * W.waves, ph = u - std::floor(u);
    const double s = tri ? (ph < .25 ? ph * 4 : ph < .75 ? 2 - ph * 4 : ph * 4 - 4) : std::sin(ph * 6.283185307179586);
    const float X = W.L + (W.R - W.L) * (float)(i / 240.), Y = W.mid - W.amp * (float)(W.depth / 100 * s);
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->drawPath(p.detach(), stroke(col, 2));
  // one wave, marked under the line
  hline(c, W.B + 4, W.L, W.endOfFirst(), stroke(withAlpha(kSoft, .7f), 1.5f));
  text(c, a, "one wave " + (W.rate >= 1 ? fmt("%.0f ms", 1000 / W.rate) : fmt("%.2f s", 1 / W.rate)), W.L, W.B + 15, white(.32f), 8);
  const float w = text(c, a, "Moves", W.L, 13, col, 9.5f, 0, true);
  text(c, a, fmt(W.rate >= 1 ? "%.1f Hz" : "%.2f Hz", W.rate) + " \xC2\xB7 " + pct(W.depth), W.L + w + 6, 13, white(.5f), 9);
}

void waveHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  WaveBox W(d, v, z);
  const double dLo = lo(d, "depth", 0), dHi = hi(d, "depth", 100);
  // the first crest: up and down is the depth
  o.push_back(handle("depth", W.L + (W.endOfFirst() - W.L) / 4, W.top(), d.color, "Depth " + pct(W.depth), {"depth"},
                     [W, dLo, dHi](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = clampd((W.mid - p.y()) / W.amp * 100, dLo, dHi); }));
  // the end of the first wave: pulled left the waves get shorter, which is a faster rate
  PicHandle h = handle("rate", W.endOfFirst(), W.B + 4, kSoft, fmt(W.rate >= 1 ? "Rate %.1f Hz" : "Rate %.2f Hz", W.rate), {"rate"},
                       [W](DeviceState& s, SkPoint p, SkPoint) { s.v["rate"] = clampd(W.rp.fromNorm(W.normAt(p.x())), W.rp.lo, W.rp.hi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Bitcrusher
// One wave as it comes out: held for a while (Downsample) and put on steps (Bit depth).
struct CrushBox {
  float L, R, T, B, mid, amp;
  double bits, rate;
  ParamDef bp, rp;
  CrushBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 14;
    mid = (T + B) / 2; amp = (B - T) / 2 - 3;
    bits = v("bits", 8); rate = v("rate", 1);
    if (const ParamDef* q = d.param("bits")) bp = *q;
    if (const ParamDef* q = d.param("rate")) rp = *q;
  }
  float hold() const { return std::max(1.f, (R - L) * (float)rate / 128); }  // 128 samples across the picture
  double step(double x) const {  // -1..1 on the steps of this bit depth
    const double n = std::pow(2., std::max(1., bits) - 1);
    return clampd(std::round(x * n) / n, -1, 1);
  }
  float yAt(float px) const {
    const float h = hold(), held = L + std::floor((px - L) / h) * h;
    return mid - amp * (float)step(std::sin((held - L) / (R - L) * 6.283185307179586));
  }
};

void crushPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  CrushBox C(a.d, v, z);
  hline(c, C.mid, C.L, C.R, stroke(white(.1f), 1, true, 2, 3));
  SkPathBuilder clean, p;
  for (int i = 0; i <= 96; ++i) {
    const float X = C.L + (C.R - C.L) * i / 96.f, Y = C.mid - C.amp * (float)std::sin(i / 96. * 6.283185307179586);
    if (i) clean.lineTo(X, Y); else clean.moveTo(X, Y);
  }
  c->drawPath(clean.detach(), stroke(white(.16f), 1));
  float last = C.yAt(C.L);
  p.moveTo(C.L, last);
  for (float X = C.L + 1; X <= C.R; X += 1) {  // a new height only where a held sample ends: square steps
    const float Y = C.yAt(X);
    if (Y != last) { p.lineTo(X, last); p.lineTo(X, Y); last = Y; }
  }
  p.lineTo(C.R, last);
  c->drawPath(p.detach(), stroke(a.col, 2));
  const float w = text(c, a, "Steps", C.L, 13, a.col, 9.5f, 0, true);
  text(c, a, C.bp.format(C.bits) + " \xC2\xB7 " + C.rp.format(C.rate), C.L + w + 6, 13, white(.5f), 9);
}

void crushHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  CrushBox C(d, v, z);
  const float x = C.L + (C.R - C.L) * .25f;
  // up: more bits (finer steps). Right: held longer (coarser in time)
  o.push_back(handle("steps", x, C.yAt(x), d.color, C.bp.label + " " + C.bp.format(C.bits) + " \xC2\xB7 " + C.rp.label + " " + C.rp.format(C.rate), {"bits", "rate"},
                     [C](DeviceState& s, SkPoint, SkPoint by) {
                       s.v["bits"] = clampd(std::round(C.bp.fromNorm(clampd(C.bp.toNorm(C.bits) - by.y() / (C.B - C.T) * 1.2, 0, 1))), C.bp.lo, C.bp.hi);
                       s.v["rate"] = clampd(std::round(C.rp.fromNorm(clampd(C.rp.toNorm(C.rate) + by.x() / (C.R - C.L) * 1.2, 0, 1))), C.rp.lo, C.rp.hi);
                     }));
}

// ================================================================================================= De-Esser
// What is taken away when an "s" comes: a dip at the band (Split) or the whole sound down (Wide), at most Max reduction.
struct DeessBox {
  float L, R, T, B;
  double f, q, range, fLo, fHi, rLo, rHi, qLo, qHi;
  bool split;
  DeessBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 20;
    f = v("freq", 6500); q = v("q", 1.5); range = v("range", 12);
    fLo = lo(d, "freq", 2000); fHi = hi(d, "freq", 14000); rLo = lo(d, "range", 1); rHi = hi(d, "range", 24);
    qLo = lo(d, "q", .4); qHi = hi(d, "q", 5);
    split = v.text("mode", "wide") == "split";
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 1000, 20000) / 1000) / std::log(20.)); }
  double hz(float px) const { return 1000 * std::pow(20., clampd((px - L) / (R - L), 0, 1)); }
  float y(double db) const { return T + 8 + (B - T - 8) * (float)(clampd(-db, 0, 26) / 26); }
  double dbAt(float py) const { return -clampd((py - T - 8) / (B - T - 8), 0, 1) * 26; }
  double half() const { return .7 / std::max(.1, q); }  // half the band's width in octaves
  double bell(double hz) const { const double o = std::log2(hz / f) / half(); return std::exp(-.69 * o * o); }  // 1 at the middle, 1/2 at the band's edge
};

void deessPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  DeessBox D(a.d, v, z);
  for (double hz : {2000., 5000., 10000.}) {
    vline(c, D.x(hz), D.T, D.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 5000 ? "2k" : hz < 10000 ? "5k" : "10k", D.x(hz) + 2, D.B + 11, white(.24f), 8);
  }
  hline(c, D.y(0), D.L, D.R, stroke(white(.14f), 1, true, 2, 3));
  // the band it listens to
  c->drawRect(SkRect::MakeLTRB(D.x(D.f * std::pow(2., -D.half())), D.T, D.x(D.f * std::pow(2., D.half())), D.B), fill(withAlpha(a.col, .08f)));
  SkPathBuilder p;
  for (int i = 0; i <= 120; ++i) {
    const double hz = 1000 * std::pow(20., i / 120.);
    const float X = D.x(hz), Y = D.y(-D.range * (D.split ? D.bell(hz) : 1));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  c->drawPath(p.detach(), stroke(a.col, 2));
  const float w = text(c, a, "Takes away", D.L, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("up to %.0f dB at ", D.range) + hzText(D.f), D.L + w + 6, 13, white(.5f), 9);
}

void deessHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  DeessBox D(d, v, z);
  o.push_back(handle("band", D.x(D.f), D.y(-D.range), d.color, "Cutoff " + hzText(D.f) + fmt(" \xC2\xB7 Max reduction %.0f dB", D.range), {"freq", "range"},
                     [D](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["freq"] = clampd(D.hz(p.x()), D.fLo, D.fHi);
                       s.v["range"] = clampd(-D.dbAt(p.y()), D.rLo, D.rHi);
                     }));
  // the band's right edge: further from the middle is a wider band
  PicHandle h = handle("width", D.x(D.f * std::pow(2., D.half())), D.B - 3, kSoft, fmt("Band width %.1f", D.q), {"q"},
                       [D](DeviceState& s, SkPoint p, SkPoint) { s.v["q"] = clampd(.7 / std::max(.02, std::log2(D.hz(p.x()) / D.f)), D.qLo, D.qHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// the engine tells {what it turns down in dB (0 or below), the level of the band it listens to in dB}: the dip as deep as it is now
bool deessTold(const std::vector<float>& r) { return r.size() >= 2 && r[1] > -90; }
void deessMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const DeessBox D(a.d, V{a.d, a.s}, z);
  const double now = falling(a, {{-a.heard->rep(0), 60}})[0];
  if (now < .05) return;
  SkPathBuilder p;
  for (int i = 0; i <= 80; ++i) {
    const double hz = 1000 * std::pow(20., i / 80.);
    const float X = D.x(hz), Y = D.y(-now * (D.split ? D.bell(hz) : 1));
    if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
  }
  area(c, p, D.L, D.R, D.y(0), fill(withAlpha(kAmber, .3f)), stroke(kAmber, 1.5f));
  liveDb(c, a, now, D.R - 2, D.B - 6);
}

// ================================================================================================= Transient Shaper
// One hit: its first spike (Attack) and what rings after it (Sustain), thin as it came in, bold as it goes out.
struct TransBox {
  float L, R, T, B;
  double att, sus;
  TransBox(const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 14;
    att = v("attack", 0); sus = v("sustain", 0);
  }
  double env(double t, double a, double s) const {  // t 0..1 across the picture
    if (t < .08) return (t / .08) * (.45 * (1 + a / 100) + .5 * (1 + .8 * s / 100));
    const double u = t - .08;
    return .45 * (1 + a / 100) * std::exp(-u / .035) + .5 * (1 + .8 * s / 100) * std::exp(-u / .38);
  }
  float x(double t) const { return L + (R - L) * (float)t; }
  float y(double e) const { return B - (B - T) * (float)clampd(e / 1.85, 0, 1); }
};

void transPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  TransBox X(v, z);
  hline(c, X.B, X.L, X.R, stroke(white(.12f), 1));
  SkPathBuilder was, now;
  for (int i = 0; i <= 140; ++i) {
    const double t = i / 140.;
    if (i) { was.lineTo(X.x(t), X.y(X.env(t, 0, 0))); now.lineTo(X.x(t), X.y(X.env(t, X.att, X.sus))); }
    else { was.moveTo(X.x(t), X.y(0)); now.moveTo(X.x(t), X.y(0)); }
  }
  c->drawPath(was.detach(), stroke(white(.22f), 1, true, 2, 3));
  area(c, now, X.L, X.R, X.B, down(X.T, X.B, withAlpha(a.col, .3f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  const float w = text(c, a, "One hit", X.L, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("attack %+.0f%% \xC2\xB7 sustain %+.0f%%", X.att, X.sus), X.L + w + 6, 13, white(.5f), 9);
}

void transHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  TransBox X(v, z);
  const double aLo = lo(d, "attack", -100), aHi = hi(d, "attack", 100), sLo = lo(d, "sustain", -100), sHi = hi(d, "sustain", 100);
  o.push_back(handle("attack", X.x(.08), X.y(X.env(.08, X.att, X.sus)), d.color, fmt("Attack %+.0f%%", X.att), {"attack"},
                     [X, aLo, aHi](DeviceState& s, SkPoint, SkPoint by) { s.v["attack"] = clampd(X.att - by.y() / (X.B - X.T) * 400, aLo, aHi); }));
  PicHandle h = handle("sustain", X.x(.42), X.y(X.env(.42, X.att, X.sus)), kAmber, fmt("Sustain %+.0f%%", X.sus), {"sustain"},
                       [X, sLo, sHi](DeviceState& s, SkPoint, SkPoint by) { s.v["sustain"] = clampd(X.sus - by.y() / (X.B - X.T) * 600, sLo, sHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Utility
// The sound as a beam from the listener: how far it reaches is the gain, where it points the pan, how wide it fans the
// width.
struct UtilBox {
  float cx, by, rad;
  double gain, pan, width;
  ParamDef gp;
  double wHi;
  UtilBox(const DeviceDef& d, const V& v, SkSize z) {
    cx = z.width() / 2; by = z.height() - 16; rad = std::min(z.width() / 2 - 12, z.height() - 16 - 28);
    gain = v("gain", 0); pan = v("pan", 0); width = v("width", 100);
    if (const ParamDef* q = d.param("gain")) gp = *q;
    wHi = hi(d, "width", 400);
  }
  double aim() const { return pan * .87; }                       // radians off straight ahead (50 degrees at the end)
  double fan() const { return width / wHi * 1.05; }              // half the fan's angle (60 degrees at the widest)
  float reach() const { return rad * (float)clampd(gp.toNorm(gain), 0, 1); }
  SkPoint at(double ang, float r) const { return {cx + r * (float)std::sin(ang), by - r * (float)std::cos(ang)}; }
};

void utilPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  UtilBox U(a.d, v, z);
  for (float k : {1.f, .625f}) {  // full reach, and 0 dB
    SkPathBuilder arc;
    for (int i = 0; i <= 40; ++i) { const SkPoint q = U.at(-1.5708 + 3.1416 * i / 40., U.rad * k); if (i) arc.lineTo(q); else arc.moveTo(q); }
    c->drawPath(arc.detach(), stroke(white(k == 1 ? .1f : .16f), 1, k != 1, 2, 3));
  }
  hline(c, U.by, U.cx - U.rad, U.cx + U.rad, stroke(white(.12f), 1));
  c->drawLine(U.cx, U.by, U.cx, U.by - U.rad, stroke(white(.06f), 1));
  text(c, a, "L", U.cx - U.rad, U.by + 11, white(.3f), 8);
  text(c, a, "R", U.cx + U.rad, U.by + 11, white(.3f), 8, 2);
  const bool mono = v.text("mono", "0") == "1" || v.text("mono", "") == "true";
  const double fan = mono ? 0 : U.fan();
  const float r = std::max(4.f, U.reach());
  SkPathBuilder p;
  p.moveTo(U.cx, U.by);
  for (int i = 0; i <= 24; ++i) p.lineTo(U.at(U.aim() - fan + 2 * fan * i / 24., r));
  p.close();
  const SkPath beam = p.detach();
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, 0, z.width(), U.by));
  c->drawPath(beam, fill(withAlpha(a.col, .22f)));
  c->drawPath(beam, stroke(a.col, 1.5f));
  c->restore();
  if (const int low = std::atoi(v.text("bmf", "0").c_str()); low > 0 && !mono) {  // the bass stays one narrow beam
    const SkPoint q = U.at(U.aim(), r * .45f);
    c->drawLine(U.cx, U.by, q.x(), q.y(), stroke(kTone, 4));
    text(c, a, fmt("mono below %d Hz", low), U.cx, U.by + 11, withAlpha(kTone, .9f), 8.5f, 1);
  }
  if (const double t = v("tone", 0); std::fabs(t) >= .5) {  // what the Tone takes away: a small curve over the foot, left the lows, right the highs
    const float x0 = U.cx - U.rad, x1 = U.cx + U.rad, y0 = U.by - 13, at = (float)(t < 0 ? 1 + t / 100 * .9 : t / 100 * .9);
    const float X = x0 + (x1 - x0) * at, bend = 16;
    SkPathBuilder q;
    if (t < 0) q.moveTo(x0, y0).lineTo(X - bend, y0).quadTo(X, y0, X + bend * .6f, U.by);
    else q.moveTo(x1, y0).lineTo(X + bend, y0).quadTo(X, y0, X - bend * .6f, U.by);
    c->save();
    c->clipRect(SkRect::MakeLTRB(x0, y0 - 2, x1, U.by));
    c->drawPath(q.detach(), stroke(kTone, 1.5f));
    c->restore();
  }
  const float w = text(c, a, "Beam", 10, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("%+.1f dB \xC2\xB7 ", U.gain) + (std::fabs(U.pan) < .005 ? std::string("centre") : fmt("%.0f%% %s", std::fabs(U.pan) * 100, U.pan < 0 ? "left" : "right")) + " \xC2\xB7 " + pct(U.width), 10 + w + 6, 13, white(.5f), 9);
}

void utilHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  UtilBox U(d, v, z);
  const float r = std::max(4.f, U.reach());
  const SkPoint tip = U.at(U.aim(), r);
  const double pLo = lo(d, "pan", -1), pHi = hi(d, "pan", 1), wLo = lo(d, "width", 0);
  o.push_back(handle("aim", tip.x(), tip.y(), d.color, fmt("Gain %+.1f dB \xC2\xB7 Pan %+.0f%%", U.gain, U.pan * 100), {"gain", "pan"},
                     [U, pLo, pHi](DeviceState& s, SkPoint p, SkPoint) {
                       const double dx = p.x() - U.cx, dy = std::max(1., (double)(U.by - p.y()));
                       s.v["pan"] = clampd(std::atan2(dx, dy) / .87, pLo, pHi);
                       s.v["gain"] = clampd(U.gp.fromNorm(clampd(std::sqrt(dx * dx + dy * dy) / U.rad, 0, 1)), U.gp.lo, U.gp.hi);
                     }));
  // the fan's right edge, a little inside the tip: pulled away from the middle of the beam it gets wider
  const SkPoint edge = U.at(U.aim() + U.fan(), r * .7f);
  PicHandle h = handle("width", edge.x(), edge.y(), kSoft, "Width " + pct(U.width), {"width"},
                       [U, wLo](DeviceState& s, SkPoint p, SkPoint) {
                         const double ang = std::atan2(p.x() - U.cx, std::max(1., (double)(U.by - p.y())));
                         s.v["width"] = clampd((ang - U.aim()) / 1.05 * U.wHi, wLo, U.wHi);
                       });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Comb and Resonator
// The pitches it rings at (or cuts, as a notch): the first one is the Pitch, their height the Feedback, and they get
// lower towards the Damping.
struct CombBox {
  float L, R, T, B;
  double f, fb, damp, fLo, fHi, dLo, dHi;
  bool notch;
  CombBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    f = v("freq", 220); fb = v("fb", 85); damp = v("damp", 8000);
    fLo = lo(d, "freq", 20); fHi = hi(d, "freq", 5000); dLo = lo(d, "damp", 200); dHi = hi(d, "damp", 20000);
    notch = v.text("mode", "res") == "notch";
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  double tall(double hz) const { return std::fabs(fb) / 100 / std::sqrt(1 + (hz / damp) * (hz / damp)); }
  float y(double h) const { return notch ? T + (B - T) * (float)clampd(h, 0, 1) : B - (B - T) * (float)clampd(h, 0, 1); }
  double first() const { return fb < 0 ? f / 2 : f; }  // turned-round feedback rings an octave lower, on the odd ones only
  double gap() const { return f; }
};

void combPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  CombBox C(a.d, v, z);
  for (double hz : {100., 1000., 10000.}) {
    vline(c, C.x(hz), C.T, C.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", C.x(hz) + 2, C.B + 11, white(.24f), 8);
  }
  hline(c, C.notch ? C.T : C.B, C.L, C.R, stroke(white(.14f), 1));
  int n = 0;
  for (double hz = C.first(); hz < 20000 && n < 400; hz += C.gap(), ++n) {
    const float X = C.x(hz);
    if (n > 24 && X - C.x(hz - C.gap()) < 1.2f) {  // too close to tell apart: one soft block to the end
      c->drawRect(SkRect::MakeLTRB(X, std::min(C.y(C.tall(hz)), C.y(0)), C.R, std::max(C.y(C.tall(hz)), C.y(0))), fill(withAlpha(a.col, .25f)));
      break;
    }
    c->drawLine(X, C.y(0), X, C.y(C.tall(hz)), stroke(withAlpha(a.col, n == 0 ? 1.f : .7f), n == 0 ? 2.5f : 1.5f));
  }
  vline(c, C.x(C.damp), C.T, C.B, stroke(withAlpha(kSoft, .4f), 1, true, 2, 3));
  const float w = text(c, a, C.notch ? "Cuts at" : "Rings at", C.L, 13, a.col, 9.5f, 0, true);
  text(c, a, hzText(C.f) + fmt(" \xC2\xB7 feedback %+.0f%%", C.fb), C.L + w + 6, 13, white(.5f), 9);
}

void combHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  CombBox C(d, v, z);
  const double sign = C.fb < 0 ? -1 : 1, k = C.fb < 0 ? 2 : 1;
  o.push_back(handle("tooth", C.x(C.first()), C.y(C.tall(C.first())), d.color, "Pitch " + hzText(C.f) + fmt(" \xC2\xB7 Feedback %+.0f%%", C.fb), {"freq", "fb"},
                     [C, sign, k](DeviceState& s, SkPoint p, SkPoint) {
                       const double f = clampd(C.hz(p.x()) * k, C.fLo, C.fHi);
                       const double h = clampd(C.notch ? (p.y() - C.T) / (C.B - C.T) : (C.B - p.y()) / (C.B - C.T), 0, 1);
                       s.v["freq"] = f;
                       s.v["fb"] = clampd(sign * h * std::sqrt(1 + (f / k / C.damp) * (f / k / C.damp)) * 100, -100, 100);
                     }));
  PicHandle h = handle("damp", C.x(C.damp), C.notch ? C.T + 3 : C.B - 3, kSoft, "Damping " + hzText(C.damp), {"damp"},
                       [C](DeviceState& s, SkPoint p, SkPoint) { s.v["damp"] = clampd(C.hz(p.x()), C.dLo, C.dHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= bands
// The spectrum in parts with lines between them that can be moved (Multiband Dynamics, Stereo Imager, OTT's fixed three).
struct Bands {
  float L, R, T, B;
  int n = 3;
  double xs[3] = {0, 0, 0};
  Bands(SkSize z, float top = 38, float foot = 20) { L = 12; R = z.width() - 12; T = top; B = z.height() - foot; }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float left(int i) const { return i == 0 ? L : x(xs[i - 1]); }
  float right(int i) const { return i == n - 1 ? R : x(xs[i]); }
  float mid(int i) const { return (left(i) + right(i)) / 2; }
  SkColor col(int i) const { return n == 4 ? (i < 2 ? kBand[i] : i == 2 ? kTone : kBand[2]) : kBand[i]; }  // four parts: a green one between
};
void splitLines(const DeviceDef& d, const Bands& G, const char* const* keys, const char* const* names, std::vector<PicHandle>& o) {
  for (int i = 0; i + 1 < G.n; ++i) {
    const std::string k = keys[i];
    const double a = lo(d, k.c_str(), 20), b = hi(d, k.c_str(), 20000);
    PicHandle h = handle(k, G.x(G.xs[i]), G.B, SK_ColorWHITE, std::string(names[i]) + " " + hzText(G.xs[i]), {k},
                         [G, k, a, b](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd(G.hz(p.x()), a, b); });
    h.look = PicHandle::Line; h.y1 = G.T;
    o.push_back(h);
  }
}

// ---- Multiband Dynamics: per band the threshold (the bar's top; above it the sound is squeezed, darker with a higher
// ratio) and the gain (the mark). Middle and sides: two parts and no lines.
struct MbandBox : Bands {
  double t[3], r[3], g[3];
  bool ms;
  MbandBox(const V& v, SkSize z) : Bands(z) {
    ms = v.text("mode", "multi") == "ms";
    n = ms ? 2 : 3;
    xs[0] = v("x1", 200); xs[1] = v("x2", 2500);
    if (ms) xs[0] = 632;  // the middle of the picture
    static const char* tk[3] = {"t1", "t2", "t3"}; static const char* rk[3] = {"r1", "r2", "r3"}; static const char* gk[3] = {"g1", "g2", "g3"};
    for (int i = 0; i < 3; ++i) { t[i] = v(tk[i], -24); r[i] = v(rk[i], 2); g[i] = v(gk[i], 0); }
  }
  float ty(double db) const { return B - (B - T) * (float)((clampd(db, -60, 0) + 60) / 60); }
  double tAt(float py) const { return clampd((B - py) / (B - T), 0, 1) * 60 - 60; }
  float gy(double db) const { return B - (B - T) * (float)((clampd(db, -12, 12) + 12) / 24); }
  double gAt(float py) const { return clampd((B - py) / (B - T), 0, 1) * 24 - 12; }
};

void mbandPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  MbandBox M(v, z);
  static const char* nm3[3] = {"Low", "Mid", "High"};
  static const char* nm2[2] = {"Middle", "Sides"};
  text(c, a, "Squeezed above", M.L, 13, a.col, 9.5f, 0, true);
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  for (int i = 0; i < M.n; ++i) {
    const float l = M.left(i) + 2, r = M.right(i) - 2, mid = (l + r) / 2, top = M.ty(M.t[i]);
    const SkColor col = M.col(i);
    c->drawRRect(cornered(SkRect::MakeLTRB(l, M.T, r, M.B), 3), fill(withAlpha(col, .05f)));
    c->drawRect(SkRect::MakeLTRB(l, M.T, r, top), fill(withAlpha(col, .08f + .3f * (float)(1 - 1 / std::max(1., M.r[i])))));
    hline(c, top, l, r, stroke(col, 2));
    hline(c, M.gy(M.g[i]), mid + 3, mid + 21, stroke(white(.75f), 1.5f));
    if (r - l > 34) {
      text(c, a, M.ms ? nm2[i] : nm3[i], mid, M.T - 5, col, 9, 1, true);
      text(c, a, fmt("%.0f dB", M.t[i]), mid, M.B + 11, white(.4f), 8, 1);
    }
  }
}

void mbandHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  MbandBox M(v, z);
  static const char* tk[3] = {"t1", "t2", "t3"}; static const char* gk[3] = {"g1", "g2", "g3"};
  static const char* nm3[3] = {"Low", "Mid", "High"}; static const char* nm2[2] = {"Middle", "Sides"};
  for (int i = 0; i < M.n; ++i) {
    const float mid = M.mid(i);
    const std::string k = tk[i], g = gk[i], nm = M.ms ? nm2[i] : nm3[i];
    o.push_back(handle(k, mid - 12, M.ty(M.t[i]), M.col(i), nm + fmt(" threshold %.1f dB", M.t[i]), {k},
                       [M, k](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = M.tAt(p.y()); }));
    PicHandle h = handle(g, mid + 12, M.gy(M.g[i]), SK_ColorWHITE, nm + fmt(" gain %+.1f dB", M.g[i]), {g},
                         [M, g](DeviceState& s, SkPoint p, SkPoint) { s.v[g] = M.gAt(p.y()); });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
  if (!M.ms) {
    static const char* xk[2] = {"x1", "x2"}; static const char* xn[2] = {"Low split", "High split"};
    splitLines(d, M, xk, xn, o);
  }
}

// ---- Stereo Imager: four parts, each as wide as its box is tall (the thin line is 100 %, as it came in).
// Multiband and OTT: the engine tells {each band's gain change in dB, each band's peak}. A bar for the sound at the band's left
// edge; from the band's gain mark the way it is moved now, amber down and green up
bool bandsTold(const std::vector<float>& r) { return r.size() >= 6 && std::max({r[3], r[4], r[5]}) > kQuiet; }
template <class Box>
void bandsMove(SkCanvas* c, const PicArgs& a, const Box& M, float markX) {
  const Heard& h = *a.heard;
  const auto& q = falling(a, {{dbOf(h.rep(3)), 40}, {dbOf(h.rep(4)), 40}, {dbOf(h.rep(5)), 40}});
  for (int i = 0; i < M.n; ++i) {
    const float l = M.left(i) + 4, mid = (M.left(i) + M.right(i)) / 2 + markX;
    liveBar(c, l, M.B, M.B - (M.B - M.T) * (float)((clampd(q[(size_t)i], -60, 0) + 60) / 60), white(.85f));
    const double by = h.rep((size_t)i);
    const float y0 = M.gy(M.g[i]), y1 = std::clamp(M.gy(M.g[i] + by), M.T, M.B);
    if (std::fabs(y1 - y0) < 1) continue;
    c->drawRect(SkRect::MakeLTRB(mid - 4, std::min(y0, y1), mid + 4, std::max(y0, y1)), fill(withAlpha(by < 0 ? kAmber : kTone, .85f)));
  }
}
void mbandMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) { bandsMove(c, a, MbandBox(V{a.d, a.s}, z), 12); }

struct ImagerBox : Bands {
  double w[4];
  bool bmono;
  ImagerBox(const V& v, SkSize z) : Bands(z) {
    n = 4;
    xs[0] = v("x1", 120); xs[1] = v("x2", 1000); xs[2] = v("x3", 6000);
    static const char* wk[4] = {"w1", "w2", "w3", "w4"};
    for (int i = 0; i < 4; ++i) w[i] = v(wk[i], 100);
    bmono = v.text("bmono", "0") == "1" || v.text("bmono", "") == "true";
  }
  float cy() const { return (T + B) / 2; }
  float half(double pc) const { return (B - T) / 2 * (float)clampd(pc / 200, 0, 1); }
  double shown(int i) const { return i == 0 && bmono ? 0 : w[i]; }
};

void imagerPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  ImagerBox M(v, z);
  static const char* nm[4] = {"Low", "Low mid", "High mid", "High"};
  text(c, a, "Width per band", M.L, 13, a.col, 9.5f, 0, true);
  hline(c, M.cy(), M.L, M.R, stroke(white(.12f), 1));
  hline(c, M.cy() - M.half(100), M.L, M.R, stroke(white(.14f), 1, true, 2, 3));
  hline(c, M.cy() + M.half(100), M.L, M.R, stroke(white(.14f), 1, true, 2, 3));
  for (int i = 0; i < 4; ++i) {
    const float l = M.left(i) + 2, r = M.right(i) - 2, mid = (l + r) / 2, h = std::max(1.f, M.half(M.shown(i)));
    const SkColor col = M.col(i);
    c->drawRRect(cornered(SkRect::MakeLTRB(l, M.T, r, M.B), 3), fill(withAlpha(col, .04f)));
    c->drawRRect(cornered(SkRect::MakeLTRB(l, M.cy() - h, r, M.cy() + h), 3), fill(withAlpha(col, .3f)));
    hline(c, M.cy() - h, l, r, stroke(col, 2));
    hline(c, M.cy() + h, l, r, stroke(withAlpha(col, .6f), 1.5f));
    if (r - l > 40) text(c, a, nm[i], mid, M.T - 5, col, 9, 1, true);
    if (r - l > 26) text(c, a, i == 0 && M.bmono ? std::string("mono") : pct(M.w[i]), mid, M.B + 11, white(.4f), 8, 1);
  }
}

void imagerHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  ImagerBox M(v, z);
  static const char* wk[4] = {"w1", "w2", "w3", "w4"};
  static const char* nm[4] = {"Low", "Low-mid", "High-mid", "High"};
  for (int i = 0; i < 4; ++i) {
    const std::string k = wk[i];
    const double top = hi(d, k.c_str(), 200);
    o.push_back(handle(k, M.mid(i), M.cy() - M.half(M.w[i]), M.col(i), std::string(nm[i]) + " width " + pct(M.w[i]), {k},
                       [M, k, top](DeviceState& s, SkPoint p, SkPoint) { s.v[k] = clampd((M.cy() - p.y()) / ((M.B - M.T) / 2) * 200, 0, top); }));
  }
  static const char* xk[3] = {"x1", "x2", "x3"}; static const char* xn[3] = {"Split 1", "Split 2", "Split 3"};
  splitLines(d, M, xk, xn, o);
}

// ---- OTT: the loud is pressed down from above and the quiet lifted from below, in three bands with a gain each.
struct OttBox : Bands {
  double depth, up, dn, g[3];
  OttBox(const V& v, SkSize z) : Bands(z, 38, 14) {
    n = 3;
    xs[0] = 120; xs[1] = 2500;
    depth = v("depth", 100); up = v("up", 70); dn = v("down", 75);
    g[0] = v("lo", 0); g[1] = v("mid", 0); g[2] = v("hi", 0);
  }
  float room() const { return (B - T) * .42f; }  // how far a line can come in from its edge
  float topY(double pc) const { return T + room() * (float)clampd(pc / 100, 0, 1); }
  float botY(double pc) const { return B - room() * (float)clampd(pc / 100, 0, 1); }
  float gy(double db) const { return (T + B) / 2 - (B - T) * .2f * (float)(clampd(db, -12, 12) / 12); }
  double gAt(float py) const { return clampd(((T + B) / 2 - py) / ((B - T) * .2f), -1, 1) * 12; }
};

void ottPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  OttBox M(v, z);
  static const char* nm[3] = {"Low", "Mid", "High"};
  const float k = (float)(M.depth / 100), top = M.topY(M.dn * k), bot = M.botY(M.up * k);
  const float w = text(c, a, "Squashed", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("down %.0f%% \xC2\xB7 up %.0f%%", M.dn * k, M.up * k), M.L + w + 6, 13, white(.5f), 9);
  for (int i = 0; i < 3; ++i) {
    const float l = M.left(i) + 2, r = M.right(i) - 2, mid = (l + r) / 2;
    const SkColor col = M.col(i);
    c->drawRRect(cornered(SkRect::MakeLTRB(l, M.T, r, M.B), 3), fill(withAlpha(col, .05f)));
    c->drawRRect(cornered(SkRect::MakeLTRB(l, top, r, bot), 3), fill(withAlpha(col, .28f)));
    hline(c, M.gy(M.g[i]), mid - 10, mid + 10, stroke(white(.8f), 1.5f));
    if (r - l > 30) text(c, a, nm[i], mid, M.T - 5, col, 9, 1, true);
  }
  hline(c, top, M.L, M.R, stroke(a.col, 2));
  hline(c, bot, M.L, M.R, stroke(a.col, 2));
}

void ottHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  OttBox M(v, z);
  const float k = (float)std::max(.05, M.depth / 100);
  o.push_back(handle("down", M.L + 14, M.topY(M.dn * k), d.color, "Downward " + pct(M.dn), {"down"},
                     [M, k](DeviceState& s, SkPoint p, SkPoint) { s.v["down"] = clampd((p.y() - M.T) / M.room() / k * 100, 0, 100); }));
  o.push_back(handle("up", M.L + 14, M.botY(M.up * k), d.color, "Upward " + pct(M.up), {"up"},
                     [M, k](DeviceState& s, SkPoint p, SkPoint) { s.v["up"] = clampd((M.B - p.y()) / M.room() / k * 100, 0, 100); }));
  static const char* gk[3] = {"lo", "mid", "hi"}; static const char* nm[3] = {"Low", "Mid", "High"};
  for (int i = 0; i < 3; ++i) {
    const std::string g = gk[i];
    PicHandle h = handle(g, M.mid(i), M.gy(M.g[i]), SK_ColorWHITE, std::string(nm[i]) + fmt(" %+.1f dB", M.g[i]), {g},
                         [M, g](DeviceState& s, SkPoint p, SkPoint) { s.v[g] = M.gAt(p.y()); });
    h.look = PicHandle::Ring;
    h.reach = 9;
    o.push_back(h);
  }
}

void ottMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) { bandsMove(c, a, OttBox(V{a.d, a.s}, z), 0); }

// ================================================================================================= Sidechain
// The level over two pumps: it drops on the beat by the Depth and is back after the Shape's part of the note (dev_side.h's curve).
struct SideBox {
  float L, R, T, B;
  double depth, shape, sLo, sHi;
  SideBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 14;
    depth = v("depth", 80); shape = v("shape", 45);
    sLo = lo(d, "shape", 5); sHi = hi(d, "shape", 100);
  }
  double back() const { return clampd(shape / 100, .05, 1); }  // the part of a pump until it is back
  double level(double ph) const { const double u = ph < back() ? 1 - ph / back() : 0; return 1 - depth / 100 * u * u; }
  float x(double beats) const { return L + (R - L) * (float)(beats / 2); }
  float y(double lv) const { return B - (B - T) * .94f * (float)clampd(lv, 0, 1); }
};

void sidePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  SideBox S(a.d, v, z);
  hline(c, S.B, S.L, S.R, stroke(white(.12f), 1));
  hline(c, S.y(1), S.L, S.R, stroke(white(.14f), 1, true, 2, 3));
  for (int b = 0; b <= 2; ++b) vline(c, S.x(b), S.T, S.B, stroke(white(b == 1 ? .1f : .05f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= 200; ++i) {
    const double t = i / 100., ph = t >= 2 ? 1 : t - std::floor(t);
    if (i && ph == 0) p.lineTo(S.x(t), S.y(S.level(1)));  // the end of the beat before the drop
    if (i) p.lineTo(S.x(t), S.y(S.level(ph))); else p.moveTo(S.x(t), S.y(S.level(ph)));
  }
  area(c, p, S.L, S.R, S.B, down(S.T, S.B, withAlpha(a.col, .3f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  const float w = text(c, a, "Pump", S.L, 13, a.col, 9.5f, 0, true);
  text(c, a, "every " + v.text("sync", "1/4") + " note \xC2\xB7 down " + pct(S.depth), S.L + w + 6, 13, white(.5f), 9);  // two pumps are drawn
}

void sideHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  SideBox S(d, v, z);
  const double dLo = lo(d, "depth", 0), dHi = hi(d, "depth", 100);
  o.push_back(handle("depth", S.x(0) + 4, S.y(1 - S.depth / 100), d.color, "Depth " + pct(S.depth), {"depth"},
                     [S, dLo, dHi](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = clampd((1 - (S.B - p.y()) / ((S.B - S.T) * .94f)) * 100, dLo, dHi); }));
  PicHandle h = handle("shape", S.x(S.back()), S.y(1), kSoft, "Shape " + pct(S.shape) + ": back after this part of the beat", {"shape"},
                       [S](DeviceState& s, SkPoint p, SkPoint) { s.v["shape"] = clampd((p.x() - S.L) / (S.R - S.L) * 200, S.sLo, S.sHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// the engine tells the lowest gain of the last moment: that place on the way back up of the first pump
bool sideTold(const std::vector<float>& r) { return !r.empty() && r[0] < .995f; }
void sideMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const SideBox S(a.d, V{a.d, a.s}, z);
  const double gone = 1 - clampd(a.heard->rep(0, 1), 0, 1), depth = std::max(.01, S.depth / 100);
  const double ph = gone < .005 ? 1 : S.back() * (1 - std::sqrt(clampd(gone / depth, 0, 1)));
  liveSpot(c, S.x(ph), S.y(1), S.y(1 - gone));
  liveDb(c, a, -dbOf(1 - gone), S.R - 2, S.B - 6);
}

// ================================================================================================= Frequency Shifter
// A sound's partials, thin where they were and bold where they go: every one moves by the same number of Hz.
struct FshBox {
  float L, R, T, B;
  double shift, lfo, moved, sLo, sHi, lHi;
  bool down;
  FshBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    shift = v("shift", 0); lfo = v("lfoDepth", 0);
    sLo = lo(d, "shift", -2000); sHi = hi(d, "shift", 2000); lHi = hi(d, "lfoDepth", 1000);
    down = v.text("dir", "up") == "down";
    moved = down ? -shift : shift;
  }
  float x(double hz) const { return L + (R - L) * (float)clampd(hz / 4400, 0, 1); }
  double hz(float px) const { return clampd((px - L) / (R - L), 0, 1) * 4400; }
  float y(double h) const { return B - (B - T) * (float)clampd(h, 0, 1); }
  static double tall(int k) { return .92 / std::sqrt((double)k); }
};

void fshPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  FshBox F(a.d, v, z);
  hline(c, F.B, F.L, F.R, stroke(white(.12f), 1));
  for (double hz : {1000., 2000., 3000., 4000.}) {
    vline(c, F.x(hz), F.B, F.B + 3, stroke(white(.2f), 1));
    text(c, a, fmt("%.0fk", hz / 1000), F.x(hz), F.B + 12, white(.24f), 8, 1);
  }
  if (F.lfo > 1) c->drawRect(SkRect::MakeLTRB(F.x(400 + F.moved - F.lfo), F.T, F.x(400 + F.moved + F.lfo), F.B), fill(withAlpha(kSoft, .12f)));
  for (int k = 1; k <= 9; ++k) {
    const double f = 400. * k, to = f + F.moved;
    c->drawLine(F.x(f), F.B, F.x(f), F.y(F.tall(k)), stroke(white(.2f), 1));
    if (to > 0 && to < 4400) c->drawLine(F.x(to), F.B, F.x(to), F.y(F.tall(k)), stroke(withAlpha(a.col, k == 1 ? 1.f : .75f), k == 1 ? 2.5f : 1.5f));
    else if (to <= 0 && -to < 4400) c->drawLine(F.x(-to), F.B, F.x(-to), F.y(F.tall(k) * .6), stroke(withAlpha(a.col, .35f), 1.5f, true, 2, 2));  // through zero: it comes back mirrored
  }
  const float w = text(c, a, "Moves by", F.L, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("%+.0f Hz", F.moved) + (F.lfo > 1 ? fmt(" \xC2\xB1 %.0f Hz", F.lfo) : std::string()), F.L + w + 6, 13, white(.5f), 9);
}

void fshHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  FshBox F(d, v, z);
  const double sign = F.down ? -1 : 1;
  const double at = clampd(400 + F.moved, 30, 4370);
  o.push_back(handle("shift", F.x(at), F.y(FshBox::tall(1)), d.color, fmt("Shift %+.0f Hz", F.shift), {"shift"},
                     [F, sign](DeviceState& s, SkPoint, SkPoint by) { s.v["shift"] = clampd(F.shift + sign * by.x() / (F.R - F.L) * 4400, F.sLo, F.sHi); }));
  PicHandle h = handle("lfo", F.x(clampd(at + std::max(40., F.lfo), 0, 4400)), F.B - 3, kSoft, fmt("LFO depth %.0f Hz", F.lfo), {"lfoDepth"},
                       [F](DeviceState& s, SkPoint, SkPoint by) { s.v["lfoDepth"] = clampd(F.lfo + by.x() / (F.R - F.L) * 4400, 0, F.lHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Pitch & Formant
// A voice: its partials (the pitch) under the shape of the mouth (the formants). Each can move without the other.
struct PshBox {
  float L, R, T, B;
  double pitch, fine, formant;
  bool keep;
  PshBox(const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    pitch = v("pitch", 0); fine = v("fine", 0); formant = v("formant", 0);
    const std::string k = v.text("keep", "0");
    keep = k == "1" || k == "true";
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 60, 12000) / 60) / std::log(200.)); }
  double hz(float px) const { return 60 * std::pow(200., clampd((px - L) / (R - L), 0, 1)); }
  float y(double h) const { return B - (B - T) * (float)clampd(h, 0, 1); }
  double f0() const { return 150 * std::pow(2., (pitch + fine / 100) / 12); }
  double mouth() const { return std::pow(2., (formant + (keep ? 0 : pitch + fine / 100)) / 12); }  // not kept: the mouth moves with the pitch
  static double shape(double hz, double k) {  // two formants
    auto bump = [&](double f, double w, double g) { const double o = std::log2(hz / (f * k)) / w; return g * std::exp(-o * o); };
    return clampd(.12 + bump(700, .55, .8) + bump(2400, .45, .55), 0, 1);
  }
};

void pshPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  PshBox P(v, z);
  hline(c, P.B, P.L, P.R, stroke(white(.12f), 1));
  for (double hz : {100., 1000., 10000.}) {
    vline(c, P.x(hz), P.B, P.B + 3, stroke(white(.2f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", P.x(hz) + 2, P.B + 11, white(.24f), 8);
  }
  SkPathBuilder was, now;
  for (int i = 0; i <= 120; ++i) {
    const double hz = 60 * std::pow(200., i / 120.);
    if (i) { was.lineTo(P.x(hz), P.y(PshBox::shape(hz, 1))); now.lineTo(P.x(hz), P.y(PshBox::shape(hz, P.mouth()))); }
    else { was.moveTo(P.x(hz), P.y(PshBox::shape(hz, 1))); now.moveTo(P.x(hz), P.y(PshBox::shape(hz, P.mouth()))); }
  }
  c->drawPath(was.detach(), stroke(white(.2f), 1, true, 2, 3));
  int n = 0;
  for (double f = P.f0(); f < 12000 && n < 80; f += P.f0(), ++n) {
    if (f < 60) continue;
    c->drawLine(P.x(f), P.B, P.x(f), P.y(PshBox::shape(f, P.mouth())), stroke(withAlpha(a.col, n == 0 ? 1.f : .6f), n == 0 ? 2.5f : 1.2f));
  }
  c->drawPath(now.detach(), stroke(kSoft, 1.5f));
  const float w = text(c, a, "Voice", P.L, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("pitch %+.0f \xC2\xB7 formant %+.0f", P.pitch, P.formant), P.L + w + 6, 13, white(.5f), 9);
}

void pshHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  PshBox P(v, z);
  const double pLo = lo(d, "pitch", -24), pHi = hi(d, "pitch", 24), fLo = lo(d, "formant", -12), fHi = hi(d, "formant", 12);
  o.push_back(handle("pitch", P.x(P.f0()), P.y(PshBox::shape(P.f0(), P.mouth())), d.color, fmt("Pitch %+.0f semitones", P.pitch), {"pitch"},
                     [P, pLo, pHi](DeviceState& s, SkPoint p, SkPoint) { s.v["pitch"] = clampd(std::round(12 * std::log2(P.hz(p.x()) / 150) - P.fine / 100), pLo, pHi); }));
  const double peak = 700 * P.mouth(), follow = P.keep ? 0 : P.pitch + P.fine / 100;
  PicHandle h = handle("formant", P.x(peak), P.y(PshBox::shape(peak, P.mouth())), kSoft, fmt("Formant %+.0f", P.formant), {"formant"},
                       [P, follow, fLo, fHi](DeviceState& s, SkPoint p, SkPoint) { s.v["formant"] = clampd(std::round(12 * std::log2(P.hz(p.x()) / 700) - follow), fLo, fHi); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Resonance Suppressor
// A sound with peaks that stick out, thin as it came in and bold as it goes out: between the two limits the peaks are
// pressed towards the smooth line, further with more Depth.
struct ResBox {
  float L, R, T, B;
  double depth, lo_, hi_, a1, b1, a2, b2;
  ResBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    depth = v("depth", 50); lo_ = v("lo", 80); hi_ = v("hi", 12000);
    a1 = lo(d, "lo", 20); b1 = hi(d, "lo", 2000); a2 = lo(d, "hi", 1000); b2 = hi(d, "hi", 20000);
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float y(double h) const { return B - (B - T) * (float)clampd(h, 0, 1); }
  static double smooth(double hz) { return .62 - .11 * std::log2(std::max(20., hz) / 100) / 3; }
  static double peaks(double hz) {  // what sticks out of the smooth line
    static const double f[6] = {180, 420, 950, 2100, 3600, 7000}, g[6] = {.16, .3, .2, .34, .22, .18};
    double s = 0;
    for (int i = 0; i < 6; ++i) { const double o = std::log2(hz / f[i]) / .1; s += g[i] * std::exp(-o * o); }
    return s;
  }
  double out(double hz) const { return smooth(hz) + peaks(hz) * (hz >= lo_ && hz <= hi_ ? 1 - depth / 100 * .9 : 1); }
  float depthY() const { return y(.98) + (y(ResBox::smooth(1000)) - y(.98)) * (float)(depth / 100); }  // from the top down to the smooth line
};

void resPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  ResBox M(a.d, v, z);
  for (double hz : {100., 1000., 10000.}) {
    vline(c, M.x(hz), M.T, M.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", M.x(hz) + 2, M.B + 11, white(.24f), 8);
  }
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  c->drawRect(SkRect::MakeLTRB(M.x(M.lo_), M.T, M.x(M.hi_), M.B), fill(withAlpha(a.col, .06f)));
  SkPathBuilder was, now;
  for (int i = 0; i <= 240; ++i) {
    const double hz = 20 * std::pow(1000., i / 240.);
    const float X = M.x(hz);
    if (i) { was.lineTo(X, M.y(ResBox::smooth(hz) + ResBox::peaks(hz))); now.lineTo(X, M.y(M.out(hz))); }
    else { was.moveTo(X, M.y(ResBox::smooth(hz) + ResBox::peaks(hz))); now.moveTo(X, M.y(M.out(hz))); }
  }
  c->drawPath(was.detach(), stroke(white(.25f), 1));
  area(c, now, M.L, M.R, M.B, down(M.T, M.B, withAlpha(a.col, .25f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  hline(c, M.depthY(), M.x(M.lo_), M.x(M.hi_), stroke(withAlpha(kAmber, .7f), 1, true, 3, 3));
  const float w = text(c, a, "Peaks pressed", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, pct(M.depth), M.L + w + 6, 13, white(.5f), 9);
}

void resHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  ResBox M(d, v, z);
  const float top = M.y(.98), span = M.y(ResBox::smooth(1000)) - top;
  o.push_back(handle("depth", (M.x(M.lo_) + M.x(M.hi_)) / 2, M.depthY(), kAmber, "Depth " + pct(M.depth), {"depth"},
                     [top, span](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = clampd((p.y() - top) / span * 100, 0, 100); }));
  PicHandle l = handle("lo", M.x(M.lo_), M.B, SK_ColorWHITE, "Low limit " + hzText(M.lo_), {"lo"},
                       [M](DeviceState& s, SkPoint p, SkPoint) { s.v["lo"] = clampd(M.hz(p.x()), M.a1, M.b1); });
  l.look = PicHandle::Line; l.y1 = M.T;
  o.push_back(l);
  PicHandle h = handle("hi", M.x(M.hi_), M.B, SK_ColorWHITE, "High limit " + hzText(M.hi_), {"hi"},
                       [M](DeviceState& s, SkPoint p, SkPoint) { s.v["hi"] = clampd(M.hz(p.x()), M.a2, M.b2); });
  h.look = PicHandle::Line; h.y1 = M.T;
  o.push_back(h);
}

// the engine tells {the peak pressed most, all of them on average} in dB: how far down they are pressed now, the smooth line = by
// the most that Max allows
bool resTold(const std::vector<float>& r) { return r.size() >= 2 && r[0] < -.1f; }
void resMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const ResBox M(a.d, v, z);
  const double now = falling(a, {{-a.heard->rep(0), 40}})[0];
  if (now < .1) return;
  const float top = M.y(.98), y = top + (M.y(ResBox::smooth(1000)) - top) * (float)clampd(now / std::max(1., v("max", 18)), 0, 1);
  c->drawRect(SkRect::MakeLTRB(M.x(M.lo_), top, M.x(M.hi_), y), fill(withAlpha(kAmber, .16f)));
  hline(c, y, M.x(M.lo_), M.x(M.hi_), stroke(kAmber, 2));
  liveDb(c, a, now, M.x(M.hi_) - 4, M.B - 6);
}

// ================================================================================================= Tape Stop
// The tape's speed over time once it is switched on: it falls to a stop within the Stop time (dev_modulation.h: the
// square of what is left). The other effects of this device have no time to set, so they show their speed only.
// Under it the row of steps that say when it is on.
std::vector<int> stopSteps(const DeviceState& s);  // its row of steps: further down, with the other step editor
void stopStepsPaint(SkCanvas* c, SkSize z, const PicArgs& a);

struct StopBox {
  float L, R, T, B;
  double stop, lo_, hi_, hit, beats;
  int curve;
  std::string fx;
  StopBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 46;  // under it the times, then the row of steps
    stop = v("stop", 400); lo_ = lo(d, "stop", 40); hi_ = hi(d, "stop", 2000);
    fx = v.text("fx", "tape");
    curve = fn_pic_al::tape::curveOf(v.text("curve", "even")); hit = v("hit", -60);
    const std::string r = v.text("rate", "1/8");
    beats = r == "1 bar" ? 4 : 4. / std::max(1, std::atoi(r.c_str() + 2));
  }
  double stepMs() const { return beats * 500; }  // drawn as at 120 beats a minute
  float x(double ms) const { return L + (R - L) * (float)clampd(ms / 2200, 0, 1); }
  double ms(float px) const { return clampd((px - L) / (R - L), 0, 1) * 2200; }
  float y(double speed) const { return B - (B - T) * .46f * (float)clampd(speed, 0, 2); }  // normal speed in the middle, double at the top
};

void stopPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  StopBox S(a.d, v, z);
  hline(c, S.B, S.L, S.R, stroke(white(.12f), 1));
  hline(c, S.y(1), S.L, S.R, stroke(white(.14f), 1, true, 2, 3));
  text(c, a, "1\xC3\x97", S.R, S.y(1) - 3, white(.28f), 8, 2);
  for (double t : {500., 1000., 1500., 2000.}) {
    vline(c, S.x(t), S.B, S.B + 3, stroke(white(.2f), 1));
    text(c, a, fmt("%.1f s", t / 1000), S.x(t), S.B + 12, white(.24f), 8, 1);
  }
  SkPathBuilder p;
  std::string says;
  if (S.fx == "tape") {
    for (int i = 0; i <= 80; ++i) {
      const double t = S.stop * i / 80., left = 1 - i / 80.;
      if (i) p.lineTo(S.x(t), S.y(left * left)); else p.moveTo(S.x(t), S.y(1));
    }
    p.lineTo(S.R, S.y(0));
    says = "stops in " + msText(S.stop / 1000);
  } else {
    const double sp = S.fx == "half" ? .5 : S.fx == "double" ? 2 : 1;
    if (S.fx == "stutter") {
      for (int i = 0; i < 8; ++i) { const float x0 = S.L + (S.R - S.L) * i / 8.f, x1 = x0 + (S.R - S.L) / 8.f - 4; p.moveTo(x0, S.y(1)); p.lineTo(x1, S.y(1)); }
    } else if (S.fx == "rev" && S.curve) {  // the speed on the way back, from step to step
      const double step = S.stepMs();
      for (double t0 = 0; t0 < 2200; t0 += step)  // each step is its own line, so all of them look the same
        for (int i = 0; i <= 16; ++i) {
          const double t = t0 + step * i / 16;
          if (t > 2200) break;
          const float y = S.y(fn_pic_al::tape::pace(S.curve, std::min(i / 16., .9999)));
          const float x = S.x(t) + 1 - i / 8.f;  // a small gap between two
          if (i) p.lineTo(x, y); else p.moveTo(x, y);
        }
    } else { p.moveTo(S.L, S.y(sp)); p.lineTo(S.R, S.y(sp)); }
    says = S.fx == "half" ? "half speed" : S.fx == "double" ? "double speed" : S.fx == "rev" ? (S.hit > -60 ? "backwards, from " + fmt("%.0f dB", S.hit) : "backwards") : "the same piece again and again";
  }
  c->drawPath(p.detach(), stroke(a.col, 2));
  bool lit = false;
  for (int q : stopSteps(a.s)) lit = lit || q;
  const float w = text(c, a, "Speed", S.L, 13, a.col, 9.5f, 0, true);
  text(c, a, lit ? says : "no step is lit: click one below", S.L + w + 6, 13, white(.5f), 9);
  stopStepsPaint(c, z, a);
}

void stopHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  StopBox S(d, v, z);
  if (S.fx != "tape") return;
  o.push_back(handle("stop", S.x(S.stop), S.y(0), d.color, "Stop time " + msText(S.stop / 1000), {"stop"},
                     [S](DeviceState& s, SkPoint p, SkPoint) { s.v["stop"] = clampd(std::round(S.ms(p.x())), S.lo_, S.hi_); }));
}

// the engine tells {is it on now, the tape's speed}: the dot runs down the curve with the tape, amber is the speed it has lost
bool stopTold(const std::vector<float>& r) { return r.size() >= 2 && r[0] > .5f && r[1] != 0; }
void stopMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const StopBox S(a.d, V{a.d, a.s}, z);
  LiveKept& k = liveKept(a);
  if (k.v.empty() || a.heard->now - k.t > .2) k.v = {a.heard->now};  // when it came on
  k.t = a.heard->now;
  const double speed = a.heard->rep(1);
  if (S.fx == "tape") return liveSpot(c, S.x(S.stop * (1 - std::sqrt(clampd(speed, 0, 1)))), S.y(1), S.y(speed));
  float x = S.x(std::fmod((a.heard->now - k.v[0]) * 1000, 2200));
  if (speed < 0) x = S.L + S.R - x;  // backwards
  const float y = S.y(std::fabs(speed));
  liveSpot(c, x, std::min(y, S.y(1)) == y ? y : S.y(1), y);
}

// ================================================================================================= Bounce Delay
// Every bounce at its real time and level (dev_dly2.h, BounceDelay::taps): the gaps shrink like a falling ball's,
// the Fade lowers each one a little more, the pan sweep carries them from one side to the other.
struct BounceBox {
  float L, R, T, B, pC;
  int n = 2, quiet = 0, lead = 0;  // the bounce the Fade lowers most, and the loudest one
  double t[24], g[24], pan[24];
  double time, bounce, decay, win = .25, tLo, tHi, bLo, bHi, dHi;
  bool freeTime, steady;
  BounceBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; pC = z.height() - 30; B = pC - 14;
    time = v("time", 500); bounce = v("bounce", 70); decay = v("decay", 22);
    tLo = lo(d, "time", 20); tHi = hi(d, "time", 2000); bLo = lo(d, "bounce", 30); bHi = hi(d, "bounce", 95); dHi = hi(d, "decay", 60);
    n = (int)std::lround(clampd(v("taps", 10), 2, 24));
    const std::string shape = v.text("shape", "faster"), sync = v.text("sync", "free"), fit = v.text("fit", "first");
    steady = shape == "steady";
    const double beats = noteBeats(sync);
    freeTime = beats <= 0;
    const double e = steady ? 1 : clampd(bounce / 100, .2, .97);
    const double T0 = clampd(freeTime ? time / 1000 : beats * 60 / std::max(20., picTempo()), .01, 6);
    double d0 = T0, gaps[24];
    if (fit == "round") { double sum = 0; for (int k = 0; k < n; ++k) sum += std::pow(e, k); d0 = T0 / sum; }
    for (int k = 0; k < n; ++k) gaps[k] = d0 * std::pow(e, k);
    const bool slower = shape == "slower";
    if (slower) for (int k = 0; k < n / 2; ++k) std::swap(gaps[k], gaps[n - 1 - k]);
    const double dec = clampd(decay, 0, 60) / 100, ps = clampd(v("pan", 60), -100, 100) / 100;
    double at = 0;
    for (int k = 0; k < n; ++k) {
      at += gaps[k];
      t[k] = at; g[k] = std::pow(1 - dec * .9, slower ? n - 1 - k : k); pan[k] = ps * ((double)k / (n - 1) * 2 - 1);
    }
    quiet = slower ? 0 : n - 1; lead = slower ? n - 1 : 0;
    while (win < t[n - 1] * 1.04 && win < 200) win *= 2;
  }
  float x(double s) const { return L + (R - L) * (float)(s / win); }
  float y(double lv) const { return B - (B - T) * .92f * (float)clampd(lv, 0, 1); }
};

void bouncePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  BounceBox M(a.d, v, z);
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  for (int i = 1; i <= 3; ++i) {
    const double s = M.win * i / 4;
    vline(c, M.x(s), M.T, M.B + 3, stroke(white(.05f), 1));
    text(c, a, msText(s), M.x(s) + 2, z.height() - 6, white(.24f), 8);
  }
  c->drawRRect(cornered(SkRect::MakeLTRB(M.L - 1, M.y(1), M.L + 3, M.B), 2), fill(white(a.under ? .25f : .85f)));  // the sound itself
  hline(c, M.pC, M.L, M.R, stroke(white(.08f), 1));  // under it: where each bounce stands, left above the line, right below
  text(c, a, "L", M.R - 1, M.pC - 3, white(.24f), 7, 2);
  text(c, a, "R", M.R - 1, M.pC + 9, white(.24f), 7, 2);
  for (int k = 0; k < M.n; ++k) {
    const float X = M.x(M.t[k]);
    c->drawRect(SkRect::MakeLTRB(X - 1.5f, M.y(M.g[k]), X + 1.5f, M.B), fill(withAlpha(a.col, .35f + .6f * (float)M.g[k])));
    c->drawCircle(X, M.pC + 7 * (float)M.pan[k], 1.8f, fill(withAlpha(a.col, .8f)));
  }
  const float w = text(c, a, "Bounces", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("%d \xC2\xB7 over ", M.n) + msText(M.t[M.n - 1]), M.L + w + 6, 13, white(.5f), 9);
}

// while it sounds: what went in travels along the time and lights every bounce it comes to
void bounceMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const BounceBox M(a.d, V{a.d, a.s}, z);
  const Past& p = past(a, M.t[M.n - 1] + .1);
  liveTrail(c, p, M.L, M.x(M.t[M.n - 1]), M.B, 11, false, [&](float px) { return (px - M.L) / (M.R - M.L) * M.win; });
  liveLight(c, p, SkRect::MakeLTRB(M.L - 1, M.y(1), M.L + 3, M.B), 0);
  for (int k = 0; k < M.n; ++k) {
    const float X = M.x(M.t[k]);
    liveLight(c, p, SkRect::MakeLTRB(X - 1.5f, M.y(M.g[k]), X + 1.5f, M.B), M.t[k]);
    if (const double on = p.lit(M.t[k]); on > .02) c->drawCircle(X, M.pC + 7 * (float)M.pan[k], 1.8f + 1.4f * (float)on, fill(white((float)on)));
  }
}
double bounceWaits(const DeviceDef& d, const DeviceState& s) {
  const BounceBox M(d, V{d, s}, SkSize::Make(236, 202));
  double gap = M.t[0];
  for (int k = 1; k < M.n; ++k) gap = std::max(gap, M.t[k] - M.t[k - 1]);
  return gap + .5;
}

void bounceHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  BounceBox M(d, v, z);
  if (M.freeTime) {  // every bounce's time grows with the Time, so the grabbed one follows the pointer
    const float x0 = std::max(M.L + 3, M.x(M.t[M.lead]));
    o.push_back(handle("time", M.x(M.t[M.lead]), M.y(M.g[M.lead]), d.color, "Time " + msText(M.time / 1000), {"time"},
                       [M, x0](DeviceState& s, SkPoint p, SkPoint) { s.v["time"] = clampd(M.time * (p.x() - M.L) / (x0 - M.L), M.tLo, M.tHi); }));
  }
  std::vector<std::string> keys{"decay"};
  if (!M.steady) keys.push_back("bounce");
  PicHandle h = handle("fade", M.x(M.t[M.quiet]), M.y(M.g[M.quiet]), kSoft,
                       "Fade " + pct(M.decay) + (M.steady ? "" : " \xC2\xB7 bounciness " + pct(M.bounce)), keys,
                       [M](DeviceState& s, SkPoint p, SkPoint mv) {
                         const double lv = clampd((M.B - p.y()) / ((M.B - M.T) * .92f), .001, 1);  // the level this bounce should have
                         s.v["decay"] = clampd((1 - std::pow(lv, 1. / (M.n - 1))) / .9 * 100, 0, M.dHi);
                         if (!M.steady) s.v["bounce"] = clampd(M.bounce + mv.x() * .35, M.bLo, M.bHi);
                       });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// ================================================================================================= Blur
// One hit and its copies (dev_fx2.h, Blur): four lines play it again after the Size, spread apart by the Blur, and
// what they give goes round again as loud as the Hold says.
struct BlurBox {
  float L, R, T, B;
  double size, blur, hold, sp, win = .25, sLo, sHi;
  static constexpr double kLine[4] = {1, 1.31, 1.73, 2.07};
  BlurBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    size = v("size", .35); blur = v("blur", 70); hold = v("hold", 40);
    sLo = lo(d, "size", .03); sHi = hi(d, "size", 1.5);
    sp = .25 + clampd(blur, 0, 100) / 100 * .75;
    while (win < size * (1 + 1.07 * sp) * 2.05 && win < 16) win *= 2;
  }
  double at(int j) const { return size * (1 + (kLine[j] - 1) * sp); }
  float x(double s) const { return L + (R - L) * (float)clampd(s / win, 0, 1); }
  float y(double lv) const { return B - (B - T) * .92f * (float)clampd(lv, 0, 1); }
  double again() const { return .78 * hold / 99; }  // how high the second round stands
  // the copies, the quietest round first: when, how loud, half its width, how dense its colour is
  template <class F>
  void copies(F&& f) const {
    auto one = [&](double s, double lv, float half, float al) { if (s <= win && lv >= .01) f(s, SkRect::MakeLTRB(x(s) - half, y(lv), x(s) + half, B), al); };
    const double h = hold / 99;
    for (int i = 0; i < 4; ++i)
      for (int j = i; j < 4; ++j) {
        for (int k = j; k < 4; ++k) one(at(i) + at(j) + at(k), .78 * h * h, .75f, .3f);  // the third round
        one(at(i) + at(j), .78 * h, 1, .55f);
      }
    for (int j = 0; j < 4; ++j) one(at(j), .78, 1.5f, .95f);
  }
};

void blurPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  BlurBox M(a.d, v, z);
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  for (int i = 1; i <= 3; ++i) {
    const double s = M.win * i / 4;
    vline(c, M.x(s), M.T, M.B + 3, stroke(white(.05f), 1));
    text(c, a, msText(s), M.x(s) + 2, M.B + 11, white(.24f), 8);
  }
  c->drawRRect(cornered(SkRect::MakeLTRB(M.L - 1, M.y(1), M.L + 3, M.B), 2), fill(white(a.under ? .25f : .85f)));
  M.copies([&](double, const SkRect& r, float al) { c->drawRect(r, fill(withAlpha(a.col, al))); });
  const float w = text(c, a, "Smear", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, "after " + msText(M.size) + " \xC2\xB7 held " + pct(M.hold), M.L + w + 6, 13, white(.5f), 9);
}

// while it sounds: what went in travels along the time and lights every copy it comes to
void blurMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const BlurBox M(a.d, V{a.d, a.s}, z);
  const Past& p = past(a, M.win + .1);
  liveTrail(c, p, M.L, M.R, M.B, 11, false, [&](float px) { return (px - M.L) / (M.R - M.L) * M.win; });
  liveLight(c, p, SkRect::MakeLTRB(M.L - 1, M.y(1), M.L + 3, M.B), 0);
  M.copies([&](double s, const SkRect& r, float al) { liveLight(c, p, r, s, al); });
}
double blurWaits(const DeviceDef& d, const DeviceState& s) { return BlurBox(d, V{d, s}, SkSize::Make(216, 202)).at(3) + .5; }

void blurHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  BlurBox M(d, v, z);
  const float x0 = std::max(M.L + 3, M.x(M.at(0)));
  o.push_back(handle("size", M.x(M.at(0)), M.y(.78), d.color, "Size " + msText(M.size), {"size"},
                     [M, x0](DeviceState& s, SkPoint p, SkPoint) { s.v["size"] = clampd(M.size * (p.x() - M.L) / (x0 - M.L), M.sLo, M.sHi); }));
  PicHandle b = handle("blur", M.x(M.at(3)), M.y(.78), kSoft, "Blur " + pct(M.blur) + ": how far apart the copies are", {"blur"},
                       [M](DeviceState& s, SkPoint p, SkPoint) {
                         const double part = ((p.x() - M.L) / (M.R - M.L) * M.win / M.size - 1) / 1.07;
                         s.v["blur"] = clampd((part - .25) / .75 * 100, 0, 100);
                       });
  b.look = PicHandle::Ring;
  b.reach = 9;
  o.push_back(b);
  o.push_back(handle("hold", M.x(2 * M.at(0)), M.y(M.again()), kAmber, "Hold " + pct(M.hold) + ": how loud it goes round again", {"hold"},
                     [M](DeviceState& s, SkPoint p, SkPoint) { s.v["hold"] = clampd((M.B - p.y()) / ((M.B - M.T) * .92f) / .78 * 99, 0, 99); }));
}

// ================================================================================================= Clouds
// The last two seconds of sound, the newest at the right. Every dash is a grain: where it is read (Position, spread
// out by the Scatter), how long it is (Size), how high it plays (Pitch, spread out by Pitch random). The places are
// made up the same way every time, so the picture stands still (dev_cld.h: Scatter is half a second each way at
// 100 %, Pitch random an octave). Grains at one pitch stand in five rows close together, only to be seen apart.
struct CloudBox {
  float L, R, T, B;
  double pos, size, pitch, scat, pj, rev, dens;
  CloudBox(const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 20;
    pos = v("pos", 400); size = v("size", 120); pitch = v("pitch", 0); dens = v("dens", 20);
    scat = clampd(v("scat", 30), 0, 100); pj = clampd(v("pj", 0), 0, 100) / 100; rev = clampd(v("rev", 0), 0, 100) / 100;
  }
  float x(double msBack) const { return R - (R - L) * (float)(clampd(msBack, 0, 2000) / 2000); }
  double ms(float px) const { return clampd((R - px) / (R - L), 0, 1) * 2000; }
  float y(double st) const { return (T + B) / 2 - (B - T) / 2 * .92f * (float)(clampd(st, -24, 24) / 24); }
  double st(float py) const { return ((T + B) / 2 - py) / ((B - T) / 2 * .92f) * 24; }
  float len() const { return std::max(2.f, (R - L) * (float)(size / 2000)); }
  // the grains: where each is read (ms ago), its place, whether it plays backwards and a die from 0 to 1
  template <class F>
  void grains(F&& f) const {
    auto rnd = [](int i, double k) { const double s = std::sin(i * 12.9898 + k) * 43758.5453; return s - std::floor(s); };
    const int n = (int)clampd(std::lround(6 + dens * .3), 6, 36);
    for (int i = 0; i < n; ++i) {
      const double at = clampd(pos + (rnd(i, 1.7) * 2 - 1) * scat * 5, 0, 2000), st = pitch + (rnd(i, 4.1) * 2 - 1) * pj * 12;
      const bool back = rnd(i, 7.3) < rev;  // read backwards
      f(at, SkPoint{x(at), y(st) + (float)((i % 5) - 2) * 4}, back, rnd(i, 9.9));  // five rows, so that grains at one pitch do not hide each other
    }
  }
};

void cloudPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  CloudBox M(v, z);
  hline(c, M.y(0), M.L, M.R, stroke(white(.1f), 1));
  for (int st : {-12, 12}) hline(c, M.y(st), M.L, M.R, stroke(white(.04f), 1));
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  text(c, a, "2 s ago", M.L, M.B + 11, white(.24f), 8);
  text(c, a, "now", M.R, M.B + 11, white(.24f), 8, 2);
  const float half = (M.R - M.L) * (float)(M.scat * 5 / 2000);  // Scatter: half a second each way at 100 %
  c->drawRect(SkRect::MakeLTRB(std::max(M.L, M.x(M.pos) - half), M.T, std::min(M.R, M.x(M.pos) + half), M.B), fill(withAlpha(a.col, .07f)));
  SkPaint dash = stroke(a.col, 2.5f);
  dash.setStrokeCap(SkPaint::kRound_Cap);
  M.grains([&](double, SkPoint p, bool back, double die) {
    dash.setColor(withAlpha(back ? kSoft : a.col, .3f + .4f * (float)die));
    c->drawLine(p.x(), p.y(), std::min(M.R, p.x() + M.len()), p.y(), dash);
  });
  dash.setColor(white(.9f));  // the grain you hold
  c->drawLine(M.x(M.pos), M.y(M.pitch), std::min(M.R, M.x(M.pos) + M.len()), M.y(M.pitch), dash);
  const float w = text(c, a, "Grains", M.L, 13, a.col, 9.5f, 0, true);
  const std::string fz = v.text("freeze", "");
  text(c, a, fz == "1" || fz == "true" ? std::string("held") : fmt("%.0f a second \xC2\xB7 ", M.dens) + msText(M.pos / 1000) + " back", M.L + w + 6, 13, white(.5f), 9);
}

// while it sounds: the last two seconds that went in, moving to the left, and every grain as bright as what it reads. Held, the
// two seconds stand still where nobody tells them any more, so all grains are as bright as the held sound is loud
void cloudMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const CloudBox M(v, z);
  const Past& p = past(a, 2.1);
  const std::string fz = v.text("freeze", "");
  const bool held = fz == "1" || fz == "true";
  if (!held) liveTrail(c, p, M.L, M.R, M.B, 24, false, [&](float px) { return M.ms(px) / 1000; });
  SkPaint dash = stroke(SK_ColorWHITE, 2.5f);
  dash.setStrokeCap(SkPaint::kRound_Cap);
  M.grains([&](double at, SkPoint q, bool, double) {
    const double on = held ? litOf(a.heard->rep(0)) : p.lit(at / 1000);
    if (on < .02) return;
    dash.setColor(white(.85f * (float)on));
    c->drawLine(q.x(), q.y(), std::min(M.R, q.x() + M.len()), q.y(), dash);
  });
}
double cloudWaits(const DeviceDef&, const DeviceState&) { return 2.5; }  // a grain can read what came in two seconds ago

void cloudHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  CloudBox M(v, z);
  const double zLo = lo(d, "size", 10), zHi = hi(d, "size", 500), pHi = hi(d, "pos", 2000);
  const float xp = M.x(M.pos);
  o.push_back(handle("grain", xp, M.y(M.pitch), d.color, "Position " + msText(M.pos / 1000) + fmt(" \xC2\xB7 pitch %+.0f", M.pitch), {"pos", "pitch"},
                     [M, pHi](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["pos"] = clampd(std::round(M.ms(p.x())), 0, pHi);
                       s.v["pitch"] = clampd(std::round(M.st(p.y())), -24, 24);
                     }));
  PicHandle g = handle("size", std::min(M.R, xp + M.len()), M.y(M.pitch), SK_ColorWHITE, "Size " + msText(M.size / 1000), {"size"},
                       [M, xp, zLo, zHi](DeviceState& s, SkPoint p, SkPoint) { s.v["size"] = clampd((p.x() - xp) / (M.R - M.L) * 2000, zLo, zHi); });
  g.look = PicHandle::Ring;
  g.reach = 8;
  o.push_back(g);
  PicHandle e = handle("scat", std::max(M.L, xp - (M.R - M.L) * (float)(M.scat * 5 / 2000)), M.B, kSoft, "Scatter " + pct(M.scat), {"scat"},
                       [M, xp](DeviceState& s, SkPoint p, SkPoint) { s.v["scat"] = clampd((xp - p.x()) / (M.R - M.L) * 2000 / 5, 0, 100); });
  e.look = PicHandle::Line;
  e.y1 = M.T;
  o.push_back(e);
}

// ================================================================================================= Pitch Correction
// A voice that sings two notes a little off (thin), and where the correction takes it (bold). The lines across are
// the notes of the scale: the voice is pulled to the nearest one, as fast as the Retune speed says (dev_stft.h:
// each moment it closes the part 1 - exp(-time / speed) of what is left) and as far as the Correction amount.
// Own notes: twelve clicked by hand instead of the scale (the row under the voice; `cus`, and `mask` from C up). With none
// of them lit the engine takes every note, so the picture lights them all.
int ownNotes(const DeviceState& s) {  // bit 0 = C; -1: none kept
  auto it = s.nest.find("mask");
  if (it == s.nest.end() || !it->second.arr() || it->second.size() < 12) return -1;
  int m = 0;
  for (size_t i = 0; i < 12; ++i) {
    const fm::Value x = it->second.at(i);
    if (x.isBool() ? x.boolean() : x.isNum() && x.num() != 0) m |= 1 << i;
  }
  return m;
}
bool ownNotesOn(const V& v) { return v.text("cus", "0") == "1" && ownNotes(v.s) >= 0; }
int scaleMask(const V& v) {  // the notes of Key and Scale, bit 0 = C
  const ScaleNotes n(std::atoi(v.text("key", "0").c_str()), v.text("scaleN", "chrom"));
  int m = 0;
  for (int i = 0; i < 12; ++i) if (n.in(i)) m |= 1 << i;
  return m;
}
int tuneMask(const V& v) {
  if (!ownNotesOn(v)) return scaleMask(v);
  const int m = ownNotes(v.s);
  return m ? m : 0xfff;
}
void setOwnNotes(DeviceState& s, int m) {
  std::vector<fm::Value> x;
  for (int i = 0; i < 12; ++i) x.push_back(fm::Value::boolean((m >> i) & 1));
  s.nest["mask"] = fm::makeArr(std::move(x));
}

struct TuneBox {
  float L, R, T, B, nT, nB;  // nT, nB: the row of twelve notes
  double speed, amount, tune, sLo, sHi;
  ScaleNotes notes;
  static constexpr int kN = 180;
  static constexpr double kLen = .6, kTurn = .25;  // seconds shown, and when the second note starts
  double out[kN + 1];
  TuneBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 34; nT = z.height() - 25; nB = z.height() - 9;
    speed = v("speed", 20); amount = v("amount", 100); tune = v("tune", 0);
    sLo = lo(d, "speed", 1); sHi = hi(d, "speed", 200);
    notes.mask = tuneMask(v);
    double shift = 0;
    for (int i = 0; i <= kN; ++i) {  // the same small steps the engine takes
      const double t = kLen * i / kN, want = (goal(sung(t)) - sung(t)) * amount / 100;
      shift += (want - shift) * (speed <= 1 ? 1 : 1 - std::exp(-kLen / kN * 1000 / speed));
      out[i] = sung(t) + shift;
    }
  }
  static double sung(double t) {
    const double u = clampd((t - kTurn) / .03, 0, 1), g = u * u * (3 - 2 * u);  // a short slide into the second note
    return 60.36 + (62.38 - 60.36) * g + .09 * std::sin(t * 38);  // never across the middle between two notes
  }
  double goal(double st) const { return notes.nearest(st - tune / 100) + tune / 100; }  // moved by the tuning offset
  float x(double t) const { return L + 18 + (R - L - 18) * (float)(clampd(t, 0, kLen) / kLen); }  // the note names stand left of it
  double secs(float px) const { return clampd((px - L - 18) / (R - L - 18), 0, 1) * kLen; }
  float y(double st) const { return B - (B - T) * (float)((clampd(st, 58.6, 64.4) - 58.6) / 5.8); }
  double at(double t) const { return out[(int)std::lround(clampd(t, 0, kLen) / kLen * kN)]; }
  SkRect note(int i) const { const float w = (R - L + 2) / 12; return SkRect::MakeLTRB(L + i * w, nT, L + (i + 1) * w - 2, nB); }
};

void tuneTitle(SkCanvas* c, const PicArgs& a, const TuneBox& M) {
  const float w = text(c, a, "In tune", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, pct(M.amount) + " \xC2\xB7 within " + msText(M.speed / 1000), M.L + w + 6, 13, white(.5f), 9);
}

void tunePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  TuneBox M(a.d, v, z);
  for (int i = 0; i < 12; ++i) {
    const bool on = M.notes.in(i);
    const SkRect r = M.note(i);
    c->drawRRect(cornered(r, 2), fill(on ? withAlpha(a.col, .34f) : white(.06f)));
    text(c, a, pitchClass(i), r.centerX(), r.centerY() + 3, on ? white(.9f) : white(.36f), 8, 1, on);
  }
  if (a.under) { tuneTitle(c, a, M); return; }  // a voice is heard: it takes the example's place
  for (int n = 59; n <= 64; ++n) {
    const bool on = M.notes.in(n);
    hline(c, M.y(n + M.tune / 100), M.L + (on ? 15 : 0), M.R, stroke(white(on ? .17f : .04f), 1));
    if (on) text(c, a, pitchClass(n), M.L, M.y(n + M.tune / 100) + 3, white(.34f), 8);
  }
  SkPathBuilder was, now;
  for (int i = 0; i <= TuneBox::kN; ++i) {
    const double t = TuneBox::kLen * i / TuneBox::kN;
    if (i) { was.lineTo(M.x(t), M.y(TuneBox::sung(t))); now.lineTo(M.x(t), M.y(M.out[i])); }
    else { was.moveTo(M.x(t), M.y(TuneBox::sung(t))); now.moveTo(M.x(t), M.y(M.out[i])); }
  }
  c->drawPath(was.detach(), stroke(white(.32f), 1));
  c->drawPath(now.detach(), stroke(a.col, 2));
  tuneTitle(c, a, M);
}

void tuneHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  TuneBox M(d, v, z);
  const double ts = TuneBox::kTurn + .03 + M.speed / 1000;
  o.push_back(handle("speed", M.x(ts), M.y(M.at(ts)), d.color, "Retune speed " + msText(M.speed / 1000), {"speed"},
                     [M](DeviceState& s, SkPoint p, SkPoint) { s.v["speed"] = clampd((M.secs(p.x()) - TuneBox::kTurn - .03) * 1000, M.sLo, M.sHi); }));
  const double te = TuneBox::kLen * .96, sign = M.goal(TuneBox::sung(te)) < TuneBox::sung(te) ? 1 : -1;  // towards the note is more
  PicHandle h = handle("amount", M.x(te), M.y(M.at(te)), kSoft, "Correction amount " + pct(M.amount), {"amount"},
                       [M, sign](DeviceState& s, SkPoint, SkPoint mv) { s.v["amount"] = clampd(M.amount + sign * mv.y() * 2.5, 0, 100); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// a click in the row takes a note in or out: from then on it is the player's own choice, begun with the notes of the scale
bool tuneTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const V v{d, s};
  const TuneBox M(d, v, z);
  if (p.y() < M.nT - 4 || p.y() > M.nB + 6) return false;
  for (int i = 0; i < 12; ++i) {
    const SkRect r = M.note(i).makeOutset(1, 6);
    if (!r.contains(p.x(), p.y())) continue;
    setOwnNotes(s, tuneMask(v) ^ (1 << i));
    s.s["cus"] = "1";
    keys.push_back("mask");
    return true;
  }
  return false;
}

// the engine tells {the pitch it hears in Hz (0 = none), the note it goes to, how much higher it plays it}: the last three seconds,
// the voice thin and what comes out bold, over the notes of the scale. The rows follow the voice.
bool tuneTold(const std::vector<float>& r) { return r.size() >= 3 && r[0] > 20; }
void tuneMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  struct At { double t, sung, out; };
  struct Voice { std::vector<At> q; double mid = 0; };
  const TuneBox M(a.d, V{a.d, a.s}, z);
  if (!a.heard->kept) a.heard->kept = std::make_shared<Voice>();
  Voice& W = *std::static_pointer_cast<Voice>(a.heard->kept);
  const double now = a.heard->now, hz = a.heard->rep(0), kShown = 3, kHalf = 2.9;
  const double dt = W.q.empty() ? 0 : now - W.q.back().t;
  if (W.q.empty() || dt > 0) {
    const double sung = hz > 20 ? 69 + 12 * std::log2(hz / 440) : 0;
    W.q.push_back({now, sung, sung > 0 ? sung + 12 * std::log2(clampd(a.heard->rep(2, 1), .25, 4)) : 0});
    if (sung > 0) W.mid = W.mid <= 0 ? sung : W.mid + (sung - W.mid) * (std::fabs(sung - W.mid) > 2 ? 1 - std::exp(-dt / .12) : 0);
  }
  while (!W.q.empty() && W.q.front().t < now - kShown) W.q.erase(W.q.begin());
  auto y = [&](double st) { return M.B - (M.B - M.T) * (float)((st - W.mid + kHalf) / (2 * kHalf)); };
  auto x = [&](double t) { return M.R - (M.R - M.L - 24) * (float)((now - t) / kShown); };
  for (int n = (int)std::ceil(W.mid - kHalf); n <= W.mid + kHalf; ++n) {
    const float Y = y(n + M.tune / 100);
    if (Y < M.T || Y > M.B) continue;
    const bool on = M.notes.in(n);
    hline(c, Y, M.L + (on ? 21 : 0), M.R, stroke(white(on ? .17f : .04f), 1));
    if (on) text(c, a, noteName(n), M.L, Y + 3, white(.4f), 8);
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(M.L + 22, M.T, M.R + 4, M.B));
  auto line = [&](auto&& of) {
    SkPathBuilder p;
    bool down = false;
    for (const At& q : W.q) {
      if (q.sung <= 0) { down = false; continue; }
      if (down) p.lineTo(x(q.t), y(of(q))); else p.moveTo(x(q.t), y(of(q)));
      down = true;
    }
    return p.detach();
  };
  c->drawPath(line([](const At& q) { return q.sung; }), stroke(white(.5f), 1.2f));
  c->drawPath(line([](const At& q) { return q.out; }), stroke(a.col, 2));
  if (W.q.back().sung > 0) c->drawCircle(M.R, y(W.q.back().out), 3, fill(SK_ColorWHITE));
  c->restore();
}

// ================================================================================================= Vocoder
// The voice's shape (thin) and the bands that carry it: each band takes the level the voice has at its own place and
// plays it where the Formant shift puts it (dev_modulation.h: 90 Hz to 12 kHz, evenly in pitch; a wider Band width
// makes every band broader).
struct VocBox {
  float L, R, T, B;
  int nb = 16, top = 0;
  double formant, bw, q, bLo, bHi;
  VocBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    nb = (int)clampd(std::lround(v("bands", 16)), 4, 32);
    formant = v("formant", 0); bw = std::max(.1, v("bw", 1.2));
    bLo = lo(d, "bw", .4); bHi = hi(d, "bw", 3);
    q = std::max(.5, nb * .24 / bw);
    for (int i = 1; i < nb; ++i) if (throat(fc(i)) > throat(fc(top))) top = i;
  }
  double fc(int i) const { return 90 * std::pow(12000. / 90, (double)i / (nb - 1)); }
  double moved(int i) const { return fc(i) * std::pow(2., formant / 12); }
  double wide() const { return clampd(.72 / q, .02, 1.2); }  // a band's half width in octaves
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 40, 20000) / 40) / std::log(500.)); }
  double hz(float px) const { return 40 * std::pow(500., clampd((px - L) / (R - L), 0, 1)); }
  float y(double lv) const { return B - (B - T) * .94f * (float)clampd(lv, 0, 1); }
};

void vocPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  VocBox M(a.d, v, z);
  for (double hz : {100., 1000., 10000.}) {
    vline(c, M.x(hz), M.T, M.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", M.x(hz) + 2, M.B + 11, white(.24f), 8);
  }
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  const float w = text(c, a, "Bands", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, fmt("%d \xC2\xB7 moved %+.0f", M.nb, M.formant), M.L + w + 6, 13, white(.5f), 9);
  if (a.under) return;  // a voice is heard: its own bands take the example's place
  const double wd = M.wide();
  for (int i = 0; i < M.nb; ++i) {
    const double mid = M.moved(i), lv = throat(M.fc(i));
    SkPathBuilder p;
    for (int k = -12; k <= 12; ++k) {
      const double o = k / 12. * 2.2, hz = mid * std::pow(2., o * wd);
      const float X = M.x(hz), Y = M.y(lv * std::exp(-o * o));
      if (k == -12) p.moveTo(X, Y); else p.lineTo(X, Y);
    }
    area(c, p, M.x(mid * std::pow(2., -2.2 * wd)), M.x(mid * std::pow(2., 2.2 * wd)), M.B, fill(withAlpha(a.col, i == M.top ? .3f : .14f)),
         stroke(withAlpha(a.col, i == M.top ? 1.f : .7f), 1.2f));
  }
  SkPathBuilder was;
  for (int i = 0; i <= 120; ++i) {
    const double hz = 60 * std::pow(16000. / 60, i / 120.);
    if (i) was.lineTo(M.x(hz), M.y(throat(hz))); else was.moveTo(M.x(hz), M.y(throat(hz)));
  }
  c->drawPath(was.detach(), stroke(white(.32f), 1));
}

void vocHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  VocBox M(d, v, z);
  const double f0 = M.fc(M.top), lv = throat(f0), fLo = lo(d, "formant", -12), fHi = hi(d, "formant", 12);
  o.push_back(handle("formant", M.x(M.moved(M.top)), M.y(lv), d.color, fmt("Formant shift %+.0f", M.formant), {"formant"},
                     [M, f0, fLo, fHi](DeviceState& s, SkPoint p, SkPoint) { s.v["formant"] = clampd(std::round(12 * std::log2(M.hz(p.x()) / f0)), fLo, fHi); }));
  PicHandle h = handle("bw", M.x(M.moved(M.top) * std::pow(2., M.wide())), M.y(lv * std::exp(-1.)), kSoft, fmt("Band width %.1f", M.bw), {"bw"},
                       [M](DeviceState& s, SkPoint, SkPoint mv) { s.v["bw"] = clampd(M.bw + mv.x() * .03, M.bLo, M.bHi); });
  h.look = PicHandle::Ring;
  h.reach = 8;
  o.push_back(h);
}

// the engine tells how loud the voice is in each band: bars where the bands play
bool vocTold(const std::vector<float>& r) { return r.size() >= 4 && *std::max_element(r.begin(), r.end()) > kQuiet / 3; }
void vocMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const VocBox M(a.d, V{a.d, a.s}, z);
  const int n = std::min(M.nb, (int)a.heard->report.size());
  std::vector<Drop> x;
  for (int i = 0; i < n; ++i) x.push_back({dbOf(a.heard->rep((size_t)i) * 3.2), 60});  // 3.2: the engine's own lift
  const auto& q = falling(a, x);
  const float half = std::max(1.5f, (M.x(M.moved(1)) - M.x(M.moved(0))) * .36f);
  for (int i = 0; i < n; ++i) {
    const float X = M.x(M.moved(i)), Y = M.y((q[(size_t)i] + 60) / 60);
    const float l = std::max(X - half, M.L), r = std::min(X + half, M.R);  // Formant can move a band out of the picture
    if (Y >= M.B - .5f || l >= r) continue;
    c->drawRect(SkRect::MakeLTRB(l, Y, r, M.B), fill(withAlpha(a.col, .5f)));
    c->drawRect(SkRect::MakeLTRB(l, Y, r, Y + 2), fill(a.col));
  }
}

// ================================================================================================= Drum Bus
// What the bus adds over the frequencies, on top of the sound as it comes in (the thin line): the Drive lifts the
// whole body, the Crunch the part above 1.5 kHz, the Damp cuts the top, and the Boom rings at its own pitch
// (dev_gdb.h; the Boom is added after the Damp). The Boom's hill is drawn wider than its filter really is, or a long
// Decay would be a hair.
struct BusBox {
  float L, R, T, B;
  double drive, crunch, damp, boom, freq, decay, fLo, fHi, dLo, dHi;
  static constexpr double kBase = .28, kDrive = .3, kMore = .38;
  BusBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 26; B = z.height() - 20;
    drive = clampd(v("drive", 20), 0, 100); crunch = clampd(v("crunch", 0), 0, 100); damp = v("damp", 20000);
    boom = clampd(v("boom", 0), 0, 100); freq = v("freq", 60); decay = clampd(v("decay", 40), 0, 100);
    fLo = lo(d, "freq", 30); fHi = hi(d, "freq", 150); dLo = lo(d, "damp", 1000); dHi = hi(d, "damp", 20000);
  }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  float y(double lv) const { return B - (B - T) * .96f * (float)clampd(lv, 0, 1); }
  double lv(float py) const { return (B - py) / ((B - T) * .96f); }
  double body() const { return kBase + drive / 100 * kDrive; }
  double cut(double hz) const { return damp >= 19900 ? 1 : 1 / std::sqrt(1 + std::pow(hz / damp, 4)); }
  double top(double hz) const {
    const double u = clampd(std::log2(hz / 1500) + .5, 0, 1), up = u * u * (3 - 2 * u);
    const double q = 1.5 + decay / 100 * 8, o = hz / freq - freq / hz;
    return (body() + crunch / 100 * kMore * up) * cut(hz) + boom / 100 * kMore / std::sqrt(1 + q * q * o * o);
  }
};

void busPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  BusBox M(a.d, v, z);
  for (double hz : {100., 1000., 10000.}) {
    vline(c, M.x(hz), M.T, M.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", M.x(hz) + 2, M.B + 11, white(.24f), 8);
  }
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  SkPathBuilder p;
  for (int i = 0; i <= 200; ++i) {
    const double hz = 20 * std::pow(1000., i / 200.);
    if (i) p.lineTo(M.x(hz), M.y(M.top(hz))); else p.moveTo(M.x(hz), M.y(M.top(hz)));
  }
  area(c, p, M.L, M.R, M.B, down(M.T, M.B, withAlpha(a.col, .3f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  hline(c, M.y(BusBox::kBase), M.L, M.R, stroke(white(.3f), 1, true, 2, 3));  // the sound as it comes in
  const float w = text(c, a, "Added", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, "drive " + pct(M.drive) + " \xC2\xB7 boom " + pct(M.boom), M.L + w + 6, 13, white(.5f), 9);
}

void busHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  BusBox M(d, v, z);
  o.push_back(handle("boom", M.x(M.freq), M.y(M.body() * M.cut(M.freq) + M.boom / 100 * BusBox::kMore), kAmber,
                     "Boom " + pct(M.boom) + " at " + hzText(M.freq), {"freq", "boom"},
                     [M](DeviceState& s, SkPoint p, SkPoint) {
                       s.v["freq"] = clampd(M.hz(p.x()), M.fLo, M.fHi);
                       s.v["boom"] = clampd((M.lv(p.y()) - M.body() * M.cut(M.freq)) / BusBox::kMore * 100, 0, 100);
                     }));
  o.push_back(handle("drive", M.x(450), M.y(M.body() * M.cut(450)), d.color, "Drive " + pct(M.drive), {"drive"},
                     [M](DeviceState& s, SkPoint p, SkPoint) { s.v["drive"] = clampd((M.lv(p.y()) / std::max(.2, M.cut(450)) - BusBox::kBase) / BusBox::kDrive * 100, 0, 100); }));
  const double c5 = std::max(.2, M.cut(5000));
  PicHandle h = handle("crunch", M.x(5000), M.y(M.top(5000)), kSoft, "Crunch " + pct(M.crunch), {"crunch"},
                       [M, c5](DeviceState& s, SkPoint p, SkPoint) { s.v["crunch"] = clampd((M.lv(p.y()) / c5 - M.body()) / BusBox::kMore * 100, 0, 100); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
  PicHandle l = handle("damp", M.x(M.damp), M.B, SK_ColorWHITE, "Damp " + hzText(M.damp), {"damp"},
                       [M](DeviceState& s, SkPoint p, SkPoint) { s.v["damp"] = clampd(M.hz(p.x()), M.dLo, M.dHi); });
  l.look = PicHandle::Line;
  l.y1 = M.T;
  o.push_back(l);
}

// the engine tells {the peaks in and out, the Boom's peak, how far the Transients went down and up in dB, what the compressor takes
// in dB (0 or below)}: the Boom's hill lights up as it rings, at the left the sound in and out
bool busTold(const std::vector<float>& r) { return r.size() >= 6 && std::max(r[0], r[2]) > kQuiet; }
void busMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const BusBox M(a.d, V{a.d, a.s}, z);
  const Heard& h = *a.heard;
  const auto& q = falling(a, {{dbOf(h.rep(0)), 40}, {dbOf(h.rep(1)), 40}, {dbOf(h.rep(2)), 60}, {-h.rep(5), 40}});
  const float ring = (float)clampd((q[2] + 48) / 42, 0, 1);
  if (ring > .02f && M.boom > .5) {
    SkPathBuilder p;
    for (int i = 0; i <= 40; ++i) {
      const double hz = M.freq * std::pow(2., (i / 40. - .5) * 1.6);
      if (i) p.lineTo(M.x(hz), M.y(M.top(hz))); else p.moveTo(M.x(hz), M.y(M.top(hz)));
    }
    area(c, p, M.x(M.freq * std::pow(2., -.8)), M.x(M.freq * std::pow(2., .8)), M.B, fill(withAlpha(a.col, .65f * ring)), stroke(white(.9f * ring), 2));
  }
  auto y = [&](double db) { return M.B - (M.B - M.T) * (float)((clampd(db, -60, 6) + 60) / 66); };
  liveBar(c, M.L, M.B, y(q[0]), white(.45f));
  liveBar(c, M.L + 4, M.B, y(q[1]), SK_ColorWHITE);
  liveDb(c, a, q[3], M.R - 2, M.B - 6);
}

// ================================================================================================= Prism
// How much later each frequency arrives: the delay of the chain of all-pass sections, worked out the way the engine
// places them (phy_kit.h, dispPlace and dispDelay, at 48 kHz): Stages sections over a band of up to eight octaves
// round the Pitch. Down lets the highs through first, Up the lows. The Sweep moves it in time and is not drawn.
struct PrismBox {
  float L, R, T, B;
  static constexpr int kN = 72;
  int K = 0;
  double amt, pitch, spread, f1 = 0, f2 = 0, late[kN + 1], most = 0, win = 2, pLo, pHi, aHi;
  bool up;
  PrismBox(const DeviceDef& d, const V& v, SkSize z) {
    L = 10; R = z.width() - 10; T = 28; B = z.height() - 20;
    amt = v("amt", 32); pitch = v("pitch", 800); spread = clampd(v("spread", 50), 0, 100);
    pLo = lo(d, "pitch", 30); pHi = hi(d, "pitch", 12000); aHi = hi(d, "amt", 256);
    up = v.text("dir", "Down") == "Up";
    K = (int)clampd(std::lround(amt / 2), 0, 128);
    const double fs = 48000, w = std::max(.25, 8 * spread / 100), kPi = 3.14159265358979323846;
    f1 = pitch * std::pow(2., -w / 2); f2 = pitch * std::pow(2., w / 2);
    if (f2 > .45 * fs) { f1 = f1 * .45 * fs / f2; f2 = .45 * fs; }
    f1 = std::max(f1, 20.);
    if (f2 < 1.19 * f1) f2 = 1.19 * f1;
    double r[128], th[128];
    for (int k = 0; k < K; ++k) {
      const double u = (k + .5) / K;
      double f, df;
      if (!up) { f = f1 * std::pow(f2 / f1, u); df = f * std::log(f2 / f1) / K; }
      else { f = std::sqrt(f1 * f1 + u * (f2 * f2 - f1 * f1)); df = (f2 * f2 - f1 * f1) / (2. * K * f); }
      r[k] = 1 - clampd(2 * kPi * df / fs, 2e-4, .9);
      th[k] = 2 * kPi * std::min(f, .49 * fs) / fs;
    }
    for (int i = 0; i <= kN; ++i) {
      const double om = 2 * kPi * freqAt(i) / fs;
      double t = 0;
      for (int k = 0; k < K; ++k) {
        const double rr = r[k], q = 1 - rr * rr;
        t += q / (1 + rr * rr - 2 * rr * std::cos(om - th[k])) + q / (1 + rr * rr - 2 * rr * std::cos(om + th[k]));
      }
      late[i] = t / fs * 1000;  // ms
      most = std::max(most, late[i]);
    }
    static const double kWin[] = {2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000};
    for (double s : kWin) { win = s; if (s >= most * 1.02) break; }
  }
  static double freqAt(int i) { return 30 * std::pow(16000. / 30, (double)i / kN); }
  float x(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 30, 16000) / 30) / std::log(16000. / 30)); }
  double hz(float px) const { return 30 * std::pow(16000. / 30, clampd((px - L) / (R - L), 0, 1)); }
  float y(double ms) const { return B - (B - T) * .94f * (float)clampd(ms / win, 0, 1); }
  double at(double f) const { return late[(int)std::lround(clampd(std::log(clampd(f, 30, 16000) / 30) / std::log(16000. / 30), 0, 1) * kN)]; }
};

void prismPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  PrismBox M(a.d, v, z);
  for (double hz : {100., 1000., 10000.}) {
    vline(c, M.x(hz), M.T, M.B + 3, stroke(white(.05f), 1));
    text(c, a, hz < 1000 ? "100" : hz < 10000 ? "1k" : "10k", M.x(hz) + 2, M.B + 11, white(.24f), 8);
  }
  hline(c, M.B, M.L, M.R, stroke(white(.12f), 1));
  hline(c, M.y(M.win), M.L, M.R, stroke(white(.06f), 1, true, 2, 3));
  text(c, a, fmt("%.0f ms", M.win), M.R, M.y(M.win) + 10, white(.24f), 8, 2);
  c->drawRect(SkRect::MakeLTRB(M.x(M.f1), M.T, M.x(M.f2), M.B), fill(withAlpha(a.col, .05f)));  // the band the sections stand in
  SkPathBuilder p;
  for (int i = 0; i <= PrismBox::kN; ++i) {
    if (i) p.lineTo(M.x(PrismBox::freqAt(i)), M.y(M.late[i])); else p.moveTo(M.x(PrismBox::freqAt(i)), M.y(M.late[i]));
  }
  area(c, p, M.L, M.R, M.B, down(M.T, M.B, withAlpha(a.col, .3f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  const float w = text(c, a, "Arrives later", M.L, 13, a.col, 9.5f, 0, true);
  text(c, a, M.K ? fmt("up to %.0f ms \xC2\xB7 ", M.most) + (M.up ? "lows first" : "highs first") : std::string("off"), M.L + w + 6, 13, white(.5f), 9);
}

void prismHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  PrismBox M(d, v, z);
  o.push_back(handle("pitch", M.x(M.pitch), M.y(M.at(M.pitch)), d.color, "Pitch " + hzText(M.pitch) + fmt(" \xC2\xB7 %.0f stages", M.amt), {"pitch", "amt"},
                     [M](DeviceState& s, SkPoint p, SkPoint mv) {
                       s.v["pitch"] = clampd(M.hz(p.x()), M.pLo, M.pHi);
                       s.v["amt"] = clampd(std::round((M.amt - mv.y() * 1.5) / 2) * 2, 0, M.aHi);  // up is more, in whole sections
                     }));
  PicHandle h = handle("spread", M.x(M.pitch * std::pow(2., std::max(.25, 8 * M.spread / 100) / 2)), M.B, kSoft, "Spread " + pct(M.spread), {"spread"},
                       [M](DeviceState& s, SkPoint p, SkPoint) { s.v["spread"] = clampd(2 * std::fabs(std::log2(M.hz(p.x()) / M.pitch)) / 8 * 100, 0, 100); });
  h.look = PicHandle::Ring;
  h.reach = 9;
  o.push_back(h);
}

// The engine tells how late each of 32 places is right now (the Sweep moves them), then how loud it is before and after. What
// comes out at a place went in that much earlier: a hit runs along the curve as a light, from the first frequencies to the last.
bool prismTold(const std::vector<float>& r) { return r.size() >= 34 && (r[32] > -70 || r[33] > -70); }
void prismMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const V v{a.d, a.s};
  const PrismBox M(a.d, v, z);
  const bool swept = v("sdepth", 0) != 0;
  auto late = [&](int i) {
    if (!swept) return M.late[i];  // the curve as it is drawn
    const double at = 31. * i / PrismBox::kN;
    const size_t j = std::min((size_t)at, (size_t)30);
    return a.heard->rep(j) + (a.heard->rep(j + 1) - a.heard->rep(j)) * (at - (double)j);
  };
  const Past& p = past(a, M.win / 1000 + .1, a.heard->rep(32, -120) + 6);
  SkPoint was{0, 0};
  double wasLit = 0;
  for (int i = 0; i <= PrismBox::kN; ++i) {
    const double ms = late(i), lit = p.lit(ms / 1000);
    const SkPoint q{M.x(PrismBox::freqAt(i)), M.y(ms)};
    if (const float now = (float)std::max(lit, wasLit); i && now > .02f) c->drawLine(was, q, stroke(ui::mix(a.col, SK_ColorWHITE, now), 2 + 1.6f * now));
    was = q;
    wasLit = lit;
  }
}
double prismWaits(const DeviceDef& d, const DeviceState& s) { return PrismBox(d, V{d, s}, SkSize::Make(236, 202)).most / 1000 + .1; }

// ================================================================================================= Drawn curves
// LFO Shaper, Volume Shaper and Multi Shaper: the curve itself, one cycle wide, as the engines read it (dev_lfosh.h
// shEval, dev_md.h Vs::ev, dev_ftseq.h MultiShaper::ev): straight pieces between the points, each bent by its own
// amount, rounded when Smooth segments is on. Every point is a grab point; a ring in the middle of a piece bends it;
// a double-click sets a new point or takes one away. The curve is a list in the song (catalog.h, curveOf).
double shapeAt(const Curve& P, bool smooth, double x) {
  const size_t n = P.size();
  if (n < 2) return 1;
  size_t i = 0;
  while (i + 2 < n && P[i + 1][0] <= x) ++i;
  const auto& a = P[i];
  const auto& b = P[std::min(n - 1, i + 1)];
  double t = clampd((x - a[0]) / std::max(1e-6, b[0] - a[0]), 0, 1);
  if (smooth) t = (1 - std::cos(3.14159265358979323846 * t)) / 2;
  t = a[2] >= 0 ? std::pow(t, 1 + a[2] * 3) : 1 - std::pow(1 - t, 1 - a[2] * 3);
  return a[1] + (b[1] - a[1]) * t;
}

struct ShapeGeo {
  float L, R, T, B;
  explicit ShapeGeo(SkSize z, bool strip = false) { L = 10; R = z.width() - 10; T = 28; B = z.height() - (strip ? 38 : 14); }
  ShapeGeo(const DeviceDef& d, const DeviceState& s, SkSize z) : ShapeGeo(z, d.type == "ftvs" && vshape::bands(s) > 1) {}
  float x(double u) const { return L + (R - L) * (float)clampd(u, 0, 1); }
  float y(double v) const { return B - (B - T) * (float)clampd(v, 0, 1); }
  double u(float px) const { return clampd((px - L) / (R - L), 0, 1); }
  double v(float py) const { return clampd((B - py) / (B - T), 0, 1); }
};

// Volume Shaper, two or three bands: a strip under the curve from 20 Hz to 20 kHz. The bands that follow the curve are lit; a
// click switches one, the lines between them are pulled (dev_md.h Vs: X1, X2)
struct BandStrip {
  int n;
  float L, R, T, B;
  double hz[2];
  std::array<bool, 3> on;
  BandStrip(const DeviceState& s, SkSize z) : n(vshape::bands(s)), L(10), R(z.width() - 10), T(z.height() - 26), B(z.height() - 10), on(vshape::follow(s)) {
    const auto x = vshape::splits(s);
    hz[0] = x[0];
    hz[1] = n == 3 ? std::max(x[1], x[0]) : x[1];
  }
  float x(double f) const { return L + (R - L) * (float)clampd(std::log(f / 20) / std::log(1000.), 0, 1); }
  double at(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  // the i-th band from the left as low, mid, high (0, 1, 2)
  int band(int i) const { return n == 2 && i == 1 ? 2 : i; }
  SkRect cell(int i) const { return SkRect::MakeLTRB(i ? x(hz[i - 1]) + 1 : L, T, i + 1 < n ? x(hz[i]) - 1 : R, B); }
};

void stripPaint(SkCanvas* c, SkSize z, const PicArgs& a) {
  static const char* const kName[3] = {"Low", "Mid", "High"};
  const BandStrip b(a.s, z);
  for (int i = 0; i < b.n; ++i) {
    const SkRect r = b.cell(i);
    if (r.width() <= 0) continue;
    const bool on = b.on[b.band(i)];
    c->drawRoundRect(r, 2, 2, fill(on ? withAlpha(a.col, .34f) : white(.06f)));
    if (r.width() > 24) text(c, a, kName[b.band(i)], r.centerX(), r.centerY() + 3, on ? white(.9f) : white(.4f), 8.5f, 1, on);
  }
}

bool stripTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  if (d.type != "ftvs" || vshape::bands(s) < 2) return false;
  const BandStrip b(s, z);
  if (p.y() < b.T - 3 || p.y() > b.B + 6) return false;
  for (int i = 0; i < b.n; ++i) {
    const SkRect r = b.cell(i);
    if (p.x() < r.left() || p.x() > r.right()) continue;
    std::array<bool, 3> on = b.on;
    on[b.band(i)] = !on[b.band(i)];
    vshape::setFollow(s, on);  // the only lit one: all of them light up
    keys.push_back("c:bs");
    return true;
  }
  return false;
}

bool shapeSmooth(const V& v) { const std::string s = v.text("smooth", ""); return s == "1" || s == "true"; }

// Multi Shaper's four curves: the song's key ends, their names, and the height at which each leaves the sound alone
const char* const kMsKey[4] = {"flt", "pan", "wid", "crs"};
const char* const kMsName[4] = {"Filter", "Pan", "Width", "Crush"};
const char* const kMsSays[4] = {"top open, bottom 80 Hz", "top right, bottom left", "top wide, bottom mono", "top the most"};
double msRest(int j) { return j == 0 ? 1 : j == 3 ? 0 : .5; }

// which curve the picture shows and edits, and what its height means
struct CurveJob {
  std::string key = "pts", name = "Curve", says;
  double rest = 1;      // the height that leaves the sound alone
  bool always = false;  // Multi Shaper: without a list the curve is flat at rest (the engine's own rule)
  Curve P;
  CurveJob(const DeviceDef& d, const DeviceState& s, const char* from = nullptr) {
    V v{d, s};
    const double depth = clampd(v("depth", 100), 0, 100);
    if (d.type == "ftms") {
      const std::string tg = v.text("tg", "flt");
      int j = 0;
      for (int k = 0; k < 4; ++k) if (tg == kMsKey[k]) j = k;
      key = std::string("pts_") + kMsKey[j];
      name = kMsName[j];
      rest = msRest(j);
      always = true;
      const std::string on = v.text((std::string("on_") + kMsKey[j]).c_str(), "0");
      says = on == "1" || on == "true" ? kMsSays[j] : "is off: switch it on beside the picture";
    } else if (d.type == "ftvs") {
      const auto on = vshape::start(s);
      const std::string by = from ? from : "";
      says = on == vshape::Start::Bars ? "volume, down to " + pct(100 - depth)
             : by.empty() ? "choose a track: Sidechain, above"
             : on == vshape::Start::Hits ? "from each hit of " + by : (v.text("nf", "").empty() ? "from each note of " : "from one note of ") + by;
    } else {
      const std::string tgt = v.text("tgt", "vol");
      if (tgt == "pan") rest = .5;
      says = tgt == "filter" ? "filter, down to " + hzText(v("fbase", 16000) * std::pow(2., -6 * depth / 100))
             : tgt == "pan" ? "pan, " + pct(depth) + " each way" : "volume, down to " + pct(100 - depth);
    }
    P = curveOf(s, key);
    if (always && P.size() < 2) P = {{0, rest, 0}, {1, rest, 0}};
  }
};

// where the song is in the curve, 0..1; -1 = not known, or the curve has run through
double shapePlace(const DeviceDef& d, const DeviceState& s, const PicClock& at) {
  V v{d, s};
  double beats, turn = clampd(v("phase", 0), 0, 100) / 100;
  if (d.type == "ftvs") {
    beats = vshape::cycle(s);
    const auto from = vshape::start(s);
    if (from == vshape::Start::Hits) return -1;  // the engine alone hears the hits
    if (from == vshape::Start::Notes) {
      const double q = at.since < 0 ? 1 : at.since / beats + turn;
      return q < 1 ? q : -1;
    }
  } else if (d.type == "ftms") {
    const std::string cyc = v.text("cyc", "1");
    beats = cyc.rfind("1/", 0) == 0 ? 4. / std::max(1, std::atoi(cyc.c_str() + 2)) : 4. * std::max(1, std::atoi(cyc.c_str()));
  } else {
    beats = noteBeats(v.text("rsync", "free"));
    if (beats <= 0) beats = picTempo() / 60 / std::max(.02, v("rate", 1));  // its cycle in seconds, at the song's tempo
  }
  if (beats * 60 / std::max(20., picTempo()) < .1) return -1;  // faster than the eye follows
  const double q = at.beat / beats + turn;
  return q - std::floor(q);
}

SkRect shapeHead(SkCanvas* c, SkSize z, const PicArgs& a, double place) {
  const ShapeGeo g(a.d, a.s, z);
  const float x = g.x(place);
  if (c) {
    const CurveJob job(a.d, a.s);
    vline(c, x, g.T, g.B, stroke(white(.45f), 1));
    if (job.P.size() > 1) c->drawCircle(x, g.y(shapeAt(job.P, shapeSmooth(V{a.d, a.s}), std::min(place, 1 - 1e-9))), 3, fill(SK_ColorWHITE));
  }
  return SkRect::MakeLTRB(x - 5, g.T - 5, x + 5, g.B + 5);
}

void curveLine(SkPathBuilder& p, const ShapeGeo& g, const Curve& P, bool smooth) {
  p.moveTo(g.x(0), g.y(shapeAt(P, smooth, 0)));
  const int steps = (int)(g.R - g.L);
  size_t next = 0;
  for (int i = 1; i <= steps; ++i) {
    const double u = (double)i / steps;
    for (; next < P.size() && P[next][0] <= u; ++next) {  // through every point itself, so that a step stays upright
      if (next + 1 < P.size() && P[next][0] > 0) p.lineTo(g.x(P[next][0]), g.y(shapeAt(P, smooth, std::max(0., P[next][0] - 1e-7))));
      p.lineTo(g.x(P[next][0]), g.y(P[next][1]));
    }
    p.lineTo(g.x(u), g.y(shapeAt(P, smooth, std::min(u, 1 - 1e-9))));
  }
}

float levelY(const ShapeGeo& g, double db) { return g.y((clampd(db, -60, 0) + 60) / 60); }  // the Volume Shaper's level for hits

void shapePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const ShapeGeo g(a.d, a.s, z);
  const CurveJob job(a.d, a.s, a.from);
  const Curve& P = job.P;
  const bool smooth = shapeSmooth(v);
  for (int i = 0; i <= 16; ++i) vline(c, g.x(i / 16.), g.T, g.B, stroke(white(i % 4 ? .035f : .09f), 1));
  hline(c, g.T, g.L, g.R, stroke(white(.14f), 1, true, 2, 3));
  hline(c, g.B, g.L, g.R, stroke(white(.12f), 1));
  if (job.rest > 0 && job.rest < 1) hline(c, g.y(job.rest), g.L, g.R, stroke(white(.14f), 1, true, 2, 3));
  const double phase = clampd(v("phase", 0), 0, 100) / 100;
  const float w = text(c, a, job.name, g.L, 13, a.col, 9.5f, 0, true);
  const bool vs = a.d.type == "ftvs";
  if (vs && vshape::bands(a.s) > 1) stripPaint(c, z, a);
  if (P.size() < 2) {
    text(c, a, "none yet", g.L + w + 6, 13, white(.5f), 9);
    text(c, a, "double-click to set a point", (g.L + g.R) / 2, (g.T + g.B) / 2, white(.4f), 9, 1);
    return;
  }
  text(c, a, job.says, g.L + w + 6, 13, white(.5f), 9);
  if (a.d.type == "ftms")  // the other curves that are on, thin, so that all that moves is seen at once
    for (int k = 0; k < 4; ++k) {
      const std::string key = std::string("pts_") + kMsKey[k], on = v.text((std::string("on_") + kMsKey[k]).c_str(), "0");
      if (key == job.key || !(on == "1" || on == "true")) continue;
      const Curve Q = curveOf(a.s, key);
      if (Q.size() < 2) continue;
      SkPathBuilder q;
      curveLine(q, g, Q, smooth);
      c->drawPath(q.detach(), stroke(white(.28f), 1));
      text(c, a, kMsName[k], g.R, g.y(shapeAt(Q, smooth, 1 - 1e-9)) - 3, white(.3f), 8, 2);
    }
  SkPathBuilder p;
  curveLine(p, g, P, smooth);
  if (job.rest > 0 && job.rest < 1) c->drawPath(p.detach(), stroke(a.col, 2));  // it moves both ways from the middle: no fill
  else area(c, p, g.L, g.R, g.B, down(g.T, g.B, withAlpha(a.col, .3f), withAlpha(a.col, .03f)), stroke(a.col, 2));
  if (phase > 0) {  // where the song's bar starts in the curve
    vline(c, g.x(phase), g.T, g.B, stroke(withAlpha(kAmber, .7f), 1, true, 3, 3));
    text(c, a, "start", g.x(phase) + 3, g.B - 4, withAlpha(kAmber, .8f), 8);
  }
  if (vs && vshape::start(a.s) == vshape::Start::Hits) {  // a hit counts above this level
    const float y = levelY(g, v("thr", -24));
    hline(c, y, g.L, g.R, stroke(withAlpha(kAmber, .6f), 1, true, 2, 3));
    auto away = [&](double at) { return std::fabs(g.y(shapeAt(P, smooth, at)) - y); };  // its words stand at the end the curve leaves free
    const bool right = away(.85) > away(.15);
    text(c, a, "hits above " + fmt("%.0f dB", v("thr", -24)), right ? g.R - 8 : g.L + 3, y < g.T + 14 ? y + 10 : y - 4, withAlpha(kAmber, .85f), 8, right ? 2 : 0);
  }
}

void shapeHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const ShapeGeo g(d, s, z);
  const CurveJob job(d, s);
  const Curve& P = job.P;
  const std::string key = job.key;
  const size_t n = P.size();
  if (d.type == "ftvs" && vshape::bands(s) > 1) {  // the lines between the bands
    const BandStrip b(s, z);
    static const char* const kSplit[2] = {"x1", "x2"};
    for (int i = 0; i + 1 < b.n; ++i) {
      const double a0 = lo(d, kSplit[i], 40), a1 = hi(d, kSplit[i], 12000);
      PicHandle h = handle(kSplit[i], b.x(b.hz[i]), b.B, SK_ColorWHITE, std::string(b.n == 2 ? "Split " : i ? "High split " : "Low split ") + hzText(b.hz[i]), {kSplit[i]},
                           [b, i, a0, a1](DeviceState& s, SkPoint p, SkPoint) { s.v[kSplit[i]] = clampd(b.at(p.x()), a0, a1); });
      h.look = PicHandle::Line;
      h.y1 = b.T;
      h.reach = 6;
      o.push_back(h);
    }
  }
  if (d.type == "ftvs" && vshape::start(s) == vshape::Start::Hits) {
    PicHandle h = handle("thr", g.R - 4, levelY(g, v("thr", -24)), kAmber, "Level " + fmt("%.0f dB", v("thr", -24)), {"thr"},
                         [g](DeviceState& s, SkPoint p, SkPoint) { s.v["thr"] = std::round(g.v(p.y()) * 60 - 60); });
    h.look = PicHandle::Ring;
    h.reach = 7;
    o.push_back(h);
  }
  if (n < 2 || n > 160) return;
  const bool smooth = shapeSmooth(v);
  // the grid's lines hold a point that comes close: the Snap choice where the device has one (1/16, 1/32, Off), else sixteenths
  const int snap = d.choice("snap") ? std::atoi(v.text("snap", "16").c_str()) : 16;
  for (size_t i = 0; i < n; ++i) {
    const double from = i ? P[i - 1][0] : 0, to = i + 1 < n ? P[i + 1][0] : 1;
    PicHandle h = handle("p" + std::to_string(i), g.x(P[i][0]), g.y(P[i][1]), d.color, pct(P[i][1] * 100) + fmt(" at %.0f%% of the cycle", P[i][0] * 100), {},
                         [i, g, from, to, key, P, snap](DeviceState& s, SkPoint p, SkPoint) {
                           Curve Q = P;
                           double x = clampd(g.u(p.x()), from, to), y = g.v(p.y());
                           const double grid = snap > 0 ? std::round(x * snap) / snap : x;
                           if (std::fabs(x - grid) * (g.R - g.L) < (snap > 16 ? 2.5 : 4) && grid >= from && grid <= to) x = grid;
                           Q[i][0] = x;
                           Q[i][1] = y < .03 ? 0 : y > .97 ? 1 : y;
                           setCurve(s, key, Q);
                         });
    h.part = key;
    h.reach = n > 40 ? 5 : 8;
    o.push_back(h);
  }
  if (n > 24) return;
  for (size_t i = 0; i + 1 < n; ++i) {  // a ring in the middle of a piece bends it
    const double x0 = P[i][0], x1 = P[i + 1][0], rise = P[i + 1][1] - P[i][1];
    if (g.x(x1) - g.x(x0) < 18 || std::fabs(rise) < .05) continue;
    const double mid = (x0 + x1) / 2, bend = P[i][2], dir = rise < 0 ? 1 : -1;
    PicHandle h = handle("b" + std::to_string(i), g.x(mid), g.y(shapeAt(P, smooth, mid)), kSoft, fmt("Bend %+.0f%%", bend * 100), {},
                         [i, bend, dir, key, P](DeviceState& s, SkPoint, SkPoint mv) {  // towards the piece's start is a later turn
                           Curve Q = P;
                           Q[i][2] = clampd(bend - mv.y() * .012 * dir, -1, 1);
                           setCurve(s, key, Q);
                         });
    h.look = PicHandle::Ring;
    h.reach = 7;
    h.part = key;
    o.push_back(h);
  }
}

// a double-click: on a point it goes (two stay), elsewhere a new one stands there
bool shapeTwice(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const ShapeGeo g(d, s, z);
  if (p.x() < g.L - 6 || p.x() > g.R + 6 || p.y() < g.T - 6 || p.y() > g.B + 6) return false;
  const CurveJob job(d, s);
  Curve P = job.P;
  for (size_t i = 0; i < P.size(); ++i) {
    const float dx = g.x(P[i][0]) - p.x(), dy = g.y(P[i][1]) - p.y();
    if (dx * dx + dy * dy > 64) continue;
    if (P.size() <= 2) return false;
    P.erase(P.begin() + (long)i);
    setCurve(s, job.key, P);
    keys.push_back(job.key);
    return true;
  }
  if (P.size() >= 512) return false;
  if (P.size() < 2) P = {{0, job.rest, 0}, {1, job.rest, 0}};  // no curve yet: the sound left alone, and the new point in it
  const double x = g.u(p.x()), y = g.v(p.y());
  size_t at = 0;
  while (at < P.size() && P[at][0] <= x) ++at;
  P.insert(P.begin() + (long)at, {x, y < .03 ? 0 : y > .97 ? 1 : y, 0});
  setCurve(s, job.key, P);
  keys.push_back(job.key);
  return true;
}

// what the row of tools does with the curve (as the old app's buttons did)
const std::vector<PicTool> kCurveTools = {{"inv", "Invert", "turn the curve upside down"}, {"rev", "Reverse", "the curve backwards"},
                                          {"dbl", "Double", "the curve twice in the same time"}, {"flat", "Flat", "a straight line that leaves the sound as it is"},
                                          {"rnd", "Random", "another curve, by chance"}};

bool curveTool(const DeviceDef& d, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  const CurveJob job(d, s);
  Curve P = job.P;
  if (id == "flat") P = {{0, job.rest, 0}, {1, job.rest, 0}};
  else if (id == "rnd") {  // points on sixteenths, a third of them right down; it ends where it began, so that it goes round without a jump
    std::set<int> at;
    for (const size_t n = 4 + (size_t)(toolChance() * 5); at.size() < n;) at.insert(1 + (int)(toolChance() * 15));
    auto height = [] { return toolChance() < .33 ? 0. : std::round((.25 + toolChance() * .75) * 20) / 20; };
    auto bend = [] { return toolChance() < .5 ? 0. : std::round((toolChance() * 1.4 - .7) * 20) / 20; };
    const double edge = height();
    P = {{0, edge, bend()}};
    for (int i : at) P.push_back({i / 16., height(), bend()});
    P.push_back({1, edge, 0});
  } else if (P.size() < 2) return false;
  else if (id == "inv") for (auto& q : P) q[1] = 1 - q[1];
  else if (id == "rev") {
    Curve Q;
    for (size_t i = P.size(); i-- > 0;) Q.push_back({1 - P[i][0], P[i][1], i ? -P[i - 1][2] : 0});  // a piece's bend stands at its first point
    P = Q;
  } else if (id == "dbl") {
    if (P.size() > 160) return false;  // finer than anyone can see or take hold of
    Curve Q;
    for (auto& q : P) Q.push_back({q[0] / 2, q[1], q[2]});
    const bool closed = std::fabs(P.front()[1] - P.back()[1]) < 1e-6 && P.front()[0] < 1e-6 && P.back()[0] > 1 - 1e-6;
    if (closed) Q.pop_back();  // the first half ends where the second begins: one point
    for (auto& q : P) Q.push_back({.5 + q[0] / 2, q[1], q[2]});
    P = Q;
  } else return false;
  setCurve(s, job.key, P);
  keys.push_back(job.key);
  return true;
}

// ================================================================================================= Step FX
// Sixteen steps along the song's beat (dev_ftseq.h, StepFx): each does nothing or one of four things, with its own
// amount. A row for each thing: a click in a row gives the step that effect, a click on it again takes it away; the
// bar in a lit step is its amount, to be pulled up and down. The steps are a list in the song: {t: 0..4, a: 0..1}.
struct FxStep { int t = 0; double a = .6; };

std::vector<FxStep> fxSteps(const DeviceState& s) {
  std::vector<FxStep> o(16);
  auto it = s.nest.find("steps");
  if (it == s.nest.end()) return o;
  for (size_t i = 0; i < 16 && i < it->second.size(); ++i) {
    const fm::Value x = it->second.at(i);
    if (x.get("t").isNum()) o[i].t = (int)clampd(std::floor(x.get("t").num()), 0, 4);
    if (x.get("a").isNum()) o[i].a = clampd(x.get("a").num(), 0, 1);
  }
  return o;
}

void setFxSteps(DeviceState& s, const std::vector<FxStep>& st) {
  std::vector<fm::Value> xs;
  for (auto& q : st) {
    fm::ObjBuilder b;
    b.set(fm::key("t"), fm::Value::num(q.t));
    b.set(fm::key("a"), fm::Value::num(q.a));
    xs.push_back(b.build());
  }
  s.nest["steps"] = fm::makeArr(std::move(xs));
}

const char* const kSeqName[4] = {"Stutter", "Reverse", "Gate", "Crush"};

std::string seqSays(int t, double a) {
  if (t == 1) { static const int rp[5] = {2, 3, 4, 6, 8}; return fmt("Stutter: %d times in the step", rp[std::min(4, (int)std::floor(a * 5))]); }
  if (t == 2) return a < .34 ? "Reverse: the last quarter step, backwards" : a < .67 ? "Reverse: the last half step, backwards" : "Reverse: the last step, backwards";
  if (t == 3) return "Gate: open for " + pct(std::max(.06, 1 - a * .94) * 100) + " of the step";
  return "Crush " + pct(a * 100);
}

struct SeqBox {
  float L, R, T, B, cw, rh;
  explicit SeqBox(SkSize z) { L = 56; R = z.width() - 10; T = 26; B = z.height() - 12; cw = (R - L) / 16; rh = (B - T) / 4; }
  SkRect cell(int col, int row) const { return SkRect::MakeLTRB(L + col * cw + 1, T + row * rh + 2, L + (col + 1) * cw - 1, T + (row + 1) * rh - 2); }
  float top(int col, int row, double a) const { const SkRect r = cell(col, row); return r.bottom() - 2 - (r.height() - 4) * (float)clampd(a, 0, 1); }
  double amount(int row, float y) const { const SkRect r = cell(0, row); return clampd((r.bottom() - 2 - y) / (r.height() - 4), 0, 1); }
  bool at(SkPoint p, int& col, int& row) const {
    if (p.x() < L || p.x() >= R || p.y() < T || p.y() >= B) return false;
    col = std::min(15, (int)((p.x() - L) / cw));
    row = std::min(3, (int)((p.y() - T) / rh));
    return true;
  }
};

double seqPlace(const DeviceDef& d, const DeviceState& s, const PicClock& at) {
  V v{d, s};
  const double len = 4. / std::max(1, std::atoi(v.text("div", "16").c_str())), q = std::floor(at.beat / len + 1e-9);
  return (q - 16 * std::floor(q / 16)) / 16;
}

// the step that plays: its column a shade lighter, a line under it
SkRect seqHead(SkCanvas* c, SkSize z, const PicArgs&, double place) {
  const SeqBox g(z);
  const SkRect one = g.cell((int)std::lround(place * 16), 0), r = SkRect::MakeLTRB(one.left(), g.T, one.right(), g.B + 3);
  if (c) {
    c->drawRect(r, fill(white(.08f)));
    c->drawRect(SkRect::MakeLTRB(r.left(), r.bottom() - 2, r.right(), r.bottom()), fill(SK_ColorWHITE));
  }
  return r;
}

SkColor seqColor(const PicArgs& a, int row) { return row == 0 ? a.col : row == 1 ? kAmber : row == 2 ? kSoft : kTone; }

void seqPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const SeqBox g(z);
  const std::vector<FxStep> st = fxSteps(a.s);
  const std::string div = v.text("div", "16");
  int lit = 0;
  for (auto& q : st) lit += q.t > 0;
  const float w = text(c, a, "Steps", 10, 13, a.col, 9.5f, 0, true);
  text(c, a, lit ? "each a 1/" + div + " note, from the bar line" : "click a step to give it an effect", 10 + w + 6, 13, white(.5f), 9);
  for (int row = 0; row < 4; ++row) {
    const SkColor col = seqColor(a, row);
    bool any = false;
    for (auto& q : st) any = any || q.t == row + 1;
    text(c, a, kSeqName[row], 10, g.T + row * g.rh + g.rh / 2 + 3, any ? withAlpha(col, .9f) : white(.34f), 8.5f, 0, any);
    for (int i = 0; i < 16; ++i) {
      const SkRect r = g.cell(i, row);
      const bool on = st[i].t == row + 1;
      c->drawRoundRect(r, 2, 2, fill(on ? withAlpha(col, .2f) : white(i / 4 % 2 ? .035f : .06f)));  // every beat a shade of its own
      if (!on) continue;
      const float y = g.top(i, row, st[i].a);
      c->drawRoundRect(SkRect::MakeLTRB(r.left() + 1.5f, y, r.right() - 1.5f, r.bottom() - 1.5f), 1.5f, 1.5f, fill(withAlpha(col, .85f)));
    }
  }
}

void seqHandles(const DeviceDef&, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const SeqBox g(z);
  const std::vector<FxStep> st = fxSteps(s);
  for (int i = 0; i < 16; ++i) {
    if (st[i].t < 1) continue;
    const int row = st[i].t - 1;
    const SkRect r = g.cell(i, row);
    PicHandle h = handle("s" + std::to_string(i), r.centerX(), g.top(i, row, st[i].a), SK_ColorWHITE, seqSays(st[i].t, st[i].a), {},
                         [i, row, g, st](DeviceState& s, SkPoint p, SkPoint) {
                           std::vector<FxStep> q = st;
                           q[i].a = std::round(g.amount(row, p.y()) * 50) / 50;
                           setFxSteps(s, q);
                         });
    h.look = PicHandle::Line;  // the bar's top edge: left and right of it the step is still a place to click
    h.y1 = h.y + 3;
    h.reach = 5;
    h.part = "steps";
    h.click = true;
    o.push_back(h);
  }
}

// a press anywhere in a lit step takes hold of its bar: pulled, the amount goes with the hand; let go at once, it is a click
bool seqPress(const DeviceDef& d, const DeviceState& s, SkSize z, SkPoint p, PicHandle& held) {
  int col = 0, row = 0;
  if (!SeqBox(z).at(p, col, row) || fxSteps(s)[col].t != row + 1) return false;
  std::vector<PicHandle> hs;
  seqHandles(d, s, z, {}, hs);
  for (auto& h : hs)
    if (h.id == "s" + std::to_string(col)) {
      const float up = h.y - p.y();
      held = h;
      held.set = [set = h.set, up](DeviceState& q, SkPoint to, SkPoint by) { set(q, {to.x(), to.y() + up}, by); };
      return true;
    }
  return false;
}

// a click in a row: the step does that row's thing, or stops doing it
bool seqTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const SeqBox g(z);
  int col = 0, row = 0;
  if (!g.at(p, col, row)) return false;
  std::vector<FxStep> st = fxSteps(s);
  st[col].t = st[col].t == row + 1 ? 0 : row + 1;
  setFxSteps(s, st);
  keys.push_back("steps");
  return true;
}

const std::vector<PicTool> kStepTools = {kEarlier, kLater, {"rnd", "Random", "other steps, by chance"}, {"clr", "Clear", "no step does anything"}};
bool seqTool(const DeviceDef&, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  std::vector<FxStep> st = fxSteps(s);
  if (!stepTool(st, id, st.size(), FxStep{}, [] {
        FxStep q;
        if (toolChance() < .5) { q.t = 1 + (int)(toolChance() * 4); q.a = std::ceil(toolChance() * 8) / 8; }  // half of them do something
        return q;
      })) return false;
  setFxSteps(s, st);
  keys.push_back("steps");
  return true;
}

// ================================================================================================= Tape Stop's steps
// When the effect is on: a row of steps along the song's beat, each as long as the Step size, a lit one switches the
// effect on for its length (dev_modulation.h: the list p.steps of 0 and 1, gone round for ever). No lit step: the
// device does nothing.
std::vector<int> stopSteps(const DeviceState& s) {
  std::vector<int> o;
  auto it = s.nest.find("steps");
  if (it != s.nest.end())
    for (size_t i = 0; i < it->second.size() && i < 64; ++i) {
      const fm::Value x = it->second.at(i);
      o.push_back((x.isNum() && x.num() != 0) || (x.isBool() && x.boolean()) ? 1 : 0);
    }
  if (o.empty()) o.assign(16, 0);
  return o;
}

SkRect stopCell(SkSize z, int i, int n) {
  const float L = 10, R = z.width() - 10, w = (R - L) / n;
  return SkRect::MakeLTRB(L + i * w + 1, z.height() - 22, L + (i + 1) * w - 1, z.height() - 8);
}

void setStopSteps(DeviceState& s, const std::vector<int>& st) {
  std::vector<fm::Value> xs;
  for (int q : st) xs.push_back(fm::Value::num(q));
  s.nest["steps"] = fm::makeArr(std::move(xs));
}

bool stopTool(const DeviceDef&, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  std::vector<int> st = stopSteps(s);
  if (!stepTool(st, id, st.size(), 0, [] { return toolChance() < .25 ? 1 : 0; })) return false;  // about one in four
  setStopSteps(s, st);
  keys.push_back("steps");
  return true;
}

void stopStepsPaint(SkCanvas* c, SkSize z, const PicArgs& a) {
  const std::vector<int> st = stopSteps(a.s);
  const int n = (int)st.size();
  for (int i = 0; i < n; ++i)
    c->drawRoundRect(stopCell(z, i, n), 2, 2, fill(st[i] ? withAlpha(a.col, .9f) : white(i / 4 % 2 ? .05f : .09f)));
}

double stopPlace(const DeviceDef& d, const DeviceState& s, const PicClock& at) {
  V v{d, s};
  const double len = noteBeats(v.text("rate", "1/4")), n = (double)stopSteps(s).size();
  const double q = std::floor(at.beat / (len > 0 ? len : 1) + 1e-6);
  return (q - n * std::floor(q / n)) / n;
}

SkRect stopHead(SkCanvas* c, SkSize z, const PicArgs& a, double place) {
  const int n = (int)stopSteps(a.s).size();
  const SkRect r = stopCell(z, std::min(n - 1, (int)std::lround(place * n)), n);
  if (c) c->drawRoundRect(r, 2, 2, stroke(SK_ColorWHITE, 1));
  return r.makeOutset(1, 1);
}

bool stopTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  std::vector<int> st = stopSteps(s);
  const int n = (int)st.size();
  for (int i = 0; i < n; ++i) {
    const SkRect r = stopCell(z, i, n).makeOutset(1, 4);
    if (!r.contains(p.x(), p.y())) continue;
    st[i] = !st[i];
    setStopSteps(s, st);
    keys.push_back("steps");
    return true;
  }
  return false;
}

// ================================================================================================= Chord
// The chord is the list p.notes (dev_midifx.h Chord): semitones from the played note, in the order they are strummed.
// No list, or an empty one: the device plays the note alone. The picture is three octaves of twelve keys, the middle
// row starts at the played note; a click puts a key into the chord or takes it out.
std::vector<int> chordNotes(const DeviceState& s) {
  std::vector<int> o;
  auto it = s.nest.find("notes");
  if (it != s.nest.end())
    for (size_t i = 0; i < it->second.size() && o.size() < 16; ++i) {
      const fm::Value x = it->second.at(i);
      if (x.isNum()) o.push_back((int)std::lround(clampd(x.num(), -96, 96)));
    }
  return o;
}

void setChordNotes(DeviceState& s, const std::vector<int>& n) {
  std::vector<fm::Value> xs;
  for (int x : n) xs.push_back(fm::Value::num(x));
  s.nest["notes"] = fm::makeArr(std::move(xs));
}

// the chord's name when its notes, folded into one octave, are a chord with a name
const char* chordSays(const std::vector<int>& n) {
  unsigned m = 0;
  for (int x : n) m |= 1u << (((x % 12) + 12) % 12);
  static const struct { unsigned m; const char* name; } kT[] = {
      {0x091, "Major"}, {0x089, "Minor"}, {0x085, "Sus2"}, {0x0A1, "Sus4"}, {0x049, "Diminished"}, {0x111, "Augmented"},
      {0x891, "Major 7"}, {0x489, "Minor 7"}, {0x491, "Dominant 7"}, {0x48D, "Minor 9"}, {0x895, "Major 9"}, {0x495, "Dominant 9"},
      {0x095, "Add 9"}, {0x08D, "Minor add 9"}, {0x0B1, "Add 11"}, {0x4A9, "Minor 11"}, {0x4A1, "7 sus4"}, {0x291, "Sixth"},
      {0x289, "Minor 6"}, {0x249, "Diminished 7"}, {0x449, "Half-diminished"}, {0x081, "Fifth"}, {0x421, "Stacked 4ths"},
      {0x285, "Stacked 5ths"}, {0x083, "Flat 2nd"}};
  if (n.empty()) return "the note alone";
  if (m == 1) return n.size() > 1 ? "Octaves" : "the note alone";
  for (auto& q : kT) if (q.m == m) return q.name;
  return "";
}

struct ChordBox {
  float L, R, T, B, cw, rh;
  explicit ChordBox(SkSize z) { L = 34; R = z.width() - 10; T = 28; B = z.height() - 12; cw = (R - L) / 12; rh = (B - T) / 3; }
  static int semi(int col, int row) { return (1 - row) * 12 + col; }  // the top row is the octave above the played note
  SkRect cell(int col, int row) const { return SkRect::MakeLTRB(L + col * cw + 1, T + row * rh + 2, L + (col + 1) * cw - 1, T + (row + 1) * rh - 2); }
  bool at(SkPoint p, int& col, int& row) const {
    if (p.x() < L || p.x() >= R || p.y() < T || p.y() >= B) return false;
    col = std::min(11, (int)((p.x() - L) / cw));
    row = std::min(2, (int)((p.y() - T) / rh));
    return true;
  }
};

void chordPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const ChordBox g(z);
  const std::vector<int> n = chordNotes(a.s);
  const bool strum = v("strum", 0) > 0 && n.size() > 1;
  std::string list;
  for (int x : n) list += (list.empty() ? "" : " ") + std::string(x > 0 ? "+" : "") + std::to_string(x);
  const std::string name = chordSays(n);
  float x = 10 + text(c, a, "Chord", 10, 13, a.col, 9.5f, 0, true) + 6;
  if (!name.empty()) x += text(c, a, name, x, 13, white(.85f), 9, 0, true) + 6;
  text(c, a, n.empty() ? "click a key to add it" : list, x, 13, white(.5f), 9);
  static const char* const kRow[3] = {"+12", "0", "-12"};
  static const bool kBlack[12] = {false, true, false, true, false, false, true, false, true, false, true, false};
  for (int row = 0; row < 3; ++row) {
    text(c, a, kRow[row], g.L - 6, g.T + row * g.rh + g.rh / 2 + 3, white(row == 1 ? .6f : .34f), 7.5f, 2);
    for (int col = 0; col < 12; ++col) {
      const SkRect r = g.cell(col, row);
      const int semi = ChordBox::semi(col, row);
      const auto it = std::find(n.begin(), n.end(), semi);
      const bool on = it != n.end(), root = semi == 0;
      c->drawRoundRect(r, 2, 2, fill(on ? withAlpha(root ? kAmber : a.col, .85f) : white(kBlack[col] ? .03f : .075f)));
      if (root && !on) c->drawRoundRect(r.makeInset(.5f, .5f), 2, 2, stroke(withAlpha(kAmber, .7f), 1));  // the played note, left out of the chord
      if (on && strum) text(c, a, std::to_string((int)(it - n.begin()) + 1), r.centerX(), r.centerY() + 3, SkColorSetARGB(220, 0, 0, 0), 8, 1, true);
    }
  }
}

void chordHandles(const DeviceDef&, const DeviceState&, SkSize, const PicUi&, std::vector<PicHandle>&) {}

// a click on a key: into the chord or out of it. The notes stay in the order the chord is strummed in: upwards, or
// downwards when the chord already runs from the top down
bool chordTap(const DeviceDef&, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const ChordBox g(z);
  int col = 0, row = 0;
  if (!g.at(p, col, row)) return false;
  const int semi = ChordBox::semi(col, row);
  std::vector<int> n = chordNotes(s);
  const auto it = std::find(n.begin(), n.end(), semi);
  if (it != n.end()) n.erase(it);
  else if (n.size() < 16) {
    const bool down = n.size() > 1 && std::is_sorted(n.begin(), n.end(), std::greater<int>());
    const bool up = std::is_sorted(n.begin(), n.end());
    if (down) n.insert(std::upper_bound(n.begin(), n.end(), semi, std::greater<int>()), semi);
    else if (up) n.insert(std::upper_bound(n.begin(), n.end(), semi), semi);
    else n.push_back(semi);  // an order of its own: the new note is strummed last
  } else return false;
  setChordNotes(s, n);
  keys.push_back("notes");
  return true;
}

}  // namespace

bool ownNotesPicked(const DeviceDef& d, DeviceState& s, const std::string& key) {
  if (key != "c:cus" || s.s["cus"] != "1") return false;
  const int m = ownNotes(s);
  if (m > 0 && m != 0xfff) return false;  // picked before: they are back
  setOwnNotes(s, scaleMask(V{d, s}));
  return true;
}

void playingNotePics(std::map<std::string, InstPic>& o);  // fx_pics_play.cpp: Canon
void ownNotePics(std::map<std::string, InstPic>& o);  // fx_pics_own.cpp: Colony, Habit, Metro, Fireflies, Answer
void noteFxPics(std::map<std::string, InstPic>& o);  // fx_pics3.cpp: the note effects, Phase Rotate, Sample Delay
void meterPics(std::map<std::string, InstPic>& o);   // fx_pics4.cpp: Spectrum, Loudness, Meter, Tuner

void moreFxPics(std::map<std::string, InstPic>& o) {
  // a press beside the grab points takes the nearest one, which then moves with the pointer: the whole picture is a
  // place to drag, as it was with the family's picture
  auto add = [&](const char* type, float width, decltype(InstPic::paint) paint, decltype(InstPic::handles) handles) {
    InstPic p{width, paint, handles};
    p.jump = InstPic::Near;
    o[type] = p;
  };
  add("filter", 236, filtPaint, filtHandles);
  add("afilt", 236, filtPaint, filtHandles);
  add("filter2", 236, filtPaint, filtHandles);
  add("limit", 196, limPaint, limHandles);
  add("gate", 196, gatePaint, gateHandles);
  add("glue", 196, gluePaint, glueHandles);
  add("drive", 196, drivePaint, driveHandles);
  add("chorus", 196, wavePaint, waveHandles);
  add("phaser", 196, wavePaint, waveHandles);
  add("crush", 196, crushPaint, crushHandles);
  add("deess", 216, deessPaint, deessHandles);
  add("trans", 196, transPaint, transHandles);
  add("util", 196, utilPaint, utilHandles);
  add("comb", 236, combPaint, combHandles);
  add("mband", 300, mbandPaint, mbandHandles);  // as wide as Saturate: eight controls stand on it without covering one another
  add("imager", 260, imagerPaint, imagerHandles);
  add("ott", 216, ottPaint, ottHandles);
  add("side", 196, sidePaint, sideHandles);
  add("fshift", 216, fshPaint, fshHandles);
  add("pshift", 216, pshPaint, pshHandles);
  add("reson", 236, resPaint, resHandles);
  add("tstop", 196, stopPaint, stopHandles);
  add("bdelay", 236, bouncePaint, bounceHandles);
  add("blur", 216, blurPaint, blurHandles);
  add("clouds", 236, cloudPaint, cloudHandles);
  add("pcorr", 216, tunePaint, tuneHandles);
  add("vocoder", 236, vocPaint, vocHandles);
  add("dbus", 236, busPaint, busHandles);
  add("prism", 236, prismPaint, prismHandles);
  // what they show while sound passes (live_kit.h)
  auto shows = [&](const char* type, bool (*told)(const std::vector<float>&), void (*move)(SkCanvas*, SkSize, const PicArgs&, const PicUi&)) {
    o[type].told = told;
    o[type].move = move;
  };
  shows("filter2", ringTold, ringMove);
  shows("limit", limTold, limMove);
  shows("gate", gateTold, gateMove);
  shows("glue", glueTold, glueMove);
  shows("drive", driveTold, driveMove);
  shows("deess", deessTold, deessMove);
  shows("mband", bandsTold, mbandMove);
  shows("ott", bandsTold, ottMove);
  shows("side", sideTold, sideMove);
  shows("reson", resTold, resMove);
  shows("pcorr", tuneTold, tuneMove);
  o["pcorr"].tap = tuneTap;
  o["pcorr"].tapFirst = true;
  shows("vocoder", vocTold, vocMove);
  shows("bdelay", addsTold, bounceMove);
  shows("blur", addsTold, blurMove);
  shows("clouds", addsTold, cloudMove);
  o["bdelay"].waits = bounceWaits;
  o["blur"].waits = blurWaits;
  o["clouds"].waits = cloudWaits;
  shows("dbus", busTold, busMove);
  shows("prism", prismTold, prismMove);
  o["prism"].waits = prismWaits;
  shows("tstop", stopTold, stopMove);
  InstPic curve{236, shapePaint, shapeHandles};  // an editor: a press beside a point takes nothing along
  curve.twice = shapeTwice;
  curve.tap = stripTap;
  curve.place = shapePlace;
  curve.head = shapeHead;
  curve.tools = &kCurveTools;
  curve.tool = curveTool;
  o["shaper"] = o["ftvs"] = o["ftms"] = curve;
  InstPic seq{260, seqPaint, seqHandles};
  seq.tap = seqTap;
  seq.press = seqPress;
  seq.place = seqPlace;
  seq.head = seqHead;
  seq.tools = &kStepTools;
  seq.tool = seqTool;
  o["ftsf"] = seq;
  o["tstop"].tap = stopTap;
  o["tstop"].place = stopPlace;
  o["tstop"].head = stopHead;
  o["tstop"].tools = &kStepTools;
  o["tstop"].tool = stopTool;
  o["tstop"].jump = InstPic::No;  // a press beside its one grab point is for the row of steps
  InstPic chord{236, chordPaint, chordHandles};
  chord.tap = chordTap;
  o["chord"] = chord;
  noteFxPics(o);
  playingNotePics(o);
  ownNotePics(o);
  meterPics(o);
}

}  // namespace fn::dev
