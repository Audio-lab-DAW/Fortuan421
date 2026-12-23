// task NB N1 part 2 (the user, 3 Dec 22:55: "Inside the app, mixer style"): where a plug-in's in-app panel sits. The page
// draws the frame (a grab tab and an X) with a hole; the shell turns the hole's page place into screen points (top-left
// origin, y down, as Electron's screen coordinates) and sends {"cmd":"editor","action":"frame","key","x","y","w","h","show"}.
// The panel's top-left corner goes to (x, y); its size stays the plug-in's own (the page sizes the hole from the answer).
// This file is the plain part, checked on Linux (alengine selftest): no Cocoa here.
#pragma once
#include <cmath>
#include <string>

namespace al {

struct PlugFrame {
    double x = 0, y = 0, w = 0, h = 0;   // screen points, top-left origin (Electron's screen coordinates)
    bool show = true;                    // false: the hole is covered (a menu, a dialog) or scrolled away; the panel waits hidden
};

// What the editor command carries besides key and action.
struct PlugEditorArgs {
    PlugFrame fr;
    bool inApp = false;   // open: the plug-in goes into a borderless in-app panel, hidden until its first frame
    bool shown = true;    // app: false while the app is in the background, hidden or minimised (the panels hide with it)
    std::string file;     // snap: where the picture goes (plug_snap.h)
    double zoom = 0;      // task VPW: action "zoom": the plug-in shown this many times its own size (0.5 to 3)
};

// A frame the engine takes: finite, on some screen-sized plane (at most 100000 points from the origin), a size of 1 to 16384.
inline bool plugFrameOk(const PlugFrame& f, std::string& err) {
    if (!std::isfinite(f.x) || !std::isfinite(f.y) || !std::isfinite(f.w) || !std::isfinite(f.h)) { err = "the frame needs x, y, w and h as numbers"; return false; }
    if (std::fabs(f.x) > 100000 || std::fabs(f.y) > 100000) { err = "the frame is off every screen"; return false; }
    if (f.w < 1 || f.h < 1 || f.w > 16384 || f.h > 16384) { err = "the frame's size is 1 to 16384 points"; return false; }
    return true;
}

// Electron's top-left y to the Mac's bottom-left y of the same top edge (primaryH: the height of the screen with the menu bar).
inline double plugFrameTopMac(double y, double primaryH) { return primaryH - y; }

}  // namespace al
