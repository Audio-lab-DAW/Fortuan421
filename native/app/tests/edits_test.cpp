// Fortuan Native (task W2-C): edits reach 421Thalamus as the changed part only. A song through the linked engine (null
// device), played while it is edited: every kind of edit is timed and must take its own way (a value, a clip swap, a part), never
// a load of the whole song; the tracks an edit does not touch play on.
//   fortuan_native_edits_test <song.421>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>

#include "song/engine.h"
#include "song/song.h"

namespace {
using clk = std::chrono::steady_clock;
double ms(clk::time_point a) { return std::chrono::duration<double, std::milli>(clk::now() - a).count(); }
std::string field(const std::string& s, const std::string& k) {
  size_t p = s.find("\"" + k + "\":");
  if (p == std::string::npos) return "-";
  p += k.size() + 3;
  size_t e = p;
  int d = 0;
  for (; e < s.size(); ++e) { if (s[e] == '{' || s[e] == '[') ++d; if (s[e] == '}' || s[e] == ']') { if (!d) break; --d; } if (s[e] == ',' && !d) break; }
  return s.substr(p, e - p);
}
}  // namespace

int main(int argc, char** argv) {
  if (argc < 2) return 2;
  fn::song::Song s;
  std::string err;
  if (!s.open(argv[1], err)) { std::printf("open: %s\n", err.c_str()); return 1; }
  const std::string dir = (std::filesystem::temp_directory_path() / "fn-edits-test").string();
  std::filesystem::create_directories(dir);
  s.writeAudio(dir + "/audio", err);
  fn::song::useThalamus();
  auto e = fn::song::makeEngine();
  std::string res;
  int bad = 0;
  auto check = [&](bool ok, const std::string& what) { if (!ok) ++bad; std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str()); };
  auto send = [&](const char* what, const char* way, int kept = -1) {
    bool done = false;
    auto t = clk::now();
    fm::Value scene = s.sceneLive(48000, dir + "/audio");
    const double build = ms(t);
    t = clk::now();
    e->loadScene(scene, dir, false, [&](bool, std::string r) { done = true; res = r; });
    const double call = ms(t);
    while (!done && ms(t) < 60000) { e->poll(); std::this_thread::sleep_for(std::chrono::microseconds(200)); }
    std::printf("%-22s text %7.2f ms call %6.2f  answer after %8.2f ms  loadMs %s swapUs %s way %s kept %s gaps %s\n", what, build, call, ms(t), field(res, "loadMs").c_str(), field(res, "swapUs").c_str(),
                field(res, "way").c_str(), field(res, "kept").c_str(), field(res, "swapGaps").c_str());
    check(field(res, "way") == std::string("\"") + way + "\"", std::string(what) + ": goes the way '" + way + "'");
    if (kept >= 0) check(field(field(res, "kept"), "tracks") == std::to_string(kept), std::string(what) + ": " + std::to_string(kept) + " tracks play on");
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
  };
  send("first load", "whole");
  e->play(8);
  std::this_thread::sleep_for(std::chrono::milliseconds(600));
  send("nothing changed", "none");
  int mt = -1, at = -1;
  for (size_t i = 0; i < s.tracks.size(); ++i) for (auto& c : s.tracks[i].clips) { if (c.midi && mt < 0) mt = (int)i; if (!c.midi && at < 0) at = (int)i; }
  std::printf("tracks %zu, first notes %d, first audio %d\n", s.tracks.size(), mt, at);
  s.setTrackNum(1, "vol", 0.5); send("volume", "values");
  s.setTrackFlag(1, "mute", true); send("mute", "values");
  if (mt >= 0) { auto c = s.tracks[mt].clips[0]; s.moveClips({{c.id, c.start + 1, -1}}, false, false); send("move a note clip", "clips"); }
  if (at >= 0) { auto c = s.tracks[at].clips[0]; s.moveClips({{c.id, c.start + 1, -1}}, false, false); send("move an audio clip", "clips"); }
  const int n = (int)s.tracks.size();
  s.addFx(1, "delay", {}); send("add a device", "part", n);
  s.setFxOn(1, 0, false); send("device off", "part", n);
  s.deleteTrack(2); send("delete a track", "part", n - 1);
  s.moveTrack(1, 4, ""); send("move a track", "part", n - 1);
  const long long d0 = e->dropouts();
  std::printf("dropouts %lld\n", d0);
  e->stop();
  std::printf("%s\n", bad ? "FAILED" : "all checks passed");
  return bad ? 1 : 0;
}
