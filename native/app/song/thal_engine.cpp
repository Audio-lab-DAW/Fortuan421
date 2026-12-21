// Fortuan Native (task NUI stage 6): 421Thalamus linked in-process (libthalamus, native/engine/thalamus/thalamus.h).
// One engine per process. Its lines (answers, meters) arrive on the engine's writer thread and are kept for the UI;
// a song loads on a worker thread (scene file in the work folder, then thal::loadProject), so the UI never waits.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <condition_variable>
#include <mutex>
#include <unordered_map>
#include <thread>
#include <unordered_map>

#include "song/engine.h"
#include "thalamus.h"

namespace fn::song {
namespace {

// "...\"key\":[" -> the position after '[' (npos when missing)
size_t arrayAt(const std::string& l, const char* key) {
  size_t i = l.find(key);
  return i == std::string::npos ? i : i + std::strlen(key);
}

class ThalEngine : public Engine {
 public:
  ThalEngine() {
    thal::setSink([this](const std::string& l) { line(l); }, [] {});
    thal::init("Fortuan Native");
    thal::start();
  }
  ~ThalEngine() override {
    if (fWorker.joinable()) fWorker.join();
    thal::stop(true);
    thal::command("{\"cmd\":\"quit\"}");
    thal::shutdown();
  }
  std::string name() const override { return "421Thalamus"; }
  bool hasSound() const override { return true; }

  void load(const std::string& scene, const std::string& dir, std::function<void(bool, std::string)> done) override {
    if (fWorker.joinable()) fWorker.join();
    fLoading = true;
    fWorker = std::thread([this, scene, dir, done = std::move(done)] {
      std::string path = dir + "/scene.json", res;
      bool ok = false;
      { std::ofstream f(path, std::ios::binary); f << scene; }
      if (!fOpen) {
        std::string o = thal::openOutput("");
        fOpen = o.rfind("\"ok\":true", 0) == 0;
        if (!fOpen) res = "the sound output did not open: " + o;
      }
      if (fOpen) {
        res = thal::loadProject(path);
        ok = res.rfind("\"ok\":true", 0) == 0;
        thal::command("{\"cmd\":\"meters\",\"on\":true}");
      }
      std::lock_guard<std::mutex> g(fM);
      fDone = [done, ok, res] { done(ok, res); };
      fLoading = false;
    });
  }
  bool loading() const override { return fLoading; }
  bool launch(const std::string& track, const std::string& node, double at) override {
    auto esc = [](const std::string& in) { std::string o; for (char ch : in) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; } return o; };
    char a[48];
    std::snprintf(a, sizeof a, "%.6f", at);
    return thal::command("{\"cmd\":\"clips\",\"n\":\"" + esc(track) + "\",\"node\":\"" + esc(node) + "\",\"at\":" + a + "}");
  }
  void setAuto(const std::string& list) override {
    std::string q = "{\"cmd\":\"auto\",\"list\":\"";
    for (char ch : list) { if (ch == '"' || ch == '\\') q += '\\'; q += ch; }
    thal::command(q + "\"}");
  }
  void play(double beat) override { thal::play(std::max(0.0, beat)); fLastHeard = -1; }
  void stop() override { thal::stop(); }
  void setLoop(bool on, double a, double b) override { thal::loop(on && b > a, a, b); }
  bool playing() const override { return thal::position().playing; }
  double beat(double now) override {
    thal::Position p = thal::position();
    if (p.framesPerBeat <= 0) return 0;
    if (p.rate > 0) fBpm = p.rate * 60.0 / p.framesPerBeat;
    long long f = p.heardFrame >= 0 ? p.heardFrame : p.frame;
    if (!p.playing) { fLastHeard = -1; return fStopBeat = f / p.framesPerBeat; }
    // the heard frame moves once per device buffer: between moves, go on at the device's pace (at most 60 ms)
    if (f != fLastHeard) { fLastHeard = f; fAt = now; }
    double ahead = std::min(0.06, std::max(0.0, now - fAt)) * (p.rate > 0 ? p.rate : 48000);
    return (f + ahead) / p.framesPerBeat;
  }
  double bpm() const override { return fBpm; }
  bool meters(std::vector<std::pair<std::string, Meter>>& out) override {
    std::lock_guard<std::mutex> g(fM);
    if (!fNew) return false;
    fNew = false;
    out.clear();
    for (size_t i = 0; i < fIds.size() && 5 * i + 4 < fT.size(); ++i) {
      Meter m;
      m.l = fT[5 * i];
      m.r = fT[5 * i + 1];
      m.corr = fT[5 * i + 4];
      auto sc = fScope.find((int)i);
      if (sc != fScope.end()) m.scope = sc->second;
      out.push_back({fIds[i], std::move(m)});
    }
    if (fM5.size() >= 5) {
      Meter m; m.l = fM5[0]; m.r = fM5[1]; m.corr = fM5[4];
      if (fM5.size() >= 9) { m.tp = std::max(fM5[5], fM5[6]); m.lufsM = fM5[7]; m.lufsS = fM5[8]; }
      out.push_back({"@master", m});
    }
    return true;
  }
  void params(const std::string& list) override {
    ++paramsSent;
    std::string q;  // the list goes as a JSON string (commands are flat objects)
    for (char ch : list) { if (ch == '"' || ch == '\\') q += '\\'; q += ch; }
    thal::command("{\"cmd\":\"params\",\"seq\":" + std::to_string(++fSeq) + ",\"list\":\"" + q + "\"}");
  }
  void scopes(bool on) override {
    if (on == scopesOn) return;
    scopesOn = on;
    thal::command(std::string("{\"cmd\":\"meters\",\"on\":true,\"scopes\":") + (on ? "true" : "false") + "}");
  }
  std::string statusJson() override { return "{" + thal::status() + "}"; }
  void poll() override {
    std::function<void()> d;
    { std::lock_guard<std::mutex> g(fM); d = std::move(fDone); fDone = nullptr; }
    if (d) d();
  }

 private:
  std::string runJob(const std::string& job) override {
    if (job.size() < 2 || job[0] != '{') return "";
    std::string req = std::to_string(4210000000LL + ++fJobN);  // numbers the app's own lines never use
    thal::command("{\"req\":" + req + "," + job.substr(1));
    std::unique_lock<std::mutex> lk(fJobM);
    fJobCv.wait_for(lk, std::chrono::minutes(10), [&] { return fJobs.count(req) > 0; });
    std::string r = fJobs[req];
    fJobs.erase(req);
    return r;
  }

  void line(const std::string& l) {
    size_t q = l.find("\"req\":421");
    if (q != std::string::npos && q < 64) {  // a job's answer
      size_t a = q + 6, e = l.find_first_not_of("0123456789", a);
      std::lock_guard<std::mutex> g(fJobM);
      fJobs[l.substr(a, e - a)] = l;
      fJobCv.notify_all();
      return;
    }
    if (l.rfind("{\"ev\":\"meters\"", 0) != 0) return;
    std::vector<float> t;
    size_t i = arrayAt(l, "\"t\":[");
    if (i == std::string::npos) return;
    while (i < l.size() && l[i] != ']') {
      char* e = nullptr;
      t.push_back(std::strtof(l.c_str() + i, &e));
      i = size_t(e - l.c_str());
      if (i < l.size() && l[i] == ',') ++i;
      else if (i < l.size() && l[i] != ']') break;
    }
    std::vector<std::string> ids;
    size_t k = arrayAt(l, "\"ids\":[");
    if (k != std::string::npos) {
      while (k < l.size() && l[k] != ']') {
        if (l[k] == '"') { size_t e = l.find('"', k + 1); if (e == std::string::npos) break; ids.push_back(l.substr(k + 1, e - k - 1)); k = e + 1; }
        else ++k;
      }
    }
    std::vector<float> mv = numbers(l, "\"m\":[");
    // "ts":[[node index, scale, "base64 of 256 interleaved L R signed bytes"], ...] (only while scopes are on)
    std::unordered_map<int, std::vector<int8_t>> sc;
    size_t s = arrayAt(l, "\"ts\":[");
    while (s != std::string::npos && s < l.size() && l[s] == '[') {
      char* e = nullptr;
      int idx = (int)std::strtol(l.c_str() + s + 1, &e, 10);
      size_t q0 = l.find('"', size_t(e - l.c_str()));
      size_t q1 = q0 == std::string::npos ? q0 : l.find('"', q0 + 1);
      if (q1 == std::string::npos) break;
      sc[idx] = unbase64(l.substr(q0 + 1, q1 - q0 - 1));
      s = l.find(']', q1);
      if (s == std::string::npos) break;
      ++s;
      if (s < l.size() && l[s] == ',') ++s;
    }
    std::lock_guard<std::mutex> g(fM);
    fT.swap(t);
    fM5.swap(mv);
    fScope.swap(sc);
    if (k != std::string::npos) fIds.swap(ids);
    fNew = true;
  }
  static std::vector<float> numbers(const std::string& l, const char* key) {
    std::vector<float> o;
    size_t i = arrayAt(l, key);
    while (i != std::string::npos && i < l.size() && l[i] != ']') {
      char* e = nullptr;
      o.push_back(std::strtof(l.c_str() + i, &e));
      if (e == l.c_str() + i) break;
      i = size_t(e - l.c_str());
      if (i < l.size() && l[i] == ',') ++i;
    }
    return o;
  }
  static std::vector<int8_t> unbase64(const std::string& b) {
    std::vector<int8_t> o;
    unsigned v = 0;
    int n = 0;
    for (char ch : b) {
      int d = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= 'a' && ch <= 'z' ? ch - 'a' + 26 : ch >= '0' && ch <= '9' ? ch - '0' + 52 : ch == '+' ? 62 : ch == '/' ? 63 : -1;
      if (d < 0) continue;
      v = (v << 6) | (unsigned)d;
      n += 6;
      if (n >= 8) { n -= 8; o.push_back((int8_t)(uint8_t)((v >> n) & 0xff)); }
    }
    return o;
  }

  std::thread fWorker;
  std::atomic<bool> fLoading{false};
  bool fOpen = false;
  std::mutex fM;
  std::mutex fJobM;
  std::condition_variable fJobCv;
  std::unordered_map<std::string, std::string> fJobs;
  std::atomic<int> fJobN{0};
  std::function<void()> fDone;
  std::vector<float> fT, fM5;
  std::unordered_map<int, std::vector<int8_t>> fScope;
  uint64_t fSeq = 0;
  std::vector<std::string> fIds;
  bool fNew = false;
  long long fLastHeard = -1;
  double fAt = 0, fBpm = 120, fStopBeat = 0;
};

std::unique_ptr<Engine> makeThal() { return std::make_unique<ThalEngine>(); }
}  // namespace

// called by the window apps' main (FN_ENGINE builds)
void useThalamus() { setEngineFactory(&makeThal); }

}  // namespace fn::song
