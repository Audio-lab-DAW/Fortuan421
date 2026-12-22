// Fortuan Native: the controller mappings ("this knob on this device moves that parameter"), as the old app's Controllers
// page had them: range, takeover, endless knobs, feedback, kept for every project (prefs midi.maps) or in the song (its "ctl"
// value). No drawing, no timers: the hub hands in messages and asks for the feedback to send.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "ctl/model.h"

namespace fn::frame { class Prefs; }

namespace fn::ctl {

enum class Take : uint8_t { Pickup, Scale, Jump };         // the knob and the control stand at different places
enum class Enc : uint8_t { Abs, Rel2c, RelSb, Rel64 };     // Abs: a place 0..127; else steps: 1/127, 1/65 or 65/63 = up/down

// a knob without a motor and the control it moves: where they stand to each other
struct Caught {
  bool ok = false;           // they stand together: the control follows
  double set = -1, lc = -1;  // the value it set last, the knob's last place
};
// the knob now stands at c, the control at cur (its part of the travel is lo..hi). False = the control waits, else its new value n
bool takeOver(Take take, double c, double cur, double lo, double hi, Caught& r, double* n);

struct Mapping {
  std::string id;
  std::string dev = "*";   // device name, "*" = any
  char type = 'c';         // 'c' CC, 'n' note, 'p' pitch bend
  int ch = 0, num = 0;
  std::string target;      // parameter id (ctl::Model::param)
  double lo = 0, hi = 1;   // the part of the control's travel; lo > hi turns it round
  Take take = Take::Pickup;
  Enc enc = Enc::Abs;
  double sens = 1;         // speed of an endless knob
  bool fb = true;          // the value goes back to the controller
  bool find = false;       // the first moves after learning tell the kind of knob
  bool project = false;    // in this song only
  std::string tpl, slot;   // made by a controller template: its id, and the control's name in it ("Knob 1")
};

class Maps {
 public:
  Maps(Model& m, frame::Prefs* prefs);

  const std::vector<Mapping>& all() const { return fAll; }  // the song's first
  const Mapping* find(const std::string& id) const;
  const Mapping* of(const std::string& target) const;       // the mapping that moves this parameter
  bool edit(const std::string& id, const std::function<void(Mapping&)>& change);
  bool remove(const std::string& id);
  // takes the general links that match out and adds others; how many went
  int replace(const std::function<bool(const Mapping&)>& out, std::vector<Mapping> in);
  Take newTake() const;                                     // how a new link takes over (prefs midi.take)
  int unmap(const std::string& target);                     // every mapping of a parameter; how many there were
  void songChanged();                                       // another song, or undo: read its mappings again

  // ---- learning
  void learnMode(bool on);                                  // stays on for one control after another
  bool learnOn() const { return fMode; }
  void pick(const std::string& target, int project = -1);   // the control the next message binds ("" = none). project: -1 the default
  void learnOne(const std::string& target);                 // learn mode for this one control, then off again
  const std::string& picked() const { return fPick; }
  std::string last;                                         // the last control touched: a CC binds it when none is picked
  void relearn(const std::string& mappingId);               // another knob for this mapping ("" = stop)
  const std::string& relearning() const { return fRe; }

  // a message: true = used (it taught something or moved a mapped control). raw: 0..127, a bend 0..16383
  bool input(const std::string& dev, char type, int ch, int num, int raw);
  bool uses(const std::string& dev, char type, int ch, int num) const;

  // ---- feedback: what the controllers should show, only what changed since the last call
  struct Out { std::string dev; std::vector<uint8_t> bytes; };
  bool wantsFeedback(const std::function<bool(const std::string& dev)>& surface) const;
  std::vector<Out> feedback(const std::function<bool(const std::string& dev)>& surface);
  void resend(const std::string& dev) { (void)dev; fSent.clear(); }   // a device came back: everything once

  std::string label(const std::string& target) const;       // "Compressor: Threshold"
  static std::string messageName(const Mapping& m);         // "CC 21 (channel 1)"
  // targets that follow the app (ctl/follow.h): the knob one means now, a button, a drum pad (true = played)
  std::function<std::string(const std::string&)> resolve;
  std::function<void(const std::string& command)> command;
  std::function<bool(const std::string& dev, int ch, int num, int pad, int raw)> pad;
  std::function<void()> onChanged;                          // the list or the learn state
  std::function<void(const std::string&)> say;              // "Linked CC 21 on ... to ..."

 private:
  struct Rt : Caught { std::string id; std::vector<int> seen; };
  void move(Mapping& m, int raw);
  bool settle(Mapping& m, int raw, Rt& r);  // endless or not; false = not known yet
  void save(bool project);
  void loadGlobal();
  void changed();
  std::string now(const Mapping& m) const;  // the parameter it moves now
  int outValue(const Mapping& m) const;     // -1 = the parameter is not here
  Model& fM;
  frame::Prefs* fPrefs;
  std::vector<Mapping> fAll;
  std::map<std::string, Rt> fRt;            // by mapping id
  std::map<std::string, int> fSent;
  std::string fPick, fRe, fSongText;
  int fPickProject = -1;
  bool fMode = false, fOne = false, fSaving = false;
};

}  // namespace fn::ctl
