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

double CaptureRing::pause(double spacing) const {
  if (!set.autoPhrases) return set.gapSec;
  return std::clamp(std::max(4 * (spacing > 0 ? spacing : 0.5), 1.25 * barSec), 1.5, 8.0);
}

std::vector<Phrase> CaptureRing::phrases(const std::string& track) const {
  std::vector<const PlayedNote*> N;
  for (auto& n : fNotes) if (track.empty() || n.track == track) N.push_back(&n);
  std::stable_sort(N.begin(), N.end(), [](const PlayedNote* a, const PlayedNote* b) { return a->t0 < b->t0; });
  std::vector<Phrase> out;
  std::vector<double> gaps, tmp;  // between the presses of the phrase so far (a chord counts once)
  double end = 0, last = 0, spacing = 0;
  size_t next = 2;                // the usual distance is worked out again when this many are known
  for (const PlayedNote* n : N) {
    bool cut = out.empty();
    if (!cut) cut = n->edge > 0 || (n->edge == 0 && n->t0 - end > pause(spacing));
    if (cut) {
      out.emplace_back();
      out.back().track = n->track;
      out.back().a = n->t0;
      out.back().c0 = n->c0;
      gaps.clear();
      spacing = 0;
      next = 2;
      end = n->t1;
      last = n->t0;
    } else if (n->t0 - last > 0.05) {
      gaps.push_back(n->t0 - last);
      last = n->t0;
      if (gaps.size() >= next) {  // the middle one: a long rest now and then does not change it
        tmp = gaps;
        std::nth_element(tmp.begin(), tmp.begin() + tmp.size() / 2, tmp.end());
        spacing = tmp[tmp.size() / 2];
        next = std::max(next + 1, next * 3 / 2);
      }
    }
    Phrase& P = out.back();
    P.notes.push_back(n->id);
    P.b = std::max(P.b, n->t1);
    P.c0 = std::min(P.c0, n->c0);
    P.c1 = std::max(P.c1, n->c1);
    if (!n->used) ++P.unused;
    end = std::max(end, n->t1);
  }
  return out;
}

PlayedNote* CaptureRing::find(uint64_t id) {
  auto it = std::lower_bound(fNotes.begin(), fNotes.end(), id, [](const PlayedNote& n, uint64_t v) { return n.id < v; });
  return it != fNotes.end() && it->id == id ? &*it : nullptr;
}

bool CaptureRing::cutAt(const std::string& track, double clock) {
  PlayedNote* best = nullptr;
  for (auto& n : fNotes) if (n.track == track && n.c0 >= clock && (!best || n.t0 < best->t0)) best = &n;
  if (!best) return false;
  for (const Phrase& P : phrases(track)) if (P.id() == best->id) return false;  // a phrase starts there already
  best->edge = 1;
  return true;
}

bool CaptureRing::joinBefore(uint64_t first) {
  PlayedNote* n = find(first);
  if (!n || n->edge < 0) return false;
  n->edge = -1;
  return true;
}

void CaptureRing::forgetNotes(const std::vector<uint64_t>& ids) {
  std::set<uint64_t> s(ids.begin(), ids.end());
  fNotes.erase(std::remove_if(fNotes.begin(), fNotes.end(), [&](const PlayedNote& n) { return s.count(n.id) > 0; }), fNotes.end());
}

std::vector<uint64_t> CaptureRing::phrase(const std::string& track, double now) const {
  const std::vector<Phrase> P = phrases(track);
  const double mx = set.lookBackMin * 60;
  for (auto it = P.rbegin(); it != P.rend(); ++it) {
    if (!it->unused) continue;  // placed already: the one before it waits
    std::vector<uint64_t> out;
    for (uint64_t id : it->notes) if (const PlayedNote* n = note(id)) if (!n->used && now - n->t0 <= mx) out.push_back(id);
    return out;
  }
  return {};
}

std::vector<Take> CaptureRing::takes(const std::string& track) const {
  std::vector<Take> out;
  for (const Phrase& P : phrases(track)) {
    Take T;
    T.a = P.a;
    T.b = P.b;
    T.notes = P.notes;
    T.used = P.unused == 0;
    for (auto& m : fMoves) {
      if ((!track.empty() && m.track != track) || m.t < P.a - 1 || m.t > P.b + 1) continue;
      T.moves.push_back(m);
      if (std::find(T.keys.begin(), T.keys.end(), m.label) == T.keys.end()) T.keys.push_back(m.label);
    }
    out.push_back(std::move(T));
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

// the notes of some ids, oldest first (a stable order: notes pressed at the same moment keep the ring's)
static std::vector<const PlayedNote*> inOrder(const CaptureRing& r, const std::vector<uint64_t>& ids) {
  std::vector<const PlayedNote*> G;
  for (uint64_t id : ids) if (const PlayedNote* n = r.note(id)) G.push_back(n);
  std::stable_sort(G.begin(), G.end(), [](const PlayedNote* a, const PlayedNote* b) { return a->t0 < b->t0; });
  return G;
}

bool CaptureRing::playedFree(const std::vector<uint64_t>& ids) const {
  for (uint64_t id : ids) if (const PlayedNote* n = note(id)) if (std::isnan(n->b0)) return true;
  return false;
}

Pulse CaptureRing::pulse(const std::vector<uint64_t>& ids, const PulseRange& r) const {
  std::vector<double> t;
  for (const PlayedNote* n : inOrder(*this, ids)) t.push_back(n->t0);
  return findPulse(t, r);
}

CapturedClip CaptureRing::build(const std::vector<uint64_t>& ids, double bpm, const song::SigMap* sigs, const Pulse* pulse) const {
  CapturedClip C;
  const std::vector<const PlayedNote*> G = inOrder(*this, ids);
  if (G.empty()) { C.len = 0; return C; }
  bool timed = !set.atPlayhead;
  for (auto* n : G) if (std::isnan(n->b0) || std::isnan(n->b1)) timed = false;
  double bps = std::max(1.0, bpm) / 60, t0 = G[0]->t0, q = set.quant;
  const bool beat = !timed && pulse && pulse->found && pulse->at.size() == G.size() && pulse->bpm > 0;
  std::vector<CapturedNote> ns;
  for (size_t i = 0; i < G.size(); ++i) {
    const PlayedNote* n = G[i];
    CapturedNote c;
    c.p = n->p;
    c.v = n->v;
    if (timed) {
      c.s = n->b0;
      c.l = std::max(1 / 16.0, n->b1 >= n->b0 ? n->b1 - n->b0 : 0.25);
    } else if (beat) {
      c.s = pulse->at[i];
      c.l = std::max(1 / 16.0, (n->t1 - n->t0) * pulse->bpm / 60);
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
  C.onBeat = beat;
  if (beat) C.played = pulse->bpm;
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
