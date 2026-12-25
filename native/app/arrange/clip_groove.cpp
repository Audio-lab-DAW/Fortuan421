// Fortuan Native: how a clip with a groove (song/groove.h) shows it in the arrangement. In its name strip the groove's sign
// and name; under the strip a thin line with a mark for every note or hit the groove moved, from its own place to where it
// plays now: orange = earlier, blue = later, as in the Groove window and in Quantize. Zoomed far out only the sign is left.
#include <cmath>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"

namespace fn::ui {

namespace {
constexpr SkColor kEarlier = 0xffff9f43, kLater = 0xff4cc9f0;  // colour: as in the note editor's quantize picture
constexpr float kBand = 5;     // points under the name strip; the notes begin below it
constexpr float kMostTight = 3;  // 1/16 closer than this: no marks
}  // namespace

// at x in the name strip; how much room it took
float ArrTimeline::drawGroove(SkCanvas* c, const Ctx& x, const song::Clip& k, float at, const SkRect& r, SkColor ink) {
  const SkColor col = withAlpha(ink, k.grooveSet.off ? 0.4f : 0.85f);
  const float foot = r.top() + 11.5f;
  const float px[] = {0, 3.4f, 5.6f, 9.f}, h[] = {7, 4, 6, 3.5f};  // four blocks, the 2nd and the 4th late
  for (int i = 0; i < 4; ++i) c->drawRect(SkRect::MakeXYWH(at + px[i], foot - h[i], 1.8f, h[i]), fillP(col));
  const float w = textW(x, k.groove->name, 7.8f);
  if (at + 14 + w + 6 > r.right()) return 16;
  textAt(c, x, k.groove->name, at + 14, r.top() + 11.5f, 7.8f, col);
  if (k.grooveSet.off) c->drawRect(SkRect::MakeXYWH(at, r.top() + 8, 14 + w, 1), fillP(col));  // crossed out: it is on the clip but moves nothing
  return 14 + w + 8;
}

void ArrTimeline::drawShifts(SkCanvas* c, const Ctx&, const song::Clip& k, const SkRect& r) {
  const double ppb = fS->fV.ppb;
  if (ppb * 0.25 < kMostTight || r.height() < 30) return;
  const float y = r.top() + kClipHead, w = bounds().width(), one = 1 / std::max(1.f, pixelScale());
  const double still = 0.003 * (fS->song() ? fS->song()->tempo.bpmAt(k.start) : 120) / 60;  // 3 ms: nobody hears that
  bool any = false;
  float last[2] = {-1e9f, -1e9f};
  auto mark = [&](double was, double now) {
    if (std::fabs(now - was) < still) return;
    float a = xOf(k.start + was), b = xOf(k.start + now);
    if (std::max(a, b) < 0 || std::min(a, b) > w) return;
    if (!any) { c->drawRect(SkRect::MakeLTRB(std::max(0.f, r.left()), y, std::min(w, r.right()), y + kBand), fillP(SkColorSetARGB(110, 0, 0, 0))); any = true; }
    const bool late = b > a;
    if (std::fabs(b - a) < 2) { if (late) a = b - 2; else a = b + 2; }
    const float l = std::min(a, b), e = std::max(a, b);
    if (std::fabs(b - last[late]) < one) return;  // the other notes of a chord
    last[late] = b;
    c->drawRect(SkRect::MakeLTRB(l, y + 2, e, y + 3), fillP(late ? kLater : kEarlier));
    c->drawRect(SkRect::MakeXYWH(late ? b - 2 : b, y, 2, kBand), fillP(late ? kLater : kEarlier));
  };
  if (k.midi) {
    for (const song::Note& n : k.notes) if (n.g != 0) mark(n.s - n.g, n.s);
  } else {
    for (size_t i = 1; i + 1 < k.warp.size(); ++i)
      if (const double b = k.warp[i].b - k.off; b >= 0 && b < k.len) mark(k.warp[i].base() - k.off, b);
  }
}

}  // namespace fn::ui
