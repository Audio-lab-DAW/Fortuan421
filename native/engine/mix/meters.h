// task NB, meters from the native engine (the user, 30 Nov 17:51: "with the native engine on, all level and analysis
// displays are empty"). The engine measures; the page draws with its own meter code (page-nb.js swaps the data source).
//
// The device's thread only adds into plain per-node accumulators (BusNode::mt*) and copies the master's samples into a
// ring (Eng::mr*); it never waits or allocates. Everything here runs on the meter thread (engine_main.cpp, ~60 times
// a second): the master's true peak and its momentary and short-term loudness (dsp/al_loudness.h), and the 16-bit sample
// block the master views (spectrum, stereo field, LUFS, scopes) read.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "../../dsp/al_loudness.h"

namespace al {

inline std::string base64(const uint8_t* d, size_t n) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o; o.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        const uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += T[v >> 18 & 63]; o += T[v >> 12 & 63]; o += i + 1 < n ? T[v >> 6 & 63] : '='; o += i + 2 < n ? T[v & 63] : '=';
    }
    return o;
}

}  // namespace al
