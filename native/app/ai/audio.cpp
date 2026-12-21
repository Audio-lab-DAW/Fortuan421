// Fortuan Native (task NUI stage 15): audio buffers, WAV, resampling, FFT (audio.h).
#include "ai/audio.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>

namespace fn::ai {

namespace {
uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
uint16_t u16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }
}  // namespace

bool readWav(const std::string& path, Audio& out, std::string& err) {
  std::ifstream f(path, std::ios::binary);
  if (!f) { err = "cannot open " + path; return false; }
  std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)), {});
  if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) { err = "not a WAV file"; return false; }
  int fmt = 0, chans = 0, bits = 0;
  double sr = 0;
  const uint8_t* data = nullptr;
  size_t dlen = 0;
  for (size_t p = 12; p + 8 <= b.size();) {
    uint32_t len = u32(&b[p + 4]);
    const uint8_t* c = &b[p + 8];
    size_t avail = std::min<size_t>(len, b.size() - p - 8);
    if (!std::memcmp(&b[p], "fmt ", 4) && avail >= 16) {
      fmt = u16(c); chans = u16(c + 2); sr = u32(c + 4); bits = u16(c + 14);
      if (fmt == 0xFFFE && avail >= 26) fmt = u16(c + 24);  // WAVE_FORMAT_EXTENSIBLE: the sub-format's first 2 bytes
    } else if (!std::memcmp(&b[p], "data", 4)) {
      data = c; dlen = avail;
    }
    p += 8 + len + (len & 1);
  }
  if (!data || chans < 1 || sr <= 0 || (fmt != 1 && fmt != 3)) { err = "unsupported WAV format"; return false; }
  const int bps = bits / 8, keep = std::min(chans, 2);
  const size_t n = dlen / (size_t)(bps * chans);
  out.sr = sr;
  out.ch.assign(keep, std::vector<float>(n));
  for (size_t i = 0; i < n; ++i)
    for (int c = 0; c < keep; ++c) {
      const uint8_t* s = data + (i * chans + c) * bps;
      float v = 0;
      if (fmt == 3 && bits == 32) std::memcpy(&v, s, 4);
      else if (fmt == 3 && bits == 64) { double d; std::memcpy(&d, s, 8); v = (float)d; }
      else if (bits == 16) v = (int16_t)u16(s) / 32768.f;
      else if (bits == 24) v = (int32_t)((uint32_t)s[0] << 8 | (uint32_t)s[1] << 16 | (uint32_t)s[2] << 24) / 2147483648.f;
      else if (bits == 32) v = (int32_t)u32(s) / 2147483648.f;
      else if (bits == 8) v = (s[0] - 128) / 128.f;
      out.ch[c][i] = v;
    }
  return true;
}

bool writeWav(const std::string& path, const Audio& a, std::string& err) {
  std::ofstream f(path, std::ios::binary);
  if (!f) { err = "cannot write " + path; return false; }
  const uint32_t ch = (uint32_t)a.ch.size(), n = (uint32_t)a.frames(), data = n * ch * 4, sr = (uint32_t)std::lround(a.sr);
  auto w32 = [&](uint32_t v) { f.write((const char*)&v, 4); };
  auto w16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
  f.write("RIFF", 4); w32(36 + data); f.write("WAVEfmt ", 8); w32(16); w16(3); w16((uint16_t)ch); w32(sr); w32(sr * ch * 4);
  w16((uint16_t)(ch * 4)); w16(32); f.write("data", 4); w32(data);
  std::vector<float> il((size_t)n * ch);
  for (uint32_t i = 0; i < n; ++i) for (uint32_t c = 0; c < ch; ++c) il[(size_t)i * ch + c] = a.ch[c][i];
  f.write((const char*)il.data(), (std::streamsize)(il.size() * 4));
  if (!f) { err = "write failed"; return false; }
  return true;
}

Audio resample(const Audio& a, double sr) {
  if (std::fabs(a.sr - sr) < 1e-9 || a.frames() == 0) { Audio c = a; c.sr = sr; return c; }
  Audio o;
  o.sr = sr;
  const double ratio = sr / a.sr, cut = std::min(1.0, ratio);
  const int T = 16;
  const size_t n = a.frames(), m = (size_t)std::floor(n * ratio);
  o.ch.assign(a.ch.size(), std::vector<float>(m));
  for (size_t c = 0; c < a.ch.size(); ++c) {
    const float* x = a.ch[c].data();
    float* y = o.ch[c].data();
    for (size_t i = 0; i < m; ++i) {
      const double t = i / ratio;
      const long c0 = (long)std::floor(t);
      double s = 0, ws = 0;
      for (long k = c0 - T + 1; k <= c0 + T; ++k) {
        const double d = t - k;
        double sinc = std::fabs(d) < 1e-12 ? 1 : std::sin(kPi * d * cut) / (kPi * d * cut);
        const double win = 0.5 + 0.5 * std::cos(kPi * d / T);  // Hann over +-T
        const double w = sinc * win * cut;
        if (k >= 0 && k < (long)n) s += w * x[k];
        ws += w;
      }
      y[i] = (float)(ws > 0 ? s / ws : s);
    }
  }
  return o;
}

Audio stereo(const Audio& a) {
  Audio o = a;
  if (o.ch.size() == 1) o.ch.push_back(o.ch[0]);
  return o;
}

std::vector<float> mono(const Audio& a) {
  std::vector<float> m(a.frames());
  if (a.ch.empty()) return m;
  const float* L = a.L();
  const float* R = a.R();
  for (size_t i = 0; i < m.size(); ++i) m[i] = (L[i] + R[i]) * 0.5f;
  return m;
}

double peakOf(const Audio& a) {
  double p = 0;
  for (auto& c : a.ch) for (float v : c) p = std::max(p, (double)std::fabs(v));
  return p;
}

double rmsDb(const float* x, size_t n) {
  if (!n) return -120;
  double s = 0;
  for (size_t i = 0; i < n; ++i) s += (double)x[i] * x[i];
  return 10 * std::log10(std::max(s / n, 1e-12));
}

void fft(std::vector<std::complex<double>>& x, bool inverse) {
  const size_t n = x.size();
  for (size_t i = 1, j = 0; i < n; ++i) {
    size_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(x[i], x[j]);
  }
  for (size_t len = 2; len <= n; len <<= 1) {
    const double ang = 2 * kPi / len * (inverse ? 1 : -1);
    const std::complex<double> wl(std::cos(ang), std::sin(ang));
    for (size_t i = 0; i < n; i += len) {
      std::complex<double> w(1);
      for (size_t k = 0; k < len / 2; ++k) {
        auto u = x[i + k], v = x[i + k + len / 2] * w;
        x[i + k] = u + v;
        x[i + k + len / 2] = u - v;
        w *= wl;
      }
    }
  }
  if (inverse) for (auto& v : x) v /= (double)n;
}

}  // namespace fn::ai
