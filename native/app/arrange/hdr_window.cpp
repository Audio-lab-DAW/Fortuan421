#include "arrange/track_look.h"
#include "arrange/hdr_window.h"
#include "core/ui/materials.h"
#include "core/safe_text.h"

#include <optional>
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/ui/win_tab.h"
#include "include/core/SkRRect.h"

namespace fn::ui {
namespace {
constexpr float kW = 356, kPad = 14, kTitle = 34, kCell = 22, kGap = 3, kTrayRows = 3;
constexpr SkColor kPageBlue = 0xff4cc9f0, kRed = 0xffff5a5f;
constexpr SkColor kChosen = 0xff3b6fd8;  // colour: the layout in use; litColor makes it the accent in the flat look
struct Preset { HdrWindow::Act a; const char *key, *label; };
constexpr Preset kPresets[] = {{HdrWindow::Custom, "custom", "Custom"}, {HdrWindow::Minimal, "min", "Minimal"}, {HdrWindow::Standard, "std", "Standard"}, {HdrWindow::Mixing, "mix", "Mixing"}, {HdrWindow::Everything, "all", "Everything"}};
constexpr const char* kPanName[] = {"Slider", "Half dial", "Round dial"};
struct Vol { int w; const char* name; };
constexpr Vol kVol[] = {{2, "Small"}, {4, "Normal"}, {6, "Large"}};
int presetOf(const HdrLayout& L) {  // index into kPresets, 0 = nobody's: the user's own
  for (int i = 1; i < 5; ++i) if (L.same(HdrLayout::preset(kPresets[i].key))) return i;
  return 0;
}
}  // namespace

// ---------------------------------------------------------------------------------------------------- the layouts

HdrLayout ArrangeScreen::hdrEdited(bool compact) const {
  if (hdrPerTrack && fSong && selTrack >= 0 && selTrack < (int)fSong->tracks.size() && fSong->tracks[selTrack].hczd.isObj())
    return hdr.full(fSong->tracks[selTrack].hczd, compact);
  return hdr.shared(compact);
}

void ArrangeScreen::hdrChange(const HdrLayout& L, bool compact) {
  if (hdrPerTrack) {  // only what this track moved away from the shared layout, in the song
    if (!fSong || selTrack < 0 || selTrack >= (int)fSong->tracks.size()) return;
    const fm::Value d = L.diff(hdr.shared(compact)), now = fSong->tracks[selTrack].hczd;
    if (fSong->editTracks({selTrack}, "Track controls of one track", [&](fm::Value& t) {
          fm::ObjBuilder b;
          const fm::Value other = now.get(compact ? "norm" : "cmp");
          if (!d.isNull()) b.set(fm::key(compact ? "cmp" : "norm"), d);
          if (other.isObj()) b.set(fm::key(compact ? "norm" : "cmp"), other);
          if (!d.isNull() || other.isObj()) t = fm::objWith(t, fm::key("hczd"), b.build());
          else if (now.isObj()) t = fm::objWithout(t, fm::key("hczd"));
        }))
      edited(false);
    return;
  }
  (compact ? hdr.compact : hdr.norm) = L;
  if (compact) hdr.hasCompact = true;
  if (!presetOf(L)) {
    (compact ? hdr.customCompact : hdr.custom) = L;
    (compact ? hdr.hasCustomCompact : hdr.hasCustom) = true;
  }
  loadHdr({});
  if (onHdrLayout) onHdrLayout();
}

void ArrangeScreen::hdrCopyToCompact() {
  hdr.compact = hdr.norm;
  hdr.hasCompact = true;
  loadHdr({});
  if (onHdrLayout) onHdrLayout();
}

void ArrangeScreen::hdrOwnClear() {
  if (!fSong || selTrack < 0 || selTrack >= (int)fSong->tracks.size() || !fSong->tracks[selTrack].hczd.isObj()) return;
  if (fSong->editTracks({selTrack}, "Track controls as on all tracks", [](fm::Value& t) { t = fm::objWithout(t, fm::key("hczd")); })) edited(false);
}

// every track's layout as it came, small tracks included; the last own layout stays under Custom
void ArrangeScreen::hdrReset() {
  hdr.hasCompact = false;
  const bool own = std::exchange(hdrPerTrack, false);
  hdrChange(HdrLayout::preset("std"), false);
  hdrPerTrack = own;
}

// the saved layouts; Null = the ones here changed: the tracks follow
void ArrangeScreen::loadHdr(const frame::Json& j) {
  if (!j.isNull()) hdr.load(j);
  hdr.changed();
  hdrShow[HdrPicture] = hdr.norm.on[HpIcon];
  hdrShow[HdrVolume] = hdr.norm.on[HpVol];
  hdrShow[HdrPan] = hdr.norm.on[HpPan];
  hdrShow[HdrButtons] = hdr.norm.on[HpEdit] || hdr.norm.on[HpRead] || hdr.norm.on[HpWrite] || hdr.norm.on[HpLanes];
  updateRows();
  viewChanged();
  if (View* w = hdrWindow()) w->invalidate();
}

void ArrangeScreen::toggleHdrWindow() {
  if (!window()) return;
  if (View* w = hdrWindow()) { window()->closeLayer(w); fHdrWin = nullptr; }
  else {
    const SkRect h = fHeaders->winRect();
    const bool right = h.centerX() > window()->size().width() / 2;  // the headers on the right side: the window left of them
    auto v = std::make_unique<HdrWindow>(this);
    fHdrWin = window()->openLayer(std::move(v), {right ? std::max(4.f, h.left() - kW - 10) : h.right() + 10, h.top() + 8}, false, false);
    window()->focus(fHdrWin);
  }
}

// ---------------------------------------------------------------------------------------------------- the window

HdrWindow::HdrWindow(ArrangeScreen* s) : fS(s) {
  width(kW).height(full());
  addWinTab(this, nullptr, "Track controls", [this] { run(Close); }, [this] {
    MenuItem per{"Per track", [this] { run(Per); }}, reset{"Reset to default", [this] { run(Reset); }};
    per.check = true;
    per.checked = fS->hdrPerTrack;
    return std::vector<MenuItem>{per, reset};
  });
}

float HdrWindow::yTabs() const { return kTitle + (fS->hdrPerTrack ? 28 : 4); }
SkRect HdrWindow::box() const { return SkRect::MakeXYWH(kPad, yTabs() + 24, kW - 2 * kPad, HdrLayout::kRows * (kCell + kGap) - kGap + 20); }
SkRect HdrWindow::trayRect() const {
  const float y = box().bottom() + 34 + 20;
  return SkRect::MakeXYWH(kPad, y, kW - 2 * kPad, kTrayRows * (kCell + kGap) - kGap + 12);
}
float HdrWindow::full() const { return trayRect().bottom() + 34 + 30 + 40; }
void HdrWindow::sync() { height(full()); relayout(); invalidate(); }

bool HdrWindow::usable() const {
  const song::Song* S = fS->song();
  return !fS->hdrPerTrack || (S && fS->selTrack >= 0 && fS->selTrack < (int)S->tracks.size());
}

HdrGrid HdrWindow::grid() const {
  const HdrLayout L = fS->hdrEdited(fCompact);
  HdrGrid g;
  SkRect in = box().makeInset(1, 1);
  g.side = L.on[HpStrip] ? L.side : 0;
  g.strip = SkRect::MakeEmpty();
  if (g.side == 'L') { g.strip = SkRect::MakeLTRB(in.left(), in.top(), in.left() + 18, in.bottom()); in.fLeft += 18; }
  if (g.side == 'R') { g.strip = SkRect::MakeLTRB(in.right() - 18, in.top(), in.right(), in.bottom()); in.fRight -= 18; }
  if (g.side == 'T') g.strip = SkRect::MakeLTRB(in.left(), in.top(), in.right(), in.top() + 6);
  if (g.side == 'B') g.strip = SkRect::MakeLTRB(in.left(), in.bottom() - 6, in.right(), in.bottom());
  g.gx = g.gy = kGap;
  g.rh = kCell;
  g.rows = HdrLayout::kRows;
  g.small = false;
  g.x0 = in.left() + 6;
  g.cw = (in.width() - 12 - (HdrLayout::kCols - 1) * kGap) / HdrLayout::kCols;
  g.y0 = in.centerY() - (g.rows * (g.rh + g.gy) - g.gy) / 2;
  return g;
}
SkRect HdrWindow::square(int x, int y) const { return grid().cell(x, y, 1, 1); }

std::vector<std::pair<int, SkRect>> HdrWindow::tray() const {
  const HdrLayout L = fS->hdrEdited(fCompact);
  const HdrGrid g = grid();
  const SkRect T = trayRect();
  const float x0 = T.left() + 6, y0 = T.top() + 6;
  const int cols = std::max(1, (int)((T.width() - 12 + g.gx) / (g.cw + g.gx)));
  std::vector<char> used(cols * 8, 0);
  std::vector<std::pair<int, SkRect>> v;
  for (int k : L.trayParts()) {
    const int w = std::min(cols, k == HpStrip ? 1 : L.w(k)), h = k == HpStrip ? 2 : std::min(2, L.h(k));
    bool done = false;
    for (int y = 0; y + h <= 8 && !done; ++y)
      for (int x = 0; x + w <= cols && !done; ++x) {
        bool ok = true;
        for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) ok &= !used[(y + j) * cols + x + i];
        if (!ok) continue;
        for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) used[(y + j) * cols + x + i] = 1;
        v.push_back({k, SkRect::MakeXYWH(x0 + x * (g.cw + g.gx), y0 + y * (g.rh + g.gy), w * g.cw + (w - 1) * g.gx, h * g.rh + (h - 1) * g.gy)});
        done = true;
      }
  }
  return v;
}

SkRect HdrWindow::partRect(int part) const {
  const HdrLayout L = fS->hdrEdited(fCompact);
  if (L.on[part]) return grid().rect(L, part);
  for (auto& [k, r] : tray()) if (k == part) return r;
  return SkRect::MakeEmpty();
}
SkRect HdrWindow::removeRect(int part) const {
  const SkRect r = partRect(part);
  if (r.isEmpty() || !fS->hdrEdited(fCompact).on[part]) return SkRect::MakeEmpty();
  return SkRect::MakeXYWH(std::min(r.right() - 8, box().right() - 14), std::max(r.top() - 5, box().top() + 1), 13, 13);
}
SkRect HdrWindow::cornerRect(int part) const {
  int a, w1, b, d;
  HdrLayout::limits(part, a, w1, b, d);
  const SkRect r = partRect(part);
  if (!w1 || r.isEmpty() || !fS->hdrEdited(fCompact).on[part]) return SkRect::MakeEmpty();
  return SkRect::MakeXYWH(r.right() - 7, r.bottom() - 7, 10, 10);
}

int HdrWindow::partAt(SkPoint p) const {
  const HdrLayout L = fS->hdrEdited(fCompact);
  for (int k = HpCount - 1; k >= 0; --k) if (L.on[k] && partRect(k).contains(p.x(), p.y())) return k;
  for (auto& [k, r] : tray()) if (r.contains(p.x(), p.y())) return k;
  return -1;
}

std::vector<HdrWindow::Btn> HdrWindow::buttons() const {
  std::vector<Btn> v;
  const HdrLayout L = fS->hdrEdited(fCompact);
  v.push_back({Per, SkRect::MakeXYWH(kPad + 92, 6, 88, 22), "Per track", fS->hdrPerTrack});
  const song::Song* S = fS->song();
  if (fS->hdrPerTrack && usable() && S && S->tracks[fS->selTrack].hczd.isObj()) v.push_back({SameAsAll, SkRect::MakeXYWH(kW - kPad - 122, kTitle + 2, 122, 20), "Same as all tracks"});
  const float t = yTabs();
  v.push_back({Normal, SkRect::MakeXYWH(kPad, t, 74, 24), "Normal", !fCompact});
  v.push_back({Compact, SkRect::MakeXYWH(kPad + 74, t, 78, 24), "Compact", fCompact});
  if (fCompact && !fS->hdrPerTrack) v.push_back({Copy, SkRect::MakeXYWH(kW - kPad - 130, t, 130, 20), "Copy from Normal\u2026"});
  const float o = box().bottom() + 6;
  std::string vol = std::to_string(L.w(HpVol)) + " squares";
  for (auto& q : kVol) if (q.w == L.w(HpVol)) vol = q.name;
  v.push_back({PanStyle, SkRect::MakeXYWH(kPad, o, 160, 22), std::string("Pan: ") + kPanName[L.pan]});
  v.push_back({VolSize, SkRect::MakeXYWH(kW - kPad - 160, o, 160, 22), "Volume: " + vol});
  const float y = trayRect().bottom() + 28, w = (kW - 2 * kPad - 4 * 4) / 5;
  const int now = presetOf(L);
  for (int i = 0; i < 5; ++i) v.push_back({kPresets[i].a, SkRect::MakeXYWH(kPad + i * (w + 4), y, w, 22), kPresets[i].label, i == now});
  v.push_back({Reset, SkRect::MakeXYWH(kPad, y + 32, 120, 24), "Reset to default"});
  return v;
}
SkRect HdrWindow::button(Act a) const {
  for (auto& b : buttons()) if (b.a == a) return b.r;
  return SkRect::MakeEmpty();
}

void HdrWindow::apply(const HdrLayout& L) { fS->hdrChange(L, fCompact); invalidate(); }

void HdrWindow::run(Act a) {
  const HdrLayout L = fS->hdrEdited(fCompact);
  auto openAt = [&](std::vector<MenuItem> m) {
    const SkRect w = winRect(), r = button(a);
    openMenu(*window(), std::move(m), {w.left() + r.left(), w.top() + r.bottom() + 2});
  };
  auto choice = [&](const std::string& label, bool on, std::function<void(HdrLayout&)> f) {
    MenuItem m;
    m.label = label;
    m.check = true;
    m.checked = on;
    m.run = [this, f, s = fS] {
      if (s->hdrWindow() != this) return;
      HdrLayout n = s->hdrEdited(fCompact);
      f(n);
      apply(n);
    };
    return m;
  };
  switch (a) {
    case Close: fS->toggleHdrWindow(); return;  // this view is closed now
    case Per: fS->hdrPerTrack = !fS->hdrPerTrack; sync(); break;
    case SameAsAll: fS->hdrOwnClear(); break;
    case Normal: case Compact: fCompact = a == Compact; fKeys = -1; invalidate(); break;
    case Copy:
      openDialog(*window(), "Copy Normal to Compact?", "Compact gets the same layout as Normal: the same buttons in the same places and sizes. The Compact layout you have now is replaced. You can still change Compact afterwards.",
                 {"Cancel", "Copy layout"}, [s = fS](int b) {
                   if (b != 1) return;
                   s->hdrCopyToCompact();
                   if (s->window()) s->window()->notify("Compact now has the Normal layout", 1);
                 });
      break;
    case PanStyle: {
      std::vector<MenuItem> m;
      for (int i = 0; i < 3; ++i) m.push_back(choice(kPanName[i], L.pan == i, [i](HdrLayout& n) { n.setPan(i); }));
      openAt(std::move(m));
      break;
    }
    case VolSize: {
      std::vector<MenuItem> m;
      for (auto& q : kVol) m.push_back(choice(q.name, L.w(HpVol) == q.w, [this, w = q.w](HdrLayout& n) {
        if (!n.on[HpVol]) n.show(HpVol, true);
        HdrLayout t = n;  // at its place, else where there is room for it
        if (n.on[HpVol] && (!t.resize(HpVol, w, 1) || t.w(HpVol) != w)) {
          bool done = false;
          for (int y = 0; y < HdrLayout::kRows && !done; ++y)
            for (int x = 0; x + w <= HdrLayout::kCols && !done; ++x) {
              t = n;
              t.on[HpVol] = false;
              t.size[HpVol] = {w, 1};
              done = t.place(HpVol, {x, y});
            }
          if (!done) { window()->notify("There is no room for a volume slider of that size", 0); return; }
        }
        n = t;
      }));
      openAt(std::move(m));
      break;
    }
    case Custom:
      if (fCompact ? fS->hdr.hasCustomCompact : fS->hdr.hasCustom) apply(fCompact ? fS->hdr.customCompact : fS->hdr.custom);
      else window()->notify("Move a part first: your own layout is kept here", 0);
      break;
    case Minimal: case Standard: case Mixing: case Everything:
      for (auto& q : kPresets) if (q.a == a) apply(HdrLayout::preset(q.key));
      break;
    case Reset:
      if (fS->hdrPerTrack) fS->hdrOwnClear(); else apply(HdrLayout::preset("std"));
      break;
  }
}

HdrLayout::Cell HdrWindow::cellAt(SkPoint p) const {  // the square under the top left of what is dragged
  const HdrGrid g = grid();
  return {(int)std::lround((p.x() - fGrab.x() - g.x0) / (g.cw + g.gx)), (int)std::lround((p.y() - fGrab.y() - g.y0) / (g.rh + g.gy))};
}

void HdrWindow::drop(SkPoint p) {
  HdrLayout L = fS->hdrEdited(fCompact);
  if (box().makeOutset(6, 6).contains(p.x(), p.y())) {
    if (L.place(fPart, cellAt(p))) apply(L);
    else window()->notify("There is no room for it there", 0);
    return;
  }
  const bool inTray = trayRect().contains(p.x(), p.y());
  if (fFromTray && !inTray) return;
  std::vector<int> t = L.trayParts();  // its place in the tray is where it was dropped
  t.erase(std::remove(t.begin(), t.end(), fPart), t.end());
  size_t at = t.size();
  if (inTray)
    for (auto& [k, r] : tray()) {
      if (k == fPart || !(p.y() < r.top() || (p.y() <= r.bottom() && p.x() < r.centerX()))) continue;
      at = std::find(t.begin(), t.end(), k) - t.begin();
      break;
    }
  t.insert(t.begin() + at, fPart);
  L.on[fPart] = false;
  L.tray = t;
  apply(L);
}

bool HdrWindow::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Leave) { if (fHover >= 0) { fHover = -1; invalidate(); } return true; }
  if (e.kind == PointerEvent::Down) {
    if (e.button != 0) return true;
    focus();
    for (auto& b : buttons()) if (b.r.contains(p.x(), p.y())) { run(b.a); return true; }
    fP0 = fP = p;
    fD = D::Window;
    fPart = -1;
    const SkRect w = winRect();
    fAt0 = {w.left(), w.top()};
    if (!usable()) return true;
    if (fHover >= 0 && removeRect(fHover).contains(p.x(), p.y())) {
      HdrLayout L = fS->hdrEdited(fCompact);
      L.show(fHover, false);
      fHover = -1;
      fD = D::None;
      apply(L);
      return true;
    }
    for (int k = 0; k < HpCount; ++k)
      if (cornerRect(k).contains(p.x(), p.y())) { fD = D::Corner; fPart = k; fL0 = fS->hdrEdited(fCompact); return true; }
    if ((fPart = partAt(p)) >= 0) {
      const SkRect r = partRect(fPart);
      fD = D::Press;
      fFromTray = !fS->hdrEdited(fCompact).on[fPart];
      fGrab = fPart == HpStrip ? SkPoint{square(0, 0).width() / 2, square(0, 0).height() / 2} : SkPoint{p.x() - r.left(), p.y() - r.top()};
      fKeys = fFromTray ? -1 : fPart;
      invalidate();
    } else if (box().contains(p.x(), p.y()) || trayRect().contains(p.x(), p.y())) fD = D::None;
    return true;
  }
  if (e.kind == PointerEvent::Move && fD == D::None) {
    int h = usable() ? partAt(p) : -1;
    if (fHover >= 0 && removeRect(fHover).contains(p.x(), p.y())) h = fHover;  // the x hangs over the edge of its part
    if (h != fHover) { fHover = h; invalidate(); }
    return true;
  }
  if (e.kind != PointerEvent::Move && e.kind != PointerEvent::Up) return true;
  const bool up = e.kind == PointerEvent::Up;
  fP = p;
  switch (fD) {
    case D::Window: {
      const SkRect w = winRect();
      const SkPoint q{w.left() + p.x() - fP0.x(), w.top() + p.y() - fP0.y()};
      if (std::hypot(q.x() - fAt0.x(), q.y() - fAt0.y()) > 2) window()->placeLayer(this, {q.x(), std::max(0.f, q.y())});
      break;
    }
    case D::Corner: {
      const HdrGrid g = grid();
      HdrLayout L = fL0;
      const auto q = L.pos[fPart];
      const int w = (int)std::lround((p.x() - g.x0 + g.gx) / (g.cw + g.gx)) - q.x, h = (int)std::lround((p.y() - g.y0 + g.gy) / (g.rh + g.gy)) - q.y;
      if (L.resize(fPart, w, h) && !L.same(fS->hdrEdited(fCompact))) apply(L);
      break;
    }
    case D::Press:
      if (up) {  // a click: a part in the tray goes on the track
        if (fFromTray) {
          HdrLayout L = fS->hdrEdited(fCompact);
          L.show(fPart, true);
          if (L.on[fPart]) { fKeys = fPart; apply(L); } else window()->notify("The track is full. Take something off first.", 0);
        }
        break;
      }
      if (std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 4) return true;
      fD = D::Part;
      [[fallthrough]];
    case D::Part:
      if (up) { drop(p); break; }
      if (box().makeOutset(6, 6).contains(p.x(), p.y())) { HdrLayout L = fS->hdrEdited(fCompact); fOk = L.place(fPart, cellAt(p)); }
      else fOk = true;
      invalidate();
      break;
    default: break;
  }
  if (up) { fD = D::None; fHover = -1; invalidate(); }
  return true;
}

bool HdrWindow::key(const KeyEvent& e) {
  if (!e.down) return false;
  if (e.key == Key::Escape) {
    if (fD == D::Corner) apply(fL0);
    if (fD != D::None) { fD = D::None; invalidate(); return true; }
    run(Close);
    return true;
  }
  HdrLayout L = fS->hdrEdited(fCompact);
  if (fKeys < 0 || !L.on[fKeys] || !usable()) return false;
  if (e.key == Key::Delete || e.key == Key::Backspace) { L.show(fKeys, false); fKeys = -1; apply(L); return true; }
  const int dx = e.key == Key::Left ? -1 : e.key == Key::Right ? 1 : 0, dy = e.key == Key::Up ? -1 : e.key == Key::Down ? 1 : 0;
  if (!dx && !dy) return false;
  if (fKeys == HpStrip) { L.side = dx < 0 ? 'L' : dx > 0 ? 'R' : dy < 0 ? 'T' : 'B'; apply(L); return true; }
  const auto q = L.pos[fKeys];
  if (L.place(fKeys, {q.x + dx, q.y + dy})) apply(L);
  return true;
}

void HdrWindow::paint(SkCanvas* c, const Ctx& page) {
  const Ctx& x = page;
  const Theme& th = x.th;
  const SkRect b = bounds();
  const SkColor blue = th.flat ? th.accent : kPageBlue;
  const float wc = winCorner(10);
  c->drawRRect(SkRRect::MakeRectXY(b, wc, wc), fillP(winBody(pageC(0xff17191d))));
  SkPaint rim = lineP(winEdge(pageC(0xff3a3e46)));
  rim.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), wc, wc), rim);
  Lit lit(this, c, x);
  for (auto& q : buttons()) if (q.on && q.a != Normal && q.a != Compact && q.a != Per) lit.lamp(q.r, kChosen);  // the layout in use
  lit.ready();
  const song::Song* S = fS->song();
  const int ti = fS->selTrack;
  const bool have = S && ti >= 0 && ti < (int)S->tracks.size();
  if (fS->hdrPerTrack) {
    std::string n = have ? S->tracks[ti].name : "Select a track";
    if (n.size() > 22) n = utf8::cut(n, 20) + "...";
    textAt(c, x, n + (!have ? "" : S->tracks[ti].hczd.isObj() ? " \u00b7 own moves" : " \u00b7 as all tracks"), kPad, kTitle + 16, 11.5f, accentInk(pageC(0xff8fe3ff)), false, true);
  }
  const HdrLayout L = fS->hdrEdited(fCompact);
  const HdrGrid g = grid();
  const SkRect bx = box(), tr = trayRect();

  // the track and its squares
  c->drawRect(bx, fillP(wellBody(pageC(0xff0e0f13))));
  c->drawRect(bx.makeInset(0.5f, 0.5f), lineP(pageC(0xff33363d)));
  auto squareAt = [&](SkRect r) {
    SkPaint sp = lineP(0x14ffffff);
    sp.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(3), ctlCorner(3)), sp);
  };
  for (int y = 0; y < HdrLayout::kRows; ++y) for (int q = 0; q < HdrLayout::kCols; ++q) squareAt(g.cell(q, y, 1, 1));
  const bool dragging = fD == D::Part;
  const Theme& own = have ? trackTheme(page.th, S->tracks[(size_t)ti].color, false) : page.th;
  auto part = [&](int k, SkRect r, float alpha) {
    std::optional<ScreenColours> white;
    if (own.onTrack && page.th.light) white.emplace();
    HdrState s = fS->hdrState(ti, k);
    s.na = s.gone = false;  // the window shows every part as it is on a track that has it
    if (!have) s.name = "Track";
    else if (k == HpIcon) dressIcon(s, S->tracks[(size_t)ti], own);
    const bool layer = alpha < 1;
    if (layer) c->saveLayerAlphaf(nullptr, alpha);
    s.right = L.side == 'R';
    const Ctx x{own, page.text, page.now};  // as in the track's header
    const Theme& th = own;
    if (k == HpStrip) c->drawRRect(SkRRect::MakeRectXY(r, markCorner(2), markCorner(2)), fillP(x.th.onTrack ? x.th.strip : s.color));
    else if (hdrBare(x.th, k, s.on)) c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(4), ctlCorner(4)), fillP(x.th.strip));  // a sign without a box still shows here what can be taken hold of
    if (k == HpStrip && r.width() > 10 && r.height() > 20 && have) drawHdrPart(c, x, k, r, s, L.pan, false);
    if (k != HpStrip) {
      if (k == HpTitle || (k == HpPan && L.pan)) c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(4), ctlCorner(4)), fillP(th.flat ? th.strip : pageC(0xff1f2229)));
      drawHdrPart(c, x, k, r, s, L.pan, false);
    }
    if (k == HpLevel) {  // two still bars
      const SkRect m = r.makeInset(std::max(2.f, (r.width() - 14) / 2), 2);
      const float w = (m.width() - 1) / 2;
      for (int ch = 0; ch < 2; ++ch) c->drawRect(SkRect::MakeLTRB(m.left() + ch * (w + 1), m.bottom() - m.height() * (ch ? 0.52f : 0.64f), m.left() + ch * (w + 1) + w, m.bottom()), fillP(th.onTrack ? th.accent : pageC(0xff2fd06a)));
    }
    if (layer) c->restore();
  };
  if (!usable()) c->saveLayerAlphaf(nullptr, 0.35f);
  for (int k = 0; k < HpCount; ++k) if (L.on[k]) part(k, g.rect(L, k), dragging && k == fPart ? 0.3f : 1);
  auto frameOf = [&](SkRect r, SkColor col, float w) { SkPaint p = lineP(col, w); p.setAntiAlias(true); c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(4), ctlCorner(4)), p); };
  if (fKeys >= 0 && L.on[fKeys] && focused() && !dragging) frameOf(partRect(fKeys), 0xb0ffffff, 1);
  if (!dragging)
    for (int k = 0; k < HpCount; ++k) {
      const SkRect q = cornerRect(k);
      if (q.isEmpty()) continue;
      SkPaint cp = lineP(blue, 2);
      cp.setAntiAlias(true);
      const SkRect r = partRect(k);
      c->drawLine(r.right() - 6, r.bottom() - 1, r.right() - 0.5f, r.bottom() - 1, cp);
      c->drawLine(r.right() - 1, r.bottom() - 6, r.right() - 1, r.bottom() - 0.5f, cp);
    }

  // the tray
  const bool toTray = dragging && !fFromTray && !bx.makeOutset(6, 6).contains(fP.x(), fP.y());
  textAt(c, x, "Not shown: drag onto the track, or click", kPad, tr.top() - 6, 11, th.lab);
  c->drawRRect(SkRRect::MakeRectXY(tr, cardCorner(8), cardCorner(8)), fillP(toTray ? SkColor(0x24e5484d) : th.flat ? th.well : SkColor(0x48000000)));
  const auto T = tray();
  if (T.empty()) textAt(c, x, "Every control is on the track.", tr.left() + 10, tr.top() + 20, 11, th.lab);
  c->save();
  c->clipRect(tr);
  for (auto& [k, r] : T) part(k, k == HpStrip ? SkRect::MakeXYWH(r.centerX() - 3, r.top() + 2, 6, r.height() - 4) : r, dragging && k == fPart ? 0.3f : 1);
  c->restore();
  if (!usable()) c->restore();

  // what the pointer is on
  const int about = dragging ? fPart : fHover;
  if (about >= 0) {
    std::string t = std::string(hdrLabel(about)) + ": " + hdrHint(about);
    const float size = 10.5f, room = kW - 2 * kPad;
    if (textW(x, t, size) > room) { while (!t.empty() && textW(x, t + "...", size) > room) utf8::pop(t); t += "..."; }
    textAt(c, x, t, kPad, tr.bottom() + 17, size, pageC(0xffc9ced8));
  }

  for (auto& q : buttons()) {
    const bool tab = q.a == Normal || q.a == Compact;
    if (q.a == Per && th.flat) {  // a tick box and its name
      const SkRect k = SkRect::MakeXYWH(q.r.left(), q.r.centerY() - Toggle::kSide / 2, Toggle::kSide, Toggle::kSide);
      drawTick(c, th, k, q.on ? 1.f : 0.f, false);
      textAt(c, x, q.label, k.right() + 8, q.r.centerY() + 4, 11.5f, th.ink, false, true);
      continue;
    }
    if (q.a == Per) {  // a switch and its name
      const SkRect k = SkRect::MakeXYWH(q.r.left(), q.r.centerY() - 7, 26, 14);
      c->drawRRect(SkRRect::MakeRectXY(k, cardCorner(7), cardCorner(7)), fillP(q.on ? pageC(0xff1f6f8b) : pageC(0xff2b2d36)));
      c->drawCircle(q.on ? k.right() - 7 : k.left() + 7, k.centerY(), 5, fillP(q.on ? pageC(0xffffffff) : pageC(0xff9aa0ad)));
      textAt(c, x, q.label, k.right() + 6, q.r.centerY() + 4, 11.5f, pageC(0xffd9dce6), false, true);
      continue;
    }
    if (tab) {
      c->drawRect(q.r, fillP(q.on ? pageC(0xff0e0f13) : pageC(0xff1d1f24)));
      if (q.on) c->drawRect(SkRect::MakeXYWH(q.r.left(), q.r.top(), q.r.width(), 2), fillP(blue));
    } else lit.button(q.r, {.on = q.on, .onColor = kChosen, .radius = 5});
    const bool menu = q.a == PanStyle || q.a == VolSize;
    const float size = 11;
    textAt(c, x, q.label, menu ? q.r.left() + 9 : q.r.centerX() - textW(x, q.label, size) / 2, q.r.centerY() + 4, size, q.on ? pageC(0xffffffff) : pageC(0xffd0d4dc), false, q.on);
    if (menu) {
      SkPaint l = lineP(pageC(0xffaeb4c0), 1.3f);
      l.setAntiAlias(true);
      const float cx = q.r.right() - 12, cy = q.r.centerY();
      c->drawLine(cx - 3.5f, cy - 1.5f, cx, cy + 2, l);
      c->drawLine(cx, cy + 2, cx + 3.5f, cy - 1.5f, l);
    }
  }

  if (!dragging && fHover >= 0 && L.on[fHover]) {  // the red x of the part under the pointer
    frameOf(partRect(fHover), 0x80ffffff, 1);
    const SkRect r = removeRect(fHover);
    c->drawOval(r, fillP(pageC(0xffe5484d)));
    SkPaint l = lineP(pageC(0xffffffff), 1.5f);
    l.setAntiAlias(true);
    c->drawLine(r.centerX() - 2.5f, r.centerY() - 2.5f, r.centerX() + 2.5f, r.centerY() + 2.5f, l);
    c->drawLine(r.centerX() + 2.5f, r.centerY() - 2.5f, r.centerX() - 2.5f, r.centerY() + 2.5f, l);
  }
  if (dragging) {
    if (bx.makeOutset(6, 6).contains(fP.x(), fP.y())) {  // where it lands
      if (fPart == HpStrip) {
        HdrLayout n = L;
        n.place(HpStrip, cellAt(fP));
        const SkRect in = bx.makeInset(1, 1);
        const SkRect r = n.side == 'L' ? SkRect::MakeXYWH(in.left(), in.top(), 18, in.height()) : n.side == 'R' ? SkRect::MakeXYWH(in.right() - 18, in.top(), 18, in.height())
                       : n.side == 'T' ? SkRect::MakeXYWH(in.left(), in.top(), in.width(), 6) : SkRect::MakeXYWH(in.left(), in.bottom() - 6, in.width(), 6);
        c->drawRect(r, fillP(withAlpha(blue, 0.5f)));
      } else {
        auto q = cellAt(fP);
        q = {std::clamp(q.x, 0, HdrLayout::kCols - L.w(fPart)), std::clamp(q.y, 0, HdrLayout::kRows - L.h(fPart))};
        const SkRect r = g.cell(q.x, q.y, L.w(fPart), L.h(fPart));
        c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(4), ctlCorner(4)), fillP(withAlpha(fOk ? blue : kRed, 0.28f)));
        frameOf(r, fOk ? blue : kRed, 1.5f);
      }
    }
    const SkRect at = fPart == HpStrip ? SkRect::MakeXYWH(fP.x() - 3, fP.y() - 14, 6, 28)
                                       : SkRect::MakeXYWH(fP.x() - fGrab.x(), fP.y() - fGrab.y(), L.w(fPart) * (g.cw + g.gx) - g.gx, L.h(fPart) * (g.rh + g.gy) - g.gy);
    part(fPart, at, 0.85f);
    frameOf(at, fOk ? blue : kRed, 1.5f);
  }
}

}  // namespace fn::ui
