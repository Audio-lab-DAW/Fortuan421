// The About page (task ABA in the old web app, brought back on 22 Dec 2026): Ilja's wide axolotl picture as one card with
// the title, twelve features, the facts row and Check for updates on it. Sizes are the page's: u = card width / 1080.
// Static: drawn once per change, no timer and no animation (docs/perf/cpu-rules.md).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "arrange/frame_bars.h"
#include "core/live_parts.h"
#include "frame/panels.h"
#include "frame/splash.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "yoga/Yoga.h"
#include "core/safe_text.h"

namespace fn::frame {
using namespace ui;

namespace {

// the page's feature pictures (AHF_ICO), 20 x 20, 1.5 lines
const Icon kAi{20, {{"M7 3a3 3 0 0 0-3 3v1a3 3 0 0 0 0 6v1a3 3 0 0 0 6 0V3.5M13 3a3 3 0 0 1 3 3v1a3 3 0 0 1 0 6v1a3 3 0 0 1-6 0", 1.5f}}};
const Icon kMic{20, {{"M10 2a3 3 0 0 1 3 3v4a3 3 0 0 1-6 0V5a3 3 0 0 1 3-3zM4 10a6 6 0 0 0 12 0M10 16v2", 1.5f}}};
const Icon kDraw{20, {{"M3 15a7 7 0 1 1 14 0M10 15l3-5", 1.5f}}};
const Icon kWarp{20, {{"M2 17h16M3 5q2 12 5 12q3-9 5 0q1.5-5 3 0", 1.5f}}};
const Icon kClips{20, {{"M3 15h14M5 15V9M9 15V6M13 15V8M17 15V11", 1.5f}}};
const Icon kNotes{20, {{"M3.5 11h2a1.5 1.5 0 0 1 0 3h-2a1.5 1.5 0 0 1 0-3zM9.5 7h3a1.5 1.5 0 0 1 0 3h-3a1.5 1.5 0 0 1 0-3zM15.5 4h1a1.5 1.5 0 0 1 0 3h-1a1.5 1.5 0 0 1 0-3z", 1.5f}}};
const Icon kBlock{20, {{"M3 5h2a1 1 0 0 1 1 1v8a1 1 0 0 1-1 1H3a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1zM9 5h2a1 1 0 0 1 1 1v8a1 1 0 0 1-1 1H9a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1zM15 5h2a1 1 0 0 1 1 1v8a1 1 0 0 1-1 1h-2a1 1 0 0 1-1-1V6a1 1 0 0 1 1-1zM2 18h16", 1.5f}}};
const Icon kStems{20, {{"M3 5h14M3 10h10M3 15h6M13.5 13a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0-5 0", 1.5f}}};
const Icon kLfo{20, {{"M2 10c2-6 4-6 6 0s4 6 6 0M2 16h16", 1.5f}}};
const Icon kPads{20, {{"M4 4h3a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zM13 4h3a2 2 0 0 1 2 2v8a2 2 0 0 1-2 2h-3a2 2 0 0 1-2-2V6a2 2 0 0 1 2-2zM8 10h4", 1.5f}}};
const Icon kFour{20, {{"M4.5 3h3A1.5 1.5 0 0 1 9 4.5v3A1.5 1.5 0 0 1 7.5 9h-3A1.5 1.5 0 0 1 3 7.5v-3A1.5 1.5 0 0 1 4.5 3zM12.5 3h3A1.5 1.5 0 0 1 17 4.5v3A1.5 1.5 0 0 1 15.5 9h-3A1.5 1.5 0 0 1 11 7.5v-3A1.5 1.5 0 0 1 12.5 3zM4.5 11h3A1.5 1.5 0 0 1 9 12.5v3A1.5 1.5 0 0 1 7.5 17h-3A1.5 1.5 0 0 1 3 15.5v-3A1.5 1.5 0 0 1 4.5 11zM12.5 11h3a1.5 1.5 0 0 1 1.5 1.5v3a1.5 1.5 0 0 1-1.5 1.5h-3a1.5 1.5 0 0 1-1.5-1.5v-3a1.5 1.5 0 0 1 1.5-1.5z", 1.5f}}};
const Icon kPulse{20, {{"M2 14h3V5h1v9h3V8h1v6h3V10h1v4h3", 1.5f}}};

struct Feat { const Icon* ic; const char* name; const char* what; bool soon; };
const Feat kFeats[12] = {
    {&kAi, "Cortex", "A neural instrument that learns sounds", false},
    {&kMic, "Sing", "Hum a melody and an instrument plays it", false},
    {&kDraw, "Automation editor", "Draw, bend and simplify every move", false},
    {&kWarp, "Audio warping", "Any recording locks to the grid", false},
    {&kClips, "Clip view", "Launch clips and scenes live", false},
    {&kNotes, "Pitch editor", "Reshape sung notes right on the clip", false},
    {&kBlock, "421Thalamus engine", "Its own native engine, steady playback", false},
    {&kStems, "Stem splitter", "Vocals, drums and bass from any song", false},
    {&kLfo, "Modulators", "LFO, Random and Steps on any knob", false},
    {&kPads, "Push 1", "Display, pads, knobs and mixer", false},
    {&kFour, "Chord Match", "Chords on top, matching notes below", false},
    {&kPulse, "Synapse", "Any sound becomes drums or synths", false},
};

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

class FeatView : public View {
 public:
  explicit FeatView(const Feat& f) : fF(f) {}
  bool hitSelf(SkPoint) const override { return false; }
  std::string describe() const override { return fF.name; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float u = bounds().width() / 270;
    const SkRect ic = SkRect::MakeWH(26 * u, 26 * u);
    const SkRRect rr = SkRRect::MakeRectXY(ic, ui::cardCorner(7 * u), ui::cardCorner(7 * u));
    c->drawRRect(rr, fill(fF.soon ? SkColorSetARGB(26, 236, 200, 124) : SkColorSetARGB(36, 92, 120, 235)));
    c->drawRRect(SkRRect::MakeRectXY(ic.makeInset(0.5f, 0.5f), ui::cardCorner(7 * u), ui::cardCorner(7 * u)), line(SkColorSetARGB(36, 170, 222, 226), 1));
    drawIcon(c, *fF.ic, ic.makeInset(5.5f * u, 5.5f * u), fF.soon ? SkColorSetARGB(230, 236, 200, 124) : 0xff9fd8de);
    float w = draw(c, x.text.inter(600, 13.5f * u), fF.name, 37 * u, 13 * u, 0xfff2f6f7);
    if (fF.soon) {
      const SkFont f = x.text.inter(600, 10.5f * u);
      const SkRect tag = SkRect::MakeXYWH(37 * u + w + 8 * u, 1.5f * u, 0, 14 * u);
      const float tw = draw(c, f, "Coming soon", tag.left() + 6 * u, 12.2f * u, SkColorSetARGB(242, 236, 200, 124));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(tag.left(), tag.top(), tw + 12 * u, tag.height()), ui::markCorner(5 * u), ui::markCorner(5 * u)), line(SkColorSetARGB(102, 236, 200, 124), 1));
    }
    draw(c, x.text.inter(400, 11.3f * u), fF.what, 37 * u, 29.7f * u, SkColorSetARGB(189, 190, 215, 218));
  }

 private:
  const Feat& fF;
};

// the card's own buttons: dark glass with a thin light edge (the page's #abUpd and .abaX)
class CardButton : public Button {
 public:
  CardButton(std::string text, std::function<void()> f, bool cross = false) : Button(std::move(text), std::move(f)), fCross(cross) { label()->setHidden(true); }
  float u = 1;
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = bounds().makeInset(0.5f, 0.5f);
    const float rad = ui::ctlCorner(9 * (fCross ? 1 : u));
    c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(fCross ? SkColorSetARGB(140, 4, 8, 11) : SkColorSetARGB(153, 10, 18, 24)));
    c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), line(SkColorSetARGB(hovered() ? 153 : 71, 170, 222, 226), 1));
    const SkColor ink = hovered() ? SK_ColorWHITE : 0xffe6eef0;
    if (fCross) {
      SkPaint p = line(ink, 1.6f);
      p.setStrokeCap(SkPaint::kRound_Cap);
      const float a = 4.2f, cx = r.centerX(), cy = r.centerY();
      c->drawLine(cx - a, cy - a, cx + a, cy + a, p);
      c->drawLine(cx + a, cy - a, cx - a, cy + a, p);
      return;
    }
    const SkFont f = x.text.inter(400, 12 * u);
    const std::string s = label()->text();
    draw(c, f, s, r.centerX() - utf8::width(f, s) / 2, r.centerY() + 4.3f * u, ink);
  }

 private:
  bool fCross;
};

class AboutView : public View {
 public:
  AboutView(Window& w, const AboutInfo& i) {
    outset = 14;
    clips = true;
    // the Clip view is put away while the live section is designed anew (core/live_parts.h): its card says so
    static const std::vector<Feat> feats = [] {
      std::vector<Feat> v(std::begin(kFeats), std::end(kFeats));
      if (!liveParts) for (Feat& f : v) if (f.ic == &kClips) f.soon = true;
      return v;
    }();
    for (const Feat& f : feats) fFeats.push_back(add<FeatView>(f));
    Window* win = &w;
    std::string plat = i.platform.rfind("mac", 0) == 0 ? "macOS" : i.platform.rfind("win", 0) == 0 ? "Windows" : i.platform.rfind("linux", 0) == 0 ? "Linux" : i.platform;
    if (size_t d = i.platform.find('-'); d != std::string::npos) plat += " · " + i.platform.substr(d + 1);
    if (!i.build.empty()) fFacts.push_back({"Build", i.build});
    fFacts.push_back({"Sound", i.engine});
    if (i.instruments > 0) fFacts.push_back({"Instruments", std::to_string(i.instruments)});
    if (i.effects > 0) fFacts.push_back({"Effects", std::to_string(i.effects)});
    if (i.plugins >= 0) fFacts.push_back({"Plug-ins", std::to_string(i.plugins)});
    fFacts.push_back({"Platform", plat});
    const std::string info = "Fortuan " + (i.product.empty() ? i.version : i.product + " (app " + i.version + ")") + " · " + i.engine + " · " + i.platform + " · " + i.build;
    fCopy = add<CardButton>("Copy details", [win, info] { win->host().setClipboardText(info); win->notify("Copied", 1); });
    fUpd = add<CardButton>("Check for updates", [this, win, f = i.checkUpdates] { win->closeLayer(this); if (f) f(); });
    fUpd->tip = "Looks for a newer Fortuan, shows what is new and installs it inside the app";
    fX = add<CardButton>("Close", [this, win] { win->closeLayer(this); }, true);
    fX->tip = "Close (Esc)";
    fit(w.size());
  }
  std::string describe() const override { return "Fortuan 4:2:1 " + artVersionLine(); }
  bool canFocus() const override { return true; }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Escape) return false;
    window()->closeLayer(this);
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (window() && window()->size() != fFor) { fit(window()->size()); relayout(); }  // follows the window
    const SkRect b = bounds();
    const float u = b.width() / 1080;
    const SkRRect card = SkRRect::MakeRectXY(b, ui::winCorner(14), ui::winCorner(14));
    c->save();
    c->clipRRect(card, true);
    drawArt(c, b, Art::About, x.text, false, 1.f, 0.5f);
    {  // the page's shade: from the left under the list, and up from the bottom under the facts
      const SkColor col[3] = {SkColorSetARGB(158, 2, 8, 12), SkColorSetARGB(107, 2, 8, 12), SkColorSetARGB(0, 2, 8, 12)};
      const SkScalar at[3] = {0, 0.3f, 0.56f};
      const SkPoint h[2] = {{b.left(), 0}, {b.right(), 0}};
      SkPaint p;
      p.setShader(SkGradientShader::MakeLinear(h, col, at, 3, SkTileMode::kClamp));
      c->drawRect(b, p);
      const SkColor col2[2] = {SkColorSetARGB(153, 2, 8, 12), SkColorSetARGB(0, 2, 8, 12)};
      const SkPoint v[2] = {{0, b.bottom()}, {0, b.bottom() - b.height() * 0.16f}};
      p.setShader(SkGradientShader::MakeLinear(v, col2, nullptr, 2, SkTileMode::kClamp));
      c->drawRect(b, p);
    }
    drawArtTitle(c, b, Art::About, x.text, 1.f, 0.5f);
    float fx = 52 * u;
    const float fy = b.height() - 78 * u;
    for (auto& [k, v] : fFacts) {
      fx += draw(c, x.text.inter(600, 11 * u), k, fx, fy, SkColorSetARGB(140, 170, 222, 226)) + 6 * u;
      fx += draw(c, x.text.inter(400, 11.5f * u), v, fx, fy, SkColorSetARGB(235, 232, 240, 242)) + 20 * u;
    }
    const float by = b.height() - 41 * u;
    fx = 52 * u;
    fx += draw(c, x.text.inter(400, 11.3f * u), "Designed by", fx, by, SkColorSetARGB(179, 190, 215, 218)) + 5 * u;
    fx += draw(c, x.text.inter(600, 11.3f * u), "Ilja V. Jakovliev", fx, by, 0xfff2f6f7) + 19 * u;
    // the page said "All rights reserved"; Fortuan is GPL now (LICENSE), so the line names the licence
    draw(c, x.text.inter(400, 10 * u), "© 2026 Ilja V. Jakovliev. Open source, GPL-3.0.", fx, by, SkColorSetARGB(158, 190, 215, 218));
    c->restore();
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ui::winCorner(14), ui::winCorner(14)), line(SkColorSetARGB(26, 170, 222, 226), 1));
  }

 private:
  void fit(SkSize ws) {
    fFor = ws;
    const float w = std::max(320.f, std::floor(std::min({972.f, ws.width() * 0.85f, ws.height() * 0.83f * 1.72f}))), h = std::round(w / 1.72f), u = w / 1080;
    width(w).height(h);
    for (size_t i = 0; i < fFeats.size(); ++i)
      place(fFeats[i], (52 + 290 * float(i % 2)) * u, (262 + 43.55f * float(i / 2)) * u, 270 * u, 34 * u);
    fUpd->u = fCopy->u = u;
    place(fUpd, w - (52 + 140) * u, h - (28 + 32) * u, 140 * u, 32 * u);
    place(fCopy, w - (52 + 140 + 10 + 108) * u, h - (28 + 32) * u, 108 * u, 32 * u);
    place(fX, w - 32 - 16 * u, 16 * u, 32, 32);
  }
  std::vector<FeatView*> fFeats;
  std::vector<std::pair<std::string, std::string>> fFacts;
  CardButton *fUpd, *fCopy, *fX;
  SkSize fFor{0, 0};
};

}  // namespace

View* openAbout(Window& w, const AboutInfo& i) {
  View* v = w.openLayer(std::make_unique<AboutView>(w, i), {0, 0}, true);
  v->focus();
  return v;
}

}  // namespace fn::frame
