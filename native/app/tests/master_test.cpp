// Fortuan Native: the Master in the devices dock. Real pointer events: the Master row, its FX button and the Mixer's Master strip
// select it; its effects are edited, added, switched and removed in the dock; Bass mono; going back to the track.
//   fortuan_native_master_test --out DIR      (exit 0 = every check passed)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mixer/mixer.h"
#include "platform/fontmgr.h"
#include "song/engine.h"
#include "devices/song_link.h"
#include "devices/track_pick.h"
#include "scene.h"
#include "song/knobs.h"
#include "song/song.h"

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
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) std::printf("json: %s\n", e.c_str()); return v; }

const char* kSong = R"({"bpm":120,"master":-3,"mfx":[{"id":"m0","type":"chorus","on":false,"p":{}},{"id":"m1","type":"comp","on":true,"p":{"threshold":-12,"ratio":2}}],"tracks":[
 {"id":"ts","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],
  "fx":[{"id":"f1","type":"filter","on":true,"p":{"freq":800,"q":1}},{"id":"f2","type":"duck","on":true,"p":{}}],
  "clips":[{"id":"cs","name":"S","start":0,"len":8,"off":0,"notes":[{"s":0,"l":7.9,"p":48,"v":0.8}]}]},
 {"id":"tb","name":"Bass","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"saw"},"fx":[],"sends":{},"lanes":[],"clips":[]}
]})";
}  // namespace

int main(int argc, char** argv) {
  std::string out = "master-out", err;
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out);
  song::Song seed;
  seed.openValue(parse(kSong), "Master");
  const std::string file = out + "/master.421";
  check(seed.save(file, err), "the song saves " + err);
  TestHost host;
  host.dir = out + "/state";
  const int W = 1500, H = 900;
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
  auto png = [&](const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  settle(0.2);
  check(app->openSong(file), "the app opens it");
  app->showArrangement(true);
  app->showDevices(true);
  settle(0.4);
  ui::ArrangeScreen* A = app->arrangement();
  dev::DevicesDock* D = app->devicesDock();
  auto S = [&] { return A->song(); };
  auto mfx = [&] { return S()->value().get("mfx"); };
  auto click = [&](SkPoint p, int button = 0, int clicks = 1) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    app->pointer({PointerEvent::Down, p.x(), p.y(), button, clicks, 0});
    app->pointer({PointerEvent::Up, p.x(), p.y(), button, clicks, 0});
    settle(0.2);
  };
  auto drag = [&](SkPoint a, SkPoint b) {
    app->pointer({PointerEvent::Move, a.x(), a.y()});
    app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
    for (int i = 1; i <= 8; ++i) { app->pointer({PointerEvent::Move, a.x() + (b.x() - a.x()) * i / 8, a.y() + (b.y() - a.y()) * i / 8, 0, 1, 0}); frame(); }
    app->pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, 0});
    settle(0.6);
  };
  auto inHead = [&](SkRect r) { const SkRect w = A->headers()->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  auto shown = [&] { return D->track() == (int)S()->tracks.size(); };
  A->selectTrack(0);
  settle();
  check(D->track() == 0 && D->chain()->panel("f1") && !A->masterSelected(), "the track's devices show first");

  // the FX button of the Master row: its effects, and back
  click(inHead(A->headers()->masterRect(2)));
  check(A->masterSelected() && shown() && D->chain()->panel("m1") && D->chain()->panel("m0") && !D->chain()->panel("f1"), "FX on the Master row shows the Master's effects");
  png("master-dock.png");
  const dev::TrackStrip* st = D->strip();
  const SkRect sr = st->winRect();
  auto at = [&](dev::TrackStrip::Part p) { const SkRect r = st->rect(p); return SkPoint{sr.left() + r.left() + 12, sr.top() + r.centerY()}; };
  check(std::fabs(20 * std::log10(st->vol()) + 3) < 0.05, "the strip stands at the Master's -3 dB");
  check(st->partAt({st->rect(dev::TrackStrip::Mute).centerX(), st->rect(dev::TrackStrip::Mute).centerY()}) == dev::TrackStrip::None, "no Mute, Solo or Pan on the Master");

  // a dial of a master effect
  ui::Dial* th = D->chain()->panel("m1") ? D->chain()->panel("m1")->dial("threshold") : nullptr;
  check(th != nullptr, "the Master compressor's Threshold dial shows");
  if (!th) return 1;
  const SkRect tr = th->winRect();
  drag({tr.centerX(), tr.top() + 2 + th->size() / 2}, {tr.centerX(), tr.top() + 2 + th->size() / 2 - 40});
  const double t1 = mfx().at(1).get("p").get("threshold").num();
  check(t1 > -11.5, "dragging it changes the song's Master compressor (" + std::to_string(t1) + " dB)");
  check(D->paramsSent > 0, "and the engine hears it while it moves");
  app->frame().cmds.run("edit.undo");
  settle(0.4);
  check(std::fabs(mfx().at(1).get("p").get("threshold").num() + 12) < 1e-6 && A->masterSelected() && shown(), "one Undo takes it back, the Master stays shown");
  check(std::fabs(D->chain()->panel("m1")->state().v.at("threshold") + 12) < 1e-6, "and the dial goes back too");

  // Bass mono
  click(at(dev::TrackStrip::BassMono));
  check(S()->value().get("bmono").get("on").boolean() && S()->value().get("bmono").get("f").num() == 120, "Bass mono on the Master, 120 Hz");
  check(fm::scene::build(S()->value()).get("masterBmono").num() == 120, "the engine's scene has it");
  check(fm::scene::build(S()->value()).get("masterFx").size() == 1, "and still counts the Master's effects from the first one that is on");
  click(at(dev::TrackStrip::BassMono));
  check(!S()->value().get("bmono").get("on").boolean() && fm::scene::build(S()->value()).get("masterBmono").isNull(), "off again");

  // the volume in the strip = the Master level
  const SkRect fr = st->rect(dev::TrackStrip::Readout);
  drag({sr.left() + fr.centerX(), sr.top() + fr.centerY()}, {sr.left() + fr.centerX(), sr.top() + fr.centerY() + 40});
  check(S()->masterDb < -4 && std::fabs(20 * std::log10(st->vol()) - S()->masterDb) < 0.1, "the strip's volume is the Master level (" + std::to_string(S()->masterDb) + " dB)");

  // adding and removing
  const dev::DeviceDef* lim = dev::Catalog::get().fx("limit");
  if (!lim) lim = dev::Catalog::get().fx("eq");
  D->browser()->onAdd(*lim);
  settle(0.4);
  check(mfx().size() == 3 && S()->tracks[0].fx.size() == 2 && D->chain()->panels().size() == 3, "an effect from the browser goes on the Master");
  D->browser()->onAdd(*dev::Catalog::get().inst("saw"));
  settle();
  check(S()->tracks[0].fx.size() == 2 && mfx().size() == 3 && S()->value().get("tracks").at(1).get("inst").get("preset").str() == "saw", "an instrument does not");
  S()->removeFx(-1, 2);
  A->edited(true);
  settle(0.4);
  check(mfx().size() == 2 && D->chain()->panels().size() == 2, "removed again");

  // a track is added while the Master shows: it stays; tracks cannot listen to the Master
  auto pick = dev::trackPickItems(dev::tracksAndMaster(S()->value()), "ts", "", [](std::string) {}, true);
  bool any = false;
  for (auto& m : pick) any |= m.label == "Master";
  check(!any, "the Master is no sidechain source");
  S()->deleteTrack(1);
  A->edited(true);
  settle(0.4);
  check(A->masterSelected() && shown() && D->chain()->panel("m1"), "a track goes away, the Master stays shown");

  // back: FX again, then the row itself, then the track's header
  click(inHead(A->headers()->masterRect(2)));
  check(!A->masterSelected() && D->track() == 0 && D->chain()->panel("f1"), "FX again goes back to the track");
  { SkRect r = A->headers()->masterRect(0); r.fRight = r.fLeft + 60; r.fBottom = r.fTop + 24; click(inHead(r)); }
  check(A->masterSelected() && shown(), "a click on the Master row selects it");
  A->selectTrack(0);
  settle();
  check(!A->masterSelected() && D->track() == 0 && D->chain()->panel("f1"), "the track that was selected before can be selected again");

  // the Mixer's Master strip
  A->toggleMixer();
  settle(0.4);
  if (ui::MixerStrip* ms = A->mixer()->master()) {
    const SkRect w = ms->winRect();
    click({w.centerX(), w.top() + 10});
    check(A->masterSelected() && shown(), "a click on the Mixer's Master strip selects it");
    png("master-mixer.png");
  } else check(false, "the Mixer has a Master strip");
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
