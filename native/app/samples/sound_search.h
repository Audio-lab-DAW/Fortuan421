// Fortuan Native: typed search that also finds samples by how they sound (docs/native-ui/sound-search.md). One per app,
// made by SamplesFeature (samples/install.h, AppCore::samples()->sound). It ties together
//   Library     lists the samples and hears them on its idle thread, never while the transport plays
//   SoundModel  the downloaded model (155 MB and ONNX Runtime, once, when the user switches the search on)
// A view calls search() instead of Library::search() and shows what comes back: names first, then sounds. Everything here is
// called on the UI thread and returns at once; the slow part runs on one job thread and pump() brings its answers.
#pragma once
#include <atomic>
#include <functional>
#include <list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ai/net.h"
#include "samples/library.h"
#include "samples/sound_model.h"

namespace fn::smp {

struct SoundResults {
  std::vector<SoundMatch> list;     // the samples whose name matches, as Library::search gives them, then those by sound
  size_t byName = 0;                // how many of them match by name
  bool waiting = false;             // the words are being read: ask again when an observer is called (a moment)
};

class SoundSearch {
 public:
  enum class State {
    Unavailable,                    // this build cannot do it (the browser build, or no network layer and no model files)
    Off,                            // the user has not switched it on
    Downloading,                    // downloadFrac() of downloadMb()
    Preparing,                      // the model is opened, the word bank worked out (a few seconds, once)
    Ready,                          // search() finds by sound; progress() says how many samples were heard so far
    Failed,                         // error() says why; enable() tries again
  };
  struct Setup {
    std::string models;             // <settings>/models, as the other downloaded models
    std::string platform;           // "mac-arm64" ...
    std::unique_ptr<ai::Http> http; // null = this build cannot download
    std::function<void()> wake;     // any thread: call pump() soon (Host::wakeFromThread)
    std::function<void(bool)> keep; // the user switched it on or off
  };
  SoundSearch(Library& lib, Setup s);
  ~SoundSearch();

  State state() const;
  bool on() const { return fOn; }   // switched on, whatever state it is in
  const std::string& error() const;
  // on: downloads what is missing, then gets ready. off: stops a download; the files and what was heard are kept.
  void enable();
  void disable();
  void start();                     // at the app's start when the user had it on: as enable(), without telling keep()

  double downloadMb() const;        // before the download: how much it is; while it runs: all of it
  double downloadFrac() const { return fFrac.load(); }  // 0..1

  struct Progress { int done = 0, total = 0; };
  Progress progress() const;        // samples heard, of those that can be read

  // Names first, then sounds. q.limit counts the names only; at most kSoundMost sounds follow. All of q's filters hold for both.
  SoundResults search(const Query& q);
  void warm();                      // the search field got the focus: the word model is opened, so the first search is fast

  // told on the UI thread when state() changed or the words a search waited for were read; Library::version() grew then too
  int observe(std::function<void()> f);
  void unobserve(int token);
  void pump();                      // UI thread, after wake()
  size_t observers() const { return fObs.size(); }      // tests
  bool busy() const { return fJobs && fJobs->busy(); }  // tests

 private:
  using Cancel = std::shared_ptr<std::atomic<bool>>;
  std::shared_ptr<SoundModel> makeModel() const;
  void begin();
  void stopWork();
  void tell();
  void read(const std::string& words);
  const SoundAsk* known(const std::string& words);
  Library& fLib;
  Setup fS;
  std::shared_ptr<SoundModel> fModel;
  State fState = State::Off;
  bool fOn = false;
  std::string fError;
  mutable std::string fSaid;
  Cancel fCancel;                   // of the work in flight
  std::atomic<double> fFrac{0};
  std::atomic<bool> fOpening{false};
  double fMb = 0;
  std::list<std::pair<std::string, SoundAsk>> fKnown;  // the last 32 queries, newest first
  std::string fWant, fReading;      // the newest words asked for, those being read now
  std::vector<std::pair<int, std::function<void()>>> fObs;
  int fNext = 1;
  std::unique_ptr<ai::Jobs> fJobs;  // made when it is switched on; last: its thread ends before the rest goes
};

}  // namespace fn::smp
