// Fortuan Native: the pictures of the Ducker and the Black Hole (24 Dec 2026). The numbers are the engine's
// (native/engine/core/dev_nb.h, Duck; dev_blackhole.h).
#include <algorithm>
#include <cmath>

#include "devices/duck.h"
#include "devices/inst_pics_kit.h"
#include "devices/live_kit.h"
#include "devices/pic_field.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
// ================================================================================================= Ducker
// Above: how far this track goes down after one hit of its trigger, over the time: the fall (Attack), the floor (Hold), the
// way back (Release, bent by Curve). In the middle the trigger and what it does: the last four seconds while the song plays,
// and the line it has to reach. Below what the Ducker hears of the trigger: everything, a part of the frequencies, or 32
// bands of their own.
struct DuckBox {
  static constexpr double kMax = 2060;  // ms: the longest attack, hold and release together
  float L = 10, R, T = 26, B = 104, hit, bT = 124, bB = 160, fT, fB;
  double amt, th, at, hd, rl, cv, la, ff, bend, bq;
  std::string fo;
  bool only;
  DuckBox(const DeviceDef& d, const DeviceState& s, SkSize z) {
    V v{d, s};
    R = z.width() - 10; hit = L + 22; fB = z.height() - 9; fT = z.height() - 27;
    amt = clampd(v("amt", 70), 0, 100) / 100; th = clampd(v("th", -30), -60, 0);
    at = clampd(v("at", 1), 0, 50); hd = clampd(v("hd", 30), 0, 500); rl = clampd(v("rl", 200), 10, 1500);
    cv = clampd(v("cv", 0), -100, 100) / 100; la = clampd(v("la", 0), 0, 10); ff = clampd(v("ff", 120), 30, 8000);
    bq = std::max(.3, v("bq", 4.3));
    bend = std::exp2(cv * 1.5);
    fo = v.text("fo", "all");
    const std::string b = v.text("bd", "0");
    only = (b == "1" || b == "true") && fo != "spec";
  }
  float x(double ms) const { return ms < 0 ? hit + (float)ms * 2 : hit + (R - hit) * (float)std::sqrt(clampd(ms, 0, kMax) / kMax); }  // short times get room
  double ms(float px) const { const double u = clampd((px - hit) / (R - hit), 0, 1); return u * u * kMax; }
  float y(double gain) const { return B - (B - T) * (float)gain; }
  double env(double t) const { return t < 0 ? 0 : t < at ? t / std::max(1e-6, at) : t < at + hd ? 1 : std::max(0., 1 - (t - at - hd) / rl); }
  double gain(double t) const { return 1 - amt * std::pow(env(t), bend); }  // t: ms since it began, Look-ahead before the hit
  float ly(double db) const { return bT + (bB - bT) * (float)clampd(db / -60, 0, 1); }
  double db(float py) const { return clampd((py - bT) / (bB - bT), 0, 1) * -60; }
  float fx(double hz) const { return L + (R - L) * (float)(std::log(clampd(hz, 20, 20000) / 20) / std::log(1000.)); }
  double hz(float px) const { return 20 * std::pow(1000., clampd((px - L) / (R - L), 0, 1)); }
  double hears(double f) const {  // the trigger's filter, 0..1
    const double r = f / ff, q = fo == "band" ? 2 : .70710678, n = std::sqrt((1 - r * r) * (1 - r * r) + r * r / (q * q));
    return fo == "low" ? 1 / n : fo == "high" ? r * r / n : fo == "band" ? r / q / n : 1;
  }
  double goes(double f) const {  // Only this band: how much of the track goes down there
    const double r = f / ff;
    return r / bq / std::sqrt((1 - r * r) * (1 - r * r) + r * r / (bq * bq));
  }
  SkRect word() const { return SkRect::MakeLTRB(L, fT - 14, L + 130, fT - 1); }
};
const char* duckHears(const std::string& fo) {
  return fo == "low" ? "Hears the lows" : fo == "band" ? "Hears one band" : fo == "high" ? "Hears the highs" : fo == "spec" ? "Hears 32 bands" : "Hears everything";
}

void duckOver(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the last four seconds
  const DuckBox M(a.d, a.s, z);
  if (!a.duck) return;
  c->save();
  c->clipRect(SkRect::MakeLTRB(M.L, M.bT, M.R, M.bB));
  a.duck->lines(c, SkRect::MakeLTRB(M.L, M.bT, M.R, M.bB));
  c->restore();
  hline(c, M.ly(M.th), M.L, M.R, stroke(white(.55f), 1, true, 4, 3));
  text(c, a, fmt("%.1f dB now, most %.1f dB", a.duck->duckDb(), a.duck->mostDb()), M.R, M.bT - 5, white(.6f), 9, 2);
}

void duckPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const DuckBox M(a.d, a.s, z);
  const SkColor col = a.col, key = a.duck && !a.duck->src.name.empty() ? a.duck->src.color : white(.5f);
  text(c, a, a.duck && !a.duck->src.name.empty() ? a.duck->src.name + " hits" : "No trigger yet: choose a track", M.L, 13, key, 9.5f, 0, true);
  // ---- one duck
  for (double t : {50., 200., 500., 1000.}) {
    vline(c, M.x(t), M.T, M.B, stroke(white(.05f), 1));
    text(c, a, t < 1000 ? fmt("%.0f ms", t) : "1 s", M.x(t) + 3, M.B, white(.22f), 8);
  }
  hline(c, M.y(1), M.L, M.R, stroke(white(.08f), 1));
  hline(c, M.y(0), M.L, M.R, stroke(white(.05f), 1));
  vline(c, M.hit, M.T, M.B, stroke(withAlpha(key, .7f), 1.5f));
  SkPathBuilder p;
  p.moveTo(M.L, M.y(1));
  for (float X = M.x(-M.la); X <= M.R; X += X < M.hit + 30 ? .5f : 1.5f) p.lineTo(X, M.y(M.gain(X < M.hit ? (X - M.hit) / 2 + M.la : M.ms(X) + M.la)));
  p.lineTo(M.R, M.y(M.gain(DuckBox::kMax)));
  {
    SkPathBuilder f(p.snapshot());
    f.lineTo(M.R, M.y(1));
    f.close();
    c->drawPath(f.detach(), down(M.T, M.B, withAlpha(col, .06f), withAlpha(col, .24f)));
  }
  c->drawPath(p.detach(), stroke(col, 2));
  text(c, a, M.amt >= .999 ? "silent" : fmt("%.1f dB", 20 * std::log10(1 - M.amt)), z.width() - kTwin - 6, M.T - 5, withAlpha(col, .9f), 9, 2);
  // ---- the trigger against its line
  c->drawRRect(cornered(SkRect::MakeLTRB(M.L, M.bT, M.R, M.bB), 3), fill(white(.04f)));
  text(c, a, "Trigger", M.L, M.bT - 5, key, 9.5f, 0, true);
  for (double d : {-20., -40.}) hline(c, M.ly(d), M.L, M.R, stroke(white(.05f), 1));
  if (!a.under) {
    text(c, a, fmt("ducks over %.0f dB", M.th), M.R, M.bT - 5, white(.5f), 9, 2);
    hline(c, M.ly(M.th), M.L, M.R, stroke(white(.55f), 1, true, 4, 3));
  }
  // ---- what it hears of it
  const SkRect f = SkRect::MakeLTRB(M.L, M.fT, M.R, M.fB);
  c->drawRRect(cornered(f, 3), fill(white(.04f)));
  text(c, a, duckHears(M.fo), M.L, M.fT - 4, kTone, 9.5f, 0, true);
  if (M.fo == "spec") {
    const float w = (M.R - M.L) / 32;
    for (int i = 0; i < 32; ++i) c->drawRect(SkRect::MakeLTRB(M.L + i * w + 1, M.fT + 4, M.L + (i + 1) * w - 1, M.fB), fill(withAlpha(kTone, .45f)));
    text(c, a, "each goes down by itself", M.R, M.fT - 4, white(.5f), 9, 2);
    return;
  }
  auto curve = [&](auto level) {
    SkPathBuilder q;
    for (int i = 0; i <= 80; ++i) {
      const float X = M.L + (M.R - M.L) * i / 80, Y = M.fB - (M.fB - M.fT - 2) * (float)clampd(1 + std::log10(std::max(1e-3, level(M.hz(X)))) * 20 / 30, 0, 1);
      if (i) q.lineTo(X, Y); else q.moveTo(X, Y);
    }
    return q;
  };
  area(c, curve([&](double hz) { return M.hears(hz); }), M.L, M.R, M.fB, down(M.fT, M.fB, withAlpha(kTone, .26f), withAlpha(kTone, .03f)), stroke(kTone, 1.5f));
  if (M.only) {
    c->drawPath(curve([&](double hz) { return M.goes(hz); }).detach(), stroke(col, 1.5f));
    text(c, a, "only this band ducks", M.R, M.fT - 4, withAlpha(col, .9f), 9, 2);
  }
}

void duckHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const DuckBox M(d, s, z);
  const SkColor col = d.color;
  auto depth = [M](SkPoint p) { return std::round(clampd((M.B - p.y()) / (M.B - M.T), 0, 1) * 100); };
  const double end = M.at + M.hd;
  // the floor: up and down is how far it goes down, its right end how long it stays there
  o.push_back(handle("hd", M.x(std::max(0., end - M.la)), M.y(1 - M.amt), col, "Amount " + pct(M.amt * 100) + ", Hold " + msText(M.hd / 1000), {"amt", "hd"},
                     [M, depth](DeviceState& s, SkPoint p, SkPoint m) {
                       s.v["amt"] = 100 - depth(p);
                       if (std::fabs(m.x()) > 2) s.v["hd"] = std::round(clampd(M.ms(p.x()) + M.la - M.at, 0, 500));
                     }));
  PicHandle at = handle("at", M.x(M.at - M.la), M.y(M.gain(M.at)), kSoft, "Attack " + msText(M.at / 1000), {"at"},
                        [M](DeviceState& s, SkPoint, SkPoint m) { s.v["at"] = std::round(clampd(M.at + m.x() * .5, 0, 50) * 10) / 10; });
  at.look = PicHandle::Ring;
  at.reach = 7;
  o.push_back(at);
  o.push_back(handle("rl", M.x(end + M.rl - M.la), M.y(1), col, "Release " + msText(M.rl / 1000), {"rl"},
                     [M, end](DeviceState& s, SkPoint p, SkPoint) { s.v["rl"] = std::round(clampd(M.ms(p.x()) + M.la - end, 10, 1500)); }));
  const double half = end + M.rl * .5;
  PicHandle cv = handle("cv", M.x(half - M.la), M.y(M.gain(half)), kAmber, fmt("Curve %+.0f %%", M.cv * 100), {"cv"},
                        [M](DeviceState& s, SkPoint, SkPoint m) { s.v["cv"] = std::round(clampd(M.cv * 100 - m.y() * 2.5, -100, 100)); });
  cv.look = PicHandle::Ring;
  cv.reach = 8;
  o.push_back(cv);
  PicHandle la = handle("la", M.x(-M.la), M.y(1), white(.8f), "Look-ahead " + msText(M.la / 1000), {"la"},
                        [M](DeviceState& s, SkPoint, SkPoint m) { s.v["la"] = std::round(clampd(M.la - m.x() * .5, 0, 10) * 10) / 10; });
  la.look = PicHandle::Ring;
  la.reach = 8;
  o.push_back(la);
  PicHandle th = handle("th", M.L + 8, M.ly(M.th), SK_ColorWHITE, fmt("Trigger level %.0f dB", M.th), {"th"}, [M](DeviceState& s, SkPoint p, SkPoint) { s.v["th"] = std::round(M.db(p.y())); });
  o.push_back(th);
  if (M.only || (M.fo != "all" && M.fo != "spec"))
    o.push_back(handle("ff", M.fx(M.ff), (M.fT + M.fB) / 2, kTone, "Focus " + hzText(M.ff), {"ff"}, [M](DeviceState& s, SkPoint p, SkPoint) { s.v["ff"] = std::round(clampd(M.hz(p.x()), 30, 8000)); }));
}
bool duckTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {  // what it hears: its list
  if (!DuckBox(d, s, z).word().contains(p.x(), p.y())) return false;
  keys.push_back("menu:fo");
  return true;
}

// ================================================================================================= Black Hole
// Above: one hit and what becomes of its 24 bands, low at the foot and high at the top, over the time. Each stays for
// Stable orbit, then falls towards the horizon (dashed) on its own time: lower, darker, softer. The hole itself is as large
// as Mass. A white hole is the same seen backwards: the sound swells into the next hit. Below: how loud a held sound is on
// its way in, and what comes back: the light ring's copies of the attack, the loop in orbit, the radiation.
struct HoleBox {
  static constexpr int kBands = 24;
  static constexpr double kMax = 4.6;  // seconds shown
  float L = 10, R, T = 24, B, x0, bT, bB;
  double fc[kBands], pos[kBands];
  double m, over, mass, depth, hold, horizon, plunge, edge, shift, bend, dim, tilt, stretch, tear, next = 0;
  double ring, gap, fade, hawk, hawkAt, cap, period, turn, spin;
  int orbits;
  bool white, blue, freeHor, freeOrb, freeHawk;
  std::string trig;
  static double erb(double f) { return 21.4 * std::log10(1 + .00437 * f); }
  static double hzAt(double E) { return (std::pow(10., E / 21.4) - 1) / .00437; }
  static double note(const std::string& s, double def) {
    static const char* const k[] = {"1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64"};
    for (int i = 0; i < 7; ++i) if (s == k[i]) return 4. / (1 << i);
    return def;
  }
  static double part(const std::string& sync) { return sync == "Dotted" ? 1.5 : sync == "Triplet" ? 2. / 3 : 1; }
  HoleBox(const DeviceDef& d, const DeviceState& s, SkSize z) {
    V v{d, s};
    R = z.width() - 10; x0 = L + 6; bB = z.height() - 9; bT = bB - 44; B = bT - 18;
    const double E0 = erb(70), E1 = erb(14000);
    for (int b = 0; b < kBands; ++b) {  // the engine's own bands
      auto cut = [&](int i) { return hzAt(E0 + i * (E1 - E0) / (kBands - 2)); };
      const double lo = b ? cut(b - 1) : .6 * cut(0), hi = b < kBands - 1 ? cut(b) : 1.3 * cut(kBands - 2);
      fc[b] = std::sqrt(lo * hi);
      pos[b] = (double)b / (kBands - 1);
    }
    mass = clampd(v("mass", 60), 0, 150) / 100; m = std::min(mass, 1.); over = std::max(0., mass - 1) / .5;
    depth = clampd(v("depth", -90), -90, -6); hold = clampd(v("hold", 20), 0, 500) / 1000 * (1 - over);
    const double beat = beatSecs();
    const std::string hs = v.text("hsync", "Free"), os = v.text("osync", "Note"), ks = v.text("hdsync", "Free");
    freeHor = hs == "Free"; freeOrb = os == "Free"; freeHawk = ks == "Free";
    horizon = (freeHor ? v("hor", 180) / 1000 : note(v.text("hnote", "1/8"), .5) * part(hs) * beat) * (1 - .6 * over);
    plunge = clampd(v("plunge", 70), 0, 100); edge = clampd(v("edge", 50), 0, 100);
    shift = v("shift", 12); bend = std::max(.05, v("bend", 1)); dim = clampd(v("dim", 50), 0, 100) / 100;
    tilt = clampd(v("tilt", 0), -100, 100) / 100; stretch = clampd(v("tstr", 1), 0, 4); tear = clampd(v("tear", 0), 0, 100) / 100;
    auto on = [&](const char* k) { const std::string x = v.text(k, "0"); return x == "1" || x == "true"; };
    white = v.text("pol", "Black") == "White"; blue = on("blue");
    trig = v.text("trig", "Onsets");
    if (trig == "Grid" || trig == "Both") next = note(v.text("gnote", "1/8"), .5) * part(v.text("gsync", "Note")) * beat;
    ring = v("ring", 0); orbits = (int)std::lround(clampd(v("orbits", 0), 0, 6)); gap = v("pgap", 40) / 1000; fade = v("pfade", 13.6);
    hawk = v("hawk", -90); hawkAt = freeHawk ? v("hdel", 0) / 1000 : std::min(2., note(v.text("hdnote", "1/4"), 1) * part(ks) * beat);
    cap = clampd(v("cap", 0), 0, 100) / 100; period = freeOrb ? v("oper", 250) / 1000 : note(v.text("onote", "1/8"), .5) * part(os) * beat; turn = v("odec", 6);
    spin = clampd(v("spin", 0), 0, 100) / 100;
  }
  float at(double t) const {  // short times get room; a white hole runs towards the hit
    const float u = (float)std::cbrt(clampd(t, 0, kMax) / kMax);
    return white ? R - 6 - (R - 6 - L) * u : x0 + (R - x0) * u;
  }
  double sec(float px) const {
    const double u = clampd(white ? (R - 6 - px) / (R - 6 - L) : (px - x0) / (R - x0), 0, 1);
    return u * u * u * kMax;
  }
  double fall(int b) const { return horizon * std::exp2(-tilt * stretch / 2 * (2 * pos[b] - 1)); }  // seconds from Stable orbit's end to the horizon
  float y(double hz) const { return B - (B - T) * (float)clampd((erb(clampd(hz, 20, 20000)) - erb(fc[0])) / (erb(fc[kBands - 1]) - erb(fc[0])), 0, 1); }
  double shape(double u) const {  // the way down, 1..0 (dsp 1.5: an ease out, a line, a free fall)
    if (u <= 0) return 1;
    if (u >= 1) return 0;
    const double e5 = std::exp(-5.), a = plunge / 50, soft = (std::exp(-5 * u) - e5) / (1 - e5), line = 1 - u;
    if (a <= 1) return (1 - a) * soft + a * line;
    double p = 0, q = 1;  // free fall from rest, turned round by halving
    for (int i = 0; i < 24; ++i) {
      const double r = .5 * (p + q), t = 2 / 3.14159265358979 * (std::acos(std::sqrt(r)) + std::sqrt(r * (1 - r)));
      if (t > u) p = r; else q = r;
    }
    return (2 - a) * line + (a - 1) * .5 * (p + q);
  }
  double kept(double r) const {  // the band's level at this place of its fall
    const double d = std::pow(10., depth * m / 20);
    return r >= 1 ? 1 : r <= 0 ? d : d + (1 - d) * std::pow(r, 1.5 * std::pow(3., (50 - edge) / 50));
  }
  double dark(int b, double r) const {  // Dim
    const double x = dim * m * (1 - r);
    if (x <= 0) return 1;
    const double f = fc[b];
    if (blue) { const double cut = 20 * std::exp(x * 4.605170186), a = 20 / f, c = cut / f; return std::sqrt((1 + a * a * a * a) / (1 + c * c * c * c)); }
    const double cut = 18000 * std::exp(-x * 5.703782475), a = f / 18000, c = f / cut;
    return std::sqrt((1 + a * a * a * a) / (1 + c * c * c * c));
  }
  double bent(int b, double r) const {  // semitones
    const double f = m * (1 - r);
    if (f <= 0) return 0;
    const double w = std::pow(f, bend);
    return (blue ? 1 : -1) * shift * w + (b & 1 ? -.5 : .5) * tear * w;
  }
  double loud(double t) const {  // all bands together, a held sound
    double s = 0;
    for (int b = 0; b < kBands; ++b) { const double r = m <= 0 ? 1 : shape((t - hold) / fall(b)), g = kept(r) * dark(b, r); s += g * g; }
    return std::sqrt(s / kBands);
  }
  float ly(double db) const { return bT + (bB - bT) * (float)clampd(db / -90, 0, 1); }
  double db(float py) const { return clampd((py - bT) / (bB - bT), 0, 1) * -90; }
  float hr() const { return 9 + 17 * (float)mass; }
  SkPoint hole() const {  // it stands behind the horizon, inside the picture
    const float x = at(hold + horizon) + (white ? -1 : 1) * (hr() + 3);
    return {std::clamp(x, L + hr() * .4f, R - hr() * .4f), (T + B) / 2 + 3};
  }
  SkRect word() const { return SkRect::MakeLTRB(L, 1, L + 66, 18); }
};

void holePaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const HoleBox H(a.d, a.s, z);
  const SkColor col = a.col, end = H.blue ? kBand[2] : kBand[0];
  const float w = text(c, a, H.white ? "White hole" : "Black hole", H.L, 13, col, 9.5f, 0, true);
  text(c, a, H.m <= 0 ? "nothing falls at Mass 0" : (H.white ? "swells for " : "gone after ") + msText(H.hold + H.horizon) + (H.trig == "Grid" ? ", on the grid" : H.trig == "Sidechain" ? ", from the trigger" : ""),
       H.L + w + 7, 13, white(.5f), 9);
  for (double t : {.02, .1, .5, 2.}) {
    vline(c, H.at(t), H.T, H.bB, stroke(white(.045f), 1));
    text(c, a, t < 1 ? fmt("%.0f ms", t * 1000) : "2 s", H.at(t) + (H.white ? -3 : 3), H.B + 9, white(.22f), 8, H.white ? 2 : 0);
  }
  vline(c, H.at(0), H.T, H.bB, stroke(white(.6f), 1.5f));
  const double until = H.next > 0 ? std::min(H.next, HoleBox::kMax) : HoleBox::kMax;
  // ---- the horizon, then the bands on their way
  if (H.m > 0) {
    SkPathBuilder p;
    for (int b = 0; b < HoleBox::kBands; ++b) { const float X = H.at(H.hold + H.fall(b)), Y = H.y(H.fc[b]); if (b) p.lineTo(X, Y); else p.moveTo(X, Y); }
    c->drawPath(p.detach(), stroke(withAlpha(end, .5f), 1, true));
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(H.L, H.T - 3, H.R, H.B + 3));
  for (int b = 0; b < HoleBox::kBands; ++b) {
    const double tf = H.fall(b);
    float px = H.at(0), py = H.y(H.fc[b]);
    const double stay = std::min(until, H.m <= 0 ? until : H.hold);
    const float sx = H.at(stay);
    if (std::fabs(sx - px) > .5f) c->drawLine(px, py, sx, py, stroke(withAlpha(col, .8f), 1.4f));
    px = sx;
    if (H.m <= 0) continue;
    for (int i = 1; i <= 20; ++i) {
      const double u = i / 20., t = H.hold + u * u * tf;  // the axis has more room for the start
      if (t > until) break;
      const double r = H.shape(u * u), g = H.kept(r) * H.dark(b, r);
      const float X = H.at(t), Y = H.y(H.fc[b] * std::exp2(H.bent(b, r) / 12)), lit = (float)std::pow(g, .3);
      if (lit > .03f) c->drawLine(px, py, X, Y, stroke(withAlpha(ui::mix(col, end, (float)(H.m * (1 - r))), .8f * lit), .5f + .9f * lit));
      px = X; py = Y;
    }
    const float rest = (float)std::pow(H.kept(0) * H.dark(b, 0), .3);  // what Depth leaves of it
    if (rest > .06f && H.hold + tf < until) c->drawLine(px, py, H.at(until), py, stroke(withAlpha(end, .7f * rest), .5f + .5f * rest));
  }
  // ---- the hole
  if (H.m > 0) {
    const SkPoint h = H.hole();
    const float r = H.hr();
    for (int i = 0; i < 3; ++i) {
      const float k = 1.55f + i * .22f;
      c->drawOval(SkRect::MakeLTRB(h.x() - r * k, h.y() - r * k * .32f, h.x() + r * k, h.y() + r * k * .32f), stroke(withAlpha(col, (.12f + .5f * (float)H.spin) * (1 - i * .25f)), 1.2f));
    }
    c->drawCircle(h.x(), h.y(), r, fill(H.white ? flatPage(0xffe9edf5) : 0xff000000));
    c->drawCircle(h.x(), h.y(), r, stroke(ui::mix(col, SK_ColorWHITE, .45f), 1.4f + (float)std::max(0., H.ring) * .16f));
    for (int i = 1; i <= H.orbits; ++i) c->drawCircle(h.x(), h.y(), r + i * 3.f, stroke(withAlpha(kAmber, .7f * (float)std::pow(10., -H.fade * i / 60)), 1));
  }
  c->restore();
  if (H.next > 0 && H.next < HoleBox::kMax) {
    vline(c, H.at(H.next), H.T, H.bB, stroke(white(.5f), 1, true));
    text(c, a, H.white ? "last hit" : "next hit", H.at(H.next) + (H.white ? -3 : 3), H.B + 9, white(.5f), 8, H.white ? 2 : 0);
  }
  // ---- how loud
  c->drawRRect(cornered(SkRect::MakeLTRB(H.L, H.bT, H.R, H.bB), 3), fill(white(.04f)));
  for (double d : {-30., -60.}) hline(c, H.ly(d), H.L, H.R, stroke(white(.045f), 1));
  auto way = [&](auto level, double from) {
    SkPathBuilder p;
    bool open = false;
    for (float X = H.L; X <= H.R; X += 2) {
      const double t = H.sec(X) - from;
      if (H.sec(X) > until + 1e-9 || t < 0) { if (open) break; continue; }
      const float Y = H.ly(20 * std::log10(std::max(1e-6, level(t))));
      if (open) p.lineTo(X, Y); else p.moveTo(X, Y);
      open = true;
    }
    return p;
  };
  if (H.white) {
    SkPathBuilder p = way([&](double t) { return H.loud(t); }, 0);
    c->drawPath(p.detach(), stroke(col, 1.8f));
  } else area(c, way([&](double t) { return H.loud(t); }, 0), H.at(0), H.at(until), H.bB, down(H.bT, H.bB, withAlpha(col, .3f), withAlpha(col, .04f)), stroke(col, 1.8f));
  if (H.hawk > -90 && !H.white) c->drawPath(way([&](double t) { const double g = H.loud(t); return std::pow(10., H.hawk / 20) * std::sqrt(std::max(0., 1 - g * g)); }, H.hawkAt).detach(), stroke(kAmber, 1.4f, true, 2, 2));
  auto mark = [&](double t, double db, SkColor ink, float wide) { if (t < HoleBox::kMax && db > -88) c->drawRect(SkRect::MakeLTRB(H.at(t) - wide / 2, H.ly(db), H.at(t) + wide / 2, H.bB), fill(ink)); };
  if (!H.white) {
    for (int i = 1; i <= H.orbits; ++i) mark(i * H.gap, H.ring - H.fade * i, withAlpha(kAmber, .85f), 2);
    if (H.cap > 0) for (int i = 1; i <= 24; ++i) mark(i * H.period, 20 * std::log10(H.cap * H.m) - H.turn * (i - 1), withAlpha(kTone, .8f), 3);
  }
}

// The engine tells, 48 times a second: how loud each band is let through (dB, 24 of them), how far each has fallen (1 = still in
// orbit), 48 the flash of a hit, 50 and 51 the loop in orbit (where it is, how loud), 52 the radiation, 55 how many hits so far.
// A dot on every band's path is that band now; together they are the hit on its way in. The one below is all of them.
bool holeTold(const std::vector<float>& r) {
  if (r.size() < 56) return false;
  for (size_t b = 0; b < HoleBox::kBands; ++b) if (r[b] > -70) return true;
  return r[51] > -70 || r[52] > -70;
}
struct HoleKept { double hits = -1, since = 0; };  // when the last hit came
void holeMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const HoleBox H(a.d, a.s, z);
  if (!a.heard->kept) a.heard->kept = std::make_shared<HoleKept>();
  HoleKept& k = *std::static_pointer_cast<HoleKept>(a.heard->kept);
  auto told = [&](size_t i, double d = -120) { return a.heard->rep(i, d); };
  if (told(55, 0) != k.hits) { k.hits = told(55, 0); k.since = a.heard->now; }
  const double until = H.next > 0 ? std::min(H.next, HoleBox::kMax) : HoleBox::kMax, since = std::min(a.heard->now - k.since, until);
  double way[41];  // the way down as a table, 1..0
  for (int i = 0; i <= 40; ++i) way[i] = H.shape(i / 40.);
  auto when = [&](int b, double r) {  // seconds after the hit
    if (H.m <= 0) return since;
    if (r >= 1) return std::min(since, H.hold);
    if (r <= 0) return std::min(std::max(since, H.hold + H.fall(b)), until);
    int i = 0;
    while (i < 39 && way[i + 1] > r) ++i;
    return H.hold + H.fall(b) * (i + clampd((way[i] - r) / std::max(1e-9, way[i] - way[i + 1]), 0, 1)) / 40;
  };
  const int n = (int)clampd(std::lround(V{a.d, a.s}("grain", 24)), 1, HoleBox::kBands);  // it may work with fewer bands than are drawn
  c->save();
  c->clipRect(SkRect::MakeLTRB(H.L, H.T - 3, H.R, H.B + 3));
  double loudest = -120, all = 0, mid = 0;
  for (int i = 0; i < n; ++i) {
    const int b = n > 1 ? (int)std::lround((double)i * (HoleBox::kBands - 1) / (n - 1)) : 0;
    const double r = clampd(told((size_t)(24 + i), 1), 0, 1), t = when(b, r), g = H.kept(H.m > 0 ? r : 1) * H.dark(b, r), db = told((size_t)i);
    loudest = std::max(loudest, db);
    all += g * g / n;
    mid += t / n;
    if (const float lit = (float)clampd((db + 60) / 50, 0, 1); lit > 0)
      c->drawCircle(H.at(t), H.y(H.fc[b] * std::exp2(H.bent(b, r) / 12)), 1 + 1.6f * lit, fill(white(.35f + .65f * lit)));
  }
  if (H.m > 0) {
    const SkPoint h = H.hole();
    const float r = H.hr();
    if (const float f = (float)told(48, 0) * (Heard::calm ? .35f : 1); f > .03f) c->drawCircle(h.x(), h.y(), r + 1.5f, stroke(white(std::min(1.f, f)), 2.5f));
    if (const float f = (float)clampd((told(52) + 60) / 50, 0, 1); f > 0) c->drawCircle(h.x(), h.y(), r + 4, stroke(withAlpha(kAmber, .3f + .7f * f), 1 + 2 * f));
    if (const float f = (float)clampd((told(51) + 60) / 50, 0, 1); f > 0) {
      const double turn = told(50, 0) * 2 * 3.14159265358979;
      c->drawCircle(h.x() + r * 1.55f * (float)std::cos(turn), h.y() + r * 1.55f * .32f * (float)std::sin(turn), 2 + 2 * f, fill(kTone));
    }
  }
  c->restore();
  if (loudest > -60) liveSpot(c, H.at(mid), H.ly(0), H.ly(20 * std::log10(std::max(1e-6, std::sqrt(all)))));
}

void holeHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  const HoleBox H(d, s, z);
  V v{d, s};
  const SkColor col = d.color;
  auto ringed = [&](PicHandle h, float reach = 8) { h.look = PicHandle::Ring; h.reach = reach; o.push_back(std::move(h)); };
  // a time by its name where a note value sets it
  auto toNote = [](DeviceState& s, const char* k, double sec, double part) {
    static const char* const n[] = {"1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64"};
    const char* best = n[0];
    double off = 1e9;
    for (const char* q : n) if (const double e = std::fabs(std::cbrt(HoleBox::note(q, 1) * part * beatSecs()) - std::cbrt(sec)); e < off) { off = e; best = q; }
    s.s[k] = best;
  };
  const SkPoint h = H.hole();
  o.push_back(handle("mass", h.x(), h.y() - H.hr(), SK_ColorWHITE, "Mass " + pct(H.mass * 100), {"mass"}, [H](DeviceState& s, SkPoint, SkPoint m) { s.v["mass"] = std::round(clampd(H.mass * 100 - m.y() * 2, 0, 150)); }));
  if (H.m > 0) {
    const double slow = 1 - .6 * H.over;
    o.push_back(handle("hor", H.at(H.hold + H.horizon), (H.T + H.B) / 2, col, "Horizon " + (H.freeHor ? msText(H.horizon / slow) : v.text("hnote", "1/8") + (v.text("hsync", "Free") == "Dotted" ? " dotted" : v.text("hsync", "Free") == "Triplet" ? " triplet" : "")),
                       {"hor", "c:hnote"}, [H, slow, toNote, x = H.at(H.hold + H.horizon), part = HoleBox::part(v.text("hsync", "Free"))](DeviceState& s, SkPoint, SkPoint m) {
                         const double t = std::max(.005, (H.sec(x + m.x()) - H.hold) / slow);
                         if (H.freeHor) s.v["hor"] = clampd(std::round(t * 1000), 5, 4000); else toNote(s, "hnote", t, part);
                       }));
    const int hi = HoleBox::kBands - 1;
    if (H.stretch > 0)
      ringed(handle("tilt", H.at(H.hold + H.fall(hi)), H.y(H.fc[hi]), kSoft, fmt("Tilt %+.0f %%", H.tilt * 100), {"tilt"}, [H, x = H.at(H.hold + H.fall(HoleBox::kBands - 1))](DeviceState& s, SkPoint, SkPoint m) {
        const double t = std::max(1e-4, H.sec(x + m.x()) - H.hold);
        s.v["tilt"] = std::round(clampd(-std::log2(t / H.horizon) * 2 / H.stretch, -1, 1) * 100);
      }));
    if (H.over < 1)  // the heaviest hole has no stable orbit left
      ringed(handle("hold", H.at(H.hold), H.y(H.fc[2]), col, "Stable orbit " + msText(v("hold", 20) / 1000), {"hold"}, [H, x = H.at(H.hold)](DeviceState& s, SkPoint, SkPoint m) {
        s.v["hold"] = std::round(clampd(H.sec(x + m.x()) / (1 - H.over) * 1000, 0, 500));
      }));
    const int b = 17;  // where a band arrives is how far it bends
    const double w = std::pow(H.m, H.bend);
    ringed(handle("shift", H.at(H.hold + H.fall(b) * .94), H.y(H.fc[b] * std::exp2((H.blue ? 1 : -1) * H.shift * w / 12)), H.blue ? kBand[2] : kBand[0], fmt(H.blue ? "Blueshift %.3g st" : "Redshift %.3g st", H.shift), {"shift"},
                  [H](DeviceState& s, SkPoint, SkPoint m) { s.v["shift"] = clampd(std::round((H.shift + (H.blue ? -1 : 1) * m.y() * .4) * 10) / 10, 0, 36); }));
    // ---- how loud
    const double half = H.hold + H.horizon * .5;
    ringed(handle("fall", H.at(half), H.ly(20 * std::log10(std::max(1e-6, H.loud(half)))), col, "Plunge " + pct(H.plunge) + ", Edge " + pct(H.edge), {"plunge", "edge"}, [H](DeviceState& s, SkPoint, SkPoint m) {
      s.v["plunge"] = std::round(clampd(H.plunge - m.y() * 2, 0, 100));
      if (std::fabs(m.x()) > 3) s.v["edge"] = std::round(clampd(H.edge + (H.white ? -1 : 1) * m.x(), 0, 100));
    }));
    o.push_back(handle("depth", H.white ? H.L + 7 : H.R - 7, H.ly(H.depth * H.m), col, H.depth <= -90 ? "Depth: silent" : fmt("Depth %.0f dB", H.depth), {"depth"},
                       [H](DeviceState& s, SkPoint p, SkPoint) { s.v["depth"] = std::round(clampd(H.db(p.y()) / H.m, -90, -6)); }));
  }
  if (H.white) return;
  if (H.orbits > 0)
    ringed(handle("gap", H.at(H.gap), H.ly(H.ring - H.fade), kAmber, "Gap " + msText(H.gap) + fmt(", Fade %.3g dB", H.fade), {"pgap", "pfade"}, [H](DeviceState& s, SkPoint p, SkPoint m) {
      if (std::fabs(m.x()) > 2) s.v["pgap"] = std::round(clampd(H.sec(H.at(H.gap) + m.x()) * 1000, 5, 250));
      s.v["pfade"] = std::round(clampd(H.ring - H.db(p.y()), 3, 30) * 10) / 10;
    }));
  if (H.m > 0) {  // both start at the foot, where they are off: pull them up
    o.push_back(handle("cap", H.at(H.period), H.ly(H.cap > 0 ? 20 * std::log10(H.cap * H.m) : -90), kTone, "Orbit: Capture " + pct(H.cap * 100) + ", Period " + (H.freeOrb ? msText(H.period) : v.text("onote", "1/8")), {"cap", "oper", "c:onote"},
                       [H, toNote, part = HoleBox::part(v.text("osync", "Note"))](DeviceState& s, SkPoint p, SkPoint m) {
                         const double q = H.db(p.y());
                         s.v["cap"] = q < -84 ? 0 : std::round(clampd(std::pow(10., q / 20) / H.m, 0, 1) * 100);
                         if (std::fabs(m.x()) < 3) return;
                         const double t = H.sec(H.at(H.period) + m.x());
                         if (H.freeOrb) s.v["oper"] = std::round(clampd(t * 1000, 20, 2000)); else toNote(s, "onote", t, part);
                       }));
    float hx = H.at(H.hawkAt + H.hold + H.horizon);
    if (std::fabs(hx - H.at(H.period)) < 13) hx = H.at(H.period) + 13;
    PicHandle k = handle("hawk", std::min(hx, H.R - 22), H.ly(H.hawk), kAmber, H.hawk <= -90 ? "Radiation: off" : fmt("Radiation %.0f dB", H.hawk) + (H.hawkAt > 0 ? " after " + msText(H.hawkAt) : ""), {"hawk", "hdel"},
                         [H](DeviceState& s, SkPoint p, SkPoint m) {
                           s.v["hawk"] = std::round(H.db(p.y()));
                           if (H.freeHawk && std::fabs(m.x()) > 4) s.v["hdel"] = std::round(clampd((H.sec(H.at(H.hawkAt + H.hold + H.horizon) + m.x()) - H.hold - H.horizon) * 1000, 0, 2000));
                         });
    k.reach = 10;
    o.push_back(k);
  }
}
bool holeTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {  // black or white
  if (!HoleBox(d, s, z).word().contains(p.x(), p.y())) return false;
  keys.push_back("menu:pol");
  return true;
}
}  // namespace

void duckAndHolePics(std::map<std::string, InstPic>& o) {
  InstPic duck{250, duckPaint, duckHandles};
  duck.tap = duckTap;
  duck.over = duckOver;
  o["duck"] = duck;
  InstPic hole{300, holePaint, holeHandles};
  hole.tap = holeTap;
  hole.told = holeTold;
  hole.move = holeMove;
  o["bhole"] = hole;
}
}  // namespace fn::dev
