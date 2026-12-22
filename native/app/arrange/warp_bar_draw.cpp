// Fortuan Native (task WLP stream 5): warp markers drawn inside audio clips with the web app's look (the page's wzDeco).
// Every warped clip: amber markers, a thin line down from a small handle under the name strip. The clip under the Warp tool
// (its warp view, see warp_bar.h) also gets the dark band with the grid dots, larger handles, and while a marker is dragged
// the stretch of the two parts beside it ("112%").
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/warp_bar.h"
#include "include/core/SkPath.h"

namespace fn::ui {

void ArrTimeline::drawWarp(SkCanvas* c, const Ctx& x, const song::Clip& k, const SkRect& r, const SkRect& top) {
  if (!k.warpOn || k.warp.empty()) {
    if (!(fS->tool == ArrangeScreen::Tool::Warp && fS->warpBar() && fS->warpBar()->clipId() == k.id)) return;
  }
  const bool view = fS->tool == ArrangeScreen::Tool::Warp && fS->warpBar() && fS->warpBar()->clipId() == k.id;
  const double og = k.start - k.off;  // song beat of the recording's start
  std::vector<song::WarpPt> P = k.warp;
  std::sort(P.begin(), P.end(), [](const song::WarpPt& a, const song::WarpPt& b) { return a.s < b.s; });
  float ty = top.bottom();
  if (view && r.height() > 30) {
    // the band under the name strip with the grid: beats as bigger dots, the snap steps as small ones
    const SkRect band = SkRect::MakeLTRB(r.left(), ty, r.right(), ty + 12);
    c->drawRect(band, fillP(pageC(0x8c080a12)));
    double st = std::max(0.0625, fS->snapStep());
    while (st * fS->fV.ppb < 7) st *= 2;
    const double b0 = std::max(k.start, beatAt(std::max(r.left(), 0.f))), b1 = std::min(k.start + k.len, beatAt(r.right()));
    int n = 0;
    for (double b = std::ceil((b0 - 1e-6) / st) * st; b <= b1 + 1e-6 && n < 4000; b += st, ++n) {
      const bool beat = std::fabs(b - std::round(b)) < 1e-6;
      const float px = xOf(b), rr = beat ? 2.f : 1.2f;
      c->drawRect(SkRect::MakeXYWH(px - rr, ty + 6 - rr, rr * 2, rr * 2), fillP(beat ? pageC(0xbfffffff) : pageC(0x59ffffff)));
    }
    ty += 12;
  }
  if (!k.warpOn) return;
  const bool dragging = fG == G::Warp && fClipId == k.id;
  for (size_t i = 1; i + 1 < P.size(); ++i) {  // the first and last marker are the clip's ends: no handle
    const float wx = xOf(og + P[i].b);
    if (wx < r.left() - 1 || wx > r.right() + 1) continue;
    const bool hot = (fHover.zone == ArrHit::WarpMarker && fHover.clipId == k.id && fHover.marker >= 0 &&
                      std::fabs(k.warp[(size_t)fHover.marker].s - P[i].s) < 1e-9) ||
                     (dragging && fDotIdx >= 0 && fDotIdx < (int)fWarp0.size() && std::fabs(fWarp0[(size_t)fDotIdx].s - P[i].s) < 1e-9) ||
                     (view && !dragging && std::fabs(fS->warpSel - P[i].s) < 1e-6);
    const float lw = hot ? 1.5f : 1.f, hw = hot ? 6.f : view ? 4.5f : 4.f, hh = hot ? 8.f : view ? 6.f : 5.f;
    if (view) c->drawRect(SkRect::MakeXYWH(wx + lw / 2, ty, 1, r.bottom() - ty), fillP(0x73000000));  // reads on light waves too
    c->drawRect(SkRect::MakeXYWH(wx - lw / 2, ty, lw, r.bottom() - ty), fillP(hot ? pageC(0xffffffff) : view ? pageC(0xccffd65a) : pageC(0x80ffd65a)));
    SkPath tab;
    tab.moveTo(wx - hw, ty); tab.lineTo(wx + hw, ty); tab.lineTo(wx, ty + hh); tab.close();
    c->drawPath(tab, fillP(hot ? pageC(0xffffffff) : pageC(0xd9ffd65a)));
    if (hot) { SkPaint e = lineP(pageC(0xffffd35a), 1.2f); e.setAntiAlias(true); c->drawPath(tab, e); }
  }
  // while a marker moves: how much the parts beside it are stretched
  if (view && dragging && fDotIdx >= 0 && fDotIdx < (int)fWarp0.size()) {
    const double spb = 60.0 / std::max(1.0, fS->song()->bpm), ms = fWarp0[(size_t)fDotIdx].s;
    for (size_t i = 1; i < P.size(); ++i) {
      if (std::fabs(P[i - 1].s - ms) > 1e-9 && std::fabs(P[i].s - ms) > 1e-9) continue;
      const float x0 = xOf(og + P[i - 1].b), x1 = xOf(og + P[i].b);
      if (x1 - x0 < 44) continue;
      const double ratio = (P[i].s - P[i - 1].s) / std::max(1e-9, (P[i].b - P[i - 1].b) * spb);
      if (std::fabs(ratio - 1) < 0.005) continue;
      const std::string t = std::to_string((int)std::lround(ratio * 100)) + "%";
      textAt(c, x, t, (x0 + x1) / 2 - textW(x, t, 10) / 2, ty + 20, 10, pageC(0xd9ffe39a), false, true);
    }
  }
}

}  // namespace fn::ui
