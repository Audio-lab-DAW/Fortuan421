// Fortuan Native: the Visualizer (see visualizer.h). Sizes, scales, colours and texts are the web app's.
#include "arrange/visualizer.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "arrange/draw_util.h"
#include "frame/json.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkImage.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "core/ui/win_tab.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {

namespace {
constexpr int P = Visualizer::P;
constexpr float kHead = 30;
constexpr SkColor kBg = 0xff07080b, kLine = 0xff4cc9f0, kAmber = 0xfff5c84c, kRed = 0xffff2d55;

struct Mode { const char *id, *name; Icon icon; };
const std::vector<Mode>& modes() {
  static const std::vector<Mode> m = {
      {"all", "All", {20, {{"M3 3h6v6H3zM11 3h6v6h-6zM3 11h6v6H3zM11 11h6v6h-6z", 1.7f}}}},
      {"spec", "Spectrogram", {20, {{"M3 16V4M7 16V7M11 16V5M15 16V9M3 16h14", 1.7f}}}},
      {"fft", "Spectrum", {20, {{"M2 15c3 0 3-10 6-10s3 7 6 7 2-3 4-3", 1.7f}}}},
      {"wave", "Waveform", {20, {{"M2 10h2l2-5 3 10 3-8 2 6 2-3h2", 1.7f}}}},
      {"lev", "Levels", {20, {{"M5 17V7M9 17V3M13 17V9M17 17V12", 1.7f}}}}};
  return m;
}
using Names = std::vector<std::pair<const char*, const char*>>;
const Names kMaps = {{"viridis", "Viridis"}, {"magma", "Magma"}, {"inferno", "Inferno"}, {"today", "Today\u2019s heat"}};
const Names kDocks = {{"top", "At the top"}, {"bottom", "At the bottom"}, {"left", "On the left"}, {"right", "On the right"}, {"float", "In its own window"}};
const Names kSpeeds = {{"slow", "Slow"}, {"normal", "Normal"}, {"fast", "Fast"}};
std::string nameOf(const Names& l, const std::string& k) { for (auto& [a, b] : l) if (k == a) return b; return l[0].second; }
std::string known(const Names& l, const std::string& k, const char* otherwise) { for (auto& e : l) if (k == e.first) return k; return otherwise; }

// matplotlib's maps, 64 colours each: lightness rises steadily
const char* const kViridis =
    "44015446075a470d6047136548186a481d6f482374482878472d7b46327e453781443b844240864045883e49893d4e8a3a538b38588c365c8d34608d"
    "32648e31688e2f6c8e2d708e2c738e2a778e297b8e277f8e26828e24868e238a8d218e8d20928c1f968b1f9a8a1f9e891fa18721a58523a98326ad81"
    "2ab07f2fb47c35b7793bbb7542be714ac16d52c5695ac86465cb5e6ece5877d15381d34d8bd64695d840a0da39aadc32b5de2bc0df25cae11fd5e21a"
    "dfe318eae51af4e61efde725";
const char* const kMagma =
    "00000402010903031206051a0a08220e0b2b130d34180f3d1d114722115029115a2f116336106b3d0f71440f764a107952137c59157e5f187f651a80"
    "6b1d81721f817822817e24828426818b2981912b81982d809e2f7fa5317eab337cb2357bba3878c03a76c73d73cd4071d3436ed9466bdf4a68e44f64"
    "e95462ed5a5ff1605df4675cf66e5cf8765cfa7d5efb8560fc8e64fd9668fe9d6cfea571feac76feb47bfebb81fec287feca8dfed194fed89afde0a1"
    "fde7a9fceeb0fcf6b8fcfdbf";
const char* const kInferno =
    "00000402010a04031207051b0b072410092d150b371b0c41210c4a280b532f0a5b3609613d0965440a684a0c6b510e6c59106e5f136e65156e6c186e"
    "721a6e781c6d7f1e6c85216b8c23699225689827669f2a63a52c60ab2f5eb1325ab73557bf3952c43c4eca404acf4446d44842d94d3dde5238e25734"
    "e65d2fea632aed6925f06f20f3761bf57d15f78410f98b0bfa9407fb9b06fca309fcaa0ffcb216fbba1ffac228f9c932f7d13df5d949f4e156f2e865"
    "f1ef75f3f586f6fa96fcffa4";
using Lut = std::array<SkColor, 256>;
Lut fromHex(const char* h) {
  Lut o;
  auto at = [&](int i, int c) { char t[3] = {h[i * 6 + c * 2], h[i * 6 + c * 2 + 1], 0}; return (float)std::strtol(t, nullptr, 16); };
  for (int i = 0; i < 256; ++i) {
    const float f = i / 255.f * 63;
    const int a = std::min(62, (int)f);
    U8CPU v[3];
    for (int c = 0; c < 3; ++c) v[c] = (U8CPU)std::lround(at(a, c) + (at(a + 1, c) - at(a, c)) * (f - a));
    o[(size_t)i] = SkColorSetRGB(v[0], v[1], v[2]);
  }
  return o;
}
const Lut& lut(const std::string& k) {
  static const std::map<std::string, Lut> all = [] {
    std::map<std::string, Lut> m{{"viridis", fromHex(kViridis)}, {"magma", fromHex(kMagma)}, {"inferno", fromHex(kInferno)}};
    Lut t;
    for (int i = 0; i < 256; ++i) {
      const float v = i / 255.f;
      auto q = [](float f) { return (U8CPU)std::lround(255 * std::clamp(f, 0.f, 1.f)); };
      t[(size_t)i] = SkColorSetRGB(q(1.6f * v - .35f), q(1.8f * v - .8f), q(v < .5f ? .25f + v * 1.2f : 1.6f - v * 1.4f));
    }
    m["today"] = t;
    return m;
  }();
  return all.at(k);
}

float hzPos(float hz) { return std::log(hz / 20) / std::log(1000.f); }
float pointHz(int i) { return 20 * std::pow(1000.f, i / float(P - 1)); }
SkColor white(float a) { return SkColorSetARGB((U8CPU)std::lround(a * 255), 255, 255, 255); }
std::string num(float v, int digits) {
  char t[32];
  std::snprintf(t, sizeof t, "%.*f", digits, std::fabs(v));
  return (v < -.5f * std::pow(10.f, (float)-digits) ? "\u2212" : "") + std::string(t);
}
void words(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, SkColor col, float size = 8, bool bold = false) { textAt(c, x, s, px, py, size, col, true, bold); }
void wordsR(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, SkColor col, float size = 8) { words(c, x, s, px - textW(x, s, size, true), py, col, size); }
std::string hzName(float f) { return f >= 1000 ? std::to_string((int)(f / 1000)) + "k" : std::to_string((int)f); }

// the fader's taper: a level as a height 0..1
float taper(float db) {
  static const float T[8][2] = {{0, -60}, {.05f, -52}, {.15f, -40}, {.29f, -24}, {.45f, -12}, {.63f, -6}, {.82f, 0}, {1, 6}};
  if (db <= -60) return 0;
  for (int i = 1; i < 8; ++i) if (db <= T[i][1]) return T[i - 1][0] + (db - T[i - 1][1]) / (T[i][1] - T[i - 1][1]) * (T[i][0] - T[i - 1][0]);
  return 1;
}
MenuItem title(const char* t) { MenuItem m; m.label = t; m.head = true; return m; }
MenuItem line() { MenuItem m; m.label = "-"; return m; }
MenuItem choice(std::string t, bool on, std::function<void()> f) { MenuItem m; m.label = std::move(t); m.check = true; m.checked = on; m.run = std::move(f); return m; }
}  // namespace

// ============================================================================================ what is chosen

Visualizer::~Visualizer() { if (fPanel) fPanel->fGone = true; }

void Visualizer::show(bool on) {
  if (fS.on == on) return;
  fS.on = on;
  if (on) forget();
  fPlace = true;
  if (onChange) onChange();
  if (wakeUp) wakeUp();
}

void Visualizer::setDock(const std::string& where) {
  if (fS.on && fS.dock == where) return;
  fS.dock = known(kDocks, where, "bottom");
  if (!fS.on) forget();
  fS.on = true;
  fPlace = true;
  if (onChange) onChange();
  if (wakeUp) wakeUp();
}

void Visualizer::placeAt(const std::string& where) { if (!fS.on) fS.dock = known(kDocks, where, "bottom"); }

void Visualizer::setMode(const std::string& m) {
  if (fS.mode == m) return;
  set([&](VizState& s) { s.mode = m; });
}

void Visualizer::set(const std::function<void(VizState&)>& change) {
  const float t = fS.tilt;
  change(fS);
  if (fS.tilt != t) std::fill(top.begin(), top.end(), -240.f), std::fill(now.begin(), now.end(), -240.f);
  if (fPanel) fPanel->invalidate();
  if (onChange) onChange();
}

void Visualizer::forget() {
  sgN = 0;
  std::fill(now.begin(), now.end(), -240.f);
  std::fill(top.begin(), top.end(), -240.f);
  hold[0] = hold[1] = -90;
  rms[0] = rms[1] = 0;
  colRate = 0;
  fAt = fRateAt = -1;
}
void Visualizer::songChanged() { forget(); if (fPanel) fPanel->invalidate(); }

std::string Visualizer::save() const {
  using frame::Json;
  Json o = Json::object();
  o.set("mode", Json(fS.mode)).set("map", Json(fS.map)).set("speed", Json(fS.speed)).set("range", Json((double)fS.range)).set("tilt", Json((double)fS.tilt));
  o.set("hold", Json(fS.hold)).set("h", Json((double)fS.h)).set("w", Json((double)fS.w)).set("fw", Json((double)fS.fw)).set("fh", Json((double)fS.fh));
  return o.dump();
}

void Visualizer::restore(const std::string& text) {
  using frame::Json;
  bool ok = false;
  const Json o = Json::parse(text, &ok);
  if (!ok || o.type != Json::Obj) return;
  auto size = [&](const char* k, float d, float lo, float hi) { const double v = o.getNum(k, d); return std::isfinite(v) ? std::clamp((float)v, lo, hi) : d; };
  Names m;
  for (auto& e : modes()) m.push_back({e.id, e.name});
  fS.mode = known(m, o.get("mode"), "all");
  fS.map = known(kMaps, o.get("map"), "viridis");
  fS.speed = known(kSpeeds, o.get("speed"), "normal");
  const double r = o.getNum("range", 90), t = o.getNum("tilt", 4.5);
  fS.range = r == 60 ? 60 : r == 120 ? 120 : 90;
  fS.tilt = t == 0 ? 0 : t == 3 ? 3 : 4.5f;
  if (auto* j = o.find("hold")) fS.hold = j->boolean(true);
  fS.h = size("h", 190, 80, 520);
  fS.w = size("w", 300, 180, 800);
  fS.fw = size("fw", 560, 260, 4000);
  fS.fh = size("fh", 300, 140, 3000);
}

std::vector<MenuItem> Visualizer::menu() {
  std::vector<MenuItem> o{title("Panels")};
  if (mapItem) o.push_back(mapItem());
  MenuItem v = choice("Visualizer", fS.on, [this] { show(!fS.on); });
  v.sub = "spectrogram, spectrum, waveform, levels";
  o.push_back(std::move(v));
  if (panelItems) panelItems(o);
  o.push_back(line());
  o.push_back(title("Visualizer sits"));
  for (auto& [k, l] : kDocks) o.push_back(choice(l, fS.on && fS.dock == k, [this, k = std::string(k)] { setDock(k); }));
  if (!fS.on) return o;
  o.push_back(line());
  o.push_back(title("Visualizer pictures"));
  auto more = [&](const char* label, std::string sub) -> MenuItem& { MenuItem m; m.label = label; m.value = std::move(sub); o.push_back(std::move(m)); return o.back(); };
  MenuItem& maps = more("Colour map", nameOf(kMaps, fS.map));
  for (auto& [k, l] : kMaps) maps.kids.push_back(choice(l, fS.map == k, [this, k = std::string(k)] { set([&](VizState& s) { s.map = k; }); }));
  MenuItem& range = more("Range", std::to_string(fS.range) + " dB");
  for (int r : {60, 90, 120}) range.kids.push_back(choice(std::to_string(r) + " dB", fS.range == r, [this, r] { set([&](VizState& s) { s.range = r; }); }));
  MenuItem& tilt = more("Spectrum tilt", fS.tilt ? num(fS.tilt, fS.tilt == 3 ? 0 : 1) + " dB per octave" : "Off");
  for (auto& [t, l] : std::vector<std::pair<float, const char*>>{{0.f, "Off (flat)"}, {3.f, "3 dB per octave"}, {4.5f, "4.5 dB per octave"}})
    tilt.kids.push_back(choice(l, fS.tilt == t, [this, t = t] { set([&](VizState& s) { s.tilt = t; }); }));
  MenuItem hd = choice("Max hold", fS.hold, [this] { set([](VizState& s) { s.hold = !s.hold; }); });
  hd.sub = "a faint line at the highest level, falling 3 dB a second";
  o.push_back(std::move(hd));
  MenuItem& speed = more("Speed", nameOf(kSpeeds, fS.speed));
  for (auto& [k, l] : kSpeeds) speed.kids.push_back(choice(l, fS.speed == k, [this, k = std::string(k)] { set([&](VizState& s) { s.speed = k; }); }));
  return o;
}

// the panel again where it belongs; done before a frame, never inside one of its own clicks
void Visualizer::place() {
  Window* w = window ? window() : nullptr;
  if (!w) return;
  fPlace = false;
  if (VizPanel* p = fPanel) {
    fPanel = nullptr;
    p->fGone = true;
    if (p->parent()) p->parent()->removeChild(p);
    else w->closeLayer(p);
  }
  ana.onVisual = nullptr;
  if (!fS.on) return;
  ana.onVisual = [this](const song::LiveSpectrum& s, double t) { take(s, t); };
  auto p = std::make_unique<VizPanel>(*this);
  fPanel = p.get();
  View* to = fS.dock == "top" ? ana.top : fS.dock == "left" ? ana.left : fS.dock == "right" ? ana.right : fS.dock == "bottom" ? ana.bottom : nullptr;
  if (to) to->addChild(std::move(p));
  else w->openLayer(std::move(p), {200, 140}, false, false);
}

// ============================================================================================ the sound

void Visualizer::take(const song::LiveSpectrum& s, double t) {
  if ((int)s.db.size() != P) return;
  const float dt = fAt < 0 ? 1 / 30.f : (float)std::clamp(t - fAt, 0.001, 0.5);
  fAt = t;
  const int n = fS.speed == "slow" ? 2 : fS.speed == "fast" ? 6 : 3;
  uint8_t* first = nullptr;
  for (int k = 0; k < n; ++k, ++sgN) {
    uint8_t* to = &sg[size_t(sgN % kCols) * P];
    if (first) { std::copy(first, first + P, to); continue; }
    for (int i = 0; i < P; ++i) to[i] = (uint8_t)std::clamp((int)std::lround(-s.db[(size_t)i] / .6f), 1, 255);
    first = to;
  }
  const float a = 1 - std::exp(-dt / .25f);
  for (int i = 0; i < P; ++i) {
    const float v = s.db[(size_t)i] + fS.tilt * std::log2(pointHz(i) / 1000);
    float &m = now[(size_t)i], &h = top[(size_t)i];
    m = m < -200 ? v : m + (v - m) * a;
    h = std::max(m, h - 3 * dt);
  }
  const float b = 1 - std::exp(-dt / .3f);
  for (int ch = 0; ch < 2; ++ch) {
    double sum = 0;
    const size_t frames = s.frames.size() / 2;
    for (size_t i = 0; i < frames; ++i) { const double v = s.frames[2 * i + (size_t)ch] / 127.0 * s.scale; sum += v * v; }
    if (frames) rms[ch] += (float(sum / (double)frames) - rms[ch]) * b;
    const float pk = ana.loud.pk[ch];
    hold[ch] = std::max(hold[ch] - 17.5f * dt, pk > 1e-6f ? 20 * std::log10(pk) : -90.f);
  }
}

void Visualizer::step(double t) {
  if (!fPanel) return;
  AnaSource& s = ana.source("@master");
  if (s.waveN < fRateN) fRateAt = -1;
  if (fRateAt < 0) { fRateAt = t; fRateN = s.waveN; }
  else if (t - fRateAt > 1) {  // how fast the waveform really scrolls
    if (s.waveN > fRateN) colRate = double(s.waveN - fRateN) / (t - fRateAt);
    fRateAt = t;
    fRateN = s.waveN;
  }
  const bool was = live;
  live = ana.sounding("@master", t);
  if (fAt == t || was != live) fPanel->report();
}

// ============================================================================================ the panel

VizPanel::VizPanel(Visualizer& v) : fV(v) {
  const VizState& s = v.fS;
  const bool side = s.dock == "left" || s.dock == "right";
  clips = true;
  winId = "Visualizer";
  if (floating()) { width(s.fw); height(s.fh); }
  else if (side) { width(s.w); grow(); }
  else height(s.h);
  shrink(0);
  fHead = add<View>();
  fHead->row().alignItems(1).gap(6).padding(4, 8);
  fHead->height(kHead);
  if (!side && !floating()) fHead->add<Label>("Visualizer")->shrink(0);
  auto* g = fHead->add<WebGroup>(true);
  g->shrink(0);
  for (auto& m : modes()) {
    auto* b = g->add<WebButton>(m.name, &m.icon, [this, id = std::string(m.id)] { fV.setMode(id); });
    b->first = &m == &modes().front();
    b->height(20);
    b->tip = m.name;
    b->lit = true;
    b->shrink(0);
    fModes.push_back(b);
    b->onFn = [this, id = std::string(m.id)] { return fV.fS.mode == id; };
  }
  names();
  fHead->add<View>()->grow();
  static const std::map<std::string, std::string> at = {{"top", "Top"}, {"bottom", "Bottom"}, {"left", "Left"}, {"right", "Right"}, {"float", "Window"}};
  auto* where = fHead->add<Button>(at.at(s.dock) + " \u25be");
  where->height(22);
  where->shrink(0);
  where->tip = "Where the visualizer sits";
  where->onClick = [this, where] {
    std::vector<MenuItem> o;
    for (auto& [k, l] : at) o.push_back(choice(l, fV.fS.dock == k, [this, k = k] { fV.setDock(k); }));
    const SkRect r = where->winRect();
    openMenu(*window(), std::move(o), {r.left(), r.bottom() + 3});
  };
  if (floating()) {
    addWinTab(this, fHead, "Visualizer", [this] { fV.show(false); }, [this] { return fV.menu(); });
    return;
  }
  auto* x = fHead->add<Button>("\u2715", [this] { fV.show(false); });
  x->height(22);
  x->shrink(0);
  x->tip = "Hide the visualizer";
}
VizPanel::~VizPanel() { if (!fGone && fV.fPanel == this) fV.fPanel = nullptr; }

void VizPanel::names() {  // icons alone where the names would push the cross out
  const VizState& s = fV.fS;
  const bool with = s.dock == "top" || s.dock == "bottom" || (floating() && s.fw >= 640);
  for (auto* b : fModes) {
    b->showText = with;
    b->width(with ? 32 + 6.3f * (float)b->label()->text().size() : 26.f);
  }
}

SkRect VizPanel::body() const {
  SkRect b = bounds();
  b.fTop = std::min(b.bottom(), kHead);
  return b;
}

std::vector<std::pair<std::string, SkRect>> VizPanel::layout() const {
  const SkRect b = body();
  const float W = b.width(), H = b.height();
  auto part = [&](float x, float y, float w, float h) { return SkRect::MakeLTRB(std::round(x * W), std::round(b.top() + y * H), std::round((x + w) * W), std::round(b.top() + (y + h) * H)); };
  if (fV.fS.mode != "all") return {{fV.fS.mode, b}};
  if (W >= H * 4) return {{"spec", part(0, 0, .6f, 1)}, {"wave", part(.6f, 0, .3f, 1)}, {"lev", part(.9f, 0, .1f, 1)}};
  if (W >= H * 1.6f) return {{"spec", part(0, 0, 1, .5f)}, {"wave", part(0, .5f, .78f, .5f)}, {"lev", part(.78f, .5f, .22f, .5f)}};
  return {{"spec", part(0, 0, 1, .56f)}, {"wave", part(0, .56f, .72f, .44f)}, {"lev", part(.72f, .56f, .28f, .44f)}};
}

SkRect VizPanel::sizer() const {
  const SkRect b = bounds();
  const std::string& d = fV.fS.dock;
  if (d == "float") return SkRect::MakeLTRB(b.right() - 14, b.bottom() - 14, b.right(), b.bottom());
  if (d == "bottom") return SkRect::MakeLTRB(0, 0, b.right(), 5);
  if (d == "top") return SkRect::MakeLTRB(0, b.bottom() - 5, b.right(), b.bottom());
  if (d == "left") return SkRect::MakeLTRB(b.right() - 5, 0, b.right(), b.bottom());
  return SkRect::MakeLTRB(0, 0, 5, b.bottom());
}
Cursor VizPanel::cursorAt(SkPoint p, uint32_t mods) const {
  if (!fSizing && !sizer().contains(p.x(), p.y())) return View::cursorAt(p, mods);
  const std::string& d = fV.fS.dock;
  return d == "left" || d == "right" ? Cursor::SizeH : Cursor::SizeV;
}

bool VizPanel::pointer(const PointerEvent& e, SkPoint p) {
  const SkRect r = winRect();
  const SkPoint at{r.left() + p.x(), r.top() + p.y()};
  if (e.kind == PointerEvent::Down && e.button == 1) { openMenu(*window(), fV.menu(), at); return true; }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (!sizer().contains(p.x(), p.y())) return !floating();  // the window is moved by its background
    fSizing = true;
    fGrab = at;
    fFrom = {r.width(), r.height()};
    return true;
  }
  if (!fSizing) return false;
  VizState& s = fV.fS;
  if (e.kind == PointerEvent::Move) {
    const float dx = at.x() - fGrab.x(), dy = at.y() - fGrab.y();
    if (s.dock == "float") { s.fw = std::clamp(fFrom.width() + dx, 260.f, 4000.f); s.fh = std::clamp(fFrom.height() + dy, 140.f, 3000.f); width(s.fw); height(s.fh); names(); }
    else if (s.dock == "bottom" || s.dock == "top") { s.h = std::clamp(fFrom.height() + (s.dock == "top" ? dy : -dy), 80.f, 520.f); height(s.h); }
    else { s.w = std::clamp(fFrom.width() + (s.dock == "left" ? dx : -dx), 180.f, 800.f); width(s.w); }
    relayout();
    invalidate();
  } else if (e.kind == PointerEvent::Up) {
    fSizing = false;
    if (fV.onChange) fV.onChange();
  }
  return true;
}

void VizPanel::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float rad = floating() ? winCorner(12) : 0;
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(winBody(0xff14151b)));
  const SkRect bd = body();
  if (c->quickReject(bd)) return;
  ++frames;
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(b, rad, rad), true);
  c->drawRect(bd, fillP(ui::wellGround(kBg)));
  const auto parts = layout();
  for (auto& [k, r] : parts) {
    c->save();
    c->clipRect(r);
    c->translate(r.left(), r.top());
    if (k == "spec") sound(c, x, r.width(), r.height());
    else if (k == "fft") spectrum(c, x, r.width(), r.height());
    else if (k == "wave") wave(c, x, r.width(), r.height());
    else levels(c, x, r.width(), r.height());
    c->restore();
    if (parts.size() > 1) c->drawRect(r.makeInset(.5f, .5f), lineP(white(.07f)));
  }
  c->restore();
}

void VizPanel::paintOver(SkCanvas* c, const Ctx&) {
  const SkRect b = bounds();
  const std::string& d = fV.fS.dock;
  if (d != "float") {
    c->drawRect(d == "bottom" ? SkRect::MakeXYWH(0, 0, b.width(), 1) : d == "top" ? SkRect::MakeXYWH(0, b.bottom() - 1, b.width(), 1)
                : d == "left" ? SkRect::MakeXYWH(b.right() - 1, 0, 1, b.height()) : SkRect::MakeXYWH(0, 0, 1, b.height()), fillP(white(.1f)));
    return;
  }
  SkPaint edge = lineP(winEdge(white(.12f)));
  edge.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), winCorner(12), winCorner(12)), edge);
  SkPathBuilder g;  // the corner that resizes
  g.moveTo(b.right() - 4, b.bottom() - 12).lineTo(b.right() - 4, b.bottom() - 4).lineTo(b.right() - 12, b.bottom() - 4).close();
  c->drawPath(g.detach(), fillP(white(.3f)));
}

// spectrogram | axis | spectrum lying on the same rows, the colour bar and the dB numbers under them
void VizPanel::sound(SkCanvas* c, const Ctx& x, float w, float h) {
  const VizState& S = fV.fS;
  const float foot = h >= 70 ? 13 : 0, ph = std::max(10.f, h - foot), R = (float)S.range;
  const float sideW = w >= 220 ? std::clamp(std::round(w * .26f), 70.f, 170.f) : 0, axW = sideW ? 30 : 0, sgW = std::max(20.f, w - sideW - axW);
  const Lut& L = lut(S.map);
  const SkColor ground = ui::wellGround(kBg);
  auto Y = [&](float hz) { return ph - ph * hzPos(hz); };
  fSg.paint(c, SkRect::MakeWH(sgW, ph), fV.sgN, Visualizer::kCols, S.map + std::to_string(S.range) + std::to_string(ground), [&](SkCanvas* to, uint64_t first, int n, float x0, float k, float H) {
    SkBitmap bm;  // a pixel per value, stretched to the picture's height
    bm.allocN32Pixels(n, P);
    for (int q = 0; q < n; ++q) {
      const uint8_t* v = &fV.sg[size_t((first + (uint64_t)q) % Visualizer::kCols) * P];
      for (int i = 0; i < P; ++i) {
        const float t = (R - v[i] * .6f) / R;
        *bm.getAddr32(q, P - 1 - i) = SkPreMultiplyColor(!v[i] || t <= 0 ? ground : L[(size_t)std::min(255, (int)std::lround(t * 255))]);
      }
    }
    bm.setImmutable();
    to->drawImageRect(bm.asImage(), SkRect::MakeXYWH(x0, 0, n * k, H), SkSamplingOptions(SkFilterMode::kLinear));
  });
  if (sideW) {
    const float ax = sgW + 1;
    for (float d = 10; d <= 10000; d *= 10)
      for (int m = 1; m < 10; ++m) {
        const float f = d * m;
        if (f < 20 || f > 20000) continue;
        const float len = m == 1 ? 5 : m == 2 || m == 5 ? 3.5f : 2;
        c->drawRect(SkRect::MakeXYWH(ax, std::round(Y(f)), len, 1), fillP(white(m == 1 ? .5f : .28f)));
      }
    float last = -100;
    for (float f : {20000.f, 10000.f, 5000.f, 2000.f, 1000.f, 500.f, 200.f, 100.f, 50.f, 20.f}) {
      const float yy = Y(f);
      if (yy - last < 10 || yy < 13 || yy > ph - 3) continue;
      last = yy;
      words(c, x, hzName(f), ax + 7, yy + 3, white(f == 100 || f == 1000 || f == 10000 ? .75f : .45f));
    }
    words(c, x, "Hz", ax + 7, 8, kAmber, 7);
    // the spectrum: loud = to the right
    const float x0 = sgW + axW, sw = sideW - 2;
    auto X = [&](float db) { return x0 + sw * std::clamp((db + R) / R, 0.f, 1.f); };
    for (int d = 0; d <= 3; ++d) c->drawRect(SkRect::MakeXYWH(std::round(X(-R * d / 3)), 0, 1, ph), fillP(white(.09f)));
    for (float f : {100.f, 1000.f, 10000.f}) c->drawRect(SkRect::MakeXYWH(x0, std::round(Y(f)), sw, 1), fillP(white(.05f)));
    if (fV.sgN && fV.live) {
      SkPathBuilder ln, hd;
      for (int i = 0; i < P; ++i) {
        const float yy = ph * (1 - i / float(P - 1));
        i ? ln.lineTo(X(fV.now[(size_t)i]), yy) : ln.moveTo(X(fV.now[(size_t)i]), yy);
        i ? hd.lineTo(X(fV.top[(size_t)i]), yy) : hd.moveTo(X(fV.top[(size_t)i]), yy);
      }
      SkPaint p = lineP(white(.3f));
      p.setAntiAlias(true);
      if (S.hold) c->drawPath(hd.detach(), p);
      const SkPath path = ln.detach();
      SkPathBuilder area(path);
      area.lineTo(x0, 0).lineTo(x0, ph).close();
      c->drawPath(area.detach(), fillP(withAlpha(kLine, .12f)));
      p.setColor(kLine);
      p.setStrokeWidth(1.25f);
      c->drawPath(path, p);
    }
    wordsR(c, x, "Tilt " + num(S.tilt, S.tilt == 4.5f ? 1 : 0) + (S.hold ? " \u00b7 max" : ""), w - 5, 10, white(.4f));
    if (foot)
      for (int d = 0; d <= 3; ++d) {
        const std::string t = num(-R * d / 3, 0);
        const float tw = textW(x, t, 8, true), xx = X(-R * d / 3);
        words(c, x, t, d == 0 ? xx - tw : d == 3 ? xx : xx - tw / 2, ph + 10, white(.45f));
      }
  } else {
    for (float f : {100.f, 1000.f, 10000.f}) words(c, x, hzName(f), 4, Y(f) + 3, white(.55f));
  }
  words(c, x, "Spectrogram \u00b7 " + nameOf(kMaps, S.map), 4, 10, white(.4f));
  if (!foot) return;
  const std::string lo = num(-R, 0);
  words(c, x, lo, 3, ph + 10, white(.45f));
  const float bx = 6 + textW(x, lo, 8, true), bw = std::clamp(sgW * .4f, 30.f, 120.f);
  SkColor cs[16];
  for (int i = 0; i < 16; ++i) cs[i] = L[(size_t)(i * 17)];
  const SkPoint pts[2] = {{bx, 0}, {bx + bw, 0}};
  SkPaint bar;
  bar.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 16, SkTileMode::kClamp));
  c->drawRect(SkRect::MakeXYWH(bx, ph + 5.5f, bw, 3), bar);
  words(c, x, "0", bx + bw + 3, ph + 10, white(.75f));
  words(c, x, "dBFS", bx + bw + 11, ph + 10, kAmber);
}

void VizPanel::spectrum(SkCanvas* c, const Ctx& x, float w, float h) {
  const VizState& S = fV.fS;
  const float left = 26, foot = 14, pw = std::max(10.f, w - left - 6), ph = std::max(10.f, h - foot - 4), y0 = 4;
  auto X = [&](float hz) { return left + pw * hzPos(hz); };
  auto Y = [&](float db) { return y0 + ph * std::clamp(-db / 100, 0.f, 1.f); };
  const int each = ph >= 130 ? 1 : 2;
  for (int d = 0; d <= 10; ++d) {  // 10 dB a line
    c->drawRect(SkRect::MakeXYWH(left, std::round(Y(-10.f * d)), pw, 1), fillP(white(d % 2 ? .04f : .08f)));
    if (d % each == 0) wordsR(c, x, num(-10.f * d, 0), left - 4, std::clamp(Y(-10.f * d) + 3, 9.f, h - foot), white(.45f));
  }
  for (float d = 10; d <= 10000; d *= 10)
    for (int m = 1; m < 10; ++m) if (d * m >= 20 && d * m <= 20000) c->drawRect(SkRect::MakeXYWH(std::round(X(d * m)), y0, 1, ph), fillP(white(m == 1 ? .12f : .04f)));
  for (float f : {20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f}) {
    if (w < 360 && f != 100 && f != 1000 && f != 10000) continue;
    const std::string t = hzName(f);
    words(c, x, t, X(f) - textW(x, t, 8, true) / 2, h - 4, white(f == 100 || f == 1000 || f == 10000 ? .75f : .45f));
  }
  wordsR(c, x, "Hz", w - 5, h - 4, kAmber, 7);
  if (fV.sgN && fV.live) {
    SkPathBuilder ln, hd;
    for (int i = 0; i < P; ++i) {
      const float px = left + pw * i / float(P - 1);
      i ? ln.lineTo(px, Y(fV.now[(size_t)i])) : ln.moveTo(px, Y(fV.now[(size_t)i]));
      i ? hd.lineTo(px, Y(fV.top[(size_t)i])) : hd.moveTo(px, Y(fV.top[(size_t)i]));
    }
    SkPaint p = lineP(white(.3f));
    p.setAntiAlias(true);
    if (S.hold) c->drawPath(hd.detach(), p);
    const SkPath path = ln.detach();
    SkPathBuilder area(path);
    area.lineTo(left + pw, y0 + ph).lineTo(left, y0 + ph).close();
    c->drawPath(area.detach(), fillP(withAlpha(kLine, .12f)));
    p.setColor(kLine);
    p.setStrokeWidth(1.25f);
    c->drawPath(path, p);
  }
  words(c, x, "Spectrum", left + 4, y0 + 9, white(.4f));
  wordsR(c, x, "Tilt " + num(S.tilt, S.tilt == 4.5f ? 1 : 0) + (S.hold ? " \u00b7 max" : ""), w - 9, y0 + 9, white(.4f));
}

void VizPanel::wave(SkCanvas* c, const Ctx& x, float w, float h) {
  const AnaSource& s = fV.ana.source("@master");
  const float mid = h / 2, a = mid * .95f;
  c->drawRect(SkRect::MakeXYWH(0, std::round(mid), w, 1), fillP(white(.06f)));
  fWave.paint(c, SkRect::MakeWH(w, h), s.waveN, AnaSource::kWave, "wave", [&](SkCanvas* to, uint64_t first, int n, float x0, float k, float H) {
    for (int q = 0; q < n; ++q) {
      const AnaSource::Col& v = s.wave[size_t((first + (uint64_t)q) % AnaSource::kWave)];
      const float a0 = std::round(x0 + q * k), a1 = std::round(x0 + (q + 1) * k), m = H / 2;
      SkPaint p;
      if (v.beat) { p.setColor(v.beat == 2 ? withAlpha(kAmber, .45f) : white(.12f)); to->drawRect(SkRect::MakeLTRB(a0, 0, a1, H), p); }
      const float up = std::clamp(v.mx, 0.f, 1.f) * m * .95f, dn = std::clamp(-v.mn, 0.f, 1.f) * m * .95f;
      const bool clip = std::max(v.mx, -v.mn) >= .999f;
      if (clip) { p.setColor(withAlpha(kRed, .25f)); to->drawRect(SkRect::MakeLTRB(a0 - k, 0, a1 + k, H), p); }
      p.setColor(clip ? kRed : SkColorSetARGB(217, 140, 210, 255));
      to->drawRect(SkRect::MakeLTRB(a0, m - up, a1, m + dn + k), p);
    }
  });
  const int seen = (int)std::min<uint64_t>(s.waveN, (uint64_t)std::min((int)w, AnaSource::kWave));
  float lastX = 1e9f;
  for (int q = 1; q <= seen; ++q) {
    const AnaSource::Col& v = s.wave[size_t((s.waveN - (uint64_t)q) % AnaSource::kWave)];
    if (v.beat != 2 || lastX - (w - q) < 18) continue;
    lastX = w - q;
    words(c, x, std::to_string(v.bar), w - q + 3, 10, withAlpha(kAmber, .8f), 9, true);
  }
  for (float k : {1.f, .5f}) for (float sg : {-1.f, 1.f}) c->drawRect(SkRect::MakeXYWH(0, std::round(mid + sg * a * k), k == 1 ? 5 : 3, 1), fillP(white(.4f)));
  words(c, x, "0", 7, mid - a + 7, white(.75f));
  words(c, x, "dBFS", 14, mid - a + 7, kAmber, 7);
  words(c, x, "\u22126", 7, mid - a * .5f + 3, white(.45f));
  words(c, x, "Waveform \u00b7 bars and clipping", 4, h - 4, white(.35f), 8);
  if (fV.colRate > 0)  // how long a stretch of it is
    for (double d : {.25, .5, 1., 2., 5., 10.}) {
      const float len = float(fV.colRate * d);
      if (len < 40) continue;
      if (len > std::min(160.f, w * .5f)) break;
      const float x1 = w - 6, yy = std::round(h - 14);
      c->drawRect(SkRect::MakeXYWH(x1 - len, yy, len, 1), fillP(kAmber));
      for (float e : {x1 - len, x1}) c->drawRect(SkRect::MakeXYWH(e, yy - 2, 1, 5), fillP(kAmber));
      wordsR(c, x, d >= 1 ? std::to_string((int)d) + " s" : std::to_string((int)(d * 1000)) + " ms", x1, yy - 4, white(.8f));
      break;
    }
}

void VizPanel::levels(SkCanvas* c, const Ctx& x, float w, float h) {
  const LoudModel& M = fV.ana.loud;
  const float bw = std::clamp((w - 40) / 3, 8.f, 22.f), top = 14, bot = std::max(24.f, h - 16), H = bot - top;
  auto Y = [&](float db) { return top + H - H * taper(db); };
  float last = -100;
  for (int d : {6, 0, -6, -12, -24, -40, -60}) {
    const float yy = Y((float)d);
    c->drawRect(SkRect::MakeXYWH(24, std::round(yy), 4, 1), fillP(white(.35f)));
    if (yy - last < 9) continue;
    last = yy;
    wordsR(c, x, num((float)d, 0), 22, yy + 3, white(.4f), 7);
  }
  const SkPoint pts[2] = {{0, bot}, {0, top}};
  const SkColor cs[4] = {0xff3ecf8e, kAmber, 0xffff9a3c, kRed};
  const SkScalar at[4] = {0, .7f, .92f, 1};
  SkPaint grad;
  grad.setShader(SkGradientShader::MakeLinear(pts, cs, at, 4, SkTileMode::kClamp));
  float peak = -90, mean = 0;
  for (int i = 0; i < 2; ++i) {
    const float px = 34 + i * (bw + 6), d = fV.live && M.pk[i] > 1e-6f ? 20 * std::log10(M.pk[i]) : -90;
    const float r = fV.live && fV.rms[i] > 1e-9f ? 10 * std::log10(fV.rms[i]) : -90;
    c->drawRect(SkRect::MakeLTRB(px, top, px + bw, bot), fillP(0xff121318));
    grad.setAlphaf(.4f);
    c->drawRect(SkRect::MakeLTRB(px, Y(d), px + bw, bot), grad);  // the peak, faint above the mean
    grad.setAlphaf(1);
    c->drawRect(SkRect::MakeLTRB(px, Y(std::min(r, d)), px + bw, bot), grad);
    const float hd = fV.live ? fV.hold[i] : -90;
    if (hd > -59) c->drawRect(SkRect::MakeXYWH(px, Y(hd), bw, 1.5f), fillP(hd > -.1f ? 0xffff3b3b : SK_ColorWHITE));
    if (d > -.1f) c->drawRect(SkRect::MakeXYWH(px, top - 6, bw, 4), fillP(kRed));
    words(c, x, i ? "R" : "L", px + bw / 2 - 3, h - 4, white(.5f), 9, true);
    peak = std::max(peak, hd);
    mean += fV.live ? fV.rms[i] / 2 : 0;
  }
  const float lx = 34 + 2 * (bw + 6) + 4;
  if (lx + 44 >= w) return;
  const float rms = mean > 1e-9f ? 10 * std::log10(mean) : -120;
  struct Row { const char* l; bool has; float v; const char* u; };
  const Row rows[4] = {{"Short-term", M.S > -69, M.S, "LUFS"}, {"Peak", peak > -89, peak, "dBFS"}, {"RMS", rms > -100, rms, "dBFS"}, {"Crest", rms > -100 && peak > -89, peak - rms, "dB"}};
  float yy = top + 8;
  for (auto& r : rows) {
    if (yy + 16 > bot + 8) break;
    words(c, x, r.l, lx, yy, white(.45f), 8.5f);
    const std::string t = r.has ? num(r.v, 1) : "\u2013";
    words(c, x, t, lx, yy + 14, 0xffeef1f6, 12, true);
    words(c, x, r.u, lx + textW(x, t, 12, true) + 5, yy + 14, kAmber, 7);
    yy += 27;
  }
}

}  // namespace fn::ui
