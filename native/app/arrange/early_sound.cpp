// Fortuan Native: sound from before Record (Ilja, 24 Dec 2026). A recording on an armed track holds the seconds before you pressed
// Record too, hidden left of the clip's start. While the clip is selected that sound shows there, pale, as far as the track is
// free; pulling the clip's left edge brings it in. Part of the row's own painting: it is painted when the row is.
#include <algorithm>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::ui {

bool ArrTimeline::earlySpan(int ti, int ci, double& a, double& b) const {
  const song::Track& t = fS->fSong->tracks[(size_t)ti];
  const song::Clip& k = t.clips[(size_t)ci];
  if (k.early <= 0 || k.off < 0.01 || k.off * 60 / fS->fSong->bpm > k.early * 1.02 + 0.01 || k.midi || k.rev || (k.chain >= 0 && k.repI > 0)) return false;
  const song::TempoMap& m = fS->fSong->tempo;
  b = k.start;
  a = std::max(0.0, m.on() && !(k.warpOn && k.warp.size() > 1) ? m.unline(m.line(k.start) - k.off) : k.start - k.off);
  for (const song::Clip& o : t.clips) if (o.start < k.start && o.id != k.id) a = std::max(a, std::min(b, o.start + o.len));
  return b - a > 1e-3;
}

void ArrTimeline::drawEarly(SkCanvas* c, const Ctx& x, int ti, int ci, float y, float h) {
  double a, b;
  song::Track& t = fS->fSong->tracks[(size_t)ti];
  if (!fS->sel.count(t.clips[(size_t)ci].id) || !earlySpan(ti, ci, a, b)) return;
  const SkRect r = SkRect::MakeLTRB(xOf(a) + 0.5f, y + 1.5f, xOf(b) - 0.5f, y + h - 1.5f);
  if (r.width() < 2 || r.right() < 0 || r.left() > bounds().width()) return;
  const SkColor ink = x.th.clipCol(t.color);
  c->save();
  c->clipRect(r);
  c->drawRect(r, fillP(withAlpha(ink, 0.14f)));
  const SkRect body = SkRect::MakeLTRB(r.left(), r.top() + kClipHead, r.right(), r.bottom());
  if (body.height() > 3) {  // the wave as the clip would show it: for this moment the clip is its early part
    song::Clip& k = t.clips[(size_t)ci];
    const song::Clip was = k;
    const song::TempoMap& m = fS->fSong->tempo;
    k.off -= m.on() && !(k.warpOn && k.warp.size() > 1) ? m.line(b) - m.line(a) : b - a;
    k.start = a;
    k.len = b - a;
    k.id += "|early";
    drawWaveIn(c, x.th, ti, ci, SkRect::MakeLTRB(xOf(a), body.top(), xOf(b), body.bottom()), 0.4f);
    k = was;
  }
  const std::string say = "before Record";
  const SkFont f = x.text.inter(500, 9);
  if (r.width() > utf8::width(f, say) + 12) utf8::draw(c, say, std::max(r.left(), 0.f) + 5, r.top() + 11, f, fillP(withAlpha(x.th.ink, 0.6f)));
  const SkScalar iv[] = {3, 3};
  SkPaint e = lineP(withAlpha(ink, 0.55f), 1);
  e.setPathEffect(SkDashPathEffect::Make(iv, 0));
  c->drawRect(r.makeInset(0.5f, 0.5f), e);
  c->restore();
}

}  // namespace fn::ui
