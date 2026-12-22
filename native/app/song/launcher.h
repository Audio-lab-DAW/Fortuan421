// Fortuan Native (task NUI stage 11): the clip launcher's playing logic, no drawing. A launch waits for the next launch point
// (S.ses.q or the clip's own quantise) and shows as queued until the playhead gets there. A launched track plays its slot clip
// looped; its song clips are silent until "back to the song" (as the page's ftF8b*, clv* and cvp* parts).
// The engine keeps one waiting list per track and a newer one replaces it, so every list sent holds the whole plan: what plays
// now up to the launch point, and what was launched from there on. Song::playClips keeps the same lists, so a scene reload keeps them too.
#pragma once
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "song/engine.h"
#include "song/song.h"

namespace fn::song {

struct LaunchState {
  std::string playing;            // scene id of the slot clip heard now ("" = the track's song clips, or nothing when silent)
  std::string queued;             // scene id waiting for its launch point
  bool stopQ = false, backQ = false;  // a stop / hand-back waiting
  double at = 0;                  // the beat the waiting change happens
  int pass = 0;                   // the loop pass it happens in (a launch point past the song loop's end lands after the wrap)
  double since = 0;               // the beat the playing clip's loop is counted from
  double sinceQ = 0;              // the same for the queued one
  bool silent = false;            // stopped: neither slot nor song clips
  double from = 0, to = 0;        // the beats the engine has clips for
  std::string node;               // what it was sent last
  bool waiting() const { return !queued.empty() || stopQ || backQ; }
};

class Launcher {
 public:
  struct Point { double at; int pass; };
  void bind(Song* s, Engine* e) { fS = s; fE = e; reset(); }
  void reset();                                          // every track plays its song clips again (nothing is sent)
  std::function<void()> needTransport;                   // a launch while stopped starts the play position
  std::function<void()> allStopped;                      // clip-only play: the last loop ended
  std::function<void()> onState;                          // what plays or waits changed (the views redraw)
  std::function<double()> random;                        // 0..1, for follow actions (tests set their own)
  bool transport = false;                                // the UI keeps this current
  double quantise(double now) const;                     // the next launch point at or after `now`
  Point point(double now, double q) const { return next(now, q); }  // the same with the loop pass it lies in
  int pass() const { return fPass; }
  // at once, at a place in its loop chosen by the caller: `pos` = how far it would be at `now` (a take that goes on as a loop)
  bool launchAt(const std::string& track, const std::string& scene, double now, double pos);
  bool launch(const std::string& track, const std::string& scene, double now);   // false: no such slot, or it does not fit
  int launchScene(const std::string& scene, double now); // every track that has a slot there; the others stop (unless sc.keep)
  // a click on a slot by its press mode: Trigger starts it again, Toggle stops it when it plays, Gate plays until release()
  bool press(const std::string& track, const std::string& scene, double now);
  void release(double now);
  bool stop(const std::string& track, double now);       // false: the track plays the song
  void stopAll(double now);
  bool back(const std::string& track, double now);
  void backAll(double now);
  // clip-only play (the page's CVP): only launched clips sound; leaving gives the tracks it took over back to the song
  void enterOnly();
  void leaveOnly();
  bool only() const { return fOnly; }
  void update(double beat);                              // promotes due changes, follow actions, feeds long plays
  void stopped(double beat);                             // the transport stopped: slots end, their tracks stay on the launcher
  void jumped(double beat);                              // the playhead was moved: waiting changes get a new launch point
  void refresh(bool send);                               // the song was edited: the lists again (send = false before a reload)
  void resend();                                         // a scene was loaded: what changed while it loaded
  const LaunchState* state(const std::string& track) const { auto i = fSt.find(track); return i == fSt.end() ? nullptr : &i->second; }
  bool anyPlaying() const { for (auto& [k, v] : fSt) if (!v.playing.empty() || !v.queued.empty()) return true; return false; }
  bool anyLaunched() const { return !fSt.empty(); }
  // task NGP7 (record to arrangement): a track's heard slot changed at `beat` (scene "" = it stopped or went back to the song)
  std::function<void(const std::string& track, const std::string& scene, double beat)> onChange;
  int sent = 0, refused = 0;                             // commands handed to the engine (stats for the tests)

 private:
  Point next(double now, double q) const;
  Point map(double at, double now) const;                // a beat past the song loop's end lands after the wrap
  bool looping(double now) const { return fS && !fOnly && fS->loopOn && fS->loopB > fS->loopA + 1e-6 && now < fS->loopB; }
  void setSlot(const std::string& track, const std::string& scene, Point p, double phase, double now);
  void setEnd(const std::string& track, bool back, Point p, double now);
  bool promote(const std::string& track, LaunchState& s);   // the waiting change happens; true = the track is off the launcher
  void follow(const std::string& track, LaunchState& s, double now);
  std::vector<fm::Value> plan(const std::string& track, LaunchState& s, double now) const;
  bool push(const std::string& track, double now, bool send = true);
  void off(const std::string& track, double now);        // the track plays its song clips again
  bool sendNode(const std::string& track, const std::string& node, double at);
  void pushSilence(bool on);
  Song* fS = nullptr;
  Engine* fE = nullptr;
  std::unordered_map<std::string, LaunchState> fSt;
  std::vector<std::string> fBefore;                      // on the launcher already when clip-only play began
  std::string fGateTrack, fGateScene;
  bool fOnly = false;
  int fPass = 0;
  double fBeat = 0;
};

}  // namespace fn::song
