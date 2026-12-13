// Minimal 32-bit float WAV reading and writing (task NM1 tests).
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace al {
// The folder part of a file path, "." when there is none. Windows paths use '\\' (and may mix in '/'), so both count.
inline std::string pathDir(const std::string& p) {
    const size_t k = p.find_last_of("/\\");
    return k == std::string::npos ? std::string(".") : p.substr(0, k);
}
// fopen for UTF-8 paths: on Windows the narrow fopen reads the path in the ANSI code page, so a user name with accents fails.
inline FILE* fopenUtf8(const std::string& path, const char* mode) {
#ifdef _WIN32
    int n = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (n > 0) {
        std::wstring w((size_t)n, L'\0'); MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &w[0], n);
        std::wstring m; for (const char* c = mode; *c; ++c) m += (wchar_t)*c;
        if (FILE* f = _wfopen(w.c_str(), m.c_str())) return f;
    }
#endif
    return fopen(path.c_str(), mode);
}
struct Wav {
    int sr = 48000, ch = 2;
    std::vector<float> data;  // interleaved
    size_t frames() const { return ch ? data.size() / ch : 0; }
};

inline bool wavRead(const std::string& path, Wav& w, std::string& err) {
    FILE* f = fopenUtf8(path, "rb");
    if (!f) { err = "cannot open " + path; return false; }
    std::vector<uint8_t> b;
    uint8_t tmp[65536]; size_t n;
    while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) b.insert(b.end(), tmp, tmp + n);
    fclose(f);
    if (b.size() < 44 || memcmp(b.data(), "RIFF", 4) || memcmp(b.data() + 8, "WAVE", 4)) { err = "not a WAV file"; return false; }
    size_t p = 12; uint16_t fmt = 0, bits = 0;
    while (p + 8 <= b.size()) {
        uint32_t len; memcpy(&len, &b[p + 4], 4);
        if ((size_t)len > b.size() - p - 8 && memcmp(&b[p], "data", 4)) break;   // task NB-R4 (review C10): a chunk that runs past the end
        if (!memcmp(&b[p], "fmt ", 4)) {
            if (len < 16) { err = "the WAV file's format chunk is too short"; return false; }
            uint16_t ch; uint32_t sr; memcpy(&fmt, &b[p + 8], 2); memcpy(&ch, &b[p + 10], 2); memcpy(&sr, &b[p + 12], 4); memcpy(&bits, &b[p + 22], 2);
            w.ch = ch; w.sr = (int)sr;
        } else if (!memcmp(&b[p], "data", 4)) {
            if (fmt != 3 || bits != 32) { err = "only 32-bit float WAV is supported"; return false; }
            if (p + 8 + len > b.size()) len = (uint32_t)(b.size() - p - 8);
            w.data.resize(len / 4); memcpy(w.data.data(), &b[p + 8], (len / 4) * 4);
            return true;
        }
        p += 8 + len + (len & 1);
    }
    err = "no data in WAV file"; return false;
}

inline bool wavWrite(const std::string& path, const Wav& w) {
    FILE* f = fopenUtf8(path, "wb");
    if (!f) return false;
    uint32_t dl = (uint32_t)(w.data.size() * 4), u32; uint16_t u16;
    fwrite("RIFF", 1, 4, f); u32 = 36 + dl; fwrite(&u32, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    u32 = 16; fwrite(&u32, 4, 1, f); u16 = 3; fwrite(&u16, 2, 1, f); u16 = (uint16_t)w.ch; fwrite(&u16, 2, 1, f);
    u32 = (uint32_t)w.sr; fwrite(&u32, 4, 1, f); u32 = (uint32_t)(w.sr * w.ch * 4); fwrite(&u32, 4, 1, f);
    u16 = (uint16_t)(w.ch * 4); fwrite(&u16, 2, 1, f); u16 = 32; fwrite(&u16, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&dl, 4, 1, f); fwrite(w.data.data(), 4, w.data.size(), f);
    fclose(f); return true;
}
}  // namespace al
