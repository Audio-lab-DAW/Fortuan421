// Fortuan Native: the preset picker (see preset_wheel.h).
#include "devices/preset_wheel.h"
#include "core/ui/flat.h"
#include "core/ui/gear_sign.h"

#include <algorithm>
#include <cmath>
#include <variant>

#include "core/text.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skparagraph/include/ParagraphPainter.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
// the picker's own units, from its top left corner
constexpr float kRowH = 20, kPad = 5, kTabH = 22, kFoot = 26;
constexpr float kNarrow = 236, kWide = 320;                 // it gets as wide as two lines of group names need, within these
constexpr float kText = 12, kTabText = 11.5f, kSmall = 10.5f;
constexpr float kGap = 6;                                   // to the window's edges, in points
constexpr int kRows = 10, kRowsSmall = 7, kRowsLeast = 4;
constexpr float kGearReach = 44;                            // from here on the pointer is near the gear
constexpr double kRest = 0.06, kMove = 0.07, kOpen = 0.11, kGearFade = 0.16;

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint stroke(SkColor c, float w) {
  SkPaint p = fill(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}
int around(int i, int n) { return ((i % n) + n) % n; }

// The list and the preset's box as one shape: the list `b` above the box, joined by a neck as wide as the box (Ilja,
// 25 Dec 2026: "come out of the preset box, to indicate that they're one"). under = the list hangs below the box.
SkPath joined(SkRect b, SkRect box, bool under, float r) {
  auto flip = [](SkRect q) { return SkRect::MakeLTRB(q.left(), -q.bottom(), q.right(), -q.top()); };
  if (under) { b = flip(b); box = flip(box); }
  const float gl = std::max(0.f, box.left() - b.left()) / 2, gr = std::max(0.f, b.right() - box.right()) / 2;
  const float cl = std::min(r, gl), cr = std::min(r, gr), neck = std::min(r, std::max(0.f, (box.top() - b.bottom()) / 2));
  const float nl = std::min(neck, gl), nr = std::min(neck, gr), k = std::min(r, box.height() / 2), t = std::min(r, b.height() / 2);
  SkPathBuilder p;
  p.moveTo(b.left() + t, b.top());
  p.lineTo(b.right() - t, b.top()).quadTo(b.right(), b.top(), b.right(), b.top() + t);
  p.lineTo(b.right(), b.bottom() - cr).quadTo(b.right(), b.bottom(), b.right() - cr, b.bottom());
  p.lineTo(box.right() + nr, b.bottom()).quadTo(box.right(), b.bottom(), box.right(), b.bottom() + nr);
  p.lineTo(box.right(), box.bottom() - k).quadTo(box.right(), box.bottom(), box.right() - k, box.bottom());
  p.lineTo(box.left() + k, box.bottom()).quadTo(box.left(), box.bottom(), box.left(), box.bottom() - k);
  p.lineTo(box.left(), b.bottom() + nl).quadTo(box.left(), b.bottom(), box.left() - nl, b.bottom());
  p.lineTo(b.left() + cl, b.bottom()).quadTo(b.left(), b.bottom(), b.left(), b.bottom() - cl);
  p.lineTo(b.left(), b.top() + t).quadTo(b.left(), b.top(), b.left() + t, b.top()).close();
  const SkPath path = p.detach();
  return under ? path.makeTransform(SkMatrix::Scale(1, -1)) : path;
}

// a laid-out text drawn in any colour: the paragraph and its glyphs are kept, only the paint differs
class Ink final : public skia::textlayout::ParagraphPainter {
 public:
  Ink(SkCanvas* c, SkColor col) : fC(c), fCol(col) {}
  void drawTextBlob(const sk_sp<SkTextBlob>& blob, SkScalar x, SkScalar y, const SkPaintOrID& paint) override {
    SkPaint p;
    if (const SkPaint* own = std::get_if<SkPaint>(&paint)) p = *own;
    p.setAntiAlias(true);
    p.setColor(fCol);
    fC->drawTextBlob(blob, x, y, p);
  }
  void drawTextShadow(const sk_sp<SkTextBlob>&, SkScalar, SkScalar, SkColor, SkScalar) override {}
  void drawRect(const SkRect&, const SkPaintOrID&) override {}
  void drawFilledRect(const SkRect&, const DecorationStyle&) override {}
  void drawPath(const SkPath&, const DecorationStyle&) override {}
  void drawLine(SkScalar, SkScalar, SkScalar, SkScalar, const DecorationStyle&) override {}
  void clipRect(const SkRect& r) override { fC->clipRect(r); }
  void translate(SkScalar dx, SkScalar dy) override { fC->translate(dx, dy); }
  void save() override { fC->save(); }
  void restore() override { fC->restore(); }

 private:
  SkCanvas* fC;
  SkColor fCol;
};
}  // namespace

PresetWheel* PresetWheel::open(DevicePanel& p, DeviceHost* host, SkRect box) {
  Window* w = p.window();
  if (!w || !host || !p.presetCount()) return nullptr;
  if (host->presetStep) host->presetStep(0);
  // it takes the whole window, so that a click anywhere closes it: 4 points stay free around a layer
  SkRect device = p.winRect();
  if (device.isEmpty()) device = box;
  device.join(box);
  auto v = std::make_unique<PresetWheel>(p, host, w->size(), box.makeOffset(-4, -4), device.makeOffset(-4, -4));
  auto* me = static_cast<PresetWheel*>(w->openLayer(std::move(v), {4, 4}));
  me->fGear.aim(kGearRest, 0);
  me->fGear.end();
  me->fOpen.w.jump(0);
  me->fOpen.aim(1, kOpen);
  me->animate();
  return me;
}

PresetWheel::PresetWheel(DevicePanel& p, DeviceHost* host, SkSize win, SkRect box, SkRect device)
    : fHost(host), fLife(host->life), fId(p.state().id), fType(p.def().type), fG(p.presetGroups()), fWasState(p.state()), fWin(win), fBox(box) {
  movable = false;
  outset = 6;
  if (host->trackId) fTrack = host->trackId();
  if (host->deviceValue) fWas = host->deviceValue(fId);
  fOwn = p.fromOwn();
  const int now = p.presetIndex();
  fUntouched = now < 0;
  for (size_t g = 0; g < fG.size(); ++g) {
    for (size_t i = 0; i < fG[g].at.size(); ++i) if (fG[g].at[i] == now) { fGi = (int)g; fPi = (int)i; }
    const std::string front = fG[g].name + " \xC2\xB7 ";  // "Keys · FM Piano" in the group "Keys" is "FM Piano"
    for (auto& n : fG[g].names) if (n.size() > front.size() && n.rfind(front, 0) == 0) n.erase(0, front.size());
  }
  width(std::max(60.f, win.width() - 8)).height(std::max(60.f, win.height() - 8));
  fZoom = pickerLook.compact ? 0.84f : 1.f;
  layTabs(p.window()->text());
  place(device);
  show(true);
}

PresetWheel::~PresetWheel() {
  if (fPending && !fLife.expired()) load();  // closed right after a key: that preset still lands
}

DevicePanel* PresetWheel::panel() const {
  if (fLife.expired() || !fHost->panelOf || (fHost->trackId && fHost->trackId() != fTrack)) return nullptr;
  DevicePanel* p = fHost->panelOf(fId);
  return p && p->def().type == fType ? p : nullptr;
}

// ---- where everything stands
// ---- where everything stands
// Every group's name on one, two or more lines, like words in a sentence: all of them are always in sight.
void PresetWheel::layTabs(const TextKit& tk) {
  std::vector<float> wide;
  for (const auto& g : fG) wide.push_back(std::ceil(para(tk, g.name, kTabText, 600, kWide - 30).wide) + 16);
  const float room = std::max(120.f, (fWin.width() - 8 - 2 * kGap) / fZoom);
  auto flow = [&](float w) {  // how many lines at this width; fTab gets the places
    fTab.clear();
    float x = kPad;
    int line = 0;
    for (float t : wide) {
      if (x > kPad && x + t > w - kPad) { x = kPad; ++line; }
      fTab.push_back(SkRect::MakeXYWH(x, kPad + line * kTabH, t, kTabH));
      x += t;
    }
    return line + 1;
  };
  int lines = 0;
  for (fW = std::min(room, kNarrow);; fW = std::min(std::min(room, kWide), fW + 12)) {
    lines = flow(fW);
    if (lines <= 2 || fW >= std::min(room, kWide)) break;
  }
  if (fG.size() < 2) fTab.clear();
  fHead = fTab.empty() ? kPad : kPad + lines * kTabH + 9;  // with the line under the names
}

// Above the device, joined to the preset's box by a neck: the whole device stays in sight while its presets are tried
// (Ilja, 25 Dec 2026). No room there: under it. Neither: fewer rows.
void PresetWheel::place(SkRect device) {
  const float W = fWin.width() - 8, H = fWin.height() - 8;
  size_t longest = 1;
  for (const auto& g : fG) longest = std::max(longest, g.at.size());
  const int most = (int)std::min<size_t>(longest, pickerLook.compact ? kRowsSmall : kRows);
  const float over = device.top() - 3, below = device.bottom() + 3;
  auto tall = [&](int rows) { return (fHead + rows * kRowH + 4 + kFoot) * fZoom; };
  float top = kGap;
  for (fRows = most;; --fRows) {
    fUnder = false;
    top = over - tall(fRows);
    if (top >= kGap) break;
    if (below + tall(fRows) <= H - kGap) { fUnder = true; top = below; break; }
    if (fRows <= std::min(most, kRowsLeast)) { top = kGap; break; }
  }
  const float w = fW * fZoom;
  // its left edge goes straight on from the box's
  fAt = {std::clamp(fBox.left(), std::min(kGap, fBox.left()), std::max(kGap, W - kGap - w)), std::round(top)};
}

SkRect PresetWheel::put(SkRect r) const {
  return SkRect::MakeLTRB(fAt.x() + r.left() * fZoom, fAt.y() + r.top() * fZoom, fAt.x() + r.right() * fZoom, fAt.y() + r.bottom() * fZoom);
}

SkRect PresetWheel::rect(Part p, int rel) const {
  const float foot = fHead + fRows * kRowH + 4 + 2;
  switch (p) {
    case Board: return put(SkRect::MakeWH(fW, foot + kFoot - 2));
    case Tab: return rel < 0 || rel >= (int)fTab.size() ? SkRect::MakeEmpty() : put(fTab[(size_t)rel]);
    case Row: {
      const int i = fPi + rel - fTop;
      if (fPi + rel < 0 || fPi + rel >= count() || i < 0 || i >= fRows) return SkRect::MakeEmpty();
      return put(SkRect::MakeXYWH(kPad, fHead + i * kRowH, fW - 2 * kPad, kRowH));
    }
    case Save: return put(SkRect::MakeXYWH(kPad, foot, 122, 20));
    case More: return fOwn ? put(SkRect::MakeXYWH(kPad + 122, foot, 26, 20)) : SkRect::MakeEmpty();
    case Gear: return put(SkRect::MakeXYWH(fW - kPad - 42, foot, 21, 20));
    case Close: return put(SkRect::MakeXYWH(fW - kPad - 21, foot, 21, 20));
    default: return SkRect::MakeEmpty();
  }
}

PresetWheel::Hit PresetWheel::hitAt(SkPoint p) const {
  auto in = [&](Part q, int rel = 0) { return rect(q, rel).contains(p.x(), p.y()); };
  if (!in(Board)) return {};
  for (Part q : {Close, Gear, Save, More}) if ((q != Gear || pickerSettings) && in(q)) return {q};
  for (int i = 0; i < (int)fTab.size(); ++i) if (in(Tab, i)) return {Tab, i};
  for (int i = fTop; i < std::min(count(), fTop + fRows); ++i) if (in(Row, i - fPi)) return {Row, i - fPi};
  return {Board};  // between its parts: nothing happens
}

Cursor PresetWheel::cursorAt(SkPoint local, uint32_t) const {
  const Part q = hitAt(local).part;
  return q == None || q == Board ? Cursor::Arrow : Cursor::Point;
}

std::string PresetWheel::hintAt(SkPoint) const {
  return "Up and Down play the presets live · Left and Right play the next group · Click a group to see its presets · Click a preset to load it · Esc puts the old sound back";
}

void PresetWheel::hoverChanged() {
  if (!hovered()) { fHot = {}; aimGear({-1e6f, -1e6f}); }
  invalidate(rect(Board));
}

void PresetWheel::themeChanged() { fText.clear(); }

void PresetWheel::dirty() {
  SkRect r = rect(Board);
  r.join(fBox);
  invalidate(r.makeOutset(3, 3));
}

// ---- turning and loading
// The picked row stays in sight, with one more row beyond it. The list and the blue bar glide there, short and quick, and
// never past their place (Ilja, 25 Dec 2026); a jump to another group or to the other end is there at once.
void PresetWheel::show(bool atOnce) {
  const int most = std::max(0, count() - fRows), was = fTop;
  fTop = std::clamp(fTop, std::max(0, std::min(fPi + 2, count()) - fRows), std::max(0, fPi - 1));
  fTop = std::min(fTop, most);
  if (std::abs(fTop - was) > 2 || std::fabs(fPi - fTop - fBar.to) > 2) atOnce = true;
  fList.aim((float)fTop, kMove);
  fBar.aim((float)(fPi - fTop), kMove);
  if (atOnce || Tween::instant || !pickerLook.bounce) { fList.end(); fBar.end(); }
}

void PresetWheel::turn(int d, bool groups) {
  const int n = groups ? (int)fG.size() : count();
  fUntouched = false;
  if (n < 2 || !d) return;
  if (groups) {
    fGi = around(fGi + d, n);
    fPi = fTop = 0;
  } else {
    fPi = around(fPi + d, n);
  }
  show(groups || std::abs(d) > 2);
  fHot = {};
  animate();
  dirty();
}

void PresetWheel::loadKey(bool repeat) {
  if (!repeat) { load(); return; }
  fUntouched = false;  // held down: the sound follows once the list rests
  fPending = true;
  fLoadAt = now() + kRest;
  wakeAt(fLoadAt);
}

void PresetWheel::aimGear(SkPoint p) {
  const SkRect r = rect(Gear);
  const float dx = std::max({r.left() - p.x(), p.x() - r.right(), 0.f}), dy = std::max({r.top() - p.y(), p.y() - r.bottom(), 0.f});
  const float d = std::hypot(dx, dy);
  if (fGear.aim(d <= 0 ? 1.f : d < kGearReach * fZoom ? kGearNear : kGearRest, kGearFade)) animate();
}

void PresetWheel::load() {
  fPending = false;
  fUntouched = false;
  DevicePanel* p = panel();
  if (!p) return;
  const int i = highlighted();
  if (p->presetIndex() == i) return;
  if (fHost->presetStep) fHost->presetStep(1);
  p->applyPreset(i);
  if (fHost->presetStep) fHost->presetStep(2);
  fLoaded = true;
  dirty();  // the mark of what plays moves, and the name in the box
}

void PresetWheel::revert() {
  fPending = false;
  DevicePanel* p = panel();
  if (!fLoaded || !p) return;
  if (!(fHost->presetStep && fHost->presetStep(3))) {  // something else was changed meanwhile: only the device goes back
    if (fWas.isObj() && fHost->putDevice) fHost->putDevice(fId, fWas, fWasState.preset);
    else p->putBack(fWasState);
  }
  p = panel();
  if (p && p->state().preset != fWasState.preset) {
    DeviceState s = p->state();
    s.preset = fWasState.preset;
    p->setState(s);
  }
}

void PresetWheel::close() {
  if (fPending) load();
  if (window()) window()->closeLayer(this);
}

void PresetWheel::act(Hit h) {
  switch (h.part) {
    case Tab: turn(h.rel - fGi, true); break;
    case Row:
      turn(h.rel, false);
      load();
      if (!h.rel) close();
      break;
    case Close: close(); break;
    case Gear: {
      close();
      if (pickerSettings) pickerSettings();
      break;
    }
    case Save: {
      close();
      if (DevicePanel* p = panel()) p->askSave();
      break;
    }
    case More: {
      const SkRect r = winRect(), b = rect(More);
      Window* w = window();
      close();
      if (DevicePanel* p = panel()) openMenu(*w, p->ownMenu(), {r.left() + b.left() * winScale(), r.top() + b.top() * winScale()});
      break;
    }
    case Board: break;
    default: close(); break;  // beside it, or the preset's box again: what plays stays
  }
}

bool PresetWheel::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move) {
    aimGear(p);
    const Hit h = hitAt(p);
    if (!(h == fHot)) {
      for (const Hit& q : {fHot, h}) if (q.part != None) invalidate(rect(q.part, q.rel).makeOutset(2, 2));
      fHot = h;
    }
    return true;
  }
  if (e.button != 0) return true;
  if (e.kind == PointerEvent::Down) {
    const bool first = !fPressed;
    fPressed = true;
    fDown_ = hitAt(p);
    fArmed = true;
    if (first && e.clicks >= 2) fDown_ = Hit{Gear, -1};  // the second half of a double click on the preset name: nothing
    if (fDown_.part != None) invalidate(rect(fDown_.part, fDown_.rel).makeOutset(2, 2));
  } else if (e.kind == PointerEvent::Up) {
    const Hit h = fDown_;
    fDown_ = {};
    if (h.part != None) invalidate(rect(h.part, h.rel).makeOutset(2, 2));
    if ((h.part == Gear && h.rel < 0) || !fArmed) return true;  // the press was not in here: the click that opened it
    fArmed = false;
    if (hitAt(p) == h) act(h);
  }
  return true;
}

bool PresetWheel::scroll(const ScrollEvent& e, SkPoint) {
  const bool side = (e.mods & kShift) || std::fabs(e.dx) > std::fabs(e.dy);
  fAcc += std::fabs(e.dy) >= std::fabs(e.dx) ? e.dy : e.dx;
  const float step = e.precise ? 30.f : 1.f;
  int d = 0;
  while (std::fabs(fAcc) >= step) {
    const int k = fAcc > 0 ? -1 : 1;  // wheel up = previous
    fAcc += k * step;
    d += k;
  }
  if (d) turn(d, side);
  return true;
}

bool PresetWheel::key(const KeyEvent& e) {
  if (e.mods & (kPrimary | kAlt | kCtrl | kCmd)) return false;
  if (!panel()) { close(); return true; }  // another track or device stands there now
  switch (e.key) {
    case Key::Down: case Key::Up:
      if (!fUntouched) turn(e.key == Key::Down ? 1 : -1, false);
      loadKey(e.repeat);
      break;
    case Key::Left: case Key::Right:  // the other group plays at once (Ilja, 26 Dec 2026); with the mouse it is only shown
      if (fG.size() < 2) break;
      turn(e.key == Key::Right ? 1 : -1, true);
      loadKey(e.repeat);
      break;
    case Key::Enter:
      if (!fUntouched) load();
      close();
      break;
    case Key::Escape:
      revert();
      close();
      break;
    default: break;
  }
  return true;  // like an open menu: other keys do nothing (Space and the keyboard piano come before)
}

void PresetWheel::wake(double now) {
  if (fStale) { close(); return; }
  if (fPending && now >= fLoadAt - 1e-4) load();
  if (fPending) wakeAt(fLoadAt);
}

bool PresetWheel::tick(double now) {
  const bool open = fOpen.step(now), list = fList.step(now), bar = fBar.step(now), moves = open || list || bar;
  if (moves || fRan) dirty();
  fRan = moves;
  const bool gear = fGear.step(now);
  if (gear || fGearRan) invalidate(rect(Gear).makeOutset(2, 2));  // only its own place
  fGearRan = gear;
  return moves || gear;
}

// ---- the look
PresetWheel::Para& PresetWheel::para(const TextKit& tk, const std::string& s, float size, int weight, float width) const {
  std::string k = s;
  k += '\x1f';
  k += std::to_string((int)std::lround(size * 10)) + ':' + std::to_string(weight) + ':' + std::to_string((int)std::lround(width));
  auto it = fText.find(k);
  if (it != fText.end()) return it->second;
  TextStyle st;
  st.size = size;
  st.weight = weight;
  st.maxLines = 1;
  Para q;
  q.p = tk.layout(s, st, width);
  q.w = width;
  q.h = q.p->getHeight();
  q.wide = q.p->getLongestLine();
  return fText.emplace(std::move(k), std::move(q)).first->second;
}

void PresetWheel::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  if (window() && window()->size() != fWin && !fStale) {  // the window has another size now: it would stand wrong
    fStale = true;
    wakeAt(x.now);
  }
  if (fText.size() > 1500) fText.clear();  // (never while a text of it is in use)
  DevicePanel* dp = panel();
  const int plays = dp ? dp->presetIndex() : -1;
  const auto& g = fG[(size_t)fGi];
  const int n = count();
  const SkColor glass = t.light ? t.ink : SK_ColorWHITE;
  auto hot = [&](Part q, int rel = 0) { return hovered() && fHot == Hit{q, rel}; };
  auto wash = [&](const SkRect& r, Part q, int rel = 0) {
    if (hot(q, rel)) c->drawRRect(cornered(r, 4), fill(withAlpha(glass, fDown_ == Hit{q, rel} ? 0.12f : 0.06f)));
  };
  // one line of text, its middle at y; right = it ends at px
  auto text = [&](const std::string& s, float px, float y, float room, float size, int weight, SkColor col, float side = 0) {
    if (s.empty()) return;
    Para& q = para(x.text, s, size, weight, room);
    Ink ink(c, col);
    q.p->paint(&ink, px - q.wide * side, y - q.h / 2);
  };

  // ---- one shape with the preset's box; it grows out of it
  const float open = fOpen.at(x.now);
  SkRect b = rect(Board);
  if (fUnder) b.fBottom = b.top() + b.height() * open;
  else b.fTop = b.bottom() - b.height() * open;
  const float rad = winCorner(8);
  const bool hasBox = fBox.width() >= 40 && fBox.height() >= 12;
  const SkPath shape = hasBox ? joined(b.makeInset(0.5f, 0.5f), fBox.makeInset(0.5f, 0.5f), fUnder, rad) : SkPath::RRect(b.makeInset(0.5f, 0.5f), rad, rad);
  if (!t.flat) c->drawPath(shape.makeTransform(SkMatrix::Translate(0, 2)), stroke(0x50000000, 3));
  c->drawPath(shape, fill(winBody(t.panel)));
  c->drawPath(shape, stroke(withAlpha(glass, 0.26f), 1));
  if (hasBox) {  // the box keeps showing what plays
    const std::string name = dp ? dp->presetText() : std::string();
    text(name, fBox.centerX(), fBox.centerY(), fBox.width() - 12, t.fs2, 600, t.ink, 0.5f);
  }

  c->save();
  c->clipRect(b.makeInset(1, 1));
  c->translate(fAt.x(), fAt.y());
  c->scale(fZoom, fZoom);
  auto own = [&](const SkRect& r) {  // rect() is in the view's units: back to the picker's own
    return SkRect::MakeLTRB((r.left() - fAt.x()) / fZoom, (r.top() - fAt.y()) / fZoom, (r.right() - fAt.x()) / fZoom, (r.bottom() - fAt.y()) / fZoom);
  };
  const SkPaint rule = fill(withAlpha(glass, 0.09f));

  // ---- every group
  for (int i = 0; i < (int)fTab.size(); ++i) {
    const SkRect r = fTab[(size_t)i].makeInset(1, 1);
    const bool cur = i == fGi;
    if (cur) c->drawRRect(cornered(r, 4), fill(withAlpha(glass, 0.12f)));
    else wash(r, Tab, i);
    text(fG[(size_t)i].name, r.centerX(), r.centerY(), kWide - 30, kTabText, cur ? 600 : 400, cur || hot(Tab, i) ? t.ink : t.lab, 0.5f);
    bool holds = false;  // the preset that plays is in there
    for (int at : fG[(size_t)i].at) holds |= plays >= 0 && at == plays;
    if (holds) c->drawCircle(r.right() - 3.5f, r.top() + 4, 1.6f, fill(t.accent));
  }
  if (!fTab.empty()) c->drawRect(SkRect::MakeXYWH(kPad, fHead - 5, fW - 2 * kPad, 1), rule);

  // ---- its presets
  const SkRect list = SkRect::MakeXYWH(kPad, fHead, fW - 2 * kPad, fRows * kRowH);
  const float top = fList.at(x.now), bar = fBar.at(x.now);
  c->save();
  c->clipRect(list);
  c->drawRRect(cornered(SkRect::MakeXYWH(kPad, fHead + bar * kRowH, list.width(), kRowH), 4), fill(t.accentFill));
  for (int i = std::max(0, (int)std::floor(top)); i < std::min(n, (int)std::ceil(top) + fRows); ++i) {
    const SkRect r = SkRect::MakeXYWH(kPad, fHead + (i - top) * kRowH, list.width(), kRowH);
    const bool cur = i == fPi;
    if (!cur) wash(r, Row, i - fPi);
    text(g.names[(size_t)i], r.left() + 16, r.centerY(), r.width() - 26, kText, cur ? 600 : 400, cur ? t.onAccent : t.ink);
    if (g.at[(size_t)i] == plays) c->drawCircle(r.left() + 8, r.centerY(), 2.2f, fill(cur ? t.onAccent : t.accent));
  }
  if (n > fRows) {  // how far down the list one is
    const float tall = list.height() * fRows / n, y = list.top() + (list.height() - tall) * top / (n - fRows);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(list.right() - 3, y, 2, tall), 1, 1), fill(withAlpha(glass, 0.22f)));
  }
  c->restore();

  // ---- the foot: the user's own presets, which one of how many, the gear to the picker's settings, the X
  const SkRect f = own(rect(Save)), kx = own(rect(Close)), kg = own(rect(Gear));
  c->drawRect(SkRect::MakeXYWH(kPad, f.top() - 3, fW - 2 * kPad, 1), rule);
  wash(f, Save);
  text("Save as my preset\xE2\x80\xA6", f.left() + 6, f.centerY(), f.width() - 8, kSmall, 400, hot(Save) ? t.ink : t.lab);
  if (fOwn) {
    const SkRect m = own(rect(More));
    wash(m, More);
    for (int d = -1; d <= 1; ++d) c->drawCircle(m.centerX() + d * 4.5f, m.centerY(), 1.2f, fill(hot(More) ? t.ink : t.lab));
  }
  text(std::to_string(fPi + 1) + " / " + std::to_string(n), kg.left() - 5, kg.centerY(), 60, kSmall, 400, t.mut, 1);
  wash(kx, Close);
  const SkPaint cross = stroke(hot(Close) ? t.ink : t.lab, 1.2f);
  c->drawLine(kx.centerX() - 3.3f, kx.centerY() - 3.3f, kx.centerX() + 3.3f, kx.centerY() + 3.3f, cross);
  c->drawLine(kx.centerX() + 3.3f, kx.centerY() - 3.3f, kx.centerX() - 3.3f, kx.centerY() + 3.3f, cross);
  if (pickerSettings) {
    wash(kg, Gear);
    c->drawPath(gearSign(kg.centerX(), kg.centerY(), 6), fill(withAlpha(hot(Gear) ? t.ink : t.lab, fGear.at(x.now))));
  }
  c->restore();
}

}  // namespace fn::dev
