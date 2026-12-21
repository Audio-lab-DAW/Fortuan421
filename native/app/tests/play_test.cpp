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
  std::printf("{\"ok\":%s,\"why\":\"%s\",\"engine\":\"%s\",\"beat\":%.3f,\"expected\":%.3f,\"meterLines\":%d,\"tracksMetered\":%d,"
              "\"loudest\":%.4f,\"audioFiles\":%d,\"load\":%s}\n",
              why.empty() ? "true" : "false", why.c_str(), e->name().c_str(), beat, want, meterLines, known, loudest, audio,
              res.empty() ? "null" : ("{" + res + "}").c_str());
  e.reset();
  return why.empty() ? 0 : 1;
}
