// Fortuan Native: the Push editor (the old app's Push 1 editor page). A picture of the real Push 1, live; click a button to
// choose what it does (an action of the Push or any command of the app) and how it lights when off and on, always or only
// with Shift, Select or Delete held, or in one pad or knob mode. The settings are PushMap's.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"

namespace fn::ctl {

class Controllers;
class Push1;
struct PushControl;
struct PushLight;

// the picture; places from pushControls(), millimetres times a scale
std::string fitText(const std::string& s, const SkFont& f, float w);  // cut to that width

class PushPicture : public ui::View {
 public:
  PushPicture(Controllers& c, float scale);
  ~PushPicture() override;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  std::string describe() const override { return "Push picture"; }
  SkRect rectOf(const PushControl& c) const;
  std::function<void(const std::string& id)> onSelect;
  std::string sel, layer = "all|";
  bool play = false;  // clicks press the Push's buttons instead of choosing them
  // the Push window: exact lights, what is written on the pads and buttons now, dials and strip to turn; onSelect hears what is touched
  bool live = false;
  std::vector<std::string> marks;  // the tutorial: these ones
  std::function<void(const std::string& id, SkPoint at)> onMenu;
  bool scroll(const ScrollEvent& e, SkPoint p) override;

 private:
  const PushControl* hit(SkPoint p) const;
  void press(const PushControl& c, bool down);
  Push1* push() const;
  Controllers& fC;
  float fK;
  const PushControl* fDown = nullptr;
  SkPoint fAt{0, 0};
  float fWheel = 0;
};

class PushEditor : public ui::Box {
 public:
  explicit PushEditor(Controllers& c);
  std::string describe() const override { return "Push editor"; }
  void changed();
  void wake(double now) override;
  void select(const std::string& id);
  void setLayer(const std::string& layer);
  PushPicture* picture() const { return fPic; }
  const std::string& selected() const { return fSel; }

 private:
  void rebuild();
  void side(ui::View* v);
  void light(ui::View* v, const PushControl& c, bool on);
  ui::Button* menuButton(ui::View* row, const std::string& text, std::function<std::vector<ui::MenuItem>()> items);
  std::string nameOf(const std::string& action) const;
  void saveFile();
  void loadFile();
  Controllers& fC;
  PushPicture* fPic = nullptr;
  std::string fSel = "play", fLayer = "all|";
  bool fPlay = false, fStale = false;
};

}  // namespace fn::ctl
