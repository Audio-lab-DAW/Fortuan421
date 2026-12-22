// Fortuan Native (task W1-E): the Mix check's findings, see mixfind.h.
#include "rest/mixfind.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <map>

#include "rest/analysis.h"
#include "rest/rest.h"

namespace fn::rest {

using al::mm::kBandsN;

namespace {
constexpr double kEnvSec = 0.025;
double p10(double db) { return std::pow(10, db / 10); }
double db20(double v) { return v > 1e-7 ? 20 * std::log10(v) : -140; }
std::string f1(double v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", std::fabs(v) < 0.05 ? 0.0 : v); return b; }
std::string f0(double v) { char b[32]; std::snprintf(b, sizeof b, "%.0f", v); return b; }
double peakOf(const std::vector<float>& v, size_t* at = nullptr) {
  size_t k = 0;
  for (size_t i = 0; i < v.size(); ++i) if (v[i] > v[k]) k = i;
  if (at) *at = k;
  return v.empty() ? 0 : v[k];
}
// a track's fader and pan at a time, in dB: its loudness after against before (automation included)
double faderDb(const al::mm::Track& t, double sec) {
  const size_t a = (size_t)(sec / al::mm::kPowSec), e = std::min({a + 3, t.pow.size(), t.powOut.size()});
  double in = 0, out = 0;
  for (size_t i = a; i < e; ++i) { in += t.pow[i]; out += t.powOut[i]; }
  return in > 1e-12 ? 10 * std::log10(std::max(out, 1e-14) / in) : 0;
}
const char* zoneName(double hz) { return hz < 60 ? "sub" : hz < 120 ? "bass" : hz < 250 ? "upper bass" : "low-mids"; }
std::string lower(std::string n) { for (auto& c : n) c = (char)std::tolower((unsigned char)c); return n; }
}  // namespace

float MixSnap::mapLevel(int k, int col, int b) const {
  if (k < 0 || !mapNt || per[k].silent) return -140;
  const al::mm::Track& t = r.tracks[k];
  const int n = std::max(1, (int)std::lround(mapSec / al::mm::kSpecSec));
  double e = 0;
  for (int i = col * n; i < std::min(t.specs(), (col + 1) * n); ++i) {
    const size_t c = (size_t)i * kBandsN + b;
    if (t.mid[c] > -100 || t.side[c] > -100) e += (p10(t.mid[c]) + p10(t.side[c])) * p10(faderDb(t, i * al::mm::kSpecSec));
  }
  return al::mm::toDb(e / n);
}
std::vector<float> MixSnap::mapLevels(const std::vector<int>& ks) const {
  std::vector<float> out(mapDb.size(), -140.f);
  for (size_t c = 0; c < out.size(); ++c) {
    double e = 0;
    for (int k : ks) if (const float d = mapLevel(k, (int)(c / kBandsN), (int)(c % kBandsN)); d > -139) e += p10(d);
    out[c] = al::mm::toDb(e);
  }
  return out;
}

void prepare(MixSnap& m, const std::vector<std::string>& mapOf) {
  m.per.assign(m.r.tracks.size(), {});
  for (size_t k = 0; k < m.r.tracks.size(); ++k) {
    const al::mm::Track& t = m.r.tracks[k];
    MixSnap::Per& p = m.per[k];
    p.peakDb = db20(peakOf(t.peak));
    p.outPeakDb = db20(peakOf(t.out));
    p.silent = p.outPeakDb < -90;
    if (p.silent) continue;
    p.lufs = al::mm::lufs(t.pow);
    p.outLufs = al::mm::lufs(t.powOut);
    const int nt = t.specs();
    p.low.assign((size_t)nt * kLowBands, 0.f);
    std::vector<double> band(kBandsN, 0);
    double mid = 0, side = 0;
    for (int i = 0; i < nt; ++i) {
      const double g = p10(faderDb(t, i * al::mm::kSpecSec));
      for (int b = 0; b < kBandsN; ++b) {
        const size_t c = (size_t)i * kBandsN + b;
        const double M = p10(t.mid[c]), S = p10(t.side[c]);
        mid += M;
        side += S;
        band[b] += M + S;
        if (b < kLowBands) p.low[(size_t)i * kLowBands + b] = (float)((M + S) * g);
      }
    }
    if (mid + side > 1e-12) p.monoLossDb = std::min(60.0, 10 * std::log10((mid + side) / std::max(mid, 1e-12)));
    // the low end begins where 2 % of the energy lies below
    double tot = 0, acc = 0;
    for (double v : band) tot += v;
    for (int b = 0; b < kBandsN && tot > 0; ++b) if ((acc += band[b]) >= tot * 0.02) { p.lowHz = al::mm::bandHz(b); break; }
    const size_t n = std::max<size_t>(1, (size_t)std::lround(t.lowRate * kEnvSec));
    for (size_t i = 0; i + n <= t.low.size(); i += n) {
      double s = 0;
      for (size_t j = i; j < i + n; ++j) { const double v = t.low[j] / 16384.0; s += v * v; }
      const size_t w = (size_t)((double)i / t.lowRate / al::mm::kPowSec);
      const double g = w < t.pow.size() && w < t.powOut.size() && t.pow[w] > 1e-12f ? std::sqrt((double)t.powOut[w] / t.pow[w]) : 0;
      p.env.push_back((float)(std::sqrt(s / (double)n) * g));
      p.envMax = std::max(p.envMax, p.env.back());
    }
  }
  // ---- the frequency map
  int nt = 0;
  for (auto& t : m.r.tracks) nt = std::max(nt, t.specs());
  const int per = std::max(1, (nt + 199) / 200);  // spectra per column: at most 200 columns
  m.mapNt = (nt + per - 1) / per;
  m.mapSec = per * al::mm::kSpecSec;
  std::vector<double> best((size_t)m.mapNt * kBandsN, 0), sum(best);
  m.mapOwn.assign(best.size(), -1);
  m.mapDb.assign(best.size(), -140.f);
  for (auto& id : mapOf) {
    const int k = m.find(id);
    if (k < 0 || m.per[k].silent) continue;
    m.mapOf.push_back(k);
    const al::mm::Track& t = m.r.tracks[k];
    std::vector<double> e(best.size(), 0);
    for (int i = 0; i < t.specs(); ++i) {
      const double g = p10(faderDb(t, i * al::mm::kSpecSec));
      for (int b = 0; b < kBandsN; ++b) {
        const size_t c = (size_t)i * kBandsN + b;
        if (t.mid[c] > -100 || t.side[c] > -100) e[(size_t)(i / per) * kBandsN + b] += (p10(t.mid[c]) + p10(t.side[c])) * g / per;
      }
    }
    for (size_t c = 0; c < e.size(); ++c) {
      sum[c] += e[c];
      if (e[c] > best[c] && e[c] > 1e-9) { best[c] = e[c]; m.mapOwn[c] = (int16_t)k; }
    }
  }
  for (size_t c = 0; c < sum.size(); ++c) if (sum[c] > 1e-14) m.mapDb[c] = (float)(10 * std::log10(sum[c]));
}

double together(const MixSnap::Per& a, const MixSnap::Per& b, double* worstSec) {
  const size_t n = std::min(a.env.size(), b.env.size());
  const float ta = a.envMax * 0.25f, tb = b.envMax * 0.25f;  // sounding = within 12 dB of its own loudest
  if (a.envMax < 1e-4f || b.envMax < 1e-4f) return 0;
  size_t na = 0, nb = 0, both = 0;
  float worst = 0;
  for (size_t i = 0; i < n; ++i) {
    const bool A = a.env[i] > ta, B = b.env[i] > tb;
    na += A;
    nb += B;
    both += A && B;
    if (A && B && std::min(a.env[i], b.env[i]) > worst) { worst = std::min(a.env[i], b.env[i]); if (worstSec) *worstSec = (double)i * kEnvSec; }
  }
  const size_t least = std::min(na, nb);
  return least ? (double)both / (double)least : 0;
}

double lowPitch(const al::mm::Track& t, double lo, double hi) {
  const size_t win = (size_t)(t.lowRate * 0.4);
  if (t.low.size() < win / 2 || !win) return 0;
  // the loudest 0.4 s
  double s = 0, best = -1;
  size_t at = 0;
  auto sq = [&](size_t i) { const double v = i < t.low.size() ? t.low[i] / 16384.0 : 0; return v * v; };
  for (size_t i = 0; i < t.low.size(); ++i) {
    s += sq(i);
    if (i >= win) s -= sq(i - win);
    if (s > best + 1e-12) { best = s; at = i + 1 > win ? i + 1 - win : 0; }
  }
  if (best < 1e-6) return 0;
  // the strongest partial there, by a fine sweep (0.4 s hold about 2.5 Hz: the peak's middle is found by a parabola)
  auto mag = [&](double hz) {
    std::complex<double> x = 0;
    for (size_t i = 0; i < win; ++i) {
      const double w = 0.5 - 0.5 * std::cos(2 * M_PI * (double)i / (double)win), v = at + i < t.low.size() ? t.low[at + i] / 16384.0 : 0;
      x += v * w * std::polar(1.0, -2 * M_PI * hz * (double)i / t.lowRate);
    }
    return std::abs(x);
  };
  const double st = 0.5;
  double bh = 0, bv = 0;
  for (double hz = lo; hz <= hi; hz += st) { const double v = mag(hz); if (v > bv) { bv = v; bh = hz; } }
  if (bh <= lo || bh >= hi) return bh;
  const double a = mag(bh - st), c = mag(bh + st), d = a - 2 * bv + c;
  return bh + (d != 0 ? 0.5 * (a - c) / d * st : 0);
}

namespace {
int named(const std::vector<TrackInfo>& tr, std::initializer_list<const char*> words, std::initializer_list<const char*> notWords) {
  for (size_t i = 0; i < tr.size(); ++i) {
    if (tr[i].bus) continue;
    const std::string n = lower(tr[i].name);
    bool bad = false, hit = false;
    for (auto* w : notWords) bad = bad || n.find(w) != std::string::npos;
    for (auto* w : words) hit = hit || n.find(w) != std::string::npos;
    if (hit && !bad) return (int)i;
  }
  return -1;
}
}  // namespace
int kickOf(const std::vector<TrackInfo>& tr) { return named(tr, {"kick", "bassdrum", "bass drum"}, {}); }
int bassOf(const std::vector<TrackInfo>& tr) { return named(tr, {"bass", "sub", "808"}, {"drum", "kick"}); }

const char* kindName(const std::string& k) {
  static const std::map<std::string, const char*> n = {{"headroom", "Headroom"}, {"clipped", "Clipped"}, {"hot", "Too hot"}, {"clash", "Clashes"},
      {"mono", "Mono loss"}, {"highpass", "Low cuts"}, {"tune", "Kick and bass"}, {"balance", "Balance"}, {"quiet", "Quiet"}};
  auto it = n.find(k);
  return it == n.end() ? "" : it->second;
}

std::vector<Finding> findAll(const MixSnap& m, const std::vector<TrackInfo>& tracks, const std::vector<Clip0>& clipped) {
  std::vector<Finding> out;
  std::vector<int> at;  // the pass's index of each track
  for (auto& t : tracks) at.push_back(m.find(t.id));
  auto per = [&](size_t i) -> const MixSnap::Per* { return at[i] >= 0 && !m.per[at[i]].silent ? &m.per[at[i]] : nullptr; };
  const int mi = m.find("@master");
  const al::mm::Track* M = mi >= 0 ? &m.r.tracks[mi] : nullptr;

  // ---- the mix's headroom: the loudest moments and who makes them
  if (M && !m.per[mi].silent && m.per[mi].outPeakDb > -1) {
    const double pk = m.per[mi].outPeakDb, need = pk + 1;
    std::vector<std::pair<float, size_t>> mo;
    for (size_t i = 0; i < M->out.size(); ++i) mo.push_back({M->out[i], i});
    std::sort(mo.begin(), mo.end(), [](auto& a, auto& b) { return a.first > b.first || (a.first == b.first && a.second < b.second); });
    std::vector<size_t> top;
    for (auto& x : mo) {
      if (top.size() >= 5 || db20(x.first) < -1) break;
      bool close = false;
      for (size_t t : top) close = close || std::fabs((double)t - (double)x.second) * al::mm::kPeakSec < 2;
      if (!close) top.push_back(x.second);
    }
    std::map<size_t, int> makers;
    const double less = 1 - std::pow(10, -need / 20);  // the share of its peak a track gives away when it is turned down by `need`
    auto peakBy = [&](size_t i, size_t c) {              // a track's peak around that moment
      const auto& o = m.r.tracks[at[i]].out;
      float v = 0;
      for (size_t q = c > 5 ? c - 5 : 0; q < std::min(o.size(), c + 6); ++q) v = std::max(v, o[q]);
      return v;
    };
    for (size_t c : top) {
      double left = M->out[c];
      for (auto& [i, n] : makers) left -= peakBy(i, c) * less;
      if (db20(std::max(left, 1e-9)) <= -1) continue;  // turning down the ones found so far already solves this moment
      size_t who = (size_t)-1;
      float best = 0;
      for (size_t i = 0; i < tracks.size(); ++i) {
        if (tracks[i].bus || !per(i)) continue;
        if (const float v = peakBy(i, c); v > best) { best = v; who = i; }
      }
      if (who != (size_t)-1) makers[who]++;
    }
    Finding f;
    f.kind = "headroom";
    f.title = "The mix peaks at " + f1(pk) + " dBFS";
    f.weight = pk > 0 ? 100 : 70;
    f.beat = m.beatAt(top[0] * al::mm::kPeakSec);
    std::string names, bars;
    std::vector<int> at5;
    for (size_t c : top) at5.push_back(m.sigs.pos(std::max(0.0, m.beatAt((double)c * al::mm::kPeakSec))).bar + 1);
    std::sort(at5.begin(), at5.end());
    at5.erase(std::unique(at5.begin(), at5.end()), at5.end());
    for (int b : at5) bars += (bars.empty() ? (at5.size() > 1 ? "bars " : "bar ") : ", ") + std::to_string(b);
    bool lane = false;
    for (auto& [i, n] : makers) { names += (names.empty() ? "" : ", ") + tracks[i].name; f.tracks.push_back(tracks[i].id); lane = lane || tracks[i].volLane; }
    f.detail = f.tracks.empty() ? "No single track stands out in the loudest moments." : "Its loudest moments (" + bars + ") are made by " + names + ".";
    if (!f.tracks.empty() && !lane) {
      f.fix = Finding::Fit;
      f.amount = need;
      f.fixText = "Turn " + names + " down by " + f1(need) + " dB";
    }
    out.push_back(std::move(f));
  }

  // ---- what went over 0 dBFS while the song played
  for (auto& c : clipped) {
    std::string n = c.track == "@master" ? "The master" : "";
    for (auto& t : tracks) if (t.id == c.track) n = t.name;
    if (n.empty() || !c.hits) continue;
    Finding f;
    f.kind = "clipped";
    f.title = n + " went over 0 dBFS " + (c.hits == 1 ? "once" : f0(c.hits) + " times");
    f.detail = "While the song played, up to +" + f1(db20(c.peak)) + " dB.";
    f.tracks = {c.track == "@master" ? "" : c.track};
    f.weight = c.track == "@master" ? 90 : 45;
    f.beat = c.beat;
    out.push_back(std::move(f));
  }

  for (size_t i = 0; i < tracks.size(); ++i) {
    const TrackInfo& T = tracks[i];
    const MixSnap::Per* p = per(i);
    if (!p) continue;
    const al::mm::Track& t = m.r.tracks[at[i]];
    // ---- too hot after its devices
    if (p->peakDb > -1) {
      Finding f;
      f.kind = "hot";
      f.title = T.name + " peaks at " + f1(p->peakDb) + " dBFS before its fader";
      size_t k = 0;
      peakOf(t.peak, &k);
      f.beat = m.beatAt(k * al::mm::kPeakSec);
      f.tracks = {T.id};
      f.weight = 40 + std::min(20.0, p->peakDb + 1);
      double most = 3;
      std::string dev;
      for (size_t s = 1; s < t.slots.size(); ++s) {
        const double g = db20(t.slots[s].peak) - db20(t.slots[s - 1].peak);
        if (g > most && t.slots[s - 1].peak > 1e-4f) {
          most = g;
          dev = t.slots[s].type;
          for (auto& d : T.devices) if (d.first == t.slots[s].id && !t.slots[s].id.empty()) dev = d.second;
          if (t.slots[s].id.empty()) dev = "its own Gain";
        }
      }
      f.detail = dev.empty() ? "It is already that loud when it enters its devices." : dev + " adds the most: " + f1(most) + " dB.";
      // the Gain goes down and the fader up by the same, so the mix stays as it is (as far as the fader reaches)
      const double want = p->peakDb + 6, room = T.vol > 1e-4 ? 20 * std::log10(1.25 / T.vol) : 0, x = std::min({want, room, 24 + T.trim});
      if (!T.volLane && x >= 1) {
        f.fix = Finding::TrimDown;
        f.amount = x;
        f.fixText = "Gain " + f1(x) + " dB down, fader " + f1(x) + " dB up: the mix stays the same";
      }
      out.push_back(std::move(f));
    }
    // ---- lost in the mix
    if (M && !T.bus && m.per[mi].outLufs > -60 && p->outLufs < m.per[mi].outLufs - 32) {
      Finding f;
      f.kind = "quiet";
      f.title = T.name + " is hard to hear";
      f.detail = f1(p->outLufs) + " LUFS, " + f0(m.per[mi].outLufs - p->outLufs) + " below the mix.";
      f.tracks = {T.id};
      f.weight = 12;
      size_t k = 0;
      peakOf(t.out, &k);
      f.beat = m.beatAt(k * al::mm::kPeakSec);
      out.push_back(std::move(f));
    }
    // ---- mono
    if (p->monoLossDb > 3.2) {
      double mid = 0, side = 0, worst = -1;
      int wt = 0;
      for (int s = 0; s < t.specs(); ++s) {
        double a = 0, b = 0;
        for (int q = 0; q < kBandsN; ++q) { a += p10(t.mid[(size_t)s * kBandsN + q]); b += p10(t.side[(size_t)s * kBandsN + q]); }
        mid += a;
        side += b;
        if (b - a > worst) { worst = b - a; wt = s; }
      }
      Finding f;
      f.kind = "mono";
      f.title = T.name + " loses " + (p->monoLossDb > 20 ? "nearly everything" : f1(p->monoLossDb) + " dB") + " in mono";
      f.tracks = {T.id};
      f.weight = 30 + std::min(20.0, 2 * p->monoLossDb);
      f.beat = m.beatAt(wt * al::mm::kSpecSec);
      if (p->monoLossDb > 10) f.detail = "Its left and right cancel: turn the phase of one side, or look at its widening devices.";
      else {
        const double w = std::floor(T.width * std::sqrt(0.585 * mid / std::max(side, 1e-12)) / 5) * 5;  // 2 dB left
        f.detail = "Phones and clubs often play mono.";
        if (w >= 5 && w < T.width) {
          f.fix = Finding::Width;
          f.amount = w;
          f.fixText = "Width to " + f0(w) + " %: 2 dB lost at most";
        }
      }
      out.push_back(std::move(f));
    }
    // ---- rumble under its low end
    if (!T.bus && p->lowHz >= 110) {
      const double cut = std::min(200.0, std::round(p->lowHz * 0.7 / 5) * 5);
      double under = 0, all = 0;
      for (int s = 0; s < t.specs(); ++s) for (int q = 0; q < kBandsN; ++q) {
        const double e = p10(t.mid[(size_t)s * kBandsN + q]) + p10(t.side[(size_t)s * kBandsN + q]);
        all += e;
        if (al::mm::bandHz(q + 1) <= cut) under += e;
      }
      const double loud = under > 0 ? 10 * std::log10(under / std::max(1, t.specs())) + p->outPeakDb - p->peakDb : -140;
      const double rel = under > 0 && all > 0 ? 10 * std::log10(under / all) : -140;
      if (rel > -42 && loud > -58) {  // quieter than that no cut is worth a device
        Finding f;
        f.kind = "highpass";
        f.title = T.name + " has rumble below " + f0(cut) + " Hz";
        f.detail = "Its sound begins at " + f0(p->lowHz) + " Hz; what lies below only takes room.";
        f.tracks = {T.id};
        f.weight = 18 + std::max(0.0, 10 + (rel + 17) / 3);
        size_t k = 0;
        peakOf(t.out, &k);
        f.beat = m.beatAt(k * al::mm::kPeakSec);
        f.fix = Finding::LowCut;
        f.hz = cut;
        f.fixText = "Pro EQ: low cut at " + f0(cut) + " Hz";
        out.push_back(std::move(f));
      }
    }
  }

  // ---- clashes: two tracks whose low ends lie in the same bands at the same time, about equally loud
  std::vector<std::vector<float>> sum(tracks.size());  // each track's low end per spectrum
  std::vector<float> top;                              // the loudest one's: only what matters in the mix counts
  for (size_t i = 0; i < tracks.size(); ++i) {
    const MixSnap::Per* p = per(i);
    if (!p || tracks[i].bus) continue;
    for (size_t s = 0; s < p->low.size() / kLowBands; ++s) {
      float e = 0;
      for (int b = 0; b < kLowBands; ++b) e += p->low[s * kLowBands + b];
      sum[i].push_back(e);
      if (s >= top.size()) top.push_back(0);
      top[s] = std::max(top[s], e);
    }
  }
  constexpr float kHeard = 1e-5f;  // -50 dB
  for (size_t i = 0; i < tracks.size(); ++i)
    for (size_t j = i + 1; j < tracks.size(); ++j) {
      const size_t nt = std::min(sum[i].size(), sum[j].size());
      if (!nt) continue;
      const MixSnap::Per *A = per(i), *B = per(j);
      int na = 0, nb = 0, both = 0;
      float worst = 0;
      size_t ws = 0;
      double shared[kLowBands] = {};
      for (size_t s = 0; s < nt; ++s) {
        const float a = sum[i][s], b = sum[j][s];
        na += a > kHeard;
        nb += b > kHeard;
        if (std::min(a, b) < std::max(kHeard, top[s] * 0.1f)) continue;
        float ov = 0, o[kLowBands];
        for (int q = 0; q < kLowBands; ++q) ov += o[q] = std::min(A->low[s * kLowBands + q], B->low[s * kLowBands + q]);
        if (ov < 0.2f * std::max(a, b)) continue;  // apart, or one far louder
        ++both;
        for (int q = 0; q < kLowBands; ++q) shared[q] += o[q];
        if (ov > worst) { worst = ov; ws = s; }
      }
      const int least = std::min(na, nb);
      if (both < 4 || !least) continue;
      const int bb = (int)(std::max_element(shared, shared + kLowBands) - shared);
      const double hz = al::mm::bandHz(bb + 0.5);
      double sec = (double)ws * al::mm::kSpecSec, share = (double)both / least;
      if (hz < 180) share *= together(*A, *B, &sec);  // the quarter seconds of the spectrum blur a kick into the bass after it
      if (share < 0.3) continue;
      const bool aLow = A->outLufs <= B->outLufs;  // the quieter one makes room
      const TrackInfo &Q = tracks[aLow ? i : j], &L = tracks[aLow ? j : i];
      Finding f;
      f.kind = "clash";
      f.title = tracks[i].name + " and " + tracks[j].name + " clash in the " + zoneName(hz);
      f.detail = "Around " + f0(hz) + " Hz, " + f0(100 * std::min(1.0, share)) + " % of the time they play, about equally loud.";
      f.tracks = {Q.id, L.id};
      f.weight = 25 + 30 * std::min(1.0, share);
      f.beat = m.beatAt(sec);
      f.fix = Finding::Dip;
      f.hz = std::round(hz);
      f.amount = 3;
      f.fixText = "Pro EQ on " + Q.name + ": 3 dB dip at " + f0(f.hz) + " Hz";
      out.push_back(std::move(f));
    }

  // ---- kick and bass out of tune
  const int k = kickOf(tracks), b = bassOf(tracks);
  if (k >= 0 && b >= 0 && per(k) && per(b)) {
    double fix = 0;
    const std::string v = kickBassVerdict(lowPitch(m.r.tracks[at[k]], 30, 120), lowPitch(m.r.tracks[at[b]], 30, 200), &fix);
    if (fix != 0) {
      Finding f;
      f.kind = "tune";
      f.title = "The kick is out of tune with the bass";
      f.detail = v;
      f.tracks = {tracks[k].id, tracks[b].id};
      f.weight = 22;
      out.push_back(std::move(f));
    }
  }
  // ---- a mix that is mostly sub
  if (M && !m.per[mi].silent) {
    double e[3] = {};
    for (int s = 0; s < M->specs(); ++s) for (int q = 0; q < kBandsN; ++q) {
      const double hz = al::mm::bandHz(q + 0.5), v = p10(M->mid[(size_t)s * kBandsN + q]) + p10(M->side[(size_t)s * kBandsN + q]);
      e[hz < 60 ? 0 : hz < 250 ? 1 : 2] += v;
    }
    const double tot = e[0] + e[1] + e[2];
    if (tot > 0 && e[0] / tot > 0.6) {
      Finding f;
      f.kind = "balance";
      f.title = f0(100 * e[0] / tot) + " % of the mix lies below 60 Hz";
      f.detail = "Small speakers will play little of this mix.";
      f.tracks = {""};
      f.weight = 20;
      out.push_back(std::move(f));
    }
  }
  std::stable_sort(out.begin(), out.end(), [](const Finding& a, const Finding& b) { return a.weight > b.weight; });
  return out;
}

std::string mixReport(const MixSnap& m, const std::vector<TrackInfo>& tracks) {
  std::string s = "track | peak dBFS before fader | peak after | LUFS in the mix | low end from Hz | mono loss dB\n";
  auto row = [&](const std::string& id, const std::string& name) {
    const int k = m.find(id);
    if (k < 0 || m.per[k].silent) { s += name + " | silent\n"; return; }
    const auto& p = m.per[k];
    s += name + " | " + f1(p.peakDb) + " | " + f1(p.outPeakDb) + " | " + f1(p.outLufs) + " | " + f0(p.lowHz) + " | " + f1(p.monoLossDb) + "\n";
  };
  for (auto& t : tracks) row(t.id, t.name);
  row("@master", "Mix");
  return s;
}

}  // namespace fn::rest
