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
#include "devices/drum_pads.h"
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
      if (ip->pads) continue;  // the Drum kit: below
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
    {  // the Drum kit: its pads, their dials, the Kick designer inside one, a slice of the song's own audio
      const std::string file = out + "/kit.421";
      {
        song::Song s;
        s.openValue(songWith(dev::newInst(*cat.inst("drums")), 36), "Kit");
        std::string err;
        check(s.save(file, err), "kit: saved " + err);
      }
      check(app->openSong(file), "kit: opens");
      app->showArrangement(true);
      app->showDevices(true);
      app->arrangement()->selectTrack(0);
      settle(0.5);
      auto* D = app->devicesDock();
      auto* S = app->arrangement()->song();
      auto& E = app->arrangement()->engine();
      auto kit = [&] { return S->value().get("tracks").at(0).get("inst"); };
      auto pad = [&](int i) { return kit().get("pads").at((size_t)i); };
      auto panel = [&] { return D->chain()->panel("inst"); };
      auto ready = [&] { settle(0.7); for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02); };
      auto cell = [&](int i, bool mute) {  // the middle of a pad, or its M
        const SkRect r = panel()->picture()->winRect();
        for (float y = 1; y < r.height(); y += 2)
          for (float x = 1; x < r.width(); x += 2) {
            bool m = false;
            if (dev::pads::hit(SkSize::Make(r.width(), r.height()), {x, y}, m) == i && m == mute) return SkPoint{r.left() + x + 5, r.top() + y + 5};
          }
        return SkPoint{0, 0};
      };
      auto click = [&](SkPoint q) {  // and the loudest the track gets in the next 0.4 s
        std::vector<std::pair<std::string, song::Meter>> m;
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        E.meters(m);
        app->pointer({PointerEvent::Move, q.x(), q.y()});
        app->pointer({PointerEvent::Down, q.x(), q.y(), 0, 1, 0});
        float peak = 0;
        for (int i = 0; i < 40; ++i) {
          E.poll();
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
          m.clear();
          if (E.meters(m)) for (auto& [id, k] : m) if (id == "t1") peak = std::max({peak, (float)k.l, (float)k.r});
        }
        app->pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0});
        return peak;
      };
      ready();
      check(panel() != nullptr && panel()->picture()->inst(), "kit: its panel shows the pads");
      for (int i = 0; i < 16; ++i) {
        const float k = click(cell(i, false));
        check(k > 0.003f, "kit: pad " + std::to_string(i + 1) + " is heard (" + std::to_string(k) + ")");
        check(dev::pads::selected(panel()->state()) == i, "kit: a click selects pad " + std::to_string(i + 1));
      }
      // mute the snare
      click(cell(2, true));
      ready();
      check(pad(2).get("mute").boolean(), "kit: M mutes the pad in the song");
      const float silent = click(cell(2, false));
      check(silent < 0.001f, "kit: a muted pad is silent (" + std::to_string(silent) + ")");
      click(cell(2, true));
      ready();
      check(!pad(2).get("mute").boolean() && click(cell(2, false)) > 0.003f, "kit: M again and it sounds");
      // a dial of the selected pad moves that pad only, at once
      const float full = click(cell(2, false));
      panel()->setValue("pad:lvl", 0.1);
      const float low = click(cell(2, false));
      check(low < full * 0.4f, "kit: the Level dial is heard at once (" + std::to_string(low) + " after " + std::to_string(full) + ")");
      settle(0.7);
      check(std::fabs(pad(2).get("lvl").num() - 0.1) < 1e-9 && std::fabs(pad(3).get("lvl").num() - 0.8) < 1e-9, "kit: the Level is that pad's alone");
      check(!kit().find("pad:lvl") && !kit().find("pad:type"), "kit: nothing of the panel leaks into the song");
      SkPixmap pm;
      auto png = [&](const char* n) { SkFILEWStream f((out + "/" + n).c_str()); if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {}); };
      png("app-kit.png");
      auto press = [&](const std::string& what) {  // a button of the kit's panel, by a real click
        std::function<ui::View*(ui::View*)> find = [&](ui::View* v) -> ui::View* {
          if (v->hidden()) return nullptr;
          if (v->describe() == what && v->canFocus()) return v;
          for (auto& k : v->children()) if (auto* f = find(k.get())) return f;
          return nullptr;
        };
        ui::View* b = find(panel());
        check(b != nullptr, "kit: the button '" + what + "' shows");
        if (!b) return;
        const SkRect r = b->winRect();
        app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
        app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
        app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 1, 0});
        settle(0.2);
      };
      press("Snare  D3");  // rename it
      { TextEvent te; te.utf8 = "Boom"; app->text(te); }
      app->key({true, false, Key::Enter, 0});
      ready();
      check(std::string(pad(2).get("name").str()).find("Boom") != std::string::npos, "kit: the pad is renamed (" + std::string(pad(2).get("name").str()) + ")");
      // a Kick designer inside the first pad
      {
        press("+ Kick designer");
        ready();
        auto* kd = D->chain()->panel("kd");
        check(kd && kd->state().pad == 0, "kit: the pad's Kick designer stands beside the kit");
        if (kd) {
          const float a0 = click(cell(0, false));
          kd->setValue("len", 0.9);
          settle(0.7);
          check(a0 > 0.01f && std::fabs(pad(0).get("k").get("len").num() - 0.9) < 1e-9, "kit: its Length dial is kept in the pad (" + std::to_string(a0) + ")");
          kd->applyPreset(1);
          ready();
          check(pad(0).get("k").get("start").num() == cat.inst("kick")->presets[1].full.get("start").num(), "kit: its presets go into the pad");
        }
        png("app-kit-kick.png");
        press("Default kit");
        ready();
        check(pad(2).get("name").str() == "Snare" && !D->chain()->panel("kd"), "kit: Default kit puts the pads back");
        press("+ Kick designer");
        ready();
        D->remove("kd");
        ready();
        check(!D->chain()->panel("kd") && pad(0).get("type").str() == "kick", "kit: removing it leaves a plain kick");
      }
      // a slice of the song's own audio
      {
        std::vector<float> tone(24000);
        for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.5f * std::sin(0.05f * (float)i);
        std::string err;
        const std::string buf = S->addAudio(tone, tone, 48000, err);
        check(!buf.empty(), "kit: audio added " + err);
        Value ps = kit().get("pads");
        std::vector<Value> xs;
        for (size_t i = 0; i < ps.size(); ++i)
          xs.push_back(i ? ps.at(i) : parse("{\"type\":\"smp\",\"name\":\"Slice 1\",\"buf\":\"" + buf + "\",\"s\":0,\"e\":0.4,\"mute\":false,\"tune\":0,\"dec\":1,\"tone\":0.5,\"lvl\":0.8,\"pan\":0}"));
        S->setTrackDevices(0, "inst", fm::objWith(kit(), fm::key("pads"), fm::makeArr(std::move(xs))), false);
        app->arrangement()->edited(true);
        D->setTracks(S->value().get("tracks"));
        ready();
        const float k = click(cell(0, false));
        check(k > 0.05f, "kit: a pad plays its slice of a recording (" + std::to_string(k) + ")");
      }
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
