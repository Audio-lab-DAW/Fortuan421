// Fortuan Native: the drawn controls that the Mixer's ⚙ menu (mixer_menu.cpp) and Settings > Mixer (frame/settings_mixer.cpp)
// share. Every choice is a small picture of what it does: a channel whose parts are clicked on and off, tiles for the level
// speed, the pictures, the fader designs and the pan controls. Nothing moves by itself; a level-speed tile drops once at its
// own speed while the mouse is over it.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "core/ui/widgets.h"

namespace fn::ui {

// Reads and writes one Mixer option by its Settings id ("mixer.showFx"); switches are "1" / "0", numbers are text
struct MixBind {
  std::function<std::string(const std::string&)> get;
  std::function<void(const std::string&, const std::string&)> set;
  std::function<bool(const std::string&)> changed;        // differs from its default (a small dot), may be empty
  std::function<void(const std::string&, SkPoint)> menu;  // right-click, window point, may be empty
  bool on(const std::string& id) const { return get(id) == "1"; }
};

// text in one line, drawn a little smaller when it is wider than maxW; centre = px is its middle
void lookText(SkCanvas* c, const Ctx& x, const std::string& s, float px, float base, float size, SkColor col, float maxW,
              bool centre = false, bool bold = false);
// a picture by name inside r ("sends", "pic.2", "pan.half", "fader.7", "tool.vca"...); lit = in full colour
void drawMixerLook(SkCanvas* c, const Ctx& x, const std::string& name, const SkRect& r, bool lit);

// a picture with its name under it: a choice, a switch or a tool
class LookTile : public View {
 public:
  LookTile(std::string look, std::string name, float w, float h = 54);
  std::function<bool()> on;                       // lit now; empty = a tool that opens or does something
  std::function<void()> click;
  std::function<void(SkPoint)> rightClick;
  std::function<bool()> changed;
  std::function<std::string()> liveName;          // instead of the name
  bool lamp = false;                              // a switch: a small lamp says on or off (else: one of several)
  bool named = true;                              // false = the picture only (its name is the tooltip)
  float fallsBy = -1;                             // a level speed: the share of the meter it falls a second, 0 = at once
  std::function<void(SkCanvas*, const Ctx&, const SkRect&, bool lit)> draw;  // its own picture instead of drawMixerLook's
  std::string said;                               // what describe() says instead of the name (a Settings row's whole label)
  std::string name() const { return liveName ? liveName() : fName; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void hoverChanged() override;
  bool tick(double now) override;
  std::string describe() const override { return said.empty() ? name() : said; }

 private:
  std::string fLook, fName;
  bool fDown = false;
  double fDrop = -1;  // since when the demo level falls
  float fLevel = -1;  // where it stands (-1 = no demo)
};

// a channel strip (or the Master) as a picture; a thin line leads from each part to its tick box and its name: a click
// anywhere on that line shows or hides the part. The channel is drawn as the Mixer shows it now (its picture, stereo
// picture, fader design, effect tiles, the name on top or at the foot).
class ChannelMap : public View {
 public:
  ChannelMap(MixBind b, bool master, float w, float tight = 1);  // tight < 1: lower rows
  struct Part { std::string id, name, look, tip; float h; };
  const std::vector<Part>& parts() const { return fParts; }
  SkRect partRect(int i) const;  // local
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void hoverChanged() override;
  std::string hintAt(SkPoint p) const override;
  std::string describe() const override { return fMaster ? "Parts of the Master" : "Parts of a channel"; }

 private:
  int at(SkPoint p) const;
  std::vector<int> order() const;  // from top to bottom
  void turn(int i) { fB.set(fParts[i].id, fB.on(fParts[i].id) ? "0" : "1"); invalidate(); }
  MixBind fB;
  bool fMaster;
  std::vector<Part> fParts;
  int fHot = -1, fDown = -1, fKey = 0;
};

// a section's title, with what is chosen now on its right
View* lookHead(View* to, const std::string& title, std::function<std::string()> now = {}, bool strong = false);  // strong: a section of Settings, as bright as the others

// a drop-down: what is chosen as a picture and a name, and an arrow. It opens a part of the window it is in, it is no menu
// of its own. Without a look it is a small one, only its name and the arrow.
class LookDrop : public View {
 public:
  LookDrop(std::string said, std::function<void()> click);
  std::function<std::string()> look, name;  // name: empty = what it is called itself
  std::function<bool()> open;
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }
  void hoverChanged() override { invalidate(); }
  std::string describe() const override { return fSaid + " drop-down"; }

 private:
  std::string fSaid;
  std::function<void()> fClick;
  bool fDown = false;
};

// a choice of a few short words side by side, the chosen one filled; every word is a view that says its name
View* addSegments(View* to, const MixBind& b, const std::string& id, const std::vector<std::pair<std::string, std::string>>& options, const std::string& tip);

// rows of tiles, the same in both places
View* tileRow(View* to);
LookTile* addSwitch(View* row, const MixBind& b, const std::string& id, const std::string& look, const std::string& name, const std::string& tip, float w = 74);
LookTile* addChoice(View* row, const MixBind& b, const std::string& id, const std::string& value, const std::string& look, const std::string& name, const std::string& tip, float w = 74);
void addLevelTiles(View* to, const MixBind& b, float w = 74);    // the speed, peak hold, the Level meters view
void addPictureTiles(View* to, const MixBind& b, const std::string& id, float w = 62, bool halves = true);
void addFaderTiles(View* to, const MixBind& b, float w = 36, bool named = false, bool first = false);
void addScopeTiles(View* to, const MixBind& b, float w);         // the eight stereo pictures
std::string pictureName(const std::string& value);   // of mixer.picture
std::string speedName(const std::string& value);     // of mixer.meterBallistics

}  // namespace fn::ui
