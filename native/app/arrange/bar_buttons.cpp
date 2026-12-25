#include "arrange/bar_buttons.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/safe_text.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
constexpr float kH = 16;  // the picture's height
constexpr int kSide = 32;  // the level beside the three sliders: 16 points in half points
constexpr int kLine = 88;  // the level line: 44 points in half points, -40..0 dB, so that every beat is seen to move
constexpr SkColor kLevel = 0xff3ecf8e, kLoud = 0xfff5c84c, kOver = 0xffff6b6b;

int steps(float peak, float n, float dB = 48) {  // -dB..0 in whole steps
  return peak < 1e-4f ? 0 : (int)std::lround(std::clamp((20 * std::log10(peak) + dB) / dB, 0.f, 1.f) * n);
}
bool fall(int& now, int to, int by = 2) {  // up at once, down `by` a step, and to nothing at once in silence
  const int v = to == 0 ? 0 : std::max(to, now - by);
  if (v == now) return false;
  now = v;
  return true;
}
void round(SkCanvas* c, const SkRect& r, float rad, SkColor col) {
  SkPaint p = fillP(col);
  p.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), p);
}
}  // namespace

// ============================================================================================ Mixer

MixerButton::MixerButton(ArrangeScreen* s, std::function<void()> click) : WebButton("Mixer", nullptr, std::move(click)), fS(s) {
  showText = false;
  outset = kPeek + 3;  // the sheet that peeks out over it
}

void MixerButton::hoverChanged() {
  WebButton::hoverChanged();
  if (hovered() && enabled() && fMove == SlidersMove::None) begin(SlidersMove::Hover);
  const bool out = hovered() && enabled() && !(onFn ? onFn() : fOn);  // the open Mixer has nothing left to show
  if (!fPeek.aim(out ? 1.f : 0.f, out ? 0.2 : 0.16)) return;
  if (Tween::instant) { fPeek.end(); invalidate(); return; }
  animate();
}

bool MixerButton::tick(double now) {
  fNow = now;
  const bool peeked = fPeek.w.running(now) || fPeek.pend, run = fPeek.step(now), moves = stepSliders(now);
  if (peeked || run) invalidate();
  return run || moves;
}

void MixerButton::stilled() {
  fPeek.end();
  fMove = SlidersMove::None;
  for (int i = 0; i < 3; ++i) fFollow[i] = 0, fHold[i] = -1;
  fLast = fDrawn = -1;
}

void MixerButton::begin(SlidersMove m) {
  if (look != Look::Sliders || Tween::instant || !window()) return;
  if (m == SlidersMove::Hover && MovingButton::calm) return;
  fMove = m;
  fMoveAt = -1;
  fT = 0;
  animate();
}

void MixerButton::windowMoved(bool open) { begin(open ? SlidersMove::Open : SlidersMove::Close); }

void MixerButton::faderMoved(int track, int tracks, float pos) {
  if (look != Look::Sliders || Tween::instant || !window()) return;
  const int one = track < 0 ? -1 : std::clamp(track * 3 / std::max(tracks, 1), 0, 2);
  for (int i = 0; i < 3; ++i)
    if (one < 0 || one == i) fPos[i] = std::clamp(pos, 0.f, 1.f), fHold[i] = 0;
  animate();
}

bool MixerButton::stepSliders(double now) {
  const float dt = fLast < 0 ? 0.f : (float)std::min(now - fLast, 0.1);
  fLast = now;
  const bool was = fMove != SlidersMove::None;
  if (was) {
    if (fMoveAt < 0) fMoveAt = now;
    fT = (float)(now - fMoveAt);
    if (fT >= slidersLength(fMove)) fMove = SlidersMove::None;
  }
  bool busy = fMove != SlidersMove::None, follows = false;
  for (int i = 0; i < 3; ++i) {
    if (fHold[i] == 0) fHold[i] = now + 0.7;
    const bool with = fHold[i] > now;
    if (!with) fHold[i] = -1;
    follows = follows || with || fFollow[i] > 0;
    fFollow[i] = std::clamp(fFollow[i] + (with ? dt / 0.09f : -dt / 0.3f), 0.f, 1.f);
    busy = busy || with || fFollow[i] > 0;
  }
  if (!busy) { fLast = fDrawn = -1; if (was || follows) invalidate(slidersBox()); return false; }
  if (fDrawn < 0 || now - fDrawn >= 0.03) { fDrawn = now; invalidate(slidersBox()); }
  return true;
}

SlidersPose MixerButton::pose() const {
  SlidersPose p = slidersAt(fMove, fT);
  for (int i = 0; i < 3; ++i) {
    const float k = fFollow[i] * fFollow[i] * (3 - 2 * fFollow[i]);
    p.y[i] += (SlidersPose::kDown + (SlidersPose::kUp - SlidersPose::kDown) * fPos[i] - p.y[i]) * k;
    p.bend *= 1 - k;
  }
  return p;
}

// the picture's place; the level stands right of it
SkRect MixerButton::slidersBox() const {
  const SkRect b = bounds();
  return SkRect::MakeXYWH(std::round(b.centerX() - 15), std::round(b.centerY() - 9), 22, 18);
}

MixerButton::Look MixerButton::lookOf(const std::string& id) {
  return id == "bars" ? Look::Bars : id == "volume" ? Look::Volume : id == "faders" ? Look::Faders : id == "line" ? Look::Line : Look::Sliders;
}

void MixerButton::setLook(Look l) {
  if (l == look) return;
  stilled();
  look = l;
  for (int& v : fPx) v = 0;
  for (int& v : fLr) v = 0;
  invalidate();
}

float MixerButton::room(bool narrow) const {
  if (look == Look::Sliders) return narrow ? 40 : 48;
  if (look == Look::Line) return narrow ? 46 : 58;  // the name stays
  if (look == Look::Volume) return narrow ? 48 : 88;
  return narrow ? 38 : 76;
}

bool MixerButton::scroll(const ScrollEvent& e, SkPoint) { fS->nudgeMaster(e.dy); invalidate(); return true; }
void MixerButton::wake(double) { fS->settleMaster(); invalidate(); }

void MixerButton::levels(const std::vector<song::Meter>& t, float l, float r) {
  if (look == Look::Volume) return;
  bool moved = false;
  if (look == Look::Sliders) {
    moved = fall(fLr[0], steps(l, kSide, 40));
    moved = fall(fLr[1], steps(r, kSide, 40)) || moved;
  } else if (look == Look::Line) {
    moved = fall(fLr[0], steps(l, kLine, 40), 4);
    moved = fall(fLr[1], steps(r, kLine, 40), 4) || moved;
  } else {
    float pk[kGroups] = {0, 0, 0, 0};
    for (size_t i = 0; i < t.size(); ++i) { float& p = pk[i * kGroups / t.size()]; p = std::max({p, t[i].l, t[i].r}); }
    for (int g = 0; g < kGroups; ++g) moved = fall(fPx[g], steps(pk[g], kH)) || moved;
  }
  if (!moved) return;
  if (look == Look::Sliders) { const SkRect s = slidersBox(); invalidate(SkRect::MakeXYWH(s.right() + 2, s.top(), 8, s.height())); return; }
  if (look != Look::Line) { invalidate(); return; }
  // The two fine lines only. The whole button was asked for 30 times a second, and its area has the room over it for the
  // sheet that peeks out, which reaches out of the bar (benchmark B1, 24 Dec 2026).
  const SkRect b = bounds();
  const float w = std::min(44.f, b.width() - 8), x0 = std::round(b.centerX() - w / 2);
  invalidate(SkRect::MakeXYWH(x0 - 1, b.centerY() + 4.5f, w + 2, 7));
}

void MixerButton::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  if (const float t = std::clamp(fPeek.at(fNow), 0.f, 1.f); t > 0.01f) {
    // the Mixer window's top edge, with the caps of a few faders: it comes up from behind the button's group
    const float e = t * t * (3 - 2 * t), h = kPeek * e, y0 = -1;
    c->save();
    c->clipRect(SkRect::MakeLTRB(b.left(), y0 - kPeek - 1, b.right(), y0));
    const SkRect sheet = SkRect::MakeLTRB(b.left() + 5, y0 - h, b.right() - 5, y0 + 4);
    c->drawRRect(SkRRect::MakeRectXY(sheet, ctlCorner(4), ctlCorner(4)), fillP(pageC(0xff3b3d46)));
    static const float kCaps[7] = {0.55f, 0.8f, 0.4f, 0.7f, 0.9f, 0.5f, 0.65f};
    const float w = 3, step = 6, x0 = std::round(sheet.centerX() - (6 * step + w) / 2);
    for (int i = 0; i < 7; ++i) {
      const float ch = std::max(1.f, (h - 2) * kCaps[i]);
      c->drawRect(SkRect::MakeXYWH(x0 + i * step, y0 - ch, w, ch), fillP(pageC(0xff8d919d)));
    }
    c->restore();
  }
  WebButton::paint(c, x);
  const bool on = onFn ? onFn() : fOn;
  const bool flat = x.th.flat;
  const SkColor text = flat ? (on ? x.th.onAccent : x.th.ink) : on ? pageC(onInk) : pageC(textInk);
  const SkColor quiet = flat && on ? withAlpha(x.th.onAccent, 0.3f) : pageC(SkColorSetARGB(46, 255, 255, 255));
  const int weight = flat && !on ? 400 : 600;
  const float cy = b.centerY(), top = std::round(cy - kH / 2);
  auto word = [&](const std::string& s, float at, float y, float size, SkColor col) { utf8::draw(c, s, at, y, x.text.inter(weight, size), fillP(col)); };
  if (look == Look::Sliders) {
    const SkRect s = slidersBox();
    if (!drawWorn(c, worn, SkRect::MakeXYWH(s.left() - 1, cy - 8, s.width() + 2, 16), text)) drawSliders(c, SkRect::MakeXYWH(s.left(), cy - 8, s.width(), 16), pose(), text);
    for (int k = 0; k < 2; ++k) {  // the master's left and right level beside them
      const float l = s.right() + 3 + k * 3.f, h = fLr[k] * kH / kSide;
      round(c, SkRect::MakeXYWH(l, top, 2, kH), 1, quiet);
      if (h > 0) round(c, SkRect::MakeLTRB(l, top + kH - h, l + 2, top + kH), 1, fLr[k] >= kSide ? kOver : fLr[k] > kSide * 0.925f ? kLoud : kLevel);
    }
    return;
  }
  if (look == Look::Line) {
    // the name, and the master's left and right level as two fine lines under it
    word(fLabel->text(), std::round(b.centerX() - utf8::width(x.text.inter(weight, 11), fLabel->text()) / 2), cy + 1.5f, 11, text);
    const float w = std::min(44.f, b.width() - 8), l = std::round(b.centerX() - w / 2);
    for (int k = 0; k < 2; ++k) {
      const float y = cy + 5.5f + k * 3.f, h = 2, v = fLr[k] * w / kLine;
      round(c, SkRect::MakeXYWH(l, y, w, h), h / 2, quiet);
      if (v > 0) round(c, SkRect::MakeXYWH(l, y, v, h), h / 2, fLr[k] >= kLine ? kOver : fLr[k] > kLine * 0.925f ? kLoud : kLevel);
    }
    return;
  }
  if (look == Look::Volume) {
    // the master's volume is the button: the number the wheel changes
    char t[24];
    const double db = fS->song() ? fS->song()->masterDb : 0;
    if (db <= -60) std::snprintf(t, sizeof t, "-\u221e");
    else std::snprintf(t, sizeof t, "%s%.1f", db > 0.04 ? "+" : "", std::fabs(db) < 0.05 ? 0.0 : db);
    SkFont f = x.text.mono();
    f.setSize(11);
    f.setEmbolden(true);
    const float w = utf8::width(f, t);
    if (!small) word(fLabel->text(), 9, cy + 4, 11, text);
    utf8::draw(c, t, small ? std::round(b.centerX() - w / 2) : b.right() - 9 - w, cy + 4, f, fillP(on || flat ? text : pageC(0xffcfe6ff)));
    return;
  }
  const float left = small ? std::round(b.centerX() - 11) : 9;
  static constexpr float kCap[kGroups] = {.34f, .66f, .5f, .8f};
  for (int g = 0; g < kGroups; ++g) {
    const float h = (float)fPx[g];
    const SkColor col = fPx[g] >= (int)kH ? kOver : fPx[g] > 13 ? kLoud : kLevel;
    if (look == Look::Bars) {
      const SkRect r = SkRect::MakeXYWH(left + g * 6.f, top, 4, kH);
      round(c, r, 1.5f, quiet);
      if (h > 0) round(c, SkRect::MakeLTRB(r.left(), r.bottom() - h, r.right(), r.bottom()), 1.5f, col);
    } else {
      const float px = left + 2 + g * 6.f;
      round(c, SkRect::MakeXYWH(px - 0.75f, top, 1.5f, kH), 0.75f, quiet);
      if (h > 0) round(c, SkRect::MakeLTRB(px - 0.75f, top + kH - h, px + 0.75f, top + kH), 0.75f, col);
      round(c, SkRect::MakeXYWH(px - 2.5f, std::round(top + (1 - kCap[g]) * (kH - 3)), 5, 3), 1, text);
    }
  }
  if (!small) word(fLabel->text(), left + 29, cy + 4, 11, text);
}

// ============================================================================================ Capture

CaptureButton::CaptureButton(std::function<void()> click) : WebButton("", nullptr, std::move(click)) { showText = false; }

void CaptureButton::refresh() {
  if (!read || !window()) return;
  bool held = false;
  std::vector<BarNote> n = read(&held);
  auto same = [](const BarNote& a, const BarNote& b) { return a.a == b.a && a.b == b.b && a.p == b.p; };
  if (held) came();
  if (n.size() != fNotes.size() || !std::equal(n.begin(), n.end(), fNotes.begin(), same)) { fNotes = std::move(n); invalidate(); }
  if (held) wakeAt(window()->now() + 0.1);
}

void CaptureButton::listen() {
  if (fListens || !window() || !keeps || !inputPeak || keeps() != Input) return;
  if (inputPeak() >= kHeard) came();
  fListens = true;
  wakeAt(window()->now() + 0.2);
}

SkRect CaptureButton::signBox() const {
  const SkRect b = bounds();
  return SkRect::MakeXYWH(b.left() + 6, b.centerY() - kSignH / 2, signWidth(Sign::Reel, kSignH), kSignH);
}

bool CaptureButton::tick(double now) {
  if (std::exchange(fCame, false)) fUntil = now + kLast;
  if (now >= fUntil) { fRun.rest(); return fTurns = false; }
  if (fRun.step(now) && !Tween::instant) invalidate(signBox());
  return true;
}

void CaptureButton::paint(SkCanvas* c, const Ctx& x) {
  listen();  // shown again
  WebButton::paint(c, x);
  const SkRect b = bounds();
  const SkColor cyan = pageC(0xff4cc9f0);
  const SkRect sign = signBox();
  const SkColor signInk = fNotes.empty() ? pageC(0xff8a8e99) : cyan;
  if (!drawWorn(c, worn, sign, signInk)) drawSign(c, Sign::Reel, {sign.left(), sign.top()}, kSignH, signInk, fRun.turned());
  const SkRect r = SkRect::MakeLTRB(sign.right() + 5, b.top() + 5, b.right() - 7, b.bottom() - 5);
  if (fNotes.empty()) {  // nothing waits: a quiet line where the notes will be
    c->drawLine(r.left(), std::floor(r.centerY()) + 0.5f, r.right(), std::floor(r.centerY()) + 0.5f, lineP(pageC(SkColorSetARGB(38, 255, 255, 255))));
    return;
  }
  double a = fNotes[0].a, z = fNotes[0].b;
  int lo = 127, hi = 0;
  for (auto& n : fNotes) { a = std::min(a, n.a); z = std::max(z, n.b); lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
  const double span = std::max(2.0, z - a);                    // a first short note is not blown up to the full width
  const int rows = std::max(8, hi - lo + 1);                  // nor two neighbouring keys to the full height
  const float mid = (lo + hi) / 2.f, rh = r.height() / rows, h = std::clamp(rh, 1.5f, 2.5f);
  for (auto& n : fNotes) {
    const float x0 = r.left() + float((n.a - a) / span) * r.width(), x1 = std::max(x0 + 1.5f, r.left() + float((n.b - a) / span) * r.width() - 0.5f);
    const float y = r.centerY() - (n.p - mid) * rh;
    round(c, SkRect::MakeLTRB(x0, y - h / 2, std::min(x1, r.right()), y + h / 2), 0.75f, cyan);
  }
}

}  // namespace fn::ui
