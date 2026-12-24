// Fortuan Native: the preset picker (see preset_wheel.h).
#include "devices/preset_wheel.h"

#include <algorithm>
#include <cmath>
#include <variant>

#include "core/text.h"
#include "core/ui/widgets.h"
#include "include/core/SkBlurTypes.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkImage.h"
#include "include/core/SkMaskFilter.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/core/SkSurface.h"
#include "include/effects/SkGradientShader.h"
#include "modules/skparagraph/include/Paragraph.h"
#include "modules/skparagraph/include/ParagraphPainter.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
// the picker's own units, around the anchor (the middle of the preset name)
constexpr float kRowW = 200, kRowH = 28, kCardW = 292, kCardH = 52, kFirst = 30;  // kFirst: where the first row starts
constexpr float kShrink = 0.925f;                 // every row is this much of the one before
constexpr float kPillar = 0.82f, kPillarAt = 166, kPillarGap = 14;  // the columns: size per step, where the first starts
constexpr float kTickAt = 158;                    // the ladder of marks, from the middle
constexpr float kTabH = 28, kTabsAbove = 76;      // the tabs stand this far above the highest row
constexpr float kSaveBelow = 18, kSaveH = 28, kSaveW = 200;
constexpr float kStepY = 26, kStepX = 248;        // how far a step throws the rows and the columns, before they land
constexpr int kRows = 13, kRowsSmall = 7, kCols = 5, kColsSmall = 2;
constexpr double kTurnY = 0.15, kTurnX = 0.19, kRest = 0.06, kGlide = 0.085, kChip = 0.12;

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
int sign(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

// a step lands like a latch: fast to the goal, a little past it, a little back, still
float spring(float k) {
  auto ease = [](float u) { return u * u * (3 - 2 * u); };
  if (k < 0.5f) { const float u = 1 - k / 0.5f; return -0.11f + 1.11f * u * u; }
  if (k < 0.78f) return -0.11f + 0.145f * ease((k - 0.5f) / 0.28f);
  return 0.035f * (1 - ease((k - 0.78f) / 0.22f));
}

std::string caps(std::string s) {
  for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
  return s;
}

// a laid-out text drawn in any colour, strength and softness: the paragraph and its glyphs are kept, only the paint differs
class Ink final : public skia::textlayout::ParagraphPainter {
 public:
  Ink(SkCanvas* c, SkColor col, sk_sp<SkMaskFilter> soft) : fC(c), fCol(col), fSoft(std::move(soft)) {}
  void drawTextBlob(const sk_sp<SkTextBlob>& blob, SkScalar x, SkScalar y, const SkPaintOrID& paint) override {
    SkPaint p;
    if (const SkPaint* own = std::get_if<SkPaint>(&paint)) p = *own;
    p.setAntiAlias(true);
    p.setColor(fCol);
    p.setMaskFilter(fSoft);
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
  sk_sp<SkMaskFilter> fSoft;
};
}  // namespace

void PresetWheel::Step::start(float f, double now, double d) {
  from = f;
  t0 = now;
  dur = Tween::instant || !pickerLook.bounce ? 0 : d;
}
float PresetWheel::Step::at(double now) const { return running(now) ? from * spring((float)((now - t0) / dur)) : 0.f; }

PresetWheel* PresetWheel::open(DevicePanel& p, DeviceHost* host, SkRect box) {
  Window* w = p.window();
  if (!w || !host || !p.presetCount()) return nullptr;
  if (host->presetStep) host->presetStep(0);
  // it lies over the whole window: 4 points stay free around a layer
  const SkSize win = w->size();
  auto v = std::make_unique<PresetWheel>(p, host, win, SkPoint{box.centerX() - 4, box.centerY() - 4});
  auto* me = static_cast<PresetWheel*>(w->openLayer(std::move(v), {4, 4}));
  me->fOpen.start(0.35f, 1, me->now(), 0.09);
  me->fChip.jump((float)me->fGi);
  me->animate();
  return me;
}

PresetWheel::PresetWheel(DevicePanel& p, DeviceHost* host, SkSize win, SkPoint anchor)
    : fHost(host), fLife(host->life), fId(p.state().id), fType(p.def().type), fG(p.presetGroups()), fWasState(p.state()),
      fWin(win), fAnchor(anchor) {
  movable = false;
  outset = 6;
  if (host->trackId) fTrack = host->trackId();
  if (host->deviceValue) fWas = host->deviceValue(fId);
  fOwn = p.fromOwn();
  const int now = p.presetIndex();
  fUntouched = now < 0;
  for (size_t g = 0; g < fG.size(); ++g)
    for (size_t i = 0; i < fG[g].at.size(); ++i) if (fG[g].at[i] == now) { fGi = (int)g; fPi = (int)i; }
  fOpen.jump(1);
  fChip.jump((float)fGi);
  width(std::max(60.f, win.width() - 8)).height(std::max(60.f, win.height() - 8));
  measure();
  layTabs(p.window()->text());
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
void PresetWheel::measure() {
  fLook = pickerLook;
  fZoom = fLook.compact ? 0.84f : 1.f;
  const int most = fLook.compact ? kRowsSmall : kRows;
  const float W = fWin.width() - 8, H = fWin.height() - 8;
  // the rows: each a little smaller, fainter and softer than the one before
  fV.assign(1, Slot{});
  std::vector<float> edge{kFirst};
  float y = kFirst;
  for (int d = 1; d <= most; ++d) {
    const float s = std::pow(kShrink, (float)d), h = kRowH * s;
    fV.push_back({y + h / 2, s, std::pow(s, 1.15f), fLook.soft ? std::max(0, d - (fLook.compact ? 3 : 5)) * 0.28f : 0.f});
    y += h;
    edge.push_back(y);
  }
  // as many as there is room for above (under the tabs) and below (over "Save as my preset")
  auto fit = [&](float room) {
    int n = 1;
    for (int d = 2; d <= most; ++d) if (edge[(size_t)d] <= room) n = d;
    return n;
  };
  fUp = fit((fAnchor.y() - 6) / fZoom - kTabsAbove);
  fDown = fit((H - fAnchor.y() - 6) / fZoom - kSaveBelow - kSaveH);
  // the tabs and "Save as my preset" stand where the longest group of this instrument ends, not where the room ends
  int needUp = 0, needDown = 0;
  for (const auto& g : fG) {
    int a, b;
    span((int)g.at.size(), fUp, fDown, a, b);
    needUp = std::max(needUp, a);
    needDown = std::max(needDown, b);
  }
  fReachUp = edge[(size_t)std::min(fUp, std::max(needUp, 3))];
  fReachDown = edge[(size_t)std::min(fDown, std::max(needDown, 3))];
  fColRows = fLook.compact ? 5 : 10;
  // the columns: like a row of pillars
  static const float strong[kCols + 1] = {1, 0.86f, 0.62f, 0.42f, 0.27f, 0.15f}, soft[kCols + 1] = {0, 0.25f, 0.7f, 1.2f, 1.8f, 2.4f};
  fH.assign(1, Pillar{});
  fFitL = fFitR = 0;
  const int cols = !fLook.columns ? 0 : fLook.compact ? kColsSmall : kCols;
  const float roomL = (fAnchor.x() - 6) / fZoom, roomR = (W - fAnchor.x() - 6) / fZoom;
  float x = kPillarAt;
  for (int k = 1; k <= cols; ++k) {
    const float s = std::pow(kPillar, (float)k), w = kRowW * s;
    fH.push_back({x + w / 2, s, strong[k] * (fLook.compact && k == cols ? 0.7f : 1.f), fLook.soft ? soft[k] : 0.f});
    if (x + w <= roomL) fFitL = k;
    if (x + w <= roomR) fFitR = k;
    x += w + kPillarGap * s;
  }
  fTabRoom = std::max(120.f, W / fZoom - 40 - 60);  // 60: the X and the gear behind the tabs
}

void PresetWheel::span(int n, int up, int down, int& above, int& below) const {
  below = std::min(down, n / 2);
  above = std::min(up, n - 1 - below);
  below = std::min(down, n - 1 - above);
}

float PresetWheel::strength(int d, int most) const {
  const Slot& v = fV[(size_t)d];
  const int left = most - d;  // rows that still follow where the room ends
  return v.o * (most < kRows && left < 2 ? (left + 1) / 3.f : 1.f);
}

int PresetWheel::columnsRight() const {
  const int n = tabCount();
  const int right = std::min(fFitR, n / 2), left = std::min(fFitL, n - 1 - right);
  return std::min(fFitR, n - 1 - left);
}
int PresetWheel::columnsLeft() const {
  const int n = tabCount();
  return std::min(fFitL, n - 1 - std::min(fFitR, n / 2));
}

void PresetWheel::layTabs(const TextKit& tk) {
  const int gn = tabCount();
  std::vector<float> want((size_t)gn);
  float all = 0;
  for (int i = 0; i < gn; ++i) {
    const auto& g = fG[(size_t)i];
    want[(size_t)i] = std::ceil(para(tk, g.name, 12.5f, 600, 400).wide + para(tk, std::to_string(g.at.size()), 10.5f, 400, 40).wide + 5 + 12 + 24);
    all += want[(size_t)i];
  }
  const float k = all > fTabRoom ? fTabRoom / all : 1.f;
  all *= k;
  const float lo = (-fAnchor.x() + 20) / fZoom, hi = (fWin.width() - 8 - fAnchor.x() - 20) / fZoom - all - 60;
  float x = std::round(std::max(lo, std::min(-all / 2, hi)));
  fTabX.assign(1, x);
  for (int i = 0; i < gn; ++i) fTabX.push_back(x += std::floor(want[(size_t)i] * k));
}

SkRect PresetWheel::put(SkRect r) const {
  return SkRect::MakeLTRB(fAnchor.x() + r.left() * fZoom, fAnchor.y() + r.top() * fZoom, fAnchor.x() + r.right() * fZoom, fAnchor.y() + r.bottom() * fZoom);
}

// in the picker's own units
static SkRect ownRect(float cx, float cy, float w, float h) { return SkRect::MakeXYWH(cx - w / 2, cy - h / 2, w, h); }

SkRect PresetWheel::rect(Part p, int rel, int col) const {
  const float tabsTop = std::max(-fReachUp - kTabsAbove, (-fAnchor.y() + 6) / fZoom), end = fTabX.back();
  const float saveTop = fReachDown + kSaveBelow;
  switch (p) {
    case Tab: return rel < 0 || rel >= tabCount() ? SkRect::MakeEmpty() : put(SkRect::MakeLTRB(fTabX[(size_t)rel], tabsTop, fTabX[(size_t)rel + 1], tabsTop + kTabH));
    case Close: return put(SkRect::MakeXYWH(end + 8, tabsTop + 1, 26, 26));
    case Gear: return put(SkRect::MakeXYWH(end + 34, tabsTop + 1, 26, 26));
    case Save: return put(SkRect::MakeXYWH(-kSaveW / 2, saveTop, kSaveW - (fOwn ? 34 : 0), kSaveH));
    case More: return fOwn ? put(SkRect::MakeXYWH(kSaveW / 2 - 34, saveTop, 34, kSaveH)) : SkRect::MakeEmpty();
    case Group: return rect(Row, 0, rel);
    case Row: {
      const int d = std::abs(rel), k = std::abs(col);
      if (d >= (int)fV.size() || k >= (int)fH.size()) return SkRect::MakeEmpty();
      const Slot& v = fV[(size_t)d];
      const Pillar& h = fH[(size_t)k];
      const float cx = sign(col) * h.x, cy = sign(rel) * v.y * h.s;
      if (!d) return put(ownRect(cx, 0, (k ? kRowW : kCardW) * h.s, kCardH * h.s));
      return put(ownRect(cx, cy, (k ? kRowW : 260) * v.s * h.s, kRowH * v.s * h.s));
    }
    default: return SkRect::MakeEmpty();
  }
}

PresetWheel::Hit PresetWheel::hitAt(SkPoint p) const {
  auto in = [&](Part q, int rel = 0, int col = 0) { return rect(q, rel, col).contains(p.x(), p.y()); };
  if (in(Close)) return {Close};
  if (pickerSettings && in(Gear)) return {Gear};
  if (in(Save)) return {Save};
  if (in(More)) return {More};
  const int gn = tabCount();
  for (int i = 0; i < gn; ++i) if (in(Tab, i)) return {Tab, i};
  int a, b;
  span((int)fG[(size_t)fGi].at.size(), fUp, fDown, a, b);
  for (int r = -a; r <= b; ++r) if (in(Row, r)) return {Row, r};
  for (int k = -columnsLeft(); k <= columnsRight(); ++k) {
    if (!k) continue;
    if (in(Group, k)) return {Group, k};
    span((int)fG[(size_t)around(fGi + k, gn)].at.size(), std::min(fColRows, fUp), std::min(fColRows, fDown), a, b);
    for (int r = -a; r <= b; ++r) if (r && in(Row, r, k)) return {Row, r, k};
  }
  return {};
}

Cursor PresetWheel::cursorAt(SkPoint local, uint32_t) const { return hitAt(local).part == None ? Cursor::Arrow : Cursor::Point; }

std::string PresetWheel::hintAt(SkPoint) const {
  return "Up and Down play the presets live · Left and Right change the group · Click a group to turn there · Click a preset to load it · Esc puts the old sound back";
}

void PresetWheel::hoverChanged() {
  if (!hovered()) fHot = {};
  invalidate();
}

void PresetWheel::themeChanged() { fText.clear(); }

// what has to be drawn again: the groups move = from the tabs down to "Save as my preset"; only the drum = its strip
void PresetWheel::dirty(bool groups) {
  const float half = (kTickAt + 22) * fZoom, top = rect(Tab, 0).top() - 14, bottom = rect(Save).bottom() + 12;
  if (groups) invalidate(SkRect::MakeLTRB(0, top, bounds().width(), bottom));
  else invalidate(SkRect::MakeLTRB(fAnchor.x() - half, top, fAnchor.x() + half, bottom));
}

// ---- turning and loading
void PresetWheel::turn(int d, bool groups) {
  const int n = groups ? tabCount() : (int)fG[(size_t)fGi].at.size();
  fUntouched = false;
  if (n < 2 || !d) return;
  const double t = now();
  const float throwBy = std::clamp((float)d, -1.5f, 1.5f);
  if (groups) {
    fGi = around(fGi + d, n);
    fPi = 0;
    fStepY.dur = 0;
    fStepX.start(throwBy, t, kTurnX);
    if (Tween::instant || !pickerLook.bounce) fChip.jump((float)fGi);
    else fChip.start(fChip.at(t), (float)fGi, t, kChip);
  } else {
    fPi = around(fPi + d, n);
    fStepY.start(throwBy, t, kTurnY);
  }
  fHot = {};
  animate();
  dirty(groups);
}

void PresetWheel::glide(int group, int row) {
  arrive();
  const int n = tabCount();
  int d = around(group - fGi, n);
  if (d > n / 2) d -= n;
  auto land = [&] {
    if (row < 0) return;
    const int m = (int)fG[(size_t)fGi].at.size();
    int by = around(row - fPi, m);
    if (by > m / 2) by -= m;
    turn(by, false);
    load();
  };
  if (!d) { land(); return; }
  fGlideDir = sign(d);
  turn(fGlideDir, true);
  if (fGi == group) { land(); return; }
  fGoal = group;
  fGoalRow = row;
  fGlideAt = now() + kGlide;
  wakeAt(fGlideAt);
}

void PresetWheel::arrive() {
  if (fGoal < 0) return;
  const int goal = fGoal, row = fGoalRow;
  fGoal = fGoalRow = -1;
  if (goal != fGi) turn(around(goal - fGi, tabCount()) > tabCount() / 2 ? -1 : 1, true);  // the last step, as a step
  fGi = goal;
  fChip.jump((float)fGi);
  fPi = 0;
  if (row >= 0) {
    fPi = std::min(row, (int)fG[(size_t)fGi].at.size() - 1);
    load();
  }
  dirty(true);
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
  dirty(true);  // the blue mark of what plays moves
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
  fGoal = fGoalRow = -1;
  if (fPending) load();
  if (window()) window()->closeLayer(this);
}

void PresetWheel::act(Hit h) {
  const int gn = tabCount();
  switch (h.part) {
    case Tab: glide(h.rel, -1); break;
    case Group: glide(around(fGi + h.rel, gn), -1); break;
    case Row:
      if (h.col) {  // a preset of another group: there, and loaded
        const int g = around(fGi + h.col, gn);
        glide(g, around(h.rel, (int)fG[(size_t)g].at.size()));
        break;
      }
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
    default: close(); break;  // beside it: what plays stays
  }
}

bool PresetWheel::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move) {
    const Hit h = hitAt(p);
    if (!(h == fHot)) {
      for (const Hit& q : {fHot, h}) if (q.part != None) invalidate(rect(q.part, q.rel, q.col).makeOutset(8, 8));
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
    if (fDown_.part != None) invalidate(rect(fDown_.part, fDown_.rel, fDown_.col).makeOutset(8, 8));
  } else if (e.kind == PointerEvent::Up) {
    const Hit h = fDown_;
    fDown_ = {};
    if (h.part != None) invalidate(rect(h.part, h.rel, h.col).makeOutset(8, 8));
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
  if (d) { arrive(); turn(d, side); }
  return true;
}

bool PresetWheel::key(const KeyEvent& e) {
  if (e.mods & (kPrimary | kAlt | kCtrl | kCmd)) return false;
  if (!panel()) { close(); return true; }  // another track or device stands there now
  switch (e.key) {
    case Key::Down: case Key::Up:
      arrive();
      if (!fUntouched) turn(e.key == Key::Down ? 1 : -1, false);
      if (!e.repeat) load();
      else {  // held down: the sound follows once the drum rests
        fUntouched = false;
        fPending = true;
        fLoadAt = now() + kRest;
        wakeAt(fLoadAt);
      }
      break;
    case Key::Left: case Key::Right:
      arrive();
      turn(e.key == Key::Right ? 1 : -1, true);
      break;
    case Key::Enter:
      arrive();
      if (!fUntouched) load();
      close();
      break;
    case Key::Escape:
      fGoal = fGoalRow = -1;
      revert();
      close();
      break;
    default: break;
  }
  return true;  // like an open menu: other keys do nothing (Space and the keyboard piano come before)
}

void PresetWheel::wake(double now) {
  if (fStale) { close(); return; }
  if (fGoal >= 0 && now >= fGlideAt - 1e-4) {
    turn(fGlideDir, true);
    if (fGi == fGoal) {
      const int row = fGoalRow;
      fGoal = fGoalRow = -1;
      if (row >= 0) {
        const int m = (int)fG[(size_t)fGi].at.size();
        int by = around(row - fPi, m);
        if (by > m / 2) by -= m;
        turn(by, false);
        load();
      }
    } else {
      fGlideAt = now + kGlide;
    }
  }
  if (fPending && now >= fLoadAt - 1e-4) load();
  // one wake per view: whatever is still due
  if (fGoal >= 0) wakeAt(fGlideAt);
  if (fPending) wakeAt(fLoadAt);
}

bool PresetWheel::tick(double now) {
  const bool open = fOpen.running(now), x = fStepX.running(now) || fChip.running(now) || open, y = fStepY.running(now);
  if (open || fRanOpen) {
    invalidate();
  } else if (x || fRanX) {
    dirty(true);
  } else if (y || fRanY) {
    dirty(false);
  }
  fRanOpen = open;
  fRanX = x;
  fRanY = y;
  return x || y;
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

// The dark behind the picker, as a small picture of strengths (a quarter of the points each way: everything in it is
// soft). Drawing it is one stretched picture a frame; its gradients, drawn each frame, cost five times the rest of the
// picker together where the processor draws.
void PresetWheel::makeVeil() {
  const float q = 0.25f;
  const SkRect all = bounds().makeOutset(5, 5);
  if (all.width() < 20 || all.height() < 20) return;
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeA8((int)std::ceil(all.width() * q), (int)std::ceil(all.height() * q)));
  if (!surf) return;
  SkCanvas* c = surf->getCanvas();
  c->clear(SK_ColorTRANSPARENT);
  c->scale(q, q);
  c->translate(-all.left(), -all.top());
  auto dark = [](float a) { return SkColorSetARGB((U8CPU)std::lround(255 * std::clamp(a, 0.f, 1.f)), 0, 0, 0); };
  const float dim = std::clamp(fLook.dim, 0.f, 0.8f), veil = std::clamp(dim / 0.46f, 0.35f, 1.3f);
  if (dim > 0.004f) c->drawRect(all, fill(dark(dim)));
  c->translate(fAnchor.x(), fAnchor.y());
  c->scale(fZoom, fZoom);
  const int cl = columnsLeft(), cr = columnsRight();
  const float tabsTop = std::max(-fReachUp - kTabsAbove, (-fAnchor.y() + 6) / fZoom), tl = fTabX.front(), tr = fTabX.back();
  const float left = cl ? fH[(size_t)cl].x + kRowW * fH[(size_t)cl].s / 2 : kCardW / 2 + 60;
  const float right = cr ? fH[(size_t)cr].x + kRowW * fH[(size_t)cr].s / 2 : kCardW / 2 + 60;
  const SkRect band = SkRect::MakeLTRB(-left - 90, tabsTop - 40, right + 90, fReachDown + kSaveBelow + kSaveH + 40);
  {  // a soft dark cloud under the columns
    const SkColor cs[3] = {dark(std::min(0.9f, 0.78f * veil)), dark(std::min(0.85f, 0.68f * veil)), dark(0)};
    const float at[3] = {0, 0.72f, 1};
    SkPaint cloud;
    cloud.setAntiAlias(true);
    c->save();
    c->translate(band.centerX(), band.centerY());
    c->scale(1, (band.height() / 2) / std::max(1.f, band.width() / 2));
    cloud.setShader(SkGradientShader::MakeRadial({0, 0}, band.width() / 2, cs, at, 3, SkTileMode::kClamp));
    c->drawCircle(0, 0, band.width() / 2, cloud);
    c->restore();
  }
  {  // a darker stripe under the drum: the words stay readable however little the app is darkened
    const SkPoint pts[2] = {{-190, 0}, {190, 0}};
    const SkColor ss[3] = {dark(0), dark(std::min(0.7f, 0.46f * std::max(veil, 1.f))), dark(0)};
    SkPaint stripe;
    stripe.setShader(SkGradientShader::MakeLinear(pts, ss, nullptr, 3, SkTileMode::kClamp));
    c->drawRect(SkRect::MakeLTRB(-190, band.top() + 30, 190, band.bottom() - 30), stripe);
  }
  {  // the tabs may stand over anything in the app: a dark band behind them, fading at its ends
    const SkPoint pts[2] = {{tl - 50, 0}, {tr + 110, 0}};
    const float k = std::min(0.8f, 0.6f * std::max(veil, 1.f)), span = tr + 160 - tl, at[4] = {0, 50 / span, 1 - 50 / span, 1};
    const SkColor bs[4] = {dark(0), dark(k), dark(k), dark(0)};
    SkPaint p;
    p.setAntiAlias(true);
    p.setShader(SkGradientShader::MakeLinear(pts, bs, at, 4, SkTileMode::kClamp));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(tl - 50, tabsTop - 8, tr + 110, tabsTop + 46), 12, 12), p);
  }
  fVeil = surf->makeImageSnapshot();
}

void PresetWheel::paint(SkCanvas* c, const Ctx& x) {
  const Theme& t = x.th;
  if (window() && window()->size() != fWin && !fStale) {  // the window has another size now: it would stand wrong
    fStale = true;
    wakeAt(x.now);
  }
  if (fText.size() > 1500) fText.clear();  // (never while a text of it is in use)
  const SkRect all = bounds().makeOutset(5, 5);
  const float shown = fOpen.at(x.now);
  const bool fading = shown < 0.995f;
  if (fading) c->saveLayerAlphaf(&all, shown);

  // the app goes dark behind it, most where the words stand: one kept picture, drawn in the night's colour
  const SkColor night = t.light ? t.bg : SK_ColorBLACK;
  if (!fVeil) makeVeil();
  if (fVeil) {
    SkPaint p;
    p.setColor(night);
    c->drawImageRect(fVeil, all, SkSamplingOptions(SkFilterMode::kLinear), &p);
  }

  c->save();
  c->translate(fAnchor.x(), fAnchor.y());
  c->scale(fZoom, fZoom);
  const SkRect seen = c->getLocalClipBounds();
  auto gone = [&](const SkRect& r) { return !SkRect::Intersects(r, seen); };

  const int gn = tabCount(), cl = columnsLeft(), cr = columnsRight();
  const auto& g = fG[(size_t)fGi];
  const int n = (int)g.at.size();
  const float tabsTop = std::max(-fReachUp - kTabsAbove, (-fAnchor.y() + 6) / fZoom), tl = fTabX.front(), tr = fTabX.back();
  auto tabL = [&](int i) { return fTabX[(size_t)i]; };
  auto tabWide = [&](int i) { return fTabX[(size_t)i + 1] - fTabX[(size_t)i]; };

  const SkColor glass = t.light ? t.ink : SK_ColorWHITE;
  const SkColor label = mix(t.accent, t.ink, 0.5f);
  DevicePanel* dp = panel();
  const int plays = dp ? dp->presetIndex() : -1;
  auto hot = [&](Part q, int rel = 0, int col = 0) { return hovered() && fHot == Hit{q, rel, col}; };
  auto down = [&](Part q, int rel = 0, int col = 0) { return fDown_ == Hit{q, rel, col}; };
  // a text around a point, `size` points before `scale`; dot = the blue mark of the preset that plays
  auto text = [&](const std::string& s, float cx, float cy, float room, float size, int weight, SkColor col, float a, float scale, float soft, bool dot) {
    if (a <= 0.02f || s.empty()) return;
    const float half = room * scale / 2 + 14 * scale, tall = size * scale;
    if (gone(SkRect::MakeLTRB(cx - half - 4, cy - tall - 4, cx + half + 4, cy + tall + 4))) return;
    Para& q = para(x.text, s, size, weight, room - (dot ? 24 : 0));
    Ink ink(c, withAlpha(col, std::min(1.f, a)), soft > 0.01f ? SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, soft / std::max(0.2f, scale)) : nullptr);
    c->save();
    c->translate(cx, cy);
    c->scale(scale, scale);
    const float lx = -q.wide / 2 + (dot ? 6 : 0);
    q.p->paint(&ink, lx, -q.h / 2);
    if (dot) {
      SkPaint d = fill(withAlpha(t.accent, std::min(1.f, a)));
      if (soft > 0.01f) d.setMaskFilter(SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, soft / std::max(0.2f, scale)));
      c->drawCircle(lx - 9, 0, 3, d);
    }
    c->restore();
  };
  // rects come from rect() in the view's units: back to the picker's own
  auto own = [&](const SkRect& r) {
    return SkRect::MakeLTRB((r.left() - fAnchor.x()) / fZoom, (r.top() - fAnchor.y()) / fZoom, (r.right() - fAnchor.x()) / fZoom, (r.bottom() - fAnchor.y()) / fZoom);
  };
  auto wash = [&](const SkRect& r, float rad, bool pressed) { c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(withAlpha(glass, pressed ? 0.12f : 0.06f))); };
  auto pane = [&](const SkRect& r, float rad, float rim) {  // the quiet glass box
    c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fill(withAlpha(glass, 0.045f)));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad - 0.5f, rad - 0.5f), stroke(withAlpha(glass, rim), 1));
  };

  // ---- the tabs on their ruler
  if (!gone(SkRect::MakeLTRB(tl - 50, tabsTop - 10, tr + 110, tabsTop + 50))) {
    // the chip glides from tab to tab and takes each one's width
    const float chip = std::clamp(fChip.at(x.now), 0.f, gn - 1.f);
    const int c0 = std::min(gn - 1, (int)chip), c1 = std::min(gn - 1, c0 + 1);
    const float cf = chip - c0, chipL = tabL(c0) + (tabL(c1) - tabL(c0)) * cf, chipW = tabWide(c0) + (tabWide(c1) - tabWide(c0)) * cf;
    pane(SkRect::MakeXYWH(chipL, tabsTop + 1, chipW, 26), 6, 0.2f);
    int holds = -1;  // the group of the preset that plays
    for (int i = 0; i < gn && plays >= 0; ++i) for (int at : fG[(size_t)i].at) if (at == plays) holds = i;
    for (int i = 0; i < gn; ++i) {
      const bool cur = i == fGi, over = hot(Tab, i);
      const float tw = tabWide(i), cx = tabL(i) + tw / 2, cy = tabsTop + 14;
      if (over && !cur) wash(SkRect::MakeXYWH(tabL(i) + 1, tabsTop + 2, tw - 2, 24), 5, down(Tab, i));
      const std::string count = std::to_string(fG[(size_t)i].at.size());
      const bool counted = tw >= 60;
      const float cw = counted ? para(x.text, count, 10.5f, 400, 40).wide + 5 : 0, room = std::max(12.f, tw - 14 - cw - (i == holds ? 12 : 0));
      const Para& name = para(x.text, fG[(size_t)i].name, 12.5f, cur ? 600 : 400, room);
      const float x0 = cx - (name.wide + cw) / 2 + (i == holds ? 6 : 0);
      text(fG[(size_t)i].name, x0 + name.wide / 2, cy, room, 12.5f, cur ? 600 : 400, cur || over ? t.ink : t.lab, 1, 1, 0, false);
      if (counted) text(count, x0 + name.wide + 5 + (cw - 5) / 2, cy + 0.5f, 40, 10.5f, 400, t.mut, 1, 1, 0, false);
      if (i == holds) c->drawCircle(x0 - 9, cy, 3, fill(t.accent));
    }
    if (fLook.ticks) {
      const float y = tabsTop + kTabH + 2;
      c->drawRect(SkRect::MakeLTRB(tl, y, tr, y + 1), fill(withAlpha(t.mut, 0.5f)));
      for (int i = 0; i <= gn; ++i) c->drawRect(SkRect::MakeXYWH(fTabX[(size_t)i] - (i == gn ? 1 : 0), y, 1, i == fGi || i == fGi + 1 ? 9 : 5), fill(withAlpha(t.mut, 0.7f)));
      const float mx = chipL + chipW / 2;
      SkPathBuilder tri;
      tri.moveTo(mx - 5, y + 10).lineTo(mx, y + 3).lineTo(mx + 5, y + 10).close();
      c->drawPath(tri.detach(), fill(t.accent));
    }
    // the X, and the gear to the settings of the picker
    const SkRect kx = own(rect(Close));
    if (hot(Close)) wash(kx.makeInset(1, 1), 5, down(Close));
    const SkPaint cross = stroke(hot(Close) ? t.ink : t.lab, 1.4f);
    c->drawLine(kx.centerX() - 4, kx.centerY() - 4, kx.centerX() + 4, kx.centerY() + 4, cross);
    c->drawLine(kx.centerX() + 4, kx.centerY() - 4, kx.centerX() - 4, kx.centerY() + 4, cross);
    if (pickerSettings) {
      const SkRect kg = own(rect(Gear));
      if (hot(Gear)) wash(kg.makeInset(1, 1), 5, down(Gear));
      const SkPaint pen = stroke(hot(Gear) ? t.ink : t.mut, 1.3f);
      c->drawCircle(kg.centerX(), kg.centerY(), 2.6f, pen);
      for (int i = 0; i < 8; ++i) {
        const float a = i * 0.7854f, cs = std::cos(a), sn = std::sin(a);
        c->drawLine(kg.centerX() + cs * 4.6f, kg.centerY() + sn * 4.6f, kg.centerX() + cs * 6.2f, kg.centerY() + sn * 6.2f, pen);
      }
    }
  }

  // ---- the other groups, thrown sideways by a step and landing
  const float mx = fStepX.at(x.now) * kStepX, my = fStepY.at(x.now) * kStepY;
  const int sideUp = std::min(fColRows, fUp), sideDown = std::min(fColRows, fDown);
  c->save();
  c->translate(mx, 0);
  for (int k = -cl; k <= cr; ++k) {
    if (!k) continue;
    const Pillar& h = fH[(size_t)std::abs(k)];
    const float cx = sign(k) * h.x;
    if (gone(SkRect::MakeLTRB(cx - kRowW * h.s / 2 - 8 + mx, -fReachUp - 8, cx + kRowW * h.s / 2 + 8 + mx, fReachDown + 8))) continue;
    const int gi = around(fGi + k, gn);
    const auto& o = fG[(size_t)gi];
    const int m = (int)o.at.size();
    const bool over = hovered() && (fHot == Hit{Group, k} || (fHot.part == Row && fHot.col == k));
    const float lift = over ? 1.35f : 1.f;
    if (hot(Group, k)) wash(ownRect(cx, 0, kRowW * h.s, kCardH * h.s), 6 * h.s, down(Group, k));
    text(caps(o.name) + "  \xC2\xB7  " + std::to_string(m), cx, -11 * h.s, kRowW - 8, 10.5f, 600, label, h.o * lift, h.s, h.soft, false);
    text(o.names[0], cx, 7 * h.s, kRowW - 8, 14, 600, t.ink, h.o * lift, h.s, h.soft, o.at[0] == plays);
    int a, b;
    span(m, sideUp, sideDown, a, b);
    for (int r = -a; r <= b; ++r) {
      if (!r) continue;
      const int d = std::abs(r), i = around(r, m);
      const Slot& v = fV[(size_t)d];
      const bool on = hot(Row, r, k);
      if (on) wash(ownRect(cx, sign(r) * v.y * h.s, kRowW * v.s * h.s, kRowH * v.s * h.s), 4 * h.s, down(Row, r, k));
      text(o.names[(size_t)i], cx, sign(r) * v.y * h.s, kRowW - 8, 14, 400, t.ink, on ? 1.f : strength(d, r < 0 ? sideUp : sideDown) * h.o * lift, v.s * h.s,
           on ? 0.f : v.soft + h.soft, o.at[(size_t)i] == plays);
    }
  }
  c->restore();

  // ---- the drum: the presets of this group, and its ladder of marks
  const SkRect card = ownRect(0, 0, kCardW, kCardH);
  int a, b;
  span(n, fUp, fDown, a, b);
  if (!gone(SkRect::MakeLTRB(-kTickAt - 20 + std::min(0.f, mx), -fReachUp - 30, kTickAt + 20 + std::max(0.f, mx), fReachDown + 30))) {
    c->save();
    c->clipRect(card.makeInset(1, 1), SkClipOp::kDifference, true);  // nothing slides through the picked one
    c->translate(mx, my);
    for (int r = -a; r <= b; ++r) {
      if (!r) continue;
      const int d = std::abs(r), i = around(fPi + r, n);
      const Slot& v = fV[(size_t)d];
      const bool on = hot(Row, r);
      const float cy = sign(r) * v.y;
      if (on) wash(ownRect(0, cy, 260 * v.s, kRowH * v.s), 4, down(Row, r));
      text(g.names[(size_t)i], 0, cy, kRowW + 40, 14.5f, 400, t.ink, on ? 1.f : strength(d, r < 0 ? fUp : fDown), v.s, on ? 0.f : v.soft, g.at[(size_t)i] == plays);
    }
    c->restore();
    if (fLook.ticks) {
      c->save();
      c->translate(0, my);
      for (int r = -a; r <= b; ++r) {
        const int d = std::abs(r), i = around(fPi + r, n);
        const Slot& v = fV[(size_t)d];
        const float w = (i % 4 ? 7 : 15) * (r ? v.s : 1), y = sign(r) * v.y - 0.5f;
        const SkPaint p = fill(withAlpha(t.mut, r ? strength(d, r < 0 ? fUp : fDown) : 1.f));
        c->drawRect(SkRect::MakeXYWH(-kTickAt - w, y, w, 1), p);
        c->drawRect(SkRect::MakeXYWH(kTickAt, y, w, 1), p);
      }
      c->restore();
    }
  }

  // ---- the picked preset in its quiet box; a step makes it wink
  if (!gone(card.makeOutset(4, 4))) {
    const bool stepping = fStepY.running(x.now) || fStepX.running(x.now);
    const float ph = fStepY.running(x.now) ? fStepY.phase(x.now) : fStepX.phase(x.now);
    const float wink = stepping ? (1 - ph) * (1 - ph) : 0, bump = stepping ? std::sin(3.14159f * std::min(1.f, ph * 1.6f)) * (1 - ph) : 0;
    c->drawRRect(SkRRect::MakeRectXY(card, 8, 8), fill(withAlpha(night, 0.8f)));  // dark glass: the preset name under it stays out of the words
    pane(card, 8, 0.2f + 0.22f * wink + (hot(Row) ? 0.1f : 0.f));
    c->drawLine(card.left() + 8, card.top() + 1.5f, card.right() - 8, card.top() + 1.5f, stroke(withAlpha(glass, 0.08f), 1));
    if (down(Row)) wash(card, 8, true);
    const float sc = 1 + 0.035f * bump;
    text(caps(g.name) + "  \xC2\xB7  " + std::to_string(fPi + 1) + " / " + std::to_string(n), 0, -12, kCardW - 24, 10.5f, 600, label, 1, 1, 0, false);
    text(g.names[(size_t)fPi], 0, 8, kCardW - 28, 16.5f, 600, t.ink, 1, sc, 0, g.at[(size_t)fPi] == plays);
  }

  // ---- the foot: the user's own presets
  const SkRect f = own(rect(Save));
  if (!gone(f.makeOutset(40, 6))) {
    const std::string save = "Save as my preset\xE2\x80\xA6";
    const float sw = para(x.text, save, 12.5f, 400, f.width() - 12).wide + 28;
    c->drawRRect(SkRRect::MakeRectXY(ownRect(f.centerX(), f.centerY(), sw, 24), 12, 12), fill(withAlpha(night, 0.6f)));  // it may stand over the Map
    if (hot(Save)) wash(ownRect(f.centerX(), f.centerY(), sw, 24), 12, down(Save));
    text(save, f.centerX(), f.centerY(), f.width() - 12, 12.5f, 400, hot(Save) ? t.ink : t.lab, 1, 1, 0, false);
    if (fOwn) {
      const SkRect m = own(rect(More));
      if (hot(More)) wash(m, 6, down(More));
      for (int d = -1; d <= 1; ++d) c->drawCircle(m.centerX() + d * 5, m.centerY(), 1.4f, fill(hot(More) ? t.ink : t.lab));
    }
  }
  c->restore();
  if (fading) c->restore();
}

}  // namespace fn::dev
