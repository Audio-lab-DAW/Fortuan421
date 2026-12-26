// Fortuan Native: your own presets (track_presets.h).
#include "core/track_presets.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <set>

#include "clips/clips.h"
#include "core/app_core.h"
#include "core/library.h"
#include "core/templates.h"
#include "devices/track_pick.h"
#include "edits.h"
#include "mixer/mixer.h"
#include "song/mod_dials.h"
#include "song/fx_groups.h"

namespace fn::trackpresets {
namespace fs = std::filesystem;
using fm::Value;

std::string safeName(std::string s) {
  while (!s.empty() && (s.back() == ' ' || s.back() == '.')) s.pop_back();
  while (!s.empty() && s.front() == ' ') s.erase(s.begin());
  for (char& c : s) if (std::string("/\\:*?\"<>|").find(c) != std::string::npos || (unsigned char)c < 32) c = '-';
  return s;
}

namespace {
fs::path u8(const std::string& s) { return fs::u8path(s); }
std::string str(const fs::path& p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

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
      const std::string src = dev::triggerOf(f);
      bool inside = src.empty();
      for (auto& [a, b] : map) inside = inside || b == src;
      if (!inside) {
        std::string to;
        const std::string name = text(names.get(src));
        for (auto& r : into.tracks) if (to.empty() && !name.empty() && r.name == name) to = r.id;
        Value p = f.get("p");
        if (p.get("sc").get("src").isStr()) p = with(p, "sc", with(p.get("sc"), "src", Value::str(to)));
        if (p.get("src").isStr()) p = with(p, "src", Value::str(to));
        if (p.get("src0").isStr()) p = with(p, "src0", Value::str(to));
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
    t = fm::objWithout(with(t, "clips", fm::makeArr({})), fm::key("tv"));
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
// a track's modulators with only the routes that keep() wants ("f:<track>:<effect>:<setting>", "i:..." = the instrument);
// one that is left without a route goes, unless it had none before
Value modsWith(const Value& mods, const std::function<bool(const std::string& pid)>& keep) {
  std::vector<Value> out;
  for (size_t i = 0; i < mods.size(); ++i) {
    const Value m = mods.at(i), R = m.get("routes");
    std::vector<Value> r;
    for (size_t q = 0; q < R.size(); ++q) if (keep(text(R.at(q).get("pid")))) r.push_back(R.at(q));
    if (r.size() == R.size()) out.push_back(m);
    else if (!r.empty()) out.push_back(with(m, "routes", fm::makeArr(std::move(r))));
  }
  song::modsAlone(mods, out);
  return fm::makeArr(std::move(out));
}
bool toEffect(const std::string& pid) { return pid.rfind("f:", 0) == 0; }
}  // namespace

bool saveChannel(const song::Song& s, int track, const std::string& file, std::string& err) {
  const Value T = s.value().get("tracks");
  if (track < 0 || track >= (int)T.size()) { err = "no channel is selected"; return false; }
  const Value from = T.at(track);
  Value t = with(with(fm::emptyObj(), "id", from.get("id")), "kind", Value::str("audio"));
  for (const char* k : {"name", "color", "fx", "sends", "sendPre", "pan", "split"}) if (!from.get(k).isNull()) t = with(t, k, from.get(k));
  t = with(t, "clips", fm::makeArr({}));
  std::vector<Value> mods;  // the modulators that move its effects
  const Value M = modsWith(from.get("mods"), toEffect);
  for (size_t i = 0; i < M.size(); ++i) if (M.at(i).get("routes").size()) mods.push_back(M.at(i));
  song::modsAlone(M, mods);
  if (!mods.empty()) t = with(t, "mods", fm::makeArr(std::move(mods)));
  Value names = fm::emptyObj();
  for (auto& k : s.tracks) names = fm::objWith(names, fm::key(k.id), Value::str(k.name));
  const Value root = with(with(with(fm::emptyObj(), "bpm", Value::num(s.bpm)), "tracks", fm::makeArr({t})), "trackNames", names);
  return write(s, root, s.tracks[track].name, u8(file), err);
}

int applyChannel(song::Song& into, const std::vector<int>& tracks, const std::string& file, const std::string& tempDir, std::string& err) {
  std::vector<std::pair<int, Value>> got;
  for (int i : tracks) {
    if (i < 0 || i >= (int)into.tracks.size()) continue;
    const std::vector<Value> v = loadTracks(into, file, tempDir, err);  // read again for each: every effect has an id of its own
    if (v.empty()) return 0;
    got.push_back({i, v[0]});
  }
  if (got.empty()) { err = "no channel is selected"; return 0; }
  fm::Tx tx = into.store().begin("Channel preset");
  const Value T = tx.root().get("tracks");
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) out.push_back(T.at(i));
  for (auto& [i, p] : got) {
    Value t = out[(size_t)i];
    const bool ret = text(t.get("kind")) == "return";
    for (const char* k : {"fx", "sends", "sendPre", "pan", "split"}) {
      if (ret && std::string(k) != "fx" && std::string(k) != "pan" && std::string(k) != "split") continue;  // a return sends nowhere
      t = p.get(k).isNull() ? std::string(k) == "fx" ? with(t, k, fm::makeArr({})) : fm::objWithout(t, fm::key(k)) : with(t, k, p.get(k));
    }
    // the modulators of the effects that went go too, the preset's come along
    std::vector<Value> mods;
    const Value own = modsWith(t.get("mods"), [](const std::string& pid) { return !toEffect(pid); });
    const Value more = reId(p.get("mods"), {{text(p.get("id")), text(t.get("id"))}});
    for (const Value* M : {&own, &more}) for (size_t q = 0; q < M->size(); ++q) mods.push_back(M->at(q));
    if (!mods.empty() || t.get("mods").isArr()) t = with(t, "mods", fm::makeArr(std::move(mods)));
    out[(size_t)i] = t;
  }
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  if (!tx.commit()) { err = "the channel could not be changed"; return 0; }
  return (int)got.size();
}

bool saveChain(const song::Song& s, int track, const std::vector<std::string>& ids, const std::string& name, const std::string& file, std::string& err) {
  const Value T = s.value().get("tracks");
  const bool master = track < 0;
  if (track >= (int)T.size()) { err = "no track is selected"; return false; }
  const Value from = master ? fm::emptyObj() : T.at(track), F = master ? s.value().get("mfx") : from.get("fx");
  auto has = [&](const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
  const bool inst = !master && has("inst") && from.get("inst").isObj();
  const std::string tid = master ? "master" : text(from.get("id"));
  const song::FxTag tag{song::newFxGroup(), name, inst};
  std::vector<Value> fx, mods;
  for (size_t i = 0; i < F.size(); ++i)
    if (has(text(F.at(i).get("id")))) fx.push_back(song::fxTagged(song::fxTagged(F.at(i), {}), tag));
  if (fx.empty() && !inst) { err = "no device is picked"; return false; }
  Value t = with(with(with(fm::emptyObj(), "id", Value::str(tid)), "kind", inst ? from.get("kind") : Value::str("audio")), "name", Value::str(name));
  if (!from.get("color").isNull()) t = with(t, "color", from.get("color"));
  if (inst) t = with(t, "inst", from.get("inst"));
  t = with(with(t, "fx", fm::makeArr(std::move(fx))), "clips", fm::makeArr({}));
  // the modulators that move these devices, with only the routes that go there
  const Value M = modsWith(from.get("mods"), [&](const std::string& pid) {
    if (pid.rfind("i:" + tid + ":", 0) == 0) return inst;
    const std::string head = "f:" + tid + ":";
    return pid.rfind(head, 0) == 0 && has(pid.substr(head.size(), pid.find(':', head.size()) - head.size()));
  });
  for (size_t i = 0; i < M.size(); ++i) if (M.at(i).get("routes").size()) mods.push_back(M.at(i));
  song::modsAlone(M, mods);
  if (!mods.empty()) t = with(t, "mods", fm::makeArr(std::move(mods)));
  Value names = fm::emptyObj();
  for (auto& k : s.tracks) names = fm::objWith(names, fm::key(k.id), Value::str(k.name));
  const Value root = with(with(with(fm::emptyObj(), "bpm", Value::num(s.bpm)), "tracks", fm::makeArr({t})), "trackNames", names);
  return write(s, root, name, u8(file), err);
}

bool addChain(song::Song& into, int track, const std::string& file, const std::string& before, const std::string& tempDir, std::vector<std::string>& ids, std::string& err) {
  const bool master = track < 0;
  if (track >= (int)into.tracks.size()) { err = "no track is selected"; return false; }
  const std::vector<Value> got = loadTracks(into, file, tempDir, err);
  if (got.empty()) { if (err.empty()) err = "it is empty"; return false; }
  const Value C = got[0];
  const bool inst = !master && C.get("inst").isObj();
  std::vector<Value> mine, xs;
  for (size_t i = 0; i < C.get("fx").size(); ++i) {
    Value f = C.get("fx").at(i);
    if (song::FxTag t = song::fxTag(f); t.inst != inst) { t.inst = inst; f = song::fxTagged(f, t); }
    ids.push_back(text(f.get("id")));
    mine.push_back(f);
  }
  if (mine.empty() && !inst) { err = master ? "the Master takes effects only" : "it has no devices"; return false; }
  fm::Tx tx = into.store().begin("Add a chain from the library");
  const Value T = tx.root().get("tracks");
  const Value old = master ? fm::emptyObj() : T.at((size_t)track), F = master ? tx.root().get("mfx") : old.get("fx");
  for (size_t i = 0; i < F.size(); ++i) {
    Value f = F.at(i);
    if (song::FxTag t = song::fxTag(f); inst && t.inst) { t.inst = false; f = song::fxTagged(f, t); }  // the instrument is this chain's now
    xs.push_back(f);
  }
  auto isNote = [](const Value& f) { return song::fxIsNote && song::fxIsNote(f); };
  if (inst) {  // around the instrument: its note effects last of theirs, the others first of theirs
    std::vector<Value> o;
    for (auto& f : xs) if (isNote(f)) o.push_back(f);
    for (bool note : {true, false}) for (auto& f : mine) if (isNote(f) == note) o.push_back(f);
    for (auto& f : xs) if (!isNote(f)) o.push_back(f);
    xs = std::move(o);
    ids.push_back("inst");
  } else {
    const bool note = std::all_of(mine.begin(), mine.end(), isNote);
    size_t at = xs.size();
    if (note) {
      at = 0;
      for (size_t i = 0; i < xs.size(); ++i) if (isNote(xs[i])) at = i + 1;
    }
    for (size_t i = 0; i < xs.size(); ++i) if (!before.empty() && text(xs[i].get("id")) == before) at = i;
    xs.insert(xs.begin() + (std::ptrdiff_t)at, mine.begin(), mine.end());
    song::fxSettle(xs, at, mine.size());
  }
  if (master) tx.set({fm::Seg::key(fm::key("mfx"))}, fm::makeArr(std::move(xs)));
  else {
    Value t = with(old, "fx", fm::makeArr(std::move(xs)));
    if (inst) t = with(t, "inst", C.get("inst"));
    std::vector<Value> mods;
    const Value more = reId(C.get("mods"), {{text(C.get("id")), text(old.get("id"))}});
    for (const Value& M : {old.get("mods"), more}) for (size_t q = 0; q < M.size(); ++q) mods.push_back(M.at(q));
    if (more.size()) t = with(t, "mods", fm::makeArr(std::move(mods)));
    std::vector<Value> out;
    for (size_t i = 0; i < T.size(); ++i) out.push_back((int)i == track ? t : T.at(i));
    tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  }
  if (!tx.commit()) { err = "the track could not be changed"; return false; }
  return true;
}

namespace {
fs::path root(AppCore& app) { return u8(app.host().settingsDir()) / "presets"; }  // only what is made while one is read
std::vector<std::string> namesIn(const fs::path& dir) {
  std::vector<std::string> v;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(dir, ec)) if (e.path().extension() == ".421") v.push_back(str(e.path().stem()));
  std::sort(v.begin(), v.end());
  return v;
}

}  // namespace

void ask(AppCore& app, const std::string& title, const std::string& first, const std::string& folder, std::function<bool(const std::string& file, std::string& err)> write) {
  const fs::path dir = u8(folder);
  AppCore* ap = &app;
  ui::askText(app.ui(), title, first, [=](const std::string& typed) {
    const std::string name = safeName(typed);
    if (name.empty()) return;
    const fs::path file = dir / u8(name + ".421");
    auto go = [=] {
      std::string err;
      if (!write(str(file), err)) { ap->ui().notify("It could not be saved: " + err, 3); return; }
      library::saved(*ap, str(file));
    };
    std::error_code ec;
    if (!fs::exists(file, ec)) { go(); return; }
    ui::openDialog(ap->ui(), "Replace “" + name + "”?", "You have one with this name already.", {"Cancel", "Replace"}, [go](int i) { if (i == 1) go(); });
  });
}

void drop(AppCore& app, const std::string& path, std::function<void()> then) {
  AppCore* ap = &app;
  const fs::path file = u8(path);
  ui::openDialog(app.ui(), "Delete “" + str(file.stem()) + "”?", "Songs that use it keep their sound.", {"Cancel", "Delete"}, [ap, file, then](int i) {
    std::error_code ec;
    if (i != 1) return;
    if (!fs::remove(file, ec)) { ap->ui().notify("It could not be deleted" + (ec ? ": " + ec.message() : std::string()), 3); return; }
    library::moved(*ap, str(file), "");
    if (then) then();
  });
}

namespace {
// ---- channel presets
fs::path channelDir(AppCore& app) { return u8(library::folder(app, library::Channels)); }
fs::path trackDir(AppCore& app) { return u8(library::folder(app, library::Tracks)); }

}  // namespace

void applyTo(AppCore& app, int track, const std::string& name) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A->song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return;
  std::vector<int> to = A->severalTracks(track);
  if (to.empty()) to = {track};
  std::string err;
  if (!applyChannel(*S, to, str(channelDir(app) / u8(name + ".421")), str(root(app)), err)) {
    app.ui().notify("The channel preset could not be read: " + err, 3);
    return;
  }
  A->edited(true);
}

namespace {
void saveFrom(AppCore& app, int track) {
  AppCore* ap = &app;
  song::Song* S = app.arrangement()->song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return;
  ask(app, "Save as a channel preset", S->tracks[track].name, str(channelDir(app)), [ap, id = S->tracks[track].id](const std::string& f, std::string& err) {
    song::Song* s = ap->arrangement()->song();
    if (!s) { err = "no song is open"; return false; }
    const bool ok = saveChannel(*s, s->trackIndex(id), f, err);
    if (auto* mx = ap->arrangement()->mixer()) mx->settingsFollow();  // the ⚙ menu lists it
    return ok;
  });
}

void channelMenu(AppCore& app, int track, float x, float y) {
  AppCore* ap = &app;
  song::Song* S = app.arrangement()->song();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return;
  std::vector<ui::MenuItem> items;
  const std::string id = S->tracks[track].id;
  const auto names = namesIn(channelDir(app));
  for (auto& n : names) items.push_back({n, [ap, id, n] { applyTo(*ap, ap->arrangement()->song()->trackIndex(id), n); }});
  if (names.empty()) { ui::MenuItem none{"No channel presets yet"}; none.disabled = true; items.push_back(std::move(none)); }
  items.push_back({"-"});
  items.push_back({"Save “" + S->tracks[track].name + "” as a channel preset…", [ap, id] { saveFrom(*ap, ap->arrangement()->song()->trackIndex(id)); }});
  if (!names.empty()) {
    ui::MenuItem del{"Delete"};
    for (auto& n : names) del.kids.push_back({n + "…", [ap, n] { drop(*ap, str(channelDir(*ap) / u8(n + ".421"))); }});
    items.push_back(std::move(del));
  }
  ui::openMenu(app.ui(), std::move(items), {x, y});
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
  const fs::path dir = trackDir(app);
  std::vector<ui::MenuItem> items;
  const auto names = namesIn(dir);
  for (auto& n : names) items.push_back({n, [ap, f = dir / u8(n + ".421")] { add(*ap, str(f)); }});
  if (names.empty()) { ui::MenuItem none{"No track presets yet"}; none.disabled = true; items.push_back(std::move(none)); }
  song::Song* S = app.arrangement()->song();
  items.push_back({"-"});
  if (S && track >= 0 && track < (int)S->tracks.size()) {
    const song::Track& t = S->tracks[track];
    items.push_back({"Save “" + t.name + "” as a track preset…", [ap, dir, id = t.id, name = t.name] {
      ask(*ap, "Save as a track preset", name, str(dir), [ap, id](const std::string& f, std::string& err) {
        song::Song* s = ap->arrangement()->song();
        if (!s) { err = "no song is open"; return false; }
        return saveTrack(*s, s->trackIndex(id), f, err);
      });
    }});
  }
  if (!names.empty()) {
    ui::MenuItem del{"Delete"};
    for (auto& n : names) del.kids.push_back({n + "…", [ap, f = dir / u8(n + ".421")] { drop(*ap, str(f)); }});
    items.push_back(std::move(del));
  }
  ui::openMenu(app.ui(), std::move(items), {x, y});
}

void install(AppCore& app) {
  AppCore* ap = &app;
  app.arrangement()->onTrackPresets = [ap](int t, SkPoint at) { trackMenu(*ap, t, at.x(), at.y()); };
  app.arrangement()->onChannelPresets = [ap](int t, SkPoint at) { channelMenu(*ap, t, at.x(), at.y()); };
  if (auto* mx = app.arrangement()->mixer()) {
    auto sel = [ap] { ui::ArrangeScreen* A = ap->arrangement(); return A->masterSelected() ? -1 : A->selTrack; };
    mx->presets.names = [ap] { return namesIn(channelDir(*ap)); };
    mx->presets.apply = [ap, sel](const std::string& n) { applyTo(*ap, sel(), n); };
    mx->presets.remove = [ap, mx](const std::string& n) { drop(*ap, str(channelDir(*ap) / u8(n + ".421")), [mx] { mx->settingsFollow(); }); };
    mx->presets.save = [ap, sel] { saveFrom(*ap, sel()); };
  }
  frame::CommandDef c;
  c.id = "mixer.channelPresets"; c.title = "Channel presets…"; c.group = "Mixer"; c.keywords = "own save load channel strip effects sends pan";
  c.run = [ap, sel = [ap] { return ap->arrangement()->selTrack; }] { channelMenu(*ap, sel(), ap->ui().size().width() / 2 - 130, 80); };
  app.frame().cmds.add(std::move(c));
  frame::CommandDef d;
  d.id = "track.presets"; d.title = "Track presets…"; d.group = "Tracks"; d.keywords = "own save load channel strip add track";
  d.run = [ap] { trackMenu(*ap, ap->arrangement()->selTrack, ap->ui().size().width() / 2 - 130, 80); };
  app.frame().cmds.add(std::move(d));
}

}  // namespace fn::trackpresets
