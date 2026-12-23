// Fortuan Native: the Browser in the whole app: all presets in one list, favourites, colour tags with names and tabs of their
// own, samples inside, what is kept for the next start. Pictures at retina size.
//   fortuan_native_browser_test --out DIR [--engine]     (exit 0 = every check passed)
// --engine (FN_ENGINE builds): only the listening part, with 421Thalamus: one click on a preset must give a sound.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <thread>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "devices/song_link.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "platform/fontmgr.h"
#include "rest/preset_listen.h"
#include "samples/install.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
using dev::BrowserDrawer;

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

struct App {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  const int W, H = 940;
  App(const std::string& o, const std::string& file, int width = 1500) : out(o), W(width) {
    host.dir = o + "/state";
    app = std::make_unique<AppCore>(host, 0, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->openSong(file), "the app opens the song");
    app->showArrangement(true);
    app->showDevices(true);
    settle(0.4);
  }
  void frame() {
    now += 1 / 60.0;
    if (!app->needsFrame(now)) return;
    ++frames;
    app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
    app->frameDone({2.0, -1, 1000 / 60.0});
  }
  long frames = 0;
  void settle(double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  void png(const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  }
  song::Song* song() { return app->arrangement()->song(); }
  dev::DevicesDock* dock() { return app->devicesDock(); }
  void click(SkPoint p, int button = 0, int times = 1) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int k = 1; k <= times; ++k) {
      app->pointer({PointerEvent::Down, p.x(), p.y(), button, k, 0});
      app->pointer({PointerEvent::Up, p.x(), p.y(), button, k, 0});
    }
    settle(0.25);
  }
  // a menu entry or button in the open layers (menus, dialogs), newest layer first
  ui::View* find(const std::string& label) {
    std::function<ui::View*(ui::View*)> go = [&](ui::View* v) -> ui::View* {
      if (v->hidden()) return nullptr;
      if (v->describe() == label) return v;
      for (auto& k : v->children()) if (ui::View* r = go(k.get())) return r;
      return nullptr;
    };
    auto L = app->ui().layers();
    for (size_t i = L.size(); i-- > 0;) if (ui::View* r = go(L[i])) return r;
    return nullptr;
  }
  bool pick(const std::string& label) {  // with the mouse
    ui::View* v = find(label);
    if (!v) { std::printf("     no \"%s\" open\n", label.c_str()); return false; }
    SkRect r = v->winRect();
    click({r.centerX(), r.centerY()});
    return true;
  }
  BrowserDrawer* B() { return dock()->browser(); }
  Value track(int i) { return song()->value().get("tracks").at((size_t)i); }
  ui::View* in(ui::View* v, const std::string& label) {
    if (v->hidden()) return nullptr;
    if (v->describe() == label) return v;
    for (auto& k : v->children()) if (ui::View* r = in(k.get(), label)) return r;
    return nullptr;
  }
  bool press(const std::string& label, int button = 0) {  // a button or tab of the Browser
    ui::View* v = in(B(), label);
    if (!v) { std::printf("     no \"%s\" in the Browser\n", label.c_str()); return false; }
    const SkRect r = v->winRect();
    click({r.centerX(), r.centerY()}, button);
    return true;
  }
  void type(const std::string& s) { TextEvent e; e.utf8 = s; app->text(e); settle(0.2); }
  int row(const std::string& name, const std::string& sub = "") {
    for (int i = 0; i < (int)B()->list()->count(); ++i) if (auto* it = B()->list()->at(i); it->name == name && (sub.empty() || it->sub == sub)) return i;
    return -1;
  }
  SkPoint at(const SkRect& r) {  // a place in the list, window points
    const SkRect w = B()->list()->winRect();
    const float k = w.width() / B()->list()->bounds().width();
    return {w.left() + r.centerX() * k, w.top() + r.centerY() * k};
  }
  std::string names() {
    std::string s;
    for (auto& g : B()->list()->sections()) for (auto& i : g.items) s += (s.empty() ? "" : ", ") + i.name;
    return s;
  }
};

const char* kSong = R"({"bpm":120,"master":0.8,"mfx":[],"tracks":[
 {"id":"ta","name":"Lead","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[]},
 {"id":"tb","name":"Drums","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"sends":{},"lanes":[],"clips":[],"fx":[]}]})";

std::string songFile(const std::string& out) {
  song::Song s;
  Value v;
  std::string err;
  check(fm::json::read(kSong, v, err), "the test song reads " + err);
  s.openValue(v, "");
  const std::string p = out + "/browser.421";
  check(s.save(p, err), "and saves " + err);
  return p;
}

void whole(const std::string& out) {
  const std::string file = songFile(out);
  std::string favName, blueName;
  {
    App a(out, file);
    // ---- the button at the top left
    ui::View* top = nullptr;
    std::function<void(ui::View*)> go = [&](ui::View* v) { if (v->hidden() || top) return; if (v->describe() == "Browser") { top = v; return; } for (auto& k : v->children()) go(k.get()); };
    go(a.app->arrangement());
    check(top != nullptr, "the button at the top left says Browser");
    if (top) a.click({top->winRect().centerX(), top->winRect().centerY()});
    check(a.dock()->browserOpen(), "a click opens the Browser");
    check(a.B()->hasSamples() && a.in(a.B(), "Samples"), "Samples is a tab in it");
    a.png("1-instruments.png");
    // ---- every preset in one list
    check(a.press("Presets"), "the Presets tab");
    size_t all = 0;
    for (bool inst : {true, false}) for (auto& g : dev::Catalog::get().groups(inst)) for (auto* d : g.items) all += d->presets.size();
    check(a.B()->list()->count() == all && all > 2000, "all presets of all devices together: " + std::to_string(a.B()->list()->count()) + " of " + std::to_string(all));
    a.png("2-presets.png");
    a.B()->setKind(1);
    a.settle();
    bool onlyInst = true;
    for (int i = 0; i < (int)a.B()->list()->count(); ++i) onlyInst &= a.B()->list()->at(i)->def->inst;
    check(onlyInst && a.B()->list()->count() > 900, "narrowed to the instruments' presets");
    a.B()->setQuery("bass sub");
    a.settle();
    bool fits = a.B()->list()->count() > 0;
    for (int i = 0; i < (int)a.B()->list()->count(); ++i) { const std::string& f = a.B()->list()->at(i)->find; fits &= f.find("bass") != std::string::npos && f.find("sub") != std::string::npos; }
    check(fits, "the search needs every word: " + std::to_string(a.B()->list()->count()) + " found");
    a.png("3-search.png");
    a.B()->setQuery("");
    // a device and a group on the left
    const auto rows = a.B()->deviceFilter()->rows();
    check(rows.size() > 20 && rows[0].name == "All", "the devices are listed at the left");
    const SkRect fr = a.B()->deviceFilter()->winRect(), r3 = a.B()->deviceFilter()->row(3);
    a.click({fr.left() + 40, fr.top() + r3.centerY() * fr.height() / a.B()->deviceFilter()->bounds().height()});
    check((int)a.B()->list()->count() == rows[3].n && a.B()->list()->at(0)->sub == rows[3].name, "a click on " + rows[3].name + " shows its " + std::to_string(rows[3].n) + " presets");
    a.png("4-one-device.png");
    // ---- a double-click puts the preset on the track
    const dev::BrowseItem p = *a.B()->list()->at(1);
    a.click(a.at(a.B()->list()->row(1)), 0, 1);
    check(dev::deviceType(a.track(0).get("inst")) == "saw" && a.B()->list()->selected() == 1, "one click only selects (and plays) it");
    a.click(a.at(a.B()->list()->row(1)), 0, 2);
    a.settle(.4);
    dev::DevicePanel* ip = a.dock()->chain()->panel("inst");
    check(ip && ip->state().type == p.def->type && ip->state().preset == p.preset, "a double-click puts " + p.sub + " with " + p.name + " on the track");
    a.app->arrangement()->undoRedo(false);
    a.settle(.4);
    check(dev::deviceType(a.track(0).get("inst")) == "saw", "undone in one step");
    // an effect's preset
    a.B()->setKind(2);
    a.B()->setQuery("hall");
    a.settle();
    const dev::BrowseItem fxp = *a.B()->list()->at(0);
    a.click(a.at(a.B()->list()->row(0)), 0, 2);
    a.settle(.4);
    const Value F = a.track(0).get("fx");
    dev::DevicePanel* fp = F.size() ? a.dock()->chain()->panel(std::string(F.at(0).get("id").str())) : nullptr;
    check(F.size() == 1 && fp && fp->state().type == fxp.def->type && fp->state().preset == fxp.preset, "an effect's preset adds the effect, which shows its name");
    // ---- stars and tags on presets
    a.click(a.at(a.B()->list()->star(0)));
    favName = fxp.name;
    check(a.B()->tags().favs().size() == 1 && a.B()->list()->at(0)->fav && a.track(0).get("fx").size() == 1, "the star marks it and adds nothing");
    a.click(a.at(a.B()->list()->dot(0)));
    check(a.find("Blue") != nullptr, "the dot opens the colours");
    a.png("5-tag-menu.png");
    a.pick("Blue");
    check(a.B()->list()->at(0)->tag == 6, "blue it is");
    a.type("My rooms");
    a.png("6-name-the-tag.png");
    { KeyEvent k; k.key = Key::Enter; k.down = true; a.app->key(k); }
    a.settle();
    check(a.B()->tags().name(6) == "My rooms", "the colour got its name: " + a.B()->tags().name(6));
    blueName = fxp.name;
    // a device card
    a.B()->clearSearch();
    a.press("Instruments");
    auto* c = a.B()->visibleCards()[2];
    const std::string dn = c->def().name;
    auto on = [&](const SkRect& r) { const SkRect w = c->winRect(); const float k = w.width() / c->bounds().width(); return SkPoint{w.left() + r.centerX() * k, w.top() + r.centerY() * k}; };
    a.click(on(c->dot()));
    a.pick("My rooms");
    check(c->tag == 6, "an instrument gets the same tag from its card");
    a.click(on(SkRect::MakeXYWH(20, 8, 4, 4)), 1);
    a.png("7-card-menu.png");
    check(a.pick("Add to Favourites") && c->fav, "and a star from its right-click menu");
    // ---- samples
    const std::string wavs = out + "/samples";
    fs::create_directories(wavs);
    std::vector<float> L(24000);
    for (size_t i = 0; i < L.size(); ++i) L[i] = 0.5f * std::sin((float)i * 0.05f) * std::exp(-(float)i / 6000);
    for (const char* n : {"Clap one", "Kick deep", "Rim"}) smp::writeWav(wavs + "/" + n + ".wav", L, L, 48000);
    auto& lib = a.app->samples()->lib;
    lib.addFolder(wavs);
    lib.listenNow();
    a.press("Samples");
    a.settle(.6);
    check(a.B()->samplesMode(), "the samples are shown inside the Browser");
    std::string kick;
    for (auto& s : lib.all()) if (s.name.find("Kick deep") == 0) kick = s.path;
    lib.setFav(kick, true);
    lib.setColor(kick, dev::kTagColors[5]);
    a.B()->marksChanged();
    a.settle();
    a.png("8-samples.png");
    // ---- the tabs of their own
    a.press("Favourites");
    check(a.B()->list()->count() == 3 && a.names().find(favName) != std::string::npos && a.names().find(dn) != std::string::npos && a.names().find("Kick deep") != std::string::npos,
          "Favourites holds the preset, the instrument and the sample: " + a.names());
    a.png("9-favourites.png");
    a.press("My rooms");
    check(a.B()->tagShown() == 6 && a.B()->list()->count() == 3, "the tag has a tab with its three things: " + a.names());
    a.png("10-tag.png");
    const int before = (int)a.song()->tracks[0].clips.size();
    const int sr = a.row(a.B()->list()->at(2)->name);
    a.click(a.at(a.B()->list()->row(sr)), 0, 2);
    a.settle(.3);
    int clips = 0;
    for (auto& t : a.song()->tracks) clips += (int)t.clips.size();
    check(clips == before + 1, "a double-click puts the sample into the song");
    // another tag, made with the button
    a.press("\xEF\xBC\x8B Tag");
    check(a.find("Green") && !a.find("Blue"), "New tag offers the colours that are free");
    a.pick("Green");
    a.type("Live set");
    { KeyEvent k; k.key = Key::Enter; k.down = true; a.app->key(k); }
    a.settle();
    check(a.B()->tagShown() == 4 && a.in(a.B(), "Live set"), "and opens its empty tab");
    a.png("11-new-tag.png");
    a.press("My rooms", 1);
    check(a.find("Rename\xE2\x80\xA6") != nullptr, "a right-click on a tag: rename, remove");
    a.png("12-tag-tab-menu.png");
    a.pick("Rename\xE2\x80\xA6");
    a.app->ui().topLayer();
    { KeyEvent k; k.key = Key::A; k.down = true; k.mods = kPrimary; a.app->key(k); }
    a.type("Rooms");
    { KeyEvent k; k.key = Key::Enter; k.down = true; a.app->key(k); }
    a.settle();
    check(a.B()->tags().name(6).find("Rooms") != std::string::npos, "renamed: " + a.B()->tags().name(6));
    a.B()->showTab(BrowserDrawer::Presets);
    a.settle(.3);
    // ---- quiet: nothing is drawn while nothing happens
    a.settle(1.5);
    const long f0 = a.frames;
    a.settle(1);
    check(a.frames - f0 <= 2, "an open Browser draws nothing by itself (" + std::to_string(a.frames - f0) + " frames in a second)");
    // ---- choosing for a new track, changing a device
    a.dock()->closeBrowser();
    a.app->frame().cmds.run("track.newInstrument");
    a.settle(.4);
    a.press("Presets");
    bool fit = a.B()->list()->count() > 900;
    for (int i = 0; i < (int)a.B()->list()->count(); ++i) fit &= a.B()->list()->at(i)->def->inst;
    check(fit, "+ Instrument: its Presets are only those of instruments");
    a.png("13-new-track.png");
    const dev::BrowseItem np = *a.B()->list()->at(4);
    const size_t had = a.song()->tracks.size();
    a.click(a.at(a.B()->list()->row(4)), 0, 2);
    a.settle(.4);
    int nt = -1;
    for (size_t i = 0; i < a.song()->tracks.size(); ++i) if (dev::deviceType(a.track((int)i).get("inst")) == np.def->type && a.song()->tracks[i].name == np.sub) nt = (int)i;
    check(a.song()->tracks.size() == had + 1 && nt >= 0, "a double-click makes the track with " + np.sub + ", " + np.name);
    a.app->arrangement()->selTrack = 0;
    a.dock()->setTrack(0);
    a.settle(.3);
    a.dock()->beginChange("inst");
    a.settle(.3);
    a.press("Presets");
    a.click(a.at(a.B()->list()->row(2)));
    const dev::BrowseItem sw = *a.B()->list()->at(2);
    check(dev::deviceType(a.track(0).get("inst")) == sw.def->type, "Change: one click swaps in " + sw.sub + ", " + sw.name);
    { KeyEvent k; k.key = Key::Escape; k.down = true; a.app->key(k); }
    a.settle(.3);
    check(dev::deviceType(a.track(0).get("inst")) == "saw" && !a.dock()->browserOpen(), "Escape brings the old one back");
    a.dock()->openBrowser(true);
    a.B()->showTab(BrowserDrawer::Tagged, 6);
    a.settle(.3);
  }
  // ---- the next start
  App b(out, file, 1100);
  b.app->arrangement()->onSamples();
  b.settle(.4);
  check(b.B()->tab() == BrowserDrawer::Tagged && b.B()->tagShown() == 6, "after a new start the Browser opens at the tab it was left at");
  check(b.B()->list()->count() == 3 && b.B()->tags().name(4) == "Live set", "tags, names and the sample's colour are there again: " + b.names());
  b.png("14-next-start-small.png");
  b.B()->setQuery("");
  // taking a tag away takes it off everything
  b.press(b.B()->tags().name(6), 1);
  b.pick("Take this tag off 3 things\xE2\x80\xA6");
  b.png("15-remove-tag.png");
  b.pick("Remove");
  b.settle(.3);
  check(b.B()->tags().count(6) == 0 && b.app->samples()->lib.marked(false, dev::kTagColors[5]) == 0 && b.B()->tab() == BrowserDrawer::Favourites, "a removed tag is gone from everything, the Browser goes on to Favourites");
  check(b.B()->list()->count() == 3, "the favourites stay");
  b.app->arrangement()->onSamples();
  b.settle(.2);
  check(!b.dock()->browserOpen(), "the button closes the Browser again");
}

void pure() {
  dev::Tags t;
  t.set("inst:saw", 6);
  t.set("fx:comp/a", 1);
  t.setFav("fx:comp/a", true);
  t.rename(6, "  Blue ones ");
  dev::Tags u;
  u.fromText(t.toText());
  check(u.of("inst:saw") == 6 && u.of("fx:comp/a") == 1 && u.fav("fx:comp/a") && u.name(6) == "Blue ones" && u.name(1) == "Red", "tags are written and read back");
  u.moved("fx:comp/a", "fx:comp/b");
  check(u.fav("fx:comp/b") && u.of("fx:comp/b") == 1 && !u.of("fx:comp/a"), "a renamed preset keeps its marks");
  u.clear(6);
  check(!u.of("inst:saw") && !u.named(6), "a cleared tag is gone with its name");
  u.fromText("{broken");
  check(u.favs().empty() && !u.count(1), "a damaged text means nothing is marked");
}

// one click on a preset gives a sound, with the real engine
void hear(const std::string& out) {
  App a(out, songFile(out));
  for (int i = 0; i < 100; ++i) { a.settle(0.05); std::this_thread::sleep_for(std::chrono::milliseconds(20)); }
  a.dock()->openBrowser(true);
  a.B()->showTab(BrowserDrawer::Presets);
  a.B()->setKind(1);
  a.settle();
  auto& e = a.app->arrangement()->engine();
  int silent = 0, tried = 0;
  std::set<const dev::DeviceDef*> seen;
  for (int i = 0; i < (int)a.B()->list()->count(); ++i) {  // one preset of every instrument
    const dev::BrowseItem it = *a.B()->list()->at(i);
    if (!seen.insert(it.def).second) continue;
    const int64_t f0 = e.previewFrames;
    const auto t0 = std::chrono::steady_clock::now();
    auto secs = [&] { return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); };
    a.B()->onHear(*it.def, it.preset);
    while (e.previewFrames == f0 && secs() < 12) { a.settle(0.02); e.poll(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    ++tried;
    if (e.previewFrames == f0) { ++silent; std::printf("     no sound: %s, %s\n", it.sub.c_str(), it.name.c_str()); }
    else {
      const float pk = rest::presetPeak();
      if (pk < 0.01f) ++silent;
      std::printf("     %-22s %-28s %5.0f ms  peak %.3f\n", it.sub.c_str(), it.name.c_str(), secs() * 1000, pk);
    }
  }
  check(tried > 20 && silent == 0, "one click plays a preset of each of " + std::to_string(tried) + " instruments (" + std::to_string(silent) + " silent)");
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "browser-out";
  bool engine = false;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
    else if (std::string(argv[i]) == "--engine") engine = true;
  }
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  if (engine) {
#ifdef FN_ENGINE
    song::useThalamus(argv[0]);
    hear(out);
#else
    check(false, "--engine needs a build with FN_ENGINE");
#endif
  }
  else { pure(); whole(out); }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
