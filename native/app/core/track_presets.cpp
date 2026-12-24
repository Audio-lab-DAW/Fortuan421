// Fortuan Native: your own presets (track_presets.h).
#include "core/track_presets.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <set>

#include "clips/clips.h"
#include "core/app_core.h"
#include "core/templates.h"
#include "devices/track_pick.h"
#include "edits.h"

namespace fn::trackpresets {
namespace fs = std::filesystem;
using fm::Value;

namespace {
fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

std::string safeName(std::string s) {
  while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
  while (!s.empty() && s.front() == ' ') s.erase(s.begin());
  for (char& c : s) if (std::string("/\\:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32) c = '-';
  return s;
}

void eachId(const Value& v, std::vector<std::string>& out) {
  if (v.isArr()) for (size_t i = 0; i < v.size(); ++i) eachId(v.at(i), out);
  else if (const fm::ObjRep* o = v.obj()) {
    if (v.get("id").isStr()) out.push_back(text(v.get("id")));
    for (uint32_t i = 0; i < o->size(); ++i) eachId(o->valAt(i), out);
  }
}

struct TempDir {  // the preset song's sounds as wav files, gone afterwards
  fs::path p;
  explicit TempDir(const fs::path& at) : p(at / u8("tmp" + fm::edits::newId())) { std::error_code ec; fs::create_directories(p, ec); }
  ~TempDir() { std::error_code ec; fs::remove_all(p, ec); }
};

bool write(const song::Song& from, const Value& root, const std::string& name, const fs::path& file, std::string& err) {
  std::error_code ec;
  fs::create_directories(file.parent_path(), ec);
  TempDir tmp(file.parent_path());
  song::Song s;
  if (!s.openValue(from.withPlugStates(root), name)) { err = "the preset could not be made"; return false; }
  if (s.writeAudio(str(tmp.p), err) < 0) return false;
  return tpl::copySounds(from, s, root, err) && s.saveCopy(str(file), err, false);
}

bool on(const Value& v) { return v.boolean() || (v.tag() == Value::Num && v.num() != 0); }

void eachText(const Value& v, const std::function<void(const std::string&)>& f) {
  if (v.isStr()) f(text(v));
  else if (v.isArr()) for (size_t i = 0; i < v.size(); ++i) eachText(v.at(i), f);
  else if (const fm::ObjRep* o = v.obj()) for (uint32_t i = 0; i < o->size(); ++i) eachText(o->valAt(i), f);
}

// the song's tracks that are asked for (none named = all); a group brings its tracks, and what comes without its group
// stands alone
Value pick(const Value& T, const std::vector<std::string>& only) {
  if (only.empty()) return T;
  std::set<std::string> in;
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    const std::string id = text(t.get("id")), grp = text(t.get("grp"));
    const bool named = std::find(only.begin(), only.end(), id) != only.end();
    if (!named && (grp.empty() || !in.count(grp))) continue;
    in.insert(id);
    if (!grp.empty() && !in.count(grp)) t = fm::objWithout(t, fm::key("grp"));
    out.push_back(t);
  }
  return fm::makeArr(std::move(out));
}

// the song, and of its sounds the ones `T` plays as wav files
bool read(song::Song& s, const std::string& file, const TempDir& tmp, const std::vector<std::string>& only, Value& T, std::string& err) {
  err.clear();
  if (!s.open(file, err)) return false;
  T = pick(s.value().get("tracks"), only);
  std::set<std::string> used;
  eachText(T, [&](const std::string& x) { if (s.audio.count(x)) used.insert(x); });
  s.writeAudio(str(tmp.p), err, [&](const std::string& id) { return used.count(id) > 0; });
  return err.empty();
}

// what a track of another song says about tracks that did not come along: its sends go to the returns of the same name,
// a sidechain listens to the track of the same name, or to none
std::vector<Value> settle(const song::Song& into, Value T, const Value& names, const std::vector<std::pair<std::string, std::string>>& map) {
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    for (const char* k : {"sends", "sendPre"}) {
      Value S = t.get(k), keep = fm::emptyObj();
      const fm::ObjRep* o = S.obj();
      if (!o) continue;
      for (uint32_t q = 0; q < o->size(); ++q) {
        const std::string id = fm::keyText(o->keyAt(q)), name = text(names.get(id));
        std::string to;
        for (auto& r : into.tracks) if (r.kind == "return" && (r.id == id || (to.empty() && !name.empty() && r.name == name))) to = r.id;
        for (auto& [a, b] : map) if (b == id) to = id;  // a return that came along
        if (!to.empty()) keep = fm::objWith(keep, fm::key(to), o->valAt(q));
      }
      t = with(t, k, keep);
    }
    std::vector<Value> fx;
    Value F = t.get("fx");
    for (size_t q = 0; q < F.size(); ++q) {
      Value f = F.at(q);
      const std::string src = dev::sidechainOf(f);
      bool inside = src.empty();
      for (auto& [a, b] : map) inside = inside || b == src;
      if (!inside) {
        std::string to;
        const std::string name = text(names.get(src));
        for (auto& r : into.tracks) if (to.empty() && !name.empty() && r.name == name) to = r.id;
        Value p = f.get("p");
        if (p.get("sc").get("src").isStr()) p = with(p, "sc", with(p.get("sc"), "src", Value::str(to)));
        if (p.get("src").isStr()) p = with(p, "src", Value::str(to));
        f = with(f, "p", p);
      }
      fx.push_back(f);
    }
    if (F.isArr()) t = with(t, "fx", fm::makeArr(std::move(fx)));
    out.push_back(t);
  }
  return out;
}

std::vector<std::pair<std::string, std::string>> newIds(const Value& T) {
  std::vector<std::string> ids;
  eachId(T, ids);
  std::vector<std::pair<std::string, std::string>> map;
  for (auto& id : ids) map.push_back({id, "p" + fm::edits::newId()});
  return map;
}
}  // namespace

Value reId(const Value& v, const std::vector<std::pair<std::string, std::string>>& map) {
  auto swap = [&](const std::string& s) {
    std::string out, word;
    auto end = [&] {
      for (auto& [a, b] : map) if (a == word) { word = b; break; }
      out += word;
      word.clear();
    };
    for (char c : s) {
      if (std::isalnum((unsigned char)c) || c == '_' || c == '-') { word += c; continue; }
      end();
      out += c;
    }
    end();
    return out;
  };
  if (v.isStr()) { const std::string s = text(v), t = swap(s); return s == t ? v : Value::str(t); }
  if (v.isArr()) {
    std::vector<Value> out;
    for (size_t i = 0; i < v.size(); ++i) out.push_back(reId(v.at(i), map));
    return fm::makeArr(std::move(out));
  }
  if (const fm::ObjRep* o = v.obj()) {
    fm::ObjBuilder b;
    for (uint32_t i = 0; i < o->size(); ++i) {
      const std::string& k = fm::keyText(o->keyAt(i));
      const Value& x = o->valAt(i);
      if (k == "name") b.set(o->keyAt(i), x);
      else if (k == "p" && x.isObj()) {  // a device's settings: their short names stay, a track they point at (sidechain) follows
        Value P = x;
        for (uint32_t q = 0; q < x.obj()->size(); ++q)
          if (x.obj()->valAt(q).isStr()) P = fm::objWith(P, x.obj()->keyAt(q), reId(x.obj()->valAt(q), map));
        if (x.get("sc").get("src").isStr()) P = with(P, "sc", with(x.get("sc"), "src", reId(x.get("sc").get("src"), map)));
        b.set(o->keyAt(i), P);
      } else b.set(fm::key(swap(k)), reId(x, map));
    }
    return b.build();
  }
  return v;
}

bool saveTrack(const song::Song& s, int track, const std::string& file, std::string& err) {
  Value T = s.value().get("tracks");
  if (track < 0 || track >= (int)T.size()) { err = "no track is selected"; return false; }
  std::set<std::string> in = {text(T.at(track).get("id"))};
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    if ((int)i != track && !in.count(text(t.get("grp")))) continue;
    in.insert(text(t.get("id")));
    t = with(t, "clips", fm::makeArr({}));
    if ((int)i == track) t = fm::objWithout(t, fm::key("grp"));
    out.push_back(with(with(t, "mute", Value::boolean(false)), "solo", Value::boolean(false)));
  }
  Value names = fm::emptyObj();
  for (auto& t : s.tracks) names = fm::objWith(names, fm::key(t.id), Value::str(t.name));
  Value root = with(with(with(fm::emptyObj(), "bpm", Value::num(s.bpm)), "tracks", fm::makeArr(std::move(out))), "trackNames", names);
  return write(s, root, s.tracks[track].name, u8(file), err);
}

std::vector<Value> loadTracks(song::Song& into, const std::string& file, const std::string& tempDir, std::string& err) {
  TempDir tmp(u8(tempDir));
  song::Song p;
  Value T;
  if (!read(p, file, tmp, {}, T, err)) return {};
  if (!tpl::copySounds(p, into, T, err)) return {};
  const auto map = newIds(T);
  return settle(into, reId(T, map), p.value().get("trackNames"), map);
}

std::vector<Value> loadSongTracks(song::Song& into, const std::string& file, const std::vector<std::string>& only, const std::string& tempDir, std::string& err) {
  TempDir tmp(u8(tempDir));
  song::Song p;
  Value T;
  if (!read(p, file, tmp, only, T, err)) return {};
  if (T.size() == 0) { err = "it has no such track any more"; return {}; }
  if (!tpl::copySounds(p, into, T, err)) return {};
  Value names = fm::emptyObj();  // every track of that song by its id: what stayed behind is found here by its name
  for (auto& t : p.tracks) names = fm::objWith(names, fm::key(t.id), Value::str(t.name));
  const auto map = newIds(T);
  std::vector<Value> out = settle(into, reId(T, map), names, map);
  auto came = [&](const std::string& id) { for (auto& [a, b] : map) if (b == id) return true; return false; };
  const double k = p.bpm > 0 && into.bpm > 0 ? into.bpm / p.bpm : 1;
  for (Value& t : out) {
    t = with(t, "solo", Value::boolean(false));
    for (const char* key : {"out", "vca"})  // an output or a VCA that stayed behind: the track goes to the master, by itself
      if (const std::string to = text(t.get(key)); !to.empty() && to != "master" && !came(to)) t = fm::objWithout(t, fm::key(key));
    if (std::fabs(k - 1) < 1e-9) continue;
    std::vector<Value> clips;
    const Value C = t.get("clips");
    for (size_t i = 0; i < C.size(); ++i) {  // audio at its own speed: as long in seconds as it was
      Value c = C.at(i);
      if (c.get("buf").isStr() && !on(c.get("warp").get("on")))
        for (const char* f : {"len", "off", "fi", "fo", "rgL"})
          if (c.get(f).tag() == Value::Num) c = with(c, f, Value::num(c.get(f).num() * k));
      clips.push_back(c);
    }
    if (C.isArr()) t = with(t, "clips", fm::makeArr(std::move(clips)));
  }
  return out;
}

namespace {
fs::path root(AppCore& app) { return u8(app.host().settingsDir()) / "presets"; }
std::vector<std::string> namesIn(const fs::path& dir) {
  std::vector<std::string> v;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(dir, ec)) if (e.path().extension() == ".421") v.push_back(str(e.path().stem()));
  std::sort(v.begin(), v.end());
  return v;
}

// asks for a name, then writes; an existing one is only replaced after a yes
void ask(AppCore& app, const std::string& title, const std::string& first, const fs::path& dir, std::function<bool(const fs::path&, std::string&)> write) {
  AppCore* ap = &app;
  ui::askText(app.ui(), title, first, [=](const std::string& typed) {
    const std::string name = safeName(typed);
    if (name.empty()) return;
    const fs::path file = dir / u8(name + ".421");
    auto go = [=] {
      std::string err;
      if (!write(file, err)) { ap->ui().notify("The preset could not be saved: " + err, 3); return; }
      ap->ui().notify("Saved the preset “" + name + "”", 1);
    };
    std::error_code ec;
    if (!fs::exists(file, ec)) { go(); return; }
    ui::openDialog(ap->ui(), "Replace the preset “" + name + "”?", "You have one with this name already.", {"Cancel", "Replace"}, [go](int i) { if (i == 1) go(); });
  });
}

void drop(AppCore& app, const fs::path& file) {
  ui::openDialog(app.ui(), "Delete the preset “" + str(file.stem()) + "”?", "Songs that use it keep their sound.", {"Cancel", "Delete"}, [file](int i) {
    std::error_code ec;
    if (i == 1) fs::remove(file, ec);
  });
}

}  // namespace

void add(AppCore& app, const std::string& file) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A->song();
  if (!S) return;
  std::string err;
  std::vector<Value> got = loadTracks(*S, file, str(root(app)), err);
  if (got.empty()) { app.ui().notify("The track preset could not be read: " + err, 3); return; }
  // after the selected track (after its whole group when it is a group or inside one), before the returns
  int at = (int)S->tracks.size();
  while (at > 0 && S->tracks[at - 1].kind == "return") --at;
  if (A->selTrack >= 0 && A->selTrack < at) {
    at = A->selTrack + 1;
    while (at < (int)S->tracks.size() && S->tracks[at].depth > 0) ++at;
  }
  fm::Tx tx = S->store().begin("Add tracks from a preset");
  Value T = tx.root().get("tracks");
  std::vector<Value> out;
  for (int i = 0; i <= (int)T.size(); ++i) {
    if (i == at) out.insert(out.end(), got.begin(), got.end());
    if (i < (int)T.size()) out.push_back(T.at(i));
  }
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  if (!tx.commit()) return;
  A->edited(true);
  A->selectTrack(at);
}

int addFromSong(AppCore& app, const std::string& file, const std::vector<std::string>& only, int at, std::string& err) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  if (!S) { err = "no song is open"; return 0; }
  std::vector<Value> got = loadSongTracks(*S, file, only, str(root(app)), err);
  if (got.empty()) return 0;
  const int n = (int)S->tracks.size();
  int ret = n;  // where the returns start
  while (ret > 0 && S->tracks[(size_t)ret - 1].kind == "return") --ret;
  if (at < 0) {  // after the selected track (after its whole group when it is a group or inside one)
    at = ret;
    if (A->selTrack >= 0 && A->selTrack < ret) {
      at = A->selTrack + 1;
      while (at < n && S->tracks[(size_t)at].depth > 0) ++at;
    }
  }
  at = std::min(at, ret);
  // between the tracks of a group: they join it
  const std::string group = at < ret ? S->tracks[(size_t)at].grp : std::string();
  std::vector<Value> tracks, returns;
  for (Value& t : got) {
    const bool r = text(t.get("kind")) == "return";
    if (!r && !group.empty() && !t.get("grp").isStr()) t = with(t, "grp", Value::str(group));
    (r ? returns : tracks).push_back(t);
  }
  fm::Tx tx = S->store().begin("Add tracks from another song");
  const Value T = tx.root().get("tracks");
  std::vector<Value> out;
  for (int i = 0; i <= (int)T.size(); ++i) {
    if (i == at) out.insert(out.end(), tracks.begin(), tracks.end());
    if (i < (int)T.size()) out.push_back(T.at((size_t)i));
  }
  out.insert(out.end(), returns.begin(), returns.end());
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  if (!tx.commit()) { err = "the tracks could not be added"; return 0; }
  A->edited(true);
  A->selectTrack(tracks.empty() ? (int)T.size() + (int)tracks.size() : at);
  return (int)got.size();
}

void trackMenu(AppCore& app, int track, float x, float y) {
  AppCore* ap = &app;
  const fs::path dir = root(app) / "tracks";
  std::vector<ui::MenuItem> items;
  const auto names = namesIn(dir);
  for (auto& n : names) items.push_back({n, [ap, f = dir / u8(n + ".421")] { add(*ap, str(f)); }});
  if (names.empty()) { ui::MenuItem none{"No track presets yet"}; none.disabled = true; items.push_back(std::move(none)); }
  song::Song* S = app.arrangement()->song();
  items.push_back({"-"});
  if (S && track >= 0 && track < (int)S->tracks.size()) {
    const song::Track& t = S->tracks[track];
    items.push_back({"Save “" + t.name + "” as a track preset…", [ap, dir, id = t.id, name = t.name] {
      ask(*ap, "Save as a track preset", name, dir, [ap, id](const fs::path& f, std::string& err) {
        song::Song* s = ap->arrangement()->song();
        if (!s) { err = "no song is open"; return false; }
        return saveTrack(*s, s->trackIndex(id), str(f), err);
      });
    }});
  }
  if (!names.empty()) {
    ui::MenuItem del{"Delete"};
    for (auto& n : names) del.kids.push_back({n + "…", [ap, f = dir / u8(n + ".421")] { drop(*ap, f); }});
    items.push_back(std::move(del));
  }
  ui::openMenu(app.ui(), std::move(items), {x, y});
}

void install(AppCore& app) {
  AppCore* ap = &app;
  app.arrangement()->onTrackPresets = [ap](int t, SkPoint at) { trackMenu(*ap, t, at.x(), at.y()); };
  frame::CommandDef d;
  d.id = "track.presets"; d.title = "Track presets…"; d.group = "Tracks"; d.keywords = "own save load channel strip add track";
  d.run = [ap] { trackMenu(*ap, ap->arrangement()->selTrack, ap->ui().size().width() / 2 - 130, 80); };
  app.frame().cmds.add(std::move(d));
}

}  // namespace fn::trackpresets
