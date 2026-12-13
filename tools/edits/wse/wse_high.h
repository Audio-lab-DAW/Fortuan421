// Fortuan stretch core, Complex High (task WSH, Ilja 13 Dec 2026). Our own code (MIT-licensed Signalsmith Stretch does the tonal part).
// Ideas from published work only: onset detection by spectral flux (Bello et al. 2005), transient-preserving time maps
// (attacks kept at speed 1, as in Grofit & Lavner 2008 / Driedger & Mueller 2016), WSOLA (Verhelst & Roelands 1993).
//  1. Find the attacks (spectral flux on the mono sum, refined to the sample by the steepest energy rise).
//  2. Bend the time map where the audio is slowed down: a few ms before and ~30 ms after every attack play at speed 1; the
//     stretch goes into the rest of the note.
//     The phase vocoder then no longer smears the attack and the note body keeps a steady level (bass "wobble" 0.44 -> 0.32).
//  3. Clips with a busy bass line (many attacks that start in the bass): the band under 400 Hz is split off with a zero-phase
//     low-pass and stretched in the time domain (WSOLA, splice points shared by all channels), which keeps the bass waveform's
//     shape (Signalsmith loses the phase relation between the bass harmonics). Everything above goes through Signalsmith.
// Offline, render-once in the warp worker: cost about 2x Normal.
#pragma once
#include <vector>
#include <complex>
#include <cmath>
#include <algorithm>
namespace wsh {
using Stretch = signalsmith::stretch::SignalsmithStretch<float>;
struct PView { float **p; long off; float *operator[](int c) { return p[c] + off; } };
// time map as pairs (in, out), both increasing. Cursor-based lookups for monotonic queries.
struct Map {
	std::vector<double> m; size_t io = 1, ii = 1;
	size_t n() const { return m.size() / 2; }
	double inAt(double o) { // out -> in
		if (io >= n()) io = 1;
		while (io > 1 && m[2 * (io - 1) + 1] > o) io--;
		while (io < n() - 1 && m[2 * io + 1] < o) io++;
		double i0 = m[2 * (io - 1)], o0 = m[2 * (io - 1) + 1], i1 = m[2 * io], o1 = m[2 * io + 1];
		return i0 + (i1 - i0) * (o - o0) / std::max(1e-9, o1 - o0);
	}
	double outAt(double s) { // in -> out
		if (ii >= n()) ii = 1;
		while (ii > 1 && m[2 * (ii - 1)] > s) ii--;
		while (ii < n() - 1 && m[2 * ii] < s) ii++;
		double i0 = m[2 * (ii - 1)], o0 = m[2 * (ii - 1) + 1], i1 = m[2 * ii], o1 = m[2 * ii + 1];
		return o0 + (o1 - o0) * (s - i0) / std::max(1e-9, i1 - i0);
	}
};
static void fft(std::vector<std::complex<float>> &a) {
	size_t n = a.size();
	for (size_t i = 1, j = 0; i < n; i++) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
	for (size_t len = 2; len <= n; len <<= 1) {
		float ang = float(-2 * M_PI / len); std::complex<float> wl(std::cos(ang), std::sin(ang));
		for (size_t i = 0; i < n; i += len) { std::complex<float> w(1); for (size_t j = 0; j < len / 2; j++) { auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; } }
	}
}
struct Biquad { double b0, b1, b2, a1, a2; };
static Biquad lowpass(double fc, double q, double sr) { double w = 2 * M_PI * fc / sr, c = std::cos(w), al = std::sin(w) / (2 * q), a0 = 1 + al; return {(1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - al) / a0}; }
static void runBq(float *x, long n, const Biquad &b, bool rev) {
	double z1 = 0, z2 = 0;
	for (long k = 0; k < n; k++) { long i = rev ? n - 1 - k : k; double in = x[i], y = b.b0 * in + z1; z1 = b.b1 * in - b.a1 * y + z2; z2 = b.b2 * in - b.a2 * y; x[i] = (float)y; }
}
// 8th-order Butterworth run forwards and backwards: zero phase, so (x - low) is an exact complement, and steep, so the band
// where both halves overlap (and where their different processing could partly cancel) stays narrow
static void zeroPhaseLP(float *x, long n, double fc, double sr) {
	const double Q[4] = {0.5098, 0.6013, 0.9000, 2.5629};
	for (int r = 0; r < 2; r++) for (double q : Q) runBq(x, n, lowpass(fc, q, sr), r == 1);
}

struct Onset { long s; float lowRise; };
// attacks on the mono sum; lowRise = dB rise of the band under 400 Hz across the attack
static std::vector<Onset> detect(const std::vector<float> &x, const std::vector<float> &lo, float sr) {
	const int N = 1024, H = 256; std::vector<float> win(N); for (int i = 0; i < N; i++) win[i] = 0.5f - 0.5f * std::cos(float(2 * M_PI * i / N));
	long F = std::max<long>(0, ((long)x.size() - N) / H); std::vector<float> flux(F, 0), prev(N / 2, 0); std::vector<std::complex<float>> b(N);
	for (long f = 0; f < F; f++) {
		for (int i = 0; i < N; i++) b[i] = x[(size_t)f * H + i] * win[i];
		fft(b); float s = 0;
		for (int k = 1; k < N / 2; k++) { float m = std::log(1e-4f + std::abs(b[k])), d = m - prev[k]; if (d > 0 && f) s += d; prev[k] = m; }
		flux[f] = s;
	}
	std::vector<Onset> o; if (F < 3) return o;
	double mean = 0; for (float v : flux) mean += v; mean /= F;
	const long W = (long)(0.1 * sr / H), E = (long)(0.001 * sr), gap = (long)(0.03 * sr), n = (long)x.size(); long last = -gap;
	std::vector<float> loc;
	for (long f = 1; f + 1 < F; f++) {
		if (!(flux[f] > flux[f - 1] && flux[f] >= flux[f + 1])) continue;
		loc.assign(flux.begin() + std::max(0L, f - W), flux.begin() + std::min(F, f + W));
		std::nth_element(loc.begin(), loc.begin() + loc.size() / 2, loc.end());
		if (flux[f] < loc[loc.size() / 2] * 1.5f + (float)mean * 0.5f) continue;
		long c = f * H + N / 2, a0 = std::max(E, c - N / 2 - H), a1 = std::min(n - E - 1, c + H); float best = 0; long bi = c;
		for (long i = a0; i < a1; i += 8) {
			float e0 = 1e-7f, e1 = 1e-7f; for (long j = 0; j < E; j++) { e0 += x[i - E + j] * x[i - E + j]; e1 += x[i + j] * x[i + j]; }
			float r = e1 / e0 * std::sqrt(e1); if (r > best) { best = r; bi = i; }
		}
		if (bi - last < gap) continue;
		long q0 = std::max(0L, bi - (long)(0.012 * sr)), q1 = std::max(0L, bi - (long)(0.002 * sr)), q2 = std::min(n, bi + (long)(0.010 * sr));
		double el0 = 1e-9, el1 = 1e-9; for (long i = q0; i < q1; i++) el0 += lo[i] * lo[i]; for (long i = bi; i < q2; i++) el1 += lo[i] * lo[i];
		el0 /= std::max(1L, q1 - q0); el1 /= std::max(1L, q2 - bi);
		o.push_back({bi, (float)(10 * std::log10(el1 / el0) * (el1 > 1e-6 ? 1 : 0))}); last = bi;
	}
	return o;
}
// the bent time map: speed 1 for `pre` before and `hold` after every attack, never crossing another attack or warp marker
static Map bend(const double *map, int nMap, const std::vector<Onset> &ons, float sr, std::vector<double> &snapsOut) {
	Map m0; m0.m.assign(map, map + 2 * nMap);
	std::vector<double> bounds; for (int i = 0; i < nMap; i++) bounds.push_back(map[2 * i]);
	for (auto &o : ons) bounds.push_back((double)o.s);
	std::sort(bounds.begin(), bounds.end());
	const double pre = 0.006 * sr, hold = 0.03 * sr; Map r; r.m.push_back(map[0]); r.m.push_back(map[1]);
	auto add = [&](double s, double t) { size_t k = r.m.size(); if (s > r.m[k - 2] + 0.5 && t > r.m[k - 1] + 0.5) { r.m.push_back(s); r.m.push_back(t); } };
	size_t oi = 0; const double sEnd = map[2 * (nMap - 1)];
	for (int i = 1; i < nMap; i++) {
		while (oi < ons.size() && ons[oi].s <= map[2 * (i - 1)]) oi++;
		for (; oi < ons.size() && ons[oi].s < map[2 * i]; oi++) {
			double s = (double)ons[oi].s; if (s <= map[0] || s >= sEnd) continue;
			auto it = std::lower_bound(bounds.begin(), bounds.end(), s);
			double sp = it == bounds.begin() ? map[0] : *(it - 1), sn = sEnd;
			for (auto jt = it; jt != bounds.end(); ++jt) if (*jt > s) { sn = *jt; break; }
			double t = m0.outAt(s), tp = m0.outAt(sp), tn = m0.outAt(sn);
			// only where the audio is slowed down: when sped up, holding the attack forced the rest to squeeze harder and the attack's
			// first cycle came out up to +8 dB too loud, with no gain in the measures, so sped-up parts keep the plain map
			if (tn - tp <= (sn - sp) * 1.02) continue;
			double a = std::min({pre, 0.3 * (s - sp), 0.3 * (t - tp)}), h = std::min({hold, 0.4 * (sn - s), 0.4 * (tn - t)});
			if (a > 1) add(s - a, t - a);
			add(s, t); snapsOut.push_back(t);
			if (h > 1) add(s + h, t + h);
		}
		add(map[2 * i], map[2 * i + 1]);
	}
	return r;
}
// Signalsmith through a time map: the same driving loop as wseRender, run to the very end on the zero padding after the clip.
static void renderSS(float **ip, int C, long inStride, float **op, long outLen, Map &m, float sr) {
	Stretch st; st.presetDefault(C, sr);
	const int iL = st.inputLatency(), oL = st.outputLatency(), B = 256;
	double r0 = (m.m[2] - m.m[0]) / std::max(1e-9, m.m[3] - m.m[1]);
	int seekLen = (int)std::min<long>(st.outputSeekLength((float)std::max(1e-3, r0)), inStride);
	st.outputSeek(PView{ip, 0}, seekLen);
	long consumed = seekLen;
	for (long pos = 0; pos < outLen; pos += B) {
		int blk = (int)std::min<long>(B, outLen - pos);
		long idx = std::lround(m.inAt((double)(pos + blk + oL))) + iL;
		long cnt = std::max(0L, std::min(idx, inStride) - consumed);
		st.process(PView{ip, consumed}, (int)cnt, PView{op, pos}, blk);
		consumed += cnt;
	}
}
// WSOLA for the low band: Hann frames at 50% overlap, splice found by correlation (coarse on every 8th sample, then exact)
static void wsola(float **lo, int C, long n, float **out, long outLen, Map &m, const std::vector<double> &snaps, float sr) {
	const int N = (int)(0.04 * sr) & ~15, Ho = N / 2, tol = (int)(0.012 * sr), D = 8;
	std::vector<float> w(N); for (int i = 0; i < N; i++) w[i] = 0.5f - 0.5f * std::cos(float(2 * M_PI * i / N));
	std::vector<float> mono(n); for (long i = 0; i < n; i++) { float s = 0; for (int c = 0; c < C; c++) s += lo[c][i]; mono[i] = s; }
	auto corr = [&](long a, long q, int step) { double cc = 0, e = 1e-12; for (int i = 0; i < Ho; i += step) { float x = mono[a + i], y = mono[q + i]; cc += x * y * w[i]; e += y * y * w[i]; } return cc / std::sqrt(e); };
	long prevP = -1; size_t si = 0;
	for (long o0 = -Ho; o0 < outLen; o0 += Ho) {
		long p = std::lround(m.inAt((double)(o0 + Ho)) - Ho);
		while (si < snaps.size() && snaps[si] < o0) si++;
		bool snap = si < snaps.size() && snaps[si] < o0 + N;
		long nat = prevP + Ho;
		if (prevP >= 0 && !snap && nat >= 0 && nat + Ho < n && std::abs(nat - p) > 0) {
			long lo0 = std::max(0L, p - tol), hi0 = std::min(n - Ho - 1, p + tol), bp = p; double best = -1e30;
			for (long q = lo0; q <= hi0; q += D) { double s = corr(nat, q, D); if (s > best) { best = s; bp = q; } }
			long c0 = std::max(lo0, bp - D), c1 = std::min(hi0, bp + D); best = -1e30;
			for (long q = c0; q <= c1; q++) { double s = corr(nat, q, 2); if (s > best) { best = s; p = q; } }
		}
		prevP = p;
		for (int c = 0; c < C; c++) { float *oc = out[c]; const float *ic = lo[c];
			for (int i = 0; i < N; i++) { long o = o0 + i, q = p + i; if (o < 0 || o >= outLen || q < 0 || q >= n) continue; oc[o] += w[i] * ic[q]; } }
	}
}
// whole render. in: planar (stride inStride, zeros after inLen), modified in place. out: planar, outLen each.
static int render(float *in, int C, int inLen, int inStride, float *out, int outLen, const double *map, int nMap, float sr) {
	std::vector<float *> ip(C), op(C); for (int c = 0; c < C; c++) { ip[c] = in + (size_t)c * inStride; op[c] = out + (size_t)c * outLen; }
	std::vector<float> mono(inLen), lom(inLen);
	for (long i = 0; i < inLen; i++) { float s = 0; for (int c = 0; c < C; c++) s += ip[c][i]; mono[i] = s / C; }
	lom = mono; zeroPhaseLP(lom.data(), inLen, 400, sr);
	std::vector<Onset> ons = detect(mono, lom, sr);
	int busy = 0; for (auto &o : ons) if (o.lowRise >= 6) busy++;
	// a busy bass line (2 or more bass attacks per second) that is slowed down. When speeding up, the splicer would have to drop
	// pieces of the short bass notes, which measured worse than Signalsmith with the bent map, so it stays off there.
	double inSpan = map[2 * (nMap - 1)] - map[0], outSpan = map[2 * (nMap - 1) + 1] - map[1];
	bool bassSplit = busy >= 2.0 * inLen / sr && busy >= 4 && outSpan > inSpan * 1.02;
	std::vector<double> snaps; Map m = bend(map, nMap, ons, sr, snaps);
	if (!bassSplit) { renderSS(ip.data(), C, inStride, op.data(), outLen, m, sr); return 1; }
	std::vector<std::vector<float>> lo(C); std::vector<float *> lp(C);
	for (int c = 0; c < C; c++) { lo[c].assign(ip[c], ip[c] + inLen); zeroPhaseLP(lo[c].data(), inLen, 400, sr); for (long i = 0; i < inLen; i++) ip[c][i] -= lo[c][i]; lp[c] = lo[c].data(); }
	renderSS(ip.data(), C, inStride, op.data(), outLen, m, sr);
	m.io = m.ii = 1; wsola(lp.data(), C, inLen, op.data(), outLen, m, snaps, sr);
	return 2;
}
}
