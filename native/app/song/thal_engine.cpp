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

#include "clipfx/effects.h"
#include "song/engine.h"
#include "json.h"
#include "thalamus.h"
#include "../mix/scene_doc.h"
#include "../../common/coreaudio.h"  // micAccess

namespace fn::song {
namespace {
std::string gArgv0 = "Fortuan Native";
[[maybe_unused]] bool gWindows = false;  // Linux: plug-in windows can open (pluginWindowHost)

class ThalEngine : public Engine {
 public:
  ThalEngine() {
    thal::setSink([this](const std::string& l) { line(l); }, [] {});
    thal::setMeters([this](thal::MeterFrame& f) { meterFrame(f); });  // task W2-C: the meters as plain data, no text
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
    post([this, scene, dir, fresh, map = fMap, live = listOf(liveIds), played = playedLine(), of = fShown, done = std::move(done)] {
      std::string res;
      if (of != fPlays && fresh) {  // the next song of a set took over, but the app opened another one: that is the song now
        fPlays = of;
        std::lock_guard<std::mutex> g(fNextM);
        fNextState = {};
      } else if (of != fPlays) {
        std::lock_guard<std::mutex> g(fM);
        toUi([done] { done(true, "\"ok\":true"); });
        fLoading = false;
        return;
      }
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
          thal::command(played);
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
    if (fShown != fPlays) return true;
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
    postOf([q, p] { thal::command(q); if (!p.empty()) thal::command(p); });  // in this order: a lane that is gone does not write over the knob
  }
  void autoBase(const std::string& j) override {
    if (j.size() < 2) return;
    postOf([q = "{\"cmd\":\"autobase\"," + j.substr(1)] { thal::command(q); });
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
  void playPreviewFrom(Samples L, Samples R, double rate, double at, float gain) override { thal::previewPlay(std::move(L), std::move(R), rate, at, gain); }
  void playScrub(Samples L, Samples R, double rate, double from) override { thal::scrubSound(std::move(L), std::move(R), rate, from); }
  void moveScrub(double sec) override { thal::scrubTo(sec); }
  void endScrub() override { thal::scrubStop(); }
  bool previewing() override { return thal::previewPlaying(); }
  void referencePlay(Samples L, Samples R, double rate, double at) override { Engine::referencePlay(L, R, rate, at); thal::referencePlay(L, R, rate, at); }
  void referenceLevel(bool on, float gain) override { Engine::referenceLevel(on, gain); thal::referenceLevel(on, gain); }
  void stopPreviews() override { thal::previewStop(); }
  // the Stage's test sound: on the command thread (a sound's loop is made the first time it is asked for, a few milliseconds)
  void sendRoomTest(const RoomTest& t) override {
    thal::RoomTest r;
    r.on = t.on; r.again = t.again; r.sound = t.sound; r.x = t.x; r.y = t.y; r.z = t.z; r.round = t.round; r.turnSec = t.turnSec; r.db = t.db;
    r.room = t.room; r.wall = t.wall; r.tailPct = t.tail; r.amtDb = t.amt; r.headphones = t.headphones;
    post([r] { thal::roomTest(r); });
  }
  bool roomTestWhere(double& x, double& y, double& z) override { return thal::roomTestWhere(x, y, z); }
  void syncOut(bool on, bool clock, bool mtc, double fps) override { thal::syncOut(on, clock, mtc, fps); }
  size_t syncDrain(std::vector<SyncMsg>& out) override {
    std::vector<thal::SyncEvent> ev;
    const size_t n = thal::syncDrain(ev);
    for (auto& e : ev) out.push_back({e.ns, std::move(e.bytes)});
    return n;
  }
  void play(double beat) override { postOf([beat = fMap.line(beat)] { thal::play(std::max(0.0, beat)); }); restartPass(); }
  void playIn(double beat, double inMs) override { lastCountInMs = inMs; postOf([beat = fMap.line(beat), inMs] { thal::play(std::max(0.0, beat), std::max(0.0, inMs)); }); restartPass(); }
  void stop() override { post([] { thal::stop(); }); }
  void hush() override { ++hushes; post([] { thal::stop(true); }); }
  void setLoop(bool on, double a, double b) override { fLoop = on && b > a; fLoopA = a; fLoopB = b; postOf([on = on && b > a, a = fMap.line(a), b = fMap.line(b)] { thal::loop(on && b > a, a, b); }); }
  void setParts(const LiveSet& s) override {
    fParts = s.on;
    postOf([q = partsText(s, fMap)] { thal::parts(q); });
  }
  static std::string partsText(const LiveSet& s, const TempoMap& map) {
    std::string q = "{\"on\":" + std::string(s.on ? "1" : "0");
    auto num = [&](const char* k, double v) { char b[64]; std::snprintf(b, sizeof b, ",\"%s\":%.9g", k, v); q += b; };
    auto beats = [&](double a, double b) { num("a", map.line(a)); num("b", map.line(b)); };
    if (!s.on) { if (s.to >= 0) num("to", map.line(s.to)); }
    else {
      num("id", s.id);
      beats(s.a, s.b);
      if (const LiveSet::Next& n = s.next; n.id) {
        q += ",\"next\":{\"id\":" + std::to_string(n.id);
        if (n.stop) q += ",\"stop\":1"; else beats(n.a, n.b);
        if (n.now) q += ",\"now\":1";
        if (n.pass) num("pass", n.pass);
        if (n.glide > 0) num("glide", map.line(n.a + n.glide) - map.line(n.a));
        q += ",\"at\":[";
        for (size_t i = 0; i < n.at.size(); ++i) { char b[40]; std::snprintf(b, sizeof b, "%s%.9g", i ? "," : "", map.line(n.at[i])); q += b; }
        q += "]}";
      }
      q += ",\"hold\":[";
      for (size_t i = 0; i < s.hold.size(); ++i) { q += std::string(i ? "," : "") + "{\"n\":\"" + esc(s.hold[i].track) + "\""; beats(s.hold[i].a, s.hold[i].b); q += "}"; }
      q += "]";
    }
    return q + "}";
  }
  // the set list. The engine's thread loads, watches for the change and puts the next song in the place of the old one; until the
  // screen shows it, what the app still says about the old one (postOf) is dropped
  void prepareNext(const NextScene& n) override {
    { std::lock_guard<std::mutex> g(fNextM); fNextState = {NextSong::Loading, n.start.id, false, false, ""}; }
    fNextMap = n.tempo;
    fNextAt = n.start.a;
    postOf([this, n] {
      fNextNodes.clear();
      const al::SceneDoc doc = docWith(n.scene, n.dir, n.tempo, fNextNodes);
      fNextId = n.start.id;
      fNextDocMap = n.tempo;
      thal::setPrepare(doc, lineAuto(n.autoList, n.tempo), partsText(n.start, n.tempo), fNextId);
    });
  }
  void dropNext() override {
    { std::lock_guard<std::mutex> g(fNextM); if (fNextState.state == NextSong::Taken) return; fNextState = {}; }
    postOf([this] { fNextId = 0; fNextNodes.clear(); thal::setDrop(); });
  }
  NextSong nextSong() override { std::lock_guard<std::mutex> g(fNextM); return fNextState; }
  void nextShown() override {
    { std::lock_guard<std::mutex> g(fNextM); if (fNextState.state != NextSong::Taken) return; fNextState = {}; }
    { std::lock_guard<std::mutex> g(fQM); fKnobs.reset(); }
    fMap = fHeard = fNextMap;
    fParts = true;
    fLoop = false;
    fJump = -1;
    fStartAt = fNextAt;
    fStartT = -1;
    fShown = fPlays;
    restartPass();
  }
  // engine thread, every few milliseconds while a next song is made ready
  void watchNext() {
    const thal::SetNext n = thal::setNext();
    if (n.id != fNextId) return;
    NextSong s;
    s.id = n.id;
    s.why = n.why;
    using S = thal::SetNext;
    if (n.state == S::Plays) {
      const std::string r = thal::setTake(n.id);
      if (r.rfind("\"ok\":true", 0) != 0) return;
      fDocNodes = std::move(fNextNodes);
      fDocMap = fNextDocMap;
      fNextNodes.clear();
      fNextId = 0;
      ++fPlays;
      s.state = NextSong::Taken;
    } else if (n.state == S::Failed) {
      s.state = NextSong::Failed;
      s.shares = n.clash;
      s.again = n.why == "rate";
    } else s.state = n.state == S::Ready ? NextSong::Ready : n.state == S::Loading ? NextSong::Loading : NextSong::None;
    std::lock_guard<std::mutex> g(fNextM);
    if (fNextState.id != s.id || fNextState.state == s.state) return;  // dropped or asked again meanwhile
    fNextState = std::move(s);
    std::lock_guard<std::mutex> u(fM);
    toUi([] {});  // the app looks
  }
  LiveNow liveNow() override {
    const thal::PartsNow n = thal::partsNow();
    return {n.on, n.rest, n.id, n.made, (int)n.pass, fHeard.unline(n.beat), n.tick};
  }
  bool heldBeat(const std::string& track, const LiveNow& now, double& beat) override {
    if (!thal::partHeld(track, now.tick, beat)) return false;
    beat = fHeard.unline(beat);
    return true;
  }
  bool heldRound(const std::string& track, const LiveNow& now, uint32_t& no, int& round) override {
    uint32_t r = 1;
    if (!thal::partHeldRound(track, now.tick, no, r)) return false;
    round = (int)r;
    return true;
  }
  void live(const std::string& id, const char* kind, int p, double v) override {
    std::string q;  // a track id is plain text (letters, digits, '-', '_'); quotes and backslashes are dropped
    for (char c : id) if (c != '"' && c != '\\') q += c;
    char b[64];
    std::snprintf(b, sizeof b, "\",\"p\":%d,\"v\":%.4f}", p, v);
    std::string cmd = std::string("{\"cmd\":\"live\",\"n\":\"") + q + "\",\"t\":\"" + kind + b;
    post([cmd] { thal::command(cmd); });
  }
  void mpe(const std::string& id, const char* kind, int channel, int p, double v) override {
    std::string q;
    for (char c : id) if (c != '"' && c != '\\') q += c;
    char b[80];
    std::snprintf(b, sizeof b, "\",\"c\":%d,\"p\":%d,\"v\":%.4f}", channel, p, v);
    std::string cmd = std::string("{\"cmd\":\"mpe\",\"n\":\"") + q + "\",\"t\":\"" + kind + b;
    post([cmd] { thal::command(cmd); });
  }
  void watchNotes(const std::string& track) override {
    thal::watchNotes(track);
    std::lock_guard<std::mutex> g(fM);
    fReportOf = track;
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
    if (fParts) if (const LiveNow n = liveNow(); n.on) { fStartAt = fLastHeard = -1; return fSongBeat = n.beat; }  // the engine's own clock of the parts
    if (fStartAt >= 0) {  // a song of the set list was shown just now: the clock of its parts comes with the engine's next block
      if (fStartT < 0) fStartT = now;
      if (fParts && now >= fStartT && now - fStartT < 0.5) return fSongBeat = fStartAt;
      fStartAt = -1;
    }
    // the heard frame moves once per device buffer: between moves, go on at the device's pace (at most 60 ms, with a big buffer as long as it lasts)
    countPass(p);
    if (f != fLastHeard) { fLastHeard = f; fAt = now; }
    const double rate = p.rate > 0 ? p.rate : 48000, ahead = std::min(std::max(0.06, 1.1 * p.block / rate), std::max(0.0, now - fAt)) * rate;
    double b = fHeard.unline((f + ahead) / p.framesPerBeat);
    if (fLoop && b >= fLoopB && fLoopB > fLoopA && fHeard.unline(f / p.framesPerBeat) < fLoopB) b = fLoopA + std::fmod(b - fLoopB, fLoopB - fLoopA);  // the loop turns inside this buffer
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
    if (fParts) if (const thal::PartsNow n = thal::partsNow(now - (long long)(std::max(0.0, age) * 1e9)); n.on && !n.rest) {
      if (pass) *pass = (int)n.pass - 1;
      return thal::position().playing ? fHeard.unline(n.beat) : NAN;
    }
    double b = thal::heardBeat(now - (long long)(std::max(0.0, age) * 1e9));
    int k = fPass;
    if (std::isfinite(b)) b = fHeard.unline(b);
    if (fLoop && k > 0 && b < fLoopA) { b += fLoopB - fLoopA; --k; }  // heard: still the end of the pass before
    if (pass) *pass = k;
    return b;
  }
  uint32_t pass() override { return thal::pass(); }
  void refreshLatency() override { post([] { thal::latencyRefresh(); }); }
  double bpm() const override { return fBpm; }
  static float averageOf(const double (&pw)[2], size_t lines) { return lines ? float(std::sqrt(std::max(pw[0], pw[1]) / double(lines))) : 0; }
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
      double pw[2] = {0, 0};
      for (Line& ln : q) {
        if (5 * i + 4 >= ln.t.size()) continue;
        for (int s : {0, 1}) pw[s] += double(ln.t[5 * i + 2 + s]) * ln.t[5 * i + 2 + s];
        Meter::Col c{ln.t[5 * i], ln.t[5 * i + 1], {}};
        auto sc = ln.scope.find((int)i);
        if (sc != ln.scope.end()) c.scope = std::move(sc->second);
        if (scopesOn) fHold.fill(ids[i], c.l, c.r, c.scope);
        m.l = std::max(m.l, c.l);
        m.r = std::max(m.r, c.r);
        m.cols.push_back(std::move(c));
      }
      if (!m.cols.empty()) m.scope = m.cols.back().scope;
      m.rms = averageOf(pw, m.cols.size());
      out.push_back({ids[i], std::move(m)});
    }
    if (z.m5.size() >= 5) {
      Meter m; m.corr = z.m5[4];
      double pw[2] = {0, 0};
      for (const Line& ln : q)
        if (ln.m5.size() >= 4) { for (int s : {0, 1}) pw[s] += double(ln.m5[2 + s]) * ln.m5[2 + s]; m.l = std::max(m.l, ln.m5[0]); m.r = std::max(m.r, ln.m5[1]); m.cols.push_back({ln.m5[0], ln.m5[1], {}}); }
      m.rms = averageOf(pw, m.cols.size());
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
      if (const size_t n = m.pcm.size() / 2; scopesOn && n) {  // the Master's stereo picture: its newest 256 samples, scaled to their peak
        const size_t k = std::min<size_t>(n, 256);
        const int16_t* s = m.pcm.data() + 2 * (n - k);
        int pk = 0;
        for (size_t i = 0; i < 2 * k; ++i) pk = std::max(pk, std::abs((int)s[i]));
        if (pk > 3) for (size_t i = 0; i < 2 * k; ++i) m.scope.push_back((int8_t)(s[i] * 127 / pk));
      }
      if (scopesOn) {
        fHold.fill("@master", m.l, m.r, m.scope);
        for (Meter::Col& c : m.cols) c.scope = m.scope;
      }
      out.push_back({"@master", m});
    }
    return true;
  }
  void watchReductions(std::unordered_map<std::string, std::string> w) override {
    std::lock_guard<std::mutex> g(fM);
    fWatch = std::move(w);
    fRed.clear();
    fSign.clear();
  }
  void reductions(std::unordered_map<std::string, float>& out) override {
    out.clear();
    std::lock_guard<std::mutex> g(fM);
    out.swap(fRed);
  }
  void signs(std::unordered_map<std::string, Live>& out) override {
    out.clear();
    std::lock_guard<std::mutex> g(fM);
    out.swap(fSign);
  }
  // a knob, fader, pan or send that moves. The UI thread only leaves the values here; the engine thread hands over all that came
  // since it last looked, in one go and in order with everything else that was asked of it
  void params(const std::string& list) override {
    ++paramsSent;
    const size_t a = list.find('['), b = list.rfind(']');
    if (a == std::string::npos || b == std::string::npos || b <= a + 1) return;
    {
      std::lock_guard<std::mutex> g(fQM);
      if (fKnobs) { *fKnobs += ',' + list.substr(a + 1, b - a - 1); return; }  // its job is still the last one waiting
      auto k = fKnobs = std::make_shared<std::string>(list.substr(a, b - a));
      fQ.push_back([this, k, of = fShown] {
        std::string l;
        { std::lock_guard<std::mutex> q(fQM); if (fKnobs == k) fKnobs.reset(); l.swap(*k); }
        if (of == fPlays) thal::setValues(l + "]");
      });
    }
    fQC.notify_one();
  }
  void scopes(bool on) override {
    if (on == scopesOn) return;
    scopesOn = on;
    fHold.clear();
    fPcmOn = on;
    post([on] { thal::command(std::string("{\"cmd\":\"meters\",\"on\":true,\"scopes\":") + (on ? "true" : "false") + "}"); });
  }
  void showSpectra(const std::string& ids) override {
    spectrumIds = ids;
    post([q = "{\"cmd\":\"spectrum\",\"ids\":\"" + esc(ids) + "\"}"] { thal::command(q); });
  }
  bool spectra(std::vector<LiveSpectrum>& out) override {
    std::lock_guard<std::mutex> g(fM);
    out.clear();
    out.swap(fSpectra);
    return !out.empty();
  }
  void loudnessReset() override { post([] { thal::command("{\"cmd\":\"meters\",\"reset\":true}"); }); }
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
  void showLevels(const std::string& track) override {
    { std::lock_guard<std::mutex> g(fM); if (levelsOf == track) return; levelsOf = track; fLevels.clear(); }
    ask("{\"cmd\":\"levels\",\"n\":\"" + esc(track) + "\"}", [](bool, std::string) {});
  }
  bool deviceLevels(std::vector<DeviceLevel>& out) override {
    std::lock_guard<std::mutex> g(fM);
    out.clear();
    out.swap(fLevels);
    return !out.empty();
  }
  void measureFor(const std::vector<MeasureAsk>& shown) override {
    { std::lock_guard<std::mutex> g(fM); measuring = shown; ++fMeasureVer; }
    std::string q;
    for (const MeasureAsk& a : shown) if (a.fft || a.bands || a.dots || a.pitch) q += (q.empty() ? "" : ",") + esc(a.id);
    if (q == fMeasureIds) return;
    fMeasureIds = q;
    post([q] { thal::command("{\"cmd\":\"tap\",\"want\":\"" + q + "\"}"); });
  }
  bool measured(std::vector<DeviceMeasure>& out) override {
    std::lock_guard<std::mutex> g(fM);
    out.clear();
    out.swap(fMeasured);
    return !out.empty();
  }
  void measureReset(const std::string& id) override {
    { std::lock_guard<std::mutex> g(fM);
      fMeasured.erase(std::remove_if(fMeasured.begin(), fMeasured.end(), [&](const DeviceMeasure& m) { return id == "*" || m.id == id; }), fMeasured.end()); }
    post([id] { thal::command("{\"cmd\":\"tap\",\"id\":\"" + esc(id) + "\"}"); });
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
  bool trackLoads(std::map<std::string, TrackLoad>& out) override {
    thal::TrackCosts c;
    if (!thal::trackCosts(c) || c.rate <= 0) return false;
    std::map<std::string, thal::TrackCost> was;
    if (c.gen == fCostGen) for (auto& t : fCosts) was[t.id] = std::move(t);
    std::map<std::string, TrackLoad> got;
    bool any = false;
    for (const thal::TrackCost& t : c.tracks) {
      const thal::TrackCost& p = was[t.id];
      const bool same = p.devs.size() == t.devs.size();
      TrackLoad& l = got[t.id];
      l.frozen = t.frozen;
      const uint64_t frames = t.frames >= p.frames ? t.frames - p.frames : 0;
      if (!frames) continue;
      any = true;
      auto pct = [&](uint64_t a, uint64_t b) { return a > b ? (double)(a - b) / 1e7 / ((double)frames / c.rate) : 0.0; };
      l.inst = t.inst ? pct(t.instNs, p.instNs) : 0;
      l.rest = pct(t.restNs, p.restNs) + (t.inst ? 0 : pct(t.instNs, p.instNs));
      l.pct = l.inst + l.rest;
      for (size_t k = 0; k < t.devs.size(); ++k) {
        // (nothing read before: since the graph began; a chain that changed: nothing until the next reading)
        const double v = pct(t.devs[k].second, p.id.empty() ? 0 : same ? p.devs[k].second : t.devs[k].second);
        l.fx.push_back({t.devs[k].first, v});
        l.pct += v;
      }
    }
    if (c.gen != fCostGen && !any) return false;
    fCostGen = c.gen;
    fCosts = std::move(c.tracks);
    if (any) out = std::move(got);
    return any;
  }
  int blockFrames() override { return thal::position().block; }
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
  bool waitFor(const std::function<bool()>& ready, double seconds) override {
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
    for (;;) {
      poll();
      if (ready()) return true;
      if (std::chrono::steady_clock::now() > end) return false;
      thal::pumpWindows(2);
    }
  }
  WindowPicture windowPicture() const override {
#if defined(__linux__)
    return {};  // a window out of sight has no picture on X11
#endif
    if (!pluginWindows()) return {};
    return [](const std::string& path, const std::string& uid, const std::string& file, int s, const std::function<bool()>& stopped) {
      return thal::plugWindowPicture(path, uid, file, s, stopped);
    };
  }
  PresetNames presetNames() const override {
    return [](const std::string& path, const std::string& uid, const std::string& file, int s, const std::function<bool()>& stopped) {
      return thal::plugPresetNames(path, uid, file, s, stopped);
    };
  }
  bool pluginWindows() const override {
#if defined(__APPLE__) || defined(_WIN32)
    return true;
#else
    return gWindows;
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
    std::vector<std::string> files{scene};
    std::string more;
    for (auto& x : j.more) {
      files.push_back(dir + "/export-scene-" + own + "-" + std::to_string(++n) + ".json");
      { std::ofstream f(files.back(), std::ios::binary); f << lineScene(x.scene, fMap); }
      more += (more.empty() ? "[" : ",") + std::string("{\"scene\":\"") + esc(files.back()) + "\",\"out\":\"" + esc(x.out) + "\",\"auto\":\"" + esc(lineAuto(x.autoList, fMap)) + "\"}";
    }
    if (!j.background) fProgress = 0;
    ask("{\"cmd\":\"bounce\",\"scene\":\"" + esc(scene) + "\",\"out\":\"" + esc(j.out) + "\",\"from\":" + num(fMap.line(j.from)) + ",\"to\":" +
            num(fMap.line(j.to)) + ",\"tail\":" + num(j.tail) + ",\"rate\":" + num(j.rate) +
            (j.autoList.empty() ? std::string() : ",\"auto\":\"" + esc(lineAuto(j.autoList, fMap)) + "\"") +
            (j.seed >= 0 ? ",\"seed\":" + std::to_string(j.seed) : std::string()) +
            (more.empty() ? std::string() : ",\"more\":\"" + esc(more + "]") + "\"") +
            (j.background ? ",\"bg\":true}" : "}"),
        [files, done = std::move(done)](bool ok, std::string res) {
          for (auto& f : files) std::remove(f.c_str());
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
  void recordNow(std::function<void(bool, std::string)> done) override {
    ask("{\"cmd\":\"record\",\"now\":true}", [map = fHeard, done = std::move(done)](bool ok, std::string body) { done(ok, unlineTakes(body, map)); });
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
    post([live = listOf(liveIds), played = playedLine()] {
      thal::command("{\"cmd\":\"twobuf\",\"live\":\"" + live + "\"}");
      thal::command(played);
    });
  }
  std::string playedLine() const {
    return "{\"cmd\":\"played\",\"ids\":\"" + listOf(liveIds) + "\",\"now\":\"" + listOf(liveArmed) + "\",\"on\":" + (lowMonitor ? "true}" : "false}");
  }
  // the live tracks as the engine wants them: a JSON list inside a JSON string
  static std::string listOf(const std::vector<std::string>& ids) {
    std::string l = "[";
    for (const std::string& id : ids) l += (l.size() > 1 ? ",\"" : "\"") + esc(id) + "\"";
    return esc(l + "]");
  }
  bool fParts = false;  // Live is on
  bool fAhead = false;  // engine thread: look-ahead was set
  thal::Load fLoadWas;
  uint64_t fCostGen = ~0ull;
  std::vector<thal::TrackCost> fCosts;  // the last reading of trackLoads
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
    return docWith(scene, dir, map, fDocNodes);
  }
  struct DocNode { fm::Value v; std::shared_ptr<const al::JValue> j; };
  using DocNodes = std::unordered_map<std::string, DocNode>;  // by track id
  al::SceneDoc docWith(const fm::Value& scene, const std::string& dir, const TempoMap& map, DocNodes& nodes) {
    al::SceneDoc d;
    d.dir = dir;
    const fm::Value N = scene.get("nodes");
    DocNodes now;
    for (size_t i = 0; i < N.size(); ++i) {
      const fm::Value n = N.at(i);
      const std::string id(n.get("id").str());
      auto was = nodes.find(id);
      DocNode k = was != nodes.end() && fm::equal(was->second.v, n) ? was->second
                                                                       : DocNode{n, std::make_shared<const al::JValue>(jOf(map.on() ? lineNodeValue(n, map) : n))};
      d.nodes.push_back(k.j);
      now[id] = std::move(k);
    }
    nodes = std::move(now);
    fm::Value h = fm::objWithout(scene, fm::key("nodes"));
    if (map.on()) h = fm::objWith(h, fm::key("tmap"), tmapOf(map));
    d.head = std::make_shared<const al::JValue>(jOf(h));
    return d;
  }
  void post(std::function<void()> f) {
    { std::lock_guard<std::mutex> g(fQM); fQ.push_back(std::move(f)); fKnobs.reset(); }  // knobs moved from now on come after this
    fQC.notify_one();
  }
  void postOf(std::function<void()> f) {  // about the song the app shows: left out when another one took its place meanwhile
    post([this, of = fShown, f = std::move(f)] { if (of == fPlays) f(); });
  }
  void run() {
    for (;;) {
      std::function<void()> f;
      {
        std::unique_lock<std::mutex> g(fQM);
        const auto due = [this] { return fQuit || !fQ.empty(); };
        if (!fNextId) fQC.wait(g, due);
        else if (!fQC.wait_for(g, std::chrono::milliseconds(4), due)) { g.unlock(); watchNext(); continue; }
        if (fQ.empty()) return;
        f = std::move(fQ.front());
        fQ.pop_front();
      }
      f();
      if (fNextId) watchNext();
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
    if (l.rfind("{\"ev\":\"editor\"", 0) == 0 || l.rfind("{\"ev\":\"plug", 0) == 0 || l.rfind("{\"ev\":\"ara\"", 0) == 0) {  // (task ARA: an ARA plug-in reports)
      std::lock_guard<std::mutex> g(fM);
      toUi([this, l] { if (onEvent) onEvent(l); });
      return;
    }
    for (const char* k : {"devices", "default-output", "rate", "buffer", "volume", "roundtrip", "dropout"})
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
  }
  // the measuring devices' readings and sound (the engine's meter thread): the spectrum, the pitch and the stereo picture are
  // worked out here, outside the lock, and only for the devices that show
  void measure(thal::MeterFrame& f) {
    { std::lock_guard<std::mutex> g(fM);
      if (fMeasureVer != fMeasureSeen) { fMeasureSeen = fMeasureVer; fMeasureNow = measuring; } }
    for (auto it = fReaders.begin(); it != fReaders.end();)
      it = std::any_of(fMeasureNow.begin(), fMeasureNow.end(), [&](const MeasureAsk& a) { return a.id == it->first; }) ? std::next(it) : fReaders.erase(it);
    std::vector<DeviceMeasure> got;
    for (auto& t : f.taps) {
      DeviceMeasure m;
      m.id = t.id;
      for (auto& r : t.readings)
        m.readings.push_back({r.M, r.S, r.I, r.LRA, r.tpL, r.tpR, r.pkL, r.pkR, r.corr, r.btL, r.btR, r.msL, r.msR, std::move(r.wave), std::move(r.dots)});
      if (!t.lr.empty())
        for (const MeasureAsk& a : fMeasureNow)
          if (a.id == t.id) { SoundReader& s = fReaders[a.id]; s.ask(a); s.feed(t.lr.data(), t.lr.size() / 2, f.rate, m); break; }
      if (m.sound || !m.readings.empty()) got.push_back(std::move(m));
    }
    std::lock_guard<std::mutex> g(fM);
    for (DeviceMeasure& m : got) {  // one report per device waits for the UI: the newest picture, every reading
      auto was = std::find_if(fMeasured.begin(), fMeasured.end(), [&](const DeviceMeasure& q) { return q.id == m.id; });
      if (was == fMeasured.end()) { fMeasured.push_back(std::move(m)); continue; }
      std::vector<LoudReading> all = std::move(was->readings);
      if (all.size() > 6000) all.erase(all.begin(), all.end() - 3000);  // ten minutes without a look
      all.insert(all.end(), std::make_move_iterator(m.readings.begin()), std::make_move_iterator(m.readings.end()));
      if (m.sound) *was = std::move(m);
      was->readings = std::move(all);
    }
  }
  // one measurement of the engine (its meter thread, about 60 a second): kept until the UI looks (meters())
  void meterFrame(thal::MeterFrame& f) {
    Line ln;
    ln.t = std::move(f.t);
    ln.m5.assign(f.m, f.m + 9);
    ln.li.assign(f.li, f.li + 3);
    ln.rate = std::max(8000.0, f.rate);
    for (auto& c : f.scopes) ln.scope[c.node] = std::move(c.lr);
    if (fPcmOn) {  // task MWV: the master's samples and the watched tracks' (the Map's wave, spectrum and stereo picture)
      ln.pcm = std::move(f.pcm);
      for (auto& w : f.watched) ln.wa.push_back({std::move(w.id), std::move(w.mono)});
    }
    if (!f.taps.empty()) measure(f);
    std::lock_guard<std::mutex> g(fM);
    for (auto& e : f.eqs) {
      if (e.id.rfind("trk:", 0) == 0) {  // task RST-A: a track's spectrum overlay
        const std::string id = e.id.substr(4);
        if (std::find(spectraShown.begin(), spectraShown.end(), id) == spectraShown.end()) continue;
        Spectrum& sp = fSpec[id];
        sp.pts = std::move(e.post);
        ++sp.seq;
        continue;
      }
      if (eqIds.empty()) continue;
      EqSpectrum q;
      q.id = std::move(e.id);
      for (uint8_t b : e.post) q.post.push_back(12 - b / 2.f);
      for (uint8_t b : e.pre) q.pre.push_back(12 - b / 2.f);
      for (auto& p : f.reports) if (!p.instrument && p.id == q.id) q.moves = p.v;  // how far its reacting bands move it
      fEqs.push_back(std::move(q));
    }
    if (fEqs.size() > 64) fEqs.erase(fEqs.begin(), fEqs.end() - 64);
    for (auto& e : f.spectra) {
      LiveSpectrum q;
      q.id = std::move(e.id);
      for (int16_t v : e.db256) q.db.push_back(v / 256.f);
      q.frames = std::move(e.frames);
      q.scale = e.scale;
      q.corr = e.corr;
      std::copy(std::begin(e.col), std::end(e.col), q.col);
      fSpectra.push_back(std::move(q));
    }
    if (fSpectra.size() > 64) fSpectra.erase(fSpectra.begin(), fSpectra.end() - 64);
    for (auto& p : f.reports)  // the effects whose gain reduction the Mixer shows
      if (auto w = p.instrument || p.v.empty() ? fWatch.end() : fWatch.find(p.id); w != fWatch.end()) {
        if (reducesGain(w->second)) { float& r = fRed[w->first]; r = std::max(r, reductionDb(w->second, p.v.data(), (int)p.v.size())); }
        Live& l = fSign[w->first];  // the Mixer's live sign: the most it did since the UI last looked
        l.amount = std::max(l.amount, signAmount(w->second, p.v.data(), (int)p.v.size()));
        if (w->second == "eq") l.moves = p.v;  // how far each band of a Pro EQ moves now
      }
    for (auto& p : f.reports) {
      if (p.instrument) { if (p.id == fReportOf) fReport = std::move(p.v); }
      else if (!reportIds.empty() && ("," + reportIds + ",").find("," + p.id + ",") != std::string::npos) fReports.push_back(DeviceReport{std::move(p.id), p.count, std::move(p.v)});
    }
    if (!levelsOf.empty())
      for (auto& p : f.levels) {
        const float in = p.v[1], went = p.v[2];
        DeviceLevel l{std::move(p.id), p.v[0], in > 1e-7f && went > 1e-9f ? 10 * std::log10(went / in) : 0.f, 10 * std::log10(std::max(in, 1e-12f)), 10 * std::log10(std::max(went, 1e-12f))};
        auto at = std::find_if(fLevels.begin(), fLevels.end(), [&](const DeviceLevel& q) { return q.id == l.id; });
        if (at == fLevels.end()) fLevels.push_back(std::move(l)); else { l.peak = std::max(l.peak, at->peak); *at = std::move(l); }
      }
    if (fReports.size() > 128) fReports.erase(fReports.begin(), fReports.end() - 128);
    if (f.newIds && f.ids != fIds) { fIds = f.ids; fLines.clear(); }  // new track list: older lines index the old one
    fLines.push_back(std::move(ln));
    while (fLines.size() > 32) fLines.pop_front();  // the UI has not looked for half a second: keep the newest
  }

  std::thread fThread;  // the engine thread: every call into the engine's command lock runs here, in order
  std::mutex fQM;
  std::condition_variable fQC;
  std::deque<std::function<void()>> fQ;
  std::shared_ptr<std::string> fKnobs;  // under fQM: the values of the last job in fQ, when that is one of params()
  bool fQuit = false;
  std::string fReportOf;        // under fM: the watched track, its instrument's last report
  std::vector<float> fReport;
  std::vector<std::thread> fAsk;  // stage 16: export / record lines
  std::set<std::thread::id> fAskDone;
  std::atomic<double> fProgress{0};
  std::atomic<bool> fLoading{false};
  std::atomic<bool> fWantsReload{false};
  ScopeHold fHold;                 // UI thread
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
  std::vector<DeviceLevel> fLevels;
  std::vector<DeviceMeasure> fMeasured;  // the measuring devices, since the UI last looked
  uint64_t fMeasureVer = 0;
  std::string fMeasureIds;               // UI thread: the ids the engine was told
  uint64_t fMeasureSeen = 0;             // the engine's meter thread, down to the readers
  std::vector<MeasureAsk> fMeasureNow;
  std::map<std::string, SoundReader> fReaders;
  std::vector<EqSpectrum> fEqs;  // the Pro EQs' spectra since the UI last looked
  std::deque<Line> fLines;  // meter lines since the UI last looked (task NPF: every one becomes a scrolling column)
  std::unordered_map<std::string, Spectrum> fSpec;  // task RST-A: the newest spectrum per shown track
  std::vector<LiveSpectrum> fSpectra;
  std::unordered_map<std::string, float> fRed;  // the most each watched effect turned down since the UI last looked
  std::unordered_map<std::string, Live> fSign;  // and the most each did (its live sign)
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
  DocNodes fDocNodes;    // the scene the engine has (engine thread)
  TempoMap fDocMap;
  // the set list
  std::mutex fNextM;     // before fM
  NextSong fNextState;
  TempoMap fNextMap;     // UI thread
  uint32_t fNextId = 0;  // engine thread, 0 = no next song: nothing to watch for
  DocNodes fNextNodes;
  TempoMap fNextDocMap;
  double fNextAt = 0, fStartAt = -1, fStartT = -1;  // UI thread: where the next song starts; where it stands until its clock is there
  uint32_t fShown = 0;   // UI thread: which song the app shows, counted by the changes
  std::atomic<uint32_t> fPlays{0};  // and which one the engine plays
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
  clipfx::setFxRenderer(&thal::renderFx);  // Clip FX: the engine's own devices, rendered into the clip
}
#ifdef AL_ALSA
void pluginWindowHost(unsigned long window, std::function<double()> scale, std::function<void()> wake) {
  gWindows = window != 0;
  thal::windowHost(window, std::move(scale), std::move(wake));
}
void runPluginWindows() { thal::runWindows(); }
#endif
bool pluginScannerChild(int argc, char** argv, int& code) { return thal::scannerChild(argc, argv, code); }

}  // namespace fn::song
