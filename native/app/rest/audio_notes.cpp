#include "rest/audio_notes.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace fn::rest {

double gridBeats(const std::string& q) {
  static const std::map<std::string, double> G = {{"1/4", 1}, {"1/8", .5}, {"1/16", .25}, {"1/32", .125}, {"1/8T", 1 / 3.0}, {"1/16T", 1 / 6.0}};
  auto it = G.find(q);
  return it == G.end() ? 0 : it->second;
}

Heard hear(const std::vector<std::vector<float>>& ch, double sr, double spb, double lenBeats) {
  Heard h;
  h.spb = spb;
  h.len = lenBeats;
  if (ch.empty() || ch[0].empty()) return h;
  const int dec = std::max(1, (int)std::lround(sr / 22050));
  h.sr = sr / dec;
  h.x.resize(ch[0].size() / dec);
  for (size_t i = 0; i < h.x.size(); ++i) {
    float v = 0;
    for (int d = 0; d < dec; ++d) for (auto& c : ch) v += c[i * dec + d];
    h.x[i] = v / (float)(dec * ch.size());
  }
  if (h.x.size() >= 2048) h.a = al::aj::a2m(h.x.data(), h.x.size(), h.sr);
  return h;
}

namespace {
struct Raw { int p; double s, e, lv; bool r; };

// a pitch is seen when the analysis window half covers it, a little before it starts: move to the sound's own rise
double onsetNear(const Heard& h, double t, double w2) {
  if (t <= .001) return 0;
  const auto& E = h.a.env;
  const double tt = t + .6 * w2, eh = h.a.EH / h.sr;
  const int c = (int)std::lround(tt / eh), w = (int)std::lround(.07 / eh);
  int bk = -1;
  double bd = 2.5;
  for (int k = std::max(2, c - w); k <= std::min((int)E.size() - 3, c + w); ++k) {
    const double d = (E[k + 2] + 1e-3) / (E[k - 2] + 1e-3);
    if (d > bd) { bd = d; bk = k; }
  }
  return bk >= 0 ? (bk + 1.5) * eh : tt;
}

void melody(const Heard& h, const A2mSettings& P, std::vector<Raw>& out, std::vector<float>* curve) {
  const auto& A = h.a;
  const double fs = A.H / h.sr;
  std::vector<float> m(A.F, NAN), sm(A.F, NAN);
  for (int f = 0; f < A.F; ++f)
    if (A.rms[f] > P.thr && A.ap[f] < P.conf / 100 && A.f0[f] > 0) {
      const double v = 69 + 12 * std::log2(A.f0[f] / 440);
      if (v >= P.lo - .5 && v <= P.hi + .5) m[f] = (float)v;
    }
  const int r = (int)P.smooth;
  for (int f = 0; f < A.F; ++f) {
    if (std::isnan(m[f])) continue;
    std::vector<float> w;
    for (int k = std::max(0, f - r); k <= std::min(A.F - 1, f + r); ++k) if (!std::isnan(m[k])) w.push_back(m[k]);
    std::sort(w.begin(), w.end());
    sm[f] = w[w.size() / 2];
  }
  if (P.oct) for (int f = 1; f < A.F - 1; ++f) {
    if (std::isnan(sm[f])) continue;
    float ref = NAN;
    for (int k = 1; k < 12 && k <= f && std::isnan(ref); ++k) ref = sm[f - k];
    if (std::isnan(ref)) continue;
    const float d = sm[f] - ref;
    if (std::fabs(std::fabs(d) - 12) < .6f) sm[f] -= d > 0 ? 12 : -12;
  }
  bool on = false;
  int p0 = 0, f0 = 0;
  double lv = -90;
  bool re = false;
  for (int f = 0; f <= A.F; ++f) {
    const bool has = f < A.F && !std::isnan(sm[f]);
    const int p = has ? (int)std::lround(sm[f]) : 0;
    const bool onset = f > 0 && f < A.F && A.flux[f] > P.onset / 100 && A.flux[f] > A.flux[f - 1];
    if (on && (!has || p != p0 || (onset && f - f0 > 3))) { out.push_back({p0, f0 * fs, f * fs, lv, re}); on = false; }
    if (has && !on) { on = true; p0 = p; f0 = f; lv = -90; re = onset; }
    if (on) lv = std::max(lv, (double)A.rms[f]);
  }
  if (curve) *curve = sm;
}

void chordNotes(const Heard& h, const A2mSettings& P, std::vector<Raw>& out) {
  const auto& A = h.a;
  const double fs = A.H / h.sr;
  struct On { int f0 = -1; double lv = 0; bool r = false; };
  std::vector<On> act(A.NB);
  std::vector<float> s(A.NB);
  float top = 1;
  for (int f = 0; f <= A.F; ++f) {
    std::set<int> sel;
    if (f < A.F && A.rms[f] > P.thr) {
      std::copy_n(A.sal.begin() + (size_t)f * A.NB, A.NB, s.begin());
      const float mx = top = *std::max_element(s.begin(), s.end());
      for (int it = 0; it < (int)P.poly; ++it) {
        int bi = -1;
        float bv = 0;
        for (int q = 0; q < A.NB; ++q) if (36 + q >= P.lo && 36 + q <= P.hi && s[q] > bv) { bv = s[q]; bi = q; }
        if (bi < 0 || bv < mx * P.peak / 100) break;
        sel.insert(bi);
        for (int o : {12, 19, 24, 28, 31}) {  // its overtones above, and the lower notes it would be an overtone of
          if (bi + o < A.NB) s[bi + o] *= (float)(1 - P.harm / 100);
          if (bi - o >= 0) s[bi - o] *= .4f;
        }
        s[bi] = 0;
        if (bi > 0) s[bi - 1] *= .3f;
        if (bi + 1 < A.NB) s[bi + 1] *= .3f;
      }
    }
    for (int q = 0; q < A.NB; ++q) {
      On& a = act[q];
      if (!sel.count(q)) {
        if (a.f0 >= 0) out.push_back({36 + q, a.f0 * fs, f * fs, a.lv, a.r});
        a.f0 = -1;
      } else if (a.f0 < 0) a = {f, A.rms[f], false};
      else if (f - a.f0 > 14) {  // struck again: its strength jumps while it sounds
        float mn = 1e9f;
        for (int k = 1; k <= 6 && f >= k; ++k) mn = std::min(mn, A.sal[(size_t)(f - k) * A.NB + q]);
        const float cur = A.sal[(size_t)f * A.NB + q];
        if (cur > 1.4f * mn && cur > .15f * top) { out.push_back({36 + q, a.f0 * fs, f * fs, a.lv, a.r}); a = {f, A.rms[f], true}; }
      }
    }
  }
}

// hits: sharp rises of the fine level curve, named by where the energy sits (low = kick, high = hi-hat, between = snare)
void drumNotes(const Heard& h, const A2mSettings& P, double rmsMax, std::vector<Raw>& out) {
  const auto& A = h.a;
  const auto& E = A.env;
  const int N = (int)E.size();
  const double eh = A.EH / h.sr, fr = A.H / h.sr, thr = 1.65 - 1.2 * (P.onset / 100), gate = std::pow(10, P.thr / 20) * .7;
  std::vector<double> L(N + 3, std::log(1e-4));
  double em = 1e-9;
  for (int k = 0; k < N; ++k) { L[k + 3] = std::log(E[k] + 1e-4); em = std::max(em, (double)E[k]); }
  int last = -99;
  for (int k = 0; k < N - 8; ++k) {
    const double d = L[k + 5] - L[k];
    if (d < thr || k - last < 10 || E[k + 5] < gate) continue;
    bool ok = true;
    for (int m = -3; m <= 3 && ok; ++m) if (m && k + m >= 0 && L[k + m + 5] - L[k + m] > d) ok = false;
    if (!ok) continue;
    last = k;
    double pk = 1e-9, b[3] = {0, 0, 0};
    for (int m = 3; m < 12 && k + m < N; ++m) pk = std::max(pk, (double)E[k + m]);
    const int fi = std::min(A.F - 1, (int)std::lround((k * eh + .03) / fr));
    for (int g = fi; g < std::min(A.F, fi + 3); ++g) for (int j = 0; j < 3; ++j) b[j] += A.band[(size_t)g * 3 + j];
    const double all = b[0] + b[1] + b[2] + 1e-12, lo = b[0] / all, hi = b[2] / all, s = (k + 1.5) * eh;
    const double lv = 20 * std::log10(pk) - 20 * std::log10(em) + rmsMax;
    out.push_back({lo > .4 ? 36 : hi > .55 ? 42 : 38, s, s + .12, lv, false});
    if (lo > .25 && lo <= .4 && hi > .3) out.push_back({42, s, s + .12, lv, false});
  }
}
}  // namespace

std::vector<HeardNote> audioNotes(const Heard& h, const A2mSettings& P, std::vector<float>* curve) {
  std::vector<HeardNote> res;
  if (h.a.F < 1) return res;
  if (curve) curve->clear();
  const double rmsMax = *std::max_element(h.a.rms.begin(), h.a.rms.end()), w2 = h.a.W / h.sr;
  const bool drums = P.mode == "drums";
  std::vector<Raw> N, M;
  if (P.mode == "melody") melody(h, P, N, curve);
  else if (drums) drumNotes(h, P, rmsMax, N);
  else chordNotes(h, P, N);
  std::sort(N.begin(), N.end(), [](const Raw& a, const Raw& b) { return a.p != b.p ? a.p < b.p : a.s < b.s; });
  for (const Raw& n : N) {
    if (!M.empty() && M.back().p == n.p && n.s - M.back().e < P.merge / 1000 && !n.r && !drums) {
      M.back().e = std::max(M.back().e, n.e);
      M.back().lv = std::max(M.back().lv, n.lv);
    } else M.push_back(n);
  }
  static const std::map<std::string, std::set<int>> SC = {{"major", {0, 2, 4, 5, 7, 9, 11}}, {"minor", {0, 2, 3, 5, 7, 8, 10}}, {"dorian", {0, 2, 3, 5, 7, 9, 10}},
    {"phrygian", {0, 1, 3, 5, 7, 8, 10}}, {"harmonic", {0, 2, 3, 5, 7, 8, 11}}, {"penta", {0, 3, 5, 7, 10}}};
  const double G = gridBeats(P.q);
  for (const Raw& n : M) {
    if (!drums && n.e - n.s < P.minL / 1000) continue;
    double s = (drums ? n.s : onsetNear(h, n.s, w2)) / h.spb, e = (drums ? n.e : n.e + .3 * w2) / h.spb;
    if (G > 0) {
      s += (std::round(s / G) * G - s) * P.qs / 100;
      if (P.qe && !drums) e += (std::max(s + G, std::round(e / G) * G) - e) * P.qs / 100;
    }
    int p = n.p + (drums ? 0 : (int)P.tr);
    if (P.keySnap && !drums) {
      auto sc = SC.find(P.scale);
      for (int d : {0, -1, 1, -2, 2}) if (sc != SC.end() && sc->second.count(((p + d - P.key) % 12 + 12) % 12)) { p += d; break; }
    }
    HeardNote o;
    o.v = P.dyn ? std::clamp(.35 + .65 * std::pow(10, (n.lv - rmsMax) / 40), .15, 1.0) : P.velf / 127;
    o.v = std::round(o.v * 100) / 100;
    o.s = std::max(0.0, s);
    o.l = std::max(.05, drums ? .25 : e - s);
    o.p = std::clamp(p, 0, 127);
    if (o.s < h.len) res.push_back(o);
  }
  std::sort(res.begin(), res.end(), [](auto& a, auto& b) { return a.s != b.s ? a.s < b.s : a.p < b.p; });
  if (P.legato && P.mode == "melody") for (size_t i = 0; i + 1 < res.size(); ++i) res[i].l = std::max(res[i].l, res[i + 1].s - res[i].s);
  return res;
}

// ---------------------------------------------------------------- chords
namespace {
using Chroma = std::vector<double>;

// the best path through scores[time][state], a change costs `pen`
std::vector<int> viterbi(const std::vector<std::vector<double>>& sc, double pen) {
  std::vector<int> path;
  if (sc.empty()) return path;
  std::vector<double> prev = sc[0], cur(prev.size());
  std::vector<std::vector<int>> back;
  for (size_t t = 1; t < sc.size(); ++t) {
    const int bi = (int)(std::max_element(prev.begin(), prev.end()) - prev.begin());
    back.emplace_back(prev.size());
    for (size_t j = 0; j < prev.size(); ++j) {
      const bool stay = prev[j] >= prev[bi] - pen;
      cur[j] = (stay ? prev[j] : prev[bi] - pen) + sc[t][j];
      back.back()[j] = stay ? (int)j : bi;
    }
    prev = cur;
  }
  int j = (int)(std::max_element(prev.begin(), prev.end()) - prev.begin());
  path.push_back(j);
  for (size_t t = back.size(); t-- > 0;) path.push_back(j = back[t][j]);
  std::reverse(path.begin(), path.end());
  return path;
}
double corr(const Chroma& h, const double* P, int r) {
  double mp = 0, mc = 0, a = 0, b = 0, d = 0;
  for (int i = 0; i < 12; ++i) { mp += P[i] / 12; mc += h[(i + r) % 12] / 12; }
  for (int i = 0; i < 12; ++i) { const double u = P[i] - mp, v = h[(i + r) % 12] - mc; a += u * v; b += u * u; d += v * v; }
  return b > 0 && d > 0 ? a / std::sqrt(b * d) : 0;
}
}  // namespace

std::vector<HeardChord> audioChords(const Heard& h, double start) {
  std::vector<HeardChord> out;
  const auto& A = h.a;
  if (A.F < 1) return out;
  const double end = start + h.len, b0 = std::floor(start / 4) * 4;
  const int nb = std::max(1, (int)std::ceil((end - b0) / 4 - 1e-9));
  std::vector<Chroma> bar(nb, Chroma(12, 0.0));
  std::vector<double> energy(nb, 0);
  const double mx = *std::max_element(A.rms.begin(), A.rms.end());
  for (int f = 0; f < A.F; ++f) {
    const double sb = start + f * A.H / h.sr / h.spb;
    if (sb >= end) break;
    if (A.rms[f] <= mx - 30) continue;
    const int k = std::min(nb - 1, (int)((sb - b0) / 4));
    const double w = (sb - std::floor(sb)) < .25 ? 1.5 : 1, r = std::pow(10, (A.rms[f] - mx) / 20);
    energy[k] += r;
    const float* s = &A.sal[(size_t)f * A.NB];
    const float sm = *std::max_element(s, s + A.NB);
    if (sm > 0) for (int q = 0; q < A.NB; ++q) if (s[q] / sm > .35) bar[k][(36 + q) % 12] += (s[q] / sm - .35) * w * r;
    if (A.f0[f] > 40 && A.ap[f] < .35) bar[k][(((int)std::lround(69 + 12 * std::log2(A.f0[f] / 440))) % 12 + 12) % 12] += 1.5 * r * w;
  }
  static const double Maj[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
  static const double Min[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
  std::vector<std::vector<double>> ks, cs;
  for (int i = 0; i < nb; ++i) {  // the key around each bar
    Chroma c(12, 0.0);
    for (int k = std::max(0, i - 2); k <= std::min(nb - 1, i + 2); ++k) for (int j = 0; j < 12; ++j) c[j] += bar[k][j] * (k == i ? 1.5 : 1);
    ks.emplace_back();
    for (int r = 0; r < 12; ++r) { ks.back().push_back(corr(c, Maj, r)); ks.back().push_back(corr(c, Min, r)); }
  }
  const std::vector<int> keys = viterbi(ks, .35);
  for (int i = 0; i < nb; ++i) {  // each bar against the 24 triads; the key's own chords win a tie
    const bool minor = keys[i] & 1;
    const int root = keys[i] >> 1, kt = minor ? root : (root + 9) % 12;
    std::set<int> dia;
    for (int x : {0, 2, 3, 5, 7, 8, 10}) dia.insert((x + kt) % 12);
    cs.emplace_back();
    for (int j = 0; j < 24; ++j) {
      const int r = j >> 1, iv[3] = {0, j & 1 ? 3 : 4, 7};
      const double w[3] = {1.3, 1.1, 1};
      double dot = 0, nn = 0, hh = 0;
      bool in = true;
      for (int k = 0; k < 3; ++k) { dot += bar[i][(r + iv[k]) % 12] * w[k]; nn += w[k] * w[k]; in = in && dia.count((r + iv[k]) % 12); }
      for (double v : bar[i]) hh += v * v;
      cs.back().push_back((energy[i] > 0 && hh > 0 ? dot / std::sqrt(nn * hh) : 0) + (in ? .12 : 0) + (r == kt && (j & 1) == (int)minor ? .04 : 0));
    }
  }
  const std::vector<int> ch = viterbi(cs, .1);
  for (int i = 0; i < nb; ++i) {
    if (energy[i] <= 0) continue;
    HeardChord c;
    c.b = std::max(start, b0 + i * 4);
    c.l = std::min(end, b0 + i * 4 + 4) - c.b;
    c.r = ch[i] >> 1;
    c.q = ch[i] & 1 ? "min" : "maj";
    if (c.l <= 1e-6) continue;
    if (!out.empty() && out.back().r == c.r && out.back().q == c.q && std::fabs(out.back().b + out.back().l - c.b) < 1e-6) out.back().l += c.l;
    else out.push_back(c);
  }
  return out;
}

// ---------------------------------------------------------------- tempo
namespace {
std::vector<float> rises(const std::vector<float>& x, double sr, size_t max) {  // how much louder each 10 ms gets
  const size_t hop = (size_t)std::lround(sr / 100);
  std::vector<float> e(hop ? std::min(x.size() / hop, max) : 0);
  double prev = 0;
  for (size_t i = 0; i < e.size(); ++i) {
    double s = 0;
    for (size_t j = 0; j < hop; j += 2) s += std::fabs(x[i * hop + j]);
    e[i] = (float)std::max(0.0, s - prev);
    prev = s;
  }
  return e;
}
}  // namespace

double guessBpm(const std::vector<float>& x, double sr) {
  const std::vector<float> env = rises(x, sr, 6000);
  const int n = (int)env.size();
  double best = 0, bl = 0;
  for (double bpm = 70; bpm <= 190; bpm += .5) {
    double s = 0;
    for (int m = 1; m <= 4; ++m) {
      const double L = 6000 / bpm * m, fr = L - std::floor(L);
      const int i0 = (int)L;
      for (int i = 0; i + i0 + 1 < n; ++i) s += env[i] * (env[i + i0] * (1 - fr) + env[i + i0 + 1] * fr);
    }
    if (s > best) { best = s; bl = bpm; }
  }
  if (best <= 0) return 0;
  while (bl < 95) bl *= 2;
  while (bl > 190) bl /= 2;
  return std::round(bl * 2) / 2;
}

double beatPhase(const std::vector<float>& x, double sr, double bpm) {
  const std::vector<float> env = rises(x, sr, x.size());
  const double P = 60 / bpm, fps = sr / std::lround(sr / 100);
  double bs = -1, bp = 0;
  for (int k = 0; k < (int)std::lround(P * fps); ++k) {
    double sc = 0;
    for (double t = k / fps; t * fps < (double)env.size(); t += P) { const size_t i = (size_t)std::lround(t * fps); if (i < env.size()) sc += env[i]; }
    if (sc > bs) { bs = sc; bp = k / fps; }
  }
  return bp;
}

}  // namespace fn::rest
