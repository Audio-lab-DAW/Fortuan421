// Fortuan Native: controller templates, as in the old app: a ready set of links for a known keyboard or pad controller (knobs on the
// selected device, faders on 8 track levels, pads on the drum kit, transport buttons), your own templates, and "set up by
// moving": each knob, fader, pad and button in turn is moved once, so any controller can use them.
#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "ctl/maps.h"

namespace fn::ctl {

struct Template {
  struct Slot {
    std::string label, target;  // "Knob 1", "@dev:0"
    char type = 'c';
    int ch = 0, num = -1;       // -1 = found by moving
    Enc enc = Enc::Abs;
  };
  std::string id, name, info;
  std::string from;             // a user's: the device it was made on
  bool user = false;
  std::vector<Slot> slots;
  bool ready() const;           // has messages: can be used without moving everything
};

class Templates {
 public:
  Templates(Maps& maps, frame::Prefs* prefs);
  const std::vector<Template>& all() const { return fAll; }
  const Template* find(const std::string& id) const;
  const Template* match(const std::string& device) const;  // the one made for this controller (by its name), or null
  std::string inUse(const std::string& device) const;      // the template its links came from, "" = none

  int apply(const std::string& device, const Template& t);  // how many links it made; messages linked already are left alone
  int remove(const std::string& device);
  bool save(const std::string& device, const std::string& name);  // the device's links as the user's own template
  void erase(const std::string& id);
  void greet(const std::string& device);  // a known controller plugged in for the first time gets its template by itself

  // ---- set up by moving
  void guide(const std::string& device, const std::string& templateId);
  bool guiding() const { return !fSteps.empty(); }
  const std::string& guideDevice() const { return fDev; }
  const std::string& guideTemplate() const { return fId; }
  size_t step() const { return fStep; }
  const std::vector<Template::Slot>& steps() const { return fSteps; }
  void skip();
  void finish(bool keep);
  bool input(const std::string& device, char type, int ch, int num, int raw);  // true = used

  std::function<void(const std::string&)> say;
  std::function<void()> onChanged;

 private:
  void store();
  void changed() { if (onChanged) onChanged(); }
  Maps& fMaps;
  frame::Prefs* fPrefs;
  std::vector<Template> fAll;
  std::string fDev, fId;
  std::vector<Template::Slot> fSteps;
  size_t fStep = 0;
  std::set<int> fGot;
};

}  // namespace fn::ctl
