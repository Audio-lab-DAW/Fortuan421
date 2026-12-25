// Fortuan Native: Settings > Shortcuts > Mouse tools (Ilja, 25 Dec 2026: "I like the mouse and keys ... make it look like the actual
// mouse. And then you can put those tools on there. And under that, have a keyboard"). The user's own mouse with a tool on each
// of its buttons, and under it their own keyboard: a key that is held (or clicked in the picture) gives every button of the
// mouse another tool, a letter picks a tool up. The mouse is found by itself (Host::mice, mice/mice.h) or chosen from the list.
// The added tools are the setting "arrange.mouseTools" (arrange/mouse_tools.h), the mouse is "mouse.model" ("" = the one that is
// plugged in), what its buttons send "mouse.map.<model>", the keyboard "keys.layout".
#pragma once
#include <functional>
#include <map>
#include <string>

#include "arrange/mouse_tools.h"
#include "frame/commands.h"
#include "frame/settings.h"
#include "mice/mice.h"

namespace fn::frame {

// the arrangement whose left and right tool the picture shows and sets, and the commands whose keys stand on the keyboard
ui::ArrangeScreen*& mouseToolsOf();
Registry*& mouseKeysOf();
std::function<void()> addMousePage(ui::View* page, Prefs& p);  // call the answer once the page stands in a window
// Settings, open on that page
ui::View* openMouseSettings(ui::Window& w, Prefs& p, std::function<void(const std::string&)> run = {});

// what the buttons of a model send where that is not what the model says: "5=b6;7=key.F13". By the picture's button
std::map<int, int> readButtonMap(const std::string& text);
std::string writeButtonMap(const std::map<int, int>& m);
// the mouse to show: the chosen one, else the one that is plugged in, else a plain one. `said` = the words beside its name
const mice::Model& mouseInUse(Host& host, const Prefs& p, std::string* said = nullptr);

}  // namespace fn::frame
