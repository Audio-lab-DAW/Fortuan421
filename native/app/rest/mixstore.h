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
  static MixStore& of(AppCore& app);
  explicit MixStore(AppCore& app);
  ~MixStore() override;

  using Snap = std::shared_ptr<const MixSnap>;
  Snap latest() const { return fLatest; }   // the newest measurements, of the song as it was then (null = none yet)
  bool fresh() const;                       // they are of the song as it is now
  void want();                              // measure as soon as it is quiet (nothing when fresh or already wanted)
  void drop();                              // nobody waits any more: a running pass stops
  bool wanted() const { return fWant || fRunning; }
  std::string status() const;               // one line for the window: what it waits for, how far it is ("" = nothing to say)

  // whoever shows the measurements: called when they or the status change. With `keep` the store measures again by itself
  // after an edit, as long as the last pass took less than kAutoSec.
  void listen(const void* who, std::function<void()> f, bool keep);
  void forget(const void* who);
  static constexpr double kAutoSec = 10;

  // one pass over a range of its own (the energy arc): the measurements, or null and whether trying again helps
  void pass(double from, double to, const std::string& what, std::function<void(Snap, bool again)> done);

  void wake(double now) override;

 private:
  struct Listener { const void* who; std::function<void()> f; bool keep; };
  struct Now { uint64_t seq = 0; double from = 0, to = 0; const void* song = nullptr; bool operator==(const Now& o) const { return seq == o.seq && from == o.from && to == o.to && song == o.song; } };
  Now state() const;
  void start();
  void tell();
  void clock(double in);
  AppCore& fApp;
  std::vector<Listener> fListen;
  Snap fLatest;
  Now fLatestOf, fSeen;
  std::vector<std::pair<size_t, Snap>> fKept;  // by what they depend on (the scene, the automation, the range)
  bool fWant = false, fRunning = false, fFailed = false;
  double fQuietAt = 0, fWakeAt = 0;
  std::string fTold;
};

// the tracks as the findings need them, and the ids of those that make sound themselves
std::vector<TrackInfo> trackInfos(AppCore& app);

}  // namespace fn::rest
