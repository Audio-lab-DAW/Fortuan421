// Fortuan Native (task NUI stage 9): the Modulators tab (mods.h).
#include "devices/mods.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#include "devices/inst_pics.h"
#include "devices/note_lengths.h"
#include "devices/panel.h"
#include "devices/pic_switch.h"
#include "song/knobs.h"
#include "song/mod_dials.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;

namespace {
constexpr double kPi = 3.14159265358979323846;

struct ModType { const char* id; const char* name; SkColor color; };
const ModType kTypes[] = {{"lfo", "LFO", 0xff4cc9f0},   {"rnd", "Random", 0xff6ee7b7}, {"steps", "Steps", 0xffb583ff},
                          {"env", "Envelope", 0xfff5c84c}, {"side", "Sidechain", 0xffff7a7a}, {"prs", "Pressure", 0xffa3e05a},  // colour: as below
                          {"vmap", "Vector Map", 0xff3ee0c0}, {"sigil", "Sigil", 0xfff2b35e},  // colour: as below
                          {"tide", "Tide", 0xff5fd0e6}, {"weather", "Weather", 0xff7cc4e8}, {"web", "Web", 0xffe6ebf2},  // colour: as below
                          {"morph", "Morph pad", 0xffff9ecb}, {"pass", "Pass count", 0xffff9f68}};  // colour: each kind of modulator keeps its own in every theme
const ModType& typeOf(std::string_view t) {
  for (auto& m : kTypes) if (t == m.id) return m;
  return kTypes[0];
}
// the rates: names and their length in beats (p.sync is in beats)
const std::pair<const char*, double> kSync[] = {{"1/32", .125}, {"1/16T", 1 / 6.0}, {"1/16", .25}, {"1/8T", 1 / 3.0}, {"1/8", .5},
                                                {"1/4T", 2 / 3.0}, {"1/4", 1}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8},
                                                {"4 bars", 16}, {"8 bars", 32}, {"16 bars", 64}};
constexpr int kSyncN = 13, kSyncBar = 8;
// in the engine's order (core/mod_graph.h)
const char* kShapes[] = {"Sine", "Triangle", "Saw up", "Saw down", "Square", "Random", "Smooth random"};
constexpr int kShapeN = 7;
const char* kLoops[] = {"Once", "Loop", "Loop, no sustain"};
const char* kRestart[] = {"With the song", "On every note", "Free", "With the part"};
constexpr int kRestartN = 4, kWithPart = 3;
const char* kRestartTip = "Where it starts over. With the part: at the start of each part of the song, and in Live each time the part comes round";
// Ramp: a saw that rises once over the part and falls back at its start; not a shape of its own in the song
bool isRamp(const Value& p) { return p.get("sh").isNum() && p.get("sh").num() == 2 && p.get("rt").isNum() && p.get("rt").num() == kWithPart && p.get("sync").isNum() && p.get("sync").num() == 0; }
constexpr int kPassMost = 32;

double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() ? v.num() : v.isBool() ? v.boolean() : d; }
bool flag(const Value& o, const char* k, bool d) { Value v = o.get(k); return v.isBool() ? v.boolean() : v.isNum() ? v.num() != 0 : d; }

uint32_t hash(uint32_t x) { x ^= x >> 16; x *= 0x7feb352d; x ^= x >> 15; x *= 0x846ca68b; x ^= x >> 16; return x; }

double pressCurve(int feel, double x) { return std::pow(std::clamp(x, 0.0, 1.0), feel == 1 ? .6 : feel == 3 ? 1.7 : 1.0); }

// is one of the newer shapes or tools on? then its picture is worked out as the engine does it
bool shopped(const Value& m) {
  const Value p = m.get("p");
  const al::shop::Par s = song::modShop(m);
  return s.on() || p.get("how").isStr() || (m.get("type").str() == "lfo" && num(p, "sh", 0) >= kShapeN);
}

// the modulator's value 0..1 at phase t (cycles); a picture, not the engine (which runs the real ones)
double shapeAt(const Value& m, double t) {
  std::string_view ty = m.get("type").str();
  Value p = m.get("p");
  double f = t - std::floor(t);
  if (ty == "lfo") {
    int sh = (int)num(p, "sh", 0);
    if (sh >= 5) {
      double k = std::floor(t * 4), a = (hash((uint32_t)(k + 1000)) % 1000) / 999.0, b = (hash((uint32_t)(k + 1001)) % 1000) / 999.0;
      return sh == 5 ? a : a + (b - a) * (0.5 - 0.5 * std::cos((t * 4 - k) * kPi));
    }
    return sh == 1 ? 1 - std::fabs(2 * f - 1) : sh == 2 ? f : sh == 3 ? 1 - f : sh == 4 ? (f < .5 ? 1 : 0) : 0.5 + 0.5 * std::sin(f * 2 * kPi);
  }
  if (ty == "rnd") {
    double k = std::floor(t * 4);
    double a = (hash((uint32_t)(k + 1000)) % 1000) / 999.0, b = (hash((uint32_t)(k + 1001)) % 1000) / 999.0;
    int mode = (int)num(p, "mode", 0);
    if (mode == 0) return a;
    double u = t * 4 - k;
    return a + (b - a) * (0.5 - 0.5 * std::cos(u * kPi));
  }
  if (ty == "steps") {
    Value st = p.get("st");
    int n = std::clamp((int)num(p, "n", 16), 1, 32);
    int i = std::min(n - 1, (int)(f * n));
    return st.size() > (size_t)i ? st.at(i).num() : 0;
  }
  if (ty == "pass") {  // a stair: up to the count, then it stays or starts again
    const int n = std::clamp((int)std::lround(num(p, "n", 4)), 2, 64), k = (int)(f * 2 * n);
    return double(num(p, "mode", 0) != 0 ? k % n : std::min(k, n - 1)) / (n - 1);
  }
  if (ty == "env") {  // attack, decay to sustain, hold, release over one "note"
    double a = num(p, "a", 10), d = num(p, "d", 200), s = num(p, "s", .6), r = num(p, "r", 300);
    if (const int loop = (int)num(p, "loop", 0)) {  // three laps of it
      const double low = loop == 1 ? s : 0, tail = loop == 1 ? r : 0, lap = std::max(10.0, a + d + tail), at = std::fmod(f * 3, 1.0) * lap;
      if (at < a) return at / a;
      if (at < a + d) return 1 - (1 - low) * (at - a) / d;
      return tail > 0 ? low * std::exp(-3 * (at - a - d) / tail) : 0;
    }
    double total = a + d + r + 400, ms = f * total;
    if (ms < a) return ms / std::max(1.0, a);
    if (ms < a + d) return 1 - (1 - s) * (ms - a) / std::max(1.0, d);
    if (ms < a + d + 400) return s;
    return s * std::max(0.0, 1 - (ms - a - d - 400) / std::max(1.0, r));
  }
  if (ty == "prs") return pressCurve((int)num(p, "cv", 2), f);  // a finger pressing harder and harder
  // side: a kick pumping (fast attack, release)
  double rl = num(p, "rl", 120) / 500.0;
  double v = std::exp(-std::fmod(f * 4, 1.0) / std::max(0.02, rl));
  return flag(p, "inv", true) ? 1 - v : v;
}

std::string newId() {
  static unsigned n = 0;
  auto t = std::chrono::steady_clock::now().time_since_epoch().count();
  return "m" + std::to_string((unsigned long long)(t / 1000) % 100000000ULL) + std::to_string(++n);
}

Value newMod(const std::string& type, const std::string& device) {  // the page's modNew
  fm::ObjBuilder p;
  auto set = [&](const char* k, Value v) { p.set(fm::key(k), v); };
  if (type == "lfo") { set("sh", Value::num(0)); set("sync", Value::num(4)); set("hz", Value::num(1)); set("syn", Value::boolean(true)); set("ph", Value::num(0)); set("uni", Value::boolean(false)); set("amt", Value::num(1)); }
  else if (type == "rnd") { set("mode", Value::num(1)); set("sync", Value::num(1)); set("amt", Value::num(1)); set("uni", Value::boolean(false)); }
  else if (type == "pass") { set("n", Value::num(4)); set("mode", Value::num(0)); set("amt", Value::num(1)); }
  else if (type == "env") { set("a", Value::num(10)); set("d", Value::num(200)); set("s", Value::num(.6)); set("r", Value::num(300)); }
  else if (type == "side") { set("src", Value::str("")); set("at", Value::num(5)); set("rl", Value::num(120)); set("inv", Value::boolean(true)); set("th", Value::num(-40)); }
  else if (type == "prs") { set("cv", Value::num(2)); set("sm", Value::num(30)); set("amt", Value::num(1)); }
  else {
    set("n", Value::num(16)); set("sync", Value::num(1)); set("gl", Value::num(.2)); set("v2", Value::num(1));
    std::vector<Value> st;
    for (int i = 0; i < 16; ++i) st.push_back(Value::num(i % 4 == 0 ? 1 : i % 2 ? .3 : .6));
    set("st", fm::makeArr(std::move(st)));
  }
  fm::ObjBuilder m;
  m.set(fm::key("id"), Value::str(newId()));
  m.set(fm::key("type"), Value::str(type));
  m.set(fm::key("p"), type == "vmap" ? song::vmDefaults("orbit") : type == "sigil" ? song::sgDefaults("round") : type == "tide" ? song::tmDefaults("swell") : type == "weather" ? song::wtDefaults("change") : type == "web" ? song::wbDefaults("rubber") : type == "morph" ? song::mpDefaults() : p.build());
  m.set(fm::key("routes"), fm::emptyArr());
  if (!device.empty()) m.set(fm::key("dev"), Value::str(device));
  return m.build();
}

Value withAt(const Value& arr, size_t i, Value v) {
  std::vector<Value> xs;
  for (size_t k = 0; k < arr.size(); ++k) xs.push_back(k == i ? v : arr.at(k));
  if (i >= arr.size()) xs.push_back(v);
  return fm::makeArr(std::move(xs));
}
Value without(const Value& arr, size_t i) {
  std::vector<Value> xs;
  for (size_t k = 0; k < arr.size(); ++k) if (k != i) xs.push_back(arr.at(k));
  return fm::makeArr(std::move(xs));
}

}  // namespace

Value newModulator(const std::string& type) { return newMod(type, ""); }

// ---------------------------------------------------------------- picture
// the orbit in the corner of an LFO's picture (the old app's): one lap a cycle, counter-clockwise from the right. The ring and
// the rate are part of the picture, the dot and the degrees move over it
static SkRect orbitAt(const SkRect& b) { return SkRect::MakeXYWH(b.right() - 27, b.top() + 6, 18, 18); }
constexpr float kReadRow = 20;  // the row at the top that belongs to them: the wave stays under it

void ModPicture::follow(double beat, double bpm) {
  double ph = -1;
  if (orbit && mod.get("type").str() == "lfo") {
    const Value p = mod.get("p");
    const double per = num(p, "sync", 4);
    // the engine says no phase of its own: known here is the LFO that follows the song's beat
    if (flag(p, "syn", true) && (int)num(p, "rt", 0) == 0 && per > 0) { ph = beat / per + num(p, "ph", 0); ph -= std::floor(ph); }
  }
  if (std::fabs(bpm - fBpm) > 1e-6) { fBpm = bpm; invalidate(); }
  if (std::lround(ph * 360) == std::lround(fPhase * 360)) return;
  fPhase = ph;
  overlayMoved();
}

void ModPicture::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (fPhase < 0 || !orbit) return;
  const SkRect o = orbitAt(bounds());
  const float a = (float)(fPhase * 2 * kPi);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(x.th.unit);
  c->drawCircle(o.centerX() + std::cos(a) * 9, o.centerY() - std::sin(a) * 9, 2, p);
  char t[16];
  std::snprintf(t, sizeof t, "%d\u00b0", (int)std::lround(fPhase * 360) % 360);
  SkFont f = x.text.mono();
  f.setSize(8);
  const float w = utf8::width(f, t);
  utf8::draw(c, t, o.left() - 6 - w, o.centerY() + 3, f, p);
}

// the wave after its tools, and faint behind it what it was before them
void ModPicture::waves(SkCanvas* c, const SkRect& r, SkColor col) const {
  const std::string_view ty = mod.get("type").str();
  const Value P = mod.get("p");
  const int sh = (int)num(P, "sh", 0);
  const al::shop::Par S = song::modShop(mod);
  const bool lfo = ty == "lfo", steps = ty == "steps";
  const double turns = steps ? std::clamp((int)num(P, "n", 16), 2, 16) : !lfo || sh == 5 || sh == 6 || sh == kShapeN + al::shop::WANDER ? 8 : sh == kShapeN + al::shop::ALTERNATING ? 4 : 2;
  const bool one = steps ? !flag(P, "bi", false) : flag(P, "uni", false), wide = S.f[0] == al::shop::SPRING || S.f[1] == al::shop::SPRING;
  const double most = wide ? al::shop::kMost : 1;
  SkPaint s;
  s.setAntiAlias(true);
  s.setStyle(SkPaint::kStroke_Style);
  for (const bool plain : {true, false}) {
    if (plain && !S.on()) continue;
    song::ModWave w(mod, plain);
    SkPathBuilder b;
    constexpr int N = 320;
    for (int i = 0; i <= N; ++i) {
      double v = w.at(turns * i / N);
      if (one) v = P.get("how").str() == "up" ? v * 2 + 1 : v * 2 - 1;
      const SkPoint q{r.left() + r.width() * i / N, r.centerY() - (float)(std::clamp(v / most, -1.0, 1.0)) * r.height() / 2};
      i ? b.lineTo(q) : b.moveTo(q);
    }
    s.setStrokeWidth(plain ? 1.f : 2.f);
    s.setColor(withAlpha(col, plain ? 0.35f : 1.f));
    c->drawPath(b.detach(), s);
  }
}

void ModPicture::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(x.th.display);
  c->drawRRect(cornered(b, 6), p);
  if (mod.isNull()) return;
  const ModType& T = typeOf(mod.get("type").str());
  SkRect r = b.makeInset(8, 10);
  if (orbit && mod.get("type").str() == "lfo") r.fTop += kReadRow;
  p.setColor(withAlpha(x.th.line, 0.5f));
  c->drawLine(r.left(), r.centerY(), r.right(), r.centerY(), p);
  if (mod.get("type").str() == "steps") {
    Value P = mod.get("p");
    int n = std::clamp((int)num(P, "n", 16), 1, 32);
    Value st = P.get("st");
    float w = r.width() / n;
    for (int i = 0; i < n; ++i) {
      double v = st.size() > (size_t)i ? st.at(i).num() : 0;
      p.setColor(withAlpha(T.color, 0.25f + 0.6f * (float)v));
      c->drawRect(SkRect::MakeLTRB(r.left() + i * w + 1, r.bottom() - float(v) * r.height(), r.left() + (i + 1) * w - 1, r.bottom()), p);
    }
    if (shopped(mod)) waves(c, r, T.color);
    return;
  }
  SkPath path;
  const int N = mod.get("type").str() == "pass" ? 400 : 120;
  double cycles = mod.get("type").str() == "env" || mod.get("type").str() == "prs" || mod.get("type").str() == "pass" ? 1 : 2;
  double ph = num(mod.get("p"), "ph", 0);
  const bool real = shopped(mod) && mod.get("type").str() != "env" && mod.get("type").str() != "side" && mod.get("type").str() != "prs";
  if (real) waves(c, r, T.color);
  for (int i = 0; i <= N && !real; ++i) {
    double t = i / double(N) * cycles * (cycles == 1 ? 0.9999 : 1) + ph;
    float y = r.bottom() - float(shapeAt(mod, t)) * r.height();
    float xx = r.left() + r.width() * i / N;
    if (i) path.lineTo(xx, y); else path.moveTo(xx, y);
  }
  SkPaint s;
  s.setAntiAlias(true);
  s.setStyle(SkPaint::kStroke_Style);
  s.setStrokeWidth(2);
  s.setColor(T.color);
  if (!real) {
    c->drawPath(path, s);
    path.lineTo(r.right(), r.bottom());
    path.lineTo(r.left(), r.bottom());
    path.close();
    p.setColor(withAlpha(T.color, 0.12f));
    c->drawPath(path, p);
  }
  if (orbit && mod.get("type").str() == "lfo") {
    const SkRect o = orbitAt(b);
    s.setStrokeWidth(1);
    s.setColor(x.th.mut);
    c->drawOval(o, s);
    for (int q = 0; q < 4; ++q) {
      const float a = (float)(q * kPi / 2), u = std::cos(a), v = -std::sin(a);
      c->drawLine(o.centerX() + u * 6.5f, o.centerY() + v * 6.5f, o.centerX() + u * 11, o.centerY() + v * 11, s);
    }
    const Value P = mod.get("p");
    const double per = num(P, "sync", 4), hz = flag(P, "syn", true) && per > 0 ? fBpm / 60 / per : num(P, "hz", 1);
    char t[24];
    if (flag(P, "syn", true) && per <= 0) std::snprintf(t, sizeof t, "once a part");
    else std::snprintf(t, sizeof t, hz < 10 ? "%.3f Hz" : "%.1f Hz", hz);
    SkFont f = x.text.mono();
    f.setSize(8);
    p.setColor(x.th.unit);
    utf8::draw(c, t, o.left() - 32 - utf8::width(f, t), o.centerY() + 3, f, p);
  }
}

bool ModPicture::pointer(const PointerEvent& e, SkPoint q) {
  if (mod.get("type").str() != "steps") return false;
  if (e.kind == PointerEvent::Down) fDrag = true;
  if (e.kind == PointerEvent::Up) { fDrag = false; return true; }
  if (!fDrag) return e.kind == PointerEvent::Down;
  SkRect r = bounds().makeInset(8, 10);
  int n = std::clamp((int)num(mod.get("p"), "n", 16), 1, 32);
  int i = std::clamp((int)((q.x() - r.left()) / r.width() * n), 0, n - 1);
  double v = std::clamp(double((r.bottom() - q.y()) / r.height()), 0.0, 1.0);
  if (onStep) onStep(i, v);
  return true;
}

// ---------------------------------------------------------------- the tab
ModulatorsView::ModulatorsView(bool inDevice) : fIn(inDevice) {
  clips = true;
  View* mid = this;
  if (fIn) {  // a head, the picture beside the controls, the knobs it moves
    gap(4).padding(5, 7).alignItems(3);
    fTabs = add<View>();
    fTabs->row().gap(4).alignItems(1);
    mid = add<View>();
    mid->row().gap(8).alignItems(0).grow(1).shrink(1);
    fPic = mid->add<ModPicture>();
    fPic->width(96).height(96);  // 8 points go to the routes under it: a route's dial needs 56 with its number (ui::Dial, a trim is 50 high)
  } else {
    row().gap(8).padding(6, 8).alignItems(0);
    fTabs = add<View>();
    fTabs->width(150).gap(3);
    fPic = add<ModPicture>();
  }
  fPic->onStep = [this](int i, double v) {
    Value m = fMods.at((size_t)fSel);
    Value st = m.get("p").get("st");
    setP("st", withAt(st, (size_t)i, Value::num(std::round(v * 100) / 100)));
  };
  fBody = mid->add<View>();
  fBody->grow(1).gap(4);
  if (fIn) {
    auto* sc = add<ScrollView>();
    sc->height(56);
    fRoutes = sc->content();
  }
}

void ModulatorsView::set(const Value& mods, const std::string& track, const DeviceDef* def, const std::string& id) {
  fMods = mods.isArr() ? mods : fm::emptyArr();
  fTrack = track;
  fFocus = def;
  fFocusId = id;
  fSel = std::clamp(fSel, 0, std::max(0, count() - 1));
  rebuild();
}

void ModulatorsView::select(int i) {
  fSel = std::clamp(i, 0, std::max(0, count() - 1));
  later();
}

std::string ModulatorsView::pidFor(const std::string& k) const {
  if (fFocusId == "inst") return "i:" + fTrack + ":" + k;
  return "f:" + fTrack + ":" + fFocusId + ":" + k;
}

std::string ModulatorsView::knobName(const std::string& pid) const {
  if (tracks)
    if (const song::Knob k = song::findKnob(tracks(), pid)) return fFocus && pid == pidFor(k.key) ? k.label : k.name();
  size_t a = pid.rfind(':');
  std::string k = a == std::string::npos ? pid : pid.substr(a + 1);
  if (fFocus && pid == pidFor(k))
    for (auto& p : fFocus->params) if (p.k == k) return p.label;
  return k + " (removed)";
}

std::string ModulatorsView::modName(const Value& mods, int i) {
  return std::string(typeOf(mods.at((size_t)i).get("type").str()).name) + " " + std::to_string(i + 1);
}

std::vector<std::pair<std::string, std::string>> ModulatorsView::types(bool pad) {
  std::vector<std::pair<std::string, std::string>> o;
  for (auto& t : kTypes) if (pad || std::string_view(t.id) != "morph") o.push_back({t.id, t.name});
  return o;
}

std::vector<ui::MenuItem> ModulatorsView::targets() {
  std::vector<ui::MenuItem> items, more;
  if (fFocus && fFocus->automates()) for (auto& p : fFocus->params) items.push_back({p.label, [this, k = p.k] { addRoute(k); }});
  if (tracks) {
    const Value T = tracks();
    int ti = -1;
    for (size_t i = 0; i < T.size(); ++i) if (T.at(i).get("id").str() == fTrack) ti = (int)i;
    const std::string own = fFocus ? pidFor("") : "-";
    std::string dev;
    for (const song::Knob& k : song::knobsOf(T, ti)) {
      if (k.pid.rfind(own, 0) == 0) continue;  // the focused device's stand above
      if (k.kind == song::Knob::Mod && fSel < count() && song::modLoops(fMods, std::string(fMods.at((size_t)fSel).get("id").str()), k.pid)) continue;
      ui::MenuItem m{k.label, [this, pid = k.pid] { addPid(pid); }};
      if (k.device.empty()) { more.push_back(m); continue; }
      const std::string id = k.pid.substr(0, k.pid.size() - k.key.size());
      if (id != dev) { dev = id; more.push_back(ui::MenuItem{k.device}); }
      more.back().kids.push_back(m);
    }
  }
  if (!items.empty() && !more.empty()) items.push_back({"-"});
  for (auto& m : more) items.push_back(std::move(m));
  if (items.empty()) items.push_back(ui::MenuItem{"No knobs", nullptr, "", false, false, false, true});
  return items;
}

std::vector<ui::MenuItem> ModulatorsView::sources() {
  std::vector<ui::MenuItem> items;
  const std::string cur(fMods.at((size_t)fSel).get("p").get("src").str());
  bool found = false;
  const Value T = tracks ? tracks() : Value();
  for (size_t i = 0; i < T.size(); ++i) {
    const std::string id(T.at(i).get("id").str());
    if (id == fTrack || id.empty() || id == "@master") continue;
    ui::MenuItem m{std::string(T.at(i).get("name").str()), [this, id] { setP("src", Value::str(id)); later(); }};
    m.check = true;
    m.checked = id == cur;
    found = found || m.checked;
    items.push_back(m);
  }
  ui::MenuItem self{"This track", [this] { setP("src", Value::str("")); later(); }};
  self.check = true;
  self.checked = !found;
  items.insert(items.begin(), self);
  return items;
}

void ModulatorsView::addMod(const std::string& type) {
  fSel = count();
  if (write) write(fMods = withAt(fMods, fMods.size(), newMod(type, fFocusId)));
  later();
}

void ModulatorsView::removeSelected() {
  if (fSel >= count()) return;
  fMods = song::modsWithout(fMods, (size_t)fSel);
  fSel = std::max(0, fSel - 1);
  if (write) write(fMods);
  later();
}

void ModulatorsView::copySelected(const char* how) {
  if (fSel >= count()) return;
  const Value m = fMods.at((size_t)fSel);
  if (!song::modCopies(std::string(m.get("type").str())) || m.get("of").isStr()) return;
  fm::ObjBuilder o, p;
  p.set(fm::key("how"), Value::str(how));
  if (std::string_view(how) == "later") p.set(fm::key("by"), Value::num(.25));
  const std::string id = newId();
  o.set(fm::key("id"), Value::str(id));
  o.set(fm::key("type"), m.get("type"));
  o.set(fm::key("of"), m.get("id"));
  o.set(fm::key("p"), p.build());
  o.set(fm::key("routes"), fm::emptyArr());
  if (const std::string dev = !fFocusId.empty() ? fFocusId : std::string(m.get("dev").str()); !dev.empty()) o.set(fm::key("dev"), Value::str(dev));
  if (onCopy) onCopy(id);
  fSel = count();
  fMods = withAt(fMods, fMods.size(), o.build());
  if (write) write(fMods);
  later();
}

bool ModulatorsView::toPitch() const {
  if (!tracks || fSel >= count()) return false;
  const Value T = tracks(), R = fMods.at((size_t)fSel).get("routes");
  for (size_t i = 0; i < R.size(); ++i) if (song::keySpan(song::findKnob(T, std::string(R.at(i).get("pid").str()))) > 0) return true;
  return false;
}

Value ModulatorsView::modNew(const std::string& type, const std::string& device) { return newMod(type, device); }
SkColor ModulatorsView::colorOf(const Value& m) { return typeOf(m.get("type").str()).color; }

std::string ModulatorsView::deviceOf(const Value& t, const Value& m) {
  const Value F = t.get("fx");
  const bool inst = t.get("inst").isObj();
  auto has = [&](std::string_view id) {
    if (id == "inst") return inst;
    for (size_t i = 0; i < F.size(); ++i) if (!id.empty() && F.at(i).get("id").str() == id) return true;
    return false;
  };
  if (has(m.get("dev").str())) return std::string(m.get("dev").str());
  const Value R = m.get("routes");
  for (size_t i = 0; i < R.size(); ++i) {
    const std::string pid(R.at(i).get("pid").str());
    if (song::pidTrack(pid) != t.get("id").str()) continue;
    if (pid[0] == 'i' && inst) return "inst";
    const size_t a = pid.find(':', 2), b = a == std::string::npos ? a : pid.find(':', a + 1);
    if (pid[0] == 'f' && b != std::string::npos && has(pid.substr(a + 1, b - a - 1))) return pid.substr(a + 1, b - a - 1);
  }
  return inst || !F.size() ? "inst" : std::string(F.at(0).get("id").str());
}

void ModulatorsView::addRoute(const std::string& key) { addPid(pidFor(key)); }

void ModulatorsView::removePid(const std::string& pid) {
  if (fSel >= count()) return;
  Value m = fMods.at((size_t)fSel), R = m.get("routes");
  for (size_t i = 0; i < R.size(); ++i)
    if (R.at(i).get("pid").str() == pid) { put(fm::objWith(m, fm::key("routes"), without(R, i))); later(); return; }
}

void ModulatorsView::addPid(const std::string& pid) {
  if (fSel >= count()) addMod("lfo");
  Value m = fMods.at((size_t)fSel);
  Value R = m.get("routes");
  for (size_t i = 0; i < R.size(); ++i) if (R.at(i).get("pid").str() == pid) return;
  if (song::modFull(m)) return;
  if (song::modLoops(fMods, std::string(m.get("id").str()), pid)) {
    if (window()) window()->notify("A modulator can't move itself, also not by way of another one.");
    return;
  }
  fm::ObjBuilder r;
  r.set(fm::key("pid"), Value::str(pid));
  r.set(fm::key("d"), Value::num(.35));
  m = fm::objWith(m, fm::key("routes"), withAt(R, R.size(), r.build()));
  put(song::vmFix(fm::makeArr({m})).at(0));
  later();
}

void ModulatorsView::put(const Value& m) {
  fMods = withAt(fMods, (size_t)fSel, m);
  fPic->mod = song::modReal(fMods, m);
  fPic->invalidate();
  if (fField) fField->setMod(m);
  if (fSigil) fSigil->setMod(m);
  if (fTide) fTide->setMod(m);
  if (fWeather) fWeather->setMod(m);
  if (fWeb) fWeb->setMod(m);
  if (fMorph) { fMorph->setMod(m); morphNow(); }
  if (write) write(fMods);
}

void ModulatorsView::setP(const std::string& k, Value v) {
  if (fSel >= count()) return;
  Value m = fMods.at((size_t)fSel);
  if (m.get("noteLen").find(k)) m = fm::objWith(m, fm::key("noteLen"), fm::objWithout(m.get("noteLen"), fm::key(k)));  // the hand lets the note length go
  put(fm::objWith(m, fm::key("p"), fm::objWith(m.get("p"), fm::key(k), v)));
}

void ModulatorsView::setNote(const ParamDef& q, double beats) {
  if (fSel >= count()) return;
  Value m = fMods.at((size_t)fSel), P = m.get("p"), nl = m.get("noteLen").isObj() ? m.get("noteLen") : fm::ObjBuilder().build();
  auto setIn = [&](const char* k, Value v) { P = fm::objWith(P, fm::key(k), v); };
  if (q.k == "hz") {  // an LFO has a synced rate of its own: the lengths it knows go there
    const auto& known = song::modNotes(std::string(m.get("type").str()));
    const bool synced = std::any_of(known.begin(), known.end(), [&](auto& s) { return std::fabs(s.beats - beats) < 1e-6; });
    if (beats <= 0 && flag(P, "syn", true)) setIn("hz", Value::num(std::clamp(noteValue(q, num(P, "sync", 4), picTempo()), q.lo, q.hi)));
    setIn("syn", Value::boolean(synced));
    if (synced) setIn("sync", Value::num(beats));
    nl = fm::objWithout(nl, fm::key(q.k));
    if (synced) beats = 0;
  }
  if (beats > 0) {
    setIn(q.k.c_str(), Value::num(std::clamp(noteValue(q, beats, picTempo()), q.lo, q.hi)));
    nl = fm::objWith(nl, fm::key(q.k), Value::num(beats));
  } else {
    nl = fm::objWithout(nl, fm::key(q.k));
  }
  put(fm::objWith(fm::objWith(m, fm::key("p"), P), fm::key("noteLen"), nl));
  later();
}

double ModulatorsView::noteHeld(const std::string& key) const {
  if (fSel >= count()) return 0;
  const Value m = fMods.at((size_t)fSel);
  const ParamDef* q = modTime(m.get("type").str(), key);
  const double beats = q ? num(m.get("noteLen"), key.c_str(), 0) : 0;
  return beats > 0 && holdsNote(*q, num(m.get("p"), key.c_str(), q->def), beats, picTempo()) ? beats : 0;
}
// "Note length" for the menu of a dial that counts time; a rate in time with the song offers the same lengths
std::vector<ui::MenuItem> ModulatorsView::noteItems(const std::string& key) {
  if (fSel >= count()) return {};
  const Value m = fMods.at((size_t)fSel);
  const ParamDef* q = modTime(m.get("type").str(), key == "sync" ? "hz" : key);
  if (!q) return {};
  ui::MenuItem n = noteMenu(*q, key == "sync" ? num(m.get("p"), "sync", 4) : noteHeld(key), [this, q](double b) { setNote(*q, b); }, [this, q] { setNote(*q, 0); });
  if (n.label.empty()) return {};
  return {std::move(n)};
}

void ModulatorsView::later() { fDirty = true; wakeAt(now()); }
void ModulatorsView::wake(double) { if (fDirty) { fDirty = false; rebuild(); } }

void ModulatorsView::rebuild() {
  fTabs->clearChildren();
  fBody->clearChildren();
  fField = nullptr;
  fSigil = nullptr;
  fTide = nullptr;
  fWeather = nullptr;
  fWeb = nullptr;
  fMorph = nullptr;
  fKnobs.clear();
  fBars.clear();
  if (fRoutes) fRoutes->clearChildren();
  fDepths.clear();
  const bool vec = fSel < count() && wide(fMods.at((size_t)fSel));
  if (!vec || !song::isSg(fMods.at((size_t)fSel))) fDraw = 0;
  fPic->setHidden(vec);
  if (fIn) fRoutes->parent()->setHidden(vec);
  if (fIn) {
    if (fSel >= count()) return;
    const Value m = fMods.at((size_t)fSel);
    const bool off = song::modOff(m);
    fTabs->add<Button>("\xE2\x80\xB9", [this] { if (onClose) onClose(); })->tip = "Close the controls";
    auto* name = fTabs->add<Label>(modName(fMods, fSel), 1, Label::Ink, 600);
    name->colorFn = [c = colorOf(m)](const Theme&) { return c; };
    name->refresh();
    name->grow(1);
    if (m.get("type").str() != "morph") {   // (a Morph pad takes its dials from the dots)
      auto* map = fTabs->add<IconButton>(IconButton::Mods, nullptr, "Map: click, then click any knob in the devices to modulate it");
      map->onClick = [this, map] { if (onMap) onMap(map); };
      map->on = mapping;
      map->lit = colorOf(m);
      map->word = "Map";
      map->width(28).height(24);
    }
    auto* pow = fTabs->add<IconButton>(IconButton::Power, [this, off] {
      put(fm::objWith(fMods.at((size_t)fSel), fm::key("off"), Value::boolean(!off)));
      later();
    }, "On / off");
    pow->on = !off;
    pow->lit = colorOf(m);
  }
  // tabs: one per modulator, then the add buttons
  for (int i = 0; i < count() && !fIn; ++i) {
    const ModType& T = typeOf(fMods.at((size_t)i).get("type").str());
    auto* b = fTabs->add<Button>(std::string(T.name) + " " + std::to_string(i + 1), [this, i] { select(i); });
    b->setOn(i == fSel);
    b->label()->colorFn = [c = T.color, on = i == fSel](const Theme& th) { return on ? th.onAccent : c; };
    b->label()->refresh();
  }
  if (!fIn) {
  auto* addB = fTabs->add<Button>("\xEF\xBC\x8B Add modulator");
  addB->tip = "LFO, Random, Steps, Envelope, Sidechain, Vector Map, Sigil, Tide, Weather, Web, Morph pad or Pass count";
  addB->onClick = [this, addB] {
    std::vector<ui::MenuItem> items;
    for (auto& T : kTypes) items.push_back({T.name, [this, id = std::string(T.id)] { addMod(id); }});
    SkRect r = addB->winRect();
    if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  }

  fPic->mod = fSel < count() ? song::modReal(fMods, fMods.at((size_t)fSel)) : Value();
  fPic->invalidate();
  if (fSel >= count()) {
    View* row = fBody->add<View>();
    row->row().gap(8).alignItems(1);
    row->add<Label>("No modulators on this track yet. Add one on the left, or right-click a dial.", 2, Label::Lab);
    row->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); })->tip = "Close the modulators";
    relayout();
    return;
  }
  Value m = fMods.at((size_t)fSel);
  Value P = m.get("p");
  std::string ty(m.get("type").str());
  const ModType& T = typeOf(ty);

  if (vec) {
    if (song::isSg(m)) buildSigil(); else if (song::isTm(m)) buildTide(); else if (song::isWt(m)) buildWeather(); else if (song::isWb(m)) buildWeb(); else if (song::isMp(m)) buildMorph(); else buildVector();
    updateLooks(false);
    relayout();
    return;
  }

  // the modulator's own controls
  View* top = fBody->add<View>();
  top->row().gap(fIn ? 4 : 6).alignItems(1);
  if (fIn) top->wrap();
  DialRow* dr = top->add<DialRow>();
  dr->row().padding(4, 4).gap(2);
  auto dial = [&](const char* k, const char* name, double lo, double hi, double def, bool log, std::function<std::string(double)> fmt) {
    Dial* d = dr->addDial(name, T.color, 30);
    auto toN = [=](double v) { return log ? std::log(v / lo) / std::log(hi / lo) : (v - lo) / (hi - lo); };
    auto fromN = [=](double t) { return log ? lo * std::pow(hi / lo, t) : lo + t * (hi - lo); };
    d->defaultValue = (float)toN(def);
    d->setValue((float)std::clamp(toN(num(P, k, def)), 0.0, 1.0));
    const double beats = noteHeld(k);  // attack, release, rate: these can be held to a note length
    const std::string note = beats > 0 ? noteShort(beats) : "";
    d->format = [=, at = d->value()](float t) { return !note.empty() && t == at ? note : fmt(fromN(t)); };
    d->refresh();
    wire(d, k, [this, k, fromN](float t) { setP(k, Value::num(fromN(t))); });
  };
  auto pct = [](double v) { return std::to_string((int)std::lround(v * 100)) + " %"; };
  auto ms = [](double v) { return std::to_string((int)std::lround(v)) + " ms"; };
  auto syncDial = [&] {
    Dial* d = dr->addDial("Rate", T.color, 30);
    double beats = num(P, "sync", 4);
    const bool byPart = (int)num(P, "rt", 0) == kWithPart;  // then the slowest rate is once a part (sync 0)
    const int last = byPart ? kSyncN : kSyncN - 1;
    int idx = byPart && beats <= 0 ? kSyncN : 0;
    for (int i = 0; i < kSyncN; ++i) if (std::fabs(kSync[i].second - beats) < 1e-6) idx = i;
    d->setValue(idx / float(last));
    d->defaultValue = (ty == "lfo" ? kSyncBar : kSyncBar - 2) / float(last);
    d->format = [last](float t) { const int i = std::clamp((int)std::lround(t * last), 0, last); return std::string(i == kSyncN ? "Part" : kSync[i].first); };
    d->refresh();
    // (with "Part" on it the dial has a step more than its knob, so no lane and no modulator shows on it then)
    if (byPart) d->onChange = [this](float t) { const int i = std::clamp((int)std::lround(t * kSyncN), 0, kSyncN); setP("sync", Value::num(i == kSyncN ? 0 : kSync[i].second)); };
    else wire(d, "sync", [this](float t) { setP("sync", Value::num(kSync[std::clamp((int)std::lround(t * (kSyncN - 1)), 0, kSyncN - 1)].second)); });
  };
  auto toggle = [&](const char* k, const char* on, const char* off, bool def) {
    bool v = flag(P, k, def);
    auto* b = top->add<Button>(v ? on : off);
    b->setOn(v);
    b->onClick = [this, k, v] { setP(k, Value::boolean(!v)); later(); };
  };
  // a button that opens its choices
  auto pick = [&](const char* k, const char* const* names, int n, int def, const char* tip) {
    const int cur = std::clamp((int)num(P, k, def), 0, n - 1);
    auto* b = top->add<Button>(std::string(std::string_view(k) == "sh" && isRamp(P) ? "Ramp over the part" : names[cur]) + "  \xE2\x96\xBE");
    b->tip = tip;
    b->onClick = [this, b, k, names, n, cur] {
      std::vector<ui::MenuItem> items;
      for (int i = 0; i < n; ++i) {
        ui::MenuItem m{names[i], [this, k, i] {
          if (std::string_view(k) == "rt" && i != kWithPart && num(fMods.at((size_t)fSel).get("p"), "sync", 4) <= 0) setP("sync", Value::num(4));  // "once a part" goes with it
          if (std::string_view(k) == "sh" && i == kShapeN + al::shop::RAMP && (int)num(fMods.at((size_t)fSel).get("p"), "rt", 0) == 0) setP("rt", Value::num(1));  // it rises once: a note starts it again
          setP(k, Value::num(i));
          later();
        }};
        if (std::string_view(k) == "sh" && i >= kShapeN) m.sub = al::shop::shapes()[i - kShapeN].tip;
        m.check = true;
        m.checked = i == cur;
        items.push_back(m);
      }
      if (std::string_view(k) == "sh") {
        const bool ramp = isRamp(fMods.at((size_t)fSel).get("p"));
        if (ramp) for (ui::MenuItem& q : items) q.checked = false;
        ui::MenuItem m{"Ramp over the part", [this] {
          Value v = fMods.at((size_t)fSel), q = v.get("p");
          const std::pair<const char*, Value> set[] = {{"sh", Value::num(2)}, {"rt", Value::num(kWithPart)}, {"sync", Value::num(0)}, {"syn", Value::boolean(true)}, {"uni", Value::boolean(true)}, {"ph", Value::num(0)}};
          for (auto& [k2, x] : set) q = fm::objWith(q, fm::key(k2), x);
          put(fm::objWith(v, fm::key("p"), q));
          later();
        }};
        m.check = true;
        m.checked = ramp;
        items.push_back(m);
      }
      SkRect r = b->winRect();
      if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 2});
    };
  };
  auto menuOf = [this](Button* b, std::function<std::vector<ui::MenuItem>()> items) {
    b->onClick = [this, b, items = std::move(items)] {
      const SkRect r = b->winRect();
      if (window()) openMenu(*window(), items(), {r.left(), r.bottom() + 2});
    };
  };
  auto ticked = [](std::string name, bool on, std::function<void()> run, std::string sub = "") {
    ui::MenuItem i{std::move(name), std::move(run)};
    i.check = true;
    i.checked = on;
    i.sub = std::move(sub);
    return i;
  };
  // the two tools behind the wave: a button each, and a dial once there is one
  const bool shop = ty == "lfo" || ty == "rnd" || ty == "steps";
  auto toolDials = [&] {
    if (!shop) return;
    const al::shop::Par S = song::modShop(m);
    for (int i = 0; i < 2; ++i) {
      if (S.f[i] == al::shop::NONE) continue;
      const al::shop::Item& I = al::shop::tools()[S.f[i]];
      dial(i ? "a2" : "a1", I.name, 0, 1, .5, false, pct);
      fKnobs.back().second->tip = std::string(I.name) + ": " + I.tip + ". The dial: " + I.amount;
    }
  };
  auto tools = [&] {
    if (!shop) return;
    const al::shop::Par S = song::modShop(m);
    for (int i = 0; i < 2; ++i) {
      if (i && S.f[0] == al::shop::NONE && S.f[1] == al::shop::NONE) break;  // the second slot shows with the first tool
      const char* k = i ? "f2" : "f1";
      auto* b = top->add<Button>(S.f[i] == al::shop::NONE ? std::string(i ? "2nd tool" : "Tool") + "  \xE2\x96\xBE" : std::string(al::shop::tools()[S.f[i]].name) + "  \xE2\x96\xBE");
      b->setOn(S.f[i] != al::shop::NONE);
      b->tip = i ? "A second tool, after the first one" : "Changes the wave before it moves the knobs. The faint line is the wave without it";
      menuOf(b, [this, ticked, k, cur = S.f[i]] {
        std::vector<ui::MenuItem> o;
        for (int t = 0; t < al::shop::TOOLS; ++t) {
          const al::shop::Item& I = al::shop::tools()[t];
          o.push_back(ticked(I.name, t == cur, [this, k, id = I.id, t] { setP(k, Value::str(t ? id : "")); later(); }, I.tip));
        }
        return o;
      });
    }
  };
  auto keyButton = [&] {
    if (!toPitch()) return;
    static const char* names[] = {"Off", "The song's key", "The chords"};
    const int cur = song::modKeyed(m);
    auto* b = top->add<Button>((cur == 2 ? "In key: chords" : "In key") + std::string("  \xE2\x96\xBE"));
    b->setOn(cur != 0);
    b->tip = "The pitch it moves goes from note to note of the song and never stands between them";
    menuOf(b, [this, ticked, cur] {
      static const char* subs[] = {"", "Every note of the key. Without a key in the song: every semitone", "Only the notes of the chord that plays in the chord lane"};
      std::vector<ui::MenuItem> o;
      for (int i = 0; i < 3; ++i) o.push_back(ticked(names[i], i == cur, [this, i] { setP("key", Value::num(i)); later(); }, subs[i]));
      return o;
    });
  };
  struct How { const char *id, *name, *sub; };
  static const How hows[] = {{"later", "Later", "The same movement, a moment after"}, {"up", "Upside down", "Goes down where the first one goes up"}, {"fast", "Twice as fast", "The same movement in half the time"}};
  const bool sound = ty == "side" || ty == "prs";  // these follow what is played: nothing to speed up
  auto copyButton = [&] {
    if (!song::modCopies(ty)) return;
    auto* b = top->add<Button>("Copy to...  \xE2\x96\xBE");
    b->tip = "Makes a second modulator that follows this one, with one difference. Change this one and the copy changes too";
    menuOf(b, [this, sound] {
      std::vector<ui::MenuItem> o;
      for (const How& h : hows) {
        if (sound && std::string_view(h.id) == "fast") continue;
        ui::MenuItem i{h.name, [this, id = h.id] { copySelected(id); }};
        i.sub = h.sub;
        o.push_back(std::move(i));
      }
      return o;
    });
  };
  // what a copy does differently; also on one whose first one is gone
  auto howControls = [&](bool copy) {
    const std::string how(P.get("how").str());
    if (how == "later") {
      const double most = song::modLater(ty);
      dial("by", "Later", 0, 1, .25, false, [most, ty](double v) {
        char b[32];
        const char* unit = ty == "lfo" ? " cycles" : ty == "rnd" || ty == "steps" ? " steps" : " s";
        std::snprintf(b, sizeof b, "%.2f%s", v * most, unit);
        return std::string(b);
      });
    }
    std::string word = "As it is";
    for (const How& h : hows) if (how == h.id) word = h.name;
    auto* b = top->add<Button>(word + "  \xE2\x96\xBE");
    b->setOn(!how.empty());
    b->tip = copy ? "What this copy does differently" : "What it does differently since it was a copy";
    menuOf(b, [this, ticked, how, sound, copy] {
      std::vector<ui::MenuItem> o;
      auto to = [this](const char* id) {
        return [this, id] {
          const Value now = fMods.at((size_t)fSel), p = now.get("p");
          put(fm::objWith(now, fm::key("p"), *id ? fm::objWith(p, fm::key("how"), Value::str(id)) : fm::objWithout(p, fm::key("how"))));
          later();
        };
      };
      for (const How& h : hows) if (!sound || std::string_view(h.id) != "fast") o.push_back(ticked(h.name, how == h.id, to(h.id), h.sub));
      if (!copy) o.push_back(ticked("As it is", how.empty(), to(""), "No difference any more"));
      return o;
    });
  };
  const int first = song::modSourceOf(fMods, m);
  if (m.get("of").isStr()) {
    howControls(true);
    if (first >= 0) {
      auto* f = top->add<Button>("Follows " + modName(fMods, first), [this, first] { if (!fIn) select(first); });
      f->tip = "Its settings are those of " + modName(fMods, first) + ". Change them there";
    }
    top->add<Button>("Stand alone", [this] {
      put(fm::objWithout(song::modReal(fMods, fMods.at((size_t)fSel)), fm::key("from")));
      later();
    })->tip = "Stop following: it keeps the settings it has now and gets dials of its own";
  } else if (ty == "lfo") {
    bool syn = flag(P, "syn", true);
    if (syn) syncDial();
    else dial("hz", "Rate", 0.02, 20, 1, true, [](double v) { char b[24]; std::snprintf(b, sizeof b, "%.2f Hz", v); return std::string(b); });
    dial("ph", "Phase", 0, 1, 0, false, [](double v) { return std::to_string((int)std::lround(v * 360)) + "\xC2\xB0"; });
    dial("amt", "Amount", 0, 1, 1, false, pct);
    const int sh = std::clamp((int)num(P, "sh", 0), 0, kShapeN + al::shop::SHAPES - 1);
    if (sh >= kShapeN) {
      const al::shop::Item& I = al::shop::shapes()[sh - kShapeN];
      dial("sa", "Shape", 0, 1, al::shop::kShape, false, pct);
      fKnobs.back().second->tip = std::string(I.name) + ". The dial: " + I.amount;
    }
    toolDials();
    static const std::vector<const char*> shapes = [] {
      std::vector<const char*> o(kShapes, kShapes + kShapeN);
      for (int i = 0; i < al::shop::SHAPES; ++i) o.push_back(al::shop::shapes()[i].name);
      return o;
    }();
    pick("sh", shapes.data(), (int)shapes.size(), 0, sh >= kShapeN ? al::shop::shapes()[sh - kShapeN].tip : "Wave shape");
    tools();
    pick("rt", kRestart, kRestartN, 0, kRestartTip);
    toggle("syn", "Sync", "Free (Hz)", true);
    toggle("uni", "Uni", "Bi", false);
  } else if (ty == "rnd") {
    syncDial();
    dial("amt", "Amount", 0, 1, 1, false, pct);
    toolDials();
    static const char* modes[] = {"Steps", "Smooth", "Drift"};
    pick("mode", modes, 3, 1, "How it moves");
    tools();
    pick("rt", kRestart, kRestartN, 0, kRestartTip);
    toggle("uni", "Uni", "Bi", false);
  } else if (ty == "steps") {
    syncDial();
    dial("n", "Steps", 4, 16, 16, false, [](double v) { return std::to_string((int)std::lround(v)); });
    dial("gl", "Glide", 0, 1, .2, false, pct);
    dial("amt", "Amount", 0, 1, 1, false, pct);
    toolDials();
    tools();
    pick("rt", kRestart, kRestartN, 0, kRestartTip);
    toggle("bi", "Bi", "Uni", false);
  } else if (ty == "pass") {
    dial("n", "Up to", 2, kPassMost, 4, false, [](double v) { return std::to_string((int)std::lround(v)) + "\xC3\x97"; });
    dial("amt", "Amount", 0, 1, 1, false, pct);
    static const char* modes[] = {"Then it stays", "Then it starts again"};
    pick("mode", modes, 2, 0, "What happens after the last step. It goes up one step each time the part of the song comes round in Live, and back to nothing with the next part");
  } else if (ty == "env") {
    dial("a", "Attack", 1, 4000, 10, true, ms);
    dial("d", "Decay", 1, 4000, 200, true, ms);
    dial("s", "Sustain", 0, 1, .6, false, pct);
    dial("r", "Release", 1, 8000, 300, true, ms);
    dial("amt", "Amount", 0, 1, 1, false, pct);
    pick("loop", kLoops, 3, 0, "Loop: attack, decay and release again and again while the note is held. Loop, no sustain: attack, then decay down to nothing, again and again");
  } else if (ty == "prs") {
    dial("sm", "Smooth", 1, 500, 30, true, ms);
    dial("amt", "Amount", 0, 1, 1, false, pct);
    static const char* feels[] = {"Even", "Soft", "Even", "Firm"};  // (0: the old app's "as in Settings")
    const int feel = std::clamp((int)num(P, "cv", 2), 0, 3);
    auto* b = top->add<Button>(std::string(feels[feel]) + "  \xE2\x96\xBE");
    b->tip = "How hard a pad or key has to be pressed";
    b->onClick = [this, b, feel] {
      std::vector<ui::MenuItem> items;
      for (int i = 1; i < 4; ++i) {
        ui::MenuItem m{feels[i], [this, i] { setP("cv", Value::num(i)); later(); }};
        m.check = true;
        m.checked = i == (feel ? feel : 2);
        items.push_back(m);
      }
      const SkRect r = b->winRect();
      if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 2});
    };
  } else {
    dial("th", "Threshold", -60, 0, -40, false, [](double v) { return std::to_string((int)std::lround(v)) + " dB"; });
    dial("at", "Attack", 0.1, 200, 5, true, ms);
    dial("rl", "Release", 5, 2000, 120, true, ms);
    dial("amt", "Amount", 0, 1, 1, false, pct);
    std::string src = "This track";
    if (tracks) { const Value T2 = tracks(); for (size_t i = 0; i < T2.size(); ++i) if (!P.get("src").str().empty() && T2.at(i).get("id").str() == P.get("src").str()) src = std::string(T2.at(i).get("name").str()); }
    auto* sb = top->add<Button>("Listens to: " + src + "  \xE2\x96\xBE");
    sb->tip = "The track whose level moves the knobs";
    sb->onClick = [this, sb] {
      SkRect r = sb->winRect();
      if (window()) openMenu(*window(), sources(), {r.left(), r.bottom() + 2});
    };
    toggle("inv", "Duck", "Follow", true);
  }
  if (!m.get("of").isStr()) {
    if (P.get("how").isStr()) howControls(false);
    if (shop || ty == "env") keyButton();
    copyButton();
  }
  if (!fIn) {  // (in a device: the bin on its slot, the arrow in the head)
  auto* rm = top->add<Button>("Remove", [this] { removeSelected(); });
  rm->tip = "Remove this modulator";
  View* gap = top->add<View>();
  gap->grow(1);
  top->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); })->tip = "Close the modulators";
  }

  // routes: which knobs it moves, with a depth each
  View* routes = fIn ? fRoutes : fBody->add<View>();
  routes->row().wrap().gap(6).alignItems(1);
  Value R = m.get("routes");
  for (size_t i = 0; i < R.size(); ++i) {
    Value r = R.at(i);
    View* chip = routes->add<View>();
    chip->row().gap(3).alignItems(1);
    DialRow* d1 = chip->add<DialRow>();
    d1->row().padding(2, 3);
    std::string pid(r.get("pid").str());
    Dial* d = d1->addDial(knobName(pid), T.color, 24);
    d->bipolar = true;
    d->defaultValue = 0.5f + 0.35f / 2;
    d->setValue(float(0.5 + num(r, "d", .35) / 2));
    d->format = [](float t) { return std::to_string((int)std::lround((t * 2 - 1) * 100)) + " %"; };
    d->refresh();
    d->tip = "Depth on " + knobName(pid);
    wire(d, "d@" + pid, [this, i](float t) {
      Value m2 = fMods.at((size_t)fSel);
      Value R2 = m2.get("routes");
      put(fm::objWith(m2, fm::key("routes"), withAt(R2, i, fm::objWith(R2.at(i), fm::key("d"), Value::num((t * 2 - 1))))));
    });
    chip->add<Button>("\xE2\x9C\x95", [this, i] {
      Value m2 = fMods.at((size_t)fSel);
      put(fm::objWith(m2, fm::key("routes"), without(m2.get("routes"), i)));
      later();
    })->tip = "Stop moving this knob";
  }
  auto* map = routes->add<Button>("Move a knob  \xE2\x96\xBE");
  map->tip = "Choose a knob this modulator moves (or right-click a dial)";
  map->onClick = [this, map] {
    SkRect r = map->winRect();
    if (window()) openMenu(*window(), targets(), {r.left(), r.bottom() + 2});
  };
  updateLooks(false);
  relayout();
}

// A Vector Map: the field on the left; beside it its ready-made movements, and either its outputs or the particles' dials
void ModulatorsView::buildVector() {
  const Value m = fMods.at((size_t)fSel), P = m.get("p");
  const SkColor col = colorOf(m);
  const bool particles = P.get("tab").str() == "p", flow = P.get("mot").str() == "w";
  View* all = fBody->add<View>();
  all->row().gap(8).alignItems(3).height(fIn ? 162.f : 136.f);
  fField = all->add<VectorField>(fIn ? 138.f : 112.f);
  fField->setMod(m);
  fField->onMove = [this] { vectorNow(); };
  fField->onRange = [this](double x0, double x1, double y0, double y1) {
    Value p = fMods.at((size_t)fSel).get("p");
    for (auto [k, v] : {std::pair<const char*, double>{"x0", x0}, {"x1", x1}, {"y0", y0}, {"y1", y1}}) p = fm::objWith(p, fm::key(k), Value::num(v));
    put(fm::objWith(fMods.at((size_t)fSel), fm::key("p"), p));
  };
  View* side = all->add<View>();
  side->gap(5).grow(1).shrink(1);
  View* top = side->add<View>();
  top->row().gap(4).alignItems(1);
  // a choice list under a button
  auto choose = [this](Button* b, std::function<std::vector<ui::MenuItem>()> items) {
    b->onClick = [this, b, items = std::move(items)] {
      const SkRect r = b->winRect();
      if (window()) openMenu(*window(), items(), {r.left(), r.bottom() + 2});
    };
  };
  auto tick = [](std::string name, bool on, std::function<void()> f, std::string sub = "") {
    ui::MenuItem i{std::move(name), std::move(f)};
    i.check = true;
    i.checked = on;
    i.sub = std::move(sub);
    return i;
  };
  const std::string pre(P.get("pre").str());
  std::string preName = song::vmPresets()[0].second;
  for (auto& [id, name] : song::vmPresets()) if (id == pre) preName = name;
  auto* pb = top->add<Button>(preName + "  \xE2\x96\xBE");
  pb->tip = "Ready-made movements. Your outputs stay as they are";
  choose(pb, [this, pre, tick] {
    std::vector<ui::MenuItem> o;
    for (auto& [id, name] : song::vmPresets())
      o.push_back(tick(name, id == pre, [this, id = id] {
        const Value now = fMods.at((size_t)fSel);
        put(fm::objWith(now, fm::key("p"), fm::objWith(song::vmDefaults(id), fm::key("tab"), now.get("p").get("tab"))));
        later();
      }));
    return o;
  });
  auto seg = [&](const char* k, const char* v, const char* name, bool on, const char* tip) {
    auto* b = top->add<Button>(name, [this, k, v] { setP(k, Value::str(v)); later(); });
    b->setOn(on);
    b->tip = tip;
  };
  seg("tab", "o", "Outputs", !particles, "The knobs it moves");
  seg("tab", "p", "Particles", particles, "The knobs for the movement of the particles");
  if (particles) {
    seg("mot", "f", "Forces", !flow, "The particles pull and push each other and are pulled to the middle");
    seg("mot", "w", "Flow", flow, "A slowly changing stream carries the particles");
  }
  if (!fIn) {
    top->add<Button>("Remove", [this] { removeSelected(); })->tip = "Remove this modulator";
    top->add<View>()->grow(1);
    top->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); })->tip = "Close the modulators";
  }
  if (particles) {
    std::vector<const char*> keys = {"num", "spd", "sc", "mass", "rm"};
    for (const char* k : flow ? std::vector<const char*>{"flow", "det", "dri", "drag"} : std::vector<const char*>{"grav", "mag", "cen", "drag"}) keys.push_back(k);
    keys.push_back("kick");
    keys.push_back("seed");
    DialRow* dr = nullptr;
    for (size_t i = 0; i < keys.size(); ++i) {
      if (i == 0 || (fIn && i == 6)) { dr = side->add<DialRow>(); dr->row().padding(2, 3).gap(2); }
      const song::VmKey q = song::vmKey(keys[i]);
      Dial* d = dr->addDial(q.name, col, 24);
      const bool log = q.unit == 'x';
      auto toN = [q, log](double v) { return log ? std::log(v / q.lo) / std::log(q.hi / q.lo) : (v - q.lo) / (q.hi - q.lo); };
      auto real = [q, log](double t) {
        const double v = log ? q.lo * std::pow(q.hi / q.lo, t) : q.lo + t * (q.hi - q.lo);
        return log ? std::round(v * 100) / 100 : std::round(v);
      };
      d->bipolar = q.lo < 0;
      d->defaultValue = (float)toN(q.def);
      d->setValue((float)std::clamp(toN(num(P, q.k, q.def)), 0.0, 1.0));
      d->format = [q, real](float t) {
        char b[24];
        std::snprintf(b, sizeof b, q.unit == 'x' ? "%.2f" : q.unit == 'n' ? "%.0f" : "%.0f %%", real(t));
        return std::string(b);
      };
      d->refresh();
      d->tip = std::string(q.name) + ": " + q.tip;
      d->onChange = [this, q, real](float t) {
        const double v = real(t);
        if (num(fMods.at((size_t)fSel).get("p"), q.k, q.def) != v) setP(q.k, Value::num(v));
      };
    }
    return;
  }
  auto* sc = side->add<ScrollView>();
  sc->grow(1).shrink(1);
  sc->height(80);
  View* list = sc->content();
  list->gap(3);
  const Value R = m.get("routes");
  auto setR = [this](size_t i, const char* k, Value v) {
    const Value now = fMods.at((size_t)fSel), L = now.get("routes");
    if (i < L.size()) put(fm::objWith(now, fm::key("routes"), withAt(L, i, fm::objWith(L.at(i), fm::key(k), v))));
  };
  if (!R.size()) list->add<Label>("No outputs yet. Add one, then click any knob in the devices. That control then follows a particle.", 1, Label::Lab)->width(300);
  for (size_t i = 0; i < R.size(); ++i) {
    const std::string pid(R.at(i).get("pid").str());
    const song::VmOut out = song::vmOut(m, i);
    const SkColor pc = particleColor(out.pt);
    View* row = list->add<View>();
    row->row().gap(3).alignItems(1);
    auto* pt = row->add<Button>(std::to_string(out.pt + 1) + " \xE2\x96\xBE");
    pt->tip = "Which particle this output follows. The numbers are shown in the picture. If there are fewer particles than this number, the last one is used";
    pt->label()->colorFn = [pc](const Theme&) { return pc; };
    pt->label()->refresh();
    pt->width(36);
    choose(pt, [this, setR, tick, i, cur = out.pt] {
      std::vector<ui::MenuItem> o;
      for (int k = 0; k < al::vmap::NS; ++k) o.push_back(tick("Particle " + std::to_string(k + 1), k == cur, [this, setR, i, k] { setR(i, "pt", Value::num(k)); later(); }));
      return o;
    });
    auto* at = row->add<Button>(std::string(song::kVmAttrs[out.at].name) + " \xE2\x96\xBE");
    at->tip = song::kVmAttrs[out.at].tip;
    at->width(88);
    choose(at, [this, setR, tick, i, cur = out.at] {
      std::vector<ui::MenuItem> o;
      for (int k = 0; k < 5; ++k) o.push_back(tick(song::kVmAttrs[k].name, k == cur, [this, setR, i, k] { setR(i, "at", Value::str(song::kVmAttrs[k].id)); later(); }, song::kVmAttrs[k].tip));
      return o;
    });
    auto* bar = row->add<DepthBar>(knobName(pid), (float)num(R.at(i), "d", .35), pc);
    wire(bar, "d@" + pid, [setR, i](float t) { setR(i, "d", Value::num(std::round((t * 2 - 1) * 1000) / 1000)); });
    if (!fIn) bar->grow(0).width(280);
    fDepths.push_back(bar);
    row->add<Button>("\xE2\x9C\x95", [this, i] {
      const Value now = fMods.at((size_t)fSel);
      put(fm::objWith(now, fm::key("routes"), without(now.get("routes"), i)));
      later();
    })->tip = "Stop moving this knob";
  }
  if (R.size() >= song::kVmOutputs) {
    list->add<Label>("All 8 outputs are in use.", 1, Label::Lab);
  } else {
    View* row = list->add<View>();
    row->row().gap(4).alignItems(1);
    if (fIn) {
      auto* b = row->add<Button>("\xEF\xBC\x8B Add an output  " + std::to_string(R.size()) + " of 8");
      b->tip = "Click here, then click any knob in the devices";
      b->onClick = [this, b] { if (onMap) onMap(b); };
    }
    auto* c = row->add<Button>("Move a knob  \xE2\x96\xBE");
    c->tip = "Choose a knob this modulator moves (or right-click a dial)";
    choose(c, [this] { return targets(); });
  }
  vectorNow();
}

void ModulatorsView::vectorNow() {
  if (!fField || fSel >= count()) return;
  const Value m = fMods.at((size_t)fSel);
  const bool off = song::modOff(m);
  for (size_t i = 0; i < fDepths.size(); ++i) {
    const song::VmOut o = song::vmOut(m, i);
    fDepths[i]->setNow(off ? 0 : al::vmap::value(fField->par(), fField->dot(o.pt), o.at), o.at != al::vmap::DIST && o.at != al::vmap::SPEED);
  }
}

void ModulatorsView::setTime(double beat, double sec) {
  if (hidden()) return;
  if (fField) fField->setSec(sec);
  if (fSigil) fSigil->setTime(beat, sec);
  if (fTide) fTide->setTime(beat, sec);
  if (fWeather) fWeather->setTime(beat, sec);
  if (fWeb) fWeb->setTime(beat, sec);
}
bool ModulatorsView::wide(const Value& m) { return song::isVm(m) || song::isSg(m) || song::isTm(m) || song::isWt(m) || song::isWb(m) || song::isMp(m); }

// ---------------------------------------------------------------- its own dials are knobs
std::string ModulatorsView::dialPid(const std::string& key) const {
  return fSel < count() ? song::modPid(fTrack, std::string(fMods.at((size_t)fSel).get("id").str()), key) : "";
}
void ModulatorsView::wire(Dial* d, const std::string& key, std::function<void(float)> change) {
  const std::string pid = dialPid(key);
  d->onPress = [this, d, pid] { if (touch) touch(pid, d->value(), 0); };
  d->onRelease = [this, d, pid] { if (touch) touch(pid, d->value(), 2); };
  d->onMenu = [this, pid, key](SkPoint at) { if (knobMenu) knobMenu(pid, at, noteItems(key)); };
  d->onChange = [this, pid, change = std::move(change)](float t) {
    if (touch && touch(pid, t, 1) == 2) return;  // Touch or Latch: its lane takes it
    change(t);
  };
  fKnobs.push_back({key, d});
}
void ModulatorsView::wire(DepthBar* b, const std::string& key, std::function<void(float)> change) {
  const std::string pid = dialPid(key);
  b->onPress = [this, b, pid] { if (touch) touch(pid, b->value(), 0); };
  b->onRelease = [this, b, pid] { if (touch) touch(pid, b->value(), 2); };
  b->onMenu = [this, pid](SkPoint at) { if (knobMenu) knobMenu(pid, at, {}); };
  b->onChange = [this, pid, change = std::move(change)](float t) {
    if (touch && touch(pid, t, 1) == 2) return;
    change(t);
  };
  fBars.push_back({key, b});
}
void ModulatorsView::updateLooks(bool moving) {
  fMove = false;
  if (!lookOf || (moving && hidden())) return;
  for (auto& [key, d] : fKnobs) {
    if (moving && !d->look().lane && !d->look().mod) continue;
    d->setLook(lookOf(dialPid(key)));
    fMove = fMove || (d->look().mod && (d->look().live || d->look().shown));
  }
  for (auto& [key, b] : fBars) {
    const DialLook l = lookOf(dialPid(key));
    b->setMoved(l.mod || (l.lane && l.on), l.lane && l.on ? l.v - b->value() : l.lo, l.lane && l.on ? l.v - b->value() : l.hi);
  }
  morphNow();
}
void ModulatorsView::eachDial(const std::function<void(const std::string&, const View*)>& f) const {
  for (const View* v = this; v; v = v->parent()) if (v->hidden()) return;
  for (auto& [key, d] : fKnobs) f(dialPid(key), d);
  for (auto& [key, b] : fBars) f(dialPid(key), b);
}
Dial* ModulatorsView::dial(const std::string& key) const {
  for (auto& [k, d] : fKnobs) if (k == key) return d;
  return nullptr;
}

// ---------------------------------------------------------------- Sigil
// The shape with its dots on the left. Beside it the knobs it moves, how the dot moves, or the shape itself.
void ModulatorsView::buildSigil() {
  const Value m = fMods.at((size_t)fSel), P = m.get("p");
  const SkColor col = colorOf(m);
  const std::string tab = P.get("tab").str() == "m" ? "m" : P.get("tab").str() == "s" ? "s" : "o";
  if (tab != "s") fDraw = 0;
  View* all = fBody->add<View>();
  all->row().gap(8).alignItems(3).height(fIn ? 162.f : 136.f);
  fSigil = all->add<SigilField>(fIn ? 160.f : 134.f);
  fSigil->setMod(m);
  fSigil->setDrawing(fDraw);
  fSigil->onMove = [this] { sigilNow(); };
  fSigil->onDraw = [this](char w, const std::vector<double>& xy, bool done) {
    std::vector<Value> a;
    for (double v : xy) a.push_back(Value::num(v));
    const Value now = fMods.at((size_t)fSel);
    Value p = fm::objWith(now.get("p"), fm::key(w == 'b' ? "db" : "da"), fm::makeArr(std::move(a)));
    p = fm::objWith(p, fm::key(w == 'b' ? "sb" : "sa"), Value::str("own"));
    put(fm::objWith(now, fm::key("p"), p));
    if (done) later();  // its name
  };
  View* side = all->add<View>();
  side->gap(5).grow(1).shrink(1);
  auto rowOf = [&] { View* r = side->add<View>(); r->row().gap(4).alignItems(1); return r; };
  View* top = rowOf();
  struct Item { std::string name, tip; std::function<void()> run; bool on; };
  auto choose = [this](Button* b, std::function<std::vector<Item>()> items) {
    b->onClick = [this, b, items = std::move(items)] {
      std::vector<ui::MenuItem> o;
      for (Item& i : items()) {
        ui::MenuItem k{i.name, i.run};
        k.check = true;
        k.checked = i.on;
        k.sub = i.tip;
        o.push_back(std::move(k));
      }
      const SkRect r = b->winRect();
      if (window()) openMenu(*window(), std::move(o), {r.left(), r.bottom() + 2});
    };
  };
  auto list = [&](View* in, const std::string& word, const char* tip, std::function<std::vector<Item>()> items) {
    auto* b = in->add<Button>(word + " \xE2\x96\xBE");
    b->tip = tip;
    choose(b, std::move(items));
    return b;
  };
  auto set = [this](const char* k, Value v) { return [this, k, v] { setP(k, v); later(); }; };
  const std::string pre(P.get("pre").str());
  std::string preName = song::sgPresets()[0].second;
  for (auto& [id, name] : song::sgPresets()) if (id == pre) preName = name;
  list(top, preName, "Ready-made movements. Your outputs and your drawings stay as they are", [this, pre] {
    std::vector<Item> o;
    for (auto& [id, name] : song::sgPresets())
      o.push_back({name, "", [this, id = id] {
        const Value now = fMods.at((size_t)fSel);
        put(fm::objWith(now, fm::key("p"), song::sgWith(now.get("p"), id)));
        later();
      }, id == pre});
    return o;
  });
  for (auto [v, name, tip] : {std::tuple<const char*, const char*, const char*>{"o", "Outputs", "The knobs it moves"},
                              {"m", "Movement", "How the dot travels"}, {"s", "Shape", "The shape, and drawing your own"}}) {
    auto* b = top->add<Button>(name, set("tab", Value::str(v)));
    b->setOn(tab == v);
    b->tip = tip;
  }
  if (!fIn) {
    top->add<Button>("Remove", [this] { removeSelected(); })->tip = "Remove this modulator";
    top->add<View>()->grow(1);
    top->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); })->tip = "Close the modulators";
  }
  // the dials, from the same list as the knobs (song/mod_dials.h)
  const bool syn = flag(P, "syn", true);
  auto dials = [&](std::initializer_list<std::pair<const char*, const char*>> keys) {
    DialRow* dr = side->add<DialRow>();
    dr->row().padding(2, 3).gap(4);
    for (auto [k, tip] : keys) {
      const song::ModDial* q = song::modDial("sigil", k);
      const std::string key = k;
      Dial* d = dr->addDial(key == "hz" ? "Speed" : q->def.label, col, 30);
      auto norm = [q, key](double v) { return key == "sync" ? song::noteNorm("sigil", v) : q->def.toNorm(v); };
      auto real = [q, key](double t) { return key == "sync" ? song::modNotes("sigil")[(size_t)song::noteAt("sigil", t)].beats : q->def.fromNorm(t); };
      d->bipolar = q->def.lo < 0;
      if (key == "sync") d->steps = (int)song::modNotes("sigil").size();
      if (key == "ang" || key == "ph") d->endless = true;
      d->defaultValue = (float)norm(q->def.def);
      d->setValue((float)norm(num(P, k, q->def.def)));
      const double held = noteHeld(key);
      d->format = [key, real, q, at = d->value(), note = held > 0 ? noteShort(held) : std::string()](float t) {
        if (!note.empty() && t == at) return note;
        if (key == "sync") return std::string(song::modNotes("sigil")[(size_t)song::noteAt("sigil", t)].name);
        if (key == "ang") return std::to_string((int)std::lround(t * 360)) + "\xC2\xB0";
        if (key == "turn") { char b[16]; std::snprintf(b, sizeof b, "%.1f\xC3\x97", real(t)); return std::string(b); }
        return q->def.format(real(t));
      };
      d->refresh();
      d->tip = std::string(q->def.label) + ": " + tip;
      wire(d, key, [this, k = std::string(k), real](float t) {
        const double v = std::round(real(t) * 1e4) / 1e4;
        if (num(fMods.at((size_t)fSel).get("p"), k.c_str(), -1e9) != v) setP(k, Value::num(k == "sync" ? real(t) : v));
      });
    }
  };
  if (tab == "m") {
    dials({{syn ? "sync" : "hz", "how long the dot takes for one lap"},
           {"turn", syn ? "how many times the whole shape turns in 4 bars" : "how many times the whole shape turns in 8 seconds"},
           {"re", "the dot waits at every corner, then hurries to the next one"},
           {"sk", "the dot wanders off its line, never twice the same way, but the same each time the song plays"},
           {"ph", "where on the shape the dot starts"},
           {"pu", "loud sounds push the dot forward"},
           {"amt", "how far all its knobs move"}});
    View* r = rowOf();
    r->wrap();
    auto* s = r->add<Button>(syn ? "In time" : "Free (Hz)", [this, syn] { setP("syn", Value::boolean(!syn)); later(); });
    s->setOn(syn);
    s->tip = "In time: a lap is a note length, and every bar of the song always sounds the same. Free: a speed in Hz";
    const std::string dir(P.get("dir").str());
    list(r, dir == "b" ? "Backward" : dir == "p" ? "Back and forth" : "Forward", "Which way the dot travels", [set, dir] {
      return std::vector<Item>{{"Forward", "", set("dir", Value::str("f")), dir != "b" && dir != "p"}, {"Backward", "", set("dir", Value::str("b")), dir == "b"}, {"Back and forth", "", set("dir", Value::str("p")), dir == "p"}};
    });
    const int rt = std::clamp((int)num(P, "rt", 0), 0, 2);
    list(r, kRestart[rt], "Where it starts over", [set, rt] {
      std::vector<Item> o;
      for (int i = 0; i < 3; ++i) o.push_back({kRestart[i], "", set("rt", Value::num(i)), i == rt});
      return o;
    });
    std::string src = "this track";
    if (tracks) { const Value T = tracks(); for (size_t i = 0; i < T.size(); ++i) if (!P.get("src").str().empty() && T.at(i).get("id").str() == P.get("src").str()) src = std::string(T.at(i).get("name").str()); }
    auto* sb = r->add<Button>("Pushed by: " + src + " \xE2\x96\xBE");
    sb->tip = "The track whose sound pushes the dot, when Push is up";
    sb->onClick = [this, sb] { const SkRect q = sb->winRect(); if (window()) openMenu(*window(), sources(), {q.left(), q.bottom() + 2}); };
  } else if (tab == "s") {
    dials({{"size", "how large the shape is, so how far everything swings"},
           {"str", "wider or taller"},
           {"ang", "turns the shape"},
           {"ro", "from sharp corners to soft curves"},
           {"mo", "from the first shape to the second"}});
    View* r = rowOf();
    r->wrap();
    for (char w : {'a', 'b'}) {
      const char* k = w == 'b' ? "sb" : "sa";
      const std::string cur(P.get(k).str()), name = song::sgShapeName(P, w);
      list(r, w == 'b' ? "Second: " + (name.empty() ? std::string("none") : name) : name, w == 'b' ? "The shape that Morph goes to" : "The shape the dot travels on", [this, set, cur, k, w] {
        std::vector<Item> o;
        if (w == 'b') o.push_back({"None", "", set(k, Value::str("")), cur.empty()});
        for (auto& q : song::kSgShapes) o.push_back({q.name, "", set(k, Value::str(q.id)), cur == q.id});
        const Value p = fMods.at((size_t)fSel).get("p");
        if (p.get(w == 'b' ? "db" : "da").size() >= 6) o.push_back({"Own drawing", "", set(k, Value::str("own")), cur == "own"});
        return o;
      });
    }
    // Draw stands on the picture it draws on, as a pencil at its top left (rules MT1 to MT3, docs/native-ui/design-language.md)
    View* pens = picSwitchRow(fSigil);
    for (char w : {'a', 'b'}) {
      if (w == 'b' && song::sgShapeName(P, 'b').empty()) continue;
      auto* b = pens->add<PicSwitch>(PicSwitch::Pencil, w == 'b' ? "Draw second" : "Draw",
                                     w == 'b' ? "Draw second: draw the shape that Morph goes to in the picture, or move its points" : "Draw your own shape in the picture, or move its points");
      b->on = fDraw == w;
      b->onClick = [this, w] { fDraw = fDraw == w ? 0 : w; later(); };
    }
  } else {
    auto* sc = side->add<ScrollView>();
    sc->grow(1).shrink(1);
    sc->height(80);
    View* rows = sc->content();
    rows->gap(3);
    const Value R = m.get("routes");
    auto setR = [this](size_t i, const char* k, Value v) {
      const Value now = fMods.at((size_t)fSel), L = now.get("routes");
      if (i < L.size()) put(fm::objWith(now, fm::key("routes"), withAt(L, i, fm::objWith(L.at(i), fm::key(k), v))));
    };
    if (!R.size()) rows->add<Label>("No outputs yet. Add one, then click any knob in the devices. That knob then follows the dot.", 1, Label::Lab)->width(360);
    for (size_t i = 0; i < R.size(); ++i) {
      const std::string pid(R.at(i).get("pid").str());
      const song::SgOut out = song::sgOut(m, i);
      const SkColor pc = sigilColor((int)i);
      View* row = rows->add<View>();
      row->row().gap(3).alignItems(1);
      auto* n = row->add<Label>(std::to_string(i + 1), 1, Label::Ink, 600);
      n->colorFn = [pc](const Theme&) { return pc; };
      n->refresh();
      n->width(10);
      list(row, song::kSgValues[out.at].name, song::kSgValues[out.at].tip, [this, setR, i, cur = out.at] {
        std::vector<Item> o;
        for (int k = 0; k < al::sigil::VALUES; ++k) o.push_back({song::kSgValues[k].name, song::kSgValues[k].tip, [this, setR, i, k] { setR(i, "at", Value::str(song::kSgValues[k].id)); later(); }, k == cur});
        return o;
      })->width(82);
      auto times = [](int x) { return x < 0 ? "1/" + std::to_string(1 << -x) + "\xC3\x97" : std::to_string(1 << x) + "\xC3\x97"; };
      list(row, times(out.x), "How many times as fast as the dot this knob travels", [this, setR, times, i, cur = out.x] {
        std::vector<Item> o;
        for (int k = song::kSgFast; k >= -song::kSgFast; --k) o.push_back({times(k) + (k ? "" : "  with the dot"), "", [this, setR, i, k] { setR(i, "x", Value::num(k)); later(); }, k == cur});
        return o;
      })->width(56);
      auto* bar = row->add<DepthBar>(knobName(pid), (float)out.d, pc);
      wire(bar, "d@" + pid, [setR, i](float t) { setR(i, "d", Value::num(std::round((t * 2 - 1) * 1000) / 1000)); });
      fDepths.push_back(bar);
      auto* ce = row->add<DepthBar>("Centre", (float)out.c, pc);
      ce->setPlain(false, .5f);
      ce->grow(0).shrink(0).minWidth(88);
      ce->tip = "Centre: shifts the whole movement up or down. Drag sideways, double-click for 0";
      wire(ce, "c@" + pid, [setR, i](float t) { setR(i, "c", Value::num(std::round((t * 2 - 1) * 1000) / 1000)); });
      auto* ah = row->add<DepthBar>("Ahead", (float)out.s * 2 - 1, pc);
      ah->setPlain(true, 0);
      ah->grow(0).shrink(0).minWidth(84);
      ah->tip = "Ahead: how far this knob travels in front of the dot, in laps. Drag sideways, double-click for 0";
      wire(ah, "s@" + pid, [setR, i](float t) { setR(i, "s", Value::num(std::round(t * 1000) / 1000)); });
      if (!fIn) bar->grow(0).minWidth(240);
      row->add<Button>("\xE2\x9C\x95", [this, i] {
        const Value now = fMods.at((size_t)fSel);
        put(fm::objWith(now, fm::key("routes"), without(now.get("routes"), i)));
        later();
      })->tip = "Stop moving this knob";
    }
    if (R.size() >= song::kVmOutputs) rows->add<Label>("All 8 outputs are in use.", 1, Label::Lab);
    else {
      View* row = rows->add<View>();
      row->row().gap(4).alignItems(1);
      if (fIn) {
        auto* b = row->add<Button>("\xEF\xBC\x8B Add an output  " + std::to_string(R.size()) + " of 8");
        b->tip = "Click here, then click any knob in the devices, also one of another modulator";
        b->onClick = [this, b] { if (onMap) onMap(b); };
      }
      auto* c = row->add<Button>("Move a knob  \xE2\x96\xBE");
      c->tip = "Choose a knob this modulator moves (or right-click a dial)";
      c->onClick = [this, c] { const SkRect q = c->winRect(); if (window()) openMenu(*window(), targets(), {q.left(), q.bottom() + 2}); };
    }
  }
  sigilNow();
}

void ModulatorsView::sigilNow() {
  if (!fSigil || fSel >= count()) return;
  const Value m = fMods.at((size_t)fSel);
  const bool off = song::modOff(m);
  for (size_t i = 0; i < fDepths.size(); ++i) fDepths[i]->setNow(off ? 0 : fSigil->dot((int)i).v, song::sgOut(m, i).at != al::sigil::DIST);
}

}  // namespace fn::dev
