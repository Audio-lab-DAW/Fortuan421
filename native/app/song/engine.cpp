// Fortuan Native (task NUI stage 6): SimEngine and the engine factory (see engine.h).
#include "song/engine.h"
#include "json.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

#include "../dsp/al_mixmeasure.h"
#include "../../engine/mix/part_clock.h"

namespace fn::song {

namespace {
EngineFactory gFactory = nullptr;
bool gSimMeters = false;
std::string gSimNext;
std::function<void(double, Meter&)> gSimMaster;
double gSimTake = 1, gSimEarly = 0;
std::function<void(const std::string&)> gSimLines;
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

bool toneWav(const std::string& path, double secs, double rate, bool ramp = false) {
  const uint32_t n = (uint32_t)std::max(1.0, std::round(secs * rate)), dl = n * 8;
  std::string b = "RIFF";
  auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b += (char)(v >> (8 * i)); };
  auto p16 = [&](uint16_t v) { b += (char)v; b += (char)(v >> 8); };
  p32(36 + dl); b += "WAVEfmt "; p32(16); p16(3); p16(2); p32((uint32_t)rate); p32((uint32_t)rate * 8); p16(8); p16(32); b += "data"; p32(dl);
  for (uint32_t i = 0; i < n; ++i) {
    float v = ramp ? (float)(0.1 + 0.001 * i / rate) : (float)(0.25 * std::sin(2 * 3.14159265358979 * 220 * i / rate));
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

}  // namespace
void Engine::loadScene(const fm::Value& scene, const std::string& workDir, bool, std::function<void(bool, std::string)> done) { load(fm::json::toText(scene), workDir, std::move(done)); }

bool reducesGain(const std::string& t) {
  static const char* kTypes[] = {"comp", "limit", "gate", "duck", "glue", "dbus", "ott", "mband", "deess", "side", "ftvs", "reson", "shaper", "ftsf"};
  for (const char* k : kTypes) if (t == k) return true;
  return false;
}

Sign signOf(const std::string& t) {
  if (reducesGain(t)) return Sign::Down;
  if (t == "clip") return Sign::Clip;
  if (t == "drive" || t == "sat") return Sign::Drive;
  static const char* kShape[] = {"eq", "delay", "tdelay", "bdelay", "vdelay", "etape", "reverb", "hall", "conv", "clouds", "blur",  // the engine's Chain::addsSound, and the Pro EQ
                                 "ftms", "shaper.move", "ftsf.move"};         // curves and steps that move the sound without turning it down (signType)
  for (const char* k : kShape) if (t == k) return Sign::Shape;
  return Sign::None;
}

float signAmount(const std::string& t, const float* v, int n) {
  auto at = [&](int i) { return i < n && std::isfinite(v[i]) ? v[i] : 0.f; };
  auto root = [](float x) { return std::sqrt(std::clamp(x, 0.f, 1.f)); };
  auto db = [](float lin) { return lin > 1e-6f ? 20 * std::log10(lin) : -120.f; };
  switch (signOf(t)) {
    case Sign::Down: return root(reductionDb(t, v, n) / 24);
    case Sign::Clip: return root(at(0) / 12);  // the dB the curve took off
    case Sign::Drive: return std::clamp((db(at(0)) + 6) / 42, 0.f, 1.f) * std::clamp(at(1), 0.f, 1.f);  // the peak into the curve (it bends from about 1 on), times the Mix
    case Sign::Shape: {
      if (t == "ftms") return std::clamp(at(0), 0.f, 1.f);                          // how far its curves are from rest
      if (t == "shaper.move" || t == "ftsf.move") return std::clamp(at(1), 0.f, 1.f);  // the same; how much of a step is heard
      if (t != "eq") return std::clamp((db(at(0)) + 54) / 48, 0.f, 1.f);  // what it adds: the peak of out minus in
      float most = 0;  // how far its reacting bands move, dB by band
      for (int i = 0; i < n; ++i) most = std::max(most, std::fabs(at(i)));
      return root(most / 12);
    }
    case Sign::None: break;
  }
  return 0;
}

bool eqReacts(const fm::Value& fx) {
  if (fx.get("type").str() != "eq") return false;
  auto yes = [](const fm::Value& v) { return v.isBool() ? v.boolean() : v.num() != 0; };
  const fm::Value bands = fx.get("p").get("bands");
  for (size_t i = 0; i < bands.size(); ++i) {
    const fm::Value b = bands.at(i), on = b.get("on");
    if (yes(b.get("dyn")) && (on.isNull() || yes(on))) return true;
  }
  return false;
}

std::string signType(const fm::Value& fx) {
  const std::string t(fx.get("type").str());
  if (signOf(t) == Sign::None || (t == "eq" && !eqReacts(fx))) return {};
  if (t == "shaper") {  // it moves the volume (also when nothing is set), the filter or the pan
    const fm::Value to = fx.get("p").get("tgt");
    if (to.isStr() && (to.str() == "filter" || to.str() == "pan")) return "shaper.move";
  } else if (t == "ftsf") {  // only a Gate step turns the sound down
    const fm::Value st = fx.get("p").get("steps");
    bool gate = false;
    for (size_t i = 0; i < st.size() && i < 16; ++i) gate |= st.at(i).get("t").num() == 3;
    if (!gate) return "ftsf.move";
  }
  return t;
}

float reductionDb(const std::string& t, const float* v, int n) {
  auto at = [&](int i) { return i < n && std::isfinite(v[i]) ? v[i] : 0.f; };
  auto gain = [&](int i) { return i < n && std::isfinite(v[i]) ? -20 * std::log10(std::clamp(v[i], 1e-4f, 1.f)) : 0.f; };  // a linear gain
  float d = 0;
  if (t == "limit") d = gain(2);
  else if (t == "gate" || t == "duck") d = gain(1);
  else if (t == "dbus") d = -at(5);
  else if (t == "ott" || t == "mband") d = -std::min({at(0), at(1), at(2)});  // the band turned down the most
  else if (t == "comp" || t == "glue" || t == "deess" || t == "reson") d = -at(0);
  else if (t == "side" || t == "ftvs" || t == "shaper" || t == "ftsf") d = gain(0);  // the lowest gain of the pump, the curve or a Gate step
  return std::clamp(d, 0.f, 80.f);
}

namespace {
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
  void loadScene(const fm::Value& scene, const std::string&, bool, std::function<void(bool, std::string)> done) override {
    const double b = scene.get("bpm").num();
    fBpm = b > 0 ? b : 120;
    fIds.clear();
    const fm::Value N = scene.get("nodes");
    for (size_t i = 0; i < N.size(); ++i) fIds.push_back(std::string(N.at(i).get("id").str()));
    fDone = std::move(done);
  }
  bool loading() const override { return bool(fDone); }
  void play(double beat) override {
    fPlaying = true; fFrom = fLast = beat; fT0 = -1; fPass = 0;
    if (fLiveCfg.on) { fLive.pos = frames(beat); fLive.pass = 1; fLive.rest = false; }
    if (fRecording && fRecBeat < 0) { fRecBeat = beat; fRecTick = fLiveCfg.on ? fLive.tick : -1; }
  }
  void stop() override { fFrom = fLast; fPlaying = false; fLiveT = -1; }
  void setLoop(bool on, double a, double b) override { fLoop = on && b > a; fA = a; fB = b; }
  // Live with parts: the engine's own clock (mix/part_clock.h), 960 frames a beat and a quantum of 8
  static constexpr int kFpb = 960, kQ = 8;
  long long frames(double beat) const { return std::llround(fMap.line(beat) * kFpb); }
  void setParts(const LiveSet& s) override {
    ++partsSent;
    al::PartCfg& c = fLiveCfg;
    c.on = s.on; c.to = s.to >= 0 ? frames(s.to) : -1; c.id = s.id; c.a = frames(s.a); c.b = frames(s.b); c.holds = 0;
    c.next.id = s.next.id; c.next.a = frames(s.next.a); c.next.b = frames(s.next.b); c.next.now = s.next.now; c.next.stop = s.next.stop; c.next.pass = s.next.pass; c.next.n = 0;
    for (double b : s.next.at) if (c.next.n < al::PartCfg::PTS) c.next.at[c.next.n++] = frames(b);
    std::map<std::string, Held> h;
    if (s.on)
      for (const LiveSet::Hold& q : s.hold) {
        const long long a = frames(q.a), n = std::max(1LL, frames(q.b) - a);
        auto it = fHeld.find(q.track);
        if (it != fHeld.end() && it->second.a == a && it->second.n == n) { h[q.track] = it->second; continue; }
        Held x{a, n, fLive.tick - (fLive.pos - a), 0, 1};
        al::partOfHold(fLive, a, a + n, x.base, x.no, x.round);
        h[q.track] = x;
      }
    fHeld = std::move(h);
    if (s.on && !fLive.on) { fLive.pos = frames(fLast); fLiveT = -1; }
    if (!s.on && fLive.on) { if (s.to >= 0) fLast = s.to; fFrom = fLast; fT0 = -1; fLive.on = false; }
    if (!fPlaying && s.on) step();
  }
  LiveNow liveNow() override {
    return {fLive.on, fLive.rest, fLive.id, fLive.id, (int)fLive.pass, fMap.unline((double)std::max(0LL, fLive.pos) / kFpb), (double)fLive.tick / kFpb};
  }
  bool heldBeat(const std::string& track, const LiveNow& now, double& beat) override {
    auto it = fHeld.find(track);
    if (it == fHeld.end()) return false;
    beat = fMap.unline((double)(it->second.a + al::partRound(std::llround(now.tick * kFpb) - it->second.base, it->second.n)) / kFpb);
    return true;
  }
  bool heldRound(const std::string& track, const LiveNow& now, uint32_t& no, int& round) override {
    auto it = fHeld.find(track);
    if (it == fHeld.end()) return false;
    no = it->second.no;
    round = (int)std::max(1LL, it->second.round + al::partRounds(std::llround(now.tick * kFpb) - it->second.base, it->second.n));
    return true;
  }
  bool playing() const override { return fPlaying; }
  double beat(double now) override {
    if (!fPlaying) return fFrom;
    if (fLiveCfg.on) {
      if (fLiveT < 0 || now < fLiveT) fLiveT = now;
      for (const double q = kQ / (kFpb * fBpm / 60.0); fLiveT + q <= now; fLiveT += q) step();
      fPass = (int)fLive.pass - 1;
      return fLast = liveNow().beat;
    }
    if (fT0 < 0) fT0 = now;
    double b = fMap.on() ? fMap.beatOf(fMap.secOf(fFrom) + now - fT0) : fFrom + (now - fT0) * fBpm / 60.0;
    fPass = 0;
    if (fLoop && fFrom < fB && b >= fB) { fPass = (int)std::floor((b - fA) / (fB - fA)); b = fA + std::fmod(b - fA, fB - fA); }
    return fLast = b;
  }
  double heardBeat(double age, int* pass) override {
    double b = fMap.on() ? fMap.beatOf(fMap.secOf(fLast) - age) : fLast - age * fBpm / 60.0;
    int k = fPass;
    if (fLoop && k > 0 && b < fA) { b += fB - fA; --k; }
    if (pass) *pass = k;
    return fPlaying ? b : NAN;
  }
  double bpm() const override { return fBpm; }
  void step() {
    al::partClock(fLive, fLiveCfg, kQ);
    if (fPlaying && fLive.rest && fNextState.state == NextSong::Ready && fLive.id == fNextState.id) takeNext();
    if (fPlaying) al::partWent(fLive, kQ);
  }
  // the set list: ready at the second look, and the change is where the playing song comes to rest for it
  void prepareNext(const NextScene& n) override {
    fNext = n;
    fNextState = {NextSong::Loading, n.start.id, false, false, ""};
    fNextLooks = 0;
  }
  void dropNext() override { if (fNextState.state != NextSong::Taken) fNextState = {}; }
  NextSong nextSong() override {
    if (fNextState.state == NextSong::Loading && ++fNextLooks > 1) {
      const bool shares = gSimNext == "shares";
      fNextState.state = shares ? NextSong::Failed : NextSong::Ready;
      fNextState.shares = shares;
    }
    return fNextState;
  }
  void nextShown() override { fNextState = {}; }
  void takeNext() {
    loadScene(fNext.scene, fNext.dir, true, nullptr);
    fMap = fNext.tempo;
    fLive = {};
    fLiveCfg = {};
    fHeld.clear();
    setParts(fNext.start);
    fLive.pos = fLiveCfg.a;
    al::partClock(fLive, fLiveCfg, kQ);
    fNextState.state = NextSong::Taken;
  }
  NextScene fNext;
  NextSong fNextState;
  int fNextLooks = 0;
  struct Held { long long a = 0, n = 1, base = 0; uint32_t no = 0, round = 1; };
  std::map<std::string, Held> fHeld;
  al::PartNow fLive;
  al::PartCfg fLiveCfg;
  double fLiveT = -1;
  bool launch(const std::string& track, const std::string& node, double at) override {
    ++launches;
    lastTrack = track; lastNode = node; lastAt = at;
    return true;
  }
  void loudnessReset() override { fTpMax = 0; }
  bool spectra(std::vector<LiveSpectrum>& out) override {  // made up: a bass hump, a mid hump and air, moving with the beat
    out.clear();
    if (!gSimMeters || !fPlaying || spectrumIds.empty()) return false;
    const double t = fLast * 60.0 / fBpm;
    int n = 0;
    for (size_t a = 0; a <= spectrumIds.size(); ++n) {
      size_t b = std::min(spectrumIds.find(',', a), spectrumIds.size());
      LiveSpectrum s;
      s.id = spectrumIds.substr(a, b - a);
      a = b + 1;
      s.db.resize(LiveSpectrum::P);
      const double pump = 6 * std::fabs(std::sin(t * 3.1 + n));
      for (int i = 0; i < LiveSpectrum::P; ++i) {
        const double u = i / double(LiveSpectrum::P - 1), k = (u - 0.15 - 0.1 * n) / 0.09, m = (u - 0.55) / 0.2;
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
      m.rms = std::max(m.l, m.r) * 0.35f;
      if (scopesOn) {
        m.scope.resize(512);
        for (int f = 0; f < 256; ++f) {
          double a = std::sin(f * 0.21 + ph), b = std::sin(f * 0.21 + ph + 0.6 + 0.1 * (double)i);
          m.scope[2 * f] = (int8_t)std::lround(a * 120);
          m.scope[2 * f + 1] = (int8_t)std::lround(b * 120);
        }
      }
      if (i == fIds.size()) { m.tp = std::max(m.l, m.r) * 1.05f; m.lufsM = float(-14 + 3 * std::sin(ph)); m.lufsS = float(-14.5 + std::sin(ph * 0.4)); m.lufsI = -14.6f; m.lra = 5.2f; m.tpMax = fTpMax = std::max(fTpMax, m.tp); }
      if (i == fIds.size()) { m.tp = std::max(m.l, m.r) * 1.05f; m.lufsM = float(-14 + 3 * std::sin(ph)); m.lufsS = -14.5f; }
      if (i == fIds.size() && scopesOn) {  // task MWV: a beat-shaped 220 Hz tone, loud on the beat, a quiet octave on the right
        auto n = (long long)std::llround(t * 48000);
        if (n < fPcmAt || n - fPcmAt > 24000) fPcmAt = n - 800;
        for (; fPcmAt < n; ++fPcmAt) {
          double s = fPcmAt / 48000.0, bt = s * fBpm / 60, a = 0.12 + 0.85 * std::exp(-6 * (bt - std::floor(bt))), w = 6.283185307179586 * s;
          m.pcm.push_back((int16_t)std::lround(32000 * a * std::sin(220 * w)));
          m.pcm.push_back((int16_t)std::lround(32000 * a * (0.8 * std::sin(220 * w) + 0.2 * std::sin(440 * w))));
        }
        for (auto& id : watching) { m.watched.push_back({id, {}}); for (size_t q = 0; q + 1 < m.pcm.size(); q += 2) m.watched.back().second.push_back(m.pcm[q] / 3); }
      }
      if (i == fIds.size() && gSimMaster) gSimMaster(t, m);
      out.push_back({i < fIds.size() ? fIds[i] : std::string("@master"), m});
    }
    return true;
  }
  bool deviceReports(std::vector<DeviceReport>& out) override {  // made up: a trigger on every beat and a duck under it
    out.clear();
    if (!gSimMeters || !fPlaying || reportIds.empty()) return false;
    const double ph = std::fmod(fLast, 1.0), k = std::exp(-ph * 9), g = 1 - 0.7 * std::max(0.0, 1 - ph * 1.6);
    for (size_t a = 0; a <= reportIds.size();) {
      const size_t b = std::min(reportIds.find(',', a), reportIds.size());
      out.push_back({reportIds.substr(a, b - a), 3, {(float)k, (float)g}});
      a = b + 1;
    }
    return true;
  }
  bool eqSpectra(std::vector<EqSpectrum>& out) override {  // made up: a bass hump and air, moving with the beat
    out.clear();
    if (!gSimMeters || !fPlaying || eqIds.empty()) return false;
    const double t = fLast * 60.0 / fBpm;
    for (size_t a = 0; a <= eqIds.size();) {
      const size_t b = std::min(eqIds.find(',', a), eqIds.size());
      EqSpectrum s;
      s.id = eqIds.substr(a, b - a);
      a = b + 1;
      for (int i = 0; i < 200; ++i) {
        const double u = i / 199.0, k = (u - 0.27) / 0.08, m = (u - 0.6) / 0.2;
        s.post.push_back(float(-58 - 45 * u + (28 - 6 * std::fabs(std::sin(t * 3))) * std::exp(-k * k) + 16 * std::exp(-m * m) + 2 * std::sin(i * 0.9 + t * 7)));
      }
      if (("," + eqPre + ",").find("," + s.id + ",") != std::string::npos) { s.pre = s.post; for (float& v : s.pre) v += 5; }
      s.moves = {0, float(-3 * std::fabs(std::sin(t * 3)))};
      out.push_back(std::move(s));
    }
    return true;
  }
  bool measured(std::vector<DeviceMeasure>& out) override {  // made up: a bass and a tone that breathe, a reading every 100 ms
    out.clear();
    if (!gSimMeters || !fPlaying || measuring.empty()) return false;
    const double t = fLast * 60.0 / fBpm;
    if (t < fReadAt || t - fReadAt > 1) fReadAt = t - 0.1;
    std::vector<LoudReading> rs;
    for (; fReadAt + 0.1 <= t; fReadAt += 0.1) {
      LoudReading r;
      const double w = fReadAt;
      r.M = float(-9.5 + 2 * std::sin(w * 2.6)); r.S = float(-10 + std::sin(w * 0.7)); r.I = -10.2f; r.lra = 4.8f;
      r.tpL = -0.6f; r.tpR = -0.8f;
      r.pkL = r.btL = float(-3 + 2 * std::sin(w * 9)); r.pkR = r.btR = float(-3.6 + 2 * std::sin(w * 8));
      r.corr = float(0.55 + 0.3 * std::sin(w)); r.msL = r.msR = 0.05f;
      for (int i = 0; i < 10; ++i) { const float a = float(0.75 * std::exp(-4 * std::fmod((w + i * 0.01) * fBpm / 60, 1.0)) + 0.1); r.wave.push_back(-a); r.wave.push_back(a * 0.94f); }
      for (int i = 0; i < 96; ++i) { r.dots.push_back(float(0.6 * std::sin(i * 0.31 + w))); r.dots.push_back(float(0.6 * std::sin(i * 0.31 + w + 0.7))); }
      rs.push_back(std::move(r));
    }
    for (const MeasureAsk& a : measuring) {
      DeviceMeasure m;
      m.id = a.id; m.lo = a.lo; m.hi = a.hi; m.readings = rs; m.sound = a.fft || a.bands || a.dots || a.pitch;
      if (a.fft)
        for (int i = 0; i < a.points; ++i) {
          const double o = std::log2(a.lo * std::pow(a.hi / a.lo, i / double(a.points - 1)) / 55), k = o / 0.35, q = (o - 3) / 1.4;
          m.db.push_back(float(-62 - 5 * o + (48 - 8 * std::fabs(std::sin(t * 3))) * std::exp(-k * k) + 14 * std::exp(-q * q) + 1.5 * std::sin(i * 0.9 + t * 7)));
        }
      if (a.bands) for (int b = 0; b < 4; ++b) { m.mid[b] = 1; m.side[b] = 0.04f + 0.14f * b; }
      if (a.dots) m.dots = rs.empty() ? std::vector<float>{0.3f, 0.2f, -0.4f, -0.1f} : rs.back().dots;
      if (a.pitch) { m.hz = 110 * std::pow(2, 0.07 * std::sin(t * 1.3) / 12); m.clear = 0.97; }
      out.push_back(std::move(m));
    }
    return true;
  }
  double fReadAt = -1;
  void reductions(std::unordered_map<std::string, float>& out) override {  // every watched effect breathes between 1 and 11 dB
    out.clear();
    if (!gSimMeters || !fPlaying) return;
    for (auto& [id, type] : fWatch) if (reducesGain(type)) out[id] = float(6 + 5 * std::sin(fLast * 60.0 / fBpm * 2.1 + (double)id.size()));
  }
  void signs(std::unordered_map<std::string, Live>& out) override {  // and its sign breathes with it; a Pro EQ's second band moves
    out.clear();
    if (!gSimMeters || !fPlaying) return;
    for (auto& [id, type] : fWatch) {
      const float w = float(0.5 + 0.5 * std::sin(fLast * 60.0 / fBpm * 2.1 + (double)id.size()));  // 0..1
      Live l;
      if (reducesGain(type)) { const float d = 1 + 10 * w; l.amount = std::sqrt(d / 24); }
      else if (type == "eq") { l.moves = {0, -6 * w}; l.amount = signAmount(type, l.moves.data(), (int)l.moves.size()); }
      else l.amount = 0.15f + 0.7f * w;
      out[id] = std::move(l);
    }
  }
  void poll() override {
    if (fDone) { auto d = std::move(fDone); fDone = nullptr; d(true, "test clock"); }
    auto q = std::move(fLater);
    fLater.clear();
    for (auto& f : q) f();
  }
  void bounce(const BounceJob& j, const std::string&, std::function<void(bool, std::string)> done) override {
    if (j.background && fPlaying) { fLater.push_back([=] { done(false, "\"ok\":false,\"playing\":true"); }); return; }
    fPlaying = false;
    const double secs = (fMap.on() ? fMap.span(j.from, j.to) : (j.to - j.from) * 60.0 / fBpm) + j.tail;
    bool ok = j.to > j.from && toneWav(j.out, secs, j.rate);
    for (auto& x : j.more) ok = ok && toneWav(x.out, secs, j.rate);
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
      auto fft = std::make_shared<const al::mm::Plan>(r.rate);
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
  void send(const std::string& line, std::function<void(const std::string&)> done) override {
    const bool early = line.find("\"cmd\":\"early\"") != std::string::npos;
    if (!early && line.find("\"cmd\":\"difference\"") == std::string::npos) { Engine::send(line, std::move(done)); return; }
    if (gSimLines) gSimLines(line);
    std::string takes;
    if (early && line.find("\"keep\"") != std::string::npos) {  // one take for the first track, as the engine answers
      auto part = [&](const char* k) { const size_t a = line.find(k); if (a == std::string::npos) return std::string(); const size_t b = a + std::strlen(k); return line.substr(b, line.find_first_of("\\\"", b) - b); };
      const std::string path = part("\"dir\":\"") + "/kept.wav";
      toneWav(path, 3, 48000);
      takes = ",\"takes\":[{\"id\":\"" + part("\\\"id\\\":\\\"") + "\",\"path\":\"" + jsonPath(path) + "\",\"frames\":144000,\"rate\":48000}]";
    }
    if (done) fLater.push_back([done, takes] { done("{\"ok\":true" + takes + "}"); });
  }
  void recordStart(const std::string& tracks, const std::string& dir, std::function<void(bool, std::string)> done) override {
    fRecTracks = tracks;
    fRecDir = dir;
    fRecBeat = fPlaying ? fLast : -1;  // else where play starts
    fRecTick = fPlaying && fLiveCfg.on ? fLive.tick : -1;
    fRecording = true;
    fLater.push_back([done] { done(true, "\"ok\":true"); });
  }
  void recordNow(std::function<void(bool, std::string)> done) override {
    if (!fRecording) { done(false, "not recording"); return; }
    fLater.push_back([done, takes = simTakes()] { done(true, "\"ok\":true,\"takes\":[" + takes + "]"); });
  }
  void recordStop(std::function<void(bool, std::string)> done) override {
    if (!fRecording) { done(false, "not recording"); return; }
    fLater.push_back([done, takes = simTakes()] { done(true, "\"ok\":true,\"takes\":[" + takes + "]"); });
    fRecording = false;
  }
  std::string simTakes() {
    // one take per track id in the list, one second of tone each; in Live as long as it was, its level rises by 0.001 a second
    std::string takes;
    size_t at = 0;
    int k = 0;
    const bool live = fLiveCfg.on && fRecTick >= 0;
    const double pre0 = gSimEarly, secs = live ? (double)(fLive.tick - fRecTick) / kFpb * 60 / fBpm : gSimTake;
    while ((at = fRecTracks.find("\"id\":\"", at)) != std::string::npos) {
      at += 6;
      size_t e = fRecTracks.find('"', at);
      std::string id = fRecTracks.substr(at, e - at), path = fRecDir + "/take-" + std::to_string(k++) + ".wav";
      const double pre = !live && pre0 > 0 && fRecTracks.find("\"early\":true") != std::string::npos ? pre0 : 0;
      if (live) toneWav(path, secs, 48000, true); else toneWav(path, secs + pre, 48000);
      char b[64];
      std::snprintf(b, sizeof b, "%.6f", std::max(0.0, fRecBeat));
      takes += std::string(takes.empty() ? "" : ",") + "{\"id\":\"" + id + "\",\"path\":\"" + jsonPath(path) + "\",\"beat\":" + b + ",\"frames\":" + std::to_string((int)((secs + pre) * 48000)) + ",\"pre\":" + std::to_string((int)(pre * 48000)) + ",\"rate\":48000}";
    }
    return takes;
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
  long long fRecTick = -1;
  bool fRecording = false;
  bool fPlaying = false, fLoop = false;
  int fPass = 0;
  double fFrom = 0, fT0 = -1, fBpm = 120, fA = 0, fB = 16, fLast = 0;
  std::vector<std::string> fIds;
  uint64_t fTick = 0;
  long long fPcmAt = 0;  // the sample the made-up master sound goes on from
};
}  // namespace

std::unique_ptr<Engine> makeSimEngine() { return std::make_unique<SimEngine>(); }
void setSimMeters(bool on) { gSimMeters = on; }
void setSimMaster(std::function<void(double, Meter&)> f) { gSimMaster = std::move(f); }
void setSimNext(const std::string& how) { gSimNext = how; }
void setSimTakeSeconds(double s) { gSimTake = s; }
void setSimEarly(double s, std::function<void(const std::string&)> lines) { gSimEarly = s; gSimLines = std::move(lines); }
void setSimMeasure(std::function<void(const std::string&, double, al::mm::Result&)> f) { gSimMeasure = std::move(f); }
void setEngineFactory(EngineFactory f) { gFactory = f; }
std::unique_ptr<Engine> makeEngine() { return gFactory ? gFactory() : makeSimEngine(); }

void Engine::askLatencies() {
  const int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  if (latAsked && now - latAsked < 500000000) return;
  latAsked = now;
  send("{\"cmd\":\"lat\"}", [this](const std::string& a) {
    fm::Value j;
    std::string e;
    if (!fm::json::read(a, j, e) || !j.get("ok").boolean()) return;
    Latencies l;
    l.rate = j.get("rate").num();
    const fm::Value ts = j.get("tracks");
    for (size_t i = 0; i < ts.size(); ++i) {
      const fm::Value t = ts.at(i), fx = t.get("fx");
      Latencies::Track& x = l.tracks[std::string(t.get("id").str())];
      x.inst = (int)t.get("inst").num();
      x.all = (int)t.get("all").num();
      x.low = t.get("low").boolean();
      for (size_t k = 0; k < fx.size(); ++k) x.fx.push_back((int)fx.at(k).num());
    }
    latencies = std::move(l);
  });
}

std::string Engine::delayText(int frames, double rate) {
  if (frames <= 0 || rate <= 0) return "No delay";
  const double ms = frames / rate * 1000;
  char s[64];
  std::snprintf(s, sizeof s, ms < 9.95 ? "%.1f ms delay (%d sample%s)" : "%.0f ms delay (%d sample%s)", ms, frames, frames == 1 ? "" : "s");
  return s;
}

std::string Engine::delayOf(const std::string& track, int fx) const {
  auto it = latencies.tracks.find(track);
  if (it == latencies.tracks.end() || fx >= (int)it->second.fx.size()) return "";
  const int f = fx < 0 ? it->second.inst : it->second.fx[(size_t)fx];
  return f < 0 ? "" : delayText(f, latencies.rate);
}

std::string Engine::delayOfAll(const std::string& track) const {
  auto it = latencies.tracks.find(track);
  return it == latencies.tracks.end() ? "" : delayText(it->second.all, latencies.rate);
}

}  // namespace fn::song
