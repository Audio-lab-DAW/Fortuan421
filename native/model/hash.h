// Fortuan song model (task NUI stage 2, T2): the structural hash of native/engine/doc/doc.h (Hasher) over a Value.
// The same byte stream, so fm::hashOf(v) equals al::doc::hashOf(the same document as a doc::Val): two FNV-1a 32-bit
// lanes, object keys sorted by their bytes (key order does not matter), numbers as their 8 bytes with -0 as 0.
#pragma once
#include "value.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace fm {

struct Hasher {
    uint32_t a = 0x811c9dc5u, b = 0x6b43a9b5u;
    void byte(uint8_t x) { a = (a ^ x) * 0x01000193u; b = (b ^ x) * 0x01000193u; b ^= b >> 15; }
    void bytes(const void* p, size_t n) { const uint8_t* q = (const uint8_t*)p; for (size_t i = 0; i < n; i++) byte(q[i]); }
    void u32(uint32_t v) { for (int i = 0; i < 4; i++) byte((uint8_t)(v >> (8 * i))); }
    void str(std::string_view s) { byte('s'); u32((uint32_t)s.size()); bytes(s.data(), s.size()); }
    void val(const Value& v) {
        switch (v.tag()) {
            case Value::Null: byte('n'); break;
            case Value::False: byte('f'); break;
            case Value::True: byte('t'); break;
            case Value::Num: {
                double d = v.num() == 0 ? 0.0 : v.num(); uint64_t u; memcpy(&u, &d, 8);
                byte('d'); for (int i = 0; i < 8; i++) byte((uint8_t)(u >> (8 * i)));
                break;
            }
            case Value::Str: str(v.str()); break;
            case Value::Arr: { const ArrRep* r = v.arr(); byte('a'); u32(r->n); for (uint32_t i = 0; i < r->n; i++) val(r->vals()[i]); break; }
            case Value::Obj: {
                const ObjRep* r = v.obj();
                byte('o'); u32(r->size());
                std::vector<uint32_t> idx(r->size());
                for (uint32_t i = 0; i < r->size(); i++) idx[i] = i;
                std::sort(idx.begin(), idx.end(), [&](uint32_t x, uint32_t y) { return keyText(r->keyAt(x)) < keyText(r->keyAt(y)); });
                for (uint32_t i : idx) { str(keyText(r->keyAt(i))); val(r->valAt(i)); }
                break;
            }
        }
    }
    std::string hex() const { char o[17]; snprintf(o, sizeof o, "%08x%08x", a, b); return o; }
};
inline std::string hashOf(const Value& v) { Hasher h; h.val(v); return h.hex(); }

}  // namespace fm
