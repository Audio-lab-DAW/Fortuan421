// Fortuan Native (task NGP, worker "settings"): the small frame windows the stage 14 PR left out, and the wiring of the
// Settings rows whose native code exists. One call from AppCore (installMore) registers the commands in the frame
// Registry (so menus, the palette and Settings' Action rows run them) and the Prefs observers.
//   - Keyboard shortcuts (#ovKeys): every key of the command Registry, by group, with a search field and conflicts.
//   - CPU and frame box (#cpuPop): fps, UI ms, load and dropped frames of the last seconds (PerfRecorder), engine lines.
//   - What is new (#uywM): desktop/update-notes.txt, compiled in, newest first.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "frame/frame.h"

namespace fn::frame {

// What the app gives the frame so a setting reaches the screen that uses it. Empty = that row only stores its value.
struct MoreHooks {
  std::function<void(const std::string& snap)> snap;   // Arrange › Snap, in the arrangement's own words ("1/16", "1 bar", "Off")
  std::function<void(bool on)> follow;                 // Arrange › Follow the playhead
  std::function<void(const std::string& mode, bool resume)> followHow;
  std::function<void(const std::string& style, const std::string& colour, double width)> playhead;  // Arrange › Playhead look, colour, thickness  // Arrange › How it follows, Follow again after 3 s
};
void installMore(AppFrame& f, MoreHooks h);
std::string snapForArrangement(const std::string& settingValue);  // "bar" -> "1 bar", "off" -> "Off", "1/8" -> "1/8"

// ---- keyboard shortcuts
struct KeyRow {
  std::string group, title, keys, id;
  bool conflict = false;  // another command has the same key
};
std::vector<KeyRow> keyRows(const Registry& r, const std::string& query = "");  // grouped, in registration order
ui::View* openKeys(ui::Window& w, const Registry& r, std::function<void()> openSettings);

// ---- CPU and frame box
struct CpuNumbers {
  int frames = 0, dropped = 0;
  double fps = 0, uiP50 = 0, uiP95 = 0;
  double load = 0;  // UI ms (median) as a share of one display frame, in %
};
CpuNumbers cpuNumbers(const PerfRecorder& r, double displayHz, double seconds = 5);
ui::View* openCpuBox(ui::Window& w, PerfRecorder& r, double displayHz, std::function<double()> engineLoad,
                     std::function<std::vector<std::string>()> engineLines,
                     std::function<std::string()> latency, std::function<void()> openReport);

// ---- what is new
struct NoteLine {
  std::string version, text;  // "1.787", "Chord Match: ..."
};
std::vector<NoteLine> parseUpdateNotes(const std::string& text);  // newest version first
std::string embeddedUpdateNotes();                                 // desktop/update-notes.txt as compiled in
ui::View* openWhatsNew(ui::Window& w, const std::vector<NoteLine>& notes, const std::string& appVersion);

}  // namespace fn::frame
