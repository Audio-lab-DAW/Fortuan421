// Fortuan Native (task NUI stage 6): 421Thalamus linked in-process (libthalamus, native/engine/thalamus/thalamus.h).
// One engine per process. Its lines (answers, meters) arrive on the engine's writer thread and are kept for the UI;
// a song loads on a worker thread (scene file in the work folder, then thal::loadProject), so the UI never waits.
// Task NUI13 (plug-ins): the app's main thread is the plug-ins' UI thread (thal::attachWindows), and plug-in calls inside
// the engine wait for it. So the UI thread never calls into the engine's command lock itself: loads, transport and
// protocol lines all run in order on one engine thread (fJobs); answers and events come back through poll().
#include <algorithm>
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
#include "json.h"
#include "thalamus.h"
#include "../mix/scene_doc.h"
#include "../../common/coreaudio.h"  // micAccess

namespace fn::song {
namespace {
std::string gArgv0 = "Fortuan Native";

// "...\"key\":[" -> the position after '[' (npos when missing)
size_t arrayAt(const std::string& l, const char* key, size_t from = 0) {
  size_t i = l.find(key, from);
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
    fm::Value v;
    std::string err;
    fm::json::read(scene, v, err);
    loadScene(v, dir, true, std::move(done));
  }
  void loadScene(const fm::Value& scene, const std::string& dir, bool fresh, std::function<void(bool, std::string)> done) override {
    fLoading = true;
    post([this, scene, dir, fresh, map = fMap, live = liveList(), done = std::move(done)] {
      std::string res;
      bool ok = false;
      const al::SceneDoc doc = docOf(scene, dir, map, fresh);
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
        res = thal::applyScene(doc, fresh);
        ok = res.rfind("\"ok\":true", 0) == 0;
        thal::command("{\"cmd\":\"meters\",\"on\":true}");
      }
      std::lock_guard<std::mutex> g(fM);
      toUi([this, map, done, ok, res] {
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
      if (done) toUi([done, ok = (!fOpen || o.rfind("\"ok\":true", 0) == 0) && fCardError.empty(), e = fCardError.empty() ? o : fCardError] { done(ok, ok ? "" : e); });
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
  void referencePlay(Samples L, Samples R, double rate, double at) override { Engine::referencePlay(L, R, rate, at); thal::referencePlay(L, R, rate, at); }
  void referenceLevel(bool on, float gain) override { Engine::referenceLevel(on, gain); thal::referenceLevel(on, gain); }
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
  void watchNotes(const std::string& track) override {
    thal::watchNotes(track);
    std::lock_guard<std::mutex> g(fM);
    fReportOf = track.empty() ? "" : "\"" + track + "\":[";
    fReport.clear();
  }
  bool playedReport(std::vector<float>& out) override {
    std::lock_guard<std::mutex> g(fM);
    if (fReport.empty()) return false;
    out.swap(fReport);
    fReport.clear();
    return true;
  }
  void playedNotes(std::vector<PlayedNote>& out) override {
    std::vector<thal::PlayedNote> n;
    thal::playedNotes(n);
    for (const auto& e : n) out.push_back({e.pitch, e.vel, e.seconds});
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
      m.rate = z.rate;
      for (Line& ln : q) {
        m.pcm.insert(m.pcm.end(), ln.pcm.begin(), ln.pcm.end());
        for (auto& [id, v] : ln.wa) {
          auto it = std::find_if(m.watched.begin(), m.watched.end(), [&](const auto& w) { return w.first == id; });
          if (it == m.watched.end()) m.watched.push_back({id, std::move(v)});
          else it->second.insert(it->second.end(), v.begin(), v.end());
        }
      }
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
    fPcmOn = on;
    thal::command(std::string("{\"cmd\":\"meters\",\"on\":true,\"scopes\":") + (on ? "true" : "false") + "}");
  }
  void showSpectra(const std::string& ids) override {
    spectrumIds = ids;
    thal::command("{\"cmd\":\"spectrum\",\"ids\":\"" + esc(ids) + "\"}");
  }
  bool spectra(std::vector<LiveSpectrum>& out) override {
    std::lock_guard<std::mutex> g(fM);
    out.clear();
    out.swap(fSpectra);
    return !out.empty();
  }
  void loudnessReset() override { thal::command("{\"cmd\":\"meters\",\"reset\":true}"); }
  void eqSpectrum(const std::string& ids, const std::string& pre) override {
    { std::lock_guard<std::mutex> g(fM); eqIds = ids; eqPre = pre; if (ids.empty()) fEqs.clear(); }
    ++eqAsked;
    askSpectra();
  }
  bool eqSpectra(std::vector<EqSpectrum>& out) override {
    std::lock_guard<std::mutex> g(fM);
    out.clear();
    out.swap(fEqs);
    return !out.empty();
  }
  // the engine keeps one list: the EQs that show and the tracks with a spectrum overlay go in it together
  void askSpectra() {
    std::string q;
    { std::lock_guard<std::mutex> g(fM);
      std::string l = esc(eqIds);
      for (const std::string& id : spectraShown) l += (l.empty() ? "trk:" : ",trk:") + esc(id);
      q = "{\"cmd\":\"eqspec\",\"ids\":\"" + l + "\",\"pre\":\"" + esc(eqPre) + "\"}"; }
    post([q] { thal::command(q); });  // never the engine lock on the UI thread
  }
  void showSpectra(const std::vector<std::string>& ids) override {
    { std::lock_guard<std::mutex> g(fM);
      spectraShown = ids;
      for (auto it = fSpec.begin(); it != fSpec.end();) it = std::count(ids.begin(), ids.end(), it->first) ? std::next(it) : fSpec.erase(it); }
    askSpectra();
  }
  Spectrum spectrum(const std::string& id) override {
    std::lock_guard<std::mutex> g(fM);
    auto it = fSpec.find(id);
    return it == fSpec.end() ? Spectrum{} : it->second;
  }
  void wantReports(const std::string& ids) override { std::lock_guard<std::mutex> g(fM); reportIds = ids; if (ids.empty()) fReports.clear(); }
  bool deviceReports(std::vector<DeviceReport>& out) override {
    std::lock_guard<std::mutex> g(fM);
    out.clear();
    out.swap(fReports);
    return !out.empty();
  }
  void watch(const std::vector<std::string>& ids) override {
    if (ids == watching) return;
    watching = ids;
    std::string q;
    for (auto& id : ids) { if (!q.empty()) q += ','; for (char c : id) if (c != '"' && c != '\\') q += c; }
    post([q] { thal::command("{\"cmd\":\"meters\",\"on\":true,\"watch\":\"" + q + "\"}"); });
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
  void whenReady(std::function<void()> ready) override { std::lock_guard<std::mutex> g(fM); fReady = std::move(ready); }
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
    // a file of its own: another open copy of the app may render from the same folder at the same time
    static const std::string own = std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
    static std::atomic<int> n{0};
    std::string scene = dir + "/export-scene-" + own + "-" + std::to_string(++n) + ".json";
    { std::ofstream f(scene, std::ios::binary); f << lineScene(j.scene, fMap); }
    if (!j.background) fProgress = 0;
    ask("{\"cmd\":\"bounce\",\"scene\":\"" + esc(scene) + "\",\"out\":\"" + esc(j.out) + "\",\"from\":" + num(fMap.line(j.from)) + ",\"to\":" +
            num(fMap.line(j.to)) + ",\"tail\":" + num(j.tail) + ",\"rate\":" + num(j.rate) +
            (j.autoList.empty() ? std::string() : ",\"auto\":\"" + esc(lineAuto(j.autoList, fMap)) + "\"") +
            (j.seed >= 0 ? ",\"seed\":" + std::to_string(j.seed) : std::string()) +
            (j.background ? ",\"bg\":true}" : "}"),
        [scene, done = std::move(done)](bool ok, std::string res) {
          std::remove(scene.c_str());
          done(ok, std::move(res));
        });
  }
  void watchDevice(const std::string& track, int fx, bool on, std::function<void(bool, double, double)> done) override {
    ask("{\"cmd\":\"devwatch\",\"n\":\"" + esc(track) + "\",\"i\":" + std::to_string(fx) + ",\"on\":" + (on ? "true}" : "false}"), [done](bool ok, std::string r) {
      auto num = [&](const char* k) { const size_t i = r.find(k); return i == std::string::npos ? 0.0 : std::atof(r.c_str() + i + std::strlen(k)); };
      if (done) done(ok, num("\"in\":"), num("\"out\":"));
    });
  }
  void measure(const BounceJob& j, const std::string& dir, std::function<void(bool, std::string)> done) override {
    std::string scene = dir + "/measure-scene.json";
    { std::ofstream f(scene, std::ios::binary); f << lineScene(j.scene, fMap); }
    fProgress = 0;
    ask("{\"cmd\":\"bounce\",\"bg\":true,\"scene\":\"" + esc(scene) + "\",\"measure\":\"" + esc(j.out) + "\",\"from\":" + num(fMap.line(j.from)) + ",\"to\":" +
            num(fMap.line(j.to)) + ",\"auto\":\"" + esc(lineAuto(j.autoList, fMap)) + "\"}",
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
  void hear(bool on, const std::string& uid, std::function<void(bool, std::string)> done) override {
    ask(on ? "{\"cmd\":\"hear\",\"on\":true" + (uid.empty() ? std::string() : ",\"uid\":\"" + esc(uid) + "\"") + "}" : std::string("{\"cmd\":\"hear\",\"on\":false}"),
        done ? std::move(done) : [](bool, std::string) {});
  }
  double hearTake(std::vector<float>& x, std::vector<HearBlock>& blocks) override {
    std::vector<thal::HearBlock> b;
    const double r = thal::hearTake(x, b);
    for (const auto& k : b) blocks.push_back({k.frames, k.beat});
    return r;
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

  // task W2-C: the scene as the engine reads it. A track that is the same as in the scene before keeps its object, so nothing is
  // converted, compared or made for it. Engine thread only.
  static al::JValue jOf(const fm::Value& v) {
    al::JValue o;
    if (v.isBool()) { o.t = al::JValue::Bool; o.b = v.boolean(); }
    else if (v.isNum() && std::isfinite(v.num())) { o.t = al::JValue::Number; o.n = v.num(); }
    else if (v.isStr()) { o.t = al::JValue::String; o.s = std::string(v.str()); }
    else if (v.isArr()) { o.t = al::JValue::Array; o.a.reserve(v.size()); for (size_t i = 0; i < v.size(); ++i) o.a.push_back(jOf(v.at(i))); }
    else if (v.isObj()) { o.t = al::JValue::Object; o.o.reserve(v.obj()->size()); for (uint32_t i = 0; i < v.obj()->size(); ++i) o.o.emplace_back(fm::keyText(v.obj()->keyAt(i)), jOf(v.obj()->valAt(i))); }
    else o.t = al::JValue::Null;
    return o;
  }
  al::SceneDoc docOf(const fm::Value& scene, const std::string& dir, const TempoMap& map, bool fresh) {
    if (fresh || map != fDocMap) fDocNodes.clear();
    fDocMap = map;
    al::SceneDoc d;
    d.dir = dir;
    const fm::Value N = scene.get("nodes");
    std::unordered_map<std::string, DocNode> now;
    for (size_t i = 0; i < N.size(); ++i) {
      const fm::Value n = N.at(i);
      const std::string id(n.get("id").str());
      auto was = fDocNodes.find(id);
      DocNode k = was != fDocNodes.end() && fm::equal(was->second.v, n) ? was->second
                                                                       : DocNode{n, std::make_shared<const al::JValue>(jOf(map.on() ? lineNodeValue(n, map) : n))};
      d.nodes.push_back(k.j);
      now[id] = std::move(k);
    }
    fDocNodes = std::move(now);
    fm::Value h = fm::objWithout(scene, fm::key("nodes"));
    if (map.on()) h = fm::objWith(h, fm::key("tmap"), tmapOf(map));
    d.head = std::make_shared<const al::JValue>(jOf(h));
    return d;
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
      toUi([d, l] { d(l); });
      return;
    }
    if (l.rfind("{\"ev\":\"editor\"", 0) == 0 || l.rfind("{\"ev\":\"plug", 0) == 0) {
      std::lock_guard<std::mutex> g(fM);
      toUi([this, l] { if (onEvent) onEvent(l); });
      return;
    }
    for (const char* k : {"devices", "default-output", "rate", "buffer", "volume", "roundtrip"})
      if (l.rfind(std::string("{\"ev\":\"") + k + "\"", 0) == 0) {
        std::lock_guard<std::mutex> g(fM);
        toUi([this, l] { if (onDevice) onDevice(l); });
        return;
      }
    if (l.rfind("{\"ev\":\"vx", 0) == 0) {
      const auto at = std::chrono::steady_clock::now();
      std::lock_guard<std::mutex> g(fM);
      fUi.push_back([this, l, at] { if (onVoice) onVoice(l, std::chrono::duration<double>(std::chrono::steady_clock::now() - at).count()); });
      return;
    }
    if (l.rfind("{\"ev\":\"meters\"", 0) != 0) return;
    readEqs(l);
    readReports(l);
    readSpectra(l);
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
    // task MWV: the master's samples and the watched tracks' (the Map's wave, spectrum and stereo picture)
    std::vector<int16_t> pcm;
    std::vector<std::pair<std::string, std::vector<int16_t>>> wa;
    double rate = 48000;
    if (fPcmOn) {
      size_t p = l.rfind(",\"s\":\"");
      if (p != std::string::npos) pcm = samples(l.substr(p + 6));
      if ((p = arrayAt(l, "\"sr\":")) != std::string::npos) rate = std::max(8000.0, std::atof(l.c_str() + p));
      p = arrayAt(l, ",\"wa\":[");
      while (p != std::string::npos && p + 1 < l.size() && l[p] == '[') {
        size_t a = l.find('"', p + 2), b = a == std::string::npos ? a : l.find('"', a + 1), e = b == std::string::npos ? b : l.find('"', b + 1);
        if (e == std::string::npos) break;
        wa.push_back({l.substr(p + 2, a - p - 2), samples(l.substr(b + 1, e - b - 1))});
        p = e + 2;
        if (p < l.size() && l[p] == ',') ++p;
      }
    }
    // "di":{"track":[reports since the last line, the numbers ...]}: read for the one track whose picture shows
    std::string of;
    { std::lock_guard<std::mutex> g(fM); of = fReportOf; }
    std::vector<float> rep;
    if (!of.empty())
      if (const size_t d = l.find("\"di\":{"); d != std::string::npos) rep = numbers(l.substr(d, l.find('}', d) - d + 1), of.c_str());
    std::lock_guard<std::mutex> g(fM);
    for (auto& [id, v] : spec) {
      if (std::find(spectraShown.begin(), spectraShown.end(), id) == spectraShown.end()) continue;
      Spectrum& s = fSpec[id];
      s.pts = std::move(v);
      ++s.seq;
    }
    if (rep.size() > 1 && of == fReportOf) fReport.assign(rep.begin() + 1, rep.end());
    if (k != std::string::npos && ids != fIds) { fIds.swap(ids); fLines.clear(); }  // new track list: older lines index the old one
    Line ln{std::move(t), std::move(mv), std::move(sc), numbers(l, "\"li\":[")};
    ln.pcm = std::move(pcm);
    ln.wa = std::move(wa);
    ln.rate = rate;
    fLines.push_back(std::move(ln));
    while (fLines.size() > 32) fLines.pop_front();  // the UI has not looked for half a second: keep the newest
  }
  // "sp":[["id","spectrum",scale,"frames",corr,mn,mx,mn,mx,mn,mx], ...] (only while the analyser is open)
  void readSpectra(const std::string& l) {
    size_t i = arrayAt(l, "\"sp\":[");
    std::vector<LiveSpectrum> got;
    auto text = [&](size_t& at) {
      size_t a = l.find('"', at), b = a == std::string::npos ? a : l.find('"', a + 1);
      if (b == std::string::npos) { at = b; return std::string(); }
      at = b + 1;
      return l.substr(a + 1, b - a - 1);
    };
    while (i != std::string::npos && i < l.size() && l[i] == '[') {
      LiveSpectrum s;
      s.id = text(i);
      if (i == std::string::npos) break;
      std::vector<int8_t> raw = unbase64(text(i));
      if (i == std::string::npos || raw.size() != 2 * LiveSpectrum::P) break;
      s.db.resize(LiveSpectrum::P);
      for (int k = 0; k < LiveSpectrum::P; ++k) s.db[(size_t)k] = float((int16_t)((uint8_t)raw[(size_t)(2 * k)] | (raw[(size_t)(2 * k + 1)] << 8))) / 256.f;
      s.scale = std::strtof(l.c_str() + i + 1, nullptr);
      s.frames = unbase64(text(i));
      if (i == std::string::npos) break;
      char* e = nullptr;
      const char* p = l.c_str() + i + 1;
      s.corr = std::strtof(p, &e);
      for (float& v : s.col) { if (*e != ',') break; v = std::strtof(e + 1, &e); }
      got.push_back(std::move(s));
      i = size_t(e - l.c_str());
      if (i >= l.size() || l[i] != ']') break;
      ++i;
      if (i < l.size() && l[i] == ',') ++i;
    }
    if (got.empty()) return;
    std::lock_guard<std::mutex> g(fM);
    for (auto& s : got) fSpectra.push_back(std::move(s));
    if (fSpectra.size() > 64) fSpectra.erase(fSpectra.begin(), fSpectra.end() - 64);
  }
  // "eqs":{"<fx id>":["<200 bytes after the EQ>"(,"<before it>")], ...} (dB = 12 - byte / 2), and from
  // "dr":{"<fx id>":[n, dB, dB, ...], ...} the moves of the same EQs' reacting bands
  void readEqs(const std::string& l) {
    const size_t at = l.find("\"eqs\":{");
    if (at == std::string::npos) return;
    const size_t dr = l.find("\"dr\":{");
    std::vector<EqSpectrum> got;
    size_t i = at + 7;
    while (i < l.size() && l[i] == '"') {
      const size_t e = l.find('"', i + 1);
      if (e == std::string::npos) break;
      EqSpectrum s;
      s.id = l.substr(i + 1, e - i - 1);
      i = l.find('[', e);
      if (i == std::string::npos) break;
      for (int k = 0; ++i < l.size() && l[i] == '"'; ++k) {
        const size_t z = l.find('"', i + 1);
        if (z == std::string::npos) return;
        for (int8_t b : unbase64(l.substr(i + 1, z - i - 1))) (k ? s.pre : s.post).push_back(12 - (uint8_t)b / 2.f);
        i = z + 1;
        if (i < l.size() && l[i] == ']') break;
      }
      if (dr != std::string::npos)
        if (const size_t d = l.find("\"" + s.id + "\":[", dr); d != std::string::npos) {
          s.moves = numbers(l, ("\"" + s.id + "\":[").c_str(), dr);
          if (!s.moves.empty()) s.moves.erase(s.moves.begin());  // how many reports it stands for
        }
      got.push_back(std::move(s));
      if (++i < l.size() && l[i] == ',') ++i;
    }
    std::lock_guard<std::mutex> g(fM);
    if (eqIds.empty()) return;
    for (auto& s : got) fEqs.push_back(std::move(s));
    if (fEqs.size() > 64) fEqs.erase(fEqs.begin(), fEqs.end() - 64);
  }
  // "dr":{"<fx id>":[n, v, v, ...], ...}: only the devices asked for
  void readReports(const std::string& l) {
    std::lock_guard<std::mutex> g(fM);
    if (reportIds.empty()) return;
    const size_t dr = l.find("\"dr\":{");
    if (dr == std::string::npos) return;
    for (size_t a = 0; a <= reportIds.size();) {
      const size_t b = std::min(reportIds.find(',', a), reportIds.size());
      const std::string id = reportIds.substr(a, b - a), key = "\"" + id + "\":[";
      a = b + 1;
      if (l.find(key, dr) == std::string::npos) continue;
      DeviceReport r{id, 1, numbers(l, key.c_str(), dr)};
      if (r.v.empty()) continue;
      r.count = (int)r.v[0];
      r.v.erase(r.v.begin());
      fReports.push_back(std::move(r));
    }
    if (fReports.size() > 128) fReports.erase(fReports.begin(), fReports.end() - 128);
  }
  static std::vector<float> numbers(const std::string& l, const char* key, size_t from = 0) {
    std::vector<float> o;
    size_t i = arrayAt(l, key, from);
    while (i != std::string::npos && i < l.size() && l[i] != ']') {
      char* e = nullptr;
      o.push_back(std::strtof(l.c_str() + i, &e));
      if (e == l.c_str() + i) break;
      i = size_t(e - l.c_str());
      if (i < l.size() && l[i] == ',') ++i;
    }
    return o;
  }
  static std::vector<int16_t> samples(const std::string& b64) {
    std::vector<int8_t> b = unbase64(b64);
    std::vector<int16_t> o(b.size() / 2);
    std::memcpy(o.data(), b.data(), o.size() * 2);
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
  std::string fReportOf;        // under fM: the watched track as it stands in a meter line, its instrument's last report
  std::vector<float> fReport;
  std::vector<std::thread> fAsk;  // stage 16: export / record lines
  std::set<std::thread::id> fAskDone;
  std::atomic<double> fProgress{0};
  std::atomic<bool> fLoading{false};
  std::atomic<bool> fWantsReload{false};
  std::atomic<bool> fPcmOn{true};  // scopesOn for the engine's writer thread
  bool fOpen = false;
  std::mutex fM;
  std::deque<std::function<void()>> fUi;  // to run on the UI thread at the next poll()
  std::function<void()> fReady;           // tells the UI thread that fUi is no longer empty (whenReady)
  void toUi(std::function<void()> f) {    // with fM held
    fUi.push_back(std::move(f));
    if (fUi.size() == 1 && fReady) fReady();
  }
  std::map<long long, std::function<void(const std::string&)>> fWait;
  long long fReq = 0;
  std::mutex fJobM;
  std::condition_variable fJobCv;
  std::unordered_map<std::string, std::string> fJobs;
  std::atomic<int> fJobN{0};
  struct Line { std::vector<float> t, m5; std::unordered_map<int, std::vector<int8_t>> scope; std::vector<float> li;
                std::vector<int16_t> pcm; std::vector<std::pair<std::string, std::vector<int16_t>>> wa; double rate = 48000; };
  std::vector<DeviceReport> fReports;
  std::vector<EqSpectrum> fEqs;  // the Pro EQs' spectra since the UI last looked
  std::deque<Line> fLines;  // meter lines since the UI last looked (task NPF: every one becomes a scrolling column)
  std::unordered_map<std::string, Spectrum> fSpec;  // task RST-A: the newest spectrum per shown track
  std::vector<LiveSpectrum> fSpectra;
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
  struct DocNode { fm::Value v; std::shared_ptr<const al::JValue> j; };
  std::unordered_map<std::string, DocNode> fDocNodes;  // by track id: the scene the engine has (engine thread)
  TempoMap fDocMap;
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
