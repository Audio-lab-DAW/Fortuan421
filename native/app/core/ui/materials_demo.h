// Fortuan Native (task NUI stage 5): the Materials tab of the gallery: a device body with lamps (lit buttons), dial
// screens and meter wells under a draggable frosted glass, and a Mixer on paper with the heavy meter scene
// (56 stereo strips + 8 stereoscopes) fed by a stand-in for the engine's meter ring.
#pragma once
#include <vector>

#include "core/ui/materials.h"

namespace fn::ui {

// stand-in for 421Thalamus' meter ring: new numbers every display frame while running (the meters take 30 a second)
class MeterFeed : public View {
 public:
  std::vector<MeterView*> meters;
  bool running() const { return fRun; }
  void start() { fRun = true; animate(); }
  void stop();
  bool tick(double now) override;

 private:
  bool fRun = false;
};

struct MaterialsDemo {
  View* page = nullptr;
  MatPanel* device = nullptr;
  MatPanel* mixer = nullptr;
  Glass* glass = nullptr;
  std::vector<LitButton*> lamps;  // Play, Rec, Loop, Solo, Mute
  std::vector<DialRow*> rows;
  std::vector<Dial*> dials;
  std::vector<MeterView*> meters;  // bars (device wells + Mixer strips)
  std::vector<MeterView*> scopes;
  MeterFeed* feed = nullptr;
  Button* feedBtn = nullptr;
};

void buildMaterialsTab(View* page, MaterialsDemo& d);

}  // namespace fn::ui
