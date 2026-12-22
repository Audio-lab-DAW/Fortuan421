// Fortuan Native (task RST-B): the old app's measuring drawings over the arrangement (see measure.cpp).
#pragma once
#include <string>

#include "core/ui/view.h"
#include "song/song.h"

namespace fn::ui {

struct MeasureLook {
  bool caliper = true;  // look.caliper: the line over a clip while its edge is dragged
  bool grid = true;     // look.gridCross: crosses while ` is held, and the ruler's scale
  bool waves = false;   // look.waveScale: time and 6 dB on the selected or hovered audio clip
  bool tone = true;     // look.waveTone: a clip's wave is deeper where it is low, lighter where it is high
};
extern MeasureLook measureLook;

std::string measureText(const song::Song& S, double a, double b);  // "2 bars  3.3 s  at 5"
void paintCaliper(SkCanvas* c, const Ctx& x, const song::Song& S, double a, double b, double x0, double ppb, float clipTop, float clipBottom, float width);
void paintRulerScale(SkCanvas* c, const Ctx& x, const song::Song& S, double x0, double ppb, float width, float top, float bottom);
void paintWaveScale(SkCanvas* c, const Ctx& x, const song::Song& S, const song::Clip& k, const SkRect& body, double ppb, float width, bool stereo);

}  // namespace fn::ui
