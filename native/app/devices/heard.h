// Fortuan Native: the notes an instrument is playing now, for its picture (the old app's tm / act / age / hit). The sound engine
// tells which notes its track got (song::Engine::playedNotes), AppCore hands them to the dock once a frame, PictureView keeps
// them and draws the moving parts at most `rate` times a second, only while something sounds.
#pragma once
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "include/core/SkImage.h"
#include "include/core/SkSize.h"

class SkCanvas;

namespace fn::dev {

struct NoteIn { int pitch = 0; float vel = 0, seconds = 0; };  // vel 0 = the key was let go; seconds: its length when known, else 0

struct Heard {
  static inline bool motion = true;   // off: the lightest look, the window in the background
  static inline double rate = 30;

  struct Note {
    int pitch = 60;
    float vel = 1;
    double t = 0, off = kHeld;
    long seq = 0;  // the how manieth since the picture was made
    bool held() const { return off == kHeld; }
  };
  static constexpr double kHeld = 1e18;
  std::vector<Note> notes;  // the oldest first
  double now = 0;
  long count = 0;
  std::vector<float> report;               // what the instrument itself tells of its state (its display report, up to 64 numbers)
  double rep(size_t i, double d = 0) const { return i < report.size() ? report[i] : d; }
  mutable std::shared_ptr<void> kept;      // what a picture needs from one frame to the next (its particles)

  void add(const std::vector<NoteIn>& in, double t);
  void letGo(double t);                    // every key: the transport stopped
  bool active(double tail) const;          // a note sounds, or ended less than `tail` seconds ago
  void forget(double tail);                // drops the ones that ended longer ago

  const Note* last() const { return notes.empty() ? nullptr : &notes.back(); }
  double age(const Note& n) const { return now - n.t; }
  double dur(const Note& n, double whileHeld = 1e9) const { return n.held() ? whileHeld : n.off - n.t; }
  // how loud a note is by an attack, decay, sustain, release envelope, 0..1
  double env(const Note& n, double a, double d, double s, double r) const;
  double env(double a, double d, double s, double r) const;  // the loudest of all
  // 1 at the hit, falling to 0 in `s` seconds
  float flash(const Note& n, double s) const { const double u = 1 - age(n) / s; return (u > 0 && u <= 1 ? (float)u : u > 1 ? 1.f : 0.f) * (calm ? 0.35f : 1.f); }
  inline static bool calm = false;  // the computer asks for dimmed flashing lights
};

// whether a picture moves now, and when its next frame is due (PictureView and GridView keep one each)
struct Moving {
  Heard notes;
  bool on = false;
  double since = 0;                        // when it began to move
  // once a frame while the picture is on the screen (level: how loud the track is now). True: it begins to move, animate()
  bool feed(const std::vector<NoteIn>& in, float level, bool stopped, const std::vector<float>* report, double t);
  // from the view's tick: true = a frame is due. tail: how long it goes on after a note. `on` is false after the last one
  bool due(double t, double tail);

 private:
  double fFrame = 0, fFed = 0, fSound = 0;
};

// the parts that stand still, drawn once in the window's own pixels and copied under the moving ones until something changes
struct StillCopy {
  bool stale = true;
  int paints = 0;                          // tests: how often it was really drawn
  void draw(SkCanvas* c, SkSize z, const std::string& theme, const std::function<void(SkCanvas*)>& paint);
  void drop() { fImage = nullptr; stale = true; }

 private:
  sk_sp<SkImage> fImage;
  float fScale = 0;
  std::string fTheme;
};

}  // namespace fn::dev
