// Fortuan song model (task NUI stage 2, T1): JSON text exactly as the page reads and writes it.
//
// write() gives the bytes of the page's JSON.stringify for the same value:
//   1. numbers as ECMAScript Number::toString (shortest round-trip digits; plain decimal for 1e-7 < |x| < 1e21,
//      otherwise d.ddde+x with no exponent padding; -0 as 0; non-finite as null),
//   2. object keys in the order the tree holds them (value.h keeps JSON.parse's order: index-like keys first),
//   3. strings escaped as JSON.stringify: \" \\ \b \f \n \r \t, other control characters \u00xx, lone surrogates
//      \udxxx, nothing else,
//   4. no white space.
// read() follows JSON.parse: a repeated key keeps its first place and the last value. Options add the file rules of
// docs/project-file-v2-spec.md section 15 (keys __proto__, constructor, prototype dropped; a depth limit).
// Strings are WTF-8 as in native/engine/doc/doc.h (a lone surrogate keeps its 3 bytes).
#pragma once
#include "value.h"
#include <cstdio>
#include <string>

namespace fm {
namespace json {

// ---------------------------------------------------------------- numbers
// Shortest digits that read back to d, as ECMAScript requires: k digits, the fewest possible; among candidates with k
// digits the closest to d. %.*e gives the correctly rounded (closest) k-digit candidate; at a power of two the round-trip
// interval is lopsided, so the neighbouring k-digit candidates are tried too before going to k+1 digits.
namespace detail {
inline bool roundTrips(const char* digits, int k, int exp10, double d) {
    char b[48]; int n = 0;
    b[n++] = digits[0];
    if (k > 1) { b[n++] = '.'; memcpy(b + n, digits + 1, (size_t)k - 1); n += k - 1; }
    n += snprintf(b + n, sizeof b - (size_t)n, "e%d", exp10);
    return strtod(b, nullptr) == d;
}
// add delta (+1/-1) to a k-digit decimal string; returns false when the digit count would change
inline bool step(char* digits, int k, int delta, int& exp10) {
    if (delta > 0) {
        int i = k - 1;
        while (i >= 0 && digits[i] == '9') { digits[i] = '0'; i--; }
        if (i < 0) { digits[0] = '1'; exp10++; return true; }   // 999 -> 1000 = 100e+1 with k digits
        digits[i]++;
        return true;
    }
    int i = k - 1;
    while (i >= 0 && digits[i] == '0') { digits[i] = '9'; i--; }
    if (i < 0) return false;
    digits[i]--;
    if (digits[0] == '0') {                                     // 100 -> 099: becomes 99.9 one decade down
        if (k == 1) return false;
        memmove(digits, digits + 1, (size_t)k - 1); digits[k - 1] = '9'; exp10--;
    }
    return true;
}
// the correctly rounded k-digit candidate: digits (no dot) and the exponent of its first digit
inline void rounded(double d, int k, char* digits, int& exp10) {
    char b[48];
    snprintf(b, sizeof b, "%.*e", k - 1, d);                  // "d.ddde[+-]xx" or "de[+-]xx"
    int n = 0; const char* p = b;
    while (*p && *p != 'e') { if (*p != '.') digits[n++] = *p; p++; }
    exp10 = atoi(p + 1);
}
// d > 0 and finite: fills digits (no dot) and returns k; exp10 is the exponent of the first digit.
// Any decimal of at most 15 digits reads back exactly (DBL_DIG), and the 15-digit grid is more than four double ulps
// wide, so when the shortest answer has k <= 15 digits it is the correctly rounded 15-digit text without its trailing
// zeros. Otherwise 16 digits (with the neighbours at a power of two), then 17.
inline int shortest(double d, char* digits, int& exp10) {
    int e;
    uint64_t bits; memcpy(&bits, &d, 8);
    if ((bits >> 52 & 0x7FF) == 0) {                            // a denormal has fewer bits: search 1 to 17 digits (monotonic)
        int lo = 1, hi = 17;
        while (lo < hi) { int mid = (lo + hi) / 2; rounded(d, mid, digits, e); if (roundTrips(digits, mid, e, d)) hi = mid; else lo = mid + 1; }
        rounded(d, hi, digits, exp10);
        return hi;
    }
    rounded(d, 15, digits, e);
    if (roundTrips(digits, 15, e, d)) {
        int k = 15; while (k > 1 && digits[k - 1] == '0') k--;
        exp10 = e; return k;
    }
    bool lopsided = (bits & 0xFFFFFFFFFFFFFull) == 0 && (bits >> 52) > 1;   // a power of two: the interval below is half as wide
    rounded(d, 16, digits, e);
    if (roundTrips(digits, 16, e, d)) { exp10 = e; return 16; }
    if (lopsided)
        for (int delta = -1; delta <= 1; delta += 2) {
            char alt[24]; memcpy(alt, digits, 16); int e2 = e;
            if (step(alt, 16, delta, e2) && roundTrips(alt, 16, e2, d)) { memcpy(digits, alt, 16); exp10 = e2; return 16; }
        }
    rounded(d, 17, digits, exp10);
    return 17;
}
}  // namespace detail

inline void writeNumber(std::string& o, double d) {
    if (!std::isfinite(d)) { o += "null"; return; }
    if (d == 0) { o += '0'; return; }
    if (std::fabs(d) < 9007199254740992.0 && d == std::floor(d)) {   // whole numbers below 2^53: exact digits are the shortest
        char b[24]; snprintf(b, sizeof b, "%lld", (long long)d); o += b; return;
    }
    if (d < 0) { o += '-'; d = -d; }
    char digits[24]; int e10 = 0;
    int k = detail::shortest(d, digits, e10);
    int n = e10 + 1;                                              // ECMAScript's n: value = 0.digits x 10^n
    if (k <= n && n <= 21) { o.append(digits, (size_t)k); o.append((size_t)(n - k), '0'); }
    else if (0 < n && n <= 21) { o.append(digits, (size_t)n); o += '.'; o.append(digits + n, (size_t)(k - n)); }
    else if (-6 < n && n <= 0) { o += "0."; o.append((size_t)(-n), '0'); o.append(digits, (size_t)k); }
    else {
        o += digits[0];
        if (k > 1) { o += '.'; o.append(digits + 1, (size_t)(k - 1)); }
        o += 'e'; o += (n - 1 >= 0) ? '+' : '-';
        o += std::to_string(n - 1 >= 0 ? n - 1 : 1 - n);
    }
}

// ---------------------------------------------------------------- strings
inline void writeString(std::string& o, std::string_view s) {
    o += '"';
    const unsigned char* p = (const unsigned char*)s.data(); const unsigned char* e = p + s.size();
    const unsigned char* run = p;
    auto flush = [&](const unsigned char* to) { if (to > run) o.append((const char*)run, (size_t)(to - run)); };
    static const char* hx = "0123456789abcdef";
    while (p < e) {
        unsigned char c = *p;
        if (c >= 0x20 && c != '"' && c != '\\' && c != 0xED) { p++; continue; }
        if (c == 0xED && !(e - p >= 3 && p[1] >= 0xA0)) { p++; continue; }
        flush(p);
        if (c == '"') { o += "\\\""; p++; }
        else if (c == '\\') { o += "\\\\"; p++; }
        else if (c == 0xED) {                                     // a lone surrogate (WTF-8): \udxxx, as JSON.stringify
            uint32_t cp = ((uint32_t)(c & 15) << 12) | ((uint32_t)(p[1] & 63) << 6) | (uint32_t)(p[2] & 63);
            o += "\\u"; o += hx[(cp >> 12) & 15]; o += hx[(cp >> 8) & 15]; o += hx[(cp >> 4) & 15]; o += hx[cp & 15];
            p += 3;
        } else {
            switch (c) {
                case '\n': o += "\\n"; break; case '\r': o += "\\r"; break; case '\t': o += "\\t"; break;
                case '\b': o += "\\b"; break; case '\f': o += "\\f"; break;
                default: o += "\\u00"; o += hx[c >> 4]; o += hx[c & 15];
            }
            p++;
        }
        run = p;
    }
    flush(p);
    o += '"';
}

// ---------------------------------------------------------------- writing
inline void write(std::string& o, const Value& v) {
    switch (v.tag()) {
        case Value::Null: o += "null"; break;
        case Value::False: o += "false"; break;
        case Value::True: o += "true"; break;
        case Value::Num: writeNumber(o, v.num()); break;
        case Value::Str: writeString(o, v.str()); break;
        case Value::Arr: {
            const ArrRep* a = v.arr();
            o += '[';
            for (uint32_t i = 0; i < a->n; i++) { if (i) o += ','; write(o, a->vals()[i]); }
            o += ']'; break;
        }
        case Value::Obj: {
            const ObjRep* r = v.obj();
            o += '{';
            for (uint32_t i = 0; i < r->size(); i++) {
                if (i) o += ',';
                writeString(o, keyText(r->keyAt(i))); o += ':'; write(o, r->valAt(i));
            }
            o += '}'; break;
        }
    }
}
inline std::string toText(const Value& v) { std::string o; write(o, v); return o; }

// ---------------------------------------------------------------- reading
struct ReadOptions {
    int maxDepth = 512;
    bool dropUnsafeKeys = false;   // __proto__, constructor, prototype (files: spec section 15)
    static ReadOptions file() { ReadOptions o; o.maxDepth = 512; o.dropUnsafeKeys = true; return o; }
};

class Reader {
public:
    Reader(const char* b, size_t n, ReadOptions opt) : p_(b), e_(b + n), opt_(opt) {
        if (opt_.dropUnsafeKeys) { kProto_ = key("__proto__"); kCtor_ = key("constructor"); kProt_ = key("prototype"); }
    }
    bool parse(Value& out, std::string& err) {
        if (!value(out)) { err = err_ + " at byte " + std::to_string(pos()); return false; }
        ws();
        if (p_ != e_) { err = "text after the value at byte " + std::to_string(pos()); return false; }
        return true;
    }
    size_t pos() const { return (size_t)(p_ - b0()); }

private:
    const char* p_; const char* e_; ReadOptions opt_; std::string err_; int depth_ = 0; const char* start_ = p_;
    KeyId kProto_ = kNoKey, kCtor_ = kNoKey, kProt_ = kNoKey;
    std::string sbuf_;
    const char* b0() const { return start_; }
    bool fail(const char* m) { if (err_.empty()) err_ = m; return false; }
    void ws() { while (p_ < e_ && (*p_ == ' ' || *p_ == '\t' || *p_ == '\r' || *p_ == '\n')) p_++; }
    static void put(std::string& o, uint32_t cp) {
        if (cp < 0x80) o += (char)cp;
        else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 63)); }
        else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
        else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 63)); o += (char)(0x80 | ((cp >> 6) & 63)); o += (char)(0x80 | (cp & 63)); }
    }
    bool hex4(uint32_t& v) {
        if (e_ - p_ < 4) return fail("short \\u escape");
        v = 0;
        for (int k = 0; k < 4; k++) {
            char h = p_[k]; v <<= 4;
            if (h >= '0' && h <= '9') v |= (uint32_t)(h - '0'); else if (h >= 'a' && h <= 'f') v |= (uint32_t)(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') v |= (uint32_t)(h - 'A' + 10); else return fail("bad \\u escape");
        }
        p_ += 4; return true;
    }
    // the string's bytes go to sbuf_ (or, without escapes, a view straight into the text)
    bool string(std::string_view& out) {
        if (p_ >= e_ || *p_ != '"') return fail("expected a string");
        p_++;
        const char* s = p_;
        while (p_ < e_ && *p_ != '"' && *p_ != '\\' && (unsigned char)*p_ >= 0x20) p_++;
        if (p_ < e_ && *p_ == '"') { out = std::string_view(s, (size_t)(p_ - s)); p_++; return true; }
        sbuf_.assign(s, (size_t)(p_ - s));
        while (true) {
            if (p_ >= e_) return fail("unterminated string");
            unsigned char c = (unsigned char)*p_++;
            if (c == '"') { out = sbuf_; return true; }
            if (c < 0x20) return fail("control character in a string");
            if (c != '\\') { sbuf_ += (char)c; continue; }
            if (p_ >= e_) return fail("unterminated escape");
            char x = *p_++;
            switch (x) {
                case '"': sbuf_ += '"'; break; case '\\': sbuf_ += '\\'; break; case '/': sbuf_ += '/'; break;
                case 'b': sbuf_ += '\b'; break; case 'f': sbuf_ += '\f'; break; case 'n': sbuf_ += '\n'; break;
                case 'r': sbuf_ += '\r'; break; case 't': sbuf_ += '\t'; break;
                case 'u': {
                    uint32_t cp; if (!hex4(cp)) return false;
                    if (cp >= 0xD800 && cp < 0xDC00 && e_ - p_ >= 6 && p_[0] == '\\' && p_[1] == 'u') {
                        const char* save = p_; p_ += 2; uint32_t lo;
                        if (hex4(lo) && lo >= 0xDC00 && lo < 0xE000) cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        else { p_ = save; err_.clear(); }
                    }
                    put(sbuf_, cp); break;
                }
                default: return fail("bad escape");
            }
        }
    }
    bool number(Value& v) {
        const char* q = p_;
        bool neg = false;
        if (q < e_ && *q == '-') { q++; neg = true; }
        if (q >= e_ || !(*q >= '0' && *q <= '9')) return fail("bad value");
        uint64_t ip = 0; int nd = 0;
        if (*q == '0') q++; else while (q < e_ && *q >= '0' && *q <= '9') { ip = ip * 10 + (uint64_t)(*q - '0'); nd++; q++; }
        bool simple = true;
        if (q < e_ && *q == '.') { simple = false; q++; if (q >= e_ || !(*q >= '0' && *q <= '9')) return fail("bad number"); while (q < e_ && *q >= '0' && *q <= '9') q++; }
        if (q < e_ && (*q == 'e' || *q == 'E')) { simple = false; q++; if (q < e_ && (*q == '+' || *q == '-')) q++; if (q >= e_ || !(*q >= '0' && *q <= '9')) return fail("bad number"); while (q < e_ && *q >= '0' && *q <= '9') q++; }
        double d;
        if (simple && nd <= 15) d = neg ? -(double)ip : (double)ip;   // exact
        else {
            char buf[64]; size_t len = (size_t)(q - p_);
            if (len < sizeof buf) { memcpy(buf, p_, len); buf[len] = 0; d = strtod(buf, nullptr); }
            else { std::string tok(p_, q); d = strtod(tok.c_str(), nullptr); }
        }
        v = Value::num(d);                                         // JSON.parse turns 1e400 into Infinity; written back as null
        p_ = q;
        return true;
    }
    bool value(Value& v) {
        ws();
        if (p_ >= e_) return fail("unexpected end");
        if (++depth_ > opt_.maxDepth) return fail("nested too deeply");
        bool ok = true;
        char c = *p_;
        if (c == '{') {
            p_++; ws();
            ObjBuilder b;
            if (p_ < e_ && *p_ == '}') p_++;
            else while (true) {
                ws(); std::string_view ks; if (!string(ks)) { ok = false; break; }
                KeyId k = key(ks);
                ws(); if (p_ >= e_ || *p_ != ':') { ok = fail("expected :"); break; } p_++;
                Value x; if (!value(x)) { ok = false; break; }
                if (!(opt_.dropUnsafeKeys && (k == kProto_ || k == kCtor_ || k == kProt_))) b.set(k, std::move(x));
                ws(); if (p_ < e_ && *p_ == ',') { p_++; continue; }
                if (p_ < e_ && *p_ == '}') { p_++; break; }
                ok = fail("expected , or }"); break;
            }
            if (ok) v = b.build();
        } else if (c == '[') {
            p_++; ws();
            std::vector<Value> xs;
            if (p_ < e_ && *p_ == ']') p_++;
            else while (true) {
                xs.emplace_back();
                if (!value(xs.back())) { ok = false; break; }
                ws(); if (p_ < e_ && *p_ == ',') { p_++; continue; }
                if (p_ < e_ && *p_ == ']') { p_++; break; }
                ok = fail("expected , or ]"); break;
            }
            if (ok) v = makeArr(std::move(xs));
        } else if (c == '"') { std::string_view s; ok = string(s); if (ok) v = Value::str(s); }
        else if (e_ - p_ >= 4 && !memcmp(p_, "true", 4)) { v = Value::boolean(true); p_ += 4; }
        else if (e_ - p_ >= 5 && !memcmp(p_, "false", 5)) { v = Value::boolean(false); p_ += 5; }
        else if (e_ - p_ >= 4 && !memcmp(p_, "null", 4)) { v = Value(); p_ += 4; }
        else ok = number(v);
        depth_--;
        return ok;
    }
};

inline bool read(std::string_view text, Value& out, std::string& err, ReadOptions opt = ReadOptions()) {
    Reader r(text.data(), text.size(), opt);
    out = Value();
    return r.parse(out, err);
}

}  // namespace json
}  // namespace fm
