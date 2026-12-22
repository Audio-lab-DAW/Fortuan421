// Fortuan Native: the Pitch tool on the clip, as in the old web app (task CPT). An audio clip opened with it grows its track and
// turns into a dark piano roll: keys on the left, the wave as a faint hint, every sung or played note as a blob with its pitch
// line. Drag a note up or down to retune it, sideways to move it in time, its ends to stretch it; the pen draws the pitch line,
// Formant and Note gain change what an up-down drag does. The round bar under the clip holds the commands.
#pragma once
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/ui/widgets.h"
#include "rest/rest.h"
#include "../../engine/jobs/aj_pitch.h"

namespace fn { class AppCore; }
namespace fn::ui { class PicPill; class PicSep; }

namespace fn::rest {

// what is known about the open clip's audio (seconds of the recording, after its warp, before its devices)
struct PitchAudio {
  std::vector<float> mono;       // the used part with a quarter second around it
  double sr = 48000, s0 = 0;     // its rate; the second it starts at
  double dur = 0;                // the whole recording, seconds
  std::vector<float> peaks;      // loudest sample of every 256 frames
  al::aj::CpeCurve curve;
};

class PitchBar : public ui::View, public ui::InClipEdit {
 public:
  PitchBar(AppCore& app, ui::ArrangeScreen* s);
  bool open(const std::string& clipId);
  void close() override;
  ui::View* bar() override { return this; }
  const std::string& clipId() const override { return fId; }
  int track() const override { return fId.empty() ? -1 : fTrack; }
  float rowH() const override;
  float fScale0 = 1;  // the tracks' height when it opened: the clip's track keeps its share while the view zooms
  void place() override;
  void sync() override;
  bool escape() override;
  bool wheel(SkPoint p, float dy) override;
  void paintClip(SkCanvas* c, const ui::Ctx& x) override;
  bool press(int phase, SkPoint p, uint32_t mods, int clicks) override;
  void paint(SkCanvas* c, const ui::Ctx& x) override;

  enum class Mode { Pitch, Pen, Formant, Gain };
  void setMode(Mode m);
  Mode mode() const { return fMode; }
  bool busy() const { return fBusy; }
  const std::vector<PeNote>& notes() const { return fN; }
  const std::set<int>& picked() const { return fSel; }
  SkPoint spot(int note, double part = .5) const;  // where a note is in the timeline (tests)
  void flatten();
  void ab();
  bool split();
  bool join();
  std::vector<ui::MenuItem> snapMenu();
  std::vector<ui::MenuItem> vibratoMenu();

 private:
  struct Geo { SkRect body; double p0, rh; };  // the clip's body in the timeline, the lowest pitch shown, points per semitone
  bool geo(Geo& g) const;
  const song::Clip* clip(int* ti = nullptr) const;
  double beatAt(const song::Clip& c, double t) const;    // the song beat at a time of the clip's recording, and back
  double secAt(const song::Clip& c, double beat) const;
  std::string tempoOf(const song::Clip& c) const;
  double shift() const;                 // the clip's own transpose, semitones
  float xOf(const song::Clip& c, double t) const;
  double tOf(const song::Clip& c, float x) const;
  struct Hit { int n = -1; int edge = 0; bool key = false; double t = 0; };
  Hit hit(SkPoint p) const;
  struct Key { int root; std::string scale; unsigned mask; };
  Key key() const;
  std::vector<int> targets() const;     // the picked notes, or every note
  void load(bool find, bool again);
  void commit(const char* label);
  void setPe(const char* label, const std::function<fm::Value(const fm::Value& pe)>& f);
  void redraw();
  void paintBar();
  bool splitAt(int i, double t);
  void penAt(SkPoint p, bool rub);
  void moveTime(double dt, bool free);
  void listen(int i);
  void say(const std::string& s);
  void blob(SkPath& path, const song::Clip& c, const PeNote& n, float y, double rh, long fa, long fb, bool org) const;

  AppCore& fApp;
  ui::ArrangeScreen* fS;
  std::string fId, fKey;                // the open clip; what its audio was read for
  int fTrack = -1;
  Mode fMode = Mode::Pitch;
  std::vector<PeNote> fN;               // the notes as shown (a drag changes these; release writes them into the song)
  std::set<int> fSel;
  std::shared_ptr<PitchAudio> fA;
  bool fBusy = false, fOn = true;
  int fJob = 0;
  double fP0 = 0, fP1 = 0;              // the pitches shown (0 0 = fit at the next draw)
  // a gesture
  enum class Drag { None, Wait, Pitch, Time, Stretch, Formant, Gain, Pen, Box } fDrag = Drag::None;
  int fDragN = -1, fEdge = 0;
  bool fRub = false;
  SkPoint fAt{0, 0}, fLast{0, 0};
  std::vector<PeNote> fN0;
  double fLo = 0, fHi = 0;
  // the bar
  ui::Label* fWait = nullptr;
  std::vector<ui::PicPill*> fPills;
  std::vector<ui::PicSep*> fSeps;
  ui::PicPill *fPitchB, *fSnapB, *fFlatB, *fVibB, *fPenB, *fFormB, *fGainB, *fAbB, *fDoneB;
};

}  // namespace fn::rest
