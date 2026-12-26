// Fortuan Native (task NGP samples): the sample library (see library.h).
#include "samples/library.h"

#include "../../dsp/al_level.h"

#include <algorithm>
#include <utility>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string_view>
#include <unordered_map>

#include "../engine/jobs/aj_listen.h"
#include "dr_libs/dr_flac.h"  // the implementation is compiled once in song/song.cpp
#define DR_MP3_NO_STDIO
#include "dr_libs/dr_mp3.h"   // files/audio.cpp
#include "files/m4a.h"
#include "files/ogg.h"
#include "frame/store.h"

namespace fs = std::filesystem;

namespace fn::smp {

namespace {
const char* kNote[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
const double kMaj[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
const double kMin[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};

std::string lower(std::string s) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
std::string U8(const fs::path& p) {
  auto u = p.u8string();
  return std::string(u.begin(), u.end());
}
fs::path P8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }

FILE* openRead(const std::string& path) {
#ifdef _WIN32
  return _wfopen(P8(path).wstring().c_str(), L"rb");
#else
  return std::fopen(path.c_str(), "rb");
#endif
}

// ---- WAV / AIFF readers (PCM 8/16/24/32, float 32/64; AIFC NONE, sowt, fl32)
uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
uint16_t le16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
uint16_t be16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }
double ext80(const uint8_t* p) {  // IEEE 754 80-bit extended, big-endian (AIFF sample rate)
  int e = ((p[0] & 0x7f) << 8) | p[1];
  uint64_t m = 0;
  for (int i = 0; i < 8; ++i) m = (m << 8) | p[2 + i];
  if (!e && !m) return 0;
  double v = std::ldexp((double)m, e - 16383 - 63);
  return (p[0] & 0x80) ? -v : v;
}

// sample format: bits, float, big-endian
float sampleAt(const uint8_t* p, int bits, bool flt, bool big) {
  if (flt) {
    if (bits == 32) {
      uint32_t u = big ? be32(p) : le32(p);
      float f;
      std::memcpy(&f, &u, 4);
      return f;
    }
    uint64_t u = 0;
    for (int i = 0; i < 8; ++i) u |= (uint64_t)p[big ? i : 7 - i] << (8 * (7 - i));
    double d;
    std::memcpy(&d, &u, 8);
    return (float)d;
  }
  switch (bits) {
    case 8: return big ? (int8_t)p[0] / 128.f : ((int)p[0] - 128) / 128.f;  // WAV 8-bit is unsigned, AIFF signed
    case 16: return (int16_t)(big ? be16(p) : le16(p)) / 32768.f;
    case 24: {
      int32_t v = big ? (p[0] << 24) | (p[1] << 16) | (p[2] << 8) : (p[2] << 24) | (p[1] << 16) | (p[0] << 8);
      return (float)(v >> 8) / 8388608.f;
    }
    case 32: return (float)((int32_t)(big ? be32(p) : le32(p)) / 2147483648.0);
  }
  return 0;
}

bool readFrames(FILE* f, long dataPos, int64_t frames, int ch, int bits, bool flt, bool big, double sr, double maxSecs, Pcm& out) {
  const int bps = bits / 8, stride = bps * ch;
  if (ch < 1 || bps < 1 || stride <= 0) return false;
  const int64_t want = std::min<int64_t>(frames, (int64_t)(maxSecs * sr));
  out.L.resize((size_t)want);
  out.R.resize((size_t)want);
  std::fseek(f, dataPos, SEEK_SET);
  std::vector<uint8_t> buf((size_t)stride * 4096);
  int64_t done = 0;
  while (done < want) {
    size_t n = (size_t)std::min<int64_t>(4096, want - done);
    size_t got = std::fread(buf.data(), (size_t)stride, n, f);
    for (size_t i = 0; i < got; ++i) {
      const uint8_t* p = buf.data() + i * stride;
      float l = sampleAt(p, bits, flt, big);
      float r = ch > 1 ? sampleAt(p + bps, bits, flt, big) : l;
      out.L[(size_t)(done + i)] = l;
      out.R[(size_t)(done + i)] = r;
    }
    done += (int64_t)got;
    if (got < n) break;
  }
  out.L.resize((size_t)done);
  out.R.resize((size_t)done);
  out.sr = sr;
  out.ch = ch;
  out.frames = frames;
  return done > 0;
}

bool readWav(FILE* f, Pcm& out, double maxSecs, std::string& err) {
  uint8_t h[12];
  if (std::fread(h, 1, 12, f) != 12 || std::memcmp(h, "RIFF", 4) || std::memcmp(h + 8, "WAVE", 4)) return err = "not a WAV file", false;
  int fmt = 0, ch = 0, bits = 0;
  double sr = 0;
  bool haveFmt = false;
  for (;;) {
    uint8_t c[8];
    if (std::fread(c, 1, 8, f) != 8) break;
    uint32_t len = le32(c + 4);
    long pos = std::ftell(f);
    if (!std::memcmp(c, "fmt ", 4) && len >= 16) {
      uint8_t b[40] = {};
      if (std::fread(b, 1, std::min<uint32_t>(len, 40), f) < 16) break;
      fmt = le16(b);
      ch = le16(b + 2);
      sr = le32(b + 4);
      bits = le16(b + 14);
      if (fmt == 0xFFFE && len >= 26) fmt = le16(b + 24);
      haveFmt = true;
    } else if (!std::memcmp(c, "data", 4) && haveFmt) {
      if (fmt != 1 && fmt != 3) return err = "WAV format " + std::to_string(fmt) + " is not read", false;
      const int bps = bits / 8;
      if (bps < 1 || ch < 1) return err = "bad WAV header", false;
      int64_t frames = (int64_t)len / (bps * ch);
      return readFrames(f, pos, frames, ch, bits, fmt == 3, false, sr, maxSecs, out) || (err = "empty WAV", false);
    }
    std::fseek(f, pos + (long)len + (long)(len & 1), SEEK_SET);
  }
  return err = "WAV without data", false;
}

bool readAiff(FILE* f, Pcm& out, double maxSecs, std::string& err) {
  uint8_t h[12];
  if (std::fread(h, 1, 12, f) != 12 || std::memcmp(h, "FORM", 4)) return err = "not an AIFF file", false;
  const bool aifc = !std::memcmp(h + 8, "AIFC", 4);
  if (!aifc && std::memcmp(h + 8, "AIFF", 4)) return err = "not an AIFF file", false;
  int ch = 0, bits = 0;
  int64_t frames = 0;
  double sr = 0;
  bool big = true, flt = false, have = false;
  for (;;) {
    uint8_t c[8];
    if (std::fread(c, 1, 8, f) != 8) break;
    uint32_t len = be32(c + 4);
    long pos = std::ftell(f);
    if (!std::memcmp(c, "COMM", 4) && len >= 18) {
      uint8_t b[30] = {};
      if (std::fread(b, 1, std::min<uint32_t>(len, 30), f) < 18) break;
      ch = be16(b);
      frames = be32(b + 2);
      bits = be16(b + 6);
      sr = ext80(b + 8);
      if (aifc && len >= 22) {
        if (!std::memcmp(b + 18, "sowt", 4)) big = false;
        else if (!std::memcmp(b + 18, "fl32", 4) || !std::memcmp(b + 18, "FL32", 4)) flt = true, bits = 32;
        else if (std::memcmp(b + 18, "NONE", 4) && std::memcmp(b + 18, "twos", 4)) return err = "compressed AIFC is not read", false;
      }
      have = true;
    } else if (!std::memcmp(c, "SSND", 4) && have) {
      uint8_t o[8];
      if (std::fread(o, 1, 8, f) != 8) break;
      bits = (bits + 7) / 8 * 8;
      return readFrames(f, pos + 8 + (long)be32(o), frames, ch, bits, flt, big, sr, maxSecs, out) || (err = "empty AIFF", false);
    }
    std::fseek(f, pos + (long)len + (long)(len & 1), SEEK_SET);
  }
  return err = "AIFF without sound", false;
}

size_t flRead(void* u, void* out, size_t n) { return std::fread(out, 1, n, (FILE*)u); }
drflac_bool32 flSeek(void* u, int off, drflac_seek_origin o) {
  return std::fseek((FILE*)u, off, o == DRFLAC_SEEK_SET ? SEEK_SET : o == DRFLAC_SEEK_CUR ? SEEK_CUR : SEEK_END) == 0;
}
drflac_bool32 flTell(void* u, drflac_int64* at) {
  long p = std::ftell((FILE*)u);
  if (p < 0) return DRFLAC_FALSE;
  *at = p;
  return DRFLAC_TRUE;
}

bool readFlac(const std::string& path, Pcm& out, double maxSecs, std::string& err) {
  // dr_flac is built without stdio (song/song.cpp): read through our own callbacks
  FILE* fh = openRead(path);
  if (!fh) return err = "cannot open", false;
  struct Closer { FILE* f; ~Closer() { std::fclose(f); } } closer{fh};
  drflac* d = drflac_open(flRead, flSeek, flTell, fh, nullptr);
  if (!d) return err = "not a FLAC file", false;
  const int ch = d->channels;
  out.sr = d->sampleRate;
  out.ch = ch;
  out.frames = (int64_t)d->totalPCMFrameCount;
  uint64_t want = (uint64_t)(maxSecs * out.sr);
  if (out.frames > 0) want = std::min<uint64_t>(want, (uint64_t)out.frames);
  std::vector<float> buf((size_t)want * ch);
  uint64_t got = drflac_read_pcm_frames_f32(d, want, buf.data());
  drflac_close(d);
  out.L.resize((size_t)got);
  out.R.resize((size_t)got);
  for (uint64_t i = 0; i < got; ++i) {
    out.L[i] = buf[i * ch];
    out.R[i] = buf[i * ch + (ch > 1 ? 1 : 0)];
  }
  if (out.frames <= 0) out.frames = (int64_t)got;
  return got > 0 || (err = "empty FLAC", false);
}

size_t mpRead(void* u, void* out, size_t n) { return std::fread(out, 1, n, (FILE*)u); }
drmp3_bool32 mpSeek(void* u, int off, drmp3_seek_origin o) {
  return std::fseek((FILE*)u, off, o == DRMP3_SEEK_SET ? SEEK_SET : o == DRMP3_SEEK_CUR ? SEEK_CUR : SEEK_END) == 0;
}
drmp3_bool32 mpTell(void* u, drmp3_int64* at) {
  long p = std::ftell((FILE*)u);
  if (p < 0) return DRMP3_FALSE;
  *at = p;
  return DRMP3_TRUE;
}

bool readMp3(FILE* fh, Pcm& out, double maxSecs, std::string& err) {
  drmp3 d;
  if (!drmp3_init(&d, mpRead, mpSeek, mpTell, nullptr, fh, nullptr)) return err = "not an MP3 file", false;
  const int ch = (int)d.channels;
  out.sr = d.sampleRate;
  out.ch = ch;
  out.frames = (int64_t)drmp3_get_pcm_frame_count(&d);  // from the file's tag, else counted from the frame headers
  uint64_t want = (uint64_t)(maxSecs * out.sr);
  if (out.frames > 0) want = std::min<uint64_t>(want, (uint64_t)out.frames);
  std::vector<float> buf((size_t)want * ch);
  const uint64_t got = drmp3_read_pcm_frames_f32(&d, want, buf.data());
  drmp3_uninit(&d);
  out.L.resize((size_t)got);
  out.R.resize((size_t)got);
  for (uint64_t i = 0; i < got; ++i) {
    out.L[i] = buf[i * ch];
    out.R[i] = buf[i * ch + (ch > 1 ? 1 : 0)];
  }
  if (out.frames <= 0) out.frames = (int64_t)got;
  return got > 0 || (err = "empty MP3", false);
}

std::vector<double> fpWeights() {  // the page's SBX weights: cepstrum, its spread, envelope, scalar features
  std::vector<double> w;
  for (int i = 0; i < 12; ++i) w.push_back(i < 6 ? 1 : .7);
  for (int i = 0; i < 6; ++i) w.push_back(.6);
  for (int i = 0; i < 8; ++i) w.push_back(.8);
  for (double v : {1.2, .8, 1.0, 1.0, 1.0, .7, .5, .8}) w.push_back(v);
  return w;
}

// Tempo of a loop: autocorrelation of its onset strength (the rise of the level, 10 ms steps), summed over 1..4 beats
// (a comb), so hats between the kicks and a kick's own click do not mislead it. Half / double tempo read alike: a mild
// preference for tempi near 120 decides; a tempo within 2 % of whole bars over the loop's length snaps to it.
double tempoFromAudio(const float* L, const float* R, size_t n, double sr, double secs) {
  if (secs < 1.5 || secs > 40 || n < (size_t)(sr * 1.5)) return 0;
  const size_t hop = std::max<size_t>(1, (size_t)std::lround(sr * 0.01)), F = n / hop;
  if (F < 100) return 0;
  std::vector<double> fl(F, 0.0);
  double prev = 0;
  for (size_t f = 0; f < F; ++f) {
    double e = 0;
    for (size_t i = f * hop; i < (f + 1) * hop; ++i) { double v = 0.5 * ((double)L[i] + (double)R[i]); e += v * v; }
    double lg = std::log(1e-9 + e / (double)hop);
    if (f) fl[f] = std::max(0.0, lg - prev);
    prev = lg;
  }
  double mean = 0;
  for (double v : fl) mean += v;
  mean /= (double)F;
  for (double& v : fl) v -= mean;
  std::vector<double> ac(F / 2 + 1, 0.0);
  for (size_t lag = 0; lag < ac.size(); ++lag) {
    double s = 0;
    for (size_t f = 0; f + lag < F; ++f) s += fl[f] * fl[f + lag];
    ac[lag] = s / (double)(F - lag);
  }
  if (!(ac[0] > 0)) return 0;
  auto at = [&](double lag) {
    size_t i = (size_t)lag;
    if (i + 1 >= ac.size()) return 0.0;
    double t = lag - (double)i;
    return (ac[i] * (1 - t) + ac[i + 1] * t) / ac[0];
  };
  const double hopS = (double)hop / sr;
  double best = 0, bestS = -1e9;
  for (double b = 70; b <= 180; b += 0.25) {
    const double lag = 60 / b / hopS;
    double sc = 0;
    for (int k = 1; k <= 4; ++k) sc += at(lag * k) / k;
    const double pr = std::log2(b / 120);
    sc -= 0.08 * pr * pr;
    if (sc > bestS) { bestS = sc; best = b; }
  }
  if (bestS < 0.15) return 0;  // no steady pulse
  for (int bars : {1, 2, 3, 4, 6, 8, 12, 16}) {
    double t = bars * 4 * 60 / secs;
    if (std::fabs(t / best - 1) <= 0.02) return std::round(t * 10) / 10;
  }
  return std::round(best * 10) / 10;
}
}  // namespace

bool isAudioFile(const std::string& path) {
  std::string e = lower(U8(P8(path).extension()));
  return e == ".wav" || e == ".wave" || e == ".aif" || e == ".aiff" || e == ".aifc" || e == ".flac" || e == ".mp3" || e == ".ogg" || e == ".oga" || e == ".m4a" || e == ".aac";
}

bool decodeFile(const std::string& path, Pcm& out, double maxSecs, std::string* err) {
  std::string e, ext = lower(U8(P8(path).extension()));
  out = Pcm();
  bool ok = false;
  if (ext == ".flac") {
    ok = readFlac(path, out, maxSecs, e);
  } else if (ext == ".ogg" || ext == ".oga" || ext == ".m4a" || ext == ".aac") {
    auto* read = ext[1] == 'o' ? files::readOgg : files::readM4a;
    std::string b;
    double sr = 0;
    if (!frame::readFile(path, &b)) e = "cannot open";
    else if ((ok = read(b, maxSecs > 1e8 ? INT64_MAX : (int64_t)(maxSecs * 192000), out.L, out.R, sr, out.frames, e))) {
      const size_t want = (size_t)std::min(1e18, maxSecs * sr);
      if (out.L.size() > want) { out.L.resize(want); if (!out.R.empty()) out.R.resize(want); }
      out.sr = sr;
      out.ch = out.R.empty() ? 1 : 2;
      if (out.R.empty()) out.R = out.L;
    }
  } else {
    FILE* f = openRead(path);
    if (!f) e = "cannot open";
    else {
      ok = ext == ".mp3" ? readMp3(f, out, maxSecs, e) : (ext == ".aif" || ext == ".aiff" || ext == ".aifc") ? readAiff(f, out, maxSecs, e) : readWav(f, out, maxSecs, e);
      std::fclose(f);
    }
  }
  if (ok && !(out.sr > 0)) ok = false, e = "no sample rate";
  if (!ok && err) *err = e;
  return ok;
}

bool writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return false;
  const uint32_t n = (uint32_t)L.size(), data = n * 4;
  auto w32 = [&](uint32_t v) { uint8_t b[4] = {(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; std::fwrite(b, 1, 4, f); };
  auto w16 = [&](uint16_t v) { uint8_t b[2] = {(uint8_t)v, (uint8_t)(v >> 8)}; std::fwrite(b, 1, 2, f); };
  std::fwrite("RIFF", 1, 4, f); w32(36 + data); std::fwrite("WAVEfmt ", 1, 8, f);
  w32(16); w16(1); w16(2); w32((uint32_t)sr); w32((uint32_t)sr * 4); w16(4); w16(16);
  std::fwrite("data", 1, 4, f); w32(data);
  for (uint32_t i = 0; i < n; ++i) {
    for (float v : {L[i], R.empty() ? L[i] : R[i]}) w16((uint16_t)(int16_t)std::lrint(std::max(-1.f, std::min(1.f, v)) * 32767.f));
  }
  return std::fclose(f) == 0;
}

double tempoFromName(const std::string& name) {
  std::string low = lower(name);
  auto sep = [](char c) { return c == ' ' || c == '_' || c == '-' || c == '.' || c == '(' || c == ')'; };
  for (size_t i = 0; i < low.size(); ++i) {
    if (!std::isdigit((unsigned char)low[i]) || (i && std::isdigit((unsigned char)low[i - 1]))) continue;
    size_t j = i;
    while (j < low.size() && std::isdigit((unsigned char)low[j])) ++j;
    if (j - i < 2 || j - i > 3) continue;
    const double b = std::atof(low.substr(i, j - i).c_str());
    size_t k = j;
    while (k < low.size() && low[k] == ' ') ++k;
    const bool tagged = low.compare(k, 3, "bpm") == 0;
    const bool alone = i > 0 && sep(low[i - 1]) && j < low.size() && sep(low[j]) && low.compare(j, 4, ".ogg") && low.compare(j, 4, ".m4a") && low.compare(j, 4, ".aac") && low.compare(j, 4, ".wav") && low.compare(j, 4, ".aif") && low.compare(j, 5, ".flac") && low.compare(j, 4, ".mp3");
    if ((tagged || alone) && b >= 60 && b <= 200) return b;
  }
  return 0;
}

std::string keyName(int root, int mode) {
  if (root < 0 || root > 11) return "";
  return std::string(kNote[root]) + (mode == 0 ? " major" : mode == 1 ? " minor" : "");
}

std::vector<double> fingerprintWeights() { return fpWeights(); }

Info analyse(const Pcm& a, const std::string& name) {
  Info r;
  const size_t n = a.L.size();
  if (!n || !(a.sr > 0)) { r.v = -1; return r; }
  r.d = (double)a.frames / a.sr;
  const float* L = a.L.data();
  const float* R = a.R.size() == n ? a.R.data() : L;
  al::aj::Feat f = al::aj::feat(L, R, (size_t)a.frames, a.sr);
  if (f.ok) {
    r.br = f.br; r.pu = f.pu; r.nz = f.nz; r.lo = f.lo; r.tn = f.tn; r.ai = f.ai;
    r.fp = f.fp;
  }
  al::aj::Key k = al::aj::key(L, R, n, a.sr);
  if (k.ok) { r.keyRoot = k.r; r.keyMode = k.m; r.keyConf = k.c; }
  std::vector<double> ons = al::aj::onsets(L, R, n, a.sr);
  r.hits = (int)ons.size();
  r.bpm = tempoFromName(name);
  const double drumScore = ons.size() >= 4 ? al::aj::drum(L, R, n, a.sr, ons) : 0;
  // a tempo from the sound only where it has a beat (hits that stand out: punchy or drum-like), not from a pad's swell
  if (!(r.bpm > 0) && r.d <= 40 && (drumScore >= 1.5 || r.pu >= 0.3)) r.bpm = tempoFromAudio(L, R, n, a.sr, r.d);
  if (r.d < 1.5) r.kind = "one-shot", r.bpm = tempoFromName(name);
  else if (r.bpm > 0 && r.d <= 40) r.kind = "loop";
  else if (r.d <= 4) r.kind = "one-shot";
  else r.kind = "long";
  struct W { const char* n; double v, t; int dir; };
  std::vector<std::pair<double, std::string>> ws;
  for (W w : {W{"bright", r.br, .62, 1}, W{"dark", r.br, .3, -1}, W{"punchy", r.pu, .6, 1}, W{"soft", r.pu, .22, -1},
              W{"noisy", r.nz, .42, 1}, W{"tonal", r.tn, .55, 1}, W{"bassy", r.lo, .42, 1}, W{"airy", r.ai, .2, 1}}) {
    if (!f.ok) break;
    double m = w.dir > 0 ? w.v - w.t : w.t - w.v;
    if (m > 0) ws.push_back({m, w.n});
  }
  std::sort(ws.begin(), ws.end(), [](auto& x, auto& y) { return x.first > y.first; });
  for (size_t i = 0; i < ws.size() && i < 3; ++i) r.words.push_back(ws[i].second);
  // mini waveform: 48 peaks, square-root scaled to the loudest
  const size_t P = 48;
  std::vector<float> v(P, 0.f);
  float mx = 1e-9f;
  for (size_t p = 0; p < P; ++p) {
    const size_t s = p * n / P, e = (p + 1) * n / P;
    v[p] = al::dsp::peak(L + s, R + s, e - s);
    mx = std::max(mx, v[p]);
  }
  for (float x : v) {
    int q = (int)std::lround(std::sqrt(x / mx) * 35);
    r.peaks += (char)(q < 10 ? '0' + q : 'a' + q - 10);
  }
  r.v = 1;
  return r;
}

SongInfo songKeyFromNotes(const std::vector<std::pair<int, double>>& notes, double bpm) {
  SongInfo s;
  s.bpm = bpm;
  if (notes.size() < 8) return s;
  double ch[12] = {};
  for (auto& [p, l] : notes) ch[((p % 12) + 12) % 12] += std::max(0.05, l);
  double best = -2;
  for (int r = 0; r < 12; ++r)
    for (int m = 0; m < 2; ++m) {
      const double* P = m ? kMin : kMaj;
      double mp = 0, mc = 0, a = 0, b = 0, c = 0;
      for (int i = 0; i < 12; ++i) { mp += P[i]; mc += ch[(i + r) % 12]; }
      mp /= 12; mc /= 12;
      for (int i = 0; i < 12; ++i) { double u = P[i] - mp, v = ch[(i + r) % 12] - mc; a += u * v; b += u * u; c += v * v; }
      double cor = b * c > 0 ? a / std::sqrt(b * c) : 0;
      if (cor > best) { best = cor; s.keyRoot = r; s.keyMode = m; }
    }
  if (best < .55) s.keyRoot = -1;
  return s;
}

Fit fits(const Info& a, const SongInfo& song) {
  Fit f;
  if (a.v != 1) { f.why = "not listened to yet"; return f; }
  std::string why;
  if (a.bpm > 0 && song.bpm > 0) {
    f.tempo = 0;
    for (double m : {1.0, 2.0, 0.5}) {
      double t = a.bpm * m;
      if (std::fabs(t / song.bpm - 1) <= 0.03) { f.tempo = 1; f.rate = song.bpm / t; break; }
    }
    char b[64];
    std::snprintf(b, sizeof b, "%.1f BPM %s", a.bpm, f.tempo ? "fits the tempo" : "is off the tempo");
    why += b;
  }
  if (a.keyRoot >= 0 && song.keyRoot >= 0) {
    // the song's scale (major or natural minor), from its root
    static const int MAJ[7] = {0, 2, 4, 5, 7, 9, 11}, MIN[7] = {0, 2, 3, 5, 7, 8, 10};
    auto inScale = [&](int pc) {
      for (int i : (song.keyMode ? MIN : MAJ)) if ((song.keyRoot + i) % 12 == pc) return true;
      return false;
    };
    // the relative major root of a key: the same notes
    auto relMaj = [](int root, int mode) { return mode == 1 ? (root + 3) % 12 : root; };
    if (a.keyMode == 2) f.key = inScale(a.keyRoot) ? 1 : 0;
    else f.key = relMaj(a.keyRoot, a.keyMode) == relMaj(song.keyRoot, song.keyMode) ? 1 : 0;
    why += std::string(why.empty() ? "" : ", ") + keyName(a.keyRoot, a.keyMode) + (f.key ? " fits " : " clashes with ") + keyName(song.keyRoot, song.keyMode);
  }
  f.ok = f.key != 0 && f.tempo != 0 && (f.key == 1 || f.tempo == 1);
  f.why = why.empty() ? "no key or tempo to compare" : why;
  return f;
}

// ------------------------------------------------------------------------------------------------- Library
Library::Library(std::string indexPath) : fPath(std::move(indexPath)) {}
Library::~Library() { stopIdle(); }

int Library::scanFolder(const std::string& dir, std::vector<Sample>& into) const {
  std::error_code ec;
  int n = 0;
  fs::recursive_directory_iterator it(P8(dir), fs::directory_options::skip_permission_denied, ec), end;
  for (; !ec && it != end; it.increment(ec)) {
    if (!it->is_regular_file(ec)) continue;
    std::string p = U8(it->path());
    if (!isAudioFile(p)) continue;
    Sample s;
    s.path = p;
    s.name = U8(it->path().stem());
    s.folder = dir;
    s.size = (double)it->file_size(ec);
    auto t = it->last_write_time(ec);
    s.mtime = (double)std::chrono::duration_cast<std::chrono::seconds>(t.time_since_epoch()).count();
    into.push_back(std::move(s));
    ++n;
  }
  return n;
}

namespace {
bool byPath(const Sample& a, const Sample& b) { return a.path < b.path; }
// "/a/b/" and "/a/b" are one folder; a drive's or the disk's own top keeps its mark
std::string plainDir(std::string d) {
  while (d.size() > 1 && (d.back() == '/' || d.back() == '\\') && d[d.size() - 2] != ':') d.pop_back();
  return d;
}
}  // namespace

std::vector<Sample>::const_iterator Library::at(const std::string& path) const {
  const auto it = std::lower_bound(fS.begin(), fS.end(), path, [](const Sample& s, const std::string& p) { return s.path < p; });
  return it != fS.end() && it->path == path ? it : fS.end();
}

int Library::addFolder(const std::string& given) {
  const std::string dir = plainDir(given);
  std::vector<Sample> found;
  int n = scanFolder(dir, found);
  {
    std::lock_guard<std::mutex> g(fM);
    if (std::find(fFolders.begin(), fFolders.end(), dir) == fFolders.end()) fFolders.push_back(dir);
    std::vector<Sample> fresh;  // (a picked folder may hold tens of thousands: each is looked up, not searched for)
    for (auto& s : found) {
      const auto had = at(s.path);
      if (had == fS.end()) { fresh.push_back(std::move(s)); continue; }
      Sample& old = fS[(size_t)(had - fS.begin())];
      if (old.size != s.size || old.mtime != s.mtime) { old.size = s.size; old.mtime = s.mtime; old.a = Info(); old.snd.reset(); }
    }
    fS.insert(fS.end(), std::make_move_iterator(fresh.begin()), std::make_move_iterator(fresh.end()));
    std::sort(fS.begin(), fS.end(), byPath);
    fDirtySave = true;
  }
  changed(true);
  fCv.notify_all();
  return n;
}

void Library::removeFolder(const std::string& dir) {
  {
    std::lock_guard<std::mutex> g(fM);
    fFolders.erase(std::remove(fFolders.begin(), fFolders.end(), dir), fFolders.end());
    fS.erase(std::remove_if(fS.begin(), fS.end(), [&](const Sample& s) { return s.folder == dir; }), fS.end());
  }
  changed(true);
}

int Library::rescan() {
  std::vector<std::string> fl = folders();
  std::vector<Sample> found;
  for (auto& d : fl) scanFolder(d, found);
  {
    std::lock_guard<std::mutex> g(fM);
    std::vector<Sample> next;
    std::sort(found.begin(), found.end(), byPath);
    found.erase(std::unique(found.begin(), found.end(), [](const Sample& a, const Sample& b) { return a.path == b.path; }), found.end());  // a folder inside another one of the user's
    for (auto& s : found) {
      const auto it = at(s.path);
      if (it != fS.end() && it->size == s.size && it->mtime == s.mtime) next.push_back(*it);
      else if (it != fS.end()) { Sample k = *it; k.size = s.size; k.mtime = s.mtime; k.a = Info(); k.snd.reset(); next.push_back(k); }
      else next.push_back(s);
    }
    fS.swap(next);
  }
  changed(true);
  fCv.notify_all();
  return (int)found.size();
}

std::vector<std::string> Library::folders() const { std::lock_guard<std::mutex> g(fM); return fFolders; }
size_t Library::size() const { std::lock_guard<std::mutex> g(fM); return fS.size(); }
std::vector<Library::File> Library::files() const {
  std::lock_guard<std::mutex> g(fM);
  std::vector<File> v;
  v.reserve(fS.size());
  for (auto& s : fS) v.push_back({s.path, s.name});
  return v;
}
std::vector<Sample> Library::all() const { std::lock_guard<std::mutex> g(fM); return fS; }
int Library::todo() const {
  std::lock_guard<std::mutex> g(fM);
  int n = 0;
  for (auto& s : fS) n += s.a.v == 0;
  return n;
}
bool Library::get(const std::string& path, Sample* out) const {
  std::lock_guard<std::mutex> g(fM);
  const auto it = at(path);
  if (it == fS.end()) return false;
  *out = *it;
  return true;
}

namespace {
std::vector<std::string> wordsOf(const std::string& text) {
  std::vector<std::string> words;
  std::string t = lower(text), w;
  for (char c : t + " ") {
    if (c == ' ') { if (!w.empty()) words.push_back(w); w.clear(); }
    else w += c;
  }
  return words;
}
bool passes(const Sample& s, const Query& q) {
  if (q.favOnly && !s.fav) return false;
  if (!q.kind.empty() && s.a.kind != q.kind) return false;
  if (q.color && !s.has(q.color)) return false;
  return !q.fitsOnly || fits(s.a, q.song).ok;
}
bool named(const Sample& s, const std::vector<std::string>& words) {
  if (words.empty()) return true;
  std::string hay = s.name + " " + U8(P8(s.path).parent_path().filename()) + " " + s.a.kind + " " + keyName(s.a.keyRoot, s.a.keyMode);
  for (auto& t : s.tags) hay += " " + t;
  for (auto& w : s.a.words) hay += " " + w;
  if (s.fav) hay += " fav favourite";
  if (s.a.bpm > 0) hay += " " + std::to_string((int)std::lround(s.a.bpm)) + "bpm";
  hay = lower(hay);
  for (auto& w : words) if (hay.find(w) == std::string::npos) return false;
  return true;
}
}  // namespace

std::vector<Sample> Library::search(const Query& q) const {
  const std::vector<std::string> words = wordsOf(q.text);
  std::vector<Sample> out;
  std::lock_guard<std::mutex> g(fM);
  for (auto& s : fS) {
    if (!passes(s, q) || !named(s, words)) continue;
    out.push_back(s);
    if (out.size() >= q.limit) break;
  }
  return out;
}

std::vector<SoundMatch> Library::soundMatches(const Query& q, const SoundAsk& ask, double cut, size_t most) const {
  std::vector<SoundMatch> out;
  if (ask.empty() || !most) return out;
  const std::vector<std::string> words = wordsOf(q.text);
  std::vector<std::pair<double, const Sample*>> found;
  std::lock_guard<std::mutex> g(fM);
  for (auto& s : fS)
    if (s.snd && s.snd->heard && passes(s, q)) found.push_back({ask.score(*s.snd), &s});
  std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first > b.first : a.second->path < b.second->path; });
  double best = 0;
  for (auto& [score, s] : found) {
    if (!out.empty() && score < best - cut) break;
    if (!words.empty() && named(*s, words)) continue;  // only the few at the top are asked for their names
    if (out.empty()) best = score;
    out.push_back({*s, true, score});
    if (out.size() >= most) break;
  }
  return out;
}

bool Sample::has(uint32_t c) const { return c && (color == c || std::find(more.begin(), more.end(), c) != more.end()); }
void Sample::put(uint32_t c, bool on) {
  if (!c || has(c) == on) return;
  if (on) { if (color) more.push_back(c); else color = c; return; }
  if (color != c) { more.erase(std::find(more.begin(), more.end(), c)); return; }
  color = more.empty() ? 0 : more[0];
  if (!more.empty()) more.erase(more.begin());
}

void Library::setFav(const std::string& path, bool on) {
  { std::lock_guard<std::mutex> g(fM); for (auto& s : fS) if (s.path == path) s.fav = on; fDirtySave = true; }
  changed();
}
void Library::setColor(const std::string& path, uint32_t c) {
  { std::lock_guard<std::mutex> g(fM); for (auto& s : fS) if (s.path == path) { s.color = c; s.more.clear(); } fDirtySave = true; }
  changed();
}
void Library::putColor(const std::string& path, uint32_t c, bool on) {
  { std::lock_guard<std::mutex> g(fM); for (auto& s : fS) if (s.path == path) s.put(c, on); fDirtySave = true; }
  changed();
}
void Library::clearColor(uint32_t c) {
  { std::lock_guard<std::mutex> g(fM); for (auto& s : fS) s.put(c, false); fDirtySave = true; }
  changed();
}
int Library::marked(bool fav, uint32_t c) const {
  std::lock_guard<std::mutex> g(fM);
  return (int)std::count_if(fS.begin(), fS.end(), [&](const Sample& s) { return fav ? s.fav : c ? s.has(c) : !s.color; });
}
std::vector<Sample> Library::allMarked(bool fav, uint32_t c) const {
  std::lock_guard<std::mutex> g(fM);
  std::vector<Sample> v;
  std::copy_if(fS.begin(), fS.end(), std::back_inserter(v), [&](const Sample& s) { return fav ? s.fav : c ? s.has(c) : !s.color; });
  return v;
}
void Library::addTag(const std::string& path, const std::string& tag) {
  std::string t = lower(tag);
  while (!t.empty() && t.back() == ' ') t.pop_back();
  while (!t.empty() && t.front() == ' ') t.erase(t.begin());
  if (t.empty()) return;
  {
    std::lock_guard<std::mutex> g(fM);
    for (auto& s : fS)
      if (s.path == path && std::find(s.tags.begin(), s.tags.end(), t) == s.tags.end()) s.tags.push_back(t);
    fDirtySave = true;
  }
  changed();
}
void Library::removeTag(const std::string& path, const std::string& tag) {
  {
    std::lock_guard<std::mutex> g(fM);
    for (auto& s : fS) if (s.path == path) s.tags.erase(std::remove(s.tags.begin(), s.tags.end(), tag), s.tags.end());
    fDirtySave = true;
  }
  changed();
}

std::vector<std::pair<Sample, double>> Library::similar(const std::string& path, size_t n, bool sameKind) const {
  std::lock_guard<std::mutex> g(fM);
  for (auto& s : fS) if (s.path == path) return closest(s, n, sameKind);
  return {};
}
std::vector<std::pair<Sample, double>> Library::similarTo(const Info& a, size_t n) const {
  std::lock_guard<std::mutex> g(fM);
  Sample s;
  s.a = a;
  return closest(s, n, false);
}
std::vector<std::pair<Sample, double>> Library::closest(const Sample& it, size_t n, bool sameKind) const {
  std::vector<std::pair<Sample, double>> out;
  const Sample* to = &it;
  if (to->a.fp.empty()) return out;
  const size_t D = to->a.fp.size();
  // the library's mean and spread per number (z-scores: each number counts by how unusual it is here)
  std::vector<double> m(D, 0), sd(D, 0);
  int c = 0;
  for (auto& s : fS) {
    if (s.a.fp.size() != D) continue;
    for (size_t i = 0; i < D; ++i) m[i] += s.a.fp[i];
    ++c;
  }
  if (c < 2) return out;
  for (auto& v : m) v /= c;
  for (auto& s : fS) {
    if (s.a.fp.size() != D) continue;
    for (size_t i = 0; i < D; ++i) sd[i] += (s.a.fp[i] - m[i]) * (s.a.fp[i] - m[i]);
  }
  for (auto& v : sd) v = std::max(0.05, std::sqrt(v / c));
  std::vector<double> w = fpWeights();
  w.resize(D, 1);
  double wsum = 0;
  for (double x : w) wsum += x;
  for (auto& s : fS) {
    if (&s == to || s.a.fp.size() != D) continue;
    if (sameKind && s.a.kind != to->a.kind) continue;
    double d = 0;
    for (size_t i = 0; i < D; ++i) {
      double z = (s.a.fp[i] - to->a.fp[i]) / sd[i];
      d += w[i] * z * z;
    }
    d = std::sqrt(d / wsum);
    out.push_back({s, 1 / (1 + d)});
  }
  std::sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.second > b.second; });
  if (out.size() > n) out.resize(n);
  return out;
}

bool Library::listenOne() {
  std::string path, name;
  {
    std::lock_guard<std::mutex> g(fM);
    for (auto& s : fS) if (s.a.v == 0) { path = s.path; name = s.name; break; }
  }
  if (path.empty()) return false;
  Pcm a;
  std::string err;
  Info info;
  if (decodeFile(path, a, 30, &err)) info = analyse(a, name);
  else info.v = -1;
  {
    std::lock_guard<std::mutex> g(fM);
    for (auto& s : fS) if (s.path == path) s.a = info;
    fDirtySave = true;
  }
  changed();
  return true;
}

// ---- what samples sound like
std::string Library::soundPath() const {
  if (fPath.empty()) return "";
  const size_t dot = fPath.rfind(".json");
  return (dot != std::string::npos && dot + 5 == fPath.size() ? fPath.substr(0, dot) : fPath) + ".sound";
}

void Library::setSoundListener(std::shared_ptr<SoundListener> l, const std::string& model) {
  std::vector<SoundEntry> es;
  bool read = false;
  {
    std::lock_guard<std::mutex> g(fM);
    read = l && fSoundModel != model;
  }
  if (read) {  // read without the lock: 100,000 samples are 60 MB
    std::string data;
    if (!soundPath().empty() && frame::readFile(soundPath(), &data)) unpackSounds(data, model, es);
  }
  {
    std::lock_guard<std::mutex> g(fM);
    if (read) {
      std::unordered_map<std::string_view, const SoundEntry*> by;
      by.reserve(es.size());
      for (auto& e : es) by.emplace(e.path, &e);
      for (auto& s : fS) {
        s.snd.reset();
        auto it = by.find(s.path);
        if (it != by.end() && it->second->size == s.size && it->second->mtime == s.mtime) s.snd = it->second->v;
      }
      fSoundModel = model;
    }
    fSound = std::move(l);
  }
  changed();
  fCv.notify_all();
}

Library::SoundCount Library::soundCount() const {
  std::lock_guard<std::mutex> g(fM);
  SoundCount c;
  for (auto& s : fS) if (s.a.v >= 0) { ++c.total; c.done += s.snd != nullptr; }
  return c;
}

bool Library::saveSounds() {
  const std::string to = soundPath();
  std::vector<SoundEntry> es;
  std::string model;
  {
    std::lock_guard<std::mutex> g(fM);
    model = fSoundModel;
    for (auto& s : fS) if (s.snd) es.push_back({s.path, s.size, s.mtime, s.snd});
  }
  return !to.empty() && !model.empty() && frame::writeFileAtomic(to, packSounds(model, es));
}

SoundListener::Heard Library::hearOne() {
  using Heard = SoundListener::Heard;
  std::shared_ptr<SoundListener> l;
  std::string path;
  double size = 0, mtime = 0;
  {
    std::lock_guard<std::mutex> g(fM);
    l = fSound;
    if (l) for (auto& s : fS) if (s.a.v == 1 && !s.snd) { path = s.path; size = s.size; mtime = s.mtime; break; }
  }
  if (path.empty()) return Heard::Later;
  auto v = std::make_shared<SoundVec>();
  const Heard h = l->hear(path, [this] { return fStop.load() || (fBusy && fBusy()); }, *v);
  std::lock_guard<std::mutex> g(fM);
  if (h == Heard::Broken) { if (fSound == l) fSound.reset(); return h; }
  if (h == Heard::Later || fSound != l) return Heard::Later;  // switched off, or another model, while it was heard
  v->heard = h == Heard::Yes;
  for (auto& s : fS) if (s.path == path && s.size == size && s.mtime == mtime) s.snd = v;
  return h;
}

int Library::hearNow(int max) {
  int n = 0;
  while (n < max) {
    const auto h = hearOne();
    if (h != SoundListener::Heard::Yes && h != SoundListener::Heard::Unreadable) break;
    ++n;
  }
  if (n) { saveSounds(); moreHeard(); }
  return n;
}

int Library::listenNow(int max) {
  int n = 0;
  while (n < max && listenOne()) ++n;
  if (n) save();
  return n;
}

void Library::startIdle(std::function<bool()> busy) {
#ifdef __EMSCRIPTEN__
  (void)busy;  // the browser build has no threads: no background listening there
  return;
#endif
  stopIdle();
  fBusy = std::move(busy);
  fStop = false;
  fThread = std::thread([this] { idleLoop(); });
}

void Library::stopIdle() {
  if (!fThread.joinable()) return;
  fStop = true;
  fCv.notify_all();
  fThread.join();
}

void Library::idleLoop() {
#if !defined(_WIN32) && !defined(__APPLE__)
  // low priority is the scheduler's business on Linux; macOS / Windows threads start at normal priority, which is fine
#endif
  int sinceSave = 0, heard = 0, shown = 0;  // since the last save of samples.json, of samples.sound, since the views were told
  std::shared_ptr<SoundListener> awake;     // the listener that has something in memory
  auto marked = [this] {  // stars, colours, tags or folders changed since the last look
    std::lock_guard<std::mutex> g(fM);
    return std::exchange(fDirtySave, false);
  };
  auto unheard = [this] {  // fM is held
    if (fSound) for (auto& s : fS) if (s.a.v == 1 && !s.snd) return true;
    return false;
  };
  while (!fStop) {
    const bool words = todo() > 0;
    bool sounds = false;
    if (!words) { std::lock_guard<std::mutex> g(fM); sounds = unheard(); }
    if (!words && !sounds) {
      if (marked() || sinceSave) { save(); sinceSave = 0; }
      if (heard) { saveSounds(); heard = 0; }
      if (shown) { moreHeard(); shown = 0; }
      if (awake) { awake->rest(); awake.reset(); }
      std::unique_lock<std::mutex> l(fM);
      fCv.wait_for(l, std::chrono::seconds(5), [this, &unheard] {
        if (fStop) return true;
        for (auto& s : fS) if (s.a.v == 0) return true;
        return unheard();
      });
      continue;
    }
    if (fBusy && fBusy()) {  // the transport plays: listen later
      fWaits.fetch_add(1);
      std::unique_lock<std::mutex> l(fM);
      fCv.wait_for(l, std::chrono::milliseconds(400), [this] { return fStop.load(); });
      continue;
    }
    if (words) {
      if (listenOne() && ++sinceSave >= 25) { save(); sinceSave = 0; }
      continue;
    }
    if (sinceSave) { save(); sinceSave = 0; }
    { std::lock_guard<std::mutex> g(fM); awake = fSound; }
    const auto h = hearOne();
    if (h == SoundListener::Heard::Later) {
      std::unique_lock<std::mutex> l(fM);
      fCv.wait_for(l, std::chrono::milliseconds(100), [this] { return fStop.load(); });
    }
    if (h == SoundListener::Heard::Later || h == SoundListener::Heard::Broken) continue;
    if (++heard >= 300) { saveSounds(); heard = 0; }
    if (++shown >= 25) { moreHeard(); shown = 0; }  // not after every one: the views build their lists anew
  }
  if (marked() || sinceSave) save();
  if (heard) saveSounds();
}

frame::Json Library::toJson() const {
  std::lock_guard<std::mutex> g(fM);
  frame::Json j = frame::Json::object();
  j.set("v", 1);
  frame::Json F = frame::Json::array();
  for (auto& f : fFolders) F.push(f);
  j.set("folders", F);
  frame::Json S = frame::Json::array();
  for (auto& s : fS) {
    frame::Json o = frame::Json::object();
    o.set("path", s.path).set("name", s.name).set("folder", s.folder).set("size", s.size).set("mtime", s.mtime);
    if (s.fav) o.set("fav", true);
    if (s.color) o.set("color", (double)s.color);
    if (!s.more.empty()) { frame::Json m = frame::Json::array(); for (uint32_t c : s.more) m.push((double)c); o.set("colors", m); }
    if (!s.tags.empty()) { frame::Json t = frame::Json::array(); for (auto& x : s.tags) t.push(x); o.set("tags", t); }
    if (s.a.v) {
      frame::Json a = frame::Json::object();
      a.set("v", s.a.v).set("d", s.a.d).set("bpm", s.a.bpm).set("kind", s.a.kind).set("kr", s.a.keyRoot).set("km", s.a.keyMode)
          .set("kc", s.a.keyConf).set("br", s.a.br).set("pu", s.a.pu).set("nz", s.a.nz).set("lo", s.a.lo).set("tn", s.a.tn)
          .set("ai", s.a.ai).set("hits", s.a.hits).set("pk", s.a.peaks);
      frame::Json fp = frame::Json::array();
      for (double v : s.a.fp) fp.push(v);
      a.set("fp", fp);
      frame::Json w = frame::Json::array();
      for (auto& x : s.a.words) w.push(x);
      a.set("words", w);
      o.set("a", a);
    }
    S.push(o);
  }
  j.set("samples", S);
  return j;
}

void Library::fromJson(const frame::Json& j) {
  std::lock_guard<std::mutex> g(fM);
  fFolders.clear();
  fS.clear();
  if (auto* F = j.find("folders")) for (auto& f : F->a) fFolders.push_back(f.str());
  if (auto* S = j.find("samples"))
    for (auto& o : S->a) {
      Sample s;
      s.path = o.get("path");
      if (s.path.empty()) continue;
      s.name = o.get("name");
      s.folder = o.get("folder");
      s.size = o.getNum("size");
      s.mtime = o.getNum("mtime");
      if (auto* f = o.find("fav")) s.fav = f->boolean();
      s.color = (uint32_t)o.getNum("color");
      if (auto* m = o.find("colors")) for (auto& x : m->a) s.put((uint32_t)x.num(), true);
      if (auto* t = o.find("tags")) for (auto& x : t->a) s.tags.push_back(x.str());
      if (auto* a = o.find("a")) {
        s.a.v = (int)a->getNum("v");
        s.a.d = a->getNum("d");
        s.a.bpm = a->getNum("bpm");
        s.a.kind = a->get("kind");
        s.a.keyRoot = (int)a->getNum("kr", -1);
        s.a.keyMode = (int)a->getNum("km");
        s.a.keyConf = a->getNum("kc");
        s.a.br = a->getNum("br"); s.a.pu = a->getNum("pu"); s.a.nz = a->getNum("nz");
        s.a.lo = a->getNum("lo"); s.a.tn = a->getNum("tn"); s.a.ai = a->getNum("ai");
        s.a.hits = (int)a->getNum("hits");
        s.a.peaks = a->get("pk");
        if (auto* fp = a->find("fp")) for (auto& x : fp->a) s.a.fp.push_back(x.num());
        if (auto* w = a->find("words")) for (auto& x : w->a) s.a.words.push_back(x.str());
      }
      fS.push_back(std::move(s));
    }
  std::sort(fS.begin(), fS.end(), byPath);
  changed(true);
}

bool Library::save() const {
  if (fPath.empty()) return false;
  return frame::writeFileAtomic(fPath, toJson().dump());
}

bool Library::load() {
  std::string t;
  if (fPath.empty() || !frame::readFile(fPath, &t)) return false;
  bool ok = false;
  frame::Json j = frame::Json::parse(t, &ok);
  if (!ok) return false;
  fromJson(j);
  fCv.notify_all();
  return true;
}

}  // namespace fn::smp
