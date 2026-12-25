// Fortuan Native: the small window of an instrument's dice (devices/dice.h): How far, a lock for every group of dials, Roll.
// It belongs to the track that is shown: with another track it is that instrument's dice.
#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "devices/dice.h"

namespace fn::dev {

class DiceWindow : public ui::View {
 public:
  DiceWindow();
  void setInstrument(const DeviceDef* d);  // null = none, or one without dice
  std::function<void()> onClose;
  std::function<void(double far01, const std::set<std::string>& locked)> onRoll;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  void paintOver(SkCanvas* c, const ui::Ctx& x) override;
  std::string describe() const override { return "dice window"; }
  float cornerRadius() const override { return 12; }

 private:
  void sync();
  std::set<std::string>& locks();
  const DeviceDef* fD = nullptr;
  ui::Label *fName = nullptr, *fSays = nullptr;
  ui::Slider* fFar = nullptr;
  View* fLocks = nullptr;
  ui::Button* fRoll = nullptr;
  std::vector<std::pair<std::string, ui::Button*>> fGroups;
};

}  // namespace fn::dev
