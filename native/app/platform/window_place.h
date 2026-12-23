// Fortuan Native: where the app's window opens (Ilja, 23 Dec 2026). The first time in the middle of the screen, 85 % of its
// free area; after that as it was left: size, place, display, maximized or full screen. Kept in window-place.json in the
// settings folder. The same for every platform: a box is measured from its display's own corner, in the platform's units,
// so it does not matter which way y runs or where the display stands.
#pragma once
#include <string>
#include <vector>

namespace fn {

struct Box { double x = 0, y = 0, w = 0, h = 0; };
struct Display {
  std::string id;   // the same at the next start
  Box all, free;    // free = without the menu bar, Dock or taskbar
};
struct WindowPlace {
  Box box;          // the window when it is neither maximized nor in full screen
  bool full = false, max = false;
  size_t display = 0;
  bool first = false;  // nothing was kept, or its display is gone
};

// `kept` = what placeText made ("" = nothing). displays[0] is the main one; at least one
WindowPlace placeFrom(const std::string& kept, const std::vector<Display>& displays, double minW, double minH);
std::string placeText(const WindowPlace& p, const std::vector<Display>& displays);  // the display = where most of the box is

std::string readPlace(const std::string& settingsDir);
void writePlace(const std::string& settingsDir, const std::string& text);  // not when it says the same already

}  // namespace fn
