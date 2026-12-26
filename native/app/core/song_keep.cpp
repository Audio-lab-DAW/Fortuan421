// Fortuan Native: unsaved work is never lost (Ilja, 14 and 26 Dec 2026).
//  - before the app closes, a song closes or another one opens, its unsaved changes go into a file in the settings folder
//    ("autosave"), with its name, its own file and the view beside it. Only then comes the question (save_ask.cpp);
//  - a crash, a log-off, an update: the next start brings every song back as it was, a never-saved one too;
//  - File > Unsaved songs: what was closed without saving, for 30 days, then it goes to the Trash.
// Each open song has its own file there (Song::keepId), so two songs called "Untitled" never write over each other.
// Nothing here owns a timer: it runs on edits, when the app goes to the back and on the way out (docs/perf/cpu-rules.md).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <set>

#include "core/app_core.h"
#include "core/ui/notice_heard.h"
#include "devices/dock.h"

#include <atomic>
#include <thread>
#include "json.h"

namespace fn {
namespace fs = std::filesystem;
using frame::Json;
namespace {
constexpr int kKeepDays = 30;  // an unsaved song that is in no tab stays this long

double wall() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }
fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }

std::string safeName(std::string s) {
  for (char& c : s) if (std::string("/\\:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32) c = '-';
  return s.empty() ? "Song" : s;
}

struct Kept { fs::path file; std::string name, path, info; std::time_t when = 0; };  // when: closed, else last written

std::time_t writtenAt(const fs::path& f) {
  std::error_code ec;
  const auto t = fs::last_write_time(f, ec);
  if (ec) return 0;
  return std::time(nullptr) - (std::time_t)std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - t).count();
}

Kept readKept(const fs::path& f) {
  Kept k;
  k.file = f;
  k.when = writtenAt(f);
  std::string t;
  bool ok = false;
  fs::path side = f;
  side.replace_extension(".json");
  if (frame::readFile(str(side), &t)) {
    Json j = Json::parse(t, &ok);
    if (ok) { k.name = j.get("name"); k.path = j.get("path"); k.info = j.get("info"); k.when = std::max(k.when, (std::time_t)j.getNum("closed")); }
  }
  if (k.name.empty()) k.name = str(f.stem());
  return k;
}

void removeKept(fs::path f) {
  std::error_code ec;
  fs::remove(f, ec);
  f.replace_extension(".json");
  fs::remove(f, ec);
}

std::vector<Kept> listKept(const fs::path& dir) {  // the last one closed first
  std::vector<Kept> v;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(dir, ec))
    if (e.path().extension() == ".421") v.push_back(readKept(e.path()));
  std::sort(v.begin(), v.end(), [](const Kept& a, const Kept& b) { return a.when > b.when; });
  return v;
}

std::string whenText(std::time_t t) {
  char b[40];
  std::strftime(b, sizeof b, "%d %b, %H:%M", std::localtime(&t));
  return b;
}
}  // namespace

std::string AppCore::giveKeepId(song::Song& s) {
  static long long last = 0;  // two songs in the same millisecond
  std::error_code ec;
  const fs::path dir = u8(fHost.settingsDir()) / "autosave";
  while (s.keepId.empty()) {
    last = std::max(last + 1, (long long)(wall() * 1000));
    char id[24];
    std::snprintf(id, sizeof id, " ~%llx", last);
    if (!fs::exists(dir / u8(safeName(s.name) + id + ".421"), ec)) s.keepId = safeName(s.name) + id;
  }
  return s.keepId;
}

bool AppCore::keepSong(song::Song& song) {
  song::Song* s = &song;
  if (s == fArr->song()) settlePlugs();
  if (s->empty() || !s->dirty()) return true;
  std::error_code ec;
  const fs::path dir = u8(fHost.settingsDir()) / "autosave";
  fs::create_directories(dir, ec);
  const uint64_t seq = s->keepMark();
  if (giveKeepId(*s); s->keepSeq == seq && fs::exists(dir / u8(s->keepId + ".421"), ec)) {
    noteSession();
    return true;
  }
  std::string err;
  const fs::path file = dir / u8(s->keepId + ".421");
  if (!s->saveCopy(str(file), err)) {
    fUi.notify("Your unsaved work could not be kept: " + err + ". Save the song yourself first (Ctrl or Cmd + S).", ui::kMustSee);
    return false;
  }
  Json j = Json::object();
  j.set("name", s->name);
  j.set("path", s->path);
  int clips = 0;
  for (auto& t : s->tracks) clips += (int)t.clips.size();
  char info[80];
  std::snprintf(info, sizeof info, "%.0f BPM, %d track%s, %d clip%s", s->bpm, (int)s->tracks.size(), s->tracks.size() == 1 ? "" : "s", clips, clips == 1 ? "" : "s");
  j.set("info", std::string(info));
  fs::path side = file;
  side.replace_extension(".json");
  frame::writeFileAtomic(str(side), j.dump(true));
  s->keepSeq = seq;
  fSessionLive = true;
  sweepKept();
  noteSession();
  return true;
}

void AppCore::noteSession() {
  song::Song* s = fArr->song();
  if (!s || !fSessionLive || fTabBusy || fReading) return;  // (while the last session is being read, its own list stays)
  noteTab();
  frame::Session& S = fFrame->session;
  const bool gone = !fTabs.empty() && !fNoSong && fTabs[fTab].gone;
  S.project = s->path;
  S.playhead = fArr->cursor();
  S.zoom = fArr->view().ppb;
  S.scroll = fArr->view().x0;
  S.extra.set("scrollY", Json((double)fArr->view().y0));
  S.extra.set("track", Json((double)fArr->selTrack));
  S.extra.set("kept", Json(s->dirty() && !gone ? s->keepId : std::string()));
  Json tabs = Json::array();
  int shown = 0;
  for (auto& t : fTabs) {
    if (t.gone && t.path.empty()) continue;
    if (&t == &fTabs[fTab]) shown = (int)tabs.a.size();
    Json j = Json::object();
    j.set("name", t.name).set("path", t.path).set("kept", t.gone ? std::string() : t.kept).set("look", t.look);
    j.set("x0", t.view.x0).set("ppb", t.view.ppb).set("y0", (double)t.view.y0).set("at", t.cursor).set("track", t.track);
    tabs.push(std::move(j));
  }
  S.extra.set("tabs", std::move(tabs));
  S.extra.set("tab", Json(shown));
  S.extra.set("noSong", Json(fNoSong));
  fFrame->saveSession();
}

void AppCore::dropKept(const song::Song& s) {
  if (!fArr->song() || &s != fArr->song()) return;
  if (!s.keepId.empty()) removeKept(u8(fHost.settingsDir()) / "autosave" / u8(s.keepId + ".421"));
  fArr->song()->keepId.clear();
  noteSession();
}

bool AppCore::openKept(const std::string& file) {
  const Kept k = readKept(u8(file));
  SongTab t;
  t.name = k.name;
  t.path = k.path;
  t.kept = str(k.file.stem());
  // its own file was saved again since then, or is open: the unsaved one becomes a song of its own, so a Save never writes over the newer one
  std::error_code ec;
  bool newer = !k.path.empty() && fs::exists(u8(k.path), ec) && writtenAt(u8(k.path)) > writtenAt(k.file) + 1;
  noteTab();
  for (auto& o : fTabs) newer |= !k.path.empty() && (o.song ? o.song->path : o.path) == k.path;
  if (newer) { t.path.clear(); t.name += " (unsaved)"; }
  showArrangement(true);
  fSessionLive = true;
  std::string err;
  if (inNewTab([&] { return loadTab(t, err); })) { stampKept(t.kept, false); return true; }
  if (!err.empty()) fUi.notify("The kept song " + err, 3);
  return false;
}

std::vector<AppCore::SongTab> AppCore::lastTabs(int& cur) {
  frame::Session& S = fFrame->session;
  std::vector<SongTab> tabs;
  std::error_code ec;
  cur = 0;
  auto add = [&](SongTab t, bool shown) {
    if (!t.kept.empty() && !fs::exists(u8(fHost.settingsDir()) / "autosave" / u8(t.kept + ".421"), ec)) t.kept.clear();
    if (t.kept.empty() && (t.path.empty() || !fs::exists(u8(t.path), ec))) return;
    t.dirty = !t.kept.empty();
    if (shown) cur = (int)tabs.size();
    tabs.push_back(std::move(t));
  };
  if (const Json* list = S.extra.find("tabs"); list && !list->a.empty()) {
    const int shown = (int)S.extra.getNum("tab");
    for (size_t i = 0; i < list->a.size(); ++i) {
      const Json& j = list->a[i];
      SongTab t;
      t.name = j.get("name"); t.path = j.get("path"); t.kept = j.get("kept");
      const Json* look = j.find("look");
      t.look = look && look->boolean();
      t.view.x0 = j.getNum("x0"); t.view.ppb = j.getNum("ppb"); t.view.y0 = (float)j.getNum("y0");
      t.cursor = j.getNum("at"); t.track = (int)j.getNum("track");
      add(std::move(t), (int)i == shown);
    }
  } else {  // a session from before the tabs
    SongTab t;
    t.path = S.project;
    t.kept = S.extra.get("kept");
    t.look = S.zoom > 0;
    t.view.x0 = S.scroll; t.view.ppb = S.zoom; t.view.y0 = (float)S.extra.getNum("scrollY");
    t.cursor = S.playhead; t.track = (int)S.extra.getNum("track");
    if (!t.kept.empty()) t.name = readKept(u8(fHost.settingsDir()) / "autosave" / u8(t.kept + ".421")).name;
    add(std::move(t), true);
  }
  return tabs;
}

bool AppCore::lastShown(std::vector<SongTab>& tabs, int cur) {
  frame::Session& S = fFrame->session;
  fTabs = std::move(tabs);
  fTab = cur;
  lookBack(fTabs[fTab]);
  if (!fTabs[fTab].path.empty()) { fFiles = {fTabs[fTab].path}; S.addRecent(fTabs[fTab].path); }
  if (fCtl) fCtl->hub().appChanged();
  songOpened(fArr->song()->dirty());
  showTabs();
  noteSession();
  return true;
}

bool AppCore::reopenLast() {
  int cur = 0;
  std::vector<SongTab> tabs = lastTabs(cur);
  fSessionLive = true;
  while (!tabs.empty()) {
    std::string err;
    showArrangement(true);
    fTabBusy = true;
    const bool ok = loadTab(tabs[cur], err);
    fTabBusy = false;
    if (ok) return lastShown(tabs, cur);
    fUi.notify("“" + tabs[cur].name + "” " + err, 3);
    tabs.erase(tabs.begin() + cur);
    cur = 0;
  }
  return false;
}

// The same as reopenLast(), in steps (the splash goes on turning its axolotl meanwhile): reading the file and writing the
// song's audio files touches nothing of the app, so that part runs on another thread; showing the song stays here.
struct AppCore::Reading {
  std::vector<SongTab> tabs;
  int cur = 0;
  bool kept = false;
  std::thread worker;
  std::atomic<bool> done{false};
  std::unique_ptr<song::Song> song;
  std::string err, audioErr;
  ~Reading() { if (worker.joinable()) worker.join(); }
};

int AppCore::reopenStep() {
#ifdef __EMSCRIPTEN__  // the browser preview has no second thread
  return reopenLast() ? 1 : -1;
#else
  if (!fReading) {
    fReading = std::make_shared<Reading>();
    fReading->tabs = lastTabs(fReading->cur);
    fSessionLive = true;
  }
  Reading& r = *fReading;
  for (;;) {
    if (r.tabs.empty()) { fReading.reset(); return -1; }
    if (!r.worker.joinable()) {  // the next file to try
      const std::string file = tabFile(r.tabs[r.cur], r.kept);
      r.done = false;
      r.err.clear(); r.audioErr.clear();
      r.worker = std::thread([this, &r, file] {
        if (file.empty()) r.err = "is not there any more";
        else r.song = fArr->read(file, r.err, r.audioErr);
        r.done = true;
      });
      return 0;
    }
    if (!r.done) std::this_thread::sleep_for(std::chrono::milliseconds(1));  // (a short file is there within the frame)
    if (!r.done) return 0;
    r.worker.join();
    showArrangement(true);
    fTabBusy = true;
    const SongTab& t = r.tabs[r.cur];
    const bool ok = fArr->openRead(std::move(r.song), r.audioErr, [&](song::Song& s) { tabRead(t, r.kept, s); });
    fTabBusy = false;
    if (ok) {
      std::vector<SongTab> tabs = std::move(r.tabs);
      const int cur = r.cur;
      fReading.reset();
      lastShown(tabs, cur);
      return 1;
    }
    fUi.notify("“" + r.tabs[r.cur].name + "” " + r.err, 3);
    r.tabs.erase(r.tabs.begin() + r.cur);
    r.cur = 0;
  }
#endif
}

std::vector<AppCore::Unsaved> AppCore::unsavedSongs() {
  std::vector<Unsaved> out;
  std::set<std::string> open;
  if (fNoSong || fTabs.empty()) { if (fArr->song()) open.insert(fArr->song()->keepId); }
  else noteTab();
  for (size_t i = 0; i < fTabs.size(); ++i) {
    const song::Song* s = (int)i == fTab ? fArr->song() : fTabs[i].song.get();
    open.insert(s ? s->keepId : fTabs[i].kept);
  }
  for (auto& t : fLiveTakes) open.insert(t.kept);
  const double now = wall();
  for (auto& k : listKept(u8(fHost.settingsDir()) / "autosave"))
    if (!open.count(str(k.file.stem())))
      out.push_back({str(k.file), k.name, k.path, k.info, whenText(k.when), (double)k.when, (int)std::ceil(kKeepDays - (now - (double)k.when) / 86400)});
  return out;
}

void AppCore::stampKept(const std::string& id, bool closed) {
  if (id.empty()) return;
  const std::string side = str(u8(fHost.settingsDir()) / "autosave" / u8(id + ".json"));
  std::string text;
  bool ok = false;
  if (!frame::readFile(side, &text)) return;
  Json j = Json::parse(text, &ok);
  if (!ok) return;
  j.set("closed", Json(closed ? std::floor(wall()) : 0.0));
  frame::writeFileAtomic(side, j.dump(true));
}

void AppCore::forgetKept(const std::string& file) { removeKept(u8(file)); }

void AppCore::sweepKept() {
  if (fReading || !fSessionLive) return;  // the tabs of the last session are not known yet
  for (auto& k : unsavedSongs())
    if (k.at > 0 && k.days <= 0 && fHost.moveToTrash(k.file)) forgetKept(k.file);
}

void AppCore::wireKeep() {
  auto before = fArr->onSongChanged;
  fArr->onSongChanged = [this, before] { if (before) before(); songTick(false); };
  fFrame->mayQuit = [this] { return mayQuit(); };
  wireTabs();
  wireLiveTakes();
  wireNoSong();
  fFrame->reopenLast = [this] { return reopenLast(); };
  fFrame->reopenStep = [this] { return reopenStep(); };
  fFrame->freshSong = [this] {  // nothing to bring back: the grey window it was left with, or the template you picked for new songs
    if (const Json* none = fFrame->session.extra.find("noSong"); none && none->boolean() && showNoSong()) return;
    song::Song* s = fArr->song();
    if (!fFrame->prefs.text("project.newTemplate").empty() && s && s->path.empty() && !s->dirty()) newDefault();
  };
  frame::CommandDef d;
  d.id = "project.openAutosave"; d.title = "Unsaved songs…"; d.group = "File"; d.keywords = "bring back recover crash autosave backup lost kept restore undelete";
  d.run = [this] { openUnsaved(); };
  fFrame->cmds.add(std::move(d));
}

void AppCore::songTick(bool leaving) {
  if (!fLiveTakes.empty() && (leaving || !fArr->playing())) writeLiveTakes();
  song::Song* s = fArr->song();
  if (!s || s->empty()) return;
  if (leaving) {
    if (!fArr->playing()) settlePlugs();
    versionLeave();
  }
  else versionTick();
  auto& p = fFrame->prefs;
  const double t = wall();
  const uint64_t seq = s->keepMark();
  if (fAutosaveT < 0) fAutosaveT = t;
  if (!s->dirty() || fArr->playing() || fFiles2->recording()) return;  // never while it plays: writing a big song takes a moment
  if (p.flag("project.autosave") && seq != s->keepSeq && (leaving || t - fAutosaveT >= 60 * p.number("project.autosaveMin"))) {
    keepSong(*s);
    fAutosaveT = t;
  }
  if (fFileSaveT < 0) fFileSaveT = t;
  if (p.flag("project.saveFile") && !s->path.empty() && t - fFileSaveT >= 600) {
    std::string err;
    if (!s->save("", err)) fUi.notify("The song file could not be saved: " + err, ui::kMustSee);
    fFileSaveT = t;
    showTabs();
  }
}

bool AppCore::keepAll() {
  bool ok = writeLiveTakes();
  ok = (!fArr->song() || keepSong(*fArr->song())) && ok;
  for (auto& t : fTabs) if (t.song) ok = keepSong(*t.song) && ok;
  return ok;
}

// ended from outside (a signal, log-off): no waiting, no windows
void AppCore::endNow() {
  if (fFrame->down()) return;
  if (fArr->playing()) fArr->stop();
  versionLeave();
  keepAll();
  noteSession();
  fFrame->shutdown();
}

bool AppCore::mayQuit(bool system) {
  if (fFrame->down()) return true;
  if (fFiles2 && fFiles2->recording() && !fQuitWaits) {  // the take becomes a clip first; a second Quit does not wait
    fQuitWaits = true;
    fUi.notify("Keeping the recording, then closing…", 0);
    fFiles2->onRecorded = [this, prev = std::move(fFiles2->onRecorded)](int t) {
      if (prev) prev(t);
      if (mayQuit()) { fFrame->shutdown(); fHost.quit(); }
    };
    fFiles2->toggleRecord();
    return false;
  }
  // a restart and an update bring every song back as it is, so there is nothing to ask
  if (!system && asksToSave() && fFrame->restart == frame::AppFrame::NoRestart && !fFrame->updater.armed()) {
    if (fDevices) fDevices->flush();  // a dial moved a moment ago
    if (!fArr->playing()) settlePlugs();
    writeLiveTakes();
    if (std::vector<int> ask = unsavedTabs(); !ask.empty()) {
      askSave(ask, [this, ask](bool saved) { leave(saved ? std::vector<int>() : ask); });
      return false;
    }
  }
  if (fArr->playing()) fArr->stop();
  versionLeave();
  if (!keepAll() && !fKeepFailed) {  // said why; the next Quit closes
    fKeepFailed = true;
    fFrame->updater.disarm();  // an update that waits for the end stays where it is too
    fFrame->restart = frame::AppFrame::NoRestart;
    return false;
  }
  noteSession();
  return true;
}

void AppCore::leave(const std::vector<int>& gone) {
  if (fFrame->down()) return;
  if (fArr->playing()) fArr->stop();
  versionLeave();
  if (!keepAll() && !fLetGo) return;  // said why
  for (int uid : gone)
    if (const int i = tabAt(uid); i >= 0) {
      fTabs[(size_t)i].gone = true;
      const song::Song* s = i == fTab ? fArr->song() : fTabs[(size_t)i].song.get();
      stampKept(s ? s->keepId : fTabs[(size_t)i].kept);
    }
  noteSession();
  fFrame->shutdown();
  fHost.quit();
}

}  // namespace fn
