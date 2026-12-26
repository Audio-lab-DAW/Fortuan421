// Fortuan Native: what Live changes in the tracks and in the ruler (docs/native-ui/live-screen.md): the parts that do not play
// are a little darker, a held track shows its own thin playhead.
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

LoopSpan roundSpan(const ArrangeScreen* A, double beat0, double ppb) {
  LoopSpan L = loopSpan(A, beat0, ppb);
  double a = 0, b = 0;
  if (A->liveSpan(a, b)) L = {true, true, a, b, float((a - beat0) * ppb), float((b - beat0) * ppb)};
  return L;
}

// the hairlines at the ends of what goes round, behind the clips. In Live a held track has them at its own part
void ArrTimeline::paintRound(SkCanvas* c, const LoopSpan& loop, const SkRect& clip) {
  float top = clip.top();
  auto lines = [&](const LoopSpan& L, float y0, float y1) {
    y0 = std::max(y0, clip.top());
    y1 = std::min(y1, clip.bottom());
    if (y1 > y0) drawLoopLines(c, this, L, y0, y1);
  };
  double a = 0, b = 0;
  if (fS->fSong && fS->livePlay().anyHeld() && fS->heldRow < 0 && fS->liveSpan(a, b))
    for (size_t i = 0; i < fS->fSong->tracks.size(); ++i) {
      double ta = 0, tb = 0;
      if (!fS->rowShown((int)i) || !fS->liveSpanOf((int)i, ta, tb) || (ta == a && tb == b)) continue;
      const float y0 = fS->fRowY[i] - fS->fV.y0, y1 = fS->rowEndShown((int)i) - fS->fV.y0;
      lines(loop, top, y0);
      lines({true, true, ta, tb, xOf(ta), xOf(tb)}, y0, y1);
      top = std::max(top, y1);
    }
  lines(loop, top, clip.bottom());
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

}  // namespace fn::ui
