// Fortuan Native: the loop dock, the clip dock and the grids outside the song (see loop_dock.h).
#include "arrange/song_grid.h"
#include "arrange/loop_dock.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/flat_clip.h"
#include "files/audio.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::ui {

namespace {
constexpr float kFadeBars = 5;
constexpr SkColor kRow = 0xff1e2023;
const SkColor kWhite = SK_ColorWHITE;

SkPaint dash(SkColor col, float w = 1.3f) {
  SkPaint p = lineP(col, w);
  p.setAntiAlias(true);
  const SkScalar iv[] = {5, 4};
  p.setPathEffect(SkDashPathEffect::Make(iv, 0));
  return p;
}
// the dark over the ground, and the ink of the dock's grid: without the blue of the old look in the flat one
SkColor dusk(U8CPU a) { return flatLook() ? SkColorSetARGB(a, 0, 0, 0) : SkColorSetARGB(a, 6, 8, 12); }
SkColor gridInk() { return flatLook() ? pageTheme().ink : 0xffc8cedc; }
float clipR() { return markCorner(4); }  // a clip's corner
SkPaint smooth(SkColor col, float w) { SkPaint p = lineP(col, w); p.setAntiAlias(true); return p; }
std::string barsText(double beats, double bar) {
  const double n = beats / bar;
  char t[24];
  if (std::fabs(n - std::round(n)) < 0.05) std::snprintf(t, sizeof t, "%d bars", (int)std::lround(n));
  else std::snprintf(t, sizeof t, "%.1f bars", n);
  return t;
}
std::string nameOf(const song::Clip& k, const song::Track* t) { return !k.name.empty() ? k.name : t ? t->name : "Clip"; }
void dots(SkCanvas* c, const std::vector<SkPoint>& p, SkColor col, float size) {
  if (p.empty()) return;
  SkPaint q;
  q.setColor(col);
  q.setStrokeWidth(size);
  c->drawPoints(SkCanvas::kPoints_PointMode, {p.data(), p.size()}, q);
}
void lines(SkCanvas* c, const std::vector<SkPoint>& p, SkColor col, float w = 1) {
  if (!p.empty()) c->drawPoints(SkCanvas::kLines_PointMode, {p.data(), p.size()}, lineP(col, w));
}
}  // namespace

const std::vector<LoopDock::Style>& LoopDock::rightStyles() {
  static const std::vector<Style> v = {{"fade", "Fade out"}, {"hatch", "Fine hatch"}, {"dots", "Dots"}, {"bars", "Dashed bar lines"}, {"cross", "Crosses"}, {"none", "Nothing"}};
  return v;
}
const std::vector<LoopDock::Style>& LoopDock::dockStyles() {
  static const std::vector<Style> v = {{"ladder", "Length ladder with dotted bar lines"}, {"beat", "Beat dots on each row"}, {"weave", "Woven tray"}, {"hatch", "Fine hatch"},
                                       {"dots", "Dots"}, {"bars", "Dashed bar lines"}, {"cross", "Crosses"}, {"none", "No grid"}};
  return v;
}

// ================================================================================================== geometry

float LoopDock::xOf(double beat) const { return fT->xOf(beat); }
double LoopDock::beatAt(float x) const { return fT->beatAt(x); }
double LoopDock::bar() const { return fS->song() ? fS->song()->barBeats() : 4; }
bool LoopDock::open() const { return fS->dockOpen(); }
float LoopDock::cardHeight() const { return std::clamp(std::round(fS->view().rowH * 0.7f), 26.f, 56.f); }
float LoopDock::shelfEnd() const { return -fS->view().y0; }
float LoopDock::firstTop() const { return (fS->song() && !fS->song()->tracks.empty() ? fS->rowTop(0) : 0) - fS->view().y0; }
SkPoint LoopDock::winPt(SkPoint p) const { SkRect r = fT->winRect(); return {r.left() + p.x(), r.top() + p.y()}; }

void LoopDock::dataChanged() {
  fBars = 8;
  song::Song* S = fS->song();
  if (!S) return;
  placeOld();
  for (const auto& s : S->ses.scenes) {
    for (const auto& t : S->tracks)
      if (const song::SlotClip* k = S->ses.slot(t.id, s.id)) {
        double len = drawnLen(*k, kLoopBars);
        for (const std::string& q : song::loopEnvKeys()) if (k->env.count(q)) len = std::max(len, std::min(song::envLoopLen(*k, q), kLoopBars * 4.0));
        while (fBars * bar() < len - 1e-6 && fBars < 256) fBars *= 2;
      }
  }
  if (!fHear.id.empty()) {
    bool there = false;
    for (const auto& p : S->shelf) there |= p.id == fHear.id;
    if (!there) stopListening();
  }
}

double LoopDock::start() const { return page && fS->song() ? -(pageBeats() + 4) * pageZoom() / fS->view().ppb : -(fBars + 1) * bar(); }
double LoopDock::openBeat() const { return start() - std::max(3.0, 54 / fS->view().ppb); }
double LoopDock::minBeat() const {
  if (fS->song() && fS->song()->liveOn) return 0;  // the docks belong to the song
  const double base = -openBeat();
  double sum = 0, farthest = 0;
  if (song::Song* S = fS->song())
    for (const auto& p : S->shelf) {
      sum += drawnLen(p.clip, kShelfBars);
      if (p.placed) farthest = std::max(farthest, -p.b + 2);
    }
  return -std::min(2 * base, std::max({base, farthest, base * 0.4 + sum}));
}
float LoopDock::topRoom() const {
  if (fS->song() && fS->song()->liveOn) return 0;
  double top = 150;
  if (song::Song* S = fS->song()) for (const auto& p : S->shelf) if (p.placed) top = std::max(top, p.yo + 12);
  return (float)top;
}

std::vector<LoopDock::Loop> LoopDock::loops(std::vector<std::pair<int, int>>* more) const {
  std::vector<Loop> r;
  song::Song* S = fS->song();
  if (!S || !open() || page || !S->ses.any()) return r;
  constexpr float kLeast = 13;  // a loop is never drawn lower than this
  const float x0 = xOf(start());
  const std::vector<int> order = S->ses.order();
  std::vector<std::pair<int, int>> pick;  // how much it is wanted (less = more), its place in the order
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    auto row = S->ses.slots.find(t.id);
    if (t.hidden || t.bus || row == S->ses.slots.end()) continue;
    const size_t first = r.size();
    const song::LaunchState* st = fS->launcher().state(t.id);
    pick.clear();
    for (size_t k = 0; k < order.size(); ++k) {
      const song::SesScene& s = S->ses.scenes[order[k]];
      if (row->second.count(s.id)) pick.push_back({st && (st->playing == s.id || st->queued == s.id) ? 0 : s.dock ? 1 : 2, (int)k});
    }
    const size_t fit = (size_t)std::max(1.f, std::floor((fS->rowHeight((int)i) - 5) / kLeast));
    if (pick.size() > fit) {
      if (more) more->push_back({(int)i, int(pick.size() - fit)});
      std::sort(pick.begin(), pick.end());
      pick.resize(fit);
      std::sort(pick.begin(), pick.end(), [](auto& a, auto& b) { return a.second < b.second; });
    }
    for (auto& [w, k] : pick) r.push_back({SkRect::MakeEmpty(), (int)i, S->ses.scenes[order[(size_t)k]].id});
    const size_t n = r.size() - first;
    if (!n) continue;
    const float y = fS->rowTop((int)i) - fS->view().y0, h = (fS->rowHeight((int)i) - 5) / n;
    for (size_t k = 0; k < n; ++k) {
      Loop& l = r[first + k];
      l.r = SkRect::MakeXYWH(x0, y + 2 + k * h, float(drawnLen(*S->ses.slot(t.id, l.scene), kLoopBars) * fS->view().ppb), std::max(6.f, h - (n > 1 ? 2 : 0)));
      int envs = 0;
      for (const std::string& q : song::loopEnvKeys()) envs += (int)S->ses.slot(t.id, l.scene)->env.count(q);
      if (!envs) continue;
      const float eh = std::max(7.f, std::min(20.f, (l.r.height() - 20) / envs));
      if (l.r.height() - envs * eh >= 12) { l.eh = eh; l.r.fBottom -= envs * eh; }
    }
  }
  return r;
}
SkRect LoopDock::moreRect(int track) const {
  const float h = fS->rowHeight(track);
  return SkRect::MakeXYWH(xOf(start()) - 36, fS->rowTop(track) - fS->view().y0 + h / 2 - 8, 32, 16);
}
SkRect LoopDock::loopRect(const std::string& track, const std::string& scene) const {
  const int ti = fS->song() ? fS->song()->trackIndex(track) : -1;
  for (const Loop& l : loops()) if (l.track == ti && l.scene == scene) return l.r;
  return SkRect::MakeEmpty();
}
bool LoopDock::notchLit(int track) const { return fS->launcher().state(fS->song()->tracks[track].id) != nullptr; }
SkRect LoopDock::notchRect(int track) const {
  const float h = fS->rowHeight(track), nh = std::clamp(h - 10, 8.f, 16.f);
  return SkRect::MakeXYWH(xOf(0) - 3, fS->rowTop(track) - fS->view().y0 + h / 2 - nh / 2, 6, nh);
}
SkRect LoopDock::cardRect(int i) const {
  const song::Parked& p = fS->song()->shelf[i];
  return SkRect::MakeXYWH(xOf(p.b), shelfEnd() - (float)p.yo, std::max(14.f, float(drawnLen(p.clip, kShelfBars) * fS->view().ppb)), cardHeight());
}
SkRect LoopDock::menuButton() const { return SkRect::MakeXYWH(xOf(start()) - 27, ArrRuler::kRowA, 24, ArrRuler::kRowB - ArrRuler::kRowA); }
SkRect LoopDock::recordDot() const { return menuButton().makeOffset(-19, 0).makeInset(3, 0); }

std::vector<std::pair<float, float>> LoopDock::rows(float ya, float yb) const {
  std::vector<std::pair<float, float>> r;
  song::Song* S = fS->song();
  for (size_t i = 0; S && i < S->tracks.size(); ++i) {
    if (S->tracks[i].hidden) continue;
    const float y = fS->rowTop((int)i) - fS->view().y0, h = fS->rowHeight((int)i);
    if (y <= yb && y + h >= ya) r.push_back({y, h});
  }
  return r;
}

// ================================================================================================== grids

void LoopDock::grid(SkCanvas* c, const std::string& st, float xa, float xb, float ya, float yb, double origin) {
  if (st == "none" || xb <= xa || yb <= ya) return;
  const double ppb = fS->view().ppb;
  const SkColor ink = gridInk();
  int n = 1;
  while (n * 4 * ppb < 14) n *= 2;
  auto bar0 = [&](double step) { return origin + std::floor((beatAt(xa) - origin) / step) * step; };
  const double b1 = beatAt(xb);
  c->save();
  c->clipRect(SkRect::MakeLTRB(xa, ya, xb, yb));
  std::vector<SkPoint> P, Q;
  if (st == "hatch") {
    const float s = 9, off = std::fmod(xOf(origin), s), hh = yb - ya;
    for (float x = std::floor((xa - hh - off) / s) * s + off; x < xb; x += s) { P.push_back({x, yb}); P.push_back({x + hh, ya}); }
    lines(c, P, withAlpha(ink, 0.075f));
  } else if (st == "weave") {
    const float y0 = ya - std::fmod(ya + fS->view().y0, 6.f) - 6;
    for (float y = y0; y < yb; y += 6)
      for (float x = std::floor(xa / 6) * 6; x < xb; x += 6) { P.push_back({x, y}); P.push_back({x + 3, y}); P.push_back({x + 3, y + 3}); P.push_back({x + 6, y + 3}); }
    lines(c, P, withAlpha(kWhite, 0.05f));
  } else if (st == "bars") {
    const float y0 = ya - std::fmod(ya + fS->view().y0 + 9000, 9.f);
    for (double b = bar0(n * 4); b <= b1; b += n * 4)
      for (float x = std::floor(xOf(b)) + 0.5f, y = y0; y < yb; y += 9) { P.push_back({x, y}); P.push_back({x, y + 2}); }
    lines(c, P, withAlpha(ink, 0.2f));
  } else if (st == "cross") {
    int m = n;
    while (m * 4 * ppb < 44) m *= 2;
    for (double b = bar0(m * 4); b <= b1; b += m * 4) {
      const float x = std::floor(xOf(b)) + 0.5f;
      for (auto [y, h] : rows(ya, yb)) {
        const float yy = std::floor(y + h) + 0.5f;
        P.insert(P.end(), {{x - 4, yy}, {x + 5, yy}, {x, yy - 4}, {x, yy + 5}});
      }
    }
    lines(c, P, withAlpha(ink, 0.22f));
  } else {  // dots, beat
    const bool beat = st == "beat";
    double q = 1;
    while (q * ppb < 12) q *= 2;
    q = std::min(q, n * 4.0);
    const auto R = rows(ya, yb);
    for (double b = bar0(q); b <= b1; b += q) {
      const double k = (b - origin) / 4;
      const bool bar = std::fabs(k - std::round(k)) < 1e-6;
      const float x = xOf(b);
      for (auto [y, h] : R) {
        if (beat) (bar ? Q : P).push_back({x, y + h / 2});
        else if (h >= 30) for (int i = 1; i <= 3; ++i) P.push_back({x, y + h * i / 3 - 2});
        else P.push_back({x, y + h - 2});
      }
    }
    dots(c, P, withAlpha(ink, 0.3f), 1.5f);
    dots(c, Q, withAlpha(ink, 0.42f), 3);
  }
  c->restore();
}

void LoopDock::paintGrid(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  song::Song* S = fS->song();
  const SkRect clip = c->getLocalClipBounds();
  const double ppb = fS->view().ppb, b0 = beatAt(clip.left()), b1 = beatAt(clip.right());
  const double end = S && !S->liveOn ? std::max(S->endBeat, S->loopOn ? S->loopB : 0.0) : 1e12;
  const bool plain = fS->latency == 2;  // Latency on: both sides stay empty
  const std::string right = plain ? "none" : gridR;
  // the song's own grid, carried on past the end over 5 bars with "Fade out"
  {
    const double last = end + (right == "fade" ? kFadeBars * 4 : 0);
    paintSongGrid(c, S ? &S->sigs : nullptr, fS->view().x0, ppb, b0, std::min(b1, last), clip.top(), clip.bottom(), fS->pixelScale(), [end](double g) {
      return g <= end ? 1.f : std::max(0.f, 1 - (std::floor(float(g - end) / 4) + 0.5f) / kFadeBars);
    }, th.lk ? th.lkGrid : pageC(0xffffffff), th.lk ? th.lkGridK : 1);  // a look of another DAW has its own grid colour
  }
  if (!S) return;
  const float ya = std::max(clip.top(), shelfEnd()), yb = std::min(clip.bottom(), fS->masterTop() - fS->view().y0);
  if (yb <= ya) return;
  if (const float xe = std::max(xOf(end), clip.left()); xe < clip.right()) {
    SkPaint veil = fillP(SkColorSetARGB(107, 0, 0, 0));
    if (right == "fade" && th.flat) {  // the flat look has no runs of colour: one step a bar, as the song's grid goes
      constexpr U8CPU kFull = 45;  // as dark as the other themes' run ends up (its paint's 107 over its shader's 107)
      for (int i = 0; i < (int)kFadeBars; ++i) {
        const SkRect step = SkRect::MakeLTRB(std::max(xe, std::floor(xOf(end + i * 4))), ya, std::min(clip.right(), std::floor(xOf(end + (i + 1) * 4))), yb);
        if (!step.isEmpty()) c->drawRect(step, fillP(SkColorSetARGB(U8CPU(kFull * (i + 0.5f) / kFadeBars), 0, 0, 0)));
      }
      veil.setColor(SkColorSetARGB(kFull, 0, 0, 0));
    } else if (right == "fade") {
      const SkPoint pts[2] = {{xOf(end), 0}, {xOf(end + kFadeBars * 4), 0}};
      const SkColor cols[2] = {0, SkColorSetARGB(107, 0, 0, 0)};
      veil.setShader(SkGradientShader::MakeLinear(pts, cols, nullptr, 2, SkTileMode::kClamp));
    }
    const float from = right == "fade" && th.flat ? std::max(xe, std::floor(xOf(end + kFadeBars * 4))) : xe;
    if (from < clip.right()) c->drawRect(SkRect::MakeLTRB(from, ya, clip.right(), yb), veil);
    if (right != "fade") grid(c, right, xe, clip.right(), ya, yb, end);
  }
  const float xs = xOf(0);
  if (xs <= clip.left()) return;
  if (!open()) {  // empty space before bar 1, as dark as what lies after the song
    c->drawRect(SkRect::MakeLTRB(clip.left(), ya, std::min(clip.right(), xs), yb), fillP(SkColorSetARGB(107, 0, 0, 0)));
    c->drawRect(SkRect::MakeXYWH(std::floor(xs), ya, 1, yb - ya), fillP(withAlpha(gridInk(), 0.3f)));
    return;
  }
  // the loop dock: dark, its grid from the start line on, the rail at the song start
  const SkColor ink = gridInk();
  const float xb = std::min(clip.right(), xs), xL = xOf(start()), hh = yb - ya;
  c->drawRect(SkRect::MakeLTRB(clip.left(), ya, xb, yb), fillP(SkColorSetARGB(87, 0, 0, 0)));
  const std::string left = plain ? "none" : gridL;
  if (page) {
    paintPageUnder(c, x, ya, yb);
  } else if (left == "ladder") {
    int p = 0, i = 0;
    for (int n = 1; n <= fBars; n *= 2, ++i) {
      const float x0 = xOf(start() + p * bar()), x1 = xOf(start() + n * bar());
      if (!(i & 1)) c->drawRect(SkRect::MakeXYWH(x0, ya, x1 - x0, hh), fillP(withAlpha(ink, 0.045f)));
      c->drawRect(SkRect::MakeXYWH(std::floor(x1), ya, 1, hh), fillP(withAlpha(ink, 0.17f)));
      p = n;
    }
    int n = 1;
    while (n * bar() * ppb < 14) n *= 2;
    std::vector<SkPoint> P;
    const float y0 = ya - std::fmod(ya + fS->view().y0 + 6000, 6.f);
    for (int k = n; k < fBars + 1; k += n) {
      const float gx = std::floor(xOf(start() + k * bar())) + 0.5f;
      if ((k & (k - 1)) == 0 || gx < clip.left() - 1 || gx > clip.right() + 1) continue;
      for (float y = y0; y < yb; y += 6) { P.push_back({gx, y}); P.push_back({gx, y + 2}); }
    }
    lines(c, P, withAlpha(ink, 0.24f));
  } else {
    grid(c, left, std::max(clip.left(), xL), xb, ya, yb, start());
  }
  c->drawRect(SkRect::MakeXYWH(std::floor(xL) - 1, ya, 2, hh), fillP(withAlpha(ink, 0.42f)));
  c->drawRect(SkRect::MakeXYWH(std::floor(xs) - 1, ya, 3, hh), fillP(withAlpha(ink, 0.14f)));
  c->drawRect(SkRect::MakeXYWH(std::floor(xs), ya, 1, hh), fillP(withAlpha(ink, 0.3f)));
}

// ================================================================================================== clips

// a clip as the arrangement draws one, into any rectangle; a folded one shows all of itself squeezed in, with a pleated end
void LoopDock::look(SkCanvas* c, const Ctx& x, const song::Clip& k, SkColor col, const SkRect& r, bool fold, bool grey, double ppb) {
  if (ppb <= 0) ppb = fS->view().ppb;
  const bool flat = x.th.flat;
  const SkRRect box = SkRRect::MakeRectXY(r, clipR(), clipR());
  SkColor name = mix(col, kWhite, 0.38f);
  if (flat) name = flatClip(c, x.th, r, k, col, grey);
  else c->drawRRect(box, fillP(mix(col, kRow, grey ? 0.25f : 0.46f)));
  c->save();
  c->clipRRect(box, true);
  const bool head = r.height() >= kFlatClipHead;
  if (r.width() > 2 && r.height() > 8) {
    const SkRect body = SkRect::MakeLTRB(r.left(), r.top() + (head ? 16 : 2), r.right(), r.bottom() - 2);
    const double sx = r.width() / std::max(1e-6, fold ? k.len : std::min(k.len, r.width() / ppb));
    if (k.midi) fT->drawNotes(c, k, col, x.th, false, body.left(), body.top(), sx, body.height(), {}, "|dock");
    else {
      SkMatrix m = SkMatrix::Translate(body.left(), body.top());
      m.preScale((float)sx, body.height());
      c->drawPicture(fT->clipPicture(k, col, x.th), &m, nullptr);
    }
  }
  const float fw = fold ? std::clamp(r.width() * 0.18f, 6.f, 15.f) : 0;
  if (fold) {  // three pleats
    const float x0 = r.right() - fw, pw = fw / 3;
    c->drawRect(SkRect::MakeLTRB(x0, r.top(), r.right(), r.bottom()), fillP(dusk(140)));
    for (int i = 0; i < 3; ++i) {
      c->drawRect(SkRect::MakeXYWH(x0 + i * pw, r.top(), pw * 0.45f, r.height()), fillP(withAlpha(kWhite, 0.16f)));
      c->drawRect(SkRect::MakeXYWH(x0 + (i + 0.45f) * pw, r.top(), 1, r.height()), fillP(SkColorSetARGB(89, 0, 0, 0)));
    }
  }
  float right = r.right() - fw - 5;
  if (fold && r.width() >= 70 && r.height() >= 18) {  // its real length
    const std::string s = barsText(k.len, bar());
    const float w = textW(x, s, 9.5f);
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(right - w - 6, r.top() + 2, w + 7, 12), markCorner(3), markCorner(3)), fillP(dusk(150)));
    textAt(c, x, s, right - w - 2.5f, r.top() + 11.5f, 9.5f, withAlpha(kWhite, 0.88f));
    right -= w + 10;
  }
  if (head && right - r.left() > 24) {
    c->clipRect(SkRect::MakeLTRB(r.left(), r.top(), right, r.bottom()));
    textAt(c, x, k.name, r.left() + 5, r.top() + 11.5f, 11, name, false, true);
  }
  c->restore();
  if (!flat) c->drawRRect(box, smooth(withAlpha(mix(col, kWhite, 0.75f), 0.7f), 1));
}

std::string LoopDock::note(const song::SlotClip& k) const {
  std::string s = k.press == "hold" ? "held" : k.press == "re" ? "restarts" : "";
  static const std::unordered_map<std::string, const char*> kThen = {{"next", "next"}, {"prev", "previous"}, {"rand", "any"}, {"other", "another"}, {"again", "again"}, {"stop", "stop"}};
  if (auto it = kThen.find(k.then); it != kThen.end()) {
    if (!s.empty()) s += " · ";
    if (k.loops > 1) s += std::to_string(k.loops) + "× ";
    s += std::string("→ ") + it->second;
  }
  return s;
}

void LoopDock::paintLoops(SkCanvas* c, const Ctx& x) {
  song::Song* S = fS->song();
  const SkRect clip = c->getLocalClipBounds();
  const float xs = xOf(0);
  if (xs + 8 < clip.left()) return;
  c->save();
  c->clipRect(SkRect::MakeLTRB(clip.left(), firstTop(), xs + 8, clip.bottom()));
  std::vector<std::pair<int, int>> more;
  for (const Loop& l : loops(&more)) {
    if (!SkRect::Intersects(l.r.makeOutset(3, 3), clip)) continue;
    const song::Track& t = S->tracks[l.track];
    const song::SlotClip& k = *S->ses.slot(t.id, l.scene);
    const song::LaunchState* st = fS->launcher().state(t.id);
    const bool on = st && st->playing == l.scene, queued = !on && st && st->queued == l.scene;
    SkRect r = l.r;
    r.fRight = std::min(r.right(), xs - 4);
    const SkRRect box = SkRRect::MakeRectXY(r.makeInset(0.75f, 0.75f), clipR(), clipR());
    look(c, x, k, t.color, r, folded(k, kLoopBars));
    if (on) c->drawRRect(box, smooth(withAlpha(kWhite, 0.9f), 1.5f));
    else if (queued) c->drawRRect(box, dash(kWhite, 1.5f));
    else c->drawRRect(SkRRect::MakeRectXY(r, clipR(), clipR()), fillP(flatLook() ? dusk(46) : SkColorSetARGB(102, 6, 8, 14)));
    if (r.width() >= 90 && r.height() >= 24)
      if (const std::string s = note(k); !s.empty()) textAt(c, x, s, r.right() - 6 - textW(x, s, 9.5f), r.bottom() - 4, 9.5f, withAlpha(kWhite, 0.78f));
    // the see-through play strip on the left edge
    const float tw = std::clamp(r.width() * 0.3f, 9.f, 14.f), cx = r.left() + tw / 2 + 0.5f, cy = r.centerY(), q = std::clamp(r.height() / 6, 2.5f, 4.f);
    c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), tw, r.height()), fillP(on ? withAlpha(kWhite, 0.12f) : SkColorSetARGB(41, 0, 0, 0)));
    c->drawRect(SkRect::MakeXYWH(r.left() + tw - 1, r.top() + 3, 1, r.height() - 6), fillP(withAlpha(kWhite, 0.1f)));
    if (on) c->drawRect(SkRect::MakeXYWH(cx - q * 0.8f, cy - q * 0.8f, q * 1.6f, q * 1.6f), fillP(withAlpha(kWhite, 0.85f)));
    else {
      SkPath p;
      p.moveTo(cx - q * 0.7f, cy - q);
      p.lineTo(cx - q * 0.7f, cy + q);
      p.lineTo(cx + q, cy);
      p.close();
      c->drawPath(p, queued ? smooth(withAlpha(kWhite, 0.7f), 1) : fillP(withAlpha(kWhite, 0.5f)));
    }
  }
  for (auto& [ti, n] : more) {
    const SkRect m = moreRect(ti);
    if (!SkRect::Intersects(m, clip)) continue;
    const std::string s = "+" + std::to_string(n);
    c->drawRRect(SkRRect::MakeRectXY(m, ctlCorner(4), ctlCorner(4)), fillP(withAlpha(kWhite, 0.1f)));
    textAt(c, x, s, m.centerX() - textW(x, s, 10) / 2, m.centerY() + 3.5f, 10, withAlpha(kWhite, 0.8f));
  }
  if (open()) paintStrips(c, x);
  // hand-back notches: one per track that has loops or plays a launched clip
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (t.hidden || t.bus) continue;
    const bool lit = notchLit((int)i);
    if (!lit && (page || !S->ses.slots.count(t.id))) continue;
    const SkRect n = notchRect((int)i);
    if (!SkRect::Intersects(n, clip)) continue;
    c->drawRRect(SkRRect::MakeRectXY(n, markCorner(3), markCorner(3)), fillP(withAlpha(kWhite, lit ? 1.f : 0.28f)));
    if (lit) c->drawRect(n.makeInset(2, 3), fillP(x.th.trackCol(t.color)));
  }
  c->restore();
}

void LoopDock::paintShelf(SkCanvas* c, const Ctx& x) {
  song::Song* S = fS->song();
  const SkRect clip = c->getLocalClipBounds();
  const float top = shelfEnd(), xr = xOf(0) - 1, xl = std::max(fT->area().left(), xOf(minBeat()));
  if (top <= 2 || xr <= xl + 4) return;
  c->save();
  c->clipRect(SkRect::MakeLTRB(xl, 0, xr, top));
  c->drawRect(SkRect::MakeLTRB(xl, 0, xr, top), fillP(withAlpha(kWhite, 0.025f)));
  const bool aim = fZone == Zone::Shelf || (fMoved && (fG == G::Loop || fG == G::Card) && zoneAt(fP) == Zone::Shelf);
  if (aim) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(xl + 4.5f, 4.5f, xr - 4.5f, top - 4.5f), cardCorner(6), cardCorner(6)), dash(withAlpha(kWhite, 0.5f), 1.2f));
  if (S->shelf.empty() && top >= 40) textAt(c, x, "Clip dock: drag clips here", xl + 12, top - 10, 11, withAlpha(kWhite, 0.4f));
  for (size_t i = 0; i < S->shelf.size(); ++i) {
    const song::Parked& p = S->shelf[i];
    const SkRect r = cardRect((int)i);
    if (!SkRect::Intersects(r, clip) || (fG == G::Card && fMoved && fCard == p.id && zoneAt(fP) == Zone::Shelf)) continue;
    const int ti = S->trackIndex(p.track);
    look(c, x, p.clip, ti >= 0 ? S->tracks[ti].color : 0xff8a90a0, r, folded(p.clip, kShelfBars));
    if (fHear.id == p.id) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.7f, 0.7f), clipR(), clipR()), smooth(kWhite, 1.4f));
  }
  c->restore();
}

void LoopDock::paint(SkCanvas* c, const Ctx& x) {
  if (!fS->song() || xOf(0) < -8) return;
  if (open() && page) paintPageClips(c, x);
  paintLoops(c, x);  // the notches too
  if (open()) paintShelf(c, x);
}

const song::Clip* LoopDock::inHand() const {
  song::Song* S = fS->song();
  if (!S) return nullptr;
  if (!fClip.empty()) { int a, b; return S->findClip(fClip, a, b) ? &S->tracks[a].clips[b] : nullptr; }
  if (fG == G::Loop || fG == G::Hold) return S->ses.slot(S->tracks[fLoop.track].id, fLoop.scene);
  if (fG == G::Page) for (const PageClip& q : pageClips()) if (q.clip->id == fCard) return q.clip;
  if (fG == G::Card) for (const auto& p : S->shelf) if (p.id == fCard) return &p.clip;
  return nullptr;
}

SkRect LoopDock::ghostRect() const {
  const song::Clip* k = inHand();
  if (!k) return SkRect::MakeEmpty();
  const Zone z = zoneAt(fP);
  const double ppb = z == Zone::Dock && page ? pageZoom() : fS->view().ppb;
  float h = cardHeight();
  if (z != Zone::Shelf)
    if (const int t = fS->trackAtY(fP.y() + fS->view().y0); t >= 0) h = std::max(16.f, fS->rowHeight(t) - 6);
  const double len = z == Zone::Shelf ? drawnLen(*k, kShelfBars) : z == Zone::Dock && !page ? drawnLen(*k, kLoopBars) : k->len;
  const float y = z == Zone::Shelf && fG == G::Card ? fP.y() - fGrabY : fP.y() - h / 2;
  return SkRect::MakeXYWH(fP.x() - float(fGrab * ppb), y, std::max(14.f, float(len * ppb)), h);
}

void LoopDock::paintOver(SkCanvas* c, const Ctx& x) {
  song::Song* S = fS->song();
  if (!S) return;
  const song::Clip* k = fMoved || fZone != Zone::None ? inHand() : nullptr;
  if (!k) return;
  // where it will land, then the clip itself under the pointer
  const Zone z = zoneAt(fP);
  if (z != Zone::Shelf)
    if (const Target t = target(fP, *k); t.track >= 0) {
      const SkRRect b = SkRRect::MakeRectXY(landing(t, *k), clipR(), clipR());
      c->drawRRect(b, fillP(t.ok ? withAlpha(kWhite, 0.08f) : SkColorSetARGB(36, 255, 80, 80)));
      c->drawRRect(b, dash(t.ok ? withAlpha(kWhite, 0.6f) : pageC(0xffff6b6b)));
    }
  int ti = -1;
  if (!fClip.empty()) { int b; S->findClip(fClip, ti, b); }
  else if (fG == G::Page) { for (const PageClip& q : pageClips()) if (q.clip->id == fCard) ti = q.track; }
  else if (fG == G::Card) { for (const auto& p : S->shelf) if (p.id == fCard) ti = S->trackIndex(p.track); }
  else ti = fLoop.track;
  const SkRect r = ghostRect();
  const double ppb = z == Zone::Dock && page ? pageZoom() : fS->view().ppb;
  look(c, x, *k, ti >= 0 ? S->tracks[ti].color : 0xff8a90a0, r, r.width() < k->len * ppb - 1, false, ppb);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.6f, 0.6f), clipR(), clipR()), smooth(withAlpha(kWhite, 0.85f), 1.2f));
}

// the lines that move on every frame: over each playing loop, and on the parked clip being listened to
void LoopDock::moving(const std::function<void(const SkRect& box, float x, bool strip)>& f) const {
  song::Song* S = fS->song();
  if (!S || !open() || xOf(0) <= fT->area().left()) return;
  bool envs = false;
  if (fS->playing() && fS->launcher().anyPlaying())
    for (const Loop& l : loops()) {
      const std::string& tid = S->tracks[l.track].id;
      const song::LaunchState* st = fS->launcher().state(tid);
      if (!st || st->playing != l.scene || fS->beatNow() < st->since) continue;
      const double len = S->ses.slot(tid, l.scene)->len;
      if (len > 0) f(l.r, LinePos::snap(fT, l.r.left() + float(std::fmod(fS->beatNow() - st->since, len) / len) * l.r.width()), false);
      if (l.eh > 0) envs = true;
    }
  if (envs)
    for (const Strip& s : strips()) {
      const song::LaunchState* st = fS->launcher().state(S->tracks[s.track].id);
      if (st && st->playing == s.scene && fS->beatNow() >= st->since) f(s.r, LinePos::snap(fT, s.r.left() + float(std::fmod(fS->beatNow() - st->since, s.len) / s.len) * s.r.width()), true);
    }
  if (!fHear.id.empty() && shelfEnd() > 2)
    for (size_t i = 0; i < S->shelf.size(); ++i)
      if (S->shelf[i].id == fHear.id) { const SkRect r = cardRect((int)i); f(r, LinePos::snap(fT, r.left() + fHear.at * r.width()), false); }
}
void LoopDock::paintOverlay(SkCanvas* c) const {
  c->save();
  c->clipRect(SkRect::MakeLTRB(fT->area().left(), 0, xOf(0) - 4, fT->area().height()));
  moving([&](const SkRect& r, float x, bool strip) {
    if (!strip) c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), x, r.bottom()), fillP(withAlpha(kWhite, 0.07f)));
    c->drawRect(LinePos::line(fT, x, strip ? 1.f : 1.5f, r.top(), r.bottom()), fillP(kWhite));
  });
  c->restore();
}
bool LoopDock::linesMove() const {
  bool any = false;
  moving([&](const SkRect&, float, bool) { any = true; });
  return any;
}
void LoopDock::present() {
  std::vector<int> px;
  moving([&](const SkRect&, float x, bool) { px.push_back((int)std::lround(x * fT->pixelScale())); });
  if (px == fLinePx) return;
  fLinePx.swap(px);
  fT->overlayMoved();
}

void LoopDock::paintRuler(SkCanvas* c, const Ctx& x) {
  const float xs = xOf(0);
  const float l = fS->ruler()->area().left();
  if (!fS->song() || xs <= l + 4) return;
  if (!open()) {  // before bar 1: the strips go on, darker
    c->drawRect(SkRect::MakeLTRB(l, 0, xs, ArrRuler::kH - 1), fillP(SkColorSetARGB(87, 0, 0, 0)));
    return;
  }
  const float a = ArrRuler::kRowA, b = ArrRuler::kRowB, xL = xOf(start());
  c->save();
  c->clipRect(SkRect::MakeLTRB(l, 0, xs, ArrRuler::kH));
  const SkRect m = menuButton();
  // the loop button: two arrows in a circle and a small chevron
  SkPaint p = smooth(withAlpha(kWhite, 0.6f), 1.3f);
  p.setStrokeCap(SkPaint::kRound_Cap);
  const float cx = m.left() + 9, cy = m.centerY(), q = 3.4f;
  c->drawArc(SkRect::MakeXYWH(cx - 5, cy - q, 10, 2 * q), 190, 140, false, p);
  c->drawArc(SkRect::MakeXYWH(cx - 5, cy - q, 10, 2 * q), 10, 140, false, p);
  c->drawLine(cx + 4.6f, cy - 4, cx + 4.6f, cy - 1.2f, p);
  c->drawLine(cx - 4.6f, cy + 4, cx - 4.6f, cy + 1.2f, p);
  c->drawLine(m.right() - 7, cy - 1.2f, m.right() - 4.8f, cy + 1.2f, p);
  c->drawLine(m.right() - 4.8f, cy + 1.2f, m.right() - 2.6f, cy - 1.2f, p);
  // the record dot: lit = what the loops play is written into the song on Stop
  const SkRect d = recordDot();
  if (fS->hCommandOn("ses.record")) c->drawCircle(d.centerX(), d.centerY(), 4, fillP(pageC(0xffff4d4d)));
  else c->drawCircle(d.centerX(), d.centerY(), 3.8f, smooth(withAlpha(kWhite, 0.6f), 1.3f));
  c->drawRect(SkRect::MakeXYWH(std::floor(xL) - 1, a, 2, b - a), fillP(withAlpha(kWhite, 0.42f)));
  if (page) {
    const int bars = int(std::lround(pageBeats() / bar()));
    int step = 1;
    while (step * bar() * pageZoom() < 26) step *= 2;
    for (int n = 0; n < bars; n += step) textAt(c, x, std::to_string(n + 1), pageX(n * bar()) + 4, b - 3, 9.5f, withAlpha(kWhite, 0.62f));
  } else if (gridL == "ladder" && bar() * fS->view().ppb >= 13)
    for (int n = 1; n <= fBars; n *= 2) {
      const std::string s = std::to_string(n);
      textAt(c, x, s, xOf(start() + n * bar()) - 3 - textW(x, s, 9.5f), b - 3, 9.5f, withAlpha(kWhite, 0.62f));
    }
  c->restore();
}

// ================================================================================================== playing

void LoopDock::stopListening() {
  if (fHear.id.empty()) return;
  if (fHear.notes.empty()) fS->engine().previewStop();
  for (auto& [t, p] : fHear.offs) fS->engine().note(fHear.track, false, p, 0);
  fHear = Hear();
  inval();
}

void LoopDock::listen(const std::string& id) {
  const bool same = fHear.id == id;
  stopListening();
  song::Song* S = fS->song();
  if (same || !S) return;
  const song::Parked* P = nullptr;
  for (const auto& p : S->shelf) if (p.id == id) P = &p;
  if (!P) return;
  const song::Clip& k = P->clip;
  const double spb = 60 / std::max(1.0, S->bpm);
  Hear h;
  h.id = id;
  h.secs = k.len * spb;
  if (k.midi) {
    int ti = S->trackIndex(P->track);
    if (!S->fits(ti, k)) { ti = -1; for (size_t i = 0; i < S->tracks.size() && ti < 0; ++i) if (S->fits((int)i, k)) ti = (int)i; }
    if (ti < 0) { fS->hNotify("Add an instrument track to hear this clip.", 0); return; }
    h.track = S->tracks[ti].id;
    for (const song::Note& n : k.notes) if (n.s >= 0 && n.s < k.len) h.notes.push_back(n);
    std::sort(h.notes.begin(), h.notes.end(), [](const song::Note& a, const song::Note& b) { return a.s < b.s; });
    if (h.notes.empty()) return;
  } else {
    files::Pcm pcm;
    std::string err;
    if (k.buf.empty() || S->audioDir().empty() || !files::readAudio(S->audioDir() + "/a_" + k.buf + ".wav", pcm, err) || pcm.L.empty()) {
      fS->hNotify("This sound is not loaded yet.", 0);
      return;
    }
    const size_t n = pcm.L.size(), a = std::min(n - 1, (size_t)std::max(0.0, k.off * spb * pcm.sr)), e = std::min(n, a + (size_t)(h.secs * pcm.sr));
    auto cut = [&](const std::vector<float>& v) { return v.size() < e ? std::vector<float>() : std::vector<float>(v.begin() + a, v.begin() + e); };
    h.secs = (e - a) / pcm.sr;
    fS->engine().preview(cut(pcm.L), cut(pcm.R), pcm.sr);
  }
  fHear = std::move(h);
  inval();
  fS->animate();
}

bool LoopDock::tick(double now) {
  if (fHear.id.empty()) return false;
  if (fHear.t0 < 0) fHear.t0 = now;
  const double at = now - fHear.t0, spb = 60 / std::max(1.0, fS->song() ? fS->song()->bpm : 120.0);
  for (auto it = fHear.offs.begin(); it != fHear.offs.end();) {
    if (it->first > at) { ++it; continue; }
    fS->engine().note(fHear.track, false, it->second, 0);
    it = fHear.offs.erase(it);
  }
  for (; fHear.next < fHear.notes.size() && fHear.notes[fHear.next].s * spb <= at; ++fHear.next) {
    const song::Note& n = fHear.notes[fHear.next];
    fS->engine().note(fHear.track, true, n.p, n.v);
    fHear.offs.push_back({std::min(fHear.secs, n.s * spb + std::max(0.03, n.l * spb)), n.p});
  }
  if (at >= fHear.secs) { stopListening(); return false; }
  fHear.at = float(at / fHear.secs);
  present();
  return true;
}

// ================================================================================================== input

void LoopDock::inval() { fT->invalidate(SkRect::MakeLTRB(fT->area().left(), 0, std::max(fT->area().left(), xOf(0) + 9), fT->area().height())); }
void LoopDock::done(bool reload) { fS->hEdited(reload); fS->viewChanged(); }

int LoopDock::hitLoop(SkPoint p, const std::vector<Loop>& L) const {
  if (p.x() >= xOf(0) - 4 || p.y() < firstTop()) return -1;
  for (int i = (int)L.size() - 1; i >= 0; --i) if (L[i].r.contains(p.x(), p.y())) return i;
  return -1;
}
int LoopDock::hitCard(SkPoint p) const {
  if (!open() || p.x() >= xOf(0) || p.y() >= shelfEnd()) return -1;
  for (int i = (int)fS->song()->shelf.size() - 1; i >= 0; --i) if (cardRect(i).contains(p.x(), p.y())) return i;
  return -1;
}
LoopDock::Zone LoopDock::zoneAt(SkPoint p) const {
  if (p.x() <= 0 || p.y() < -80) return Zone::None;
  if (p.y() < shelfEnd() - 2) return Zone::Shelf;
  return open() && p.x() < xOf(0) - 10 && fS->trackAtY(p.y() + fS->view().y0) >= 0 ? Zone::Dock : Zone::None;
}
LoopDock::Target LoopDock::target(SkPoint p, const song::Clip& k) const {
  Target t;
  if (p.x() <= 0 || p.y() < shelfEnd()) return t;
  t.track = fS->trackAtY(p.y() + fS->view().y0);
  if (t.track < 0) return t;
  t.dock = open() && p.x() < xOf(0) - 10;
  if (t.dock && page) t.beat = std::clamp(fS->snapBeat(pageBeats() + 4 - (xOf(0) - p.x()) / pageZoom() - fGrab, false), 0.0, std::max(0.0, pageBeats() - 0.25));
  else t.beat = t.dock ? 0 : std::max(0.0, fS->snapBeat(beatAt(p.x()) - (fClip.empty() && fG != G::None ? fGrab : 0), false));
  t.ok = fS->song()->fits(t.track, k);
  return t;
}
SkRect LoopDock::landing(const Target& t, const song::Clip& k) const {
  const bool pg = t.dock && page;
  const float y = fS->rowTop(t.track) - fS->view().y0, w = pg ? float(k.len * pageZoom()) : float((t.dock ? drawnLen(k, kLoopBars) : k.len) * fS->view().ppb);
  return SkRect::MakeXYWH((pg ? pageX(t.beat) : xOf(t.dock ? start() : t.beat)) + 0.5f, y + 2.5f, w - 1, fS->rowHeight(t.track) - 6);
}
double LoopDock::yoOf(float y) const {
  const double lo = cardHeight() + 4;
  return std::clamp<double>(shelfEnd() - y, lo, std::max(lo, (double)topRoom()));
}
// a dropped clip never lands on another one: it slides left, then up a row
double LoopDock::freeSpot(double b, double& yo, double len, const std::string& skip) const {
  song::Song* S = fS->song();
  const double h = cardHeight(), lo = minBeat() * 2, y0 = yo;
  std::vector<double> ys = {yo};
  for (double y = h + 4; y <= std::max(400.0, (double)topRoom()); y += h + 6) ys.push_back(y);
  std::sort(ys.begin(), ys.end(), [&](double a, double c) { return std::fabs(a - y0) < std::fabs(c - y0); });
  for (double y : ys) {
    double x = std::min(b, -len);
    for (int n = 0; n < 40; ++n) {
      const song::Parked* hit = nullptr;
      for (const auto& p : S->shelf)
        if (p.id != skip && p.placed && x < p.b + drawnLen(p.clip, kShelfBars) - 1e-6 && x + len > p.b + 1e-6 && std::fabs(y - p.yo) < h + 2) { hit = &p; break; }
      if (!hit) { yo = y; return x; }
      x = hit->b - len - 0.25;
      if (x < lo) break;
    }
  }
  return b;
}
// parked clips of older songs carry no place: laid out in rows of three from the start line (a place for drawing, not an edit)
void LoopDock::placeOld() {
  int i = 0;
  for (auto& p : fS->song()->shelf) {
    if (!p.placed) {
      p.b = start() + (i % 3) * std::max(8.0, drawnLen(p.clip, kShelfBars) + 2);
      p.yo = cardHeight() + 8 + (i / 3) * (cardHeight() + 8);
      p.placed = true;
    }
    ++i;
  }
}

void LoopDock::press(const Loop& l) {
  if (!fS->hPress(fS->song()->tracks[l.track].id, l.scene)) fS->hNotify("Could not start this loop", 1);
  inval();
}

void LoopDock::edge(SkPoint p) {  // dragging into the ruler scrolls the clip dock into view
  if (p.y() < 6 && fS->view().y0 > -topRoom()) fS->scrollBy(0, -12);
}

void LoopDock::carry(SkPoint p) {
  fP = p;
  const song::Clip* k = inHand();
  if (!k) return;
  SkRect d = ghostRect().makeOutset(3, 3);
  if (zoneAt(p) == Zone::Shelf) d.join(SkRect::MakeLTRB(0, 0, xOf(0), shelfEnd()));
  else if (const Target t = target(p, *k); t.track >= 0)
    d.join(landing(t, *k).makeOutset(3, 3));
  fT->invalidate(fDirty);
  fT->invalidate(d);
  fDirty = d;
}

bool LoopDock::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return false;
  if (stripPointer(e, p)) return true;
  if (e.kind == PointerEvent::Down) {
    if (p.x() > xOf(0) + 6 || e.button == 2) return false;
    fMoved = false;
    fP0 = fP = p;
    fDirty = SkRect::MakeEmpty();
    const auto L = loops();
    const int l = hitLoop(p, L), card = hitCard(p);
    const PageClip* on = nullptr;
    const auto P = pageClips();
    if (p.x() < pageX(pageBeats()) && p.y() >= firstTop()) for (const PageClip& q : P) if (q.r.contains(p.x(), p.y())) on = &q;
    const bool onPage = page && p.x() >= pageX(0) && p.x() < pageX(pageBeats()) && zoneAt(p) == Zone::Dock;
    if (e.button == 1) {
      if (p.x() >= xOf(0)) return false;
      fS->focus();
      fG = G::Eat;
      if (card >= 0) cardMenu(S->shelf[card].id, winPt(p));
      else if (l >= 0) loopMenu(L[l], winPt(p));
      else if (onPage) pageMenu(on ? on->clip->id : "", winPt(p));
      else menu(winPt(p));
      return true;
    }
    for (size_t i = 0; i < S->tracks.size(); ++i)
      if (!S->tracks[i].hidden && !S->tracks[i].bus && notchLit((int)i) && notchRect((int)i).makeOutset(5, 4).contains(p.x(), p.y())) {
        fS->launcher().back(S->tracks[i].id, fS->beatNow());
        fT->invalidate();
        fG = G::Eat;
        return true;
      }
    if (p.x() >= xOf(0)) return false;
    fS->focus();
    if (!page && p.x() < xOf(start())) {
      std::vector<std::pair<int, int>> more;
      loops(&more);
      for (auto& [ti, n] : more)
        if (moreRect(ti).makeOutset(3, 3).contains(p.x(), p.y())) {
          fG = G::Eat;
          fS->selectTrack(ti);
          fS->setMode(ArrangeScreen::Mode::Clips);
          return true;
        }
    }
    if (card >= 0) {
      fG = G::Card;
      fCard = S->shelf[card].id;
      fGrab = beatAt(p.x()) - S->shelf[card].b;
      fGrabY = p.y() - cardRect(card).top();
      return true;
    }
    if (onPage && e.clicks == 2) {  // Live, with this clip selected
      const std::string id = on ? on->clip->id : "";
      fG = G::Eat;
      fS->setMode(ArrangeScreen::Mode::Live);
      if (!id.empty()) fS->select({id}, false);
      return true;
    }
    if (on) {
      fG = G::Page;
      fCard = on->clip->id;
      fGrab = (p.x() - on->r.left()) / pageZoom();
      fS->selectTrack(on->track);
      return true;
    }
    if (l >= 0) {
      fLoop = L[l];
      fGrab = beatAt(p.x()) - start();
      fS->selectTrack(fLoop.track);
      const bool hold = S->ses.pressOf(S->tracks[fLoop.track].id, fLoop.scene) == "hold";
      fG = hold ? G::Hold : G::Loop;
      if (hold) press(fLoop);
      return true;
    }
    fS->select({}, false);
    fG = G::Pan;
    return true;
  }
  if (fG == G::None) return false;
  if (e.kind == PointerEvent::Move) {
    if (fG == G::Pan) { fS->scrollBy(-(p.x() - fP.x()) / fS->view().ppb, -(p.y() - fP.y())); fP = p; return true; }
    if (fG == G::Eat) return true;
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 4) return true;
    if (!fMoved) { fMoved = true; fT->invalidate(); }
    edge(p);
    carry(p);
    return true;
  }
  if (e.kind != PointerEvent::Up) return false;
  const G g = fG;
  const bool moved = fMoved;
  const song::Clip* k = inHand();
  const Zone z = zoneAt(p);
  const Target t = k ? target(p, *k) : Target();
  const double len = k ? drawnLen(*k, kShelfBars) : 0, b = std::clamp(beatAt(p.x()) - fGrab, 2 * minBeat(), std::min(-len, 0.0));
  const double yo = yoOf(p.y() - (g == G::Card ? fGrabY : cardHeight() / 2));
  fG = G::None;
  fMoved = false;
  if (g == G::Hold) fS->launcher().release(fS->beatNow());
  if (g == G::Pan || g == G::Eat) return true;
  fT->invalidate();
  if (!moved) {
    if (g == G::Card) listen(fCard);
    else if (g == G::Loop) press(fLoop);
    return true;
  }
  if (!k) return true;
  if (g == G::Page) {
    if (z == Zone::Shelf || t.track < 0) return true;
    const std::string to = S->tracks[t.track].id;
    if (!t.ok) fS->hNotify("This clip does not fit this track.", 0);
    else if (t.dock) { if (S->moveOnLivePage(fCard, to, t.beat)) done(); }
    else if (S->livePageToSong(fCard, to, t.beat)) { done(true); fS->hNotify("Copied to the song", 0); }
    return true;
  }
  const std::string from = S->tracks[std::clamp(fLoop.track, 0, (int)S->tracks.size() - 1)].id;
  if (z == Zone::Shelf) {
    if (p.x() >= xOf(0) && g == G::Card) return true;
    double y = yo;
    if (g == G::Card) { if (S->moveParked(fCard, b, yo)) done(); }  // by hand it may lie on another one
    else { const double x = freeSpot(b, y, len); if (!S->parkLoop(from, fLoop.scene, x, y).empty()) done(); }
    return true;
  }
  if (t.track < 0) return true;
  if (!t.ok) { fS->hNotify("This clip does not fit this track.", 0); return true; }
  const std::string to = S->tracks[t.track].id;
  if (g == G::Card) {
    if (t.dock && page) {
      const fm::Value shelf = S->value().get("shelf");
      for (size_t i = 0; i < shelf.size(); ++i)
        if (const fm::Value id = shelf.at(i).get("id"); id.isStr() && std::string(id.str()) == fCard && S->copyOntoLivePage(shelf.at(i).get("c"), to, t.beat)) { done(); break; }
    } else if (t.dock) { if (!S->parkedToDock(fCard, to).empty()) done(); }
    else if (S->parkedToSong(fCard, to, t.beat)) done(true);
  } else if (t.dock) {
    if (to != from) {
      if (const auto* st = fS->launcher().state(from); st && (st->playing == fLoop.scene || st->queued == fLoop.scene)) fS->launcher().stop(from, fS->beatNow());
      // it keeps its scene when the other track has room there
      if (S->ses.slot(to, fLoop.scene) ? S->dockMove(from, fLoop.scene, to) : S->moveSlot(from, fLoop.scene, fLoop.scene, false, to)) done();
    }
  } else if (S->loopToSong(from, fLoop.scene, to, t.beat)) {
    done(true);
  }
  return true;
}

bool LoopDock::rulerPointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down || !fS->song() || p.x() >= xOf(0)) return false;
  if (!open()) {  // empty space: a right-click offers the dock
    if (e.button == 1) menu({winPt(p).x(), fS->ruler()->winRect().top() + p.y()});
    return true;
  }
  if (recordDot().makeOutset(3, 3).contains(p.x(), p.y()) && e.button == 0) { fS->hCommand("ses.record"); fS->ruler()->invalidate(); return true; }
  if (menuButton().makeOutset(1, 3).contains(p.x(), p.y()) || e.button == 1) { menu(e.button == 1 ? SkPoint{winPt(p).x(), fS->ruler()->winRect().top() + p.y()} : SkPoint{winPt({menuButton().left(), 0}).x(), fS->ruler()->winRect().bottom()}); return true; }
  return true;  // no song there to locate to
}

// ---- a launcher clip from a floating window: from here on it is a loop in the hand

void LoopDock::carrySlot(int track, const std::string& scene, SkPoint p, bool over) {
  if (!over) {
    if (fG == G::Loop) { fG = G::None; fMoved = false; fT->invalidate(); }
    return;
  }
  if (fG != G::Loop) { fG = G::Loop; fLoop = Loop{SkRect::MakeEmpty(), track, scene}; fGrab = 0; fMoved = true; fDirty = SkRect::MakeEmpty(); }
  edge(p);
  carry(p);
}
void LoopDock::dropSlot(SkPoint p, bool over) {
  if (fG != G::Loop) return;
  if (!over) { carrySlot(0, "", p, false); return; }
  PointerEvent e;
  e.kind = PointerEvent::Up;
  pointer(e, p);
}
bool ArrangeScreen::carrySlot(int track, const std::string& scene, SkPoint win) {
  const SkRect r = fTimeline->winRect();
  const bool over = window() && fMode != Mode::Clips && window()->viewAt(win) == fTimeline;
  dock()->carrySlot(track, scene, {win.x() - r.left(), win.y() - r.top()}, over);
  return over;
}
bool ArrangeScreen::dropSlot(SkPoint win) {
  const SkRect r = fTimeline->winRect();
  const bool over = window() && fMode != Mode::Clips && window()->viewAt(win) == fTimeline;
  dock()->dropSlot({win.x() - r.left(), win.y() - r.top()}, over);
  return over;
}

// ---- a song clip dragged out of the song

bool LoopDock::drag(const std::string& clipId, SkPoint p, double grab) {
  fClip = clipId;
  fGrab = grab;
  edge(p);
  const Zone z = zoneAt(p);
  if (z != fZone) { fZone = z; fT->invalidate(); }
  if (z == Zone::None) { fClip.clear(); return false; }
  carry(p);
  return true;
}
void LoopDock::dragEnd() {
  if (fZone != Zone::None) fT->invalidate();
  fZone = Zone::None;
  fClip.clear();
}
bool LoopDock::drop(const std::string& clipId, SkPoint p, bool copy) {
  const Zone z = fZone;
  const double grab = fGrab;
  dragEnd();
  song::Song* S = fS->song();
  int a, b;
  if (z == Zone::None || !S || !S->findClip(clipId, a, b)) return false;
  const song::Clip k = S->tracks[a].clips[b];
  if (z == Zone::Shelf) {
    const double len = drawnLen(k, kShelfBars);
    double yo = yoOf(p.y() - cardHeight() / 2);
    const double at = freeSpot(std::clamp(beatAt(p.x()) - grab, minBeat(), std::min(-len, 0.0)), yo, len);
    if (S->parkClip(clipId, at, yo, copy).empty()) return true;
    done(!copy);
    if (!fToldShelf) fS->hNotify("Parked in the clip dock. Click it to listen, drag it onto a track to use it.", 0);
    fToldShelf = true;
    return true;
  }
  fGrab = grab;
  const Target t = target(p, k);
  int ti = t.track;
  if (ti < 0 || !S->fits(ti, k)) ti = a;
  if (page) {  // a copy lands on the page, the song keeps its clip
    fm::Value v;
    for (const fm::Value& q : S->songClips(S->tracks[a].id)) if (q.get("id").isStr() && std::string(q.get("id").str()) == clipId) v = q;
    if (S->copyOntoLivePage(v, S->tracks[ti].id, t.beat)) { done(); fS->hNotify("Copied to Live, page " + S->livePages[S->liveCur].title(), 0); }
    return true;
  }
  if (S->dockClip(clipId, S->tracks[ti].id, !copy).empty()) return true;
  done(!copy);
  if (!fToldDock) fS->hNotify("Docked as a loop: click it to play it instead of the track's song clips. The notch at the song start hands the track back.", 0);
  fToldDock = true;
  return true;
}

// ================================================================================================== menus

namespace {
MenuItem item(const std::string& l, std::function<void()> f, bool danger = false) {
  MenuItem m;
  m.label = l;
  m.run = std::move(f);
  m.danger = danger;
  return m;
}
MenuItem pick(const std::string& l, bool on, std::function<void()> f) {
  MenuItem m = item(l, std::move(f));
  m.check = true;
  m.checked = on;
  return m;
}
}  // namespace

void LoopDock::menu(SkPoint at) {
  ArrangeScreen* A = fS;
  song::Song* S = A->song();
  if (!S || !A->window()) return;
  std::vector<MenuItem> m;
  if (!open()) {  // the empty space before the song
    m.push_back(item("Show the loop dock", [A] { A->setDock(true); }));
    openMenu(*A->window(), std::move(m), at);
    return;
  }
  m.push_back(pick("Show the Live page here", page, [this] { showPage(true); }));
  m.push_back(pick("Show the loops here", !page, [this] { showPage(false); }));
  m.push_back({"-"});
  m.push_back(pick("Record the loops into the song", A->hCommandOn("ses.record"), [A] { A->hCommand("ses.record"); A->ruler()->invalidate(); }));
  m.push_back(item("Stop all loops", [A] { A->launcher().stopAll(A->beatNow()); }));
  m.push_back(item("All tracks back to the song", [A] { A->launcher().backAll(A->beatNow()); }));
  m.push_back({"-"});
  MenuItem g;
  g.label = "Loop dock grid";
  for (const Style& s : dockStyles()) g.kids.push_back(pick(s.name, gridL == s.id, [A, id = std::string(s.id)] { A->setGridStyle(true, id); }));
  m.push_back(g);
  m.push_back({"-"});
  MenuItem e = item("Empty the clip dock", [this] { if (fS->song()->removeParked("")) done(); }, true);
  e.disabled = S->shelf.empty();
  m.push_back(e);
  MenuItem d = item("Empty the loop dock", [this] { fS->launcher().stopAll(fS->beatNow()); if (fS->song()->emptyDock()) done(); }, true);
  d.disabled = !S->ses.anyDock();
  if (std::any_of(S->ses.scenes.begin(), S->ses.scenes.end(), [](auto& q) { return !q.dock; })) d.sub = "The scenes of the Clips view stay";
  m.push_back(d);
  openMenu(*A->window(), std::move(m), at);
}

void LoopDock::pageMenu(const std::string& id, SkPoint at) {
  const song::LivePage& P = fS->song()->livePages[fS->song()->liveCur];
  std::vector<MenuItem> m;
  MenuItem head = item("Live, page " + P.title() + ", " + barsText(P.bars * bar(), bar()), nullptr);
  head.disabled = true;
  m.push_back(head);
  m.push_back(item("Open Live", [this, id] { fS->setMode(ArrangeScreen::Mode::Live); if (!id.empty()) fS->select({id}, false); }));
  if (!id.empty()) m.push_back(item("Remove from Live", [this, id] { if (fS->song()->removeFromLivePage(id)) done(); }, true));
  m.push_back({"-"});
  m.push_back(item("Show the loops here", [this] { showPage(false); }));
  openMenu(*fS->window(), std::move(m), at);
}

void LoopDock::cardMenu(const std::string& id, SkPoint at) {
  std::vector<MenuItem> m;
  m.push_back(item(fHear.id == id ? "Stop listening" : "Listen", [this, id] { listen(id); }));
  m.push_back(item("Remove from the clip dock", [this, id] { if (fS->song()->removeParked(id)) done(); }, true));
  openMenu(*fS->window(), std::move(m), at);
}

void LoopDock::loopMenu(const Loop& l, SkPoint at) {
  song::Song* S = fS->song();
  const song::Track& t = S->tracks[l.track];
  const std::string tid = t.id, sid = l.scene;
  const song::SlotClip& k = *S->ses.slot(tid, sid);
  const song::LaunchState* st = fS->launcher().state(tid);
  const bool on = st && (st->playing == sid || st->queued == sid);
  std::vector<MenuItem> m;
  m.push_back(item(on ? "Stop this loop" : "Start this loop", [this, on, tid, l] { if (on) fS->launcher().stop(tid, fS->beatNow()); else press(l); inval(); }));
  if (st) m.push_back(item("Hand " + t.name + " back to the song", [this, tid] { fS->launcher().back(tid, fS->beatNow()); fT->invalidate(); }));
  if (k.midi) m.push_back(item("Edit notes", [this, tid, sid] { fS->hEditSlot(tid, sid); }));
  m.push_back({"-"});
  std::vector<MenuItem> rules = slotRules(fS, tid, sid, [this] { done(); });
  MenuItem len = std::move(rules.back());  // the length stays under the envelopes
  rules.pop_back();
  for (MenuItem& r : rules) m.push_back(std::move(r));
  MenuItem en;
  en.label = "Looping envelopes";
  static const std::pair<const char*, const char*> kEnv[] = {{"vol", "Volume"}, {"pan", "Pan"}, {"cut", "Filter cutoff"}, {"res", "Resonance"}};
  for (auto [key, name] : kEnv)
    en.kids.push_back(pick(name, k.env.count(key) > 0, [this, tid, sid, key = std::string(key)] {
      const song::SlotClip* q = fS->song()->ses.slot(tid, sid);
      if (q && q->env.count(key)) setEnv(tid, sid, key, {}, 0, false, "Remove looping envelope"); else addEnv(tid, sid, key);
    }));
  m.push_back(en);
  m.push_back(len);
  m.push_back({"-"});
  m.push_back(item("Rename…", [this, tid, sid] {
    const song::SlotClip* q = fS->song()->ses.slot(tid, sid);
    if (q) askText(*fS->window(), "Rename clip", q->name, [this, tid, sid](const std::string& v) { if (!v.empty() && fS->song()->setSlotName(tid, sid, v)) done(); });
  }));
  m.push_back(item("Copy to Live", [this, tid, sid] { slotToLive(fS, tid, sid); }));
  m.push_back(item("Show in the Clips view", [this, tid, sid] { fS->hShowInClips(tid, sid); }));
  m.push_back(item("Park a copy in the clip dock", [this, tid, sid] {
    const song::SlotClip* k = fS->song()->ses.slot(tid, sid);
    if (!k) return;
    double yo = cardHeight() + 8;
    const double len = drawnLen(*k, kShelfBars), b = freeSpot(start(), yo, len);
    if (fS->song()->parkLoop(tid, sid, b, yo).empty()) return;
    done();
    if (fS->view().y0 > -yo - 6) { fS->view().y0 = -(float)yo - 6; fS->viewChanged(); }
  }));
  m.push_back(item(S->ses.dockScene(sid) ? "Remove from the dock" : "Remove from the dock and the Clips view", [this, tid, sid, on] {
    if (on) fS->launcher().stop(tid, fS->beatNow());
    if (fS->song()->clearSlot(tid, sid)) done();
  }, true));
  openMenu(*fS->window(), std::move(m), at);
}

}  // namespace fn::ui
