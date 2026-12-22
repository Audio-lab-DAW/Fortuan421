// Fortuan Native (task W1-E): the sums behind the mix windows, see mixcalc.h.
#include "rest/mixcalc.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>

namespace fn::rest {

using al::mm::kBandsN;

namespace {
double p10(double db) { return std::pow(10, db / 10); }
double db20(double v) { return v > 1e-7 ? 20 * std::log10(v) : -140; }
double db10(double v) { return v > 1e-14 ? 10 * std::log10(v) : -140; }
std::string dbfs(double v) { char b[32]; std::snprintf(b, sizeof b, "%+.1f dBFS", v); return v <= -140 ? "silent" : b; }
std::string f1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return b; }
bool has(const std::string& s, std::initializer_list<const char*> words) {
  std::string l = s;
  for (auto& c : l) c = (char)std::tolower((unsigned char)c);
  for (auto* w : words) if (l.find(w) != std::string::npos) return true;
  return false;
}
// a device that reacts to how loud its input is
bool feelsLevel(const std::string& n) {
  return has(n, {"comp", "ott", "driv", "dist", "satur", "gate", "limit", "clip", "crush", "duck", "tape", "tube", "glue", "maxim", "exciter", "fold", "amp", "side", "dynam", "ess", "transient", "expand"});
}
}  // namespace

double hzOf(double m) { return 440 * std::pow(2, (m - 69) / 12); }
double midiOf(double hz) { return 69 + 12 * std::log2(hz / 440); }
std::string noteText(double m) {
  static const char* n[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  if (!(m > 0)) return "";
  const int r = (int)std::lround(m), c = (int)std::lround((m - r) * 100);
  char b[32];
  std::snprintf(b, sizeof b, c ? "%s%d %+d c" : "%s%d", n[r % 12], r / 12 - 1, c);
  return b;
}
std::string hzText(double f) {
  char b[32];
  if (f >= 1000) std::snprintf(b, sizeof b, std::fabs(f / 1000 - std::round(f / 1000)) < 0.05 ? "%.0f kHz" : "%.1f kHz", f / 1000);
  else std::snprintf(b, sizeof b, "%.0f Hz", f);
  return b;
}

std::vector<Step> journey(const al::mm::Track& t, const std::string& source, const std::vector<SlotInfo>& devices, const std::string& into) {
  std::vector<Step> out;
  auto level = [](Step& s, const al::mm::Slot& x) { s.rms = db10(x.power); s.peak = db20(x.peak); };
  Step a;
  a.name = source;
  if (!t.slots.empty()) level(a, t.slots[0]);
  out.push_back(a);
  std::vector<bool> used(t.slots.size(), false);
  for (auto& d : devices) {
    Step s;
    s.kind = Step::Off;
    s.id = d.id;
    s.name = d.name;
    if (d.on)
      for (size_t i = 1; i < t.slots.size(); ++i)
        if (!used[i] && t.slots[i].id == d.id && !d.id.empty()) { used[i] = true; s.kind = Step::Device; level(s, t.slots[i]); break; }
    out.push_back(s);
  }
  for (size_t i = 1; i < t.slots.size(); ++i)   // the track's own Gain and Width come after its devices
    if (!used[i] && t.slots[i].id.empty()) { Step s; s.kind = Step::Device; s.name = "Gain and Width"; level(s, t.slots[i]); out.push_back(s); }
  double in = 0, after = 0, pk = 0;
  for (float v : t.pow) in += v;
  for (float v : t.powOut) after += v;
  for (float v : t.out) pk = std::max(pk, (double)v);
  double last = -140;
  for (auto& s : out) if (s.kind != Step::Off) last = s.rms;
  Step f;
  f.kind = Step::Fader;
  f.name = "Fader and pan";
  f.peak = db20(pk);
  f.rms = in > 1e-14 && last > -140 && after > 1e-14 ? last + 10 * std::log10(after / in) : -140;
  out.push_back(f);
  f.kind = Step::Dest;
  f.name = "Into " + into;
  out.push_back(f);
  int up = -1, dn = -1;
  last = -140;
  for (size_t i = 0; i < out.size(); ++i) {
    Step& s = out[i];
    if (s.kind == Step::Off || s.kind == Step::Dest) continue;
    if (i && s.rms > -139 && last > -139) {
      s.delta = s.rms - last;
      if (s.delta >= 3 && (up < 0 || s.delta > out[up].delta)) up = (int)i;
      if (s.delta <= -3 && (dn < 0 || s.delta < out[dn].delta)) dn = (int)i;
    }
    last = s.rms;
  }
  if (up >= 0) out[up].rise = true;
  if (dn >= 0) out[dn].drop = true;
  return out;
}

std::vector<GainNote> gainNotes(const std::string& track, const std::vector<Step>& st) {
  std::vector<GainNote> out;
  int hot = -1, fd = -1;
  auto into = [&](size_t i) { for (size_t j = i + 1; j < st.size(); ++j) if (st[j].kind == Step::Device || st[j].kind == Step::Fader) return (int)j; return (int)st.size() - 1; };
  auto name = [&](int j) { return st[j].kind == Step::Device ? st[j].name : std::string("the fader"); };
  for (size_t i = 0; i < st.size(); ++i) {
    if (st[i].kind == Step::Fader) fd = (int)i;
    if ((st[i].kind == Step::Source || st[i].kind == Step::Device) && st[i].peak > -1 && (hot < 0 || st[i].peak > st[hot].peak)) hot = (int)i;
  }
  if (fd < 0) return out;
  if (hot >= 0) {
    const double by = std::ceil((st[hot].peak + 1.5) * 2) / 2;
    const std::string to = name(into(hot)), from = st[hot].kind == Step::Source ? "its " + st[hot].name : st[hot].name;
    out.push_back({GainNote::Hot, "hot into " + to + ": peaks at " + dbfs(st[hot].peak) + " after " + from,
                   track + " peaks at " + dbfs(st[hot].peak) + " going into " + to + ". Devices that react to level behave differently that hot. Turn the output of " + from + " down by about " + f1(by) + " dB and the fader up by the same.",
                   st[hot].peak});
  }
  int quiet = -1;
  for (size_t i = 0; i < st.size(); ++i) {
    if (st[i].kind != Step::Source && st[i].kind != Step::Device) continue;
    const int j = into(i);
    if (st[j].kind == Step::Device && feelsLevel(st[j].name) && st[i].peak > -139 && st[i].peak < -30 && (quiet < 0 || st[i].peak < st[quiet].peak)) quiet = (int)i;
  }
  if (quiet >= 0) {
    const std::string to = name(into(quiet));
    out.push_back({GainNote::Quiet, "quiet into " + to + ": peaks at " + dbfs(st[quiet].peak),
                   to + " reacts to level and hardly does anything this quiet. Turn up what comes before it, and the fader down by the same.", st[quiet].peak});
  }
  if (st[fd].peak > -139 && st[fd].peak < -40)
    out.push_back({GainNote::Low, "barely heard: peaks at " + dbfs(st[fd].peak) + " after its fader",
                   track + " adds little to the mix here. Raise it, or mute it if it is not needed.", st[fd].peak});
  return out;
}

MonoRow monoRow(const al::mm::Track& t) {
  MonoRow r;
  double M[kBandsN] = {}, S[kBandsN] = {}, mx = 0, sm = 0, sa = 0;
  for (int i = 0; i < t.specs(); ++i)
    for (int b = 0; b < kBandsN; ++b) {
      const size_t c = (size_t)i * kBandsN + b;
      if (t.mid[c] > -139) M[b] += p10(t.mid[c]);
      if (t.side[c] > -139) S[b] += p10(t.side[c]);
    }
  for (int b = 0; b < kBandsN; ++b) mx = std::max(mx, M[b] + S[b]);
  if (mx < 1e-11) return r;
  auto lost = [](double m, double a) { return -10 * std::log10(std::max(m, a * 1e-6) / a); };
  for (int b = 0; b < kBandsN; ++b) {
    const double a = M[b] + S[b];
    if (a <= 0) continue;
    r.loss[b] = (float)lost(M[b], a);
    const double rel = 10 * std::log10(a / mx);
    r.weight[b] = rel >= -12 ? 1.f : rel <= -30 ? 0.f : (float)(.15 + .85 * (rel + 30) / 18);
    if (rel > -30) { sm += M[b]; sa += a; }
  }
  r.total = sa > 0 ? lost(sm, sa) : 0;
  // the worst stretch: neighbouring bands that lose 3.5 dB or more (one better band may sit between)
  double best = 0;
  auto bad = [&](int b) { return r.weight[b] > .15f && r.loss[b] >= 3.5f; };
  for (int i = 0; i < kBandsN; ++i) {
    if (!bad(i)) continue;
    int j = i, gap = 0;
    for (int k = i + 1; k < kBandsN; ++k) { if (bad(k)) { j = k; gap = 0; } else if (++gap > 1) break; }
    double m = 0, a = 0;
    for (int q = i; q <= j; ++q) if (r.weight[q] > .15f) { m += M[q]; a += M[q] + S[q]; }
    if (a - m > best) { best = a - m; r.worst = lost(m, a); r.lo = al::mm::bandHz(i); r.hi = al::mm::bandHz(j + 1); }
    i = j;
  }
  return r;
}

std::vector<Cancel> cancels(const al::mm::Result& r, const std::vector<int>& all) {
  std::vector<std::pair<double, int>> loud;
  for (int k : all) {
    double e = 0;
    for (int16_t v : r.tracks[k].wave) e += (double)v * v;
    if (e > 1e3) loud.push_back({e, k});
  }
  std::sort(loud.begin(), loud.end(), [](auto& a, auto& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
  if (loud.size() > 8) loud.resize(8);
  std::vector<Cancel> out;
  const int n = (int)loud.size(), N = al::mm::kFft, H = N / 2;
  if (n < 2) return out;
  const double sr = r.tracks[loud[0].second].waveRate;
  const al::mm::Plan plan(sr);
  al::dsp::RealFft<float> fft(N);
  std::vector<float> l(N), rr(N);
  constexpr int NB = 27;  // thirds of an octave from 20 Hz
  std::vector<int> bandOf(H, -1);
  auto edge = [](double k) { return 20 * std::pow(2, k / 3); };
  for (int i = 1; i < H; ++i) { const int b = (int)std::floor(3 * std::log2(i * sr / N / 20) + .5); if (b >= 0 && b < NB && i * sr / N < sr * .4) bandOf[i] = b; }
  using C = std::complex<float>;
  std::vector<double> pm(n * NB), ps(n * NB), cm(n * n * NB), cs(n * n * NB);
  std::vector<std::vector<C>> XL(n, std::vector<C>(H + 1)), XR = XL;
  size_t len = 0;
  for (auto& l : loud) len = std::max(len, r.tracks[l.second].wave.size() / 2);
  for (size_t at = 0; at == 0 || at + N <= len; at += N / 2) {
    for (int t = 0; t < n; ++t) {
      const auto& w = r.tracks[loud[t].second].wave;
      for (int i = 0; i < N; ++i) {
        const size_t q = 2 * (at + i);
        const float g = q + 1 < w.size() ? plan.win[i] / 16384.f : 0;
        l[i] = g ? w[q] * g : 0;
        rr[i] = g ? w[q + 1] * g : 0;
      }
      fft.forward(l.data(), XL[t].data());
      fft.forward(rr.data(), XR[t].data());
    }
    for (int k = 1; k < H; ++k) {
      const int b = bandOf[k];
      if (b < 0) continue;
      C L[8], R[8];
      for (int t = 0; t < n; ++t) {
        L[t] = XL[t][k];
        R[t] = XR[t][k];
        pm[t * NB + b] += std::norm((L[t] + R[t]) * .5f);
        ps[t * NB + b] += std::norm(L[t]) + std::norm(R[t]);
      }
      for (int x = 0; x < n; ++x)
        for (int y = x + 1; y < n; ++y) {
          cm[(x * n + y) * NB + b] += std::real((L[x] + R[x]) * .5f * std::conj((L[y] + R[y]) * .5f));
          cs[(x * n + y) * NB + b] += std::real(L[x] * std::conj(L[y])) + std::real(R[x] * std::conj(R[y]));
        }
    }
  }
  for (int x = 0; x < n; ++x)
    for (int y = x + 1; y < n; ++y) {
      const double* c = &cm[(x * n + y) * NB];
      const double* d = &cs[(x * n + y) * NB];
      double mx = 0, best = 0;
      for (int b = 0; b < NB; ++b) mx = std::max(mx, pm[x * NB + b] + pm[y * NB + b]);
      auto bad = [&](int b) {
        const double p = pm[x * NB + b], q = pm[y * NB + b], s = p + q;
        return s > mx * 1e-3 && s > 1e-9 && std::min(p, q) >= std::max(p, q) * .0316 && (s + 2 * c[b]) / s <= .5;  // both there, within 15 dB
      };
      Cancel w;
      for (int i = 0; i < NB; ++i) {
        if (!bad(i)) continue;
        int j = i;
        while (j + 1 < NB && bad(j + 1)) ++j;
        double s = 0, m = 0, st = 0, sm = 0;
        for (int k = i; k <= j; ++k) {
          const double p = pm[x * NB + k] + pm[y * NB + k], q = ps[x * NB + k] + ps[y * NB + k];
          s += p; m += p + 2 * c[k]; st += q; sm += q + 2 * d[k];
        }
        if (s - std::max(0.0, m) > best) {
          best = s - std::max(0.0, m);
          w = {loud[x].second, loud[y].second, edge(i - .5), edge(j + .5), 10 * std::log10(std::max(m, s * 1e-6) / s), 10 * std::log10(std::max(sm, st * 1e-6) / st)};
        }
        i = j;
      }
      if (best > 0) out.push_back(w);
    }
  std::sort(out.begin(), out.end(), [](const Cancel& a, const Cancel& b) { return a.mono < b.mono; });
  return out;
}

double shareBelow(const al::mm::Track& t, double hz) {
  double lo = 0, all = 0;
  for (int b = 0; b < kBandsN; ++b) {
    const double e0 = al::mm::bandHz(b), e1 = al::mm::bandHz(b + 1), f = hz >= e1 ? 1 : hz <= e0 ? 0 : std::log(hz / e0) / std::log(e1 / e0);
    for (int i = 0; i < t.specs(); ++i) {
      const size_t c = (size_t)i * kBandsN + b;
      const double e = (t.mid[c] > -139 ? p10(t.mid[c]) : 0) + (t.side[c] > -139 ? p10(t.side[c]) : 0);
      all += e;
      lo += e * f;
    }
  }
  return all > 0 ? lo / all : 0;
}

KickCurve kickFromKnobs(double tune, double start, double sweep, double bend, double len, double tail, const std::string& label) {
  KickCurve k;
  k.ok = k.exact = true;
  k.label = label;
  const double fE = hzOf(tune), fS = std::max(fE * 1.02, start), cp = 1 + bend / 100 * 5, hold = len * (.04 + .22 * tail / 100), tp = 2.8 - 2.4 * tail / 100;
  for (double t = 0; t <= len + 1e-9; t += .002) {
    const double x = std::min(1.0, t / std::max(1e-4, sweep)), y = std::clamp((t - hold) / std::max(1e-4, len - hold), 0.0, 1.0);
    k.curve.push_back({t * 1000, std::exp(std::log(fE) + (std::log(fS) - std::log(fE)) * std::pow(1 - x, cp)), std::pow(1 - y, tp)});
  }
  k.endHz = k.lo = k.hi = fE;
  k.lifeMs = len * 1000;
  return k;
}

KickCurve kickFromSound(const al::mm::Track& t) {
  KickCurve k;
  k.label = "measured from the sound";
  const double sr = t.lowRate;
  const int B = std::max(1, (int)std::lround(sr * .005)), nb = (int)t.low.size() / B;
  std::vector<double> env(nb);
  double pk = 0;
  for (int j = 0; j < nb; ++j) { double s = 0; for (int i = 0; i < B; ++i) { const double v = t.low[(size_t)j * B + i] / 16384.0; s += v * v; } env[j] = std::sqrt(s / B); pk = std::max(pk, env[j]); }
  if (pk < 1e-3) return k;
  std::vector<int> hits;
  for (int j = 0; j < nb; ++j) {
    const double before = std::max(j > 1 ? env[j - 2] : 0, j > 2 ? env[j - 3] : 0);
    if (env[j] > .2 * pk && env[j] > 2.5 * before && (hits.empty() || (j - hits.back()) * B / sr > .08)) hits.push_back(j);
  }
  if (hits.empty()) return k;
  int h = 0, room = 0;
  for (size_t i = 0; i < hits.size(); ++i) { const int e = i + 1 < hits.size() ? hits[i + 1] : nb; if (e - hits[i] > room) { room = e - hits[i]; h = hits[i]; } k.hits.push_back(hits[i] * B / sr); }
  // the pitch: from one crossing of zero to the next but one
  const size_t i0 = (size_t)std::max(0, h - 1) * B, i1 = std::min(t.low.size(), (size_t)(h + room) * B);
  std::vector<double> z;
  for (size_t i = i0 + 1; i < i1; ++i) {
    const double a = t.low[i - 1], b = t.low[i];
    if ((a < 0) != (b < 0) && a != b) z.push_back((double)(i - 1) + a / (a - b));
  }
  for (size_t i = 2; i < z.size(); ++i) {
    const double f = sr / (z[i] - z[i - 2]), at = (z[i] + z[i - 2]) / 2, a = env[std::min(nb - 1, (int)(at / B))] / pk;
    if (a < .03) break;
    if (f < 25 || f > 260) continue;
    k.curve.push_back({(at - (double)h * B) / sr * 1000, f, a});
  }
  if (k.curve.size() < 4) return k;
  std::vector<double> tail;
  for (size_t i = k.curve.size() / 2; i < k.curve.size(); ++i) tail.push_back(k.curve[i].hz);
  std::sort(tail.begin(), tail.end());
  auto pct = [&](double p) { return tail[(size_t)std::lround(p * (double)(tail.size() - 1))]; };
  k.endHz = pct(.5);
  const double w = std::pow(2, (k.endHz < 40 ? .4 : .1) / 12);
  k.lo = std::min(pct(.1), k.endHz / w);
  k.hi = std::max(pct(.9), k.endHz * w);
  k.lifeMs = k.curve.back().ms + 20;
  k.ok = true;
  return k;
}

Pair kickAgainst(double fK, double fB) {
  Pair p;
  const double d = 12 * std::log2(fB / fK), o = std::round(d / 12);
  p.off = d - 12 * o;
  p.beatHz = o >= 0 ? std::fabs(fB - fK * std::pow(2, o)) : std::fabs(fK - fB * std::pow(2, -o));
  const double a = std::fabs(p.off);
  p.state = a < .3 ? Pair::Tuned : a <= 2.5 ? Pair::Clash : Pair::Apart;
  return p;
}

PeakWhy whyPeak(const al::mm::Result& r, const std::vector<int>& tracks) {
  PeakWhy w;
  const al::mm::Track* M = r.find("@master");
  if (!M || M->wave.size() < 64) return w;
  size_t at = 0;
  for (size_t i = 0; i < M->wave.size(); ++i) if (std::abs((int)M->wave[i]) > std::abs((int)M->wave[at])) at = i;
  const double m = M->wave[at] / 16384.0;
  if (std::fabs(m) < 1e-4) return w;
  w.ok = true;
  w.sec = (double)(at / 2) / M->waveRate;
  w.peak = std::fabs(m);
  w.peakDb = db20(w.peak);
  const long n = (long)M->wave.size() / 2, c = (long)at / 2, half = (long)(M->waveRate * .05), a = std::max(16L, c - half), b = std::min(n - 17, c + half);
  double tp = w.peak;
  for (int ch = 0; ch < 2; ++ch)
    for (long i = a; i < b; ++i)
      for (int f = 1; f < 4; ++f) {   // between the samples, four times as fine
        double v = 0;
        for (int k = -15; k <= 16; ++k) { const double x = k - f / 4.0; v += M->wave[(size_t)(2 * (i + k) + ch)] / 16384.0 * std::sin(M_PI * x) / (M_PI * x) * (.5 + .5 * std::cos(M_PI * x / 17)); }
        tp = std::max(tp, std::fabs(v));
      }
  w.truePeakDb = db20(tp);
  double sum = 0;
  for (int k : tracks) {
    const auto& t = r.tracks[k];
    if (at >= t.wave.size()) continue;
    PeakPart p;
    p.track = k;
    p.share = t.wave[at] / 16384.0 / m;
    int q = 0;
    for (long i = std::max(0L, c - half); i < std::min((long)t.wave.size() / 2, c + half); ++i) q = std::max({q, std::abs((int)t.wave[(size_t)i * 2]), std::abs((int)t.wave[(size_t)i * 2 + 1])});
    p.peakDb = db20(q / 16384.0);
    sum += p.share;
    if (q) w.parts.push_back(p);
  }
  w.rest = 1 - sum;
  std::sort(w.parts.begin(), w.parts.end(), [](const PeakPart& x, const PeakPart& y) { return x.share > y.share; });
  return w;
}

}  // namespace fn::rest
