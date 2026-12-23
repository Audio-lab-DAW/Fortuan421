// Fortuan Native: the preset wheel (see preset_wheel.h).
#include "devices/preset_wheel.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "modules/skparagraph/include/Paragraph.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
constexpr float kW = 300, kPad = 4, kArrowH = 20, kGroupH = 28, kRowH = 26, kFootH = 28, kGroupW = 106, kSide = 26;
constexpr double kTurn = 0.14, kRest = 0.06;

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
}  // namespace

PresetWheel* PresetWheel::open(DevicePanel& p, DeviceHost* host, SkRect box) {
  if (!p.window() || !host || !p.presetCount()) return nullptr;
  if (host->presetStep) host->presetStep(0);
  auto v = std::make_unique<PresetWheel>(p, host);
  const SkRect mid = v->rect(Row);
  const SkPoint at{box.centerX() - kW / 2, box.centerY() - mid.centerY()};
  return static_cast<PresetWheel*>(p.window()->openLayer(std::move(v), at));
}

PresetWheel::PresetWheel(DevicePanel& p, DeviceHost* host)
    : fHost(host), fLife(host->life), fId(p.state().id), fType(p.def().type), fG(p.presetGroups()), fWasState(p.state()) {
  movable = false;
  outset = 8;
  cursor = Cursor::Point;
  if (host->trackId) fTrack = host->trackId();
  if (host->deviceValue) fWas = host->deviceValue(fId);
  fOwn = p.fromOwn();
  const int now = p.presetIndex();
  fUntouched = now < 0;
  size_t most = 1;
  for (size_t g = 0; g < fG.size(); ++g) {
    most = std::max(most, fG[g].at.size());
    for (size_t i = 0; i < fG[g].at.size(); ++i) if (fG[g].at[i] == now) { fGi = (int)g; fPi = (int)i; }
  }
  fRows = std::clamp((int)most | 1, 3, 7);
  width(kW).height(rect(Save).bottom() + kPad);
}

PresetWheel::~PresetWheel() {
  if (fPending && !fLife.expired()) load();  // closed right after a key: that preset still lands
}

DevicePanel* PresetWheel::panel() const {
  if (fLife.expired() || !fHost->panelOf || (fHost->trackId && fHost->trackId() != fTrack)) return nullptr;
  DevicePanel* p = fHost->panelOf(fId);
  return p && p->def().type == fType ? p : nullptr;
}

int PresetWheel::before(int n) const { return std::min(fRows / 2, (n - 1) / 2); }
int PresetWheel::after(int n) const { return std::min(fRows / 2, n / 2); }

SkRect PresetWheel::rect(Part p, int rel) const {
  const float list = kPad + kArrowH + kGroupH, end = list + fRows * kRowH;
  switch (p) {
    case Up: return SkRect::MakeXYWH(kW / 2 - 40, kPad, 80, kArrowH);
    case Close: return SkRect::MakeXYWH(kW - kPad - 24, kPad, 24, kArrowH);
    case Left: return SkRect::MakeXYWH(kPad, kPad + kArrowH, kSide, kGroupH);
    case Right: return SkRect::MakeXYWH(kW - kPad - kSide, kPad + kArrowH, kSide, kGroupH);
    case Group: return SkRect::MakeXYWH(kW / 2 - kGroupW / 2 + rel * kGroupW, kPad + kArrowH, kGroupW, kGroupH);
    case Row: return SkRect::MakeXYWH(kPad + 4, list + (fRows / 2 + rel) * kRowH, kW - 2 * kPad - 8, kRowH);
    case Down: return SkRect::MakeXYWH(kW / 2 - 40, end, 80, kArrowH);
    case Save: return SkRect::MakeXYWH(kPad, end + kArrowH, kW - 2 * kPad - (fOwn ? 34 : 0), kFootH);
    case More: return fOwn ? SkRect::MakeXYWH(kW - kPad - 34, end + kArrowH, 34, kFootH) : SkRect::MakeEmpty();
    default: return SkRect::MakeEmpty();
  }
}

PresetWheel::Hit PresetWheel::hitAt(SkPoint p) const {
  const bool groups = fG.size() > 1;
  for (Part q : {Close, Up, Down, Save, More}) if (rect(q).contains(p.x(), p.y())) return {q, 0};
  if (groups) {
    for (Part q : {Left, Right}) if (rect(q).contains(p.x(), p.y())) return {q, 0};
    const int n = (int)fG.size();
    for (int r = -std::min(1, (n - 1) / 2); r <= std::min(1, n / 2); ++r) if (rect(Group, r).contains(p.x(), p.y())) return {Group, r};
  }
  const int n = (int)fG[(size_t)fGi].at.size();
  for (int r = -before(n); r <= after(n); ++r) if (rect(Row, r).contains(p.x(), p.y())) return {Row, r};
  return {};
}

std::string PresetWheel::hintAt(SkPoint) const {
  return "Up and Down play the presets live · Left and Right change the group · Click a preset to load it · Esc puts the old sound back";
}

void PresetWheel::hoverChanged() {
  if (!hovered()) fHot = {};
  invalidate();
}

// ---- turning and loading
void PresetWheel::turn(int d, bool groups) {
  const int n = groups ? (int)fG.size() : (int)fG[(size_t)fGi].at.size();
  fUntouched = false;
  if (n < 2 || !d) return;
  if (groups) {
    fGi = around(fGi + d, n);
    fPi = 0;
    fMoveY.jump(0);
  } else {
    fPi = around(fPi + d, n);
  }
  (groups ? fMoveX : fMoveY).start((float)d, 0, now(), kTurn);
  fHot = {};
  animate();
  invalidate();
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
  invalidate();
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
    case Up: turn(-1, false); break;
    case Down: turn(1, false); break;
    case Left: turn(-1, true); break;
    case Right: turn(1, true); break;
    case Group: turn(h.rel, true); break;
    case Row:
      turn(h.rel, false);
      load();
      if (!h.rel) close();
      break;
    case Close: close(); break;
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
    default: break;
  }
}

bool PresetWheel::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move) {
    const Hit h = hitAt(p);
    if (!(h == fHot)) { fHot = h; invalidate(); }
    return true;
  }
  if (e.button != 0) return true;
  if (e.kind == PointerEvent::Down) {
    const bool first = !fPressed;
    fPressed = true;
    fDown = first && e.clicks >= 2 ? Hit{} : hitAt(p);  // the second half of a double click on the preset name
    invalidate();
  } else if (e.kind == PointerEvent::Up) {
    const Hit h = fDown;
    fDown = {};
    invalidate();
    if (h.part != None && hitAt(p) == h) act(h);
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
      if (!e.repeat) load();
      else { fUntouched = false; fPending = true; wakeAt(now() + kRest); }  // held down: the sound follows once the wheel rests
      break;
    case Key::Left: case Key::Right: turn(e.key == Key::Right ? 1 : -1, true); break;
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

void PresetWheel::wake(double) { if (fPending) load(); }

bool PresetWheel::tick(double now) {
  invalidate();
  return fMoveX.running(now) || fMoveY.running(now);
}

// ---- the look
void PresetWheel::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  const SkRect b = bounds();
  c->drawRRect(SkRRect::MakeRectXY(b.makeOffset(0, 3).makeOutset(1, 1), t.radiusL + 1, t.radiusL + 1), fill(SkColorSetARGB(70, 0, 0, 0)));
  c->drawRRect(SkRRect::MakeRectXY(b, t.radiusL, t.radiusL), fill(mix(t.panel2, t.glass, 0.5f)));
  const SkColor edge = t.light ? withAlpha(t.ink, 0.18f) : SkColorSetARGB(28, 255, 255, 255);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), t.radiusL, t.radiusL), stroke(edge, 1));

  auto text = [&](const std::string& s, SkRect r, float size, int weight, SkColor col, float a, bool dot) {
    if (a <= 0.02f) return;
    TextStyle st;
    st.size = size;
    st.weight = weight;
    st.color = withAlpha(col, a);
    st.align = 1;
    st.maxLines = 1;
    const float side = dot ? 16 : 4;
    auto p = x.text.layout(s, st, r.width() - 2 * side);
    p->paint(c, r.left() + side, r.centerY() - p->getHeight() / 2);
    if (dot) c->drawCircle(std::max(r.left() + 8, r.centerX() - p->getLongestLine() / 2 - 10), r.centerY(), 3, fill(withAlpha(t.accent, a)));
  };
  auto hot = [&](Part q, int rel = 0) { return hovered() && fHot == Hit{q, rel}; };
  auto wash = [&](Part q, int rel = 0) {
    if (hot(q, rel)) c->drawRRect(SkRRect::MakeRectXY(rect(q, rel).makeInset(1, 1), t.radius, t.radius), fill(withAlpha(t.ink, fDown == Hit{q, rel} ? 0.14f : 0.07f)));
  };
  auto arrow = [&](Part q, float dx, float dy) {  // a small chevron
    wash(q);
    const SkPoint m = rect(q).center();
    SkPathBuilder a;
    a.moveTo(m.x() - 2.5f * dx - 5 * dy, m.y() - 2.5f * dy - 5 * dx).lineTo(m.x() + 2.5f * dx, m.y() + 2.5f * dy)
        .lineTo(m.x() - 2.5f * dx + 5 * dy, m.y() - 2.5f * dy + 5 * dx);
    c->drawPath(a.detach(), stroke(hot(q) ? t.ink : t.mut, 1.5f));
  };
  const auto& g = fG[(size_t)fGi];
  const int n = (int)g.at.size(), gn = (int)fG.size();

  arrow(Up, 0, -1);
  arrow(Down, 0, 1);
  wash(Close);
  const SkPoint k = rect(Close).center();
  const SkPaint cross = stroke(hot(Close) ? t.ink : t.mut, 1.4f);
  c->drawLine(k.x() - 3.5f, k.y() - 3.5f, k.x() + 3.5f, k.y() + 3.5f, cross);
  c->drawLine(k.x() + 3.5f, k.y() - 3.5f, k.x() - 3.5f, k.y() + 3.5f, cross);

  // the groups
  if (gn > 1) { arrow(Left, -1, 0); arrow(Right, 1, 0); }
  c->save();
  c->clipRect(SkRect::MakeLTRB(kPad + kSide, kPad + kArrowH, kW - kPad - kSide, kPad + kArrowH + kGroupH));
  const float mx = fMoveX.at(x.now);
  for (int r = -std::min(1, (gn - 1) / 2); r <= std::min(1, gn / 2); ++r) {
    const float at = r + mx;
    text(fG[(size_t)around(fGi + r, gn)].name, rect(Group).makeOffset(at * kGroupW, 0), 12, r ? 400 : 600,
         r && !hot(Group, r) ? t.mut : t.ink, std::max(0.f, 1 - std::fabs(at) * 0.35f), false);
  }
  c->restore();

  // the presets of the group
  const SkRect mid = rect(Row);
  const float top = rect(Row, -(fRows / 2)).top(), bottom = rect(Row, fRows / 2).bottom();
  c->drawLine(kPad + 4, top - 0.5f, kW - kPad - 4, top - 0.5f, stroke(edge, 1));
  c->drawRRect(SkRRect::MakeRectXY(mid, t.radius, t.radius), fill(withAlpha(t.accent, hot(Row) ? 0.32f : 0.24f)));
  for (int r = -before(n); r <= after(n); ++r) if (r) wash(Row, r);
  DevicePanel* p = panel();
  const int plays = p ? p->presetIndex() : -1;
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, top, kW, bottom));
  const float my = fMoveY.at(x.now);
  for (int r = -before(n); r <= after(n); ++r) {
    const float at = r + my;
    const int i = around(fPi + r, n);
    text(g.names[(size_t)i], mid.makeOffset(0, at * kRowH), 13, r ? 400 : 600, t.ink,
         hot(Row, r) ? 1.f : std::max(0.f, 1 - std::fabs(at) * 0.22f), g.at[(size_t)i] == plays);
  }
  c->restore();

  // the foot: the user's own presets
  const SkRect f = rect(Save);
  c->drawLine(kPad + 4, f.top() + 0.5f, kW - kPad - 4, f.top() + 0.5f, stroke(edge, 1));
  wash(Save);
  text("Save as my preset\xE2\x80\xA6", f, 12, 400, hot(Save) ? t.ink : t.lab, 1, false);
  if (fOwn) {
    wash(More);
    const SkPoint m = rect(More).center();
    for (int d = -1; d <= 1; ++d) c->drawCircle(m.x() + d * 5, m.y(), 1.4f, fill(hot(More) ? t.ink : t.lab));
  }
}

}  // namespace fn::dev
