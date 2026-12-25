// Fortuan Native (task NGP7 part B): views over the whole song: phrases and the DJ check (arr.phrases), the build
// designer (arr.build), the energy arc and the drawn target line (ni.energyArc, ni.drawArc), the harmonic ruler
// (ni.harmonicRuler) and the guided tour (help.tour). The frequency map, kick and bass and the levels are pages of the Mix
// check (mixcheck.cpp).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "arrange/arrange.h"

#include "../../dsp/al_level.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "json.h"
#include "rest/analysis.h"
#include "rest/mixstore.h"
#include "rest/references.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "spectral/view.h"
#include "core/safe_text.h"
#include "core/ui/label_text.h"

namespace fn::rest {

using fm::Value;
using frame::Json;
using ui::withAlpha;

namespace {
SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint lineP(SkColor c, float w = 1.5f) { SkPaint p; p.setColor(c); p.setAntiAlias(true); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }

// ---------------------------------------------------------------- what the timeline shows over the clips
struct Over {
  bool phrases = false, arc = false;
  int len = 16, off = 0;
  // the energy arc, per beat from the song's start, each smoothed over 4 beats: energy 0..1, loudness (LUFS), tracks playing,
  // brightness (Hz), and loudness and brightness as 0..1
  std::vector<double> energy, loud, count, bright, loud1, bright1;
  double tracks = 1;                // how many could play
  double lo = 0, hi = 1;            // the song's own range (5th to 95th percentile), for the comparison curve
  // what they are made of, per beat: power (K-weighted), tracks playing, brightness as a sum and its weight; known = measured
  std::vector<double> pw, cnt, num, den;
  std::vector<char> known;
  MixStore::Snap of;                // the newest piece in them
  const void* song = nullptr;
};
Over& over() { static Over o; return o; }

// the drawn target: S.eArc = [64 values 0..1] over the whole song
std::vector<double> target(const song::Song& s) {
  std::vector<double> v;
  Value A = s.value().get("eArc");
  for (size_t i = 0; i < A.size(); ++i) v.push_back(std::clamp(A.at(i).num(), 0.0, 1.0));
  return v;
}
double targetAt(const std::vector<double>& t, double u) {  // u 0..1 over the song
  if (t.empty()) return -1;
  const double x = std::clamp(u, 0.0, 1.0) * (t.size() - 1);
  const size_t i = std::min(t.size() - 2, (size_t)x);
  return t.size() == 1 ? t[0] : t[i] + (t[i + 1] - t[i]) * (x - i);
}

void redraw(AppCore& app) { if (app.arrangement()) app.arrangement()->viewChanged(); }

void paintOver(const song::Song& s, SkCanvas* c, const SkRect& r, double x0, double ppb, SkColor accent) {
  Over& o = over();
  auto X = [&](double beat) { return (float)((beat - x0) * ppb); };
  if (o.phrases) {
    const double end = songEndBeat(s);
    int n = 0;
    for (double b = o.off * 4.0; b <= end + 1e-9; b += o.len * 4.0, ++n) {
      const float x = X(b);
      if (x < -2 || x > r.width() + 2) continue;
      c->drawRect(SkRect::MakeXYWH(std::round(x) - 0.5f, 0, n % 4 == 0 ? 2.f : 1.f, r.height()), fillP(withAlpha(accent, 0.45f)));
    }
  }
}

// ---------------------------------------------------------------- the energy arc: its own lane under the ruler, as in the old app
constexpr const char* kArcTip = "Energy arc: how much is going on over the song, from three things measured on every track: loudness (cyan), how many tracks play "
    "(violet) and brightness (amber). Energy is a made-up blend of them: 55% loudness, 25% tracks playing, 20% brightness. Point at it to see the three apart, "
    "click to move the playhead there, right-click to compare with a typical arc.";
constexpr SkColor kLoudC = 0xff4cc9f0, kCountC = 0xffb583ff, kBrightC = 0xffffb547;

double pctOf(std::vector<double> v, double q) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  return v[std::min(v.size() - 1, (size_t)(q * (v.size() - 1)))];
}

// the measurements (mixstore.h) as the arc's lines
void calcArc(AppCore& app) {
  Over& o = over();
  song::Song* S = songOf(app);
  const MixStore::Snap m = MixStore::of(app, MixStore::Arc).latest();
  if (m == o.of && o.song == S) return;
  if (o.song != S) { const bool ph = o.phrases, ar = o.arc; const int l = o.len, f = o.off; o = Over{}; o.phrases = ph; o.arc = ar; o.len = l; o.off = f; o.song = S; }
  o.of = m;
  const int n = S ? (int)std::ceil(songEndBeat(*S) - 1e-6) : 0;
  for (auto* v : {&o.energy, &o.loud, &o.count, &o.bright, &o.loud1, &o.bright1}) v->clear();
  for (auto* v : {&o.pw, &o.cnt, &o.num, &o.den}) v->resize((size_t)n);
  o.known.resize((size_t)n);
  const int mi = m ? m->find("@master") : -1;
  if (mi < 0 || !S) return;
  const al::mm::Track& M = m->r.tracks[(size_t)mi];
  const int at0 = (int)m->from, np = std::min(n - at0, (int)std::ceil(m->to - m->from - 1e-6));
  auto power = [&](const al::mm::Track& t, int b) {
    const size_t from = (size_t)std::max(0.0, m->secAt(at0 + b) / al::mm::kPowSec), to = (size_t)std::max(0.0, m->secAt(at0 + b + 1) / al::mm::kPowSec);
    double s = 0;
    int c = 0;
    for (size_t i = from; i < std::min(t.powOut.size(), std::max(from + 1, to)); ++i) { s += t.powOut[i]; ++c; }
    return c ? s / c : 0.0;
  };
  int own = 0;
  for (auto& t : S->tracks) own += !t.bus && !t.group && !t.clips.empty();
  o.tracks = std::max(1, own);
  for (int b = 0; b < np; ++b) o.cnt[(size_t)(at0 + b)] = o.num[(size_t)(at0 + b)] = o.den[(size_t)(at0 + b)] = 0;
  for (auto& t : S->tracks) {
    if (t.bus || t.group || t.clips.empty()) continue;
    const int k = m->find(t.id);
    if (k >= 0) for (int b = 0; b < np; ++b) o.cnt[(size_t)(at0 + b)] += power(m->r.tracks[(size_t)k], b) > 1e-5;  // about -50 LUFS
  }
  for (int b = 0; b < np; ++b) {
    const size_t g = (size_t)(at0 + b);
    o.pw[g] = power(M, b);
    o.known[g] = 1;
    const int s = std::min(M.specs() - 1, (int)(m->secAt(at0 + b + 0.5) / al::mm::kSpecSec));
    for (int q = 0; s >= 0 && q < al::mm::kBandsN; ++q) {
      const size_t at = (size_t)s * al::mm::kBandsN + (size_t)q;
      const double p = std::pow(10, M.mid[at] / 10) + std::pow(10, M.side[at] / 10);
      o.num[g] += p * al::mm::bandHz(q + 0.5);
      o.den[g] += p;
    }
  }
  std::vector<double> heard;
  for (int b = 0; b < n; ++b) {
    double a = 0, c = 0, u = 0, d = 0;
    int k = 0;
    for (int i = std::max(0, b - 2); i <= std::min(n - 1, b + 1); ++i, ++k) { a += o.pw[(size_t)i]; c += o.cnt[(size_t)i]; u += o.num[(size_t)i]; d += o.den[(size_t)i]; }
    const double L = a / k > 1e-9 ? 10 * std::log10(a / k) - 0.691 : -120, br = L > -90 && d > 0 ? u / d : 0;
    o.loud.push_back(L);
    o.count.push_back(c / k);
    o.bright.push_back(br);
    o.loud1.push_back(std::clamp((L + 36) / 30, 0.0, 1.0));
    o.bright1.push_back(br > 0 ? std::clamp(std::log2(br / 150) / std::log2(40.0), 0.0, 1.0) : 0);
    o.energy.push_back(L > -90 ? .55 * o.loud1.back() + .25 * std::min(1.0, c / k / o.tracks) + .2 * o.bright1.back() : 0);
    if (L > -90) heard.push_back(o.energy.back());
  }
  o.lo = pctOf(heard, .05);
  o.hi = std::max(pctOf(heard, .95), o.lo + .05);
}

// what the dashed line shows, 0..1 at a beat; empty = nothing
struct Compare { std::string name; std::function<double(double)> at; };
Compare compareArc(AppCore& app) {
  const std::string c = app.frame().prefs.text("view.energyArcCompare");
  song::Song* S = songOf(app);
  const double end = std::max(1.0, S ? songEndBeat(*S) : 1.0);
  if (c == "none" || !S) return {};
  auto along = [end](std::vector<std::pair<double, double>> P) {
    return [P, end](double b) {
      const double f = std::clamp(b / end, 0.0, 1.0);
      size_t i = 1;
      while (i + 1 < P.size() && P[i].first < f) ++i;
      return P[i - 1].second + (P[i].second - P[i - 1].second) * std::clamp((f - P[i - 1].first) / std::max(1e-6, P[i].first - P[i - 1].first), 0.0, 1.0);
    };
  };
  if (c == "ref") {
    std::string name;
    const std::vector<double> v = refArc(app, name);
    if (v.size() > 1) {
      std::vector<std::pair<double, double>> P;
      for (size_t i = 0; i < v.size(); ++i) P.push_back({(double)i / (v.size() - 1), v[i]});
      return {name, along(P)};
    }
    if (!name.empty()) return {};  // still being measured
  }
  // the song's sections when all have names it knows: the level at the start and the end of each
  struct Known { const char* words; double a, b; };
  static const Known kn[] = {{"build|rise|riser|pre-drop|predrop|pre drop|lift|tension", .45, .85}, {"drop|main|climax|chorus|peak|hook", .95, .95}, {"break|bridge|calm|ambient|interlude", .4, .4},
                             {"intro|start", .25, .55}, {"outro|ending|end", .6, .2}, {"verse|groove", .65, .65}};
  auto know = [&](std::string n) -> const Known* {
    for (char& ch : n) ch = (char)std::tolower((unsigned char)ch);
    for (auto& k : kn)
      for (std::string w = k.words; !w.empty();) {
        const size_t p = w.find('|');
        if (n.find(w.substr(0, p)) != std::string::npos) return &k;
        w = p == std::string::npos ? "" : w.substr(p + 1);
      }
    return nullptr;
  };
  auto secs = S->sections;
  std::sort(secs.begin(), secs.end(), [](auto& a, auto& b) { return a.start < b.start; });
  if (secs.size() >= 2 && std::all_of(secs.begin(), secs.end(), [&](auto& q) { return know(q.name); })) {
    std::vector<std::pair<double, double>> P;
    for (auto& q : secs) { const Known* k = know(q.name); P.push_back({q.start / end, k->a}); P.push_back({(q.start + q.len) / end, k->b}); }
    return {"typical", along(P)};
  }
  // a typical psytrance arc: intro, build, drop, break, build, second drop, outro
  return {"typical", along({{0, .25}, {.1, .5}, {.17, .8}, {.18, .95}, {.42, .95}, {.44, .4}, {.55, .45}, {.62, .85}, {.63, 1}, {.88, 1}, {.9, .6}, {1, .2}})};
}

void showArc(AppCore& app, bool on);
class ArcLane : public View {
 public:
  explicit ArcLane(AppCore& app) : fApp(app) { grow(); clips = true; outset = 0; tip = kArcTip; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = bounds();
    const float w = r.width(), h = r.height(), top = 5, bh = h - 10;
    c->clipRect(r);
    c->drawRect(r, fillP(x.th.display));
    c->drawRect(SkRect::MakeXYWH(0, h - 1, w, 1), fillP(x.th.line));
    song::Song* S = songOf(fApp);
    if (!S) return;
    Over& o = over();
    const ui::ArrView& v = fApp.arrangement()->view();
    auto X = [&](double b) { return (float)((b - v.x0) * v.ppb); };
    auto Y = [&](double k) { return top + (float)(1 - k) * bh; };
    c->drawRect(SkRect::MakeXYWH(0, std::round(Y(.5)), w, 1), fillP(withAlpha(x.th.ink, .08f)));
    for (auto& s : S->sections) c->drawRect(SkRect::MakeXYWH(std::round(X(s.start)), 0, 1, h - 1), fillP(withAlpha(x.th.ink, .15f)));
    const int n = (int)o.energy.size(), st = std::max(1, (int)(1 / std::max(v.ppb, 1e-6)));
    const int b0 = std::max(0, (int)v.x0 - 2) / st * st, b1 = std::min(n, (int)(v.x0 + w / v.ppb) + 3);
    auto path = [&](const std::function<double(int)>& f, bool closed) {  // one point per step, the largest in it
      SkPath p;
      float last = 0;
      bool pen = false;
      for (int b = b0; b < b1; b += st) {
        if (!closed && !o.known[(size_t)b]) { pen = false; continue; }
        double m = 0;
        for (int i = b; i < std::min(b1, b + st); ++i) m = std::max(m, f(i));
        last = X(b + st / 2.0);
        if (pen) p.lineTo(last, Y(m));
        else if (closed) { p.moveTo(last, Y(0)); p.lineTo(last, Y(m)); }
        else p.moveTo(last, Y(m));
        pen = true;
      }
      if (closed && b1 > b0) { p.lineTo(last, Y(0)); p.close(); }
      return p;
    };
    for (int b = b0; b < b1; ++b) {  // not measured yet
      if (o.known[(size_t)b]) continue;
      int e = b;
      while (e < b1 && !o.known[(size_t)e]) ++e;
      c->drawRect(SkRect::MakeLTRB(X(b), 1, X(e), h - 2), fillP(withAlpha(x.th.ink, .05f)));
      b = e;
    }
    const Compare cmp = compareArc(fApp);
    auto cmpAt = [&](double b) { return o.lo + (o.hi - o.lo) * cmp.at(b); };
    if (n) {
      auto E = [&](int i) { return o.energy[(size_t)i]; };
      c->drawPath(path(E, true), fillP(withAlpha(x.th.accent, .22f)));
      if (cmp.at) {
        const SkPath p = path([&](int i) { return cmpAt(i + .5); }, false);
        SkPaint q = lineP(withAlpha(x.th.ink, .6f), 1);
        const float dash[] = {4, 3};
        q.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(dash, 2), 0));
        c->drawPath(p, q);
      }
      c->drawPath(path(E, false), lineP(x.th.ink, 1.2f));
      if (fHov >= 0 || fApp.frame().prefs.flag("view.energyArcParts")) {
        c->drawPath(path([&](int i) { return o.loud1[(size_t)i]; }, false), lineP(kLoudC, 1));
        c->drawPath(path([&](int i) { return std::min(1.0, o.count[(size_t)i] / o.tracks); }, false), lineP(kCountC, 1));
        c->drawPath(path([&](int i) { return o.bright1[(size_t)i]; }, false), lineP(kBrightC, 1));
      }
      // the drawn target, and where the song falls short of it
      if (auto t = target(*S); !t.empty()) {
        const double end = std::max(1.0, songEndBeat(*S));
        c->drawPath(path([&](int i) { return targetAt(t, (i + .5) / end); }, false), lineP(x.th.warn, 1.5f));
        for (int b = b0; b < b1; b += st) if (o.known[(size_t)b] && E(b) + .12 < targetAt(t, (b + .5) / end)) c->drawRect(SkRect::MakeLTRB(X(b), h - 5, X(b + st), h - 1), fillP(x.th.over));
      }
    }
    const std::string state = MixStore::of(fApp, MixStore::Arc).status();
    if (fHov >= 0 && fHov < n) readOut(c, x, X(fHov + .5), cmp.at ? cmp.name + " " + std::to_string((int)std::lround(100 * cmpAt(fHov + .5))) : "");
    else if (const std::string s = !state.empty() ? state : !n ? "Nothing to measure yet: add clips and the energy arc follows the song." : cmp.at ? "- - " + (cmp.name == "typical" ? "typical arc" : cmp.name) : ""; !s.empty())
      drawText(c, x, s, w - 6, 13, 10, x.th.mut, true);
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (!songOf(fApp)) return false;
    ui::ArrangeScreen* A = fApp.arrangement();
    const int b = std::max(0, (int)std::floor(A->view().x0 + p.x() / A->view().ppb));
    if (e.kind == PointerEvent::Leave) { point(-1); return false; }
    if (e.kind == PointerEvent::Move) { point(b); return true; }
    if (e.kind != PointerEvent::Down) return false;
    if (e.button == 1) menu({winRect().left() + p.x(), winRect().top() + p.y()});
    else if (e.button == 0) A->locate(b);
    return true;
  }
  void hoverChanged() override { if (!hovered()) point(-1); }
  void menu(SkPoint at) {
    AppCore* ap = &fApp;
    frame::Prefs* P = &fApp.frame().prefs;
    std::string name;
    if (P->text("view.energyArcCompare") != "ref") refName(fApp, name); else refArc(fApp, name);
    std::vector<ui::MenuItem> v;
    auto add = [&](std::string l, bool check, bool on, bool off, std::function<void()> f) {
      ui::MenuItem m;
      m.label = std::move(l); m.check = check; m.checked = on; m.disabled = off; m.run = std::move(f);
      v.push_back(std::move(m));
    };
    const std::string now = P->text("view.energyArcCompare");
    auto cmp = [&](const char* id, std::string l, bool off) { add(std::move(l), true, now == id, off, [ap, P, id] { P->set("view.energyArcCompare", Json(std::string(id))); redraw(*ap); }); };
    add("Energy arc: compare with", false, false, true, nullptr);
    cmp("none", "Nothing", false);
    cmp("typ", "Typical psytrance arc", false);
    cmp("ref", name.empty() ? "A reference track" : "Reference: " + name, name.empty());
    add("-", false, false, false, nullptr);
    add("Always show the three ingredients", true, P->flag("view.energyArcParts"), false, [ap, P] { P->set("view.energyArcParts", Json(!P->flag("view.energyArcParts"))); redraw(*ap); });
    add("Hide the energy arc", false, false, false, [ap] { showArc(*ap, false); });
    ui::openMenu(fApp.ui(), v, at);
  }

 private:
  void point(int b) { if (b != fHov) { fHov = b; invalidate(); } }
  void readOut(SkCanvas* c, const Ctx& x, float at, const std::string& cmp) {
    Over& o = over();
    const size_t b = (size_t)fHov;
    c->drawRect(SkRect::MakeXYWH(std::round(at), 0, 1, bounds().height() - 1), fillP(withAlpha(x.th.ink, .5f)));
    char t[96];
    std::vector<std::pair<std::string, SkColor>> parts;
    const auto pos = songOf(fApp)->sigs.pos(fHov);
    std::snprintf(t, sizeof t, "bar %d.%d", pos.bar + 1, (int)(pos.in * (pos.sig ? pos.sig->d : 4) / 4) + 1);
    parts.push_back({t, x.th.lab});
    if (!o.known[b]) parts.push_back({"not measured yet", x.th.mut});
    else if (o.loud[b] <= -90) parts.push_back({"silent", x.th.mut});
    else {
      parts.push_back({"energy " + std::to_string((int)std::lround(100 * o.energy[b])), x.th.ink});
      std::snprintf(t, sizeof t, "%.1f LUFS", o.loud[b]);
      parts.push_back({t, kLoudC});
      std::snprintf(t, sizeof t, "%d of %d tracks play", (int)std::lround(o.count[b]), (int)o.tracks);
      parts.push_back({t, kCountC});
      if (o.bright[b] >= 1000) std::snprintf(t, sizeof t, "brightness %.1f kHz", o.bright[b] / 1000); else std::snprintf(t, sizeof t, "brightness %.0f Hz", o.bright[b]);
      parts.push_back({t, kBrightC});
      if (!cmp.empty()) parts.push_back({cmp, x.th.mut});
    }
    const SkFont f = x.text.inter(400, 10);
    auto W = [&](const std::string& s) { return utf8::width(f, s); };
    float w = 10;
    for (auto& p : parts) w += W(p.first) + 10;
    float l = at + 8;
    if (l + w > bounds().width() - 4) l = std::max(2.f, at - 8 - w);
    c->drawRoundRect(SkRect::MakeXYWH(l, 3, w, 16), ui::ctlCorner(3), ui::ctlCorner(3), fillP(withAlpha(x.th.tip, .94f)));
    l += 8;
    for (auto& p : parts) { drawText(c, x, p.first, l, 14.5f, 10, p.second == x.th.ink || p.second == x.th.lab || p.second == x.th.mut ? x.th.tipInk : p.second); l += W(p.first) + 10; }
  }
  AppCore& fApp;
  int fHov = -1;
};

// the lane's label under the track headers
class ArcHead : public View {
 public:
  explicit ArcHead(AppCore& app) : fApp(app) { grow(); tip = kArcTip; }
  void paint(SkCanvas* c, const Ctx& x) override {
    labelAt(c, x, "Energy", 10, 16, x.th.fs1, x.th.lab, 48);
    float l = 62;
    for (auto& [s, col] : {std::pair<const char*, SkColor>{"loud", kLoudC}, {"tracks", kCountC}, {"bright", kBrightC}}) {
      c->drawRect(SkRect::MakeXYWH(l, 12, 7, 2), fillP(col));
      drawText(c, x, s, l + 10, 16, 10, x.th.mut);
      l += 48;
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down) return false;
    if (e.button == 1 && fApp.arrangement()->arcRow->children().size()) static_cast<ArcLane*>(fApp.arrangement()->arcRow->children()[0].get())->menu({winRect().left() + p.x(), winRect().top() + p.y()});
    return true;
  }

 private:
  AppCore& fApp;
};

// the measurements come from the shared store: it measures when nothing plays, again after an edit, never while you play
void followArc(AppCore& app) {
  AppCore* ap = &app;
  MixStore& st = MixStore::of(app, MixStore::Arc);
  if (!over().arc && !findSheet("drawArc")) return st.forget(&over());
  st.listen(&over(), [ap] {
    calcArc(*ap);
    ap->arrangement()->arcRow->invalidate();
    if (Sheet* s = findSheet("drawArc")) s->invalidate();
  }, true);
  calcArc(app);
  if (!st.fresh()) st.want();
}
void showArc(AppCore& app, bool on) {
  over().arc = on;
  app.frame().prefs.set("view.energyArc", Json(on));
  ui::ArrangeScreen* A = app.arrangement();
  if (on && A->arcRow->children().empty()) { A->arcRow->add<ArcLane>(app); A->arcHead->add<ArcHead>(app); }
  A->showArcRow(on);
  followArc(app);
}

// ---------------------------------------------------------------- draw your energy line
class ArcView : public View {
 public:
  explicit ArcView(AppCore& app) : fApp(app) { height(180); }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkRect r = bounds();
    c->drawRoundRect(r, ui::ctlCorner(6), ui::ctlCorner(6), fillP(x.th.display));
    song::Song* S = songOf(fApp);
    if (!S) return;
    const double end = songEndBeat(*S);
    // the measured energy
    Over& o = over();
    auto Y = [&](double v) { return r.height() - 8 - (float)v * (r.height() - 16); };
    if (!o.energy.empty()) {
      SkPath p;
      for (size_t i = 0; i < o.energy.size(); ++i) {
        const float xx = (float)((i + 0.5) / end) * r.width();
        if (!i) p.moveTo(xx, Y(o.energy[i])); else p.lineTo(xx, Y(o.energy[i]));
      }
      c->drawPath(p, lineP(withAlpha(x.th.accent, 0.9f), 2));
    }
    auto t = fDraw.empty() ? target(*S) : fDraw;
    if (!t.empty()) {
      SkPath p;
      for (size_t i = 0; i < t.size(); ++i) {
        const float xx = (float)i / (t.size() - 1) * r.width();
        if (!i) p.moveTo(xx, Y(t[i])); else p.lineTo(xx, Y(t[i]));
      }
      c->drawPath(p, lineP(x.th.warn, 2));
    }
    // each part's name in the room up to the next part (task CTX: the names lay over each other)
    const SkFont f = x.text.inter(400, 10);
    auto wide = [&](const std::string& s) { return utf8::width(f, s); };
    for (auto& sec : S->sections) {
      const float xx = (float)(sec.start / end) * r.width();
      float next = r.width();
      for (auto& o2 : S->sections)
        if (o2.start > sec.start) next = std::min(next, (float)(o2.start / end) * r.width());
      c->drawLine(xx, 0, xx, r.height(), lineP(withAlpha(x.th.ink, 0.15f), 1));
      const float room = next - xx - 6;
      std::string name = sec.name;
      if (wide(name) > room) {
        while (!name.empty() && wide(name + "\xE2\x80\xA6") > room) {
          do name.pop_back(); while (!name.empty() && (name.back() & 0xC0) == 0x80);  // whole UTF-8 characters
          if (!name.empty() && (unsigned char)name.back() >= 0xC0) name.pop_back();
        }
        if (name.empty()) continue;
        name += "\xE2\x80\xA6";
      }
      drawText(c, x, name, xx + 3, 12, 10, withAlpha(x.th.ink, 0.6f));
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    song::Song* S = songOf(fApp);
    if (!S) return false;
    if (e.kind == PointerEvent::Down && e.button == 0) {
      fDraw = target(*S);
      if (fDraw.size() != 64) fDraw.assign(64, 0.5);
      fLast = -1;
    }
    if ((e.kind == PointerEvent::Down && e.button == 0) || (e.kind == PointerEvent::Move && !fDraw.empty())) {
      const int i = std::clamp((int)std::lround(p.x() / std::max(1.f, bounds().width()) * 63), 0, 63);
      const double v = std::clamp(1.0 - (p.y() - 8) / std::max(1.f, bounds().height() - 16), 0.0, 1.0);
      if (fLast >= 0) {  // fill the cells between two pointer points
        for (int k = std::min(fLast, i); k <= std::max(fLast, i); ++k)
          fDraw[k] = fLast == i ? v : fLastV + (v - fLastV) * (double)(k - fLast) / (i - fLast);
      } else fDraw[i] = v;
      fLast = i;
      fLastV = v;
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up && !fDraw.empty()) {
      setTarget(fApp, fDraw);
      fDraw.clear();
      return true;
    }
    return e.kind == PointerEvent::Down;
  }
  static void setTarget(AppCore& app, const std::vector<double>& t) {
    song::Song* S = songOf(app);
    if (!S) return;
    std::vector<Value> v;
    for (double d : t) v.push_back(Value::num(std::round(d * 1000) / 1000));
    S->setSongKey("eArc", fm::makeArr(std::move(v)));
    app.arrangement()->edited(false);
    over().arc = true;
    redraw(app);
  }

 private:
  AppCore& fApp;
  std::vector<double> fDraw;
  int fLast = -1;
  double fLastV = 0;
};

void openDrawArc(AppCore& app) {
  if (!songOf(app)) return needSong(app);
  AppCore* ap = &app;
  Sheet* sh = openSheet(app, "drawArc", std::make_unique<Sheet>("Draw your energy line", 620));
  auto* v = sh->body->add<ArcView>(app);
  View* r = sh->body->add<View>();
  r->row().gap(6);
  r->add<ui::Button>("Clear", [ap, v] {
    if (song::Song* S = songOf(*ap)) { S->setSongKey("eArc", Value()); ap->arrangement()->edited(false); }
    v->invalidate();
    redraw(*ap);
  });
  r->add<ui::Button>("Measure again", [ap] { MixStore::of(*ap, MixStore::Arc).again(); });
  sh->note->setText("Drag the energy you want over the song (amber). The song's measured energy is the blue line; in the energy lane under the "
                    "ruler the parts that fall short of your line are marked red.");
  showArc(app, true);
}

// ---------------------------------------------------------------- phrases and the DJ check
void fillPhrases(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  song::Song* S = songOf(app);
  if (!S) return;
  Over& o = over();
  View* r = sh->body->add<View>();
  r->row().alignItems(1).gap(6);
  r->add<ui::Label>("Phrase", 1, ui::Label::Mut);
  for (int L : {8, 16, 32}) {
    auto* b = r->add<ui::Button>(std::to_string(L) + " bars", [ap, sh, L] { over().len = L; fillPhrases(*ap, sh); redraw(*ap); });
    b->setOn(o.len == L);
  }
  r->add<ui::Label>("first line at bar", 1, ui::Label::Mut);
  auto* f = r->add<ui::NumberField>(o.off + 1, 1, 64, "", 0);
  f->step = 1;
  f->onChange = [ap, sh](double v) { over().off = (int)std::lround(v) - 1; fillPhrases(*ap, sh); redraw(*ap); };
  for (auto& c : phraseChecks(*S, o.len, o.off)) {
    View* row = sh->body->add<View>();
    row->add<ui::Label>(std::string(c.ok ? "\xE2\x9C\x93 " : "\xE2\x9C\x97 ") + c.what, 2, c.ok ? ui::Label::Ink : ui::Label::Accent, 600);
    row->add<ui::Label>(c.why, 1, ui::Label::Mut);
  }
  sh->note->setText("Phrase lines show on the arrangement while this window is open (every fourth one thicker).");
}

// ---------------------------------------------------------------- the build designer
struct BuildOpts { bool roll = true, swell = true; int pitch = 38; };
BuildOpts& buildOpts() { static BuildOpts b; return b; }
bool buildRange(AppCore& app, double& a, double& b) {
  song::Song* S = songOf(app);
  if (!S) return false;
  if (S->loopOn && S->loopB > S->loopA) { a = S->loopA; b = S->loopB; return true; }
  b = std::max(32.0, std::ceil(app.arrangement()->cursor() / 4 - 1e-9) * 4);
  a = b - 32;
  return true;
}
}  // namespace

// the roll's notes over `len` beats: quarters, then eighths, sixteenths and thirty-seconds, louder toward the drop
std::vector<RollNote> rollPlan(double len, int pitch) {
  std::vector<RollNote> v;
  const double parts[4][2] = {{0, 1}, {0.5, 0.5}, {0.75, 0.25}, {0.875, 0.125}};  // where each speed starts, its step
  for (int k = 0; k < 4; ++k) {
    const double s0 = parts[k][0] * len, s1 = k < 3 ? parts[k + 1][0] * len : len, st = parts[k][1];
    for (double s = s0; s < s1 - 1e-9; s += st) {
      v.push_back({s, std::min(st * 0.9, 0.25), 0.35 + 0.6 * s / std::max(1e-9, len), pitch});
    }
  }
  return v;
}

bool buildIt(AppCore& app) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  double a, b;
  if (!S || !buildRange(app, a, b)) { needSong(app); return false; }
  const int t = A->selTrack;
  if (t < 0 || t >= (int)S->tracks.size() || S->tracks[t].bus || S->tracks[t].group || S->tracks[t].kind == "audio") {
    app.ui().notify("Select the instrument track for the roll (a drum kit) first.", 2);
    return false;
  }
  for (auto& c : S->tracks[t].clips)
    if (c.start < b - 1e-9 && c.start + c.len > a + 1e-9 && buildOpts().roll) {
      app.ui().notify("That track already plays in the build: pick a free track for the roll, or turn the roll off.", 2);
      return false;
    }
  BuildOpts& o = buildOpts();
  const size_t before = S->history().undoSteps().size();
  if (o.roll) {
    std::string id = S->addMidiClip(t, a, b - a);
    std::vector<song::Song::ENote> ns;
    for (auto& r : rollPlan(b - a, o.pitch)) { song::Song::ENote n; n.s = r.s; n.l = r.l; n.v = r.v; n.p = r.p; ns.push_back(n); }
    if (id.empty() || !S->setClipNotes(id, ns, false, "Snare roll")) return false;
  }
  if (o.swell) {
    const bool lo = S->loopOn;
    const double la = S->loopA, lb = S->loopB;
    S->loopOn = true; S->loopA = a; S->loopB = b;
    autoRange(app, "swell");
    S->loopOn = lo; S->loopA = la; S->loopB = lb;
  }
  S->squashSince(before, "Build designer");
  A->edited(true);
  char m[96];
  std::snprintf(m, sizeof m, "Build from bar %d to the drop at bar %d (one undo step)", (int)(a / 4) + 1, (int)(b / 4) + 1);
  app.ui().notify(m, 1);
  return true;
}

namespace {
void openBuild(AppCore& app) {
  if (!songOf(app)) return needSong(app);
  AppCore* ap = &app;
  Sheet* sh = openSheet(app, "build", std::make_unique<Sheet>("Build designer", 440));
  BuildOpts& o = buildOpts();
  auto row = [&](const char* text, bool on, std::function<void(bool)> f) {
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(8);
    r->add<ui::Toggle>(on, std::move(f));
    r->add<ui::Label>(text, 2, ui::Label::Lab)->grow();
  };
  row("Snare roll: quarters to thirty-seconds, louder toward the drop", o.roll, [](bool v) { buildOpts().roll = v; });
  row("Volume swell on that track", o.swell, [](bool v) { buildOpts().swell = v; });
  View* r = sh->body->add<View>();
  r->row().alignItems(1).gap(8);
  r->add<ui::Label>("Roll note", 2, ui::Label::Lab);
  auto* p = r->add<ui::NumberField>(o.pitch, 24, 96, "", 0);
  p->step = 1;
  p->onChange = [](double v) { buildOpts().pitch = (int)std::lround(v); };
  r->add<View>()->grow();
  r->add<ui::Button>("Build it", [ap] { buildIt(*ap); });
  double a, b;
  buildRange(app, a, b);
  char m[160];
  std::snprintf(m, sizeof m, "The build runs %s: bars %d to %d, the drop at bar %d. The roll goes on the selected track.",
                songOf(app)->loopOn ? "over the loop" : "over the 8 bars before the playhead", (int)(a / 4) + 1, (int)(b / 4), (int)(b / 4) + 1);
  sh->note->setText(m);
}

}  // namespace

std::string kickBassVerdict(double kickHz, double bassHz, double* fixSemis) {
  if (fixSemis) *fixSemis = 0;
  if (kickHz <= 0 || bassHz <= 0) return "Can't hear a clear pitch in one of them.";
  double kc, bc;
  const std::string kn = hzNoteName(kickHz, &kc), bn = hzNoteName(bassHz, &bc);
  const double semis = 12 * std::log2(kickHz / bassHz);
  double d = std::fmod(semis, 12.0);
  if (d < -6) d += 12;
  if (d > 6) d -= 12;
  // in tune: the same note (any octave), a fifth or a fourth away, within 30 cents
  for (double ok : {0.0, 7.0, -5.0, 5.0, -7.0})
    if (std::fabs(d - ok) < 0.3) return "In tune: the kick's " + kn + " sits with the bass's " + bn + ".";
  if (fixSemis) *fixSemis = -d;
  char b[160];
  std::snprintf(b, sizeof b, "Out of tune: the kick is %s, the bass %s. Tune the kick %+.2f semitones to land on the bass's note.", kn.c_str(), bn.c_str(), -d);
  return b;
}

namespace {
// ---------------------------------------------------------------- guided tour
struct TourStep { const char* title; const char* body; const char* cmd; };
const TourStep kTour[] = {
    {"Play and the clock", "Space plays and stops. The clock and the tempo are at the top; click the tempo to type a new one, or tap it.", "transport.play"},
    {"Tracks and clips", "Each row is a track. Double-click an empty part of a track to make a clip; drag clips to move them, Shift-drag to copy.", nullptr},
    {"The piano roll", "Double-click a MIDI clip (or use this button) to edit its notes: draw, slice, quantize, chance.", "view.pianoRoll"},
    {"Devices", "Instruments and effects of the selected track sit in the devices dock at the bottom.", "view.devices"},
    {"The browser", "Instruments, effects and samples come from the Browser. Its button is in the top left corner: drag something onto a track, or double-click it.", "view.instrumentBrowser"},
    {"The Mixer", "Levels, pan, sends and routing for every track.", "view.mixer"},
    {"Every command", "The command palette finds every command by name, with its key.", "help.palette"},
    {"Lessons", "Short lessons that check your song while you work. Have fun!", "help.lessons"},
};
constexpr int kTourN = (int)(sizeof kTour / sizeof kTour[0]);
int& tourAt() { static int i = 0; return i; }

void fillTour(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  const int i = std::clamp(tourAt(), 0, kTourN - 1);
  const TourStep& s = kTour[i];
  sh->body->add<ui::Label>(std::to_string(i + 1) + " of " + std::to_string(kTourN) + " · " + s.title, 3, ui::Label::Ink, 600);
  sh->body->add<ui::Label>(s.body, 2, ui::Label::Lab)->lines(4);
  View* r = sh->body->add<View>();
  r->row().gap(6);
  if (i > 0) r->add<ui::Button>("Back", [ap, sh] { --tourAt(); fillTour(*ap, sh); });
  if (s.cmd) {
    std::string c = s.cmd;
    r->add<ui::Button>("Show me", [ap, c] { ap->frame().cmds.run(c); });
  }
  r->add<View>()->grow();
  if (i + 1 < kTourN) r->add<ui::Button>("Next", [ap, sh] { ++tourAt(); fillTour(*ap, sh); });
  else r->add<ui::Button>("Done", [sh] { sh->close(); });
}
}  // namespace

void installViews(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  ui::ArrangeScreen* A = app.arrangement();
  frame::Prefs& P = app.frame().prefs;
  frame::Prefs* pp = &P;
  A->timelineOver = [ap](SkCanvas* c, const SkRect& r, double x0, double ppb) {
    Over& o = over();
    if (!o.phrases) return;
    if (o.phrases && !findSheet("phrases")) o.phrases = false;
    song::Song* S = songOf(*ap);
    if (!S) return;
    paintOver(*S, c, r, x0, ppb, ap->ui().theme().accent);
  };

  C("arr.phrases", "Phrases and DJ check", "Arrange", "phrase dj mix intro outro 8 16 32 bars", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    Sheet* sh = openSheet(*ap, "phrases", std::make_unique<Sheet>("Phrases and DJ check", 460));
    over().phrases = true;
    fillPhrases(*ap, sh);
    redraw(*ap);
  });
  C("arr.build", "Build designer…", "Arrange", "build riser roll snare swell drop", [ap] { openBuild(*ap); });
  C("ni.energyArc", "Energy arc on / off (loudness, tracks playing and brightness over the song)", "View", "energy arc loudness intensity", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    showArc(*ap, !over().arc);
    ap->ui().notify(over().arc ? "Energy arc: loudness, tracks playing and brightness over the song. Point at it to see the three apart." : "Energy arc off", 0);
  }, [] { return over().arc; });
  C("ni.drawArc", "Draw your energy line", "View", "energy target draw arc", [ap] { openDrawArc(*ap); });
  P.define("view.energyArc", Json(false));
  P.define("view.energyArcCompare", Json(std::string("typ")));  // none | typ | ref
  P.define("view.energyArcParts", Json(false));
  if (P.flag("view.energyArc")) showArc(app, true);
  P.define("view.harmonicRuler", Json(false));
  spectral::noteRuler() = P.flag("view.harmonicRuler");
  C("ni.harmonicRuler", "Harmonic ruler on / off (note names along every spectrum view)", "View", "note names spectrum ruler", [ap, pp] {
    const bool v = !pp->flag("view.harmonicRuler");
    pp->set("view.harmonicRuler", Json(v));
    spectral::noteRuler() = v;
    ap->ui().notify(v ? "Harmonic ruler on: note names along the Spectrum view" : "Harmonic ruler off", 0);
  }, [pp] { return pp->flag("view.harmonicRuler"); });
  C("help.tour", "Guided tour", "Help", "tour tutorial start help welcome", [ap] {
    tourAt() = 0;
    fillTour(*ap, openSheet(*ap, "tour", std::make_unique<Sheet>("Tour", 420)));
  });
}

}  // namespace fn::rest
