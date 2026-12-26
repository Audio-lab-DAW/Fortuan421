// See set_list.h.
#include "core/set_list.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <filesystem>
#include <set>
#include <thread>

#include "arrange/arrange.h"
#include "clipfx/model.h"
#include "clipfx/panel.h"
#include "clipfx/render.h"
#include "core/app_core.h"
#include "core/parts_live.h"
#include "files/files.h"
#include "frame/frame.h"
#include "frame/store.h"
#include "song/live_play.h"
#include "song/part_macros.h"

namespace fn {
namespace fs = std::filesystem;
using frame::Json;
using song::NextSong;
namespace {

std::string nameOf(const std::string& path) {
  auto s = fs::u8path(path).stem().u8string();
  return std::string(s.begin(), s.end());
}

// on a thread of its own; the browser preview has none: there it is done at once
void away(std::thread& t, std::function<void()> f) {
#ifdef __EMSCRIPTEN__
  f();
#else
  t = std::thread(std::move(f));
#endif
}

// every sound of the song that is made from another one (warped clips, clip devices) lies in a file before the engine gets it
void makeSounds(song::Song& S, song::Engine& eng, const std::string& dir, const std::string& fxDir) {
  std::error_code ec;
  fs::create_directories(dir + "/warp", ec);
  for (const song::Track& t : S.tracks)
    for (const song::Clip& c : t.clips) {
      std::string key;
      if (S.warpJob(c, dir + "/audio", "", key).empty()) continue;
      // `part` files of its own: the song on screen may make the same sound at this moment
      const std::string h = dir + "/warp/" + song::Song::warpName(key), wav = h + ".wav", raw = h + ".next.raw";
      if (!fs::exists(wav, ec)) {
        const auto au = S.audio.find(c.buf);
        const int sr = au != S.audio.end() ? (int)std::lround(au->second.sr) : 48000;
        const double secs = std::strtod(key.c_str() + key.rfind(',') + 1, nullptr);
        const bool ok = eng.runJob(S.warpJob(c, dir + "/audio", raw, key)).find("\"ok\":true") != std::string::npos &&
                        song::Song::warpRawToWav(raw, wav + ".next", secs, sr);
        if (ok) fs::rename(wav + ".next", wav, ec);
        fs::remove(raw, ec);
        if (!ok) continue;  // it plays unwarped, as in the song itself
      }
      S.warpWav[c.id] = wav;
    }
  if (fxDir.empty()) return;
  clipfx::SongHooks h;
  h.song = [&S] { return &S; };
  const auto model = clipfx::makeSongModel(h);
  clipfx::RenderCache cache(*model, fxDir);
  cache.changed(0);
  cache.waitIdle(0);
}

}  // namespace

// the next song on its way to the engine
struct SetList::Prep {
  int song = -1;                                  // its place in the set
  std::string path, part;
  uint32_t no = 0;                                // its number in Live, given when it goes to the engine
  std::unique_ptr<song::Song> own;                // read from its file, or
  song::Song* tab = nullptr;                      // open in a tab already
  std::string kept, name, dir, fxDir, err, audioErr;  // kept: it has unsaved work, read from that copy
  song::NextScene scene;
  std::string autoText;
  std::vector<std::string> autoPids;
  std::thread th;
  std::atomic<bool> done{false};
  bool sent = false;
  ~Prep() { if (th.joinable()) th.join(); }

  // what the engine gets
  void lay(song::Song& S) {
    if (partsLive) S.partsFromOld();
    S.nameParts();
    S.playSides = true;
    S.hearParts(song::LivePlay::partOf(S, part), {});  // the part it starts with has its own Mutes
    scene.scene = S.sceneLive(48000, dir + "/audio");
    scene.dir = dir;
    scene.tempo = S.tempo;
    song::Song::AutoArgs a;
    std::vector<std::string> silent;
    a.pids = &autoPids;
    a.silent = &silent;
    a.live = true;
    const song::PartsAuto parts;  // each part's own mix and Live automation; no macro is in the hand yet
    a.parts = &parts;
    scene.autoList = autoText = S.autoListJson(a);
    S.hearParts("", {});  // it may stand open in a tab and be looked at without Live
  }
};

// names, tempo and parts of songs that were put into the set
struct SetList::Reader {
  std::vector<SetSong> all;
  std::thread th;
  std::atomic<bool> done{false}, stop{false};
  ~Reader() { stop = true; if (th.joinable()) th.join(); }
};

SetList::SetList(AppCore& app) : fA(app) {
  load();
  fA.fArr->onSongDue = [this] { due(); };
}
SetList::~SetList() {
  if (fPrep) fA.fArr->engine().dropNext();
  if (fA.fArr) fA.fArr->onSongDue = nullptr;
}

bool SetList::stillOpen(const song::Song* s) const {
  return s == fA.fArr->song() || std::any_of(fA.fTabs.begin(), fA.fTabs.end(), [&](const AppCore::SongTab& t) { return t.song.get() == s; });
}

// nobody waits for a file that is still being read: it is let go when its thread is done
void SetList::retire(std::unique_ptr<Prep> p) {
  if (p->tab && !stillOpen(p->tab)) p->tab = nullptr;
  if (p->tab && p->tab != fA.fArr->song()) p->tab->playSides = false;
  if (p->th.joinable() && !p->done) fOld.push_back(std::move(p));
}

// ============================================================================================ the list

namespace {
std::string setFile(Host& h) { return h.settingsDir() + "/set-list.json"; }
Json songJson(const SetSong& s) {
  Json j = Json::object(), P = Json::array();
  j.set("path", s.path).set("name", s.name).set("bpm", s.bpm).set("from", s.from).set("onward", s.onward);
  for (const SetPart& p : s.parts) {
    Json q = Json::object();
    q.set("id", p.id).set("name", p.name).set("color", (double)p.color).set("bars", p.bars);
    P.push(std::move(q));
  }
  j.set("parts", std::move(P));
  return j;
}
}  // namespace

void SetList::load() {
  std::string text;
  Json j;
  if (frame::readFile(setFile(fA.fHost), &text)) j = Json::parse(text);
  const auto str = [](const Json& o, const char* k) { const Json* v = o.find(k); return v ? v->str() : std::string(); };
  const auto num = [](const Json& o, const char* k) { const Json* v = o.find(k); return v ? v->num() : 0.0; };
  if (const Json* sets = j.find("sets"))
    for (const Json& q : sets->a) {
      Set s;
      s.name = str(q, "name");
      if (const Json* songs = q.find("songs"))
        for (const Json& e : songs->a) {
          SetSong x;
          x.path = str(e, "path");
          if (x.path.empty()) continue;
          x.name = str(e, "name");
          x.bpm = num(e, "bpm");
          x.from = str(e, "from");
          if (const Json* o = e.find("onward")) x.onward = o->boolean();
          if (const Json* p = e.find("parts"))
            for (const Json& r : p->a) x.parts.push_back({str(r, "id"), str(r, "name"), (SkColor)num(r, "color"), num(r, "bars")});
          s.songs.push_back(std::move(x));
        }
      fSets.push_back(std::move(s));
    }
  if (fSets.empty()) fSets.push_back({"My set", {}});
  fSet = std::min(fSets.size() - 1, (size_t)std::max(0.0, num(j, "set")));
}

void SetList::save() {
  Json j = Json::object(), all = Json::array();
  for (const Set& s : fSets) {
    Json q = Json::object(), L = Json::array();
    for (const SetSong& x : s.songs) L.push(songJson(x));
    q.set("name", s.name).set("songs", std::move(L));
    all.push(std::move(q));
  }
  j.set("set", (double)fSet).set("sets", std::move(all));
  frame::writeFileAtomic(setFile(fA.fHost), j.dump());
}

void SetList::changed() {
  fLooks.clear();
  for (int i = 0; i < (int)songs().size(); ++i) fLooks.push_back((int)look(i));
  if (onChanged) onChanged();
  for (auto& w : watch) w.second();
  ui::ArrangeScreen::LiveNext n;
  if (const int i = fA.fArr->livePlay().on() ? next() : -1; i >= 0) {
    const Look l = look(i);
    n = {songs()[(size_t)i].name, words(i), l == Look::Ready || l == Look::Break || l == Look::Waits, l == Look::Waits || fGo};
    if (n.words.empty()) n.words = "next song";
  }
  fA.fArr->setLiveNext(n);
}

void SetList::add(const std::vector<std::string>& files, int at) {
  std::vector<SetSong>& L = fSets[fSet].songs;
  if (at < 0 || at > (int)L.size()) at = (int)L.size();
  int n = 0;
  for (const std::string& f : files) {
    if (fs::u8path(f).extension() != ".421") continue;
    SetSong s;
    s.path = f;
    s.name = nameOf(f);
    L.insert(L.begin() + at + n++, std::move(s));
  }
  if (!n) { if (!files.empty()) fA.fUi.notify("Only .421 songs go into a set list", 0); return; }
  if (fNow >= at) fNow += n;
  if (fWant >= at) fWant += n;
  save();
  readFacts();
  screenChanged();
  changed();
}

bool SetList::addShown() {
  const song::Song* s = fA.fArr->song();
  if (!s || fA.fNoSong) { fA.fUi.notify("Open a song first", 0); return false; }
  if (s->path.empty()) { fA.fUi.notify("Save the song first: the set list opens songs from their files", 0); return false; }
  add({s->path});
  return true;
}

void SetList::remove(int i) {
  std::vector<SetSong>& L = fSets[fSet].songs;
  if (i < 0 || i >= (int)L.size()) return;
  L.erase(L.begin() + i);
  if (fWant == i) { fWant = -1; fWantPart.clear(); fGo = false; fA.fArr->livePlay().cancel(); }
  else if (fWant > i) --fWant;
  if (fNow == i) fNow = -1; else if (fNow > i) --fNow;
  save();
  screenChanged();
  changed();
}

void SetList::move(int from, int to) {
  std::vector<SetSong>& L = fSets[fSet].songs;
  const int n = (int)L.size();
  if (from < 0 || to < 0 || from >= n || to >= n || from == to) return;
  std::vector<int> order;
  for (int i = 0; i < n; ++i) if (i != from) order.push_back(i);
  order.insert(order.begin() + to, from);
  std::vector<SetSong> v;
  int now = -1, want = -1;
  for (int i : order) {
    if (i == fNow) now = (int)v.size();
    if (i == fWant) want = (int)v.size();
    v.push_back(std::move(L[(size_t)i]));
  }
  L = std::move(v);
  fNow = now;
  fWant = want;
  save();
  changed();
}

void SetList::startWith(int i, const std::string& part) {
  if (i < 0 || i >= (int)songs().size()) return;
  fSets[fSet].songs[(size_t)i].from = part;
  save();
  changed();
}

void SetList::setOnward(int i, bool on) {
  if (i < 0 || i >= (int)songs().size()) return;
  fSets[fSet].songs[(size_t)i].onward = on;
  save();
  frame();
  changed();
}

std::vector<std::string> SetList::names() const {
  std::vector<std::string> v;
  for (const Set& s : fSets) v.push_back(s.name);
  return v;
}

void SetList::pickSet(int i) {
  if (i < 0 || i >= (int)fSets.size() || (size_t)i == fSet) return;
  fSet = (size_t)i;
  fNow = fWant = -1;
  fWantPart.clear();
  fGo = false;
  fA.fArr->livePlay().cancel();
  drop();
  save();
  readFacts();
  screenChanged();
  changed();
}

void SetList::newSet(const std::string& name) {
  fSets.push_back({name, {}});
  pickSet((int)fSets.size() - 1);
}

void SetList::renameSet(const std::string& name) {
  if (name.empty()) return;
  fSets[fSet].name = name;
  save();
  changed();
}

void SetList::removeSet() {
  if (fSets.size() == 1) { fSets.push_back({"My set", {}}); }
  const size_t gone = fSet;
  pickSet(gone ? (int)gone - 1 : 1);
  fSets.erase(fSets.begin() + (long)gone);
  if (fSet > gone) --fSet;
  save();
  changed();
}

// ============================================================================================ what is in the songs

void SetList::facts(SetSong& s, const void* song) const {
  const song::Song& S = *(const song::Song*)song;
  s.missing = false;
  s.name = S.name.empty() ? nameOf(s.path) : S.name;
  s.bpm = S.bpm;
  s.parts.clear();
  for (int i : S.partOrder()) {
    const song::Section& x = S.sections[(size_t)i];
    s.parts.push_back({x.id, x.name, x.color, x.len / std::max(0.25, S.sigs.pos(x.start + 1e-6).len)});
  }
}

void SetList::readFacts() {
  if (fReader) { fReader->stop = true; fOldReaders.push_back(std::move(fReader)); }
  auto r = std::make_unique<Reader>();
  std::error_code ec;
  for (SetSong& s : fSets[fSet].songs) {
    s.missing = !fs::exists(fs::u8path(s.path), ec);
    if (!s.missing && s.bpm <= 0) r->all.push_back(s);
  }
  if (r->all.empty()) return;
  Reader* q = r.get();
  fReader = std::move(r);
  away(q->th, [this, q] {
    for (SetSong& s : q->all) {
      if (q->stop) break;
      song::Song S;
      std::string err;
      if (!S.open(s.path, err)) { s.missing = true; continue; }
      if (partsLive) S.partsFromOld();
      S.nameParts();
      facts(s, &S);
    }
    q->done = true;
    fA.fHost.wakeFromThread();
  });
}

void SetList::screenChanged() {
  std::vector<SetSong>& L = fSets[fSet].songs;
  song::Song* s = fA.fNoSong ? nullptr : fA.fArr->song();
  const std::string path = s ? s->path : "";
  int now = -1;
  if (!path.empty()) {
    if (fNow >= 0 && fNow < (int)L.size() && L[(size_t)fNow].path == path) now = fNow;
    for (int i = 0; now < 0 && i < (int)L.size(); ++i) if (L[(size_t)i].path == path) now = i;
  }
  bool other = now != fNow;
  fNow = now;
  if (fPrep && s && fPrep->tab == s) drop();  // it was opened by hand
  if (now >= 0) {
    SetSong was = L[(size_t)now];
    s->nameParts();
    facts(L[(size_t)now], s);
    const SetSong& is = L[(size_t)now];
    bool same = was.name == is.name && was.bpm == is.bpm && was.parts.size() == is.parts.size();
    for (size_t i = 0; same && i < is.parts.size(); ++i)
      same = was.parts[i].id == is.parts[i].id && was.parts[i].name == is.parts[i].name && was.parts[i].color == is.parts[i].color && was.parts[i].bars == is.parts[i].bars;
    if (!same) { save(); other = true; }
  }
  if (other) changed();
}

// ============================================================================================ the show

int SetList::next() const {
  const int n = (int)songs().size();
  if (fWant >= 0 && fWant < n) return fWant;
  if (fNow < 0) return -1;
  for (int i = fNow + 1; i < n; ++i) if (!songs()[(size_t)i].missing) return i;
  return -1;
}

std::string SetList::nextPart() const {
  if (fWant >= 0 && !fWantPart.empty()) return fWantPart;
  const int i = next();
  return i >= 0 ? songs()[(size_t)i].from : "";
}

bool SetList::recording() const { return fA.fFiles2 && fA.fFiles2->recording(); }

void SetList::play(int i, const std::string& part) {
  if (i < 0 || i >= (int)songs().size()) return;
  const SetSong& s = songs()[(size_t)i];
  song::LivePlay& L = fA.fArr->livePlay();
  const std::string from = part.empty() ? s.from : part;
  if (i == fNow) {  // the song on screen: its parts, as in the row above the ruler
    song::Song* S = fA.fArr->song();
    S->nameParts();
    std::string id = S->partById(from) >= 0 ? from : "";
    if (const auto o = S->partOrder(); id.empty() && !o.empty()) id = S->sections[(size_t)o[0]].id;
    if (!id.empty()) L.launch(id, fA.fArr->beatNow());
    else { L.setOn(true, 0); if (!fA.fArr->playing()) fA.fArr->play(0); }
    return;
  }
  if (recording()) { fA.fUi.notify("Stop the recording first (F9)", 2); return; }
  if (!L.on() || !fA.fArr->playing()) { breakTo(i, from); return; }
  if (fGo && fWant == i && nextPart() == from) {  // the same click again
    fGo = fAsked = false;
    fWant = -1;
    fWantPart.clear();
    L.cancel();
    changed();
    return;
  }
  L.cancel();
  fWant = i;
  fWantPart = from;
  fGo = true;
  fAsked = false;
  prepare(i, from);
  frame();
  changed();
}

void SetList::step(int dir) {
  const int n = (int)songs().size();
  if (!n) { fA.fUi.notify("The set list is empty", 0); return; }
  if (fGo) { play(next(), nextPart()); return; }  // a song waits: it does not any more
  const int to = fNow < 0 ? 0 : dir > 0 ? next() : fNow + dir;
  if (to < 0 || to >= n) { fA.fUi.notify(dir > 0 ? "That was the last song of the set" : "That is the first song of the set", 0); return; }
  play(to);
}

void SetList::drop() {
  if (!fPrep) return;
  if (fPrep->sent) fA.fArr->engine().dropNext();
  retire(std::move(fPrep));
  fAsked = false;
  fA.fArr->livePlay().songNext(0);
}

void SetList::prepare(int i, const std::string& part) {
  const SetSong& s = songs()[(size_t)i];
  if (fPrep && fPrep->path == s.path && fPrep->part == part) { fPrep->song = i; return; }
  drop();
  auto p = std::make_unique<Prep>();
  p->song = i;
  p->path = s.path;
  p->part = part;
  p->dir = fA.fArr->workDir();
  if (const auto fx = clipfx::lastInstalled().lock()) p->fxDir = fx->cache().dir();
  std::string file = s.path;
  for (AppCore::SongTab& t : fA.fTabs) {
    if (t.path != s.path && !(t.song && t.song->path == s.path)) continue;
    if (&t == &fA.fTabs[(size_t)fA.fTab]) continue;
    if (t.song) p->tab = t.song.get();
    else { bool kept = false; file = fA.tabFile(t, kept); if (kept) p->kept = t.kept; }
  }
  Prep* q = p.get();
  fPrep = std::move(p);
  if (q->tab) {  // its sounds are made already
    q->lay(*q->tab);
    q->done = true;
    sent();
    return;
  }
  away(q->th, [this, q, file] {
    std::error_code ec;
    if (file.empty() || !fs::exists(fs::u8path(file), ec)) q->err = "is not there any more";
    else q->own = fA.fArr->read(file, q->err, q->audioErr);
    if (q->own) {
      if (partsLive) q->own->partsFromOld();
      makeSounds(*q->own, fA.fArr->engine(), q->dir, q->fxDir);
      q->lay(*q->own);
    }
    q->done = true;
    fA.fHost.wakeFromThread();
  });
}

// it is read: to the engine
void SetList::sent() {
  Prep& p = *fPrep;
  if (p.th.joinable()) p.th.join();
  p.sent = true;
  SetSong& s = fSets[fSet].songs[(size_t)p.song];
  song::Song* S = p.tab ? p.tab : p.own.get();
  if (!S) {
    s.missing = true;
    fA.fUi.notify("“" + s.name + "” " + p.err, 3);
    fGo = fAsked = false;
    fWant = -1;
    fWantPart.clear();
    drop();
    changed();
    return;
  }
  if (!p.audioErr.empty()) fA.fUi.notify("Some audio of “" + s.name + "” could not be read: " + p.audioErr, 2);
  if (p.own) {
    p.own->path = p.path;
    if (!p.kept.empty()) { p.own->keepId = p.kept; p.own->setUnsaved(); p.own->keepSeq = p.own->keepMark(); }
  }
  facts(s, S);
  p.no = fA.fArr->livePlay().songNumber();
  p.scene.start = song::LivePlay::startOf(*S, p.part, p.no);
  fA.fArr->engine().prepareNext(p.scene);
  p.scene.scene = {};  // the engine has it
}

SetList::Look SetList::look(int i) const {
  if (i < 0 || i >= (int)songs().size()) return Look::Rest;
  if (songs()[(size_t)i].missing) return Look::Missing;
  if (i == fNow) return Look::Now;
  if (!fPrep || fPrep->song != i || i != next()) return Look::Rest;
  const NextSong n = fPrep->sent ? fA.fArr->engine().nextSong() : NextSong{NextSong::Loading};
  if (n.state == NextSong::Failed && !n.again) return fA.fArr->livePlay().songWaits() ? Look::Waits : Look::Break;
  if (n.state != NextSong::Ready && n.state != NextSong::Taken) return Look::Loading;
  return fA.fArr->livePlay().songComes() ? Look::Waits : Look::Ready;
}

std::string SetList::words(int i) const {
  const song::LivePlay& L = fA.fArr->livePlay();
  switch (look(i)) {
    case Look::Now: return fA.fArr->playing() ? "plays" : "on screen";
    case Look::Loading: return fGo ? "loading, then it takes over" : "loading";
    case Look::Ready: return "ready";
    case Look::Missing: return "the file is not there";
    case Look::Break: return fA.fArr->engine().nextSong().shares ? "same plug-ins: a short stop" : "a short stop";
    case Look::Waits: {
      if (!L.songWaits()) return "follows by itself";
      const std::string w = L.when();
      return w == "beat" ? "on the next beat" : w == "end" ? "when this part ends" : w == "now" ? "now" : "on the next bar";
    }
    default: return "";
  }
}

bool SetList::busy() const {
  return fReader || (fPrep && (!fPrep->sent || fA.fArr->engine().nextSong().state == NextSong::Loading));
}

void SetList::frame() {
  std::erase_if(fOld, [](const auto& p) { return p->done.load(); });
  std::erase_if(fOldReaders, [](const auto& r) { return r->done.load(); });
  if (fReader && fReader->done) {
    for (const SetSong& r : fReader->all)
      for (SetSong& s : fSets[fSet].songs)
        if (s.path == r.path) { s.name = r.name; s.bpm = r.bpm; s.parts = r.parts; s.missing = r.missing; }
    fReader.reset();
    save();
    changed();
  }
  if (!fA.fArr->song() || (!fPrep && songs().empty())) return;
  song::LivePlay& L = fA.fArr->livePlay();
  song::Engine& E = fA.fArr->engine();
  const double now = fA.fUi.now();
  if (fPrep && fPrep->tab && !stillOpen(fPrep->tab)) drop();  // its tab was closed: it is read from its file
  if (fPrep && !fPrep->sent && fPrep->done) sent();
  NextSong n;
  if (fPrep && fPrep->sent) {
    n = E.nextSong();
    if (n.id != fPrep->no) n = {};
    if (n.state == NextSong::Taken) { takeOver(); return; }
    if (n.state == NextSong::Failed && n.again) {  // the sound card runs at another rate now
      const int i = fPrep->song;
      const std::string part = fPrep->part;
      drop();
      prepare(i, part);
      n = {};
    }
  }
  if (L.on() != fLive) { fLive = L.on(); changed(); }
  if (!L.on()) {
    if (fPrep) { fGo = fAsked = fDue = false; fWant = -1; fWantPart.clear(); drop(); changed(); }
    return;
  }
  if (fDue) {  // the song came to rest. Made ready, the next one plays already and is there in a moment; else it is opened now
    if ((n.state != NextSong::Ready && n.state != NextSong::Loading) || now - fDueAt > 1.2 || now < fDueAt) {
      const int i = next();
      const std::string part = nextPart();
      if (i >= 0) breakTo(i, part);
      else { fDue = false; fA.fArr->stop(); }
    } else fA.fArr->frames();
    return;
  }
  const int to = next();
  if (to >= 0 && (fGo || fNow >= 0) && (fGo || now - fSince > 1.5 || now < fSince)) prepare(to, nextPart());
  else if (to < 0) drop();
  const bool can = fPrep && fPrep->sent && (n.state == NextSong::Ready || n.state == NextSong::Failed);
  L.setThrough(fNow >= 0 && songs()[(size_t)fNow].onward && !recording(), to >= 0);
  L.songNext(can ? fPrep->no : 0);
  if (fGo && !fAsked) {
    if (!L.waiting().empty() || !fA.fArr->playing()) { fGo = false; fWant = -1; fWantPart.clear(); }  // a part of this song was chosen meanwhile
    else if (can) fAsked = L.launchSong(fPrep->no);
  } else if (fGo && !L.songWaits()) { fGo = fAsked = false; fWant = -1; fWantPart.clear(); }
  std::vector<int> looks;
  for (int i = 0; i < (int)songs().size(); ++i) looks.push_back((int)look(i));
  if (looks != fLooks) changed();
}

void SetList::due() {
  fDue = true;
  fDueAt = fA.fUi.now();
  fA.fArr->frames();
}

// The engine plays it: on the screen too. The song before stays in its tab; when the set opened it and nothing was changed in
// it, its tab goes
void SetList::takeOver() {
  std::unique_ptr<Prep> p = std::move(fPrep);
  const int i = p->song;
  ui::ArrangeScreen::Adopted a;
  a.part = p->part;
  a.number = p->no;
  a.autoText = std::move(p->autoText);
  a.autoPids = std::move(p->autoPids);
  fGo = fAsked = fDue = false;
  fWant = -1;
  fWantPart.clear();
  fSince = fA.fUi.now();
  fA.fArr->engine().nextShown();
  fNow = i;
  fA.showSetSong(std::move(p->own), p->tab, &a);
  screenChanged();
  changed();
}

// the usual way: the song that plays stops, the next one is opened and starts
void SetList::breakTo(int i, const std::string& part) {
  const SetSong s = songs()[(size_t)i];
  fGo = fAsked = fDue = false;
  fWant = -1;
  fWantPart.clear();
  std::unique_ptr<Prep> p = std::move(fPrep);
  if (p) {
    if (p->sent) fA.fArr->engine().dropNext();
    if (p->path != s.path) retire(std::move(p));
    else if (p->th.joinable()) p->th.join();
  }
  if (fA.fArr->playing()) fA.fArr->stop();
  std::string err;
  std::unique_ptr<song::Song> own = p ? std::move(p->own) : nullptr;
  if (own) own->path = s.path;
  if (own && !p->kept.empty()) { own->keepId = p->kept; own->setUnsaved(); own->keepSeq = own->keepMark(); }
  if (!fA.openSetSong(s.path, std::move(own), err)) {
    fSets[fSet].songs[(size_t)i].missing = !fs::exists(fs::u8path(s.path));
    if (!err.empty()) fA.fUi.notify("“" + s.name + "” " + err, 3);
    changed();
    return;
  }
  fNow = i;
  fSince = fA.fUi.now();
  screenChanged();
  play(i, part);
  changed();
}

}  // namespace fn
