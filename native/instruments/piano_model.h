// The measured pianos behind the Piano ('pno'): three real instruments, taken apart by tools/piano-lab (fit.py, pack.py) and packed
// into tools/piano-lab/piano.pnm, which CMake compiles in as piano_builtin.inc.
//   Per measured key: every partial of the strings (its real frequency, its strength at eight blows from the softest to the
//   hardest) as one to four damped modes (offset in Hz, decay per second, amplitude and phase left and right: the unison strings'
//   beating and the two-stage decay are in them), the tones that are not partials (longitudinal and phantom partials, the open
//   treble strings: num 0), how the strings' sound rises, and the hammer's knock: the recording with all strings taken out, at two
//   strengths.
//   Then the mechanism's own sounds: 16 keys, two pedal-down and two pedal-up noises (stereo).
// Everything is read in place from the compiled-in words; nothing is allocated after pnm().
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>

namespace al {
namespace pnm {

#include "piano_builtin.inc"   // static const uint32_t kPnmWords[]; static const unsigned long kPnmBytes;

constexpr int kBlow = 8, kKnockRate = 32000;
constexpr double kBlowAt[kBlow] = {1, 3, 5, 7, 9, 11, 13, 16};   // the recordings' strengths, 1 (softest) to 16

struct Partial { float f; int num, nModes; float gain[kBlow]; int first; };   // gain in dB against the reference blow
struct Mode { float df, d, lr, li, rr, ri; };
// block floating point: 32 samples share a power of two; 8 bits a sample
struct Pcm {
    const int8_t *e = nullptr, *q = nullptr; int n = 0;
    float at(int i) const {
        if (i < 0 || i >= n) return 0.f;
        uint32_t u = (uint32_t)(127 + e[i >> 5]) << 23; float s; std::memcpy(&s, &u, 4); return q[i] * s;
    }
    float read(double pos) const {   // cubic (Hermite)
        const int i = (int)pos; const float t = (float)(pos - i), a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
        const float c1 = .5f * (c - a), c2 = a - 2.5f * b + 2 * c - .5f * d, c3 = .5f * (d - a) + 1.5f * (b - c);
        return ((c3 * t + c2) * t + c1) * t + b;
    }
};
struct Note {
    int key; float f1, B, delay, rise, knockRms[2], knockAt[2], knock[kBlow];
    std::vector<Partial> partials; std::vector<Mode> modes; Pcm k[2][2];
};
struct Piano { std::vector<Note> notes; };
struct Bank { std::vector<Piano> pianos; std::vector<Pcm> keys; Pcm pedal[4][2]; bool ok = false; };

class Reader {
public:
    Reader(const uint8_t* p, size_t n) : p_(p), e_(p + n) {}
    template <class T> T get() { T v{}; if (p_ + sizeof v <= e_) std::memcpy(&v, p_, sizeof v); else bad = true; p_ += sizeof v; return v; }
    Pcm pcm(int blocks) { Pcm r; if (blocks < 0 || p_ + (size_t)blocks * 33 > e_) { bad = true; return r; } r.e = (const int8_t*)p_; r.q = r.e + blocks; r.n = blocks * 32; p_ += (size_t)blocks * 33; return r; }
    bool bad = false;
private:
    const uint8_t *p_, *e_;
};

// read once, before any audio runs (the Piano's constructor)
inline const Bank& bank() {
    static const Bank b = [] {
        Bank k; Reader r((const uint8_t*)kPnmWords, kPnmBytes);
        if (r.get<uint32_t>() != 0x314D4E50u) return k;   // "PNM1"
        const int np = r.get<int32_t>();
        for (int a = 0; a < np && !r.bad; a++) {
            Piano P; const int nn = r.get<int32_t>(); r.get<int32_t>();
            for (int i = 0; i < nn && !r.bad; i++) {
                Note n; n.key = r.get<int32_t>(); n.f1 = r.get<float>(); n.B = r.get<float>(); n.delay = r.get<float>(); n.rise = r.get<float>();
                n.knockRms[0] = r.get<float>(); n.knockRms[1] = r.get<float>();
                const int npt = r.get<int32_t>(), nm = r.get<int32_t>();
                n.knockAt[0] = r.get<float>(); n.knockAt[1] = r.get<float>(); for (float& x : n.knock) x = r.get<float>();
                int first = 0;
                for (int j = 0; j < npt && !r.bad; j++) {
                    Partial p; p.f = r.get<float>(); p.num = r.get<uint16_t>(); p.nModes = r.get<uint16_t>(); for (float& x : p.gain) x = r.get<float>();
                    p.first = first; first += p.nModes; n.partials.push_back(p);
                }
                if (first != nm) r.bad = true;
                for (int j = 0; j < nm && !r.bad; j++) { Mode m; m.df = r.get<float>(); m.d = r.get<float>(); m.lr = r.get<float>(); m.li = r.get<float>(); m.rr = r.get<float>(); m.ri = r.get<float>(); n.modes.push_back(m); }
                const int blocks = kKnockRate * 26 / 100 / 32;
                for (auto& layer : n.k) for (Pcm& c : layer) c = r.pcm(blocks);
                P.notes.push_back(std::move(n));
            }
            k.pianos.push_back(std::move(P));
        }
        const int nz = r.get<int32_t>();
        for (int i = 0; i < nz - 8 && !r.bad; i++) { const int bl = r.get<int32_t>(); k.keys.push_back(r.pcm(bl)); }
        for (auto& p : k.pedal) for (Pcm& c : p) { const int bl = r.get<int32_t>(); c = r.pcm(bl); }
        k.ok = !r.bad && k.pianos.size() >= 3 && !k.keys.empty();
        for (const Piano& p : k.pianos) if (p.notes.empty()) k.ok = false;
        return k;
    }();
    return b;
}

}  // namespace pnm
}  // namespace al
