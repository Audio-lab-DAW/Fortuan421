// Fortuan Native (task NGP8): the features that needed 421Thalamus first: racks, the Pitch tool, MIDI clock and time code,
// recording the computer's own sound.
//   fortuan_native_ngp8_test --out DIR [--song FILE]      (exit 0 = every check passed)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkSurface.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "song/song.h"
#include "../../engine/core/graph.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  std::vector<std::string> nextOpen;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(nextOpen); }
  void saveFileDialog(const std::string& suggested, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(suggested).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; fm::json::read(t, v, e); return v; }

// a rack (or any device) run on a sine through the engine's own chain: the output's peak per channel
struct Run { double l = 0, r = 0; bool ok = false; };
Run runChain(const std::string& type, const std::string& pJson, const std::function<void(al::Chain&)>& between = nullptr) {
  Run o;
  al::RenderContext ctx;
  ctx.sampleRate = 48000;
  al::Chain ch(ctx);
  al::JValue p; std::string err;
  if (!al::parseJson(pJson, p, err)) return o;
  if (!ch.add(type, p, err)) { std::printf("  (%s)\n", err.c_str()); return o; }
  std::vector<float> L(512), R(512);
  for (int b = 0; b < 40; ++b) {
    if (b == 20 && between) between(ch);
    for (int i = 0; i < 512; ++i) { const double t = (b * 512 + i) / 48000.0; L[(size_t)i] = R[(size_t)i] = (float)(0.25 * std::sin(2 * 3.14159265358979 * 220 * t)); }
    ctx.currentFrame = b * 512.0;
    ch.process(L.data(), R.data(), 512);
    if (b == 19 || b == 39) {
      double l = 0, r = 0;
      for (int i = 0; i < 512; ++i) { l = std::max(l, (double)std::fabs(L[(size_t)i])); r = std::max(r, (double)std::fabs(R[(size_t)i])); }
      o.l = l; o.r = r;
      if (b == 19 && between) { o.ok = true; }
    }
  }
  o.ok = true;
  return o;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "ngp8-out", songPath = std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--song" && i + 1 < argc) songPath = argv[++i];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const auto t0 = std::chrono::steady_clock::now();

  // ---- racks in 421Thalamus (native/engine/core/dev_rack.h)
  {
    const double in = 0.25;
    Run a = runChain("ftrack", "{\"ch\":[]}");
    check(a.ok && std::fabs(a.l - in) < 1e-3, "a rack with no chains passes its input (" + std::to_string(a.l) + ")");
    Run b = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[]},{\"id\":\"b\",\"g\":0,\"fx\":[]}]}");
    check(b.ok && std::fabs(b.l - 2 * in) < 2e-3 && std::fabs(b.r - 2 * in) < 2e-3, "two empty chains add up: twice the input (" + std::to_string(b.l) + ")");
    Run c = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[]},{\"id\":\"b\",\"g\":0,\"m\":true,\"fx\":[]}]}");
    check(std::fabs(c.l - in) < 2e-3, "a muted chain is silent");
    Run d = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[]},{\"id\":\"b\",\"g\":-6.0206,\"s\":true,\"fx\":[]}]}");
    check(std::fabs(d.l - in / 2) < 2e-3, "solo plays only the soloed chain, at its level (" + std::to_string(d.l) + ")");
    Run e = runChain("ftrack", "{\"out\":-6.0206,\"ch\":[{\"id\":\"a\",\"g\":0,\"pan\":1,\"fx\":[]}]}");
    check(e.l < 1e-4 && std::fabs(e.r - in) < 3e-3, "pan right and the rack's output: the left side empty (" + std::to_string(e.l) + " / " + std::to_string(e.r) + ")");
    Run f = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"g\":0,\"fx\":[{\"id\":\"u\",\"type\":\"util\",\"on\":true,\"p\":{\"gain\":-6.0206}}]}]}");
    Run f0 = runChain("util", "{\"gain\":-6.0206}");
    check(f.ok && f0.ok && std::fabs(f.l - f0.l) < 1e-4, "a chain runs its devices (Utility in a rack = Utility alone: " + std::to_string(f.l) + " / " + std::to_string(f0.l) + ")");
    const std::string mapped = "{\"m1\":0,\"mm\":[{\"d\":\"u\",\"k\":\"gain\",\"m\":1,\"lo\":0,\"hi\":1,\"s\":[-24,0,0]}],"
                               "\"ch\":[{\"id\":\"a\",\"fx\":[{\"id\":\"u\",\"type\":\"util\",\"p\":{\"gain\":0}}]}]}";
    Run g0 = runChain("ftrack", mapped);
    Run g1 = runChain("ftrack", mapped, [](al::Chain& ch) { al::JValue v; std::string e; al::parseJson("{\"m1\":100}", v, e); ch.slot(0).dev->set(v); });
    check(g0.l < in * 0.1 && std::fabs(g1.l - in) < 3e-3, "macro 1 moves the mapped knob, live too (Utility gain -24 dB -> 0 dB: " + std::to_string(g0.l) + " -> " + std::to_string(g1.l) + ")");
    Run h = runChain("ftrack", "{\"ch\":[{\"id\":\"a\",\"fx\":[{\"id\":\"x\",\"type\":\"duck\"},{\"id\":\"y\",\"type\":\"arp\"},{\"id\":\"z\",\"type\":\"ftrack\"}]}]}");
    check(h.ok && std::fabs(h.l - in) < 2e-3, "the Ducker, MIDI devices and racks inside racks are left out");
  }

  // ---- racks in the song (rest/racks.cpp)
  {
    Value fx = parse("[{\"id\":\"i1\",\"type\":\"chord\",\"on\":true,\"p\":{}},{\"id\":\"c1\",\"type\":\"comp\",\"on\":true,\"p\":{}},"
                     "{\"id\":\"d1\",\"type\":\"duck\",\"on\":true,\"p\":{}},{\"id\":\"e1\",\"type\":\"delay\",\"on\":true,\"p\":{}}]");
    int moved = 0;
    Value w = rest::rackWrap(fx, "r1", &moved);
    check(moved == 2 && w.size() == 3 && std::string(w.at(1).get("type").str()) == "ftrack" &&
          w.at(1).get("p").get("ch").at(0).get("fx").size() == 2 && std::string(w.at(1).get("p").get("ch").at(0).get("n").str()) == "Chain 1",
          "Put the effects in a rack: Compressor and Echo become chain 1, the Chord device and the Ducker stay");
    Value p = parse("{\"m1\":50,\"ch\":[{\"id\":\"c\",\"fx\":[{\"id\":\"old\",\"type\":\"comp\",\"p\":{}}]}],\"mm\":[{\"d\":\"old\",\"k\":\"ratio\",\"m\":1}]}");
    Value q = rest::rackFresh(p);
    const std::string nid(q.get("ch").at(0).get("fx").at(0).get("id").str());
    check(nid != "old" && std::string(q.get("mm").at(0).get("d").str()) == nid && q.get("m1").num() == 50, "a saved rack gets new ids; the macro follows its device");
    Value m = rest::rackMap("x", "comp", "ratio", 2, 0, 1);
    check(m.get("s").size() == 3 && m.get("s").at(1).num() == 20, "a macro mapping carries the knob's range for 421Thalamus");
  }

  TestHost host;
  host.dir = out + "/state";
  const int W = 1280, H = 800;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  };
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto& R = app->frame().cmds;
  auto& P = app->frame().prefs;
  for (const char* id : {"fx.rack", "fx.rackPreset", "fx.rackPanel"}) check(R.find(id) != nullptr, std::string("command ") + id);
  check(app->openSong(songPath), "the song opens");
  settle(0.4);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  if (!S) return 1;

  // ---- racks through the commands
  {
    int t = -1;
    for (int i = 0; i < (int)S->tracks.size() && t < 0; ++i) {
      Value fx = S->trackValue(i).get("fx");
      int ok = 0;
      for (size_t k = 0; k < fx.size(); ++k) ok += rest::rackDeviceOk(std::string(fx.at(k).get("type").str())) ? 1 : 0;
      if (ok >= 1 && !S->tracks[(size_t)i].bus) t = i;
    }
    check(t >= 0, "a track with effects");
    if (t >= 0) {
      A->selectTrack(t);
      const size_t n0 = S->trackValue(t).get("fx").size();
      R.run("fx.rack");
      settle(0.1);
      Value fx = S->trackValue(t).get("fx");
      int rk = -1;
      for (size_t k = 0; k < fx.size(); ++k) if (std::string(fx.at(k).get("type").str()) == "ftrack") rk = (int)k;
      check(rk >= 0 && fx.size() < n0 + 1, "fx.rack: the track's effects are in a rack (" + std::to_string(n0) + " -> " + std::to_string(fx.size()) + " slots)");
      const std::string sc = S->sceneJson(48000, "");
      check(sc.find("\"ftrack\"") != std::string::npos, "the scene sends the rack to 421Thalamus as one device");
      R.run("fx.rackPanel");
      settle(0.2);
      check(rest::findSheet("rack") != nullptr, "the Rack window opens");
      S->undo();
      settle(0.1);
      check(S->trackValue(t).get("fx").size() == n0, "one undo puts the effects back");
      P.set("rack.presets", frame::Json(std::string("[{\"id\":\"p\",\"n\":\"Wide\",\"p\":{\"ch\":[{\"id\":\"a\",\"fx\":[{\"id\":\"q\",\"type\":\"chorus\",\"p\":{}}]},{\"id\":\"b\",\"fx\":[]}]}}]")));
      check(rest::rackAddPreset(*app, t, parse(P.text("rack.presets")).at(0)) && S->trackValue(t).get("fx").size() == n0 + 1,
            "Add a saved rack: a rack with its two chains at the end of the track");
    }
  }

  const double ms_ = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  app.reset();
  std::printf("%d checks, %d failed, %.1f s\n", gChecks, gFails, ms_ / 1000);
  return gFails ? 1 : 0;
}
