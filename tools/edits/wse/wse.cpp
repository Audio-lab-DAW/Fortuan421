// Fortuan stretch core (task WSE): Signalsmith Stretch (MIT, Geraint Luff / Signalsmith Audio) driven by a warp time map.
#include "signalsmith-stretch/signalsmith-stretch.h"
#include <emscripten.h>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include "wse_high.h"
using Stretch = signalsmith::stretch::SignalsmithStretch<float>;
struct View { float **p; int off; float *operator[](int c) { return p[c] + off; } };
static double mapAt(const double *m, int n, double o) { // m = pairs (inSample, outSample), out increasing
	int i = 1; while (i < n - 1 && m[2 * i + 1] < o) i++;
	double i0 = m[2 * (i - 1)], o0 = m[2 * (i - 1) + 1], i1 = m[2 * i], o1 = m[2 * i + 1];
	return i0 + (i1 - i0) * (o - o0) / std::max(1e-9, o1 - o0);
}
extern "C" {
EMSCRIPTEN_KEEPALIVE void *wseAlloc(int bytes) { return calloc(1, bytes); }
EMSCRIPTEN_KEEPALIVE void wseFree(void *p) { free(p); }
// in: planar, channel c at in + c*inStride (inStride >= inLen, zeros after inLen). out: planar, channel c at out + c*outLen.
// Returns the input samples needed (<= inStride means it was enough).
EMSCRIPTEN_KEEPALIVE int wseRender(float *in, int ch, int inLen, int inStride, float *out, int outLen, double *map, int nMap,
		float semis, float formantShift, int formantKeep, int cheap, float sr) {
	Stretch st;
	if (cheap) st.presetCheaper(ch, sr); else st.presetDefault(ch, sr);
	st.setTransposeSemitones(semis, 8000.f / sr);
	st.setFormantSemitones(formantShift, formantKeep != 0);
	st.setFormantBase(0);
	std::vector<float *> ip(ch), op(ch);
	for (int c = 0; c < ch; ++c) { ip[c] = in + (size_t)c * inStride; op[c] = out + (size_t)c * outLen; }
	const int iL = st.inputLatency(), oL = st.outputLatency(), B = 256;
	double r0 = (map[2] - map[0]) / std::max(1e-9, map[3] - map[1]);
	int seekLen = std::min(st.outputSeekLength((float)std::max(1e-3, r0)), inStride);
	st.outputSeek(View{ip.data(), 0}, seekLen);
	long consumed = seekLen, need = seekLen;
	int outEnd = std::max(0, outLen - st.intervalSamples());
	for (int pos = 0; pos < outEnd; pos += B) {
		int blk = std::min(B, outEnd - pos);
		double inPos = mapAt(map, nMap, (double)(pos + blk + oL));
		long idx = std::lround(inPos) + iL;
		need = std::max(need, idx);
		long cnt = std::max(0L, std::min(idx, (long)inStride) - consumed);
		st.process(View{ip.data(), (int)consumed}, (int)cnt, View{op.data(), pos}, blk);
		consumed += cnt;
	}
	st.flush(View{op.data(), outEnd}, outLen - outEnd);
	return (int)need;
}
// Complex High (task WSH): attacks kept at speed 1, busy bass lines stretched in the time domain (wse_high.h). Same arguments as
// wseRender without pitch/formant (High is a warp quality; pitch shifting stays on wseRender). Returns 1 or 2 (2 = bass splitter used).
EMSCRIPTEN_KEEPALIVE int wseRenderHigh(float *in, int ch, int inLen, int inStride, float *out, int outLen, double *map, int nMap, float sr) {
	return wsh::render(in, ch, inLen, inStride, out, outLen, map, nMap, sr);
}
}
