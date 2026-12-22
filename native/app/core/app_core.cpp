// Fortuan Native (task NUI stage 3/4): see app_core.h.
#include "core/app_core.h"
#include "mixer/mixer.h"
#include "spectral/view.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>

#include "bench/b1.h"
#include "pianoroll/piano_roll.h"
#include "clipfx/dock.h"
#include "clipfx/install.h"
#include "clips/clips.h"
#include "cmds/more_commands.h"
#include "rest/analysis.h"
#include "rest/clip_menu.h"
#include "rest/rest.h"
#include "lessons/lessons.h"
#include "workshop/workshop.h"
#include "include/core/SkCanvas.h"
#include "frame/windows_more.h"  // task NGP settings
#include "midiwin/midiwin.h"
#include "samples/install.h"
#include "json.h"
#include "pf421.h"

namespace fn {

namespace {
// the undo history window (stage 14) over the open song's store (stage 2)
class SongHistory : public frame::HistoryModel {
 public:
  explicit SongHistory(ui::ArrangeScreen* a) : fA(a) {}
  std::vector<frame::HistoryEntry> undoList() const override {
    std::vector<frame::HistoryEntry> o;
    if (song::Song* s = fA->song()) { auto& u = s->history().undoSteps(); for (size_t i = u.size(); i-- > 0;) o.push_back({u[i].label, "", ""}); }
    return o;
  }
  std::vector<frame::HistoryEntry> redoList() const override {
    std::vector<frame::HistoryEntry> o;
    if (song::Song* s = fA->song()) { auto& r = s->history().redoSteps(); for (size_t i = r.size(); i-- > 0;) o.push_back({r[i].label, "", ""}); }
    return o;
  }
  void jump(int steps) override { for (int i = 0; i < std::abs(steps); ++i) fA->undoRedo(steps > 0); }

 private:
  ui::ArrangeScreen* fA;
};

// a MIDI Toolkit that follows the song's key ("Project key") is on some track
bool usesProjectKey(const song::Song& s) {
  fm::Value T = s.value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    fm::Value F = T.at(i).get("fx");
    for (size_t k = 0; k < F.size(); ++k)
      if (F.at(k).get("type").str() == "mutil" && F.at(k).get("p").get("scale").str() == "project") return true;
  }
  return false;
}
void putKey(song::Song& s, int root, const std::string& scale) {
  fm::ObjBuilder o;
  o.set(fm::key("root"), fm::Value::num(root));
  o.set(fm::key("scale"), fm::Value::str(scale));
  s.setSongKey("prKey", o.build());
}
}  // namespace

ui::Gallery (*AppCore::testScreens)(ui::Window&, int) = nullptr;

AppCore::AppCore(Host& host, int shapes, bool startup) : fHost(host), fText(host.fontMgr()), fUi(host, fText), fStartup(startup) {
  if (testScreens) fG = testScreens(fUi, shapes);  // test programs only: the app is built without the gallery
  // the window's root holds the screens: the widget gallery and (stage 6) the arrangement, one shown at a time
  auto root = std::make_unique<ui::View>();
  if (fG.root) {
    fGalleryRoot = root->addChild(std::move(fG.root));
    fGalleryRoot->grow();
  }
  fArr = root->add<ui::ArrangeScreen>(song::makeEngine());
  fArr->setHidden(true);
  // stage 9: the devices dock under the arrangement: the selected track's instrument and effects, the browser drawer
  fDevices = root->add<dev::DevicesDock>();
  fDevices->setHidden(true);
  fDevices->write = [this](int t, const char* k, fm::Value v, bool reload) {
    song::Song* s = fArr->song();
    if (!s || !s->setTrackDevices(t, k, std::move(v), false)) return;
    if (reload && usesProjectKey(*s) && !s->value().get("prKey").isObj()) putKey(*s, fArr->pianoRoll()->root, fArr->pianoRoll()->scaleKey());
    fArr->edited(reload);
  };
  fDevices->params = [this](const std::string& list) { fArr->engine().params(list); };  // stage 8: live values
  // a device's dials: Touch / Latch / override, lanes, modulators (song/knobs.h ids)
  fDevices->touch = [this](const std::string& pid, double n, int phase) { return (int)fArr->touchKnob(pid, n, phase); };
  fDevices->showLane = [this](const std::string& pid) { fArr->showKnobLane(pid); };
  fDevices->laneOff = [this](const std::string& pid, bool off) { fArr->knobLaneOff(pid, off); };
  fDevices->mods = [this](int t, fm::Value v, bool done) { fArr->modsEdited(t, std::move(v), done); };
  fDevices->look = [this](const std::string& pid) {
    const auto k = fArr->knobLook(pid);
    ui::DialLook l;
    l.lane = k.lane; l.on = k.on; l.v = (float)k.v;
    l.mod = k.mod.any; l.lo = (float)k.mod.lo; l.hi = (float)k.mod.hi; l.live = k.mod.live; l.now = (float)k.mod.now;
    l.color = 0xff4cc9f0;
    return l;
  };
  // task WLP: the dock's track strip (vol / pan live like the Mixer's fader, then one undo step; trim / width / phase
  // need a new scene; mute / solo and record as in the headers and the transport)
  fDevices->trackNum = [this](int t, const char* k, double v, bool commit) {
    song::Song* s = fArr->song();
    if (!s || t < 0 || t >= (int)s->tracks.size()) return;
    const song::Track& tr = s->tracks[t];
    double live = v;
    if (std::string(k) == "vol") {
      bool solo = false;
      for (auto& o : s->tracks) solo |= o.solo;
      live = tr.mute || (solo && !tr.solo && !tr.bus) ? 0 : v * s->vcaGain(tr);
    }
    char num[40];
    std::snprintf(num, sizeof num, "%.6g", live);
    fArr->engine().params("[{\"n\":\"" + tr.id + "\",\"k\":\"" + k + "\",\"v\":" + num + "}]");
    if (!commit) return;
    s->label(std::string(std::string(k) == "pan" ? "Pan " : "Volume ") + tr.name);
    s->setTrackNum(t, k, v);
    fArr->edited(false);
  };
  fDevices->trackKey = [this](int t, const char* k, fm::Value v) {
    song::Song* s = fArr->song();
    if (!s || t < 0 || t >= (int)s->tracks.size()) return;
    s->label(std::string(k) == "trim" ? "Track gain" : std::string(k) == "width" ? "Track width" : std::string(k) == "fxByp" ? "Track effects on / off" : "Track phase");
    s->setMixValue(t, k, std::move(v));
    fArr->edited(true);
  };
  fDevices->toggleTrack = [this](int t, const char* k) {
    fArr->toggleTrack(t, k);
    if (song::Song* s = fArr->song()) fDevices->setTracks(s->value().get("tracks"));
  };
  fDevices->savePins = [this](const fm::Value& pins) { if (song::Song* s = fArr->song()) s->setViewValue("pins", pins); };
  fDevices->selectTrack = [this](int t) { showDevices(true); fArr->selectTrack(t); };
  fDevices->record = [this] { fFrame->cmds.run("transport.record"); };
  fDevices->changeStep = [this, from = std::make_shared<size_t>(0)](int phase) {  // Change: one undo step for the whole visit
    song::Song* s = fArr->song();
    if (!s) return;
    if (phase == 0) *from = s->history().undoSteps().size();
    else if (phase == 1) { s->squashSince(*from, "Change device"); fArr->edited(true); }
    else while (s->history().undoSteps().size() > *from && fArr->undoRedo(false)) {}
  };
  fDevices->openPlugin = [this](const dev::DeviceState& s) {  // stage 13: the plug-in's own panel
    auto get = [&](const char* k) { auto it = s.s.find(k); return it == s.s.end() ? std::string() : it->second; };
    plug::openPluginDevice(fUi, plugins(), plug::Loaded{get("key"), get("name"), "", false});
  };
  fDevices->askName = [this](const std::string& title, const std::string& first, std::function<void(const std::string&)> done) {
    ui::askText(fUi, title, first, std::move(done));
  };
  // stage 9b: Chord sets = its own drawer in the dock (Ilja 17 Dec, task BTS), the Chord Match preset picker
  fDevices->addDrawer("Chord sets", midiwin::makeChordPicker(midiwin::hub()), "Chord Match presets: pick the chord set the pads play");
  fArr->onSongChanged = [this] {
    song::Song* s = fArr->song();
    if (!s) return;
    const fm::Value pins = s->viewValue("pins");
    fDevices->setPins(pins.isArr() ? pins : s->value().get("pins"));  // (a song of the web app has them in the song itself)
    fDevices->setTracks(s->value().get("tracks"));
    if (fm::Value k = s->value().get("prKey"); k.isObj()) fArr->pianoRoll()->setKey((int)k.get("root").num(), std::string(k.get("scale").str()));
    if (fArr->selTrack != fDevTrack) { fDevTrack = fArr->selTrack; fDevices->setTrack(fDevTrack); }
    syncClipDock();
  };
  // stage 9b: the dock follows the selected track (header and clip clicks), not only song changes
  fArr->onEditTrack = [this](int) { showDevices(true); fDevices->showClip(false); };  // task WLP2: the header's e button
  fArr->onSelTrack = [this](int t) {
    if (t == fDevTrack || !fArr->song()) return;
    fDevTrack = t;
    fDevices->setTrack(t);
  };
  // task WLP: the web app's transport bar and Map go under the devices dock (the screen made them)
  if (auto bottom = fArr->takeBottom()) { fArrBottom = root->addChild(std::move(bottom)); fArrBottom->setHidden(true); }
  fArr->onSamples = [this] {
    if (fDevices->hidden() && fArr->song()) { fDevicesOn = true; showArrangement(true); }
    fDevices->openDrawer(fDevices->drawerOpen() == "Samples" ? "" : "Samples");
  };
  fB1 = root->add<bench::B1Runner>(*this);  // task NBM: hidden, ticks only while a benchmark runs
  fUi.setRoot(std::move(root));
  if (fG.themeBtn) fG.themeBtn->onClick = [this] { fFrame->cmds.run("view.themePick"); };
  frame::FrameInfo fi;
  fi.version = FN_APP_VERSION;
  fi.product = FN_DAW_VERSION;  // task SPN: the version the splash, About and Settings card show
  fi.platform = FN_APP_PLATFORM;
  fFrame = std::make_unique<frame::AppFrame>(host, fUi, fi);
  fFrame->begin();
  fFrame->prefs.define("devices.ownPresets", frame::Json(std::string()));
  fDevices->setOwnPresets(fFrame->prefs.text("devices.ownPresets"));
  fDevices->saveOwn = [this](const std::string& json) { fFrame->prefs.set("devices.ownPresets", frame::Json(json)); };
  fArr->onCommand = [this](const std::string& id) { fFrame->cmds.run(id); };  // task WLP2: + Audio / + Instrument
  // task NGP settings: more Settings rows, keyboard shortcuts, CPU box, What is new; Snap and Follow reach the arrangement
  frame::installMore(*fFrame, {[this](const std::string& s) { fArr->snap = s; }, [this](bool on) { fArr->follow = on; }});
  // the gallery's own size slider and theme button write the setting, so they persist and stay in step with Settings
  if (fG.size) fG.size->onChange = [this](float v) { fFrame->prefs.set("look.zoom", frame::Json(0.5 + std::round(v * 30) * 0.05)); };
  fFrame->prefs.observe([this](const std::string& id) {
    if (id == "look.theme" && fG.themeBtn) fG.themeBtn->setText("Theme: " + fUi.theme().name);
    if (id == "look.zoom" && fG.size) fG.size->setValue((fUi.zoom() - 0.5f) / 1.5f);
    if (id == "performance.hud" || id == "performance.hudStyle") fUi.invalidateAll();
  });
  // task MWA: moved windows and the frame-rate read-out come back where they were left
  {
    frame::Prefs& P = fFrame->prefs;
    P.define("view.windowPlaces", frame::Json::object());
    P.define("performance.hudPos", frame::Json::object());
    for (auto& [name, at] : P.get("view.windowPlaces").o)
      fUi.places[name] = {(float)at.getNum("x"), (float)at.getNum("y")};
    fUi.onPlaced = [this] {
      fDevices->placed();  // a device's own window: the song keeps its place
      frame::Json all = frame::Json::object();
      for (auto& [name, at] : fUi.places) all.set(name, frame::Json::object().set("x", (double)at.x()).set("y", (double)at.y()));
      fFrame->prefs.set("view.windowPlaces", std::move(all));
    };
    const frame::Json h = P.get("performance.hudPos");
    if (h.find("x")) { fHudPlaced = true; fHudAt = {(float)h.getNum("x"), (float)h.getNum("y")}; }
  }
  if (fG.themeBtn) fG.themeBtn->setText("Theme: " + fUi.theme().name);
  // stage 10b: the piano roll's own settings (tools, snap, key, quantize, capture, where it opens) live in Prefs
  fFrame->prefs.define("pianoroll.state", frame::Json(std::string()));
  fArr->pianoRoll()->applySettings(fFrame->prefs.text("pianoroll.state"));
  fArr->pianoRoll()->onKey = [this](int root, const std::string& scale) {  // the key belongs to the song; a MIDI Toolkit set to it hears it at once
    song::Song* s = fArr->song();
    if (!s) return;
    s->label("Song key");
    putKey(*s, root, scale);
    fArr->edited(usesProjectKey(*s));
  };
  fArr->pianoRoll()->onSettings = [this](const std::string& s) {
    if (fFrame->prefs.text("pianoroll.state") != s) fFrame->prefs.set("pianoroll.state", frame::Json(s));
  };
  // stage 13: VST3 plug-ins through the engine; safe mode (after a crash) keeps every plug-in out
  fPlug = std::make_unique<plug::PluginHost>(fArr->engine(), startup ? host.settingsDir() : std::string());
  fPlug->setSafeMode(fFrame->safeMode());
  fPlug->setAraClips(fFrame->prefs.flag("audio.araClips"));
  fFrame->prefs.observe([this](const std::string& id) {
    if (id == "audio.araClips") fPlug->setAraClips(fFrame->prefs.flag("audio.araClips"));
  });
  {
    frame::CommandDef d;
    d.id = "plugins.list"; d.title = "VST3 plug-ins…"; d.group = "View"; d.keywords = "vst vst3 plugin scan ara melodyne";
    d.run = [this] { plug::openPluginsWindow(fUi, *fPlug); };
    fFrame->cmds.add(std::move(d));
    frame::CommandDef s;
    s.id = "plugins.scan"; s.title = "Scan for VST3 plug-ins"; s.group = "View"; s.keywords = "vst vst3 plugin rescan";
    s.run = [this] {
      fPlug->scan([this](const std::string& err) {
        fUi.notify(err.empty() ? "VST3 scan: " + std::to_string(fPlug->list().plugins.size()) + " plug-ins found" : "VST3 scan: " + err, err.empty() ? 1 : 2);
      });
    };
    fFrame->cmds.add(std::move(s));
  }
  // controllers (stage 12): the real MIDI system only in the app itself, never in the gallery tests
  fCtlModel = std::make_unique<ctl::SongModel>(*fArr);
  fArr->moreLive = [this](std::vector<std::string>& ids) { fCtlModel->liveTracks(ids); };
  fCtl = std::make_unique<ctl::Controllers>(*fFrame, fUi, *fCtlModel, startup ? ctl::makePlatformMidi() : nullptr);
  fFrame->openProject = [this](const std::string& p) {
    fFiles = {p};
    if (fG.files) fG.files->setText("Opened 1 file: " + p);
    if (openSong(p)) {
      fFrame->session.project = p;
      fFrame->session.addRecent(p);
    }
  };
  fFrame->newProject = [this](const frame::Template& t) {
    if (newSong(t.key, t.bpm)) fFrame->session.project.clear();
  };
  smp::SamplesFeature* smpf = fSamples = smp::installSamples(*fFrame, fUi, fArr);  // task NGP: Sample browser, Where it clipped (samples/)
  // stage 9b: Samples = its own drawer in the devices dock (Ilja 17 Dec, task BTS), the compact Sample browser
  fDevices->addDrawer("Samples", std::make_unique<smp::SampleBrowser>(smpf->lib, smpf->sampleHost, true),
                      "Samples: your folders, Find similar, Fits this song");
  fArr->onOpenFile = [this] { fFrame->cmds.run("file.open"); };
  fFiles2 = std::make_unique<files::FileServices>(host, fUi, *fFrame, fArr);
  fArr->onTimeMachine = [this] { fFrame->cmds.run("project.timeMachine"); };
  // task WLP: the frame bars' buttons run the app's commands and show their checked states
  fArr->runCmd = [this](const std::string& id) { fFrame->cmds.run(id); };
  fArr->cmdOn = [this](const std::string& id) {
    const frame::CommandDef* d = fFrame->cmds.find(id);
    return d && d->checked && d->checked();
  };
  spectral::install(fFrame->cmds, fUi, fArr);  // task NGP: Spectrum view + repair of audio clips (audio.spectral*)
  midiwin::install(*fFrame, fUi, fArr);  // task NGP: Capture and Chord Match commands
  fClipFx = clipfx::install(fFrame->cmds, fUi, *fArr);  // task NGP clipfx: clip devices, renders, Strip silence, Bounce
  // transport keys while the arrangement is shown (a focused text field takes its keys first)
  auto when = [this](std::function<void()> f) { return [this, f] { if (!fArr->hidden()) f(); }; };
  fUi.addShortcut({Key::Space, 0, when([this] { fArr->togglePlay(); }), "Play / stop"});
  fUi.addShortcut({Key::Home, 0, when([this] { fArr->locate(0); }), "Go to the start"});
  fUi.addShortcut({Key::L, 0, when([this] { fArr->toggleLoop(); }), "Loop on / off"});
  fUi.addShortcut({Key::D, kShift, when([this] { showDevices(!fDevicesOn); }), "Show / hide the devices"});
  fUi.addShortcut({Key::X, 0, when([this] { fArr->toggleMixer(); }), "Mixer"});
  // stage 8: undo (the song model's store) and the Mixer's commands, in the one registry (menus, palette, shortcuts)
  fHist = std::make_unique<SongHistory>(fArr);
  fFrame->history = fHist.get();
  auto C = [this](const char* id, const char* title, const char* group, std::function<void()> run, Key k = Key::Unknown, uint32_t m = 0) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = group; d.run = std::move(run); d.key = k; d.mods = m;
    fFrame->cmds.add(std::move(d));
    std::string cid = id;
    if (k != Key::Unknown) fUi.addShortcut({k, m, [this, cid] { fFrame->cmds.run(cid); }, title});
  };
  auto mx = [this](std::function<void(ui::MixerPanel*)> f) {
    return [this, f] {
      if (!fArr->song()) { fUi.notify("Open a song first", 0); return; }
      showArrangement(true);
      if (fArr->mixer()->hidden()) fArr->toggleMixer();
      f(fArr->mixer());
    };
  };
  C("edit.undo", "Undo", "Edit", [this] { if (!fArr->undoRedo(false)) fUi.notify("Nothing to undo", 0); }, Key::Z, kPrimary);
  C("edit.redo", "Redo", "Edit", [this] { if (!fArr->undoRedo(true)) fUi.notify("Nothing to redo", 0); }, Key::Z, kPrimary | kShift);
  C("view.mixer", "Mixer window", "View", [this] { if (fArr->song()) { showArrangement(true); fArr->toggleMixer(); } }, Key::M, kShift);
  C("mix.vca", "VCA faders", "View", mx([](ui::MixerPanel* m) { m->openVca(); }));
  C("mix.snaps", "Mix snapshots", "View", mx([](ui::MixerPanel* m) { m->openSnapshots(); }));
  C("mix.routing", "Routing map", "View", mx([](ui::MixerPanel* m) { m->openRouting(); }));
  C("mix.guardToggle", "Headroom guard: on or off", "Edit", mx([](ui::MixerPanel* m) { m->setGuard(!m->guardOn()); }));
  C("mix.guardReset", "Headroom guard: reset to 0 dB", "Edit", mx([](ui::MixerPanel* m) { m->resetGuard(); }));
  fArr->mixer()->runCmd = [this](const std::string& id) { fFrame->cmds.run(id); };  // task WLP4: the Master's Fit to headroom

  // task NBM: the benchmark B1 (replaces the app frame's placeholder; the Performance window's button runs it too)
  auto B = [this](const char* id, const char* title, std::function<void()> run, const char* kw) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = "Help"; d.run = std::move(run); d.keywords = kw;
    fFrame->cmds.add(std::move(d));
  };
  if (auto* cpu = fArr->cpuMeter()) {
    cpu->read = [this] { return fArr->engine().engineLoad(); };
    cpu->playing = [this] { return fArr->playing(); };
    fFrame->engineLoad = [cpu] { return cpu->value(); };
  }
  fFrame->engineLines = [this]() -> std::vector<std::string> {
    if (!fArr->engine().hasSound()) return {};
    char b[64];
    std::snprintf(b, sizeof b, "Late buffers     %6lld", fArr->engine().dropouts());
    return {b};
  };
  std::function<void()> frameBench;  // the app frame's own scripted steps (tests set benchmarkSteps) stay as they were
  if (const frame::CommandDef* d = fFrame->cmds.find("help.benchmark")) frameBench = d->run;
  B("help.benchmark", "Run the benchmark (B1: Light, Normal, Heavy)…", [this, frameBench] {
      if (fFrame->benchmarkSteps && frameBench) frameBench(); else fB1->start("all", false); }, "performance test fps cpu gpu bench");
  B("help.benchmarkTrace", "Run the benchmark with an Instruments trace…", [this] { fB1->start("all", true); }, "performance test trace instruments signpost");
  B("help.benchmarkLight", "Run the benchmark, Light only…", [this] { fB1->start("light", false); }, "performance test quick");
  B("help.benchmarkStop", "Stop the benchmark", [this] { fB1->stopRun(); }, "performance test cancel");
  fAi = std::make_unique<ai::AiServices>(fUi, *fFrame, songBridge());
  cmds::installMoreCommands(*this);  // task NGP3: the parity list's missing commands (cmds/more_commands.cpp)
  rest::install(*this);              // task NGP7: the features behind the last parity commands (rest/)
  lessons::install(*this);           // task NGP4: Lessons (help.lessons, lm.*)
  wireClipDock();
  wireSettings();
  workshop::install(*this);          // task NGP5: Workshop commands tab, macros, own keys, My toolbar (last: sees every command)
}

// stage 15: what analysis and AI may do to the song. Song changes other stages own are used when they exist
// (checked at compile time), so this keeps working as stages 7, 8 and 10 land.
ai::SongBridge AppCore::songBridge() {
  ai::SongBridge b;
  b.song = [this]() -> song::Song* { return fArr->song() && !fArr->song()->empty() ? fArr->song() : nullptr; };
  b.toggle = [this](int t, const char* k) { fArr->toggleTrack(t, k); };
  b.setBpm = [this](double v) { fArr->setBpm(v); };
  b.playing = [this] { return fArr->playing(); };
  b.selectedTrack = [this] { return fArr->song() ? fArr->selTrack : -1; };
  // task NGP3: Add a Cortex track / Add Cortex or Synapse to the selected track (track -2 = a new instrument track)
  b.addDevice = [this](int t, const std::string& type) {
    if (t == -2) { bool ok = cmds::addInstrumentTrack(*this, type) >= 0; if (ok) showDevices(true); return ok; }
    bool ok = cmds::addEffect(*this, t, type);
    if (ok) showDevices(true);
    return ok;
  };
  b.setNum = [this](int t, const char* k, double v) {
    auto set = [&](auto& s) -> bool {
      if constexpr (requires { s.setTrackNum(t, k, v); }) { s.setTrackNum(t, k, v); return true; }
      else return false;
    };
    return fArr->song() && set(*fArr->song());
  };
  b.undo = [this] {
    return fArr->song() && fArr->undo();
  };
  b.writeNotes = [this](const std::vector<ai::GNote>& n, const std::string& name) -> std::string {
    std::error_code ec;
    const std::string dir = fHost.settingsDir() + "/generated";
    std::filesystem::create_directories(dir, ec);
    std::string safe;
    for (char c : name) safe += std::isalnum((unsigned char)c) ? c : '-';
    const std::string p = dir + "/" + safe + ".mid";
    std::string err;
    const double bpm = fArr->song() ? fArr->song()->bpm : 120;
    if (!ai::writeMidiFile(p, n, bpm, err)) return err;
    double at = 0;
    const int t = fArr->song() && !fArr->song()->empty() ? ai::writeNotesClip(*fArr->song(), fArr->selTrack, n, name, at) : -1;
    if (t < 0) return "Saved as " + p + " (open a song with an instrument track to write it into a clip).";
    fArr->edited(true);
    return "Written into " + fArr->song()->tracks[t].name + " at bar " + std::to_string((int)(at / 4) + 1) + " (undo takes it back). Also saved as " + p + ".";
  };
  // stage 15b: split stems / sung takes become new audio tracks from the song's start, one undo step for the set
  b.addAudio = [this](const std::vector<std::string>& wavs, const std::string& name) -> std::string {
    song::Song* s = fArr->song();
    if (!s || s->empty()) return "";
    int added = 0, first = -1;
    std::string err;
    for (auto& w : wavs) {
      ai::Audio a;
      if (!ai::readWav(w, a, err) || !a.frames()) continue;
      const std::string buf = s->addAudio(a.ch[0], a.ch.size() > 1 ? a.ch[1] : std::vector<float>(), a.sr, err);
      if (buf.empty()) continue;
      if (added) s->amendNext();
      const std::string tn = wavs.size() == 1 ? name : [&] { auto u = std::filesystem::u8path(w).stem().u8string(); return std::string(u.begin(), u.end()); }();
      int t = -1;
      if (s->addAudioClip(-1, buf, 0, tn, &t).empty()) continue;
      if (first < 0) first = t;
      ++added;
    }
    if (!added) return err.empty() ? "" : "Could not add the audio: " + err;
    fArr->selTrack = first;
    fArr->edited(true);
    return added == 1 ? "Added as the track " + name + " (undo takes it back)."
                      : "Added " + std::to_string(added) + " tracks (" + name + " stems; one undo takes them back).";
  };
  return b;
}

void AppCore::frameDone(const FrameTiming& t) {
  fStats.add(t);
  feedDock();
  fFrame->frameDone(t, fUi.stats().dirtyShare);
  fB1->frame(t, fUi.stats().dirtyShare);
}

void AppCore::feedDock() {
  if (auto* cpu = fArr->cpuMeter()) cpu->sample(fArr->playing());  // the sound engine's load, at most once a second
  // stage 9b: the shown track's levels into the dock's analysis pictures (the dock skips unchanged values)
  if (!fDevices->hidden() && fDevTrack >= 0 && (size_t)fDevTrack < fArr->meters().size()) {
    const song::Meter& m = fArr->meters()[(size_t)fDevTrack];
    fDevices->setLive(m.l, m.r, m.corr, m.scope.empty() ? nullptr : &m.scope);
  }
  fDevices->eachFloat([&](int t, dev::DevicePanel& p) {
    if (!p.wantsLive() || (size_t)t >= fArr->meters().size()) return;
    const auto& m = fArr->meters()[(size_t)t];
    p.setLive(m.l, m.r, m.corr, m.scope.empty() ? nullptr : &m.scope);
  });
  if ((!fDevices->hidden() || fDevices->floats()) && fArr->song()) fDevices->updateLooks(fArr->beatNow());  // automated and modulated dials
}

AppCore::~AppCore() {
  song::Song::beforeSave = nullptr;
  song::Song::afterSave = nullptr;
  rest::syncShutdown();  // task NGP8: the MIDI clock thread sends through the controllers' MIDI and reads the engine
  // stage 9b: the dock's drawer pages point into features that are siblings in the root; the root's children are
  // destroyed in an order the C++ library picks (libc++: last first), so the pages go now
  fClipDock = nullptr;
  fDevices->setClipRow(nullptr);
  fDevices->clearDrawers();
  // the plug-in windows and panels go before the engine they talk to
  for (ui::View* l : fUi.layers()) fUi.closeLayer(l);
  fUi.freeClosedLayers();  // task NGP7: closed layers wait for the next frame; a plug-in panel among them must go before fPlug
  fPlug.reset();
}

void AppCore::windowMoved() {
  for (ui::View* l : fUi.layers())
    if (l->describe().rfind("editor ", 0) == 0) static_cast<plug::EditorFrame*>(l)->place();
}

void AppCore::appShown(bool shown) {
  if (fPlug) fPlug->setAppShown(shown);
  fInBack = !shown;
  applyRates();
  if (!shown) songTick(true);
}

// a layer over an open plug-in window (a menu, Settings, the palette) hides the plug-in panels: they are system windows
// above the app and would cover it
void AppCore::plugCovered() {
  std::vector<ui::View*> L = fUi.layers();
  bool covered = false, seen = false;
  std::vector<SkRect> eds;
  for (ui::View* l : L) {
    bool ed = l->describe().rfind("editor ", 0) == 0;
    if (ed) { eds.push_back(l->winRect()); seen = true; continue; }
    if (!seen || l == fUi.tooltip()) continue;
    for (auto& r : eds) if (SkRect::Intersects(r, l->winRect())) covered = true;
  }
  fPlug->setCovered(covered);
}

// the devices of the selected audio clip in the dock (clipfx/dock.h)
void AppCore::wireClipDock() {
  clipfx::ClipDockHooks h;
  auto cmd = [this](const std::string& id, const char* c) { fArr->select({id}, false); fFrame->cmds.run(c); };
  h.work = [this](std::function<std::function<void()>()> w) { rest::background(*this, std::move(w)); };
  h.normalize = [this](const std::vector<std::string>& ids) { rest::normalizeClips(*this, ids, -1); };
  h.warp = [this](const std::string& id) {
    song::Song* s = fArr->song();
    if (!s) return;
    int t = 0, i = 0;
    if (!s->findClip(id, t, i)) return;
    if (!s->tracks[(size_t)t].clips[(size_t)i].warpOn) {
      if (!s->clipValue(id).get("warp").get("mp").isStr()) rest::warpAuto(*this, id);
      else if (s->setWarp(id, true, nullptr, false)) fArr->edited();
      return;
    }
    if (s->setWarp(id, false, nullptr, false)) fArr->edited();
  };
  h.warpMode = [this](const std::string& id, const std::string& m) { if (song::Song* s = fArr->song(); s && s->setWarpMode(id, m)) fArr->edited(); };
  h.warpTool = [this](const std::string& id) { rest::openWarp(*this, id); };
  h.quantize = [this](const std::string& id, double g, double a) { rest::quantizeAudio(*this, id, g, a); };
  h.pitchTool = [this, cmd](const std::string& id) {
    if (fArr->tool == ui::ArrangeScreen::Tool::Pitch) fArr->setTool(ui::ArrangeScreen::Tool::Pointer);
    cmd(id, "cpt.tool");
  };
  h.spectral = [cmd](const std::string& id) { cmd(id, "audio.spectral"); };
  h.slicer = [this](const std::string& id) { rest::openSlicer(*this, id); };
  h.hear = [this](const clipfx::Buf& b) {
    if (!b.frames()) return;
    fArr->engine().previewStop();
    fArr->engine().preview(b.ch.front(), b.ch.back(), b.sr);
  };
  h.snap = [this](double b, bool free) { return fArr->snapBeat(b, free); };
  h.key = [this](int& root, std::string& scale) { root = fArr->pianoRoll()->root; scale = fArr->pianoRoll()->scaleKey(); };
  h.track = [this] { fDevices->showClip(false); };
  h.trackFx = [this](const std::string&) {
    song::Song* s = fArr->song();
    return s && fClipTrack >= 0 ? (int)s->value().get("tracks").at((size_t)fClipTrack).get("fx").size() : 0;
  };
  fFrame->prefs.define("clip.dockState", frame::Json(std::string()));
  h.save = [this](const std::string& json) { fFrame->prefs.set("clip.dockState", frame::Json(json)); };
  auto row = std::make_unique<clipfx::ClipDock>(fClipFx, std::move(h));
  row->setKept(fFrame->prefs.text("clip.dockState"));
  fClipDock = static_cast<clipfx::ClipDock*>(fDevices->setClipRow(std::move(row)));
}

// which clip the dock shows: the one it shows while that stays selected, else the first audio clip of the selection.
// A clip picked anew brings its devices up, as in the old app; the switch stays as the user left it otherwise
void AppCore::syncClipDock() {
  if (!fClipDock) return;
  song::Song* s = fArr->song();
  std::string id;
  int track = -1;
  const song::Clip* clip = nullptr;
  if (s) {
    for (const std::string& q : fArr->selected()) {
      int t = 0, i = 0;
      if (!s->findClip(q, t, i) || s->tracks[(size_t)t].clips[(size_t)i].midi) continue;
      if (clip && q != fClipDock->clipId()) continue;
      id = q; track = t; clip = &s->tracks[(size_t)t].clips[(size_t)i];
    }
  }
  const bool fresh = id != fClipDock->clipId();
  if (!fresh && track == fClipTrack && (!clip || clip->name == fClipShown)) return;
  fClipTrack = track;
  fClipShown = clip ? clip->name : "";
  fDevices->setClip(clip ? (clip->name.empty() ? "Audio clip" : clip->name) : "", clip ? s->tracks[(size_t)track].name : "");
  if (!fresh) return;
  fClipDock->show(id);
  if (clip) fDevices->showClip(true);
}

void AppCore::showDevices(bool on) {
  fDevicesOn = on;
  fDevices->setHidden(!on || fArr->hidden());
  fUi.invalidateAll();
}

void AppCore::showArrangement(bool on) {
  fArr->setHidden(!on);
  if (fArrBottom) fArrBottom->setHidden(!on);
  fDevices->setHidden(!on || !fDevicesOn);
  if (fGalleryRoot) fGalleryRoot->setHidden(on);
  fUi.invalidateAll();
}

bool AppCore::openSong(const std::string& p) {
  std::string low = p;
  for (char& ch : low) ch = (char)std::tolower((unsigned char)ch);
  auto ends = [&](const char* e) { size_t n = std::strlen(e); return low.size() >= n && low.compare(low.size() - n, n, e) == 0; };
  if (!ends(".421") && !ends(".audiolab")) return false;
  showArrangement(true);
  std::string err;
  keepUnsaved();
  if (!fArr->open(p, err)) {
    fUi.notify("This song " + err, 3);
    return false;
  }
  fCtl->hub().appChanged();  // the Push shows the new song's tracks
  return true;
}

namespace {
// the tracks of a new song per start-screen template (frame/panels.cpp builtinTemplates); "" = the plain start song
std::string templateTracks(const std::string& key) {
  auto inst = [](const char* id, const char* name, const char* color, const char* preset) {
    return std::string("{\"id\":\"") + id + "\",\"name\":\"" + name + "\",\"color\":\"" + color +
           "\",\"kind\":\"inst\",\"vol\":0.8,\"inst\":{\"preset\":\"" + preset + "\"},\"fx\":[],\"clips\":[]}";
  };
  auto audio = [](const char* id, const char* name, const char* color, const char* fx = "") {
    std::string f = fx;
    return std::string("{\"id\":\"") + id + "\",\"name\":\"" + name + "\",\"color\":\"" + color +
           "\",\"kind\":\"audio\",\"vol\":0.8,\"fx\":[" + f + "],\"clips\":[]}";
  };
  auto fx = [](const char* id, const char* type) { return std::string("{\"id\":\"") + id + "\",\"type\":\"" + type + "\",\"on\":true,\"p\":{}}"; };
  std::vector<std::string> t;
  if (key == "beat") {
    t = {inst("t1", "Drums", "#f72585", "drums"), inst("t2", "Bass", "#7209b7", "bass"), inst("t3", "Sampler", "#4cc9f0", "sampler")};
  } else if (key == "band") {
    t = {audio("t1", "Vocals", "#f72585"), audio("t2", "Guitar", "#ff9f1c"), audio("t3", "Bass", "#7209b7"),
         audio("t4", "Drums", "#4cc9f0"), audio("t5", "Click", "#8d99ae")};
  } else if (key == "song") {
    t = {inst("t1", "Chords", "#4cc9f0", "keys"), inst("t2", "Melody", "#f72585", "pluck"), audio("t3", "Vocals", "#ff9f1c")};
  } else if (key == "voice") {
    t = {audio("t1", "Voice", "#ff9f1c", (fx("f1", "eq") + "," + fx("f2", "comp") + "," + fx("f3", "deess") + "," + fx("f4", "limit")).c_str())};
  } else if (key == "mix") {
    t = {audio("t1", "Drums bus", "#4cc9f0", fx("f1", "comp").c_str()), audio("t2", "Music bus", "#7209b7"),
         audio("t3", "Vocal bus", "#f72585"), audio("t4", "Master bus", "#8d99ae", (fx("f2", "eq") + "," + fx("f3", "limit")).c_str())};
  } else {
    t = {inst("t1", "Instrument", "#4cc9f0", "keys"), audio("t2", "Audio", "#f72585")};
  }
  std::string o;
  for (auto& x : t) o += (o.empty() ? "" : ",") + x;
  return o;
}
}  // namespace

bool AppCore::newSong(const std::string& key, double bpm) {
  const std::string sections = key == "song"
      ? R"(,"sections":[{"name":"Intro","start":0,"len":16},{"name":"Verse","start":16,"len":32},{"name":"Chorus","start":48,"len":32}])"
      : "";
  const std::string j = "{\"bpm\":" + std::to_string((int)std::lround(bpm)) + ",\"tracks\":[" + templateTracks(key) + "]" + sections + "}";
  fm::Value v;
  std::string err;
  if (!fm::json::read(j, v, err, fm::pf::fileJson())) { fUi.notify("Could not make a new song: " + err, 3); return false; }
  auto s = std::make_unique<song::Song>();
  if (!s->openValue(v, "Untitled")) return false;
  showArrangement(true);
  keepUnsaved();
  if (!fArr->openSong(std::move(s))) return false;
  if (fCtl) fCtl->hub().appChanged();
  return true;
}

std::vector<Menu> AppCore::menus() {
  return {
      {"File",
       {{"Start Screen…", Command::StartScreen, Key::N},
        {"Open…", Command::OpenFile, Key::O},
        {"Save", Command::Save, Key::S},
        {"Save As…", Command::SaveAs, Key::S, true},
        {"Export…", Command::Export, Key::E, true},
        {"Place Audio File…", Command::ImportAudio, Key::I, true},
        {"Time Machine…", Command::TimeMachine},
        {""},
        {"Settings…", Command::Settings, Key::Comma}}},
      {"Edit",
       {{"Undo", Command::Undo, Key::Z}, {"Redo", Command::Redo, Key::Z, true}, {""},
        {"Cut", Command::Cut, Key::X}, {"Copy", Command::Copy, Key::C}, {"Paste", Command::Paste, Key::V},
        {"Duplicate", Command::Duplicate, Key::D}, {"Delete", Command::Delete},
        {"Split at Playhead", Command::SplitAtPlayhead, Key::E}, {"Glue", Command::Glue, Key::J}, {""},
        {"Select All", Command::SelectAll, Key::A}}},
      {"View",
       {{"Show Frame Rate", Command::ToggleHud, Key::H, true},
        {""},
        {"Arrangement", Command::ShowArrangement, Key::Num3},
        {"Next Theme", Command::NextTheme, Key::T, true},
        {"Command Palette…", Command::Palette, Key::K},
        {"Performance…", Command::Performance},
        {"Run Benchmark (B1)", Command::Benchmark},
        {"Run Benchmark with Instruments Trace", Command::BenchmarkTrace},
        {""},
        {"Bigger Interface", Command::ZoomIn, Key::Plus},
        {"Smaller Interface", Command::ZoomOut, Key::Minus},
        {"Actual Size", Command::ZoomReset, Key::Num0},
        {""},
        {"Full Screen", Command::FullScreen, Key::F, true}}},
  };
}

bool AppCore::needsFrame(double now) const { return fUi.needsFrame(now); }

bool AppCore::prepare(int widthPx, int heightPx, float scale, double now) {
  fScale = scale;
  fDrawnAt = now;
  if (fStartup || hudVisible()) fUi.presentNext();  // the HUD shows every frame's numbers
  if (fUi.prepare(widthPx, heightPx, scale, now)) return true;
  plugCovered();
  feedDock();
  return false;
}

void AppCore::draw(SkCanvas* c, int widthPx, int heightPx, float scale, double now, bool full) {
  fScale = scale;
  fDrawnAt = now;
  fViewW = widthPx / scale;
  fViewH = heightPx / scale;
  fUi.draw(c, widthPx, heightPx, scale, now, full);
  plugCovered();
  if (fStartup) {  // the first frame exists: now the app frame may open its windows
    fStartup = false;
    // the app opens on the DAW, never on the widget gallery: an empty song now, the restored project or the
    // start screen's pick replaces it (the gallery stays in View > Widget Gallery for the toolkit tests)
    if (!fArr->song()) newSong("");
    fFrame->showStartup();
    std::error_code ec;
    if (fFrame->crashedLast() && !std::filesystem::is_empty(std::filesystem::u8path(fHost.settingsDir()) / "autosave", ec) && !ec)
      fUi.notify("There is an autosave from before the crash: File > Open the last autosave", 2);
    if (fFiles2) fFiles2->autoImportFromElectron();  // task NUI16: the old app's hand-over, once
  }
  if (hudVisible()) {
    if (now - fHudFpsT > 0.25 || now < fHudFpsT) {  // a number that can be read: 4 a second
      const double iv = fStats.avgInterval(60);
      fHudFps = iv > 0 ? 1000.0 / iv : 0;
      fHudFpsT = now;
    }
    const ui::DrawStats& d = fUi.stats();
    HudInfo hi{fHost.backendName(), fHost.displayHz(), shapeCount(), animating(), scale, widthPx, heightPx};
    hi.dirtyShare = d.dirtyShare;
    hi.dirtyRects = d.dirtyRects;
    hi.views = d.viewsPainted;
    c->save();
    c->scale(scale, scale);
    if (hudSimple()) drawHudSimple(c, fText, fHudFps, hudBox());
    else drawHud(c, fText, fStats, hi, hudBox());
    c->restore();
  }
}

SkRect AppCore::hudBox() const { return hudRect(hudSimple(), fHudPlaced ? &fHudAt : nullptr, fViewW, fViewH); }

bool AppCore::hudPointer(const PointerEvent& e) {
  if (!hudVisible()) { fHudDrag = false; return false; }
  const SkRect r = hudBox();
  if (fHudDrag) {
    if (e.kind == PointerEvent::Move) {
      fHudAt = {e.x - fHudGrab.x(), e.y - fHudGrab.y()};
      fHudPlaced = true;
      const SkRect n = hudBox();
      fHudAt = {n.x(), n.y()};
      fUi.invalidateWin(SkRect::MakeXYWH(0, 0, 1, 1));  // the read-out is drawn over the finished picture: any frame moves it
    } else if (e.kind == PointerEvent::Up) {
      fHudDrag = false;
      if (fHudPlaced) fFrame->prefs.set("performance.hudPos", frame::Json::object().set("x", (double)fHudAt.x()).set("y", (double)fHudAt.y()));
    }
    return true;
  }
  if (e.kind == PointerEvent::Leave || fUi.captured() || fUi.movingLayer() || !r.contains(e.x, e.y)) return false;
  if (e.kind == PointerEvent::Move) {  // nothing under it lights up
    PointerEvent l = e;
    l.kind = PointerEvent::Leave;
    fUi.pointer(l);
    return true;
  }
  if (e.kind != PointerEvent::Down) return true;
  auto style = [this](const char* s) { fFrame->prefs.set("performance.hudStyle", frame::Json(std::string(s))); };
  if (e.button == 1) {
    std::vector<ui::MenuItem> m(4);
    m[0].label = "Only the frame rate"; m[0].check = true; m[0].checked = hudSimple(); m[0].run = [style] { style("simple"); };
    m[1].label = "Everything"; m[1].check = true; m[1].checked = !hudSimple(); m[1].run = [style] { style("full"); };
    m[2].label = "-";
    m[3].label = "Hide"; m[3].run = [this] { fFrame->prefs.set("performance.hud", frame::Json(false)); };
    ui::openMenu(fUi, std::move(m), {r.left() / fUi.zoom(), (r.bottom() + 4) / fUi.zoom()});
  } else if (e.button == 0 && e.clicks == 2) {
    style(hudSimple() ? "full" : "simple");
  } else if (e.button == 0) {
    fHudDrag = true;
    fHudGrab = {e.x - r.x(), e.y - r.y()};
  }
  return true;
}

void AppCore::pointer(const PointerEvent& e) {
  if (!hudPointer(e)) fUi.pointer(e);
  if (e.kind == PointerEvent::Up) syncClipDock();
}
void AppCore::scroll(const ScrollEvent& e) { fUi.scroll(e); }

void AppCore::pinch(const PinchEvent& e) {
  // trackpad pinch: the same path as Ctrl + wheel, to whatever is under the pointer (the shape test zooms)
  ScrollEvent s;
  s.x = e.x;
  s.y = e.y;
  s.dy = -std::log(std::max(0.01f, e.scale)) / 0.01f;
  s.mods = kCtrl;
  s.pinch = true;
  s.precise = true;
  fUi.scroll(s);
}

void AppCore::key(const KeyEvent& e) {
  const bool used = fUi.key(e);
  if (e.down) syncClipDock();
  if (used) return;
  if (!e.down || !(e.mods & kPrimary)) {
    if (e.down && e.key == Key::F11) command(Command::FullScreen);
    return;
  }
  // menu shortcuts also work without a menu bar (headless tests, full screen on Windows, the browser build)
  for (const Menu& m : menus())
    for (const MenuItem& it : m.items)
      if (it.key == e.key && it.cmd != Command::None && it.shiftShortcut == bool(e.mods & kShift)) {
        command(it.cmd);
        return;
      }
  // the toolkit test screens: only in test builds (Ilja 21 Dec), keys kept for the gallery/web checks
  const bool sh = e.mods & kShift;
  if (e.key == Key::Num1 && !sh) { command(Command::ShowGallery); return; }
  if (e.key == Key::Num2 && !sh) { command(Command::ShowShapes); return; }
  if (e.key == Key::P && !sh && fGalleryRoot) { command(Command::ToggleAnimation); return; }
  if (e.key == Key::Plus && sh) { command(Command::MoreShapes); return; }
  if (e.key == Key::Minus && sh) { command(Command::FewerShapes); return; }
  if (e.key == Key::Q) command(Command::Quit);
}

void AppCore::text(const TextEvent& e) { fUi.text(e); }

void AppCore::filesDropped(const std::vector<std::string>& paths, float x, float y) {
  fFiles = paths;
  for (const std::string& p : paths)
    if (openSong(p)) { fFrame->session.project = p; fFrame->session.addRecent(p); return; }
  if (!fArr->hidden() && fArr->song()) {  // stage 16: audio files dropped on the arrangement go in at the playhead
    int n = 0;
    std::string err;
    // task NGP2: on the track row and the snapped beat under the pointer (the Capture drop's spot), else at the playhead
    midiwin::Hub::DropSpot d;
    if (midiwin::hub().dropAt) d = midiwin::hub().dropAt(SkPoint::Make(x / fUi.zoom(), y / fUi.zoom()));  // window points, as pointer events
    double at = d.ok ? d.beat : fArr->cursor();
    for (const std::string& p : paths) {
      bool ok = d.ok ? fFiles2->placeAudioAt(p, d.track, at, err) : fFiles2->placeAudio(p, err);
      if (!ok) continue;
      ++n;
      if (d.ok && fArr->song()) {  // the next file of the same drop goes after this one, on the same track
        song::Song* S = fArr->song();
        if (fArr->selTrack >= 0 && fArr->selTrack < (int)S->tracks.size()) {
          d.track = fArr->selTrack;
          double next = at;
          for (auto& c : S->tracks[d.track].clips) if (std::fabs(c.start - at) < 1e-9) next = std::max(next, c.start + c.len);
          at = next;
        }
      }
    }
    if (n) { fUi.notify("Placed " + std::to_string(n) + " audio file" + (n == 1 ? "" : "s"), 1); return; }
  }
  if (!paths.empty()) fFrame->session.addRecent(paths[0]);
  std::string s = "Dropped " + std::to_string(paths.size()) + " file(s): ";
  for (size_t i = 0; i < paths.size() && i < 3; ++i) s += (i ? ", " : "") + paths[i];
  if (fG.files) fG.files->setText(s);
  fUi.notify(s, 1);
}

void AppCore::command(Command c) {
  auto edit = [this](Key k) { fUi.key({true, false, k, kPrimary}); };  // the focused field does the edit
  // a focused field other than the arrangement takes Undo / Redo itself
  auto editField = [this](Key k, uint32_t mods) {
    ui::View* f = fUi.focused();
    if (!f || f == fArr || fArr->hidden()) return false;
    return fUi.key({true, false, k, kPrimary | mods});
  };
  switch (c) {
    case Command::OpenFile: fFrame->cmds.run("file.open"); break;
    case Command::Settings: fFrame->cmds.run("app.settings"); break;
    case Command::Palette: fFrame->cmds.run("app.palette"); break;
    case Command::StartScreen: fFrame->cmds.run("file.start"); break;
    case Command::TimeMachine: fFrame->cmds.run("project.timeMachine"); break;
    case Command::Performance: fFrame->cmds.run("view.performance"); break;
    case Command::Benchmark: fFrame->cmds.run("help.benchmark"); break;
    case Command::BenchmarkTrace: fFrame->cmds.run("help.benchmarkTrace"); break;
    case Command::CheckUpdates: fFrame->cmds.run("help.checkUpdates"); break;
    case Command::About: fFrame->cmds.run("app.about"); break;
    case Command::Cut: edit(Key::X); break;
    case Command::Copy: edit(Key::C); break;
    case Command::Paste: edit(Key::V); break;
    case Command::SelectAll: edit(Key::A); break;
    case Command::ToggleHud: fFrame->cmds.run("view.hud"); break;
    case Command::ToggleAnimation:
      if (!fG.shapes) break;
      fG.shapes->playing = !fG.shapes->playing;
      fG.shapes->start();
      break;
    case Command::ShowGallery: if (!fGalleryRoot) break; showArrangement(false); fG.tabs->select(0); break;
    case Command::ShowShapes: if (!fGalleryRoot) break; showArrangement(false); fG.tabs->select(3); fG.shapes->start(); break;
    case Command::ShowArrangement: showArrangement(true); break;
    // arrangement edits (stage 7); a focused text field keeps its own undo / clipboard keys
    case Command::Undo: if (!editField(Key::Z, 0)) fArr->undo(); break;
    case Command::Redo: if (!editField(Key::Z, kShift)) fArr->redo(); break;
    case Command::Save:  // a new song has no file yet: Save asks where, like Save As
      if (fArr->song() && fArr->song()->path.empty()) fFrame->cmds.run("file.saveAs");
      else fArr->save();
      break;
    case Command::SaveAs: fFrame->cmds.run("file.saveAs"); break;
    case Command::Export: fFrame->cmds.run("file.export"); break;
    case Command::ImportAudio: fFrame->cmds.run("arr.placeAudio"); break;
    case Command::Duplicate: fArr->duplicateSelection(); break;
    case Command::Delete: fArr->deleteSelection(); break;
    case Command::SplitAtPlayhead: fArr->splitAtPlayhead(); break;
    case Command::Glue: fArr->glueSelection(); break;
    case Command::NextTheme: fFrame->cmds.run("view.themeNext"); break;
    case Command::ZoomIn: fFrame->cmds.run("view.zoomIn"); break;
    case Command::ZoomOut: fFrame->cmds.run("view.zoomOut"); break;
    case Command::ZoomReset: fFrame->cmds.run("view.zoomReset"); break;
    case Command::MoreShapes: if (!fG.shapes) break; fG.shapes->scene().setCount(std::min(shapeCount() + 1000, 50000)); fG.shapes->invalidate(); break;
    case Command::FewerShapes: if (!fG.shapes) break; fG.shapes->scene().setCount(std::max(shapeCount() - 1000, 0)); fG.shapes->invalidate(); break;
    case Command::FullScreen: fHost.toggleFullScreen(); break;
    case Command::Minimize: fHost.minimize(); break;
    case Command::Quit: fFrame->cmds.run("app.quit"); break;
    default: break;
  }
}

}  // namespace fn
