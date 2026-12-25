// The About window (Ilja, 25 Dec 2026: "make it clean", the main features and the rest behind a button). Left a picture:
// the wireframe axolotl of the old About picture, drawn live, swimming in flat water. Right the name, the version and six
// features; "More features" turns that side to the whole list with the facts about this copy under it.
// Sizes are points on a window 900 wide; a smaller app window makes all of it smaller (u), a narrow one leaves the picture out.
// At rest only the axolotl and the bubbles move: an overlay, 20 pictures a second (frame/axolotl.h, docs/perf/cpu-rules.md).
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "arrange/fortuan_logo.h"
#include "arrange/frame_bars.h"
#include "core/safe_text.h"
#include "core/ui/anim.h"
#include "frame/axolotl.h"
#include "frame/panels.h"
#include "frame/splash.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

namespace {

constexpr float kW = 900, kH = 540, kArt = 320, kPad = 40;  // the window, the picture in it, the air round the text

// feature pictures, 20 x 20, 1.5 lines
const Icon kTracks{20, {{"M2 4.5h9M5 10h12M2 15.5h7M12.5 15.5h5.5", 3.f}}};
const Icon kKeys{20, {{"M4 3h12a1.5 1.5 0 0 1 1.5 1.5v11A1.5 1.5 0 0 1 16 17H4a1.5 1.5 0 0 1-1.5-1.5v-11A1.5 1.5 0 0 1 4 3zM7.5 11v6M12.5 11v6", 1.5f}, {"M6 3h3v8H6zM11 3h3v8h-3z", 0}}};
const Icon kDial{20, {{"M4.7 15.8a7.5 7.5 0 1 1 10.6 0M10 10.5l3-4", 1.5f}}};
const Icon kRoom{20, {{"M10 2l7 4v8l-7 4-7-4V6zM3 6l7 4 7-4M10 10v8", 1.5f}}};
const Icon kPlay{20, {{"M4 3h3.5v5H4zM12.5 3H16v5h-3.5zM4 12h3.5v5H4z", 1.5f}, {"M12.5 11.5l5 3-5 3z", 0}}};
const Icon kStems{20, {{"M3 5h14M3 10h10M3 15h6M13.5 13a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0-5 0", 1.5f}}};

struct Feat { const Icon* ic; std::string name; const char* what; };

// the whole list: three columns; the line about each stands in its tip
struct Item { const char* name; const char* what; };
struct Column { const char* title; std::vector<Item> items; };
const std::vector<Column>& columns() {
  static const std::vector<Column> c = {
      {"Write", {
          {"Piano roll", "Notes with chance, slides, quantize and swing"},
          {"Chord Match", "Chords on top, matching notes below"},
          {"Generate", "Melodies, basses, chords and drum rhythms to start from"},
          {"Capture", "Keeps what you just played, even if you were not recording"},
          {"Sing", "Hum a melody and an instrument plays it"},
          {"Cortex", "A neural instrument that learns sounds"},
          {"Synapse", "Any sound becomes drums or synths"}}},
      {"Shape", {
          {"Audio warping", "Any recording locks to the grid"},
          {"Pitch editor", "Reshape sung notes right on the clip"},
          {"Automation editor", "Draw, bend and simplify every move"},
          {"Modulators", "LFO, Random and Steps on any knob"},
          {"Groove", "Take the feel of one clip and give it to others"},
          {"Mix check", "Finds levels, clashes and mono problems"},
          {"Reference tracks", "Compare your mix with songs you like"}}},
      {"Play and work", {
          {"Set List", "Several songs in a row, without a gap between them"},
          {"Push 1", "Display, pads, knobs and mixer"},
          {"Your shortcuts", "Keys like in the music program you know"},
          {"Time Machine", "Go back to any earlier version of the song"},
          {"Assistant", "Answers questions and changes the song when you ask"},
          {"421Thalamus", "Fortuan's own sound engine, for steady playback"},
          {"Tips", "Plays every shortcut for you on a small Fortuan"}}}};
  return c;
}

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint line(SkColor c, float w) { SkPaint p = fill(c); p.setStroke(true); p.setStrokeWidth(w); return p; }

// one line of text on a baseline; returns its width
float draw(SkCanvas* c, const SkFont& f, const std::string& s, float x, float base, SkColor col) {
  utf8::draw(c, s, x, base, f, fill(col));
  return utf8::width(f, s);
}

void place(View* v, float x, float y, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, x);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, y);
  v->width(w).height(h);
}

// ---- the picture: flat layers of water, each edge a wave, and the axolotl swimming in them. The same in every theme.
constexpr SkColor kWater[4] = {0xff1d5266, 0xff143f52, 0xff0d2d3e, 0xff08202e};  // colour: the picture's water, light at the top
constexpr SkColor kSky = 0xff2b6a7c;     // colour: the picture's light over the water
constexpr SkColor kFoam = 0xff9fd8de;    // colour: the picture's thin light lines
constexpr SkColor kBody = 0xff103546;    // colour: the axolotl's body
constexpr SkColor kMesh = 0xffb4ecf2;    // colour: the axolotl's lines
constexpr SkColor kGills = 0xfff5a3c7;   // colour: the axolotl's gills and eyes

class AboutPicture : public AxolotlCard {
 public:
  AboutPicture() { tip.clear(); fRound = 16; screen = true; }
  float u = 1;
  std::string describe() const override { return "Axolotl"; }

  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    const float rad = winCorner(14);  // the window's own corners on its side
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(b.left(), b.top(), b.right() + rad, b.bottom()), rad, rad), true);
    c->clipRect(b);
    c->drawRect(b, fill(kSky));
    const float top[4] = {0.155f, 0.40f, 0.62f, 0.82f}, high[4] = {7, 11, 13, 12}, from[4] = {0.3f, 2.1f, 4.4f, 0.9f}, waves[4] = {1.6f, 1.1f, 1.35f, 1.0f};
    for (int i = 0; i < 4; ++i) {
      SkPathBuilder p;
      p.moveTo(b.left() - 4, b.bottom() + 4);
      for (float px = -4; px <= b.width() + 4; px += 3) {
        const float k = px / b.width();
        p.lineTo(px, b.height() * top[i] + high[i] * u * std::sin(from[i] + k * waves[i] * 2 * (float)M_PI));
      }
      p.lineTo(b.right() + 4, b.bottom() + 4).close();
      const SkPath path = p.detach();
      c->drawPath(path, fill(kWater[i]));
      if (!i) c->drawPath(path, line(withAlpha(kFoam, 0.55f), 1));  // the surface
    }
    c->restore();
    useOverlay();
    arm();
  }

  void paintOverlay(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    const float t = turn() / 360;  // 0..1 over one round
    // bubbles: each goes up the whole way in a round or in half of one, so the round closes without a jump
    static const struct { float x, at, r; int speed; } kB[7] = {{.13f, .10f, 5, 1}, {.20f, .62f, 2.5f, 2}, {.84f, .35f, 4, 1}, {.90f, .80f, 7, 1}, {.78f, .05f, 2.5f, 2}, {.30f, .45f, 3, 1}, {.94f, .55f, 2, 2}};
    const float surface = b.height() * 0.17f, deep = b.height() + 10 * u;
    for (auto& q : kB) {
      const float k = std::fmod(t * (float)q.speed + q.at + 1, 1.f);
      const SkPoint at{b.width() * q.x + 5 * u * std::sin(k * 9 + q.at * 20), deep + (surface - deep) * k};
      const float a = std::min({k * 6, (1 - k) * 8, 1.f});
      c->drawCircle(at, q.r * u, line(withAlpha(kFoam, 0.55f * a), 1));
    }
    AxoLook k;
    k.line = kMesh; k.gold = kGills; k.fill = kBody;
    k.lw = 0.6f; k.gw = 0.9f; k.sil = 1.2f; k.fine = 8; k.inner = 0.6f;
    // it does not spin: it looks round slowly, a little up and down with the water
    const float s = std::sin(t * 2 * (float)M_PI), unit = 126 * u;
    drawAxolotl(c, {b.centerX(), b.height() * 0.50f + 5 * u * std::sin(t * 4 * (float)M_PI)}, unit, kFacing + 34 * s, k, 10, 8);
  }

 private:
  static constexpr float kFacing = -12;
};

// ---- a feature: its picture, its name and a line about it
class FeatView : public View {
 public:
  explicit FeatView(Feat f) : fF(std::move(f)) {}
  float u = 1;
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return fF.name; }
  void paint(SkCanvas* c, const Ctx& x) override {
    drawIcon(c, *fF.ic, SkRect::MakeXYWH(0, 1 * u, 20 * u, 20 * u), x.th.accent);
    draw(c, x.text.inter(600, 14 * u), fF.name, 30 * u, 13 * u, x.th.ink);
    draw(c, x.text.inter(400, 12 * u), fF.what, 30 * u, 31 * u, x.th.lab);
  }

 private:
  Feat fF;
};

// ---- a name in the whole list; the line about it is its tip
class ItemView : public View {
 public:
  explicit ItemView(const Item& i) : fI(i) { tip = i.what; }
  float u = 1;
  std::string describe() const override { return fI.name; }
  void paint(SkCanvas* c, const Ctx& x) override {
    draw(c, x.text.inter(400, 13 * u), fI.name, 0, 15 * u, hovered() ? x.th.accent : x.th.ink);
  }

 private:
  const Item& fI;
};

// ---- the window's buttons, in the one flat face, as large as the window allows
class AboutButton : public Button {
 public:
  enum Kind { Face, Main, Bare, Cross };  // Bare: only writing with an arrow, Cross: the X
  AboutButton(std::string text, Kind k, std::function<void()> f) : Button(std::move(text), std::move(f)), fKind(k) { label()->setHidden(true); glows = false; }
  float u = 1;
  bool back = false;  // the arrow points left, before the text
  float need(const TextKit& t) const { return utf8::width(t.inter(600, 12.5f * u), label()->text()) + (fKind == Bare ? 16 : 28) * u; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = bounds();
    if (fKind == Face || fKind == Main || (fKind == Cross && hovered())) flatFace(c, x.th, r, {fKind == Main, hovered(), fPressed && hovered()});
    const SkColor ink = fKind == Main ? x.th.onAccent : fKind == Bare ? (hovered() ? x.th.ink : x.th.accent) : hovered() ? x.th.ink : fKind == Cross ? x.th.lab : x.th.btnInk;
    SkPaint p = line(ink, 1.5f * u);
    p.setStrokeCap(SkPaint::kRound_Cap);
    if (fKind == Cross) {
      const float a = 4.5f * u, cx = r.centerX(), cy = r.centerY();
      c->drawLine(cx - a, cy - a, cx + a, cy + a, p);
      c->drawLine(cx + a, cy - a, cx - a, cy + a, p);
      return;
    }
    const SkFont f = x.text.inter(600, 12.5f * u);
    const std::string s = label()->text();
    const float w = utf8::width(f, s), base = r.centerY() + 4.5f * u;
    if (fKind != Bare) { draw(c, f, s, r.centerX() - w / 2, base, ink); return; }
    draw(c, f, s, back ? 14 * u : 0, base, ink);
    const float a = 3.5f * u, ax = back ? 3 * u : w + 9 * u, d = back ? -1 : 1;
    const SkPoint tip{ax + (back ? 0 : a), r.centerY()};
    c->drawLine(tip.x(), tip.y(), tip.x() - d * a, tip.y() - a, p);
    c->drawLine(tip.x(), tip.y(), tip.x() - d * a, tip.y() + a, p);
  }

 private:
  Kind fKind;
};

// ---- one of the two sides of the text: it fades in when it comes
class Side : public View {
 public:
  bool hitSelf(SkPoint) const override { return false; }
  void come() { setHidden(false); alpha = Tween::instant ? 1 : 0; fT0 = -1; if (!Tween::instant) animate(); }
  bool tick(double now) override {
    if (fT0 < 0) { fT0 = now; fIn.start(0, 1, now, 0.18); }
    alpha = fIn.at(now);
    invalidate();
    return fIn.running(now);
  }

 private:
  Tween fIn;
  double fT0 = -1;
};

class AboutView : public View {
 public:
  AboutView(Window& w, const AboutInfo& i) {
    outset = 14;
    clips = true;
    Window* win = &w;
    fMain = add<Side>();
    fAll = add<Side>();
    const auto some = [](int n, const char* what) { return n > 0 ? std::to_string(n) + " " + what : "Built-in " + std::string(what); };
    const Feat feats[6] = {
        {&kTracks, "Record and arrange", "Sound and notes on one timeline"},
        {&kKeys, some(i.instruments, "instruments"), "Synths, basses, drums and keys"},
        {&kDial, some(i.effects, "effects"), "Plus your VST3 and CLAP plug-ins"},
        {&kRoom, "Mix in 3D", "Every sound has its place in a room"},
        {&kPlay, "Live", "Play your song's parts by hand"},
        {&kStems, "Stem splitter", "Vocals and drums from any song"}};
    for (const Feat& f : feats) fFeats.push_back(fMain->add<FeatView>(f));
    for (const Column& c : columns()) for (const Item& it : c.items) fItems.push_back(fAll->add<ItemView>(it));

    std::string plat = i.platform.rfind("mac", 0) == 0 ? "macOS" : i.platform.rfind("win", 0) == 0 ? "Windows" : i.platform.rfind("linux", 0) == 0 ? "Linux" : i.platform;
    if (size_t d = i.platform.find('-'); d != std::string::npos) plat += " · " + i.platform.substr(d + 1);
    fFacts = {{"Build date", i.build.empty() ? "–" : i.build}, {"System", plat}, {"Sound engine", i.engine},
              {"Created by", "Ilja V. Jakovliev"}, {"Licence", "Open source, GPL-3.0"}, {"Plug-ins found", i.plugins < 0 ? "Not looked yet" : std::to_string(i.plugins)}};
    const std::string info = "Fortuan " + (i.product.empty() ? i.version : i.product + " (app " + i.version + ")") + " · " + i.engine + " · " + i.platform + " · " + i.build;
    fMore = add<AboutButton>("More features", AboutButton::Bare, [this] { turn(!fTurned); });
    fCopy = fAll->add<AboutButton>("Copy details", AboutButton::Face, [win, info] { win->host().setClipboardText(info); win->notify("Copied", 1); });
    fCopy->tip = "Copies the version, the system and the build, for a report";
    fUpd = add<AboutButton>("Check for updates", AboutButton::Main, [this, win, f = i.checkUpdates] { win->closeLayer(this); if (f) f(); });
    fUpd->tip = "Looks for a newer Fortuan, shows what is new and installs it inside the app";
    fX = add<AboutButton>("Close", AboutButton::Cross, [this, win] { win->closeLayer(this); });
    fX->tip = "Close (Esc)";
    fPic = add<AboutPicture>();  // last: what moves in it is drawn only where no later part of the window lies
    fAll->setHidden(true);
    fit(w);
  }
  std::string describe() const override { return "Fortuan 4:2:1 " + artVersionLine(); }
  bool canFocus() const override { return true; }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    if (window() && window()->size() != fFor) { fit(*window()); relayout(); }  // follows the window
    const SkRect b = bounds();
    const float rad = winCorner(14), l = fLeft + kPad * fU, u = fU;
    c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fill(x.th.panel));
    // the logo and the name are one mark, as on the Settings card: the pill as tall as the capitals, on the name's baseline
    const SkFont name = x.text.inter(700, 34 * u);
    const float base = 74 * u, lu = 34 * u * 0.727f / 390;
    constexpr float kLogoLeft = 133;  // the pill's left edge in the logo's units: it lines up with the writing below
    LogoLook logo = logoLook(x.th.panel);
    logo.pill = logo.bar = x.th.ink;
    logo.unit = lu;
    const SkPoint mid{l + (logo.mid - kLogoLeft) * lu, base - 34 * u * 0.727f / 2};
    drawFortuanLogo(c, SkRect::MakeLTRB(mid.fX - 1, mid.fY - 1, mid.fX + 1, mid.fY + 1), logo);
    draw(c, name, "Fortuan", l + (867 - kLogoLeft) * lu + 13 * u, base, x.th.ink);
    draw(c, x.text.inter(400, 13.5f * u), artVersionLine(), l, base + 30 * u, x.th.lab);
    const float right = b.right() - kPad * u;
    c->drawRect(SkRect::MakeLTRB(l, b.bottom() - 80 * u, right, b.bottom() - 80 * u + 1), fill(x.th.line));
    if (!fTurned) return;
    const float cw = (right - l) / 3;
    for (size_t i = 0; i < columns().size(); ++i) draw(c, x.text.inter(600, 12 * u), columns()[i].title, l + cw * float(i), 150 * u, x.th.lab);
    for (size_t i = 0; i < fFacts.size(); ++i) {
      const float fx = l + cw * float(i % 3), fy = (376 + 40 * float(i / 3)) * u;
      draw(c, x.text.inter(400, 11 * u), fFacts[i].first, fx, fy, x.th.lab);
      draw(c, x.text.inter(400, 12 * u), fFacts[i].second, fx, fy + 16 * u, x.th.ink);
    }
  }
  void paintOver(SkCanvas* c, const Ctx& x) override {
    const float rad = winCorner(14);
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad), line(winEdge(x.th.line), 1));
  }

 private:
  void turn(bool all) {
    fTurned = all;
    fMain->setHidden(all);
    fAll->setHidden(!all);
    (all ? fAll : fMain)->come();
    fMore->setText(all ? "Back" : "More features");
    fMore->back = all;
    fit(*window());
    relayout();
    invalidate();
  }
  void fit(Window& win) {
    const SkSize ws = fFor = win.size();
    const bool pic = ws.width() * 0.94f >= 620;
    const float full = pic ? kW : kW - kArt;
    fU = std::max(0.45f, std::min({1.f, ws.width() * 0.94f / full, ws.height() * 0.92f / kH}));
    const float u = fU, w = std::round(full * u), h = std::round(kH * u);
    fLeft = pic ? std::round(kArt * u) : 0;
    width(w).height(h);
    fPic->setHidden(!pic);
    fPic->u = u;
    place(fPic, 0, 0, std::max(1.f, fLeft), h);
    place(fMain, 0, 0, w, h);
    place(fAll, 0, 0, w, h);
    const float l = fLeft + kPad * u, room = w - kPad * u - l;
    for (size_t i = 0; i < fFeats.size(); ++i) {
      fFeats[i]->u = u;
      place(fFeats[i], l + float(i % 2) * room / 2, (174 + 88 * float(i / 2)) * u, room / 2 - 4 * u, 36 * u);
    }
    size_t n = 0;
    for (size_t k = 0; k < columns().size(); ++k)
      for (size_t i = 0; i < columns()[k].items.size(); ++i, ++n) {
        fItems[n]->u = u;
        place(fItems[n], l + float(k) * room / 3, (160 + 25 * float(i)) * u, room / 3 - 6 * u, 23 * u);
      }
    for (AboutButton* b : {fMore, fCopy, fUpd, fX}) b->u = u;
    const float by = h - 54 * u, bh = 28 * u, uw = fUpd->need(win.text()), cw = fCopy->need(win.text());
    place(fMore, l, by, fMore->need(win.text()), bh);
    place(fUpd, w - kPad * u - uw, by, uw, bh);
    place(fCopy, w - kPad * u - uw - 8 * u - cw, by, cw, bh);
    place(fX, w - 40 * u, 12 * u, 28 * u, 28 * u);
  }
  AboutPicture* fPic;
  Side *fMain, *fAll;
  std::vector<FeatView*> fFeats;
  std::vector<ItemView*> fItems;
  std::vector<std::pair<std::string, std::string>> fFacts;
  AboutButton *fMore, *fCopy, *fUpd, *fX;
  bool fTurned = false;
  float fU = 1, fLeft = 0;
  SkSize fFor{0, 0};
};

}  // namespace

View* openAbout(Window& w, const AboutInfo& i) {
  View* v = w.openLayer(std::make_unique<AboutView>(w, i), {0, 0}, true);
  v->focus();
  return v;
}

}  // namespace fn::frame
