// Fortuan Native: unsaved work is never lost, and the app never asks about it (Ilja, 14 Dec 2026).
//  - closing the app, ✕ on the song tab, a new song, another song: the open song's unsaved changes go into a file in the
//    settings folder ("autosave"), with its name, its own file and the view beside it;
//  - the next start brings the last song back as it was, a never-saved one too (also after a crash: the last autosave);
//  - File > Bring back an unsaved song: the other ones, newest first.
// Each open song has its own file there (Song::keepId), so two songs called "Untitled" never write over each other.
// Nothing here owns a timer: it runs on edits, when the app goes to the back and on the way out (docs/perf/cpu-rules.md).
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>

#include "core/app_core.h"
#include "json.h"

namespace fn {
namespace fs = std::filesystem;
using frame::Json;
namespace {
constexpr size_t kKeepFiles = 20;  // kept songs: the oldest beyond this go

double wall() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }
fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }

std::string safeName(std::string s) {
  for (char& c : s) if (std::string("/\\:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32) c = '-';
  return s.empty() ? "Song" : s;
}

struct Kept { fs::path file; std::string name, path, info; std::time_t when = 0; fs::file_time_type t{}; };

Kept readKept(const fs::path& f) {
  Kept k;
  k.file = f;
  std::error_code ec;
  k.t = fs::last_write_time(f, ec);
  k.when = std::time(nullptr) - (std::time_t)std::chrono::duration_cast<std::chrono::seconds>(fs::file_time_type::clock::now() - k.t).count();
  std::string t;
  bool ok = false;
  fs::path side = f;
  side.replace_extension(".json");
  if (frame::readFile(str(side), &t)) {
    Json j = Json::parse(t, &ok);
    if (ok) { k.name = j.get("name"); k.path = j.get("path"); k.info = j.get("info"); }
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

std::vector<Kept> listKept(const fs::path& dir) {  // newest first
  std::vector<Kept> v;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(dir, ec))
    if (e.path().extension() == ".421") v.push_back(readKept(e.path()));
  std::sort(v.begin(), v.end(), [](const Kept& a, const Kept& b) { return a.t > b.t; });
  return v;
}

std::string whenText(std::time_t t) {
  char b[40];
  std::strftime(b, sizeof b, "%d %b, %H:%M", std::localtime(&t));
  return b;
}
}  // namespace

bool AppCore::keepSong() {
  song::Song* s = fArr->song();
  if (!s || s->empty() || !s->dirty()) return true;
  std::error_code ec;
  const fs::path dir = u8(fHost.settingsDir()) / "autosave";
  fs::create_directories(dir, ec);
  const uint64_t seq = s->store().seq();
  if (s->keepId.empty()) {
    const long long ms = (long long)(wall() * 1000);
    char id[24];
    for (int n = 0;; ++n) {
      std::snprintf(id, sizeof id, " ~%llx", ms + n);
      if (!fs::exists(dir / u8(safeName(s->name) + id + ".421"), ec)) break;
    }
    s->keepId = safeName(s->name) + id;
  } else if (s->keepSeq == seq && fs::exists(dir / u8(s->keepId + ".421"), ec)) {
    noteSession();
    return true;
  }
  std::string err;
  const fs::path file = dir / u8(s->keepId + ".421");
  if (!s->saveCopy(str(file), err)) {
    fUi.notify("Your unsaved work could not be kept: " + err + ". Save the song yourself first (Ctrl or Cmd + S).", 3);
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
  auto all = listKept(dir);
  for (size_t i = kKeepFiles; i < all.size(); ++i) if (all[i].file != file) removeKept(all[i].file);
  noteSession();
  return true;
}

void AppCore::noteSession() {
  song::Song* s = fArr->song();
  if (!s || !fSessionLive) return;
  frame::Session& S = fFrame->session;
  S.project = s->path;
  S.playhead = fArr->cursor();
  S.zoom = fArr->view().ppb;
  S.scroll = fArr->view().x0;
  S.extra.set("scrollY", Json((double)fArr->view().y0));
  S.extra.set("track", Json((double)fArr->selTrack));
  S.extra.set("kept", Json(s->dirty() ? s->keepId : std::string()));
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
  if (!keepUnsaved()) return false;
  showArrangement(true);
  std::string err;
  const bool ok = fArr->open(file, err, [&](song::Song& s) {
    s.name = k.name;
    s.path = k.path;
    s.keepId = str(k.file.stem());
    s.keepSeq = s.store().seq();
    s.setUnsaved();
  });
  if (!ok) { fUi.notify("The kept song " + err, 3); return false; }
  if (fCtl) fCtl->hub().appChanged();
  fSessionLive = true;
  noteSession();
  return true;
}

bool AppCore::reopenLast() {
  frame::Session& S = fFrame->session;
  const frame::Session was = S;  // opening writes the session anew
  const std::string kept = was.extra.get("kept");
  std::error_code ec;
  bool ok = false;
  const fs::path file = u8(fHost.settingsDir()) / "autosave" / u8(kept + ".421");
  if (!kept.empty() && fs::exists(file, ec)) ok = openKept(str(file));
  if (!ok && !was.project.empty() && fs::exists(u8(was.project), ec) && openSong(was.project)) {
    ok = true;
    fFiles = {was.project};
    S.addRecent(was.project);
  }
  fSessionLive = true;
  if (!ok) { S = was; return false; }
  if (was.zoom > 0) {
    ui::ArrView& v = fArr->view();
    v.ppb = std::clamp(was.zoom, 0.05, 2000.0);
    v.x0 = std::max(0.0, was.scroll);
    v.y0 = (float)std::max(0.0, was.extra.getNum("scrollY"));
    fArr->selectTrack(std::clamp((int)was.extra.getNum("track"), 0, std::max(0, (int)fArr->song()->tracks.size() - 1)));
    fArr->locate(std::max(0.0, was.playhead));
    fUi.invalidateAll();
  }
  noteSession();
  return true;
}

void AppCore::openKeptMenu() {
  auto all = listKept(u8(fHost.settingsDir()) / "autosave");
  const std::string open = fArr->song() ? fArr->song()->keepId : "";
  all.erase(std::remove_if(all.begin(), all.end(), [&](const Kept& k) { return str(k.file.stem()) == open; }), all.end());
  if (all.empty()) { fUi.notify("There is no other unsaved song", 0); return; }
  if (all.size() == 1) { openKept(str(all[0].file)); return; }
  std::vector<ui::MenuItem> items;
  for (size_t i = 0; i < all.size() && i < kKeepFiles; ++i) {
    ui::MenuItem m;
    m.label = all[i].name + "  ·  " + whenText(all[i].when) + (all[i].info.empty() ? "" : "  ·  " + all[i].info);
    m.run = [this, f = str(all[i].file)] { openKept(f); };
    items.push_back(std::move(m));
  }
  ui::openMenu(fUi, std::move(items), {fUi.size().width() / 2 - 130, 80});
}

void AppCore::wireKeep() {
  auto before = fArr->onSongChanged;
  fArr->onSongChanged = [this, before] { if (before) before(); songTick(false); };
  fFrame->mayQuit = [this] { return mayQuit(); };
  fFrame->reopenLast = [this] { return reopenLast(); };
  frame::CommandDef d;
  d.id = "project.openAutosave"; d.title = "Bring back an unsaved song…"; d.group = "File"; d.keywords = "recover crash autosave backup lost kept";
  d.run = [this] { openKeptMenu(); };
  fFrame->cmds.add(std::move(d));
}

void AppCore::songTick(bool leaving) {
  song::Song* s = fArr->song();
  if (!s || s->empty()) return;
  auto& p = fFrame->prefs;
  const double t = wall();
  const uint64_t seq = s->store().seq();
  if (fAutosaveT < 0) fAutosaveT = t;
  if (fSnapT < 0) fSnapT = t;
  if (!s->dirty() || fArr->playing() || fFiles2->recording()) return;  // never while it plays: writing a big song takes a moment
  if (p.flag("project.autosave") && seq != s->keepSeq && (leaving || t - fAutosaveT >= 60 * p.number("project.autosaveMin"))) {
    keepSong();
    fAutosaveT = t;
  }
  if (p.flag("project.timeMachine") && seq != fSnapSeq && t - fSnapT >= 600) {
    fFrame->timeMachine.add(s->name + ": while working", fFrame->snapshotProject(), t);
    fSnapT = t;
    fSnapSeq = seq;
  }
}

bool AppCore::keepUnsaved() {
  song::Song* s = fArr->song();
  if (!s || s->empty() || !s->dirty()) return true;
  if (fFiles2 && fFiles2->recording()) { fUi.notify("Stop the recording first (R)", 2); return false; }
  if (fArr->playing()) fArr->stop();
  if (!keepSong()) return false;
  fUi.notify("“" + s->name + "” is kept with its unsaved changes: ＋ > Bring back an unsaved song", 1);
  return true;
}

// ended from outside (a signal, log-off): no waiting, no windows
void AppCore::endNow() {
  if (fFrame->down()) return;
  if (fArr->playing()) fArr->stop();
  keepSong();
  noteSession();
  fFrame->shutdown();
}

bool AppCore::mayQuit() {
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
  if (fArr->playing()) fArr->stop();
  if (!keepSong() && !fKeepFailed) { fKeepFailed = true; return false; }  // said why; the next Quit closes
  noteSession();
  return true;
}

}  // namespace fn
