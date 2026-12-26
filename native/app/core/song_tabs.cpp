// Fortuan Native: several songs open at once, one tab each, as in the web app (its #ptl, tabMenu, switchProject). The song
// on screen belongs to the arrangement; the others wait here as they are, with their undo steps, place and zoom, and use no
// CPU. After a start the waiting tabs are only names: each one is read from its file when you click it.
// Closing a tab with unsaved work asks (save_ask.cpp) and never loses it (song_keep.cpp).
#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <set>

#include "clips/clips.h"
#include "core/app_core.h"
#include "core/set_list.h"
#include "core/templates.h"
#include "devices/dock.h"
#include "files/audio.h"
#include "json.h"
#include "pf421.h"

namespace fn {
namespace fs = std::filesystem;
using fm::Value;
using frame::Json;
namespace {
constexpr size_t kMaxTabs = 7;  // the web app's limit
fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
}  // namespace

// the shown song's name, place and zoom into its tab
void AppCore::noteTab() {
  if (fNoSong) return;
  if (fTabs.empty()) { fTabs.emplace_back(); fTab = 0; }
  SongTab& t = fTabs[fTab];
  song::Song* s = fArr->song();
  if (!s) return;
  t.name = s->name;
  t.path = s->path;
  t.dirty = s->dirty();
  t.kept = s->dirty() ? s->keepId : "";
  if (t.dirty) t.blank = false;
  t.look = true;
  t.view = fArr->view();
  t.cursor = fArr->cursor();
  t.track = fArr->selTrack;
}

void AppCore::showTabs() {
  std::vector<ui::ArrangeScreen::TabInfo> v;
  for (size_t i = 0; i < fTabs.size(); ++i) {
    const SongTab& t = fTabs[i];
    song::Song* s = (int)i == fTab ? fArr->song() : t.song.get();
    v.push_back({s ? s->name : t.name, s ? s->dirty() : t.dirty});
  }
  fArr->setTabs(v, fTab);
  if (fSet) fSet->screenChanged();
}

void AppCore::lookBack(const SongTab& t, bool place) {
  if (!t.look) return;
  ui::ArrView& v = fArr->view();
  v.ppb = std::clamp(t.view.ppb, 0.05, 2000.0);
  v.x0 = std::max(0.0, t.view.x0);
  v.scale = t.view.scale;  // the place in the tracks belongs to their height
  v.laneH = t.view.laneH;
  fArr->rowsChanged();
  v.y0 = std::max(0.f, t.view.y0);
  fArr->selectTrack(std::clamp(t.track, 0, std::max(0, (int)fArr->song()->tracks.size() - 1)));
  if (place) fArr->locate(std::max(0.0, t.cursor));
  fUi.invalidateAll();
}

// `open` puts another song into the arrangement: in a tab of its own, or in place of a new song nobody touched
bool AppCore::inNewTab(const std::function<bool()>& open, bool blank) {
  writeLiveTakes();
  if (fDevices) fDevices->flush();  // a dial moved a moment ago belongs to the song on screen, not to the next one
  settlePlugs();
  song::Song* cur = fArr->song();
  if (fTabs.empty()) { fTabs.emplace_back(); fTab = 0; }
  if (fFiles2 && fFiles2->recording()) { fUi.notify("Stop the recording first (F9)", 2); return false; }
  const bool reuse = !cur || fNoSong || (fTabs[fTab].blank && !cur->dirty() && cur->path.empty());
  if (!reuse && fTabs.size() >= kMaxTabs) {
    fUi.notify("Seven songs are open, the most at once. Close a song tab first", 2);
    return false;
  }
  if (!reuse) { versionLeave(); keepSong(*cur); noteTab(); }
  std::unique_ptr<song::Song> old;
  fArr->onPark = [&old](std::unique_ptr<song::Song> s) { old = std::move(s); };
  fTabBusy = true;
  const bool ok = open();
  fTabBusy = false;
  fArr->onPark = nullptr;
  if (!ok) {
    if (fNoSong) fTabs.clear();
    return false;
  }
  leaveNoSong();
  if (!reuse) {
    fTabs[fTab].song = std::move(old);
    fTabs.emplace_back();
    fTab = (int)fTabs.size() - 1;
  } else {
    fTabs[fTab] = SongTab();
  }
  fTabs[fTab].blank = blank;
  fArr->locate(0);  // the time readouts too
  if (fCtl) fCtl->hub().appChanged();
  songOpened();
  noteTab();
  showTabs();
  noteSession();
  return true;
}

bool AppCore::openInNewTab(std::unique_ptr<song::Song> s) {
  return inNewTab([&] { return fArr->openSong(std::move(s)); });
}

// a tab that waits in its file: the kept copy when it has unsaved work, else the song's own file
std::string AppCore::tabFile(const SongTab& t, bool& kept) const {
  std::error_code ec;
  const fs::path k = u8(fHost.settingsDir()) / "autosave" / u8(t.kept + ".421");
  kept = !t.kept.empty() && fs::exists(k, ec);
  return kept ? str(k) : t.path;
}

void AppCore::tabRead(const SongTab& t, bool kept, song::Song& s) const {
  if (!t.name.empty()) s.name = t.name;
  s.path = t.path;
  if (!kept) return;
  s.keepId = t.kept;
  s.setUnsaved();
  s.keepSeq = s.keepMark();
}

bool AppCore::loadTab(const SongTab& t, std::string& err) {
  bool k = false;
  const std::string file = tabFile(t, k);
  if (file.empty()) { err = "is not there any more"; return false; }
  return fArr->open(file, err, [&](song::Song& s) { tabRead(t, k, s); });
}

bool AppCore::switchTab(int i) {
  if (i == fTab) return true;
  if (i < 0 || i >= (int)fTabs.size()) return false;
  if (fFiles2 && fFiles2->recording()) { fUi.notify("Stop the recording first (F9)", 2); return false; }
  if (fDevices) fDevices->flush();  // a dial moved a moment ago belongs to the song on screen, not to the next one
  settlePlugs();
  if (fArr->playing()) fArr->stop();
  writeLiveTakes();
  versionLeave();
  if (fArr->song()) keepSong(*fArr->song());
  noteTab();
  showArrangement(true);
  const int from = fTab;
  fArr->onPark = [this, from](std::unique_ptr<song::Song> s) { fTabs[from].song = std::move(s); };
  fTabBusy = true;
  std::string err;
  bool ok;
  if (fTabs[i].song) ok = fArr->openSong(std::move(fTabs[i].song));
  else ok = loadTab(fTabs[i], err);
  fTabBusy = false;
  fArr->onPark = nullptr;
  if (!ok) { fUi.notify("“" + fTabs[i].name + "” " + err, 3); return false; }
  fTab = i;
  lookBack(fTabs[i]);
  if (fCtl) fCtl->hub().appChanged();
  songOpened(true);
  showTabs();
  noteSession();
  return true;
}

// ---- the set list (core/set_list.h)
void AppCore::showSetSong(std::unique_ptr<song::Song> own, const song::Song* tab, const ui::ArrangeScreen::Adopted* now) {
  if (fDevices) fDevices->flush();
  noteTab();
  showArrangement(true);
  const int from = fTab;
  int to = -1;
  for (int i = 0; i < (int)fTabs.size(); ++i)
    if (tab ? fTabs[(size_t)i].song.get() == tab : i != from && !fTabs[(size_t)i].song && fTabs[(size_t)i].path == own->path) to = i;
  if (to < 0) {  // beside the one before
    to = from + 1;
    fTabs.insert(fTabs.begin() + to, SongTab());
    fTabs[(size_t)to].bySet = true;
  }
  std::unique_ptr<song::Song> s = own ? std::move(own) : std::move(fTabs[(size_t)to].song);
  fArr->onPark = [this, from](std::unique_ptr<song::Song> x) { fTabs[(size_t)from].song = std::move(x); };
  fTabBusy = true;
  fArr->openSong(std::move(s), now);
  fTabBusy = false;
  fArr->onPark = nullptr;
  fTab = to;
  leaveNoSong();
  lookBack(fTabs[(size_t)to], !now);
  if (fCtl) fCtl->hub().appChanged();
  songOpened(true);
  noteTab();
  leaveSetTab(from);
  showTabs();
  noteSession();
}

void AppCore::leaveSetTab(int i) {
  if (i < 0 || i >= (int)fTabs.size() || i == fTab) return;
  SongTab& t = fTabs[(size_t)i];
  const bool changed = t.song ? t.song->dirty() : t.dirty;
  if (t.song && changed) keepSong(*t.song);
  if (changed || !t.bySet) return;
  fTabs.erase(fTabs.begin() + i);
  if (fTab > i) --fTab;
}

bool AppCore::openSetSong(const std::string& path, std::unique_ptr<song::Song> own, std::string& err) {
  if (fDevices) fDevices->flush();
  settlePlugs();
  for (int i = 0; i < (int)fTabs.size(); ++i) {
    const SongTab& t = fTabs[(size_t)i];
    if (i == fTab || (t.song ? t.song->path : t.path) != path || (!t.song && own)) continue;
    const int from = fTab;
    if (!switchTab(i)) return false;
    leaveSetTab(from);
    showTabs();
    noteSession();
    return true;
  }
  if (!own) {
    std::string audio;
    own = fArr->read(path, err, audio);
    if (!own) return false;
    if (!audio.empty()) fUi.notify("Some audio could not be read: " + audio, 2);
  }
  versionLeave();
  const song::Song* s = fArr->song();
  if (fNoSong || fTabs.empty() || (fTabs[(size_t)fTab].blank && s && !s->dirty() && s->path.empty())) return inNewTab([&] { return fArr->openSong(std::move(own)); });
  showSetSong(std::move(own), nullptr, nullptr);
  return true;
}

bool AppCore::closeTab(int i, Close how) {
  if (i < 0 || i >= (int)fTabs.size()) return false;
  if (fDevices) fDevices->flush();  // a dial moved a moment ago belongs to the song on screen, not to the next one
  settlePlugs();
  song::Song* s = i == fTab ? fArr->song() : fTabs[i].song.get();
  const std::string name = s ? s->name : fTabs[i].name;
  const bool dirty = s ? s->dirty() : fTabs[i].dirty;
  if (i == fTab && fFiles2 && fFiles2->recording()) { fUi.notify("Stop the recording first (F9)", 2); return false; }
  if (dirty && how == Close::Ask && asksToSave()) {
    const int uid = fTabs[i].uid;
    askSave({uid}, [this, uid](bool) { closeTab(tabAt(uid), Close::Keep); });
    return false;
  }
  if (i == fTab && fArr->playing()) fArr->stop();
  writeLiveTakes();
  if (i == fTab) versionLeave();
  if (s && dirty && !keepSong(*s) && !fLetGo) return false;
  if (dirty) stampKept(s ? s->keepId : fTabs[i].kept);
  if (fTabs.size() == 1) {  // the last one: nothing is open, so nothing is shown but the start screen
    if (!showNoSong()) return false;
    fFrame->cmds.run("file.start");
  } else {
    if (i == fTab && !switchTab(i + 1 < (int)fTabs.size() ? i + 1 : i - 1)) return false;
    fTabs.erase(fTabs.begin() + i);
    if (fTab > i) --fTab;
    showTabs();
    noteSession();
  }
  if (dirty && how == Close::Ask) fUi.notify("“" + name + "” is kept: File > Unsaved songs", 1);
  return true;
}

void AppCore::closeOthers(int i) {
  if (!switchTab(i)) return;
  const int stays = fTabs[(size_t)i].uid;
  auto close = [this, stays](Close how) {
    if (!switchTab(tabAt(stays))) return;
    for (int k = (int)fTabs.size() - 1; k >= 0; --k) if (k != fTab) closeTab(k, how);
  };
  std::vector<int> ask = unsavedTabs();
  ask.erase(std::remove(ask.begin(), ask.end(), stays), ask.end());
  if (ask.empty() || !asksToSave()) return close(Close::Ask);
  askSave(std::move(ask), [close](bool) { close(Close::Keep); });
}

void AppCore::moveTab(int from, int to) {
  const int n = (int)fTabs.size();
  if (from < 0 || to < 0 || from >= n || to >= n || from == to) return;
  std::vector<int> order;
  for (int i = 0; i < n; ++i) if (i != from) order.push_back(i);
  order.insert(order.begin() + to, from);
  std::vector<SongTab> v;
  for (int i : order) v.push_back(std::move(fTabs[i]));
  fTab = (int)(std::find(order.begin(), order.end(), fTab) - order.begin());
  fTabs = std::move(v);
  showTabs();
  noteSession();
}

void AppCore::renameTab(int i) {
  if (!switchTab(i)) return;
  ui::askText(fUi, "Rename song", fArr->song()->name, [this](const std::string& n) {
    song::Song* s = fArr->song();
    if (!s || n.empty() || n == s->name) return;
    s->name = n;
    s->setUnsaved();
    fTabs[fTab].blank = false;
    fArr->edited(false);
    showTabs();
    noteSession();
  });
}

// a copy of a file on disk as a new, unsaved song in its own tab
bool AppCore::openCopy(const std::string& file, const std::string& name) {
  std::string err;
  if (inNewTab([&] { return fArr->open(file, err, [&](song::Song& s) { s.name = name; s.path.clear(); s.setUnsaved(); }); })) return true;
  if (!err.empty()) fUi.notify("“" + name + "” " + err, 3);
  return false;
}

bool AppCore::duplicateTab(int i) {
  if (!switchTab(i)) return false;
  song::Song* s = fArr->song();
  if (!s) return false;
  std::error_code ec;
  const fs::path tmp = u8(fHost.settingsDir()) / "duplicate.421";
  std::string err;
  if (!s->saveCopy(str(tmp), err)) { fUi.notify("The copy could not be made: " + err, 3); return false; }
  const bool ok = openCopy(str(tmp), s->name + " copy");
  fs::remove(tmp, ec);
  return ok;
}

void AppCore::saveACopy() {
  song::Song* s = fArr->song();
  if (!s) return;
  fHost.saveFileDialog(s->name + " copy.421", [this](std::string p) {
    song::Song* s = fArr->song();
    if (!s || p.empty()) return;
    if (u8(p).extension() != ".421") p += ".421";
    std::string err;
    if (p == s->path) { fUi.notify("That is the song itself: choose another name", 2); return; }
    if (s->saveCopy(p, err)) fUi.notify("Saved a copy as “" + str(u8(p).filename()) + "”. You keep working on “" + s->name + "”", 1);
    else fUi.notify("The copy could not be saved: " + err, 3);
  });
}

void AppCore::openBackupMenu() {
  song::Song* s = fArr->song();
  if (!s) return;
  struct B { fs::path f; fs::file_time_type t; };
  std::vector<B> all;
  std::error_code ec;
  if (!s->path.empty()) {
    const std::string stem = str(u8(s->path).stem()) + " backup ";
    for (const fs::path& dir : {u8(s->path).parent_path() / "song backups", u8(backupFolder(s->path))})
    for (auto& e : fs::directory_iterator(dir, ec))
      if (str(e.path().filename()).rfind(stem, 0) == 0) all.push_back({e.path(), e.last_write_time(ec)});
  }
  if (all.empty()) {
    fUi.notify("No backups yet: one is kept each time you save over “" + s->name + "”", 0);
    return;
  }
  std::sort(all.begin(), all.end(), [](const B& a, const B& b) { return a.f.filename() > b.f.filename(); });  // the name holds the time
  std::vector<ui::MenuItem> items;
  for (size_t i = 0; i < all.size() && i < 12; ++i) {
    char mb[32];
    std::snprintf(mb, sizeof mb, "  ·  %.1f MB", (double)fs::file_size(all[i].f, ec) / 1e6);
    const std::string n = str(all[i].f.stem()), when = n.substr(std::min(n.size(), n.rfind(" backup ") + 8));
    items.push_back({when + mb, [this, f = str(all[i].f), name = s->name + " (backup " + when + ")"] { openCopy(f, name); }});
  }
  ui::openMenu(fUi, std::move(items), {fUi.size().width() / 2 - 130, 80});
}

// every part of the song's file read and checked
void AppCore::checkFile() {
  song::Song* s = fArr->song();
  if (!s) return;
  if (s->path.empty()) { fUi.notify("Save the song as a .421 first: Check file reads the song file", 0); return; }
  std::string bytes, err;
  if (!frame::readFile(s->path, &bytes)) { fUi.notify("The song file could not be read", 3); return; }
  fm::zip::Reader z;
  size_t parts = 0, total = 0;
  std::vector<std::string> bad;
  if (!z.open(bytes, err)) bad.push_back("the whole file: " + err);
  else
    for (auto& e : z.entries()) {
      std::string out, why;
      ++parts;
      if (z.get(e.name, (size_t)2 << 30, out, why)) total += out.size();
      else bad.push_back((e.name.rfind("audio/", 0) == 0 ? "a recording (" + e.name.substr(6) + ")" : e.name) + ": " + why);
    }
  if (bad.empty()) {
    char mb[32];
    std::snprintf(mb, sizeof mb, "%.1f MB", (double)total / 1e6);
    fUi.notify("The file is fine: all " + std::to_string(parts) + " parts were read and match (" + mb + ")", 1);
    return;
  }
  std::string t;
  for (size_t i = 0; i < bad.size() && i < 8; ++i) t += "• " + bad[i] + "\n";
  if (bad.size() > 8) t += "• and " + std::to_string(bad.size() - 8) + " more\n";
  ui::openDialog(fUi, "Some parts are damaged", t + "The song you have open is not affected until you save. Saving writes a new file.", {"OK", "Look in the backups"},
                 [this](int i) { if (i == 1) openBackupMenu(); });
}

// The native app keeps every sound inside the song file, so collecting is a save that says so.
std::vector<AppCore::Missing> AppCore::missingSounds() const {
  std::vector<Missing> out;
  const song::Song* s = fArr->song();
  if (!s) return out;
  const Value src = s->value().get("pfSrc");  // where the web app linked it from
  std::set<std::string> seen;
  for (auto& t : s->tracks)
    for (auto& c : t.clips) {
      if (c.buf.empty() || !s->wavPath(c.buf).empty() || !seen.insert(c.buf).second) continue;
      const Value n = src.get(c.buf).get("n");
      out.push_back({c.buf, c.name, n.isStr() ? std::string(n.str()) : ""});
    }
  return out;
}

void AppCore::collectSamples() {
  song::Song* s = fArr->song();
  if (!s) return;
  const std::string was = s->path;
  fFrame->cmds.run("project.save");
  if (was.empty() || s->dirty()) return;  // Save as is asking, or saving said what went wrong
  const size_t miss = missingSounds().size();
  std::error_code ec;
  const auto size = fs::file_size(u8(s->path), ec);
  char mb[32];
  std::snprintf(mb, sizeof mb, "%.1f MB", ec ? 0.0 : (double)size / 1e6);
  if (miss) fUi.notify(std::to_string(miss) + (miss > 1 ? " samples are" : " sample is") + " still missing. Use “Find missing samples…” first", 2);
  else fUi.notify("Everything is inside the file, so you can send it (" + std::string(mb) + ")", 1);
}

void AppCore::findMissing() {
  const std::vector<Missing> miss = missingSounds();
  if (miss.empty()) { fUi.notify("Every sample of this song is found", 1); return; }
  std::string t = "Pick the files on your computer. They go into the song.\n";
  for (size_t i = 0; i < miss.size() && i < 8; ++i) t += "• " + (miss[i].file.empty() ? miss[i].clip : miss[i].file) + "\n";
  if (miss.size() > 8) t += "• and " + std::to_string(miss.size() - 8) + " more\n";
  ui::openDialog(fUi, std::to_string(miss.size()) + (miss.size() > 1 ? " samples are" : " sample is") + " not found", t, {"Cancel", "Pick files…"}, [this](int i) {
    if (i == 1) fHost.openFileDialog([this](std::vector<std::string> files) { foundSounds(files); });
  });
}

// each picked file goes to the missing sound with its name; one file for one missing sound always fits
void AppCore::foundSounds(const std::vector<std::string>& paths) {
  song::Song* s = fArr->song();
  if (!s || paths.empty()) return;
  int n = 0;
  std::string err;
  auto miss = missingSounds();
  for (auto& p : paths)
    for (auto& m : miss) {
      const fs::path f = u8(p);
      const bool fits = str(f.filename()) == m.file || str(f.stem()) == m.clip || str(f.filename()) == m.clip || (miss.size() == 1 && paths.size() == 1);
      if (!fits || !s->wavPath(m.buf).empty()) continue;
      files::Pcm a;
      if (files::readAudio(p, a, err) && !s->addAudioAs(m.buf, a.L, a.R, a.sr, err).empty()) ++n;
    }
  if (n) fArr->edited(true);
  const size_t left = missingSounds().size();
  if (!n) fUi.notify(err.empty() ? "None of these files has the name of a missing sample" : "The file could not be read: " + err, 2);
  else fUi.notify(left ? std::to_string(n) + " found, " + std::to_string(left) + " still missing" : "Every sample is found", left ? 2 : 1);
}

void AppCore::tabMenu(int i, float x, float y) {
  if (i < 0 || i >= (int)fTabs.size()) return;
  auto on = [this, i](std::function<void()> f) { return [this, i, f = std::move(f)] { if (switchTab(i)) f(); }; };
  auto run = [this, on](const char* id) { return on([this, id] { fFrame->cmds.run(id); }); };
  ui::MenuItem save{"Save", run("project.save"), "=project.save"}, as{"Save as…", run("project.saveAs"), "=file.saveAs"}, open{"Open project…", run("file.open"), "=file.open"};
  ui::MenuItem others{"Close other tabs", [this, i] { closeOthers(i); }};
  others.disabled = fTabs.size() < 2;
  std::vector<ui::MenuItem> m = {save, as,
                                 {"Save a copy as…", on([this] { saveACopy(); })},
                                 {"Save project to templates…", run("project.saveTemplate")},
                                 {"Open a backup…", on([this] { openBackupMenu(); })},
                                 {"Song info…", on([this] { openSongInfo(); })},
                                 {"Check file…", on([this] { checkFile(); })},
                                 {"Collect all samples", on([this] { collectSamples(); })},
                                 {"Save a copy with all samples…", on([this] { saveACopy(); })},
                                 {"Find missing samples…", on([this] { findMissing(); })},
                                 open,
                                 {"-"},
                                 {"Rename…", [this, i] { renameTab(i); }},
                                 {"Duplicate", [this, i] { duplicateTab(i); }},
                                 {"New project…", [this] { fFrame->cmds.run("project.new"); }},
                                 {"Start screen and templates…", [this] { fFrame->cmds.run("file.start"); }},
                                 {"Project file settings…", [this] { frame::openSettings(fUi, fFrame->prefs, [this](const std::string& id) { fFrame->cmds.run(id); }, "project"); }},
                                 {"-"},
                                 {"Close", [this, i] { closeTab(i); }},
                                 others};
  // the web app's heading and second lines
  const song::Song* here = i == fTab ? fArr->song() : fTabs[i].song.get();
  const std::string file = here ? here->path : fTabs[i].path;
  ui::MenuItem head;
  head.label = fTabs[i].name + (file.empty() ? "" : " · " + str(u8(file).filename()));
  head.head = true;
  m.insert(m.begin(), head);
  const std::pair<const char*, const char*> subs[] = {
      {"Save as…", "choose a folder and name for a .421 song"},
      {"Save a copy as…", "a separate .421; you keep working on this one"},
      {"Save project to templates…", "keep this setup to start new projects from; it shows under Templates"},
      {"Open a backup…", "an earlier save of this song"},
      {"Song info…", "title, artist, key, tags, notes and a cover picture"},
      {"Check file…", "read every part of the song file and check it"},
      {"Collect all samples", "everything inside the song file, so it can be sent"},
      {"Save a copy with all samples…", "a separate .421 with every sample inside"},
      {"Find missing samples…", "samples that were moved or are on another computer"},
      {"Start screen and templates…", "recent projects, templates and a new empty project"}};
  for (auto& it : m) for (auto& [l, t] : subs) if (it.label == l) it.sub = t;
  ui::openMenu(fUi, std::move(m), {x, y});
}

void AppCore::wireTabs() {
  fArr->onTab = [this](int i, ui::ArrangeScreen::TabAct a, SkPoint at, int to) {
    using A = ui::ArrangeScreen::TabAct;
    if (a == A::Pick) switchTab(i);
    else if (a == A::Close) closeTab(i);
    else if (a == A::Rename) renameTab(i);
    else if (a == A::Menu) tabMenu(i, at.x(), at.y());
    else if (a == A::Move) moveTab(i, to);
  };
  auto C = [&](const char* id, const char* title, const char* kw, std::function<void()> run) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = "File"; d.keywords = kw; d.run = std::move(run);
    fFrame->cmds.add(std::move(d));
  };
  C("project.saveCopy", "Save a copy…", "file 421", [this] { saveACopy(); });
  C("project.openBackup", "Open a backup…", "earlier save file", [this] { openBackupMenu(); });
  C("project.checkFile", "Check file…", "damaged checksum repair", [this] { checkFile(); });
  C("project.songInfo", "Song info…", "title artist album key tags notes", [this] { openSongInfo(); });
  C("project.collectSamples", "Collect all samples", "embed inside file send", [this] { collectSamples(); });
  C("project.missingSamples", "Find missing samples…", "locate lost audio", [this] { findMissing(); });
  C("project.duplicate", "Duplicate the song in a new tab", "copy", [this] { duplicateTab(fTab); });
  C("project.rename", "Rename the song…", "name tab", [this] { renameTab(fTab); });
  C("project.close", "Close the song tab", "", [this] { closeTab(fTab); });
  C("project.nextTab", "Next song tab", "switch song", [this] { if (fTabs.size() > 1) switchTab((fTab + 1) % (int)fTabs.size()); });
  if (fArr->song()) noteTab();
  showTabs();
}

}  // namespace fn
