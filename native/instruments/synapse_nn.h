// Synapse's network as a stream (task RV-E1, 19 Dec 2026): the causal autoencoder of tools/synapse-lab/snps_model.py, run
// one input sample at a time with no look-ahead. Exact form: docs/synapse-dsp.md. Reuses Cortex's dot kernel and aligned
// storage (crx_nn.h) and its .cortex container (cortex_model.h); nothing here allocates after load.
//
//   48 kHz in -> PQMF analysis (16 bands x 128 taps, one band frame per 16 samples) -> encoder (causal convs, strided convs
//   r = 2, 2, 4) -> one latent frame per 256 samples -> PCA controls (Shape 1-4, Width) -> decoder (causal transposed convs
//   r = 4, 2, 2) -> 16 band frames -> wave x amplitude + noise -> PQMF synthesis -> 256 samples.
// A latent frame is complete 240 samples after its block began, so the device plays its output 240 samples late; with the
// two PQMF filters (127 samples) the sound sits 367 samples (7.6 ms at 48 kHz) behind the input: latency() for delay
// compensation.
#pragma once
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "crx_nn.h"
#include "cortex_model.h"

namespace al {
namespace snps {

using crx::Buf;
using crx::padTo;
constexpr int kM = 16, kTaps = 128, kR = 256, kNR = 3;
constexpr int kRatios[kNR] = {2, 2, 4};
constexpr int kMaxZ = 16, kMaxC = 256;
constexpr float kSlope = 0.2f;
constexpr int kLatency = 240 + 127;   // samples at the model's rate (48 kHz); see the top of this file
// the built-in models (CMake makes synapse_builtin.inc at configure time from tools/synapse-lab/models; only synapse.cpp
// includes it, so every user of this header sees the same table); the list ends with an entry whose id is null
struct SnpsBuiltinEntry { const char* id; const uint32_t* words; unsigned long bytes; };
const SnpsBuiltinEntry* builtinTable();

inline float lrelu(float v) { return v < 0 ? v * kSlope : v; }

// A causal conv as one dot per output: W packed [cout][K * cinPad] (taps oldest first), input = the K frames it reads,
// gathered oldest first into one padded vector.
struct Conv {
    int cin = 0, cout = 0, K = 1, dil = 1, cp = 0; Buf W, b;
    bool make(const crx::Container& c, const std::string& name, int ci, int co, int k, int d, std::string& err) {
        cin = ci; cout = co; K = k; dil = d; cp = padTo(ci);
        const crx::Tensor* w = c.get(name + ".weight", {co, ci, k}); const crx::Tensor* bb = c.get(name + ".bias", {co});
        if (!w || !bb) { err = "tensor " + name + " missing or misshapen"; return false; }
        W.make(co * K * cp); b.make(padTo(co));
        for (int o = 0; o < co; o++) for (int t = 0; t < k; t++) for (int i = 0; i < ci; i++)
            W.p[(size_t)o * K * cp + (size_t)t * cp + i] = w->p[((size_t)o * ci + i) * k + t];
        for (int o = 0; o < co; o++) b.p[o] = bb->p[o];
        return true;
    }
    void apply(const float* x, float* y, int rows = -1) const {   // x: K * cp floats
        const crx::DotFn d = crx::dotFn(); const int n = K * cp, R = rows < 0 ? cout : rows;
        for (int o = 0; o < R; o++) y[o] = d(W.p + (size_t)o * n, x, n) + b.p[o];
    }
};

// Causal upsampling (ConvTranspose1d, kernel 2r, stride r, the first T*r outputs): output phase p of block j reads
// [x_j ; x_(j-1)]; W packed [p][cout][2 * cinPad].
struct Up {
    int cin = 0, cout = 0, r = 1, cp = 0; Buf W, b;
    bool make(const crx::Container& c, const std::string& name, int ci, int co, int rr, std::string& err) {
        cin = ci; cout = co; r = rr; cp = padTo(ci);
        const crx::Tensor* w = c.get(name + ".weight", {ci, co, 2 * rr}); const crx::Tensor* bb = c.get(name + ".bias", {co});
        if (!w || !bb) { err = "tensor " + name + " missing or misshapen"; return false; }
        W.make(r * co * 2 * cp); b.make(padTo(co));
        for (int p = 0; p < r; p++) for (int o = 0; o < co; o++) for (int i = 0; i < ci; i++) {
            float* row = W.p + ((size_t)p * co + o) * 2 * cp;
            row[i] = w->p[((size_t)i * co + o) * 2 * rr + p];
            row[cp + i] = w->p[((size_t)i * co + o) * 2 * rr + p + rr];
        }
        for (int o = 0; o < co; o++) b.p[o] = bb->p[o];
        return true;
    }
    void apply(int p, const float* x2, float* y) const {   // x2: [x_j ; x_(j-1)], 2 * cp floats
        const crx::DotFn d = crx::dotFn(); const int n = 2 * cp;
        for (int o = 0; o < cout; o++) y[o] = d(W.p + ((size_t)p * cout + o) * n, x2, n) + b.p[o];
    }
};

struct ResW { Conv a, b; };

struct Model {
    std::string id, name, arch; bool light = false;
    int z = 8, ch[4] = {};
    Buf ana, syn;                 // ana: [k][128] (x newest first); syn: [p][128] ([d][k], 16 x s_k[16 d + p])
    Conv e0, eo, d0, head;        // head: wave, amp, noise rows stacked (3 x 16)
    ResW er[kNR], dr[kNR];
    Conv down[kNR]; Up up[kNR];
    float pmean[kMaxZ] = {}, pU[kMaxZ * kMaxZ] = {}, pstd[kMaxZ] = {};   // PCA: z' = U^T (mu - mean) / std
    float noiseBias = -5.f;
};

inline std::shared_ptr<Model> parseModel(const uint8_t* p, size_t n, std::string& err) {
    crx::Container c; if (!c.parse(p, n, err)) return nullptr;
    auto m = std::make_shared<Model>();
    m->arch = c.h["arch"].str(); m->name = c.h["name"].str();
    if (m->arch != "snps-v1") { err = "not a Synapse model (arch '" + m->arch + "')"; return nullptr; }
    m->light = c.h["size"].str() == "light";
    m->z = (int)c.h["z"].num(0);
    for (int i = 0; i < 4; i++) m->ch[i] = (int)c.h["ch"].a.size() > i ? (int)c.h["ch"].a[i].num(0) : 0;
    if (m->z < 1 || m->z > kMaxZ || m->z % 8) { err = "latent size"; return nullptr; }
    for (int i = 0; i < 4; i++) if (m->ch[i] < 8 || m->ch[i] > kMaxC || m->ch[i] % 8) { err = "channel sizes"; return nullptr; }
    const int* ch = m->ch; const int z = m->z;
    const crx::Tensor* A = c.get("pq.ana", {kM, kTaps}); const crx::Tensor* S = c.get("pq.syn", {kM, kTaps});
    if (!A || !S) { err = "PQMF tensors missing"; return nullptr; }
    m->ana.make(kM * kTaps); m->syn.make(kM * kTaps);
    for (int k = 0; k < kM; k++) for (int t = 0; t < kTaps; t++) m->ana.p[k * kTaps + t] = A->p[k * kTaps + t];   // a_k[m], m = 0..127
    for (int p = 0; p < kM; p++) for (int d = 0; d < 8; d++) for (int k = 0; k < kM; k++)
        m->syn.p[p * kTaps + d * kM + k] = (float)kM * S->p[k * kTaps + kM * d + p];
    bool ok = m->e0.make(c, "enc.0", kM, ch[0], 7, 1, err);
    for (int i = 0; ok && i < kNR; i++) {
        const std::string r = "enc." + std::to_string(1 + 3 * i);
        ok = m->er[i].a.make(c, r + ".a", ch[i], ch[i], 3, 1, err) && m->er[i].b.make(c, r + ".b", ch[i], ch[i], 3, 3, err) &&
             m->down[i].make(c, "enc." + std::to_string(3 + 3 * i), ch[i], ch[i + 1], 2 * kRatios[i], 1, err);
    }
    ok = ok && m->eo.make(c, "enc.11", ch[3], 2 * z, 3, 1, err) && m->d0.make(c, "dec.0", z, ch[3], 3, 1, err);
    for (int s = 0; ok && s < kNR; s++) {   // decoder stages in order: i = 2, 1, 0
        const int i = kNR - 1 - s;
        ok = m->up[i].make(c, "dec." + std::to_string(2 + 3 * s), ch[i + 1], ch[i], kRatios[i], err) &&
             m->dr[i].a.make(c, "dec." + std::to_string(3 + 3 * s) + ".a", ch[i], ch[i], 3, 1, err) &&
             m->dr[i].b.make(c, "dec." + std::to_string(3 + 3 * s) + ".b", ch[i], ch[i], 3, 3, err);
    }
    if (!ok) return nullptr;
    {   // the three heads as one conv of 48 rows
        const crx::Tensor* w[3] = {c.get("wave.weight", {kM, ch[0], 3}), c.get("amp.weight", {kM, ch[0], 3}), c.get("noise.weight", {kM, ch[0], 3})};
        const crx::Tensor* b[3] = {c.get("wave.bias", {kM}), c.get("amp.bias", {kM}), c.get("noise.bias", {kM})};
        for (int h = 0; h < 3; h++) if (!w[h] || !b[h]) { err = "head tensors missing"; return nullptr; }
        Conv& H = m->head; H.cin = ch[0]; H.cout = 3 * kM; H.K = 3; H.dil = 1; H.cp = padTo(ch[0]);
        H.W.make(H.cout * 3 * H.cp); H.b.make(H.cout);
        for (int h = 0; h < 3; h++) for (int o = 0; o < kM; o++) {
            for (int t = 0; t < 3; t++) for (int i = 0; i < ch[0]; i++)
                H.W.p[(size_t)(h * kM + o) * 3 * H.cp + (size_t)t * H.cp + i] = w[h]->p[((size_t)o * ch[0] + i) * 3 + t];
            H.b.p[h * kM + o] = b[h]->p[o];
        }
    }
    const crx::Tensor* pm = c.get("pca.mean", {z}); const crx::Tensor* pu = c.get("pca.U", {z, z}); const crx::Tensor* ps = c.get("pca.std", {z});
    if (!pm || !pu || !ps) { err = "PCA tensors missing"; return nullptr; }
    for (int i = 0; i < z; i++) { m->pmean[i] = pm->p[i]; m->pstd[i] = std::max(1e-4f, ps->p[i]); }
    for (int i = 0; i < z * z; i++) m->pU[i] = pu->p[i];   // U[row i][comp j] = pU[i * z + j]
    m->noiseBias = (float)c.h["noise_bias"].num(-5);
    return m;
}

// ---- the model store (control side), like Cortex's: built-in ids from synapse_builtin.inc, a path, or AL_SYNAPSE_DIR ----

inline const SnpsBuiltinEntry* builtin(const std::string& id) {
    for (const SnpsBuiltinEntry* e = builtinTable(); e->id; e++) if (id == e->id) return e;
    return nullptr;
}
inline std::shared_ptr<const Model> model(const std::string& nameIn, std::string& err) {
    static std::mutex mu; static std::map<std::string, std::shared_ptr<const Model>> store;
    std::lock_guard<std::mutex> l(mu);
    if (nameIn.empty() || nameIn == "none") { err.clear(); return nullptr; }
    std::string name = nameIn;
    const bool isPath = name.find('/') != std::string::npos || name.find('\\') != std::string::npos ||
                        (name.size() > 7 && name.compare(name.size() - 7, 7, ".cortex") == 0);
#if defined(__APPLE__) && defined(__x86_64__)
    if (!isPath && name.find("-light") == std::string::npos && builtin(name + "-light") && !std::getenv("AL_SNPS_FULL")) name += "-light";
#endif
    auto it = store.find(name); if (it != store.end()) { err.clear(); return it->second; }
    std::shared_ptr<Model> m;
    if (const SnpsBuiltinEntry* b = isPath ? nullptr : builtin(name)) {
        m = parseModel(reinterpret_cast<const uint8_t*>(b->words), (size_t)b->bytes, err);
    } else {
        std::string path = name;
        if (!isPath) { const char* d = std::getenv("AL_SYNAPSE_DIR"); if (!d) { err = "no model '" + name + "' in this engine"; return nullptr; } path = std::string(d) + "/" + name + ".cortex"; }
        std::vector<uint8_t> bytes; if (!crx::readFileBytes(path, bytes)) { err = "cannot read " + path; return nullptr; }
        m = parseModel(bytes.data(), bytes.size(), err);
    }
    if (!m) return nullptr;
    m->id = name; err.clear(); store[name] = m;
    return m;
}

// ---- a frame history for one causal conv: the last (K - 1) * dil + 1 frames of C channels ----
struct Hist {
    int n = 0, cp = 0, top = 0; Buf f;
    void make(int frames, int C) { n = frames; cp = padTo(C); f.make(n * cp); top = 0; }
    void clear() { if (f.p) std::memset(f.p, 0, sizeof(float) * (size_t)n * cp); top = 0; }
    float* push() { top = (top + 1) % n; return f.p + (size_t)top * cp; }   // the newest frame's slot (fill cin values)
    // gather K frames, dil apart, oldest first, ending at the newest
    void gather(int K, int dil, float* dst) const {
        for (int k = 0; k < K; k++) {
            int i = top - (K - 1 - k) * dil; i %= n; if (i < 0) i += n;
            std::memcpy(dst + (size_t)k * cp, f.p + (size_t)i * cp, sizeof(float) * (size_t)cp);
        }
    }
};

// The per-instance stream state. make() on the control side for a model; step() on the audio thread.
struct Controls { float shape[4] = {0, 0, 0, 0}; float width = 1.f; float noise = 1.f; };

struct Stream {
    const Model* M = nullptr;
    Buf xin;                          // the last 128 input samples, newest first (+16 to shift in)
    int inPhase = 0;                  // samples into the current band frame group
    Hist he0, her[kNR][2], hdown[kNR], heo, hd0, hdr[kNR][2], hhead;
    Buf upPrev[kNR], upX[kNR];        // the upsamplers' [x_j ; x_(j-1)]
    int cnt[kNR] = {};                // frames seen at each encoder stage's input rate
    Buf g, t1, t2, t3;                // scratch: gathered input, outputs
    Buf hb;                           // synthesis history: last 8 band frames, [d][k], d = 0 newest
    float zRaw[kMaxZ] = {}, zPca[kMaxZ] = {};
    float bandLv[kM] = {};            // decoder band magnitudes of the last block (report)
    uint32_t rng = 0x5EA5E421u;
    float out[kR];                    // the newest block of 256 output samples
    bool fresh = false;               // a new block is in out[]

    void make(const Model* m) {
        M = m; if (!m) return;
        const int* ch = m->ch;
        xin.make(kTaps + kM);
        he0.make(7, kM);
        for (int i = 0; i < kNR; i++) {
            her[i][0].make(3, ch[i]); her[i][1].make(7, ch[i]); hdown[i].make(2 * kRatios[i], ch[i]);
            hdr[i][0].make(3, ch[i]); hdr[i][1].make(7, ch[i]);
            upPrev[i].make(padTo(ch[i + 1])); upX[i].make(2 * padTo(ch[i + 1]));
        }
        heo.make(3, ch[3]); hd0.make(3, m->z); hhead.make(3, ch[0]);
        int big = 7 * padTo(kM); for (int i = 0; i < 4; i++) big = std::max(big, 7 * padTo(ch[i]));
        g.make(std::max(big, 8 * padTo(ch[3]))); t1.make(kMaxC + 64); t2.make(kMaxC + 64); t3.make(kMaxC + 64);
        hb.make(8 * kM);
        reset();
    }
    void reset() {
        if (!M) return;
        std::memset(xin.p, 0, sizeof(float) * (size_t)xin.n); inPhase = 0;
        he0.clear(); heo.clear(); hd0.clear(); hhead.clear();
        for (int i = 0; i < kNR; i++) { her[i][0].clear(); her[i][1].clear(); hdown[i].clear(); hdr[i][0].clear(); hdr[i][1].clear();
            std::memset(upPrev[i].p, 0, sizeof(float) * (size_t)upPrev[i].n); cnt[i] = 0; }
        std::memset(hb.p, 0, sizeof(float) * (size_t)hb.n); rng = 0x5EA5E421u; fresh = false;
    }
    float noise1() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) * (1.f / 8388608.f) - 1.f; }   // [-1, 1)

    // a residual block on frame x (C values) through histories h[0] (k3 d1) and h[1] (k3 d3); result in x
    void res(const ResW& r, Hist* h, float* x) {
        const int C = r.a.cin;
        float* s = h[0].push(); for (int i = 0; i < C; i++) s[i] = lrelu(x[i]);
        h[0].gather(3, 1, g.p); r.a.apply(g.p, t2.p);
        s = h[1].push(); for (int i = 0; i < C; i++) s[i] = lrelu(t2.p[i]);
        h[1].gather(3, 3, g.p); r.b.apply(g.p, t2.p);
        for (int i = 0; i < C; i++) x[i] += t2.p[i];
    }

    // encoder from stage i on, with frame x (ch[i] values, already through stage i's residual input conv chain)
    bool encStage(int i, float* x) {   // returns true when a latent frame is complete (in zRaw)
        res(M->er[i], her[i], x);
        float* s = hdown[i].push(); for (int c = 0; c < M->ch[i]; c++) s[c] = lrelu(x[c]);
        const int r = kRatios[i]; const bool fire = cnt[i] % r == r - 1; cnt[i]++;
        if (!fire) return false;
        hdown[i].gather(2 * r, 1, g.p);
        float y[kMaxC]; M->down[i].apply(g.p, y);
        if (i + 1 < kNR) return encStage(i + 1, y);
        s = heo.push(); for (int c = 0; c < M->ch[3]; c++) s[c] = lrelu(y[c]);
        heo.gather(3, 1, g.p); M->eo.apply(g.p, zRaw, M->z);   // only the mean rows
        return true;
    }

    // PCA controls, then the decoder for one latent frame -> 16 band frames -> 256 samples in out[]
    void decode(const Controls& k) {
        const int z = M->z;
        for (int j = 0; j < z; j++) {   // z'_j = sum_i U[i][j] (mu_i - mean_i) / std_j
            float v = 0; for (int i = 0; i < z; i++) v += M->pU[i * z + j] * (zRaw[i] - M->pmean[i]);
            zPca[j] = v / M->pstd[j];
        }
        float zc[kMaxZ], zd[kMaxZ];
        for (int j = 0; j < z; j++) zc[j] = zPca[j] * k.width + (j < 4 ? k.shape[j] : 0.f);
        for (int i = 0; i < z; i++) { float v = M->pmean[i]; for (int j = 0; j < z; j++) v += M->pU[i * z + j] * M->pstd[j] * zc[j]; zd[i] = v; }
        float* s = hd0.push(); for (int i = 0; i < z; i++) s[i] = zd[i];
        hd0.gather(3, 1, g.p);
        float y[kMaxC]; M->d0.apply(g.p, y);
        for (int b = 0; b < kM; b++) bandLv[b] = 0;
        int ob = 0; decStage(kNR - 1, y, k, ob);
        for (int b = 0; b < kM; b++) bandLv[b] = std::sqrt(bandLv[b] / kM);
        fresh = true;
    }
    void decStage(int i, const float* x, const Controls& k, int& ob) {
        const int ci = M->ch[i + 1], C = M->ch[i], cp = padTo(ci);
        float* X = upX[i].p;
        for (int c = 0; c < ci; c++) X[c] = lrelu(x[c]);
        for (int c = ci; c < cp; c++) X[c] = 0;
        std::memcpy(X + cp, upPrev[i].p, sizeof(float) * (size_t)cp);
        std::memcpy(upPrev[i].p, X, sizeof(float) * (size_t)cp);
        for (int p = 0; p < kRatios[i]; p++) {
            float y[kMaxC]; M->up[i].apply(p, X, y);
            res(M->dr[i], hdr[i], y);
            (void)C;
            if (i > 0) { decStage(i - 1, y, k, ob); continue; }
            float* s = hhead.push(); for (int c = 0; c < M->ch[0]; c++) s[c] = lrelu(y[c]);
            hhead.gather(3, 1, g.p);
            float h[3 * kM]; M->head.apply(g.p, h);
            // synthesis history shift, then this band frame at d = 0
            std::memmove(hb.p + kM, hb.p, sizeof(float) * 7 * kM);
            for (int b = 0; b < kM; b++) {
                const float w = std::tanh(h[b]) * crx::sigm(h[kM + b]);
                const float nv = h[2 * kM + b] + M->noiseBias;
                const float ng = (nv > 20.f ? nv : std::log1p(std::exp(nv))) * k.noise;
                const float v = w + ng * noise1();
                hb.p[b] = v; bandLv[b] += v * v;
            }
            const crx::DotFn d = crx::dotFn();
            for (int q = 0; q < kM; q++) out[ob * kM + q] = d(M->syn.p + q * kTaps, hb.p, kTaps);
            ob++;
        }
    }

    // one input sample; returns true when a new block of 256 is ready in out[]
    bool push(float x) {
        std::memmove(xin.p + 1, xin.p, sizeof(float) * (kTaps - 1)); xin.p[0] = x;   // newest first
        const bool frame = inPhase == 0; inPhase = (inPhase + 1) % kM;
        if (!frame) return false;   // band frame j reads x[16 j - m], m = 0..127: it is due on the group's first sample
        const crx::DotFn d = crx::dotFn();
        float* s = he0.push(); for (int k = 0; k < kM; k++) s[k] = d(M->ana.p + k * kTaps, xin.p, kTaps);
        he0.gather(7, 1, g.p);
        float y[kMaxC]; M->e0.apply(g.p, y);
        return encStage(0, y);
    }
};

}  // namespace snps
}  // namespace al
