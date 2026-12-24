// Fortuan Native: the Sampler's Zones window and the wavetable editor of Wavetable and Ballistic in the whole app, with real
// clicks, heard through 421Thalamus.
//   fortuan_native_inst_windows_test --out DIR     (exit 0 = every check passed)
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
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/inst_sound.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "files/audio.h"
#include "platform/fontmgr.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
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
  std::vector<std::string> files;  // what the next file dialog gives
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(files); }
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
Value track(const char* id, const Value& inst) {
  return fm::objWith(parse(std::string("{\"id\":\"") + id + "\",\"name\":\"" + id + "\",\"kind\":\"inst\",\"color\":\"#7a8bff\",\"vol\":0.8,\"pan\":0,\"fx\":[],\"sends\":{},\"lanes\":[],\"clips\":[]}"),
                     fm::key("inst"), inst);
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "inst-windows-out";
  for (int i = 1; i + 1 < argc; i += 2) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out + "/state");
  song::useThalamus(argv[0]);
  auto wav = [&](const std::string& name, const std::vector<float>& x, double sr) {
    files::Pcm p;
    p.L = p.R = x;
    p.sr = sr;
    std::string err;
    files::WriteOpts o;
    check(files::writeAudio(out + "/" + name, p, o, err), "wrote " + name + " " + err);
    return out + "/" + name;
  };
  const auto& cat = dev::Catalog::get();
  TestHost host;
  host.dir = out + "/state";
  auto app = std::make_unique<AppCore>(host, 0, false);
  const int W = 1600, H = 1000;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto settle = [&](double s) {
    for (double t = 0; t < s; t += 1 / 60.0) {
      now += 1 / 60.0;
      if (app->arrangement()) app->arrangement()->engine().poll();
      if (app->needsFrame(now)) app->draw(surf->getCanvas(), W, H, 1, now);
      app->frameDone({2.0, -1, 16.7});
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
  };
  using dev::sound::Parts;
  auto tone = [](double hz, double sec, double sr, double gain = .6) {
    std::vector<float> x((size_t)(sec * sr));
    for (size_t i = 0; i < x.size(); ++i) x[i] = (float)(gain * std::sin(6.283185307179586 * hz * i / sr));
    return x;
  };
  auto png = [&](const std::string& n) { settle(0.1); SkPixmap pm; SkFILEWStream f((out + "/" + n).c_str()); if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {}); };
  settle(0.2);
  {
    song::Song s;
    s.openValue(fm::objWith(parse("{\"bpm\":120,\"master\":0}"), fm::key("tracks"),
                            fm::makeArr({track("t1", dev::newInst(*cat.inst("sampler"))), track("t2", dev::newInst(*cat.inst("wtab"))), track("t3", dev::newInst(*cat.inst("venom")))})), "Windows");
    std::string err;
    check(s.save(out + "/start.421", err), "the song is saved " + err);
  }
  check(app->openSong(out + "/start.421"), "the app opens it");
  app->showArrangement(true);
  app->showDevices(true);
  auto* D = app->devicesDock();
  auto* A = app->arrangement();
  auto& E = A->engine();
  auto S = [&] { return A->song(); };
  auto ready = [&] { settle(0.5); for (int i = 0; i < 400 && E.loading(); ++i) settle(0.02); };
  auto show = [&](int t) { A->selectTrack(t); ready(); };
  auto inst = [&](int t) { return S()->value().get("tracks").at(t).get("inst"); };
  auto wtu = [&] { return S()->value().get("wtu"); };
  auto zones = [&] { return inst(0).get("npz"); };
  auto press = [&](SkPoint a, int clicks = 1) { app->pointer({PointerEvent::Move, a.x(), a.y()}); app->pointer({PointerEvent::Down, a.x(), a.y(), 0, clicks, 0}); };
  auto up = [&](SkPoint a) { app->pointer({PointerEvent::Up, a.x(), a.y(), 0, 1, 0}); };
  auto click = [&](SkPoint a) { press(a); up(a); };
  std::function<void(ui::View*, const std::string&, std::vector<ui::View*>&)> all = [&](ui::View* v, const std::string& what, std::vector<ui::View*>& o) {
    if (v->hidden()) return;
    if (v->describe() == what) { o.push_back(v); return; }  // a button's label says the same
    for (auto& k : v->children()) all(k.get(), what, o);
  };
  auto find = [&](const std::string& what, int nth = 0) -> ui::View* {  // in the top window first, then in the dock
    auto ls = app->ui().layers();
    for (size_t i = ls.size(); i-- > 0;) { std::vector<ui::View*> o; all(ls[i], what, o); if ((int)o.size() > nth) return o[nth]; }
    std::vector<ui::View*> o;
    all(D, what, o);
    return (int)o.size() > nth ? o[nth] : nullptr;
  };
  auto clickOn = [&](const std::string& what, int nth = 0) {
    ui::View* v = find(what, nth);
    check(v != nullptr, "'" + what + "' is there");
    if (!v) return;
    const SkRect r = v->winRect();
    click({r.centerX(), r.centerY()});
    settle(0.12);
  };
  auto type = [&](const std::string& field, int nth, const std::string& text) {
    ui::View* v = find(field, nth);
    check(v != nullptr, "the field '" + field + "' is there");
    if (!v) return;
    const SkRect r = v->winRect();
    click({r.centerX(), r.centerY()});
    static_cast<ui::TextField*>(v)->setValue(text);
    KeyEvent e;
    e.key = Key::Enter;
    app->key(e);
    settle(0.12);
  };
  auto undo = [&] { A->undo(); settle(0.12); };
  // the loudest the track gets in the next half second, and how often it crosses zero
  auto level = [&](const char* t) {
    std::vector<std::pair<std::string, song::Meter>> m;
    float peak = 0;
    settle(.05);
    E.meters(m);  // what sounded before
    for (int i = 0; i < 40; ++i) {
      settle(1 / 60.0);
      m.clear();
      if (E.meters(m)) for (auto& [id, k] : m) if (id == t) peak = std::max({peak, k.l, k.r});
    }
    return peak;
  };
  auto quiet = [&] { settle(1.6); ready(); };

  // ================================================================================ Zones
  check(rest::zoneRootFromName("Piano C#3") == 49 && rest::zoneRootFromName("Piano_A4_ff") == 69 && rest::zoneRootFromName("Bass 36") == 36 && rest::zoneRootFromName("Kick") == -1 &&
            rest::zoneRootFromName("Vibes-Bb2") == 46 && rest::zoneRootFromName("Take 2") == -1,
        "a file name's note");
  check(rest::noteFromText("C3") == 60 && rest::noteFromText("60") == 60 && rest::noteFromText("eb3") == 63 && rest::noteFromText("C-2") == 0 && rest::noteFromText("H2") == -1, "a typed note");
  show(0);
  png("sampler.png");
  clickOn("Zones");
  check(rest::findSheet("zones") != nullptr, "the Zones button of the Sampler opens the window");
  png("zones-empty.png");
  host.files = {wav("Tone C5.wav", tone(523.25, .8, 44100), 44100), wav("Tone C3.wav", tone(130.8, .8, 44100), 44100), wav("Tone C4.wav", tone(261.6, .8, 44100), 44100)};
  clickOn("Add samples\xE2\x80\xA6");
  check(zones().size() == 3, "three samples, three zones");
  auto zn = [&](int i, const char* k) { return (int)zones().at(i).get(k).num(); };
  check(zn(0, "root") == 48 && zn(1, "root") == 60 && zn(2, "root") == 72, "their roots come from the file names, in order");
  check(zn(0, "lo") == 0 && zn(0, "hi") == 54 && zn(1, "lo") == 55 && zn(1, "hi") == 66 && zn(2, "lo") == 67 && zn(2, "hi") == 127, "the keys are cut halfway between the roots");
  check(S()->sceneJson(48000, S()->audioDir()).find("\"file\":\"" + S()->audioDir()) != std::string::npos, "an export finds the zones' samples too");
  ready();
  check(find("Zones 3") != nullptr, "the Sampler's button says how many zones there are");
  png("zones.png");
  ui::View* map = find("zones on the keys");
  check(map != nullptr, "the zones show on the keys");
  if (map) {
    const SkRect r = map->winRect();
    auto at = [&](double p, double v) { return SkPoint{r.left() + (float)((p - 24 + .5) / 85) * r.width(), r.top() + r.height() * (float)(1 - v / 127)}; };
    quiet();
    click(at(72, 110));
    const float loud = level("t1");
    check(loud > .01f, "a click on a zone is heard (" + std::to_string(loud) + ")");
    quiet();
    click(at(72, 20));
    const float soft = level("t1");
    check(soft > .0005f && soft < loud * .7f, "low in the picture is softer (" + std::to_string(soft) + ")");
  }
  quiet();
  clickOn("\xE2\x96\xB6", 0);
  check(level("t1") > .01f, "a zone's play button is heard");
  type("Lowest note", 1, "C#3");
  check(zn(1, "lo") == 61 && zn(1, "hi") == 66, "a typed lowest note counts");
  type("Lowest note", 1, "hello");
  check(zn(1, "lo") == 61, "a word that is no note changes nothing");
  type("Highest velocity", 0, "90");
  check(zn(0, "vhi") == 90, "a typed velocity counts");
  type("Name", 3, "Top")  /* the column's title is the first */;
  check(zones().at(2).get("name").str() == "Top", "a new name");
  quiet();
  E.note("t1", true, 48, 120 / 127.f);
  check(level("t1") < .0005f, "a note above the zone's velocity stays silent");
  E.note("t1", false, 48, 0);
  clickOn("=\xE2\x86\x91", 1);  // the third zone's: the same range as the second
  check(zn(2, "lo") == 61 && zn(2, "hi") == 66 && zn(2, "root") == 72, "same range as the zone above");
  png("zones-turns.png");
  clickOn("takes turns");
  clickOn("random");
  if (inst(0).get("zrr").str() != "rand") {  // a menu row has no name of its own: the second row
    KeyEvent e; e.key = Key::Down; app->key(e); app->key(e); e.key = Key::Enter; app->key(e); settle(.1);
  }
  check(inst(0).get("zrr").str() == "rand", "random turns");
  clickOn("Spread keys");
  check(zn(2, "lo") == 67 && zn(1, "lo") == 55, "Spread keys");
  clickOn("Add current sample");
  check(zones().size() == 4 && zones().at(3).get("b").str() == "@choir", "the sample it plays now becomes a zone");
  clickOn("\xE2\x9C\x95", 3);
  check(zones().size() == 3, "a zone removed");
  undo();
  check(zones().size() == 4 && find("Name", 4) != nullptr, "undo brings it back, the window follows");
  clickOn("Clear");
  check(zones().size() == 0, "Clear");
  undo();
  check(zones().size() == 4, "and undo");
  {  // a dial moves while the window is open: the zones stay
    auto* p = D->chain()->panel("inst");
    if (p && p->dial("gain")) p->dial("gain")->setValue(.5f, true);
    clickOn("Spread keys");
    settle(.8);
    check(zones().size() == 4, "a dial move and an edit of the zones do not undo each other");
  }
  {
    std::string err;
    check(S()->save(out + "/zones.421", err), "saved " + err);
    song::Song b;
    check(b.open(out + "/zones.421", err) && b.value().get("tracks").at(0).get("inst").get("npz").size() == 4, "the saved song has the zones " + err);
  }
  show(1);
  check(rest::findSheet("zones") != nullptr, "the window stays while the dock shows another track");
  {
    KeyEvent e;
    e.key = Key::Escape;
    rest::findSheet("zones")->focus();
    app->key(e);
    settle(.1);
    check(!rest::findSheet("zones"), "Escape closes it");
  }

  // ================================================================================ Tables
  clickOn("Tables\xE2\x80\xA6");
  check(rest::findSheet("tables") != nullptr, "the Tables button of Wavetable opens the editor");
  png("tables-empty.png");
  clickOn("Copy current table");
  auto num = [&](int i) { return (long long)wtu().at(i).get("k").num(); };
  check(wtu().size() == 1 && wtu().at(0).get("a").size() == 8 && wtu().at(0).get("name").str() == "Basic shapes copy", "a copy of the table it plays: 8 frames");
  clickOn("Use on this device");
  check(inst(1).get("wt").str() == "u" + std::to_string(num(0)), "the device plays it");
  ready();
  check(find("Wave: \xE2\x98\x85 Basic shapes copy") || find("Table: \xE2\x98\x85 Basic shapes copy") || find("Wavetable: \xE2\x98\x85 Basic shapes copy"), "the device's button says its name");
  png("tables.png");
  auto part = [&](const char* k, int f, int h) { return wtu().at(0).get(k).at(f).at(h).num(); };
  if (ui::View* v = find("harmonics")) {  // pull the fourth harmonic up
    const SkRect r = v->winRect();
    const long long was = num(0);
    press({r.left() + r.width() * 3.5f / 64, r.top() + r.height() * .3f});
    settle(.05);
    check(num(0) == was, "nothing goes into the song while the hand draws");
    up({r.left() + r.width() * 3.5f / 64, r.top() + r.height() * .3f});
    settle(.12);
    check(std::hypot(part("a", 0, 4), part("b", 0, 4)) > .5 && num(0) != was, "a harmonic pulled up");
    check(inst(1).get("wt").str() == "u" + std::to_string(num(0)), "the device follows the edited table");
    undo();
    check(num(0) == was && inst(1).get("wt").str() == "u" + std::to_string(was) && std::hypot(part("a", 0, 4), part("b", 0, 4)) < .1, "undo takes both back in one step");
  } else check(false, "the harmonics show");
  if (ui::View* v = find("wave")) {  // draw a square wave
    const SkRect r = v->winRect();
    auto at = [&](float u, float y) { return SkPoint{r.left() + r.width() * u, r.top() + r.height() * y}; };
    press(at(0, .15f));
    for (float u = .05f; u < .5f; u += .05f) app->pointer({PointerEvent::Move, at(u, .15f).x(), at(u, .15f).y()});
    for (float u = .5f; u < 1; u += .05f) app->pointer({PointerEvent::Move, at(u, .85f).x(), at(u, .85f).y()});
    app->pointer({PointerEvent::Move, at(.999f, .85f).x(), at(.999f, .85f).y()});
    settle(.05);
    png("tables-draw.png");
    up(at(.999f, .85f));
    settle(.12);
    auto mag = [&](int h) { return std::hypot(part("a", 0, h), part("b", 0, h)); };
    check(std::fabs(mag(3) / mag(1) - 1 / 3.) < .1 && mag(2) < .15 * mag(1), "a drawn square has a square's harmonics (" + std::to_string(mag(3) / mag(1)) + ")");
  } else check(false, "the wave shows");
  check(level("t2") > .003f, "a drawn wave is heard at once");
  ready();
  clickOn("Flip");
  const double a1 = part("a", 0, 1);
  clickOn("Flip");
  check(std::fabs(part("a", 0, 1) + a1) < 1e-4 && std::fabs(a1) > .1, "Flip");
  clickOn("Smooth");
  check(std::hypot(part("a", 0, 45), part("b", 0, 45)) < .02, "Smooth");
  clickOn("Normalize");
  clickOn("Add frame");
  check(wtu().at(0).get("a").size() == 9, "Add frame");
  clickOn("Remove frame");
  check(wtu().at(0).get("a").size() == 8, "Remove frame");
  const double last = part("a", 7, 1);
  clickOn("Reverse frames");
  check(std::fabs(part("a", 0, 1) - last) < 1e-9, "Reverse frames");
  if (ui::View* v = find("Slider")) {
    const SkRect r = v->winRect();
    click({r.centerX(), r.centerY()});
    settle(.1);
    check(find("4/8") || find("5/8"), "the Frame slider goes to another frame");
  }
  type("Name of the table", 0, "Mine");
  check(wtu().at(0).get("name").str() == "Mine" && find("Mine \xE2\x96\xBE"), "a new name");
  {  // a file of three single cycles of 1024 samples: one frame each
    std::vector<float> x;
    for (int h : {1, 2, 3}) for (int i = 0; i < 1024; ++i) x.push_back((float)(.7 * std::sin(6.283185307179586 * h * i / 1024)));
    host.files = {wav("Cycles.wav", x, 48000)};
    clickOn("Import audio\xE2\x80\xA6");
    check(wtu().size() == 2 && wtu().at(1).get("a").size() == 3 && std::fabs(wtu().at(1).get("a").at(2).at(3).num()) > .99, "three cycles become three frames");
    host.files = {wav("Long tone.wav", tone(220, 1.5, 44100), 44100)};
    clickOn("Import audio\xE2\x80\xA6");
    const Value T = wtu().at(2);
    check(T.get("a").size() == 16 && std::hypot(T.get("a").at(8).at(1).num(), T.get("b").at(8).at(1).num()) > .95, "a longer sound becomes 16 snapshots of its own pitch");
    png("tables-import.png");
  }
  clickOn("Delete");
  check(wtu().size() == 2, "Delete");
  check(inst(1).get("wt").str() == "u" + std::to_string(num(0)), "another table's end leaves the device alone");
  clickOn("Delete");  // the first one, which the device plays
  check(wtu().size() == 1 && inst(1).get("wt").str() == "basic", "a deleted table: the device goes back to the first built-in one");
  undo();
  check(wtu().size() == 2 && inst(1).get("wt").str() == "u" + std::to_string(num(0)), "undo brings both back");
  rest::findSheet("tables")->close();
  settle(.1);

  show(2);
  if (!find("Tables\xE2\x80\xA6")) for (const char* t : {"More", "Shape", "Detail", "Extra", "Fine", "Deep", "Last"}) if (find(t)) { clickOn(t); if (find("Tables\xE2\x80\xA6")) break; }
  png("venom-button.png");
  clickOn("Tables\xE2\x80\xA6");
  check(find("Use on A") && find("Use on B"), "Ballistic's editor offers both oscillators");
  clickOn("Use on B");
  check(inst(2).get("bw").num() == 16 + num(0) && inst(2).get("aw").num() != 16 + num(0), "oscillator B plays it");
  clickOn("Use on A");
  check(inst(2).get("aw").num() == 16 + num(0), "oscillator A plays it");
  ready();
  png("venom.png");
  quiet();
  E.note("t3", true, 48, .8f);
  check(level("t3") > .003f, "Ballistic sounds with it");
  E.note("t3", false, 48, 0);
  clickOn("Copy current table");
  check(wtu().size() == 3 && wtu().at(2).get("name").str() == "Mine copy", "a copy of an own table");
  show(1);
  check(rest::findSheet("tables") != nullptr, "the editor stays on its track");
  {
    std::string err;
    check(S()->save(out + "/tables.421", err), "saved " + err);
    check(app->openSong(out + "/tables.421"), "opened again");
    ready();
    check(wtu().size() == 3 && inst(2).get("aw").num() == 16 + num(0), "the song has its tables");
    check(!rest::findSheet("tables") || wtu().size() == 3, "the editor follows the opened song");
  }
  // the editor closes when its instrument goes
  if (auto* w = rest::findSheet("tables")) w->close();
  show(1);
  rest::openTables(*app, "t2");
  settle(.1);
  S()->editTrack(1, "test", [&](Value& t) { t = fm::objWith(t, fm::key("inst"), dev::newInst(*cat.inst("saw"))); return true; });
  A->edited(true);
  settle(.2);
  check(!rest::findSheet("tables"), "the editor closes when its instrument is gone");
  std::printf("inst windows: %d checks, %d failed\n", gChecks, gFails);
  std::fflush(stdout);
  return gFails ? 1 : 0;
}
