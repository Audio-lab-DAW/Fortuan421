// Fortuan Native: the Insert silence window (Create > Insert Silence…, Cmd/Ctrl+I without a time range). Empty time goes in
// on every track, and everything after it moves later: Song::editTime does the work, this only asks how much and where.
#pragma once
#include <string>
#include <vector>

#include "core/ui/face_button.h"
#include "core/ui/widgets.h"

namespace fn::ui {

class ArrangeScreen;

class SilenceView : public Box {
 public:
  enum Unit { Bars, Beats, Seconds };
  // beat: where it goes in, offered first under the name `place`
  SilenceView(ArrangeScreen* s, double beat, const std::string& place);
  bool key(const KeyEvent& e) override;
  std::string describe() const override { return "Insert silence"; }
  double length() const;  // in beats, 0 = what stands there is no length
  double at() const { return fPlaces[fPlace].beat; }
  void setUnit(Unit u);
  void setPlace(int i);
  void insert();
  TextField* field = nullptr;
  Label* says = nullptr;

  // "4", "2.5", "2,5", and for seconds "1:30"; 0 = not a length
  static double amount(const std::string& text, Unit u);

 private:
  struct Place { std::string name; double beat; FaceButton* b; };
  struct Same { double beats; FaceButton* b; };  // as long as the range, the selected clips or the loop
  void type(const std::string& t);
  void same(int i);
  void light();
  void ready();
  void close();
  ArrangeScreen* fS;
  Unit fUnit = Bars;
  FaceButton* fUnits[3];
  std::vector<std::pair<std::string, FaceButton*>> fQuick;
  std::vector<Place> fPlaces;
  std::vector<Same> fSame;
  int fPlace = 0, fSameOn = -1;
};

}  // namespace fn::ui
