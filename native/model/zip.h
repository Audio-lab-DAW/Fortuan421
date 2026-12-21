// Fortuan song model (task NUI stage 2, T4): the ZIP container of a .421 file, as the page's pfZip* reads and writes it
// (docs/project-file-v2-spec.md sections 2 and 15, Opus review items 1 and 11).
// Reader: central directory from the end (zip64 too), the name rule, at most 100,000 entries, every local header must
// agree with the central directory, no entry may run past the next one, sizes checked before anything is allocated,
// CRC-32 checked on every read. An entry name never becomes a disk path.
// Writer: local headers with real sizes and CRC (no data descriptors), zip64 extras only when needed, raw copies of
// entries from another file. Deflate and inflate through miniz (deflate.cpp).
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fm {
namespace zip {

uint32_t crc32(const void* p, size_t n, uint32_t crc = 0);
bool deflateRaw(std::string_view in, std::string& out, int level = 6);
bool inflateRaw(std::string_view in, size_t expect, std::string& out);           // exactly expect bytes
bool inflateRawAny(std::string_view in, size_t maxBytes, std::string& out);     // unknown size, at most maxBytes

// spec section 2: [A-Za-z0-9._-] and '/', at most 200 characters, no empty, '.' or '..' segments, no leading '/'
inline bool nameOk(std::string_view n) {
    if (n.empty() || n.size() > 200 || n[0] == '/') return false;
    size_t seg = 0;
    for (size_t i = 0; i <= n.size(); i++) {
        if (i == n.size() || n[i] == '/') {
            std::string_view s = n.substr(seg, i - seg);
            if (s.empty() || s == "." || s == "..") return false;
            seg = i + 1;
            continue;
        }
        char c = n[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) return false;
    }
    return true;
}

inline uint16_t rd16(const char* p) { return (uint16_t)((uint8_t)p[0] | (uint8_t)p[1] << 8); }
inline uint32_t rd32(const char* p) { return (uint32_t)rd16(p) | (uint32_t)rd16(p + 2) << 16; }
inline uint64_t rd64(const char* p) { return (uint64_t)rd32(p) | (uint64_t)rd32(p + 4) << 32; }
inline void wr16(std::string& o, uint16_t v) { o += (char)(v & 255); o += (char)(v >> 8); }
inline void wr32(std::string& o, uint32_t v) { wr16(o, (uint16_t)v); wr16(o, (uint16_t)(v >> 16)); }
inline void wr64(std::string& o, uint64_t v) { wr32(o, (uint32_t)v); wr32(o, (uint32_t)(v >> 32)); }

struct Entry {
    std::string name;
    uint16_t method = 0;          // 0 stored, 8 deflate
    uint32_t crc = 0;
    uint64_t csize = 0, usize = 0, local = 0, data = 0;
};

class Reader {
public:
    static constexpr size_t kMaxEntries = 100000;
    // bytes stays owned by the caller and must outlive the reader
    bool open(std::string_view bytes, std::string& err) {
        b_ = bytes; entries_.clear(); byName_.clear();
        if (b_.size() < 22) return fail(err, "is too short to be a song file");
        size_t lo = b_.size() > 65557 ? b_.size() - 65557 : 0, e = std::string::npos;
        for (size_t i = b_.size() - 22 + 1; i-- > lo;) if (rd32(b_.data() + i) == 0x06054b50) { e = i; break; }
        if (e == std::string::npos) return fail(err, "has no ZIP directory (damaged)");
        uint64_t n = rd16(b_.data() + e + 10), cdSize = rd32(b_.data() + e + 12), cdOff = rd32(b_.data() + e + 16);
        if (e >= 20 && rd32(b_.data() + e - 20) == 0x07064b50) {          // zip64 end locator
            uint64_t z = rd64(b_.data() + e - 20 + 8);
            if (z + 56 > b_.size() || rd32(b_.data() + z) != 0x06064b50) return fail(err, "has a damaged zip64 directory");
            n = rd64(b_.data() + z + 32); cdSize = rd64(b_.data() + z + 40); cdOff = rd64(b_.data() + z + 48);
        }
        if (n > kMaxEntries) return fail(err, "has too many parts");
        if (cdOff > b_.size() || cdSize > b_.size() - cdOff) return fail(err, "has a damaged ZIP directory");
        size_t p = (size_t)cdOff, end = (size_t)(cdOff + cdSize);
        for (uint64_t k = 0; k < n; k++) {
            if (p + 46 > end || rd32(b_.data() + p) != 0x02014b50) return fail(err, "has a damaged ZIP directory");
            const char* h = b_.data() + p;
            Entry en; en.method = rd16(h + 10); en.crc = rd32(h + 16); en.csize = rd32(h + 20); en.usize = rd32(h + 24);
            uint16_t nl = rd16(h + 28), xl = rd16(h + 30), cl = rd16(h + 32);
            en.local = rd32(h + 42);
            if (p + 46 + nl + xl + cl > end) return fail(err, "has a damaged ZIP directory");
            en.name.assign(h + 46, nl);
            const char* x = h + 46 + nl; const char* xe = x + xl;
            while (x + 4 <= xe) {                                               // zip64 extra: only the fields that are 0xFFFFFFFF
                uint16_t id = rd16(x), len = rd16(x + 2); const char* d = x + 4;
                if (d + len > xe) break;
                if (id == 1) {
                    const char* q = d;
                    if (en.usize == 0xFFFFFFFFu && q + 8 <= d + len) { en.usize = rd64(q); q += 8; }
                    if (en.csize == 0xFFFFFFFFu && q + 8 <= d + len) { en.csize = rd64(q); q += 8; }
                    if (en.local == 0xFFFFFFFFu && q + 8 <= d + len) { en.local = rd64(q); q += 8; }
                }
                x = d + len;
            }
            p += 46 + nl + xl + cl;
            if (!nameOk(en.name)) return fail(err, "has a part with a bad name: " + en.name);
            if (en.method != 0 && en.method != 8) return fail(err, "uses an unknown compression in " + en.name);
            if (byName_.count(en.name)) return fail(err, "has two parts named " + en.name);
            byName_[en.name] = entries_.size();
            entries_.push_back(std::move(en));
        }
        // local headers: inside the file, agreeing with the directory, never overlapping the next entry
        std::vector<std::pair<uint64_t, size_t>> order;
        for (size_t i = 0; i < entries_.size(); i++) order.emplace_back(entries_[i].local, i);
        std::sort(order.begin(), order.end());
        for (size_t k = 0; k < order.size(); k++) {
            Entry& en = entries_[order[k].second];
            uint64_t limit = k + 1 < order.size() ? order[k + 1].first : cdOff;
            if (en.local + 30 > limit) return fail(err, "has a damaged part " + en.name);
            const char* h = b_.data() + en.local;
            if (rd32(h) != 0x04034b50) return fail(err, "has a damaged part " + en.name);
            uint16_t nl = rd16(h + 26), xl = rd16(h + 28);
            if (std::string_view(h + 30, std::min<size_t>(nl, (size_t)(limit - en.local - 30))) != en.name) return fail(err, "has a part whose names disagree: " + en.name);
            uint16_t flags = rd16(h + 6);
            if (!(flags & 8) && rd32(h + 14) != en.crc) return fail(err, "has a part whose checksums disagree: " + en.name);
            en.data = en.local + 30 + nl + xl;
            if (en.data > limit || en.csize > limit - en.data) return fail(err, "has overlapping parts at " + en.name);
        }
        return true;
    }
    const std::vector<Entry>& entries() const { return entries_; }
    const Entry* find(std::string_view name) const { auto it = byName_.find(std::string(name)); return it == byName_.end() ? nullptr : &entries_[it->second]; }
    // the compressed bytes as stored (for a raw copy)
    std::string_view raw(const Entry& e) const { return b_.substr((size_t)e.data, (size_t)e.csize); }
    // the entry's bytes, at most maxBytes, CRC checked
    bool get(std::string_view name, size_t maxBytes, std::string& out, std::string& err) const {
        const Entry* e = find(name);
        if (!e) { err = "is missing " + std::string(name); return false; }
        if (e->usize > maxBytes) { err = "has a part that is too big: " + e->name; return false; }
        if (e->method == 0) { if (e->csize != e->usize) { err = "has a damaged part " + e->name; return false; } out.assign(raw(*e)); }
        else if (!inflateRaw(raw(*e), (size_t)e->usize, out)) { err = "has a damaged part " + e->name; return false; }
        if (crc32(out.data(), out.size()) != e->crc) { err = "has a part whose checksum does not match: " + e->name; return false; }
        return true;
    }
private:
    static bool fail(std::string& err, std::string m) { err = std::move(m); return false; }
    std::string_view b_;
    std::vector<Entry> entries_;
    std::unordered_map<std::string, size_t> byName_;
};

class Writer {
public:
    explicit Writer(uint32_t dosTime = 0x00210000u) : dos_(dosTime) {}   // default 1980-01-01 00:00; saveTo() sets the real time
    const std::string& bytes() const { return o_; }
    std::string& bytes() { return o_; }
    bool has(std::string_view name) const { return names_.count(std::string(name)) != 0; }
    // deflate: compress (method 8); otherwise stored. noZip64: plain header (the front group of spec item 1)
    bool add(std::string_view name, std::string_view data, bool deflate) {
        std::string c;
        uint16_t method = 0;
        if (deflate) { if (!deflateRaw(data, c)) return false; method = 8; }
        return put(name, method, crc32(data.data(), data.size()), data.size(), deflate ? std::string_view(c) : data);
    }
    // a raw copy of an entry from another file (its compressed bytes, method, CRC and sizes)
    bool addRaw(const Entry& e, std::string_view rawBytes) { return put(e.name, e.method, e.crc, e.usize, rawBytes); }
    void finish() {
        uint64_t cdOff = o_.size();
        for (auto& e : list_) {
            bool z = e.usize >= 0xFFFFFFFFu || e.csize >= 0xFFFFFFFFu || e.local >= 0xFFFFFFFFu;
            wr32(o_, 0x02014b50); wr16(o_, z ? 45 : 20); wr16(o_, z ? 45 : 20); wr16(o_, 0); wr16(o_, e.method); wr32(o_, dos_); wr32(o_, e.crc);
            wr32(o_, z ? 0xFFFFFFFFu : (uint32_t)e.csize); wr32(o_, z ? 0xFFFFFFFFu : (uint32_t)e.usize);
            wr16(o_, (uint16_t)e.name.size()); wr16(o_, z ? 28 : 0); wr16(o_, 0); wr16(o_, 0); wr16(o_, 0); wr32(o_, 0);
            wr32(o_, z ? 0xFFFFFFFFu : (uint32_t)e.local);
            o_ += e.name;
            if (z) { wr16(o_, 1); wr16(o_, 24); wr64(o_, e.usize); wr64(o_, e.csize); wr64(o_, e.local); }
        }
        uint64_t cdSize = o_.size() - cdOff, n = list_.size();
        bool z = n > 65534 || cdOff >= 0xFFFFFFFFu || cdSize >= 0xFFFFFFFFu;
        if (z) {
            uint64_t z64 = o_.size();
            wr32(o_, 0x06064b50); wr64(o_, 44); wr16(o_, 45); wr16(o_, 45); wr32(o_, 0); wr32(o_, 0); wr64(o_, n); wr64(o_, n); wr64(o_, cdSize); wr64(o_, cdOff);
            wr32(o_, 0x07064b50); wr32(o_, 0); wr64(o_, z64); wr32(o_, 1);
        }
        wr32(o_, 0x06054b50); wr16(o_, 0); wr16(o_, 0);
        wr16(o_, z ? 0xFFFF : (uint16_t)n); wr16(o_, z ? 0xFFFF : (uint16_t)n);
        wr32(o_, z ? 0xFFFFFFFFu : (uint32_t)cdSize); wr32(o_, z ? 0xFFFFFFFFu : (uint32_t)cdOff); wr16(o_, 0);
    }
    // DOS date and time of a local time (fields as struct tm)
    static uint32_t dos(int year, int mon, int day, int h, int m, int s) {
        if (year < 1980) year = 1980;
        return (uint32_t)(((year - 1980) << 25) | (mon << 21) | (day << 16) | (h << 11) | (m << 5) | (s / 2));
    }
private:
    bool put(std::string_view name, uint16_t method, uint32_t crc, uint64_t usize, std::string_view c) {
        if (!nameOk(name) || has(name)) return false;
        Entry e; e.name = std::string(name); e.method = method; e.crc = crc; e.usize = usize; e.csize = c.size(); e.local = o_.size();
        bool z = usize >= 0xFFFFFFFFu || c.size() >= 0xFFFFFFFFu;
        wr32(o_, 0x04034b50); wr16(o_, z ? 45 : 20); wr16(o_, 0); wr16(o_, method); wr32(o_, dos_); wr32(o_, crc);
        wr32(o_, z ? 0xFFFFFFFFu : (uint32_t)c.size()); wr32(o_, z ? 0xFFFFFFFFu : (uint32_t)usize);
        wr16(o_, (uint16_t)name.size()); wr16(o_, z ? 20 : 0);
        o_ += name;
        if (z) { wr16(o_, 1); wr16(o_, 16); wr64(o_, usize); wr64(o_, c.size()); }
        o_.append(c.data(), c.size());
        names_.insert(e.name);
        list_.push_back(std::move(e));
        return true;
    }
    std::string o_;
    std::vector<Entry> list_;
    std::unordered_set<std::string> names_;
    uint32_t dos_;
};

}  // namespace zip
}  // namespace fm
