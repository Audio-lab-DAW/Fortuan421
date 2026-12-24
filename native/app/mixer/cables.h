// Fortuan Native: the Mixer's cables, as in the web app. A lane under the channels shows every send, output to a group
// and sidechain as a cable; a dot under each channel starts a new one, a click on a cable changes or removes it.
// The cables only show and edit what is in the song (t.sends, t.out / t.grp, the sources of sidechain effects and
// followers). The lane paints only when the song, the strips or the hover change: no timer, no loop.
#pragma once
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ui {
class MixerPanel;

struct Cable {
  enum Kind { Send, Out, Side };
  Kind kind = Send;
  int from = -1, to = -1;  // tracks
  double level = 0;        // of a send
  int fx = -1, mod = -1;   // Side: the effect slot or the modulator of `to` that listens
  bool off = false;        // that effect or modulator is switched off
};

class CableLane : public View {
 public:
  explicit CableLane(MixerPanel* p);
  static constexpr float kMin = 64, kMax = 168;
  float need() const;                     // as tall as the cables need
  float wantedHeight(float bodyH) const;  // ... but by itself never so tall that the channels get squeezed
  std::vector<Cable> cables() const;      // every cable of the song
  bool shows(const Cable& c) const;       // the legend's switches
  std::vector<MenuItem> connectItems(int from, int to);  // what a cable between two channels can mean (to -1 = Master)
  void remove(const Cable& c);
  View* openCable(const Cable& c, SkPoint win);          // its amount and a way to remove it
  void laidOut() override { fitLegend(); }
  void fitLegend();                       // its texts get shorter in a narrow Mixer
  void refresh();                         // the legend and the picture again

  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void hoverChanged() override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  std::string hintAt(SkPoint p) const override;

  // tests
  SkPoint dot(int track) const;                 // local; track -1 = the Master
  SkPoint onCable(size_t i) const;              // a point on the i-th drawn cable, local
  size_t drawn() const { return fDrawn.size(); }
  const Cable& drawnCable(size_t i) const { return fDrawn[i].c; }
  int levels() const { return fLevels; }

 private:
  struct Drawn { Cable c; SkPath path; std::vector<SkPoint> pts; };
  int stripOf(int track) const;                 // the channel that stands for it: a folded group's members use the group's
  float xOf(int track) const;
  int cableAt(SkPoint p) const;
  int dotAt(SkPoint p) const;                   // track, -1 = none
  int targetAt(SkPoint win) const;              // track, -1 = Master, -2 = nothing
  void hover(int i);
  void drawTidy(SkCanvas* c, const Ctx& x, const std::vector<Cable>& L);
  void drawCurved(SkCanvas* c, const Ctx& x, const std::vector<Cable>& L);
  struct Group { Cable::Kind kind; int to; float x, lo, hi; std::vector<size_t> it; int level = 0; };
  template <class X> std::vector<Group> plan(const std::vector<Cable>& L, X xf, int& levels) const;
  MixerPanel* fP;
  std::vector<Drawn> fDrawn;
  int fLevels = 0, fHover = -1;
  int fDragFrom = -1;
  bool fMoved = false, fSizing = false;
  SkPoint fDown{0, 0};
  float fBody0 = 0, fLane0 = 0, fPanelH0 = 0;  // as the handle was taken: the channels, the lane, the Mixer
  View* fLegend = nullptr;
};

}  // namespace fn::ui
