// Fortuan Native: the look of a clip's body and name strip, and what shows at the ends of the clip under the pointer.
// Ilja's picks (13 to 24 Dec 2026): a selected clip has a light name strip with dark letters and a body only a little brighter, no
// frame. The clip under the pointer has its two top corners lit, like a turned page (24 Dec, RP3; before that a tab stuck out of
// the clip): pull one and the clip repeats, with the count and the length beside the pulled end. Nothing lies outside the clip, so
// clips that touch each keep their own corners. The line below a corner resizes; on a repeated clip every repeat gets the new
// length and their number stays. How repeats look (one clip with notches, RL1): drawClip in arrange_edit.cpp.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "mixer/blind.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
constexpr float kReach = 2;   // a corner is grabbed from this far outside the clip
}  // namespace

// the share of the clip's colour in its body, in a theme with an arrangement of its own (Settings > Look > Clip transparency)
float ArrTimeline::clipFill(const Theme& th, bool dim, bool seld) {
  if (clipFull && th.flat) return std::min(1.f, (dim ? 0.8f : 1.f) * clipTint);
  return std::min(1.f, (dim ? 0.8f : std::min(1.f, th.lkClipA + (seld ? 0.15f : 0))) * clipTint);
}

SkColor ArrTimeline::clipBase(const Theme& th, const song::Track& t, const song::Clip& k) {
  if ((t.mute && !mixHidden()) || k.mute) return th.lk ? mix(th.lkLane, 0xff808080, 0.75f) : pageC(0xff5b5f66);
  return th.clipCol(t.color);
}

SkColor ArrTimeline::clipHead(const Theme& th, const song::Track& t, const song::Clip& k, bool seld, SkColor* ink) {
  const bool dim = (t.mute && !mixHidden()) || k.mute;
  const SkColor base = clipBase(th, t, k);
  if (th.lk) {
    const SkColor head = seld ? mix(base, SK_ColorWHITE, 0.35f) : th.lkHead > 8 ? mix(base, th.lkLane, clipFill(th, dim, seld))  : shade(base, clipFull && th.flat ? -0.2f : th.lkHead);
    const bool bright = th.flat && !seld ? false : 0.299f * SkColorGetR(head) + 0.587f * SkColorGetG(head) + 0.114f * SkColorGetB(head) > 118;
    *ink = withAlpha(bright ? 0xff08090b : 0xfff6f6f8, dim ? 0.75f : 1.f);
    return head;
  }
  *ink = seld ? shade(base, -0.74f) : dim ? pageC(0xffa9adb5) : mix(base, pageC(0xffffffff), 0.58f);
  return seld ? shade(base, 0.6f) : base;
}

// task WLP5d: the old page's clip (drawClip + dsClipEdge, 8264f85b): a see-through tint of the track colour over a 30% dark
// wash (the grid shows through), a 1.5 pt line of the full colour on top, the name in a light tint of the colour
SkColor ArrTimeline::clipFace(SkCanvas* c, const Theme& th, const SkRect& r, const song::Track& t, const song::Clip& k, bool seld, float strip) {
  const bool dim = (t.mute && !mixHidden()) || k.mute;
  const SkColor base = clipBase(th, t, k);
  // a selected low clip keeps a thin line of its strip
  const SkRect rim = SkRect::MakeLTRB(r.left(), r.top(), r.right(), std::min(r.bottom(), r.top() + 2.5f));
  const SkRect top = SkRect::MakeLTRB(r.left(), r.top(), r.right(), std::min(r.bottom(), r.top() + kClipHead));
  if (th.lk) {  // a look of another DAW: a filled body, its title bar (none for some), white on the selected clip, the name in what reads on it
    const SkColor body = mix(base, th.lkLane, clipFill(th, dim, seld));
    c->drawRect(r, fillP(body));
    SkColor ink;
    const SkColor head = clipHead(th, t, k, seld, &ink);
    if (strip > 0 && (seld || (th.lkHead < 8 && !dim))) c->drawRect(top, fillP(withAlpha(head, strip)));
    if (strip < 1 && seld) c->drawRect(rim, fillP(head));
    if (strip < 1) {  // the name stands on the body
      const bool bright = 0.299f * SkColorGetR(body) + 0.587f * SkColorGetG(body) + 0.114f * SkColorGetB(body) > 150;
      ink = mix(ink, withAlpha(bright ? 0xff08090b : 0xfff6f6f8, dim ? 0.75f : 1.f), strip);  // colour: dark or light by the clip under it
    }
    return ink;
  }
  const float a = (dim ? 0.45f * 0.38f * clipTint : std::min(1.f, 0.38f * clipTint));
  const SkColor tint = mix(base, 0xff646464, 0.68f);  // measured on the page's pictures: the body tint is a little greyer than the colour
  {  // the wash and the tint over it in one fill: clips are most of what a scroll paints, and two fills of each cost twice
    const SkColor4f w = SkColor4f::FromColor(pageC(SkColorSetARGB(77, 8, 9, 12))), q = SkColor4f::FromColor(withAlpha(tint, a));
    const float under = w.fA * (1 - q.fA), al = q.fA + under;
    auto one = [&](float x, float y) { return al > 0 ? (y * q.fA + x * under) / al : 0.f; };
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor4f({one(w.fR, q.fR), one(w.fG, q.fG), one(w.fB, q.fB), al}, nullptr);
    c->drawRect(r, p);
  }
  if (seld) {
    if (r.bottom() > top.bottom()) c->drawRect(SkRect::MakeLTRB(r.left(), top.bottom(), r.right(), r.bottom()), fillP(SkColorSetARGB(14, 255, 255, 255)));
    const SkColor head = shade(base, 0.6f);
    if (strip > 0) c->drawRect(top, fillP(withAlpha(head, (dim ? 0.6f : 1.f) * strip)));
    if (strip < 1) c->drawRect(rim, fillP(withAlpha(head, dim ? 0.6f : 1.f)));
    return mix(shade(base, -0.74f), mix(base, pageC(0xffffffff), 0.58f), strip);
  }
  c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), r.width(), 1.5f), fillP(withAlpha(base, dim ? 0.5f : 1.f)));
  return dim ? pageC(0xffa9adb5) : mix(base, pageC(0xffffffff), 0.58f);  // shade(col, .42)
}

void ArrTimeline::clipEdge(SkCanvas* c, const Theme& th, const SkRect& r, SkColor base, bool seld) {
  if (th.flat && seld) return;  // its light name strip shows it, no frame (Ilja's pick SE2)
  // the flat look: a line of the ground's grey just inside the clip, so clips side by side stay apart without a frame around each
  SkPaint p = lineP(th.flat ? withAlpha(th.lkLane, 0.55f) : seld ? SK_ColorWHITE : shade(base, th.lkClipA < 0.5f ? 0.15f : -0.45f));
  p.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(th.flat ? r.makeInset(0.5f, 0.5f) : r, th.lkRadius, th.lkRadius), p);
}

bool ArrTimeline::endsOf(int ti, int ci, Ends& e) const {
  const std::vector<song::Clip>& cs = fS->fSong->tracks[(size_t)ti].clips;
  e.first = e.last = ci;
  if (const song::Clip& k = cs[(size_t)ci]; k.chain >= 0)
    for (size_t j = 0; j < cs.size(); ++j) {
      if (cs[j].chain != k.chain) continue;
      if (cs[j].repI == 0) e.first = (int)j;
      if (cs[j].repI + 1 == cs[j].repN) e.last = (int)j;
    }
  e.l = clipRect(ti, e.first);
  e.r = clipRect(ti, e.last);
  e.size = cornerSize(SkRect::MakeLTRB(e.l.left(), e.l.top(), e.r.right(), e.l.bottom()));
  return e.size > 0;
}

SkRect ArrTimeline::wholeRect(int ti, int ci) const {
  Ends e;
  endsOf(ti, ci, e);
  return SkRect::MakeLTRB(e.l.left(), e.l.top(), e.r.right(), e.l.bottom());
}

// small on thin or narrow clips, medium otherwise, large only when zoomed in very far
float ArrTimeline::cornerSize(const SkRect& whole) const {
  const float w = whole.width(), h = whole.height();
  if (h < 16 || w < 24) return 0;
  return h < 44 || w < 70 ? 8.f : fS->fV.ppb >= 160 && h >= 80 ? 15.f : 12.f;
}

bool ArrTimeline::tabAt(int ti, SkPoint p, ArrHit* h) const {
  if (fS->toolShown() != ArrangeScreen::Tool::Pointer) return false;
  const std::vector<song::Clip>& cs = fS->fSong->tracks[(size_t)ti].clips;
  const double b = beatAt(p.x()), reach = 24 / fS->fV.ppb;
  bool bestSel = false;
  float best = 1e9f;
  for (size_t j = 0; j < cs.size(); ++j) {
    const song::Clip& k = cs[j];
    const bool isL = (k.chain < 0 || k.repI == 0) && std::fabs(b - k.start) < reach;
    const bool isR = (k.chain < 0 || k.repI + 1 == k.repN) && std::fabs(b - (k.start + k.len)) < reach;
    if (!isL && !isR) continue;
    if (k.id == fS->warpClip || fS->picHas(k.id)) continue;  // open in its editor
    Ends e;
    if (!endsOf(ti, (int)j, e)) continue;
    const bool seld = fS->sel.count(k.id) > 0;
    for (const bool right : {true, false}) {
      if (!(right ? isR : isL)) continue;
      const SkRect& r = right ? e.r : e.l;
      const float d = right ? p.x() - r.right() : r.left() - p.x();  // how far outside the clip
      if (d < -std::min(e.size + 2, r.width() / 2) || d > kReach || p.y() < r.top() - 2 || p.y() > r.top() + e.size + 2) continue;
      float dist = std::max(0.f, d);  // on its own clip a corner is always the closest
      // the one that has the pointer keeps it a little longer, so two clips that touch do not flip back and forth
      if (k.id == fHover.clipId && fHover.zone == (right ? ArrHit::Repeat : ArrHit::RepeatL)) dist -= 1;
      if (seld < bestSel || (seld == bestSel && dist >= best)) continue;
      bestSel = seld;
      best = dist;
      h->clip = (int)j;
      h->clipId = k.id;
      h->zone = right ? ArrHit::Repeat : ArrHit::RepeatL;
    }
  }
  return best < 1e9f;
}

bool ArrTimeline::tabsFor(int& ti, int& ci) const {
  const song::Song* S = fS->fSong.get();
  if (!S || fS->toolShown() != ArrangeScreen::Tool::Pointer) return false;
  const bool pull = fG == G::Repeat || fG == G::RepeatL || fG == G::ChainR || fG == G::ChainL;
  if (!pull && fG != G::None && fG != G::ResizeR && fG != G::ResizeL && fG != G::StretchR && fG != G::StretchL) return false;  // nothing at the ends while a clip moves
  if (!pull && (fHover.zone == ArrHit::None || fHover.zone == ArrHit::Lane)) return false;
  const std::string& id = pull && !fRep.ids.empty() ? fRep.ids.front() : fHover.clipId;
  if (id.empty() || id == fS->warpClip || fS->picHas(id)) { ti = ci = -1; return false; }
  if (S->findClip(id, ti, ci)) return true;
  ti = ci = -1;
  return false;
}

void ArrTimeline::hoverBox(int ti, int ci) {
  Ends e;
  endsOf(ti, ci, e);
  SkRect r = e.l;
  r.join(e.r);
  invalidate(r.makeOutset(40, 4));  // the count beside a short clip's end
}

void ArrTimeline::drawTabs(SkCanvas* c, const Ctx& x, int ti, int ci) {
  const Theme& th = x.th;
  const song::Track& t = fS->fSong->tracks[(size_t)ti];
  Ends e;
  if (!endsOf(ti, ci, e)) return;
  const bool dragL = fG == G::RepeatL || fG == G::ResizeL || fG == G::ChainL || fG == G::StretchL, dragR = fG == G::Repeat || fG == G::ResizeR || fG == G::ChainR || fG == G::StretchR;
  const bool repeats = fG == G::Repeat || fG == G::RepeatL, resizes = (dragL || dragR) && !repeats;
  for (const bool right : {true, false}) {
    const SkRect& r = right ? e.r : e.l;
    const song::Clip& k = t.clips[(size_t)(right ? e.last : e.first)];
    const bool seld = fS->sel.count(k.id) > 0, mine = right ? dragR : dragL;
    const bool onTab = dragL || dragR ? repeats && mine : fHover.zone == (right ? ArrHit::Repeat : ArrHit::RepeatL);
    const bool onLine = dragL || dragR ? resizes && mine : fHover.zone == (right ? ArrHit::ResizeR : ArrHit::ResizeL);
    const float edge = right ? r.right() : r.left(), s = right ? 1.f : -1.f, h = tabHeight(r), z = e.size + (onTab ? 3 : 0);
    SkColor ink;
    const SkColor head = clipHead(th, t, k, seld, &ink);
    SkPath corner;
    corner.moveTo(edge, r.top());
    corner.lineTo(edge - s * z, r.top());
    corner.lineTo(edge, r.top() + z);
    corner.close();
    SkPaint lit = fillP(seld ? shade(clipBase(th, t, k), onTab ? -0.3f : 0)  // never as dark as the ground: the corner would look cut off
                      : onTab ? withAlpha(ink, 1.f) : mix(head, withAlpha(ink, 1.f), 0.6f));
    lit.setAntiAlias(true);
    c->drawPath(corner, lit);
    // the resize line under it
    const float a = r.top() + h + 3, b = r.bottom() - 3;
    if (b - a >= 4) {
      const float w = onLine ? 2 : 1, lx = right ? edge - 1 - w : edge + 1;
      c->drawRect(SkRect::MakeXYWH(lx, a, w, b - a), fillP(withAlpha(mix(clipBase(th, t, k), pageC(0xffffffff), 0.58f), onLine ? 1.f : 0.6f)));
    }
  }
  if (!fMoved || (!dragL && !dragR)) return;
  // what the pull does, beside the pulled end: how many and how long, or how long it is now against before
  const double a = t.clips[(size_t)e.first].start, b = t.clips[(size_t)e.last].start + t.clips[(size_t)e.last].len;
  char q[48] = "";
  if (repeats) {
    const double n = (b - a) / fRep.l, bars = std::round(fS->fSong->sigs.barsIn(a, b) * 100) / 100;
    if (std::fabs(n - std::round(n)) < 0.03) std::snprintf(q, sizeof q, "\xC3\x97%d \xC2\xB7 %g %s", (int)std::lround(n), bars, bars == 1 ? "bar" : "bars");
    else std::snprintf(q, sizeof q, "\xC3\x97%.1f \xC2\xB7 %g %s", n, bars, bars == 1 ? "bar" : "bars");
  } else if ((fG == G::StretchR || fG == G::StretchL) && !fStretch.was.empty()) {
    const double was = fStretch.was.front().second.get("len").num();
    if (int i, j; was > 0 && fS->fSong->findClip(fStretch.was.front().first, i, j)) std::snprintf(q, sizeof q, "%d%%", (int)std::lround(fS->fSong->tracks[(size_t)i].clips[(size_t)j].len / was * 100));
  } else {  // a new length: of each repeat on a repeated clip
    const bool many = t.clips[(size_t)e.first].repN > 1 && fRep.l > 0 && (fG == G::ChainR || fG == G::ChainL);
    const double bars = std::round(fS->fSong->sigs.barsIn(a, many ? a + fRep.l : b) * 100) / 100;
    std::snprintf(q, sizeof q, "%g %s%s", bars, bars == 1 ? "bar" : "bars", many ? " each" : "");
  }
  if (!*q) return;
  const float w = textW(x, q, 10.5f) + 12, room = std::max(2.f, bounds().width() - w - 2);
  const SkRect& r = dragR ? e.r : e.l;
  const SkRect box = SkRect::MakeXYWH(std::round(std::clamp(dragR ? r.right() - w - 4 : r.left() + 4, 2.f, room)), std::round(std::max(r.top(), r.centerY() + kClipHead / 2 - 9)), std::ceil(w), 18);
  c->drawRRect(SkRRect::MakeRectXY(box, th.flat ? 2 : 4, th.flat ? 2 : 4), fillP(th.tip));
  SkPaint rim = lineP(th.tipEdge, 1);
  rim.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(box.makeInset(0.5f, 0.5f), th.flat ? 2 : 4, th.flat ? 2 : 4), rim);
  textAt(c, x, q, box.left() + 6, box.top() + 12.8f, 10.5f, th.tipInk, false, true);
}

}  // namespace fn::ui
