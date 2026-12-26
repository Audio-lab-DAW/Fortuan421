// Fortuan Native: the instruments' pictures and presets in the whole app, heard through 421Thalamus.
//   fortuan_native_inst_pics_test --out DIR [--part K/N] [--only wheel]     (exit 0 = every check passed)
// 1. The app with the real engine: a track per instrument, real pointer events on the picture's grab points, a preset from
//    the preset box, a click on a drum picture that must be heard.
// 2. Every preset of every instrument (part K of N) is exported for one note: it must sound, and not run away.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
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
#include "devices/mouth_kit.h"
#include "devices/preset_wheel.h"
#include "devices/song_link.h"
#include "files/files.h"
#include "files/voice_in.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "../engine/core/canvas_pic.h"
#include "platform/fontmgr.h"
#include "scene.h"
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
  std::string file;  // what "Load a file" picks
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(file.empty() ? std::vector<std::string>{} : std::vector<std::string>{file}); }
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

// an on / off box is a yes / no in the song; old presets wrote some as 1 / 0
bool sameSetting(const Value& a, const Value& b) {
  auto num = [](const Value& v) { return v.isBool() ? Value::num(v.boolean() ? 1 : 0) : v; };
  return fm::json::toText(a.isBool() || b.isBool() ? num(a) : a) == fm::json::toText(a.isBool() || b.isBool() ? num(b) : b);
}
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
  std::string only, wheelInst = "acen";
  for (int i = 1; i + 1 < argc; i += 2) {
    std::string a = argv[i];
    if (a == "--out") out = argv[i + 1];
    else if (a == "--part") std::sscanf(argv[i + 1], "%d/%d", &part, &parts);
    else if (a == "--only") only = argv[i + 1];  // "wheel": only the preset picker's checks of part 0, "canvas": Canvas's
    else if (a == "--wheel-inst") wheelInst = argv[i + 1];  // the instrument under the picker's checks, for pictures with long groups ("venom", "wtab")
  }
  { std::error_code ec; if (!part) fs::remove_all(out + "/state", ec); }  // own presets of an earlier run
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
    auto openSong = [&](const std::string& f) {  // and closes the song before it: the app keeps seven open
      const bool ok = app->openSong(f);
      while (ok && app->tabCount() > 1 && app->closeTab(app->tab() ? 0 : 1, AppCore::Close::Keep)) {}
      return ok;
    };
    int drags = 0, picks = 0;
    for (auto& d : cat.instruments()) {
      if (!only.empty()) break;
      const dev::InstPic* ip = dev::instPic(d.type);
      if (!ip) continue;
      const std::string file = out + "/one-" + d.type + ".421";
      {
        song::Song s;
        s.openValue(songWith(dev::newInst(d), 48), "One");
        std::string err;
        check(s.save(file, err), d.type + ": the song is saved " + err);
      }
      check(openSong(file), d.type + ": the app opens a song with it");
      app->showArrangement(true);
      check(app->arrangement()->song()->value().get("tracks").at(0).get("inst").get("preset").str() == d.type, d.type + ": its own song");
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
      check(!hs.empty() || d.type == "vxkit" || d.type == "cortex", d.type + ": grab points");  // pads only; one model has nothing to mix
      SkRect r = pic->winRect();
      for (size_t i = 0; i < hs.size(); ++i) {
        hs = pic->handles();
        if (i >= hs.size()) break;
        const auto& h = hs[i];
        const Value before = inst();
        const float x = r.left() + h.x, y = r.top() + h.y;
        const dev::ParamDef* bar = h.look == dev::PicHandle::Thumb && h.keys.size() == 1 ? d.param(h.keys[0]) : nullptr;  // a slider: away from the end it stands at
        const bool left = bar ? bar->toNorm(p->state().get(d, bar->k)) > 0.5 : h.x > r.width() / 2;
        const float dx = left ? -14.f : 14.f, dy0 = h.y > r.height() / 2 ? -14.f : 14.f;
        const dev::ParamDef* q0 = h.look == dev::PicHandle::Box && h.keys.size() == 1 ? d.param(h.keys[0]) : nullptr;
        const float dy = !q0 ? dy0 : q0->toNorm(p->state().get(d, q0->k)) > 0.5 ? 14.f : -14.f;  // away from the end it stands at
        app->pointer({PointerEvent::Move, x, y});
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        app->pointer({PointerEvent::Move, x + dx / 2, y + dy / 2, 0, 1, 0});
        settle(0.05);
        app->pointer({PointerEvent::Move, x + dx, y + dy, 0, 1, 0});
        settle(0.05);
        app->pointer({PointerEvent::Up, x + dx, y + dy, 0, 1, 0});
        settle(0.6);  // the song takes a live move once it rests
        if (h.view) check(fm::json::toText(before) == fm::json::toText(inst()), d.type + ": dragging '" + h.id + "' leaves the song alone");
        else check(fm::json::toText(before) != fm::json::toText(inst()), d.type + ": dragging '" + h.id + "' changes the song");
        ++drags;
      }
      if (d.presets.size() > 1) {
        p->applyPreset(1);
        settle(0.3);
        const Value I = inst(), want = d.presets[1].full;
        const fm::ObjRep* q = want.obj();
        bool same = q != nullptr;
        for (uint32_t i = 0; q && i < q->size(); ++i)
          if (!sameSetting(I.get(fm::keyText(q->keyAt(i))), q->valAt(i))) {
            same = false;
            std::printf("     %s: %s is %s, not %s\n", d.type.c_str(), std::string(fm::keyText(q->keyAt(i))).c_str(), fm::json::toText(I.get(fm::keyText(q->keyAt(i)))).c_str(), fm::json::toText(q->valAt(i)).c_str());
          }
        check(same, d.type + ": the preset is in the song");
        ++picks;
      }
      if (ip->hear) {  // a click on the picture plays the drum
        auto& E = app->arrangement()->engine();
        for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
        SkPoint free{r.centerX() + 40, r.top() + 12};
        if (d.type == "vxsyn") free = {r.centerX(), r.centerY()};               // a row
        if (d.type == "vxkit") free = {r.left() + 50, r.top() + 60};            // a pad
        if (d.type == "acen") free = {r.centerX(), r.top() + r.height() * .57f};  // the dome
        if (d.type == "cortex") free = {r.right() - 30, r.centerY()};           // beside the map
        const float x = free.x(), y = free.y();
        std::vector<std::pair<std::string, song::Meter>> m;
        E.meters(m);
        app->pointer({PointerEvent::Move, x, y});
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        float peak = 0;
        for (int i = 0; i < 80; ++i) {
          if (i == 40) app->pointer({PointerEvent::Up, x, y, 0, 1, 0});  // some are heard when the hit point is let go
          E.poll();
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
          m.clear();
          if (E.meters(m)) for (auto& [id, k] : m) if (id == "t1") peak = std::max({peak, (float)k.l, (float)k.r});
        }
        check(peak > 0.01f, d.type + ": a click on its picture is heard (" + std::to_string(peak) + ")");
      }
      SkPixmap pm;
      SkFILEWStream f((out + "/app-" + d.type + ".png").c_str());
      if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
    }
    if (only.empty()) {  // Psy Bass's roll: the switch, the ready-made patterns, triplets, the step grid; a held note is heard step by step
      const std::string file = out + "/roll.421";
      {
        song::Song s;
        s.openValue(songWith(dev::newInst(*cat.inst("psyb")), 33), "Roll");
        std::string err;
        check(s.save(file, err), "roll: saved " + err);
      }
      check(openSong(file), "roll: opens");
      app->showArrangement(true);
      app->showDevices(true);
      app->arrangement()->selectTrack(0);
      settle(0.5);
      auto inst = [&] { return app->arrangement()->song()->value().get("tracks").at(0).get("inst"); };
      auto text = [&](const char* k) { return std::string(inst().get(k).str()); };
      auto* panel = app->devicesDock()->chain()->panel("inst");
      auto click = [&](SkPoint q) {
        app->pointer({PointerEvent::Move, q.x(), q.y()});
        app->pointer({PointerEvent::Down, q.x(), q.y(), 0, 1, 0});
        app->pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0});
        settle(0.4);
      };
      auto press = [&](const std::string& what) {
        std::function<ui::View*(ui::View*)> find = [&](ui::View* v) -> ui::View* {
          if (v->hidden()) return nullptr;
          if (v->describe() == what && v->canFocus()) return v;
          for (auto& k : v->children()) if (auto* f = find(k.get())) return f;
          return nullptr;
        };
        ui::View* b = find(panel);
        check(b != nullptr, "roll: there is a button " + what);
        if (b) click({b->winRect().centerX(), b->winRect().centerY()});
      };
      auto png = [&](const char* n) { SkPixmap pm; SkFILEWStream f((out + "/" + n).c_str()); if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {}); };
      check(!inst().get("pon").boolean(), "roll: off in a new Psy Bass");
      press("Roll");
      press("Roll on");
      check(inst().get("pon").isBool() && inst().get("pon").boolean(), "roll: switched on");
      const SkRect r = panel->picture()->winRect();
      auto cell = [&](int i, bool oct, int bar = 16) { return SkPoint{r.left() + 14 + (r.width() - 28) * (i + .5f) / bar, oct ? r.bottom() - 26 : r.top() + std::round(r.height() * .56f) + 32}; };
      click(cell(0, false));
      check(text("pat") == "1111011101110111" && text("ppk") == "own", "roll: a click turns a step on " + text("pat") + " " + text("ppk"));
      click(cell(2, false));
      click(cell(3, true));
      check(text("pat") == "1121011101110111" && text("poc") == "000+000000000000", "roll: a click on a step that is on accents it, one below it moves it an octave up " + text("pat") + " " + text("poc"));
      settle(0.5);
      png("app-roll-own.png");
      click(cell(2, false));
      click(cell(2, false));
      click(cell(3, true));
      click(cell(3, true));
      click(cell(0, false));
      click(cell(0, false));
      check(text("pat") == "0111011101110111" && text("poc") == "0000000000000000" && text("ppk") == "kbbb", "roll: the steps of a ready-made roll carry its name again " + text("pat") + " " + text("poc") + " " + text("ppk"));
      check(panel->picture()->handles().size() == 1, "roll: the Gate can still be dragged in the picture");
      dev::DeviceState st = panel->state();
      st.s["ppk"] = "trip";
      check(dev::psyRollPicked(st, "c:ppk") && st.s["pat"] == "011011011011" && st.s["pdv"] == "3", "roll: Triplet brings its steps");
      st.s["pdv"] = "4";
      check(dev::psyRollPicked(st, "c:pdv") && st.s["ppk"] == "kbbb" && st.s["pat"] == "0111011101110111", "roll: back to 16ths");
      check(!dev::psyRollPicked(st, "c:pdv") && !dev::psyRollPicked(st, "c:rt"), "roll: nothing else moves the steps");
      {  // the note lasts two beats: without the roll it is over long before the second beat's steps
        auto& E = app->arrangement()->engine();
        for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
        auto later = [&] {
          E.play(0);
          const auto t0 = std::chrono::steady_clock::now();
          float peak = 0;
          bool first = true;
          std::vector<std::pair<std::string, song::Meter>> m;
          for (double t = 0; t < 0.95; t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count()) {
            settle(0.016);
            m.clear();
            if (t < 0.7 || !E.meters(m)) continue;
            if (!first) for (auto& [id, k] : m) if (id == "t1") peak = std::max({peak, (float)k.l, (float)k.r});
            first = false;  // the first one still holds everything since the last look
          }
          E.stop();
          settle(0.3);
          return peak;
        };
        const float with = later();
        press("Roll on");
        check(!inst().get("pon").boolean(), "roll: switched off");
        const float without = later();
        check(with > 0.02f && without < 0.002f, "roll: a held note is heard as steps (" + std::to_string(with) + ", " + std::to_string(without) + " without)");
      }
    }
    if (only.empty()) {  // Orbit: a click drops a ball, a drag throws it, the wheel changes its mass, the right button takes it away
      const std::string file = out + "/orbit.421";
      {
        song::Song s;
        s.openValue(songWith(dev::newInst(*cat.inst("orb")), 48), "Orbit");
        std::string err;
        check(s.save(file, err), "orbit: saved " + err);
      }
      check(openSong(file), "orbit: opens");
      app->showArrangement(true);
      app->showDevices(true);
      app->arrangement()->selectTrack(0);
      settle(0.5);
      auto* S = app->arrangement()->song();
      auto inst = [&] { return S->value().get("tracks").at(0).get("inst"); };
      auto* panel = app->devicesDock()->chain()->panel("inst");
      auto* pic = panel->picture();
      const SkRect r = pic->winRect();
      const auto star = pic->handles().at(0);
      const float x = r.left() + star.x - 40, y = r.top() + star.y - 52;
      const int n0 = (int)inst().get("num").num();
      auto drag = [&](float dx, float dy) {
        app->pointer({PointerEvent::Move, x, y});
        app->pointer({PointerEvent::Down, x, y, 0, 1, 0});
        if (dx || dy) app->pointer({PointerEvent::Move, x + dx, y + dy, 0, 1, 0});
        settle(0.1);
        if (dx || dy) {
          SkPixmap pm;
          SkFILEWStream f((out + "/app-orbit-throw.png").c_str());
          if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
        }
        app->pointer({PointerEvent::Up, x + dx, y + dy, 0, 1, 0});
        settle(0.7);
      };
      drag(0, 0);
      check((int)inst().get("num").num() == n0 + 1 && inst().get("balls").at((size_t)n0).size() == 3, "orbit: a click drops a ball " + fm::json::toText(inst().get("balls")));
      drag(30, 10);
      const Value b = inst().get("balls").at((size_t)n0 + 1);
      check((int)inst().get("num").num() == n0 + 2 && b.size() == 5 && b.at(3).num() > 0 && b.at(4).num() < 0, "orbit: a drag throws one " + fm::json::toText(b));
      // where the drawn balls are, found with the wheel
      SkPoint at{0, 0};
      for (float v = 20; v < r.height() - 40 && !at.x(); v += 4)
        for (float u = star.x - 80; u < star.x + 80 && !at.x(); u += 4) {
          ScrollEvent w;
          w.x = r.left() + u; w.y = r.top() + v; w.dy = 1;
          app->pointer({PointerEvent::Move, w.x, w.y});
          app->scroll(w);
          if (panel->state().nest.count("bm")) at = {w.x, w.y};
        }
      settle(0.7);
      double most = 0;
      for (size_t i = 0; i < inst().get("bm").size(); ++i) most = std::max(most, inst().get("bm").at(i).num());
      check(at.x() > 0 && most > 1, "orbit: the wheel makes a ball heavier " + fm::json::toText(inst().get("bm")));
      app->pointer({PointerEvent::Down, at.x(), at.y(), 1, 1, 0});
      app->pointer({PointerEvent::Up, at.x(), at.y(), 1, 1, 0});
      settle(0.7);
      check((int)inst().get("num").num() == n0 + 1, "orbit: the right button takes a ball away " + fm::json::toText(inst().get("balls")));
      while (S->canUndo()) app->arrangement()->undo();
      check((int)inst().get("num").num() == n0 && !inst().find("balls"), "orbit: undo goes all the way back");
    }
    if (only.empty()) {  // the Drum kit: its pads, their dials, the Kick designer inside one, a slice of the song's own audio
      const std::string file = out + "/kit.421";
      {
        song::Song s;
        s.openValue(songWith(dev::newInst(*cat.inst("drums")), 36), "Kit");
        std::string err;
        check(s.save(file, err), "kit: saved " + err);
      }
      check(openSong(file), "kit: opens");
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
      auto menu = [&](const std::string& what) {  // an entry of the menu that is open
        std::function<ui::View*(ui::View*)> find = [&](ui::View* v) -> ui::View* {
          if (v->describe() == what) return v;
          for (auto& k : v->children()) if (auto* f = find(k.get())) return f;
          return nullptr;
        };
        ui::View* top = app->ui().topLayer();
        ui::View* b = top ? find(top) : nullptr;
        check(b != nullptr, "kit: the menu has '" + what + "'");
        if (!b) return;
        const SkRect r = b->winRect();
        app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
        app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
        app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 1, 0});
        settle(0.7);
      };
      press("Choke: Hats only");
      menu("Group 2");
      ready();
      check(pad(2).get("chk").str() == "2" && !pad(3).get("chk").isStr() && !kit().find("pad:chk"), "kit: Choke is that pad's alone");
      png("app-kit-choke.png");
      press("Choke: Group 2");
      menu("Hats only");
      ready();
      check(!pad(2).get("chk").isStr() && pad(2).get("name").str() == "Snare", "kit: Hats only leaves nothing behind in the song");
      press("Snare  D1");  // rename it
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
          D->chain()->reveal("inst");  // the new device came into view as a whole: back to the pads
          settle(0.2);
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
    if (only.empty() || only == "wheel") {  // the preset wheel over a playing song: real clicks and keys (devices/preset_wheel.h)
      const std::string file = out + "/wheel.421";
      {
        std::string notes;  // 16ths, and a second track with a held note under a compressor
        for (int i = 0; i < 256; ++i) notes += std::string(i ? "," : "") + "{\"s\":" + std::to_string(i * 0.25) + ",\"l\":0.2,\"p\":40,\"v\":0.9}";
        const std::string head = "[{\"id\":\"c1\",\"name\":\"C\",\"start\":0,\"len\":64,\"off\":0,\"notes\":[";
        const auto* under = cat.inst(wheelInst);
        check(under != nullptr, "wheel: the instrument " + wheelInst + " exists");
        if (!under) under = cat.inst("acen");
        Value v = songWith(dev::newInst(*under), 40);
        Value t = fm::objWith(v.get("tracks").at(0), fm::key("clips"), parse(head + notes + "]}]"));
        Value u = fm::objWith(fm::objWith(t, fm::key("id"), Value::str("t2")), fm::key("inst"), parse("{\"preset\":\"saw\"}"));
        u = fm::objWith(u, fm::key("fx"), parse("[{\"id\":\"f1\",\"type\":\"comp\",\"on\":true,\"p\":{}}]"));
        u = fm::objWith(u, fm::key("clips"), parse(head + "{\"s\":0,\"l\":64,\"p\":40,\"v\":0.9}]}]"));
        song::Song s;
        s.openValue(fm::objWith(v, fm::key("tracks"), fm::makeArr({t, u})), "Wheel");
        std::string err;
        check(s.save(file, err), "wheel: saved " + err);
      }
      check(openSong(file), "wheel: opens");
      app->showArrangement(true);
      app->showDevices(true);
      app->arrangement()->selectTrack(0);
      settle(0.7);
      auto* A = app->arrangement();
      auto* S = A->song();
      auto* D = app->devicesDock();
      auto& E = A->engine();
      for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
      int on = 0;
      auto track = [&] { return S->value().get("tracks").at((size_t)on); };
      auto wheel = [&]() -> dev::PresetWheel* {
        ui::View* t = app->ui().topLayer();
        return t && t->describe() == "preset wheel" ? static_cast<dev::PresetWheel*>(t) : nullptr;
      };
      auto click = [&](SkPoint q) {
        app->pointer({PointerEvent::Move, q.x(), q.y()});
        app->pointer({PointerEvent::Down, q.x(), q.y(), 0, 1, 0});
        app->pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0});
        settle(0.25);
      };
      auto key = [&](Key k, bool repeat = false) { KeyEvent e; e.key = k; e.repeat = repeat; app->key(e); };
      auto tap = [&](Key k) { key(k); settle(0.25); };
      auto spot = [&](dev::PresetWheel::Part q, int rel = 0) {
        const SkRect w = wheel()->winRect(), r = wheel()->rect(q, rel);
        return SkPoint{w.left() + r.centerX() * wheel()->winScale(), w.top() + r.centerY() * wheel()->winScale()};
      };
      const SkPoint beside{8, 8};  // a place in the window where the picker has nothing
      auto roll = [&](float dy, uint32_t mods) {
        const SkPoint q = spot(dev::PresetWheel::Row);
        ScrollEvent w;
        w.x = q.x(); w.y = q.y(); w.dy = dy; w.mods = mods;
        app->pointer({PointerEvent::Move, w.x, w.y});
        app->scroll(w);
        settle(0.2);
      };
      auto png = [&](const std::string& n) { SkPixmap pm; SkFILEWStream f((out + "/" + n).c_str()); if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {}); };
      auto loud = [&] {  // the loudest the track gets in the next 0.3 s
        std::vector<std::pair<std::string, song::Meter>> m;
        E.meters(m);
        float peak = 0;
        for (int i = 0; i < 20; ++i) {
          settle(0.016);
          m.clear();
          if (E.meters(m)) for (auto& [id, k] : m) if (id == (on ? "t2" : "t1")) peak = std::max({peak, (float)k.l, (float)k.r});
        }
        return peak;
      };
      A->play(0);
      settle(0.5);
      check(A->playing(), "wheel: the song plays");
      for (const std::string id : {"inst", "f1"}) {
        const std::string n = "wheel " + id + ": ";
        auto panel = [&] { return D->chain()->panel(id); };
        auto device = [&] { return fm::json::toText(id == "inst" ? track().get("inst") : track().get("fx").at(0)); };
        auto now = [&] { return panel()->presetIndex(); };
        auto boxRect = [&] {
          std::function<ui::View*(ui::View*)> find = [&](ui::View* v) -> ui::View* {
            if (v->tip.rfind("Presets:", 0) == 0) return v;
            for (auto& k : v->children()) if (auto* f = find(k.get())) return f;
            return nullptr;
          };
          return find(panel())->winRect();
        };
        auto box = [&] { return boxRect().center(); };
        on = id == "inst" ? 0 : 1;
        A->selectTrack(on);
        settle(0.5);
        D->showDevice(id);  // (behind a wide instrument the effect can stand outside the window)
        settle(0.5);
        panel()->applyPreset(2);
        settle(0.4);
        const int p0 = now();
        const std::string d0 = device();
        const size_t u0 = S->history().undoSteps().size();
        click(box());
        check(wheel() && wheel()->highlighted() == p0, n + "a click opens it on the playing preset");
        if (!wheel()) continue;
        png("wheel-" + id + ".png");
        {  // Ilja, 25 Dec 2026: "still see most of the device"
          const SkRect b = wheel()->rect(dev::PresetWheel::Board).makeOffset(wheel()->winRect().left(), wheel()->winRect().top()), d = panel()->winRect();
          check(!SkRect::Intersects(b, d) && b.top() >= 0 && b.left() >= 0 && b.right() <= W, n + "it stands beside the device, nothing of it is covered (" + std::to_string((int)b.width()) + " x " + std::to_string((int)b.height()) + ")");
        }
        roll(-1, 0);
        check(wheel()->highlighted() != p0 && now() == p0, n + "the mouse wheel only browses");
        const int n0 = [&] { for (auto& g : panel()->presetGroups()) if (g.name == wheel()->group()) return (int)g.at.size(); return 0; }();
        check(wheel()->rows() >= std::min(n0, 7), n + "at least seven presets in sight (" + std::to_string(wheel()->rows()) + " rows)");
        const std::string g0 = wheel()->group();
        const auto all = panel()->presetGroups();
        const int gn = (int)all.size();
        const bool groups = gn > 1;
        auto groupNow = [&] { for (int i = 0; i < gn; ++i) if (all[(size_t)i].name == wheel()->group()) return i; return -1; };
        if (groups) {
          bool all1 = true;
          for (int i = 0; i < gn; ++i) all1 &= !wheel()->rect(dev::PresetWheel::Tab, i).isEmpty() && wheel()->rect(dev::PresetWheel::Board).contains(wheel()->rect(dev::PresetWheel::Tab, i));
          check(all1, n + "the names of all " + std::to_string(gn) + " groups are in sight");
          // a group's name: its presets, nothing loaded
          const int from = groupNow(), aim = (from + std::min(3, gn / 2)) % gn;
          click(spot(dev::PresetWheel::Tab, aim));
          check(groupNow() == aim && now() == p0, n + "a click on a group's name shows its presets, nothing loaded");
          png("wheel-" + id + "-tab.png");
          roll(-1, kShift);
          check(groupNow() == (aim + 1) % gn && now() == p0, n + "Shift and the wheel only browse");
          { const SkRect b = wheel()->rect(dev::PresetWheel::Save); const int was = groupNow(); click({wheel()->winRect().left() + b.right() + 40 * wheel()->winScale(), wheel()->winRect().top() + b.centerY()});
            check(wheel() && groupNow() == was && now() == p0, n + "a click between its parts does nothing"); }
        }
        check(device() == d0 && S->history().undoSteps().size() == u0, n + "browsing leaves the song alone");
        tap(Key::Down);
        const int p1 = now();
        check(p1 != p0 && p1 == wheel()->highlighted() && device() != d0, n + "Down loads the next preset into the song");
        check(A->playing(), n + "the song plays on");
        const float k = loud();
        check(k > 0.001f, n + "and is heard (" + std::to_string(k) + ")");
        if (groups) {
          const int g1 = groupNow();
          tap(Key::Right);
          check(groupNow() == (g1 + 1) % gn && now() == all[(size_t)groupNow()].at[0] && now() == wheel()->highlighted(), n + "Right goes to the next group and plays its first preset");
          tap(Key::Left);
          check(groupNow() == g1 && now() == all[(size_t)g1].at[0], n + "Left goes back and plays there");
          {  // held down: only the group it rests on is loaded
            const int g2 = now();
            for (int i = 0; i < 2; ++i) key(Key::Right, true);
            check(now() == g2 || gn == 2, n + "a held Right turns the groups first");
            settle(0.3);
            check(now() == wheel()->highlighted(), n + "and loads where it rests");
          }
          png("wheel-" + id + "-group.png");
        }
        tap(Key::Up);
        const int p2 = now();
        check(p2 != p1, n + "Up loads");
        const double b0 = A->beatNow();
        for (int i = 0; i < 6; ++i) tap(Key::Down);
        check(A->playing() && A->beatNow() > b0, n + "six more while the song goes on");
        check(S->history().undoSteps().size() == u0 + 1, n + "all in one undo step (" + std::to_string(S->history().undoSteps().size() - u0) + ")");
        const int b4 = now();
        size_t row = 1;  // presets in this group: the turns below must not end where they began
        for (auto& g : panel()->presetGroups()) if (g.name == wheel()->group()) row = g.at.size();
        for (int i = 0; i < (row == 3 ? 2 : 3); ++i) key(Key::Down, true);
        check(now() == b4, n + "a held key turns the wheel first");
        settle(0.3);
        check(now() == wheel()->highlighted() && (row == 1 || now() != b4), n + "and loads where it rests (" + std::to_string(now()) + " shown " + std::to_string(wheel()->highlighted()) + " before " + std::to_string(b4) + " of " + std::to_string(row) + ")");
        tap(Key::Space);
        check(!A->playing() && wheel(), n + "Space stops the song, the wheel stays");
        tap(Key::Space);
        check(A->playing(), n + "and starts it");
        key(Key::Escape);
        settle(0.4);
        check(!wheel() && device() == d0 && now() == p0, n + "Esc puts the old sound back");
        check(S->history().undoSteps().size() == u0, n + "with no undo step left behind");
        // the box keeps its size whatever the preset is called
        {
          float lo = 1e9f, hi = 0, wlo = 1e9f, whi = 0;
          for (int i = 0; i < (int)panel()->def().presets.size(); ++i) {
            panel()->applyPreset(i);
            settle(0.034);
            const SkRect b = boxRect(), w = panel()->winRect();
            lo = std::min(lo, b.width()); hi = std::max(hi, b.width());
            wlo = std::min(wlo, w.width()); whi = std::max(whi, w.width());
          }
          check(hi - lo < 0.01f && whi - wlo < 0.01f, n + "the box and the device keep their width (" + std::to_string(lo) + " to " + std::to_string(hi) + ")");
          while (S->history().undoSteps().size() > u0) A->undo();
          settle(0.4);
        }
        // a click on a row, on the middle one, outside, undo
        click(box());
        click(spot(dev::PresetWheel::Row, 1));
        const int p3 = now();
        check(wheel() && p3 != p0, n + "a click on a row loads it, the wheel stays");
        click(spot(dev::PresetWheel::Row));
        check(!wheel() && now() == p3, n + "a click on the middle row closes it (" + std::to_string(p3) + " > " + std::to_string(now()) + (wheel() ? ", open)" : ")"));
        A->undo();
        settle(0.4);
        check(device() == d0, n + "one undo brings the old sound back");
        click(box());
        key(Key::Down);
        for (int i = 0; i < 2; ++i) key(Key::Down, true);
        const int at = wheel()->highlighted();
        app->pointer({PointerEvent::Move, beside.x(), beside.y()});
        app->pointer({PointerEvent::Down, beside.x(), beside.y(), 0, 1, 0});
        app->pointer({PointerEvent::Up, beside.x(), beside.y(), 0, 1, 0});
        settle(0.4);
        check(!wheel() && now() == at, n + "a click beside it keeps the last one, a quick key included");
        // something else changed meanwhile: Esc takes back this device only
        click(box());
        const std::string d1 = device();
        tap(Key::Down);
        S->setTrackNum(on, "vol", 0.5);
        A->edited(false);
        settle(0.2);
        tap(Key::Escape);
        check(device() == d1 && std::fabs(track().get("vol").num() - 0.5) < 1e-9, n + "Esc leaves other changes alone");
        // turned by hand: no preset plays
        const auto& def = panel()->def();
        const std::string dial = def.params.front().k;
        panel()->setValue(dial, def.params.front().fromNorm(0.37));
        settle(0.7);
        const std::string d2 = device();
        click(box());
        check(wheel() && now() < 0, n + "own settings: no preset is marked");
        tap(Key::Enter);
        check(!wheel() && device() == d2, n + "Enter without turning leaves them");
        tap(Key::Down);
        check(wheel() && now() == wheel()->highlighted() && now() >= 0 && device() != d2, n + "Down on the box opens it and loads");
        tap(Key::Escape);
        check(device() == d2 && now() < 0, n + "Esc brings the own settings back");
      }
      {  // Settings > Look > Preset picker: smaller, without the glide; its gear leads there
        const std::string n = "wheel settings: ";
        on = 0;
        A->selectTrack(0);
        settle(0.5);
        D->showDevice("inst");
        settle(0.5);
        SkRect qr = SkRect::MakeEmpty();  // the preset name's box
        {
          std::function<ui::View*(ui::View*)> find = [&](ui::View* v) -> ui::View* {
            if (v->tip.rfind("Presets:", 0) == 0) return v;
            for (auto& k : v->children()) if (auto* f = find(k.get())) return f;
            return nullptr;
          };
          if (ui::View* b = find(D->chain()->panel("inst"))) qr = b->winRect();
        }
        check(!qr.isEmpty(), n + "the preset name is in sight");
        auto reopen = [&] {
          if (wheel()) { key(Key::Escape); settle(0.3); }
          D->chain()->panel("inst")->openPresets(qr);
          settle(0.3);
        };
        // what some frames cost: their paint time, how much of the window they redraw, how many were drawn at all
        auto frames = [&](int count, double& ms, double& share, const std::function<void()>& each = {}) {
          ms = share = 0;
          int drawn = 0;
          for (int i = 0; i < count; ++i) {
            now += 1 / 60.0;
            app->arrangement()->engine().poll();
            if (each) each();
            if (app->needsFrame(now)) {
              const auto before = app->ui().stats().framesDrawn;
              app->draw(surf->getCanvas(), W, H, 1, now);
              if (app->ui().stats().framesDrawn != before) {
                ms += app->ui().stats().paintMs;
                share = std::max(share, app->ui().stats().dirtyShare);
                ++drawn;
              }
            }
            app->frameDone({2.0, -1, 16.7});
          }
          ms /= std::max(1, drawn);
          return drawn;
        };
        auto turnBy = [&](uint32_t mods, double& ms, double& share) {  // six notches of the mouse wheel: it browses, so only the picker changes
          ms = share = 0;
          for (int i = 0; i < 6; ++i) {
            const SkPoint at = spot(dev::PresetWheel::Row);
            ScrollEvent w;
            w.x = at.x(); w.y = at.y(); w.dy = -1; w.mods = mods;
            app->scroll(w);
            double m, sh;
            frames(14, m, sh);
            ms += m / 6;
            share = std::max(share, sh);
          }
        };
        const dev::PickerLook was = dev::pickerLook;
        reopen();
        const int full = wheel()->rows();
        const float cardFull = wheel()->rect(dev::PresetWheel::Row).width();
        dev::pickerLook.compact = true;
        reopen();
        check(wheel()->rect(dev::PresetWheel::Row).width() < cardFull * 0.95f && wheel()->rows() <= std::min(full, 7), n + "Compact is smaller and shows less");
        png("wheel-compact.png");
        const int p0 = D->chain()->panel("inst")->presetIndex();
        tap(Key::Down);
        check(D->chain()->panel("inst")->presetIndex() != p0, n + "Compact plays the presets all the same");
        dev::pickerLook = was;
        dev::pickerLook.bounce = false;
        reopen();
        const int p1 = D->chain()->panel("inst")->presetIndex();
        key(Key::Down);
        settle(0.02);
        check(D->chain()->panel("inst")->presetIndex() != p1 && wheel()->slide() == 0, n + "without the glide a step is there at once");
        png("wheel-at-once.png");
        dev::pickerLook = was;
        reopen();
        {
          double rowMs, rowShare, groupMs, groupShare, appMs, restMs, share;
          A->togglePlay();  // the song rests: only the picker draws
          settle(3.0);      // (the instrument's picture and the spectrum come to rest)
          app->pointer({PointerEvent::Move, spot(dev::PresetWheel::Row).x(), spot(dev::PresetWheel::Row).y()});
          settle(0.3);
          const int restOpen = frames(30, restMs, share);
          turnBy(0, rowMs, rowShare);
          turnBy(kShift, groupMs, groupShare);
          check(rowShare < 0.4, n + "a step redraws only the picker (" + std::to_string((int)(rowShare * 100)) + " % of the window)");
          // a step after a rest (Ilja, 25 Dec 2026): short, seen from its start, straight to its place and not past it
          {
            settle(1.0);
            const SkPoint at = spot(dev::PresetWheel::Row);
            ScrollEvent w;
            w.x = at.x(); w.y = at.y(); w.dy = -1;
            app->scroll(w);
            std::string way;
            float last = 1e9f, first = 0;
            bool straight = true;
            int moving = 0;
            for (int i = 0; i < 14; ++i) {
              double m, sh;
              frames(1, m, sh);
              const float v = wheel()->slide();
              if (!i) first = v;
              straight &= v >= 0 && v <= last;
              last = v;
              moving += v > 0;
              char t[16];
              std::snprintf(t, sizeof t, " %.2f", v);
              way += t;
            }
            check(first > 0.3f && straight && last == 0 && moving <= 6, n + "a step goes straight to its place (" + way + " )");
          }
          key(Key::Escape);
          settle(0.5);
          const int restClosed = frames(30, restMs, share);
          check(restOpen <= restClosed, n + "at rest it draws nothing of its own (" + std::to_string(restOpen) + " frames in half a second, " + std::to_string(restClosed) + " without it)");
          frames(8, appMs, share, [&] { app->ui().invalidateAll(); });
          std::printf("     preset picker (drawn by the processor, 1440 x 900): a step of the list %.1f ms a frame over %d %% of the window, another group %.1f ms over %d %%; "
                      "the whole window without the picker %.1f ms\n", rowMs, (int)(rowShare * 100), groupMs, (int)(groupShare * 100), appMs);
          dev::pickerLook = was;
          reopen();
          A->togglePlay();
          settle(0.4);
        }
        if (dev::pickerSettings) {
          {  // the gear: very faint, there when the pointer is near, plain under it (Ilja, 26 Dec 2026)
            const SkPoint g = spot(dev::PresetWheel::Gear), tabAt = spot(dev::PresetWheel::Tab, 0);
            auto to = [&](SkPoint q) { app->pointer({PointerEvent::Move, q.x(), q.y()}); settle(0.4); return wheel()->gear(); };
            const float away = to(tabAt);
            png("wheel-gear-away.png");
            const float close = to({g.x() - 30, g.y()});
            png("wheel-gear-near.png");
            const float over = to(g);
            png("wheel-gear-over.png");
            check(away < 0.2f && close > away + 0.2f && close < 0.7f && over == 1, n + "the gear is very faint, comes out near the pointer and is plain under it (" + std::to_string(away) + " " + std::to_string(close) + " " + std::to_string(over) + ")");
            check(to(tabAt) == away, n + "and fades again");
          }
          click(spot(dev::PresetWheel::Gear));
          settle(0.4);
          check(!wheel() && app->ui().topLayer(), n + "the gear closes it and opens its settings");
          while (app->ui().topLayer()) { key(Key::Escape); settle(0.2); }
        } else {
          key(Key::Escape);
          settle(0.3);
        }
        on = 1;  // back to the effect's track for what follows
        A->selectTrack(1);
        settle(0.5);
        D->showDevice("f1");
        settle(0.5);
      }
      // saving one, and it is in the wheel
      auto* p = D->chain()->panel("f1");
      SkRect pr = p->winRect();
      p->openPresets(SkRect::MakeXYWH(pr.left() + 60, pr.top() + 10, 90, 20));
      settle(0.2);
      click(spot(dev::PresetWheel::Save));
      check(app->ui().focused() && app->ui().focused()->typing(), "wheel: Save as my preset asks for a name");
      { TextEvent te; te.utf8 = "Mine"; app->text(te); }
      tap(Key::Enter);
      p = D->chain()->panel("f1");
      check(p->ownNames().size() == 1 && p->presetText() == "Mine", "wheel: it is kept (" + p->presetText() + ")");
      p->openPresets(SkRect::MakeXYWH(pr.left() + 60, pr.top() + 10, 90, 20));
      settle(0.2);
      check(wheel() && wheel()->group() == "My presets", "wheel: under My presets");
      png("wheel-own.png");
      tap(Key::Right);
      tap(Key::Down);
      const std::string other = p->presetText();
      tap(Key::Left);
      tap(Key::Down);
      if (wheel()) tap(Key::Enter);
      check(other != "Mine" && D->chain()->panel("f1")->presetText() == "Mine", "wheel: an own preset loads like the others");
      A->togglePlay();
      settle(0.3);
    }
    if (only.empty()) {  // keys, pads, buttons and tabs inside the pictures, by real clicks
      auto inst = [&] { return app->arrangement()->song()->value().get("tracks").at(0).get("inst"); };
      auto panel = [&] { return app->devicesDock()->chain()->panel("inst"); };
      auto open = [&](const char* type, Value I) {
        const std::string file = out + "/in-" + type + ".421";
        song::Song s;
        s.openValue(songWith(I, 48), "In");
        std::string err;
        check(s.save(file, err) && openSong(file), std::string("inside: a song with ") + type);
        app->showArrangement(true);
        app->showDevices(true);
        app->arrangement()->selectTrack(0);
        settle(0.7);
        for (int i = 0; i < 400 && app->arrangement()->engine().loading(); ++i) settle(0.02);
      };
      auto start = [&](const char* type) { return dev::newInst(*cat.inst(type)); };
      auto at = [&](float x, float y) { const SkRect r = panel()->picture()->winRect(); return SkPoint{r.left() + x, r.top() + y}; };
      auto size = [&] { const SkRect r = panel()->picture()->winRect(); return SkSize::Make(r.width(), r.height()); };
      auto down = [&](SkPoint q) { app->pointer({PointerEvent::Move, q.x(), q.y()}); app->pointer({PointerEvent::Down, q.x(), q.y(), 0, 1, 0}); };
      auto up = [&](SkPoint q) { app->pointer({PointerEvent::Up, q.x(), q.y(), 0, 1, 0}); };
      auto press = [&](SkPoint q) {  // held 0.4 s: the loudest the track gets
        auto& E = app->arrangement()->engine();
        std::vector<std::pair<std::string, song::Meter>> m;
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        E.meters(m);
        down(q);
        float peak = 0;
        for (int i = 0; i < 40; ++i) {
          E.poll();
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
          m.clear();
          if (E.meters(m)) for (auto& [id, k] : m) if (id == "t1") peak = std::max({peak, (float)k.l, (float)k.r});
        }
        up(q);
        return peak;
      };
      auto button = [&](const std::string& what) {
        std::function<ui::View*(ui::View*)> find = [&](ui::View* v) -> ui::View* {
          if (v->hidden()) return nullptr;
          if (v->canFocus() && v->describe().rfind(what, 0) == 0) return v;
          for (auto& k : v->children()) if (auto* f = find(k.get())) return f;
          return nullptr;
        };
        ui::View* b = find(panel());
        check(b != nullptr, "inside: the button '" + what + "' shows");
        if (!b) return;
        for (int go = 0; go < 60 && b->winRect().right() > (float)W - 16; ++go) {  // a wide panel: scroll the chain until the button is in the window
          const SkRect q = panel()->winRect();
          ScrollEvent w;
          w.x = std::max(q.left() + 12, 240.f); w.y = q.centerY();
          w.dx = -40;
          app->scroll(w);
          settle(0.05);
        }
        const SkRect r = b->winRect();
        down({r.centerX(), r.centerY()});
        up({r.centerX(), r.centerY()});
        settle(0.7);
      };
      SkPixmap pm;
      auto png = [&](const std::string& n) { settle(0.1); SkFILEWStream f((out + "/" + n).c_str()); if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {}); };

      // Piano: the keys play their own notes
      open("pno", start("pno"));
      const auto* piano = dev::instPic("pno");
      check(piano->pitchAt(panel()->state(), size(), {11, size().height() - 12}) == 21 && piano->pitchAt(panel()->state(), size(), {size().width() - 12, size().height() - 12}) == 108,
            "piano: the first and the last key");
      check(press(at(size().width() / 2, size().height() - 14)) > 0.002f, "piano: a key is heard");
      for (const char* k : {"hnoise", "knoise"}) {  // the mechanism's sliders reach the ear in the app, not only in the lab
        for (const char* o : {"hnoise", "knoise", "dnoise", "pnoise", "room", "board"}) panel()->setValue(o, 0);
        settle(0.7);
        const float without = press(at(size().width() / 2, size().height() - 14));
        settle(0.7);
        panel()->setValue(k, 100);
        settle(0.2);
        const float with = press(at(size().width() / 2, size().height() - 14));
        check(with > without * 1.1f, std::string("piano: ") + k + " at 100 % is heard over the note (" + std::to_string(without) + " to " + std::to_string(with) + ")");
        settle(0.7);
      }

      {  // the hammers' own controls stand on the first tab
        png("piano-hammers.png");
        std::function<bool(ui::View*, const std::string&)> shows = [&](ui::View* v, const std::string& w) {
          if (v->hidden()) return false;
          if (v->describe().rfind(w, 0) == 0) return true;
          for (auto& k : v->children()) if (shows(k.get(), w)) return true;
          return false;
        };
        for (const char* w : {"Hammer tone", "Hammer length", "Hammer pitch"}) check(shows(panel(), w), std::string("piano: ") + w + " shows");
      }

      // Mouth Kit: seven pads, their own dials
      open("vxkit", start("vxkit"));
      for (int i = 0; i < 7; ++i) {
        SkPoint q{0, 0};
        for (float y = 0; y < size().height() && !q.x(); y += 4) for (float x = 0; x < size().width() && !q.x(); x += 4) if (dev::mouth::hit(size(), {x, y}) == i) q = {x + 12, y + 12};
        const float k = press(at(q.x(), q.y()));
        settle(0.5);
        check(k > 0.003f && dev::mouth::selected(panel()->state()) == i, "mouth kit: pad " + std::to_string(i + 1) + " is chosen and heard (" + std::to_string(k) + ")");
        if (i != 1) continue;
        panel()->setValue("lvl", 0.05);  // the snare's Level
        const float low = press(at(q.x(), q.y()));
        check(low < k * 0.4f, "mouth kit: its Level is heard at once (" + std::to_string(low) + " after " + std::to_string(k) + ")");
        settle(0.7);
        check(std::fabs(inst().get("vp").at(1).get("lvl").num() - 0.05) < 1e-9 && inst().get("vp").at(0).get("lvl").num() == 0.8 && !inst().find("lvl"), "mouth kit: the Level is that pad's alone");
      }
      check(panel()->state().v.at("tune") == -3, "mouth kit: the dials show the pad (the tom is tuned down)");
      png("app-mouth-kit.png");

      // Sing Synth: a row plays; its key reaches the engine
      open("vxsyn", start("vxsyn"));
      check(press(at(size().width() / 2, size().height() / 2)) > 0.003f, "sing synth: a row is heard");
      auto sung = [&](const char* k, const char* scale) {
        Value I = fm::objWith(fm::objWith(start("vxsyn"), fm::key("key"), Value::str(k)), fm::key("scale"), Value::str(scale));
        Value song = fm::objWith(songWith(I, 48), fm::key("prKey"), parse("{\"root\":9,\"scale\":\"major\"}"));
        const Value p = fm::scene::Builder(song).build();
        const std::string t = fm::json::toText(p);
        const size_t a = t.find("\"kr\":"), b = t.find("\"ks\":\"");
        return a == std::string::npos || b == std::string::npos ? std::string() : t.substr(a + 5, t.find_first_of(",}", a) - a - 5) + " " + t.substr(b + 6, t.find('"', b + 6) - b - 6);
      };
      check(sung("project", "minor") == "9 major" && sung("2", "harm") == "2 harm" && sung("free", "minor").rfind("-1", 0) == 0,
            "sing synth: the key (" + sung("project", "minor") + ", " + sung("2", "harm") + ", " + sung("free", "minor") + ")");
      png("app-sing-synth.png");

      // Cortex: the views, the model of an empty corner, the mix
      open("cortex", start("cortex"));
      const float cw = size().width();
      down(at(cw - 60, 12)); up(at(cw - 60, 12));
      settle(0.7);
      check(inst().get("dview").str() == "Harmonics", "cortex: the Harmonics tab");
      down(at(cw / 2, 60)); up(at(cw / 2, 60));
      settle(0.7);
      check(std::fabs(inst().get("hcount").num() - 32) < 2, "cortex: a click there sets how many (" + std::to_string(inst().get("hcount").num()) + ")");
      png("app-cortex-harmonics.png");
      down(at(cw - 110, 12)); up(at(cw - 110, 12));
      settle(0.7);
      check(inst().get("dview").str() == "Map", "cortex: the Map tab");
      const float right = 18 + std::round(cw * .66f) - 36;
      down(at(right, 38)); up(at(right, 38));
      settle(0.3);
      check(!app->ui().layers().empty(), "cortex: an empty corner opens the list of models");
      png("app-cortex-menu.png");
      if (!app->ui().layers().empty()) {
        std::function<ui::View*(ui::View*)> find = [&](ui::View* v) -> ui::View* { if (v->describe().find("Psy bass") != std::string::npos && v->children().empty()) return v; for (auto& k : v->children()) if (auto* f = find(k.get())) return f; return nullptr; };
        ui::View* m = nullptr;
        for (ui::View* l : app->ui().layers()) if (!m) m = find(l);
        check(m != nullptr, "cortex: Psy bass is in it");
        if (m) { const SkRect r = m->winRect(); down({r.centerX(), r.centerY()}); up({r.centerX(), r.centerY()}); }
        settle(0.7);
      }
      check(inst().get("mb").str() == "psy-bass", "cortex: the model is in the song");
      down(at(18 + (right - 18) / 2, 100)); up(at(18 + (right - 18) / 2, 100));
      settle(0.7);
      check(std::fabs(inst().get("morph").num() - 50) < 3, "cortex: a click on the map mixes them (" + std::to_string(inst().get("morph").num()) + ")");

      // Quasar and Proxima Centauri: State B and the way to it
      for (const char* type : {"quasar", "acen"}) {
        open(type, start(type));
        const std::string dial = std::string(type) == "quasar" ? "mass" : "charge";
        button("Set B");
        const double was = inst().get(dial).num();
        check(inst().get("b").isObj() && inst().get("b").get(dial).num() == was && !inst().get("b").find("b") && !inst().get("b").find("morph") && !inst().find("setb"),
              std::string(type) + ": Set B keeps the settings");
        panel()->setValue(dial, was / 2);
        settle(0.7);
        check(inst().get("b").get(dial).num() == was && std::fabs(inst().get(dial).num() - was / 2) < 1e-6, std::string(type) + ": B stays as it was");
        button("A/B");
        check(inst().get("morph").num() == 100, std::string(type) + ": A/B goes to B");
        button("A/B");
        check(inst().get("morph").num() == 0, std::string(type) + ": and back to A");
      }
      const float aw = size().width(), ah = size().height();
      auto on = [&](float x, float y) { return at(x * aw / 640, y * ah / 300 * 1.16f); };  // a place of the cockpit
      check(press(on(320, 148)) > 0.002f, "proxima: a click on the dome is heard");
      down(on(27 + 3 * 38, 18)); up(on(27 + 3 * 38, 18));
      settle(0.7);
      check(inst().get("mode").str() == "Beam", "proxima: the Beam button");
      down(on(574, 217)); up(on(574, 217));
      settle(0.7);
      check((inst().get("asel").str() == "3" || inst().get("asel").num() == 3), "proxima: a click on the name selects the amplifier");
      down(on(522, 90));
      settle(0.7);
      check(inst().get("abd").boolean(), "proxima: Abduct pulls while it is held");
      png("app-proxima.png");
      up(on(522, 90));
      settle(0.7);
      check(!inst().get("abd").boolean(), "proxima: and lets go");
      button("Talk");
      button("Text");
      { TextEvent te; te.utf8 = "hello alien"; app->text(te); }
      app->key({true, false, Key::Enter, 0});
      settle(0.7);
      check(std::string(inst().get("text").str()).find("hello alien") != std::string::npos, "proxima: the words it speaks (" + std::string(inst().get("text").str()) + ")");
    }
    // the choices beside the pictures, with real clicks: the button, the menu, the song
    if (only.empty()) {
      auto open = [&](const char* type) {
        const std::string file = out + "/choice-" + type + ".421";
        song::Song s;
        s.openValue(songWith(dev::newInst(*cat.inst(type)), 48), "One");
        std::string err;
        check(s.save(file, err) && openSong(file), std::string("choices: a song with ") + type);
        app->showArrangement(true);
        app->showDevices(true);
        app->arrangement()->selectTrack(0);
        settle(0.5);
      };
      auto inst = [&] { return app->arrangement()->song()->value().get("tracks").at(0).get("inst"); };
      auto panel = [&] { return app->devicesDock()->chain()->panel("inst"); };
      std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& what) -> ui::View* {
        if (v->hidden()) return nullptr;
        if (v->describe().rfind(what, 0) == 0) return v;
        for (auto& k : v->children()) if (auto* f = find(k.get(), what)) return f;
        return nullptr;
      };
      auto click = [&](ui::View* v) {
        const SkRect r = v->winRect();
        app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
        app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
        app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 1, 0});
        settle(0.35);
      };
      auto choose = [&](const std::string& button, const std::string& item) {
        // a designed layout shows a short choice side by side; look for that first, a dial may start with the same word
        ui::View* strip = find(panel(), "choice " + button);
        ui::View* b = strip ? nullptr : find(panel(), button);
        for (int t = 0; !b && !strip && t < panel()->tabCount(); ++t) {  // a designed layout may keep it on another tab
          panel()->selectTab(t);
          settle(0.2);
          strip = find(panel(), "choice " + button);
          b = strip ? nullptr : find(panel(), button);
        }
        check(b != nullptr || strip != nullptr, "choices: the button '" + button + "' shows");
        if (strip) {  // its right-click opens the same list
          const SkRect r = strip->winRect();
          app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
          app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 1, 1, 0});
          app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 1, 1, 0});
          settle(0.35);
        }
        if (!b && !strip) return;
        if (b) click(b);
        if (item.empty()) return;  // an on / off button
        ui::View* m = nullptr;
        for (ui::View* l : app->ui().layers()) if (!m) m = find(l, item);
        check(m != nullptr, "choices: '" + item + "' is in the menu of '" + button + "'");
        if (m) click(m);
      };
      auto is = [&](const char* k, const std::string& want) {
        settle(0.5);
        const std::string got = fm::json::toText(inst().get(k));
        check(got == want, std::string("choices: ") + k + " = " + want + " in the song (" + got + ")");
      };
      open("sfx");
      {
        auto* pic = panel()->picture();
        const auto hs = pic->handles();
        const SkRect r = pic->winRect();
        app->pointer({PointerEvent::Down, r.left() + hs[1].x, r.top() + hs[1].y, 0, 1, 0});
        app->pointer({PointerEvent::Move, r.left() + hs[1].x - 40, r.top() + hs[1].y - 20, 0, 1, 0});
        app->pointer({PointerEvent::Up, r.left() + hs[1].x - 40, r.top() + hs[1].y - 20, 0, 1, 0});
        settle(0.5);
        check(inst().get("ac").isArr(), "choices: a drawn FX curve is in the song");
      }
      choose("Effect", "Laser zap");
      is("kind", "\"zap\"");
      is("ac", "null");  // the new effect has its own curves
      open("perc");
      choose("Body", "Membrane");
      is("rt", "\"membrane\"");
      open("plant");
      panel()->selectTab(1);
      settle(0.2);
      choose("Osc A", "Square");
      is("w1", "\"square\"");
      check(!inst().find("pw:w1"), "choices: the waves are written where the engine reads them");
      open("wtab");
      choose("Table", "Vowels");
      is("wt", "\"vowel\"");
      choose("Filter", "High-pass");
      is("ftype", "\"highpass\"");
      open("bball");
      choose("Material", "Glass");
      is("mat", "\"g\"");
      choose("Rhythm", "1/8 triplet");
      is("sync", "\"1/8 triplet\"");
      choose("Bounce", "Halving");
      is("bmode", "\"half\"");
      choose("Ball stops", "At note end");
      is("hold", "\"n\"");
      choose("Auto", "");
      is("auto", "true");
      choose("Every", "1/2");
      is("ivl", "\"1/2\"");
      open("sampler");
      choose("Mode", "Grains");
      is("mode", "\"grain\"");
      check(panel()->picture()->handles()[0].id == "p", "choices: Grains shows its position");
      choose("Mode", "Classic");
      choose("Filter", "BP");
      is("ftype", "\"bandpass\"");
      choose("Rev", "");
      is("rev", "true");
      choose("Loop", "");
      is("loop", "false");
      choose("Loop", "");
      choose("Sample", "Rain");
      is("buf", "\"@rain\"");
      {
        choose("Filter", "LP");
        host.file = out + "/tone.wav";  // the file to load: half a second, 16 bit, mono
        {
          std::vector<int16_t> d(24000);
          for (size_t i = 0; i < d.size(); ++i) d[i] = (int16_t)(16000 * std::sin(0.05 * (double)i));
          const uint32_t n = (uint32_t)d.size() * 2, riff = 36 + n, fmtLen = 16, sr = 48000, bytes = 96000;
          const uint16_t pcm = 1, ch = 1, al = 2, bits = 16;
          std::ofstream f(host.file, std::ios::binary);
          auto put = [&](const void* p, size_t k) { f.write((const char*)p, (std::streamsize)k); };
          put("RIFF", 4); put(&riff, 4); put("WAVEfmt ", 8); put(&fmtLen, 4); put(&pcm, 2); put(&ch, 2);
          put(&sr, 4); put(&bytes, 4); put(&al, 2); put(&bits, 2); put("data", 4); put(&n, 4); put(d.data(), n);
        }
        choose("Sample", "Load a file");
        settle(0.5);
        const std::string buf(inst().get("buf").str());
        check(!buf.empty() && buf[0] != '@' && app->arrangement()->song()->audio.count(buf), "choices: Load a file puts it in the song (" + buf + ")");
        auto& E = app->arrangement()->engine();
        for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
        std::vector<std::pair<std::string, song::Meter>> m;
        float peak = 0;
        E.meters(m);
        E.note("t1", true, 60, 0.9f);
        for (int i = 0; i < 40; ++i) {
          E.poll();
          std::this_thread::sleep_for(std::chrono::milliseconds(10));
          m.clear();
          if (E.meters(m)) for (auto& [t, k] : m) if (t == "t1") peak = std::max({peak, (float)k.l, (float)k.r});
        }
        E.note("t1", false, 60, 0);
        check(peak > 0.02f, "choices: the loaded file sounds (" + std::to_string(peak) + ")");
        choose("Sample", "Glass tone");
        choose("Sample", "Audio 1");
        is("buf", "\"" + buf + "\"");
        SkPixmap pm;
        SkFILEWStream f((out + "/app-sampler.png").c_str());
        if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
      }
    }
#ifndef _WIN32
    // ---- the microphone: 421Thalamus hears the input (a tone, then mouth sounds), the instruments play it
    if (only.empty()) {
      auto png = [&](const std::string& name) {
        SkPixmap pm;
        SkFILEWStream f((out + "/" + name + ".png").c_str());
        if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
      };
      auto until = [&](std::function<bool()> ok, double secs) {
        for (auto t0 = std::chrono::steady_clock::now(); !ok() && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < secs;) settle(0.02);
        return ok();
      };
      auto open = [&](const char* type) {
        openSong(out + "/one-" + type + ".421");
        app->showArrangement(true);
        app->showDevices(true);
        app->arrangement()->selectTrack(0);
        auto& E = app->arrangement()->engine();
        settle(0.3);
        until([&] { return !E.loading(); }, 10);
        return app->arrangement()->song()->tracks[0].id;
      };
      auto loud = [&](const std::string& id, double secs) {
        auto& E = app->arrangement()->engine();
        std::vector<std::pair<std::string, song::Meter>> m;
        E.meters(m);
        float peak = 0;
        until([&] {
          m.clear();
          if (E.meters(m)) for (auto& [t, k] : m) if (t == id) peak = std::max({peak, (float)k.l, (float)k.r});
          return peak > 0.01f;
        }, secs);
        return peak;
      };
      setenv("AL_NULL_INPUT_TONE", "220", 1);
      std::string id = open("vxsyn");
      auto& V = *app->fileServices().voice();
      V.ask(id, dev::VoiceAsk::Listen, {});
      check(until([&] { return V.live(id)->note == 57; }, 5), "Sing Synth hears an A (220 Hz) as note " + std::to_string(V.live(id)->note));
      const float sing = loud(id, 4);
      check(sing > 0.01f, "and plays it (" + std::to_string(sing) + ")");
      settle(0.5);
      png("voice-real-sing");
      V.ask(id, dev::VoiceAsk::Listen, {});

      id = open("cortex");
      V.ask(id, dev::VoiceAsk::Test, {});
      check(until([&] { return V.live(id)->level > -30; }, 5), "Cortex's Test hears the input: " + std::to_string(V.live(id)->level) + " dB, " + V.live(id)->line);
      settle(0.2);
      png("voice-real-cortex");
      V.ask(id, dev::VoiceAsk::Test, {});
      check(V.listens(id), "Cortex: its microphone is on without a click");
      const float ctx = loud(id, 6);
      check(ctx > 0.01f, "Cortex plays from the input (" + std::to_string(ctx) + ")");
      setenv("AL_NULL_INPUT_TONE", "110", 1);  // a low voice
      settle(1);
      const float low = loud(id, 3);
      check(low > 0.05f, "and from a low voice (" + std::to_string(low) + ")");
      V.ask(id, dev::VoiceAsk::Listen, {});
      unsetenv("AL_NULL_INPUT_TONE");

      setenv("AL_NULL_INPUT_HITS", "350", 1);
      id = open("vxkit");
      V.ask(id, dev::VoiceAsk::Listen, {});
      auto count = [&](int pad) { int n = 0; for (auto& h : V.live(id)->hits) n += h.pad == pad; return n; };
      until([&] { return V.live(id)->hits.size() >= 13; }, 9);
      check(count(0) >= 3 && count(2) >= 3 && count(3) >= 3 && count(0) + count(2) + count(3) >= (int)V.live(id)->hits.size() - 1,
            "Mouth Kit knows kick, closed and open hat without being taught (" + std::to_string(count(0)) + ", " + std::to_string(count(2)) + ", " + std::to_string(count(3)) + " of " + std::to_string(V.live(id)->hits.size()) + ")");
      const float kit = loud(id, 3);
      check(kit > 0.01f, "and plays them (" + std::to_string(kit) + ")");
      png("voice-real-kit");
      V.ask(id, dev::VoiceAsk::Teach, {});
      settle(0.3);
      png("voice-real-teach");
      check(until([&] { return V.live(id)->teach < 0; }, 8) && V.live(id)->known[0] == 8, "Teach takes the next eight hits (" + std::to_string(V.live(id)->known[0]) + ")");
      V.ask(id, dev::VoiceAsk::ForgetAll, {});
      V.ask(id, dev::VoiceAsk::Listen, {});
      settle(0.2);
      check(!V.any() && app->fileServices().monitorLine().empty(), "Listen off closes the input");
      unsetenv("AL_NULL_INPUT_HITS");
    }
#endif
    if (only.empty() || only == "canvas") {  // Canvas: paint, wipe, a photo and a sound dropped on the sheet, heard while it is painted, saved and opened again
      const std::string file = out + "/canvas.421";
      {
        song::Song s;
        Value I = fm::objWith(dev::newInst(*cat.inst("canvs")), fm::key("pic"), Value::str("@empty"));
        I = fm::objWith(fm::objWith(I, fm::key("way"), Value::str("still")), fm::key("space"), Value::num(0));
        s.openValue(songWith(I, 60), "Canvas");
        std::string err;
        check(s.save(file, err), "canvas: saved " + err);
      }
      check(openSong(file), "canvas: opens");
      app->showArrangement(true);
      app->showDevices(true);
      app->arrangement()->selectTrack(0);
      settle(0.5);
      auto* S = app->arrangement()->song();
      auto& E = app->arrangement()->engine();
      auto inst = [&] { return S->value().get("tracks").at(0).get("inst"); };
      auto text = [&](const char* k) { return std::string(inst().get(k).str()); };
      auto pic = [&] { return app->devicesDock()->chain()->panel("inst")->picture(); };
      auto png = [&](const char* n) { SkPixmap pm; SkFILEWStream f((out + "/" + n).c_str()); if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {}); };
      const SkRect r = pic()->winRect();
      auto at = [&](float u, float v) { return SkPoint{r.left() + 24 + (r.width() - 24) * u, r.top() + (r.height() - 38) * (1 - v)}; };  // the sheet
      auto line = [&](SkPoint a, SkPoint b, int steps) {
        app->pointer({PointerEvent::Move, a.x(), a.y()});
        app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
        for (int i = 1; i <= steps; ++i) { app->pointer({PointerEvent::Move, a.x() + (b.x() - a.x()) * i / steps, a.y() + (b.y() - a.y()) * i / steps, 0, 1, 0}); settle(0.04); }
      };
      auto up = [&](SkPoint b) { app->pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, 0}); settle(0.6); };
      auto sheet = [&] { al::canvas::Sheet q; al::canvas::open(text("pic").empty() ? "@421" : text("pic"), q.c.data()); return q; };
      auto filled = [&](const al::canvas::Sheet& q) { int n = 0; for (uint8_t c : q.c) n += al::canvas::levelOf(c) > 0; return n; };
      for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
      auto level = [&] {
        std::vector<std::pair<std::string, song::Meter>> m;
        E.meters(m);
        float k = 0;
        for (int i = 0; i < 25; ++i) { settle(0.016); m.clear(); if (E.meters(m)) for (auto& [t, q] : m) if (t == "t1") k = std::max({k, (float)q.l, (float)q.r}); }
        return k;
      };
      // a held note on an empty sheet is silent; the stroke is heard before the button is let go
      E.note("t1", true, 60, 0.9);
      const float none = level();
      line(at(0, .5f), at(.999f, .5f), 12);
      const float painted = level();
      up(at(.999f, .5f));
      check(none < 1e-4f && painted > 0.003f, "canvas: a stroke is heard while it is painted (" + std::to_string(none) + ", then " + std::to_string(painted) + ")");
      al::canvas::Sheet one = sheet();
      check(filled(one) > 512 && text("pic").rfind("C1", 0) == 0, "canvas: the stroke is in the song (" + std::to_string(filled(one)) + " places)");
      int row = 0, best = 0;
      for (int q = 0; q < al::canvas::H; ++q) if (al::canvas::levelOf(one.at(256, q)) > best) best = al::canvas::levelOf(one.at(256, q)), row = q;
      check(std::abs(row - 96) <= 2, "canvas: it is where the pointer went, row " + std::to_string(row));
      png("app-canvas-line.png");
      check(app->arrangement()->undo(), "canvas: undo");
      settle(0.3);
      check(text("pic") == "@empty", "canvas: one stroke is one step back, also with a rest in it");
      for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
      settle(0.3);
      const float after = level();
      check(after < 1e-3f, "canvas: and it is silent again (" + std::to_string(after) + ")");
      check(app->arrangement()->redo(), "canvas: redo");
      settle(0.3);
      check(filled(sheet()) == filled(one), "canvas: the stroke is there again");
      // Wipe, a button under the sheet; Shift does the same for one stroke
      line(at(.4f, .35f), at(.4f, .65f), 6);
      up(at(.4f, .65f));
      const int crossed = filled(sheet());
      check(crossed > filled(one), "canvas: a second stroke");
      const SkPoint wipe{r.left() + 4 + 42 + 20, r.bottom() - 12};
      auto click = [&](SkPoint p) { app->pointer({PointerEvent::Move, p.x(), p.y()}); app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0}); app->pointer({PointerEvent::Up, p.x(), p.y(), 0, 1, 0}); settle(0.4); };
      const Value before = inst();
      click(wipe);
      check(fm::json::toText(before) == fm::json::toText(inst()), "canvas: the brush is no part of the song");
      line(at(0, .5f), at(.999f, .5f), 12);
      up(at(.999f, .5f));
      check(filled(sheet()) < crossed - 400, "canvas: Wipe takes the paint away (" + std::to_string(crossed) + ", then " + std::to_string(filled(sheet())) + ")");
      click({wipe.x() - 42, wipe.y()});
      E.note("t1", false, 60, 0);
      // a picture and a sound dropped on it
      {
        auto ps = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(320, 200));
        ps->getCanvas()->clear(SK_ColorBLACK);
        SkPaint w;
        w.setColor(SK_ColorWHITE);
        ps->getCanvas()->drawRect(SkRect::MakeXYWH(0, 50, 160, 20), w);
        SkPixmap pm;
        SkFILEWStream f((out + "/photo.png").c_str());
        if (ps->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
      }
      app->filesDropped({out + "/photo.png"}, at(.5f, .5f).x(), at(.5f, .5f).y());
      settle(0.6);
      al::canvas::Sheet ph = sheet();
      check(al::canvas::levelOf(ph.at(120, 134)) > 25 && al::canvas::levelOf(ph.at(400, 134)) == 0 && al::canvas::levelOf(ph.at(120, 60)) == 0, "canvas: a photo becomes the picture, bright is loud");
      png("app-canvas-photo.png");
      app->filesDropped({out + "/notes.txt"}, at(.5f, .5f).x(), at(.5f, .5f).y());
      settle(0.2);
      check(filled(sheet()) == filled(ph), "canvas: any other file leaves it alone");
      {
        std::ofstream f(out + "/canvas-tone.wav", std::ios::binary);
        const uint32_t n = 48000, bytes = n * 2, rate = 48000, by = 96000, sixteen = 16, all = 36 + bytes;
        const uint16_t pcm = 1, ch = 1, al = 2, bits = 16;
        auto w = [&](const void* p, size_t k) { f.write((const char*)p, (std::streamsize)k); };
        w("RIFF", 4); w(&all, 4); w("WAVEfmt ", 8); w(&sixteen, 4); w(&pcm, 2); w(&ch, 2); w(&rate, 4); w(&by, 4); w(&al, 2); w(&bits, 2); w("data", 4); w(&bytes, 4);
        for (uint32_t i = 0; i < n; ++i) { const int16_t v = (int16_t)(12000 * std::sin(i * 2 * 3.14159265 * 440 / 48000)); w(&v, 2); }
      }
      const dev::PicTool* clr = nullptr;
      for (auto& t : *dev::instPic("canvs")->tools) if (t.id == "clr") clr = &t;
      check(clr != nullptr, "canvas: there is a Clear");
      app->devicesDock()->chain()->panel("inst")->runTool("clr");
      settle(0.6);
      check(filled(sheet()) == 0, "canvas: Clear empties the sheet");
      app->filesDropped({out + "/canvas-tone.wav"}, at(.5f, .5f).x(), at(.5f, .5f).y());
      for (int i = 0; i < 100 && text("buf").empty(); ++i) settle(0.05);
      settle(0.5);
      check(!text("buf").empty(), "canvas: a sound lies under the sheet");
      for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02);
      settle(0.5);
      E.note("t1", true, 60, 0.9);
      settle(0.2);
      const float sound = level();
      png("app-canvas-sound.png");
      check(sound > 0.003f, "canvas: the sound is heard on an empty sheet (" + std::to_string(sound) + ")");
      E.note("t1", false, 60, 0);
      // saved and opened again: the same sheet, the same sound
      line(at(.1f, .3f), at(.8f, .7f), 10);
      up(at(.8f, .7f));
      const std::string was = text("pic"), snd = text("buf");
      std::string err;
      check(S->save(file, err), "canvas: saved again " + err);
      check(openSong(file), "canvas: opens again");
      settle(0.5);
      const Value I2 = app->arrangement()->song()->value().get("tracks").at(0).get("inst");
      check(I2.get("pic").str() == was && I2.get("buf").str() == snd && was.size() > 40, "canvas: the picture and the sound come back");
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
      if (n % parts != part || !only.empty()) continue;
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
