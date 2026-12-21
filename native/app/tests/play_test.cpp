// Fortuan Native (task NUI stage 6): a song through the linked 421Thalamus (the window app's engine link), headless.
//   fortuan_native_play_test <song.421|.audiolab> [seconds=2]
// Loads the song's scene into the in-process engine (null device on Linux CI), plays, and checks that the playhead
// moves at the song's tempo and that meters come for the song's tracks. Prints one JSON line; exit 0 = all held.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <thread>

#include "song/engine.h"
#include "song/song.h"

int main(int argc, char** argv) {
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
  std::printf("{\"ok\":%s,\"why\":\"%s\",\"engine\":\"%s\",\"beat\":%.3f,\"expected\":%.3f,\"meterLines\":%d,\"tracksMetered\":%d,"
              "\"loudest\":%.4f,\"audioFiles\":%d,\"warpRenderMs\":%.0f,\"load\":%s}\n",
              why.empty() ? "true" : "false", why.c_str(), e->name().c_str(), beat, want, meterLines, known, loudest, audio, warpMs,
              res.empty() ? "null" : ("{" + res + "}").c_str());
  e.reset();
  return why.empty() ? 0 : 1;
}
