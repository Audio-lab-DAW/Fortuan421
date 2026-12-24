// Fortuan Native: the look of a clip's body and name strip, and what shows at the ends of the clip under the pointer.
// Ilja's picks (13 to 15 Dec 2026, tasks CHL and CET of the old app): a selected clip has a light name strip with dark
// letters and a body only a little brighter, no frame. A small tab grows out of the clip's top corners, in the colour of
// the name strip and without an outline, so clip and tab are one shape; it is there at once. Where it lies on the next clip it
// casts a soft shadow on it, no line, and keeps the clip's colour to its edge (23 Dec 2026). Pulling it repeats the clip and
// shows the count. The line below it resizes; on a repeated clip every repeat gets the new length and their number stays.
// A selected clip's tab wins over one beside it; with nothing selected the nearest tab is taken.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "mixer/blind.h"
#include "include/core/SkBlurTypes.h"
#include "include/core/SkMaskFilter.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
constexpr float kReach = 11;   // a tab is grabbed from this far outside its own edge, and from as far again as it sticks out
constexpr float kInside = 6;   // and this far inside the clip
constexpr float kOverlap = 4;  // the tab runs this far under the clip's rounded corner
constexpr float kShade = 12;   // the shadow of a tab reaches this far onto the next clip
}  // namespace

// the share of the clip's colour in its body, in a theme with an arrangement of its own (Settings > Look > Clip transparency)
float ArrTimeline::clipFill(const Theme& th, bool dim, bool seld) {
  return std::min(1.f, (dim ? 0.8f : std::min(1.f, th.lkClipA + (seld ? 0.15f : 0))) * clipTint);
}

SkColor ArrTimeline::clipBase(const Theme& th, const song::Track& t, const song::Clip& k) {
  if ((t.mute && !mixHidden()) || k.mute) return th.lk ? mix(th.lkLane, 0xff808080, 0.75f) : pageC(0xff5b5f66);
  return th.clipCol(t.color);
}

// task WLP5d: the old page's clip (drawClip + dsClipEdge, 8264f85b): a see-through tint of the track colour over a 30% dark
// wash (the grid shows through), a 1.5 pt line of the full colour on top, the name in a light tint of the colour
SkColor ArrTimeline::clipFace(SkCanvas* c, const Theme& th, const SkRect& r, const song::Track& t, const song::Clip& k, bool seld) {
  const bool dim = (t.mute && !mixHidden()) || k.mute, later = k.chain >= 0 && k.repI > 0;  // later repeats are a little dimmer
  const SkColor base = clipBase(th, t, k);
  const SkRect top = SkRect::MakeLTRB(r.left(), r.top(), r.right(), std::min(r.bottom(), r.top() + kClipHead));
  if (th.lk) {  // a look of another DAW: a filled body, its title bar (none for some), white on the selected clip, the name in what reads on it
    const SkColor body = mix(base, th.lkLane, clipFill(th, dim, seld) * (later ? 0.92f : 1.f));
    c->drawRect(r, fillP(body));
    const SkColor head = seld ? mix(base, SK_ColorWHITE, 0.35f) : th.lkHead > 8 ? body : shade(base, th.lkHead);
    if (seld || (th.lkHead < 8 && !dim)) c->drawRect(top, fillP(head));
    const bool bright = 0.299f * SkColorGetR(head) + 0.587f * SkColorGetG(head) + 0.114f * SkColorGetB(head) > 118;
    return withAlpha(bright ? 0xff08090b : 0xfff6f6f8, dim ? 0.75f : 1.f);
  }
  const float a = (dim ? 0.45f * 0.38f * clipTint : std::min(1.f, 0.38f * clipTint)) * (later ? 0.9f : 1.f);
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
    c->drawRect(top, fillP(withAlpha(shade(base, 0.6f), dim ? 0.6f : 1.f)));
    return shade(base, -0.74f);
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
  const float w = e.r.right() - e.l.left(), h = e.l.height();
  if (h < 16 || w < 24) return false;
  // small on thin or narrow clips, medium otherwise, large only when zoomed in very far
  const int z = h < 44 || w < 70 ? 0 : fS->fV.ppb >= 160 && h >= 80 ? 2 : 1;
  e.out = std::array{4.5f, 6.5f, 9.f}[(size_t)z];  // half its arrow's width: the other half lies on the clip (Ilja, 23 Dec 2026)
  e.rad = std::array{3.5f, 4.5f, 5.f}[(size_t)z];
  return true;
}

bool ArrTimeline::tabAt(int ti, SkPoint p, ArrHit* h) const {
  if (fS->tool != ArrangeScreen::Tool::Pointer) return false;
  const std::vector<song::Clip>& cs = fS->fSong->tracks[(size_t)ti].clips;
  const double b = beatAt(p.x()), reach = (18 + kReach) / fS->fV.ppb;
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
      if (d < -std::min(kInside, r.width() / 4) || d > 2 * e.out + kReach || p.y() < r.top() - 3 || p.y() > r.top() + tabHeight(r) + 2) continue;
      float dist = std::fabs(d - e.out);
      // the tab that has the pointer keeps it a little longer, so two clips that touch do not flip back and forth
      if (k.id == fHover.clipId && fHover.zone == (right ? ArrHit::Repeat : ArrHit::RepeatL)) dist -= 2.5f;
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
  if (!S || fS->tool != ArrangeScreen::Tool::Pointer) return false;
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
  invalidate(r.makeOutset(40, 4));  // the tabs with their count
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
    const float edge = right ? r.right() : r.left(), s = right ? 1.f : -1.f, h = tabHeight(r);
    std::string count;
    float out = e.out;
    if (repeats && mine) {
      const double n = (t.clips[(size_t)e.last].start + t.clips[(size_t)e.last].len - t.clips[(size_t)e.first].start) / fRep.l;
      char q[24];
      if (std::fabs(n - std::round(n)) < 0.03) std::snprintf(q, sizeof q, "\xC3\x97%d", (int)std::lround(n));
      else std::snprintf(q, sizeof q, "\xC3\x97%.1f", n);
      count = q;
      out = std::max(out, textW(x, count, 9.5f) + 9 - e.out);
    } else if (mine && fMoved && (fG == G::StretchR || fG == G::StretchL) && !fStretch.was.empty()) {  // how long it is now against before
      const double was = fStretch.was.front().second.get("len").num();
      if (int a, b; was > 0 && fS->fSong->findClip(fStretch.was.front().first, a, b)) count = std::to_string((int)std::lround(fS->fSong->tracks[(size_t)a].clips[(size_t)b].len / was * 100)) + "%";
      out = std::max(out, textW(x, count, 9.5f) + 9 - e.out);
    }
    // the tab: the clip's own name strip going on past its end, on an opaque piece of the lane so a clip beside it does not show through
    const SkRect show = right ? SkRect::MakeLTRB(edge - kOverlap, r.top() - 1, edge + out, r.top() + h) : SkRect::MakeLTRB(edge - out, r.top() - 1, edge + kOverlap, r.top() + h);
    const SkRect tab = right ? SkRect::MakeLTRB(edge - 2 * kOverlap, r.top(), edge + out, r.top() + h) : SkRect::MakeLTRB(edge - out, r.top(), edge + 2 * kOverlap, r.top() + h);
    SkRRect shape;
    const SkVector o{e.rad, e.rad}, z{0, 0};
    const SkVector corners[4] = {right ? z : o, right ? o : z, right ? o : z, right ? z : o};
    shape.setRectRadii(tab, corners);
    // on the next clip the tab would run into that clip's name strip: a soft shadow on it; the tab itself keeps the clip's colour
    const bool onNext = std::any_of(t.clips.begin(), t.clips.end(), [&](const song::Clip& q) {
      const float a = xOf(q.start), b = xOf(q.start + q.len);
      return q.id != k.id && (right ? a < edge + out + 1 && b > edge + 1 : b > edge - out - 1 && a < edge - 1);
    });
    if (onNext) {  // plain round rects: Skia keeps their blurred picture, so this costs next to nothing
      static const sk_sp<SkMaskFilter> soft = SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, 3.5f), tight = SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, 1.2f);
      const SkRect from = right ? SkRect::MakeLTRB(edge - kShade, r.top(), edge + out, r.top() + h) : SkRect::MakeLTRB(edge - out, r.top(), edge + kShade, r.top() + h);
      c->save();
      c->clipRect(right ? SkRect::MakeLTRB(edge, r.top(), edge + out + kShade, r.bottom()) : SkRect::MakeLTRB(edge - out - kShade, r.top(), edge, r.bottom()), false);
      SkPaint dark = fillP(SkColorSetARGB(190, 0, 0, 0));
      dark.setAntiAlias(true);
      dark.setMaskFilter(soft);
      c->drawRRect(SkRRect::MakeRectXY(from.makeOffset(s, 2), e.rad, e.rad), dark);
      dark.setColor(SkColorSetARGB(110, 0, 0, 0));
      dark.setMaskFilter(tight);
      c->drawRRect(SkRRect::MakeRectXY(from.makeOffset(0, 0.5f), e.rad, e.rad), dark);
      c->restore();
    }
    c->save();
    c->clipRect(show, false);  // whole pixels where it meets the name strip: no seam
    c->clipRRect(shape, true);
    c->drawRect(tab, fillP(!th.lk ? shaded(pageC(0xff1e2023)) : fS->trackShown(ti) ? th.lkSel : th.lkLane));
    if (!th.lk && fS->trackShown(ti)) c->drawRect(tab, fillP(withAlpha(th.accent, 0.04f)));
    const SkColor nameInk = clipFace(c, th, tab, t, k, seld);
    if (!th.lk && !seld && fS->fV.ppb >= 8)  // the clip's thin top edge goes on too
      c->drawRect(SkRect::MakeLTRB(tab.left(), tab.top(), tab.right(), tab.top() + 1), fillP(withAlpha(mix(clipBase(th, t, k), 0xff000000, 0.55f), 0.6f)));
    if (fS->fLaunch.state(t.id)) c->drawRect(tab, fillP(withAlpha(th.flat ? th.lkLane : SkColor(0xff1e2023), 0.68f)));
    c->restore();
    // the arrow (or the count) in the ink of "14 notes · 8 bars", half on the clip, half on the part that sticks out
    const SkColor full = seld || th.lk ? nameInk : 0xffffffff;
    const SkColor ink = withAlpha(full, onTab ? 0.95f : 0.62f);
    const float room = out + e.out, cx = edge + s * ((out - e.out) / 2 + (count.empty() ? 0.6f : 0)),  // clear of the clip's name
                cy = r.top() + h / 2;
    if (!count.empty()) {
      textAt(c, x, count, cx - textW(x, count, 9.5f) / 2, cy + 3.4f, 9.5f, ink, false, true);
    } else {
      const float w = 1.2f, q = std::max(2.f, std::min((room - 4.4f - w) / 2, (h - 3 - w) / 2.5f)), y = cy + 0.2f * q;
      SkPath p;
      p.addArc(SkRect::MakeLTRB(cx - q, y - q, cx + q, y + q), -72, 306);
      p.moveTo(cx + 0.48f * q, y - 1.39f * q);
      p.lineTo(cx + 0.17f * q, y - 0.91f * q);
      p.lineTo(cx + 0.74f * q, y - 0.61f * q);
      SkPaint l = lineP(ink, w);
      l.setAntiAlias(true);
      l.setStrokeCap(SkPaint::kRound_Cap);
      l.setStrokeJoin(SkPaint::kRound_Join);
      c->drawPath(p, l);
    }
    // the resize line under it
    const float a = r.top() + h + 3, b = r.bottom() - 3;
    if (b - a >= 4) {
      const float w = onLine ? 2 : 1, lx = right ? edge - 1 - w : edge + 1;
      c->drawRect(SkRect::MakeXYWH(lx, a, w, b - a), fillP(withAlpha(mix(clipBase(th, t, k), pageC(0xffffffff), 0.58f), onLine ? 1.f : 0.6f)));
    }
  }
}

}  // namespace fn::ui
