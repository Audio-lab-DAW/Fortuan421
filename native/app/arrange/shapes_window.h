// Fortuan Native: the Shapes window of the Automation editor: load a saved, standard or extra shape, or save the range as one.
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
  ShapesWindow(ArrangeScreen* s, AutoEditor* e, bool save);
  std::string describe() const override { return fSave ? "Save shape" : "Load shape"; }
  TextField* field = nullptr;  // the name to save under, or what to look for
  void save();
  void remove(size_t i);       // a saved shape
  size_t shown() const { return fShown; }

 private:
  void fill();
  ArrangeScreen* fS;
  AutoEditor* fE;
  bool fSave;
  ScrollView* fList = nullptr;
  size_t fShown = 0;
};

}  // namespace fn::ui
