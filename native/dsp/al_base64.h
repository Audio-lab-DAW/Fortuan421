// Bytes as text and back (base64, RFC 4648): what the song keeps as text and both the app and the engine read (casts).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace al {
namespace dsp {

inline std::string toBase64(const uint8_t* x, size_t n) {
    static const char* C = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    o.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        const size_t left = n - i;
        const uint32_t v = (uint32_t)x[i] << 16 | (left > 1 ? (uint32_t)x[i + 1] << 8 : 0) | (left > 2 ? x[i + 2] : 0);
        o += C[v >> 18]; o += C[v >> 12 & 63]; o += left > 1 ? C[v >> 6 & 63] : '='; o += left > 2 ? C[v & 63] : '=';
    }
    return o;
}
inline std::vector<uint8_t> fromBase64(const std::string& s) {   // anything that is not part of it is passed over
    auto val = [](char c) {
        return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
    };
    std::vector<uint8_t> o;
    o.reserve(s.size() / 4 * 3);
    uint32_t v = 0; int bits = 0;
    for (char c : s) {
        const int q = val(c);
        if (q < 0) continue;
        v = v << 6 | (uint32_t)q;
        if ((bits += 6) >= 8) { bits -= 8; o.push_back((uint8_t)(v >> bits & 255)); }
    }
    return o;
}
// 16-bit whole numbers, low byte first
inline std::string packInt16(const std::vector<int16_t>& x) {
    std::vector<uint8_t> b(x.size() * 2);
    for (size_t i = 0; i < x.size(); i++) { const uint16_t u = (uint16_t)x[i]; b[2 * i] = (uint8_t)(u & 255); b[2 * i + 1] = (uint8_t)(u >> 8); }
    return toBase64(b.data(), b.size());
}
inline std::vector<int16_t> unpackInt16(const std::string& s) {
    const std::vector<uint8_t> b = fromBase64(s);
    std::vector<int16_t> x(b.size() / 2);
    for (size_t i = 0; i < x.size(); i++) x[i] = (int16_t)(uint16_t)(b[2 * i] | b[2 * i + 1] << 8);
    return x;
}

}  // namespace dsp
}  // namespace al
