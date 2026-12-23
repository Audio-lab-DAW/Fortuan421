// Fortuan Native (task NUI stage 3): frame statistics and the perf HUD (frame time, UI ms, GPU ms, refresh rate).
// Drawn with Skia into the same surface as everything else (no second canvas, no own timer).
#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "include/core/SkRect.h"
#include "platform/platform.h"

class SkCanvas;

namespace fn {
class TextKit;

class FrameStats {
 public:
  static constexpr int kN = 240;
  void add(const FrameTiming& t);
  int count() const { return fCount; }
  uint64_t drawn() const { return fDrawn; }
  // over the last `n` frames (n <= count): average and 95th percentile
  double avgInterval(int n = 120) const { return avg(&FrameTiming::intervalMs, n); }
  double avgCpu(int n = 120) const { return avg(&FrameTiming::cpuMs, n); }
  double avgGpu(int n = 120) const { return avg(&FrameTiming::gpuMs, n); }
  double p95Cpu(int n = 120) const { return p95(&FrameTiming::cpuMs, n); }
  double p95Interval(int n = 120) const { return p95(&FrameTiming::intervalMs, n); }
  const FrameTiming& at(int back) const { return fRing[(fHead - 1 - back + kN * 2) % kN]; }  // 0 = newest

 private:
  double avg(double FrameTiming::*m, int n) const;
  double p95(double FrameTiming::*m, int n) const;
  std::array<FrameTiming, kN> fRing{};
  int fHead = 0, fCount = 0;
  uint64_t fDrawn = 0;
};

struct HudInfo {
  std::string backend;
  double displayHz = 0;
  int shapes = 0;
  bool animating = true;
  float scale = 1;
  int widthPx = 0, heightPx = 0;
  double dirtyShare = 0;  // stage 4: share of the window redrawn in the last frame
  int dirtyRects = 0, views = 0;
  bool shapesShown = true;  // the shape test is on screen (otherwise its count means nothing)
};

// Where the read-out sits (window points): `at` = the corner the user dragged it to (null = top right), kept inside the view.
SkRect hudRect(bool simple, const SkPoint* at, float viewW, float viewH);
// The full panel: numbers plus a 240-frame graph of frame interval (bars) and UI ms / GPU ms (lines).
void drawHud(SkCanvas* c, const TextKit& text, const FrameStats& s, const HudInfo& info, const SkRect& at);
// The simple one: only the frame rate.
void drawHudSimple(SkCanvas* c, const TextKit& text, double fps, const SkRect& at);

}  // namespace fn
