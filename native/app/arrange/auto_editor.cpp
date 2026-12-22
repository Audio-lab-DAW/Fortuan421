// Fortuan Native (stage 7b): the Automation editor window. See auto_editor.h.
#include "arrange/auto_editor.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <random>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "core/ui/win_tab.h"
#include "song/shape.h"

namespace fn::ui {

namespace {
double laneDefault(const std::string& k) {
  auto ends = [&](const char* e) { size_t n = std::strlen(e); return k.size() >= n && k.compare(k.size() - n, n, e) == 0; };
  if (k == "vol" || ends(":vol")) return 0.75;
  if (k == "pan" || ends(":pan")) return 0.5;
  return k == "cut" ? 1 : 0;
}
song::Pt P(double b, double v, std::string s = "", double c = 0) { song::Pt p; p.b = b; p.v = v; p.s = std::move(s); p.c = c; return p; }

// the generator's dots over [a, b): n cycles between lo and hi
std::vector<song::Pt> generate(const std::string& g, double a, double b, int n, double lo, double hi) {
  std::vector<song::Pt> r;
  const double L = (b - a) / std::max(1, n), e = std::min(1e-3, L / 1e4);
  if (g == "rampup" || g == "rampdn") {
    r.push_back(P(a, g == "rampup" ? lo : hi));
    r.push_back(P(b, g == "rampup" ? hi : lo));
    return r;
  }
  if (g == "random") {
    std::mt19937 rng(0x421u + (unsigned)n);
    std::uniform_real_distribution<double> d(lo, hi);
    const int steps = n * 4;
    for (int k = 0; k < steps; ++k) r.push_back(P(a + (b - a) * k / steps, d(rng), "h"));
    r.push_back(P(b, r.back().v));
    return r;
  }
  for (int k = 0; k < n; ++k) {
    const double s = a + L * k;
    if (g == "sine") { r.push_back(P(s, lo, "sc", -1)); r.push_back(P(s + L / 2, hi, "sc", -1)); }
    else if (g == "tri") { r.push_back(P(s, lo)); r.push_back(P(s + L / 2, hi)); }
    else if (g == "sawup") { r.push_back(P(s, lo)); r.push_back(P(s + L - e, hi)); }
    else if (g == "sawdn") { r.push_back(P(s, hi)); r.push_back(P(s + L - e, lo)); }
    else if (g == "square") { r.push_back(P(s, hi, "h")); r.push_back(P(s + L / 2, lo, "h")); }
  }
  if (!r.empty()) r.push_back(P(b, g == "sawdn" ? hi : lo));
  return r;
}
}  // namespace

// ---- the graph: the range's dots, big; drag a dot, click to add, double-click to delete
class AutoGraph : public View {
 public:
  explicit AutoGraph(AutoEditor* e) : fE(e) { cursor = Cursor::Pen; height(170); alignSelf(3); }
  double span0() const { return fE->r0; }
  double span1() const { return std::max(fE->r0 + 1e-6, fE->r1); }
  float xOf(double b) const { return 8 + float((b - span0()) / (span1() - span0())) * (bounds().width() - 16); }
  double bOf(float x) const { return span0() + (x - 8) / std::max(1.f, bounds().width() - 16) * (span1() - span0()); }
  float yOf(double v) const { return 8 + float(1 - v) * (bounds().height() - 16); }
  double vOf(float y) const { return std::clamp(1.0 - (y - 8) / std::max(1.f, bounds().height() - 16), 0.0, 1.0); }

  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& th = x.th;
    SkRect r = bounds();
    c->drawRRect(SkRRect::MakeRectXY(r, 6, 6), fillP(th.chrome));
    for (int k = 1; k < 4; ++k) c->drawLine(r.left(), yOf(k / 4.0), r.right(), yOf(k / 4.0), lineP(withAlpha(th.line, 0.5f)));
    const std::vector<song::Pt>& p = fE->fOut;
    SkPaint ln = lineP(th.accent, 2);
    ln.setAntiAlias(true);
    if (!p.empty()) {
      SkPath path;
      const int n = std::max(64, (int)r.width());
      for (int i = 0; i <= n; ++i) {
        double b = span0() + (span1() - span0()) * i / n;
        float X = xOf(b), Y = yOf(song::ptsAt(p, b, 0.5));
        if (i == 0) path.moveTo(X, Y); else path.lineTo(X, Y);
      }
      c->drawPath(path, ln);
      for (size_t i = 0; i < p.size(); ++i) {
        if (p[i].b < span0() - 1e-9 || p[i].b > span1() + 1e-9) continue;
        c->drawCircle(xOf(p[i].b), yOf(p[i].v), (int)i == fDot ? 4.5f : 3.5f, fillP((int)i == fDot ? pageC(0xffffffff) : th.accent));
      }
    } else {
      textAt(c, x, "Click to add dots, or pick a shape below", 16, r.centerY() + 4, 11, th.mut);
    }
  }
  int dotAt(SkPoint q) const {
    const auto& p = fE->fOut;
    for (size_t i = 0; i < p.size(); ++i)
      if (std::fabs(xOf(p[i].b) - q.x()) < 6 && std::fabs(yOf(p[i].v) - q.y()) < 6) return (int)i;
    return -1;
  }
  bool pointer(const PointerEvent& e, SkPoint q) override {
    if (e.kind == PointerEvent::Down && e.button == 0) {
      fDot = dotAt(q);
      std::vector<song::Pt> p = fE->fOut;
      if (e.clicks >= 2 && fDot >= 0) { p.erase(p.begin() + fDot); fDot = -1; fE->setBase(p); return true; }
      if (fDot < 0) {  // a new dot, then drag it
        song::Pt d = P(std::clamp(bOf(q.x()), span0(), span1()), vOf(q.y()));
        p.push_back(d);
        std::stable_sort(p.begin(), p.end(), [](const song::Pt& a, const song::Pt& b) { return a.b < b.b; });
        for (size_t i = 0; i < p.size(); ++i) if (p[i].b == d.b && p[i].v == d.v) fDot = (int)i;
        fE->setBase(p);
      }
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fDot >= 0 && window() && window()->captured() == this) {
      std::vector<song::Pt> p = fE->fOut;
      if (fDot >= (int)p.size()) return true;
      double lo = fDot > 0 ? p[fDot - 1].b : span0(), hi = fDot + 1 < (int)p.size() ? p[fDot + 1].b : span1();
      p[fDot].b = std::clamp(bOf(q.x()), lo, hi);
      p[fDot].v = vOf(q.y());
      fE->setBase(p);
      return true;
    }
    if (e.kind == PointerEvent::Up) { fDot = -1; invalidate(); return true; }
    return false;
  }

 private:
  AutoEditor* fE;
  int fDot = -1;
};

AutoEditor::AutoEditor(ArrangeScreen* s, int track, int lane, const std::string& clipId)
    : Box(Box::Panel2, 8, true), fS(s), fTrack(track), fLane(lane), fClip(clipId) {
  width(620).padding(16).gap(10);
  outset = 12;
  song::Song* S = s->song();
  const song::Track& t = S->tracks[track];
  const song::Lane& L = t.lanes[lane];
  fKey = L.key;
  const std::vector<song::Pt>* cur = S->lanePoints(track, fKey, fClip);
  fOrig = fBase = fOut = cur ? *cur : std::vector<song::Pt>{};
  // the range: a clip envelope = its clip; a parameter lane = the loop when it is on, else its dots (at least 4 bars)
  if (!L.param) {
    int a, b;
    r0 = 0;
    r1 = S->findClip(fClip, a, b) ? S->tracks[a].clips[b].len : 16;
  } else if (S->loopOn && S->loopB > S->loopA) {
    r0 = S->loopA; r1 = S->loopB;
  } else {
    r0 = fBase.empty() ? S->sigs.barAt(s->beatNow()) : fBase.front().b;
    r1 = std::max(r0 + 16, fBase.empty() ? 0 : fBase.back().b);
  }

  View* head = add<View>();
  head->row().alignItems(1).gap(8);
  std::string ll = L.label.empty() ? L.key : L.label;
  if (ll.rfind(t.name, 0) != 0) ll = t.name + "  ·  " + ll;
  head->add<Label>(ll + (fClip.empty() ? "" : "  ·  clip envelope"), 2, Label::Lab)->shrink(1);
  addWinTab(this, head, "Automation");

  fGraph = add<AutoGraph>(this);

  // shape generator
  View* g = add<View>();
  g->row().wrap().alignItems(1).gap(6);
  g->add<Label>("Shape", 2, Label::Lab, 600);
  for (auto [id, l] : std::vector<std::pair<const char*, const char*>>{{"sine", "Sine"}, {"tri", "Triangle"}, {"sawup", "Saw up"}, {"sawdn", "Saw down"},
                                                                       {"square", "Square"}, {"random", "Random"}, {"rampup", "Ramp up"}, {"rampdn", "Ramp down"}}) {
    std::string gid = id;
    Button* b = g->add<Button>(l, [this, gid] { gen = gen == gid ? "" : gid; for (Button* x : fGenBtns) x->setOn(!gen.empty() && x->tip == gen); apply(); });
    b->tip = gid;
    fGenBtns.push_back(b);
  }
  View* g2 = add<View>();
  g2->row().alignItems(1).gap(8);
  g2->add<Label>("Cycles", 2, Label::Lab);
  fCycles = g2->add<NumberField>(cycles, 1, 64, "", 0);
  fCycles->step = 1;
  fCycles->onChange = [this](double v) { cycles = std::max(1, (int)std::lround(v)); apply(); };
  g2->add<Label>("Low", 2, Label::Lab);
  fLo = g2->add<Slider>(110);
  fLo->defaultValue = 0;
  fLo->setValue(0);
  fLo->onChange = [this](float v) { lo = v; apply(); };
  g2->add<Label>("High", 2, Label::Lab);
  fHi = g2->add<Slider>(110);
  fHi->defaultValue = 1;
  fHi->setValue(1);
  fHi->onChange = [this](float v) { hi = v; apply(); };

  // tools
  View* tl = add<View>();
  tl->row().wrap().alignItems(1).gap(8);
  tl->add<Label>("Scale", 2, Label::Lab);
  fScale = tl->add<Slider>(90);
  fScale->setValue(0.5f);
  fScale->onChange = [this](float v) { scale = v * 2 - 1; apply(); };
  tl->add<Label>("Offset", 2, Label::Lab);
  fOffset = tl->add<Slider>(90);
  fOffset->setValue(0.5f);
  fOffset->onChange = [this](float v) { offset = v - 0.5; apply(); };
  tl->add<Label>("Simplify", 2, Label::Lab);
  fSimp = tl->add<Slider>(90);
  fSimp->defaultValue = 0;
  fSimp->setValue(0);
  for (Slider* s : {fLo, fHi, fScale, fOffset, fSimp}) s->number = true;
  auto signedPct = [](double v) { const int n = (int)std::lround(v * 100); return (n < 0 ? "\xE2\x88\x92" : n > 0 ? "+" : "") + std::to_string(std::abs(n)) + " %"; };
  fScale->format = [signedPct](float v) { return signedPct(v * 2 - 1); };
  fOffset->format = [signedPct](float v) { return signedPct(v - 0.5); };
  fSimp->onChange = [this](float v) { simplify = v; apply(); };
  fFlipBtn = tl->add<Button>("Flip", [this] { flip = !flip; fFlipBtn->setOn(flip); apply(); });
  fRevBtn = tl->add<Button>("Reverse", [this] { reverse = !reverse; fRevBtn->setOn(reverse); apply(); });

  View* foot = add<View>();
  foot->row().justify(2).gap(8);
  foot->add<Button>("Cancel", [this] { finish(false); });
  foot->add<Button>("Apply", [this] { finish(true); })->setOn(true);
}

void AutoEditor::resetControls() {
  gen.clear();
  scale = offset = simplify = 0;
  flip = reverse = false;
  for (Button* b : fGenBtns) b->setOn(false);
  if (fFlipBtn) fFlipBtn->setOn(false);
  if (fRevBtn) fRevBtn->setOn(false);
  if (fScale) fScale->setValue(0.5f);
  if (fOffset) fOffset->setValue(0.5f);
  if (fSimp) fSimp->setValue(0);
}

void AutoEditor::setBase(const std::vector<song::Pt>& p) {
  fBase = p;
  resetControls();
  apply();
}

void AutoEditor::apply() {
  if (fDone) return;
  song::Song* S = fS->song();
  if (!S || fTrack >= (int)S->tracks.size() || fLane >= (int)S->tracks[fTrack].lanes.size()) return;
  const double a = r0, b = std::max(r0 + 1e-6, r1);
  auto in = [&](const song::Pt& p) { return p.b >= a - 1e-9 && p.b <= b + 1e-9; };
  std::vector<song::Pt> outside, mid;
  for (const song::Pt& p : fBase) (in(p) ? mid : outside).push_back(p);
  if (!gen.empty()) mid = generate(gen, a, b, cycles, std::min(lo, hi), std::max(lo, hi));
  for (song::Pt& p : mid) {
    p.v = 0.5 + (p.v - 0.5) * (1 + scale) + offset;
    if (flip) p.v = 1 - p.v;
    p.v = std::clamp(p.v, 0.0, 1.0);
  }
  if (reverse && !mid.empty()) {
    std::vector<song::Pt> r(mid.rbegin(), mid.rend());
    for (song::Pt& x : r) x.b = a + b - x.b;
    // a segment's shape sits on its first dot: after the turn that is the dot at its other end
    for (size_t k = 0; k + 1 < r.size(); ++k) { const song::Pt& o = mid[mid.size() - 2 - k]; r[k].s = o.s; r[k].c = -o.c; }
    r.back().s.clear();
    r.back().c = 0;
    mid = r;
  }
  if (simplify > 0) mid = song::simplifyPts(mid, 0.002 * std::pow(50.0, simplify));
  std::vector<song::Pt> q = outside;
  q.insert(q.end(), mid.begin(), mid.end());
  std::stable_sort(q.begin(), q.end(), [](const song::Pt& x, const song::Pt& y) { return x.b < y.b; });
  if (q.empty()) {
    song::Lane L;
    L.key = fKey;
    L.param = fKey.rfind("p:", 0) == 0;
    q.push_back(P(a, L.param ? fS->laneRest(L) : laneDefault(fKey)));
  }
  fOut = q;
  fChanged = true;
  S->setPoints(fTrack, fKey, fClip, q, true, "Automation editor");
  fS->autoChanged();
  if (fGraph) fGraph->invalidate();
}

void AutoEditor::finish(bool keep) {
  if (fDone) return;
  fDone = true;
  song::Song* S = fS->song();
  if (S) {
    S->endGesture();
    if (!keep && fChanged) S->undo();
    fS->edited(false);
    fS->autoChanged();
  }
  if (fS->autoEd == this) fS->autoEd = nullptr;
  if (window()) window()->closeLayer(this);
}

bool AutoEditor::key(const KeyEvent& e) {
  if (e.key == Key::Escape) { finish(false); return true; }
  if (e.key == Key::Enter) { finish(true); return true; }
  return e.key != Key::Tab;
}

void ArrangeScreen::openAutoEditor(int track, int lane, const std::string& clipId) {
  if (!fSong || !window() || track < 0 || track >= (int)fSong->tracks.size() || lane < 0 || lane >= (int)fSong->tracks[track].lanes.size()) return;
  if (!fSong->tracks[track].lanes[lane].param && clipId.empty()) { window()->notify("Select a clip with this envelope first", 1); return; }
  auto ed = std::make_unique<AutoEditor>(this, track, lane, clipId);
  autoEd = ed.get();
  window()->openLayer(std::move(ed), {0, 0}, true, false);
  window()->focus(autoEd);
}

}  // namespace fn::ui
