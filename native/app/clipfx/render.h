// Fortuan Native (task NGP clipfx): the cache of clip renders (the page's CDV.buf / CDV.last and the 150 ms debounce).
// changed() (UI thread, after every song change) compares each audio clip's render key with the one it plays; a new key
// renders 150 ms after the last change, on ONE worker thread, while the clip keeps playing its old render. A finished
// render is a WAV file named by its key in the cache folder (so undo back to an earlier state finds it at once), and
// the clip plays it through ClipModel::setPlayAs. poll() runs on display frames only while something is pending.
#pragma once
#include <condition_variable>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "clipfx/model.h"
#include "clipfx/settings.h"

namespace fn::clipfx {

class RenderCache {
 public:
  RenderCache(ClipModel& m, std::string dir);
  ~RenderCache();
  void changed(double now);   // the song changed: schedule what must render
  bool poll(double now);      // starts due renders, takes finished ones; true = still busy (call again next frame)
  double nextDue() const;     // the earliest scheduled start (or < 0)
  void waitIdle(double now);  // tests: run everything to the end
  void forget();              // a new song: drop what the old one asked for
  struct State { std::string key, playing, file; double due = -1; bool busy = false; };
  const State* state(const std::string& clipId) const;
  bool rendering(const std::string& clipId) const { const State* s = state(clipId); return s && (s->busy || s->due >= 0); }
  // the cache file of a key (exists or not)
  std::string fileFor(const std::string& key) const { return fDir + "/r_" + key + ".wav"; }
  const std::string& dir() const { return fDir; }
  int renders = 0, hits = 0;
  double lastMs = 0;
  double debounce = 0.15;

 private:
  struct Job { std::string clipId, key, file; ClipJob job; std::string srcPath; };
  struct Done { std::string clipId, key, file; bool ok; double ms; };
  void worker();
  ClipModel& fM;
  std::string fDir;
  std::map<std::string, State> fS;
  std::map<std::string, ClipJob> fPendingJob;
  std::thread fT;
  mutable std::mutex fMx;
  std::condition_variable fCv;
  std::deque<Job> fQ;
  std::deque<Done> fDone;
  int fRunning = 0;
  bool fQuit = false;
};

}  // namespace fn::clipfx
