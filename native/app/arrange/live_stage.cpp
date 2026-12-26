// See live_stage.h. Everything stands still but the line of the playing part, which is an overlay. The countdown is painted
// again only when it says something else; the dials when a part takes over or a hand moves them.
#include "arrange/live_stage.h"
#include "core/ui/materials.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "arrange/loop_hand.h"
#include "core/ui/win_tab.h"
#include "include/core/SkRRect.h"

namespace fn::ui {
namespace {

constexpr float kCell = 78, kPadW = 160, kHands = 138, kHead = 104;
constexpr float kRowH = 62, kRowsMax = 434;  // the mapping window: a knob, and seven of them before it scrolls

MenuItem entry(std::string label, std::function<void()> run, std::string sub = {}) {
  MenuItem m;
  m.label = std::move(label);
  m.run = std::move(run);
  m.sub = std::move(sub);
  return m;
}
MenuItem choice(std::string label, bool on, std::function<void()> run, std::string sub = {}) {
  MenuItem m = entry(std::move(label), std::move(run), std::move(sub));
  m.check = true;
  m.checked = on;
  return m;
}
SkPoint inWindow(const View* v, SkPoint p) { return {v->winRect().left() + p.x() * v->winScale(), v->winRect().top() + p.y() * v->winScale()}; }
SkPoint under(const View* v) { return {v->winRect().left(), v->winRect().bottom() + 2}; }
std::string percent(float v) { return std::to_string((int)std::lround(v * 100)) + " %"; }
void face(SkCanvas* c, const SkRect& q, SkColor f) { const float r = ctlCorner(5); c->drawRRect(SkRRect::MakeRectXY(q, r, r), fillP(f)); }
void rim(SkCanvas* c, const SkRect& q, SkPaint p, float w) { const float r = ctlCorner(5); p.setAntiAlias(true); c->drawRRect(SkRRect::MakeRectXY(q.makeInset(w / 2, w / 2), r, r), p); }
double barLen(const song::Song* S, double beat) { return std::max(0.25, S->sigs.pos(beat + 1e-6).len); }
double beatLen(const song::Song* S, double beat) { const auto p = S->sigs.pos(beat + 1e-6); return p.sig ? 4.0 / p.sig->d : 1.0; }

}  // namespace

// ============================================================================================ now, next, how long

StageHead::StageHead(ArrangeScreen* s) : fS(s) { height(kHead); clips = true; }

SkRect StageHead::line() const { return SkRect::MakeXYWH(0, kHead - 8, bounds().width(), 4); }

std::string StageHead::next() const {
  const song::Song* S = fS->song();
  const song::LivePlay& L = fS->livePlay();
  if (!S || !L.on() || L.left() < 0) return {};
  const int i = S->partById(L.following());
  return i < 0 ? "Stop" : S->sections[(size_t)i].name;  // a part's rule says stop
}

std::string StageHead::count(std::string* unit) const {
  const song::Song* S = fS->song();
  const song::LivePlay& L = fS->livePlay();
  if (!S || !L.on() || !fS->playing()) return {};
  const double left = L.left(), beat = L.now().beat;
  if (left < 0) return {};
  const double bar = barLen(S, beat), one = beatLen(S, beat);
  const bool bars = left > bar + 1e-6;
  const int n = std::max(1, (int)std::ceil(left / (bars ? bar : one) - 1e-6));
  if (unit) *unit = bars ? n == 1 ? "bar" : "bars" : n == 1 ? "beat" : "beats";
  return std::to_string(n);
}

void StageHead::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  const Theme& th = x.th;
  song::Song* S = fS->song();
  if (!S) return;
  const song::LivePlay& L = fS->livePlay();
  const float w = bounds().width(), half = std::floor(w * 0.5f);
  std::string unit;
  const std::string n = count(&unit), to = next();
  const int i = L.on() ? S->partById(L.part()) : -1;
  // the part that plays
  const std::string name = !L.on() ? "Live is off" : i < 0 ? "Between two parts" : S->sections[(size_t)i].name;
  if (i >= 0) c->drawRect(SkRect::MakeXYWH(0, 4, 5, 74), fillP(S->sections[(size_t)i].color));
  const float left = i >= 0 ? 16.f : 0.f;
  textAt(c, x, !L.on() ? "A click on a part starts it" : fS->playing() ? "Playing" : "Ready", left, 18, 13, th.lab);
  textAt(c, x, cutTo(x, name, 40, half - left - 12), left, 58, 40, L.on() ? th.ink : th.mut, false, true);
  if (!fBar.empty()) textAt(c, x, fBar, left, 78, 14, th.lab);
  // the one that comes
  if (to.empty()) {
    if (L.on()) textAt(c, x, "Nothing waits", half, 18, 13, th.mut);
  } else {
    const float nw = n.empty() ? 0 : textW(x, n, 78) + 4;
    textAt(c, x, L.waiting().empty() ? "Then" : "Next", half, 18, 13, th.accent);
    textAt(c, x, cutTo(x, to, 40, w - half - nw - 14), half, 58, 40, th.ink, false, true);
    if (!n.empty()) {
      textAt(c, x, n, w - nw, 68, 78, th.accent, false, true);
      textAt(c, x, "in " + n + " " + unit, half, 78, 14, th.lab);
    }
  }
  c->drawRect(line(), fillP(th.strip));
}

void StageHead::paintOverlay(SkCanvas* c, const Ctx&) {
  const song::LivePlay& L = fS->livePlay();
  const double a = L.partStart(), z = L.partEnd();
  if (!L.on() || z <= a) return;
  const SkRect q = line();
  const float to = LinePos::snap(this, q.left() + float(std::clamp((fS->beatNow() - a) / (z - a), 0.0, 1.0)) * q.width());
  c->drawRect(SkRect::MakeLTRB(q.left(), q.top(), to, q.bottom()), fillP(loopCol()));
}

void StageHead::beatTo(double beat) {
  const song::Song* S = fS->song();
  if (!S) return;
  const song::LivePlay& L = fS->livePlay();
  const double a = L.partStart(), z = L.partEnd();
  std::string bar;
  if (L.on() && z > a) {
    const double one = barLen(S, a);
    const int n = std::max(1, (int)std::ceil((z - a) / one - 1e-6));
    bar = "Bar " + std::to_string(std::clamp((int)std::floor((beat - a) / one + 1e-6) + 1, 1, n)) + " of " + std::to_string(n);
    if (const int i = S->partById(L.part()); i >= 0 && S->sections[(size_t)i].times > 1) bar += ", round " + std::to_string(std::max(1, L.now().pass)) + " of " + std::to_string(S->sections[(size_t)i].times);
    if (fLine.moved(this, std::clamp((beat - a) / (z - a), 0.0, 1.0) * bounds().width(), 0, bounds().width())) overlayMoved();
  }
  const std::string n = count();
  if (bar == fBar && n == fCount) return;
  fBar = bar;
  fCount = n;
  invalidate();
}

// ============================================================================================ the parts

int StageParts::count() const { return fS->song() ? (int)fS->song()->sections.size() : 0; }

// as large as they get: the number of rows that gives the largest buttons
void StageParts::grid(int n, int& cols, int& rows) const {
  const float W = std::max(1.f, bounds().width()), H = std::max(1.f, bounds().height());
  float best = -1;
  cols = rows = 1;
  for (int r = 1; r <= n; ++r) {
    const int k = (n + r - 1) / r;
    const float w = (W + 6) / (float)k - 6, h = (H + 6) / (float)r - 6, s = std::min(w, h * 2.8f);
    if (s > best) { best = s; cols = k; rows = r; }
  }
}
SkRect StageParts::rect(int n) const {
  int cols, rows;
  grid(count() + 1, cols, rows);
  const float w = (bounds().width() + 6) / (float)cols - 6, h = std::min(130.f, (bounds().height() + 6) / (float)rows - 6);
  return SkRect::MakeXYWH(std::round((float)(n % cols) * (w + 6)), std::round((float)(n / cols) * (h + 6)), std::floor(w), std::floor(h));
}
int StageParts::at(SkPoint p) const {
  for (int n = 0; n <= count(); ++n) if (rect(n).contains(p.x(), p.y())) return n;
  return -1;
}

void StageParts::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  song::Song* S = fS->song();
  if (!S) return;
  const song::LivePlay& L = fS->livePlay();
  const std::vector<int> order = S->partOrder();
  for (int n = 0; n < (int)order.size(); ++n) {
    const song::Section& s = S->sections[(size_t)order[(size_t)n]];
    const SkRect q = rect(n);
    const bool now = L.on() && L.part() == s.id, wait = L.on() && L.waiting() == s.id;
    SkColor f = mix(s.color, th.strip, now ? 0.42f : 0.16f);
    if (fHot == n) f = shade(f, th.light ? -0.05f : 0.08f);
    face(c, q, f);
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(q, ctlCorner(5), ctlCorner(5)), true);
    c->drawRect(SkRect::MakeXYWH(q.left(), q.top(), 5, q.height()), fillP(s.color));
    const float big = std::clamp(q.height() * 0.32f, 15.f, 30.f), room = q.width() - 24;
    const bool two = q.height() >= 44;
    const float base = std::round(q.centerY() + (two ? big * 0.1f : big * 0.35f));
    const std::string key = n < 9 ? std::to_string(n + 1) : "";
    const float kw = key.empty() ? 0 : textW(x, key, 13) + 8;
    if (!key.empty()) textAt(c, x, key, q.right() - 2 - kw, q.top() + 18, 13, th.lab);
    textAt(c, x, cutTo(x, s.name, big, room - (q.height() < 70 ? kw : 0)), q.left() + 15, base, big, th.ink, false, now || wait);
    if (two) textAt(c, x, cutTo(x, partSays(fS, s), 13, room), q.left() + 15, base + 20, 13, wait ? th.accent : now ? th.ink : th.lab);
    c->restore();
    if (now) rim(c, q, lineP(loopCol(), 3), 3);
    else if (wait) rim(c, q, partDashes(th.accent, 3), 3);
    else if (s.side) rim(c, q, partDashes(withAlpha(th.ink, 0.45f), 1), 1);
  }
  const SkRect q = rect(count());
  face(c, q, fHot == count() ? shade(th.strip, th.light ? -0.05f : 0.08f) : th.strip);
  const float cx = std::round(q.centerX()), cy = std::round(q.centerY());
  c->drawRect(SkRect::MakeXYWH(cx - 9, cy - 1, 18, 2), fillP(th.ink));
  c->drawRect(SkRect::MakeXYWH(cx - 1, cy - 9, 2, 18), fillP(th.ink));
}

bool StageParts::pointer(const PointerEvent& e, SkPoint p) {
  const int n = at(p);
  if (e.kind == PointerEvent::Move) {
    if (n != fHot) { fHot = n; invalidate(); }
    return false;
  }
  if (e.kind != PointerEvent::Down || n < 0) return n >= 0;
  if (n == count()) { fS->newPartMenu(inWindow(this, {rect(n).left(), rect(n).bottom() + 2})); return true; }
  const int i = fS->song()->partOrder()[(size_t)n];
  if (e.button == 1) fS->partMenu(i, inWindow(this, p));
  else if (e.button == 0 && e.clicks <= 1) fS->playPart(i);  // the second press of a double-click would take the first one back
  return true;
}
void StageParts::hoverChanged() { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
std::string StageParts::hintAt(SkPoint p) const {
  const int n = at(p);
  if (n < 0) return {};
  if (n == count()) return "A new part beside the song";
  const std::string key = n < 9 ? " (key " + std::to_string(n + 1) + ")" : "";
  return "Click: play this part" + key + " · Right-click: how often it plays, name, colour, length";
}

// ============================================================================================ hold

std::vector<int> StageHolds::tracks() const {
  std::vector<int> r;
  if (const song::Song* S = fS->song())
    for (int t = 0; t < (int)S->tracks.size(); ++t) if (const song::Track& k = S->tracks[(size_t)t]; !k.bus || k.group) r.push_back(t);
  return r;
}
int StageHolds::rows(int n, float w) { return n ? std::clamp((int)std::ceil((float)n * 104 / std::max(1.f, w - kWord)), 1, 3) : 0; }
SkRect StageHolds::rect(int n) const {
  const int all = (int)tracks().size(), r = rows(all, bounds().width());
  if (!r) return SkRect::MakeEmpty();
  const int cols = (all + r - 1) / r;
  const float w = std::min(150.f, (bounds().width() - kWord + kGap) / (float)cols - kGap);
  return SkRect::MakeXYWH(kWord + std::round((float)(n % cols) * (w + kGap)), (float)(n / cols) * (kRow + kGap), std::floor(w), kRow);
}
int StageHolds::at(SkPoint p) const {
  for (int n = 0; n < (int)tracks().size(); ++n) if (rect(n).contains(p.x(), p.y())) return n;
  return -1;
}
void StageHolds::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const song::Song* S = fS->song();
  const song::LivePlay& L = fS->livePlay();
  const std::vector<int> T = tracks();
  Lit lit(this, c, x);
  for (int n = 0; n < (int)T.size(); ++n) if (L.held(S->tracks[(size_t)T[(size_t)n]].id)) lit.lamp(rect(n), th.accentFill);
  lit.ready();
  if (!S) return;
  if (!T.empty()) textAt(c, x, "Hold", 0, 20.5f, 13, L.on() ? th.lab : th.mut);
  for (int n = 0; n < (int)T.size(); ++n) {
    const song::Track& t = S->tracks[(size_t)T[(size_t)n]];
    const SkRect q = rect(n);
    const bool on = L.held(t.id);
    SkColor f = on ? litColor(th, th.accentFill) : th.strip;
    if (fHot == n && L.on()) f = shade(f, th.light ? -0.05f : 0.08f);
    face(c, q, f);
    lit.edge(q, ctlCorner(5), on);
    const SkColor ink = on ? inkOn(f) : L.on() ? th.ink : th.mut;
    const int i = on ? S->partById(L.heldPart(t.id)) : -1;
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(q, ctlCorner(5), ctlCorner(5)), true);
    c->drawRect(SkRect::MakeXYWH(q.left(), q.top(), 3, q.height()), fillP(window()->theme().trackCol(t.color)));
    textAt(c, x, cutTo(x, t.name, 13, q.width() - 16), q.left() + 9, q.top() + (i >= 0 ? 14.f : 20.5f), 13, ink);
    if (i >= 0) textAt(c, x, cutTo(x, "held in " + S->sections[(size_t)i].name, 10, q.width() - 16), q.left() + 9, q.top() + 26, 10, ink);
    c->restore();
  }
}
bool StageHolds::pointer(const PointerEvent& e, SkPoint p) {
  const int n = at(p);
  if (e.kind == PointerEvent::Move) {
    if (n != fHot) { fHot = n; invalidate(); }
    return false;
  }
  if (e.kind != PointerEvent::Down || n < 0) return n >= 0;
  const std::string id = fS->song()->tracks[(size_t)tracks()[(size_t)n]].id;
  if (e.button == 0) fS->livePlay().hold(id, !fS->livePlay().held(id));
  else if (e.button == 1) fS->liveMenu(inWindow(this, p));
  return true;
}
void StageHolds::hoverChanged() { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }
std::string StageHolds::hintAt(SkPoint p) const {
  return at(p) < 0 ? std::string() : fS->livePlay().on() ? "Click: this track stays in its part while the others change, or lets go" : "Hold works while Live is on";
}

// ============================================================================================ the pad and the Fill key

void StagePad::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  const int p = fW->part();
  face(c, b, th.display);
  rim(c, b, lineP(th.line, 1), 1);
  const song::PartMacro X = fS->partHand(p, song::kPadX), Y = fS->partHand(p, song::kPadY);
  const bool on = p >= 0 && (!X.to.empty() || !Y.to.empty());
  const SkRect in = b.makeInset(10, 10);
  const float px = in.left() + (float)(p < 0 ? 0.5 : X.v) * in.width(), py = in.bottom() - (float)(p < 0 ? 0.5 : Y.v) * in.height();
  c->drawRect(SkRect::MakeXYWH(std::round(px) - 0.5f, b.top() + 1, 1, b.height() - 2), fillP(withAlpha(th.ink, on ? 0.28f : 0.12f)));
  c->drawRect(SkRect::MakeXYWH(b.left() + 1, std::round(py) - 0.5f, b.width() - 2, 1), fillP(withAlpha(th.ink, on ? 0.28f : 0.12f)));
  c->drawCircle(px, py, fHeld ? 9.f : 7.f, fillP(on ? th.accent : th.mut));
}
bool StagePad::pointer(const PointerEvent& e, SkPoint q) {
  if (e.button == 1 && e.kind == PointerEvent::Down) return true;
  if (e.button != 0) return false;
  const SkRect in = bounds().makeInset(10, 10);
  const double vx = std::clamp((q.x() - in.left()) / in.width(), 0.f, 1.f), vy = std::clamp((in.bottom() - q.y()) / in.height(), 0.f, 1.f);
  if (e.kind == PointerEvent::Down) {
    fOnly = -1;
    fFrom = q;
    if (fW->part() < 0) return true;
    fHeld = true;
    fW->take(fW->part());
    fS->holdPartHand(fW->part(), song::kPadX, true);
    fS->holdPartHand(fW->part(), song::kPadY, true);
  }
  if (!fHeld) return e.kind != PointerEvent::Move;
  if (e.kind == PointerEvent::Move || e.kind == PointerEvent::Down) {
    if (!(e.mods & kPrimary)) fOnly = -1;
    else if (fOnly < 0 && std::hypot(q.x() - fFrom.x(), q.y() - fFrom.y()) > 3) fOnly = std::fabs(q.x() - fFrom.x()) >= std::fabs(q.y() - fFrom.y()) ? 0 : 1;
    if (!(e.mods & kPrimary) || fOnly == 0) fS->turnPartHand(fW->part(), song::kPadX, vx);
    if (!(e.mods & kPrimary) || fOnly == 1) fS->turnPartHand(fW->part(), song::kPadY, vy);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    fHeld = false;
    fS->holdPartHand(fW->part(), song::kPadX, false);
    fS->holdPartHand(fW->part(), song::kPadY, false);
    fW->take(-1);
    return true;
  }
  return false;
}
void StagePad::knobSpots(std::vector<KnobSpot>& out) const {  // MIDI learn: its left edge is up and down, the rest left to right
  const SkRect b = bounds();
  out.push_back({"lm:x", SkRect::MakeLTRB(30, b.top(), b.right(), b.bottom())});
  out.push_back({"lm:y", SkRect::MakeLTRB(0, 0, 28, b.bottom())});
}

void StageFill::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const SkRect b = bounds();
  const bool on = fS->fillOn(), can = fS->livePlay().on() && fS->song() && !fS->song()->liveFill().empty();
  SkColor f = on ? litColor(th, th.accentFill) : th.strip;
  if (hovered() && can && !on) f = shade(f, th.light ? -0.05f : 0.08f);
  Lit lit(this, c, x);
  if (on) lit.lamp(b, th.accentFill);
  lit.ready();
  face(c, b, f);
  lit.edge(b, ctlCorner(5), on);
  const SkColor ink = on ? inkOn(f) : can ? th.ink : th.mut;
  textAt(c, x, "Fill", std::round(b.centerX() - textW(x, "Fill", 24) / 2), b.centerY() + 4, 24, ink, false, true);
  const std::string say = on ? "until you let go" : "hold, or key 0";
  textAt(c, x, say, std::round(b.centerX() - textW(x, say, 11) / 2), b.centerY() + 22, 11, on ? ink : th.lab);
}
bool StageFill::pointer(const PointerEvent& e, SkPoint) {
  if (e.button != 0) return e.kind == PointerEvent::Down;
  if (e.kind == PointerEvent::Down) {
    if (fS->song() && fS->song()->liveFill().empty()) { if (window()) window()->notify("Put knobs on the Fill first: press Map under it, then click them"); }
    else if (!fS->livePlay().on()) { if (window()) window()->notify("The Fill works while Live is on"); }
    else fS->setFill(true);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up) { fS->setFill(false); invalidate(); return true; }
  return false;
}

// ============================================================================================ the window

float LiveStage::sW = 940, LiveStage::sH = 600;

LiveStage::LiveStage(ArrangeScreen* s) : Box(Box::Panel, 6, true), fS(s), fW(sW), fH(sH) {
  width(fW).height(fH).padding(12).gap(8);
  View* top = add<View>();
  top->row().alignItems(1).height(WinTab::kH);
  addWinTab(this, top, "Stage", [this] { close(); }, [this] { return fS->liveItems(); });
  fHead = add<StageHead>(s);
  fParts = add<StageParts>(s);
  fParts->grow();
  fParts->minWidth(10);
  fHolds = add<StageHolds>(s);
  View* bar = add<View>();
  bar->row().alignItems(1).gap(6).height(24);
  bar->add<Label>("Macros of", 2, Label::Lab)->oneLine();
  fPart = bar->add<Button>("", [this] { partItems(under(fPart)); })->drop();
  fPart->tip = "Whose macros these are. They follow the part that plays, or stay on one so you can prepare it";
  bar->add<View>()->grow();
  fMix = bar->add<Button>("", [this] { if (window() && part() >= 0) openMenu(*window(), fS->partMixItems(part()), under(fMix)); })->drop();
  fMix->tip = "Levels, pans, sends, Mutes and knobs this part holds. They come back whenever it plays in Live, and the song keeps its own";
  fGlide = bar->add<Button>("", [this] { glideItems(under(fGlide)); })->drop();
  fGlide->tip = "When this part takes over, its values are there at once or glide in over this time";
  View* low = add<View>();
  low->row().gap(8).height(kHands);
  View* dials = low->add<View>();
  dials->row().justify(3).grow().alignItems(3);
  auto mapBtn = [this](View* to, int m, const char* what) {
    Button* b = to->add<Button>("Map", [this, m] { fS->mapPartHand(m == ArrangeScreen::kFillKey ? -1 : part(), m); });
    b->tip = std::string("Put knobs on ") + what + ": press this, then click any knob or fader";
    fMaps.push_back(b);
    return b;
  };
  for (int m = 0; m < song::kPartMacros; ++m) {
    View* cell = dials->add<View>();
    cell->width(kCell).alignItems(1).gap(6);
    Dial* d = cell->add<Dial>("Macro " + std::to_string(m + 1), Dial::kLead);
    d->defaultValue = 0;
    d->format = percent;
    d->onPress = [this, m] { take(part()); fS->holdPartHand(part(), m, true); };
    d->onChange = [this, m](float v) { fS->turnPartHand(part(), m, v); };
    d->onRelease = [this, m] { fS->holdPartHand(part(), m, false); take(-1); };
    d->onMenu = [this, m](SkPoint at) { openHandMenu(fS, part(), m, at); };
    fDials.push_back(d);
    cell->add<View>()->grow();  // its Map stands in one line with the others
    mapBtn(cell, m, "this macro")->width(kCell - 8);
  }
  View* pad = low->add<View>();
  pad->width(kPadW).gap(6);
  fPad = pad->add<StagePad>(this, s);
  fPad->grow();
  View* axes = pad->add<View>();
  axes->row().gap(6);
  mapBtn(axes, song::kPadX, "the pad's way from left to right")->grow();
  mapBtn(axes, song::kPadY, "the pad's way up")->grow();
  View* fill = low->add<View>();
  fill->width(104).gap(6);
  fFill = fill->add<StageFill>(s);
  fFill->grow();
  mapBtn(fill, ArrangeScreen::kFillKey, "the Fill");
  sync();
}

LiveStage::~LiveStage() {
  if (View::alive(fS) && fS->stageWin == this) fS->stageWin = nullptr;
}

void LiveStage::close() {
  if (fS->mapping() >= 0) fS->mapPartHand(-1, -1);
  if (fS->fillOn()) fS->setFill(false);
  fS->stageWin = nullptr;
  if (window()) window()->closeLayer(this);
}

int LiveStage::part() const {
  for (const std::string& id : {fHand, fPin}) if (const int i = fS->song() ? fS->song()->partById(id) : -1; i >= 0) return i;
  return fS->handsPart();
}
void LiveStage::take(int p) {
  fHand = p >= 0 ? fS->song()->sections[(size_t)p].id : "";
  if (p < 0) hands();
}
void LiveStage::setPart(const std::string& id) {
  fPin = id;
  if (fS->mapping() >= 0 && fS->mapping() != ArrangeScreen::kFillKey) fS->mapPartHand(-1, -1);
  hands();
}

void LiveStage::setSize(float w, float h) {
  sW = fW = std::max(kMinW, w);
  sH = fH = std::max(kMinH, h);
  width(fW).height(fH);
  sync();
}

void LiveStage::sync() {
  const int rows = StageHolds::rows((int)fHolds->tracks().size(), fW - 24);
  const float h = rows ? (float)rows * (StageHolds::kRow + StageHolds::kGap) - StageHolds::kGap : 0;
  fHolds->height(h);
  fHead->beatTo(fS->beatNow());
  fHead->invalidate();
  fParts->invalidate();
  fHolds->invalidate();
  hands();
}

void LiveStage::hands() {
  const song::Song* S = fS->song();
  if (!S) return;
  const int p = part();
  const bool any = p >= 0;
  const std::string name = any ? S->sections[(size_t)p].name : "no part";
  fPart->setText(fPin.empty() ? name + (fS->livePlay().on() ? " (plays)" : "") : name + " (stays)");
  const double glide = any ? S->sections[(size_t)p].glide : 0, bars = any ? glide / barLen(S, S->sections[(size_t)p].start) : 0;
  char t[48];
  if (glide <= 0) std::snprintf(t, sizeof t, "Values: at once");
  else std::snprintf(t, sizeof t, bars == 1 ? "Glide: %g bar" : "Glide: %g bars", std::round(bars * 100) / 100);
  fGlide->setText(t);
  fGlide->setEnabled(any);
  const size_t held = S->partMix(p).snap.size() + S->partMix(p).mutes.size();
  fMix->setText(held ? "Own mix: " + std::to_string(held) : "Own mix");
  fMix->setOn(fS->mapping() == ArrangeScreen::kMixKey);
  fMix->setEnabled(any);
  auto linked = [&](int m, size_t n, const char* none) {
    Button* b = fMaps[(size_t)m];
    const bool on = fS->mapping() == m;
    b->setText(on ? "Mapping" : n == 0 ? none : std::to_string(n) + (n == 1 ? " knob" : " knobs"));
    b->setOn(on);
    b->setEnabled(any || m == ArrangeScreen::kFillKey);
  };
  for (int m = 0; m < song::kPartHands; ++m) {
    const song::PartMacro x = fS->partHand(p, m);
    if (m < song::kPartMacros) {
      showHand(fS, fDials[(size_t)m], p, m);
    }
    linked(m, x.to.size(), m == song::kPadX ? "Map ↔" : m == song::kPadY ? "Map ↕" : "Map");
  }
  linked(ArrangeScreen::kFillKey, S->liveFill().size(), "Map");
  fPad->invalidate();
  fFill->invalidate();
}

void LiveStage::beatTo(double beat) { fHead->beatTo(beat); }

void LiveStage::partItems(SkPoint at) {
  song::Song* S = fS->song();
  if (!S || !window()) return;
  S->nameParts();
  std::vector<MenuItem> v{choice("The part that plays", fPin.empty(), [this] { setPart(""); }), {"-"}};
  for (int i : S->partOrder()) {
    const song::Section& s = S->sections[(size_t)i];
    const auto M = S->partMacros(i);
    int n = 0;
    for (const song::PartMacro& m : M) n += !m.to.empty();
    v.push_back(choice(s.name, fPin == s.id, [this, id = s.id] { setPart(id); }));
    if (n) v.back().value = std::to_string(n);
  }
  v.push_back({"-"});
  MenuItem all = entry("Copy these macros to every part", [this] {
    copyHands(fS, part());
    hands();
  }, "then change the values in each part");
  all.disabled = part() < 0;
  v.push_back(std::move(all));
  openMenu(*window(), std::move(v), at);
}

void LiveStage::glideItems(SkPoint at) {
  song::Song* S = fS->song();
  const int p = part();
  if (!S || p < 0 || !window()) return;
  const std::string id = S->sections[(size_t)p].id;
  const double bar = barLen(S, S->sections[(size_t)p].start), now = S->sections[(size_t)p].glide;
  std::vector<MenuItem> v;
  auto put = [&](const char* label, double bars) {
    v.push_back(choice(label, std::fabs(now - bars * bar) < 1e-6, [this, id, bars, bar] {
      const int i = fS->song()->partById(id);
      if (i >= 0 && fS->song()->setPartGlide(i, bars * bar)) { fS->edited(false); hands(); }
    }));
  };
  put("At once", 0);
  put("Glide in over 1/4 bar", 0.25);
  put("Glide in over 1/2 bar", 0.5);
  put("Glide in over 1 bar", 1);
  put("Glide in over 2 bars", 2);
  put("Glide in over 4 bars", 4);
  openMenu(*window(), std::move(v), at);
}

// ============================================================================================ one macro, for every window that shows it

void showHand(ArrangeScreen* fS, Dial* d, int p, int m) {
  const song::Song* S = fS->song();
  if (!S) return;
  const bool any = p >= 0 && p < (int)S->sections.size();
  const song::PartMacro x = fS->partHand(p, m);
  d->setName(x.name.empty() ? "Macro " + std::to_string(m + 1) : x.name);
  if (!d->held() && std::fabs(d->value() - (float)x.v) > 1e-5f) d->setValue((float)x.v);
  // with chance: the range on the dial's ring, and a dot where this round has put it
  DialLook l;
  if (x.r > 0) {
    l.mod = l.shown = true;
    l.lo = (float)(x.low() - x.v);
    l.hi = (float)(x.high() - x.v);
    const std::string id = any ? S->sections[(size_t)p].id : "";
    const uint32_t round = fS->livePlay().on() && fS->playing() && any && id == fS->livePlay().part() ? fS->livePlay().roundOf("") : 0;
    l.live = round != 0;
    l.now = (float)(song::macroAt(x, id, m, round) - x.v);
    l.color = d->window() ? d->window()->theme().warn : SK_ColorWHITE;
  }
  d->setLook(l);
  d->setEnabled(any && !x.to.empty());
}

void copyHands(ArrangeScreen* fS, int p) {
  song::Song* S = fS->song();
  if (!S || p < 0) return;
  const fm::Value m = S->partValue(p, "macros"), xy = S->partValue(p, "xy");
  bool first = true;
  for (int i = 0; i < (int)S->sections.size(); ++i) {
    if (i == p) continue;
    for (const char* k : {"macros", "xy"}) { if (!first) S->amendNext(); first = false; S->setPartValue(i, k, std::string(k) == "xy" ? xy : m, "Copy macros to every part"); }
  }
  fS->edited(false);
}

void openHandMenu(ArrangeScreen* fS, int p, int m, SkPoint at) {
  if (p < 0 || !fS->window()) return;
  const std::string id = fS->song()->sections[(size_t)p].id;
  std::vector<MenuItem> v;
  v.push_back(entry("Name, knobs and ranges…", [fS, id, m] { if (const int i = fS->song()->partById(id); i >= 0 && fS->mapping() != m) fS->mapPartHand(i, m); }));
  if (m < song::kPartMacros) {
    const double r = fS->partHand(p, m).r;
    MenuItem q = entry("Chance", {});
    q.chips = true;
    q.tip = "Each time the part comes round, the macro stands somewhere else inside this range";
    for (const auto& [name, w] : {std::pair{"Off", 0.0}, {"±5 %", 0.05}, {"±10 %", 0.1}, {"±25 %", 0.25}, {"±50 %", 0.5}, {"All of it", 1.0}}) q.kids.push_back(choice(name, std::fabs(r - w) < 1e-6, [fS, m, id, w = w] {
      const int i = fS->song()->partById(id);
      if (i < 0) return;
      song::PartMacro x = fS->partHand(i, m);
      x.r = w;
      fS->editPartHand(i, m, x, "Chance of a macro");
    }));
    MenuItem head = entry("Chance: another place each round", {});
    head.head = true;
    v.push_back(std::move(head));
    v.push_back(std::move(q));
    v.push_back({"-"});
  }
  MenuItem c = entry("Clear", [fS, id, m] {
    song::PartMacro x;
    if (const int i = fS->song()->partById(id); i >= 0) fS->editPartHand(i, m, x, "Clear a macro");
  });
  c.disabled = fS->partHand(p, m).empty();
  v.push_back(std::move(c));
  openMenu(*fS->window(), std::move(v), at);
}

bool LiveStage::key(const KeyEvent& e) {
  if (e.key != Key::Escape) return false;
  if (!e.down) return true;
  if (fS->mapping() >= 0) fS->mapPartHand(-1, -1);
  else close();
  return true;
}

SkRect LiveStage::grip() const { return SkRect::MakeLTRB(bounds().right() - 16, bounds().bottom() - 16, bounds().right(), bounds().bottom()); }
Cursor LiveStage::cursorAt(SkPoint p, uint32_t) const { return grip().contains(p.x(), p.y()) ? Cursor::SizeH : cursor; }
void LiveStage::paintOver(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  for (int i = 0; i < 3; ++i) {
    SkPaint p = lineP(withAlpha(x.th.ink, 0.35f), 1);
    p.setAntiAlias(true);
    c->drawLine(b.right() - 5 - i * 3.f, b.bottom() - 4, b.right() - 4, b.bottom() - 5 - i * 3.f, p);
  }
}
bool LiveStage::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  const SkPoint w = inWindow(this, p);
  if (e.kind == PointerEvent::Down && grip().contains(p.x(), p.y())) {
    fSizing = true;
    fFrom = w;
    fW0 = fW;
    fH0 = fH;
    return true;
  }
  if (!fSizing) return false;
  if (e.kind == PointerEvent::Move) {
    const float s = std::max(0.1f, winScale());
    const SkSize room = window()->size();
    setSize(std::min(fW0 + (w.x() - fFrom.x()) / s, room.width() - 20), std::min(fH0 + (w.y() - fFrom.y()) / s, room.height() - 20));
  } else if (e.kind == PointerEvent::Up) fSizing = false;
  return true;
}

// ============================================================================================ mapping

MapSheet::MapSheet(ArrangeScreen* s) : Box(Box::Panel, 6, true), fS(s) {
  width(320).padding(12).gap(8);
  View* top = add<View>();
  top->row().alignItems(1).height(WinTab::kH);
  fTab = addWinTab(this, top, "Mapping", [this] { fS->mapPartHand(-1, -1); });
  fName = add<TextField>("", "Name of the macro", 296);
  fName->onChange = [this](const std::string& t) {
    const int part = fS->song() ? fS->song()->partById(fS->mappingPart()) : -1;
    song::PartMacro x = fS->partHand(part, fM);
    if (part < 0 || x.name == t) return;
    x.name = t;
    fS->song()->setPartMacro(part, fM, x, "Name a macro", true);
    if (fS->stageWin) fS->stageWin->hands();
  };
  fName->onEnter = [this](const std::string&) { fS->endPartEdit(); };
  fSay = add<Label>("Click any knob or fader, on every track. Click it again to take it off.", 2, Label::Lab);
  fSay->width(296);
  fTools = add<View>();
  fTools->row().gap(6);
  fTools->add<Button>("Store the mix now", [this] { fS->storePartMix(fS->song()->partById(fS->mappingPart())); fKey.clear(); sync(); })->tip = "Takes every level, pan, send and Mute as they stand now";
  fTools->setHidden(true);
  fScroll = add<ScrollView>();
  fRows = fScroll->content();
  fRows->gap(8);
}

void MapSheet::sync() {
  song::Song* S = fS->song();
  const int m = fS->mapping();
  if (!S || m < 0) return;
  const bool mix = m == ArrangeScreen::kMixKey, fill = m == ArrangeScreen::kFillKey || mix, pad = m >= song::kPartMacros;  // fill: one place for each knob
  const int part = S->partById(fS->mappingPart());
  struct To { std::string id; double a, b; };
  std::vector<To> L;
  std::string name;
  if (mix) {
    const song::PartMix& P = S->partMix(part);
    for (const song::Track& t : S->tracks) {  // in the order of the tracks: the Mute, then its knobs
      if (const auto q = P.mutes.find(t.id); q != P.mutes.end()) L.push_back({song::Song::partMutePid(t.id), q->second ? 1.0 : 0.0, 0});
      for (const auto& [id, v] : P.snap) if (song::pidTrack(id) == t.id) L.push_back({id, v, v});
    }
    for (const auto& [id, v] : P.snap) if (S->trackIndex(song::pidTrack(id)) < 0) L.push_back({id, v, v});
  } else if (fill) for (const song::FillTo& f : S->liveFill()) L.push_back({f.id, f.v, f.v});
  else {
    const song::PartMacro x = fS->partHand(part, m);
    name = x.name;
    for (const song::MacroTo& t : x.to) L.push_back({t.id, t.a, t.b});
  }
  fTools->setHidden(!mix);
  fTab->setName(mix ? "Mix of " + (part >= 0 ? S->sections[(size_t)part].name : std::string("the part")) : fill ? "Fill" : pad ? m == song::kPadX ? "XY pad, left to right" : "XY pad, down to up" : "Macro " + std::to_string(m + 1));
  if (m != fM) { fM = m; fName->setValue(name); fName->setHidden(fill || pad); }
  std::string key = std::to_string(m) + "@" + fS->mappingPart();
  for (const To& t : L) key += "|" + t.id + (song::isPartMute(t.id) ? t.a > 0.5 ? "1" : "0" : "");
  if (key == fKey) return;
  fKey = key;
  fRows->clearChildren();
  auto put = [&](View* to, const std::string& id, const char* name, double v, int end) {
    Slider* s = to->add<Slider>(144);
    s->setLook(Slider::Text, name);
    s->grow();
    s->format = [this, id](float q) {
      const song::Knob k = fS->song() ? song::findKnob(song::knobTracks(fS->song()->shown(), id), id) : song::Knob();
      return k ? k.text(q) : std::string();
    };
    s->setValue((float)v);
    s->setRead(s->format((float)v));
    s->onChange = [this, id, end, s](float q) {
      s->setRead(s->format(q));
      if (fM == ArrangeScreen::kMixKey) { fS->editPartMix(fS->song()->partById(fS->mappingPart()), {{id, q}}, {}, "Move a knob of a part's mix", true); return; }
      if (fM == ArrangeScreen::kFillKey) {
        std::vector<song::FillTo> F = fS->song()->liveFill();
        for (song::FillTo& f : F) if (f.id == id) f.v = q;
        fS->editFill(F, "Where the Fill puts a knob", true);
        return;
      }
      const int part = fS->song()->partById(fS->mappingPart());
      song::PartMacro x = fS->partHand(part, fM);
      for (song::MacroTo& t : x.to) if (t.id == id) (end ? t.b : t.a) = q;
      fS->editPartHand(part, fM, x, "A macro's range", true);
    };
    s->onDone = [this] { fS->endPartEdit(); };
  };
  constexpr size_t kMost = 200;  // rows; a whole song's mix has more, the rest is only counted
  if (L.size() > kMost) { fRows->add<Label>("And " + std::to_string(L.size() - kMost) + " more, not listed here", 2, Label::Mut); L.resize(kMost); }
  for (const To& t : L) {
    View* box = fRows->add<View>();
    box->gap(3);
    View* line = box->add<View>();
    line->row().alignItems(1).gap(6);
    const bool mute = song::isPartMute(t.id);
    const std::string track = mute ? song::pidTrack(t.id) : "";
    const std::string title = mute ? (S->trackIndex(track) >= 0 ? S->tracks[(size_t)S->trackIndex(track)].name + ", Mute" : "") : fS->knobTitle(t.id);
    Label* n = line->add<Label>(title.empty() ? "Its device is gone" : title, 2, title.empty() ? Label::Mut : Label::Ink);
    n->oneLine();
    n->grow();
    n->shrink(1);
    if (mute && !title.empty()) {
      const bool on = t.a > 0.5;
      Button* q = line->add<Button>(on ? "Muted" : "Heard", [this, id = t.id, on] { fS->editPartMix(fS->song()->partById(fS->mappingPart()), {{id, on ? 0.0 : 1.0}}, {}, "Mute a track in a part"); sync(); });
      q->setOn(on);
    }
    Button* off = line->add<Button>("Remove", [this, id = t.id, mix] {
      if (mix) { fS->editPartMix(fS->song()->partById(fS->mappingPart()), {}, {id}, "Take a knob out of a part's mix"); sync(); }
      else fS->mapKnob(id);
    });
    off->tip = "Take this knob off. It goes back to where the song has it";
    if (title.empty() || mute) continue;
    View* ends = box->add<View>();
    ends->row().gap(6);
    if (fill) put(ends, t.id, mix ? "In this part" : "While held", t.a, 0);
    else {
      put(ends, t.id, m == song::kPadX ? "Left" : m == song::kPadY ? "Down" : "At 0", t.a, 0);
      put(ends, t.id, m == song::kPadX ? "Right" : m == song::kPadY ? "Up" : "At full", t.b, 1);
    }
  }
  fScroll->height(std::min(kRowsMax, (float)L.size() * kRowH)).setHidden(L.empty());
  relayout();
}

bool MapSheet::key(const KeyEvent& e) {
  if (e.key != Key::Escape) return false;
  if (e.down) fS->mapPartHand(-1, -1);
  return true;
}

// ============================================================================================ open and close

LiveStage* stageOf(ArrangeScreen* s) { return s ? s->stageWin : nullptr; }

LiveStage* openStage(ArrangeScreen* s) {
  if (!s || !s->song() || !s->window()) return nullptr;
  if (s->stageWin) { s->window()->raise(s->stageWin); return s->stageWin; }
  s->song()->nameParts();
  auto w = std::make_unique<LiveStage>(s);
  s->stageWin = w.get();
  const SkSize room = s->window()->size();
  LiveStage* p = static_cast<LiveStage*>(s->window()->openLayer(std::move(w), {std::max(10.f, (room.width() - 940) / 2), std::max(30.f, (room.height() - 600) / 2)}, false, false));
  p->sync();
  return p;
}

void toggleStage(ArrangeScreen* s) {
  if (stageOf(s)) stageOf(s)->close();
  else openStage(s);
}

}  // namespace fn::ui
