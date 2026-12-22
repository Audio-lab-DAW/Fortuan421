// Fortuan Native (task W1-C): snap as in the web app (see snap.h). Nothing runs until something is dragged; the list of clip
// edges is made once per drag.
#include "arrange/snap.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"

namespace fn::ui {

const std::vector<SnapChoice>& snapChoices() {
  static const std::vector<SnapChoice> L = {
      {"auto", "Adaptive grid (follows the zoom)", "Grid", -1},
      {"8bar", "8 bars", "8 bars", 32}, {"4bar", "4 bars", "4 bars", 16}, {"2bar", "2 bars", "2 bars", 8},
      {"bar", "1 bar", "1 bar", 4}, {"1/2", "1/2 bar", "1/2 bar", 2},
      {"1/4", "Beat (1/4)", "1/4", 1}, {"1/8", "1/8", "1/8", 0.5}, {"1/16", "1/16", "1/16", 0.25}, {"1/32", "1/32", "1/32", 0.125},
      {"1/4T", "1/4 triplet", "1/4T", 2 / 3.0}, {"1/8T", "1/8 triplet", "1/8T", 1 / 3.0}, {"1/16T", "1/16 triplet", "1/16T", 1 / 6.0},
      {"tick", "Ticks (1/960 beat)", "Ticks", 1 / 960.0}, {"smp", "Samples (finest)", "Smp", -2},
      {"off", "Off: place freely", "Off", 0}};
  return L;
}

const SnapChoice& snapChoice(const std::string& id) {
  const std::string k = id == "Off" ? "off" : id == "1 bar" ? "bar" : id;
  for (const SnapChoice& s : snapChoices()) if (k == s.id) return s;
  return snapChoices()[0];
}

const std::vector<std::pair<std::string, std::string>>& outsideStyles() {
  static const std::vector<std::pair<std::string, std::string>> L = {{"fade", "Fade out"}, {"hatch", "Fine hatch"}, {"dots", "Dots"}, {"bars", "Dashed bar lines"}, {"cross", "Crosses"}, {"none", "Nothing"}};
  return L;
}

double ArrangeScreen::snapStep() const {
  const double s = snapChoice(snap).beats;
  if (s >= 0) return s;
  if (s < -1.5) return (fSong ? fSong->bpm : 120) / 60 / 48000;
  // the finest lines that are clearly there: you snap to what you see
  for (double q : {0.25, 0.5, 1.0}) if ((q > 0.25 || snapOpt.sixteenths) && q * fV.ppb >= 11.3) return q;
  return 4;
}

void ArrangeScreen::snapHold(bool on, bool loop) {
  fSnapHeld = on;
  fSnapLoop = loop;
  fSnapEdges.clear();
  if (on && snapOpt.edges) fSnapEdges = snapEdges();
}

// the starts and ends of the clips that are not in the hand, and the loop's
std::vector<double> ArrangeScreen::snapEdges() const {
  std::vector<double> L;
  if (!fSong) return L;
  for (const song::Track& t : fSong->tracks)
    for (const song::Clip& c : t.clips) if (!sel.count(c.id)) { L.push_back(c.start); L.push_back(c.start + c.len); }
  if (fSnapLoop && fSong->loopB > fSong->loopA) { L.push_back(fSong->loopA); L.push_back(fSong->loopB); }
  return L;
}

bool ArrangeScreen::snapMagnet(double b, double* to) const {
  if (!snapOpt.edges || snapStep() <= 0) return false;
  const std::vector<double> now = fSnapHeld ? std::vector<double>() : snapEdges();
  double best = 8 / std::max(1e-6, (double)fV.ppb);
  bool hit = false;
  for (double x : fSnapHeld ? fSnapEdges : now) if (std::fabs(x - b) < best) { best = std::fabs(x - b); *to = x; hit = true; }
  return hit;
}

double ArrangeScreen::gridBeat(double b) const {
  const double s = snapStep();
  if (s <= 0) return b;
  if (s >= 4 && fSong && !fSong->sigs.flat()) {  // whole bars of the song (task RST-A)
    const int n = std::max(1, (int)std::lround(s / 4)), i = fSong->sigs.pos(std::max(0.0, b)).bar / n * n;
    const double lo = fSong->sigs.barStart(i), hi = fSong->sigs.barStart(i + n);
    return b - lo > hi - b ? hi : lo;
  }
  return std::round(b / s) * s;
}

double ArrangeScreen::snapBeat(double b, bool free) const {
  const double s = snapStep();
  if (free || s <= 0) return b;
  double m;
  return snapMagnet(b, &m) ? m : gridBeat(b);
}

// a clip that starts at `start` and is moved by d: the grid (or whole steps from where it was), then a clip edge near its start or end
double ArrangeScreen::snapMove(double start, double d, double len, bool free) const {
  const double raw = start + d, s = snapStep();
  if (free || s <= 0) return raw;
  const double at = snapOpt.relative ? start + std::round(d / s) * s : gridBeat(raw);
  double a, b;
  const bool ha = snapMagnet(raw, &a), hb = snapMagnet(raw + len, &b);
  if (ha && (!hb || std::fabs(a - raw) <= std::fabs(b - raw - len))) return a;
  return hb ? b - len : at;
}

void ArrangeScreen::snapMenu(SkPoint at) {
  if (!window()) return;
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f) -> MenuItem& { MenuItem m; m.label = l; m.run = std::move(f); items.push_back(std::move(m)); return items.back(); };
  auto save = [this](const std::string& id, const std::string& v) { if (savePref) savePref(id, v); };
  auto flag = [&](const char* l, const char* id, bool on) {
    MenuItem& m = add(l, [save, id, now = std::make_shared<bool>(on)] { *now = !*now; save(id, *now ? "1" : "0"); });
    m.check = m.keep = true;
    m.checked = on;
  };
  const SnapChoice& cur = snapChoice(snap);
  add("Snap in the arrangement", {}).head = true;
  MenuItem& on = add("Snap on", [this] { if (runCmd) runCmd("snap.toggle"); });
  on.check = true;
  on.checked = cur.beats != 0;
  for (const SnapChoice& s : snapChoices()) {
    const std::string id = s.id;
    for (auto [first, head] : {std::pair{"auto", "Grid"}, {"8bar", "Bars"}, {"1/4", "Notes"}, {"1/4T", "Triplets"}, {"tick", "Fine"}}) if (id == first) add(head, {}).head = true;
    if (id == "off") continue;  // "Snap on" is its switch
    MenuItem& m = add(s.menu, [save, id] { save("arrange.snap", id); });
    m.check = true;
    m.checked = &s == &cur;
  }
  add("Also", {}).head = true;
  flag("Snap to clip edges and the loop (magnetic)", "arrange.snapEdges", snapOpt.edges);
  flag("Snap automation dots", "arrange.snapDots", snapOpt.dots);
  flag("Relative: moved clips keep their offset from the grid", "arrange.snapRelative", snapOpt.relative);
  flag("Show sixteenth lines", "arrange.sixteenths", snapOpt.sixteenths);
  add("Outside the song", {}).head = true;
  std::string now = "Fade out";
  std::vector<MenuItem> kids;
  for (const auto& [id, name] : outsideStyles()) {
    MenuItem m;
    m.label = name;
    m.check = true;
    m.checked = id == snapOpt.outside;
    if (m.checked) now = name;
    m.run = [save, id = id] { save("arrange.gridOutside", id); };
    kids.push_back(std::move(m));
  }
  add("Grid after the song end: " + now, {}).kids = std::move(kids);
  openMenu(*window(), std::move(items), at);
}

void ArrangeScreen::setSnapOptions(const SnapOptions& o) {
  snapOpt = o;
  if (fTimeline) fTimeline->invalidate();
  snapChanged();
}

void ArrangeScreen::snapChanged() {
  if (!fSnapBtn) return;
  fSnapBtn->setText(snapChoice(snap).button);
  fSnapBtn->invalidate();
}

// ---------------------------------------------------------------------------------------------------- the grid

// the song's lines up to its end; behind it the chosen style, drawn with the arrangement and only what is asked for
void ArrTimeline::paintGrid(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const ArrView& v = fS->fV;
  const SkRect clip = c->getLocalClipBounds();
  const double b0 = beatAt(std::max(0.f, clip.left())), b1 = beatAt(clip.right());
  const song::Song* S = fS->fSong.get();
  const double end = S ? std::max(S->endBeat, S->loopB) : 1e9;
  const std::string& st = fS->snapOpt.outside;
  const double fade = st == "fade" ? 20 : 0;  // five bars
  double minor = gridStep(v.ppb, 10);
  if (!fS->snapOpt.sixteenths) minor = std::max(minor, 1.0);
  const double major = std::max(4.0, gridStep(v.ppb, 48));
  auto line = [&](double g, float k, bool bar) {
    const float gx = std::floor(xOf(g)) + 0.5f;
    c->drawLine(gx, clip.top(), gx, clip.bottom(), lineP(withAlpha(th.line, (bar ? 1.f : 0.45f) * k)));
  };
  auto dim = [&](double g) { return g <= end ? 1.f : float(1 - (std::floor((g - end) / 4) + 0.5) / 5); };
  if (S && !S->sigs.flat()) {  // other time signatures (task RST-A): from bar to bar
    const song::SigMap& G = S->sigs;
    const int every = std::max(1, (int)std::lround(major / 4));
    const double z = std::min(b1, end + fade - 1e-6);
    for (int bar = G.pos(std::max(0.0, b0)).bar; G.barStart(bar) <= z; ++bar) {
      const double s0 = G.barStart(bar), s1 = G.barStart(bar + 1);
      if (bar % every == 0 || (s1 - s0) * v.ppb >= 10) line(s0, dim(s0), bar % every == 0);
      if (minor < 4) for (double g = s0 + minor; g < std::min(s1, z) - 1e-6; g += minor) line(g, dim(g), false);
    }
  } else
    for (double g = std::floor(b0 / minor) * minor; g <= std::min(b1, end + fade - 1e-6); g += minor) line(g, dim(g), std::fmod(g, major) == 0);
  if (b1 <= end || st == "fade" || st == "none") return;
  const float xa = std::max(clip.left(), xOf(end)), xb = clip.right();
  c->save();
  c->clipRect(SkRect::MakeLTRB(xa, clip.top(), xb, clip.bottom()));
  const SkColor ink = th.light ? th.ink : SK_ColorWHITE;
  double n = 4;
  while (n * v.ppb < 14) n *= 2;
  const double first = std::floor((std::max(b0, end) - end) / n) * n + end;
  std::vector<SkPoint> pts;
  auto rows = [&](auto f) {
    for (size_t i = 0; S && i < S->tracks.size(); ++i) {
      if (S->tracks[i].hidden) continue;
      const float y = fS->fRowY[i] - v.y0, h = fS->rowHeight((int)i);
      if (y < clip.bottom() && y + h > clip.top()) f(y, h);
    }
  };
  if (st == "hatch") {
    const float h = bounds().height(), s = 9;
    for (float q = std::floor((xa - h) / s) * s; q < xb; q += s) { pts.push_back({q, h}); pts.push_back({q + h, 0}); }
    c->drawPoints(SkCanvas::kLines_PointMode, {pts.data(), pts.size()}, lineP(withAlpha(ink, 0.07f)));
  } else if (st == "bars") {
    for (double g = first; g <= b1; g += n)
      for (float y = std::floor(clip.top() / 9) * 9; y < clip.bottom(); y += 9) { const float gx = std::floor(xOf(g)) + 0.5f; pts.push_back({gx, y}); pts.push_back({gx, y + 2}); }
    c->drawPoints(SkCanvas::kLines_PointMode, {pts.data(), pts.size()}, lineP(withAlpha(ink, 0.2f)));
  } else if (st == "cross") {
    while (n * v.ppb < 44) n *= 2;
    for (double g = std::floor((std::max(b0, end) - end) / n) * n + end; g <= b1; g += n)
      rows([&](float y, float h) { const float gx = std::floor(xOf(g)) + 0.5f, gy = std::floor(y + h) + 0.5f; for (SkPoint p : {SkPoint{gx - 4, gy}, {gx + 5, gy}, {gx, gy - 4}, {gx, gy + 5}}) pts.push_back(p); });
    c->drawPoints(SkCanvas::kLines_PointMode, {pts.data(), pts.size()}, lineP(withAlpha(ink, 0.22f)));
  } else if (st == "dots") {
    double q = 1;
    while (q * v.ppb < 12) q *= 2;
    for (double g = std::floor((std::max(b0, end) - end) / q) * q + end; g <= b1; g += q)
      rows([&](float y, float h) { for (int k = 1; k <= 3; ++k) pts.push_back({std::floor(xOf(g)) + 0.5f, std::floor(y + h * k / 3) - 1.5f}); });
    SkPaint p = lineP(withAlpha(ink, 0.3f), 1.5f);
    c->drawPoints(SkCanvas::kPoints_PointMode, {pts.data(), pts.size()}, p);
  }
  c->restore();
}

}  // namespace fn::ui
