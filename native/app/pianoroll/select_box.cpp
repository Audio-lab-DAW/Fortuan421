// The box around selected notes, its bar, and the wheel over a selected note (see select_box.h).
#include "pianoroll/select_box.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkRRect.h"
#include "pianoroll/pick_notes.h"

namespace fn::ui {

namespace {
constexpr float kOut = 5, kDot = 7, kGrab = 5.5f;  // the box stands this far off the notes; a handle; how far around its middle it is taken
constexpr float kRoom = 24;                        // a side shorter than this has no handle in its middle
const char* const kNudge = "Nudge notes";
constexpr double kStay = 0.4;                      // seconds: a nudge goes on this long, then it is one undo step

double steady() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// they stand on the notes: a press leaves the keyboard with the notes, and Tab does not stop at them
struct BarKey : NoteKey {
  using NoteKey::NoteKey;
  bool canFocus() const override { return false; }
};
struct BarSlider : Slider {
  using Slider::Slider;
  bool canFocus() const override { return false; }
};
struct BarFace : View {
  void paint(SkCanvas* c, const Ctx&) override {
    const SkRect b = bounds();
    const float r = cardCorner(9);
    c->drawRRect(SkRRect::MakeRectXY(b.makeOffset(0, 2), r, r), fillP(0x4d000000));
    c->drawRRect(SkRRect::MakeRectXY(b, r, r), fillP(pageC(0xff15181f)));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), r - 0.5f, r - 0.5f), picStroke(pageC(0x33ffffff), 1));
    for (float x : lines) c->drawRect(SkRect::MakeXYWH(x, 8, 1, b.height() - 16), fillP(pageC(0x24ffffff)));
  }
  bool pointer(const PointerEvent& e, SkPoint) override { return e.kind == PointerEvent::Down; }
  std::vector<float> lines;
};
void put(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  v->width(w);
  v->height(h);
}
}  // namespace

// =====================================================================================================================
// the bar
SelectBar::SelectBar(PianoRoll* r) : fR(r) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  clips = true;
  scrolls = 7;
  outset = 0;
  fBar = add<BarFace>();
  auto key = [&](Ic ic, const char* name, const char* t, std::function<void()> f) {
    NoteKey* k = fBar->add<BarKey>(ic, name, false, std::move(f));
    k->bare();
    k->tip = t;
    return k;
  };
  quant = key(Ic::Quantize, "Quantize", "Quantize the selected notes with the grid, strength and swing of Timing", [r] { r->quantize(); });
  quant->bare(false);
  quant->cmd = "note.quantize";
  quant->join = NoteKey::Left;
  adv = key(Ic::Down, "Advanced", "Advanced: a picture of what quantizing does, the ends, a human touch", nullptr);
  adv->onClick = [this] { fR->openQuantSheet(adv->winRect()); };
  adv->join = NoteKey::Right;
  strength = fBar->add<BarSlider>(104);
  strength->setLook(Slider::Flat, "Strength");
  strength->tip = "How far the notes go from where they were played (0 %) to the grid (100 %). You hear it while you drag";
  strength->defaultValue = 0;
  strength->onChange = [r](float v) { r->quant().setStrength((int)std::lround(v * 100), false); };
  strength->onDone = [r] { r->quant().edit(true); };
  auto fx = [&](Ic ic, const char* name, const char* t, pr::Fx how) { return key(ic, name, t, [r, how] { r->noteFx(how, false); }); };
  mirror = fx(Ic::Mirror, "Mirror", "Mirror: upside down", pr::Fx::Flip);
  reverse = fx(Ic::Reverse, "Reverse", "Reverse: back to front", pr::Fx::Reverse);
  legato = fx(Ic::Legato, "Legato", "Legato: each note reaches the next one", pr::Fx::Legato);
  longer = fx(Ic::Longer, "Twice as long", "Twice as long", pr::Fx::Double);
  shorter = fx(Ic::Shorter, "Half as long", "Half as long", pr::Fx::Half);
  dots = key(Ic::Dots, "More", "Pick notes: keep only some of these selected, by a rule", nullptr);
  dots->onClick = [this] {
    const SkRect b = dots->winRect();
    openMenu(*window(), fR->pickItems(), {b.left(), b.bottom() + 4});
  };
}

void SelectBar::lay() {
  const bool clip = fR->inClip;
  constexpr float kPad = 5, kGap = 3, kLine = 9;
  auto& lines = static_cast<BarFace*>(fBar)->lines;
  lines.clear();
  for (View* v : {(View*)quant, (View*)adv, (View*)strength}) v->setHidden(clip);
  float x = kPad;
  auto one = [&](View* v, float w) { put(v, x, (kH - 22) / 2, w, 22); x += w + kGap; };
  auto line = [&] { lines.push_back(std::round(x + kLine / 2 - kGap / 2)); x += kLine; };
  if (!clip) {
    one(quant, quant->keyW());
    x -= kGap;
    one(adv, adv->keyW());
    one(strength, 104);
    line();
  }
  mirror->setHidden(fR->drums());  // upside down makes no sense among pads
  for (NoteKey* k : {mirror, reverse, legato, longer, shorter}) if (!k->hidden()) one(k, k->keyW());
  line();
  one(dots, dots->keyW());
  fW = x - kGap + kPad;
  put(fBar, 0, 0, fW, kH);
  relayout();
}

void SelectBar::refresh() {
  const NoteBar* b = fR->bar();
  const int host = fR->inClip + 2 * fR->drums();
  bool wide = fHost != host;
  fHost = host;
  if (const std::string& t = b->quant->label()->text(); quant->label()->text() != t) { quant->setText(t); wide = true; }
  strength->setValue(b->strength->value());
  strength->setRead(b->strength->read());
  adv->setOn(b->adv->on());
  if (wide) lay();
}

const PrCanvas* SelectBar::over() const {
  const std::vector<PrCanvas*> all = fR->canvases();
  if (all.size() > 1 && fR->into > 0 && fR->into < (int)all.size() && !all[(size_t)fR->into]->barAnchor().isEmpty()) return all[(size_t)fR->into];
  for (const PrCanvas* c : all) if (!c->barAnchor().isEmpty()) return c;
  return all[0];
}

SkRect SelectBar::place() const {
  const PrCanvas* C = over();
  const SkRect b = C->barAnchor();
  if (b.isEmpty()) return b;
  for (const PrCanvas* c : fR->canvases()) if (c->moving()) return SkRect::MakeEmpty();
  const SkRect lay = winRect(), at = C->winRect();
  const float dx = (at.left() - lay.left()) / winScale(), dy = (at.top() - lay.top()) / winScale();
  const float W = C->bounds().width(), foot = C->gridBottom();
  const float x = std::round(std::clamp(b.centerX() - fW / 2, C->KEYW + 3, std::max(C->KEYW + 3, W - fW - 3)));
  float y = b.top() - kDot / 2 - 5 - kH;
  if (y < (fR->inClip ? 1.f : PrCanvas::RUL0)) {  // no room over it: under it, or at the top of the notes
    y = b.bottom() + kDot / 2 + 5;
    if (y + kH > foot - 2) y = PrCanvas::RUL + 3;
  }
  return SkRect::MakeXYWH(x + dx, std::round(y) + dy, fW, kH);
}

SkRect SelectBar::barRect() const {
  SkRect r = place();
  if (r.isEmpty()) return r;
  const SkRect w = winRect();
  const float k = winScale();
  r = SkRect::MakeXYWH(w.left() + r.left() * k, w.top() + r.top() * k, r.width() * k, r.height() * k);
  return r.intersect(winArea()) ? r : SkRect::MakeEmpty();
}

void SelectBar::covers(std::vector<SkRRect>& out) const {
  if (const SkRect r = barRect(); !r.isEmpty()) out.push_back(SkRRect::MakeRectXY(r, 9 * winScale(), 9 * winScale()));
}

void SelectBar::paint(SkCanvas*, const Ctx&) {
  const SkRect r = place();
  scrollOff = r.isEmpty() ? SkPoint{-1e4f, 0} : SkPoint{r.left(), r.top()};
}

bool SelectBar::scroll(const ScrollEvent& e, SkPoint p) {
  PrCanvas* C = const_cast<PrCanvas*>(over());
  const SkRect lay = winRect(), at = C->winRect();
  return C->scrollView(e, {p.x() - (at.left() - lay.left()) / winScale(), p.y() - (at.top() - lay.top()) / winScale()});
}

// =====================================================================================================================
// the box
SkRect PrCanvas::boxRect() const {
  using T = PianoRoll::Tool;
  const T t = fR->toolNow();
  if (hidden() || fFresh || fG == G::Box || (t != T::Select && t != T::Hand && t != T::Draw && t != T::Paint)) return SkRect::MakeEmpty();
  SkRect r = SkRect::MakeEmpty();
  int n = 0;
  for (size_t i = 0; i < std::min(fR->sel.size(), fR->notes.size()); ++i) {
    if (!fR->sel[i] || !mine(fR->notes[i])) continue;
    const SkRect q = noteBox(fR->notes[i]);
    if (n++) r.join(q); else r = q;
  }
  if (n < 2) return SkRect::MakeEmpty();
  // where the notes reach the edge of what is in sight, the box stands on it and keeps its handles
  const SkRect in = SkRect::MakeLTRB(KEYW, RUL, bounds().width(), gridBottom()).makeInset(kDot / 2 + 0.5f, kDot / 2 + 0.5f), o = r.makeOutset(kOut, kOut);
  auto low = [](float note, float box, float seen, float edge) { return note >= seen - 2 && box < edge ? edge : box; };
  auto high = [](float note, float box, float seen, float edge) { return note <= seen + 2 && box > edge ? edge : box; };
  return SkRect::MakeLTRB(low(r.left(), o.left(), KEYW, in.left()), low(r.top(), o.top(), RUL, in.top()),
                          high(r.right(), o.right(), bounds().width(), in.right()), high(r.bottom(), o.bottom(), gridBottom(), in.bottom()));
}

SkRect PrCanvas::barAnchor() const {
  if (fG != G::None && fMoved) return SkRect::MakeEmpty();  // out of the way while something is dragged
  SkRect r = boxRect();
  if (r.isEmpty() || !r.intersect(SkRect::MakeLTRB(KEYW, RUL, bounds().width(), gridBottom()))) return SkRect::MakeEmpty();
  return r;
}

std::vector<std::pair<int, SkPoint>> PrCanvas::handles() const {
  std::vector<std::pair<int, SkPoint>> v;
  const SkRect b = boxRect(), in = SkRect::MakeLTRB(KEYW, RUL, bounds().width(), gridBottom());
  SkRect s = b;
  if (b.isEmpty() || !s.intersect(in)) return v;
  int lo = 127, hi = 0;
  for (size_t i = 0; i < std::min(fR->sel.size(), fR->notes.size()); ++i)
    if (fR->sel[i] && mine(fR->notes[i])) { lo = std::min(lo, fR->notes[i].p); hi = std::max(hi, fR->notes[i].p); }
  const bool tall = hi > lo;  // on one pitch there is nothing to spread
  const bool l = b.left() >= in.left(), r = b.right() <= in.right(), t = b.top() >= in.top(), u = b.bottom() <= in.bottom();
  if (tall) {
    if (l && t) v.push_back({HLeft | HTop, {b.left(), b.top()}});
    if (r && t) v.push_back({HRight | HTop, {b.right(), b.top()}});
    if (l && u) v.push_back({HLeft | HBottom, {b.left(), b.bottom()}});
    if (r && u) v.push_back({HRight | HBottom, {b.right(), b.bottom()}});
    if (t && s.width() >= kRoom) v.push_back({HTop, {s.centerX(), b.top()}});
    if (u && s.width() >= kRoom) v.push_back({HBottom, {s.centerX(), b.bottom()}});
  }
  if (!tall || s.height() >= kRoom) {
    if (l) v.push_back({HLeft, {b.left(), s.centerY()}});
    if (r) v.push_back({HRight, {b.right(), s.centerY()}});
  }
  return v;
}

int PrCanvas::handleAt(SkPoint p) const {
  int best = 0;
  float d = kGrab;
  for (const auto& [h, at] : handles()) {
    const float q = std::max(std::fabs(p.x() - at.x()), std::fabs(p.y() - at.y()));
    if (q <= d) { d = q; best = h; }
  }
  return best;
}

void PrCanvas::drawBox(SkCanvas* c, const Ctx& x, bool bright) {
  const SkRect b = boxRect();
  if (b.isEmpty()) return;
  const NoteInk K = noteInk(x.th, bright);
  const float k = pixelScale();
  auto px = [&](float v) { return (std::floor(v * k) + 0.5f) / k; };
  c->drawRect(SkRect::MakeLTRB(px(b.left()), px(b.top()), px(b.right()), px(b.bottom())), lineP(withAlpha(K.lamp, 0.62f)));
  for (const auto& [h, at] : handles()) {
    const SkRect r = SkRect::MakeXYWH(std::round(at.x() - kDot / 2), std::round(at.y() - kDot / 2), kDot, kDot);
    c->drawRect(r, fillP(K.lamp));
    if (!(fG == G::Stretch && fHand == h)) c->drawRect(r.makeInset(1, 1), fillP(K.onLamp));  // the one in hand is solid
  }
}

// Everything is worked out from the notes at the press. Sides: the span of whole grid steps the notes fill goes to another
// whole number of steps, so notes on the grid land on it again at twice or half the length; what fills no whole step has its
// edge put on a grid line. Top and bottom: whole rows, the other side stays.
void PrCanvas::stretchTo(SkPoint p, bool free) {
  auto& N = fR->notes;
  N = fBase;
  double a = 1e9, z = -1e9, first = 0;  // first: the latest of their clips' first beats
  int lo = 127, hi = 0;
  auto held = [&](size_t i) { return fSel0[i] && mine(N[i]); };
  for (size_t i = 0; i < N.size(); ++i) {
    if (!held(i)) continue;
    first = std::max(first, fR->partAt(N[i].part).shift);
    a = std::min(a, N[i].s);
    z = std::max(z, N[i].s + N[i].l);
    lo = std::min(lo, N[i].p);
    hi = std::max(hi, N[i].p);
  }
  if (z <= a) return;
  if (fHand & (HLeft | HRight)) {
    const bool left = fHand & HLeft;
    const double d = (p.x() - fP0.x()) / ppb * (left ? -1 : 1), span = z - a, g = free ? 0 : step();
    const bool hits = !free && !fR->snapHits().empty();  // locked to another track's hits: the edge goes to one of them
    const double steps = g > 0 && !hits ? std::round(span / g) : 0, whole = steps * g;
    double f, base = span;  // base: the span that is stretched, from the side that stays
    if (steps >= 2 || (steps >= 1 && std::fabs(whole - span) <= 0.15 * span)) {
      base = whole;
      f = std::max(1.0, std::round((whole + d) / g)) * g / whole;
    } else if (g > 0 || hits) {
      const double edge = left ? fR->snapB(a - d, false) : fR->snapB(z + d, false);
      f = std::max(left ? z - edge : edge - a, std::min(g > 0 ? g : 1 / 16.0, span)) / span;
    } else f = std::max(span + d, std::min(span, 1 / 16.0)) / span;
    if (std::fabs(d) < 1e-9) f = 1;
    const double stay = left ? a + base : a;
    if (left) f = std::min(f, (stay - first) / base);  // never before the first beat
    for (size_t i = 0; i < N.size(); ++i) {
      if (!held(i)) continue;
      pr::Note& n = N[i];
      n.s = std::max(fR->partAt(n.part).shift, stay + (n.s - stay) * f);
      n.l = std::max(1 / 64.0, n.l * f);
      n.qo *= f;
      n.ql *= f;
    }
  }
  if (fHand & (HTop | HBottom) && hi > lo) {
    const bool top = fHand & HTop;
    auto rowOf = [&](int q) { return folded() ? fFoldRow[(size_t)q] : 127 - q; };
    auto pitchOf = [&](int r) { r = std::clamp(r, 0, rows() - 1); return folded() ? fFoldP[(size_t)r] : 127 - r; };
    int up = rows(), down = 0;  // on a kit the rows are pads, not in the order of their pitches
    for (size_t i = 0; i < N.size(); ++i) if (held(i)) { const int r = rowOf(N[i].p); up = std::min(up, r); down = std::max(down, r); }
    const int stay = top ? down : up, edge = top ? up : down, was = std::abs(stay - edge);
    const int moved = (int)std::lround((p.y() - fP0.y()) / rowH) * (top ? -1 : 1);
    const int now = std::clamp(was + moved, 1, std::max(1, top ? stay : rows() - 1 - stay));
    const unsigned mask = !free && !fR->drums() && fR->scaleLock && fR->scale > 0 ? pr::scales()[(size_t)fR->scale].mask : 0;
    if (was > 0 && now != was)
      for (size_t i = 0; i < N.size(); ++i)
        if (held(i)) N[i].p = pr::lockPitch(pitchOf(stay + (int)std::lround((rowOf(N[i].p) - stay) * (double)now / was)), fR->root, mask);
  }
  invalidate();
}

void PrCanvas::stretchUp() {
  bool other = false;
  for (size_t i = 0; i < fBase.size() && !other; ++i)
    other = std::fabs(fBase[i].s - fR->notes[i].s) > 1e-9 || std::fabs(fBase[i].l - fR->notes[i].l) > 1e-9 || fBase[i].p != fR->notes[i].p;
  if (other) fR->commit(fHand & (HLeft | HRight) ? "Stretch notes" : "Spread notes");
  else invalidate();  // the bar comes back
}

// =====================================================================================================================
// the wheel over a selected note: the selection goes a little earlier or later, off the grid; Shift = one grid step. Anywhere
// else the wheel scrolls. It is heard while it turns and becomes one undo step a moment after the last turn.
bool PrCanvas::wheelNudge(const ScrollEvent& e, SkPoint p) {
  const double t = steady();
  const bool running = t - fNudgeAt < kStay && SkPoint::Distance(p, fNudgePt) < 5;  // the note may have left the pointer
  if (e.pinch || (e.mods & (kPrimary | kCtrl | kAlt)) || fG != G::None) return false;
  if (!running) {
    const int i = p.x() >= KEYW && p.y() >= RUL && p.y() < gridBottom() ? noteAt(p) : -1;
    if (i < 0 || i >= (int)fR->sel.size() || !fR->sel[(size_t)i] || e.momentum || t - fScrolledAt < 0.3) return false;  // a scroll under way goes on
    fNudgeRest = 0;
  }
  fNudgeAt = t;
  fNudgePt = p;
  if (e.momentum) return true;  // the hand has let go
  const float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;  // the Mac turns the wheel sideways with Shift
  if (d == 0) return true;
  const bool grid = e.mods & kShift;
  int steps;
  if (e.precise) {
    const float one = grid ? 36.f : 10.f;
    fNudgeRest += d;
    steps = (int)(fNudgeRest / one);
    fNudgeRest -= (float)steps * one;
  } else steps = (d > 0 ? 1 : -1) * std::clamp((int)std::lround(std::fabs(d) / 48), 1, 8);
  if (!steps) return true;
  pr::nudgeBy(fR->notes, fR->selected(), pr::Nudge::Move, steps, grid ? fR->snapStep() : fR->fineStep(), fR->snapStep());
  fNudging = true;
  fR->commitLive(kNudge, false);
  wakeAt(now() + kStay);
  return true;
}

void PrCanvas::wake(double t) {
  if (!fNudging) return;
  if (const double rest = fNudgeAt + kStay - steady(); rest > 0.01) wakeAt(t + rest);
  else endNudge();
}

void PrCanvas::endNudge() {
  fNudgeAt = 0;
  if (!fNudging) return;
  fNudging = false;
  fR->commitLive(kNudge, true);
}

void PrCanvas::written(const char* label) {  // something else wrote the notes: the nudge went with them
  if (std::strcmp(label, kNudge) != 0) fNudging = false;
}

// =====================================================================================================================
// pick notes by a rule: among the selected ones, among all when fewer than two are selected
void PianoRoll::pickNotes(pr::PickBy by, double v) {
  for (PrCanvas* q : canvases()) q->endNudge();
  std::vector<int> from = selected();
  if (by == pr::PickBy::SamePitch ? from.empty() : from.size() < 2) {
    from.resize(notes.size());
    for (size_t i = 0; i < from.size(); ++i) from[i] = (int)i;
  }
  const song::SigMap flat, &sigs = fS->song() ? fS->song()->sigs : flat;
  const auto got = pr::pickNotes(notes, from, by, v, [&](double b) {
    const song::SigMap::Pos at = sigs.pos(std::max(0.0, b + songOff()) + 1e-6);
    const double part = at.in * at.sig->d / 4.0;  // the signature's own beats
    return std::fabs(part - std::round(part)) < 0.09;
  });
  if (got.empty()) {
    if (window()) window()->notify("None of these notes fits that rule. The selection stays as it was.", 0);
    return;
  }
  selectIdx(got, false);
}

std::vector<MenuItem> PianoRoll::pickItems() {
  using P = pr::PickBy;
  auto act = [this](const char* l, P by, double v = -1) {
    MenuItem m;
    m.label = l;
    m.run = [this, by, v] { pickNotes(by, v); };
    m.disabled = notes.empty();
    return m;
  };
  MenuItem head, loud;
  head.label = "Pick notes";
  head.head = true;
  loud.label = "Louder than";
  loud.disabled = notes.empty();
  loud.kids.push_back(act("Their average", P::Louder));
  for (int v : {32, 48, 64, 80, 96, 112}) loud.kids.push_back(act(std::to_string(v).c_str(), P::Louder, v / 127.0));
  std::vector<MenuItem> it = {head, act("Top notes", P::Top), act("Lowest notes", P::Low), act("Every second note", P::Second), loud, act("Off-beats", P::OffBeats), act("Same pitch", P::SamePitch)};
  it.back().disabled = !selCount();
  return it;
}

}  // namespace fn::ui
