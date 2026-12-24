#include "arrange/master_map.h"
#include "core/ui/flat.h"

#include "../../dsp/al_loudness.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "ai/audio.h"
#include "arrange/draw_util.h"
#include "include/core/SkRRect.h"

namespace fn::ui {
namespace {
const char* const kKeys[] = {"loud", "wave", "color", "outline"};
const char* const kLabels[] = {"loudness map", "waveform", "colour waveform", "outline waveform"};
SkColor rgb(double r, double g, double b) { auto k = [](double v) { return (U8CPU)std::clamp(std::lround(v), 0L, 255L); }; return SkColorSetRGB(k(r), k(g), k(b)); }
// green for most levels, blue in quiet parts, orange within 3 dB of the limit, red where it clips
SkColor loudColor(double f, double pd) {
  if (pd >= -0.1) return SkColorSetRGB(255, 45, 70);
  const double B[3] = {52, 110, 235}, G[3] = {62, 200, 120}, O[3] = {255, 140, 30};
  const double q = std::clamp((f - 0.22) / 0.14, 0.0, 1.0), o = std::pow(std::clamp((pd + 3) / 2.9, 0.0, 1.0), 1.3);
  double v[3];
  for (int k = 0; k < 3; ++k) { v[k] = B[k] + (G[k] - B[k]) * q; v[k] += (O[k] - v[k]) * o; }
  return rgb(v[0], v[1], v[2]);
}
constexpr double kPi2 = 3.14159265358979323846;
uint64_t mix(uint64_t h, uint64_t v) { h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2); return h; }
uint64_t bits(double v) { uint64_t u; std::memcpy(&u, &v, 8); return u; }
}  // namespace

double masterGainOf(const song::Song& s) { return song::masterGainAt(s.masterDb); }

const char* MasterMap::key(int v) { return kKeys[std::clamp(v, 0, (int)ViewCount - 1)]; }
const char* MasterMap::label(int v) { return kLabels[std::clamp(v, 0, (int)ViewCount - 1)]; }
int MasterMap::fromKey(const std::string& k) { for (int i = 0; i < ViewCount; ++i) if (k == kKeys[i]) return i; return Loud; }

int MasterMap::count(State s) const { return (int)std::count(fSt.begin(), fSt.end(), (uint8_t)s); }

void MasterMap::reset() {
  fEst.clear(); fGot.clear(); fShow.clear(); fAmp.clear(); fAmpGot.clear(); fLu.clear(); fSt.clear();
  fSig = 0;
  fBpm = 0;
  fLast = -1;
}

void MasterMap::clearHeard() {
  for (auto& s : fSt) if (s == Heard) s = Estimated;
  fLast = -1;
  refresh(0, cells() - 1);
}

// the web's mapEstimate: every note and clip adds its level to the cells it sounds in
void MasterMap::estimate(const song::Song& S, std::vector<Cell>& E, std::vector<float>& A) const {
  const int N = (int)E.size();
  const bool solo = std::any_of(S.tracks.begin(), S.tracks.end(), [](const song::Track& t) { return t.solo; });
  auto add = [&](int q, double a, double fl, double fm, double fh) {
    if (q < 0 || q >= N || !(a >= 0)) return;
    A[q] += (float)a;
    const double e = a * a;
    E[q].lo += float(e * fl); E[q].mid += float(e * fm); E[q].hi += float(e * fh);
  };
  for (size_t ti = 0; ti < S.tracks.size(); ++ti) {
    const song::Track& t = S.tracks[ti];
    if (t.clips.empty() || (solo ? !t.solo : t.mute)) continue;
    double ag = 1;
    bool off = false;
    std::string g = t.grp;
    for (int k = 0; k < 8 && !g.empty(); ++k) {  // the groups it plays through: their faders and mutes
      const int gi = S.trackIndex(g);
      if (gi < 0) break;
      ag *= S.tracks[gi].vol;
      off = off || S.tracks[gi].mute;
      g = S.tracks[gi].grp;
    }
    if (off) continue;
    const fm::Value I = S.trackValue((int)ti).get("inst");
    const std::string pr = I.get("preset").isStr() ? std::string(I.get("preset").str()) : "";
    const bool z = pr.rfind("z", 0) == 0, kick = pr == "kick", drums = pr == "drums" || z, percK = pr == "perc", sfx = pr == "sfx";
    const bool fades = kick || drums || percK || pr == "pluck" || pr == "keys";
    const double ig = I.get("gain").isNum() ? std::min(1.2, I.get("gain").num() * 1.4) : 0.8, tg = ag * t.vol * ig;
    for (const song::Clip& c : t.clips) {
      if (c.mute) continue;
      const int q0 = std::max(0, (int)std::floor(c.start * kPerBeat)), q1 = std::min(N, (int)std::ceil((c.start + c.len) * kPerBeat));
      if (c.midi) {
        for (const song::Note& n : c.notes) {
          if (n.s < 0 || n.s >= c.len) continue;
          const double nb = c.start + n.s, ln = std::min((double)n.l, c.len - n.s), f = 440 * std::pow(2, (n.p - 69) / 12.0);
          double fl = f < 200 ? 1 : f < 500 ? 0.4 : 0.12, fm = f < 200 ? 0.15 : f < 2000 ? 0.7 : 0.3, fh = f < 2000 ? 0.1 : 0.7;
          if (kick) { fl = 1; fm = 0.1; fh = 0.05; }
          else if (drums) {
            if (n.p == 36 || n.p == 35) { fl = 1; fm = 0.1; fh = 0.05; }
            else if ((n.p >= 42 && n.p <= 46) || n.p >= 49) { fl = 0; fm = 0.15; fh = 1; }
            else { fl = 0.1; fm = 1; fh = 0.4; }
          } else if (percK) { fl = 0.15; fm = 1; fh = 0.35; }
          else if (sfx) { fl = 0.1; fm = 0.6; fh = 1; }
          const int s0 = (int)std::floor(nb * kPerBeat), s1 = std::min(N, (int)std::ceil((nb + ln) * kPerBeat));
          for (int q = std::max(q0, s0); q < std::max(s1, s0 + 1) && q < q1; ++q) {
            const double u = (q - s0) / (double)kPerBeat;
            double a = n.v * tg;
            if (fades) a *= std::exp(-u / (kick ? 0.35 : pr == "drums" ? 0.2 : 0.8));
            else if (sfx) a *= 0.35 + 0.65 * std::min(1.0, u / std::max(0.25, ln));
            else if (u < 0.1) a *= 0.7;
            add(q, a * (kick || pr == "drums" ? 1 : 0.75), fl, fm, fh);
          }
        }
      } else {
        auto pk = S.peaks.find(c.buf);
        if (pk == S.peaks.end() || pk->second.n() < 1 || pk->second.frames <= 0) continue;
        const song::Peaks& P = pk->second;
        const double spb = S.tempo.span(c.start, c.start + c.len) / std::max(1e-6, c.len);  // where the clip is
        const double per = P.n() / (P.frames / P.sr) * spb, g = std::pow(10, c.gain / 20) * t.vol * ag;  // overview points per beat
        for (int q = q0; q < q1; ++q) {
          const double sb = S.offSec(c) / spb + (q / (double)kPerBeat - c.start);
          const int i0 = std::max(0, (int)std::floor(sb * per)), i1 = std::min(P.n(), std::max(i0 + 1, (int)std::floor((sb + 1.0 / kPerBeat) * per)));
          int v = 0;
          for (int i = i0; i < i1; ++i) v = std::max(v, std::max(-(int)P.mm[2 * i], (int)P.mm[2 * i + 1]));
          if (v) add(q, v / 32767.0 * g, 0.4, 0.8, 0.4);
        }
      }
    }
  }
  for (int q = 0; q < N; ++q) {
    Cell& e = E[q];
    const float v = std::min(1.6f, A[q] * 0.55f), r = A[q] * 0.3f;
    e.mx = e.pk = v;
    e.mn = -v * 0.92f;
    e.ms = r * r * 2;
  }
}

bool MasterMap::update(const song::Song& S) {
  uint64_t sig = mix(S.version, bits(S.bpm));
  for (const song::Track& t : S.tracks) sig = mix(mix(sig, bits(t.vol)), (t.mute ? 1 : 0) + (t.solo ? 2 : 0) + t.clips.size() * 4);  // a fader in the hand moves only these
  sig = mix(sig, S.peaks.size());
  if (sig == fSig && !fShow.empty()) return false;
  fSig = sig;
  double end = 0;
  for (auto& t : S.tracks) for (auto& c : t.clips) end = std::max(end, c.start + c.len);
  const size_t N = (size_t)std::min(400000.0, std::ceil(std::ceil(end) * kPerBeat));
  if (fBpm != S.bpm) { std::fill(fSt.begin(), fSt.end(), (uint8_t)Estimated); fBpm = S.bpm; }
  fEst.assign(N, {});
  fAmp.assign(N, 0);
  fGot.resize(N);
  fAmpGot.resize(N, 0);
  fSt.resize(N, Estimated);
  fShow.resize(N);
  fLu.resize(N, -120);
  estimate(S, fEst, fAmp);
  refresh(0, (int)N - 1);
  return true;
}

void MasterMap::refresh(int a, int b) {
  const int N = cells();
  a = std::max(0, a);
  b = std::min(N - 1, b);
  if (a > b) return;
  for (int q = a; q <= b; ++q) {
    if (fSt[q] == Estimated) { fShow[q] = fEst[q]; continue; }
    if (fAmpGot[q] <= 1e-6f) { fShow[q] = fAmp[q] > 1e-6f ? fEst[q] : fGot[q]; continue; }  // silent when it was measured
    const float r = std::clamp(fAmp[q] / fAmpGot[q], 0.001f, 4.f), r2 = r * r;
    Cell c = fGot[q];
    c.mn *= r; c.mx *= r; c.pk *= r;
    c.lo *= r2; c.mid *= r2; c.hi *= r2; c.ms *= r2;
    fShow[q] = c;
  }
  // momentary loudness: the mean over a 400 ms window
  const int k = std::max(1, (int)std::lround(0.4 / (60 / std::max(1.0, fBpm) / kPerBeat))), h = k / 2;
  a = std::max(0, a - k);
  b = std::min(N - 1, b + k);
  double sum = 0;
  int i0 = std::max(0, a - h), i1 = i0;
  for (int q = a; q <= b; ++q) {
    const int w0 = std::max(0, q - h), w1 = std::min(N, q - h + k);
    for (; i1 < w1; ++i1) sum += fShow[i1].ms;
    for (; i0 < w0; ++i0) sum -= fShow[i0].ms;
    const double m = sum / std::max(1, w1 - w0);
    fLu[q] = m > 1e-12 ? float(-0.691 + 10 * std::log10(m)) : -120.f;
  }
}

std::pair<int, int> MasterMap::heard(double beat, const song::Meter& m, double mg) {
  const int q = (int)std::floor(beat * kPerBeat);
  if (q < 0 || q >= cells() || mg < 1e-6) { fLast = -1; return {0, -1}; }
  const float pk = float(std::max(m.l, m.r) / mg);
  // the loudness the meters measured; without it (no loudness in the line) from the peak
  const double ms = m.lufsM > -69.9f ? std::pow(10, (m.lufsM + 0.691) / 10) / (mg * mg) : 2.0 * (pk * 0.5) * (pk * 0.5);
  const int from = fLast >= 0 && q > fLast && q - fLast <= 16 ? fLast + 1 : q;
  int a = q, b = q - 1;
  for (int i = from; i <= q; ++i) {
    if (fSt[i] == Measured && std::fabs(fAmp[i] - fAmpGot[i]) < 0.02f * std::max(1e-3f, fAmpGot[i])) continue;  // an exact measurement stays
    Cell& c = fGot[i];
    const bool again = i == fLast && fSt[i] == Heard;
    const Cell& e = fEst[i];
    const float p = again ? std::max(c.pk, pk) : pk;
    c = {-p * 0.92f, p, e.lo, e.mid, e.hi, again ? std::max(c.ms, (float)ms) : (float)ms, p};
    if (e.lo + e.mid + e.hi <= 0) c.mid = 1;
    fAmpGot[i] = fAmp[i];
    fSt[i] = Heard;
    a = std::min(a, i);
    b = std::max(b, i);
  }
  fLast = q;
  if (b < a) return {0, -1};
  refresh(a, b);
  return {a - 2, b + 2};
}

void MasterMap::measured(std::vector<Cell> got) {
  const size_t n = std::min(got.size(), fGot.size());
  for (size_t i = 0; i < n; ++i) { fGot[i] = got[i]; fAmpGot[i] = fAmp[i]; fSt[i] = Measured; }
  refresh(0, cells() - 1);
}

std::vector<MasterMap::Cell> MasterMap::analyse(const std::string& wav, const song::TempoMap& tempo, double bpm, int cells, double mg) {
  ai::Audio a;
  std::string err;
  if (mg < 1e-6 || !ai::readWav(wav, a, err) || !a.frames()) return {};
  std::vector<Cell> C((size_t)std::max(0, cells));
  al::dsp::Biquad sL, hL;
  al::dsp::kWeighting(a.sr, sL, hL);
  al::dsp::Biquad sR = sL, hR = hL;
  const double k1 = 1 - std::exp(-2 * kPi2 * 200 / a.sr), k2 = 1 - std::exp(-2 * kPi2 * 2000 / a.sr), un = 1 / mg;
  double l1 = 0, l2 = 0;
  const float *L = a.L(), *R = a.R();
  size_t i = 0;
  for (int q = 0; q < cells; ++q) {
    const double b1 = (q + 1) / (double)kPerBeat;
    const size_t end = std::min(a.frames(), (size_t)((tempo.on() ? tempo.secOf(b1) : b1 * 60 / std::max(1.0, bpm)) * a.sr));
    Cell& c = C[q];
    double ms = 0, lo = 0, mid = 0, hi = 0;
    const size_t n = end > i ? end - i : 0;
    for (; i < end; ++i) {
      const double x = L[i] * un, y = R[i] * un, m = (x + y) * 0.5;
      l1 += k1 * (m - l1);
      l2 += k2 * (m - l2);
      c.mn = std::min(c.mn, (float)m);
      c.mx = std::max(c.mx, (float)m);
      lo += l1 * l1; mid += (l2 - l1) * (l2 - l1); hi += (m - l2) * (m - l2);
      const double kl = hL.run(sL.run(x)), kr = hR.run(sR.run(y));
      ms += kl * kl + kr * kr;
      c.pk = std::max(c.pk, (float)std::max(std::fabs(x), std::fabs(y)));
    }
    c.lo = (float)lo; c.mid = (float)mid; c.hi = (float)hi;
    c.ms = n ? float(ms / n) : 0;
  }
  return C;
}

void MasterMap::paint(SkCanvas* c, const Ctx& x, const SkRect& row, const SkRect& clip, const song::Song& S, double x0, double ppb, double mg, bool rendering) const {
  const float y = row.top(), H = row.height(), start = std::max(row.left(), float(-x0 * ppb));  // the lane begins at the song's start
  auto fill = [](SkColor k) { SkPaint p; p.setColor(k); return p; };
  c->drawRect(SkRect::MakeLTRB(clip.left(), y, clip.right(), y + H), fill(ui::wellGround(0xff141618)));
  c->drawRect(SkRect::MakeLTRB(clip.left(), std::floor(y), clip.right(), std::floor(y) + 1), fill(0x4ccfd3db));
  const float pad = std::max(3.f, std::round(H * 0.08f)), mid = y + H / 2, hh = H / 2 - pad, base = y + H - pad, amp = std::max(6.f, H - pad * 2 - 8);
  const float L = std::max(start, clip.left()), R = clip.right();
  if (beats && L < R) {  // bars from the song's time signatures; beats when there is room
    const double b1 = x0 + R / ppb;
    for (double b = std::max(0.0, std::floor(x0 + L / ppb)); b <= b1; ++b) {
      const bool bar = std::fabs(S.sigs.pos(b).start - b) < 1e-6;
      if (!bar && ppb < 14) continue;
      const float px = std::round(float((b - x0) * ppb));
      if (px >= L - 1) c->drawRect(SkRect::MakeXYWH(px, y + 1, 1, H - 2), fill(bar ? 0x1affffff : 0x0bffffff));
    }
  }
  const float line = view == Loud ? base : mid;
  c->drawRect(SkRect::MakeLTRB(L, line, R, line + 1), fill(0x12ffffff));
  const float col = view == Loud ? 2 : 1;
  const int N = cells();
  const double mgd = 20 * std::log10(std::max(1e-6, mg));
  float was1 = 0, was2 = 0;
  bool have = false;
  // the columns count from the song's start, each with all the cells under it: a part that is redrawn alone meets the rest, and
  // no column changes its shape while the song scrolls
  const float dev = std::max(1.f, c->getTotalMatrix().getScaleX()), org = (float)(std::round(-x0 * ppb * dev) / dev);
  for (int64_t k = (int64_t)std::floor((L - org) / col);; ++k) {
    const float px = org + k * col;
    if (px >= R) break;
    if (k < 0) continue;
    const int i0 = (int)std::floor(k * col / ppb * kPerBeat + 1e-6);
    if (i0 >= N) break;
    const int i1 = std::min(N, std::max(i0 + 1, (int)std::floor((k + 1) * col / ppb * kPerBeat + 1e-6)));
    if (view == Loud) {
      float lu = -120, pk = 0;
      bool got = false;
      for (int i = i0; i < i1; ++i) { lu = std::max(lu, fLu[i]); pk = std::max(pk, fShow[i].pk); got = got || fSt[i] != Estimated; }
      const float f = float(std::clamp((lu + mgd + 48) / 48, 0.0, 1.0));
      if (f <= 0) continue;
      const double pd = pk * mg > 1e-6 ? 20 * std::log10(pk * mg) : -120;
      c->drawRect(SkRect::MakeXYWH(px, base - f * amp, col, f * amp), fill(withAlpha(loudColor(f, pd), got ? 1.f : 0.42f)));
      if (got && pd > -48) {  // the peak, a fine line over the loudness
        const bool over = pd >= -0.1;
        c->drawRect(SkRect::MakeXYWH(px, base - float(std::clamp((pd + 48) / 48, 0.0, 1.0)) * amp, col, over ? 2 : 1), fill(over ? 0xffff1d6e : 0x8cebf0fa));
      }
      continue;
    }
    Cell v;
    for (int i = i0; i < i1; ++i) { const Cell& q = fShow[i]; v.mn = std::min(v.mn, q.mn); v.mx = std::max(v.mx, q.mx); v.lo += q.lo; v.mid += q.mid; v.hi += q.hi; }
    const float a1 = std::tanh(float(v.mx * mg * 1.3)) * hh, a2 = std::tanh(float(-v.mn * mg * 1.3)) * hh;
    if (a1 + a2 < 0.4f) { have = false; continue; }
    const SkRect bar = SkRect::MakeXYWH(px, mid - a1, col, a1 + a2 + 1);
    if (view == Wave) c->drawRect(bar, fill(0xc7cdd4e1));
    else if (view == Color) {
      const double t = v.lo + v.mid + v.hi + 1e-9, l = v.lo / t, m = v.mid / t, h = v.hi / t;
      c->drawRect(bar, fill(rgb(l * 255 + m * 70 + h * 110, l * 80 + m * 225 + h * 190, l * 60 + m * 110 + h * 255)));
    } else {
      const float p1 = have ? was1 : a1, p2 = have ? was2 : a2;
      c->drawRect(SkRect::MakeXYWH(px, mid - std::max(a1, p1), 1, std::fabs(a1 - p1) + 1), fill(0xd9cdd4e1));
      c->drawRect(SkRect::MakeXYWH(px, mid + std::min(a2, p2), 1, std::fabs(a2 - p2) + 1), fill(0xd9cdd4e1));
      was1 = a1; was2 = a2;
      have = true;
    }
  }
  if (H >= 30) {
    const int known = N - count(Estimated);
    std::string s = std::string("Master · ") + label(view);
    if (rendering) s += " · analysing…";
    else if (N && known < N) s += known ? " · partly measured" : " · estimated from the clips";
    textAt(c, x, s, std::max(0.f, start) + 10, y + 11, 9, withAlpha(pageC(0xffffffff), 0.3f), false, true);
  }
}

void MasterMap::paintSimple(SkCanvas* c, const SkRect& row, const SkRect& clip, float x0, double ppb, double mg) const {
  const double mgd = 20 * std::log10(std::max(1e-6, mg));
  const float amp = row.height() - 6, L = std::max({row.left(), x0, clip.left()}), R = std::min(row.right(), clip.right());
  const int N = cells();
  SkPaint p;
  for (float px = x0 + std::floor(std::max(0.f, L - x0) / 2) * 2; px < R; px += 2) {  // a fixed grid: a part redrawn alone meets the rest
    const int i0 = (int)std::floor((px - x0) / ppb * kPerBeat + 1e-6), i1 = std::min(N, std::max(i0 + 1, (int)std::floor((px + 2 - x0) / ppb * kPerBeat + 1e-6)));
    if (i0 >= N) break;
    float lu = -120, pk = 0;
    bool got = false;
    for (int i = i0; i < i1; ++i) { lu = std::max(lu, fLu[i]); pk = std::max(pk, fShow[i].pk); got = got || fSt[i] != Estimated; }
    const float f = float(std::clamp((lu + mgd + 48) / 48, 0.0, 1.0));
    if (f <= 0) continue;
    p.setColor(withAlpha(loudColor(f, pk * mg > 1e-6 ? 20 * std::log10(pk * mg) : -120), got ? 1.f : 0.6f));
    const float l = std::max(px, row.left());
    c->drawRect(SkRect::MakeLTRB(l, row.bottom() - f * amp, std::min(px + 2, row.right()), row.bottom()), p);
  }
}

}  // namespace fn::ui
