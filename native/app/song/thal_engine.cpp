// Fortuan Native (task NUI stage 6): 421Thalamus linked in-process (libthalamus, native/engine/thalamus/thalamus.h).
// One engine per process. Its lines (answers, meters) arrive on the engine's writer thread and are kept for the UI;
// a song loads on a worker thread (scene file in the work folder, then thal::loadProject), so the UI never waits.
// Task NUI13 (plug-ins): the app's main thread is the plug-ins' UI thread (thal::attachWindows), and plug-in calls inside
// the engine wait for it. So the UI thread never calls into the engine's command lock itself: loads, transport and
// protocol lines all run in order on one engine thread (fJobs); answers and events come back through poll().
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <fstream>
#include <map>
#include <set>
#include <condition_variable>
#include <mutex>
#include <unordered_map>
#include <thread>
#include <unordered_map>

#include "song/engine.h"
#include "thalamus.h"
#include "../../common/coreaudio.h"  // micAccess

namespace fn::song {
namespace {
std::string gArgv0 = "Fortuan Native";

// "...\"key\":[" -> the position after '[' (npos when missing)
size_t arrayAt(const std::string& l, const char* key) {
  size_t i = l.find(key);
  return i == std::string::npos ? i : i + std::strlen(key);
}

class ThalEngine : public Engine {
 public:
  ThalEngine() {
    thal::setSink([this](const std::string& l) { line(l); }, [] {});
    thal::init(gArgv0.c_str());
    thal::attachWindows();  // UI thread (made by AppCore in main): plug-in windows open in the app
    thal::start();
    fThread = std::thread([this] { run(); });
  }
  ~ThalEngine() override {
    thal::command("{\"cmd\":\"bouncecancel\"}");  // a running export ends at once (stage 16)
    for (auto& t : fAsk) if (t.joinable()) t.join();
    post([] { thal::stop(true); });
    { std::lock_guard<std::mutex> g(fQM); fQuit = true; }
    fQC.notify_all();
    if (fThread.joinable()) fThread.join();
    thal::command("{\"cmd\":\"quit\"}");
    thal::shutdown();
  }
  std::string name() const override { return "421Thalamus"; }
  bool hasSound() const override { return true; }

  void load(const std::string& scene, const std::string& dir, std::function<void(bool, std::string)> done) override {
    fLoading = true;
    post([this, scene, dir, map = fMap, live = liveList(), done = std::move(done)] {
      std::string path = dir + "/scene.json", res;
      bool ok = false;
      { std::ofstream f(path, std::ios::binary); f << lineScene(scene, map); }
      if (!fOpen) {
        std::string o = openChosen();
        if (!fOpen) res = "the sound output did not open: " + o;
        else if (!fAhead) {
          // task SPB: look-ahead on, once, before the first song (switching it later would stop the sound for a moment).
          // FN_LOOKAHEAD_MS sets the depth for measurements, 0 = off.
          fAhead = true;
          const char* e = std::getenv("FN_LOOKAHEAD_MS");
          const int ms = e ? std::atoi(e) : 40;
          if (ms > 0) thal::command("{\"cmd\":\"twobuf\",\"on\":true,\"aheadMs\":" + std::to_string(ms) + ",\"live\":\"" + live + "\"}");
        }
      }
      if (fOpen) {
        res = thal::loadProject(path);
        ok = res.rfind("\"ok\":true", 0) == 0;
        thal::command("{\"cmd\":\"meters\",\"on\":true}");
      }
      std::lock_guard<std::mutex> g(fM);
      fUi.push_back([this, map, done, ok, res] {
        if (ok && map != fHeard) {  // task RST-A: other tempo changes: the same song beat is at another place on the line
          const bool pl = playing();
          const double b = pl ? fSongBeat : 0;
          fHeard = map;
          if (pl) { play(b); fJump = b; fJumpT = -1; }
        }
        done(ok, res);
      });
      fLoading = false;
    });
  }
  void setOutput(const std::string& uid, double rate, int buffer, std::function<void(bool, std::string)> done) override {
    outputUid = uid; outputRate = rate; outputBuffer = buffer;
    post([this, uid, rate, buffer, done = std::move(done)] {
      fUid = uid; fRate = rate; fBuffer = buffer;
      fCardError.clear();
      std::string o;
      if (fOpen) o = openChosen();  // else the first load opens it
      std::lock_guard<std::mutex> g(fM);
      if (done) fUi.push_back([done, ok = (!fOpen || o.rfind("\"ok\":true", 0) == 0) && fCardError.empty(), e = fCardError.empty() ? o : fCardError] { done(ok, ok ? "" : e); });
    });
  }
  bool loading() const override { return fLoading; }
  bool launch(const std::string& track, const std::string& node, double at) override {
    char a[48];
    std::snprintf(a, sizeof a, "%.6f", fMap.line(at));
    std::string q = "{\"cmd\":\"clips\",\"n\":\"" + esc(track) + "\",\"node\":\"" + esc(lineNode(node, fMap)) + "\",\"at\":" + a + "}";
    // through the engine thread (the UI thread never enters the engine lock, task NUI13). It refuses what it cannot swap while playing (a
    // track with slides, a first audio clip): then the whole scene has to be sent again
    send(q, [this](const std::string& a) { if (a.find("\"reload\":true") != std::string::npos) fWantsReload = true; });
    return true;
  }
  bool takeReload() override { return fWantsReload.exchange(false); }
  void setAuto(const std::string& list, const std::string& params) override {
    ++autosSent;
    std::string q = "{\"cmd\":\"auto\",\"list\":\"" + esc(lineAuto(list, fMap)) + "\"}", p;
    if (!params.empty()) p = "{\"cmd\":\"params\",\"seq\":" + std::to_string(++fSeq) + ",\"list\":\"" + esc(params) + "\"}";
    post([q, p] { thal::command(q); if (!p.empty()) thal::command(p); });  // in this order: a lane that is gone does not write over the knob
  }
  void autoBase(const std::string& j) override {
    if (j.size() < 2) return;
    post([q = "{\"cmd\":\"autobase\"," + j.substr(1)] { thal::command(q); });
  }
  void liveNote(const std::string& track, bool on, int p, float v) override {
    std::string id;
    for (char ch : track) if (ch != '"' && ch != '\\') id += ch;
    char b[64];
    std::snprintf(b, sizeof b, "\",\"p\":%d,\"v\":%.3f}", p, on ? v : 0.f);
    std::string cmd = std::string("{\"cmd\":\"live\",\"t\":\"") + (on ? "on" : "off") + "\",\"n\":\"" + id + b;
    post([cmd] { thal::command(cmd); });
  }
  // task NGP2: the preview voice (lock-free hand-over in the engine, never the command lock: straight from the UI thread)
  void playPreview(const std::vector<float>& L, const std::vector<float>& R, double rate, float gain) override { thal::previewPlay(L, R, rate, gain); }
  void stopPreviews() override { thal::previewStop(); }
  void syncOut(bool on, bool clock, bool mtc, double fps) override { thal::syncOut(on, clock, mtc, fps); }
  size_t syncDrain(std::vector<SyncMsg>& out) override {
    std::vector<thal::SyncEvent> ev;
    const size_t n = thal::syncDrain(ev);
    for (auto& e : ev) out.push_back({e.ns, std::move(e.bytes)});
    return n;
  }
  void play(double beat) override { post([beat = fMap.line(beat)] { thal::play(std::max(0.0, beat)); }); restartPass(); }
  void playIn(double beat, double inMs) override { lastCountInMs = inMs; post([beat = fMap.line(beat), inMs] { thal::play(std::max(0.0, beat), std::max(0.0, inMs)); }); restartPass(); }
  void stop() override { post([] { thal::stop(); }); }
  void hush() override { ++hushes; post([] { thal::stop(true); }); }
  void setLoop(bool on, double a, double b) override { fLoop = on && b > a; fLoopA = a; fLoopB = b; post([on = on && b > a, a = fMap.line(a), b = fMap.line(b)] { thal::loop(on && b > a, a, b); }); }
  void live(const std::string& id, const char* kind, int p, double v) override {
    std::string q;  // a track id is plain text (letters, digits, '-', '_'); quotes and backslashes are dropped
    for (char c : id) if (c != '"' && c != '\\') q += c;
    char b[64];
    std::snprintf(b, sizeof b, "\",\"p\":%d,\"v\":%.4f}", p, v);
    std::string cmd = std::string("{\"cmd\":\"live\",\"n\":\"") + q + "\",\"t\":\"" + kind + b;
    post([cmd] { thal::command(cmd); });
  }
  bool playing() const override { return thal::position().playing; }
  double beat(double now) override {
    thal::Position p = thal::position();
    if (p.framesPerBeat <= 0) return 0;
    if (p.rate > 0) fBpm = p.rate * 60.0 / p.framesPerBeat;
    long long f = p.heardFrame >= 0 ? p.heardFrame : p.frame;
    if (!p.playing) { fLastHeard = -1; return fSongBeat = fStopBeat = fHeard.unline(f / p.framesPerBeat); }
    // the heard frame moves once per device buffer: between moves, go on at the device's pace (at most 60 ms)
    countPass(p);
    if (f != fLastHeard) { fLastHeard = f; fAt = now; }
    double ahead = std::min(0.06, std::max(0.0, now - fAt)) * (p.rate > 0 ? p.rate : 48000);
    const double b = fHeard.unline((f + ahead) / p.framesPerBeat);
    if (fJump >= 0) {  // the tempo changes were swapped while playing: until the engine is at the new place, stay put
      if (fJumpT < 0) fJumpT = now;
      if (std::fabs(b - fJump) > 0.75 && now - fJumpT < 0.25) return fSongBeat = fJump;
      fJump = -1;
    }
    return fSongBeat = b;
  }
  double heardBeat(double age, int* pass) override {
    const long long now = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    countPass(thal::position());
    double b = thal::heardBeat(now - (long long)(std::max(0.0, age) * 1e9));
    int k = fPass;
    if (std::isfinite(b)) b = fHeard.unline(b);
    if (fLoop && k > 0 && b < fLoopA) { b += fLoopB - fLoopA; --k; }  // heard: still the end of the pass before
    if (pass) *pass = k;
    return b;
  }
  void refreshLatency() override { post([] { thal::latencyRefresh(); }); }
  double bpm() const override { return fBpm; }
  bool meters(std::vector<std::pair<std::string, Meter>>& out) override {
    std::deque<Line> q;
    std::vector<std::string> ids;
    {
      std::lock_guard<std::mutex> g(fM);
      if (fLines.empty()) return false;
      q.swap(fLines);
      ids = fIds;
    }
    out.clear();
    const Line& z = q.back();
    for (size_t i = 0; i < ids.size() && 5 * i + 4 < z.t.size(); ++i) {
      Meter m;
      m.corr = z.t[5 * i + 4];
      for (Line& ln : q) {
        if (5 * i + 1 >= ln.t.size()) continue;
        Meter::Col c{ln.t[5 * i], ln.t[5 * i + 1], {}};
        auto sc = ln.scope.find((int)i);
        if (sc != ln.scope.end()) c.scope = std::move(sc->second);
        m.l = std::max(m.l, c.l);
        m.r = std::max(m.r, c.r);
        m.cols.push_back(std::move(c));
      }
      if (!m.cols.empty()) m.scope = m.cols.back().scope;
      out.push_back({ids[i], std::move(m)});
    }
    if (z.m5.size() >= 5) {
      Meter m; m.corr = z.m5[4];
      for (const Line& ln : q)
        if (ln.m5.size() >= 2) { m.l = std::max(m.l, ln.m5[0]); m.r = std::max(m.r, ln.m5[1]); m.cols.push_back({ln.m5[0], ln.m5[1], {}}); }
      if (z.m5.size() >= 9) { m.tp = std::max(z.m5[5], z.m5[6]); m.lufsM = z.m5[7]; m.lufsS = z.m5[8]; }
      if (z.li.size() >= 3) { m.lufsI = z.li[0]; m.lra = z.li[1]; m.tpMax = z.li[2]; }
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
  void loudnessReset() override { thal::command("{\"cmd\":\"meters\",\"reset\":true}"); }
  void showSpectra(const std::vector<std::string>& ids) override {
    std::string l;
    for (const std::string& id : ids) l += (l.empty() ? "trk:" : ",trk:") + esc(id);
    { std::lock_guard<std::mutex> g(fM);
      spectraShown = ids;
      for (auto it = fSpec.begin(); it != fSpec.end();) it = std::count(ids.begin(), ids.end(), it->first) ? std::next(it) : fSpec.erase(it); }
    post([l] { thal::command("{\"cmd\":\"eqspec\",\"ids\":\"" + l + "\"}"); });
  }
  Spectrum spectrum(const std::string& id) override {
    std::lock_guard<std::mutex> g(fM);
    auto it = fSpec.find(id);
    return it == fSpec.end() ? Spectrum{} : it->second;
  }
  std::string statusJson() override { return "{" + thal::status() + "}"; }
  double engineLoad() override {
    const thal::Load l = thal::load(), p = fLoadWas;
    fLoadWas = l;
    if (l.rate <= 0 || l.frames < p.frames || l.renderNs < p.renderNs) return -1;  // the output opened again
    auto pct = [&](uint64_t ns, uint64_t frames) { return frames ? (double)ns / 1e7 / ((double)frames / l.rate) : -1.0; };
    return std::max(pct(l.renderNs - p.renderNs, l.frames - p.frames), pct(l.aheadNs - p.aheadNs, l.aheadFrames - p.aheadFrames));
  }
  long long dropouts() override { return (long long)thal::load().overloads; }
  void poll() override {
    std::deque<std::function<void()>> ui;
    { std::lock_guard<std::mutex> g(fM); ui.swap(fUi); }
    for (auto& f : ui) f();
  }
  // task NUI13: a protocol line with its own "req" number; the answer line comes back with it (writer thread -> fUi)
  void send(const std::string& l, std::function<void(const std::string&)> done) override {
    size_t b = l.find('{');
    if (b == std::string::npos) { if (done) done("{\"ok\":false,\"error\":\"not a JSON object\"}"); return; }
    long long req;
    if (done && fHeard.on() && l.find("\"cmd\":\"retro\"") != std::string::npos)  // a kept part of the sound buffer: its place in song beats
      done = [map = fHeard, done](const std::string& a) { done(unlineTakes(a, map)); };
    { std::lock_guard<std::mutex> g(fM); req = ++fReq; if (done) fWait[req] = std::move(done); }
    std::string line = l.substr(0, b + 1) + "\"req\":" + std::to_string(req) + "," + l.substr(b + 1);
    post([line] { thal::command(line); });
  }
  bool pluginWindows() const override {
#if defined(__APPLE__) || defined(_WIN32)
    return true;
#else
    return false;
#endif
  }
  void setPluginsOff(bool off) override { thal::pluginsOff(off); }

  // ---- export and recording (stage 16). An export holds the engine for its length, so these lines run on their own
  // worker threads (not the engine thread, which keeps answering); answers come back by "req" through poll().
  void ask(const std::string& cmd, std::function<void(bool, std::string)> done) {
    long long req;
    {
      std::lock_guard<std::mutex> g(fM);
      req = ++fReq;
      fWait[req] = [done = std::move(done)](const std::string& l) {
        // {"re":"...","req":N,<body>} -> ok, body
        size_t i = l.find("\"req\":");
        std::string body;
        if (i != std::string::npos) {
          size_t c = l.find(',', i);
          if (c != std::string::npos) body = l.substr(c + 1);
        }
        if (!body.empty() && body.back() == '}') body.pop_back();
        done(body.find("\"ok\":true") != std::string::npos, body);
      };
    }
    std::string line = cmd.substr(0, cmd.size() - 1) + ",\"req\":" + std::to_string(req) + "}";
    std::set<std::thread::id> fin;
    { std::lock_guard<std::mutex> g(fM); fin.swap(fAskDone); }
    for (size_t i = 0; i < fAsk.size();) {  // finished workers are joined as new ones start (a handful at most)
      if (fin.count(fAsk[i].get_id())) { fin.erase(fAsk[i].get_id()); fAsk[i].join(); fAsk.erase(fAsk.begin() + (long)i); }
      else ++i;
    }
    { std::lock_guard<std::mutex> g(fM); fAskDone.insert(fin.begin(), fin.end()); }  // the ones not ours to join yet stay
    fAsk.emplace_back([this, line] {
      thal::command(line);
      std::lock_guard<std::mutex> g(fM);
      fAskDone.insert(std::this_thread::get_id());
    });
  }
  static std::string esc(const std::string& in) {
    std::string o;
    for (char ch : in) { if (ch == '"' || ch == '\\') o += '\\'; o += ch; }
    return o;
  }
  static std::string num(double v) { char b[48]; std::snprintf(b, sizeof b, "%.9g", v); return b; }
  void bounce(const BounceJob& j, const std::string& dir, std::function<void(bool, std::string)> done) override {
    std::string scene = dir + "/export-scene.json";
    { std::ofstream f(scene, std::ios::binary); f << lineScene(j.scene, fMap); }
    fProgress = 0;
    ask("{\"cmd\":\"bounce\",\"scene\":\"" + esc(scene) + "\",\"out\":\"" + esc(j.out) + "\",\"from\":" + num(fMap.line(j.from)) + ",\"to\":" +
            num(fMap.line(j.to)) + ",\"tail\":" + num(j.tail) + ",\"rate\":" + num(j.rate) +
            (j.autoList.empty() ? std::string() : ",\"auto\":\"" + esc(lineAuto(j.autoList, fMap)) + "\"") + "}",
        std::move(done));
  }
  double bounceProgress() const override { return fProgress; }
  void cancelBounce() override {
    fAsk.emplace_back([this] {
      thal::command("{\"cmd\":\"bouncecancel\"}");
      std::lock_guard<std::mutex> g(fM);
      fAskDone.insert(std::this_thread::get_id());
    });
  }
  int microphone(bool ask) override { return al::micAccess(ask); }
  void recordStart(const std::string& tracks, const std::string& dir, std::function<void(bool, std::string)> done) override {
    if (recordInput != "computer") {
      const int mic = al::micAccess(true);
      if (mic <= 0) { done(false, std::string("\"ok\":false,\"error\":\"") + (mic < 0 ? "microphone refused" : "microphone asked") + "\""); return; }
    }
    ask("{\"cmd\":\"record\",\"tracks\":\"" + esc(tracks) + "\",\"dir\":\"" + esc(dir) + "\"" +
        (recordInput.empty() ? std::string() : ",\"uid\":\"" + esc(recordInput) + "\"") + "}", std::move(done));
  }
  void recordStop(std::function<void(bool, std::string)> done) override { 
    ask("{\"cmd\":\"record\",\"off\":true}", [map = fHeard, done = std::move(done)](bool ok, std::string body) { done(ok, unlineTakes(body, map)); });
  }

 private:
  // engine thread: the chosen card, else the default (fCardError says why)
  std::string openChosen() {
    std::string o = thal::openOutput(fUid, fRate, fBuffer);
    fOpen = o.rfind("\"ok\":true", 0) == 0;
    if (!fOpen && !fUid.empty()) {
      fCardError = o;
      o = thal::openOutput("", 0, 0);
      fOpen = o.rfind("\"ok\":true", 0) == 0;
    }
    return o;
  }
  void sendLiveTracks() override {
    post([live = liveList()] { thal::command("{\"cmd\":\"twobuf\",\"live\":\"" + live + "\"}"); });
  }
  // the live tracks as the engine wants them: a JSON list inside a JSON string
  std::string liveList() const {
    std::string l = "[";
    for (const std::string& id : liveIds) l += (l.size() > 1 ? ",\"" : "\"") + esc(id) + "\"";
    return esc(l + "]");
  }
  bool fAhead = false;  // engine thread: look-ahead was set
  thal::Load fLoadWas;
  std::string fUid, fCardError;
  double fRate = 0;
  int fBuffer = 0;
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

  void post(std::function<void()> f) {
    { std::lock_guard<std::mutex> g(fQM); fQ.push_back(std::move(f)); }
    fQC.notify_one();
  }
  void run() {
    for (;;) {
      std::function<void()> f;
      {
        std::unique_lock<std::mutex> g(fQM);
        fQC.wait(g, [this] { return fQuit || !fQ.empty(); });
        if (fQ.empty()) return;
        f = std::move(fQ.front());
        fQ.pop_front();
      }
      f();
    }
  }
  void line(const std::string& l) {
    size_t jq = l.find("\"req\":421");
    size_t ja = jq + 6, je = jq == std::string::npos ? jq : l.find_first_not_of("0123456789", ja);
    if (jq != std::string::npos && jq < 64 && je != std::string::npos && je - ja >= 10) {  // a job's answer (send() numbers stay short)
      size_t a = ja, e = je;
      std::lock_guard<std::mutex> g(fJobM);
      fJobs[l.substr(a, e - a)] = l;
      fJobCv.notify_all();
      return;
    }
    if (l.rfind("{\"ev\":\"bounce\"", 0) == 0) {  // stage 16: export progress
      size_t i = l.find("\"done\":");
      if (i != std::string::npos) fProgress = std::atof(l.c_str() + i + 7);
      return;
    }
    if (l.rfind("{\"re\":", 0) == 0) {  // an answer: the one a send() waits for (by its req number)
      size_t q = l.find("\"req\":");
      if (q == std::string::npos) return;
      long long req = std::atoll(l.c_str() + q + 6);
      std::lock_guard<std::mutex> g(fM);
      auto it = fWait.find(req);
      if (it == fWait.end()) return;
      auto d = std::move(it->second);
      fWait.erase(it);
      fUi.push_back([d, l] { d(l); });
      return;
    }
    if (l.rfind("{\"ev\":\"editor\"", 0) == 0 || l.rfind("{\"ev\":\"plug", 0) == 0) {
      std::lock_guard<std::mutex> g(fM);
      fUi.push_back([this, l] { if (onEvent) onEvent(l); });
      return;
    }
    if (l.rfind("{\"ev\":\"vx", 0) == 0) {
      const auto at = std::chrono::steady_clock::now();
      std::lock_guard<std::mutex> g(fM);
      fUi.push_back([this, l, at] { if (onVoice) onVoice(l, std::chrono::duration<double>(std::chrono::steady_clock::now() - at).count()); });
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
    // "eqs":{"trk:<track id>":["base64 of 200 bytes"], ...} (task RST-A, only while a spectrum shows)
    std::vector<std::pair<std::string, std::vector<uint8_t>>> spec;
    for (size_t e = l.find("\"eqs\":{"); e != std::string::npos;) {
      e = l.find("\"trk:", e);
      if (e == std::string::npos) break;
      const size_t e1 = l.find('"', e + 5), b0 = e1 == std::string::npos ? e1 : l.find('"', e1 + 1), b1 = b0 == std::string::npos ? b0 : l.find('"', b0 + 1);
      if (b1 == std::string::npos) break;
      std::vector<int8_t> v = unbase64(l.substr(b0 + 1, b1 - b0 - 1));
      spec.emplace_back(l.substr(e + 5, e1 - e - 5), std::vector<uint8_t>(v.begin(), v.end()));
      e = b1 + 1;
    }
    std::lock_guard<std::mutex> g(fM);
    for (auto& [id, v] : spec) {
      if (std::find(spectraShown.begin(), spectraShown.end(), id) == spectraShown.end()) continue;
      Spectrum& s = fSpec[id];
      s.pts = std::move(v);
      ++s.seq;
    }
    if (k != std::string::npos && ids != fIds) { fIds.swap(ids); fLines.clear(); }  // new track list: older lines index the old one
    fLines.push_back({std::move(t), std::move(mv), std::move(sc), numbers(l, "\"li\":[")});
    while (fLines.size() > 32) fLines.pop_front();  // the UI has not looked for half a second: keep the newest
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

  std::thread fThread;  // the engine thread: every call into the engine's command lock runs here, in order
  std::mutex fQM;
  std::condition_variable fQC;
  std::deque<std::function<void()>> fQ;
  bool fQuit = false;
  std::vector<std::thread> fAsk;  // stage 16: export / record lines
  std::set<std::thread::id> fAskDone;
  std::atomic<double> fProgress{0};
  std::atomic<bool> fLoading{false};
  std::atomic<bool> fWantsReload{false};
  bool fOpen = false;
  std::mutex fM;
  std::deque<std::function<void()>> fUi;  // to run on the UI thread at the next poll()
  std::map<long long, std::function<void(const std::string&)>> fWait;
  long long fReq = 0;
  std::mutex fJobM;
  std::condition_variable fJobCv;
  std::unordered_map<std::string, std::string> fJobs;
  std::atomic<int> fJobN{0};
  struct Line { std::vector<float> t, m5; std::unordered_map<int, std::vector<int8_t>> scope; std::vector<float> li; };
  std::deque<Line> fLines;  // meter lines since the UI last looked (task NPF: every one becomes a scrolling column)
  std::unordered_map<std::string, Spectrum> fSpec;  // task RST-A: the newest spectrum per shown track
  uint64_t fSeq = 0;
  std::vector<std::string> fIds;
  // the loop's passes since playback started: the engine's frame jumped back
  void countPass(const thal::Position& p) {
    if (!p.playing || p.heardFrame < 0) return;
    if (fPassF >= 0 && p.heardFrame < fPassF && fLoop) ++fPass;
    fPassF = p.heardFrame;
  }
  void restartPass() { fLastHeard = -1; fPassF = -1; fPass = 0; }
  long long fPassF = -1;
  int fPass = 0;
  bool fLoop = false;
  double fLoopA = 0, fLoopB = 0;
  long long fLastHeard = -1;
  double fAt = 0, fBpm = 120, fStopBeat = 0;
  TempoMap fHeard;       // the tempo changes of the song that sounds now (fMap: of the newest one)
  double fSongBeat = 0;  // the last beat given out
  double fJump = -1, fJumpT = -1;
};

std::unique_ptr<Engine> makeThal() { return std::make_unique<ThalEngine>(); }
}  // namespace

// called by the window apps' main (FN_ENGINE builds)
void useThalamus(const char* argv0) {
  if (argv0 && *argv0) gArgv0 = argv0;
  setEngineFactory(&makeThal);
}
bool pluginScannerChild(int argc, char** argv, int& code) { return thal::scannerChild(argc, argv, code); }

}  // namespace fn::song
