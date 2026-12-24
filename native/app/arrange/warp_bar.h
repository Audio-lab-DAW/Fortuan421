// Fortuan Native (task WLP stream 5): warping inside audio clips with the web app's look (the page's warp view, #wzBar):
// with the Warp tool (W) on, the clip being warped shows the grid dots band and the amber markers with their handles, and a
// round bar floats under the clip: the warp mode (Beats / Smooth / Re-Pitch / Complex), Quantize (a setting of the clip, its
// Amount moves the markers live), Find Hit Markers (its Sensitivity too), Clear all, A/B (warped / original) and ✕ (back to
// the pointer). Up to five clips right above each other warp together (task CWB, song/warp_group.cpp): the view is on all. Same edits as the clip menu and the warp tool, one undo
// step each; nothing draws while nothing changes (docs/perf/cpu-rules.md).
#pragma once
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;
class PicPill;
class WinTab;

// the loud starts (hits) of a recording, in seconds + shift. sens 0.5 = the plain thresholds; more takes quieter and softer starts
void loudStarts(const song::Peaks& P, double sens, double shift, std::vector<double>& out);

class WarpBar : public View {
 public:
  explicit WarpBar(ArrangeScreen* s);
  void sync();    // the tool, the selection or the clip changed
  void place();   // the view moved: follow the clip
  const std::string& clipId() const { return fId; }   // the clip the warp view is on ("" = none)
  const std::vector<std::string>& clips() const { return fIds; }  // with the ones warped together with it, from the top
  bool has(const std::string& id) const { return std::find(fIds.begin(), fIds.end(), id) != fIds.end(); }
  bool hasTrack(int t) const { return std::find(fTracks.begin(), fTracks.end(), t) != fTracks.end(); }
  int track() const { return fId.empty() ? -1 : fTrack; }  // its track: that row grows tall while the view is open
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  // the commands (also for tests)
  bool findHits();               // markers on the clip's loud starts (keeps the first and last)
  bool clearAll();               // back to the first and last marker
  bool copyAB();                 // A to B: B starts again from the unwarped clip
  bool quantize(double grid);    // the markers onto the song's grid (beats) as far as Amount says, from now on; 0 = off, they go back
  void hitsPress();              // the button: finds them, or takes the found ones away
  void setSensitivity(double v, bool live);  // the sliders: the clip follows at once
  void setAmount(double v, bool live);
  double grid() const;           // the lines behind the wave, in beats (0 = none): Quantize's or the snap's, the one set last
  void keep(const std::vector<std::string>& ids);  // before an edit of these: what Reset goes back to
  void setTools(double amount, double sensitivity);  // the bar's two sliders, 0..1
  bool reset();                  // task WLP5e: the warp as it was when the warp view opened on the clips (one undo step)
  void snapMenu();               // task WLP5e: Snap while dragging a marker
  void setPill(WinTab* p);       // the pill every window has (its name and X), over the clip's top right corner
  WinTab* pill() const { return fPill; }

 private:
  ArrangeScreen* fS;
  WinTab* fPill = nullptr;
  std::string fId;
  int fTrack = -1;
  Button *fMode = nullptr, *fQ = nullptr, *fA = nullptr, *fB = nullptr, *fSnap = nullptr;
  PicPill *fHits = nullptr, *fClear = nullptr, *fLink = nullptr;
  Slider *fAmount = nullptr, *fSens = nullptr;
  std::vector<std::string> fIds;
  std::vector<int> fTracks;
  std::map<std::string, fm::Value> fOrg;  // the warp of each when the view opened (Reset)
  bool fGridSnap = false;                 // Snap was set after Quantize: the lines show it
  std::vector<double> hits() const;       // the loud starts of all its clips, in seconds of the open clip's recording
  int count() const;                      // the hit markers on the clip
  void syncTools();
  void fit();
  bool fTight = false;
  float fFitW = 0;                        // the timeline's width the texts were fitted to
  void quantizeMenu();
  void linkMenu();
  void settled();                         // a slider was let go: one undo step, the sound follows
  void syncSnap();
  float barWidth() const;
  std::vector<PicPill*> fPills;
};

}  // namespace fn::ui
