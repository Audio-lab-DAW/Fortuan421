// Fortuan Native (task WLP stream 5): warp markers drawn inside audio clips with the web app's look (the page's wzDeco).
// Every warped clip: a short mark at each hit marker, a longer one with a head where a marker was set by hand, in the wave's own
// colour. The marker under the pointer or being dragged is a white line from top to foot. The clip under the Warp tool (its warp
// view, see warp_bar.h) has amber lines (light grey in the flat look) from top to foot instead, the dark band with the grid dots, larger handles, and while a
// marker is dragged the stretch of the two parts beside it ("112%").
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/warp_bar.h"
#include "include/core/SkPath.h"

namespace fn::ui {

namespace {
// a marker and the writing about it: amber, in the flat look the text's grey; the one in use is white, there with the accent
SkColor markC(U8CPU a) { return flatLook() ? SkColorSetA(pageTheme().ink, a) : pageC(SkColorSetARGB(a, 0xff, 0xd6, 0x5a)); }
SkColor tellC(U8CPU a) { return flatLook() ? SkColorSetA(pageTheme().ink, a) : pageC(SkColorSetARGB(a, 0xff, 0xe3, 0x9a)); }
}  // namespace

// the lines of a grid over a clip: 0 = a step, 1 = a beat, 2 = a bar. Too close together: beats only, then bars only
void ArrTimeline::warpLines(const song::Clip& k, const SkRect& r, double st, const std::function<void(float, int)>& f) const {
  const song::SigMap& sg = fS->song()->sigs;
  const double b0 = std::max(k.start, beatAt(std::max(r.left(), 0.f))), b1 = std::min(k.start + k.len, beatAt(std::min(r.right(), bounds().width())));
  if (st * fS->fV.ppb < 6) st = std::max(st, 1.0);
  const bool bars = st * fS->fV.ppb < 6;
  int n = 0;
  for (double b = std::max(0.0, b0); b <= b1 && n < 4000;) {
    const song::SigMap::Pos p = sg.pos(b);
    if (p.len <= 0) return;
    for (int i = bars ? 0 : std::max(0, (int)std::floor((b - p.start) / st) - 1); i * st < p.len - 1e-6 && n < 4000; ++i) {
      const double at = p.start + i * st;
      if (at > b1 + 1e-6) return;
      if (at >= b0 - 1e-6) { f(xOf(at), i == 0 ? 2 : std::fabs(i * st - std::round(i * st)) < 1e-6 ? 1 : 0); ++n; }
      if (bars) break;
    }
    b = p.start + p.len + 1e-7;
  }
}

ArrTimeline::WarpPiece ArrTimeline::warpPieceAt(SkPoint p, uint32_t mods) const {
  if (!(mods & kShift) || !fS->song() || fS->tool != ArrangeScreen::Tool::Warp || !fS->warpBar()) return {};
  const ArrHit h = hitAt(p);
  if (h.track < 0 || h.clip < 0 || h.zone == ArrHit::Lane) return {};
  const song::Clip& c = fS->song()->tracks[(size_t)h.track].clips[(size_t)h.clip];
  if (!fS->warpBar()->has(c.id) || !c.warpOn || c.warp.size() < 2 || warpMarkerAt(c, h, p.x()) >= 0) return {};
  const double b = beatAt(p.x()) - c.start + c.off;
  for (size_t i = 0; i + 1 < c.warp.size(); ++i) if (b >= c.warp[i].b && b < c.warp[i + 1].b) return {c.id, (int)i};
  return {};
}

void ArrTimeline::hoverPiece(SkPoint p, uint32_t mods) {
  const WarpPiece q = warpPieceAt(p, mods);
  if (q == fPiece) return;
  for (const std::string& id : {fPiece.clipId, q.clipId})
    if (int a, b; !id.empty() && fS->song()->findClip(id, a, b)) invalidate(clipRect(a, b));
  fPiece = q;
}

// the piece under Shift: lit, with an arrow each way; while it slides, where its markers were and how far it went
void ArrTimeline::drawWarpPiece(SkCanvas* c, const Ctx& x, const song::Clip& k, float top, float bottom) {
  if (fPiece.k < 0 || fPiece.clipId != k.id || fPiece.k + 1 >= (int)k.warp.size()) return;
  const bool slides = fG == G::WarpPiece;
  const double og = k.start - k.off;
  const float x0 = xOf(og + k.warp[(size_t)fPiece.k].b), x1 = xOf(og + k.warp[(size_t)fPiece.k + 1].b), w = x1 - x0;
  if (w < 6) return;
  c->drawRect(SkRect::MakeLTRB(x0, top, x1, bottom), fillP(flatLook() ? withAlpha(pageTheme().accent, slides ? 0.4f : 0.25f) : markC(slides ? 0x3d : 0x24)));
  const float cx = (x0 + x1) / 2, cy = (top + bottom) / 2, a = std::min(9.f, w / 5);
  for (const float d : {-1.f, 1.f}) {
    SkPath t;
    t.moveTo(cx + d * (a + 3), cy); t.lineTo(cx + d * 3, cy - a * .7f); t.lineTo(cx + d * 3, cy + a * .7f); t.close();
    SkPaint p = fillP(pageC(0xebffffff));
    p.setAntiAlias(true);
    c->drawPath(t, p);
  }
  if (!slides || fWarp0.size() != k.warp.size()) return;
  double moved = 0;
  for (int i : {fPiece.k, fPiece.k + 1}) {
    if (i < 1 || i + 1 >= (int)k.warp.size()) continue;
    moved = k.warp[(size_t)i].b - fWarp0[(size_t)i].b;
    c->drawRect(SkRect::MakeXYWH(xOf(og + fWarp0[(size_t)i].b), top, 1, bottom - top), fillP(pageC(0x66ffffff)));
  }
  if (std::fabs(moved) < 1e-6) return;
  const double ms = (moved > 0 ? 1 : -1) * std::fabs(fS->song()->tempo.span(og + k.warp[(size_t)std::max(1, fPiece.k)].b - moved, og + k.warp[(size_t)std::max(1, fPiece.k)].b)) * 1000;
  char t[64];
  std::snprintf(t, sizeof t, "%+.2f beats  ·  %+.0f ms", moved, ms);
  const float tw = textW(x, t, 11) + 16;
  c->drawRoundRect(SkRect::MakeXYWH(cx - tw / 2, top + 8, tw, 20), ctlCorner(10), ctlCorner(10), fillP(flatLook() ? x.th.tip : pageC(0xe0080a12)));
  textAt(c, x, t, cx - tw / 2 + 8, top + 22, 11, tellC(0xff), false, true);
}

// the grid the markers go to, as hairlines behind the wave of every clip in the warp view
bool ArrTimeline::warpView(const song::Clip& k) const { return fS->tool == ArrangeScreen::Tool::Warp && fS->warpBar() && fS->warpBar()->has(k.id); }

void ArrTimeline::drawWarpGrid(SkCanvas* c, const song::Clip& k, const SkRect& r) {
  if (fS->tool != ArrangeScreen::Tool::Warp || !fS->warpBar() || !fS->warpBar()->has(k.id) || r.height() < 24) return;
  const double st = fS->warpBar()->grid();
  if (st <= 0) return;
  std::vector<SkPoint> p[3];
  warpLines(k, r, st, [&](float x, int kind) { x = std::round(x) + .5f; p[kind].push_back({x, r.top() + 16}); p[kind].push_back({x, r.bottom() - 1}); });
  SkColor ink[3] = {pageC(0x3a9fd0ff), pageC(0x669fd0ff), pageC(0x8cc4e2ff)};
  if (flatLook()) for (SkColor& i : ink) i = SkColorSetA(pageTheme().lkGrid, SkColorGetA(i));  // the song's own grid colour
  for (int i = 0; i < 3; ++i) if (!p[i].empty()) c->drawPoints(SkCanvas::kLines_PointMode, {p[i].data(), p[i].size()}, lineP(ink[i], 1));
}

void ArrTimeline::drawWarp(SkCanvas* c, const Ctx& x, const song::Clip& k, const SkRect& r, const SkRect& top, SkColor ink) {
  if (!k.warpOn || k.warp.empty()) {
    if (!(fS->tool == ArrangeScreen::Tool::Warp && fS->warpBar() && fS->warpBar()->has(k.id))) return;
  }
  const bool view = warpView(k);
  const double og = k.start - k.off;  // song beat of the recording's start
  const std::vector<song::WarpPt>& P = k.warp;  // in order
  float ty = top.bottom();
  if (view && r.height() > 30) {
    // the band under the name strip with the grid: beats as bigger dots, the snap steps as small ones
    const SkRect band = SkRect::MakeLTRB(r.left(), ty, r.right(), ty + 12);
    c->drawRect(band, fillP(flatLook() ? withAlpha(x.th.display, 0.55f) : pageC(0x8c080a12)));
    const double st = fS->warpBar()->grid();
    warpLines(k, r, st > 0 ? st : 1, [&](float px, int kind) {
      const float rr = kind ? 2.f : 1.2f;
      c->drawRect(SkRect::MakeXYWH(px - rr, ty + 6 - rr, rr * 2, rr * 2), fillP(kind ? pageC(0xbfffffff) : pageC(0x59ffffff)));
    });
    ty += 12;
  }
  if (!k.warpOn) return;
  if (view) drawWarpPiece(c, x, k, ty, r.bottom());
  const bool dragging = fG == G::Warp && fClipId == k.id;
  // outside the warp view (Ilja, 24 Dec: hit markers, only on a warped clip): a short mark at every hit, a longer one with a head
  // where a marker was set by hand
  const float tall = r.bottom() - 3 - ty;
  const bool low = tall < 24;
  const SkColor bright = waveBright(ink, x.th);
  const SkPaint hitP = fillP(withAlpha(mix(bright, ink, 0.7f), SkColorGetA(ink) / 255.f * 0.8f)), ownP = fillP(mix(bright, ink, 0.88f));
  const float dpr = std::max(1.f, pixelScale());
  float before = -1e9f;
  for (size_t i = 1; i + 1 < P.size(); ++i) {  // the first and last marker are the clip's ends: no handle
    const float wx = xOf(k.rev && !view ? 2 * k.start + k.len - og - P[i].b : og + P[i].b);  // turned round with the wave
    if (wx < r.left() - 1 || wx > r.right() + 1) continue;
    const bool hot = (fHover.zone == ArrHit::WarpMarker && fHover.clipId == k.id && fHover.marker >= 0 &&
                      std::fabs(k.warp[(size_t)fHover.marker].s - P[i].s) < 1e-9) ||
                     (dragging && fDotIdx >= 0 && fDotIdx < (int)fWarp0.size() && std::fabs(fWarp0[(size_t)fDotIdx].s - P[i].s) < 1e-9) ||
                     (view && fS->warpPicked(k, P[i].s));
    if (!view && !hot) {
      const bool hit = P[i].hit;
      if (tall < 3 || (hit && wx - before < 3)) continue;
      before = wx;
      ++warpMarks;
      const float len = hit ? (low ? 3.f : 5.f) : (low ? 5.f : 8.f);
      const float at = std::round((wx - 0.5f) * dpr) / dpr;  // on whole pixels, like the clip's bar lines
      c->drawRect(SkRect::MakeXYWH(at, ty, 1, len), hit ? hitP : ownP);
      if (!hit) {
        const float hw = low ? 2.5f : 3.5f;
        c->drawPath(SkPath::Polygon({{{at + 0.5f - hw, ty}, {at + 0.5f + hw, ty}, {at + 0.5f, ty + (low ? 3.f : 4.f)}}}, true), ownP);
      }
      continue;
    }
    const float lw = hot ? 1.5f : 1.f, hw = hot ? 6.f : view ? 4.5f : 4.f, hh = hot ? 8.f : view ? 6.f : 5.f;
    if (view) c->drawRect(SkRect::MakeXYWH(wx + lw / 2, ty, 1, r.bottom() - ty), fillP(0x73000000));  // reads on light waves too
    c->drawRect(SkRect::MakeXYWH(wx - lw / 2, ty, lw, r.bottom() - ty), fillP(hot ? pageC(0xffffffff) : markC(view ? 0xcc : 0x80)));
    SkPath tab;
    tab.moveTo(wx - hw, ty); tab.lineTo(wx + hw, ty); tab.lineTo(wx, ty + hh); tab.close();
    c->drawPath(tab, fillP(!hot ? markC(0xd9) : flatLook() ? x.th.accent : pageC(0xffffffff)));
    if (hot) { SkPaint e = lineP(flatLook() ? SK_ColorWHITE : pageC(0xffffd35a), 1.2f); e.setAntiAlias(true); c->drawPath(tab, e); }
  }
  // while a marker moves: how much the parts beside it are stretched
  if (view && dragging && fDotIdx >= 0 && fDotIdx < (int)fWarp0.size()) {
    const double ms = fWarp0[(size_t)fDotIdx].s;
    for (size_t i = 1; i < P.size(); ++i) {
      if (std::fabs(P[i - 1].s - ms) > 1e-9 && std::fabs(P[i].s - ms) > 1e-9) continue;
      const float x0 = xOf(og + P[i - 1].b), x1 = xOf(og + P[i].b);
      if (x1 - x0 < 44) continue;
      const double ratio = (P[i].s - P[i - 1].s) / std::max(1e-9, fS->song()->tempo.span(og + P[i - 1].b, og + P[i].b));
      if (std::fabs(ratio - 1) < 0.005) continue;
      const std::string t = std::to_string((int)std::lround(ratio * 100)) + "%";
      textAt(c, x, t, (x0 + x1) / 2 - textW(x, t, 10) / 2, ty + 20, 10, tellC(0xd9), false, true);
    }
  }
}

}  // namespace fn::ui
