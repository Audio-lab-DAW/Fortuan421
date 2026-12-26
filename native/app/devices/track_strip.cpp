// Fortuan Native: the channel panel of the shown track, beside its devices (track_strip.h).
#include "devices/track_strip.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <tuple>

#include "arrange/arrange.h"
#include "core/safe_text.h"
#include "core/text.h"
#include "core/ui/flat.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "mixer/blind.h"
#include "platform/platform.h"
#include "scene.h"
#include "song/song.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

float stripFaderPos(double g) { return (float)std::clamp(std::sqrt(std::max(0.0, g) / 2), 0.0, 1.0); }
double stripFaderGain(float p) { p = std::clamp(p, 0.f, 1.f); return 2.0 * p * p; }

namespace {
constexpr float kPad = 8, kGap = 5, kLampStep = 6;
constexpr float kFanLine = 14;                      // the row of Bass mono under the Fan
constexpr double kBassLo = 40, kBassHi = 600;       // the ends of its line
constexpr double kListen = 3;                       // Auto gain listens for so many seconds of sound
constexpr double kAimAverage = -18, kAimPeak = -6;  // and aims at this average, with no peak over that
constexpr SkColor kMute = 0xffd9a52b, kSolo = 0xff3b9be0, kRecord = 0xffd8404a, kMonitor = 0xfff0962f;  // colour: the states' own, as in the track headers
constexpr SkColor kAutomation = 0xffff6b5e;         // colour: the red dot of every automated dial

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint stroke(SkColor c, float w) { SkPaint p = fill(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }
void bar(SkCanvas* c, float x, float y, float w, float h, SkColor k) { c->drawRect(SkRect::MakeXYWH(x, y, w, h), fill(k)); }

// one line of text whose middle is at cy. align 0 = from px, 1 = around it, 2 = up to it; longer than w: smaller, then cut
enum { kLeft = 0, kMiddle = 1, kRight = 2 };
float txt(SkCanvas* c, const Ctx& x, std::string s, float px, float cy, float size, SkColor col, int align = kLeft, float w = 1e6f, bool bold = false,
          bool number = false) {
  SkFont f = number ? x.text.mono() : x.text.inter(bold ? 600 : 400, size);
  f.setSize(size);
  if (number && bold) f.setEmbolden(true);
  float tw = utf8::width(f, s);
  if (tw > w) {
    size = std::max(size * 0.88f, size * w / tw);
    f.setSize(size);
    for (tw = utf8::width(f, s); tw > w && s.size() > 1; tw = utf8::width(f, s + "…")) utf8::pop(s), utf8::pop(s), s += "…";
  }
  const float at = align == kLeft ? px : align == kMiddle ? px - tw / 2 : px - tw;
  utf8::draw(c, s, at, cy + size * 0.36f, f, fill(col));
  return tw;
}
float wide(const Ctx& x, const std::string& s, float size, bool bold = false, bool number = false) {
  SkFont f = number ? x.text.mono() : x.text.inter(bold ? 600 : 400, size);
  f.setSize(size);
  if (number && bold) f.setEmbolden(true);
  return utf8::width(f, s);
}
// a value: the number in full ink, its unit quiet behind it
float value(SkCanvas* c, const Ctx& x, const std::string& n, const std::string& u, float px, float cy, float size, int align, SkColor ink) {
  const float wn = wide(x, n, size, true, true), wu = u.empty() ? 0 : wide(x, u, size * 0.86f) + 2.5f;
  const float at = align == kLeft ? px : align == kMiddle ? px - (wn + wu) / 2 : px - wn - wu;
  txt(c, x, n, at, cy, size, ink, kLeft, 1e6f, true, true);
  if (!u.empty()) txt(c, x, u, at + wn + 2.5f, cy, size * 0.86f, x.th.lab);
  return wn + wu;
}
void drop(SkCanvas* c, float cx, float cy, SkColor k) {  // the mark of a list that opens
  SkPath p;
  p.moveTo(cx - 2.5f, cy - 1.3f);
  p.lineTo(cx, cy + 1.3f);
  p.lineTo(cx + 2.5f, cy - 1.3f);
  c->drawPath(p, stroke(k, 1.1f));
}
void cap(Lit& lit, SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& label, bool on, bool hot, bool dim, SkColor onCol = 0, float size = 11.5f) {
  lit.button(r, {.on = on, .hot = hot, .onColor = onCol, .radius = 2});
  if (label.empty()) return;
  const SkColor ink = dim ? withAlpha(x.th.ink, 0.35f) : on ? inkOn(litColor(x.th, onCol)) : x.th.ink;
  txt(c, x, label, r.centerX(), r.centerY(), size, ink, kMiddle, r.width() - 2, true);
}
// a sunk box with a value in it, filled from `from` to `to` (shares of its width)
void slider(Lit& lit, SkCanvas* c, const Ctx& x, const SkRect& r, float from, float to, SkColor col) {
  const SkRRect rr = cornered(r, 3);
  c->drawRRect(rr, fill(x.th.well));
  if (from > to) std::swap(from, to);
  if (to - from > 0.004f) {
    c->save();
    c->clipRRect(rr, true);
    c->drawRect(SkRect::MakeLTRB(r.left() + r.width() * from, r.top(), r.left() + r.width() * to, r.bottom()), fill(col));
    c->restore();
  }
  lit.screen(r, 2);
}
bool tru(const fm::Value& v) {
  if (v.isBool()) return v.boolean();
  if (v.isNum()) return v.num() != 0;
  return v.isStr() ? !v.str().empty() : (v.isArr() || v.isObj());
}
std::string str(const fm::Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
std::string decimals(double v, int n) {
  char b[32];
  std::snprintf(b, sizeof b, "%.*f", n, std::fabs(v) < 0.5 * std::pow(10, -n) ? 0.0 : v);
  return b;
}
float bassPos(double hz) { return (float)std::clamp(std::log(hz / kBassLo) / std::log(kBassHi / kBassLo), 0.0, 1.0); }
double bassAt(double pos) { return std::clamp(std::round(kBassLo * std::pow(kBassHi / kBassLo, pos) / 5) * 5, 50.0, 500.0); }

// one line that is typed over a number or the name: Enter or a click elsewhere takes it, Escape leaves the old one
class LineField : public TextField {
 public:
  using TextField::TextField;
  std::function<void(const std::string&)> done;
  void open(const std::string& t, std::function<void(const std::string&)> d) {
    done = std::move(d);
    setValue(t);
    setHidden(false);
    fHad = fEnd = false;
    focus();
    selectAll();
  }
  void end(bool keep) {
    if (hidden()) return;
    auto d = std::move(done);
    done = nullptr;
    const std::string v = value();
    setHidden(true);
    if (keep && d) d(v);
  }
  bool key(const KeyEvent& e) override {
    if (e.down && (e.key == Key::Escape || e.key == Key::Enter)) { end(e.key == Key::Enter); return true; }
    return TextField::key(e);
  }
  void focusChanged() override {
    TextField::focusChanged();
    if (focused()) fHad = true;
    else if (fHad) { fEnd = true; wakeAt(now()); }  // (not in the middle of a change of focus)
  }
  void wake(double t) override {
    TextField::wake(t);
    if (std::exchange(fEnd, false)) end(true);
  }

 private:
  bool fHad = false, fEnd = false;
};
}  // namespace

// ------------------------------------------------------------------------------------------------ the Fan

StereoFan::Place StereoFan::place(double pan, double width) {
  const float half = (float)std::clamp(width / 200, 0.0, 1.0), in = std::min(half, 0.5f), at = (float)std::clamp(pan, -1.0, 1.0) * (1 - in);
  return {at, half, in, std::clamp(at - half, -1.f, 1.f), std::clamp(at + half, -1.f, 1.f)};
}
float StereoFan::radius() const { return std::max(8.f, std::min(bounds().height() - 6, bounds().width() / 2 - 4)); }
SkPoint StereoFan::foot() const {
  const SkRect b = bounds();
  return {b.centerX(), b.bottom() - 1.5f - std::max(0.f, (b.height() - 6 - radius()) / 2)};
}
SkPoint StereoFan::spot(float u, float share) const {
  const float a = (u - 1) * 1.5707963f, r = radius() * share;
  return {foot().x() + std::cos(a) * r, foot().y() + std::sin(a) * r};
}

// Left and right as two sounds of these levels, this much alike: how loud the two together are towards u. A place u lies
// between the speakers (-1 only left, 0 the middle, 1 only right), so a mono sound is one line and an unlike pair is round.
float StereoFan::reach(float u) const {
  const float top = std::max(fSeen[0], fSeen[1]);
  if (top <= 0) return 0;
  const float a = std::max(0.02f, fSeen[0] / top), b = std::max(0.02f, fSeen[1] / top), k = std::clamp(fSeen[2], -0.98f, 0.985f);
  const float t = (u + 1) * 0.78539816f, l = std::cos(t) / a, r = std::sin(t) / b;
  return std::sqrt((1 - k * k) / std::max(1e-6f, l * l - 2 * k * l * r + r * r));
}
float StereoFan::spread() const {
  float top = 0;
  int n = 0;
  for (int i = 0; i <= 40; ++i) top = std::max(top, reach(i / 20.f - 1));
  for (int i = 0; i <= 40; ++i) n += reach(i / 20.f - 1) > top * 0.5f;
  return n / 41.f;
}

void StereoFan::heard(float l, float r, float alike) {
  // nothing new: no frame is asked for (the dock tells it with every frame, so asking again would never end)
  if (!fNew && (std::max(l, r) <= 0.001f ? fLoud <= 0 : l == fPend[0] && r == fPend[1] && std::fabs(alike - fSeen[2]) < 0.005f)) return;
  fPend[0] = l; fPend[1] = r; fPend[2] = alike;
  fNew = true;
  step(now());
}
void StereoFan::wake(double t) { step(t); }
void StereoFan::step(double t) {
  Window* w = window();
  if (!fNew || hidden() || !w) return;
  if (!w->beat(t) || (t - fLast < 1 / 31.0 && t >= fLast)) { wakeAt(w->nextBeat()); return; }
  fLast = t;
  fNew = false;
  const float top = std::max(fPend[0], fPend[1]);
  const float loud = top <= 0.001f ? 0 : std::min(1.f, 1.25f * std::pow(stripFaderPos(top), 0.7f));
  const float was[4] = {fSeen[0], fSeen[1], fSeen[2], fLoud};
  if (loud > 0) {  // how alike the two are moves calmly, or the shape would flicker
    fSeen[0] = fPend[0] / top;
    fSeen[1] = fPend[1] / top;
    fSeen[2] = fLoud <= 0 ? fPend[2] : fSeen[2] + (fPend[2] - fSeen[2]) * 0.35f;
  }
  fLoud = loud;
  if (std::fabs(was[3] - fLoud) > 0.004f || (loud > 0 && (std::fabs(was[0] - fSeen[0]) > 0.01f || std::fabs(was[1] - fSeen[1]) > 0.01f || std::fabs(was[2] - fSeen[2]) > 0.005f)))
    invalidate();
}

void StereoFan::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  Lit lit(this, c, x);
  lit.ready();
  c->drawRRect(cornered(b, 3), fill(th.well));
  lit.screen(b, 2);
  const bool split = fS->fSplit;
  if (!split) {
    const SkPoint f = foot();
    const float R = radius();
    const Place g = place(fS->pan(), fS->widthPct());
    const SkRect arc = SkRect::MakeLTRB(f.x() - R, f.y() - R, f.x() + R, f.y() + R);
    const SkColor col = fS->fIndex >= 0 ? th.trackCol(fS->fColor) : th.dis, line = mix(th.ink, th.well, 0.2f);
    auto wedge = [&](float l, float r, SkColor k) {
      SkPath p;
      p.moveTo(f);
      p.arcTo(arc, (l + 1) * 90 - 180, (r - l) * 90, false);
      p.close();
      c->drawPath(p, fill(k));
    };
    for (float s : {1.f, 0.62f}) {
      SkPath p;
      p.addArc(SkRect::MakeLTRB(f.x() - R * s, f.y() - R * s, f.x() + R * s, f.y() + R * s), 180, 180);
      c->drawPath(p, stroke(line, 1));
    }
    bar(c, f.x() - R, f.y(), 2 * R, 1, line);
    for (float u : {-0.5f, 0.f, 0.5f}) c->drawLine(spot(u, 1 - 3 / R), spot(u), stroke(th.lab, 1));
    if (g.half > 0.012f) {
      if (g.half > 0.5f) wedge(g.l, g.r, mix(th.warn, th.well, 0.34f));
      wedge(std::clamp(g.at - g.in, -1.f, 1.f), std::clamp(g.at + g.in, -1.f, 1.f), mix(col, th.well, 0.3f));
    }
    if (fLoud > 0 && !fS->fCovered) {  // the sound itself
      constexpr int n = 56;
      float r[n + 1], top = 0;
      for (int i = 0; i <= n; ++i) top = std::max(top, r[i] = reach(2.f * i / n - 1));
      SkPath p;
      p.moveTo(f);
      for (int i = 0; i <= n; ++i) p.lineTo(spot(2.f * i / n - 1, top > 0 ? r[i] / top * fLoud * 0.97f : 0));
      p.close();
      c->drawPath(p, fill(col));
    }
    const bool grip = fS->hot(TrackStrip::Width);
    SkPaint edge = stroke(th.ink, grip ? 2.2f : 1.5f);
    edge.setStrokeCap(SkPaint::kRound_Cap);
    for (float u : {g.l, g.r}) c->drawLine(spot(u, 0.62f), spot(u), edge);
    c->drawCircle(spot(g.at), fS->hot(TrackStrip::Pan) ? 3.4f : 2.7f, fill(th.ink));
  }
  // its two numbers, in the corners the half circle leaves free
  auto read = [&](const char* name, const std::string& n, const char* u, bool lit_, int align) {
    const float px = align == kLeft ? 4 : b.right() - 4;
    txt(c, x, name, px, 7, 9, lit_ ? th.ink : th.lab, align);
    value(c, x, n, u, px, 17, 9.5f, align, th.ink);
  };
  if (!split) read("Pan", fS->textOf(TrackStrip::Pan), "", fS->hot(TrackStrip::Pan), kLeft);
  else txt(c, x, "Split pan", 4, 8, 9, th.lab);
  read("Width", fS->textOf(TrackStrip::Width), "%", fS->hot(TrackStrip::Width), kRight);
  if (split && fS->screen) SplitPan::draw(c, x, fS->splitBox().makeOffset(-frame().left(), -frame().top()), fS->fSides = SplitPan::of(*fS->screen, fS->fIndex), fS->fSplitHand.held(fS->fIndex));
}

// ------------------------------------------------------------------------------------------------ the panel

TrackStrip::TrackStrip() {
  width(kWide).height(kHigh);
  card = 12;
  coversMeters = false;
  paintsOverMeters = true;  // the fader's line lies across the level
  fMeter = add<MeterView>(MeterView::StereoBar, 20, 100);
  fMeter->bare = true;
  fMeter->setLook(9.5f, 0, 0, MeterView::Column);
  fRed = add<MeterView>(MeterView::Reduction, 3, 100);
  fRed->bare = true;
  fRed->setHidden(true);
  fFan = add<StereoFan>(this);
  auto* f = add<LineField>("", "Number", 60);
  YGNodeStyleSetMinHeight(f->node(), 0);
  f->setHidden(true);
  fField = f;
  place();
}

// Where everything stands. The rows of the right half have fixed heights; the stereo picture takes what is left, and a
// panel with more rows (an audio track has an input) shows one send instead of two.
void TrackStrip::place() {
  for (SkRect& r : fR) r = SkRect::MakeEmpty();
  fLoudBox = SkRect::MakeEmpty();
  const float W = fSlim ? kSlim : kWide, foot = kHigh - kPad;
  const bool live = fIndex >= 0, ret = fKind == "return", group = fKind == "group", audio = fKind == "audio";
  if (fSlim) {
    fR[Slim] = SkRect::MakeLTRB(kPad, kPad, W - kPad, kPad + 20);
    if (!fMaster) {
      const float w = (W - 2 * kPad - 3) / 2;
      fR[Mute] = SkRect::MakeXYWH(kPad, foot - 18, w, 18);
      fR[Solo] = SkRect::MakeXYWH(kPad + w + 3, foot - 18, w, 18);
    }
  } else {
    const bool out = live && !fMaster;
    const float end = W - kPad - (out ? 64 : 0);
    fR[Slim] = SkRect::MakeXYWH(end - 16, kPad, 16, 20);
    fR[Name] = SkRect::MakeLTRB(kPad, kPad, end - 18, kPad + 20);
    if (out) fR[Out] = SkRect::MakeXYWH(W - kPad - 60, kPad, 60, 20);
  }
  // the level: its scale, the two bars, the orange bar; the fader's line reaches a little over them
  const float x = fSlim ? 5 : kPad, top = 37, bot = foot - (fSlim && !fMaster ? 22 : 0) - 17;
  fLevel = SkRect::MakeLTRB(x + 15, top, x + 35, bot);
  fR[Fader] = SkRect::MakeLTRB(x, top - 4, x + (fSlim ? 42 : 46), bot + 3);
  fR[Readout] = SkRect::MakeLTRB(x + 1, bot + 3, x + (fSlim ? 41 : 45), bot + 17);
  fMeter->placeNow(fLevel);
  fRed->placeNow(SkRect::MakeXYWH(x + (fSlim ? 38 : 43), top, 3, bot - top));

  SkRect fan = SkRect::MakeEmpty();
  if (!fSlim && fMaster) {
    const float l = kPad + 56, r = W - kPad;
    fLoudBox = SkRect::MakeLTRB(l, 35, r, 90);
    fR[Loud] = fLoudBox;
    fR[BassMono] = SkRect::MakeLTRB(l, 112, r, 112 + kFanLine);
    const float w = std::floor((r - l - 8) / 3);
    for (int i = 0; i < 3; ++i) fR[CheckMono + i] = SkRect::MakeXYWH(l + i * (w + 4), foot - 20, w, 20);
  } else if (!fSlim) {
    enum { Keys, Picture, From, Trim, Sends, Compare };
    struct Row { int what; float h, least; };
    const int n = sends();
    std::vector<Row> rows = {{Keys, 19, 19}, {Picture, 62, 55}};
    if (audio) rows.push_back({From, 16, 16});
    rows.push_back({Trim, 17, 17});
    if (live && !ret) rows.push_back({Sends, n == 2 ? 35.f : 16.f, 16});
    rows.push_back({Compare, 20, 20});
    const float room = foot - 33;
    auto over = [&] { float h = kGap * (rows.size() - 1) - room; for (const Row& q : rows) h += q.h; return h; };
    rows[1].h = std::max(rows[1].least, rows[1].h - std::max(0.f, over()));
    if (over() > 0) for (Row& q : rows) if (q.what == Sends) q.h = q.least;
    if (over() < 0) rows[1].h = std::min(96.f, rows[1].h - over());
    const float gap = kGap + std::max(0.f, -over()) / (rows.size() - 1);
    const float l = kPad + 54, r = W - kPad, w = r - l;
    float y = 33;
    for (const Row& q : rows) {
      const SkRect at = SkRect::MakeLTRB(l, std::round(y), r, std::round(y + q.h));
      if (q.what == Keys) {
        std::vector<Part> ps = {Mute, Solo};
        if (!group && !ret) ps.push_back(Rec);
        if (audio) ps.push_back(Input);
        const float one = (w - 4 * (ps.size() - 1)) / ps.size();
        for (size_t i = 0; i < ps.size(); ++i) fR[ps[i]] = SkRect::MakeXYWH(l + i * (one + 4), at.top(), one, at.height());
      } else if (q.what == Picture) {
        fan = SkRect::MakeLTRB(l, at.top(), r, at.bottom() - kFanLine - 3);
        fR[Pan] = fan;
        fR[Width] = SkRect::MakeXYWH(r - 34, at.top(), 34, 23);
        fR[BassMono] = SkRect::MakeLTRB(l, at.bottom() - kFanLine, r, at.bottom());
      } else if (q.what == From) {  // the headphones, then three tabs
        const float from = at.left() + 17, one = (at.right() - 1 - from) / 3;
        for (int i = 0; i < 3; ++i) fR[MonOff + i] = SkRect::MakeLTRB(std::round(from + i * one), at.top() + 1, std::round(from + (i + 1) * one) - 1, at.bottom() - 1);
      }
      else if (q.what == Trim) {
        fR[Gain] = SkRect::MakeLTRB(l, at.top(), r - 51, at.bottom());
        fR[AutoGain] = SkRect::MakeLTRB(r - 48, at.top(), r - 20, at.bottom());
        fR[Phase] = SkRect::MakeLTRB(r - 17, at.top(), r, at.bottom());
      } else if (q.what == Sends) {
        if (!n) fR[NewSend] = at;
        for (int i = 0; i < n && i * 19 < at.height() - 1; ++i) {
          fR[Send0 + i] = SkRect::MakeXYWH(l, at.top() + i * 19, w - 16, 16);
          fR[Pre0 + i] = SkRect::MakeXYWH(r - 14, at.top() + i * 19, 14, 16);
        }
      } else {
        fR[Even] = SkRect::MakeLTRB(r - 18, at.top(), r, at.bottom());
        const float one = (w - 22 - 4) / 3;
        for (int i = 0; i < 3; ++i) fR[Dry + i] = SkRect::MakeLTRB(std::round(l + 1 + i * (one + 1)), at.top() + 1, std::round(l + 1 + i * (one + 1) + one), at.bottom() - 1);
      }
      y += q.h + gap;
    }
  }
  fFan->setHidden(fan.isEmpty() || fCovered);
  if (!fan.isEmpty()) fFan->placeNow(fan);
  fMeter->setHidden(fCovered);
  fRed->setHidden(fCovered || !fDown);
  invalidate();
}

void TrackStrip::setSlim(bool on) {
  if (on == fSlim) return;
  flush();
  static_cast<LineField*>(fField)->end(true);
  fSlim = on;
  fHot = None;
  width(on ? kSlim : kWide);
  place();
  relayout();
}
void TrackStrip::setTurnsDown(bool on) {
  if (on == fDown) return;
  fDown = on;
  fRed->setHidden(!on || fCovered);
  invalidate();
}
void TrackStrip::setCovered(bool on) {
  if (on == fCovered) return;
  fCovered = on;
  place();
}
void TrackStrip::setReduction(float dB) {  // comes with every frame: only a new value moves the bar, or it would ask for the next frame for ever
  if (fRed->hidden() || dB == fReduction) return;
  fReduction = dB;
  fRed->setLevel(std::sqrt(std::clamp(dB / 24, 0.f, 1.f)));
}

void TrackStrip::setLoudness(float lufs, float target, float range) {
  if (std::fabs(lufs - fLufs) < 0.05f && target == fTarget && std::fabs(range - fRange) < 0.05f) return;
  fLufs = lufs; fTarget = target; fRange = range;
  if (!fLoudBox.isEmpty()) invalidate(fLoudBox);
}

double TrackStrip::send(int row) const {
  if (row < 0 || row >= (int)fSends.size()) return 0;
  const SendRow& s = fSends[(size_t)row];
  return s.live >= 0 ? s.live : s.now;
}

void TrackStrip::follow() {
  if (fIndex < 0) return;
  if (autoNow) {
    const auto [v, p] = autoNow(fVol, fPan);
    if (std::fabs(stripFaderPos(v) - stripFaderPos(fNowVol)) > 0.002) { fNowVol = v; invalidate(rect(Fader)); invalidate(rect(Readout)); }
    if (fSplit && screen) {
      const SplitPan::Sides s = SplitPan::of(*screen, fIndex);
      if (std::fabs(s.l - fSides.l) > .01 || std::fabs(s.r - fSides.r) > .01) { fNowPan = p; fFan->invalidate(); }
    } else if (std::fabs(p - fNowPan) > 0.01) { fNowPan = p; fFan->invalidate(); }
  }
  if (knobAt && moving(Gain) == 1)
    if (const double v = knobAt(pidOf(Gain)); v >= 0 && std::fabs(v * 48 - 24 - fNowTrim) > 0.05) { fNowTrim = v * 48 - 24; invalidate(rect(Gain)); }
  if (knobAt && moving(Width) == 1)
    if (const double v = knobAt(pidOf(Width)); v >= 0 && std::fabs(v * 200 - fNowWidth) > 0.5) { fNowWidth = v * 200; fFan->invalidate(); }
  if (knobAt)
    for (int i = 0; i < sends(); ++i) {
      if (moving((Part)(Send0 + i)) != 1) continue;
      SendRow& s = fSends[(size_t)i];
      const double v = knobAt(pidOf((Part)(Send0 + i)));
      if (v >= 0 && std::fabs(v - s.now) > 0.005) { s.now = v; invalidate(rect((Part)(Send0 + i))); }
    }
}
void TrackStrip::askMoves() {
  int i = 0;
  for (Part p : kMoving) fMoves[i++] = moves && !fMaster && shows(p) ? moves(pidOf(p)) : 0;
}
void TrackStrip::movesChanged() {
  int was[6];
  std::copy(fMoves, fMoves + 6, was);
  askMoves();
  if (!std::equal(was, was + 6, fMoves)) invalidate();
}

void TrackStrip::heard(float l, float r, float average, float alike) {
  const float top = std::max(l, r), av = std::min(average < 0 ? fAverage : average, top);  // (not measured: it is only falling)
  fAverage = av;
  fMeter->setAverage(stripFaderPos(top > 0 ? av * l / top : 0), stripFaderPos(top > 0 ? av * r / top : 0));
  fMeter->setLevel(stripFaderPos(l), stripFaderPos(r));
  fFan->heard(l, r, alike);
  if (fAuto.on) autoGain(l, r, average);
  // The level throws its light on what stands beside it. It moves in steps, 15 times a second at most, and not at all in the
  // lightest look: every step draws the left half again.
  const int lamp = fCovered || LightEngine::power <= 0 ? -1 : (int)(stripFaderPos(top) * fLevel.height() / kLampStep);
  const double t = now();
  if (lamp != fLamp && (top <= 0 || t - fLampAt > 1 / 15.5 || t < fLampAt)) {
    fLamp = lamp;
    fLampAt = t;
    if (!fSlim) invalidate(SkRect::MakeLTRB(0, 0, 100, kHigh));
  }
}

// ---- Auto gain: hears three seconds of the track, then sets Gain once. It asks for an average of -18 dB, where most
// devices are made to work, and keeps the loudest peak at -6 dB. Before the devices it hears what goes into them; else the
// level is measured behind the fader, and the fader is taken out of it.
void TrackStrip::source(float dB, float peak) {
  fSrcDb = dB;
  fSrcPeak = peak;
  fSrcAt = now();
}
void TrackStrip::autoGain(float l, float r, float average) {
  const double t = now(), dt = fAuto.last < 0 ? 0 : std::clamp(t - fAuto.last, 0.0, 0.1);
  const bool in = fFront && fHasFx && t - fSrcAt < 0.5;  // the Gain sits before the devices: what goes into them counts
  const double f = in ? 1 : vol();
  if (in) { l = r = fSrcPeak; average = fSrcDb > -119 ? std::pow(10.f, fSrcDb / 20) : 0; }
  fAuto.last = t;
  const float top = std::max(l, r);
  if (f < 1e-3 || average < 0 || top < 0.0032f) return;  // nothing to hear (below -50 dB)
  fAuto.secs += dt;
  fAuto.sum += (average / f) * (average / f);
  ++fAuto.n;
  fAuto.peak = std::max(fAuto.peak, (float)(top / f));
  if (!rect(AutoGain).isEmpty()) invalidate(rect(AutoGain));
  if (fAuto.secs < kListen) return;
  const double av = 10 * std::log10(fAuto.sum / fAuto.n), pk = 20 * std::log10(fAuto.peak);
  const double to = std::clamp(std::round(((in ? 0 : fTrim) + std::min(kAimAverage - av, kAimPeak - pk)) * 10) / 10, -24.0, 24.0);
  fAuto = {};
  invalidate();
  if (std::fabs(to - fTrim) < 0.1) { if (say) say("Auto gain: the level is already right"); return; }
  const std::string was = decimals(fTrim, 1);
  setValue(Gain, to, 3);
  if (say) say("Auto gain: from " + was + " to " + decimals(to, 1) + " dB");
}

void TrackStrip::setTrack(const fm::Value& t, int index, const fm::Value& tracks) {
  const std::string id = index >= 0 ? str(t.get("id")) : "";
  if (id != fId || index < 0) {  // another track: what was in the hand, listened to or typed belongs to the old one
    static_cast<LineField*>(fField)->end(false);
    fAuto = {};
    fShown.clear();
    fDrag = fLate = None;
  }
  fIndex = index;
  fId = id;
  fKind = index >= 0 ? str(t.get("kind")) : "";
  fMaster = fKind == "master";
  if (index < 0 || !t.isObj()) {
    fName = "No track";
    fSends.clear();
    fHasFx = fMute = fSolo = fPhase = fBassMono = fSplit = false;
    place();
    return;
  }
  auto num = [&](const char* k, double d) { fm::Value v = t.get(k); return v.isNum() ? v.num() : d; };
  fName = str(t.get("name"));
  if (fName.empty()) fName = "Track " + std::to_string(index + 1);
  fColor = fMaster ? 0 : song::parseColor(t.get("color").str(), pageTheme().accent);
  fVol = num("vol", 0.8);
  fPan = num("pan", 0);
  std::tie(fNowVol, fNowPan) = autoNow ? autoNow(fVol, fPan) : std::pair{fVol, fPan};
  fSplit = !fMaster && tru(t.get("split").get("on"));
  fTrim = fNowTrim = num("trim", 0);
  fWidth = fNowWidth = num("width", 100);
  fFront = fm::scene::Builder::gainFront(t);
  fMute = tru(t.get("mute"));
  fSolo = tru(t.get("solo"));
  fPhase = tru(t.get("phase"));
  const fm::Value bm = t.get("bmono");
  fBassMono = bm.isObj() && tru(bm.get("on"));
  fBassHz = bm.isObj() && bm.get("f").isNum() ? bm.get("f").num() : 120;
  fB = t.get("fxAB").isObj() && str(t.get("fxAB").get("cur")) == "b";
  fHasFx = t.get("fx").size() > 0;
  fFxOn = !tru(t.get("fxByp"));

  // where it goes, and the returns it can send to: the ones it uses first, then the song's others
  const std::string out = str(t.get("out")), into = out == "master" ? "" : !out.empty() ? out : str(t.get("grp"));
  fOut = "Master";
  fOutColor = 0;
  std::vector<SendRow> old = std::move(fSends);
  fSends.clear();
  const fm::Value S = t.get("sends"), P = t.get("sendPre");
  for (size_t i = 0; i < tracks.size(); ++i) {
    const fm::Value o = tracks.at(i);
    const std::string oid = str(o.get("id"));
    if (!into.empty() && oid == into) { fOut = str(o.get("name")); fOutColor = song::parseColor(o.get("color").str(), 0); }
    if (str(o.get("kind")) != "return" || fKind == "return" || fMaster) continue;
    SendRow s;
    s.id = oid;
    s.name = str(o.get("name"));
    s.color = song::parseColor(o.get("color").str(), pageTheme().accent);
    s.level = s.now = S.isObj() && S.get(oid).isNum() ? std::clamp(S.get(oid).num(), 0.0, 1.0) : 0;
    if (P.isObj()) s.pre = tru(P.get(oid));
    else for (size_t k = 0; k < P.size(); ++k) s.pre |= str(P.at(k)) == oid;
    if (fDrag == Send0 || fDrag == Send1) for (const SendRow& q : old) if (q.id == oid) s.live = q.live;
    fSends.push_back(std::move(s));
  }
  if (fDrag == Send0 || fDrag == Send1) {  // the row in the hand stays where it is
    std::stable_sort(fSends.begin(), fSends.end(), [&](const SendRow& a, const SendRow& b) {
      auto at = [&](const SendRow& s) { for (size_t i = 0; i < old.size(); ++i) if (old[i].id == s.id) return i; return old.size(); };
      return at(a) < at(b);
    });
  } else {
    std::stable_sort(fSends.begin(), fSends.end(), [](const SendRow& a, const SendRow& b) { return (a.level > 0) > (b.level > 0); });
    for (size_t i = 1; i < fSends.size(); ++i)
      if (fSends[i].id == fShown) { std::rotate(fSends.begin(), fSends.begin() + (long)i, fSends.begin() + (long)i + 1); break; }
  }
  if (knobAt && !fMaster) {
    if (const double v = knobAt(pidOf(Gain)); v >= 0) fNowTrim = v * 48 - 24;
    if (const double v = knobAt(pidOf(Width)); v >= 0) fNowWidth = v * 200;
  }
  if (knobAt) for (int i = 0; i < sends(); ++i) if (const double v = knobAt(pidOf((Part)(Send0 + i))); v >= 0) fSends[(size_t)i].now = v;

  if (fDrag == None && fLate == None) { fLiveVol = -1; fLivePan = -9; fLiveTrim = -100; fLiveWidth = fLiveBass = -1; }
  fMeter->setColumn(fMaster ? pageTheme().lab : pageTheme().trackCol(fColor), 0, stripFaderPos(1));
  place();
  askMoves();
  fFan->invalidate();
}

// ------------------------------------------------------------------------------------------------ values

std::string TrackStrip::pidOf(Part p) const {
  if (fMaster) return p == Fader || p == Readout ? "ms" : "";
  switch (p) {
    case Fader: case Readout: return "t:" + fId + ":vol";
    case Pan: return "t:" + fId + ":pan";
    case Gain: return "t:" + fId + ":gain";
    case Width: return "t:" + fId + ":width";
    case Send0: case Send1: return sendOf(p) < (int)fSends.size() ? "t:" + fId + ":sd-" + fSends[(size_t)sendOf(p)].id : "";
    default: return "";
  }
}
bool TrackStrip::isValue(Part p) const {
  return p == Fader || p == Readout || p == Pan || p == Width || p == BassMono || p == Gain || p == Send0 || p == Send1;
}
double TrackStrip::valueOf(Part p) const {
  switch (p) {
    case Fader: case Readout: return stripFaderPos(vol());
    case Pan: return pan();
    case Width: return widthPct();
    case Gain: return trim();
    case BassMono: return bassOn() ? bassPos(bassHz()) : 0;
    case Send0: case Send1: return send(sendOf(p));
    default: return 0;
  }
}
double TrackStrip::defaultOf(Part p) const {
  switch (p) {
    case Fader: case Readout: return stripFaderPos(1);
    case Width: return 100;
    case BassMono: return bassPos(120);
    default: return 0;
  }
}

void TrackStrip::setBass(bool on, double hz) {
  fm::ObjBuilder b;
  b.set(fm::key("on"), fm::Value::boolean(on));
  b.set(fm::key("f"), fm::Value::num(hz));
  if (onKey) onKey("bmono", b.build());
}

void TrackStrip::setValue(Part p, double v, int phase) {
  const bool done = phase >= 2;
  switch (p) {
    case Fader: case Readout:
      fLiveVol = stripFaderGain((float)v);
      if (done) fVol = fNowVol = fLiveVol;
      if (onNum) onNum("vol", fLiveVol, done);
      if (done) fLiveVol = -1;
      invalidate(rect(Fader));
      invalidate(rect(Readout));
      break;
    case Pan:
      fLivePan = std::clamp(v, -1.0, 1.0);
      if (done) fPan = fNowPan = fLivePan;
      if (onNum) onNum("pan", fLivePan, done);
      if (done) fLivePan = -9;
      fFan->invalidate();
      break;
    case Width: {
      const double w = fLiveWidth = std::clamp(std::round(v), 0.0, 200.0);
      if (done) { fWidth = fNowWidth = w; fLiveWidth = -1; }
      fFan->invalidate();
      if (onOwn) onOwn("width", w, phase);
      break;
    }
    case Gain: {
      const double g = fLiveTrim = std::clamp(std::round(v * 10) / 10, -24.0, 24.0);
      if (done) { fTrim = fNowTrim = g; fLiveTrim = -100; }
      invalidate(rect(Gain));
      if (onOwn) onOwn("gain", g, phase);
      break;
    }
    case BassMono:  // a part of the track's scene in the engine: it goes into the song when the turn is over
      fLiveBass = v <= 0.01 ? 0 : bassAt(v);
      if (done) {
        const double hz = std::exchange(fLiveBass, -1);
        const bool on = hz > 0;
        if (on != fBassMono || (on && hz != fBassHz)) { fBassMono = on; if (on) fBassHz = hz; setBass(on, fBassHz); }
      }
      invalidate(rect(BassMono));
      break;
    case Send0: case Send1: {
      const int i = sendOf(p);
      if (i >= (int)fSends.size()) return;
      SendRow& s = fSends[(size_t)i];
      s.live = std::clamp(v, 0.0, 1.0);
      const std::string id = s.id;
      const double to = s.live;
      if (done) { s.level = s.now = to; s.live = -1; }
      invalidate(rect(p));
      if (onSend) onSend(id, to, phase);  // (the song changes: the rows may be others now)
      break;
    }
    default: break;
  }
}

void TrackStrip::flush() {
  if (fLate == None) return;
  const Part p = std::exchange(fLate, None);
  setValue(p, valueOf(p), 3);
}
void TrackStrip::wake(double t) {
  if (fLate == None) return;
  if (t >= fLateAt - 0.01) flush();
  else wakeAt(fLateAt);
}

std::string TrackStrip::textOf(Part p) const {
  switch (p) {
    case Fader: case Readout: return vol() < 0.001 ? "-inf" : decimals(20 * std::log10(vol()), 1);
    case Pan: {
      const int v = (int)std::lround(pan() * 100);
      return v == 0 ? "C" : (v < 0 ? "L" : "R") + std::to_string(std::abs(v));
    }
    case Width: return std::to_string((int)std::lround(widthPct()));
    case Gain: return (trim() > 0.04 ? "+" : "") + decimals(trim(), 1);
    case BassMono: return bassOn() ? std::to_string((int)std::lround(bassHz())) : "Off";
    case Send0: case Send1: { const int v = (int)std::lround(send(sendOf(p)) * 100); return v ? std::to_string(v) : "Off"; }
    default: return "";
  }
}

// "-3", "-3,2 dB", "L20", "20 R", "off", "1.2 k"
bool TrackStrip::take(Part p, const std::string& typed) {
  std::string s;
  for (size_t i = 0; i < typed.size(); ++i) {
    if (typed.compare(i, 3, "\xE2\x88\x92") == 0) { s += '-'; i += 2; continue; }  // the minus sign of a text
    if (!std::isspace((unsigned char)typed[i])) s += typed[i] == ',' ? '.' : (char)std::tolower((unsigned char)typed[i]);
  }
  if (s.empty()) return false;
  const bool off = s == "off" || s == "-inf" || s == "mono";
  const size_t at = s.find_first_of("+-.0123456789");
  if (at == std::string::npos && !off && !(p == Pan && (s == "c" || s == "l" || s == "r"))) return false;
  double v = at == std::string::npos ? 0 : std::strtod(s.c_str() + at, nullptr);
  switch (p) {
    case Fader: case Readout: v = off ? 0 : stripFaderPos(std::pow(10, v / 20)); break;
    case Pan: {
      const bool l = s.find('l') != std::string::npos, r = s.find('r') != std::string::npos;
      if (at == std::string::npos && (l || r)) v = 100;
      v = (l ? -std::fabs(v) : r ? std::fabs(v) : v) / 100;
      break;
    }
    case BassMono: v = off || v <= 0 ? 0 : bassPos(s.find('k') != std::string::npos ? v * 1000 : v); break;
    case Send0: case Send1: v = off ? 0 : v / 100; break;
    default: if (off) v = 0;
  }
  setValue(p, v, 3);
  return true;
}

// ------------------------------------------------------------------------------------------------ the mouse

SkRect TrackStrip::splitBox() const {
  const SkRect r = rect(Pan);
  return r.isEmpty() ? r : SkRect::MakeLTRB(r.left() + 5, r.bottom() - 21, r.right() - 5, r.bottom() - 4);
}

TrackStrip::Part TrackStrip::partAt(SkPoint p) const {
  if (!rect(Pan).isEmpty() && rect(Pan).contains(p.x(), p.y())) {
    if (rect(Width).contains(p.x(), p.y())) return Width;
    if (fSplit) return Pan;
    // the two sides of the Fan: near its white lines, from the inner ring outwards
    const StereoFan::Place g = StereoFan::place(pan(), widthPct());
    const SkRect f = fFan->frame();
    for (float u : {g.l, g.r}) {
      const SkPoint a = fFan->spot(u, 0.6f) + SkPoint{f.left(), f.top()}, b = fFan->spot(u, 1.05f) + SkPoint{f.left(), f.top()};
      const SkPoint d = b - a, q = p - a;
      const float t = std::clamp((q.x() * d.x() + q.y() * d.y()) / std::max(1.f, d.x() * d.x() + d.y() * d.y()), 0.f, 1.f);
      if (SkPoint::Distance(p, {a.x() + d.x() * t, a.y() + d.y() * t}) < 5.5f) return Width;
    }
    return Pan;
  }
  for (int i = 0; i < kParts; ++i)
    if (i != Pan && i != Width && rect((Part)i).contains(p.x(), p.y())) return (Part)i;
  return None;
}

SkRect TrackStrip::numberRect(Part p) const {
  const SkRect r = rect(p);
  if (r.isEmpty()) return r;
  switch (p) {
    case Readout: return r;
    case Pan: return fSplit ? SkRect::MakeEmpty() : SkRect::MakeXYWH(r.left() + 2, r.top() + 1, 32, 22);
    case Width: return r;
    case BassMono: return SkRect::MakeLTRB(r.right() - 44, r.top(), r.right(), r.bottom());
    case Gain: case Send0: case Send1: return SkRect::MakeLTRB(r.right() - 38, r.top(), r.right(), r.bottom());
    default: return SkRect::MakeEmpty();
  }
}
SkRect TrackStrip::dotRect(Part p) const {
  const SkRect r = rect(p);
  if (r.isEmpty()) return r;
  SkPoint m;
  if (p == Fader) m = {fLevel.left() - 7, rect(Readout).centerY() - 5};
  else if (p == Pan) m = {r.left() + 24, r.top() + 7};
  else if (p == Send0 || p == Send1) m = {r.right() - 3.5f, r.top() + 3.5f};
  else if (p == Gain) m = {r.left() - 1, r.top() + 3.5f};
  else if (p == Width) m = {r.left() - 2, r.top() + 7};
  else return SkRect::MakeEmpty();
  return SkRect::MakeLTRB(m.x() - 4, m.y() - 4, m.x() + 4, m.y() + 4);
}
TrackStrip::Part TrackStrip::dotAt(SkPoint p) const {
  for (Part q : kMoving)
    if (moving(q) && dotRect(q).contains(p.x(), p.y())) return q;
  return None;
}

SkPoint TrackStrip::windowAt(SkPoint p) const {
  const SkRect w = winRect();
  return {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()};
}

void TrackStrip::openField(const std::string& text, SkRect r, std::function<void(const std::string&)> done) {
  fField->placeNow(r);
  static_cast<LineField*>(fField)->open(text, std::move(done));
}
void TrackStrip::type(Part p) {
  SkRect r = numberRect(p);
  if (r.isEmpty()) return;
  const float w = std::max(46.f, r.width()), h = 20;
  r = SkRect::MakeXYWH(std::clamp(r.centerX() - w / 2, 2.f, bounds().width() - w - 2), std::clamp(r.centerY() - h / 2, 2.f, kHigh - h - 2), w, h);
  openField(textOf(p), r, [this, p](const std::string& s) { take(p, s); });
}
void TrackStrip::rename() {
  if (fMaster || fIndex < 0 || !onRename) return;
  openField(fName, rect(Name), [this](const std::string& s) { if (!s.empty() && s != fName) onRename(s); });
}

void TrackStrip::hoverChanged() {
  fHot = None;
  if (hovered() && delay) delay();
  invalidate();
}

// the right-click menu of a value, the same for each of them: the lane and the modulators (from the dock), then the number
void TrackStrip::menu(Part p, SkPoint at) {
  if (!window()) return;
  std::vector<ui::MenuItem> v;
  if (p == Width) {
    for (auto [label, w] : {std::pair{"Mono", 0.0}, {"As it was recorded", 100.0}, {"Wide", 150.0}}) {
      ui::MenuItem m;
      m.label = label;
      m.check = true;
      m.checked = std::lround(widthPct()) == std::lround(w);
      m.value = std::to_string((int)w) + "%";
      m.run = [this, w = w] { setValue(Width, w, 3); };
      v.push_back(std::move(m));
    }
    v.push_back({"-"});
  }
  if (p == Pan && screen) {  // one place for the sound, or a left and a right one
    v = screen->panItems(fIndex);
    if (!v.empty()) v.push_back({"-"});
  }
  if (p == Gain) {
    for (bool front : {true, false}) {
      ui::MenuItem m;
      m.label = front ? "Before the devices" : "After the devices";
      m.sub = front ? "How hard the track drives them" : "A second volume, as in older songs";
      m.check = true;
      m.checked = fFront == front;
      m.run = [this, front] { if (onKey && fFront != front) onKey("trimIn", fm::Value::boolean(front)); };
      v.push_back(std::move(m));
    }
    v.push_back({"-"});
  }
  if (p == BassMono) {
    ui::MenuItem head;
    head.label = "Bass mono below";
    head.head = true;
    v.push_back(std::move(head));
    for (int f : {50, 80, 100, 120, 150, 200, 300, 500}) {
      ui::MenuItem m;
      m.label = std::to_string(f) + " Hz";
      m.check = true;
      m.checked = fBassMono && std::lround(fBassHz) == f;
      m.sub = f <= 100 ? "Only the deepest bass" : f <= 150 ? "Kick and bass (usual)" : "Bass and low mids";
      m.run = [this, f] { fBassMono = true; fBassHz = f; setBass(true, f); };
      v.push_back(std::move(m));
    }
    ui::MenuItem off;
    off.label = "Off";
    off.check = true;
    off.checked = !fBassMono;
    off.run = [this] { fBassMono = false; setBass(false, fBassHz); };
    v.push_back({"-"});
    v.push_back(std::move(off));
    v.push_back({"-"});
  }
  if (const int i = sendOf(p); i >= 0 && i < (int)fSends.size()) {
    const SendRow s = fSends[(size_t)i];
    for (bool pre : {false, true}) {
      ui::MenuItem m;
      m.label = pre ? "Before the fader (pre)" : "After the fader (post)";
      m.check = true;
      m.checked = s.pre == pre;
      m.run = [this, id = s.id, pre] { if (onSendPre) onSendPre(id, pre); };
      v.push_back(std::move(m));
    }
    if (fSends.size() > (size_t)sends() || rect(Send1).isEmpty()) {  // the song's other returns, one of them can stand here
      ui::MenuItem more{"Show another send"};
      for (size_t k = 0; k < fSends.size(); ++k) {
        if ((int)k == i || (k < 2 && !rect((Part)(Send0 + k)).isEmpty())) continue;
        more.kids.push_back({fSends[k].name, [this, id = fSends[k].id] {
          fShown = id;
          for (size_t q = 1; q < fSends.size(); ++q) if (fSends[q].id == id) { std::rotate(fSends.begin(), fSends.begin() + (long)q, fSends.begin() + (long)q + 1); break; }
          place();
        }});
      }
      if (!more.kids.empty()) v.push_back(std::move(more));
    }
    if (onNewSend) v.push_back({"New return…", [this, at] { onNewSend(at); }});
    ui::MenuItem off{"Remove send", [this, id = s.id] { if (onSendOff) onSendOff(id); }};
    off.danger = true;
    off.disabled = s.level <= 0;
    v.push_back(std::move(off));
    v.push_back({"-"});
  }
  if (!numberRect(p == Fader ? Readout : p).isEmpty()) v.push_back({"Type a number…", [this, p] { type(p == Fader ? Readout : p); }});
  v.push_back({"Copy the value", [this, p] { if (window()) window()->host().setClipboardText(textOf(p)); }});
  v.push_back({"Paste a value", [this, p] { if (window() && !take(p, window()->host().clipboardText()) && say) say("There is no number to paste"); }});
  v.push_back({"Back to the default", [this, p] { setValue(p, defaultOf(p), 3); }});
  if (onMenu) onMenu(pidOf(p), std::move(v), at);
  else openMenu(*window(), std::move(v), at);
}

void TrackStrip::click(Part p, SkPoint at, uint32_t mods) {
  switch (p) {
    case Mute: if (onToggle) onToggle("mute"); break;
    case Solo: if (onToggle) onToggle(mods & kPrimary ? "soloOther" : "solo"); break;
    case Rec: if (onRecord) onRecord(mods & kPrimary); break;
    case MonOff: case MonAuto: case MonIn: if (onListen) onListen(p - MonOff); break;
    case Phase: if (onKey) onKey("phase", fm::Value::boolean(!fPhase)); break;
    case AutoGain: {
      const bool on = !fAuto.on;
      fAuto = {};
      fAuto.on = on;
      invalidate();
      break;
    }
    case Pre0: case Pre1: if (const int i = sendOf(p); i < (int)fSends.size() && onSendPre) onSendPre(fSends[(size_t)i].id, !fSends[(size_t)i].pre); break;
    case Dry: if (fHasFx && onFxOn) onFxOn(); break;
    case A: case B: {
      const bool other = (p == B) != fB;
      if (!fFxOn && fHasFx && onFxOn) onFxOn();  // from Dry: the effects are on again
      if (other && onAB) onAB(p == B ? 'b' : 'a');
      break;
    }
    case BassMono: fBassMono = !fBassMono; setBass(fBassMono, fBassHz); break;
    case Out: if (onOut) onOut(at); break;
    case Input: if (onInput) onInput(at); break;
    case NewSend: if (onNewSend) onNewSend(at); break;
    case Slim: setSlim(!fSlim); if (onSlim) onSlim(fSlim); break;
    case Even: if (onEven) onEven(); invalidate(); break;
    case CheckMono: case CheckDim: case CheckSwap: if (onCheck) onCheck(p - CheckMono); invalidate(); break;
    default: break;
  }
}

// how far the hand went since the press, less with Shift. Nothing jumps to the pointer: a value moves on from where it stood
void TrackStrip::drag(SkPoint d) {
  const auto snap = [&](double v, double to, double near_) { return std::fabs(v - to) < near_ ? to : v; };
  switch (fDrag) {
    case Fader: setValue(Fader, std::clamp(fStart - d.y() / fLevel.height(), 0.0, 1.0), 1); break;
    case Readout: setValue(Readout, std::clamp(fStart - d.y() / 200, 0.0, 1.0), 1); break;
    case Pan: setValue(Pan, snap(std::clamp(fStart + d.x() / fFan->radius(), -1.0, 1.0), 0, 0.03), 1); break;
    case Width: {
      const double by = fSide ? fSide * d.x() * 200 / fFan->radius() : d.x() * 1.6;
      setValue(Width, snap(std::clamp(fStart + (fSide && fStart < 2 ? std::fabs(by) : by), 0.0, 200.0), 100, 3), 1);  // (closed, the two sides lie on each other)
      break;
    }
    case Gain: setValue(Gain, snap(fStart + d.x() * 0.3, 0, 0.35), 1); break;
    case BassMono: setValue(BassMono, std::clamp(fStart + d.x() / rect(BassMono).width(), 0.0, 1.0), 1); break;
    case Send0: case Send1: setValue(fDrag, std::clamp(fStart + d.x() / rect(fDrag).width(), 0.0, 1.0), 1); break;
    default: break;
  }
}

bool TrackStrip::scroll(const ScrollEvent& e, SkPoint p) {
  if (std::fabs(e.dx) > std::fabs(e.dy) || fCovered || fIndex < 0 || fDrag != None) return false;  // sideways moves the row of devices, the strip with it
  Part pt = partAt(p);
  if (!isValue(pt) || (pt == Pan && fSplit)) return false;
  if (e.momentum) return true;  // the finger left the pad: no drifting on
  if (fLate != None && fLate != pt) flush();
  const double d = e.dy * (e.precise ? 0.004 : 0.04) * (e.mods & (kShift | kAlt) ? 0.12 : 1);
  const double v = valueOf(pt);
  switch (pt) {
    case Fader: case Readout: setValue(pt, std::clamp(v + d, 0.0, 1.0), 3); return true;
    case Pan: setValue(pt, std::clamp(v + d, -1.0, 1.0), 3); return true;
    case Send0: case Send1: setValue(pt, std::clamp(v + d, 0.0, 1.0), 3); return true;
    case Width: setValue(pt, v + (std::fabs(d) < 0.01 ? (d > 0 ? 1 : -1) : d * 125), 3); return true;
    case Gain: setValue(pt, v + (std::fabs(d) < 0.01 ? (d > 0 ? 0.1 : -0.1) : d * 12.5), 3); return true;
    default:  // Bass mono, written when the wheel rests: it asks the engine for a new scene
      setValue(pt, bassOn() ? std::max(0.0, bassPos(bassHz()) + (d > 0 ? std::max(d, 0.02) : std::min(d, -0.02))) : d > 0 ? bassPos(50) : 0, 1);
  }
  fLate = pt;
  fLateAt = now() + 0.3;
  wakeAt(fLateAt);
  return true;
}

bool TrackStrip::pointer(const PointerEvent& e, SkPoint p) {
  if (fCovered) return e.kind == PointerEvent::Down;  // covered during the Mixer's Blind test
  if (e.kind == PointerEvent::Move && fDrag == None && !fSplitHand.held()) {
    const Part dot = dotAt(p), h = dot != None ? dot : partAt(p);
    static const char* tips[kParts] = {
        "The track whose devices show here. Double-click: a new name. Right-click: show another track's",
        "Fold this panel to a slim one, and back",
        "Where the track goes: its group, the Master or another track",
        "Volume. Drag anywhere, it never jumps to the pointer. Double-click: 0 dB. Shift: fine",
        "Volume in dB. Drag, or click it to type a number",
        "Mute", "Solo", "Record (F9)",
        "Input monitor off: the input is not heard through this track. Right-click: pick from a list",
        "Auto: the input is heard while the track is armed and stopped or recording. Lit when you are hearing it. Right-click: pick from a list",
        "In: the input is always heard through this track. Right-click: pick from a list",
        "Pan. Drag sideways, double-click: the middle. The bright shape is the sound as it is now. Right-click: split it into a left and a right place",
        "Width. Drag a side of the fan or the number: 0 % is mono, 100 % is as it was recorded, orange is wider than that. Double-click: 100 %",
        "Bass mono: below this frequency left and right play the same bass, so the low end stays solid on a club system. Click: on / off. Drag: the frequency",
        "What this track records",
        "Gain: how loud the track goes into its devices. Drag, Shift: fine. Double-click: 0 dB. Right-click: before or after the devices, automation",
        "Auto gain: listens to three seconds of the track, then sets Gain so that the average sits at -18 dB and no peak goes over -6 dB. Click again to stop",
        "Phase: flips the track's wave upside down",
        "Send: how much of the track goes to this return. Drag", "Send: how much of the track goes to this return. Drag",
        "Before the fader: the send stays as loud when you pull the volume down", "Before the fader: the send stays as loud when you pull the volume down",
        "A return with a reverb or a delay, and this track sends to it",
        "Dry: without the effects for a moment, to hear the difference (the instrument and note effects stay on)",
        "A: the first version of this track's devices. Drag it onto B to copy it there", "B: a second version of this track's devices, to compare. Drag it onto A to copy it there",
        "Same loudness: Dry, A and B play equally loud, so you compare the sound and not the volume. It listens while a version plays. Only what you hear, an export stays as it is",
        "How loud the whole song is over the last three seconds, and the target",
        "Hear the song in mono", "Everything 20 dB quieter for a moment", "Left and right the other way round"};
    if (h != fHot) {
      fHot = h;
      tip = h == None ? "" : fMaster && h == BassMono ? "Bass mono on the whole mix, before the Master's effects: below this frequency left and right play the same bass. Click: on / off. Drag: the frequency" : tips[h];
      if (h == Gain && !fFront) tip = "Gain, after the devices: a second volume, as in songs from before 1.859. Right-click: move it before the devices, automation";
      if (const int i = sendOf(h); i >= 0 && i < (int)fSends.size() && (h == Send0 || h == Send1)) tip = "Send to " + fSends[(size_t)i].name + ": how much of the track goes there. Drag, Shift: fine. Right-click: before or after the fader, other sends";
      if (h == Out) tip += ". Now: " + fOut;
      tipFirst = nullptr;
      if (h == Name && delay) tipFirst = [this] { const std::string d = delay(); return d.empty() ? d : (fMaster ? "The Master's effects: " : "This track's devices: ") + d; };
      invalidate();
    }
    if (dot != None && tip.rfind("Automated", 0) != 0) tip = moving(dot) == 3 ? "A modulator moves this. Click: its lane" : "Automated. Click: show its lane";
    return false;
  }
  if (fIndex < 0) return false;
  if (e.kind == PointerEvent::Down && e.button == 1) {
    const Part h = partAt(p);
    const SkPoint at = windowAt(p);
    flush();
    if (h == Name || (h == Slim && fSlim)) { if (onPick) onPick(); return true; }
    if (h == Rec && onArmMenu) { onArmMenu(at); return true; }
    if (h >= MonOff && h <= MonIn && onListenMenu) { onListenMenu(at); return true; }
    if (h == Out && onOut) { onOut(at); return true; }
    if (h == Input && onInput) { onInput(at); return true; }
    if ((h == A || h == B) && window()) {
      const bool mine = (h == B) == fB;
      openMenu(*window(), {{h == A ? "Copy A to B" : "Copy B to A", [this, mine] { if (onAB) onAB(mine ? 'c' : 'o'); }},
                           {h == A ? "Copy B to A" : "Copy A to B", [this, mine] { if (onAB) onAB(mine ? 'o' : 'c'); }}}, at);
      return true;
    }
    if (isValue(h)) { menu(h, at); return true; }
    return h != None;
  }
  if (e.kind == PointerEvent::Down && e.button == 0 && fSplit && screen && partAt(p) == Pan && dotAt(p) == None) {
    fSplitHand.down(screen, fIndex, splitBox(), p, e);
    fFan->invalidate();
    return true;
  }
  if (fSplitHand.held() && e.kind != PointerEvent::Down) { fSplitHand.drag(e, p); fFan->invalidate(); return true; }

  if (e.kind == PointerEvent::Down && e.button == 0) {
    flush();
    if (const Part d = dotAt(p); d != None) { if (onLane) onLane(pidOf(d)); return true; }
    const Part h = partAt(p);
    if (h == None) return false;
    if (e.clicks >= 2) {
      if (h == Name) { rename(); return true; }
      if (isValue(h) && h != BassMono) { setValue(h, defaultOf(h), 3); return true; }
    }
    fDrag = h;
    fMoved = false;
    fAt = p;
    fGone = {0, 0};
    fStart = valueOf(h);
    fSide = 0;
    if (h == Width && !rect(Width).contains(p.x(), p.y())) {
      const StereoFan::Place g = StereoFan::place(pan(), widthPct());
      const SkPoint q = p - SkPoint{fFan->frame().left(), fFan->frame().top()};
      fSide = SkPoint::Distance(q, fFan->spot(g.l, 0.85f)) < SkPoint::Distance(q, fFan->spot(g.r, 0.85f)) ? -1 : 1;
    }
    invalidate();
    return true;
  }
  if (fDrag == None) return false;
  if (e.kind == PointerEvent::Move) {
    const float k = e.mods & kShift ? 0.12f : 1;
    fGone += {(p.x() - fAt.x()) * k, (p.y() - fAt.y()) * k};
    fAt = p;
    if (!fMoved && std::fabs(fGone.x()) + std::fabs(fGone.y()) < 2 * k) return true;
    if (!std::exchange(fMoved, true) && isValue(fDrag)) {
      if (sendOf(fDrag) >= 0) { if (onSend) onSend(fSends[(size_t)sendOf(fDrag)].id, fStart, 0); }
      else if ((fDrag == Gain || fDrag == Width) && onOwn) onOwn(fDrag == Gain ? "gain" : "width", fStart, 0);
    }
    if (isValue(fDrag)) drag(fGone);
    else invalidate();  // A on its way to B
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    const Part h = std::exchange(fDrag, None);
    const bool moved = std::exchange(fMoved, false);
    if (moved && isValue(h)) setValue(h, valueOf(h), 2);
    else if (moved && (h == A || h == B) && partAt(p) == (h == A ? B : A)) { if (onAB) onAB((h == B) == fB ? 'c' : 'o'); }
    else if (!moved || partAt(p) == h) {
      if (isValue(h) && (h != BassMono || fBassMono) && numberRect(h).contains(p.x(), p.y())) { if (e.clicks < 2) type(h); }
      else click(h, windowAt(p), e.mods);
    }
    invalidate();
    return true;
  }
  return false;
}

// ------------------------------------------------------------------------------------------------ drawing

void TrackStrip::drawDot(SkCanvas* c, const Ctx& x, Part p) {
  const int m = moving(p);
  if (!m) return;
  const SkRect r = dotRect(p);
  if (m == 2) c->drawCircle(r.centerX(), r.centerY(), 1.9f, stroke(x.th.mut, 1.1f));
  else c->drawCircle(r.centerX(), r.centerY(), 2.2f, fill(m == 3 ? x.th.accent : kAutomation));
}

void TrackStrip::drawLevel(SkCanvas* c, const Ctx& x, Lit& lit) {
  const Theme& th = x.th;
  const SkRect w = fLevel;
  const SkColor col = fMaster ? th.lab : fIndex >= 0 ? th.trackCol(fColor) : th.dis;
  auto yOf = [&](double db) { return w.bottom() - stripFaderPos(std::pow(10, db / 20)) * w.height(); };
  for (auto [db, t] : {std::pair{6, "+6"}, {0, "0"}, {-6, "6"}, {-12, "12"}, {-24, "24"}, {-40, "40"}})
    txt(c, x, t, w.left() - 4, yOf(db), 8.5f, db == 0 ? th.ink : th.lab, kRight, 1e6f, false, true);
  c->drawRect(w, fill(mix(col, th.well, 0.1f)));
  lit.screen(w, 1);
  if (fDown) {
    const SkRect r = SkRect::MakeXYWH(fRed->frame().left(), w.top(), 3, w.height());
    c->drawRect(r, fill(th.well));
  }
  value(c, x, textOf(Readout), "", w.centerX(), rect(Readout).centerY(), 12, kMiddle, th.ink);
}

// over the two bars: where 0 dB is, and the fader
void TrackStrip::paintOver(SkCanvas* c, const Ctx& x) {
  if (fCovered) return;
  const SkRect w = fLevel;
  const float zero = w.bottom() - stripFaderPos(1) * w.height(), y = w.bottom() - stripFaderPos(vol()) * w.height();
  bar(c, w.left(), zero - 0.5f, w.width(), 1, withAlpha(x.th.ink, 0.28f));
  const bool h = hot(Fader) || hot(Readout);
  bar(c, w.left() - 3, y - (h ? 1.25f : 1), w.width() + 6, h ? 2.5f : 2, fIndex >= 0 ? x.th.ink : x.th.dis);
  for (Part p : kMoving) drawDot(c, x, p);
}

void TrackStrip::drawSend(SkCanvas* c, const Ctx& x, Lit& lit, int row) {
  const Theme& th = x.th;
  const Part p = (Part)(Send0 + row);
  const SkRect r = rect(p);
  if (r.isEmpty() || c->quickReject(r.makeOutset(18, 2))) return;
  const SendRow& s = fSends[(size_t)row];
  const SkColor col = th.trackCol(s.color);
  const float v = (float)send(row);
  slider(lit, c, x, r, 0, v, mix(col, th.well, hot(p) ? 0.62f : 0.48f));
  if (v > 0.004f) bar(c, r.left() + r.width() * v - 1, r.top(), 1, r.height(), col);
  const std::string n = textOf(p);
  const float w = value(c, x, n, v > 0.004f ? "%" : "", r.right() - 6, r.centerY(), 10, kRight, v > 0.004f ? th.ink : th.lab);
  txt(c, x, s.name, r.left() + 5, r.centerY(), 10.5f, v > 0.004f || hot(p) ? th.ink : th.lab, kLeft, r.width() - w - 16);
  const Part q = (Part)(Pre0 + row);
  cap(lit, c, x, rect(q), "P", s.pre, hot(q), false, 0, 9.5f);
}

void TrackStrip::drawMaster(SkCanvas* c, const Ctx& x, Lit& lit) {
  const Theme& th = x.th;
  const SkRect r = fLoudBox;
  const bool heard_ = fLufs > -69;
  value(c, x, heard_ ? decimals(fLufs, 1) : "–", heard_ ? "LUFS" : " LUFS", r.left(), r.top() + 11, 19, kLeft, th.ink);
  const SkRect b = SkRect::MakeXYWH(r.left(), r.top() + 27, r.width(), 4);
  auto at = [&](float l) { return std::clamp((l + 36) / 36, 0.f, 1.f) * b.width(); };
  c->drawRect(b, fill(th.well));
  if (heard_) bar(c, b.left(), b.top(), at(fLufs), b.height(), fLufs > fTarget + 1 ? th.warn : th.ok);
  bar(c, b.left() + at(fTarget) - 0.75f, b.top() - 2, 1.5f, 8, th.ink);
  txt(c, x, "Target " + decimals(fTarget, 0), r.left(), r.top() + 42, 10, th.lab);
  if (fRange > 0) txt(c, x, "Range " + decimals(fRange, 0), r.right(), r.top() + 42, 10, th.lab, kRight);
  static const char* names[3] = {"Mono", "Dim", "L/R"};
  for (int i = 0; i < 3; ++i) cap(lit, c, x, rect((Part)(CheckMono + i)), names[i], checkOn && checkOn(i), hot((Part)(CheckMono + i)), false, th.warn, 10.5f);
}

void TrackStrip::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  const float rad = cardCorner(12);
  const SkRRect rr = SkRRect::MakeRectXY(b, rad, rad);
  const bool live = fIndex >= 0;
  const SkColor col = fMaster ? th.lab : live ? th.trackCol(fColor) : th.dis;
  c->drawRRect(rr, fill(cardBody(pageC(0xff1a1c22))));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), stroke(cardEdge(pageC(0x16ffffff)), 1));
  Lit lit(this, c, x);
  if (fCovered) {  // the Mixer's Blind test: volume, pan, mute and solo would say which mix is on (mixer/blind.h)
    lit.ready();
    if (!fSlim) txt(c, x, fName, 24, 18, 13, th.ink, kLeft, 100, true);
    txt(c, x, fSlim ? "Blind" : "Blind test", b.centerX(), b.centerY() - 8, 12, th.ink, kMiddle, b.width() - 8, true);
    txt(c, x, "covered", b.centerX(), b.centerY() + 8, 11, th.lab, kMiddle, b.width() - 8);
    return;
  }
  const bool arm = shows(Rec) && armed && armed();  // the lamp and the face read the same state
  const int mon = shows(MonOff) && listens ? listens() : 0;
  const bool heard = mon == 2 || (mon == 1 && hears && hears());
  const Part plays = !fFxOn && fHasFx ? Dry : fB ? B : A;
  if (fMute) lit.lamp(rect(Mute), kMute);
  if (fSolo) lit.lamp(rect(Solo), kSolo);
  if (arm) lit.lamp(rect(Rec), kRecord);
  if (heard) lit.lamp(rect((Part)(MonOff + mon)), kMonitor);
  if (fPhase) lit.lamp(rect(Phase), th.onTop);
  if (fAuto.on) lit.lamp(rect(AutoGain), th.onTop);
  if (live) lit.lamp(rect(plays), th.onTop);
  if (live && fHasFx && even && even()) lit.lamp(rect(Even), th.onTop);  // "=": on, so it shines like A and B beside it (Ilja, 26 Dec 2026)
  for (int i = 0; i < sends(); ++i) if (fSends[(size_t)i].pre) lit.lamp(rect((Part)(Pre0 + i)), th.onTop);
  if (fMaster) for (int i = 0; i < 3; ++i) if (checkOn && checkOn(i)) lit.lamp(rect((Part)(CheckMono + i)), th.warn);
  if (fLamp > 0 && !fSlim) lit.lamp(SkRect::MakeLTRB(fLevel.left(), fLevel.bottom() - fLamp * kLampStep, fLevel.right(), fLevel.bottom()), col);
  lit.ready();
  lit.halo(b);

  if (fSlim) {
    const SkRect k = rect(Slim);
    c->drawRRect(cornered(k, 3), fill(hot(Slim) ? mix(col, th.ink, 0.88f) : col));
    lit.edge(k, 2);
    txt(c, x, fMaster ? "M" : live ? std::to_string(fIndex + 1) : "–", k.centerX(), k.centerY(), 12, inkOn(col), kMiddle, k.width() - 4, true);
  } else {
    c->drawCircle(14, 18, 4.5f, fill(col));
    txt(c, x, fName, 24, 18, 13, th.ink, kLeft, rect(Name).right() - 26, true);
    const SkRect s = rect(Slim);  // a panel with its narrow side filled
    const SkColor k = hot(Slim) ? th.ink : th.lab;
    c->drawRect(SkRect::MakeXYWH(s.centerX() - 4.5f, s.centerY() - 4, 9, 8), stroke(k, 1.2f));
    bar(c, s.centerX() - 4.5f, s.centerY() - 4, 3.2f, 8, k);
    if (const SkRect o = rect(Out); !o.isEmpty()) {
      cap(lit, c, x, o, "", false, hot(Out), false);
      c->drawCircle(o.left() + 8, o.centerY(), 2.3f, fill(fOutColor ? th.trackCol(fOutColor) : th.lab));
      txt(c, x, fOut, o.left() + 13.5f, o.centerY(), 10.5f, th.ink, kLeft, o.width() - 25);
      drop(c, o.right() - 7, o.centerY(), th.lab);
    }
  }
  if (!c->quickReject(SkRect::MakeLTRB(0, 28, rect(Fader).right(), b.bottom()))) drawLevel(c, x, lit);
  if (shows(Mute)) {
    cap(lit, c, x, rect(Mute), "M", fMute, hot(Mute), !live, kMute);
    cap(lit, c, x, rect(Solo), "S", fSolo, hot(Solo), !live, kSolo);
  }
  if (const SkRect r = rect(Rec); !r.isEmpty()) {
    cap(lit, c, x, r, "", arm, hot(Rec), !live, kRecord);
    c->drawCircle(r.centerX(), r.centerY(), 3.7f, fill(!live ? th.dis : arm ? SK_ColorWHITE : litColor(th, kRecord)));
  }
  if (const SkRect first = rect(MonOff); !first.isEmpty()) {  // headphones and Off | Auto | In: the tab is lit while the input is heard
    const SkRect in = rect(MonIn), w = SkRect::MakeLTRB(first.left() - 1, first.top() - 1, in.right() + 1, in.bottom() + 1);
    c->drawRRect(cornered(w, 3), fill(th.well));
    lit.screen(w, 2);
    const float cx = first.left() - 9, cy = first.centerY();
    const SkColor k = heard ? litColor(th, kMonitor) : th.lab;
    SkPathBuilder arc;
    arc.addArc(SkRect::MakeLTRB(cx - 4, cy - 3.6f, cx + 4, cy + 4.4f), 180, 180);
    c->drawPath(arc.detach(), stroke(k, 1.3f));
    bar(c, cx - 5, cy + 0.2f, 2.2f, 3.8f, k);
    bar(c, cx + 2.8f, cy + 0.2f, 2.2f, 3.8f, k);
    static const char* names[3] = {"Off", "Auto", "In"};
    for (int i = 0; i < 3; ++i) {
      const SkRect r = rect((Part)(MonOff + i));
      // the chosen tab: lit while heard; Off, and Auto that waits, only stand out
      const bool sel = mon == i, on = sel && heard;
      cap(lit, c, x, r, "", sel, hot((Part)(MonOff + i)), false, on ? kMonitor : th.btnTopHi, 10);
      const SkColor ink = on ? inkOn(litColor(th, kMonitor)) : sel && i == 1 ? litColor(th, kMonitor) : sel ? th.ink : th.lab;
      txt(c, x, names[i], r.centerX(), r.centerY(), 10, ink, kMiddle, r.width() - 2, true);
    }
  }
  if (fSlim) return;
  if (fMaster) drawMaster(c, x, lit);
  if (const SkRect r = rect(BassMono); !r.isEmpty()) {
    const bool on = bassOn();
    txt(c, x, "Bass mono", r.left(), r.centerY() - 1.5f, 9.5f, hot(BassMono) ? th.ink : th.lab);
    value(c, x, textOf(BassMono), on ? "Hz" : "", r.right(), r.centerY() - 1.5f, 10, kRight, on ? th.ink : th.lab);
    bar(c, r.left(), r.bottom() - 2, r.width(), 2, th.strip);
    if (on) {
      const float w = r.width() * bassPos(bassHz());
      bar(c, r.left(), r.bottom() - 2, w, 2, th.accent);
      bar(c, r.left() + w - 0.75f, r.bottom() - 4, 1.5f, 4, th.ink);
    }
  }
  if (fMaster) return;
  if (const SkRect r = rect(Input); !r.isEmpty()) {
    cap(lit, c, x, r, "", false, hot(Input), false);
    txt(c, x, input ? input() : std::string("1"), r.centerX() - 4, r.centerY(), 10, th.ink, kMiddle, r.width() - 11);
    drop(c, r.right() - 6, r.centerY(), th.lab);
  }
  if (const SkRect r = rect(Gain); !r.isEmpty()) {
    const float v = (float)(trim() + 24) / 48;
    slider(lit, c, x, r, 0.5f, v, withAlpha(th.accentFill, hot(Gain) ? 0.85f : 0.72f));
    bar(c, r.centerX() - 0.5f, r.top(), 1, r.height(), withAlpha(th.ink, 0.25f));
    txt(c, x, "Gain", r.left() + 5, r.centerY(), 10.5f, th.ink);
    value(c, x, textOf(Gain), "", r.right() - 4, r.centerY(), 10, kRight, th.ink);
    const SkRect a = rect(AutoGain);
    cap(lit, c, x, a, "Auto", fAuto.on, hot(AutoGain), !live, 0, 10);
    if (fAuto.on) bar(c, a.left(), a.bottom() - 2, a.width() * (float)std::min(1.0, fAuto.secs / kListen), 2, inkOn(litColor(th, 0)));
    cap(lit, c, x, rect(Phase), "\xC3\x98", fPhase, hot(Phase), !live, 0, 11);
  }
  for (int i = 0; i < sends(); ++i) drawSend(c, x, lit, i);
  if (const SkRect r = rect(NewSend); !r.isEmpty()) {
    cap(lit, c, x, r, "", false, hot(NewSend), false);
    txt(c, x, "+ Send to a new return", r.left() + 6, r.centerY(), 10.5f, th.lab, kLeft, r.width() - 10);
  }
  if (const SkRect r = rect(Dry); !r.isEmpty()) {  // one switch: what you hear of the devices
    const SkRect w = SkRect::MakeLTRB(r.left() - 1, r.top() - 1, rect(B).right() + 1, r.bottom() + 1);
    c->drawRRect(cornered(w, 3), fill(th.well));
    lit.screen(w, 2);
    const Part to = fMoved && fDrag == A ? B : fMoved && fDrag == B ? A : None;
    cap(lit, c, x, r, "Dry", live && plays == Dry, hot(Dry), !live || !fHasFx, 0, 11);
    for (Part p : {A, B}) {
      cap(lit, c, x, rect(p), p == to ? "Copy" : p == A ? "A" : "B", live && plays == p, hot(p) || p == to, !live, 0, 11);
      if (p == to) c->drawRRect(cornered(rect(p).makeInset(0.5f, 0.5f), 3), stroke(th.ink, 1));
    }
    cap(lit, c, x, rect(Even), "=", live && even && even(), hot(Even), !live || !fHasFx, 0, 12);
  }
}

}  // namespace fn::dev
