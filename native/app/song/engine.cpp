// Fortuan Native (task NUI stage 6): SimEngine and the engine factory (see engine.h).
#include "song/engine.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

#include "../dsp/al_mixmeasure.h"

namespace fn::song {

namespace {
EngineFactory gFactory = nullptr;
bool gSimMeters = false;
std::function<void(const std::string&, double, al::mm::Result&)> gSimMeasure;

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

// a stereo float WAV with a quiet 220 Hz tone (the test clock's exports and takes)
// a path inside a JSON string: Windows' backslashes escaped
std::string jsonPath(const std::string& p) {
  std::string o;
  for (char c : p) {
    if (c == '\\' || c == '"') o += '\\';
    o += c;
  }
  return o;
}

bool toneWav(const std::string& path, double secs, double rate) {
  const uint32_t n = (uint32_t)std::max(1.0, std::round(secs * rate)), dl = n * 8;
  std::string b = "RIFF";
  auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b += (char)(v >> (8 * i)); };
  auto p16 = [&](uint16_t v) { b += (char)v; b += (char)(v >> 8); };
  p32(36 + dl); b += "WAVEfmt "; p32(16); p16(3); p16(2); p32((uint32_t)rate); p32((uint32_t)rate * 8); p16(8); p16(32); b += "data"; p32(dl);
  for (uint32_t i = 0; i < n; ++i) {
    float v = (float)(0.25 * std::sin(2 * 3.14159265358979 * 220 * i / rate));
    b.append((const char*)&v, 4);
    b.append((const char*)&v, 4);
  }
  std::ofstream f(path, std::ios::binary);
  f.write(b.data(), (std::streamsize)b.size());
  return bool(f);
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
  void play(double beat) override {
    fPlaying = true; fFrom = beat; fT0 = -1;
    if (fRecording && fRecBeat < 0) fRecBeat = beat;
  }
  void stop() override { fFrom = fLast; fPlaying = false; }
  void setLoop(bool on, double a, double b) override { fLoop = on && b > a; fA = a; fB = b; }
  bool playing() const override { return fPlaying; }
  double beat(double now) override {
    if (!fPlaying) return fFrom;
    if (fT0 < 0) fT0 = now;
    double b = fMap.on() ? fMap.beatOf(fMap.secOf(fFrom) + now - fT0) : fFrom + (now - fT0) * fBpm / 60.0;
    if (fLoop && fFrom < fB && b >= fB) b = fA + std::fmod(b - fA, fB - fA);
    return fLast = b;
  }
  double bpm() const override { return fBpm; }
  bool launch(const std::string& track, const std::string& node, double at) override {
    ++launches;
    lastTrack = track; lastNode = node; lastAt = at;
    return true;
  }
  void loudnessReset() override { fTpMax = 0; }
  bool spectra(std::vector<Spectrum>& out) override {  // made up: a bass hump, a mid hump and air, moving with the beat
    out.clear();
    if (!gSimMeters || !fPlaying || spectrumIds.empty()) return false;
    const double t = fLast * 60.0 / fBpm;
    int n = 0;
    for (size_t a = 0; a <= spectrumIds.size(); ++n) {
      size_t b = std::min(spectrumIds.find(',', a), spectrumIds.size());
      Spectrum s;
      s.id = spectrumIds.substr(a, b - a);
      a = b + 1;
      s.db.resize(Spectrum::P);
      const double pump = 6 * std::fabs(std::sin(t * 3.1 + n));
      for (int i = 0; i < Spectrum::P; ++i) {
        const double u = i / double(Spectrum::P - 1), k = (u - 0.15 - 0.1 * n) / 0.09, m = (u - 0.55) / 0.2;
        s.db[(size_t)i] = float(-62 - 40 * u + (30 - pump) * std::exp(-k * k) + (18 + pump) * std::exp(-m * m) + 2 * std::sin(i * 0.9 + t * 7) - 6 * n);
      }
      s.scale = 0.6f;
      s.corr = float(0.6 + 0.35 * std::sin(t * 1.7));
      s.frames.resize(512);
      for (int f = 0; f < 256; ++f) {
        const double x = std::sin(f * 0.21 + t * 40);
        s.frames[(size_t)(2 * f)] = (int8_t)std::lround(120 * x);
        s.frames[(size_t)(2 * f + 1)] = (int8_t)std::lround(120 * std::sin(f * 0.21 + t * 40 + 0.5 + 0.3 * std::sin(t)));
      }
      for (int c = 0; c < 3; ++c) { const float v = float(0.25 + 0.5 * std::fabs(std::sin(t * 5 + c * 0.1))); s.col[2 * c] = -v; s.col[2 * c + 1] = v * 0.9f; }
      out.push_back(std::move(s));
    }
    return true;
  }
  float fTpMax = 0;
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
      if (i == fIds.size()) { m.tp = std::max(m.l, m.r) * 1.05f; m.lufsM = float(-14 + 3 * std::sin(ph)); m.lufsS = float(-14.5 + std::sin(ph * 0.4)); m.lufsI = -14.6f; m.lra = 5.2f; m.tpMax = fTpMax = std::max(fTpMax, m.tp); }
      out.push_back({i < fIds.size() ? fIds[i] : std::string("@master"), m});
    }
    return true;
  }
  void poll() override {
    if (fDone) { auto d = std::move(fDone); fDone = nullptr; d(true, "test clock"); }
    auto q = std::move(fLater);
    fLater.clear();
    for (auto& f : q) f();
  }
  void bounce(const BounceJob& j, const std::string&, std::function<void(bool, std::string)> done) override {
    fPlaying = false;
    const double secs = (fMap.on() ? fMap.span(j.from, j.to) : (j.to - j.from) * 60.0 / fBpm) + j.tail;
    const bool ok = j.to > j.from && toneWav(j.out, secs, j.rate);
    ++bounces;
    fLater.push_back([=] { done(ok, ok ? "\"ok\":true,\"engine\":\"test clock\"" : "\"ok\":false,\"error\":\"cannot write\""); });
  }
  void watchDevice(const std::string&, int, bool on, std::function<void(bool, double, double)> done) override {
    if (!on && done) fLater.push_back([done] { done(true, 1, 4); });  // every device adds 6 dB
  }
  void measure(const BounceJob& j, const std::string&,
               std::function<void(bool, std::string)> done) override {
    if (fPlaying || fRecording) { fLater.push_back([done] { done(false, "\"ok\":false,\"busy\":true"); }); return; }
    ++measures;
    al::mm::Result r;
    r.rate = 12000;
    r.seconds = (j.to - j.from) * 60.0 / fBpm;
    if (gSimMeasure) gSimMeasure(j.scene, r.seconds, r);
    else {
      auto fft = std::make_shared<const al::mm::Fft>(r.rate);
      std::vector<std::string> ids = sceneIds(j.scene);
      ids.push_back("@master");
      const int n = (int)std::min(r.seconds * r.rate, 60 * r.rate);
      std::vector<float> x((size_t)n);
      for (size_t k = 0; k < ids.size(); ++k) {  // a tone per track, two octaves apart from its neighbour's neighbour
        const double hz = 55 * std::pow(2.0, (double)(k % 7)), g = ids[k] == "@master" ? 0.7 : 0.25;
        for (int i = 0; i < n; ++i) x[(size_t)i] = (float)(g * std::sin(2 * 3.14159265358979 * hz * i / r.rate));
        al::mm::Meter m(ids[k], r.rate, fft);
        m.t.slots.push_back({"", "in"});
        m.slot(0, x.data(), x.data(), n);
        m.pre(x.data(), x.data(), n);
        m.post(x.data(), x.data(), n);
        r.tracks.push_back(std::move(m.finish()));
      }
    }
    const bool ok = al::mm::write(j.out, r);
    fLater.push_back([done, ok] { done(ok, ok ? "\"ok\":true" : "\"ok\":false,\"error\":\"cannot write\""); });
  }
  double bounceProgress() const override { return 1; }
  void recordStart(const std::string& tracks, const std::string& dir, std::function<void(bool, std::string)> done) override {
    fRecTracks = tracks;
    fRecDir = dir;
    fRecBeat = fPlaying ? fLast : -1;  // else where play starts
    fRecording = true;
    fLater.push_back([done] { done(true, "\"ok\":true"); });
  }
  void recordStop(std::function<void(bool, std::string)> done) override {
    if (!fRecording) { done(false, "not recording"); return; }
    fRecording = false;
    // one take per track id in the list, one second of tone each
    std::string takes;
    size_t at = 0;
    int k = 0;
    while ((at = fRecTracks.find("\"id\":\"", at)) != std::string::npos) {
      at += 6;
      size_t e = fRecTracks.find('"', at);
      std::string id = fRecTracks.substr(at, e - at), path = fRecDir + "/take-" + std::to_string(k++) + ".wav";
      toneWav(path, 1.0, 48000);
      char b[64];
      std::snprintf(b, sizeof b, "%.6f", std::max(0.0, fRecBeat));
      takes += std::string(takes.empty() ? "" : ",") + "{\"id\":\"" + id + "\",\"path\":\"" + jsonPath(path) + "\",\"beat\":" + b + ",\"frames\":48000,\"rate\":48000}";
    }
    fLater.push_back([done, takes] { done(true, "\"ok\":true,\"takes\":[" + takes + "]"); });
  }

 public:
  int launches = 0, bounces = 0, measures = 0;
  std::string lastTrack, lastNode;
  double lastAt = 0;

 private:
  std::function<void(bool, std::string)> fDone;
  std::vector<std::function<void()>> fLater;
  std::string fRecTracks, fRecDir;
  double fRecBeat = 0;
  bool fRecording = false;
  bool fPlaying = false, fLoop = false;
  double fFrom = 0, fT0 = -1, fBpm = 120, fA = 0, fB = 16, fLast = 0;
  std::vector<std::string> fIds;
  uint64_t fTick = 0;
};
}  // namespace

std::unique_ptr<Engine> makeSimEngine() { return std::make_unique<SimEngine>(); }
void setSimMeters(bool on) { gSimMeters = on; }
void setSimMeasure(std::function<void(const std::string&, double, al::mm::Result&)> f) { gSimMeasure = std::move(f); }
void setEngineFactory(EngineFactory f) { gFactory = f; }
std::unique_ptr<Engine> makeEngine() { return gFactory ? gFactory() : makeSimEngine(); }

}  // namespace fn::song
