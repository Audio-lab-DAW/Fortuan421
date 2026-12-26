// Fortuan Native: a channel's stereo picture and its pan as one part (Ilja, 25 Dec 2026). The pan is a line inside the
// picture, from top to bottom, with a small foot. Drag sideways for the pan, up and down for the width; a double-click goes
// back to the middle. The value stands in the free corner while it is changed, and never for the middle.
//
// The ghost: while automation or a modulator moves the pan, a flat, very faint band runs from the line to where it was a
// moment ago. The faster the pan moves, the longer it is. It moves with the levels (MixerStrip::meter), so it has no
// clock of its own, and a pan that stands still draws nothing.
//
// Kinds (Settings > Mixer > Pan control): 1 the line inside, 4 a slider under the picture, 5 an arc, 6 a bar as wide as the
// sound, 2 and 3 a half and a full dial.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "mixer/mixer.h"
#include "mixer/pic_view.h"
#include "mixer/strip_draw.h"

namespace fn::ui {
using namespace strip;

namespace {
constexpr double kGhostSec = 0.24;  // the ghost reaches back this far
constexpr float kUnder = 11;        // the slider's room under the picture

float spotX(const SkRect& b, double pan) { return b.centerX() + (float)std::clamp(pan, -1.0, 1.0) * (b.width() / 2 - 4); }
}  // namespace

SkRect MixerStrip::panScreen() const {
  if (fPan.isEmpty()) return fPan;
  const int k = panKind();
  if (k == 1) return fPan;
  return k == 4 ? SkRect::MakeLTRB(fPan.left(), fPan.top(), fPan.right(), fPan.bottom() - kUnder) : SkRect::MakeEmpty();
}

double MixerStrip::panShown() const {
  const song::Track* t = trk();
  if (!t) return 0;
  if (fLivePan > -2) return fLivePan;
  const ArrangeScreen* A = fP->screen();
  if (fPanMoves && A->playing()) {
    if (const song::ModReach m = A->knobLook("t:" + t->id + ":pan").mod; m.shown) return std::clamp(m.now * 2 - 1, -1.0, 1.0);
    return A->panNow(*t);
  }
  return A->panNow(*t);
}

double MixerStrip::wideNow() const {
  if (fLiveWide >= 0) return fLiveWide;
  const song::Track* t = trk();
  if (!t) return 1;
  if (!t->split) return 1 - std::fabs(t->pan);
  return std::fabs(song::panSide(t->panR, t->pan) - song::panSide(t->panL, t->pan)) / 2;
}

void MixerStrip::placeNow(double& mid, double& wide) const {
  const song::Track* t = trk();
  mid = t && t->split ? t->panMid() : panShown();
  wide = wideNow();
}

void MixerStrip::wideDown(float y) {
  const song::Track* t = trk();
  fDownY = y;
  fWide0 = (float)wideNow();
  fWideMid = (float)t->panMid();
}

void MixerStrip::setWide(double w, bool done) {
  if (!trk() || (done && fLiveWide < 0)) return;
  MixerPanel* P = fP;
  P->holdStrips = true;  // the song changes under the hand: keep this strip alive
  const int phase = done ? 2 : fLiveWide < 0 ? 0 : 1;
  w = std::clamp(w, 0.0, 1.0 - std::fabs(fWideMid));
  fLiveWide = done ? -1 : w;
  P->screen()->moveWidth(fTrack, fWideMid, w, phase);
  P->holdStrips = false;
  if (done) P->noteStep();
}

// the pan as it was in the last moments. Asked with every look at the levels, and once more after it came to rest
void MixerStrip::panStep() {
  if (!fPanMoves || !fP->screen()->playing()) {
    if (!fPanWas.empty()) { fPanWas.clear(); fPanSeen = -9; invalidate(fPan); }
    return;
  }
  const double t = now();
  const float p = (float)panShown();
  if (!fPanWas.empty() && t <= fPanWas.back().t) return;
  auto spread = [&] { float a = 1, b = -1; for (const PanAt& q : fPanWas) { a = std::min(a, q.pan); b = std::max(b, q.pan); } return b - a; };
  const bool moved = spread() > 0.004f;
  fPanWas.push_back({t, p});
  while (fPanWas.size() > 2 && fPanWas[1].t < t - kGhostSec) fPanWas.erase(fPanWas.begin());
  const bool moves = spread() > 0.004f;
  if (!moves && !moved) fPanLo = fPanHi = p;  // it rests: the way it goes begins anew
  fPanLo = std::min(fPanLo, p);
  fPanHi = std::max(fPanHi, p);
  if (moves || moved || std::fabs(p - fPanSeen) > 0.004f) { fPanSeen = p; invalidate(fPan); }
  if (moves) wakeAt(t + 0.1);  // no more levels may come: then this looks once more
}

void MixerStrip::wake(double) { panStep(); }

void MixerStrip::paintGhost(SkCanvas* c, const Ctx& x, const SkRect& box, float pan) const {
  const int g = fP->opts.ghost;
  if (g == MixerOpts::kGhostOff || fPanWas.size() < 2 || fDrag == Pan) return;
  const song::Track* t = trk();
  const SkColor col = g == MixerOpts::kGhostColour && t ? shownCol(t->color) : x.th.light ? SK_ColorBLACK : SK_ColorWHITE;
  auto band = [&](float a, float b, float alpha) {
    if (std::fabs(a - b) > 0.4f) c->drawRect(SkRect::MakeLTRB(std::min(a, b), box.top() + 1, std::max(a, b), box.bottom() - 1), fillP(withAlpha(col, alpha)));
  };
  if (g == MixerOpts::kGhostPath) { band(spotX(box, fPanLo), spotX(box, fPanHi), 0.03f); return; }
  const float d = fPanWas.front().pan - pan, to = std::clamp(pan + d * (1 + std::min(0.8f, std::fabs(d) * 1.6f)), fPanLo, fPanHi);
  const float a = spotX(box, pan), b = spotX(box, to);
  if (g != MixerOpts::kGhostFading) { band(a, b, g == MixerOpts::kGhostColour ? 0.1f : 0.042f); return; }
  for (int i = 0; i < 6; ++i) band(a + (b - a) * i / 6, a + (b - a) * (i + 1) / 6, 0.075f * (1 - i / 6.f));
}

void MixerStrip::paintPanGround(SkCanvas* c, const Ctx& x) {
  if (fPan.isEmpty()) return;
  if (fPanPlain) {  // under the large stereoscope: a plain line with its middle marked
    c->drawRect(SkRect::MakeLTRB(fPan.left() + 3, fPan.centerY() - .5f, fPan.right() - 3, fPan.centerY() + .5f), fillP(pageC(0xff2a2e37)));
    c->drawRect(SkRect::MakeXYWH(fPan.centerX() - .5f, fPan.centerY() - 2, 1, 4), fillP(pageC(0xff6f7482)));
    return;
  }
  const SkRect s = panScreen();
  if (s.isEmpty()) return;
  // the stereo picture inside is a child view, its lines are drawn here (once per size, see PicView)
  const float rad = corner(3, kCtlR);
  c->drawRRect(SkRRect::MakeRectXY(s, rad, rad), fillP(pageC(kWell)));
  if (!x.th.flat) c->drawRRect(SkRRect::MakeRectXY(s.makeInset(.5f, .5f), rad, rad), strokeP(pageC(kWellLine)));
  PicView::Look l;
  l.scope = std::clamp(fP->opts.scope, 0, PicView::kScopes - 1);
  l.inPan = true;
  const SkRect in = s.makeInset(2, 2);
  c->save();
  c->translate(in.left(), in.top());
  PicView::drawGround(c, x, l, in.width(), in.height());
  c->restore();
}

void MixerStrip::paintPan(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const song::Track* t = trk();
  if (!t) return;
  const float pan = fPanSeen > -2 && fDrag != Pan ? fPanSeen : (float)panShown();
  const bool held = fDrag == Pan;
  const SkColor ink = held ? th.accent : pageC(0xffeef0f4), col = shownCol(t->color), quiet = pageC(0xff5a5f6b);
  const int kind = panKind();
  const SkRect s = panScreen();
  if (!s.isEmpty() && !fPanPlain) paintGhost(c, x, s, pan);
  if (kind == 1 && t->split && fPanAxis != 2) {
    SplitPan::Sides q = fP->screen() ? fP->screen()->sidesNow(*t) : SplitPan::Sides{t->panL, t->panR};
    if (fLivePan > -2) q = {song::panSide(t->panL, fLivePan), song::panSide(t->panR, fLivePan)};
    SplitPan::draw(c, x, fPan, q, fSplit.held(fTrack));
    return;
  }
  // how wide it is shown: a full width needs no sign
  const double mid = t->split ? t->panMid() : pan, wide = wideNow();
  const auto foot = [&](float px, float bottom, float half, float up) {
    SkPathBuilder p;
    p.moveTo(px, bottom - up).lineTo(px + half, bottom).lineTo(px - half, bottom).close();
    c->drawPath(p.detach(), fillP(ink));
  };
  if (kind == 1 || kind == 4) {
    if (kind == 1 && fPanPlain) {
      const float cx = std::round(spotX(fPan, pan));
      c->drawRect(SkRect::MakeXYWH(cx - 1, fPan.centerY() - 3, 2, 6), fillP(ink));
    } else {
      const float at = std::floor(spotX(s, mid)) + 0.5f;
      if (held && fPanAxis == 2) c->drawRect(SkRect::MakeLTRB(spotX(s, mid - wide), s.top() + 1, spotX(s, mid + wide), s.bottom() - 1), fillP(withAlpha(th.accent, 0.22f)));
      if (kind == 1) {
        for (float yy : {s.top() + 1, s.bottom() - 4}) c->drawRect(SkRect::MakeXYWH(s.centerX() - .5f, yy, 1, 3), fillP(quiet));  // the middle
        c->drawRect(SkRect::MakeLTRB(at - .5f, s.top() + 1, at + .5f, s.bottom() - 2), fillP(ink));
        foot(at, s.bottom() - 1, 3.2f, 4.5f);
      } else {
        const float y = fPan.bottom() - 8;
        c->drawRect(SkRect::MakeLTRB(fPan.left() + 4, y - .75f, fPan.right() - 4, y + .75f), fillP(quiet));
        for (int i = -2; i <= 2; ++i) c->drawRect(SkRect::MakeXYWH(spotX(fPan, i / 2.0) - .5f, y, 1, i ? 3 : 5), fillP(quiet));
        SkPathBuilder p;
        p.moveTo(at, y - 4).lineTo(at + 4.5f, y + 1).lineTo(at + 4.5f, y + 6).lineTo(at - 4.5f, y + 6).lineTo(at - 4.5f, y + 1).close();
        c->drawPath(p.detach(), fillP(ink));
      }
    }
  } else if (kind == 5) {  // the arc: the coloured part is as wide as the sound
    const SkPoint o{fPan.centerX(), fPan.bottom() - 3};
    const float R = std::min(fPan.height() - 7, fPan.width() / 2 - 4), turn = 75;
    auto deg = [&](double v) { return 270 + (float)std::clamp(v, -1.0, 1.0) * turn; };
    auto on = [&](double v, float q) { const double a = deg(v) * 3.14159265 / 180; return SkPoint{o.x() + q * (float)std::cos(a), o.y() + q * (float)std::sin(a)}; };
    const SkRect ring = SkRect::MakeLTRB(o.x() - R, o.y() - R, o.x() + R, o.y() + R);
    const float a = deg(mid - wide), b = deg(mid + wide);
    c->drawArc(ring.makeInset(3, 3), a, std::max(2.f, b - a), true, fillP(withAlpha(col, 0.28f)));
    c->drawArc(ring, deg(-1.1), 2.2f * turn, false, strokeP(quiet, 1.3f));
    for (double v : {-1., -.5, 0., .5, 1.}) c->drawLine(on(v, R), on(v, R + (v == 0 ? 4 : 3)), strokeP(quiet));
    c->drawLine(on(pan, 5), on(pan, R + 2), strokeP(ink, 2));
    c->drawCircle(o, 2.5f, fillP(ink));
  } else if (kind == 6) {  // a bar as wide as the sound
    const float y = fPan.centerY() - 1;
    c->drawRect(SkRect::MakeLTRB(fPan.left(), y - 4, fPan.right(), y + 4), fillP(pageC(kWell)));
    paintGhost(c, x, SkRect::MakeLTRB(fPan.left(), y - 5, fPan.right(), y + 5), pan);
    c->drawRect(SkRect::MakeLTRB(spotX(fPan, mid - wide), y - 4, std::max(spotX(fPan, mid + wide), spotX(fPan, mid - wide) + 2), y + 4), fillP(withAlpha(col, 0.55f)));
    for (int i = -2; i <= 2; ++i) c->drawRect(SkRect::MakeXYWH(spotX(fPan, i / 2.0) - .5f, y + 5, 1, i ? 2 : 4), fillP(quiet));
    const float at = spotX(fPan, mid);
    c->drawRect(SkRect::MakeLTRB(at - 1.5f, y - 7, at + 1.5f, y + 7), fillP(ink));
  } else {  // a dial with a small marker where the sound really sits (green = in the centre)
    const bool full = kind == 3;
    const float r = full ? 11 : 17, turn = full ? 135 : 90;
    const SkPoint o{fPan.centerX(), full ? fPan.centerY() + 1 : fPan.bottom() - 2};
    capDial(c, th, o, r / 12.6f * 30, (pan + 1) / 2, 270 - turn, 270 + turn, 0.5f, col, ink, !full);  // it goes both ways: the arc begins at the top
    auto on = [&](double v, float q) { const double a = v * turn * 3.14159265 / 180; return SkPoint{o.x() + q * (float)std::sin(a), o.y() - q * (float)std::cos(a)}; };
    if (fBal > -2) c->drawCircle(on(fBal, r + 4), 1.8f, fillP(std::fabs(fBal) < 0.05f ? th.ok : th.warn));
  }
  if (!held) return;
  // the value, in the corner the line is not in; the middle needs none
  std::string v;
  if (fPanAxis == 2) v = std::to_string((int)std::lround(wide * 100)) + "%";
  else if (std::lround(pan * 50) != 0) v = panNumber(pan);
  if (v.empty()) return;
  const SkRect b = s.isEmpty() ? fPan : s;
  const float w = txtW(x, v, 9, false, true), nx = mid < 0 ? b.right() - 3 - w : b.left() + 3;
  c->drawRect(SkRect::MakeLTRB(nx - 1, b.top() + 2, nx + w + 1, b.top() + 12), fillP(withAlpha(pageC(kWell), 0.7f)));
  drawTxt(c, x, v, nx, b.top() + 10, 9, withAlpha(inkC(), 0.75f), 40, false, true);
}

}  // namespace fn::ui
