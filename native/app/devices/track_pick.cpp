// Fortuan Native: the track picker and the sidechain links of a song (see track_pick.h).
#include "devices/track_pick.h"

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
  for (const char* k : {"comp", "gate", "duck", "ott", "mband", "trans", "reson", "ftvs", "bhole"}) if (t == k) return true;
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
  p = fm::objWithout(fm::objWithout(p, fm::key("sc")), fm::key("src"));
  if (!src.empty()) {
    if (type == "side" || type == "duck" || type == "ftvs") p = fm::objWith(p, fm::key("src"), Value::str(src));
    if (type == "ftvs") p = fm::objWith(p, fm::key("trig"), Value::str("audio"));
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
