// Fortuan Native: the shapes of the Automation editor, the list under its shape button: every shape as a picture, by kind, one's own
// first. At its foot the range can be saved as one of them.
#pragma once
#include <string>
#include <vector>

#include "arrange/auto_shapes.h"
#include "core/ui/widgets.h"

namespace fn::ui {

class ArrangeScreen;
class AutoEditor;

class ShapesWindow : public Box {
 public:
  static constexpr float kW = 7 * 76 + 6 * 6 + 24 + 12;  // seven tiles in a row, 12 for the scroll bar
  ShapesWindow(ArrangeScreen* s, AutoEditor* e);
  std::string describe() const override { return "Shapes"; }
  float tall() const { return fTall; }
  TextField* field = nullptr;  // the name to save under
  void save();
  void remove(size_t i);       // a saved shape
  size_t shown() const { return fShown; }

 private:
  void fill();
  ArrangeScreen* fS;
  AutoEditor* fE;
  float fTall = 0;
  ScrollView* fList = nullptr;
  size_t fShown = 0;
};

}  // namespace fn::ui
