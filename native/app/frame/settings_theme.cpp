// Fortuan Native: Settings > Look > Theme (settings_theme.h).
#include "frame/settings_theme.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

#include "clips/clips.h"
#include "core/ui/widgets.h"
#include "frame/settings_look.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/codec/SkPngDecoder.h"
#include "include/codec/SkWebpDecoder.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "mixer/mixer_look.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

// ---- own themes

std::vector<OwnTheme> ownThemes(const Prefs& p) {
  std::vector<OwnTheme> v;
  const Json list = p.get("look.ownThemes");
  for (auto& j : list.a) {
    ThemeCode c;
    const std::string name = j.get("name");
    if (!name.empty() && parseThemeCode(j.get("code"), c)) v.push_back({name, printThemeCode(c)});
  }
  return v;
}
static void writeOwn(Prefs& p, const std::vector<OwnTheme>& v) {
  Json list = Json::array();
  for (auto& o : v) list.push(Json::object().set("name", Json(o.name)).set("code", Json(o.code)));
  p.set("look.ownThemes", list);
}
void saveOwnTheme(Prefs& p, const std::string& name, const ThemeCode& code) {
  auto v = ownThemes(p);
  auto it = std::find_if(v.begin(), v.end(), [&](const OwnTheme& o) { return o.name == name; });
  if (it == v.end()) v.push_back({name, printThemeCode(code)});
  else it->code = printThemeCode(code);
  writeOwn(p, v);
}
void removeOwnTheme(Prefs& p, const std::string& name) {
  auto v = ownThemes(p);
  v.erase(std::remove_if(v.begin(), v.end(), [&](const OwnTheme& o) { return o.name == name; }), v.end());
  writeOwn(p, v);
}
std::string themeName(const Prefs& p, const std::string& id) {
  if (const SavedTheme* s = builtInTheme(id)) return s->name;
  ThemeCode c;
  if (!parseThemeCode(id, c)) return builtInTheme(Theme::kDefault)->name;
  const std::string code = printThemeCode(c);
  for (auto& o : ownThemes(p)) if (o.code == code) return o.name;
  for (auto& s : builtInThemes()) if (code == s.code) return s.name;
  return "Your own";
}
std::vector<std::string> themeChoices(const Prefs& p) {
  std::vector<std::string> v;
  for (auto& s : builtInThemes()) v.push_back(std::string(s.id) + "|" + s.name);
  for (auto& o : ownThemes(p)) v.push_back(o.code + "|" + o.name);
  return v;
}

// ---- a theme from a picture

bool themeFromPicture(const std::string& bytes, ThemeCode& out) {
  auto data = SkData::MakeWithoutCopy(bytes.data(), bytes.size());
  SkCodec::Result r;
  std::unique_ptr<SkCodec> codec;
  if (SkPngDecoder::IsPng(bytes.data(), bytes.size())) codec = SkPngDecoder::Decode(data, &r);
  else if (SkJpegDecoder::IsJpeg(bytes.data(), bytes.size())) codec = SkJpegDecoder::Decode(data, &r);
  else if (SkWebpDecoder::IsWebp(bytes.data(), bytes.size())) codec = SkWebpDecoder::Decode(data, &r);
  if (!codec) return false;
  const SkISize full = codec->dimensions();
  if (full.isEmpty() || (int64_t)full.width() * full.height() > 100'000'000) return false;
  const SkISize dim = codec->getScaledDimensions(std::min(1.f, 200.f / (float)std::max(full.width(), full.height())));  // a JPEG can be read small
  SkBitmap bm;
  if (!bm.tryAllocPixels(SkImageInfo::MakeN32(dim.width(), dim.height(), kUnpremul_SkAlphaType, SkColorSpace::MakeSRGB()))) return false;
  if (codec->getPixels(bm.pixmap()) != SkCodec::kSuccess) return false;

  // about 90 points across are enough to know its colours
  const int step = std::max(1, std::max(dim.width(), dim.height()) / 90);
  double n = 0, light = 0, greyA = 0, greyB = 0, greyN = 0, strong = 0;
  std::vector<float> Ls;
  double hue[36] = {}, hueC[36] = {};
  for (int y = step / 2; y < dim.height(); y += step)
    for (int x = step / 2; x < dim.width(); x += step) {
      const SkColor c = bm.getColor(x, y);
      if (SkColorGetA(c) < 128) continue;
      float L, C, h;
      toOklch(c, L, C, h);
      n += 1;
      light += L;
      Ls.push_back(L);
      if (C < 0.06f) { greyA += C * std::cos(h * 0.01745329f); greyB += C * std::sin(h * 0.01745329f); greyN += 1; }
      if (C > 0.05f && L > 0.15f) { const double w = std::pow(C, 1.5); hue[(int)(h / 10) % 36] += w; hueC[(int)(h / 10) % 36] += w * C; strong += w; }
    }
  if (n < 1) return false;
  light /= n;
  std::nth_element(Ls.begin(), Ls.begin() + (long)Ls.size() / 2, Ls.end());
  const float L = 0.5f * (float)light + 0.5f * Ls[Ls.size() / 2];
  ThemeCode c;
  // a dark picture becomes a dark ground and a light one a light ground; what lies between leans to dark
  c.b = L > 0.68f ? (int)std::lround(70 + std::min(1.f, (L - 0.68f) / 0.25f) * 30) : (int)std::lround(4 + std::min(1.f, L / 0.68f) * 32);
  double var = 0;
  for (float v : Ls) var += (v - light) * (v - light);
  c.c = std::clamp((int)std::lround(30 + 180 * std::sqrt(var / n)), 30, 80);  // a picture full of contrast asks for some
  if (greyN > n * 0.02) {
    greyA /= greyN;
    greyB /= greyN;
    const double warm = greyA * std::cos(70 * 0.01745329) + greyB * std::sin(70 * 0.01745329);
    c.w = std::clamp((int)std::lround(warm / 0.03 * 100), -100, 100);
  }
  if (strong > 0) {
    int best = 0;
    double most = -1;
    for (int i = 0; i < 36; ++i) {  // three neighbours together, so a colour on the border of two counts once
      const double s = hue[(i + 35) % 36] * 0.6 + hue[i] + hue[(i + 1) % 36] * 0.6;
      if (s > most) { most = s; best = i; }
    }
    c.a = (best * 10 + 5) % 360;
    const double C = hueC[best] / std::max(1e-9, hue[best]);
    c.k = std::clamp((int)std::lround(35 + C / 0.2 * 60), 35, 95);
  } else {
    c.k = 40;
    c.x = kGroundInk;  // no colour in it at all: no colour in the accent either
  }
  out = c;
  return true;
}

// ---- the page

namespace {

SkPaint fillOf(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint penOf(SkColor c, float w = 1) { SkPaint p = fillOf(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }

// one saved theme: its panel and its accent, and its name
class ThemeChip : public View {
 public:
  ThemeChip(Prefs& p, std::string id, std::string name, bool own) : fP(p), fId(std::move(id)), fName(std::move(name)), fOwn(own) {
    row().alignItems(1);
    height(26);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 32);
    YGNodeStyleSetPadding(node(), YGEdgeRight, 9);
    shrink(0);
    cursor = Cursor::Point;
    const Theme t = makeTheme(themeCodeOf(fId));
    fPanel = t.panel;
    fGround = t.bg;
    fAccent = t.accent;
    add<Label>(fName, 2, Label::Ink)->oneLine();
  }
  bool canFocus() const override { return true; }
  bool enterPresses() const override { return true; }
  std::string describe() const override { return "Theme " + fName; }
  std::string hintAt(SkPoint) const override { return fName + " · click to use it" + (fOwn ? ", right-click to rename or delete it" : ""); }
  void setOn(bool on) { if (on != fOn) { fOn = on; invalidate(); } }
  const std::string& id() const { return fId; }
  void hoverChanged() override { invalidate(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    const float r = t.radius + 1;
    c->drawRRect(SkRRect::MakeRectXY(b, r, r), fillOf(hovered() ? t.btnTopHi : t.strip));
    if (fOn) c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.75f, 0.75f), r, r), penOf(t.accent, 1.5f));
    const SkRect s = SkRect::MakeXYWH(7, b.centerY() - 7, 18, 14);
    c->drawRect(s, fillOf(fGround));
    c->drawRect(SkRect::MakeLTRB(s.left(), s.top(), s.left() + 11, s.bottom()), fillOf(fPanel));
    c->drawRect(SkRect::MakeLTRB(s.left() + 11, s.top(), s.right(), s.bottom()), fillOf(fAccent));
    c->drawRect(s.makeInset(0.5f, 0.5f), penOf(withAlpha(t.ink, 0.25f)));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) { fDown = true; return true; }
    if (e.kind != PointerEvent::Up || !std::exchange(fDown, false)) return false;
    if (!bounds().contains(p.x(), p.y())) return true;
    const SkRect w = winRect();
    if (e.button == 1) menu({w.left() + p.x(), w.top() + p.y()});
    else wear();
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter && e.key != Key::Space) return false;
    wear();
    return true;
  }

 private:
  void wear() { if (fP.text("look.theme") != fId) fP.set("look.theme", Json(fId)); }
  void menu(SkPoint at) {
    Prefs* p = &fP;
    Window* w = window();
    const std::string id = fId, name = fName;
    std::vector<ui::MenuItem> m;
    auto item = [&](const char* label, std::function<void()> run) { ui::MenuItem i; i.label = label; i.run = std::move(run); m.push_back(std::move(i)); };
    item("Copy its code", [w, id] { w->host().setClipboardText(printThemeCode(themeCodeOf(id))); w->notify("Theme code copied", 1); });
    if (fOwn) {
      item("Rename…", [p, w, id, name] {
        askText(*w, "Name of the theme", name, [p, id, name](const std::string& n) {
          if (n.empty() || n == name) return;
          removeOwnTheme(*p, name);
          saveOwnTheme(*p, n, themeCodeOf(id));
        });
      });
      item("Delete", [p, name] { removeOwnTheme(*p, name); });
      m.back().danger = true;
    }
    openMenu(*w, std::move(m), at);
  }
  Prefs& fP;
  std::string fId, fName;
  bool fOwn, fOn = false, fDown = false;
  SkColor fPanel, fGround, fAccent;
};

// One of the five sliders. Its bar runs smoothly from one end of what it does to the other, and its handle is a window onto
// the bar: a light frame with a dark line around it, seen on every colour in every theme, with the picked place inside.
class ThemeSlider : public View {
 public:
  enum Kind { Bright, Contrast, Warm, Colour, Accent };
  ThemeSlider(Kind k, std::string name, std::string hint, std::function<ThemeCode()> get, std::function<void(ThemeCode)> set, std::function<ThemeCode()> back)
      : fKind(k), fName(std::move(name)), fHint(std::move(hint)), fGet(std::move(get)), fSet(std::move(set)), fBack(std::move(back)) {
    height(26);
    cursor = Cursor::Point;
  }
  static int lo(Kind k) { return k == Warm ? -100 : 0; }
  static int hi(Kind k) { return k == Accent ? 360 : 100; }
  static int& part(ThemeCode& c, Kind k) { return k == Bright ? c.b : k == Contrast ? c.c : k == Warm ? c.w : k == Colour ? c.k : c.a; }
  int value() const { ThemeCode c = fGet(); return part(c, fKind); }
  void setValue(int v) {
    ThemeCode c = fGet();
    v = std::clamp(v, lo(fKind), hi(fKind));
    if (part(c, fKind) == v && !(fKind == Accent && c.x == kGroundInk)) return;
    part(c, fKind) = v;
    if (fKind == Accent && c.x == kGroundInk) c.x = kGroundPlain;  // an accent without colour gets one
    fSet(c);
  }
  bool canFocus() const override { return true; }
  std::string describe() const override { return "Theme slider " + fName; }
  std::string hintAt(SkPoint) const override { return fName + " · " + fHint + ". Double-click puts it back"; }
  void hoverChanged() override { invalidate(); }
  SkRect bar() const { const SkRect b = bounds(); return SkRect::MakeLTRB(84, b.centerY() - 5, b.right() - 46, b.centerY() + 5); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds(), r = bar();
    lookText(c, x, fName, 0, b.centerY() + 4, 12, t.ink, 80);
    const ThemeCode now = fGet();
    const float rad = ctlCorner(3);
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(r, rad, rad), true);
    if (fKind == Contrast) {  // two halves that are one grey at the left and white on black at the right
      ramp(c, SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.centerY()), r, now, 1);
      ramp(c, SkRect::MakeLTRB(r.left(), r.centerY(), r.right(), r.bottom()), r, now, -1);
    } else {
      ramp(c, r, r, now, 0);
    }
    c->restore();
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), penOf(withAlpha(t.ink, hovered() || fDrag ? 0.5f : 0.22f)));
    // a mark under the bar: the middle of Warmth, and where Brightness turns from a dark theme to a light one
    if (fKind == Warm || fKind == Bright) {
      const float mx = placeOf(fKind == Warm ? 0.f : 54.5f);
      c->drawRect(SkRect::MakeLTRB(mx - 0.5f, r.bottom() + 2, mx + 0.5f, r.bottom() + 5), fillOf(t.lab));
    }

    ThemeCode at = now;
    const float px = placeOf((float)part(at, fKind)), k = (px - r.left()) / r.width();
    const SkRect knob = SkRect::MakeLTRB(px - kHalf, r.centerY() - 9, px + kHalf, r.centerY() + 9), in = knob.makeInset(2, 2);
    const float kr = ctlCorner(4);
    c->drawRRect(SkRRect::MakeRectXY(knob.makeOutset(1, 1), kr + 1, kr + 1), fillOf(SkColorSetRGB(16, 16, 18)));  // colour: with the white frame it stands out from every colour of the bars
    c->drawRRect(SkRRect::MakeRectXY(knob, kr, kr), fillOf(SK_ColorWHITE));
    if (fKind == Contrast) {
      c->drawRect(SkRect::MakeLTRB(in.left(), in.top(), in.right(), in.centerY()), fillOf(shown(k, now, 1)));
      c->drawRect(SkRect::MakeLTRB(in.left(), in.centerY(), in.right(), in.bottom()), fillOf(shown(k, now, -1)));
    } else {
      c->drawRect(in, fillOf(fKind == Accent && now.x == kGroundInk ? fromOklch(0.6f, 0, 0) : shown(k, now, 0)));
    }
    const int num = part(at, fKind);
    const std::string s = fKind == Accent ? (now.x == kGroundInk ? std::string("none") : std::to_string(num) + "°") : (fKind == Warm && num > 0 ? "+" : "") + std::to_string(num);
    lookText(c, x, s, b.right() - 38, b.centerY() + 4, 12, hovered() || fDrag ? t.ink : t.lab, 38);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const SkRect r = bar();
    auto at = [&] { setValue(lo(fKind) + (int)std::lround(std::clamp((p.x() - r.left() - kHalf) / (r.width() - 2 * kHalf), 0.f, 1.f) * (float)(hi(fKind) - lo(fKind)))); };
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0 || p.x() < r.left() - 6 || p.x() > r.right() + 6) return false;
      if (e.clicks == 2) { ThemeCode c = fBack(); setValue(part(c, fKind)); return true; }
      fDrag = true;
      at();
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag) { at(); return true; }
    if (e.kind == PointerEvent::Up) { fDrag = false; invalidate(); return true; }
    return false;
  }
  bool key(const KeyEvent& e) override {
    const int by = e.mods & kShift ? 10 : 1;
    if (e.key == Key::Left || e.key == Key::Down) { setValue(value() - by); return true; }
    if (e.key == Key::Right || e.key == Key::Up) { setValue(value() + by); return true; }
    return false;
  }

 private:
  static constexpr float kHalf = 6;  // half a handle: it stays inside the bar at both ends
  float placeOf(float v) const {
    const SkRect r = bar();
    return r.left() + kHalf + (r.width() - 2 * kHalf) * (v - (float)lo(fKind)) / (float)(hi(fKind) - lo(fKind));
  }
  // what the bar shows at k (0..1): steps the eye sees as even. half: the lighter (1) or darker (-1) half of Contrast
  SkColor shown(float k, const ThemeCode& now, int half) const {
    switch (fKind) {
      case Bright: return fromOklch(0.1f + 0.87f * k, 0, 0);
      case Contrast: return fromOklch(half > 0 ? 0.5f + 0.46f * k : 0.5f - 0.38f * k, 0, 0);
      case Warm: return fromOklch(0.68f, std::fabs(k - 0.5f) * 0.18f, k < 0.5f ? 255.f : 70.f);
      case Colour: return fromOklch(0.68f, 0.14f * k, (float)now.a);
      default: return fromOklch(0.72f, 0.115f, 360 * std::clamp((k * bar().width() - kHalf) / (bar().width() - 2 * kHalf), 0.f, 1.f));
    }
  }
  void ramp(SkCanvas* c, const SkRect& on, const SkRect& r, const ThemeCode& now, int half) const {
    constexpr int n = 25;
    SkColor cs[n];
    for (int i = 0; i < n; ++i) cs[i] = shown((float)i / (n - 1), now, half);
    const SkPoint ends[2] = {{r.left(), 0}, {r.right(), 0}};
    SkPaint p;
    p.setShader(SkGradientShader::MakeLinear(ends, cs, nullptr, n, SkTileMode::kClamp));
    c->drawRect(on, p);
  }
  Kind fKind;
  std::string fName, fHint;
  std::function<ThemeCode()> fGet;
  std::function<void(ThemeCode)> fSet;
  std::function<ThemeCode()> fBack;
  bool fDrag = false;
};

class ThemePage;
ThemePage* gPage = nullptr;  // the one that is open
class ThemePage : public View {
 public:
  ThemePage(Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) : fP(p), fWas(p.text("look.theme")), fBase(fWas) {
    gap(14);
    // ---- the saved themes
    View* saved = add<View>();
    saved->gap(7);
    lookHead(saved, "Theme", [&p] { return themeName(p, p.text("look.theme")); }, true);
    fChips = saved->add<View>();
    fChips->gap(7);
    fillChips();

    // ---- the five sliders
    View* own = add<View>();
    own->gap(4);
    lookHead(own, "Make it yours", [] { return std::string("The whole app follows while you drag"); }, true);
    auto get = [this] { return themeCodeOf(fP.text("look.theme")); };
    auto set = [this](ThemeCode c) {
      fMine = true;  // the sliders keep the saved theme they started from: its places are where a double-click goes back to
      fP.set("look.theme", Json(printThemeCode(c)));
      fMine = false;
    };
    auto back = [this] { return themeCodeOf(fBase); };
    View* rows = own->add<View>();
    rows->gap(2);
    using S = ThemeSlider;
    const struct { S::Kind k; const char* name; const char* hint; } five[] = {
        {S::Bright, "Brightness", "from black to paper. The right half makes a light theme"},
        {S::Contrast, "Contrast", "how far panels, lines and writing stand apart"},
        {S::Warm, "Warmth", "greys with a hint of blue at the left, of amber at the right"},
        {S::Colour, "Colour", "how vivid the track colours are. 100 shows them as they are in the song"},
        {S::Accent, "Accent", "the one colour of values and lit buttons"}};
    for (auto& f : five) fSliders.push_back(rows->add<S>(f.k, f.name, f.hint, get, set, back));

    // ---- the code, to share and to keep
    View* code = own->add<View>();
    code->row().wrap().alignItems(1).gap(7);
    YGNodeStyleSetPadding(code->node(), YGEdgeTop, 6);
    View* label = code->add<View>();
    label->width(77).shrink(0);
    label->add<Label>("Theme code", 2, Label::Ink)->oneLine();
    fCode = code->add<TextField>("", "Theme code", 190.f);
    fCode->onEnter = [this](const std::string&) { apply(); };
    fCode->tip = "All of a theme in one line. Send it to someone, or put one here and press Apply";
    auto button = [&](const char* name, std::function<void()> run, const char* tip) {
      Button* b = code->add<Button>(name, std::move(run));
      b->padding(3, 9);
      b->shrink(0);
      b->tip = tip;
      return b;
    };
    button("Apply", [this] { apply(); }, "Use the theme of this code");
    button("Copy", [this] {
      window()->host().setClipboardText(printThemeCode(themeCodeOf(fP.text("look.theme"))));
      window()->notify("Theme code copied", 1);
    }, "Copy the code of the theme you see");
    button("Save as…", [this] { saveAs(); }, "Keep these sliders as a theme of your own");
    fBack = button("Undo changes", [this] { fP.set("look.theme", Json(fWas)); }, "The theme from before you opened this page");

    // ---- what is laid over a theme, and when it changes by itself
    View* two = add<View>();
    two->row().wrap().gap(18);
    auto col = [&](float need) {
      View* v = two->add<View>();
      v->gap(14).grow(1).shrink(1);
      YGNodeStyleSetFlexBasis(v->node(), need);
      YGNodeStyleSetMinWidth(v->node(), need);
      return v;
    };
    addStripSection(col(300), "look", "Changes by itself", {"look.follow", "look.dayTheme", "look.nightTheme", "look.stageLive"}, p, addRow);
    addStripSection(col(260), "look", "Colours", {"look.safe", "look.accentTrack", "look.recolourTracks", "theme.fromPicture"}, p, addRow);
    addGlassSection(this, p);

    fObs = p.observe([this](const std::string& id) {
      if (id == "look.ownThemes") fStale = true;
      if (id == "look.theme" || id == "look.ownThemes") {
        if (id == "look.theme" && !fMine) fBase = fP.text("look.theme");
        sync();
      }
      if (fStale) animate();  // a chip's own menu may have asked for it: the chips are made again on the next frame
      if (id.rfind("look.", 0) == 0) invalidate();
    });
    sync();
    gPage = this;
  }
  ~ThemePage() override {
    fP.unobserve(fObs);
    if (gPage == this) gPage = nullptr;
  }
  std::string describe() const override { return "Theme: " + themeName(fP, fP.text("look.theme")); }
  bool tick(double) override {
    if (std::exchange(fStale, false)) { fillChips(); sync(); }
    return false;
  }

 private:
  void fillChips() {
    fChips->clearChildren();
    fAll.clear();
    auto group = [&](const char* title) {
      View* line = fChips->add<View>();
      line->gap(4);
      if (*title) line->add<Label>(title, 1, Label::Mut)->oneLine();
      View* r = line->add<View>();
      r->row().wrap().gap(5);
      return r;
    };
    auto builtIn = [&](View* to, int g) {
      for (auto& s : builtInThemes()) if (s.group == g) fAll.push_back(to->add<ThemeChip>(fP, s.id, s.name, false));
    };
    builtIn(group(""), 0);
    if (const auto mine = ownThemes(fP); !mine.empty()) {
      View* r = group("Your own");
      for (auto& o : mine) fAll.push_back(r->add<ThemeChip>(fP, o.code, o.name, true));
    }
    builtIn(group("Like other software"), 1);
    int& open = fP.run["settings.moreThemes"];
    const SavedTheme* now = builtInTheme(fP.text("look.theme"));
    if (open || (now && now->group == 2)) {
      builtIn(group("More"), 2);
    } else {
      View* r = group("");
      Button* b = r->add<Button>("More themes…", [this] { fP.run["settings.moreThemes"] = 1; fStale = true; animate(); });
      b->padding(3, 9);
      b->tip = "The colours of the themes Fortuan had before";
    }
  }
  void sync() {
    const std::string now = fP.text("look.theme");
    const ThemeCode c = themeCodeOf(now);
    const std::string code = printThemeCode(c);
    bool byId = false;
    for (ThemeChip* k : fAll) byId |= k->id() == now;
    for (ThemeChip* k : fAll) k->setOn(byId ? k->id() == now : printThemeCode(themeCodeOf(k->id())) == code);
    for (ThemeSlider* s : fSliders) s->invalidate();
    if (fCode->value() != code && !(window() && window()->focused() == fCode)) fCode->setValue(code);
    fBack->setEnabled(now != fWas);
    invalidate();
  }
  void apply() {
    ThemeCode c;
    if (!parseThemeCode(fCode->value(), c)) {
      window()->notify("That is no theme code. One looks like FT-22.50.0.100.262", 2);
      return;
    }
    window()->focus(nullptr);
    fP.set("look.theme", Json(printThemeCode(c)));
    sync();
  }
  void saveAs() {
    std::string name;
    for (auto& o : ownThemes(fP)) if (o.code == fBase) name = o.name;  // changed from one of the own: its name is offered, to replace it
    Prefs* p = &fP;
    const ThemeCode c = themeCodeOf(fP.text("look.theme"));
    askText(*window(), "Name of the theme", name, [p, c](const std::string& n) {
      if (n.empty()) return;
      saveOwnTheme(*p, n, c);
      p->set("look.theme", Json(printThemeCode(c)));
    });
  }
  Prefs& fP;
  std::string fWas, fBase;  // the theme when the page opened; the saved theme the sliders started from
  bool fMine = false, fStale = false;
  View* fChips = nullptr;
  std::vector<ThemeChip*> fAll;
  std::vector<ThemeSlider*> fSliders;
  TextField* fCode = nullptr;
  Button* fBack = nullptr;
  int fObs = 0;
};

}  // namespace

bool onThemePage(SkPoint at) { return gPage && gPage->window() && gPage->winRect().contains(at.x(), at.y()); }
void addThemePage(View* page, Prefs& p, const std::function<View*(View*, const SettingRow&)>& addRow) { page->add<ThemePage>(p, addRow); }

}  // namespace fn::frame
