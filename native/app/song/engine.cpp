// Fortuan Native (task NUI stage 6): SimEngine and the engine factory (see engine.h).
#include "song/engine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace fn::song {

namespace {
EngineFactory gFactory = nullptr;
bool gSimMeters = false;

// the node ids of a scene: every {"id":"..","kind":".." object
std::vector<std::string> sceneIds(const std::string& s) {
  std::vector<std::string> o;
  size_t i = 0;
  while ((i = s.find("{\"id\":\"", i)) != std::string::npos) {
    size_t a = i + 7, e = s.find('"', a);
    if (e == std::string::npos) break;
    if (s.compare(e, 9, "\",\"kind\":") == 0) o.push_back(s.substr(a, e - a));
    i = e;
  }
  return o;
}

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
    fIds = sceneIds(scene);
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
  bool meters(std::vector<std::pair<std::string, Meter>>& out) override {
    if (!gSimMeters || !fPlaying) return false;
    out.clear();
    double t = fLast * 60.0 / fBpm;
    ++fTick;
    for (size_t i = 0; i <= fIds.size(); ++i) {
      Meter m;
      double ph = t * (1.3 + 0.17 * (double)i) + (double)i;
      m.l = float(0.35 + 0.3 * std::fabs(std::sin(ph)));
      m.r = float(0.35 + 0.3 * std::fabs(std::cos(ph * 0.9)));
      m.corr = float(std::cos(ph * 0.3));
      if (scopesOn) {
        m.scope.resize(512);
        for (int f = 0; f < 256; ++f) {
          double a = std::sin(f * 0.21 + ph), b = std::sin(f * 0.21 + ph + 0.6 + 0.1 * (double)i);
          m.scope[2 * f] = (int8_t)std::lround(a * 120);
          m.scope[2 * f + 1] = (int8_t)std::lround(b * 120);
        }
      }
      if (i == fIds.size()) { m.tp = std::max(m.l, m.r) * 1.05f; m.lufsM = float(-14 + 3 * std::sin(ph)); m.lufsS = -14.5f; }
      out.push_back({i < fIds.size() ? fIds[i] : std::string("@master"), m});
    }
    return true;
  }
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
  std::vector<std::string> fIds;
  uint64_t fTick = 0;
};
}  // namespace

std::unique_ptr<Engine> makeSimEngine() { return std::make_unique<SimEngine>(); }
void setSimMeters(bool on) { gSimMeters = on; }
void setEngineFactory(EngineFactory f) { gFactory = f; }
std::unique_ptr<Engine> makeEngine() { return gFactory ? gFactory() : makeSimEngine(); }

}  // namespace fn::song
