// Fortuan Native: the user's own presets, per device ("My presets" in the preset menu). A preset keeps the device's whole
// song value (an effect's p, an instrument's keys), so bands, steps, pads and patterns come along; what belongs to the song
// (which track a sidechain listens to, a sampler's audio) stays with the device it is applied to.
// Kept on this computer in the prefs as one text (devices.ownPresets): {"fx:comp": [{"n": name, "v": {...}}], ...}
#pragma once
#include <string>
#include <vector>

#include "value.h"

namespace fn::dev {

class OwnPresets {
 public:
  void fromText(const std::string& json);  // a damaged text = no presets
  std::string toText() const;
  std::vector<std::string> names(const std::string& type, bool inst) const;  // A to Z
  bool has(const std::string& type, bool inst, const std::string& name) const { return !find(type, inst, name).isNull(); }
  // dev = the song's value of the device: {id, type, on, p} or the instrument's object. An old one of that name is replaced.
  bool save(const std::string& type, bool inst, const std::string& name, const fm::Value& dev);
  fm::Value apply(const std::string& type, bool inst, const std::string& name, const fm::Value& dev) const;  // dev with the preset on it
  bool rename(const std::string& type, bool inst, const std::string& from, const std::string& to);
  bool remove(const std::string& type, bool inst, const std::string& name);
  static std::string clean(const std::string& name);  // no spaces around, at most 60 characters, never "" -> ""

 private:
  fm::Value find(const std::string& type, bool inst, const std::string& name) const;
  void put(const std::string& type, bool inst, const std::string& name, fm::Value v);
  fm::Value fAll;
};

}  // namespace fn::dev
