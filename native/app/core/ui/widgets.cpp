// Fortuan Native (task NUI stage 4): see widgets.h.
#include "core/ui/widgets.h"
#include "core/ui/type_value.h"
#include "core/ui/notice_heard.h"
#include "core/ui/materials.h"
#include "core/ui/menu_icons.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cctype>
#include <cstdlib>
#include <cstring>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "yoga/Yoga.h"
#include "core/safe_text.h"

#ifdef __APPLE__
#define FN_MODCLICK "Cmd-click"
#else
#define FN_MODCLICK "Ctrl-click"
#endif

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
// (-1: the grey line of a menu entry, two points under the smallest size)
static float fsOf(const Theme& t, int s) { return s < 0 ? t.fs1 - 2 : s <= 1 ? t.fs1 : s == 2 ? t.fs2 : s == 3 ? t.fs3 : t.fs4; }

// the page's `button` face: vertical gradient, 1px dark border, a light line inside the top edge
// task WLP (Ilja, 22 Dec 2026: "everything looks more alike, flat, the same type of design"): the one face of every button
// in the app. One flat colour, a hairline, the same corners; no gradient and no bevel. On = the colour itself, quieter.
void flatFace(SkCanvas* c, const Theme& t, const SkRect& r, const Face& f) {
  const float rad = f.radius < 0 ? t.radius + 1 : f.radius;
  if (t.flat) {  // the design language: a solid colour, no rim. On = the accent (or the state's own colour) at full strength
    SkColor col = f.on ? litColor(t, f.onColor) : t.strip;
    if (f.down) col = mix(col, SK_ColorBLACK, 0.85f);
    else if (f.hot) col = mix(col, SK_ColorWHITE, 0.93f);
    if (f.dim) col = withAlpha(col, 0.5f);
    const float q = rad >= r.height() / 2 - 1 ? rad : std::min(rad, t.radius + 1);  // a round button in the window pill stays round
    c->drawRRect(SkRRect::MakeRectXY(r, q, q), fill(col));
    return;
  }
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
  if (fSnug) {  // a cut text reports a little less than it needs: down in small steps until it fits
    const float full = st.size;
    for (int i = 1; i <= 5 && fP && fP->didExceedMaxLines(); ++i) {
      st.size = full * (1 - .04f * i);
      fP = win->text().layout(fText, st, w);
    }
  }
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

float Box::cornerRadius() const { return fRadius == kWindowCorner ? windowCorner() : cardCorner(fRadius); }

void Box::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  SkColor col = fFill == Panel ? t.panel : fFill == Panel2 ? t.panel2 : fFill == Display ? t.display : fFill == Chrome ? t.chrome
              : fFill == Line ? t.line : 0;
  const bool win = t.flat && (fRadius == kWindowCorner || !parent());  // the flat look: a window, and a list that floats without a pill, is the panel grey in a line that shows over any panel
  if (win && fFill == Panel2) col = t.panel;
  if (glassBody) col = 0;
  const bool group = t.flat && !win && fFill == Panel;  // a card in a window is its outline: the buttons in it stand on the window's grey
  const float rad = cornerRadius();
  SkRRect rr = SkRRect::MakeRectXY(bounds(), rad, rad);
  if (col) c->drawRRect(rr, fill(col));
  if (fEdge || group) c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), rad, rad), stroke(win ? t.tipEdge : t.line, 1));
}

// ======================================================================= Button

Button::Button(std::string text, std::function<void()> click) : onClick(std::move(click)) {
  cursor = Cursor::Point;
  row().alignItems(1).justify(1).padding(3, 9);
  YGNodeStyleSetMinHeight(node(), 26);  // the page's min-height:26px
  fLabel = add<Label>(std::string(), 2, Label::Custom, 500);
  fLabel->oneLine().center();
  fLabel->colorFn = [this](const Theme& t) { return !enabled() ? t.dis : fOn ? (t.flat ? t.onAccent : 0xffffffff) : t.btnInk; };
  setText(text);
}

// the words without a list arrow typed at their end; `had` says there was one
static std::string withoutArrow(const std::string& t, bool& had) {
  static const std::string kSign = "\xE2\x96\xBE";
  had = t.size() >= kSign.size() && t.compare(t.size() - kSign.size(), kSign.size(), kSign) == 0;
  if (!had) return t;
  size_t n = t.size() - kSign.size();
  while (n > 0 && t[n - 1] == ' ') --n;
  return t.substr(0, n);
}

void Button::setText(const std::string& t) {
  bool had = false;
  const std::string words = withoutArrow(t, had);
  fSaid = had ? t : std::string();
  fLabel->setText(words);
  if (had) drop();
  if (fArrow) YGNodeStyleSetMargin(fArrow->node(), YGEdgeLeft, words.empty() ? 0.f : 5.f);
}

Button* Button::drop() {
  if (fArrow) return this;
  fArrow = add<View>();
  fArrow->width(8).height(8).shrink(0);
  YGNodeStyleSetMargin(fArrow->node(), YGEdgeLeft, fLabel->text().empty() ? 0.f : 5.f);
  return this;
}

void drawListArrow(SkCanvas* c, SkPoint p, SkColor ink) {
  SkPathBuilder b;
  b.moveTo(p.x() - 3, p.y() - 1.5f).lineTo(p.x(), p.y() + 1.5f).lineTo(p.x() + 3, p.y() - 1.5f);
  SkPaint q = stroke(ink, 1.4f);
  q.setStrokeCap(SkPaint::kRound_Cap);
  q.setStrokeJoin(SkPaint::kRound_Join);
  c->drawPath(b.detach(), q);
}

SkColor quietFace(const Theme& t, bool hot) { return withAlpha(t.ink, hot ? 0.11f : 0.055f); }

void Button::paint(SkCanvas* c, const Ctx& x) {
  if (quiet && !fOn && !(fPressed && hovered())) {
    Lit(this, c, x).ready();  // it may have been on: its lamp goes out with it
    const float rad = x.th.radius + 1;
    c->drawRRect(SkRRect::MakeRectXY(bounds(), rad, rad), fill(quietFace(x.th, hovered() && enabled())));
    return;
  }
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
  if (fArrow) {
    const SkRect a = fArrow->frame();
    const SkColor ink = fLabel->colorFn(x.th);
    drawListArrow(c, {a.centerX(), a.centerY() + 0.5f}, fOn || !enabled() ? ink : withAlpha(ink, 0.72f));
  }
  if (!onRightClick || !menuMark) return;
  const SkRect r = bounds();
  SkPathBuilder b;
  b.moveTo(r.right() - 2, r.bottom() - 6).lineTo(r.right() - 2, r.bottom() - 2).lineTo(r.right() - 6, r.bottom() - 2).close();
  c->drawPath(b.detach(), fill(withAlpha(x.th.ink, hovered() ? 0.8f : 0.4f)));
}

static std::string withTip(const std::string& tip, const char* how) { return tip.empty() ? how : tip + " · " + how; }
std::string Dial::hintAt(SkPoint) const { return withTip(tip, "Drag up or down · Shift: fine · Click the number: type · Double-click: default"); }
std::string NumberField::hintAt(SkPoint) const { return fEditing ? "Enter: done · Esc: back" : withTip(tip, "Drag up or down · Shift: fine · Click: type"); }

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
  drawTick(c, x.th, bounds(), std::clamp(fKnob.at(x.now), 0.f, 1.f), hovered());
}

void drawTick(SkCanvas* c, const Theme& t, const SkRect& r, float k, bool hot) {
  const float rad = std::min(t.radius, 3.f);  // the corner of marks
  const SkColor off = fieldBg(t), offEdge = mix(t.lab, t.line, hot ? 0.75f : 0.4f);
  const SkColor on = hot ? mix(t.accentFill, SK_ColorWHITE, 0.88f) : t.accentFill;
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

bool ValueView::typeValue() {
  const std::string now = numberText();
  if (now.empty() || !enabled() || !window()) return false;
  SkRect r = numberRect();
  if (r.isEmpty()) r = SkRect::MakeXYWH(0, bounds().height() / 2 - 8, bounds().width(), 16);
  typeOver(this, r, now, [this](const std::string& t) { if (!typed(t) && window()) window()->notify("\"" + t + "\" is no value of this control", 0); });
  return true;
}
bool ValueView::typed(const std::string& t) {
  float v = fV;
  auto say = format ? format : std::function<std::string(float)>([](float x) { return std::to_string((int)std::lround(x * 100)) + " %"; });
  if (!valueFromText(t, say, fV, stepsNow(), &v)) return false;
  takeTyped(v);
  return true;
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

// ---- the dial (Ilja's picks, 24 Dec 2026; docs/native-ui/controls.md). Every shape means one thing, so a dial can be
// read before its name. The geometry is the review page's drawing: a box of 30 units with the centre in its middle,
// the travel 270 degrees from 135 (bottom left) to 405, the gap at the bottom. Flat: no light, no glow, no screen.
namespace {
constexpr float kPi = 3.14159265f;
constexpr float kNameH = 12, kValueH = 13, kLeadValueH = 13;  // the two lines under a dial (a lead's number is larger)
SkColor line2(const Theme& t) { return mix(t.mut, t.line, 0.25f); }           // a step lighter than the one-pixel line: tracks, cap edges
SkColor capFace(const Theme& t) { return mix(t.btnTop, t.btnBot, 0.5f); }     // the one face of every control (flatFace)
SkColor wellOf(const Theme& t) { return t.light ? shade(t.line, -0.06f) : t.display; }
SkPaint roundCap(SkColor c, float w) {
  SkPaint p = stroke(c, w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  return p;
}
size_t utf8Count(std::string_view s) {
  size_t n = 0;
  for (unsigned char ch : s) n += (ch & 0xC0) != 0x80;
  return n;
}
const std::string kDry = "Dry", kWet = "Wet";
// "16", "+2", "−12", "0.5": a number without a unit, short enough to stand in a cap
bool bareNumber(const std::string& s) {
  if (s.empty() || utf8Count(s) > 4) return false;
  bool digit = false;
  for (size_t i = 0; i < s.size(); ++i) {
    const unsigned char ch = (unsigned char)s[i];
    if (std::isdigit(ch)) { digit = true; continue; }
    if (ch == '.' || ch == '+' || ch == '-') continue;
    if (s.compare(i, 3, "\xE2\x88\x92") == 0) { i += 2; continue; }  // the real minus sign
    return false;
  }
  return digit;
}
// the read-out without its unit ("−6.0 dB" = "−6.0"); a name ("Saw", "1/4 d") stays whole
std::string numberOf(const std::string& s) {
  const size_t sp = s.rfind(' ');
  if (sp == std::string::npos || sp + 1 >= s.size() || std::isdigit((unsigned char)s[sp + 1])) return s;
  if (sp == 0 || !(std::isdigit((unsigned char)s[sp - 1]) || s[sp - 1] == '.')) return s;
  return s.substr(0, sp);
}
}  // namespace

Dial::Dial(std::string name, float size) : fAsked(sizeClass(size)), fSize(fAsked) {
  cursor = Cursor::SizeV;
  alignItems(1).padding(0, 2);
  fName = add<Label>(std::move(name), 1, Label::Lab);
  fValue = fAsked >= kLead ? add<Label>("", 2, Label::Ink, 600) : add<Label>("", 1, Label::Ink);  // the lead's number is larger
  fName->oneLine().center();
  fValue->snug().center();
  fName->height(kNameH);  // two tight lines: a dial is as high as the dials before it were, so no device has to be laid out again
  fValue->height(fAsked >= kLead ? kLeadValueH : kValueH);
  fOn.w.jump(1);
  fOn.to = 1;
  settle();
  refresh();
}

Dial::Style Dial::face() const {
  if (fStyle != Auto) return fStyle;
  if (dryWet || !fSides[0].empty() || !fSides[1].empty()) return Needle;  // a balance between two names
  if (!endless && steps >= 2 && steps <= kMarks) return Scale;           // fixed positions, one mark each
  if (!endless && steps > kMarks && fAsked < kLead && fBare) return Count;  // whole numbers with too many steps to mark
  if (fAsked >= kLead) return Lead;                                      // the big one
  if (moved()) return Moved;                                             // a lane or a modulator moves it
  return Cap;
}

float Dial::room(Style face, float size, size_t sideChars) {
  const float s = sizeClass(size);
  if (face == Needle) return std::max(s, kStd) + 2 * (6.2f * (float)sideChars + 5) + 4;
  return s >= kLead ? 62 : s >= kStd ? 48 : 40;
}

// The layout that belongs to its face. Every dial of a size is equally high, whatever its face: a dial that gets a
// modulator, or a count beside a smooth value, moves nothing around it.
void Dial::bareFace() {
  fOwnFace = true;
  fName->setHidden(true);
  fValue->setHidden(true);
  YGNodeStyleSetPadding(node(), YGEdgeTop, 0);
  minWidth(0);
}

void Dial::settle() {
  if (fOwnFace) return;
  const Style f = face();
  const float S = f == Needle ? std::max(fAsked, kStd) : fAsked;  // a balance is never a trim: its two names need the room
  const bool count = f == Count;
  const float cap = count ? std::round(S * 1.2f) : S;  // the number needs a larger cap; it takes the room of the value line
  const float top = S + 3 + (count ? kValueH : 0);
  size_t chars = std::max(utf8Count(fSides[0]), utf8Count(fSides[1]));
  if (f == Needle && !chars) chars = 3;  // Dry, Wet
  const float w = room(f, S, chars);
  if (fLaid && S == fSize && cap == fCap && top == fTop && w == fMinW && count == fValue->hidden()) return;
  fLaid = true;
  fSize = S;
  fCap = cap;
  fTop = top;
  fMinW = w;
  YGNodeStyleSetPadding(node(), YGEdgeTop, top);
  minWidth(w);
  fValue->setHidden(count);
  fValue->setRole(S < kStd ? Label::Lab : Label::Ink);  // a trim's number is as quiet as its name
  relayout();
  invalidate();
}

void Dial::setStyle(Style st) {
  if (st == fStyle) return;
  fStyle = st;
  settle();
  invalidate();
}

void Dial::setSides(std::string left, std::string right) {
  if (left == fSides[0] && right == fSides[1]) return;
  fSides[0] = std::move(left);
  fSides[1] = std::move(right);
  settle();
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
  // A dial is as wide as its longest number, whatever it shows now: a preset or a hand that changes the value must not
  // move the dials beside it or make a device wider (inst_pics "the box and the device keep their width"). Measured
  // once, when the dial first knows its format: the numbers at nine places of its travel and at its default. At most 8
  // points more than the dial's own room, or as wide as its name; a longer number is set smaller rather than push its
  // neighbours.
  if (format && YGNodeStyleGetWidth(fValue->node()).unit != YGUnitPoint) {
    float most = 0;
    for (int i = 0; i <= 9; ++i) {
      fValue->setText(format(i < 9 ? i / 8.f : std::clamp(defaultValue, 0.f, 1.f)));
      most = std::max(most, fValue->measure(10000, false, 0, false).width());
    }
    if (most > 0) fValue->width(std::min(std::ceil(most) + 1, std::max(room(Cap, fAsked) + 4, fName->measure(10000, false, 0, false).width())));  // 0: no fonts yet (a panel that is being built); the next refresh measures
  }
  fValue->setText(s);
  fBare = bareNumber(s);
  settle();  // what the dial is for may have been set since it was made (steps, dryWet)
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
  if (steps > 1) {  // a dial with states: the pointer goes from mark to mark with a short ease
    const float from = std::round(fLastV * (steps - 1)), to = std::round(fV * (steps - 1));
    if (!fStep.pend && !fStep.w.running(now())) { fStep.to = from; fStep.end(); }
    if (window() && fStep.aim(to, 0.09)) animate();
    else if (!window()) { fStep.to = to; fStep.end(); }
  }
  fLastV = fV;
  if (!fDragging) return;
  if (!fTurning) {
    fTurning = true;
    fTurnT = now();
    if (!endless) fRuler = rulerMarks(format, steps, rulerPoints(), fSize >= kLead, slowText ? 40 : 400);
  }
  fTurned = change(fFrom, fValue->text());
  fTickLeft = std::clamp(fTickLeft + (fV - fTickV) * rulerPoints(), -36.f, 36.f);  // the ruler follows, and ends exactly at the value
  fTickV = fV;
  animate();
}
void Dial::turnStart() {
  fFrom = fValue->text();
  fTurned.clear();
  fTickV = fV;
  fTickLeft = 0;
}

// switched off, a dial fades to the quiet grey; switched on, back to its colour
void Dial::themeChanged() {
  const bool on = enabled();
  if (on == fWasOn) return;
  fWasOn = on;
  if (window() && fOn.aim(on ? 1.f : 0.f, 0.16)) animate();
  else { fOn.to = on ? 1.f : 0.f; fOn.end(); }
}

bool Dial::tick(double t) {
  const float dt = (float)std::clamp(t - fTurnT, 0.0, 0.064), frames = dt * 60;
  fTurnT = t;
  const float to = fTurning ? 1.f : 0.f;
  if (Tween::instant) fTurn = to;
  else fTurn = to > fTurn ? std::min(to, fTurn + dt / 0.22f) : std::max(to, fTurn - dt / 0.16f);
  const float step = std::fabs(fTickLeft) < 0.05f || Tween::instant ? fTickLeft : std::clamp(fTickLeft * (1 - std::pow(0.78f, frames)), -3 * frames, 3 * frames);
  fTickLeft -= step;
  const bool stepping = fStep.step(t), fading = fOn.step(t);
  invalidate();
  return fTurn != to || fTickLeft != 0 || stepping || fading;
}

void Dial::setLook(const DialLook& l) {
  const bool same = l.lane == fLook.lane && l.on == fLook.on && l.mod == fLook.mod && l.live == fLook.live && l.color == fLook.color &&
                    std::fabs(l.lo - fLook.lo) < 0.002f && std::fabs(l.hi - fLook.hi) < 0.002f && std::fabs(l.now - fLook.now) < 0.004f &&
                    l.wave == fLook.wave && l.shown == fLook.shown;
  const bool ruled = l.lane != fLook.lane || l.on != fLook.on || (l.lane && l.on && std::fabs(l.v - fLook.v) >= 0.003f);
  if (same && !ruled) return;
  // only where the modulators hold it now is new: the bar under the dial, or the thin arc around a lead
  const bool nowOnly = !ruled && l.lane == fLook.lane && l.on == fLook.on && l.mod == fLook.mod && l.live == fLook.live && l.color == fLook.color &&
                       l.shown == fLook.shown && std::fabs(l.lo - fLook.lo) < 0.002f && std::fabs(l.hi - fLook.hi) < 0.002f;
  const float v = fLook.v;
  fLook = l;
  if (!ruled) fLook.v = v;
  if (ruled && !fDragging) refresh();
  const SkRect b = bounds();
  const bool was = fMovedFace;
  fMovedFace = moved();
  if (was != fMovedFace) settle();  // a dial that begins or stops being moved changes its face, never its size
  if (nowOnly && face() != Lead) invalidate(SkRect::MakeLTRB(0, fSize - 6, b.width(), fTop));  // only the bar under its cap
  else if (nowOnly) invalidate(SkRect::MakeLTRB(0, 0, b.width(), fTop));
  else invalidate();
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
  const Theme& t = x.th;
  const Style f = face();
  const float V = shown(), S = fCap, k = S / 30;
  // the ring's box stands 2 points under the top, as it always did; a count's larger cap stands in the middle of its room
  const float cx = bounds().width() / 2, cy = f == Count ? 2 + (fTop - 5) / 2 : 2 + S / 2;
  const bool lead = fSize >= kLead, hot = hovered() || fDragging;
  // switched off it is grey; the change is a short fade
  const float on = fOn.at(x.now);
  const SkColor acc = ui::mix(color ? color : t.accent, t.dis, on), ink = ui::mix(t.ink, t.mut, on);
  const SkColor track = line2(t), mark = ui::mix(t.mut, t.dis, on);
  const SkColor mc = ui::mix(fLook.color ? fLook.color : color ? color : t.accent, t.dis, on);  // what moves it
  const SkColor face0 = capFace(t), capCol = hot ? ui::mix(face0, t.light ? SK_ColorBLACK : SK_ColorWHITE, 0.93f) : face0;
  // line widths in points: the page's, which are a little finer on the lead and never thinner than a hairline on a trim
  const float trW = lead ? 2.2f : std::max(1.4f, 1.8f * k), hairW = lead ? 1.7f : std::max(1.1f, 1.25f * k);
  const float ptrW = lead ? 2.3f : std::max(1.4f, 1.8f * k), tkW = std::max(1.f, 1.1f * k);

  auto P = [&](float deg, float r) { const float a = deg * kPi / 180; return SkPoint{cx + std::cos(a) * r * k, cy + std::sin(a) * r * k}; };
  auto arc = [&](float r, float a0, float a1, const SkPaint& p) {
    if (a1 < a0) std::swap(a0, a1);
    if (a1 - a0 < 0.5f) return;
    c->drawArc(SkRect::MakeLTRB(cx - r * k, cy - r * k, cx + r * k, cy + r * k), a0, a1 - a0, false, p);
  };
  auto ray = [&](float deg, float r0, float r1, const SkPaint& p) { c->drawLine(P(deg, r0), P(deg, r1), p); };
  auto cap = [&](float r) {
    c->drawCircle(cx, cy, r * k, fill(capCol));
    c->drawCircle(cx, cy, r * k, stroke(track, 1));
  };
  const float av = 135 + 270 * V, from = bipolar ? 270.f : rev ? 405.f : 135.f;
  // while the change stands inside the cap, the pointer is short and at the rim
  const bool chg = fTurn > 0 && turnNumber && !fTurned.empty() && (f == Cap || f == Lead || f == Moved || f == Needle);
  const float pull = chg ? fTurn : 0;
  float capR = 0;  // the cap the change is written in (0 = none)

  if (endless) {  // goes round and round: a closed ring and the pointer, marks around it while it is turned
    const float a = -90 + 360 * V;
    c->drawCircle(cx, cy, 12.6f * k, stroke(track, hairW));
    if (fTurn > 0) {
      const int n = steps > 1 ? std::min(steps, 48) : 24;
      for (int i = 0; i < n; ++i) ray(-90 + 360.f * i / n, 13.4f, 14.6f, stroke(withAlpha(ink, 0.45f * fTurn), 1));
    }
    cap(capR = 9.6f);
    ray(a, 4 + 3 * pull, 8.5f, roundCap(ink, ptrW));
  } else switch (f) {
    case Lead:  // notch and ring: the cap fills the dial, the value is a thread at its rim
      arc(12.9f, 135, 405, roundCap(track, hairW));
      arc(12.9f, from, av, roundCap(acc, hairW));
      cap(capR = 10.6f);
      ray(av, 5.8f + 1.6f * pull, 9.3f, roundCap(ink, ptrW));
      break;
    case Scale: {  // cap and scale: one mark for each position, the pointer on the chosen one
      const int n = std::max(1, steps - 1), at = std::clamp((int)std::lround(V * n), 0, n);
      const float shownAt = fStep.pend || fStep.w.running(x.now) ? fStep.at(x.now) : (float)at;
      for (int i = 0; i <= n; ++i) {
        if (i == at) ray(135 + 270.f * i / n, 11, 13.6f, roundCap(acc, std::max(1.5f, 2 * k)));
        else ray(135 + 270.f * i / n, 11, 13.6f, roundCap(mark, tkW));
      }
      cap(8.6f);
      ray(135 + 270 * shownAt / n, 2.8f, 7.4f, roundCap(ink, ptrW));
      break;
    }
    case Count: {  // the number in the cap, a dot on the ring for its place
      arc(12.7f, 135, 405, roundCap(track, hairW));
      arc(12.7f, from, av, roundCap(acc, hairW));
      cap(10.5f);
      c->drawCircle(P(av, 12.7f), 1.7f * k, fill(ink));
      const std::string num = numberOf(fValue->text());
      SkFont nf = x.text.inter(600, 8.2f * k);
      const float room = 2 * 10.5f * k - 5;
      float nw = utf8::width(nf, num);
      if (nw > room && nw > 0) { nf.setSize(std::max(5.5f, nf.getSize() * room / nw)); nw = utf8::width(nf, num); }
      utf8::draw(c, num, cx - nw / 2, cy + nf.getSize() * 0.36f, nf, fill(ink));
      break;
    }
    case Moved:  // cap with its bar: the dial is what is set, the bar under it is what it does now
      ray(135, 11.8f, 13.6f, roundCap(mark, tkW));
      ray(405, 11.8f, 13.6f, roundCap(mark, tkW));
      cap(capR = 9.3f);
      ray(av, 4.4f + 2.6f * pull, capR - 1.1f, roundCap(ink, ptrW));
      break;
    case Needle: {  // a balance: no cap, a hand that points at the side that gets more; that side's name is the brighter one
      arc(11.4f, 135, 405, roundCap(track, trW));
      arc(11.4f, 270, av, roundCap(acc, trW));
      ray(270, 12.6f, 14.4f, roundCap(mark, tkW));
      ray(av, 0, 9.6f, roundCap(ink, std::max(1.2f, 1.5f * k)));
      c->drawCircle(cx, cy, 1.9f * k, fill(ink));
      const std::string& l = dryWet && fSides[0].empty() ? kDry : fSides[0];
      const std::string& r = dryWet && fSides[1].empty() ? kWet : fSides[1];
      SkFont sf = x.text.ui();
      sf.setSize(10.5f);
      const float off = 19 * k, base = cy + 3.8f;
      utf8::draw(c, l, cx - off - utf8::width(sf, l), base, sf, fill(withAlpha(ink, 0.42f + 0.58f * (1 - V))));
      utf8::draw(c, r, cx + off, base, sf, fill(withAlpha(ink, 0.42f + 0.58f * V)));
      break;
    }
    default:  // cap and pointer, the standard
      arc(12.6f, 135, 405, roundCap(track, trW));
      arc(12.6f, from, av, roundCap(acc, trW));
      cap(capR = 9.6f);
      ray(av, 4 + 3 * pull, 8.5f, roundCap(ink, ptrW));
      break;
  }

  // ---- what moves by itself shows it
  const bool mv = moved(), runs = fLook.mod && (fLook.live || fLook.shown);
  if (mv && f == Lead) {  // a lead: a second thin arc outside its ring, as far as the modulators push it, and where it is now
    if (fLook.mod) {
      const float a = std::clamp(V + fLook.lo, 0.f, 1.f), b = std::clamp(V + fLook.hi, 0.f, 1.f);
      arc(14.6f, 135 + 270 * a, std::max(135 + 270 * a + 2, 135 + 270 * b), roundCap(withAlpha(mc, 0.55f), 2));
      if (runs) c->drawCircle(P(135 + 270 * std::clamp(V + fLook.now, 0.f, 1.f), 14.6f), 2.1f, fill(mc));
    }
  } else if (mv) {  // the bar under the cap, in the foot of the ring: the whole travel; where it is set, how far it gets moved, where it is now
    const float bh = S < kStd ? 3 : 4, bw = std::min(40.f, bounds().width() - 4), x0 = cx - bw / 2, y0 = cy + S / 2 - 1 - bh;
    c->drawRect(SkRect::MakeXYWH(x0, y0, bw, bh), fill(wellOf(t)));
    if (fLook.mod) {
      const float a = x0 + bw * std::clamp(V + fLook.lo, 0.f, 1.f), b = x0 + bw * std::clamp(V + fLook.hi, 0.f, 1.f);
      c->drawRect(SkRect::MakeLTRB(a, y0, std::max(b, a + 1), y0 + bh), fill(withAlpha(mc, 0.38f)));
    }
    const float xs = std::clamp(x0 + bw * V, x0 + 0.5f, x0 + bw - 0.5f);
    c->drawRect(SkRect::MakeLTRB(xs - 0.5f, y0 - 1, xs + 0.5f, y0 + bh), fill(ink));
    if (runs) {
      const float xn = std::clamp(x0 + bw * std::clamp(V + fLook.now, 0.f, 1.f), x0 + 1.5f, x0 + bw - 1.5f);
      c->drawRect(SkRect::MakeLTRB(xn - 1.5f, y0, xn + 1.5f, y0 + bh), fill(mc));
    } else if (!fLook.mod) {  // a lane alone: it stands where the lane has it, and the bar is filled up to there
      c->drawRect(SkRect::MakeLTRB(x0, y0, xs, y0 + bh), fill(withAlpha(mc, 0.38f)));
      c->drawRect(SkRect::MakeLTRB(xs - 0.5f, y0 - 1, xs + 0.5f, y0 + bh), fill(ink));
    }
  }
  // the modulators' curve over one cycle, in the foot of the cap where the pointer never stands (the travel's gap), with
  // a dot for now in its middle: a flat line in the modulator's colour. It steps aside while the change is written there
  if (mv && runs && fLook.wave && !endless && (f == Moved || f == Lead) && fTurn < 1) {
    const float cr = (f == Lead ? 10.6f : 9.3f) * k, gy = cy + cr * 0.58f, hw = cr * 0.6f, amp = std::min(2.8f, cr * 0.2f);
    const float span = std::max({0.02f, std::fabs(fLook.lo), std::fabs(fLook.hi)}), al = 1 - fTurn;
    SkPathBuilder pb;
    for (int i = 0; i < DialLook::kWave; ++i) {
      const float px = cx - hw + 2 * hw * i / (DialLook::kWave - 1), py = gy - std::clamp(fLook.w[i] / span, -1.f, 1.f) * amp;
      if (i) pb.lineTo(px, py); else pb.moveTo(px, py);
    }
    SkPaint wp = stroke(withAlpha(mc, 0.9f * al), std::max(1.f, 1.1f * std::min(k, 1.2f)));
    wp.setStrokeJoin(SkPaint::kRound_Join);
    wp.setStrokeCap(SkPaint::kRound_Cap);
    c->drawPath(pb.detach(), wp);
    c->drawCircle(cx, gy - std::clamp(fLook.now / span, -1.f, 1.f) * amp, std::max(1.3f, 1.5f * std::min(k, 1.2f)), fill(withAlpha(ink, al)));
  }
  if (fLook.lane) {  // automated: a red dot at the top right, hollow while the lane is off
    const float R = S / 2 - 1.5f;
    const SkPoint q{cx + R * 0.86f + 2, cy - R * 0.86f - 1};
    if (fLook.on) c->drawCircle(q, 2.6f, fill(0xffff6b5e));
    else c->drawCircle(q, 2.2f, stroke(t.mut, 1.2f));
  }

  // ---- while the hand turns it: how far it has been turned, inside the cap, and the ruler under the dial
  if (fTurn <= 0) return;
  if (chg) {  // it pops up, a little too far and back
    const float kk = fTurn - 1, pop = fTurning ? 1 + 2.7f * kk * kk * kk + 1.7f * kk * kk : fTurn;
    const float r = capR > 0 ? capR * k : 6.5f * k;
    SkFont tf = x.text.inter(600, std::clamp(r * 0.62f, 6.5f, 11.f));
    const float w = utf8::width(tf, fTurned), roomW = 2 * r - 3;
    if (w > roomW && w > 0) tf.setSize(tf.getSize() * roomW / w);
    const float fw = std::min(w, roomW);
    c->save();
    c->translate(cx, (capR > 0 ? cy : cy + 8.6f * k) + 3 * (1 - fTurn));  // a needle has no cap: under its hub, in the gap
    c->scale(0.7f + 0.3f * pop, 0.7f + 0.3f * pop);
    utf8::draw(c, fTurned, -fw / 2, tf.getSize() * 0.36f, tf, fill(withAlpha(t.ink, 0.92f * fTurn)));
    c->restore();
  }
  if (f != Scale && f != Count && !endless && !(mv && f != Lead)) {  // a scale shows its steps itself; a bar stands where the ticks would
    // the value stands at the needle, the marks at the round values around it (50, 55, 60): what the number says can be read off
    const float y = cy + S / 2 - 2.6f, hw = std::min(rulerHalf(), bounds().width() / 2 - 1), pts = rulerPoints();
    const float at = fTickV - fTickLeft / pts, big = lead ? 1.25f : 1.f;
    for (const RulerMark& m : fRuler) {
      const float px = (m.t - at) * pts;
      if (std::fabs(px) > hw) continue;
      const float edge = std::clamp((hw - std::fabs(px)) / (hw * 0.3f), 0.f, 1.f);
      const float h = (m.size == 2 ? 3.6f : m.size == 1 ? 2.2f : 1.4f) * big, al = m.size == 2 ? 0.85f : m.size == 1 ? 0.55f : 0.36f;
      c->drawRect(SkRect::MakeXYWH(cx + px - 0.5f, y, 1, h), fill(withAlpha(t.ink, al * edge * fTurn)));
    }
    c->drawRect(SkRect::MakeXYWH(cx - 0.75f, y - (S < kStd ? 1.7f : 2.4f), 1.5f, S < kStd ? 1.4f : 2), fill(withAlpha(acc, fTurn)));
  }
}

SkRect Dial::numberRect() const {
  if (face() == Count) return SkRect::MakeEmpty();  // it stands in the cap, which is turned: Cmd-click opens it
  return fValue->hidden() ? SkRect::MakeEmpty() : fValue->frame();
}
void Dial::takeTyped(float v) {
  if (onPress) onPress();
  setValue(snapped(v), true);
  if (onRelease) onRelease();
  if (onDone) onDone();
  refresh();
}
bool Dial::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && e.clicks < 2 && ((e.mods & kPrimary) || numberRect().contains(p.x(), p.y()))) {
    fTypeWait = true;
    fTypeP = p;
    return true;
  }
  if (fTypeWait) {
    if (e.kind == PointerEvent::Up) { fTypeWait = false; typeValue(); return true; }
    if (e.kind != PointerEvent::Move || std::hypot(p.x() - fTypeP.x(), p.y() - fTypeP.y()) < 3) return true;
    fTypeWait = false;  // a drag after all
    PointerEvent d = e;
    d.kind = PointerEvent::Down;
    d.button = 0;
    d.clicks = 1;
    d.mods &= ~kPrimary;
    press(d, fTypeP);
  }
  return press(e, p);
}
bool Dial::press(const PointerEvent& e, SkPoint p) {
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

// ---- the slider (Ilja's picks, 24 Dec 2026; docs/native-ui/controls.md). One family, all flat: a bar on the well that
// fills in the control's colour, the number inside at its right end. No groove, no knob, no light.
namespace {
constexpr float kBarH = 16;     // every bar and every block
constexpr float kNameGap = 8;   // between the name in front and the bar
float barR(const Theme& t) { return std::clamp(t.radius - 1, 1.f, 3.f); }

// what a device's parameter shows on its slider, as on its dial: the red dot of its lane (hollow while the lane is off),
// how far the modulators push it as a thin line along the lower edge, and a short block where they hold it now
void sliderMarks(SkCanvas* c, const Theme& t, const DialLook& k, const SkRect& b, float l, float e, float v, SkColor own) {
  if (k.mod) {
    const SkColor mc = k.color ? k.color : own;
    const float a = l + (e - l) * std::clamp(v + k.lo, 0.f, 1.f), z = l + (e - l) * std::clamp(v + k.hi, 0.f, 1.f);
    c->drawRect(SkRect::MakeLTRB(a, b.bottom() - 2, std::max(z, a + 2), b.bottom()), fill(mc));
    if (k.live || k.shown) {
      const float xn = std::clamp(l + (e - l) * std::clamp(v + k.now, 0.f, 1.f), b.left() + 1.5f, b.right() - 1.5f);
      c->drawRect(SkRect::MakeLTRB(xn - 1.5f, b.bottom() - 5, xn + 1.5f, b.bottom()), fill(mix(mc, t.ink, 0.45f)));
    }
  }
  if (k.lane) {
    const SkPoint q{b.right() - 3.5f, b.top() + 3.5f};
    if (k.on) c->drawCircle(q, 2.2f, fill(0xffff6b5e));
    else c->drawCircle(q, 1.9f, stroke(t.mut, 1.1f));
  }
}
}  // namespace

// About how wide Inter writes a name at the size of a control's name. A column of sliders gets one name width from it
// before anything is drawn (a view has no fonts until it is in a window). A little too wide rather than too narrow.
float Slider::nameRoom(std::string_view s) {
  float em = 0;
  for (size_t i = 0; i < s.size();) {
    const unsigned char ch = (unsigned char)s[i];
    const size_t n = std::max<size_t>(1, utf8::charLen(s, i));
    if (n > 1) em += 0.64f;
    else if (std::strchr("iljI.,:;'|! ", ch)) em += 0.30f;
    else if (std::strchr("ftr()[]-/1", ch)) em += 0.40f;
    else if (std::strchr("mwMW%@", ch)) em += 0.90f;
    else if (std::isupper(ch) || std::isdigit(ch)) em += 0.68f;
    else em += 0.59f;
    i += n;
  }
  return std::ceil(em * 11 + 1);
}

Slider::Slider(float w) {
  width(w).height(18);
  cursor = Cursor::SizeH;
  fOn.w.jump(1);
  fOn.to = 1;
}

void Slider::setLook(Look l, std::string name) {
  fLook = l;
  fName = std::move(name);
  height(l == Flat ? 24 : 18);
  cursor = l == Blocks ? Cursor::Point : Cursor::SizeH;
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

void Slider::setRead(std::string s) {
  if (s == fRead) return;
  fRead = std::move(s);
  invalidate();
}

float Slider::nameCol() const { return fLook < Named || fName.empty() ? 0 : std::max(nameWidth, nameRoom(fName)) + kNameGap; }

int Slider::blocks() const { return std::max(2, !options.empty() ? (int)options.size() : steps); }

SkRect Slider::bar() const {
  const SkRect r = bounds();
  const float y = std::round((r.height() - kBarH) / 2);
  if (fLook == Plain) return SkRect::MakeLTRB(5, y, r.width() - 5, y + kBarH);  // its travel is where it always was: 7 points inside each end
  if (fLook == Text) return SkRect::MakeLTRB(0, y, r.width(), y + kBarH);
  if (fLook == Flat) return SkRect::MakeWH(r.width(), r.height());
  const float l = std::min(nameCol(), r.width() - 24), e = r.width() - (fLook == Blocks && options.empty() ? numberRoom : 0);
  return SkRect::MakeLTRB(l, y, std::max(l + 8, e), y + kBarH);
}

SkRect Slider::block(int k) const {
  const SkRect b = bar();
  const int n = blocks();
  const float w = (b.width() - 2 * (n - 1)) / n;
  return SkRect::MakeXYWH(b.left() + k * (w + 2), b.top(), w, b.height());
}

std::string Slider::hintAt(SkPoint p) const {
  if (fLook != Blocks) return withTip(tip, steps > 1 ? "Drag: it clicks from one to the next · Double-click: default" : numberText().empty() ? "Drag · Double-click: default" : fLook == Plain ? "Drag · " FN_MODCLICK ": type · Double-click: default" : "Drag · Click the number: type · Double-click: default");
  const SkRect b = bar();
  const int n = blocks(), k = std::clamp((int)std::floor((p.x() - b.left()) / std::max(1.f, b.width()) * n), 0, n - 1);
  const std::string name = !tip.empty() ? tip : fName;
  return p.x() >= b.left() && k < (int)options.size() ? name + ": " + options[(size_t)k] : withTip(name, "Click a block");
}

// switched off, a slider fades to the quiet grey; switched on, back to its colour
void Slider::themeChanged() {
  const bool on = enabled();
  if (on == fWasOn) return;
  fWasOn = on;
  if (window() && fOn.aim(on ? 1.f : 0.f, 0.16)) animate();
  else { fOn.to = on ? 1.f : 0.f; fOn.end(); }
}

void Slider::valueChanged() {
  const int n = fLook == Blocks ? blocks() : 0;
  if (n > 1) {  // the filled block slides to the next one
    const float from = std::round(fLastV * (n - 1)), to = std::round(fV * (n - 1));
    if (!fStep.pend && !fStep.w.running(now())) { fStep.to = from; fStep.end(); }
    if (window() && fStep.aim(to, 0.09)) animate();
    else if (!window()) { fStep.to = to; fStep.end(); }
  }
  fLastV = fV;
}

bool Slider::tick(double t) {
  const bool a = fStep.step(t), b = fOn.step(t);
  invalidate();
  return a || b;
}

bool Slider::key(const KeyEvent& e) {
  const int n = fLook == Blocks ? blocks() : steps;
  if (n > 1) {  // one state for each press
    const int d = e.key == Key::Up || e.key == Key::Right ? 1 : e.key == Key::Down || e.key == Key::Left ? -1 : 0;
    if (d) { setValue(std::round(std::clamp(fV + (float)d / (n - 1), 0.f, 1.f) * (n - 1)) / (n - 1), true); if (onDone) onDone(); return true; }
  }
  return ValueView::key(e);
}

void Slider::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const SkRect r = bounds(), b = bar();
  const bool hot = (hovered() || fDragging) && enabled();
  const float on = fOn.at(x.now), V = fV, rad = barR(t);
  const SkColor own = color ? color : t.accent, kc = mix(own, t.dis, on), well = wellOf(t);
  const SkColor full = mix(kc, well, hot ? 0.44f : 0.34f), ink = mix(t.ink, t.dis, on), lab = mix(t.lab, t.dis, on);
  const float l = b.left() + 2, e = b.right() - 2, mid = (l + e) / 2;
  char pc[16];
  std::snprintf(pc, sizeof pc, "%d %%", (int)std::lround(V * 100));
  const std::string read = !fRead.empty() ? fRead : format ? format(V) : pc;
  SkFont nf = x.text.ui(), vf = x.text.ui();
  nf.setSize(t.fs1);
  vf.setSize(fLook == Flat ? 11.5f : 10.5f);
  auto fit = [](SkFont& f, const std::string& s, float room) {  // a text a little too wide is written a little smaller, never cut
    const float w = utf8::width(f, s);
    if (w <= room || w <= 0) return w;
    f.setSize(std::max(7.f, f.getSize() * room / w));
    return utf8::width(f, s);
  };
  const float base = b.centerY() + vf.getSize() * 0.36f;

  if (fLook >= Named && !fName.empty()) {  // the name in front
    fit(nf, fName, b.left() - kNameGap + 2);
    utf8::draw(c, fName, 0, r.centerY() + nf.getSize() * 0.36f, nf, fill(lab));
  }

  if (fLook == Blocks) {  // a choice: one block for each option, the chosen one filled; an amount in steps fills up to its value
    const int n = blocks(), at = std::clamp((int)std::lround(V * (n - 1)), 0, n - 1);
    const bool amount = options.empty();
    const float pos = fStep.pend || fStep.w.running(x.now) ? fStep.at(x.now) : (float)at;
    for (int k = 0; k < n; ++k) c->drawRRect(SkRRect::MakeRectXY(block(k), rad, rad), fill(well));
    const SkRect b0 = block(0);
    const float step = b0.width() + 2;
    if (amount) {  // filled up to the value: whole blocks, and the one that is on its way
      for (int k = 0; k < n; ++k) {
        const float a = std::clamp(pos - (float)k + 1, 0.f, 1.f);
        if (a > 0) c->drawRRect(SkRRect::MakeRectXY(block(k), rad, rad), fill(mix(full, well, a)));
      }
    } else {
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b0.left() + pos * step, b0.top(), b0.width(), b0.height()), rad, rad), fill(full));
      for (int k = 0; k < n; ++k) {
        const SkRect q = block(k);
        SkFont f = vf;
        const float w = fit(f, options[(size_t)k], q.width() - 4);
        utf8::draw(c, options[(size_t)k], q.centerX() - w / 2, q.centerY() + f.getSize() * 0.36f, f, fill(k == at || (k == fHot && hot) ? ink : lab));
      }
    }
    if (amount) {
      const float w = fit(vf, read, numberRoom - 4);
      utf8::draw(c, read, r.right() - w, base, vf, fill(ink));
      fNumL = r.right() - w, fNumR = r.right();
    }
    sliderMarks(c, t, fMarks, b, l, e, V, kc);
    return;
  }

  if (fLook == Under) {  // two ways from the middle: the number over a thin line that grows out of the middle mark
    const float xv = l + (e - l) * V, y = b.bottom() - 2;
    c->drawRect(SkRect::MakeLTRB(b.left(), y, b.right(), y + 2), fill(line2(t)));
    c->drawRect(SkRect::MakeLTRB(mid - 0.5f, y - 3, mid + 0.5f, y + 2), fill(mix(t.mut, t.dis, on)));
    if (std::fabs(xv - mid) > 0.5f) c->drawRect(SkRect::MakeLTRB(std::min(xv, mid), y, std::max(xv, mid), y + 2), fill(kc));
    if (hot) c->drawRect(SkRect::MakeLTRB(xv - 0.75f, y - 3, xv + 0.75f, y + 2), fill(ink));  // under the hand: where it stands
    const float w = fit(vf, read, b.width() - 4);
    utf8::draw(c, read, b.centerX() - w / 2, b.top() + 9.5f, vf, fill(ink));
    fNumL = b.centerX() - w / 2, fNumR = b.centerX() + w / 2;
    sliderMarks(c, t, fMarks, b, l, e, V, kc);
    return;
  }

  // the bar that fills (Plain, Named, and Text and Flat with the name inside)
  const SkRRect rr = SkRRect::MakeRectXY(b, rad, rad);
  c->drawRRect(rr, fill(quiet ? quietFace(t, hot) : well));
  const float xv = V <= 0 ? b.left() : V >= 1 ? b.right() : l + (e - l) * V;  // empty at nothing, full at all
  c->save();
  c->clipRRect(rr, true);
  const float a = bipolar ? std::min(xv, mid) : fromEnd ? xv : b.left(), z = bipolar ? std::max(xv, mid) : fromEnd ? b.right() : xv;
  if (z - a > 0.5f) c->drawRect(SkRect::MakeLTRB(a, b.top(), z, b.bottom()), fill(full));
  if (bipolar) c->drawRect(SkRect::MakeLTRB(mid - 0.5f, b.top(), mid + 0.5f, b.bottom()), fill(line2(t)));
  if (steps > 2 && steps <= 24)  // it clicks: a faint mark at each state
    for (int k = 1; k < steps - 1; ++k) {
      const float xs = l + (e - l) * k / (steps - 1);
      c->drawRect(SkRect::MakeLTRB(xs - 0.5f, b.bottom() - 3, xs + 0.5f, b.bottom()), fill(line2(t)));
    }
  if (fDragging) c->drawRect(SkRect::MakeLTRB(std::clamp(xv, b.left() + 0.5f, b.right() - 0.5f) - 0.5f, b.top(), std::clamp(xv, b.left() + 0.5f, b.right() - 0.5f) + 0.5f, b.bottom()), fill(ink));
  c->restore();
  const bool inside = fLook == Text || fLook == Flat;
  float nx = b.right();  // where the number begins: a name inside is cut there
  if (fLook != Plain || (number && fDragging)) {
    const float px = (fLook == Flat ? 8 : 6) + (fMarks.lane ? 5 : 0);
    const float w = fit(vf, read, b.width() - 2 * px);
    nx = b.right() - px - w;
    utf8::draw(c, read, nx, base, vf, fill(ink));
    fNumL = nx, fNumR = nx + w;
  }
  if (inside && !fName.empty()) {
    const float px = fLook == Flat ? 8 : 6;
    SkFont f = vf;
    c->save();
    c->clipRect(SkRect::MakeLTRB(b.left(), b.top(), nx - 6, b.bottom()));
    utf8::draw(c, fName, b.left() + px, base, f, fill(ink));
    c->restore();
  }
  sliderMarks(c, t, fMarks, b, l, e, V, kc);
}

// the number: at the right end of a bar, in the middle over a thin line, behind the blocks of an amount
SkRect Slider::numberRect() const {
  if (fNumR <= fNumL || (fLook == Plain && !number) || (fLook == Blocks && !options.empty())) return SkRect::MakeEmpty();
  const SkRect b = bar();
  return SkRect::MakeLTRB(fNumL - 3, b.top(), fNumR + 3, b.bottom());
}
std::string Slider::numberText() const {
  if (fLook == Blocks && !options.empty()) return {};
  if (format) return format(fV);
  if (fRead.empty() || std::fabs(readNumber(fRead).v - fV * 100) < 1) return std::to_string((int)std::lround(fV * 100)) + " %";
  return {};  // what stands there was worked out elsewhere: nobody knows the way back
}
void Slider::takeTyped(float v) {
  if (onPress) onPress();
  setValue(snapped(v), !onRelease);
  if (onRelease && onDrag) onDrag(fV);
  if (onRelease && onChange) onChange(fV);
  if (onLetGo) onLetGo();
  if (onDone) onDone();
}
bool Slider::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0 && e.clicks < 2 && ((e.mods & kPrimary) || (fLook != Plain && numberRect().contains(p.x(), p.y()))) && !numberText().empty()) {
    fTypeWait = true;
    fTypeP = p;
    return true;
  }
  if (fTypeWait) {
    if (e.kind == PointerEvent::Up) { fTypeWait = false; typeValue(); return true; }
    if (e.kind != PointerEvent::Move || std::hypot(p.x() - fTypeP.x(), p.y() - fTypeP.y()) < 3) return true;
    fTypeWait = false;  // a drag after all
    PointerEvent d = e;
    d.kind = PointerEvent::Down;
    d.button = 0;
    d.clicks = 1;
    press(d, p);
  }
  return press(e, p);
}
bool Slider::press(const PointerEvent& e, SkPoint p) {
  const SkRect b = bar();
  auto blockAt = [&] { const int n = blocks(); return std::clamp((int)std::floor((p.x() - b.left()) / std::max(1.f, b.width()) * n), 0, n - 1); };
  auto move = [&] {
    if (fLook == Blocks) setValue((float)blockAt() / (blocks() - 1), !onRelease);
    else setValue(snapped((p.x() - b.left() - 2) / std::max(1.f, b.width() - 4)), !onRelease);
    if (onRelease && onDrag) onDrag(fV);
  };
  if (e.kind == PointerEvent::Move && !fDragging) {
    if (fLook == Blocks) {
      const int k = p.x() >= b.left() ? blockAt() : -1;
      if (k != fHot) { fHot = k; invalidate(); }
    }
    return false;
  }
  if (e.kind == PointerEvent::Down && e.button == 1 && onMenu) {
    const SkRect w = winRect();
    onMenu({w.left() + p.x(), w.top() + p.y()});
    return true;
  }
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks >= 2) { setValue(defaultValue, true); if (onDone) onDone(); return true; }
    if (fLook >= Named && p.x() < b.left() - 3) return false;  // on its name: nothing jumps
    fDragging = true;
    if (onPress) onPress();
    move();
    invalidate();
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

// ---- the Mixer's fader
namespace {
// a groove sunk into the surface: darker than what is around it, a shadow under its upper edge, light on the lower
void groove(SkCanvas* c, const Theme& t, const SkRect& r, float rad) {
  const SkRRect rr = SkRRect::MakeRectXY(r, rad, rad);
  if (t.flat) { c->drawRRect(rr, fill(t.well)); return; }  // the flat look: sunk = one grey step darker, nothing else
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
  const float rad = t.flat ? t.radius + 1 : t.radius;  // a control's corner
  const bool calm = quiet && !fEditing;
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(calm ? quietFace(t, hovered()) : fieldBg(t)));
  if (!calm) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad),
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
  if (fEditing && fAll) c->drawRect(SkRect::MakeLTRB(x0 - 1, 4, x0 + vw + 1, r.height() - 4), fill(withAlpha(t.accent, 0.35f)));
  fP->paint(c, x0, std::round((r.height() - fP->getHeight()) / 2));
  if (up) up->paint(c, x0 + vw + 3, std::round((r.height() - up->getHeight()) / 2) + 0.5f);
  if (fEditing) c->drawRect(SkRect::MakeXYWH(x0 + vw + 1, 4, 1, r.height() - 8), fill(t.ink));
}

bool NumberField::pointer(const PointerEvent& e, SkPoint p) {
  if (fEditing) return e.kind == PointerEvent::Down;
  if (e.kind == PointerEvent::Down && e.button == 0) {
    if (e.clicks >= 2) {
      fEdit = shown();
      fEditing = fAll = true;
      invalidate();
      return true;
    }
    fDrag = true;
    fTurned = false;
    fX0 = p.x();
    fY0 = p.y();
    fV0 = fValue;
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    if (!fTurned && std::fabs(p.y() - fY0) < 3 && std::fabs(p.x() - fX0) < 3) return true;
    if (!fTurned) { fTurned = true; fY0 = p.y(); }
    double k = (e.mods & kShift) ? 0.1 : 1;
    setValue(fV0 + std::round((fY0 - p.y()) * k) * step, true);
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) {  // a click: type
    fDrag = false;
    if (!fTurned) { fEdit = shown(); fEditing = fAll = true; invalidate(); }
    return true;
  }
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
    if (e.key == Key::Backspace) { if (fAll) fEdit.clear(); else utf8::pop(fEdit); fAll = false; invalidate(); return true; }
    return e.key != Key::Tab;
  }
  double st = (e.mods & kShift) ? step * 10 : step;
  if (e.key == Key::Up) { setValue(fValue + st, true); return true; }
  if (e.key == Key::Down) { setValue(fValue - st, true); return true; }
  if (e.key == Key::Enter) { fEdit = shown(); fEditing = fAll = true; invalidate(); return true; }
  return false;
}

bool NumberField::text(const TextEvent& e) {
  if (e.composing) return true;
  if (!fEditing) {  // typing a digit starts editing (as the page's value boxes do)
    if (e.utf8.empty() || !(std::isdigit((unsigned char)e.utf8[0]) || e.utf8[0] == '-' || e.utf8[0] == '.')) return false;
    fEditing = true;
    fEdit.clear();
  }
  if (fAll && !e.utf8.empty()) { fEdit.clear(); fAll = false; }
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
  const float rad = t.flat ? t.radius + 1 : t.radius;  // a control's corner
  const bool calm = quiet && !focused();
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(calm ? quietFace(t, hovered()) : fieldBg(t)));
  if (!calm) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), stroke(focused() ? typingEdge(t) : t.line, 1));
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
  void setActive(bool on) {
    active = on;
    invalidate();
    for (Label* l : fQuiet) l->refresh();
  }
  bool pictured() const { return fIt.icon || fGlyph; }
  Label* subLabel = nullptr;  // its grey line and the box of its two lines: the menu lets the line wrap (MenuView::fitWidth)
  View* subBox = nullptr;

 private:
  MenuView* fMenu;
  MenuItem fIt;
  Glyph fGlyph;            // task VMN: the picture found by the entry's words
  // small writing in the row: grey, a step lighter on the row in use (its highlight is grey too)
  void quiet(Label* l) {
    fQuiet.push_back(l);
    l->colorFn = [this](const Theme& t) { return active && !fIt.disabled ? t.lab : t.mut; };
  }
  // the room of what the entry draws itself, before its shortcut
  void sideRoom() {
    if (!fIt.side || fIt.sideW <= 0) return;
    fSide = add<View>();
    fSide->width(fIt.sideW).height(18).shrink(0);
  }
  View* fSide = nullptr;
  void keys(const std::string& shortcut);  // its shortcut: every key on a cap of its own
  std::vector<Label*> fQuiet;
  View* fKeyRow = nullptr;
  std::vector<Label*> fKeys;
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
  // Ilja's picks of 26 Dec 2026: a grey line never makes a menu wider than kWidest. The menu is as wide as its longest
  // name (with its key, value and tick box); below kWidest the grey lines may widen it, past that they wrap.
  static constexpr float kWidest = 220;
  void fitWidth() {
    std::vector<MenuRow*> subs;
    for (MenuRow* r : rows) if (r->subLabel) subs.push_back(r);
    if (subs.empty() || !window()) return;
    for (MenuRow* r : subs) YGNodeStyleSetDisplay(r->subLabel->node(), YGDisplayNone);
    YGNodeCalculateLayout(node(), YGUndefined, YGUndefined, YGDirectionLTR);
    const float more = std::max(0.f, kWidest - YGNodeLayoutGetWidth(node()));  // how far the grey lines may widen it
    for (MenuRow* r : subs) {
      YGNodeStyleSetDisplay(r->subLabel->node(), YGDisplayFlex);
      YGNodeStyleSetMaxWidth(r->subLabel->node(), std::floor(YGNodeLayoutGetWidth(r->subBox->node()) + more));
    }
    relayout();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    SkRect r = bounds();
    const float rad = t.flat ? t.radiusL : t.radiusL + 2;
    // a cheap soft shadow (three flat steps, no blur: the CPU rules), then the panel and its hairline
    for (int i = 3; i >= 1; --i)
      c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 2.f + i).makeOutset(i * 1.5f, i * 1.5f), rad + i * 1.5f, rad + i * 1.5f),
                   fill(SkColorSetARGB(t.light ? 14 : 30, 0, 0, 0)));
    // the controls' grey, a step lighter than the panels under it, and no line around it: the shadow sets it off
    c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(t.flat ? t.strip : mix(t.panel2, t.glass, 0.5f)));
    // the highlight of the row in use: one shape that glides from row to row
    if (active >= 0 && active < (int)rows.size() && !rows[active]->item().disabled && !rows[active]->passive() && !rows[active]->cells()) {
      const SkRect f = rows[active]->frame();
      const double n = now();
      const float y = hiY.running(n) ? hiY.at(n) : f.y(), h = hiH.running(n) ? hiH.at(n) : f.height();
      const float in = t.flat ? 4.f : 5.f, q = ctlCorner(5);
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(in, y, r.width() - 2 * in, h), q, q),
                   fill(rows[active]->item().danger ? withAlpha(0xffe5484d, 0.24f) : withAlpha(t.light ? t.ink : SK_ColorWHITE, t.light ? 0.1f : 0.09f)));  // grey: the accent stays for what is on
    }
  }
  // task VMN: it fades in over a few frames; never from nothing, so it is there at once
  void appear() {
    fitWidth();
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
  float lead = 1;  // where the words start after the row's padding: in line with the headings, or after the pictures (28)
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
      if (r->active != (r->index == i)) r->setActive(r->index == i);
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
    if (fIt.sub.empty()) {
      row().alignItems(1).height(index ? 26 : 22).padding(0, 11);
      if (index) YGNodeStyleSetPadding(node(), YGEdgeTop, 4);
      add<Label>(fIt.label, 1, Label::Mut, 600)->lines(1).grow().shrink(0);
      return;
    }
    padding(3, 11).gap(1);  // with a line or two under it that say what it is about
    if (index) YGNodeStyleSetPadding(node(), YGEdgeTop, 7);
    add<Label>(fIt.label, 1, Label::Mut, 600)->lines(1).shrink(0);
    Label* s = add<Label>(fIt.sub, 0, Label::Mut);
    s->lines(4).shrink(0);
    YGNodeStyleSetMaxWidth(s->node(), 300);
    return;
  }
  if (cells()) {  // drawn in paint(); the row is as wide as its cells
    const int n = cellCount();
    if (fIt.chips) { const SkRect last = cellRect(n - 1); minWidth(last.right() + 12); height(28); }
    else { minWidth(24 + std::min(n, 12) * 18.f); height(6 + 18.f * ((n + 11) / 12)); }
    return;
  }
  if (!fIt.sub.empty()) {
    row().alignItems(1).padding(4, 10).gap(18);
    YGNodeStyleSetMinHeight(node(), 34);
    View* two = add<View>();
    two->grow();
    two->shrink(0);
    subBox = two;
    YGNodeStyleSetMargin(two->node(), YGEdgeLeft, lead);
    auto* l = two->add<Label>(fIt.label, 2, fIt.danger ? Label::Custom : Label::Ink, fIt.main ? 600 : 400);
    if (fIt.danger) l->setColor(0xffff6b6b);
    if (fIt.disabled) l->setEnabled(false);
    l->lines(1).shrink(0);
    auto* s = two->add<Label>(fIt.sub, -1, Label::Mut);
    // short words; where they are longer than the menu is wide they go on over as many lines as they need (never cut)
    quiet(s);
    subLabel = s;
    sideRoom();
    if (!fIt.shortcut.empty()) keys(fIt.shortcut);
    if (fIt.onOff || fIt.check) add<View>()->width(Toggle::kSide + 2);  // the tick box, drawn
    if (!fIt.kids.empty()) add<View>()->width(8);  // the arrow, drawn
    return;
  }
  row().alignItems(1).height(24).padding(0, 10).gap(18);
  auto* l = add<Label>(fIt.label, 2, fIt.danger ? Label::Custom : Label::Ink, fIt.main ? 600 : 400);
  if (fIt.danger) l->setColor(0xffff6b6b);
  // task CTX: grows from its own width, not from 0: the menu is as wide as its longest row, so no row wraps
  l->oneLine();
  YGNodeStyleSetFlexGrow(l->node(), 1);
  YGNodeStyleSetFlexShrink(l->node(), 1);
  YGNodeStyleSetMargin(l->node(), YGEdgeLeft, lead);  // room for the check mark or the picture
  if (fIt.disabled) l->setEnabled(false);
  sideRoom();
  if (!fIt.shortcut.empty()) keys(fIt.shortcut);
  if (!fIt.value.empty()) { Label* v = add<Label>(fIt.value, 2, Label::Lab); v->oneLine(); quiet(v); }
  if (fIt.onOff || fIt.check) add<View>()->width(Toggle::kSide + 2);  // the tick box, drawn
  if (list()) add<View>()->width(8);  // the arrow, drawn
}

// "Ctrl+Shift+C" and "\u2318\u21E7C" as their keys: Ctrl, Shift, C
static std::vector<std::string> keyParts(const std::string& s) {
  std::vector<std::string> o;
  if (s.size() > 1 && s.find('+') != std::string::npos) {
    for (size_t a = 0; a < s.size();) {
      size_t b = s.find('+', a + 1);
      if (b == std::string::npos) b = s.size();
      std::string k = s.substr(a, b - a);
      while (!k.empty() && k.front() == ' ') k.erase(0, 1);
      while (!k.empty() && k.back() == ' ') k.pop_back();
      if (!k.empty()) o.push_back(k);
      a = b + 1;
    }
    return o;
  }
  size_t a = 0;
  auto mod = [&](size_t at) {
    for (const char* m : {"\xE2\x8C\x98", "\xE2\x87\xA7", "\xE2\x8C\xA5", "\xE2\x8C\x83"})  // command, shift, option, control
      if (s.compare(at, 3, m) == 0) return true;
    return false;
  };
  while (a + 3 < s.size() && mod(a)) { o.push_back(s.substr(a, 3)); a += 3; }
  if (a < s.size()) o.push_back(s.substr(a));
  return o;
}

void MenuRow::keys(const std::string& shortcut) {
  fKeyRow = add<View>();
  fKeyRow->row().alignItems(1).gap(11).shrink(0);
  YGNodeStyleSetMargin(fKeyRow->node(), YGEdgeHorizontal, 4);
  for (const std::string& k : keyParts(shortcut)) {
    Label* l = fKeyRow->add<Label>(k, 1, Label::Mut);
    l->oneLine();
    quiet(l);
    fKeys.push_back(l);
  }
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
        const float q = markCorner(3), o = ctlCorner(4);
        c->drawRRect(SkRRect::MakeRectXY(r, q, q), fill(fIt.swatches[i]));
        const bool cur = (fIt.swatches[i] & 0xffffff) == (fIt.swatch & 0xffffff);
        if (hot || cur) c->drawRRect(SkRRect::MakeRectXY(r.makeOutset(1.5f, 1.5f), o, o), stroke(cur ? t.ink : t.mut, 1.4f));
        continue;
      }
      const MenuItem& k = fIt.kids[i];
      const bool lit = k.check && k.checked;
      const float q = ctlCorner(5);
      c->drawRRect(SkRRect::MakeRectXY(r, q, q), fill(lit ? t.accentFill : withAlpha(t.light ? t.ink : 0xffffffff, hot && !k.disabled ? 0.16f : 0.07f)));
      const SkFont f = x.text.inter(500, 11);
      const float w = utf8::width(f, k.label);
      utf8::draw(c, k.label, r.centerX() - w / 2, r.centerY() + 4, f,
                        fill(k.disabled ? withAlpha(t.mut, 0.5f) : k.danger ? 0xffff6b6b : t.ink));
    }
    return;
  }
  if (fIt.icons) return;
  if (fIt.head) {  // a heading opens a group: a hairline over it, except at the very top
    if (index && !fMenu->rows[(size_t)index - 1]->sep()) c->drawRect(SkRect::MakeXYWH(10, 3, bounds().width() - 20, 1), fill(withAlpha(t.light ? t.ink : 0xffffffff, 0.08f)));  // (after a line it needs none of its own)
    return;
  }
  if (sep()) {
    c->drawRect(SkRect::MakeXYWH(10, 4, bounds().width() - 20, 1), fill(withAlpha(t.light ? t.ink : 0xffffffff, 0.08f)));
    return;
  }
  // (the highlight itself is the menu's: it glides, and it is grey, so the row keeps its own colours on it)
  const float cy = bounds().centerY(), px = fMenu->lead > 14 ? 19.f : 13.5f;
  const bool ticked = fIt.check && fIt.checked;
  if (fIt.main && !active) {
    const float in = t.flat ? 4.f : 5.f, q = ctlCorner(5);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(in, 0, bounds().width() - in, bounds().height()), q, q), fill(withAlpha(t.accent, 0.15f)));
  }
  if (fSide) fIt.side(c, x, fSide->frame(), false);  // the highlight is grey: its own colours stay
  if (fIt.icon) fIt.icon(c, {px, cy}, fIt.disabled ? t.dis : fIt.danger ? 0xffff6b6b : t.accent);
  else if (fGlyph)
    drawGlyph(c, fGlyph, {px, cy}, fIt.disabled ? t.dis : fIt.danger ? 0xffff6b6b : familyColor(t, fGlyph.family));
  if (fKeyRow && !fIt.disabled)  // the shortcut: a cap under every key
    for (Label* l : fKeys) {
      const SkRect k = l->frame().makeOffset(fKeyRow->frame().x(), fKeyRow->frame().y()).makeOutset(4, 1.5f);
      const float q = markCorner(3.5f);
      c->drawRRect(SkRRect::MakeRectXY(k, q, q), fill(withAlpha(t.light ? t.ink : SK_ColorWHITE, 0.07f)));
    }
  if (fIt.bar >= 0) {
    const float a = 10.f + fMenu->lead, b = bounds().right() - 10, y = bounds().bottom() - 3;
    c->drawRect(SkRect::MakeLTRB(a, y, b, y + 2), fill(withAlpha(t.ink, 0.1f)));
    c->drawRect(SkRect::MakeLTRB(a, y, a + (b - a) * std::min(1.f, fIt.bar), y + 2), fill(fIt.barCol ? fIt.barCol : t.accent));
  }
  if (list()) {  // the arrow of a submenu
    const float ax = bounds().right() - 15;
    SkPath p;
    p.moveTo(ax, cy - 3.5f);
    p.lineTo(ax + 3.5f, cy);
    p.lineTo(ax, cy + 3.5f);
    SkPaint s = stroke(fIt.disabled ? t.dis : t.mut, 1.5f);
    s.setStrokeCap(SkPaint::kRound_Cap);
    s.setStrokeJoin(SkPaint::kRound_Join);
    c->drawPath(p, s);
  }
  // on or off, and the one in use of a list of choices: a tick box at the right end, in every menu (Ilja's pick, 26 Dec 2026)
  if (fIt.onOff || fIt.check) {
    const float right = bounds().right() - (list() ? 26.f : 12.f);
    drawTick(c, t, SkRect::MakeXYWH(right - Toggle::kSide, cy - Toggle::kSide / 2, Toggle::kSide, Toggle::kSide), fIt.checked ? 1.f : 0.f, active);
  }
}

MenuIcon::MenuIcon(MenuView* m, MenuItem it) : fMenu(m), fIt(std::move(it)) {
  tip = fIt.tip;
  if (fIt.shortcut.rfind('=', 0) == 0) cmd = fIt.shortcut.substr(1);  // its key goes behind the tip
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
  const float q = ctlCorner(4);
  if (hovered() && enabled()) c->drawRRect(SkRRect::MakeRectXY(bounds(), q, q), fill(withAlpha(t.ink, 0.12f)));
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
  std::function<void(std::vector<MenuItem>&, bool)> keys = [&](std::vector<MenuItem>& v, bool cells) {
    for (MenuItem& it : v) {
      if (!cells && it.shortcut.rfind('=', 0) == 0) it.shortcut = w.menuKey ? w.menuKey(it.shortcut.substr(1)) : "";
      keys(it.kids, it.icons);  // an icon button says its key in its tooltip
    }
  };
  keys(items, false);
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
  const float q = markCorner(2);
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(bounds().width() - 6, ty + 2, 4, th - 4), q, q),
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
    const float q = ctlCorner(4);
    c->drawRRect(SkRRect::MakeRectXY(bounds(), q, q), fill(x.th.tip));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), q, q), stroke(x.th.tipEdge, 1));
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
    c->drawRRect(SkRRect::MakeRectXY(bounds(), t.radiusL, t.radiusL), fill(t.flat ? t.panel : mix(t.panel2, t.glass, 0.5f)));
    c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), t.radiusL, t.radiusL), stroke(t.flat ? t.tipEdge : t.line, 1));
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
              std::function<void(int)> done, SkColor go) {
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
    if (i + 1 == buttons.size()) row->add<LitButton>(buttons[i], run, go)->setLit(true);  // the default: Enter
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
  if (noticeHeard) noticeHeard(text, kind);
  auto t = std::make_unique<Toast>(text, std::min(kind, 3), std::move(buttons), seconds);
  t->movable = false;
  return t;
}

}  // namespace fn::ui
