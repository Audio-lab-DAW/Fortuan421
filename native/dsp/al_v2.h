// Two doubles side by side (24 Dec 2026): one SSE2 or NEON register, so a bank of filters or a stereo pair takes half the
// steps. The compiler's own vector type, no intrinsics: every operation gives the bits the same operation on two plain
// doubles gives, on every platform. For the audio thread; header only.
#pragma once
#include <cstring>

namespace al {
namespace dsp {

#define AL_V2 static inline __attribute__((always_inline))
typedef double V2 __attribute__((vector_size(16)));
typedef long long M2 __attribute__((vector_size(16)));   // what a comparison gives: all bits set where it is true
typedef float F2 __attribute__((vector_size(8)));

AL_V2 V2 v2(double x) { return V2{x, x}; }
AL_V2 V2 v2(double a, double b) { return V2{a, b}; }
AL_V2 V2 ld2(const double* p) { V2 v; std::memcpy(&v, p, 16); return v; }
AL_V2 void st2(double* p, V2 v) { std::memcpy(p, &v, 16); }
AL_V2 V2 ld2f(const float* p) { F2 f; std::memcpy(&f, p, 8); return __builtin_convertvector(f, V2); }
AL_V2 void st2f(float* p, V2 v) { const F2 f = __builtin_convertvector(v, F2); std::memcpy(p, &f, 8); }
AL_V2 M2 gt2(V2 a, V2 b) { return (M2)(a > b); }
AL_V2 M2 lt2(V2 a, V2 b) { return (M2)(a < b); }
AL_V2 M2 ge2(V2 a, V2 b) { return (M2)(a >= b); }
AL_V2 M2 ne2(V2 a, V2 b) { return (M2)(a != b); }
AL_V2 V2 sel2(M2 m, V2 a, V2 b) { return (V2)(((M2)a & m) | ((M2)b & ~m)); }   // a where m, else b
AL_V2 V2 only2(M2 m, V2 a) { return (V2)((M2)a & m); }                          // a where m, else 0
AL_V2 V2 abs2(V2 a) { return (V2)((M2)a & M2{0x7fffffffffffffffLL, 0x7fffffffffffffffLL}); }
AL_V2 bool any2(M2 m) { return (m[0] | m[1]) != 0; }

}  // namespace dsp
}  // namespace al
