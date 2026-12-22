// Fortuan Native (task WLP stream 5): warping inside audio clips with the web app's look (the page's warp view, #wzBar):
// with the Warp tool (W) on, the clip being warped shows the grid dots band and the amber markers with their handles, and a
// round bar floats under the clip: the warp mode (Beats / Smooth / Re-Pitch / Complex), Quantize the markers, Find hits,
// Clear all, A/B (warped / original) and ✕ (back to the pointer). Same edits as the clip menu and the warp tool, one undo
// step each; nothing draws while nothing changes (docs/perf/cpu-rules.md).
#pragma once
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ui {

class ArrangeScreen;
class PicPill;

class WarpBar : public View {
 public:
  explicit WarpBar(ArrangeScreen* s);
  void sync();    // the tool, the selection or the clip changed
  void place();   // the view moved: follow the clip
  const std::string& clipId() const { return fId; }   // the clip the warp view is on ("" = none)
  int track() const { return fId.empty() ? -1 : fTrack; }  // its track: that row grows tall while the view is open
  void paint(SkCanvas* c, const Ctx& x) override;
  // the commands (also for tests)
  bool findHits();               // markers on the clip's loud starts (keeps the first and last)
  bool clearAll();               // back to the first and last marker
  bool quantize(double grid);    // the markers toward the song's grid (beats), by quantAmt
  double sensitivity = 0.5;      // Find Hit Markers: 0 = only the loudest starts, 1 = quiet ones too
  double quantAmt = 1;           // how far Quantize pulls the markers, 0..1

 private:
  ArrangeScreen* fS;
  std::string fId;
  int fTrack = -1;
  Button *fMode = nullptr, *fQ = nullptr, *fA = nullptr, *fB = nullptr;
  float barWidth() const;
  std::vector<PicPill*> fPills;
};

}  // namespace fn::ui
