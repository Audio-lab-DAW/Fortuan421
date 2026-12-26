// Fortuan Native: the channel panel beside the devices (devices/track_strip.h, 25 Dec 2026), in the whole app.
//   fortuan_native_channel_panel_test --out DIR          (exit 0 = every check passed)
// Real pointer, wheel and key events: every value moves from where it stands (nothing jumps to the pointer), Shift, typed
// numbers, sends, output, input, Dry | A | B, the slim panel, Auto gain, the Fan's shape; a redrawn part equals a full
// redraw; and a picture of every kind of track, wide and slim, dark and light.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "devices/dock.h"
#include "devices/track_strip.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mixer/mixer.h"
#include "platform/fontmgr.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;
using dev::StereoFan;
using dev::TrackStrip;
using P = dev::TrackStrip;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool like(double a, double b, double by = .002) { return std::fabs(a - b) <= by; }
std::string num(double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return b; }
struct TestHost : Host {
  std::string dir, clip;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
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

const char* kSong = R"({"bpm":120,"tracks":[
  {"id":"lead","name":"Lead synth","kind":"inst","color":"#4cc9f0","vol":0.8,"pan":0,"width":100,"sends":{"rv":0.32},"lanes":[],"clips":[],
   "fx":[{"id":"c1","type":"comp","on":true,"p":{"threshold":-20,"ratio":4}},{"id":"q1","type":"eq","on":false,"p":{}}]},
  {"id":"vox","name":"Voice with a long name","kind":"audio","color":"#ef7d57","vol":1,"pan":-0.3,"width":130,"grp":"gr","fx":[],"lanes":[],"clips":[]},
  {"id":"gr","name":"Band","kind":"group","color":"#b38df7","vol":0.9,"pan":0,"fx":[],"lanes":[],"clips":[]},
  {"id":"rv","name":"Reverb","kind":"return","color":"#5fd38d","vol":1,"pan":0,"fx":[],"lanes":[],"clips":[]},
  {"id":"dl","name":"Delay","kind":"return","color":"#f2c14e","vol":1,"pan":0,"fx":[],"lanes":[],"clips":[]},
  {"id":"rm","name":"Room","kind":"return","color":"#e06c9f","vol":1,"pan":0,"fx":[],"lanes":[],"clips":[]}]})";
enum { kLead = 0, kVox = 1, kGroup = 2, kReverb = 3 };

struct Rig {
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  int W = 1440, H = 900;
  double now = 0;
  void settle(double s = .1) {
    for (double t = 0; t < s; t += 1 / 60.0) {
      now += 1 / 60.0;
      if (!app->needsFrame(now)) continue;
      app->draw(surf->getCanvas(), W * 2, H * 2, 2, now);
      app->frameDone({2.0, -1, 1000 / 60.0});
    }
  }
  TrackStrip* st() { return app->devicesDock()->strip(); }
  SkBitmap grab(SkRect r) {
    SkBitmap b;
    b.allocPixels(SkImageInfo::MakeN32Premul(int(r.width() * 2), int(r.height() * 2), SkColorSpace::MakeSRGB()));
    surf->readPixels(b, int(r.left() * 2), int(r.top() * 2));
    return b;
  }
  void shot(const std::string& name, SkRect r) {
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    const SkBitmap b = grab(r);
    SkPngEncoder::Encode(&f, b.pixmap(), {});
  }
  SkPoint at(SkPoint local) { const SkRect w = st()->winRect(); return {w.left() + local.x() * st()->winScale(), w.top() + local.y() * st()->winScale()}; }
  SkPoint mid(P::Part p) { const SkRect r = st()->rect(p); return at({r.centerX(), r.centerY()}); }
  void ev(PointerEvent::Kind k, SkPoint p, int button = 0, int clicks = 1, uint32_t mods = 0) { app->pointer({k, p.x(), p.y(), button, clicks, mods}); }
  void click(SkPoint p, int button = 0, int clicks = 1, uint32_t mods = 0) { ev(PointerEvent::Move, p); ev(PointerEvent::Down, p, button, clicks, mods); ev(PointerEvent::Up, p, button, clicks, mods); settle(); }
  void drag(SkPoint a, float dx, float dy, uint32_t mods = 0, bool drop = true) {
    const float k = st()->winScale();
    ev(PointerEvent::Move, a);
    ev(PointerEvent::Down, a, 0, 1, mods);
    for (int i = 1; i <= 8; ++i) ev(PointerEvent::Move, {a.x() + dx * k * i / 8, a.y() + dy * k * i / 8}, 0, 1, mods);
    if (drop) ev(PointerEvent::Up, {a.x() + dx * k, a.y() + dy * k}, 0, 1, mods);
    settle();
  }
  void wheel(SkPoint p, float dy, double rest = .6) {
    ScrollEvent e{};
    e.x = p.x(); e.y = p.y(); e.dy = dy;
    ev(PointerEvent::Move, p);
    app->scroll(e);
    settle(rest);
  }
  void key(Key k) { app->key({true, false, k, 0}); app->key({false, false, k, 0}); settle(); }
  void type(const std::string& s, Key end = Key::Enter) { TextEvent t; t.utf8 = s; app->text(t); settle(); key(end); }
  static ui::View* find(ui::View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (ui::View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  bool menu(const std::string& t) {  // an entry of the open menu
    settle(.3);
    const auto open = app->ui().layers();
    for (auto it = open.rbegin(); it != open.rend(); ++it)
      if (ui::View* f = find(*it, t)) { click({f->winRect().centerX(), f->winRect().centerY()}); settle(.3); return true; }
    return false;
  }
};

// how many pixels of two pictures differ by more than a rounding
int differ(const SkBitmap& a, const SkBitmap& b, int by = 1, SkIRect* box = nullptr) {  // box: where
  int n = 0;
  for (int y = 0; y < std::min(a.height(), b.height()); ++y)
    for (int x = 0; x < std::min(a.width(), b.width()); ++x) {
      const SkColor p = a.getColor(x, y), q = b.getColor(x, y);
      if (std::abs(int(SkColorGetR(p)) - int(SkColorGetR(q))) <= by && std::abs(int(SkColorGetG(p)) - int(SkColorGetG(q))) <= by && std::abs(int(SkColorGetB(p)) - int(SkColorGetB(q))) <= by) continue;
      ++n;
      if (box) box->join(SkIRect::MakeXYWH(x, y, 1, 1));
    }
  return n;
}
}  // namespace

int main(int argc, char** argv) {
  std::string out = "channel-panel-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  const std::string file = out + "/panel.421";
  {
    Value v;
    std::string err;
    song::Song s;
    if (!fm::json::read(kSong, v, err)) { std::printf("json: %s\n", err.c_str()); return 1; }
    s.openValue(v, "Panel");
    if (!s.save(file, err)) { std::printf("save: %s\n", err.c_str()); return 1; }
  }
  TestHost host;
  host.dir = out + "/state";
  Rig R;
  R.out = out;
  R.surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(R.W * 2, R.H * 2, SkColorSpace::MakeSRGB()));
  R.app = std::make_unique<AppCore>(host, 0, false);
  R.settle(.2);
  check(R.app->openSong(file), "the song opens");
  ui::ArrangeScreen* A = R.app->arrangement();
  song::Song* S = A->song();
  dev::DevicesDock* D = R.app->devicesDock();
  if (!S || S->tracks.size() != 6) { std::printf("no song\n"); return 1; }
  D->setFolded(false);
  R.settle(.5);
  TrackStrip* st = R.st();
  auto show = [&](int t) { if (t < 0) A->selectMaster(); else A->selectTrack(t); R.settle(.3); };
  auto T = [&](int t) -> const song::Track& { return S->tracks[(size_t)t]; };
  auto val = [&](int t, const char* k) { return S->value().get("tracks").at((size_t)t).get(k); };
  auto sendOf = [&](int t, const std::string& r) { for (auto& s : T(t).sends) if (s.first == r) return s.second; return 0.0; };
  auto db = [&] { return 20 * std::log10(std::max(1e-9, st->vol())); };
  auto one = [&](const std::string& what, const std::function<void()>& f) {  // f is one step to undo
    const Value was = S->value();
    f();
    const Value is = S->value();
    S->undo();
    const bool ok = !fm::equal(is.get("tracks"), was.get("tracks")) && fm::equal(S->value().get("tracks"), was.get("tracks"));
    S->redo();
    A->edited(true);
    R.settle();
    check(ok, what + ": one step to undo");
  };

  // ---- every kind of track has its own rows; all fit, none lie on each other
  auto fits = [&](const std::string& who) {
    std::string bad;
    const SkRect all = SkRect::MakeWH(st->slim() ? P::kSlim : P::kWide, P::kHigh);
    std::vector<P::Part> on;
    for (int i = 0; i < P::kParts; ++i) if (!st->rect((P::Part)i).isEmpty()) on.push_back((P::Part)i);
    for (P::Part p : on) {
      const SkRect r = st->rect(p);
      if (!all.contains(r) || r.width() < 12 || r.height() < 13) bad += " part " + std::to_string(p) + " is too small or outside";
      for (P::Part q : on) if (q > p && !(p == P::Pan && q == P::Width) && SkRect::Intersects(r.makeInset(.1f, .1f), st->rect(q).makeInset(.1f, .1f))) bad += " " + std::to_string(p) + " on " + std::to_string(q);
    }
    check(bad.empty(), who + ": every part fits" + bad);
  };
  auto has = [&](P::Part p) { return !st->rect(p).isEmpty(); };
  for (int slim = 0; slim < 2; ++slim) {
    if (slim) { show(kLead); R.click(R.mid(P::Slim)); R.settle(.3); }
    for (int t : {(int)kLead, (int)kVox, (int)kGroup, (int)kReverb, -1}) {
      show(t);
      const std::string who = std::string(t < 0 ? "Master" : T(t).name) + (slim ? ", slim" : "");
      fits(who);
      R.shot((slim ? "slim-" : "wide-") + std::string(t < 0 ? "master" : T(t).id), D->winRect().makeInset(0, 0).intersect(SkRect::MakeXYWH(0, st->winRect().top() - 8, 420, 240)) ? SkRect::MakeXYWH(0, st->winRect().top() - 8, 420, 240) : st->winRect());
      if (slim) { check(like(st->winRect().width() / st->winScale(), P::kSlim, .5) && has(P::Mute) == (t >= 0) && !has(P::Pan), who + ": 52 points, the level and M and S"); continue; }
      check(has(P::Input) == (t == kVox) && has(P::MonOff) == (t == kVox) && has(P::MonAuto) == (t == kVox) && has(P::MonIn) == (t == kVox) && has(P::Rec) == (t == kLead || t == kVox) && has(P::Send0) == (t >= 0 && t != kReverb) && has(P::Out) == (t >= 0) && has(P::Loud) == (t < 0) && has(P::BassMono),
            who + ": its own rows, and only those");
    }
    if (slim) {
      check(R.app->frame().prefs.flag("devices.slimChannel"), "the slim panel is remembered");
      show(kLead);
      R.click(R.mid(P::Mute));
      check(T(kLead).mute, "slim: M mutes");
      R.click(R.mid(P::Mute));
      const double was = st->vol();
      R.drag(R.mid(P::Fader), 0, -20);
      check(st->vol() > was, "slim: the fader works");
      S->undo(); A->edited(true);
      R.click(R.mid(P::Slim));
      check(!st->slim() && has(P::Pan) && !R.app->frame().prefs.flag("devices.slimChannel"), "a click on its number opens the panel again");
    }
  }

  // ---- the volume: nothing jumps
  show(kLead);
  {
    const double v0 = st->vol();
    const SkRect f = st->rect(P::Fader);
    R.click(R.at({f.centerX(), f.bottom() - 12}));
    check(st->vol() == v0 && T(kLead).vol == v0, "a click low in the level changes nothing");
    one("the fader", [&] { R.drag(R.at({f.centerX(), f.bottom() - 12}), 0, -30); });
    const double up = dev::stripFaderPos(st->vol()) - dev::stripFaderPos(v0);
    check(like(up, 30.0 / 152, .02) && like(T(kLead).vol, st->vol(), 1e-3), "dragged up 30 points from there it goes up by as much, from where it stood (" + num(up) + ")");
    const double v1 = st->vol();
    R.drag(R.mid(P::Fader), 0, 30, kShift);
    const double fine = dev::stripFaderPos(v1) - dev::stripFaderPos(st->vol());
    check(like(fine, .12 * 30 / 152, .006), "with Shift it goes a tenth of that (" + num(fine) + ")");
    R.click(R.mid(P::Readout));
    check(!st->field()->hidden(), "a click on the number opens a line to type in");
    R.type("-6,5 dB");
    check(st->field()->hidden() && like(db(), -6.5, .05) && like(20 * std::log10(T(kLead).vol), -6.5, .05), "typed: -6,5 dB (" + num(db()) + ")");
    R.click(R.mid(P::Readout));
    R.type("-20", Key::Escape);
    check(like(db(), -6.5, .05), "Escape leaves the old number");
    R.click(R.mid(P::Fader), 0, 2);
    check(like(db(), 0, .01), "a double-click: 0 dB");
    const double w0 = st->vol();
    R.wheel(R.mid(P::Fader), 1);
    const double w1 = st->vol();
    R.wheel(R.mid(P::Fader), -1);
    check(w1 > w0 && like(st->vol(), w0, .01), "the wheel turns it up and down");
  }

  // ---- the Fan: pan and width
  {
    const StereoFan* fan = st->fan();
    auto on = [&](SkPoint p) { const SkRect f = fan->frame(); return R.at({p.x() + f.left(), p.y() + f.top()}); };
    const SkPoint mid = on(fan->spot(0, .4f));
    R.click(mid);
    check(T(kLead).pan == 0, "a click in the Fan changes nothing");
    one("the pan", [&] { R.drag(mid, fan->radius() * .5f, 0); });
    check(like(T(kLead).pan, .5, .03), "dragged sideways: the pan (" + num(T(kLead).pan) + ")");
    R.click(on(fan->spot(.2f, .3f)), 0, 2);
    check(T(kLead).pan == 0, "a double-click: the middle");
    R.click(R.at({st->rect(P::Pan).left() + 14, st->rect(P::Pan).top() + 16}));
    R.type("L20");
    check(like(T(kLead).pan, -.2), "typed: L20");
    R.click(on(fan->spot(-.2f, .3f)), 0, 2);
    // the two sides: outwards is wider on both
    for (int side : {-1, 1}) {
      const StereoFan::Place g = StereoFan::place(0, st->widthPct());
      one(side < 0 ? "the left side" : "the right side", [&] { R.drag(on(fan->spot(side < 0 ? g.l : g.r, .85f)), -side * fan->radius() * .2f, 0); });
      check(val(kLead, "width").num() < 100 - (side < 0 ? 30 : 60), std::string(side < 0 ? "left" : "right") + " side pulled inwards: narrower (" + num(val(kLead, "width").num()) + ")");
    }
    R.click(R.mid(P::Width));
    R.type("150 %");
    check(val(kLead, "width").num() == 150, "typed: 150 %");
    R.settle();
    R.shot("fan-150", st->winRect());
    R.click(R.mid(P::Width), 1);
    check(R.menu("Mono") && val(kLead, "width").num() == 0, "its menu has Mono");
    const StereoFan::Place g = StereoFan::place(0, 0);
    R.drag(on(fan->spot(g.r, .85f)), 12, 0);
    check(val(kLead, "width").num() > 20, "closed, it opens again by one of its sides");
    R.click(R.mid(P::Width), 0, 2);
    check(val(kLead, "width").num() == 100, "a double-click: as it was recorded");
    R.settle(.6);  // (what follows a turn at once is still the same step)
    for (int i = 0; i < 3; ++i) R.wheel(R.mid(P::Width), 1, .1);
    R.settle(.6);
    const double wide = val(kLead, "width").num();
    S->undo(); A->edited(true);
    R.settle(.3);
    check(wide > 110 && val(kLead, "width").num() == 100, "the wheel: three notches are one step to undo (" + num(wide) + ", " + num(val(kLead, "width").num()) + ")");
    S->redo(); A->edited(true);
    R.settle(.3);
    R.click(R.mid(P::Width), 0, 2);
  }

  // ---- the Fan's bright shape is the sound
  {
    StereoFan* fan = st->fan();
    auto hear = [&](float l, float r, float k) { for (int i = 0; i < 40; ++i) { st->heard(l, r, .5f * std::max(l, r), k); R.settle(1 / 30.0); } };
    hear(.5f, .5f, 1);
    const float mono = fan->spread(), loud = fan->loud();
    hear(.5f, .5f, 0);
    const float wide = fan->spread();
    hear(.5f, .05f, .2f);
    R.shot("sound-left", st->winRect());
    hear(.5f, .5f, .3f);
    R.shot("sound-wide", st->winRect());
    check(mono < .25f && wide > .7f && loud > .5f, "a mono sound is narrow, two different sides are wide (" + num(mono) + ", " + num(wide) + ")");
    // a moving level draws its part only: the same picture as when everything is drawn
    hear(.9f, .6f, .5f);
    hear(.2f, .3f, .5f);
    R.settle(2);  // the peak lines come down by themselves: at rest before the two pictures
    const SkRect box = st->winRect().makeOutset(6, 2);
    const SkBitmap part = R.grab(box);
    R.app->ui().invalidateAll();
    R.settle();
    SkIRect at = SkIRect::MakeEmpty();
    const int d = differ(part, R.grab(box), 10, &at);  // (a slanted edge at the border of a redrawn part differs by a hair)
    check(d <= 4, "parts drawn again equal a full redraw (" + std::to_string(d) + " pixels differ" + (d ? ", at " + num(at.left() / 2.0 - 6) + ", " + num(at.top() / 2.0 - 2) + " to " + num(at.right() / 2.0 - 6) + ", " + num(at.bottom() / 2.0 - 2) : "") + ")");
    hear(0, 0, 0);
    check(fan->loud() == 0, "silence: the shape is gone");
    R.settle(1.5);
    int frames = 0;  // (the track has a compressor: the app tells its orange bar the same value with every frame)
    for (int i = 0; i < 60; ++i) { frames += R.app->needsFrame(R.now + 1 / 60.0); R.settle(1 / 60.0); }
    check(frames <= 1, "at rest the panel asks for no frames (" + std::to_string(frames) + " in a second)");
  }

  // ---- Bass mono, Gain, Auto gain, phase
  {
    const SkRect b = st->rect(P::BassMono);
    R.click(R.at({b.left() + 16, b.centerY()}));
    check(val(kLead, "bmono").get("on").boolean() && val(kLead, "bmono").get("f").num() == 120, "Bass mono: a click switches it on, 120 Hz");
    one("its frequency", [&] { R.drag(R.at({b.left() + 16, b.centerY()}), 20, 0); });
    check(val(kLead, "bmono").get("f").num() > 150, "dragged: a higher frequency (" + num(val(kLead, "bmono").get("f").num()) + ")");
    R.click(R.at({b.right() - 12, b.centerY()}));
    R.type("90");
    check(val(kLead, "bmono").get("f").num() == 90, "typed: 90 Hz");
    R.click(R.at({b.left() + 16, b.centerY()}));
    check(!val(kLead, "bmono").get("on").boolean(), "a click on its name: off");
    const SkRect g = st->rect(P::Gain);
    R.drag(R.at({g.left() + 12, g.centerY()}), 20, 0);
    check(like(val(kLead, "trim").num(), 6, .2), "Gain dragged by 20 points: +6 dB (" + num(val(kLead, "trim").num()) + ")");
    R.click(R.at({g.left() + 12, g.centerY()}), 0, 2);
    check(val(kLead, "trim").num() == 0, "a double-click: 0 dB");
    R.click(R.mid(P::Fader), 0, 2);  // the fader at 0 dB
    R.click(R.mid(P::AutoGain));
    check(st->listening(), "Auto listens");
    for (int i = 0; i < 40; ++i) { st->heard(.0f, .0f, 0, 1); R.settle(1 / 30.0); }
    check(st->listening() && val(kLead, "trim").num() == 0, "it waits while nothing plays");
    for (int i = 0; i < 130 && st->listening(); ++i) { st->heard(.0631f, .0631f, .0316f, 1); R.settle(1 / 30.0); }  // -30 dB on average, peaks at -24
    check(!st->listening() && like(val(kLead, "trim").num(), 12, .3), "after three seconds at -30 dB: +12 dB (" + num(val(kLead, "trim").num()) + ")");
    R.click(R.at({g.left() + 12, g.centerY()}), 0, 2);
    R.click(R.mid(P::AutoGain));
    for (int i = 0; i < 130 && st->listening(); ++i) { st->heard(.708f, .5f, .0316f, 1); R.settle(1 / 30.0); }
    check(like(val(kLead, "trim").num(), -3, .3), "with peaks at -3 dB it keeps them below -6 (" + num(val(kLead, "trim").num()) + ")");
    R.click(R.at({g.left() + 12, g.centerY()}), 0, 2);
    {  // the Gain before the devices: heard while it moves, and Auto listens to what goes into them
      const SkPoint q = R.at({g.left() + 12, g.centerY()});
      const float k = st->winScale();
      R.ev(PointerEvent::Move, {q.x(), q.y()});
      R.ev(PointerEvent::Down, {q.x(), q.y()});
      R.ev(PointerEvent::Move, {q.x() + 10 * k, q.y()});
      R.ev(PointerEvent::Move, {q.x() + 20 * k, q.y()});
      R.settle(.1);
      check(like(val(kLead, "trim").num(), 6, .3) && val(kLead, "trimIn").boolean() && st->gainFront(), "in the hand it is in the song already, before the devices (" + num(val(kLead, "trim").num()) + ")");
      R.ev(PointerEvent::Up, {q.x() + 20 * k, q.y()});
      R.settle(.1);
      R.click(R.mid(P::AutoGain));
      for (int i = 0; i < 130 && st->listening(); ++i) { st->source(-30, .0631f); st->heard(.9f, .9f, .5f, 1); R.settle(1 / 30.0); }
      check(like(val(kLead, "trim").num(), 12, .2), "Auto: what goes into the devices counts, not what comes out (" + num(val(kLead, "trim").num()) + ")");
      R.click(q, 1);
      check(R.menu("After the devices") && !val(kLead, "trimIn").boolean() && !st->gainFront() && val(kLead, "trim").num() > 11, "its menu moves it behind the devices");
      R.click(q, 1);
      check(R.menu("Before the devices") && st->gainFront(), "and back");
      R.click(q, 0, 2);
      R.settle(.1);
      check(val(kLead, "trim").num() == 0 && st->gainFront(), "at 0 dB");
    }
    R.click(R.mid(P::Phase));
    check(val(kLead, "phase").boolean(), "phase");
    R.click(R.mid(P::Phase));
  }

  // ---- sends and output
  {
    show(kLead);
    R.app->frame().cmds.run("transport.stop");
    const Value was = S->value();
    one("a send", [&] { R.drag(R.mid(P::Send0), 20, 0); });
    check(sendOf(kLead, "rv") > .45, "the first row is the send it uses: Reverb goes up (" + num(sendOf(kLead, "rv")) + ")");
    R.click(R.at({st->rect(P::Send1).right() - 12, st->rect(P::Send1).centerY()}));
    R.type("40");
    R.settle(1.5);
    check(like(sendOf(kLead, "dl"), .4, .01), "the second row opens a new send, typed: 40 % (" + num(sendOf(kLead, "dl")) + ")");
    R.click(R.mid(P::Pre0));
    check(T(kLead).sendPre == std::vector<std::string>{"rv"}, "P: before the fader");
    R.click(R.mid(P::Send0), 1);
    check(R.menu("After the fader (post)") && T(kLead).sendPre.empty(), "and its menu puts it back");
    R.click(R.mid(P::Send1), 1);
    check(R.menu("Remove send") && sendOf(kLead, "dl") == 0, "Remove send");
    R.click(R.mid(P::Out));
    check(R.menu("Band") && T(kLead).out == "gr", "the output: to a group");
    R.shot("sends", st->winRect());
    R.click(R.mid(P::Out));
    check(R.menu("Default (Master)") && T(kLead).out.empty(), "and back to the Master");
    show(kVox);
    R.click(R.mid(P::Input));
    check(R.menu("Input 2") && val(kVox, "recIn").str() == "2", "an audio track's input");
    R.click(R.mid(P::MonAuto));
    check(val(kVox, "mon").str() == "auto", "the Auto tab");
    check(!A->monitorHears(kVox), "Auto on a track that is not armed waits: not lit");
    R.shot("monitor-auto-waits", st->winRect());
    R.click(R.mid(P::Rec));
    check(A->monitorHears(kVox), "armed: Auto hears the input, lit");
    R.shot("monitor-auto-heard", st->winRect());
    R.click(R.mid(P::Rec));
    R.click(R.mid(P::MonIn));
    check(val(kVox, "mon").str() == "in" && A->monitorHears(kVox), "the In tab: always lit");
    R.shot("monitor-in", st->winRect());
    R.click(R.mid(P::MonOff));
    check(val(kVox, "mon").str() == "off" && !A->monitorHears(kVox), "the Off tab");
    R.shot("monitor-off", st->winRect());
    R.click(R.mid(P::MonOff), 1);
    check(R.menu("In") && val(kVox, "mon").str() == "in", "right-click goes straight to one of the three");
    show(kLead);
  }

  // ---- the three versions, the name
  {
    R.click(R.mid(P::Dry));
    check(val(kLead, "fxByp").boolean(), "Dry: the track without its effects");
    R.click(R.mid(P::B));
    check(!val(kLead, "fxByp").boolean() && val(kLead, "fxAB").get("cur").str() == "b", "B: they are back, in the second version");
    R.click(R.mid(P::A));
    check(val(kLead, "fxAB").get("cur").str() == "a", "A");
    const SkPoint a = R.mid(P::A), b = R.mid(P::B);
    R.drag(a, (b.x() - a.x()) / st->winScale(), 0);
    check(val(kLead, "fxAB").get("cur").str() == "a" && fm::equal(val(kLead, "fxAB").get("b"), val(kLead, "fx")), "A dragged onto B: B is a copy of it, A still plays");
    R.click(R.mid(P::Even));
    check(S->even.count("lead") == 1 && !S->even["lead"].b, "=: same loudness is on");
    S->even["lead"].db[0] = -6;
    R.shot("same-loudness", st->winRect());
    const double as = S->liveVols()[(size_t)kLead];
    R.click(R.mid(P::Dry));
    check(like(as / S->liveVols()[(size_t)kLead], .501, .002), "A plays 6 dB lower than Dry, by what its devices add");
    R.click(R.mid(P::A));
    R.click(R.mid(P::Even));
    check(S->even.empty(), "and off again");
    R.click(R.mid(P::Name), 0, 2);
    R.type("Bells");
    check(T(kLead).name == "Bells" && st->describe() == "track strip Bells", "a double-click on the name: a new one");
  }

  // ---- automation, copy and paste
  {
    std::vector<song::Pt> ramp(2);
    ramp[0].v = .2; ramp[1].b = 8; ramp[1].v = .8;
    S->setPoints(kLead, "p:t:lead:vol", "", ramp, false);
    A->edited(true);
    A->onAutoChanged();
    R.settle(.3);
    check(st->moving(P::Fader) == 1 && st->moving(P::Pan) == 0, "an automated volume carries a red dot");
    R.shot("automated", st->winRect());
    const SkRect f = st->rect(P::Readout);
    R.click(R.at({f.left() + 7, f.centerY() - 5}));
    bool lane = false;
    for (auto& l : T(kLead).lanes) lane |= l.key == "p:t:lead:vol";
    check(lane, "a click on it shows the lane");
    S->undo(); A->edited(true); A->onAutoChanged(); R.settle(.3);
    R.click(R.mid(P::Pan), 1);
    check(R.menu("Copy the value") && host.clip == "C", "a value is copied");
    host.clip = "R 35";
    R.click(R.mid(P::Pan), 1);
    check(R.menu("Paste a value") && like(T(kLead).pan, .35), "and pasted (" + num(T(kLead).pan) + ")");
    R.click(R.mid(P::Pan), 1);
    check(R.menu("Back to the default") && T(kLead).pan == 0, "and put back");
  }

  // ---- the Master, the Blind test
  {
    show(-1);
    R.click(R.mid(P::CheckMono));
    check(A->mixer()->checkOn(ui::MixerStrip::Mono), "Master: Mono");
    R.click(R.mid(P::CheckMono));
    st->setLoudness(-13.6f, -14, 7);
    R.settle();
    R.shot("master-loud", st->winRect());
    show(kLead);
    st->setCovered(true);
    R.settle();
    const double v = st->vol();
    R.drag(R.mid(P::Fader), 0, -20);
    check(st->vol() == v && st->fan()->hidden() && st->meter()->hidden(), "the Blind test covers all of it");
    R.shot("covered", st->winRect());
    st->setCovered(false);
  }

  // ---- in the other looks
  for (const char* id : {"dark", "light", "classic"}) {
    R.app->frame().prefs.set("look.theme", frame::Json(std::string(id)));
    R.settle(.6);
    for (int t : {(int)kLead, (int)kVox}) {
      show(t);
      for (int i = 0; i < 20; ++i) { st->heard(.55f, .4f, .25f, .4f); st->setReduction(5); R.settle(1 / 30.0); }
      R.shot(std::string("look-") + id + "-" + T(t).id, SkRect::MakeXYWH(0, st->winRect().top() - 6, 420, st->winRect().height() + 12));
    }
  }

  std::printf("%s: %d checks, %d failed\n", gFails ? "FAIL" : "PASS", gChecks, gFails);
  return gFails ? 1 : 0;
}
