// task NB N1 part 2 (the user, 3 Dec 22:55: "Inside the app, mixer style"): where a plug-in's in-app panel sits. The page
// draws the frame (a grab tab and an X) with a hole; the shell turns the hole's page place into screen points (top-left
// origin, y down, as Electron's screen coordinates) and sends {"cmd":"editor","action":"frame","key","x","y","w","h","show"}.
// The panel's top-left corner goes to (x, y); its size stays the plug-in's own (the page sizes the hole from the answer).
// This file is the plain part, checked on Linux (alengine selftest): no Cocoa here.
#pragma once
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace al {

struct PlugFrame {
    double x = 0, y = 0, w = 0, h = 0;   // screen points, top-left origin (Electron's screen coordinates)
    bool show = true;                    // false: the hole is covered (a menu, a dialog) or scrolled away; the panel waits hidden
    std::string cuts;                    // what of the app lies over the plug-in (a menu, a window): "x,y,w,h;..." from the hole's top-left corner
};

// The panel is a window of its own above the app's, so a menu over it could not be seen. The panel is left out where the
// menu is: the plug-in stays in sight around it.
struct PlugCut {
    double x = 0, y = 0, w = 0, h = 0;
    bool round = true;   // a whole menu has round corners, a piece of one has not
    bool meets(const PlugCut& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
};
inline std::vector<PlugCut> plugCuts(const std::string& s) {
    std::vector<PlugCut> out;
    for (size_t at = 0; at < s.size() && out.size() < 32;) {
        PlugCut c; const size_t end = std::min(s.find(';', at), s.size());
        if (std::sscanf(s.substr(at, end - at).c_str(), "%lf,%lf,%lf,%lf", &c.x, &c.y, &c.w, &c.h) == 4 &&
            std::isfinite(c.x) && std::isfinite(c.y) && std::isfinite(c.w) && std::isfinite(c.h) && c.w > 0 && c.h > 0) out.push_back(c);
        at = end + 1;
    }
    return out;
}
// the same area without overlaps (a submenu lies a little over its menu): what a path can leave out by counting edges
inline std::vector<PlugCut> plugCutsApart(const std::vector<PlugCut>& in) {
    std::vector<PlugCut> out;
    for (const PlugCut& c : in) {
        std::vector<PlugCut> rest{c};
        const size_t n = out.size();
        for (size_t i = 0; i < n; i++) {
            const PlugCut o = out[i]; std::vector<PlugCut> next;
            for (const PlugCut& r : rest) {
                if (!r.meets(o)) { next.push_back(r); continue; }
                const double t = std::max(r.y, o.y), b = std::min(r.y + r.h, o.y + o.h);
                for (const PlugCut& p : {PlugCut{r.x, r.y, r.w, t - r.y, false}, PlugCut{r.x, b, r.w, r.y + r.h - b, false},
                                         PlugCut{r.x, t, o.x - r.x, b - t, false}, PlugCut{o.x + o.w, t, r.x + r.w - o.x - o.w, b - t, false}})
                    if (p.w > 0 && p.h > 0) next.push_back(p);
            }
            rest.swap(next);
        }
        out.insert(out.end(), rest.begin(), rest.end());
    }
    return out;
}
constexpr double kPlugCutRound = 8;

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
