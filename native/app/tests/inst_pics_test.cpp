// Fortuan Native: the instruments' pictures and presets in the whole app, heard through 421Thalamus.
//   fortuan_native_inst_pics_test --out DIR [--part K/N]     (exit 0 = every check passed)
// 1. The app with the real engine: a track per instrument, real pointer events on the picture's grab points, a preset from
//    the preset box, a click on a drum picture that must be heard.
// 2. Every preset of every instrument (part K of N) is exported for one note: it must sound, and not run away.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "ai/audio.h"
#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/inst_pics.h"
#include "devices/song_link.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  if (!ok) { std::printf("FAIL %s\n", what.c_str()); ++gFails; }
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string&, std::function<void(std::string)> done) override { done(""); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) std::printf("json: %s\n", e.c_str()); return v; }

// one track with this instrument and one note
Value songWith(const Value& inst, int pitch) {
  Value t = parse("{\"id\":\"t1\",\"name\":\"T\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"sends\":{},\"lanes\":[],"
                  "\"clips\":[{\"id\":\"c1\",\"name\":\"C\",\"start\":0,\"len\":4,\"off\":0,\"notes\":[{\"s\":0,\"l\":2,\"p\":" + std::to_string(pitch) + ",\"v\":0.9}]}]}");
  Value s = parse("{\"bpm\":120,\"master\":0}");
  return fm::objWith(s, fm::key("tracks"), fm::makeArr({fm::objWith(t, fm::key("inst"), inst)}));
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "inst-pics-out";
  int part = 0, parts = 1;
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--part") std::sscanf(argv[i + 1], "%d/%d", &part, &parts);
  }
  fs::create_directories(out + "/state");
  song::useThalamus(argv[0]);
  const auto& cat = dev::Catalog::get();

  if (part == 0) {  // ---- the app
    TestHost host;
    host.dir = out + "/state";
    auto app = std::make_unique<AppCore>(host, 0, false);
    const int W = 1440, H = 900;
    auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    double now = 0;
    auto settle = [&](double s) {
      for (double t = 0; t < s; t += 1 / 60.0) {
        now += 1 / 60.0;
        if (app->arrangement()) app->arrangement()->engine().poll();
        if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
        app->frameDone({2.0, -1, 16.7});
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
      }
    };
    settle(0.2);
    int drags = 0, picks = 0;
    for (auto& d : cat.instruments()) {
      const dev::InstPic* ip = dev::instPic(d.type);
      if (!ip) continue;
      const std::string file = out + "/one.421";
      {
        song::Song s;
        s.openValue(songWith(dev::newInst(d), 48), "One");
        std::string err;
        check(s.save(file, err), d.type + ": the song is saved " + err);
      }
      check(app->openSong(file), d.type + ": the app opens a song with it");
      app->showArrangement(true);
      app->showDevices(true);
      app->arrangement()->selectTrack(0);
      settle(0.5);
      auto* D = app->devicesDock();
      auto* p = D->chain()->panel("inst");
      check(p != nullptr, d.type + ": its panel shows");
      if (!p) continue;
      auto* S = app->arrangement()->song();
      auto inst = [&] { return S->value().get("tracks").at(0).get("inst"); };
      auto* pic = p->picture();
      auto hs = pic->handles();
      check(!hs.empty(), d.type + ": grab points");
      SkRect r = pic->winRect();
      for (size_t i = 0; i < hs.size(); ++i) {
        hs = pic->handles();
        if (i >= hs.size()) break;
        const auto& h = hs[i];
        const Value before = inst();
        const float x = r.left() + h.x, y = r.top() + h.y;
        const float dx = h.x > r.width() / 2 ? -14.f : 14.f, dy = h.y > r.height() / 2 ? -14.f : 14.f;
        app->pointer({PointerEvent::Move, x, y});
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        app->pointer({PointerEvent::Move, x + dx / 2, y + dy / 2, 0, 1, 0});
        settle(0.05);
        app->pointer({PointerEvent::Move, x + dx, y + dy, 0, 1, 0});
        settle(0.05);
        app->pointer({PointerEvent::Up, x + dx, y + dy, 0, 1, 0});
        settle(0.6);  // the song takes a live move once it rests
        check(fm::json::toText(before) != fm::json::toText(inst()), d.type + ": dragging '" + h.id + "' changes the song");
        ++drags;
      }
      if (d.presets.size() > 1) {
        p->applyPreset(1);
        settle(0.3);
        const Value I = inst(), want = d.presets[1].full;
        const fm::ObjRep* q = want.obj();
        bool same = q != nullptr;
        for (uint32_t i = 0; q && i < q->size(); ++i)
          same = same && fm::json::toText(I.get(fm::keyText(q->keyAt(i)))) == fm::json::toText(q->valAt(i));
        check(same, d.type + ": the preset is in the song");
        ++picks;
      }
      if (ip->hear) {  // a click on the picture plays the drum
        auto& E = app->arrangement()->engine();
        for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
        const float x = r.centerX() + 40, y = r.top() + 12;
        std::vector<std::pair<std::string, song::Meter>> m;
        E.meters(m);
        app->pointer({PointerEvent::Move, x, y});
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        float peak = 0;
        for (int i = 0; i < 40; ++i) {
          E.poll();
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
          m.clear();
          if (E.meters(m)) for (auto& [id, k] : m) if (id == "t1") peak = std::max({peak, (float)k.l, (float)k.r});
        }
        app->pointer({PointerEvent::Up, x, y, 0, 1, 0});
        check(peak > 0.01f, d.type + ": a click on its picture is heard (" + std::to_string(peak) + ")");
      }
      SkPixmap pm;
      SkFILEWStream f((out + "/app-" + d.type + ".png").c_str());
      if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
    }
    std::printf("     the app: %d grab points dragged, %d presets picked\n", drags, picks);
  }

  // ---- every preset, heard
  auto e = song::makeEngine();
  const std::string dir = out + "/thal" + std::to_string(part);
  fs::create_directories(dir);
  auto wait = [&](bool& done) { for (int i = 0; i < 20000 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::microseconds(500)); } };
  auto hear = [&](const Value& inst, int pitch, double& rms, double& top) {
    song::Song s;
    s.openValue(songWith(inst, pitch), "One");
    song::Engine::BounceJob j;
    j.scene = s.sceneJson(48000, "");
    j.out = dir + "/r.wav";
    j.to = 3;
    bool done = false, ok = false;
    std::string answer, er;
    e->bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; answer = r; });
    wait(done);
    ai::Audio au;
    if (!ok || !ai::readWav(j.out, au, er) || au.ch.empty()) { std::printf("  (%s %s)\n", answer.c_str(), er.c_str()); return false; }
    double q = 0;
    top = 0;
    for (float x : au.ch[0]) { q += x * x; top = std::max(top, (double)std::fabs(x)); if (!std::isfinite(x)) top = 1e9; }
    rms = std::sqrt(q / std::max<size_t>(1, au.ch[0].size()));
    return true;
  };
  {
    song::Song s;
    s.openValue(songWith(dev::newInst(*cat.inst("saw")), 48), "One");
    bool done = false, ok = false;
    e->load(s.sceneJson(48000, ""), dir, [&](bool o, std::string) { done = true; ok = o; });
    wait(done);
    check(ok, "421Thalamus loads the song");
  }
  int n = 0, heard = 0;
  for (auto& d : cat.instruments()) {
    if (!d.start.isObj()) continue;
    const bool drum = d.family == dev::Family::Drums || d.type == "vxkit";
    for (size_t i = 0; i <= d.presets.size(); ++i, ++n) {
      if (n % parts != part) continue;
      Value I = dev::newInst(d);
      std::string who = d.type + " new";
      if (i) {
        auto L = dev::devicesOfTrack(fm::objWith(parse("{}"), fm::key("inst"), I));
        L[0].apply(d, d.presets[i - 1]);
        I = dev::instValue(I, L[0]);
        who = d.type + "/" + d.presets[i - 1].id;
      }
      double rms = 0, top = 0;
      const bool ok = hear(I, drum ? 36 : 48, rms, top);
      ++heard;
      check(ok && rms > 1e-4 && top < 8, who + " sounds (level " + std::to_string(rms) + ", peak " + std::to_string(top) + ")");
    }
  }
  std::printf("     %d of %d sounds heard\n%d checks, %d failed\n", heard, n, gChecks, gFails);
  return gFails ? 1 : 0;
}
