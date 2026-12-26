// Fortuan Native: what the two timing windows share: the sound of a clip where it plays in the song, a picture that takes the
// pointer, a choice button.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "clipfx/audio.h"
#include "rest/rest_util.h"
#include "timing/frames.h"
#include "timing/windows.h"

namespace fn::timing {

using TimeLine = std::vector<std::pair<double, double>>;
double along(const TimeLine& L, double x);  // the first and the last stretch carried on
TimeLine turned(TimeLine L);

// an audio clip: its recording, and where each second of it plays (seconds of the song)
struct Part {
  std::string id;
  std::shared_ptr<const clipfx::Buf> buf;
  TimeLine line;
  double a = 0, z = 0;  // where the clip starts and ends, seconds of the song
  double gain = 0;      // dB
};
song::Song* songIn(ui::ArrangeScreen* a);  // null: none, or an empty one
bool partOf(song::Song& S, const std::string& id, Part& out);  // false: no audio clip, or its sound is not loaded

struct Wave {  // the peaks of what plays from `a` on, in bins of `bin` seconds
  double a = 0, bin = 0.004;
  std::vector<float> v;
  float at(double s0, double s1) const;  // the highest between two seconds of the song
};
Wave waveOf(const std::vector<Part>& ps, double a, double z);
Frames framesIn(const std::vector<Part>& ps, double a, double z);  // what plays from a to z, frame 0 = a
void soundInto(const Part& p, double a, std::vector<float>& L, std::vector<float>& R, double sr);  // adds it; sample 0 = a

class Canvas : public ui::View {
 public:
  Canvas(float w, float h) { width(w); height(h); clips = true; useOverlay(); }
  std::function<void(SkCanvas*, const SkRect&, const ui::Ctx&)> draw;
  std::function<bool(const PointerEvent&, SkPoint)> press;
  std::function<bool(const ScrollEvent&, SkPoint)> wheel;
  std::function<float()> head;  // the line that runs along while something plays (play()): its place, below 0 = it has stopped
  void play() { animate(); }
  void paintOverlay(SkCanvas* c, const ui::Ctx& x) override;
  std::string hint;  // the bottom line's words while the pointer rests on it (ease/hints.cpp)
  std::string hintAt(SkPoint) const override { return hint; }
  void paint(SkCanvas* c, const ui::Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override { return press && press(e, p); }
  bool pinches() const override { return (bool)wheel; }
  bool scroll(const ScrollEvent& e, SkPoint p) override { return wheel && wheel(e, p); }
  bool tick(double) override;

 private:
  float fHead = -1;
  ui::LinePos fLine;
};

// "Name  [value ▾]": a button that opens the choices
class Pick : public ui::View {
 public:
  using Items = std::vector<std::pair<std::string, std::string>>;  // key, shown name
  Pick(const std::string& name, std::function<Items()> items, std::string now, std::function<void(const std::string&)> f);
  void set(const std::string& k);
  const std::string& now() const { return fNow; }

 private:
  std::function<Items()> fItems;
  std::string fNow;
  std::function<void(const std::string&)> fF;
  ui::Button* fB;
};

SkPaint fillOf(SkColor c);
double seconds();  // a clock for the line that runs along while something plays

void say(const Hooks& h, const std::string& text, int kind);
void work(const Hooks& h, std::function<std::function<void()>()> w);

// ---- the windows in the app
void openFollow(AppCore& app, const std::string& clipId);
void openLineUp(AppCore& app, const std::string& clipId);
void install(AppCore& app, rest::Reg& C);

}  // namespace fn::timing
