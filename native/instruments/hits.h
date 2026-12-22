// Playing pre-rendered hits (task NB2): the Kick's hit and the Drum kit's kick pads. A hit is rendered once per
// setting (off the audio thread when the settings come as a whole, see Kick::setJson) and played back at every
// note; a new hit chokes the one before it with a 4 ms fade, as the app's kickPlay does.
#pragma once
#include <memory>
#include <vector>
#include "../engine/core/inst_kick.h"   // the Kick's settings (task NB-N3j's first port stays for alnodes)
#include "kick_hit.h"                   // the hit itself, second version (SND-8a and 8b: 4x, ADAA drive, zap, drawn curves)

namespace al {
namespace inst {

using Hit = std::shared_ptr<const std::vector<float>>;

inline Hit renderKickHit(const kick::KickParams& k, double sr, double tr) {
    kick2::Params q;
    q.tune = k.tune; q.start = k.start; q.sweep = k.sweep; q.bend = k.bend; q.len = k.len; q.tail = k.tail;
    q.click = k.click; q.drive = k.drive; q.ctype = k.ctype; q.pc = k.pc; q.ac = k.ac;
    return std::make_shared<const std::vector<float>>(kick2::render(q, sr, tr));
}

// task NB (SND-8b): a drawn curve from the project ([[x, y], ...]); an empty one when it is missing or too short
template <class J>
inline std::vector<std::pair<double, double>> curveFrom(const J& v) {
    std::vector<std::pair<double, double>> c;
    if (v.t != J::Array) return c;
    for (auto& e : v.a) {
        if (e.t != J::Array || e.a.size() < 2 || e.a[0].t != J::Number || e.a[1].t != J::Number) return {};
        if (!c.empty() && e.a[0].n < c.back().first) return {};
        c.push_back({e.a[0].n, e.a[1].n});
    }
    if (c.size() < 2) c.clear();
    return c;
}

struct HitPlayer {
    struct V { Hit buf; size_t pos = 0; double gl = 0, gr = 0; int fade = 0, fadeN = 0, fin = 0, finN = 0; bool on = false; int tag = -1; };   // tag: who started it (the Drum kit's pad)
    static constexpr int kVoices = 4;
    V v[kVoices];
    void clear() { for (V& x : v) { x.on = false; x.buf.reset(); } }
    // start a hit; the ones still sounding fade out in `chokeFrames`
    void start(const Hit& h, double gl, double gr, int chokeFrames, int tag = -1) {
        if (!h || h->empty()) return;
        V* slot = nullptr;
        for (V& x : v) {
            if (x.on && x.fade == 0) { x.fade = std::max(1, chokeFrames); x.fadeN = x.fade; }
            if (!x.on && !slot) slot = &x;
        }
        if (!slot) {   // all busy: take the one nearest its end
            slot = &v[0];
            for (V& x : v) if (x.fade && x.fade < slot->fade) slot = &x;
        }
        slot->buf = h; slot->pos = 0; slot->gl = gl; slot->gr = gr; slot->fade = 0; slot->fin = 0; slot->on = true; slot->tag = tag;
    }
    // task NB (H20): a setting moved while a hit sounds: each sounding hit goes on in the new hit `h` from the same
    // place, crossfaded in `xf` frames (no click). False when nothing sounded.
    bool morph(const Hit& h, int xf) {
        if (!h || h->empty()) return false;
        bool any = false;
        xf = std::max(1, xf);
        for (V& x : v) {
            if (!x.on || x.fade || x.buf == h) continue;
            V* slot = nullptr;
            for (V& y : v) if (!y.on) { slot = &y; break; }
            if (!slot) continue;   // all four busy (fast retriggers): this one keeps its hit
            *slot = V(); slot->buf = h; slot->pos = x.pos; slot->gl = x.gl; slot->gr = x.gr; slot->fin = slot->finN = xf; slot->on = slot->pos < h->size();
            x.fade = x.fadeN = xf;
            any = true;
        }
        return any;
    }
    bool active() const { for (const V& x : v) if (x.on) return true; return false; }
    // adds into L and R
    void add(float* L, float* R, int n) {
        for (V& x : v) {
            if (!x.on) continue;
            const std::vector<float>& b = *x.buf;
            for (int i = 0; i < n; i++) {
                if (x.pos >= b.size()) { x.on = false; break; }
                double s = b[x.pos++];
                if (x.fin) { s *= 1.0 - (double)x.fin / (double)x.finN; x.fin--; }
                if (x.fade) {
                    s *= (double)x.fade / (double)x.fadeN;
                    if (--x.fade == 0) { x.on = false; break; }
                }
                L[i] += (float)(s * x.gl); R[i] += (float)(s * x.gr);
            }
            if (!x.on) x.buf.reset();
        }
    }
};

}  // namespace inst
}  // namespace al
