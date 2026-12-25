// Fortuan Native: what Live changes in the tracks and in the ruler (docs/native-ui/live-screen.md): the parts that do not play
// are a little darker, a held track shows its own thin playhead, a part's name in the ruler has an arrow that plays it.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "core/parts_live.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

void playArrow(SkCanvas* c, SkPoint m, float r, SkColor ink) {
  SkPath p;
  p.moveTo(m.x() - r * 0.7f, m.y() - r);
  p.lineTo(m.x() + r, m.y());
  p.lineTo(m.x() - r * 0.7f, m.y() + r);
  p.close();
  c->drawPath(p, fillP(ink));
}

// one see-through rectangle on each side, as high as the rows that share their part: a held track may be in another one
void ArrTimeline::paintAway(SkCanvas* c, const Ctx& x, const SkRect& clip) {
  const song::Song& S = *fS->fSong;
  const SkPaint away = fillP(withAlpha(SK_ColorBLACK, x.th.light ? 0.10f : 0.26f));
  float top = clip.top();
  double a = 0, b = 0;
  if (!fS->liveSpan(a, b)) return;
  auto shade = [&](double sa, double sb, float y0, float y1) {
    y0 = std::max(y0, clip.top());
    y1 = std::min(y1, clip.bottom());
    if (y1 <= y0) return;
    const float l = xOf(sa), r = xOf(sb);
    if (l > clip.left()) c->drawRect(SkRect::MakeLTRB(clip.left(), y0, std::min(l, clip.right()), y1), away);
    if (r < clip.right()) c->drawRect(SkRect::MakeLTRB(std::max(r, clip.left()), y0, clip.right(), y1), away);
  };
  if (fS->livePlay().anyHeld() && fS->heldRow < 0)
    for (size_t i = 0; i < S.tracks.size(); ++i) {
      double ta = 0, tb = 0;
      if (!fS->rowShown((int)i) || !fS->liveSpanOf((int)i, ta, tb) || (ta == a && tb == b)) continue;
      const float y0 = fS->fRowY[i] - fS->fV.y0, y1 = fS->rowEndShown((int)i) - fS->fV.y0;
      shade(a, b, top, y0);
      shade(ta, tb, y0, y1);
      top = std::max(top, y1);
    }
  shade(a, b, top, clip.bottom());
}

bool ArrTimeline::heldAt(int t, float& px) const {
  const std::string& id = fS->fSong->tracks[(size_t)t].id;
  double b = 0;
  if (!fS->rowShown(t) || !fS->livePlay().held(id) || !fS->livePlay().heldBeat(id, b)) return false;
  px = LinePos::snap(this, xOf(b));
  return true;
}

void ArrTimeline::paintHeld(SkCanvas* c, const Ctx& x) {
  const song::Song& S = *fS->fSong;
  if (!fS->livePlay().anyHeld() || !fS->playing()) return;
  const SkRect ar = area();
  for (int t = 0; t < (int)S.tracks.size(); ++t) {
    float px = 0;
    if (!heldAt(t, px) || px < ar.left() || px > ar.right()) continue;
    const float y0 = fS->fRowY[(size_t)t] - fS->fV.y0 + fS->shiftOf(t), y1 = y0 + fS->rowHeight(t);
    if (y1 < ar.top() || y0 > ar.bottom()) continue;
    c->drawRect(LinePos::line(this, px, 1, std::max(ar.top(), y0 + 1), std::min(ar.bottom(), y1 - 1)), fillP(x.th.ink));
  }
}

void ArrTimeline::heldTo() {
  if (!fS->livePlay().anyHeld()) { fHeldPos.clear(); return; }
  bool moved = false;
  for (int t = 0; t < (int)fS->fSong->tracks.size(); ++t) {
    float px = 0;
    if (heldAt(t, px)) moved |= fHeldPos[fS->fSong->tracks[(size_t)t].id].moved(this, px, area().left(), area().right());
  }
  if (moved) overlayMoved();
}

// ============================================================================================ the ruler

SkRect ArrRuler::partTag(int i) const {
  const song::Song* S = fS->fSong.get();
  if (!partsLive || !S || i < 0 || i >= (int)S->sections.size()) return SkRect::MakeEmpty();
  const song::Section& s = S->sections[(size_t)i];
  size_t n = 0;
  for (unsigned char ch : s.name) n += (ch & 0xC0) != 0x80;
  const float a = std::max(0.f, float((s.start - fS->fV.x0) * fS->fV.ppb)), w = 30 + std::min<size_t>(n, 24) * 6.6f;
  return SkRect::MakeXYWH(std::min(a, std::max(0.f, bounds().width() - w)), kRowA, w, kH - kRowA - 1);
}

// the name comes when the pointer rests on the part's line: on the way up to the ruler it passes the lines, and a click there is
// for the playhead
void ArrRuler::partAt(SkPoint p, int line) {
  if (fPart >= 0 && (line == fPart || partTag(fPart).contains(p.x(), p.y()))) { fPartNext = -1; return; }
  setPart(-1);
  if (line == fPartNext) return;
  fPartNext = partsLive ? line : -1;
  if (fPartNext >= 0 && window()) wakeAt(fPartT = window()->now() + 0.2);
}

void ArrRuler::setPart(int i) {
  if (i == fPart) return;
  fPart = i;
  tip = i < 0 || !partsLive ? "" : "Live from this part: it goes round until you choose another";
  if (partsLive) invalidate();
}

void drawPartTag(SkCanvas* c, const Ctx& x, const SkRect& q, const song::Section& s) {
  const float r = ctlCorner(4);
  const SkColor f = mix(s.color, x.th.strip, 0.35f);
  c->drawRRect(SkRRect::MakeRectXY(q, r, r), fillP(f));
  playArrow(c, {q.left() + 11, q.centerY()}, 4.5f, x.th.ink);
  c->save();
  c->clipRect(q.makeInset(4, 0));
  textAt(c, x, s.name, q.left() + 21, q.centerY() + 4, 11, x.th.ink);
  c->restore();
}

}  // namespace fn::ui
