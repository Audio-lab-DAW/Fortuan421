// Fortuan Native: macro devices (decks/): the pictures and measures of all of them, how each one talks, what their keys and dials do
// in the app, and their page in the settings (frame/settings_decks.h). Every device here is a pretend one.
//   fortuan_native_decks_test --out DIR [--dump DIR]     (exit 0 = every check passed)
//   --dump writes the packets for one test picture on every device, to compare them with the libraries they were learnt from
#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "decks/decks.h"
#include "decks/draw.h"
#include "devices/catalog.h"
#include "frame/settings_decks.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPixmap.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "platform/fontmgr.h"

namespace fs = std::filesystem;
using namespace fn;
using decks::Event;
using decks::Model;
using decks::Part;
using T = ui::ArrangeScreen::Tool;

namespace {
int gFails = 0;
std::string gOut;
double gClock = 100;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
bool same(double a, double b, double e = 1e-4) { return std::fabs(a - b) < e; }

struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void wakeFromThread() override { ready = true; }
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
  bool programRuns(const std::string& n) override { return n == program; }
  std::vector<double> later;
  void callLater(double s) override { later.push_back(gClock + s); }
  std::atomic<bool> ready{false};
  std::string program;
};

// ---- a pretend device: what it is sent is kept, what it says is put in
struct Plug {
  std::mutex mu;
  std::condition_variable cv;
  std::deque<std::vector<uint8_t>> says;
  std::vector<decks::Packet> got;
  bool woken = false, gone = false, closed = false;
  std::function<void(const decks::Packet&, Plug&)> answer;  // under mu
  void say(std::vector<uint8_t> b) { { std::lock_guard<std::mutex> l(mu); says.push_back(std::move(b)); } cv.notify_all(); }
  void pull() { { std::lock_guard<std::mutex> l(mu); gone = true; } cv.notify_all(); }
  size_t count(const std::function<bool(const decks::Packet&)>& f) { std::lock_guard<std::mutex> l(mu); return (size_t)std::count_if(got.begin(), got.end(), f); }
  void forget() { std::lock_guard<std::mutex> l(mu); got.clear(); }
};
struct FakeWire : decks::Wire {
  std::shared_ptr<Plug> p;
  explicit FakeWire(std::shared_ptr<Plug> q) : p(std::move(q)) {}
  ~FakeWire() override { p->closed = true; }
  bool write(decks::Packet::To to, const uint8_t* b, size_t n) override {
    std::lock_guard<std::mutex> l(p->mu);
    if (p->gone) return false;
    p->got.push_back({to, std::vector<uint8_t>(b, b + n), {}});
    if (p->answer) p->answer(p->got.back(), *p);
    return true;
  }
  int read(uint8_t* b, size_t cap, int ms) override {
    std::unique_lock<std::mutex> l(p->mu);
    auto some = [&] { return !p->says.empty() || p->woken || p->gone; };
    if (ms < 0) p->cv.wait(l, some); else p->cv.wait_for(l, std::chrono::milliseconds(ms), some);
    if (p->says.empty()) { p->woken = false; return p->gone ? -1 : 0; }
    const auto v = std::move(p->says.front());
    p->says.pop_front();
    std::copy_n(v.begin(), std::min(cap, v.size()), b);
    return (int)std::min(cap, v.size());
  }
  void wake() override { { std::lock_guard<std::mutex> l(p->mu); p->woken = true; } p->cv.notify_all(); }
};
struct FakeSystem : decks::DeckSystem {
  std::vector<decks::Port> now;
  std::map<std::string, std::shared_ptr<Plug>> plugs;
  Why refuse = Why::Ok;
  std::vector<decks::Port> ports() override { return now; }
  std::unique_ptr<decks::Wire> open(const decks::Port& p, int, Why& why) override {
    why = refuse;
    if (refuse != Why::Ok) return nullptr;
    auto q = plugs[p.path] = std::make_shared<Plug>();
    const Model* m = decks::modelOf(p.vendor, p.product);
    if (m->talk == decks::Talk::Loupedeck) q->answer = [](const decks::Packet& k, Plug& me) {
      if (k.bytes[0] == 'G') { const char* s = "HTTP/1.1 101 Switching Protocols\r\n\r\n"; me.says.push_back(std::vector<uint8_t>(s, s + std::strlen(s))); return; }
      const size_t at = k.bytes[1] == 0xff ? 14 : 6;
      if (k.bytes.size() > at + 2) me.says.push_back({0x82, 4, 4, k.bytes[at + 1], k.bytes[at + 2], 1});
    };
    return std::make_unique<FakeWire>(q);
  }
  std::shared_ptr<Plug> plug(const std::string& id) {  // the device with this picture is plugged in
    const Model* m = decks::model(id);
    decks::Port p;
    p.path = id;
    p.vendor = (uint16_t)(m->ids[0] >> 16);
    p.product = (uint16_t)m->ids[0];
    p.line = m->talk == decks::Talk::Loupedeck || m->talk == decks::Talk::TourBox;
    p.page = p.line ? 0 : m->talk == decks::Talk::Mirabox || m->talk == decks::Talk::MxKeypad ? 0xffa0 : 12;
    p.usage = 1;
    now.push_back(p);
    changed();
    return nullptr;
  }
  void pull(const std::string& id) {
    std::erase_if(now, [&](auto& p) { return p.path == id; });
    if (plugs.count(id)) plugs[id]->pull();
    changed();
  }
};

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  ui::ArrangeScreen* A;
  song::Song* S = nullptr;
  std::string dir;
  double now = 0;
  int frames = 0;
  FakeSystem* sys = nullptr;
  int W = 1440, H = 1000, songs = 0;
  explicit Rig(const std::string& d) : dir(d) {
    fs::create_directories(d + "/settings");
    host.dir = d + "/settings";
    app = std::make_unique<AppCore>(host, 50, false);
    auto s = std::make_unique<FakeSystem>();
    sys = s.get();
    app->setDecks(std::move(s));
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    app->showArrangement(true);
    A = app->arrangement();
  }
  ~Rig() { app->frame().shutdown(); }
  // an audio track (c1 at 0, 8 beats; c2 at 32), an instrument track (m1 at 4, 6 beats, three notes), an empty one, a muted one
  void fresh() {
    const std::string pluck = fm::json::toText(dev::newInst(*dev::Catalog::get().inst("pluck")));
    const std::string text = R"({"bpm":120,"tracks":[
      {"id":"t1","kind":"audio","name":"Beat","color":"#f72585","vol":0.8,"pan":0,"fx":[],"clips":[
        {"id":"c1","name":"Loop","buf":"b1","start":0,"len":8,"off":0,"dur":4},{"id":"c2","name":"Loop","buf":"b1","start":32,"len":4,"off":2,"dur":4}]},
      {"id":"t2","kind":"inst","name":"Pluck","color":"#80ed99","vol":0.8,"pan":0,"fx":[],"inst":)" + pluck + R"(,"clips":[
        {"id":"m1","name":"Notes","start":4,"len":6,"off":0,"notes":[{"s":0,"l":2,"p":57,"v":0.8},{"s":2,"l":1,"p":60,"v":0.8},{"s":3,"l":1,"p":64,"v":0.8}]}]},
      {"id":"t3","kind":"inst","name":"Empty","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[],"inst":)" + pluck + R"(,"clips":[]},
      {"id":"t4","kind":"audio","name":"Quiet","color":"#ffd166","vol":0.8,"pan":0,"mute":true,"fx":[],"clips":[
        {"id":"q1","name":"Loop","buf":"b1","start":16,"len":8,"off":0,"dur":4}]}]})";
    fm::Value v;
    std::string err;
    if (!fm::json::read(text, v, err)) { check(false, "the test song reads: " + err); return; }
    auto s = std::make_unique<song::Song>();
    s->openValue(v, "quick test " + std::to_string(++songs));
    s->writeAudio(dir + "/audio" + std::to_string(songs), err);
    std::vector<float> x(4 * 48000);
    for (size_t i = 0; i < x.size(); ++i) x[i] = 0.4f * (float)std::sin(i * 0.03);
    if (s->addAudioAs("b1", x, x, 48000, err).empty()) check(false, "the test audio: " + err);
    A->openSong(std::move(s));
    S = A->song();
    A->setTool(T::Pointer);
    A->focus();
    A->locate(60);  // out of the way: its line can be grabbed in the tracks
    settle();
    until([&] { return !A->engine().loading(); });
  }
  void frame(double dt = 1 / 60.0) {
    now += dt;
    gClock += dt;
    if (host.ready.exchange(false)) app->engineReady();
    for (size_t i = 0; i < host.later.size();)
      if (host.later[i] <= gClock) { host.later.erase(host.later.begin() + (long)i); app->timeUp(); } else ++i;
    if (!app->needsFrame(now)) return;
    ++frames;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  }
  void settle(double s = .3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); }
  bool until(const std::function<bool()>& f, double secs = 20) {
    for (int i = 0; i < secs * 200; ++i) { if (f()) return true; frame(); std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
    return f();
  }
  void shot(const std::string& name) {
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((gOut + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  void down(Key k, uint32_t m = 0, bool repeat = false) { app->key({true, repeat, k, m}); frame(); }
  void up(Key k, uint32_t m = 0) { app->key({false, false, k, m}); frame(); }
  void tap(Key k, uint32_t m = 0) { down(k, m); up(k, m); }
  void at(PointerEvent::Kind k, float x, float y, uint32_t mods = 0) { app->pointer({k, x, y, 0, 1, mods}); frame(); }
  void press(float x, float y, uint32_t mods = 0) { at(PointerEvent::Move, x, y, mods); at(PointerEvent::Down, x, y, mods); }
  void drag(float x0, float y0, float x1, float y1, uint32_t mods = 0) {
    press(x0, y0, mods);
    for (int i = 1; i <= 6; ++i) at(PointerEvent::Move, x0 + (x1 - x0) * i / 6, y0 + (y1 - y0) * i / 6, mods);
    at(PointerEvent::Up, x1, y1, mods);
  }
  float x(double beat) const { return A->timeline()->winRect().left() + float((beat - A->view().x0) * A->view().ppb); }
  float y(int track, float in = .6f) const { return A->timeline()->winRect().top() + A->rowTop(track) - A->view().y0 + A->rowHeight(track) * in; }
  const song::Clip* clip(const std::string& id) { int t, c; return S->findClip(id, t, c) ? &S->tracks[(size_t)t].clips[(size_t)c] : nullptr; }
  std::string song() const { return fm::json::toText(S->value()); }
  size_t steps() const { return S->history().undoSteps().size(); }
  // the open windows
  ui::View* find(ui::View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe().rfind(t, 0) == 0) return v;
    for (auto& k : v->children()) if (ui::View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  ui::View* layer(const std::string& t) {
    auto ls = app->ui().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (ui::View* f = find(*it, t)) return f;
    return nullptr;
  }
  void hit(float px, float py, int button = 0, uint32_t mods = 0) {
    app->pointer({PointerEvent::Move, px, py, 0, 1, mods});
    app->pointer({PointerEvent::Down, px, py, button, 1, mods});
    app->pointer({PointerEvent::Up, px, py, button, 1, mods});
    settle(.1);
  }
  bool click(const std::string& t, int button = 0) {
    ui::View* v = layer(t);
    if (!v) { check(false, "there is \"" + t + "\" to click"); return false; }
    const SkRect b = v->winRect();
    hit(b.centerX(), b.centerY(), button);
    return true;
  }
};

decks::Image testPicture(int w, int h) {  // every corner another colour, so a wrong turn shows
  decks::Image i;
  i.w = w;
  i.h = h;
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const bool r = x * 2 >= w, b = y * 2 >= h;
      const uint8_t c[4] = {(uint8_t)(!r && !b ? 250 : r && b ? 200 : 10), (uint8_t)(r && !b ? 250 : r && b ? 200 : 10), (uint8_t)(!r && b ? 250 : 10), 255};
      i.rgba.insert(i.rgba.end(), c, c + 4);
    }
  return i;
}

// ============================================================================================ the devices themselves
void testModels() {
  std::set<std::string> ids;
  std::set<uint32_t> numbers;
  std::string twice, outside, over, lost, unfit;
  for (const Model& m : decks::models()) {
    if (!ids.insert(m.id).second) twice += m.id + " ";
    for (uint32_t n : m.ids) if (!numbers.insert(n).second) twice += m.id + "'s number ";
    const SkRect all = SkRect::MakeWH(m.w, m.h);
    for (size_t i = 0; i < m.controls.size(); ++i) {
      const decks::Control& c = m.controls[i];
      if (!all.contains(c.r)) outside += m.id + "/" + c.name + " ";
      if (c.part == Part::Read && c.dial >= (int)m.controls.size()) lost += m.id + " ";
      if (c.part == Part::Read && c.dial >= 0 && m.controls[(size_t)c.dial].part != Part::Dial) lost += m.id + " ";
      for (size_t k = i + 1; k < m.controls.size(); ++k) {
        const decks::Control& d = m.controls[k];
        SkRect both;
        if (both.intersect(c.r.makeInset(1, 1), d.r.makeInset(1, 1)) && !(c.part == Part::Ring && d.part == Part::Dial)) {
          if (c.round && d.round && SkPoint::Distance({c.r.centerX(), c.r.centerY()}, {d.r.centerX(), d.r.centerY()}) >= (c.r.width() + d.r.width()) / 2 - 2) continue;
          over += m.id + "/" + c.name + "+" + d.name + " ";
        }
      }
    }
    if (!decks::makeProto(m)) unfit += m.id + " ";
    const decks::Layout l = decks::starter(m), again = decks::readLayout(m, decks::writeLayout(l));
    if (l.on.empty() || l.pages != again.pages || l.on != again.on) unfit += m.id + "(starter) ";
  }
  std::printf("%zu devices, %zu numbers\n", ids.size(), numbers.size());
  check(twice.empty(), "every device and every number is there once " + twice);
  check(outside.empty(), "no part is outside its device " + outside);
  check(over.empty(), "no two parts lie on each other " + over);
  check(lost.empty(), "every strip tells about a dial that is there " + lost);
  check(unfit.empty(), "every device has a language and a starter set that can be kept " + unfit);
  check(decks::modelOf(0x0fd9, 0x0084) && decks::modelOf(0x0fd9, 0x0084)->id == "sd-plus", "a Stream Deck + is known by its number");
  check(!decks::modelOf(0x046d, 0xc08b), "a mouse is none of these");
  const Model p = decks::typingPad(7);
  check(p.controls.size() == 7 && SkRect::MakeWH(p.w, p.h).contains(p.controls.back().r), "a pad that types has as many keys as were pressed");
}

std::string text(const std::vector<Event>& v) {
  static const char* n[] = {"down", "up", "tap", "turn", "swipe", "ring"};
  std::string s;
  for (const Event& e : v) s += (s.empty() ? "" : " ") + std::string(n[e.what]) + std::to_string(e.control) + (e.value ? (e.value > 0 ? "+" : "") + std::to_string(e.value) : "");
  return s;
}
// what these messages mean on this device, one after the other
std::string says(const std::string& id, const std::vector<std::vector<uint8_t>>& all) {
  const auto p = decks::makeProto(*decks::model(id));
  std::vector<Event> out;
  for (auto& b : all) p->read(b.data(), b.size(), out);
  return text(out);
}
std::vector<uint8_t> bytes(std::initializer_list<int> v, size_t n) {
  std::vector<uint8_t> b(v.begin(), v.end());
  b.resize(n);
  return b;
}
void is(const std::string& got, const std::string& want, const std::string& what) { check(got == want, what + (got == want ? "" : ": \"" + got + "\" instead of \"" + want + "\"")); }

void testLanguages() {
  is(says("sd-original", {bytes({1, 1}, 17), bytes({1}, 17)}), "down4 up4", "first Stream Deck: its rows count from the right");
  is(says("sd-mini", {bytes({1, 0, 1}, 17), bytes({1}, 17)}), "down1 up1", "Stream Deck Mini");
  is(says("sd-mk2", {bytes({1, 0, 15, 0, 0, 0, 1}, 512), bytes({1, 0, 15, 0, 0, 1, 1}, 512), bytes({1, 0, 15, 0, 0, 1}, 512), bytes({1, 0, 15}, 512)}), "down2 down1 up2 up1", "Stream Deck MK.2: two keys at once");
  is(says("sd-plus", {bytes({1, 3, 5, 0, 1, 0, 0xfe, 3}, 512), bytes({1, 3, 5, 0, 0, 1}, 512), bytes({1, 3, 5, 0, 0, 0}, 512)}), "turn9-2 turn10+3 down8 up8", "Stream Deck +: dials turned and pressed");
  is(says("sd-plus", {bytes({1, 2, 14, 0, 1, 0, 0x58, 0x02, 20, 0}, 512), bytes({1, 2, 14, 0, 3, 0, 0x58, 0x02, 20, 0, 0x20, 0, 20, 0}, 512)}), "tap15 swipe-1+1", "Stream Deck +: the strip touched and swiped");
  is(says("sd-neo", {bytes({1, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}, 512)}), "down8", "Stream Deck Neo: its touch point");
  is(says("ld-live", {{0x82, 5, 5, 0, 0, 0x01, 0}, {0x82, 5, 5, 0, 0, 0x01}, {1, 0x82, 5, 5, 1, 0, 0x02, 0xff}, {0x82, 5, 5, 0, 0, 0x07, 0}}), "down12 up12 turn13-1 down24", "Loupedeck Live: messages cut in two come together");
  is(says("ld-live", {{0x82, 9, 9, 0x4d, 0, 0, 0, 160, 0, 100, 1}, {0x82, 9, 9, 0x4d, 0, 0, 0, 170, 0, 100, 1}, {0x82, 9, 9, 0x6d, 0, 0, 0, 170, 0, 100, 1}}), "down5 up5", "Loupedeck Live: a key of its touch screen");
  is(says("ld-live", {{0x82, 9, 9, 0x4d, 0, 0, 1, 0xb8, 0, 10, 1}, {0x82, 9, 9, 0x6d, 0, 0, 1, 0xb8, 0, 12, 1}}), "tap21", "Loupedeck Live: the strip beside the right dials");
  is(says("razer-stream-x", {{0x82, 5, 5, 0, 0, 0x1c, 0}, {0x82, 5, 5, 0, 0, 0x1c, 1}}), "down1 up1", "Razer Stream Controller X");
  is(says("aj-153", {bytes({0, 65, 67, 75, 0, 0, 0x4f, 0x4b, 0, 0, 13, 0}, 513)}), "down0 up0", "Ajazz AKP153: it tells only of the press");
  is(says("aj-153-3", {bytes({65, 67, 75, 0, 0, 0x4f, 0x4b, 0, 0, 10, 1}, 513), bytes({65, 67, 75, 0, 0, 0x4f, 0x4b, 0, 0, 10, 0}, 513)}), "down1 up1", "Ajazz AKP153 rev. 2");
  is(says("mb-n3-3", {bytes({65, 67, 75, 0, 0, 0, 0, 0, 0, 0x51, 0}, 513), bytes({65, 67, 75, 0, 0, 0, 0, 0, 0, 0x33, 1}, 513), bytes({65, 67, 75, 0, 0, 0, 0, 0, 0, 0x33, 0}, 513), bytes({65, 67, 75, 0, 0, 0, 0, 0, 0, 0x30, 1}, 513)}), "turn10+1 down9 up9 down7", "Mirabox N3: dials and plain buttons");
  is(says("mx-keypad", {bytes({0x13, 0xff, 2, 0, 0, 1, 3, 5}, 20), bytes({0x13, 0xff, 2, 0, 0, 1, 5}, 20), bytes({0x11, 0xff, 0x0b, 0, 1, 0xa2}, 20), bytes({0x11, 0xff, 0x0b, 0, 0, 0}, 20)}), "down2 down4 up2 down10 up10", "Logitech MX Creative Keypad");
  is(says("mx-dialpad", {bytes({0x11, 0xff, 0x0d, 0, 1, 2}, 20), bytes({0x11, 0xff, 0x0d, 0, 0, 0xff}, 20), bytes({0x11, 0xff, 0x0a, 0, 0, 0x59}, 20)}), "turn4+2 turn5+1 down2", "Logitech MX Creative Dialpad");
  is(says("cs-xpress", {{0, 0, 10, 0, 0, 0}, {0, 3, 10, 0, 0, 0}, {0, 0, 12, 0, 0x10, 0}, {0, 0, 9, 0, 0, 0}}), "ring5+3 ring5 turn6+2 down0 turn6-3 up0", "Contour ShuttleXpress: wheel, ring and buttons");
  is(says("cs-pro2", {{0, 0, 254, 0, 0, 0}, {0, 0, 1, 0, 0, 0}}), "turn16+3", "Contour ShuttlePRO v2: the wheel goes over its end");
  is(says("tb-elite", {{0x4f, 0xcf}, {0x04}, {0x02, 0x82}, {0x37}, {0xb7}}), "turn13+1 turn12-1 down1 up1 down12 up12", "TourBox Elite");
  is(says("xk-24", {bytes({0, 0, 0, 2}, 33), bytes({0, 0, 0, 0}, 33)}), "down4 up4", "X-keys XK-24");
  is(says("xk-68", {bytes({0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0xfe}, 33)}).substr(0, 4), "turn", "X-keys XK-68: its wheel");
  is(says("gr-powermate", {bytes({0, 1, 0}, 7), bytes({0, 1, 0xff}, 7), bytes({0, 0, 0}, 7)}), "down0 turn0-1 up0", "PowerMate");
}

// what goes out: whole, in pieces of the right length
void testPictures() {
  std::string bad;
  for (const Model& m : decks::models()) {
    const auto p = decks::makeProto(m);
    for (size_t i = 0; i < m.controls.size(); ++i) {
      const decks::Control& c = m.controls[i];
      if (!c.px) continue;
      const decks::Packets v = p->picture((int)i, testPicture(c.px, c.py));
      if (v.empty()) { bad += m.id + "/" + c.name + " "; continue; }
      for (auto& k : v)
        if (p->serial() ? k.bytes.size() < 14 : k.bytes.size() != v[0].bytes.size()) bad += m.id + "(length) ";
    }
  }
  check(bad.empty(), "every screen of every device takes a picture " + bad);
  const decks::Image i = testPicture(6, 4), t = decks::turned(i, {true, true, false});
  check(t.w == 4 && t.h == 6 && t.rgba[2] > 200 && t.rgba[0] < 50, "a picture turned to the right stands on its end, what was at the bottom left is at the top left");
}

// for the comparison with the libraries: the test picture on each device's first and last screen
void dump(const std::string& to) {
  fs::create_directories(to);
  for (const Model& m : decks::models()) {
    const auto p = decks::makeProto(m);
    std::ofstream f(to + "/" + m.id + ".txt");
    auto put = [&](const char* what, int control, const decks::Packets& v) {
      for (auto& k : v) {
        f << what << " " << control << " " << (k.to == decks::Packet::To::Feature ? "F" : "R") << " ";
        char b[3];
        for (uint8_t x : k.bytes) { std::snprintf(b, sizeof b, "%02x", x); f << b; }
        f << "\n";
      }
    };
    put("start", -1, p->start());
    put("bright", -1, p->brightness(70));
    for (size_t i = 0; i < m.controls.size(); ++i) {
      if (m.controls[i].px) put("picture", (int)i, p->picture((int)i, testPicture(m.controls[i].px, m.controls[i].py)));
      else if (m.controls[i].light) put("light", (int)i, p->light((int)i, 0x102030));
    }
    put("shown", -1, p->shown());
    put("stop", -1, p->stop());
  }
}

// ============================================================================================ in the app
int keyOf(Rig& R, const std::string& model, const std::string& action, int page = 0) {
  for (auto& [k, id] : R.app->decks()->layout(*decks::model(model)).on) if (id == action && k.page == page && !k.press) return k.control;
  check(false, model + " has " + action);
  return 0;
}
struct Deck2 {  // speaks as a newer Stream Deck
  std::shared_ptr<Plug> p;
  Rig& R;
  std::set<int> on;
  void send() {
    std::vector<uint8_t> b(512);
    b[0] = 1;
    for (int k : on) b[4 + (size_t)k] = 1;
    p->say(b);
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    R.settle(.06);
  }
  void down(int k) { on.insert(k); send(); }
  void up(int k) { on.erase(k); send(); }
  void tap(int k) { down(k); up(k); }
  void turn(int dial, int by) {
    std::vector<uint8_t> b(512);
    b[0] = 1; b[1] = 3; b[4] = 1; b[5 + (size_t)dial] = (uint8_t)by;
    p->say(b);
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    R.settle(.04);
  }
};
bool pictureTo(const decks::Packet& k, int key) { return k.bytes[0] == 2 && k.bytes[1] == 7 && (key < 0 || k.bytes[2] == key); }

void testApp(Rig& R) {
  R.fresh();
  R.frames = 0;
  R.settle(3);
  const int idle = R.frames;
  R.sys->plug("sd-plus");
  R.settle(1);
  check(R.sys->plugs.count("sd-plus") == 1, "App: a device that is plugged in is opened by itself");
  if (!R.sys->plugs.count("sd-plus")) return;
  check(R.layer("Stream Deck + is connected") || R.find(R.app->ui().root(), "Elgato Stream Deck + is connected") || !R.app->frame().prefs.text("deck.seen").empty(), "App: and told of once");
  R.shot("app-found");
  Deck2 d{R.sys->plugs["sd-plus"], R, {}};
  R.until([&] { return d.p->count([](auto& k) { return k.bytes[1] == 0x0c && k.bytes[10]; }) >= 4; }, 5);
  int all = 0;
  for (int k = 0; k < 8; ++k) all += d.p->count([k](auto& q) { return pictureTo(q, k); }) > 0;
  check(all == 8, "App: all eight keys got their picture");
  check(d.p->count([](auto& q) { return q.to == decks::Packet::To::Feature && q.bytes[1] == 8 && q.bytes[2] == 80; }) == 1, "App: and the brightness");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  d.p->forget();
  R.settle(15);  // the note about it goes
  R.frames = 0;
  R.settle(3);
  check(d.p->count([](auto&) { return true; }) == 0 && R.frames <= idle + 1, "App: nothing is sent and nothing drawn while nothing happens (" + std::to_string(R.frames) + " frames, without a device " + std::to_string(idle) + ")");

  // commands and their state
  d.tap(keyOf(R, "sd-plus", "cmd:transport.loop"));
  const int loop = keyOf(R, "sd-plus", "cmd:transport.loop");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  check(d.p->count([&](auto& q) { return pictureTo(q, loop); }) > 0, "App: Loop on its key switches the loop, and the key lights up");
  check(d.p->count([&](auto& q) { return pictureTo(q, -1) && q.bytes[2] != loop; }) == 0, "App: only the key that changed is sent again");
  d.tap(loop);

  // tools: a tap takes it, held it is lent
  const int sc = keyOf(R, "sd-plus", "tool:scissors");
  d.tap(sc);
  check(R.A->tool == T::Scissors, "App: a tap takes the tool");
  d.tap(sc);
  check(R.A->tool == T::Pointer, "App: another tap puts it down");
  d.down(sc);
  R.settle(.6);
  check(R.A->tool == T::Scissors, "App: a held key has the tool in the hand");
  d.up(sc);
  check(R.A->tool == T::Pointer, "App: and lets it go");

  // dials
  R.A->selectTrack(0);
  R.settle(.1);
  const double v0 = R.S->tracks[0].vol;
  const size_t steps = R.steps();
  for (int i = 0; i < 5; ++i) d.turn(2, -1);
  R.settle(.8);
  check(R.S->tracks[0].vol < v0 - .01 && R.steps() == steps + 1, "App: a dial turns the volume of the selected track, one undo step for the whole turn (" + std::to_string(v0) + " to " + std::to_string(R.S->tracks[0].vol) + ", " + std::to_string(R.steps() - steps) + " steps)");
  const double ppb = R.A->view().ppb;
  d.turn(1, 3);
  R.settle(.5);
  check(R.A->view().ppb > ppb * 1.2, "App: a dial zooms");
  R.A->locate(8);
  d.turn(0, 1);
  check(R.A->cursor() > 8, "App: a dial moves the song position");

  // pages: the last key, and a swipe over the strip
  d.tap(7);
  check(R.app->decks()->devices()[0]->page == 1, "App: the page key goes to the next page");
  d.tap(0);
  check(R.S->tracks[0].mute, "App: there the first key mutes the first track");
  d.tap(0);
  std::vector<uint8_t> swipe = bytes({1, 2, 14, 0, 3, 0, 0x20, 0, 20, 0, 0x58, 0x02, 20, 0}, 512);
  d.p->say(swipe);
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  R.settle(.1);
  check(R.app->decks()->devices()[0]->page == 0, "App: a swipe to the right goes back");

  // own choices
  R.app->decks()->put(*decks::model("sd-plus"), {0, 0, false}, "cmd:edit.undo");
  R.settle(.1);
  const bool was = R.S->tracks[0].vol < v0 - .01;
  for (int i = 0; i < 6 && R.S->tracks[0].vol < v0 - .01; ++i) d.tap(0);
  check(was && R.S->tracks[0].vol > v0 - .01, "App: a key does what it was given: Undo");
  check(R.app->decks()->changed(*decks::model("sd-plus")), "App: and it is kept");
  R.app->decks()->starterAgain(*decks::model("sd-plus"));

  // it is pulled out and comes back
  R.sys->pull("sd-plus");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  R.settle(1);
  check(R.app->decks()->devices().empty(), "App: pulled out it is gone");
  R.sys->plug("sd-plus");
  R.settle(1);
  check(R.app->decks()->devices().size() == 1 && R.app->decks()->devices()[0]->link, "App: plugged in again it works again");

  // its maker's program
  R.sys->pull("sd-plus");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  R.settle(1);
  R.host.program = "Loupedeck";
  R.sys->plug("ld-live");
  R.settle(1);
  check(R.app->decks()->devices().size() == 1 && R.app->decks()->devices()[0]->state == decks::Decks::State::Program && !R.app->decks()->devices()[0]->link, "App: while the maker's program runs the device stays with it");
  R.settle(16);
  R.frames = 0;
  R.settle(3);
  check(R.frames <= idle + 1, "App: and waiting for it draws nothing (" + std::to_string(R.frames) + " frames)");
  R.host.program.clear();
  R.settle(30);
  check(R.app->decks()->devices()[0]->link != nullptr, "App: when that program was quit Fortuan takes over by itself");
  R.until([&] { return R.sys->plugs["ld-live"]->count([](auto& k) { return k.bytes.size() > 14 && k.bytes[1] == 0xff; }) >= 18; }, 8);
  check(R.sys->plugs["ld-live"]->count([](auto& k) { return k.bytes.size() > 14 && k.bytes[1] == 0xff; }) >= 18, "App: a Loupedeck Live gets its twelve keys and six strips");
  R.sys->pull("ld-live");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  R.settle(1);

  // a spring ring goes on by itself while it is turned
  R.sys->plug("cs-xpress");
  R.settle(1);
  auto s = R.sys->plugs["cs-xpress"];
  R.A->locate(8);
  s->say({0, 5, 10, 0, 0, 0});
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  R.settle(1);
  const double at = R.A->cursor();
  s->say({0, 0, 10, 0, 0, 0});
  std::this_thread::sleep_for(std::chrono::milliseconds(30));
  R.settle(.1);
  const double stop = R.A->cursor();
  R.settle(1);
  check(at > 8.5 && same(stop, R.A->cursor()), "App: a spring ring moves on while it is held, and stops when it is let go");
  R.sys->pull("cs-xpress");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  R.settle(1);
  R.app->frame().prefs.set("deck.on", frame::Json(false));
  R.sys->plug("sd-mini");
  R.settle(1);
  check(R.app->decks()->devices().empty(), "App: switched off, no device is touched");
  R.sys->pull("sd-mini");
  R.app->frame().prefs.set("deck.on", frame::Json(true));
  R.settle(1);
}

// ============================================================================================ the page
void testPage(Rig& R) {
  auto& p = R.app->frame().prefs;
  R.app->frame().cmds.run("deck.page");
  R.settle(1);
  ui::View* v = R.layer("Macro device: ");
  check(v != nullptr, "Page: the command opens it");
  if (!v) return;
  R.shot("page-none");
  R.sys->plug("sd-plus");
  R.settle(1.2);
  v = R.layer("Macro device: Elgato Stream Deck +");
  check(v != nullptr, "Page: a device that is plugged in shows there by itself");
  if (!v) return;
  R.shot("page-plus");
  Deck2 d{R.sys->plugs["sd-plus"], R, {}};
  // a key of the real one opens its menu, a pick is on it
  d.tap(5);
  check(R.A->tool == T::Pointer, "Page: a key does not do its job while its choice is made");
  check(R.layer("Tools") != nullptr, "Page: a key of the device opens its menu");
  R.shot("page-menu");
  if (R.click("Editing") && R.click("Paste")) R.settle(.3);
  const Model& plus = *decks::model("sd-plus");
  is(R.app->decks()->layout(plus).at(0, 5), "cmd:edit.paste", "Page: what is picked is on the key");
  d.turn(3, 1);
  check(R.layer("Selected device") != nullptr, "Page: a turned dial opens what it can turn");
  R.shot("page-dial");
  if (R.click("Song") && R.click("Tempo")) R.settle(.3);
  is(R.app->decks()->layout(plus).at(0, 11), "turn:tempo", "Page: and turns that");
  // dragging
  ui::View* tray = R.layer("Things to drag");
  v = R.layer("Macro device: ");
  const SkRect chip = frame::deckChipRect(tray, "tool:eraser"), key = frame::deckControlRect(v, 1);
  R.drag(chip.centerX(), chip.centerY(), key.centerX(), key.centerY());
  R.settle(.3);
  is(R.app->decks()->layout(plus).at(0, 1), "tool:eraser", "Page: a tool is dragged onto a key");
  const SkRect k2 = frame::deckControlRect(v, 2);
  const std::string two = R.app->decks()->layout(plus).at(0, 2);
  R.drag(key.centerX(), key.centerY(), k2.centerX(), k2.centerY());
  R.settle(.3);
  check(R.app->decks()->layout(plus).at(0, 2) == "tool:eraser" && R.app->decks()->layout(plus).at(0, 1) == two, "Page: two keys change places");
  R.drag(k2.centerX(), k2.centerY(), v->winRect().left() + 3, v->winRect().bottom() - 3);
  R.settle(.3);
  is(R.app->decks()->layout(plus).at(0, 2), "", "Page: dropped beside the device it is gone");
  R.shot("page-changed");
  R.click("+");
  R.settle(.3);
  check(R.app->decks()->layout(plus).pages == 4 && R.app->decks()->devices()[0]->page == 3 && R.app->decks()->layout(plus).at(3, 7) == "page:+", "Page: another page of keys, with the key that leaves it");
  R.click("Remove this page");
  R.settle(.3);
  check(R.app->decks()->layout(plus).pages == 3, "Page: and it goes again");
  R.click("Back to the starter set");
  R.settle(.3);
  check(!R.app->decks()->changed(plus), "Page: back to the starter set");
  d.p->forget();

  // the looks of all of them
  for (const char* id : {"sd-mk2", "sd-xl", "sd-mini", "sd-plus-xl", "sd-neo", "sd-pedal", "sd-studio", "ld-live", "ld-live-s", "ld-ct", "razer-stream-x", "aj-153", "mb-n3", "mx-keypad", "mx-dialpad", "cs-pro2", "cs-xpress", "tb-elite", "xk-24", "xk-68", "xk-12", "xk-3", "gr-powermate"}) {
    p.set("deck.show", frame::Json(std::string(id)));
    R.settle(.3);
    R.app->pointer({PointerEvent::Move, 5, 5, 0, 1, 0});
    R.settle(.1);
    R.shot(std::string("look-") + id);
  }
  R.click("⋯");
  R.settle(.4);
  R.shot("list");
  R.tap(Key::Escape);
  R.settle(.2);
  p.set("deck.show", frame::Json(std::string()));  // the list opens at the device that is shown
  R.settle(.3);
  R.click("⋯");
  R.settle(.4);
  check(R.layer("Your macro device") != nullptr, "Page: every device is behind the ⋯, and the finder");
  R.app->text({"find it"});
  R.settle(.1);
  R.tap(Key::Enter);
  R.settle(.4);
  v = R.layer("Macro device: ");
  R.at(PointerEvent::Move, v->winRect().centerX(), v->winRect().centerY());
  for (Key k : {Key::F9, Key::F10, Key::F12, Key::F9}) R.tap(k, kShift | kAlt);
  R.settle(.3);
  R.shot("finder");
  R.click("That's all of them");
  R.settle(.4);
  is(p.text("deck.show"), "pad", "Page: the pad that types is found by pressing its keys");
  check(frame::readPad(p.text("deck.pad")).size() == 3, "Page: each key counts once");
  v = R.layer("Macro device: ");
  R.at(PointerEvent::Move, v->winRect().centerX(), v->winRect().top() + 3);
  R.tap(Key::F10, kShift | kAlt);
  R.settle(.3);
  if (R.click("Tools") && R.click("Scissors")) R.settle(.3);
  const frame::CommandDef* c = R.app->frame().cmds.keyed("arrange", Key::F10, kShift | kAlt);
  if (!c) c = R.app->frame().cmds.keyed("", Key::F10, kShift | kAlt);
  is(c ? c->id : "", "tool.scissors", "Page: its key takes the tool");
  R.shot("pad");
  p.set("deck.show", frame::Json(std::string()));
  p.set("look.theme", frame::Json(std::string("light")));
  R.settle(.6);
  R.shot("page-light");
  R.sys->pull("sd-plus");
  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  R.settle(1);
  check(R.layer("Macro device: ") != nullptr, "Page: it stands when the device is pulled out");
}
}  // namespace

int main(int argc, char** argv) {
  gOut = "decks-out";
  std::string to;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") gOut = argv[i + 1];
    if (std::string(argv[i]) == "--dump") to = argv[i + 1];
  }
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  if (!to.empty()) { dump(to); return 0; }
  fs::remove_all(gOut);
  fs::create_directories(gOut);
  gOut = fs::absolute(gOut).string();
  decks::Decks::clock = [] { return gClock; };
  testModels();
  testLanguages();
  testPictures();
  {
    Rig R(gOut + "/app");
    testApp(R);
    testPage(R);
  }
  std::printf("%s\n", gFails ? "FAILED" : "PASS");
  return gFails ? 1 : 0;
}
