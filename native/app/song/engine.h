// Fortuan Native (task NUI stage 6): the arrangement's link to the sound engine.
// The window apps link 421Thalamus in-process (libthalamus, thal_engine.cpp, CMake option FN_ENGINE); the headless tests
// and the browser build use SimEngine, a clock with the same contract and no sound. The UI never waits on the engine:
// a song loads on a worker thread, the playhead and meters are read from atomics on display frames.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace fn::song {

struct Meter {
  float l = 0, r = 0;  // peak 0..1+ (linear) over the last meter period
};

class Engine {
 public:
  virtual ~Engine() = default;
  virtual std::string name() const = 0;       // "421Thalamus" / "no sound (test clock)"
  virtual bool hasSound() const = 0;
  // Loads a scene (JSON text, fm::scene) on a worker; done(ok, error or summary) is called later from poll().
  virtual void load(const std::string& sceneJson, const std::string& workDir, std::function<void(bool, std::string)> done) = 0;
  virtual bool loading() const = 0;
  virtual void play(double beat) = 0;
  virtual void stop() = 0;
  virtual void setLoop(bool on, double a, double b) = 0;
  virtual bool playing() const = 0;
  virtual double beat(double now) = 0;        // the beat heard now (now = the UI frame clock, seconds)
  virtual double bpm() const = 0;
  // Per track id, the meters since the last call; false when nothing new arrived.
  virtual bool meters(std::vector<std::pair<std::string, Meter>>& out) = 0;
  virtual void poll() = 0;
  // the automation lanes the engine plays itself (its 'auto' command; Song::autoListJson)
  // Clip launching (the 'clips' command, switched on the frame, no reload): a track's clips replaced by nodeJson
  // ({"clips":[...]}) from `atBeat` on. false = refused (the caller reloads the scene instead). The test clock logs them.
  virtual bool launch(const std::string& track, const std::string& nodeJson, double atBeat) { (void)track; (void)nodeJson; (void)atBeat; return false; }
  virtual void setAuto(const std::string& listJson) { (void)listJson; }                    // UI thread, every frame: runs finished load callbacks
  // task NBM: the engine's status as one JSON object (render time, callbacks, overloads, device); "" when it has none.
  // Takes the engine's locks: the benchmark asks at step edges only, never per frame.
  virtual std::string statusJson() { return ""; }
  // stage 7b: a job line (the engine's 'ajob' command, e.g. a warp render); runs on the engine's job threads, this call
  // waits for the answer (call it from a worker thread). "" = this engine runs no jobs.
  virtual std::string runJob(const std::string& jobJson) { (void)jobJson; return ""; }
};

std::unique_ptr<Engine> makeSimEngine();
// The real engine when the program was built with it (FN_ENGINE), else the sim. argv0 = the program (plug-in scanner).
using EngineFactory = std::unique_ptr<Engine> (*)();
void setEngineFactory(EngineFactory f);
std::unique_ptr<Engine> makeEngine();
// FN_ENGINE builds (thal_engine.cpp): makeEngine() gives 421Thalamus from now on. Call before the AppCore is made.
void useThalamus();

}  // namespace fn::song
