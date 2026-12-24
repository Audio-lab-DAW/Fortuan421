// Fortuan Native: similar sounds, the listener. It plays the sounds the app makes itself (sounds.h) once, on the side,
// and writes what it heard into the book (prints.h). It uses 421Thalamus's background render, the same one a preset click
// in the Browser uses: only while the song stands, and given up the moment somebody plays, records or exports (Ilja's rule:
// never while playing). One render is in flight at a time; drum pads go sixteen to a render, instruments a few side by
// side, each on a core of its own. The listening maths runs off the UI thread.
#pragma once
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

#include "similar/prints.h"
#include "similar/sounds.h"

namespace fn {
class AppCore;
}
namespace fn::sim {

class Listener {
 public:
  Listener(AppCore& app, Book& book);
  ~Listener();
  // sounds whose print is wanted. front: somebody waits for them, so they come before the rest
  void want(const std::vector<Sound>& sounds, bool front);
  // `then` runs once every one of these keys is known (heard, or found silent); at once when they all are
  void when(const std::vector<std::string>& keys, std::function<void()> then);
  void pump();                       // starts the next render when none is in flight and the song stands
  size_t waiting() const { return fQ.size() + fFlying.size(); }
  bool flying() const { return !fFlying.empty(); }
  void forget();                     // nobody waits any more (the app closes)
  std::function<void(double)> later; // asks to be pumped again in so many seconds (the feature's own wake, no timer)
  std::function<void()> onHeard;     // prints arrived
  int renders = 0, heard = 0;        // for the tests and the About line

 private:
  struct Wait { std::vector<std::string> keys; std::function<void()> then; };
  void done(bool ok, const std::string& answer, std::vector<Sound> batch, std::vector<std::string> files, bool pads);
  void settle();
  AppCore& fApp;
  Book& fBook;
  std::deque<Sound> fQ;
  std::unordered_set<std::string> fQueued;
  std::vector<Sound> fFlying;
  std::vector<Wait> fWaits;
  std::unordered_set<std::string> fTried;  // given up once already
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);
};

}  // namespace fn::sim
