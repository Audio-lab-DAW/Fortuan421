// Fortuan Native (task NUI stage 13): headless checks of the plug-in side of the app.
//   fortuan_native_plugins_test --out DIR
// A fake engine answers the plug-in commands as 421Thalamus does (plugins, pluglist, plugparams, plugset, plugvals,
// plugpreset, editor) and records every line; the app (AppCore) runs on top of it. Exit code 0 = every check passed.
// DIR gets plugins-window.png, plugin-device.png and editor.png.
#include <cmath>
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include "core/app_core.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "platform/fontmgr.h"
#include "plugins/plugins.h"
#include "song/engine.h"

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
std::vector<std::pair<std::string, std::string>> gQueue;  // answers to give at the next poll
song::Engine* gEngine = nullptr;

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
  return s + R"(],"presets":[{"i":0,"n":"Init","src":"list"},{"i":1,"n":"Warm","src":"list"},{"i":2,"n":"My.vstpreset","src":"file"}]})";
}

class FakeEngine : public song::Engine {
 public:
  FakeEngine() { gEngine = this; }
  ~FakeEngine() override { gEngine = nullptr; }
  std::string name() const override { return "fake"; }
  bool hasSound() const override { return false; }
  void load(const std::string&, const std::string&, std::function<void(bool, std::string)> done) override { done(true, ""); }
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
  void setPluginsOff(bool off) override { offCalls.push_back(off); }
  void send(const std::string& line, std::function<void(const std::string&)> done) override {
    gLines.push_back(line);
    std::string c = cmdOf(line), a;
    if (c == "plugins") a = kScan;
    else if (c == "pluglist") a = R"({"re":"pluglist","ok":true,"loaded":[{"key":"t1","name":"Zeta Synth","vendor":"Test","instrument":true,"active":true}]})";
    else if (c == "plugparams") a = paramsAnswer();
    else if (c == "plugset") {
      int id = num(line, "\"id\":");
      a = R"({"re":"plugset","ok":true,"key":"t1","vals":[[)" + std::to_string(id) + ",0.7,\"seven\"]]}";
    } else if (c == "plugvals") a = R"({"re":"plugvals","ok":true,"key":"t1","all":false,"vals":[[106,0.9,"9 kHz"]]})";
    else if (c == "plugpreset") {
      std::string v;
      for (int i = 0; i < 12; ++i) v += (i ? "," : "") + std::string("[") + std::to_string(100 + i) + ",0.25,\"q\"]";
      a = R"({"re":"plugpreset","ok":true,"key":"t1","i":1,"vals":[)" + v + "]}";
    } else if (c == "editor") {
      std::string act = str(line, "\"action\":\"");
      double z = line.find("\"zoom\":") != std::string::npos ? std::atof(line.c_str() + line.find("\"zoom\":") + 7) : 1;
      if (act == "open") a = R"({"re":"editor","ok":true,"key":"t1","open":true,"inApp":true,"resizable":true,"width":500,"height":300})";
      else if (act == "zoom") a = "{\"re\":\"editor\",\"ok\":true,\"zoom\":" + std::to_string(z) + ",\"width\":" + std::to_string((int)(500 * z)) + ",\"height\":" + std::to_string((int)(300 * z)) + "}";
      else if (act == "size") a = "{\"re\":\"editor\",\"ok\":true,\"resizable\":true,\"width\":" + std::to_string(num(line, "\"w\":")) + ",\"height\":" + std::to_string(num(line, "\"h\":")) + "}";
      else if (act == "frame") a = R"({"re":"editor","ok":true,"inApp":true,"shown":true,"resizable":true,"zoom":1,"width":0,"height":0})";
      else a = R"({"re":"editor","ok":true})";
    } else a = R"({"ok":false,"error":"unknown"})";
    fDue.push_back({std::move(done), a});
  }
  std::vector<bool> offCalls;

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
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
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
    check(r.app->frame().cmds.find("plugins.list") && r.app->frame().cmds.find("plugins.scan"), "commands: VST3 plug-ins window and scan in the palette");
    r.app->frame().cmds.run("plugins.scan");
    r.settle();
    check(r.app->plugins().list().plugins.size() == 3, "commands: Scan for VST3 plug-ins fills the list");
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
      check(d && r.find(d, "T6 Hz"), "device panel: the plug-in's own text and unit on the dial");
      int before = countLines("\"plugset\"");
      p->selectTab(0);
      r.settle(2);
      if (d) d->setValue(0.8f, true);
      r.settle(2);
      check(countLines("\"plugset\"") == before + 1 && lastLine("\"plugset\"").find("\"id\":106") != std::string::npos, "device panel: turning a dial sets the plug-in's parameter");
      p->applyPreset(1);
      r.settle(2);
      check(lastLine("plugpreset").find("\"i\":1") != std::string::npos && p->dial("p100") && std::fabs(p->dial("p100")->value() - 0.25f) < 1e-4,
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
        check(countLines("\"frame\"") > frames0 && std::fabs(f.getNum("x") - (wr.left() + 100)) < 0.5 && std::fabs(f.getNum("y") - (wr.top() + 26 + 200)) < 0.5,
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
        // a layer over the plug-in hides its panel (system windows would cover the menu)
        int beh = countLines("\"behind\"");
        SkRect er = ed->winRect();
        ui::openMenu(r.win(), {{"One", [] {}}, {"Two", [] {}}}, {er.left() + 20, er.top() + 40});
        r.settle(3);
        check(countLines("\"behind\"") == beh + 1, "editor: a menu over it hides the plug-in panels");
        for (View* l : r.win().layers()) if (l->describe().rfind("editor ", 0) != 0 && l->describe() != "plug-in layer" && l->describe() != "plug-ins window") r.win().closeLayer(l);
        r.settle(3);
        check(countLines("\"front\"") >= 1, "editor: back in front when the menu closes");
        r.app->appShown(false);
        r.app->appShown(true);
        check(lastLine("\"app\"").find("\"shown\":true") != std::string::npos && countLines("\"app\"") == 2, "editor: panels hide with the app in the back");
        gEngine->onEvent(R"({"ev":"editor","key":"t1","open":false})");
        r.settle(3);
        check(r.findAny("editor Zeta Synth") == nullptr, "editor: closing the plug-in's window closes the frame");
      }
    }
    // ARA: the scene marks the first ARA plug-in on an audio track
    r.app->frame().prefs.set("audio.araClips", Json(true));
    check(r.app->plugins().araClips(), "ARA: the Settings switch turns ARA clips on");
    r.app->frame().prefs.set("audio.araClips", Json(false));
    check(!r.app->plugins().araClips(), "ARA: and off");
  }
  song::setEngineFactory(nullptr);

  std::printf("%d of %d checks passed\n", gChecks - gFails, gChecks);
  return gFails ? 1 : 0;
}
