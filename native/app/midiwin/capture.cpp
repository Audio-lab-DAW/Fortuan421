// Fortuan Native (task NGP, worker midiwin): the capture ring (see capture.h).
#include "midiwin/capture.h"

#include <algorithm>
#include <set>

namespace fn::midiwin {

double clampLength(double sec) { return std::clamp(sec, 30.0, 300.0); }

double CaptureRing::clockPeek(const std::string& track, double now) const {
  auto it = fClk.find(track);
  return it == fClk.end() ? 0 : it->second.at(now, held(track) > 0, holdSec);
}

double CaptureRing::clock(const std::string& track, double now) {
  PlayClock& c = fClk[track];
  c.vt = c.at(now, held(track) > 0, holdSec);
  c.lr = std::isnan(c.lr) ? now : std::max(c.lr, now);
  return c.vt;
}

double CaptureRing::backLimit(const std::string& track, double now, double win) const {
  for (auto& n : fNotes)
    if (n.track == track) return std::max(0.0, clockPeek(track, now) - n.c0 - win * 0.9);
  return 0;
}

std::vector<uint64_t> CaptureRing::betweenClock(const std::string& track, double a, double b) const {
  if (a > b) std::swap(a, b);
  std::vector<uint64_t> r;
  for (auto& n : fNotes) if (n.track == track && n.c0 >= a && n.c0 <= b) r.push_back(n.id);
  return r;
}

void CaptureRing::noteOn(const std::string& track, int p, float v, double t, double beat) {
  auto k = std::make_pair(track, p);
  if (fOpen.count(k)) noteOff(track, p, t, beat);  // a repeated press closes the one before
  double c = clock(track, t);  // advance with what was held before this press
  fClk[track].le = t;
  fOpen[k] = {t, beat, v, c};
}

void CaptureRing::noteOff(const std::string& track, int p, double t, double beat) {
  auto it = fOpen.find({track, p});
  if (it == fOpen.end()) return;
  double c = clock(track, t);
  fClk[track].le = t;
  PlayedNote n;
  n.id = fNext++;
  n.track = track;
  n.p = p;
  n.v = it->second.v;
  n.t0 = it->second.t0;
  n.t1 = std::max(t, n.t0);
  n.b0 = it->second.b0;
  n.b1 = std::isnan(n.b0) ? NAN : beat;
  n.c0 = it->second.c0;
  n.c1 = std::max(c, n.c0);
  fOpen.erase(it);
  fNotes.push_back(n);
  // the last perTrack notes of this track stay (no time limit); the oldest of the track goes
  size_t mine = 0;
  for (auto& q : fNotes) if (q.track == track) ++mine;
  if (mine > perTrack) {
    size_t drop = mine - perTrack;
    fNotes.erase(std::remove_if(fNotes.begin(), fNotes.end(), [&](const PlayedNote& q) { return q.track == track && drop && drop--; }), fNotes.end());
  }
  if (fNotes.size() > maxNotes) fNotes.erase(fNotes.begin(), fNotes.begin() + (fNotes.size() - maxNotes));
}

void CaptureRing::control(const std::string& track, const std::string& label, int cc, double value, double t) {
  // one entry per controller per 40 ms is enough for the picture and the takes (the web's 40 ms flush)
  double c = clock(track, t);
  fClk[track].le = t;
  for (auto it = fMoves.rbegin(); it != fMoves.rend() && t - it->t < 0.04; ++it)
    if (it->track == track && it->cc == cc && it->label == label) { it->value = value; return; }
  fMoves.push_back({track, label, cc, t, value, c});
  if (fMoves.size() > 4000) fMoves.erase(fMoves.begin(), fMoves.begin() + 1000);
}

void CaptureRing::prune(double now) {
  double keep = std::max(clampLength(set.lengthSec), set.lookBackMin * 60);
  double edge = now - keep;
  fMoves.erase(std::remove_if(fMoves.begin(), fMoves.end(), [&](const CtlMove& m) { return m.t < edge; }), fMoves.end());
}

const PlayedNote* CaptureRing::note(uint64_t id) const {
  auto it = std::lower_bound(fNotes.begin(), fNotes.end(), id, [](const PlayedNote& n, uint64_t v) { return n.id < v; });
  return it != fNotes.end() && it->id == id ? &*it : nullptr;
}

int CaptureRing::held(const std::string& track) const {
  int n = 0;
  for (auto& o : fOpen) if (track.empty() || o.first.first == track) ++n;
  return n;
}

std::vector<PlayedNote> CaptureRing::openNotes(double now) const {
  std::vector<PlayedNote> r;
  for (auto& o : fOpen) {
    PlayedNote n;
    n.track = o.first.first;
    n.p = o.first.second;
    n.v = o.second.v;
    n.t0 = o.second.t0;
    n.t1 = std::max(now, n.t0);
    n.c0 = o.second.c0;
    n.c1 = std::max(n.c0, clockPeek(n.track, now));
    r.push_back(n);
  }
  return r;
}

double CaptureRing::lastActivity(const std::string& track) const {
  double t = -1;
  for (auto& n : fNotes) if (track.empty() || n.track == track) t = std::max(t, n.t1);
  for (auto& m : fMoves) if (track.empty() || m.track == track) t = std::max(t, m.t);
  for (auto& o : fOpen) if (track.empty() || o.first.first == track) t = std::max(t, o.second.t0);
  return t;
}

std::vector<uint64_t> CaptureRing::phrase(const std::string& track, double now) const {
  std::vector<const PlayedNote*> N;
  for (auto& n : fNotes) if (!n.used && (track.empty() || n.track == track)) N.push_back(&n);
  std::vector<uint64_t> out;
  if (N.empty()) return out;
  double gap = set.gapSec, mx = set.lookBackMin * 60;
  int i = (int)N.size() - 1;
  double lo = N[i]->t0;
  out.push_back(N[i]->id);
  for (--i; i >= 0; --i) {
    const PlayedNote& n = *N[i];
    if (lo - n.t1 > gap && lo - n.t0 > gap) break;  // a silence: the phrase starts after it
    if (now - n.t0 > mx) break;
    out.push_back(n.id);
    lo = std::min(lo, n.t0);
  }
  std::reverse(out.begin(), out.end());
  return out;
}

std::vector<Take> CaptureRing::takes(const std::string& track) const {
  struct Ev { double a, b; const PlayedNote* n; const CtlMove* m; };
  std::vector<Ev> E;
  for (auto& n : fNotes) if (track.empty() || n.track == track) E.push_back({n.t0, n.t1, &n, nullptr});
  for (auto& m : fMoves) if (track.empty() || m.track == track) E.push_back({m.t, m.t, nullptr, &m});
  std::stable_sort(E.begin(), E.end(), [](const Ev& x, const Ev& y) { return x.a < y.a; });
  std::vector<Take> out;
  for (const Ev& e : E) {
    if (out.empty() || e.a - out.back().b > set.gapSec) out.push_back({e.a, e.b, {}, {}, {}, false});
    Take& T = out.back();
    T.b = std::max(T.b, e.b);
    if (e.n) T.notes.push_back(e.n->id); else T.moves.push_back(*e.m);
  }
  for (Take& T : out) {
    T.used = !T.notes.empty();
    for (uint64_t id : T.notes) if (const PlayedNote* n = note(id)) T.used = T.used && n->used;
    for (auto& m : T.moves) if (std::find(T.keys.begin(), T.keys.end(), m.label) == T.keys.end()) T.keys.push_back(m.label);
    std::sort(T.notes.begin(), T.notes.end(), [&](uint64_t a, uint64_t b) { return note(a)->t0 < note(b)->t0; });
  }
  std::reverse(out.begin(), out.end());
  return out;
}

std::vector<uint64_t> CaptureRing::between(const std::string& track, double a, double b) const {
  if (a > b) std::swap(a, b);
  std::vector<uint64_t> r;
  for (auto& n : fNotes) if ((track.empty() || n.track == track) && n.t0 >= a && n.t0 <= b) r.push_back(n.id);
  return r;
}

CapturedClip CaptureRing::build(const std::vector<uint64_t>& ids, double bpm, const song::SigMap* sigs) const {
  CapturedClip C;
  std::vector<const PlayedNote*> G;
  for (uint64_t id : ids) if (const PlayedNote* n = note(id)) G.push_back(n);
  std::sort(G.begin(), G.end(), [](const PlayedNote* a, const PlayedNote* b) { return a->t0 < b->t0; });
  if (G.empty()) { C.len = 0; return C; }
  bool timed = !set.atPlayhead;
  for (auto* n : G) if (std::isnan(n->b0) || std::isnan(n->b1)) timed = false;
  double bps = std::max(1.0, bpm) / 60, t0 = G[0]->t0, q = set.quant;
  std::vector<CapturedNote> ns;
  for (auto* n : G) {
    CapturedNote c;
    c.p = n->p;
    c.v = n->v;
    if (timed) {
      c.s = n->b0;
      c.l = std::max(1 / 16.0, n->b1 >= n->b0 ? n->b1 - n->b0 : 0.25);
    } else {
      c.s = (n->t0 - t0) * bps;
      c.l = std::max(1 / 16.0, (n->t1 - n->t0) * bps);
    }
    if (q > 0) {
      c.s = std::round(c.s / q) * q;
      c.l = std::max(q, std::round(c.l / q) * q);
    }
    ns.push_back(c);
  }
  double lo = 1e300, hi = -1e300;
  for (auto& n : ns) { lo = std::min(lo, n.s); hi = std::max(hi, n.s + n.l); }
  const song::SigMap flat, &bars = timed && sigs ? *sigs : flat;
  const double a = timed ? bars.barAt(lo) : std::floor(lo), b = std::max(a + bars.at(a).barLen(), bars.barEnd(hi));
  for (auto& n : ns) { n.s = std::max(0.0, n.s - a); C.notes.push_back(n); }
  for (auto* n : G) C.from.push_back(n->id);
  C.len = b - a;
  C.timed = timed;
  C.at = timed ? a : NAN;
  C.track = G.back()->track;
  return C;
}

void CaptureRing::markUsed(const std::vector<uint64_t>& ids) {
  std::set<uint64_t> s(ids.begin(), ids.end());
  for (auto& n : fNotes) if (s.count(n.id)) n.used = true;
}

std::vector<std::string> CaptureRing::tracks() const {
  std::vector<std::pair<double, std::string>> v;
  auto add = [&](const std::string& t, double at) {
    for (auto& x : v) if (x.second == t) { x.first = std::max(x.first, at); return; }
    v.push_back({at, t});
  };
  for (auto& n : fNotes) add(n.track, n.t1);
  for (auto& m : fMoves) add(m.track, m.t);
  for (auto& o : fOpen) add(o.first.first, o.second.t0);
  std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
  std::vector<std::string> r;
  for (auto& x : v) r.push_back(x.second);
  return r;
}

}  // namespace fn::midiwin
