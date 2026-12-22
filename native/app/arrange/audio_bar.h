// Fortuan Native: editing an audio clip in place, as in the old web app (task AED): a double-click zooms the arrangement to the
// clip, its track grows, the clip loops, and a round bar floats under it with the commands for audio. Every button runs the
// entry of the clip's right-click menu with the same name. Only ✕ or Escape leaves; the view and the loop go back.
#pragma once
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/widgets.h"

namespace fn::ui {

class PicPill;

class AudioBar : public View {
 public:
  explicit AudioBar(ArrangeScreen* s);
  bool open(const std::string& clipId);  // or go on to another clip
  void close();
  void sync();   // the song or the clip changed
  void place();  // the view moved: follow the clip
  const std::string& clipId() const { return fId; }  // "" = closed
  int track() const { return fId.empty() ? -1 : fTrack; }
  float rowH() const { return std::max(24.f, std::round(fRatio * fS->view().rowH * fS->view().scale / fSaved.scale)); }  // the clip's track: keeps its share when the tracks zoom
  double zoom(double f) const;           // zooming out slows down and stops a little beyond the fit
  void paint(SkCanvas* c, const Ctx& x) override;

 private:
  void fit();
  void act(const std::string& entry, Button* at, bool list = false, int kid = -1);
  std::vector<MenuItem> entries() const;
  ArrangeScreen* fS;
  std::string fId;
  int fTrack = -1;
  size_t fBounceFrom = 0;  // Bounce in place runs: how many tracks there were (the view goes on to the new clip)
  float fRatio = 1;
  ArrView fSaved;
  Label* fName = nullptr;
  std::vector<PicPill*> fPills;
  int fSeps = 0;
  bool fBusy = false;
};

}  // namespace fn::ui
