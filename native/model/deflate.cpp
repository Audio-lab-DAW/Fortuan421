// Fortuan song model (task NUI stage 2, T4): raw deflate, inflate and CRC-32 through miniz (native/third_party/miniz, MIT).
#include "zip.h"
#include "../third_party/miniz/miniz.h"
#include <cstdlib>

namespace fm {
namespace zip {

uint32_t crc32(const void* p, size_t n, uint32_t crc) { return (uint32_t)mz_crc32(crc, (const unsigned char*)p, n); }

bool deflateRaw(std::string_view in, std::string& out, int level) {
    size_t n = 0;
    mz_uint flags = tdefl_create_comp_flags_from_zip_params(level, -15, 0);   // negative window bits: raw deflate, no zlib header
    void* p = tdefl_compress_mem_to_heap(in.data(), in.size(), &n, (int)flags);
    if (!p && !in.empty()) return false;
    if (!p) { out.assign("\x03\x00", 2); return true; }               // an empty input: one empty final block
    out.assign((const char*)p, n);
    mz_free(p);
    return true;
}

bool inflateRaw(std::string_view in, size_t expect, std::string& out) {
    out.resize(expect);
    if (expect == 0) { size_t n = 0; void* p = tinfl_decompress_mem_to_heap(in.data(), in.size(), &n, 0); if (p) mz_free(p); return n == 0; }
    size_t got = tinfl_decompress_mem_to_mem(&out[0], expect, in.data(), in.size(), 0);
    return got == expect;
}

bool inflateRawAny(std::string_view in, size_t maxBytes, std::string& out) {
    size_t n = 0;
    void* p = tinfl_decompress_mem_to_heap(in.data(), in.size(), &n, 0);
    if (!p) return false;
    bool ok = n <= maxBytes;
    if (ok) out.assign((const char*)p, n);
    mz_free(p);
    return ok;
}

}  // namespace zip
}  // namespace fm
