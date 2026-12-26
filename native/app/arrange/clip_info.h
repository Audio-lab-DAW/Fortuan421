// Fortuan Native: the facts at the right end of a clip's name strip (Ilja's pick of 26 Dec 2026, TX3 RC2 IC2 MO1 LK1 PL0 WN2): its
// kind, what was changed on it, how long one pass is, and a small block for each pass. One quiet line in one size and one ink.
#pragma once
#include <string>

#include "core/ui/view.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {

struct ClipInfo {
  static constexpr int kMostBlocks = 12;
  bool midi = false, warp = false, rev = false, pitch = false;
  double gain = 0;               // dB
  double bars = 0;               // the length of one pass
  double times = 1;              // how often it plays
  int passes = 0;                // blocks: 0 = not repeated
  float played[kMostBlocks] = {};  // how much of each pass plays, 1 = all of it
  bool open = false;             // selected or under the pointer: the length and the changes show too
  void pass(int at, double share) {  // the clips of a repeat come in any order
    if (at >= kMostBlocks || share <= 0.03) return;  // a sliver is none
    played[at] = share > 0.97 ? 1.f : (float)share;
    ++passes;
  }
  bool asNumber() const { return times > 8.5 || passes >= kMostBlocks; }
};

std::string clipBarsText(double bars);   // "4 bars", "1 bar", "4.6 bars"
std::string clipGainText(double db);     // "−3 dB", "" = too little to say
std::string clipTimesText(double times); // "×12", "×9.5"

// ends at `right`, its middle at y `mid`. What does not fit in `room` goes: the length first, then the changes, the mark, the blocks
void drawClipInfo(SkCanvas* c, const Ctx& x, const ClipInfo& i, float right, float mid, float room, SkColor ink);

}  // namespace fn::ui
