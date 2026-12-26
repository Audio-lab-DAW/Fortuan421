// Fortuan Native (task NUI stage 13): headless checks of the plug-in side of the app.
//   fortuan_native_plugins_test --out DIR
// A fake engine answers the plug-in commands as 421Thalamus does (plugins, pluglist, plugparams, plugset, plugvals,
// plugpreset, editor) and records every line; the app (AppCore) runs on top of it. Exit code 0 = every check passed.
// DIR gets plugins-window.png, plugin-device.png and editor.png.
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <mutex>
#include <atomic>
#include <thread>
#include <string>
#include <vector>

#include "core/app_core.h"
#include "mixer/mixer.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "frame/settings.h"
#include "plugins/plugins.h"
#include "plugins/pic_keeper.h"
#include "plugins/preset_keeper.h"
#include "devices/plug_face.h"
#include "devices/plug_presets.h"
#include "../../engine/plug/plug_frame.h"
#include "core/ui/win_tab.h"
#include "arrange/arrange.h"
#include "devices/browser.h"
#include "devices/song_link.h"
#include "song/knobs.h"
#include "song/engine.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using namespace fn::plug;
using fn::ui::View;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}

// ---- the fake engine ------------------------------------------------------------------------------------------------
std::vector<std::string> gLines;   // every protocol line the app sent
std::string gAraKey, gAraData;   // task ARA: the ARA plug-in the fake engine has loaded, and its document's bytes
std::vector<std::pair<std::string, std::string>> gQueue;  // answers to give at the next poll
song::Engine* gEngine = nullptr;
std::string gState = "QUJD";       // what the plug-ins' settings are right now
std::string gScene;                // the last scene the app sent
std::string gCameWith;             // the preset the plug-in on screen was made with

const char* kScan = R"J({"re":"plugins","ok":true,"hostArch":"arm64","folders":["/Library/Audio/Plug-Ins/VST3"],"bundles":[
 {"path":"/V/Zeta Synth.vst3","archs":"arm64","ok":true,"crashed":false,"timedOut":false,"wrongArch":false,"error":"","seconds":0.4,
  "plugins":[{"name":"Zeta Synth","vendor":"Test","version":"1","uid":"U1","categories":"Instrument|Synth","instrument":true,"effect":false}]},
 {"path":"/V/Alpha EQ.vst3","archs":"arm64","ok":true,"crashed":false,"timedOut":false,"wrongArch":false,"error":"","seconds":0.2,
  "plugins":[{"name":"Alpha EQ","vendor":"Test","version":"2","uid":"U2","categories":"Fx|EQ","instrument":false,"effect":true}]},
 {"path":"/V/Melo.vst3","archs":"arm64","ok":true,"crashed":false,"timedOut":false,"wrongArch":false,"error":"","seconds":0.3,
  "plugins":[{"name":"Melo","vendor":"Cele","version":"5","uid":"U3","categories":"Fx","instrument":false,"effect":true,"ara":{"gen":"2.0","content":"notes","stretch":true}}]},
 {"path":"/V/Old.vst3","archs":"x86_64","ok":false,"crashed":false,"timedOut":false,"wrongArch":true,"error":"Intel only","seconds":0,"plugins":[]},
 {"path":"/V/Slow.vst3","archs":"arm64","ok":false,"crashed":false,"timedOut":true,"error":"took longer than 30 seconds","seconds":30,"plugins":[]},
 {"path":"/V/Bad.vst3","archs":"arm64","ok":false,"crashed":true,"timedOut":false,"error":"crashed (signal 11)","seconds":1,"plugins":[]}],"plugins":3})J";

// the same computer later: what is known did not change, "Alpha EQ" is there as CLAP too, and "Bloom" is new
const char* kLater = R"J({"re":"plugins","ok":true,"hostArch":"arm64","folders":["/V","/C"],"looked":2,"bundles":[
 {"path":"/V/Zeta Synth.vst3","ok":true,"same":true,"stamp":"1:1","plugins":[]},
 {"path":"/V/Alpha EQ.vst3","ok":true,"same":true,"stamp":"2:2","plugins":[]},
 {"path":"/V/Melo.vst3","ok":true,"same":true,"stamp":"3:3","plugins":[]},
 {"path":"/V/Old.vst3","ok":true,"same":true,"stamp":"4:4","plugins":[]},
 {"path":"/V/Slow.vst3","ok":true,"same":true,"stamp":"5:5","plugins":[]},
 {"path":"/V/Bad.vst3","ok":true,"same":true,"stamp":"6:6","plugins":[]},
 {"path":"/C/Alpha EQ.clap","ok":true,"stamp":"7:7","error":"","plugins":[{"name":"Test Alpha EQ","vendor":"Test","version":"2","uid":"C1","categories":"Fx|EQ","instrument":false,"effect":true}]},
 {"path":"/C/Bloom.clap","ok":true,"stamp":"8:8","error":"","plugins":[{"name":"Bloom","vendor":"Test","version":"1","uid":"C2","categories":"Fx|Reverb","instrument":false,"effect":true}]}]})J";
const char* gScan = kScan;

// a picture of a plug-in's window as the engine writes it (engine/plug/plug_snap.h)
void writeSnap(const std::string& file) {
  const uint32_t d[2] = {300, 200};
  std::string s = "FNPX" + std::string((const char*)d, 8);
  for (uint32_t i = 0; i < d[0] * d[1]; ++i) { const bool k = (i % 300 / 30 + i / 300 / 25) % 2; s += k ? "\xc0\x60\x40\xff" : "\x30\x38\x50\xff"; }
  std::ofstream(file, std::ios::binary).write(s.data(), (std::streamsize)s.size());
}

std::string paramsAnswer() {
  std::string s = R"({"re":"plugparams","ok":true,"key":"t1","params":[)";
  const char* names[] = {"Osc 1: Pitch", "Osc 1: Level", "Osc 1: Shape", "Osc 2: Pitch", "Osc 2: Level", "Osc 2: Shape",
                         "Filter Cutoff", "Filter Reso", "Filter Env", "Volume", "Mono", "Bypass"};
  for (int i = 0; i < 12; ++i) {
    int steps = (i == 10 || i == 11) ? 1 : 0;
    char b[256];
    std::snprintf(b, sizeof b, R"(%s{"id":%d,"n":"%s","u":"%s","d":0.5,"s":%d,"v":0.%d,"t":"T%d"%s})", i ? "," : "", 100 + i, names[i],
                  i == 6 ? "Hz" : "", steps, i % 10, i, i == 11 ? ",\"byp\":1" : "");
    s += b;
  }
  return s + R"(],"prs":")" + gCameWith + R"(","presets":[{"i":0,"n":"Init","src":"list","ref":"list:Init"},{"i":1,"n":"Warm","src":"list","ref":"list:Warm"},{"i":2,"n":"My","src":"file","ref":"file:/P/Test/My.vstpreset"}]})";
}

std::atomic<bool> gHang{false};  // the plug-in opened for a picture does not answer
class FakeEngine : public song::Engine {
 public:
  FakeEngine() { gEngine = this; }
  ~FakeEngine() override { gEngine = nullptr; }
  std::string name() const override { return "fake"; }
  bool hasSound() const override { return false; }
  void load(const std::string& scene, const std::string&, std::function<void(bool, std::string)> done) override { gScene = scene; done(true, ""); }
  bool loading() const override { return false; }
  void play(double) override {}
  void stop() override {}
  void setLoop(bool, double, double) override {}
  bool playing() const override { return false; }
  double beat(double) override { return 0; }
  double bpm() const override { return 120; }
  bool meters(std::vector<std::pair<std::string, song::Meter>>&) override { return false; }
  void poll() override {
    auto q = std::move(fDue);
    fDue.clear();
    for (auto& d : q) if (d.first) d.first(d.second);  // send() may be given no callback
  }
  bool pluginWindows() const override { return true; }
  WindowPicture windowPicture() const override {
    return [](const std::string& path, const std::string&, const std::string& file, int, const std::function<bool()>& stopped) {
      if (path.find("Melo") != std::string::npos) return false;
      while (gHang) { if (stopped()) return false; std::this_thread::sleep_for(std::chrono::milliseconds(5)); }
      writeSnap(file);
      return true;
    };
  }
  void setPluginsOff(bool off) override { offCalls.push_back(off); }
  void send(const std::string& line, std::function<void(const std::string&)> done) override {
    gLines.push_back(line);
    std::string c = cmdOf(line), a;
    if (c == "plugins") a = gScan;
    else if (c == "pluglist") a = R"({"re":"pluglist","ok":true,"loaded":[{"key":"t1","name":"Zeta Synth","vendor":"Test","instrument":true,"active":true})" +
                               (gAraKey.empty() ? std::string() : ",{\"key\":\"" + gAraKey + "\",\"name\":\"Melo\",\"vendor\":\"Cele\",\"instrument\":false,\"active\":true}") + "]}";
    else if (c == "ara") {  // task ARA: the engine's documents ('save' answers them, 'load' takes them)
      const std::string act = str(line, "\"action\":\"");
      if (act == "save") a = gAraData.empty() ? R"({"re":"ara","ok":true,"docs":[]})" : R"({"re":"ara","ok":true,"docs":[{"factory":"com.cele.melo","id":"melo-archive-1","name":"Melo","data":")" + gAraData + "\"}]}";
      else a = R"({"re":"ara","ok":true})";
    }
    else if (c == "plugparams") a = paramsAnswer();
    else if (c == "plugload") a = R"({"re":"plugload","ok":true})";
    else if (c == "plugstate") a = R"({"re":"plugstate","ok":true,"states":{")" + str(line, "\"key\":\"") + R"(":{"state":")" + gState + "\",\"latency\":0}}}";
    else if (c == "plugset") {
      int id = num(line, "\"id\":");
      a = R"({"re":"plugset","ok":true,"key":"t1","vals":[[)" + std::to_string(id) + ",0.7,\"seven\"]]}";
    } else if (c == "plugvals") a = R"({"re":"plugvals","ok":true,"key":"t1","all":false,"vals":[[106,0.9,"9 kHz"]]})";
    else if (c == "plugpreset") {
      std::string v;
      for (int i = 0; i < 12; ++i) v += (i ? "," : "") + std::string("[") + std::to_string(100 + i) + ",0.25,\"q\"]";
      a = R"({"re":"plugpreset","ok":true,"key":"t1","ref":"list:Warm","vals":[)" + v + "]}";
    } else if (c == "editor") {
      std::string act = str(line, "\"action\":\"");
      double z = line.find("\"zoom\":") != std::string::npos ? std::atof(line.c_str() + line.find("\"zoom\":") + 7) : 1;
      if (act == "open") a = R"({"re":"editor","ok":true,"key":"t1","open":true,"inApp":true,"resizable":true,"room":true,"width":500,"height":300})";
      else if (act == "zoom") a = "{\"re\":\"editor\",\"ok\":true,\"zoom\":" + std::to_string(z) + ",\"width\":" + std::to_string((int)(500 * z)) + ",\"height\":" + std::to_string((int)(300 * z)) + "}";
      else if (act == "size") a = "{\"re\":\"editor\",\"ok\":true,\"resizable\":true,\"width\":" + std::to_string(num(line, "\"w\":")) + ",\"height\":" + std::to_string(num(line, "\"h\":")) + "}";
      else if (act == "frame") a = R"({"re":"editor","ok":true,"inApp":true,"shown":true,"resizable":true,"zoom":1,"width":0,"height":0})";
      else if (act == "snap" && covered) a = R"({"re":"editor","ok":false,"ms":0,"covered":true,"error":"something lies over it"})";
      else if (act == "snap") { writeSnap(str(line, "\"file\":\"")); a = R"({"re":"editor","ok":true,"ms":4})"; }
      else a = R"({"re":"editor","ok":true})";
    } else a = R"({"ok":false,"error":"unknown"})";
    fDue.push_back({std::move(done), a});
  }
  std::vector<bool> offCalls;
  bool covered = false;  // something of the app lies over the plug-in's window

 private:
  static std::string cmdOf(const std::string& l) { return str(l, "\"cmd\":\""); }
  static std::string str(const std::string& l, const char* k) {
    size_t i = l.find(k);
    if (i == std::string::npos) return "";
    i += std::strlen(k);
    return l.substr(i, l.find('"', i) - i);
  }
  static int num(const std::string& l, const char* k) {
    size_t i = l.find(k);
    return i == std::string::npos ? -1 : (int)std::atof(l.c_str() + i + std::strlen(k));
  }
  std::vector<std::pair<std::function<void(const std::string&)>, std::string>> fDue;
};
std::unique_ptr<song::Engine> makeFake() { return std::make_unique<FakeEngine>(); }

int countLines(const std::string& what) {
  int n = 0;
  for (auto& l : gLines) if (l.find(what) != std::string::npos) ++n;
  return n;
}
std::string lastLine(const std::string& what) {
  for (auto it = gLines.rbegin(); it != gLines.rend(); ++it) if (it->find(what) != std::string::npos) return *it;
  return "";
}

struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return ""; }
  std::vector<std::string> picked;
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done(picked); }
  void openFolderDialog(std::function<void(std::string)> done) override { done(picked.empty() ? std::string() : picked[0]); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
  bool screenPoint(float x, float y, double& sx, double& sy) override { sx = x + 100; sy = y + 200; return true; }  // window at (100, 200)
};

struct Rig {
  TestHost host;
  std::unique_ptr<AppCore> app;
  sk_sp<SkSurface> surf;
  std::string out;
  double now = 0;
  int W = 1280, H = 820;
  Rig(const std::string& dir, const std::string& o) : out(o) {
    host.dir = dir;
    fs::create_directories(dir);
    app = std::make_unique<AppCore>(host, 0, false);
    surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  }
  ui::Window& win() { return app->ui(); }
  void frame() {
    now += 1 / 60.0;
    app->arrangement()->engine().poll();
    app->draw(surf->getCanvas(), W, H, 1, now);
  }
  void settle(int n = 12) { for (int i = 0; i < n; ++i) frame(); }
  void shot(const std::string& name) {
    settle();
    app->draw(surf->getCanvas(), W, H, 1, now, true);
    SkPixmap pm;
    surf->peekPixels(&pm);
    SkFILEWStream f((out + "/" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, pm, {});
  }
  View* find(View* v, const std::string& t) {
    if (v->hidden()) return nullptr;
    if (v->describe() == t) return v;
    for (auto& k : v->children()) if (View* f = find(k.get(), t)) return f;
    return nullptr;
  }
  View* findAny(const std::string& t) {
    auto ls = win().layers();
    for (auto it = ls.rbegin(); it != ls.rend(); ++it) if (View* f = find(*it, t)) return f;
    return find(win().root(), t);
  }
  void click(View* v) {
    SkRect r = v->winRect();
    app->pointer({PointerEvent::Move, r.centerX(), r.centerY()});
    app->pointer({PointerEvent::Down, r.centerX(), r.centerY(), 0, 1, 0});
    app->pointer({PointerEvent::Up, r.centerX(), r.centerY(), 0, 1, 0});
    settle(3);
  }
  void drag(SkPoint a, SkPoint b) {
    app->pointer({PointerEvent::Move, a.x(), a.y()});
    app->pointer({PointerEvent::Down, a.x(), a.y(), 0, 1, 0});
    for (int i = 1; i <= 6; ++i) { app->pointer({PointerEvent::Move, a.x() + (b.x() - a.x()) * i / 6, a.y() + (b.y() - a.y()) * i / 6, 0, 1, 0}); frame(); }
    app->pointer({PointerEvent::Up, b.x(), b.y(), 0, 1, 0});
    settle(3);
  }
};

}  // namespace

int main(int argc, char** argv) {
  std::string out = "plugins-out";
  for (int i = 1; i + 1 < argc; ++i) if (std::string(argv[i]) == "--out") out = argv[i + 1];
  fs::create_directories(out);

  // ---- pure parts -------------------------------------------------------------------------------------------------------
  {
    bool ok = false;
    ScanList l = parseScan(Json::parse(kScan, &ok));
    check(ok && l.plugins.size() == 3 && l.bad.size() == 3, "scan: 3 plug-ins found, 3 did not load");
    check(l.plugins[0].name == "Alpha EQ" && l.plugins[2].name == "Zeta Synth" && l.plugins[2].inst && !l.plugins[0].inst, "scan: sorted by name, instruments marked");
    check(l.plugins[1].ara && !l.plugins[0].ara, "scan: ARA plug-ins marked");
    check(l.bad[0].kind == Failed::Intel && l.bad[1].kind == Failed::Slow && l.bad[2].kind == Failed::Crash, "scan: failures classified (Intel / slow / crash)");
    ScanList r = scanFromJson(Json::parse(scanToJson(l).dump(), &ok));
    check(ok && r.plugins.size() == 3 && r.plugins[1].ara && r.bad[2].kind == Failed::Crash && r.folders.size() == 1, "scan list: saved and read back the same");
    std::vector<std::string> names = {"Filter Cutoff", "Filter Reso", "Filter Env", "Osc 1: Pitch", "Volume"};
    check(groupOf("Osc 1: Pitch", names) == "Osc 1" && groupOf("Filter Reso", names) == "Filter" && groupOf("Volume", names).empty(),
          "groups: by separator, or a first word shared by 3");
    RcState rc;
    rc.pages.push_back({"A", {1, 2, -1, -1, -1, -1, -1, 9}});
    rc.pg = 0;
    RcState b = RcState::fromJson(Json::parse(rc.toJson().dump(), &ok));
    check(ok && b.pages.size() == 1 && b.pages[0].ids[1] == 2 && b.pages[0].ids[2] == -1 && b.pages[0].ids[7] == 9, "Remote Controls: saved and read back");
  }

  // ---- one plug-in in several formats, a look at only what changed ---------------------------------------------------------------
  {
    FakeEngine e;
    PluginHost h(e);
    h.scan({});
    e.poll();
    gScan = kLater;
    int moved = 0;
    h.watch(&moved, [&] { ++moved; });
    h.look({});
    e.onEvent(R"({"ev":"scan","done":1,"all":2,"name":"Bloom"})");
    check(h.scanning() && h.progress().done == 1 && h.progress().all == 2 && h.progress().name == "Bloom" && moved == 2, "look: says how far it is");
    e.poll();
    check(h.list().plugins.size() == 5 && h.list().bad.size() == 3, "look: files that did not change keep what is known (" + std::to_string(h.list().plugins.size()) + ", " + std::to_string(h.list().bad.size()) + ")");
    check(h.news().size() == 1 && h.news()[0] == "Bloom", "look: only a plug-in that was not there in any format is new");
    h.look({}, "/V/Bad.vst3");
    const std::string l = lastLine("\"plugins\"");
    check(l.find("/V/Old.vst3\\t4:4") != std::string::npos && l.find("/V/Bad.vst3") == std::string::npos, "look: Try again opens that file, not the others");
    e.poll();
    check(browserDefs(h.list()).size() == 4 && browserDefs(h.list(), {}, true).size() == 5, "browser: a plug-in in two formats shows once, or for each format");
    check(browserDefs(h.list(), {"clap"}).size() == 2, "browser: a format that is off gives way to the other one");
    {
      bool all = true;
      for (auto& d : browserDefs(h.list(), {}, true)) all = all && dev::Catalog::get().find(d.type, d.inst);
      check(all && dev::Catalog::plugins(true) + dev::Catalog::plugins(false) == 4, "all plug-ins: the second format of a plug-in can be added too, the browser still shows it once");
      std::vector<Param> ps;
      for (int i = 0; i < 300; ++i) { Param p; p.id = (uint32_t)i; p.name = i < 8 ? "Knob " + std::to_string(i) : "CC " + std::to_string(i) + " Ch 1"; ps.push_back(p); }
      check(pluginDef("Many", "", true, ps, {}).params.size() == 8, "device: hundreds of MIDI controllers get no dials");
    }
    bool ok = false;
    const ScanList r = scanFromJson(Json::parse(scanToJson(h.list()).dump(), &ok));
    check(ok && r.files.size() == 8 && r.files.at("/C/Bloom.clap") == "8:8", "scan list: the time stamps are kept");
    h.unwatch(&moved);
    gScan = kScan;
  }

  {  // the real start with nothing known yet: the plug-ins are looked for by themselves (Ilja's Mac, 23 Dec 2026: they never were)
    TestHost h2;
    h2.dir = out + "/first-start";
    fs::remove_all(h2.dir);
    fs::create_directories(h2.dir);
    gLines.clear();
    song::setEngineFactory(&makeFake);
    AppCore a2(h2, 0, true);
    auto sf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1280, 820, SkColorSpace::MakeSRGB()));
    for (double t = 0; t < 4; t += 1 / 30.0) { a2.arrangement()->engine().poll(); a2.draw(sf->getCanvas(), 1280, 820, 1, t); }
    check(countLines("\"cmd\":\"plugins\"") == 1 && a2.plugins().list().plugins.size() == 3, "start: the first one looks for plug-ins by itself (" + std::to_string(countLines("\"cmd\":\"plugins\"")) + ")");
    a2.frame().shutdown();
    song::setEngineFactory(nullptr);
    gLines.clear();
  }
  check(PicKeeper::leftOut("au:617566786e736e646170706c") && PicKeeper::leftOut("au:61756d786e7263766170706c") == true && !PicKeeper::leftOut("au:61756678627061736170706c"), "pictures: Apple's network Audio Units are not opened for one");

  // ---- PluginHost alone: scan saved to plugins.json, safe mode -------------------------------------------------------------
  std::string dir = out + "/state";
  fs::remove_all(dir);
  fs::create_directories(dir);
  {
    FakeEngine e;
    PluginHost h(e, dir);
    std::string err = "?";
    h.scan([&](const std::string& s) { err = s; });
    check(h.scanning(), "scan: running until the engine answers");
    e.poll();
    check(err.empty() && h.list().plugins.size() == 3 && fs::exists(dir + "/plugins.json"), "scan: list kept in plugins.json");
    h.setSafeMode(true);
    std::string e2;
    h.scan([&](const std::string& s) { e2 = s; });
    check(e2.find("safe mode") == 0 && !e.offCalls.empty() && e.offCalls.back(), "safe mode: the engine loads no plug-in, no scan");
  }
  {
    FakeEngine e;
    PluginHost h(e, dir);
    check(h.list().plugins.size() == 3 && h.find("/V/Melo.vst3", "U3") && h.find("/V/Melo.vst3", "U3")->ara, "scan list: read again at the next start");
  }

  // ---- the app on the fake engine ---------------------------------------------------------------------------------------------
  song::setEngineFactory(&makeFake);
  {
    Rig r(dir, out);
    r.settle();
    check(r.app->frame().cmds.find("plugins.list") && r.app->frame().cmds.find("plugins.scan"), "commands: the plug-ins window and the look in the palette");
    r.app->frame().cmds.run("plugins.scan");
    r.settle();
    check(r.app->plugins().list().plugins.size() == 3, "commands: Look for new plug-ins fills the list");
    r.app->frame().cmds.run("plugins.list");
    r.settle();
    View* pw = r.findAny("plug-ins window");
    check(pw != nullptr, "plug-ins window opens");
    check(r.findAny("Melo") && r.findAny("Old") && r.findAny("Intel only") && r.findAny("crashed while loading"), "plug-ins window: found and failed plug-ins with the reason");
    r.shot("plugins-window");
    View* open = r.findAny("Open");
    check(open != nullptr, "plug-ins window: the song's plug-in has Open");
    if (open) r.click(open);
    r.settle();
    auto* dev = static_cast<PluginDevice*>(r.findAny("plug-in Zeta Synth"));
    check(dev && dev->ready(), "device panel: built from the plug-in's parameters");
    if (dev && dev->ready()) {
      dev::DevicePanel* p = dev->panel();
      check(p->tabCount() == 4, "device panel: groups as tabs (Main, Osc 1, Osc 2, Filter) [" + std::to_string(p->tabCount()) + "]");
      check(p->dial("p100") && p->dial("p106") && !p->dial("p110"), "device panel: dials for values, a switch for on/off parameters");
      ui::Dial* d = p->dial("p106");
      check(d && d->read() == "T6 Hz", "device panel: the plug-in's own text and unit on the dial");
      int before = countLines("\"plugset\"");
      p->selectTab(0);
      r.settle(2);
      if (d) d->setValue(0.8f, true);
      r.settle(2);
      check(countLines("\"plugset\"") == before + 1 && lastLine("\"plugset\"").find("\"id\":106") != std::string::npos, "device panel: turning a dial sets the plug-in's parameter");
      p->applyPreset(1);
      r.settle(2);
      check(lastLine("plugpreset").find("\"ref\":\"list:Warm\"") != std::string::npos && p->dial("p100") && std::fabs(p->dial("p100")->value() - 0.25f) < 1e-4,
            "presets: loading one sets every dial from the plug-in's answer");
      int vb = countLines("plugvals");
      gEngine->onEvent(R"({"ev":"plug","key":"t1","k":"begin","id":106})");
      r.settle(4);
      int during = countLines("plugvals") - vb;
      gEngine->onEvent(R"({"ev":"plug","key":"t1","k":"end","id":106})");
      r.settle(4);
      int after = countLines("plugvals");
      r.settle(10);
      check(during >= 2 && countLines("plugvals") == after && std::fabs(p->dial("p106")->value() - 0.9f) < 1e-4,
            "plug-in's own edits: values read per frame during a gesture, nothing after it ends");
      // Remote Controls
      RcState& rc = dev->rc();
      check(rc.pages.size() >= 3 && rc.pages[0].ids[0] >= 0, "Remote Controls: a page per group, first parameters mapped");
      dev->selectSlot(7);
      dev->setMapping(true);
      p->dial("p108")->setValue(0.3f, true);
      r.settle(2);
      check(rc.pages[rc.pg].ids[7] == 108 && !dev->mapping(), "Remote Controls: Map puts the next touched parameter in the slot");
      r.shot("plugin-device");
      // the plug-in's own window
      int frames0 = countLines("\"frame\"");
      dev->openEditor();
      r.settle();
      auto* ed = static_cast<EditorFrame*>(r.findAny("editor Zeta Synth"));
      check(ed && ed->hole().width() == 500 && ed->hole().height() == 300, "editor: in-app frame with the plug-in's size");
      if (ed) {
        Json f = ed->lastFrame();
        SkRect wr = ed->winRect();
        check(countLines("\"frame\"") > frames0 && std::fabs(f.getNum("x") - (wr.left() + 100)) < 0.5 && std::fabs(f.getNum("y") - (wr.top() + 200)) < 0.5,
              "editor: the plug-in's panel goes to the hole's place on the screen");
        int n = countLines("\"frame\"");
        r.settle(10);
        check(countLines("\"frame\"") == n, "editor: nothing sent while nothing moves");
        ed->setZoom(1.5);
        r.settle(3);
        check(ed->hole().width() == 750 && std::fabs(ed->zoom() - 1.5) < 1e-6, "editor: zoom 150 % makes the hole bigger");
        SkRect b = ed->winRect();
        r.drag({b.right() - 4, b.bottom() - 4}, {b.right() + 40, b.bottom() + 30});
        check(lastLine("\"size\"").find("\"w\":") != std::string::npos && ed->hole().width() > 750, "editor: the corner grip resizes a resizable plug-in");
        r.shot("editor");
        // at every Interface size the hole is as big on the screen as the plug-in's view, and at the place it was told
        bool fits = true, there = true;
        for (float z : {0.8f, 1.9f, 1.0f}) {
          r.win().setZoom(z);
          r.settle(4);
          const SkRect w = ed->winRect(), o = ed->holeRect();
          fits = fits && r.win().zoom() == z && std::fabs(o.width() * z - ed->hole().width()) < 0.1f && std::fabs(o.height() * z - ed->hole().height()) < 0.1f &&
                 w.width() > o.width() - 0.1f && (o.width() < 220 || w.width() < o.width() + 0.1f) && std::fabs(w.height() - (o.height() + 11)) < 1.1f;
          there = there && std::fabs(ed->lastFrame().getNum("x") - ((w.left() + o.left()) * z + 100)) < 0.6 && std::fabs(ed->lastFrame().getNum("y") - (w.top() * z + 200)) < 0.6;
          if (z == 1.9f) {
            r.shot("editor-190");
            const SkSize was = ed->hole();
            const SkRect g = ed->winRect();
            r.drag({(g.right() - 4) * z, (g.bottom() - 4) * z}, {(g.right() - 4) * z - 60, (g.bottom() - 4) * z - 40});
            check(std::fabs(was.width() - 60 - ed->hole().width()) < 3 && std::fabs(was.height() - 40 - ed->hole().height()) < 3, "editor: at 190 % the corner follows the mouse");
          }
        }
        check(fits, "editor: the frame fits the plug-in at every Interface size");
        check(there, "editor: and the plug-in lies in it at every Interface size");
        // the gear: scale, and what the corner does
        auto kid = [&](const std::string& label) -> std::function<void()> {
          for (auto& m : ed->sizes()) for (auto& k : m.kids) if (k.label == label) return k.run;
          return {};
        };
        check(kid("125") && kid("Scales it") && !ed->dragZooms(), "editor: the gear has scales, and a choice for the corner where the plug-in can have more room");
        kid("125")();
        r.settle(3);
        check(std::fabs(ed->zoom() - 1.25) < 0.001 && ed->hole().width() == 625, "editor: 125 % from the gear");
        kid("Scales it")();
        SkRect c = ed->winRect();
        const int sizes = countLines("\"size\"");
        r.drag({c.right() - 4, c.bottom() - 4}, {c.right() - 4 + 125, c.bottom() - 4 + 10});
        check(countLines("\"size\"") == sizes && std::fabs(ed->zoom() - 1.5) < 0.021 && std::fabs(ed->hole().width() - 500 * ed->zoom()) < 1.5, "editor: the corner scales the plug-in when that is chosen (" + std::to_string(ed->zoom()) + ")");
        const Json look = r.app->plugins().lookOf("Zeta Synth");
        check(look.get("drag") == "zoom" && std::fabs(look.getNum("z") - ed->zoom()) < 1e-6, "editor: both are kept for this plug-in");
        ui::openMenu(r.win(), ed->sizes(), {500, 300});
        r.settle(3);
        r.shot("editor-gear");
        r.win().closeLayer(r.win().layers().back());
        kid("Gives more room")();
        ed->setZoom(1);
        r.settle(3);
        // where a layer lies over the plug-in, the plug-in's own window lets the app show
        SkRect er = ed->winRect();
        ui::openMenu(r.win(), {{"One", [] {}}, {"Two", [] {}}}, {er.left() + 20, er.top() + 40});
        r.settle(3);
        {
          const SkRect m = r.win().layers().back()->winRect(), h = ed->holeRect();
          const float z = r.win().zoom();
          auto cs = al::plugCuts(ed->lastFrame().get("cuts"));
          check(cs.size() == 1 && std::fabs(cs[0].x - (m.left() - er.left() - h.left()) * z) < 1 && std::fabs(cs[0].y - (m.top() - er.top() - h.top()) * z) < 1 && std::fabs(cs[0].w - m.width() * z) < 1 &&
                    ed->lastFrame().find("show")->boolean(), "editor: the plug-in stays in sight around a menu (" + ed->lastFrame().get("cuts") + ")");
        }
        for (View* l : r.win().layers()) if (l->describe().rfind("editor ", 0) != 0 && l->describe() != "plug-in layer" && l->describe() != "plug-ins window") r.win().closeLayer(l);
        r.settle(3);
        check(ed->lastFrame().get("cuts").empty(), "editor: whole again when the menu closes");
        {  // a menu with its submenu: no part is left out twice, or it would show the plug-in again
          const auto two = al::plugCutsApart({{10, 10, 100, 100}, {100, 40, 80, 30}, {0, 0, 300, 20}});
          double area = 0;
          bool apart = true;
          for (size_t i = 0; i < two.size(); ++i) { area += two[i].w * two[i].h; for (size_t k = 0; k < i; ++k) apart = apart && !two[i].meets(two[k]); }
          check(apart && std::fabs(area - (10000 + 70 * 30 + 6000 - 1000)) < 1e-6, "editor: overlapping menus count once");
        }
        // wider than the app: X and gear stay in reach, and it can be pulled to the left
        ed->setHoleSize(3000, 400);
        r.settle(3);
        ui::WinTab* tab = nullptr;
        std::function<void(View*)> look2 = [&](View* v) { if (auto* t = v->asWinTab()) tab = t; for (auto& k : v->children()) look2(k.get()); };
        look2(ed);
        check(tab && tab->winRect().right() <= r.win().size().width() && tab->winRect().left() > 0, "editor: wider than the app, its pill stays in sight (" + std::to_string(tab ? tab->winRect().left() : -1) + ")");
        const float left = ed->winRect().left();
        r.drag({200, ed->winRect().bottom() - 5}, {40, ed->winRect().bottom() - 5});  // the strip under the plug-in
        r.settle(3);
        check(std::fabs(left - 160 - ed->winRect().left()) < 3 && tab && tab->winRect().right() <= r.win().size().width(), "editor: and it can be moved to the left");
        r.shot("editor-wide");
        r.app->appShown(false);
        r.app->appShown(true);
        check(lastLine("\"app\"").find("\"shown\":true") != std::string::npos && countLines("\"app\"") == 2, "editor: panels hide with the app in the back");
        gEngine->onEvent(R"({"ev":"editor","key":"t1","open":false})");
        r.settle(3);
        check(r.findAny("editor Zeta Synth") == nullptr, "editor: closing the plug-in's window closes the frame");
        {  // the size the corner gave is there again at the next opening; one that is bigger than the app opens smaller
          auto& ph = r.app->plugins();
          auto again = [&](const char* look) {
            if (auto* e0 = static_cast<EditorFrame*>(r.findAny("editor Zeta Synth"))) e0->close();
            if (look) ph.keepLook("Zeta Synth", Json::parse(look));
            dev->openEditor();
            r.settle(8);
            return static_cast<EditorFrame*>(r.findAny("editor Zeta Synth"));
          };
          EditorFrame* e = again("{}");
          check(e && e->hole().width() == 500 && e->hole().height() == 300, "editor: opens with the plug-in's own size");
          if (e) {
            const SkRect g = e->winRect();
            r.drag({g.right() - 4, g.bottom() - 4}, {g.right() + 116, g.bottom() + 56});
          }
          const Json kept = ph.lookOf("Zeta Synth");
          check(std::fabs(kept.getNum("w") - 620) < 2 && std::fabs(kept.getNum("h") - 360) < 2, "editor: the size from the corner is kept (" + kept.dump() + ")");
          e = again(nullptr);
          check(e && std::fabs(e->hole().width() - 620) < 2 && std::fabs(e->hole().height() - 360) < 2, "editor: and it opens with it");
          for (float z : {1.0f, 2.0f}) {
            r.win().setZoom(z);
            r.settle(3);
            e = again(R"({"w":3000,"h":1800})");
            const SkRect w = e ? e->winRect() : SkRect::MakeEmpty();
            check(e && w.right() <= r.win().size().width() && w.bottom() <= r.win().size().height() && w.width() > 100, "editor: one bigger than the app opens inside it, its corner in reach (Interface size " + std::to_string((int)(z * 100)) + " %)");
          }
          r.win().setZoom(1);
          r.settle(3);
          e = again("{}");
          if (e) {  // Mac mini, 24 Dec 2026: Melodyne filled the app, its corner under the edge and its pills on the window's buttons
            auto inside = [&] { const SkRect w = e->winRect(); return w.right() <= r.win().size().width() && w.bottom() <= r.win().size().height() && w.top() >= 40; };
            const SkRect g = e->winRect();
            r.drag({g.right() - 4, g.bottom() - 4}, {g.right() + 5000, g.bottom() + 5000});
            r.settle(5);
            check(inside() && e->hole().width() > 700, "editor: the corner cannot be pulled out of the app (" + std::to_string(e->winRect().right()) + " x " + std::to_string(e->winRect().bottom()) + ")");
            e->setZoom(3);
            r.settle(5);
            check(inside(), "editor: a scale that does not fit gives the biggest one that does (" + std::to_string(e->zoom()) + ")");
            const int W0 = std::exchange(r.W, 900), H0 = std::exchange(r.H, 560);
            r.settle(20);
            check(inside(), "editor: the app's window gets smaller, the plug-in's stays in it (" + std::to_string(e->winRect().right()) + " x " + std::to_string(e->winRect().bottom()) + ")");
            r.W = W0;
            r.H = H0;
            r.settle(5);
            e = again("{}");
            if (e) r.win().placeLayer(e, {r.win().size().width() - 120, r.win().size().height() - 60});
            r.settle(3);
            if (e) e->begin(0);
            r.settle(5);
            check(e && inside() && e->hole().width() == 500, "editor: a remembered place at the edge: it moves in, as big as it was");
          }
          if (e) e->close();
          ph.keepLook("Zeta Synth", Json::object());
          r.settle(3);
        }
      }
    }
    {  // the plug-ins' pictures in the Browser: at rest nothing, a window that opens gives one, a button takes the others
      bool plays = true;
      int moved = 0;
      auto* pk = r.win().root()->add<PicKeeper>(r.app->plugins(), dir + "/plug-pics", [] {});
      pk->playing = [&] { return plays; };
      pk->typeOf = [](const std::string&) { return dev::plugType("/V/Zeta Synth.vst3", "U1"); };
      pk->onMoved = [&] { ++moved; };
      pk->begin();
      auto run = [&](int n) { for (int i = 0; i < n; ++i) { r.frame(); if (i % 20 == 0) { pk->work().wait(5); pk->pump(); } } };
      run(150);
      check(pk->with() == 0 && pk->without() == 3 && moved == 1, "pictures: looked for once after the start, none of these brings one (" + std::to_string(pk->with()) + ", " + std::to_string(pk->without()) + ", " + std::to_string(moved) + ")");
      const int before = countLines("\"snap\"");
      r.app->plugins().onWindow("t1");
      run(300);
      check(countLines("\"snap\"") == before, "pictures: no window is pictured while the song plays");
      plays = false;
      static_cast<FakeEngine*>(gEngine)->covered = true;
      run(400);
      const int cov = countLines("\"snap\"");
      check(cov > before && pk->with() == 0, "pictures: none while something of the app lies over the window");
      static_cast<FakeEngine*>(gEngine)->covered = false;
      run(700);
      check(countLines("\"snap\"") == cov + 1 && pk->with() == 1 && pk->without() == 2, "pictures: a window that is open is pictured once");
      check(dev::plugPic(dev::plugType("/V/Zeta Synth.vst3", "U1")) != nullptr, "pictures: and the Browser has it");
      frame::openSettings(r.win(), r.app->frame().prefs, nullptr, "plugins");
      r.settle();
      View* go = r.findAny("Take the missing pictures");
      check(go != nullptr, "pictures: the button in Settings");
      r.shot("plugins-pictures");
      gHang = true;
      if (go) r.click(go);
      run(60);
      check(pk->taking() && !pk->work().idle(), "pictures: a plug-in that hangs holds the round up");
      if (go) r.click(go);
      run(60);
      check(!pk->taking() && pk->work().idle() && pk->with() == 1, "pictures: Stop ends the plug-in that is open too");
      gHang = false;
      if (go) r.click(go);
      check(pk->taking() && pk->toTake() == 2, "pictures: the button takes the two that miss");
      run(120);
      check(!pk->taking() && pk->with() == 2, "pictures: one plug-in crashed, the other one has its picture");
      for (View* l : r.win().layers()) r.win().closeLayer(l);
      r.settle();
      const int quiet = moved;
      run(120);
      check(moved == quiet, "pictures: then nothing runs");
      r.win().root()->removeChild(pk);
      check(!PicKeeper::current(), "pictures: gone with the app");
    }
    // ARA: the scene marks the first ARA plug-in on an audio track
    r.app->frame().prefs.set("audio.araClips", Json(true));
    check(r.app->plugins().araClips(), "ARA: the Settings switch turns ARA clips on");
    r.app->frame().prefs.set("audio.araClips", Json(false));
    check(!r.app->plugins().araClips(), "ARA: and off");
  }

  // ---- the plug-ins' presets in the Browser (Ilja, 25 Dec 2026) -----------------------------------------------------------------
  {
    Rig r(dir, out);
    r.settle();
    {
      auto song = std::make_unique<song::Song>();
      fm::Value v;
      std::string err;
      fm::json::read(R"J({"bpm":120,"tracks":[{"id":"t1","name":"Keys","kind":"midi","vol":0.8,"pan":0,"fx":[],"clips":[],"inst":{"preset":"saw"}}]})J", v, err);
      song->openValue(v, "Presets");
      r.app->arrangement()->openSong(std::move(song));
      r.app->showArrangement(true);
      r.app->arrangement()->selTrack = 0;
      r.app->plugins().setList(parseScan(Json::parse(kScan)));
      r.settle();
      bool plays = false;
      std::vector<std::string> opened;
      std::mutex om;
      const auto reader = [&](const std::string& path, const std::string&, const std::string& file, int, const std::function<bool()>&) {
        { std::lock_guard<std::mutex> g(om); opened.push_back(path); }
        std::ofstream f(file, std::ios::binary);
        if (path.find("Zeta") != std::string::npos)
          for (const char* n : {"BA_FAT_REESE", "BA_SUB ONE", "LD_SCREAMER", "PD_WARM_AIR", "PL_GLASS DROP", "FX_RISER", "LD_ACID LINE", "Init"}) f << "list:" << n << '\t' << n << '\n';
        else if (path.find("Alpha") != std::string::npos) f << "list:VOCAL BRIGHT\tVOCAL BRIGHT\nlist:Drum Bus\tDrum Bus\n";
        else f << "list:Default\tDefault\n";
        return true;
      };
      auto* pk = r.win().root()->add<PresetKeeper>(r.app->plugins(), dir + "/plug-presets", reader, [] {});
      pk->work().setFolders({});
      pk->playing = [&] { return plays; };
      pk->onMoved = [&] { r.app->devicesDock()->browser()->plugPresetsMoved(); };
      pk->begin();
      auto run = [&](int n) { for (int i = 0; i < n; ++i) { r.frame(); if (i % 20 == 0) { pk->work().wait(5); pk->pump(); } } };
      plays = true;
      run(300);
      check(opened.empty() && pk->reading() && pk->toRead() == 3, "presets: no plug-in is opened while a song plays");
      plays = false;
      run(500);
      check(opened.size() == 3 && !pk->reading() && pk->with() == 2 && dev::plugPresetCount() == 10, "presets: each plug-in is opened once (" + std::to_string(opened.size()) + ", " + std::to_string(pk->with()) + ", " + std::to_string(dev::plugPresetCount()) + ")");
      auto* dock = r.app->devicesDock();
      auto* B = dock->browser();
      r.app->showDevices(true);
      dock->setBrowserAt(dev::BrowserAt::Window);  // the panel has the presets folded by device
      dock->openBrowser(true);
      B->showTab(dev::BrowserDrawer::Presets);
      r.settle(30);
      auto names = [&] {
        std::string s;
        for (int i = 0; i < (int)B->list()->count(); ++i) if (B->list()->at(i)->def->plug()) s += (s.empty() ? "" : ", ") + B->list()->at(i)->name;
        return s;
      };
      r.shot("plugin-presets-all");
      B->setQuery("zeta");
      r.settle(30);
      check(B->list()->count() == 8, "presets: the Browser lists a plug-in's (" + names() + ")");
      r.shot("plugin-presets");
      auto one = [&](const std::string& q) -> const dev::BrowseItem* { B->setQuery(q); r.settle(20); return B->list()->count() == 1 ? B->list()->at(0) : nullptr; };
      const dev::BrowseItem* it = one("zeta fat reese");
      check(it && it->name == "Fat Reese" && it->group == "Bass" && it->raw == "BA_FAT_REESE" && it->def->name == "Zeta Synth", "presets: a tidy name, its group, its device");
      check(one("ba_fat_r") != nullptr, "presets: the search finds the plug-in's own name too");
      if (it = one("fat reese"); it) {  // onto a track of its own
        const auto def = it->def;
        const std::string id = it->preset;
        const fm::Value v = dock->freshDevice(*def, id);
        check(v.get("vst3").get("prs").str() == "list:BA_FAT_REESE" && !v.get("vst3").get("key").str().empty(), "presets: a new plug-in comes with it, by the plug-in's own name");
        const size_t n = r.app->arrangement()->song()->tracks.size();
        gCameWith = "list:BA_FAT_REESE";
        B->onAddPreset(*def, id);
        r.settle(30);
        check(gScene.find("\"prs\":\"list:BA_FAT_REESE\"") != std::string::npos, "presets: and the engine hears of it (" + std::to_string(n) + " tracks)");
      }
      {  // Change: the next preset of a plug-in goes into the one that is there, and Escape brings the old device back
        const auto def = dev::Catalog::get().find(dev::plugType("/V/Zeta Synth.vst3", "U1"), true);
        const auto inst = [&] { return r.app->arrangement()->song()->value().get("tracks").at(0).get("inst"); };
        dock->setTrack(0);
        r.settle();
        const std::string was = fm::json::toText(inst());
        dock->beginChange("inst");
        r.settle();
        B->onPickPreset(*def, "list:PD_WARM_AIR");
        r.settle(20);
        const std::string key(inst().get("vst3").get("key").str());
        const int asked = countLines("plugpreset");
        check(!key.empty() && inst().get("vst3").get("prs").str() == "list:PD_WARM_AIR", "presets: Change brings the plug-in with its preset");
        B->onPickPreset(*def, "list:LD_SCREAMER");
        r.settle(20);
        check(inst().get("vst3").get("key").str() == key && countLines("plugpreset") == asked + 1 && lastLine("plugpreset").find("list:LD_SCREAMER") != std::string::npos, "presets: the next one goes into the same plug-in");
        dock->endChange(false);
        r.settle(20);
        check(fm::json::toText(inst()) == was, "presets: Escape brings the old instrument back");
        dock->openBrowser(true);
        B->showTab(dev::BrowserDrawer::Presets);
        r.settle();
      }
      r.app->frame().prefs.set("plugins.tidyPresets", Json(true));
      pk->set(true, false);
      run(60);
      check(one("zeta fat_reese") && B->list()->at(0)->name == "BA_FAT_REESE", "presets: tidying off shows the plug-in's own names");
      pk->set(true, true);
      run(60);
      frame::openSettings(r.win(), r.app->frame().prefs, nullptr, "plugins");
      r.settle();
      r.shot("plugins-presets-card");
      for (View* l : r.win().layers()) if (l != dock->browserWindow()) r.win().closeLayer(l);
      {  // very many
        std::vector<dev::PlugPreset> many;
        const char* g[] = {"Bass", "Leads", "Pads", "Other"};
        for (int i = 0; i < 50000; ++i) many.push_back({"list:P" + std::to_string(i), "Sound Number " + std::to_string(i), "SOUND_NUMBER_" + std::to_string(i), g[i % 4]});
        dev::setPlugPresets(dev::plugType("/V/Zeta Synth.vst3", "U1"), std::move(many));
        auto ms = [&](auto f) { const auto t = std::chrono::steady_clock::now(); f(); r.settle(2); return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); };
        const double all = ms([&] { B->setQuery(""); }), some = ms([&] { B->setQuery("number 49"); }), none = ms([&] { B->setQuery("number 49999"); });
        SkRect at = B->winRect();
        at.setXYWH(at.centerX(), at.centerY() + 40, 4, 4);
        const double draw = ms([&] { B->setQuery(""); }), roll = ms([&] { for (int i = 0; i < 20; ++i) { ScrollEvent e; e.x = at.centerX(); e.y = at.centerY(); e.dy = -60; r.app->scroll(e); r.frame(); } }) / 20;
        std::printf("     50,000 presets: all %.0f ms, a word %.0f ms, one %.0f ms, all again %.0f ms, a frame while it scrolls %.1f ms\n", all, some, none, draw, roll);
        check(B->list()->count() > 50000, "presets: fifty thousand of them");
      }
      const int quiet = (int)opened.size();
      pk->set(false, true);
      r.settle(30);
      check(dev::plugPresetCount() == 0 && names().empty(), "presets: switched off they are gone");
      check((int)opened.size() == quiet, "presets: then nothing runs");
      r.win().root()->removeChild(pk);
      check(!PresetKeeper::current(), "presets: gone with the app");
      gCameWith.clear();
      B->setQuery("");
      dock->closeBrowser();
      r.settle();
    }
  }

  // ---- plug-ins of a song: found in the browser, added, their settings saved ---------------------------------------------------
  {
    Rig r(dir, out);
    r.settle();
    auto song = std::make_unique<song::Song>();
    fm::Value v;
    std::string err;
    fm::json::read(R"J({"bpm":120,"tracks":[{"id":"t1","name":"Voice","kind":"audio","vol":0.8,"pan":0,"fx":[],"aclips":[]}]})J", v, err);
    song->openValue(v, "Plug-ins");
    r.app->arrangement()->openSong(std::move(song));
    r.settle();
    auto S = [&]() -> song::Song& { return *r.app->arrangement()->song(); };
    auto fx = [&](int t, int i) { return S().value().get("tracks").at(t).get("fx").at(i); };
    auto key = [&](const fm::Value& d) { const fm::Value p = dev::songPlug(d); return p.isObj() ? std::string(p.get("key").str()) : std::string(); };

    r.app->showArrangement(true);
    r.app->arrangement()->selectTrack(0);
    r.app->frame().cmds.run("plugins.add");
    r.settle();
    auto* b = static_cast<dev::BrowserDrawer*>(r.findAny("browser"));
    check(b && b->only() == dev::BrowserDrawer::Plugins && b->visibleCards().size() == 2, "browser: Cmd+K opens it on the plug-in effects" + (b ? " (only " + std::to_string((int)b->only()) + ", " + std::to_string(b->visibleCards().size()) + " cards)" : std::string(" (not open)")));
    if (!b) return 1;
    r.shot("browser-plugins");
    b->setOnly(dev::BrowserDrawer::All);
    r.settle();
    r.shot("browser-all");
    b->setQuery("alpha");
    r.settle();
    auto cards = b->visibleCards();
    check(cards.size() == 1 && cards[0]->def().name == "Alpha EQ" && cards[0]->def().plug(), "browser: the search finds a plug-in");
    b->setQuery("cele");
    r.settle();
    check(b->visibleCards().size() == 1 && b->visibleCards()[0]->def().name == "Melo", "browser: and by its maker");
    b->setQuery("alpha");
    r.settle();
    if (cards = b->visibleCards(); !cards.empty()) cards[0]->onClick(cards[0], 2);
    r.settle();
    const std::string k1 = S().value().get("tracks").at(0).get("fx").size() == 1 ? key(fx(0, 0)) : "";
    check(!k1.empty() && dev::songPlug(fx(0, 0)).get("path").str() == "/V/Alpha EQ.vst3" && dev::songPlug(fx(0, 0)).get("uid").str() == "U2",
          "browser: a double-click puts the plug-in on the track with its file and class");
    check(gScene.find("Alpha EQ.vst3") != std::string::npos && gScene.find("\"open\":") != std::string::npos, "browser: the engine gets it");
    b->setMode(true);
    b->setQuery("zeta");
    r.settle();
    check(b->visibleCards().size() == 1, "browser: plug-in instruments");
    r.app->showDevices(true);
    r.settle();
    r.shot("plugin-card");

    // settings
    gState = "S1";
    r.app->plugins().set(k1, 106, 0.7, {});
    r.settle(3);
    const size_t undo = S().store().undoSteps().size();
    r.settle(150);
    check(S().plugState(k1) == "S1", "settings: read into the song two seconds after the last touch");
    check(S().dirty() && S().store().undoSteps().size() == undo, "settings: the song has something to save, undo knows nothing of it");
    gState = "S2";
    r.app->plugins().set(k1, 106, 0.8, {});
    r.frame();
    const std::string file = out + "/plug-song.421";
    check(S().save(file, err) && S().plugState(k1) == "S2", "settings: a save reads what was changed a moment ago" + (err.empty() ? "" : ": " + err));
    {
      song::Song t;
      const bool ok = t.open(file, err);
      check(ok && t.plugState(k1) == "S2" && t.sceneJson(48000, out).find("\"state\":\"S2\"") != std::string::npos, "settings: opened again, the engine gets them");
    }
    gState = "S3";
    r.app->plugins().set(k1, 106, 0.9, {});
    r.frame();
    S().duplicateTracks({0});
    r.settle();
    const std::string k2 = S().value().get("tracks").size() == 2 ? key(fx(1, 0)) : "";
    check(!k2.empty() && k2 != k1 && key(fx(0, 0)) == k1, "duplicate: the copy's plug-in is one of its own");
    check(S().plugState(k1) == "S3" && S().plugState(k2) == "S3", "duplicate: with the settings of the first one");
    S().undo();
    r.settle();
    check(S().value().get("tracks").size() == 1 && S().plugState(k1) == "S3", "undo: takes the copy away, the settings stay");
    gState = "S4";
    gEngine->onEvent("{\"ev\":\"plugstate\",\"key\":\"" + k1 + "\",\"state\":\"S4\"}");
    r.settle(2);
    check(S().plugState(k1) == "S4", "settings: a plug-in the engine lets go leaves its settings");
    const int asked = countLines("plugstate");
    r.settle(200);
    check(countLines("plugstate") == asked, "settings: nothing asks while nothing changes");
    {  // what a plug-in reports by itself while it loads is taken over, but it is no edit of the song
      const std::string end = "{\"ev\":\"plug\",\"key\":\"" + k1 + "\",\"k\":\"end\",\"id\":106";
      check(S().save(out + "/plug-song.421", err) && !S().dirty(), "loading: a saved song");
      const auto mark = S().keepMark();
      gState = "S5";
      gEngine->onEvent(end + ",\"new\":1}");
      r.settle(200);
      check(S().plugState(k1) == "S5" && !S().dirty() && S().keepMark() == mark, "loading: its own change is taken over and the song stays saved");
      gState = "S6";
      gEngine->onEvent("{\"ev\":\"plugstate\",\"key\":\"" + k1 + "\",\"state\":\"S6\"}");
      check(S().plugState(k1) == "S6" && S().dirty(), "loading: a touched plug-in the engine lets go is still an edit");
      S().save(out + "/plug-song.421", err);
      gState = "S7";
      gEngine->onEvent(end + ",\"new\":1}");
      r.app->plugins().set(k1, 106, 0.6, {});
      r.settle(200);
      check(S().plugState(k1) == "S7" && S().dirty(), "loading: a knob turned meanwhile is an edit");
      S().save(out + "/plug-song.421", err);
      gState = "S8";
      gEngine->onEvent(end + "}");
      r.settle(200);
      check(S().plugState(k1) == "S8" && S().dirty(), "later: a change in the plug-in is an edit");
      gState = "S4";
      gEngine->onEvent("{\"ev\":\"plugstate\",\"key\":\"" + k1 + "\",\"state\":\"S4\"}");
    }

    // the plug-ins window's Add
    r.app->frame().cmds.run("plugins.scan");
    r.settle();
    r.app->frame().cmds.run("plugins.list");
    r.settle();
    View* pw = r.findAny("plug-ins window");
    if (View* add = pw ? r.find(pw, "Add") : nullptr) r.click(add);  // the first of the list: Alpha EQ
    r.settle();
    r.shot("added");
    check(S().value().get("tracks").at(0).get("fx").size() == 2 && key(fx(0, 1)) != k1 && !key(fx(0, 1)).empty(), "plug-ins window: Add puts one on the selected track");
    if (pw) r.win().closeLayer(pw);

    // Settings > Plug-ins
    auto& P = r.app->frame().prefs;
    auto press = [&](const char* t) { View* v = r.findAny(t); if (v) r.click(v); r.settle(); return v != nullptr; };
    r.app->showArrangement(false);
    frame::openSettings(r.win(), P, nullptr, "plugins");
    r.settle();
    check(r.findAny("Plug-ins page") && r.findAny("3 plug-ins are ready") && r.findAny("1 is made for Intel Macs only"), "Settings: what is there and what did not load");
    r.shot("settings-plugins");
    gScan = kLater;
    View* look = r.findAny("Look for new plug-ins");
    if (look) {
      const SkRect at = look->winRect();
      r.app->pointer({PointerEvent::Move, at.centerX(), at.centerY()});
      r.app->pointer({PointerEvent::Down, at.centerX(), at.centerY(), 0, 1, 0});
      r.app->pointer({PointerEvent::Up, at.centerX(), at.centerY(), 0, 1, 0});
    }
    gEngine->onEvent(R"({"ev":"scan","done":1,"all":2,"name":"Bloom"})");
    check(r.findAny("Looking for plug-ins") && r.findAny("1 of 2  \xC2\xB7  Bloom"), "Settings: a running look shows how far it is");
    check(r.findAny("moving sign") != nullptr, "Settings: a radar turns while it looks");
    r.shot("settings-plugins-looking");
    r.settle();
    check(r.findAny("4 plug-ins are ready") != nullptr, "Settings: then what it found");
    check(press("Show") && r.findAny("Old"), "Settings: the Intel-only ones on a click");
    r.shot("settings-plugins-later");
    check(press("VST3 plug-ins") && !P.flag("plugins.vst3") && r.findAny("2 plug-ins are ready"), "Settings: a click on a format takes it out");
    r.shot("settings-plugins-novst3");
    check(press("VST3 plug-ins") && P.flag("plugins.vst3") && r.findAny("4 plug-ins are ready"), "Settings: and brings it back");
    r.host.picked = {out};
    check(press("Add a folder\xE2\x80\xA6") && P.text("plugins.folders") == out && lastLine("\"plugins\"").find("\"more\":\"" + out) != std::string::npos, "Settings: a folder of your own, looked at right away");
    check(press("Remove") && P.text("plugins.folders").empty(), "Settings: and taken off again");
    gScan = kScan;
  }
  // ---- a plug-in as a device of the chain: its parameters, presets, own presets, Gain, lanes and modulators ---------------------
  {
    Rig r(dir, out);
    r.settle();
    auto song = std::make_unique<song::Song>();
    fm::Value v;
    std::string err;
    fm::json::read(R"J({"bpm":120,"tracks":[{"id":"t1","name":"Voice","kind":"audio","vol":0.8,"pan":0,"aclips":[],"fx":[
      {"id":"f1","type":"vst3","on":true,"p":{"path":"/V/Alpha EQ.vst3","uid":"U2","name":"Alpha EQ","key":"k1"}}]}]})J", v, err);
    song->openValue(v, "Device");
    r.app->arrangement()->openSong(std::move(song));
    r.settle();
    auto S = [&]() -> song::Song& { return *r.app->arrangement()->song(); };
    auto fx = [&] { return S().value().get("tracks").at(0).get("fx").at(0); };
    r.app->showArrangement(true);
    r.app->arrangement()->selectTrack(0);
    r.app->showDevices(true);
    r.settle(30);
    dev::DevicePanel* p = r.app->devicesDock()->chain()->panel("f1");
    check(p != nullptr && p->def().name == "Alpha EQ" && p->dial("p106") && p->dial("p100"), "device: the plug-in is a device with its own dials");
    if (!p) return 1;
    r.shot("plugin-in-chain");
    check(p->state().v.count("p106") && std::fabs(p->state().v.at("p106") - 0.6) < 0.001 && p->dial("p106")->format(0.6f) == "T6 Hz", "device: they stand as the plug-in stands, in its own words (" + p->dial("p106")->format(0.6f) + ")");
    const size_t undo = S().store().undoSteps().size();
    const int scenes = countLines("plugset");
    p->dial("p106")->onChange(0.7f);
    r.settle(5);
    check(countLines("plugset") == scenes + 1 && lastLine("plugset").find("\"id\":106") != std::string::npos, "device: a dial turns the plug-in");
    check(S().store().undoSteps().size() == undo && fm::json::toText(fx()).find("p106") == std::string::npos, "device: and writes nothing into the song's own values");
    r.settle(30);
    p = r.app->devicesDock()->chain()->panel("f1");
    check(p && p->dial("p106")->format(0.7f) == "seven Hz", "device: the plug-in's answer is the read-out");
    // it moved in its own window
    gEngine->onEvent(R"({"ev":"plug","key":"k1","k":"end","id":106})");
    r.settle(5);
    check(p && std::fabs(p->state().v.at("p106") - 0.9) < 0.001, "device: a knob turned in the plug-in's window moves the dial");
    // presets
    p->applyPreset(1);
    r.settle(5);
    check(lastLine("plugpreset").find("\"ref\":\"list:Warm\"") != std::string::npos && p->presetText() == "Warm", "device: its own presets (" + p->presetText() + ")");
    // the user's own
    gState = "MINE";
    p->ownSave("Bright");
    r.settle(5);
    check(r.app->devicesDock()->ownPresets().names(dev::plugType("/V/Alpha EQ.vst3", "U2"), false) == std::vector<std::string>{"Bright"} && r.app->devicesDock()->ownPresets().names("vst3", false).empty(), "device: a preset of the user's own, only for this plug-in");
    p->applyPreset((int)p->def().presets.size());
    r.settle(5);
    check(lastLine("plugload").find("\"state\":\"MINE\"") != std::string::npos && p->presetText() == "Bright", "device: and back into the plug-in");
    // Gain is the song's
    p->setValue("og", -6);
    r.settle(60);
    check(dev::songPlug(fx()).get("og").num() == -6 && gScene.find("Alpha EQ") != std::string::npos, "device: Gain is saved in the song");
    // lanes and modulators
    const song::Knob k = song::findKnob(S().value().get("tracks"), "f:t1:f1:p106");
    check(k && k.device == "Alpha EQ" && k.label == "Cutoff", "lanes: the parameter is a knob of the song (" + k.device + ", " + k.label + ")");
    S().pauto["f:t1:f1:p106"] = {{0, 0.1, 0}, {8, 0.9, 0}};
    const std::string list = S().autoListJson({});
    check(list.find("\"key\":\"p106\"") != std::string::npos && list.find("\"k\":\"fx\"") != std::string::npos, "lanes: 421Thalamus gets it");
    size_t mine = 0;
    for (auto& q : song::knobsOf(S().value().get("tracks"), 0)) mine += q.plug == "k1";
    check(mine == 10, "modulators: every dial of it can be picked (" + std::to_string(mine) + ")");
    // a modulator moves it around where the hand left it, and the song keeps that place
    S().pauto.clear();
    fm::Value M;
    fm::json::read(R"J([{"id":"m1","type":"lfo","p":{"sh":0,"sync":2,"syn":true},"routes":[{"pid":"f:t1:f1:p106","d":0.4}]}])J", M, err);
    const double hand = p->state().v.at("p106");
    S().setTrackDevices(0, "mods", M, false);
    r.app->arrangement()->onSongChanged();
    r.settle(5);
    auto base = [&] { return S().plugBases("k1").get("p106"); };
    check(base().isNum() && base().num() == hand, "modulators: the song keeps where the knob stands");
    dev::DevicePanel* now = r.app->devicesDock()->chain()->panel("f1");
    if (now) now->dial("p106")->onChange(0.35f);
    r.settle(5);
    gEngine->onEvent(R"({"ev":"plug","key":"k1","k":"restart","id":0})");  // read again while the modulator has it elsewhere
    r.settle(5);
    r.app->arrangement()->onSongChanged();
    const song::Knob mk = song::findKnob(S().value().get("tracks"), "f:t1:f1:p106");
    check(std::fabs(mk.base() - 0.7) < 0.001 && std::fabs(base().num() - 0.7) < 0.001, "modulators: a turn moves that place, a read does not (" + std::to_string(mk.base()) + ")");
    S().setTrackDevices(0, "mods", fm::Value(), false);
    r.app->arrangement()->onSongChanged();
    check(base().isNull() && std::fabs(song::findKnob(S().value().get("tracks"), "f:t1:f1:p106").base() - 0.7) < 0.001, "modulators: without one the knob is back there");
    p = r.app->devicesDock()->chain()->panel("f1");
    // its window comes back in the size it had
    auto window = [&]() -> EditorFrame* {
      for (View* l : r.win().layers()) if (l->describe() == "editor Alpha EQ") return static_cast<EditorFrame*>(l);
      return nullptr;
    };
    // Ilja, 23 Dec 2026: the window opens by itself on its plug-in's track; closed by hand it stays closed; the picture is the door
    r.settle(30);
    check(window() != nullptr, "window: it opens by itself on its plug-in's track");
    r.shot("plugin-door-open");
    {  // a window the app opened by itself is no hand on the plug-in, until a click goes into the plug-in's own view
      const std::string end = R"({"ev":"plug","key":"k1","k":"end","id":106)";
      check(S().save(out + "/hand.421", err) && !S().dirty(), "hand: a saved song, its plug-in's window open by itself");
      gState = "H1";
      gEngine->onEvent(end + ",\"new\":1}");
      r.settle(200);
      check(S().plugState("k1") == "H1" && !S().dirty(), "hand: what the plug-in reports while loading is no edit, though its window is open");
      gEngine->onEvent(R"({"ev":"editor","key":"k1","hand":true})");
      r.settle(2);
      check(window() != nullptr, "hand: the report of a click leaves the window open");
      gState = "H2";
      gEngine->onEvent(end + ",\"new\":1}");
      r.settle(200);
      check(S().plugState("k1") == "H2" && S().dirty(), "hand: after a click in the plug-in's view the same report is an edit of the song");
    }
    {  // Phase Plant: a knob that is no parameter; the plug-in says nothing, only the click is known (Mac mini, 24 Dec 2026)
      check(S().save(out + "/hand.421", err) && !S().dirty(), "silent knob: a saved song");
      gState = "H3";
      gEngine->onEvent(R"({"ev":"editor","key":"k1","hand":true})");
      r.settle(200);
      check(S().plugState("k1") == "H3" && S().dirty(), "silent knob: a click in the plug-in's view that changed it marks the song");
      check(S().save(out + "/hand.421", err) && !S().dirty(), "silent knob: saved again");
      gEngine->onEvent(R"({"ev":"editor","key":"k1","hand":true})");
      r.settle(200);
      check(!S().dirty(), "silent knob: a click that changed nothing does not");
    }
    if (window()) { window()->setZoom(1.5); r.settle(); window()->close(); r.settle(); }
    check(S().plugZoom("k1") == 1.5 && S().plugShut("k1") && S().save(out + "/zoom.421", err), "window: its size is kept in the song, and that it was closed");
    r.app->arrangement()->selectTrack(0);
    r.app->arrangement()->onSongChanged();
    r.settle(10);
    check(window() == nullptr, "window: closed by hand, it stays closed");
    if (View* b = r.findAny("Open its window")) r.click(b);
    r.settle(30);
    check(window() && std::fabs(window()->zoom() - 1.5) < 0.01 && !S().plugShut("k1"), "window: a click on the device's picture opens it, as big as it was");
    if (View* b = r.findAny("Open its window")) r.click(b);
    r.settle(10);
    check(window() == nullptr && S().plugShut("k1"), "window: the next click on the picture closes it");
    if (View* b = r.findAny("Open its window")) r.click(b);
    r.settle(30);
    check(window() != nullptr, "window: and it opens again");
    if (EditorFrame* ed = window()) {  // the Mixer goes in front of a plug-in when it opens, until the plug-in is grabbed (Ilja, 24 Dec 2026)
      ui::ArrangeScreen* A = r.app->arrangement();
      const bool open = !A->mixer()->hidden();
      if (!open) A->toggleMixer();
      r.settle(20);  // it flows out of its button first
      const SkRect mx = A->mixer()->winRect().makeInset(20, 40);
      r.win().placeLayer(ed, {mx.centerX(), mx.centerY()}, true);
      r.settle(3);
      if (open) { r.win().raiseOver(); r.settle(3); }
      check(SkRect::Intersects(mx, ed->winRect()) && r.win().behindOver(ed) && !ed->lastFrame().get("cuts").empty(),
            "window: behind the Mixer, the Mixer is cut out of the plug-in's own window (" + ed->lastFrame().get("cuts") + ")");
      r.win().raise(ed);
      r.settle(3);
      check(!r.win().behindOver(ed) && ed->lastFrame().get("cuts").empty(), "window: grabbed, it is whole in front of the Mixer");
      if (!open) A->toggleMixer();
      r.settle(3);
    }
    if (window()) window()->close();
    r.settle();
    // Remote Controls
    p->showRemotes(true);
    r.settle();
    r.shot("plugin-remotes");
    r.settle(150);  // (the settings are read once more, two seconds after the last touch)
    const int asked = (int)gLines.size();
    r.settle(200);
    check((int)gLines.size() == asked, "device: nothing asks while nothing changes (" + std::to_string(gLines.size() - asked) + ((int)gLines.size() > asked ? ": " + gLines.back().substr(0, 160) : "") + ")");
  }
  // ---- task ARA: Melodyne-like plug-ins edit clips; their edits live in the song (plugins/ara_host.h, core/ara_keep.cpp) ----
  {
    Rig r(dir + "/ara", out);  // a folder of its own: settings as a new user has them
    r.settle();
    check(r.app->plugins().araClips(), "ARA: on from the start (Settings > ARA plug-ins edit audio clips)");
    r.app->frame().cmds.run("plugins.scan");
    r.settle();
    const char* kSong = R"J({"bpm":120,"tracks":[{"id":"t1","name":"Voice","kind":"audio","vol":0.8,"pan":0,"fx":[],"clips":[{"id":"c1","start":0,"len":8,"off":0,"buf":"x","dur":4,"gain":0},{"id":"c2","start":8,"len":4,"off":0,"buf":"x","dur":4,"gain":0}]},
      {"id":"t2","name":"Keys","kind":"audio","vol":0.8,"pan":0,"fx":[],"clips":[]}]})J";
    auto open = [&](const char* text, const char* name, const char* araData) {
      auto song = std::make_unique<song::Song>();
      fm::Value v;
      std::string err;
      fm::json::read(text, v, err);
      song->openValue(v, name);
      if (araData) {
        fm::Value d;
        fm::json::read(std::string(R"J({"docs":[{"factory":"com.cele.melo","id":"melo-archive-1","name":"Melo","data":")J") + araData + "\"}]}", d, err);
        song->setViewValue("ara", d);
      }
      r.app->arrangement()->openSong(std::move(song));
      r.settle();
    };
    auto S = [&]() -> song::Song& { return *r.app->arrangement()->song(); };
    auto at = [&](const std::string& what) { for (size_t i = gLines.size(); i-- > 0;) if (gLines[i].find(what) != std::string::npos) return (int)i; return -1; };
    gLines.clear(); gAraKey.clear(); gAraData.clear();
    open(kSong, "Plain", nullptr);
    const int quiet = countLines("\"action\":\"save\"");
    r.settle(200);
    check(countLines("\"action\":\"save\"") == quiet && !r.app->ara()->live(), "ARA: nothing is asked in a song without an ARA plug-in");
    check(r.app->araOnClip("c1").empty(), "ARA: a track without an ARA plug-in has none");
    // "Edit with Melo" on a clip: the plug-in goes first on the track, the clip opens in it
    const plug::Found* melo = r.app->plugins().find("/V/Melo.vst3", "U3");
    check(melo && melo->ara, "ARA: the scan list knows Melo as an ARA plug-in");
    if (!melo) return 1;
    r.app->araEdit("c1", melo);
    r.settle(3);
    const fm::Value f0 = S().value().get("tracks").at(0).get("fx").at(0);
    const std::string mk = dev::songPlug(f0).isObj() ? std::string(dev::songPlug(f0).get("key").str()) : "";
    check(!mk.empty() && dev::songPlug(f0).get("uid").str() == "U3" && r.app->araOnClip("c1") == "Melo", "Edit with Melo: the plug-in is the track's first effect");
    check(gScene.find("\"ara\":true") != std::string::npos, "Edit with Melo: the engine is told it plays the clips");  // the clips' ids need sound files: tools/native-lab/ara_engine_check.py
    gAraKey = mk;
    r.settle(40);
    check(at("\"action\":\"select\"") >= 0 && lastLine("\"action\":\"select\"").find("c1") != std::string::npos && lastLine("\"action\":\"select\"").find(mk) != std::string::npos,
          "Edit with Melo: once it is loaded the clip is shown in its editor");
    check(r.findAny("editor Melo") != nullptr, "Edit with Melo: and its window opens");
    r.shot("ara-editor");
    // the plug-in says its content changed: read into the song two seconds later
    gAraData = "QUJD";
    const size_t undo = S().store().undoSteps().size();
    gEngine->onEvent(R"({"ev":"ara","k":"changed","what":"edit","doc":"com.cele.melo","src":"x.wav"})");
    r.settle(20);
    check(S().viewValue("ara").get("docs").size() == 0, "edits: not read at once (the plug-in may still be working)");
    r.settle(150);
    check(araDocsText(S()).find("QUJD") != std::string::npos && S().dirty() && S().store().undoSteps().size() == undo, "edits: read into the song two seconds after the plug-in changed them, no undo step");
    const int reads = countLines("\"action\":\"save\"");
    r.settle(200);
    check(countLines("\"action\":\"save\"") == reads, "edits: nothing asks while nothing changes");
    // selection
    r.app->arrangement()->sel = {"c2"};
    r.settle(30);
    check(lastLine("\"action\":\"select\"").find("c2") != std::string::npos, "selection: another selected clip of the track is shown in the plug-in");
    const int sels = countLines("\"action\":\"select\"");
    r.settle(60);
    check(countLines("\"action\":\"select\"") == sels, "selection: said once");
    // a save reads what was edited a moment ago; opened again the engine gets it before the song
    gAraData = "REVG";
    std::string err;
    const std::string file = out + "/ara-song.421";
    check(S().save(file, err) && araDocsText(S()).find("REVG") != std::string::npos, "save: the plug-in's newest edits are in the file" + (err.empty() ? "" : ": " + err));
    {
      song::Song t;
      const bool ok = t.open(file, err);
      check(ok && araDocsText(t).find("REVG") != std::string::npos && araDocsText(t).find("melo-archive-1") != std::string::npos, "save: opened again, the edits and their format are there");
    }
    // another song takes the engine: the first keeps what was edited in it, the second sends its own edits first
    song::Song* first = &S();
    (void)first;
    gAraData = "R0hJ";
    gLines.clear();
    open(kSong, "Second", "U0VDT05E");
    const int ld = at("\"action\":\"load\""), sc = at("\"cmd\":\"ara\",\"action\":\"save\"");
    check(ld >= 0 && gLines[(size_t)ld].find("U0VDT05E") != std::string::npos && gLines[(size_t)ld].find("melo-archive-1") != std::string::npos, "another song: its saved edits go to the engine");
    check(sc >= 0 && sc < ld, "another song: the song before is asked for its edits first");
    gLines.clear();
    open(kSong, "Third", nullptr);
    check(at("\"action\":\"load\"") >= 0 && lastLine("\"action\":\"load\"").find("\"docs\":\"[]\"") != std::string::npos, "a song without edits clears the engine's");
    // the plug-in's own transport buttons
    gEngine->onEvent(R"({"ev":"ara","k":"locate","t":2})");
    r.settle(3);
    check(std::abs(r.app->arrangement()->cursor() - 4) < 1e-6, "transport: the plug-in's Locate moves the play position (2 s at 120 = beat 4)");
  }
  song::setEngineFactory(nullptr);

  std::printf("%d of %d checks passed\n", gChecks - gFails, gChecks);
  return gFails ? 1 : 0;
}
