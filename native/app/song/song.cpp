// Fortuan Native (task NUI stage 6): see song.h.
#include "song/auto_trim.h"
#include "song/arrange_time.h"
#include "song/song.h"
#include "song/section_mix.h"

#include "song/auto_colours.h"
#include "song/fx_groups.h"
#include "song/knobs.h"
#include "song/pad_slide.h"
#include "song/env_layers.h"
#include "song/auto_random.h"
#include "song/shape.h"

#include <algorithm>
#include <map>
#include <chrono>
#include <functional>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <filesystem>
#include <fstream>

#include "devices/add_sketch.h"
#include "devices/cast.h"
#include "devices/note_lengths.h"
#include "json.h"
#include "pf421.h"
#include "scene.h"
#include "sha256.h"
#include "zip.h"
#include <optional>

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG
#include "dr_libs/dr_flac.h"

namespace fn::song {
using fm::Value;

[[maybe_unused]] static const bool kAppCasts = (fm::scene::appCast = dev::cast::builtIn, true);  // Ballistic's own sounds, for every scene

std::function<std::vector<std::pair<std::string, std::string>>(const Song&)> Song::previews;

// the song file's FLAC parts: the encoder lives with the export (files/audio.cpp)
std::string flacBytes(const std::vector<float>& L, const std::vector<float>& R, double sr, int bits = 24);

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

std::vector<Pt> readPts(const Value& a) {
  std::vector<Pt> r;
  for (size_t i = 0; i < a.size(); ++i) {
    Value q = a.at(i);
    if (!q.isObj()) continue;
    Pt p;
    p.b = num(q.get("b"));
    p.v = std::clamp(num(q.get("v")), 0.0, 1.0);
    p.c = num(q.get("c"));
    p.s = std::string(q.get("s").str());
    p.r = std::clamp(num(q.get("r")), 0.0, 1.0);
    p.raw = q;
    r.push_back(p);
  }
  std::stable_sort(r.begin(), r.end(), [](const Pt& x, const Pt& y) { return x.b < y.b; });
  return r;
}
// a clip envelope's layers: c.envL[k], or the plain dots of c.env[k] as one layer
std::vector<EnvLayer> readLayers(const Value& c, std::string_view k) {
  std::vector<EnvLayer> r;
  Value L = c.get("envL").get(k);
  for (size_t i = 0; i < L.size(); ++i) {
    Value l = L.at(i);
    EnvLayer x;
    x.id = text(l.get("id"));
    if (x.id.empty()) x.id = "L" + std::to_string(i);
    x.z = num(l.get("z"), 1);
    x.win = l.get("s").isNum() && l.get("e").isNum();
    if (x.win) { x.s = num(l.get("s")); x.e = num(l.get("e")); }
    x.pts = readPts(l.get("pts"));
    if (!x.pts.empty()) r.push_back(std::move(x));
  }
  if (r.empty()) {
    EnvLayer x;
    x.id = "L0";
    for (Pt& q : readPts(c.get("env").get(k))) if (!truthy(q.raw.get("x"))) x.pts.push_back(std::move(q));
    if (!x.pts.empty()) r.push_back(std::move(x));
  }
  return r;
}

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

// The other way round: the bits of each sample as the difference to the one before, sorted into planes of bytes and deflated.
// Quickly, because it runs when a recording ends.
std::string floatBytes(const std::vector<float>& L, const std::vector<float>& R) {
  const size_t n = L.size(), ch = R.size() == n ? 2 : 1;
  std::string pl(ch * n * 4, '\0'), out = "FZ01", z;
  for (size_t c = 0; c < ch; ++c) {
    const std::vector<float>& s = c ? R : L;
    char* o = pl.data() + c * n * 4;
    uint32_t pv = 0;
    for (size_t i = 0; i < n; ++i) {
      uint32_t v;
      std::memcpy(&v, &s[i], 4);
      const uint32_t d = v - pv;
      pv = v;
      for (size_t b = 0; b < 4; ++b) o[b * n + i] = (char)(d >> (8 * b));
    }
  }
  if (!fm::zip::deflateRaw(pl, z, 1)) return "";
  for (uint32_t v : {1u, (uint32_t)ch, (uint32_t)n}) for (int b = 0; b < 4; ++b) out += (char)(v >> (8 * b));
  return out + z;
}

// The short fades of a track's clips (Clip::ef), in seconds. Where the clip cuts into its recording a hard edge clicks. None where
// the next clip goes on in the recording (a clip that was split), or where a loop comes round to its start.
constexpr double kEdgeIn = 0.002, kEdgeOut = 0.005;
class Edges {
 public:
  Edges(const Track& t, const TempoMap& tempo) : fT(t), fTempo(tempo) {
    for (size_t i = 0; i < t.clips.size(); ++i)
      if (const Clip& c = t.clips[i]; !c.midi && !c.mute) { fStarts.push_back({c.start, i}); fEnds.push_back({c.start + c.len, i}); }
    std::sort(fStarts.begin(), fStarts.end());
    std::sort(fEnds.begin(), fEnds.end());
  }
  double in(const Clip& c) const {
    if (c.off <= kSame && c.ef < 2 && !c.rev) return 0;  // a file's own beginning
    for (auto it = at(fEnds, c.start); it != fEnds.end() && it->first <= c.start + kSame; ++it)
      if (goesOn(fT.clips[it->second], c)) return 0;
    return kEdgeIn;
  }
  double out(const Clip& c) const {
    const double e = c.start + c.len;
    bool touched = false;
    for (auto it = at(fStarts, e); it != fStarts.end() && it->first <= e + kSame; ++it) {
      if (goesOn(c, fT.clips[it->second])) return 0;
      touched = true;
    }
    return touched && c.ef < 2 && !c.rev && c.off + c.len >= last(c) - kSame ? 0 : kEdgeOut;  // a whole file, with something else right after it
  }

 private:
  static constexpr double kSame = 1e-3;  // beats
  using List = std::vector<std::pair<double, size_t>>;
  static List::const_iterator at(const List& l, double b) { return std::lower_bound(l.begin(), l.end(), std::pair<double, size_t>{b - kSame, 0}); }
  // the beat in the clip's recording where the recording ends
  double last(const Clip& c) const {
    if (c.warpOn && c.warp.size() > 1) {
      const WarpPt &a = c.warp[c.warp.size() - 2], &b = c.warp.back();
      return b.b + (c.dur - b.s) * (b.b - a.b) / std::max(1e-9, b.s - a.s);
    }
    const double from = c.start - c.off;
    return fTempo.beatOf(fTempo.secOf(from) + c.dur) - from;
  }
  bool goesOn(const Clip& a, const Clip& b) const {
    if (a.buf != b.buf || a.rev || b.rev || a.gain != b.gain || a.warpOn != b.warpOn || a.warpMode != b.warpMode || a.fo > 0 || b.fi > 0) return false;
    const double end = a.off + a.len;
    return std::fabs(end - b.off) <= kSame || (b.off <= kSame && std::fabs(end - last(a)) <= kSame);
  }
  const Track& fT;
  const TempoMap& fTempo;
  List fStarts, fEnds;
};
}  // namespace
std::vector<Pt> pointsOf(const Value& a) { return readPts(a); }

Song::Song() {
  fStore.listen([this](fm::Store::Cause, const Value&, const Value&, const std::vector<fm::Op>& ops) { if (!onlyFlags(ops)) rebuild(); });
  fStore.prepare([this](fm::Tx& tx) { settlePlugs(tx); settleParts(tx); keepAutoColours(tx, fStore.root()); markSwitched(tx); dev::followTempo(tx, fStore.root()); dev::dressSong(tx, fStore.root()); });
}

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
  fm::pf::History hist;
  if (undoInFile) fm::pf::readHistory(s, hist);
  Value song = s.song;
  s.song = Value();
  fFile = std::move(s);
  fFileIdsKnown = false;
  fVersions.clear();
  if (!fFile.isAudiolab) {
    fm::zip::Reader z;
    std::string e2;
    if (z.open(fFile.bytes, e2)) {
      Value A = fFile.manifest.get("audio");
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
  if (!openValue(song, n)) { err = "has no tracks"; return false; }
  putHistory(hist);
  openPlugs(true);
  return true;
}

// Undo and Redo as they were when the file was written
void Song::putHistory(const fm::pf::History& h) {
  std::vector<fm::Step> undo, redo;
  auto step = [](const fm::pf::History::State& s, const Value& before, const Value& after) {
    fm::Step o;
    o.label = s.label;
    o.origin = "file";
    o.time = s.time;
    o.before = before;
    o.after = after;
    return o;
  };
  for (size_t i = 0; i < h.undo.size(); ++i)
    undo.push_back(step(h.undo[i], h.undo[i].root, i + 1 < h.undo.size() ? h.undo[i + 1].root : value()));
  for (size_t i = h.redo.size(); i-- > 0;)
    redo.push_back(step(h.redo[i], i ? h.redo[i - 1].root : value(), h.redo[i].root));
  fStore.restoreSteps(std::move(undo), std::move(redo));
}

fm::pf::History Song::history4File() const {
  fm::pf::History h;
  const auto& u = fStore.undoSteps();
  const auto& r = fStore.redoSteps();
  const size_t keep = (size_t)std::max(1, undoKeep);
  for (size_t i = u.size() - std::min(keep, u.size()); i < u.size(); ++i) h.undo.push_back({u[i].before, u[i].label, u[i].time});
  for (size_t i = r.size(), n = 0; i-- > 0 && n < keep; ++n) h.redo.push_back({r[i].after, r[i].label, r[i].time});
  return h;
}

bool Song::openValue(const Value& v, const std::string& nm) {
  if (!v.isObj()) return false;
  name = nm;
  fStore.load(dev::dressSong(songView(v)));  // rebuilds (the store's listener)
  fSavedSeq = fStore.seq();
  fSavedRoot = fStore.root();
  fViewDirty = false;
  openPlugs(false);
  return true;
}

bool Song::undoInFile = true;
int Song::undoKeep = 40;
std::function<void(const std::string&)> Song::beforeSave;
std::function<void(const Song&)> Song::afterSave;
std::function<void(const Song&)> Song::beforeWrite;
std::function<bool(const Song&, bool, fm::pf::History&)> Song::versionsForFile;

std::vector<fm::pf::History::Version> Song::fileVersions() const {
  std::vector<fm::pf::History::Version> v;
  fm::pf::readVersions(fFile, v);
  return v;
}

bool Song::versionInFile(const std::string& id) const {
  if (!fFileIdsKnown) {
    fFileIds.clear();
    for (auto& v : fileVersions()) fFileIds.insert(v.id);
    fFileIdsKnown = true;
  }
  return fFileIds.count(id) > 0;
}

bool Song::versionSong(const std::string& id, Value& song) const {
  auto it = fVersions.find(id);
  if (it != fVersions.end()) { song = it->second; return true; }
  return fm::pf::readVersion(fFile, id, song);
}

std::string Song::keepCover(std::string bytes) {
  const std::string id = fm::Sha256::hex(bytes);
  fCovers[id] = std::move(bytes);
  return id;
}

std::string Song::cover(const std::string& id) const {
  if (id.empty()) return "";
  auto it = fCovers.find(id);
  if (it != fCovers.end()) return it->second;
  fm::zip::Reader z;
  std::string err, out;
  if (fFile.bytes.empty() || fFile.isAudiolab || !z.open(fFile.bytes, err)) return "";
  for (const char* n : {"cover/cover.jpg", "cover/cover.png"})
    if (z.find(n) && z.get(n, 8u << 20, out, err) && fm::Sha256::hex(out) == id) return fCovers[id] = out;
  return "";
}

void Song::addCover(std::vector<fm::pf::SaveInfo::Part>& parts) const {
  const std::string b = cover(text(value().get("info").get("coverId")));
  if (!b.empty()) parts.push_back({b.compare(0, 4, "\x89PNG") == 0 ? "cover/cover.png" : "cover/cover.jpg", b, Value()});
}

void Song::setViewValue(const char* key, Value v, bool unsaved) {
  fFile.view = fm::objWith(fFile.view.isObj() ? fFile.view : fm::emptyObj(), fm::key(key), std::move(v));
  if (unsaved) fViewDirty = true, ++otherEdits;
}

bool Song::saveCopy(const std::string& p, std::string& err, bool history) const { return saveCopyOf(value(), p, err, history); }
bool Song::saveCopyOf(const Value& v, const std::string& p, std::string& err, bool history) const {
  if (beforeWrite) beforeWrite(*this);
  fm::pf::SaveInfo info;
  fm::pf::History hist;
  if (history && undoInFile) {
    hist = history4File();
    if (versionsForFile) versionsForFile(*this, false, hist);
    info.history = &hist;
  }
  else info.noHistory = true;
  info.name = name;
  info.version = "native";
  info.parts = fNewParts;
  addCover(info.parts);
  const fm::pf::Song* old = !fFile.bytes.empty() && !fFile.isAudiolab ? &fFile : nullptr;
  return fm::pf::save(p, v, fFile.view, old, info, fPieces, err, 0);
}

bool Song::save(const std::string& to, std::string& err) {
  std::string p = to.empty() ? path : to;
  if (p.empty()) { err = "the song has no file yet"; return false; }
  if (beforeWrite) beforeWrite(*this);
  if (p.size() > 9 && p.compare(p.size() - 9, 9, ".audiolab") == 0) p = p.substr(0, p.size() - 9) + ".421";
  fm::pf::SaveInfo info;
  fm::pf::History hist;
  bool again = false;  // read the file again after it is written
  if (undoInFile) {
    hist = history4File();
    if (versionsForFile) again = versionsForFile(*this, true, hist);
    info.history = &hist;
  }
  else info.noHistory = true;
  info.name = fm::pf::baseOf(p);
  info.version = "native";
  const fm::pf::Song* old = !fFile.bytes.empty() && !fFile.isAudiolab ? &fFile : nullptr;
  info.parts = fNewParts;
  addCover(info.parts);
  if (previews)  // the song's pictures (stage 16), renewed at every save
    for (auto& [n, png] : previews(*this)) {
      if (!png.empty()) info.parts.push_back({n, png, Value()});
      else if (n.rfind("preview/", 0) == 0) info.noPictures = true;  // switched off: the old ones go too
    }
  if (beforeSave) beforeSave(p);
  // (no backups by the file code: beforeSave keeps them in "song backups", as many as Settings says)
  if (!fm::pf::save(p, value(), fFile.view, old, info, fPieces, err, 0)) return false;
  fSavedSeq = fStore.seq();
  fSavedRoot = fStore.root();
  fViewDirty = false;
  if (p != path || !fNewParts.empty() || again) {
    fNewParts.clear();  // now the .421 is the song's file (raw copies on the next save come from it)
    fm::pf::Song s;
    std::string e2;
    if (fm::pf::open(p, s, e2)) { s.song = Value(); s.view = fFile.view; fFile = std::move(s); fFileIdsKnown = false; fVersions.clear(); }
    path = p;
  }
  if (afterSave) afterSave(*this);
  return true;
}

namespace {
std::vector<Fx> fxOf(const Value& L) {
  std::vector<Fx> o;
  for (size_t i = 0; i < L.size(); ++i) {
    Value f = L.at(i);
    Fx x;
    x.id = text(f.get("id"));
    x.type = text(f.get("type"));
    Value on = f.get("on");
    x.on = !(on.isBool() && !on.boolean());
    o.push_back(x);
  }
  return o;
}
}  // namespace

// writes a changed song value as one undo step (or into the newest one after amendNext): changed tracks one by
// one, every other changed top-level key whole
void Song::commitRoot(const Value& R, const char* label) {
  const Value& before = fStore.root();
  if (R.sameNode(before)) { fLabel.clear(); fAmend = false; return; }
  fm::Tx tx = fAmend ? fStore.amend() : fStore.begin(fLabel.empty() ? std::string(label) : fLabel);
  fLabel.clear();
  fAmend = false;
  const fm::KeyId kT = fm::key("tracks");
  Value Ta = R.get("tracks"), Tb = before.get("tracks");
  for (uint32_t k = 0; R.isObj() && k < R.obj()->size(); ++k) {
    fm::KeyId key = R.obj()->keyAt(k);
    Value a = R.obj()->valAt(k);
    const Value* b = before.isObj() ? before.find(key) : nullptr;
    if (b && a.sameNode(*b)) continue;
    if (key == kT && b && Ta.isArr() && Tb.isArr() && Ta.size() == Tb.size()) {
      for (uint32_t i = 0; i < Ta.size(); ++i)
        if (!Ta.at(i).sameNode(Tb.at(i))) tx.set({fm::Seg::key(kT), fm::Seg::idx(i)}, Ta.at(i));
      continue;
    }
    tx.set({fm::Seg::key(key)}, a);
  }
  for (uint32_t k = 0; before.isObj() && k < before.obj()->size(); ++k) {
    fm::KeyId key = before.obj()->keyAt(k);
    if (!R.find(key)) tx.erase({}, key);
  }
  tx.commit();
}

void Song::setEven(const std::string& id, bool on) {
  if (!on) { even.erase(id); return; }
  even[id];
  readEven();
}
void Song::readEven() {
  if (even.empty()) return;
  const Value T = value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i)
    if (auto e = even.find(text(T.at(i).get("id"))); e != even.end()) {
      e->second.b = text(T.at(i).get("fxAB").get("cur")) == "b";
      e->second.dry = fm::scene::truthy(T.at(i).get("fxByp"));
    }
}
double Song::fairGain(const std::string& id) const {
  const auto f = fair.find(id);
  const auto e = even.find(id);
  return (f == fair.end() ? 1 : f->second.gain) * (e == even.end() || e->second.dry ? 1 : std::pow(10, e->second.db[e->second.b] / 20));
}

double Song::vcaGain(const Track& t) const {
  const double f = fairGain(t.id);
  if (t.vca.empty()) return f;
  for (const Vca& v : vcas)
    if (v.id == t.vca) return v.mute || v.db <= -60 ? 0 : f * std::pow(10, v.db / 20);
  return f;
}

std::vector<Pt> Song::pointsFrom(const Value& list) { return readPts(list); }

Clip Song::clipFrom(const Value& c) {
  Clip x;
  x.id = text(c.get("id"));
  x.name = text(c.get("name"));
  x.note = text(c.get("note"));
  x.start = num(c.get("start"));
  x.len = std::max(0.0625, num(c.get("len"), 4));
  x.off = num(c.get("off"));
  x.mute = truthy(c.get("mute"));
  x.buf = text(c.get("buf"));
  x.dur = num(c.get("dur"));
  x.gain = num(c.get("gain"));
  x.fi = std::max(0.0, num(c.get("fi")));
  x.fo = std::max(0.0, num(c.get("fo")));
  x.ef = std::clamp((int)num(c.get("ef")), 0, 2);
  x.fic = std::clamp(num(c.get("fic")), -1.0, 1.0);
  x.foc = std::clamp(num(c.get("foc")), -1.0, 1.0);
  x.fis = truthy(c.get("fis"));
  x.fos = truthy(c.get("fos"));
  x.rg = text(c.get("rg"));
  x.link = text(c.get("link"));
  x.rgL = num(c.get("rgL"), x.len);
  x.tie = text(c.get("tie"));
  x.lock = x.held = truthy(c.get("lock"));
  for (const char* k : {"vol", "pan", "cut", "res"}) {
    std::vector<EnvLayer> e = readLayers(c, k);
    if (e.empty()) continue;
    x.env[k] = std::max_element(e.begin(), e.end(), [](const EnvLayer& a, const EnvLayer& b) { return a.z < b.z; })->pts;  // a clip on a track gets the visible dots from deriveEnv
    x.envL[k] = std::move(e);
    if (truthy(c.get("envOff").get(k))) x.envOff[k] = true;
  }
  if (const Value L = c.get("envLoop"); L.isObj())
    for (const char* k : {"vol", "pan", "cut", "res"}) if (const double l = num(L.get(k)); l > 0) x.envLoop[k] = l;
  Value W = c.get("warp");
  if (W.isObj()) {
    x.warpOn = truthy(W.get("on"));
    x.warpMode = text(W.get("mode"));
    x.warpQ = text(W.get("q"));
    x.warp = Song::warpPts(W);
    x.warpGrid = num(W.get("qg"));
    if (const Value h = W.get("hs"); h.tag() == Value::Num) x.warpSens = h.num();
    if (const Value a = W.get("qa"); a.tag() == Value::Num) x.warpAmount = a.num();
  }
  if (const Value g = c.get("wg"); g.isObj()) {
    x.wg = text(g.get("g"));
    x.wgO = num(g.get("o"));
    x.wgRef = truthy(g.get("r"));
  }
  x.early = num(c.get("early"));
  x.rev = truthy(c.get("cd").get("rev"));
  x.pitchEdit = c.get("cd").get("pe").isObj();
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
    if (n.find("gr")) { ENote e; e.s = num(n.get("s")); e.raw = n; o.g = (float)(e.s - ownStart(e)); }
    x.notes.push_back(o);
  }
  readGroove(c, x);
  x.cut = num(c.get("cutF"));
  return x;
}

// A change of nothing but tracks' Mute and Solo: the flags are set in the tracks as they are; the song's tracks, clips and
// notes are not all read again (7 ms of every Mute click in a 64 track song, benchmark B1, 23 Dec 2026). Undo and redo too.
bool Song::onlyFlags(const std::vector<fm::Op>& ops) {
  static const fm::KeyId kTracks = fm::key("tracks"), kMute = fm::key("mute"), kSolo = fm::key("solo");
  if (ops.empty() || !fMixId.empty() || (!fHeardPart.empty() && partsMute())) return false;  // (while a section's mix shows, the song's own flags do not)
  for (const fm::Op& o : ops) {
    if ((o.kind != fm::Op::Set && o.kind != fm::Op::Del) || o.p.size() != 3) return false;
    if (o.p[0].isIndex || o.p[0].k != kTracks || !o.p[1].isIndex || o.p[1].i >= tracks.size()) return false;
    if (o.p[2].isIndex || (o.p[2].k != kMute && o.p[2].k != kSolo)) return false;
  }
  for (const fm::Op& o : ops) {
    Track& t = tracks[o.p[1].i];
    (o.p[2].k == kMute ? t.mute : t.solo) = o.kind == fm::Op::Set && truthy(o.v);
  }
  ++version;  // as rebuild() ends: whoever watches the song sees a change
  return true;
}

void Song::rebuild() {
  fMixId = num(fStore.root().get("live").get("on"), 0) != 0 ? "" : mixUnder(fMixBeat);  // (a Live page has a time of its own)
  const Value S = shown();  // the song, with the mix of the section the playhead is in
  vcas.clear();
  Value V = S.get("vca");
  for (size_t i = 0; i < V.size(); ++i) {
    Vca v;
    v.id = text(V.at(i).get("id"));
    v.name = text(V.at(i).get("n"));
    v.db = std::clamp(num(V.at(i).get("db"), 0), -60.0, 6.0);
    v.mute = truthy(V.at(i).get("mute"));
    if (!v.id.empty()) vcas.push_back(v);
  }
  masterDb = std::clamp(num(S.get("master"), 0), -60.0, 6.0);
  masterFx = fxOf(S.get("mfx"));
  masterMxv = text(S.get("mxvM"));
  bpm = std::clamp(num(S.get("bpm"), 120), 20.0, 999.0);
  loopOn = truthy(S.get("loop"));
  Value lr = S.get("loopRange");
  loopA = 0; loopB = 16;  // a song that never had a loop of its own (also when it comes back from the Live page)
  if (lr.isObj()) { loopA = num(lr.get("a"), 0); loopB = num(lr.get("b"), loopA + 16); }
  readTempo();
  readLive();
  tracks.clear();
  sections.clear();
  markers.clear();
  readKeptLoops();
  endBeat = allEnd = 16;
  sideFrom = kNoSide;
  if (const Value L = S.get("sections"); L.isArr()) for (size_t i = 0; i < L.size(); ++i) if (truthy(L.at(i).get("side"))) sideFrom = std::min(sideFrom, num(L.at(i).get("start")));
  auto ends = [this](double start, double end) { allEnd = std::max(allEnd, end); if (start < sideFrom - 1e-6) endBeat = std::max(endBeat, end); };
  Value T = S.get("tracks");
  std::unordered_map<std::string, std::string> grpOf;
  std::unordered_map<std::string, std::vector<std::pair<int, int>>> links;  // linked clips by c.link
  int chains = 0;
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
    k.autoArm = truthy(t.get("autoArm"));
    k.clipWrite = truthy(t.get("aw"));
    k.read = !t.find("read") || truthy(t.get("read"));
    k.vol = num(t.get("vol"), 0.8);
    k.pan = num(t.get("pan"), 0);
    if (const Value sp = t.get("split"); sp.isObj()) {
      k.split = truthy(sp.get("on"));
      k.panL = std::clamp(num(sp.get("l"), -1), -1.0, 1.0);
      k.panR = std::clamp(num(sp.get("r"), 1), -1.0, 1.0);
    }
    k.bus = k.kind == "group" || k.kind == "return";
    k.group = k.kind == "group";
    k.fold = truthy(t.get("fold"));
    k.frozen = t.get("frz").isObj();
    k.hczd = t.get("hczd");
    readVersions(t, k);
    Value La = t.get("lanes");
    for (size_t q = 0; q < La.size(); ++q) {
      std::string key = text(La.at(q));
      if (key.empty()) continue;
      Lane l;
      l.key = key;
      l.param = key.rfind("p:", 0) == 0;
      l.liveOnly = l.param && isLiveLane(key.substr(2));
      static const std::unordered_map<std::string, std::string> names = {{"vol", "Volume (clips)"}, {"pan", "Pan (clips)"}, {"cut", "Filter cutoff"}, {"res", "Resonance"}};
      if (l.param) {
        std::string id = key.substr(2);
        Value lab = S.get("pautoL").get(id);
        if (lab.isStr()) l.label = text(lab);
        else { const Knob kn = findKnob(T, laneKnob(id)); l.label = (l.liveOnly ? "Live \xC2\xB7 " : "") + (kn ? kn.name() : splitLabel(laneKnob(id))); }
        l.off = truthy(S.get("pautoOff").get(id));
      } else if (key.rfind("tk:", 0) == 0) {  // a take lane: shown while the track has takes (arrange/takes.h)
        if (!t.get("tk").isObj() && !t.get("tk").isArr()) continue;
        l.take = std::max(0, std::atoi(key.c_str() + 3));
        l.label = "Take";
        const Value sets = t.get("tk"), P = (sets.isArr() ? sets.at(0) : sets).get("P");
        int no = l.take;
        for (size_t z = 0; z < P.size(); ++z) if ((int)num(P.at(z).get("k")) == l.take) no = (int)z + 1;
        l.label += " " + std::to_string(no);
      } else {
        auto it = names.find(key);
        if (it == names.end()) continue;  // others are not shown
        l.label = it->second;
      }
      k.lanes.push_back(l);
    }
    k.out = text(t.get("out"));
    k.vca = text(t.get("vca"));
    k.note = text(t.get("note"));
    k.mxv = text(t.get("mxv"));
    k.mxw = (float)num(t.get("mxw"), 0);
    Value sd = t.get("sends");
    if (sd.isObj())
      for (uint32_t q = 0; q < sd.obj()->size(); ++q) k.sends.push_back({fm::keyText(sd.obj()->keyAt(q)), num(sd.obj()->valAt(q))});
    Value sp = t.get("sendPre");
    if (sp.isObj())
      for (uint32_t q = 0; q < sp.obj()->size(); ++q)
        if (truthy(sp.obj()->valAt(q))) k.sendPre.push_back(fm::keyText(sp.obj()->keyAt(q)));
    k.fx = fxOf(t.get("fx"));
    grpOf[k.id] = k.grp;
    Value C = t.get("clips");
    for (size_t j = 0; j < C.size(); ++j) {
      Value c = C.at(j);
      Clip x = clipFrom(c);
      if (!x.link.empty()) links[x.link].push_back({(int)tracks.size(), (int)j});
      ends(x.start, x.start + x.len);
      k.clips.push_back(std::move(x));
    }
    {  // repeats: clips of one rg that touch end to start are one chain
      std::map<std::string, std::vector<Clip*>> rs;
      for (Clip& c : k.clips) if (!c.rg.empty()) rs[c.rg].push_back(&c);
      for (auto& [rg, v] : rs) {
        std::sort(v.begin(), v.end(), [](const Clip* a, const Clip* b) { return a->start < b->start; });
        for (size_t a = 0, b; a < v.size(); a = b) {
          for (b = a + 1; b < v.size() && std::fabs(v[b - 1]->start + v[b - 1]->len - v[b]->start) < 1e-5;) ++b;
          if (b - a < 2) continue;
          for (size_t i = a; i < b; ++i) { v[i]->chain = chains; v[i]->repI = (int)(i - a); v[i]->repN = (int)(b - a); }
          ++chains;
        }
      }
    }
    deriveEnv(k);
    tracks.push_back(std::move(k));
  }
  for (const auto& [l, cs] : links) {  // the mark is for copies elsewhere: repeats of one clip are one clip
    if (cs.size() < 2) continue;
    const int chain = tracks[(size_t)cs[0].first].clips[(size_t)cs[0].second].chain;
    if (chain >= 0 && std::all_of(cs.begin(), cs.end(), [&](const auto& q) { return tracks[(size_t)q.first].clips[(size_t)q.second].chain == chain; })) continue;
    for (auto [ti, ci] : cs) tracks[ti].clips[ci].linked = true;
  }
  holdFlags();
  fAutoStays = truthy(S.get("autoStay"));
  std::unordered_map<std::string, bool> folded;
  for (const Track& k : tracks) if (k.group && k.fold) folded[k.id] = true;
  for (Track& k : tracks) {  // depth: how many groups up (the page's grpAnc, at most 12); hidden inside a folded group
    std::string g = k.grp;
    int d = 0;
    while (!g.empty() && d < 12 && grpOf.count(g)) { if (folded.count(g)) k.hidden = true; ++d; g = grpOf[g]; }
    k.depth = d;
  }
  pauto.clear();
  pautoL.clear();
  trims.clear();
  Value PA = S.get("pauto");
  if (const fm::ObjRep* o = PA.obj())
    for (uint32_t i = 0; i < o->size(); ++i) pauto[std::string(fm::Keys::get().text(o->keyAt(i)))] = readPts(o->valAt(i));
  if (const Value PT = S.get("pautoT"); const fm::ObjRep* o = PT.obj())
    for (uint32_t i = 0; i < o->size(); ++i) {
      const std::string id(fm::Keys::get().text(o->keyAt(i)));
      if (auto it = pauto.find(id); it != pauto.end() && !it->second.empty()) trims[id] = readTrim(o->valAt(i), trimInDb(id));
    }
  arch.clear();
  Value AR = S.get("arch");
  for (size_t i = 0; i < AR.size(); ++i) {
    Value e = AR.at(i);
    ArchEntry a;
    a.id = text(e.get("id"));
    if (text(e.get("kind")) == "auto") {
      a.kind = "auto";
      a.label = text(e.get("name")) + " · " + text(e.get("tname"));
      a.count = 1;
    } else {
      a.kind = "tracks";
      Value ts = e.get("tracks");
      a.count = (int)ts.size();
      a.label = ts.size() ? text(ts.at(0).get("name")) : "Track";
      if (ts.size() > 1) a.label += " + " + std::to_string(ts.size() - 1);
    }
    arch.push_back(a);
  }
  Value Sec = S.get("sections");
  for (size_t i = 0; i < Sec.size(); ++i) {
    Value s = Sec.at(i);
    Section x;
    x.name = text(s.get("name"));
    x.mix = text(s.get("mix"));
    x.start = num(s.get("start"));
    x.len = std::max(0.25, num(s.get("len"), 4));
    x.color = parseColor(s.get("color").str(), 0xff4cc9f0);
    x.id = text(s.get("id"));
    x.side = truthy(s.get("side"));
    if (const Value r = s.get("play"); r.isObj()) { x.times = std::clamp((int)num(r.get("n")), 0, 999); x.thenStop = truthy(r.get("stop")); }
    x.glide = std::max(0.0, num(s.get("glide")));
    ends(x.start, x.start + x.len);
    sections.push_back(x);
  }
  readPartLanes();
  mutesOver();
  Value Mk = S.get("markers");
  for (size_t i = 0; i < Mk.size(); ++i) {
    Value s = Mk.at(i);
    markers.push_back({text(s.get("id")), text(s.get("name")), std::max(0.0, num(s.get("b"))), parseColor(s.get("color").str(), 0xfffacc15)});
  }
  readSes();
  readShelf();
  ++version;
  // a fair match ends when its device is on again or gone, whoever did it
  for (auto it = fair.begin(); it != fair.end();) {
    bool off = false;
    for (auto& t : tracks) if (t.id == it->first) for (auto& f : t.fx) off = off || (f.id == it->second.fx && !f.on);
    it = off ? std::next(it) : fair.erase(it);
  }
  readEven();
}

void Song::setTrackKey(int track, const char* key, Value v) {
  if (track < 0 || (size_t)track >= tracks.size()) return;
  fm::Tx t = fStore.begin(std::string(key) == "mute" ? "Mute" : "Solo");
  putMix(t, track, key, v);
  t.commit();
}
void Song::setTrackFlag(int track, const char* key, bool on) { setTrackKey(track, key, Value::boolean(on)); }
void Song::setTop(const char* key, Value v, const char* label) {
  const fm::KeyId k = fm::key(key);
  if (v.isNull() && !fStore.root().find(k)) return;
  fm::Tx t = fStore.begin(label);
  if (v.isNull()) t.erase({}, k);
  else t.set({fm::Seg::key(k)}, std::move(v));
  t.commit();
}
bool Song::anySolo() const {
  for (const Track& t : tracks) if (t.solo) return true;
  return false;
}
bool Song::clearSolos() {
  if (!anySolo()) return false;
  fm::Tx t = fStore.begin("Clear solos");
  for (size_t i = 0; i < tracks.size(); ++i)
    if (tracks[i].solo) putMix(t, (int)i, "solo", Value::boolean(false));
  return t.commit();
}
void Song::setBpm(double b, bool live) {
  fm::Tx t = live && fLive ? fStore.amend() : fStore.begin("Tempo");
  t.set({fm::Seg::key(fm::key("bpm"))}, Value::num(std::clamp(b, 20.0, 999.0)));
  t.commit();
  if (live) fLive = true;
}
void Song::setLoop(bool on, double a, double b, bool live) {
  if (liveOn) return;  // the Live page is the loop
  fm::Tx t = tx("Loop", live);
  t.set({fm::Seg::key(fm::key("loop"))}, Value::boolean(on));
  fm::ObjBuilder r;
  r.set(fm::key("a"), Value::num(a));
  r.set(fm::key("b"), Value::num(b));
  t.set({fm::Seg::key(fm::key("loopRange"))}, r.build());
  done(t, live);
}

// ---- the Mixer (stage 8)
namespace {
Value trackAt(const Value& root, int i) { Value T = root.get("tracks"); return i >= 0 && (size_t)i < T.size() ? T.at(i) : Value(); }
std::string newId() {  // the page's rid(): 8 base-36 characters
  static uint64_t n = 0x9e3779b97f4a7c15ull ^ (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count();
  n = n * 6364136223846793005ull + 1442695040888963407ull;
  std::string o;
  uint64_t v = n >> 11;
  for (int i = 0; i < 8; ++i) { o += "0123456789abcdefghijklmnopqrstuvwxyz"[v % 36]; v /= 36; }
  return o;
}
}  // namespace
// one Mixer change = one undo step
namespace {
fm::Path tpath(int t, const char* key) { return {fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)t), fm::Seg::key(fm::key(key))}; }
}  // namespace
void Song::mixSet(const char* label, int t, const char* key, Value v) {
  if (t >= (int)tracks.size()) return;
  fm::Tx x = fAmend ? fStore.amend() : fStore.begin(fLabel.empty() ? std::string(label) : fLabel);
  fLabel.clear();
  fAmend = false;
  if (!v.isNull()) putMix(x, t, key, v);
  else if (t < 0) x.set({fm::Seg::key(fm::key(key))}, v);
  else if (v.isNull()) x.erase({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)t)}, fm::key(key));
  x.commit();
}
void Song::setTrackNum(int t, const char* key, double v) { mixSet(std::string(key) == "pan" ? "Pan" : "Volume", t, key, Value::num(v)); }
void Song::setSend(int t, const std::string& ret, double lv) {
  Value s = trackAt(shown(), t).get("sends");
  if (!s.isObj()) s = fm::emptyObj();
  mixSet("Send", t, "sends", fm::objWith(s, fm::key(ret), Value::num(std::clamp(lv, 0.0, 1.0))));
}
void Song::setSendPre(int t, const std::string& ret, bool pre) {
  Value s = trackAt(fStore.root(), t).get("sendPre");
  if (!s.isObj()) s = fm::emptyObj();
  mixSet("Send before fader", t, "sendPre", pre ? fm::objWith(s, fm::key(ret), Value::boolean(true)) : fm::objWithout(s, fm::key(ret)));
}
void Song::removeSend(int t, const std::string& ret) {
  if (t < 0 || t >= (int)tracks.size()) return;
  Value T = trackAt(shown(), t), s = T.get("sends"), p = T.get("sendPre");
  if (s.isObj()) mixSet("Remove send", t, "sends", fm::objWithout(s, fm::key(ret)));
  if (p.isObj() && !p.get(ret).isNull()) { amendNext(); mixSet("Remove send", t, "sendPre", fm::objWithout(p, fm::key(ret))); }
}
void Song::setOut(int t, const std::string& out) {
  if (t < 0) return;
  mixSet("Output", t, "out", out.empty() ? Value() : Value::str(out));
}
void Song::setMixerWidth(int t, float w) {
  if (t < 0) return;
  mixSet("Strip width", t, "mxw", w > 0 ? Value::num(std::round(w)) : Value());
}
void Song::setMasterDb(double db) { mixSet("Master volume", -1, "master", Value::num(std::clamp(db, -60.0, 6.0))); }
void Song::setVcas(Value list) {
  Value fRoot = fStore.root();
  fRoot = fm::objWith(fRoot, fm::key("vca"), list);
  // members of a VCA that is gone lose their tag
  std::vector<std::string> ids;
  for (size_t i = 0; i < list.size(); ++i) ids.push_back(text(list.at(i).get("id")));
  Value tl = fRoot.get("tracks");
  std::vector<Value> xs;
  bool ch = false;
  for (size_t i = 0; i < tl.size(); ++i) {
    std::string v = text(tl.at(i).get("vca"));
    if (!v.empty() && std::find(ids.begin(), ids.end(), v) == ids.end()) { xs.push_back(fm::objWithout(tl.at(i), fm::key("vca"))); ch = true; }
    else xs.push_back(tl.at(i));
  }
  if (ch) fRoot = fm::objWith(fRoot, fm::key("tracks"), fm::makeArr(std::move(xs)));
  commitRoot(fRoot, "VCA");
}
void Song::setTrackVca(int t, const std::string& v) { if (t >= 0) mixSet("VCA member", t, "vca", v.empty() ? Value() : Value::str(v)); }
void Song::setPicture(int t, const std::string& v) {
  if (t >= 0) { mixSet("Channel picture", t, "mxv", v.empty() ? Value() : Value::str(v)); return; }
  const Value R = fStore.root();
  if (v.empty() && R.get("mxvM").isNull()) return;
  commitRoot(v.empty() ? fm::objWithout(R, fm::key("mxvM")) : fm::objWith(R, fm::key("mxvM"), Value::str(v)), "Channel picture");
}
int Song::ownPictures() const {
  int n = masterMxv.empty() ? 0 : 1;
  for (const Track& t : tracks) n += t.mxv.empty() ? 0 : 1;
  return n;
}
long long Song::exportSeed() const {
  if (!fixedSeed) return -1;
  const Value v = fStore.root().get("seed");
  return v.isNum() && v.num() >= 0 ? (long long)v.num() : 1;
}

void Song::clearPictures() {
  if (!ownPictures()) return;
  Value R = fStore.root();
  const Value T = R.get("tracks");
  std::vector<Value> xs;
  for (size_t i = 0; i < T.size(); ++i) xs.push_back(T.at(i).get("mxv").isNull() ? T.at(i) : fm::objWithout(T.at(i), fm::key("mxv")));
  R = fm::objWith(fm::objWithout(R, fm::key("mxvM")), fm::key("tracks"), fm::makeArr(std::move(xs)));
  commitRoot(R, "Channel pictures");
}
void Song::setSongKey(const char* key, Value v, const char* label) {
  Value R = fStore.root();
  commitRoot(v.isNull() ? fm::objWithout(R, fm::key(key)) : fm::objWith(R, fm::key(key), v), label);
}
void Song::setMixValue(int t, const char* key, Value v) { if (t >= 0) mixSet("Mixer", t, key, v); }
void Song::setNote(int t, const std::string& note) { if (t >= 0) mixSet("Channel note", t, "note", note.empty() ? Value() : Value::str(note)); }
void Song::recallMix(const Value& byId, const Value& master, bool lv, bool pn, bool ms, bool sd, bool fx, const char* alsoKey, Value alsoV) {
  fm::Tx x = tx(named("Recall snapshot").c_str(), false);
  const Value S = shown(), tl = S.get("tracks");
  for (size_t i = 0; i < tl.size(); ++i) {
    const Value t = tl.at(i), r = byId.get(text(t.get("id")));
    if (!r.isObj()) continue;
    auto put = [&](const char* k, const Value& v) { if (!v.isNull() && !v.sameNode(t.get(k))) putMix(x, (int)i, k, v); };
    if (lv) put("vol", r.get("vol"));
    if (pn) {
      const Value split = t.get("split");
      if (r.get("split").isObj()) put("split", r.get("split"));
      else if (fm::scene::truthy(split.get("on"))) put("split", fm::objWith(split, fm::key("on"), Value::boolean(false)));  // the snapshot was taken without a split
      put("pan", r.get("pan"));
    }
    if (ms) { put("mute", r.get("mute")); put("solo", r.get("solo")); }
    if (sd) { put("sends", r.get("sends")); put("sendPre", r.get("pre")); }
    if (fx) {
      const Value F = t.get("fx"), R = r.get("fx");
      std::vector<Value> fs;
      bool any = false;
      for (size_t j = 0; j < F.size(); ++j) {
        Value f = F.at(j), q = R.get(text(f.get("id")));
        if (q.isObj()) { f = fm::objWith(f, fm::key("on"), q.get("on")); if (q.get("p").isObj()) f = fm::objWith(f, fm::key("p"), q.get("p")); }
        any = any || !f.sameNode(F.at(j));
        fs.push_back(f);
      }
      if (any) putMix(x, (int)i, "fx", fm::makeArr(std::move(fs)));
    }
  }
  if (lv && master.isNum() && !master.sameNode(S.get("master"))) putMix(x, -1, "master", master);
  if (alsoKey && !alsoV.isNull()) x.set({fm::Seg::key(fm::key(alsoKey))}, alsoV);
  else if (alsoKey && fStore.root().find(fm::key(alsoKey))) x.erase({}, fm::key(alsoKey));
  x.commit();
}

// the fx list of a track (or the master's mfx when t < 0), changed by f, written back as one step
void Song::editFx(const char* label, int t, const std::function<void(std::vector<Value>&)>& f) {
  Value L = t < 0 ? fStore.root().get("mfx") : trackAt(shown(), t).get("fx");
  std::vector<Value> xs;
  for (size_t i = 0; i < L.size(); ++i) xs.push_back(L.at(i));
  f(xs);
  mixSet(label, t, t < 0 ? "mfx" : "fx", fm::makeArr(std::move(xs)));
}
void Song::setFxOn(int t, int slot, bool on) {
  editFx(on ? "Effect on" : "Effect off", t, [&](std::vector<Value>& xs) { if (slot >= 0 && slot < (int)xs.size()) xs[slot] = fm::objWith(xs[slot], fm::key("on"), Value::boolean(on)); });
}
void Song::addFx(int t, const std::string& type, const std::vector<std::pair<std::string, double>>& defs, int at) {
  fm::ObjBuilder p;
  for (auto& [k, v] : defs) p.set(fm::key(k), Value::num(v));
  fm::ObjBuilder f;
  f.set(fm::key("id"), Value::str(newId()));
  f.set(fm::key("type"), Value::str(type));
  f.set(fm::key("on"), Value::boolean(true));
  f.set(fm::key("p"), p.build());
  Value fx = f.build();
  editFx("Add effect", t, [&](std::vector<Value>& xs) { xs.insert(at < 0 || at > (int)xs.size() ? xs.end() : xs.begin() + at, fx); });
}
void Song::addFx(int t, const Value& fx, int at) {
  editFx("Add effect", t, [&](std::vector<Value>& xs) { xs.insert(at < 0 || at > (int)xs.size() ? xs.end() : xs.begin() + at, fx); });
}
void Song::removeFx(int t, int slot) {
  editFx("Remove effect", t, [&](std::vector<Value>& xs) { if (slot >= 0 && slot < (int)xs.size()) xs.erase(xs.begin() + slot); });
}
std::vector<uint8_t> toneOf(const std::vector<float>& L, const std::vector<float>& R, double sr, int n, const std::atomic<bool>* stop) {
  std::vector<uint8_t> out;
  const size_t m = L.size();
  if (n <= 0 || !m || sr <= 0) return out;
  const float kl = 1 - (float)std::exp(-2 * 3.14159265358979 * 250 / sr), kh = 1 - (float)std::exp(-2 * 3.14159265358979 * 2500 / sr);
  float a = 0, a2 = 0, b = 0, b2 = 0, g = 0, g2 = 0, q = 0;  // two one-pole filters in a row per edge
  std::vector<float> t((size_t)n, -1.f);
  for (int i = 0; i < n; ++i) {
    if (stop && *stop) return {};
    const size_t s = m * (size_t)i / (size_t)n, e = std::max(s + 1, m * (size_t)(i + 1) / (size_t)n);
    double lo = 0, mi = 0, hi = 0;
    for (size_t k = s; k < e && k < m; ++k) {
      const float x = R.size() == m ? 0.5f * (L[k] + R[k]) : L[k];
      a += kl * (x - a); a2 += kl * (a - a2);
      b += kh * (x - b); b2 += kh * (b - b2);
      g += kl * (b2 - g);
      const float m1 = b2 - g;
      g2 += kl * (m1 - g2);
      const float ml = m1 - g2, h1 = x - b;
      q += kh * (h1 - q);
      const float h = h1 - q;
      lo += a2 * a2;
      mi += ml * ml;
      hi += h * h;
    }
    hi *= 2.5;  // highs carry less energy than they are heard
    const double all = lo + mi + hi;
    if (all > 1e-9) t[(size_t)i] = (float)((mi * 0.5 + hi) / all);
  }
  // a little smoothing, so the colour moves in shapes and not in specks; silence keeps its neighbour's colour
  float v = 0.5f;
  for (float x : t) if (x >= 0) { v = x; break; }
  out.resize((size_t)n);
  for (int i = 0; i < n; ++i) {
    if (t[(size_t)i] >= 0) v += 0.45f * (t[(size_t)i] - v);
    out[(size_t)i] = (uint8_t)std::lround(std::clamp(v, 0.f, 1.f) * 255);
  }
  return out;
}

void Song::moveFx(int t, int from, int to) {
  editFx("Move effect", t, [&](std::vector<Value>& xs) {
    if (from < 0 || from >= (int)xs.size()) return;
    Value v = xs[from];
    xs.erase(xs.begin() + from);
    const int at = std::clamp(to, 0, (int)xs.size());
    xs.insert(xs.begin() + at, v);
    fxSettle(xs, (size_t)at, 1);
  });
}

namespace {
// a copy of an effect with ids of its own, also for the effects inside a rack
Value freshFx(const Value& v, bool device = true) {
  if (v.isArr()) {
    std::vector<Value> xs;
    for (size_t i = 0; i < v.size(); ++i) xs.push_back(freshFx(v.at(i), true));
    return fm::makeArr(std::move(xs));
  }
  if (!v.isObj()) return v;
  Value o = v;
  for (uint32_t i = 0; i < v.obj()->size(); ++i) {
    Value k = v.obj()->valAt(i);
    if (k.isArr() || k.isObj()) o = fm::objWith(o, v.obj()->keyAt(i), freshFx(k, k.isArr()));
  }
  if (device && v.get("id").isStr() && v.get("type").isStr()) o = fm::objWith(o, fm::key("id"), Value::str(newId()));
  return o;
}
}  // namespace

Value Song::fxValue(int t, int slot) const {
  Value L = t < 0 ? fStore.root().get("mfx") : trackAt(shown(), t).get("fx");
  return slot >= 0 && slot < (int)L.size() ? L.at(slot) : Value();
}
void Song::insertFx(int t, const Value& fx, int at) {
  if (!fx.isObj()) return;
  Value n = fxTagged(freshFx(fx), {});
  editFx("Paste effect", t, [&](std::vector<Value>& xs) {
    const int i = at < 0 || at > (int)xs.size() ? (int)xs.size() : at;
    xs.insert(xs.begin() + i, n);
    fxSettle(xs, (size_t)i, 1);
  });
}
void Song::moveFxTo(int t, int slot, int to, int at, bool copy) {
  Value v = fxValue(t, slot);
  if (!v.isObj()) return;
  const std::string l = copy ? "Copy effect" : "Move effect";
  if (copy) { label(l); insertFx(to, v, at); return; }
  if (t == to) { moveFx(t, slot, at > slot ? at - 1 : at); return; }
  label(l);
  editFx("Move effect", t, [&](std::vector<Value>& xs) { xs.erase(xs.begin() + slot); });
  amendNext();
  label(l);
  editFx("Move effect", to, [&](std::vector<Value>& xs) {
    const int i = at < 0 || at > (int)xs.size() ? (int)xs.size() : at;
    xs.insert(xs.begin() + i, fxTagged(v, {}));
    fxSettle(xs, (size_t)i, 1);
  });
}

int Song::addReturn(const std::string& type, const std::vector<std::pair<std::string, double>>& defs, int from) {
  static const char* kCol[4] = {"#7fd0ff", "#c39bff", "#ffb36b", "#9be38a"};
  int n = 0;
  for (const Track& t : tracks) n += t.kind == "return";
  fm::ObjBuilder p, f, T, s;
  for (auto& [k, v] : defs) p.set(fm::key(k), Value::num(v));
  f.set(fm::key("id"), Value::str(newId()));
  f.set(fm::key("type"), Value::str(type));
  f.set(fm::key("on"), Value::boolean(true));
  f.set(fm::key("p"), p.build());
  const std::string id = "t" + newId();
  T.set(fm::key("id"), Value::str(id));
  T.set(fm::key("kind"), Value::str("return"));
  T.set(fm::key("name"), Value::str(std::string("Return ") + char('A' + n % 26)));
  T.set(fm::key("color"), Value::str(kCol[n % 4]));
  T.set(fm::key("vol"), Value::num(0.8));
  T.set(fm::key("pan"), Value::num(0));
  T.set(fm::key("mute"), Value::boolean(false));
  T.set(fm::key("solo"), Value::boolean(false));
  T.set(fm::key("fx"), fm::makeArr({f.build()}));
  T.set(fm::key("clips"), fm::makeArr({}));
  fm::Tx tx = fStore.begin("New return");
  Value L = tx.root().get("tracks");
  std::vector<Value> out;
  for (size_t i = 0; i < L.size(); ++i) {
    Value x = L.at(i);
    if ((int)i == from) {
      Value sd = x.get("sends");
      x = fm::objWith(x, fm::key("sends"), fm::objWith(sd.isObj() ? sd : fm::emptyObj(), fm::key(id), Value::num(0.5)));
    }
    out.push_back(x);
  }
  out.push_back(T.build());
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  if (!tx.commit()) return -1;
  return trackIndex(id);
}

bool Song::groupTrack(int t) {
  if (t < 0 || t >= (int)tracks.size() || tracks[t].kind == "return") return false;
  int n = 1;
  for (const Track& k : tracks) n += k.kind == "group";
  Value L = fStore.root().get("tracks"), x = L.at(t);
  const std::string id = "t" + newId();
  fm::ObjBuilder G;
  G.set(fm::key("id"), Value::str(id));
  G.set(fm::key("kind"), Value::str("group"));
  G.set(fm::key("name"), Value::str("Group " + std::to_string(n)));
  G.set(fm::key("color"), x.get("color"));
  G.set(fm::key("vol"), Value::num(1));
  G.set(fm::key("rel"), Value::num(1));
  G.set(fm::key("pan"), Value::num(0));
  G.set(fm::key("mute"), Value::boolean(false));
  G.set(fm::key("solo"), Value::boolean(false));
  G.set(fm::key("fx"), fm::makeArr({}));
  G.set(fm::key("clips"), fm::makeArr({}));
  G.set(fm::key("fold"), Value::boolean(false));
  if (x.get("grp").isStr()) G.set(fm::key("grp"), x.get("grp"));
  fm::Tx tx = fStore.begin("New group");
  std::vector<Value> out;
  for (size_t i = 0; i < L.size(); ++i) {
    if ((int)i == t) { out.push_back(G.build()); out.push_back(fm::objWith(x, fm::key("grp"), Value::str(id))); }
    else out.push_back(L.at(i));
  }
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(out)));
  return tx.commit();
}

// would `out` as the output of track t make a loop (it already plays into t)?
bool Song::outLoops(int t, const std::string& out) const {
  if (t < 0 || t >= (int)tracks.size()) return false;
  std::string id = out;
  for (size_t n = 0; n <= tracks.size(); ++n) {
    if (id == tracks[t].id) return true;
    const int i = trackIndex(id);
    if (i < 0) return false;
    const std::string& o = tracks[i].out;
    id = o.empty() || (o != "master" && trackIndex(o) < 0) ? tracks[i].grp : o;
    if (id.empty() || id == "master") return false;
  }
  return true;
}

void peaksFrom(const std::vector<float>& L, const std::vector<float>& R, double sr, Peaks& p, int n) {
  const size_t m = L.size();
  const bool st = R.size() >= m && m;
  auto lv = std::make_shared<al::dsp::PeakLevels>();
  lv->build(L.data(), st ? R.data() : nullptr, m, sr);
  p.levels = std::move(lv);
  if (p.n() > 0) return;
  p.frames = (double)m;
  p.sr = sr;
  p.mm.assign(2 * (size_t)n, 0);
  if (!m) return;
  std::vector<float> x;
  for (int i = 0; i < n; ++i) {
    const size_t a = m * i / n, b = std::max(a + 1, m * (i + 1) / n);
    x.assign(L.begin() + a, L.begin() + b);
    if (st) for (size_t k = a; k < b; ++k) x[k - a] = 0.5f * (L[k] + R[k]);
    float lo, hi;
    al::dsp::minMax(x.data(), x.size(), lo, hi);
    p.mm[2 * i] = al::dsp::peak16(lo);
    p.mm[2 * i + 1] = al::dsp::peak16(hi);
  }
}

int Song::writeAudio(const std::string& dir, std::string& err, const std::function<bool(const std::string& id)>& want) {
  // task NGP2: the first folder is the song's audio folder for good (the engine's scene and new audio use it); a later
  // call with another folder (an analysis) decodes what is missing there and keeps whole paths
  const bool own = fAudioDir.empty() || fAudioDir == dir;
  if (own) fAudioDir = dir;
  if (audio.empty() || fFile.bytes.empty()) return 0;
  std::error_code ec;
  std::filesystem::create_directories(dir, ec);
  fm::zip::Reader z;
  if (!z.open(fFile.bytes, err)) return 0;
  int n = 0;
  for (auto& [id, a] : audio) {
    if (fWav.count(id)) { ++n; continue; }
    if (want && !want(id)) continue;
    std::string bytes, e;
    if (!z.get(a.part, (size_t)2 << 30, bytes, e)) { err = e; continue; }
    std::vector<float> L, R;
    double rate = a.sr;
    if (!decodePart(bytes, a, L, R, rate, e)) { err = e; continue; }
    std::string fname;
    for (char c : id) fname += std::isalnum((unsigned char)c) || c == '_' || c == '-' ? c : '_';
    fname = "a_" + fname + ".wav";
    if (!writeWav(dir + "/" + fname, L, R, (int)rate)) { err = "cannot write " + fname; continue; }
    peaksFrom(L, R, rate, peaks[id]);
    if (own) fWav[id] = fname;
    else { auto u = std::filesystem::absolute(std::filesystem::u8path(dir + "/" + fname), ec).u8string(); fWav[id] = std::string(u.begin(), u.end()); }
    ++n;
  }
  return n;
}

namespace {
std::function<bool(const std::string&, const std::string&)> gAra;
std::function<std::string(const std::string&, const Value&)> gCortex;
bool absPath(const std::string& f) { return !f.empty() && (f[0] == '/' || f[0] == '\\' || (f.size() > 2 && f[1] == ':')); }
}  // namespace
namespace { double gHeadroom = -6; }
void setHeadroomDb(double db) { gHeadroom = std::clamp(db, -24.0, 0.0); }
double headroomDb() { return gHeadroom; }
double masterGainAt(double db) { return db <= -60 ? 0 : std::pow(10, gHeadroom / 20) * std::pow(10, db / 20); }
void setCortexFiles(std::function<std::string(const std::string&, const Value&)> file) { gCortex = std::move(file); }
void setAraFilter(std::function<bool(const std::string& path, const std::string& uid)> ok) { gAra = std::move(ok); }

std::string Song::wavPath(const std::string& buf) const {
  auto w = fWav.find(buf);
  if (w == fWav.end()) return "";
  return absPath(w->second) ? w->second : fAudioDir + "/" + w->second;
}

std::string Song::sceneJson(double sr, const std::string& audioDir, bool live) const {
  return fm::json::toText(sceneFrom(live && playSides ? value() : withoutSides(value()), sr, audioDir, live && (playOnly || !playClips.empty()) ? &playClips : nullptr));
}

std::vector<Value> Song::songClips(const std::string& track) const {
  std::vector<Value> r;
  Value T = value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i)
    if (text(T.at(i).get("id")) == track) { Value C = T.at(i).get("clips"); for (size_t j = 0; j < C.size(); ++j) r.push_back(C.at(j)); break; }
  return r;
}

std::vector<Value> Song::heardClips(const std::string& track) const {
  std::vector<Value> r = songClips(track);
  if (!playSides && sideFrom < kNoSide) r.erase(std::remove_if(r.begin(), r.end(), [this](const Value& c) { return num(c.get("start")) >= sideFrom - 1e-6; }), r.end());
  return r;
}

std::string Song::playNodeJson(const std::string& track, const std::vector<Value>& clips) const {
  // a song of this one track: the same scene code as a load, without the cost of every other track
  Value T = value().get("tracks"), one;
  for (size_t i = 0; i < T.size(); ++i) if (text(T.at(i).get("id")) == track) one = T.at(i);
  if (!one.isObj()) return "";
  PlayClips over{{track, clips}};
  Value n = sceneFrom(fm::objWith(value(), fm::key("tracks"), fm::makeArr({one})), 48000, fAudioDir, &over).get("nodes").at(0);
  const char* k = n.get("clips").isArr() ? "clips" : n.get("aclips").isArr() ? "aclips" : nullptr;
  const std::string slide = n.get("slide").isObj() ? ",\"slide\":" + fm::json::toText(n.get("slide")) : "";  // its notes slide on their pads
  return k ? std::string("{\"") + k + "\":" + fm::json::toText(n.get(k)) + slide + "}" : "";
}

std::string Song::sceneJsonLive(double sr, const std::string& audioDir) const { return fm::json::toText(sceneLive(sr, audioDir)); }

Value Song::sceneLive(double sr, const std::string& audioDir) const {
  if (!hearClip.empty()) if (Value one = sceneOfClip(hearClip, sr, audioDir); one.isObj()) return one;
  // as the playhead finds it: the mix of its section. The sends any mix opens are connected (fm::scene::Builder)
  const Value now = fMixId.empty() ? value() : fm::objWith(shown(), fm::key("mixOwn"), value().get("tracks"));
  Value sc = sceneFrom(playSides ? now : withoutSides(now), sr, audioDir, playOnly || !playClips.empty() ? &playClips : nullptr);
  if (fair.empty() && even.empty() && mpeTracks.empty()) return sc;
  Value N = sc.get("nodes");
  std::vector<Value> out;
  for (size_t i = 0; i < N.size(); ++i) {
    Value n = N.at(i);
    if (n.get("inst").isObj() && mpeTracks.count(text(n.get("id")))) n = fm::objWith(n, fm::key("npmpe"), Value::num(8));  // the most the engine has
    const double g = fair.empty() && even.empty() ? 1 : fairGain(std::string(n.get("id").str()));
    if (g != 1 && n.get("vol").isNum()) n = fm::objWith(n, fm::key("vol"), Value::num(n.get("vol").num() * g));
    out.push_back(n);
  }
  return withPadSlides(fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out))), now.get("tracks"));
}

std::string Song::sceneJsonOnly(double sr, const std::string& audioDir, const std::vector<std::string>& ids) const {
  return sceneJsonOf(value(), sr, audioDir, ids);
}

std::string Song::sceneJsonOf(const Value& whole, double sr, const std::string& audioDir, const std::vector<std::string>& ids) const {
  const Value S = withoutSides(whole);
  if (ids.empty()) return fm::json::toText(sceneFrom(S, sr, audioDir));
  // every other track (not group / return buses: they carry the kept tracks and the returns' share) is muted, solo off
  Value T = S.get("tracks");
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    const std::string kind = text(t.get("kind"));
    t = fm::objWith(t, fm::key("solo"), Value::boolean(false));
    if (kind != "group" && kind != "return") {
      const bool keep = std::find(ids.begin(), ids.end(), text(t.get("id"))) != ids.end();
      if (!keep) t = fm::objWith(t, fm::key("mute"), Value::boolean(true));
    }
    out.push_back(t);
  }
  return fm::json::toText(sceneFrom(fm::objWith(S, fm::key("tracks"), fm::makeArr(std::move(out))), sr, audioDir));
}

std::string Song::clipScene(int ti, int ci, double sr, const std::string& audioDir, bool* plugin) const {
  if (plugin) *plugin = false;
  const Value S = value(), T = S.get("tracks");
  if (ti < 0 || ti >= (int)T.size() || ti >= (int)tracks.size() || ci < 0 || ci >= (int)tracks[ti].clips.size()) return "";
  Value t = T.at(ti);
  if (!t.get("inst").isObj()) return "";
  if (fm::json::toText(t.get("inst")).find("vst3") != std::string::npos) { if (plugin) *plugin = true; return ""; }
  std::vector<Value> clips, fx;
  for (size_t i = 0; i < t.get("clips").size(); ++i)
    if (const Value c = t.get("clips").at(i); text(c.get("id")) == tracks[ti].clips[ci].id) clips.push_back(fm::objWithout(c, fm::key("mute")));
  if (clips.empty()) return "";
  for (size_t i = 0; i < t.get("fx").size(); ++i) {
    const std::string k = text(t.get("fx").at(i).get("type"));
    if (fm::scene::noteFxType(k)) fx.push_back(t.get("fx").at(i));
  }
  t = fm::objWith(t, fm::key("clips"), fm::makeArr(std::move(clips)));
  t = fm::objWith(t, fm::key("fx"), fm::makeArr(std::move(fx)));
  t = fm::objWith(t, fm::key("vol"), Value::num(1));
  t = fm::objWith(t, fm::key("pan"), Value::num(0));
  for (const char* k : {"split", "mute", "solo", "grp", "sends", "sendPre", "out"}) t = fm::objWithout(t, fm::key(k));
  Value s = fm::objWith(S, fm::key("tracks"), fm::makeArr({t}));
  s = fm::objWith(s, fm::key("mfx"), fm::makeArr({}));
  s = fm::objWith(s, fm::key("master"), Value::num(1));
  s = fm::objWithout(s, fm::key("space"));  // a clip on its own is not in the Stage's room
  return fm::json::toText(sceneFrom(s, sr, audioDir));
}

std::string Song::sceneJsonPart(double sr, const std::string& audioDir, const BouncePart& P) const {
  Value S = value(), T = S.get("tracks");
  auto in = [](const std::vector<std::string>& v, const std::string& id) { return std::find(v.begin(), v.end(), id) != v.end(); };
  std::map<std::string, std::string> up;
  for (size_t i = 0; i < T.size(); ++i) up[text(T.at(i).get("id"))] = text(T.at(i).get("grp"));
  auto inGroup = [&](std::string id) {
    for (int n = 0; n < 32 && !id.empty(); ++n) { if (id == P.group) return true; auto u = up.find(id); id = u == up.end() ? "" : u->second; }
    return false;
  };
  std::vector<Value> out;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    const std::string kind = text(t.get("kind")), id = text(t.get("id"));
    const bool member = !P.group.empty() && inGroup(id), keep = member || in(P.tracks, id);
    t = fm::objWith(t, fm::key("solo"), Value::boolean(false));
    if (!keep) {
      if (kind != "return") t = fm::objWith(t, fm::key("mute"), Value::boolean(true));
      out.push_back(t);
      continue;
    }
    if (id == P.group || !member) {  // the part itself: straight to the output, past its groups
      t = fm::objWith(fm::objWithout(fm::objWithout(t, fm::key("grp")), fm::key("ltNg")), fm::key("out"), Value::str("master"));
      t = fm::objWith(t, fm::key("mute"), Value::boolean(false));
    }
    if (!member && (!P.fx || P.upTo >= 0)) {
      std::vector<Value> kept;
      Value F = t.get("fx");
      for (size_t k = 0; k < F.size(); ++k)
        if ((P.fx && (int)k < P.upTo) || text(F.at(k).get("type")) == "sing" || fm::scene::noteFxType(text(F.at(k).get("type")))) kept.push_back(F.at(k));
      t = fm::objWith(t, fm::key("fx"), fm::makeArr(std::move(kept)));
    }
    if (!member && !(P.fx && P.level)) {
      t = fm::objWith(fm::objWith(t, fm::key("vol"), Value::num(1)), fm::key("pan"), Value::num(0));
      for (const char* k : {"split", "sends", "vca"}) t = fm::objWithout(t, fm::key(k));
      t = fm::objWith(t, fm::key("ownLive"), Value::str(!P.fx || !fm::scene::Builder::gainFront(t) ? "all" : "behind"));  // (a Gain before the effects is a part of their sound)
    }
    if (!P.clips.empty()) {
      std::vector<Value> cl;
      Value C = t.get("clips");
      for (size_t k = 0; k < C.size(); ++k)
        if (in(P.clips, text(C.at(k).get("id")))) cl.push_back(fm::objWith(C.at(k), fm::key("mute"), Value::boolean(false)));
      t = fm::objWith(t, fm::key("clips"), fm::makeArr(std::move(cl)));
    }
    out.push_back(t);
  }
  S = fm::objWith(fm::objWithout(S, fm::key("mfx")), fm::key("tracks"), fm::makeArr(std::move(out)));
  S = fm::objWithout(S, fm::key("space"));  // without the Stage's room: the part is placed in it when it plays in the song again
  if (!P.fx || !P.level) S = fm::objWithout(S, fm::key("sections"));  // a raw part has no sends for a section's mix to open
  if (const fm::ObjRep* o = S.get("pauto").obj()) {  // volume, pan and send lanes of a raw part do not play
    Value A = S.get("pauto");
    if (!P.fx || !P.level) for (uint32_t k = 0; k < o->size(); ++k)
      for (const std::string& id : P.tracks) {
        const std::string& key = fm::keyText(o->keyAt(k)), own = "t:" + id + ":";
        if (key.rfind(own, 0) != 0) continue;
        const std::string what = key.substr(own.size());
        if (!P.fx || what == "vol" || what == "pan" || what == "panl" || what == "panr" || what.rfind("sd-", 0) == 0) A = fm::objWithout(A, o->keyAt(k));
      }
    S = fm::objWith(S, fm::key("pauto"), A);
  }
  return fm::json::toText(sceneFrom(S, sr, audioDir, nullptr, &P));
}

std::string Song::addAudio(const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err, std::string flac) {
  return addAudioAs("a" + fm::pf::uuid().substr(0, 8) + fm::pf::uuid().substr(9, 4), L, R, sr, err, std::move(flac));
}

std::string Song::addRecording(const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err) {
  std::string buf;
  if (recordBits == 16) {
    // rounded with triangular dither, so a quiet tail fades into even noise instead of breaking up; what plays is what is saved
    uint32_t seed = 0x9E3779B9u;
    auto rnd = [&seed] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed / 4294967296.0; };
    auto round16 = [&](std::vector<float> v) {
      for (float& x : v)
        if (x != 0) x = (float)(std::clamp(std::floor(x * 32768.0 + rnd() - rnd() + 0.5), -32768.0, 32767.0) / 32768.0);  // silence stays silence
      return v;
    };
    const std::vector<float> l = round16(L), r = round16(R);
    buf = addAudio(l, r, sr, err, L.empty() ? std::string() : flacBytes(l, r, sr, 16));
  } else {
    buf = addAudio(L, R, sr, err, recordBits == 32 && !L.empty() ? floatBytes(L, R) : std::string());
  }
  if (!buf.empty()) fRecorded.insert(buf);
  return buf;
}

std::string Song::addAudioAs(const std::string& id, const std::vector<float>& L, const std::vector<float>& R, double sr, std::string& err, std::string flac) {
  if (L.empty()) { err = "the audio is empty"; return ""; }
  if (fAudioDir.empty()) { err = "no audio folder yet"; return ""; }
  if (id.empty() || audio.count(id)) { err = "the buffer id is taken"; return ""; }
  for (char ch : id) if (!std::isalnum((unsigned char)ch) && ch != '_' && ch != '-') { err = "a buffer id is letters, digits, _ and -"; return ""; }
  std::error_code ec;
  std::filesystem::create_directories(fAudioDir, ec);
  std::string fname = "a_" + id + ".wav";
  if (!writeWav(fAudioDir + "/" + fname, L, R, (int)std::lround(sr))) { err = "cannot write " + fname; return ""; }
  fWav[id] = fname;
  peaksFrom(L, R, sr, peaks[id]);
  Audio a;
  a.id = id;
  const bool exact = flac.compare(0, 4, "FZ01") == 0;  // floating point (floatBytes)
  a.part = "audio/" + id + (exact ? ".f32z" : ".flac");
  a.enc = exact ? "f32z" : "flac";
  a.sr = sr;
  a.ch = R.empty() ? 1 : 2;
  a.len = (int64_t)L.size();
  audio[id] = a;
  fm::pf::SaveInfo::Part p;
  p.name = a.part;
  p.bytes = flac.empty() ? flacBytes(L, R, sr) : std::move(flac);
  fm::ObjBuilder o;
  o.set(fm::key("id"), Value::str(id));
  o.set(fm::key("part"), Value::str(a.part));
  o.set(fm::key("enc"), Value::str(a.enc));
  o.set(fm::key("sr"), Value::num(sr));
  o.set(fm::key("ch"), Value::num(a.ch));
  o.set(fm::key("len"), Value::num((double)a.len));
  p.audio = o.build();
  fNewParts.push_back(std::move(p));
  return id;
}

Value Song::sceneFrom(const Value& from, double sr, const std::string& audioDir, const PlayClips* over, const BouncePart* part) const {
  Value song = cutAtPageEnd(from);
  // the launcher's clips in place of the song's own (`over`; with playOnly every other track plays none)
  auto played = [&](const std::string& id) -> const std::vector<Value>* {
    static const std::vector<Value> none;
    if (!over) return nullptr;
    auto it = over->find(id);
    return it != over->end() ? &it->second : playOnly ? &none : nullptr;
  };
  if (over) {
    Value T = song.get("tracks");
    std::vector<Value> out;
    for (size_t i = 0; i < T.size(); ++i) {
      Value t = T.at(i);
      if (const auto* p = played(text(t.get("id")))) t = fm::objWith(t, fm::key("clips"), fm::makeArr(std::vector<Value>(*p)));
      out.push_back(t);
    }
    song = fm::objWith(song, fm::key("tracks"), fm::makeArr(std::move(out)));
  }
  fm::scene::Options o;
  o.sampleRate = sr;
  o.headroomDb = gHeadroom;
  Value sc = fm::scene::build(song, o);
  if (part) sc = fm::objWith(sc, fm::key("master"), Value::num(1));  // no headroom: it plays through the master again
  sc = plugsInScene(sc);
  if (gAra) {  // task ARA: the first ARA plug-in (Melodyne...) among an audio track's effects plays the track's clips
    Value nodes = sc.get("nodes");
    std::vector<Value> out;
    for (size_t i = 0; i < nodes.size(); ++i) {
      Value n = nodes.at(i);
      Value fx = n.get("fx");
      if (text(n.get("kind")) == "audio")
        for (size_t k = 0; k < fx.size(); ++k) {
          const Value f = fx.at(k), p = f.get("p");
          if (text(f.get("type")) != "vst3" || !gAra(text(p.get("path")), text(p.get("uid")))) continue;
          std::vector<Value> L;
          for (size_t j = 0; j < fx.size(); ++j) L.push_back(fx.at(j));
          L[k] = fm::objWith(f, fm::key("p"), fm::objWith(p, fm::key("ara"), Value::boolean(true)));
          n = fm::objWith(n, fm::key("fx"), fm::makeArr(std::move(L)));
          break;
        }
      out.push_back(n);
    }
    sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out)));
  }
  if (gCortex) {  // Cortex: the models that are files (your own, and the downloaded real instruments)
    const Value nodes = sc.get("nodes"), own = song.get("crxModels");
    std::vector<Value> out;
    for (size_t i = 0; i < nodes.size(); ++i) {
      Value n = nodes.at(i), inst = n.get("inst");
      if (inst.isObj() && text(inst.get("preset")) == "cortex") {
        for (const char* k : {"ma", "mb", "mc", "md"})
          if (const std::string id = text(inst.get(k)); !id.empty())
            if (const std::string f = gCortex(id, own.get(id)); !f.empty()) inst = fm::objWith(inst, fm::key(std::string(k) + "file"), Value::str(f));
        n = fm::objWith(n, fm::key("inst"), inst);
      }
      out.push_back(n);
    }
    sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out)));
  }
  // a clip's envelopes as the engine reads them: {"vol": [[beat, value, bend], ...], ...} (engine/mix/clip_env.h)
  // a track on the launcher (or a page played in a take) plays other clips than its own: their envelopes, worked out the same way
  std::unordered_map<std::string, Track> launched;
  for (const Track& t : tracks)
    if (const auto* p = played(t.id)) {
      Track& l = launched[t.id];
      l.id = t.id;
      l.read = t.read;
      for (const Value& v : *p) l.clips.push_back(clipFrom(v));
      deriveEnv(l);
    }
  auto heard = [&](const Track& t) -> const Track& { auto i = launched.find(t.id); return i == launched.end() ? t : i->second; };
  auto env = [](const Track& t, const Clip& c) {
    if (!t.read) return Value();  // Read off: kept, not played
    fm::ObjBuilder E;
    bool any = false;
    for (const auto& [k, lane] : t.envP) {
      const std::vector<Pt> pts = envPlay(t, (int)(&c - t.clips.data()), k);
      if (pts.empty()) continue;
      std::vector<Value> ps;
      std::vector<al::RandPt> rnd;
      const std::vector<Pt> plain = bakeRandom(pts, rnd);
      for (size_t i = 0; i < plain.size(); ++i) {
        std::vector<Value> q = {Value::num(plain[i].b), Value::num(plain[i].v), Value::num(plain[i].c)};
        if (!rnd.empty())
          for (int j = 0; j < 2; ++j)
            if (rnd[i].w[j] > 0) { q.push_back(Value::num(rnd[i].n[j])); q.push_back(Value::num(rnd[i].w[j])); }
        ps.push_back(fm::makeArr(std::move(q)));
      }
      E.set(fm::key(k), fm::makeArr(std::move(ps)));
      any = true;
    }
    return any ? E.build() : Value();
  };
  if (std::any_of(tracks.begin(), tracks.end(), [&](const Track& t) { return !heard(t).envP.empty(); })) {  // the instrument clips' envelopes
    Value nodes = sc.get("nodes");
    std::vector<Value> out;
    for (size_t i = 0; i < nodes.size(); ++i) {
      Value n = nodes.at(i);
      const int ti = n.find("clips") ? trackIndex(text(n.get("id"))) : -1;
      if (ti >= 0 && !heard(tracks[ti]).envP.empty()) {
        const Track& T = heard(tracks[ti]);
        std::vector<Value> cl;
        for (size_t k = 0; k < n.get("clips").size(); ++k) {
          Value v = n.get("clips").at(k);
          for (const Clip& c : T.clips)
            if (c.midi && !c.mute && std::fabs(c.start - v.get("s").num()) < 1e-9) {
              if (const Value E = env(T, c); E.isObj()) v = fm::objWith(v, fm::key("env"), E);
              break;
            }
          cl.push_back(std::move(v));
        }
        n = fm::objWith(n, fm::key("clips"), fm::makeArr(std::move(cl)));
      }
      out.push_back(std::move(n));
    }
    sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out)));
  }
  if (!audioDir.empty() && !fWav.empty()) {  // the samples instruments play: the Sampler's own, its zones, the Drum kit's pads
    Value nodes = sc.get("nodes");
    std::vector<Value> out;
    auto fileOf = [&](const std::string& buf) {
      auto w = fWav.find(buf);
      return w == fWav.end() ? std::string() : absPath(w->second) ? w->second : audioDir + "/" + w->second;
    };
    auto withFiles = [&](Value inst, const char* list, const char* from) {
      const Value L = inst.get(list);
      if (!L.isArr()) return inst;
      std::vector<Value> o;
      bool any = false;
      for (size_t i = 0; i < L.size(); ++i) {
        Value x = L.at(i);
        const std::string b = text(x.get(from)), f = fileOf(b);
        if (!f.empty()) { x = fm::objWith(fm::objWith(x, fm::key("f"), Value::str(b)), fm::key("file"), Value::str(f)); any = true; }
        o.push_back(x);
      }
      return any ? fm::objWith(inst, fm::key(list), fm::makeArr(std::move(o))) : inst;
    };
    auto ownSounds = [&](Value at, const char* list) {  // Talavera's My sounds: ids with commas between (engine: p.sfiles, scene_load.h)
      const Value L = at.get(list);
      std::vector<Value> o;
      bool any = false;
      for (size_t i = 0; i < L.size(); ++i) {
        Value f = L.at(i), p = f.get("p");
        if (text(f.get("type")) == "tala" && text(p.get("tiles")) == "own") {
          const std::string ids = text(p.get("own"));
          std::vector<Value> files;
          for (size_t a = 0; a < ids.size();) {
            const size_t e = std::min(ids.find(',', a), ids.size());
            if (const std::string w = fileOf(ids.substr(a, e - a)); !w.empty()) files.push_back(Value::str(w));
            a = e + 1;
          }
          if (!files.empty()) { f = fm::objWith(f, fm::key("p"), fm::objWith(p, fm::key("sfiles"), fm::makeArr(std::move(files)))); any = true; }
        }
        o.push_back(f);
      }
      return any ? fm::objWith(at, fm::key(list), fm::makeArr(std::move(o))) : at;
    };
    auto instFiles = [&](Value inst) {
        const std::string kind = text(inst.get("preset"));
        if (kind == "sampler" || kind == "emit" || kind == "vgrain" || kind == "canvs")
          if (const std::string f = fileOf(text(inst.get(inst.get("sbuf").isStr() ? "sbuf" : "buf"))); !f.empty()) inst = fm::objWith(inst, fm::key("sfile"), Value::str(f));
        if (kind == "sampler") inst = withFiles(inst, "npz", "f");
        if (kind == "drums") inst = withFiles(inst, "pads", "buf");
        return inst;
    };
    for (size_t i = 0; i < nodes.size(); ++i) {
      Value n = nodes.at(i), inst = n.get("inst");
      if (inst.isObj()) {
        inst = instFiles(inst);
        if (text(inst.get("preset")) == "etrum")  // the instruments in its places have sounds of their own
          for (const char* k : {"a", "b"}) if (inst.get(k).isObj()) inst = fm::objWith(inst, fm::key(k), instFiles(inst.get(k)));
        n = fm::objWith(n, fm::key("inst"), inst);
      }
      n = ownSounds(n, "fx");
      out.push_back(n);
    }
    sc = ownSounds(fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out))), "masterFx");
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
          const bool p = launched.count(id) > 0;
          const Track& T = heard(t);
          std::optional<Edges> edges;
          for (const Clip& c : T.clips) {
            auto w = fWav.find(c.buf);
            const std::string cid = p ? c.id.substr(0, c.id.find('~')) : c.id;  // a launcher copy is "<clip>~<n>"
            auto pa = playAs.find(cid);  // task NGP clipfx: the clip devices' render of the used audio
            const bool picked = part && !part->clips.empty();
            if (picked && std::find(part->clips.begin(), part->clips.end(), c.id) == part->clips.end()) continue;
            if (c.midi || (c.mute && !picked) || (w == fWav.end() && pa == playAs.end())) continue;
            fm::ObjBuilder A;
            auto ww = c.warpOn ? warpWav.find(cid) : warpWav.end();
            if (pa != playAs.end()) A.set(fm::key("file"), Value::str(pa->second));  // the clip devices' render (warp included)
            else if (ww != warpWav.end()) A.set(fm::key("file"), Value::str(ww->second));
            else A.set(fm::key("file"), Value::str(absPath(w->second) ? w->second : audioDir + "/" + w->second));
            A.set(fm::key("id"), Value::str(c.id));  // task ARA: an ARA plug-in's selection and notes name the clip
            // task ARA: what the sound is called in the song, whatever folder its file lies in this time: an ARA plug-in's saved edits are found by it
            A.set(fm::key("src"), Value::str(pa != playAs.end() || ww != warpWav.end() ? c.buf + "~" + cid : c.buf));
            A.set(fm::key("at"), Value::num(c.start));
            A.set(fm::key("off"), Value::num(pa != playAs.end() ? c.cut * spb : ww != warpWav.end() ? tempo.span(c.start - c.off, c.start) : c.off * spb));
            A.set(fm::key("dur"), Value::num(c.len * spb));
            A.set(fm::key("gain"), Value::num(std::pow(10, c.gain / 20)));
            // fades (seconds) and the clip's envelopes (beats, the visible dots), as the page's aclips carry them
            double fi = c.fi * spb, fo = c.fo * spb;
            if (c.ef) {
              if (!edges) edges.emplace(T, tempo);
              fi = std::max(fi, std::min(edges->in(c), c.len * spb / 4));
              fo = std::max(fo, std::min(edges->out(c), c.len * spb / 4));
            }
            if (fi > 0) A.set(fm::key("fi"), Value::num(fi));
            if (fo > 0) A.set(fm::key("fo"), Value::num(fo));
            if (c.fic != 0) A.set(fm::key("ki"), Value::num(std::pow(4.0, -c.fic)));  // the page's fadeK
            if (c.foc != 0) A.set(fm::key("ko"), Value::num(std::pow(4.0, -c.foc)));
            if (c.fis) A.set(fm::key("si"), Value::num(1));
            if (c.fos) A.set(fm::key("so"), Value::num(1));
            if (const Value E = env(T, c); E.isObj()) A.set(fm::key("env"), E);
            ac.push_back(A.build());
          }
        }
        n = fm::objWith(n, fm::key("aclips"), fm::makeArr(std::move(ac)));
      }
      out.push_back(n);
    }
    sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(out)));
  }
  return withPadSlides(sc, song.get("tracks"));
}

std::string Song::warpJob(const Clip& c, const std::string& audioDir, const std::string& outRaw, std::string& key) const {
  auto w = fWav.find(c.buf);
  if (c.midi || !c.warpOn || w == fWav.end() || c.warp.size() < 2) return "";
  auto au = audio.find(c.buf);
  const double len = au != audio.end() && au->second.sr > 0 ? (double)au->second.len / au->second.sr : 0;
  const double spb = 60.0 / bpm;
  std::vector<std::pair<double, double>> p;  // (s, t)
  const double og = c.start - c.off;  // the recording's start in the song
  for (const WarpPt& q : c.warp) p.push_back({q.s, tempo.on() ? q.b : q.b * spb});
  if (tempo.on()) p = warpLine(std::move(p), len, og, tempo);  // the tempo changes between the markers too
  std::sort(p.begin(), p.end());
  // the edges: the first and last segments' rate carried to the recording's start and end
  if (p.front().first > 1e-6) {
    double r = (p[1].second - p[0].second) / std::max(1e-9, p[1].first - p[0].first), t = p[0].second - p[0].first * r;
    if (t >= 0) p.insert(p.begin(), {0, t});
  }
  if (len > p.back().first + 1e-6) {
    size_t n = p.size();
    double r = (p[n - 1].second - p[n - 2].second) / std::max(1e-9, p[n - 1].first - p[n - 2].first);
    p.push_back({len, p.back().second + (len - p.back().first) * r});
  }
  std::string pts;
  for (auto& [s, t] : p) {
    if (!pts.empty()) pts += ',';
    std::string a, b;
    fm::json::writeNumber(a, std::round(s * 1e6) / 1e6);
    fm::json::writeNumber(b, std::round(std::max(0.0, t) * 1e6) / 1e6);
    pts += a + "," + b;
  }
  const std::string mode = c.warpMode == "cx" ? "" : c.warpMode == "smooth" ? "" : c.warpMode;
  key = c.buf + "|" + c.warpMode + (c.warpMode == "cx" ? c.warpQ : "") + "|" + pts;
  std::string j = "{\"cmd\":\"ajob\",\"kind\":\"";
  j += c.warpMode == "cx"    ? std::string("cx\",\"q\":") + (c.warpQ == "l" ? "1" : c.warpQ == "h" ? "2" : "0") + ",\"guard\":true"
       : c.warpMode == "tex" ? "warp\",\"mode\":\"\",\"tex\":true,\"g\":60,\"f\":0.25"
       : c.warpMode == "ton" ? "warp\",\"mode\":\"\",\"ton\":true"
                             : "warp\",\"mode\":" + fm::json::toText(Value::str(mode));
  j += ",\"in\":" + fm::json::toText(Value::str(audioDir + "/" + w->second)) + ",\"out\":" + fm::json::toText(Value::str(outRaw)) +
       ",\"pts\":\"" + pts + "\"}";
  return j;
}

std::string Song::warpName(const std::string& key) {
  char h[24];
  std::snprintf(h, sizeof h, "w_%016llx", (unsigned long long)std::hash<std::string>{}(key));
  return h;
}

bool Song::warpRawToWav(const std::string& raw, const std::string& wav, double seconds, int sr) {
  std::ifstream f(raw, std::ios::binary | std::ios::ate);
  if (!f) return false;
  const size_t bytes = (size_t)f.tellg(), n = (size_t)std::llround(seconds * sr);
  if (!n || bytes % (n * 4) || bytes / (n * 4) < 1 || bytes / (n * 4) > 2) return false;
  f.seekg(0);
  std::vector<float> L(n), R;
  f.read((char*)L.data(), (std::streamsize)(n * 4));
  if (bytes / (n * 4) == 2) { R.resize(n); f.read((char*)R.data(), (std::streamsize)(n * 4)); }
  if (!f) return false;
  return writeWav(wav, L, R.empty() ? L : R, sr);
}

}  // namespace fn::song
