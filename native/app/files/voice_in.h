// Fortuan Native: the microphone for instruments (the old app's Listen and Teach).
//  - Sing Synth: what you sing plays it, kept in key. Its notes are recorded when its track is armed.
//  - Mouth Kit: every beatboxed hit plays a pad (or another track's instrument) and is recorded. Teach: eight hits per pad,
//    kept in this computer's settings for every song.
//  - Cortex: the microphone is on from the start and plays it beside its notes (inst.src "Audio"; "MIDI" = switched off). In a song
//    that is only opened it goes on once its device shows. Test shows whether the input hears you.
// 421Thalamus hears, finds the pitch and the hits and plays (native/instruments/vx_synth.cpp, vx_kit.cpp, cortex.cpp); it tells
// about them in lines (vx_kit_io.h) that end here. FileServices owns this and puts the tracks that listen into the engine's
// input list (syncMonitor). While something listens, a wake of the window's frame clock 30 times a second fetches the lines
// and repaints the instrument that shows, nothing else.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "devices/voice.h"
#include "frame/json.h"
#include "include/core/SkPoint.h"

namespace fn::ui { class View; class Window; class ArrangeScreen; }
namespace fn::frame { class AppFrame; }
namespace fn::song { class Song; }

namespace fn::files {

class FileServices;

class RoomNoise {  // tells a voice from the noise of the room by its level alone
 public:
  bool voice(double db, double seconds);  // seconds since the last level

 private:
  double fRoom = 0;  // dB
};

class VoiceIn {
 public:
  VoiceIn(FileServices& f, ui::Window& win, frame::AppFrame& frame, ui::ArrangeScreen& arr);
  ~VoiceIn();
  // the kind of instrument on a track that can listen: "vxsyn", "vxkit", "cortex" or ""
  static std::string kind(const song::Song& s, int track);
  bool listens(const std::string& track) const { return fOn.count(track) > 0; }
  bool any() const { return !fOn.empty(); }
  bool sings() const {  // a Sing Synth or Mouth Kit listens. A Cortex does not count: its microphone is on from the start
    for (auto& [track, kind] : fOn) if (kind != "cortex") return true;
    return false;
  }
  // someone sings or plays through a Cortex now, or did a moment ago (breaths and short rests count too)
  bool cortexHears() const;
  void heard(double db);                            // the input's level, once a second while a Cortex listens
  bool waits() const { return fAllow; }             // macOS asks the user: the input opens after the answer
  void listen(const std::string& track, bool on);
  void failed(const std::string& error);            // the input did not open: nothing listens
  void opened(double inMs) { fInMs = inMs; }        // from the microphone to the instrument
  void ask(const std::string& track, dev::VoiceAsk what, SkPoint at);
  const dev::VoiceLive* live(const std::string& track);  // null: no instrument that listens
  std::string target(const song::Song& s, int track) const;  // the track a Mouth Kit plays instead of itself, "" = itself
  void songChanged();                               // tracks gone, another instrument, new settings
  void armed();                                     // arming a Sing Synth or Mouth Kit makes it listen
  void recordEnds();                                // hits still waiting for their ring-out go into the take
  void tick();                                      // the wake
  std::function<void(const std::string& track)> onChange;  // its picture and buttons
  std::function<void()> onHears;                    // cortexHears() is different
  std::string sentKit() const { return fKitSent; }  // tests: the Mouth Kit's settings as the engine has them

 private:
  bool mayListen(const std::string& track, const std::string& kind);
  void begin(const std::string& track, const std::string& kind);
  struct Off { std::string track; int pitch; double at; };
  struct Late { int id; std::string track; int pad; float v; double beat; int pass; };
  void line(const std::string& l, double age);
  void sang(dev::VoiceLive& v, const std::string& track, const frame::Json& j, double age);
  void hit(dev::VoiceLive& v, const std::string& track, const frame::Json& j, double age);
  void rang(dev::VoiceLive& v, const std::string& track, const frame::Json& j);
  void play(const std::string& track, int pad, float v);
  void write(const Late& h);
  void sendKit(const std::string& track);
  void stopTeach();
  void test(const std::string& track, bool on);
  void testEnds(const std::string& track);
  void level(const std::string& track);
  void state(const std::string& track, dev::VoiceLive::Tone tone, const std::string& text);
  void names(dev::VoiceLive& v, int track);
  double analysisMs(const std::string& track) const;
  void wakeSoon();
  frame::Json& learned();                           // {"kick":[{"pk":dB,"12":[21],"20":[21],"30":[21]}, ...], ...}
  void keepLearned();
  void known();
  class Tick;
  FileServices& fF;
  ui::Window& fWin;
  frame::AppFrame& fFrame;
  ui::ArrangeScreen& fArr;
  std::unique_ptr<ui::View> fTick;
  std::map<std::string, std::string> fOn;           // track id -> kind
  std::map<std::string, dev::VoiceLive> fLive;
  std::set<std::string> fArmed;
  const song::Song* fSong = nullptr;
  frame::Json fLearned;
  bool fRead = false;
  std::string fKitSent;
  std::vector<Off> fOffs;
  std::vector<Late> fLate;
  std::map<std::string, int> fSinging;              // the note being recorded, per track
  double fInMs = 0, fShown = 0;
  std::set<std::string> fKeepOff;                   // Cortex tracks whose microphone waits: not shown yet, or it did not open
  std::set<std::string> fSeen;                      // the Cortex tracks of the song at the last look
  std::string fShowSoon;
  bool fAllow = false;
  double fAllowAt = 0;
  std::string fTest;                                // the track whose input is tested
  double fTestEnd = 0, fAskAt = 0;
  bool fTestOpen = false, fHeard = false, fAsking = false;
  int fSilent = 0, fTestNo = 0;
  RoomNoise fRoom;
  double fRoomAt = -1e9, fHeardAt = -1e9;           // the last level; when a voice was last above the room
  bool fHears = false;                              // as onHears told it last
};

}  // namespace fn::files
