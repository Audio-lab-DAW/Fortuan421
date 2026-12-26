// Fortuan Native: the see-through analyser (see analyser.h). Sizes, scales, colours and texts are the web app's.
#include "arrange/analyser.h"
#include "core/ui/materials.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "arrange/draw_util.h"
#include "frame/json.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkImage.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "yoga/Yoga.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::ui {

namespace {
constexpr float kTop = -24, kSilent = -104, kHead = 28, kMinW = 240, kMinH = 120;
constexpr double kHoldOn = 1.8;  // seconds the pictures stay after the sound ended
constexpr int kP = song::LiveSpectrum::P;

const Icon kAdd{16, {{"M8 3v10M3 8h10", 1.6f}}};
const Icon kView{20, {{"M10 3a7 7 0 1 0 0 14c1.3 0 1.7-1 1.1-1.9-.6-1 .1-2.1 1.3-2.1H14a3 3 0 0 0 3-3c0-3.9-3.1-7-7-7z", 1.6f}, {"M6.6 9v.1M9.6 6.4v.1M13 8v.1", 2}}};
const Icon kDock{20, {{"M4.5 4h11A1.5 1.5 0 0 1 17 5.5v9a1.5 1.5 0 0 1-1.5 1.5h-11A1.5 1.5 0 0 1 3 14.5v-9A1.5 1.5 0 0 1 4.5 4z", 1.6f}, {"M3 12.2h14", 1.6f}, {"M4.2 13.6h11.6v1.4H4.2z", 0}}};
const Icon kPin{16, {{"M10.2 2.3 13.7 5.8 11.6 6.6 9.3 8.9 9.6 11.9 8.6 12.9 3.1 7.4 4.1 6.4 7.1 6.7 9.4 4.4z", 1.6f}, {"M5.6 10.4 2.4 13.6", 1.6f}}};
const Icon kClose{16, {{"M4 4l8 8M12 4l-8 8", 1.6f}}};

const std::vector<std::pair<const char*, const char*>> kColours = {
    {"track", "Source colour (track colour, white for the master)"}, {"heat", "Temperature heat map"},
    {"tri", "Three bands: bass red, mids green, treble blue"},       {"bass", "Bass heat: only the bass glows hot"},
    {"fire", "Fire"}, {"ice", "Ice"}, {"spectral", "Purple spectral"}, {"white", "Mono white"}, {"rainbow", "Rainbow by frequency"},
    {"logo", "Fortuan blue and teal"}};
const std::vector<std::pair<const char*, const char*>> kDocks = {{"float", "Window that floats over everything"}, {"bottom", "Strip at the bottom"},
    {"top", "Strip at the top"}, {"left", "Strip on the left"}, {"right", "Strip on the right"}};
const std::vector<std::pair<const char*, const char*>> kRanges = {{"60", "Steady scale, 60 dB tall"}, {"72", "Steady scale, 72 dB tall"},
    {"96", "Steady scale, 96 dB tall"}, {"auto", "Slow automatic: follows the song over several seconds"}};

template <class L>
std::string pick(const L& list, const std::string& v, const char* otherwise) {
  for (auto& [k, l] : list) if (v == k) return v;
  return otherwise;
}

using Lut = std::array<SkColor, 256>;
Lut makeLut(const std::vector<std::pair<float, SkColor>>& st) {
  Lut o;
  for (int i = 0; i < 256; ++i) {
    const float v = i / 255.f;
    size_t k = 1;
    while (k < st.size() - 1 && v > st[k].first) ++k;
    const float t = std::clamp((v - st[k - 1].first) / (st[k].first - st[k - 1].first), 0.f, 1.f);
    o[(size_t)i] = mix(st[k].second, st[k - 1].second, t);
  }
  return o;
}
const Lut& lut(const std::string& cm, SkColor col) {
  static const std::map<std::string, Lut> named = {
      {"heat", makeLut({{0, 0xff1b2a6b}, {.22f, 0xff2f6bff}, {.45f, 0xff25d0c8}, {.65f, 0xffffd23f}, {.85f, 0xffff8a1f}, {1, 0xffff5f46}})},
      {"fire", makeLut({{0, 0xff1a0603}, {.3f, 0xff7a1608}, {.55f, 0xffe2420f}, {.78f, 0xffffa21f}, {1, 0xfffff2b0}})},
      {"ice", makeLut({{0, 0xff06122a}, {.35f, 0xff1f4fa8}, {.65f, 0xff3fb5e8}, {.85f, 0xffa8ecff}, {1, 0xffffffff}})},
      {"spectral", makeLut({{0, 0xff0b0420}, {.3f, 0xff3b0f73}, {.55f, 0xff8a2bd1}, {.78f, 0xffe04fd6}, {1, 0xffffd1f4}})},
      {"white", makeLut({{0, 0xff16181e}, {1, 0xfff2f4f8}})},
      {"logo", makeLut({{0, 0xff0d1a3a}, {.35f, 0xff4c8dff}, {.62f, 0xff4cc9f0}, {.85f, 0xff3ecf8e}, {1, 0xffdceaf8}})}};
  if (cm == "track") {
    static std::map<SkColor, Lut> tracks;
    auto it = tracks.find(col);
    if (it == tracks.end()) {
      if (tracks.size() > 80) tracks.clear();
      it = tracks.emplace(col, makeLut({{0, 0xff08090c}, {.6f, col}, {1, mix(SK_ColorWHITE, col, 0.6f)}})).first;
    }
    return it->second;
  }
  auto it = named.find(cm);
  return it != named.end() ? it->second : named.at("heat");
}
SkColor tri(float lo, float mi, float hi, float v) {  // bass red, mids green, treble blue
  const float m = std::max({lo, mi, hi, 1 / 7.f}), R = lo / m, G = mi / m, B = hi / m, br = .3f + .7f * v;
  auto q = [&](float f) { return (U8CPU)std::clamp((int)std::lround(f * br), 0, 255); };
  return SkColorSetRGB(q(R * 255 + G * 50), q(G * 215 + R * 35 + B * 25), q(B * 255 + G * 20));
}
SkColor rainbow(float pos, float v) {
  const float hh = (1 - pos) * 4.2f, x = 1 - std::fabs(std::fmod(hh, 2.f) - 1), k = (.25f + .75f * v) * 255;
  const float r = hh < 1 ? 1 : hh < 2 ? x : hh < 4 ? 0 : x, g = hh < 1 ? x : hh < 3 ? 1 : hh < 4 ? x : 0, b = hh < 2 ? 0 : hh < 3 ? x : 1;
  return SkColorSetRGB((U8CPU)(r * k), (U8CPU)(g * k), (U8CPU)(b * k));
}
// the colour of a level at a place of the frequency axis (0 = bass, 1 = treble)
SkColor posColor(const std::string& cm, float pos, float v, SkColor col) {
  if (cm == "rainbow") return rainbow(pos, v);
  if (cm == "tri") {
    const float lo = std::clamp(1 - pos / .42f, 0.f, 1.f), hi = std::clamp((pos - .5f) / .35f, 0.f, 1.f);
    return tri(lo, std::clamp(1 - lo - hi, 0.f, 1.f), hi, v);
  }
  if (cm == "bass") v *= pos < .3f ? 1 : .42f;
  return lut(cm, col)[(size_t)std::clamp((int)std::lround(v * 255), 0, 255)];
}
// the colour of a level of the whole sound, whose bands are b3
SkColor levelColor(const std::string& cm, float v, SkColor col, const std::array<float, 3>& b3) {
  v = std::clamp(v, 0.f, 1.f);
  if (cm == "white") return 0xffe8ecf4;
  if (cm == "track") return col;
  if (cm == "tri") return tri(b3[0], b3[1], b3[2], v);
  if (cm == "bass") v = b3[0] * .85f + v * .15f;
  return lut(cm, col)[(size_t)std::lround(v * 255)];
}

float pointHz(int i) { return 20 * std::pow(1000.f, i / float(kP - 1)); }
float hzPos(float hz) { return std::log(hz / 20) / std::log(1000.f); }
const std::array<float, kP>& tilt() {  // 4.5 dB per octave around 1 kHz, as the ear expects music to fall
  static const auto t = [] { std::array<float, kP> o; for (int i = 0; i < kP; ++i) o[(size_t)i] = 4.5f * std::log2(pointHz(i) / 1000); return o; }();
  return t;
}

void words(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, SkColor col, float size = 9) { textAt(c, x, s, px, py, size, col, true, size > 10); }
std::string fmt(const char* f, double v) { char t[32]; std::snprintf(t, sizeof t, f, v); return t; }
SkColor white(float a) { return SkColorSetARGB((U8CPU)std::lround(a * 255), 255, 255, 255); }

// a button of the title row: an icon or a word, drawn quietly until it is on
class HeadBtn : public Button {
 public:
  HeadBtn(std::string text, const Icon* ic, float w, std::string t, std::function<void()> f) : Button(std::move(text), std::move(f)), fIc(ic) {
    width(w);
    height(22);
    shrink(0);
    padding(0, 0);
    tip = std::move(t);
    fLabel->setHidden(true);
  }
  float quiet = 0.8f;
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    Lit lit(this, c, x);
    if (fOn) lit.lamp(b, x.th.accentFill);
    lit.ready();
    if (fOn || hovered()) c->drawRRect(ui::cornered(b, 6), fillP(fOn ? SkColorSetARGB(64, 76, 141, 255) : white(.1f)));
    if (fOn) lit.edge(b, ctlCorner(6), true);
    const SkColor ink = fOn ? 0xffbcd6ff : withAlpha(0xffdfe2ec, hovered() ? 1 : quiet);
    if (fIc) { drawIcon(c, *fIc, SkRect::MakeXYWH(b.centerX() - 7, b.centerY() - 7, 14, 14), ink); return; }
    SkFont f = x.text.inter(600, 10.5f);
    const std::string& s = fLabel->text();
    const float w = utf8::width(f, s);
    utf8::draw(c, s, b.centerX() - w / 2, b.centerY() + 3.8f, f, fillP(ink));
  }
  std::string describe() const override { return fIc ? tip : fLabel->text(); }

 private:
  const Icon* fIc;
};

class ModBtn : public HeadBtn {  // a module's switch; dragged over another one it takes its place
 public:
  ModBtn(AnalyserView* v, const AnaModule& m, bool on)
      : HeadBtn("", &m.icon, 22, std::string(m.name) + ": " + m.what + ". Click to show or hide, drag to change the order.", nullptr), fV(v), fId(m.id) {
    quiet = 0.38f;
    setOn(on);
  }
  const std::string& module() const { return fId; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Down) { fDown = true; fMoved = false; fAt = p; return true; }
    if (e.kind == PointerEvent::Move && fDown) {
      if (std::hypot(p.x() - fAt.x(), p.y() - fAt.y()) >= 6) fMoved = true;
      return true;
    }
    if (e.kind == PointerEvent::Up && fDown) {
      fDown = false;
      if (!fMoved) { fV->toggleModule(fId); return true; }
      const float px = winRect().left() + p.x();
      for (auto& k : parent()->children()) {
        const SkRect r = k->winRect();
        if (px < r.left() || px >= r.right()) continue;
        for (auto& m : anaModules()) if (k.get() != this && k->describe().rfind(std::string(m.name) + ":", 0) == 0) { fV->moveModule(fId, m.id); return true; }
      }
      return true;
    }
    return false;
  }

 private:
  AnalyserView* fV;
  std::string fId;
  bool fDown = false, fMoved = false;
  SkPoint fAt{0, 0};
};

class Chip : public Button {  // a source: its colour and name; a click takes it out
 public:
  Chip(std::string text, SkColor col, std::function<void()> f) : Button(std::move(text), std::move(f)), fCol(col) {
    height(22);
    fLabel->setHidden(true);
    tip = "Click to remove from this overlay";
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    c->drawRRect(ui::cornered(SkRect::MakeXYWH(2, b.centerY() - 4, 8, 8), 2), fillP(fCol));
    c->save();
    c->clipRect(b);
    SkFont f = x.text.inter(600, 11);
    const std::string& s = fLabel->text();
    utf8::draw(c, s, 15, b.centerY() + 4, f, fillP(hovered() ? SK_ColorWHITE : 0xffdfe2ec));
    c->restore();
  }
  static float wide(const std::string& s) { return 19 + 6.4f * (float)s.size(); }

 private:
  SkColor fCol;
};
}  // namespace

const std::vector<AnaModule>& anaModules() {
  static const std::vector<AnaModule> m = {
      {"spec", "Spectrum", "How loud each pitch is right now, bass on the left", {20, {{"M2 15c3 0 3-10 6-10s3 7 6 7 2-3 4-3", 1.6f}}}},
      {"sgram", "Spectrogram", "Pitch over time: bass at the bottom, the newest sound at the right", {20, {{"M3 16V4M7 16V7M11 16V5M15 16V9M3 16h14", 1.6f}}}},
      {"stereo", "Stereo field", "Left against right: a vertical line is mono, a wide cloud is wide", {20, {{"M10 3l7 7-7 7-7-7zM10 3v14", 1.6f}}}},
      {"wave", "Waveform", "The scrolling waveform with bar lines", {20, {{"M2 10h2l2-5 3 10 3-8 2 6 2-3h2", 1.6f}}}},
      {"loud", "Loudness", "Momentary, short-term and integrated loudness of the master", {20, {{"M5 17V7M9 17V3M13 17V9M17 17V12", 1.6f}}}},
      {"corr", "Correlation", "+1 is mono, 0 is wide, below 0 cancels in mono", {20, {{"M3 10h14M10 6v8M3 7v6M17 7v6", 1.6f}}}}};
  return m;
}
static const AnaModule& moduleOf(const std::string& id) {
  for (auto& m : anaModules()) if (id == m.id) return m;
  return anaModules()[0];
}

bool AnaState::on(const std::string& m) const { for (auto& [k, v] : mods) if (k == m) return v; return false; }
int AnaState::count() const { int n = 0; for (auto& m : mods) n += m.second; return n; }

// ============================================================================================ the sound data

void AnaSource::take(song::LiveSpectrum&& s, double now, double beat, bool playing) {
  float peak = 0;
  for (float v : s.col) peak = std::max(peak, std::fabs(v));
  if (peak > 1e-4f) act = now;
  if (now - act > kHoldOn) return;
  last = std::move(s);
  std::rotate(dots.begin(), dots.end() - 1, dots.end());
  dots[0] = {last.frames, last.scale};
  // correlation, eased; the lowest value of the last three seconds
  if (peak > 1e-4f) {
    if (!hasCorr) { corr = corrLo = last.corr; corrAt = now; hasCorr = true; }
    corr += (last.corr - corr) * 0.23f;
    if (corr < corrLo) { corrLo = corr; corrAt = now; } else if (now - corrAt > 3) corrLo += (corr - corrLo) * 0.07f;
  }
  // bass, mids, treble
  const int split[4] = {0, (int)(hzPos(600) * (kP - 1)), (int)(hzPos(2500) * (kP - 1)), kP};
  const float boost[3] = {1, 1.12f, 1.45f};
  for (int b = 0; b < 3; ++b) {
    float sum = 0, mx = 0;
    for (int i = split[b]; i < split[b + 1]; ++i) { const float v = std::clamp((last.db[(size_t)i] + 100) / 70, 0.f, 1.f); sum += v; mx = std::max(mx, v); }
    const float v = std::min(1.f, (sum / float(split[b + 1] - split[b]) + mx) / 2 * boost[b]);
    b3[(size_t)b] = v > b3[(size_t)b] ? v : b3[(size_t)b] * .8f + v * .2f;
  }
  // two spectrogram columns and three of the waveform per report: 60 and 90 a second
  for (int k = 0; k < 2; ++k, ++sgN) {
    uint8_t* to = &sg[size_t(sgN % kSg) * kRows];
    for (int r = 0; r < kRows; ++r) {
      const int i = 2 * r;
      const float raw = std::max(last.db[(size_t)i], last.db[(size_t)i + 1]);
      const float v = raw > kSilent ? std::pow(std::clamp((raw + tilt()[(size_t)i] - (kTop - 74)) / 70, 0.f, 1.f), 1.3f) : 0;
      to[r] = (uint8_t)std::lround(v * 255);
    }
  }
  int mark = 0, bar = 0;
  if (playing) {
    const int fb = (int)std::floor(beat);
    if (fb != lastBeat) { mark = fb % 4 == 0 ? 2 : 1; bar = fb / 4 + 1; }
    lastBeat = fb;
  }
  for (int k = 0; k < 3; ++k, ++waveN) wave[size_t(waveN % kWave)] = {last.col[2 * k], last.col[2 * k + 1], b3, uint8_t(k ? 0 : mark), bar};
}

// ============================================================================================ the open analysers

Analysers::~Analysers() { for (auto* v : fViews) v->fGone = true; }

std::string Analysers::name(const std::string& s) const {
  if (s == "@master") return "Master";
  std::string n = trackName ? trackName(s) : "";
  return n.empty() ? "Track" : n;
}
SkColor Analysers::color(const std::string& s) const { return s == "@master" || !trackColor ? 0xffe8ecf4 : trackColor(s); }

AnalyserView* Analysers::view(const std::string& id) const {
  for (auto* v : fViews) if (v->id() == id) return v;
  return nullptr;
}

static void allModules(AnaState& s) {  // every module once, unknown ones out; a new analyser shows the spectrum
  std::vector<std::pair<std::string, bool>> o;
  for (auto& [k, v] : s.mods) {
    bool known = false, had = false;
    for (auto& m : anaModules()) known |= k == m.id;
    for (auto& e : o) had |= e.first == k;
    if (known && !had) o.push_back({k, v});
  }
  for (auto& m : anaModules()) {
    bool had = false;
    for (auto& e : o) had |= e.first == m.id;
    if (!had) o.push_back({m.id, false});
  }
  s.mods = std::move(o);
  if (!s.count()) for (auto& m : s.mods) if (m.first == "spec") m.second = true;
}

void Analysers::show() {
  if (!fList.empty()) return;
  auto s = std::make_shared<AnaState>();
  Window* w = window ? window() : nullptr;
  s->x = w ? std::max(20.f, w->size().width() - 520) : 20;
  allModules(*s);
  fList.push_back(std::move(s));
  changed(true);
}

void Analysers::toggle(const std::string& track) {
  if (!fList.empty()) {
    fList.clear();
    changed(true);
    return;
  }
  show();
  if (!track.empty()) fList[0]->src.push_back(track);
}

void Analysers::close(const std::string& id) {
  fList.erase(std::remove_if(fList.begin(), fList.end(), [&](auto& s) { return s->id == id; }), fList.end());
  changed(true);
}

void Analysers::setDock(AnaState& s, const std::string& where) {
  if (s.dock == where) return;
  if (where == "left" || where == "right")  // one at each side
    for (auto& o : fList) if (o.get() != &s && o->dock == where) o->dock = "float";
  s.dock = where;
  if (where != "float" && !s.dk1) {  // docked for the first time: every module, and heat colours (the master's own is plain white)
    s.dk1 = true;
    if (s.count() < 2) for (auto& m : s.mods) m.second = true;
    if (s.col == "track" && s.src[0] == "@master") s.col = "heat";
  }
  changed(true);
}

void Analysers::changed(bool rebuild) {
  save();
  if (!rebuild) return;
  fPlace = true;
  if (opened) opened();
  if (wakeUp) wakeUp();
}

void Analysers::save() {
  if (!onSave) return;
  using frame::Json;
  Json all = Json::array();
  for (auto& s : fList) {
    if (!s->pin && s->dock == "float") continue;
    Json o = Json::object(), src = Json::array(), mods = Json::array();
    for (auto& k : s->src) src.push(Json(k));
    for (auto& [k, v] : s->mods) { Json m = Json::array(); m.push(Json(k)); m.push(Json(v)); mods.push(std::move(m)); }
    o.set("id", Json(s->id)).set("x", Json((double)s->x)).set("y", Json((double)s->y)).set("w", Json((double)s->w)).set("h", Json((double)s->h));
    o.set("dh", Json((double)s->dh)).set("dw", Json((double)s->dw)).set("pin", Json(s->pin)).set("hold", Json(s->hold)).set("dk1", Json(s->dk1));
    o.set("dock", Json(s->dock)).set("col", Json(s->col)).set("rng", Json(s->rng)).set("src", std::move(src)).set("mods", std::move(mods));
    all.push(std::move(o));
  }
  onSave(all.dump());
}

void Analysers::restore(const std::string& text) {
  using frame::Json;
  bool ok = false;
  const Json all = Json::parse(text, &ok);
  if (!ok || all.type != Json::Arr) return;
  fList.clear();
  for (auto& o : all.a) {
    if (o.type != Json::Obj || fList.size() >= 8) continue;
    auto s = std::make_shared<AnaState>();
    auto flag = [&](const char* k, bool d) { auto* j = o.find(k); return j ? j->boolean(d) : d; };
    auto num = [&](const char* k, float d, float lo, float hi) { const double v = o.getNum(k, d); return std::isfinite(v) ? std::clamp((float)v, lo, hi) : d; };
    s->id = o.get("id", "main");
    bool twice = false;
    for (auto& e : fList) twice |= e->id == s->id;
    if (twice) continue;
    s->x = num("x", 20, -4000, 20000); s->y = num("y", 90, 0, 20000);
    s->w = num("w", 460, kMinW, 8000); s->h = num("h", 210, kMinH, 8000);
    s->dh = num("dh", 160, 70, 520); s->dw = num("dw", 250, 150, 700);
    s->pin = flag("pin", false); s->hold = flag("hold", true); s->dk1 = flag("dk1", false);
    s->dock = pick(kDocks, o.get("dock"), "float");
    s->col = pick(kColours, o.get("col"), "track");
    s->rng = pick(kRanges, o.get("rng"), "72");
    if (auto* j = o.find("src"); j && j->type == Json::Arr) { s->src.clear(); for (auto& k : j->a) if (!k.str().empty() && s->src.size() < 8) s->src.push_back(k.str()); }
    if (s->src.empty()) s->src = {"@master"};
    if (auto* j = o.find("mods"); j && j->type == Json::Arr) for (auto& m : j->a) if (m.type == Json::Arr && m.a.size() == 2) s->mods.push_back({m.a[0].str(), m.a[1].boolean()});
    allModules(*s);
    fList.push_back(std::move(s));
  }
  if (fList.empty() && fViews.empty()) return;  // nothing kept: the start stays without extra frames
  fPlace = true;
  if (opened) opened();
  if (wakeUp) wakeUp();
}

void Analysers::songChanged() {
  const std::vector<std::string> have = tracks ? tracks() : std::vector<std::string>{};
  bool any = false;
  for (auto& s : fList) {
    auto gone = [&](const std::string& k) { return k != "@master" && std::find(have.begin(), have.end(), k) == have.end(); };
    const size_t n = s->src.size();
    s->src.erase(std::remove_if(s->src.begin(), s->src.end(), gone), s->src.end());
    if (s->src.empty()) s->src = {"@master"};
    any |= s->src.size() != n;
  }
  fSrc.clear();
  fAsked.clear();
  if (!fList.empty()) changed(true);
  (void)any;
}

// the views again from the states: docked ones into the strips around the arrangement, the others as layers
void Analysers::place() {
  Window* w = window ? window() : nullptr;
  if (!w) return;
  fPlace = false;
  for (auto* v : std::vector<AnalyserView*>(fViews)) {
    fViews.erase(std::remove(fViews.begin(), fViews.end(), v), fViews.end());
    v->fGone = true;
    if (v->parent()) v->parent()->removeChild(v);
    else w->closeLayer(v);
  }
  for (auto& s : fList) {
    View* to = s->dock == "top" ? top : s->dock == "bottom" ? bottom : s->dock == "left" ? left : s->dock == "right" ? right : nullptr;
    auto v = std::make_unique<AnalyserView>(*this, s);
    fViews.push_back(v.get());
    if (to) to->addChild(std::move(v));
    else w->openLayer(std::move(v), {s->x, s->y}, false, false);
  }
  for (auto it = fSrc.begin(); it != fSrc.end();) {  // sources nobody shows
    bool used = false;
    for (auto& s : fList) used |= std::find(s->src.begin(), s->src.end(), it->first) != s->src.end();
    used |= onVisual && it->first == "@master";
    it = used ? std::next(it) : fSrc.erase(it);
  }
}

void Analysers::ask(double now) {
  std::string ids;
  std::vector<std::string> had;
  if (onMaster || onVisual) { had.push_back("@master"); ids = "@master"; }
  for (auto& s : fList)
    for (auto& k : s->src)
      if (std::find(had.begin(), had.end(), k) == had.end() && had.size() < 8) { had.push_back(k); ids += (ids.empty() ? "" : ",") + k; }
  if (ids == fAsked && (ids.empty() || now - fAskAt < 1.5)) return;  // the engine forgets a list nobody asks for again
  if (song::Engine* e = engine ? engine() : nullptr) { e->showSpectra(ids); fAsked = ids; fAskAt = now; }
}

bool Analysers::sounding(const std::string& src, double now) const {
  auto it = fSrc.find(src);
  return it != fSrc.end() && now - it->second.act < kHoldOn;
}

bool Analysers::step(double now, double beat, bool playing) {
  if (fPlace) place();
  if (fList.empty() && fAsked.empty() && !onMaster && !onVisual) return false;
  ask(now);
  std::vector<song::LiveSpectrum> in;
  song::Engine* e = engine ? engine() : nullptr;
  const bool any = e && e->spectra(in), got = any && (!fList.empty() || onVisual);
  if (any && onMaster) for (auto& s : in) if (s.id == "@master") onMaster(s);
  if (got)
    for (auto& s : in) {
      const bool also = onVisual && s.id == "@master";
      bool used = also;
      for (auto& l : fList) used |= std::find(l->src.begin(), l->src.end(), s.id) != l->src.end();
      if (!used) continue;
      AnaSource& to = source(s.id);
      to.take(std::move(s), now, beat, playing);
      if (also && now - to.act < kHoldOn) onVisual(to.last, now);
    }
  bool active = false;
  for (auto& [k, s] : fSrc) active |= now - s.act < kHoldOn;
  if ((got && active) || active != fWasActive) for (auto* v : fViews) v->report(std::clamp(now - fNow, 0.0, 0.1));
  if (got) fNow = now;
  fWasActive = active;
  return active;
}

// ============================================================================================ scrolling pictures

void RingPicture::paint(SkCanvas* c, const SkRect& r, uint64_t have, int keep, const std::string& key, const Draw& cols) {
  const int N = std::min(keep, std::max(8, (int)std::ceil(r.width())));
  const float k = std::max(0.25f, c->getLocalToDeviceAs3x3().getScaleX());
  const int W = (int)std::ceil(N * k), H = std::max(1, (int)std::ceil(r.height() * k));
  if (!fSurf || fKey != key || fSurf->width() != W || fSurf->height() != H || fAt > have) {
    if (!fSurf || fSurf->width() != W || fSurf->height() != H) {
      const SkImageInfo ii = SkImageInfo::MakeN32Premul(W, H);
      fSurf = c->makeSurface(ii);
      if (!fSurf) fSurf = SkSurfaces::Raster(ii);
      if (!fSurf) return;
    }
    fSurf->getCanvas()->clear(SK_ColorTRANSPARENT);
    fKey = key;
    fAt = 0;
  }
  if (fAt + (uint64_t)N < have) fAt = have - (uint64_t)N;
  SkCanvas* rc = fSurf->getCanvas();
  while (fAt < have) {
    const int at = int(fAt % (uint64_t)N), n = (int)std::min<uint64_t>(have - fAt, uint64_t(N - at));
    SkPaint clr;
    clr.setBlendMode(SkBlendMode::kClear);
    rc->drawRect(SkRect::MakeLTRB(std::round(at * k), 0, std::round((at + n) * k), (float)H), clr);
    cols(rc, fAt, n, at * k, k, (float)H);
    fAt += (uint64_t)n;
    drawnColumns += (uint64_t)n;
  }
  const sk_sp<SkImage> img = fSurf->makeImageSnapshot();
  const float cut = float(have % (uint64_t)N), x0 = r.right() - N;  // the newest column is left of the cut
  const SkSamplingOptions smp(SkFilterMode::kLinear);
  auto part = [&](float a, float b, float to) {
    if (b > a) c->drawImageRect(img, SkRect::MakeLTRB(a * k, 0, b * k, (float)H), SkRect::MakeXYWH(to, r.top(), b - a, r.height()), smp, nullptr, SkCanvas::kStrict_SrcRectConstraint);
  };
  part(cut, (float)N, x0);
  part(0, cut, r.right() - cut);
}

// ============================================================================================ one analyser

AnalyserView::AnalyserView(Analysers& a, std::shared_ptr<AnaState> st) : fA(a), fKeep(std::move(st)), fS(*fKeep), fId(fS.id) {
  AnaState& s = fS;
  clips = true;
  if (floating()) { width(s.w); height(s.h); }
  else if (s.dock == "top" || s.dock == "bottom") height(s.dh);
  else { width(s.dw); grow(); }
  shrink(0);
  outset = 0;
  build();
}
AnalyserView::~AnalyserView() { if (!fGone) fA.fViews.erase(std::remove(fA.fViews.begin(), fA.fViews.end(), this), fA.fViews.end()); }

constexpr float kTabW = 0;  // its title is set into the window's upper line
bool AnalyserView::wantsCompact(const Ctx*) const {
  float need = 5 * 24 + 6 * 28 + 24 + kTabW;
  for (auto& k : fS.src) need += Chip::wide(fA.name(k)) + 6;
  return floating() && (fS.pin || fS.w < need || fS.h < 110);
}

void AnalyserView::build() {
  clearChildren();
  fCompact = wantsCompact(nullptr);
  fHead = nullptr;
  auto pinned = [this] {
    fS.pin = !fS.pin;
    if (Window* w = window()) w->notify(fS.pin ? "Pinned: this analyser stays on top and opens again next time." : "Unpinned.");
    fA.changed(true);
  };
  auto closeIt = [this] { fA.close(fId); };
  if (fCompact) {  // only two small buttons over the picture
    fHead = add<View>();
    fHead->row().gap(3).padding(5, 5).justify(2);
    fHead->height(38);
    YGNodeStyleSetPadding(fHead->node(), YGEdgeTop, 11);  // under its title, which is set into the window's line
    auto small = [&](const Icon* ic, const char* t, std::function<void()> f) { auto* b = fHead->add<HeadBtn>("", ic, 22.f, t, std::move(f)); b->quiet = .55f; return b; };
    if (fS.pin) small(&kPin, "Unpin", pinned)->setOn(true);
    addFloatPill(this, "Analyser", closeIt, [this] { return menu(); });  // its name, gear and X float above the small picture
    return;
  }
  const bool side = fS.dock == "left" || fS.dock == "right";
  fHead = add<View>();
  fHead->row().alignItems(1).gap(1).padding(3, 6);
  if (side) fHead->wrap();
  else fHead->height(floating() ? kHead + 9 : kHead);
  if (floating()) YGNodeStyleSetPadding(fHead->node(), YGEdgeTop, 12);
  View* names = fHead->add<View>();
  names->row().alignItems(1).gap(6);
  names->clips = true;
  if (side) names->widthPct(100);
  else names->grow().shrink(1);
  names->minWidth(0);
  for (auto& k : fS.src) {
    const std::string n = fA.name(k);
    auto* ch = names->add<Chip>(n, fA.color(k), [this, k] {
      if (fS.src.size() < 2) return;
      fS.src.erase(std::remove(fS.src.begin(), fS.src.end(), k), fS.src.end());
      fPeak.clear();
      fA.changed(true);
    });
    ch->width(Chip::wide(n)).shrink(0);
  }
  for (auto& [k, on] : fS.mods) fHead->add<ModBtn>(this, moduleOf(k), on);
  auto btn = [&](const char* text, const Icon* ic, float w, const char* t, std::function<void()> f) { return fHead->add<HeadBtn>(text, ic, w, t, std::move(f)); };
  auto menuAt = [this](HeadBtn* const* b, std::vector<MenuItem> items) { const SkRect r = (*b)->winRect(); openMenu(*window(), std::move(items), {r.left(), r.bottom() + 3}); };
  auto menuBtn = [&](const Icon* ic, const char* t, std::vector<MenuItem> (AnalyserView::*items)()) {
    auto at = std::make_shared<HeadBtn*>(nullptr);
    *at = btn("", ic, 24, t, [this, at, menuAt, items] { menuAt(at.get(), (this->*items)()); });
  };
  menuBtn(&kAdd, "Compare: add another source to the spectrum", &AnalyserView::addMenu);
  btn("Peak", nullptr, 36, "Peak line on the spectrum", [this] { fS.hold = !fS.hold; fPeak.clear(); fA.changed(false); fBuild = true; animate(); })->setOn(fS.hold);
  menuBtn(&kView, "Colours and spectrum height", &AnalyserView::viewMenu);
  menuBtn(&kDock, "Where the analyser sits: a floating window, or a strip at the bottom, top, left or right of the main window", &AnalyserView::dockMenu);
  if (!floating()) { btn("", &kClose, 24, "Close", closeIt); return; }
  btn("", &kPin, 24, "Pin: stays on top and opens again next time", pinned);
  addFloatPill(this, "Analyser", closeIt, [this] { return menu(); });  // floating above it: the small Analyser has no row
}

bool AnalyserView::tick(double) {  // the title row is made again outside its own buttons' clicks
  if (fBuild) { fBuild = false; build(); invalidate(); }
  return false;
}

SkRect AnalyserView::body() const {
  SkRect b = bounds();
  if (fHead && !fCompact) b.fTop = fHead->frame().bottom();
  return b;
}

std::vector<std::pair<std::string, SkRect>> AnalyserView::layout() const {
  std::vector<std::pair<std::string, SkRect>> o;
  const SkRect b = body();
  const bool col = column();
  const float all = col ? b.height() : b.width(), across = col ? b.width() : b.height();
  std::vector<float> size;
  float fixed = 0;
  int open = 0;
  const bool one = fS.count() < 2;
  for (auto& [k, on] : fS.mods) {
    if (!on) continue;
    float s = 0;  // 0 = shares what is left
    if (!one) s = k == "stereo" ? std::min(across, all * .32f) : k == "loud" ? (col ? 122.f : 158.f) : k == "corr" ? (col ? 42.f : 66.f) : 0;
    o.push_back({k, SkRect::MakeEmpty()});
    size.push_back(s);
    fixed += s;
    open += s == 0;
  }
  const float scale = fixed > 0 && (!open || fixed > all * .8f) ? (open ? all * .8f : all) / fixed : 1;
  const float share = open ? std::max(0.f, all - fixed * scale) / open : 0;
  float at = 0;
  for (size_t i = 0; i < o.size(); ++i) {
    const float s = size[i] > 0 ? size[i] * scale : share;
    o[i].second = col ? SkRect::MakeLTRB(b.left(), std::round(b.top() + at), b.right(), std::round(b.top() + at + s))
                      : SkRect::MakeLTRB(std::round(b.left() + at), b.top(), std::round(b.left() + at + s), b.bottom());
    at += s;
  }
  return o;
}
SkRect AnalyserView::moduleRect(const std::string& m) const {
  for (auto& [k, r] : layout()) if (k == m) return r;
  return SkRect::MakeEmpty();
}

void AnalyserView::report(double dt) {
  fActive = false;
  float top = -200;
  for (auto& k : fS.src) {
    AnaSource& s = fA.source(k);
    if (window() && window()->now() - s.act >= kHoldOn) continue;
    fActive = true;
    if ((int)s.last.db.size() != kP) continue;
    auto& pk = fPeak[k];
    if ((int)pk.size() != kP) pk.assign((size_t)kP, -300);
    const float rng = fS.rng == "auto" ? 72 : std::strtof(fS.rng.c_str(), nullptr);
    const float fall = 21 * (float)dt * rng / std::max(40.f, moduleRect("spec").height());  // 21 points a second
    for (int i = 0; i < kP; ++i) {
      const float raw = s.last.db[(size_t)i], v = raw > kSilent ? raw + tilt()[(size_t)i] : -300;
      pk[(size_t)i] = std::max(pk[(size_t)i] - fall, v);
      top = std::max(top, v);
    }
  }
  if (!fActive) fPeak.clear();
  if (fS.rng == "auto" && top > -150) {  // up quickly, down only after six quiet seconds
    const float want = std::ceil((top + 6) / 6) * 6, d = (float)dt;
    if (fTop < -900) fTop = want;
    if (want > fTop) { fTop += (want - fTop) * std::min(1.f, d * 1.5f); fLow = 0; }
    else if (want < fTop - 6) { fLow += d; if (fLow > 6) fTop -= d * 1.5f; }
    else fLow = 0;
  }
  invalidate(body());
}

void AnalyserView::toggleModule(const std::string& k) {
  for (auto& m : fS.mods) {
    if (m.first != k) continue;
    if (m.second && fS.count() < 2) { if (window()) window()->notify("One module always stays on."); return; }
    m.second = !m.second;
  }
  fA.changed(false);
  fBuild = true;
  animate();
}
void AnalyserView::moveModule(const std::string& k, const std::string& to) {
  auto at = [&](const std::string& n) { return std::find_if(fS.mods.begin(), fS.mods.end(), [&](auto& m) { return m.first == n; }) - fS.mods.begin(); };
  const auto i = at(k), j = at(to), n = (decltype(i))fS.mods.size();
  if (i == n || j == n || i == j) return;
  auto it = fS.mods[(size_t)i];
  fS.mods.erase(fS.mods.begin() + i);
  fS.mods.insert(fS.mods.begin() + j, it);
  fA.changed(false);
  fBuild = true;
  animate();
}

// ---- menus

static MenuItem title(const char* t) { MenuItem m; m.label = t; m.disabled = true; return m; }
static MenuItem line() { MenuItem m; m.label = "-"; return m; }
static MenuItem choice(std::string t, bool on, std::function<void()> f) { MenuItem m; m.label = std::move(t); m.check = true; m.checked = on; m.run = std::move(f); return m; }

std::vector<MenuItem> AnalyserView::viewMenu() {
  std::vector<MenuItem> o{title("Colours")};
  for (auto& [k, l] : kColours) o.push_back(choice(l, fS.col == k, [this, k = std::string(k)] { fS.col = k; fA.changed(false); invalidate(); }));
  o.push_back(line());
  o.push_back(title("Spectrum height"));
  for (auto& [k, l] : kRanges) o.push_back(choice(l, fS.rng == k, [this, k = std::string(k)] { fS.rng = k; fTop = -1000; fPeak.clear(); fA.changed(false); invalidate(); }));
  return o;
}
std::vector<MenuItem> AnalyserView::dockMenu() {
  std::vector<MenuItem> o{title("Where the analyser sits")};
  for (auto& [k, l] : kDocks) o.push_back(choice(l, fS.dock == k, [this, k = std::string(k)] { fA.setDock(fS, k); }));
  return o;
}
std::vector<MenuItem> AnalyserView::addMenu() {
  std::vector<MenuItem> o{title("Compare with")};
  std::vector<std::string> ids{"@master"};
  if (fA.tracks) for (auto& t : fA.tracks()) ids.push_back(t);
  for (auto& k : ids) {
    if (std::find(fS.src.begin(), fS.src.end(), k) != fS.src.end()) continue;
    MenuItem m;
    m.label = fA.name(k);
    m.disabled = fS.src.size() >= 8;
    m.run = [this, k] { fS.src.push_back(k); fA.changed(true); };
    o.push_back(std::move(m));
  }
  return o;
}
std::vector<MenuItem> AnalyserView::menu() {
  std::vector<MenuItem> o{title("Modules")};
  for (auto& [k, on] : fS.mods) o.push_back(choice(moduleOf(k).name, on, [this, k = k] { toggleModule(k); }));
  o.push_back(line());
  MenuItem v; v.label = "Colours and spectrum height"; v.kids = viewMenu();
  MenuItem d; d.label = "Where the analyser sits"; d.kids = dockMenu();
  o.push_back(std::move(v));
  o.push_back(std::move(d));
  o.push_back(choice("Peak line on the spectrum", fS.hold, [this] { fS.hold = !fS.hold; fPeak.clear(); fA.changed(false); fBuild = true; animate(); }));
  MenuItem r; r.label = "Start the loudness measurement again"; r.run = [this] { fA.loud.reset(); };
  MenuItem x; x.label = "Close the analyser"; x.run = [this] { fA.close(fId); };
  o.push_back(std::move(r));
  o.push_back(line());
  o.push_back(std::move(x));
  return o;
}

// ---- mouse

SkRect AnalyserView::sizer() const {
  const SkRect b = bounds();
  if (floating()) return SkRect::MakeLTRB(b.right() - 14, b.bottom() - 14, b.right(), b.bottom());
  if (fS.dock == "bottom") return SkRect::MakeLTRB(0, 0, b.right(), 5);
  if (fS.dock == "top") return SkRect::MakeLTRB(0, b.bottom() - 5, b.right(), b.bottom());
  if (fS.dock == "left") return SkRect::MakeLTRB(b.right() - 5, 0, b.right(), b.bottom());
  return SkRect::MakeLTRB(0, 0, 5, b.bottom());
}

bool AnalyserView::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button == 1) {
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) { const SkRect r = winRect(); openMenu(*window(), menu(), {r.left() + p.x(), r.top() + p.y()}); }
    return true;
  }
  const SkRect r = winRect();
  const SkPoint at{r.left() + p.x(), r.top() + p.y()};
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fGrab = at;
    fDrag = None;
    if (sizer().contains(p.x(), p.y())) { fDrag = Size; fFrom = r; return true; }
    if (!fCompact && fS.count() > 1)
      for (auto& [k, m] : layout())
        if (SkRect::MakeLTRB(m.left(), m.top(), m.right(), m.top() + 15).contains(p.x(), p.y())) { fDrag = Module; fDragMod = k; return true; }
    if (floating() && (fCompact || p.y() < body().top())) { fDrag = MoveIt; fFrom = r; }
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag != None) {
    const float dx = at.x() - fGrab.x(), dy = at.y() - fGrab.y();
    if (fDrag == MoveIt) {
      window()->placeLayer(this, {fFrom.left() + dx, std::max(0.f, fFrom.top() + dy)});
    } else if (fDrag == Size) {
      if (floating()) { fS.w = std::max(kMinW, fFrom.width() + dx); fS.h = std::max(kMinH, fFrom.height() + dy); width(fS.w); height(fS.h); }
      else if (fS.dock == "top" || fS.dock == "bottom") { fS.dh = std::clamp(fFrom.height() + (fS.dock == "top" ? dy : -dy), 70.f, 520.f); height(fS.dh); }
      else { fS.dw = std::clamp(fFrom.width() + (fS.dock == "left" ? dx : -dx), 150.f, 700.f); width(fS.dw); }
      relayout();
      invalidate();
      if (wantsCompact(nullptr) != fCompact) { fBuild = true; animate(); }
    } else {
      for (auto& [k, m] : layout())
        if (k != fDragMod && (column() ? p.y() >= m.top() && p.y() < m.bottom() : p.x() >= m.left() && p.x() < m.right())) { moveModule(fDragMod, k); break; }
      invalidate(body());
    }
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag != None) {
    if (fDrag == MoveIt || (fDrag == Size && floating())) { fS.x = r.left(); fS.y = r.top(); }
    fDrag = None;
    fA.changed(false);
    return true;
  }
  return false;
}

// ---- drawing

static SkRRect winRound(const SkRect& r) { return SkRRect::MakeRectXY(r, ui::winCorner(12), ui::winCorner(12)); }

void AnalyserView::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const bool fl = floating();
  if (fl && ui::glassBody) {}  // its ground is the glass
  else if (fl) c->drawRRect(winRound(b), fillP(ui::flatLook() ? ui::winBody(0) : SkColorSetARGB(190, 10, 11, 16)));
  else c->drawRect(b, fillP(ui::wellGround(0xff0a0b10)));
  if (fHead && !fCompact) {
    c->save();
    c->clipRect(SkRect::MakeLTRB(0, 0, b.right(), fHead->frame().bottom()));
    if (fl) c->drawRRect(winRound(b), fillP(white(ui::flatLook() ? 0 : .04f)));
    else c->drawRect(b, fillP(white(.035f)));
    c->restore();
    if (!fl) c->drawRect(SkRect::MakeXYWH(0, fHead->frame().bottom() - 1, b.width(), 1), fillP(white(.07f)));
  }
  const SkRect bd = body();
  if (c->quickReject(bd)) return;
  if (fl && ui::flatLook() && !ui::glassBody) c->drawRect(bd.makeInset(1, 1), fillP(ui::wellGround(0)));  // the pictures lie in one well
  ++frames;
  const auto mods = layout();
  const bool many = mods.size() > 1;
  for (auto& [k, r] : mods) {
    SkRect in = r;
    if (many) {
      if (r.left() > bd.left()) { c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), 1, r.height()), fillP(white(.09f))); in.fLeft += 1; }
      if (r.top() > bd.top()) c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), r.width(), 1), fillP(white(.09f)));
      in.fTop += 15;
    }
    if (in.width() < 6 || in.height() < 6) continue;
    c->save();
    c->clipRect(r);
    if (many) {
      const std::string n = moduleOf(k).name;
      SkFont f = x.text.inter(600, k == "corr" ? 9.f : 9.5f);
      const float w = utf8::width(f, n);
      utf8::draw(c, n, k == "corr" ? std::max(r.left() + 2, r.centerX() - w / 2) : r.right() - 8 - w, r.top() + 11, f,
                        fillP(white(fDrag == Module && fDragMod == k ? 1 : .42f)));
    }
    c->save();
    c->clipRect(in);
    c->translate(in.left(), in.top());
    const SkRect o = SkRect::MakeWH(in.width(), in.height());
    if (k == "spec") spec(c, x, o, fActive);
    else if (k == "sgram") sgram(c, x, o, fActive);
    else if (k == "stereo") stereo(c, x, o, fActive);
    else if (k == "wave") wave(c, x, o, fActive);
    else if (k == "loud") loudness(c, x, o, fActive);
    else corr(c, x, o, fActive);
    c->restore();
    c->restore();
  }
}

void AnalyserView::paintOver(SkCanvas* c, const Ctx&) {
  const SkRect b = bounds();
  if (!floating()) {
    const SkRect e = fS.dock == "bottom" ? SkRect::MakeXYWH(0, 0, b.width(), 1) : fS.dock == "top" ? SkRect::MakeXYWH(0, b.bottom() - 1, b.width(), 1)
                   : fS.dock == "left" ? SkRect::MakeXYWH(b.right() - 1, 0, 1, b.height()) : SkRect::MakeXYWH(0, 0, 1, b.height());
    c->drawRect(e, fillP(white(.12f)));
    return;
  }
  SkPaint edge = lineP(fS.pin ? SkColorSetARGB(140, 76, 201, 240) : ui::winEdge(white(.14f)));
  edge.setAntiAlias(true);
  c->save();
  if (ear && View::alive(ear)) ear->asWinTab()->cutLine(c);
  c->drawRRect(winRound(b.makeInset(.5f, .5f)), edge);
  c->restore();
  SkPathBuilder g;  // the corner that resizes
  g.moveTo(b.right() - 4, b.bottom() - 12).lineTo(b.right() - 4, b.bottom() - 4).lineTo(b.right() - 12, b.bottom() - 4).close();
  c->drawPath(g.detach(), fillP(white(.3f)));
}

void AnalyserView::spec(SkCanvas* c, const Ctx& x, const SkRect& r, bool act) {
  const float w = r.width(), h = r.height(), rng = fS.rng == "auto" ? 72 : std::strtof(fS.rng.c_str(), nullptr);
  const float top = fS.rng == "auto" && fTop > -900 ? fTop : kTop, bot = top - rng;
  auto Y = [&](float db) { return (1 - std::clamp((db - bot) / rng, 0.f, 1.f)) * h; };
  for (float f : {50.f, 100.f, 200.f, 500.f, 1e3f, 2e3f, 5e3f, 1e4f}) {
    const float px = std::round(hzPos(f) * w);
    c->drawRect(SkRect::MakeXYWH(px, 0, 1, h), fillP(white(.06f)));
    if (w > 150 || f == 100 || f == 1e3f || f == 1e4f) words(c, x, f >= 1e3f ? std::to_string((int)(f / 1e3f)) + "k" : std::to_string((int)f), px + 2, h - 3, white(.35f));
  }
  for (float db = std::floor(top / 12) * 12; db > bot; db -= 12) c->drawRect(SkRect::MakeXYWH(0, std::round(Y(db)), w, 1), fillP(white(.05f)));
  if (act)
    for (size_t si = 0; si < fS.src.size(); ++si) {
      const AnaSource& s = fA.source(fS.src[si]);
      const SkColor col = fA.color(fS.src[si]);
      if ((int)s.last.db.size() != kP) continue;
      const int step = w < 200 ? 2 : 1;
      SkPathBuilder lineB, hold;
      bool any = false, vis = false;
      float dash = -100;
      const auto pk = fPeak.find(fS.src[si]);
      for (int i = 0; i < kP; i += step) {
        const float px = i / float(kP - 1) * w, raw = s.last.db[(size_t)i], y = raw > kSilent ? Y(raw + tilt()[(size_t)i]) : h;
        any |= y < h - .5f;
        i ? lineB.lineTo(px, y) : lineB.moveTo(px, y);
        if (fS.hold && pk != fPeak.end()) {
          const float hy = Y(pk->second[(size_t)i]);
          vis |= hy < h - 1;
          if (px >= dash + 5) { dash = px; hold.moveTo(px, hy); }  // two points drawn, three left out
          else if (px <= dash + 2.5f) hold.lineTo(px, hy);
        }
      }
      if (any) {
        SkPaint fill = fillP(col), stroke = lineP(col, 1.5f);
        const bool scheme = !si && fS.col != "track";
        if (scheme) {
          SkColor cs[13];
          SkPoint pts[2] = {{0, 0}, {0, h}};
          int n = 7;
          if (fS.col == "tri" || fS.col == "bass" || fS.col == "rainbow") {
            n = 13;
            pts[1] = {w, 0};
            for (int q = 0; q < n; ++q) cs[q] = posColor(fS.col, q / 12.f, .95f, col);
          } else for (int q = 0; q < n; ++q) cs[q] = lut(fS.col, col)[(size_t)std::lround(255 - q / 6.f * 190)];
          auto sh = SkGradientShader::MakeLinear(pts, cs, nullptr, n, SkTileMode::kClamp);
          fill.setShader(sh);
          stroke.setShader(sh);
        }
        const SkPath path = lineB.detach();
        SkPathBuilder area(path);
        area.lineTo(w, h).lineTo(0, h).close();
        fill.setAlphaf(si ? .1f : scheme ? .3f : .22f);
        c->drawPath(area.detach(), fill);
        stroke.setAntiAlias(true);
        c->drawPath(path, stroke);
      }
      if (vis) {
        SkPaint p = lineP(withAlpha(col, .45f), 1);
        p.setAntiAlias(true);
        c->drawPath(hold.detach(), p);
      }
    }
  for (float db = std::floor(top / 12) * 12; db > bot + 4; db -= 12)
    if (Y(db) >= 10) words(c, x, (db < 0 ? "\u2212" : "") + std::to_string((int)std::fabs(db)) + " dB", 3, Y(db) - 2, white(.28f));
}

void AnalyserView::sgram(SkCanvas* c, const Ctx& x, const SkRect& r, bool) {
  const AnaSource& s = fA.source(fS.src[0]);
  const SkColor col = fA.color(fS.src[0]);
  constexpr int R = AnaSource::kRows;
  if (!floating()) c->drawRect(r, fillP(ui::wellGround(0xff07080b)));
  fSg.paint(c, r, s.sgN, AnaSource::kSg, fS.col + std::to_string(col) + fS.src[0], [&](SkCanvas* to, uint64_t first, int n, float x0, float k, float H) {
    SkBitmap bm;  // a pixel per value, stretched to the picture's height
    bm.allocN32Pixels(n, R);
    const bool flat = fS.col != "rainbow" && fS.col != "tri" && fS.col != "bass";
    const Lut* L = flat ? &lut(fS.col, col) : nullptr;
    for (int q = 0; q < n; ++q) {
      const uint8_t* v = &s.sg[size_t((first + (uint64_t)q) % AnaSource::kSg) * R];
      for (int y = 0; y < R; ++y) {
        const uint8_t l = v[R - 1 - y];
        const float f = l / 255.f;
        SkColor p = L ? (*L)[l] : posColor(fS.col, 1 - (y + .5f) / R, f, col);
        *bm.getAddr32(q, y) = l < 5 ? 0 : SkPreMultiplyColor(SkColorSetA(p, (U8CPU)std::min(255.f, 60 + f * 900)));
      }
    }
    bm.setImmutable();
    SkPaint p;
    p.setBlendMode(SkBlendMode::kSrc);
    to->drawImageRect(bm.asImage(), SkRect::MakeLTRB(std::round(x0), 0, std::round(x0 + n * k), H), SkSamplingOptions(SkFilterMode::kNearest), &p);
  });
  for (float f : {100.f, 1e3f, 1e4f}) {
    const float y = std::round(r.height() - hzPos(f) * r.height());
    c->drawRect(SkRect::MakeXYWH(0, y, 5, 1), fillP(white(.14f)));
    words(c, x, f >= 1e3f ? std::to_string((int)(f / 1e3f)) + "k" : "100", 7, y + 3, white(.4f));
  }
}

void AnalyserView::stereo(SkCanvas* c, const Ctx& x, const SkRect& b, bool act) {
  const float w = b.width(), h = b.height(), cx = w / 2, cy = h / 2, r = std::max(8.f, std::min(w, h) / 2 - 12), k = r * 1.25f;
  SkPaint g = lineP(white(.16f));
  g.setAntiAlias(true);
  c->drawLine(cx - r, cy - r, cx + r, cy + r, g);
  c->drawLine(cx + r, cy - r, cx - r, cy + r, g);
  c->drawLine(cx, cy - r, cx, cy + r, g);
  c->drawLine(cx - r, cy, cx + r, cy, g);
  words(c, x, "L", cx - r - 1, cy - r + 1, white(.5f));
  words(c, x, "R", cx + r - 5, cy - r + 1, white(.5f));
  if (!act) return;
  const AnaSource& s = fA.source(fS.src[0]);
  const SkColor col = fA.color(fS.src[0]);
  SkColor cols[4];
  const float at[4] = {.3f, .5f, .72f, .95f}, fade[4] = {.8f, .5f, .3f, .17f};
  for (int q = 0; q < 4; ++q) cols[q] = levelColor(fS.col, at[q], col, s.b3);
  std::vector<SkPoint> pts[4];
  for (int age = 3; age >= 0; --age) {  // older frames fade out
    const auto& d = s.dots[(size_t)age];
    for (auto& p : pts) p.clear();
    for (size_t i = 0; i + 1 < d.v.size(); i += 2) {
      const float l = d.v[i] * d.scale / 127, rr = d.v[i + 1] * d.scale / 127, sd = (rr - l) * .7071f, m = (l + rr) * .7071f, a = std::max(std::fabs(sd), std::fabs(m));
      if (a >= 1e-4f) pts[std::min(3, (int)(a / .12f))].push_back({cx + std::clamp(sd * k, -r, r), cy - std::clamp(m * k, -r, r)});
    }
    for (int q = 0; q < 4; ++q) {
      if (pts[q].empty()) continue;
      SkPaint p = lineP(withAlpha(cols[q], fade[age]), 1.4f);
      c->drawPoints(SkCanvas::kPoints_PointMode, SkSpan<const SkPoint>(pts[q].data(), pts[q].size()), p);
    }
  }
  if (std::min(w, h) < 170) return;
  double ll = 0, rr = 0;
  const auto& d = s.dots[0];
  for (size_t i = 0; i + 1 < d.v.size(); i += 2) { ll += d.v[i] * d.v[i]; rr += d.v[i + 1] * d.v[i + 1]; }
  words(c, x, "Corr " + fmt("%+.2f", s.corr), 4, h - 16, white(.55f));
  words(c, x, "Bal " + (ll + rr > 0 ? fmt("%.1f dB", 10 * std::log10((rr + 1e-9) / (ll + 1e-9))) : std::string("\u2013")), 4, h - 5, white(.55f));
}

void AnalyserView::wave(SkCanvas* c, const Ctx& x, const SkRect& r, bool) {
  const AnaSource& s = fA.source(fS.src[0]);
  const SkColor col = fA.color(fS.src[0]);
  const float mid = r.height() / 2;
  c->drawRect(SkRect::MakeXYWH(0, std::round(mid), r.width(), 1), fillP(white(.07f)));
  fWave.paint(c, r, s.waveN, AnaSource::kWave, fS.col + std::to_string(col) + fS.src[0], [&](SkCanvas* to, uint64_t first, int n, float x0, float k, float H) {
    for (int q = 0; q < n; ++q) {
      const AnaSource::Col& v = s.wave[size_t((first + (uint64_t)q) % AnaSource::kWave)];
      const float a0 = std::round(x0 + q * k), a1 = std::round(x0 + (q + 1) * k), m = H / 2;
      SkPaint p;
      if (v.beat) { p.setColor(v.beat == 2 ? SkColorSetARGB(102, 245, 200, 76) : white(.1f)); to->drawRect(SkRect::MakeLTRB(a0, 0, a1, H), p); }
      const float up = std::clamp(v.mx, 0.f, 1.f) * m * .94f, dn = std::clamp(-v.mn, 0.f, 1.f) * m * .94f;
      if (up + dn < .4f) continue;
      const float amp = std::max(v.mx, -v.mn);
      p.setColor(amp >= .999f ? 0xffff2d55 : levelColor(fS.col, std::pow(std::min(1.f, amp), .7f), col, v.b3));
      to->drawRect(SkRect::MakeLTRB(a0, m - up, a1, m + dn + k), p);
    }
  });
  if (r.height() <= 40) return;
  const int seen = (int)std::min<uint64_t>(s.waveN, (uint64_t)std::min((int)r.width(), AnaSource::kWave));
  for (int q = 1; q <= seen; ++q) {
    const AnaSource::Col& v = s.wave[size_t((s.waveN - (uint64_t)q) % AnaSource::kWave)];
    if (v.beat == 2) words(c, x, std::to_string(v.bar), r.right() - q + 3, 10, SkColorSetARGB(204, 245, 200, 76));
  }
}

void AnalyserView::loudness(SkCanvas* c, const Ctx& x, const SkRect& r, bool act) {
  const LoudModel& L = fA.loud;
  const LoudTarget& T = L.target();
  const float w = r.width(), h = r.height(), lo = -42, hi = 0, top = 8, bot = h - 14;
  auto Y = [&](float v) { return top + (1 - std::clamp((v - lo) / (hi - lo), 0.f, 1.f)) * (bot - top); };
  const bool txt = w >= 118;
  const float bw = std::clamp(((txt ? w * .42f : w) - 24) / 3 - 3, 5.f, 13.f), bx = 22, bars = 3 * (bw + 3);
  for (int d : {0, -12, -24, -36}) {
    words(c, x, (d ? "\u2212" : "") + std::to_string(std::abs(d)), 2, Y((float)d) + 3, white(.3f));
    c->drawRect(SkRect::MakeXYWH(bx - 3, std::round(Y((float)d)), bars + 3, 1), fillP(white(.07f)));
  }
  c->drawRect(SkRect::MakeLTRB(bx - 3, Y(T.lufs + 1), bx + bars, Y(T.lufs - 1)), fillP(SkColorSetARGB(41, 62, 207, 142)));
  const std::pair<const char*, float> v[3] = {{"M", L.M}, {"S", L.S}, {"I", L.I}};
  const SkColor col = fA.color("@master");
  for (int i = 0; i < 3; ++i) {
    const float px = bx + i * (bw + 3), l = v[i].second;
    c->drawRect(SkRect::MakeLTRB(px, top, px + bw, bot), fillP(white(.06f)));
    if (l > -69 && (act || i == 2)) {
      const SkColor cc = fS.col == "track" ? col : lut(fS.col, col)[(size_t)std::lround(70 + std::clamp((l - lo) / (hi - lo), 0.f, 1.f) * 185)];
      c->drawRect(SkRect::MakeLTRB(px, Y(l), px + bw, bot), fillP(i && l > T.lufs + 1.5f ? 0xfff5c84c : cc));
    }
    words(c, x, v[i].first, px + bw / 2 - 3, h - 3, white(.45f));
  }
  c->drawRect(SkRect::MakeXYWH(bx - 3, Y(T.lufs), bars + 3, 1.5f), fillP(0xff3ecf8e));
  if (!txt) return;
  const float tx = bx + bars + 8, tp = L.tpMax > 1e-6f ? 20 * std::log10(L.tpMax) : -90;
  auto num = [](float n) { return (n < -.05f ? "\u2212" : "") + fmt("%.1f", std::fabs(n)); };
  const SkColor plain = 0xffeef1f6, hot = 0xfff5c84c;
  struct Row { const char* l; std::string v; const char* u; SkColor c; };
  const Row rows[4] = {{"Short-term", loudNumber(L.S), "LUFS", L.S > -69 && L.S > T.lufs + 2 ? hot : plain},
                       {"Integrated", loudNumber(L.I), "LUFS", L.I <= -69 ? plain : std::fabs(L.I - T.lufs) <= 1 ? 0xff6fe6ae : L.I > T.lufs + 1 ? hot : plain},
                       {"True peak", tp > -89 ? num(tp) : "\u2013", "dBTP", tp > T.dbtp ? 0xffff8a8a : plain},
                       {"Range", L.I > -69 ? num(L.lra) : "\u2013", "LU", plain}};
  const int n = h >= 112 ? 4 : h >= 84 ? 3 : 2;
  const float rh = std::min(27.f, (h - 6) / n);
  for (int i = 0; i < n; ++i) {
    const float y = 4 + i * rh;
    if (rh >= 22) {
      words(c, x, rows[i].l, tx, y + 8, white(.42f));
      words(c, x, rows[i].v, tx, y + 21, rows[i].c, 12);
      words(c, x, rows[i].u, tx + textW(x, rows[i].v, 12, true) + 5, y + 21, white(.35f));
    } else {
      words(c, x, rows[i].l, tx, y + rh / 2 + 3, white(.42f));
      words(c, x, rows[i].v, tx + 60, y + rh / 2 + 3, rows[i].c, 11);
    }
  }
  const float gx = tx + 118;  // wide and tall: the last 30 seconds
  if (w - gx >= 70 && h >= 100) drawLoudHistory(c, x, L, SkRect::MakeLTRB(gx, 6, w - 4, h - 14), 30, T.lufs - 24, T.lufs + 9, true);
}

void AnalyserView::corr(SkCanvas* c, const Ctx& x, const SkRect& r, bool act) {
  const AnaSource& s = fA.source(fS.src[0]);
  const float w = r.width(), h = r.height(), v = s.corr;
  const bool on = act && s.hasCorr, flat = w >= h;
  const SkColor sc = fA.color(fS.src[0]), col = v < 0 ? 0xffff5f6b : fS.col == "track" ? sc : lut(fS.col, sc)[(size_t)std::lround(110 + std::clamp(v, 0.f, 1.f) * 145)];
  const float len0 = flat ? 14 : 18, len1 = flat ? w - 14 : h - 22, th = std::clamp((flat ? h : w) - 22, 4.f, 10.f), mid = std::round((flat ? h : w) / 2) - (flat ? 3 : 0);
  auto at = [&](float q) { const float u = (std::clamp(q, -1.f, 1.f) + 1) / 2; return flat ? len0 + u * (len1 - len0) : len1 - u * (len1 - len0); };
  auto bar = [&](float a, float b, float t, SkColor cc) {
    if (a > b) std::swap(a, b);
    c->drawRect(flat ? SkRect::MakeLTRB(a, mid - t / 2, b, mid + t / 2) : SkRect::MakeLTRB(mid - t / 2, a, mid + t / 2, b), fillP(cc));
  };
  bar(at(-1), at(0), th, SkColorSetARGB(41, 255, 95, 107));
  bar(at(0), at(1), th, white(.07f));
  if (on) {
    bar(at(0), at(v), th, col);
    bar(at(v) - 1, at(v) + 1, th + 4, SK_ColorWHITE);
    bar(at(s.corrLo), at(s.corrLo) + 1, th, white(.5f));
  }
  const std::string num = fmt("%+.2f", v);
  if (flat) {
    words(c, x, "-1", len0 - 8, h - 3, white(.4f));
    words(c, x, "0", at(0) - 3, h - 3, white(.4f));
    words(c, x, "+1", len1 - 8, h - 3, white(.4f));
    if (on && w > 150) words(c, x, num, at(.5f) - 12, h - 3, col);
  } else {
    const float tx = mid + th / 2 + 4;
    words(c, x, "+1", tx, len0 + 6, white(.4f));
    words(c, x, "0", tx, at(0) + 3, white(.4f));
    words(c, x, "-1", tx, len1, white(.4f));
    if (on) words(c, x, num, std::max(1.f, mid - 14), h - 5, col);
  }
}

}  // namespace fn::ui
