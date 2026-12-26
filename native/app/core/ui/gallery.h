// Fortuan Native (task NUI stage 4): the widget gallery window content. Every widget of the toolkit in the page's look,
// one tab with the stage 3 shape test (2,000 animated shapes) so the display-rate check still runs in the real app.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/test_scene.h"
#include "core/ui/materials_demo.h"
#include "core/ui/widgets.h"

namespace fn::ui {

// stage 3's TestScene as a view: animates (one invalidate of its own area per frame) only while shown and not paused
class ShapesView : public View {
 public:
  explicit ShapesView(int shapes) : fScene(shapes) { grow(); clips = true; }
  TestScene& scene() { return fScene; }
  bool playing = true;
  float panX = 0, panY = 0, zoom = 1;
  void start() { if (playing && !hidden()) animate(); invalidate(); }
  bool shown() const {  // in the window and not on a hidden tab (inline: the app links without gallery.cpp)
    if (hidden() || !window()) return false;
    for (const View* p = parent(); p; p = p->parent())
      if (p->hidden()) return false;
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override;

 private:
  TestScene fScene;
  double fT = 0, fLast = -1;
};

struct Gallery {
  std::unique_ptr<View> root;
  Tabs* tabs = nullptr;
  ShapesView* shapes = nullptr;
  TextField* name = nullptr;
  Label* status = nullptr;
  Label* files = nullptr;
  Button* themeBtn = nullptr;
  Slider* size = nullptr;
  Dial* dial = nullptr;
  Dial* pan = nullptr;     // right of `dial`: it catches that dial's light
  Dial* voices = nullptr;  // a dial of 8 states
  Toggle* toggle = nullptr;
  NumberField* tempo = nullptr;
  Button* menuBtn = nullptr;
  Button* playBtn = nullptr;
  ScrollView* list = nullptr;
  MaterialsDemo mat;  // stage 5: the Materials tab (index 4)
};

Gallery buildGallery(Window& w, int shapes);
void openThemeMenu(Window& w, Gallery& g);

}  // namespace fn::ui
