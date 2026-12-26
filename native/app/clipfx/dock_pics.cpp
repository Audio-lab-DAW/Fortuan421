// Fortuan Native: the pictures of the clip devices in the dock (see dock.h), drawn after the old web app's: the clip as it
// sounds now with its fade dots and warp markers, the found notes, the repair devices' curves, the gain line, the slices.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../../engine/jobs/aj_pitch.h"
#include "core/safe_text.h"
#include "core/ui/label_text.h"
#include "arrange/draw_util.h"
#include "clipfx/dock.h"
#include "clipfx/gain_edit.h"
#include "clipfx/pipeline.h"
#include "clipfx/slices.h"
#include "clipfx/tools.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "pianoroll/note_ops.h"
#include "rest/rest.h"
#include "scene.h"
#include "spectral/dsp.h"
#include "spectral/repair.h"

namespace fn::clipfx {
using fm::Value;
using namespace ui;

namespace {
constexpr SkColor kMark = 0xffffd35a, kWarm = 0xffff8f6b, kLilac = 0xffc9b8ff;
SkColor dark() { return flatLook() ? pageTheme().well : 0xff0a0c13; }  // the ground of the pictures, and writing on a light patch
SkColor blue() { return flatLook() ? pageTheme().accent : 0xff63ccff; }
Value N(double d) { return Value::num(d); }
std::string fmt(const char* f, double v) { char b[48]; std::snprintf(b, sizeof b, f, v); return b; }
std::string sign(double v, const char* f = "%.0f") { return (v > 0 ? "+" : v < 0 ? "−" : "") + fmt(f, std::fabs(v)); }
SkPaint stroke(SkColor c, float w) { SkPaint p = lineP(c, w); p.setAntiAlias(true); return p; }
SkPaint dashed(SkColor c, float w, float a, float b) {
  SkPaint p = stroke(c, w);
  const SkScalar d[2] = {a, b};
  p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(d, 2), 0));
  return p;
}

// a wave between x0 and x1 as one shape. level(u) scales it at u = 0..1 of the drawn part
template <class F>
void drawWave(SkCanvas* c, const WaveCols& w, double a, double b, const SkRect& r, SkColor col, F level, bool back = false) {
  const int n = std::max(1, (int)std::lround(r.width() * 2));
  const float mid = r.centerY(), half = r.height() / 2;
  SkPath p;
  std::vector<SkPoint> low;
  low.reserve((size_t)n + 1);
  for (int i = 0; i <= n; ++i) {
    const double u = (double)i / n, v = back ? 1 - u : u;
    float l, h;
    w.range(a + (b - a) * v, a + (b - a) * v + (b - a) / n, l, h);
    const float g = (float)level(u), x = r.left() + (float)u * r.width();
    const float t = mid - std::max(.5f, std::min(half, h * g * half)), z = mid + std::max(.5f, std::min(half, -l * g * half));
    i ? p.lineTo(x, t) : p.moveTo(x, t);
    low.push_back({x, z});
  }
  for (size_t i = low.size(); i-- > 0;) p.lineTo(low[i]);
  p.close();
  c->drawPath(p, fillP(col));
}

class Pic : public View {
 public:
  Pic(ClipDock& d, std::string name) : D(d), fName(std::move(name)) { clips = true; }
  std::string describe() const override { return fName; }

 protected:
  void back(SkCanvas* c) { c->drawRRect(SkRRect::MakeRectXY(bounds(), cardCorner(8), cardCorner(8)), fillP(dark())); }
  void wait(SkCanvas* c, const Ctx& x) { textAt(c, x, "Listening to the clip\u2026", 10, bounds().centerY(), 11, 0x59ffffff); }
  ClipDock& D;

 private:
  std::string fName;
};

// ================================================================================================= Audio Clip
class ClipPic : public Pic {
 public:
  explicit ClipPic(ClipDock& d) : Pic(d, "clip picture") {}
  static constexpr float L = 18, R = 8, T = 22, Bm = 24;
  SkRect area() const { return SkRect::MakeLTRB(L, T, bounds().width() - R, bounds().height() - Bm); }
  bool warping() const { return D.tab("clip") == "warp" && D.job().warp.on; }
  float xBeat(double b) const { const SkRect a = area(); return a.left() + (float)((b - D.job().off) / D.job().len) * a.width(); }
  double beatOf(double s) const {
    const auto& P = D.job().warp.pts;
    size_t i = 1;
    while (i + 1 < P.size() && P[i].first < s) ++i;
    return P[i - 1].second + (P[i].second - P[i - 1].second) * (s - P[i - 1].first) / std::max(1e-9, P[i].first - P[i - 1].first);
  }
  double secOf(double b) const {
    const auto& P = D.job().warp.pts;
    size_t i = 1;
    while (i + 1 < P.size() && P[i].second < b) ++i;
    return P[i - 1].first + (P[i].first - P[i - 1].first) * (b - P[i - 1].second) / std::max(1e-9, P[i].second - P[i - 1].second);
  }
  int marker(float x) const {
    if (!warping()) return -1;
    const auto& P = D.job().warp.pts;
    int at = -1;
    float best = 6;
    for (int i = 1; i + 1 < (int)P.size(); ++i) if (const float d = std::fabs(xBeat(P[(size_t)i].second) - x); d < best) { best = d; at = i; }
    return at;
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    back(c);
    const ClipJob& j = D.job();
    const SkRect b = bounds(), a = area();
    const std::vector<std::string> sel = D.tab("clip") == "spread" ? D.audioSelection() : std::vector<std::string>();
    if (sel.size() > 1) { spread(c, x, sel); return; }
    const float mid = a.centerY();
    const double bars = j.len / 4;
    std::string name = j.name.empty() ? "Audio clip" : j.name;
    while (!name.empty() && textW(x, name, 10.5f) > a.width() - 60) utf8::pop(name);
    textAt(c, x, name, a.left(), 14, 10.5f, 0xbfffffff, false, true);
    const std::string len = bars >= 1 ? fmt("%.4g", std::round(bars * 100) / 100) + (bars == 1 ? " bar" : " bars") : fmt("%.4g", std::round(j.len * 100) / 100) + " beats";
    textAt(c, x, len, a.right() - textW(x, len, 10.5f), 14, 10.5f, 0x66ffffff);
    if (bars <= 64)
      for (double i = 0, st = bars > 16 ? 4 : 1; i <= bars; i += st)
        c->drawRect(SkRect::MakeXYWH(std::round(a.left() + (float)(i / bars) * a.width()), a.top(), 1, a.height()), fillP(std::fmod(i / st, 4) != 0 ? 0x0affffff : 0x17ffffff));
    c->drawRect(SkRect::MakeXYWH(a.left(), std::round(mid), a.width(), 1), fillP(0x1affffff));
    auto fade = [&](double u) {
      const double t = u * j.len;
      double v = 1;
      if (j.fi > 0 && t < j.fi) v = fadeShape(t / j.fi, j.fic, j.fis);
      if (j.fo > 0 && t > j.len - j.fo) v = std::min(v, fadeShape((j.len - t) / j.fo, j.foc, j.fos));
      return v;
    };
    if (const WaveCols* w = D.wave()) {
      const double g = dbToGain(j.gain);
      if (std::fabs(j.gain) > .05) drawWave(c, *w, 0, 1, a, 0x29ffffff, [](double) { return 1.0; });
      drawWave(c, *w, 0, 1, a, D.color(), [&](double u) { return g * fade(u); });
      if (D.sound() && !D.sound()->used) textAt(c, x, "This clip\u2019s audio is missing", a.left() + 6, mid - 8, 11, 0x99ffffff);
    } else wait(c, x);
    if (warping()) {
      if (D.sound()) for (double s : D.sound()->hits) {
        const float q = xBeat(beatOf(s));
        if (q >= a.left() && q <= a.right()) c->drawRect(SkRect::MakeXYWH(std::round(q), a.bottom() - 7, 1, 7), fillP(0xb3ffffff));
      }
      const auto& P = j.warp.pts;
      for (int i = 1; i + 1 < (int)P.size(); ++i) {
        const float q = std::round(xBeat(P[(size_t)i].second)) + .5f;
        if (q < a.left() - 4 || q > a.right() + 4) continue;
        const SkPaint p = fillP(flatLook() ? (i == fMark ? x.th.accent : x.th.ink) : i == fMark ? 0xfffff3c0 : kMark);
        c->drawRect(SkRect::MakeXYWH(q - .5f, a.top(), 1, a.height()), p);
        SkPath t;
        t.moveTo(q - 4, a.top()); t.lineTo(q + 4, a.top()); t.lineTo(q, a.top() + 8); t.close();
        c->drawPath(t, p);
      }
    }
    // the fades as white curves with a dot to drag
    const float half = a.height() / 2 - 2, xi = a.left() + (float)(j.fi / j.len) * a.width(), xo = a.right() - (float)(j.fo / j.len) * a.width();
    for (int k = 0; k < 2; ++k) {
      if ((k ? j.fo : j.fi) <= 0) continue;
      SkPath p;
      for (int i = 0; i <= 24; ++i) {
        const double u = i / 24.0;
        const float px = k ? xo + (a.right() - xo) * (float)u : a.left() + (xi - a.left()) * (float)u;
        const float py = mid - half * (float)(k ? fadeShape(1 - u, j.foc, j.fos) : fadeShape(u, j.fic, j.fis));
        i ? p.lineTo(px, py) : p.moveTo(px, py);
      }
      c->drawPath(p, stroke(0xffffffff, 1.4f));
    }
    for (float q : {xi, xo}) { c->drawCircle(q, a.top(), 4, fillP(0xffffffff)); c->drawCircle(q, a.top(), 1.6f, fillP(dark())); }
    // the pitch on the left rail, the direction under the wave
    const double st = j.st + j.ct / 100;
    c->drawRect(SkRect::MakeXYWH(7, a.top(), 2, a.height()), fillP(0x14ffffff));
    for (int i = -12; i <= 12; i += 6) c->drawRect(SkRect::MakeXYWH(5, std::round(mid - (float)i * a.height() / 26), 6, 1), fillP(0x40ffffff));
    c->drawCircle(8, mid - (float)std::clamp(st, -12.5, 12.5) * a.height() / 26, 3.5f, fillP(st != 0 ? blue() : 0x80ffffff));
    for (int i = 0; i < 16; ++i) textAt(c, x, j.rev ? "‹" : "›", a.left() + (i + .4f) * a.width() / 16, b.height() - Bm + 15, 9, j.rev ? kWarm : 0x38ffffff, false, true);
    float bx = a.right();
    auto badge = [&](const std::string& t, SkColor k) {
      const float w = textW(x, t, 9.5f) + 11;
      bx -= w;
      c->drawRect(SkRect::MakeXYWH(bx, a.top() + 5, w, 15), fillP(k));
      textAt(c, x, t, bx + 5, a.top() + 16, 9.5f, dark(), false, true);
      bx -= 4;
    };
    if (j.mono) badge("Mono", kLilac);
    if (j.swap) badge("L⇄R", kLilac);
    if (j.pol) badge("Ø", kLilac);
    if (st != 0) badge(sign(st, j.ct != 0 ? "%.2f" : "%.0f") + " st", blue());
    if (j.rev) badge("Reversed", kWarm);
    if (std::fabs(j.gain) > .05) badge(sign(j.gain, "%.1f") + " dB", D.color());
  }

  // Spread: where each selected clip's gain and pitch stand
  void spread(SkCanvas* c, const Ctx& x, const std::vector<std::string>& ids) {
    const SkRect b = bounds();
    textAt(c, x, std::to_string(ids.size()) + " clips selected", 14, 16, 10.5f, 0xbfffffff, false, true);
    for (int k = 0; k < 2; ++k) {
      const float y = b.height() * (.42f + k * .34f), m = b.centerX();
      textAt(c, x, k ? "Pitch" : "Gain", 14, y - 20, 10.5f, 0x73ffffff, false, true);
      c->drawRect(SkRect::MakeXYWH(14, y, b.width() - 28, 1), fillP(0x1fffffff));
      c->drawRect(SkRect::MakeXYWH(m, y - 14, 1, 28), fillP(0x1fffffff));
      for (size_t i = 0; i < ids.size(); ++i) {
        const Value v = D.M().clip(ids[i]);
        const double q = k ? (v.get("cd").get("st").num() + v.get("cd").get("ct").num() / 100) / 12 : v.get("gain").num() / 24;
        const float px = m + (float)std::clamp(q, -1.0, 1.0) * (m - 22);
        c->drawRect(SkRect::MakeLTRB(std::min(px, m), y - 1, std::max(px, m), y + 2), fillP(withAlpha(D.color(), .25f)));
        c->drawCircle(px, y, 4.5f, fillP(D.color()));
        if (ids.size() < 10) textAt(c, x, std::to_string(i + 1), px - 2, y + 2.5f, 7, dark(), false, true);
      }
    }
  }

  void setMarkers(std::vector<std::pair<double, double>> P, const char* label, bool live) {
    const Value w = D.val().get("warp");
    std::vector<Value> A;
    for (auto& q : P) {
      Value v;
      for (size_t i = 0; i < w.get("pts").size(); ++i) if (w.get("pts").at(i).get("s").num() == q.first) v = w.get("pts").at(i);  // keeps what else a marker carries
      if (!v.isObj()) v = fm::objWith(fm::emptyObj(), fm::key("s"), N(q.first));
      if (v.find("b") && std::fabs(v.get("b").num() - q.second) > 1e-9)  // moved by hand: no longer Quantize's or Sensitivity's
        for (const char* k : {"o", "h"}) if (v.find(k)) v = fm::objWithout(v, fm::key(k));
      A.push_back(fm::objWith(v, fm::key("b"), N(q.second)));
    }
    D.set({{"warp", fm::objWith(w, fm::key("pts"), fm::makeArr(std::move(A)))}}, label, live);
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    const ClipJob& j = D.job();
    const SkRect a = area();
    if (e.kind == PointerEvent::Down) {
      fFade = 0;
      fMark = -1;
      fMoved = false;
      if (e.button == 1) {
        const int i = marker(p.x());
        if (i < 0) return false;
        auto P = j.warp.pts;
        P.erase(P.begin() + i);
        setMarkers(P, "Remove a warp marker", false);
        return true;
      }
      if (e.button != 0 || D.tab("clip") == "spread") return false;
      const float xi = a.left() + (float)(j.fi / j.len) * a.width(), xo = a.right() - (float)(j.fo / j.len) * a.width(), di = std::fabs(p.x() - xi), od = std::fabs(p.x() - xo);
      if (std::fabs(p.y() - a.top()) < 13 && std::min(di, od) < 10) { fFade = di <= od ? 1 : 2; return true; }
      if (!warping()) return true;
      if (e.clicks >= 2) return addMarker(p.x());
      fMark = marker(p.x());
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fFade) {
      const double u = (p.x() - a.left()) / a.width() * j.len;
      if (fFade == 1) D.set({{"fi", N(std::clamp(u, 0.0, j.len - j.fo))}}, "Fade in", true);
      else D.set({{"fo", N(std::clamp(j.len - u, 0.0, j.len - j.fi))}}, "Fade out", true);
      fMoved = true;
      return true;
    }
    if (e.kind == PointerEvent::Move && fMark > 0 && fMark + 1 < (int)j.warp.pts.size()) {
      auto P = j.warp.pts;
      const double og = D.val().get("start").num() - j.off;
      double b = j.off + (p.x() - a.left()) / a.width() * j.len;
      if (!(e.mods & kShift) && D.hooks().snap) b = D.hooks().snap(b + og, false) - og;
      const size_t i = (size_t)fMark;
      P[i].second = std::clamp(b, P[i - 1].second + .001, P[i + 1].second - .001);
      setMarkers(P, "Move a warp marker", true);
      fMoved = true;
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      if (fMoved) D.end();
      fFade = 0;
      fMark = -1;
      fMoved = false;
      invalidate();
      return true;
    }
    return false;
  }
  bool addMarker(float x) {
    auto P = D.job().warp.pts;
    const SkRect a = area();
    double s = -1;
    float best = 6;
    if (D.sound()) for (double h : D.sound()->hits) if (const float d = std::fabs(xBeat(beatOf(h)) - x); d < best) { best = d; s = h; }
    if (s < 0) s = secOf(D.job().off + (x - a.left()) / a.width() * D.job().len);
    if (s <= P.front().first + .002 || s >= P.back().first - .002) return true;
    for (auto& q : P) if (std::fabs(q.first - s) < .004) return true;
    P.push_back({s, beatOf(s)});
    std::sort(P.begin(), P.end());
    setMarkers(P, "Add a warp marker", false);
    return true;
  }

 private:
  int fFade = 0, fMark = -1;
  bool fMoved = false;
};

// ================================================================================================= Pitch Editor
class PitchPic : public Pic {
 public:
  PitchPic(ClipDock& d, bool big) : Pic(d, big ? "large pitch picture" : "pitch picture"), fBig(big) {
    tip = "Notes of the clip: drag up/down to retune, double-click to split. Wheel = up/down, Shift+wheel = sideways, Ctrl/\u2318+wheel = zoom";
  }
  static constexpr float kKeys = 26;
  struct Geo { double lo, rh, t0, sec, sh; SkRect r; };
  // both pictures show the same part of the clip (ClipDock::pitchView)
  Geo geo(const std::vector<rest::PeNote>& n) const {
    const ClipJob& j = D.job();
    ClipDock::PitchView& V = D.pitchView;
    Geo g;
    g.r = SkRect::MakeLTRB(kKeys, 4, bounds().width() - 4, bounds().height() - 4);
    g.sh = j.st + j.ct / 100;
    const double t0 = j.offSec(), sec = std::max(1e-6, j.lenSec());
    if (V.clip != D.clipId() || V.span <= 0) {
      double lo = 1e9, hi = -1e9;
      for (auto& q : n) { lo = std::min(lo, q.p + q.d + g.sh); hi = std::max(hi, q.p + q.d + g.sh); }
      if (lo > hi) { lo = 55; hi = 72; }
      V.clip = D.clipId();
      V.span = std::max(14.0, hi - lo + 6);
      V.lo = (lo + hi) / 2 - V.span / 2;
      V.sec = 0;
    }
    if (V.sec <= 0 || V.of0 != t0 || V.ofSec != sec) { V.t0 = V.of0 = t0; V.sec = V.ofSec = sec; }  // new or trimmed: all of it
    g.t0 = V.t0;
    g.sec = V.sec;
    g.lo = V.lo;
    g.rh = g.r.height() / V.span;
    return g;
  }
  static float x(const Geo& g, double s) { return g.r.left() + (float)((s - g.t0) / g.sec) * g.r.width(); }
  static float y(const Geo& g, double m) { return (float)(g.r.bottom() - (m - g.lo) * g.rh); }
  SkRect box(const Geo& g, const rest::PeNote& n, bool was = false) const {
    const float h = std::clamp((float)g.rh * .9f, 5.f, 40.f), a = x(g, was ? n.s : n.at(n.s)), b = x(g, was ? n.e : n.at(n.e)), m = y(g, n.p + (was ? 0 : n.d) + g.sh);
    return SkRect::MakeLTRB(a, m - h / 2, std::max(a + 3, b), m + h / 2);
  }

  void paint(SkCanvas* c, const Ctx& ctx) override {
    back(c);
    const std::vector<rest::PeNote> n = shown();
    const Geo g = geo(n);
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(bounds(), cardCorner(8), cardCorner(8)), true);
    auto black = [](int m) { const int q = ((m % 12) + 12) % 12; return q == 1 || q == 3 || q == 6 || q == 8 || q == 10; };
    for (int m = (int)std::floor(g.lo); m <= (int)std::ceil(g.lo + D.pitchView.span); ++m) {
      const float t = y(g, m + .5);
      c->drawRect(SkRect::MakeXYWH(0, t, bounds().width(), (float)g.rh - .5f), fillP(flatLook() ? (black(m) ? ctx.th.well : ctx.th.bg) : black(m) ? 0xff0b0c12 : 0xff14161e));
      if (m % 12 == 0 || g.rh >= 11) textAt(c, ctx, pr::noteName(m), 4, t + (float)g.rh / 2 + 3.5f, 9, 0x80ffffff);
    }
    const double clip0 = D.pitchView.of0, clipSec = D.pitchView.ofSec;
    if (D.sound()) drawWave(c, D.sound()->cols, (g.t0 - clip0) / clipSec, (g.t0 + g.sec - clip0) / clipSec, g.r, withAlpha(D.color(), .10f), [](double) { return .9; });
    for (int i = 0; i < (int)n.size(); ++i) {
      const auto& q = n[(size_t)i];
      const SkRect r = box(g, q);
      if (r.right() < kKeys || r.left() > bounds().width()) continue;
      const bool on = D.notes.count(i) > 0;
      const bool ed = rest::peEdited(q);
      if (ed) c->drawRoundRect(box(g, q, true), markCorner(4), markCorner(4), dashed(0x80ffffff, 1, 2, 3));
      // as thick as it is loud, once the clip's pitch is read
      const al::aj::CpeCurve* A = D.curve();
      const SkColor col = on ? 0xfffff3cf : withAlpha(D.color(), ed ? .85f : .6f);
      const float mid = r.centerY(), half = (float)g.rh * .9f;
      const long fa = A ? std::max(0L, (long)std::ceil((q.s * A->sr - A->o0) / A->hop)) : 0, fb = A ? std::min((long)A->F - 1, (long)std::floor((q.e * A->sr - A->o0) / A->hop)) : -1;
      if (fb - fa < 2) {
        c->drawRoundRect(r, markCorner(4), markCorner(4), fillP(col));
        if (on) c->drawRoundRect(r, markCorner(4), markCorner(4), stroke(0xffffffff, 1.6f));
      } else {
        auto X = [&](long f) { return x(g, q.at(al::aj::cpeT(*A, (double)f))); };
        SkPath b;
        std::vector<SkPoint> low;
        b.moveTo(r.left(), mid);
        for (long f = fa, st = std::max(1L, (fb - fa) / std::max(60L, (long)(r.width() / 4))); f <= fb; f += st) {
          const float h = std::max(2.f, (float)std::clamp((A->rms[(size_t)f] - (A->rmax - 40)) / 40, 0.0, 1.0) * half);
          b.lineTo(X(f), mid - h);
          low.push_back({X(f), mid + h});
        }
        b.lineTo(r.right(), mid);
        for (size_t k = low.size(); k-- > 0;) b.lineTo(low[k]);
        b.close();
        SkPaint fp = fillP(col);
        fp.setAntiAlias(true);
        c->drawPath(b, fp);
        if (on) c->drawPath(b, stroke(0xffffffff, 1.5f));
        // the pitch as it was sung, and over it as it will sound
        std::vector<float> off((size_t)(fb - fa + 1));
        al::aj::CpeNote en{q.s, q.e, q.p, q.d, q.dr, q.vb, q.fm, q.g};
        en.hasPl = !q.pl.empty();
        en.pl = q.pl;
        if (ed) al::aj::cpeOff(A->cv, fa, fb, (double)std::max(1L, std::lround(.075 * A->sr / A->hop)), en, off);
        auto curve = [&](bool now) {
          SkPath l;
          bool pen = false;
          for (long f = fa; f <= fb; ++f) {
            const double v = A->cv[(size_t)f] + (now ? off[(size_t)(f - fa)] : q.d) + g.sh;
            if (std::isnan(v)) { pen = false; continue; }
            const SkPoint at{X(f), y(g, v)};
            pen ? l.lineTo(at) : l.moveTo(at);
            pen = true;
          }
          return l;
        };
        const SkColor ink = on ? 0xff0a0c13 : 0xffffffff;
        c->drawPath(curve(false), stroke(withAlpha(ink, .4f), 1));
        if (ed) c->drawPath(curve(true), stroke(ink, 1.4f));
      }
      if (r.width() > 26 && g.rh > 6) {
        const double m = q.p + q.d + g.sh, cents = std::round((m - std::round(m)) * 100);
        const float left = std::max(r.left(), kKeys);
        textAt(c, ctx, pr::noteName((int)std::lround(m)) + (cents != 0 ? (cents > 0 ? " +" : " ") + fmt("%.0f", cents) : ""), left + 3, std::max(12.f, mid - (fb - fa < 2 ? r.height() / 2 : half) - 3), 10, 0xe6ffffff, false, true);
      }
    }
    if (fBox) {
      const SkRect q = SkRect::MakeLTRB(std::min(fAt.x(), fNow.x()), std::min(fAt.y(), fNow.y()), std::max(fAt.x(), fNow.x()), std::max(fAt.y(), fNow.y()));
      c->drawRect(q, fillP(0x14ffffff));
      c->drawRect(q, dashed(0xbfffffff, 1, 4, 3));
    }
    c->restore();
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0) return false;
      const auto n = rest::peNotes(D.val());
      const Geo g = geo(n);
      int hit = -1;
      for (int i = 0; i < (int)n.size(); ++i) if (box(g, n[(size_t)i]).makeOutset(2, 3).contains(p.x(), p.y())) hit = i;
      fAt = fNow = p;
      fHit = hit;
      fMoved = false;
      if (hit < 0) { if (!(e.mods & kShift)) D.notes.clear(); fBox = true; D.changed(); return true; }
      if (e.clicks >= 2) { split(n, hit, g.t0 + (p.x() - g.r.left()) / g.r.width() * g.sec); fHit = -1; return true; }
      if (e.mods & kShift) { if (!D.notes.erase(hit)) D.notes.insert(hit); }
      else if (!D.notes.count(hit)) D.notes = {hit};
      fFrom = n;
      D.changed();
      return true;
    }
    if (e.kind == PointerEvent::Move) {
      fNow = p;
      if (fBox) { invalidate(); return true; }
      if (fHit < 0 || (!fMoved && std::fabs(p.y() - fAt.y()) < 3)) return fHit >= 0;
      fMoved = true;
      fDrag = fFrom;
      const Geo g = geo(fFrom);
      const double by = (fAt.y() - p.y()) / g.rh;
      for (int i : D.notes) {
        if (i >= (int)fDrag.size()) continue;
        auto& q = fDrag[(size_t)i];
        double d = q.d + by;
        if (!(e.mods & kAlt)) d = std::round(q.p + d) - q.p;
        q.d = std::fabs(d) < .005 ? 0 : std::round(d * 1000) / 1000;
      }
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      const bool moved = fMoved && !fDrag.empty(), marq = fBox;
      fBox = fMoved = false;
      const int hit = fHit;
      fHit = -1;
      if (!moved && !marq && hit >= 0) play(hit);
      if (moved) { const auto n = std::move(fDrag); fDrag.clear(); D.set({{"cd", rest::peWithNotes(D.val(), n).get("cd")}}, "Retune notes"); }
      else if (marq) {
        const auto n = rest::peNotes(D.val());
        const Geo g = geo(n);
        const SkRect q = SkRect::MakeLTRB(std::min(fAt.x(), fNow.x()), std::min(fAt.y(), fNow.y()), std::max(fAt.x(), fNow.x()), std::max(fAt.y(), fNow.y()));
        if (q.width() > 3 || q.height() > 3) for (int i = 0; i < (int)n.size(); ++i) if (SkRect::Intersects(q, box(g, n[(size_t)i]))) D.notes.insert(i);
        D.changed();
      }
      return true;
    }
    return false;
  }
  // the wheel: up and down in pitch; Shift or sideways in time; Ctrl / Cmd zooms the time at the pointer. A dock picture that
  // shows the whole clip leaves a sideways swipe to the row
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override {
    ClipDock::PitchView& V = D.pitchView;
    const Geo g = geo(rest::peNotes(D.val()));
    const bool side = std::fabs(e.dx) > std::fabs(e.dy);
    const double by = side ? e.dx : e.dy;
    if (e.mods & (kPrimary | kCtrl)) {
      const double at = g.t0 + (p.x() - g.r.left()) / g.r.width() * g.sec;
      V.sec = std::clamp(g.sec * std::exp(-by * .01), std::min(.05, V.ofSec), V.ofSec);
      V.t0 = at - (p.x() - g.r.left()) / g.r.width() * V.sec;
    } else if (side || (e.mods & kShift)) {
      if (!fBig && V.sec >= V.ofSec - 1e-9) return !side;
      V.t0 -= by / g.r.width() * V.sec;
    } else V.lo = std::clamp(V.lo + by * V.span / std::max(1.f, bounds().height()), 0.0, 127 - V.span);
    V.t0 = std::clamp(V.t0, V.of0, V.of0 + V.ofSec - V.sec);
    D.pictures();
    return true;
  }

 private:
  // a click on a note plays that part of the recording
  void play(int i) {
    const auto n = rest::peNotes(D.val());
    if (i >= (int)n.size() || !D.hooks().hear || !D.sound() || !D.sound()->used) return;
    const auto& q = n[(size_t)i];
    const double sr = D.sound()->used->sr;
    D.hooks().hear(D.sound()->used->slice((size_t)std::max(0.0, (q.s - D.pitchView.of0) * sr), (size_t)(std::min(4.0, q.e - q.s + .04) * sr)));
  }
  std::vector<rest::PeNote> shown() const { return fMoved && !fDrag.empty() ? fDrag : rest::peNotes(D.val()); }
  // both halves keep their place in time, their edits and their share of a drawn line
  void split(std::vector<rest::PeNote> n, int i, double at) {
    auto& a = n[(size_t)i];
    const double t = a.from(at);
    if (t - a.s < .03 || a.e - t < .03) { D.M().notify("That note is too short to split there.", 1); return; }
    rest::PeNote b = a;
    b.s = std::round(t * 1e4) / 1e4;
    b.t = a.t + (t - a.s) * (a.k - 1);
    if (std::fabs(b.t) < 1e-5) b.t = 0;
    if (a.pl.size() > 1) {
      const double m = (double)(a.pl.size() - 1) * (t - a.s) / (a.e - a.s);
      b.pl.assign(a.pl.begin() + (long)std::floor(m), a.pl.end());
      a.pl.resize(std::min(a.pl.size(), (size_t)std::ceil(m) + 1));
      if (a.pl.size() < 2) a.pl.clear();
      if (b.pl.size() < 2) b.pl.clear();
    }
    a.e = b.s;
    n.insert(n.begin() + i + 1, b);
    D.notes = {i + 1};
    D.set({{"cd", rest::peWithNotes(D.val(), n).get("cd")}}, "Split a note");
  }
  const bool fBig;
  std::vector<rest::PeNote> fFrom, fDrag;
  SkPoint fAt{0, 0}, fNow{0, 0};
  int fHit = -1;
  bool fBox = false, fMoved = false;
};

// ================================================================================================= Repair
class RepairPic : public Pic {
 public:
  RepairPic(ClipDock& d, std::string k) : Pic(d, "repair picture " + k), fK(std::move(k)) {
    if (fK == "spec") tip = "Double-click to open the spectral editor";
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    if (fK == "spec" && e.clicks >= 2 && D.hooks().spectral) D.hooks().spectral(D.clipId());
    return true;
  }
  double par(const char* k, double def) const {
    const Value v = D.val().get("cd").get("sp").get("rp").get(fK).get("p").get(k);
    return v.isNum() ? v.num() : def;
  }
  using Pts = std::vector<SkPoint>;
  static void curve(SkCanvas* c, const Pts& p, const SkPaint& k) {
    SkPath s;
    for (size_t i = 0; i < p.size(); ++i) i ? s.lineTo(p[i]) : s.moveTo(p[i]);
    c->drawPath(s, k);
  }
  static void area(SkCanvas* c, const Pts& p, SkColor k, float y0) {
    if (p.empty()) return;
    SkPath s;
    s.moveTo(p[0].x(), y0);
    for (auto& q : p) s.lineTo(q);
    s.lineTo(p.back().x(), y0);
    s.close();
    c->drawPath(s, fillP(k));
  }
  // a bell filter's gain in dB
  static double bell(double f, double fc, double db, double Q, double sr) {
    const double A = std::pow(10, db / 40), w0 = 2 * kPi * fc / sr, al = std::sin(w0) / (2 * Q), cs = std::cos(w0), w = 2 * kPi * f / sr;
    auto H = [&](double a, double b, double d) {
      const double re = a + b * std::cos(w) + d * std::cos(2 * w), im = -b * std::sin(w) - d * std::sin(2 * w);
      return re * re + im * im;
    };
    return 10 * std::log10(H(1 + al * A, -2 * cs, 1 - al * A) / H(1 + al / A, -2 * cs, 1 - al / A));
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    back(c);
    const float W = bounds().width(), H = bounds().height(), T = 20, Z = H - 6;
    const SkColor col = D.color();
    const char* what = fK == "click" ? "Clicks found" : fK == "hum" ? "Mains hum and its harmonics" : fK == "noise" ? "Noise print and signal" : fK == "verb" ? "Room tail" : fK == "ess" ? "Sibilance over time" : "";
    textAt(c, x, what, 8, 14, 10.5f, 0x99ffffff);
    if (fK == "click") {
      if (!D.sound() || !D.clicks()) { wait(c, x); return; }
      const SkRect r = SkRect::MakeLTRB(0, T, W, H - 4);
      drawWave(c, D.sound()->cols, 0, 1, r, 0x47ffffff, [](double) { return 1.0; });
      if (D.wave()) drawWave(c, *D.wave(), 0, 1, r, col, [](double) { return .92; });
      const double n = (double)std::max<size_t>(1, D.sound()->used ? D.sound()->used->frames() : 1);
      float last = -99;
      int k = 0;
      for (auto& [a, b] : *D.clicks()) {
        const float q = (float)((double)(a + b) / 2 / n) * W;
        if (q - last < 8) continue;
        last = q;
        if (++k > 40) break;
        c->drawCircle(q, r.centerY(), 11, stroke(kWarm, 1.4f));
      }
      return;
    }
    const ClipMeasure* M = D.measure();
    if (!M) { wait(c, x); return; }
    constexpr int kT = ClipMeasure::kT, kB = ClipMeasure::kB;
    auto Y = [&](double db, double top, double range) { return T + (float)std::clamp((top - db) / range, 0.0, 1.0) * (Z - T); };
    if (fK == "noise") {
      const Value np = D.val().get("cd").get("sp").get("rp").get("noise").get("p").get("np");
      const double fl = std::pow(10, -par("r", 12) / 10), fac = .5 * std::pow(16, par("s", 60) / 100), span = std::log(M->freq.back() / 30);
      const bool only = par("dl", 0) != 0;
      double top = -1e9;
      for (float v : M->mean) top = std::max(top, (double)v);
      top += 6;
      Pts in, no, out;
      for (int i = 0; i < kB; ++i) {
        if (M->freq[(size_t)i] < 30) continue;
        const float px = (float)(std::log(M->freq[(size_t)i] / 30) / span) * W;
        const double m = M->mean[(size_t)i], q = np.size() == 64 ? np.at((size_t)i).num() : M->floor[(size_t)i];
        double g = std::max(fl, 1 - fac * std::pow(10, (q - m) / 10));
        if (only) g = std::pow(1 - std::sqrt(g), 2);
        in.push_back({px, Y(m, top, 84)});
        no.push_back({px, Y(q, top, 84)});
        out.push_back({px, Y(m + 10 * std::log10(std::max(1e-9, g)), top, 84)});
      }
      area(c, no, 0x29ff8f6b, Z);
      curve(c, no, dashed(kWarm, 1.2f, 4, 3));
      curve(c, in, stroke(0x45ffffff, 1.2f));
      curve(c, out, stroke(col, 1.8f));
    } else if (fK == "hum") {
      const double f0 = par("f", 0) != 0 ? par("f", 0) : M->hum, h = par("h", 4), fm = std::min(1000.0, f0 * (h + 1.4)), Q = 100 / std::max(2.0, par("w", 12));
      const int n = std::min((int)M->low.size(), (int)std::ceil(fm / M->lowHz));
      double top = -200;
      for (int i = 1; i < n; ++i) top = std::max(top, (double)M->low[(size_t)i]);
      top += 6;
      Pts in, out;
      for (int i = 1; i < n; ++i) {
        const double f = i * M->lowHz;
        double g = 0;
        for (int k = 1; k <= (int)h; ++k) if (f0 * k < M->sr * .45) g += 2 * bell(f, f0 * k, -std::fabs(par("d", 30)) / 2, Q, M->sr);
        in.push_back({(float)(f / fm) * W, Y(M->low[(size_t)i], top, 80)});
        out.push_back({(float)(f / fm) * W, Y(M->low[(size_t)i] + g, top, 80)});
      }
      curve(c, in, stroke(0x45ffffff, 1.1f));
      curve(c, out, stroke(col, 1.8f));
      for (int k = 1; k <= (int)h; ++k) {
        const float px = (float)(f0 * k / fm) * W;
        if (px > W - 4) break;
        c->drawLine(px, T + 4, px, Z - 12, stroke(0x8cff8f6b, 1));
        if (k <= 4 || f0 / fm * W > 26) textAt(c, x, std::to_string((int)std::lround(f0 * k)), px - 8, Z, 9.5f, kWarm, false, true);
      }
    } else if (fK == "verb" || fK == "ess") {
      const bool ess = fK == "ess";
      const double f = par("f", 6000);
      std::vector<double> lv;
      double top = -1e9;
      for (int i = 0; i < kT; ++i) {
        double s = 0;
        for (int k = 0; k < kB; ++k) if (!ess || M->freq[(size_t)k] >= f) s += std::pow(10, M->level[(size_t)(i * kB + k)] / 10);
        lv.push_back(10 * std::log10(std::max(1e-12, s)));
        top = std::max(top, lv.back());
      }
      top += 6;
      auto X = [&](int i) { return (float)i / (kT - 1) * W; };
      Pts in, out, tail;
      double rv = 0;
      const double dec = std::exp(-13.8 * M->seconds / kT / std::max(.1, par("t", 1.2))), amt = par("a", 50) / 100 * 1.5, fl = std::pow(10, -par("r", ess ? 8 : 12) / 10), th = par("th", -30);
      for (int i = 0; i < kT; ++i) {
        in.push_back({X(i), Y(lv[(size_t)i], top, 72)});
        if (ess) {
          const double r = lv[(size_t)i] > th ? std::min(par("r", 8), (lv[(size_t)i] - th) * .6) : 0;
          out.push_back({X(i), Y(lv[(size_t)i] - r, top, 72)});
          if (r > 0) c->drawRect(SkRect::MakeLTRB(X(i) - W / kT / 2, in.back().y(), X(i) + W / kT / 2 + .5f, out.back().y()), fillP(0x47ff8f6b));
        } else {
          const double P = std::pow(10, lv[(size_t)i] / 10);
          if (i) rv = dec * std::max(rv, std::pow(10, lv[(size_t)i - 1] / 10));
          tail.push_back({X(i), Y(10 * std::log10(std::max(1e-12, rv)), top, 72)});
          out.push_back({X(i), Y(10 * std::log10(std::max({fl * P, P - amt * rv, 1e-12})), top, 72)});
        }
      }
      area(c, in, 0x12ffffff, Z);
      curve(c, in, stroke(0x4dffffff, 1.1f));
      if (ess) {
        const float t = Y(th, top, 72);
        c->drawLine(0, t, W, t, dashed(kWarm, 1, 4, 3));
        const std::string s = (f >= 1000 ? fmt("%.1f kHz", f / 1000) : fmt("%.0f Hz", f)) + " and up";
        textAt(c, x, s, W - textW(x, s, 9.5f) - 6, Z - 2, 9.5f, kWarm);
      } else curve(c, tail, dashed(kWarm, 1.1f, 4, 3));
      curve(c, out, stroke(col, 1.8f));
    } else {  // the frequencies over time, with the edits' boxes
      if (fImgOf != M || fImgCol != col) picture(*M, col);
      c->save();
      c->clipRRect(SkRRect::MakeRectXY(bounds(), cardCorner(8), cardCorner(8)), true);
      if (fImg) c->drawImageRect(fImg, bounds(), SkSamplingOptions(SkFilterMode::kLinear));
      const ClipJob& j = D.job();
      const double span = std::log(M->freq.back() / 30);
      auto bx = [&](double b) { return (float)((b - j.off) / j.len) * W; };
      auto hy = [&](double f) { return (float)(1 - std::log(std::max(30.0, f) / 30) / span) * H; };
      const Value E = D.val().get("cd").get("sp").get("edits");
      for (size_t i = 0; i < E.size(); ++i) {
        const Value e = E.at(i);
        double t0 = 1e18, t1 = -1e18, f0 = 1e18, f1 = 0;
        const std::string k = std::string(e.get("k").str());
        if (k == "lasso" || k == "brush") {
          const double r = k == "brush" ? e.get("rt").num() : 0, q = k == "brush" ? std::pow(2, e.get("rf").num()) : 1;
          for (size_t m = 0; m < e.get("pts").size(); ++m) {
            const double a = e.get("pts").at(m).at(0).num(), b = e.get("pts").at(m).at(1).num();
            t0 = std::min(t0, a - r); t1 = std::max(t1, a + r); f0 = std::min(f0, b / q); f1 = std::max(f1, b * q);
          }
        } else {
          t0 = std::min(e.get("t0").num(), e.get("t1").num());
          t1 = std::max(e.get("t0").num(), e.get("t1").num());
          if (k == "harm") { const double w = std::pow(2, e.get("w").num() / 12); f0 = e.get("f").num() / w; f1 = e.get("f").num() * e.get("n").num() * w; }
          else { f0 = std::min(e.get("f0").num(), e.get("f1").num()); f1 = std::max(e.get("f0").num(), e.get("f1").num()); }
        }
        if (t1 < t0) continue;
        const std::string op = std::string(e.get("op").str());
        const bool off = e.get("on").isBool() && !e.get("on").boolean();
        const SkRect r = SkRect::MakeLTRB(bx(t0), hy(f1), std::max(bx(t0) + 2, bx(t1)), std::max(hy(f1) + 2, hy(f0)));
        c->drawRect(r, stroke(off ? 0x4dffffff : op == "heal" ? 0xff6fe0a0 : op == "erase" ? kWarm : kMark, 1));
      }
      c->restore();
    }
  }

 private:
  void picture(const ClipMeasure& M, SkColor col) {
    constexpr int kT = ClipMeasure::kT, kB = ClipMeasure::kB;
    struct Stop { float u; SkColor c; };
    const Stop S[] = {{0, 0xff06070c}, {.28f, 0xff1e1848}, {.5f, 0xff7a3458}, {.72f, 0xfff09646}, {.88f, col}, {1, 0xfffffbe8}};
    SkBitmap b;
    b.allocN32Pixels(kT, kB);
    for (int i = 0; i < kT; ++i)
      for (int k = 0; k < kB; ++k) {
        const float v = std::clamp((M.level[(size_t)(i * kB + k)] + 90) / 90, 0.f, 1.f);
        int s = 0;
        while (s < 4 && S[s + 1].u < v) ++s;
        const float t = std::clamp((v - S[s].u) / (S[s + 1].u - S[s].u), 0.f, 1.f);
        auto m = [&](int sh) { return (U8CPU)std::lround(((S[s].c >> sh) & 255) * (1 - t) + ((S[s + 1].c >> sh) & 255) * t); };
        *b.getAddr32(i, kB - 1 - k) = SkPreMultiplyColor(SkColorSetRGB(m(16), m(8), m(0)));
      }
    b.setImmutable();
    fImg = b.asImage();
    fImgOf = &M;
    fImgCol = col;
  }
  std::string fK;
  sk_sp<SkImage> fImg;
  const ClipMeasure* fImgOf = nullptr;
  SkColor fImgCol = 0;
};

// ================================================================================================= Gain Line
class GainPic : public Pic {
 public:
  explicit GainPic(ClipDock& d) : Pic(d, "gain line picture") {}
  GainGeo geo() const { return {0, bounds().width() / D.job().len, D.job().off, D.job().off + D.job().len, 6, bounds().height() - 12}; }

  void paint(SkCanvas* c, const Ctx& x) override {
    back(c);
    const float W = bounds().width(), H = bounds().height();
    const GainGeo G = geo();
    if (D.wave()) drawWave(c, *D.wave(), 0, 1, SkRect::MakeLTRB(0, 4, W, H - 4), withAlpha(D.color(), .45f), [](double) { return 1.0; });
    textAt(c, x, "0 dB", 4, G.y(0) - 3, 10, 0x73ffffff);
    textAt(c, x, "+12", 4, 15, 10, 0x73ffffff);
    drawGainLine(c, x, D.job().gl, G, 0, W, true, fEdit.dot());
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    const std::vector<GainPt> g = D.job().gl;
    auto put = [this](const std::vector<GainPt>& q, bool live) { D.cd({{"gl", q.empty() ? Value() : gainLineValue(q)}}, "Gain line", live); };
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0 && (e.button != 1 || GainEdit::dotAt(g, geo(), p) < 0)) return false;
      return fEdit.press(g, geo(), p, e.button == 1 ? (uint32_t)kAlt : e.mods, e.clicks, put);  // a right click on a dot takes it away
    }
    if (!fEdit.held()) return false;
    if (e.kind == PointerEvent::Move) { fEdit.drag(g, geo(), p, e.mods, put); return true; }
    if (e.kind != PointerEvent::Up) return false;
    fEdit.release();
    D.end();
    invalidate();
    return true;
  }

 private:
  GainEdit fEdit;
};

// ================================================================================================= Slice & Rearrange
class SlicePic : public Pic {
 public:
  explicit SlicePic(ClipDock& d) : Pic(d, "slice pads") { tip = "Pads in play order. Click to hear and pick one, drag to move it, Alt-click mutes it."; }
  static constexpr float kPad = 6, kGap = 2, kO = 16, kOh = 22, kP = 68;
  static SkColor shade(int i) {
    const SkScalar hsv[3] = {(SkScalar)std::max(0.f, 42 - 1.2f * i), std::max(.18f, .62f - .012f * i), std::max(.38f, .95f - .02f * i)};
    return SkHSVToColor(hsv);
  }
  struct Span { float x, w; };
  // tile widths follow the slices' lengths
  void rects(const std::vector<size_t>& C, size_t total, const std::vector<SlicePad>& p, std::vector<Span>& play, std::vector<Span>& org) const {
    const float room = bounds().width() - 2 * kPad - kGap * (float)std::max(0, (int)C.size() - 1);
    auto lay = [&](std::vector<Span>& o, auto which) {
      double sum = 0;
      for (size_t i = 0; i < p.size(); ++i) sum += (double)sliceLen(C, total, which(i));
      float x = kPad;
      for (size_t i = 0; i < p.size(); ++i) { const float w = std::max(3.f, (float)(sliceLen(C, total, which(i)) / std::max(1.0, sum)) * room); o.push_back({x, w}); x += w + kGap; }
    };
    lay(play, [&](size_t i) { return p[i].i; });
    lay(org, [](size_t i) { return (int)i; });
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    back(c);
    labelAt(c, x, "Original", 6, kO - 5, 9.5f, 0x66ffffff);
    labelAt(c, x, "Plays as", 6, kP - 12, 9.5f, 0x66ffffff);
    if (!D.sound() || !D.sound()->used || !D.sound()->used->frames()) { wait(c, x); return; }
    const std::vector<size_t> C = D.cuts();
    const std::vector<SlicePad> p = pads(D);
    const size_t N = D.sound()->used->frames();
    std::vector<Span> R, O;
    rects(C, N, p, R, O);
    const WaveCols& w = D.sound()->cols;
    const float mh = std::max(20.f, bounds().height() - kP - 8);
    auto wave = [&](int i, const SkRect& r, bool rev, double g) {
      if (r.width() < 2) return;
      const double a = (double)C[(size_t)i] / (double)N, b = a + (double)sliceLen(C, N, i) / (double)N;
      drawWave(c, w, a, b, r.makeInset(0, 2), 0xb80a0c13, [g](double) { return g; }, rev);
    };
    for (int i = 0; i < (int)O.size(); ++i) {
      const SkRect r = SkRect::MakeXYWH(O[(size_t)i].x, kO, O[(size_t)i].w, kOh);
      c->drawRoundRect(r, markCorner(5), markCorner(5), fillP(withAlpha(shade(i), .85f)));
      wave(i, r, false, 1);
      if (r.width() >= 12) textAt(c, x, std::to_string(i + 1), r.left() + 3, r.bottom() - 4, 9, 0xcc0a0c13, false, true);
    }
    const int sel = D.slot;
    if (sel >= 0 && sel < (int)p.size() && !p[(size_t)sel].m) {
      const Span a = O[(size_t)p[(size_t)sel].i], b = R[(size_t)sel];
      c->drawLine(a.x + a.w / 2, kO + kOh, b.x + b.w / 2, kP - 6, dashed(0x99ffffff, 1, 2, 3));
    }
    for (int k = 0; k < (int)p.size(); ++k) {
      const SlicePad& q = p[(size_t)k];
      const bool on = k == sel, held = fDrag && fFrom == k;
      const SkRect r = SkRect::MakeXYWH(R[(size_t)k].x, on ? kP : kP + 6, R[(size_t)k].w, mh - (on ? 0 : 6));
      if (q.m) {
        c->drawRoundRect(r.makeInset(.5f, .5f), markCorner(5), markCorner(5), dashed(0x8cffffff, 1, 3, 3));
        if (r.width() >= 12) textAt(c, x, "M", r.left() + 4, r.centerY() + 3, 9, 0xb3ffffff, false, true);
      } else {
        c->drawRoundRect(r, markCorner(5), markCorner(5), fillP(withAlpha(shade(q.i), held ? .45f : 1)));
        wave(q.i, r, q.r, dbToGain(q.g));
        std::string b = q.r ? "◀ " : "";
        if (q.st != 0) b += sign(q.st) + " ";
        if (q.g != 0) b += sign(q.g, "%.4g") + "dB";
        if (r.width() >= 14 && !b.empty()) textAt(c, x, b, r.left() + 3, r.bottom() - 4, 9, 0xd90a0c13, false, true);
        if (q.x > 1) {
          SkPath s;
          s.moveTo(r.left(), r.top() - 4); s.lineTo(r.left(), r.top() - 8); s.lineTo(r.right(), r.top() - 8); s.lineTo(r.right(), r.top() - 4);
          c->drawPath(s, stroke(0xffffffff, 1.4f));
          textAt(c, x, "×" + std::to_string(q.x), r.centerX() - 7, r.top() - 11, 9, 0xffffffff, false, true);
        }
      }
      if (on) c->drawRoundRect(r.makeInset(1, 1), markCorner(5), markCorner(5), stroke(0xffffffff, 2));
      else if (fDrag && fTo == k) c->drawRoundRect(r.makeInset(.5f, .5f), markCorner(5), markCorner(5), stroke(0xccffffff, 1.5f));
    }
  }

  int padAt(SkPoint p) const {
    if (p.y() < kP - 12 || !D.sound() || !D.sound()->used) return -1;
    std::vector<Span> R, O;
    const auto P = pads(D);
    rects(D.cuts(), D.sound()->used->frames(), P, R, O);
    for (int i = 0; i < (int)R.size(); ++i) if (p.x() >= R[(size_t)i].x - 1 && p.x() <= R[(size_t)i].x + R[(size_t)i].w + 1) return i;
    return -1;
  }
  void write(std::vector<SlicePad> p, const char* label) {
    SliceSet s = D.job().sl;
    s.p = std::move(p);
    D.cd({{"sl", sliceValue(s)}}, label);
  }
  // one pad as it plays: from the finished render, or the plain slice while that is still being made
  void hear(int k) {
    if (!D.hooks().hear) return;
    const auto p = pads(D);
    const auto C = D.cuts();
    const Buf& u = *D.sound()->used;
    size_t from = 0;
    for (int i = 0; i < k; ++i) from += sliceLen(C, u.frames(), p[(size_t)i].i);
    const size_t len = sliceLen(C, u.frames(), p[(size_t)k].i);
    const Buf* a = D.after();
    Buf b = a ? a->slice((size_t)((double)from / u.sr * a->sr), (size_t)((double)len / u.sr * a->sr)) : u.slice(C[(size_t)p[(size_t)k].i], len);
    const size_t f = std::min<size_t>(b.frames(), (size_t)(b.sr * .006));
    for (auto& c : b.ch) for (size_t i = 0; i < f; ++i) c[c.size() - 1 - i] *= (float)i / (float)f;
    D.hooks().hear(b);
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) {
      fFrom = fTo = e.button == 0 ? padAt(p) : -1;
      fDrag = false;
      if (fFrom < 0) return e.button == 0;
      if (e.mods & kAlt) {
        auto q = pads(D);
        q[(size_t)fFrom].m = !q[(size_t)fFrom].m;
        D.slot = fFrom;
        fFrom = -1;
        write(q, "Mute a slice");
        return true;
      }
      fAt = p;
      return true;
    }
    if (e.kind == PointerEvent::Move && fFrom >= 0) {
      if (!fDrag && std::hypot(p.x() - fAt.x(), p.y() - fAt.y()) > 6) fDrag = true;
      if (const int k = fDrag ? padAt(p) : -1; k >= 0 && k != fTo) fTo = k;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up && fFrom >= 0) {
      const int a = fFrom, b = fTo;
      const bool moved = fDrag && a != b;
      fFrom = -1;
      fDrag = false;
      auto q = pads(D);
      if (moved && a < (int)q.size() && b < (int)q.size()) {
        const SlicePad s = q[(size_t)a];
        q.erase(q.begin() + a);
        q.insert(q.begin() + b, s);
        D.slot = b;
        write(q, "Move a slice");
      } else {
        D.slot = a;
        D.changed();
        if (a < (int)q.size()) hear(a);
      }
      return true;
    }
    return false;
  }

 private:
  int fFrom = -1, fTo = -1;
  bool fDrag = false;
  SkPoint fAt{0, 0};
};
}  // namespace

void WaveCols::range(double a, double b, float& l, float& h) const {
  l = h = 0;
  const int n = (int)lo.size(), i = std::clamp((int)(a * n), 0, std::max(0, n - 1)), z = std::clamp((int)std::ceil(b * n), i + 1, std::max(i + 1, n));
  for (int k = i; k < z && k < n; ++k) { l = std::min(l, lo[(size_t)k]); h = std::max(h, hi[(size_t)k]); }
}
WaveCols waveCols(const Buf& b, size_t frames) {
  WaveCols w;
  w.lo.assign(WaveCols::kCols, 0.f);
  w.hi.assign(WaveCols::kCols, 0.f);
  for (int k = 0; k < WaveCols::kCols; ++k) {
    const size_t a = frames * (size_t)k / WaveCols::kCols, z = std::min(b.frames(), std::max(a + 1, frames * (size_t)(k + 1) / WaveCols::kCols));
    for (auto& c : b.ch) for (size_t i = a; i < z; ++i) { w.lo[(size_t)k] = std::min(w.lo[(size_t)k], c[i]); w.hi[(size_t)k] = std::max(w.hi[(size_t)k], c[i]); }
  }
  return w;
}

std::shared_ptr<ClipMeasure> measureClip(const Buf& b) {
  constexpr int kT = ClipMeasure::kT, kB = ClipMeasure::kB, n = 2048;
  auto M = std::make_shared<ClipMeasure>();
  M->sr = b.sr;
  M->seconds = b.seconds();
  M->level.assign((size_t)kT * kB, -120.f);
  const double l0 = std::log(20), l1 = std::log(b.sr / 2);
  for (int i = 0; i < kB; ++i) M->freq.push_back((float)std::exp(l0 + (l1 - l0) * i / (kB - 1)));
  M->mean = spectral::learnNoise(b.ch, b.sr);
  M->floor = spectral::autoNoise(b.ch, b.sr);
  M->hum = spectral::detectHum(b.ch, b.sr);
  if (M->mean.size() != kB) M->mean.assign(kB, -120.f);
  if (M->floor.size() != kB) M->floor.assign(kB, -120.f);
  const int hop = std::max(n / 2, (int)(b.frames() / 2400));
  const spectral::Spectrogram S = spectral::spectrogram(b.ch, b.sr, n, hop);
  std::vector<double> sum((size_t)kT * kB, 0);
  std::vector<int> cnt(kT, 0);
  for (int f = 0; f < S.frames; ++f) {
    const int t = std::min(kT - 1, (int)((double)f / S.frames * kT));
    ++cnt[(size_t)t];
    int k = 0;
    for (int q = 1; q < S.bins; ++q) {
      const double hz = q * b.sr / n;
      while (k + 1 < kB && M->freq[(size_t)k + 1] <= hz) ++k;
      if (hz >= 20) sum[(size_t)(t * kB + k)] += S.at(f, q) * 2 / ((double)n * n * .375 * .5);
    }
  }
  int last = 0;
  for (int t = 0; t < kT; ++t) {  // a short clip has fewer frames than columns: the last one goes on
    if (cnt[(size_t)t]) last = t;
    for (int k = 0; k < kB; ++k) M->level[(size_t)(t * kB + k)] = (float)(10 * std::log10(std::max(1e-12, sum[(size_t)(last * kB + k)] / std::max(1, cnt[(size_t)last]))));
  }
  // 0..1000 Hz finely, for the hum
  const int big = 16384;
  M->lowHz = b.sr / big;
  const spectral::Spectrogram Q = spectral::spectrogram(b.ch, b.sr, big, std::max(big, (int)(b.frames() / 24)));
  for (int k = 0; k < std::min(Q.bins, (int)std::ceil(1000 / M->lowHz) + 1); ++k) {
    double s = 0;
    for (int f = 0; f < Q.frames; ++f) s += Q.at(f, k);
    M->low.push_back((float)(10 * std::log10(std::max(1e-20, s / std::max(1, Q.frames) * 4 / ((double)big * big * .375 * .5)))));
  }
  return M;
}

std::unique_ptr<View> clipPicture(ClipDock& d) { return std::make_unique<ClipPic>(d); }
std::unique_ptr<View> pitchPicture(ClipDock& d, bool big) { return std::make_unique<PitchPic>(d, big); }
std::unique_ptr<View> repairPicture(ClipDock& d, const std::string& k) { return std::make_unique<RepairPic>(d, k); }
std::unique_ptr<View> gainPicture(ClipDock& d) { return std::make_unique<GainPic>(d); }
std::unique_ptr<View> slicePicture(ClipDock& d) { return std::make_unique<SlicePic>(d); }

}  // namespace fn::clipfx
