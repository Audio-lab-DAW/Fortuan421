// Fortuan Native (task NUI stage 11): the clip launcher's playing logic, no drawing. A launch waits for the next launch point
// (S.ses.q: now / next beat / 1, 2, 4 bars), is sent to the engine at once with that beat (the engine switches on the frame,
// no reload) and shows as queued until the playhead gets there. A launched track plays its slot clip looped; its song clips
// are silent until "back to the song" (as the page's ftF8b*). Slot clips are MIDI loops for now (audio slots come with warp).
#pragma once
#include <functional>
#include <string>
#include <unordered_map>

#include "song/engine.h"
#include "song/song.h"

namespace fn::song {

struct LaunchState {
  std::string playing;            // scene id of the slot clip heard now ("" = the track's song clips)
  std::string queued;             // scene id waiting for its launch point
  bool stopQ = false, backQ = false;  // a stop / hand-back waiting
  double at = 0;                  // the beat the queued change happens
  double since = 0;               // beat the playing clip started (its loop phase)
  double horizon = 0;             // the beat the engine has clips until (long songs are fed in pieces)
  bool silent = false;            // stopped: neither slot nor song clips
};

class Launcher {
 public:
  void bind(Song* s, Engine* e) { fS = s; fE = e; reset(); }
  void reset() { fSt.clear(); }                          // the engine reloaded the scene: every track plays its song clips again
  std::function<void()> needTransport;                   // a launch while stopped starts the play position
  bool transport = false;                                // the UI keeps this current
  double quantise(double now) const;                     // the next launch point at or after `now`
  bool launch(const std::string& track, const std::string& scene, double now);   // false: no such MIDI slot
  int launchScene(const std::string& scene, double now); // every track that has a slot there; returns how many
  bool stop(const std::string& track, double now);
  void stopAll(double now);
  void silenceOthers(double now);                        // clip-only play: every MIDI track that is not launched goes quiet
  bool back(const std::string& track, double now);
  void backAll(double now);
  void update(double beat);                              // promotes due changes, feeds long loops
  const LaunchState* state(const std::string& track) const { auto i = fSt.find(track); return i == fSt.end() ? nullptr : &i->second; }
  bool anyPlaying() const { for (auto& [k, v] : fSt) if (!v.playing.empty() || !v.queued.empty()) return true; return false; }
  bool anyLaunched() const { return !fSt.empty(); }
  // task NGP7 (record to arrangement): a track's heard slot changed at `beat` (scene "" = it stopped or went back to the song)
  std::function<void(const std::string& track, const std::string& scene, double beat)> onChange;
  int sent = 0, refused = 0;                             // commands handed to the engine (stats for the tests)

 private:
  bool send(const std::string& track, const std::string& node, double at);
  static constexpr double kSpan = 128;
  Song* fS = nullptr;
  Engine* fE = nullptr;
  std::unordered_map<std::string, LaunchState> fSt;
};

}  // namespace fn::song
