// Fortuan Native: Settings > Arrange > Mouse tools (Ilja, 25 Dec 2026: "with like a plus icon and then inside a box"). Every tool
// of the mouse is a box: what you press, the tool's picture and its name; the last box is a plus. Pressing the big field with
// the keys and the button you want is how a new one learns them. The list is the setting "arrange.mouseTools" (arrange/mouse_tools.h).
#pragma once
#include <functional>
#include <string>

#include "arrange/mouse_tools.h"
#include "frame/settings.h"

namespace fn::frame {

// the arrangement whose left and right tool the first two boxes show and set (none: the left one stands still)
ui::ArrangeScreen*& mouseToolsOf();
void addMousePage(ui::View* page, Prefs& p);
// Settings, open on that page
ui::View* openMouseSettings(ui::Window& w, Prefs& p, std::function<void(const std::string&)> run = {});

}  // namespace fn::frame
