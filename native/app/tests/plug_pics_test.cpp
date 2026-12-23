// Fortuan Native: checks of the plug-ins' pictures in the Browser (plugins/pics.h, devices/plug_pics.h).
//   fortuan_native_plug_pics_test --out DIR
// Makes a folder of pretend plug-ins (a snapshot, an own icon, a maker's shared icon, the stock icon everybody has, a broken
// one, nothing at all), lets the worker find their pictures, and draws them all: DIR/plug-pics.png. Exit code 0 = all passed.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <thread>

#include "core/text.h"
#include "core/ui/theme.h"
#include "devices/catalog.h"
#include "devices/pictures.h"
#include "devices/plug_pics.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkRRect.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "plugins/pics.h"
#include "plugins/plugins.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::plug;
using dev::PlugPic;

namespace {
int gFails = 0;
void check(bool ok, const std::string& what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
std::string png(int w, int h, const std::function<void(SkCanvas*)>& draw) {
  auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h));
  s->getCanvas()->clear(SK_ColorTRANSPARENT);
  draw(s->getCanvas());
  SkPixmap pm;
  s->peekPixels(&pm);
  SkDynamicMemoryWStream o;
  SkPngEncoder::Encode(&o, pm, {});
  auto d = o.detachAsData();
  return std::string((const char*)d->data(), d->size());
}
void put(const fs::path& p, const std::string& s) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(s.data(), (std::streamsize)s.size());
}
std::string be(uint32_t v) { return {(char)(v >> 24), (char)(v >> 16), (char)(v >> 8), (char)v}; }
std::string entry(const char* t, const std::string& d) { return std::string(t, 4) + be((uint32_t)d.size() + 8) + d; }
std::string icns(const std::string& entries) { return "icns" + be((uint32_t)entries.size() + 8) + entries; }

// a plug-in's window: a dark synth with knobs
std::string window(SkColor base, SkColor hot) {
  return png(900, 600, [&](SkCanvas* c) {
    c->clear(base);
    c->drawRect(SkRect::MakeWH(900, 60), fill(0x40ffffff));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(30, 90, 520, 280), 12, 12), fill(0xff0b0d12));
    for (int i = 0; i < 40; ++i) c->drawRect(SkRect::MakeXYWH(50 + i * 12, 350 - (i * 37 % 200), 7, (i * 37 % 200)), fill(hot));
    for (int i = 0; i < 8; ++i) c->drawCircle(90 + i * 104, 470, 36, fill(i % 3 ? 0xffb8bec9 : hot));
  });
}
std::string logo(SkColor col, int kind) {
  return png(256, 256, [&](SkCanvas* c) {
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(26, 26, 204, 204), 44, 44), fill(col));
    if (kind == 0) c->drawCircle(128, 128, 60, fill(SK_ColorWHITE));
    if (kind == 1) c->drawRect(SkRect::MakeXYWH(76, 76, 104, 104), fill(SK_ColorWHITE));
    if (kind == 2) { c->drawRect(SkRect::MakeXYWH(70, 116, 116, 24), fill(SK_ColorWHITE)); c->drawRect(SkRect::MakeXYWH(116, 70, 24, 116), fill(SK_ColorWHITE)); }
  });
}
std::string raw(int w, int h, const std::function<unsigned(int, int)>& at) {
  std::string s = "FNPX";
  const uint32_t d[2] = {(uint32_t)w, (uint32_t)h};
  s.append((const char*)d, 8);
  for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) { const unsigned v = at(x, y); s += (char)(v >> 16); s += (char)(v >> 8); s += (char)v; s += (char)255; }
  return s;
}
std::string plist(const std::string& icon) {
  return "<?xml version=\"1.0\"?><plist><dict><key>CFBundleIconFile</key>\n<string>" + icon + "</string></dict></plist>";
}
}  // namespace

int main(int argc, char** argv) {
  fs::path out = "plug-pics-out";
  for (int i = 1; i + 1 < argc; ++i) if (!std::strcmp(argv[i], "--out")) out = argv[i + 1];
  fs::remove_all(out);
  fs::create_directories(out);
  const fs::path V = out / "VST3";

  // ---- the letters of a tile
  const struct { const char *name, *maker, *want; } ini[] = {
      {"ValhallaDelay", "Valhalla DSP, LLC", "VD"}, {"Kick 3", "Sonic Academy", "K3"}, {"Serum 2", "Xfer Records", "S2"}, {"Kontakt 8", "Native Instruments", "K8"},
      {"Pro-Q 4", "FabFilter", "PQ4"}, {"FabFilter Pro-Q 4", "FabFilter", "PQ4"}, {"Melodyne", "Celemony", "Me"}, {"OTT", "Xfer Records", "OTT"}, {"RC-20 Retro Color", "XLN", "R20"},
      {"TR-808", "Roland", "TR"}, {"", "", ""}, {"\xE9\x9F\xB3", "", "\xE9\x9F\xB3"}};
  for (auto& x : ini) {
    const std::string got = dev::plugInitials(x.name, x.maker);
    check(got == x.want, std::string(x.name) + " -> " + got);
  }

  // ---- reading pictures
  const std::string A = logo(0xffd0453a, 0);
  check(decodePic(A) != nullptr, "a PNG");
  check(decodePic(icns(entry("TOC ", be(1)) + entry("ic04", "ARGBxxxx") + entry("ic08", A))) != nullptr, "an icns with a PNG inside");
  {  // the old packed kind: a run of 128 x 128 for each colour, and a mask
    std::string rgb(4, '\0');
    for (int c : {200, 100, 50}) { int n = 128 * 128; while (n > 0) { int k = std::min(n, 130); if (n - k && n - k < 3) k -= 3; rgb += (char)(k + 125); rgb += (char)c; n -= k; } }
    auto im = decodePic(icns(entry("it32", rgb) + entry("t8mk", std::string(128 * 128, '\xff'))));
    SkPixmap pm;
    check(im && im->width() == 128 && im->peekPixels(&pm) && pm.getColor(64, 64) == SkColorSetRGB(200, 100, 50), "an old icns (packed colours and a mask)");
  }
  for (size_t cut : {5u, 9u, 20u, 300u}) check(!decodePic(icns(entry("ic08", A)).substr(0, cut)), "a cut-off icns is no picture (" + std::to_string(cut) + ")");
  check(!decodePic(std::string(5000, 'x')), "rubbish is no picture");
  check(plainImage(decodePic(png(300, 200, [](SkCanvas* c) { c->clear(SK_ColorBLACK); })).get()), "a black window is no picture");
  check(!plainImage(decodePic(window(0xff20242e, 0xff3fd0a0)).get()), "a drawn window is one");

  // ---- the pretend plug-ins
  std::vector<PicWant> want;
  const std::string id(31, '0');
  auto plug = [&](const std::string& name, const std::string& maker, char n) {
    PicWant w;
    w.path = (V / (name + ".vst3")).string();
    w.uid = id + n;
    w.type = dev::plugType(w.path, w.uid);
    w.name = name; w.vendor = maker; w.stamp = "1";
    fs::create_directories(V / (name + ".vst3") / "Contents" / "Resources");
    want.push_back(w);
    return V / (name + ".vst3") / "Contents";
  };
  put(plug("Serum 2", "Xfer Records", '1') / "Resources/Snapshots" / (id + "1_snapshot.png"), window(0xff1c2230, 0xff3f9ae0));
  put(V / "Serum 2.vst3/Contents/Resources/Snapshots" / (id + "1_snapshot_2.0x.png"), window(0xff1c2230, 0xff40e0a0));
  put(V / "Serum 2.vst3/Contents/Resources/Snapshots" / "other.png", A);
  auto k = plug("Kontakt 8", "Native Instruments", '2');
  put(k / "Resources/Other.icns", icns(entry("ic08", A)));
  put(k / "Resources/Kontakt.icns", icns(entry("ic08", logo(0xff2f7fe0, 1))));
  put(k / "Info.plist", plist("Kontakt"));
  const std::string shared = icns(entry("ic08", logo(0xffe0a030, 2))), stock = icns(entry("ic08", logo(0xff777777, 1)));
  put(plug("Pro-Q 4", "FabFilter", '3') / "Resources/FF.icns", shared);
  put(plug("Pro-L 2", "FabFilter", '4') / "Resources/FF.icns", shared);
  put(plug("Alpha", "One", '5') / "Resources/icon.icns", stock);
  put(plug("Beta", "Two", '6') / "Resources/icon.icns", stock);
  put(plug("Broken", "Three", '7') / "Resources/icon.icns", icns(entry("ic08", A)).substr(0, 200));
  plug("ValhallaDelay", "Valhalla DSP, LLC", '8');
  put(V / "Win.vst3/PlugIn.ico", "");
  plug("Kick 3", "Sonic Academy", '9');

  const auto apps = findApps({(out / "Apps").string()});
  check(apps.empty(), "no apps where there are none");
  put(out / "Apps/Sonic Academy/Kick 3.app/Contents/Resources/K.icns", icns(entry("ic08", logo(0xffc03060, 0))));
  const auto some = findApps({(out / "Apps").string()});
  check(some.count("kick3") == 1, "an app two folders down");
  check(findPic(want.back(), some).kind == RawPic::Icon, "the logo of the maker's app of the same name");

  // ---- the worker
  const std::string dir = (out / "kept").string();
  std::map<std::string, PicGot> got;
  int wakes = 0;
  auto run = [&](PicWork& w) { check(w.wait(20), "the worker ends"); for (auto& g : w.take()) got[g.type] = std::move(g); };
  auto kind = [&](size_t i) { return got[want[i].type].pic.kind; };
  {
    PicWork w(dir, [&] { ++wakes; });
    w.look(want);
    run(w);
    check(got.size() == want.size() && wakes == 1, "one answer for every plug-in, in one go");
    check(kind(0) == PlugPic::Window && !got[want[0].type].wantsShot, "Serum 2: the picture it brings along");
    check(kind(1) == PlugPic::Logo, "Kontakt 8: its own icon");
    check(kind(2) == PlugPic::MakerLogo && kind(3) == PlugPic::MakerLogo && got[want[2].type].wantsShot, "FabFilter: the maker's logo on several");
    check(kind(4) == PlugPic::None && kind(5) == PlugPic::None, "an icon of several makers says nothing");
    check(kind(6) == PlugPic::None, "a broken icon");
    check(kind(7) == PlugPic::None && got[want[7].type].wantsShot, "ValhallaDelay: nothing, a picture of its window would help");
    auto& s = got[want[0].type].pic;
    check(s.small && s.small->width() <= dev::kPlugPicSmallW && s.small->height() <= dev::kPlugPicSmallH && !s.large, "kept small");
    w.large(want[0].type);
    run(w);
    check(got[want[0].type].pic.large && got[want[0].type].pic.large->width() == 252, "the large one when asked for");
    // a window that was empty, then one that was not
    const std::string f = (out / "w.raw").string();
    put(f, raw(400, 300, [](int, int) { return 0x000000u; }));
    w.shot(want[7].type, f);
    run(w);
    check(kind(7) == PlugPic::None && !fs::exists(f), "an empty picture of a window is thrown away");
    put(f, raw(400, 300, [](int x, int y) { return (x / 40 + y / 40) % 2 ? 0xd0b060u : 0x203040u; }));
    w.shot(want[7].type, f);
    run(w);
    check(kind(7) == PlugPic::Window && got[want[7].type].shots == 1, "ValhallaDelay: its window");
    put(f, raw(400, 300, [](int x, int y) { return y < 60 ? 0xe05050u : x % 80 < 40 ? 0x303848u : 0x404a5cu; }));
    w.picture(want[3].type, f, [] { return true; });
    run(w);
    check(kind(3) == PlugPic::Window && got[want[3].type].ended, "a picture of its window beats the maker's logo");
    w.picture(want[2].type, f, [] { return false; });
    run(w);
    check(kind(2) == PlugPic::MakerLogo && got[want[2].type].ended && !got[want[2].type].shots, "a plug-in that crashed keeps what it had");
    auto index = [&] { std::ifstream i(out / "kept" / "index.json", std::ios::binary); return std::string(std::istreambuf_iterator<char>(i), {}); };
    check(index().find("it crashed or took too long") != std::string::npos, "and the list says why");
    w.picture(want[2].type, f, [&] { put(f + ".txt", "the plug-in did not draw"); return false; });
    run(w);
    check(index().find("the plug-in did not draw") != std::string::npos && !fs::exists(f + ".txt"), "with the reason it gave");
    put(f, raw(400, 300, [](int x, int y) { return (x / 40 + y / 40) % 2 ? 0xd0b060u : 0x203040u; }));
    w.picture(want[2].type, f, [] { return true; });
    run(w);
    check(kind(2) == PlugPic::Window && index().find("\"why\"") == std::string::npos, "until it has a picture");
  }
  {  // the next start: everything from the disk, nothing looked for again
    fs::rename(V, out / "gone");
    got.clear();
    PicWork w(dir, [] {});
    w.look(want);
    run(w);
    check(kind(0) == PlugPic::Window && kind(1) == PlugPic::Logo && kind(7) == PlugPic::Window && got[want[7].type].shots == 1, "the next start reads what was kept");
    fs::rename(out / "gone", V);
    auto newer = want;
    newer[7].stamp = "2";
    w.look(newer);
    run(w);
    check(kind(7) == PlugPic::Window && got[want[7].type].shots == 0, "an update keeps the picture and takes a new one");
  }
  {  // the app closes while a plug-in hangs
    const auto t0 = std::chrono::steady_clock::now();
    {
      PicWork w((out / "kept2").string(), [] {});
      w.picture("x", "x", [] { std::this_thread::sleep_for(std::chrono::seconds(4)); return false; });
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    check(std::chrono::steady_clock::now() - t0 < std::chrono::seconds(1), "closing does not wait for a plug-in that hangs");
  }

  // ---- drawing: the sizes of the Browser
  static const TextKit kit(makeSystemFontMgr());
  dev::setPlugPicText(&kit);
  ScanList L;
  for (auto& w : want) { Found p; p.name = w.name; p.vendor = w.vendor; p.path = w.path; p.uid = w.uid; p.version = "1"; (w.uid.back() < '3' ? p.inst : p.fx) = true; L.plugins.push_back(p); }
  auto defs = browserDefs(L);
  std::vector<std::string> asked;
  dev::askLargePlugPic = [&](const std::string& t) { asked.push_back(t); };
  const uint64_t v = dev::plugPicVersion();
  for (auto& [t, g] : got) dev::setPlugPic(t, g.pic);
  dev::plugPicsMoved();
  check(dev::plugPicVersion() > v, "the version goes up");
  const float S = 2;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1180, 640));
  SkCanvas* c = surf->getCanvas();
  c->clear(0xff1b1e26);
  c->scale(S, S);
  const ui::Theme th = ui::Theme::load("orbit");
  float x = 10;
  for (auto& d : defs) {
    const auto st = dev::DeviceState::fresh(d, "card");
    auto draw = [&](const SkRect& r) { dev::drawPicture(c, r, dev::PicArgs{d, st, d.color, th, true}); };
    draw(SkRect::MakeXYWH(x, 10, 34, 20));
    x += 40;
  }
  check(asked.empty(), "a row needs only the small image");
  x = 10;
  float y = 40;
  for (auto& d : defs) {
    const auto st = dev::DeviceState::fresh(d, "card");
    if (x + 122 > 590) { x = 10; y += 92; }
    dev::drawPicture(c, SkRect::MakeXYWH(x, y, 122, 82), dev::PicArgs{d, st, d.color, th, true});
    x += 128;
  }
  const size_t n = asked.size();
  check(n >= 3, "large ones are asked for");
  {
    const auto st = dev::DeviceState::fresh(defs[0], "card");
    dev::drawPicture(c, SkRect::MakeXYWH(138, 224, 122, 82), dev::PicArgs{defs[0], st, defs[0].color, th, true});
    check(asked.size() == n, "and only once");
  }
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < 100; ++i) for (auto& d : defs) dev::drawPlugPic(c, SkRect::MakeXYWH(300, 280, 34, 20), d);
  std::printf("     one small picture takes %.1f us to draw (CPU)\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 100 / (double)defs.size());
  SkPixmap pm;
  surf->peekPixels(&pm);
  SkFILEWStream f((out / "plug-pics.png").string().c_str());
  SkPngEncoder::Encode(&f, pm, {});
  std::printf(gFails ? "%d FAILED\n" : "all passed\n", gFails);
  return gFails ? 1 : 0;
}
