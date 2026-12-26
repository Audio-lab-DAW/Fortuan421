// Fortuan Native: the Quantize panel (Ilja, 23 Dec 2026: Timing, Length and the old Live slider are one quantizing thing,
// with more options and a picture of what it does). From top to bottom:
//   what it quantizes to (Grid, Groove, Track), ready-made and own settings (Presets, A to D)
//   the picture: a stretch of the clip with the grid as it really lies (swing, groove, triplets), each note where it was
//     played (outline) and where it is now (filled), the way between, and its loudness. The off-beat lines can be dragged (swing)
//   Strength: 0 % = as played, 100 % = on the grid
//   the grid, then three columns: Timing, Feel, Length
// This is the advanced view of the note editor's own quantize controls (Quantize, grid, Strength, Swing in its second row).
// Both work on the same notes and settings: QuantEdit (quant_edit.h).
// Nothing here runs on a timer; the picture is drawn when a setting or the notes change.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/ui/win_tab.h"
#include "include/core/SkPath.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/tick_line.h"

namespace fn::ui {

namespace {
constexpr float kW = 640, kPad = 10, kCol = 200;
constexpr SkColor kEarlier = 0xffff9f43, kLater = 0xff4cc9f0;  // as in the note editor's preview

// ======================================================================= the picture
class QuantView : public View {
 public:
  explicit QuantView(PianoRoll* r) : fR(r) {
    height(156);
    clips = true;
    scrolls = 7;
    cursor = Cursor::Point;
  }
  std::vector<pr::Note> was, now, full;  // as played, as it is with the settings, at 100 %
  std::vector<char> chosen, chosenNow;   // beside `was` and `now`
  std::vector<double> grid;              // set by the panel for the shown stretch
  double step = 0.25, x0 = 0, span = 4;
  int swing = 50, stay = 0;              // stay = half the width of the zone where notes are left alone, in 1/1000 beat
  bool swings = false;                   // the off-beat lines can be dragged
  std::function<void(int percent, bool done)> onSwing;
  std::function<void()> onView;          // another stretch is shown

  std::string describe() const override { return "quantize picture"; }
  std::string hintAt(SkPoint p) const override {
    return handleAt(p) >= 0 ? "Drag: swing · Double-click: no swing" : "Outline: as played, filled: now · Drag: move along · Wheel: zoom";
  }
  Cursor cursorAt(SkPoint p, uint32_t) const override { return handleAt(p) >= 0 || fSwing ? Cursor::SizeH : Cursor::Point; }
  float xOf(double b) const { return 8 + float((b - x0) / span) * (bounds().width() - 16); }
  double beatAt(float x) const { return x0 + (x - 8) / (bounds().width() - 16) * span; }
  // the off-beat line whose handle is under p (its number in steps), -1 = none
  long handleAt(SkPoint p) const {
    if (!swings || p.y() > kTop + 2) return -1;
    const double sh = (swing - 50) / 50.0 * step;
    if (step / span * bounds().width() < 9) return -1;
    for (long k = std::max(0l, (long)std::floor(x0 / step)); k * step <= x0 + span; ++k)
      if (k % 2 && std::fabs(xOf(k * step + sh) - p.x()) < 6) return k;
    return -1;
  }
  void show(double from, double beats) {  // keeps the clip in the picture
    const double a = fR->clipOff, e = std::max(a + 1, a + fR->clipLen);
    span = std::clamp(beats, 0.5, std::max(1.0, e - a));
    x0 = std::clamp(from, a, std::max(a, e - span));
    if (onView) onView();
    invalidate();
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) {
      const long k = handleAt(p);
      fSwing = k >= 0;
      fK = k;
      fP0 = p.x();
      fX0 = x0;
      if (fSwing && e.clicks >= 2) { onSwing(50, true); fSwing = false; }
      return true;
    }
    if (e.kind == PointerEvent::Move && fSwing) {
      onSwing(std::clamp((int)std::lround(50 + (beatAt(p.x()) - fK * step) / step * 50), 50, 75), false);
      return true;
    }
    if (e.kind == PointerEvent::Move && fP0 >= 0) { show(fX0 - (p.x() - fP0) / (bounds().width() - 16) * span, span); return true; }
    if (e.kind == PointerEvent::Move) { const long h = handleAt(p); if (h != fHot) { fHot = h; invalidate(); } return false; }
    if (e.kind == PointerEvent::Up) {
      if (fSwing) onSwing(swing, true);
      fSwing = false;
      fP0 = -1;
      return true;
    }
    return false;
  }
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override {
    if (std::fabs(e.dx) > std::fabs(e.dy)) { show(x0 - e.dx / (bounds().width() - 16) * span, span); return true; }
    const double at = beatAt(p.x()), s = span * (e.pinch ? 1 / e.pinchZoom() : std::exp(-e.dy * 0.004)), f = (at - x0) / span;
    show(at - f * std::clamp(s, 0.5, std::max(1.0, fR->clipLen)), s);
    return true;
  }
  void hoverChanged() override { if (!hovered()) fHot = -1; invalidate(); }

  void paint(SkCanvas* c, const Ctx& x) override {
    const float W = bounds().width(), H = bounds().height(), top = kTop, foot = H - 30, end = H - 5;
    c->drawRoundRect(bounds(), ctlCorner(6), ctlCorner(6), fillP(x.th.display));
    song::Song* S = fR->screen()->song();
    const double off = fR->songOff();
    const SkColor ink = pageC(0xffffffff);
    // where notes are left alone
    if (stay > 0) for (double g : grid) {
      const float w = float(stay / 1000.0 / span) * (W - 16);
      c->drawRect(SkRect::MakeLTRB(std::max(1.f, xOf(g) - w), top, std::min(W - 1, xOf(g) + w), foot), fillP(withAlpha(x.th.ok, 0.13f)));
    }
    // the beats as they are, with bar.beat
    const double every = span > 24 ? 4 : 1;
    for (double b = std::ceil((x0 + off) / every - 1e-9) * every; b <= x0 + off + span + 1e-6; b += every) {
      const float gx = xOf(b - off);
      c->drawRect(SkRect::MakeXYWH(gx, 3, 1, foot - 3), fillP(withAlpha(ink, 0.10f)));
      if (!S || b < 0) continue;
      const auto at = S->sigs.pos(b + 1e-6);
      const int beat = (int)std::floor(b + 1e-6 - at.start) + 1;
      const std::string l = std::to_string(at.bar + 1) + (beat > 1 ? "." + std::to_string(beat) : std::string());
      if (gx < W - 18) textAt(c, x, l, gx + 3, 11, 9, withAlpha(ink, beat > 1 ? 0.35f : 0.6f));
    }
    // the grid the notes go to
    const bool dense = grid.size() > 1 && step / span * (W - 16) < 5;
    if (!dense) for (double g : grid) {
      const bool beat = std::fabs(g + off - std::round(g + off)) < 1e-4;
      c->drawRect(SkRect::MakeXYWH(xOf(g), top, 1, foot - top), fillP(withAlpha(beat ? ink : x.th.accent, beat ? 0.34f : 0.5f)));
    }
    if (swings && step / span * W >= 9) {
      const double sh = (swing - 50) / 50.0 * step;
      for (long k = std::max(0l, (long)std::floor(x0 / step)); k * step + sh <= x0 + span; ++k) if (k % 2 && k * step + sh >= x0) {
        const float hx = xOf(k * step + sh) + 0.5f;
        SkPath t;
        t.moveTo(hx - 4, top - 6); t.lineTo(hx + 4, top - 6); t.lineTo(hx, top); t.close();
        const bool hot = fSwing || k == fHot;
        c->drawPath(t, fillP(withAlpha(x.th.accent, hot ? 1.f : swing != 50 ? 0.9f : 0.55f)));
      }
    }
    // one row for each pitch in sight, high notes on top
    auto seen = [&](const pr::Note& n) { return n.s < x0 + span && n.s + n.l > x0; };
    std::set<int, std::greater<int>> ps;
    for (size_t i = 0; i < was.size(); ++i) if (seen(was[i]) && chosen[i]) ps.insert(was[i].p);
    for (size_t i = 0; i < now.size(); ++i) if (seen(now[i]) && chosenNow[i]) ps.insert(now[i].p);
    if (ps.empty()) {
      emptyLine(c, x, was.empty() ? "Draw or record some notes, then quantize them here" : "No notes in this stretch: drag or scroll along", bounds(), H / 2);
      return;
    }
    const float room = foot - top - 6, rh = std::min(16.f, room / ps.size()), y0 = top + 3 + (room - rh * ps.size()) / 2;
    std::map<int, float> row;
    for (int p : ps) row[p] = y0 + rh * (float)row.size();
    auto box = [&](const pr::Note& n) {
      const float a = xOf(n.s), y = row[n.p];
      return SkRect::MakeLTRB(a, y + 1, std::max(a + 3, xOf(n.s + n.l) - 1), y + std::max(2.5f, rh - 1));
    };
    c->save();
    c->clipRect(SkRect::MakeLTRB(2, 0, W - 2, H));
    const SkColor col = x.th.clipCol(fR->color);
    const bool pairs = now.size() >= was.size();  // glued notes have no single way from old to new
    for (size_t i = 0; i < now.size(); ++i) {
      if (!seen(now[i]) || !row.count(now[i].p)) continue;
      const SkRect r = box(now[i]);
      c->drawRoundRect(r, markCorner(2), markCorner(2), fillP(chosenNow[i] ? col : withAlpha(ink, 0.12f)));
    }
    for (size_t i = 0; i < was.size(); ++i) {
      if (!chosen[i] || !row.count(was[i].p)) continue;
      const bool in = seen(was[i]);
      if (in) {
        SkPaint p = lineP(withAlpha(ink, 0.62f), 1);
        p.setAntiAlias(true);
        c->drawRoundRect(box(was[i]).makeInset(0.5f, 0.5f), markCorner(2), markCorner(2), p);
      }
      if (!pairs) continue;
      if (i < full.size() && full.size() == was.size() && (in || seen(full[i]))) {  // where 100 % would put it
        const float fx = xOf(full[i].s), y = row[was[i].p];
        if (std::fabs(full[i].s - now[i].s) > 1e-4) c->drawRect(SkRect::MakeXYWH(fx, y, 2, rh), fillP(withAlpha(x.th.accent, 0.95f)));
      }
      const float a = xOf(was[i].s), b = xOf(now[i].s);
      if (std::fabs(a - b) < 1.2f || !(in || seen(now[i]))) continue;
      const float y = row[was[i].p] + rh / 2;
      const SkColor way = b < a ? pageC(kEarlier) : pageC(kLater);
      const float d = b < a ? 1.f : -1.f, head = std::min(4.f, std::fabs(a - b));
      c->drawRect(SkRect::MakeLTRB(std::min(a, b), y - 1, std::max(a, b), y + 1), fillP(way));
      SkPath t;
      t.moveTo(b, y); t.lineTo(b + d * head, y - 3.5f); t.lineTo(b + d * head, y + 3.5f); t.close();
      c->drawPath(t, fillP(way));
    }
    // loudness
    c->drawRect(SkRect::MakeXYWH(8, foot + 3, W - 16, 1), fillP(withAlpha(ink, 0.08f)));
    const float vh = end - foot - 5;
    for (size_t i = 0; i < now.size(); ++i) if (now[i].s >= x0 && now[i].s <= x0 + span && chosenNow[i])
      c->drawRect(SkRect::MakeXYWH(xOf(now[i].s), end - vh * float(now[i].v), 3, vh * float(now[i].v)), fillP(withAlpha(col, 0.85f)));
    if (pairs) for (size_t i = 0; i < was.size(); ++i) if (chosen[i] && std::fabs(was[i].v - now[i].v) > 0.004 && was[i].s >= x0 && was[i].s <= x0 + span)
      c->drawRect(SkRect::MakeXYWH(xOf(now[i].s) - 2, end - vh * float(was[i].v), 7, 1), fillP(withAlpha(ink, 0.7f)));
    c->restore();
  }

 private:
  static constexpr float kTop = 24;
  PianoRoll* fR;
  bool fSwing = false;
  long fK = 0, fHot = -1;
  float fP0 = -1;
  double fX0 = 0;
};

// what the window and its short version show in the picture
void picLines(QuantView* v, PianoRoll* R, const QuantEdit& E) {
  std::vector<pr::Note> ns = E.base;  // Auto looks at the played notes
  std::vector<int> ix;
  for (size_t i = 0; i < ns.size(); ++i) { ns[i].s = std::max(0.0, ns[i].s + ns[i].qo); if (E.chosen[i]) ix.push_back((int)i); }
  v->grid = pr::gridPoints(ns, ix, R->q, R->snapStep(), v->x0, v->x0 + v->span);
}

void picFill(QuantView* v, PianoRoll* R, const QuantEdit& E) {
  const pr::QOpts& q = R->q;
  v->was = E.base;
  for (auto& n : v->was) { n.s = std::max(0.0, n.s + n.qo); n.l = std::max(1 / 64.0, n.l + n.ql); }
  v->chosen = E.chosen;
  std::vector<char> s;
  v->now = E.result(E.str, s, E.timed);
  v->chosenNow = QuantEdit::mask(s, v->now.size());
  {
    pr::QOpts o = q;
    o.str = 100;
    o.hum = 0;
    s = E.baseSel;
    v->full = pr::quantizePanel(E.base, s, o, {}, true, R->snapStep());
  }
  v->step = pr::gridStep(q, R->snapStep());
  v->swing = q.sw;
  v->swings = q.src == 0 && !(q.mod == 'a' && q.g);
  v->stay = q.rg > 0 ? (int)std::lround(q.rg / 100.0 * v->step / 2 * 1000) : 0;
  picLines(v, R, E);
  v->invalidate();
}

// the picture shows the bar with the first of the notes it works on; fresh = a new clip, or the panel just opened
void picAim(QuantView* v, PianoRoll* R, const QuantEdit& E, bool fresh) {
  double lo = 1e9;
  bool seen = false;
  for (size_t i = 0; i < E.base.size(); ++i) if (E.chosen[i] && E.base[i].s + E.base[i].l > R->clipOff) {
    lo = std::min(lo, E.base[i].s);
    seen |= E.base[i].s >= v->x0 && E.base[i].s < v->x0 + v->span;
  }
  if (!fresh && seen) return;
  const double off = R->songOff();
  song::Song* S = R->screen()->song();
  double at = lo > 1e8 ? R->clipOff : std::max(lo, R->clipOff), bar = 4;
  if (S) { const auto p = S->sigs.pos(std::max(0.0, at + off) + 1e-6); at = p.start - off; bar = p.len > 0 ? p.len : 4; }
  v->show(at, fresh ? bar : v->span);
}

// ======================================================================= ready-made settings
struct Ready { const char *name, *tip; std::function<void(pr::QOpts&, pr::QLen&)> set; };
const std::vector<Ready>& ready() {
  using O = pr::QOpts;
  using L = pr::QLen;
  static const std::vector<Ready> r = {
      {"Exactly on the grid", "Every start on the line", [](O&, L&) {}},
      {"Tight, but alive", "Most of the way, notes that are close stay", [](O& o, L&) { o.str = 80; o.rg = 15; o.kf = 30; }},
      {"Halfway to the grid", "Half the way for every note", [](O& o, L&) { o.str = 50; }},
      {"Only the bad ones", "Fixes what is far off, leaves the rest", [](O& o, L&) { o.rg = 45; }},
      {"Keep my pocket", "Takes the wobble out, stays as early or late as you played", [](O& o, L&) { o.str = 90; o.kf = 100; }},
      {"Light swing", "", [](O& o, L&) { o.sw = 56; }},
      {"Heavy swing", "", [](O& o, L&) { o.sw = 64; }},
      {"Laid back", "A little behind the beat", [](O& o, L&) { o.push = 12; o.hum = 4; }},
      {"Pushing", "A little ahead of the beat", [](O& o, L&) { o.push = -8; o.hum = 3; }},
      {"Humanize", "Small random changes in timing and loudness", [](O& o, L& l) { o.hum = 8; l.loud = 15; }},
      {"Humanize more", "", [](O& o, L& l) { o.hum = 18; l.loud = 25; }},
      {"Legato line", "On the grid, each note reaches the next one", [](O&, L& l) { l.mode = L::Legato; }},
      {"Short and even", "On the grid, every note half a step", [](O&, L& l) { l.mode = L::One; l.scale = 50; }},
      {"Starts and ends", "Both on the grid", [](O&, L& l) { l.mode = L::Ends; }}};
  return r;
}

// ======================================================================= the panel
class QuantizeWindow : public Box {
 public:
  explicit QuantizeWindow(PianoRoll* r) : Box(Box::Panel, 6, true), fR(r), fE(r->quant()) {
    width(kW);
    padding(kPad).gap(7);
    // ---- what it goes to, ready-made settings
    View* top = add<View>();
    top->row().alignItems(1).gap(4);
    Button* pre = fPresets = top->add<Button>("Presets ▾");
    pre->tip = "Ready-made settings. They leave the grid as it is";
    pre->onClick = [this] { presets(); };
    for (int i = 0; i < 4; ++i) {
      Button* b = fSlot[i] = top->add<Button>(std::string(1, char('A' + i)), [this, i] { slot(i); });
      b->onRightClick = [this, i] { slotMenu(i); };
      b->width(24);
    }
    top->add<View>()->width(10);
    top->add<Label>("Quantize to", 1, Label::Lab);
    fSrc[0] = top->add<Button>("Grid", [this] { fR->q.src = 0; fE.moved(); });
    fSrc[1] = top->add<Button>("Groove", [this] {
      std::vector<MenuItem> items;
      for (size_t i = 0; i < pr::grooves().size(); ++i) {
        MenuItem m; m.label = std::string(pr::grooves()[i].name) + "  · " + pr::grooves()[i].kind; m.check = true;
        m.checked = fR->q.src == 1 && fR->q.gv == (int)i;
        m.run = [this, i] { fR->q.src = 1; fR->q.gv = (int)i; fE.moved(); };
        items.push_back(m);
      }
      menu(fSrc[1], items);
    })->drop();
    fSrc[1]->tip = "Starts go to a groove of the pool (swing, MPC, feel), lined up with the song's bars";
    fSrc[2] = top->add<Button>("Track", [this] {
      std::vector<MenuItem> items;
      for (auto& [id, name] : fR->hitTracks()) {
        MenuItem m; m.label = name; m.check = true; m.checked = fR->q.src == 2 && fR->q.tk == id;
        m.run = [this, id = id] { fR->q.src = 2; fR->q.tk = id; fE.moved(); };
        items.push_back(m);
      }
      if (items.empty()) { MenuItem m; m.label = "No other track with notes"; m.disabled = true; items.push_back(m); }
      menu(fSrc[2], items);
    })->drop();
    fSrc[2]->tip = "Starts go to the hits of another track's notes (a start with no hit within half a grid step uses the grid)";
    addWinTab(this, top, "Quantize", [this] { closeMe(); })->shut->tip = "Close. The notes stay as they are now";
    // ---- the picture
    fView = add<QuantView>(r);
    fView->onSwing = [this](int v, bool done) { fR->q.sw = v; fE.moved(done); };
    fView->onView = [this] { lines(); };
    // ---- strength
    Slider* s = fStrength = add<Slider>(kW - 2 * kPad);
    s->setLook(Slider::Flat, "Strength");
    s->tip = "How far every note goes from where it was played (0 %) to its place on the grid (100 %)";
    s->defaultValue = 0;
    s->onChange = [this](float f) { fE.setStrength((int)std::lround(f * 100), false); };
    s->onDone = [this] { fE.edit(true); };
    // ---- the grid
    View* g = add<View>();
    g->row().gap(3).alignItems(1);
    for (int v : {0, 4, 8, 16, 32, 64}) {
      Button* b = g->add<Button>(v ? "1/" + std::to_string(v) : "Snap", [this, v] { fR->q.g = v; fE.moved(); });
      b->tip = v ? "" : "The grid follows the note editor's Snap";
      b->padding(0, 2).width(v ? 41 : 44);
      fGrid.push_back({v, b});
    }
    g->add<View>()->width(8);
    for (auto [k, l, t] : std::vector<std::tuple<char, const char*, const char*>>{
             {'s', "Straight", ""}, {'t', "Triplet", "Three in the time of two"}, {'d', "Dotted", "One and a half times as long"}, {'5', "5-let", "Five in the time of four"},
             {'7', "7-let", "Seven in the time of four"}, {'a', "Auto", "Straight or triplet: every beat takes the one its notes lie closer to"}}) {
      Button* b = g->add<Button>(l, [this, k = k] { fR->q.mod = k; if (!fR->q.g) fR->q.g = pr::nearestGrid(fR->snapStep()); fE.moved(); });
      b->tip = t;
      b->padding(0, 2).width(k == 's' ? 64 : k == 't' || k == 'd' ? 58 : 46);
      fMod.push_back({k, b});
    }
    // ---- timing, feel, length
    View* cols = add<View>();
    cols->row().gap(kPad).alignItems(0);
    pr::QOpts& q = fR->q;
    View* a = column(cols, "Timing");
    slider(a, "Swing", 50, 75, " %", &q.sw, 50, true, "Every second grid line comes later: 50 % is straight, 67 % a triplet shuffle. Or drag the arrows in the picture");
    slider(a, "Earlier / later", -50, 50, " ms", &q.push, 0, true, "Everything a little ahead of the beat, or behind it");
    slider(a, "Leave close notes", 0, 90, " %", &q.rg, 0, true, "Notes this close to the grid stay where they are (the green zones in the picture)");
    slider(a, "Looser off-beats", 0, 100, " %", &q.ob, 0, true, "Notes between the beats move less");
    toggle(a, "Keep strums together", &q.ch, true, "Notes that start almost together move as one and keep their spread");
    fRec = a->add<TickLine>("Quantize while recording", [this] { fR->runCommand("rec.quantize"); refresh(); });
    fRec->tip = "New notes are quantized with these settings as you record them. Back to played undoes it";
    View* f = column(cols, "Feel");
    slider(f, "Keep my feel", 0, 100, " %", &q.kf, 0, true, "Keeps how early or late you play on average, and takes out the wobble");
    slider(f, "Random timing", 0, 40, " ms", &q.hum, 0, true, "Every note a little off its place, each one differently");
    slider(f, "Random loudness", 0, 50, " %", &fE.len.loud, 0, false, "Every note a little louder or softer");
    fAccents = slider(f, "Groove accents", 0, 100, " %", &fE.len.accents, 0, false, "The loud and soft hits of the groove. Pick one at Quantize to: Groove");
    fDice = f->add<Button>("Another random", [this] { ++fR->q.seed; fE.timed |= fR->q.hum > 0; fE.edit(true); });
    fDice->tip = "The same amount of random, other notes";
    View* l = column(cols, "Length");
    for (auto row : std::vector<std::vector<std::tuple<int, const char*, const char*>>>{
             {{pr::QLen::Keep, "Keep", "Lengths stay as they are"}, {pr::QLen::Ends, "To grid", "The ends go to the grid too"}, {pr::QLen::Legato, "Legato", "Each note reaches the next one"}},
             {{pr::QLen::Steps, "Whole steps", "Rounded to one, two, three... grid steps"}, {pr::QLen::One, "One step", "Every note one grid step long"}}}) {
      View* rw = l->add<View>();
      rw->row().gap(3);
      for (auto [m, name, tip] : row) {
        Button* b = rw->add<Button>(name, [this, m = m] { fE.len.mode = m; fE.edit(true); });
        b->tip = tip;
        b->grow();
        fMode.push_back({m, b});
      }
    }
    fPull = slider(l, "How far", 0, 100, " %", &fE.len.pull, 100, false, "How far the lengths go there");
    slider(l, "Length", 10, 200, " %", &fE.len.scale, 100, false, "Shorter or longer: 50 % is half, 200 % double");
    fGap = slider(l, "Gap", -50, 100, " ms", &fE.len.gap, 0, false, "Legato: the silence before the next note. Below 0 they overlap");
    View* t = l->add<View>();
    t->row().gap(10);
    toggle(t, "Chop", &fE.len.chop, false, "Cuts long notes into grid steps");
    toggle(t, "Glue", &fE.len.glue, false, "Touching notes of the same pitch become one");
    toggle(t, "No overlap", &fE.len.trim, false, "A note ends where the next one of the same pitch begins");
    // ---- what it did
    View* bt = add<View>();
    bt->row().gap(6).alignItems(1);
    fInfo = bt->add<Label>("", 1, Label::Mut);
    fInfo->oneLine();
    fInfo->grow();
    fInfo->shrink(1);
    fRevert = bt->add<Button>("Revert", [this] { fE.revert(); });
    fRevert->tip = "The notes go back to how they were when you opened this panel";
    fPlayed = bt->add<Button>("Back to played", [this] { fR->backToPlayed(); });
    fPlayed->tip = "Puts the notes back where they were played before they were quantized";
    Button* go = bt->add<Button>("Quantize", [this] { fE.all(); });
    go->tip = "All the way: 100 %, or the strength you used last";
    go->setOn(true);
    fE.rebase();
    fE.mark();
    aim(true);
    r->fQRefresh = [this](QuantEdit::Found f) { if (f == QuantEdit::Same) refresh(); else aim(f == QuantEdit::Clip); };
  }
  std::string describe() const override { return "quantize"; }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Enter) { fE.all(); return true; }
    if (e.down && e.key == Key::Escape) { closeMe(); return true; }
    return false;
  }

 private:
  struct SliderRow { Slider* s; int lo, hi; std::string unit; int* val; };
  View* column(View* to, const char* name) {
    View* c = to->add<View>();
    c->width(kCol).gap(4);
    c->add<Label>(name, 1, Label::Mut, 600);
    return c;
  }
  Slider* slider(View* to, const char* name, int lo, int hi, const char* unit, int* val, int rest, bool timing, const char* tip) {
    Slider* s = to->add<Slider>(kCol);
    s->setLook(Slider::Text, name);
    s->tip = tip;
    s->defaultValue = float(rest - lo) / float(hi - lo);
    s->bipolar = lo + hi == 0;
    s->format = [lo, hi, unit](float f) { return std::to_string(lo + (int)std::lround(f * float(hi - lo))) + unit; };  // what can be typed
    fSliders.push_back({s, lo, hi, unit, val});
    auto put = [val, lo, hi](float f) { *val = (int)std::lround(lo + f * (hi - lo)); };
    s->onChange = [this, put, timing](float f) { put(f); if (timing) fE.moved(false); else fE.edit(false); };
    s->onDone = [this] { fE.edit(true); };
    return s;
  }
  TickLine* toggle(View* to, const char* name, bool* val, bool timing, const char* tip) {
    TickLine* b = to->add<TickLine>(name);
    b->tip = tip;
    b->onClick = [this, val, timing] { *val = !*val; if (timing) fE.moved(); else fE.edit(true); };
    fToggles.push_back({b, val});
    return b;
  }
  void menu(Button* b, const std::vector<MenuItem>& items) { const SkRect r = b->winRect(); openMenu(*window(), items, {r.left(), r.bottom() + 2}); }
  void aim(bool fresh) { picAim(fView, fR, fE, fresh); refresh(); }

  // ---- presets and slots
  void presets() {
    std::vector<MenuItem> it;
    for (const Ready& p : ready()) {
      MenuItem m; m.label = p.name; m.sub = p.tip;
      m.run = [this, &p] {
        pr::QOpts o;  // plain settings on the grid in use
        o.g = fR->q.g; o.mod = fR->q.mod; o.seed = fR->q.seed; o.tk = fR->q.tk; o.gv = fR->q.gv; o.src = fR->q.src;
        pr::QLen l;
        p.set(o, l);
        fE.take(o, l);
      };
      it.push_back(m);
    }
    menu(fPresets, it);
  }
  void slot(int i) {
    if (fR->qSlots[i].empty()) { store(i); return; }
    pr::QOpts o = fR->q;
    pr::QLen l;
    PianoRoll::quantFrom(fR->qSlots[i], o, l);
    fE.take(o, l);
  }
  void store(int i) {
    pr::QOpts o = fR->q;
    if (fE.str > 0) o.str = fE.str;
    fR->qSlots[i] = PianoRoll::quantJson(o, fE.len);
    fR->settingsChanged();
    refresh();
    if (window()) window()->notify(std::string("These settings are now ") + char('A' + i) + ".", 1);
  }
  void slotMenu(int i) {
    MenuItem a, b;
    a.label = std::string("Keep these settings as ") + char('A' + i); a.run = [this, i] { store(i); };
    b.label = "Empty it"; b.disabled = fR->qSlots[i].empty(); b.run = [this, i] { fR->qSlots[i].clear(); fR->settingsChanged(); refresh(); };
    menu(fSlot[i], {a, b});
  }

  // ---- what is shown
  void lines() { picLines(fView, fR, fE); }
  void refresh() {
    const pr::QOpts& q = fR->q;
    fR->prepareQuantize();
    for (int i = 0; i < 3; ++i) fSrc[i]->setOn(q.src == i);
    fSrc[1]->setText(q.src == 1 ? std::string(pr::grooves()[std::clamp(q.gv, 0, (int)pr::grooves().size() - 1)].name) + " ▾" : "Groove ▾");
    std::string tk = "Track";
    if (q.src == 2) for (auto& [id, name] : fR->hitTracks()) if (id == q.tk) tk = utf8::cut(name, 16);
    fSrc[2]->setText(tk + " ▾");
    for (auto& [v, b] : fGrid) b->setOn(q.g == v);
    for (auto& [k, b] : fMod) b->setOn(q.g && q.mod == k);
    for (auto& r : fSliders) {
      r.s->setValue(float(*r.val - r.lo) / float(r.hi - r.lo));
      r.s->setRead((r.lo < 0 && *r.val > 0 ? "+" : "") + std::to_string(*r.val) + r.unit);
    }
    fStrength->setValue(fE.str / 100.f);
    fStrength->setRead(fE.str == 0 ? "0 %  as played" : std::to_string(fE.str) + " %");
    for (auto& [b, v] : fToggles) b->setOn(*v);
    for (auto& [m, b] : fMode) b->setOn(fE.len.mode == m);
    fAccents->setEnabled(q.src == 1);
    fPull->setEnabled(fE.len.mode != pr::QLen::Keep);
    fGap->setEnabled(fE.len.mode == pr::QLen::Legato);
    fDice->setEnabled(q.hum > 0 || fE.len.loud > 0);
    for (int i = 0; i < 4; ++i) {
      fSlot[i]->tip = std::string(fR->qSlots[i].empty() ? "Free. Click: keep these settings here" : "Your settings. Click: use them, right-click: change them");
      pr::QOpts o = q;
      if (fE.str > 0) o.str = fE.str;
      fSlot[i]->setOn(!fR->qSlots[i].empty() && fR->qSlots[i] == PianoRoll::quantJson(o, fE.len));
    }
    const auto& pref = fR->screen()->pref;
    fRec->setOn(pref && pref("midi.recQuantize") == "1");
    // the picture
    picFill(fView, fR, fE);
    const int n = (int)std::count(fE.chosen.begin(), fE.chosen.end(), 1);
    // in words
    int off = 0, played = 0;
    double farthest = 0;
    for (size_t i = 0; i < fE.base.size() && fView->full.size() == fE.base.size(); ++i) if (fView->chosen[i]) {
      const double d = std::fabs(fView->full[i].s - fView->was[i].s) * 60000 / q.bpm;
      if (d > 0.5) ++off;
      farthest = std::max(farthest, d);
      played += fE.base[i].qo != 0 || fE.base[i].ql != 0 || (fE.timed && fE.str > 0 && d > 0.5);
    }
    char t[200];
    const std::string who = (fR->selCount() ? "" : n == 1 ? "" : "All ") + std::to_string(n) + (fR->selCount() ? " selected" : "") + (n == 1 ? " note" : " notes");
    if (!n) std::snprintf(t, sizeof t, "No notes in this clip yet");
    else if (!off) std::snprintf(t, sizeof t, "%s, played exactly on it", who.c_str());
    else std::snprintf(t, sizeof t, "%s, %d played off the grid, up to %.0f ms", who.c_str(), off, farthest);
    fInfo->setText(t);
    fPlayed->setEnabled(played > 0);
    fRevert->setEnabled(fE.reverts());
  }
  void closeMe() {
    PianoRoll* r = fR;
    if (window()) window()->closeLayer(this);
    r->quantizeWindowClosed();
    r->canvas()->invalidate();
  }

  PianoRoll* fR;
  QuantEdit& fE;
  QuantView* fView = nullptr;
  std::vector<std::pair<int, Button*>> fGrid, fMode;
  std::vector<std::pair<char, Button*>> fMod;
  std::vector<SliderRow> fSliders;
  std::vector<std::pair<TickLine*, bool*>> fToggles;
  Slider *fStrength = nullptr, *fAccents = nullptr, *fPull = nullptr, *fGap = nullptr;
  Label* fInfo = nullptr;
  TickLine* fRec = nullptr;
  Button *fPlayed = nullptr, *fRevert = nullptr, *fPresets = nullptr, *fDice = nullptr, *fSlot[4] = {}, *fSrc[3] = {};
};

// ======================================================================= the short version
// Under the arrow of a Quantize key: the picture and the few settings used most. Window = all of it.
class QuantizeSheet : public Box {
 public:
  static constexpr float kWide = 340;
  explicit QuantizeSheet(PianoRoll* r) : Box(Box::Panel, 6, true), fR(r), fE(r->quant()) {
    width(kWide);
    padding(kPad).gap(7);
    View* top = add<View>();
    top->row().alignItems(1);
    top->height(WinTab::kH);
    WinTab* pill = addWinTab(this, top, "Quantize", [this] { closeMe(); });
    pill->shut->tip = "Close. The notes stay as they are now";
    pill->addTool({"Window", nullptr, [r] { r->openQuantize(); }, "All of it in a window: grids, grooves, another track's hits, feel, lengths, ready-made settings"})->cmd = "note.quantizeWindow";
    fView = add<QuantView>(r);
    fView->height(112);
    fView->onSwing = [this](int v, bool done) { fR->q.sw = v; fE.moved(done); };
    fView->onView = [this] { picLines(fView, fR, fE); };
    fStarts = slider("Starts", "How far every note goes from where it was played (0 %) to its place on the grid (100 %)", [this](float f) { fE.setStrength((int)std::lround(f * 100), false); });
    fEnds = slider("Ends", "How far the ends of the notes go to the grid. 0 % leaves the lengths alone", [this](float f) {
      const int v = (int)std::lround(f * 100);
      fE.len.mode = v ? pr::QLen::Ends : pr::QLen::Keep;
      fE.len.pull = v ? v : 100;
      fE.edit(false);
    });
    fHuman = slider("Humanize", "Every note a little off its place, each one differently", [this](float f) { fR->q.hum = (int)std::lround(f * 40); fE.moved(false); });
    fHuman->format = [](float f) { return std::to_string((int)std::lround(f * 40)) + " ms"; };
    View* row = add<View>();
    row->row().gap(4).alignItems(1);
    fStrum = row->add<TickLine>("Keep strum", [this] { fR->q.ch = !fR->q.ch; fE.moved(); });
    fStrum->tip = "Notes that start almost together move as one and keep their spread";
    row->add<View>()->grow();
    fPlayed = row->add<Button>("Back to played", [this] { fR->backToPlayed(); });
    fPlayed->tip = "Puts the notes back where they were played before they were quantized";
    fE.rebase();
    fE.mark();
    picAim(fView, fR, fE, true);
    refresh();
    r->fQRefresh = [this](QuantEdit::Found f) { if (f != QuantEdit::Same) picAim(fView, fR, fE, f == QuantEdit::Clip); refresh(); };
  }
  std::string describe() const override { return "quantize sheet"; }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Escape) { closeMe(); return true; }
    return false;
  }

 private:
  Slider* slider(const char* name, const char* t, std::function<void(float)> f) {
    Slider* s = add<Slider>(kWide - 2 * kPad);
    s->setLook(Slider::Flat, name);
    s->tip = t;
    s->defaultValue = 0;
    s->onChange = std::move(f);
    s->onDone = [this] { fE.edit(true); };
    return s;
  }
  void refresh() {
    fR->prepareQuantize();
    auto show = [](Slider* s, float v, const std::string& t) { s->setValue(v); s->setRead(t); };
    show(fStarts, fE.str / 100.f, std::to_string(fE.str) + " %");
    const int ends = fE.len.mode == pr::QLen::Ends ? fE.len.pull : 0;
    show(fEnds, ends / 100.f, std::to_string(ends) + " %");
    show(fHuman, fR->q.hum / 40.f, std::to_string(fR->q.hum) + " ms");
    fStrum->setOn(fR->q.ch);
    bool played = false;
    for (size_t i = 0; i < fE.base.size(); ++i) if (fE.chosen[i]) played |= fE.base[i].qo != 0 || fE.base[i].ql != 0;
    fPlayed->setEnabled(played || (fE.timed && fE.str > 0));
    picFill(fView, fR, fE);
  }
  void closeMe() {
    PianoRoll* r = fR;
    if (window()) window()->closeLayer(this);
    r->quantizeWindowClosed();
    r->canvas()->invalidate();
  }
  PianoRoll* fR;
  QuantEdit& fE;
  QuantView* fView;
  Slider *fStarts, *fEnds, *fHuman;
  TickLine* fStrum;
  Button* fPlayed;
};
}  // namespace

View* openQuantizeSheet(PianoRoll* r, const SkRect& by) {
  Window* w = r->window();
  if (!w) return nullptr;
  constexpr float kH = 282;
  const SkSize s = w->size();
  const float y = by.bottom() + 6 + kH <= s.height() ? by.bottom() + 6 : std::max(8.f, by.top() - 6 - kH);
  return w->openLayer(std::make_unique<QuantizeSheet>(r), {std::clamp(by.left() - 60, 8.f, std::max(8.f, s.width() - QuantizeSheet::kWide - 8)), y}, false, false);
}

// `by` = its button: the panel opens under it (docked: at the right, away from the clip's start), or right of it where there is no room below
View* openQuantizeWindow(PianoRoll* r, const SkRect& by) {
  Window* w = r->window();
  if (!w) return nullptr;
  auto v = std::make_unique<QuantizeWindow>(r);
  constexpr float kH = 482;
  const bool fits = by.bottom() + 8 + kH <= w->size().height();
  const float y = fits ? by.bottom() + 8 : std::max(30.f, w->size().height() - kH - 8);
  const float x = !r->inClip ? r->winRect().right() - kW - 8 : fits ? by.left() - 60 : by.right() + 8;  // its button stays in sight
  return w->openLayer(std::move(v), {std::clamp(x, 8.f, std::max(8.f, w->size().width() - kW - 8)), y}, false, false);
}

}  // namespace fn::ui
