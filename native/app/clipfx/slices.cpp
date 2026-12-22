// Fortuan Native (task NGP clipfx): see slices.h.
#include "clipfx/slices.h"
#include "core/safe_text.h"

#include <algorithm>
#include <cmath>
#include <random>

#include "clipfx/pitch.h"
#include "edits.h"

namespace fn::clipfx {
using fm::Value;

namespace {
std::vector<size_t> cutsOf(const Buf& a, const SliceSet& s, double spb, const ClipJob* j) {
  std::vector<size_t> cuts{0};
  const size_t N = a.frames();
  if (N == 0) return cuts;
  if (s.by == "grid" || s.by == "bars") {
    const double beats = s.by == "grid" ? s.gr : (j ? j->bar : 4.0) * s.n;
    if (j && j->tempo.on()) {
      const size_t least = (size_t)(a.sr * 0.01);
      for (double b = beats; (int)cuts.size() < kMaxSlices; b += beats) {
        const double t = j->secAt(b) * a.sr;
        if (!(t < N - a.sr * 0.005)) break;
        if ((size_t)t >= cuts.back() + least) cuts.push_back((size_t)std::llround(t));
      }
      return cuts;
    }
    double step = beats * spb * a.sr;
    step = std::max(step, a.sr * 0.01);
    for (double t = step; t < N - a.sr * 0.005 && (int)cuts.size() < kMaxSlices; t += step) cuts.push_back((size_t)std::llround(t));
    return cuts;
  }
  if (s.by == "equal") {  // in n equal parts
    const int n = std::clamp(s.n, 2, kMaxSlices);
    for (int i = 1; i < n; ++i) cuts.push_back((size_t)std::llround((double)N * i / n));
    return cuts;
  }
  // hits: 5 ms frames, a frame much louder than the recent level after a minimum gap of 1/16 beat (at least 60 ms)
  const size_t F = std::max<size_t>(16, (size_t)(a.sr * 0.005));
  std::vector<double> e;
  for (size_t i = 0; i < N; i += F) {
    double s2 = 0;
    for (const auto& c : a.ch) for (size_t k = i; k < std::min(N, i + F); ++k) s2 += (double)c[k] * c[k];
    e.push_back(std::sqrt(s2 / (double)(F * a.ch.size())));
  }
  double peak = 0;
  for (double v : e) peak = std::max(peak, v);
  const double gapF = std::max(0.06, spb / 4) * a.sr / F;
  double env = 0, last = -1e9;
  for (size_t i = 0; i < e.size(); ++i) {
    if (i > 0 && e[i] > peak * 0.08 && e[i] > env * 2.0 && (double)i - last >= gapF && (int)cuts.size() < kMaxSlices) {
      cuts.push_back(i * F);
      last = (double)i;
    }
    env = std::max(e[i], env * 0.9);
  }
  return cuts;
}

void layOut(Buf& a, const SliceSet& s, const std::vector<size_t>& cuts);
}  // namespace
std::vector<size_t> sliceCuts(const Buf& a, const SliceSet& s, double spb) { return cutsOf(a, s, spb, nullptr); }
std::vector<size_t> sliceCuts(const Buf& a, const ClipJob& j) { return cutsOf(a, j.sl, j.spbHere(), &j); }

std::vector<SlicePad> playOrder(const SliceSet& s, int n) {
  std::vector<SlicePad> p;
  for (const SlicePad& d : s.p) if ((int)p.size() < n) p.push_back(d);
  while ((int)p.size() < n) { SlicePad d; d.i = (int)p.size(); p.push_back(d); }
  for (SlicePad& d : p) d.i = std::clamp(d.i, 0, std::max(0, n - 1));
  return p;
}

std::vector<SlicePad> shuffled(const std::vector<SlicePad>& p, int seed, double amt) {
  std::vector<SlicePad> o = p;
  std::mt19937 r((uint32_t)seed * 2654435761u + 17u);
  std::uniform_real_distribution<double> u(0, 1);
  for (size_t k = 0; k < o.size(); ++k) {
    if (u(r) >= amt) continue;
    size_t j = (size_t)(u(r) * o.size()) % o.size();
    std::swap(o[k].i, o[j].i);
  }
  return o;
}

bool plainOrder(const std::vector<SlicePad>& p) {
  for (size_t k = 0; k < p.size(); ++k) if (p[k].i != (int)k || p[k].r || p[k].m || p[k].x > 1 || p[k].st != 0 || p[k].g != 0) return false;
  return true;
}

void renderSlices(Buf& a, const SliceSet& s, double spb) { if (s.on) layOut(a, s, sliceCuts(a, s, spb)); }
void renderSlices(Buf& a, const ClipJob& j) { if (j.sl.on) layOut(a, j.sl, sliceCuts(a, j)); }

namespace {
void layOut(Buf& a, const SliceSet& s, const std::vector<size_t>& cuts) {
  const size_t N = a.frames();
  if (N == 0) return;
  std::vector<SlicePad> p = playOrder(s, (int)cuts.size());
  if (plainOrder(p)) return;
  Buf out;
  out.sr = a.sr;
  out.ch.assign(a.ch.size(), std::vector<float>(N, 0.f));
  const size_t fin = (size_t)(a.sr * 0.001), fout = (size_t)(a.sr * 0.004);
  size_t at = 0;
  for (size_t k = 0; k < p.size() && at < N; ++k) {
    const SlicePad& d = p[k];
    size_t L = sliceLen(cuts, N, d.i);
    if (L == 0) continue;
    if (d.m) { at += L; continue; }
    Buf piece = a.slice(cuts[d.i], L);
    if (d.st != 0) pitchShift(piece, d.st, 0);
    if (d.r) for (auto& c : piece.ch) std::reverse(c.begin(), c.end());
    if (d.x > 1) {  // stutter: the first 1/x of the slice x times
      size_t q = std::max<size_t>(1, L / (size_t)d.x);
      for (auto& c : piece.ch) for (size_t i = q; i < L; ++i) c[i] = c[i % q];
    }
    const float g = (float)dbToGain(d.g);
    for (size_t c = 0; c < out.ch.size(); ++c)
      for (size_t i = 0; i < L && at + i < N; ++i) {
        float w = g;
        if (i < fin) w *= (float)i / (float)fin;
        if (L - i < fout) w *= (float)(L - i) / (float)fout;
        out.ch[c][at + i] += piece.ch[c][i] * w;
      }
    at += L;
  }
  a = std::move(out);
}
}  // namespace

Value drumPadsTrack(const ClipJob& j, const std::vector<size_t>& cuts, size_t total, double sr, const std::string& color) {
  const double base = j.offSec();  // seconds of the recording where the clip's audio starts
  std::string nm = j.name.empty() ? "Audio" : utf8::cut(j.name, 24);
  std::vector<Value> pads;
  for (int i = 0; i < 16; ++i) {
    fm::ObjBuilder P;
    if (i < (int)cuts.size()) {
      size_t L = sliceLen(cuts, total, i);
      P.set(fm::key("type"), Value::str("smp"));
      P.set(fm::key("name"), Value::str("Slice " + std::to_string(i + 1)));
      P.set(fm::key("buf"), Value::str(j.buf));
      P.set(fm::key("s"), Value::num(base + cuts[i] / sr));
      P.set(fm::key("e"), Value::num(base + (cuts[i] + L) / sr));
      P.set(fm::key("mute"), Value::boolean(false));
    } else {
      P.set(fm::key("type"), Value::str("off"));
      P.set(fm::key("name"), Value::str("Empty"));
      P.set(fm::key("mute"), Value::boolean(false));
    }
    P.set(fm::key("tune"), Value::num(0)); P.set(fm::key("dec"), Value::num(1)); P.set(fm::key("tone"), Value::num(0.5));
    P.set(fm::key("lvl"), Value::num(0.8)); P.set(fm::key("pan"), Value::num(0));
    pads.push_back(P.build());
  }
  // the clip that plays them in the play order
  std::vector<SlicePad> order = playOrder(j.sl, (int)cuts.size());
  std::vector<Value> notes;
  size_t at = 0;
  for (const SlicePad& d : order) {
    size_t L = sliceLen(cuts, total, d.i);
    if (!d.m && d.i < 16) {
      fm::ObjBuilder n;
      n.set(fm::key("p"), Value::num(36 + d.i));
      n.set(fm::key("s"), Value::num(std::round(j.beatsAt(at / sr) * 1e4) / 1e4));
      n.set(fm::key("l"), Value::num(std::max(1 / 64.0, std::round((j.beatsAt((at + L) / sr) - j.beatsAt(at / sr)) * 1e4) / 1e4)));
      n.set(fm::key("v"), Value::num(0.8 * dbToGain(std::min(0.0, d.g))));
      notes.push_back(n.build());
    }
    at += L;
  }
  fm::ObjBuilder C;
  C.set(fm::key("id"), Value::str(fm::edits::newId()));
  C.set(fm::key("name"), Value::str(nm + " slices"));
  C.set(fm::key("start"), Value::num(j.clip.get("start").num()));
  C.set(fm::key("len"), Value::num(j.len));
  C.set(fm::key("off"), Value::num(0));
  C.set(fm::key("notes"), fm::makeArr(std::move(notes)));
  fm::ObjBuilder I;
  I.set(fm::key("preset"), Value::str("drums"));
  I.set(fm::key("type"), Value::str("drums"));
  I.set(fm::key("pads"), fm::makeArr(std::move(pads)));
  I.set(fm::key("psel"), Value::num(0));
  fm::ObjBuilder T;
  T.set(fm::key("id"), Value::str(fm::edits::newId()));
  T.set(fm::key("kind"), Value::str("inst"));
  T.set(fm::key("name"), Value::str(nm + " slices"));
  T.set(fm::key("color"), Value::str(color.empty() ? "#7a8bff" : color));
  T.set(fm::key("vol"), Value::num(0.8)); T.set(fm::key("pan"), Value::num(0));
  T.set(fm::key("mute"), Value::boolean(false)); T.set(fm::key("solo"), Value::boolean(false));
  T.set(fm::key("fx"), fm::makeArr({}));
  T.set(fm::key("clips"), fm::makeArr({C.build()}));
  T.set(fm::key("inst"), I.build());
  return T.build();
}

}  // namespace fn::clipfx
