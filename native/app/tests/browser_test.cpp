// Fortuan Native: the Browser in the whole app: all presets in one list, favourites, colour tags with names and tabs of their
// own, samples inside, what is kept for the next start. Pictures at retina size.
//   fortuan_native_browser_test --out DIR [--theme ID] [--engine]     (exit 0 = every check passed)
// --theme: the same checks and pictures in another theme (flat = the flat design language)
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
#include <tuple>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/menu_icons.h"
#include "core/ui/widgets.h"
#include "devices/dock.h"
#include "devices/quick_add.h"
#include "devices/sketch_picker.h"
#include "mixer/mixer.h"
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
  App(const std::string& o, const std::string& file, int width = 1500, bool own = true) : out(o), W(width) {
    host.dir = o + "/state";
    app = std::make_unique<AppCore>(host, 0, false);
    if (!gTheme.empty()) app->frame().prefs.set("look.theme", frame::Json(gTheme));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
    settle(0.2);
    check(app->openSong(file), "the app opens the song");
    app->showArrangement(true);
    app->showDevices(true);
    if (own) { app->devicesDock()->setBrowserFloat("1 1300 560"); }  // a window of its own; side(), room(), slim() and quick() try the panel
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

void key(App& a, Key k, uint32_t mods = 0) {
  KeyEvent e;
  e.key = k;
  e.down = true;
  e.mods = mods;
  a.app->key(e);
  a.settle(.3);
}

// List, Columns, Gallery, the preview, the keys
void views(App& a) {
  using dev::BrowseView;
  auto* B = a.B();
  auto* L = B->list();
  auto hit = [&](Key k, uint32_t mods) { KeyEvent e; e.key = k; e.mods = mods; a.app->key(e); };
  auto head = [&](int col, int button = 0) {
    const SkRect w = B->tableHead()->winRect(), r = B->tableHead()->name(col);
    a.click({w.left() + r.centerX() * B->tableHead()->winScale(), w.top() + r.centerY() * B->tableHead()->winScale()}, button);
  };
  a.press("Effects");
  a.press("List");
  a.settle();
  check(B->view() == BrowseView::List && B->visibleCards().empty() && L->count() > 60 && !B->tableHead()->hidden(), "List: the effects as " + std::to_string(L->count()) + " lines under a heading");
  check(L->cols.slots(L->bounds().width()).size() == 5, "with name, kind, maker, presets and what it does");
  check(!a.dock()->chain()->parent()->hidden(), "the devices stay in view");
  a.click(a.at(L->row(3)));
  check(L->selected() == 3 && B->preview()->shown().has && B->preview()->shown().it.name == L->at(3)->name && !B->preview()->hidden(), "a click shows it in the preview: " + B->preview()->shown().it.name);
  check(!B->preview()->shown().about.empty(), "with what it does");
  a.png("40-list.png");
  a.press("No groups");
  head(3);
  check(B->sort() == BrowserDrawer::Count && L->at(0)->def->presets.size() >= L->at(1)->def->presets.size() && L->at(0)->def->presets.size() > L->at(40)->def->presets.size(), "a click on Presets: the most first, " + std::to_string(L->at(0)->def->presets.size()));
  head(3);
  check(L->at(0)->def->presets.size() <= L->at(40)->def->presets.size(), "once more: the other way round");
  head(0);
  check(B->sort() == BrowserDrawer::Name && L->at(0)->name <= L->at(1)->name, "a click on Name: by name");
  a.png("41-list-by-name.png");
  head(1, 1);
  a.png("42-list-columns-menu.png");
  a.pick("Maker");
  hit(Key::Escape, 0);
  a.settle();
  check(L->cols.slots(L->bounds().width()).size() == 4, "a right-click hides a column");
  {  // the line between two columns
    const SkRect w = B->tableHead()->winRect(), r = B->tableHead()->name(1);
    const float was = L->cols.slots(L->bounds().width())[1].w;
    const float z = B->tableHead()->winScale();  // the drawer may stand a little smaller
    const SkPoint p{w.left() + r.right() * z, w.top() + r.centerY() * z};
    a.app->pointer({PointerEvent::Move, p.x(), p.y()});
    a.app->pointer({PointerEvent::Down, p.x(), p.y(), 0, 1, 0});
    for (int k = 1; k <= 4; ++k) a.app->pointer({PointerEvent::Move, p.x() + k * 10 * z, p.y(), 0, 0, 0});
    a.app->pointer({PointerEvent::Up, p.x() + 40 * z, p.y(), 0, 1, 0});
    a.settle();
    check(std::fabs(L->cols.slots(L->bounds().width())[1].w - was - 40) < 2, "a column is dragged wider");
  }
  a.press("No groups");
  B->setSort(BrowserDrawer::Usual);
  a.settle();
  {  // a heading folds
    const size_t n = L->count(), in = L->sections()[0].items.size();
    const SkRect w = L->winRect();
    a.click({w.left() + 30, w.top() + 12});
    check(L->count() == n - in, "a click on a heading folds its group");
    a.click({w.left() + 30, w.top() + 12});
    check(L->count() == n, "and opens it again");
  }
  a.press("Preview");
  check(B->preview()->hidden(), "the preview goes away");
  a.press("Preview");
  a.press("Search devices");
  a.type("reverb");
  check(L->count() >= 1 && L->count() < 30, "the search narrows the list: " + std::to_string(L->count()));
  B->clearSearch();
  B->setMode(false);
  // ---- Columns
  a.press("Instruments");
  a.press("Columns");
  a.settle();
  auto* C = B->columns();
  check(!C->hidden() && C->levels() == 1 && C->nodes(0).size() > 3, "Columns: the groups of instruments");
  C->open(0, 0);
  a.settle();
  check(C->levels() == 2 && !C->nodes(1).empty() && C->nodes(1)[0].item, "a group shows its instruments beside it");
  const SkRect cw = C->winRect(), r1 = C->row(1, 0);
  a.click({cw.left() + r1.centerX() - 20, cw.top() + r1.centerY()});
  check(C->levels() == 3 && B->preview()->shown().it.name == C->nodes(1)[0].name, "an instrument shows its presets, and itself in the preview: " + std::to_string(C->nodes(2).size()));
  hit(Key::Right, 0);
  a.settle();
  check(C->level() == 2 && C->picked(2) == 0, "the right arrow goes in");
  hit(Key::Down, 0);
  a.settle();
  check(C->picked(2) == 1, "the down arrow goes on");
  a.png("43-columns.png");
  while (C->current() && !C->current()->item && C->level() < 5) { hit(Key::Right, 0); a.settle(); }
  const std::string preset = C->current() ? C->current()->name : "";
  check(C->current() && C->current()->it.kind == dev::BrowseItem::Preset, "in the last column there are presets: " + preset);
  check(B->preview()->shown().has, "and the preview shows it");
  a.press("Presets");
  a.press("All devices");
  a.settle();
  check(C->levels() == 1 && C->nodes(0).size() > 80, "Presets in Columns: every device");
  C->open(0, 2);
  a.settle();
  a.png("44-columns-presets.png");
  // ---- Gallery
  a.press("Gallery");
  a.settle();
  check(L->selected() == 0 && B->preview()->shown().has && !B->preview()->hidden() && B->preview()->bounds().width() > 700, "Gallery: one large");
  check(!a.dock()->chain()->parent()->hidden(), "the devices stay in view");
  hit(Key::Right, 0);
  a.settle();
  check(L->selected() == 1, "the arrows go along the strip");
  a.press("Effects");
  a.settle();
  a.click(a.at(L->row(4)));
  check(L->selected() == 4 && B->preview()->shown().it.name == L->at(4)->name, "a click in the strip");
  a.png("45-gallery.png");
  // ---- the Samples tab
  a.press("Samples");
  a.settle();
  a.press("Pictures");
  a.settle();
  a.png("46-samples-pictures.png");
  a.press("Columns");
  a.settle();
  a.png("47-samples-columns.png");
  a.press("List");
  a.settle();
  a.png("48-samples-list.png");
  a.press("Effects");
  a.press("Gallery");
  a.settle();
  // ---- the keys, and what is kept
  const std::string kept = [&] { std::string s; auto was = B->saveLook; B->saveLook = [&](const std::string& t) { s = t; }; dev::BrowseLook l = B->look(); l.size = 160; B->change(l); B->saveLook = was; return s; }();
  a.click(a.at(L->row(2)));
  hit(Key::Num2, kPrimary);
  a.settle();
  check(B->view() == BrowseView::List, "Cmd/Ctrl+2: the List");
  B->setLook(kept);
  a.settle();
  check(B->view() == BrowseView::Gallery && B->look().size == 160 && (B->look().off & 4), "the view, the size and the hidden column are kept");
  B->setLook("2 0 0 1");
  a.settle();
  check(B->view() == BrowseView::Pictures && B->look().size == 124, "the large pictures of before open as pictures");
  B->setLook("0 0 0 1 100 24 0 210");
  a.settle();
  check(B->view() == BrowseView::Overview && B->visibleCards().size() > 60, "back to the Overview");
}

// views, order, no groups, the All tab, the pill, a window of its own
void looks(App& a) {
  auto* B = a.B();
  auto names = [&] { std::vector<std::string> v; for (auto* c : B->visibleCards()) v.push_back(c->def().name); return v; };
  auto low = [](std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; };
  auto sorted = [&](const std::vector<std::string>& v) { for (size_t i = 1; i < v.size(); ++i) if (low(v[i]) < low(v[i - 1])) return false; return !v.empty(); };
  a.press("Effects");
  const auto usual = names();
  a.press("No groups");
  a.settle();
  auto flat = names();
  check(flat.size() == usual.size() && sorted(flat) && flat != usual, "No groups: all " + std::to_string(flat.size()) + " effects in one list by name");
  check(!a.in(B, "group MIDI") && a.in(B, "group All effects"), "with one heading");
  a.png("20-effects-no-groups.png");
  auto size = [&](float z) { dev::BrowseLook l = B->look(); l.size = z; B->change(l); a.settle(); };  // the slider
  size(100);
  a.press("Pictures");
  a.settle();
  check(B->visibleCards()[0]->bounds().height() > 60 && !a.dock()->chain()->parent()->hidden(), "small pictures, the devices stay in view");
  a.png("21-effects-small.png");
  a.press("No groups");
  size(124);
  check(B->visibleCards()[0]->bounds().height() > 90 && !a.dock()->chain()->parent()->hidden(), "large pictures, the devices still there");
  a.png("22-effects-large.png");
  a.press("Presets");
  a.settle();
  check(B->list()->view() == dev::BrowseView::Pictures && B->list()->row(0).height() > 90, "presets as large pictures too");
  a.png("23-presets-large.png");
  const SkRect one = B->list()->row(1);
  a.click(a.at(one));
  check(B->list()->selected() == 1, "a click finds the card under it");
  size(100);
  a.png("24-presets-small.png");
  a.press("Overview");
  a.press("All");
  a.settle();
  std::set<int> kinds;
  for (auto& g : B->list()->sections()) for (auto& i : g.items) kinds.insert((int)i.kind);
  check(kinds.size() == 3 && B->list()->count() > 2400, "All: devices, presets and samples together, " + std::to_string(B->list()->count()));
  a.png("25-all.png");
  a.press("No groups");
  a.settle();
  check(B->list()->sections().size() == 1, "All without groups is one single list");
  a.press("Sort");
  a.png("26-sort-menu.png");
  a.pick("Favourites first");
  a.settle();
  check(B->sort() == BrowserDrawer::Starred && B->list()->at(0)->fav && B->list()->at(2)->fav && !B->list()->at(3)->fav, "sorted by favourites: the three stars are on top");
  a.png("27-all-one-list.png");
  B->setSort(BrowserDrawer::Colour);
  a.settle();
  check(B->list()->at(0)->tags && B->list()->at(2)->tags && !B->list()->at(3)->tags, "sorted by colour: what has a tag is on top");
  B->setSort(BrowserDrawer::Name, true);
  a.settle();
  check(low(B->list()->at(0)->name) > low(B->list()->at(500)->name), "by name the other way round");
  B->setSort(BrowserDrawer::Usual);
  B->setGroups(true);
  a.press("Instruments");
  a.settle();
  // ---- the window pill
  ui::WinTab* pill = ui::winTabOf(B);
  check(pill && pill->shut && pill->gear, "the Browser has the pill of every window");
  if (!pill) return;
  a.click({pill->gear->winRect().centerX(), pill->gear->winRect().centerY()});
  check(a.find("Left") && a.find("Right") && a.find("Own window") && a.find("Columns"), "its gear: left, right or own window, and the views");
  check(!a.find("Wide, over the devices"), "nothing in it makes the Browser wide over the devices");
  a.png("28-pill-menu.png");
  key(a, Key::Escape);
  ui::View* w = a.dock()->browserWindow();
  check(w && a.dock()->browserOpen() && a.dock()->browserFloats() && a.app->ui().hasLayer(w) && !a.dock()->chain()->parent()->hidden(), "it is a window over the app, the devices stay");
  a.png("29-own-window.png");
  const SkRect r0 = w->winRect();
  check(std::fabs(B->winRect().width() - r0.width()) < 1 && std::fabs(B->winRect().height() - r0.height()) < 1, "the Browser fills it");
  auto drag = [&](SkPoint from, SkPoint by) {
    a.app->pointer({PointerEvent::Move, from.x(), from.y()});
    a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
    for (int i = 1; i <= 5; ++i) { a.app->pointer({PointerEvent::Move, from.x() + by.x() * i / 5, from.y() + by.y() * i / 5, 0, 1, 0}); a.settle(.03); }
    a.app->pointer({PointerEvent::Up, from.x() + by.x(), from.y() + by.y(), 0, 1, 0});
    a.settle(.3);
  };
  auto grip = [&] { const SkRect g = pill->lead->winRect(); return SkPoint{g.centerX(), g.centerY()}; };  // its name
  drag(grip(), {-60, 40});
  const SkRect r1 = w->winRect();
  check(std::fabs(r1.left() - r0.left() + 60) < 2 && std::fabs(r1.top() - r0.top() - 40) < 2, "its name moves it");
  drag({r1.right() - 6, r1.bottom() - 6}, {-120, 60});
  check(std::fabs(w->winRect().width() - r1.width() + 120) < 2 && std::fabs(w->winRect().height() - r1.height() - 60) < 2, "its corner gives it another size");
  a.press("Presets");
  a.png("30-own-window-presets.png");
  a.click({pill->shut->winRect().centerX(), pill->shut->winRect().centerY()});
  check(!a.dock()->browserOpen() && !a.dock()->browserFloats() && !a.app->ui().hasLayer(w), "the X closes it");
  a.dock()->toggleBrowser();
  a.settle();
  check(a.dock()->browserFloats() && a.dock()->browserWindow()->winRect().width() < r0.width() - 100, "it opens as a window again, at its size");
  B->focus();
  { KeyEvent k; k.key = Key::Escape; k.down = true; a.app->key(k); }
  a.settle();
  check(!a.dock()->browserOpen(), "Escape closes it");
  a.dock()->toggleBrowser();
  a.settle();
  a.press("Right");
  a.settle();
  check(a.dock()->browserAside() && a.dock()->browserAt() == dev::BrowserAt::Right && B->winRect().right() > a.W - 2, "its button docks it at the right");
  a.dock()->setBrowserAt(dev::BrowserAt::Window);
  a.settle();
  {  // narrow: no filters, one button for the views, the preview under the list
    const std::string was = a.app->frame().prefs.text("browser.float");
    a.dock()->closeBrowser();
    a.dock()->setBrowserFloat("1 640 620");
    a.dock()->toggleBrowser();
    B->showTab(BrowserDrawer::Presets);
    B->setView(dev::BrowseView::List);
    a.settle();
    check(B->viewSwitch()->brief() && !B->viewSwitch()->hidden() && !a.in(B, "browser filter"), "a narrow window has one button for the views and no filters");
    check(B->preview()->shape() == dev::PreviewPane::Under && B->list()->bounds().width() > 580, "its preview stands under the list");
    check(std::fabs(B->preview()->bounds().height() - dev::PreviewPane::kUnder) < 1, "as high as it should be");
    ui::View* lastTab = a.in(B, "Stash");
    check(lastTab && lastTab->winRect().right() < ui::winTabOf(B)->shut->winRect().left() - 40 && B->viewSwitch()->winRect().right() < B->winRect().right(), "its tabs and its buttons all fit");
    a.png("31-narrow-window.png");
    a.press("List");
    check(a.pick("Overview") && B->view() == dev::BrowseView::Overview, "the button's menu changes the view");
    a.dock()->closeBrowser();
    a.dock()->setBrowserFloat(was);
    a.dock()->toggleBrowser();
    a.settle();
  }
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
    check(top != nullptr, "the Browser button is at the top left");
    if (top) a.click({top->winRect().centerX(), top->winRect().centerY()});
    check(a.dock()->browserOpen(), "a click opens the Browser");
    check(a.B()->hasSamples() && a.in(a.B(), "Samples"), "Samples is a tab in it");
    a.png("1-instruments.png");
    // ---- every preset in one list
    check(a.press("Presets"), "the Presets tab");
    size_t all = 0;
    for (bool inst : {true, false}) for (auto& g : dev::Catalog::get().groups(inst)) for (auto* d : g.items)
      for (auto& p : d->presets) all += p.twin < 0;  // a preset that stands twice is shown once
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
    check(dev::deviceType(a.track(0).get("inst")) == p.def->type && a.B()->list()->selected() == 1 && a.dock()->browserOpen(), "one click puts it on the track (and plays it), the Browser stays");
    a.click(a.at(a.B()->list()->row(1)), 0, 2);
    a.settle(.4);
    dev::DevicePanel* ip = a.dock()->chain()->panel("inst");
    check(ip && ip->state().type == p.def->type && ip->state().preset == p.preset, "a double-click puts " + p.sub + " with " + p.name + " on the track");
    check(!a.dock()->browserOpen(), "and closes the Browser");
    a.app->arrangement()->undoRedo(false);
    a.settle(.4);
    check(dev::deviceType(a.track(0).get("inst")) == "saw", "undone in one step");
    a.dock()->toggleBrowser();
    a.settle(.3);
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
    a.dock()->toggleBrowser();
    a.B()->setKind(2);
    a.B()->setQuery("hall");
    a.settle(.3);
    // ---- stars and tags on presets
    a.click(a.at(a.B()->list()->star(0)));
    favName = fxp.name;
    check(a.B()->tags().favs().size() == 1 && a.B()->list()->at(0)->fav && a.track(0).get("fx").size() == 1, "the star marks it and adds nothing");
    a.click(a.at(a.B()->list()->dot(0)));
    check(a.find("Blue") != nullptr, "the dot opens the colours");
    a.png("5-tag-menu.png");
    a.pick("Blue");
    a.pick("Green");
    check(a.B()->list()->at(0)->tags == (dev::tagBit(6) | dev::tagBit(4)) && a.find("Blue"), "blue and green in one go, the menu stays open");
    a.png("6-two-tags.png");
    a.pick("Green");
    check(a.B()->list()->at(0)->tags == dev::tagBit(6), "a second click takes one off again");
    { KeyEvent k; k.key = Key::Escape; k.down = true; a.app->key(k); }
    a.settle();
    // all eight are there from the start, renamed in their place
    bool eight = true;
    for (int t = 1; t <= dev::kTags; ++t) eight &= a.in(a.B(), dev::kTagColorNames[t - 1]) != nullptr;
    check(eight, "all eight tags stand on top without making them");
    { const SkRect r = a.B()->tagTab(6)->winRect(); a.click({r.centerX(), r.centerY()}, 0, 2); }
    check(a.B()->tagTab(6)->renaming(), "a double-click on a tag renames it in its place");
    a.type("My rooms");
    a.png("6b-name-the-tag.png");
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
    check(c->tags == dev::tagBit(6), "an instrument gets the same tag from its card");
    { KeyEvent k; k.key = Key::Escape; k.down = true; a.app->key(k); }
    a.settle();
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
    a.press("Green");
    check(a.B()->tagShown() == 4 && a.B()->list()->count() == 0, "an unused tag opens its empty tab");
    a.B()->tagTab(4)->rename();
    a.type("Live set");
    a.press("My rooms");
    a.settle();
    check(a.B()->tags().name(4) == "Live set" && a.B()->tagShown() == 6, "a click elsewhere keeps the new name");
    a.png("11-new-tag.png");
    a.press("My rooms", 1);
    check(a.find("Rename") != nullptr, "a right-click on a tag: rename, take it off");
    a.png("12-tag-tab-menu.png");
    a.pick("Rename");
    a.app->ui().topLayer();
    { KeyEvent k; k.key = Key::A; k.down = true; k.mods = kPrimary; a.app->key(k); }
    a.type("Rooms");
    { KeyEvent k; k.key = Key::Enter; k.down = true; a.app->key(k); }
    a.settle();
    check(a.B()->tags().name(6).find("Rooms") != std::string::npos, "renamed: " + a.B()->tags().name(6));
    looks(a);
    views(a);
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
  b.pick("Take off");
  b.settle(.3);
  check(b.B()->tags().count(6) == 0 && b.app->samples()->lib.marked(false, dev::kTagColors[5]) == 0 && b.B()->list()->count() == 0 && b.B()->tags().name(6).find("Rooms") != std::string::npos, "the tag is off everything and keeps its name");
  b.press("Favourites");
  check(b.B()->list()->count() == 3, "the favourites stay");
  b.app->arrangement()->onSamples();
  b.settle(.2);
  check(!b.dock()->browserOpen(), "the button closes the Browser again");
}

void pure() {
  dev::Tags t;
  t.set("inst:saw", dev::tagBit(6) | dev::tagBit(2));
  t.set("fx:comp/a", dev::tagBit(1));
  t.setFav("fx:comp/a", true);
  t.rename(6, "  Blue ones ");
  dev::Tags u;
  u.fromText(t.toText());
  check(u.has("inst:saw", 6) && u.has("inst:saw", 2) && !u.has("inst:saw", 1) && u.of("fx:comp/a") == dev::tagBit(1) && u.fav("fx:comp/a") && u.name(6) == "Blue ones" && u.name(1) == "Red", "tags are written and read back");
  u.moved("fx:comp/a", "fx:comp/b");
  check(u.fav("fx:comp/b") && u.of("fx:comp/b") == dev::tagBit(1) && !u.of("fx:comp/a"), "a renamed preset keeps its marks");
  u.clear(6);
  check(u.of("inst:saw") == dev::tagBit(2) && u.named(6), "a cleared tag leaves the others, and keeps its name");
  u.fromText(R"({"names":["","","","","","My rooms","",""],"favs":[],"items":[["inst:saw",6],["fx:comp",1]]})");
  check(u.of("inst:saw") == dev::tagBit(6) && u.of("fx:comp") == dev::tagBit(1) && u.name(6) == "My rooms", "tags given in 1.836 are still there");
  smp::Sample s;
  s.color = dev::kTagColors[5];
  s.put(dev::kTagColors[0], true);
  check(s.has(dev::kTagColors[5]) && s.has(dev::kTagColors[0]), "a sample keeps its colour and takes another");
  s.put(dev::kTagColors[5], false);
  check(s.color == dev::kTagColors[0] && s.more.empty(), "and the first can go");
  u.fromText("{broken");
  check(u.favs().empty() && !u.count(1), "a damaged text means nothing is marked");
}

void type(App& a, const std::string& s) {
  TextEvent e;
  e.utf8 = s;
  a.app->text(e);
  a.settle(.3);
}
SkPoint mid(const SkRect& r) { return {r.centerX(), r.centerY()}; }
std::string types(App& a, int track) {
  const Value F = track < 0 ? a.song()->value().get("mfx") : a.track(track).get("fx");
  std::string s;
  for (size_t i = 0; i < F.size(); ++i) s += (i ? " " : "") + std::string(F.at(i).get("type").str());
  return s;
}

// the Browser beside the song, under its button (Ilja's pick BR2, 25 Dec 2026)
void side(const std::string& out) {
  App a(out, songFile(out), 1280, false);
  ui::ArrangeScreen* A = a.app->arrangement();
  dev::DevicesDock* D = a.dock();
  BrowserDrawer* B = a.B();
  const ui::View* btn = A->findControl("top.samples")->view;
  const float at = btn->winRect().left();
  check(at < 100, "the Browser button stands at the left end of the top row: " + std::to_string((int)at));
  auto head = [&] { return A->headers()->winRect(); };
  const SkRect head0 = head(), dev0 = D->winRect(), bar0 = A->transportRow()->winRect();
  a.png("40-side-closed.png");
  a.click(mid(btn->winRect()));
  a.settle();
  const SkRect p = B->winRect();
  check(D->browserAside() && D->browserShows() && p.left() < 2 && std::fabs(p.width() - dev::DevicesDock::kSideW) < 2, "a click opens it at the left edge, " + std::to_string((int)p.width()) + " wide");
  check(p.top() < btn->winRect().bottom() + 12 && std::fabs(p.bottom() - bar0.top()) < 8, "from under the top row down to the transport bar: " + std::to_string((int)p.top()) + " to " + std::to_string((int)p.bottom()) + " of " + std::to_string((int)bar0.top()));
  check(std::fabs(head().left() - head0.left() - p.width()) < 2 && std::fabs(head().top() - head0.top()) < 1, "the tracks stand beside it, none is covered");
  check(D->winRect().left() >= p.right() - 1 && std::fabs(D->winRect().height() - dev0.height()) < 12, "so do the devices, as high as before");
  check(btn->winRect().left() == at, "the button did not move");
  bool inside = true;
  std::function<void(ui::View*)> go = [&](ui::View* v) {
    if (v->hidden()) return;
    if (v->winRect().right() > p.right() + 1 && !v->winRect().isEmpty()) { inside = false; std::printf("     sticks out: %s %g\n", v->describe().c_str(), v->winRect().right()); }
    for (auto& k : v->children()) go(k.get());
  };
  for (BrowserDrawer::Tab t : {BrowserDrawer::Instruments, BrowserDrawer::Effects, BrowserDrawer::Presets, BrowserDrawer::Samples, BrowserDrawer::Files, BrowserDrawer::Stash, BrowserDrawer::Splice,
                               BrowserDrawer::Library, BrowserDrawer::Favourites, BrowserDrawer::Everything}) {
    B->showTab(t);
    a.settle();
    go(B);
    a.png("41-side-tab-" + std::to_string((int)t) + ".png");
  }
  check(inside, "nothing in it is cut off at the right in any tab");
  {  // a star given in the narrow list
    B->showTab(BrowserDrawer::Effects);
    a.settle();
    auto V = B->visibleCards();
    if (V.size() > 2) {
      dev::DeviceCard* c = V[1];
      const dev::DeviceDef& d = c->def();
      if (B->favourite(d)) B->setFavourite(d, false);  // from an earlier part
      a.click({c->winRect().left() + c->star().centerX() * c->winScale(), c->winRect().top() + c->star().centerY() * c->winScale()});
      B->showTab(BrowserDrawer::Favourites);
      a.settle();
      bool in = false;
      for (int k = 0; k < (int)B->list()->count(); ++k) in |= B->list()->at(k)->def == &d;
      check(in, "a click on its star keeps an effect in the favourites: " + d.name);
      B->setFavourite(d, false);
    }
    else check(false, "the narrow list has effects");
  }
  // ---- the width
  auto drag = [&](SkPoint from, SkPoint to, const std::string& shot = "") {
    a.app->pointer({PointerEvent::Move, from.x(), from.y()});
    a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
    for (int i = 1; i <= 6; ++i) { a.app->pointer({PointerEvent::Move, from.x() + (to.x() - from.x()) * i / 6, from.y() + (to.y() - from.y()) * i / 6, 0, 1, 0}); a.settle(.05); }
    if (!shot.empty()) { a.settle(.3); a.png(shot); }
    a.app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, 0});
    a.settle(.4);
  };
  B->showTab(BrowserDrawer::Effects);
  a.settle();
  drag({p.right() - 1, p.centerY()}, {p.right() + 79, p.centerY()});
  check(std::fabs(B->winRect().width() - p.width() - 80) < 3 && std::fabs(head().left() - B->winRect().right()) < 12 + head0.left(), "its right edge makes it wider, the tracks follow: " + std::to_string((int)B->winRect().width()));
  a.png("42-side-wider.png");
  {  // the tabs' names come with the room (Ilja, 26 Dec 2026)
    auto names = [&] {
      std::string v;
      for (auto& k : B->children()[0]->children())  // the tabs' row: a picture alone is 23 points wide
        for (const char* n : {"All", "Instruments", "Effects", "Presets", "Library", "Samples", "Files", "Splice", "Stash"})
          if (!k->hidden() && k->describe() == n && k->winRect().width() / k->winScale() > 24) v += (v.empty() ? "" : " ") + std::string(n);
      return v;
    };
    auto at = [&](float w) { const SkRect r = B->winRect(); drag({r.right() - 1, r.centerY()}, {r.left() + w - 1, r.centerY()}); inside = true;
      for (auto& k : B->children()[0]->children())  // nothing of the tabs' row past the panel's edge
        if (!k->hidden() && !k->winRect().isEmpty() && k->winRect().right() > B->winRect().right() + 1) inside = false, std::printf("     sticks out: %s %g\n", k->describe().c_str(), k->winRect().right());
    };
    B->showTab(BrowserDrawer::Samples);
    at(dev::DevicesDock::kSideW);
    check(names() == "Samples" && inside, "the narrowest panel names only the open tab: " + names());
    at(420);
    check(names() == "Instruments Effects Samples" && inside, "a little wider, Instruments and Effects have their names too: " + names());
    a.png("42-side-names-two.png");
    at(640);
    check(names() == "All Instruments Effects Presets Library Samples Files Splice Stash" && inside, "wide enough, every tab has its name: " + names() + ", " + std::to_string((int)B->winRect().width()) + " wide");
    a.png("42-side-names-all.png");
    D->setBrowserAt(dev::BrowserAt::Window);
    a.settle();
    check(names() == "All Instruments Effects Presets Library Samples Files Splice Stash", "so has the window: " + names());
    D->setBrowserAt(dev::BrowserAt::Left);
    a.settle();
    at(p.width() + 80);
    B->showTab(BrowserDrawer::Effects);
    a.settle();
  }
  // ---- a device onto a track that is not the shown one
  D->setTrack(0);
  B->setQuery("limiter");
  a.settle();
  auto card = [&](const std::string& t) { for (auto* c : B->visibleCards()) if (c->def().type == t) return c->winRect(); return SkRect::MakeEmpty(); };
  const SkRect lim = card("limit");
  check(!lim.isEmpty(), "the search finds the limiter");
  const std::string was0 = types(a, 0), was1 = types(a, 1);
  const float y1 = A->headers()->winRect().top() + A->rowTop(1) - A->view().y0 + 20;
  drag(mid(lim), {A->timeline()->winRect().left() + 200, y1}, "43-drag-onto-track.png");
  check(types(a, 0) == was0 && types(a, 1) == was1 + (was1.empty() ? "" : " ") + "limit", "let go on track 2: it is the last effect there: " + types(a, 1));
  check(D->browserShows(), "the Browser stays open");
  A->undo();
  a.settle();
  check(types(a, 1) == was1, "one undo takes it off again");
  B->setQuery("");
  a.settle();
  check(!a.in(B, "Wide"), "there is no button that makes it wide over the devices");
  // ---- the Mixer and the devices
  a.app->frame().cmds.run("view.mixer");
  a.settle(.6);
  check(A->mixer()->winRect().left() >= B->winRect().right() - 1 && A->mixer()->winRect().right() <= 1281, "the Mixer opens beside it");
  a.png("45-mixer.png");
  a.app->frame().cmds.run("view.mixer");
  a.settle(.6);
  a.app->showDevices(false);
  a.settle();
  check(D->browserShows() && std::fabs(B->winRect().bottom() - A->transportRow()->winRect().top()) < 8, "without the devices it is as tall as before: " + std::to_string((int)B->winRect().bottom()));
  a.png("46-no-devices.png");
  a.click(mid(btn->winRect()));
  check(!D->browserShows() && std::fabs(head().left() - head0.left()) < 1 && D->hidden(), "the button closes it, the tracks go back, the devices stay away");
  a.click(mid(btn->winRect()));
  check(D->browserShows() && D->hidden(), "and it opens without them");
  B->focus();
  key(a, Key::Escape);
  check(!D->browserShows(), "Escape closes it");
  a.app->showDevices(true);
  a.settle();
  const long f0 = a.frames;
  a.settle(2);
  check(a.frames - f0 <= 1, "closed or open it asks for no frames: " + std::to_string(a.frames - f0));
}

// docked at the right, the choice of the place, what is kept, a window let go at an edge (Ilja, 26 Dec 2026)
void right(const std::string& out) {
  App a(out, songFile(out), 1280, false);
  ui::ArrangeScreen* A = a.app->arrangement();
  dev::DevicesDock* D = a.dock();
  BrowserDrawer* B = a.B();
  auto pref = [&] { return a.app->frame().prefs.text("browser.place"); };
  auto drag = [&](SkPoint from, SkPoint to, const std::string& shot = "") {
    a.app->pointer({PointerEvent::Move, from.x(), from.y()});
    a.app->pointer({PointerEvent::Down, from.x(), from.y(), 0, 1, 0});
    for (int i = 1; i <= 8; ++i) { a.app->pointer({PointerEvent::Move, from.x() + (to.x() - from.x()) * i / 8, from.y() + (to.y() - from.y()) * i / 8, 0, 1, 0}); a.settle(.05); }
    if (!shot.empty()) { a.settle(.3); a.png(shot); }
    a.app->pointer({PointerEvent::Up, to.x(), to.y(), 0, 1, 0});
    a.settle(.4);
  };
  const SkRect head0 = A->headers()->winRect(), time0 = A->timeline()->winRect(), dev0 = D->winRect(), bar0 = A->transportRow()->winRect();
  a.app->showBrowserTab(BrowserDrawer::Effects);
  a.settle();
  check(D->browserAt() == dev::BrowserAt::Left && B->winRect().left() < 2, "it opens at the left when nothing was chosen");
  a.press("Browser menu");
  a.png("70-place-menu.png");
  check(a.pick("Right"), "its menu has Right");
  a.settle();
  const SkRect p = B->winRect();
  check(D->browserAside() && std::fabs(p.right() - 1280) < 2 && std::fabs(p.width() - 312) < 2, "now it stands at the right edge: " + std::to_string((int)p.left()) + " to " + std::to_string((int)p.right()));
  check(std::fabs(p.bottom() - A->transportRow()->winRect().top()) < 8, "down to the transport bar, as at the left");
  check(std::fabs(A->headers()->winRect().left() - head0.left()) < 1 && std::fabs(A->timeline()->winRect().right() - time0.right() + p.width()) < 2, "the tracks end where it begins, their headers did not move");
  check(D->winRect().right() <= p.left() + 1 && D->winRect().left() <= dev0.left() + 1, "so do the devices");
  check(std::fabs(A->transportRow()->winRect().width() - bar0.width()) < 1, "the transport bar keeps the whole width");
  check(A->findControl("top.samples")->view->winRect().left() < 100, "its button stays at the top left");
  check(pref() == "right 312", "the side is kept: " + pref());
  a.png("71-right.png");
  // ---- the grip is on its left edge
  drag({p.left() + 1, p.centerY()}, {p.left() - 99, p.centerY()});
  check(std::fabs(B->winRect().width() - 412) < 3 && std::fabs(B->winRect().right() - 1280) < 2 && std::fabs(D->winRect().right() - B->winRect().left()) < 2, "its left edge makes it wider: " + std::to_string((int)B->winRect().width()));
  check(pref() == "right " + std::to_string((int)B->winRect().width()), "and the width is kept: " + pref());
  drag({B->winRect().left() + 1, p.centerY()}, {200, p.centerY()});
  check(B->winRect().width() <= 640.5f && B->winRect().width() > 620, "at most 760 points or half the window: " + std::to_string((int)B->winRect().width()));
  a.png("72-right-widest.png");
  a.click({B->winRect().left() + 1, p.centerY()}, 0, 2);
  check(std::fabs(B->winRect().width() - 312) < 2, "a double-click on it: as wide as it was");
  // ---- an effect onto a track
  D->setTrack(0);
  B->setQuery("limiter");
  a.settle();
  SkRect lim = SkRect::MakeEmpty();
  for (auto* c : B->visibleCards()) if (c->def().type == "limit") lim = c->winRect();
  const std::string was1 = types(a, 1);
  drag(mid(lim), {A->timeline()->winRect().left() + 200, A->headers()->winRect().top() + A->rowTop(1) - A->view().y0 + 20}, "73-right-drag.png");
  check(types(a, 1) == was1 + (was1.empty() ? "" : " ") + "limit", "an effect let go on track 2 is there: " + types(a, 1));
  A->undo();
  B->setQuery("");
  a.settle();
  // ---- what opens over it
  a.app->frame().cmds.run("view.mixer");
  a.settle(.6);
  check(A->mixer()->winRect().right() <= B->winRect().left() + 1 && A->mixer()->winRect().left() < 12, "the Mixer ends where it begins");
  a.png("74-right-mixer.png");
  a.app->frame().cmds.run("view.mixer");
  a.settle(.6);
  D->quickAdd({D->winRect().right() - 20, D->winRect().top() + 60});
  a.settle();
  check(D->quickWindow() && D->quickWindow()->winRect().right() <= 1281, "quick add is whole on the screen");
  key(a, Key::Escape);
  a.click(mid(A->findControl("top.samples")->view->winRect()));
  check(!D->browserShows() && std::fabs(A->timeline()->winRect().right() - time0.right()) < 1 && std::fabs(D->winRect().right() - dev0.right()) < 1, "closed, the song has the whole width again");
  a.click(mid(A->findControl("top.samples")->view->winRect()));
  check(D->browserAside() && B->winRect().right() > 1278, "it opens at the right again");
  a.press("Browser menu");
  a.pick("Left");
  a.settle();
  check(B->winRect().left() < 2 && std::fabs(A->timeline()->winRect().right() - time0.right()) < 1 && pref() == "left 312", "and back at the left");
  // ---- its own window, and docked again by hand
  a.press("Browser menu");
  a.pick("Own window");
  a.settle();
  check(D->browserFloats() && D->sideWidth() == 0 && std::fabs(A->headers()->winRect().left() - head0.left()) < 1, "a window of its own takes no room from the song");
  a.png("75-window.png");
  auto name = [&] { return mid(ui::winTabOf(B)->lead->winRect()); };
  drag(name(), {1270, 300}, "76-dock-at-right.png");
  check(D->browserAt() == dev::BrowserAt::Right && D->browserAside() && B->winRect().right() > 1278, "let go at the right edge it docks there");
  a.press("Browser menu");
  a.pick("Own window");
  a.settle();
  check(D->browserWindow() && D->browserWindow()->winRect().right() <= 1281, "the window opens in sight again");
  drag(name(), {6, 300});
  check(D->browserAt() == dev::BrowserAt::Left && B->winRect().left() < 2, "at the left edge it docks at the left");
  D->setBrowserAt(dev::BrowserAt::Window);
  a.settle();
  drag(name(), {600, 300});
  check(D->browserFloats(), "anywhere else it stays a window");
  // ---- the settings of before
  D->closeBrowser();
  a.settle();
  D->setBrowserFloat("0 0 0");
  for (const auto& [text, at, w] : {std::tuple<const char*, dev::BrowserAt, int>{"wide 400", dev::BrowserAt::Left, 400}, {"side 350", dev::BrowserAt::Left, 350}, {"right 500", dev::BrowserAt::Right, 500}, {"left 330", dev::BrowserAt::Left, 330}}) {
    D->setBrowserPlace(text);
    D->toggleBrowser();
    a.settle();
    check(D->browserAside() && D->browserAt() == at && std::fabs(B->winRect().width() - w) < 2, std::string("the setting \"") + text + "\" opens it " + (at == dev::BrowserAt::Left ? "left, " : "right, ") + std::to_string(w) + " wide");
    D->closeBrowser();
    a.settle();
  }
  // ---- the last song closes while the Browser is a window: the window goes, the Browser is there again after it
  D->setBrowserAt(dev::BrowserAt::Window);
  D->openBrowser(false);
  a.settle();
  while (a.app->tabCount() > 0 && !a.app->noSong()) if (!a.app->closeTab(0)) break;
  a.settle();
  check(a.app->noSong() && !D->browserWindow(), "the last song goes and the window with it");
  a.app->newSong("");
  a.settle();
  D->openBrowser(false);
  a.settle();
  check(D->browserWindow() && D->browser()->visibleCards().size() > 20, "with the next song it opens again: " + std::to_string(D->browserWindow() != nullptr) + ", " + std::to_string(D->browser()->visibleCards().size()) + " devices");
  a.png("77-next-song.png");
}

// every view in the panel, narrow and at its widest, and the one button that changes them
void slim(const std::string& out) {
  using dev::BrowseView;
  App a(out, songFile(out), 1280, false);
  dev::DevicesDock* D = a.dock();
  BrowserDrawer* B = a.B();
  {  // some samples and a folder of them
    const std::string wavs = out + "/samples";
    fs::create_directories(wavs);
    std::vector<float> L(24000);
    for (size_t i = 0; i < L.size(); ++i) L[i] = 0.5f * std::sin((float)i * 0.05f) * std::exp(-(float)i / 6000);
    for (const char* n : {"Clap one", "Kick deep", "Rim"}) smp::writeWav(wavs + "/" + n + ".wav", L, L, 48000);
    a.app->samples()->lib.addFolder(wavs);
    a.app->samples()->lib.listenNow();
  }
  const char* names[5] = {"Overview", "List", "Columns", "Pictures", "Gallery"};
  for (int wide : {312, 620}) {
    D->setBrowserPlace("left " + std::to_string(wide));
    a.app->showBrowserTab(BrowserDrawer::Effects);
    a.settle();
    const std::string n = std::to_string(wide);
    check(std::fabs(B->winRect().width() - wide) < 2, "the panel is " + n + " wide");
    for (int v = 0; v < 5; ++v) {
      a.click(mid(B->viewButton()->winRect()));
      if (!v) a.png("80-view-menu-" + n + ".png");
      check(a.pick(names[v]) && B->view() == dev::kBrowseViews[v], std::string("the view button: ") + names[v]);
      a.settle();
      for (auto t : {BrowserDrawer::Effects, BrowserDrawer::Instruments, BrowserDrawer::Presets, BrowserDrawer::Everything, BrowserDrawer::Samples, BrowserDrawer::Files, BrowserDrawer::Stash}) {
        B->showTab(t);
        a.settle();
        bool in = true;
        std::function<void(ui::View*)> go = [&](ui::View* x) {
          if (x->hidden()) return;
          if (x->winRect().right() > B->winRect().right() + 1 && !x->winRect().isEmpty()) { in = false; std::printf("     sticks out: %s %g\n", x->describe().c_str(), x->winRect().right()); }
          for (auto& k : x->children()) go(k.get());
        };
        go(B);
        if (!in || t == BrowserDrawer::Effects) check(in, std::string(names[v]) + ", " + n + " wide, tab " + std::to_string((int)t) + ": nothing is cut off");
        a.png("81-" + n + "-" + names[v] + "-" + std::to_string((int)t) + ".png");
      }
      B->showTab(BrowserDrawer::Effects);
      a.settle();
    }
    // ---- List: the columns that fit
    B->setView(BrowseView::List);
    a.settle();
    const int cols = (int)B->list()->cols.slots(B->list()->bounds().width()).size();
    check(!B->tableHead()->hidden() && B->list()->count() > 60 && (wide == 312 ? cols <= 2 : cols >= 3), "List, " + n + " wide: " + std::to_string(cols) + " columns");
    // ---- the preview under it
    check(B->preview()->hidden(), "without the preview at first");
    a.click(mid(B->viewButton()->winRect()));
    a.pick("Preview");
    a.click(a.at(B->list()->row(2)));
    const SkRect pv = B->preview()->winRect(), ls = B->list()->parent()->parent()->winRect();
    check(!B->preview()->hidden() && B->preview()->shape() == dev::PreviewPane::Under && pv.top() >= ls.bottom() - 1 && pv.width() > wide - 30 && std::fabs(pv.height() - dev::PreviewPane::kUnder) < 1 && pv.bottom() < B->winRect().bottom() - 30 && B->preview()->shown().it.name == B->list()->at(2)->name, "Preview stands under the list: " + B->preview()->shown().it.name);
    a.png("82-" + n + "-preview.png");
    const SkRect x = B->preview()->cross();
    a.click({pv.left() + x.centerX(), pv.top() + x.centerY()});
    check(B->preview()->hidden(), "its cross puts it away");
    // ---- Columns: in, and back
    B->showTab(BrowserDrawer::Instruments);
    B->setView(BrowseView::Columns);
    a.settle();
    dev::ColumnsView* C = B->columns();
    auto at = [&](const SkRect& r) { const SkRect w = C->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
    check(C->slim() && C->first() == 0 && !C->backTo() && C->levels() == 1, "Columns begins with the groups");
    a.click(at(C->row(0, 1)));
    const std::string group = C->nodes(0)[1].name;
    if (wide == 312) {
      check(C->first() == 1 && C->backTo() && C->levels() == 2 && C->nodes(1)[0].item, "one column: a click on " + group + " shows what is in it");
      const size_t had = a.song()->tracks.size();
      auto plays = [&] { return std::string(dev::deviceType(a.track(0).get("inst"))); };
      auto again = [&] {  // the Browser closed: open once more, in the same group
        a.app->showBrowserTab(BrowserDrawer::Instruments);
        a.settle();
        if (C->first() == 0) a.click(at(C->row(0, 1)));
      };
      const std::string inst = plays(), first = C->nodes(1)[0].it.def->type, name = C->nodes(1)[0].name;
      a.click(at(C->row(1, 0)));
      a.settle(.4);
      check(C->first() == 1 && C->picked(1) == 0 && plays() == first && D->browserOpen(), "a click on " + name + " tries it, the column and the Browser stay: " + plays());
      key(a, Key::Escape);
      a.settle(.4);
      check(plays() == inst && !D->browserOpen(), "Escape brings back what was there");
      again();
      a.click(at(C->row(1, 0)), 0, 2);
      a.settle(.4);
      check(plays() == first && a.song()->tracks.size() == had && !D->browserOpen(), "a double-click keeps it on the track and closes the Browser: " + name);
      a.app->arrangement()->undo();
      a.settle(.4);
      check(plays() == inst, "undone");
      again();
      a.click(at(C->arrow(1, 0)));
      a.settle(.4);
      check(C->first() == 2 && !C->nodes(2).empty() && plays() == inst, "its arrow shows its presets and tries nothing");
      a.png("83-" + n + "-columns-presets.png");
      a.click(at(SkRect::MakeXYWH(8, 4, 6, 16)));
      check(C->first() == 1 && C->picked(1) == 0, "the line on top goes back");
      a.click(at(SkRect::MakeXYWH(8, 4, 6, 16)), 0, 2);
      check(C->first() == 0 && !C->backTo(), "and back to the groups; a double-click goes one back, not two");
      a.click(at(C->row(0, 1)));
      a.click(at(C->arrow(1, 0)));
      check(C->first() == 2, "in again, two steps");
      a.click(at(SkRect::MakeXYWH(24, 4, 20, 16)));
      check(C->first() == 0 && !C->backTo(), "a click on the first name of the line goes there at once");
      const std::string before = std::string(dev::deviceType(a.track(0).get("inst")));
      a.click(at(C->row(0, 1)), 0, 2);
      a.settle(.4);
      check(C->first() == 1 && dev::deviceType(a.track(0).get("inst")) == before, "a double-click on a group adds nothing that comes under the pointer");
      key(a, Key::Down);
      check(C->level() == 1 && C->picked(1) >= 0 && C->first() == 1, "the arrow keys go on in the column that shows");
      key(a, Key::Right);
      check(C->first() == 2 && C->level() == 2, "right goes in");
      key(a, Key::Left);
      check(C->first() == 1 && C->level() == 1, "left goes back");
    } else {
      check(C->first() == 0 && C->levels() == 2 && C->row(1, 0).left() > 290 && C->row(1, 0).right() < 620, "two columns side by side");
      a.click(at(C->arrow(1, 0)));
      check(C->first() == 1 && C->backTo() && C->levels() == 3, "the third one moves them on");
      a.png("83-" + n + "-columns-presets.png");
      a.click(at(SkRect::MakeXYWH(10, 4, 40, 16)));
      check(C->first() == 0, "the line on top goes back");
    }
    // ---- the keys
    int k = 0;
    B->focus();
    for (BrowseView v : dev::kBrowseViews) {
      KeyEvent e;
      e.key = (Key)((int)Key::Num1 + k++);
      e.mods = kPrimary;
      e.down = true;
      a.app->key(e);
      a.settle(.2);
      check(B->view() == v, "Cmd/Ctrl+" + std::to_string(k) + ": " + dev::browseViewName(v));
    }
    B->setView(BrowseView::Overview);
    D->closeBrowser();
    a.settle();
  }
  // ---- the pages of the app's offer their own views; the panel keeps its view apart from the window's
  a.app->showBrowserTab(BrowserDrawer::Samples);
  a.settle();
  check(B->viewButton()->views() == (dev::BrowseLook::bit(BrowseView::List) | dev::BrowseLook::bit(BrowseView::Columns) | dev::BrowseLook::bit(BrowseView::Pictures)), "Samples offers its three views");
  B->showTab(BrowserDrawer::Files);
  check(B->viewButton()->hasPane() && (B->viewButton()->views() & dev::BrowseLook::bit(BrowseView::Gallery)), "Files its four, and the preview");
  B->showTab(BrowserDrawer::Effects);
  B->setView(BrowseView::Columns);
  D->setBrowserAt(dev::BrowserAt::Window);
  a.settle();
  B->setView(BrowseView::List);
  a.settle();
  const std::string kept = a.app->frame().prefs.text("browser.look");
  D->setBrowserAt(dev::BrowserAt::Left);
  a.settle();
  check(B->view() == BrowseView::Columns, "the panel has its own view again");
  D->setBrowserAt(dev::BrowserAt::Window);
  a.settle();
  check(B->view() == BrowseView::List, "and the window its own");
  B->setLook("0 0 0 1 100 24 0 210");
  B->setLook(kept);
  a.settle();
  check(B->view() == BrowseView::List, "both are kept: the window's");
  D->setBrowserAt(dev::BrowserAt::Left);
  a.settle();
  check(B->view() == BrowseView::Columns, "and the panel's");
}

// the panel together with everything else that takes room beside or under the song
void room(const std::string& out) {
  for (int wide : {1280, 1000}) {
    App a(out, songFile(out), wide, false);
    const std::string n = std::to_string(wide);
    ui::ArrangeScreen* A = a.app->arrangement();
    dev::DevicesDock* D = a.dock();
    dev::BrowserDrawer* B = a.B();
    a.app->showBrowserTab(dev::BrowserDrawer::Effects);
    a.settle();
    const float edge = B->winRect().right();
    auto clear = [&](ui::View* v, const std::string& what) {
      check(v && !v->hidden() && v->winRect().left() >= edge - 1 && v->winRect().right() <= wide + 1, what + " stays beside the Browser, " + n + " wide: " + (v ? std::to_string((int)v->winRect().left()) + " to " + std::to_string((int)v->winRect().right()) : "none"));
    };
    check(D->browserAside() && wide - edge >= wide / 2 - 1, "the song keeps half of the window, " + n + " wide");
    clear(D, "the device row");
    // the note editor
    const SkRect h = A->headers()->winRect();
    a.click({edge + (wide - edge) * 0.75f, h.top() + 30}, 0, 2);
    a.settle(.6);
    a.png("60-notes-" + n + ".png");
    if (wide - edge >= 640) clear(A->pianoRoll(), "the note editor");  // it is never narrower than 620
    key(a, Key::Escape);
    a.settle();
    if (!D->browserShows()) a.app->showBrowserTab(dev::BrowserDrawer::Effects);
    // the track headers on the right
    A->setHeadersRight(true);
    a.settle();
    a.png("61-right-" + n + ".png");
    clear(A->headers(), "the headers on the right");
    A->setHeadersRight(false);
    A->setMode(ui::ArrangeScreen::Mode::Live);
    a.settle(.6);
    a.png("62-live-" + n + ".png");
    clear(A->headers(), "Live");
    A->setMode(ui::ArrangeScreen::Mode::Arrangement);
    a.settle(.6);
  }
}

// the quick add window (Ilja's pick BR7)
void quick(const std::string& out) {
  App a(out, songFile(out), 1280, false);
  ui::ArrangeScreen* A = a.app->arrangement();
  dev::DevicesDock* D = a.dock();
  auto plus = [&](const std::string& what) {
    std::vector<ui::View*> v;
    std::function<void(ui::View*)> go = [&](ui::View* x) { if (x->hidden()) return; if (x->describe() == what) v.push_back(x); for (auto& k : x->children()) go(k.get()); };
    go(D);
    return v;
  };
  const std::string was = types(a, 0);
  ui::View* slot = nullptr;
  auto findSlot = [&] {
    slot = D->chain()->addSlot();
    if (slot && slot->winRect().right() > 1270) { for (auto& s : D->chain()->spots()) D->showDevice(s.id); a.settle(.6); }
    return slot ? mid(slot->winRect()) : SkPoint{0, 0};
  };
  findSlot();
  check(slot != nullptr, "+ Add effect is there");
  if (!slot) return;
  {  // a right click chooses its drawing
    auto idOn = [&] { const dev::Sketch* k = dev::trackSketch(a.song()->value().get("tracks").at(0)); return std::string(k ? k->id : ""); };
    auto right = [&](SkPoint p) {
      PointerEvent e;
      e.x = p.x(); e.y = p.y(); e.button = 1;
      for (auto k : {PointerEvent::Move, PointerEvent::Down, PointerEvent::Up}) { e.kind = k; a.app->ui().pointer(e); }
      a.settle();
    };
    const std::string first = idOn();
    check(!first.empty() && D->chain()->sketch() && D->chain()->sketch()->id == first, "the first track has a drawing: " + first);
    right(mid(slot->winRect()));
    dev::SketchPicker* P = D->sketchWindow();
    check(P && !D->quickWindow() && P->shown().size() >= 10, "a right click opens the drawings");
    if (P) {
      a.png("49-drawings.png");
      const SkRect w = P->winRect();
      check(w.left() >= 0 && w.right() <= 1280 && w.top() >= 0 && w.bottom() <= 940 && !SkRect::Intersects(w, slot->winRect()), "whole on the screen, the strip stays in sight");
      P->group(1);
      a.settle();
      check(P->shown().size() == dev::allSketches().size(), "All shows all of them");
      a.png("49-drawings-all.png");
      type(a, "moon");
      const auto found = P->shown();
      check(!found.empty() && found.size() < 20, "the search finds the moon: " + std::to_string(found.size()));
      a.png("49-drawings-search.png");
      if (!found.empty()) {
        a.click(mid(P->tile(found[0])->winRect()));
        check(idOn() == found[0] && D->sketchWindow() == P && D->chain()->sketch()->id == found[0], "a click puts it on the track, the window stays: " + idOn());
        const SkRect t = P->tile(found[0])->winRect();
        a.click({t.right() - 7, t.top() + 8});
        check(dev::hiddenSketches.count(found[0]) && a.app->frame().prefs.text("devices.hiddenSketches") == found[0] && D->chain()->sketch() && D->chain()->sketch()->id != found[0], "its cross hides it: the settings keep that, the track shows another");
        P->group(P->groups() - 1);
        a.settle();
        check(P->shown().size() == 1, "it stands under Hidden");
        a.png("49-drawings-hidden.png");
        a.click({P->tile(found[0])->winRect().right() - 7, P->tile(found[0])->winRect().top() + 8});
        check(dev::hiddenSketches.empty() && a.app->frame().prefs.text("devices.hiddenSketches").empty(), "and comes back from there");
      }
      P->onPick("");
      a.settle();
      check(!idOn().empty() && D->chain()->sketch()->id == idOn(), "Choose for me: " + idOn());
      key(a, Key::Escape);
      check(!D->sketchWindow(), "Escape closes it");
    }
    const std::string now = idOn();
    findSlot();
    a.click(mid(slot->winRect()));
    type(a, "reverb");
    key(a, Key::Enter);
    a.settle(.6);
    check(types(a, 0) != was && idOn() == now && D->chain()->sketch()->id == now, "an effect more: the same drawing");
    a.song()->undo();
    a.app->arrangement()->edited(true);
    a.settle(.6);
    findSlot();
  }
  a.click(mid(slot->winRect()));
  dev::QuickAdd* Q = D->quickWindow();
  check(Q && !D->browserOpen(), "+ Add effect opens the small search, not the Browser");
  if (!Q) return;
  a.png("50-quick.png");
  const SkRect q = Q->winRect(), s = slot->winRect();
  check(q.left() < s.centerX() && q.right() > s.centerX() - 40 && q.right() <= 1280 && q.bottom() <= 940, "right at the pointer, whole on the screen");
  check(a.app->ui().focused() == Q->searchField() && Q->list()->count() > 40, "it is ready to type, with all effects under it: " + std::to_string(Q->list()->count()));
  type(a, "limi");
  check(Q->list()->selected() == 0 && Q->list()->at(0)->def->type == "limit", "typed: the best one is marked: " + Q->list()->at(0)->name);
  a.png("51-quick-typed.png");
  key(a, Key::Down);
  check(Q->list()->selected() == 1, "the arrows mark the next");
  key(a, Key::Up);
  key(a, Key::Enter);
  check(!D->quickWindow() && types(a, 0) == was + (was.empty() ? "" : " ") + "limit", "Enter adds it at the end and closes the window: " + types(a, 0) + " (before: " + was + ")");
  // ---- between two devices
  D->showDevice("");
  a.settle(.6);
  auto here = plus("add effect here");
  check(!here.empty(), "there is a + between two devices");
  if (!here.empty()) {
    a.click(mid(here[0]->winRect()));
    Q = D->quickWindow();
    check(Q != nullptr, "it opens the same window");
    if (Q) {
      type(a, "echo");
      const std::string t = Q->list()->count() ? Q->list()->at(0)->def->type : "";
      key(a, Key::Enter);
      check(!t.empty() && types(a, 0).rfind(t + " ", 0) == 0, "and adds it there: " + types(a, 0));
    }
    D->showDevice("");
    a.settle(.6);
    a.click(mid(plus("add note effect")[0]->winRect()));
    a.png("55-note.png");
    Q = D->quickWindow();
    bool notes = Q && Q->list()->count() > 8;
    if (Q) for (int i = 0; i < (int)Q->list()->count(); ++i) notes &= Q->list()->at(i)->def->midi;
    check(notes, "before the instrument it lists note effects only");
    key(a, Key::Escape);
    check(!D->quickWindow() && !D->browserOpen(), "Escape closes it, nothing is added");
  }
  // ---- the whole Browser
  a.click(findSlot());
  type(a, "warm");
  a.pick("Open the whole Browser");
  a.settle();
  check(!D->quickWindow() && D->browserShows() && !a.B()->instMode(), "its foot opens the whole Browser with the same words");
  check(a.B()->searchText() == "warm", "and they stand in its search field");
  a.png("52-whole.png");
  D->closeBrowser();
  a.settle();
  // ---- a preset by its name
  a.click(findSlot());
  Q = D->quickWindow();
  std::string preset;
  for (auto& g : dev::Catalog::get().groups(false)) for (auto* d : g.items) if (d->type == "limit") for (auto& p : d->presets) if (preset.empty() && p.name.size() > 7) preset = p.name;
  type(a, preset);
  check(Q && Q->list()->count() && Q->list()->at(0)->kind == dev::BrowseItem::Preset && Q->list()->at(0)->name == preset, "a preset's name finds the preset: " + preset);
  key(a, Key::Escape);
  // ---- under the tracks: a new one
  const size_t n = a.song()->tracks.size();
  const SkRect t = A->timeline()->winRect();
  const float y = t.top() + A->masterTop() - A->view().y0 - 8;
  std::printf("     tracks end at %g of %g to %g\n", y, t.top(), t.bottom());
  A->quickInstrument(-1, {t.left() + 300, std::min(y, t.bottom() - 20)});
  a.settle();
  Q = D->quickWindow();
  check(Q && Q->list()->at(0) && Q->list()->at(0)->def->inst, "under the tracks it lists instruments");
  type(a, "orbit");
  a.png("53-new-track.png");
  key(a, Key::Enter);
  check(a.song()->tracks.size() == n + 1 && a.song()->tracks.back().name == "Orbit", "Enter makes the track with it");
  // ---- the Mixer's own window has the search too
  A->selectTrack(0);
  a.app->frame().cmds.run("view.mixer");
  a.settle(.6);
  const std::string before = types(a, 0);
  A->mixer()->openAddEffect(0, {500, 200});
  a.settle();
  type(a, "limi");
  a.png("54-mixer-add.png");
  key(a, Key::Enter);
  check(types(a, 0) == before + " limit", "the Mixer's Add effect takes typing and Enter too: " + types(a, 0));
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

// one click tries a device, the next one takes its place, a double-click keeps it and closes the Browser; nobody's settings are lost
void live(const std::string& out) {
  App a(out, songFile(out), 1280, false);
  dev::DevicesDock* D = a.dock();
  BrowserDrawer* B = a.B();
  D->setTrack(0);
  auto card = [&](const std::string& t) -> dev::DeviceCard* { for (auto* c : B->visibleCards()) if (c->def().type == t) return c; return nullptr; };
  auto tap = [&](const std::string& t, int times = 1) {
    B->setQuery(dev::Catalog::get().find(t, B->instMode())->name);
    a.settle();
    dev::DeviceCard* c = card(t);
    check(c != nullptr, "the list has " + t);
    if (c) a.click({c->winRect().left() + 30, c->winRect().centerY()}, 0, times);
    a.settle(.4);
  };
  auto inst = [&] { return dev::deviceType(a.track(0).get("inst")); };
  auto steps = [&] { return a.song()->history().undoSteps().size(); };
  auto turn = [&](const std::string& id, double v) {  // its first dial, as a hand does
    std::string pid;
    const std::string head = id == "inst" ? "i:" + D->trackId() + ":" : "f:" + D->trackId() + ":" + id + ":";
    dev::DevicePanel* p = D->chain()->panel(id);
    check(p != nullptr, "a panel for " + id);
    if (!p) return pid;
    for (auto& k : p->def().params) if (a.song()->setKnob(head + k.k, k.lo + (k.hi - k.lo) * v, false)) { pid = k.k; break; }
    a.app->arrangement()->edited(true);
    a.settle(.4);
    return pid;
  };
  auto text = [&](const Value& v) { return fm::json::toText(v); };
  // ---- instruments
  const std::string saw0 = text(a.track(0).get("inst"));
  const size_t s0 = steps();
  a.app->showBrowserTab(BrowserDrawer::Instruments);
  a.settle();
  tap("square");
  check(inst() == "square" && D->browserOpen(), "one click swaps the instrument, the Browser stays: " + inst());
  a.png("70-live-instrument.png");
  tap("pad");
  check(inst() == "pad" && D->browserOpen() && steps() == s0 + 1, "the next click takes its place, still one undo step");
  key(a, Key::Escape);
  check(text(a.track(0).get("inst")) == saw0 && !D->browserOpen() && steps() == s0, "Escape brings back the one that was there, as it was");
  a.app->showBrowserTab(BrowserDrawer::Instruments);
  tap("square");
  turn("inst", .8);
  const std::string sq = text(a.track(0).get("inst"));
  tap("pad");
  check(inst() == "pad", "on to another one");
  tap("square");
  check(text(a.track(0).get("inst")) == sq, "back: the dial stands where it was left");
  tap("saw");
  check(text(a.track(0).get("inst")) == saw0, "so does the first one of all");
  tap("square", 2);
  check(text(a.track(0).get("inst")) == sq && !D->browserOpen(), "a double-click keeps it and closes the Browser");
  a.app->showBrowserTab(BrowserDrawer::Instruments);
  tap("saw");
  check(text(a.track(0).get("inst")) == saw0, "also after the Browser was closed: the settings are still there");
  D->closeBrowser();
  a.settle();
  check(inst() == "saw", "closing it with its button keeps what plays");
  // ---- effects
  const std::string was = types(a, 0);
  const std::string more = was + (was.empty() ? "" : " ");
  const size_t n = a.track(0).get("fx").size();
  auto last = [&] { const Value F = a.track(0).get("fx"); return F.at(F.size() - 1); };
  a.app->showBrowserTab(BrowserDrawer::Effects);
  a.settle();
  tap("limit");
  check(types(a, 0) == more + "limit" && D->browserOpen(), "one click adds the effect");
  const std::string k = turn(std::string(last().get("id").str()), .7);
  const std::string lim = text(last());
  tap("comp");
  check(types(a, 0) == more + "comp", "the next click takes its place: " + types(a, 0));
  tap("limit");
  check(text(last()) == lim, "and back with its settings (" + k + ")");
  key(a, Key::Escape);
  a.settle();
  check(!D->browserOpen() && a.track(0).get("fx").size() == n + 1, "Escape leaves an effect the user has turned");
  // a press that becomes a drag tries nothing
  a.app->showBrowserTab(BrowserDrawer::Effects);
  B->setQuery("");
  a.settle();
  const std::string before = types(a, 0);
  dev::DeviceCard* c = B->visibleCards()[1];
  const SkPoint at = {c->winRect().left() + 30, c->winRect().centerY()};
  a.app->pointer({PointerEvent::Down, at.x(), at.y(), 0, 1, 0});
  a.settle(.2);
  check(types(a, 0) == before, "nothing happens before the button is let go");
  for (int i = 1; i < 5; ++i) a.app->pointer({PointerEvent::Move, at.x(), at.y() + 10 * i, 0, 1, 0});
  a.app->pointer({PointerEvent::Up, at.x(), at.y() + 40, 0, 1, 0});
  a.settle();
  check(types(a, 0) == before && D->browserOpen(), "a drag back into the Browser adds nothing");
  tap("limit", 2);
  check(types(a, 0) == before + " limit" && !D->browserOpen(), "a double-click adds one, once: " + types(a, 0));
  a.app->showBrowserTab(BrowserDrawer::Effects);
  tap("delay");
  check(types(a, 0) == before + " limit delay", "the next visit adds beside the kept one: " + types(a, 0));
  a.song()->undo();
  a.app->arrangement()->edited(true);
  a.settle(.4);
  tap("comp");
  check(types(a, 0) == before + " limit comp", "after an Undo a click begins anew: " + types(a, 0));
  key(a, Key::Escape);
  check(types(a, 0) == before + " limit", "Escape takes only that one away: " + types(a, 0));
  // ---- Change in a device's side rail: the settings stay there too
  const std::string id(last().get("id").str());
  turn(id, .3);
  const std::string mine = text(last());
  D->beginChange(id);
  a.settle();
  tap("comp");
  check(types(a, 0) == before + " comp" && D->changing(), "Change: one click swaps this device");
  turn(std::string(last().get("id").str()), .6);
  const std::string comp = text(last());
  tap("limit");
  check(text(last()) == mine, "back to the first one, as it was");
  tap("comp");
  check(text(last()) == comp, "and to the second one, as it was turned");
  D->closeBrowser();
  a.settle();
  check(text(last()) == comp && !D->changing(), "closing the Browser keeps it");
}

// the look Ilja picked on 26 Dec 2026 (docs/native-ui/design-language.md, "The Browser"), by its colours and places
void look(const std::string& out) {
  using dev::BrowseView;
  const std::string pics = gTheme.empty() ? "" : gTheme + "-";
  App a(out, songFile(out), 1280, false);
  dev::DevicesDock* D = a.dock();
  BrowserDrawer* B = a.B();
  D->setBrowserPlace("left 340");
  a.app->showBrowserTab(BrowserDrawer::Effects);
  a.settle();
  const ui::Theme t = ui::pageTheme();
  auto px = [&](float x, float y) { SkPixmap pm; a.surf->peekPixels(&pm); return pm.getColor((int)(x * 2), (int)(y * 2)); };
  auto like = [](SkColor p, SkColor q) { return std::abs((int)SkColorGetR(p) - (int)SkColorGetR(q)) + std::abs((int)SkColorGetG(p) - (int)SkColorGetG(q)) + std::abs((int)SkColorGetB(p) - (int)SkColorGetB(q)) < 8; };
  auto shot = [&](const std::string& n) {  // the Browser and a little of the song beside it
    a.settle();
    const SkRect r = B->winRect().makeOutset(D->browserFloats() ? 10 : 0, D->browserFloats() ? 10 : 0);
    SkPixmap pm, part;
    const float more = D->browserFloats() ? 0 : 60;
    SkIRect i = SkIRect::MakeLTRB((int)(r.left() - more) * 2, (int)r.top() * 2, (int)(r.right() + more) * 2, (int)r.bottom() * 2);
    if (!i.intersect(SkIRect::MakeWH(a.W * 2, a.H * 2)) || !a.surf->peekPixels(&pm) || !pm.extractSubset(&part, i)) return;
    SkFILEWStream f((out + "/look-" + pics + n + ".png").c_str());
    SkPngEncoder::Encode(&f, part, {});
  };
  auto away = [&] { a.app->pointer({PointerEvent::Move, 900, 200}); a.settle(); };
  auto* L = B->list();
  B->setView(BrowseView::List);
  away();
  const SkRect panel = B->winRect(), head = B->partHead()->parent()->winRect();
  // ---- a band under the heading of a part
  check(std::fabs(head.width() - panel.width()) < 3 && std::fabs(head.height() - dev::PartHead::kH) < 0.5f, "a part's heading runs from edge to edge: " + std::to_string((int)head.width()));
  check(like(px(head.centerX(), head.top() + 2), t.strip) && !like(t.strip, t.panel), "it stands on its own tint");
  check(like(px(panel.left() + 3, B->searchField()->winRect().centerY()), t.panel), "the row of the search on the panel's ground");
  int all = 0;
  for (auto& s : L->sections()) all += (int)s.items.size();
  check(B->partHead()->count() == all && all > 60 && B->tableHead()->count() == all && B->partHead()->name() == "Effects", "its badge says how many: " + std::to_string(all));
  // ---- rows
  check(std::fabs(L->row(2).top() - L->row(1).top() - 21) < 0.01f && std::fabs(L->row(2).height() - 21) < 0.01f, "a row is 21 high");
  check(std::fabs(L->row(2).width() - panel.width()) < 3, "and as wide as the panel");
  a.click(a.at(L->row(2)));
  away();
  const SkPoint r2 = a.at(L->row(2));
  check(like(px(panel.left() + 4, r2.y()), t.accentFill) && like(px(panel.right() - 1.5f, r2.y()), t.accentFill) && like(px(panel.right() - 12, r2.y()), t.accentFill), "the chosen row is solid from edge to edge");
  const SkPoint r3 = a.at(L->row(3));
  check(like(px(panel.left() + 4, r3.y()), t.panel), "the next one plain");
  { const SkRect g = L->winRect();  // the first group's heading: its arrow and its badge are there without the pointer
    bool ink = false, badge = false;
    for (float x = 5; x < 17; x += 0.5f) for (float y = 6; y < 20; y += 0.5f) ink = ink || !like(px(g.left() + x, g.top() + y), t.panel);
    for (float x = 60; x < 330; x += 0.5f) badge = badge || !like(px(g.left() + x, g.top() + 8), t.panel);
    check(ink && badge, "a group's heading has its arrow and its number, without the pointer"); }
  // ---- the open tab in a box
  auto* fx = a.in(B, "Effects");
  check(fx != nullptr, "the tab is there");
  if (fx) {
    const SkRect b = fx->winRect();
    check(like(px(b.centerX(), b.top() + 3), t.strip), "the open tab stands in a box");
    bool line = false;
    for (float y = b.bottom() + 1; y < b.bottom() + 6; y += 0.5f) line = line || like(px(b.centerX(), y), t.accent);
    check(!line, "without a line under it");
  }
  shot("left-effects-list");
  // ---- under the pointer: an outline round the part, and only there
  const SkRect part = B->listPart()->winRect();
  check(!B->listPart()->lit(), "no outline without the pointer");
  const SkColor off = px(part.left() + 0.5f, part.bottom() - 40);
  a.app->pointer({PointerEvent::Move, part.centerX(), part.bottom() - 60});
  a.settle();
  check(B->listPart()->lit() && !like(px(part.left() + 0.5f, part.bottom() - 40), off), "the part under the pointer has a faint outline");
  a.settle(0.5);
  check(!a.app->needsFrame(a.now + 0.001), "and nothing moves for it");
  shot("under-the-pointer");
  a.app->pointer({PointerEvent::Move, B->searchField()->winRect().centerX(), B->searchField()->winRect().centerY()});
  a.settle();
  check(!B->listPart()->lit() && like(px(part.left() + 0.5f, part.bottom() - 40), off), "it goes when the pointer leaves the part");
  // ---- a heading folds its part
  a.click(mid(B->partHead()->winRect()));
  check(!B->partHead()->open() && L->winRect().isEmpty() == false && L->parent()->parent()->hidden() + L->parent()->parent()->parent()->hidden() > 0, "a click on the heading folds the list");
  shot("folded");
  a.click(mid(B->partHead()->winRect()));
  check(B->partHead()->open() && !L->parent()->parent()->parent()->hidden(), "a click again opens it");
  a.click(mid(B->partHead()->winRect()));
  B->setQuery("reverb");
  a.settle();
  check(B->partHead()->open(), "a search opens it too");
  B->setQuery("");
  // ---- where you are
  check(B->pathLine()->hidden(), "the whole tab needs no path");
  const std::string group = L->sections()[1].name;
  B->setGroup(group);
  a.settle();
  check(!B->pathLine()->hidden() && B->pathLine()->steps().size() == 2 && B->pathLine()->steps()[1].name == group, "a group alone: Effects, " + group);
  shot("path");
  { const SkRect w = B->pathLine()->winRect(), s = B->pathLine()->box(0); a.click({w.left() + s.centerX(), w.top() + s.centerY()}); }
  check(B->pathLine()->hidden() && L->sections().size() > 3, "a click on its first step shows all again");
  // ---- the overview: the arrow folds a group, the name shows it alone
  B->setView(BrowseView::Overview);
  a.settle();
  const std::string first = B->visibleCards().at(0)->def().group;
  const size_t cards = B->visibleCards().size();
  check(std::fabs(B->visibleCards()[0]->winRect().width() - panel.width()) < 3 && B->visibleCards()[0]->winRect().height() <= 27.5f, "Overview: its rows run from edge to edge, " + std::to_string((int)B->visibleCards()[0]->winRect().height()) + " high");
  if (ui::View* g = a.in(B, "group " + first)) {
    a.click({g->winRect().left() + 10, g->winRect().centerY()});
    check(B->visibleCards().size() < cards && B->visibleCards().size() > 0, "its arrow folds " + first);
    shot("overview-folded");
    a.click({a.in(B, "group " + first)->winRect().left() + 10, a.in(B, "group " + first)->winRect().centerY()});
    check(B->visibleCards().size() == cards, "and opens it");
    a.click({a.in(B, "group " + first)->winRect().left() + 60, a.in(B, "group " + first)->winRect().centerY()});
    check(!B->pathLine()->hidden() && B->pathLine()->steps().back().name == first, "its name shows it alone, and the path says so");
    B->setGroup("");
  } else check(false, "the first group has a heading");
  a.settle();
  a.click(mid(B->visibleCards()[1]->winRect()));
  away();
  { const SkRect k = B->visibleCards()[1]->winRect(); check(like(px(k.left() + 3, k.centerY()), t.accentFill), "a chosen device there is solid too"); }
  shot("left-effects-overview");
  // ---- Columns: the line over them
  B->showTab(BrowserDrawer::Instruments);
  B->setView(BrowseView::Columns);
  a.settle();
  auto* C = B->columns();
  const std::string g0 = C->nodes(0)[1].name;
  C->open(0, 1);
  C->goTo(0);
  a.settle();
  auto row = [&](int l, int i) { const SkRect w = C->winRect(), r = C->row(l, i); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  shot("left-instruments-columns-groups");
  a.click(row(0, 1));
  check(C->backTo() && C->steps().size() == 2 && C->steps()[0] == "Instruments" && C->steps()[1] == g0, "Columns: the line says Instruments, " + g0);
  a.click(row(1, 0));
  away();
  { const SkPoint k = row(1, 0); check(like(px(panel.left() + 4, k.y()), t.accentFill) && std::fabs(C->row(1, 1).top() - C->row(1, 0).top() - 21) < 0.01f, "the chosen row is solid, a row 21 high"); }
  shot("left-instruments-columns");
  B->setView(BrowseView::List);
  a.settle();
  shot("left-instruments-list");
  // ---- Presets, and the preview under them
  B->showTab(BrowserDrawer::Presets);
  a.settle();
  shot("left-presets-list");
  { dev::BrowseLook l = B->look(); l.panes |= dev::BrowseLook::bit(l.view); B->change(l); }
  B->setQuery("warm");
  a.settle();
  if (L->count() > 2) a.click(a.at(L->row(1)));
  away();
  { const SkRect pv = B->preview()->winRect();
    check(!B->preview()->hidden() && std::fabs(pv.width() - panel.width()) < 3 && like(px(pv.centerX(), pv.top() + 2), t.strip) && like(px(pv.left() + 3, pv.bottom() - 4), t.panel), "the preview has its heading on a band and stands on the panel's ground"); 
    shot("left-presets-preview");
    a.click({pv.left() + 40, pv.top() + 13});
    check(B->preview()->folded() && B->preview()->winRect().height() < 30, "its heading folds it");
    a.click({B->preview()->winRect().left() + 40, B->preview()->winRect().top() + 13});
    check(!B->preview()->folded() && std::fabs(B->preview()->winRect().height() - pv.height()) < 1, "and opens it"); }
  B->setQuery("");
  { dev::BrowseLook l = B->look(); l.panes &= ~dev::BrowseLook::bit(l.view); B->change(l); }
  B->setView(BrowseView::Columns);
  shot("left-presets-columns");
  B->setView(BrowseView::Pictures);
  shot("left-presets-pictures");
  // ---- at the right, and as a window
  D->setBrowserAt(dev::BrowserAt::Right);
  B->showTab(BrowserDrawer::Effects);
  B->setView(BrowseView::List);
  a.settle();
  a.click(a.at(L->row(4)));
  away();
  shot("right-effects-list");
  B->showTab(BrowserDrawer::Instruments);
  B->setView(BrowseView::Columns);
  shot("right-instruments-columns");
  D->setBrowserFloat("1 1200 600");
  a.settle();
  if (!D->browserFloats()) { D->setBrowserAt(dev::BrowserAt::Window); a.settle(); }
  B->showTab(BrowserDrawer::Presets);
  B->setView(BrowseView::List);
  a.settle();
  auto* F = B->facets(false);
  check(F->rows().size() > 5 && B->facetHead(false)->count() == (int)F->rows().size() - 1 && !B->facetHead(false)->winRect().isEmpty(), "the window: Device has its heading and number");
  { const SkRect w = F->winRect(), r = F->row(2); a.click({w.left() + r.centerX(), w.top() + r.centerY()}); }
  a.app->pointer({PointerEvent::Move, 5, 500});
  a.settle();
  { const SkRect w = F->winRect(), r = F->row(2);
    check(F->on() == F->rows()[2].id && like(px(w.left() + 4, w.top() + r.centerY()), t.accentFill) && std::fabs(r.height() - 21) < 0.01f, "its chosen row is solid and 21 high");
    check(!B->pathLine()->hidden() && B->pathLine()->steps().back().name == F->rows()[2].name, "and the path says " + F->rows()[2].name); }
  shot("window-presets-list");
  a.click(mid(B->facetHead(false)->winRect()));
  check(!B->facetHead(false)->open() && F->parent()->parent()->hidden(), "its heading folds it");
  a.click(mid(B->facetHead(false)->winRect()));
  check(B->facetHead(false)->open() && !F->parent()->parent()->hidden(), "and opens it");
  for (auto [tab, name] : {std::pair{BrowserDrawer::Effects, "effects"}, {BrowserDrawer::Instruments, "instruments"}})
    for (auto [v, how] : {std::pair{BrowseView::Overview, "overview"}, {BrowseView::List, "list"}, {BrowseView::Columns, "columns"}}) {
      B->showTab(tab);
      B->setView(v);
      a.settle();
      shot(std::string("window-") + name + "-" + how);
    }
  // ---- only the folder's front is solid
  for (const char* n : {"tab.all", "tab.instruments", "tab.effects", "tab.presets", "tab.library", "tab.stash"}) { const auto g = ui::glyphNamed(n); check(g.path && (!g.body || g.bodyFill < 0.5f), std::string(n) + " is not solid"); }
  auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(320, 320));
  s->getCanvas()->clear(SK_ColorTRANSPARENT);
  s->getCanvas()->scale(20, 20);
  ui::drawGlyph(s->getCanvas(), ui::glyphNamed("tab.files"), {8, 8}, SK_ColorWHITE, 16);
  SkPixmap pm;
  s->peekPixels(&pm);
  auto alpha = [&](float x, float y) { return SkColorGetA(pm.getColor((int)(x * 20), (int)(y * 20))); };
  check(alpha(8, 10) == 255 && alpha(4, 12) == 255, "the folder's front is filled");
  check(alpha(4.6f, 5) == 0 && alpha(9, 5.8f) == 0 && alpha(1.7f, 5) == 255, "the flap behind it is only drawn round");
}

int main(int argc, char** argv) {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = "browser-out";
  bool engine = false, only = false;
  std::string part;
  for (int i = 1; i < argc; ++i) {
    if (std::string(argv[i]) == "--out" && i + 1 < argc) out = argv[++i];
    else if (std::string(argv[i]) == "--theme" && i + 1 < argc) gTheme = argv[++i];
    else if (std::string(argv[i]) == "--engine") engine = true;
    else if (std::string(argv[i]) == "--only" && i + 1 < argc) only = true, part = argv[++i];  // whole, side, right, slim, room, quick, live or look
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
  else {
    auto fresh = [&](const char* p) {  // each part begins without the settings of the one before
      if (only && part != p) return false;
      fs::remove_all(out + "/state");
      fs::create_directories(out + "/state");
      return true;
    };
    if (!only || part == "whole") { pure(); whole(out); }
    if (fresh("side")) side(out);
    if (fresh("right")) right(out);
    if (fresh("slim")) slim(out);
    if (fresh("room")) room(out);
    if (fresh("quick")) quick(out);
    if (fresh("live")) live(out);
    if (fresh("look")) look(out);
  }
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
