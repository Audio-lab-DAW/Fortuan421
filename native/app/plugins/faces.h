// Fortuan Native: keeps the faces of the song's plug-ins (devices/plug_face.h) as the plug-ins stand. A plug-in is read when a
// panel shows it; after that only what it says itself is followed: its values once per edit, and while a hand is on it in its own
// window at most 30 times a second. Nothing runs while nothing changes.
#pragma once
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "plugins/plugins.h"

namespace fn::plug {

class Faces : public ui::View {
 public:
  explicit Faces(PluginHost& h);
  ~Faces() override;
  bool hitSelf(SkPoint) const override { return false; }
  void want(const std::string& key);
  void forget();  // another song
  std::function<void(const std::string& key, bool other)> onMoved;  // values changed; other = another description (or the first)
  std::function<void(const std::string& key, std::string& name, std::string& vendor, bool& inst, std::string& type)> onName;  // what the song says of it
  void presetsMoved();  // the Browser knows other presets of the plug-ins, or shows them with other names
  void wake(double t) override;

 private:
  void read(const std::string& key);
  void values(const std::string& key);
  void take(const std::string& key, const std::vector<Value>& v, bool hand = false);  // hand: what the user set, not where a modulator has it
  PluginHost& fH;
  std::set<std::string> fHeard;          // listened to
  std::map<std::string, std::string> fShape;  // the parameters and presets the description was made from
  std::map<std::string, std::string> fType, fStock;  // its type in the catalog; how its presets in the store stood then
  std::map<std::string, std::map<uint32_t, Param>> fPar;
  struct Try { int n = 0; double at = -1; };
  std::map<std::string, Try> fTry;       // not loaded yet: asked again a few times
  std::map<std::string, std::set<uint32_t>> fTurned;  // turned in its own window since the last read
  std::set<std::string> fHand, fAsked;   // a gesture runs in its window; an answer is on its way
};

}  // namespace fn::plug
