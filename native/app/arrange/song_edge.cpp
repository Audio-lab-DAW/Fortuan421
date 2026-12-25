// Fortuan Native: what lies outside the song in the arrangement (see song_edge.h).
#include "arrange/song_edge.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/clip_look.h"
#include "arrange/draw_util.h"
#include "arrange/flat_clip.h"
#include "arrange/song_grid.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {

namespace {
constexpr float kFadeBars = 5;
const SkColor kWhite = SK_ColorWHITE;

SkPaint dash(SkColor col, float w = 1.3f) {
  SkPaint p = lineP(col, w);
  p.setAntiAlias(true);
  const SkScalar iv[] = {5, 4};
  p.setPathEffect(SkDashPathEffect::Make(iv, 0));
  return p;
}
// the ink of the grid outside the song: without the blue of the old look in the flat one
SkColor gridInk() { return flatLook() ? pageTheme().ink : 0xffc8cedc; }
float clipR() { return markCorner(4); }  // a clip's corner
SkPaint smooth(SkColor col, float w) { SkPaint p = lineP(col, w); p.setAntiAlias(true); return p; }
void dots(SkCanvas* c, const std::vector<SkPoint>& p, SkColor col, float size) {
  if (p.empty()) return;
  SkPaint q;
  q.setColor(col);
  q.setStrokeWidth(size);
  c->drawPoints(SkCanvas::kPoints_PointMode, {p.data(), p.size()}, q);
}
void lines(SkCanvas* c, const std::vector<SkPoint>& p, SkColor col, float w = 1) {
  if (!p.empty()) c->drawPoints(SkCanvas::kLines_PointMode, {p.data(), p.size()}, lineP(col, w));
}
}  // namespace

const std::vector<SongEdge::Style>& SongEdge::styles() {
  static const std::vector<Style> v = {{"fade", "Fade out"}, {"hatch", "Fine hatch"}, {"dots", "Dots"}, {"bars", "Dashed bar lines"}, {"cross", "Crosses"}, {"none", "Nothing"}};
  return v;
}

float SongEdge::xOf(double beat) const { return fT->xOf(beat); }
double SongEdge::beatAt(float x) const { return fT->beatAt(x); }

std::vector<std::pair<float, float>> SongEdge::rows(float ya, float yb) const {
  std::vector<std::pair<float, float>> r;
  song::Song* S = fS->song();
  for (size_t i = 0; S && i < S->tracks.size(); ++i) {
    if (S->tracks[i].hidden) continue;
    const float y = fS->rowTop((int)i) - fS->view().y0, h = fS->rowHeight((int)i);
    if (y <= yb && y + h >= ya) r.push_back({y, h});
  }
  return r;
}

// ================================================================================================== the grid

void SongEdge::grid(SkCanvas* c, const std::string& st, float xa, float xb, float ya, float yb, double origin) {
  if (st == "none" || xb <= xa || yb <= ya) return;
  const double ppb = fS->view().ppb;
  const SkColor ink = gridInk();
  int n = 1;
  while (n * 4 * ppb < 14) n *= 2;
  auto bar0 = [&](double step) { return origin + std::floor((beatAt(xa) - origin) / step) * step; };
  const double b1 = beatAt(xb);
  c->save();
  c->clipRect(SkRect::MakeLTRB(xa, ya, xb, yb));
  std::vector<SkPoint> P;
  if (st == "hatch") {
    const float s = 9, off = std::fmod(xOf(origin), s), hh = yb - ya;
    for (float x = std::floor((xa - hh - off) / s) * s + off; x < xb; x += s) { P.push_back({x, yb}); P.push_back({x + hh, ya}); }
    lines(c, P, withAlpha(ink, 0.075f));
  } else if (st == "bars") {
    const float y0 = ya - std::fmod(ya + fS->view().y0 + 9000, 9.f);
    for (double b = bar0(n * 4); b <= b1; b += n * 4)
      for (float x = std::floor(xOf(b)) + 0.5f, y = y0; y < yb; y += 9) { P.push_back({x, y}); P.push_back({x, y + 2}); }
    lines(c, P, withAlpha(ink, 0.2f));
  } else if (st == "cross") {
    int m = n;
    while (m * 4 * ppb < 44) m *= 2;
    for (double b = bar0(m * 4); b <= b1; b += m * 4) {
      const float x = std::floor(xOf(b)) + 0.5f;
      for (auto [y, h] : rows(ya, yb)) {
        const float yy = std::floor(y + h) + 0.5f;
        P.insert(P.end(), {{x - 4, yy}, {x + 5, yy}, {x, yy - 4}, {x, yy + 5}});
      }
    }
    lines(c, P, withAlpha(ink, 0.22f));
  } else {  // dots
    double q = 1;
    while (q * ppb < 12) q *= 2;
    q = std::min(q, n * 4.0);
    const auto R = rows(ya, yb);
    for (double b = bar0(q); b <= b1; b += q) {
      const float x = xOf(b);
      for (auto [y, h] : R) {
        if (h >= 30) for (int i = 1; i <= 3; ++i) P.push_back({x, y + h * i / 3 - 2});
        else P.push_back({x, y + h - 2});
      }
    }
    dots(c, P, withAlpha(ink, 0.3f), 1.5f);
  }
  c->restore();
}

void SongEdge::paintGrid(SkCanvas* c, const Ctx& x, const SkRect* rows) {  // rows: from where to where the tracks go (the song overview)
  const Theme& th = x.th;
  song::Song* S = fS->song();
  const SkRect clip = c->getLocalClipBounds();
  const double ppb = fS->view().ppb, b0 = beatAt(clip.left()), b1 = beatAt(clip.right());
  const double end = S && !S->liveOn ? std::max(S->endBeat, S->loopOn ? S->loopB : 0.0) : 1e12;
  const bool plain = fS->latency == 2;  // Latency on: both sides stay empty
  const std::string right = plain ? "none" : gridR;
  // the song's own grid, carried on past the end over 5 bars with "Fade out"
  {
    const double last = end + (right == "fade" ? kFadeBars * 4 : 0);
    paintSongGrid(c, S ? &S->sigs : nullptr, fS->view().x0, ppb, b0, std::min(b1, last), clip.top(), clip.bottom(), fS->pixelScale(), [end](double g) {
      return g <= end ? 1.f : std::max(0.f, 1 - (std::floor(float(g - end) / 4) + 0.5f) / kFadeBars);
    }, th.lk ? th.lkGrid : pageC(0xffffffff), th.lk ? th.lkGridK : 1);  // a look of another DAW has its own grid colour
  }
  if (!S) return;
  const float ya = std::max(clip.top(), rows ? rows->top() : -fS->view().y0), yb = std::min(clip.bottom(), rows ? rows->bottom() : fS->masterTop() - fS->view().y0);
  if (yb <= ya) return;
  if (const float xe = std::max(xOf(end), clip.left()); xe < clip.right()) {
    SkPaint veil = fillP(veilC(107));
    if (right == "fade" && th.flat) {  // the flat look has no runs of colour: one step a bar, as the song's grid goes
      constexpr U8CPU kFull = 45;  // as dark as the other themes' run ends up (its paint's 107 over its shader's 107)
      for (int i = 0; i < (int)kFadeBars; ++i) {
        const SkRect step = SkRect::MakeLTRB(std::max(xe, std::floor(xOf(end + i * 4))), ya, std::min(clip.right(), std::floor(xOf(end + (i + 1) * 4))), yb);
        if (!step.isEmpty()) c->drawRect(step, fillP(veilC(kFull * (i + 0.5f) / kFadeBars)));
      }
      veil.setColor(veilC(kFull));
    } else if (right == "fade") {
      const SkPoint pts[2] = {{xOf(end), 0}, {xOf(end + kFadeBars * 4), 0}};
      const SkColor cols[2] = {0, veilC(107)};
      veil.setShader(SkGradientShader::MakeLinear(pts, cols, nullptr, 2, SkTileMode::kClamp));
    }
    const float from = right == "fade" && th.flat ? std::max(xe, std::floor(xOf(end + kFadeBars * 4))) : xe;
    if (from < clip.right()) c->drawRect(SkRect::MakeLTRB(from, ya, clip.right(), yb), veil);
    if (right != "fade") grid(c, right, xe, clip.right(), ya, yb, end);
  }
  const float xs = xOf(0);
  if (xs <= clip.left()) return;
  // empty space before bar 1, as dark as what lies after the song
  c->drawRect(SkRect::MakeLTRB(clip.left(), ya, std::min(clip.right(), xs), yb), fillP(veilC(107)));
  c->drawRect(SkRect::MakeXYWH(std::floor(xs), ya, 1, yb - ya), fillP(withAlpha(gridInk(), 0.3f)));
}

void SongEdge::paintRuler(SkCanvas* c, const Ctx& x) {  // before bar 1: the strips go on, darker
  const float xs = xOf(0), l = fS->ruler()->area().left();
  if (fS->song() && xs > l + 4) c->drawRect(SkRect::MakeLTRB(l, 0, xs, ArrRuler::kH - 1), fillP(veilC(87)));
}

// ================================================================================================== the notches

bool SongEdge::notchLit(int track) const { return fS->launcher().state(fS->song()->tracks[(size_t)track].id) != nullptr; }
SkRect SongEdge::notchRect(int track) const {
  const float h = fS->rowHeight(track), nh = std::clamp(h - 10, 8.f, 16.f);
  return SkRect::MakeXYWH(xOf(0) - 3, fS->rowTop(track) - fS->view().y0 + h / 2 - nh / 2, 6, nh);
}

void SongEdge::paint(SkCanvas* c, const Ctx& x) {
  const song::Song* S = fS->song();
  if (!S || xOf(0) < -8) return;
  const SkRect clip = c->getLocalClipBounds();
  if (xOf(0) + 8 < clip.left()) return;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (t.hidden || t.bus || !notchLit((int)i)) continue;
    const SkRect n = notchRect((int)i);
    if (!SkRect::Intersects(n, clip)) continue;
    c->drawRRect(SkRRect::MakeRectXY(n, markCorner(3), markCorner(3)), fillP(kWhite));
    c->drawRect(n.makeInset(2, 3), fillP(x.th.trackCol(t.color)));
  }
}

bool SongEdge::pointer(const PointerEvent& e, SkPoint p) {
  const song::Song* S = fS->song();
  if (!S || S->liveOn || e.kind != PointerEvent::Down || e.button != 0 || std::fabs(p.x() - xOf(0)) > 9) return false;
  for (size_t i = 0; i < S->tracks.size(); ++i)
    if (!S->tracks[i].hidden && !S->tracks[i].bus && notchLit((int)i) && notchRect((int)i).makeOutset(5, 4).contains(p.x(), p.y())) {
      fS->launcher().back(S->tracks[i].id, fS->beatNow());
      fT->invalidate();
      return true;
    }
  return false;
}

// ================================================================================================== a launcher's clip in the hand

const song::Clip* SongEdge::inHand() const {
  const song::Song* S = fS->song();
  return S && fTrack >= 0 && fTrack < (int)S->tracks.size() ? S->ses.slot(S->tracks[(size_t)fTrack].id, fScene) : nullptr;
}
SongEdge::Target SongEdge::target(SkPoint p, const song::Clip& k) const {
  Target t;
  if (p.x() <= 0 || p.y() < -fS->view().y0) return t;
  t.track = fS->trackAtY(p.y() + fS->view().y0);
  if (t.track < 0) return t;
  t.beat = std::max(0.0, fS->snapBeat(beatAt(p.x()), false));
  t.ok = fS->song()->fits(t.track, k);
  return t;
}
SkRect SongEdge::landing(const Target& t, const song::Clip& k) const {
  return SkRect::MakeXYWH(xOf(t.beat) + 0.5f, fS->rowTop(t.track) - fS->view().y0 + 2.5f, float(k.len * fS->view().ppb) - 1, fS->rowHeight(t.track) - 6);
}
SkRect SongEdge::ghostRect() const {
  const song::Clip* k = inHand();
  if (!k) return SkRect::MakeEmpty();
  float h = std::clamp(std::round(fS->view().rowH * 0.7f), 26.f, 56.f);
  if (const int t = fS->trackAtY(fP.y() + fS->view().y0); t >= 0) h = std::max(16.f, fS->rowHeight(t) - 6);
  return SkRect::MakeXYWH(fP.x(), fP.y() - h / 2, std::max(14.f, float(k->len * fS->view().ppb)), h);
}
void SongEdge::carry(SkPoint p) {
  fP = p;
  const song::Clip* k = inHand();
  if (!k) return;
  SkRect d = ghostRect().makeOutset(3, 3);
  if (const Target t = target(p, *k); t.track >= 0) d.join(landing(t, *k).makeOutset(3, 3));
  fT->invalidate(fDirty);
  fT->invalidate(d);
  fDirty = d;
}
void SongEdge::paintOver(SkCanvas* c, const Ctx& x) {
  const song::Clip* k = inHand();
  if (!k) return;
  // where it will land, then the clip itself under the pointer
  if (const Target t = target(fP, *k); t.track >= 0) {
    const SkRRect b = SkRRect::MakeRectXY(landing(t, *k), clipR(), clipR());
    c->drawRRect(b, fillP(t.ok ? withAlpha(kWhite, 0.08f) : SkColorSetARGB(36, 255, 80, 80)));  // colour: a red wash where it cannot land
    c->drawRRect(b, dash(t.ok ? withAlpha(kWhite, 0.6f) : pageC(0xffff6b6b)));
  }
  const SkRect r = ghostRect();
  drawClipLook(c, x, fT, *k, fS->song()->tracks[(size_t)fTrack].color, r, fS->view().ppb, "|hand");
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.6f, 0.6f), clipR(), clipR()), smooth(withAlpha(kWhite, 0.85f), 1.2f));
}

void SongEdge::carrySlot(int track, const std::string& scene, SkPoint p, bool over) {
  if (!over) {
    if (fTrack >= 0) { fTrack = -1; fT->invalidate(); }
    return;
  }
  if (fTrack < 0) { fTrack = track; fScene = scene; fDirty = SkRect::MakeEmpty(); }
  carry(p);
}
void SongEdge::dropSlot(SkPoint p, bool over) {
  const song::Clip* k = inHand();
  const int from = fTrack;
  const Target t = k && over ? target(p, *k) : Target();
  fTrack = -1;
  if (from < 0) return;
  fT->invalidate();
  if (t.track < 0) return;
  song::Song* S = fS->song();
  if (!t.ok) { fS->hNotify("This clip does not fit this track.", 0); return; }
  if (S->loopToSong(S->tracks[(size_t)from].id, fScene, S->tracks[(size_t)t.track].id, t.beat)) { fS->hEdited(true); fS->viewChanged(); }
}
bool ArrangeScreen::carrySlot(int track, const std::string& scene, SkPoint win) {
  const SkRect r = fTimeline->winRect();
  const bool over = window() && fMode != Mode::Clips && window()->viewAt(win) == fTimeline;
  edge()->carrySlot(track, scene, {win.x() - r.left(), win.y() - r.top()}, over);
  return over;
}
bool ArrangeScreen::dropSlot(SkPoint win) {
  const SkRect r = fTimeline->winRect();
  const bool over = window() && fMode != Mode::Clips && window()->viewAt(win) == fTimeline;
  edge()->dropSlot({win.x() - r.left(), win.y() - r.top()}, over);
  return over;
}

}  // namespace fn::ui
