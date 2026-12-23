// Fortuan Native: Cortex's Train page behind the scenes (devices/train_box.h shows it). Recordings become a model with the
// helper cortex-train (tools/cortex-lab/cortex_train.py, made by .github/workflows/cortex-train.yml), downloaded on first use.
// Rule: training never disturbs playback. It waits while hold() is on (the song plays, records or someone sings through an instrument),
// works at the lowest priority otherwise, and a finished model goes onto the track only when the song stands still.
// All calls on the UI thread; slow work runs in Jobs and in the helper.
#pragma once
#include <atomic>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "ai/child.h"
#include "ai/net.h"
#include "devices/train.h"

namespace fn::ai {

struct OwnModel { std::string id, name, b64, p64; };  // as the song keeps it (S.crxModels): the model and its performer

class CortexTrainer {
 public:
  CortexTrainer(Jobs& jobs, Http* http, std::string dir, std::string platform);
  ~CortexTrainer();
  const dev::TrainLive& live() const { return fLive; }
  void ask(dev::TrainAsk what, const std::string& text, const std::string& track = "");  // all but AddFiles and AddSong
  void add(const std::string& path, const std::string& name = "");
  void hold(bool on, bool live = false);  // live: not the song but someone singing or playing in; every frame is fine
  bool held() const { return fHold; }

  std::function<void()> kick;      // jobs were given: the pump looks for their results
  std::function<void()> wake;      // from any thread: pump the jobs soon
  std::function<void()> changed;   // live() is different
  // a model for this Cortex track; `final` = the training is over (else "Listen now")
  std::function<void(const std::string& track, const OwnModel& m, bool final)> made;

  // the models made on this computer: the library beside the songs' own ones
  const std::vector<std::pair<std::string, std::string>>& library() const;  // id, name; the newest first
  bool fromLibrary(const std::string& id, OwnModel& out) const;
  // the file the engine plays for a model of a song, written when it is not there yet; its name changes with its content
  std::string fileOf(const OwnModel& m) const;
  static bool ownId(const std::string& id);  // "mine-..." with nothing in it that could leave the folder

  std::vector<std::string> helper;  // tests: this program instead of the downloaded one, with the base models in this folder
  std::string helperModels;
  static std::vector<std::string> releaseUrls();

 private:
  void start(const std::string& track);
  void fetchHelper();
  void prepare();
  void launch();
  void line(const std::string& json);
  void ended(int code);
  void finish(const std::string& path, const std::string& perf, bool final);
  void say(const std::string& text, bool bad = false);
  void fail(const std::string& why);
  void idle();
  void deliver();
  void tell() { if (changed) changed(); }
  void run(std::function<std::function<void()>(Jobs::Cancel)> work);
  void keep(const OwnModel& m) const;  // into the library
  std::string jobDir() const { return fDir + "/cortex-train/jobs/" + fJobId; }
  std::string mineDir() const { return fDir + "/models/cortex/mine"; }
  static bool ready(const std::string& dir, const std::string& platform, std::vector<std::string>& prog);
  static bool update(Http* http, const std::string& dir, const std::string& platform, const std::atomic<bool>& stop,
                     const std::function<void(double)>& part, const std::function<void()>& unpacking, std::string& err);

  Jobs& fJobs;
  Http* fHttp;
  std::string fDir, fPlatform;
  dev::TrainLive fLive;
  std::vector<std::string> fPaths;  // of live().takes
  bool fHold = false, fLiveIn = false;  // held; by someone singing, not by the song
  void sayHeld();
  enum Step { Idle, Helper, Preparing, Ready, Running } fStep = Idle;
  bool fFetching = false;           // goes on when Stop is pressed: the next training needs it anyway
  int fJob = 0;                     // counts trainings: answers of an older one are not listened to
  std::string fTrack, fId, fName, fSnap, fJobId;
  double fLeft = -1;                // seconds of training left
  std::unique_ptr<Child> fChild;
  struct Made { std::string track; OwnModel m; };
  std::vector<Made> fMade;          // finished while the song plays
  std::shared_ptr<int> fAlive = std::make_shared<int>(0);
  std::shared_ptr<std::atomic<bool>> fQuit = std::make_shared<std::atomic<bool>>(false), fStop;  // fStop: this training's own
  mutable std::vector<std::pair<std::string, std::string>> fLibrary;
  mutable bool fLibraryRead = false;
};

std::string toBase64(const std::string& bytes);
std::string fromBase64(const std::string& text);

}  // namespace fn::ai
