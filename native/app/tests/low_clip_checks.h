// Fortuan Native: the arrangement zoomed out (Ilja, 25 Dec 2026). A low clip has no name strip: notes, wave and automation have the
// whole clip and the name floats over them; it steps back a little while the pointer is near it. Thin automation lanes show their
// names whole. Part of lanes_test.
#pragma once
#include <functional>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"

inline void lowClipChecks(fn::AppCore& app, const std::string& out, double& now, int W, int H, int track, const std::string& volKey,
                          const std::function<void(double)>& settle, const std::function<void(bool, const std::string&)>& check) {
  using namespace fn;
  using T = ui::ArrTimeline;
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A->song();
  // ---- the places depend on the height alone, and go gradually
  bool even = true, full = true;
  float top0 = 0, top1 = 0;
  for (float h = 5; h <= 90; h += 0.25f) {
    const SkRect r = SkRect::MakeXYWH(10, 20, 100, h), b = T::clipBody(r), n = T::noteBox(r);
    even &= h == 5 || (std::fabs(b.top() - top0) < 0.3f && std::fabs(n.top() - top1) < 0.35f);
    if (h <= 30) full &= b.top() <= r.top() + 1.5f && b.bottom() >= r.bottom() - 1.5f;
    top0 = b.top();
    top1 = n.top();
  }
  check(even, "a clip's strip goes gradually with its height");
  check(full, "a low clip's content has the whole clip");
  check(T::clipBody(SkRect::MakeXYWH(0, 0, 100, 71)).top() == 16 && T::noteBox(SkRect::MakeXYWH(0, 0, 100, 71)).top() == 19, "on a usual clip it stands under the strip, as before");

  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
  SkPixmap pm;
  auto shot = [&](const std::string& name) {
    app.draw(surf->getCanvas(), W * 2, H * 2, 2, now, true);
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  };
  ui::ArrView& v = A->view();
  const float scale = v.scale, laneH = v.laneH;
  const double ppb = v.ppb, x0 = v.x0;
  const float y0 = v.y0;
  v.ppb = 3;
  v.x0 = std::max(0.0, S->tracks[(size_t)track].clips[0].start - 4);
  auto size = [&](float row, float lane) {
    A->setTrackScale(row / v.rowH);
    v.laneH = lane;
    A->edited(false);
    v.y0 = std::max(0.f, A->rowTop(track) - 200);
    settle(0.4);
  };
  auto away = [&] { app.pointer({PointerEvent::Move, 700, 5}); settle(0.8); };
  S->setLanes(track, {});
  for (float h : {74.f, 48.f, 40.f, 24.f, 14.f}) { size(h, 14); away(); shot("low-clips-" + std::to_string((int)h)); }
  // ---- the name steps back a little, and comes again
  size(24, 14);
  A->sel.clear();
  // the third clip begins with a rest: nothing but the clip's ground is under its name
  A->edited(false);
  away();
  const SkRect tw = A->timeline()->winRect(), r = A->timeline()->clipRect(track, 2).makeOffset(tw.left(), tw.top());
  auto light = [&] {  // the brightest there: the letters
    int most = 0;
    for (int y = int(r.top() * 2) + 4; y < int(r.top() * 2) + 22; ++y)
      for (int x = int(r.left() * 2) + 12; x < int(std::min(r.right() - 6, r.left() + 40) * 2); ++x) most = std::max(most, (int)SkColorGetG(pm.getColor(x, y)));
    return most;
  };
  shot("low-name");
  const int before = light();
  app.pointer({PointerEvent::Move, r.left() + 20, r.top() - 6});  // near it, not on the clip yet
  settle(0.8);
  shot("low-name-near");
  const int near1 = light();
  check(near1 < before - 25 && near1 > before / 2, "near the pointer a low clip's name steps back, but stays (" + std::to_string(before) + " to " + std::to_string(near1) + ")");
  check(!app.needsFrame(now + 1 / 60.0), "then nothing moves");
  away();
  shot("low-name-after");
  check(std::abs(light() - before) <= 2, "and it comes back (" + std::to_string(light()) + ")");
  // ---- a selected low clip: a light line along its top, its name as light as before
  A->select({S->tracks[(size_t)track].clips[2].id}, false);
  away();
  shot("low-selected");
  const SkColor line = pm.getColor(int((r.left() + 12) * 2), int((r.top() + 1.25f) * 2)), body = pm.getColor(int((r.left() + 12) * 2), int((r.bottom() - 3) * 2));
  check((int)SkColorGetG(line) > (int)SkColorGetG(body) + 40 && light() > before - 15, "a selected low clip has a light line on top, and its name reads");
  A->sel.clear();
  A->edited(false);
  // ---- thin automation lanes: the name is whole, in the middle of its row
  S->showLane(track, volKey, true);
  S->showLane(track, "p:t:" + S->tracks[(size_t)track].id + ":pan", true);
  for (float lane : {14.f, 18.f, 26.f}) {
    size(24, lane);
    away();
    shot("low-lanes-" + std::to_string((int)lane));
    const SkRect hw = A->headers()->winRect();
    const float top = hw.top() + A->laneTop(track, 0) - v.y0, left = hw.left() + S->tracks[(size_t)track].depth * 14.f + 26;
    int first = -1, last = -1;
    const SkColor ground = pm.getColor(int(left * 2) - 3, int((top + lane / 2) * 2));
    for (int y = int(top * 2) + 1; y < int((top + lane - 1) * 2); ++y)
      for (int x = int(left * 2); x < int((left + 45) * 2); ++x)
        if (std::abs((int)SkColorGetG(pm.getColor(x, y)) - (int)SkColorGetG(ground)) > 40) { if (first < 0) first = y; last = y; break; }
    const float a = first / 2.f - top, b = top + lane - last / 2.f;
    check(first > 0 && a >= 1 && b >= 1.5f && std::fabs(a - b) < 4, "a lane of " + std::to_string((int)lane) + " points shows its whole name in the middle (" + std::to_string(a) + " over it, " + std::to_string(b) + " under it)");
  }
  v.ppb = ppb; v.x0 = x0; v.y0 = y0; v.laneH = laneH;
  A->setTrackScale(scale);
  A->edited(false);
  settle(0.2);
}
