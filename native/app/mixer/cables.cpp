// Fortuan Native: the Mixer's cables (see cables.h).
#include "mixer/cables.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "arrange/arrange.h"
#include "devices/mods.h"
#include "devices/track_pick.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "mixer/mixer.h"
#include "mixer/strip_draw.h"
#include "core/safe_text.h"

namespace fn::ui {
using fm::Value;

namespace {
constexpr float kDotY = 8, kLegendH = 18;
constexpr float kHandleH = 4;  // along the upper edge the handle has the pointer, also over a dot
struct KindInfo { const char *name, *line, *tip; float w; float dash[2]; };
const KindInfo kKinds[3] = {
    {"Send", "Send", "Send: a copy of the sound goes to a return channel", 1.5f, {0, 0}},
    {"Output to group", "Output", "Output: the channel plays through a group", 1.9f, {8, 4}},
    {"Sidechain", "Sidechain", "Sidechain: the level of one channel controls another", 1.7f, {1, 5}}};

SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint cableP(SkColor c, Cable::Kind k, float extra = 0, bool dashed = true) {
  SkPaint p;
  p.setColor(c);
  p.setStroke(true);
  p.setAntiAlias(true);
  p.setStrokeWidth(kKinds[k].w + extra);
  p.setStrokeCap(SkPaint::kRound_Cap);
  if (dashed && kKinds[k].dash[0] > 0) p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(kKinds[k].dash, 2), 0));
  return p;
}
void txt(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, SkColor col, bool right = false) {
  SkFont f = x.text.ui();
  f.setSize(size);
  if (right) px -= utf8::width(f, s);
  utf8::draw(c, s, px, py, f, fillP(col));
}
std::string percent(double v) { return std::to_string((int)std::lround(v * 100)) + " %"; }
bool isOff(const Value& v) { return v.isBool() && !v.boolean(); }

Value withItem(const Value& arr, size_t i, const Value& v) {  // v null = without it; i past the end = one more
  std::vector<Value> xs;
  for (size_t k = 0; k < arr.size(); ++k)
    if (k != i) xs.push_back(arr.at(k));
    else if (!v.isNull()) xs.push_back(v);
  if (i >= arr.size() && !v.isNull()) xs.push_back(v);
  return fm::makeArr(std::move(xs));
}

// the source an effect listens to ("" = none): a real sidechain input, or the mark on the Sidechain pump effect
std::string sourceOf(const Value& f) {
  if (f.get("type").str() == "side") return std::string(f.get("p").get("src").str());
  return dev::sidechainOf(f);
}

// the legend's buttons: a sample of the line and its name; a click shows or hides that kind
class LegendKey : public View {
 public:
  LegendKey(int kind, std::string text, std::string brief, std::function<void()> run) : fKind(kind), fText(std::move(text)), fBrief(std::move(brief)), fRun(std::move(run)) {
    outset = 0;
    height(kLegendH);
    shrink(0);
    setMeasured();
  }
  bool on = true;
  void setText(const std::string& t) { if (t != fText) { fText = t; relayout(); } }
  // in a narrow Mixer: 1 a short name after a short sample, 2 only the sample (its tip has the name)
  void setTight(int t) { if (t != fTight) { fTight = t; relayout(); invalidate(); } }
  float wide(int tight) const {
    const std::string s = shown(tight);
    float w = 6.f * s.size();
    if (window()) { SkFont f = window()->text().ui(); f.setSize(10); w = utf8::width(f, s); }
    return w + (fKind < 0 ? 0 : sample(tight) + (s.empty() ? 0 : 6)) + (tight ? 10 : 12);
  }
  SkSize measure(float, bool, float, bool) override { return {wide(fTight), kLegendH}; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds().makeInset(1, 1.5f);
    const Theme& th = x.th;
    if (on || hovered()) c->drawRRect(SkRRect::MakeRectXY(b, 4, 4), fillP(withAlpha(th.ink, hovered() ? 0.14f : 0.08f)));
    float tx = b.left() + (fTight ? 4 : 5);
    if (fKind >= 0) {
      SkPath p;
      p.moveTo(tx, b.centerY());
      p.lineTo(tx + sample(fTight), b.centerY());
      c->drawPath(p, cableP(on ? th.ink : th.dis, (Cable::Kind)fKind));
      tx += sample(fTight) + 6;
    }
    txt(c, x, shown(fTight), tx, b.centerY() + 3.6f, 10, on ? th.ink : th.lab);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) return true;
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) { auto r = fRun; r(); return true; }
    return e.kind == PointerEvent::Up;
  }
  std::string describe() const override { return fText; }

 private:
  float sample(int tight) const { return tight == 1 ? 14.f : 24.f; }
  std::string shown(int tight) const { return !tight || fBrief.empty() ? fText : tight > 1 && fKind >= 0 ? std::string() : fBrief; }
  int fKind, fTight = 0;
  std::string fText, fBrief;
  std::function<void()> fRun;
};
}  // namespace

CableLane::CableLane(MixerPanel* p) : fP(p) {
  clips = true;
  outset = 0;
  justify(2);
  shrink(0);
  fLegend = add<View>();
  fLegend->row().alignItems(1).gap(2).height(kLegendH);
  for (int k = 0; k < 3; ++k)
    fLegend->add<LegendKey>(k, kKinds[k].name, k == Cable::Out ? "Output" : kKinds[k].name, [this, k] { fP->opts.cableHide ^= 1 << k; fP->optsChanged(); })->tip =
        std::string(kKinds[k].tip) + ". Click to show or hide these cables.";
  fLegend->add<LegendKey>(-1, "Selected only", "Selected", [this] { fP->opts.cableSel = !fP->opts.cableSel; fP->optsChanged(); })->tip =
      "Show just the cables that start or end at the selected channel";
  fLegend->add<LegendKey>(-1, "Tidy", "", [this] { fP->opts.cableCurved = !fP->opts.cableCurved; fP->optsChanged(); })->tip =
      "Tidy: cables into the same channel share one straight line. Curved: every cable hangs loose. Click to switch.";
  fLegend->add<Label>("", 1, Label::Lab);
}

void CableLane::refresh() {
  const auto& k = fLegend->children();
  const MixerOpts& o = fP->opts;
  for (int i = 0; i < 3; ++i) static_cast<LegendKey*>(k[i].get())->on = !(o.cableHide & (1 << i));
  static_cast<LegendKey*>(k[3].get())->on = o.cableSel;
  static_cast<LegendKey*>(k[4].get())->setText(o.cableCurved ? "Curved" : "Tidy");
  static_cast<Label*>(k[5].get())->setText(cables().empty() ? "Drag from a dot under a channel to connect it" : "Click a cable to change it");
  fitLegend();
  hover(-1);
  invalidate();
}

// The legend in the Mixer's width: without the hint at its end, then with short names, then the samples alone.
void CableLane::fitLegend() {
  const float room = bounds().width();
  if (room <= 0) return;
  const auto& k = fLegend->children();
  auto need = [&](int tight) { float w = 0; for (int i = 0; i < 5; ++i) w += static_cast<LegendKey*>(k[i].get())->wide(tight) + 2; return w; };
  const int tight = need(0) <= room ? 0 : need(1) <= room ? 1 : 2;
  for (int i = 0; i < 5; ++i) static_cast<LegendKey*>(k[i].get())->setTight(tight);
  const bool hint = need(0) + 210 <= room;
  if (k[5]->hidden() == hint) k[5]->setHidden(!hint);
}

// ============================================================================================ what the song holds

std::vector<Cable> CableLane::cables() const {
  std::vector<Cable> L;
  song::Song* S = fP->song();
  if (!S) return L;
  for (int i = 0; i < (int)S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (t.kind != "return")
      for (auto& [rid, lv] : t.sends)
        if (int r = S->trackIndex(rid); r >= 0 && r != i && lv > 0) L.push_back({Cable::Send, i, r, lv});
    const std::string out = t.out.empty() ? t.grp : t.out;
    if (!out.empty() && out != "master")
      if (int g = S->trackIndex(out); g >= 0 && g != i) L.push_back({Cable::Out, i, g});
    const Value T = S->trackValue(i), F = T.get("fx"), M = T.get("mods");
    for (size_t k = 0; k < F.size(); ++k)
      if (int s = S->trackIndex(sourceOf(F.at(k))); s >= 0 && s != i) L.push_back({Cable::Side, s, i, 0, (int)k, -1, isOff(F.at(k).get("on"))});
    for (size_t k = 0; k < M.size(); ++k) {
      if (M.at(k).get("type").str() != "side") continue;
      const Value off = M.at(k).get("off");
      if (int s = S->trackIndex(std::string(M.at(k).get("p").get("src").str())); s >= 0 && s != i)
        L.push_back({Cable::Side, s, i, 0, -1, (int)k, off.isBool() && off.boolean()});
    }
  }
  return L;
}

bool CableLane::shows(const Cable& c) const {
  if (fP->opts.cableHide & (1 << c.kind)) return false;
  const int sel = fP->screen()->selTrack;
  return !fP->opts.cableSel || c.from == sel || c.to == sel;
}

// cables of one kind into the same channel share a line; lines that would run over each other get a level of their own
template <class X>
std::vector<CableLane::Group> CableLane::plan(const std::vector<Cable>& L, X xf, int& levels) const {
  std::vector<Group> G;
  for (size_t i = 0; i < L.size(); ++i) {
    if (!shows(L[i]) || stripOf(L[i].from) == stripOf(L[i].to)) continue;
    const float xa = xf(L[i].from), xb = xf(L[i].to);
    auto g = std::find_if(G.begin(), G.end(), [&](const Group& q) { return q.kind == L[i].kind && q.to == L[i].to; });
    if (g == G.end()) { G.push_back({L[i].kind, L[i].to, xb, xb, xb, {}}); g = G.end() - 1; }
    g->it.push_back(i);
    g->lo = std::min(g->lo, xa);
    g->hi = std::max(g->hi, xa);
  }
  std::stable_sort(G.begin(), G.end(), [](const Group& p, const Group& q) { return p.hi - p.lo < q.hi - q.lo; });
  std::vector<std::vector<std::pair<float, float>>> rows;
  for (Group& g : G)
    for (size_t n = 0;; ++n) {
      if (n == rows.size()) rows.emplace_back();
      bool free = true;
      for (auto& [lo, hi] : rows[n]) free &= g.hi < lo - 14 || g.lo > hi + 14;
      if (free) { rows[n].push_back({g.lo, g.hi}); g.level = (int)n; break; }
    }
  levels = (int)rows.size();
  return G;
}

float CableLane::need() const {
  if (fP->opts.cableCurved) return kMin;
  int n = 0;
  plan(cables(), [](int t) { return t * 100.f; }, n);
  return std::min(kMax, kMin + 12 * std::max(0, n - 1));
}
constexpr float kChannelsKeep = 300;  // the lane takes more than its least height only from what the channels have over this
float CableLane::wantedHeight(float bodyH) const { return std::clamp(need(), kMin, std::max(kMin, bodyH - kChannelsKeep)); }

// ============================================================================================ geometry

int CableLane::stripOf(int t) const {
  const auto& st = fP->strips();
  while (t > 0 && t < (int)st.size() && st[t]->hidden()) --t;
  return t;
}
float CableLane::xOf(int t) const {
  t = stripOf(t);
  if (t < 0 || t >= (int)fP->strips().size()) return 0;
  return fP->strips()[t]->winRect().centerX() - winRect().left();
}
SkPoint CableLane::dot(int t) const {
  if (t < 0) return {fP->master() ? fP->master()->winRect().centerX() - winRect().left() : 0, kDotY};
  return {xOf(t), kDotY};
}
int CableLane::dotAt(SkPoint p) const {
  if (std::fabs(p.y() - kDotY) > 8 || p.y() < kHandleH) return -1;
  const SkRect a = fP->stripsArea()->winRect();
  if (p.x() + winRect().left() > a.right()) return -1;
  for (int i = 0; i < (int)fP->strips().size(); ++i)
    if (!fP->strips()[i]->hidden() && std::fabs(p.x() - xOf(i)) < 8) return i;
  return -1;
}
int CableLane::targetAt(SkPoint w) const {
  if (w.y() > winRect().bottom()) return -2;
  if (MixerStrip* m = fP->master(); m && w.x() >= m->winRect().left() && w.x() <= m->winRect().right()) return -1;
  if (!fP->stripsArea()->winRect().contains(w.x(), std::min(w.y(), fP->stripsArea()->winRect().bottom() - 1))) return -2;
  for (int i = 0; i < (int)fP->strips().size(); ++i) {
    const SkRect r = fP->strips()[i]->winRect();
    if (!fP->strips()[i]->hidden() && w.x() >= r.left() - 2 && w.x() <= r.right() + 2) return i;
  }
  return -2;
}
int CableLane::cableAt(SkPoint p) const {
  int best = -1;
  float bd = 5;
  for (size_t i = 0; i < fDrawn.size(); ++i)
    for (size_t k = 0; k + 1 < fDrawn[i].pts.size(); ++k) {
      const SkPoint a = fDrawn[i].pts[k], b = fDrawn[i].pts[k + 1], d = b - a;
      const float l2 = d.x() * d.x() + d.y() * d.y();
      const float t = l2 > 0 ? std::clamp(((p.x() - a.x()) * d.x() + (p.y() - a.y()) * d.y()) / l2, 0.f, 1.f) : 0;
      const float q = std::hypot(p.x() - a.x() - t * d.x(), p.y() - a.y() - t * d.y());
      if (q < bd) { bd = q; best = (int)i; }
    }
  return best;
}
SkPoint CableLane::onCable(size_t i) const {  // the middle of its first stretch: the part no other cable shares
  if (i >= fDrawn.size() || fDrawn[i].pts.size() < 2) return {0, 0};
  const auto& p = fDrawn[i].pts;
  return {(p[0].x() + p[1].x()) / 2, p[0].y() + (p[1].y() - p[0].y()) * 0.8f};
}

// ============================================================================================ drawing

void CableLane::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const Theme& th = x.th;
  song::Song* S = fP->song();
  fDrawn.clear();
  c->drawRect(b, fillP(mix(th.panel, SK_ColorBLACK, 0.8f)));
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b.centerX() - 16, 0.5f, 32, 2), 1, 1), fillP(withAlpha(th.mut, fSizing ? 1.f : 0.6f)));
  if (!S) return;
  const SkRect a = fP->stripsArea()->winRect().makeOffset(-winRect().left(), 0);
  c->save();
  c->clipRect(SkRect::MakeLTRB(a.left(), 0, a.right(), b.bottom() - kLegendH));
  const std::vector<Cable> L = cables();
  if (fP->opts.cableCurved) drawCurved(c, x, L);
  else drawTidy(c, x, L);
  if (fHover >= 0 && fHover < (int)fDrawn.size()) {
    const Drawn& d = fDrawn[fHover];
    c->drawPath(d.path, cableP(withAlpha(strip::shownCol(S->tracks[d.c.from].color), 0.35f), d.c.kind, 5, false));
    c->drawPath(d.path, cableP(strip::shownCol(S->tracks[d.c.from].color), d.c.kind, 0.8f));
  }
  auto sock = [&](SkPoint p, SkColor col) {
    c->drawCircle(p, 5, fillP(th.panel));
    SkPaint s = fillP(col);
    s.setStroke(true);
    s.setStrokeWidth(1.6f);
    c->drawCircle(p, 4.2f, s);
  };
  for (int i = 0; i < (int)S->tracks.size() && i < (int)fP->strips().size(); ++i)
    if (!fP->strips()[i]->hidden()) sock(dot(i), strip::shownCol(S->tracks[i].color));
  c->restore();
  sock(dot(-1), th.ink);
}

void CableLane::drawTidy(SkCanvas* c, const Ctx& x, const std::vector<Cable>& L) {
  song::Song* S = fP->song();
  const float sy = kDotY, top = sy + 7, y0 = sy + 18, H = bounds().height() - kLegendH;
  std::vector<Group> G = plan(L, [this](int t) { return xOf(t); }, fLevels);
  const float gap = fLevels > 1 ? std::clamp((H - 5 - y0) / (fLevels - 1), 3.f, 44.f) : 0;
  std::map<int, int> into, intoAt, outOf, outAt;
  for (const Group& g : G) {
    ++into[g.to];
    for (size_t i : g.it) ++outOf[stripOf(L[i].from)];
  }
  const SkColor under = mix(x.th.panel, SK_ColorBLACK, 0.8f);
  for (const Group& g : G) {
    const float xT = g.x + (intoAt[g.to]++ - (into[g.to] - 1) / 2.f) * 8, y = y0 + g.level * gap;
    const SkColor tc = strip::shownCol(S->tracks[g.to].color);
    const float r = std::max(0.f, std::min(5.f, y - top - 1));
    std::vector<std::pair<size_t, float>> xs;
    float lo = xT, hi = xT;
    for (size_t i : g.it) {
      const int s = stripOf(L[i].from), n = outOf[s];
      const float w = fP->strips()[s]->frame().width();
      const float x1 = xOf(L[i].from) + (outAt[s]++ - (n - 1) / 2.f) * std::min(5.f, w * 0.3f / std::max(1, n));
      xs.push_back({i, x1});
      lo = std::min(lo, x1);
      hi = std::max(hi, x1);
    }
    // the shared line, in the colour of the channel it goes into
    SkPath t;
    if (xT <= lo + 0.5f) { t.moveTo(xT, top); t.lineTo(xT, y - r); t.quadTo(xT, y, xT + r, y); }
    else t.moveTo(lo + r, y);
    if (xT >= hi - 0.5f) { t.lineTo(xT - r, y); t.quadTo(xT, y, xT, y - r); t.lineTo(xT, top); }
    else t.lineTo(hi - r, y);
    if (xT > lo + 0.5f && xT < hi - 0.5f) { t.moveTo(xT, y); t.lineTo(xT, top); }
    c->drawPath(t, cableP(under, g.kind, 2.6f, false));
    c->drawPath(t, cableP(tc, g.kind));
    SkPath arrow;
    arrow.moveTo(xT - 4, sy + 12); arrow.lineTo(xT, sy + 5); arrow.lineTo(xT + 4, sy + 12); arrow.close();
    c->drawPath(arrow, fillP(tc));
    if (gap >= 11 || fLevels == 1) {
      const bool right = xT >= hi - 0.5f;
      txt(c, x, std::string(kKinds[g.kind].line) + " to " + S->tracks[g.to].name, right ? xT - 9 : xT + 9, y - 3.5f, 9, tc, right);
    }
    for (auto& [i, x1] : xs) {
      const Cable& k = L[i];
      const float s = x1 < xT ? 1 : -1, rr = std::min(r, std::fabs(xT - x1) / 2);
      const float op = k.kind == Cable::Send ? 0.55f + 0.45f * std::min(1., k.level / 0.7) : k.off ? 0.4f : 1;
      SkPath d, full;
      d.moveTo(x1, sy); d.lineTo(x1, y - rr); d.quadTo(x1, y, x1 + s * rr, y);
      full = d;
      full.lineTo(xT - s * rr, y); full.quadTo(xT, y, xT, y - rr); full.lineTo(xT, top);
      c->drawPath(d, cableP(under, k.kind, 2.6f, false));
      c->drawPath(d, cableP(withAlpha(strip::shownCol(S->tracks[k.from].color), op), k.kind));
      fDrawn.push_back({k, full, {{x1, sy}, {x1, y}, {xT, y}, {xT, top}}});
    }
  }
}

void CableLane::drawCurved(SkCanvas* c, const Ctx& x, const std::vector<Cable>& L) {
  song::Song* S = fP->song();
  const float sy = kDotY, maxSag = std::max(6.f, bounds().height() - kLegendH - sy - 5);
  fLevels = 1;
  std::map<int, int> into, intoAt, outOf, outAt;
  auto ok = [&](const Cable& k) { return shows(k) && stripOf(k.from) != stripOf(k.to); };
  for (const Cable& k : L) if (ok(k)) { ++into[stripOf(k.to)]; ++outOf[stripOf(k.from)]; }
  const SkColor under = mix(x.th.panel, SK_ColorBLACK, 0.8f);
  for (const Cable& k : L) {
    if (!ok(k)) continue;
    const int a = stripOf(k.from), b = stripOf(k.to);
    const float wa = fP->strips()[a]->frame().width(), wb = fP->strips()[b]->frame().width();
    const float x1 = xOf(a) + (outAt[a]++ - (outOf[a] - 1) / 2.f) * std::min(4.f, wa * 0.3f / outOf[a]);
    const float x2 = xOf(b) + (intoAt[b]++ - (into[b] - 1) / 2.f) * std::min(9.f, wb * 0.5f / into[b]);
    const float dx = std::fabs(x2 - x1);
    const float sag = std::clamp(maxSag * (1 - std::exp(-dx / 240)) + 5 - (dx > 160 ? (k.from % 4) * 3 : 0) + (k.kind == Cable::Out ? -2 : k.kind == Cable::Side ? 3 : 0), 5.f, maxSag);
    const float op = k.kind == Cable::Send ? 0.5f + 0.5f * std::min(1., k.level / 0.7) : k.off ? 0.4f : 1;
    const float s = sag * 1.33f;
    SkPath d;
    d.moveTo(x1, sy);
    d.cubicTo(x1, sy + s, x2, sy + s, x2, sy);
    const SkColor col = strip::shownCol(S->tracks[k.from].color);
    c->drawPath(d, cableP(under, k.kind, 2.6f, false));
    c->drawPath(d, cableP(withAlpha(col, op), k.kind));
    c->drawCircle(x2, sy, 2.6f, fillP(col));
    std::vector<SkPoint> pts;
    for (int i = 0; i <= 20; ++i) {
      const float t = i / 20.f, u = 1 - t;
      pts.push_back({x1 * (u * u * u + 3 * u * u * t) + x2 * (3 * u * t * t + t * t * t), sy + s * 3 * u * t});
    }
    fDrawn.push_back({k, d, std::move(pts)});
  }
}

// ============================================================================================ the hand

void CableLane::hover(int i) {
  if (i == fHover) return;
  fHover = i;
  song::Song* S = fP->song();
  if (i >= 0 && S) {
    const Cable& c = fDrawn[i].c;
    std::string what = c.kind == Cable::Send ? "send at " + percent(c.level) : c.kind == Cable::Out ? "plays through it" : c.mod >= 0 ? "sidechain follower" : "sidechain of an effect";
    if (c.off) what += " (switched off)";
    tip = S->tracks[c.from].name + " to " + S->tracks[c.to].name + ": " + what + ". Click to change or remove.";
    fP->markStrips(stripOf(c.from), stripOf(c.to), strip::shownCol(S->tracks[c.from].color));
  } else {
    tip.clear();
    fP->markStrips(-2, -2, 0);
  }
  invalidate();
}

void CableLane::hoverChanged() { if (!hovered() && fDragFrom < 0) hover(-1); }

Cursor CableLane::cursorAt(SkPoint p, uint32_t) const { return fSizing || (fDragFrom < 0 && p.y() < 7 && dotAt(p) < 0) ? Cursor::SizeV : Cursor::None; }
std::string CableLane::hintAt(SkPoint p) const { return p.y() < 7 && dotAt(p) < 0 ? "Channels' height \xC2\xB7 Drag: the levels, faders and pictures get taller or shorter" : ""; }

bool CableLane::scroll(const ScrollEvent& e, SkPoint) {
  fP->scrollStrips(std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy);
  return true;
}

bool CableLane::pointer(const PointerEvent& e, SkPoint p) {
  const SkRect w = winRect();
  const SkPoint win{w.left() + p.x(), w.top() + p.y()};
  if (e.kind == PointerEvent::Down) {
    if (e.button != 0) return true;
    fDown = win;
    fMoved = false;
    if (int d = dotAt(p); d >= 0) { hover(-1); fDragFrom = d; return true; }
    if (int i = cableAt(p); i >= 0) { openCable(Cable(fDrawn[i].c), win); return true; }
    if (p.y() < 7) {  // the handle between the channels and the lane: the channels' height
      fSizing = true;
      fPanelH0 = fP->panelHeight();
      fBody0 = fP->channelsHeight();
      fLane0 = bounds().height();
      invalidate();
    }
    return true;
  }
  if (fSizing) {
    // Ilja, 24 Dec 2026: this handle resizes "the levels and everything", not the cables. The channels' foot follows the
    // pointer, the Mixer grows or shrinks with it, and the lane under them stays as tall as its cables need.
    if (e.kind == PointerEvent::Move) {
      const float to = std::max(60.f, fBody0 + std::round(win.y() - fDown.y()));
      const float around = fPanelH0 - fBody0 - fLane0;  // what is neither channels nor lane
      fP->setPanelHeight(to + around + (to >= kChannelsKeep ? need() : kMin));
    } else {
      fSizing = false;
      fP->optsChanged();
      if (fP->onPlace) fP->onPlace(fP->place().x(), fP->place().y(), fP->savedWidth(), fP->panelHeight());
    }
    return true;
  }
  if (fDragFrom >= 0) {
    song::Song* S = fP->song();
    if (e.kind == PointerEvent::Move) {
      if (!fMoved && std::hypot(win.x() - fDown.x(), win.y() - fDown.y()) < 4) return true;
      fMoved = true;
      const SkRect a = fP->stripsArea()->winRect();
      if (win.x() < a.left() + 36) fP->scrollStrips(14);
      else if (win.x() > a.right() - 36 && win.x() < a.right()) fP->scrollStrips(-14);
      const SkPoint d = dot(fDragFrom);
      fP->dragCable({w.left() + d.x(), w.top() + d.y()}, win, strip::shownCol(S->tracks[fDragFrom].color));
      const int t = targetAt(win);
      bool any = false;
      if (t != -2 && t != fDragFrom) for (const MenuItem& m : connectItems(fDragFrom, t)) any |= m.run && !m.disabled;
      if (t == -2 || t == fDragFrom) fP->markStrips(-2, -2, 0);
      else fP->markStrips(t, -2, any ? fP->window()->theme().ok : fP->window()->theme().rec);
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      const int from = std::exchange(fDragFrom, -1);
      fP->dragCable({0, 0}, {0, 0}, 0);
      fP->markStrips(-2, -2, 0);
      if (!S || from >= (int)S->tracks.size()) return true;
      const std::string A = S->tracks[from].name;
      if (!fMoved) { window()->notify("Drag from this dot to another channel to connect " + A, 0); return true; }
      const int t = targetAt(win);
      if (t == -2 || t == from) return true;
      std::vector<MenuItem> it = connectItems(from, t);
      if (it.empty()) { window()->notify(t < 0 ? A + " already plays into the Master" : "Nothing to connect here", 0); return true; }
      MenuItem head{"Connect " + A + " to " + (t < 0 ? "Master" : S->tracks[t].name)};
      head.head = true;
      it.insert(it.begin(), head);
      fP->lastLayer = openMenu(*window(), it, win);
    }
    return true;
  }
  if (e.kind == PointerEvent::Move) { hover(dotAt(p) >= 0 ? -1 : cableAt(p)); return true; }
  return e.kind == PointerEvent::Up;
}

// ============================================================================================ changes

std::vector<MenuItem> CableLane::connectItems(int a, int b) {
  std::vector<MenuItem> it;
  song::Song* S = fP->song();
  if (!S || a < 0 || a == b || a >= (int)S->tracks.size() || b >= (int)S->tracks.size()) return it;
  const song::Track A = S->tracks[a];
  const std::string out = A.out.empty() ? A.grp : A.out;
  MixerPanel* P = fP;
  auto grey = [](std::string s) { MenuItem m{std::move(s)}; m.disabled = true; return m; };
  if (b < 0) {
    if (!out.empty() && out != "master")
      it.push_back({"Output to Master", [P, a] { P->song()->label("Output to Master"); P->song()->setOut(a, "master"); ++P->cablesMade; P->commit(true); }});
    return it;
  }
  const song::Track B = S->tracks[b];
  if (B.kind == "return" && A.kind != "return") {
    Cable have{Cable::Send, a, b};
    for (auto& [r, lv] : A.sends) if (r == B.id) have.level = lv;
    if (have.level > 0) it.push_back({"Change the send to " + B.name + "…", [this, have] { openCable(have, {-1, -1}); }});
    else it.push_back({"Send to " + B.name, [P, a, B] {
      song::Song* s = P->song();
      s->label("Send to " + B.name);
      s->setSend(a, B.id, 0.5);
      if (P->opts.sendPre) { s->amendNext(); s->setSendPre(a, B.id, true); }
      ++P->cablesMade;
      P->commit(true);
    }});
  }
  if (B.kind == "group" && A.kind != "return") {
    if (out == B.id) it.push_back(grey("Already plays through " + B.name));
    else if (!S->outLoops(a, B.id))
      it.push_back({"Output to " + B.name, [P, a, B] { P->song()->label("Output to " + B.name); P->song()->setOut(a, B.id == P->song()->tracks[a].grp ? "" : B.id); ++P->cablesMade; P->commit(true); }});
  }
  // sidechains: what is there on B can listen to A, or something new
  if (!it.empty()) it.push_back({"-"});
  it.push_back(grey("Sidechain into " + B.name));
  auto edit = [P, b](const std::string& label, std::function<bool(Value&)> f, bool reload) {
    P->song()->editTrack(b, label.c_str(), f);
    ++P->cablesMade;
    P->screen()->edited(reload);
  };
  const Value T = S->trackValue(b), F = T.get("fx"), M = T.get("mods");
  for (size_t j = 0; j < M.size(); ++j) {
    if (M.at(j).get("type").str() != "side") continue;
    const bool cur = M.at(j).get("p").get("src").str() == A.id;
    MenuItem m{"Modulator " + std::to_string(j + 1) + " (sidechain follower) follows " + A.name};
    m.check = true;
    m.checked = m.disabled = cur;
    m.run = [edit, j, A] {
      edit("Sidechain from " + A.name, [j, A](Value& t) {
        Value ms = t.get("mods"), mo = ms.at(j);
        t = fm::objWith(t, fm::key("mods"), withItem(ms, j, fm::objWith(mo, fm::key("p"), fm::objWith(mo.get("p"), fm::key("src"), Value::str(A.id)))));
        return true;
      }, true);
    };
    it.push_back(m);
  }
  const bool loops = dev::feeds(S->value().get("tracks"), B.id, A.id);
  for (size_t j = 0; j < F.size(); ++j) {
    const std::string ty(F.at(j).get("type").str());
    if (ty != "side" && !dev::hasSidechain(ty)) continue;
    const FxInfo* fi = fxInfo(ty);
    const bool cur = sourceOf(F.at(j)) == A.id;
    MenuItem m{std::string(fi ? fi->name : "Effect") + " in slot " + std::to_string(j + 1) + (ty == "side" ? ": mark " + A.name + " as its source" : " listens to " + A.name)};
    m.check = true;
    m.checked = cur;
    m.disabled = cur || (ty != "side" && loops);
    m.run = [edit, j, A] {
      edit("Sidechain from " + A.name, [j, A](Value& t) {
        Value fs = t.get("fx");
        t = fm::objWith(t, fm::key("fx"), withItem(fs, j, dev::withSidechain(fs.at(j), A.id)));
        return true;
      }, true);
    };
    it.push_back(m);
  }
  it.push_back({"New sidechain follower that ducks " + B.name, [edit, A, B] {
    edit("Duck " + B.name + " with " + A.name, [A, B](Value& t) {
      Value mo = dev::newModulator("side");
      fm::ObjBuilder r;
      r.set(fm::key("pid"), Value::str("t:" + B.id + ":vol"));
      r.set(fm::key("d"), Value::num(0.5));
      mo = fm::objWith(mo, fm::key("p"), fm::objWith(mo.get("p"), fm::key("src"), Value::str(A.id)));
      mo = fm::objWith(mo, fm::key("routes"), fm::makeArr({r.build()}));
      Value ms = t.get("mods").isArr() ? t.get("mods") : fm::emptyArr();
      t = fm::objWith(t, fm::key("mods"), withItem(ms, ms.size(), mo));
      return true;
    }, true);
  }});
  it.push_back({"Add a Sidechain effect to " + B.name, [P, edit, A, b] {
    const FxInfo* fi = fxInfo("side");
    if (!fi) return;
    P->song()->label("Add Sidechain");
    P->song()->addFx(b, "side", fi->defaults);
    P->song()->amendNext();
    edit("Add Sidechain", [A](Value& t) {
      Value fs = t.get("fx");
      if (!fs.size()) return false;
      t = fm::objWith(t, fm::key("fx"), withItem(fs, fs.size() - 1, dev::withSidechain(fs.at(fs.size() - 1), A.id)));
      return true;
    }, true);
  }});
  return it;
}

void CableLane::remove(const Cable& c) {
  song::Song* S = fP->song();
  if (!S || c.from >= (int)S->tracks.size() || c.to >= (int)S->tracks.size()) return;
  const std::string B = S->tracks[c.to].id;
  if (c.kind == Cable::Send) { S->label("Stop sending to " + S->tracks[c.to].name); S->removeSend(c.from, B); fP->commit(true); return; }
  if (c.kind == Cable::Out) {  // on to the group around it, else straight to the Master
    const std::string up = S->tracks[c.to].grp;
    S->label("Take out of " + S->tracks[c.to].name);
    S->setOut(c.from, up.empty() ? "master" : up);
    fP->commit(true);
    return;
  }
  S->editTrack(c.to, "Remove the sidechain", [c](Value& t) {
    const char* key = c.mod >= 0 ? "mods" : "fx";
    Value xs = t.get(key);
    const size_t i = (size_t)(c.mod >= 0 ? c.mod : c.fx);
    if (i >= xs.size()) return false;
    t = fm::objWith(t, fm::key(key), withItem(xs, i, c.mod >= 0 ? Value() : dev::withSidechain(xs.at(i), "")));
    return true;
  });
  fP->screen()->edited(true);
}

View* CableLane::openCable(const Cable& c, SkPoint win) {
  song::Song* S = fP->song();
  Window* W = window();
  if (!S || !W) return nullptr;
  const song::Track A = S->tracks[c.from], B = S->tracks[c.to];
  if (c.kind == Cable::Side && c.mod < 0 && c.fx >= 0 && c.fx < (int)B.fx.size() && B.fx[c.fx].type == "duck" && fP->openDuck) {
    fP->openDuck(B.id, B.fx[c.fx].id);  // a Ducker has a window of its own for this, with its source and a way to remove it
    return nullptr;
  }
  if (win.x() < 0) win = {winRect().left() + dot(c.from).x(), winRect().top() + kDotY};
  auto box = std::make_unique<Box>(Box::Panel, 8, true);
  View* P = box.get();
  P->padding(10).gap(7).width(300);
  P->add<Label>(A.name + " to " + B.name, 3, Label::Ink, 700);
  P->add<Label>(kKinds[c.kind].name, 1, Label::Lab);
  MixerPanel* M = fP;
  std::string rm;
  if (c.kind == Cable::Send) {
    P->add<Label>("A copy of " + A.name + " goes to the return " + B.name + ". This is the same amount as its bar under Sends.", 2)->width(280);
    View* r = P->add<View>();
    r->row().gap(8).alignItems(1);
    r->add<Label>("Send level", 2);
    Slider* s = r->add<Slider>(150);
    Label* n = r->add<Label>(percent(c.level), 2, Label::Ink);
    s->defaultValue = 0.5f;
    s->onRelease = true;
    s->setValue((float)c.level);
    s->onDrag = [M, n, A, B](float v) { n->setText(percent(v)); M->live(B.id, "send", v, A.id); };
    s->onChange = [M, n, A, B](float v) {
      song::Song* q = M->song();
      const int a = q ? q->trackIndex(A.id) : -1;
      if (a < 0) return;
      n->setText(percent(v));
      bool had = false;
      for (auto& [id, lv] : q->tracks[a].sends) had |= id == B.id && lv > 0;
      q->label("Send to " + B.name);
      q->setSend(a, B.id, v);
      M->commit(!had || v <= 0);
    };
    rm = "Stop sending";
  } else if (c.kind == Cable::Out) {
    P->add<Label>(A.name + " plays through the group " + B.name + ": its sound goes through the effects and fader of " + B.name + ".", 2)->width(280);
    const int up = S->trackIndex(B.grp);
    rm = "Take out of " + B.name + " (to " + (up >= 0 ? S->tracks[up].name : "Master") + ")";
  } else if (c.mod >= 0) {
    P->add<Label>("A sidechain follower on " + B.name + " follows the level of " + A.name + (c.off ? " (switched off)." : "."), 2)->width(280);
    if (!S->trackValue(c.to).get("mods").at((size_t)c.mod).get("routes").size())
      P->add<Label>("It moves nothing yet: open it in the devices and pick a knob.", 1, Label::Lab)->width(280);
    rm = "Remove the follower";
  } else {
    const std::string ty = c.fx < (int)B.fx.size() ? B.fx[c.fx].type : "";
    const FxInfo* fi = fxInfo(ty);
    P->add<Label>(ty == "side" ? "The Sidechain effect on " + B.name + " has " + A.name + " marked as its source. It pumps in time with the song."
                               : std::string(fi ? fi->name : "An effect") + " on " + B.name + " listens to " + A.name + (c.off ? " (switched off)." : "."), 2)->width(280);
    rm = "Remove the source";
  }
  View* row = P->add<View>();
  row->row().gap(6);
  if (c.kind != Cable::Send)
    row->add<Button>("Show " + B.name, [W, P, M, B] {
      const int b = M->song() ? M->song()->trackIndex(B.id) : -1;
      W->closeLayer(P);
      if (b < 0) return;
      M->screen()->selectTrack(b);
      if (M->goDevice) M->goDevice(b, "");
    });
  row->add<Button>(rm, [this, W, P, c] { W->closeLayer(P); remove(c); });
  const float h = 150;
  const float px = std::clamp(win.x() + 10, 4.f, std::max(4.f, W->size().width() - 306)), py = std::clamp(win.y() - h - 10, 4.f, std::max(4.f, W->size().height() - h - 6));
  return fP->lastLayer = W->openLayer(std::move(box), {px, py});
}

}  // namespace fn::ui
