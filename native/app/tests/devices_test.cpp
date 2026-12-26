// Fortuan Native (task NUI stage 9): headless checks of the device panels, pictures and the browser drawer.
//   fortuan_native_devices_test --out DIR [--ids docs/ids-devices.txt]
// Exit code 0 = every check passed. DIR gets one PNG per device panel (devices/fx-<type>.png, inst-<type>.png), two
// contact sheets, the browser in both modes and a chain.
#include <algorithm>
#include <chrono>
#include <functional>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "cast_sample.h"
#include "core/text.h"
#include "core/ui/type_value.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "devices/add_sketch.h"
#include "devices/browser.h"
#include "devices/design.h"
#include "devices/emblems.h"
#include "devices/fx_cards.h"
#include "devices/gauge.h"
#include "devices/heard.h"
#include "devices/inst_pics.h"
#include "devices/dock.h"
#include "devices/quick_add.h"
#include "devices/mods.h"
#include "devices/song_link.h"
#include "json.h"
#include "devices/catalog.h"
#include "devices/panel.h"
#include "devices/track_pick.h"
#include "devices/vol_shape.h"
#include "mixer/mixer.h"
#include "scene.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "include/utils/SkPaintFilterCanvas.h"
#include "platform/fontmgr.h"
#include "yoga/Yoga.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::dev;
using fn::ui::View;
void sketchChecks(const std::string& out);

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  if (!ok || std::getenv("FN_VERBOSE")) std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

// What the engine tells of an effect while a loud sound passes it, `t` seconds in, and (quiet) while none does: the numbers of
// Processor::drRead in native/engine/core. Empty: this effect tells nothing that its picture shows.
std::vector<float> madeReport(const std::string& type, double t, bool quiet = false) {
  const float w = .5f + .5f * (float)std::sin(t * 9), lin = quiet ? 0 : .3f + .5f * w, cut = quiet ? 0 : -3 - 9 * w;
  if (type == "comp") return {cut, lin};
  if (type == "limit") return {lin * 2, std::min(lin * 2, .98f), quiet ? 1 : 1 - .5f * w};
  if (type == "gate") return {quiet ? -120 : -30 + 26 * w, quiet ? 0 : w, quiet || w < .5f ? 0.f : 1.f};
  if (type == "glue") return {cut / 3, lin, lin * .8f};
  if (type == "deess") return {cut, quiet ? -120 : -40 + 30 * w};
  if (type == "mband" || type == "ott") return {cut, -cut / 2, cut / 3, lin, lin * .7f, lin * .4f};
  if (type == "clip") return {cut / 2, lin * 1.6f, std::min(lin * 1.6f, .9f)};
  if (type == "drive") return {lin * 45, 1, lin * 45};  // into the curve: the Drive raises it first
  if (type == "sat") return {lin * 45, 1, lin * 45, lin * 9, lin * .6f};
  if (type == "side") return {quiet ? 1 : .2f + .7f * w};
  if (type == "reson") return {cut, cut / 4};
  if (type == "pcorr") return {quiet ? 0 : 220 * std::pow(2.f, (.6f * w - .3f) / 12), 57, std::pow(2.f, (.3f - .6f * w) / 12)};
  if (type == "dbus") return {lin, lin, lin * w, w * 3, 0, cut / 3};
  if (type == "vocoder") {
    std::vector<float> r(16);
    for (size_t i = 0; i < r.size(); ++i) r[i] = quiet ? 0 : .02f + .2f * std::fabs((float)std::sin(t * 7 + (double)i));
    return r;
  }
  if (type == "rmat" || type == "fila" || type == "latt") {  // the modes in dB; the wire's shape and its level; 7 x 7 points of the surface
    std::vector<float> r(64, type == "rmat" ? -200.f : 0.f);
    if (type == "rmat") for (int i = 0; i < 48 && !quiet; ++i) r[16 + i] = -4 * w - 2.f * i;
    if (type == "fila") { r[14] = quiet ? -200 : -12; for (int i = 0; i < 38; ++i) (i < 6 ? r[8 + i] : r[10 + i]) = i < 6 ? (quiet ? -200 : -20) : lin * (float)std::sin((i - 6) * .1); }
    if (type == "latt") { r[57] = lin; for (int i = 0; i < 49; ++i) r[8 + i] = lin * (float)std::sin(i * .8); }
    return r;
  }
  for (const char* adds : {"delay", "tdelay", "etape", "bdelay", "blur", "clouds", "reverb", "hall", "conv"}) if (type == adds) return {lin / 3, lin};  // what it adds, what goes in
  if (type == "prism") {  // 32 delays in ms, the level before and after in dB
    std::vector<float> r(34, quiet ? -120.f : -8 - 12 * w);
    for (size_t i = 0; i < 32; ++i) r[i] = 1.5f * (float)i * w;
    return r;
  }
  if (type == "ncan") {  // a phrase of 8 beats, four heads, 12 notes
    std::vector<float> r{8, -1, -1, -1, -1, 12, 0};
    for (int i = 0; i < 4 && !quiet; ++i) r[(size_t)i + 1] = (float)std::fmod(t * (.1 + .07 * i), 1);
    for (int i = 0; i < 12; ++i) { r.push_back(i * .625f); r.push_back((float)((48 + i * 3) * 1024 + 16)); }
    return r;
  }
  if (type == "colny") {  // a column, a generation, twelve rows alive, twelve born
    std::vector<float> r{quiet ? -1.f : (float)((int)(t * 8) % 16), 3};
    for (int i = 0; i < 24; ++i) r.push_back((float)((i * 2654435 >> 3) & (i < 12 ? 0xFFFF : 0x1111)));
    return r;
  }
  if (type == "nhab") { std::vector<float> r{quiet ? -1.f : (float)((int)(t * 8) % 8), 8}; for (int i = 0; i < 8; ++i) r.push_back((float)(i == 3 ? 2000 : 200 + (i * 5 % 11) - 5 + 1000 * i)); return r; }
  if (type == "nmet") { std::vector<float> r{quiet ? 0.f : 4.f}; for (int i = 0; i < 4; ++i) for (float x : {(float)i, (float)i + 1, (float)std::fmod(t + i * .3, 1), (float)(i % 3)}) r.push_back(x); return r; }
  if (type == "nffl") { std::vector<float> r{quiet ? 0.f : 16.f, w}; for (int i = 0; i < 16; ++i) r.push_back((float)std::fmod(t * (1 + i * .05), 1)); return r; }
  if (type == "nans") { std::vector<float> r{4, quiet ? -1.f : (float)std::fmod(t, 2), 6, 7, 0}; for (int i = 0; i < 13; ++i) { r.push_back((i < 6 ? i : i - 6) * .5f); r.push_back((float)((55 + i * 2) * 1024 + 12)); } return r; }
  if (type == "tide") {  // in and out in dB, the water's time, the boat, 8 stones, 28 levels in dB, how many bands
    std::vector<float> r(57, 0.f);
    r[0] = r[1] = quiet ? -120.f : -8 - 12 * w;
    r[2] = (float)(t * .25 - std::floor(t * .25)); r[3] = w;
    if (!quiet) { r[4] = .3f; r[5] = w; r[6] = .8f; }
    for (size_t i = 28; i < 56; ++i) r[i] = quiet ? -120.f : -20 - 30 * w;
    r[56] = 16;
    return r;
  }
  if (type == "tstop") return {quiet ? 0.f : 1.f, w * w};
  if (type == "bhole") {  // 24 levels in dB, 24 times how far fallen, then the flash, the loop in orbit, the radiation, the hits
    std::vector<float> r(56, 0.f);
    for (size_t i = 0; i < 24; ++i) { r[i] = quiet ? -120.f : -6 - 40 * w; r[24 + i] = 1 - w * (float)i / 24; }
    r[48] = 1 - w; r[50] = w; r[51] = r[52] = quiet ? -120.f : -20; r[55] = std::floor((float)t);
    return r;
  }
  if (type == "pcard") return {(float)std::fmod(t * 4, 16.), (float)((int)(t * 3) % 4 == 1 ? 8 : (int)(t * 3) % 4 == 2 ? 65 : 0), 1.5f, -1.f, quiet ? 0.f : .3f * w, quiet ? 0.f : .3f};  // the place on the card, its holes, how far back, the speed, two levels
  if (type == "bsig") {  // bar, beat, kbit/s, silent bands, a gap, a jump's turn, the station, the level; then 32 bands; the crusher, its clock, its bits, a wrong bit
    std::vector<float> r(45, 1.f);
    r[0] = 3; r[1] = (float)std::fmod(t * 2, 4.); r[2] = 16; r[3] = .4f; r[4] = std::fmod(t, .5) < .2; r[5] = std::fmod(t, 1.) > .6 ? 2.f : 0.f; r[6] = w; r[7] = quiet ? 0.f : .3f;
    for (size_t i = 0; i < 32; ++i) r[8 + i] = (i * 7 + (size_t)(t * 20)) % 5 > 1;
    r[40] = w; r[41] = 6; r[42] = 2; r[43] = -1; r[44] = 0x6c8c;
    return r;
  }
  if (type == "colib") {  // 32 flowers, the sixteenth the song is at, then a flower, a speed and a level for each of four birds
    std::vector<float> r(45, 0.f);
    for (size_t i = 0; i < 32; ++i) r[i] = quiet ? 0.f : .05f + .3f * std::fabs((float)std::sin((double)i));
    r[32] = (float)((int)(t * 8) % 32);
    for (size_t k = 0; k < 4; ++k) { r[33 + 3 * k] = quiet ? -1.f : (float)((int)(t * 2 + 9. * (double)k) % 32); r[34 + 3 * k] = k == 1 ? 2.f : k == 2 ? .5f : 1.f; r[35 + 3 * k] = quiet ? 0.f : .2f * w; }
    return r;
  }
  // ---- G3 spectrum
  if (type == "tala") {  // where the sound is, how loud, what comes out, hits, six tiles with their gains, the cells with tiles
    std::vector<float> r(22, 0.f);
    r[0] = w; r[1] = quiet ? 0 : .3f + .5f * w; r[2] = lin / 2;
    for (int i = 0; i < 6; ++i) { r[4 + 2 * (size_t)i] = quiet || i > 3 ? -1.f : (float)((int)(t * 9) * 31 + i * 23) - 140 * (float)(((int)(t * 9) * 31 + i * 23) / 140); r[5 + 2 * (size_t)i] = i > 3 ? 0 : 1.f / (float)(i + 1); }
    for (size_t i = 16; i < 22; ++i) r[i] = (float)0xfff7ff;
    return r;
  }
  if (type == "chim") {  // three animals of 16 bands in dB below their loudest, their levels, what comes out
    std::vector<float> r(52, 0.f);
    for (size_t s = 0; s < 3; ++s) { for (size_t i = 0; i < 16; ++i) r[s * 16 + i] = quiet ? -60.f : -21 - 20 * (float)std::sin(t * 5 + (double)(i * (s + 2)) * .7); r[48 + s] = quiet ? -100.f : -18 - 20 * w; }
    r[51] = lin / 2;
    return r;
  }
  if (type == "dune") {  // 48 bands in dB, what comes out, how many grains sound and how many trail
    std::vector<float> r(51, 0.f);
    for (size_t i = 0; i < 48; ++i) r[i] = quiet ? -100.f : -24 - 30 * std::fabs((float)std::sin(t * 4 + (double)i * .45));
    r[48] = lin / 2;
    return r;
  }
  // ---- end G3
  if (type == "abac") {  // eight rods in dB, then which of them are up
    std::vector<float> r(16, 1.f);
    for (size_t i = 0; i < 8; ++i) r[i] = quiet ? -100.f : -10 - 30 * std::fabs((float)std::sin(t * 7 + (double)i));
    return r;
  }
  if (type == "ceiba") {  // how loud each branch rings, below 0: it is not there; then what goes in
    std::vector<float> r(64, 0.f);
    for (size_t i = 0; i < 63; ++i) r[i] = quiet ? 0 : (i % 9 == 8 ? -1.f : 1.f) * lin * std::fabs((float)std::sin(t * 5 + (double)i));
    r[63] = lin;
    return r;
  }
  if (type == "filter2") {  // Ring in key: its 32 notes, then how loud each one sounds
    std::vector<float> r(64, 0.f);
    for (size_t i = 0; i < 32; ++i) { r[i] = 57 + (float)i * 1.4f; r[32 + i] = lin * .5f * std::fabs((float)std::sin(t * 5 + (double)i)); }
    return r;
  }
  if (type == "serp") {  // what goes in, the lap, how much Hold takes, the loop, played; then once round the loop
    std::vector<float> r(53, 0.f);
    r[0] = r[3] = lin; r[1] = 180; r[2] = quiet ? 0.f : .3f; r[4] = 1;
    for (size_t i = 0; i < 48; ++i) r[5 + i] = quiet ? 0 : lin * std::fabs((float)std::sin(t * 6 - (double)i * .3)) * (1 - (float)i / 70);
    return r;
  }
  if (type == "obsid") return {quiet ? 0 : lin, (float)std::floor(t * 3), .8f, 5, quiet ? 0 : lin * .3f, quiet ? 0.f : .6f};  // what goes in, hits so far, the last one, its pieces, the glass, how much is taken away
  if (type == "thrt") return {quiet ? 0.f : .2f * (1 - w), w, 1 - w, .5f, 0, 0, 0, 17, 0, 1, 0};  // how loud, then the mouth: tongue, lips, tip, nose, squeeze, size
  if (type == "kstone" || type == "snps") {
    std::vector<float> r(64, 0.f);
    const bool room = type == "kstone";
    r[1] = room ? lin : 1;
    for (size_t i = 4; i < 64 && room; ++i) r[i] = lin * (i % 3 ? .02f : .3f);
    r[7] = !room ? !quiet : r[7];
    return r;
  }
  return {};
}

struct TestHost : Host {
  std::string clip;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  int frames = 0;  // how often a frame was asked for
  void requestFrame() override { ++frames; }
  void setClipboardText(const std::string& s) override { clip = s; }
  std::string clipboardText() override { return clip; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return "/tmp"; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};

struct Rig {
  TestHost host;
  TextKit text{host.fm};
  ui::Window win{host, text};
  sk_sp<SkSurface> surf;
  int W, H;
  double now = 0;
  View* root;
  Rig(int w, int h) : W(w), H(h) {
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
    auto r = std::make_unique<View>();
    r->padding(10).alignItems(0);
    root = r.get();
    win.setRoot(std::move(r));
    if (const char* t = std::getenv("FN_TEST_THEME")) win.setTheme(t);  // pictures of every part in another theme
  }
  void frame(bool full = false) {
    now += 1 / 60.0;
    win.draw(surf->getCanvas(), W, H, 1, now, full);
  }
  void settle(int n = 6) { for (int i = 0; i < n; ++i) frame(); }
  void png(const std::string& path, SkIRect crop = SkIRect::MakeEmpty()) {
    frame(true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    if (!crop.isEmpty()) {
      crop.intersect(SkIRect::MakeWH(W, H));
      pm.extractSubset(&pm, crop);
    }
    fs::create_directories(fs::path(path).parent_path());
    SkFILEWStream f(path.c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  void click(SkPoint p, int clicks = 1, uint32_t mods = 0) {
    PointerEvent e;
    e.mods = mods;
    e.x = p.x(); e.y = p.y(); e.clicks = clicks;
    e.kind = PointerEvent::Move; win.pointer(e);
    e.kind = PointerEvent::Down; win.pointer(e);
    e.kind = PointerEvent::Up; win.pointer(e);
    frame();
  }
  void drag(SkPoint a, SkPoint b) {
    PointerEvent e;
    e.x = a.x(); e.y = a.y();
    e.kind = PointerEvent::Move; win.pointer(e);
    e.kind = PointerEvent::Down; win.pointer(e);
    for (int i = 1; i <= 8; ++i) {
      e.kind = PointerEvent::Move;
      e.x = a.x() + (b.x() - a.x()) * i / 8; e.y = a.y() + (b.y() - a.y()) * i / 8;
      win.pointer(e);
      frame();
    }
    e.kind = PointerEvent::Up; win.pointer(e);
    frame();
  }
};

SkPoint mid(View* v) { SkRect r = v->winRect(); return {r.centerX(), r.centerY()}; }

// every view inside the panel's area (nothing spills out of the device)
bool inside(View* v, const SkRect& box, std::string& bad) {
  for (auto& k : v->children()) {
    if (k->hidden()) continue;
    SkRect r = k->winRect();
    if (r.width() > 0 && (r.right() > box.right() + 1.5f || r.bottom() > box.bottom() + 1.5f)) {
      bad = k->describe().empty() ? "a child" : k->describe();
      return false;
    }
    if (!inside(k.get(), box, bad)) return false;
  }
  return true;
}
}  // namespace

// the instruments' own pictures: every grab point is found by the mouse, lights up, and a drag moves its values
static SkPoint center(const SkRect& r) { return {r.centerX(), r.centerY()}; }
// every preset of an instrument reaches the song exactly as the old app wrote it, over whatever was there before
void instPresets() {
  const Catalog& cat = Catalog::get();
  int n = 0, with = 0, bad = 0;
  std::string first;
  auto holds = [&](const fm::Value& song, const fm::Value& want, const std::string& who) {
    const fm::ObjRep* r = want.obj();
    for (uint32_t i = 0; r && i < r->size(); ++i) {
      const std::string& k = fm::keyText(r->keyAt(i));
      if (k == "preset") continue;
      // an on / off box is a yes / no in the song; old presets wrote some as 1 / 0
      const fm::Value a = song.get(k), b = r->valAt(i);
      if (a.isBool() && b.isNum() && a.boolean() == (b.num() != 0)) continue;
      if (fm::json::toText(a) != fm::json::toText(b)) {
        ++bad;
        if (first.empty()) first = who + "." + k + ": " + fm::json::toText(song.get(k)) + " for " + fm::json::toText(r->valAt(i));
      }
    }
  };
  for (auto& d : cat.instruments()) {
    if (!d.start.isObj()) continue;
    ++with;
    check(!d.presets.empty(), d.type + ": has presets");
    fm::Value song = newInst(d);
    holds(song, d.start, d.type + " new");
    for (auto& p : d.presets) {
      ++n;
      auto list = devicesOfTrack(fm::objWith(fm::ObjBuilder().build(), fm::key("inst"), song));
      if (list.size() != 1) { ++bad; continue; }
      list[0].apply(d, p);
      song = instValue(song, list[0]);
      holds(song, p.full, d.type + "/" + p.id);
      auto back = devicesOfTrack(fm::objWith(fm::ObjBuilder().build(), fm::key("inst"), song));
      if (back.size() != 1 || !back[0].same(list[0]) || back[0].preset != p.id) { ++bad; if (first.empty()) first = d.type + "/" + p.id + " reopened"; }
    }
  }
  check(with == 50 && n == 2121, "instrument presets: 2121 in 50 instruments");
  check(bad == 0, "instrument presets reach the song unchanged: " + first);
  // two names in one effect's list never stand for the same settings (the Clipper had lost fifteen presets' values that way)
  {
    const std::set<std::string> fine = {"loud: Podcast: -16",      // Apple Music's level too
                                        "cortex: Proxima beam", "snps: Proxima voice"};  // what a new one starts with
    std::string same;
    int twins = 0;
    for (auto& d : cat.effects()) {
      std::map<std::string, std::string> seen;
      for (auto& q : d.presets) {
        std::string t;
        char b[96];
        for (auto& [k, v] : q.num) { std::snprintf(b, sizeof b, "%s=%.6g;", k.c_str(), v); t += b; }
        for (auto& [k, v] : q.text) t += k + "=" + v + ";";
        for (auto& [k, v] : q.lists) t += k + "=" + fm::json::toText(v) + ";";
        for (auto& x : q.bands) { std::snprintf(b, sizeof b, "%s %.6g %.6g %.6g %d %s %d %.6g %.6g;", x.t.c_str(), x.f, x.q, x.g, x.sl, x.pl.c_str(), (int)x.dyn, x.dr, x.th); t += b; }
        for (auto& x : q.steps) { std::snprintf(b, sizeof b, "%.6g %d;", x.v, x.tr); t += b; }
        const std::string tag = d.type + ": " + q.name;
        if (q.twin >= 0) {
          ++twins;
          if (d.presets[(size_t)q.twin].name != q.name || d.presets[(size_t)q.twin].twin >= 0 || q.twin >= (int)(&q - d.presets.data())) same += " (wrong twin) " + tag;
          continue;
        }
        if (auto it = seen.find(t); it != seen.end()) { if (!fine.count(tag)) same += " " + tag + " = " + it->second + ","; }
        else seen[t] = q.name;
      }
    }
    check(same.empty(), "every effect preset in a list sounds different from the others of its effect:" + same);
    check(twins >= 12, "presets that stand twice are shown once, their ids still load (" + std::to_string(twins) + ")");
  }
  std::printf("     %d presets in %d instruments, %d differences\n", n, with, bad);
}

// The settings that nine instruments played and the app never showed (tools/native-lab/inst_controls_more.py; every
// engine's list is held against the catalog by native/instruments/tests/panel_check.cpp): they reach the song as the
// engine wants them, the picture follows, and what does nothing now is known (drawn pale)
static void instSettings() {
  const Catalog& cat = Catalog::get();
  auto of = [&](const char* t) -> const DeviceDef& { return *cat.find(t, true); };
  // a choice whose values are numbers goes to the song as a number, also when the song had none (an older Fractal)
  DeviceState f = DeviceState::fresh(of("fm6"), "f");
  f.nums.clear();
  f.s["alg"] = "3";
  DeviceState c = DeviceState::fresh(of("crk"), "c");
  c.nums.clear();
  c.s["oc"] = "-1";
  c.s["wv"] = "sq";
  c.s["rtg"] = "1";
  const fm::Value fv = instValue(fm::Value(), f), cv = instValue(fm::Value(), c);
  check(fv.get("alg").isNum() && fv.get("alg").num() == 3 && cv.get("oc").isNum() && cv.get("oc").num() == -1 && cv.get("wv").str() == "sq" && cv.get("rtg").isBool() && cv.get("rtg").boolean(),
        "FM6's Algorithm and the Fractal's Octave are numbers in the song, Sound is a word, Restart is on or off");
  {  // Carousel: every place that has a note can be pulled, at every size of the picture; all the way down it is empty and can be pulled up again
    const DeviceDef& cd = of("carou");
    const InstPic* wheel = instPic("carou");
    bool inside = wheel && wheel->handles && wheel->move, named = true;
    for (size_t i = 0; inside && i < cd.presets.size(); ++i)
      for (float height : {150.f, 202.f, 320.f}) {
        DeviceState w = DeviceState::fresh(cd, "wheel");
        w.apply(cd, cd.presets[i]);
        const SkSize z = SkSize::Make(wheel->width, height);
        std::vector<PicHandle> h;
        wheel->handles(cd, w, z, PicUi(), h);
        const size_t want = 2 + (w.s["fill"] == "keys" ? 3 : (size_t)std::lround(w.v.count("strs") ? w.v["strs"] : 8));
        named = named && h.size() == want;
        for (auto& q : h) inside = inside && q.x > 6 && q.x < z.width() - 6 && q.y > 6 && q.y < z.height() - 6;
      }
    check(inside && named, "Carousel: every place, the pins and the turning can be taken hold of in every preset");
    DeviceState w = DeviceState::fresh(cd, "wheel");
    const SkSize z = SkSize::Make(wheel->width, 202);
    auto grab = [&](const char* id) { std::vector<PicHandle> h; wheel->handles(cd, w, z, PicUi(), h); for (auto& q : h) if (q.id == id) return q; return PicHandle(); };
    PicHandle p3 = grab("s3");
    p3.set(w, {p3.x, p3.y - 12}, {0, -12});
    const double up = w.v["s3"];
    const float higher = grab("s3").y;
    grab("s3").set(w, {0, 0}, {0, 400});
    const bool empty = w.v["s3"] == -13 && grab("s3").tag == "Place 3: empty";
    grab("s3").set(w, {0, 0}, {0, -400});
    check(up > 0 && std::fabs(higher - (p3.y - 12)) < 3 && empty && w.v["s3"] == 12, "Carousel: a string follows the hand, all the way down its place is empty");
    w.s["step"] = "1/8";
    PicHandle beat = grab("turn");
    beat.set(w, {0, 0}, {28, 0});
    const bool noted = beat.keys == std::vector<std::string>{"c:step"} && w.s["step"] == "1/16" && w.v["turn"] == DeviceState::fresh(cd, "w").v["turn"] && grab("turn").x > beat.x + 10 && vshape::idle("carou", w, "turn");
    w.s["step"] = "off";
    check(noted && !vshape::idle("carou", w, "turn"), "Carousel: with One step the drum goes from note to note and Turn has nothing to say");
    const float slow = grab("turn").x;
    w.v["turn"] = 40;
    check(grab("turn").x > slow + 60 && grab("turn").tag.find("bows") != std::string::npos && vshape::idle("carou", w, "r3") && !vshape::idle("carou", w, "r2") && vshape::idle("carou", w, "s9") && !vshape::idle("carou", w, "space"),
          "Carousel: turned fast it bows; pins and places that are not there have no dials to turn");
  }
  // the picture shows the chosen algorithm
  auto points = [&](const char* alg) {
    f.s["alg"] = alg;
    std::vector<PicHandle> h;
    instPic("fm6")->handles(of("fm6"), f, SkSize::Make(instPic("fm6")->width, 200), PicUi(), h);
    std::string at;
    for (auto& q : h) at += std::to_string((int)q.x) + "," + std::to_string((int)q.y) + " ";
    return at;
  };
  std::set<std::string> looks;
  for (const char* n : {"0", "1", "2", "3", "4", "5", "6", "7"}) looks.insert(points(n));
  check(looks.size() == 8, "FM6: each of the eight algorithms has its own picture (" + std::to_string(looks.size()) + ")");
  // the two switches that had a name no engine reads
  check(of("kick").choice("ctype") && !of("kick").choice("kclk") && of("crk").choice("kf") && of("crk").choice("kf")->opts.size() == 3, "Kick: Click type, Fractal: Pulse tuning, by the names the engines read");
  // what does nothing now
  auto rests = [&](const char* t, const char* k, std::initializer_list<std::pair<const char*, double>> v, std::initializer_list<std::pair<const char*, const char*>> s = {}) {
    DeviceState x = DeviceState::fresh(of(t), "x");
    for (auto& [n, y] : v) x.v[n] = y;
    for (auto& [n, y] : s) x.s[n] = y;
    return vshape::idle(t, x, k);
  };
  check(rests("fm6", "r3", {{"l3", 0}}) && !rests("fm6", "r3", {{"l3", 20}}) && rests("fm6", "t3", {{"l3", 0}}) && !rests("fm6", "l3", {{"l3", 0}}) && rests("fm6", "ei", {}, {{"alg", "5"}}) &&
            !rests("fm6", "ei", {}, {{"alg", "0"}}) && rests("fm6", "wd", {}, {{"alg", "0"}}) && !rests("fm6", "wd", {}, {{"alg", "1"}}) && rests("fm6", "dec", {{"sus", 1}}) && !rests("fm6", "dec", {{"sus", .5}}),
        "FM6: an operator without level, Env > Mod in the organ, Width with one voice out, Decay under a full Sustain do nothing");
  check(rests("crk", "l4", {{"ns", 3}}) && !rests("crk", "l3", {{"ns", 3}}) && !rests("crk", "l8", {{"ns", 8}}) && rests("crk", "seed", {{"rl", 0}, {"rt", 0}}) && !rests("crk", "seed", {{"rl", 10}, {"rt", 0}}) &&
            rests("crk", "spd", {}, {{"kf", "p"}}) && !rests("crk", "spd", {}, {{"kf", "off"}}) && rests("crk", "det", {}, {{"wv", "saw"}}) && !rests("crk", "det", {}, {{"wv", "2saw"}}),
        "Fractal: steps past the last one, Seed without chance, Speed while the note sets the pulses, Detune with one saw");
  check(rests("sbass", "wv", {{"shp", 0}}) && !rests("sbass", "wv", {{"shp", 30}}) && rests("sbass", "pt", {{"pa", 0}}) && !rests("sbass", "pt", {{"pa", 12}}) && rests("sbass", "gl", {}, {{"gm", "o"}}) &&
            !rests("sbass", "gl", {}, {{"gm", "a"}}) && rests("plant", "det", {{"uni", 1}}) && !rests("plant", "det", {{"uni", 5}}) && rests("plant", "ratio", {{"fm", 0}}) && !rests("plant", "ratio", {{"fm", 10}}) &&
            rests("growl", "rate", {}, {{"lsh", "rise"}}) && !rests("growl", "rate", {}, {{"lsh", "sine"}}) && rests("sampler", "d", {{"s", 1}}) && !rests("sampler", "d", {{"s", .5}}),
        "Sub, Plant, Growl, Sampler: the same");
  // Filament, Resonant Matter, Lattice: as an instrument an exciter plays them, as an effect the track's sound does
  auto asFx = [&](const char* t, const char* k, std::initializer_list<std::pair<const char*, const char*>> s = {}) {
    DeviceState x = DeviceState::fresh(*cat.fx(t), "x");
    for (auto& [n, y] : s) x.s[n] = y;
    return vshape::idle(t, x, k);
  };
  check(rests("rmat", "hard", {}, {{"exc", "Bow"}}) && !rests("rmat", "hard", {}, {{"exc", "Pluck"}}) && rests("rmat", "bspd", {}, {{"exc", "Mallet"}}) && !rests("rmat", "bspd", {}, {{"exc", "Bow"}}) &&
            rests("rmat", "free3", {}, {{"shape", "Bar"}}) && !rests("rmat", "free3", {}, {{"shape", "Free"}}) && rests("rmat", "knote", {}) && !rests("rmat", "voices", {}) &&
            rests("fila", "stiff", {}, {{"body", "String"}}) && !rests("fila", "stiff", {}, {{"body", "Stiff string"}}) && rests("fila", "strike", {}, {{"body", "Tube (jet)"}}) && !rests("fila", "hard", {}, {{"body", "Tube (jet)"}, {"exc", "Bow"}}) &&
            rests("latt", "gap", {{"rattle", 0}}) && !rests("latt", "gap", {{"rattle", 40}}),
        "Resonant Matter, Filament, Lattice: the dials of another exciter, body or rattle do nothing");
  check(asFx("rmat", "voices") && asFx("rmat", "exc") && asFx("rmat", "hard") && !asFx("rmat", "mix") && !asFx("rmat", "strike") && !asFx("rmat", "knote") && asFx("rmat", "ksrcT") && asFx("rmat", "glide") &&
            !asFx("rmat", "knote", {{"ksrc", "Song key"}}) && asFx("rmat", "knote", {{"ksrc", "MIDI track"}, {"ksrcT", "n"}}) && !asFx("rmat", "glide", {{"ksrc", "MIDI track"}, {"ksrcT", "n"}}) && !asFx("rmat", "ksrcT", {{"ksrc", "MIDI track"}}),
        "Resonant Matter as an effect: no voices and no mallet; Glide and the track matter once it follows one");
}

static void touchPictures(const std::string& out) {
  const Catalog& cat = Catalog::get();
  int points = 0, pictures = 0;
  double slowest = 0;
  std::string slowName;
  auto start = [](const DeviceDef& d) {
    DeviceState s = DeviceState::fresh(d, "touch-" + d.type);
    if (d.type == "cortex") s.s["mb"] = "psy-bass";  // one model has nothing to mix
    return s;
  };
  for (auto& d : cat.instruments()) {
    const InstPic* ip = instPic(d.type);
    if (!ip || ip->pads) continue;  // the Drum kit's pads: inst_pics_test
    ++pictures;
    Rig r(1600, 240);
    DeviceHost host;
    std::vector<std::string> sent, held;
    int heard = 0;
    host.changed = [&](const DeviceState&, const std::string& k) { sent.push_back(k); };
    host.touch = [&](const DeviceState&, const std::string& k, int phase) { held.push_back(k + (phase == 0 ? "+" : "-")); };
    host.hear = [&](int, bool on) { heard += on; };
    auto* p = r.root->add<DevicePanel>(d, start(d), &host);
    r.settle();
    PictureView* pv = p->picture();
    const SkRect b = pv->winRect();
    const std::string tag = "touch " + d.type;
    r.png(out + "/touch/" + d.type + ".png", SkIRect::MakeXYWH(0, 0, std::min(1600, (int)p->winRect().right() + 10), 240));
    for (int mode = 0; mode < (ip->modes ? 2 : 1); ++mode) {
      pv->ui().amp = mode == 1;
      const auto hs = pv->handles();
      check(!hs.empty() || d.type == "vxkit", tag + (mode ? " (amp)" : "") + ": has grab points (" + std::to_string(hs.size()) + ")");
      for (auto& h0 : hs) {
        p->setState(start(d));
        const auto now = pv->handles();
        const PicHandle* h = nullptr;
        for (auto& q : now) if (q.id == h0.id) h = &q;
        if (!h) { check(false, tag + ": " + h0.id + " comes back"); continue; }
        ++points;
        const float y = h->look == PicHandle::Line ? (h->y + h->y1) / 2 : h->y;
        check(h->x >= 0 && h->x <= b.width() && y >= 0 && y <= b.height(), tag + ": " + h->id + " is inside the picture");
        const int at = handleAt(now, {h->x, y});
        // two points can lie on each other (a pulse with no edge); the mouse then takes one of them
        if (at < 0 || now[at].id != h->id) { check(at >= 0, tag + ": " + h->id + " can be reached"); continue; }
        if (h->view) {  // a brush: it moves, and the song hears nothing of it
          const SkPoint a{b.left() + h->x, b.top() + y};
          const std::string id = h->id;
          const float x0 = h->x;
          float away = 0;
          sent.clear();
          for (float dx : {-24.f, 24.f}) {
            r.drag(a, {a.x() + dx, a.y()});
            r.frame();
            for (auto& q : pv->handles()) if (q.id == id) away = std::max(away, std::abs(q.x - x0));
          }
          check(away > 2 && sent.empty(), tag + ": " + id + " moves and is no part of the song");
          continue;
        }
        bool moved = false, told = true;
        auto t0 = std::chrono::steady_clock::now();
        int frames = 0;
        for (SkPoint to : {SkPoint{-24, 20}, SkPoint{24, -20}}) {
          p->setState(start(d));
          sent.clear();
          held.clear();
          const auto v0 = p->state().v;
          const SkPoint a{b.left() + h->x, b.top() + y};
          r.drag(a, {a.x() + to.x(), a.y() + to.y()});
          r.frame();
          ++frames;
          if (!h->part.empty() && p->state().nest.count(h->part)) { moved = true; told = told && sent == std::vector<std::string>{h->part}; continue; }  // an FX curve
          if (p->state().v == v0) continue;
          moved = true;
          for (auto& k : h->keys)
            if (k[0] != 'c' || k[1] != ':') told = told && (p->state().v.count(k) == 0 || (v0.count(k) && v0.at(k) == p->state().v.at(k)) || std::count(sent.begin(), sent.end(), k)) &&
                   std::count(held.begin(), held.end(), k + "+") == 1 && std::count(held.begin(), held.end(), k + "-") == 1;
          for (auto& k : h->keys)
            if (auto* q = d.param(k)) told = told && p->state().v.at(k) >= q->lo - 1e-6 && p->state().v.at(k) <= q->hi + 1e-6;
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / frames;
        if (ms > slowest) { slowest = ms; slowName = d.type; }
        check(moved && told && !h->tag.empty(), tag + ": dragging " + h->id + " (" + h->tag + ") moves its values and tells the song and the lanes");
      }
    }
    // the light and the number under the mouse
    pv->ui().amp = false;
    p->setState(start(d));
    r.settle();
    const auto hs = pv->handles();
    if (hs.empty()) { r.png(out + "/touch/" + d.type + "-hover.png", SkIRect::MakeXYWH(0, 0, 40 + (int)b.right(), 240)); continue; }  // the Mouth Kit: only pads
    PointerEvent e;
    e.kind = PointerEvent::Move;
    e.x = b.left() + hs.back().x;
    e.y = b.top() + (hs.back().look == PicHandle::Line ? (hs.back().y + hs.back().y1) / 2 : hs.back().y);
    r.win.pointer(e);
    r.png(out + "/touch/" + d.type + "-hover.png", SkIRect::MakeXYWH(0, 0, 40 + (int)b.right(), 240));
    if (ip->hear) {
      heard = 0;
      SkPoint free{b.width() / 2, 40};
      if (d.type == "acen") free = {b.width() / 2, b.height() * .57f};  // the dome
      if (d.type == "cortex") free = {b.width() - 30, 100};            // beside the map
      for (float x = 30; x < b.width() - 30 && handleAt(hs, free) >= 0; x += 7) free.fX = x;
      r.click({b.left() + free.x(), b.top() + free.y()});
      check(heard == 1, tag + ": a click beside the grab points plays it");
    }
  }
  std::printf("     %d pictures, %d grab points, slowest drag %.1f ms for 10 frames (%s)\n", pictures, points, slowest, slowName.c_str());

  auto button = [](View* v, const std::string& name) {
    View* o = nullptr;
    std::function<void(View*)> walk = [&](View* q) { if (q->describe() == name && !o) o = q; for (auto& k : q->children()) walk(k.get()); };
    walk(v);
    return o;
  };
  // the pen: Kick designer (pitch and level) and Fractal, into the song and back
  for (const char* type : {"kick", "crk"}) {
    const DeviceDef& d = *cat.inst(type);
    Rig r(1600, 240);
    DeviceHost host;
    std::vector<std::string> sent;
    host.changed = [&](const DeviceState&, const std::string& k) { sent.push_back(k); };
    auto* p = r.root->add<DevicePanel>(d, DeviceState::fresh(d, "pen"), &host);
    r.settle();
    View* draw = button(p, "Draw");
    View* reset = button(p, "Reset");
    check(draw && reset, std::string(type) + ": Draw and Reset are there");
    if (!draw || !reset) continue;
    r.click(center(draw->winRect()));
    const SkRect b = p->picture()->winRect();
    r.drag({b.left() + 40, b.top() + 40}, {b.left() + 220, b.top() + 100});
    r.settle();
    r.png(out + "/touch/" + type + "-drawn.png", SkIRect::MakeXYWH(0, 0, 40 + (int)b.right(), 240));
    const DeviceState& s = p->state();
    const bool kick = std::string(type) == "kick";
    check(kick ? s.curves.count("pc") && s.curves.at("pc").size() > 10 : s.s.count("fd") && s.s.at("fd").size() == 256, std::string(type) + ": the stroke is kept");
    check(!sent.empty() && sent.back() == (kick ? "drawn" : "fd"), std::string(type) + ": the sound gets the drawing");
    if (!kick) check(paramsEntry("t1", -1, s, "fd").find("\"fd\":\"") != std::string::npos, "crk: the drawing goes to the engine while it is drawn");
    fm::ObjBuilder track;
    track.set(fm::key("inst"), instValue(fm::Value(), s));
    auto back = devicesOfTrack(track.build());
    check(back.size() == 1 && back[0].s == s.s && (!kick || (back[0].curves.count("pc") && back[0].curves.at("pc").size() == s.curves.at("pc").size())),
          std::string(type) + ": the drawing is saved with the song and comes back");
    if (kick) {
      View* amp = button(p, "Amp");
      r.click(center(amp->winRect()));
      r.drag({b.left() + 20, b.top() + 40}, {b.left() + 200, b.top() + 150});
      check(p->state().curves.count("ac") == 1, "kick: the level can be drawn too");
      r.png(out + "/touch/kick-drawn-amp.png", SkIRect::MakeXYWH(0, 0, 40 + (int)b.right(), 240));
      r.click(center(reset->winRect()));
      check(p->state().curves.count("ac") == 0 && p->state().curves.count("pc") == 1, "kick: Reset forgets the curve that shows");
    } else {
      r.click(center(reset->winRect()));
      check(p->state().s.at("fd").empty(), "crk: Reset forgets the drawing");
    }
    r.click(center(draw->winRect()));
    DeviceState fresh = p->state();
    fresh.apply(d, Preset{});
    p->setState(fresh);
    check(p->state().curves.empty() && !p->picture()->handles().empty(), std::string(type) + ": a preset brings the dots back");
  }
}

// Ballistic's stack of waves: a drag in its room turns it and the song hears nothing of it; the switches, a recorded sound
static void turnWaves(const std::string& out) {
  giveTestCast();
  const DeviceDef& d = *Catalog::get().inst("venom");
  auto run = [&](bool cast) {
    const std::string tag = cast ? "waves of a recorded sound" : "waves of a table";
    Rig r(1600, 240);
    DeviceHost host;
    int told = 0;
    host.changed = [&](const DeviceState&, const std::string&) { ++told; };
    host.touch = [&](const DeviceState&, const std::string&, int) { ++told; };
    DeviceState s = DeviceState::fresh(d, cast ? "turn-cast" : "turn-table");
    if (cast) { s.s["acn"] = "1"; s.s["aco"] = "2"; s.v["acb"] = .05; s.v["ace"] = .9; }
    StackView one;
    one.both = false;  // the tab's own, large; both together are bothWaves() below
    setPicView(s.id, one);
    auto* p = r.root->add<DevicePanel>(d, s, &host);
    r.settle();
    PictureView* pv = p->picture();
    const SkRect b = pv->winRect();
    auto at = [&](float x, float y) { return SkPoint{b.left() + x, b.top() + y}; };
    auto shot = [&](const char* n) { r.png(out + "/waves/" + (cast ? "cast-" : "table-") + n + ".png", SkIRect::MakeXYWH((int)b.left(), (int)b.top(), (int)b.width(), (int)b.height())); };
    const StackView usual = picView(s.id);
    const auto points = pv->handles();
    shot("usual");
    r.drag(at(200, 70), at(290, 100));
    const StackView turned = picView(s.id);
    check(turned.yaw < usual.yaw - .3f && turned.tilt > usual.tilt + .1f, tag + ": a drag turns them, the front goes with the hand");
    check(told == 0 && p->state().same(s), tag + ": turning them changes nothing in the song");
    check(pv->handles().size() == points.size() && pv->handles()[0].x == points[0].x, tag + ": the grab points stay where they are");
    shot("turned");
    for (int i = 0; i < 12; ++i) r.drag(at(60, 40), at(360, 130));
    check(picView(s.id).yaw >= -StackView::kYawMax && picView(s.id).tilt <= StackView::kTiltMax, tag + ": never seen from behind or below");
    shot("far");
    r.click(at(200, 70), 2);
    check(picView(s.id) == usual, tag + ": a double-click gives the usual view back");
    r.click(at(384 - 33, 10));
    check(!picView(s.id).three, tag + ": 2D shows the one that sounds");
    r.drag(at(200, 70), at(290, 100));
    check(picView(s.id).yaw == usual.yaw, tag + ": and that does not turn");
    shot("flat");
    r.click(at(384 - 11, 10));
    check(picView(s.id).three, tag + ": and back in 3D");
    if (cast) {
      r.click(at(384 - 110, 10));
      check(!picView(s.id).level, tag + ": Level evens the heights");
      shot("even");
      r.click(at(384 - 110, 10));
    }
    check(told == 0 && p->state().same(s), tag + ": the switches belong to the picture alone");
    for (const std::string& k : cast ? std::vector<std::string>{"acb", "ace", "acj", "acz"} : std::vector<std::string>{"ap"}) {
      const PicHandle* h = nullptr;
      const auto hs = pv->handles();
      for (auto& q : hs) if (q.id == k) h = &q;
      check(h != nullptr, tag + ": " + k + " can be taken");
      if (!h) continue;
      const double was = p->state().v.count(k) ? p->state().v.at(k) : -1;
      r.drag(at(h->x, h->y), at(h->x + (k == "acb" ? 30 : -30), h->y));
      check(p->state().v.count(k) && p->state().v.at(k) != was && p->state().v.at(k) >= 0 && p->state().v.at(k) <= 1, tag + ": " + k + " follows the hand");
    }
    check(told > 0, tag + ": the grab points do reach the song");
    shot("moved");
    if (cast) {  // Hold: the Position dial picks the place
      DeviceState hold = p->state();
      hold.s["acm"] = "1";
      p->setState(hold);
      r.settle();
      check(pv->handles()[0].id == "ap", tag + ": held, its place is the Position");
      shot("held");
    }
    // what drawing it anew costs while it is turned
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20; ++i) { pv->invalidate(); r.frame(); }
    std::printf("     %s: %.2f ms a frame while it is turned\n", tag.c_str(), std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / 20);
  };
  run(false);
  run(true);
}

// Ballistic's matrix as a table, and the pictures of what came with it: tools, Tone, looping envelopes, the two new filters
static void ballisticMoves(const std::string& out) {
  const DeviceDef& d = *Catalog::get().inst("venom");
  Rig r(1600, 240);
  DeviceHost host;
  DeviceState s = DeviceState::fresh(d, "moves");
  for (int k = 0; k < 16; ++k) for (const char* q : {"ms", "mt", "ma"}) s.v[q + std::to_string(k)] = 0;
  auto* p = r.root->add<DevicePanel>(d, s, &host);
  r.settle();
  PictureView* pv = p->picture();
  auto shot = [&](const std::string& n) { r.settle(); r.png(out + "/waves/moves-" + n + ".png", SkIRect::MakeXYWH(0, 0, 1600, 240)); };
  auto v = [&](const std::string& k) { const auto it = p->state().v.find(k); return it == p->state().v.end() ? 0. : it->second; };
  auto tab = [&](const char* n) { for (int i = 0; i < (int)d.tabs.size(); ++i) if (d.tabs[i].name == n) p->selectTab(i); r.settle(); };
  tab("Matrix");
  const SkRect b = pv->winRect();
  auto at = [&](SkPoint q) { return SkPoint{b.left() + q.x(), b.top() + q.y()}; };
  // find the cell of LFO 1 and Cutoff by what the picture says about it
  auto cell = [&](const std::string& name) {
    for (float y = 20; y < b.height(); y += 3) for (float x = 4; x < b.width(); x += 3) if (pv->hintAt({x, y}).rfind(name, 0) == 0) return SkPoint{x + 3, y + 3};
    return SkPoint{-1, -1};
  };
  const SkPoint lfoCut = cell("LFO 1 \xE2\x96\xB8 Cutoff"), sprCut = cell("Spread \xE2\x96\xB8 Cutoff"), last = cell("Spread \xE2\x96\xB8 LFO 2 speed");
  check(lfoCut.x() > 0 && sprCut.x() > lfoCut.x() && last.y() > sprCut.y(), "matrix table: every source above, every target at the side");
  r.drag(at(lfoCut), at(lfoCut + SkPoint{0, -27}));
  check(v("ms0") == 1 && v("mt0") == 1 && std::fabs(v("ma0") - .3) < .01, "matrix table: a drag up in an empty cell makes the link");
  r.drag(at(sprCut), at(sprCut + SkPoint{0, 27}));
  check(v("ms1") == 21 && v("mt1") == 1 && std::fabs(v("ma1") + .3) < .01, "matrix table: a drag down moves the other way round");
  shot("matrix");
  r.drag(at(lfoCut), at(lfoCut + SkPoint{0, 27}));
  check(v("ms0") == 0 && v("mt0") == 0 && v("ma0") == 0 && v("ms1") == 21, "matrix table: back at the middle the link is free again");
  r.click(at(sprCut), 2);
  check(v("ms1") == 0 && v("ma1") == 0, "matrix table: a double-click clears a cell");
  const float right = b.width() - 32;
  r.click(at({right - 15, 10}));
  check(pv->hintAt(sprCut).rfind("Spread", 0) != 0, "matrix table: List shows the sixteen links");
  shot("list");
  r.click(at({right - 47, 10}));
  check(pv->hintAt(sprCut).rfind("Spread", 0) == 0, "matrix table: and Table brings the table back");
  // sixteen links and no more: the seventeenth cell takes none
  for (int k = 0; k < 16; ++k) { p->state(); r.drag(at(lfoCut + SkPoint{(float)(k % 8) * 15.1f, k < 8 ? 0.f : 14.f}), at(lfoCut + SkPoint{(float)(k % 8) * 15.1f, k < 8 ? -30.f : -16.f})); }
  int used = 0;
  for (int k = 0; k < 16; ++k) used += v("ms" + std::to_string(k)) != 0;
  const std::string full = pv->hintAt(last);
  check(used == 16 && full.find("all 16") != std::string::npos, "matrix table: sixteen links, then the hint says that all are taken");
  r.drag(at(last), at(last + SkPoint{0, -40}));
  int after = 0;
  for (int k = 0; k < 16; ++k) after += v("mt" + std::to_string(k)) == 24;
  check(after == 0, "matrix table: a full matrix keeps its links");
  shot("full");
  // the pictures
  auto look = [&](const std::string& name, const char* on, std::vector<std::pair<const char*, const char*>> set, std::vector<std::pair<const char*, double>> num) {
    DeviceState q = DeviceState::fresh(d, "moves");
    for (auto& [k, x] : set) q.s[k] = x;
    for (auto& [k, x] : num) q.v[k] = x;
    p->setState(q);
    tab(on);
    shot(name);
    return pv->handles();
  };
  auto has = [](const std::vector<PicHandle>& hs, const std::string& id) { for (auto& h : hs) if (h.id == id) return true; return false; };
  check(has(look("lfo-tools", "LFO", {{"l1s", "11"}, {"l1t", "3"}, {"l1u", "8"}, {"l2s", "9"}}, {{"l1d", .4}}), "l1r"), "pictures: an LFO with two tools still has its rate to drag");
  check(has(look("lfo-tone", "LFO", {{"l1h", "1"}, {"l2h", "1"}, {"l2t", "1"}}, {{"l1q", 90}}), "l1q"), "pictures: in Tone the same point sets the tone rate");
  look("env-loop", "Env", {{"e1m", "1"}, {"e2m", "2"}, {"e3m", "1"}, {"elp", "8"}}, {});
  check(has(look("phaser", "Filter", {{"ft", "9"}}, {{"fcl", .3}, {"fr", .6}}), "fcl"), "pictures: the Phaser has its Colour to drag");
  look("crusher", "Filter", {{"ft", "10"}}, {{"fcl", .4}});
  check(!has(look("lowpass", "Filter", {{"ft", "0"}}, {}), "fcl"), "pictures: a low-pass has none");
  look("mix", "Mix", {}, {{"aks", 2}});
  look("stack", "Wavetable A", {}, {{"aks", 2}});
}

// Ballistic's two wavetables beside each other: which is which, their sliders, and the rail with the numbers 1 to 16
static void bothWaves(const std::string& out) {
  giveTestCast();
  const DeviceDef& d = *Catalog::get().inst("venom");
  Rig r(1600, 240);
  DeviceHost host;
  int told = 0;
  host.changed = [&](const DeviceState&, const std::string&) { ++told; };
  host.touch = [&](const DeviceState&, const std::string&, int) { ++told; };
  DeviceState s = DeviceState::fresh(d, "both-waves");
  s.s["bw"] = "8";
  s.v["bl"] = .6;
  s.v["bp"] = .3;
  auto* p = r.root->add<DevicePanel>(d, s, &host);
  r.settle();
  PictureView* pv = p->picture();
  const SkRect b = pv->winRect();
  auto at = [&](SkPoint q) { return SkPoint{b.left() + q.x(), b.top() + q.y()}; };
  auto shot = [&](const std::string& n) { r.png(out + "/waves/both-" + n + ".png", SkIRect::MakeXYWH(0, 0, 1600, 240)); };
  auto find = [&](const std::string& id) { for (auto& h : pv->handles()) if (h.id == id) return SkPoint{h.x, h.y}; return SkPoint{-1, -1}; };
  auto val = [&](const char* k) { return p->state().get(d, k); };
  check(d.tabs.size() == 10 && d.tabs[0].name == "Wavetable A" && d.tabs[1].name == "Wavetable B" && !d.tabs[0].tip.empty() && !d.tabs[1].tip.empty(), "two waves: the tabs say that they are two wavetables");
  check(picView(s.id).both && find("ap").x() > 0 && find("bp").x() > b.width() / 2 && find("al").x() < b.width() / 2 && find("bl").x() > b.width() / 2, "two waves: both show from the start, each with its own two sliders");
  shot("usual");
  // the rail: 1 is the front, 16 the back; the stack stays as it is turned
  const StackView usual = picView(s.id);
  for (const char* k : {"ap", "bp"}) {
    const bool B = k[0] == 'b';
    const SkPoint from = find(std::string(k) + "rail");
    r.drag(at(from), at(from + SkPoint{300, -200}));
    check(val(k) > .99, std::string("rail of ") + k + ": pulled to the far end it is the last wave");
    const SkPoint back = find(std::string(k) + "rail");
    r.drag(at(back), at(back + SkPoint{-300, 200}));
    check(val(k) < .01, std::string("rail of ") + k + ": pulled to the near end it is the first wave");
    const SkPoint front = find(std::string(k) + "rail"), mid{(front.x() + back.x()) / 2, (front.y() + back.y()) / 2};
    r.click(at(mid));
    check(val(k) > .3 && val(k) < .7, std::string("rail of ") + k + ": a press on its middle goes there");
    check(p->tab() == (B ? 1 : 0), std::string("rail of ") + k + ": the controls beside the picture are its own");
    shot(std::string("rail-") + k);
  }
  check(picView(s.id) == usual, "two waves: sliding on the rail never turned them");
  // the sliders: a press goes there, a double-click goes back
  const SkPoint bar = find("al");
  r.click(at({80, bar.y()}));
  check(val("al") < .15 && p->tab() == 0, "two waves: a press on A's level bar sets it, and A's controls come");
  r.click(at({80, bar.y()}), 2);
  check(std::fabs(val("al") - .8) < 1e-6, "two waves: a double-click gives A's level back");
  // the room between: turning, and a plain click for the other one's controls
  const int before = told;
  r.click(at({400, 60}));
  check(p->tab() == 1 && picView(s.id) == usual && told == before, "two waves: a click on B's waves brings B's controls and changes nothing");
  r.drag(at({400, 60}), at({460, 80}));
  check(!(picView(s.id) == usual) && p->tab() == 1 && told == before, "two waves: a drag turns both");
  shot("turned");
  r.drag(at({100, 60}), at({160, 80}));
  check(p->tab() == 1, "two waves: turning on A's side leaves the controls alone");
  // one large, and both again
  r.click(at({580 - 32 - 68, 10}));
  check(!picView(s.id).both && find("ap").x() < 0 && find("bp").x() > 0, "two waves: A + B off shows the tab's own alone");
  shot("alone");
  r.click(at({384 - 68, 10}));
  check(picView(s.id).both, "two waves: and both again");
  // a recorded sound beside a table
  DeviceState c = p->state();
  c.s["acn"] = "1";
  c.s["aco"] = "2";
  p->setState(c);
  r.settle();
  check(find("ap").x() < 0 && find("acb").x() > 0 && find("ace").x() > find("acb").x() && find("bp").x() > 0, "two waves: a recorded sound beside a table");
  shot("cast");
}

// the numbers in the corner of every device, with the mark for a big jump and a merged device's mode switch beside them,
// cover no control of any tab
static void cornersClear() {
  std::string bad, wide;
  int seen = 0;
  for (int inst = 0; inst < 2; ++inst)
    for (auto& d : inst ? Catalog::get().instruments() : Catalog::get().effects()) {
      if (d.midi) continue;
      TestHost host;
      TextKit text(host.fm);
      ui::Window win(host, text);
      win.setTheme("dark");
      constexpr int W = 1900, H = 256;
      auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
      auto root = std::make_unique<View>();
      root->padding(10).alignItems(0);
      DeviceHost dev;
      dev.modeItems = [](const std::string&) { return std::vector<ui::MenuItem>{{"One", [] {}}}; };
      auto* p = root->add<DevicePanel>(d, DeviceState::fresh(d, "d1"), &dev);
      win.setRoot(std::move(root));
      double at = 0;
      auto settle = [&] { for (int i = 0; i < 3; ++i) win.draw(surf->getCanvas(), W, H, 1, at += 1 / 60.0, false); };
      settle();
      LevelNow loud;
      loud.peak = 0.5f; loud.louder = inst ? 0 : 24; loud.in = -30; loud.out = -6;
      p->corner()->setLevel(loud);
      ++seen;
      const std::string tag = (inst ? " inst-" : " fx-") + d.type;
      for (int t = 0; t < p->tabCount(); ++t) {
        p->selectTab(t);
        settle();
        const View* row = p->corner()->parent();
        const SkRect card = row->parent()->winRect();
        std::vector<SkRect> held;
        const SkRect c = row->winRect();
        for (auto& k : row->children()) if (!k->hidden()) held.push_back(k->winRect());
        if (c.left() < card.left()) wide += tag + " by " + std::to_string((int)(card.left() - c.left()));
        std::string hit;
        std::function<void(const View*)> go = [&](const View* v) {
          if (v->hidden() || v == row || !hit.empty()) return;
          bool kids = false;
          for (auto& k : v->children()) if (!k->hidden()) { kids = true; go(k.get()); }
          const SkRect r = v->winRect();
          if (kids || r.width() <= 1 || r.height() <= 1) return;
          for (const SkRect& h : held) if (SkRect q = r; hit.empty() && q.intersect(h) && q.width() > 1 && q.height() > 1)
            hit = v->describe() + " (" + std::to_string((int)q.width()) + " x " + std::to_string((int)q.height()) + ")";
        };
        go(row->parent());
        if (!hit.empty()) bad += tag + " tab " + std::to_string(t) + ": " + hit;
      }
    }
  check(seen > 90 && wide.empty(), "the numbers in the corner stay inside their card (" + std::to_string(seen) + " devices)" + wide);
  check(bad.empty(), "the numbers in the corner cover no control in any tab" + bad);
}

// which drawing a track gets (add_sketch.h): it fits, it varies, it stays
void sketchChecks(const std::string&) {
  using fm::Value;
  auto K = [](const char* k) { return fm::key(k); };
  auto obj = [&](std::vector<std::pair<const char*, Value>> kv) { Value o = fm::emptyObj(); for (auto& [k, v] : kv) o = fm::objWith(o, K(k), v); return o; };
  auto S = [](const std::string& s) { return Value::str(s); };
  auto fx = [&](const std::string& type) { return obj({{"id", S("fx" + type)}, {"type", S(type)}}); };
  auto inst = [&](const std::string& id, const std::string& type) { return obj({{"id", S(id)}, {"kind", S("inst")}, {"name", S(id)}, {"inst", obj({{"preset", S(type)}})}, {"fx", fm::makeArr({})}}); };
  auto audio = [&](const std::string& id, const std::string& name) { return obj({{"id", S(id)}, {"kind", S("audio")}, {"name", S(name)}, {"fx", fm::makeArr({})}}); };
  auto song = [&](std::vector<Value> t) { return obj({{"tracks", fm::makeArr(std::move(t))}}); };
  auto idAt = [](const Value& s, size_t i) { const Sketch* k = trackSketch(s.get("tracks").at(i)); return std::string(k ? k->id : ""); };
  auto trackPath = [&](size_t i, const char* k) { return fm::Path{fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)i), fm::Seg::key(fm::key(k))}; };
  hiddenSketches.clear();
  size_t least = 999;
  std::string which;
  for (bool in : {true, false})
    for (auto& d : in ? Catalog::get().instruments() : Catalog::get().effects()) {
      const Value t = in ? inst("a", d.type) : fm::objWith(audio("a", "x"), K("fx"), fm::makeArr({fx(d.type)}));
      size_t n = 0;
      for (auto& k : allSketches()) n += sketchFit(k, t) > 0;
      if (n < least) least = n, which = d.type;
    }
  check(least >= 10, "every device has at least 10 drawings that fit: " + std::to_string(least) + " (" + which + ")");
  std::vector<Value> P;
  for (int i = 0; i < 12; ++i) P.push_back(inst("p" + std::to_string(i), "pno"));
  const Value pianos = dressSong(song(P));
  std::set<std::string> got;
  std::string list;
  bool fit = true;
  for (size_t i = 0; i < 12; ++i) got.insert(idAt(pianos, i)), list += idAt(pianos, i) + " ", fit &= sketchFit(*trackSketch(pianos.get("tracks").at(i)), P[i]) > 0;
  check(got.size() == 12 && fit, "twelve pianos, twelve drawings that all fit: " + list);
  check(idAt(dressSong(song(P)), 5) == idAt(pianos, 5), "the same song gets the same ones every time");
  // different songs: a first piano is not always the same picture
  got.clear();
  for (int i = 0; i < 30; ++i) got.insert(idAt(dressSong(song({inst("t" + std::to_string(i * 7919), "pno")})), 0));
  check(got.size() >= 8, "one piano in thirty songs: " + std::to_string(got.size()) + " drawings");

  const Value bare = dressSong(song({audio("x", "Audio 1"), audio("y", "Audio 2"), audio("z", "Audio 3")}));
  check(!idAt(bare, 0).empty() && !idAt(bare, 1).empty() && !idAt(bare, 2).empty() && idAt(bare, 0) != idAt(bare, 1) && idAt(bare, 1) != idAt(bare, 2) && idAt(bare, 0) != idAt(bare, 2),
        "a new song of empty audio tracks: a drawing each, " + idAt(bare, 0) + ", " + idAt(bare, 1) + ", " + idAt(bare, 2));

  fm::Store st;
  st.load(dressSong(song({inst("a", "pno"), inst("b", "drums"), audio("c", "Audio 3"), audio("d", "Vocals")})));
  st.prepare([&](fm::Tx& tx) { dressSong(tx, st.root()); });
  const std::string a = idAt(st.root(), 0), b = idAt(st.root(), 1), d = idAt(st.root(), 3);
  check(!a.empty() && !b.empty() && a != b && !idAt(st.root(), 2).empty() && idAt(st.root(), 2) != a && !d.empty(), "an empty track has a drawing like any other, one named Vocals one that fits: " + a + ", " + b + ", " + d);
  auto edit = [&](const fm::Path& p, Value v) { fm::Tx t = st.begin("edit"); t.set(p, std::move(v)); t.commit(); };
  for (auto& L : std::vector<std::vector<Value>>{{fx("reverb")}, {fx("reverb"), fx("delay"), fx("crush")}, {fx("crush")}, {}}) {
    edit(trackPath(0, "fx"), fm::makeArr(std::vector<Value>(L)));
    edit(trackPath(1, "fx"), fm::makeArr(std::vector<Value>(L)));
  }
  edit(trackPath(1, "name"), S("Other"));
  check(idAt(st.root(), 0) == a && idAt(st.root(), 1) == b, "effects come and go, the drawings stay");
  const std::string c = idAt(st.root(), 2);
  edit(trackPath(2, "fx"), fm::makeArr({fx("delay")}));
  edit(trackPath(2, "fx"), fm::makeArr({fx("reverb"), fx("delay")}));
  check(!c.empty() && idAt(st.root(), 2) == c, "an empty track keeps its drawing with its first effects: " + c);
  edit(trackPath(1, "inst"), obj({{"preset", S("pad")}}));
  check(trackSketch(st.root().get("tracks").at(1)) && sketchFit(*trackSketch(st.root().get("tracks").at(1)), st.root().get("tracks").at(1)) > 0, "another instrument: one that fits it, " + idAt(st.root(), 1));
  st.undo();
  check(idAt(st.root(), 1) == b, "undo brings the drawing back, too");
  {  // a copy of a track
    fm::Tx t = st.begin("copy");
    t.insert({fm::Seg::key(K("tracks"))}, 1, fm::objWith(st.root().get("tracks").at(0), K("id"), S("a2")));
    t.commit();
  }
  check(idAt(st.root(), 0) == a && !idAt(st.root(), 1).empty() && idAt(st.root(), 1) != a, "a copy of a track gets a variation: " + idAt(st.root(), 1));
  // chosen by hand
  const std::string own = allSketches().back().id;
  auto put = [&](size_t i, const std::string& id) { fm::Tx t = st.begin("own"); t.set({fm::Seg::key(K("tracks")), fm::Seg::idx((uint32_t)i)}, withSketch(st.root().get("tracks").at(i), id)); t.commit(); };
  put(0, own);
  edit(trackPath(0, "inst"), obj({{"preset", S("drums")}}));
  check(idAt(st.root(), 0) == own, "one chosen by hand stays, also with another instrument");
  put(0, "");
  check(!idAt(st.root(), 0).empty(), "Choose for me: one that fits again, " + idAt(st.root(), 0));
  // hidden ones
  for (auto& k : allSketches()) if (std::string_view(k.tags).find_first_of("Kk") != std::string_view::npos) hiddenSketches.insert(k.id);
  const Value some = dressSong(song(P));
  bool clean = true;
  for (size_t i = 0; i < 12; ++i) clean &= !hiddenSketches.count(idAt(some, i)) && !idAt(some, i).empty();
  check(clean, "hidden drawings are never given to a track");
  hiddenSketches = {a};
  check(sketchOf(pianos.get("tracks"), 0) != nullptr, "a track always shows one");
  for (size_t i = 0; i < 12; ++i) { hiddenSketches = {idAt(pianos, i)}; const Sketch* k = sketchOf(pianos.get("tracks"), i); clean &= k && k->id != idAt(pianos, i); }
  check(clean, "hiding the one a track has gives it another");
  hiddenSketches.clear();
  const Value M = tracksAndMaster(st.root());
  check(sketchOf(M, M.size() - 1) != nullptr, "the Master has its own");
}

#include "sound_dials_checks.h"

int main(int argc, char** argv) {
  std::string out = "devices-out", ids = "";
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string(argv[i]) == "--out") out = argv[i + 1];
    if (std::string(argv[i]) == "--ids") ids = argv[i + 1];
  }
  fs::create_directories(out);
  if (argc > 1 && std::string(argv[argc - 1]) == "--touch") {  // only the instrument pictures' grab points
    instPresets();
    instSettings();
    touchPictures(out);
    turnWaves(out);
    bothWaves(out);
    ballisticMoves(out);
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }
  if (argc > 1 && std::string(argv[argc - 1]) == "--corner") {
    cornersClear();
    std::printf("%d checks, %d failed\n", gChecks, gFails);
    return gFails ? 1 : 0;
  }
  if (argc > 1 && std::string(argv[argc - 1]) == "--flat") {  // only pictures: every device in the flat theme, two pixels per point
    for (int inst = 0; inst < 2; ++inst)
      for (auto& d : inst ? Catalog::get().instruments() : Catalog::get().effects()) {
        TestHost host;
        TextKit text(host.fm);
        ui::Window win(host, text);
        win.setTheme("dark");
        constexpr int W = 1500, H = 256;
        auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W * 2, H * 2, SkColorSpace::MakeSRGB()));
        auto root = std::make_unique<View>();
        root->padding(10).alignItems(0);
        DeviceHost dev;
        dev.remotesView = [](const std::string&) { return std::pair<bool, int>(false, 0); };
        dev.setRemotesView = [](const std::string&, bool, int) {};
        auto* p = root->add<DevicePanel>(d, DeviceState::fresh(d, "d1"), &dev);
        win.setRoot(std::move(root));
        for (int i = 1; i < 9; ++i) win.draw(surf->getCanvas(), W * 2, H * 2, 2, i / 60.0, i == 8);
        SkPixmap pm;
        surf->peekPixels(&pm);
        pm.extractSubset(&pm, SkIRect::MakeWH(std::min(W * 2, (int)(p->frame().width() + 20) * 2), H * 2));
        SkFILEWStream file((out + (inst ? "/inst-" : "/fx-") + d.type + ".png").c_str());
        SkPngEncoder::Encode(&file, pm, {});
      }
    return 0;
  }
  cornersClear();
  const Catalog& cat = Catalog::get();
  check(cat.effects().size() >= 60, "catalog has the page's effects (" + std::to_string(cat.effects().size()) + ")");
  check(cat.instruments().size() >= 40, "catalog has the page's instruments (" + std::to_string(cat.instruments().size()) + ")");
  // every device id the page released has its device
  if (ids.empty()) for (auto p : {"docs/ids-devices.txt", "../docs/ids-devices.txt", "../../docs/ids-devices.txt"}) if (fs::exists(p)) ids = p;
  if (!ids.empty()) {
    std::ifstream f(ids);
    std::set<std::string> types;
    for (std::string ln; std::getline(f, ln);)
      if (ln.rfind("device.", 0) == 0) types.insert(ln.substr(7, ln.find('.', 7) - 7));
    int missing = 0;
    for (auto& t : types)
      if (!cat.fx(t) && !cat.inst(t)) { ++missing; std::printf("     no device for id type %s\n", t.c_str()); }
    check(missing == 0, "every device id type in ids-devices.txt has a native device (" + std::to_string(types.size()) + ")");
  }
  {  // no room for the whole name on the rail: the Mixer's short name, and only then smaller letters (Ilja, 25 Dec 2026)
    std::string none;
    for (bool inst : {false, true})
      for (auto& d : inst ? cat.instruments() : cat.effects())
        if (d.type != "vst3" && ui::fxBrief(d.type).empty()) none += d.type + " ";
    check(none.empty(), "every device has a short name for the Mixer and the rail (none: " + none + ")");
    check(ui::fxBrief("vst3").empty(), "a plug-in keeps its own name on the rail");
    Rig r(3000, 250);
    r.root->row().gap(8);
    DeviceHost host;
    host.remotesView = [](const std::string&) { return std::pair<bool, int>(false, 0); };
    host.setRemotesView = [](const std::string&, bool, int) {};
    host.drag = [](const std::string&, int, SkPoint, bool) {};
    host.change = host.difference = host.modulators = [](const std::string&) {};
    host.delay = [](const std::string&) { return std::string("no delay"); };
    const std::pair<const char*, bool> want[] = {{"trans", true}, {"comb", true}, {"reson", true}, {"comp", true}, {"gate", false}, {"clip", false}};  // shortened?
    std::vector<DevicePanel*> ps;
    for (auto& [type, brief] : want) {
      const DeviceDef& d = *cat.fx(type);
      ps.push_back(r.root->add<DevicePanel>(d, DeviceState::fresh(d, type), &host));
    }
    r.settle(30);
    r.png(out + "/rail-short-names.png");
    for (size_t i = 0; i < ps.size(); ++i) {
      const std::string name = cat.fx(want[i].first)->name, tip = r.win.tipText(ps[i]->children()[0].get());
      check((tip.rfind(name + " \xC2\xB7 no delay\n", 0) == 0) == want[i].second && (tip.rfind("no delay\n", 0) == 0) != want[i].second,
            name + (want[i].second ? ": the short name stands on the rail, the tooltip says the whole one" : ": the whole name fits, nothing is shortened"));
    }
  }
  {  // the "+ Add effect" strip (Ilja, 25 Dec 2026): slim, one button, a drawing that is never pulled and has nothing on it
    int off = 0, empty = 0, twice = 0;
    std::set<std::string> ids;
    for (auto& k : allSketches()) {
      const SkPath line = k.stroked(), fill = k.filled();
      SkRect b = line.computeTightBounds();
      if (!fill.isEmpty()) b.join(fill.computeTightBounds());
      empty += line.isEmpty() && fill.isEmpty();
      if (b.fLeft < -12.5f || b.fRight > 12.5f || b.fTop < -1.5f || b.fBottom > kSketchHigh + 2 || b.height() < 40) { ++off; std::printf("  %s: %.1f %.1f %.1f %.1f\n", k.id, b.fLeft, b.fTop, b.fRight, b.fBottom); }
      twice += !ids.insert(k.id).second;
      bool g = false;
      for (auto& [c, n] : sketchGroups()) g |= c == k.group;
      off += !g || !*k.tags || !*k.about;
    }
    check(allSketches().size() == 80 && !off && !empty && !twice, "add effect drawings: 80, each whole in its box, in a group, with its sounds");
    Rig r(300, 246);
    r.root->row().gap(16).padding(16);
    int browsed = 0, plugs = 0;
    DeviceHost host;
    host.browse = [&](bool inst) { browsed += !inst; };
    host.insertAt = [&](bool, const std::string&, bool) { ++plugs; };
    host.plugEffects = [] { return true; };
    AddSlot* a = r.root->add<AddSlot>(&host);
    r.settle();
    check(a->drawing().isEmpty(), "add effect strip: plain without a drawing");
    a->setSketch(findSketch(allSketches()[0].id));
    r.settle();
    const SkRect whole = a->drawing();
    check(a->bounds().width() == 36 && a->bounds().makeInset(6, 9).contains(whole), "add effect strip: 36 points wide, its drawing has room at the sides");
    check(whole.fBottom < a->bounds().fBottom - 90, "add effect strip: the words stand under the drawing");
    int f0 = r.host.frames;
    r.settle();
    check(r.host.frames == f0, "add effect strip: still it asks for no frame");
    r.png(out + "/add-effect-strip.png");
    for (float part : {0.2f, 0.9f}) {
      const SkRect w = a->winRect();
      const float px = w.centerX(), py = w.fTop + w.height() * part;
      r.win.pointer({PointerEvent::Move, px, py});
      r.win.pointer({PointerEvent::Down, px, py});
      r.win.pointer({PointerEvent::Up, px, py});
    }
    check(browsed == 2 && !plugs, "add effect strip: all of it is one button, with plug-ins too");
    r.settle(40);
    f0 = r.host.frames;
    r.settle();
    check(r.host.frames == f0, "add effect strip: lit it asks for no frame either");
    r.png(out + "/add-effect-strip-lit.png");
    sketches = false;
    r.win.invalidateAll();
    r.settle();
    check(a->drawing().isEmpty(), "add effect strip: the drawing can be switched off");
    sketches = true;
    r.win.invalidateAll();
    r.settle();
  }
  sketchChecks(out);
  // formats
  ParamDef q{"t", "Time", "s", 0.02, 2, 0.25};
  check(q.format(0.25) == "250 ms" && q.format(1.5) == "1.50 s", "seconds format (" + q.format(0.25) + ", " + q.format(1.5) + ")");
  ParamDef hz{"f", "Cutoff", "Hz", 40, 18000, 2500, true};
  check(std::fabs(hz.fromNorm(hz.toNorm(2500)) - 2500) < 0.5 && hz.format(2500) == "2.50 kHz", "log Hz round trip + format");
  ParamDef db{"g", "Gain", "dB", -24, 24, 0};
  check(db.format(-6) == "\xE2\x88\x92" "6.0 dB", "minus sign in dB (" + db.format(-6) + ")");

  {  // one number style: no unit codes, no raw shares of 1, whole counts
    static const char* const codes[] = {"ms1", "f1", "Hz1", "hz2", "s1", "rx", "crks", "vxst", "vxsp", "sdlM", "ph", "bh", "cx", "sn", "tp"};
    int bad = 0;
    for (int inst = 0; inst < 2; ++inst)
      for (auto& d : inst ? cat.instruments() : cat.effects())
        for (auto& p : d.params)
          for (double v : {p.lo, p.def, p.fromNorm(0.37), p.hi}) {
            const std::string t = p.format(v);
            bool ok = !t.empty() && t.size() < 24;
            for (const char* c : codes) if (t.size() > std::strlen(c) && t.compare(t.size() - std::strlen(c), std::string::npos, c) == 0) ok = false;
            if (const size_t q = t.find('%'); q != std::string::npos && (t.find('.') != std::string::npos || t[q - 1] != ' ')) ok = false;
            if (!ok && ++bad <= 5) std::printf("     %s %s: %s\n", d.name.c_str(), p.label.c_str(), t.c_str());
          }
    check(bad == 0, "every dial's number is in the one style");
    auto shown = [&](const char* type, const char* k, double v) {
      const DeviceDef* d = cat.fx(type) ? cat.fx(type) : cat.inst(type);
      const ParamDef* p = d ? d->param(k) : nullptr;
      return p ? p->format(v) : std::string("none");
    };
    check(shown("plant", "voices", 2) == "2" || shown("plant", "uni", 2) == "2", "a count has no decimals");
    auto counts = [&](const char* type, const char* k) { return cat.fx(type)->param(k)->count; };
    check(counts("arp", "oct") && counts("nrep", "steps") && counts("bdelay", "taps") && counts("bnotes", "voices") && !counts("nfilt", "lo") && !counts("nvel", "hi") &&
          !counts("mutil", "trans") && !counts("bnotes", "range"), "counts click in steps; note numbers, velocities and semitones stay smooth");
    check(shown("gate", "att", 1) == "1.0 ms" && shown("limit", "look", 2) == "2.0 ms", "short times in ms (" + shown("gate", "att", 1) + ")");
    check(shown("bhole", "hang", -90) == "off", "a level at the bottom says off");
  }

  {  // ---- the flat look draws no gradient and no blur in any picture of a device, standing still or while it plays
    struct Runs : SkPaintFilterCanvas {  // counts what runs from one colour into another
      using SkPaintFilterCanvas::SkPaintFilterCanvas;
      mutable int n = 0;
      bool onFilter(SkPaint& p) const override {
        n += p.getMaskFilter() || (p.getShader() && !p.getShader()->isAImage());
        return true;
      }
    };
    Rig r(500, 240);
    int night = 0, moving = 0;
    std::string bad;
    for (const char* theme : {"classic", "dark"}) {
      r.win.setTheme(theme);
      const bool flat = ui::flatLook();
      for (int inst = 0; inst < 2; ++inst) {
        for (auto& d : inst ? cat.instruments() : cat.effects()) {
          const DeviceState s = DeviceState::fresh(d, "d1");
          PicArgs a{d, s, d.color, r.win.theme()};
          a.text = &r.text;
          Runs c(r.surf->getCanvas());
          const InstPic* own = ownPic(d.type, d.inst);
          if (own) {
            const SkSize z = SkSize::Make(own->width, 202);
            own->paint(&c, z, a, PicUi());
            if (own->move) {
              Heard h;
              h.add({{48, .9f, .5f}}, 0);
              h.now = .08;
              h.report = madeReport(d.type, 0);
              a.heard = &h;
              own->move(&c, z, a, PicUi());
              ++moving;
            }
            a.heard = nullptr;
          } else drawPicture(&c, SkRect::MakeWH(196, 202), a);
          a.thumb = true;
          drawPicture(&c, SkRect::MakeWH(120, 80), a);  // its card in the browser
          if (flat && c.n) bad += " " + d.type + " " + std::to_string(c.n);
          if (!flat) night += c.n;
        }
      }
    }
    r.win.setTheme("classic");
    check(night > 100 && moving > 40 && bad.empty(), "the flat look has no gradient in a device's picture (" + std::to_string(night) + " in Orbit night, " + std::to_string(moving) + " drawn while they play):" + bad);
    check(ui::flatRun(0xff000000, 0xffffffff) == 0xff808080 && ui::flatRun(0x80ff0000, 0x00000000) == 0x40ff0000, "the one colour of a run lies in the middle, and a run into nothing keeps its colour");
  }

  {  // ---- the filters of 25 Dec 2026: only the dials of the chosen model are there; the Type and the Tone say where they stand
    auto shows = [](const char* type, const char* choice, const char* word, const char* dial) {
      Rig r(1600, 240);
      DeviceHost host;
      DeviceState s = DeviceState::fresh(*Catalog::get().fx(type), "d1");
      s.s[choice] = word;
      auto* p = r.root->add<DevicePanel>(*Catalog::get().fx(type), s, &host);
      r.settle();
      const View* v = p->dial(dial);
      if (!v) return false;
      for (; v && v != p; v = v->parent()) if (v->hidden()) return false;
      return true;
    };
    bool ok = true;
    for (const char* m : {"ladder", "svf12", "dial", "crunch", "switched", "ring"}) {
      const std::string w = m;
      ok = ok && shows("filter2", "model", m, "ty") == (w == "dial") && shows("filter2", "model", m, "dirt") == (w == "crunch" || w == "switched") && shows("filter2", "model", m, "mat") == (w == "ring") && shows("filter2", "model", m, "freq");
    }
    check(ok && shows("afilt", "type", "dial", "ty") && !shows("afilt", "type", "lp24", "ty"), "Filter and Auto Filter: Type, Dirt and Material stand there with their own model only");
    const ParamDef &ty = *cat.fx("filter2")->param("ty"), &tn = *cat.fx("util")->param("tone"), &mt = *cat.fx("filter2")->param("mat");
    check(ty.format(0) == "Low" && ty.format(33.3) == "Band" && ty.format(50) == "Band/High" && ty.format(100) == "Notch" && tn.format(0) == "Flat" && tn.format(-40) == "Darker 40" && tn.format(25) == "Thinner 25" && mt.format(0) == "Plate" && mt.format(100) == "Skin",
          "Type, Tone and Material say where they stand (" + ty.format(50) + ", " + tn.format(-40) + ", " + mt.format(40) + ")");
  }

  // ---- every panel
  int maxW = 0, worstOverflow = 0;
  double worstMs = 0;
  std::string worstName;
  for (int inst = 0; inst < 2; ++inst) {
    for (auto& d : inst ? cat.instruments() : cat.effects()) {
      Rig r(1600, 240);
      DeviceHost host;
      int changes = 0;
      host.changed = [&](const DeviceState&, const std::string&) { ++changes; };
      host.remotesView = [](const std::string&) { return std::pair<bool, int>(false, 0); };
      host.setRemotesView = [](const std::string&, bool, int) {};
      auto t0 = std::chrono::steady_clock::now();
      auto* p = r.root->add<DevicePanel>(d, DeviceState::fresh(d, "d1"), &host);
      r.settle();
      double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
      if (ms > worstMs) { worstMs = ms; worstName = d.type; }
      std::string tag = (inst ? "inst-" : "fx-") + d.type;
      SkRect box = p->winRect();
      maxW = std::max(maxW, (int)box.width());
      SkRect pic = p->picture()->winRect();
      const InstPic* ip = ownPic(d.type, inst);
      check(std::fabs(pic.width() - (d.type == "eq" ? 440 : inst && d.type == "grid" ? 640 : ip ? ip->width : 196)) < 0.5f && std::fabs(pic.height() - 202) < 0.5f, tag + ": picture keeps its size");
      check(pic.left() < box.left() + 40, tag + ": picture on the left (after the side rail)");
      bool ok = true;
      std::string uneven;  // the show / hide pair stands on the preset box's lines (Ilja, 24 Dec 2026)
      auto pair = [&](const std::string& when) {
        SkRect two = SkRect::MakeEmpty(), box = two;
        std::function<void(View*)> go = [&](View* v) {
          if (v->hidden()) return;
          if (v->describe() == "twin button") two = v->winRect();
          if (v->tip.rfind("Presets: click", 0) == 0) box = v->parent()->winRect();  // the box holds the arrows too
          for (auto& k : v->children()) go(k.get());
        };
        go(p);
        if (two.isEmpty() || box.isEmpty() || std::fabs(two.top() - box.top()) > 0.01f || std::fabs(two.bottom() - box.bottom()) > 0.01f)
          uneven += " " + when + " (" + std::to_string(two.top()) + " to " + std::to_string(two.bottom()) + ", preset box " + std::to_string(box.top()) + " to " + std::to_string(box.bottom()) + ")";
      };
      for (int t = 0; t < p->tabCount(); ++t) {
        p->selectTab(t);
        r.settle();
        pair("tab " + std::to_string(t));
        std::string bad;
        if (!inside(p, p->winRect(), bad)) {
          ok = false;
          ++worstOverflow;
          std::printf("     %s tab %d: %s spills out of the panel\n", tag.c_str(), t, bad.c_str());
        }
        if (t == 0 || p->tabCount() > 1)
          r.png(out + "/devices/" + tag + (t ? "-tab" + std::to_string(t + 1) : "") + ".png",
                SkIRect::MakeXYWH(0, 0, std::min(1600, (int)box.right() + 10), 240));
      }
      check(uneven.empty(), tag + ": the show / hide buttons are as high as the preset box, on the same lines" + uneven);
      {  // no dial cuts its number short, wherever it stands
        std::string cut;
        std::function<void(View*)> go = [&](View* v) {
          if (v->hidden()) return;
          if (v->describe().rfind("dial", 0) == 0 && !v->children().empty()) {
            const ui::Label* said = v->children()[0]->asLabel();
            const std::string name = " " + (said ? said->text() : "?") + " (";
            for (auto& k : v->children())
              if (const ui::Label* l = k->asLabel(); l && !k->hidden() && l->cut() && cut.find(name) == std::string::npos) cut += name + l->text() + ", " + std::to_string((int)k->bounds().width()) + " wide)";
          } else for (auto& k : v->children()) go(k.get());
        };
        const DeviceState was = p->state();
        for (int i = 0; i <= 8; ++i) {
          DeviceState s = was;
          for (auto& q : d.params) s.v[q.k] = q.fromNorm(i / 8.f);
          p->setState(s);
          for (int t = 0; t < p->tabCount(); ++t) { p->selectTab(t); r.settle(1); go(p); }
        }
        p->setState(was);
        if (!cut.empty()) std::printf("     %s cuts%s\n", tag.c_str(), cut.c_str());
        check(cut.empty(), tag + ": every dial shows its whole number");
      }
      p->selectTab(0);
      check(ok, tag + ": every tab fits inside the panel");
      check(box.width() < 1500, tag + ": panel width " + std::to_string((int)box.width()));
      if (!d.presets.empty()) {
        p->applyPreset((int)d.presets.size() - 1);
        check(p->state().preset == d.presets.back().id && changes > 0, tag + ": preset applies");
      }
      const std::string first = p->remotes()[0].s[0];
      if (first.empty()) continue;  // no dials to map
      auto many = p->state();
      many.rc = p->remotes();
      many.rc[0].name = "A page with quite a long name";
      while (many.rc.size() < 8) many.rc.push_back({"Page", {}});
      p->setState(many);
      p->showRemotes(true);
      r.settle();
      std::string bad;
      check(p->remoteDial(0) && p->picture()->hidden() && inside(p, p->winRect(), bad), tag + ": Remote Controls fit, 8 pages too " + bad);
      p->remoteDial(0)->setValue(0.8f, true);
      const ui::ValueView* own = p->dial(first);
      if (!own) own = p->slider(first);
      check(own && std::fabs(own->value() - p->remoteDial(0)->value()) < 1e-5, tag + ": a remote turns the device's " + first);
      {  // a value the layout made a one-line slider is remote-controlled like a dial (24 Dec 2026)
        std::string dead;
        int lines = 0;
        for (auto& q : d.params) {
          const ui::Slider* sl = p->slider(q.k);
          if (!sl) continue;
          ++lines;
          auto one = p->state();
          one.rc.assign(1, {"Lines", {}});
          one.rc[0].s[0] = q.k;
          p->setState(one);
          r.settle(2);
          ui::Dial* rd = p->remoteDial(0);
          const float to = sl->value() > .5f ? 0.f : 1.f;
          if (rd) rd->setValue(to, true);
          sl = p->slider(q.k);
          if (!rd || !sl || std::fabs(sl->value() - to) > 1e-5 || std::fabs(p->state().get(d, q.k) - q.fromNorm(to)) > 1e-3 * (q.hi - q.lo)) dead += " " + q.k;
        }
        if (lines) check(dead.empty(), tag + ": its " + std::to_string(lines) + " sliders answer a remote" + dead);
      }
      if (d.type == "eq" || d.type == "comp") r.png(out + "/devices/" + tag + "-remotes.png", SkIRect::MakeXYWH(0, 0, 1200, 240));
    }
  }
  std::printf("     widest panel %d pt, slowest build %.1f ms (%s), overflowing tabs %d\n", maxW, worstMs, worstName.c_str(), worstOverflow);

  instPresets();
  instSettings();
  {
    auto say = [](bool ok, const std::string& what) { check(ok, what); };
    mainDialChecks(say);
    diceChecks(say);
    padSlideChecks(say);
  }
  touchPictures(out);
  turnWaves(out);
  bothWaves(out);
  ballisticMoves(out);

  // ---- interaction on the Compressor
  {
    Rig r(1200, 260);
    DeviceHost host;
    std::string last;
    bool removed = false, mods = false;
    host.changed = [&](const DeviceState&, const std::string& k) { last = k; };
    host.remove = [&](const std::string&) { removed = true; };
    host.modulators = [&](const std::string&) { mods = true; };
    {  // a parameter as a one-line slider (the Hall's diffusion) does what a dial does
      const DeviceDef* hd = cat.fx("hall");
      int touched = 0, let = 0, menus = 0;
      auto oldTouch = host.touch;
      auto oldMenu = host.knobMenu;
      host.touch = [&](const DeviceState&, const std::string& k, int what) { if (k == "diff") { touched += what == 0; let += what == 2; } };
      host.knobMenu = [&](const DeviceState&, const std::string& k, SkPoint) { menus += k == "diff"; };
      host.remotesView = [](const std::string&) { return std::pair<bool, int>(false, 0); };
      host.setRemotesView = [](const std::string&, bool, int) {};
      auto* hp = r.root->add<DevicePanel>(*hd, DeviceState::fresh(*hd, "h1"), &host);
      r.settle();
      ui::Slider* sl = hp->slider("diff");
      check(sl != nullptr && hp->dial("diff") == nullptr, "hall: the diffusion is a one-line slider");
      if (sl) {
        check(sl->bounds().height() <= 19 && sl->name() == hd->param("diff")->label, "slider: one line with the parameter's name");
        const double was = hp->state().get(*hd, "diff");
        check(std::fabs(sl->value() - (float)hd->param("diff")->toNorm(was)) < 1e-4, "slider: stands at the parameter's value");
        last.clear();
        const SkRect w = sl->winRect();
        r.drag({w.left() + sl->bar().left() + 6, w.centerY()}, {w.right() - 10, w.centerY()});  // on its bar: a press on the name moves nothing
        check(hp->state().get(*hd, "diff") > was && last == "diff", "slider: dragging it changes the value");
        check(touched == 1 && let == 1, "slider: the hand taking it and letting go is told (automation Touch)");
        r.win.pointer({PointerEvent::Down, w.centerX(), w.centerY(), 1, 1, 0});
        r.win.pointer({PointerEvent::Up, w.centerX(), w.centerY(), 1, 1, 0});
        check(menus == 1, "slider: right-click opens the parameter's menu");
        int seen = 0;
        hp->eachDial([&](const std::string& k, const ui::View* v) { seen += k == "diff" && v == sl; });
        check(seen == 1, "slider: a modulator finds it like a dial");
        // a Remote Control mapped to it turns it, follows it, and can be mapped to it by a click
        auto st = hp->state();
        st.rc = hp->remotes();
        st.rc[0].s[0] = "diff";
        hp->setState(st);
        hp->showRemotes(true);
        r.settle();
        ui::Dial* rd = hp->remoteDial(0);
        check(rd && std::fabs(rd->value() - sl->value()) < 1e-5, "slider: its Remote Control stands where it stands");
        touched = let = 0;
        if (rd) { rd->onPress(); rd->setValue(0.3f, true); rd->onRelease(); }
        check(std::fabs(sl->value() - 0.3f) < 1e-5 && std::fabs(hd->param("diff")->toNorm(hp->state().get(*hd, "diff")) - 0.3) < 1e-4, "slider: the Remote Control turns it");
        check(touched == 1 && let == 1, "slider: the Remote Control tells of the hand too");
        hp->mapRemote(1);
        r.settle();
        const SkRect lw = sl->winRect();
        r.click({lw.centerX(), lw.centerY()});
        r.settle();
        check(hp->remotes()[0].s[1] == "diff", "slider: a click maps a Remote Control to it");
      }
      r.root->removeChild(hp);
      {
        const DeviceDef* ld = cat.fx("limit");  // three dials and two sliders
        auto* lp = r.root->add<DevicePanel>(*ld, DeviceState::fresh(*ld, "h3"), &host);
        const auto pages = lp->remotes();
        int onPage = 0;
        for (auto& k : pages[0].s) onPage += !k.empty() && lp->slider(k);
        check(onPage == 2 && lp->dial(pages[0].s[0]), "remotes: the first page holds the dials, then the sliders (" + std::to_string(onPage) + ")");
        r.root->removeChild(lp);
      }
      host.touch = oldTouch;
      host.knobMenu = oldMenu;
      host.remotesView = nullptr;
      host.setRemotesView = nullptr;
      r.settle();
    }
    const DeviceDef* d = cat.fx("comp");
    auto* p = r.root->add<DevicePanel>(*d, DeviceState::fresh(*d, "c1"), &host);
    r.settle();
    host.panelOf = [p](const std::string&) { return p; };
    ui::Dial* thr = p->dial("threshold");
    check(thr != nullptr, "comp: threshold dial");
    double before = p->state().get(*d, "threshold");
    r.frame();
    r.drag(mid(thr), {mid(thr).x(), mid(thr).y() - 60});
    check(p->state().get(*d, "threshold") > before && last == "threshold", "comp: dragging the dial changes the value");
    check(r.win.stats().dirtyShare < 0.35, "comp: a dial drag redraws only part of the window (" +
          std::to_string((int)(r.win.stats().dirtyShare * 100)) + " %)");
    {  // while it turns: the change inside the ring, ticks under the value; both go when it is let go
      ui::Dial* ratio = p->dial("ratio");
      const SkPoint at = mid(ratio);
      const double was = p->state().get(*d, "ratio");
      r.win.pointer({PointerEvent::Move, at.x(), at.y(), 0, 1, 0});
      r.win.pointer({PointerEvent::Down, at.x(), at.y(), 0, 1, 0});
      r.frame();
      check(ratio->turned().empty(), "dial: no number before it moves");
      for (int i = 1; i <= 20; ++i) { r.win.pointer({PointerEvent::Move, at.x(), at.y() - i * 1.5f, 0, 1, 0}); r.frame(); }
      check(ratio->turned().size() > 1 && ratio->turned()[0] == '+', "dial: the change shows while it turns (" + ratio->turned() + ")");
      r.png(out + "/dial-turning.png", SkIRect::MakeWH(1200, 260));
      r.win.pointer({PointerEvent::Up, at.x(), at.y() - 30, 0, 1, 0});
      for (int i = 0; i < 40; ++i) r.frame();
      const uint64_t drawn = r.win.stats().framesDrawn;
      for (int i = 0; i < 10; ++i) r.frame();
      check(r.win.stats().framesDrawn == drawn, "dial: nothing runs on after it is let go");
      ScrollEvent up;
      up.x = at.x(); up.y = at.y(); up.dy = 10;
      const float v0 = ratio->value();
      r.win.scroll(up);
      check(ratio->value() > v0, "dial: the wheel turned up means more");
      check(p->state().get(*d, "ratio") > was, "dial: and the value went up");
      check(ui::Dial::change("1.20 kHz", "2.80 kHz") == "+1.6k" && ui::Dial::change("950 Hz", "1.20 kHz") == "+250" &&
                ui::Dial::change("\xE2\x88\x92" "6.0 dB", "\xE2\x88\x92" "9.5 dB") == "\xE2\x88\x92" "3.5" && ui::Dial::change("20 %", "65 %") == "+45" &&
                ui::Dial::change("Off", "Slow").empty() && ui::Dial::change("0 %", "12 %").empty(),
            "dial: the change in short");
      // the ruler under it: marks at round values, exactly where the dial says them
      auto exact = [&](ui::Dial* dl, const std::string& what) {
        bool right = true;
        int longs = 0;
        for (const ui::RulerMark& m : dl->ruler()) {
          const ui::TypedNumber n = ui::readNumber(dl->format(m.t));
          right = right && n.ok && std::fabs(n.v - m.n) <= std::max(0.051, std::fabs(m.n) * 0.006);
          longs += m.size == 2;
        }
        check(right && longs >= 2 && (int)dl->ruler().size() > longs, what + ": " + std::to_string(dl->ruler().size()) + " marks, " + std::to_string(longs) + " long ones, all at their values");
      };
      exact(ratio, "ruler: ratio");
      exact(thr, "ruler: threshold");
      auto sizeAt = [](const std::vector<ui::RulerMark>& m, double n) { for (const ui::RulerMark& q : m) if (std::fabs(q.n - n) < 1e-6) return q.size; return -1; };
      auto pct = [](float v) { return std::to_string((int)std::lround(v * 100)) + " %"; };
      const auto std1 = ui::rulerMarks(pct, 0, 120, false, 400), lead = ui::rulerMarks(pct, 0, 260, true, 400);
      check(std1.size() == 21 && sizeAt(std1, 50) == 2 && sizeAt(std1, 55) == 1 && sizeAt(std1, 60) == 2 && sizeAt(std1, 53) < 0, "ruler: long at 50 and 60, shorter at 55, none at 53");
      check(lead.size() == 101 && sizeAt(lead, 50) == 2 && sizeAt(lead, 55) == 1 && sizeAt(lead, 53) == 0, "ruler of a lead: a short one for each percent, too");
      const auto hz = ui::rulerMarks([](float v) { const double f = 20 * std::pow(1000, v); char b[24]; std::snprintf(b, sizeof b, f >= 1000 ? "%.2f kHz" : "%.0f Hz", f >= 1000 ? f / 1000 : f); return std::string(b); }, 0, 260, true, 400);
      check(sizeAt(hz, 100) == 2 && sizeAt(hz, 1000) == 2 && sizeAt(hz, 10000) == 2 && sizeAt(hz, 2000) >= 0 && sizeAt(hz, 1500) <= 1, "ruler: a frequency has the marks of a log ruler");
      const auto msStd = ui::rulerMarks([](float v) { const double f = std::pow(2000, v); char b[24]; std::snprintf(b, sizeof b, f < 9.95 ? "%.1f ms" : "%.0f ms", f); return std::string(b); }, 0, 120, false, 400);
      check(sizeAt(msStd, 1) == 2 && sizeAt(msStd, 10) == 2 && sizeAt(msStd, 100) == 2 && sizeAt(msStd, 1000) == 2 && sizeAt(msStd, 20) >= 0 && sizeAt(msStd, 50) >= 0, "ruler: and so has a time on a small dial: 1, 2, 5, 10");
      check(ui::rulerMarks([](float v) { return "C" + std::to_string((int)(v * 8)); }, 0, 120, false, 400).size() == 21, "ruler: names get a mark for each twentieth of the travel");
    }
    double r0 = p->state().get(*d, "ratio");
    double t0v = p->state().get(*d, "threshold");
    SkRect pr = p->picture()->winRect();
    // the Compressor's picture has grab points: the threshold on the bend of its curve, the ratio at the curve's end
    for (const char* id : {"thr", "ratio"})
      for (auto& h : p->picture()->handles())  // asked again: the curve's end moved with the threshold
        if (h.id == id) {
          const SkPoint at{pr.left() + h.x, pr.top() + h.y};
          r.drag(at, std::string(id) == "thr" ? SkPoint{at.x() - 30, at.y()} : SkPoint{at.x(), at.y() + 12});
        }
    std::printf("     comp picture: threshold %.1f -> %.1f, ratio %.2f -> %.2f\n", t0v, p->state().get(*d, "threshold"), r0, p->state().get(*d, "ratio"));
    check(p->state().get(*d, "threshold") < t0v && p->state().get(*d, "ratio") > r0, "comp: touching the picture moves threshold and ratio");
    check(designProblems(Catalog::get().effects(), Catalog::get().instruments()).empty(), "designed devices: every control has one place");
    for (auto& bad : designProblems(Catalog::get().effects(), Catalog::get().instruments())) std::printf("     %s\n", bad.c_str());
    {  // every grab point of an effect's own picture moves what it names, and keeps it inside the dial's range
      int pics = 0, grabs = 0, dead = 0, out = 0;
      for (auto& fx : Catalog::get().effects()) {
        const InstPic* ip = fxPic(fx.type);
        if (!ip || !ip->handles) continue;
        ++pics;
        const DeviceState s0 = DeviceState::fresh(fx, "t");
        std::vector<PicHandle> hs;
        ip->handles(fx, s0, SkSize::Make(ip->width, 216), PicUi{}, hs);
        for (auto& h : hs) {
          ++grabs;
          bool moved = false;
          for (SkPoint by : {SkPoint{-25, 0}, SkPoint{25, 0}, SkPoint{0, -25}, SkPoint{0, 25}}) {
            DeviceState s = s0;
            h.set(s, {h.x + by.x(), h.y + by.y()}, by);
            if (!h.part.empty() && !s.same(s0)) moved = true;  // a point of a curve or a step's bar moves a list, not a number
            for (auto& k : h.keys) {
              const ParamDef* q = fx.param(k);
              if (!q) {  // a number without a dial: the picture alone sets it
                auto of = [&](const DeviceState& t) { const auto it = t.v.find(k); return it == t.v.end() ? 1e9 : it->second; };
                moved = moved || of(s) != of(s0);
                continue;
              }
              const double v = s.get(fx, k);
              if (std::fabs(v - s0.get(fx, k)) > 1e-9) moved = true;
              if (v < q->lo - 1e-9 || v > q->hi + 1e-9) { ++out; std::printf("     %s %s: %s = %g outside %g..%g\n", fx.type.c_str(), h.id.c_str(), k.c_str(), v, q->lo, q->hi); }
            }
          }
          if (!moved) { ++dead; std::printf("     %s: grab point %s moves nothing\n", fx.type.c_str(), h.id.c_str()); }
        }
      }
      std::printf("     %d effect pictures of their own, %d grab points\n", pics, grabs);
      check(pics >= 8 && dead == 0 && out == 0, "effect pictures: every grab point moves its value and stays in range");
    }
    {  // the LFO Shaper's curve: a new device has one, a preset brings its own, the song keeps it, and a song without one stays so
      const DeviceDef* sh = Catalog::get().fx("shaper");
      const fm::Value made = sh ? newFx(*sh, "s1") : fm::Value();
      check(made.get("p").get("pts").size() == 17 && made.get("p").get("rsync").str() == "1 bar", "LFO Shaper: a new one has a curve the engine can play");
      const Preset* gate = nullptr;
      if (sh) for (auto& q : sh->presets) if (q.id == "g4") gate = &q;
      const fm::Value preset = gate ? newDevice(*sh, "s2", *gate) : fm::Value();
      const size_t gateN = gate && gate->lists.count("pts") ? gate->lists.at("pts").size() : 0;
      check(gateN >= 16 && preset.get("p").get("pts").size() == gateN, "LFO Shaper: a preset brings its own curve");
      auto shaperOf = [](const fm::Value& fx) {
        fm::ObjBuilder t;
        t.set(fm::key("fx"), fm::makeArr(std::vector<fm::Value>{fx}));
        for (auto& st : devicesOfTrack(t.build())) if (st.type == "shaper") return st;
        return DeviceState();
      };
      const DeviceState back = shaperOf(preset);
      check(gateN && back.nest.count("pts") && fm::equal(back.nest.at("pts"), gate->lists.at("pts")) && fxValue(preset, back).get("p").get("pts").size() == gateN, "LFO Shaper: the curve comes back from the song as it went in");
      const fm::Value bare = fm::objWith(made, fm::key("p"), fm::objWithout(made.get("p"), fm::key("pts")));
      const DeviceState none = shaperOf(bare);
      check(none.type == "shaper" && !none.nest.count("pts") && !fxValue(bare, none).get("p").find("pts"), "LFO Shaper: a song saved without a curve keeps none, so it sounds as it did");
      const InstPic* ip = fxPic("shaper");
      DeviceState e = sh ? DeviceState::fresh(*sh, "s3") : DeviceState();
      std::vector<std::string> keys;
      const SkSize z = SkSize::Make(ip ? ip->width : 236, 216);
      const bool added = ip && ip->twice && ip->twice(*sh, e, z, {70, 150}, keys);
      check(added && curveOf(e, "pts").size() == 4 && keys == std::vector<std::string>{"pts"}, "LFO Shaper: a double-click sets a new point");
      std::vector<PicHandle> hs;
      if (ip) ip->handles(*sh, e, z, PicUi{}, hs);
      const bool parts = !hs.empty() && std::all_of(hs.begin(), hs.end(), [](const PicHandle& h) { return h.part == "pts"; });
      keys.clear();
      const bool gone = ip && ip->twice && ip->twice(*sh, e, z, {70, 150}, keys);
      check(parts && gone && curveOf(e, "pts").size() == 3, "LFO Shaper: every point is a grab point of the curve, and a double-click on one takes it away");
    }
    {  // Colony's cells, Habit's kept notes, Metro's map: drawn with the pointer, saved with the song
      auto kept = [](const DeviceDef& d, const DeviceState& e, const char* list) { return fxValue(newFx(d, "o1"), e).get("p").get(list); };
      std::vector<std::string> keys;
      std::vector<PicHandle> hs;
      if (const DeviceDef* d = Catalog::get().fx("colny"); d && fxPic("colny")) {
        const InstPic* ip = fxPic("colny");
        const SkSize z = SkSize::Make(ip->width, 216);
        DeviceState e = DeviceState::fresh(*d, "o1");
        check(newFx(*d, "o1").get("p").get("cells").size() == 16 && fm::equal(kept(*d, e, "cells"), d->presets[0].lists.at("cells")), "Colony: a new one has its first preset's cells");
        e.nest["cells"] = fm::makeArr(std::vector<fm::Value>(16, fm::Value::num(0)));
        auto on = [&] { int n = 0; for (size_t i = 0; i < 16; ++i) n += __builtin_popcount((unsigned)kept(*d, e, "cells").at(i).num()); return n; };
        PicHandle h;
        const float y = 100;
        const bool took = ip->press(*d, e, z, {20, y}, h) && h.now && h.part == "cells";
        if (took) { h.set(e, {20, y}, {0, 0}); h.set(e, {120, y}, {100, 0}); }
        const int row = on();
        PicHandle back;
        if (took && ip->press(*d, e, z, {20, y}, back)) { back.set(e, {20, y}, {0, 0}); back.set(e, {120, y}, {100, 0}); }
        check(took && row >= 6 && row <= 8 && on() == 0, "Colony: a stroke draws a row of cells without gaps, the same stroke again rubs it out");
        for (const char* id : {"rnd", "clr", "rnd"}) { keys.clear(); ip->tool(*d, e, id, keys); }
        check(on() >= 6 && keys == std::vector<std::string>{"cells"}, "Colony: Random brings other cells");
      }
      if (const DeviceDef* d = Catalog::get().fx("nhab"); d && fxPic("nhab")) {
        const InstPic* ip = fxPic("nhab");
        const SkSize z = SkSize::Make(ip->width, 216);
        DeviceState e = DeviceState::fresh(*d, "o2");
        ip->handles(*d, e, z, PicUi{}, hs);
        const SkPoint p = hs.size() == 8 ? SkPoint{hs[2].x, hs[2].y} : SkPoint{};
        keys.clear();
        const bool pinned = ip->tap(*d, e, z, p, keys) && kept(*d, e, "pins").at(2).num() != 0;
        const bool freed = ip->tap(*d, e, z, p, keys) && kept(*d, e, "pins").at(2).num() == 0;
        check(hs.size() == 8 && hs[2].part == "pins" && pinned && freed, "Habit: a click keeps a note, the next one lets it go");
      }
      if (const DeviceDef* d = Catalog::get().fx("nmet"); d && fxPic("nmet")) {
        const InstPic* ip = fxPic("nmet");
        const SkSize z = SkSize::Make(ip->width, 216);
        DeviceState e = DeviceState::fresh(*d, "o3");
        const size_t st = kept(*d, e, "stations").size(), ln = kept(*d, e, "lines").size();
        hs.clear();
        ip->handles(*d, e, z, PicUi{}, hs);
        SkPoint empty{};
        for (float x = 30; x < z.width() - 30; x += 10) for (float y = 40; y < 190; y += 10)
          if (std::all_of(hs.begin(), hs.end(), [&](const PicHandle& h) { return SkPoint::Distance({h.x, h.y}, {x, y}) > 24; })) empty = {x, y};
        const bool added = ip->twice(*d, e, z, empty, keys) && kept(*d, e, "stations").size() == st + 3 && kept(*d, e, "lines").size() == ln + 6;
        const bool gone = ip->twice(*d, e, z, empty, keys) && kept(*d, e, "stations").size() == st;
        const double h0 = kept(*d, e, "stations").at(2).num();
        keys.clear();
        const bool up = ip->tap(*d, e, z, {hs.at(0).x, hs.at(0).y}, keys) && kept(*d, e, "stations").at(2).num() == h0 + 1;
        check(st == 24 && hs[0].part == "stations" && added && gone && up, "Metro: a new map has eight stations; a double-click adds one with two lines or takes it away, a click raises it");
      }
    }
    {  // the other effects whose sound is a list in the song: none of them may be dropped on the way (they did nothing before)
      auto first = [](const fm::Value& fx) {
        fm::ObjBuilder t;
        t.set(fm::key("fx"), fm::makeArr(std::vector<fm::Value>{fx}));
        auto L = devicesOfTrack(t.build());
        return L.empty() ? DeviceState() : L[0];
      };
      auto presetOf = [](const DeviceDef* d, const char* id) -> const Preset* {
        if (d) for (auto& q : d->presets) if (q.id == id) return &q;
        return nullptr;
      };
      const SkSize z236 = SkSize::Make(236, 216);
      // Volume Shaper
      const DeviceDef* vs = Catalog::get().fx("ftvs");
      const fm::Value vs0 = vs ? newFx(*vs, "v1") : fm::Value();
      check(vs0.get("p").get("pts").size() == 3 && vs0.get("p").get("cyc").str() == "1/4", "Volume Shaper: a new one ducks on every beat");
      const Preset* kshort = presetOf(vs, "kshort");
      check(kshort && newDevice(*vs, "v2", *kshort).get("p").get("pts").size() == 3, "Volume Shaper: a preset brings its curve");
      const InstPic* vp = fxPic("ftvs");
      std::vector<PicHandle> hs;
      if (vp && vs) vp->handles(*vs, DeviceState::fresh(*vs, "v3"), z236, PicUi{}, hs);
      check(hs.size() >= 3 && hs[0].part == "pts", "Volume Shaper: the points of its curve are grab points");
      // Multi Shaper: four curves, the picture edits the chosen one
      const DeviceDef* ms = Catalog::get().fx("ftms");
      const fm::Value ms0 = ms ? newFx(*ms, "m1") : fm::Value();
      check(ms0.get("p").get("pts_flt").size() == 3 && ms0.get("p").get("on_flt").boolean() && !ms0.get("p").get("on_pan").boolean(), "Multi Shaper: a new one sweeps the filter, the other curves wait");
      const Preset* fdn = presetOf(ms, "fdn");
      const fm::Value msP = fdn ? newDevice(*ms, "m2", *fdn) : fm::Value();
      check(msP.get("p").get("pts_flt").size() == 2 && msP.get("p").get("pts_pan").size() == 2 && msP.get("p").get("pts_wid").size() == 2 && msP.get("p").get("pts_crs").size() == 2,
            "Multi Shaper: a preset brings its four curves");
      const InstPic* mp = fxPic("ftms");
      DeviceState me = ms ? DeviceState::fresh(*ms, "m3") : DeviceState();
      me.s["tg"] = "pan";
      std::vector<std::string> keys;
      const bool mAdd = mp && mp->twice && mp->twice(*ms, me, z236, {118, 60}, keys);
      hs.clear();
      if (mp && ms) mp->handles(*ms, me, z236, PicUi{}, hs);
      check(mAdd && keys == std::vector<std::string>{"pts_pan"} && curveOf(me, "pts_pan").size() == 3 && curveOf(me, "pts_flt").size() == 2 && !hs.empty() && hs[0].part == "pts_pan",
            "Multi Shaper: the picture draws the curve chosen beside it, and leaves the others");
      const DeviceState meBack = first(fxValue(ms0, me));
      check(curveOf(meBack, "pts_pan").size() == 3 && std::fabs(curveOf(meBack, "pts_pan")[0][1] - .5) < 1e-9, "Multi Shaper: a curve drawn for the first time starts flat in the middle and comes back from the song");
      // Step FX
      const DeviceDef* sf = Catalog::get().fx("ftsf");
      const fm::Value sf0 = sf ? newFx(*sf, "f1") : fm::Value();
      check(sf0.get("p").get("steps").size() == 16 && sf0.get("p").get("steps").at(12).get("t").num() == 1 && sf0.get("p").get("steps").at(11).get("t").num() == 0,
            "Step FX: a new one stutters on the bar's last four steps");
      const Preset* st2 = presetOf(sf, "st2");
      check(st2 && newDevice(*sf, "f2", *st2).get("p").get("steps").at(4).get("t").num() == 1, "Step FX: a preset brings its steps");
      const InstPic* sp = fxPic("ftsf");
      DeviceState se = sf ? DeviceState::fresh(*sf, "f3") : DeviceState();
      const SkSize zs = SkSize::Make(sp ? sp->width : 260, 216);
      const float cw = (zs.width() - 10 - 56) / 16, rh = (zs.height() - 12 - 26) / 4;
      const SkPoint cell{56 + 4.5f * cw, 26 + 2.5f * rh};  // the fifth step, in the third row: Gate
      keys.clear();
      const bool tapped = sp && sp->tap && sp->tap(*sf, se, zs, cell, keys);
      const fm::Value sfT = sf ? fxValue(sf0, se) : fm::Value();
      hs.clear();
      if (sp && sf) sp->handles(*sf, se, zs, PicUi{}, hs);
      check(tapped && keys == std::vector<std::string>{"steps"} && sfT.get("p").get("steps").at(4).get("t").num() == 3 && hs.size() == 2 && hs[0].part == "steps",
            "Step FX: a click in a row gives the step that row's effect, and its bar is a grab point");
      if (!hs.empty()) hs[0].set(se, {hs[0].x, hs[0].y - 12}, {0, -12});
      const double amt = sf ? fxValue(sf0, se).get("p").get("steps").at(4).get("a").num() : 0;
      const bool again = sp && sp->tap && sp->tap(*sf, se, zs, cell, keys);
      check(amt > .7 && again && fxValue(sf0, se).get("p").get("steps").at(4).get("t").num() == 0, "Step FX: the bar pulled up is more of it, and a second click takes the effect away");
      {  // a press in the middle of a lit step's bar takes hold of it
        DeviceState q = sf ? DeviceState::fresh(*sf, "f4") : DeviceState();
        keys.clear();
        if (sp && sp->tap) sp->tap(*sf, q, zs, cell, keys);
        PicHandle held;
        const bool took = sp && sp->press && sp->press(*sf, q, zs, {cell.x(), cell.y() + 6}, held);
        if (took) held.set(q, {cell.x(), cell.y() + 6 - 9}, {0, -9});
        const fm::Value st = sf ? fxValue(sf0, q).get("p").get("steps").at(4) : fm::Value();
        PicHandle none_;
        check(took && held.click && st.get("t").num() == 3 && st.get("a").num() > .75 && st.get("a").num() < 1 && !sp->press(*sf, q, zs, {cell.x() + cw, cell.y()}, none_),
              "Step FX: a press inside a lit step's bar pulls it from where it stands, and the step stays; an unlit step is a click");
      }
      {  // "bands" is a list in the EQ, but a number and a switch here
        const DeviceDef *vd = Catalog::get().fx("vocoder"), *td = Catalog::get().fx("trans");
        DeviceState vs = vd ? DeviceState::fresh(*vd, "v1") : DeviceState(), tr = td ? DeviceState::fresh(*td, "t1") : DeviceState();
        vs.v["bands"] = 12;
        tr.s["bands"] = "1";
        const DeviceState v2 = vd ? first(fxValue(newFx(*vd, "v1"), vs)) : vs, t2 = td ? first(fxValue(newFx(*td, "t1"), tr)) : tr;
        check(vd && td && v2.v.at("bands") == 12 && t2.s.count("bands") && t2.s.at("bands") == "1", "Vocoder and Transient Shaper: Bands comes back from the song");
      }
      {  // the song keeps no preset name for an effect: it is found again by the settings
        int all = 0, found = 0, other = 0, own = 0;
        std::string lost;
        for (auto& d : Catalog::get().effects()) {
          if (d.inst || d.plug()) continue;
          for (auto& q : d.presets) {
            ++all;
            const DeviceState back = first(newDevice(d, "p1", q));
            std::string n = presetLike(d, back);
            for (auto& e : d.presets) if (e.id == n && (e.name == q.name || (e.num == q.num && e.text == q.text))) n = q.id;  // listed twice: either one
            if (n == q.id) ++found;
            else if (!n.empty()) ++other, lost += " " + d.type + ":" + q.id + "=" + n;
            else lost += " " + d.type + ":" + q.id;
          }
          if (!d.presets.empty() && !d.params.empty()) {
            DeviceState s = first(newDevice(d, "p1", d.presets[0]));
            for (auto& p : d.params) if (d.presets[0].num.count(p.k)) { s.v[p.k] = s.get(d, p.k) == p.hi ? p.lo : p.hi; if (presetLike(d, s) == d.presets[0].id) ++own; break; }
          }
        }
        {  // a newly added effect is its start preset, settings and lists, and says so
          int starts = 0;
          std::string off;
          for (auto& d : Catalog::get().effects()) {
            if (d.inst || d.plug() || d.startId.empty()) continue;
            const auto p = std::find_if(d.presets.begin(), d.presets.end(), [&](const Preset& q) { return q.id == d.startId; });
            const bool there = p != d.presets.end();
            const DeviceState n = first(newFx(d, "n1"));
            bool same = there && fm::equal(newFx(d, "n1").get("p"), newDevice(d, "n1", *p).get("p"));
            if (there) for (auto& [k, x] : p->num) if (d.param(k)) same = same && std::fabs(n.get(d, k) - std::clamp(x, d.param(k)->lo, d.param(k)->hi)) < 1e-6 * std::max(1., std::fabs(x));
            if (there) for (auto& [k, x] : p->text) if (d.choice(k) && !d.choice(k)->check) same = same && n.s.count(k) && n.s.at(k) == x;
            ++starts;
            if (!same || presetLike(d, n).empty()) off += " " + d.type;
          }
          check(starts >= 60 && off.empty(), "a new effect starts on the preset it was designed to start on (" + std::to_string(starts) + ");" + off);
          const DeviceDef *tr = Catalog::get().fx("trans"), *ps = Catalog::get().fx("pshift"), *rm = Catalog::get().fx("rmat");
          const fm::Value t0 = newFx(*tr, "n1").get("p"), p0 = newFx(*ps, "n2").get("p"), r0 = newFx(*rm, "n3").get("p");
          check(t0.get("attack").num() == 60 && p0.get("pitch").num() == 12 && r0.get("mode").str() == "Effect" && r0.get("exc").str() == "Audio",
                "a new Transient Shaper, Pitch & Formant and Resonant Matter are heard at once");
        }
        std::printf("presets found by their settings: %d of %d, %d under another name;%s\n", found, all, other, lost.c_str());
        check(all > 1000 && found + other == all && other <= 4 && own == 0, "an effect's preset name is found again from the song, and goes when a dial of it is turned");
      }
      fm::Value bare = sf ? fm::objWith(sf0, fm::key("p"), fm::objWithout(sf0.get("p"), fm::key("steps"))) : fm::Value();
      const DeviceState none = first(bare);
      check(none.type == "ftsf" && !none.nest.count("steps") && !fxValue(bare, none).get("p").find("steps"), "Step FX: a song saved without steps keeps none");
      // Tape Stop
      const DeviceDef* ts = Catalog::get().fx("tstop");
      const fm::Value ts0 = ts ? newFx(*ts, "t1") : fm::Value();
      check(ts0.get("p").get("steps").size() == 16 && ts0.get("p").get("steps").at(3).num() == 1 && ts0.get("p").get("rate").str() == "1/4" && ts0.get("p").get("steps").at(2).num() == 0, "Tape Stop: a new one stops the tape over the bar's last beat");
      const InstPic* tp = fxPic("tstop");
      DeviceState te = ts ? DeviceState::fresh(*ts, "t2") : DeviceState();
      const SkSize zt = SkSize::Make(tp ? tp->width : 196, 216);
      keys.clear();
      const bool tTap = tp && tp->tap && tp->tap(*ts, te, zt, {10 + (zt.width() - 20) / 32, zt.height() - 15}, keys);
      const DeviceState teBack = ts ? first(fxValue(ts0, te)) : DeviceState();
      check(tTap && keys == std::vector<std::string>{"steps"} && teBack.nest.count("steps") && teBack.nest.at("steps").at(0).num() == 1 && teBack.nest.at("steps").at(15).num() == 1,
            "Tape Stop: a click on a step lights it, and the song keeps the row");
      // Black Hole: the second state of a preset that morphs
      const DeviceDef* bh = Catalog::get().fx("bhole");
      const Preset* withB = nullptr;
      const Preset* noB = nullptr;
      if (bh) for (auto& q : bh->presets) { if (q.lists.count("b") && !withB) withB = &q; if (!q.lists.count("b") && !noB) noB = &q; }
      const fm::Value bhP = withB ? newDevice(*bh, "b1", *withB) : fm::Value();
      check(withB && bhP.get("p").get("b").isObj(), "Black Hole: a preset with a second state brings it");
      if (noB && withB) {
        DeviceState be = first(bhP);
        be.apply(*bh, *noB);
        check(!fxValue(bhP, be).get("p").find("b"), "Black Hole: a preset without a second state leaves none behind");
      }
      // ---- controls the engines always read and the app never offered (tools/native-lab/fx_controls_more.py)
      auto withP = [](const fm::Value& fx, const char* k, const fm::Value& x) { return fm::objWith(fx, fm::key("p"), fm::objWith(fx.get("p"), fm::key(k), x)); };
      // Chord: the chord is a list of notes
      const DeviceDef* ch = Catalog::get().fx("chord");
      const fm::Value ch0 = ch ? newFx(*ch, "c1") : fm::Value();
      const fm::Value chN = ch0.get("p").get("notes");
      check(chN.size() == 3 && chN.at(0).num() == 0 && chN.at(1).num() == 4 && chN.at(2).num() == 7, "Chord: a new one plays a major chord");
      const Preset* min7 = presetOf(ch, "min7");
      const fm::Value chP = min7 ? newDevice(*ch, "c2", *min7).get("p").get("notes") : fm::Value();
      check(ch && ch->presets.size() >= 36 && chP.size() == 4 && chP.at(1).num() == 3 && chP.at(3).num() == 10, "Chord: 36 presets, and a preset brings its notes");
      const InstPic* cp = fxPic("chord");
      DeviceState ce = ch ? DeviceState::fresh(*ch, "c3") : DeviceState();
      const SkSize zc = SkSize::Make(cp ? cp->width : 236, 216);
      const float ccw = (zc.width() - 10 - 34) / 12, crh = (zc.height() - 12 - 28) / 3;
      keys.clear();
      const bool cAdd = cp && cp->tap && cp->tap(*ch, ce, zc, {34 + .5f * ccw, 28 + .5f * crh}, keys);  // the first key of the top row: an octave up
      const fm::Value chT = ch ? fxValue(ch0, ce).get("p").get("notes") : fm::Value();
      check(cAdd && keys == std::vector<std::string>{"notes"} && chT.size() == 4 && chT.at(3).num() == 12, "Chord: a click on a key of the picture puts that note into the chord");
      const bool cOut = cp && cp->tap && cp->tap(*ch, ce, zc, {34 + .5f * ccw, 28 + 1.5f * crh}, keys);  // the played note itself
      const fm::Value chO = ch ? fxValue(ch0, ce).get("p").get("notes") : fm::Value();
      check(cOut && chO.size() == 3 && chO.at(0).num() == 4, "Chord: a second click takes a note out, the played note too");
      const fm::Value chBare = ch ? fm::objWith(ch0, fm::key("p"), fm::objWithout(ch0.get("p"), fm::key("notes"))) : fm::Value();
      const DeviceState chNone = first(chBare);
      check(chNone.type == "chord" && !chNone.nest.count("notes") && !fxValue(chBare, chNone).get("p").find("notes"), "Chord: a song saved without notes keeps none");
      {  // Pitch Correction: the notes of its scale, or twelve picked by hand
        const DeviceDef* pc = Catalog::get().fx("pcorr");
        const InstPic* pp = fxPic("pcorr");
        const Preset* maj = presetOf(pc, "major");  // C major, Own notes off
        DeviceState pe = pc ? DeviceState::fresh(*pc, "p1") : DeviceState();
        const fm::Value p0 = pc ? newFx(*pc, "p1") : fm::Value();
        const SkSize zp = SkSize::Make(pp ? pp->width : 216, 202);
        auto put = [&](int note) { keys.clear(); return pp && pp->tap && pp->tap(*pc, pe, zp, {10 + (note + .5f) * (zp.width() - 18) / 12, zp.height() - 17}, keys); };
        auto lit = [&] {  // as the song keeps them: x and . from C up, "-" while the scale's are used
          const fm::Value p = fxValue(p0, pe).get("p");
          std::string o;
          if (p.get("cus").isBool() && !p.get("cus").boolean()) return std::string("-");
          for (size_t i = 0; i < p.get("mask").size(); ++i) o += p.get("mask").at(i).boolean() ? 'x' : '.';
          return o;
        };
        if (pc && maj) pe.apply(*pc, *maj);
        const std::string was = lit();
        const bool c1 = put(1);
        check(was == "-" && c1 && keys == std::vector<std::string>{"mask"} && lit() == "xxx.xx.x.x.x", "Pitch Correction: a click on a note adds it to those of the scale");
        check(put(0) && lit() == ".xx.xx.x.x.x" && put(0) && lit() == "xxx.xx.x.x.x", "Pitch Correction: clicks take a note out and in again");
        check(vshape::idle("pcorr", pe, "key") && vshape::idle("pcorr", pe, "scaleN"), "Pitch Correction: Key and Scale wait while own notes are used");
        pe.s["cus"] = "0";
        check(!ownNotesPicked(*pc, pe, "c:cus") && lit() == "-" && !vshape::idle("pcorr", pe, "scaleN"), "Pitch Correction: Own notes off is the scale again");
        pe.s["cus"] = "1";
        check(!ownNotesPicked(*pc, pe, "c:cus") && lit() == "xxx.xx.x.x.x", "Pitch Correction: and on again the notes picked before");
        if (maj) pe.apply(*pc, *maj);
        pe.s["cus"] = "1";
        check(ownNotesPicked(*pc, pe, "c:cus") && lit() == "x.x.xx.x.x.x", "Pitch Correction: Own notes begins with the notes of the scale");
        keys.clear();
        check(pp && !pp->tap(*pc, pe, zp, {100, 90}, keys) && keys.empty(), "Pitch Correction: a click above the row is not a note");
        auto whole = [&](const char* t) {
          const DeviceDef* q = Catalog::get().fx(t);
          bool all = q && q->param("mix") && DeviceState::fresh(*q, "m").get(*q, "mix") == 100;
          if (q) for (auto& x : q->presets) all = all && x.num.count("mix") && x.num.at("mix") == 100;
          return all;
        };
        check(whole("pcorr") && whole("reson"), "Pitch Correction, Resonance Suppressor: Mix starts at 100 % and every preset has it");
      }
      {  // fx_pics3.cpp: the note effects whose picture is drawn on or clicked
        const DeviceDef* sq = Catalog::get().fx("nseq");
        const InstPic* qp = fxPic("nseq");
        DeviceState qe = sq ? DeviceState::fresh(*sq, "q1") : DeviceState();
        const SkSize zq = SkSize::Make(qp ? qp->width : 260, 202);
        const float qw = (zq.width() - 36) / 16, top = 32, low = zq.height() - 24;  // RowBox: one step; the highest pitch; no level
        auto qx = [&](int i) { return 26 + qw * (i + .5f); };
        PicHandle pen;
        const bool drawn = qp && qp->press && qp->press(*sq, qe, zq, {qx(0), top}, pen);
        if (drawn) { pen.set(qe, {qx(0), top}, {0, 0}); pen.set(qe, {qx(4), top}, {qx(4) - qx(0), 0}); }  // a fast move from the first step to the fifth
        bool row = drawn && pen.now && pen.keys.size() == 16;
        for (int i = 1; i <= 16 && row; ++i) row = i <= 5 ? qe.v["n" + std::to_string(i)] == 24 : qe.get(*sq, ("n" + std::to_string(i)).c_str()) != 24;
        check(row, "Step Sequencer: the pen draws every step it passes, also those a fast move jumps over");
        PicHandle lev;
        const bool soft = qp && qp->press && qp->press(*sq, qe, zq, {qx(2), low}, lev);
        if (soft) lev.set(qe, {qx(2), low}, {0, 0});
        check(soft && lev.id == "levels" && qe.v["v3"] == 0 && qe.v["n3"] == 24, "Step Sequencer: under the pitches it draws the levels, all the way down is a silent step");
        keys.clear();
        const bool back = qp && qp->twice && qp->twice(*sq, qe, zq, {qx(2), low}, keys);
        check(back && qe.v["v3"] == 100 && keys == std::vector<std::string>{"v3"}, "Step Sequencer: a double-click puts a step back");
        const DeviceDef *la = Catalog::get().fx("nlatch"), *mo = Catalog::get().fx("nmono");
        const InstPic *lp = fxPic("nlatch"), *mp1 = fxPic("nmono");
        const SkSize zn = SkSize::Make(196, 202);
        DeviceState le = la ? DeviceState::fresh(*la, "l1") : DeviceState(), me1 = mo ? DeviceState::fresh(*mo, "m1") : DeviceState();
        keys.clear();
        const bool lt = lp && lp->tap && lp->tap(*la, le, zn, {90, 160}, keys);
        check(lt && keys == std::vector<std::string>{"c:mode"} && fxValue(newFx(*la, "l1"), le).get("p").get("mode").str() == "toggle", "Latch: a click on the lower row picks it");
        check(lp && lp->tap && !lp->tap(*la, le, zn, {90, 10}, keys), "Latch: a click on the heading changes nothing");
        keys.clear();
        const bool m1 = mp1 && mp1->tap && mp1->tap(*mo, me1, zn, {90, 90}, keys), m2 = m1 && mp1->tap(*mo, me1, zn, {40, 180}, keys);
        const fm::Value mv = mo ? fxValue(newFx(*mo, "m1"), me1).get("p") : fm::Value();
        check(m2 && keys == std::vector<std::string>{"c:prio", "c:back"} && mv.get("prio").str() == "low" && !(mv.get("back").isBool() ? mv.get("back").boolean() : mv.get("back").str() == "1"), "Mono: a click picks the key that wins, and the box under them");
        // a time that is set to a note value takes the nearest one when it is dragged, and leaves the dial's ms alone
        const DeviceDef* nd = Catalog::get().fx("ndelay");
        const InstPic* np = fxPic("ndelay");
        DeviceState ne = nd ? DeviceState::fresh(*nd, "d1") : DeviceState();
        ne.s["sync"] = "1/8";
        const double was = nd ? ne.get(*nd, "ms") : 0;
        std::vector<PicHandle> hs;
        if (np) np->handles(*nd, ne, zn, PicUi(), hs);
        for (auto& h : hs) if (h.id == "ms") { h.set(ne, {h.x + 60, h.y}, {60, 0}); break; }
        check(!hs.empty() && ne.s["sync"] != "1/8" && ne.s["sync"] != "off" && ne.get(*nd, "ms") == was, "Note Delay: a note value moves to the next one, the dial stays (" + ne.s["sync"] + ")");
      }
      // Echo and Tape delay: the note value and ping-pong
      for (const char* ty : {"delay", "tdelay"}) {
        const DeviceDef* dl = Catalog::get().fx(ty);
        const std::string nm = ty;
        const fm::Value d0 = dl ? newFx(*dl, "d1") : fm::Value();
        check(dl && dl->choice("sync") && dl->choice("ping") && dl->choice("ping")->check && d0.get("p").get("sync").str() == (nm == "delay" ? "1/8" : "1/4 dotted") && d0.get("p").get("ping").isBool() && !d0.get("p").get("ping").boolean(),
              (nm + ": a new one starts on the beat as it was designed, with ping-pong off").c_str());
        const Preset* off = nullptr;
        const Preset* on = nullptr;
        if (dl) for (auto& q : dl->presets) {
          auto it = q.text.find("ping");
          if (it == q.text.end()) continue;
          if (it->second == "0" && !off) off = &q;
          if (it->second == "1" && !on) on = &q;
        }
        const fm::Value pOff = off ? newDevice(*dl, "d2", *off).get("p").get("ping") : fm::Value(), pOn = on ? newDevice(*dl, "d3", *on).get("p").get("ping") : fm::Value();
        check(off && on && pOff.isBool() && !pOff.boolean() && pOn.isBool() && pOn.boolean(), (nm + ": a preset switches ping-pong on or off as a real on/off, not as text").c_str());
        // a song of an older version: the text "0" from a preset. The Tape delay's engine plays that as on, the Echo's as off
        const DeviceState old = first(withP(d0, "ping", fm::Value::str("0")));
        const bool tape = nm == "tdelay";
        check(old.s.count("ping") && old.s.at("ping") == (tape ? "1" : "0"), (nm + ": an older song's ping-pong shows as it plays").c_str());
        const InstPic* ep = fxPic(ty);
        DeviceState es = dl ? DeviceState::fresh(*dl, "d4") : DeviceState();
        es.s["sync"] = "1/8";
        const double t0 = es.v.count("time") ? es.v.at("time") : -1;
        hs.clear();
        if (ep && dl) ep->handles(*dl, es, SkSize::Make(ep->width, 216), PicUi{}, hs);
        if (!hs.empty()) hs[0].set(es, {hs[0].x + 60, hs[0].y}, {60, 0});
        check(!hs.empty() && es.s["sync"] != "1/8" && es.s["sync"] != "free" && es.v["time"] == t0, (nm + ": with a note value, the picture's time point steps to another note value").c_str());
      }
      // Sidechain: the pump's rate
      const DeviceDef* sd = Catalog::get().fx("side");
      const fm::Value sd0 = sd ? newFx(*sd, "s1") : fm::Value();
      check(sd && sd->choice("sync") && sd0.get("p").get("sync").str() == "1/4", "Sidechain: a new one pumps every quarter note, as before, and the rate can be chosen");
      // Transient Shaper: the three bands
      const DeviceDef* tr = Catalog::get().fx("trans");
      const fm::Value tr0 = tr ? newFx(*tr, "r1") : fm::Value();
      check(tr && tr->choice("bl") && tr0.get("p").get("bl").boolean() && tr0.get("p").get("bm").boolean() && tr0.get("p").get("bh").boolean(), "Transient Shaper: a new one works on all three bands");
      const Preset* lowOff = nullptr;
      if (tr) for (auto& q : tr->presets) { auto it = q.text.find("bl"); if (it != q.text.end() && it->second == "0" && !lowOff) lowOff = &q; }
      const fm::Value trP = lowOff ? newDevice(*tr, "r2", *lowOff).get("p").get("bl") : fm::Value();
      check(lowOff && trP.isBool() && !trP.boolean(), "Transient Shaper: a preset that leaves the low band alone really switches it off");
      const DeviceState trOld = first(withP(tr0, "bl", fm::Value::str("0")));
      check(trOld.s.count("bl") && trOld.s.at("bl") == "1", "Transient Shaper: an older song's band shows as it plays (on)");
      // Pitch Shifter: Mix
      const DeviceDef* ps = Catalog::get().fx("pshift");
      const Preset* half = nullptr;
      if (ps) for (auto& q : ps->presets) { auto it = q.num.find("mix"); if (it != q.num.end() && it->second < 100 && !half) half = &q; }
      const fm::Value ps0 = ps ? newFx(*ps, "p1") : fm::Value();
      check(ps && ps->param("mix") && ps0.get("p").get("mix").num() == 100 && half && newDevice(*ps, "p2", *half).get("p").get("mix").num() == half->num.at("mix"),
            "Pitch Shifter: Mix is a dial, 100 % in a new one, and a preset brings its own");
      // Keystone: the notes its tail keeps (p.kp, and p.tl for the chord lane and a track) are worked out for the engine
      const DeviceDef* kd = Catalog::get().fx("kstone");
      const fm::Value k0 = kd ? newFx(*kd, "k1") : fm::Value();
      auto sceneP = [&](const fm::Value& fx, const char* key, bool master = false) {  // what the engine gets of a Keystone in this song
        fm::Value S;
        std::string e;
        fm::json::read(R"({"bpm":120,"chords":[{"b":8,"l":4,"r":7,"q":"maj"},{"b":0,"l":4,"r":9,"q":"min"},{"b":4,"l":2,"r":0,"q":"9"}],
          "tracks":[{"id":"a","name":"Pad","kind":"audio","vol":1,"clips":[]},
            {"id":"n","name":"Chords","kind":"inst","vol":1,"mute":true,"inst":{"preset":"saw"},"clips":[
              {"id":"c1","start":4,"len":4,"off":0,"notes":[{"p":60,"s":0,"l":1},{"p":64,"s":0,"l":2},{"p":72,"s":1,"l":1,"m":true},{"p":67,"s":1,"l":1},{"p":61,"s":5,"l":1}]},
              {"id":"c2","start":8,"len":4,"mute":true,"notes":[{"p":61,"s":0,"l":1}]}]}]})", S, e);
        if (std::string(key) != "none") S = fm::objWith(S, fm::key("prKey"), [&] { fm::Value K; fm::json::read(key, K, e); return K; }());
        if (master) S = fm::objWith(S, fm::key("mfx"), fm::makeArr({fx}));
        else {
          const fm::Value T = S.get("tracks");
          S = fm::objWith(S, fm::key("tracks"), fm::makeArr({fm::objWith(T.at(0), fm::key("fx"), fm::makeArr({fx})), T.at(1)}));
        }
        const fm::Value sc = fm::scene::build(S);
        return (master ? sc.get("masterFx") : sc.get("nodes").at(0).get("fx")).at(0).get("p");
      };
      auto steps = [](const fm::Value& tl) { std::string o; for (size_t i = 0; i < tl.size(); ++i) o += (i ? "," : "") + std::to_string((int)tl.at(i).num()); return o; };
      const char* kE = R"({"root":4,"scale":"major"})";
      check(kd && sceneP(k0, kE).get("kp").num() == 2906 && !sceneP(k0, kE).find("tl"), "Keystone: a new one keeps the song's key (E major)");
      check(sceneP(k0, kE, true).get("kp").num() == 2906, "Keystone: on the Master too");
      check(sceneP(k0, "none").get("kp").num() == 4095 && sceneP(k0, R"({"root":4,"scale":"chromatic"})").get("kp").num() == 4095, "Keystone: every note while the song has no key");
      auto from = [&](const char* src, const char* k = nullptr, const char* v = nullptr) {
        const fm::Value f = withP(k0, "src", fm::Value::str(src));
        return k ? withP(f, k, fm::Value::str(v)) : f;
      };
      check(sceneP(withP(from("scale", "root", "2"), "scale", fm::Value::str("minor pentatonic")), kE).get("kp").num() == 677, "Keystone: its own scale (D minor pentatonic), whatever the song's key is");
      const fm::Value kc = sceneP(from("chords"), kE), kt = sceneP(from("track", "srcT", "n"), kE), kn = sceneP(from("track"), kE);
      check(steps(kc.get("tl")) == "0,529,4,1173,6,0,8,2180,12,0" && kc.get("kp").num() == 2906, ("Keystone: the chord lane's chords one after the other, with the gap (" + steps(kc.get("tl")) + ")").c_str());
      check(steps(kt.get("tl")) == "4,17,5,144,6,0", ("Keystone: a track's notes as they sound, without muted notes and clips and what the clip cuts off (" + steps(kt.get("tl")) + ")").c_str());
      check(kn.get("tl").size() == 0 && kn.get("kp").num() == 2906, "Keystone: no track picked yet: the song's key");
      // every device of scene::songNotesFx gets the same notes from the scene, with the key's root (engine/core/song_notes.h)
      auto notesOf = [&](const std::string& p, const char* key) {
        fm::Value f;
        std::string e;
        fm::json::read(R"({"id":"w1","type":"colny","on":true,"p":{)" + p + "}}", f, e);
        const fm::Value q = sceneP(f, key);
        return std::to_string((int)q.get("kp").num()) + " " + std::to_string((int)q.get("kr").num()) + " " + steps(q.get("tl"));
      };
      check(notesOf("", kE) == "2906 4 " && notesOf("", "none") == "4095 -1 ", ("Song notes: the song's key, or every note without one (" + notesOf("", kE) + ")").c_str());
      check(notesOf(R"("src":"scale","root":"2","scale":"minor pentatonic")", kE) == "677 2 " && notesOf(R"("src":"off")", kE) == "4095 -1 ", "Song notes: an own scale; any note");
      check(notesOf(R"("src":"chords")", kE) == "2906 4 " + steps(kc.get("tl")) && notesOf(R"("src":"track","srcT":"n")", kE) == "2906 4 " + steps(kt.get("tl")), "Song notes: the chord lane and a track, as Keystone has them");
      {  // the key led by the chords: the key without what rubs, the chord above it; the gap in the lane stays a gap
        const fm::Value lane = kc.get("tl");
        std::string want;
        for (size_t i = 0; i + 1 < lane.size(); i += 2) {
          const int m = (int)lane.at(i + 1).num(), rubs = ((m << 1 | m >> 11) & 4095) & ~m;
          want += (i ? "," : "") + std::to_string((int)lane.at(i).num()) + "," + std::to_string(m ? (m | (2906 & ~rubs)) | m << 12 : 0);
        }
        check(notesOf(R"("src":"fit")", kE) == "2906 4 " + want, "Song notes: the key led by the chord lane (" + want + ")");
        fm::Value f;  // for a bass the same, and the root of each chord with it
        std::string e, roots, rest;
        fm::json::read(R"({"id":"w1","type":"colny","on":true,"p":{"src":"bass"}})", f, e);
        const fm::Value l = sceneP(f, kE).get("tl");
        for (size_t i = 0; i + 1 < l.size(); i += 2) {
          const int m = (int)l.at(i + 1).num();
          rest += (i ? "," : "") + std::to_string((int)l.at(i).num()) + "," + std::to_string(m & 0xFFFFFF);
          roots += std::to_string((m >> 24) - 1) + " ";
        }
        check(rest == want && roots == "9 0 -1 7 -1 ", "Song notes: for a bass the root of every chord too (" + roots + ")");
      }
      {  // no chord lane: the chords the other tracks play (a pad A minor, F; a bass G alone, B D above it are the key's; then nobody), the drums and the track itself not heard
        fm::Value S;
        std::string e;
        fm::json::read(R"({"bpm":120,"prKey":{"root":9,"scale":"minor"},"tracks":[
            {"id":"m","name":"Colony","kind":"inst","vol":1,"inst":{"preset":"pluck"},"fx":[{"id":"w1","type":"colny","on":true,"p":{"src":"fit"}}],"clips":[{"id":"c0","start":0,"len":16,"off":0,"notes":[{"p":61,"s":0,"l":16}]}]},
            {"id":"d","name":"Drums","kind":"inst","vol":1,"inst":{"preset":"drums"},"clips":[{"id":"c1","start":0,"len":16,"off":0,"notes":[{"p":37,"s":0,"l":16}]}]},
            {"id":"p","name":"Pad","kind":"inst","vol":1,"inst":{"preset":"pad"},"clips":[{"id":"c2","start":0,"len":8,"off":0,"notes":[{"p":57,"s":0,"l":4},{"p":60,"s":0,"l":4},{"p":64,"s":0,"l":4},{"p":53,"s":4,"l":4},{"p":57,"s":4,"l":4},{"p":60,"s":4,"l":4}]}]},
            {"id":"b","name":"Bass","kind":"inst","vol":1,"inst":{"preset":"sbass"},"clips":[{"id":"c3","start":8,"len":4,"off":0,"notes":[{"p":31,"s":0,"l":4}]}]}]})", S, e);
        const fm::Value sc = fm::scene::build(S), no = sc.get("nodes");
        std::string got;
        for (size_t i = 0; i < no.size(); ++i) if (no.at(i).get("id").str() == "m") {
          const fm::Value l = no.at(i).get("fx").at(0).get("p").get("tl");
          for (size_t k = 0; k + 1 < l.size(); k += 2) got += std::to_string((int)l.at(k).num()) + ":" + std::to_string((int)l.at(k + 1).num() >> 12) + " ";
        }
        check(got == "0:529 4:545 8:2180 12:0 ", "Song notes: without a chord lane the chords come from what the other tracks play (" + got + ")");
      }
      {  // Talavera: its "src" is where the notes come from, its track is the sidechain's: neither may take the other away
        const DeviceDef* td = Catalog::get().fx("tala");
        const fm::Value t0 = td ? withP(withP(newFx(*td, "t1"), "src", fm::Value::str("chords")), "own", fm::Value::str("a,b")) : fm::Value();
        const fm::Value t1 = withSidechain(t0, "trk");
        const DeviceState ts = first(t1);
        const fm::Value back = fxValue(t1, ts).get("p");
        check(td && t1.get("p").get("src").str() == "chords" && t1.get("p").get("tiles").str() == "track" && sidechainOf(t1) == "trk", "Talavera: a track as its tiles leaves its notes alone");
        check(ts.keySrc == "trk" && ts.s.count("src") && ts.s.at("src") == "chords" && back.get("src").str() == "chords" && back.get("sc").get("src").str() == "trk" && back.get("own").str() == "a,b", "Talavera: notes, track and own sounds come back from the song");
      }
      {  // Chimera: the same, its second animal is then the track
        const DeviceDef* cd = Catalog::get().fx("chim");
        const fm::Value c1 = withSidechain(cd ? withP(newFx(*cd, "c1"), "src", fm::Value::str("chords")) : fm::Value(), "trk");
        const DeviceState cs = first(c1);
        const fm::Value back = fxValue(c1, cs).get("p");
        check(cd && c1.get("p").get("tiles").str() == "track" && sidechainOf(c1) == "trk" && back.get("src").str() == "chords" && back.get("sc").get("src").str() == "trk", "Chimera: a track as its second animal, and its notes stay where they come from");
      }
      // Tide's bands and Tide Notes' melody get the same notes from the song
      for (const char* type : {"tide", "ntide"}) {
        const DeviceDef* wd = Catalog::get().fx(type);
        const fm::Value w0 = wd ? newFx(*wd, "w1") : fm::Value();
        auto of = [&](const char* src) { return sceneP(withP(withP(w0, "src", fm::Value::str(src)), "srcT", fm::Value::str("n")), kE); };
        const fm::Value none = of(std::string(type) == "tide" ? "even" : "held");
        check(of("key").get("kp").num() == 2906 && steps(of("chords").get("tl")) == "0,529,4,1173,6,0,8,2180,12,0" && steps(of("track").get("tl")) == "4,17,5,144,6,0" && !none.find("kp") && !none.find("tl"),
              (std::string(type) + ": gets the song's key, the chord lane's chords or a track's notes, and none where it needs none").c_str());
      }
      // one from a song of an older version: the engine never got a key and kept the notes of C major
      const fm::Value kOld = kd ? fm::objWith(k0, fm::key("p"), fm::objWithout(k0.get("p"), fm::key("kv"))) : fm::Value();
      const DeviceState ko = first(kOld);
      check(!sceneP(kOld, kE).find("kp") && !sceneP(kOld, kE).find("tl"), "Keystone: one of an older song sounds as it did");
      check(ko.s.count("src") && ko.s.at("src") == "scale" && ko.s.at("root") == "0" && ko.s.at("scale") == "major" && sceneP(fxValue(kOld, ko), kE).get("kp").num() == 2741, "Keystone: and shows what it plays, C major; touched, it still does");
      const DeviceState kl = first(fm::objWith(kOld, fm::key("p"), fm::objWith(kOld.get("p"), fm::key("src"), fm::Value::str("learn"))));
      check(kl.s.count("src") && kl.s.at("src") == "learn", "Keystone: an older one that listens goes on listening");
      // Look-ahead: a new one has none and says so in the song; one of an older song, which does not name it, shows the wait it keeps
      for (auto [t, ms] : {std::pair{"comp", 6.0}, {"ott", 6.0}, {"mband", 6.2}, {"trans", 2.0}}) {
        const DeviceDef* ld = Catalog::get().fx(t);
        const fm::Value l0 = ld ? newFx(*ld, "l1") : fm::Value();
        const fm::Value lo = fm::objWith(l0, fm::key("p"), fm::objWithout(l0.get("p"), fm::key("look")));
        const DeviceState ls = first(lo);
        check(ld && l0.get("p").get("look").isNum() && l0.get("p").get("look").num() == 0 && first(l0).get(*ld, "look") == 0, (std::string(t) + ": a new one looks ahead 0 ms").c_str());
        check(ld && ls.get(*ld, "look") == ms && fxValue(lo, ls).get("p").get("look").num() == ms, (std::string(t) + ": one of an older song keeps its look-ahead, also when it is saved again").c_str());
      }
      // Filament, Resonant Matter and Lattice: Pitch from "Song key", in the octave of Note; a song of an older version sounds as it did
      for (const char* t : {"fila", "rmat", "latt"}) {
        const DeviceDef* bd = Catalog::get().fx(t);
        const fm::Value b0 = bd ? newFx(*bd, "b1") : fm::Value();
        for (const DeviceDef* nd : {bd, Catalog::get().inst(t)})
          check(nd && nd->choice("knote") && DeviceState::fresh(*nd, "n").s.at("knote") == "C3", (std::string(t) + ": its Note says C3 when the song does not name one, as the engine plays it").c_str());
        const std::string n = bd ? bd->name : t;
        auto noteOf = [&](const fm::Value& f, const char* k, bool master = false) { return std::string(sceneP(f, k, master).get("knote").str()); };
        const fm::Value bk = withP(b0, "ksrc", fm::Value::str("Song key")), hi = withP(bk, "knote", fm::Value::str("F#-1"));
        check(bd && bd->offered && b0.get("p").get("kv").num() == 1 && b0.get("p").get("sd").num() == 1 && noteOf(b0, kE) == "C3", (n + ": a new one is offered and rings at its Note").c_str());
        check(noteOf(bk, kE) == "E3" && noteOf(hi, kE) == "E-1" && noteOf(bk, kE, true) == "E3", (n + ": in the song's key it rings at E, in the octave of its Note, on the Master too").c_str());
        check(noteOf(bk, "none") == "C3" && noteOf(withP(bk, "ksrc", fm::Value::str("MIDI track")), kE) == "C3", (n + ": without a key in the song, and following a track, the Note stays").c_str());
        fm::Value was = fm::objWithout(fm::objWithout(bk.get("p"), fm::key("kv")), fm::key("sd"));
        const fm::Value old = fm::objWith(b0, fm::key("p"), was);
        const DeviceState os = first(old);
        const bool m = std::string(t) == "rmat";
        const fm::Value op = sceneP(old, kE);
        check(op.get("knote").str() == "C3" && (m ? op.get("mix").num() == 0 && op.get("sd").num() == 1 : !op.find("sd") && op.get("mix").num() == 100),
              (n + (m ? ": in an older song it goes on letting the sound through" : ": in an older song it stays at its Note, the dry sound in mono")).c_str());
        check(os.s.at("ksrc") == "Fixed" && (m ? os.v.at("mix") == 0 : !os.v.count("sd")), (n + ": and its panel says so").c_str());
        const fm::Value touched = sceneP(fxValue(old, os), kE);
        check(touched.get("knote").str() == "C3" && (m || !touched.find("sd")) && touched.get("mix").num() == (m ? 0 : 100), (n + ": touched, it still sounds as it did").c_str());
        DeviceState ps = os;
        ps.apply(*bd, bd->presets.front());
        check(ps.v.count("sd") && ps.v.at("sd") == 1 && ps.v.at("kv") == 1, (n + ": a preset makes it a new one").c_str());
      }
      if (const DeviceDef* bd = Catalog::get().fx("fila")) {  // the strings that ring along in the song's key
        const fm::Value f = withP(newFx(*bd, "b1"), "syset", fm::Value::str("Song key"));
        const fm::Value a = sceneP(f, kE), b = sceneP(f, R"({"root":9,"scale":"minor"})"), c = sceneP(f, "none");
        check(a.get("kroot").num() == 4 && a.get("kmin").num() == 0 && b.get("kroot").num() == 9 && b.get("kmin").num() == 1 && c.get("kroot").num() == -1, "Filament: its sympathetic strings get the key's root and whether its chord is minor");
        const fm::Value old = fm::objWith(f, fm::key("p"), fm::objWithout(f.get("p"), fm::key("kv")));
        check(!sceneP(old, kE).find("kroot") && !sceneP(fxValue(old, first(old)), kE).find("kroot"), "Filament: those of an older song stay on the played note's chord");
      }
      // Volume Shaper: what starts its curve and which bands follow it (p.trig, p.src, p.tb; p.bnd, p.bs)
      if (const DeviceDef* vd = Catalog::get().fx("ftvs")) {
        const fm::Value v0 = newFx(*vd, "v1");
        auto of = [&](const std::function<void(DeviceState&)>& set) { DeviceState s = first(v0); set(s); return fxValue(v0, s); };
        check(sceneP(v0, "none").find("tb") == nullptr && v0.get("p").get("bnd").str() == "1", "Volume Shaper: a new one runs on the bar lines and shapes the whole sound");
        const fm::Value vn = of([](DeviceState& s) { s.s["trig"] = "note"; s.keySrc = "n"; });
        check(vn.get("p").get("src").str() == "n" && !vn.get("p").get("sc").isObj() && sidechainOf(vn).empty() && triggerOf(vn) == "n", "Volume Shaper: starting from a track's notes it does not listen to its sound");
        check(steps(sceneP(vn, "none").get("tb")) == "4,5", ("Volume Shaper: the engine gets the beats of that track's notes, each once, without muted ones and what the clip cuts off (" + steps(sceneP(vn, "none").get("tb")) + ")").c_str());
        const fm::Value v1 = of([](DeviceState& s) { s.s["trig"] = "note"; s.keySrc = "n"; s.s["nf"] = "67"; });
        check(steps(sceneP(v1, "none").get("tb")) == "5", "Volume Shaper: or of one note only");
        const fm::Value va = of([](DeviceState& s) { s.s["trig"] = "audio"; s.keySrc = "n"; }), vb = of([](DeviceState& s) { s.s["trig"] = "song"; s.keySrc = "n"; });
        check(sidechainOf(va) == "n" && va.get("p").get("sc").get("src").str() == "n" && first(va).keySrc == "n" && first(va).s.at("trig") == "audio", "Volume Shaper: starting from hits it listens to the track");
        check(sidechainOf(vb).empty() && !vb.get("p").get("src").str().size() && first(vb).keySrc == "n" && first(vn).keySrc == "n", "Volume Shaper: on the bar lines it keeps the track in mind and hears nothing of it");
        auto bands = [&](const char* n, const char* b) { return std::string(sceneP(of([&](DeviceState& s) { s.s["bnd"] = n; s.s["bs"] = b; }), "none").get("bs").str()); };
        check(bands("3", "001") == "001" && bands("2", "001") == "01" && bands("2", "100") == "10" && bands("2", "111") == "11", "Volume Shaper: with two bands High is the upper one for the engine");
        int whole = 0, split = 0;
        for (auto& q : vd->presets) if (auto it = q.text.find("bnd"); it != q.text.end()) ++(it->second == "1" ? whole : split);
        check(whole == 19 && split == 14 && (int)vd->presets.size() == 33, "Volume Shaper: every preset says how many bands it shapes");
        const InstPic* vp = fxPic("ftvs");
        DeviceState s = first(v0);
        s.s["bnd"] = "3";
        s.s["bs"] = "100";
        const SkSize zv = SkSize::Make(vp->width, 202);
        std::vector<std::string> ks1;
        auto tapAt = [&](double hz) { ks1.clear(); return vp->tap(*vd, s, zv, {(float)(10 + (zv.width() - 20) * std::log(hz / 20) / std::log(1000.)), zv.height() - 18}, ks1); };
        const bool t1 = tapAt(800), t2 = s.s["bs"] == "110" && ks1 == std::vector<std::string>{"c:bs"}, t3 = tapAt(60) && s.s["bs"] == "010", t4 = tapAt(800) && s.s["bs"] == "111";
        check(t1 && t2 && t3 && t4, "Volume Shaper: a click on a band of the picture switches it, the last one lights them all");
        check(!vp->tap(*vd, s, zv, {80, 90}, ks1), "Volume Shaper: a click on the curve switches no band");
        s.s["trig"] = "note";
        auto place = [&](double beat, double since) { return vp->place(*vd, s, PicClock{beat, since}); };
        s.s["cyc"] = "1/2";
        check(std::fabs(place(9, .5) - .25) < 1e-9 && place(9, 2.5) == -1 && place(9, -1) == -1, "Volume Shaper: the mark runs from the note and is gone when the curve is through");
        s.s["trig"] = "song";
        s.v["phase"] = 25;
        check(std::fabs(place(9, -1) - .75) < 1e-9, "Volume Shaper: on the bar lines it follows the song, with the Offset");
        const DeviceDef *sq = Catalog::get().fx("ftsf"), *ts = Catalog::get().fx("tstop"), *ms = Catalog::get().fx("ftms");
        DeviceState q1 = DeviceState::fresh(*sq, "a"), q2 = DeviceState::fresh(*ts, "b"), q3 = DeviceState::fresh(*ms, "c");
        q1.s["div"] = "16"; q2.s["rate"] = "1/4"; q3.s["cyc"] = "2";
        check(fxPic("ftsf")->place(*sq, q1, {5.3}) == 5 / 16. && fxPic("tstop")->place(*ts, q2, {5.3}) == 5 / 16. && std::fabs(fxPic("ftms")->place(*ms, q3, {10}) - .25) < 1e-9,
              "Step FX, Tape Stop and Multi Shaper: the mark stands where the engine is");
        check(vshape::idle("ftvs", s, "nf") && vshape::idle("ftvs", s, "thr") && !vshape::idle("ftvs", s, "x2") && !vshape::idle("ftvs", s, "depth"), "a control that does nothing now is known");
      }
      // the row of tools beside a drawn curve or a row of steps (InstPic::tools)
      {
        auto shape = [](const Curve& P, double x) {  // as the engine has it (dev_ftseq.h)
          size_t i = 0;
          while (i + 2 < P.size() && P[i + 1][0] <= x) ++i;
          const auto &p = P[i], &q = P[i + 1];
          double t = std::clamp((x - p[0]) / std::max(1e-6, q[0] - p[0]), 0., 1.);
          t = p[2] >= 0 ? std::pow(t, 1 + p[2] * 3) : 1 - std::pow(1 - t, 1 - p[2] * 3);
          return p[1] + (q[1] - p[1]) * t;
        };
        const Curve C = {{0, .2, .5}, {.3, 1, -.4}, {.7, .1, 0}, {1, .2, 0}};
        for (auto [type, key] : {std::pair{"shaper", "pts"}, {"ftvs", "pts"}, {"ftms", "pts_flt"}}) {
          const DeviceDef* d = Catalog::get().fx(type);
          const InstPic* pic = fxPic(type);
          DeviceState s = DeviceState::fresh(*d, "t");
          setCurve(s, key, C);
          std::vector<std::string> ks1;
          bool all = pic->tools && pic->tools->size() == 5 && pic->tool;
          auto run = [&](const char* id) { ks1.clear(); all = all && pic->tool(*d, s, id, ks1) && ks1 == std::vector<std::string>{key}; return curveOf(s, key); };
          auto like = [&](const Curve& P, const std::function<double(double)>& want) { bool ok = P.size() > 1; for (double x = .013; ok && x < 1; x += .031) ok = std::fabs(shape(P, x) - want(x)) < 1e-6; return ok; };
          const std::string who = d->name;
          check(like(run("inv"), [&](double x) { return 1 - shape(C, x); }) && like(run("inv"), [&](double x) { return shape(C, x); }), (who + ": Invert turns the curve upside down, twice gives it back").c_str());
          check(like(run("rev"), [&](double x) { return shape(C, 1 - x); }) && like(run("rev"), [&](double x) { return shape(C, x); }), (who + ": Reverse plays it backwards with its bends, twice gives it back").c_str());
          const Curve two = run("dbl");
          check(two.size() == 7 && like(two, [&](double x) { return shape(C, x < .5 ? x * 2 : x * 2 - 1); }), (who + ": Double has it twice, with one point where they meet").c_str());
          for (int i = 0; i < 9 && all; ++i) { ks1.clear(); if (!pic->tool(*d, s, "dbl", ks1)) break; }
          check(curveOf(s, key).size() <= 320, (who + ": Double stops before the curve is too fine to take hold of").c_str());
          bool fine = true, other = false;
          Curve last;
          for (int i = 0; i < 40; ++i) {
            const Curve r = run("rnd");
            fine = fine && r.size() >= 5 && r.size() <= 12 && r.front()[0] == 0 && r.back()[0] == 1 && r.front()[1] == r.back()[1];
            for (size_t k = 0; k < r.size(); ++k) fine = fine && r[k][1] >= 0 && r[k][1] <= 1 && std::fabs(r[k][2]) <= 1 && (!k || r[k][0] > r[k - 1][0]);
            other = other || (i && r != last);
            last = r;
          }
          check(fine && other, (who + ": Random makes another curve each time, in order and without a jump at its end").c_str());
          const Curve flat = run("flat");
          check(flat.size() == 2 && flat[0][1] == flat[1][1] && flat[0][1] == 1, (who + ": Flat leaves the sound as it is").c_str());
          check(all, (who + ": every tool changes that one curve").c_str());
        }
        DeviceState pan = DeviceState::fresh(*Catalog::get().fx("shaper"), "t");
        pan.s["tgt"] = "pan";
        std::vector<std::string> ks1;
        fxPic("shaper")->tool(*Catalog::get().fx("shaper"), pan, "flat", ks1);
        check(curveOf(pan, "pts").at(0)[1] == .5, "LFO Shaper on Pan: Flat stands in the middle");
        auto steps = [&](const char* type, DeviceState& s, const char* id) { ks1.clear(); return fxPic(type)->tool(*Catalog::get().fx(type), s, id, ks1) && ks1.size() == 1; };
        DeviceState st = DeviceState::fresh(*Catalog::get().fx("tstop"), "t");
        auto row = [&] { std::string o; const fm::Value x = st.nest["steps"]; for (size_t i = 0; i < x.size(); ++i) o += x.at(i).num() ? '1' : '0'; return o; };
        std::vector<fm::Value> on;
        for (char c : std::string("1100000000000010")) on.push_back(fm::Value::num(c - '0'));
        st.nest["steps"] = fm::makeArr(std::move(on));
        check(steps("tstop", st, "shl") && row() == "1000000000000101" && steps("tstop", st, "shr") && row() == "1100000000000010" && steps("tstop", st, "shr") && row() == "0110000000000001" &&
                  steps("tstop", st, "rnd") && row().size() == 16 && steps("tstop", st, "clr") && row() == "0000000000000000",
              "Tape Stop: Earlier and Later move the steps round, Clear takes them away");
        DeviceState sf = DeviceState::fresh(*Catalog::get().fx("ftsf"), "t");
        fm::ObjBuilder one;
        one.set(fm::key("t"), fm::Value::num(3));
        one.set(fm::key("a"), fm::Value::num(.25));
        sf.nest["steps"] = fm::makeArr({one.build()});
        auto lit = [&] { std::string o; const fm::Value x = sf.nest["steps"]; for (size_t i = 0; i < x.size(); ++i) if (x.at(i).get("t").num()) o += std::to_string(i) + ":" + std::to_string((int)x.at(i).get("t").num()) + " "; return o; };
        const bool f1 = steps("ftsf", sf, "shl") && lit() == "15:3 " && sf.nest["steps"].at(15).get("a").num() == .25, f2 = steps("ftsf", sf, "shr") && lit() == "0:3 ", f3 = steps("ftsf", sf, "clr") && lit().empty();
        check(f1 && f2 && f3, "Step FX: a step moves with its effect and its amount");
        DeviceState sq = DeviceState::fresh(*Catalog::get().fx("nseq"), "t");
        sq.v["steps"] = 4;
        for (int i = 1; i <= 16; ++i) { sq.v["n" + std::to_string(i)] = i; sq.v["v" + std::to_string(i)] = i * 5; }
        const bool q1 = steps("nseq", sq, "shl") && sq.v["n1"] == 2 && sq.v["n4"] == 1 && sq.v["v4"] == 5 && sq.v["n5"] == 5 && ks1[0] == "c:steps";
        const bool q2 = steps("nseq", sq, "shr") && sq.v["n1"] == 1 && sq.v["n4"] == 4 && steps("nseq", sq, "clr") && sq.v["n1"] == 0 && sq.v["v16"] == 100;
        check(q1 && q2, "Step Sequencer: only the steps that play move round");
        bool inside = true;
        for (int i = 0; i < 40; ++i) { steps("nseq", sq, "rnd"); for (int k = 1; k <= 16; ++k) inside = inside && std::fabs(sq.v["n" + std::to_string(k)]) <= 24 && sq.v["v" + std::to_string(k)] >= 0 && sq.v["v" + std::to_string(k)] <= 100; }
        check(inside, "Step Sequencer: Random stays inside the dials");
        DeviceState ar = DeviceState::fresh(*Catalog::get().fx("arp"), "t");
        for (int i = 0; i < 16; ++i) ar.steps[(size_t)i] = Step{(i + 1) / 20., i};
        ar.v["len"] = 8;
        const bool a1 = steps("arp", ar, "shr") && ar.steps[0].tr == 7 && ar.steps[1].tr == 0 && ar.steps[8].tr == 8 && std::fabs(ar.steps[0].v - .4) < 1e-9;
        const bool a2 = steps("arp", ar, "shl") && ar.steps[0].tr == 0 && ar.steps[7].tr == 7 && steps("arp", ar, "clr") && ar.steps[3].tr == 0 && ar.steps.size() == 16;
        check(a1 && a2, "Arpeggiator: only the steps inside the pattern's length move round");
      }
      // Echo Tape, Vector Delay, Voice: a grab point of every way they can stand moves its value inside its dial
      {
        const SkSize box = SkSize::Make(300, 202);
        auto grabs = [&](const DeviceDef& d, const DeviceState& s0, const char* how) {
          const SkSize box = SkSize::Make(fxPic(d.type)->width, 202);
          std::vector<PicHandle> hs;
          fxPic(d.type)->handles(d, s0, box, PicUi{}, hs);
          int bad = 0;
          for (auto& h : hs) {
            bool moved = false;
            if (h.x < 0 || h.x > box.width() || h.y < 0 || h.y > box.height()) { ++bad; std::printf("     %s, %s: grab point %s stands at %.0f, %.0f\n", d.name.c_str(), how, h.id.c_str(), h.x, h.y); }
            for (SkPoint by : {SkPoint{-40, 0}, SkPoint{40, 0}, SkPoint{0, -30}, SkPoint{0, 30}, SkPoint{-400, 300}, SkPoint{400, -300}}) {
              DeviceState s = s0;
              h.set(s, {h.x + by.x(), h.y + by.y()}, by);
              moved = moved || !s.same(s0);
              for (auto& [k, x] : s.v)
                if (const ParamDef* q = d.param(k); q && (x < q->lo - 1e-9 || x > q->hi + 1e-9)) { ++bad; std::printf("     %s, %s: %s makes %s %g\n", d.name.c_str(), how, h.id.c_str(), k.c_str(), x); }
              for (auto& [k, x] : s.s)
                if (const ChoiceDef* c = d.choice(k); c && !c->check && x != (s0.s.count(k) ? s0.s.at(k) : x)) {
                  bool known = false;
                  for (auto& o : c->opts) known = known || o.first == x;
                  if (!known) { ++bad; std::printf("     %s, %s: %s makes %s \"%s\"\n", d.name.c_str(), how, h.id.c_str(), k.c_str(), x.c_str()); }
                }
            }
            if (!moved) { ++bad; std::printf("     %s, %s: grab point %s moves nothing\n", d.name.c_str(), how, h.id.c_str()); }
          }
          return bad ? 0 : (int)hs.size();
        };
        auto has = [&](const DeviceDef& d, const DeviceState& s, const char* id) {
          std::vector<PicHandle> hs;
          fxPic(d.type)->handles(d, s, box, PicUi{}, hs);
          for (auto& h : hs) if (h.id == id) return std::optional<PicHandle>(h);
          return std::optional<PicHandle>();
        };
        // ---- Echo Tape
        const DeviceDef& et = *Catalog::get().fx("etape");
        const InstPic* tape = fxPic("etape");
        bool ok = tape && tape->twice;
        for (const char* m : {"One", "Two", "Bounce", "Pattern"})
          for (const char* sy : {"Free", "note", "dotted", "triplet"}) {
            DeviceState s = DeviceState::fresh(et, "t");
            s.s["mode"] = m; s.s["sync"] = sy; s.v["swing"] = 30; s.v["rep"] = 60;
            ok = grabs(et, s, (std::string(m) + ", " + sy).c_str()) >= 5 && ok;
          }
        check(ok, "Echo Tape: every grab point works in all four modes and with every time");
        DeviceState s = DeviceState::fresh(et, "t");
        check(s.s["mode"] == "One" && !has(et, s, "k0") && has(et, s, "rep"), "Echo Tape: it starts with one echo");
        s.s["mode"] = "Pattern";
        std::vector<std::string> ks2;
        const std::optional<PicHandle> k0 = has(et, s, "k0"), k3 = has(et, s, "k3");
        check(k0 && k3 && !has(et, s, "k4"), "Echo Tape: a pattern starts with the engine's four echoes");
        if (k0 && k3) {
          const SkPoint free{(k0->x + has(et, s, "k1")->x) / 2, k0->y + 12};
          check(tape->twice(et, s, box, free, ks2) && ks2 == std::vector<std::string>{"pat"} && s.nest["pat"].size() == 5 && s.nest["pat"].at(0).at(0).num() == 8 && s.nest["pat"].at(1).at(0).num() == 12,
                "Echo Tape: a double-click puts an echo between two others, in order");
          const std::optional<PicHandle> n1 = has(et, s, "k1");
          check(n1 && tape->twice(et, s, box, {n1->x, n1->y}, ks2) && s.nest["pat"].size() == 4 && s.nest["pat"].at(1).at(0).num() == 16, "Echo Tape: a double-click on an echo takes it away");
          for (int i = 0; i < 9; ++i) if (const auto h = has(et, s, "k0")) tape->twice(et, s, box, {h->x, h->y}, ks2);
          check(s.nest["pat"].size() == 1, "Echo Tape: the last echo stays");
        }
        int sets = 0;
        for (auto& q : et.presets) {
          if (q.id.rfind("p-", 0) != 0) continue;
          const DeviceState g = [&] {
            fm::ObjBuilder t;
            t.set(fm::key("fx"), fm::makeArr(std::vector<fm::Value>{newDevice(et, "e", q)}));
            const auto all = devicesOfTrack(t.build());
            return all.empty() ? DeviceState() : all[0];
          }();
          DeviceState emptied = g;
          emptied.v["kill"] = 3;
          if (g.s.count("mode") && g.s.at("mode") == "Pattern" && g.nest.count("pat") && fm::equal(g.nest.at("pat"), q.lists.at("pat")) && presetLike(et, g, false) == q.id && presetLike(et, emptied, false) == q.id) ++sets;
          else std::printf("     Echo Tape preset %s comes back as \"%s\"\n", q.id.c_str(), presetLike(et, g, false).c_str());
        }
        check(sets == 6, "Echo Tape: six presets bring their own pattern, and the song keeps it");
        DeviceState i1 = DeviceState::fresh(et, "t");
        i1.s["mode"] = "One"; i1.s["sync"] = "Free";
        const bool one = vshape::idle("etape", i1, "timeR") && vshape::idle("etape", i1, "patlen") && !vshape::idle("etape", i1, "time") && vshape::idle("etape", i1, "note");
        i1.s["mode"] = "Pattern";
        check(one && vshape::idle("etape", i1, "time") && !vshape::idle("etape", i1, "patlen"), "Echo Tape: the settings of the other modes are drawn pale");
        // ---- Echo Tape, eight heads
        DeviceState hd = DeviceState::fresh(et, "t");
        hd.s["mode"] = "Heads";
        for (int k = 1; k <= 8; ++k) hd.v["hl" + std::to_string(k)] = 10 * k;
        check(grabs(et, hd, "Eight heads") >= 16, "Echo Tape: each of the eight heads is grabbed for its place, level, tone and side");
        const std::optional<PicHandle> h4 = has(et, hd, "h4");
        ks2.clear();
        const bool up = h4 && tape->twice(et, hd, box, {h4->x, h4->y}, ks2) && ks2 == std::vector<std::string>{"hl4"} && hd.v["hl4"] == 0 && has(et, hd, "h4") && !has(et, hd, "t4");
        check(up && tape->twice(et, hd, box, {h4->x, h4->y}, ks2) && hd.v["hl4"] == 80 && has(et, hd, "t4"), "Echo Tape: a double-click lifts a head off the tape and puts it back");
        check(!vshape::idle("etape", hd, "hp4") && !vshape::idle("etape", hd, "patlen") && vshape::idle("etape", hd, "swing") && vshape::idle("etape", i1, "hp4"), "Echo Tape: the dials of the heads are pale in the other modes");
        // ---- Echo delay, only a band
        const DeviceDef& ec = *Catalog::get().fx("delay");
        const InstPic* echo = fxPic("delay");
        DeviceState eb = DeviceState::fresh(ec, "t");
        check(echo && echo->twice && !has(ec, eb, "blo") && vshape::idle("delay", eb, "blo") && vshape::idle("delay", eb, "bhi"), "Echo delay: everything comes back at first");
        float stripY = -1;
        ks2.clear();
        for (float y = box.height(); echo && echo->twice && y > 0 && stripY < 0; y -= 2) if (echo->twice(ec, eb, box, {box.width() / 2, y}, ks2)) stripY = y;
        check(stripY > 0 && eb.s["part"] == "band" && ks2.size() == 3 && std::fabs(eb.v["bhi"] / eb.v["blo"] - 2.82) < .05 && has(ec, eb, "blo") && has(ec, eb, "bhi") && !vshape::idle("delay", eb, "blo"),
              "Echo delay: a double-click in the strip lets only an octave and a half come back");
        check(grabs(ec, eb, "only a band") >= 2, "Echo delay: the two edges of the band are grabbed");
        if (const auto lo = has(ec, eb, "blo")) lo->set(eb, {box.width() * 2, lo->y}, {box.width() * 2, 0});
        check(eb.v["blo"] < eb.v["bhi"], "Echo delay: the edges do not pass each other");
        check(stripY > 0 && echo->twice(ec, eb, box, {box.width() / 2, stripY}, ks2) && eb.s["part"] == "all", "Echo delay: a second double-click lets everything come back");
        // ---- Vector Delay
        const DeviceDef& vd = *Catalog::get().fx("vdelay");
        const InstPic* vec = fxPic("vdelay");
        ok = vec && vec->tap && vec->twice && vec->move && vec->song;
        for (int k = 0; k < 4; ++k) {
          DeviceState q = DeviceState::fresh(vd, "t");
          q.s["tx"] = "pan"; q.s["ty"] = "cut"; q.s["td"] = "time";
          if (k & 1) q.s["em"] = "1";
          if (k & 2) { q.s["sync"] = "free"; q.v["ax"] = -60; q.v["ay"] = 0; q.v["ad"] = -100; q.v["sc"] = 160; }
          ok = grabs(vd, q, ("way " + std::to_string(k)).c_str()) == (k & 1 ? 12 : 9) && ok;
        }
        check(ok, "Vector Delay: every grab point works, with the emitter and without");
        DeviceState q = DeviceState::fresh(vd, "t");
        q.s["tx"] = "pan"; q.s["ty"] = "cut"; q.s["td"] = "time";
        const float mx = box.width() / 2;
        ks2.clear();
        const std::optional<PicHandle> right = has(vd, q, "ax");
        check(right && vec->tap(vd, q, box, {right->x - 20, right->y - 10}, ks2) && ks2 == std::vector<std::string>{"menu:tx"} && !vec->tap(vd, q, box, {mx - 40, right->y + 30}, ks2), "Vector Delay: a click on a word opens its list");
        ks2.clear();
        check(!has(vd, q, "gun") && vec->twice(vd, q, box, {mx - 50, right ? right->y + 24 : 90}, ks2) && has(vd, q, "gun") && q.v["ex"] < -.2 && q.v["ey"] < -.1, "Vector Delay: a double-click puts the emitter there");
        const std::optional<PicHandle> gun = has(vd, q, "gun");
        check(gun && std::fabs(gun->x - (mx - 50)) < 3 && vec->twice(vd, q, box, {gun->x, gun->y}, ks2) && !has(vd, q, "gun"), "Vector Delay: a double-click on the emitter takes it away");
        q.v["x0"] = .5; q.v["x1"] = .8; q.v["num"] = 8;
        bool in = true;
        const auto dots = sound::echoes(q.v, q.s, 145);
        for (auto& d : dots) in = in && d.x >= -1.01f && d.x <= 1.01f && d.start > 0 && d.start <= 4.01f && d.a >= 0;
        check(dots.size() == 8 && in, "Vector Delay: the picture shows the echoes the effect plays");
        q.v["mix"] = 100;
        DeviceState still = DeviceState::fresh(vd, "t");
        for (const char* k : {"ax", "ay", "ad", "as", "am", "flow", "grav", "mag", "fine", "glide"}) if (vd.param(k)) still.v[k] = std::max(0., vd.param(k)->lo);
        still.s["sync"] = "1/4";
        const auto same = sound::echoes(still.v, still.s, 120);
        bool half = !same.empty();
        for (auto& d : same) half = half && std::fabs(d.start - .5) < .02;
        check(half, "Vector Delay: with no amounts every echo comes after the set time");
        if (!vd.presets.empty()) q.apply(vd, vd.presets[0]);
        check(q.v["x0"] == 0 && q.v["x1"] == 1 && q.v["ex"] == 0 && presetLike(vd, q, false) == vd.presets[0].id, "Vector Delay: a preset puts the range and the emitter back");
        q.v.erase("x0"); q.v.erase("x1"); q.v.erase("y0"); q.v.erase("y1"); q.v.erase("ex"); q.v.erase("ey");
        check(presetLike(vd, q, false) == vd.presets[0].id, "Vector Delay: a song without a range still knows its preset");
        // ---- Voice
        const DeviceDef& vo = *Catalog::get().fx("voice");
        const InstPic* vox = fxPic("voice");
        ok = vox && vox->tap;
        int seen = 0;
        for (auto& pr : vo.presets) {
          DeviceState g = DeviceState::fresh(vo, "t");
          g.apply(vo, pr);
          const int n = grabs(vo, g, pr.id.c_str());
          ok = ok && n >= 4;  // a robot alone: no scale to pull it to and no choir
          seen = std::max(seen, n);
        }
        check(ok && seen == 8, "Voice: every grab point works in every preset, the whole choir has eight");
        DeviceState g = DeviceState::fresh(vo, "t");
        ks2.clear();
        check(vox->tap(vo, g, box, {20, 9}, ks2) && vox->tap(vo, g, box, {120, 9}, ks2) && ks2 == std::vector<std::string>({"menu:ch", "menu:scaleN"}), "Voice: a click on the character or the scale opens its list");
        g.v["corr"] = 0; g.v["pitch"] = 0;
        const std::optional<PicHandle> pull = has(vo, g, "corr");
        bool more = false;
        if (pull) for (float y : {-40.f, 40.f}) { DeviceState t = g; pull->set(t, {pull->x, pull->y + y}, {0, y}); more = more || t.v["corr"] == 100; }
        check(more, "Voice: pulling the line to the note tunes it");
        // ---- Ducker
        const DeviceDef& du = *Catalog::get().fx("duck");
        const InstPic* ducks = fxPic("duck");
        const SkSize duckBox = SkSize::Make(ducks ? ducks->width : 250, 202);
        ok = ducks && ducks->tap && ducks->over;
        for (auto& pr : du.presets) { DeviceState t = DeviceState::fresh(du, "t"); t.apply(du, pr); ok = grabs(du, t, pr.id.c_str()) >= 6 && ok; }
        for (const char* fo : {"all", "low", "band", "high", "spec"})
          for (double la : {0., 10.}) {
            DeviceState t = DeviceState::fresh(du, "t");
            t.s["fo"] = fo; t.v["la"] = la; t.v["at"] = la ? 0 : 50; t.v["hd"] = la ? 0 : 500; t.v["rl"] = la ? 10 : 1500; t.v["amt"] = la ? 100 : 0;
            const bool focus = fo != std::string("all") && fo != std::string("spec");
            ok = grabs(du, t, fo) == (focus ? 7 : 6) && ok;
          }
        check(ok, "Ducker: every grab point works in every preset and at both ends of its dials");
        {
          DeviceState t = DeviceState::fresh(du, "t");
          std::vector<PicHandle> hs;
          ducks->handles(du, t, duckBox, PicUi{}, hs);
          DeviceState low = t;
          hs[0].set(low, {hs[0].x, hs[0].y + 500}, {0, 500});
          ks2.clear();
          check(hs[0].id == "hd" && low.v["amt"] == 100 && low.v["hd"] == t.v["hd"] && ducks->tap(du, t, duckBox, {30, 202 - 34}, ks2) && ks2 == std::vector<std::string>{"menu:fo"},
                "Ducker: the floor pulled down is Amount alone, a click on what it hears opens its list");
        }
        // ---- Black Hole
        const DeviceDef& bh = *Catalog::get().fx("bhole");
        const InstPic* holes = fxPic("bhole");
        ok = holes && holes->tap;
        for (auto& pr : bh.presets) { DeviceState t = DeviceState::fresh(bh, "t"); t.apply(bh, pr); ok = grabs(bh, t, pr.id.c_str()) >= 1 && ok; }
        for (const char* pol : {"Black", "White"})
          for (double mass : {0., 60., 150.}) {
            DeviceState t = DeviceState::fresh(bh, "t");
            t.s["pol"] = pol; t.v["mass"] = mass; t.v["orbits"] = 6; t.v["cap"] = 60; t.v["hawk"] = -20;
            const int n = grabs(bh, t, (std::string(pol) + std::to_string((int)mass)).c_str());
            ok = ok && (mass == 0 ? n >= 1 : pol == std::string("White") ? n >= 5 : n >= 8);
          }
        check(ok, "Black Hole: every grab point works in every preset, black, white, light and heavy");
        {
          DeviceState t = DeviceState::fresh(bh, "t");
          t.s["hsync"] = "Note"; t.s["hnote"] = "1/8";
          const std::optional<PicHandle> hor = has(bh, t, "hor");
          DeviceState later = t, sooner = t;
          if (hor) { hor->set(later, {hor->x + 60, hor->y}, {60, 0}); hor->set(sooner, {hor->x - 60, hor->y}, {-60, 0}); }
          auto rank = [](const std::string& n) { return n == "1/1" ? 0 : n == "1/2" ? 1 : n == "1/4" ? 2 : n == "1/8" ? 3 : n == "1/16" ? 4 : n == "1/32" ? 5 : 6; };
          ks2.clear();
          check(hor && rank(later.s["hnote"]) < 3 && rank(sooner.s["hnote"]) > 3 && later.v["hor"] == t.v["hor"] && holes->tap(bh, t, box, {20, 9}, ks2) && ks2 == std::vector<std::string>{"menu:pol"},
                "Black Hole: with a note value the horizon goes from note to note, a click on its name chooses black or white");
        }
        // ---- Bouncy Notes
        const DeviceDef& bn = *Catalog::get().fx("bnotes");
        const InstPic* balls = fxPic("bnotes");
        ok = balls && balls->tap;
        for (auto& pr : bn.presets) { DeviceState t = DeviceState::fresh(bn, "t"); t.apply(bn, pr); ok = grabs(bn, t, pr.id.c_str()) >= 4 && ok; }
        for (const char* sy : {"off", "1/16", "1 bar"})
          for (const char* mo : {"free", "steady", "half", "third", "round"})
            for (const char* au : {"0", "1"}) {
              DeviceState t = DeviceState::fresh(bn, "t");
              t.s["sync"] = sy; t.s["bmode"] = mo; t.s["auto"] = au; t.v["rdir"] = 50;
              ok = grabs(bn, t, (std::string(sy) + ", " + mo + ", " + au).c_str()) >= 5 && ok;
            }
        check(ok, "Bouncy Notes: every grab point works in every preset, free and on the song's beat");
        {
          DeviceState t = DeviceState::fresh(bn, "t");
          const bool one = has(bn, t, "grav") && !has(bn, t, "sync") && !has(bn, t, "ivl") && vshape::idle("bnotes", t, "bmode") && vshape::idle("bnotes", t, "prate") && vshape::idle("bnotes", t, "r2");
          t.s["sync"] = "1/4"; t.s["bmode"] = "steady"; t.s["auto"] = "1"; t.s["pg2"] = "4";
          check(one && !has(bn, t, "grav") && has(bn, t, "sync") && !has(bn, t, "fric") && has(bn, t, "ivl") && vshape::idle("bnotes", t, "grav") && vshape::idle("bnotes", t, "fric") && !vshape::idle("bnotes", t, "prate") &&
                    !vshape::idle("bnotes", t, "r2"),
                "Bouncy Notes: what does nothing in this way of bouncing has no grab point and a pale control");
          ks2.clear();
          bool cells = true;
          for (int i = 0; i < 8; ++i) cells = balls->tap(bn, t, box, {28 + i * 35.f, 202 - 16}, ks2) && ks2.back() == "menu:pg" + std::to_string(i) && bn.choice("pg" + std::to_string(i)) && cells;
          check(cells && bn.choice("prate") && bn.choice("r2") && bn.choice("r3") && bn.choice("r4"), "Bouncy Notes: a click on a chord step opens its list, and the next balls have theirs");
          int chords = 0;
          for (auto& pr : bn.presets) { DeviceState u = DeviceState::fresh(bn, "t"); u.apply(bn, pr); if (presetLike(bn, u, false) == pr.id) ++chords; }
          check(chords == (int)bn.presets.size(), "Bouncy Notes: every preset knows itself with the new choices");
        }
        // ---- Serpent
        {
          const DeviceDef& se = *Catalog::get().fx("serp");
          const InstPic* sp = fxPic("serp");
          DeviceState t = DeviceState::fresh(se, "t");
          t.s["lap"] = "free"; t.v["len"] = 100; t.v["climb"] = 0; t.nest["ch"] = fm::emptyArr();
          const std::optional<PicHandle> bite = has(se, t, "bite"), lap = has(se, t, "lap"), climb = has(se, t, "climb");
          DeviceState u = t;
          if (bite) bite->set(u, {bite->x, bite->y - 200}, {0, -200});
          if (climb) climb->set(u, {climb->x, climb->y - 60}, {0, -60});
          check(bite && climb && u.v["bite"] == 110 && u.v["climb"] == 200, "Serpent: the head opens for Bite, the last lap goes up with Climb");
          if (lap) lap->set(u, {lap->x, lap->y}, {0, 0});
          check(lap && lap->keys == std::vector<std::string>{"len"} && std::fabs(u.v["len"] - 100) < 1, "Serpent: the lap's dot stands where its length is");
          t.s["lap"] = "1/8";
          const std::optional<PicHandle> beat = has(se, t, "lap");
          if (beat) beat->set(t, {beat->x, beat->y}, {0, 0});
          check(beat && beat->keys == std::vector<std::string>{"c:lap"} && t.s["lap"] == "1/8" && vshape::idle("serp", t, "len") && vshape::idle("serp", t, "note") && vshape::idle("serp", t, "src"), "Serpent: with a note length the dot goes from length to length");
          ks2.clear();
          check(bite && sp->tap(se, t, box, {bite->x, bite->y}, ks2) && ks2 == std::vector<std::string>{"hold"} && t.s["hold"] == "1", "Serpent: a click on the head shuts its mouth");
          ks2.clear();
          check(sp->tap(se, t, box, {40, box.height() - 8}, ks2) && ks2 == std::vector<std::string>{"open:rack"}, "Serpent: a click on the line below opens the effects inside");
          bool know = true;
          int with = 0;
          for (auto& pr : se.presets) { DeviceState w = DeviceState::fresh(se, "t"); w.apply(se, pr); know = know && presetLike(se, w, false) == pr.id; with += w.nest.count("ch") && w.nest["ch"].size(); }
          check(know && with >= 1, "Serpent: every preset knows itself, with the effects it brings");
          DeviceState v = DeviceState::fresh(se, "t");
          for (auto& pr : se.presets) if (pr.id == "worn") v.apply(se, pr);
          check(liveText(v, "ch") && paramsEntry("t1", 0, v, "ch").find("\"chorus\"") != std::string::npos, "Serpent: a dial of an effect inside is heard at once");
        }
        // ---- Rack
        const DeviceDef& ra = *Catalog::get().fx("ftrack");
        const InstPic* rack = fxPic("ftrack");
        {
          DeviceState t = DeviceState::fresh(ra, "t");
          ks2.clear();
          check(rack && grabs(ra, t, "empty") == 0 && rack->tap(ra, t, box, {150, 112}, ks2) && ks2 == std::vector<std::string>{"open:rack"}, "Rack: an empty one has nothing to take hold of, a click opens its window");
          auto chain = [](const char* n, double g, double pan) {
            fm::ObjBuilder b;
            b.set(fm::key("id"), fm::Value::str(std::string("ch") + n));
            b.set(fm::key("n"), fm::Value::str(n));
            b.set(fm::key("g"), fm::Value::num(g));
            b.set(fm::key("pan"), fm::Value::num(pan));
            b.set(fm::key("m"), fm::Value::boolean(false));
            b.set(fm::key("s"), fm::Value::boolean(false));
            b.set(fm::key("fx"), fm::makeArr({newFx(*Catalog::get().fx("filter"), "f1"), newFx(*Catalog::get().fx("delay"), "f2")}));
            return b.build();
          };
          std::vector<fm::Value> xs;
          for (int i = 0; i < 9; ++i) xs.push_back(chain(("Chain " + std::to_string(i + 1)).c_str(), i == 0 ? -60 : i == 1 ? 12 : -i, i == 0 ? -1 : i == 1 ? 1 : 0));
          bool all = true;
          for (size_t n : {1, 2, 4, 7, 9}) {
            t.nest["ch"] = fm::makeArr(std::vector<fm::Value>(xs.begin(), xs.begin() + (long)n));
            all = grabs(ra, t, (std::to_string(n) + " chains").c_str()) == (int)std::min<size_t>(n, 7) * 2 && all;
          }
          check(all, "Rack: every chain has its level and its place to take hold of");
          t.nest["ch"] = fm::makeArr({xs[2], xs[3]});
          const std::optional<PicHandle> g1 = has(ra, t, "g1");
          DeviceState u = t;
          if (g1) g1->set(u, {g1->x - 25, g1->y}, {-25, 0});
          check(g1 && u.nest["ch"].at(1).get("g").num() < -6 && u.nest["ch"].at(0).get("g").num() == -2 && u.nest["ch"].at(1).get("fx").size() == 2, "Rack: a level moves its own chain and leaves the devices");
          ks2.clear();
          check(rack->tap(ra, u, box, {20, 40}, ks2) && ks2 == std::vector<std::string>{"ch"} && u.nest["ch"].at(0).get("m").boolean() && rack->tap(ra, u, box, {20, 40}, ks2) && !u.nest["ch"].at(0).get("m").boolean(),
                "Rack: a click on M silences a chain, another brings it back");
          check(paramsEntry("t1", 0, u, "ch").find("\"ch\":[{") != std::string::npos && liveText(u, "ch"), "Rack: a moved level is heard at once");
          fm::ObjBuilder tr;
          tr.set(fm::key("fx"), fm::makeArr({fxValue(fm::Value(), u)}));
          const auto back = devicesOfTrack(tr.build());
          check(back.size() == 1 && fm::equal(back[0].nest.at("ch"), u.nest["ch"]), "Rack: the song keeps the chains");
        }
        // ---- Sing: the picture of a made-up voice, and what the engine gets to stay in key
        const DeviceDef& si = *Catalog::get().fx("sing");
        const InstPic* sings = fxPic("sing");
        const SkSize singBox = SkSize::Make(sings ? sings->width : 340, 202);
        ok = sings && sings->tap;
        for (const char* key : {"", "minor"}) {
          setPicKey(key[0] ? 7 : -1, key);
          for (auto& pr : si.presets) {
            DeviceState t = DeviceState::fresh(si, "t");
            t.apply(si, pr);
            const int n = grabs(si, t, pr.id.c_str());
            const bool drums = t.s["mode"] == "drums", harm = !drums && t.s["harm"] != "off";
            if (n != (drums ? 2 : harm ? 5 : 4)) { ok = false; std::printf("     Sing, %s%s: %d grab points\n", pr.id.c_str(), key, n); }
          }
          for (double oct : {-2., 2.})
            for (const char* h : {"off", "3", "35", "3dn", "8dn", "chord"}) {
              DeviceState t = DeviceState::fresh(si, "t");
              t.v["oct"] = oct; t.s["harm"] = h; t.s["key"] = "project"; t.v["glide"] = 100; t.v["rel"] = 300; t.v["vel"] = 0; t.v["gate"] = -70;
              ok = grabs(si, t, h) >= 4 && ok;
            }
        }
        check(ok, "Sing: every grab point works in every preset, with a key and without, in Drums mode only what it uses");
        {
          setPicKey(7, "minor");
          DeviceState t = DeviceState::fresh(si, "t");
          ks2.clear();
          const bool three = sings->tap(si, t, singBox, {20, 9}, ks2) && sings->tap(si, t, singBox, {100, 9}, ks2) && sings->tap(si, t, singBox, {200, 9}, ks2);
          check(three && ks2 == std::vector<std::string>({"menu:mode", "menu:key", "menu:harm"}), "Sing: a click on its words opens their lists");
          std::vector<PicHandle> hs;
          PicUi on;
          on.mic = true;
          sings->handles(si, t, singBox, on, hs);
          check(hs.size() == 1 && hs[0].id == "gate", "Sing: while it listens the Gate is there to move, over the voice itself");
          const auto one = sound::sungLine(t.v, t.s, 0, 0);
          t.s["key"] = "project";
          const auto two = sound::sungLine(t.v, t.s, fm::scene::scaleBits("minor"), 7);
          bool in = !two.notes.empty(), free = false;
          for (auto& n : two.notes) in = in && ((fm::scene::scaleBits("minor") >> (((n.p - 7) % 12 + 12) % 12)) & 1);
          for (auto& n : one.notes) free = free || !((fm::scene::scaleBits("minor") >> (((n.p - 7) % 12 + 12) % 12)) & 1);
          check(in && free && one.notes.size() >= 4, "Sing: the made-up voice stays in the song's key when Sing does, and leaves it when it is free");
          t.v["gate"] = -20;
          check(sound::sungLine(t.v, t.s, 0, 0).notes.size() < one.notes.size(), "Sing: a high Gate leaves the soft notes out");
          DeviceState q = DeviceState::fresh(si, "t");
          const bool off = vshape::idle("sing", q, "hlev") && !vshape::idle("sing", q, "glide");
          q.s["harm"] = "3";
          const bool with = !vshape::idle("sing", q, "hlev");
          q.s["mode"] = "drums";
          check(off && with && vshape::idle("sing", q, "hlev") && vshape::idle("sing", q, "glide") && vshape::idle("sing", q, "harm") && !vshape::idle("sing", q, "gate") && !vshape::idle("sing", q, "vel"),
                "Sing: what does nothing now is drawn pale");
          const fm::Value s0 = newFx(si, "s1"), ch = withP(s0, "harm", fm::Value::str("chord"));
          const fm::Value plain = sceneP(s0, kE), lane = sceneP(ch, kE), none = sceneP(ch, "none");
          check(plain.get("km").num() == 2741 && plain.get("kr").num() == 4 && plain.get("tn").str() == "a" && !plain.find("hcl"), "Sing: the engine gets the song's key and the track's name");
          check(lane.get("hcl").str() == "8,4,2180;0,4,529;4,2,1173" && lane.get("hc").num() == 2180, "Sing: with the Chord lane harmony it gets the chords, a ninth too: " + std::string(lane.get("hcl").str()));
          check(none.get("km").num() == 0 && none.get("kr").num() == 0, "Sing: a song without a key leaves it free");
          setPicKey(-1, "");
        }
        // ---- Synapse: where the sound is between its shapes, at rest for a made-up beat, with the engine's report while it plays
        const DeviceDef& sy = *Catalog::get().fx("snps");
        const InstPic* syn = fxPic("snps");
        ok = syn && syn->tap && syn->move && syn->told;
        for (auto& pr : sy.presets) {
          DeviceState t = DeviceState::fresh(sy, "t");
          t.apply(sy, pr);
          const int n = grabs(sy, t, pr.id.c_str());
          if (n != 9) { ok = false; std::printf("     Synapse, %s: %d grab points\n", pr.id.c_str(), n); }
        }
        for (double e : {0., 1.}) {
          DeviceState t = DeviceState::fresh(sy, "t");
          for (auto& q : sy.params) t.v[q.k] = e ? q.hi : q.lo;
          ok = grabs(sy, t, e ? "all up" : "all down") == 9 && ok;
        }
        check(ok, "Synapse: nine grab points, all of them work in every preset and at both ends");
        {
          DeviceState t = DeviceState::fresh(sy, "t");
          ks2.clear();
          check(syn->tap(sy, t, SkSize::Make(syn->width, 202), {30, 9}, ks2) && ks2 == std::vector<std::string>({"menu:m"}), "Synapse: a click on its model's name opens the list");
          std::vector<float> r(64, 0.f);
          for (size_t i = 16; i < 32; ++i) r[i] = -40 - (float)i;
          r[2] = -18; r[3] = -20;
          const bool rests = !syn->told(r) && !syn->told({.5f, .5f});
          r[7] = 1;
          check(rests && syn->told(r), "Synapse: its picture moves while the engine says that it runs, not by a report without its numbers");
        }
        // ---- the settings the engines always had
        {
          const DeviceDef &rv = *Catalog::get().fx("reverb"), &ut = *Catalog::get().fx("util"), &du = *Catalog::get().fx("duck");
          DeviceState r = DeviceState::fresh(rv, "t"), u = DeviceState::fresh(ut, "t"), d = DeviceState::fresh(du, "t");
          const bool free = !vshape::idle("reverb", r, "predelay") && r.s["psync"] == "free";
          r.s["psync"] = "1/8";
          std::vector<PicHandle> hs;
          fxPic("reverb")->handles(rv, r, SkSize::Make(fxPic("reverb")->width, 202), PicUi{}, hs);
          bool moved = false;
          for (auto& h : hs) if (h.id == "pre") { DeviceState q = r; h.set(q, {h.x - 60, h.y}, {-60, 0}); moved = h.keys == std::vector<std::string>({"c:psync"}) && q.s["psync"] == "1/16" && q.v["predelay"] == r.v["predelay"]; }
          check(free && vshape::idle("reverb", r, "predelay") && moved, "Reverb: Pre-delay as a note value, and its grab point goes from one to the next");
          const bool side = !vshape::idle("util", u, "bmf") && u.s["bmf"] == "0" && ut.choice("bmf")->opts.size() == 8;
          u.s["mono"] = "1";
          check(side && vshape::idle("util", u, "bmf") && vshape::idle("util", u, "width"), "Utility: Bass mono, which rests like Width while everything is mono");
          const bool rests = vshape::idle("duck", d, "bq") && std::fabs(d.v["bq"] - 4.3) < 1e-6;
          d.s["bd"] = "1";
          const bool on = !vshape::idle("duck", d, "bq");
          d.s["fo"] = "spec";
          check(rests && on && vshape::idle("duck", d, "bq"), "Ducker: Band Q counts with Only this band");
          int lacks = 0;
          for (auto* q : {&rv, &ut, &du}) for (auto& pr : q->presets) { DeviceState t = DeviceState::fresh(*q, "t"); t.s["psync"] = "1/4"; t.s["bmf"] = "200"; t.v["bq"] = 9; t.apply(*q, pr); lacks += q == &rv ? t.s["psync"] != "free" : q == &ut ? t.s["bmf"] != "0" : std::fabs(t.v["bq"] - 4.3) > 1e-6; }
          check(!lacks, "their presets sound as they did, whatever was set before");
        }
      }
      // ---- pictures that show what the effect does to the sound right now (devices/live_kit.h)
      {
        int shown = 0;
        std::string mute, still, over;
        for (auto& d : Catalog::get().effects()) {
          const InstPic* pic = fxPic(d.type);
          if (!pic || !pic->told || d.type == "duck") continue;  // the Ducker's own curve: above
          ++shown;
          if (pic->told({}) || pic->told(madeReport(d.type, 0, true)) || !pic->told(madeReport(d.type, .1))) mute += " " + d.type;
          std::vector<std::pair<std::string, DeviceState>> S = {{"new", DeviceState::fresh(d, "t")}};
          for (auto& pr : d.presets) { S.push_back({pr.id, S[0].second}); S.back().second.apply(d, pr); }
          for (double e : {0., 1.}) { S.push_back({e ? "all up" : "all down", S[0].second}); for (auto& q : d.params) S.back().second.v[q.k] = e ? q.hi : q.lo; }
          constexpr int kRim = 30;
          const int w = (int)pic->width + 2 * kRim, h = 202 + 2 * kRim;
          auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h));
          surf->getCanvas()->translate(kRim, kRim);
          Heard hd;
          for (auto& [name, st] : S) {
            PicArgs a{d, st, d.color, r.win.theme()};
            a.text = &r.text;
            a.heard = &hd;
            hd.kept.reset();
            surf->getCanvas()->clear(SK_ColorTRANSPARENT);
            // the engine sends whatever it has in the moment a preset is chosen: also a report without its numbers
            hd.report = {};
            pic->move(surf->getCanvas(), SkSize::Make(pic->width, 202), a, PicUi{});
            for (int f = 0; f < 8; ++f) {
              hd.now += 1 / 30.;
              hd.report = madeReport(d.type, hd.now);
              pic->move(surf->getCanvas(), SkSize::Make(pic->width, 202), a, PicUi{});
            }
            SkPixmap pm;
            surf->peekPixels(&pm);
            int in = 0, out = 0;
            for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) if (*pm.addr32(x, y) >> 24) ++(x >= kRim && x < w - kRim && y >= kRim && y < h - kRim ? in : out);
            if (!in && name == (d.type == "filter2" ? "p4-plate" : "new")) still += " " + d.type;
            if (out) over += " " + d.type + "/" + name;
          }
        }
        check(shown >= 42 && mute.empty(), std::to_string(shown) + " effects' pictures move while sound passes and rest without it:" + mute);
        check(still.empty() && over.empty(), "they draw what the engine tells, inside the picture, in every preset and at both ends:" + still + over);
        {  // Echo: one hit travels through the picture and lights each repeat when it sounds, and the picture waits for the next one
          const DeviceDef& ed = *Catalog::get().fx("delay");
          Rig q(900, 240);
          DeviceHost none;
          DeviceState es = DeviceState::fresh(ed, "echo");
          es.v["time"] = .5;
          es.v["feedback"] = 60;
          es.s["sync"] = "free";
          auto* p = q.root->add<DevicePanel>(ed, es, &none);
          q.settle();
          PictureView* v = p->picture();
          const SkRect box = v->winRect();
          // how white the foot of the n-th repeat is (the axis: the root of the time, 2.4 s wide; devices/fx_pics.cpp, EchoBox)
          auto foot = [&](int n) {
            SkPixmap pm;
            q.surf->peekPixels(&pm);
            const float x = box.left() + 12 + (box.width() - 24) * (float)std::sqrt(n * .5 / 2.4), y = box.top() + box.height() - 72 - 18;
            const SkColor k = pm.getColor((int)std::lround(x), (int)y);
            return std::min({SkColorGetR(k), SkColorGetG(k), SkColorGetB(k)});
          };
          const double t0 = q.now;
          std::string lit;
          bool on = true;
          int calm = -1;
          for (int f = 0; f < 240; ++f) {
            const double t = q.now - t0;
            const bool hit = t < .06, rings = std::fabs(t - .5) < .05 || std::fabs(t - 1) < .05;
            v->told({hit || rings ? .3f : 0.f, hit ? .9f : 0.f});
            q.frame();
            if (f == 32) { lit += foot(1) > 200 ? "1" : "-"; lit += foot(2) > 200 ? "2" : "-"; }
            if (f == 62) { lit += foot(1) > 200 ? "1" : "-"; lit += foot(2) > 200 ? "2" : "-"; }
            if (t < 1.2) on = on && (v->moving() || f == 0);
            if (calm < 0 && t > 1.2 && !v->moving()) calm = f;
          }
          const int after = q.host.frames;
          q.settle(30);
          check(lit == "1--2", "Echo: the first repeat lights up half a second after the hit, the second after a second (" + lit + ")");
          check(on && calm > 0 && !v->moving() && q.host.frames - after < 3, "Echo: its picture waits for the next repeat and then rests (" + std::to_string(calm) + " frames)");
        }
        // the Drive's picture bends its wave through the curve the engine uses
        const DeviceDef& dr = *Catalog::get().fx("drive");
        DeviceState s = DeviceState::fresh(dr, "t");
        const bool rational = s.s["mode"] == "rational";
        std::set<std::vector<uint32_t>> looks;
        for (auto& [id, name] : dr.choice("mode")->opts) {
          s.s["mode"] = id;
          auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)fxPic("drive")->width, 202));
          surf->getCanvas()->clear(SK_ColorBLACK);
          PicArgs a{dr, s, dr.color, r.win.theme()};
          fxPic("drive")->paint(surf->getCanvas(), SkSize::Make(fxPic("drive")->width, 202), a, PicUi{});
          SkPixmap pm;
          surf->peekPixels(&pm);
          std::vector<uint32_t> px;
          for (int y = 0; y < pm.height(); ++y) px.insert(px.end(), pm.addr32(0, y), pm.addr32(0, y) + pm.width());
          looks.insert(std::move(px));
        }
        check(rational && looks.size() == 10, "Drive: ten curves to choose from, each with its own picture (" + std::to_string(looks.size()) + ")");
        std::set<std::string> used;
        for (auto& pr : dr.presets) { DeviceState k = DeviceState::fresh(dr, "t"); k.s["mode"] = "none"; k.apply(dr, pr); used.insert(k.s["mode"]); }
        check(used.size() == 10 && !used.count("none"), "Drive: every preset brings its curve, and all ten are used");
      }
      const InstPic* kp = fxPic("kstone");
      DeviceState ks = kd ? DeviceState::fresh(*kd, "k2") : DeviceState();
      setPicKey(4, "dorian");
      keys.clear();
      const SkSize zk = SkSize::Make(kp ? kp->width : 260, 216);
      const bool kTap = kp && kp->tap && kp->tap(*kd, ks, zk, {12 + 7.5f * (zk.width() - 24) / 12, zk.height() - 15}, keys);
      check(kTap && keys == std::vector<std::string>{"c:root"} && ks.s["src"] == "scale" && ks.s["root"] == "7" && ks.s["scale"] == "dorian", "Keystone: a click on a note of the picture makes an own scale from there, with the song's scale");
      check(kp && kp->tap && !kp->tap(*kd, ks, zk, {60, 60}, keys), "Keystone: a click on the room changes no key");
      setPicKey(-1, "");
      std::string nrows;
      fm::Value nT;
      std::string ne;
      fm::json::read(R"([{"id":"a","name":"Pad","kind":"audio"},{"id":"n","name":"Chords","kind":"inst","inst":{"preset":"saw"}},{"id":"g","name":"Bus","kind":"group"},{"id":"m","name":"Bass","kind":"inst","inst":{"preset":"saw"}}])", nT, ne);
      for (auto& m : noteTrackItems(nT, "m", "n", [](std::string) {})) nrows += m.label + (m.checked ? "*;" : ";");
      check(nrows == "No track;-;Chords*;", ("notes from: the tracks that play notes (" + nrows + ")").c_str());
    }
    r.png(out + "/comp-touched.png", SkIRect::MakeWH(1200, 260));
    // header buttons: power, Map, fold, remove
    // task WLP: the side rail (power, show/hide visual, show/hide parameters, remove) and Map at the card's top right
    std::map<std::string, IconButton*> ib;
    std::function<void(View*)> walk = [&](View* v) {
      for (auto& k : v->children()) {
        std::string d = k->describe();
        if (d == "On / off" || d.rfind("Map: ", 0) == 0 || d == "Show / hide the visual part" || d == "Show / hide the parameters" || d == "Remove this device")
          ib[d.rfind("Map: ", 0) == 0 ? "Map" : d] = static_cast<IconButton*>(k.get());
        walk(k.get());
      }
    };
    walk(p->children()[1].get());  // the body first; the rail's own twin button shows only while folded
    { auto body = ib; walk(p->children()[0].get()); for (auto& [k, v] : body) ib[k] = v; }
    std::vector<IconButton*> icons;
    for (const char* n : {"On / off", "Map", "Show / hide the visual part", "Remove this device", "Show / hide the parameters"})
      if (ib.count(n)) icons.push_back(ib[n]);
    check(icons.size() == 5, "comp: rail has power and remove, the twin button has show/hide visual and parameters; Map on the card");
    if (icons.size() == 5) {
      SkRect rail = icons[0]->winRect();
      check(ib["Remove this device"]->winRect().centerX() == rail.centerX() && rail.left() < p->picture()->winRect().left(),
            "comp: the rail buttons sit in one column left of the picture");
      SkRect hv = icons[2]->winRect(), hp = icons[4]->winRect(), pw = p->picture()->winRect();
      View* card = icons[1];  // the parameter card: the outermost part right of the picture that holds the Map button
      while (card->parent() && card->parent()->winRect().left() >= pw.right()) card = card->parent();
      SkRect nx = card->winRect();
      check(std::fabs(hv.right() - hp.left()) < 0.6f && std::fabs(hv.right() - (nx.left() + 1)) < 0.6f,
            "comp: the twin button's split stands on the line of the parameter card's left edge (" + std::to_string(hv.right()) + " " + std::to_string(hp.left()) + " " + std::to_string(pw.right()) + " " + std::to_string(nx.left()) + ")");
      check(hv.centerX() < pw.right() && hp.centerX() > nx.left() && hv.top() > pw.top(), "comp: one half over each side");
      r.click(mid(icons[0]));
      check(!p->state().on && last == "on", "comp: power turns it off");
      r.click(mid(icons[1]));
      check(mods, "comp: Map button opens the modulators");
      float w0 = p->winRect().width();
      r.click(mid(icons[2]));
      r.settle(26);
      check(!p->visualShown() && p->picture()->hidden() && p->winRect().width() < w0 - 150, "comp: the rail hides the visual part");
      r.click(mid(icons[2]));
      r.settle(26);
      check(p->visualShown() && !p->picture()->hidden() && std::fabs(p->winRect().width() - w0) < 0.5f, "comp: and shows it again");
      r.click(mid(icons[4]));
      r.settle(26);
      check(!p->paramsShown() && !p->picture()->hidden() && p->winRect().width() < w0 - 150, "comp: the rail hides the parameters");
      r.click(mid(icons[2]));
      r.settle(26);
      check(p->folded() && p->winRect().width() < 32 && p->winRect().height() > 200, "comp: both hidden = folded to the rail with its sideways title");
      View* railTwin = p->children()[0]->children()[2].get();
      check(!railTwin->hidden(), "comp: the folded rail shows the twin button");
      check(p->wantsReduction() && p->reductionView()->winRect().right() <= p->winRect().right(), "comp: folded, it shows how much it turns down");
      p->setReduction(9);
      r.settle(6);
      check(p->reductionView()->shownLevel() > 0.2f, "comp: the gain reduction bar moves");
      r.png(out + "/comp-folded.png", SkIRect::MakeWH(200, 260));
      r.click(mid(railTwin->children()[1].get()));
      r.settle(26);
      check(!p->folded() && !p->visualShown() && p->paramsShown() && railTwin->hidden(), "comp: it brings the parameters back");
      r.png(out + "/comp-params-only.png", SkIRect::MakeWH(1200, 260));
      r.click(mid(icons[2]));
      r.settle(26);
      check(!p->folded() && p->visualShown() && p->paramsShown() && std::fabs(p->winRect().width() - w0) < 0.5f, "comp: unfold");
      // the preset wheel: scrolling over the preset name steps through the presets
      if (d->presets.size() > 2) {
        View* pbv = nullptr;
        std::function<void(View*)> find = [&](View* v) {
          for (auto& k : v->children()) { if (!pbv && k->tip.find("scroll to step") != std::string::npos) pbv = k.get(); find(k.get()); }
        };
        find(p);
        ScrollEvent se;
        se.x = mid(pbv).x(); se.y = mid(pbv).y(); se.dy = -1;
        r.win.scroll(se);
        r.win.scroll(se);
        r.frame();
        check(pbv && p->state().preset == d->presets[1].id, "comp: the preset wheel steps through presets (" + p->state().preset + ")");
        // a click on the preset box opens the wheel: the arrow keys play the presets live (preset_wheel.h)
        if (pbv) {
          auto press = [&](Key k) { KeyEvent ke; ke.key = k; r.win.key(ke); r.frame(); };
          auto wheel = [&] { View* t = r.win.topLayer(); return t && t->describe() == "preset wheel"; };
          const std::string was = p->state().preset;
          r.click(mid(pbv));
          r.settle();
          check(wheel(), "comp: a click on the preset box opens the wheel");
          r.png(out + "/preset-wheel.png", SkIRect::MakeWH(1200, 260));
          press(Key::Down);
          const std::string a = p->state().preset;
          check(!a.empty() && a != was && wheel(), "comp: Down plays the next preset, the wheel stays (" + a + ")");
          press(Key::Escape);
          check(!wheel() && p->state().preset == was, "comp: Esc puts the old one back (" + p->state().preset + ")");
          press(Key::Down);
          check(wheel() && p->state().preset == a, "comp: with the wheel closed, Down opens it and goes on");
          press(Key::Up);
          check(p->state().preset == was, "comp: Up steps back");
          press(Key::Enter);
          check(!wheel() && p->state().preset == was, "comp: Enter closes it");
          { PointerEvent pe; pe.x = mid(pbv).x(); pe.y = mid(pbv).y(); pe.button = 1; pe.kind = PointerEvent::Down; r.win.pointer(pe); pe.kind = PointerEvent::Up; r.win.pointer(pe); }
          r.settle();
          check(r.win.topLayer() && !wheel(), "comp: a right-click opens the list");
          press(Key::Escape);
          while (r.win.topLayer()) press(Key::Escape);
        }
      }
      r.click(mid(icons[3]));
      check(removed, "comp: remove");
    }
    p->setValue("ratio", 8);
    check(std::fabs(p->state().get(*d, "ratio") - 8) < 1e-9, "comp: setValue from outside");
  }

  // ---- Pro EQ band editor
  {
    Rig r(1200, 260);
    DeviceHost host;
    int bandsChanged = 0;
    host.changed = [&](const DeviceState&, const std::string& k) { if (k == "bands" || k == "preset") ++bandsChanged; };
    const DeviceDef* d = cat.fx("eq");
    auto* p = r.root->add<DevicePanel>(*d, DeviceState::fresh(*d, "e1"), &host);
    r.settle();
    check(p->state().bands.size() == 7, "eq: the page's seven starting bands");
    int vocal = -1;
    for (int i = 0; i < (int)d->presets.size(); ++i) if (d->presets[i].id == "vocal") vocal = i;
    check(vocal >= 0, "eq: presets with bands (" + std::to_string(d->presets.size()) + ")");
    if (vocal >= 0) {
      p->applyPreset(vocal);
      r.settle();
      double at = 0;
      for (auto& b : p->state().bands) at += b.db(3200);
      check(p->state().bands.size() == 4 && std::fabs(at - 2.5) < 1.0, "eq: Vocal clarity bands, +" + std::to_string(at).substr(0, 4) + " dB at 3.2 kHz");
    }
    Band one{"peaking", 1000, 1, 6, true};
    check(std::fabs(one.db(1000) - 6) < 0.05 && std::fabs(one.db(100)) < 0.3, "eq: bell maths (6 dB at its frequency, flat far away)");
    Band hp{"highpass", 100, 0.707, 0, true, 24};
    check(hp.db(25) < -30 && std::fabs(hp.db(2000)) < 0.2, "eq: low cut maths");
    SkRect pic = p->picture()->winRect();
    SkRect in = eqmap::inner(SkRect::MakeWH(pic.width(), pic.height()));
    const Band b1 = p->state().bands[1];
    SkPoint dot{pic.left() + eqmap::x(in, b1.f), pic.top() + eqmap::y(in, b1.g)};
    r.drag(dot, {dot.x() + 40, dot.y() - 20});
    check(p->state().bands[1].f > b1.f * 1.5 && p->state().bands[1].g > b1.g + 2 && p->band() == 1, "eq: dragging a band's dot moves it");
    size_t n = p->state().bands.size();
    r.click({pic.left() + pic.width() * 0.5f, pic.top() + pic.height() * 0.8f}, 2);
    r.settle();
    check(p->state().bands.size() == n + 1 && p->band() == (int)n, "eq: double-click adds a band");
    ScrollEvent se;
    se.x = pic.left() + pic.width() * 0.5f; se.y = pic.top() + pic.height() * 0.8f; se.dy = 50;
    double q0 = p->state().bands[n].q;
    r.win.scroll(se);
    check(p->state().bands[n].q > q0, "eq: wheel changes the selected band's width");
    r.png(out + "/eq.png", SkIRect::MakeWH(1200, 260));
    check(bandsChanged >= 3, "eq: changes reach the host");
  }

  // ---- Pro EQ: the picked band's number can be read in every theme, whatever its colour (24 Dec 2026: blue on blue)
  {
    Rig r(1200, 260);
    const DeviceDef* d = cat.fx("eq");
    DeviceState twelve = DeviceState::fresh(*d, "e3");
    twelve.bands.clear();
    for (int i = 0; i < 12; ++i) twelve.bands.push_back(Band{"peaking", 30 * std::pow(1.75, i), 1, 0, i != 11});
    auto* p = r.root->add<DevicePanel>(*d, twelve, nullptr);
    r.settle();
    std::function<ui::Button*(View*, const std::string&)> chip = [&](View* v, const std::string& n) -> ui::Button* {
      if (v->describe() == n && v->tip.rfind("Band " + n + ":", 0) == 0) return static_cast<ui::Button*>(v);
      for (auto& k : v->children()) if (auto* b = chip(k.get(), n)) return b;
      return nullptr;
    };
    auto lum = [](SkColor c) {
      auto one = [](U8CPU v) { const double x = v / 255.0; return x <= .03928 ? x / 12.92 : std::pow((x + .055) / 1.055, 2.4); };
      return .2126 * one(SkColorGetR(c)) + .7152 * one(SkColorGetG(c)) + .0722 * one(SkColorGetB(c));
    };
    auto contrast = [&](SkColor a, SkColor b) { const double x = lum(a), y = lum(b); return (std::max(x, y) + .05) / (std::min(x, y) + .05); };
    auto over = [](SkColor c, SkColor on) {  // a see-through colour on a ground
      const float k = SkColorGetA(c) / 255.f;
      auto m = [&](U8CPU a, U8CPU b) { return (U8CPU)std::lround(a * k + b * (1 - k)); };
      return SkColorSetRGB(m(SkColorGetR(c), SkColorGetR(on)), m(SkColorGetG(c), SkColorGetG(on)), m(SkColorGetB(c), SkColorGetB(on)));
    };
    std::string bad;
    int seen = 0;
    double worst = 99;
    for (int i = 1; i <= 12; ++i) {
      ui::Button* b = chip(p, std::to_string(i));
      if (!b) continue;
      r.click(b->winRect().center());
      r.settle();
      b = chip(p, std::to_string(i));
      if (!b || !b->on()) { bad += " " + std::to_string(i) + " is not picked"; continue; }
      ++seen;
      for (const char* id : {"classic", "dark", "light", "contrast", "stage", "chalk", "studio-ableton", "studio-logic"}) {
        const ui::Theme th = ui::Theme::load(id);
        const double k = contrast(over(b->label()->colorFn(th), th.accentFill), th.accentFill);
        worst = std::min(worst, k);
        if (k < (i == 12 ? 2.4 : 3.5)) bad += " " + std::to_string(i) + "/" + id + " " + std::to_string(k).substr(0, 4);
      }
    }
    check(seen == 12 && bad.empty(), "eq: a picked band's number stands out on its button, at least " + std::to_string(worst).substr(0, 4) + " to 1" + bad);
    for (const char* id : {"classic", "dark"}) {
      r.win.setTheme(id);
      if (auto* b = chip(p, "8")) r.click(b->winRect().center());
      r.settle();
      r.png(out + "/eq-picked-" + id + ".png", SkIRect::MakeWH(1200, 260));
    }
  }

  // ---- an LFO's picture: the wave stays under the row with the rate and the orbit (24 Dec 2026: it ran through "0.500 Hz")
  {
    auto wave = [&](int sh, const char* theme, const std::string& png) {
      Rig r(220, 130);
      r.win.setTheme(theme);
      auto* m = r.root->add<ModPicture>();
      m->mod = fm::objWith(newModulator("lfo"), fm::key("p"), fm::objWith(newModulator("lfo").get("p"), fm::key("sh"), fm::Value::num(sh)));
      r.settle();
      if (!png.empty()) r.png(png);
      SkPixmap pm;
      r.surf->peekPixels(&pm);
      const SkRect w = m->winRect();
      std::vector<SkColor> top, all;
      for (int y = (int)w.top(); y < (int)w.bottom(); ++y)
        for (int x = (int)w.left(); x < (int)w.right(); ++x) { all.push_back(pm.getColor(x, y)); if (y < w.top() + 27) top.push_back(all.back()); }
      return std::pair{top, all};
    };
    for (const char* theme : {"classic", "dark", "light"}) {
      const auto sine = wave(0, theme, out + "/lfo-" + theme + ".png"), square = wave(4, theme, "");
      check(sine.second != square.second && sine.first == square.first, std::string("the LFO's wave keeps clear of its rate and orbit, ") + theme);
    }
  }

  // ---- Pro EQ: a band from the curve, a band from a hump of the spectrum, the width with Ctrl, the graph's gain range
  {
    Rig r(1200, 260);
    const DeviceDef* d = cat.fx("eq");
    auto* p = r.root->add<DevicePanel>(*d, DeviceState::fresh(*d, "e2"), nullptr);
    r.settle();
    for (int i = 0; i < (int)d->presets.size(); ++i) if (d->presets[i].id == "flat") p->applyPreset(i);
    r.settle();
    check(p->state().bands.empty(), "eq: the flat preset has no bands");
    const SkRect pic = p->picture()->winRect(), in = eqmap::inner(SkRect::MakeWH(pic.width(), pic.height()));
    auto at = [&](double hz, double db) { return SkPoint{pic.left() + eqmap::x(in, hz), pic.top() + eqmap::y(in, db)}; };
    auto ev = [&](PointerEvent::Kind k, SkPoint q, uint32_t mods = 0) {
      PointerEvent e;
      e.kind = k; e.x = q.x(); e.y = q.y(); e.mods = mods; e.clicks = 1;
      r.win.pointer(e);
      r.frame();
    };
    r.click(at(2000, 0));
    check(p->state().bands.empty(), "eq: a plain click on the curve makes nothing");
    r.drag(at(2000, 0), at(2000, 6));
    r.settle();
    check(p->state().bands.size() == 1 && p->state().bands[0].t == "peaking" && std::fabs(p->state().bands[0].f - 2000) < 60 && std::fabs(p->state().bands[0].g - 6) < 0.6 && p->band() == 0,
          "eq: a drag from the curve makes a band and sets it in one move");
    // Ctrl / Cmd + drag: the width, the dot stays
    const double q0 = p->state().bands[0].q, f0 = p->state().bands[0].f, g0 = p->state().bands[0].g;
    ev(PointerEvent::Move, at(f0, g0));
    ev(PointerEvent::Down, at(f0, g0));
    ev(PointerEvent::Move, at(f0, g0) + SkPoint{12, -30}, kPrimary);
    ev(PointerEvent::Up, at(f0, g0) + SkPoint{12, -30}, kPrimary);
    check(p->state().bands[0].q > q0 * 1.5 && std::fabs(p->state().bands[0].f - f0) < 1 && std::fabs(p->state().bands[0].g - g0) < 0.01, "eq: Ctrl + drag changes the width only");
    // a hump at 440 Hz in the spectrum: the pointer over the graph marks it, a drag from the mark makes a narrow bell there
    EqGraph* g = p->picture()->eq();
    std::vector<float> spec((size_t)EqGraph::P, -96.f);
    for (int i = 0; i < EqGraph::P; ++i) {
      const double hz = 10 * std::pow(2200.0, i / (EqGraph::P - 1.0)), oct = std::log2(hz / 440);
      spec[(size_t)i] = (float)(-78 + 46 * std::exp(-oct * oct * 18));
    }
    for (int k = 0; k < 12; ++k) { p->picture()->setSpectrum(spec, {}, {}); r.frame(); }
    ev(PointerEvent::Move, at(5000, -12));
    for (int k = 0; k < 4; ++k) { p->picture()->setSpectrum(spec, {}, {}); r.frame(); }
    bool marked = false;
    SkPoint mark{0, 0};
    for (auto& k : g->peaks()) if (std::fabs(std::log2(k.hz / 440)) < 0.12) { marked = true; mark = {pic.left() + k.x, pic.top() + k.y}; }
    check(marked, "eq: the pointer over the graph marks the spectrum's hump (" + std::to_string(g->peaks().size()) + " marks)");
    if (marked) {
      ev(PointerEvent::Move, mark);
      ev(PointerEvent::Down, mark);
      ev(PointerEvent::Move, mark + SkPoint{0, 25});
      r.png(out + "/eq-grab.png", SkIRect::MakeWH(1200, 260));
      ev(PointerEvent::Up, mark + SkPoint{0, 25});
      const auto& B = p->state().bands;
      check(B.size() == 2 && std::fabs(std::log2(B[1].f / 440)) < 0.12 && B[1].g < -3 && B[1].q >= 1.5, "eq: a drag from the mark makes a bell there and pulls it down (Q " + std::to_string(B.empty() ? 0 : B.back().q).substr(0, 4) + ")");
    }
    // the graph's gain range: 12 dB puts a 6 dB dot half-way up
    DeviceState s = p->state();
    s.eqs["gr"] = "12";
    s.bands = {Band{"peaking", 1000, 1, 6, true}};
    check(EqGraph::half(s) == 12 && std::fabs(g->dot(in, s, 0).y() - (in.centerY() - in.height() / 4)) < 0.5f, "eq: the graph's gain range moves the dots");
    check(r.root && bandTypeName("tilt"), "eq: done");
  }

  // ---- tabs on a complex device (Monolith has page tabs)
  if (const DeviceDef* d = cat.inst("mlth")) {
    Rig r(1600, 260);
    auto* p = r.root->add<DevicePanel>(*d, DeviceState::fresh(*d, "m1"), nullptr);
    r.settle();
    check(p->tabCount() >= 3, "Monolith: its page tabs (" + std::to_string(p->tabCount()) + ")");
  }

  // ---- contact sheets (every effect / every instrument as a card)
  for (int inst = 0; inst < 2; ++inst) {
    auto& list = inst ? cat.instruments() : cat.effects();
    int cols = 10, rows = ((int)list.size() + cols - 1) / cols;
    Rig r(cols * 140 + 20, rows * 120 + 20);
    r.root->row().wrap().gap(8);
    r.root->width((float)r.W);
    for (auto& d : list) r.root->add<DeviceCard>(d, 132, 112);
    r.settle();
    r.png(out + (inst ? "/sheet-instruments.png" : "/sheet-effects.png"));
  }

  // ---- browser drawer
  {
    Rig r(1280, 520);
    r.root->alignItems(3);
    auto* b = r.root->add<BrowserDrawer>();
    b->height(480);  // (the dock follows onHeight; here the drawer keeps its box)
    std::string added;
    b->onAdd = [&](const DeviceDef& d) { added = d.type; };
    r.settle();
    size_t all = b->visibleCards().size();
    check(all >= 60, "browser: every effect has a card (" + std::to_string(all) + ")");
    bool silent = false;
    for (auto* c : b->visibleCards()) silent |= silentEffect(c->def().type);
    for (const char* t : {"rmat", "cortex"}) silent |= !cat.fx(t);  // still known: songs that hold one open
    check(!silent, "browser: effects without a processor are not offered, but stay in the catalog");
    r.png(out + "/browser-effects.png");
    b->setQuery("delay");
    r.settle();
    auto v = b->visibleCards();
    bool alld = !v.empty();
    for (auto* c : v) {
      std::string s = c->def().name + c->def().group + c->def().desc;
      for (auto& ch : s) ch = (char)std::tolower((unsigned char)ch);
      if (s.find("delay") == std::string::npos) alld = false;
    }
    check(alld && v.size() < all, "browser: search finds the delays (" + std::to_string(v.size()) + ")");
    r.click(mid(v[0]), 1);
    check(b->selection() == &v[0]->def(), "browser: click selects");
    r.click(mid(v[0]), 2);
    check(added == v[0]->def().type, "browser: double-click adds (live add) " + added);
    b->setQuery("");
    b->setGroup("Dynamics");
    r.settle();
    bool dyn = true;
    for (auto* c : b->visibleCards()) if (c->def().group != "Dynamics") dyn = false;
    check(dyn && !b->visibleCards().empty(), "browser: group filter");
    b->setMode(true);
    r.settle();
    check(b->visibleCards().size() >= 40, "browser: instruments mode");
    r.png(out + "/browser-instruments.png");
    {  // every instrument has its own emblem (devices/emblems.h): a new instrument needs a mark in make_emblems.py
      std::string none;
      for (auto& d : cat.instruments()) if (!hasEmblem(d.type)) none += d.type + " ";
      check(none.empty(), "browser: every instrument has an emblem " + none);
    }
    {  // every effect has its card (devices/fx_cards.h): a new effect needs a picture and a logo in make_fx_cards.py
      std::string none;
      for (auto& d : cat.effects()) if (!d.plug() && !hasFxCard(d.type) && !hasEmblem(d.type)) none += d.type + " ";
      check(none.empty(), "browser: every effect has a card picture and a logo " + none);
    }
    // every effect searched for in Instruments: the browser says where it is and goes there (Ilja looked for Synapse)
    std::function<View*(View*, const std::string&)> button = [&](View* v, const std::string& t) -> View* {
      if (v->describe() == t && !v->hidden()) return v;
      for (auto& k : v->children()) if (View* f = button(k.get(), t)) return f;
      return nullptr;
    };
    int lost = 0;
    for (int inst = 0; inst < 2; ++inst) {
      b->setMode(!inst);
      for (auto& g : cat.groups(inst))
        for (const DeviceDef* d : g.items) {
          if (d->type == "vst3") continue;
          b->setQuery(d->name);
          if (!button(b, inst ? "Show in Instruments" : "Show in Effects")) { ++lost; std::printf("     %s is not pointed to\n", d->name.c_str()); }
        }
    }
    check(!lost, "browser: every effect is pointed to from Instruments, and the other way round");
    b->setMode(true);
    b->setQuery("synapse");
    r.settle();
    r.png(out + "/browser-other-kind.png");
    if (View* go = button(b, "Show in Effects")) r.click(mid(go), 1);
    r.settle();
    check(!b->instMode() && b->visibleCards().size() == 1 && b->visibleCards()[0]->def().type == "snps", "browser: one click shows Synapse in Effects");
    b->setMode(true);
    b->setAsk(true);
    r.settle();
    check(!button(b, "Show in Effects"), "browser: a new track's instrument is asked for: the line only says it is an effect");
    r.png(out + "/browser-other-kind-ask.png");
    b->setAsk(false);
  }

  // ---- a chain
  {
    Rig r(1600, 260);
    r.root->alignItems(3);
    DeviceHost host;
    auto* ch = r.root->add<DeviceChain>(&host);
    ch->height(232);
    std::vector<DeviceState> list;
    for (auto [t, i] : {std::pair{"saw", true}, {"comp", false}, {"delay", false}, {"reverb", false}}) {
      const DeviceDef* d = cat.find(t, i);
      list.push_back(DeviceState::fresh(*d, std::string("x") + t));
    }
    {  // a song saved with an effect that is no longer offered still shows its panel
      std::vector<DeviceState> old = list;
      old.push_back(DeviceState::fresh(*cat.fx("rmat"), "xrmat"));
      ch->setDevices(old);
      check(ch->panel("xrmat") != nullptr, "chain: a song's Resonant Matter effect still has its panel");
    }
    ch->setDevices(list);
    r.settle();
    check(ch->panels().size() == 4 && ch->panel("xcomp"), "chain: instrument + three effects");
    check(!ch->showTrackTabs, "chain: track tabs above the devices are off by default");
    r.png(out + "/chain.png");
    ScrollEvent se;
    SkRect h = ch->panels()[1]->winRect();  // over a title strip (a dial under the pointer takes the wheel itself)
    se.x = h.centerX(); se.y = h.top() + 12; se.dx = -300;
    r.win.scroll(se);
    r.settle();
    check(ch->panels()[0]->winRect().left() < 0, "chain: scrolls sideways");
  }


  // ---- the devices dock: a song's tracks, live values to the engine, writes back, live add, remove
  {
    Rig r(1500, 640);
    fm::Value tracks;
    std::string err;
    bool okJson = fm::json::read(R"([{"id":"t1","name":"Drums","kind":"audio"},
      {"id":"t2","name":"Bass","inst":{"preset":"saw","cut":0.5},
       "fx":[{"id":"f1","type":"comp","on":true,"p":{"threshold":-18,"ratio":4}},
             {"id":"f2","type":"delay","on":false,"p":{}},
             {"id":"f3","type":"eq","on":true,"p":{"out":0,"bands":[{"t":"peaking","f":1000,"g":3,"q":1,"on":true}]}}]}])",
                                 tracks, err);
    check(okJson, "dock: test tracks parse " + err);
    auto* dock = r.root->add<DevicesDock>();
    dock->width(1460);
    std::vector<std::string> sent;
    int writes = 0, reloads = 0;
    std::string lastKey;
    fm::Value lastVal;
    dock->params = [&](const std::string& l) { sent.push_back(l); };
    dock->write = [&](int t, const char* k, fm::Value v, bool reload) {
      ++writes; reloads += reload; lastKey = k; lastVal = v;
      std::vector<fm::Value> xs;  // the app writes the song, then hands the tracks back
      for (size_t i = 0; i < tracks.size(); ++i) xs.push_back((int)i == t ? fm::objWith(tracks.at(i), fm::key(k), v) : tracks.at(i));
      tracks = fm::makeArr(std::move(xs));
      dock->setTracks(tracks);
    };
    dock->setTracks(tracks);
    r.settle();
    auto ps = dock->chain()->panels();
    check(dock->track() == 1 && ps.size() == 4, "dock: shows the first track with devices (" + std::to_string(ps.size()) + " panels)");
    check(ps.size() == 4 && ps[0]->state().inst && ps[1]->state().get(*cat.fx("comp"), "ratio") == 4 && !ps[2]->state().on,
          "dock: values and on/off read from the song");
    check(ps.size() == 4 && ps[3]->state().bands.size() == 1 && ps[3]->state().bands[0].g == 3, "dock: Pro EQ bands read from the song");
    r.png(out + "/dock.png");
    // task WLP: the track strip at the left (web look): name, fader, M / S, Width, FX on
    {
      TrackStrip* st = dock->strip();
      std::vector<std::string> nums, keys, toggles;
      dock->trackNum = [&](int t, const char* k, double v, bool commit) { nums.push_back(std::to_string(t) + k + (commit ? "!" : "")); (void)v; };
      dock->trackKey = [&](int t, const char* k, fm::Value v) {
        keys.push_back(std::to_string(t) + k);
        ++reloads;
        std::vector<fm::Value> xs;
        for (size_t i = 0; i < tracks.size(); ++i) xs.push_back((int)i == t ? fm::objWith(tracks.at(i), fm::key(k), v) : tracks.at(i));
        tracks = fm::makeArr(std::move(xs));
        dock->setTracks(tracks);
      };
      st->onOwn = [&](const char* k, double v, int phase) { if (phase >= 2) dock->trackKey(1, std::string(k) == "gain" ? "trim" : k, fm::Value::num(v)); };
      dock->toggleTrack = [&](int t, const char* k) { toggles.push_back(std::to_string(t) + k); };
      SkRect sr = st->winRect();
      check(st->describe() == "track strip Bass" && sr.left() < ps[0]->winRect().left() && sr.height() > 200,
            "strip: the shown track's strip sits left of its devices");
      auto at = [&](TrackStrip::Part p) { SkRect q = st->rect(p); return SkPoint{sr.left() + q.centerX(), sr.top() + q.centerY()}; };
      r.click(at(TrackStrip::Mute));
      r.click(at(TrackStrip::Solo));
      check(toggles.size() == 2 && toggles[0] == "1mute" && toggles[1] == "1solo", "strip: M and S mute / solo the track");
      SkRect fr = st->rect(TrackStrip::Fader);
      r.drag({sr.left() + fr.centerX(), sr.top() + fr.centerY()}, {sr.left() + fr.centerX(), sr.top() + fr.top() + 20});
      check(nums.size() >= 2 && nums.front() == "1vol" && nums.back() == "1vol!", "strip: the fader sends the volume live, then one step on release");
      SkPoint w = at(TrackStrip::Width);
      const size_t layers0 = r.win.layers().size();
      r.win.pointer({PointerEvent::Move, w.x(), w.y(), 0, 1, 0});
      r.win.pointer({PointerEvent::Down, w.x(), w.y(), 0, 1, 0});
      r.win.pointer({PointerEvent::Move, w.x() - 30, w.y(), 0, 1, 0});
      r.frame();
      check(r.win.layers().size() == layers0, "strip: nothing pops up over it while Width is dragged");
      r.png(out + "/strip-change.png", SkIRect::MakeWH(1200, 700));
      r.win.pointer({PointerEvent::Up, w.x() - 30, w.y(), 0, 1, 0});
      check(keys.size() == 1 && keys[0] == "1width" && tracks.at(1).get("width").num() < 100 && st->widthPct() < 100,
            "strip: Width drag writes the track's width (" + std::to_string(st->widthPct()) + ")");
      r.win.pointer({PointerEvent::Down, w.x(), w.y(), 0, 2, 0});
      r.win.pointer({PointerEvent::Up, w.x(), w.y(), 0, 2, 0});
      check(tracks.at(1).get("width").num() == 100, "strip: a double-click on Width = full width again");
      int rl = reloads;
      r.click(at(TrackStrip::Dry));
      r.settle();
      fm::Value F = tracks.at(1).get("fx");
      check(reloads == rl + 1 && tracks.at(1).get("fxByp").boolean() && F.at(0).get("on").boolean() && !F.at(1).get("on").boolean(), "strip: Dry keeps every device's own switch");
      check(sceneFxIndex(F, 0, true) == -1 && sceneFxIndex(F, 2, false) == 1, "strip: with Dry no effect is in the scene");
      {
        fm::Value sc = fm::scene::build(fm::objWith(fm::emptyObj(), fm::key("tracks"), tracks));
        check(sc.get("nodes").at(1).get("fx").size() == 0, "strip: the scene of a track on Dry has no effects");
      }
      r.click(at(TrackStrip::A));
      r.settle();
      F = tracks.at(1).get("fx");
      check(!tracks.at(1).get("fxByp").boolean() && F.at(0).get("on").boolean() && !F.at(1).get("on").boolean(), "strip: A plays them again, the device that was off is still off");
      r.click({sr.left() + st->rect(TrackStrip::BassMono).left() + 20, sr.top() + st->rect(TrackStrip::BassMono).centerY()});
      check(tracks.at(1).get("bmono").get("on").boolean() && tracks.at(1).get("bmono").get("f").num() == 120, "strip: Bass mono on at 120 Hz");
      std::string abs;
      dock->trackAB = [&](int t, char a) { abs += std::to_string(t) + a; };
      r.click(at(TrackStrip::B));
      r.click(at(TrackStrip::A));
      check(abs == "1b", "strip: B asks for the other version of the devices, A plays already (" + abs + ")");
      r.drag(at(TrackStrip::A), at(TrackStrip::B));
      r.drag(at(TrackStrip::B), at(TrackStrip::A));
      check(abs == "1b1c1o", "strip: A dragged onto B copies it there, B onto A takes it from there (" + abs + ")");
      r.settle();
      r.png(out + "/dock-strip.png");
      r.click({sr.left() + st->rect(TrackStrip::BassMono).left() + 20, sr.top() + st->rect(TrackStrip::BassMono).centerY()});
      check(!tracks.at(1).get("bmono").get("on").boolean(), "strip: Bass mono off again");
      // put the song back as it was for the checks below
      std::vector<fm::Value> xs;
      for (size_t i = 0; i < tracks.size(); ++i) {
        fm::Value t = tracks.at(i);
        if (i == 1) {
          t = fm::objWith(t, fm::key("width"), fm::Value::num(100));
          fm::Value F2 = t.get("fx");
          std::vector<fm::Value> fx;
          for (size_t k = 0; k < F2.size(); ++k) fx.push_back(fm::objWith(F2.at(k), fm::key("on"), fm::Value::boolean(k != 1)));
          t = fm::objWith(t, fm::key("fx"), fm::makeArr(std::move(fx)));
        }
        xs.push_back(t);
      }
      tracks = fm::makeArr(std::move(xs));
      dock->setTracks(tracks);
      r.settle();
      ps = dock->chain()->panels();
      writes = 0;
      reloads = 0;
    }
    if (ps.size() == 4) {
      DevicePanel* comp = ps[1];
      dock->chain()->reveal(comp->state().id);  // the instrument's picture is wide: scroll to the compressor
      for (int i = 0; i < 30; ++i) r.frame();
      ui::Dial* thr = comp->dial("threshold");
      r.drag(mid(thr), {mid(thr).x(), mid(thr).y() - 40});
      check(writes == 0, "dock: no song step while the dial moves");
      for (int i = 0; i < 4; ++i) r.settle();
      check(!sent.empty() && sent.back().find("\"n\":\"t2\",\"k\":\"fx\",\"i\":0,\"p\":{\"threshold\":") != std::string::npos,
            "dock: a dial sends a live value to the engine (" + (sent.empty() ? std::string("none") : sent.back()) + ")");
      check(writes == 1 && reloads == 0 && lastKey == "fx" && lastVal.at(0).get("p").get("threshold").num() > -18,
            "dock: the dial value goes into the song as one step, without a new scene (" + std::to_string(writes) + " writes, " + std::to_string(reloads) + " reloads, " + lastKey + ")");
      check(dock->chain()->panels().size() == 4 && dock->chain()->panels()[1] == comp, "dock: a value change keeps the panels");
      // the third effect (Pro EQ) is the second in the scene (the delay is off)
      sent.clear();
      dock->chain()->panels()[3]->setValue("out", 2);
      DeviceState es = dock->chain()->panels()[3]->state();
      std::string e = paramsEntry("t2", sceneFxIndex(tracks.at(1).get("fx"), 2), es, "out");
      check(e.find("\"i\":1") != std::string::npos, "dock: scene fx index skips switched-off effects (" + e + ")");
      std::string ie = paramsEntry("t2", -1, dock->chain()->panels()[0]->state(), "cut");
      check(ie.find("\"k\":\"inst\"") != std::string::npos, "dock: instrument values go as inst (" + ie + ")");
      // the Modulators tab: the compressor's Map button
      {
        View* mapBtn = nullptr;
        std::function<void(View*)> fm1 = [&](View* v) {
          for (auto& k : v->children()) { if (!mapBtn && k->describe().rfind("Map: ", 0) == 0) mapBtn = k.get(); fm1(k.get()); }
        };
        fm1(dock->chain()->panels()[1]);
        if (mapBtn) static_cast<IconButton*>(mapBtn)->onClick();  // (it may sit past the rig's right edge)
        r.settle();
        check(dock->modulatorsOpen(), "mods: the Map button opens the Modulators tab");
        ModulatorsView* mv = dock->modulatorsView();
        int rl0 = reloads;
        mv->addMod("lfo");
        r.settle();
        mv->addRoute("threshold");
        r.settle();
        fm::Value M = tracks.at(1).get("mods");
        check(M.size() == 1 && M.at(0).get("type").str() == "lfo" && M.at(0).get("routes").at(0).get("pid").str() == "f:t2:f1:threshold",
              "mods: add an LFO and map it to the compressor's threshold (t.mods)");
        check(reloads > rl0 && dock->chain()->panels().size() == 4, "mods: changes go into the song, the chain stays");
        mv->addMod("steps");
        r.settle();
        check(mv->count() == 2 && mv->selected() == 1, "mods: a second modulator gets its own tab");
        r.png(out + "/dock-mods.png");
        if (mapBtn) static_cast<IconButton*>(mapBtn)->onClick();
        r.settle();
        check(!dock->modulatorsOpen(), "mods: the Map button closes it again");
        reloads = rl0;
      }
      // live add from the browser
      dock->openBrowser(false);
      r.settle();
      check(dock->browserOpen() && dock->browser()->winRect().bottom() <= dock->chain()->winRect().top() + 1,
            "dock: the browser opens above the devices");
      // hiding a picture: it fades, then the parameters and every device after it slide left by one distance, in step
      {
        DevicePanel *a = dock->chain()->panels()[0], *b = dock->chain()->panels()[1];
        r.settle(26);
        auto card = [&] { return a->dial(a->def().params.front().k) ? a->dial(a->def().params.front().k)->winRect().left() : 0.f; };
        const float nb0 = b->winRect().left(), c0 = card();
        for (bool on : {false, true}) {
          const float n0 = b->winRect().left(), k0 = card();
          a->showVisual(on);
          int moved = 0, wrong = 0;
          float last = n0;
          for (int i = 0; i < 26; ++i) {
            r.frame();
            const float n = b->winRect().left(), k = card();
            if (std::fabs((n - n0) - (k - k0)) > 1.01f) ++wrong;
            if (on ? n < last - 0.01f : n > last + 0.01f) ++wrong;
            if (n != last) ++moved;
            last = n;
            if (!on && i == 9) r.png(out + "/dock-slide.png");
          }
          check(moved >= 8 && wrong == 0 && std::fabs(b->winRect().left() - n0) > 150,
                std::string("dock: ") + (on ? "showing" : "hiding") + " a picture slides the parameters and the next device together (" + std::to_string(moved) + " steps, " + std::to_string(wrong) + " wrong)");
        }
        check(std::fabs(b->winRect().left() - nb0) < 0.5f && std::fabs(card() - c0) < 0.5f, "dock: and everything is back where it was");
        a->showParams(false);
        for (int i = 0; i < 14; ++i) r.frame();
        a->showParams(true);  // a second click on the way
        r.settle(30);
        check(!a->picture()->hidden() && a->paramsShown() && std::fabs(b->winRect().left() - nb0) < 0.5f, "dock: a second click on the way turns it round");
        const int painted = r.host.frames;
        r.settle(10);
        check(r.host.frames == painted, "dock: nothing moves or asks for frames afterwards");
      }
      int w0 = writes;
      dock->browser()->onAdd(*cat.fx("reverb"));
      r.settle();
      check(writes == w0 + 1 && reloads == 1 && dock->chain()->panels().size() == 5 &&
                dock->chain()->panels().back()->def().type == "reverb", "dock: live add puts the effect at the end of the chain");
      r.png(out + "/dock-browser.png");
      // remove (the header's ✕ of the compressor)
      std::string cid = dock->chain()->panels()[1]->state().id;
      dock->chain()->panels()[1]->setFolded(false);
      View* rm = nullptr;
      std::function<void(View*)> walk = [&](View* v) {
        for (auto& k : v->children()) {
          if (!rm && k->describe() == "Remove this device") rm = k.get();
          walk(k.get());
        }
      };
      walk(dock->chain()->panels()[1]);
      bool clicked = rm != nullptr;
      if (rm) static_cast<IconButton*>(rm)->onClick();  // (the rail's bottom may sit below the rig with the browser open)
      r.settle();
      check(clicked && reloads == 2 && dock->chain()->panels().size() == 4 && !dock->chain()->panel(cid), "dock: remove takes the effect out");
      // a VST3 slot shows as a card whose Open button asks for the plug-in's own panel
      {
        fm::Value F = tracks.at(1).get("fx");
        fm::Value v3;
        fm::json::read(R"({"id":"v1","type":"vst3","on":true,"p":{"name":"Pro-Q 4","key":"k1"}})", v3, err);
        std::vector<fm::Value> xs;
        for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
        xs.push_back(v3);
        dock->write(1, "fx", fm::makeArr(std::move(xs)), true);
        r.settle();
        std::string opened;
        dock->openPlugin = [&](const DeviceState& s) { opened = s.s.count("key") ? s.s.at("key") : ""; };
        View* ob = nullptr;
        std::function<void(View*)> fo = [&](View* v) {
          for (auto& k : v->children()) { if (!ob && k->tip == "Parameters, presets and Remote Controls of Pro-Q 4") ob = k.get(); fo(k.get()); }
        };
        fo(dock->chain());
        if (ob) static_cast<ui::Button*>(ob)->onClick();  // (the card may sit past the right edge)
        check(ob && opened == "k1", "dock: a VST3 slot opens its plug-in panel (" + opened + ")");
      }
      // another track
      dock->setTrack(0);
      r.settle();
      check(dock->chain()->panels().empty(), "dock: a track without devices shows none");
      dock->closeBrowser();
      r.settle();
      check(!dock->browserOpen(), "dock: browser closes");
    }
  }

  // ---- the user's own presets: save, apply, change, rename, delete; kept as one text
  {
    Rig r(1500, 620);
    fm::Value tracks;
    std::string err;
    fm::json::read(R"([{"id":"b","name":"Bass","inst":{"preset":"saw","buf":"h1","pads":[1,2]},"fx":[
        {"id":"c1","type":"comp","on":true,"p":{"threshold":-30,"ratio":8,"extra":{"a":1},"sc":{"src":"k","tap":"fx"}}},
        {"id":"c2","type":"comp","on":false,"p":{"threshold":-10,"sc":{"src":"z","tap":"fader"}}},
        {"id":"e1","type":"eq","on":true,"p":{"bands":[{"t":"peaking","f":300,"g":5,"q":2,"on":true}]}}]}])", tracks, err);
    auto* dock = r.root->add<DevicesDock>();
    dock->width(1460);
    std::string kept, asked, answer;
    int reloads = 0;
    dock->saveOwn = [&](const std::string& t) { kept = t; };
    dock->askName = [&](const std::string&, const std::string& first, std::function<void(const std::string&)> done) { asked = first; done(answer); };
    dock->write = [&](int t, const char* k, fm::Value v, bool reload) {
      reloads += reload;
      tracks = fm::makeArr({fm::objWith(tracks.at((size_t)t), fm::key(k), v)});
      dock->setTracks(tracks);
    };
    dock->setTracks(tracks);
    r.settle();
    auto item = [&](const char* id, const std::string& starts) {
      bool ran = false;
      std::function<void(const std::vector<ui::MenuItem>&)> go = [&](const std::vector<ui::MenuItem>& L) {
        for (auto& m : L) { if (!ran && m.run && m.label.rfind(starts, 0) == 0) { ran = true; auto f = m.run; f(); return; } if (!ran) go(m.kids); }
      };
      if (DevicePanel* p = dock->chain()->panel(id)) { auto L = p->presetMenu(); go(L); }
      r.settle();
      return ran;
    };
    auto fxv = [&](size_t i) { return tracks.at(0).get("fx").at(i); };
    answer = "  Hard bass  ";
    check(item("c1", "Save as my preset") && asked == cat.fx("comp")->name && dock->ownPresets().has("comp", false, "Hard bass") && !kept.empty(), "own presets: Save as my preset keeps it (" + kept + ")");
    check(kept.find("\"src\"") == std::string::npos && kept.find("extra") != std::string::npos, "own presets: the whole device is kept, the track it listens to is not");
    check(item("c2", "Hard bass"), "own presets: another device of the same kind offers it");
    check(fxv(1).get("p").get("threshold").num() == -30 && fxv(1).get("p").get("extra").get("a").num() == 1 && fxv(1).get("p").get("sc").get("src").str() == "z" &&
              !fxv(1).get("on").boolean() && fxv(1).get("id").str() == "c2", "own presets: applied, it keeps its own sidechain, switch and id");
    check(dock->chain()->panel("c2")->state().preset == kOwnPreset + "Hard bass" && dock->chain()->panel("c2")->presetText() == "Hard bass", "own presets: its name shows");
    check(!item("e1", "Hard bass"), "own presets: another kind of device does not offer it");
    dock->chain()->panel("c2")->setValue("threshold", -44);
    dock->flush();
    check(item("c2", "Save changes to") && item("c1", "Hard bass") && fxv(0).get("p").get("threshold").num() == -44, "own presets: Save changes writes it over");
    answer = "Soft bass";
    check(item("c1", "Rename") && dock->ownPresets().names("comp", false) == std::vector<std::string>{"Soft bass"}, "own presets: Rename");
    const int n = (int)cat.fx("comp")->presets.size();
    dock->chain()->panel("c1")->applyPreset(n - 1);
    dock->chain()->panel("c1")->stepPreset(1);
    check(dock->chain()->panel("c1")->state().preset == kOwnPreset + "Soft bass", "own presets: the arrows reach them after the device's own list");
    answer = "Dip";
    check(item("e1", "Save as my preset") && item("e1", "Dip") && fxv(2).get("p").get("bands").size() == 1 && fxv(2).get("p").get("bands").at(0).get("f").num() == 300, "own presets: Pro EQ bands come along");
    answer = "Keys";
    check(item("inst", "Save as my preset") && kept.find("\"h1\"") == std::string::npos && kept.find("pads") != std::string::npos && item("inst", "Keys") &&
              tracks.at(0).get("inst").get("buf").str() == "h1" && tracks.at(0).get("inst").get("preset").str() == "saw", "own presets: instruments, a sampler keeps its audio");
    {  // a new start: the kept text brings them back; a damaged one is ignored
      OwnPresets o;
      o.fromText(kept);
      check(o.names("comp", false).size() == 1 && o.names("saw", true).size() == 1 && o.toText() == kept, "own presets: come back from the kept text");
      o.fromText("{broken");
      check(o.names("comp", false).empty() && o.save("comp", false, "x", fxv(0)), "own presets: a damaged text does no harm");
    }
    check(item("c1", "Delete") && dock->ownPresets().names("comp", false).empty() && !item("c1", "Soft bass"), "own presets: Delete");
    answer = "Shown in the menu";
    item("c1", "Save as my preset");
    ui::openMenu(r.win, dock->chain()->panel("c1")->presetMenu(), {500, 60});
    r.settle();
    r.settle();
    r.png(out + "/own-presets-menu.png");
    r.win.closeLayersAbove(nullptr);
    r.settle();
    // ---- right click: the effect's menu and the empty area's, in the old app's order
    auto labels = [](const std::vector<ui::MenuItem>& L) { std::string o; for (auto& m : L) o += m.label + (m.disabled || m.head ? "#;" : ";"); return o; };
    auto pick = [&](std::vector<ui::MenuItem> L, const std::string& starts) { for (auto& m : L) if (m.run && m.label.rfind(starts, 0) == 0) { m.run(); break; } r.settle(); };
    deviceClip() = fm::Value();
    check(labels(dock->effectMenu("e1")) == "Pro EQ \xC2\xB7 Bass#;Turn off;Copy device;Paste after this#;Duplicate;-;Fold;Fold all;-;Group;-;Delete;", "effect menu: every entry, in order (" + labels(dock->effectMenu("e1")) + ")");
    check(labels(dock->areaMenu()) == "Devices \xC2\xB7 Bass#;Add effect\xE2\x80\xA6;Paste device#;Slide on the pads;Dice\xE2\x80\xA6;-;Fold all;", "area menu: every entry, in order (" + labels(dock->areaMenu()) + ")");
    PointerEvent rc;
    SkRect pr = dock->chain()->panel("c1")->picture()->winRect();
    rc.x = pr.left() + 30; rc.y = pr.bottom() - 20; rc.button = 1; rc.kind = PointerEvent::Down;
    r.win.pointer(rc);
    r.settle();
    r.png(out + "/effect-menu.png");
    check(r.win.topLayer() != nullptr, "effect menu: a right click on the device opens it");
    r.win.closeLayersAbove(nullptr);
    r.settle();
    pick(dock->effectMenu("e1"), "Turn off");
    check(!fxv(2).get("on").boolean() && labels(dock->effectMenu("e1")).find("Turn on;") != std::string::npos, "effect menu: Turn off");
    pick(dock->effectMenu("e1"), "Copy device");
    pick(dock->effectMenu("c1"), "Paste after this");
    check(tracks.at(0).get("fx").size() == 4 && fxv(1).get("type").str() == "eq" && fxv(1).get("id").str() != "e1" && fxv(1).get("p").get("bands").at(0).get("f").num() == 300 && !fxv(1).get("on").boolean(), "effect menu: Copy, then Paste after this, with every setting");
    pick(dock->effectMenu("c1"), "Duplicate");
    check(tracks.at(0).get("fx").size() == 5 && fxv(1).get("type").str() == "comp" && fxv(1).get("id").str() != "c1" && fxv(1).get("p").get("sc").get("src").str() == "k", "effect menu: Duplicate");
    pick(dock->effectMenu(std::string(fxv(1).get("id").str())), "Delete");
    check(tracks.at(0).get("fx").size() == 4 && fxv(1).get("type").str() == "eq", "effect menu: Delete");
    pick(dock->areaMenu(), "Paste device");
    check(tracks.at(0).get("fx").size() == 5 && fxv(4).get("type").str() == "eq", "area menu: Paste puts it at the end");
    pick(dock->areaMenu(), "Add effect");
    check(dock->quickWindow() && !dock->quickWindow()->list()->at(0)->def->inst, "area menu: Add effect opens the small search for effects");
    if (dock->quickWindow()) dock->quickWindow()->close();
    // ---- the dice, the slide on the pads and the glide in key, from the menus
    {
      const std::string was = fm::json::toText(tracks.at(0).get("inst"));
      const int w = reloads;
      dock->openDice();
      r.settle();
      std::function<View*(View*, const std::string&)> find = [&](View* v, const std::string& text) -> View* {
        if (v->describe() == text && !v->hidden()) return v;
        for (auto& k : v->children()) if (View* f = find(k.get(), text)) return f;
        return nullptr;
      };
      View* top = r.win.topLayer();
      check(top && top->describe() == "dice window" && find(top, "Roll"), "dice: their window opens");
      r.settle(90);
      r.png(out + "/dice.png");
      if (View* roll = top ? find(top, "Roll") : nullptr) r.click(mid(roll));
      check(reloads == w + 1 && fm::json::toText(tracks.at(0).get("inst")) != was && tracks.at(0).get("inst").get("buf").str() == "h1", "dice: one roll is one step for undo, the instrument's own sound stays (" + std::to_string(reloads - w) + ", " + was + " -> " + fm::json::toText(tracks.at(0).get("inst")) + ")");
      const auto groups = diceGroups(*cat.inst("saw"));
      for (auto& g : groups) if (View* b = top ? find(top, g.name) : nullptr) r.click(mid(b));
      const int w2 = reloads;
      if (View* roll = top ? find(top, "Roll") : nullptr) r.click(mid(roll));
      check(!groups.empty() && reloads == w2, "dice: with every group locked there is nothing to roll");
      r.png(out + "/dice-locked.png");
      r.win.closeLayersAbove(nullptr);
      r.settle();
      auto slide = [&](const std::string& starts) { for (auto& m : dock->areaMenu()) if (m.label == "Slide on the pads") for (auto& k : m.kids) if (k.run && k.label.rfind(starts, 0) == 0) { auto f = k.run; f(); break; } r.settle(); };
      slide("Resonance");
      check(tracks.at(0).get("slide").get("k").str() == "res", "pad slide: another dial is chosen in the menu");
      slide("Nothing");
      check(tracks.at(0).get("slide").get("k").str() == "-", "pad slide: and switched off");
    }
  }

  // ---- Utility, the Arpeggiator's steps, the sidechain picker
  {
    Rig r(2700, 620);
    fm::Value tracks;
    std::string err;
    fm::json::read(R"([{"id":"k","name":"Kick","out":"g","fx":[]},
      {"id":"b","name":"Bass","fx":[{"id":"u1","type":"util","on":true,"p":{"gain":-6,"mono":true,"phl":"0"}},
        {"id":"a1","type":"arp","on":true,"p":{"style":"down","steps":[{"v":0.5,"tr":12},{"v":0,"tr":0}]}},
        {"id":"c1","type":"comp","on":true,"p":{"threshold":-18}},{"id":"d1","type":"duck","on":true,"p":{"src":"k"}}]},
      {"id":"g","name":"Drum group","kind":"group","fx":[{"id":"x","type":"gate","on":true,"p":{"sc":{"src":"b","tap":"fx"}}}]}])", tracks, err);
    auto* dock = r.root->add<DevicesDock>();
    dock->width(2660);
    std::vector<std::string> sent;
    int reloads = 0;
    dock->params = [&](const std::string& l) { sent.push_back(l); };
    dock->write = [&](int t, const char* k, fm::Value v, bool reload) {
      reloads += reload;
      std::vector<fm::Value> xs;
      for (size_t i = 0; i < tracks.size(); ++i) xs.push_back((int)i == t ? fm::objWith(tracks.at(i), fm::key(k), v) : tracks.at(i));
      tracks = fm::makeArr(std::move(xs));
      dock->setTracks(tracks);
    };
    dock->setTracks(tracks);
    dock->setTrack(1);
    r.settle();
    r.png(out + "/utility-arp-sidechain.png");
    auto fxp = [&](const char* id) {
      fm::Value F = tracks.at(1).get("fx");
      for (size_t i = 0; i < F.size(); ++i) if (F.at(i).get("id").str() == id) return F.at(i).get("p");
      return fm::Value();
    };
    auto* u = dock->chain()->panel("u1");
    auto* a = dock->chain()->panel("a1");
    auto* c = dock->chain()->panel("c1");
    auto* d = dock->chain()->panel("d1");
    check(u && a && c && d, "utility, arpeggiator, compressor and ducker panels show");
    if (u && a && c && d) {
      auto button = [&](DevicePanel* p, const std::string& starts) {
        ui::Button* hit = nullptr;
        std::function<void(View*)> walk = [&](View* v) {
          for (auto& k : v->children()) { if (!hit && !k->hidden()) if (auto* l = k->describe().rfind(starts, 0) == 0 || k->describe().find(starts) != std::string::npos ? k.get() : nullptr) hit = static_cast<ui::Button*>(l); walk(k.get()); }
        };
        walk(p);
        return hit;
      };
      check(u->state().s.at("mono") == "1" && u->state().s.at("phl") == "0" && u->state().s.at("phr") == "0", "utility: on/off boxes read from the song");
      u->setValue("gain", 3);
      check(!sent.empty() && sent.back() == R"([{"n":"b","k":"fx","i":0,"p":{"gain":3}}])", "utility: the gain goes to the engine live " + (sent.empty() ? std::string() : sent.back()));
      if (auto* b = button(u, "Flip right")) r.click(mid(b));
      check(fxp("u1").get("phr").isBool() && fxp("u1").get("phr").boolean() && fxp("u1").get("phl").isBool() && !fxp("u1").get("phl").boolean(), "utility: the boxes are kept as on / off in the song");
      // the steps: draw over the bars, drag a number
      a = dock->chain()->panel("a1");
      check(a->state().steps.size() == 16 && a->state().steps[0].tr == 12 && a->state().steps[3].v == 0 && a->state().steps[2].v == 0.5, "arp: a short pattern repeats over the 16 steps");
      SkRect pr = a->picture()->winRect(), in = stepmap::inner(pr), br = stepmap::bars(in);
      const float sw = in.width() / 16;
      sent.clear();
      r.drag({in.left() + sw * 0.5f, br.top() + 1}, {in.left() + sw * 7.5f, br.top() + 1});
      bool full = true;
      for (int i = 0; i < 8; ++i) full &= a->state().steps[i].v > .95;
      check(full && a->state().steps[9].v == 0 && !sent.empty() && sent.back().find("\"steps\":[{\"v\":") != std::string::npos, "arp: dragging over the bars draws the steps, live");
      r.drag({in.left() + sw * 4.5f, in.bottom() - 6}, {in.left() + sw * 4.5f, in.bottom() - 6 - 28});
      check(a->state().steps[4].tr == 12 + 7, "arp: dragging a number transposes its step (" + std::to_string(a->state().steps[4].tr) + ")");
      dock->flush();
      check(fxp("a1").get("steps").size() == 16 && fxp("a1").get("steps").at(4).get("tr").num() == 19, "arp: the steps are kept in the song");
      int withSteps = 0;
      for (auto& p : cat.fx("arp")->presets) withSteps += p.steps.size() == 16;
      check(withSteps == (int)cat.fx("arp")->presets.size(), "arp: every preset brings its steps");
      // the sidechain
      check(d->state().keySrc == "k" && !d->state().keyPre, "ducker: its trigger track read from the song");
      std::string rows;
      std::function<void(std::string)> none = [](std::string) {};
      for (auto& m : trackPickItems(tracks, "b", "", none, true)) rows += m.label + ";";
      check(rows == "Its own sound;-;Kick;", "picker: no track that would close a circle (" + rows + ")");
      rows.clear();
      for (auto& m : trackPickItems(tracks, "k", "gone", none, true)) rows += m.label + (m.checked ? "*;" : ";");
      check(rows == "Its own sound;-;Missing track*;", "picker: the group it plays into and a track that already listens to it are left out, a missing one shown (" + rows + ")");
      c = dock->chain()->panel("c1");
      auto* kb = button(c, "Sidechain");
      check(kb != nullptr, "compressor: the Sidechain button is there");
      if (kb) {
        r.click(mid(kb));
        r.settle();
        r.png(out + "/sidechain-menu.png");
        SkRect b = kb->winRect();
        r.click({b.left() + 40, b.bottom() + 2 + 4 + 24 + 9 + 12});  // the third row: Kick
        r.settle();
      }
      check(fxp("c1").get("sc").get("src").str() == "k" && fxp("c1").get("sc").get("tap").str() == "fx", "compressor: listens to Kick, before its fader");
      auto links = sidechainsOf(tracks.at(1));
      check(links.size() == 1 && links[0] == "k", "the track's sidechain links are listed once");
      r.png(out + "/sidechain-set.png");
    }
  }

  // ---- Sample Delay: moves the track's timing (a new scene once the hand rests), typed value, steps, samples
  {
    Rig r(1500, 700);
    fm::Value tracks;
    std::string err;
    fm::json::read(R"([{"id":"t1","kind":"audio","name":"Hat","fx":[{"id":"d1","type":"sdly","on":true,"p":{"ms":0}}]},
      {"id":"r1","kind":"return","name":"Room","fx":[{"id":"d2","type":"sdly","on":true,"p":{"ms":2}}]}])", tracks, err);
    auto* dock = r.root->add<DevicesDock>();
    dock->width(1460);
    std::vector<std::string> sent;
    int writes = 0, reloads = 0;
    dock->params = [&](const std::string& l) { sent.push_back(l); };
    dock->write = [&](int t, const char* k, fm::Value v, bool reload) {
      ++writes; reloads += reload;
      std::vector<fm::Value> xs;
      for (size_t i = 0; i < tracks.size(); ++i) xs.push_back((int)i == t ? fm::objWith(tracks.at(i), fm::key(k), v) : tracks.at(i));
      tracks = fm::makeArr(std::move(xs));
      dock->setTracks(tracks);
    };
    auto ms = [&](int t) { return tracks.at(t).get("fx").at(0).get("p").get("ms").num(); };
    auto rest = [&] { for (int i = 0; i < 5; ++i) r.settle(); };
    dock->setTracks(tracks);
    r.settle();
    DevicePanel* p = dock->chain()->panels().at(0);
    std::vector<View*> steps, fields;
    std::function<void(View*)> walk = [&](View* v) {
      for (auto& k : v->children()) {
        if (k->tip.rfind("One step", 0) == 0) steps.push_back(k.get());
        walk(k.get());
      }
    };
    walk(p);
    if (steps.size() == 2) for (int i : {1, 2}) fields.push_back(steps[0]->parent()->children().at(i).get());
    check(steps.size() == 2 && fields.size() == 2 && !fields[0]->hidden() && fields[1]->hidden(), "Sample Delay: step buttons and a field in ms");
    r.drag(mid(p->dial("ms")), {mid(p->dial("ms")).x(), mid(p->dial("ms")).y() - 30});
    check(writes == 0, "Sample Delay: nothing is sent while the dial moves");
    rest();
    check(writes == 1 && reloads == 1 && sent.empty() && ms(0) > 0, "Sample Delay: one step and one new scene once it rests (" + std::to_string(ms(0)) + " ms)");
    p->setValue("ms", 0);
    rest();
    r.click(mid(steps[1]));
    r.click(mid(steps[1]), 1, kShift);
    r.click(mid(steps[0]));
    rest();
    check(ms(0) == 10, "Sample Delay: a step is 1 ms, with Shift 10 (" + std::to_string(ms(0)) + ")");
    p->setValue("ms", -12.5);
    rest();
    r.png(out + "/sample-delay.png");
    setSoundRate(48000);
    DeviceState st = p->state();
    st.s["u"] = "smp";
    p->setState(st);
    r.settle();
    check(fields[0]->hidden() && !fields[1]->hidden() && static_cast<ui::NumberField*>(fields[1])->value() == -600, "Sample Delay: the same time in samples");
    r.click(mid(steps[1]));
    rest();
    check(std::fabs(ms(0) + 599 / 48.0) < 1e-3, "Sample Delay: a step in samples is one sample (" + std::to_string(ms(0)) + ")");
    r.png(out + "/sample-delay-samples.png");
    setSoundRate(44100);
    check(delayText(10, true).find("441") != std::string::npos, "Sample Delay: samples follow the sound card's rate");
    setSoundRate(48000);
    p->dial("ms")->onMenu({300, 300});
    r.settle();
    check(r.win.layers().size() == 1 && r.win.layers()[0]->winRect().height() < 60 && !cat.fx("sdly")->automates() && cat.fx("comp")->automates(), "Sample Delay: no lane and no modulators, like before");
    for (ui::View* l : r.win.layers()) r.win.closeLayer(l);
    dock->setTrack(1);
    r.settle();
    p = dock->chain()->panels().at(0);
    p->setValue("ms", -5);
    rest();
    check(ms(1) == 0 && p->state().v.at("ms") == 0, "Sample Delay: on a return it stops at 0 (" + std::to_string(ms(1)) + ")");
  }

  // ---- stage 9b: live levels in analysis pictures, own drawers (Samples, Chord sets)
  {
    Rig r(3100, 700);
    fm::Value tracks;
    std::string err;
    fm::json::read(R"([{"id":"t1","name":"Mix","fx":[{"id":"a1","type":"measure","on":true,"p":{}},
      {"id":"a2","type":"spec","on":true,"p":{"fft":"8192"}},{"id":"a3","type":"loud","on":true,"p":{}},{"id":"a4","type":"comp","on":true,"p":{}}]}])",
                   tracks, err);
    auto* dock = r.root->add<DevicesDock>();
    dock->width(3060);  // all four devices in view
    dock->setTracks(tracks);
    r.settle();
    auto ps = dock->chain()->panels();
    check(ps.size() == 4 && dock->wantsLive() && ps[0]->wantsLive() && !ps[3]->wantsLive() && ps[0]->meter(),
          "live: analysis devices take live levels and carry a meter");
    for (int i = 0; i < 40; ++i) {
      float lv = 0.2f + 0.6f * (float)(i % 10) / 10.f;
      dock->setLive(lv, lv * 0.8f);
      r.frame();
      r.frame();
    }
    r.settle();
    ps = dock->chain()->panels();
    check(ps.size() == 4 && ps[0]->meter()->shownLevel(0) > 0.05f, "live: the picture's meter shows the level");
    dock->setLive(0.5f, 0.4f);
    uint64_t n0 = dock->liveSets;
    dock->setLive(0.5f, 0.4f);
    check(dock->liveSets == n0, "live: the same values again cost nothing");
    // what the engine measures for them: only what the picture draws, nothing for a folded device
    const auto wants = [&](int i) { return dock->chain()->panels()[(size_t)i]->wantsMeasure(); };
    check(wants(0).id == "a1" && wants(0).fft && wants(0).bands && wants(0).dots && !wants(0).pitch && wants(1).fft == 8192 && !wants(1).dots &&
              wants(2).id == "a3" && !wants(2).fft && !wants(2).dots && wants(3).id.empty(),
          "measuring: the Meter's overview asks for everything it draws, the Spectrum for its spectrum, Loudness only for its readings, a Compressor for nothing");
    // a second of sound: a loud 1 kHz sine through the reader, and ten readings
    auto feed = [&](const std::string& id, float level, int tenths, float at) {
      song::SoundReader reader;
      song::MeasureAsk a = wants(id == "a1" ? 0 : id == "a2" ? 1 : 2);
      reader.ask(a);
      std::vector<float> lr(1600);
      long k = 0;
      for (int f = 0; f < tenths * 6; ++f) {
        for (int q = 0; q < 800; ++q, ++k) lr[2 * q] = lr[2 * q + 1] = level * (float)std::sin(2 * M_PI * 1000 * k / 48000.);
        song::DeviceMeasure m;
        m.id = id;
        if (a.fft) reader.feed(lr.data(), 800, 48000, m);
        if (f % 6 == 5 && id != "a2") {
          song::LoudReading q;
          q.M = at; q.S = at - 1; q.I = at - 0.5f; q.lra = 3; q.corr = 1; q.msL = q.msR = level * level / 2;
          q.tpL = q.tpR = q.pkL = q.pkR = q.btL = q.btR = 20 * std::log10(level);
          for (int w = 0; w < 10; ++w) { q.wave.push_back(-level); q.wave.push_back(level); }
          for (int w = 0; w < 96; ++w) { q.dots.push_back(level * (float)std::sin(w)); q.dots.push_back(level * (float)std::sin(w)); }
          m.readings.push_back(q);
        }
        if (m.sound || !m.readings.empty()) {
          gauges().of(id).put(m, r.now);
          for (DevicePanel* p : dock->chain()->panels()) if (p->state().id == id) p->picture()->measured();
        }
        r.frame();
      }
    };
    gauges().clear();
    feed("a3", .5f, 12, -12);
    feed("a1", .5f, 12, -9);
    const float monoBand = gauges().of("a1").bandCorr(1), monoAll = gauges().of("a1").corr;  // now: they fall when its sound stops
    feed("a2", .5f, 12, 0);
    const Gauge &g1 = gauges().of("a1"), &g2 = gauges().of("a2"), &g3 = gauges().of("a3");
    check(g1.history == 12 && g3.history == 12 && g2.history == 0 && g1.last.I == -9.5f && g1.maxM == -9 && g1.waves == 120 && std::fabs(g1.plr() - (g1.truePeak() + 9.5f)) < .01f,
          "measuring: the readings make the history, the maxima and the peak over the integrated loudness");
    const float top = *std::max_element(g2.db.begin(), g2.db.end());
    check(std::fabs(g2.loudestHz() - 1000) < 12 && std::fabs(top + 6.02f) < 1 && std::fabs(monoBand - 1) < .02f && std::fabs(monoAll - 1) < .05f,
          "measuring: a sine at -6 dB reads " + std::to_string(top) + " dB at " + std::to_string(g2.loudestHz()) + " Hz, its band is mono");
    check(g2.tops.size() == 1 && g2.tops[0].note == 83 && std::fabs(g2.tops[0].hz - 1000) < 1.5 && g2.tops[0].age > .5f,
          "measuring: the peak of that sine has one name, the B under 1 kHz, and keeps it");
    r.png(out + "/dock-live.png");
    // clicks and drags on the pictures
    auto pic = [&](int i) { return dock->chain()->panels()[(size_t)i]->picture(); };
    auto at = [&](int i, float x, float y) { const SkRect b = pic(i)->winRect(); return SkPoint{b.left() + x, b.top() + y}; };
    std::vector<std::string> said;
    const auto wasParams = dock->params;
    dock->params = [&](const std::string& l) { said.push_back(l); };
    r.click(at(1, pic(1)->winRect().width() - 83, 12));
    check(!g2.kept.empty() && said.empty(), "Spectrum: Keep line holds the curve to compare with, and the song hears nothing of it");
    r.click(at(1, pic(1)->winRect().width() - 83, 12));
    check(g2.kept.empty(), "Spectrum: Clear line lets it go");
    std::string started;
    const auto wasReset = gauges().onReset;
    gauges().onReset = [&](const std::string& id) { started = id; };
    r.click(at(2, 81, 12));
    check(g3.history == 0 && started == "a3" && g1.history == 12, "Loudness: Reset starts it again, in the engine too, and only this one");
    gauges().onReset = wasReset;
    r.click(at(0, 220, 150));
    r.settle();
    check(dock->chain()->panels()[0]->state().s.at("view") == "spec" && wants(0).fft && !wants(0).dots, "Meter: a click on a part of the overview opens its view");
    r.click(at(0, 30, 12));
    r.settle();
    check(dock->chain()->panels()[0]->state().s.at("view") == "over", "Meter: and Overview goes back");
    {
      auto hs = pic(0)->handles();
      auto h = std::find_if(hs.begin(), hs.end(), [](const PicHandle& q) { return q.id == "target"; });
      check(h != hs.end(), "Meter: the target is a place to hold");
      if (h != hs.end()) r.drag(at(0, h->x, h->y), at(0, h->x, h->y + 20));
      const DeviceState& s = dock->chain()->panels()[0]->state();
      check(s.s.count("tgt") && s.s.at("tgt") == "custom" && s.v.count("tlufs") && s.v.at("tlufs") < -11 && s.v.count("ttp") && std::fabs(s.v.at("ttp") + .3) < .01,
            "Meter: dragging a ready-made target makes it an own one, with its peak limit");
    }
    dock->params = wasParams;
    // it rests when nothing comes any more
    for (int i = 0; i < 400; ++i) r.frame();
    const uint64_t quiet = pic(1)->movePaints;
    for (int i = 0; i < 60; ++i) r.frame();
    check(pic(1)->movePaints == quiet && g2.loudest() < 0, "measuring: in silence the curve falls and then nothing is drawn any more");
    dock->chain()->panels()[1]->setFolded(true);
    check(dock->chain()->panels()[1]->wantsMeasure().id.empty(), "measuring: a folded device asks for nothing");
    dock->chain()->panels()[1]->setFolded(false);
    // the Tuner: the pitch, the strings and their transpose
    {
      std::vector<float> x(4096);
      double worst = 0;
      for (double f : {41.2, 82.41, 110., 196., 329.63, 880., 2093., 4186.})
        for (double cents : {0., -31., 7.}) {
          const double hz = f * std::pow(2, cents / 1200);
          for (int i = 0; i < 4096; ++i) { double v = 0; for (int h = 1; h < 9 && h * hz < 18000; ++h) v += std::sin(2 * M_PI * h * hz * i / 48000.) / h; x[(size_t)i] = (float)(v * .3); }
          const double got = song::SoundReader::pitch(x.data(), 4096, 48000);
          worst = std::max(worst, got > 0 ? std::fabs(1200 * std::log2(got / hz)) : 9999.);
        }
      check(worst < .5, "Tuner: E1 to C8 with overtones, right to " + std::to_string(worst) + " cents");
      const TunedNote a = tuned(110, 440, 0, "chrom"), e = tuned(81.2, 440, 0, "guitar"), flat = tuned(77.78, 440, -1, "guitar"), ref = tuned(108, 432, 0, "chrom");
      check(a.note == 45 && std::fabs(a.cents) < .01 && e.note == 40 && e.string == 0 && e.cents < -20 && e.cents > -30 && flat.note == 39 && std::fabs(flat.cents) < 1 && ref.note == 45 && std::fabs(ref.cents) < .01,
            "Tuner: the nearest note, the nearest string, a guitar half a step down, another reference");
    }
    gauges().clear();
    // own drawers
    auto pageS = std::make_unique<View>();
    pageS->add<ui::Label>("Samples page", 2, ui::Label::Ink);
    auto pageC = std::make_unique<View>();
    pageC->add<ui::Label>("Chord sets page", 2, ui::Label::Ink);
    dock->addDrawer("Samples", std::move(pageS));
    dock->addDrawer("Chord sets", std::move(pageC));
    r.settle();
    // task WLP: the drawers are in the Devices drop-down (top right)
    dock->devicesMenu();
    r.settle();
    check(!r.win.layers().empty(), "drawers: the Devices button opens its menu");
    for (ui::View* l : r.win.layers()) r.win.closeLayer(l);
    r.settle();
    dock->openDrawer("Samples");
    r.settle();
    check(dock->drawerOpen() == "Samples" && !dock->drawer("Samples")->hidden() &&
              dock->drawer("Samples")->winRect().bottom() <= dock->chain()->winRect().top() + 1,
          "drawers: the Samples button opens its drawer above the devices");
    r.png(out + "/dock-drawer.png");
    dock->openDrawer("Chord sets");
    r.settle();
    check(dock->drawerOpen() == "Chord sets" && dock->drawer("Samples")->winRect().isEmpty() == false, "drawers: one drawer at a time");
    dock->openBrowser(true);
    r.settle();
    check(dock->drawerOpen().empty() && dock->browserOpen(), "drawers: the device browser closes an open drawer");
    dock->openDrawer("Samples");
    r.settle();
    check(!dock->browserOpen() && dock->drawerOpen() == "Samples", "drawers: a drawer closes the device browser");
    dock->openDrawer("");
    r.settle();
    check(dock->drawerOpen().empty(), "drawers: closing it again");
  }

  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
