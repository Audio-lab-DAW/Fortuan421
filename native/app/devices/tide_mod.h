// Fortuan Native: what a Tide modulator shows (song/tide_mod.h): the water from bank to bank and a numbered float for every knob it
// moves. While the engine plays, the water and the rings of its stones stand as the engine has them (core/mod_watch.h). While the
// song stands it moves only under the pointer or right after a change, so an open Tide that nobody touches draws nothing.
// Drag a float sideways: its place. Drag the water: sideways its Start, up and down its Water level.
#pragma once
#include <functional>
#include <string>

#include "core/ui/widgets.h"
#include "song/tide_mod.h"

namespace fn::dev {

class TideField : public ui::View {
 public:
  TideField(float w, float h);
  void setMod(const fm::Value& m);
  void setTime(double beat, double sec);        // the song plays and is here
  struct Now { al::tidemod::Sea sea; double at = 0; al::water::Stones stones; bool heard = false; };
  Now water() const;                            // heard: from the engine
  double value(int output) const;               // what a float gives its knob, -1..1 before its depth
  std::function<void(int output, double place)> onPlace;
  std::function<void(double start, double level)> onWater;
  std::function<void()> onMove;                 // the water moved
  uint64_t drawn = 0;
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override;
  bool tick(double now) override;
  std::string describe() const override { return "tide"; }
  SkPoint floatAt(int output) const;            // in the view

 private:
  SkPoint toView(double u, double h) const;
  double heightAt(const Now& n, double u) const;
  int hitFloat(SkPoint p) const;
  void moved();
  float fW, fH;
  fm::Value fMod;
  double fBeat = 0, fSec = 0, fSetAt = -1, fLast = -1, fShown = -1, fUntil = -1;
  int fGrab = -2;                               // the float in the hand, -1 the water, -2 nothing
  SkPoint fFrom{};
  double fWas[2] = {};
};

// a small still of it for a slot
void drawTideMini(SkCanvas* c, const SkRect& r, const fm::Value& mod, double beat, double sec, SkColor col, float alpha);

}  // namespace fn::dev
