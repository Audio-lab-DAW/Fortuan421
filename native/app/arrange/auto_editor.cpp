// Fortuan Native (stage 7b): the Automation editor window. See auto_editor.h.
#include "arrange/auto_editor.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <set>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "arrange/shapes_window.h"
#include "include/core/SkPath.h"
#include "core/ui/win_tab.h"
#include "song/shape.h"

namespace fn::ui {

namespace {
using song::Pt;
using Dots = std::vector<Pt>;
const char* kStep = "Automation editor";
constexpr double kJump = 1e-3;                 // beats between the two dots of a jump
constexpr SkColor kRangeCol = 0xff7cc4ff;      // the range on the lane

double laneDefault(const std::string& k) {
  auto ends = [&](const char* e) { size_t n = std::strlen(e); return k.size() >= n && k.compare(k.size() - n, n, e) == 0; };
  if (k == "vol" || ends(":vol")) return 0.75;
  if (k == "pan" || ends(":pan")) return 0.5;
  if (ends(":panr")) return 1;
  return k == "cut" ? 1 : 0;
}
Pt P(double b, double v, std::string s = "", double c = 0) { Pt p; p.b = b; p.v = v; p.s = std::move(s); p.c = c; return p; }

bool same(const Dots& a, const Dots& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); ++i)
    if (std::fabs(a[i].b - b[i].b) > 1e-6 || std::fabs(a[i].v - b[i].v) > 1e-6 || std::fabs(a[i].c - b[i].c) > 1e-6 || a[i].s != b[i].s) return false;
  return true;
}

// the line between p[i] and p[i + 1] as plain dots, both ends too
Dots plain(const Pt& a, const Pt& z, int n) {
  if (!a.s.empty()) return song::bake({a, z});
  Dots r;
  for (int k = 0; k <= n; ++k) r.push_back(P(a.b + (z.b - a.b) * k / n, a.v + (z.v - a.v) * song::segF((double)k / n, a)));
  return r;
}

// every shaped and bent line as straight pieces, none longer than `most`
Dots flat(const Dots& p, double most) {
  Dots r;
  for (size_t i = 0; i + 1 < p.size(); ++i) {
    Dots f = plain(p[i], p[i + 1], p[i].c != 0 ? 8 : 1);
    for (size_t k = 0; k + 1 < f.size(); ++k) {
      const int n = most > 0 ? std::clamp((int)std::ceil((f[k + 1].b - f[k].b) / most), 1, 256) : 1;
      for (int j = 0; j < n; ++j) r.push_back(P(f[k].b + (f[k + 1].b - f[k].b) * j / n, f[k].v + (f[k + 1].v - f[k].v) * j / n));
    }
  }
  if (!p.empty()) r.push_back(P(p.back().b, p.back().v));
  return r;
}

std::string pct(double v) { const int n = (int)std::lround(v * 100); return (n < 0 ? "\xE2\x88\x92" : n > 0 ? "+" : "") + std::to_string(std::abs(n)) + " %"; }
}  // namespace

// ============================================================================================ the graph
// the range's dots, big: drag a dot, click to add, double-click or right-click to delete, drag a diamond to bend its line
class AutoGraph : public View {
 public:
  explicit AutoGraph(AutoEditor* e) : fE(e) { cursor = Cursor::Pen; height(170); alignSelf(3); }
  double a() const { return fE->r0; }
  double b() const { return std::max(fE->r0 + 1e-6, fE->r1); }
  float xOf(double t) const { return 8 + float((t - a()) / (b() - a())) * (bounds().width() - 16); }
  double tOf(float x) const { return a() + (x - 8) / std::max(1.f, bounds().width() - 16) * (b() - a()); }
  float yOf(double v) const { return 8 + float(1 - v) * (bounds().height() - 16); }
  double vOf(float y) const { return std::clamp(1.0 - (y - 8) / std::max(1.f, bounds().height() - 16), 0.0, 1.0); }

  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect r = bounds();
    c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(6), ctlCorner(6)), fillP(wellBody(th.chrome)));
    for (int k = 1; k < 4; ++k) c->drawLine(r.left(), yOf(k / 4.0), r.right(), yOf(k / 4.0), lineP(withAlpha(th.line, 0.5f)));
    song::Song* S = fE->fS->song();
    if (!S) return;
    // bar lines, at least 24 points apart
    const double bar = std::max(0.25, S->sigs.pos(a()).len);
    double step = bar;
    while (step / (b() - a()) * r.width() < 24) step *= 2;
    for (double t = S->sigs.pos(a()).start; t < b(); t += step) if (t > a()) c->drawLine(xOf(t), r.top(), xOf(t), r.bottom(), lineP(withAlpha(th.line, 0.35f)));
    bool any = false;
    const int ti = fE->track(), li = fE->lane();
    const SkColor ink = ti < 0 || li < 0 ? th.accent : fE->fS->timeline()->hand().colour(S->tracks[ti].id, S->tracks[ti].lanes[li].key);
    c->save();
    c->clipRect(r);
    for (const AutoEditor::Part& q : fE->parts()) {
      const Dots& p = fE->now(q.clip);
      if (p.empty()) continue;
      any = true;
      const double A = std::max(a(), q.at), B = std::min(b(), q.end);
      SkPath path;
      const int n = std::max(2, (int)(xOf(B) - xOf(A)));
      size_t i = 1;
      for (int k = 0; k <= n; ++k) {
        const double t = A + (B - A) * k / n - q.at;
        while (i < p.size() && p[i].b < t) ++i;
        const double v = t <= p[0].b ? p[0].v : i >= p.size() ? p.back().v : p[i - 1].v + (p[i].v - p[i - 1].v) * song::segF((t - p[i - 1].b) / std::max(1e-9, p[i].b - p[i - 1].b), p[i - 1]);
        if (k) path.lineTo(xOf(t + q.at), yOf(v)); else path.moveTo(xOf(t + q.at), yOf(v));
      }
      hairPath(c, path, ink);
      for (size_t k = 0; k < p.size(); ++k) {
        const double t = q.at + p[k].b;
        if (t < A - 1e-6 || t > B + 1e-6) continue;
        const bool held = fPart == q.clip && fDot == (int)k && !fBend;
        c->drawCircle(xOf(t), yOf(p[k].v), held ? 4.5f : 3.5f, fillP(held ? pageC(0xffffffff) : ink));
        SkPoint m;
        if (!diamond(q, p, k, m)) continue;
        const float s = fPart == q.clip && fDot == (int)k && fBend ? 5 : 3.5f;
        SkPath d;
        d.moveTo(m.x(), m.y() - s); d.lineTo(m.x() + s, m.y()); d.lineTo(m.x(), m.y() + s); d.lineTo(m.x() - s, m.y()); d.close();
        c->drawPath(d, fillP(wellBody(th.chrome)));
        SkPaint o = lineP(th.lab, 1.2f);
        o.setAntiAlias(true);
        c->drawPath(d, o);
      }
    }
    c->restore();
    if (!any) textAt(c, x, "Click to add dots, or pick a shape below", 16, r.centerY() + 4, 11, th.mut);
  }

  bool pointer(const PointerEvent& e, SkPoint q) override {
    if (e.kind == PointerEvent::Down && (e.button == 0 || e.button == 1)) {
      take(q);
      if (e.button == 1 || e.clicks >= 2) {
        if (fDot >= 0) {
          Dots p = fE->now(fPart);
          if (fBend) p[(size_t)fDot].c = 0; else p.erase(p.begin() + fDot);
          const std::string part = fPart;
          fDot = -1;
          fE->setBase(part, std::move(p), "");
        }
        return true;
      }
      if (fDot < 0) {  // a new dot, then drag it
        const double t = std::clamp(tOf(q.x()), a(), b());
        for (const AutoEditor::Part& k : fE->parts()) {
          if (t < k.at - 1e-9 || t > k.end + 1e-9) continue;
          Dots p = fE->now(k.clip);
          const Pt d = P(t - k.at, vOf(q.y()));
          fDot = int(std::upper_bound(p.begin(), p.end(), d.b, [](double z, const Pt& o) { return z < o.b; }) - p.begin());
          p.insert(p.begin() + fDot, d);
          fPart = k.clip;
          fAt = k.at;
          fE->setBase(k.clip, std::move(p), "graph");
          break;
        }
      }
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fDot >= 0 && window() && window()->captured() == this) {
      Dots p = fE->now(fPart);
      const size_t i = (size_t)fDot;
      if (i >= p.size()) return true;
      if (fBend) {
        if (i + 1 >= p.size()) return true;
        const double d = p[i + 1].v - p[i].v;
        p[i].c = std::fabs(d) < 1e-6 ? 0 : song::bendFor((vOf(q.y()) - p[i].v) / d);
      } else {
        const double lo = i > 0 ? std::max(p[i - 1].b, a() - fAt) : a() - fAt, hi = i + 1 < p.size() ? std::min(p[i + 1].b, b() - fAt) : b() - fAt;
        p[i].b = std::clamp(tOf(q.x()) - fAt, std::min(lo, hi), hi);
        p[i].v = vOf(q.y());
      }
      fE->setBase(fPart, std::move(p), "graph");
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      if (fDot >= 0) fE->settle();
      fDot = -1;
      invalidate();
      return true;
    }
    return false;
  }

 private:
  // the middle of the line after dot k; false = too short, shaped or level
  bool diamond(const AutoEditor::Part& q, const Dots& p, size_t k, SkPoint& m) const {
    if (k + 1 >= p.size() || !p[k].s.empty() || std::fabs(p[k + 1].v - p[k].v) < 0.01) return false;
    const double t0 = q.at + p[k].b, t1 = q.at + p[k + 1].b;
    if (t0 < a() - 1e-6 || t1 > b() + 1e-6 || xOf(t1) - xOf(t0) < 26) return false;
    m = {xOf((t0 + t1) / 2), yOf(p[k].v + (p[k + 1].v - p[k].v) * song::segF(0.5, p[k]))};
    return true;
  }
  void take(SkPoint at) {
    fDot = -1;
    float best = 7;
    for (const AutoEditor::Part& q : fE->parts()) {
      const Dots& p = fE->now(q.clip);
      for (int pass = 0; pass < 2; ++pass)  // a dot before a diamond
        for (size_t k = 0; k < p.size() && !(pass && fDot >= 0 && !fBend); ++k) {
          SkPoint m{xOf(q.at + p[k].b), yOf(p[k].v)};
          if (q.at + p[k].b < a() - 1e-6 || q.at + p[k].b > b() + 1e-6) continue;
          if (pass && !diamond(q, p, k, m)) continue;
          const float d = std::max(std::fabs(m.x() - at.x()), std::fabs(m.y() - at.y()));
          if (d < best) { best = d; fDot = (int)k; fBend = pass; fPart = q.clip; fAt = q.at; }
        }
    }
    if (fDot < 0) fBend = false;
  }
  AutoEditor* fE;
  std::string fPart;
  double fAt = 0;
  int fDot = -1;
  bool fBend = false;
};

// ============================================================================================ the bend box
// up / down = how much, left / right = where its peak is; a double-click puts it back in the middle
class BendPad : public View {
 public:
  explicit BendPad(AutoEditor* e) : fE(e) { width(150).height(96); cursor = Cursor::Move; tip = "Up and down: how much the line bends. Left and right: where the bend sits. Double-click: no bend"; }
  bool canFocus() const override { return true; }
  std::string describe() const override { return "Bend box"; }
  float px() const { return 8 + float(fE->bendAt + 1) / 2 * (bounds().width() - 16); }
  float py() const { return 8 + float(1 - fE->bend) / 2 * (bounds().height() - 16); }
  static double weight(double u, double at, double focus) {  // 0..1: how much of the bend is felt at u (0..1 of the range)
    const double c = std::clamp(.5 + at * .4, .1, .9), w = std::clamp(1 - focus * .95, .05, 1.0), lo = c - w * c, hi = c + w * (1 - c);
    if (u <= lo || u >= hi) return 0;
    return std::sin(3.14159265358979 * (u <= c ? .5 * (u - lo) / (c - lo) : .5 + .5 * (u - c) / (hi - c)));
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    const SkRect r = bounds();
    c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(6), ctlCorner(6)), fillP(wellBody(th.chrome)));
    SkPaint o = lineP(th.line);
    o.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(6), ctlCorner(6)), o);
    const SkPaint g = lineP(withAlpha(th.line, 0.6f));
    c->drawLine(r.centerX(), r.top() + 1, r.centerX(), r.bottom() - 1, g);
    c->drawLine(r.left() + 1, r.centerY(), r.right() - 1, r.centerY(), g);
    SkPath p;
    for (int i = 0; i <= 60; ++i) {  // the arch it makes of a level line
      const float X = 8 + (r.width() - 16) * i / 60, Y = 8 + float(1 - fE->bend * weight(i / 60.0, fE->bendAt, fE->narrow)) / 2 * (r.height() - 16);
      if (i) p.lineTo(X, Y); else p.moveTo(X, Y);
    }
    SkPaint ln = lineP(withAlpha(th.accent, 0.7f), 1.5f);
    ln.setAntiAlias(true);
    c->drawPath(p, ln);
    c->drawCircle(px(), py(), 6, fillP(hovered() || fHeld ? 0xffffffff : mix(0xffffffff, th.lab, 0.6f)));
    SkPaint e = lineP(th.btnEdge);
    e.setAntiAlias(true);
    c->drawCircle(px(), py(), 6, e);
  }
  bool pointer(const PointerEvent& e, SkPoint q) override {
    auto set = [&] {
      auto near0 = [](double v) { return std::fabs(v) < 0.04 ? 0 : v; };  // the middle holds a little
      fE->bendAt = near0(std::clamp((q.x() - 8) / (bounds().width() - 16) * 2 - 1.0, -1.0, 1.0));
      fE->bend = near0(std::clamp(1.0 - (q.y() - 8) / (bounds().height() - 16) * 2, -1.0, 1.0));
      invalidate();
      fE->run("bend", false);
    };
    if (e.kind == PointerEvent::Down && e.button == 0) {
      if (e.clicks >= 2) { fE->bend = fE->bendAt = 0; invalidate(); fE->run("bend", false); fE->settle(); fHeld = false; return true; }
      fHeld = true;
      fDown = q;
      fMoved = false;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fHeld) { if (fMoved || std::hypot(q.x() - fDown.x(), q.y() - fDown.y()) > 2) { fMoved = true; set(); } return true; }
    if (e.kind == PointerEvent::Up && fHeld) {
      if (!fMoved) set();
      fHeld = false;
      invalidate();
      fE->settle();
      return true;
    }
    return false;
  }
  bool key(const KeyEvent& e) override {
    const double d = e.mods & kShift ? 0.01 : 0.05;
    if (e.mods & (kPrimary | kAlt)) return false;
    if (e.key == Key::Up) fE->bend = std::min(1.0, fE->bend + d);
    else if (e.key == Key::Down) fE->bend = std::max(-1.0, fE->bend - d);
    else if (e.key == Key::Left) fE->bendAt = std::max(-1.0, fE->bendAt - d);
    else if (e.key == Key::Right) fE->bendAt = std::min(1.0, fE->bendAt + d);
    else return false;
    invalidate();
    fE->run("bend", true);
    return true;
  }

 private:
  AutoEditor* fE;
  bool fHeld = false, fMoved = false;
  SkPoint fDown{};
};

// ============================================================================================ the window

Slider* AutoEditor::slider(View* row, const char* name, const char* tip, double* v, double lo, double hi, double rest, const char* tag) {
  row->add<Label>(name, 2, Label::Lab)->oneLine();
  Slider* s = row->add<Slider>(130);
  s->tip = tip;
  s->number = true;
  s->bipolar = lo < 0;
  s->defaultValue = float((rest - lo) / (hi - lo));
  s->setValue(s->defaultValue);
  s->onChange = [this, s, v, lo, hi, tag](float q) {
    const double u = lo + (hi - lo) * q;
    *v = std::fabs(u) < (hi - lo) * 0.0025 ? 0 : u;
    if (fPad) fPad->invalidate();
    run(tag, !s->dragging());
  };
  s->onDone = [this] { settle(); };
  fKnobs.push_back({s, v, lo, hi});
  return s;
}

AutoEditor::AutoEditor(ArrangeScreen* s, int track, int lane, const std::string& clipId) : Box(Box::Panel2, 8, true), fS(s), fClip(clipId) {
  width(664).padding(16).gap(10);
  outset = 12;
  stays = true;  // Escape is Cancel here, not a plain close
  winId = "Automation editor";
  song::Song* S = s->song();
  fTrack = S->tracks[track].id;
  fKey = S->tracks[track].lanes[lane].key;
  fParam = S->tracks[track].lanes[lane].param;

  View* head = add<View>();
  head->row().alignItems(1).gap(8);
  fWhat = head->add<Label>("", 2, Label::Lab);
  fWhat->oneLine();
  fWhat->grow();
  fInfo = head->add<Label>("", 1, Label::Mut);
  fInfo->oneLine();
  fUndo = head->add<Button>("Undo", [this] { fS->undo(); });
  fUndo->tip = "One step back in this window";
  fRedo = head->add<Button>("Redo", [this] { fS->redo(); });
  fRedo->tip = "One step forward again";
  addWinTab(this, head, "Automation");  // its name, the window menu and X, in the corner

  // the range
  View* rg = add<View>();
  rg->row().wrap().alignItems(1).gap(6);
  rg->add<Label>("Range", 2, Label::Lab, 600)->oneLine();
  for (auto [r, l, t] : std::vector<std::tuple<Range, const char*, const char*>>{
           {Range::Selection, "Selection", "The time range selected in the arrangement"},
           {Range::Dots, "Selected dots", "From the first to the last dot that was selected"},
           {Range::Clip, "Clip", "The selected clip; click another clip and the window follows"},
           {Range::Loop, "Loop", "The loop"},
           {Range::Lane, "Whole lane", "All of it, across every clip"},
           {Range::Bars, "From playhead", "Some bars from the playhead on; it goes along while the song plays"}}) {
    Button* b = rg->add<Button>(l, [this, r = r] { if (setRange(r)) run("", true); });
    b->tip = t;
    fRangeBtns.push_back({r, b});
  }
  fBarsBtn = rg->add<Button>("", [this] {
    std::vector<MenuItem> m;
    for (int n : {1, 2, 3, 4, 6, 8, 12, 16, 24, 32}) {
      MenuItem i;
      i.label = std::to_string(n) + (n == 1 ? " bar" : " bars");
      i.check = true;
      i.checked = n == fBars;
      i.run = [this, n] { setBars(n); };
      m.push_back(std::move(i));
    }
    const SkRect w = fBarsBtn->winRect();
    openMenu(*window(), std::move(m), {w.left(), w.bottom() + 2});
  });
  fBarsBtn->tip = "How many bars from the playhead";

  fGraph = add<AutoGraph>(this);

  // shape generator
  View* g = add<View>();
  g->row().wrap().alignItems(1).gap(6);
  g->add<Label>("Shape", 2, Label::Lab, 600)->oneLine();
  for (const AutoShape& a : autoShapes()) {
    if (!a.button) continue;
    std::string gid = a.id;
    Button* b = g->add<Button>(a.name, [this, gid] { pickShape(gen == gid ? "" : gid); });
    b->tip = "Fills the range with this shape; click again to take it away";
    fGenBtns.push_back({gid, b});
  }
  fDice = g->add<Button>("New random", [this] { ++seed; run("", true); });
  fDice->tip = "Another random pattern";
  g->add<Button>("Load\xE2\x80\xA6", [this] { openShapes(false); })->tip = "Your saved shapes, the standard ones and some extra ones";
  g->add<Button>("Save\xE2\x80\xA6", [this] { openShapes(true); })->tip = "Keep what is in the range as a shape of your own";
  auto line = [](View* to) { View* r = to->add<View>(); r->row().alignItems(1).gap(8); return r; };
  // Length: bars from the playhead
  View* g1 = line(this);
  g1->gap(6);
  g1->add<Label>("Length", 2, Label::Lab)->oneLine();
  for (int n : {1, 2, 3, 4, 8, 16}) {
    Button* b = g1->add<Button>(std::to_string(n), [this, n] { setBars(n); });
    b->tip = std::to_string(n) + (n == 1 ? " bar" : " bars") + " from the playhead";
    fLenBtns.push_back({n, b});
  }
  fLen = g1->add<NumberField>(fBars, 1, 64, "bars", 0);
  fLen->step = 1;
  fLen->onChange = [this](double v) { setBars((int)std::lround(v)); };
  // Cycles: how many in the range, per bar or per second
  View* g2 = line(this);
  g2->gap(6);
  g2->add<Label>("Cycles", 2, Label::Lab)->oneLine();
  auto field = [&](double mn, double mx, int dec, double step) {
    NumberField* f = g2->add<NumberField>(cycles, mn, mx, "", dec);
    f->step = step;
    f->onChange = [this](double v) { cycles = v; run("cycles", true); };
    return f;
  };
  fCycles = field(1, 64, 0, 1);
  fRate = field(0.05, 64, 2, 0.25);
  const char* un[3] = {"In the range", "Per bar", "Hz"};
  for (int u = 0; u < 3; ++u) {
    fUnits[u] = g2->add<Button>(un[u], [this, u] { setUnit(u); });
    fUnits[u]->tip = u == 0 ? "So many cycles fill the range" : u == 1 ? "So many cycles in every bar" : "So many cycles in a second";
  }
  for (auto [v, l] : std::vector<std::pair<double, const char*>>{{.25, "1/4"}, {.5, "1/2"}, {1, "1"}, {2, "2"}, {4, "4"}, {8, "8"}, {16, "16"}}) {
    Button* b = g2->add<Button>(l, [this, v = v] { unit = PerBar; cycles = v; show(); run("", true); });
    b->tip = std::string(l) + " per bar";
    fRates.push_back({v, b});
  }
  View* g3 = line(this);
  fLo = slider(g3, "Low", "The shape's lowest value", &lo, 0, 1, 0, "low");
  fHi = slider(g3, "High", "The shape's highest value", &hi, 0, 1, 1, "high");
  View* g4 = line(this);
  fSpeed = slider(g4, "Speed ramp", "Right: the cycles start fast and slow down. Left: they start slow and get faster", &speed, -1, 1, 0, "speed");
  fCurve = slider(g4, "Curve", "Bends the lines of the shape", &curve, -1, 1, 0, "curve");
  for (View* r : {g3, g4}) for (size_t i = 0; i < r->children().size(); i += 2) r->children()[i]->width(74);

  // the tools: two columns of sliders, the bend box on the right
  View* tools = add<View>();
  tools->row().gap(20);
  View* left = tools->add<View>();
  left->grow().gap(10);
  View* r1v = line(left);
  Slider* ph = slider(r1v, "Phase", "The dots slide along the range and come back in on the other side. 360\xC2\xB0 is one bar", &phase, -180, 180, 0, "phase");
  ph->format = [](float v) { const int d = (int)std::lround(v * 360 - 180); return (d < 0 ? "\xE2\x88\x92" : d > 0 ? "+" : "") + std::to_string(std::abs(d)) + "\xC2\xB0"; };
  slider(r1v, "Shift dots", "Moves the dots gradually to the left or the right; the ends of the range stay", &shift, -1, 1, 0, "shift");
  View* r2v = line(left);
  slider(r2v, "Scale", "Bigger or smaller moves", &scale, -1, 1, 0, "scale");
  slider(r2v, "Offset", "All of it up or down", &offset, -0.5, 0.5, 0, "offset");
  View* r3v = line(left);
  slider(r3v, "Ramp", "Tilts the line: up at the end, or up at the start", &ramp, -1, 1, 0, "ramp");
  slider(r3v, "Simplify", "Fewer dots for the same line", &simplify, 0, 1, 0, "simplify");
  for (Knob& k : fKnobs) if (k.lo < 0 && k.v != &phase) k.s->format = [k](float v) { return pct(k.lo + (k.hi - k.lo) * v); };
  // the names in front of the sliders stand under each other
  for (View* r : {r1v, r2v, r3v}) for (size_t i = 0; i < r->children().size(); i += 2) r->children()[i]->width(i ? 66 : 44);
  View* r4v = line(left);
  fFlipBtn = r4v->add<Button>("Flip", [this] { flip = !flip; show(); run("", true); });
  fFlipBtn->tip = "Upside down";
  fRevBtn = r4v->add<Button>("Reverse", [this] { reverse = !reverse; show(); run("", true); });
  fRevBtn->tip = "Back to front";
  View* right = tools->add<View>();
  right->gap(8);
  View* pr = line(right);
  pr->alignItems(0);
  pr->add<Label>("Bend", 2, Label::Lab)->oneLine();
  fPad = pr->add<BendPad>(this);
  View* fr = line(right);
  Slider* fo = slider(fr, "Focus", "How narrow the bend is: from the whole range to one small place", &narrow, 0, 1, 0, "focus");
  fo->width(150);
  for (View* r : {pr, fr}) r->children()[0]->width(38);

  View* foot = add<View>();
  foot->row().alignItems(1).gap(8);
  fResetBtn = foot->add<Button>("Reset", [this] { reset(); });
  fResetBtn->tip = "The lane as it was when this window opened, every control back";
  fBackBtn = foot->add<Button>("", [this] { goBack(); });
  fBackBtn->tip = "Back to the clip you left, with the changes you made there";
  foot->add<View>()->grow();
  if (fParam) {
    foot->add<Label>("Simplify recordings", 2, Label::Lab)->oneLine();
    fRecSimp = foot->add<Toggle>(s->autoSimplify, [this](bool on) { fS->autoSimplify = on; if (fS->onAutoPrefs) fS->onAutoPrefs(); });
    fRecSimp->tip = "Fewer dots and bent lines after you record a knob";
  }
  foot->add<Button>("Cancel", [this] { finish(false); });
  foot->add<Button>("Apply", [this] { finish(true); })->setOn(true);

  // where to start: what is selected, else the clip, else the whole lane
  const LaneHand& h = s->timeline()->hand();
  if (const std::vector<int> d = h.dots(); d.size() > 1 && h.dotLine().track == fTrack && h.dotLine().key == fKey && h.dotLine().clip == (fParam ? "" : fClip)) {
    int ti, ci;
    const double at = !fParam && S->findClip(fClip, ti, ci) ? S->tracks[ti].clips[ci].start : 0;
    if (const Dots* p = h.points(h.dotLine())) { fDotsA = at + (*p)[(size_t)d.front()].b; fDotsB = at + (*p)[(size_t)d.back()].b; }
  }
  const bool sel = std::any_of(S->tracks[track].clips.begin(), S->tracks[track].clips.end(), [&](const song::Clip& c) { return s->sel.count(c.id); });
  if (fParam) for (const song::Clip& c : S->tracks[track].clips) if (s->sel.count(c.id)) { fClip = c.id; break; }
  std::vector<Range> order = {Range::Dots, Range::Selection};
  if (!fParam || sel) order.push_back(Range::Clip);
  for (Range r : {Range::Lane, Range::Loop, Range::Bars}) order.push_back(r);
  for (Range r : order) if (setRange(r)) break;
  fSteps = {step()};
  show();
}

AutoEditor::~AutoEditor() {
  if (View::alive(fLib)) { View* v = fLib; fLib = nullptr; if (v->window()) v->window()->closeLayer(v); }
  if (View::alive(fS) && fS->autoEd == this) fS->autoEd = nullptr;
}

// ============================================================================================ what it works on

int AutoEditor::track() const { return fS->song() ? fS->song()->trackIndex(fTrack) : -1; }
int AutoEditor::lane() const {
  const int t = track();
  if (t < 0) return -1;
  const auto& L = fS->song()->tracks[t].lanes;
  for (size_t i = 0; i < L.size(); ++i) if (L[i].key == fKey) return (int)i;
  return -1;
}
const Dots& AutoEditor::now(const std::string& clip) const {
  static const Dots none;
  const Dots* p = fS->song() ? fS->song()->lanePoints(track(), fKey, clip) : nullptr;
  return p ? *p : none;
}
// the dots the pipeline starts from; what a clip had is noted the first time it comes under the range
Dots& AutoEditor::base(const std::string& clip) {
  auto it = fBase.find(clip);
  if (it != fBase.end()) return it->second;
  fOrig.emplace(clip, now(clip));
  return fBase.emplace(clip, now(clip)).first->second;
}

std::vector<AutoEditor::Part> AutoEditor::parts() const {
  if (fParam) return {{"", 0, 1e12}};
  std::vector<Part> r;
  const int t = track();
  if (t < 0) return r;
  for (const song::Clip& c : fS->song()->tracks[t].clips)
    if (c.start < r1 - 1e-6 && c.start + c.len > r0 + 1e-6) r.push_back({c.id, c.start, c.start + c.len});
  std::sort(r.begin(), r.end(), [](const Part& a, const Part& b) { return a.at < b.at; });
  return r;
}

bool AutoEditor::rangeOf(Range r, double& a, double& b) const {
  song::Song* S = fS->song();
  const int t = track();
  if (!S || t < 0) return false;
  const std::vector<song::Clip>& C = S->tracks[t].clips;
  switch (r) {
    case Range::Free: a = r0; b = r1; return true;
    case Range::Selection: if (!fS->timeRange(a, b)) return false; break;
    case Range::Dots: a = fDotsA; b = fDotsB; break;
    case Range::Loop: if (!S->loopOn) return false; a = S->loopA; b = S->loopB; break;
    case Range::Bars: {
      a = std::max(0.0, fS->beatNow());
      b = a;
      for (int i = 0; i < fBars; ++i) b += S->sigs.pos(b + 1e-6).len;
      return true;
    }
    case Range::Lane:
      if (fParam) {
        const Dots& p = now("");
        if (p.size() < 2) return false;
        a = p.front().b;
        b = p.back().b;
      } else {
        if (C.empty()) return false;
        a = 1e12;
        b = 0;
        for (const song::Clip& c : C) { a = std::min(a, c.start); b = std::max(b, c.start + c.len); }
      }
      break;
    case Range::Clip: {
      const song::Clip* k = nullptr;
      for (const song::Clip& c : C) if (c.id == fClip) k = &c;
      if (!k && fParam) {  // none was clicked: the one under the playhead, else the first
        for (const song::Clip& c : C) if (fS->beatNow() >= c.start && fS->beatNow() < c.start + c.len) k = &c;
        if (!k && !C.empty()) k = &C.front();
      }
      if (!k) return false;
      a = k->start;
      b = k->start + k->len;
      break;
    }
  }
  return b > a + 1e-6;
}

bool AutoEditor::setRange(Range r) {
  double a, b;
  if (!rangeOf(r, a, b)) return false;
  fRange = r;
  moveRange(a, b);
  showRange();
  return true;
}
void AutoEditor::moveRange(double a, double b) {
  redrawLane();
  r0 = a;
  r1 = b;
  redrawLane();
  if (fGraph) fGraph->invalidate();
}
void AutoEditor::setBars(int n) {
  fBars = std::clamp(n, 1, 64);
  setRange(Range::Bars);
  run("", true);
}

// ============================================================================================ the pipeline

Dots AutoEditor::pipeline(Dots mid, double a, double b) const {
  const double len = b - a;
  if (!gen.empty()) mid = autoGenerate(*this, a, b, cycleCount(a, b));
  if (mid.empty()) return mid;
  if (phase != 0) {
    const double bar = std::max(0.25, fS->song()->sigs.pos(a).len), by = std::fmod(std::fmod(phase / 360 * bar, len) + len, len);
    if (by > 1e-6 && by < len - 1e-6) {
      Dots tail = autoSlice(mid, b - by, b), front = autoSlice(mid, a, b - by);
      for (Pt& p : tail) p.b -= len - by;
      for (Pt& p : front) p.b += by;
      if (std::fabs(tail.back().v - front.front().v) < 1e-6) tail.pop_back();
      else front.front().b += std::min(kJump, front.size() > 1 ? (front[1].b - front[0].b) / 2 : kJump);
      tail.insert(tail.end(), front.begin(), front.end());
      mid = std::move(tail);
    }
  }
  if (shift != 0) {
    const double pw = std::pow(2, -shift * 100 / 70);
    for (Pt& p : mid) p.b = a + len * std::pow(std::clamp((p.b - a) / len, 0.0, 1.0), pw);
  }
  auto middle = [&] {
    double mn = 1, mx = 0;
    for (const Pt& p : mid) { mn = std::min(mn, p.v); mx = std::max(mx, p.v); }
    return (mn + mx) / 2;
  };
  if (scale != 0) { const double m = middle(); for (Pt& p : mid) p.v = m + (p.v - m) * (1 + scale); }
  for (Pt& p : mid) p.v = std::clamp(p.v + offset, 0.0, 1.0);
  if (ramp != 0 || bend != 0) {
    const size_t was = mid.size();
    mid = flat(mid, bend != 0 ? len / 64 : 0);
    for (Pt& p : mid) {
      const double u = (p.b - a) / len;
      p.v = std::clamp(p.v + ramp * 2 * (u - .5), 0.0, 1.0);
      const double k = bend * BendPad::weight(u, bendAt, narrow);
      p.v += k >= 0 ? (1 - p.v) * k : p.v * k;
    }
    if (mid.size() > was) mid = song::fitPts(mid, a, b, 0.003);
  }
  if (flip) { const double m = middle(); for (Pt& p : mid) p.v = std::clamp(2 * m - p.v, 0.0, 1.0); }
  if (reverse) {
    Dots r(mid.rbegin(), mid.rend());
    for (Pt& x : r) x.b = a + b - x.b;
    // a segment's shape sits on its first dot: after the turn that is the dot at its other end
    for (size_t k = 0; k + 1 < r.size(); ++k) { const Pt& o = mid[mid.size() - 2 - k]; r[k].s = o.s; r[k].c = -o.c; }
    r.back().s.clear();
    r.back().c = 0;
    // a hold keeps the value of its first dot, which is the later one now: two dots instead
    Dots h;
    for (size_t k = 0; k < r.size(); ++k) {
      if (r[k].s != "h" || k + 1 >= r.size()) { h.push_back(r[k]); continue; }
      Pt q = r[k];
      const double v = r[k + 1].v, e = std::min(kJump, (r[k + 1].b - q.b) / 4);
      q.s.clear();
      if (std::fabs(v - q.v) < 1e-9 || e <= 0) { h.push_back(q); continue; }
      h.push_back(q);
      h.push_back(P(q.b + e, v));
    }
    mid = std::move(h);
  }
  if (simplify > 0) {
    const double tol = 0.002 * std::pow(50.0, simplify);
    Dots s = song::simplifyPts(mid, tol), f = song::fitPts(song::bake(mid), a, b, tol);
    mid = f.size() < s.size() ? f : s;
  }
  return mid;
}

// how many cycles the range holds
double AutoEditor::cycleCount(double a, double b) const {
  const song::Song* S = fS->song();
  if (unit == PerBar) return cycles * S->sigs.barsIn(a, b);
  if (unit == Hz) return cycles * S->tempo.span(a, b);
  return cycles;
}
void AutoEditor::setUnit(int u) {  // the shape stays as it is, only the number says it another way
  const double n = cycleCount(r0, r1);
  if (u == unit) return;
  unit = u;
  cycles = 1;
  const double one = cycleCount(r0, r1);
  cycles = u == InRange ? std::clamp(std::round(n), 1.0, 64.0) : std::clamp(std::round(n / std::max(1e-6, one) * 100) / 100, 0.05, 64.0);
  show();
  run("", true);
}
void AutoEditor::pickShape(const std::string& id, const Dots& own) {
  gen = id;
  mine = own;
  show();
  run("", true);
}
void AutoEditor::openShapes(bool save) {
  if (View::alive(fLib) && fLib->window()) window()->closeLayer(fLib);
  const SkRect r = winRect();
  const float w = 400, W = window()->size().width();
  auto v = std::make_unique<ShapesWindow>(fS, this, save);
  ShapesWindow* p = v.get();
  fLib = window()->openLayer(std::move(v), {r.right() + 12 + w < W ? r.right() + 12 : std::max(4.f, r.left() - 12 - w), r.top()}, false, false);
  window()->focus(p->field);
}
Dots AutoEditor::rangeShape() const {
  Dots r;
  const double len = r1 - r0;
  if (len < 1e-6) return r;
  for (const Part& q : parts()) {
    Dots s = autoSlice(now(q.clip), std::max(r0, q.at) - q.at, std::min(r1, q.end) - q.at);
    for (Pt& p : s) { p.b = std::clamp((p.b + q.at - r0) / len, 0.0, 1.0); p.raw = {}; r.push_back(p); }
  }
  if (r.size() > 200) r = song::fitPts(song::bake(r), 0, 1, 0.002);
  return r;
}

void AutoEditor::run(const char* tag, bool send) {
  song::Song* S = fS->song();
  const int t = track();
  if (fDone || fBusy || !S || t < 0) return;
  fBusy = true;
  const double a = r0, b = std::max(r0 + 1e-6, r1);
  const std::vector<Part> under = parts();
  DotsBy out;
  for (const Part& q : under) base(q.clip);
  for (const auto& [clip, p] : fBase) out[clip] = p;  // outside the range: as it was
  if (!idle()) {
    Dots mid;
    for (const Part& q : under) {
      Dots s = autoSlice(base(q.clip), std::max(a, q.at) - q.at, std::min(b, q.end) - q.at);
      for (Pt& p : s) p.b += q.at;
      mid.insert(mid.end(), s.begin(), s.end());
    }
    mid = pipeline(std::move(mid), a, b);
    if (!mid.empty()) for (const Part& q : under) {
      const double A = std::max(a, q.at), B = std::min(b, q.end);
      Dots s = autoSlice(mid, A, B);
      for (Pt& p : s) p.b -= q.at;
      // what lies before and after the range keeps its line up to the edge; where the value jumps there, a second dot
      const Dots& was = base(q.clip);
      Dots all;
      if (!was.empty() && A > q.at + 1e-6 && fRange != Range::Lane) {
        const double e = A - q.at;
        Dots l = autoSlice(was, std::min(was.front().b, e), e);
        if (std::fabs(l.back().v - s.front().v) < 1e-6) l.pop_back(); else l.back().b = std::max(l.size() > 1 ? l[l.size() - 2].b : 0.0, e - kJump);
        all = std::move(l);
      }
      Dots r;
      if (!was.empty() && B < q.end - 1e-6 && fRange != Range::Lane) {
        const double e = B - q.at;
        r = autoSlice(was, e, std::max(was.back().b, e));
        if (std::fabs(r.front().v - s.back().v) < 1e-6) s.pop_back(); else r.front().b = std::min(r.size() > 1 ? r[1].b : 1e12, e + kJump);
      }
      all.insert(all.end(), s.begin(), s.end());
      all.insert(all.end(), r.begin(), r.end());
      out[q.clip] = std::move(all);
    }
  }
  if (fParam && out[""].empty() && !now("").empty() && !fOrig[""].empty()) {  // the last dot was taken away: the lane stays, at rest
    song::Lane L;
    L.key = fKey;
    L.param = true;
    out[""] = {P(a, fS->laneRest(L))};
  }
  // write what differs; copies that are linked follow the first one by themselves
  const bool ours = fAt > 0 && !S->history().undoSteps().empty() && S->history().undoSteps().back().label == kStep;
  const bool join = *tag && fTag == tag && ours;
  bool wrote = false;
  std::set<std::string> links;
  auto link = [&](const std::string& clip) { int ti, ci; return S->findClip(clip, ti, ci) ? S->tracks[ti].clips[ci].link : std::string(); };
  std::vector<std::string> order;
  for (const Part& q : under) if (const std::string l = link(q.clip); l.empty() || links.insert(l).second) order.push_back(q.clip);
  for (const auto& [clip, p] : out)
    if (std::none_of(under.begin(), under.end(), [&, id = clip](const Part& q) { return q.clip == id; }))
      if (const std::string l = link(clip); l.empty() || links.insert(l).second) order.push_back(clip);
  for (const std::string& clip : order) {
    const Dots& p = out[clip];
    if (same(now(clip), p)) continue;
    if (!wrote && join) S->amendNext();
    S->setPoints(t, fKey, clip, p, true, kStep);
    wrote = true;
  }
  S->endLive();  // whatever is edited next elsewhere is a step of its own; the same control again joins this one
  for (const auto& [clip, p] : fBase) fOut[clip] = now(clip);
  if (wrote) {
    if (!join) { fSteps.resize((size_t)fAt + 1); fSteps.push_back({}); ++fAt; }
    fSendLater = true;
  }
  fSteps[(size_t)fAt] = step();
  fTag = tag;
  if (fSendLater && (send || fParam)) {
    if (fParam) fS->autoChanged(); else fS->envelopesChanged();
    fSendLater = false;
  } else if (wrote) redrawLane();
  if (fGraph) fGraph->invalidate();
  fBusy = false;
  showRange();
}

void AutoEditor::settle() {
  fTag.clear();
  if (fS->song()) fS->song()->endGesture();
  if (!fSendLater || fDone) return;
  fSendLater = false;
  fBusy = true;
  fS->envelopesChanged();
  fBusy = false;
}

void AutoEditor::setBase(const std::string& clip, Dots p, const char* tag) {
  // the whole result is the new start, so the controls begin again at rest
  for (auto& [c, q] : fBase) q = now(c);
  fBase[clip] = std::move(p);
  if (!idle()) {
    AutoControls& c = *this;
    AutoControls fresh;
    fresh.cycles = c.cycles; fresh.unit = c.unit; fresh.lo = c.lo; fresh.hi = c.hi;
    c = fresh;
    show();
  }
  run(tag, !*tag);
}

void AutoEditor::reset() {
  static_cast<AutoControls&>(*this) = AutoControls();
  for (auto& [c, p] : fBase) p = fOrig[c];
  show();
  run("", true);
}

// ============================================================================================ undo, Apply, Cancel

AutoEditor::Step AutoEditor::step() const { return {*this, fRange, r0, r1, fBase, fOut}; }

// how many of the newest undo steps are this window's
int AutoEditor::ourSteps() const {
  const auto& u = fS->song()->history().undoSteps();
  int n = 0;
  while (n < fAt && n < (int)u.size() && u[u.size() - 1 - (size_t)n].label == kStep) ++n;
  return n;
}

void AutoEditor::takeBack() {
  song::Song* S = fS->song();
  if (!S || fAt == 0) return;
  const bool busy = fBusy;
  fBusy = true;
  if (ourSteps() >= fAt) for (int i = 0; i < fAt; ++i) S->undo();
  else {  // something else was changed in between: that stays
    for (const auto& [clip, p] : fOrig) if (!same(now(clip), p)) S->setPoints(track(), fKey, clip, p, true, kStep);
    S->endGesture();
  }
  fAt = 0;
  fBusy = busy;
}

void AutoEditor::finish(bool keep) {
  if (fDone) return;
  fDone = true;
  if (song::Song* S = fS->song()) {
    S->endGesture();
    redrawLane();
    if (!keep) takeBack();
    else if (fAt > 1 && ourSteps() >= fAt) S->squashSince(S->history().undoSteps().size() - (size_t)fAt, kStep);
    if (fParam) { fS->edited(false); fS->autoChanged(); } else fS->envelopesChanged();
  }
  if (fS->autoEd == this) fS->autoEd = nullptr;
  if (View::alive(fLib) && window()) window()->closeLayer(fLib);
  fLib = nullptr;
  if (window()) window()->closeLayer(this);
}

void AutoEditor::songEdited() {
  if (fBusy || fDone || !window()) return;
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || lane() < 0 || (!fParam && !S->findClip(fClip, ti, ci))) { finish(true); return; }
  for (auto it = fBase.begin(); it != fBase.end();)  // clips that are gone
    if (!it->first.empty() && !S->findClip(it->first, ti, ci)) { fOut.erase(it->first); fOrig.erase(it->first); it = fBase.erase(it); } else ++it;
  auto is = [&](const DotsBy& d) { return std::all_of(fBase.begin(), fBase.end(), [&](const auto& k) { auto f = d.find(k.first); return same(now(k.first), f == d.end() ? (fOrig[k.first]) : f->second); }); };
  double a = r0, b = r1;
  if (!is(fOut)) {
    int found = -1;  // undo or redo of a step of this window: the controls go along
    for (int d = 1; d < (int)fSteps.size() && found < 0; ++d)
      for (int i : {fAt - d, fAt + d}) if (found < 0 && i >= 0 && i < (int)fSteps.size() && is(fSteps[(size_t)i].out)) found = i;
    if (found >= 0) {
      const Step s = fSteps[(size_t)found];
      fAt = found;
      static_cast<AutoControls&>(*this) = s.c;
      for (auto& [c, p] : fBase) { auto f = s.base.find(c); p = f == s.base.end() ? fOrig[c] : f->second; }
      if (s.range != Range::Bars) { fRange = s.range; moveRange(s.r0, s.r1); }
    } else {  // changed on the lane itself: that is the new start
      static_cast<AutoControls&>(*this) = AutoControls();
      for (auto& [c, p] : fBase) p = fOrig[c] = now(c);
      fAt = 0;
      fSteps.assign(1, {});
    }
    for (auto& [c, p] : fBase) fOut[c] = now(c);
    fSteps[(size_t)fAt] = step();
    fTag.clear();
    show();
  } else if (fRange != Range::Free && rangeOf(fRange, a, b) && (std::fabs(a - r0) > 1e-6 || std::fabs(b - r1) > 1e-6)) {
    // the clip, the loop or the lane has another place or length now: what was done stays, the controls start again there
    if (!idle() && fRange != Range::Lane) { for (auto& [c, p] : fBase) p = now(c); static_cast<AutoControls&>(*this) = AutoControls(); show(); }
    if (idle()) moveRange(a, b);
  }
  if (fGraph) fGraph->invalidate();
  showRange();
}

// ============================================================================================ following

void AutoEditor::clipPicked(const std::string& id) {
  song::Song* S = fS->song();
  int ti, ci;
  if (fBusy || fDone || id == fClip || !S || !S->findClip(id, ti, ci) || S->tracks[ti].id != fTrack) return;
  if (fParam && fRange != Range::Clip) { fClip = id; showRange(); return; }
  if (!fParam && fRange != Range::Clip) {  // the range spans clips: it stays, only the clip it is named after changes
    fClip = id;
    show();
    return;
  }
  // back at a clip that was left with changes: they come along
  for (size_t i = 0; i < fStash.size(); ++i)
    if (fStash[i].clip == id) { const Step s = fStash[i].s; fStash.erase(fStash.begin() + (long)i); switchClip(id, &s); return; }
  switchClip(id, nullptr);
}

void AutoEditor::goBack() {
  if (fStash.empty()) return;
  const Left l = fStash.front();
  fStash.pop_front();
  int ti, ci;
  if (fS->song() && fS->song()->findClip(l.clip, ti, ci)) switchClip(l.clip, &l.s);
  else show();
}

// another clip: the one that is left gets its old line back and its changes are kept aside
void AutoEditor::switchClip(const std::string& id, const Step* s) {
  if (fAt > 0) {
    fStash.push_front({fClip, step()});
    if (fStash.size() > 8) fStash.pop_back();
    takeBack();
    fBusy = true;
    if (fParam) fS->autoChanged(); else fS->envelopesChanged();
    fBusy = false;
  }
  redrawLane();
  fClip = id;
  fOrig.clear(); fBase.clear(); fOut.clear();
  fTag.clear();
  fAt = 0;
  static_cast<AutoControls&>(*this) = AutoControls();
  setRange(Range::Clip);
  for (const Part& q : parts()) base(q.clip);
  fSteps = {step()};
  if (s) {
    static_cast<AutoControls&>(*this) = s->c;
    for (const auto& [c, p] : s->base) if (int ti, ci; c.empty() || fS->song()->findClip(c, ti, ci)) { base(c); fBase[c] = p; }
    run("", true);
  }
  show();
}

void AutoEditor::playheadTo(double beat, bool at) {
  if (fRange != Range::Bars || fDone || fBusy || std::fabs(beat - r0) < 1e-6) return;
  if (window() && window()->captured() && !at) return;  // not under the hand
  const double t = View::now();
  // the outline goes along ten times a second; the dots are written less often, clips least (the engine takes the clip again)
  if (!at && fMovedAt >= 0 && t >= fMovedAt && t - fMovedAt < (idle() ? 0.1 : fParam ? 0.25 : 0.5)) return;
  fMovedAt = t;
  double a, b;
  if (!rangeOf(Range::Bars, a, b)) return;
  moveRange(a, b);
  if (idle()) showRange(); else run("playhead", true);
}

// ============================================================================================ what is shown

void AutoEditor::redrawLane() {
  const int t = track(), l = lane();
  if (t < 0 || l < 0 || !fS->timeline()) return;
  const float y = fS->laneTop(t, l) - fS->view().y0;
  const float x0 = float((r0 - fS->view().x0) * fS->view().ppb), x1 = float((r1 - fS->view().x0) * fS->view().ppb);
  fS->timeline()->invalidate(SkRect::MakeLTRB(x0 - 4, y - 2, std::max(x1 + 4, x0 + 170), y + fS->view().laneH + 2));
}

void AutoEditor::paintLane(SkCanvas* c, const Ctx& x) {
  const int t = track(), l = lane();
  if (fDone || t < 0 || l < 0 || fS->song()->tracks[t].hidden) return;
  const float y = fS->laneTop(t, l) - fS->view().y0, h = fS->view().laneH;
  const SkRect clip = c->getLocalClipBounds();
  const float x0 = float((r0 - fS->view().x0) * fS->view().ppb), x1 = std::max(x0 + 3, float((r1 - fS->view().x0) * fS->view().ppb));
  if (h < 4 || y > clip.bottom() || y + h < clip.top() || x1 < clip.left() || x0 > clip.right()) return;
  const SkRect r = SkRect::MakeLTRB(std::max(x0, clip.left() - 4), y, std::min(x1, clip.right() + 4), y + h);
  c->drawRect(r, fillP(withAlpha(kRangeCol, 0.07f)));
  c->drawRect(r.makeInset(0.75f, 0.75f), lineP(kRangeCol, 1.5f));
  const std::string s = "Automation editor";
  if (h >= 26 && x1 - x0 > textW(x, s, 9) + 12) textAt(c, x, s, x0 + 5, y + h - 5, 9, kRangeCol);
}

void AutoEditor::showRange() {
  if (!fInfo) return;
  song::Song* S = fS->song();
  if (!S) return;
  double a, b;
  for (auto& [r, btn] : fRangeBtns) {
    btn->setOn(r == fRange);
    const bool ok = rangeOf(r, a, b);
    if (r == Range::Selection || r == Range::Dots) btn->setHidden(!ok && r != fRange);
    else btn->setEnabled(ok || r == fRange);
  }
  fBarsBtn->setText(std::to_string(fBars) + (fBars == 1 ? " bar" : " bars") + " \xE2\x96\xBE");
  size_t n = 0;
  for (const Part& q : parts()) for (const Pt& p : now(q.clip)) if (q.at + p.b >= r0 - 1e-6 && q.at + p.b <= r1 + 1e-6) ++n;
  const AutoShape* sh = autoShape(gen);
  const bool on = !gen.empty(), cyc = sh && sh->cycles;
  for (auto& [k, btn] : fLenBtns) { btn->setEnabled(on); btn->setOn(fRange == Range::Bars && fBars == k); }
  fLen->setEnabled(on);
  if (std::lround(fLen->value()) != fBars) fLen->setValue(fBars);
  for (View* v : std::initializer_list<View*>{fCycles, fRate, fUnits[0], fUnits[1], fUnits[2], fSpeed}) v->setEnabled(cyc);
  for (auto& [k, btn] : fRates) { btn->setEnabled(cyc); btn->setOn(cyc && unit == PerBar && std::fabs(cycles - k) < 1e-6); }
  for (View* v : std::initializer_list<View*>{fLo, fHi}) v->setEnabled(on);
  fCurve->setEnabled(sh && sh->curve);
  fDice->setHidden(gen != "random" && gen != "smooth");
  fUndo->setEnabled(fAt > 0 && ourSteps() > 0);
  fRedo->setEnabled(fAt + 1 < (int)fSteps.size() && S->canRedo());
  fInfo->setText(std::to_string(n) + (n == 1 ? " dot" : " dots") + "  \xC2\xB7  bar " + S->sigs.barBeat(r0) + " to " + S->sigs.barBeat(r1));
}

void AutoEditor::show() {
  song::Song* S = fS->song();
  const int t = track(), l = lane();
  if (!S || t < 0 || l < 0) return;
  const song::Lane& L = S->tracks[t].lanes[l];
  std::string ll = L.label.empty() ? L.key : L.label;
  if (ll.rfind(S->tracks[t].name, 0) != 0) ll = S->tracks[t].name + "  \xC2\xB7  " + ll;
  auto name = [&](const std::string& id) { int a, b; return S->findClip(id, a, b) ? S->tracks[a].clips[b].name : std::string(); };
  if (!fParam) { const std::string n = name(fClip); ll += "  \xC2\xB7  " + (n.empty() ? std::string("clip envelope") : n); }
  fWhat->setText(ll);
  for (auto& [id, b] : fGenBtns) b->setOn(id == gen);
  for (Knob& k : fKnobs) k.s->setValue(float((*k.v - k.lo) / (k.hi - k.lo)));
  fCycles->setHidden(unit != InRange);
  fRate->setHidden(unit == InRange);
  (unit == InRange ? fCycles : fRate)->setValue(cycles);
  for (int u = 0; u < 3; ++u) fUnits[u]->setOn(unit == u);
  fFlipBtn->setOn(flip);
  fRevBtn->setOn(reverse);
  fPad->invalidate();
  fBackBtn->setHidden(fStash.empty());
  if (!fStash.empty()) {
    std::string n = name(fStash.front().clip);
    if (n.size() > 24) n = utf8::cut(n, 23) + "\xE2\x80\xA6";
    fBackBtn->setText("Back to " + (n.empty() ? std::string("the clip before") : n));
  }
  showRange();
}

bool AutoEditor::key(const KeyEvent& e) {
  View* f = window() ? window()->focused() : nullptr;
  bool mine = !f;
  for (View* v = f; v && !mine; v = v->parent()) mine = v == this;
  if (!mine || (f && f->typing())) return false;  // the arrangement's keys, or a number that is typed
  if (e.key == Key::Escape) { finish(false); return true; }
  if (e.key == Key::Enter) { finish(true); return true; }
  return false;
}

void ArrangeScreen::openAutoEditor(int track, int lane, const std::string& clipId) {
  if (!fSong || !window() || track < 0 || track >= (int)fSong->tracks.size() || lane < 0 || lane >= (int)fSong->tracks[track].lanes.size()) return;
  if (!fSong->tracks[track].lanes[lane].param && clipId.empty()) { window()->notify("Select a clip with this envelope first", 1); return; }
  if (autoEd) autoEd->finish(true);
  auto ed = std::make_unique<AutoEditor>(this, track, lane, clipId);
  autoEd = ed.get();
  // under its lane, else over it: the lane stays in sight
  const SkRect t = fTimeline->winRect();
  const float top = t.top() + laneTop(track, lane) - fV.y0, h = 480, H = window()->size().height();
  const float y = top + fV.laneH + 12 + h < H ? top + fV.laneH + 12 : top - 12 - h > 40 ? top - 12 - h : H - h - 12;
  window()->openLayer(std::move(ed), {std::round(t.centerX() - 332), std::round(y)}, false, false);
  window()->focus(autoEd);
  fTimeline->invalidate();
}

}  // namespace fn::ui
