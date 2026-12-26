// Fortuan Native: finding samples by how they sound, the maths (see sound_math.h).
#include "samples/sound_math.h"

#include "../../dsp/al_fft.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <climits>

#include "frame/json.h"

namespace fn::smp {

namespace {
constexpr int kFft = 1024, kHop = 480, kBins = kFft / 2 + 1;
constexpr double kPi = 3.14159265358979323846, kLow = 50, kHigh = 14000;

// the slaney mel scale: straight up to 1 kHz, logarithmic above
double melOf(double hz) { return hz < 1000 ? 3 * hz / 200 : 15 + std::log(hz / 1000) * (27 / std::log(6.4)); }
double hzOf(double mel) { return mel < 15 ? 200 * mel / 3 : 1000 * std::exp(std::log(6.4) / 27 * (mel - 15)); }

void utf8(std::string& o, unsigned c) {
  if (c < 0x80) o += (char)c;
  else { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
}
}  // namespace

// ------------------------------------------------------------------------------------------------- the front end
SoundFront::SoundFront() {
  fWin.resize(kFft);
  for (int i = 0; i < kFft; ++i) fWin[(size_t)i] = 0.5 - 0.5 * std::cos(2 * kPi * i / kFft);
  double at[kSoundMels + 2];
  const double lo = melOf(kLow), hi = melOf(kHigh);
  for (int i = 0; i < kSoundMels + 2; ++i) at[i] = hzOf(lo + (hi - lo) * i / (kSoundMels + 1));
  for (int m = 0; m < kSoundMels; ++m) {
    Band b;
    for (int k = 0; k < kBins; ++k) {
      const double hz = (double)k * kSoundRate / kFft;
      const double up = (hz - at[m]) / (at[m + 1] - at[m]), down = (at[m + 2] - hz) / (at[m + 2] - at[m + 1]);
      const double w = std::min(up, down);
      if (!(w > 0)) continue;
      if (b.w.empty()) b.from = k;
      b.w.push_back(w * 2 / (at[m + 2] - at[m]));  // each filter's area is 1
    }
    fBands.push_back(std::move(b));
  }
}

std::vector<float> SoundFront::levels(const float* in, size_t n) const {
  std::vector<float> out((size_t)kSoundFrames * kSoundMels, -100.f);
  if (!n) return out;
  // whole repeats, then silence up to 10 s
  constexpr size_t N = (size_t)kSoundWindow, P = kFft / 2;
  std::vector<double> x(N + 2 * P, 0.0);
  const size_t used = n >= N ? N : N / n * n;
  for (size_t i = 0; i < used; ++i) x[P + i] = in[i % n];
  for (size_t i = 0; i < P; ++i) {  // the edges mirrored
    x[i] = x[2 * P - i];
    x[P + N + i] = x[P + N - 2 - i];
  }
  al::dsp::RealFft<double> fft(kFft);
  std::vector<double> f(kFft), pw(kBins);
  std::vector<std::complex<double>> X(kBins);
  for (int t = 0; t < kSoundFrames; ++t) {
    const double* s = x.data() + (size_t)t * kHop;
    for (int i = 0; i < kFft; ++i) f[(size_t)i] = s[i] * fWin[(size_t)i];
    fft.forward(f.data(), X.data());
    for (int k = 0; k < kBins; ++k) pw[(size_t)k] = al::dsp::power(X[(size_t)k]);
    float* o = out.data() + (size_t)t * kSoundMels;
    for (int m = 0; m < kSoundMels; ++m) {
      const Band& b = fBands[(size_t)m];
      double e = 0;
      for (size_t k = 0; k < b.w.size(); ++k) e += pw[(size_t)b.from + k] * b.w[k];
      o[m] = (float)(10 * std::log10(std::max(1e-10, e)));
    }
  }
  return out;
}

std::vector<size_t> soundWindows(size_t n) {
  constexpr size_t W = (size_t)kSoundWindow, most = 6 * W, spare = (size_t)kSoundRate;  // a rest under a second gets no window of its own
  n = std::min(n, most);
  if (n <= W + spare) return {0};
  const size_t k = std::min<size_t>(4, (n - spare + W - 1) / W);
  std::vector<size_t> at;
  for (size_t i = 0; i < k; ++i) at.push_back((n - W) * i / (k - 1));
  return at;
}

// ------------------------------------------------------------------------------------------------- the words
bool WordPieces::load(const std::string& vocab, const std::string& merges, std::string& err) {
  fIds.clear();
  fRank.clear();
  // GPT-2's table: the visible characters stand for themselves, the other bytes for characters from U+0100 on
  unsigned next = 256;
  for (unsigned b = 0; b < 256; ++b) {
    const bool plain = (b >= 33 && b <= 126) || (b >= 161 && b <= 172) || (b >= 174);
    fByte[b].clear();
    utf8(fByte[b], plain ? b : next++);
  }
  bool ok = false;
  const frame::Json v = frame::Json::parse(vocab, &ok);
  if (!ok || v.type != frame::Json::Obj) { err = "the word list is damaged"; return false; }
  fIds.reserve(v.o.size());
  for (auto& [k, id] : v.o) fIds.emplace(k, (int)id.num());
  int rank = 0;
  for (size_t i = 0; i < merges.size();) {
    size_t e = merges.find('\n', i);
    if (e == std::string::npos) e = merges.size();
    size_t end = e;
    if (end > i && merges[end - 1] == '\r') --end;
    std::string line = merges.substr(i, end - i);
    i = e + 1;
    if (line.empty() || line.rfind("#version", 0) == 0) continue;
    fRank.emplace(std::move(line), rank++);
  }
  if (fRank.empty()) { fIds.clear(); err = "the word list is damaged"; return false; }
  return true;
}

// the vocabulary's own way to cut text, in its order of choice: 's 't 're 've 'm 'll 'd, letters, digits, other signs (each
// with one space before it), then the spaces left over. Everything outside ASCII counts as a letter
std::vector<std::string_view> WordPieces::split(std::string_view s) {
  enum { Space, Letter, Digit, Sign };
  auto kind = [&](size_t i) {
    const unsigned char c = (unsigned char)s[i];
    if (c == ' ' || (c >= 9 && c <= 13)) return Space;
    if (c >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return Letter;
    return c >= '0' && c <= '9' ? Digit : Sign;
  };
  std::vector<std::string_view> out;
  for (size_t i = 0; i < s.size();) {
    size_t e = 0;
    if (s[i] == '\'')
      for (std::string_view t : {"'s", "'t", "'re", "'ve", "'m", "'ll", "'d"})
        if (s.substr(i, t.size()) == t) { e = i + t.size(); break; }
    if (!e) {
      const size_t a = s[i] == ' ' && i + 1 < s.size() && kind(i + 1) != Space ? i + 1 : i;
      const auto k = kind(a);
      e = a + 1;
      while (e < s.size() && kind(e) == k) ++e;
      if (k == Space && e < s.size() && e - i > 1) --e;  // the last space belongs to the word behind it
    }
    out.push_back(s.substr(i, e - i));
    i = e;
  }
  return out;
}

void WordPieces::piece(std::string_view word, std::vector<int64_t>& out) const {
  std::vector<std::string> p;
  for (char c : word) p.push_back(fByte[(unsigned char)c]);
  while (p.size() > 1) {  // the pair that comes first in the list is joined, wherever it stands, until none is left
    int best = INT_MAX;
    size_t at = 0;
    for (size_t i = 0; i + 1 < p.size(); ++i) {
      auto it = fRank.find(p[i] + " " + p[i + 1]);
      if (it != fRank.end() && it->second < best) { best = it->second; at = i; }
    }
    if (best == INT_MAX) break;
    const std::string l = p[at], r = p[at + 1];
    std::vector<std::string> n;
    for (size_t i = 0; i < p.size(); ++i) {
      if (i + 1 < p.size() && p[i] == l && p[i + 1] == r) { n.push_back(l + r); ++i; }
      else n.push_back(std::move(p[i]));
    }
    p.swap(n);
  }
  for (auto& x : p) {
    auto it = fIds.find(x);
    out.push_back(it != fIds.end() ? it->second : 3);  // 3 = unknown
  }
}

std::vector<int64_t> WordPieces::ids(const std::string& text, size_t most) const {
  std::vector<int64_t> v{0};
  for (std::string_view w : split(std::string_view(text).substr(0, 4096))) {
    if (v.size() + 1 >= most) break;
    piece(w, v);
  }
  if (v.size() + 1 > most) v.resize(most - 1);
  v.push_back(2);
  return v;
}

std::vector<std::string> soundTexts(const std::string& w) {
  return {"This is a sound of " + w + ".", "A sound clip of " + w + ".", "A recording of " + w + ".", w + "."};
}

std::string soundQuery(const std::string& typed) {
  std::string o;
  for (char ch : typed.substr(0, 512)) {
    const unsigned char c = (unsigned char)ch;
    if (c == ' ' || (c >= 9 && c <= 13)) { if (!o.empty() && o.back() != ' ') o += ' '; }
    else o += c >= 'A' && c <= 'Z' ? (char)(c + 32) : ch;
  }
  while (!o.empty() && o.back() == ' ') o.pop_back();
  return o.size() < 2 ? std::string() : o;
}

const std::vector<std::string>& soundBank() {
  static const std::vector<std::string> B = {
      "kick drum", "snare drum", "hi-hat", "clap", "cymbal crash", "tom drum", "shaker", "tambourine", "cowbell", "conga",
      "drum loop", "bass guitar", "sub bass", "synth bass", "electric guitar", "acoustic guitar", "piano", "electric piano",
      "organ", "strings", "violin", "cello", "brass", "trumpet", "saxophone", "flute", "bell", "chime", "synth pad",
      "synth lead", "arpeggio", "pluck", "choir", "male voice", "female voice", "speech", "whisper", "shout", "laughter",
      "scream", "singing", "rap vocal", "vinyl crackle", "tape hiss", "white noise", "static", "hum", "drone", "riser",
      "downlifter", "impact", "explosion", "whoosh", "swoosh", "laser", "zap", "glitch", "beep", "alarm", "siren",
      "car engine", "car horn", "motorcycle", "train", "airplane", "helicopter", "traffic", "footsteps", "door slam",
      "door creak", "knock", "glass breaking", "metal clang", "wood hit", "paper rustle", "keys jingling", "coins",
      "typing on a keyboard", "mouse click", "phone ringing", "clock ticking", "camera shutter", "water dripping",
      "pouring water", "river", "ocean waves", "rain", "thunder", "wind", "fire crackling", "birds singing", "crickets",
      "dog barking", "cat meowing", "cow", "horse", "crowd", "applause", "cheering", "children playing",
      "restaurant ambience", "city street", "forest", "cave", "room tone", "heartbeat", "breathing", "cough", "gunshot",
      "sword", "punch", "engine revving", "machine", "drill", "saw", "hammer", "robot", "video game sound", "cartoon sound",
      "orchestra hit", "guitar chord", "reverb tail", "feedback", "radio", "telephone voice", "music", "silence",
  };
  return B;
}

// ------------------------------------------------------------------------------------------------- the vectors
bool toUnit(std::vector<float>& v) {
  double s = 0;
  for (float x : v) s += (double)x * x;
  if (!(s > 0) || !std::isfinite(s)) return false;
  const float g = (float)(1 / std::sqrt(s));
  for (float& x : v) x *= g;
  return true;
}

SoundVec soundVec(const std::vector<float>& u, float base) {
  SoundVec v;
  if (u.size() != (size_t)kSoundDim) return v;
  for (int i = 0; i < kSoundDim; ++i) v.q[i] = (int8_t)std::clamp((int)std::lround(u[(size_t)i] * 127), -127, 127);
  v.base = base;
  v.heard = true;
  return v;
}

namespace { constexpr float kAsk = 16384; }  // 127 * 16384 stays under 2^31 for the sum of two unit vectors' products
SoundAsk::SoundAsk(const std::vector<float>& u) {
  if (u.size() != (size_t)kSoundDim) return;
  q.resize(u.size());
  for (size_t i = 0; i < u.size(); ++i) q[i] = (int16_t)std::clamp((int)std::lround(u[i] * kAsk), -16384, 16384);
}
double SoundAsk::closeness(const SoundVec& v) const {
  if (q.empty()) return 0;
  const int16_t* a = q.data();
  int32_t s = 0;
  for (int i = 0; i < kSoundDim; ++i) s += (int32_t)a[i] * (int32_t)v.q[i];
  return (double)s / (127.0 * kAsk);
}

// ------------------------------------------------------------------------------------------------- the side file
// "FNSOUND1", the numbers per sound (4 bytes), the model's name (4 bytes length + text), how many (4 bytes), then per
// sample: path (4 bytes length + text), size and mtime (8 bytes each), base (4 bytes), the 512 numbers. Everything
// little-endian. A sample that could not be read is not in it: the next start tries again (its drive may be back).
namespace {
const char kMagic[] = "FNSOUND1";
void put32(std::string& o, uint32_t v) { for (int i = 0; i < 4; ++i) o += (char)(v >> (8 * i)); }
void put64(std::string& o, double d) {
  uint64_t v;
  std::memcpy(&v, &d, 8);
  for (int i = 0; i < 8; ++i) o += (char)(v >> (8 * i));
}
void putText(std::string& o, const std::string& s) { put32(o, (uint32_t)s.size()); o += s; }
struct Reader {
  const std::string& d;
  size_t i = 0;
  bool ok = true;
  bool has(size_t n) { return ok = ok && d.size() - i >= n; }
  uint32_t u32() {
    if (!has(4)) return 0;
    uint32_t v = 0;
    for (int k = 0; k < 4; ++k) v |= (uint32_t)(uint8_t)d[i++] << (8 * k);
    return v;
  }
  double f64() {
    if (!has(8)) return 0;
    uint64_t v = 0;
    for (int k = 0; k < 8; ++k) v |= (uint64_t)(uint8_t)d[i++] << (8 * k);
    double x;
    std::memcpy(&x, &v, 8);
    return x;
  }
  std::string text() {
    const uint32_t n = u32();
    if (!has(n)) return {};
    std::string s = d.substr(i, n);
    i += n;
    return s;
  }
};
}  // namespace

std::string packSounds(const std::string& model, const std::vector<SoundEntry>& es) {
  std::string o(kMagic, 8);
  o.reserve(64 + es.size() * (kSoundDim + 128));
  put32(o, (uint32_t)kSoundDim);
  putText(o, model);
  uint32_t n = 0;
  for (auto& e : es) n += e.v && e.v->heard;
  put32(o, n);
  for (auto& e : es) {
    if (!e.v || !e.v->heard) continue;
    putText(o, e.path);
    put64(o, e.size);
    put64(o, e.mtime);
    uint32_t b;
    std::memcpy(&b, &e.v->base, 4);
    put32(o, b);
    o.append((const char*)e.v->q, kSoundDim);
  }
  return o;
}

bool unpackSounds(const std::string& data, const std::string& model, std::vector<SoundEntry>& out) {
  out.clear();
  if (data.size() < 8 || data.compare(0, 8, kMagic, 8) != 0) return false;
  Reader r{data, 8};
  if (r.u32() != (uint32_t)kSoundDim || r.text() != model || !r.ok) return false;
  const uint32_t n = r.u32();
  if (!r.ok) return false;
  for (uint32_t k = 0; k < n; ++k) {
    SoundEntry e;
    e.path = r.text();
    e.size = r.f64();
    e.mtime = r.f64();
    const uint32_t b = r.u32();
    if (!r.has((size_t)kSoundDim)) break;
    auto v = std::make_shared<SoundVec>();
    std::memcpy(&v->base, &b, 4);
    v->heard = true;
    std::memcpy(v->q, data.data() + r.i, kSoundDim);
    r.i += kSoundDim;
    if (!std::isfinite(v->base)) continue;
    e.v = std::move(v);
    out.push_back(std::move(e));
  }
  return true;
}

}  // namespace fn::smp
