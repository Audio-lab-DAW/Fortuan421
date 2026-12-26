// Fortuan Native: Settings > Shortcuts > Mouse tools (Ilja, 25 Dec 2026: "I like the mouse and keys ... make it look like the
// actual mouse. And then you can put those tools on there. And under that, have a keyboard"; "find the button that you want by
// hovering over that pad, pressing the macro key that you want it to bind to, and then you can pick the tool"). The user's own
// mouse, a row of tools, and their own keyboard. A tool can be dragged onto any of them.
// Which button is which (Ilja, 26 Dec 2026, his picks FD3 RD2 AF3 UN2 NM1 LS2): a button pressed with the pointer over the mouse or over
// the square beside it lights up there with its row, its line and a pill with its name; the same one again within four seconds
// opens its tools, and so does a click on its row. A row whose button was never heard says "press it once". A line under the
// mouse keeps the last five presses, until the page is left. A key of the keyboard opens its tools at the first press.
// A key that is held (or clicked in the picture) gives every button of the mouse another tool.
// The mouse is found by itself (Host::mice, mice/mice.h). One that nobody knows is asked for: each of its buttons is pressed
// once, and the plain mouse with as many buttons is shown (the finder). A list with a search is behind the "⋯" button.
// Settings: the added tools "arrange.mouseTools" (arrange/mouse_tools.h); "mouse.find.<number>" the picture chosen or found for
// the mouse with that number, "mouse.model" the one chosen where the computer names no mouse; "mouse.map.<model or number>"
// what its buttons send; the keyboard "keys.layout".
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

// what the buttons of a mouse send where that is not what its model says: "5=b6;7=key.F13;8=none". By the picture's button
std::map<int, int> readButtonMap(const std::string& text);
std::string writeButtonMap(const std::map<int, int>& m);

struct MouseNow {
  const mice::Model* model = nullptr;  // the picture to show
  std::string name, said;              // "Logitech MX Master 3", "plugged in now"
  std::string find, map;               // the settings that hold its picture and its buttons
  std::string number;                  // the plugged in mouse, "046db034"; "" = the computer names none
  bool unknown = false;                // it is plugged in, but nobody knows it: the finder asks
  bool chosen = false;                 // by the user, or by the finder
  bool asking = false;                 // a receiver is still being asked: look again in a moment
};
MouseNow mouseNow(Host& host, const Prefs& p);

SkRect toolPlate(ui::View* row, ui::ArrangeScreen::Tool t);  // where a tool stands in the row "Tools to drag" (for tests)
SkRect mouseRow(ui::View* picture, int button);  // the words of a button beside the mouse, in its view; empty = none (for the tests)
SkRect mouseSquare(ui::View* picture);  // the square to rest the pointer on, in its view (for the tests)
std::string mousePill(ui::View* picture, int* button = nullptr);  // what stands at the button that is shown as pressed; "" = none (for the tests)
// every keyboard to choose from, with a search; it sets "keys.layout"
ui::View* openKeyboardList(ui::Window& w, Prefs& p, SkPoint at, ui::View* from);

}  // namespace fn::frame
