// Fortuan Native (task NUI stage 15b): AI voices (voice.h), ported from desktop/voice-ai.js + voice-ai-worker.js.
#include "ai/voice.h"
#include "core/safe_text.h"
#include "../../dsp/al_level.h"
#include "../../dsp/al_fft.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <chrono>
#include <cmath>
#include <complex>
#include <filesystem>
#include <fstream>
#include <random>
#include <thread>

#include "frame/json.h"

namespace fs = std::filesystem;

namespace fn::ai {

namespace {
const char* kRev = "1be2e319a10a88ff2d268eb1ec2977740df729f2";

struct BuiltIn { const char *id, *name, *from; double hz, scale; const char* b64; };
// the page's VAIB table (index.html, task Z2): each blend's tone colour at 0 semitones, int8 * scale, base64
const BuiltIn kBuiltIn[] = {
    {"b:low", "Low blend", "blend of 11 singers", 139.3, 0.0437035,
     "AAod+vcP9gL/Hvb7BBIH+PkI7O36EwL+AezzAfv7+vb19hwF7f0S/e75Cv38+egDBQb5BAf4/+j+7O4GEfj+/Aj2ART/+7wE9/0T/wL08xIJAhry/uv3+wT48/4G+/cA9wIUDvr4Bgf7BRPpAgy+9hgAEuz+FRf3Evvt9uyBAPj/Csb97gwB+eoL9Aj3AfcDCBEKA//5FAbz9wn19/YMDBH37g0DEfX/9PP8+voUGv4C7xHjFgb8+g/0BeYKAhf2AxTnl/f+8Ani7BH2Fwfz+OcDD/H4BAf+7/AGAA3/Dvv1D/wIAA8Q/QkHDQkA8wMY/hD4Dwrr5wYSBBT7CwwMEw=="},
    {"b:high", "High blend", "blend of 6 singers", 239.07, 0.0400711,
     "FhAi/gcE9/MMGgP39xQR8QAFCOEE+wEU9Pzj/AD37fr07B732vQLC/MCD/wFBar6DAEEt/sH9w4D7e4GGPD18QPy/ggN+s389O0eDfv59g8CAg38+vPvA/kG+g4H9PP65fsOAvj5/Qr+/Cfr//sq7QT2D/sOBwruMw/x3v+BDPTvAef4/A4B9vEO9fz6Cvn5/gUEKAj6HPno9PfzBfEL+wIA4wLyFwEDBeYD7f8aGPf3+gHzDPzy/hXyAPoLBvj2DgTi2PUL3wrq7Q0EIQvr/e39A/f2EAMC+P0E/AL7AwMAAvYL9vsgDgkPEe3z9AoIBx3zBg0B9gkG5wQA/xAJDA=="},
    {"b:mixed", "Mixed blend", "blend of 17 singers", 168.56, 0.046043,
     "CQsd/PwL+vsFIfv6AQkL8vsJ9ej7CQAC/fDu+/v7+vbz8xr86QARAfH8Bv4EANIEAAn66gH/AvUC7esGDPL+/APyAg4B/sMJ8PEUAgD18g4KBBPwAO70+wH38wQG9vb89P4XD/36BAP0ABXlAQfi8A/7EvICDRfyFgPw8viBA/n7CtP69QYA9+4G+AX3BvsAAgwIDAb7FgPz+AT4/PAMCA//7AoBD/kA+O798/oTFPn/7ArpFQT9/hDyAuwHAhL4BBDjr/wD7Arq7hb6GQXx+ekGEfb2CAb88vID/gn+DP77DfoH/AgTBwYKDfr+9AUQAhP2Cgnu7gQL+w79Dg4JEA=="},
};

std::vector<uint8_t> unb64(const std::string& s) {
  auto val = [](char c) -> int {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    return c == '+' ? 62 : c == '/' ? 63 : -1;
  };
  std::vector<uint8_t> o;
  int buf = 0, bits = 0;
  for (char c : s) {
    const int v = val(c);
    if (v < 0) continue;
    buf = (buf << 6) | v;
    bits += 6;
    if (bits >= 8) { bits -= 8; o.push_back((uint8_t)((buf >> bits) & 0xff)); }
  }
  return o;
}

std::string safeId(const std::string& id) {
  std::string o;
  for (char c : id) if (std::isalnum((unsigned char)c) || c == '_' || c == '-') o += c;
  return o;
}
}  // namespace

const std::vector<ModelFile>& VoiceAi::files() {
  static const std::vector<ModelFile> f = [] {
    const std::string base = std::string("https://huggingface.co/moonbox-dev/OpenVoiceV2-ONNX/resolve/") + kRev + "/fp16/";
    std::vector<ModelFile> v;
    v.push_back({"openvoice-v2-fp16", "converter.onnx", base + "converter.onnx", "22a79ab872d1fd3b9da5853f7725b97fddac1a6eee18f8478ea5d010973fa4c3", "", 64.3,
                 "MIT (OpenVoice V2, MyShell; ONNX export moonbox-dev)"});
    v.push_back({"openvoice-v2-fp16", "ref_encoder.onnx", base + "ref_encoder.onnx", "50742432520f98aabe70148674109fbe66a33f3a73fa5cd014edd600830b6321", "", 1.6,
                 "MIT (OpenVoice V2, MyShell; ONNX export moonbox-dev)"});
    return v;
  }();
  return f;
}

VoiceAi::VoiceAi(ModelStore& s, std::string platform, std::string dir) : fStore(s), fPlat(std::move(platform)), fVoices(std::move(dir) + "/voice-ai/voices") {}

bool VoiceAi::installed() const {
  if (!fStore.installed(ModelStore::onnxRuntime(fPlat))) return false;
  for (auto& f : files()) if (!fStore.installed(f)) return false;
  return true;
}

double VoiceAi::downloadMb() const {
  double mb = 0;
  const ModelFile rt = ModelStore::onnxRuntime(fPlat);
  if (!fStore.installed(rt)) mb += rt.mb;
  for (auto& f : files()) if (!fStore.installed(f)) mb += f.mb;
  return mb;
}

bool VoiceAi::ready(const Progress& p, const std::atomic<bool>& cancel, std::string& err) {
  std::lock_guard<std::mutex> g(fM);
  if (fEnc && fConv) return true;
  const ModelFile rt = ModelStore::onnxRuntime(fPlat);
  if (!OnnxRuntime::loaded()) {
    if (!fStore.fetch(rt, p, cancel, err)) return false;
    if (!OnnxRuntime::load(fStore.pathOf(rt), err)) return false;
  }
  for (auto& f : files()) if (!fStore.fetch(f, p, cancel, err)) return false;
  const int threads = (int)std::max(1u, std::min(8u, std::thread::hardware_concurrency()));
  fEnc = OnnxRuntime::loaded()->open(fStore.pathOf(files()[1]), threads, err);
  if (!fEnc) return false;
  fConv = OnnxRuntime::loaded()->open(fStore.pathOf(files()[0]), threads, err);
  return fConv != nullptr;
}

bool VoiceAi::runs(ModelRun& enc, ModelRun& conv, std::string& err) {
  if (encRun && convRun) { enc = encRun; conv = convRun; return true; }
  std::atomic<bool> no{false};
  if (!ready(nullptr, no, err)) return false;
  OnnxSession* e = fEnc.get();
  OnnxSession* c = fConv.get();
  enc = [e](const std::vector<std::pair<std::string, const Tensor*>>& in, std::vector<Tensor>& o, std::string& er) {
    auto named = in;
    named[0].first = e->inputs().at(0);
    return e->run(named, {e->outputs().at(0)}, o, er);
  };
  conv = [c](const std::vector<std::pair<std::string, const Tensor*>>& in, std::vector<Tensor>& o, std::string& er) {
    return c->run(in, {c->outputs().at(0)}, o, er);
  };
  return true;
}

// ---- voices
std::vector<Voice> VoiceAi::voices() const {
  std::vector<Voice> out;
  for (auto& b : kBuiltIn) {
    Voice v;
    v.id = b.id;
    v.name = b.name;
    v.from = b.from;
    v.hz = b.hz;
    v.builtin = true;
    for (uint8_t q : unb64(b.b64)) v.se.push_back((float)((int8_t)q * b.scale));
    out.push_back(std::move(v));
  }
  std::vector<std::pair<double, Voice>> saved;
  std::error_code ec;
  for (auto& e : fs::directory_iterator(fs::u8path(fVoices), ec)) {
    if (e.path().extension() != ".json") continue;
    std::ifstream in(e.path());
    bool ok = false;
    frame::Json j = frame::Json::parse(std::string((std::istreambuf_iterator<char>(in)), {}), &ok);
    if (!ok) continue;
    Voice v;
    v.id = j.get("id");
    v.name = j.get("name", "Voice");
    v.from = j.get("from");
    v.hz = j.getNum("hz");
    if (auto* se = j.find("se")) for (auto& x : se->a) v.se.push_back((float)x.num());
    if (v.id.empty() || v.se.size() != 256) continue;
    saved.push_back({j.getNum("made"), std::move(v)});
  }
  std::sort(saved.begin(), saved.end(), [](auto& a, auto& b) { return a.first > b.first; });
  for (auto& [m, v] : saved) out.push_back(std::move(v));
  return out;
}

bool VoiceAi::saveVoice(Voice& v, std::string& err) {
  std::error_code ec;
  fs::create_directories(fs::u8path(fVoices), ec);
  const double made = (double)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
  if (v.id.empty()) {
    std::mt19937 r((uint32_t)made ^ (uint32_t)(uintptr_t)&v);
    const char* hex = "0123456789abcdef";
    v.id = "v";
    for (int i = 0; i < 10; ++i) v.id += hex[r() & 15];
  }
  frame::Json j = frame::Json::object();
  j.set("id", v.id);
  j.set("name", utf8::cut(v.name, 60));
  j.set("from", utf8::cut(v.from, 120));
  j.set("made", made);
  j.set("hz", v.hz);
  j.set("model", "openvoice-v2-fp16");
  frame::Json se = frame::Json::array();
  for (float x : v.se) se.push((double)x);
  j.set("se", se);
  std::ofstream f(fs::u8path(fVoices + "/" + safeId(v.id) + ".json"));
  f << j.dump();
  if (!f) { err = "cannot save the voice in " + fVoices; return false; }
  return true;
}

bool VoiceAi::removeVoice(const std::string& id) {
  std::error_code ec;
  return fs::remove(fs::u8path(fVoices + "/" + safeId(id) + ".json"), ec);
}

// ---- the maths (voice-ai-worker.js)
std::vector<float> VoiceAi::spectrogram(const std::vector<float>& x, int& T) {
  const int N = (int)x.size(), PAD = (NFFT - HOP) / 2, L = N + 2 * PAD;
  T = std::max(1, 1 + (L - NFFT) / HOP);
  static const std::vector<double> win = [] {
    std::vector<double> w(NFFT);
    for (int i = 0; i < NFFT; ++i) w[i] = 0.5 - 0.5 * std::cos(2 * kPi * i / NFFT);
    return w;
  }();
  auto at = [&](int i) -> float {
    int k = i - PAD;
    if (N < 2) return 0;
    while (k < 0 || k >= N) {
      if (k < 0) k = -k;
      if (k >= N) k = 2 * (N - 1) - k;
    }
    return x[k];
  };
  std::vector<float> d((size_t)NB * T);
  al::dsp::RealFft<double> fft(NFFT);
  std::vector<double> x1(NFFT);
  std::vector<std::complex<double>> b(NFFT / 2 + 1);
  for (int t = 0; t < T; ++t) {
    const int o = t * HOP;
    for (int i = 0; i < NFFT; ++i) x1[i] = at(o + i) * win[i];
    fft.forward(x1.data(), b.data());
    for (int k = 0; k < NB; ++k) d[(size_t)k * T + t] = (float)std::sqrt(al::dsp::power(b[k]) + 1e-6);
  }
  return d;
}

std::vector<float> VoiceAi::noise(int t0, int T) {
  std::vector<float> n((size_t)192 * T);
  for (int t = 0; t < T; ++t) {
    uint32_t s = (uint32_t)((uint64_t)(t0 + t) * 2654435761ull + 0x9e3779b9ull);
    auto rnd = [&s]() -> double {
      s += 0x6D2B79F5u;
      uint32_t z = s;
      z = (z ^ (z >> 15)) * (z | 1u);
      z ^= z + (z ^ (z >> 7)) * (z | 61u);
      return ((double)(z ^ (z >> 14)) + 0.5) / 4294967296.0;
    };
    for (int c = 0; c < 192; c += 2) {
      const double u = rnd(), v = rnd(), r = std::sqrt(-2 * std::log(u));
      n[(size_t)c * T + t] = (float)(r * std::cos(2 * kPi * v));
      n[(size_t)(c + 1) * T + t] = (float)(r * std::sin(2 * kPi * v));
    }
  }
  return n;
}

bool VoiceAi::embed(const ModelRun& enc, const std::vector<float>& x22, std::vector<float>& se, std::string& err) {
  int T = 0;
  std::vector<float> d = spectrogram(x22, T);
  std::vector<double> E(T);
  double mx = 0;
  for (int t = 0; t < T; ++t) {
    double s = 0;
    for (int k = 0; k < NB; ++k) { const double v = d[(size_t)k * T + t]; s += v * v; }
    E[t] = s;
    mx = std::max(mx, s);
  }
  // frames quieter than 45 dB under the loudest are left out (pauses say nothing about the voice)
  std::vector<int> keep;
  for (int t = 0; t < T; ++t) if (E[t] > mx * 3.2e-5) keep.push_back(t);
  if (keep.size() < 40) { keep.clear(); for (int t = 0; t < T; ++t) keep.push_back(t); }
  Tensor a;
  a.shape = {1, (int64_t)keep.size(), NB};
  a.data.resize(keep.size() * NB);
  for (size_t j = 0; j < keep.size(); ++j)
    for (int k = 0; k < NB; ++k) a.data[j * NB + k] = d[(size_t)k * T + keep[j]];
  std::vector<Tensor> o;
  if (!enc({{"spec", &a}}, o, err)) return false;
  if (o.empty() || o[0].data.size() < 256) { err = "the voice model gave no tone colour"; return false; }
  se.assign(o[0].data.begin(), o[0].data.begin() + 256);
  return true;
}

// in chunks of 4 s with 0.75 s of context on each side (measured on the page: from 0.5 s of context on, chunked = whole file)
bool VoiceAi::convert(const ModelRun& conv, const std::vector<float>& x22, const std::vector<float>& src, const std::vector<float>& tgt,
                      std::vector<float>& y, const std::function<void(double)>& p, const std::atomic<bool>& cancel, std::string& err) {
  if (src.size() != 256 || tgt.size() != 256) { err = "a tone colour needs 256 numbers"; return false; }
  const size_t N = x22.size();
  int T = 0;
  std::vector<float> d = spectrogram(x22, T);
  const int L = (int)std::lround(4.0 * kVoiceSr / HOP), C = (int)std::lround(0.75 * kVoiceSr / HOP);
  y.assign(N, 0.f);
  Tensor S, G;
  S.shape = G.shape = {1, 256, 1};
  S.data = src;
  G.data = tgt;
  for (int a = 0; a < T; a += L) {
    if (cancel) { err = "stopped"; return false; }
    const int s0 = std::max(0, a - C), s1 = std::min(T, a + L + C), n = s1 - s0;
    Tensor sp, nz;
    sp.shape = {1, NB, n};
    sp.data.resize((size_t)NB * n);
    for (int k = 0; k < NB; ++k) std::copy(d.begin() + (size_t)k * T + s0, d.begin() + (size_t)k * T + s1, sp.data.begin() + (size_t)k * n);
    nz.shape = {1, 192, n};
    nz.data = noise(s0, n);
    std::vector<Tensor> o;
    if (!conv({{"spec", &sp}, {"noise", &nz}, {"src_se", &S}, {"tgt_se", &G}}, o, err)) return false;
    if (o.empty()) { err = "the voice model gave no audio"; return false; }
    const std::vector<float>& w = o[0].data;
    const size_t b0 = (size_t)(a - s0) * HOP, b1 = std::min(w.size(), (size_t)(std::min(T, a + L) - s0) * HOP);
    for (size_t i = b0; i < b1; ++i) {
      const size_t j = (size_t)s0 * HOP + i;
      if (j < N) y[j] = std::isfinite(w[i]) ? w[i] : 0.f;
    }
    if (p) p(std::min(1.0, (double)(a + L) / T));
  }
  return true;
}

double VoiceAi::voicedSeconds(const std::vector<float>& x) {
  const size_t W = 512;
  std::vector<double> r;
  double mx = 0;
  for (size_t i = 0; i + W <= x.size(); i += W) {
    const double s = al::dsp::sumSquares(x.data() + i, W);
    r.push_back(s / W);
    mx = std::max(mx, s / W);
  }
  size_t n = 0;
  for (double v : r) if (v > 1e-7 && v > mx * 1e-4) ++n;  // above -70 dBFS and within 40 dB of the loudest
  return (double)n * W / kVoiceSr;
}

static std::vector<float> to22(const Audio& a, double maxSeconds) {
  Audio m;
  m.sr = a.sr;
  m.ch = {mono(a)};
  std::vector<float> x = resample(m, kVoiceSr).ch[0];
  if (maxSeconds > 0 && x.size() > (size_t)(maxSeconds * kVoiceSr)) x.resize((size_t)(maxSeconds * kVoiceSr));
  return x;
}

bool VoiceAi::makeVoice(const std::string& name, const std::string& from, const Audio& ex, Voice& out, std::string& err) {
  if (!ex.frames()) { err = "the example is empty"; return false; }
  std::vector<float> x = to22(ex, 60);
  const double vs = voicedSeconds(x);
  if (vs < 2) {
    char b[200];
    std::snprintf(b, sizeof b, "there is too little voice in this example (%.1f s). Use at least a few seconds; 10 to 30 seconds is better", vs);
    err = b;
    return false;
  }
  ModelRun enc, conv;
  if (!runs(enc, conv, err)) return false;
  out = Voice();
  out.name = name.empty() ? "Voice" : name;
  out.from = from;
  if (!embed(enc, x, out.se, err)) return false;
  return saveVoice(out, err);
}

bool VoiceAi::sing(const Audio& rec, const Voice& v, Audio& out, const std::function<void(double)>& p, const std::atomic<bool>& cancel,
                   std::string& err) {
  if (!rec.frames()) { err = "the recording is empty"; return false; }
  std::vector<float> x = to22(rec, 0);
  if (voicedSeconds(x) < 0.3) { err = "no singing or talking was found in this recording"; return false; }
  ModelRun enc, conv;
  if (!runs(enc, conv, err)) return false;
  std::vector<float> src, y;
  if (!embed(enc, x, src, err)) return false;
  if (p) p(0.05);
  if (!convert(conv, x, src, v.se, y, [&](double f) { if (p) p(0.05 + 0.9 * f); }, cancel, err)) return false;
  Audio a;
  a.sr = kVoiceSr;
  a.ch = {std::move(y)};
  out = resample(a, rec.sr);
  for (auto& c : out.ch) c.resize(rec.frames(), 0.f);
  if (p) p(1);
  return true;
}

}  // namespace fn::ai
