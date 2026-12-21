// Fortuan Native (task NUI stage 6): SimEngine and the engine factory (see engine.h).
#include "song/engine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace fn::song {

namespace {
EngineFactory gFactory = nullptr;

double sceneBpm(const std::string& s) {
  size_t i = s.find("\"bpm\":");
  double b = i == std::string::npos ? 120 : std::atof(s.c_str() + i + 6);
  return b > 0 ? b : 120;
}

// The test clock: plays in time with the UI frame clock, no sound, no meters.
class SimEngine : public Engine {
 public:
  std::string name() const override { return "no sound (test clock)"; }
  bool hasSound() const override { return false; }
  void load(const std::string& scene, const std::string&, std::function<void(bool, std::string)> done) override {
    fBpm = sceneBpm(scene);
    fDone = std::move(done);
  }
  bool loading() const override { return bool(fDone); }
  void play(double beat) override { fPlaying = true; fFrom = beat; fT0 = -1; }
  void stop() override { fFrom = fLast; fPlaying = false; }
  void setLoop(bool on, double a, double b) override { fLoop = on && b > a; fA = a; fB = b; }
  bool playing() const override { return fPlaying; }
  double beat(double now) override {
    if (!fPlaying) return fFrom;
    if (fT0 < 0) fT0 = now;
    double b = fFrom + (now - fT0) * fBpm / 60.0;
    if (fLoop && fFrom < fB && b >= fB) b = fA + std::fmod(b - fA, fB - fA);
    return fLast = b;
  }
  double bpm() const override { return fBpm; }
  bool launch(const std::string& track, const std::string& node, double at) override {
    ++launches;
    lastTrack = track; lastNode = node; lastAt = at;
    return true;
  }
  bool meters(std::vector<std::pair<std::string, Meter>>&) override { return false; }
  void poll() override {
    if (fDone) { auto d = std::move(fDone); fDone = nullptr; d(true, "test clock"); }
  }

 public:
  int launches = 0;
  std::string lastTrack, lastNode;
  double lastAt = 0;

 private:
  std::function<void(bool, std::string)> fDone;
  bool fPlaying = false, fLoop = false;
  double fFrom = 0, fT0 = -1, fBpm = 120, fA = 0, fB = 16, fLast = 0;
};
}  // namespace

std::unique_ptr<Engine> makeSimEngine() { return std::make_unique<SimEngine>(); }
void setEngineFactory(EngineFactory f) { gFactory = f; }
std::unique_ptr<Engine> makeEngine() { return gFactory ? gFactory() : makeSimEngine(); }

}  // namespace fn::song
