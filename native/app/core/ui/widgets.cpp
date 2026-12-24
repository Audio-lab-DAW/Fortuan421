// Fortuan Native (task NUI stage 4): see widgets.h.
#include "core/ui/widgets.h"
#include "core/ui/materials.h"
#include "core/ui/menu_icons.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <cstdlib>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "yoga/Yoga.h"
#include "core/safe_text.h"

namespace fn::ui {
using skia::textlayout::Paragraph;

// ======================================================================= helpers

static SkPaint fill(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
static SkPaint stroke(SkColor c, float w) {
  SkPaint p = fill(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  return p;
}
static float fsOf(const Theme& t, int s) { return s <= 1 ? t.fs1 : s == 2 ? t.fs2 : s == 3 ? t.fs3 : t.fs4; }

// the page's `button` face: vertical gradient, 1px dark border, a light line inside the top edge
// task WLP (Ilja, 22 Dec 2026: "everything looks more alike, flat, the same type of design"): the one face of every button
// in the app. One flat colour, a hairline, the same corners; no gradient and no bevel. On = the colour itself, quieter.
void flatFace(SkCanvas* c, const Theme& t, const SkRect& r, const Face& f) {
  const float rad = f.radius < 0 ? t.radius + 1 : f.radius;
  const SkColor idle = mix(t.btnTop, t.btnBot, 0.5f);
  SkColor col = f.on ? mix(f.onColor ? f.onColor : t.onTop, t.btnBot, t.light ? 0.95f : f.lamp ? 0.92f : 0.6f) : idle;
  if (f.down) col = mix(col, SK_ColorBLACK, 0.85f);
  else if (f.hot) col = mix(col, SK_ColorWHITE, 0.93f);
  SkPaint p = fill(col);
  if (f.dim) p.setAlphaf(0.5f);
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), p);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), stroke(withAlpha(t.light ? SK_ColorBLACK : SK_ColorWHITE, f.on ? 0.2f : 0.09f), 1));
}

// value and text boxes: the theme's sunk-in screen colour on dark themes, a light well on light ones
static SkColor typingEdge(const Theme& t) { return mix(t.ink, t.line, 0.5f); }  // the box being typed in (Ilja, 23 Dec 2026: no blue boxes)
static SkColor fieldBg(const Theme& t) { return t.light ? mix(0xffffffff, t.panel2, 0.7f) : t.display; }

// UTF-8 byte index <-> UTF-16 unit index (Skia paragraph positions are UTF-16)
static size_t u8to16(const std::string& s, size_t i8) {
  size_t n = 0;
  for (size_t i = 0; i < i8 && i < s.size();) {
    unsigned char ch = (unsigned char)s[i];
    size_t len = ch < 0x80 ? 1 : ch < 0xE0 ? 2 : ch < 0xF0 ? 3 : 4;
    n += len == 4 ? 2 : 1;
    i += len;
  }
  return n;
}
static size_t u16to8(const std::string& s, size_t i16) {
  size_t n = 0, i = 0;
  while (i < s.size() && n < i16) {
    unsigned char ch = (unsigned char)s[i];
    size_t len = ch < 0x80 ? 1 : ch < 0xE0 ? 2 : ch < 0xF0 ? 3 : 4;
    n += len == 4 ? 2 : 1;
    i += len;
  }
  return std::min(i, s.size());
}
static size_t prevChar(const std::string& s, size_t i) {
  if (!i) return 0;
  --i;
  while (i > 0 && ((unsigned char)s[i] & 0xC0) == 0x80) --i;
  return i;
}
static size_t nextChar(const std::string& s, size_t i) {
  if (i >= s.size()) return s.size();
  ++i;
  while (i < s.size() && ((unsigned char)s[i] & 0xC0) == 0x80) ++i;
  return i;
}
static size_t wordLeft(const std::string& s, size_t i) {
  while (i > 0 && s[i - 1] == ' ') --i;
  while (i > 0 && s[i - 1] != ' ') --i;
  return i;
}
static size_t wordRight(const std::string& s, size_t i) {
  while (i < s.size() && s[i] == ' ') ++i;
  while (i < s.size() && s[i] != ' ') ++i;
  return i;
}

// ======================================================================= Label

Label::Label(std::string text, int size, Role role, int weight) : fText(std::move(text)), fSize(size), fWeight(weight), fRole(role) {
  setMeasured();
  YGNodeSetNodeType(node(), YGNodeTypeText);  // task CTX: rounding to device pixels never makes a text box narrower than its text
  outset = 1;
}

int Label::lineCount() const { return fP ? (int)fP->lineNumber() : 0; }
bool Label::cut() const { return fP && fP->didExceedMaxLines(); }

void Label::setText(const std::string& t) {
  if (t == fText) return;
  invalidate();
  fText = t;
  fP.reset();
  relayout();
}

void Label::build(const Ctx* x, float w) {
  const Window* win = window();
  if (!win) return;
  const Theme& t = win->theme();
  TextStyle st;
  st.size = fsOf(t, fSize);
  st.weight = fWeight;
  st.mono = fMono;
  st.typewriter = fTable;
  st.align = fAlign;
  st.maxLines = fMax;
  st.color = colorFn ? colorFn(t) : fRole == Ink ? t.ink : fRole == Lab ? t.lab : fRole == Mut ? t.mut : fRole == Dis ? t.dis : fRole == Unit ? t.unit
           : fRole == Accent ? t.accent : fRole == OnAccent ? t.onAccent : fColor;
  if (!enabled()) st.color = t.dis;
  fP = win->text().layout(fText, st, w);
  fPW = w;
}

// lay out for a box of width w. A box may be a fraction of a point narrower than the text (device pixels at 90 %, 125 %...
// interface size, or a width Yoga worked out from the paddings): then the text keeps its own width, or it would lose its
// last letters or break. That holds in both steps, also for a label that lost its layout after it was measured (a new colour).
void Label::fit(const Ctx* x, float w) {
  build(x, w);
  const float own = fP ? fP->getMaxIntrinsicWidth() : 0;
  if (std::ceil(own) > w && own - w < 1) build(x, std::ceil(own));  // rounded up: a cut text reports a little less than it needs
}

SkSize Label::measure(float maxW, bool exact, float, bool) {
  fit(nullptr, maxW);
  if (!fP) return {0, 0};
  const float own = std::ceil(fP->getMaxIntrinsicWidth()), w = exact ? maxW : std::min(maxW, own);
  if (fPW != w && fPW != own) build(nullptr, w);  // lay out again at the width we will paint with
  return {w, std::ceil(fP->getHeight())};
}

void Label::paint(SkCanvas* c, const Ctx& x) {
  // task CTX: the box differs from the measured width by less than a point: keep the measured layout and centre it
  const float w = bounds().width();
  if (!fP || std::fabs(fPW - w) >= 1) fit(&x, w);
  if (fP) fP->paint(c, (w - fPW) / 2, std::round((bounds().height() - fP->getHeight()) / 2));
}

// ======================================================================= Box

void Box::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  SkColor col = fFill == Panel ? t.panel : fFill == Panel2 ? t.panel2 : fFill == Display ? t.display : fFill == Chrome ? t.chrome
              : fFill == Line ? t.line : 0;
  const float rad = cornerRadius();
  SkRRect rr = SkRRect::MakeRectXY(bounds(), rad, rad);
  if (col) c->drawRRect(rr, fill(col));
  if (fEdge) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad), stroke(t.line, 1));
}

// ======================================================================= Button

Button::Button(std::string text, std::function<void()> click) : onClick(std::move(click)) {
  cursor = Cursor::Point;
  row().alignItems(1).justify(1).padding(3, 9);
  YGNodeStyleSetMinHeight(node(), 26);  // the page's min-height:26px
  fLabel = add<Label>(std::move(text), 2, Label::Custom, 500);
  fLabel->oneLine().center();
  fLabel->colorFn = [this](const Theme& t) { return !enabled() ? t.dis : fOn ? 0xffffffff : t.btnInk; };
}

void Button::paint(SkCanvas* c, const Ctx& x) {
  Lit lit(this, c, x);
  const bool lamp = fOn && enabled();
  if (lamp) lit.lamp(bounds(), x.th.onTop);
  lit.ready();
  if (lamp && Lit::kGlow > 0 && LightEngine::power > 0) {  // the glow (off since 24 Dec 2026) falls between the buttons next to it, not over them
    c->save();
    if (parent())
      for (auto& k : parent()->children())
        if (k.get() != this && !k->hidden()) {
          SkRect r = k->frame().makeOffset(-frame().x(), -frame().y());
          if (SkRect::Intersects(r, bounds().makeOutset(Lit::kHalo, Lit::kHalo)) && !r.contains(bounds())) c->clipRect(r, SkClipOp::kDifference);
        }
    lit.halo(bounds().makeOutset(Lit::kHalo, Lit::kHalo));
    c->restore();
  }
  lit.button(bounds(), {fOn, hovered() && enabled(), fPressed && hovered(), !enabled()});
}

void Button::paintOver(SkCanvas* c, const Ctx& x) {
  if (!onRightClick || !menuMark) return;
  const SkRect r = bounds();
  SkPathBuilder b;
  b.moveTo(r.right() - 2, r.bottom() - 6).lineTo(r.right() - 2, r.bottom() - 2).lineTo(r.right() - 6, r.bottom() - 2).close();
  c->drawPath(b.detach(), fill(withAlpha(x.th.ink, hovered() ? 0.8f : 0.4f)));
}

static std::string withTip(const std::string& tip, const char* how) { return tip.empty() ? how : tip + " · " + how; }
std::string Dial::hintAt(SkPoint) const { return withTip(tip, "Drag up or down · Shift: fine · Double-click: default"); }
std::string Slider::hintAt(SkPoint) const { return withTip(tip, "Drag · Double-click: default"); }
std::string NumberField::hintAt(SkPoint) const { return fEditing ? "Enter: done · Esc: back" : withTip(tip, "Drag up or down · Shift: fine · Double-click: type"); }

bool Button::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button == 1 && onRightClick) {
    if (e.kind == PointerEvent::Up && bounds().makeOutset(hitPad, hitPad).contains(p.x(), p.y())) onRightClick();
    return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
  }
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) {
    fPressed = true;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up && fPressed) {
    fPressed = false;
    invalidate();
    if (bounds().makeOutset(hitPad, hitPad).contains(p.x(), p.y())) {
      if (fToggles) setOn(!fOn);
      if (onClick) onClick();
    }
    return true;
  }
  if (e.kind == PointerEvent::Move && fPressed) {
    // pressed look follows whether the pointer is still over the button
    bool in = bounds().makeOutset(hitPad, hitPad).contains(p.x(), p.y());
    if (in != hovered()) invalidate();
    return true;
  }
  return false;
}

bool Button::key(const KeyEvent& e) {
  if (e.key == Key::Enter) {
    if (fToggles) setOn(!fOn);
    if (onClick) onClick();
    return true;
  }
  return false;
}

// ======================================================================= Toggle

// A tick box (Ilja, 24 Dec 2026, his pick SW1: a tick box in place of the phone switch, which looked like a mobile app).
// Off: a sunk box with a thin outline. On: filled with the accent, a tick on it. The change is animated on the frame
// clock for 0.12 s: the fill fades in while the tick draws itself, and both go back the same way.
Toggle::Toggle(bool on, std::function<void(bool)> cb) : onChange(std::move(cb)), fOn(on) {
  cursor = Cursor::Point;
  width(kSide).height(kSide).shrink(0);
  hitPad = 4;  // a small box: a press a little beside it counts
  fKnob.jump(on ? 1 : 0);
}

void Toggle::setOn(bool on, bool anim) {
  if (on == fOn) return;
  fOn = on;
  if (anim && window()) {
    fKnob.start(fKnob.at(now()), on ? 1 : 0, now(), 0.12);
    animate();
  } else {
    fKnob.jump(on ? 1 : 0);
  }
  invalidate();
}

bool Toggle::tick(double now) {
  invalidate();
  return fKnob.running(now);
}

void Toggle::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const float k = std::clamp(fKnob.at(x.now), 0.f, 1.f);  // 0 off .. 1 on
  const SkRect r = bounds();
  const float rad = std::min(t.radius, 3.f);  // the corner of marks
  const SkColor off = fieldBg(t), offEdge = mix(t.lab, t.line, hovered() ? 0.75f : 0.4f);
  const SkColor on = hovered() ? mix(t.accentFill, SK_ColorWHITE, 0.88f) : t.accentFill;
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(mix(on, off, k)));
  if (k < 1) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), stroke(withAlpha(offEdge, 1 - k), 1));
  if (k <= 0) return;
  // the tick: two strokes, drawn as far as the change has come
  const float w = r.width(), h = r.height();
  const SkPoint a{r.left() + w * 0.24f, r.top() + h * 0.53f}, b{r.left() + w * 0.43f, r.top() + h * 0.71f}, e{r.left() + w * 0.77f, r.top() + h * 0.30f};
  const float l1 = SkPoint::Distance(a, b), l2 = SkPoint::Distance(b, e), go = (l1 + l2) * k;
  SkPathBuilder pb;
  pb.moveTo(a);
  if (go <= l1) pb.lineTo(a + (b - a) * (go / l1));
  else { pb.lineTo(b); pb.lineTo(b + (e - b) * ((go - l1) / l2)); }
  SkPaint tick = stroke(t.onAccent, 1.8f);
  tick.setStrokeCap(SkPaint::kRound_Cap);
  tick.setStrokeJoin(SkPaint::kRound_Join);
  c->drawPath(pb.detach(), tick);
}

bool Toggle::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) return true;
  if (e.kind == PointerEvent::Up) {
    if (bounds().makeOutset(4, 4).contains(p.x(), p.y())) {
      setOn(!fOn);
      if (onChange) onChange(fOn);
    }
    return true;
  }
  return false;
}

bool Toggle::key(const KeyEvent& e) {
  if (e.key != Key::Enter) return false;
  setOn(!fOn);
  if (onChange) onChange(fOn);
  return true;
}

// ======================================================================= ValueView, Dial, Slider

void ValueView::setValue(float v, bool notify) {
  v = std::clamp(v, 0.f, 1.f);
  if (v == fV) return;
  fV = v;
  invalidate();
  valueChanged();
  if (onLook) onLook();
  if (notify && onChange) onChange(fV);
}

bool ValueView::key(const KeyEvent& e) {
  float st = (e.mods & kShift) ? 0.01f : 0.05f;
  if (e.key == Key::Up || e.key == Key::Right) { setValue(fV + st, true); return true; }
  if (e.key == Key::Down || e.key == Key::Left) { setValue(fV - st, true); return true; }
  if (e.key == Key::Home) { setValue(0, true); return true; }
  if (e.key == Key::End) { setValue(1, true); return true; }
  if (e.key == Key::Delete || e.key == Key::Backspace) { setValue(defaultValue, true); return true; }
  return false;
}

Dial::Dial(std::string name, float size) : fSize(size) {
  cursor = Cursor::SizeV;
  alignItems(1).padding(0, 2);
  YGNodeStyleSetPadding(node(), YGEdgeTop, size + 4);
  minWidth(bar() ? size + 8 : size + 16);  // a bar dial of size + 8 stands in the room of an old dial
  fName = add<Label>(std::move(name), 1, Label::Lab, 500);
  fValue = add<Label>("", 1, Label::Ink);
  fValue->mono();
  fName->oneLine().center();
  fValue->oneLine().center();
  fValue->setHidden(bar());  // a bar dial writes its number inside the ring
  refresh();
}

bool Dial::lamps = true;

void Dial::setStyle(Style st) {
  if (st == fStyle) return;
  fStyle = st;
  fValue->setHidden(bar());
  relayout();
  invalidate();
}

const std::string& Dial::read() const { return fValue->text(); }

void Dial::setName(const std::string& n) { fName->setText(n); }

void Dial::refresh() {
  std::string s;
  if (format) {
    s = format(shown());
  } else {
    char b[32];
    std::snprintf(b, sizeof b, "%d %%", (int)std::lround(shown() * 100));
    s = b;
  }
  fValue->setText(s);
}

// ---- the change while it is turned
bool Dial::turnNumber = true;
std::string Dial::change(const std::string& from, const std::string& to) {
  struct Num { bool ok = false; double v = 0; int dec = 0; std::string unit; };
  auto read = [](std::string s) {  // the last number and its unit; the real minus sign counts as one
    Num n;
    if (s.size() > 2 && s.compare(s.size() - 2, 2, ":1") == 0) s.resize(s.size() - 2);  // a ratio, 4.0:1
    size_t i = 0;
    while (i < s.size()) {
      if (!std::isdigit((unsigned char)s[i])) { ++i; continue; }
      size_t a = i;
      while (i < s.size() && (std::isdigit((unsigned char)s[i]) || s[i] == '.')) ++i;
      const std::string num = s.substr(a, i - a);
      const size_t dot = num.find('.');
      const bool neg = (a >= 1 && s[a - 1] == '-') || (a >= 3 && s.compare(a - 3, 3, "\xE2\x88\x92") == 0);
      n.ok = true;
      n.v = std::strtod(num.c_str(), nullptr) * (neg ? -1 : 1);
      n.dec = dot == std::string::npos ? 0 : int(num.size() - dot - 1);
      size_t u = i;
      while (u < s.size() && s[u] == ' ') ++u;
      size_t e = u;
      while (e < s.size() && s[e] != ' ' && !std::isdigit((unsigned char)s[e])) ++e;
      n.unit = s.substr(u, e - u);
    }
    if (n.unit == "kHz") { n.v *= 1000; n.unit = "Hz"; }
    return n;
  };
  const Num a = read(from), b = read(to);
  if (!a.ok || !b.ok) return "";
  double va = a.v, vb = b.v;
  int dec = std::min(2, b.dec);
  if (a.unit != b.unit) {  // from milliseconds to seconds or back
    if (a.unit == "ms" && b.unit == "s") va /= 1000;
    else if (a.unit == "s" && b.unit == "ms") va *= 1000;
    else return "";
  }
  if (va == 0) return "";  // from zero the change is the value itself: the same number is not written twice
  const double d = vb - va, q = std::fabs(d);
  if (b.unit == "Hz") dec = 0;
  const std::string sign = q < std::pow(10, -dec) / 2 ? "\xC2\xB1" : d < 0 ? "\xE2\x88\x92" : "+";
  char t[32];
  if (b.unit == "Hz" && q >= 1000) std::snprintf(t, sizeof t, "%.*fk", q >= 10000 ? 0 : 1, q / 1000);
  else std::snprintf(t, sizeof t, "%.*f", dec, q);
  return sign + t;
}

void Dial::valueChanged() {
  refresh();
  if (!fDragging) return;
  if (!fTurning) {
    fTurning = true;
    fTurnT = now();
  }
  fTurned = change(fFrom, fValue->text());
  // the ticks go by 240 points over the whole travel; a dial with states moves one tick (4 points) for each state
  fTickLeft = std::clamp(fTickLeft + (fV - fTickV) * (steps > 1 ? 4.f * (steps - 1) : 240.f), -36.f, 36.f);
  fTickV = fV;
  animate();
}
void Dial::turnStart() {
  fFrom = fValue->text();
  fTurned.clear();
  fTickV = fV;
  fTickLeft = 0;
}

bool Dial::tick(double t) {
  const float dt = (float)std::clamp(t - fTurnT, 0.0, 0.064), frames = dt * 60;
  fTurnT = t;
  const float to = fTurning ? 1.f : 0.f;
  if (Tween::instant) fTurn = to;
  else fTurn = to > fTurn ? std::min(to, fTurn + dt / 0.22f) : std::max(to, fTurn - dt / 0.16f);
  const float step = std::fabs(fTickLeft) < 0.05f || Tween::instant ? fTickLeft : std::clamp(fTickLeft * (1 - std::pow(0.78f, frames)), -3 * frames, 3 * frames);
  fTickLeft -= step;
  fTickAt = std::fmod(fTickAt + step, 16.f);
  invalidate();
  return fTurn != to || fTickLeft != 0;
}

void Dial::paintTurn(SkCanvas* c, const Ctx& x, float cx, float cy, float r) {
  if (fTurn <= 0) return;
  const Theme& t = x.th;
  if (!fTurned.empty() && turnNumber) {  // it pops up inside the ring, a little too far and back
    const float k = fTurn - 1, pop = fTurning ? 1 + 2.7f * k * k * k + 1.7f * k * k : fTurn;
    SkFont f = x.text.ui();
    f.setEmbolden(true);
    f.setSize(std::clamp(r * 0.56f, 7.f, 11.f));
    const float w = utf8::width(f, fTurned), room = 2 * r - 8;
    if (w > room) f.setSize(f.getSize() * room / w);
    const float fw = std::min(w, room);
    c->save();
    c->translate(cx, cy + 3 * (1 - fTurn));
    c->scale(0.7f + 0.3f * pop, 0.7f + 0.3f * pop);
    utf8::draw(c, fTurned, -fw / 2, f.getSize() * 0.36f, f, fill(withAlpha(t.ink, 0.9f * fTurn)));
    c->restore();
  }
  const float y = bounds().height() - 2.6f;  // under the value: 52 points wide, fading out at both ends
  for (float px = -26 + std::fmod(std::fmod(-fTickAt, 4.f) + 4.f, 4.f); px <= 26; px += 4) {
    const bool tall = std::fabs(std::remainder(px + fTickAt, 16.f)) < 0.5f;
    const float edge = std::clamp((26 - std::fabs(px)) / 11.4f, 0.f, 1.f);
    c->drawRect(SkRect::MakeXYWH(cx + px - 0.6f, y, 1.2f, tall ? 2.4f : 1.2f), fill(withAlpha(t.ink, (tall ? 0.46f : 0.24f) * edge * fTurn)));
  }
}

void Dial::setLook(const DialLook& l) {
  const bool same = l.lane == fLook.lane && l.on == fLook.on && l.mod == fLook.mod && l.live == fLook.live && l.color == fLook.color &&
                    std::fabs(l.lo - fLook.lo) < 0.002f && std::fabs(l.hi - fLook.hi) < 0.002f && std::fabs(l.now - fLook.now) < 0.004f &&
                    l.wave == fLook.wave && l.shown == fLook.shown;
  const bool moved = l.lane != fLook.lane || l.on != fLook.on || (l.lane && l.on && std::fabs(l.v - fLook.v) >= 0.003f);
  if (same && !moved) return;
  const float v = fLook.v;
  fLook = l;
  if (!moved) fLook.v = v;
  if (moved && !fDragging) refresh();
  invalidate(SkRect::MakeLTRB(0, 0, bounds().width(), fSize + 4));  // the dial, not its name
}

bool Dial::key(const KeyEvent& e) {
  if (e.down) takeShown();
  if (steps > 1 && e.down) {  // one state for each press
    const int d = e.key == Key::Up || e.key == Key::Right ? 1 : e.key == Key::Down || e.key == Key::Left ? -1 : 0;
    if (d) { setValue(snapped(fV + (float)d / (steps - 1)), true); return true; }
  }
  return ValueView::key(e);
}

void Dial::paint(SkCanvas* c, const Ctx& x) {
  if (bar()) paintBar(c, x);
  else paintOld(c, x);
}

// The bar dial (Ilja's picks, 22 Dec 2026): a slim bar that fills as far as it is turned, a white line where it stands,
// the number inside. What differs by the dial's job: both ways from the top (bipolar), pieces (steps), a full ring with
// only the line (endless), the rest lit grey (dryWet). It shines into the light engine from the lit part of its bar.
void Dial::paintBar(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const float V = shown(), S = fSize;
  const float cx = bounds().width() / 2, cy = 2 + S / 2, R = S / 2 - 1.5f;
  const bool quiet = fStyle == Quiet, on = enabled();
  const float bw = quiet ? 4.6f : 3.6f, rm = R - bw / 2;
  const SkRect oval = SkRect::MakeLTRB(cx - rm, cy - rm, cx + rm, cy + rm);
  const SkColor acc = on ? (color ? color : t.accent) : t.dis;
  const SkColor lit = quiet ? ui::mix(acc, t.line, 0.5f) : acc;
  SkColor track = dryWet ? ui::mix(t.mut, t.line, 0.5f) : quiet ? ui::mix(t.line, t.panel, 0.55f) : t.line;
  if (hovered() || fDragging) track = shade(track, 0.07f);
  const int seg = !endless && steps >= 2 && steps <= 16 ? (pick ? steps : steps - 1) : 0;
  const float piece = seg ? 270.f / seg : 0;
  const int state = steps > 1 ? (int)std::lround(V * (steps - 1)) : 0;
  // where the lit part of the bar begins and ends, in degrees (135 = bottom left, clockwise)
  float l0 = bipolar ? 270 : 135, l1 = 135 + 270 * V, at = l1;
  if (seg && pick) { l0 = 135 + state * piece; l1 = l0 + piece; at = (l0 + l1) / 2; }
  if (endless) { at = -90 + 360 * V; l0 = at - 12; l1 = at + 12; }
  const float lo = std::min(l0, l1), hi = std::max(l0, l1);

  // its light: six lamps along the travel, each as bright as its part of the bar is lit, so a dial at 10 % shines
  // only from the bottom left and a full one all the way round. Four brightness steps: the light is redrawn 24 times
  // over the whole travel, not on every frame of a turn.
  {
    Lit L(this, c, x);
    if (lamps && on && !quiet) {
      const float hs = bw / 2 + 1;
      for (int k = 0; k < (endless ? 8 : 6); ++k) {
        const float s0 = (endless ? -90.f : 135.f) + 45 * k, s1 = s0 + 45;
        float f = (std::min(hi, s1) - std::max(lo, s0)) / 45;
        if (endless && f <= 0) f = (std::min(hi, s1 + 360) - std::max(lo, s0 + 360)) / 45, f = std::max(f, (std::min(hi, s1 - 360) - std::max(lo, s0 - 360)) / 45);
        if (f < 0.1f) continue;
        const float q = std::ceil(std::min(f, 1.f) * 4) / 4, a = (s0 + s1) / 2 * 3.14159265f / 180;
        const SkPoint p{cx + std::cos(a) * rm, cy + std::sin(a) * rm};
        L.lamp(SkRect::MakeLTRB(p.x() - hs, p.y() - hs, p.x() + hs, p.y() + hs), ui::mix(lit, SK_ColorBLACK, q));
      }
    }
    L.ready();
    L.halo(bounds());
  }

  SkPaint tp = stroke(track, bw), vp = stroke(lit, bw);
  auto arc = [&](float from, float sweep, const SkPaint& p) { if (sweep > 0.3f) c->drawArc(oval, from, sweep, false, p); };
  if (endless) c->drawCircle(cx, cy, rm, tp);
  else if (seg) for (int i = 0; i < seg; ++i) arc(135 + i * piece + 1.5f, piece - 3, tp);
  else arc(135, 270, tp);
  if (!endless) {
    if (seg && pick) arc(l0 + 1.5f, piece - 3, vp);
    else if (seg) for (int i = 0; i < state; ++i) arc(135 + i * piece + 1.5f, piece - 3, vp);
    else arc(lo, hi - lo, vp);
  }
  auto pt = [&](float deg, float rad) { const float a = deg * 3.14159265f / 180; return SkPoint{cx + std::cos(a) * rad, cy + std::sin(a) * rad}; };
  if (bipolar && !endless) {  // a small mark where the middle is
    SkPaint mk = stroke(t.mut, 1.2f);
    mk.setStrokeCap(SkPaint::kRound_Cap);
    c->drawLine(pt(270, R + 1.1f), pt(270, R + 2.5f), mk);
  }
  if (endless && fTurn > 0) {  // the states show around the ring while it is turned
    const int n = steps > 1 ? std::min(steps, 48) : 24;
    for (int i = 0; i < n; ++i) c->drawLine(pt(-90 + 360.f * i / n, R + 0.9f), pt(-90 + 360.f * i / n, R + 2.3f), stroke(withAlpha(t.ink, 0.4f * fTurn), 1));
  }
  // the line: where it is turned to
  SkPaint pl = stroke(on ? t.ink : t.mut, 1.8f);
  pl.setStrokeCap(SkPaint::kRound_Cap);
  c->drawLine(pt(at, R + 0.5f), pt(at, R - bw - 1.5f), pl);

  // the number inside: the value, under it the unit, or how far it has been turned while the hand turns it
  std::string num = fValue->text(), second;
  if (const size_t sp = num.rfind(' '); sp != std::string::npos && sp + 1 < num.size() && !std::isdigit((unsigned char)num[sp + 1])) {
    second = num.substr(sp + 1);
    num.resize(sp);
  }
  const bool chg = fTurn > 0 && turnNumber && !fTurned.empty();
  if (chg) second = fTurned;
  SkFont nf = x.text.mono();
  nf.setSize(std::clamp(S * 0.215f, 8.f, 13.f));
  const float room = 2 * (R - bw - 2.2f) * (second.empty() ? 0.98f : 0.9f);
  float nw = utf8::width(nf, num);
  if (nw > room && nw > 0) { nf.setSize(std::max(6.f, nf.getSize() * room / nw)); nw = utf8::width(nf, num); }
  const float ns = nf.getSize(), base = second.empty() ? cy + ns * 0.36f : cy + ns * 0.1f;
  utf8::draw(c, num, cx - nw / 2, base, nf, fill(on ? t.ink : t.dis));
  if (!second.empty()) {
    SkFont sf = x.text.ui();
    sf.setSize(std::max(6.5f, ns * 0.72f));
    float sw = utf8::width(sf, second);
    const float sroom = 2 * (R - bw - 2.2f) * 0.74f;
    if (sw > sroom && sw > 0) { sf.setSize(std::max(5.5f, sf.getSize() * sroom / sw)); sw = utf8::width(sf, second); }
    utf8::draw(c, second, cx - sw / 2, base + sf.getSize() + 1.2f, sf, fill(chg ? t.lab : on ? t.unit : t.dis));
  }

  // the opening at the bottom: ticks that scroll while the hand turns it, else the modulators' curve, running
  const float gy = cy + R * 0.82f, hw = R * 0.6f;
  const bool moves = fLook.mod && (fLook.live || fLook.shown);
  const SkColor mc = fLook.color ? fLook.color : t.accent;
  if (fTurn > 0 && !endless) {
    for (float px = -hw + std::fmod(std::fmod(-fTickAt, 4.f) + 4.f, 4.f); px <= hw; px += 4) {
      const bool tall = std::fabs(std::remainder(px + fTickAt, 16.f)) < 0.5f;
      const float edge = std::clamp((hw - std::fabs(px)) / (hw * 0.45f), 0.f, 1.f);
      c->drawRect(SkRect::MakeXYWH(cx + px - 0.6f, gy - (tall ? 1.2f : 0), 1.2f, tall ? 2.4f : 1.2f), fill(withAlpha(t.ink, (tall ? 0.5f : 0.28f) * edge * fTurn)));
    }
  } else if (moves && fLook.wave) {
    const float span = std::max({0.02f, std::fabs(fLook.lo), std::fabs(fLook.hi)}), amp = std::min(2.6f, R * 0.13f);
    SkPathBuilder pb;
    for (int i = 0; i < DialLook::kWave; ++i) {
      const float px = cx - hw + 2 * hw * i / (DialLook::kWave - 1), py = gy - std::clamp(fLook.w[i] / span, -1.f, 1.f) * amp;
      if (i) pb.lineTo(px, py); else pb.moveTo(px, py);
    }
    SkPaint wp = stroke(withAlpha(mc, 0.85f), 1.1f);
    wp.setStrokeJoin(SkPaint::kRound_Join);
    c->drawPath(pb.detach(), wp);
    c->drawCircle(cx, gy - std::clamp(fLook.now / span, -1.f, 1.f) * amp, 1.5f, fill(ui::mix(mc, SK_ColorWHITE, 0.3f)));
  }

  if (fLook.mod) {  // how far the modulators push it: a thin ring outside; where they hold it now: a dot that rides on the bar
    const float a = std::clamp(V + fLook.lo, 0.f, 1.f), b = std::clamp(V + fLook.hi, 0.f, 1.f), rr = R + 1.9f;
    c->drawArc(SkRect::MakeLTRB(cx - rr, cy - rr, cx + rr, cy + rr), 135 + 270 * a, std::max(2.f, 270 * (b - a)), false, stroke(mc, 1.2f));
    if (moves) {
      const SkPoint d = pt(135 + 270 * std::clamp(V + fLook.now, 0.f, 1.f), rm);
      c->drawCircle(d, bw / 2 + 1.5f, fill(withAlpha(SK_ColorBLACK, 0.6f)));
      c->drawCircle(d, bw / 2 + 0.6f, fill(ui::mix(mc, SK_ColorWHITE, 0.45f)));
    }
  }
  if (fLook.lane) {  // automated: a red dot at the top right, hollow while the lane is off
    const SkPoint q{cx + R * 0.86f + 2, cy - R * 0.86f - 1};
    if (fLook.on) c->drawCircle(q, 2.6f, fill(0xffff6b5e));
    else c->drawCircle(q, 2.2f, stroke(t.mut, 1.2f));
  }
}

void Dial::paintOld(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const float V = shown();
  const float cx = bounds().width() / 2, cy = 2 + fSize / 2, r = fSize / 2 - 2;
  SkRect oval = SkRect::MakeLTRB(cx - r, cy - r, cx + r, cy + r);
  // body
  c->drawCircle(cx, cy, r - 3, fill(hovered() || fDragging ? t.btnTopHi : t.btnTop));
  c->drawCircle(cx, cy, r - 3, stroke(t.btnEdge, 1));
  // 270° track and value arc (from 135°)
  SkPaint tr = stroke(t.line, 3);
  tr.setStrokeCap(SkPaint::kRound_Cap);
  c->drawArc(oval, 135, 270, false, tr);
  SkPaint va = stroke(enabled() ? (color ? color : t.accent) : t.dis, 3);
  va.setStrokeCap(SkPaint::kRound_Cap);
  float a0 = bipolar ? 270 : 135, a1 = 135 + 270 * V;
  if (std::fabs(a1 - a0) > 0.5f) c->drawArc(oval, std::min(a0, a1), std::fabs(a1 - a0), false, va);
  // pointer
  float ang = (135 + 270 * V) * 3.14159265f / 180;
  SkPaint pl = stroke(t.ink, 2);
  pl.setStrokeCap(SkPaint::kRound_Cap);
  const float in = r - 9 + 3.5f * (fTurned.empty() || !turnNumber ? 0 : fTurn);  // the pointer is shorter while a number stands inside
  c->drawLine(cx + std::cos(ang) * in, cy + std::sin(ang) * in, cx + std::cos(ang) * (r - 3.5f),
              cy + std::sin(ang) * (r - 3.5f), pl);
  if (fLook.mod) {  // the modulators' range, just outside the track, and where they stand now
    const float lo = std::clamp(V + fLook.lo, 0.f, 1.f), hi = std::clamp(V + fLook.hi, 0.f, 1.f), rr = r + 2.6f;
    const SkColor mc = fLook.color ? fLook.color : t.accent;
    c->drawArc(SkRect::MakeLTRB(cx - rr, cy - rr, cx + rr, cy + rr), 135 + 270 * lo, std::max(2.f, 270 * (hi - lo)), false, stroke(mc, 1.6f));
    if (fLook.live) {
      const float an = (135 + 270 * std::clamp(V + fLook.now, 0.f, 1.f)) * 3.14159265f / 180;
      c->drawCircle(cx + std::cos(an) * rr, cy + std::sin(an) * rr, 2.2f, fill(mix(mc, SK_ColorWHITE, 0.6f)));
    }
  }
  if (fLook.lane) {  // automated: a dot at the top right, hollow while the lane is off
    const SkPoint q{cx + r * 0.86f + 2, cy - r * 0.86f - 1};
    if (fLook.on) c->drawCircle(q, 2.6f, fill(0xffff6b5e));
    else c->drawCircle(q, 2.2f, stroke(t.mut, 1.2f));
  }
  paintTurn(c, x, cx, cy, r);
}

bool Dial::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 1 && onMenu) {
    const SkRect w = winRect();
    onMenu({w.left() + p.x(), w.top() + p.y()});
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks >= 2) {  // double-click: back to the default
      setValue(defaultValue, true);
      return true;
    }
    const bool ruled = fLook.lane && fLook.on;
    takeShown();
    fDragging = true;
    refresh();
    turnStart();
    if (onPress) onPress();
    if (ruled && onChange) onChange(fV);  // the lane let go here: this is the knob's own value now
    fDragStart = p.y();
    fV0 = fV;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDragging) {
    float k = (e.mods & kShift) ? fine : 1.f;
    setValue(snapped(fV0 + (fDragStart - p.y()) / 150.f * k), true);  // 150 pt for the whole range; a dial with states clicks
    return true;
  }
  if (e.kind == PointerEvent::Up && fDragging) {
    fDragging = false;
    if (fTurning) { fTurning = false; fTurnT = now(); animate(); }
    if (onRelease) onRelease();
    refresh();
    invalidate();
    return true;
  }
  return false;
}

bool Dial::scroll(const ScrollEvent& e, SkPoint) {  // rolling up turns it up, as in the web app
  takeShown();
  if (steps > 1) {  // a notch of the wheel is one state; a trackpad gathers travel until it is a state
    const float one = 1.f / (steps - 1);
    fScrollAcc += e.precise ? e.dy * 0.004f : (e.dy > 0 ? one : -one);
    const int n = (int)(fScrollAcc / one);
    if (n) { fScrollAcc -= n * one; setValue(snapped(fV + n * one), true); }
    return true;
  }
  setValue(fV + (e.precise ? e.dy * 0.002f : (e.dy > 0 ? 0.02f : -0.02f)), true);  // up = more, as in the old app
  return true;
}

Slider::Slider(float w) { width(w).height(18); cursor = Cursor::SizeH; }

void Slider::setLook(Look l, std::string name) {
  fLook = l;
  fName = std::move(name);
  height(l == Flat ? 24 : l == Sunk ? 26 : 18);
  relayout();
  invalidate();
}

void Slider::setMarks(const DialLook& l) {
  const DialLook& o = fMarks;
  if (l.lane == o.lane && l.on == o.on && l.mod == o.mod && l.live == o.live && l.shown == o.shown && l.color == o.color &&
      std::fabs(l.lo - o.lo) < 0.002f && std::fabs(l.hi - o.hi) < 0.002f && std::fabs(l.now - o.now) < 0.004f) return;
  fMarks = l;
  invalidate();
}

namespace {
void sliderMarks(SkCanvas* c, const Theme& t, const DialLook& k, const SkRect& r, float l, float e, float v) {
  if (k.mod) {
    const SkColor mc = k.color ? k.color : t.accent;
    const float a = l + (e - l) * std::clamp(v + k.lo, 0.f, 1.f), b = l + (e - l) * std::clamp(v + k.hi, 0.f, 1.f);
    c->drawRect(SkRect::MakeLTRB(a, r.bottom() - 1.5f, std::max(b, a + 2), r.bottom() - 0.3f), fill(mc));
    if (k.live || k.shown) {
      const SkPoint d{l + (e - l) * std::clamp(v + k.now, 0.f, 1.f), r.bottom() - 2.4f};
      c->drawCircle(d, 3.1f, fill(withAlpha(SK_ColorBLACK, 0.6f)));
      c->drawCircle(d, 2.2f, fill(mix(mc, SK_ColorWHITE, 0.45f)));
    }
  }
  if (k.lane) {
    const SkPoint q{r.right() - 3.5f, r.top() + 3.5f};
    if (k.on) c->drawCircle(q, 2.2f, fill(0xffff6b5e));
    else c->drawCircle(q, 1.9f, stroke(t.mut, 1.1f));
  }
}
}  // namespace

void Slider::setRead(std::string s) {
  if (s == fRead) return;
  fRead = std::move(s);
  invalidate();
}

namespace {
// a groove sunk into the surface: darker than what is around it, a shadow under its upper edge, light on the lower
void groove(SkCanvas* c, const Theme& t, const SkRect& r, float rad) {
  const SkRRect rr = SkRRect::MakeRectXY(r, rad, rad);
  if (t.flat) { c->drawRRect(rr, fill(t.display)); return; }  // the flat look: sunk = one grey step darker, nothing else
  c->drawRRect(rr, fill(t.light ? shade(t.line, -0.06f) : mix(t.display, SK_ColorBLACK, 0.5f)));
  c->save();
  c->clipRRect(rr, true);
  c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 1), fill(withAlpha(SK_ColorBLACK, t.light ? 0.18f : 0.55f)));
  c->restore();
  c->drawRRect(rr, stroke(withAlpha(t.light ? SK_ColorBLACK : SK_ColorWHITE, 0.07f), 1));
}
}  // namespace

void drawFader(SkCanvas* c, const Theme& t, const SkRect& r, float v, float rest, FaderKind look, bool hot, bool on) {
  const float y = r.bottom() - v * r.height(), y0 = r.bottom() - rest * r.height(), cx = r.centerX();
  const SkColor acc = on ? t.accent : t.dis;
  if (look == FaderKind::Narrow) {
    groove(c, t, SkRect::MakeLTRB(cx - 5, r.top() - 3, cx + 5, r.bottom() + 3), 5);
    if (std::fabs(y - y0) > 0.5f) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - 3, std::min(y, y0), cx + 3, std::max(y, y0)), 2, 2), fill(acc));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(cx - 7, y - 1.5f, cx + 7, y + 1.5f), 1.5f, 1.5f), fill(hot ? 0xffffffff : mix(0xffffffff, t.lab, 0.72f)));
  } else {
    const SkRRect rr = SkRRect::MakeRectXY(r, 3, 3);
    c->drawRRect(rr, fill(mix(t.line, t.panel, 0.6f)));
    c->save();
    c->clipRRect(rr, true);
    if (std::fabs(y - y0) > 0.5f) c->drawRect(SkRect::MakeLTRB(r.left(), std::min(y, y0), r.right(), std::max(y, y0)), fill(mix(acc, t.panel, 0.5f)));
    c->drawRect(SkRect::MakeLTRB(r.left(), y - 1, r.right(), y + 1), fill(hot ? 0xffffffff : t.ink));
    c->restore();
  }
}

void Slider::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const SkRect r = bounds();
  const bool hot = hovered() || fDragging, on = enabled();
  const SkColor acc = on ? t.accent : t.dis;
  if (fLook == Plain) {
    const float y = r.centerY(), l = r.left() + 7, rr = r.right() - 7, xv = l + (rr - l) * fV;
    c->save();
    if (number && fDragging) {  // a small number goes along beside the line, on the side with more room; the groove makes way for it
      char b[16];
      std::snprintf(b, sizeof b, "%d %%", (int)std::lround(fV * 100));
      const std::string s = format ? format(fV) : b;
      SkFont f = x.text.ui();
      f.setSize(9.5f);
      const float w = f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8), at = xv < r.centerX() ? xv + 8 : xv - 8 - w;
      c->drawSimpleText(s.data(), s.size(), SkTextEncoding::kUTF8, at, y + 3.4f, f, fill(t.lab));
      c->clipRect(SkRect::MakeLTRB(at - 3, r.top(), at + w + 3, r.bottom()), SkClipOp::kDifference);
    }
    groove(c, t, SkRect::MakeLTRB(l - 5, y - 5, rr + 5, y + 5), 5);
    const float a = bipolar ? std::min(xv, (l + rr) / 2) : l - 3, b = bipolar ? std::max(xv, (l + rr) / 2) : xv;
    if (b - a > 0.5f) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(a, y - 3, b, y + 3), 3, 3), fill(acc));
    c->restore();
    // the line: where it stands (taller than the groove, so the hand finds it)
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(xv - 1.5f, y - 7, xv + 1.5f, y + 7), 1.5f, 1.5f), fill(hot ? 0xffffffff : mix(0xffffffff, t.lab, 0.72f)));
    sliderMarks(c, t, fMarks, SkRect::MakeLTRB(r.left(), y - 7, r.right(), y + 7), l, rr, fV);
    return;
  }
  // the name and the number inside
  const bool flat = fLook == Flat;
  const float rad = flat ? 3 : 4, in = flat ? 0 : 2;
  const SkRRect rr = SkRRect::MakeRectXY(r, rad, rad);
  if (flat) c->drawRRect(rr, fill(hot ? shade(mix(t.line, t.panel, 0.6f), 0.05f) : mix(t.line, t.panel, 0.6f)));
  else groove(c, t, r, rad);
  const float l = r.left() + 2, e = r.right() - 2, xv = l + (e - l) * fV, mid = (l + e) / 2;
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(r.makeInset(in, in), rad - in / 2, rad - in / 2), true);
  const float a = bipolar ? std::min(xv, mid) : r.left(), b = bipolar ? std::max(xv, mid) : xv;
  if (b - a > 0.5f) c->drawRect(SkRect::MakeLTRB(a, r.top(), b, r.bottom()), fill(mix(acc, t.panel, hot ? 0.58f : 0.5f)));
  c->drawRect(SkRect::MakeLTRB(xv - 1, r.top(), xv + 1, r.bottom()), fill(hot ? 0xffffffff : t.ink));
  c->restore();
  char pc[16];
  std::snprintf(pc, sizeof pc, "%d %%", (int)std::lround(fV * 100));
  std::string read = !fRead.empty() ? fRead : format ? format(fV) : pc, unit;
  if (const size_t sp = read.rfind(' '); sp != std::string::npos && sp + 1 < read.size() && !std::isdigit((unsigned char)read[sp + 1])) {
    unit = read.substr(sp);
    read.resize(sp);
  }
  const float fs = fLook == Text ? 10.5f : 11.5f, px = fLook == Text ? 6 : 8, base = r.centerY() + fs * 0.36f;
  SkFont nf = x.text.mono(), uf = x.text.ui();
  nf.setSize(fs);
  uf.setSize(fs);
  const float uw = unit.empty() ? 0 : utf8::width(uf, unit), nw = utf8::width(nf, read);
  utf8::draw(c, read, r.right() - px - uw - nw, base, nf, fill(on ? t.ink : t.dis));
  if (!unit.empty()) utf8::draw(c, unit, r.right() - px - uw, base, uf, fill(on ? t.unit : t.dis));
  if (!fName.empty()) {  // the name gives way to the number: it is cut where the number begins
    c->save();
    c->clipRect(SkRect::MakeLTRB(r.left(), r.top(), r.right() - px - uw - nw - 6, r.bottom()));
    utf8::draw(c, fName, r.left() + px, base, uf, fill(on ? t.ink : t.dis));
    c->restore();
  }
  sliderMarks(c, t, fMarks, r, l, e, fV);
}

bool Slider::pointer(const PointerEvent& e, SkPoint p) {
  auto move = [&] {
    setValue((p.x() - pad()) / std::max(1.f, bounds().width() - 2 * pad()), !onRelease);
    if (onRelease && onDrag) onDrag(fV);
  };
  if (e.kind == PointerEvent::Down && e.button == 1 && onMenu) {
    const SkRect w = winRect();
    onMenu({w.left() + p.x(), w.top() + p.y()});
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks >= 2) { setValue(defaultValue, true); if (onDone) onDone(); return true; }
    fDragging = true;
    if (onPress) onPress();
    move();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDragging) { move(); return true; }
  if (e.kind == PointerEvent::Up && fDragging) {
    fDragging = false;
    invalidate();
    if (onRelease && onChange) onChange(fV);
    if (onLetGo) onLetGo();
    if (onDone) onDone();
    return true;
  }
  return false;
}

// ======================================================================= NumberField

NumberField::NumberField(double v, double lo, double hi, std::string unit, int dec)
    : fValue(v), fLo(lo), fHi(hi), fUnit(std::move(unit)), fDec(dec) {
  width(86).height(22);
}

std::string NumberField::shown() const {
  if (fEditing) return fEdit;
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", fDec, fValue);
  std::string s = b;
  if (s[0] == '-') s = "\xE2\x88\x92" + s.substr(1);  // a real minus sign
  return s;
}

void NumberField::setValue(double v, bool notify) {
  v = std::clamp(v, fLo, fHi);
  if (v == fValue) return;
  fValue = v;
  invalidate();
  if (notify && onChange) onChange(v);
}

void NumberField::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  SkRect r = bounds();
  c->drawRRect(SkRRect::MakeRectXY(r, t.radius, t.radius), fill(fieldBg(t)));
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), t.radius, t.radius),
               stroke(fEditing ? typingEdge(t) : hovered() ? mix(t.mut, t.line, 0.5f) : t.line, 1));
  // value in ink with equal-width digits, the unit in amber (the page's L2 read-outs)
  std::string val = shown(), key = val + "|" + fUnit + "|" + std::to_string(r.width()) + (fEditing ? "e" : "");
  if (!fP || key != fPKey) {
    TextStyle st;
    st.size = t.fs2;
    st.color = t.ink;
    st.mono = true;
    fP = x.text.layout(val, st, 1e5f);
    fPKey = key;
  }
  TextStyle us;
  us.size = t.fs1;
  us.color = t.unit;
  auto up = fUnit.empty() || fEditing ? nullptr : x.text.layout(fUnit, us, 1e5f);
  float vw = fP->getMaxIntrinsicWidth(), uw = up ? up->getMaxIntrinsicWidth() + 3 : 0;
  float x0 = fEditing ? 6 : r.width() - 6 - vw - uw;
  fP->paint(c, x0, std::round((r.height() - fP->getHeight()) / 2));
  if (up) up->paint(c, x0 + vw + 3, std::round((r.height() - up->getHeight()) / 2) + 0.5f);
  if (fEditing) c->drawRect(SkRect::MakeXYWH(x0 + vw + 1, 4, 1, r.height() - 8), fill(t.ink));
}

bool NumberField::pointer(const PointerEvent& e, SkPoint p) {
  if (fEditing) return e.kind == PointerEvent::Down;
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks >= 2) {
      fEditing = true;
      fEdit = shown();
      invalidate();
      return true;
    }
    fDrag = true;
    fY0 = p.y();
    fV0 = fValue;
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    double k = (e.mods & kShift) ? 0.1 : 1;
    setValue(fV0 + std::round((fY0 - p.y()) * k) * step, true);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; return true; }
  return false;
}

void NumberField::commit() {
  std::string s = fEdit;
  size_t m = s.find("\xE2\x88\x92");
  if (m != std::string::npos) s.replace(m, 3, "-");
  char* end = nullptr;
  double v = std::strtod(s.c_str(), &end);
  fEditing = false;
  if (end != s.c_str()) setValue(v, true);
  invalidate();
}

bool NumberField::key(const KeyEvent& e) {
  if (fEditing) {
    if (e.key == Key::Enter) { commit(); return true; }
    if (e.key == Key::Escape) { fEditing = false; invalidate(); return true; }
    if (e.key == Key::Backspace) { utf8::pop(fEdit); invalidate(); return true; }
    return e.key != Key::Tab;
  }
  double st = (e.mods & kShift) ? step * 10 : step;
  if (e.key == Key::Up) { setValue(fValue + st, true); return true; }
  if (e.key == Key::Down) { setValue(fValue - st, true); return true; }
  if (e.key == Key::Enter) { fEditing = true; fEdit = shown(); invalidate(); return true; }
  return false;
}

bool NumberField::text(const TextEvent& e) {
  if (e.composing) return true;
  if (!fEditing) {  // typing a digit starts editing (as the page's value boxes do)
    if (e.utf8.empty() || !(std::isdigit((unsigned char)e.utf8[0]) || e.utf8[0] == '-' || e.utf8[0] == '.')) return false;
    fEditing = true;
    fEdit.clear();
  }
  for (char ch : e.utf8)
    if (std::isdigit((unsigned char)ch) || ch == '.' || ch == '-' || ch == ',') fEdit += ch == ',' ? '.' : ch;
  invalidate();
  return true;
}

void NumberField::focusChanged() {
  if (!focused() && fEditing) commit();
  invalidate();
}

// ======================================================================= TextField

TextField::TextField(std::string text, std::string ph, float w) : fText(std::move(text)), fPlaceholder(std::move(ph)) {
  cursor = Cursor::Text;
  width(w).height(24);
  fCaret = fAnchor = fText.size();
  clips = false;
}

void TextField::setValue(const std::string& t) {
  fText = t;
  fCaret = fAnchor = t.size();
  fComp.clear();
  fP.reset();
  invalidate();
}

std::string TextField::selected() const {
  size_t a = std::min(fCaret, fAnchor), b = std::max(fCaret, fAnchor);
  return fText.substr(a, b - a);
}

void TextField::layoutText(const Ctx& x) {
  std::string shown = fText;
  shown.insert(fCaret, fComp);
  std::string key = shown + "|" + std::to_string(x.th.fs2);
  if (fP && key == fPKey) return;
  TextStyle st;
  st.size = x.th.fs2;
  st.color = x.th.ink;
  st.tabular = false;
  fP = x.text.layout(shown.empty() ? std::string(" ") : shown, st, 1e5f);
  fPKey = key;
}

float TextField::xOf(size_t i8) {
  if (!fP || i8 == 0) return 0;
  std::string shown = fText;
  shown.insert(fCaret, fComp);
  auto rects = fP->getRectsForRange(0, (unsigned)u8to16(shown, i8), skia::textlayout::RectHeightStyle::kTight,
                                    skia::textlayout::RectWidthStyle::kTight);
  float r = 0;
  for (auto& b : rects) r = std::max(r, b.rect.right());
  return r;
}

size_t TextField::indexAt(float px) {
  if (!fP) return 0;
  auto pos = fP->getGlyphPositionAtCoordinate(px, 6);
  return std::min(u16to8(fText, (size_t)std::max(0, pos.position)), fText.size());
}

void TextField::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  SkRect r = bounds();
  c->drawRRect(SkRRect::MakeRectXY(r, t.radius, t.radius), fill(fieldBg(t)));
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), t.radius, t.radius), stroke(focused() ? typingEdge(t) : t.line, 1));
  layoutText(x);
  const float pad = 7, inner = r.width() - 2 * pad;
  // keep the caret in view
  float cx = xOf(fCaret + fComp.size());
  if (cx - fScrollX > inner) fScrollX = cx - inner;
  if (cx - fScrollX < 0) fScrollX = cx;
  c->save();
  c->clipRect(r.makeInset(2, 2));
  c->translate(pad - fScrollX, std::round((r.height() - fP->getHeight()) / 2));
  if (fCaret != fAnchor && fComp.empty()) {
    float a = xOf(std::min(fCaret, fAnchor)), b = xOf(std::max(fCaret, fAnchor));
    c->drawRect(SkRect::MakeLTRB(a, 0, b, fP->getHeight()), fill(withAlpha(t.accent, focused() ? 0.38f : 0.18f)));
  }
  if (fText.empty() && fComp.empty()) {
    TextStyle st;
    st.size = t.fs2;
    st.color = t.dis;
    x.text.layout(fPlaceholder, st, 1e5f)->paint(c, 0, 0);
  } else {
    fP->paint(c, 0, 0);
  }
  if (!fComp.empty()) {  // input method text: underlined
    float a = xOf(fCaret), b = xOf(fCaret + fComp.size());
    c->drawRect(SkRect::MakeLTRB(a, fP->getHeight() - 1, b, fP->getHeight()), fill(t.ink));
  }
  if (focused() && fCaretOn) c->drawRect(SkRect::MakeXYWH(std::round(cx) - 0.5f, 0, 1.25f, fP->getHeight()), fill(t.ink));
  c->restore();
}

void TextField::blinkRestart() {
  fCaretOn = true;
  if (focused()) wakeAt(now() + 0.53);
  invalidate();
  if (focused() && window() && fP) {  // the input method's candidate window goes next to the caret
    SkRect w = winRect();
    float z = window()->zoom();
    window()->host().setTextInputRect((w.x() + 7 + xOf(fCaret) - fScrollX) * z, w.y() * z, 2 * z, w.height() * z);
  }
}

void TextField::wake(double now) {
  if (!focused()) return;
  fCaretOn = !fCaretOn;
  invalidate();
  wakeAt(now + 0.53);
}

void TextField::focusChanged() {
  if (!focused()) fComp.clear();
  blinkRestart();
}

void TextField::changed() {
  fP.reset();
  blinkRestart();
  if (onChange) onChange(fText);
}

void TextField::replaceSel(const std::string& s) {
  size_t a = std::min(fCaret, fAnchor), b = std::max(fCaret, fAnchor);
  fText.replace(a, b - a, s);
  fCaret = fAnchor = a + s.size();
  changed();
}

bool TextField::pointer(const PointerEvent& e, SkPoint p) {
  float px = p.x() - 7 + fScrollX;
  if (e.kind == PointerEvent::Down && e.button == 0) {
    size_t i = indexAt(px);
    if (e.clicks == 2) {
      fAnchor = wordLeft(fText, i < fText.size() && fText[i] != ' ' ? i + 1 : i);
      fCaret = wordRight(fText, i);
    } else if (e.clicks >= 3) {
      fAnchor = 0;
      fCaret = fText.size();
    } else {
      fCaret = i;
      if (!(e.mods & kShift)) fAnchor = i;
      fDrag = true;
    }
    blinkRestart();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    fCaret = indexAt(px);
    blinkRestart();
    return true;
  }
  if (e.kind == PointerEvent::Up) { fDrag = false; return true; }
  return false;
}

bool TextField::key(const KeyEvent& e) {
  const bool sh = e.mods & kShift, prim = e.mods & kPrimary, word = e.mods & kAlt;
  auto move = [&](size_t to) {
    if (!sh && fCaret != fAnchor && (e.key == Key::Left || e.key == Key::Right) && !prim && !word)
      to = e.key == Key::Left ? std::min(fCaret, fAnchor) : std::max(fCaret, fAnchor);
    fCaret = to;
    if (!sh) fAnchor = to;
    blinkRestart();
    return true;
  };
  if (!fComp.empty()) return true;  // the input method owns the keys while composing
  switch (e.key) {
    case Key::Left: return move(prim ? 0 : word ? wordLeft(fText, fCaret) : prevChar(fText, fCaret));
    case Key::Right: return move(prim ? fText.size() : word ? wordRight(fText, fCaret) : nextChar(fText, fCaret));
    case Key::Home: case Key::Up: return move(0);
    case Key::End: case Key::Down: return move(fText.size());
    case Key::Backspace:
      if (fCaret == fAnchor) fAnchor = word ? wordLeft(fText, fCaret) : prim ? 0 : prevChar(fText, fCaret);
      replaceSel("");
      return true;
    case Key::Delete:
      if (fCaret == fAnchor) fAnchor = word ? wordRight(fText, fCaret) : nextChar(fText, fCaret);
      replaceSel("");
      return true;
    case Key::Enter:
      if (onEnter) onEnter(fText);
      return true;
    case Key::Escape:
      return false;  // the window takes focus away
    default: break;
  }
  if (prim && window()) {
    Host& h = window()->host();
    if (e.key == Key::A) { fAnchor = 0; fCaret = fText.size(); blinkRestart(); return true; }
    if (e.key == Key::C) { if (fCaret != fAnchor) h.setClipboardText(selected()); return true; }
    if (e.key == Key::X) { if (fCaret != fAnchor) { h.setClipboardText(selected()); replaceSel(""); } return true; }
    if (e.key == Key::V) {
      std::string s = h.clipboardText();
      s.erase(std::remove_if(s.begin(), s.end(), [](char ch) { return ch == '\n' || ch == '\r'; }), s.end());
      replaceSel(s);
      return true;
    }
  }
  return false;
}

bool TextField::text(const TextEvent& e) {
  if (e.composing) {
    if (fComp.empty() && fCaret != fAnchor) replaceSel("");
    fComp = e.utf8;
    fP.reset();
    blinkRestart();
    return true;
  }
  fComp.clear();
  std::string s;
  for (char ch : e.utf8)
    if ((unsigned char)ch >= 0x20) s += ch;
  if (!s.empty()) replaceSel(s);
  else changed();
  return true;
}

// ======================================================================= menus

namespace {
class MenuView;

class MenuRow : public View {
 public:
  MenuRow(MenuView* m, MenuItem it, int i);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  bool sep() const { return fIt.label == "-"; }
  bool list() const { return !fIt.kids.empty() && !fIt.chips && !fIt.icons; }  // opens a submenu
  bool cells() const { return fIt.chips || !fIt.swatches.empty(); }
  bool passive() const { return sep() || fIt.head || fIt.icons; }  // nothing to choose
  int cellCount() const { return fIt.chips ? (int)fIt.kids.size() : (int)fIt.swatches.size(); }
  SkRect cellRect(int i) const;
  void runCell(int i);
  void turnCheck() { if (fIt.check) fIt.checked = !fIt.checked; invalidate(); }
  int cell = -1;  // the one under the pointer or picked with the arrows
  const MenuItem& item() const { return fIt; }
  std::string describe() const override { return fIt.label; }
  int index;
  bool active = false;
  bool pictured() const { return fIt.icon || fGlyph; }

 private:
  MenuView* fMenu;
  MenuItem fIt;
  Glyph fGlyph;            // task VMN: the picture found by the entry's words
  Label* fKey = nullptr;   // its shortcut, drawn on a key cap
};

// one button of an icon row
class MenuIcon : public View {
 public:
  MenuIcon(MenuView* m, MenuItem it);
  void paint(SkCanvas* c, const Ctx& x) override;
  bool pointer(const PointerEvent& e, SkPoint p) override;
  void hoverChanged() override;
  std::string describe() const override { return fIt.label; }

 private:
  MenuView* fMenu;
  MenuItem fIt;
};

class MenuView : public View {
 public:
  MenuView(std::vector<MenuItem> items, MenuView* parent) : parentMenu(parent) {
    padding(5, 0);
    minWidth(176);
    outset = 12;
    movable = false;
    // task VMN: a menu with pictures keeps one column for them, so the words of all its rows start on one line
    for (auto& it : items)
      if (it.icon || (!it.check && !it.onOff && !it.head && !it.chips && !it.icons && it.swatches.empty() && menuGlyph(it.label))) { lead = 28; break; }
    for (size_t i = 0; i < items.size(); ++i) rows.push_back(add<MenuRow>(this, std::move(items[i]), (int)i));
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    SkRect r = bounds();
    const float rad = t.radiusL + 2;
    // a cheap soft shadow (three flat steps, no blur: the CPU rules), then the panel and its hairline
    for (int i = 3; i >= 1; --i)
      c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 2.f + i).makeOutset(i * 1.5f, i * 1.5f), rad + i * 1.5f, rad + i * 1.5f),
                   fill(SkColorSetARGB(t.light ? 14 : 30, 0, 0, 0)));
    c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(mix(t.panel2, t.glass, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad),
                 stroke(t.light ? withAlpha(t.ink, 0.18f) : SkColorSetARGB(30, 255, 255, 255), 1));
    // the highlight of the row in use: one shape that glides from row to row
    if (active >= 0 && active < (int)rows.size() && !rows[active]->item().disabled && !rows[active]->passive() && !rows[active]->cells()) {
      const SkRect f = rows[active]->frame();
      const double n = now();
      const float y = hiY.running(n) ? hiY.at(n) : f.y(), h = hiH.running(n) ? hiH.at(n) : f.height();
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(5, y, r.width() - 10, h), 5, 5),
                   fill(rows[active]->item().danger ? mix(0xffe5484d, t.panel2, 0.72f) : t.accentFill));
    }
  }
  // task VMN: it fades in over a few frames; never from nothing, so it is there at once
  void appear() {
    if (Tween::instant) return;
    fade.start(0.35f, 1, now(), 0.085);
    alpha = 0.35f;
    animate();
  }
  bool tick(double n) override {
    alpha = fade.at(n);
    invalidate();
    return fade.running(n) || hiY.running(n) || hiH.running(n);
  }
  // typing letters goes to the first entry that starts with them
  bool text(const TextEvent& e) override {
    const double n = now();
    if (n - typedAt > 0.9) typed.clear();
    typedAt = n;
    if (e.composing) return true;
    for (unsigned char ch : e.utf8) typed += (char)std::tolower(ch);
    for (MenuRow* r : rows) {
      if (r->passive() || r->item().disabled || r->cells()) continue;
      const std::string& l = r->item().label;
      if (l.size() < typed.size()) continue;
      bool same = true;
      for (size_t i = 0; i < typed.size() && same; ++i) same = (char)std::tolower((unsigned char)l[i]) == typed[i];
      if (same) { setActive(r->index, false); previewActive(); break; }
    }
    return true;
  }
  float lead = 14;  // where the words start after the row's padding: room for the check mark, or for the pictures
  Tween hiY, hiH, fade;
  std::string typed;
  double typedAt = -9;
  ~MenuView() override { leaveHover(); }
  void leaveHover() {
    if (hot < 0) return;
    auto f = rows[hot]->item().hover;
    hot = -1;
    if (f) f(false);
  }
  void setActive(int i, bool openSub) {
    if (i != hot) {
      leaveHover();
      if (i >= 0 && rows[i]->item().hover && !rows[i]->item().disabled) { hot = i; rows[i]->item().hover(true); }
    }
    for (MenuRow* r : rows)
      if (r->active != (r->index == i)) { r->active = r->index == i; r->invalidate(); }
    if (i != active && window()) {
      const double n = now();
      const bool from = active >= 0 && active < (int)rows.size() && !rows[active]->frame().isEmpty();
      if (i >= 0 && from && !rows[i]->frame().isEmpty()) {
        const SkRect a = rows[active]->frame(), b = rows[i]->frame();
        hiY.start(hiY.running(n) ? hiY.at(n) : a.y(), b.y(), n, 0.06);
        hiH.start(hiH.running(n) ? hiH.at(n) : a.height(), b.height(), n, 0.06);
        animate();
      } else { hiY.jump(0); hiH.jump(0); }
      invalidate();
    }
    active = i;
    // a submenu opens beside its row on hover; any other row closes the one that is open
    if (sub && (i < 0 || rows[i] != subRow)) closeSub();
    if (openSub && i >= 0 && rows[i]->list() && !sub) openSubmenu(rows[i]);
  }
  void openSubmenu(MenuRow* r);
  void closeSub() {
    if (sub && window()) window()->closeLayersAbove(this);
    sub = nullptr;
    subRow = nullptr;
  }
  void choose(MenuRow* r) {
    if (r->item().disabled || r->passive()) return;
    if (r->cells()) { if (r->cell >= 0) r->runCell(r->cell); return; }
    if (r->item().keep) { r->turnCheck(); if (r->item().run) r->item().run(); return; }
    if (r->list()) { setActive(r->index, true); return; }
    close(r->item().run);
  }
  void close(std::function<void()> run) {  // the whole menu goes, then it runs
    leaveHover();
    Window* w = window();
    for (MenuView* m = this; m; m = m->parentMenu)
      if (!m->parentMenu) { View* stay = View::alive(m->owner) ? m->owner : nullptr; w->closeLayer(m); w->closeLayersAbove(stay); w->menuChosen(stay); break; }
    if (run) run();
  }
  bool key(const KeyEvent& e) override {
    int n = (int)rows.size();
    auto step = [&](int d) {
      for (int k = 1; k <= n; ++k) {
        int i = ((active < 0 ? (d > 0 ? -1 : 0) : active) + d * k + n * 4) % n;
        if (!rows[i]->passive() && !rows[i]->item().disabled) { setActive(i, false); return; }
      }
    };
    if (e.key == Key::Down) { step(1); previewActive(); return true; }
    if (e.key == Key::Up) { step(-1); previewActive(); return true; }
    if ((e.key == Key::Left || e.key == Key::Right) && active >= 0 && rows[active]->cells()) {
      MenuRow* r = rows[active];
      const int k = r->cellCount();
      r->cell = r->cell < 0 ? 0 : (r->cell + (e.key == Key::Right ? 1 : k - 1)) % k;
      r->invalidate();
      return true;
    }
    if (e.key == Key::Right && active >= 0 && rows[active]->list()) {
      setActive(active, true);
      if (sub) { sub->setActive(0, false); sub->previewActive(); }
      return true;
    }
    // task WLP: in a live-preview list (presets), left / right inside a group jump to the previous / next group
    if ((e.key == Key::Left || e.key == Key::Right) && parentMenu && active >= 0 && rows[active]->item().preview) {
      parentMenu->nextGroup(e.key == Key::Right ? 1 : -1);
      return true;
    }
    if (e.key == Key::Left && parentMenu) {
      parentMenu->closeSub();
      return true;
    }
    if (e.key == Key::Enter && active >= 0) { choose(rows[active]); return true; }
    if (e.key == Key::Escape) {
      Window* w = window();
      if (parentMenu) parentMenu->closeSub();
      else w->closeLayer(this);
      return true;
    }
    return true;  // a menu swallows other keys while open
  }
  void previewActive() {
    if (active >= 0 && rows[active]->item().preview) rows[active]->item().preview();
  }
  // task WLP: the next / previous row with a submenu (a preset group): open it and hear its first entry
  void nextGroup(int d) {
    int n = (int)rows.size();
    for (int k = 1; k <= n; ++k) {
      int i = ((active < 0 ? 0 : active) + d * k + n * 4) % n;
      if (rows[i]->list()) {
        closeSub();
        setActive(i, true);
        if (sub) { sub->setActive(0, false); sub->previewActive(); }
        return;
      }
    }
  }
  // task WLP: open on the checked entry (inside its group), so the arrows start from the current preset
  void startAtChecked() {
    for (MenuRow* r : rows) {
      const MenuItem& it = r->item();
      if (it.check && it.checked) { setActive(r->index, false); return; }
      for (size_t k = 0; k < it.kids.size(); ++k)
        if (it.kids[k].check && it.kids[k].checked) {
          setActive(r->index, false);
          startKid = (int)k;  // its list opens beside the row, so it waits for the first layout
          wakeAt(now());
          return;
        }
    }
  }
  void wake(double) override {
    if (startKid < 0 || sub || active < 0) return;
    if (frame().isEmpty()) { wakeAt(now() + 0.002); return; }  // (the next frame, not this one again)
    setActive(active, true);
    if (sub) sub->setActive(startKid, false);
    startKid = -1;
  }
  int startKid = -1;
  std::vector<MenuRow*> rows;
  MenuView *parentMenu, *sub = nullptr;
  MenuRow* subRow = nullptr;
  View* owner = nullptr;  // the small window it was opened from, which stays open
  int active = -1;
  int hot = -1;  // the row whose hover(true) ran
};

MenuRow::MenuRow(MenuView* m, MenuItem it, int i) : index(i), fMenu(m), fIt(std::move(it)) {
  tip = fIt.tip;
  if (sep()) {
    height(9);
    return;
  }
  cursor = Cursor::Point;
  const float lead = fMenu->lead;
  // an entry with a tick gets a picture only in a menu of commands (where others have one), never in a plain list of choices
  if (!fIt.icon && !fIt.onOff && !fIt.head && !fIt.chips && !fIt.icons && fIt.swatches.empty() && (!fIt.check || lead > 14)) fGlyph = menuGlyph(fIt.label);
  if (fIt.icons) {
    row().height(42).padding(0, 4);
    for (auto& k : fIt.kids) add<MenuIcon>(fMenu, k);
    return;
  }
  if (fIt.head) {
    row().alignItems(1).height(index ? 26 : 22).padding(0, 11);
    if (index) YGNodeStyleSetPadding(node(), YGEdgeTop, 4);
    add<Label>(fIt.label, 1, Label::Mut, 600)->lines(1).grow().shrink(0);
    return;
  }
  if (cells()) {  // drawn in paint(); the row is as wide as its cells
    const int n = cellCount();
    if (fIt.chips) { const SkRect last = cellRect(n - 1); minWidth(last.right() + 12); height(28); }
    else { minWidth(24 + std::min(n, 12) * 18.f); height(6 + 18.f * ((n + 11) / 12)); }
    return;
  }
  if (!fIt.sub.empty()) {
    row().alignItems(1).height(36).padding(0, 10).gap(18);
    View* two = add<View>();
    two->grow();
    YGNodeStyleSetMargin(two->node(), YGEdgeLeft, lead);
    auto* l = two->add<Label>(fIt.label, 2, fIt.danger ? Label::Custom : Label::Ink);
    if (fIt.danger) l->setColor(0xffff6b6b);
    if (fIt.disabled) l->setEnabled(false);
    l->lines(1).shrink(0);
    two->shrink(0);
    two->add<Label>(fIt.sub, 0, Label::Mut)->lines(1).shrink(0);
    if (!fIt.shortcut.empty()) fKey = add<Label>(fIt.shortcut, 1, Label::Mut);
    if (!fIt.kids.empty()) add<View>()->width(8);  // the arrow, drawn
    return;
  }
  row().alignItems(1).height(24).padding(0, 10).gap(18);
  auto* l = add<Label>(fIt.label, 2, fIt.danger ? Label::Custom : Label::Ink);
  if (fIt.danger) l->setColor(0xffff6b6b);
  // task CTX: grows from its own width, not from 0: the menu is as wide as its longest row, so no row wraps
  l->oneLine();
  YGNodeStyleSetFlexGrow(l->node(), 1);
  YGNodeStyleSetFlexShrink(l->node(), 1);
  YGNodeStyleSetMargin(l->node(), YGEdgeLeft, lead);  // room for the check mark or the picture
  if (fIt.disabled) l->setEnabled(false);
  if (!fIt.shortcut.empty()) (fKey = add<Label>(fIt.shortcut, 1, Label::Mut))->oneLine();
  if (fIt.onOff) add<View>()->width(24);
  if (pictured() && fIt.check) add<View>()->width(10);  // its tick stands at the right end
  if (list()) add<View>()->width(8);  // the arrow, drawn
}

SkRect MenuRow::cellRect(int i) const {
  if (!fIt.chips) return SkRect::MakeXYWH(14 + (i % 12) * 18.f, 4 + (i / 12) * 18.f, 14, 14);
  float x = 12;
  for (int k = 0;; ++k) {
    size_t n = 0;  // letters: close enough before a font is at hand
    for (unsigned char ch : fIt.kids[k].label) n += (ch & 0xC0) != 0x80;
    const float w = 16 + n * 6.6f;
    if (k == i) return SkRect::MakeXYWH(x, 3, w, 22);
    x += w + 4;
  }
}

void MenuRow::runCell(int i) {
  if (fIt.disabled || i < 0 || i >= cellCount()) return;
  if (!fIt.chips) { fMenu->close([f = fIt.pick, c = fIt.swatches[i]] { if (f) f(c); }); return; }
  const MenuItem k = fIt.kids[i];
  if (k.disabled) return;
  if (!k.keep) { fMenu->close(k.run); return; }
  if (k.check) for (int j = 0; j < cellCount(); ++j) fIt.kids[j].checked = j == i;
  invalidate();
  if (k.run) k.run();
}

void MenuRow::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  if (cells()) {
    for (int i = 0; i < cellCount(); ++i) {
      const SkRect r = cellRect(i);
      const bool hot = active && cell == i;
      if (!fIt.chips) {
        c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fill(fIt.swatches[i]));
        const bool cur = (fIt.swatches[i] & 0xffffff) == (fIt.swatch & 0xffffff);
        if (hot || cur) c->drawRRect(SkRRect::MakeRectXY(r.makeOutset(1.5f, 1.5f), 4, 4), stroke(cur ? t.ink : t.mut, 1.4f));
        continue;
      }
      const MenuItem& k = fIt.kids[i];
      const bool lit = k.check && k.checked;
      c->drawRRect(SkRRect::MakeRectXY(r, 5, 5), fill(lit ? t.accentFill : withAlpha(t.light ? t.ink : 0xffffffff, hot && !k.disabled ? 0.16f : 0.07f)));
      const SkFont f = x.text.inter(500, 11);
      const float w = utf8::width(f, k.label);
      utf8::draw(c, k.label, r.centerX() - w / 2, r.centerY() + 4, f,
                        fill(k.disabled ? withAlpha(t.mut, 0.5f) : lit ? t.onAccent : k.danger ? 0xffff6b6b : t.ink));
    }
    return;
  }
  if (fIt.icons) return;
  if (fIt.head) {  // a heading opens a group: a hairline over it, except at the very top
    if (index) c->drawRect(SkRect::MakeXYWH(10, 3, bounds().width() - 20, 1), fill(withAlpha(t.light ? t.ink : 0xffffffff, 0.08f)));
    return;
  }
  if (sep()) {
    c->drawRect(SkRect::MakeXYWH(10, 4, bounds().width() - 20, 1), fill(withAlpha(t.light ? t.ink : 0xffffffff, 0.08f)));
    return;
  }
  const bool lit = active && !fIt.disabled;  // the highlight itself is the menu's (it glides)
  const float cy = bounds().centerY(), px = fMenu->lead > 14 ? 19.f : 13.5f;
  const bool ticked = fIt.check && fIt.checked;
  if (fIt.icon) fIt.icon(c, {px, cy}, fIt.disabled ? t.dis : lit ? t.onAccent : fIt.danger ? 0xffff6b6b : t.accent);
  else if (fGlyph)
    drawGlyph(c, fGlyph, {px, cy}, fIt.disabled ? t.dis : lit ? t.onAccent : fIt.danger ? 0xffff6b6b : familyColor(t, fGlyph.family));
  if (fKey && !fIt.disabled) {  // the shortcut on a key cap
    const SkRect k = fKey->frame().makeOutset(4, 1.5f);
    c->drawRRect(SkRRect::MakeRectXY(k, 3.5f, 3.5f), fill(withAlpha(lit ? t.onAccent : t.light ? t.ink : 0xffffffff, lit ? 0.18f : 0.07f)));
  }
  if (list()) {  // the arrow of a submenu
    const float ax = bounds().right() - 15;
    SkPath p;
    p.moveTo(ax, cy - 3.5f);
    p.lineTo(ax + 3.5f, cy);
    p.lineTo(ax, cy + 3.5f);
    SkPaint s = stroke(fIt.disabled ? t.dis : lit ? t.onAccent : t.mut, 1.5f);
    s.setStrokeCap(SkPaint::kRound_Cap);
    s.setStrokeJoin(SkPaint::kRound_Join);
    c->drawPath(p, s);
  }
  if (fIt.onOff) {
    const float r = bounds().right() - 12;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(r - 24, 5, r, 19), 7, 7),
                 fill(fIt.checked ? (active ? withAlpha(t.onAccent, 0.35f) : t.accentFill) : withAlpha(t.ink, 0.25f)));
    c->drawCircle(fIt.checked ? r - 7 : r - 17, 12, 5, fill(0xffffffff));
  }
  if (fIt.check && fIt.checked) {
    SkPath p;
    const float ox = pictured() ? bounds().right() - 30 : px - 14.f, oy = cy - 12;  // beside a picture: at the right end
    p.moveTo(10 + ox, 12.5f + oy);
    p.lineTo(13 + ox, 15.5f + oy);
    p.lineTo(18.5f + ox, 8.5f + oy);
    SkPaint s = stroke(active ? t.onAccent : t.accent, 1.6f);
    s.setStrokeCap(SkPaint::kRound_Cap);
    s.setStrokeJoin(SkPaint::kRound_Join);
    c->drawPath(p, s);
  }
}

MenuIcon::MenuIcon(MenuView* m, MenuItem it) : fMenu(m), fIt(std::move(it)) {
  tip = fIt.tip;
  setEnabled(!fIt.disabled);
  alignItems(1).shrink(0).height(40).padding(0, 6).minWidth(48).grow().justify(2);
  YGNodeStyleSetPadding(node(), YGEdgeBottom, 4);
  auto* l = add<Label>(fIt.label, 1, Label::Custom);
  l->lines(1).shrink(0);
  const bool danger = fIt.danger, off = fIt.disabled, on = fIt.checked;
  l->colorFn = [danger, off, on](const Theme& t) { return off ? t.dis : danger ? 0xffff6b6b : on ? t.accent : t.lab; };
}

void MenuIcon::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  if (hovered() && enabled()) c->drawRRect(SkRRect::MakeRectXY(bounds(), 4, 4), fill(withAlpha(t.ink, 0.12f)));
  if (fIt.icon) fIt.icon(c, {bounds().centerX(), 13}, !enabled() ? t.dis : fIt.danger ? 0xffff6b6b : fIt.checked ? t.accent : t.ink);
}

void MenuIcon::hoverChanged() {
  if (hovered()) fMenu->setActive(-1, false);  // closes a submenu that is open
  invalidate();
}

bool MenuIcon::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Up && !fIt.disabled) fMenu->close(fIt.run);
  return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
}

void MenuRow::hoverChanged() {
  if (!passive() && hovered()) fMenu->setActive(index, true);
}

bool MenuRow::pointer(const PointerEvent& e, SkPoint p) {
  if (cells()) {
    int at = -1;
    for (int i = 0; i < cellCount(); ++i) if (cellRect(i).makeOutset(2, 2).contains(p.x(), p.y())) { at = i; break; }
    if (at != cell) { cell = at; invalidate(); }
  }
  if (e.kind == PointerEvent::Down) return true;
  if (e.kind == PointerEvent::Up) { fMenu->choose(this); return true; }
  return false;
}

void MenuView::openSubmenu(MenuRow* r) {
  SkRect rr = r->winRect(), me = winRect();
  auto v = std::make_unique<MenuView>(r->item().kids, this);
  sub = v.get();
  subRow = r;
  Window* w = window();
  float x = me.right() - 4;
  w->openLayer(std::move(v), {x, rr.y() - 5});
  MenuView* root = this;
  while (root->parentMenu) root = root->parentMenu;
  w->setMenuOf(sub, root->owner);
  sub->appear();
  // no room on the right: open to the left, by the submenu's own width
  YGNodeCalculateLayout(sub->node(), YGUndefined, YGUndefined, YGDirectionLTR);
  const float sw = YGNodeLayoutGetWidth(sub->node());
  if (x + sw + 4 > w->size().width()) w->placeLayer(sub, {me.left() - sw + 4, rr.y() - 4});
}
}  // namespace

View* openMenu(Window& w, std::vector<MenuItem> items, SkPoint at, View* from) {
  if (!from) from = w.menuOwner();
  w.closeLayersAbove(from);
  bool live = false;
  for (auto& it : items) {
    if (it.preview) live = true;
    for (auto& k : it.kids) if (k.preview) live = true;
  }
  View* v = w.openLayer(std::make_unique<MenuView>(std::move(items), nullptr), at);
  static_cast<MenuView*>(v)->owner = from;
  w.setMenuOf(v, from);
  static_cast<MenuView*>(v)->appear();
  if (live) static_cast<MenuView*>(v)->startAtChecked();
  return v;
}

// ======================================================================= ScrollView

ScrollView::ScrollView() {
  clips = true;
  scrolls = 2;
  YGNodeStyleSetOverflow(node(), YGOverflowScroll);
  fContent = add<View>();
  fContent->shrink(0);
}

void ScrollView::scrollTo(float y) {
  float max = std::max(0.f, fContent->frame().height() - bounds().height());
  y = std::clamp(y, 0.f, max);
  if (y == -scrollOff.y()) return;
  scrollOff.fY = -y;
  invalidate();
  relayout();  // children's window rectangles moved (no size change: only the moved-rect walk runs)
}

bool ScrollView::scroll(const ScrollEvent& e, SkPoint) {
  float max = std::max(0.f, fContent->frame().height() - bounds().height());
  if (max <= 0) return false;
  scrollTo(-scrollOff.y() - (e.precise ? e.dy : e.dy * 40));
  return true;
}

bool ScrollView::dragsLayer(SkPoint p) const {
  return p.x() < bounds().width() - 10 || fContent->frame().height() <= bounds().height() + 0.5f;
}

void ScrollView::paintOver(SkCanvas* c, const Ctx& x) {
  float h = bounds().height(), ch = fContent->frame().height();
  if (ch <= h + 0.5f) return;
  float th = std::max(24.f, h * h / ch), ty = (h - th) * (-scrollOff.y() / (ch - h));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(bounds().width() - 6, ty + 2, 4, th - 4), 2, 2),
               fill(withAlpha(x.th.mut, hovered() ? 0.55f : 0.35f)));
}

// ======================================================================= Tabs

Tabs::Tabs() {
  fBar = add<View>();
  fBar->row().gap(2).padding(0, 0);
  fBody = add<View>();
  fBody->grow();
  YGNodeStyleSetMargin(fBody->node(), YGEdgeTop, 8);
}

View* Tabs::addTab(const std::string& title) {
  int i = (int)fPages.size();
  Button* b = fBar->add<Button>(title, [this, i] { select(i); });
  fButtons.push_back(b);
  View* p = fBody->add<View>();
  p->grow();
  fPages.push_back(p);
  p->setHidden(true);
  if (fSel < 0) select(0);
  return p;
}

void Tabs::select(int i) {
  if (i < 0 || i >= (int)fPages.size()) return;
  if (fSel == i) { fButtons[i]->setOn(true); return; }
  if (fSel >= 0) { fPages[fSel]->setHidden(true); fButtons[fSel]->setOn(false); }
  fSel = i;
  fPages[i]->setHidden(false);
  fButtons[i]->setOn(true);
  if (onSelect) onSelect(i);
}

// ======================================================================= dialog, tooltip, toast

namespace {
class DialogView : public Box {
 public:
  DialogView(std::function<void(int)> done) : Box(Box::Panel2, kWindowCorner, true), fDone(std::move(done)) {
    question = true;
    width(380).padding(18).gap(12);
    outset = 12;
  }
  void finish(int i) {
    auto d = fDone;
    Window* w = window();
    if (w) w->closeLayer(this);
    if (d) d(i);
  }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { finish(-1); return true; }
    if (e.key == Key::Enter) { finish(last); return true; }
    if (e.key == Key::Tab) return false;  // the window moves focus between the buttons
    return true;
  }
  int last = 0;

 private:
  std::function<void(int)> fDone;
};

class Tooltip : public Box {
 public:
  explicit Tooltip(const std::string& t) : Box(Box::None) {
    padding(4, 8);
    YGNodeStyleSetMaxWidth(node(), 280);
    add<Label>(t, 1, Label::Custom)->colorFn = [](const Theme& th) { return th.tipInk; };
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    c->drawRRect(SkRRect::MakeRectXY(bounds(), 4, 4), fill(x.th.tip));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), 4, 4), stroke(x.th.tipEdge, 1));
  }
};

class Toast : public Box {
 public:
  Toast(const std::string& text, int kind, std::vector<Window::NoteButton> buttons, double seconds) : Box(Box::None), fKind(kind), fStays(!buttons.empty() && seconds <= 0), fSmall(!buttons.empty() && seconds > 0), fSeconds(seconds > 0 ? seconds : fStays ? 0 : 4) {
    cursor = Cursor::Point;  // a click closes it
    row().alignItems(1).gap(fSmall ? 8 : 10).padding(fSmall ? 5 : 10, fSmall ? 10 : 14);
    YGNodeStyleSetMaxWidth(node(), fSmall ? 440 : 320);
    if (!fSmall) YGNodeStyleSetMinWidth(node(), 200);
    auto* dot = add<View>();
    dot->width(8).height(8);
    View* in = this;
    if (fStays) { in = add<View>(); in->gap(8).shrink(1).grow(); }
    auto* l = in->add<Label>(text, fSmall ? 1 : 2, Label::Ink);
    l->lines(fStays ? 6 : fSmall ? 2 : 3).shrink(1);
    if (!buttons.empty()) {  // under the text; in a small notice beside it
      View* bs = in->add<View>();
      bs->row().gap(6);
      if (fStays) YGNodeStyleSetFlexWrap(bs->node(), YGWrapWrap);
      for (auto& b : buttons) {
        auto* button = bs->add<Button>(b.label, [this, run = b.run] {
          auto r = run;  // the notice goes first: what the button does may open another one
          window()->closeLayer(this);
          if (r) r();
        });
        if (!fSmall) continue;
        YGNodeStyleSetMaxWidth(button->node(), 170);  // a long device name ends in an ellipsis, the tip has all of it
        button->label()->shrink(1);
        button->tip = b.label;
      }
    }
    outset = 8;
    alpha = 0;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    c->drawRRect(SkRRect::MakeRectXY(bounds(), t.radiusL, t.radiusL), fill(mix(t.panel2, t.glass, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), t.radiusL, t.radiusL), stroke(t.line, 1));
    SkColor dc = fKind == 1 ? t.ok : fKind == 2 ? t.warn : fKind == 3 ? t.over : t.accent;
    SkRect d = children()[0]->frame();
    c->drawCircle(d.centerX(), d.centerY(), 4, fill(dc));
  }
  bool tick(double now) override {
    if (fT0 < 0) {  // first frame: start the fade-in and the stay (4 s) (Window::notify starts the ticks)
      fT0 = now;
      if (fSeconds > 0) wakeAt(now + fSeconds);
    }
    float a = fOut < 0 ? (float)std::min(1.0, (now - fT0) / 0.18) : (float)std::max(0.0, 1 - (now - fOut) / 0.25);
    if (a != alpha) { alpha = a; invalidate(); }
    if (fOut >= 0 && a <= 0) { window()->closeLayer(this); return false; }
    return fOut >= 0 || a < 1;
  }
  void wake(double now) override {
    if (fSmall && fOut < 0) {
      if (fHeld) return;  // it waits while the pointer is on it
      View* top = window()->topLayer();
      if (top && top->describe() == "Splash") { wakeAt(now + fSeconds); return; }  // nobody could see it yet
    }
    leave(now);
  }
  void hoverWithin(bool in) override {
    fHeld = in;
    if (fSmall && !in && fT0 >= 0 && fOut < 0) wakeAt(std::max(fT0 + fSeconds, now() + 1.5));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {  // click dismisses
    if (e.kind == PointerEvent::Down && fOut < 0) leave(now());
    return true;
  }
  bool hitSelf(SkPoint) const override { return true; }

 private:
  void leave(double now) { fOut = now; animate(); }
  int fKind;
  bool fStays, fSmall;  // it waits for a click; it has buttons but goes by itself: one low line
  bool fHeld = false;
  double fSeconds;
  double fT0 = -1, fOut = -1;
};
}  // namespace

View* openDialog(Window& w, const std::string& title, const std::string& body, std::vector<std::string> buttons,
                 std::function<void(int)> done) {
  auto d = std::make_unique<DialogView>(std::move(done));
  DialogView* dv = d.get();
  size_t letters = 0;
  for (auto& b : buttons) letters += b.size() + 4;
  if (letters > 52) d->width(480);  // room for three long answers side by side
  d->add<Label>(title, 4, Label::Ink, 600);
  d->add<Label>(body, 2, Label::Lab);
  View* row = d->add<View>();
  row->row().justify(2).gap(8);
  YGNodeStyleSetMargin(row->node(), YGEdgeTop, 6);
  for (size_t i = 0; i < buttons.size(); ++i) {
    Button* b = row->add<Button>(buttons[i], [dv, i] { dv->finish((int)i); });
    if (i + 1 == buttons.size()) b->setOn(true);  // the default button
  }
  dv->last = (int)buttons.size() - 1;
  View* v = w.openLayer(std::move(d), {0, 0}, true);
  w.focus(nullptr);
  return v;
}

View* openAsk(Window& w, const SkRect& near_, const std::string& title, const std::string& body, std::vector<std::string> buttons,
              std::function<void(int)> done) {
  auto d = std::make_unique<DialogView>(std::move(done));
  DialogView* dv = d.get();
  dv->width(290).padding(12).gap(7);
  dv->dimsUnder = false;
  dv->nearTo = near_;
  d->add<Label>(title, 3, Label::Ink, 600);
  d->add<Label>(body, 2, Label::Lab);
  View* row = d->add<View>();
  row->row().justify(2).gap(6);
  YGNodeStyleSetMargin(row->node(), YGEdgeTop, 3);
  for (size_t i = 0; i < buttons.size(); ++i) {
    auto run = [dv, i] { dv->finish((int)i); };
    if (i + 1 == buttons.size()) row->add<LitButton>(buttons[i], run, 0xffd2453f)->setLit(true);  // the default: Enter
    else row->add<Button>(buttons[i], run);
  }
  dv->last = (int)buttons.size() - 1;
  View* v = w.openLayer(std::move(d), {0, 0}, true);
  w.focus(nullptr);
  return v;
}

std::unique_ptr<View> makeTooltip(const std::string& text) {
  auto t = std::make_unique<Tooltip>(text);
  t->movable = false;
  return t;
}
std::unique_ptr<View> makeToast(const std::string& text, int kind, std::vector<Window::NoteButton> buttons, double seconds) {
  auto t = std::make_unique<Toast>(text, kind, std::move(buttons), seconds);
  t->movable = false;
  return t;
}

}  // namespace fn::ui
