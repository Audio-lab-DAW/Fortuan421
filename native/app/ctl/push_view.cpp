// Fortuan Native (task NUI stage 12): the app's Push window (see push_view.h).
#include "ctl/push_view.h"

#include "core/ui/widgets.h"
#include "ctl/hub.h"
#include "ctl/push1.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "midiwin/midiwin.h"
#include "core/ui/win_tab.h"
#include "core/safe_text.h"

namespace fn::ctl {

namespace {
constexpr float kTop = 0;  // the Push fills its window: its pill floats above it
constexpr float kW = 720, kH = 546;
constexpr float kLcdX = 12, kLcdY = 12, kLcdW = 696, kLineH = 19;
constexpr float kPadX = 132, kPadY = 184, kPad = 52, kPadH = 38, kGap = 6;
constexpr float kRowY1 = 138, kRowY2 = 160, kRowH = 16;
constexpr float kTabY = 105, kTabH = 26, kTabGap = 6, kTabW = (kLcdW - 3 * kTabGap) / 4;  // under the display: what it shows
constexpr const char* kTabNames[] = {"Arpeggiator", "Scales", "Chords", "Chord Match"};
constexpr float kRateX = kPadX + 8 * kPad + 7 * kGap + 12;  // 602
constexpr float kLeftX = 12, kLeftW = 108, kKeyH = 28;
constexpr float kRightX = kRateX + 52 + 8;
const int kLeftKeys[] = {p1::Scales, p1::Repeat, p1::Accent, p1::OctUp, p1::OctDn, p1::Note, p1::Session, p1::Shift, p1::Select, p1::Undo};
const char* kLeftNames[] = {"Scales", "Repeat", "Accent", "Octave +", "Octave -", "Note", "Session", "Shift", "Select", "Undo"};
const int kRightKeys[] = {p1::Device, p1::Browse, p1::Volume, p1::Pan, p1::Mute, p1::Solo, p1::Metro, p1::Quantize, p1::Rec, p1::Play};
const char* kRightNames[] = {"Device", "Browse", "Volume", "Pan", "Mute", "Solo", "Metro", "Quant", "Rec", "Play"};
const char* kRates[] = {"1/4", "1/4t", "1/8", "1/8t", "1/16", "1/16t", "1/32", "1/32t"};

SkColor rgbColor(uint32_t rgb) { return SkColorSetRGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }

// a single-colour or bi-colour button's light as the Push shows it
}  // namespace

SkColor pushButtonColor(int cc, uint8_t v) {
  if (v == 0 || v == 255) return SkColorSetRGB(28, 28, 30);
  const bool bi = (cc >= p1::Row1 && cc < p1::Row1 + 8) || (cc >= p1::RateLo && cc <= p1::RateHi);
  if (cc >= p1::Row2 && cc < p1::Row2 + 8) return rgbColor(p1::rgbOf(v));
  if (bi) {
    static const SkColor base[4] = {SkColorSetRGB(255, 50, 40), SkColorSetRGB(255, 150, 30), SkColorSetRGB(250, 230, 60),
                                    SkColorSetRGB(70, 230, 90)};
    const int g = std::min(3, (v - 1) / 6), lvl = (v - 1) % 6;
    const float k = lvl < 3 ? .35f : 1.f;
    const SkColor c = base[g];
    return SkColorSetRGB(SkColorGetR(c) * k, SkColorGetG(c) * k, SkColorGetB(c) * k);
  }
  if (v >= 100) return SkColorSetRGB(255, 214, 120);
  if (v >= 4) return SkColorSetRGB(240, 170, 60);
  return SkColorSetRGB(96, 70, 30);
}

// the LCD: amber cells on a dark glass, four blocks of 17
void paintPushScreen(SkCanvas* c, const SkRect& lcd, const Push1* ps, const ui::Ctx& x) {
  const SkColor amber = SkColorSetRGB(255, 186, 72), glass = SkColorSetRGB(24, 20, 10);
  const float lh = (lcd.height() - 10) / 4;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(glass);
  c->drawRRect(SkRRect::MakeRectXY(lcd, ui::ctlCorner(4), ui::ctlCorner(4)), p);
  const float cw = lcd.width() / 68.f;
  SkFont f = x.text.typewriter();  // the display's own cells: a typewriter face
  f.setSize(std::min(13.f, lh * .72f));
  for (int l = 0; l < 4; l++) {
    const std::string s = ps ? ps->lcd()[l] : (l == 1 ? std::string("                  No Push 1 connected") : std::string());
    const float y0 = lcd.top() + 5 + l * lh;
    const auto spans = p1::selSpans(s, ps && ps->wideLines());  // what is chosen: a lit bar with dark letters
    auto chosen = [&](int i) { for (auto [at, w] : spans) if (i >= at && i < at + w) return true; return false; };
    for (int i = 0; i < 68; i++) {
      const float cx = lcd.left() + i * cw;
      p.setColor(SkColorSetARGB(18, 255, 190, 80));  // the faint LCD cell
      c->drawRect(SkRect::MakeXYWH(cx + .5f, y0 + 1, cw - 1, lh - 2), p);
      const unsigned char ch = i < (int)s.size() ? (unsigned char)s[i] : ' ';
      p.setColor(amber);
      if (chosen(i)) {
        c->drawRect(SkRect::MakeXYWH(cx, y0 + 1, cw, lh - 2), p);
        p.setColor(glass);
        if (ch == 127) continue;
      }
      if (ch == (unsigned char)p1::kFullGlyph) c->drawRect(SkRect::MakeXYWH(cx + 1, y0 + 3, cw - 2, lh - 6), p);
      else if (ch == (unsigned char)p1::kHalfGlyph) c->drawRect(SkRect::MakeXYWH(cx + 1, y0 + 3, (cw - 2) / 2, lh - 6), p);
      else if (ch == (unsigned char)p1::kEmptyGlyph) c->drawRect(SkRect::MakeXYWH(cx + 1, y0 + lh / 2 - .5f, cw - 2, 1), p);
      else if (ch == 127) {
        SkPath t;
        t.moveTo(cx + 2, y0 + 4).lineTo(cx + cw - 1, y0 + lh / 2).lineTo(cx + 2, y0 + lh - 4).close();
        c->drawPath(t, p);
      } else if (ch == 31) {
        SkPath t;
        t.moveTo(cx + 1, y0 + 6).lineTo(cx + cw - 1, y0 + 6).lineTo(cx + cw / 2, y0 + lh - 5).close();
        c->drawPath(t, p);
      } else if (ch > 32 && ch < 127) {
        const char str[2] = {(char)ch, 0};
        utf8::draw(c, str, cx + 1, y0 + lh - 5, f, p);
      }
    }
  }
}

PushView::PushView(Hub& hub) : fHub(hub) {
  width(kW).height(kH + kTop);
  ui::addFloatPill(this, "Push 1", {}, [this] {
    std::vector<ui::MenuItem> m;
    if (fHub.editPush) m.push_back({"Push editor: what the buttons do", [this] { fHub.editPush(""); }});
    if (fHub.openWindow) m.push_back({"Controllers and MIDI", [this] { fHub.openWindow(); }});
    return m;
  });
  fHub.pushPaint[this] = [this] { invalidate(); };
}

PushView::~PushView() {
  fHub.pushPaint.erase(this);
}

Push1* PushView::push() const { return fHub.push(); }

void PushView::hubChanged() {
  invalidate();
}

void PushView::paint(SkCanvas* c, const ui::Ctx& x) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(SkColorSetRGB(17, 17, 19));
  if (!ui::glassBody) c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::winCorner(10), ui::winCorner(10)), p);
  Push1* ps = push();
  c->save();
  c->translate(0, kTop);
  paintPushScreen(c, SkRect::MakeXYWH(kLcdX, kLcdY, kLcdW, kLineH * 4 + 10), ps, x);
  p.setAntiAlias(true);
  SkFont small = x.text.ui();
  small.setSize(9);
  auto key = [&](const SkRect& r, int cc, const char* label) {
    const uint8_t v = ps ? ps->button(cc) : 0;
    p.setColor(SkColorSetRGB(36, 36, 40));
    c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(3), ui::ctlCorner(3)), p);
    p.setColor(pushButtonColor(cc, v));
    if (label) utf8::draw(c, label, r.left() + 4, r.bottom() - 5, small, p);
    else c->drawRRect(SkRRect::MakeRectXY(r.makeInset(3, 4), ui::markCorner(2), ui::markCorner(2)), p);
  };
  // the tabs: a switch at the left, the name shows its page on the Push
  SkFont name = x.text.ui();
  name.setSize(12);
  const SkColor padDark = SkColorSetRGB(40, 40, 44);
  for (int i = 0; i < 4; i++) {
    const SkRect r = SkRect::MakeXYWH(kLcdX + i * (kTabW + kTabGap), kTabY, kTabW, kTabH);
    const bool shown = ps && ps->tab() == i, on = ps && ps->tabOn((Push1::Tab)i);
    p.setColor(shown ? padDark : pushButtonColor(p1::Shift, 0));
    c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(4), ui::ctlCorner(4)), p);
    if (shown) {
      p.setColor(pushButtonColor(p1::Shift, p1::kLit));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.left() + 30, r.bottom() - 3, r.width() - 40, 2), 1, 1), p);
    }
    p.setColor(on ? rgbColor(p1::rgbOf(p1::kPadGreen)) : pushButtonColor(p1::Shift, p1::kDim));
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.6f);
    c->drawArc(SkRect::MakeXYWH(r.left() + 10, r.centerY() - 5, 10, 10), -50, 280, false, p);
    c->drawLine(r.left() + 15, r.centerY() - 7, r.left() + 15, r.centerY() - 1, p);
    p.setStyle(SkPaint::kFill_Style);
    p.setColor(pushButtonColor(p1::Shift, shown ? p1::kFull : p1::kLit));
    utf8::draw(c, kTabNames[i], r.left() + 32, r.centerY() + 4, name, p);
  }
  for (int i = 0; i < 8; i++) {
    const float bx = kPadX + i * (kPad + kGap);
    key(SkRect::MakeXYWH(bx, kRowY1, kPad, kRowH), p1::Row1 + i, nullptr);
    key(SkRect::MakeXYWH(bx, kRowY2, kPad, kRowH), p1::Row2 + i, nullptr);
  }
  // pads: bottom-left = pad 0
  const auto texts = ps ? ps->padTexts() : std::array<std::string, 64>{};
  for (int y = 0; y < 8; y++)
    for (int xx = 0; xx < 8; xx++) {
      const SkRect r = SkRect::MakeXYWH(kPadX + xx * (kPad + kGap), kPadY + (7 - y) * (kPadH + kGap), kPad, kPadH);
      const uint8_t v = ps ? ps->pad(y * 8 + xx) : 0;
      p.setColor(padDark);
      c->drawRRect(SkRRect::MakeRectXY(r, ui::ctlCorner(4), ui::ctlCorner(4)), p);
      if (v && v != 255) {
        p.setColor(rgbColor(p1::rgbOf(v)));
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(2, 2), ui::ctlCorner(3), ui::ctlCorner(3)), p);
      }
      if (const std::string& t = texts[y * 8 + xx]; !t.empty()) {
        const uint32_t rgb = v && v != 255 ? p1::rgbOf(v) : 0;
        const float lum = ((rgb >> 16) & 255) * .3f + ((rgb >> 8) & 255) * .59f + (rgb & 255) * .11f;
        const float tw = utf8::width(small, t);
        p.setColor(lum > 130 ? SkColorSetRGB(12, 12, 14) : SkColorSetRGB(236, 238, 244));
        utf8::draw(c, t, r.centerX() - tw / 2, r.centerY() + 3, small, p);
      }
    }
  for (int r = 0; r < 8; r++)
    key(SkRect::MakeXYWH(kRateX, kPadY + r * (kPadH + kGap) + 8, 46, kPadH - 16), p1::RateHi - r, kRates[r]);
  for (int i = 0; i < 10; i++) key(SkRect::MakeXYWH(kLeftX, kPadY + i * (kKeyH + 7), kLeftW, kKeyH), kLeftKeys[i], kLeftNames[i]);
  for (int i = 0; i < 10; i++)
    key(SkRect::MakeXYWH(kRightX, kPadY + i * (kKeyH + 7), kW - 12 - kRightX, kKeyH), kRightKeys[i], kRightNames[i]);
  c->restore();
}

PushView::Hit PushView::hitAt(SkPoint pt) const {
  pt.fY -= kTop;
  for (int i = 0; i < 4; i++) {
    const SkRect r = SkRect::MakeXYWH(kLcdX + i * (kTabW + kTabGap), kTabY, kTabW, kTabH);
    if (r.contains(pt.x(), pt.y())) return {pt.x() < r.left() + 28 ? 3 : 2, i};
  }
  if (const SkRect r = SkRect::MakeXYWH(kLcdX, kLcdY, kLcdW, kLineH * 4 + 10); r.contains(pt.x(), pt.y())) {
    const Push1* ps = push();
    const bool ninth = ps && (ps->tab() >= 0 && ps->tab() < 3) && pt.x() > r.left() + r.width() * .75f && pt.y() > r.top() + 5 + 3 * kLineH;
    return {4, ninth ? 8 : std::clamp((int)((pt.x() - r.left()) / (r.width() / 8)), 0, 7)};
  }
  for (int y = 0; y < 8; y++)
    for (int xx = 0; xx < 8; xx++)
      if (SkRect::MakeXYWH(kPadX + xx * (kPad + kGap), kPadY + (7 - y) * (kPadH + kGap), kPad, kPadH).contains(pt.x(), pt.y()))
        return {0, y * 8 + xx};
  for (int i = 0; i < 8; i++) {
    const float bx = kPadX + i * (kPad + kGap);
    if (SkRect::MakeXYWH(bx, kRowY1, kPad, kRowH).contains(pt.x(), pt.y())) return {1, p1::Row1 + i};
    if (SkRect::MakeXYWH(bx, kRowY2, kPad, kRowH).contains(pt.x(), pt.y())) return {1, p1::Row2 + i};
  }
  for (int r = 0; r < 8; r++)
    if (SkRect::MakeXYWH(kRateX, kPadY + r * (kPadH + kGap), 46, kPadH).contains(pt.x(), pt.y())) return {1, p1::RateHi - r};
  for (int i = 0; i < 10; i++) {
    if (SkRect::MakeXYWH(kLeftX, kPadY + i * (kKeyH + 7), kLeftW, kKeyH).contains(pt.x(), pt.y())) return {1, kLeftKeys[i]};
    if (SkRect::MakeXYWH(kRightX, kPadY + i * (kKeyH + 7), kW - 12 - kRightX, kKeyH).contains(pt.x(), pt.y()))
      return {1, kRightKeys[i]};
  }
  return {};
}

bool PushView::pointer(const PointerEvent& e, SkPoint local) {
  Push1* ps = push();
  if (!ps) return false;
  if (e.kind == PointerEvent::Down) {
    const Hit h = hitAt(local);
    if (e.button == 1) {  // right-click on a Chord Match pad: its colour, effect and brightness
      if (h.kind == 1) {  // on a button: what it does and how it lights
        if (const PushControl* pc = pushButton(h.i); pc && fHub.editPush) fHub.editPush(pc->id);
        return true;
      }
      midiwin::Hub* cm = fHub.model().chordMatch();
      if (h.kind != 0 || !cm || ps->mode() != Push1::Mode::Chord || ps->setsOpen()) return false;
      midiwin::chordPadMenu(*window(), *cm, h.i, {winRect().left() + local.x(), winRect().top() + local.y()});
      return true;
    }
    fDown = h;
    if (fDown.kind == 0) ps->mirrorPad(fDown.i, true, 100);
    else if (fDown.kind == 1) ps->mirrorButton(fDown.i, true);
    else if (fDown.kind == 2) ps->showTab((Push1::Tab)fDown.i);
    else if (fDown.kind == 3) ps->switchTab((Push1::Tab)fDown.i);
    else if (fDown.kind == 4) { fAt = local; ps->mirrorTouch(fDown.i, true); }
    if (fDown.kind == 2 || fDown.kind == 3) invalidate();
    return fDown.kind >= 0;
  }
  if (e.kind == PointerEvent::Move && fDown.kind == 4) {  // up or to the right = more
    const int n = (int)((local.x() - fAt.x() - (local.y() - fAt.y())) / 3);
    if (n) { fAt = local; ps->mirrorTurn(fDown.i, n); }
    return true;
  }
  if (e.kind == PointerEvent::Up && fDown.kind >= 0) {
    if (fDown.kind == 0) ps->mirrorPad(fDown.i, false);
    else if (fDown.kind == 1) ps->mirrorButton(fDown.i, false);
    else if (fDown.kind == 4) ps->mirrorTouch(fDown.i, false);
    fDown = {};
    return true;
  }
  return fDown.kind >= 0;
}

bool PushView::scroll(const ScrollEvent& e, SkPoint local) {
  Push1* ps = push();
  const Hit h = hitAt(local);
  if (!ps || h.kind != 4) return false;
  fWheel += e.precise ? e.dy / 4 : e.dy / 8;
  const int n = (int)fWheel;
  if (n) { fWheel -= n; ps->mirrorTurn(h.i, n); }
  return true;
}

ui::View* openPushWindow(ui::Window& w, Hub& hub) {
  for (ui::View* l : w.layers())
    if (l->describe() == "Push 1") { w.bringBack(l); return l; }
  auto v = std::make_unique<PushView>(hub);
  return w.openLayer(std::move(v), {40, 60}, false, false);
}

}  // namespace fn::ctl
