// Fortuan Native (task NUI stage 6): a song through the linked 421Thalamus (the window app's engine link), headless.
//   fortuan_native_play_test <song.421|.audiolab> [seconds=2]
//   fortuan_native_play_test --plugins <folder with VST3 bundles>   (task NUI13: scan, load one, its parameters/presets)
// Loads the song's scene into the in-process engine (null device on Linux CI), plays, and checks that the playhead
// moves at the song's tempo and that meters come for the song's tracks. Prints one JSON line; exit 0 = all held.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <thread>

#include "song/engine.h"
#include "pianoroll/sing.h"
#include "plugins/plugins.h"
#include "song/song.h"

namespace {
// task NUI13: the plug-in path through the linked engine: scan (child processes = this program), load the first plug-in
// found as a track's instrument or effect, read its parameters, set one, load a preset, ask for its window
int pluginsCheck(const char* argv0, const std::string& folder) {
  using namespace fn::plug;
  fn::song::useThalamus(argv0);
  auto e = fn::song::makeEngine();
  PluginHost h(*e);
  std::string why;
  auto need = [&](bool c, const std::string& w) { std::printf("%s %s\n", c ? "ok  " : "FAIL", w.c_str()); if (!c) why += w + "; "; };
  auto wait = [&](bool& done, double secs) {
    for (int i = 0; i < secs * 50 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  };
  bool done = false;
  std::string err = "?";
  h.scan([&](const std::string& s) { err = s; done = true; }, {folder});
  wait(done, 120);
  need(done && err.empty() && !h.list().plugins.empty(), "scan finds the plug-ins (" + std::to_string(h.list().plugins.size()) + ", " + std::to_string(h.list().bad.size()) + " failed)" + (err.empty() ? "" : ": " + err));
  if (h.list().plugins.empty()) return 1;
  const Found& f = h.list().plugins[0];
  std::string spec = "{\"path\":\"" + f.path + "\",\"uid\":\"" + f.uid + "\",\"name\":\"" + f.name + "\",\"key\":\"k1\"}";
  std::string node = f.inst ? "{\"id\":\"t1\",\"kind\":\"midi\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"inst\":{\"preset\":\"vst3\",\"vst3\":" + spec + "},\"clips\":[]}"
                            : "{\"id\":\"t1\",\"kind\":\"audio\",\"vol\":0.8,\"pan\":0,\"fx\":[{\"type\":\"vst3\",\"p\":" + spec + "}],\"aclips\":[]}";
  std::string scene = "{\"sr\":48000,\"quantum\":128,\"bpm\":120,\"master\":1,\"masterFx\":[],\"nodes\":[" + node + "],\"inputs\":{\"@master\":[{\"from\":\"t1\"}]}}";
  std::string dir = (std::filesystem::temp_directory_path() / "fn-plug-test").string();
  std::filesystem::create_directories(dir);
  done = false;
  std::string res;
  e->load(scene, dir, [&](bool, std::string r) { res = r; done = true; });
  wait(done, 60);
  need(done && res.find("loaded ") != std::string::npos, "the song with " + f.name + " loads it: " + res.substr(0, 200));
  done = false;
  std::vector<Loaded> L;
  h.loaded([&](std::vector<Loaded> l, std::string) { L = l; done = true; });
  wait(done, 10);
  need(L.size() == 1 && L[0].key == "k1", "pluglist names it by the song's key");
  done = false;
  std::vector<Param> ps;
  std::vector<PresetRef> pr;
  h.params("k1", [&](std::vector<Param> p, std::vector<PresetRef> q, std::string) { ps = p; pr = q; done = true; });
  wait(done, 10);
  need(!ps.empty(), "parameters read (" + std::to_string(ps.size()) + ", " + std::to_string(pr.size()) + " presets)");
  if (!ps.empty()) {
    auto def = pluginDef(f.name, f.vendor, f.inst, ps, pr);
    need(!def.tabs.empty() && def.params.size() + def.choices.size() > 0, "device description: " + std::to_string(def.tabs.size()) + " tabs");
    done = false;
    std::vector<Value> v;
    h.set("k1", ps[0].id, 0.75, [&](std::vector<Value> x) { v = x; done = true; });
    wait(done, 10);
    need(v.size() == 1 && v[0].id == ps[0].id, "set a parameter: the plug-in answers its text (" + (v.empty() ? std::string("none") : v[0].text) + ")");
  }
  if (!pr.empty()) {
    done = false;
    std::string perr = "?";
    std::vector<Value> v;
    h.preset("k1", (int)pr.size() - 1, [&](std::vector<Value> x, std::string er) { v = x; perr = er; done = true; });
    wait(done, 10);
    need(perr.empty() && !v.empty(), "load a preset: every value comes back");
  }
  done = false;
  fn::frame::Json ans;
  fn::frame::Json a = fn::frame::Json::object();
  a.set("inapp", fn::frame::Json(true));
  h.editor("k1", "open", a, [&](const fn::frame::Json& j) { ans = j; done = true; });
  wait(done, 10);
  need(done, "editor: answered (" + ans.dump().substr(0, 120) + ")");
  e.reset();
  std::printf("{\"ok\":%s,\"why\":\"%s\"}\n", why.empty() ? "true" : "false", why.c_str());
  return why.empty() ? 0 : 1;
}
}  // namespace

int main(int argc, char** argv) {
  {
    int code = 0;
    if (fn::song::pluginScannerChild(argc, argv, code)) return code;
  }
  if (argc > 2 && std::string(argv[1]) == "--plugins") return pluginsCheck(argv[0], argv[2]);
  if (argc < 2) { std::fprintf(stderr, "usage: fortuan_native_play_test <song> [seconds]\n"); return 2; }
  const double secs = argc > 2 ? std::atof(argv[2]) : 2;
  fn::song::Song s;
  std::string err;
  if (!s.open(argv[1], err)) { std::printf("{\"ok\":false,\"why\":\"open: %s\"}\n", err.c_str()); return 1; }
  std::string dir = (std::filesystem::temp_directory_path() / "fn-play-test").string();
  std::filesystem::create_directories(dir);
  int audio = s.writeAudio(dir + "/audio", err);
  fn::song::useThalamus();
  auto e = fn::song::makeEngine();
  bool done = false, ok = false;
  std::string res;
  e->load(s.sceneJson(48000, dir + "/audio"), dir, [&](bool o, std::string r) { done = true; ok = o; res = r; });
  for (int i = 0; i < 600 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(50)); }
  std::string why;
  auto need = [&](bool c, const char* w) { if (!c) why += std::string(why.empty() ? "" : "; ") + w; };
  need(done && ok, "the scene loads");
  e->play(0);
  auto t0 = std::chrono::steady_clock::now();
  int meterLines = 0, known = 0;
  std::vector<std::pair<std::string, fn::song::Meter>> m;
  float loudest = 0;
  while (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < secs) {
    std::this_thread::sleep_for(std::chrono::milliseconds(16));
    if (e->meters(m)) {
      ++meterLines;
      known = 0;
      for (auto& [id, v] : m) {
        for (auto& t : s.tracks) if (t.id == id) { ++known; break; }
        loudest = std::max(loudest, std::max(v.l, v.r));
      }
    }
  }
  const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  const double beat = e->beat(t), want = t * s.bpm / 60;
  need(e->playing(), "it plays");
  // task SPB: look-ahead runs, and the tracks named live are the ones the device's own buffer plays
  {
    auto num = [&](const std::string& st, const char* k) { size_t i = st.find(k); return i == std::string::npos ? -1.0 : std::atof(st.c_str() + i + std::strlen(k)); };
    std::string st = e->statusJson();
    need(st.find("\"state\":\"run\"") != std::string::npos, "look-ahead is on while playing");
    need(num(st, "\"liveNodes\":") == 0, "no track is live until one is named");
    std::string id;
    for (auto& t : s.tracks) if (!t.bus && !t.clips.empty()) { id = t.id; break; }
    e->liveTracks({id, id});
    std::this_thread::sleep_for(std::chrono::milliseconds(400));
    need(num(e->statusJson(), "\"liveNodes\":") >= 1, "the selected track moves to the short buffer while playing");
    need(e->liveSent == 1, "the list is sent once");
    e->liveTracks({id});
    need(e->liveSent == 1, "the same list is not sent again");
    e->liveTracks({});
    std::this_thread::sleep_for(std::chrono::milliseconds(700));
    need(num(e->statusJson(), "\"liveNodes\":") == 0, "it goes back when nothing is live");
  }
  const double cpu = e->engineLoad();
  need(cpu > 0 && cpu < 1000, "the engine's load is measured");
  need(std::fabs(beat - want) < 0.25 * want + 0.5, "the playhead moves at the song's tempo");
  need(meterLines >= 10, "meter lines come");
  need(known >= (int)s.tracks.size() / 2, "the meters name the song's tracks");
  e->stop();
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  // stage 7b: a warped audio clip is rendered by the engine's warp job (Beats), then plays from that render
  int warped = 0;
  double warpMs = 0;
  for (auto& tr : s.tracks) {
    for (auto& c : tr.clips) {
      if (c.midi || warped) continue;
      std::string id = c.id;
      if (!s.setWarp(id, true, nullptr, false) || !s.setWarpMode(id, "beats")) continue;
      int a, b;
      s.findClip(id, a, b);
      std::string key, raw = dir + "/w.raw", wav = dir + "/w.wav";
      std::string job = s.warpJob(s.tracks[a].clips[b], dir + "/audio", raw, key);
      if (job.empty()) continue;
      auto w0 = std::chrono::steady_clock::now();
      std::string r = e->runJob(job);
      warpMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - w0).count();
      double secs = std::strtod(key.c_str() + key.rfind(',') + 1, nullptr);
      auto au = s.audio.find(s.tracks[a].clips[b].buf);
      bool okw = r.find("\"ok\":true") != std::string::npos && fn::song::Song::warpRawToWav(raw, wav, secs, au != s.audio.end() ? (int)std::lround(au->second.sr) : 48000);
      need(okw, "the engine renders a warped clip (Beats)");
      if (!okw) std::fprintf(stderr, "warp job: %s\n%s\n", job.c_str(), r.c_str());
      s.warpWav[id] = wav;
      need(s.sceneJson(48000, dir + "/audio").find(wav) != std::string::npos, "the warped clip plays from its render");
      warped = 1;
    }
  }
  need(warped == 1 || audio == 0, "an audio clip was warped");
  // task NTE: the note editor's wave ghost: one clip rendered in the background while the song stands; play never waits for it
  {
    int bt = -1, bc = -1;
    for (int i = 0; i < (int)s.tracks.size() && bt < 0; ++i)
      for (int k = 0; k < (int)s.tracks[i].clips.size(); ++k)
        if (s.tracks[i].clips[k].midi && !s.tracks[i].clips[k].notes.empty() && !s.clipScene(i, k, 48000, "").empty()) { bt = i; bc = k; break; }
    need(bt >= 0, "a clip to render alone");
    if (bt >= 0) {
      const fn::song::Clip& c = s.tracks[bt].clips[bc];
      fn::song::Engine::BounceJob j;
      j.scene = s.clipScene(bt, bc, 48000, "");
      j.out = dir + "/ghost.wav";
      j.from = c.start;
      j.to = c.start + c.len;
      j.background = true;
      bool said = false, good = false;
      std::string what;
      auto go = [&] { said = good = false; e->bounce(j, dir, [&](bool o, std::string r) { said = true; good = o; what = r; }); };
      auto wait = [&] { for (int i = 0; i < 1000 && !said; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); } };
      go();
      wait();
      need(good && what.find("\"peak\":0,") == std::string::npos, "the clip alone is rendered and sounds");
      if (!good) std::fprintf(stderr, "ghost: %s\n", what.c_str());
      j.to = c.start + 4000;  // a long one: play comes in the middle
      go();
      std::this_thread::sleep_for(std::chrono::milliseconds(150));
      e->play(4);
      const auto p0 = std::chrono::steady_clock::now();
      while (!e->playing() && std::chrono::steady_clock::now() - p0 < std::chrono::seconds(3)) std::this_thread::sleep_for(std::chrono::milliseconds(1));
      const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - p0).count();
      wait();
      e->stop();
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
      e->play(4);
      const auto p1 = std::chrono::steady_clock::now();
      while (!e->playing() && std::chrono::steady_clock::now() - p1 < std::chrono::seconds(3)) std::this_thread::sleep_for(std::chrono::milliseconds(1));
      const double ms1 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - p1).count();
      need(e->playing() && ms < 100, "play starts at once and cancels it");
      need(said && !good, "the cancelled render says so");
      std::fprintf(stderr, "ghost: play after %.1f ms (%.1f without one), %s\n", ms, ms1, what.c_str());
      go();
      wait();
      need(!good && e->playing(), "while the song plays it is refused, and the song goes on");
      e->stop();
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
#if defined(__linux__)
  // task NTE: the Sing window's microphone. The null device's input plays an A (440 Hz): heard, in blocks with the song's beat
  {
    setenv("AL_NULL_INPUT_TONE", "440", 1);
    std::vector<float> x;
    std::vector<fn::song::Engine::HearBlock> b;
    auto hear = [&](bool on) {
      bool said = false, good = false;
      e->hear(on, "", [&](bool o, std::string) { said = true; good = o; });
      for (int i = 0; i < 100 && !said; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
      return good;
    };
    need(hear(true), "the microphone opens");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    double rate = e->hearTake(x, b);
    need(rate == 48000 && x.size() > 4000 && !b.empty() && b.back().beat != b.back().beat, "it is heard while the song stands still, without a beat");
    e->play(8);
    const auto p0 = std::chrono::steady_clock::now();
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    x.clear(); b.clear();
    e->hearTake(x, b);
    const double now = 8 + std::chrono::duration<double>(std::chrono::steady_clock::now() - p0).count() * s.bpm / 60;
    size_t n = 0;
    for (auto& k : b) n += (size_t)k.frames;
    need(n == x.size() && b.back().beat > 8 && std::fabs(b.back().beat - now) < 0.6, "while it plays each block carries the song's beat");
    if (n != x.size() || !(std::fabs(b.back().beat - now) < 0.6)) std::fprintf(stderr, "hear: beat %.3f, expected about %.3f\n", b.back().beat, now);
    fn::pr::Sing v;
    int heard = -1;
    v.onSound = [&](int p, float, bool on) { if (on) heard = p; };
    v.start(rate);
    size_t at = 0;
    for (auto& k : b) { v.feed(x.data() + at, k.frames, k.beat); at += (size_t)k.frames; }
    need(heard == 69, "Sing hears the A");
    e->stop();
    hear(false);
    x.clear(); b.clear();
    e->hearTake(x, b);
    x.clear();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    e->hearTake(x, b);
    need(x.empty(), "and it closes again");
    unsetenv("AL_NULL_INPUT_TONE");
  }
#endif
  std::printf("{\"ok\":%s,\"why\":\"%s\",\"engine\":\"%s\",\"beat\":%.3f,\"expected\":%.3f,\"meterLines\":%d,\"tracksMetered\":%d,"
              "\"loudest\":%.4f,\"cpu\":%.1f,\"audioFiles\":%d,\"warpRenderMs\":%.0f,\"load\":%s}\n",
              why.empty() ? "true" : "false", why.c_str(), e->name().c_str(), beat, want, meterLines, known, loudest, cpu, audio, warpMs,
              res.empty() ? "null" : ("{" + res + "}").c_str());
  e.reset();
  return why.empty() ? 0 : 1;
}
