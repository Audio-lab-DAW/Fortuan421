// Fortuan Native (task NGP clipfx): see audio.h.
#include "clipfx/audio.h"

#include "../../dsp/al_level.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace fn::clipfx {

Buf Buf::slice(size_t a, size_t n) const {
  Buf o;
  o.sr = sr;
  for (const auto& c : ch) {
    std::vector<float> x(n, 0.f);
    for (size_t i = 0; i < n && a + i < c.size(); ++i) x[i] = c[a + i];
    o.ch.push_back(std::move(x));
  }
  return o;
}
float Buf::peak() const {
  float p = 0;
  for (const auto& c : ch) p = std::max(p, al::dsp::peak(c.data(), c.size()));
  return p;
}
double Buf::rms() const {
  double s = 0;
  size_t n = 0;
  for (const auto& c : ch) { s += al::dsp::sumSquares(c.data(), c.size()); n += c.size(); }
  return n ? std::sqrt(s / (double)n) : 0;
}
double dbToGain(double db) { return std::pow(10.0, db / 20.0); }

std::string hashHex(const std::string& s) {
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
  char b[20];
  std::snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
  return b;
}

bool readWav(const std::string& path, Buf& out, std::string* err) {
  auto fail = [&](const char* e) { if (err) *err = e; return false; };
  std::ifstream f(path, std::ios::binary);
  if (!f) return fail("cannot open the WAV file");
  std::string d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
  if (d.size() < 44 || d.compare(0, 4, "RIFF") != 0 || d.compare(8, 4, "WAVE") != 0) return fail("not a WAV file");
  auto u16 = [&](size_t p) { uint16_t v; std::memcpy(&v, d.data() + p, 2); return v; };
  auto u32 = [&](size_t p) { uint32_t v; std::memcpy(&v, d.data() + p, 4); return v; };
  int fmt = 0, ch = 0, bits = 0;
  uint32_t sr = 0;
  size_t p = 12, dataAt = 0, dataLen = 0;
  while (p + 8 <= d.size()) {
    uint32_t n = u32(p + 4);
    if (d.compare(p, 4, "fmt ") == 0 && p + 24 <= d.size()) {
      fmt = u16(p + 8); ch = u16(p + 10); sr = u32(p + 12); bits = u16(p + 22);
      if (fmt == 0xFFFE && p + 34 <= d.size()) fmt = u16(p + 32);
    } else if (d.compare(p, 4, "data") == 0) {
      dataAt = p + 8;
      dataLen = std::min<size_t>(n, d.size() - dataAt);
      break;
    }
    p += 8 + n + (n & 1);
  }
  if (!dataAt || ch < 1 || !sr) return fail("the WAV file has no audio");
  int bps = bits / 8;
  if (!((fmt == 3 && bits == 32) || (fmt == 1 && (bits == 16 || bits == 24 || bits == 32)))) return fail("unsupported WAV format");
  size_t frames = dataLen / (size_t)(bps * ch);
  int keep = std::min(ch, 2);
  out.sr = sr;
  out.ch.assign((size_t)keep, std::vector<float>(frames));
  const unsigned char* b = (const unsigned char*)d.data() + dataAt;
  for (size_t i = 0; i < frames; ++i)
    for (int c = 0; c < keep; ++c) {
      const unsigned char* s = b + (i * ch + c) * bps;
      float v = 0;
      if (fmt == 3) std::memcpy(&v, s, 4);
      else if (bits == 16) v = (int16_t)(s[0] | (s[1] << 8)) / 32768.f;
      else if (bits == 24) { int32_t x = (s[0] << 8) | (s[1] << 16) | (s[2] << 24); v = (x >> 8) / 8388608.f; }
      else { int32_t x; std::memcpy(&x, s, 4); v = (float)(x / 2147483648.0); }
      out.ch[c][i] = v;
    }
  return true;
}

bool writeWav(const std::string& path, const Buf& b) {
  std::string tmp = path + ".part";
  {
    std::ofstream f(tmp, std::ios::binary);
    if (!f) return false;
    const uint32_t ch = (uint32_t)std::max(1, b.channels()), n = (uint32_t)b.frames(), data = n * ch * 4, sr = (uint32_t)b.sr;
    auto u32 = [&](uint32_t v) { f.write((const char*)&v, 4); };
    auto u16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
    f.write("RIFF", 4); u32(36 + data); f.write("WAVEfmt ", 8); u32(16); u16(3); u16((uint16_t)ch); u32(sr);
    u32(sr * ch * 4); u16((uint16_t)(ch * 4)); u16(32); f.write("data", 4); u32(data);
    std::vector<float> il((size_t)n * ch, 0.f);
    for (uint32_t i = 0; i < n; ++i)
      for (uint32_t c = 0; c < ch && c < b.ch.size(); ++c) il[(size_t)i * ch + c] = b.ch[c][i];
    f.write((const char*)il.data(), (std::streamsize)il.size() * 4);
    if (!f) return false;
  }
  std::remove(path.c_str());
  return std::rename(tmp.c_str(), path.c_str()) == 0;
}

}  // namespace fn::clipfx
