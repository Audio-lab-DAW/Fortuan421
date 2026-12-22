// Fortuan Native (task NUI stage 14): the small windows of the app frame: undo history, Time Machine, start screen, About.
// Each takes its data through a small interface so stage 2's song model (undo stack, snapshots) plugs in without this code
// knowing the model.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "frame/store.h"

namespace fn::frame {

// ---- undo / redo history (right-click Undo or Redo opens it)
struct HistoryEntry {
  std::string verb, name, detail;  // "Moved" "Kick" "2 clips, 1 bar later"
};
class HistoryModel {
 public:
  virtual ~HistoryModel() = default;
  virtual std::vector<HistoryEntry> undoList() const = 0;  // newest first
  virtual std::vector<HistoryEntry> redoList() const = 0;  // next redo first
  virtual void jump(int steps) = 0;                        // < 0 undo that many, > 0 redo that many (one restore)
};
ui::View* openHistory(ui::Window& w, HistoryModel& m, SkPoint at = {40, 60});

// ---- Time Machine: snapshots of the project on disk (at each save and on a timer chosen by the song layer)
struct Snapshot {
  int id = 0;
  double time = 0;      // unix seconds
  std::string label;    // "Before update", "Saved", "Before Quantize"
  double bytes = 0;
};
class TimeMachine {
 public:
  TimeMachine(std::string dir, int keep = 50);
  const std::vector<Snapshot>& list() const { return fSnaps; }  // oldest first
  Snapshot add(const std::string& label, const std::string& data, double now);
  bool read(int id, std::string* data) const;
  void setKeep(int n) { fKeep = n; prune(); }
  void prune();  // drops the oldest beyond keep (the newest 'Before ...' snapshots are kept longest)
 private:
  void saveIndex() const;
  std::string fDir;
  std::vector<Snapshot> fSnaps;
  int fKeep, fNext = 1;
};
// Slider through the versions, caption, double-click a row (or Restore) to go there.
ui::View* openTimeMachine(ui::Window& w, TimeMachine& tm, std::function<void(const Snapshot&, const std::string& data)> restore);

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
