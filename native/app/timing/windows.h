// Fortuan Native: the windows "Make the tempo follow this clip" and "Line up with the lead", made from an arrangement screen alone,
// so that they also open where there is no app around it (the Tips stage). What reaches further comes in as functions, each of
// which may be empty.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "rest/rest_util.h"

namespace fn::timing {

struct Hooks {
  std::function<void(const std::string& text, int kind)> say;               // a line at the bottom: 1 = done, 2 = it does not work
  std::function<void(std::function<std::function<void()>()>)> background;   // does the work elsewhere and what it gives back here; empty: at once
};
// The clip is in the screen's song. Nothing comes back when it cannot be done; the reason goes to say().
std::unique_ptr<rest::Sheet> followWindow(ui::ArrangeScreen* a, const std::string& clipId, Hooks h = {});
std::unique_ptr<rest::Sheet> lineUpWindow(ui::ArrangeScreen* a, const std::string& clipId, Hooks h = {});  // the clip that moves; the lead is another picked clip's track, or the closest one

}  // namespace fn::timing
