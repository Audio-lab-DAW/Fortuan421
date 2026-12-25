// Fortuan Native: what the keys and dials of a macro device can do (decks/models.h). An action is a short text, so it can be kept
// in the settings:
//   cmd:<id>        a command of the registry                       tool:<id>   a mouse tool: tapped it is taken, held only that long
//   page:+ - 1..8   another page of keys                            track:<mute solo arm select>:<1..>   the tracks from above
//   turn:<id>       for a dial: volume, zoom, song position ...     reset       a dial pressed: what it turns goes back to its usual value
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "ctl/follow.h"
#include "frame/commands.h"
#include "pianoroll/piano_roll.h"

namespace fn::decks {

// how an action looks on a key or beside a dial
struct Face {
  std::string text;                 // "Play", "Volume"
  std::string value;                // "-6.0 dB"; empty = it has none to show
  std::function<void(SkCanvas*, const SkRect&, SkColor)> icon;
  SkColor color = 0xffaab0bb;  // colour: shown on the device's own black screen
  bool on = false;                  // a switch that is on, the tool in the hand
  bool dim = false;                 // it would do nothing now
  float level = -1;                 // 0..1, -1 = no level
  bool both = false;                // the level goes from the middle to both sides
  std::string key() const;          // two faces with the same one look the same
  bool operator==(const Face& o) const { return key() == o.key(); }
};

class Actions {
 public:
  struct App {
    frame::Registry* cmds = nullptr;
    ctl::Model* model = nullptr;
    ctl::Follow* follow = nullptr;
    ui::ArrangeScreen* arr = nullptr;
    std::function<bool()> notes;    // the note editor has the keyboard
    std::function<double()> now;    // seconds
  };
  explicit Actions(App a) : A(std::move(a)) {}

  Face face(const std::string& id);                 // empty text = nothing, or no longer there
  std::string name(const std::string& id);          // for lists and the line of help: "Track volume"
  std::string what(const std::string& id);          // one sentence more, may be empty
  void down(const std::string& id);
  void up(const std::string& id);
  void turn(const std::string& id, int steps);
  void reset(const std::string& turnId);            // the dial's press, "reset"
  double settle();                                  // ends the turns nobody goes on with; when to call it again, 0 = never

  struct Choice { std::string id, head; };          // what a dial can turn, in groups
  static const std::vector<Choice>& turns();

 private:
  std::string knob(const std::string& turnId);      // the parameter behind it now, "" = none
  frame::Registry& R() { return *A.cmds; }
  App A;
  struct Held { ui::ArrangeScreen::Tool tool; ui::PianoRoll::Tool note; bool notes; double t; };
  std::map<std::string, Held> fHeld;
  struct Turning { double norm, t; };
  std::map<std::string, Turning> fTurning;          // by parameter: a list of a few choices must not swallow small steps
};

}  // namespace fn::decks
