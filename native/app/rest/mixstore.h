// Fortuan Native (task W1-E): the one store of track measurements. Every tool that wants to know how loud a track is, where
// its energy lies or when it hits asks here instead of rendering tracks itself. One pass of the mixer measures all tracks at
// once (Engine::measure); the store starts it only when a window or the assistant asked for it, only while nothing plays,
// records or was just edited, and the engine gives it up at once when somebody presses Play. A song that went back to how
// it was (undo) finds its earlier measurements again.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/ui/view.h"
#include "rest/mixfind.h"

namespace fn {
class AppCore;
}

namespace fn::rest {

class MixStore : public ui::View {  // a hidden view of the window's root: its wake-ups are the store's only clock
 public:
  // what is measured: the loop or else the whole song (Song), always the whole song (Whole), or the loop (16 bars at most)
  // or else the 8 bars around the playhead (Bars). One store each; what one measured the others find too.
  // Arc is the whole song in pieces of 8 bars, one after the other (latest() is the newest piece): Play or an edit costs one
  // piece, not the song. After an edit it starts over, the listener keeps what it had until the new piece is there.
  enum Scope { Song, Whole, Bars, Arc, kScopes };
  static constexpr double kPiece = 32;      // beats
  static MixStore& of(AppCore& app, Scope s = Song);
  MixStore(AppCore& app, Scope s);
  ~MixStore() override;

  using Snap = std::shared_ptr<const MixSnap>;
  Snap latest() const { return fLatest; }   // the newest measurements, of the song as it was then (null = none yet)
  bool fresh() const;                       // they are of the song as it is now
  void want();                              // measure as soon as it is quiet (nothing when fresh or already wanted)
  void again();                             // measure even when nothing changed (the button)
  void drop();                              // nobody waits any more: a running pass stops
  bool wanted() const { return fWant || fRunning; }
  std::string status() const;               // one line for the window: what it waits for, how far it is ("" = nothing to say)

  // whoever shows the measurements: called when they or the status change. With `keep` the store measures again by itself
  // after an edit, as long as the last pass took less than kAutoSec.
  void listen(const void* who, std::function<void()> f, bool keep);
  void forget(const void* who);
  static constexpr double kAutoSec = 10;
  void look();                              // the song may have changed (edits call it; a window does when the pointer enters)

  // one pass over a range of its own (the energy arc): the measurements, or null and whether trying again helps
  // byHand = somebody asked for it just now: an edit does not stop it;
  // `only` = that one track, by hand
  void pass(double from, double to, const std::string& what, std::function<void(Snap, bool again)> done, const std::string& only = "", bool byHand = false);
  void bars(double& from, double& to) const { range(from, to); }

  void wake(double now) override;

 private:
  struct Listener { const void* who; std::function<void()> f; bool keep; };
  struct Now { uint64_t seq = 0; double from = 0, to = 0; const void* song = nullptr; bool operator==(const Now& o) const { return seq == o.seq && from == o.from && to == o.to && song == o.song; } };
  Now state() const;
  void start();
  void tell();
  void clock(double in);
  void range(double& from, double& to, std::string* what = nullptr) const;
  Scope fScope;
  AppCore& fApp;
  std::vector<Listener> fListen;
  Snap fLatest;
  Now fLatestOf, fSeen;
  void ended();
  std::function<void()> fNext;  // a pass by hand that waits for the running one to stop
  bool fWant = false, fRunning = false, fFailed = false, fByHand = false;
  int fPiece = 0;               // Arc: the piece that is next
  bool fArcDone = false;        // and whether all are there
  double fQuietAt = 0, fWakeAt = 0;
  std::string fTold;
};

// the tracks as the findings need them, and the ids of those that make sound themselves
std::vector<TrackInfo> trackInfos(AppCore& app);

}  // namespace fn::rest
