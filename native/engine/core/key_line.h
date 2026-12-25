// The notes the song allows at a beat, as model/scene.h (keystoneKey) hands them to a device: "kp", 12 bits (bit i = pitch class i),
// and "tl", a flat list [beat, bits, beat, bits, ...] from the chord lane or a MIDI track. Used by Tide and Tide Notes.
#pragma once
#include <algorithm>
#include <cmath>
#include "params.h"

namespace al {

struct KeyLine {
    static constexpr int kMax = 1024;
    int key = 4095, n = 0;
    void read(const Params& p) {
        const double k = Params::toNumber(p.at("kp")); key = std::isfinite(k) ? (int)k & 4095 : 0; if (!key) key = 4095;
        const JValue& v = p.at("tl"); n = 0;
        if (v.t != JValue::Array) return;
        const int m = std::min(kMax, (int)(v.a.size() / 2));
        for (int i = 0; i < m; i++) {
            const double b = Params::toNumber(v.a[(size_t)(2 * i)]), q = Params::toNumber(v.a[(size_t)(2 * i + 1)]);
            beat[i] = std::isfinite(b) ? b : 0; bits[i] = std::isfinite(q) ? (int)q & 4095 : 0;
        }
        n = m;
    }
    // the chord at this beat; a gap keeps the last one; before the first, or with no list, the key
    int at(double b) const {
        int i = (int)(std::upper_bound(beat, beat + n, b) - beat) - 1;
        for (; i >= 0; i--) if (bits[i]) return bits[i];
        return key;
    }
 private:
    double beat[kMax]; int bits[kMax];
};

}  // namespace al
