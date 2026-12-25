// Fortuan Native (Ilja's picks, 25 Dec 2026): the small signs that show that something plays, records or is being made.
//   Cassette   the sound the Browser plays now
//   Cartouche  a cassette in our cartouche; its tape winds from the left pack to the right one (the song's tab, Export)
//   Reel       a reel that feeds a roller: Capture
//   Mic        a microphone that fills with the level: a track that is recording
//   Prism      one beam goes in, four come out one after the other: the stem splitter
//   Crystal    an ice crystal that grows until the track is frozen
//   Radar      a beam that sweeps round: the search for plug-ins
//   Dish       a satellite dish that fills up: downloads
//   Cradle     Newton's cradle: the assistant thinks
//   Roll       the paper roll of a player piano: sound becomes notes
//   Record     a record that turns under its arm: the album
//   Press      a press that stamps a record: a bounce
// Cost (docs/perf/cpu-rules.md): no timer, no layer, no picture in memory. A sign is a few filled shapes in its own small
// rectangle, 30 times a second at most and only while its thing runs. With Fewer animations nothing turns; what a sign
// measures (the level, how far) still shows.
#pragma once
#include <functional>
#include <string>

#include "core/ui/view.h"

namespace fn::ui {

enum class Sign { Cassette, Cartouche, Reel, Mic, Prism, Crystal, Radar, Dish, Cradle, Roll, Record, Press };

float signWidth(Sign s, float h);  // points wide when it is h points high
// at: its top left corner; turned: the seconds it has run
// value: how far (Cartouche, Prism, Crystal, Dish) or how loud (Mic), 0..1, below 0 = not known
void drawSign(SkCanvas* c, Sign s, SkPoint at, float h, SkColor ink, double turned, float value = -1);

// the seconds a sign has run
class SignRun {
 public:
  bool step(double now);        // on a display frame: true = a thirtieth of a second went by, look again
  void rest() { fLast = -1; }   // it stands; it goes on from here
  double turned() const { return fTurned; }

 private:
  double fTurned = 0, fLast = -1;
};

// which of a list's sounds is heard now. The list asks tick() on its frames and draws the sign where on(key) is true.
class HeardSound {
 public:
  std::function<int()> sounding;  // the number of the sound the engine plays now, -1 = none (song::Engine::soundingPreview)
  enum Step { Wait, Draw, End };
  bool begin(const std::string& key, const std::function<void()>& play);  // plays it; true = it is heard now
  bool on(const std::string& key) const { return fNo >= 0 && key == fKey; }
  bool any() const { return fNo >= 0; }
  const std::string& key() const { return fKey; }
  Step tick(double now);
  void stop() { fNo = -1; fRun.rest(); }  // the list was hidden: its frames are gone
  double turned() const { return fRun.turned(); }

 private:
  std::string fKey;
  int fNo = -1;
  SignRun fRun;
};

// a sign as a view of its own: a window that makes something
class SignView : public View {
 public:
  SignView(Sign s, float h);
  std::function<SkColor(const Theme&)> ink;  // not set: the theme's accent
  void run(bool on);                         // turns, or stands where it is
  void show(Sign s);                         // another sign, as high as before
  void work(Sign s, float v = -1);           // it shows and runs; v as in drawSign
  void rest();                               // the work is over: it is gone and takes no room
  void value(float v);
  float value() const { return fValue; }
  Sign sign() const { return fSign; }
  bool running() const { return fOn; }
  double turned() const { return fRun.turned(); }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool tick(double now) override;
  void stilled() override { fOn = false; }
  std::string describe() const override { return "moving sign"; }

 private:
  Sign fSign;
  float fH;
  bool fOn = false;
  float fValue = -1;
  SignRun fRun;
};

}  // namespace fn::ui
