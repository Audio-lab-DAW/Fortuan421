// Fortuan Native: the Grid's patch you can touch, see grid_view.h.
#include "devices/grid_view.h"
#include "core/ui/materials.h"

#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>

#include "arrange/frame_bars.h"
#include "devices/inst_pics_kit.h"
#include "devices/note_lengths.h"
#include "devices/pass_mix.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::dev {
using namespace grid;
using fm::Value;
using pic::fill;
using pic::fmt;
using pic::stroke;
using pic::white;
using ui::flatPage;
using ui::withAlpha;

namespace {
void put(ui::View* v, float left, float top, float right, float bottom) {  // from the edges of its parent, < 0 = free
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  if (left >= 0) YGNodeStyleSetPosition(v->node(), YGEdgeLeft, left);
  if (top >= 0) YGNodeStyleSetPosition(v->node(), YGEdgeTop, top);
  if (right >= 0) YGNodeStyleSetPosition(v->node(), YGEdgeRight, right);
  if (bottom >= 0) YGNodeStyleSetPosition(v->node(), YGEdgeBottom, bottom);
}

void say(SkCanvas* c, const std::string& s, float x, float y, const SkFont& f, SkColor col, int align = 0) {
  const float w = align ? utf8::width(f, s) : 0;
  utf8::draw(c, s, x - (align == 1 ? w / 2 : align == 2 ? w : 0), y, f, fill(col));
}
SkRRect round(const SkRect& r, float a) { return ui::cornered(r, a); }

const ui::Icon kAdd{24, {{"M12 4v16M4 12h16", 2.6f}}};
const ui::Icon kBig{24, {{"M4 9V4h5M20 9V4h-5M4 15v5h5M20 15v5h-5", 2}}};
const ui::Icon kIn{24, {{"M16.5 10.5a6 6 0 1 1-12 0a6 6 0 1 1 12 0M15 15l5 5M8 10.5h5M10.5 8v5", 2}}};
const ui::Icon kOut{24, {{"M16.5 10.5a6 6 0 1 1-12 0a6 6 0 1 1 12 0M15 15l5 5M8 10.5h5", 2}}};
const ui::Icon kFit{24, {{"M4 4h6v6H4zM14 14h6v6h-6zM14 4h6v6h-6zM4 14h6v6H4z", 2}}};

// a flat button with an icon and, under it, a word
class IconWord : public ui::Button {
 public:
  IconWord(const ui::Icon& icon, std::string word, std::string t, std::function<void()> click) : Button("", std::move(click)), fIcon(icon), fWord(std::move(word)) {
    tip = std::move(t);
    glows = false;
    label()->setHidden(true);
    padding(0);
    width(fWord.empty() ? 22 : 38).height(fWord.empty() ? 20 : 32);
  }
  SkColor tint = 0;
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    ui::Face f;
    f.on = on() || tint;
    f.lamp = tint != 0;
    f.onColor = tint;
    f.hot = hovered();
    f.down = fPressed;
    ui::Lit lit(this, c, x);
    if (on() && !tint) lit.lamp(bounds(), x.th.onTop);  // the tinted one (Add) is always green: an action, not a state
    lit.ready();
    if (tint) { ui::flatFace(c, x.th, bounds(), f); lit.edge(bounds(), x.th.radius + 1, true); }
    else lit.button(bounds(), f);
    const SkColor ink = tint ? flatPage(0xff07130c) : x.th.ink;
    const float s = fWord.empty() ? 12 : 13;
    ui::drawIcon(c, fIcon, SkRect::MakeXYWH(bounds().centerX() - s / 2, fWord.empty() ? bounds().centerY() - s / 2 : 4, s, s), ink);
    if (!fWord.empty()) say(c, fWord, bounds().centerX(), bounds().height() - 5, x.text.inter(600, 9), ink, 1);
  }
  std::string describe() const override { return fWord.empty() ? tip : fWord; }

 private:
  const ui::Icon& fIcon;
  std::string fWord;
};

// one row of the "+ Module" list
class KindRow : public ui::Button {
 public:
  KindRow(const Kind& k, std::function<void()> click) : Button("", std::move(click)), fKind(k), fIcon{24, {{k.icon, 2}}} {
    glows = false;
    label()->setHidden(true);
    padding(0);
    width(126).height(22);
  }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    if (hovered() || focused()) c->drawRRect(round(bounds(), 5), fill(withAlpha(x.th.ink, 0.1f)));
    ui::drawIcon(c, fIcon, SkRect::MakeXYWH(6, 4, 14, 14), cats()[fKind.cat].color);
    say(c, fKind.name, 27, 15, x.text.inter(400, 12), x.th.ink);
  }
  std::string describe() const override { return "add " + fKind.name; }

 private:
  const Kind& fKind;
  ui::Icon fIcon;
};

// a small card over the app that closes with a click outside or Esc
class Card : public ui::View {
 public:
  explicit Card(std::string name) : fName(std::move(name)) { padding(10); coversMeters = true; movable = false; }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    c->drawRRect(round(bounds(), 10), fill(x.th.panel2));
    c->drawRRect(round(bounds().makeInset(.5f, .5f), 10), stroke(withAlpha(x.th.ink, 0.16f), 1));
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  bool canFocus() const override { return true; }
  bool pointer(const PointerEvent& e, SkPoint) override { return e.kind == PointerEvent::Down; }
  std::string describe() const override { return fName; }

 private:
  std::string fName;
};

// the help card's pictures: what the hand does
class HelpPic : public ui::View {
 public:
  explicit HelpPic(int i) : fI(i) { width(120).height(50); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const SkColor box = 0xff6b7388, green = 0xff3ecf8e, violet = 0xffb583ff, blue = 0xff4cc9f0, yellow = 0xfff5c84c, red = 0xffff6b6b, w = x.th.ink;
    auto path = [&](const char* d, SkColor col, float s) { const ui::Icon ic{50, {{d, s}}}; ui::drawIcon(c, ic, SkRect::MakeWH(50, 50), col); };
    auto rect = [&](float l, float t, float ww, float h, SkColor col, bool dash = false) { c->drawRRect(round(SkRect::MakeXYWH(l, t, ww, h), 5), stroke(col, 1.6f, dash)); };
    switch (fI) {
      case 0:
        rect(4, 12, 32, 26, box);
        rect(84, 12, 32, 26, box);
        path("M40 25H80", green, 2.2f);
        c->drawCircle(36, 25, 4.5f, fill(green));
        c->drawCircle(84, 25, 4.5f, fill(w));
        break;
      case 1:
        path("M30 25C50 25 56 14 76 14", green, 2.2f);
        path("M80 33l14-6", red, 2);
        c->drawCircle(26, 25, 4.5f, fill(green));
        c->drawCircle(96, 25, 4.5f, fill(w));
        break;
      case 2:
        rect(14, 14, 34, 24, box, true);
        rect(66, 10, 34, 24, violet);
        path("M50 26h10m0 0l-4-4m4 4l-4 4", violet, 1.8f);
        break;
      case 3:
        c->drawCircle(30, 25, 14, stroke(flatPage(0xff4a4f5e), 3));
        path("M19 38A14 14 0 0 1 20 13", blue, 3);
        path("M30 25L21 15", w, 2.4f);
        path("M72 12v26m0 0l-5-5m5 5l5-5", blue, 1.8f);
        rect(92, 18, 22, 14, box);
        path("M96 25h14", yellow, 2);
        break;
      case 4:
        rect(8, 8, 60, 34, box);
        path("M26 25h24m0 0l-5-5m5 5l-5 5", green, 1.8f);
        c->drawCircle(92, 22, 9, stroke(w, 1.8f));
        path("M99 29l8 8M88 22h8M92 18v8", w, 1.8f);
        break;
      case 5:
        rect(10, 10, 34, 30, green, true);
        path("M27 19v12M21 25h12", green, 2.4f);
        rect(66, 10, 46, 30, box);
        path("M76 20h26M76 25h18M76 30h22", flatPage(0xff9aa0ae), 1.6f);
        break;
      default:
        path("M20 36h6V12", yellow, 2.2f);
        c->drawCircle(19, 36, 4, fill(yellow));
        path("M52 18c6 4 6 12 0 16M60 12c10 6 10 20 0 26", yellow, 1.8f);
    }
  }

 private:
  int fI;
};

// a sound's wave as the small screens show it, u = 0..1 over two rounds
float waveAt(const std::string& t, float u) {
  const float ph = u * 2 - std::floor(u * 2);
  if (t == "sine") return std::sin(ph * 2 * 3.14159265f);
  if (t == "triangle") return 1 - 4 * std::fabs(ph - .5f);
  if (t == "square") return ph < .5f ? 1.f : -1.f;
  return 1 - 2 * ph;
}

// a module's small screen: its wave, curve or envelope
bool runs(const std::string& t) {  // its little screen moves while a note sounds
  for (const char* q : {"osc", "sub", "wt", "pulse", "super", "noise", "lfo", "sh"}) if (t == q) return true;
  return false;
}
bool lights(const std::string& t, const Kind& k) { return t == "note" || t == "out" || k.cat == 1 || k.cat == 4; }  // oscillators, modulators

// tm: seconds the patch has been sounding, the waves run with it
void screen(SkCanvas* c, const Mod& m, const Kind& k, const SkRect& r, SkColor col, float tm = 0) {
  const float run = tm * .125f;
  auto P = [&](const char* q) { const Knob* n = k.knob(q); return n ? (float)m.num(*n) : 0.f; };
  auto W = [&](const char* q) { const Knob* n = k.knob(q); return n ? m.word(*n) : std::string(); };
  c->save();
  c->clipRect(r, true);
  c->drawRect(r, fill(flatPage(0xff08090b)));
  c->drawRect(r.makeInset(.5f, .5f), stroke(white(.06f), 1));
  for (int q = 1; q < 4; ++q) c->drawLine(r.left() + r.width() * q / 4, r.top(), r.left() + r.width() * q / 4, r.bottom(), stroke(white(.045f), 1));
  c->drawLine(r.left(), r.centerY(), r.right(), r.centerY(), stroke(white(.045f), 1));
  const float w = r.width(), h = r.height();
  const std::string& t = m.type;
  auto plot = [&](const std::function<float(float)>& f, float a = .9f) {
    SkPathBuilder b;
    for (float i = 0; i <= w; i += 1.5f) {
      const float y = r.centerY() - f(i / w) * h * .42f;
      if (i > 0) b.lineTo(r.left() + i, y); else b.moveTo(r.left(), y);
    }
    c->drawPath(b.detach(), stroke(withAlpha(col, a), 1.3f));
  };
  auto curve = [&](std::vector<std::pair<float, float>> dots, const std::vector<std::pair<float, float>>& line, float total, float d0, float d1) {
    auto X = [&](float s) { return r.left() + 4 + s / total * (w - 8); };
    auto Y = [&](float v) { return r.bottom() - 3 - v * (h - 8); };
    SkPathBuilder b;
    for (size_t i = 0; i < line.size(); ++i) i ? b.lineTo(X(line[i].first), Y(line[i].second)) : b.moveTo(X(line[i].first), Y(line[i].second));
    c->drawPath(b.detach(), stroke(col, 1.3f));
    if (d1 > d0) c->drawLine(X(d0), Y(P("s")), X(d1), Y(P("s")), stroke(flatPage(0xff08090b), 1.6f, true));  // the held part is dashed
    for (auto& q : dots) c->drawCircle(X(q.first), Y(q.second), 2.6f, fill(col));
  };
  if (t == "osc") { const auto v = W("wave"); plot([&](float u) { return waveAt(v, u + run); }); }
  else if (t == "sub") { const auto v = W("wave"); plot([&](float u) { return waveAt(v, u * .5f + run); }); }
  else if (t == "lfo") { const auto v = W("wave"); const float n = std::min(4.f, P("rate") / 2); plot([&](float u) { return waveAt(v, u * n + run + tm * P("rate") * .1f); }); }
  else if (t == "wt") { const float q = P("morph"); plot([&](float u) { return (1 - q) * waveAt("sine", u + run) + q * waveAt("saw", u + run); }); }
  else if (t == "pulse") { const float q = P("width") / 100; plot([&](float u) { return std::fmod((u + run) * 2, 1.f) < q ? 1.f : -1.f; }); }
  else if (t == "super") { for (int i = 0; i < 3; ++i) plot([&](float u) { return waveAt("saw", u * (1 + (i - 1) * P("det") / 1200 * 8) + run); }, .4f + i * .2f); }
  else if (t == "noise") {
    SkPaint p = fill(withAlpha(col, .8f));
    for (float i = 0; i < w; i += .6f) {
      const float q = std::sin(i * 12.9898f + std::floor(tm * 20) * 7.82f) * 43758.5f;
      c->drawRect(SkRect::MakeXYWH(r.left() + i, r.centerY() + (std::fmod(q, 1.f)) * .5f * h * .9f, .9f, .9f), p);
    }
  } else if (k.cat == kSounds) {
    const std::vector<float> v = soundWave(t, P("x") / 100, P("y") / 100);  // two and a half turns of what it really makes
    const float turn = v.size() / 2.5f, at = run - std::floor(run);
    plot([&](float u) { return v[std::min(v.size() - 1, (size_t)((u * 1.4f + at) * turn))]; });
  } else if (t == "filt" || t == "ladder") {
    const float cu = std::log(P("cut") / 40) / std::log(400.f), q = P("res") / (t == "ladder" ? 14 : 20);
    const std::string ty = t == "ladder" ? "lowpass" : W("type");
    const float steep = t == "ladder" ? 8 : 4;
    plot([&](float u) {
      const float d = u - cu, bump = q * std::exp(-d * d * 200);
      if (ty == "highpass") return d < 0 ? d * 4 + .4f : .4f + bump * 1.5f;
      if (ty == "bandpass") return .5f - std::fabs(d) * 4 + bump;
      if (ty == "notch") return .4f - 1.2f * std::exp(-d * d * 300);
      if (ty == "peaking") return bump * 2;
      return d < 0 ? .4f + bump * 1.5f : .4f - d * steep;
    });
  } else if (t == "morph") {  // the shape its one dial stands at
    const float cu = std::log(P("cut") / 40) / std::log(400.f), q = .7071f * std::exp(P("res") / 100 * 2.4f);
    const PassMix x = passMix(P("ty") / 100);
    plot([&](float u) { return std::clamp((20 * std::log10(std::max(1e-3f, x.gain(std::exp((u - cu) * std::log(400.f)), q))) + 14) / 26, -1.f, 1.f); });
  } else if (t == "comb") {
    plot([&](float u) { return std::cos(u * 6.2831853f * 6 * P("ratio")) * P("fb") / 100 * .9f; });
  } else if (t == "fmt") {
    static const float V[5][3] = {{800, 1150, 2900}, {400, 1600, 2700}, {350, 2300, 3000}, {450, 800, 2830}, {325, 700, 2530}};
    const std::string v = W("vowel");
    const size_t i = std::string("aeiou").find(v.empty() ? 'a' : v[0]);
    for (float f : V[i == std::string::npos ? 0 : i]) c->drawRect(SkRect::MakeXYWH(r.left() + std::log(f / 200) / std::log(20.f) * w - 1, r.top() + 2, 2, h - 4), fill(col));
  } else if (t == "fold" || t == "drive" || t == "crush") {
    const float a = t == "fold" ? 1 + P("amt") / 100 * 6 : 1 + P("drive") / 100 * 20, st = std::pow(2.f, P("bits"));
    plot([&](float u) {
      const float x = u * 2 - 1;
      return t == "fold" ? std::sin(x * a * 1.5707963f) : t == "drive" ? std::tanh(x * a) / std::tanh(a) : std::round(x * st) / st;
    });
  } else if (t == "ring") {
    plot([&](float u) { return std::sin(u * 18.849556f) * std::sin(u * 18.849556f * P("ratio")); });
  } else if (t == "adsr") {
    const float A = P("a"), D = P("d"), S = P("s"), R = P("r"), up = A + D, off = up + .6f;
    std::vector<std::pair<float, float>> l = {{0, 0}, {A, 1}};
    for (int i = 1; i <= 10; ++i) l.push_back({A + D * i / 10, S + (1 - S) * std::exp(-i / 10.f * 4)});
    l.push_back({up, S});
    l.push_back({off, S});
    for (int i = 1; i <= 10; ++i) l.push_back({off + R * i / 10, S * std::exp(-i / 10.f * 4)});
    curve({{0, 0}, {A, 1}, {up, S}, {off, S}, {off + R, 0}}, l, off + R, up, off);
  } else if (t == "ad") {
    const float A = P("a"), D = P("d");
    std::vector<std::pair<float, float>> l = {{0, 0}, {A, 1}};
    for (int i = 1; i <= 20; ++i) l.push_back({A + D * i / 20, std::exp(-i / 20.f * 4)});
    curve({{0, 0}, {A, 1}, {A + D * .3f, std::exp(-1.2f)}, {A + D, 0}}, l, A + D, 0, 0);
  } else if (t == "sh") {
    for (int i = 0; i < 8; ++i) c->drawRect(SkRect::MakeXYWH(r.left() + i * w / 8 + 1, r.centerY() - std::fmod(std::sin((i + std::floor(tm * P("rate") * .3f)) * 91.7f) * 43758.5f, 1.f) * h * .4f, w / 8 - 2, 2), fill(col));
  } else if (t == "delay" || t == "verb" || t == "chorus") {
    const int n = t == "verb" ? 14 : 6;
    for (int i = 0; i < n; ++i) {
      const float a = std::pow(t == "delay" ? P("fb") / 100 : .8f, (float)i);
      c->drawRect(SkRect::MakeXYWH(r.left() + i * w / n + 2, r.bottom() - 2 - a * (h - 4), std::max(1.f, w / n - 4), a * (h - 4)), fill(withAlpha(col, (.3f + .7f * a) * .7f)));
    }
  } else {  // Amp, Mixer, Attenuvert, Slew, Velocity, Keytrack: a level
    const float v = t == "atten" || t == "key" ? P("amt") : .7f, x = r.centerX() + v * w * .45f;
    c->drawRect(SkRect::MakeLTRB(std::min(r.centerX(), x), r.centerY(), std::max(r.centerX(), x), r.centerY() + 3), fill(col));
    c->drawRect(SkRect::MakeXYWH(r.centerX() - 1, r.top() + 2, 2, h - 4), fill(col));
  }
  c->restore();
}

SkColor socketColor(const std::string& n) {
  return n == "gate" ? 0xfff5d33c : n == "fm" ? 0xffff9a3c : n == "cut" || n == "morph" || n == "cv" || n == "1st" || n == "2nd" ? 0xffb583ff : flatPage(0xffd6d8e0);
}
std::string shortWord(const std::string& w) {
  static const std::map<std::string, std::string> m = {{"lowpass", "LP"}, {"highpass", "HP"}, {"bandpass", "BP"}, {"notch", "Nt"}, {"peaking", "Pk"}};
  auto it = m.find(w);
  return it == m.end() ? w : it->second;
}
const char* kHelp = "How the Grid works";
}  // namespace

// ------------------------------------------------------------------------------------------------- GridView
GridView::GridView(GridHost host, bool big, GridLook look) : fHost(std::move(host)), fBig(big), fLook(look), fFit(look.z <= 0) {
  screen = true;
  clips = true;
  if (big) return;
  auto below = [this](ui::View* v) { const SkRect r = v->winRect(); return SkPoint{r.left(), r.bottom() + 2}; };
  auto* add = this->add<IconWord>(kAdd, "Add", "Add module: 42 modules, grouped by colour. You can also right-click empty space.", nullptr);
  add->tint = 0xff3ecf8e;
  add->onClick = [this, add, below] { addMenu(below(add), false, {0, 0}); };
  put(add, -1, 8, 74, -1);
  auto* ed = this->add<IconWord>(kBig, "Editor", "Big editor: opens the Grid in its own large window. While it is open this view is a map of the patch. Click again to close it.",
                                 [this] { if (fHost.bigEditor) fHost.bigEditor(); });
  fEditor = ed;
  put(ed, -1, 8, 32, -1);
  put(this->add<IconWord>(kFit, "Fit", "Fit to view: zooms so every module is visible.", [this] { fit(); }), -1, 43, 32, -1);
  put(this->add<IconWord>(kIn, "", "Zoom in", [this] { zoomStep(1); }), -1, -1, 32, 30);
  put(this->add<IconWord>(kOut, "", "Zoom out", [this] { zoomStep(-1); }), -1, -1, 32, 8);
  auto* q = this->add<ui::Button>("?");
  q->tip = "How the Grid works";
  q->onClick = [this, q] { help({q->winRect().left(), q->winRect().top()}); };
  put(q, 8, -1, -1, 8);
}

const Patch& GridView::patch() const {
  const Value g = fHost.patch ? fHost.patch() : Value();
  if (!g.sameNode(fRead)) {
    const std::string was = fPatch.mods.empty() ? "" : fPatch.mods[0].id;
    fRead = g;
    const_cast<GridView*>(this)->fStill.stale = true;
    fPatch = Patch::read(g);
    if (!was.empty() && fPatch.find(was) < 0) const_cast<GridView*>(this)->fFit = true;  // another patch: a preset
  }
  return fPatch;
}

void GridView::edit(const Patch& p, const std::string& key) {
  fPatch = p;
  fRead = p.write();
  if (fHost.edit) fHost.edit(fRead, key);
  invalidate();
}

void GridView::looked() {
  invalidate();
  if (onLook) onLook();
}

void GridView::fit() {
  place();
  if (!fFit) looked();
}

void GridView::place() {
  const SkRect b = patch().bounds();
  const float W = bounds().width(), H = bounds().height();
  if (W < 10 || H < 10) { fFit = true; return; }
  fFit = false;
  const float m = fBig ? 60 : 20, top = fBig ? 0 : 6;  // room around the modules
  fLook.z = std::clamp(std::min((W - (fBig ? 0 : 150)) / (b.width() + m), (H - top) / (b.height() + (fBig ? 60 : 12))), fBig ? .4f : .35f, fBig ? 2.2f : 1.6f);
  // the small view keeps clear of its buttons at the right
  const float w = W - (fBig ? 0 : 110);
  fLook.x = b.centerX() - w / 2 / fLook.z;
  fLook.y = b.centerY() - (H + top) / 2 / fLook.z;
}

void GridView::zoom(float by, SkPoint at) {
  const SkPoint w = toWorld(at);
  fLook.z = std::clamp(fLook.z * by, fBig ? .3f : .35f, fBig ? 3.f : 2.2f);
  fLook.x = w.x() - at.x() / fLook.z;
  fLook.y = w.y() - at.y() / fLook.z;
  looked();
}

void GridView::bigChanged() {
  const bool on = fHost.bigOpen && fHost.bigOpen();
  if (fEditor && fEditor->on() != on) {
    fEditor->setOn(on);
    if (on) { fKept = fLook; fit(); }  // a map of the whole patch
    else if (fKept.z > 0) fLook = fKept;
  }
  invalidate();
}

GridView::Hit GridView::at(SkPoint w) const {
  const Patch& p = patch();
  for (int i = (int)p.mods.size() - 1; i >= 0; --i) {
    const Kind* k = kind(p.mods[i].type);
    if (!k) continue;
    const Layout L = layout(p.mods[i], *k);
    if (!L.box.makeOutset(8, 8).contains(w.x(), w.y())) continue;
    Hit h;
    h.mod = i;
    for (size_t q = 0; q < L.outs.size(); ++q) if (SkPoint::Distance(L.outs[q], w) < 8) { h.out = (int)q; return h; }
    for (size_t q = 0; q < L.ins.size(); ++q) if (SkPoint::Distance(L.ins[q], w) < 8) { h.in = (int)q; return h; }
    for (size_t q = 0; q < L.ctls.size(); ++q) if (L.ctls[q].hit.contains(w.x(), w.y())) { h.ctl = (int)q; return h; }
    if (L.box.contains(w.x(), w.y())) return h;
  }
  return {};
}

void GridView::hearNote() {
  if (!fHost.hear) return;
  fHost.hear(60, true);
  fHost.hear(60, false);
}

Cursor GridView::cursorAt(SkPoint p, uint32_t) const {
  if (fDrag == Pan || fDrag == Move) return Cursor::Grabbing;
  if (fDrag == Turn) return Cursor::SizeV;
  if (fDrag == Cable) return Cursor::Cross;
  if (fLook.z <= 0) return Cursor::None;
  const Hit h = at(toWorld(p));
  if (h.in >= 0 || h.out >= 0) return Cursor::Cross;
  if (h.ctl >= 0) {
    const Mod& m = patch().mods[h.mod];
    return layout(m, *kind(m.type)).ctls[h.ctl].what == Ctl::Opt ? Cursor::Point : Cursor::SizeV;
  }
  return h.mod >= 0 ? Cursor::Grab : Cursor::None;
}

void GridView::hoverChanged() {
  if (hovered() || fDrag != None || (fHot.ctl < 0 && !plugAt(fHot))) return;  // a mouse that only passes draws nothing
  fHot = {};
  invalidate();
}

bool GridView::pointer(const PointerEvent& e, SkPoint p) {
  if (fLook.z <= 0) return false;
  const SkPoint w = toWorld(p);
  const SkRect here = winRect();
  if (e.kind == PointerEvent::Down) {
    const Hit h = at(w);
    if (e.button == 1) {
      const SkPoint win{here.left() + p.x(), here.top() + p.y()};
      if (h.mod >= 0) moduleMenu(h.mod, win, h.ctl);
      else addMenu(win, true, {std::max(0.f, std::floor(w.x() / kCell)), std::max(0.f, std::floor(w.y() / kCell))});
      return true;
    }
    if (e.button != 0) return false;
    Patch q = patch();
    fFrom = p;
    fTo = w;
    fMoved = false;
    fHeld = h;
    fHeldId = h.mod >= 0 ? q.mods[h.mod].id : "";
    if (h.out >= 0) { fDrag = Cable; invalidate(); return true; }
    if (h.in >= 0) {  // pull the cable off
      for (size_t i = 0; i < q.cables.size(); ++i) {
        const grid::Cable cb = q.cables[i];
        if (cb.b != fHeldId || cb.bi != h.in) continue;
        q.cables.erase(q.cables.begin() + i);
        fHeldId = cb.a;
        fHeld = {q.find(cb.a), -1, -1, cb.ao};
        if (fHeld.mod >= 0) fDrag = Cable;
        edit(q, "g");
        break;
      }
      return true;
    }
    fSel = fHeldId;
    if (h.ctl >= 0) {
      const Mod& m = q.mods[h.mod];
      const Ctl c = layout(m, *kind(m.type)).ctls[h.ctl];
      const std::string name = c.k->p.k;
      if (c.what == Ctl::Opt) {
        if (m.word(*c.k) != c.word) { q.set(h.mod, name, Value::str(c.word)); edit(q, "g"); }
        invalidate();
        return true;
      }
      if (e.clicks == 2) { q.set(h.mod, name, Value::num(c.k->p.def)); edit(q, "gk:" + std::to_string(h.mod) + ":" + name); return true; }
      fDrag = Turn;
      fNorm = c.k->p.toNorm(m.num(*c.k));
      invalidate();
      return true;
    }
    if (h.mod >= 0) {
      fDrag = Move;
      fGrab = {w.x() - (float)q.mods[h.mod].x * kCell, w.y() - (float)q.mods[h.mod].y * kCell};
    } else {
      fDrag = Pan;
      fGrab = {fLook.x, fLook.y};
    }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fDrag == None) {
      const Hit h = at(w);
      if (h.mod != fHot.mod || h.ctl != fHot.ctl || h.in != fHot.in || h.out != fHot.out) {
        const bool lit = h.ctl >= 0 || fHot.ctl >= 0 || plugAt(h) || plugAt(fHot);
        fHot = h;
        if (lit) invalidate();
      }
      return false;
    }
    if (fDrag == Pan) {
      if (std::fabs(p.x() - fFrom.x()) + std::fabs(p.y() - fFrom.y()) > 3) fMoved = true;
      if (!fMoved) return true;
      fLook.x = fGrab.x() - (p.x() - fFrom.x()) / fLook.z;
      fLook.y = fGrab.y() - (p.y() - fFrom.y()) / fLook.z;
      looked();
      return true;
    }
    if (fDrag == Cable) { fTo = w; invalidate(); return true; }
    Patch q = patch();
    const int i = q.find(fHeldId);
    if (i < 0) { fDrag = None; return true; }  // it was undone meanwhile
    if (fDrag == Turn) {
      const Kind* k = kind(q.mods[i].type);
      const Ctl c = layout(q.mods[i], *k).ctls[fHeld.ctl];
      fNorm = std::clamp(fNorm + (fFrom.y() - p.y()) / ((e.mods & kShift) ? 600.0 : 150.0), 0.0, 1.0);
      fFrom = p;
      const double v = c.k->p.fromNorm(fNorm);
      if (v == q.mods[i].num(*c.k)) return true;
      q.set(i, c.k->p.k, Value::num(v));
      edit(q, "gk:" + std::to_string(i) + ":" + c.k->p.k);
      return true;
    }
    // near the edge the patch moves along
    const float E = 24, W = bounds().width(), H = bounds().height();
    const float px = p.x() < E ? p.x() - E : p.x() > W - E ? p.x() - (W - E) : 0, py = p.y() < E ? p.y() - E : p.y() > H - E ? p.y() - (H - E) : 0;
    const double sn = (e.mods & kAlt) ? .02 : .5;
    const double nx = std::round((w.x() - fGrab.x()) / kCell / sn) * sn, ny = std::round((w.y() - fGrab.y()) / kCell / sn) * sn;
    if (px != 0 || py != 0) {
      fLook.x += px * .4f / fLook.z;
      fLook.y += py * .4f / fLook.z;
      looked();
    }
    if (nx != q.mods[i].x || ny != q.mods[i].y) {
      q.mods[i].x = nx;
      q.mods[i].y = ny;
      edit(q, "gpos");
    }
    return true;
  }
  if (e.kind != PointerEvent::Up || fDrag == None) return false;
  const auto was = fDrag;
  fDrag = None;
  if (was == Cable) {
    Patch q = patch();
    for (auto& m : q.mods) {
      const Kind* k = kind(m.type);
      if (!k || m.id == fHeldId || q.find(fHeldId) < 0) continue;
      const Layout L = layout(m, *k);
      for (size_t i = 0; i < L.ins.size(); ++i)
        if (SkPoint::Distance(L.ins[i], w) < 10) {
          q.plug(fHeldId, fHeld.out, std::string(m.id), (int)i);
          edit(q, "g");
          hearNote();
          return true;
        }
    }
  }
  if (was == Pan && !fMoved) hearNote();
  invalidate();
  return true;
}

bool GridView::scroll(const ScrollEvent& e, SkPoint p) {
  if (fLook.z <= 0) return false;
  const float unit = e.precise ? 1 : 40;
  if (e.pinch || (e.mods & kPrimary)) {
    zoom(e.pinch ? (float)e.pinchZoom() : std::exp(std::clamp(e.dy * unit * .005f, -.5f, .5f)), p);
    return true;
  }
  float dx = e.dx * unit, dy = e.dy * unit;
  if (e.mods & kShift) { if (dx == 0) dx = dy; dy = 0; }
  fLook.x -= dx / fLook.z;
  fLook.y -= dy / fLook.z;
  if (!fBig) {
    const SkRect b = patch().bounds();
    fLook.x = std::clamp(fLook.x, b.left() - 2000, b.right() + 600);
    fLook.y = std::clamp(fLook.y, b.top() - 1500, b.bottom() + 400);
  }
  looked();
  return true;
}

void GridView::moduleMenu(int m, SkPoint win, int ctl) {
  const Patch& p = patch();
  const std::string id = p.mods[m].id;
  fSel = id;
  invalidate();
  std::vector<ui::MenuItem> items;
  ui::MenuItem head{kind(p.mods[m].type)->name, {}};
  head.head = true;
  items.push_back(head);
  const std::vector<Ctl> ctls = layout(p.mods[m], *kind(p.mods[m].type)).ctls;
  if (ctl >= 0 && ctl < (int)ctls.size() && ctls[ctl].what != Ctl::Opt) {  // on a time or a rate: the number of a note length, once
    const ParamDef q = ctls[ctl].k->p;
    ui::MenuItem note = noteMenu(q, 0, [this, id, q](double beats) {
      Patch g = patch();
      const int i = g.find(id);
      if (i < 0) return;
      g.set(i, q.k, Value::num(noteValue(q, beats, picTempo())));
      edit(g, "gk:" + std::to_string(i) + ":" + q.k);
    }, nullptr);
    if (!note.label.empty()) items.push_back(std::move(note));
  }
  items.push_back({"Duplicate", [this, id] {
    Patch q = patch();
    const int i = q.find(id);
    if (i < 0) return;
    const int n = q.copy(i);
    if (n >= 0) fSel = q.mods[n].id;
    edit(q, "g");
  }});
  ui::MenuItem del{"Delete module", [this, id] {
    Patch q = patch();
    const int i = q.find(id);
    if (i < 0) return;
    q.remove(i);
    edit(q, "g");
  }};
  del.danger = true;
  items.push_back(del);
  openMenu(*window(), items, win);
}

void GridView::addMenu(SkPoint win, bool here, SkPoint cell) {
  ui::Window* W = window();
  if (!W) return;
  if (!here) {
    const SkRect b = patch().bounds();
    cell = {std::round(b.left() / kCell), std::round(b.top() / kCell)};
  }
  auto card = std::make_unique<Card>("add module");
  Card* box = card.get();
  box->row().gap(6).alignItems(0);
  ui::View* col = nullptr;
  int rows = 99;
  for (size_t ci = 0; ci < cats().size(); ++ci) {
    int n = 1;
    for (auto& k : kinds()) if (k.cat == (int)ci) ++n;
    if (rows + n > 12) { col = box->add<ui::View>(); col->gap(1); rows = 0; }  // the next column
    rows += n;
    auto* h = col->add<ui::Label>(cats()[ci].name, 1, ui::Label::Mut, 600);
    h->margin(4);
    for (auto& k : kinds())
      if (k.cat == (int)ci)
        col->add<KindRow>(k, [this, W, box, cell, type = k.type] {
          W->closeLayer(box);
          if (!ui::View::alive(this)) return;
          Patch q = patch();
          const int i = q.add(type, cell.x(), cell.y());
          if (i >= 0) fSel = q.mods[i].id;
          edit(q, "g");
        });
  }
  W->closeLayersAbove(nullptr);
  W->openLayer(std::move(card), win, false, true)->focus();
}

void GridView::help(SkPoint win) {
  static const char* T[7][2] = {
      {"Patch", "Drag from a coloured output dot to an input dot."},
      {"Unplug", "Pull a cable off an input to remove it."},
      {"Move", "Drag a module by its body. Hold Alt to place freely."},
      {"Values", "Drag a knob up or down (Shift = fine, double-click = reset). Click a word to choose it."},
      {"Navigate", "Drag empty space or scroll to move around. " 
#if defined(__APPLE__)
                   "\xE2\x8C\x98-scroll or pinch to zoom."},
#else
                   "Ctrl-scroll or pinch to zoom."},
#endif
      {"Add / remove", "Right-click empty space to add a module, a module to duplicate or delete it."},
      {"Test note", "Click empty space to hear a test note."}};
  ui::Window* W = window();
  if (!W) return;
  auto card = std::make_unique<Card>("grid help");
  card->gap(8);
  card->add<ui::Label>(kHelp, 2, ui::Label::Ink, 600);
  ui::View* grid = card->add<ui::View>();
  grid->row().wrap().gap(10).width(560).alignItems(0);
  for (int i = 0; i < 7; ++i) {
    ui::View* one = grid->add<ui::View>();
    one->width(130).gap(3);
    one->add<HelpPic>(i);
    one->add<ui::Label>(T[i][0], 1, ui::Label::Ink, 600);
    one->add<ui::Label>(T[i][1], 0, ui::Label::Mut)->lines(5);
  }
  W->closeLayersAbove(nullptr);
  W->openLayer(std::move(card), {win.x(), std::max(8.f, win.y() - 330)}, false, true)->focus();
}

void GridView::drawModule(SkCanvas* c, const ui::Ctx& x, const Mod& m, const Kind& k, const Layout& L, int index) {
  const SkRect T = L.box;
  const SkColor col = cats()[k.cat].color;
  const bool sel = fSel == m.id;
  c->drawRRect(round(SkRect::MakeXYWH(T.left() - 1, T.top() + 1, T.width() + 2, T.height() + 2.5f), 5), fill(SkColorSetARGB(x.th.flat ? 0 : 140, 0, 0, 0)));
  c->drawRRect(round(T, 4), x.th.flat ? fill(x.th.panel) : pic::down(T.top(), T.bottom(), flatPage(0xff1c1e23), flatPage(0xff141519)));
  c->drawRect(SkRect::MakeXYWH(T.left() + 4, T.top(), T.width() - 8, 1.5f), fill(withAlpha(col, .85f)));
  c->drawRRect(round(T.makeInset(.5f, .5f), 4), stroke(sel ? flatPage(SkColorSetARGB(191, 230, 232, 240)) : white(.07f), sel ? 1.5f : 1));
  const SkFont f6 = x.text.inter(400, 6), f7 = x.text.inter(400, 7), f75 = x.text.inter(600, 7.5f), f8 = x.text.inter(600, 8.5f);
  say(c, k.name, T.centerX(), T.top() + 11, f8, col, 1);
  if (k.cat == 4) {  // it moves other modules
    c->drawCircle(T.right() - 15, T.top() + 7.5f, 2, fill(col));
    c->drawRect(SkRect::MakeXYWH(T.right() - 13, T.top() + 7, 4, 1.2f), fill(col));
    SkPathBuilder a;
    a.moveTo(T.right() - 9, T.top() + 5.2f).lineTo(T.right() - 6, T.top() + 7.6f).lineTo(T.right() - 9, T.top() + 10).close();
    c->drawPath(a.detach(), fill(col));
  }
  if (m.type == "note") {  // five keys
    const float kx = T.centerX() - 16, ky = T.top() + 20;
    for (int i = 0; i < 5; ++i) c->drawRect(SkRect::MakeXYWH(kx + i * 6.6f, ky, 5.6f, 16), fill(flatPage(0xffe6e7ea)));
    for (int i : {0, 1, 3}) c->drawRect(SkRect::MakeXYWH(kx + i * 6.6f + 4, ky, 3.6f, 10), fill(flatPage(0xff16171b)));
  } else if (!L.screen.isEmpty()) {
    dev::screen(c, m, k, L.screen, col);
  }
  for (size_t i = 0; i < L.ctls.size(); ++i) {
    const Ctl& q = L.ctls[i];
    const ParamDef& P = q.k->p;
    if (q.what == Ctl::Opt) {
      const bool on = m.word(*q.k) == q.word;
      c->drawRRect(round(q.hit, 2), fill(on ? col : flatPage(0xff24262c)));
      if (P.k == "wave") {
        SkPathBuilder b;
        for (int j = 0; j <= 20; ++j) {
          const float u = j / 20.f, px = q.hit.left() + 2.5f + u * (q.hit.width() - 5), py = q.y - waveAt(q.word, u * .4999f) * 3;
          j ? b.lineTo(px, py) : b.moveTo(px, py);
        }
        c->drawPath(b.detach(), stroke(on ? flatPage(0xff0b0c0f) : flatPage(SkColorSetARGB(140, 220, 222, 230)), 1.2f));
      } else {
        say(c, shortWord(q.word), q.x, q.y + 2.6f, f75, on ? flatPage(0xff0b0c0f) : flatPage(SkColorSetARGB(153, 220, 222, 230)), 1);
      }
      continue;
    }
    const double v = m.num(*q.k);
    const float t = std::clamp((float)P.toNorm(v), 0.f, 1.f);
    const bool hot = fDrag == Turn ? fHeldId == m.id && fHeld.ctl == (int)i : fHot.mod == index && fHot.ctl == (int)i;
    if (q.what == Ctl::Text) {
      c->drawRRect(round(q.hit, 2), fill(hot ? flatPage(0xff2c2f37) : flatPage(0xff1f2126)));
      c->drawRRect(round(SkRect::MakeXYWH(q.hit.left(), q.hit.top(), q.hit.width() * t, q.hit.height()), 2), fill(withAlpha(col, .25f)));
      say(c, P.label, q.hit.left() + 3, q.y + 2.5f, f7, flatPage(SkColorSetARGB(150, 200, 202, 212)));
      say(c, P.format(v), q.hit.right() - 3, q.y + 2.6f, f75, flatPage(0xffeef0f4), 2);
      continue;
    }
    const SkRect o = SkRect::MakeLTRB(q.x - q.r, q.y - q.r, q.x + q.r, q.y + q.r);
    const bool both = P.lo < 0 && P.hi > 0;
    const float a0 = 135, a1 = 135 + 270 * t, from = both ? 270 : a0;
    c->drawArc(o, a0, 270, false, stroke(flatPage(0xff33363e), 2.4f));
    c->drawArc(o, std::min(from, a1), std::fabs(a1 - from), false, stroke(hot ? SK_ColorWHITE : col, 2.4f));
    const float an = a1 * 3.14159265f / 180;
    c->drawLine(q.x + std::cos(an) * (q.r - 5.5f), q.y + std::sin(an) * (q.r - 5.5f), q.x + std::cos(an) * (q.r + 1.2f), q.y + std::sin(an) * (q.r + 1.2f),
                stroke(hot ? SK_ColorWHITE : flatPage(0xffd8dae2), 1.6f));
    if (q.what == Ctl::Big) say(c, P.label, q.x, q.y - q.r - 3.5f, f75, flatPage(SkColorSetARGB(178, 205, 207, 216)), 1);
    say(c, q.what == Ctl::Med ? P.label : P.format(v), q.x, q.y + q.r + 8.5f, f75, hot ? SK_ColorWHITE : flatPage(0xffc9ccd5), 1);
    if (hot && q.what == Ctl::Med) {
      const std::string s = P.format(v);
      const float tw = utf8::width(f75, s) + 6;
      c->drawRRect(round(SkRect::MakeXYWH(q.x - tw / 2, q.y - q.r - 13, tw, 11), 2), fill(flatPage(0xf2050608)));
      say(c, s, q.x, q.y - q.r - 4.5f, f75, SK_ColorWHITE, 1);
    }
  }
  for (size_t i = 0; i < L.ins.size(); ++i) {
    const SkPoint q = L.ins[i];
    c->drawCircle(q.x(), q.y(), 3.2f, fill(flatPage(0xff0c0d10)));
    c->drawCircle(q.x(), q.y(), 3.2f, stroke(socketColor(k.ins[i]), 1.5f));
    if (k.ins[i] != "in") say(c, k.ins[i], q.x() - 3, q.y() + 10, f6, flatPage(SkColorSetARGB(102, 220, 222, 230)));
  }
  for (size_t i = 0; i < L.outs.size(); ++i) {
    const SkPoint q = L.outs[i];
    c->drawCircle(q.x(), q.y(), 3.4f, fill(col));
    if (k.outs[i] != "out") say(c, k.outs[i], q.x() + 3, q.y() + 10, f6, flatPage(SkColorSetARGB(102, 220, 222, 230)), 2);
  }
}

bool GridView::tick(double t) {
  if (fMove.on && window() && !window()->beat(t)) return true;
  if (!fMove.due(t, .8)) return fMove.on;
  if (!fMove.on) fStill.drop();
  View::invalidate();
  return fMove.on;
}

void GridView::heard(const std::vector<NoteIn>& in, float level, bool stopped) {
  if (!fMove.feed(in, level, stopped, nullptr, now())) return;
  fStill.stale = true;
  animate();
}

float GridView::loud() const {  // full while a note is held and .3 s after it, then out within .5 s
  double m = 0;
  for (const auto& n : fMove.notes.notes) m = std::max(m, n.held() ? 1. : 1 - (fMove.notes.now - n.off - .3) * 2);
  return (float)std::clamp(m, 0., 1.);
}

// the ground and its grid of cells; the cables lie on it, under the modules
void GridView::paintGround(SkCanvas* c) {
  const float W = bounds().width(), H = bounds().height();
  c->drawColor(ui::wellGround(0xff060708));
  const SkRect seen = SkRect::MakeXYWH(fLook.x, fLook.y, W / fLook.z, H / fLook.z);
  std::vector<SkPoint> thin, thick;
  for (int i = (int)std::floor(seen.left() / kCell); i * kCell < seen.right(); ++i) {
    auto& to = i % 4 ? thin : thick;
    to.push_back({i * kCell, seen.top()});
    to.push_back({i * kCell, seen.bottom()});
  }
  for (int i = (int)std::floor(seen.top() / kCell); i * kCell < seen.bottom(); ++i) {
    auto& to = i % 4 ? thin : thick;
    to.push_back({seen.left(), i * kCell});
    to.push_back({seen.right(), i * kCell});
  }
  c->save();
  c->scale(fLook.z, fLook.z);
  c->translate(-fLook.x, -fLook.y);
  c->drawPoints(SkCanvas::kLines_PointMode, {thin.data(), thin.size()}, stroke(white(.018f), 1 / fLook.z));
  c->drawPoints(SkCanvas::kLines_PointMode, {thick.data(), thick.size()}, stroke(white(.04f), 1 / fLook.z));
  c->restore();
}

// the modules alone, on nothing; kept as a copy under the parts that move
void GridView::paintModules(SkCanvas* c, const ui::Ctx& x, const std::vector<Layout>& L) {
  const Patch& p = patch();
  c->save();
  c->scale(fLook.z, fLook.z);
  c->translate(-fLook.x, -fLook.y);
  const SkRect seen = SkRect::MakeXYWH(fLook.x, fLook.y, bounds().width() / fLook.z, bounds().height() / fLook.z);
  for (size_t i = 0; i < p.mods.size(); ++i) {
    const Kind* k = kind(p.mods[i].type);
    if (k && SkRect::Intersects(L[i].box.makeOutset(4, 14), seen)) drawModule(c, x, p.mods[i], *k, L[i], (int)i);
  }
  c->restore();
}

void GridView::paint(SkCanvas* c, const ui::Ctx& x) {
  const Patch& p = patch();
  const float W = bounds().width(), H = bounds().height();
  if (fFit || fLook.z <= 0) { place(); wakeAt(now()); }  // the others hear of it after this frame
  if (fLook.z <= 0) return;
  c->save();
  c->clipRRect(round(bounds(), 6), true);
  std::vector<Layout> L(p.mods.size());
  for (size_t i = 0; i < p.mods.size(); ++i)
    if (const Kind* k = kind(p.mods[i].type)) L[i] = layout(p.mods[i], *k);
  const bool moving = fMove.on;
  const SkRect seen = SkRect::MakeXYWH(fLook.x, fLook.y, W / fLook.z, H / fLook.z);
  const float act = moving ? loud() : 0, tm = moving ? (float)(fMove.notes.now - fMove.since) : 0;
  auto inPatch = [&] {
    c->save();
    c->scale(fLook.z, fLook.z);
    c->translate(-fLook.x, -fLook.y);
  };
  paintGround(c);
  // the cables lie behind the modules, so they never run over a name or a dial (24 Dec 2026); at its two sockets each one
  // comes out to the front, and the pointer on a socket brings its whole cables to the front
  struct Wire { SkPath path; SkPoint a, b, arrow; SkColor col; float turn, side0, side1; bool thinner, front; };
  std::vector<Wire> wires;
  for (auto& cb : p.cables) {
    const int ai = p.find(cb.a), bi = p.find(cb.b);
    if (ai < 0 || bi < 0 || cb.ao < 0 || cb.bi < 0 || cb.ao >= (int)L[ai].outs.size() || cb.bi >= (int)L[bi].ins.size()) continue;
    const SkPoint a = L[ai].outs[cb.ao], b = L[bi].ins[cb.bi];
    const Kind& k = *kind(p.mods[ai].type);
    const float dx = std::max(18.f, std::fabs(b.x() - a.x()) * .45f), sag = std::min(50.f, SkPoint::Distance(a, b) * .16f);
    SkPathBuilder pb;
    pb.moveTo(a.x(), a.y()).cubicTo(a.x() + dx, a.y() + sag, b.x() - dx, b.y() + sag, b.x(), b.y());
    const float mx = .125f * (a.x() + b.x()) + .375f * (a.x() + b.x()), my = .5f * (a.y() + b.y()) + .75f * sag;
    const float tx = .75f * (b.x() - a.x()) + .75f * (b.x() - a.x() - 2 * dx), ty = 1.5f * (b.y() - a.y());
    wires.push_back({pb.detach(), a, b, {mx, my}, cats()[k.cat].color, std::atan2(ty, tx) * 180 / 3.14159265f, L[ai].box.right(), L[bi].box.left(),
                     k.outs[cb.ao] == "cv" || k.outs[cb.ao] == "gate", fDrag == None && ((fHot.mod == ai && fHot.out == cb.ao) || (fHot.mod == bi && fHot.in == cb.bi))});
  }
  auto wire = [&](const Wire& w) {
    const float z = w.thinner ? 1.4f : 1.8f;
    c->drawPath(w.path, stroke(withAlpha(w.col, .16f + .18f * act), w.thinner ? 5 : 6));
    c->drawPath(w.path, stroke(withAlpha(w.col, .95f), z));
    c->drawPath(w.path, stroke(white(.55f + .4f * act), z, true, 1.5f, 9, 10.5f - std::fmod(tm * 60, 10.5f)));
  };
  auto arrow = [&](const Wire& w) {  // which way it goes, in the middle
    c->save();
    c->translate(w.arrow.x(), w.arrow.y());
    c->rotate(w.turn);
    SkPathBuilder ar;
    ar.moveTo(4, 0).lineTo(-3, -3.2f).lineTo(-1.5f, 0).lineTo(-3, 3.2f).close();
    c->drawPath(ar.detach(), fill(w.col));
    c->restore();
  };
  inPatch();
  for (const Wire& w : wires) if (!w.front) { wire(w); arrow(w); }
  c->restore();
  if (moving) fStill.draw(c, {W, H}, x.th.id, [&](SkCanvas* q) { q->clear(0); paintModules(q, x, L); });
  else paintModules(c, x, L);
  inPatch();
  if (moving) {
    ++movePaints;
    for (size_t i = 0; i < p.mods.size(); ++i) {
      const Kind* k = kind(p.mods[i].type);
      if (!k || !SkRect::Intersects(L[i].box.makeOutset(6, 6), seen)) continue;
      const SkColor col = cats()[k->cat].color;
      if (runs(p.mods[i].type) && !L[i].screen.isEmpty()) dev::screen(c, p.mods[i], *k, L[i].screen, col, tm);
      if (act > .05f && lights(p.mods[i].type, *k)) {
        const SkRRect box = round(L[i].box.makeInset(.5f, .5f), 4);
        if (!x.th.flat) c->drawRRect(box, stroke(withAlpha(col, .16f * act), 7));  // the flat look lights the edge alone
        c->drawRRect(box, stroke(withAlpha(col, .85f * act), 1.5f));
      }
    }
  }
  for (const Wire& w : wires) {
    if (w.front) { wire(w); arrow(w); }
    else
      for (const SkRect& r : {SkRect::MakeLTRB(w.a.x(), w.a.y() - 9, w.side0, w.a.y() + 9), SkRect::MakeLTRB(w.side1, w.b.y() - 9, w.b.x(), w.b.y() + 9)}) {
        c->save();
        c->clipRect(r);  // from the module's edge to the socket
        wire(w);
        c->restore();
      }
    c->drawCircle(w.a.x(), w.a.y(), 2.4f, fill(w.col));
    c->drawCircle(w.b.x(), w.b.y(), 2.4f, fill(w.col));
  }
  if (fDrag == Cable) {
    const int i = p.find(fHeldId);
    if (i >= 0 && fHeld.out < (int)L[i].outs.size()) {
      const SkPoint a = L[i].outs[fHeld.out];
      SkPathBuilder pb;
      pb.moveTo(a.x(), a.y()).cubicTo(a.x() + 40, a.y() + 20, fTo.x() - 40, fTo.y() + 20, fTo.x(), fTo.y());
      c->drawPath(pb.detach(), stroke(SK_ColorWHITE, 2, true, 5, 4));
    }
  }
  SkRect part;
  if (!fBig && frameOf && frameOf(part) && part.intersect(seen)) {  // what the big editor shows
    c->drawRect(part, fill(white(.05f)));
    c->drawRect(part, stroke(white(.22f), 1 / fLook.z));
  }
  c->restore();
  if (!x.th.flat) c->drawRRect(round(bounds(), 6), stroke(0x8c000000, 1));
  c->restore();
}

// ------------------------------------------------------------------------------------------------- GridWindow
GridWindow::GridWindow(std::string title, GridHost host, SkSize size) : fHost(host), fSize(size) {
  padding(8).gap(6);
  width(size.width()).height(size.height());
  coversMeters = true;
  floats = true;
  outset = 3000;  // the two lines down to the device are drawn outside it
  ui::View* head = add<ui::View>();
  head->row().alignItems(1).gap(5);
  head->height(24);
  auto btn = [&](const char* t, const char* tip, std::function<void()> f) {
    auto* b = head->add<ui::Button>(t, std::move(f));
    b->tip = tip;
    b->shrink(0);
    return b;
  };
  auto* plus = btn("+ Module", "Add a module (or right-click empty space)", nullptr);
  plus->onClick = [this, plus] { const SkRect r = plus->winRect(); fView->addMenu({r.left(), r.bottom() + 2}, false, {0, 0}); };
  btn("Fit", "Zooms so every module is visible", [this] { fView->fit(); });
  btn("\xE2\x88\x92", "Zoom out", [this] { fView->zoomStep(-1); });
  btn("+", "Zoom in", [this] { fView->zoomStep(1); });
  auto* q = btn("?", kHelp, nullptr);
  q->onClick = [this, q] { const SkRect r = q->winRect(); fView->help({r.left(), r.bottom() + 340}); };
  auto* note = head->add<ui::Label>(
#if defined(__APPLE__)
      "Drag empty space to move around \xC2\xB7 \xE2\x8C\x98-scroll to zoom \xC2\xB7 drag modules freely (Alt = no snap) \xC2\xB7 right-click for modules",
#else
      "Drag empty space to move around \xC2\xB7 Ctrl-scroll to zoom \xC2\xB7 drag modules freely (Alt = no snap) \xC2\xB7 right-click for modules",
#endif
      0, ui::Label::Mut);
  note->lines(1).grow().shrink(1);
  fTab = ui::addWinTab(this, head, "Grid \xC2\xB7 " + title, [this] { close(); }, [this] {
    return std::vector<ui::MenuItem>{{"Fit: every module visible", [this] { fView->fit(); }}, {"Zoom in", [this] { fView->zoomStep(1); }}, {"Zoom out", [this] { fView->zoomStep(-1); }}};
  });
  fView = add<GridView>(std::move(host), true);
  fView->grow();
  fView->onLook = [this] {
    if (onLook) onLook();
    if (fDrawn.on || link().on) wakeAt(now());
  };
}
GridWindow::~GridWindow() { if (onGone) onGone(); }

void GridWindow::setTitle(const std::string& t) { fTab->setName("Grid \xC2\xB7 " + t); }

void GridWindow::close() {
  if (!window()) return;
  invalidate();
  window()->closeLayer(this);
  if (auto f = std::move(onGone)) { onGone = nullptr; f(); }
}

void GridWindow::refresh() {
  if (!fHost.patch().isObj()) { close(); return; }
  fView->invalidate();
}

bool GridWindow::key(const KeyEvent& e) {
  if (e.key != Key::Escape) return false;
  close();
  return true;
}

void GridWindow::fitTo(SkSize space) {
  if (space == fSpace && !fSizing) return;
  fSpace = space;
  width(std::clamp(fSize.width(), 420.f, std::max(420.f, space.width() - 8))).height(std::clamp(fSize.height(), 240.f, std::max(240.f, space.height() - 8)));
}

bool GridWindow::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && corner(p)) {
    fSizing = true;
    fGrab = {bounds().width() - p.x(), bounds().height() - p.y()};
    return true;
  }
  if (!fSizing) return false;
  if (e.kind == PointerEvent::Move) {
    fSize = {p.x() + fGrab.x(), p.y() + fGrab.y()};
    const SkSize s = window()->size();
    width(std::clamp(fSize.width(), 420.f, std::max(420.f, s.width() - 8))).height(std::clamp(fSize.height(), 240.f, std::max(240.f, s.height() - 8)));
    relayout();
  }
  if (e.kind == PointerEvent::Up) fSizing = false;
  return true;
}

SkRect GridWindow::shown() const {
  const GridLook& l = fView->look();
  if (l.z <= 0) return SkRect::MakeEmpty();
  return SkRect::MakeXYWH(l.x, l.y, fView->bounds().width() / l.z, fView->bounds().height() / l.z);
}

GridWindow::Link GridWindow::link() const {
  Link k;
  SkRect d;
  if (!device || !device(d) || d.isEmpty()) return k;
  const SkRect r = winRect();
  k.up = d.bottom() <= r.top() + 4;
  if (!k.up && r.bottom() >= d.top() - 4) return k;
  k.on = true;
  k.l = r.left() + 30;
  k.r = r.right() - 30;
  k.y = k.up ? r.top() : r.bottom();
  k.part = d;
  return k;
}

void GridWindow::wake(double) {  // the lines moved: only the strip between the window and the device
  const Link k = link();
  for (const Link* q : std::initializer_list<const Link*>{&fDrawn, &k})
    if (q->on) {
      const float y1 = q->up ? q->part.bottom() : q->part.top();
      window()->invalidateWin(SkRect::MakeLTRB(std::min(q->l, q->part.left()), std::min(q->y, y1), std::max(q->r, q->part.right()), std::max(q->y, y1)).makeOutset(3, 3));
    }
  fDrawn = k;
}

void GridWindow::paint(SkCanvas* c, const ui::Ctx& x) {
  const Link k = link();
  if (k.on != fDrawn.on || (k.on && (k.part != fDrawn.part || k.l != fDrawn.l || k.r != fDrawn.r || k.y != fDrawn.y))) wakeAt(now());
  if (k.on) {
    const SkRect r = winRect();
    const float y0 = k.y - r.top(), y1 = (k.up ? k.part.bottom() : k.part.top()) - r.top(), my = (y0 + y1) / 2;
    const float l = k.l - r.left(), rr = k.r - r.left(), dl = k.part.left() - r.left(), dr = k.part.right() - r.left();
    SkPathBuilder f, a, b;
    f.moveTo(l, y0).cubicTo(l, my, dl, my, dl, y1).lineTo(dr, y1).cubicTo(dr, my, rr, my, rr, y0).close();
    c->drawPath(f.detach(), fill(withAlpha(0xff4c8dff, .07f)));
    a.moveTo(l, y0).cubicTo(l, my, dl, my, dl, y1);
    b.moveTo(rr, y0).cubicTo(rr, my, dr, my, dr, y1);
    c->drawPath(a.detach(), stroke(withAlpha(0xff4c8dff, .6f), 1.4f));
    c->drawPath(b.detach(), stroke(withAlpha(0xff4c8dff, .6f), 1.4f));
  }
  c->drawRRect(round(bounds(), 10), fill(x.th.panel2));
  c->drawRRect(round(bounds().makeInset(.5f, .5f), 10), stroke(withAlpha(x.th.ink, .16f), 1));
  for (int i = 1; i <= 2; ++i) c->drawLine(bounds().right() - 3 - i * 3, bounds().bottom() - 3, bounds().right() - 3, bounds().bottom() - 3 - i * 3, stroke(withAlpha(x.th.mut, .7f), 1));
}

}  // namespace fn::dev
