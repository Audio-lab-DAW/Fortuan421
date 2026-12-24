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
#include <map>
#include <mutex>
#include <set>
#include <thread>

#include "core/safe_text.h"
#include "core/text.h"
#include "core/ui/theme.h"
#include "devices/catalog.h"
#include "devices/pictures.h"
#include "devices/plug_marks.h"
#include "devices/plug_pics.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkRRect.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "plugins/logo_net.h"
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
// a pretend web: answers by address, counts what was asked
struct FakeWeb {
  std::map<std::string, std::string> pages;
  std::vector<std::string> asked;
  std::mutex m;
};
class FakeHttp : public ai::Http {
 public:
  explicit FakeHttp(FakeWeb* w) : fW(w) {}
  ai::HttpResponse send(const ai::HttpRequest& r) override {
    std::lock_guard<std::mutex> g(fW->m);
    fW->asked.push_back(r.url);
    auto it = fW->pages.find(r.url);
    ai::HttpResponse a;
    a.status = it == fW->pages.end() ? 404 : 200;
    if (it != fW->pages.end()) a.body = it->second;
    return a;
  }

 private:
  FakeWeb* fW;
};

// every plug-in a logo: its kind, the marks, the makers' logos from a pretend web; draws DIR/plug-logos.png
void logosAndMarks(const fs::path& out) {
  // ---- what a plug-in does
  struct K { const char* name; const char* maker; const char* cats; bool inst; const char* want; };
  const K ks[] = {
      // the list
      {"Pro-Q 4", "FabFilter", "Fx|EQ", false, "eq"}, {"FabFilter Pro-L 2", "FabFilter", "", false, "limiter"}, {"Serum 2", "Xfer Records", "Instrument|Synth", true, "wavetable"},
      {"SerumFX", "Xfer Records", "Fx", false, "fx"}, {"OTT", "Xfer Records", "Fx|Dynamics", false, "multiband"}, {"Kontakt 8", "Native Instruments", "Instrument|Sampler", true, "sampler"},
      {"Massive X", "Native Instruments GmbH", "", true, "wavetable"}, {"ValhallaVintageVerb", "Valhalla DSP, LLC", "Fx|Reverb", false, "reverb"},
      {"ValhallaDelay", "Valhalla DSP, LLC", "", false, "delay"}, {"Ozone 11 Maximizer", "iZotope, Inc.", "Fx|Mastering", false, "limiter"},
      {"Ozone 11", "iZotope", "", false, "strip"}, {"Kick 3", "Sonic Academy", "", true, "kick"}, {"Decapitator", "Soundtoys", "", false, "dist"},
      {"Sylenth1", "LennarDigital", "", true, "synth"}, {"Omnisphere", "Spectrasonics", "", true, "library"}, {"Keyscape 2", "Spectrasonics", "", true, "piano"},
      {"Melodyne", "Celemony", "Fx", false, "pitch"}, {"Auto-Tune Pro 11", "Antares", "", false, "pitch"}, {"RC-20 Retro Color", "XLN Audio", "", false, "lofi"},
      {"Diva", "u-he", "", true, "synth"}, {"kHs Reverb", "Kilohearts", "", false, "reverb"}, {"Abyss", "Dawesome", "", true, "atmos"}, {"Cthulhu", "Xfer Records", "", true, "seq"},
      {"Pigments", "Arturia", "", true, "wavetable"}, {"SSL E-Channel Stereo", "Waves", "", false, "strip"}, {"CLA-2A Mono", "Waves", "", false, "comp"},
      {"TAL-U-NO-LX-V2", "TAL Software", "", true, "synth"}, {"Dexed", "Digital Suburban", "", true, "fm"}, {"AUBandpass", "Apple", "", false, "filter"},
      // listed, but under another maker's name or none: only a name long enough to be no accident
      {"Serum", "", "", true, "wavetable"}, {"Decapitator", "Some Bundle", "", false, "dist"}, {"OTT", "Somebody Else", "", false, "multiband"},
      {"One", "Somebody Else", "", true, "inst"},
      // not listed: the name
      {"SuperVerb", "Nobody", "", false, "reverb"}, {"Tape Echo", "Nobody", "", false, "delay"}, {"ProEQ", "Nobody", "", false, "eq"}, {"Sequencer FX", "Nobody", "", false, "fx"},
      {"Bus Compressor", "Nobody", "", false, "comp"}, {"Brickwall Limiter", "Nobody", "Fx|Dynamics", false, "limiter"}, {"Grand Piano", "Nobody", "Instrument|Sampler", true, "piano"},
      {"Sampler One", "Nobody", "", true, "sampler"}, {"808 Kick Lab", "Nobody", "", true, "kick"},
      // not listed: the category, which beats a name of another family
      {"Space Station", "Nobody", "Fx|Delay", false, "delay"}, {"Zzyzx", "Nobody", "Fx|Modulation", false, "chorus"}, {"Zzyzx", "Nobody", "audio-effect|reverb|stereo", false, "reverb"},
      {"Zzyzx", "Nobody", "Instrument|Drum", true, "drums"}, {"Zzyzx", "Nobody", "instrument|synthesizer", true, "synth"},
      // nothing known: still a mark
      {"Zzyzx", "Nobody", "", false, "fx"}, {"Zzyzx", "", "", true, "inst"}, {"", "", "", false, "fx"}};
  for (auto& k : ks) {
    const std::string got = dev::plugKind(k.name, k.maker, k.cats, k.inst);
    check(got == k.want, std::string(k.name) + " (" + k.maker + ", " + k.cats + ") is " + got);
  }
  check(dev::plugMakerOf("FabFilter", "Pro-Q 4").site == "fabfilter.com" && dev::plugMakerOf("FabFilter").color != 0, "a listed maker has a site and a colour");
  check(dev::plugMakerOf("Wavesfactory", "Spectre").key == "wavesfactory" && dev::plugMakerOf("Waves Audio Ltd.", "L2").key == "waves", "Waves is not Wavesfactory");
  check(dev::plugMakerOf("Digital Suburban", "Dexed").key == "digitalsuburban", "TAL is not in Digital Suburban");
  check(dev::plugMakerOf("Nobody", "Zzyzx").key.empty(), "an unknown maker is none of them");
  check(dev::plugCatalogueNumber() >= 1, "the list is compiled in");
  check(!dev::setPlugCatalogue("# Fortuan plug-in catalogue 0\n@ Nobody | nobody.example | 112233\nZzyzx = reverb\n") && !dev::setPlugCatalogue("<html>not found</html>"), "an older list or a page that is none is not taken");

  // ---- the marks
  int kinds = 0, drawn = 0;
  std::set<std::string> pictures;
  for (bool inst : {false, true})
    for (auto& k : dev::plugMarkKinds(inst)) {
      ++kinds;
      auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(68, 40));
      s->getCanvas()->clear(SK_ColorBLACK);
      dev::drawPlugMark(s->getCanvas(), SkRect::MakeWH(68, 40), k, {SK_ColorWHITE, SK_ColorWHITE, 0xffffd166, SK_ColorBLACK});
      SkPixmap pm;
      s->peekPixels(&pm);
      int lit = 0;
      for (int y = 0; y < 40; ++y) for (int x = 0; x < 68; ++x) lit += SkColorGetR(pm.getColor(x, y)) > 128;
      drawn += lit > 120;
      pictures.insert(std::string((const char*)pm.addr(), pm.computeByteSize()));
      if (!*dev::plugKindName(k)) check(false, k + " has no name");
    }
  check(kinds >= 45 && drawn == kinds, std::to_string(drawn) + " of " + std::to_string(kinds) + " marks draw something to see");
  check((int)pictures.size() == kinds, "no two marks are alike");
  for (auto& k : ks) if (!dev::hasPlugMark(k.want)) check(false, std::string(k.want) + " has no mark");
  check(dev::hasPlugMark("fx") && dev::hasPlugMark("inst") && !dev::hasPlugMark("nothing"), "the two marks for everything else are there");

  // ---- the makers' logos from the web
  check(iconLinks("<html><head><link rel=\"icon\" href=\"/favicon-32.png\" sizes=\"32x32\"><link rel='apple-touch-icon' href='https://cdn.example.com/touch.png'>"
                  "<link rel=icon type=image/svg+xml href=/logo.svg><link rel=\"stylesheet\" href=\"/a.css\"><link rel=\"mask-icon\" href=\"/m.png\"></head>"
                  "<body><link rel=\"icon\" href=\"/late.png\"></body></html>", "maker.example") ==
        std::vector<std::string>{"https://cdn.example.com/touch.png", "https://maker.example/favicon-32.png", "https://maker.example/apple-touch-icon.png", "https://maker.example/favicon.ico"},
        "a page's icons: the touch icon first, no SVG, no style sheet, nothing after the head");
  check(iconLinks("", "maker.example").size() == 2 && iconLinks("<link rel=icon href=\"javascript:x\"><link rel=icon href=\"ftp://x/y.png\"><link rel=icon href=\"data:image/png;base64,AAAA\">", "m.example").size() == 2,
        "no page, or strange addresses: only the two usual places");
  FakeWeb web;
  web.pages["https://fabfilter.com/"] = "<head><link rel=\"apple-touch-icon\" sizes=\"180x180\" href=\"/img/touch.png\"></head>";
  web.pages["https://fabfilter.com/img/touch.png"] = logo(0xffe39a2f, 0);
  web.pages["https://www.xferrecords.com/"] = "<head></head>";                       // only with www, and only a favicon
  web.pages["https://www.xferrecords.com/favicon.ico"] = logo(0xff2b8fc9, 1);
  web.pages["https://valhalladsp.com/"] = "<head><link rel=\"icon\" href=\"blank.png\"></head>";
  web.pages["https://valhalladsp.com/blank.png"] = png(64, 64, [](SkCanvas* c) { c->clear(SK_ColorWHITE); });  // one colour: no logo
  web.pages["https://soundtoys.com/"] = "<head><link rel=\"icon\" href=\"/wide.png\"></head>";
  web.pages["https://soundtoys.com/wide.png"] = png(400, 80, [](SkCanvas* c) { c->clear(SK_ColorWHITE); c->drawRect(SkRect::MakeWH(200, 80), fill(SK_ColorRED)); });  // a banner
  web.pages[kPlugListUrl] = "# Fortuan plug-in catalogue 99999\n@ Nobody | nobody.example | 30a0d0\nZzyzx = reverb\n";
  const std::vector<LogoWant> makers = {{"fabfilter", "fabfilter.com"}, {"xferrecords", "xferrecords.com"}, {"valhalladsp", "valhalladsp.com"}, {"soundtoys", "soundtoys.com"}, {"analogobsession", ""}};
  const std::string dir = (out / "net").string();
  fs::remove_all(out / "net");
  auto http = [&web] { return std::unique_ptr<ai::Http>(new FakeHttp(&web)); };
  std::map<std::string, sk_sp<SkImage>> logos;
  {
    LogoNet net(dir, [] {}, http);
    net.look(makers, false, dev::plugCatalogueNumber());
    check(net.wait(10) && web.asked.empty() && net.take().empty(), "switched off: nothing is asked, anywhere");
    net.look(makers, true, dev::plugCatalogueNumber());
    check(net.wait(10), "switched on: it ends");
    for (auto& g : net.take()) logos[g.key] = g.logo;
    check(logos.size() == 2 && logos.count("fabfilter") && logos.count("xferrecords"), "a touch icon and a favicon became logos; a plain image and a banner did not");
    check(logos["fabfilter"] && logos["fabfilter"]->width() <= 128 && fs::exists(out / "net/makers/fabfilter.png"), "kept small on disk");
    const std::string list = net.takeList();
    check(dev::plugCatalogueNumberOf(list) == 99999, "a newer list came from GitHub");
    for (auto& u : web.asked) if (u.compare(0, 8, "https://") != 0) check(false, "asked without https: " + u);
    const size_t n = web.asked.size();
    net.look(makers, true, 99999);
    check(net.wait(10) && web.asked.size() == n, "nothing is asked twice: not the logos, not the sites without one, not the list");
    check(net.kept() == 2, "two logos kept");
  }
  {
    const size_t n = web.asked.size();
    LogoNet net(dir, [] {}, http);
    net.look(makers, false, dev::plugCatalogueNumber());
    check(net.wait(10) && net.take().size() == 2 && web.asked.size() == n, "the next start reads the kept logos without the web");
    check(dev::plugCatalogueNumberOf(net.takeList()) == 99999, "and the kept list");
  }
  for (auto& [k, im] : logos) dev::setMakerLogo(k, im);
  check(dev::makerLogo("fabfilter") && !dev::makerLogo("nobody"), "the Browser has them");

  // ---- the picture: a browser's worth of plug-ins, small as in a row and large as on a card
  static const TextKit kit(makeSystemFontMgr());
  dev::setPlugPicText(&kit);
  struct P { const char* name; const char* maker; const char* cats; bool inst; };
  const P ps[] = {
      {"Pro-Q 4", "FabFilter", "Fx|EQ", false}, {"Pro-L 2", "FabFilter", "", false}, {"Pro-C 2", "FabFilter", "", false}, {"Saturn 2", "FabFilter", "", false}, {"Timeless 3", "FabFilter", "", false},
      {"Serum 2", "Xfer Records", "", true}, {"OTT", "Xfer Records", "", false}, {"LFOTool", "Xfer Records", "", false}, {"Cthulhu", "Xfer Records", "", true},
      {"ValhallaVintageVerb", "Valhalla DSP, LLC", "", false}, {"ValhallaDelay", "Valhalla DSP, LLC", "", false}, {"ValhallaSupermassive", "Valhalla DSP, LLC", "", false},
      {"Kontakt 8", "Native Instruments", "", true}, {"Massive X", "Native Instruments", "", true}, {"Battery 4", "Native Instruments", "", true}, {"FM8", "Native Instruments", "", true},
      {"Guitar Rig 7", "Native Instruments", "", false}, {"Raum", "Native Instruments", "", false}, {"Omnisphere", "Spectrasonics", "", true}, {"Keyscape", "Spectrasonics", "", true},
      {"Trilian", "Spectrasonics", "", true}, {"Diva", "u-he", "", true}, {"Zebra2", "u-he", "", true}, {"Pigments", "Arturia", "", true}, {"Mini V4", "Arturia", "", true},
      {"B-3 V2", "Arturia", "", true}, {"Sylenth1", "LennarDigital", "", true}, {"Vital", "Vital Audio", "", true}, {"Kick 3", "Sonic Academy", "", true},
      {"Decapitator", "Soundtoys", "", false}, {"EchoBoy", "Soundtoys", "", false}, {"Little AlterBoy", "Soundtoys", "", false}, {"MicroShift", "Soundtoys", "", false},
      {"CLA-2A", "Waves", "", false}, {"SSL G-Master Buss Compressor", "Waves", "", false}, {"L2 Ultramaximizer", "Waves", "", false}, {"H-Delay", "Waves", "", false},
      {"Ozone 11", "iZotope", "", false}, {"RX 11 Voice De-noise", "iZotope", "", false}, {"Nectar 4", "iZotope", "", false}, {"Trash", "iZotope", "", false},
      {"Auto-Tune Pro", "Antares", "", false}, {"Melodyne", "Celemony", "", false}, {"soothe2", "oeksound", "", false}, {"Gullfoss", "Soundtheory", "", false},
      {"RC-20 Retro Color", "XLN Audio", "", false}, {"Addictive Drums 2", "XLN Audio", "", true}, {"Superior Drummer 3", "Toontrack", "", true}, {"ShaperBox 3", "Cableguys", "", false},
      {"Phase Plant", "Kilohearts", "", true}, {"kHs Chorus", "Kilohearts", "", false}, {"kHs Phaser", "Kilohearts", "", false}, {"Portal", "Output", "", false}, {"LABS", "Spitfire Audio", "", true},
      {"SPAN", "Voxengo", "", false}, {"Youlean Loudness Meter 2", "Youlean", "", false}, {"TDR Nova", "Tokyo Dawn Labs", "", false}, {"Pianoteq 8", "Modartt", "", true},
      {"Archetype Plini", "Neural DSP", "", false}, {"Scaler 2", "Plugin Boutique", "", true}, {"Abyss", "Dawesome", "", true}, {"Dexed", "Digital Suburban", "", true},
      {"Voltage Modular", "Cherry Audio", "", true}, {"AUSoundFieldPanner", "Apple", "", false},
      {"MySynth", "Bedroom Coder", "Instrument|Synth", true}, {"Wobble Bass", "Bedroom Coder", "", true}, {"StringMachine", "Tiny Plugins", "", true}, {"Brass Section", "Tiny Plugins", "", true},
      {"Strummer", "Tiny Plugins", "", true}, {"Organ Donor", "Tiny Plugins", "", true}, {"StereoWidener", "Tiny Plugins", "", false}, {"Transient Tamer", "Tiny Plugins", "", false},
      {"Noise Gate", "Tiny Plugins", "", false}, {"TremPan", "Tiny Plugins", "", false}, {"Zzyzx", "", "", false}, {"Qwfp", "", "", true}};
  std::vector<dev::DeviceDef> defs;
  for (auto& p : ps) {
    dev::DeviceDef d;
    d.type = dev::plugType(std::string("/x/") + p.name + ".vst3", "");
    d.path = std::string("/x/") + p.name + ".vst3";
    d.name = p.name;
    d.inst = p.inst;
    d.cats = p.cats;
    d.desc = std::string(p.maker) + (*p.maker ? " \xC2\xB7 VST3" : "VST3");
    defs.push_back(d);
  }
  const float S = 2;
  const int cols = 4, rows = (int)(defs.size() + cols - 1) / cols;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul((int)(S * (cols * 180 + 16 + 5 * 132 + 10)), (int)(S * std::max(rows * 26 + 20, 5 * 92 + 20))));
  SkCanvas* c = surf->getCanvas();
  c->clear(0xff1b1e26);
  c->scale(S, S);
  int plainTiles = 0;
  for (size_t i = 0; i < defs.size(); ++i) {
    const float x = 10 + (float)(i % cols) * 180, y = 10 + (float)(i / cols) * 26;
    const SkRect r = SkRect::MakeXYWH(x, y, 34, 20);
    dev::drawPlugPic(c, r, defs[i], 4, dev::PlugTile::Logo);
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(0xffd9dde6);
    utf8::draw(c, defs[i].name, x + 42, y + 14, kit.inter(500, 11), p);
    SkPixmap pm;
    surf->peekPixels(&pm);
    std::set<SkColor> seen;  // a tile with a mark has more than its ground's few colours
    for (int yy = 2; yy < 38; yy += 2) for (int xx = 2; xx < 66; xx += 2) seen.insert(pm.getColor((int)(x * S) + xx, (int)(y * S) + yy));
    plainTiles += seen.size() < 12;
  }
  check(plainTiles == 0, "every plug-in shows a mark or a logo, none an empty tile");
  const char* large[] = {"Pro-Q 4", "Serum 2", "ValhallaVintageVerb", "Kontakt 8", "Decapitator", "Kick 3", "Ozone 11", "Diva", "Superior Drummer 3", "Melodyne", "ShaperBox 3",
                         "SPAN", "Pianoteq 8", "OTT", "Omnisphere", "RC-20 Retro Color", "Archetype Plini", "Voltage Modular", "Scaler 2", "LABS", "MySynth", "Brass Section", "Zzyzx", "Qwfp", "FM8"};
  int li = 0;
  for (const char* n : large)
    for (auto& d : defs)
      if (d.name == n) {
        dev::drawPlugPic(c, SkRect::MakeXYWH(10 + (float)cols * 180 + 16 + (float)(li % 5) * 132, 10 + (float)(li / 5) * 92, 122, 82), d, 6, dev::PlugTile::Logo);
        ++li;
      }
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < 50; ++i) for (auto& d : defs) dev::drawPlugPic(c, SkRect::MakeXYWH(-100, -100, 34, 20), d, 4, dev::PlugTile::Logo);
  std::printf("     one logo tile takes %.1f us to draw (CPU)\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 50 / (double)defs.size());
  SkPixmap pm;
  surf->peekPixels(&pm);
  SkFILEWStream f((out / "plug-logos.png").string().c_str());
  SkPngEncoder::Encode(&f, pm, {});
  for (auto& [k, im] : logos) dev::setMakerLogo(k, nullptr);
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
  const ui::Theme th = ui::Theme::load("classic");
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
  check(n >= 1, "a large logo is asked for");
  for (auto& d : defs) dev::drawPlugPic(c, SkRect::MakeXYWH(300, 330, 122, 82), d, 6, dev::PlugTile::Window);
  check(asked.size() >= 3, "and the large pictures of windows, where the device shows them");
  const size_t n2 = asked.size();
  {
    const auto st = dev::DeviceState::fresh(defs[0], "card");
    dev::drawPicture(c, SkRect::MakeXYWH(138, 224, 122, 82), dev::PicArgs{defs[0], st, defs[0].color, th, true});
    check(asked.size() == n2, "and only once");
  }
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < 100; ++i) for (auto& d : defs) dev::drawPlugPic(c, SkRect::MakeXYWH(300, 280, 34, 20), d);
  std::printf("     one small picture takes %.1f us to draw (CPU)\n", std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / 100 / (double)defs.size());
  SkPixmap pm;
  surf->peekPixels(&pm);
  logosAndMarks(out);
  SkFILEWStream f((out / "plug-pics.png").string().c_str());
  SkPngEncoder::Encode(&f, pm, {});
  std::printf(gFails ? "%d FAILED\n" : "all passed\n", gFails);
  return gFails ? 1 : 0;
}
