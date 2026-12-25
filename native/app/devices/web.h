// Fortuan Native: what a Web modulator shows (song/web.h): the net with its knots. A knot that moves a knob is a small dial with
// its value as a ring and the knob's name; a thread lights up as it is stretched. Pull a knot and let go, or click it to pluck it.
// While the engine runs the net, the picture shows the engine's knots and tells it about the hand (al::web::desk); without outputs
// it swings by itself. It draws while something moves, and rests with the net.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "core/ui/widgets.h"
#include "song/web.h"

namespace fn::dev {

class WebField : public ui::View {
 public:
  explicit WebField(float h = 160);
  static float widthFor(float h) { return h * 1.5f; }
  void setMod(const fm::Value& m);
  void setTime(double beat, double sec);        // the song plays and is here
  std::vector<std::string> names;               // of the knobs, one per output
  double value(int output) const;               // what this output gives now
  al::web::Place knot(int k) const;             // how far it is from its rest
  int held() const { return fGrab; }
  std::function<void()> onMove;
  std::function<void(int knot, double x, double y, int phase)> onPull;  // phase 0 press, 1 moves, 2 let go; for recording it
  uint64_t drawn = 0;
  SkPoint toView(double x, double y) const;     // a place in the net, 0..1
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  Cursor cursorAt(SkPoint p, uint32_t mods) const override;
  void hoverChanged() override;
  bool tick(double now) override;
  std::string describe() const override { return "web"; }

 private:
  int hit(SkPoint p) const;
  void step(double now);                        // one picture on: the hand, the knots
  void letGo();
  float fH;
  fm::Value fMod;
  std::shared_ptr<const al::web::Net> fNet;
  std::shared_ptr<al::web::Desk> fDesk;
  al::web::Run fRun;                            // while no engine runs it
  float fX[al::web::MOST] = {}, fY[al::web::MOST] = {};
  double fBeat = 0, fSec = 0, fSetAt = -1, fLast = -1, fShown = -1, fUntil = -1;
  int fGrab = -1, fOver = -1;
  double fHx = 0, fHy = 0, fPluck = -1;         // fPluck: a click holds the knot out until then
  int fOut = 0;  // steps a click has held its knot out
  SkPoint fFrom{0, 0};
  bool fPulled = false, fMoves = false;
};

// a small still of it for a slot
void drawWebMini(SkCanvas* c, const SkRect& r, const fm::Value& mod, SkColor col, float alpha);

}  // namespace fn::dev
