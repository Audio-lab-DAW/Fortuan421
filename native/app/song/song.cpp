// Fortuan Native (task NUI stage 6): see song.h.
#include "song/song.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>

#include "json.h"
#include "pf421.h"
#include "scene.h"
#include "zip.h"

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#include "dr_libs/dr_flac.h"

namespace fn::song {
using fm::Value;

SkColor parseColor(std::string_view s, SkColor fb) {
  if (s.size() == 7 && s[0] == '#') {
    unsigned v = 0;
    for (size_t i = 1; i < 7; ++i) {
      char c = s[i];
      int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
      if (d < 0) return fb;
      v = v * 16 + d;
    }
    return 0xff000000 | v;
  }
  return fb;
}

namespace {
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { std::string o; fm::json::writeNumber(o, v.num()); return o; }
  return "";
}
bool truthy(const Value& v) { return fm::scene::truthy(v); }

// peaks/<id>.pk: deflate-raw of "PKS1", u16 version, u8 channels, u32 N, u32 frames, Int16 mixed min/max (2N), ...
bool readPk(const std::string& raw, Peaks& p) {
  std::string b;
  if (!fm::zip::inflateRawAny(raw, 64u << 20, b) || b.size() < 15 || b.compare(0, 4, "PKS1") != 0) return false;
  const uint32_t n = fm::zip::rd32(b.data() + 7);
  p.frames = fm::zip::rd32(b.data() + 11);
  if (n == 0 || n > 1000000 || b.size() < 15 + (size_t)n * 4) return false;
  p.mm.resize(2 * n);
  std::memcpy(p.mm.data(), b.data() + 15, (size_t)n * 4);
  return true;
}

void peaksFrom(const std::vector<float>& L, const std::vector<float>& R, double sr, Peaks& p, int n = 2000) {
  const size_t m = L.size();
  p.frames = (double)m;
  p.sr = sr;
  p.mm.assign(2 * n, 0);
  if (!m) return;
  for (int i = 0; i < n; ++i) {
    size_t a = m * i / n, b = std::max(a + 1, m * (i + 1) / n);
    float lo = 0, hi = 0;
    for (size_t k = a; k < b && k < m; ++k) {
      float x = 0.5f * (L[k] + (R.empty() ? L[k] : R[k]));
      lo = std::min(lo, x);
      hi = std::max(hi, x);
    }
    p.mm[2 * i] = (int16_t)std::lround(std::max(-1.f, lo) * 32767);
    p.mm[2 * i + 1] = (int16_t)std::lround(std::min(1.f, hi) * 32767);
  }
}

bool writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
  std::ofstream f(path, std::ios::binary);
  if (!f) return false;
  const uint32_t ch = R.empty() ? 1 : 2, n = (uint32_t)L.size(), data = n * ch * 4;
  auto u32 = [&](uint32_t v) { f.write((const char*)&v, 4); };
  auto u16 = [&](uint16_t v) { f.write((const char*)&v, 2); };
  f.write("RIFF", 4); u32(36 + data); f.write("WAVEfmt ", 8); u32(16); u16(3); u16((uint16_t)ch); u32((uint32_t)sr);
  u32((uint32_t)sr * ch * 4); u16((uint16_t)(ch * 4)); u16(32); f.write("data", 4); u32(data);
  std::vector<float> il((size_t)n * ch);
  for (uint32_t i = 0; i < n; ++i) { il[i * ch] = L[i]; if (ch == 2) il[i * ch + 1] = R[i]; }
  f.write((const char*)il.data(), (std::streamsize)il.size() * 4);
  return bool(f);
}

// a .421 audio part to float channels (FLAC through dr_flac, f32z as the page's pfF32zDec)
bool decodePart(const std::string& bytes, const Audio& a, std::vector<float>& L, std::vector<float>& R, double& rate, std::string& err) {
  rate = a.sr;
  if (a.enc.rfind("flac", 0) == 0 || a.part.size() > 5 && a.part.compare(a.part.size() - 5, 5, ".flac") == 0) {
    unsigned int ch = 0, sr = 0;
    drflac_uint64 frames = 0;
    float* f = drflac_open_memory_and_read_pcm_frames_f32(bytes.data(), bytes.size(), &ch, &sr, &frames, nullptr);
    if (!f || !ch) { err = "FLAC could not be read"; return false; }
    rate = sr;
    L.resize(frames);
    if (ch > 1) R.resize(frames);
    for (drflac_uint64 i = 0; i < frames; ++i) { L[i] = f[i * ch]; if (ch > 1) R[i] = f[i * ch + 1]; }
    drflac_free(f, nullptr);
    return true;
  }
  if (bytes.size() < 16 || bytes.compare(0, 4, "FZ01") != 0) { err = "unknown audio part " + a.part; return false; }
  const uint32_t ch = fm::zip::rd32(bytes.data() + 8), len = fm::zip::rd32(bytes.data() + 12);
  std::string pl;
  if (!ch || !fm::zip::inflateRawAny(std::string_view(bytes).substr(16), (size_t)ch * len * 4, pl) || pl.size() != (size_t)ch * len * 4) {
    err = "f32z audio is damaged";
    return false;
  }
  for (uint32_t c = 0; c < std::min<uint32_t>(ch, 2); ++c) {
    std::vector<float>& d = c == 0 ? L : R;
    d.resize(len);
    const uint8_t* o = (const uint8_t*)pl.data() + (size_t)c * len * 4;
    uint32_t pv = 0;
    for (uint32_t i = 0; i < len; ++i) {
      pv += (uint32_t)o[i] | (uint32_t)o[len + i] << 8 | (uint32_t)o[2 * len + i] << 16 | (uint32_t)o[3 * len + i] << 24;
      std::memcpy(&d[i], &pv, 4);
    }
  }
  return true;
}
}  // namespace

bool Song::open(const std::string& p, std::string& err) {
  fm::pf::Song s;
  if (!fm::pf::open(p, s, err)) return false;
  if (!s.newer.empty()) { err = s.newer; return false; }
  path = p;
  std::string n = fm::pf::baseOf(p);
  size_t dot = n.find_last_of('.');
  if (dot != std::string::npos && dot > 0) n = n.substr(0, dot);
  peaks.clear();
  audio.clear();
  fWav.clear();
  fileBytes.clear();
  if (!s.isAudiolab) {
    fileBytes = std::move(s.bytes);
    fm::zip::Reader z;
    std::string e2;
    if (z.open(fileBytes, e2)) {
      Value A = s.manifest.get("audio");
      for (size_t i = 0; i < A.size(); ++i) {
        Value r = A.at(i);
        Audio a;
        a.id = text(r.get("id"));
        a.part = text(r.get("part"));
        a.enc = text(r.get("enc"));
        a.sr = num(r.get("sr"), 48000);
        a.ch = (int)num(r.get("ch"), 1);
        a.len = (int64_t)num(r.get("len"), 0);
        if (a.id.empty()) continue;
        audio[a.id] = a;
        std::string pk = text(r.get("peaks"));
        if (pk.empty()) pk = "peaks/" + a.id + ".pk";
        if (const fm::zip::Entry* e = z.find(pk)) {
          Peaks P;
          P.sr = a.sr;
          std::string raw(z.raw(*e));
          if (e->method == 8 ? readPk(raw, P) : false) peaks[a.id] = std::move(P);
        }
      }
    }
  }
  return openValue(s.song, n) || (err = "has no tracks", false);
}

bool Song::openValue(const Value& v, const std::string& nm) {
  if (!v.isObj()) return false;
  fRoot = v;
  name = nm;
  rebuild();
  return true;
}

void Song::rebuild() {
  const Value& S = fRoot;
  bpm = std::clamp(num(S.get("bpm"), 120), 20.0, 999.0);
  loopOn = truthy(S.get("loop"));
  Value lr = S.get("loopRange");
  if (lr.isObj()) { loopA = num(lr.get("a"), 0); loopB = num(lr.get("b"), loopA + 16); }
  tracks.clear();
  sections.clear();
  endBeat = 16;
  Value T = S.get("tracks");
  std::unordered_map<std::string, std::string> grpOf;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    Track k;
    k.id = text(t.get("id"));
    k.name = text(t.get("name"));
    k.kind = text(t.get("kind"));
    k.grp = text(t.get("grp"));
    k.color = parseColor(t.get("color").str(), 0xff7a8bff);
    k.mute = truthy(t.get("mute"));
    k.solo = truthy(t.get("solo"));
    k.vol = num(t.get("vol"), 0.8);
    k.pan = num(t.get("pan"), 0);
    k.bus = k.kind == "group" || k.kind == "return";
    grpOf[k.id] = k.grp;
    Value C = t.get("clips");
    for (size_t j = 0; j < C.size(); ++j) {
      Value c = C.at(j);
      Clip x;
      x.id = text(c.get("id"));
      x.name = text(c.get("name"));
      x.start = num(c.get("start"));
      x.len = std::max(0.0625, num(c.get("len"), 4));
      x.off = num(c.get("off"));
      x.mute = truthy(c.get("mute"));
      x.buf = text(c.get("buf"));
      x.dur = num(c.get("dur"));
      x.gain = num(c.get("gain"));
      Value N = c.get("notes");
      x.midi = N.isArr();
      for (size_t q = 0; q < N.size(); ++q) {
        Value n = N.at(q);
        Note o;
        o.s = (float)(num(n.get("s")) - x.off);
        o.l = (float)std::max(0.01, num(n.get("l"), 0.25));
        o.v = (float)num(n.get("v"), 1);
        o.p = (uint8_t)std::clamp((int)num(n.get("p"), 60), 0, 127);
        if (o.s + o.l <= 0 || o.s >= x.len) continue;
        x.lo = std::min<int>(x.lo, o.p);
        x.hi = std::max<int>(x.hi, o.p);
        x.notes.push_back(o);
      }
      endBeat = std::max(endBeat, x.start + x.len);
      k.clips.push_back(std::move(x));
    }
    tracks.push_back(std::move(k));
  }
  for (Track& k : tracks) {  // depth: how many groups up (the page's grpAnc, at most 12)
    std::string g = k.grp;
    int d = 0;
    while (!g.empty() && d < 12 && grpOf.count(g)) { ++d; g = grpOf[g]; }
    k.depth = d;
  }
  Value Sec = S.get("sections");
  for (size_t i = 0; i < Sec.size(); ++i) {
    Value s = Sec.at(i);
    Section x;
    x.name = text(s.get("name"));
    x.start = num(s.get("start"));
    x.len = std::max(0.25, num(s.get("len"), 4));
    x.color = parseColor(s.get("color").str(), 0xff4cc9f0);
    endBeat = std::max(endBeat, x.start + x.len);
    sections.push_back(x);
  }
  ++version;
}

void Song::setTrackKey(int track, const char* key, Value v) {
  Value T = fRoot.get("tracks");
  if (track < 0 || (size_t)track >= T.size()) return;
  std::vector<Value> xs;
  for (size_t i = 0; i < T.size(); ++i) xs.push_back((int)i == track ? fm::objWith(T.at(i), fm::key(key), v) : T.at(i));
  fRoot = fm::objWith(fRoot, fm::key("tracks"), fm::makeArr(std::move(xs)));
}
void Song::setTrackFlag(int track, const char* key, bool on) { setTrackKey(track, key, Value::boolean(on)); rebuild(); }
void Song::setBpm(double b) { fRoot = fm::objWith(fRoot, fm::key("bpm"), Value::num(std::clamp(b, 20.0, 999.0))); rebuild(); }
void Song::setLoop(bool on, double a, double b) {
  fRoot = fm::objWith(fRoot, fm::key("loop"), Value::boolean(on));
  fm::ObjBuilder r;
  r.set(fm::key("a"), Value::num(a));
  r.set(fm::key("b"), Value::num(b));
  fRoot = fm::objWith(fRoot, fm::key("loopRange"), r.build());
  rebuild();
}

int Song::writeAudio(const std::string& dir, std::string& err) {
  if (audio.empty() || fileBytes.empty()) return 0;
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  fm::zip::Reader z;
  if (!z.open(fileBytes, err)) return 0;
  int n = 0;
  for (auto& [id, a] : audio) {
    if (fWav.count(id)) { ++n; continue; }
    std::string bytes, e;
    if (!z.get(a.part, (size_t)2 << 30, bytes, e)) { err = e; continue; }
    std::vector<float> L, R;
    double rate = a.sr;
    if (!decodePart(bytes, a, L, R, rate, e)) { err = e; continue; }
    std::string fname;
    for (char c : id) fname += std::isalnum((unsigned char)c) || c == '_' || c == '-' ? c : '_';
    fname = "a_" + fname + ".wav";
    if (!writeWav(dir + "/" + fname, L, R, (int)rate)) { err = "cannot write " + fname; continue; }
    if (!peaks.count(id)) peaksFrom(L, R, rate, peaks[id]);
    fWav[id] = fname;
    ++n;
  }
  return n;
}

namespace {
std::function<bool(const std::string&, const std::string&)> gAra;
}
void setAraFilter(std::function<bool(const std::string& path, const std::string& uid)> ok) { gAra = std::move(ok); }

std::string Song::sceneJson(double sr, const std::string& audioDir) const {
  fm::scene::Options o;
  o.sampleRate = sr;
  Value sc = fm::scene::build(fRoot, o);
  if (gAra) {  // task NUI13: ARA plug-in first on an audio track plays its clips
    Value nodes = sc.get("nodes");
    std::vector<Value> out;
    for (size_t i = 0; i < nodes.size(); ++i) {
      Value n = nodes.at(i);
      Value fx = n.get("fx");
      if (text(n.get("kind")) == "audio" && fx.size() > 0 && text(fx.at(0).get("type")) == "vst3") {
        Value f0 = fx.at(0), p = f0.get("p");
        if (gAra(text(p.get("path")), text(p.get("uid")))) {
          std::vector<Value> L;
          for (size_t k = 0; k < fx.size(); ++k) L.push_back(fx.at(k));
          L[0] = fm::objWith(f0, fm::key("p"), fm::objWith(p, fm::key("ara"), Value::boolean(true)));
          n = fm::objWith(n, fm::key("fx"), fm::makeArr(std::move(L)));
        }
      }
      out.push_back(n);
    }
    sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out)));
  }
  if (!audioDir.empty() && !fWav.empty()) {  // audio clips (the page's aclips, without warp and tempo maps)
    Value nodes = sc.get("nodes");
    std::vector<Value> out;
    const double spb = 60.0 / bpm;
    for (size_t i = 0; i < nodes.size(); ++i) {
      Value n = nodes.at(i);
      if (n.find("aclips")) {
        std::string id = text(n.get("id"));
        std::vector<Value> ac;
        for (const Track& t : tracks) {
          if (t.id != id) continue;
          for (const Clip& c : t.clips) {
            auto w = fWav.find(c.buf);
            if (c.midi || c.mute || w == fWav.end()) continue;
            fm::ObjBuilder A;
            A.set(fm::key("file"), Value::str(audioDir + "/" + w->second));
            A.set(fm::key("at"), Value::num(c.start));
            A.set(fm::key("off"), Value::num(c.off * spb));
            A.set(fm::key("dur"), Value::num(c.len * spb));
            A.set(fm::key("gain"), Value::num(std::pow(10, c.gain / 20)));
            ac.push_back(A.build());
          }
        }
        n = fm::objWith(n, fm::key("aclips"), fm::makeArr(std::move(ac)));
      }
      out.push_back(n);
    }
    sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out)));
  }
  return fm::json::toText(sc);
}

}  // namespace fn::song
