// Fortuan Native: the Time Machine's side of the app. When a version is made, going back to one, and the versions inside the
// song file: a .421 carries its versions with it (history/index.json, as the web app wrote it), so they are there on another
// computer too. Each open song's versions are listed under its file, a never-saved one under its autosave name.
#include <chrono>
#include <cstdio>
#include <ctime>
#include <filesystem>

#include "core/app_core.h"
#include "arrange/live_icons.h"
#include "devices/gauge.h"
#include "json.h"

namespace fn {
namespace fs = std::filesystem;
namespace {
double wall() { return std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count(); }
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

bool parseVersion(const std::string& data, fm::Value& song) {  // data = the song's file on line one, then the song as text
  const size_t nl = data.find('\n');
  std::string err;
  return nl != std::string::npos && fm::json::read(std::string_view(data).substr(nl + 1), song, err) && song.isObj();
}
}  // namespace

void AppCore::wireVersions() {
  fFrame->keepVersion = [this] {
    return keepVersion("manual", "Snapshot " + clockNow());
  };
  fFrame->timeMachineFor = [this] {
    frame::TimeMachineHooks h;
    song::Song* s = fArr->song();
    if (!s) return h;
    takeFileVersions(*s);
    h.song = versionsKey(*s);
    h.name = s->name;
    h.pending = [this] { song::Song* s = fArr->song(); return s && s->dirty() && s->versionSeq != s->store().seq(); };
    h.moved = [this] { fArr->historyButton()->turn(); };
    h.snapNow = [this] { if (fFrame->keepVersion()) fUi.notify("Snapshot saved", 1); };
    h.restore = [this](const frame::Snapshot& v, const std::string& d) { goBack(v, d); };
    h.copy = [this](const frame::Snapshot& v, const std::string& d) { openVersion(v, d); };
    return h;
  };
  fFrame->timeMachine.fetch = [this](const frame::Snapshot& v, std::string* data) {
    const song::Song* s = fArr->song();
    fm::Value w;
    if (!s || !s->versionSong(v.node, w)) return false;
    *data = s->path + "\n" + fm::json::toText(w);
    return true;
  };
  song::Song::versionsForFile = [this](const song::Song& s, bool saving, fm::pf::History& h) { return versionsForFile(s, saving, h); };
}

std::string AppCore::versionsKey(song::Song& s) { return s.path.empty() ? "unsaved: " + giveKeepId(s) : s.path; }

// another song is on screen; `back` = a tab that was open already
void AppCore::songOpened(bool back) {
  song::Song* s = fArr->song();
  fSnapT = fVersionDue = -1;
  fSeenSeq = fSaveSeq = ~0ull;
  fVersionsOf.clear();
  dev::gauges().clear();  // the measuring devices start again with the song
  fArr->engine().measureReset("*");
  if (!s || s->empty() || !fFrame->prefs.flag("project.timeMachine")) return;
  if (!back && s->versionSeq == ~0ull) { keepVersion("open", ""); return; }
  takeFileVersions(*s);
  fVersionsOf = versionsKey(*s);
  fHadFile = !s->path.empty();
}

void AppCore::versionLeave() {
  song::Song* s = fArr->song();
  if (!s || s->empty() || !s->dirty() || fArr->playing() || fFiles2->recording() || !fFrame->prefs.flag("project.timeMachine")) return;
  if (s->versionSeq != s->store().seq()) keepVersion("auto", "");
}

void AppCore::takeFileVersions(song::Song& s) {
  if (s.versionsRead) return;
  s.versionsRead = true;
  std::vector<frame::Snapshot> found;
  std::vector<std::string> parents;
  std::string now;
  double nowT = -1;
  for (auto& v : s.fileVersions()) {
    frame::Snapshot q;
    q.node = v.id;
    q.time = v.time;
    q.kind = v.kind == "named" ? "manual" : v.kind == "save" || v.kind == "open" || v.kind == "before" ? v.kind : "auto";
    q.label = !v.label.empty() ? v.label : v.kind == "undo" ? "Undo step" : v.kind == "branch" ? "Undone steps (a branch)" : "";
    q.name = s.name;
    q.fav = v.fav;
    q.stars = v.stars;
    q.tracks = v.tracks; q.clips = v.clips; q.notes = v.notes; q.bpm = v.bpm;
    q.earlier = v.id.rfind("nv-", 0) != 0;
    if (v.now && v.time >= nowT) { now = v.id; nowT = v.time; }
    found.push_back(std::move(q));
    parents.push_back(v.parent);
  }
  if (!found.empty())
    fFrame->timeMachine.takeIn(versionsKey(s), std::move(found), parents, now, frame::TimeMachine::songHash("\n" + fm::json::toText(s.value())));
}

// the list for the song file, and with `saving` the version this save itself is. True = some data came from the settings folder.
bool AppCore::versionsForFile(const song::Song& cs, bool saving, fm::pf::History& h) {
  song::Song& s = const_cast<song::Song&>(cs);  // only its autosave name may be given here
  fSaveSeq = ~0ull;
  if (!s.versionsRead || !fFrame->prefs.flag("project.timeMachine")) return false;  // the ones in the file stay as they are
  auto& tm = fFrame->timeMachine;
  bool loaded = false;
  std::string head;
  std::map<int, std::string> nodes;
  const auto list = tm.listOf(versionsKey(s));
  for (auto& v : list) nodes[v.id] = v.node;
  h.allVersions = true;
  for (auto& v : list) {
    fm::pf::History::Version o;
    o.id = v.node;
    if (auto up = nodes.find(v.parent); up != nodes.end()) o.parent = up->second;
    o.kind = v.kind == "manual" ? "named" : v.kind;
    o.label = v.label;
    o.time = v.time;
    o.fav = v.fav;
    o.stars = v.stars;
    if (v.head) head = v.node;
    if (s.holdsVersion(v.node)) s.versionSong(v.node, o.root);
    else if (!s.versionInFile(v.node)) {
      std::string data;
      if (v.away || !tm.read(v.id, &data) || !parseVersion(data, o.root)) o.root = fm::Value();
      else loaded = true;
    }
    h.versions.push_back(std::move(o));
  }
  if (saving && &s == fArr->song() && s.versionSeq != s.store().seq()) {
    fm::pf::History::Version o;
    fSaveTime = wall();
    fSaveSeq = s.store().seq();
    char b[32];
    std::snprintf(b, sizeof b, "nv-%llx-save", (unsigned long long)(fSaveTime * 1000));
    o.id = fSaveNode = b;
    o.parent = head;
    o.kind = "save";
    o.time = fSaveTime;
    o.root = s.value();
    h.versions.push_back(std::move(o));
  }
  return loaded;
}

// a save without the history (Settings > Project): versions that are only in the old file get their own copy first
void AppCore::versionsOutOfFile() {
  song::Song* s = fArr->song();
  if (!s || song::Song::undoInFile || !s->versionsRead) return;
  auto& tm = fFrame->timeMachine;
  for (auto& v : tm.listOf(versionsKey(*s))) {
    std::string data;
    if (v.away && tm.read(v.id, &data)) tm.store(v.id, data);
  }
}

// one more version of the open song (nothing new when it did not change since the last one)
bool AppCore::keepVersion(const std::string& kind, const std::string& label) {
  song::Song* s = fArr->song();
  if (!s || s->empty()) return false;
  frame::Snapshot v;
  v.kind = kind;
  v.label = label;
  takeFileVersions(*s);
  v.song = fVersionsOf = versionsKey(*s);
  fHadFile = !s->path.empty();
  v.name = s->name;
  v.tracks = (int)s->tracks.size();
  v.bpm = s->bpm;
  for (auto& t : s->tracks)
    for (auto& c : t.clips) { ++v.clips; v.notes += (int)c.notes.size(); }
  const uint64_t seq = s->store().seq();
  double at = wall();
  if (kind == "save" && fSaveSeq == seq) { v.node = fSaveNode; at = fSaveTime; }  // this one is in the file already
  fSaveSeq = ~0ull;
  const frame::Snapshot k = fFrame->timeMachine.add(v, fFrame->snapshotProject(), at);
  if (!k.node.empty() && !s->versionInFile(k.node)) s->holdVersion(k.node, s->value());
  fSnapT = -1;
  s->versionSeq = seq;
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
  if (seq == s->versionSeq) { fSnapT = -1; return; }
  if (seq != fSeenSeq) {
    fSeenSeq = seq;
    fSeenT = t;
    if (fSnapT < 0) fSnapT = t;
  }
  if (!fArr->playing() && !fFiles2->recording() && (t - fSeenT >= 5 || t - fSnapT >= 45)) keepVersion("auto", "");
  else fVersionDue = t + 5;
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
  s->versionSeq = fSeenSeq = s->store().seq();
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
