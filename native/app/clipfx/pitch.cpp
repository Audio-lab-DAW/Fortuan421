// Fortuan Native (task NGP clipfx): see pitch.h.
#ifndef AL_MATH_SYSTEM
#define AL_MATH_SYSTEM 1  // the app build has no vendored llvm-libc; bit parity with the page is not a goal here
#endif
#include "clipfx/pitch.h"

#include <algorithm>
#include <cmath>

#include "../../engine/jobs/aj_warp.h"
#include "signalsmith-stretch/signalsmith-stretch.h"

namespace fn::clipfx {

void pitchShift(Buf& b, double semis, double formant) {
  const size_t N = b.frames();
  if (N == 0 || (semis == 0 && formant == 0)) return;
  signalsmith::stretch::SignalsmithStretch<float> s;
  s.presetDefault(b.channels(), (float)b.sr);
  s.setTransposeSemitones((float)semis);
  s.setFormantSemitones((float)formant, true);  // compensate: the voice keeps its formants while transposed
  // pad so a short piece still fills the stretcher's look-ahead
  const size_t pad = (size_t)s.outputSeekLength(1.f) + 16;
  std::vector<std::vector<float>> in(b.ch.size()), out(b.ch.size());
  for (size_t c = 0; c < b.ch.size(); ++c) {
    in[c].assign(N + 2 * pad, 0.f);
    std::copy(b.ch[c].begin(), b.ch[c].end(), in[c].begin() + (long)pad);
    out[c].assign(N + 2 * pad, 0.f);
  }
  std::vector<float*> ip, op;
  for (auto& v : in) ip.push_back(v.data());
  for (auto& v : out) op.push_back(v.data());
  if (!s.exact(ip, (int)(N + 2 * pad), op, (int)(N + 2 * pad))) return;
  for (size_t c = 0; c < b.ch.size(); ++c) std::copy(out[c].begin() + (long)pad, out[c].begin() + (long)(pad + N), b.ch[c].begin());
}

Buf warpRender(const Buf& src, const WarpSet& w, double spb, const song::TempoMap* tempo, double og) {
  if (!w.on || w.pts.size() < 2 || src.frames() == 0) return src;
  std::vector<al::aj::Pt> pts;
  if (tempo && tempo->on()) {
    for (auto& [s, t] : song::warpLine(w.pts, src.seconds(), og, *tempo)) pts.push_back({s, t});
  } else {
    for (auto& p : w.pts) pts.push_back({p.first, p.second * spb});
  }
  if (pts.front().s > 0 && pts.front().t > 0) pts.insert(pts.begin(), {0, 0});
  std::vector<const float*> chs;
  for (auto& c : src.ch) chs.push_back(c.data());
  al::aj::Chs o;
  if (w.mode == "repitch" || w.mode == "pitch" || w.mode == "re-pitch") o = al::aj::repitch(chs, src.frames(), src.sr, pts);
  else if (w.mode == "beats") o = al::aj::beats(chs, src.frames(), src.sr, pts, nullptr, al::aj::WarpOpt{});
  else o = al::aj::smooth(chs, src.frames(), src.sr, pts, al::aj::WarpOpt{});  // "" / smooth; Complex (cx) falls back to Smooth here
  Buf b;
  b.sr = src.sr;
  b.ch = std::move(o);
  return b;
}
Buf warpRender(const Buf& src, const ClipJob& j) { return warpRender(src, j.warp, j.spb(), &j.tempo, j.start - j.off); }

}  // namespace fn::clipfx
