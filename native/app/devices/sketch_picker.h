// The window to choose the drawing of "+ Add effect" (right click on it; Ilja, 25 Dec 2026): a search field, groups, the drawings
// themselves. A click puts one on the track at once and the window stays, so a few can be tried. The small cross on a drawing
// hides it: it is never given to a track again until it is brought back under Hidden.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/add_sketch.h"

namespace fn::dev {

class SketchPicker : public ui::View {
 public:
  SketchPicker(const fm::Value& track, const Sketch* now);
  ~SketchPicker() override;
  std::function<void(const std::string& id)> onPick;  // "" = the app chooses one that fits
  std::function<void()> onHide;                       // hiddenSketches changed
  std::function<void()> onGone;                       // closed, whatever the way
  ui::TextField* searchField() const { return fSearch; }
  void show(const Sketch* now);  // the one on the track
  void group(int i);             // 0 fits this track, 1 all, then sketchGroups(), the last one hidden
  int groups() const { return (int)fTabs.size(); }
  void setQuery(const std::string& words);
  std::vector<std::string> shown() const;
  ui::View* tile(const std::string& id) const;
  void pick(const Sketch& s);
  void hide(const Sketch& s, bool on);
  void close();
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool key(const KeyEvent& e) override;
  float cornerRadius() const override { return ui::windowCorner(); }
  std::string describe() const override { return "drawing picker"; }
  static constexpr float kW = 432, kH = 430;

 private:
  void fill();
  fm::Value fTrack;
  const Sketch* fNow;
  int fGroup = 0;
  ui::TextField* fSearch;
  std::vector<ui::Button*> fTabs;
  ui::ScrollView* fScroll;
  std::vector<class SketchTile*> fTiles;
  ui::Label *fNone, *fName, *fAbout;
};

}  // namespace fn::dev
