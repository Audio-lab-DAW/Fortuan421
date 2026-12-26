// Fortuan Native: moving everything on the two bars by hand (arrange/bar_move.h, bar_plan.cpp) and the pictures a button can
// have (bar_pics.h), in the whole app, headless. Pictures at twice the size.
//   fortuan_native_move_test --out DIR [--theme ID]
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "arrange/bar_extras.h"
#include "arrange/bar_move.h"
#include "arrange/bar_pics.h"
#include "arrange/frame_bars.h"
#include "arrange/live_icons.h"
#include "core/app_core.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "song/engine.h"

namespace fs = std::filesystem;
using namespace fn;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  double later = -1;
  void callLater(double s) override { later = s; }
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
constexpr float kScale = 2;
struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  int W = 0, H = 0;
  double now = 0;
  void size(int w, int h) { W = int(w * kScale); H = int(h * kScale); surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB())); }
  int frames(int n) {
    int drawn = 0;
    for (int i = 0; i < n; ++i) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W, H, kScale, now);
      app->frameDone({2.0, -1, 16.7});
      ++drawn;
    }
    return drawn;
  }
  void png(const std::string& p, SkRect r = SkRect::MakeEmpty()) {  // r in points; empty = everything
    SkFILEWStream f(p.c_str());
    SkPixmap m, part;
    if (!surf->peekPixels(&m)) return;
    SkIRect px = SkRect::MakeLTRB(r.left() * kScale, r.top() * kScale, r.right() * kScale, r.bottom() * kScale).roundOut();
    if (r.isEmpty() || !px.intersect(SkIRect::MakeWH(W, H)) || !m.extractSubset(&part, px)) part = m;
    SkPngEncoder::Encode(&f, part, {});
  }
  void send(PointerEvent::Kind k, SkPoint p, int button = 0, uint32_t mods = 0) {
    PointerEvent e;
    e.kind = k; e.x = p.x(); e.y = p.y(); e.button = button; e.clicks = 1; e.mods = mods;
    app->pointer(e);
  }
  void press(SkPoint p, int button = 0, uint32_t mods = 0) {
    send(PointerEvent::Move, p, 0, mods); send(PointerEvent::Down, p, button, mods); send(PointerEvent::Up, p, button, mods);
    frames(20);
  }
  void drag(SkPoint a, SkPoint b, bool let = true) {
    send(PointerEvent::Move, a); send(PointerEvent::Down, a);
    for (int i = 1; i <= 12; ++i) { send(PointerEvent::Move, {a.x() + (b.x() - a.x()) * i / 12, a.y() + (b.y() - a.y()) * i / 12}); frames(2); }
    frames(20);
    if (let) { send(PointerEvent::Up, b); frames(30); }
  }
  void key(Key k, uint32_t mods = 0) { KeyEvent e; e.key = k; e.mods = mods; e.down = true; app->key(e); frames(20); }
};
SkPoint mid(const SkRect& r) { return {r.centerX(), r.centerY()}; }
SkPoint mid(const ui::View* v) { return mid(v->winRect()); }
// how many pixels differ under the top row (its Undo and the song's name know that something was done; the axolotl and the logo's wave may be on their way)
std::vector<uint32_t> look(Rig& r) {
  SkPixmap m;
  r.surf->peekPixels(&m);
  std::vector<uint32_t> v;
  for (int y = int(34 * kScale); y < m.height(); ++y) v.insert(v.end(), m.addr32(0, y), m.addr32(0, y) + m.width());
  return v;
}
int differ(const std::vector<uint32_t>& a, const std::vector<uint32_t>& b) {
  int n = 0;
  for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
    bool d = false;
    for (int s = 0; s < 24; s += 8) d |= std::abs(int(a[i] >> s & 255) - int(b[i] >> s & 255)) > 10;
    n += d;
  }
  return a.size() == b.size() ? n : -1;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "move-out", theme;
  for (int i = 1; i + 1 < argc; i += 2) {
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
    if (std::string(argv[i]) == "--theme") theme = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out + "/state");
  fs::create_directories(out + "/state");
  Rig r;
  r.host.dir = out + "/state";
  r.size(1920, 480);
  r.app = std::make_unique<AppCore>(r.host, 0, false);
  if (!theme.empty()) r.app->frame().prefs.set("look.theme", frame::Json(theme));
  r.frames(10);
  check(r.app->openSong(std::string(FN_REPO_DIR) + "/tools/test-songs/Fractals_remake.audiolab"), "the song opens");
  r.frames(20);
  ui::ArrangeScreen* A = r.app->arrangement();
  auto view = [&](const std::string& id) { return A->findControl(id)->view; };
  auto left = [&](const std::string& id) { return view(id)->winRect().left(); };
  auto onBar = [&](const std::string& id) { return A->transportRow()->winRect().contains(view(id)->winRect().centerX(), view(id)->winRect().centerY()); };
  auto away = [&] { r.send(PointerEvent::Move, {700, 200}); r.frames(40); };
  auto mover = [&]() -> ui::BarMover* { return A->movingButtons() ? static_cast<ui::BarMover*>(r.app->ui().layers().back()) : nullptr; };
  auto start = [&] { r.app->frame().cmds.run("view.moveButtons"); r.frames(40); return mover(); };
  auto stop = [&] { while (!r.app->ui().layers().empty()) { r.app->ui().closeLayer(r.app->ui().layers().back()); r.frames(10); } away(); };
  const SkRect lower = SkRect::MakeLTRB(0, 240, 1920, 480);
  away();
  r.png(out + "/before.png");
  const std::vector<uint32_t> asBuilt = look(r);
  auto same = [&](const std::string& what) { const int n = differ(look(r), asBuilt); check(n >= 0 && n < 900, what + " (" + std::to_string(n) + " pixels differ)"); };
  const ui::ArrangeScreen::BarPlan plan0 = A->barPlan();
  std::string state0 = A->barState();
  check(state0.empty(), "nothing is changed at first: " + state0);

  // ---- a plan
  A->setBarPlan(plan0);
  away();
  r.png(out + "/same.png");
  check(A->barPlan() == plan0, "the plan as it is, set again, is the same plan");
  same("  and the same picture");

  // ---- how it starts
  r.press(mid(view("transport.metronome")), 1);
  r.png(out + "/menu.png", lower);
  stop();
  const bool click0 = r.app->frame().cmds.find("transport.metronome")->checked();
  r.send(PointerEvent::Move, mid(view("transport.metronome")));
  r.send(PointerEvent::Down, mid(view("transport.metronome")));
  r.frames(24);
  check(!A->movingButtons(), "held for less than half a second: nothing yet");
  r.frames(20);
  check(A->movingButtons(), "a button held for half a second: everything can be moved");
  r.send(PointerEvent::Up, mid(view("transport.metronome")));
  r.frames(30);
  check(r.app->frame().cmds.find("transport.metronome")->checked() == click0, "  and the hold is no click");
  r.png(out + "/moving.png");
  r.key(Key::Escape);
  check(!A->movingButtons(), "Esc ends it");
  r.send(PointerEvent::Move, mid(view("transport.metronome")));
  r.press(mid(view("transport.metronome")));
  check(r.app->frame().cmds.find("transport.metronome")->checked() != click0, "a short click still does what it did");
  r.press(mid(view("transport.metronome")));
  check(A->barState().empty(), "and nothing moved: " + A->barState());

  // ---- one button by itself, out of its group
  ui::BarMover* m = start();
  check(m != nullptr, "the command opens it");
  if (!m) return 1;
  const SkPoint from = mid(m->partRect("transport.loop"));
  const SkRect clock = m->partRect("transport.clock");
  r.drag(from, {clock.right() + 6, clock.centerY()}, false);
  check(m->dragging() && !m->ghostRect().isEmpty(), "a dragged part shows where it lands");
  r.send(PointerEvent::Move, {clock.right() + 60, clock.centerY() - 90});
  r.frames(20);
  check(m->ghostRect().isEmpty(), "  not while it is off the bar");
  r.send(PointerEvent::Move, {clock.right() + 6, clock.centerY()});
  r.frames(30);
  r.png(out + "/dragging.png");
  const SkRect ghost = m->ghostRect();
  r.send(PointerEvent::Up, {clock.right() + 6, clock.centerY()});
  r.frames(40);
  check(std::fabs(m->partRect("transport.loop").left() - ghost.left()) < 3, "it lands where its ghost was");
  check(left("transport.loop") > left("transport.clock"), "the real button stands there too, without its group");
  r.png(out + "/dropped.png", lower);
  r.key(Key::Escape);
  away();
  r.png(out + "/loop-alone.png", lower);
  const bool loop0 = r.app->frame().cmds.find("transport.loop")->checked();
  r.press(mid(view("transport.loop")));
  check(r.app->frame().cmds.find("transport.loop")->checked() != loop0, "and it still works there");
  r.press(mid(view("transport.loop")));

  // ---- from the shelf: a flexible gap, a fixed space pulled wider, undo
  m = start();
  const size_t n0 = A->barPlan().bar.size();
  SkRect tile = m->tileRect("gap");
  check(!tile.isEmpty(), "the shelf has the flexible gap");
  r.drag(mid(tile), {m->partRect("transport.clock").left() + 4, clock.centerY()});
  check(A->barPlan().bar.size() == n0 + 1, "dropped on the bar it is a part of it");
  r.png(out + "/gap.png");
  r.key(Key::Z, kPrimary);
  check(A->barPlan().bar.size() == n0, "Undo takes it off again");
  tile = m->tileRect("space");
  check(!tile.isEmpty(), "the shelf has a fixed space");
  r.drag(mid(tile), {m->partRect("transport.clock").left() + 4, clock.centerY()});
  std::string space;
  for (auto& id : A->barPlan().bar) if (id.rfind("transport.extra.", 0) == 0) space = id;
  check(!space.empty(), "the space is on the bar");
  if (!space.empty()) {
    const SkRect s = m->partRect(space);
    r.drag({s.right() - 1, s.centerY()}, {s.right() + 39, s.centerY()});
    check(std::fabs(view(space)->bounds().width() - s.width() - 40) < 3, "its end pulled: 40 points wider (" + std::to_string(view(space)->bounds().width() - s.width()) + ")");
    r.drag(mid(m->partRect(space)), {960, 200});
    check(!A->findControl(space), "dragged away it is gone");
  }

  // ---- several, hiding, the top row
  r.press(mid(m->partRect("transport.home")), 0, kShift);
  r.press(mid(m->partRect("transport.metronome")), 0, kShift);
  check(m->chosen() == 2, "Shift-click takes several");
  r.drag(mid(m->partRect("transport.metronome")), {m->partRect("transport.capture").left() + 3, clock.centerY()});
  check(std::fabs(m->partRect("transport.metronome").left() - m->partRect("transport.home").right()) < 12, "they land next to each other");
  r.png(out + "/several.png", lower);
  r.drag(mid(m->partRect("transport.capture")), {960, 200});
  check(view("transport.capture")->hidden() && !m->tileRect("transport.capture").isEmpty(), "a button dragged away waits in the shelf");
  r.press(mid(m->tileRect("transport.capture")));
  check(!view("transport.capture")->hidden(), "a click brings it back");
  r.drag(mid(m->partRect("transport.record")), {960, 200});
  check(!view("transport.record")->hidden(), "Record always stays");
  r.drag(mid(m->partRect("top.undo")), {m->partRect("transport.clock").left() + 3, clock.centerY()});
  check(onBar("top.undo"), "a button of the top row goes onto the transport bar");
  r.drag(mid(m->partRect("transport.metronome")), {m->partRect("top.redo").right() + 2, m->partRect("top.redo").centerY()});
  check(!onBar("transport.metronome"), "and one of the bar onto the top row");
  r.png(out + "/both-bars.png");
  r.key(Key::Escape);
  away();
  r.png(out + "/both-after.png");

  // ---- saved bars, and back
  const std::string mine = A->barState();
  A->saveBar("Recording", mine);
  A->setBarState("");
  away();
  r.png(out + "/back.png");
  check(A->barPlan() == plan0, "as it came: the same plan again");
  same("  and the same picture");
  check(A->savedBars().size() == 1 && A->savedBars()[0].second == mine, "a saved bar keeps its state");
  A->setBarState(A->savedBars()[0].second);
  r.frames(10);
  check(A->barState() == mine && onBar("top.undo"), "and brings it back");
  A->setBarState("");
  r.frames(10);

  // ---- a right-click on an empty place starts it at once, with no menu in between
  {
    auto empty = [&](ui::View* bar) {  // the empty places along the middle of a bar: nothing but the bar itself is there
      std::vector<SkPoint> at;
      const SkRect b = bar->winRect();
      for (float x = b.left() + 2; x < b.right() - 2; x += 3)
        if (const ui::View* v = r.app->ui().viewAt({x, b.centerY()}); v == bar || v == bar->parent()) at.push_back({x, b.centerY()});
      return at;
    };
    auto opens = [&](SkPoint p) {
      r.press(p, 1);
      const bool ok = mover() && r.app->ui().layers().size() == 1;
      stop();
      return ok;
    };
    for (ui::View* bar : {A->transportBar(), A->topBar()}) {
      const std::string name = bar == A->topBar() ? "the top row" : "the transport bar";
      const auto at = empty(bar);
      check(at.size() > 10, name + " has empty places (" + std::to_string(at.size()) + ")");
      if (at.empty()) continue;
      check(opens(at.front()) && opens(at[at.size() / 2]) && opens(at.back()), "a right-click on an empty place of " + name + " starts it, without a menu");
      r.press(at[at.size() / 2]);
      check(!A->movingButtons(), "a plain click there does not");
    }
    const std::string was = A->barState();
    m = start();
    r.drag(mid(m->tileRect("gap")), mid(m->partRect("transport.mixer")));
    stop();
    ui::View* gap = nullptr;
    for (auto& k : A->barControls()) if (k.id.rfind("transport.extra.", 0) == 0 && k.view->winRect().width() > 0) gap = k.view;
    check(gap && opens(mid(gap)), "on a flexible gap too");
    start();
    r.png(out + "/gap.png");
    stop();
    A->setBarState(was);
    away();
    // anywhere on a button: at once, or by the one entry of the menu it has of its own
    int straight = 0, menus = 0;
    for (auto& k : A->barControls()) {
      if (A->homeBar(k.id) == 2 || k.view->hidden() || k.view->winRect().isEmpty()) continue;
      const std::string id = k.id;
      r.press(mid(k.view), 1);
      if (mover()) { ++straight; stop(); continue; }
      std::vector<std::string> odd;
      bool entry = false;
      std::function<void(const ui::View*)> walk = [&](const ui::View* v) {
        const std::string t = v->describe();
        entry |= t == "Customise transport bar" || t == "Customise top row" || t == "Button on the bar";
        if (t.rfind("Customise the ", 0) == 0 && t != "Customise transport bar" && t != "Customise top row" && t != "Customise the buttons…") odd.push_back(t);
        for (auto& c : v->children()) walk(c.get());
      };
      for (ui::View* l : r.app->ui().layers()) walk(l);
      ++menus;
      check(entry && odd.empty(), id + ": its menu customises the bar" + (odd.empty() ? "" : ", not: " + odd[0]));
      stop();
    }
    std::printf("     %d parts go straight there, %d have a menu of their own\n", straight, menus);
    r.press(mid(view("transport.keyboard")), 1);
    check(mover(), "the keyboard piano's button goes straight there");
    stop();
  }
  // ---- the pictures
  int pics = 0;
  for (auto& k : A->barControls()) {
    const auto& v = ui::barPictures(k.id);
    pics += (int)v.size();
    for (auto& p : v) {
      SkBitmap bm;
      bm.allocN32Pixels(80, 60);
      std::string last;
      bool moves = false, drawn = false;
      for (float t : {0.f, 0.21f, 0.55f, 1.3f}) {
        bm.eraseColor(SK_ColorBLACK);
        SkCanvas c(bm);
        ui::drawBarPicture(&c, p, SkRect::MakeXYWH(4, 4, 72, 52), SK_ColorWHITE, t);
        const std::string now((const char*)bm.getPixels(), bm.computeByteSize());
        drawn |= now.find_first_not_of(std::string("\0\xff", 2)) != std::string::npos || now.find("\xff\xff\xff\xff") != std::string::npos;
        moves |= !last.empty() && now != last;
        last = now;
      }
      if (!drawn) check(false, k.id + " " + p.name + " draws something");
      if (moves == (std::string(p.id) == "plain") && k.id != "transport.metronome") check(false, k.id + " " + p.name + (moves ? " stands still" : " moves"));
    }
  }
  check(pics >= 66, "all pictures are there (" + std::to_string(pics) + ")");
  for (int i = 0; i < 3; ++i) {
    for (auto& k : A->barControls()) if (const auto& v = ui::barPictures(k.id); !v.empty()) A->setPref("ui.picture." + k.id, v[(size_t)(2 + i)].id);
    away();
    r.png(out + "/pictures-" + std::to_string(i) + ".png");
    r.frames(20);
    check(r.frames(60) < 8, "chosen pictures stand still without a reason");
  }
  r.send(PointerEvent::Move, mid(view("transport.mixer")));
  check(r.frames(60) > 15, "under the pointer one moves");
  away();
  A->setBarState("");
  away();
  r.png(out + "/own.png");
  same("without a choice every button has its own picture");
  m = start();
  A->choosePicture("transport.mixer", m->partRect("transport.mixer"));
  r.frames(10);
  r.png(out + "/list.png");
  stop();
  r.press(mid(view("transport.capture")), 1);
  r.png(out + "/capture-menu.png", lower);
  stop();

  // ---- a narrow window, and with a song that plays
  r.size(1100, 700);
  r.app->ui().invalidateAll();
  away();
  r.png(out + "/narrow-before.png");
  for (ui::View* v : {A->topBar(), A->transportBar()}) std::printf("     %.0f to %.0f, scale %.2f\n", v->winRect().left(), v->winRect().right(), v->winScale());
  m = start();
  check(m->partRect("transport.performance").right() <= 1100 && !m->partRect("transport.performance").isEmpty() && m->buttonRect("Done").right() <= 1100, "in a narrow window all of it is there");
  r.png(out + "/narrow.png");
  stop();
  std::printf(gFails ? "%d failed\n" : "all fine\n", gFails);
  return gFails ? 1 : 0;
}
