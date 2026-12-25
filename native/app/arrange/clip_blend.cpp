// Fortuan Native: one drag for several clips, and the crossfade at a border (24 Dec 2026, numbers 2 and 8 of the advanced gestures).
// Where two audio clips touch, a dot sits on the border just under the name strip: pulled to a side, both clips play on past the
// border and blend. A crossfade is dragged by its ends (longer, shorter), its middle (the blend moves) and its dot (the curve).
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "clipfx/tools.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"

namespace fn::ui {

// ---- several clips: what the pressed one did since the press, for all of them
bool ArrTimeline::groupOpen(const std::string& id) {
  fGroupOn = fStretchSel && fS->fSong->openGroup(fS->selected(), id, fGroup);
  return fGroupOn;
}

// ---- the border
ArrTimeline::BlendPlace ArrTimeline::blendPlace(int ti, int a, int b) const {
  const song::Clip &k = fS->fSong->tracks[(size_t)ti].clips[(size_t)a], &n = fS->fSong->tracks[(size_t)ti].clips[(size_t)b];
  const SkRect r = clipRect(ti, a);
  BlendPlace q;
  q.l = xOf(n.start);
  q.r = std::max(q.l, xOf(k.start + k.len));
  if (k.start + k.len - n.start < 1e-3) q.r = q.l;
  q.top = r.top() + tabHeight(r) + 1;
  q.bottom = r.bottom();
  const float base = r.bottom(), h = r.height() - 16;
  q.dot = q.r > q.l ? SkPoint{(q.l + q.r) / 2, base - float(clipfx::fadeShape(0.5, n.fic, n.fis)) * h} : SkPoint{q.l, std::min(r.top() + kClipHead + 7, r.bottom() - 6)};
  return q;
}
// calls f for every border of two clips that touch or blend, of the track's clips within a few points of x (or of the clip `only`)
void ArrTimeline::eachBlend(int ti, float x, const std::string& only, const std::function<void(int, int)>& f) const {
  if (fS->toolShown() != ArrangeScreen::Tool::Pointer) return;
  const std::vector<song::Clip>& cs = fS->fSong->tracks[(size_t)ti].clips;
  const double b0 = beatAt(x - 6), b1 = beatAt(x + 6), wide = 27 / fS->fV.ppb;
  auto usable = [&](const song::Clip& k) { return !k.midi && !k.held && k.len > wide && k.id != fS->warpClip && !fS->picHas(k.id); };
  std::vector<int> in;
  const song::Clip* one = nullptr;
  for (const song::Clip& k : cs) if (k.id == only) one = &k;
  if (!only.empty() && (!one || !usable(*one))) return;
  for (size_t j = 0; j < cs.size(); ++j) {
    const song::Clip& k = cs[j];
    const bool here = one ? k.start <= one->start + one->len + 1e-3 && k.start + k.len >= one->start - 1e-3 : k.start < b1 && k.start + k.len > b0;
    if (here && usable(k)) in.push_back((int)j);
  }
  for (int a : in)
    for (int b : in)
      if (a != b && (!one || &cs[(size_t)a] == one || &cs[(size_t)b] == one) && song::Song::blends(cs[(size_t)a], cs[(size_t)b])) f(a, b);
}
bool ArrTimeline::blendAt(int ti, SkPoint p, ArrHit* h) const {
  bool hit = false;
  eachBlend(ti, p.x(), {}, [&](int a, int b) {
    if (hit) return;
    const BlendPlace q = blendPlace(ti, a, b);
    if (q.bottom - q.top < 8 || p.y() > q.bottom) return;
    const float w = q.r - q.l;
    ArrHit::Zone z = ArrHit::None;
    if (w <= 0) {
      if (std::fabs(p.x() - q.dot.x()) < 6 && std::fabs(p.y() - q.dot.y()) < 6) z = ArrHit::Blend;
    } else if (p.y() >= q.top) {
      const float in = std::min(4.f, w / 4);  // a very short one: its ends reach further out
      if (w > 14 && std::hypot(p.x() - q.dot.x(), p.y() - q.dot.y()) < 7) z = ArrHit::BlendCurve;
      else if (p.x() > q.l - 5 && p.x() < q.l + in) z = ArrHit::BlendL;
      else if (p.x() > q.r - in && p.x() < q.r + 5) z = ArrHit::BlendR;
      else if (p.x() >= q.l && p.x() <= q.r) z = ArrHit::BlendMid;
    }
    if (z == ArrHit::None) return;
    const std::vector<song::Clip>& cs = fS->fSong->tracks[(size_t)ti].clips;
    const bool left = p.x() < (q.l + q.r) / 2;
    h->clip = left ? a : b;
    h->clipId = cs[(size_t)h->clip].id;
    h->blend[0] = cs[(size_t)a].id;
    h->blend[1] = cs[(size_t)b].id;
    h->zone = z;
    hit = true;
  });
  return hit;
}

bool ArrTimeline::blendDown(const ArrHit& h) {
  song::Song* S = fS->fSong.get();
  if (!S->openBlend(h.blend[0], h.blend[1], fBlend)) return false;
  fBlendZone = h.zone;
  fBlendTold = false;
  int t, i;
  fCurve0 = S->findClip(fBlend.b, t, i) ? S->tracks[(size_t)t].clips[(size_t)i].fic : 0;
  return true;
}
void ArrTimeline::blendDrag(SkPoint p, bool free) {
  song::Song* S = fS->fSong.get();
  const double d = beatAt(p.x()) - fB0;
  const song::Song::Blend& q = fBlend;
  if (fBlendZone == ArrHit::BlendCurve) {
    const double v = std::clamp(fCurve0 + (fP0.y() - p.y()) / 45, -1.0, 1.0);
    S->blendCurve(q, std::fabs(v) < 0.06 ? 0 : v, true);
  } else if (fBlendZone == ArrHit::BlendMid) {
    S->setBlend(q, fS->snapBeat(q.at + d, free), q.w / 2, q.w / 2, true);
  } else {
    if (q.w <= 0 && q.hi - q.at < 1 / 64.0 && q.at - q.lo < 1 / 64.0) {  // both recordings end at the border
      if (!fBlendTold && window()) window()->notify("There is no sound past this border: the first clip plays its recording to the end, the second from its start. Shorten one of them first.", 0);
      fBlendTold = true;
      return;
    }
    const double w = q.w <= 0 ? std::fabs(d) : q.w / 2 + (fBlendZone == ArrHit::BlendL ? -d : d);
    S->setBlend(q, q.at, w, w, true);
  }
  fS->liveEdited();
}
bool ArrTimeline::blendReset(const ArrHit& h) {  // a double-click: no crossfade, or its usual curve
  song::Song* S = fS->fSong.get();
  song::Song::Blend q;
  if (h.zone == ArrHit::BlendMid || !S->openBlend(h.blend[0], h.blend[1], q)) return false;
  if (q.w > 0 && (h.zone == ArrHit::BlendCurve ? S->blendCurve(q, .5, false) : S->setBlend(q, q.at, 0, 0, false))) fS->edited();
  return true;
}

// what can be pulled at the borders of the clip under the pointer
void ArrTimeline::drawBlends(SkCanvas* c, const Ctx& x, int ti) const {
  const bool drag = fG == G::Blend;
  if (!drag && (fG != G::None || fHover.clipId.empty() || fHover.zone == ArrHit::Lane)) return;
  eachBlend(ti, 0, drag ? fBlend.a : fHover.clipId, [&](int a, int b) {
    const BlendPlace q = blendPlace(ti, a, b);
    if (q.bottom - q.top < 8) return;
    const std::vector<song::Clip>& cs = fS->fSong->tracks[(size_t)ti].clips;
    const std::string &ia = cs[(size_t)a].id, &ib = cs[(size_t)b].id;
    if (drag && (ia != fBlend.a || ib != fBlend.b)) return;
    const ArrHit::Zone z = drag ? fBlendZone : fHover.blend[0] == ia && fHover.blend[1] == ib ? fHover.zone : ArrHit::None;
    auto dot = [&](SkPoint at, bool on) {  // light on a dark ring: it lies on two clips of any colour
      SkPaint p = fillP(withAlpha(0xff000000, 0.55f));
      p.setAntiAlias(true);
      c->drawCircle(at, on ? 6 : 5, p);
      p.setColor(withAlpha(pageC(0xffffffff), on ? 1.f : 0.8f));
      c->drawCircle(at, on ? 4 : 3, p);
    };
    if (q.r <= q.l) { dot(q.dot, z == ArrHit::Blend); return; }
    if (q.r - q.l > 6) {  // the first clip lies under the second: its fade out is drawn here
      const song::Clip& k = cs[(size_t)a];
      const float h = q.bottom - clipRect(ti, a).top() - 16;
      const int n = std::clamp((int)((q.r - q.l) / 3), 2, 48);
      SkPath line;
      for (int i = 0; i <= n; ++i) {
        const float u = (float)i / n;
        const SkPoint at{q.r - u * (q.r - q.l), q.bottom - float(clipfx::fadeShape(u, k.foc, k.fos)) * h};
        if (i) line.lineTo(at); else line.moveTo(at);
      }
      SkPaint p = lineP(withAlpha(pageC(0xffffffff), 0.7f), 1);
      p.setAntiAlias(true);
      c->drawPath(line, p);
    }
    for (const bool right : {false, true}) {
      const bool on = z == ArrHit::BlendMid || z == ArrHit::Blend || z == (right ? ArrHit::BlendR : ArrHit::BlendL);
      const float lx = right ? q.r : q.l;
      c->drawLine(lx, q.top, lx, q.bottom, lineP(withAlpha(pageC(0xffffffff), on ? 0.95f : 0.55f), on ? 2.f : 1.f));
    }
    if (q.r - q.l > 14) dot(q.dot, z == ArrHit::BlendCurve);
  });
}

}  // namespace fn::ui
