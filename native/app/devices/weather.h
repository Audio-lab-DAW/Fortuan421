// Fortuan Native: what a Weather modulator shows (song/weather.h). Left the map: lines of equal pressure, the wind as strokes, rain
// as rings, warm and cold ground, and a cross at the place that is listened to. Right the forecast: wind, warmth, pressure and rain
// for the next lows, read from the numbers that will sound, with a numbered dot for every knob.
// A drag on the map moves the place, a drag on the forecast moves the whole sky in time (Shift). While the engine plays, both stand
// where the engine is (core/mod_watch.h). While the song stands they move only under the pointer or right after a change.
#pragma once
#include <functional>
#include <vector>

#include "core/ui/widgets.h"
#include "song/weather.h"

namespace fn::dev {

SkColor weatherColor(int value);                // of a value (al::weather::WIND ...)

class WeatherField : public ui::View {
 public:
  explicit WeatherField(float h = 160);
  static float widthFor(float h) { return h * 1.94f; }
  void setMod(const fm::Value& m);
  void setTime(double beat, double sec);        // the song plays and is here
  struct Sight { double t = 0, rate = 0; al::weather::Look look; int sky = 1; bool heard = false; };  // t: lows passed; rate: lows a second
  Sight sight() const;                          // heard: from the engine
  double value(int output) const;               // what this output gives now
  std::function<void()> onMove;
  std::function<void(double px, double py, int phase)> onPlace;  // phase 0 press, 1 moves, 2 let go
  std::function<void(double lows, int phase)> onShift;
  uint64_t drawn = 0;
  SkRect map() const { return SkRect::MakeLTRB(0, 0, bounds().height(), bounds().height()); }
  SkRect forecast() const { return SkRect::MakeLTRB(map().right() + 4, 0, bounds().right(), bounds().bottom()); }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override;
  bool tick(double now) override;
  std::string describe() const override { return "weather"; }

 private:
  void moved(bool force = false);
  void paintMap(SkCanvas* c, const ui::Ctx& x, const Sight& s, float alpha);
  void paintForecast(SkCanvas* c, const ui::Ctx& x, const Sight& s, float alpha);
  float lowsWide() const;                       // a low in the forecast, in points
  fm::Value fMod;
  double fBeat = 0, fSec = 0, fSetAt = -1, fLast = -1, fShown = -1, fUntil = -1;
  char fDrag = 0;                               // 'm' the map, 'f' the forecast
  float fFrom = 0;
  double fPh = 0;
};

// a small still of it for a slot: the forecast of its first two values
void drawWeatherMini(SkCanvas* c, const SkRect& r, const fm::Value& mod, double beat, double sec, SkColor col, float alpha);

}  // namespace fn::dev
