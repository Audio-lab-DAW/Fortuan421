// Fortuan Native (task NTE): Sing to notes, see sing.h.
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES  // M_PI in the instruments' headers on Windows
#endif
#include "pianoroll/sing.h"

#include <algorithm>
#include <cmath>

#include "../../instruments/sing_front.h"

namespace fn::pr {

struct Sing::Ears {
  al::crx::Resampler16 rs;
  al::sng::Tracker tr;
  al::sng::Seg seg;
};
Sing::Sing() : fE(std::make_unique<Ears>()) {}
Sing::~Sing() = default;

namespace {
constexpr double kPi = 3.14159265358979323846, kBack = .75, kFrame = 0.004;
constexpr double kMinLen = 1 / 16.0;
const int kResp[3][3] = {{3, 4, 12}, {5, 6, 15}, {10, 10, 25}};  // 4 ms frames: start a note, change it, silence that ends it
const SingFeat kDrum[3] = {{.04, .02, .98}, {.33, 1.5, .33}, {.55, 2.7, .02}};
void lowpass(double sr, double fc, double q, double* o) {
  const double w = 2 * kPi * fc / sr, c = std::cos(w), al = std::sin(w) / (2 * q), a0 = 1 + al;
  o[0] = (1 - c) / 2 / a0; o[1] = (1 - c) / a0; o[2] = o[0]; o[3] = -2 * c / a0; o[4] = (1 - al) / a0;
}
double median(std::vector<double> v) {
  if (v.empty()) return 0;
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return n & 1 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}
double toGrid(double x, double q) { return q > 0 ? std::round(x / q) * q : x; }
double singVel(double db, bool loud) { return loud ? std::clamp((db + 50) / 40, .3, 1.0) : .85; }
double round5(double v) { return std::round(v * 1e5) / 1e5; }
}  // namespace

const std::vector<const char*>& singChords() {
  static const std::vector<const char*> n = {"Auto (in the key)", "Major", "Minor", "Seventh", "Minor seventh", "Major seventh", "Sus2", "Sus4", "Power", "Diminished"};
  return n;
}
static const std::vector<int>& chordSteps(int i) {
  static const std::vector<std::vector<int>> s = {{}, {0, 4, 7}, {0, 3, 7}, {0, 4, 7, 10}, {0, 3, 7, 10}, {0, 4, 7, 11}, {0, 2, 7}, {0, 5, 7}, {0, 7, 12}, {0, 3, 6}};
  return s[(size_t)std::clamp(i, 0, (int)s.size() - 1)];
}
const char* singDrumName(int k) { return k == 0 ? "kick" : k == 1 ? "snare" : "hat"; }

int singDrum(const SingFeat& f, const SingOpts& o) {
  int best = 0;
  double bd = 1e300;
  for (int k = 0; k < 3; ++k) {
    const SingFeat& r = o.taught[k] ? o.drum[k] : kDrum[k];
    const double a = (f.zc - r.zc) / .3, b = (f.hf - r.hf) / 1.5, c = (f.lf - r.lf) / .9, d = a * a + b * b + c * c;
    if (d < bd) { bd = d; best = k; }
  }
  return best;
}

// The page's sngCore take(): a Viterbi path over silence (state 0) and the notes lo..hi.
std::vector<SungNote> singTake(const std::vector<SingFrame>& F, double gate, double minS, const std::function<int(double)>& snap) {
  const int N = (int)F.size();
  std::vector<SungNote> out;
  std::vector<char> vo((size_t)N);
  std::vector<double> off;
  for (int i = 0; i < N; ++i) {
    vo[i] = F[i].v && F[i].db > gate && F[i].m > 0;
    if (vo[i]) off.push_back(F[i].m - std::round(F[i].m));
  }
  // the singer's own tuning: the offset with the smallest mean distance to the semitones
  double tune = 0;
  if (off.size() > 20) {
    double be = 1e9;
    for (int k = 0; k < 50; ++k) {
      const double q = -0.5 + k * 0.02;
      double s = 0;
      for (size_t i = 0; i < off.size(); i += std::max<size_t>(1, off.size() / 400)) { double x = off[i] - q; x -= std::round(x); s += std::fabs(x); }
      if (s < be) { be = s; tune = q; }
    }
  }
  std::vector<double> S((size_t)N);  // the pitch, a median of five
  int lo = 200, hi = -1;
  for (int i = 0; i < N; ++i) {
    if (!vo[i]) continue;
    std::vector<double> w;
    for (int k = std::max(0, i - 2); k <= std::min(N - 1, i + 2); ++k) if (vo[k]) w.push_back(F[k].m);
    S[i] = median(w) - tune;
    lo = std::min(lo, (int)std::lround(S[i]));
    hi = std::max(hi, (int)std::lround(S[i]));
  }
  if (hi < 0) return out;
  --lo; ++hi;
  const int NS = hi - lo + 2;
  constexpr double SW = 6, SIL = 1.2, OCT = 0.35;
  std::vector<double> D((size_t)NS, SW), D2((size_t)NS);
  std::vector<int16_t> from((size_t)N * (size_t)NS);
  D[0] = 0;
  for (int i = 0; i < N; ++i) {
    int b1 = 0, b2 = -1;  // the best and the second best state so far
    for (int s = 1; s < NS; ++s) if (D[s] < D[b1]) b1 = s;
    for (int s = 0; s < NS; ++s) if (s != b1 && (b2 < 0 || D[s] < D[b2])) b2 = s;
    double mn = 1e300;
    for (int s = 0; s < NS; ++s) {
      const int other = s == b1 ? b2 : b1;
      double c = D[s];
      int b = s;
      if (other >= 0 && D[other] + SW < c) { c = D[other] + SW; b = other; }
      double em;
      if (s == 0) em = vo[i] ? SIL : 0;
      else if (!vo[i]) em = 0.9;
      else {  // an octave slip of the tracker costs a little; a real leap wins after a few frames
        const double nk = lo + s - 1;
        em = std::min(1.5, std::min({std::fabs(S[i] - nk), std::fabs(S[i] - 12 - nk) + OCT, std::fabs(S[i] + 12 - nk) + OCT}));
        em = em * em * 2.5;
      }
      D2[s] = c + em;
      mn = std::min(mn, D2[s]);
      from[(size_t)i * NS + s] = (int16_t)b;
    }
    for (int s = 0; s < NS; ++s) D[s] = D2[s] - mn;
  }
  std::vector<int> st((size_t)N);
  int cs = 0;
  for (int s = 1; s < NS; ++s) if (D[s] < D[cs]) cs = s;
  for (int i = N - 1; i >= 0; --i) { st[i] = cs; cs = from[(size_t)i * NS + cs]; }
  // runs of one note: unvoiced ends off, cut at new attacks (a dip and rise of 10 dB, or 3 silent frames)
  constexpr double DIP = 10;
  for (int i = 0; i < N;) {
    if (!st[i]) { ++i; continue; }
    int a = i;
    const int p = lo + st[i] - 1, state = st[i];
    while (i < N && st[i] == state) ++i;
    int z = i - 1;
    while (a <= z && !vo[a]) ++a;
    while (z >= a && !vo[z]) --z;
    if (z < a) continue;
    std::vector<int> cut = {a};
    for (int k = a + 20; k <= z; ++k) {
      if (k - cut.back() < 20) continue;
      int mi = k;
      for (int y = k - 10; y < k; ++y) if (y > a && F[y].db < F[mi].db) mi = y;
      double before = -200;
      for (int y = std::max(a, mi - 40); y < mi - 2; ++y) before = std::max(before, F[y].db);
      if (mi < k && F[k].db - F[mi].db >= DIP && before - F[mi].db >= DIP && mi - cut.back() >= 20) { cut.push_back(mi); continue; }
      if (!vo[k - 1] && vo[k]) {
        int g = 0;
        for (int y = k - 1; y >= a && !vo[y]; --y) ++g;
        if (g >= 3) cut.push_back(k);
      }
    }
    cut.push_back(z + 1);
    for (size_t c = 0; c + 1 < cut.size(); ++c) {
      const int u = cut[c];
      int v = cut[c + 1] - 1;
      while (v > u && !vo[v]) --v;
      SungNote n;
      n.t0 = F[u].t - F[u].dl * kBack;
      n.t1 = F[v].t;
      if (n.t1 - n.t0 < minS) continue;
      n.p = p;
      n.db = -100;
      std::vector<double> ms;
      for (int k = u; k <= v; ++k) { n.db = std::max(n.db, F[k].db); if (vo[k]) ms.push_back(S[k]); }
      if (snap) n.p = snap(median(ms));
      out.push_back(n);
    }
  }
  return out;
}

void Sing::keyOf(int& r, unsigned& mask) const {
  r = keyRoot;
  mask = o.key == 1 ? keyMask : 0;
  if (o.key == 2) {
    r = o.root;
    for (const Scale& s : scales()) if (o.scale == s.name) mask = s.mask;
  }
  if ((mask & 0xFFF) == 0xFFF) mask = 0;
}

void Sing::settings() {
  int r;
  unsigned mask;
  keyOf(r, mask);
  const int sig[6] = {o.resp, o.gate, o.relMs, r, (int)mask, o.mode};
  if (std::equal(sig, sig + 6, fSig)) return;
  if (fCur) noteOff(fT);
  std::copy(sig, sig + 6, fSig);
  const int* R = kResp[std::clamp(o.resp, 0, 2)];
  al::sng::SegOpts s;
  s.on = R[0]; s.ch = R[1];
  s.rel = std::max(R[2], (int)std::lround(o.relMs / 4.0));
  s.gate = o.gate;
  s.snap = mask != 0;
  s.root = r;
  s.mask = (uint16_t)mask;
  fE->seg.o = s;
  fE->seg.reset();
}

void Sing::start(double rate) {
  stop();
  fRate = rate > 0 ? rate : 48000;
  fE->rs.make(fRate);
  fE->tr.make(o.voice != 2);
  const int q = std::max(1, (int)std::lround(fRate / 12000));
  const double fc = std::min(4000.0, 0.4 * fRate / q);
  lowpass(fRate, fc, 0.5412, fA);
  lowpass(fRate, fc, 1.3066, fB);
  std::fill(fS, fS + 8, 0.0);
  fPx = fSs = fSdf = fSl = 0;
  fZc = fN = 0;
  fT = 0;
  fSig[0] = -1;
  settings();
}

void Sing::stop() {
  if (fCur) noteOff(fLastV > 0 ? fLastV : fT);
  for (auto& [p, t] : fDrumOff) if (onSound) onSound(p, 0, false);
  fDrumOff.clear();
  trace.clear();
  fHist.clear();
  fHit.clear();
  fLastHit = lastDrumT = -1e9;
  lastDrum = -1;
  fMeasuring = false;
  fTeach = -1;
  fBeat = fPrevBeat = NAN;
  db = -100;
  fLastV = 0;
}

void Sing::feed(const float* x, int n, double beat) {
  fE->tr.setLow(o.voice != 2);
  const double dt = 1 / fRate, bps = bpm / 60, late = 17 * dt;  // the resampler's delay
  for (int i = 0; i < n; ++i) {
    const double s = x[i];
    double y = fA[0] * s + fA[1] * fS[0] + fA[2] * fS[1] - fA[3] * fS[2] - fA[4] * fS[3];
    fS[1] = fS[0]; fS[0] = s; fS[3] = fS[2]; fS[2] = y;
    double z = fB[0] * y + fB[1] * fS[4] + fB[2] * fS[5] - fB[3] * fS[6] - fB[4] * fS[7];
    if (std::fabs(z) < 1e-30) z = 0;
    fS[5] = fS[4]; fS[4] = y; fS[7] = fS[6]; fS[6] = z;
    const double df = s - fPx;
    fSs += s * s; fSdf += df * df; fSl += z * z;
    if ((s >= 0) != (fPx >= 0)) ++fZc;
    fPx = s;
    ++fN;
    fT += dt;
    fE->rs.push(x[i], [&](float v) {
      if (!fE->tr.push(v)) return;
      SingFrame f;
      f.t = fT - late;
      f.v = fE->tr.voiced;
      f.m = f.v ? 69 + 12 * std::log2(fE->tr.f0 / 440) : 0;
      f.db = fE->tr.db;
      f.dl = f.v ? fE->tr.win : 0;
      f.beat = beat + ((i + 1) * dt - late) * bps;
      const double en = fSs + 1e-12;
      SingFeat ft{(double)fZc / std::max(1, fN) * fRate / 48000, fSdf / en * (fRate / 48000) * (fRate / 48000), fSl / en};
      fSs = fSdf = fSl = 0;
      fZc = fN = 0;
      fBeat = beat == beat ? beat + (i + 1) * dt * bps : NAN;
      frame(f, ft);
    });
  }
}

void Sing::frame(const SingFrame& f, const SingFeat& ft) {
  db = f.db;
  settings();
  trace.push_back(f);
  if (!(f.v && f.db > o.gate)) trace.back().m = 0;
  while (!trace.empty() && trace.front().t < f.t - 4) trace.pop_front();
  for (size_t i = 0; i < fDrumOff.size();)
    if (fDrumOff[i].second <= fT) { if (onSound) onSound(fDrumOff[i].first, 0, false); fDrumOff.erase(fDrumOff.begin() + (long)i); } else ++i;
  if (fMeasuring) {
    fCal.push_back(f.db);
    if (fCal.size() >= 300) {
      double a = 0;
      for (double v : fCal) a += v;
      o.gate = (int)std::lround(std::clamp(a / (double)fCal.size() + 14, -70.0, -22.0));
      fMeasuring = false;
      if (onMeasured) onMeasured(o.gate);
    }
  }
  // the song looped back while recording: what sounds ends, a new part of the take starts
  if (fTake && fBeat == fBeat) {
    if (fPrevBeat == fPrevBeat && fBeat < fPrevBeat - .5) {
      if (fCur) {
        for (const Held& h : fHeld) if (h.idx >= 0) notes[(size_t)h.idx].l = std::max(kMinLen, local(fPrevBeat) - notes[(size_t)h.idx].s);
        for (Held& h : fHeld) h.idx = -1;
        noteOff(f.t);
        fE->seg.reset();
      }
      fParts.emplace_back();
      fWrap = true;
    }
    fPrevBeat = fBeat;
    if (o.mode != 2 && fParts.back().size() < 150000) fParts.back().push_back(f);
  }
  if (o.mode == 2) { drumFrame(f, ft); return; }
  if (f.v && f.db > o.gate) fLastV = f.t;
  fE->seg.frame(f.m, f.v, f.db);
  // where an event belongs: a note is found after `on` (or `ch`) steady frames, and a pitch looks back over its window
  const double heard = f.t - f.dl * kBack;
  for (int k = 0; k < fE->seg.evN; ++k) {
    const al::sng::Ev e = fE->seg.ev[k];
    if (e.k == 0) noteOn(e.p, e.db, heard - ((fCur || k > 0 ? fE->seg.o.ch : fE->seg.o.on) - 1) * kFrame);
    else if (e.k == 1) noteOff(f.v ? heard - (fE->seg.o.ch - 1) * kFrame : fLastV);
    else {  // the start slid into the note: the same note at its right pitch
      double t0 = heard;
      for (const Held& h : fHeld) if (h.idx >= 0) t0 = fT - (fBeat - (notes[(size_t)h.idx].s - clipOff + clipStart)) * 60 / bpm;
      noteOff(t0, true);
      noteOn(e.p, f.db, t0);
    }
  }
  if (fCur && canWrite())
    for (const Held& h : fHeld) if (h.idx >= 0) notes[(size_t)h.idx].l = std::max(kMinLen, local(beatAt(f.v ? f.t : fLastV)) - notes[(size_t)h.idx].s);
}

std::vector<int> Sing::pitches(int p) const {
  std::vector<int> r = {p};
  if (o.mode == 1) {
    if (o.chord > 0) {
      r.clear();
      for (int i : chordSteps(o.chord)) r.push_back(p + i);
    } else {  // the triad of the key on this note; without a key a major one
      int root;
      unsigned mask;
      keyOf(root, mask);
      if (!mask) { root = p % 12; mask = 0xAB5; }
      r = chordOf(p, root, mask, 3);
    }
    if (o.bass && !r.empty()) r.insert(r.begin(), r[0] - 12);
  }
  for (int& x : r) x = std::clamp(x + 12 * o.oct, 0, 127);
  return r;
}

int Sing::write(int p, double v, double t) {
  if (!canWrite()) return -1;
  const double s = toGrid(local(beatAt(t)), o.quant);
  if (s < clipOff - 1e-6 || s >= clipOff + clipLen) return -1;
  Note n;
  n.s = round5(s); n.l = kMinLen; n.p = p; n.v = std::round(v * 1000) / 1000;
  notes.push_back(n);
  return (int)notes.size() - 1;
}

void Sing::noteOn(int p, double level, double t0) {
  if (fCur) noteOff(t0);
  const double v = singVel(level, o.vel);
  fCur = true;
  fRoot = p;
  for (int q : pitches(p)) {
    if (onSound) onSound(q, (float)v, true);
    fHeld.push_back({q, write(q, v, t0)});
  }
}

void Sing::noteOff(double t, bool drop) {
  std::vector<int> gone;
  for (const Held& h : fHeld) {
    if (onSound) onSound(h.p, 0, false);
    if (h.idx < 0 || h.idx >= (int)notes.size()) continue;
    Note& n = notes[(size_t)h.idx];
    double l = fBeat == fBeat ? local(beatAt(t)) - n.s : n.l;
    if (drop || l < o.minMs / 1000.0 * bpm / 60) { gone.push_back(h.idx); continue; }
    l = std::max(kMinLen, toGrid(l, o.quant));
    n.l = round5(std::min(l, clipOff + clipLen - n.s));
  }
  std::sort(gone.rbegin(), gone.rend());
  for (int i : gone) notes.erase(notes.begin() + i);
  fHeld.clear();
  fCur = false;
}

void Sing::drumFrame(const SingFrame& f, const SingFeat& ft) {
  fHist.push_back(f.db);
  if (fHist.size() > 6) fHist.erase(fHist.begin());
  if (fHit.empty()) {
    if (!(f.db > o.gate && fHist.size() >= 4 && f.db - fHist[fHist.size() - 4] >= 9 && f.t - fLastHit > .09)) return;
    fLastHit = fHitT = f.t - f.dl;
    fHitDb = f.db;
    fHit.push_back(ft);
    return;
  }
  fHit.push_back(ft);
  fHitDb = std::max(fHitDb, f.db);
  if (fHit.size() < 3) return;
  auto mean = [](const std::vector<SingFeat>& v) {
    SingFeat a;
    for (const SingFeat& x : v) { a.zc += x.zc; a.hf += x.hf; a.lf += x.lf; }
    const double n = (double)v.size();
    return SingFeat{a.zc / n, a.hf / n, a.lf / n};
  };
  const SingFeat h = mean(fHit);
  fHit.clear();
  if (fTeach >= 0) {
    fTaught.push_back(h);
    if (fTaught.size() >= 4) {
      const int k = fTeach;
      o.drum[k] = mean(fTaught);
      o.taught[k] = true;
      teach(-1);
      if (onTaught) onTaught(k);
    }
    return;
  }
  const int k = singDrum(h, o), p = pads[k];
  const double v = std::clamp((fHitDb + 45) / 35, .35, 1.0);
  lastDrum = k;
  lastDrumT = f.t;
  if (onSound) onSound(p, (float)v, true);
  fDrumOff.push_back({p, fT + 0.09});
  if (const int i = write(p, v, fHitT); i >= 0) notes[(size_t)i].l = std::min(0.25, clipOff + clipLen - notes[(size_t)i].s);
}

void Sing::beginTake() {
  if (fCur) noteOff(fT);
  fE->seg.reset();
  notes.clear();
  fParts.assign(1, {});
  fPrevBeat = NAN;
  fWrap = false;
  fTake = true;
}

std::vector<Note> Sing::endTake() {
  if (!fTake) return {};
  if (fCur) noteOff(fLastV > 0 ? fLastV : fT);
  fE->seg.reset();
  fTake = false;
  std::vector<Note> out;
  int root;
  unsigned mask;
  keyOf(root, mask);
  al::sng::Seg key;
  key.o.root = root;
  key.o.mask = (uint16_t)mask;
  std::function<int(double)> snap;
  if (mask) snap = [&](double m) { return key.snapNote(m, 0); };
  for (const auto& P : fParts) {
    if (P.size() < 10) continue;
    auto beatOf = [&](double t) {
      auto j = std::lower_bound(P.begin(), P.end(), t, [](const SingFrame& a, double x) { return a.t < x; });
      if (j == P.end()) --j;
      if (j != P.begin() && std::fabs((j - 1)->t - t) < std::fabs(j->t - t)) --j;
      return j->beat + (t - j->t) * bpm / 60;
    };
    for (const SungNote& g : singTake(P, o.gate, std::max(.03, o.minMs / 1000.0), snap)) {
      const double s = toGrid(local(beatOf(g.t0)), o.quant), e = local(beatOf(g.t1));
      if (s < clipOff - 1e-6 || s >= clipOff + clipLen) continue;
      Note n;
      n.s = round5(s);
      n.l = round5(std::min(std::max(kMinLen, toGrid(e - s, o.quant)), clipOff + clipLen - s));
      n.v = std::round(singVel(g.db, o.vel) * 1000) / 1000;
      for (int p : pitches(g.p)) { n.p = p; out.push_back(n); }
    }
  }
  fParts.clear();
  if (out.empty()) out = notes;  // nothing found, but something was written live (or drums): that stays
  notes.clear();
  return out;
}

}  // namespace fn::pr
