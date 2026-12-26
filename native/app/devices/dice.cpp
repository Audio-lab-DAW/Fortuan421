// Fortuan Native: the dice of an instrument (see dice.h).
#include "devices/dice.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <random>

namespace fn::dev {

namespace {
bool has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

bool rolls(const ParamDef& q) {
  static const std::set<std::string> no = {"gain", "level", "lv", "vol", "lvl", "og", "omx", "olc", "ohc", "oms", "out",                                    // how loud
                                           "tune", "fine", "cpit", "cfin", "oct", "oc", "aoc", "boc", "ase", "bse", "afi", "bfi", "soc", "kr", "lo", "hi",   // which note
                                           "voices", "vox", "maxv", "thr", "gate", "mix", "key", "knote", "root"};
  if (no.count(q.k) || q.k.find(':') != std::string::npos || !(q.hi > q.lo)) return false;
  std::string l = q.label;
  std::transform(l.begin(), l.end(), l.begin(), [](unsigned char c) { return (char)std::tolower(c); });
  return !has(l, "level") && !has(l, "volume") && !has(l, "gain") && !has(l, "mix") && !has(l, "voices") && !has(l, "tune");
}
bool rolls(const ChoiceDef& c) {
  // what plays it, what it listens to, what the song decides; a preset list, a button and a file are no settings
  static const std::set<std::string> no = {"mode", "vm", "vmode", "mono", "play", "exc", "src", "srcT", "ksrc", "ksrcT", "gm", "leg", "key", "knote", "root", "scale", "rng", "tun", "snap",
                                           "oc", "so", "step", "suboct", "subo", "kf", "kt", "buf", "text", "lat", "q", "qual", "low", "grid", "hifi", "view", "shot", "once", "hold", "abd", "abhold",
                                           "shold", "smute", "hout", "on1", "on2", "auto", "g16", "sync"};
  if (c.presets() || c.action() || no.count(c.k) || c.k.find(':') != std::string::npos || (!c.check && c.opts.size() < 2)) return false;
  return std::none_of(c.opts.begin(), c.opts.end(), [](auto& o) { return (!o.first.empty() && o.first[0] == '@') || has(o.second, "Audio") || has(o.second, "MIDI") || has(o.second, "Sidechain") || has(o.second, "Effect"); });
}
}  // namespace

std::vector<DiceGroup> diceGroups(const DeviceDef& d) {
  std::vector<DiceGroup> o;
  // a kit's dials belong to its pads, a patch and a plug-in have their own ways
  if (!d.inst || d.plug() || d.type == "vst3" || d.type == "drums" || d.type == "vxkit" || d.type == "grid") return o;
  std::set<std::string> had;
  std::map<std::string, int> names;
  std::vector<std::string> pages;
  for (const Tab& t : d.tabs)
    for (const Section& s : t.sections) {
      DiceGroup g{s.name.empty() ? t.name : s.name, {}, {}};
      auto dial = [&](const std::string& k) { if (const ParamDef* q = d.param(k); q && rolls(*q) && had.insert(k).second) g.dials.push_back(k); };
      auto choice = [&](const std::string& k) { if (const ChoiceDef* c = d.choice(k); c && rolls(*c) && had.insert(k).second) g.choices.push_back(k); };
      for (const std::string& k : s.params) dial(k);
      for (const std::string& k : s.choices) choice(k);
      for (auto& col : s.cols) for (auto& row : col) for (const Cell& c : row) c.choice ? choice(c.k) : dial(c.k);
      if (g.dials.empty() && g.choices.empty()) continue;
      if (g.name.empty()) g.name = "Sound";
      ++names[g.name];
      o.push_back(std::move(g));
      pages.push_back(t.name);
    }
  for (size_t i = 0; i < o.size(); ++i) if (names[o[i].name] > 1 && !pages[i].empty() && pages[i] != o[i].name) o[i].name = pages[i] + ": " + o[i].name;
  std::map<std::string, int> n;
  for (DiceGroup& g : o) if (const int k = ++n[g.name]; k > 1) g.name += " " + std::to_string(k);
  return o;
}

fm::Value rollInst(const DeviceDef& d, const fm::Value& inst, double far01, const std::set<std::string>& locked, uint32_t seed) {
  if (!inst.isObj()) return inst;
  std::mt19937 rng(seed);
  auto uni = [&] { return (double)rng() / 4294967296.0; };
  const double f = std::clamp(far01, 0.0, 1.0);
  fm::Value v = inst;
  for (const DiceGroup& g : diceGroups(d)) {
    const bool stays = locked.count(g.name) > 0;
    for (const std::string& k : g.dials) {  // (the dice fall for a locked group too: the others roll the same whether it is locked or not)
      const double hit = uni(), to = uni(), some = uni();
      if (stays || hit > .3 + .7 * f) continue;
      const ParamDef& q = *d.param(k);
      const double now = q.toNorm(v.get(k).isNum() ? v.get(k).num() : q.def), way = f * (.5 + .5 * some);
      double x = q.fromNorm(now + (to - now) * way);
      if (q.count) x = std::round(x);
      x = std::clamp(x, q.lo, q.hi);  // (a ratio is rounded to whole numbers, past its lowest value)
      if (std::fabs(x - q.fromNorm(now)) <= 1e-9) continue;
      v = fm::objWith(v, fm::key(k), fm::Value::num(x));
      if (v.get("noteLen").find(k)) v = fm::objWith(v, fm::key("noteLen"), fm::objWithout(v.get("noteLen"), fm::key(k)));  // no longer a note's length
    }
    for (const std::string& k : g.choices) {
      const double hit = uni(), to = uni();
      if (stays || hit > .6 * f * f) continue;
      const ChoiceDef& c = *d.choice(k);
      const fm::Value was = v.get(k);
      if (c.check) {
        const bool on = to < .5;
        v = fm::objWith(v, fm::key(k), was.isBool() ? fm::Value::boolean(on) : was.isStr() ? fm::Value::str(on ? "1" : "0") : fm::Value::num(on));
        continue;
      }
      const std::string& pick = c.opts[(size_t)(to * (double)c.opts.size())].first;
      v = fm::objWith(v, fm::key(k), c.number || was.isNum() ? fm::Value::num(std::atof(pick.c_str())) : fm::Value::str(pick));
    }
  }
  return v;
}

}  // namespace fn::dev
