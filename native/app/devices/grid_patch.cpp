// Fortuan Native: the Grid's patch, see grid_patch.h. Numbers, sizes and places are the old web app's (GM, GSZ, gLay).
#include "devices/grid_patch.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "edits.h"

namespace fn::dev::grid {
using fm::Value;

const std::vector<Cat>& cats() {
  static const std::vector<Cat> c = {{"I/O", 0xfff5c84c}, {"Oscillators", 0xffff4d6d}, {"Filters", 0xff3ecf8e}, {"Shapers", 0xffff9a3c},
                                     {"Modulators", 0xff2dd4bf}, {"Math & routing", 0xffb583ff}, {"Effects", 0xff4cc9f0},
                                     {"Rosetta's sounds", 0xffe879d2}};  // colour: a kind of module has its colour in every theme
  return c;
}

namespace {
Knob n(const char* k, const char* label, double lo, double hi, double def, const char* unit, bool log = false) {
  Knob q;
  q.p = {k, label, unit, lo, hi, def, log};
  return q;
}
Knob w(const char* k, const char* label, std::vector<std::string> opts) {
  Knob q;
  q.p.k = k;
  q.p.label = label;
  q.opts = std::move(opts);
  return q;
}
}  // namespace

const std::vector<Kind>& kinds() {
  static const std::vector<Kind> all = [] {
    const Knob semi = n("semi", "Pitch", -24, 24, 0, "st");
    const std::vector<std::string> waves = {"sine", "triangle", "sawtooth", "square"};
    auto wave = [&](const char* def) { Knob q = w("wave", "Wave", waves); q.p.unit = def; return q; };  // unit: the word a new one has
    auto res = [&](double lo, double hi, double def) { return n("res", "Reso", lo, hi, def, ""); };
    auto sound = [&](const char* type, const char* name, const char* x, double x0, const char* y, double y0, const char* icon) {
      Kind k{type, name, kSounds, {"1st", "2nd"}, {"out"}, {n("x", x, 0, 100, x0, "%"), n("y", y, 0, 100, y0, "%"), semi}, 5, 3, icon};
      return k;
    };
    return std::vector<Kind>{
        {"note", "Note in", 0, {}, {"gate"}, {}, 3, 2, "M9 18V5l10-2v13M9 18a3 3 0 1 1-6 0 3 3 0 0 1 6 0zM19 16a3 3 0 1 1-6 0 3 3 0 0 1 6 0z"},
        {"out", "Output", 0, {"in"}, {}, {n("lvl", "Level", 0, 1, .6, "x%")}, 3, 2, "M4 9h4l5-4v14l-5-4H4zM16 9a4 4 0 0 1 0 6M18.5 6.5a8 8 0 0 1 0 11"},
        {"vel", "Velocity", 0, {}, {"cv"}, {}, 2, 2, "M4 20V14M9 20V10M14 20V7M19 20V4"},
        {"key", "Keytrack", 0, {}, {"cv"}, {n("amt", "Amount", 0, 1, .5, "x%")}, 3, 2, "M3 6h18v12H3zM8 6v7M13 6v7M18 6v7"},
        {"osc", "Oscillator", 1, {"fm"}, {"out"}, {wave("sawtooth"), semi, n("fm", "FM", 0, 100, 30, "%")}, 5, 3, "M2 12c2.5-7 5-7 7.5 0s5 7 7.5 0 3.5-5 5-5"},
        {"noise", "Noise", 1, {}, {"out"}, {}, 3, 2, "M2 12l2-5 2 9 2-7 2 6 2-9 2 8 2-4 2 5 2-6 2 3"},
        {"sub", "Sub osc", 1, {}, {"out"}, {w("oct", "Oct", {"-1", "-2"}), w("wave", "Wave", {"sine", "square", "triangle"})}, 5, 3, "M2 12c5-9 10-9 10 0s5 9 10 0"},
        {"wt", "Morph osc", 1, {"fm", "morph"}, {"out"}, {n("morph", "Morph", 0, 1, .4, "x%"), semi, n("fm", "FM", 0, 100, 0, "%")}, 5, 3, "M2 15c3-8 5-8 7 0l4-8v8l4-8 5 8"},
        {"pulse", "Pulse", 1, {"fm"}, {"out"}, {n("width", "Width", 5, 95, 25, "%"), semi, n("fm", "FM", 0, 100, 0, "%")}, 5, 3, "M2 17V7h5v10h10V7h5"},
        {"super", "Supersaw", 1, {}, {"out"}, {n("det", "Detune", 0, 60, 18, "ct"), semi}, 5, 3, "M2 17 8 7v10l6-10v10l6-10v10"},
        {"filt", "Filter", 2, {"in", "cut"}, {"out"},
         {w("type", "Type", {"lowpass", "highpass", "bandpass", "notch", "peaking"}), n("cut", "Cutoff", 40, 16000, 1200, "Hz", true), res(.1, 20, 4), n("mod", "Env", 0, 100, 50, "%")},
         5, 3, "M2 9h10c3 0 4-3 5 0s2 9 5 11"},
        {"ladder", "Ladder 24", 2, {"in", "cut"}, {"out"}, {n("cut", "Cutoff", 40, 16000, 900, "Hz", true), res(.1, 14, 3), n("mod", "Env", 0, 100, 60, "%")}, 5, 3,
         "M2 8h9c3 0 3-4 5 0l6 12M6 14h10M6 18h10"},
        {"morph", "Type filter", 2, {"in", "cv"}, {"out"},
         {n("ty", "Type", 0, 100, 0, "type"), n("cut", "Cutoff", 40, 16000, 1200, "Hz", true), n("res", "Reso", 0, 100, 30, "%"), n("tmod", "To type", -100, 100, 50, "%"), n("mod", "To cut", 0, 100, 0, "%")},
         7, 3, "M2 8h5c3 0 3-4 5 0l3 10M22 8h-5c-3 0-3-4-5 0L9 18"},
        {"comb", "Comb", 2, {"in"}, {"out"}, {n("ratio", "Ratio", .5, 4, 1, "x"), n("fb", "Feedback", 0, 98, 80, "%"), n("damp", "Damp", 500, 16000, 6000, "Hz", true)}, 4, 3,
         "M2 7l2 10 2-10 2 10 2-10 2 10 2-10 2 10 2-10 2 10"},
        {"fmt", "Formant", 2, {"in"}, {"out"}, {w("vowel", "Vowel", {"a", "e", "i", "o", "u"}), res(2, 20, 8)}, 4, 3, "M3 18c2-12 4-12 5 0M10 18c2-14 4-14 5 0M17 18c1-8 3-8 4 0"},
        {"fold", "Wavefolder", 3, {"in"}, {"out"}, {n("amt", "Amount", 0, 100, 45, "%")}, 4, 2, "M2 12c2-8 4-8 5 0s3 8 5 0 3-8 5 0 3 8 5 0"},
        {"drive", "Drive", 3, {"in"}, {"out"}, {n("drive", "Drive", 0, 100, 40, "%")}, 4, 2, "M2 18c4 0 5-12 10-12s6 0 10 0"},
        {"crush", "Bitcrush", 3, {"in"}, {"out"}, {n("bits", "Bits", 2, 12, 5, "")}, 4, 2, "M2 18h4v-4h4v-4h4V6h4V3h4"},
        {"ring", "Ring mod", 3, {"in"}, {"out"}, {n("ratio", "Ratio", .25, 8, 1.5, "x")}, 4, 2, "M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zM12 8a4 4 0 1 0 0 8 4 4 0 0 0 0-8z"},
        {"adsr", "Envelope", 4, {}, {"cv"}, {n("a", "A", .001, 3, .01, "s", true), n("d", "D", .01, 3, .3, "s", true), n("s", "S", 0, 1, .5, "x%"), n("r", "R", .01, 4, .4, "s", true)}, 6, 3,
         "M2 20 6 4l5 8h7l4 8"},
        {"lfo", "LFO", 4, {}, {"cv"}, {n("rate", "Rate", .05, 20, 3, "Hz", true), wave("sine")}, 5, 3, "M2 12c3-8 6-8 9 0s6 8 9 0"},
        {"ad", "AD env", 4, {}, {"cv"}, {n("a", "A", .001, 2, .005, "s", true), n("d", "D", .01, 4, .4, "s", true)}, 4, 3, "M2 20 6 4c3 10 8 15 16 16"},
        {"sh", "Sample & hold", 4, {}, {"cv"}, {n("rate", "Rate", .5, 40, 8, "Hz", true)}, 4, 2, "M2 15h4V8h4v9h4V5h4v7h4"},
        {"vca", "Amp", 5, {"in", "cv"}, {"out"}, {}, 2, 2, "M4 18 12 5l8 13zM9 14h6"},
        {"mix", "Mixer", 5, {"a", "b"}, {"out"}, {}, 2, 2, "M4 6l8 6-8 6M12 12h8M4 12h3"},
        {"atten", "Attenuvert", 5, {"in"}, {"out"}, {n("amt", "Amount", -1, 1, .5, "")}, 3, 2, "M4 20 20 4M7 7h4M5 9V5M15 17h4"},
        {"slew", "Slew", 5, {"in"}, {"out"}, {n("time", "Time", .002, 1, .08, "s", true)}, 3, 2, "M2 18h5l8-12h7"},
        {"delay", "Delay", 6, {"in"}, {"out"}, {n("time", "Time", .01, 1, .25, "s", true), n("fb", "Feedback", 0, 90, 40, "%")}, 4, 3, "M3 6v12M9 9v6M14 10.5v3M19 11.5v1"},
        {"chorus", "Chorus", 6, {"in"}, {"out"}, {n("rate", "Rate", .05, 5, .6, "Hz", true), n("depth", "Depth", 0, 100, 40, "%"), n("mix", "Mix", 0, 100, 50, "%")}, 4, 3,
         "M2 12c3-6 6-6 9 0s6 6 9 0M2 15c3-6 6-6 9 0s6 6 9 0"},
        {"pan", "Pan", 6, {"in", "cv"}, {"out"}, {n("pan", "Pan", -1, 1, 0, ""), n("mod", "Env", 0, 100, 50, "%")}, 3, 3, "M4 18a8 8 0 0 1 16 0M12 18l4-7"},
        {"verb", "Reverb", 6, {"in"}, {"out"}, {n("size", "Size", .3, 6, 1.8, "s", true), n("mix", "Mix", 0, 100, 35, "%")}, 4, 3, "M3 12h2M7 8v8M11 5v14M15 8v8M19 10v4"},
        // eleven of Rosetta's sound engines (engine/core/macro_osc.h): two dials each, and a socket that moves each dial
        sound("swarm", "Swarm", "Wander", 30, "Spread", 20, "M2 16 7 9v7l5-9v9l5-11v11l5-7"),
        sound("bend", "Bend", "Bend", 40, "Tones", 40, "M2 12c2-9 4-9 5-2s2 8 4 2 2-9 4-2 2 10 7 0"),
        sound("arcade", "Arcade", "Chord", 55, "Speed", 45, "M2 18h4v-4h4v-4h4V6h4v8h4"),
        sound("endless", "Endless", "Drift", 70, "Octaves", 40, "M3 20 9 4M9 20 15 4M15 20 21 4"),
        sound("kick", "Kick storm", "Land", 20, "Fall", 50, "M2 12c1-9 2-9 3 0s2 9 4 0 4-9 6 0 3 5 7 0"),
        sound("dust", "Dust loop", "Bright", 60, "Change", 40, "M4 12a8 8 0 1 0 3-6M7 2v4h4M10 12h.1M14 10h.1M13 15h.1"),
        sound("modem", "Modem", "Speed", 40, "Bits", 30, "M2 17V7h3v10h6V7h2v10h2V7h5v10h2"),
        sound("rain", "Rain", "Dense", 40, "Drops", 50, "M7 4v5M13 3v7M18 6v5M5 14v5M11 14v6M17 15v4"),
        sound("chord", "Chord key", "Wave", 60, "Top", 0, "M4 18h16M4 14h16M4 10h16M4 6h16"),
        sound("reed", "Reed", "Mouth", 45, "Ring", 40, "M3 14V6h3v10M9 17V6h3v13M15 20V6h3v16M2 6h18"),
        sound("papel", "Papel picado", "Holes", 45, "Turn", 30, "M3 4h18v12l-3 4-3-4-3 4-3-4-3 4-3-4zM9 9h.1M15 9h.1M12 12h.1"),
    };
  }();
  return all;
}

const Kind* kind(const std::string& type) {
  for (auto& k : kinds()) if (k.type == type) return &k;
  return nullptr;
}
const Knob* Kind::knob(const std::string& k) const {
  for (auto& q : knobs) if (q.p.k == k) return &q;
  return nullptr;
}

double Mod::num(const Knob& k) const {
  const Value v = raw.get("p").get(k.p.k);
  return v.isNum() ? v.num() : k.p.def;
}
std::string Mod::word(const Knob& k) const {
  const Value v = raw.get("p").get(k.p.k);
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) return std::to_string((int)v.num());  // the Sub osc's octave
  return k.p.unit.empty() ? k.opts[0] : k.p.unit;
}

Patch Patch::read(const Value& g) {
  Patch p;
  const Value M = g.get("mods"), C = g.get("cables");
  for (size_t i = 0; i < M.size(); ++i) {
    const Value m = M.at(i);
    p.mods.push_back({std::string(m.get("id").str()), std::string(m.get("type").str()), m.get("x").isNum() ? m.get("x").num() : 0,
                      m.get("y").isNum() ? m.get("y").num() : 0, m});
  }
  for (size_t i = 0; i < C.size(); ++i) {
    const Value c = C.at(i);
    p.cables.push_back({std::string(c.get("a").str()), std::string(c.get("b").str()), (int)c.get("ao").num(), (int)c.get("bi").num()});
  }
  if (g.get("v").isNum() && g.get("v").num() == 3) return p;
  std::set<double> rows;
  for (auto& m : p.mods) rows.insert(m.y);
  double y = 0;
  std::vector<std::pair<double, double>> to(p.mods.size());
  for (double row : rows) {
    std::vector<size_t> in;
    for (size_t i = 0; i < p.mods.size(); ++i) if (p.mods[i].y == row) in.push_back(i);
    std::stable_sort(in.begin(), in.end(), [&](size_t a, size_t b) { return p.mods[a].x < p.mods[b].x; });
    double x = 0;
    int tall = 0;
    for (size_t i : in) {
      const Kind* k = kind(p.mods[i].type);
      to[i] = {x, y};
      x += (k ? k->w : 4) + 1;
      tall = std::max(tall, k ? k->h : 3);
    }
    y += tall;
  }
  for (size_t i = 0; i < p.mods.size(); ++i) { p.mods[i].x = to[i].first; p.mods[i].y = to[i].second; }
  return p;
}

Value Patch::write() const {
  std::vector<Value> ms, cs;
  for (auto& m : mods) {
    Value v = m.raw;
    if (!v.get("x").isNum() || v.get("x").num() != m.x) v = fm::objWith(v, fm::key("x"), Value::num(m.x));
    if (!v.get("y").isNum() || v.get("y").num() != m.y) v = fm::objWith(v, fm::key("y"), Value::num(m.y));
    ms.push_back(v);
  }
  for (auto& c : cables) {
    fm::ObjBuilder o;
    o.set(fm::key("a"), Value::str(c.a));
    o.set(fm::key("ao"), Value::num(c.ao));
    o.set(fm::key("b"), Value::str(c.b));
    o.set(fm::key("bi"), Value::num(c.bi));
    cs.push_back(o.build());
  }
  fm::ObjBuilder g;
  g.set(fm::key("mods"), fm::makeArr(std::move(ms)));
  g.set(fm::key("cables"), fm::makeArr(std::move(cs)));
  g.set(fm::key("v"), Value::num(3));
  return g.build();
}

int Patch::find(const std::string& id) const {
  for (size_t i = 0; i < mods.size(); ++i) if (mods[i].id == id) return (int)i;
  return -1;
}

void Patch::set(int m, const std::string& k, const Value& v) {
  Value p = mods[m].raw.get("p");
  if (!p.isObj()) p = fm::ObjBuilder().build();
  mods[m].raw = fm::objWith(mods[m].raw, fm::key("p"), fm::objWith(p, fm::key(k), v));
}

namespace {
// the nearest free place at or right below x, y
SkPoint freeAt(const Patch& p, const Kind& k, double px, double py) {
  auto taken = [&](double x, double y) {
    for (auto& m : p.mods) {
      const Kind* q = kind(m.type);
      const int w = q ? q->w : 4, h = q ? q->h : 3;
      if (x < m.x + w && x + k.w > m.x && y < m.y + h && y + k.h > m.y) return true;
    }
    return false;
  };
  for (int r = 0; r < 40; ++r)
    for (int dy = 0; dy <= r; ++dy)
      for (int dx = 0; dx <= r; ++dx)
        if (std::max(dx, dy) == r && !taken(px + dx, py + dy)) return {(float)(px + dx), (float)(py + dy)};
  return {(float)px, (float)py};
}
}  // namespace

int Patch::add(const std::string& type, double x, double y) {
  const Kind* k = kind(type);
  if (!k) return -1;
  fm::ObjBuilder p, m;
  for (auto& q : k->knobs) p.set(fm::key(q.p.k), q.list() ? Value::str(q.p.unit.empty() ? q.opts[0] : q.p.unit) : Value::num(q.p.def));
  const SkPoint at = freeAt(*this, *k, x, y);
  const std::string id = fm::edits::newId();
  m.set(fm::key("id"), Value::str(id));
  m.set(fm::key("type"), Value::str(type));
  m.set(fm::key("p"), p.build());
  mods.push_back({id, type, at.x(), at.y(), m.build()});
  return (int)mods.size() - 1;
}

int Patch::copy(int i) {
  const Kind* k = kind(mods[i].type);
  if (!k) return -1;
  Mod m = mods[i];
  const SkPoint at = freeAt(*this, *k, m.x, m.y + k->h);
  m.id = fm::edits::newId();
  m.x = at.x();
  m.y = at.y();
  m.raw = fm::objWith(m.raw, fm::key("id"), Value::str(m.id));
  mods.push_back(std::move(m));
  return (int)mods.size() - 1;
}

void Patch::remove(int i) {
  const std::string id = mods[i].id;
  mods.erase(mods.begin() + i);
  std::erase_if(cables, [&](const Cable& c) { return c.a == id || c.b == id; });
}

void Patch::plug(const std::string& a, int ao, const std::string& b, int bi) {
  std::erase_if(cables, [&](const Cable& c) { return c.b == b && c.bi == bi; });
  cables.push_back({a, b, ao, bi});
}

static SkRect boxOf(const Mod& m, const Kind& k) {
  return SkRect::MakeXYWH((float)m.x * kCell + 1.5f, (float)m.y * kCell + 1.5f, k.w * kCell - 3, k.h * kCell - 3);
}

SkRect Patch::bounds() const {
  SkRect r = SkRect::MakeEmpty();
  bool any = false;
  for (auto& m : mods)
    if (const Kind* k = kind(m.type)) {
      const SkRect b = boxOf(m, *k);
      if (!any) r = b;
      else r.join(b);
      any = true;
    }
  return any ? r : SkRect::MakeWH(kCell * 6, kCell * 4);
}

Layout layout(const Mod& m, const Kind& k) {
  Layout L;
  const SkRect T = L.box = boxOf(m, k);
  for (size_t i = 0; i < k.ins.size(); ++i) L.ins.push_back({T.left() + 7, T.top() + 24 + i * 16});
  for (size_t i = 0; i < k.outs.size(); ++i) L.outs.push_back({T.right() - 7, T.top() + 24 + i * 16});
  const float cl = T.left() + (k.ins.empty() ? 5 : 15), cr = T.right() - (k.outs.empty() ? 5 : 15), cb = T.bottom() - 3;
  float ct = T.top() + 15;
  std::vector<const Knob*> nums, words;
  for (auto& q : k.knobs) (q.list() ? words : nums).push_back(&q);
  if (!words.empty()) {
    const float each = (cr - cl) / words.size();
    for (size_t j = 0; j < words.size(); ++j) {
      const float x0 = cl + each * j, ow = std::min(each / words[j]->opts.size(), words[j]->p.k == "wave" ? 16.f : 26.f);
      for (size_t i = 0; i < words[j]->opts.size(); ++i) {
        const SkRect h = SkRect::MakeXYWH(x0 + i * ow, ct, ow - 1.5f, 12);
        L.ctls.push_back({Ctl::Opt, words[j], words[j]->opts[i], h.centerX(), h.centerY(), 0, h});
      }
    }
    ct += 14;
  }
  if (k.type == "adsr" || k.type == "ad") {
    const float r = 7, cy = cb - 14, sw = (cr - cl) / nums.size();
    for (size_t i = 0; i < nums.size(); ++i) {
      const float cx = cl + sw * (i + .5f);
      L.ctls.push_back({Ctl::Med, nums[i], "", cx, cy, r, SkRect::MakeXYWH(cx - sw / 2, cy - r - 3, sw, r * 2 + 16)});
    }
    L.screen = SkRect::MakeLTRB(cl, ct + 1, cr, cy - r - 4);
  } else {
    const size_t big = std::min<size_t>(nums.size(), T.width() >= 140 ? 2 : 1), rest = nums.size() - big;
    const float kb = cb - (rest ? 13 : 0), r = T.height() >= 80 ? 10 : 8, cy = ct + (kb - ct) / 2 + 1;
    auto dial = [&](const Knob* q, float cx) { L.ctls.push_back({Ctl::Big, q, "", cx, cy, r, SkRect::MakeXYWH(cx - r - 6, cy - r - 9, r * 2 + 12, r * 2 + 18)}); };
    if (big == 2) {
      dial(nums[0], cl + r + 5);
      dial(nums[1], cr - r - 5);
      L.screen = SkRect::MakeLTRB(cl + 2 * r + 13, ct + 2, cr - 2 * r - 13, kb - 2);
    } else if (big == 1) {
      const bool side = T.width() >= 100;
      const float cx = side ? cl + r + 5 : (cl + cr) / 2;
      dial(nums[0], cx);
      if (side) L.screen = SkRect::MakeLTRB(cx + r + 8, ct + 2, cr, kb - 2);
    } else {
      L.screen = SkRect::MakeLTRB(cl, ct + 2, cr, kb - 2);
    }
    for (size_t i = 0; i < rest; ++i) {
      const float sw = (cr - cl) / rest, ty = cb - 6;
      L.ctls.push_back({Ctl::Text, nums[big + i], "", cl + sw * (i + .5f), ty, 0, SkRect::MakeXYWH(cl + sw * i + 1, ty - 5, sw - 2, 11)});
    }
  }
  if (L.screen.width() < 14 || L.screen.height() < 8) L.screen.setEmpty();
  return L;
}

bool liveNumber(const Value& g, const std::string& key, std::string& name, double& v) {
  if (key.rfind("gk:", 0) != 0) return false;
  const size_t c = key.find(':', 3);
  if (c == std::string::npos) return false;
  const int i = std::atoi(key.c_str() + 3);
  const std::string k = key.substr(c + 1);
  const Value M = g.get("mods");
  if (i < 0 || (size_t)i >= M.size()) return false;
  const Value x = M.at((size_t)i).get("p").get(k);
  if (!x.isNum()) return false;
  name = "g" + std::to_string(i) + "_" + k;
  v = x.num();
  return true;
}

}  // namespace fn::dev::grid
