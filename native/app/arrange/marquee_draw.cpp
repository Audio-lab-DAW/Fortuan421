// Fortuan Native: drawing a marquee (Ilja's picks of 25 Dec 2026).
//   - Space held moves what is being drawn; an edge finds a hit that is nearer than the Snap grid
//   - a double-click with the Marquee tool takes the whole phrase; a drag in the strip along the top takes all tracks
//   - the Lasso: a loose shape around notes and automation dots, which then get the marquee's handles
//   - Option+Space plays only the marquee, and Record replaces only it (files/record.cpp asks recordPiece)
// Nothing here runs by itself: hits and silences are looked up around the pointer, in the peaks the waves are drawn from.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/lane_hand.h"
#include "arrange/range_box.h"
#include "song/shape.h"

namespace fn::ui {
using Range = ArrangeScreen::Range;

namespace {
// loudness of a recording around a place, from its finest peaks: 0..1 a bin
struct Loud {
  const std::vector<int16_t>* mm = nullptr;
  double secs = 0;  // one bin
  int n = 0;
  double at(int i) const { return i < 0 || i >= n ? 0 : std::max(std::abs((double)(*mm)[(size_t)(2 * i)]), std::abs((double)(*mm)[(size_t)(2 * i + 1)])) / 32767.0; }
};
Loud loudOf(const song::Song& S, const song::Clip& c) {
  Loud l;
  const auto pk = S.peaks.find(c.buf);
  if (pk == S.peaks.end() || pk->second.sr <= 0) return l;
  const song::Peaks& P = pk->second;
  if (P.levels && !P.levels->levels.empty() && P.levels->levels.front().n() > 0) {
    const auto& L = P.levels->levels.front();
    l.mm = &L.mm;
    l.secs = L.frames / P.sr;
    l.n = L.n();
  } else if (P.n() > 0) {
    l.mm = &P.mm;
    l.secs = P.frames / P.sr / P.n();
    l.n = P.n();
  }
  return l;
}
}  // namespace

// ================================================================================================ hits and phrases

// a hit = the sound jumps up to at least 1.8 times what it was just before (as the hit markers of a warped clip)
double ArrangeScreen::hitNear(double beat, int t0, int t1, double reach) const {
  if (!fSong) return -1;
  double best = -1;
  for (int t = std::max(0, t0); t <= t1 && t < (int)fSong->tracks.size(); ++t) {
    if (fSong->tracks[(size_t)t].hidden) continue;
    for (const song::Clip& c : fSong->tracks[(size_t)t].clips) {
      if (c.midi || c.rev || c.mute || c.start > beat + reach || c.start + c.len < beat - reach) continue;
      const Loud L = loudOf(*fSong, c);
      if (!L.n) continue;
      const double lo = std::max(c.start, beat - reach), hi = std::min(c.start + c.len, beat + reach);
      const int from = (int)std::floor(fSong->secondOfBeat(c, lo) / L.secs), to = (int)std::ceil(fSong->secondOfBeat(c, hi) / L.secs);
      const int lead = (int)std::ceil(0.25 / L.secs), keep = std::max(1, (int)std::lround(0.01 / L.secs)), quiet = std::max(1, (int)std::lround(0.09 / L.secs));
      const double fall = std::pow(0.85, 1.0 / std::max(1.0, 0.012 / L.secs));
      double env = 0;
      int last = -quiet;
      for (int i = std::max(0, from - lead); i <= to && i < L.n; ++i) {
        const double a = L.at(i);
        const bool hit = a > 0.06 && a > env * 1.8 && i - last >= quiet;
        env = std::max(a, env * fall);
        if (!hit) continue;
        last = i;
        if (i < from) continue;
        int s = i;  // back to where it begins to rise
        while (s > 0 && i - s < keep && L.at(s - 1) < L.at(s) && L.at(s - 1) > a * 0.05) --s;
        const double b = fSong->beatOfSecond(c, s * L.secs);
        if (b >= lo - 1e-6 && b <= hi + 1e-6 && (best < 0 || std::fabs(b - beat) < std::fabs(best - beat))) best = b;
      }
    }
  }
  return best;
}

bool ArrangeScreen::phraseAt(double beat, int track, int lane, double& a, double& b) const {
  if (!fSong || track < 0 || track >= (int)fSong->tracks.size()) return false;
  const song::Track& t = fSong->tracks[(size_t)track];
  if (lane >= 0) {  // one hump: from the low point before it to the one after it
    if (!t.lanes[(size_t)lane].param) return false;
    const auto it = fSong->pauto.find(t.lanes[(size_t)lane].key.substr(2));
    if (it == fSong->pauto.end() || it->second.size() < 2) return false;
    const std::vector<song::Pt> p = song::bake(it->second);
    if (beat <= p.front().b || beat >= p.back().b) return false;
    size_t i = 1;
    while (i + 1 < p.size() && p[i].b <= beat) ++i;
    size_t l = i - 1, r = i;
    constexpr double kFlat = 0.004;
    if (std::fabs(p[l].v - p[r].v) < kFlat) {  // on a flat piece: that piece
      while (l > 0 && std::fabs(p[l - 1].v - p[l].v) < kFlat) --l;
      while (r + 1 < p.size() && std::fabs(p[r + 1].v - p[r].v) < kFlat) ++r;
    } else {
      if (p[l].v < p[r].v) while (r + 1 < p.size() && p[r + 1].v >= p[r].v - 1e-9) ++r;   // up to its top first
      else while (l > 0 && p[l - 1].v >= p[l].v - 1e-9) --l;
      while (l > 0 && p[l - 1].v < p[l].v - 1e-9) --l;
      while (r + 1 < p.size() && p[r + 1].v < p[r].v - 1e-9) ++r;
    }
    a = p[l].b;
    b = p[r].b;
    return b - a > 1e-3;
  }
  for (const song::Clip& c : t.clips) {
    if (beat < c.start || beat >= c.start + c.len) continue;
    if (c.midi) {  // one melody: notes with less than a beat of silence between them
      std::vector<std::pair<double, double>> n;
      for (const song::Note& x : c.notes)
        if (x.s < c.len && x.s + x.l > 0) n.push_back({std::max(0.0, (double)x.s), std::min(c.len, (double)(x.s + x.l))});
      std::sort(n.begin(), n.end());
      double x0 = -1, x1 = -1;
      const double at = beat - c.start;
      for (const auto& [s, e] : n) {
        if (x0 >= 0 && s - x1 < 1 - 1e-3) { x1 = std::max(x1, e); continue; }
        if (x0 >= 0 && at < x1) break;
        x0 = s;
        x1 = e;
      }
      if (x0 < 0 || at < x0 - 1 || at > x1 + 1) return false;
      a = c.start + x0;
      b = c.start + x1;
      return true;
    }
    const Loud L = loudOf(*fSong, c);
    if (!L.n) return false;
    const double s0 = fSong->secondOfBeat(c, c.start), s1 = fSong->secondOfBeat(c, c.start + c.len);
    const int lo = std::max(0, (int)std::floor(std::min(s0, s1) / L.secs)), hi = std::min(L.n - 1, (int)std::ceil(std::max(s0, s1) / L.secs));
    double top = 0;
    for (int i = lo; i <= hi; ++i) top = std::max(top, L.at(i));
    if (top < 1e-3) return false;
    const double still = std::max(0.0015, top * 0.022);  // 33 dB under its loudest place
    const int rest = std::max(1, (int)std::lround(0.3 / L.secs));
    const int m = std::clamp((int)std::lround(fSong->secondOfBeat(c, beat) / L.secs), lo, hi);
    auto walk = [&](int from, int dir) {  // the last sounding bin before a silence of 0.3 s
      int last = -1;
      for (int i = from; i >= lo && i <= hi; i += dir) {
        if (L.at(i) > still) last = i;
        else if (std::abs(i - (last < 0 ? from : last)) > rest) break;
      }
      return last;
    };
    int l = walk(m, -1), r = walk(m, 1);
    if (l < 0 && r < 0) return false;  // in a silence
    if (l < 0) l = walk(r, -1);
    if (r < 0) r = walk(l, 1);
    a = fSong->beatOfSecond(c, l * L.secs);
    b = fSong->beatOfSecond(c, (r + 1) * L.secs);
    if (b < a) std::swap(a, b);
    a = std::max(a, c.start);
    b = std::min(b, c.start + c.len);
    return b - a > 1e-3;
  }
  return false;
}

double ArrTimeline::edgeBeat(double beat, bool free, const std::string& top, const std::string& bottom) const {
  if (free) return beat;
  const double grid = fS->snapBeat(beat, false);
  if (fS->snapStep() <= 0) return grid;
  const auto track = [&](const std::string& k) { return fS->fSong->trackIndex(k.substr(0, k.find('|'))); };
  const double ppb = fS->fV.ppb, hit = fS->hitNear(beat, track(top), track(bottom), 8 / ppb);
  if (hit < 0) return grid;
  // on the grid as good as exactly: the line counts, so loops stay whole
  const double ms = fS->fSong->tempo.span(std::min(hit, grid), std::max(hit, grid)) * 1000;
  return ms < 12 || std::fabs(grid - beat) < std::fabs(hit - beat) ? grid : hit;
}

// ================================================================================================ Space moves what is drawn

bool ArrangeScreen::ownsSpace() const { return fTimeline && fTimeline->sweeps(); }

bool ArrTimeline::holdMove(SkPoint p) {
  const SkPoint d = p - fHoldP;
  fHoldP = p;
  if (!fHold || !fMoved) return false;
  fP0 += d;
  if (fG == G::Lasso) for (SkPoint& q : fLasso) q += d;
  return true;
}

// ================================================================================================ the strip along the top

void ArrTimeline::paintStrip(SkCanvas* c, const Ctx& x) {
  const bool tool = fS->toolShown() == ArrangeScreen::Tool::Marquee, now = fG == G::Range && fAllRows;
  if (!tool && !now) return;
  const SkRect r = SkRect::MakeLTRB(std::max(0.f, xOf(0)), 0, area().right(), kStrip - 1);
  c->drawRect(r, fillP(withAlpha(x.th.accent, now ? 0.55f : 0.22f)));
  c->drawRect(SkRect::MakeLTRB(r.left(), kStrip - 1, r.right(), kStrip), fillP(withAlpha(x.th.accent, 0.6f)));
}

// ================================================================================================ the Lasso

namespace {
bool inside(const std::vector<SkPoint>& L, SkPoint p) {
  bool in = false;
  for (size_t i = 0, j = L.size() - 1; i < L.size(); j = i++)
    if ((L[i].y() > p.y()) != (L[j].y() > p.y()) && p.x() < (L[j].x() - L[i].x()) * (p.y() - L[i].y()) / (L[j].y() - L[i].y()) + L[i].x()) in = !in;
  return in;
}
}  // namespace

// where a clip's notes lie on the screen, in the order of its list
std::vector<SkRect> ArrTimeline::noteRects(int track, int clip) const {
  std::vector<SkRect> r;
  const song::Clip& k = fS->fSong->tracks[(size_t)track].clips[(size_t)clip];
  if (!k.midi || k.notes.empty()) return r;
  const SkRect q = clipRect(track, clip), nb = SkRect::MakeLTRB(q.left() + 2, q.top() + 19, q.right() - 2, q.bottom() - 3);
  if (nb.height() <= 2) return r;
  const NoteRows rows = noteRows(k.lo, k.hi, nb.height(), 5);
  for (const song::Song::ENote& n : fS->fSong->clipNotes(k.id)) {
    const float x = xOf(k.start + n.s - k.off), y = nb.top() + rows.top(n.p);
    r.push_back(SkRect::MakeXYWH(x, y, std::max(2.f, float(n.l * fS->fV.ppb)), rows.noteH));
  }
  return r;
}

void ArrTimeline::lassoEnd() {
  const std::vector<SkPoint> L = std::move(fLasso);
  fLasso.clear();
  invalidate();
  if (L.size() < 3) return;
  song::Song* S = fS->fSong.get();
  SkRect box;
  box.setBounds({L.data(), L.size()});
  song::RangeHold::Pick pick;
  Range r;
  double a = 1e9, b = -1;
  auto row = [&](const std::string& key) { if (r.top.empty()) r.top = key; r.bottom = key; };
  for (int t = 0; t < (int)S->tracks.size(); ++t) {
    const song::Track& T = S->tracks[(size_t)t];
    if (T.hidden) continue;
    bool any = false;
    for (int i = 0; i < (int)T.clips.size(); ++i) {
      const song::Clip& c = T.clips[(size_t)i];
      if (!c.midi || S->held(c.id) || !SkRect::Intersects(clipRect(t, i), box)) continue;
      const std::vector<SkRect> q = noteRects(t, i);
      const std::vector<song::Song::ENote> ns = S->clipNotes(c.id);
      for (int j = 0; j < (int)q.size() && j < (int)ns.size(); ++j) {
        const double s = ns[(size_t)j].s - c.off;
        if (s < -1e-6 || s >= c.len || !inside(L, {q[(size_t)j].centerX(), q[(size_t)j].centerY()})) continue;
        pick.notes[c.id].push_back(j);
        a = std::min(a, c.start + s);
        b = std::max(b, c.start + std::min(c.len, s + ns[(size_t)j].l));
        any = true;
      }
    }
    if (any) row(T.id + "|");
    for (int l = 0; l < (int)T.lanes.size(); ++l) {
      if (!T.lanes[(size_t)l].param) continue;
      const std::string pid = T.lanes[(size_t)l].key.substr(2);
      const auto it = S->pauto.find(pid);
      if (it == S->pauto.end()) continue;
      const float top = fS->laneTop(t, l) - fS->fV.y0;
      if (top > box.bottom() || top + fS->fV.laneH < box.top()) continue;
      for (int j = 0; j < (int)it->second.size(); ++j) {
        const song::Pt& p = it->second[(size_t)j];
        if (!inside(L, {xOf(p.b), LaneHand::yOf(p.v, top, fS->fV.laneH, true)})) continue;
        pick.dots[pid].push_back(j);
        a = std::min(a, p.b);
        b = std::max(b, p.b);
        row(T.id + "|" + T.lanes[(size_t)l].key);
      }
    }
  }
  if (!pick.on()) {
    if (window()) window()->notify("The lasso takes notes and automation dots: draw it around some of them.", 0);
    return;
  }
  // one dot alone has no length: its box is a sixteenth to each side
  if (b - a < 1 / 8.0) { a = std::max(0.0, a - 1 / 8.0); b = std::max(b + 1 / 8.0, a + 1 / 8.0); }
  r.a = a;
  r.b = b;
  // a track's notes and its lanes: the frame's rows go from the first to the last of them
  fS->setRange(r);
  fS->box()->take(std::move(pick));
}

// ================================================================================================ hear and record only the marquee

void ArrangeScreen::restLoop(bool on) {
  if (fLoopRests == on) return;
  fLoopRests = on;
  hRestoreLoop();
}

void ArrangeScreen::playRange() {
  if (!fSong) return;
  double a, b;
  if (playsRange()) { stop(); return; }
  if (!timeRange(a, b) || !rangeSpan(a, b) || rangeNarrow()) { if (window()) window()->notify("Draw a marquee first: this plays only what is in it.", 0); return; }
  if (fSong->liveOn) { if (window()) window()->notify("In Live the parts play. Switch Live off to hear a marquee.", 0); return; }
  if (playing()) stop();
  restLoop(true);
  play(a);
  fPlayEnd = b;
}

bool ArrangeScreen::recordPiece(double& a, double& b) const {
  return fSong && !fSong->liveOn && range.on() && !rangeNarrow() && more.empty() && !fRangeBox->picked().on() && timeRange(a, b);
}

}  // namespace fn::ui
