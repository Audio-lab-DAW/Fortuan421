// Fortuan Native: keeps the plug-ins' presets (devices/plug_presets.h) up to date in the app: after the start and after each look
// for plug-ins it lists the preset files, then reads the own list of each plug-in that is new or was updated, one after the other,
// each in a process of its own (preset_files.h). Never while a song plays; nothing runs once all are read.
#pragma once
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <string>

#include "core/ui/view.h"
#include "plugins/plugins.h"
#include "plugins/preset_files.h"

namespace fn::plug {

class PresetKeeper : public ui::View {
 public:
  PresetKeeper(PluginHost& h, const std::string& dir, PresetWork::Reader reader, std::function<void()> wakeApp);  // dir: <settings>/plug-presets
  ~PresetKeeper() override;
  void begin() { wakeAt(now()); }        // once it is in the window: a view outside one is never woken
  static PresetKeeper* current();
  bool hitSelf(SkPoint) const override { return false; }
  void pump();                           // UI thread: the worker has something (Host::wakeFromThread)
  std::function<bool()> playing;
  std::function<void()> onMoved;         // the Browser and the panels show other presets
  std::function<void()> onProgress;      // the card in Settings

  void set(bool on, bool tidy);          // Settings > Plug-ins; both may change at any time
  void again();                          // other plug-ins, or other formats of them, are offered now
  void afresh();                         // the user's "Read again"
  void stop();                           // no more plug-ins are loaded in this run of the app
  bool reading() const { return fOn && (fBusy || !fQueue.empty()); }
  int read() const { return fRead; }
  int toRead() const { return fAll; }
  const std::string& readingName() const { return fName; }
  int with() const { return (int)fWith; }  // plug-ins that have presets
  int plugins() const { return (int)fNames.size(); }
  void wake(double t) override;
  PresetWork& work() { return fWork; }

 private:
  void list();
  void moved(bool now);
  PluginHost& fH;
  bool fOn = true, fTidy = true, fList = true, fAfresh = false, fStopped = false, fBusy = false, fMoved = false;
  double fListAt = -1, fMovedAt = -1;
  uint64_t fOf = 0;                      // Catalog::pluginsVersion() of the list
  std::map<std::string, std::string> fNames;  // type -> name
  std::map<std::string, bool> fHas;
  size_t fWith = 0;
  std::deque<std::string> fQueue;        // types to read
  int fAll = 0, fRead = 0;
  std::string fName;
  std::shared_ptr<std::atomic<bool>> fStop = std::make_shared<std::atomic<bool>>(false);
  PresetWork fWork;                      // last: its thread ends first
};

// Settings > Plug-ins: the "Presets" card
void addPresetsCard(ui::View* to);

}  // namespace fn::plug
