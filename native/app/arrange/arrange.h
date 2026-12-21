// Fortuan Native (task NUI stage 6): the arrangement screen, first usable milestone. Open a .421 (or an old .audiolab),
// see the tracks, sections and clips, play it through 421Thalamus, scroll and zoom at display rate. Read-only editing for
// now, except what playing needs: mute, solo, tempo, loop, the play position.
//
// Layout: top bar (open, transport, tempo, clock, Snap, Time Machine) / overview map / [track headers | ruler + timeline].
// One view per area. Drawing rules (docs/perf/cpu-rules.md carried over): nothing owns a timer or loop; the screen ticks on
// the window's frame clock only while playing or loading; the playhead invalidates two thin strips per frame, meters only
// their own small boxes (30 a second), a scroll or zoom redraws the timeline once. Each clip's notes or waveform are
// recorded once into an SkPicture in beat units and replayed with a matrix, so zooming never rebuilds them.
#pragma once
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "include/core/SkPicture.h"
#include "song/engine.h"
#include "song/song.h"

namespace fn::ui {

class ArrangeScreen;

// where the view is: shared by the ruler, timeline, headers and overview
struct ArrView {
  double x0 = 0;      // beat at the timeline's left edge
  double ppb = 12;    // points per beat
  float y0 = 0;       // vertical scroll (points)
  float rowH = 46, groupH = 30;
};

class ArrTimeline;
class ArrHeaders;
class ArrRuler;
class ArrOverview;
class ArrClock;

class ArrangeScreen : public View {
 public:
  explicit ArrangeScreen(std::unique_ptr<song::Engine> engine);
  ~ArrangeScreen() override;

  // opens a song file; false + err when it cannot be read (the screen keeps what it had)
  bool open(const std::string& path, std::string& err);
  bool openSong(std::unique_ptr<song::Song> s);  // a song already read (tests)
  song::Song* song() const { return fSong.get(); }
  song::Engine& engine() { return *fEngine; }

  // transport
  void togglePlay();
  void play(double beat);
  void stop();
  void toggleLoop();
  void locate(double beat);   // the play position (plays from there when playing)
  bool playing() const { return fEngine->playing(); }
  double beatNow() const { return fBeat; }
  double cursor() const { return fCursor; }
  void setBpm(double b);
  void toggleTrack(int track, const char* key);  // "mute" | "solo"

  // view
  ArrView& view() { return fV; }
  void scrollBy(double beats, float dy);
  void zoomAt(double factor, float xInTimeline);
  void viewChanged();          // x0/ppb/y0 moved: redraw the areas that depend on them
  float rowTop(int track) const { return fRowY[track]; }
  float rowHeight(int track) const;
  float contentHeight() const { return fRowY.empty() ? 0 : fRowY.back(); }
  float timelineWidth() const;
  bool follow = true;          // the view follows the playhead (page by page)
  std::string snap = "1/16";
  std::function<void()> onOpenFile, onTimeMachine;  // set by AppCore (the app frame's commands)

  // the meters as last read (track index order), for the headers
  const std::vector<song::Meter>& meters() const { return fMeters; }
  // stats for tests and the PR: frames ticked, playhead strips invalidated
  struct Stats { uint64_t ticks = 0, playheadMoves = 0, meterUpdates = 0, follows = 0, loads = 0; std::string lastLoad; bool loadOk = false; } stats;

  bool tick(double now) override;
  bool key(const KeyEvent& e) override;
  bool canFocus() const override { return true; }

  ArrTimeline* timeline() const { return fTimeline; }
  ArrHeaders* headers() const { return fHeaders; }
  ArrRuler* ruler() const { return fRuler; }
  ArrOverview* overview() const { return fOverview; }
  Button* playButton() const { return fPlayBtn; }
  Button* loopButton() const { return fLoopBtn; }
  NumberField* tempoField() const { return fTempo; }

 private:
  void songChanged(bool reloadEngine);
  void reloadEngine();
  void updateRows();
  void wake();
  std::unique_ptr<song::Engine> fEngine;
  std::unique_ptr<song::Song> fSong;
  ArrView fV;
  std::vector<float> fRowY;
  std::vector<song::Meter> fMeters;
  std::unordered_map<std::string, int> fTrackIndex;
  double fBeat = 0, fCursor = 0, fLastMeterT = -1;
  bool fWasPlaying = false, fReloadAgain = false;
  std::string fWorkDir;
  ArrTimeline* fTimeline = nullptr;
  ArrHeaders* fHeaders = nullptr;
  ArrRuler* fRuler = nullptr;
  ArrOverview* fOverview = nullptr;
  ArrClock* fClock = nullptr;
  Button *fPlayBtn = nullptr, *fLoopBtn = nullptr, *fSnapBtn = nullptr, *fFollowBtn = nullptr;
  NumberField* fTempo = nullptr;
  Label *fName = nullptr, *fStatus = nullptr;
  friend class ArrTimeline;
  friend class ArrHeaders;
  friend class ArrRuler;
  friend class ArrOverview;
};

// the clips area
class ArrTimeline : public View {
 public:
  explicit ArrTimeline(ArrangeScreen* s) : fS(s) { grow(); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void playheadTo(double beat);   // invalidates the old and new strip only
  void dropPictures() { fPics.clear(); }
  float xOf(double beat) const { return float((beat - fS->fV.x0) * fS->fV.ppb); }
  double beatAt(float x) const { return fS->fV.x0 + x / fS->fV.ppb; }
  int picturesBuilt = 0, clipsDrawn = 0;

 private:
  sk_sp<SkPicture> picture(int track, int clip, const Theme& th);
  ArrangeScreen* fS;
  std::unordered_map<uint64_t, sk_sp<SkPicture>> fPics;
  float fPlayX = -1;
  bool fDrag = false;
  SkPoint fLast{0, 0};
};

class ArrHeaders : public View {
 public:
  explicit ArrHeaders(ArrangeScreen* s) : fS(s) { clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void metersChanged(const std::vector<song::Meter>& old);
  SkRect meterRect(int track) const;
  SkRect buttonRect(int track, int which) const;  // 0 mute, 1 solo
  void placeMeters();  // one MeterView per track (the window's one meter pass draws them), kept beside its row
  const std::vector<MeterView*>& meterViews() const { return fMeters; }

 private:
  ArrangeScreen* fS;
  std::vector<MeterView*> fMeters;
};

class ArrRuler : public View {
 public:
  explicit ArrRuler(ArrangeScreen* s) : fS(s) { height(38); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  void paintOver(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  bool scroll(const ScrollEvent& e, SkPoint p) override;
  void playheadTo(double beat);

 private:
  ArrangeScreen* fS;
  float fPlayX = -1;
};

class ArrOverview : public View {
 public:
  explicit ArrOverview(ArrangeScreen* s) : fS(s) { height(30); clips = true; outset = 0; }
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void drop() { fPic.reset(); }
  void playheadTo(double beat);

 private:
  double beatAt(float x) const;
  float xOf(double b) const;
  ArrangeScreen* fS;
  sk_sp<SkPicture> fPic;
  float fPicW = 0, fPlayX = -1;
  bool fDrag = false;
};

// bars.beats.sixteenths and minutes:seconds, drawn without paragraphs (it changes every frame while playing)
class ArrClock : public View {
 public:
  ArrClock() { width(176); height(26); outset = 0; }
  void set(double beat, double bpm);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool hitSelf(SkPoint) const override { return false; }

 private:
  std::string fBars, fTime;
};

}  // namespace fn::ui
