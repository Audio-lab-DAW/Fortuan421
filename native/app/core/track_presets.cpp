// Fortuan Native: your own presets (track_presets.h).
#include "core/track_presets.h"

#include <algorithm>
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

bool read(song::Song& s, const std::string& file, const TempDir& tmp, std::string& err) {
  err.clear();
  if (!s.open(file, err)) return false;
  s.writeAudio(str(tmp.p), err);
  return err.empty();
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
  if (!read(p, file, tmp, err)) return {};
  Value T = p.value().get("tracks");
  if (!tpl::copySounds(p, into, T, err)) return {};
  std::vector<std::string> ids;
  eachId(T, ids);
  std::vector<std::pair<std::string, std::string>> map;
  for (auto& id : ids) map.push_back({id, "p" + fm::edits::newId()});
  T = reId(T, map);
  std::vector<Value> out;
  Value names = p.value().get("trackNames");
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
        for (auto& [a, b] : map) if (b == id) to = id;  // a return inside the preset itself
        if (!to.empty()) keep = fm::objWith(keep, fm::key(to), o->valAt(q));
      }
      t = with(t, k, keep);
    }
    // a sidechain that listened to a track outside the preset: the track of the same name here, or none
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
