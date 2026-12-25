// Fortuan Native: Live (Ilja, 25 Dec 2026; docs/native-ui/live-engine.md). Live plays the parts of the song (its sections,
// song/parts.cpp): the part you are in goes round, one you choose takes over on the next bar. No drawing here. This class knows
// which part plays, which waits, what a part's rule says and which tracks are held; the engine (Engine::setParts) makes the seam.
//
// Two places are followed: `made`, the part the engine works on (a moment ahead: what comes after it is sent then, so short parts
// in a row never wait for the screen) and `heard`, the part in your ears, which part() gives. Every waiting part has a number of its
// own, so an answer about one that was cancelled meanwhile is still understood.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "song/engine.h"
#include "song/song.h"

namespace fn::song {

class LivePlay {
 public:
  void bind(Song* s, Engine* e);               // another song: Live is off
  std::function<void(double beat)> start;      // starts the transport there (the app's Play)
  std::function<void()> stop;                  // a part's rule said stop
  std::function<void()> reload;                // the engine needs the song again: with the parts beside it, or without them
  std::function<void(double beat)> locate;     // moves the playhead of the song that stands
  std::function<void()> onState;               // what plays, waits or is held changed (the views redraw)
  bool transport = false;                      // the app keeps this current

  bool on() const { return fOn; }
  // beat = where the playhead is. On: the part under it goes round (between two parts: that stretch). Off: the song plays on
  // from there, from its start when a part beside it played
  void setOn(bool on, double beat);
  // a click on a part. Playing: it waits for its moment; the waiting one again or the playing one: nothing waits any more. While
  // the song stands it starts, from its beginning. Live goes on by itself. false = no such part
  bool launch(const std::string& id, double beat);
  bool step(int dir, double beat);             // the next (1) or last (-1) part in the row, seen from the one that waits
  void cancel();                               // nothing waits any more
  // when a part takes over: "bar", "beat", "end" (of the part), "now". Kept with the song
  std::string when() const { return fS ? fS->liveWhen() : "bar"; }
  void setWhen(const std::string& w);
  // a held track goes on round the part it plays now while the others change; a group: everything in it
  bool hold(const std::string& track, bool on);
  bool held(const std::string& track) const { return fHold.count(track) > 0; }
  std::string heldPart(const std::string& track) const { auto i = fHold.find(track); return i == fHold.end() ? "" : i->second.part; }
  bool anyHeld() const { return !fHold.empty(); }
  struct HeldPart { std::string track, part; double a = 0, b = 0; };
  std::vector<HeldPart> holds() const;         // every held track and the edges of its part
  void releaseAll();

  const std::string& part() const { return fHeard.part; }    // id of the part in your ears ("" = a stretch between parts)
  double partStart() const { return fHeard.a; }
  double partEnd() const { return fHeard.b; }
  const std::string& waiting() const { return fWait; }       // id of the part that waits because you chose it, "" = none
  const std::string& following() const { return fNext.part; }  // the part that comes next, chosen or by a rule
  const LiveNow& now() const { return fNow; }                // round, beat, tick; from the last update()
  bool fresh() const { return fSeen; }                       // now() is the engine's answer (not so for a moment after Play or a jump)
  double left() const;                                       // beats until the next part takes over, -1 = none does
  bool heldBeat(const std::string& track, double& beat) const { return fE && fE->heldBeat(track, fNow, beat); }
  bool heldRound(const std::string& track, uint32_t& no, int& round) const { return fE && fHold.count(track) && fE->heldRound(track, fNow, no, round); }
  uint32_t roundOf(const std::string& track) const;          // the round a track is in, as al::partPass names it; 0 = nothing plays
  // a new part or round is in your ears: (part id, round, tick). Tasks: snapshots, macros with chance, recording what was played
  std::function<void(const std::string& part, int round, double tick)> onRound;

  // The set list (core/set_list.h): another song takes over where a part would. Its first part gets a number above every number
  // of this song (startOf sends it to the engine), and the change is a waiting part that says stop.
  uint32_t songNumber() { return fNo + 100000 + ++fSongs; }
  static LiveSet startOf(Song& s, const std::string& part, uint32_t number);  // "" or unknown = its first part
  static std::string partOf(const Song& s, const std::string& part) { return firstOf(s, part).part; }  // the id of that part ("" = it has none)
  void songNext(uint32_t number);              // that song can take over by a rule (`through`); 0 = there is none
  bool launchSong(uint32_t number);            // it waits for its moment now, as a part you clicked. false = Live is off, the song stands
  bool songWaits() const { return fSongWait; }
  bool songComes() const { return fNext.no && fNext.no == fSongNo; }  // waiting, or by a rule
  // through: every part plays (once, or as often as its rule says) and after the last one comes the next song. more: there is one;
  // it may still be loading, then the last part goes round until it is ready. Without one the song ends there
  void setThrough(bool through, bool more);
  std::function<void()> songDue;               // the playing song came to rest for the next one
  void adopt(Song* s, const std::string& part, uint32_t number);  // the next song took over with this part: it is this one from now on

  double playFrom(double beat);                // Play or a jump: where from; what goes round is set for it
  void update();                               // every frame while it plays
  void stopped();                              // the transport stopped: nothing waits, the part and the holds stay
  void refresh(bool again = false);            // the song was edited; again: the engine loaded it, or its tempo changed

 private:
  struct Place { std::string part; double a = 0, b = 0; uint32_t no = 0; };
  Place placeAt(double beat) const;            // the part there, or the stretch between two
  bool find(Place& p) const;                   // its edges as they are now; false = the part is gone
  std::string after(const std::string& part) const;
  std::vector<double> points(const Place& p) const;
  void plan();                                 // what comes after the part the engine works on
  void send(bool again = false);
  void restart(const Place& p);
  void seen(uint32_t no, Place& into);
  void members(const std::string& track, std::vector<std::string>& out) const;
  void changed() { if (onState) onState(); }
  Song* fS = nullptr;
  Engine* fE = nullptr;
  bool fOn = false, fRest = false, fStopNext = false, fSeen = false;
  uint32_t fNo = 0;                            // the last number given away
  Place fMade, fHeard, fNext;                  // fNext.no 0 = nothing comes next
  std::string fWait;
  std::vector<Place> fGiven;                   // what the last numbers stood for
  std::map<std::string, Place> fHold;
  LiveSet fSent;
  LiveNow fNow;
  double fBeat = 0;
  uint32_t fSongNo = 0, fSongs = 0, fSongGiven = 0;  // the next song's number; how many were given away; the last one the engine was told
  bool fSongWait = false, fDue = false, fThrough = false, fMore = false;
  static Place firstOf(const Song& s, const std::string& part);
  bool lastPart(const Place& p) const;         // nothing of the song comes after it (what stands beside the song does not count)
};

}  // namespace fn::song
