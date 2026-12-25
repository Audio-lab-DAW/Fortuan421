// Fortuan Native: note lengths for every dial that counts ms, seconds or Hz (note_lengths.h).
#include "devices/note_lengths.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "devices/inst_pics.h"

namespace fn::dev {
using fm::Value;

namespace {
enum class Unit { None, Ms, Sec, Hz };

Unit unitOf(const ParamDef& q) {
  if (q.count) return Unit::None;
  if (q.unit == "sdlM") return Unit::Ms;
  std::string u = q.unit;
  if (const size_t c = u.find(':'); c != std::string::npos && c > 0) u = u.substr(c + 1);  // as ParamDef::format reads it
  if (u == "ms" || u == "ms1" || u == "vxsp") return Unit::Ms;
  if (u == "s" || u == "s1") return Unit::Sec;
  if (u == "Hz" || u == "Hz1" || u == "hz" || u == "hz2") return Unit::Hz;
  return Unit::None;
}

constexpr double kKind[3] = {1, 1.5, 2 / 3.0};
constexpr int kLengths = 19;  // 1/512 to 1/2, 1 bar to 512 bars (a bar = 4 beats, as in every rhythm list of the devices)
double lengthBeats(int i) { return std::ldexp(1.0, i - 7); }
std::string lengthName(int i) {
  if (i < 9) return "1/" + std::to_string(1 << (9 - i));
  return i == 9 ? "1 bar" : std::to_string(1 << (i - 9)) + " bars";
}

const Value* held(const Value& nl, const std::string& k) {
  const Value* v = nl.find(k);
  return v && v->isNum() && v->num() > 0 ? v : nullptr;
}

// the numbers of `p` that `nl` holds to a length, at the new tempo; a length that no longer holds is dropped from nl
bool retime(Value& p, Value& nl, const std::function<const ParamDef*(const std::string&)>& of, double was, double now) {
  const fm::ObjRep* r = nl.obj();
  if (!r || !r->size()) return false;
  const Value from = nl;
  bool any = false;
  for (uint32_t i = 0; i < r->size(); ++i) {
    const std::string k = fm::keyText(from.obj()->keyAt(i));
    const ParamDef* q = of(k);
    const Value* b = held(from, k);
    const Value v = p.get(k);
    if (!q || !b || !v.isNum() || !holdsNote(*q, v.num(), b->num(), was)) { nl = fm::objWithout(nl, fm::key(k)); any = true; continue; }
    const double to = std::clamp(noteValue(*q, b->num(), now), std::min(q->lo, q->hi), std::max(q->lo, q->hi));
    if (to != v.num()) { p = fm::objWith(p, fm::key(k), Value::num(to)); any = true; }
  }
  return any;
}

bool retimeFx(Value& fx, double was, double now);

// a list of effects (a track's, the Master's, a chain of a Rack)
bool retimeList(Value& list, double was, double now) {
  std::vector<Value> xs;
  bool any = false;
  for (size_t i = 0; i < list.size(); ++i) {
    xs.push_back(list.at(i));
    any = retimeFx(xs.back(), was, now) || any;
  }
  if (any) list = fm::makeArr(std::move(xs));
  return any;
}

bool retimeFx(Value& fx, double was, double now) {
  if (!fx.isObj()) return false;
  bool any = false;
  Value p = fx.get("p"), nl = fx.get("noteLen");
  if (nl.isObj())
    if (const DeviceDef* d = Catalog::get().fx(std::string(fx.get("type").str())))
      if (retime(p, nl, [d](const std::string& k) { return d->param(k); }, was, now)) {
        fx = fm::objWith(fm::objWith(fx, fm::key("p"), p), fm::key("noteLen"), nl);
        any = true;
      }
  if (p.get("ch").isArr() && (fx.get("type").str() == "ftrack" || fx.get("type").str() == "serp")) {  // a Rack: the effects of its chains; Serpent: those in its loop
    std::vector<Value> chs;
    bool in = false;
    for (size_t i = 0; i < p.get("ch").size(); ++i) {
      Value c = p.get("ch").at(i), L = c.get("fx");
      if (L.isArr() && retimeList(L, was, now)) { c = fm::objWith(c, fm::key("fx"), L); in = true; }
      chs.push_back(std::move(c));
    }
    if (in) { fx = fm::objWith(fx, fm::key("p"), fm::objWith(p, fm::key("ch"), fm::makeArr(std::move(chs)))); any = true; }
  }
  return any;
}

bool retimeInst(Value& in, const std::string& type, double was, double now) {
  if (!in.isObj()) return false;
  bool any = false;
  if (Value nl = in.get("noteLen"); nl.isObj())
    if (const DeviceDef* d = Catalog::get().inst(type)) {
      Value p = in;
      if (retime(p, nl, [d](const std::string& k) { return d->param(k); }, was, now)) { in = fm::objWith(p, fm::key("noteLen"), nl); any = true; }
    }
  if (type == "drums" && in.get("pads").isArr()) {  // the Kick designers inside its pads
    std::vector<Value> pads;
    bool on = false;
    for (size_t i = 0; i < in.get("pads").size(); ++i) {
      Value pad = in.get("pads").at(i), k = pad.get("k");
      if (retimeInst(k, "kick", was, now)) { pad = fm::objWith(pad, fm::key("k"), k); on = true; }
      pads.push_back(std::move(pad));
    }
    if (on) { in = fm::objWith(in, fm::key("pads"), fm::makeArr(std::move(pads))); any = true; }
  }
  return any;
}

bool retimeMods(Value& mods, double was, double now) {
  std::vector<Value> xs;
  bool any = false;
  for (size_t i = 0; i < mods.size(); ++i) {
    Value m = mods.at(i), p = m.get("p"), nl = m.get("noteLen");
    const std::string type(m.get("type").str());
    if (nl.isObj() && retime(p, nl, [&](const std::string& k) { return modTime(type, k); }, was, now)) {
      m = fm::objWith(fm::objWith(m, fm::key("p"), p), fm::key("noteLen"), nl);
      any = true;
    }
    xs.push_back(std::move(m));
  }
  if (any) mods = fm::makeArr(std::move(xs));
  return any;
}
}  // namespace

bool timeDial(const ParamDef& q) { return q.k != "olc" && q.k != "ohc" && unitOf(q) != Unit::None; }

double noteValue(const ParamDef& q, double beats, double bpm) {
  const double sec = beats * 60 / std::clamp(bpm, 1.0, 9999.0);
  switch (unitOf(q)) {
    case Unit::Ms: return q.unit == "sdlM" ? std::round(sec * 1e5) / 100 : sec * 1000;  // the Sample Delay counts in 0.01 ms
    case Unit::Sec: return sec;
    case Unit::Hz: return 1 / sec;
    default: return 0;
  }
}

bool noteFits(const ParamDef& q, double beats, double bpm) {
  const double v = noteValue(q, beats, bpm);
  return v > 0 && v >= std::min(q.lo, q.hi) && v <= std::max(q.lo, q.hi);
}

bool holdsNote(const ParamDef& q, double v, double beats, double bpm) {
  if (!timeDial(q) || !(beats > 0)) return false;
  const double to = std::clamp(noteValue(q, beats, bpm), std::min(q.lo, q.hi), std::max(q.lo, q.hi));
  return std::fabs(v - to) <= 1e-6 * std::max(1e-3, std::fabs(to));
}

std::string noteShort(double beats) {
  static const char* const kMark[3] = {"", "D", "T"};
  for (int i = 0; i < kLengths; ++i)
    for (int k = 0; k < 3; ++k)
      if (std::fabs(beats / (lengthBeats(i) * kKind[k]) - 1) < 1e-6) return lengthName(i) + (k && i >= 9 ? " " : "") + kMark[k];
  return "";
}

std::string noteText(const DeviceState& s, const ParamDef& q, float t) {
  auto it = s.nl.find(q.k);
  if (it == s.nl.end() || !noteFits(q, it->second, picTempo())) return "";
  return std::fabs(q.toNorm(noteValue(q, it->second, picTempo())) - t) < 1e-5 ? noteShort(it->second) : "";
}

std::pair<std::string, std::string> freeChoice(const std::string& type, const std::string& key) {
  static const std::map<std::string, std::pair<std::string, std::string>> kFree = {
      {"delay.time", {"sync", "free"}}, {"tdelay.time", {"sync", "free"}}, {"vdelay.time", {"sync", "free"}}, {"bdelay.time", {"sync", "free"}},
      {"etape.time", {"sync", "free"}}, {"etape.timeR", {"sync", "free"}}, {"reverb.predelay", {"psync", "free"}},
      {"afilt.lrate", {"lsync", "free"}}, {"chorus.rate", {"sync", "free"}}, {"shaper.rate", {"rsync", "free"}}, {"tide.rate", {"sync", "free"}},
      {"nstrum.ms", {"sync", "off"}}, {"nlen.ms", {"sync", "off"}}, {"ndelay.ms", {"sync", "off"}}, {"nbend.ms", {"sync", "off"}}, {"nlfo.hz", {"sync", "off"}},
      {"bhole.hor", {"hsync", "Free"}}, {"bhole.srate", {"ssync", "Free"}}, {"bhole.hdel", {"hdsync", "Free"}}, {"bhole.oper", {"osync", "Free"}}, {"bhole.pdel", {"pdsync", "Free"}},
      {"quasar.btime", {"bsync", "Free"}}, {"quasar.hor", {"hsync", "Free"}}, {"quasar.srate", {"ssync", "Free"}}, {"quasar.hdel", {"hdsync", "Free"}},
      {"quasar.oper", {"osync", "Free"}}, {"quasar.pdel", {"pdsync", "Free"}},
      {"acen.len", {"lsync", "Free"}}, {"acen.abtime", {"absync", "Free"}}, {"acen.w1rate", {"w1sync", "Free"}}, {"acen.w2rate", {"w2sync", "Free"}},
      {"venom.l1r", {"l1y", "0"}}, {"venom.l2r", {"l2y", "0"}}, {"venom.mgt", {"mgy", "0"}}, {"venom.dlt", {"dly", "0"}}};
  auto it = kFree.find(type + "." + key);
  return it == kFree.end() ? std::pair<std::string, std::string>{} : it->second;
}

ui::MenuItem noteMenu(const ParamDef& q, double held, std::function<void(double)> pick, std::function<void()> stop) {
  ui::MenuItem out{""};
  if (!timeDial(q)) return out;
  const double bpm = picTempo();
  auto rows = [&](int kind) {
    static const char* const kWord[3] = {"", " dotted", " triplet"};
    std::vector<ui::MenuItem> r;
    for (int i = 0; i < kLengths; ++i) {
      const double b = lengthBeats(i) * kKind[kind];
      if (!noteFits(q, b, bpm)) continue;
      ui::MenuItem m{lengthName(i) + kWord[kind], [pick, b] { pick(b); }};
      m.check = true;
      m.checked = held > 0 && std::fabs(held / b - 1) < 1e-6;
      m.value = q.format(noteValue(q, b, bpm));
      r.push_back(std::move(m));
    }
    return r;
  };
  std::vector<ui::MenuItem> dotted = rows(1), triplet = rows(2);
  out.kids = rows(0);
  if (out.kids.empty() && dotted.empty() && triplet.empty()) return out;
  char t[96];
  std::snprintf(t, sizeof t, "At %.6g BPM%s", std::round(bpm * 1000) / 1000, picTempoMoves() ? ", the song's first tempo" : "");
  ui::MenuItem head{t};
  head.head = true;
  out.kids.insert(out.kids.begin(), std::move(head));
  auto more = [&](const char* name, std::vector<ui::MenuItem> kids) {
    if (kids.empty()) return;
    ui::MenuItem m{name};
    m.kids = std::move(kids);
    out.kids.push_back(std::move(m));
  };
  more("Dotted", std::move(dotted));
  more("Triplet", std::move(triplet));
  if (stop && held > 0) {
    out.kids.push_back({"-"});
    ui::MenuItem f{"Follow the tempo", std::move(stop)};
    f.check = f.checked = true;
    f.tip = "The length stays the same when the song's tempo changes. Click to keep the number as it is now";
    out.kids.push_back(std::move(f));
  }
  out.label = "Note length";
  out.value = held > 0 ? noteShort(held) : "";
  return out;
}

const ParamDef* modTime(std::string_view type, const std::string& key) {
  static const std::vector<std::pair<std::string, ParamDef>> kTimes = {
      {"lfo", {"hz", "Rate", "Hz", 0.02, 20, 1, true}}, {"sigil", {"hz", "Speed", "Hz", 0.02, 20, .5, true}},
      {"weather", {"hz", "Pace", "Hz", .005, 4, .1, true}}, {"web", {"hz", "Swing", "Hz", .02, 8, 2, true}},
      {"env", {"a", "Attack", "ms", 1, 4000, 10, true}}, {"env", {"d", "Decay", "ms", 1, 4000, 200, true}}, {"env", {"r", "Release", "ms", 1, 8000, 300, true}},
      {"side", {"at", "Attack", "ms", 0.1, 200, 5, true}}, {"side", {"rl", "Release", "ms", 5, 2000, 120, true}},
      {"tide", {"hz", "Speed", "Hz", 0.02, 20, .25, true}}, {"tide", {"ca", "Calm after", "s", .1, 10, 1.2, true}}};
  for (auto& [t, q] : kTimes) if (t == type && q.k == key) return &q;
  return nullptr;
}

void followTempo(fm::Tx& tx, const Value& before) {
  auto bpmOf = [](const Value& s) { const Value b = s.get("bpm"); return std::clamp(b.isNum() ? b.num() : 120.0, 20.0, 999.0); };
  const double was = bpmOf(before), now = bpmOf(tx.root());
  if (was == now) return;
  using fm::Seg;
  const Value T = tx.root().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    const Value t = T.at(i);
    auto put = [&](const char* k, const Value& v) { tx.set({Seg::key(fm::key("tracks")), Seg::idx((uint32_t)i), Seg::key(fm::key(k))}, v); };
    if (Value in = t.get("inst"); in.isObj() && retimeInst(in, std::string(in.get("preset").str()), was, now)) put("inst", in);
    if (Value fx = t.get("fx"); fx.isArr() && retimeList(fx, was, now)) put("fx", fx);
    if (Value m = t.get("mods"); m.isArr() && retimeMods(m, was, now)) put("mods", m);
  }
  if (Value fx = tx.root().get("mfx"); fx.isArr() && retimeList(fx, was, now)) tx.set({Seg::key(fm::key("mfx"))}, fx);
}

}  // namespace fn::dev
