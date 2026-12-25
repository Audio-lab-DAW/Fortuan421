// Fortuan Native: what each Push 1 button does and how it lights (the old app's Push 1 editor, tasks P1E / P1M). One list of
// the Push's controls (place on the real thing in mm, message, kind of light) drives the editor's picture and the lights.
// A button's setting sits in a layer: "all|" always, "all|shift" with Shift held (also select, delete), "p:session|" while the
// pads are in Session, "k:vol|" while the knobs are on the volumes. Only what the user changed is kept (Prefs "midi.pushMap",
// the same text the old editor exported); everything else is the built-in table.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "frame/json.h"

namespace fn::frame { class Prefs; }

namespace fn::ctl {

struct PushControl {
  enum Kind { Pad, Button, Knob, Strip, Screen } kind = Button;
  enum Led { None, Single, Two, Colour } led = Single;  // one colour; amber / green / red / yellow; the 128 colours
  std::string id, label;
  int num = 0;          // note (pads) or CC
  float x = 0, y = 0, w = 0, h = 0;  // mm on the Push, 370 x 292
  int column = -1;      // the two rows of 8: which track
  uint32_t tint = 0xffa733;  // what a one-colour button looks like when lit
};
constexpr float kPushW = 370, kPushH = 292;
const std::vector<PushControl>& pushControls();
const PushControl* pushButton(int cc);            // null = not a button
const PushControl* pushControl(const std::string& id);

struct PushLight {
  // Dip: a short dark moment once a second (the page you are on). Heart: two dark beats (held or locked). Fast: it waits for
  // something. Beat: dark just before every beat of the song (it records)
  enum Motion { Steady, Wave, SoftWave, Pulse, Blink, Rainbow, Dip, Heart, Fast, Beat } motion = Steady;
  int v = 0;            // Single: 0 off, 1 dim, 4 bright. Two: 0, or 1 + 6k dim / 4 + 6k bright (k = red, amber, yellow, green).
                        // Colour: the Push's palette, -1 = the track's colour
  int speed = 4;        // index into kPushPeriods
  bool operator==(const PushLight& o) const { return motion == o.motion && v == o.v && speed == o.speed; }
};
inline constexpr double kPushPeriods[6] = {4, 2.5, 1.6, 1, .6, 1.2};

// a light over time: levels stepped through once per period (up and down again; saw = round and round)
struct PushGlow {
  std::vector<uint8_t> levels;
  double period = 1;
  bool saw = false, cut = false;  // cut = on and off, no steps between
  std::vector<double> from;       // or: each level from this part of the period on (the first at 0)
  double origin = 0;              // when a period starts
  uint8_t at(double t) const;
  double next(double t) const;    // when it changes next
};
PushGlow pushGlow(PushControl::Led led, const PushLight& l, int trackColour, double beat = .5, double beatAt = 0);  // the song's beat: how long, and when one was

struct PushEntry {
  std::string action;
  bool lights = false;            // on / off below are the user's own (else the built-in ones)
  PushLight on, off;
};

struct PushAction {
  const char *id, *name, *group;
  int cc = -1;                    // the button that does it built in, and with Shift or not
  bool shift = false;
  const char* cmd = nullptr;      // or a command of the app
};
const std::vector<PushAction>& pushActions();
const PushAction* pushAction(const std::string& id);
std::string pushActionName(const std::string& id);  // "cmd:..." ids are named by the caller

class PushMap {
 public:
  explicit PushMap(frame::Prefs* prefs);
  bool on() const { return fOn; }
  void setOn(bool on);
  // the first layer that says something: the user's own setting, else the built-in one. mine = it is the user's
  PushEntry get(const std::string& id, const std::vector<std::string>& layers, bool* mine = nullptr, std::string* layer = nullptr) const;
  const PushEntry* own(const std::string& layer, const std::string& id) const;
  void set(const std::string& layer, const std::string& id, const PushEntry& e);
  void reset(const std::string& layer, const std::string& id);
  void resetAll();
  int count() const;              // settings that are the user's own
  std::string text() const;       // for a file
  bool load(const std::string& text);  // also a file of the old Push 1 editor; false = not one
  std::function<void()> onChange;
  static PushEntry builtIn(const std::string& layer, const std::string& id);  // action "" = nothing in this layer
  static PushLight builtInLight(const PushControl& c, bool on, const std::string& action = {});  // on: what kind of on it is hangs on the action

 private:
  void save();
  bool read(const frame::Json& j);
  frame::Json json() const;
  frame::Prefs* fPrefs;
  bool fOn = true;
  std::map<std::string, std::map<std::string, PushEntry>> fMap;
};

}  // namespace fn::ctl
