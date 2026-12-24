// Fortuan Native: what the commands behind the keys of other DAWs share (daw_keys.cpp, set_commands.cpp)
#pragma once
#include <algorithm>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"

namespace fn::ease {

using Screen = ui::ArrangeScreen;
constexpr double kEps = 1e-6;

inline void say(AppCore* ap, const std::string& t) { ap->ui().notify(t, 0); }

inline std::string rowKey(const song::Song& s, int t) { return s.tracks[t].id + "|"; }

// the arrangement scrolled so that the beat is in view
inline void reveal(Screen* a, double beat) {
  ui::ArrView& v = a->view();
  const double w = a->timelineWidth() / v.ppb;
  if (beat >= v.x0 && beat <= v.x0 + w * 0.97) return;
  v.x0 = std::max(0.0, beat - w * (beat < v.x0 ? 0.7 : 0.3));
  a->viewChanged();
}

}  // namespace fn::ease
