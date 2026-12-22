// Fortuan Native: the tempo orbit (the web app's #scOrb): a small borderless picture in a corner of the arrangement whose
// inner body goes round once per 4 bars and the outer one once per 16, with the bar and the tempo. Off by default.
// Drawing rules (docs/perf/cpu-rules.md): it is told the beat by the arrangement's frame and is redrawn only when a body
// moved by half a point (about 30 times a second at most), so never while the song stands still.
#pragma once
#include <functional>
#include <string>

#include "core/ui/view.h"
#include "song/song.h"

namespace fn::ui {

class TempoOrbit : public View {
 public:
  static constexpr float kW = 132, kH = 136;
  TempoOrbit();
  std::function<View*()> area;                          // the part of the screen whose corners it keeps to
  std::function<void(const std::string&)> onCorner;     // the choice is kept (AppCore: prefs)
  std::function<void()> onHide;
  std::function<void()> ask;                            // shown again: beat() with the place of the song, please
  void show(bool on);
  void setCorner(const std::string& c);                 // "tl", "tr", "bl", "br"
  const std::string& corner() const { return fCorner; }
  void beat(double beat, const song::Song* song);  // the song: its tempo changes and time signatures
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool tick(double now) override;
  std::string describe() const override { return "Tempo orbit"; }
  uint64_t frames = 0;

 private:
  SkPoint home() const;       // where its corner is, in the parent's space
  void moveTo(SkPoint p);
  std::string fCorner = "tr";
  double fBeat = 0, fDrawn = -1e9;
  std::string fText;  // "BAR 3.2  145 BPM"
  enum { Rest, Pressed, Dragged } fDrag = Rest;
  SkPoint fGrab{0, 0};
};

}  // namespace fn::ui
