// Fortuan Native: the Settings rows and the parts of the app they are about (task WLP, 22 Dec 2026). Every row of
// frame/settings_schema.cpp must be read somewhere: tests/settings_test.cpp looks for its id in the source.
// Nothing here owns a timer: rows are applied when they change (docs/perf/cpu-rules.md). Autosave, the Time Machine's own
// snapshots and what comes back at the next start: core/song_keep.cpp.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>

#include "arrange/frame_bars.h"
#include "core/app_core.h"
#include "core/ui/materials.h"
#include "core/ui/anim.h"
#include "files/files.h"
#include "json.h"
#include "mixer/mixer.h"
#include "sha256.h"

namespace fn {
namespace fs = std::filesystem;
namespace {

double wall() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }

uint32_t modsOf(const std::string& s) {
  if (s == "ctrl") return kCtrl;
  if (s == "alt") return kAlt;
  if (s == "shift") return kShift;
  if (s == "ctrl+shift") return kCtrl | kShift;
  if (s == "alt+shift") return kAlt | kShift;
  return 0;
}

fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }

std::string clockNow() {
  const std::time_t t = std::time(nullptr);
  char b[16];
  std::strftime(b, sizeof b, "%H:%M", std::localtime(&t));
  return b;
}
std::string safeName(std::string s) {
  for (char& c : s) if (std::string("/\\:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32) c = '-';
  return s.empty() ? "Song" : s;
}

// keeps the newest `keep` files of `dir` whose name starts with `stem`
void pruneFiles(const fs::path& dir, const std::string& stem, int keep) {
  std::error_code ec;
  std::vector<fs::path> all;
  for (auto& e : fs::directory_iterator(dir, ec))
    if (str(e.path().filename()).rfind(stem, 0) == 0) all.push_back(e.path());
  std::sort(all.begin(), all.end());  // the date is in the name: oldest first
  for (size_t i = 0; i + (size_t)keep < all.size(); ++i) fs::remove(all[i], ec);
}

// the song file goes into "song backups" beside it before a save writes over it
void backup(const std::string& path, int keep, const std::string& appDir) {
  std::error_code ec;
  const fs::path p = u8(path);
  if (keep <= 0 || !fs::exists(p, ec)) return;
  const fs::path dir = appDir.empty() ? p.parent_path() / "song backups" : u8(appDir);
  fs::create_directories(dir, ec);
  const std::time_t t = std::time(nullptr);
  char d[32];
  std::strftime(d, sizeof d, "%Y-%m-%d %H.%M.%S", std::localtime(&t));
  const std::string stem = str(p.stem()) + " backup ";
  fs::copy_file(p, dir / u8(stem + d + str(p.extension())), fs::copy_options::overwrite_existing, ec);
  pruneFiles(dir, stem, keep);
}

}  // namespace

// the app's own place for a song's backups: one folder per song file
std::string AppCore::backupFolder(const std::string& path) const {
  return str(u8(fHost.settingsDir()) / "song backups" / u8(str(u8(path).stem()) + " " + fm::Sha256::hex(path).substr(0, 8)));
}

void AppCore::sendListen() {
  auto& p = fFrame->prefs;
  auto b = [](bool v) { return v ? "true" : "false"; };
  std::string l = "{\"cmd\":\"listen\",\"mode\":\"" + fListenMode + "\",\"mono\":" + b(p.flag("audio.monoCheck")) + ",\"swap\":" + b(p.flag("audio.swapLR")) + ",\"dim\":" + b(fDim);
  if (p.flag("audio.limiter")) l += ",\"ceil\":-0.3";
  fArr->engine().send(l + "}", nullptr);
}

void AppCore::openAudioDevice(bool say) {
  auto& p = fFrame->prefs;
  fArr->engine().setOutput(p.text("audio.output"), std::atof(p.text("audio.sampleRate").c_str()), std::atoi(p.text("audio.buffer").c_str()),
                           [this, say](bool ok, std::string) {
    if (!ok) fUi.notify("The chosen output is not connected or did not open: Fortuan plays on the system's default output", 2);
    else if (say) fUi.notify("Audio output changed", 1);
  });
}

// how often meters, pictures and frames are drawn: the rows of Settings > Performance together
void AppCore::applyRates() {
  auto& p = fFrame->prefs;
  const bool light = p.flag("performance.lightest"), back = fInBack && p.flag("performance.backgroundRest");
  const double r = p.number("performance.meterRate");
  const double cap = back ? 8 : light ? 15 : 60;
  ui::MeterView::rate = std::min(cap, r > 0 ? std::clamp(r, 10.0, 60.0) : 30.0);
  ui::HistoryView::fps = back ? 8 : light ? 20 : 60;
  fFrameLimit = std::atof(p.text("performance.frameLimit").c_str());  // "display" = 0
  if (light && (fFrameLimit <= 0 || fFrameLimit > 60)) fFrameLimit = 60;
  ui::LightEngine::power = light ? 0.f : 0.8f;
  ui::texturesOn = !light;
  ui::Tween::instant = light || p.flag("look.reduceMotion");
}

void AppCore::wireSettings() {
  auto& p = fFrame->prefs;
  ui::MixerPanel* mx = fArr->mixer();

  // the Mixer's Throw button: its level and whether it writes automation (right-click the button)
  p.define("window.mixerThrow", frame::Json::object());
  if (const frame::Json t = p.get("window.mixerThrow"); t.type == frame::Json::Obj) {
    fArr->throwLevel = std::clamp(t.getNum("level", 0.8), 0.05, 1.0);
    fArr->throwWrite = t.getNum("write", 1) > 0;
  }
  fArr->onThrowOpts = [this] { fFrame->prefs.set("window.mixerThrow", frame::Json::object().set("level", fArr->throwLevel).set("write", fArr->throwWrite ? 1.0 : 0.0)); };

  // ---- Mixer: the rows and the Mixer's own ⚙ menu are two views of the same options
  auto toMixer = [this, mx] {
    auto& p = fFrame->prefs;
    ui::MixerOpts& o = mx->opts;
    o.fx = p.flag("mixer.showFx");
    o.sends = p.flag("mixer.showSends");
    o.out = p.flag("mixer.showOut");
    const int k = std::atoi(p.text("mixer.picture").c_str());
    o.picture = k > 0;
    if (k > 0) o.pic = k - 1;
    o.pan = p.flag("mixer.showPan");
    o.buttons = p.flag("mixer.showButtons");
    o.scale = p.flag("mixer.showScale");
    o.number = p.flag("mixer.channelNumber");
    o.loudness = p.flag("mixer.masterLoudness");
    o.peak = p.flag("mixer.showPeak");
    o.value = p.flag("mixer.showValue");
    o.groupBand = p.flag("mixer.groupBand");
    const std::string pk = p.text("mixer.panControl");
    o.panKind = pk == "auto" ? 0 : pk == "half" ? 2 : pk == "full" ? 3 : 1;
    o.faderH = (float)p.number("mixer.faderPx");
    o.pinMaster = p.flag("mixer.pinMaster");
    o.sendsOnOpen = p.flag("mixer.sendsOnOpen");
    o.clipFlash = p.flag("mixer.clipFlash");
    o.truePeak = p.flag("mixer.masterTruePeak");
    o.target = p.flag("mixer.masterTarget");
    o.stereo = p.flag("mixer.masterCorrelation");
    if (const std::string lt = p.get("loud.target").str(); !lt.empty()) o.loudTarget = lt;  // one target for the whole app
    o.cables = p.flag("mixer.cables");
    if (frame::Json k = p.get("window.mixerCables"); k.type == frame::Json::Obj) {
      o.cableHide = (int)k.getNum("hide");
      o.cableSel = k.getNum("sel") > 0;
      o.cableCurved = k.getNum("curved") > 0;
      o.cableH = (float)k.getNum("h");
    }
    o.meters = p.flag("mixer.levelWells");
    o.compact = p.flag("mixer.compact");
    o.stripW = (float)p.number("mixer.stripPx");
    o.masterW = (float)p.number("mixer.masterPx");
    o.fader = std::atoi(p.text("mixer.fader").c_str());
    o.sendPre = p.text("mixer.sendMode") == "pre";
    const std::string f = p.text("mixer.meterBallistics");
    ui::MeterView::fall = f == "slow" ? 0.7f : f == "normal" ? 2.f : 0.f;
    ui::MeterView::holdPeaks = p.flag("mixer.peakHold");
  };
  toMixer();
  // task MFL: the floating Mixer opens where it was left (outside "mixer." so the rows' observer ignores it)
  {
    frame::Json pl = p.get("window.mixer");
    if (pl.type == frame::Json::Obj)
      mx->setPlace((float)pl.getNum("x", 10), (float)pl.getNum("y", 86), (float)pl.getNum("w", 0), (float)pl.getNum("h", 420));
  }
  mx->onPlace = [this](float x, float y, float w, float h) {
    frame::Json o = frame::Json::object();
    o.set("x", frame::Json((double)std::round(x))).set("y", frame::Json((double)std::round(y)));
    o.set("w", frame::Json((double)std::round(w))).set("h", frame::Json((double)std::round(h)));
    fFrame->prefs.set("window.mixer", o);
  };
  auto busy = std::make_shared<bool>(false);
  mx->onOpts = [this, busy](const ui::MixerOpts& o) {
    if (*busy) return;
    *busy = true;
    auto& p = fFrame->prefs;
    p.set("mixer.showFx", frame::Json(o.fx));
    p.set("mixer.showSends", frame::Json(o.sends));
    p.set("mixer.showOut", frame::Json(o.out));
    p.set("mixer.picture", frame::Json(std::to_string(o.picture ? o.pic + 1 : 0)));
    p.set("mixer.fader", frame::Json(std::to_string(o.fader)));
    p.set("mixer.showPeak", frame::Json(o.peak));
    p.set("mixer.showValue", frame::Json(o.value));
    if (p.get("loud.target").str() != o.loudTarget) p.set("loud.target", frame::Json(o.loudTarget));
    p.set("mixer.cables", frame::Json(o.cables));
    frame::Json k = frame::Json::object();
    k.set("hide", frame::Json(o.cableHide)).set("sel", frame::Json(o.cableSel ? 1 : 0)).set("curved", frame::Json(o.cableCurved ? 1 : 0)).set("h", frame::Json((double)o.cableH));
    p.set("window.mixerCables", k);
    p.set("mixer.levelWells", frame::Json(o.meters));
    p.set("mixer.compact", frame::Json(o.compact));
    p.set("mixer.stripPx", frame::Json((double)o.stripW));
    *busy = false;
  };
  p.observe([this, &p, mx, toMixer, busy](const std::string& id) {
    if (id == "look.theme" && fFrame->prefs.flag("look.recolourTracks") && fUi.theme().lk && fArr->song()) fFrame->cmds.run("track.lookColors");
    if (id == "loud.target") fArr->loud.setTarget(p.text("loud.target"));  // the loudness window and the Mixer share it
    if (*busy || (id.rfind("mixer.", 0) != 0 && id != "loud.target")) return;
    toMixer();
    *busy = true;
    mx->optsChanged();
    *busy = false;
    fUi.invalidateAll();
  });

  // ---- Arrange > Zoom and scroll
  auto wheel = [this] {
    auto& p = fFrame->prefs;
    ui::ArrangeScreen::WheelKeys w;
    w.zoom = modsOf(p.text("arrange.zoomKey"));
    w.height = modsOf(p.text("arrange.heightKey"));
    w.side = modsOf(p.text("arrange.sideKey"));
    w.speed = p.number("arrange.zoomSpeed") / 100;
    w.invert = p.flag("arrange.zoomInvert");
    w.pinch = p.flag("arrange.pinch");
    fArr->wheel = w;
  };
  wheel();

  // ---- the outputs and inputs of this computer, as drop-downs
  frame::settingChoices()["audio.output"] = {"|System default"};
  frame::settingChoices()["audio.input"] = {"|System default"};
  fArr->engine().send("{\"cmd\":\"devices\"}", [](const std::string& a) {
    bool ok = false;
    frame::Json j = frame::Json::parse(a, &ok);
    const frame::Json* d = ok ? j.find("devices") : nullptr;
    if (!d) return;
    std::vector<std::string> out = {"|System default"}, in = out;
    for (auto& x : d->a) {
      const std::string uid = x.get("uid"), name = x.get("name", uid);
      if (uid.empty() || uid.find('|') != std::string::npos) continue;
      if (x.getNum("outChannels") > 0) out.push_back(uid + "|" + name);
      if (x.getNum("inChannels") > 0) in.push_back(uid + "|" + name);
    }
    frame::settingChoices()["audio.output"] = out;
    frame::settingChoices()["audio.input"] = in;
  });
  openAudioDevice(false);
  sendListen();
  applyRates();
  fUi.tipsOn = p.flag("general.tooltips");
  fFrame->timeMachine.setKeep((int)p.number("project.timeMachineKeep"));
  p.observe([this, wheel](const std::string& id) {
    auto& p = fFrame->prefs;
    if (id == "audio.output" || id == "audio.sampleRate" || id == "audio.buffer") openAudioDevice(true);
    else if (id == "audio.swapLR" || id == "audio.monoCheck" || id == "audio.limiter") sendListen();
    else if (id.rfind("performance.", 0) == 0 || id == "look.reduceMotion") { applyRates(); fUi.invalidateAll(); }
    else if (id.rfind("arrange.", 0) == 0) wheel();
    else if (id == "general.tooltips") fUi.tipsOn = p.flag(id);
    else if (id == "project.timeMachineKeep") fFrame->timeMachine.setKeep((int)p.number(id));
  });

  // ---- commands of the logo's, Record's and the bars' menus (arrange/bar_menus.cpp)
  auto C = [this](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = group; d.keywords = kw; d.run = std::move(run);
    fFrame->cmds.add(std::move(d));
  };
  C("transport.panic", "Stop all sound (panic)", "Transport", "silence hush notes hang", [this] {
    if (fArr->playing()) fArr->stop();
    fArr->engine().previewStop();
    fArr->engine().hush();
  });
  C("audio.restart", "Restart audio engine", "Transport", "sound card reopen", [this] {
    const bool was = fArr->playing();
    const double at = was ? fArr->engine().beat(fUi.now()) : fArr->cursor();
    if (was) fArr->stop();
    fArr->engine().hush();
    fArr->locate(at);
    openAudioDevice(false);
    fArr->soundChanged(true);
    if (was) fArr->togglePlay();
    fUi.notify("Audio engine restarted", 1);
  });
  auto page = [this](const char* tab) {
    frame::openSettings(fUi, fFrame->prefs, [this](const std::string& id) { fFrame->cmds.run(id); }, tab);
  };
  C("settings.export", "Export settings…", "File", "format stems loudness", [page] { page("export"); });
  C("settings.audio", "Interface and DAC…", "File", "audio settings sound card output buffer", [page] { page("audio"); });
  C("rec.computerSong", "Song plays while recording computer audio", "Transport", "record computer audio song", [this] {
    auto& p = fFrame->prefs;
    p.set("rec.computer.song", frame::Json(!p.flag("rec.computer.song")));
  });
  if (auto* d = const_cast<frame::CommandDef*>(fFrame->cmds.find("rec.computerSong"))) d->checked = [this] { return fFrame->prefs.flag("rec.computer.song"); };
  fArr->setFlash(p.text("transport.flash"));
  fArr->applyControls();
  p.observe([this](const std::string& id) {
    if (id.rfind("ui.hide.", 0) == 0 || id.rfind("ui.name.", 0) == 0) fArr->applyControls();
  });

  // ---- Project: backups at each save, snapshots, autosave
  // (the hooks belong to every Song: they are cleared with the app)
  frame::settingNotes()["project.save"] = [this]() -> std::string {
    const song::Song* s = fArr->song();
    if (!s) return "No song is open";
    return "“" + s->name + "”  ·  " + (s->path.empty() ? "not saved to a file yet" : s->path) + (s->dirty() ? "  ·  unsaved changes" : "  ·  saved");
  };
  song::Song::beforeSave = [this](const std::string& path) {
    backup(path, (int)fFrame->prefs.number("project.backups"), fFrame->prefs.flag("project.backupsInApp") ? backupFolder(path) : "");
  };
  song::Song::afterSave = [this](const song::Song& s) {
    dropKept(s);  // the song's own file is newer now
    if (fFrame->prefs.flag("project.pngNext"))
      for (auto& [n, png] : files::songPreviews(s, fHost.fontMgr()))
        if (n == "preview/wide.png") frame::writeFileAtomic(str(u8(s.path).replace_extension(".png")), png);
    if (!fArr->song() || &s != fArr->song() || !fFrame->prefs.flag("project.timeMachine")) return;
    if (!fVersionsOf.empty() && fVersionsOf != s.path && !fHadFile) fFrame->timeMachine.moveSong(fVersionsOf, s.path);  // its first file
    keepVersion("save", "");
  };
  // a kept version = the song's file on the first line, then the song as text (its recordings stay in the file)
  fFrame->snapshotProject = [this]() -> std::string {
    const song::Song* s = fArr->song();
    return s ? s->path + "\n" + fm::json::toText(s->value()) : std::string();
  };
  fFrame->restoreProject = [this](const std::string& data, const std::string& label) {
    const size_t nl = data.find('\n');
    fm::Value v;
    std::string err;
    if (nl == std::string::npos || !fm::json::read(std::string_view(data).substr(nl + 1), v, err)) { fUi.notify("This version could not be read", 3); return; }
    const std::string path = data.substr(0, nl);
    if (!fArr->song()) return;
    if (path != fArr->song()->path) {  // a version of another song: that song first
      if (fArr->song()->dirty()) { fUi.notify("Save this song first: the version belongs to another song", 2); return; }
      std::error_code ec;
      if (path.empty() || !fs::exists(u8(path), ec)) { fUi.notify("The song this version belongs to is not there any more", 2); return; }
      if (!openSong(path)) return;
      fFrame->session.project = path;
    }
    fArr->song()->restore(v, "Back to: " + label);
    fArr->edited(true);
    fUi.notify("Back to “" + label + "” (Undo returns)", 1);
  };
  fFrame->keepVersion = [this] {
    return keepVersion("manual", "Snapshot " + clockNow());
  };
  fFrame->timeMachineFor = [this] {
    frame::TimeMachineHooks h;
    song::Song* s = fArr->song();
    if (!s) return h;
    h.song = versionsKey();
    h.name = s->name;
    h.pending = [this] { song::Song* s = fArr->song(); return s && s->dirty() && fSnapSeq != s->store().seq(); };
    h.snapNow = [this] { if (fFrame->keepVersion()) fUi.notify("Snapshot saved", 1); };
    h.restore = [this](const frame::Snapshot& v, const std::string& d) { goBack(v, d); };
    h.copy = [this](const frame::Snapshot& v, const std::string& d) { openVersion(v, d); };
    return h;
  };
  wireKeep();
}

// another song is on screen; `back` = a tab that was open already
void AppCore::songOpened(bool back) {
  const song::Song* s = fArr->song();
  fVersionsOf = back ? versionsKey() : "";
  fHadFile = back && s && !s->path.empty();
  fSnapT = fVersionDue = -1;
  fSnapSeq = fSeenSeq = ~0ull;
  if (back) return;
  if (fFrame->prefs.flag("project.timeMachine")) keepVersion("open", "");
}

std::string AppCore::versionsKey() const {
  const song::Song* s = fArr->song();
  return !s ? "" : s->path.empty() ? "unsaved: " + s->name : s->path;
}

// one more version of the open song (nothing new when it did not change since the last one)
bool AppCore::keepVersion(const std::string& kind, const std::string& label) {
  song::Song* s = fArr->song();
  if (!s || s->empty()) return false;
  frame::Snapshot v;
  v.kind = kind;
  v.label = label;
  v.song = fVersionsOf = versionsKey();
  fHadFile = !s->path.empty();
  v.name = s->name;
  v.tracks = (int)s->tracks.size();
  v.bpm = s->bpm;
  for (auto& t : s->tracks)
    for (auto& c : t.clips) { ++v.clips; v.notes += (int)c.notes.size(); }
  fFrame->timeMachine.add(v, fFrame->snapshotProject(), wall());
  fSnapT = -1;
  fSnapSeq = s->store().seq();
  return true;
}

// a version some seconds after the last change, or 45 s into a long run of changes (the web app's rule); never while it
// plays or records: writing a big song takes a moment
void AppCore::versionTick() {
  fVersionDue = -1;
  song::Song* s = fArr->song();
  if (fTabBusy || !s || s->empty() || !s->dirty() || !fFrame->prefs.flag("project.timeMachine")) return;
  const double t = fUi.now();
  const uint64_t seq = s->store().seq();
  if (seq == fSnapSeq) { fSnapT = -1; return; }
  if (seq != fSeenSeq) {
    fSeenSeq = seq;
    fSeenT = t;
    if (fSnapT < 0) fSnapT = t;
  }
  if (!fArr->playing() && !fFiles2->recording() && (t - fSeenT >= 5 || t - fSnapT >= 45)) keepVersion("auto", "");
  else fVersionDue = t + 5;
}

void AppCore::versionLeave() {
  song::Song* s = fArr->song();
  if (s && s->dirty() && s->store().seq() != fSnapSeq && !fArr->playing() && !fFiles2->recording() && fFrame->prefs.flag("project.timeMachine")) keepVersion("auto", "");
}

// back to a version: the present is kept first, the version becomes the one the song is at, and the next change forks
void AppCore::goBack(const frame::Snapshot& v, const std::string& data) {
  song::Song* s = fArr->song();
  const size_t nl = data.find('\n');
  fm::Value w;
  std::string err;
  if (!s || nl == std::string::npos || !fm::json::read(std::string_view(data).substr(nl + 1), w, err)) { fUi.notify("This version could not be read", 3); return; }
  keepVersion("before", "Before going back");
  s->restore(w, "Back to: " + (v.label.empty() ? std::string("an earlier version") : v.label));
  fArr->edited(true);
  fFrame->timeMachine.setHead(v.id);
  fSnapSeq = fSeenSeq = s->store().seq();
  const std::time_t t = (std::time_t)v.time;
  char b[32];
  std::strftime(b, sizeof b, "%a %H:%M", std::localtime(&t));
  fUi.notify("Went back to " + std::string(b) + ". Your newer work is still in the Time Machine", 1);
}

// a version as a song file of its own, beside the song (in the settings folder while the song has no file), then opened
void AppCore::openVersion(const frame::Snapshot& v, const std::string& data) {
  song::Song* s = fArr->song();
  const size_t nl = data.find('\n');
  fm::Value w;
  std::string err;
  if (!s || nl == std::string::npos || !fm::json::read(std::string_view(data).substr(nl + 1), w, err)) { fUi.notify("This version could not be read", 3); return; }
  const std::time_t t = (std::time_t)v.time;
  char b[32];
  std::strftime(b, sizeof b, " %d %b %H.%M", std::localtime(&t));
  std::error_code ec;
  fs::path dir = s->path.empty() ? u8(fHost.settingsDir()) / "versions" : u8(s->path).parent_path();
  fs::create_directories(dir, ec);
  const std::string stem = safeName(v.name.empty() ? s->name : v.name) + b;
  fs::path to = dir / u8(stem + ".421");
  for (int n = 2; fs::exists(to, ec); ++n) to = dir / u8(stem + " " + std::to_string(n) + ".421");
  if (!s->saveCopyOf(w, str(to), err)) { fUi.notify("The version could not be written: " + err, 3); return; }
  if (openSong(str(to))) {
    fFrame->session.project = str(to);
    fUi.notify("Opened that version as a song of its own: " + str(to.filename()), 1);
  }
}

}  // namespace fn
