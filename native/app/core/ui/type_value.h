// Fortuan Native: typing a value (Ilja, 25 Dec 2026: pretty much every slider can be typed). One way everywhere:
//   a click on the number opens it (a drag that starts on it still turns the control), Cmd- or Ctrl-click does so anywhere on the
//   control. Enter or a click elsewhere takes what was typed, Escape leaves it. A double-click on the control itself still goes
//   back to its default. (As in Bitwig; docs/native-ui/controls.md, "Typing a value".)
// What was typed is found again through the control's own way of writing its value, so no control needs a table of its own:
//   "1.2k", "800 Hz", "-6", "250 ms", "50%", "C", "1/8", a name.
#pragma once
#include <functional>
#include <string>

#include "core/ui/view.h"

namespace fn::ui {

struct TypedNumber { bool ok = false; double v = 0; std::string unit; };  // kHz as Hz, s as ms
TypedNumber readNumber(const std::string& text);

// where on the travel 0..1 a control says what was typed. false = it never says anything like it
bool valueFromText(const std::string& typed, const std::function<std::string(float)>& format, float now, int steps, float* out);

// a field over the number `r` (in v's own points) with `text` marked in it; done gets what was typed (not when it was left)
void typeOver(View* v, const SkRect& r, const std::string& text, std::function<void(const std::string&)> done);
bool typingOver(const View* v);  // the field over this view is open

}  // namespace fn::ui
