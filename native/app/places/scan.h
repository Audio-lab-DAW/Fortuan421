// Fortuan Native: the Browser's Files tab looks at the computer here. Nothing in this file draws.
//   - a folder's content: its folders, its sounds and its songs (.421), nothing else, in the order a person expects
//     (folders first, "Kick 2" before "Kick 10");
//   - a song's tracks without opening the song: only the end of the file and the few small parts that hold the track
//     list are read, so a song of a gigabyte folds open as fast as a small one;
//   - a search through a folder and what lies in it, by name.
// All of it runs on one background thread, which sleeps when there is nothing to do; the answers come back on the UI
// thread in pump() (AppCore::engineReady, after Host::wakeFromThread). The browser build has no threads: there every job
// runs at once.
#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "include/core/SkImage.h"

namespace fn::places {

struct Entry {
  enum Kind : uint8_t { Folder, Audio, Song } kind = Folder;
  std::string name, path;
  uint64_t size = 0;
  int64_t at = 0;     // when it was changed, seconds since 1970; 0 = not known
  std::string where;  // a search result: the folder it lies in, from the place the search began
};

struct Listing {
  std::vector<Entry> items;
  bool ok = true;     // false = the folder could not be read
  bool more = false;  // it holds more than kMost: the rest is left out
  static constexpr size_t kMost = 4000;
};
Listing listFolder(const std::string& dir);
bool isSong(const std::string& path);  // a .421
bool nameLess(const std::string& a, const std::string& b);  // without regard to capitals, numbers by their value

// one track of a song that is not open
struct PeekTrack {
  std::string id, name, kind, grp;  // kind: "inst", "audio", "group", "return"
  std::string inst;                 // an instrument track: its instrument's type
  uint32_t color = 0xff7a8bff;
  int clips = 0, fx = 0, notes = 0;
  std::vector<std::string> fxTypes;  // the effects' types, in order
};
struct SongPeek {
  bool ok = false;
  std::string err;        // why not, in words that follow "This song"
  double bpm = 0;
  std::vector<PeekTrack> tracks;
};
SongPeek peekSong(const std::string& path);

// a sound looked at without playing it
struct SoundPeek {
  bool ok = false;
  double secs = 0, sr = 0;
  int ch = 0;
  std::string peaks;  // its wave, a character 0..z for each step (devices/browser_list.h)
};
SoundPeek peekSound(const std::string& path);

// a place the Files tab offers at its left
struct Place {
  std::string id;    // "recent", or its path
  std::string name, path, glyph;
  int group = 0;     // 0 songs, 1 this computer, 2 the user's own, 3 sample folders
};
std::string homeFolder();
std::vector<Place> computerPlaces();  // the home folder, Desktop, Documents, Music, Downloads, the drives

class Scanner {
 public:
  explicit Scanner(std::function<void()> wake);  // wake: from the thread, something waits for pump()
  ~Scanner();
  // every answer comes in pump(), on the UI thread. `alive` false by then = nobody wants it any more
  using Alive = std::shared_ptr<std::atomic<bool>>;
  void list(const std::string& dir, Alive alive, std::function<void(Listing)> done);
  void peek(const std::string& path, Alive alive, std::function<void(SongPeek)> done);
  void sound(const std::string& path, Alive alive, std::function<void(SoundPeek)> done);
  void picture(const std::string& path, int width, Alive alive, std::function<void(sk_sp<SkImage>)> done);
  // every folder, sound and song under root whose name holds all words of the query: in batches, `last` with the final one.
  // A newer search ends the one before
  void search(const std::string& root, const std::string& query, Alive alive, std::function<void(std::vector<Entry>, bool last)> got);
  void endSearch();
  void pump();
  bool busy() const;
  void finish();  // tests: waits until every job is done, then pumps

 private:
  using Job = std::function<void()>;
  void run(Job j);
  void post(Job j);
  void loop();
  std::function<void()> fWake;
  mutable std::mutex fM;
  std::condition_variable fCv;
  std::deque<Job> fJobs, fDone;
  std::thread fThread;
  bool fStop = false, fWorking = false;
  std::shared_ptr<std::atomic<bool>> fSearch;  // the running search's "go on"
};

}  // namespace fn::places
