// Fortuan Native: devices picked in the chain, groups of them, and the user's library, in the whole app with mouse and keys.
//   fortuan_native_groups_test --out DIR [--theme ID]     (exit 0 = every check passed)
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
#include "song/fx_groups.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
using dev::BrowserDrawer;

namespace {
int gFails = 0, gChecks = 0;
std::string gTheme;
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
    if (!gTheme.empty()) app->frame().prefs.set("look.theme", frame::Json(gTheme));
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


const char* kSong = R"({"bpm":120,"master":0.8,"mfx":[{"id":"m1","type":"comp","on":true},{"id":"m2","type":"eq","on":true}],"tracks":[
 {"id":"ta","name":"Lead","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],
  "fx":[{"id":"e1","type":"eq","on":true},{"id":"e2","type":"comp","on":true},{"id":"e3","type":"delay","on":false},{"id":"e4","type":"reverb","on":true}]},
 {"id":"tb","name":"Bass","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],"clips":[],"fx":[]}]})";

std::string songFile(const std::string& out) {
  song::Song s;
  Value v;
  std::string err;
  check(fm::json::read(kSong, v, err), "the test song reads " + err);
  s.openValue(v, "");
  const std::string p = out + "/groups.421";
  check(s.save(p, err), "and saves " + err);
  return p;
}

struct G : App {
  using App::App;
  std::string fx(int t = 0) {  // "eq [comp delay] reverb" as it is in the song (t -1 = the Master)
    const Value F = t < 0 ? song()->value().get("mfx") : track(t).get("fx");
    std::string s, open;
    for (size_t i = 0; i < F.size(); ++i) {
      const auto g = song::fxTag(F.at(i)).id;
      if (g != open && !open.empty()) s += "]";
      s += s.empty() ? "" : " ";
      if (g != open && !g.empty()) s += "[";
      open = g;
      s += std::string(F.at(i).get("type").str());
    }
    return s + (open.empty() ? "" : "]");
  }
  void reveal(const std::string& id) { dock()->chain()->reveal(id); settle(0.6); }  // scrolls the chain to it
  SkPoint rail(const std::string& id) {  // the name of a device in the chain
    reveal(id);
    for (auto& s : dock()->chain()->spots()) {
      if (s.id != id) continue;
      std::function<const ui::View*(const ui::View*)> go = [&](const ui::View* v) -> const ui::View* {
        if (v->describe().rfind("rail ", 0) == 0) return v;
        for (auto& k : v->children()) if (auto* r = go(k.get())) return r;
        return nullptr;
      };
      const ui::View* r = go(s.v);
      const SkRect w = (r ? r : s.v)->winRect();
      return {r ? w.centerX() : w.left() + 12, w.centerY()};
    }
    std::printf("     no device %s\n", id.c_str());
    return {0, 0};
  }
  void tap(SkPoint p, uint32_t mods = 0, int clicks = 1) {
    app->pointer({PointerEvent::Move, p.x(), p.y()});
    for (int k = 1; k <= clicks; ++k) {
      app->pointer({PointerEvent::Down, p.x(), p.y(), 0, k, mods});
      app->pointer({PointerEvent::Up, p.x(), p.y(), 0, k, mods});
    }
    settle(0.3);
  }
  void drag(SkPoint a, SkPoint b, const std::string& pic = "", uint32_t mods = 0) {
    app->pointer({PointerEvent::Move, a.x(), a.y()});
    app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, mods});
    for (int i = 1; i <= 10; ++i) {
      app->pointer({PointerEvent::Move, a.x() + (b.x() - a.x()) * i / 10, a.y() + (b.y() - a.y()) * i / 10, 0, 1, mods});
      settle(0.03);
    }
    settle(0.2);
    if (!pic.empty()) png(pic);
    app->pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, mods});
    settle(0.4);
  }
  void key(Key k, uint32_t mods = 0) {
    KeyEvent e;
    e.key = k;
    e.mods = mods;
    app->key(e);
    e.down = false;
    app->key(e);
    settle(0.3);
  }
  void selectTrack(int i) { app->arrangement()->selectTrack(i); settle(0.4); }
  dev::ChainHead* head() { auto& h = dock()->chain()->heads(); return h.empty() ? nullptr : h[0]; }
  SkPoint mid(const ui::View* v) {
    if (head()) reveal(head()->group().ids[0]);
    const SkRect r = v->winRect();
    return {r.centerX(), r.centerY()};
  }
  SkPoint headName() { return mid(in(head(), "rail " + head()->group().name)); }
  size_t picks() { return dock()->picked().size(); }
  std::string lib(const std::string& f) { return host.libraryDir() + "/" + f; }
};

void groups(G& a) {
  a.selectTrack(0);
  a.png("01-before.png");
  a.tap(a.rail("e1"));
  check(a.picks() == 1, "a click on a device's name picks it");
  a.tap(a.rail("e2"), kPrimary);
  check(a.picks() == 2, "Cmd + click picks one more");
  a.tap(a.rail("e2"), kPrimary);
  check(a.picks() == 1, "and drops it again");
  a.tap(a.rail("e3"), kShift);
  check(a.picks() == 3, "Shift + click picks up to there");
  a.png("02-picked.png");
  const std::string tracks = a.song()->value().get("tracks").at(0).get("grp").isNull() ? "" : "grouped";
  a.key(Key::G, kPrimary);
  check(a.fx() == "[eq comp delay] reverb", "Cmd + G groups them: " + a.fx());
  check(a.song()->tracks.size() == 2 && tracks.empty(), "and no tracks");
  check(a.head() != nullptr, "the group has a head in the chain");
  if (!a.head()) return;
  a.png("03-group.png");
  a.key(Key::Z, kPrimary);
  check(a.fx() == "eq comp delay reverb", "undo takes the group away: " + a.fx());
  a.key(Key::Z, kPrimary | kShift);
  check(a.fx() == "[eq comp delay] reverb", "redo brings it back");
  // switch, fold
  a.tap(a.mid(a.head()->powerButton()));
  const Value off = a.track(0).get("fx");
  check(!off.at(0).get("on").boolean() && !off.at(1).get("on").boolean() && off.at(3).get("on").boolean(), "its switch turns the group off, nothing else");
  a.tap(a.mid(a.head()->powerButton()));
  const Value on = a.track(0).get("fx");
  check(on.at(0).get("on").boolean() && on.at(1).get("on").boolean() && !on.at(2).get("on").boolean(), "on again: the one that was off stays off");
  a.tap(a.mid(a.head()->foldButton()));
  check(a.head()->group().folded, "it folds");
  a.png("04-folded.png");
  a.tap(a.headName(), 0, 2);
  check(!a.head()->group().folded, "a double-click on its name unfolds it");
  // the right-click ways
  a.click(a.headName(), 1);
  a.png("05-group-menu.png");
  check(a.pick("Ungroup"), "its menu has Ungroup");
  check(a.fx() == "eq comp delay reverb", "ungrouped: " + a.fx());
  a.tap(a.rail("e2"));
  a.tap(a.rail("e3"), kPrimary);
  a.click(a.rail("e3"), 1);
  a.png("06-picked-menu.png");
  check(a.pick("Group"), "the menu of picked devices has Group");
  check(a.fx() == "eq [comp delay] reverb", "grouped by the menu: " + a.fx());
}

void saving(G& a) {
  // the floppy disk
  a.tap(a.mid(a.head()->saveButton()));
  a.png("07-save.png");
  a.key(Key::A, kPrimary);
  a.type("Warm echo");
  a.key(Key::Enter);
  check(fs::exists(a.lib("Device chains/Warm echo.421")), "the floppy disk saves the chain as a file of the library");
  a.png("08-saved.png");
  check(a.pick("Show it"), "the note has a way there");
  check(a.B()->tab() == BrowserDrawer::Library && a.row("Warm echo") >= 0 && a.B()->list()->selected() == a.row("Warm echo"), "it opens the Library tab with the chain chosen");
  a.png("09-library.png");
  // the whole group dragged onto the open Library
  a.app->showDevices(true);
  const SkRect lib = a.B()->list()->winRect();
  a.drag(a.headName(), {lib.centerX(), lib.top() + 60}, "10-drag-to-library.png");
  a.key(Key::A, kPrimary);
  a.type("Dragged in");
  a.key(Key::Enter);
  check(fs::exists(a.lib("Device chains/Dragged in.421")), "a group dragged into the library is saved");
  check(a.fx() == "eq [comp delay] reverb", "and stays on its track");
  check(a.row("Dragged in") >= 0, "the open Library shows it at once");
  // onto another track
  a.selectTrack(1);
  const int r = a.row("Warm echo");
  if (r >= 0) a.click(a.at(a.B()->list()->row(r)), 0, 2);
  check(a.fx(1) == "[comp delay]", "a double-click adds the chain to the selected track, as a group: " + a.fx(1));
  const Value F = a.track(1).get("fx");
  check(F.size() == 2 && F.at(0).get("id").str() != "e2" && !F.at(1).get("on").boolean() && song::fxTag(F.at(0)).name == "Warm echo", "with new ids, its settings and its name");
  a.png("11-added.png");
  a.key(Key::Z, kPrimary);
  check(a.fx(1).empty(), "one undo takes it off: " + a.fx(1));
  if (r >= 0) a.drag(a.at(a.B()->list()->row(r)), a.rail("inst"), "12-drag-to-chain.png");
  check(a.fx(1) == "[comp delay]", "dragged onto the devices: " + a.fx(1));
  // search
  a.B()->showTab(BrowserDrawer::Library);
  a.settle();
  // rename, delete
  a.click(a.at(a.B()->list()->row(a.row("Dragged in"))), 1);
  a.png("13-library-menu.png");
  check(a.pick("Rename\xE2\x80\xA6"), "its menu has Rename");
  a.key(Key::A, kPrimary);
  a.type("Second");
  a.key(Key::Enter);
  check(fs::exists(a.lib("Device chains/Second.421")) && !fs::exists(a.lib("Device chains/Dragged in.421")) && a.row("Second") >= 0, "renamed");
  a.click(a.at(a.B()->list()->row(a.row("Second"))), 1);
  check(a.pick("Delete\xE2\x80\xA6"), "and Delete");
  a.settle();
  check(a.pick("Delete"), "which asks first");
  check(!fs::exists(a.lib("Device chains/Second.421")) && a.row("Second") < 0, "deleted");
  a.dock()->closeBrowser();
  a.settle();
}

void more(G& a) {
  // an instrument with its effects
  a.selectTrack(0);
  a.tap(a.rail("inst"));
  a.tap(a.rail("e2"), kShift);
  a.key(Key::G, kPrimary);
  a.settle();
  check(a.head() && a.head()->group().inst, "a group can hold the instrument: " + a.fx());
  a.png("14-with-instrument.png");
  a.tap(a.mid(a.head()->saveButton()));
  a.key(Key::A, kPrimary);
  a.type("Lead sound");
  a.key(Key::Enter);
  check(fs::exists(a.lib("Device chains/Lead sound.421")), "and is saved with it");
  // the pill in the bar with the Browser closed
  const SkPoint from = a.headName();
  const SkRect bar = a.dock()->winRect();
  a.drag(from, {bar.centerX(), bar.top() + 12}, "15-pill.png");
  a.png("16-pill-dropped.png");
  a.key(Key::Escape);
  // the Master
  a.app->arrangement()->selectMaster();
  a.settle(0.4);
  a.tap(a.rail("m1"));
  a.tap(a.rail("m2"), kShift);
  a.key(Key::G, kPrimary);
  check(a.fx(-1) == "[comp eq]", "the Master's devices group too: " + a.fx(-1));
  if (a.head()) {
    a.tap(a.mid(a.head()->saveButton()));
    a.key(Key::A, kPrimary);
    a.type("Glue");
    a.key(Key::Enter);
  }
  check(fs::exists(a.lib("Device chains/Glue.421")), "and go into the library");
  // Cmd + G with the keyboard on the tracks still groups tracks
  a.selectTrack(0);
  a.dock()->pick({});
  a.app->arrangement()->focus();
  a.settle();
  const size_t n = a.song()->tracks.size();
  a.key(Key::G, kPrimary);
  check(a.song()->tracks.size() == n + 1, "Cmd + G on tracks still groups tracks");
  a.key(Key::Z, kPrimary);
  // saved and opened again
  std::string err;
  const std::string f = a.out + "/again.421", was = a.fx();
  check(a.song()->save(f, err), "the song saves " + err);
  song::Song s;
  check(s.open(f, err), "and opens " + err);
  check(!song::fxTag(s.value().get("tracks").at(0).get("fx").at(0)).id.empty(), "with its groups");
}
}  // namespace

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "groups-out";
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
    else if (std::string(argv[i]) == "--theme" && i + 1 < argc) gTheme = argv[++i];
  }
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  {
    G a(out, songFile(out), 1600);
    groups(a);
    if (a.head()) { saving(a); more(a); }
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
