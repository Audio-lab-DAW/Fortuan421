// Fortuan Native: the track picker and the sidechain links of a song (see track_pick.h).
#include "devices/track_pick.h"

#include "scene.h"

#include "core/note_name.h"

#include <algorithm>
#include <set>

namespace fn::dev {
using fm::Value;

namespace {
std::string text(const Value& v) { return std::string(v.str()); }

// every track the sound of `self` reaches: its output or group, its sends, the tracks that listen to it, and on from there
std::set<std::string> fedBy(const Value& tracks, const std::string& self) {
  std::set<std::string> seen{self};
  std::vector<std::string> todo{self};
  while (!todo.empty()) {
    const std::string id = todo.back();
    todo.pop_back();
    auto reach = [&](const std::string& t) { if (!t.empty() && t != "master" && seen.insert(t).second) todo.push_back(t); };
    for (size_t i = 0; i < tracks.size(); ++i) {
      Value t = tracks.at(i);
      if (text(t.get("id")) == id) {
        const std::string out = text(t.get("out"));
        reach(out.empty() ? text(t.get("grp")) : out);
        Value sends = t.get("sends");
        if (const fm::ObjRep* r = sends.obj()) for (uint32_t k = 0; k < r->size(); ++k) reach(fm::keyText(r->keyAt(k)));
      } else {
        for (auto& s : sidechainsOf(t)) if (s == id) reach(text(t.get("id")));
      }
    }
  }
  return seen;
}
}  // namespace

std::string trackName(const Value& tracks, const std::string& id) {
  for (size_t i = 0; i < tracks.size(); ++i)
    if (text(tracks.at(i).get("id")) == id) {
      std::string n = text(tracks.at(i).get("name"));
      return n.empty() ? "Track " + std::to_string(i + 1) : n;
    }
  return "";
}

std::vector<ui::MenuItem> trackPickItems(const Value& tracks, const std::string& self, const std::string& current,
                                         std::function<void(std::string)> pick, bool noLoops) {
  std::vector<ui::MenuItem> items;
  auto row = [&](const std::string& label, const std::string& id) {
    ui::MenuItem m{label, [pick, id] { pick(id); }};
    m.check = true;
    m.checked = id == current;
    items.push_back(std::move(m));
  };
  row("Its own sound", "");
  items.push_back(ui::MenuItem{"-"});
  const std::set<std::string> no = noLoops ? fedBy(tracks, self) : std::set<std::string>{self};
  for (size_t i = 0; i < tracks.size(); ++i) {
    const std::string id = text(tracks.at(i).get("id"));
    if (!id.empty() && id != "@master" && !no.count(id)) row(trackName(tracks, id), id);
  }
  if (!current.empty() && trackName(tracks, current).empty()) row("Missing track", current);
  if (items.size() == 2) {
    ui::MenuItem none{"No other track to listen to"};
    none.disabled = true;
    items.push_back(std::move(none));
  }
  return items;
}

std::vector<ui::MenuItem> noteTrackItems(const Value& tracks, const std::string& self, const std::string& current,
                                         std::function<void(std::string)> pick) {
  std::vector<ui::MenuItem> items;
  auto row = [&](const std::string& label, const std::string& id) {
    ui::MenuItem m{label, [pick, id] { pick(id); }};
    m.check = true;
    m.checked = id == current;
    items.push_back(std::move(m));
  };
  row("No track", "");
  items.push_back(ui::MenuItem{"-"});
  for (size_t i = 0; i < tracks.size(); ++i) {
    const Value t = tracks.at(i);
    const std::string id = text(t.get("id")), kind = text(t.get("kind"));
    if (id.empty() || id == "@master" || id == self || kind == "group" || kind == "return" || kind == "master" || !t.get("inst").isObj()) continue;
    row(trackName(tracks, id), id);
  }
  if (!current.empty() && trackName(tracks, current).empty()) row("Missing track", current);
  if (items.size() == 2) {
    ui::MenuItem none{"No other track plays notes"};
    none.disabled = true;
    items.push_back(std::move(none));
  }
  return items;
}

bool hasSidechain(const std::string& t) {
  for (const char* k : {"comp", "gate", "duck", "ott", "mband", "trans", "reson", "ftvs", "bhole", "tala", "chim", "thrt"}) if (t == k) return true;
  return false;
}

std::string sidechainOf(const Value& f) {
  const std::string type = text(f.get("type"));
  if (!hasSidechain(type)) return "";
  Value p = f.get("p");
  if (type == "duck" || type == "ftvs") {  // these keep it in p.src
    if (type == "ftvs" && p.get("trig").str() != "audio") return "";
    return text(p.get("src"));
  }
  std::string s = text(p.get("sc").get("src"));
  return s.empty() && type == "bhole" ? text(p.get("src")) : s;
}

std::string triggerOf(const Value& f) {
  if (text(f.get("type")) != "ftvs") return sidechainOf(f);
  const Value p = f.get("p");
  const std::string s = text(p.get("src"));
  return s.empty() ? text(p.get("src0")) : s;
}

namespace {
std::string lower(std::string s) {
  for (char& c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
  return s;
}
bool playsNotes(const Value& t) {
  const std::string kind = text(t.get("kind"));
  return kind != "group" && kind != "return" && kind != "master" && t.get("inst").isObj();
}
}  // namespace

std::string likelyTrigger(const Value& tracks, const std::string& self, bool notes) {
  const std::set<std::string> no = notes ? std::set<std::string>{self} : fedBy(tracks, self);
  std::string kick;
  for (size_t i = 0; i < tracks.size(); ++i) {
    const Value t = tracks.at(i);
    const std::string id = text(t.get("id")), name = lower(text(t.get("name")));
    if (id.empty() || id == "@master" || no.count(id) || text(t.get("kind")) == "group" || text(t.get("kind")) == "return" || (notes && !playsNotes(t))) continue;
    if (name.find("ghost") != std::string::npos) return id;
    if (kick.empty() && (name.find("kick") != std::string::npos || (" " + name + " ").find(" bd ") != std::string::npos)) kick = id;
  }
  return kick;
}

std::string triggerFor(const Value& tracks, const std::string& self, const std::string& now, bool notes) {
  const std::set<std::string> no = notes ? std::set<std::string>() : fedBy(tracks, self);
  bool own = false;
  for (size_t i = 0; i < tracks.size(); ++i) {
    const Value t = tracks.at(i);
    const std::string id = text(t.get("id"));
    if (!now.empty() && id == now && !no.count(id) && (!notes || playsNotes(t))) return id;
    own = own || (id == self && playsNotes(t));
  }
  const std::string s = likelyTrigger(tracks, self, notes);
  return s.empty() && notes && own ? self : s;
}

std::vector<std::pair<int, std::string>> notesOf(const Value& tracks, const std::string& id) {
  std::vector<std::pair<int, std::string>> out;
  for (size_t i = 0; i < tracks.size(); ++i) {
    const Value t = tracks.at(i);
    if (text(t.get("id")) != id) continue;
    std::set<int> ps;
    const Value cl = t.get("clips");
    for (size_t c = 0; c < cl.size(); ++c) {
      const Value N = cl.at(c).get("notes");
      for (size_t n = 0; n < N.size(); ++n) if (N.at(n).get("p").isNum()) ps.insert((int)N.at(n).get("p").num());
    }
    const Value I = t.get("inst"), pads = I.get("preset").str() == "drums" ? I.get("pads") : Value();
    for (int p : ps) {
      std::string name = p >= 36 && p - 36 < (int)pads.size() ? text(pads.at((size_t)(p - 36)).get("name")) : "";
      if (name.empty()) name = noteName(p);
      out.push_back({p, name});
    }
  }
  return out;
}

std::vector<std::string> sidechainsOf(const Value& t) {
  std::vector<std::string> out;
  Value F = t.get("fx");
  for (size_t i = 0; i < F.size(); ++i) {
    Value f = F.at(i), on = f.get("on");
    if (on.isBool() && !on.boolean()) continue;
    std::string s = sidechainOf(f);
    if (!s.empty() && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
  }
  return out;
}

bool feeds(const Value& tracks, const std::string& from, const std::string& to) { return fedBy(tracks, from).count(to) > 0; }

Value withSidechain(const Value& f, const std::string& src) {
  const std::string type = text(f.get("type"));
  Value p = f.get("p");
  if (!p.isObj()) p = fm::emptyObj();
  p = fm::objWithout(p, fm::key("sc"));
  if (!fm::scene::songNotesFx(type)) p = fm::objWithout(p, fm::key("src"));  // theirs says where the notes come from
  if (!src.empty()) {
    if (type == "side" || type == "duck" || type == "ftvs") p = fm::objWith(p, fm::key("src"), Value::str(src));
    if (type == "ftvs") p = fm::objWithout(fm::objWith(p, fm::key("trig"), Value::str("audio")), fm::key("src0"));
    if (type == "tala" || type == "chim") p = fm::objWith(p, fm::key("tiles"), Value::str("track"));
    if (type != "side") {
      fm::ObjBuilder sc;
      sc.set(fm::key("src"), Value::str(src));
      sc.set(fm::key("tap"), Value::str("fx"));
      p = fm::objWith(p, fm::key("sc"), sc.build());
    }
  }
  return fm::objWith(f, fm::key("p"), p);
}

}  // namespace fn::dev
