// Fortuan Native (task NUI stage 14): the small windows of the app frame: undo history, Time Machine, start screen, About.
// Each takes its data through a small interface so stage 2's song model (undo stack, snapshots) plugs in without this code
// knowing the model.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/store.h"
#include "frame/time_machine.h"
#include "include/core/SkImage.h"

namespace fn::frame {

// ---- undo / redo history (right-click Undo or Redo opens it)
struct HistoryEntry {
  std::string verb, name, detail;  // "Moved" "Kick" "2 clips, 1 bar later"
  double time = 0;                 // unix seconds (0 = unknown)
};
class HistoryModel {
 public:
  virtual ~HistoryModel() = default;
  virtual std::vector<HistoryEntry> undoList() const = 0;  // newest first
  virtual std::vector<HistoryEntry> redoList() const = 0;  // next redo first
  virtual void jump(int steps) = 0;                        // < 0 undo that many, > 0 redo that many (one restore)
};
// dir < 0: "Undo history", > 0: "Redo history" (the web app's two lists), 0: both in one
ui::View* openHistory(ui::Window& w, HistoryModel& m, SkPoint at = {40, 60}, int dir = 0, std::function<void()> older = {},
                      const std::string& customise = "", std::function<void()> onCustomise = {});  // customise: the last row, as in a button's menu
std::string agoText(double seconds);  // "now", "3 min ago"

// ---- start screen
struct Template {
  std::string key, name, hint;
  double bpm = 120;
};
const std::vector<Template>& builtinTemplates();  // beat (opens with a loop), band, song, voice, mix: the layouts of 10 Dec (core/templates.cpp)
struct StartActions {
  std::function<void(const Template&)> newFrom;
  std::function<void(const std::string& path)> openRecent;
  std::function<void()> openFile;
  std::function<void(bool show)> showAtStart;  // the "Show this at start-up" switch
  std::vector<Template> mine;                  // your own templates, under the built-in ones
  std::string forNew;                          // the key of the one new songs start with ("" = the empty song)
  std::function<void(const std::string& key)> useForNew;  // right-click on a template
  std::function<void(const std::string& key)> remove;     // right-click on one of your own
  std::function<sk_sp<SkImage>(const std::string& path, int width)> picture;  // the picture in a song's file, null = none
};
ui::View* openStart(ui::Window& w, const std::vector<std::string>& recent, StartActions a, bool showAtStart);

// ---- About
struct AboutInfo {
  std::string version, release, engine, build, platform, product;
  int instruments = 0, effects = 0, plugins = -1;  // -1 = no scan yet, not shown
  std::function<void()> checkUpdates;
};
ui::View* openAbout(ui::Window& w, const AboutInfo& info);

}  // namespace fn::frame
