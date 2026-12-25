// Fortuan Native (task RECB): take lanes in the arrangement, as in the old app (tasks LT H22 R2, FT-F7a, FT-F7b): one row
// per take under the track, newest on top. Drag across a lane to use that part, click it (or its header) to use all of it.
// Drawn with the timeline from what updateRows' song holds; the rows are read again only when the track's takes change.
#include <algorithm>
#include <cmath>
#include <set>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/takes.h"
#include "include/core/SkPath.h"

namespace fn::ui {

const std::vector<ArrangeScreen::TakeRow>& ArrangeScreen::takeRows(int ti) {
  static const std::vector<TakeRow> none;
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return none;
  const fm::Value t = fSong->trackValue(ti), tk = t.get("tk"), clips = t.get("clips");
  if (!tk.isObj() && !tk.isArr()) return none;
  TakeCache& C = fTakeRows[fSong->tracks[(size_t)ti].id];
  if (C.tk.node() == tk.node() && C.clips.node() == clips.node()) return C.rows;
  C.tk = tk;
  C.clips = clips;
  C.rows.clear();
  for (const pr::Takes& T : takes::of(*fSong, ti)) {
    int lo = 127, hi = 0;
    const size_t first = C.rows.size();
    for (const pr::TakePass& p : T.P) {
      TakeRow r;
      r.set = T.id;
      r.k = p.k;
      r.name = "Take " + std::to_string(T.number(p.k));
      r.x0 = T.a + p.x0;
      r.x1 = T.a + p.x1;
      for (const fm::Value& q : p.cl) {
        song::Clip c = song::Song::clipFrom(q);
        c.start += T.a;
        for (auto& n : c.notes) { lo = std::min<int>(lo, n.p); hi = std::max<int>(hi, n.p); }
        r.clips.push_back(std::move(c));
      }
      for (const pr::TakeSeg& g : T.comp) if (g.k == p.k) r.used.push_back({T.a + g.x0, T.a + g.x1});
      C.rows.push_back(std::move(r));
    }
    for (size_t i = first; i < C.rows.size(); ++i) { C.rows[i].lo = std::min(lo, hi); C.rows[i].hi = hi; }
  }
  return C.rows;
}

bool ArrangeScreen::useTake(int ti, int k, double beat, double a, double b) {
  // the set at `beat`; from a lane's header (no place of its own) the only one, or the nearest to the cursor
  const TakeRow* r = nullptr;
  double best = 1e300;
  for (const TakeRow& q : takeRows(ti)) {
    if (q.k != k) continue;
    const double d = beat < q.x0 ? q.x0 - beat : beat > q.x1 ? beat - q.x1 : 0;
    if (d < best) { best = d; r = &q; }
  }
  if (!r) return false;
  const std::string set = r->set;
  if (!takes::use(*fSong, ti, set, k, a, b)) return false;
  edited();
  return true;
}

// the tracks a range touches, also one drawn in a take lane only
static std::set<int> tracksIn(const ArrangeScreen& s, const ArrangeScreen::Range& r) {
  std::set<int> in;
  for (const ArrangeScreen::RowRef& w : s.rangeRows(r)) in.insert(w.track);
  for (int t : s.rangeSel(r).tracks) in.insert(t);
  return in;
}

bool ArrangeScreen::takesInRanges() const {
  for (const Range& r : ranges())
    for (int t : tracksIn(*this, r))
      for (const pr::Takes& T : takes::of(*fSong, t)) if (T.a < r.b && T.a + T.L > r.a) return true;
  return false;
}

bool ArrangeScreen::stepTake(int d) {
  if (!fSong) return false;
  const size_t steps = fSong->history().undoSteps().size();
  int no = 0, of = 0;
  std::string where;
  bool several = false;
  auto one = [&](int t, double a, double b) {
    int m = 0;
    const int n = takes::step(*fSong, t, a, b, d, &m);
    if (!n) return;
    several = several || (no && !where.empty() && where != fSong->tracks[(size_t)t].id);
    no = n;
    of = m;
    where = fSong->tracks[(size_t)t].id;
  };
  if (const std::vector<Range> rs = ranges(); !rs.empty()) {
    for (const Range& r : rs) for (int t : tracksIn(*this, r)) one(t, r.a, r.b);
  } else if (selTrack >= 0 && selTrack < (int)fSong->tracks.size()) {  // no range: all of the set at the cursor
    const pr::Takes* best = nullptr;
    const std::vector<pr::Takes> sets = takes::of(*fSong, selTrack);
    auto off = [&](const pr::Takes& T) { return fCursor < T.a ? T.a - fCursor : std::max(0.0, fCursor - T.a - T.L); };
    for (const pr::Takes& T : sets) if (!best || off(T) < off(*best)) best = &T;
    if (best) one(selTrack, best->a, best->a + best->L);
  }
  if (!no) {
    if (window()) window()->notify(ranges().empty() ? "This track has no takes." : "There are no takes in this range.", 0);
    return false;
  }
  if (fSong->history().undoSteps().size() > steps) {
    if (fSong->history().undoSteps().size() > steps + 1) fSong->squashSince(steps, "Use take");
    edited();
  }
  if (window()) window()->notify(several ? (d > 0 ? "The next take on every track here" : "The take before on every track here") : "Take " + std::to_string(no) + " of " + std::to_string(of), 0);
  return true;
}

void ArrangeScreen::takesMenu(int ti, std::vector<MenuItem>& out) {
  const std::vector<pr::Takes> sets = takes::of(*fSong, ti);
  if (sets.empty()) return;
  size_t n = 0;
  for (auto& T : sets) n = std::max(n, T.P.size());
  MenuItem tk;
  tk.label = "Takes (" + std::to_string(n) + ")";
  if (sets.size() == 1) {
    const pr::Takes& T = sets[0];
    for (size_t j = 0; j < T.P.size(); ++j) {
      MenuItem x;
      x.label = "Use take " + std::to_string(j + 1) + " (all of it)";
      x.check = true;
      x.checked = T.comp.size() == 1 && T.comp[0].k == T.P[j].k;
      x.run = [this, ti, id = T.id, k = T.P[j].k] { if (takes::use(*fSong, ti, id, k)) edited(); };
      tk.kids.push_back(x);
    }
    tk.kids.push_back({"-"});
  }
  MenuItem sh;
  const bool on = takes::shown(*fSong, ti);
  sh.label = on ? "Hide take lanes" : "Show take lanes";
  sh.run = [this, ti, on] { if (takes::show(*fSong, ti, !on)) edited(false); };
  tk.kids.push_back(sh);
  MenuItem fl;
  fl.label = "Keep the comp, drop the takes";
  fl.run = [this, ti] { if (takes::flatten(*fSong, ti)) edited(); };
  tk.kids.push_back(fl);
  out.push_back(tk);
}

void ArrangeScreen::takeLaneMenu(int ti, int k, double beat, SkPoint at) {
  if (!window()) return;
  const TakeRow* r = nullptr;
  for (const TakeRow& q : takeRows(ti)) if (q.k == k && (!r || (beat >= q.x0 && beat < q.x1))) r = &q;
  if (!r) return;
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; items.push_back(m); };
  add("Use all of " + std::string(r->name[0] == 'T' ? "take" + r->name.substr(4) : r->name), [this, ti, k, beat] { useTake(ti, k, beat, -1e9, 1e9); });
  add("Hide take lanes", [this, ti] { if (takes::show(*fSong, ti, false)) edited(false); });
  add("Keep the comp, drop the takes", [this, ti] { if (takes::flatten(*fSong, ti)) edited(); });
  if (takeMenuExtra) { items.push_back({"-"}); takeMenuExtra(items); }
  items.push_back({"-"});
  add("Delete this take", [this, ti, k, set = r->set] { if (takes::drop(*fSong, ti, set, k)) edited(); }, true);
  openMenu(*window(), items, at);
}

// ------------------------------------------------------------------------------------------------ the timeline

void ArrTimeline::drawTakeLane(SkCanvas* c, const Ctx& x, int ti, int li, float y, float h) {
  const song::Track& t = fS->fSong->tracks[(size_t)ti];
  const int k = t.lanes[(size_t)li].take;
  const SkRect clip = c->getLocalClipBounds();
  c->drawRect(SkRect::MakeLTRB(clip.left(), y, clip.right(), y + h), fillP(SkColorSetARGB(87, 0, 0, 0)));
  SkPaint in = fillP(mix(t.color, pageC(0xffffffff), 0.8f)), quiet = fillP(x.th.flat ? withAlpha(x.th.lab, 0.5f) : SkColorSetARGB(105, 200, 200, 210));
  in.setAntiAlias(false);
  quiet.setAntiAlias(false);
  for (const auto& r : fS->takeRows(ti)) {
    if (r.k != k) continue;
    const float xa = xOf(r.x0), xb = xOf(r.x1);
    if (xb < clip.left() || xa > clip.right()) continue;
    c->drawRect(SkRect::MakeLTRB(xa, y + 1, xb, y + h - 1), fillP(SkColorSetARGB(12, 255, 255, 255)));
    for (auto [a, b] : r.used) c->drawRect(SkRect::MakeLTRB(xOf(a), y + 1, xOf(b), y + h - 1), fillP(withAlpha(t.color, 0.3f)));
    auto plays = [&](double b) { for (auto [p, q] : r.used) if (b >= p - 1e-9 && b < q) return true; return false; };
    c->save();
    c->clipRect(SkRect::MakeLTRB(xa, y + 1, xb, y + h - 1));
    for (const song::Clip& k2 : r.clips) {
      if (k2.midi) {
        const float rg = (float)std::max(6, r.hi - r.lo);
        const auto mesh = [&](const SkPaint& p) {
          return noteMesh(k2, [&](int q) { return std::round(y + h - 5 - (q - r.lo) / rg * (h - 19)); }, 2, p.getColor(), fS->fV.ppb * std::max(0.1f, c->getTotalMatrix().getScaleX()));
        };
        const float x0 = xOf(k2.start);
        if (x0 > clip.right() || xOf(k2.start + k2.len) < clip.left()) continue;
        auto part = [&](const sk_sp<SkVertices>& m) {
          c->save();
          c->translate(x0, 0);
          c->scale((float)fS->fV.ppb, 1);
          drawNoteMesh(c, m);
          c->restore();
        };
        c->save();
        for (auto [a, b] : r.used) c->clipRect(SkRect::MakeLTRB(xOf(a), y, xOf(b), y + h), SkClipOp::kDifference);
        part(mesh(quiet));
        c->restore();
        if (!r.used.empty()) {  // the parts the song plays
          const sk_sp<SkVertices> lit = mesh(in);
          for (auto [a, b] : r.used) {
            c->save();
            c->clipRect(SkRect::MakeLTRB(xOf(a), y, xOf(b), y + h));
            part(lit);
            c->restore();
          }
        }
        continue;
      }
      auto pk = fS->fSong->peaks.find(k2.buf);
      if (pk == fS->fSong->peaks.end() || pk->second.n() <= 0) continue;
      const song::Peaks& P = pk->second;
      const double perBeat = P.n() / (P.frames / P.sr * fS->fSong->bpm / 60.0);  // bins a beat
      const int c0 = (int)std::floor(std::max(clip.left(), xOf(k2.start))), c1 = (int)std::ceil(std::min(clip.right(), xOf(k2.start + k2.len)));
      const float cy = y + h / 2, hh = h / 2 - 3;
      SkPath path[2];
      for (int px = c0; px < c1; ++px) {
        const double b0 = beatAt((float)px) - k2.start + k2.off;
        const int i0 = std::max(0, (int)std::floor(b0 * perBeat)), i1 = std::min(P.n(), std::max(i0 + 1, (int)std::floor((b0 + 1 / fS->fV.ppb) * perBeat)));
        int m = 0;
        for (int q = i0; q < i1; ++q) m = std::max({m, (int)P.mm[2 * (size_t)q + 1], -(int)P.mm[2 * (size_t)q]});
        if (!m) continue;
        const float v = std::max(0.5f, std::min(1.f, m / 32767.f) * hh);
        path[plays(beatAt(px + 0.5f)) ? 1 : 0].addRect(SkRect::MakeLTRB((float)px, cy - v, px + 1.f, cy + v));
      }
      c->drawPath(path[0], quiet);
      c->drawPath(path[1], in);
    }
    c->restore();
    const bool any = !r.used.empty();
    c->drawRect(SkRect::MakeLTRB(std::round(xa) + 0.5f, y + 1.5f, std::max(std::round(xa) + 1.f, std::round(xb) - 0.5f), y + h - 1.5f),
                lineP(any ? withAlpha(mix(t.color, pageC(0xffffffff), 0.75f), 0.9f) : SkColorSetARGB(41, 255, 255, 255)));
    textAt(c, x, r.name, std::max(0.f, xa) + 6, y + 13, 10, SkColorSetARGB(217, 255, 255, 255), false, true);
  }
  if (fG == G::Take && fMoved && fLaneTrack == ti && fTakeK == k) {  // the part under the swipe
    const float a = xOf(std::min(fB0, fTakeB)), b = xOf(std::max(fB0, fTakeB));
    c->drawRect(SkRect::MakeLTRB(a, y + 1, b, y + h - 1), fillP(withAlpha(x.th.accent, 0.3f)));
    c->drawRect(SkRect::MakeLTRB(a, y + 1, a + 1, y + h - 1), fillP(x.th.accent));
    c->drawRect(SkRect::MakeLTRB(b - 1, y + 1, b, y + h - 1), fillP(x.th.accent));
  }
  c->drawLine(clip.left(), std::floor(y + h) - 0.5f, clip.right(), std::floor(y + h) - 0.5f, lineP(withAlpha(x.th.line, 0.5f)));
}

bool ArrTimeline::takePointer(const PointerEvent& e, SkPoint p, int ti, int li) {
  const int k = fS->fSong->tracks[(size_t)ti].lanes[(size_t)li].take;
  fG = G::None;
  if (e.button == 1) {
    const SkRect wr = winRect();
    fS->takeLaneMenu(ti, k, beatAt(p.x()), {wr.left() + p.x(), wr.top() + p.y()});
    return true;
  }
  bool there = false;  // a press beside the take does nothing
  for (const auto& r : fS->takeRows(ti)) there |= r.k == k && beatAt(p.x()) >= r.x0 && beatAt(p.x()) < r.x1;
  if (!there) return true;
  fG = G::Take;
  fLaneTrack = ti;
  fLaneIdx = li;
  fTakeK = k;
  fP0 = p;
  fB0 = fTakeB = fS->snapBeat(beatAt(p.x()), e.mods & kShift);
  return true;
}

void ArrTimeline::takeDrag(const PointerEvent& e, SkPoint p) {
  const float top = fS->laneTop(fLaneTrack, fLaneIdx) - fS->fV.y0;
  auto redraw = [&](double a, double b) { invalidate(SkRect::MakeLTRB(xOf(std::min(a, b)) - 2, top, xOf(std::max(a, b)) + 2, top + fS->laneHeight(fLaneTrack, fLaneIdx))); };
  if (e.kind == PointerEvent::Move) {
    const double was = fTakeB, now = fS->snapBeat(beatAt(p.x()), e.mods & kShift);
    const bool first = !fMoved && std::fabs(p.x() - fP0.x()) > 3;
    fMoved |= first;
    if (!fMoved || (now == was && !first)) return;
    fTakeB = now;
    redraw(first ? fB0 : was, now);
    return;
  }
  if (e.kind != PointerEvent::Up) return;
  fG = G::None;
  redraw(fB0, fTakeB);
  const double at = beatAt(fP0.x());
  if (!fMoved) fS->useTake(fLaneTrack, fTakeK, at, -1e9, 1e9);
  else if (std::fabs(fTakeB - fB0) > 1e-6) fS->useTake(fLaneTrack, fTakeK, at, std::min(fB0, fTakeB), std::max(fB0, fTakeB));
}

}  // namespace fn::ui
