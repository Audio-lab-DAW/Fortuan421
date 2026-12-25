// Fortuan Native: the Bend band. See auto_bend.h.
#include "arrange/auto_bend.h"

#include <algorithm>
#include <cmath>

#include "arrange/auto_editor.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
struct KindName { const char *name, *tip; };
const KindName kKinds[AutoBend::Kinds] = {
    {"Hill", "Round: strongest at the dot, nothing at its ends"},
    {"Spike", "Pointed: almost only at the dot"},
    {"Everything before it", "From the start of the range up to the dot"},
    {"Everything after it", "From the dot to the end of the range"},
    {"Bigger or smaller moves", "Up: the line swings more there. Down: it calms down"}};
}  // namespace

BendBand::BendBand(AutoEditor* e) : fE(e) {
  height(kH);
  alignSelf(3);
  shrink(0);
  clips = true;
  tip = "Bend the line above: click here to make a dot, then pull it up or down";
}
std::vector<AutoBend>& BendBand::all() const { return fE->bends; }
float BendBand::xOf(double u) const { return fE->laneX(fE->r0 + (fE->r1 - fE->r0) * u); }
double BendBand::uOf(float x) const { return (fE->laneBeat(x) - fE->r0) / std::max(1e-6, fE->r1 - fE->r0); }
SkPoint BendBand::spot(size_t i) const { return {xOf(all()[i].at), yOf(all()[i].amt)}; }

std::string BendBand::hintAt(SkPoint p) const {
  int side = 0;
  const int i = hit(p, &side);
  if (i >= 0 && side) return "Bend \xC2\xB7 Drag: how wide it reaches";
  if (i >= 0) return "Bend \xC2\xB7 Drag: move it, up or down bends the line \xC2\xB7 Wheel: wider or narrower \xC2\xB7 Right-click: its kind \xC2\xB7 Double-click: gone";
  return "Bend \xC2\xB7 Click: a dot that pulls the line above up or down there";
}
Cursor BendBand::cursorAt(SkPoint p, uint32_t) const {
  int side = 0;
  const int i = hit(p, &side);
  if (fHeld) return fSide ? Cursor::SizeH : Cursor::Move;
  if (i >= 0) return side ? Cursor::SizeH : Cursor::Move;
  const double u = uOf(p.x());
  return u >= 0 && u <= 1 ? Cursor::Cross : Cursor::None;
}

int BendBand::hit(SkPoint p, int* side) const {
  const auto& B = all();
  *side = 0;
  int best = -1;
  float d = 10;
  for (size_t i = 0; i < B.size(); ++i) {
    const SkPoint s = spot(i);
    if (const float k = std::hypot(p.x() - s.x(), p.y() - s.y()); k < d) { d = k; best = (int)i; }
  }
  if (best >= 0 || fPick < 0 || fPick >= (int)B.size()) return best;
  const AutoBend& b = B[(size_t)fPick];
  const double w = b.kind == AutoBend::Start || b.kind == AutoBend::End ? b.width / 2 : b.width;
  for (int s : {-1, 1}) if (std::fabs(p.x() - xOf(b.at + s * w)) < 6 && std::fabs(p.y() - yOf(0)) < 10) { *side = s; return fPick; }
  return -1;
}

void BendBand::take(int i) {
  if (i < 0 || i >= (int)all().size()) return;
  all().erase(all().begin() + i);
  fPick = -1;
  fHeld = false;
  fE->bendMoved(true);
  invalidate();
}
void BendBand::moved(bool done) {
  invalidate();
  fE->bendMoved(done);
}

bool BendBand::pointer(const PointerEvent& e, SkPoint p) {
  auto& B = all();
  if (e.kind == PointerEvent::Down) {
    int side = 0;
    int i = hit(p, &side);
    if (e.button == 1) {
      const SkRect w = winRect();
      if (i >= 0 && !side) { fPick = i; invalidate(); menu(i, {w.left() + p.x(), w.top() + p.y()}); }
      return true;
    }
    if (e.button != 0) return false;
    if (i >= 0 && e.clicks >= 2) { take(i); return true; }
    if (i < 0) {
      const double u = uOf(p.x());
      if (u < 0 || u > 1 || B.size() >= kMost) { fPick = -1; invalidate(); return true; }
      AutoBend b;
      b.at = std::clamp(u, 0.02, 0.98);
      b.amt = amtOf(p.y());
      // a new dot leaves the ones there are alone: as wide as the room to its neighbours, at most a third of the range
      b.width = 0.33;
      for (const AutoBend& o : B) b.width = std::min(b.width, std::max(0.06, std::fabs(o.at - b.at)));
      if (std::fabs(b.amt) < 0.12) b.amt = 0;
      B.push_back(b);
      i = (int)B.size() - 1;
      side = 0;
      fPick = i;
      fHeld = true;
      fSide = 0;
      moved(false);
      return true;
    }
    fPick = i;
    fSide = side;
    fHeld = true;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fHeld) {
    if (fPick < 0 || fPick >= (int)B.size()) { fHeld = false; return true; }
    AutoBend& b = B[(size_t)fPick];
    const double u = uOf(p.x());
    if (fSide) b.width = std::clamp(std::fabs(u - b.at) * (b.kind == AutoBend::Start || b.kind == AutoBend::End ? 2 : 1), 0.02, 1.0);
    else {
      b.at = std::clamp(u, 0.02, 0.98);
      const double a = amtOf(p.y());
      b.amt = std::fabs(a) < 0.06 && !(e.mods & kShift) ? 0 : a;  // the middle holds a little
    }
    moved(false);
    return true;
  }
  if (e.kind == PointerEvent::Up && fHeld) {
    fHeld = false;
    invalidate();
    fE->settle();
    return true;
  }
  return false;
}

bool BendBand::scroll(const ScrollEvent& e, SkPoint p) {
  int side = 0;
  const int i = hit(p, &side);
  if (i < 0 || e.dy == 0) return false;
  fPick = i;
  AutoBend& b = all()[(size_t)i];
  b.width = std::clamp(b.width * std::exp(std::clamp((double)e.dy, -60.0, 60.0) * 0.006), 0.02, 1.0);
  moved(false);
  return true;
}

bool BendBand::key(const KeyEvent& e) {
  if (fPick < 0 || fPick >= (int)all().size() || (e.mods & (kPrimary | kAlt))) return false;
  AutoBend& b = all()[(size_t)fPick];
  const double d = e.mods & kShift ? 0.01 : 0.05;
  if (e.key == Key::Delete || e.key == Key::Backspace) { take(fPick); return true; }
  if (e.key == Key::Up) b.amt = std::min(1.0, b.amt + d);
  else if (e.key == Key::Down) b.amt = std::max(-1.0, b.amt - d);
  else if (e.key == Key::Left) b.at = std::max(0.02, b.at - d / 2);
  else if (e.key == Key::Right) b.at = std::min(0.98, b.at + d / 2);
  else return false;
  moved(true);
  return true;
}

void BendBand::menu(int dot, SkPoint at) {
  if (!window() || dot < 0 || dot >= (int)all().size()) return;
  std::vector<MenuItem> m;
  for (int k = 0; k < AutoBend::Kinds; ++k) {
    MenuItem i;
    i.label = kKinds[k].name;
    i.tip = kKinds[k].tip;
    i.check = true;
    i.checked = all()[(size_t)dot].kind == k;
    i.icon = [k](SkCanvas* c, SkPoint o, SkColor ink) {  // what it does to a level line
      AutoBend b;
      b.kind = k;
      b.width = k == AutoBend::Start || k == AutoBend::End ? 0.4 : 0.5;
      SkPaint q = lineP(ink, 1.3f);
      q.setAntiAlias(true);
      for (int s : {1, -1}) {
        SkPath p;
        for (int j = 0; j <= 16; ++j) {
          const double u = j / 16.0, w = autoBendWeight(b, u);
          const float X = o.x() - 7 + 14 * (float)u, Y = k == AutoBend::Swing ? o.y() - s * (1.f + 4 * (float)w) : o.y() + 4 - 8 * (float)w;
          if (j) p.lineTo(X, Y); else p.moveTo(X, Y);
        }
        c->drawPath(p, q);
        if (k != AutoBend::Swing) break;
      }
    };
    i.run = [this, dot, k] { if (View::alive(this) && dot < (int)all().size()) { all()[(size_t)dot].kind = k; moved(true); } };
    m.push_back(std::move(i));
  }
  m.push_back({"-"});
  MenuItem x;
  x.label = "Remove";
  x.danger = true;
  x.run = [this, dot] { if (View::alive(this)) take(dot); };
  m.push_back(std::move(x));
  if (all().size() > 1) {
    MenuItem a;
    a.label = "Remove all bends";
    a.danger = true;
    a.run = [this] { if (View::alive(this)) { all().clear(); fPick = -1; moved(true); } };
    m.push_back(std::move(a));
  }
  openMenu(*window(), std::move(m), at);
}

void BendBand::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect r = bounds();
  const auto& B = all();
  if (fPick >= (int)B.size()) fPick = -1;
  const float x0 = std::max(r.left(), xOf(0)), x1 = std::min(r.right(), xOf(1)), mid = yOf(0);
  c->drawRect(r, fillP(winBody(th.panel2)));
  if (x1 <= x0) return;
  c->drawRect(SkRect::MakeLTRB(x0, 0, x1, r.bottom()), fillP(wellBody(th.chrome)));
  c->drawLine(x0, std::floor(mid) + 0.5f, x1, std::floor(mid) + 0.5f, lineP(th.line));
  const bool on = fE->bent();
  const SkColor col = th.accent;
  if (B.empty()) {
    const char* s = "Bend: click here, then pull the dot up or down";
    const float w = textW(x, s, 10.5f);
    if (x1 - x0 > w + 60) textAt(c, x, s, (x0 + x1 - w) / 2, mid - 6, 10.5f, hovered() ? th.lab : th.mut);
    return;
  }
  const int n = std::clamp((int)((x1 - x0) / 2), 2, 1200);
  auto curve = [&](auto&& f) {
    SkPath p;
    for (int i = 0; i <= n; ++i) {
      const float X = x0 + (x1 - x0) * (float)i / (float)n;
      const float Y = yOf(std::clamp(f(std::clamp(uOf(X), 0.0, 1.0)), -1.0, 1.0));
      if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
    }
    return p;
  };
  auto fill = [&](SkPath p, float a) { p.lineTo(x1, mid); p.lineTo(x0, mid); p.close(); c->drawPath(p, fillP(withAlpha(col, a))); };
  if (fPick >= 0) fill(curve([&, b = B[(size_t)fPick]](double u) { return b.amt * autoBendWeight(b, u); }), 0.20f);  // what the picked one does
  bool pull = false;
  for (const AutoBend& b : B) {
    if (b.kind != AutoBend::Swing) { pull |= b.amt != 0; continue; }
    for (int s : {1, -1}) {  // it opens or closes the line's moves: drawn as both sides of it
      SkPaint q = lineP(withAlpha(col, 0.55f), 1);
      q.setAntiAlias(true);
      c->drawPath(curve([&](double u) { return s * b.amt * autoBendWeight(b, u); }), q);
    }
  }
  if (pull || !on) {
    const SkPath sum = curve([&](double u) { double v = 0; for (const AutoBend& b : B) if (b.kind != AutoBend::Swing) v += b.amt * autoBendWeight(b, u); return v; });
    if (pull) fill(sum, 0.10f);
    SkPaint q = lineP(pull ? col : th.mut, 1.6f);
    q.setAntiAlias(true);
    c->drawPath(sum, q);
  }
  for (size_t i = 0; i < B.size(); ++i) {
    const SkPoint s = spot(i);
    const bool pick = (int)i == fPick;
    if (pick) {
      const double w = B[i].kind == AutoBend::Start || B[i].kind == AutoBend::End ? B[i].width / 2 : B[i].width;
      for (int k : {-1, 1}) c->drawRect(SkRect::MakeXYWH(xOf(B[i].at + k * w) - 1, mid - 5, 2, 10), fillP(th.lab));
    }
    c->drawCircle(s, pick ? 6.f : 5.f, fillP(B[i].amt != 0 ? col : th.mut));
    SkPaint ring = lineP(pick ? th.ink : wellBody(th.chrome), 1.5f);
    ring.setAntiAlias(true);
    c->drawCircle(s, pick ? 6.f : 5.f, ring);
  }
}

}  // namespace fn::ui
