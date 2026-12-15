// Cortex's inference core (task CX-E1, 15 Dec 2026): dense layers and a GRU, header only, no runtime, no allocation after load.
// docs/cortex-plan.md section 1 (decision: our own core; RTNeural (BSD-3) was the reading reference, no code copied) and
// docs/cortex-dsp.md section 3 (the decoder's exact form).
//
// Why a hand SIMD kernel: the engine builds with -ffp-contract=off -fno-fast-math (everything rounds like JavaScript), so the
// compiler may not reorder a plain sum into vector lanes and a plain dot runs about 5x slower (measured in the plan). The
// kernel below writes the lanes out itself with intrinsics, which those flags do not touch, so the rest of the engine keeps
// its rule. Its summation order differs from the lab's (float64, numpy): docs/cortex-dsp.md section 5 states the tolerance.
//   arm64 (Apple Silicon, Windows on Arm): NEON, 2 x 4 lanes, fused multiply-add
//   x64: SSE2 (always there), and AVX2 + FMA when the CPU and the OS have them (checked once, cpuid + xgetbv)
//   anything else: plain C++
// Every matrix row is padded to a multiple of 8 floats and 32-byte aligned; the input vectors are padded with zeros the same
// way, so the kernel never needs a tail.
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <vector>

#if defined(__aarch64__) || defined(_M_ARM64)
#include <arm_neon.h>
#define CRX_NEON 1
#elif defined(__x86_64__) || defined(_M_X64) || defined(__i386__)
#include <immintrin.h>
#define CRX_X86 1
#if defined(_MSC_VER)
#include <intrin.h>
#endif
#endif

namespace al {
namespace crx {

constexpr int kPad = 8;
inline int padTo(int n) { return (n + kPad - 1) / kPad * kPad; }

// ---- the dot kernels (n: a multiple of 8; a, b: 16-byte aligned at least) ----
inline float dotScalar(const float* a, const float* b, int n) {
    float s[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    for (int i = 0; i < n; i += 8)
        for (int j = 0; j < 8; j++) s[j] += a[i + j] * b[i + j];
    return ((s[0] + s[4]) + (s[1] + s[5])) + ((s[2] + s[6]) + (s[3] + s[7]));
}

#if CRX_NEON
inline float dotSimd(const float* a, const float* b, int n) {
    float32x4_t s0 = vdupq_n_f32(0), s1 = vdupq_n_f32(0);
    for (int i = 0; i < n; i += 8) {
        s0 = vfmaq_f32(s0, vld1q_f32(a + i), vld1q_f32(b + i));
        s1 = vfmaq_f32(s1, vld1q_f32(a + i + 4), vld1q_f32(b + i + 4));
    }
    return vaddvq_f32(vaddq_f32(s0, s1));
}
using DotFn = float (*)(const float*, const float*, int);
inline DotFn dotFn() { return dotSimd; }
inline const char* kernelName() { return "neon"; }
#elif CRX_X86
inline float dotSse(const float* a, const float* b, int n) {
    __m128 s0 = _mm_setzero_ps(), s1 = _mm_setzero_ps();
    for (int i = 0; i < n; i += 8) {
        s0 = _mm_add_ps(s0, _mm_mul_ps(_mm_load_ps(a + i), _mm_load_ps(b + i)));
        s1 = _mm_add_ps(s1, _mm_mul_ps(_mm_load_ps(a + i + 4), _mm_load_ps(b + i + 4)));
    }
    alignas(16) float t[4]; _mm_store_ps(t, _mm_add_ps(s0, s1));
    return (t[0] + t[2]) + (t[1] + t[3]);
}
#if defined(__clang__) || defined(__GNUC__)
__attribute__((target("avx2,fma"))) inline float dotAvx2(const float* a, const float* b, int n) {
    __m256 s0 = _mm256_setzero_ps(), s1 = _mm256_setzero_ps();
    int i = 0;
    for (; i + 16 <= n; i += 16) {
        s0 = _mm256_fmadd_ps(_mm256_load_ps(a + i), _mm256_load_ps(b + i), s0);
        s1 = _mm256_fmadd_ps(_mm256_load_ps(a + i + 8), _mm256_load_ps(b + i + 8), s1);
    }
    if (i < n) s0 = _mm256_fmadd_ps(_mm256_load_ps(a + i), _mm256_load_ps(b + i), s0);
    __m256 s = _mm256_add_ps(s0, s1);
    __m128 q = _mm_add_ps(_mm256_castps256_ps128(s), _mm256_extractf128_ps(s, 1));
    alignas(16) float t[4]; _mm_store_ps(t, q);
    return (t[0] + t[2]) + (t[1] + t[3]);
}
inline bool cpuAvx2Fma() {
    unsigned a, b, c, d;
#if defined(_MSC_VER)
    int r[4]; __cpuidex(r, 1, 0); a = r[0]; b = r[1]; c = r[2]; d = r[3];
#else
    __asm__ __volatile__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(1), "c"(0));
#endif
    const bool osx = (c >> 27) & 1, avx = (c >> 28) & 1, fma = (c >> 12) & 1;
    if (!(osx && avx && fma)) return false;
    unsigned lo, hi;
    __asm__ __volatile__("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
    (void)hi;
    if ((lo & 6) != 6) return false;   // the OS saves the YMM registers
#if defined(_MSC_VER)
    __cpuidex(r, 7, 0); b = r[1];
#else
    __asm__ __volatile__("cpuid" : "=a"(a), "=b"(b), "=c"(c), "=d"(d) : "a"(7), "c"(0));
#endif
    return (b >> 5) & 1;
}
#else
inline bool cpuAvx2Fma() { return false; }
inline float dotAvx2(const float* a, const float* b, int n) { return dotSse(a, b, n); }
#endif
using DotFn = float (*)(const float*, const float*, int);
inline DotFn dotFn() {
    static const DotFn f = (std::getenv("AL_CRX_SSE") == nullptr && cpuAvx2Fma()) ? dotAvx2 : dotSse;   // AL_CRX_SSE=1: the SSE path (checks)
    return f;
}
inline const char* kernelName() { return dotFn() == dotSse ? "sse2" : "avx2+fma"; }
#else
using DotFn = float (*)(const float*, const float*, int);
inline DotFn dotFn() { return dotScalar; }
inline const char* kernelName() { return "scalar"; }
#endif

// ---- 32-byte aligned float storage (made on the control side) ----
struct Buf {
    std::vector<float> raw; float* p = nullptr; int n = 0;
    void make(int count) {
        n = count; raw.assign((size_t)count + 8, 0.f);
        uintptr_t u = reinterpret_cast<uintptr_t>(raw.data()); u = (u + 31) & ~(uintptr_t)31;
        p = reinterpret_cast<float*>(u);
    }
};

// a row-major matrix, rows padded to `stride` floats (zeros in the padding)
struct Mat {
    int rows = 0, cols = 0, stride = 0; Buf w;
    void make(int r, int c, const float* src) {   // src: r x c, row-major, unpadded
        rows = r; cols = c; stride = padTo(c); w.make(r * stride);
        for (int i = 0; i < r; i++) std::memcpy(w.p + (size_t)i * stride, src + (size_t)i * c, sizeof(float) * (size_t)c);
    }
    // y[i] = W[i] . x + b[i]; x padded to stride with zeros
    void apply(const float* x, const float* b, float* y) const {
        const DotFn d = dotFn();
        for (int i = 0; i < rows; i++) y[i] = d(w.p + (size_t)i * stride, x, stride) + (b ? b[i] : 0.f);
    }
};

inline float sigm(float v) { return 1.f / (1.f + std::exp(-v)); }

// The decoder of docs/cortex-dsp.md section 3: GRU (gates r, z, n as PyTorch) -> dense 1 (ReLU, on [h', x]) -> dense 2.
// One frame per call. Scratch lives in the caller (one per instrument: frames are computed one after another).
struct Decoder {
    int H = 0, I = 5, O = 0;
    Mat wih, whh, d1, d2;
    Buf bih, bhh, b1, b2;
    struct Scratch {
        Buf gi, gh, cat, a;   // 3H, 3H, pad(H + I), pad(H)
        void make(int H, int I) { gi.make(3 * H); gh.make(3 * H); cat.make(padTo(H + I)); a.make(padTo(H)); }
    };
    // h: H floats (the voice's state, padded to pad(H) with zeros), x: I inputs, raw: O outputs, act: H (may be null)
    void step(float* h, const float* x, float* raw, float* act, Scratch& s) const {
        float* xin = s.cat.p + H;                       // the inputs sit after h' in cat; wih reads them from there
        for (int i = 0; i < I; i++) xin[i] = x[i];
        // gi = W_ih x + b_ih: x is short (5): plain loop, padded rows unused
        for (int r = 0; r < 3 * H; r++) {
            const float* w = wih.w.p + (size_t)r * wih.stride; float v = bih.p[r];
            for (int i = 0; i < I; i++) v += w[i] * xin[i];
            s.gi.p[r] = v;
        }
        whh.apply(h, bhh.p, s.gh.p);
        float* gi = s.gi.p; float* gh = s.gh.p;
        for (int j = 0; j < H; j++) {
            const float r = sigm(gi[j] + gh[j]);
            const float z = sigm(gi[H + j] + gh[H + j]);
            const float n = std::tanh(gi[2 * H + j] + r * gh[2 * H + j]);
            const float hn = (1.f - z) * n + z * h[j];
            h[j] = hn; s.cat.p[j] = hn;
        }
        d1.apply(s.cat.p, b1.p, s.a.p);
        for (int j = 0; j < H; j++) if (s.a.p[j] < 0) s.a.p[j] = 0;
        if (act) std::memcpy(act, s.a.p, sizeof(float) * (size_t)H);
        d2.apply(s.a.p, b2.p, raw);
    }
};

}  // namespace crx
}  // namespace al
