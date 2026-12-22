// Fortuan Native (task NUI stage 16): see audio.h.
#include "files/audio.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <sstream>

#include "dr_libs/dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "dr_libs/dr_mp3.h"
#include "files/m4a.h"
#include "files/ogg.h"

extern "C" {
#include "layer3.h"
}

namespace fn::files {
namespace {

constexpr double kPi = 3.14159265358979323846;

bool readFile(const std::string& p, std::string& out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  std::ostringstream s;
  s << f.rdbuf();
  out = s.str();
  return true;
}
bool writeFile(const std::string& p, const std::string& b) {
  std::ofstream f(p, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f.write(b.data(), (std::streamsize)b.size());
  return bool(f);
}
uint32_t rd32(const char* p) { return (uint32_t)(uint8_t)p[0] | (uint32_t)(uint8_t)p[1] << 8 | (uint32_t)(uint8_t)p[2] << 16 | (uint32_t)(uint8_t)p[3] << 24; }
uint16_t rd16(const char* p) { return (uint16_t)((uint8_t)p[0] | (uint8_t)p[1] << 8); }
void put32(std::string& o, uint32_t v) { for (int i = 0; i < 4; ++i) o += (char)(v >> (8 * i)); }
void put16(std::string& o, uint16_t v) { o += (char)v; o += (char)(v >> 8); }

// ---- dither: a small fast PRNG (xorshift32), TPDF = two uniforms
struct Rng {
  uint32_t s;
  explicit Rng(uint32_t seed) : s(seed ? seed : 1) {}
  double uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s >> 8) * (1.0 / 16777216.0); }  // [0, 1)
};

// float -> integer samples (one channel), with TPDF dither and optional first-order shaping
void quantize(const std::vector<float>& in, int bits, bool dither, bool shape, Rng& rng, std::vector<int32_t>& out) {
  const double scale = std::ldexp(1.0, bits - 1), lo = -scale, hi = scale - 1;
  out.resize(in.size());
  double err = 0;
  for (size_t i = 0; i < in.size(); ++i) {
    double x = (double)in[i] * scale;
    if (shape) x -= err;
    double d = dither ? rng.uni() - rng.uni() : 0;
    double q = std::floor(x + d + 0.5);
    q = std::clamp(q, lo, hi);
    if (shape) err = q - x;
    out[i] = (int32_t)q;
  }
}

// ---- FLAC encoder (subset: fixed predictors 0..4, Rice codes with one partition, verbatim and constant subframes)
struct Bits {
  std::string out;
  uint64_t acc = 0;
  int n = 0;
  void put(uint32_t v, int bits) {
    if (bits == 0) return;
    acc = (acc << bits) | (bits == 32 ? v : (v & ((1u << bits) - 1)));
    n += bits;
    while (n >= 8) { out += (char)(uint8_t)(acc >> (n - 8)); n -= 8; }
  }
  void sput(int64_t v, int bits) { put((uint32_t)(v & ((bits == 32) ? 0xffffffffu : ((1u << bits) - 1))), bits); }
  void zeros(uint64_t k) { while (k >= 32) { put(0, 32); k -= 32; } put(0, (int)k); }
  void align() { if (n) put(0, 8 - n); }
};
uint8_t crc8(const uint8_t* p, size_t n) {
  uint8_t c = 0;
  for (size_t i = 0; i < n; ++i) { c ^= p[i]; for (int k = 0; k < 8; ++k) c = (uint8_t)((c & 0x80) ? (c << 1) ^ 0x07 : c << 1); }
  return c;
}
uint16_t crc16(const uint8_t* p, size_t n) {
  uint16_t c = 0;
  for (size_t i = 0; i < n; ++i) { c ^= (uint16_t)(p[i] << 8); for (int k = 0; k < 8; ++k) c = (uint16_t)((c & 0x8000) ? (c << 1) ^ 0x8005 : c << 1); }
  return c;
}
void utf8Num(Bits& b, uint32_t v) {  // the frame number, coded as UTF-8 (up to 31 bits)
  if (v < 0x80) { b.put(v, 8); return; }
  int extra = v < 0x800 ? 1 : v < 0x10000 ? 2 : v < 0x200000 ? 3 : v < 0x4000000 ? 4 : 5;
  static const uint8_t lead[] = {0, 0xC0, 0xE0, 0xF0, 0xF8, 0xFC};
  b.put(lead[extra] | (v >> (6 * extra)), 8);
  for (int i = extra - 1; i >= 0; --i) b.put(0x80 | ((v >> (6 * i)) & 0x3f), 8);
}
int64_t residual(const int32_t* x, size_t i, int order) {
  switch (order) {
    case 0: return x[i];
    case 1: return (int64_t)x[i] - x[i - 1];
    case 2: return (int64_t)x[i] - 2 * (int64_t)x[i - 1] + x[i - 2];
    case 3: return (int64_t)x[i] - 3 * (int64_t)x[i - 1] + 3 * (int64_t)x[i - 2] - x[i - 3];
    default: return (int64_t)x[i] - 4 * (int64_t)x[i - 1] + 6 * (int64_t)x[i - 2] - 4 * (int64_t)x[i - 3] + x[i - 4];
  }
}
void subframe(Bits& b, const int32_t* x, size_t n, int bps) {
  bool constant = true;
  for (size_t i = 1; i < n && constant; ++i) constant = x[i] == x[0];
  if (constant) { b.put(0, 8); b.sput(x[0], bps); return; }  // 0 | 000000 | 0, then the value
  int best = -1;
  uint64_t bestBits = (uint64_t)n * bps;  // verbatim
  int bestK = 0;
  const int maxOrder = (int)std::min<size_t>(4, n - 1);
  for (int o = 0; o <= maxOrder; ++o) {
    uint64_t sum = 0;
    for (size_t i = o; i < n; ++i) { int64_t r = residual(x, i, o); sum += (uint64_t)(r >= 0 ? 2 * r : -2 * r - 1); }
    const size_t m = n - o;
    double mean = (double)sum / (double)std::max<size_t>(1, m);
    int k0 = mean > 1 ? (int)std::floor(std::log2(mean)) : 0;
    for (int k = std::max(0, k0 - 1); k <= std::min(30, k0 + 2); ++k) {
      uint64_t bits = 6 + 2 + 4 + 5 + (uint64_t)o * bps + (uint64_t)m * (k + 1);
      // sum(u >> k): bounded by sum >> k plus rounding; computed exactly
      uint64_t q = 0;
      for (size_t i = o; i < n; ++i) { int64_t r = residual(x, i, o); q += (uint64_t)(r >= 0 ? 2 * r : -2 * r - 1) >> k; }
      bits += q;
      if (bits < bestBits) { bestBits = bits; best = o; bestK = k; }
    }
  }
  if (best < 0) {  // verbatim
    b.put(0x02, 8);  // 0 | 000001 | 0
    for (size_t i = 0; i < n; ++i) b.sput(x[i], bps);
    return;
  }
  b.put((uint32_t)((8 + best) << 1), 8);  // 0 | 001xxx | 0
  for (int i = 0; i < best; ++i) b.sput(x[i], bps);
  b.put(1, 2);       // RICE2: 5-bit parameters
  b.put(0, 4);       // one partition
  b.put((uint32_t)bestK, 5);
  for (size_t i = best; i < n; ++i) {
    int64_t r = residual(x, i, best);
    uint64_t u = (uint64_t)(r >= 0 ? 2 * r : -2 * r - 1);
    b.zeros(u >> bestK);
    b.put(1, 1);
    if (bestK) b.put((uint32_t)(u & ((1ull << bestK) - 1)), bestK);
  }
}

}  // namespace

std::string encodeFlac(const Pcm& in, int bits) {
  bits = bits <= 16 ? 16 : 24;
  const int ch = in.channels();
  const size_t frames = in.frames();
  const uint32_t block = 4096;
  Rng rng(0x2f6b3a1u);
  std::vector<int32_t> q[2];
  quantize(in.L, bits, true, false, rng, q[0]);
  if (ch == 2) quantize(in.R, bits, true, false, rng, q[1]);
  Bits b;
  b.out = "fLaC";
  b.put(0x80, 8);  // last metadata block, STREAMINFO
  b.put(34, 24);
  b.put(block, 16);
  b.put(block, 16);
  b.put(0, 24);
  b.put(0, 24);
  b.put((uint32_t)std::lround(in.sr), 20);
  b.put((uint32_t)(ch - 1), 3);
  b.put((uint32_t)(bits - 1), 5);
  b.put((uint32_t)((uint64_t)frames >> 32), 4);
  b.put((uint32_t)frames, 32);
  for (int i = 0; i < 4; ++i) b.put(0, 32);  // MD5 unknown
  uint32_t num = 0;
  for (size_t at = 0; at < frames; at += block, ++num) {
    const size_t n = std::min<size_t>(block, frames - at);
    const size_t start = b.out.size();
    b.put(0xFFF8, 16);                   // sync, fixed block size
    b.put(0x7, 4);                       // block size: 16 bits at the end of the header
    b.put(0x0, 4);                       // sample rate: from STREAMINFO
    b.put((uint32_t)(ch - 1), 4);        // independent channels
    b.put(bits == 16 ? 4 : 6, 3);
    b.put(0, 1);
    utf8Num(b, num);
    b.put((uint32_t)(n - 1), 16);
    b.put(crc8((const uint8_t*)b.out.data() + start, b.out.size() - start), 8);
    for (int c = 0; c < ch; ++c) subframe(b, q[c].data() + at, n, bits);
    b.align();
    uint16_t crc = crc16((const uint8_t*)b.out.data() + start, b.out.size() - start);
    b.put(crc, 16);
  }
  return std::move(b.out);
}

bool parseWav(const std::string& s, Pcm& out, std::string& err) {
  if (s.size() < 12 || s.compare(0, 4, "RIFF") != 0 || s.compare(8, 4, "WAVE") != 0) { err = "not a WAV file"; return false; }
  int fmt = 0, ch = 0, bits = 0;
  uint32_t rate = 0;
  size_t p = 12, dataAt = 0, dataLen = 0;
  while (p + 8 <= s.size()) {
    std::string id = s.substr(p, 4);
    size_t len = rd32(s.data() + p + 4);
    size_t body = p + 8;
    if (id == "fmt " && body + 16 <= s.size()) {
      fmt = rd16(s.data() + body);
      ch = rd16(s.data() + body + 2);
      rate = rd32(s.data() + body + 4);
      bits = rd16(s.data() + body + 14);
      if (fmt == 0xFFFE && len >= 26 && body + 26 <= s.size()) fmt = rd16(s.data() + body + 24);
    } else if (id == "data") {
      dataAt = body;
      dataLen = std::min(len, s.size() - body);
      break;
    }
    p = body + len + (len & 1);
  }
  if (!dataAt || !ch || !rate || !bits) { err = "the WAV file has no audio"; return false; }
  if (!(fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) && !(fmt == 3 && (bits == 32 || bits == 64))) {
    err = "this WAV sample format is not supported";
    return false;
  }
  const size_t bps = (size_t)bits / 8, frames = dataLen / (bps * ch);
  out.sr = rate;
  out.L.assign(frames, 0);
  out.R.clear();
  if (ch > 1) out.R.assign(frames, 0);
  const char* d = s.data() + dataAt;
  for (size_t i = 0; i < frames; ++i)
    for (int c = 0; c < std::min(ch, 2); ++c) {
      const char* q = d + (i * ch + c) * bps;
      double v = 0;
      if (fmt == 3 && bits == 32) { float f; std::memcpy(&f, q, 4); v = f; }
      else if (fmt == 3) { double f; std::memcpy(&f, q, 8); v = f; }
      else if (bits == 16) v = (int16_t)rd16(q) / 32768.0;
      else if (bits == 24) v = (int32_t)(((uint32_t)(uint8_t)q[0] << 8 | (uint32_t)(uint8_t)q[1] << 16 | (uint32_t)(uint8_t)q[2] << 24)) / 2147483648.0;
      else v = (int32_t)rd32(q) / 2147483648.0;
      (c ? out.R : out.L)[i] = std::isfinite(v) ? (float)v : 0.f;
    }
  return true;
}

bool readAudioBytes(const std::string& s, Pcm& out, std::string& err) {
  if (s.size() >= 4 && s.compare(0, 4, "fLaC") == 0) {
    unsigned int ch = 0, sr = 0;
    drflac_uint64 n = 0;
    float* f = drflac_open_memory_and_read_pcm_frames_f32(s.data(), s.size(), &ch, &sr, &n, nullptr);
    if (!f || !ch) { err = "the FLAC file could not be read"; return false; }
    out.sr = sr;
    out.L.resize(n);
    out.R.clear();
    if (ch > 1) out.R.resize(n);
    for (drflac_uint64 i = 0; i < n; ++i) { out.L[i] = f[i * ch]; if (ch > 1) out.R[i] = f[i * ch + 1]; }
    drflac_free(f, nullptr);
    return true;
  }
  if (isOgg(s)) {
    int64_t total = 0;
    return readOgg(s, INT64_MAX, out.L, out.R, out.sr, total, err);
  }
  if (isM4a(s)) {
    int64_t total = 0;
    return readM4a(s, INT64_MAX, out.L, out.R, out.sr, total, err);
  }
  const bool sync = s.size() >= 4 && (uint8_t)s[0] == 0xFF && ((uint8_t)s[1] & 0xE6) == 0xE2;  // a layer III frame
  if (sync || (s.size() >= 10 && s.compare(0, 3, "ID3") == 0)) {
    // the encoder's silence at both ends (LAME and Info tags) is taken off by dr_mp3, so loops stay in time
    drmp3_config c{};
    drmp3_uint64 n = 0;
    float* f = drmp3_open_memory_and_read_pcm_frames_f32(s.data(), s.size(), &c, &n, nullptr);
    if (!f || !c.channels || !n) { if (f) drmp3_free(f, nullptr); err = "the MP3 file could not be read"; return false; }
    out.sr = c.sampleRate;
    out.L.resize(n);
    out.R.clear();
    if (c.channels > 1) out.R.resize(n);
    for (drmp3_uint64 i = 0; i < n; ++i) { out.L[i] = f[i * c.channels]; if (c.channels > 1) out.R[i] = f[i * c.channels + 1]; }
    drmp3_free(f, nullptr);
    return true;
  }
  return parseWav(s, out, err);
}

bool readAudio(const std::string& path, Pcm& out, std::string& err) {
  std::string s;
  if (!readFile(path, s)) { err = "cannot read " + path; return false; }
  return readAudioBytes(s, out, err);
}

std::string formatExt(Format f) { return f == Format::Flac ? ".flac" : f == Format::Mp3 ? ".mp3" : ".wav"; }

bool encodeAudio(const Pcm& in, const WriteOpts& o, std::string& b, std::string& err) {
  b.clear();
  const int ch = in.channels();
  const size_t n = in.frames();
  if (o.format == Format::Flac) { b = encodeFlac(in, o.bits >= 24 ? 24 : 16); return true; }
  if (o.format == Format::Mp3) {
    const int sr = (int)std::lround(in.sr);
    if (shine_check_config(sr, o.mp3Kbps) < 0) { err = "MP3 takes 32, 44.1 or 48 kHz (this export is at " + std::to_string(sr) + " Hz)"; return false; }
    shine_config_t cfg;
    shine_set_config_mpeg_defaults(&cfg.mpeg);
    cfg.wave.channels = ch == 2 ? PCM_STEREO : PCM_MONO;
    cfg.wave.samplerate = sr;
    cfg.mpeg.mode = ch == 2 ? JOINT_STEREO : MONO;
    cfg.mpeg.bitr = o.mp3Kbps;
    shine_t s = shine_initialise(&cfg);
    if (!s) { err = "the MP3 encoder did not start"; return false; }
    Rng rng(o.seed);
    std::vector<int32_t> qL, qR;
    // shine writes everything 9/8 (1.02 dB) too loud, at every pitch, level and bitrate: taken off here, so the MP3 has the
    // level and the true peak the export measured
    auto level = [](std::vector<float> v) { for (float& x : v) x *= 8.f / 9; return v; };
    quantize(level(in.L), 16, o.dither, o.shape, rng, qL);
    if (ch == 2) quantize(level(in.R), 16, o.dither, o.shape, rng, qR);
    const int per = shine_samples_per_pass(s);
    std::vector<int16_t> buf((size_t)per * ch);
    for (size_t at = 0; at < n; at += per) {
      std::fill(buf.begin(), buf.end(), 0);
      for (size_t i = 0; i < (size_t)per && at + i < n; ++i) {
        buf[i * ch] = (int16_t)qL[at + i];
        if (ch == 2) buf[i * ch + 1] = (int16_t)qR[at + i];
      }
      int w = 0;
      unsigned char* d = shine_encode_buffer_interleaved(s, buf.data(), &w);
      b.append((const char*)d, (size_t)w);
    }
    int w = 0;
    unsigned char* d = shine_flush(s, &w);
    b.append((const char*)d, (size_t)w);
    shine_close(s);
    return true;
  }
  // WAV
  const bool flt = o.bits >= 32;
  const int bits = flt ? 32 : o.bits <= 16 ? 16 : 24;
  const uint32_t bps = (uint32_t)bits / 8, dl = (uint32_t)(n * ch * bps);
  b.reserve(44 + dl);
  b += "RIFF";
  put32(b, 36 + dl);
  b += "WAVEfmt ";
  put32(b, 16);
  put16(b, flt ? 3 : 1);
  put16(b, (uint16_t)ch);
  put32(b, (uint32_t)std::lround(in.sr));
  put32(b, (uint32_t)std::lround(in.sr) * ch * bps);
  put16(b, (uint16_t)(ch * bps));
  put16(b, (uint16_t)bits);
  b += "data";
  put32(b, dl);
  if (flt) {
    for (size_t i = 0; i < n; ++i) {
      float l = in.L[i];
      b.append((const char*)&l, 4);
      if (ch == 2) { float r = in.R[i]; b.append((const char*)&r, 4); }
    }
    return true;
  }
  Rng rng(o.seed);
  std::vector<int32_t> qL, qR;
  quantize(in.L, bits, o.dither, o.shape, rng, qL);
  if (ch == 2) quantize(in.R, bits, o.dither, o.shape, rng, qR);
  for (size_t i = 0; i < n; ++i)
    for (int c = 0; c < ch; ++c) {
      uint32_t v = (uint32_t)(c ? qR[i] : qL[i]);
      for (uint32_t k = 0; k < bps; ++k) b += (char)(v >> (8 * k));
    }
  return true;
}

bool writeAudio(const std::string& path, const Pcm& in, const WriteOpts& o, std::string& err) {
  std::string b;
  if (!encodeAudio(in, o, b, err)) return false;
  if (!writeFile(path, b)) { err = "cannot write " + path; return false; }
  return true;
}

// ---- loudness (ITU-R BS.1770-4) and true peak
namespace {
struct Biquad {
  double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
  double run(double x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};
void kWeighting(double fs, Biquad& s1, Biquad& s2) {
  double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
  double K = std::tan(kPi * f0 / fs), Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
  double a0 = 1.0 + K / Q + K * K;
  s1 = {(Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0};
  f0 = 38.13547087602444;
  Q = 0.5003270373238773;
  K = std::tan(kPi * f0 / fs);
  a0 = 1.0 + K / Q + K * K;
  s2 = {1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0};
}
double integratedLufs(const Pcm& in) {
  const size_t seg = (size_t)std::max(1.0, std::round(in.sr * 0.1)), n = in.frames();
  if (n < seg * 4) return -70;
  std::vector<double> segSum(n / seg, 0.0);
  for (int c = 0; c < in.channels(); ++c) {
    Biquad a, b;
    kWeighting(in.sr, a, b);
    const std::vector<float>& x = c ? in.R : in.L;
    for (size_t i = 0; i < segSum.size() * seg; ++i) { double y = b.run(a.run(x[i])); segSum[i / seg] += y * y; }
  }
  std::vector<double> blocks;
  for (size_t i = 0; i + 4 <= segSum.size(); ++i) blocks.push_back((segSum[i] + segSum[i + 1] + segSum[i + 2] + segSum[i + 3]) / (4.0 * seg));
  auto lufs = [](double z) { return z > 0 ? -0.691 + 10 * std::log10(z) : -200.0; };
  double sum = 0;
  int cnt = 0;
  for (double z : blocks) if (lufs(z) > -70) { sum += z; ++cnt; }
  if (!cnt) return -70;
  const double rel = lufs(sum / cnt) - 10;
  sum = 0;
  cnt = 0;
  for (double z : blocks) if (lufs(z) > -70 && lufs(z) > rel) { sum += z; ++cnt; }
  return cnt ? lufs(sum / cnt) : -70;
}
// 4x oversampled peak per sample (the largest of the sample and the three points after it), both channels together
constexpr int kTaps = 8;  // per side
struct Interp {
  float h[3][2 * kTaps];
  Interp() {
    for (int ph = 1; ph <= 3; ++ph)
      for (int k = 0; k < 2 * kTaps; ++k) {
        double t = (k - (kTaps - 1)) - ph / 4.0;  // offset of tap k from the point i + ph/4
        double s = t == 0 ? 1 : std::sin(kPi * t) / (kPi * t);
        double w = 0.5 + 0.5 * std::cos(kPi * t / kTaps);
        h[ph - 1][k] = (float)(s * w);
      }
  }
};
void peakEnvelope(const Pcm& in, std::vector<float>& env) {
  static const Interp I;
  const size_t n = in.frames();
  env.assign(n, 0.f);
  for (int c = 0; c < in.channels(); ++c) {
    const std::vector<float>& x = c ? in.R : in.L;
    for (size_t i = 0; i < n; ++i) {
      float m = std::fabs(x[i]);
      if (m > 1e-6f || (i + 1 < n && std::fabs(x[i + 1]) > 1e-6f)) {
        for (int ph = 0; ph < 3; ++ph) {
          float acc = 0;
          for (int k = 0; k < 2 * kTaps; ++k) {
            const long j = (long)i + k - (kTaps - 1);
            if (j >= 0 && j < (long)n) acc += I.h[ph][k] * x[(size_t)j];
          }
          m = std::max(m, std::fabs(acc));
        }
      }
      env[i] = std::max(env[i], m);
    }
  }
}
double db(double lin) { return lin > 1e-6 ? 20 * std::log10(lin) : -120; }
}  // namespace

Loudness measure(const Pcm& in) {
  Loudness r;
  r.integrated = integratedLufs(in);
  float sp = 0;
  for (float v : in.L) sp = std::max(sp, std::fabs(v));
  for (float v : in.R) sp = std::max(sp, std::fabs(v));
  r.samplePeak = db(sp);
  std::vector<float> env;
  peakEnvelope(in, env);
  float tp = sp;
  for (float v : env) tp = std::max(tp, v);
  r.truePeak = db(tp);
  return r;
}

PostReport postProcess(Pcm& io, const PostOpts& o) {
  PostReport rep;
  rep.before = measure(io);
  double g = 0;
  if (o.lufsTarget < 0 && rep.before.integrated > -70) g = o.lufsTarget - rep.before.integrated;
  else if (o.normalizePeak < 0.5 && rep.before.samplePeak > -120) g = o.normalizePeak - rep.before.samplePeak;
  rep.gainDb = g;
  if (g != 0) {
    const float k = (float)std::pow(10.0, g / 20.0);
    for (float& v : io.L) v *= k;
    for (float& v : io.R) v *= k;
  }
  if (o.limiter) {
    const size_t n = io.frames();
    const double ceil = std::pow(10.0, o.ceiling / 20.0);
    std::vector<float> env;
    peakEnvelope(io, env);
    std::vector<float> need(n);
    bool any = false;
    for (size_t i = 0; i < n; ++i) { need[i] = env[i] > ceil ? (float)(ceil / env[i]) : 1.f; any |= need[i] < 1.f; }
    if (any) {
      const size_t W = (size_t)std::max(8.0, std::round(io.sr * 0.0015)), half = W / 2;
      // h = the smallest need within +-half (sliding minimum)
      std::vector<float> h(n);
      std::deque<size_t> dq;
      size_t next = 0;
      for (size_t i = 0; i < n; ++i) {
        while (next < n && next <= i + half) { while (!dq.empty() && need[dq.back()] >= need[next]) dq.pop_back(); dq.push_back(next++); }
        while (!dq.empty() && dq.front() + half < i) dq.pop_front();
        h[i] = need[dq.front()];
      }
      // release (back up over ~80 ms) never above h
      const float rel = (float)std::exp(-1.0 / (io.sr * 0.08));
      float s = 1;
      for (size_t i = 0; i < n; ++i) { s = std::min(h[i], 1.f - (1.f - s) * rel); h[i] = s; }
      // box average over the same window: at every sample the result stays at or below the need there
      double acc = 0;
      std::vector<float> gain(n);
      const size_t win = 2 * half + 1;
      for (size_t i = 0; i < n + half; ++i) {
        acc += i < n ? h[i] : 1.0;
        if (i >= win) acc -= h[i - win];
        if (i >= half) {
          size_t at = i - half;
          size_t cnt = std::min(win, i + 1);
          gain[at] = (float)(acc / (double)cnt);
          gain[at] = std::min(gain[at], h[at]);
        }
      }
      float lowest = 1;
      for (size_t i = 0; i < n; ++i) {
        io.L[i] *= gain[i];
        if (!io.R.empty()) io.R[i] *= gain[i];
        lowest = std::min(lowest, gain[i]);
      }
      rep.limitedDb = db(lowest);
      // last line of defence: samples (not between them) never above the ceiling
      const float c = (float)ceil;
      for (float& v : io.L) v = std::clamp(v, -c, c);
      for (float& v : io.R) v = std::clamp(v, -c, c);
    }
  }
  rep.after = measure(io);
  return rep;
}

std::string reportText(const std::string& title, const PostReport& r, const std::string& file) {
  char lim[64], b[1024];
  if (r.limitedDb < -0.05) std::snprintf(lim, sizeof lim, "%.1f dB at most", r.limitedDb);
  else std::snprintf(lim, sizeof lim, "did not touch it");
  std::snprintf(b, sizeof b,
                "%s\nFile: %s\nLoudness: %.1f LUFS (before %.1f)\nTrue peak: %.1f dBTP (before %.1f)\nSample peak: %.1f dBFS\n"
                "Gain: %+.1f dB\nLimiter: %s\n",
                title.c_str(), file.c_str(), r.after.integrated, r.before.integrated, r.after.truePeak, r.before.truePeak,
                r.after.samplePeak, r.gainDb, lim);
  return b;
}

}  // namespace fn::files

namespace fn::song {
std::string flacBytes(const std::vector<float>& L, const std::vector<float>& R, double sr) {
  files::Pcm p;
  p.L = L;
  p.R = R;
  p.sr = sr;
  return files::encodeFlac(p, 24);
}
}  // namespace fn::song
