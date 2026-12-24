// Makes Ballistic's built-in sounds to blend (native/app/devices/casts.json) out of Fortuan's own instruments: each recipe line
// of ballistic_sounds.json plays one note through 421Thalamus's instrument, hears it as a cast (devices/cast.h), and the
// blends are made of those. No recording from anywhere goes in. docs/native-ui/devices.md, "Casts".
//   ballistic_sounds inst_presets.json ballistic_sounds.json casts.json [WAVDIR]
// It prints how close each one, played back by Ballistic, comes to the note it was made from (decibels a band; under about 1
// is hard to hear). A sound that was released keeps its number and its data: --only=N,N makes just those and copies the rest.
// Build (repository's root; cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++20 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       -Inative/engine/core -Inative/model -Inative/app -Inative/third_party -ISKIA -ffunction-sections -Wl,--gc-sections \
//       tools/native-lab/ballistic_sounds.cpp native/app/devices/cast.cpp native/app/devices/wave_table.cpp \
//       /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/ballistic_sounds
//   (add the .a files that build's inst_check links)
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "../../native/dsp/al_fft.h"
#include "../../native/instruments/instrument.h"
#include "devices/cast.h"
#include "edits.h"
#include "json.h"

namespace cast = fn::dev::cast;
using fm::Value;
using Vec = std::vector<float>;
constexpr double kRate = 48000;
fm::Value fn::dev::cast::builtIn(long long) { return {}; }  // they are being made here

static std::string slurp(const std::string& path) { std::ifstream f(path); std::stringstream s; s << f.rdbuf(); return s.str(); }
static Value parse(const std::string& text, const char* what) {
  Value v; std::string e;
  if (!fm::json::read(text, v, e)) { std::fprintf(stderr, "%s: %s\n", what, e.c_str()); std::exit(2); }
  return v;
}
static double num(const Value& v, double none) { return v.isNum() ? v.num() : none; }
static double along(const Value& points, double t) {  // [[seconds, value], ...], straight lines
  if (!points.size()) return 0;
  double t0 = 0, v0 = points.at(0).at(1).num();
  for (size_t i = 0; i < points.size(); ++i) {
    const double t1 = points.at(i).at(0).num(), v1 = points.at(i).at(1).num();
    if (t < t1) return t1 > t0 ? v0 + (v1 - v0) * (t - t0) / (t1 - t0) : v1;
    t0 = t1; v0 = v1;
  }
  return v0;
}

// one note; `wheel` (vibrato, 0 to 1) and `slide` (semitones) move while it sounds
static Vec play(const std::string& type, const Value& inst, int note, double vel, double hold, double secs, const Value& wheel = {}, const Value& slide = {}) {
  auto in = al::inst::makeInstrument(type);
  if (!in) { std::fprintf(stderr, "no instrument %s\n", type.c_str()); std::exit(3); }
  al::JValue j; std::string e;
  al::parseJson(fm::json::toText(inst), j, e);
  in->prepare(kRate); in->setTempo(120); in->setJson(j);
  const int B = 64; const long N = (long)(secs * kRate) / B * B, off = (long)(hold * kRate);
  Vec o((size_t)N);
  for (long at = 0; at < N; at += B) {
    float l[B] = {}, r[B] = {};
    if (slide.size()) in->ctl(4, 0, along(slide, at / kRate));
    if (wheel.size()) in->ctl(1, 1, along(wheel, at / kRate));
    if (at == 0) in->noteOn(0, note, vel, off);
    if (off >= at && off < at + B) in->noteOff((int)(off - at), note);
    in->process(l, r, B);
    for (int i = 0; i < B; ++i) o[(size_t)(at + i)] = .5f * (l[i] + r[i]);
  }
  return o;
}
static Vec fromStart(const Vec& x) {  // without the silence analyse() cuts away
  float top = 0; for (float v : x) top = std::max(top, std::fabs(v));
  size_t i = 0; while (i < x.size() && std::fabs(x[i]) < top * .00316f) ++i;
  return Vec(x.begin() + (long)i, x.end());
}
static std::vector<std::vector<double>> bands(const Vec& x) {
  const int W = 2048;
  al::dsp::RealFft<double> fft(W);
  std::vector<double> in(W); std::vector<std::complex<double>> X(W / 2 + 1); std::vector<std::vector<double>> o;
  for (size_t p = 0; p + W <= x.size(); p += W / 2) {
    for (int i = 0; i < W; ++i) in[(size_t)i] = x[p + (size_t)i] * (.5 - .5 * std::cos(6.283185307179586 * i / W)) / (W / 2);
    fft.forward(in.data(), X.data());
    std::vector<double> r(24);
    for (int b = 0; b < 24; ++b) {
      const int k0 = (int)std::ceil(50 * std::pow(240., b / 24.) * W / kRate), k1 = std::max(k0 + 1, (int)std::ceil(50 * std::pow(240., (b + 1) / 24.) * W / kRate));
      for (int k = k0; k < k1; ++k) r[(size_t)b] += std::norm(X[(size_t)k]);
    }
    o.push_back(r);
  }
  return o;
}
static double apart(const Vec& a, const Vec& b) {  // decibels a band, counted where the first is within 40 dB of its loudest
  const auto A = bands(a), B = bands(b);
  const size_t n = std::min(A.size(), B.size());
  double ta = 0, tb = 1e-30, top = 0, sum = 0, w = 1e-30;
  for (size_t i = 0; i < n; ++i) for (int k = 0; k < 24; ++k) { ta += A[i][k]; tb += B[i][k]; top = std::max(top, A[i][k]); }
  for (size_t i = 0; i < n; ++i) for (int k = 0; k < 24; ++k) {
    if (A[i][k] < top * 1e-4) continue;
    const double u = std::pow(A[i][k] / top, .25);
    sum += u * std::min(24., std::fabs(10 * std::log10(A[i][k] / (B[i][k] * ta / tb + 1e-30)))); w += u;
  }
  return sum / w;
}
static Vec heard(const cast::Cast& c, double secs) {  // the cast as Ballistic plays it, everything else of Ballistic out of the way
  Value I = parse(R"({"preset":"venom","al":0.8,"fo":0,"s1":1,"a1":0.001,"r1":0.02,"arn":0,"vol":0.4,"ma":[]})", "inst");
  I = fm::objWith(cast::play(I, c.number), fm::key("_casta"), cast::write(c));
  return play("venom", I, c.root, .8, secs, secs);
}
static void wav(const std::string& path, Vec x) {
  float top = 1e-9f; for (float v : x) top = std::max(top, std::fabs(v));
  std::ofstream f(path, std::ios::binary);
  auto u32 = [&](uint32_t v) { f.write((const char*)&v, 4); }; auto u16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
  const uint32_t n = (uint32_t)x.size() * 2;
  f << "RIFF"; u32(36 + n); f << "WAVEfmt "; u32(16); u16(1); u16(1); u32((uint32_t)kRate); u32((uint32_t)kRate * 2); u16(2); u16(16); f << "data"; u32(n);
  for (float v : x) u16((uint16_t)(int16_t)std::lround(v / top * .9 * 32767));
}

int main(int argc, char** argv) {
  std::set<long long> only; std::vector<std::string> arg;
  for (int i = 1; i < argc; ++i)
    if (!std::strncmp(argv[i], "--only=", 7)) { std::stringstream s(argv[i] + 7); for (std::string n; std::getline(s, n, ',');) only.insert(std::stoll(n)); }
    else arg.push_back(argv[i]);
  if (arg.size() < 3) { std::fprintf(stderr, "ballistic_sounds inst_presets.json ballistic_sounds.json casts.json [WAVDIR] [--only=N,N]\n"); return 1; }
  const Value presets = parse(slurp(arg[0]), "presets"), recipe = parse(slurp(arg[1]), "recipe");
  std::map<long long, Value> before;
  if (!only.empty()) { const Value was = parse(slurp(arg[2]), "casts"); for (size_t i = 0; i < was.size(); ++i) before[(long long)was.at(i).get("k").num()] = was.at(i); }
  std::map<long long, cast::Cast> made;
  std::ostringstream out; out << "[";
  bool first = true; int bad = 0;
  // "group": under which name the menus list it (cast::shelves)
  auto keep = [&](long long k, const Value& r, Value record) {
    record = fm::objWith(record, fm::key("group"), r.get("group"));
    out << (first ? "\n" : ",\n") << fm::json::toText(record); first = false; made[k] = cast::read(record);
  };
  const Value sounds = recipe.get("sounds"), blends = recipe.get("blends");
  for (size_t i = 0; i < sounds.size(); ++i) {
    const Value r = sounds.at(i);
    const long long k = (long long)r.get("k").num();
    const std::string name(r.get("name").str()), type(r.get("inst").str()), id(r.get("preset").str());
    if (!only.empty() && !only.count(k) && before.count(k)) { keep(k, r, before[k]); continue; }
    Value set; const Value list = presets.get(type).get("list");
    for (size_t n = 0; n < list.size(); ++n) if (list.at(n).get("id").str() == id) set = list.at(n).get("p");
    if (!set.isObj()) { std::fprintf(stderr, "no preset %s %s\n", type.c_str(), id.c_str()); return 3; }
    const Value own = r.get("set");
    if (own.isObj()) for (uint32_t n = 0; n < own.obj()->size(); ++n) set = fm::objWith(set, own.obj()->keyAt(n), own.obj()->valAt(n));
    const double secs = num(r.get("secs"), 3);
    const Vec x = play(type, set, (int)num(r.get("note"), 48), num(r.get("vel"), .85), num(r.get("hold"), secs), secs, r.get("wheel"), r.get("slide"));
    cast::Settings S; S.maxCycles = (int)num(r.get("cycles"), 32);
    if (r.get("pick").str() == "even") S.pick = cast::Pick::Even;
    cast::Listened h = cast::analyse(x, kRate, S);
    if (!h.ok()) { std::printf("%3lld %-18s FAILED: %s\n", k, name.c_str(), h.error.c_str()); ++bad; continue; }
    h.cast.number = k; h.cast.name = name;
    Value rec = cast::write(h.cast);
    if (h.loops && r.get("loops").isNull()) rec = fm::objWith(rec, fm::key("loop"), parse("[" + std::to_string(h.loopStart) + "," + std::to_string(h.loopSize) + "]", "loop"));
    keep(k, r, rec);
    const cast::Cast& C = made[k];
    double p0 = 0, p1 = 0; for (const cast::Point& q : C.pitch) p0 = std::min(p0, q.v), p1 = std::max(p1, q.v);
    const Vec y = heard(C, secs);
    std::printf("%3lld %-18s %s %s: root %d %+.1f c, %.2f s, %d cycles, attack %.0f ms, pitch %+.2f to %+.2f, end %+.0f dB, %s, rebuilt within %.2f dB, %d KB\n", k, name.c_str(), type.c_str(), id.c_str(), C.root, C.cents,
                C.len, (int)C.cycles.size(), C.attackEnd * 1000, p0, p1, cast::at(C.level, .97), rec.get("loop").size() ? "loops" : "dies away", apart(fromStart(x), y), (int)(fm::json::toText(rec).size() / 1024));
    if (arg.size() > 3) { wav(arg[3] + "/" + std::to_string(-k) + "-note.wav", fromStart(x)); wav(arg[3] + "/" + std::to_string(-k) + "-cast.wav", y); }
  }
  for (size_t i = 0; i < blends.size(); ++i) {
    const Value r = blends.at(i);
    const long long k = (long long)r.get("k").num();
    if (!only.empty() && !only.count(k) && before.count(k)) { keep(k, r, before[k]); continue; }
    long long a = 0, b = 0; const cast::Mix how = cast::Mix::read(r.get("mix"), &a, &b);
    if (!made.count(a) || !made.count(b)) { std::printf("%3lld: no sound %lld or %lld\n", k, a, b); ++bad; continue; }
    cast::Cast c = cast::blend(made[a], made[b], how);
    c.number = k; c.name = std::string(r.get("name").str()); c.mix = how.write(a, b);
    Value rec = cast::write(c);
    // a blend goes on for as long as its key is held if the sound whose level it has does
    const Value la = r.get("loop"); if (la.size() == 2) rec = fm::objWith(rec, fm::key("loop"), la);
    keep(k, r, rec);
    std::printf("%3lld %-18s blend of %s and %s: root %d, %.2f s, %d cycles, %d KB\n", k, c.name.c_str(), made[a].name.c_str(), made[b].name.c_str(), c.root, c.len, (int)c.cycles.size(), (int)(fm::json::toText(rec).size() / 1024));
    if (arg.size() > 3) wav(arg[3] + "/" + std::to_string(-k) + "-cast.wav", heard(c, std::min(3., c.len)));
  }
  out << "\n]\n";
  std::ofstream(arg[2]) << out.str();
  return bad ? 4 : 0;
}
