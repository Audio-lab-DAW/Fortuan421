// Fortuan Native: finds the presets of the plug-ins on this computer (Ilja, 25 Dec 2026: all presets of all scanned plug-ins in the
// Browser). Two places hold them:
//   - preset files in the system's preset folders (.vstpreset, on the Mac .aupreset too). A .vstpreset says in its first bytes
//     which plug-in it belongs to, so it is found whatever its folder is called; an .aupreset goes by its two folders,
//   - the plug-in's own list (VST3 program list, Audio Unit factory presets). For that the plug-in must be loaded once: in a
//     process of its own, without its window (engine/plug/plug_snap.h plugPresets), once for each version of it.
// A plug-in that keeps its presets in a format only it can read (Serum, Omnisphere, Kontakt ...) tells a host nothing.
// All of it runs on one low-priority thread that ends when it is done. What was read is kept in <settings>/plug-presets/.
#pragma once
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "devices/plug_presets.h"

namespace fn::plug {

struct PresetWant {  // a plug-in the Browser offers
  std::string type;                     // dev::plugType(path, uid)
  std::string path, uid, name, vendor;
  std::string stamp;                    // changes when the plug-in is updated
  bool inst = false;
  bool leaveOut = false;                // is never loaded for this
};

struct PresetGot {
  std::string type;
  std::vector<dev::PlugPreset> presets;
  bool unread = false;                  // its own list is still to be read: read()
  bool ended = false;                   // the answer to read()
};

class PresetWork {
 public:
  // reads the names of a plug-in's own list into a file (song::Engine::PresetNames); empty = only files
  using Reader = std::function<bool(const std::string& path, const std::string& uid, const std::string& file, int seconds, const std::function<bool()>& stopped)>;
  PresetWork(std::string dir, Reader reader, std::function<void()> wake);  // wake: on the worker's thread, when take() has something
  ~PresetWork();
  void look(std::vector<PresetWant> all, bool tidy, bool afresh = false);  // the whole list; answers for every one. afresh: forget what was read
  void read(const std::string& type, std::shared_ptr<std::atomic<bool>> stop);  // loads this one; answers with `ended`
  void show(bool tidy);                                                    // the same presets with the other names; answers for every one
  std::vector<PresetGot> take();                                           // UI thread
  bool wait(double seconds);                                               // tests: until idle
  void setFolders(std::vector<std::string> f);                             // tests: instead of the system's

 private:
  struct Shared;
  std::shared_ptr<Shared> fS;
};

// ---- the parts, for the tests ----
std::vector<std::string> presetFolders();                                  // where this system keeps preset files
struct PresetFileInfo { std::string uid, kind; };
bool readVstPreset(const std::string& file, PresetFileInfo& out);          // the plug-in's id, and what kind of sound the file says it is

}  // namespace fn::plug
