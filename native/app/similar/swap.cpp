// Fortuan Native: similar sounds, the swap (see swap.h).
#include "similar/swap.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>

#include "core/app_core.h"
#include "devices/dock.h"
#include "devices/drum_pads.h"
#include "devices/song_link.h"
#include "files/audio.h"
#include "samples/install.h"
#include "samples/library.h"
#include "song/song.h"

namespace fn::sim {
using fm::Value;

namespace {
constexpr size_t kLibraryPads = 48;   // one-shots of the library a pad's list takes
constexpr size_t kLibraryMost = 64;   // samples a Sampler's or a clip's list holds
constexpr size_t kSeenMost = 256;
constexpr size_t kRefsMost = 200;

std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
double num(const Value& v, double d = 0) { return v.isNum() ? v.num() : d; }
bool yes(const Value& v) { return v.isBool() && v.boolean(); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

Value printValue(const Print& p) {
  std::vector<Value> xs;
  if (!p.ok()) return fm::makeArr({});
  xs.push_back(Value::num(std::round(p.d * 1000) / 1000));
  for (double v : p.fp) xs.push_back(Value::num(std::round(v * 1000) / 1000));
  return fm::makeArr(std::move(xs));
}
Print printFrom(const Value& a) {
  Print p;
  if (!a.isArr() || a.size() != 35) return p;
  p.d = num(a.at(0));
  for (size_t i = 1; i < 35; ++i) p.fp.push_back(num(a.at(i)));
  return p;
}
smp::Info infoOf(const Print& p) {
  smp::Info i;
  i.v = 1;
  i.d = p.d;
  i.fp = p.fp;
  return i;
}
// a file's name without its ending, as a pad or a clip is called
std::string plainName(std::string n) {
  if (const size_t dot = n.rfind('.'); dot != std::string::npos && dot > 0 && n.size() - dot <= 6) n.resize(dot);
  return n;
}
std::string pct(double score) { return std::to_string((int)std::lround(std::clamp(score, 0.0, 1.0) * 100)) + "%"; }
}  // namespace

bool Swapper::Session::has(const std::string& key) const { return std::find(seen.begin(), seen.end(), key) != seen.end(); }

Swapper::Swapper(AppCore& app, Book& book, Listener& listener) : fApp(app), fBook(book), fListener(listener) {}

// ---------------------------------------------------------------- what the song keeps
void Swapper::load() {
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  if (S == fOf && (!A || A->songsOpened() == fOfN)) return;
  fOf = S;
  fOfN = A ? A->songsOpened() : -1;
  fRefs.clear();
  fBufs.clear();
  if (!S) return;
  const Value v = S->viewValue("similar");
  if (const fm::ObjRep* r = v.get("refs").obj())
    for (uint32_t i = 0; i < r->size(); ++i) {
      const Value o = r->valAt(i);
      Session s;
      s.k = text(o.get("k"));
      s.n = text(o.get("n"));
      s.p = text(o.get("p"));
      s.kind = text(o.get("kind"));
      s.v = o.get("v");
      s.fp = printFrom(o.get("fp"));
      const Value seen = o.get("seen");
      for (size_t q = 0; q < seen.size(); ++q) s.seen.push_back(text(seen.at(q)));
      if (!s.k.empty()) fRefs[std::string(fm::keyText(r->keyAt(i)))] = std::move(s);
    }
  if (const fm::ObjRep* r = v.get("bufs").obj())
    for (uint32_t i = 0; i < r->size(); ++i) fBufs[std::string(fm::keyText(r->keyAt(i)))] = text(r->valAt(i));
}

void Swapper::save() {
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  if (!S || S != fOf) return;
  if (fRefs.size() > kRefsMost) {  // first sounds of tracks and clips that are gone
    for (auto it = fRefs.begin(); it != fRefs.end();) {
      const std::string& id = it->first;
      bool there = true;
      int t = 0, c = 0;
      if (id.rfind("clip:", 0) == 0) there = S->findClip(id.substr(5), t, c);
      else if (const size_t a = id.find(':'); a != std::string::npos) {
        const size_t b = id.find(':', a + 1);
        there = S->trackIndex(id.substr(a + 1, b == std::string::npos ? b : b - a - 1)) >= 0;
      }
      it = there ? std::next(it) : fRefs.erase(it);
    }
  }
  fm::ObjBuilder refs, bufs, all;
  for (auto& [id, s] : fRefs) {
    fm::ObjBuilder o;
    o.set(fm::key("k"), Value::str(s.k));
    o.set(fm::key("n"), Value::str(s.n));
    if (!s.p.empty()) o.set(fm::key("p"), Value::str(s.p));
    if (!s.kind.empty()) o.set(fm::key("kind"), Value::str(s.kind));
    o.set(fm::key("v"), s.v);
    o.set(fm::key("fp"), printValue(s.fp));
    std::vector<Value> seen;
    for (auto& k : s.seen) seen.push_back(Value::str(k));
    o.set(fm::key("seen"), fm::makeArr(std::move(seen)));
    refs.set(fm::key(id), o.build());
  }
  for (auto& [path, buf] : fBufs) if (S->audio.count(buf)) bufs.set(fm::key(path), Value::str(buf));
  all.set(fm::key("refs"), refs.build());
  all.set(fm::key("bufs"), bufs.build());
  S->setViewValue("similar", all.build(), false);
}

Swapper::Session* Swapper::session(const std::string& id) {
  auto it = fRefs.find(id);
  return it == fRefs.end() ? nullptr : &it->second;
}

std::string Swapper::pathOfBuf(const std::string& buf) const {
  for (auto& [path, b] : fBufs) if (b == buf) return path;
  return "";
}

Value Swapper::kitPads(const Value& inst) const {
  dev::DeviceState s;
  s.type = "drums";
  if (inst.get("pads").isArr()) s.nest["pads"] = inst.get("pads");
  return dev::pads::list(s);
}

// a library file as a recording of the song (once per file and song)
std::string Swapper::import(const std::string& path, const std::string& name, double maxSecs, double* secs) {
  song::Song* S = fApp.arrangement() ? fApp.arrangement()->song() : nullptr;
  if (!S) return "";
  if (auto it = fBufs.find(path); it != fBufs.end()) {
    if (auto a = S->audio.find(it->second); a != S->audio.end() && a->second.sr > 0) {
      if (secs) *secs = (double)a->second.len / a->second.sr;
      return it->second;
    }
  }
  smp::Pcm p;
  std::string err;
  if (!smp::decodeFile(path, p, maxSecs, &err) || p.L.empty()) {
    if (say) say("Could not read " + name + (err.empty() ? "" : ": " + err), 3);
    return "";
  }
  const std::string buf = S->addAudio(p.L, p.ch > 1 ? p.R : std::vector<float>(), p.sr, err);
  if (buf.empty()) { if (say) say("Could not add " + name + ": " + err, 3); return ""; }
  fBufs[path] = buf;
  if (secs) *secs = (double)p.L.size() / p.sr;
  return buf;
}

// what a recording of the song sounds like: a library file's own print, or it is listened to here (s..e seconds of it;
// e <= s = to its end). A slice (a pad) counts as a hit: two seconds, its silent end left off.
bool Swapper::printOfBuf(const std::string& buf, double s, double e, const std::string& name, Print& out, std::string& kind, std::string& key) {
  song::Song* S = fApp.arrangement() ? fApp.arrangement()->song() : nullptr;
  if (!S || buf.empty()) return false;
  const bool whole = s <= 1e-6 && e <= 1e-6;
  const std::string path = pathOfBuf(buf);
  smp::SamplesFeature* F = fApp.samples();
  if (!path.empty() && s <= 1e-6) {
    key = "s:" + path;
    smp::Sample it;
    if (F && F->lib.get(path, &it) && it.a.fp.size() == 34) { out = printOf(it.a); kind = it.a.kind; return true; }
  } else {
    char b[64];
    std::snprintf(b, sizeof b, ":%.4f:%.4f", s, e);
    key = "b:" + buf + b;
  }
  if (auto it = fOwn.find(key); it != fOwn.end()) { out = it->second.print; kind = it->second.kind; return out.ok(); }
  files::Pcm a;
  std::string err;
  Own own;
  if (files::readAudio(S->wavPath(buf), a, err) && a.sr > 0 && !a.L.empty()) {
    const size_t from = std::min(a.L.size(), (size_t)(std::max(0.0, s) * a.sr));
    size_t to = e > s ? std::min(a.L.size(), (size_t)(e * a.sr)) : a.L.size();
    to = std::min(to, from + (size_t)((whole ? 30 : kListenSecs) * a.sr));
    if (to > from) {
      std::vector<float> L(a.L.begin() + (long)from, a.L.begin() + (long)to), R;
      if (a.R.size() >= to) R.assign(a.R.begin() + (long)from, a.R.begin() + (long)to);
      if (whole) {
        smp::Pcm p;
        p.sr = a.sr;
        p.ch = R.empty() ? 1 : 2;
        p.frames = (int64_t)L.size();
        p.R = R.empty() ? L : std::move(R);
        p.L = std::move(L);
        const smp::Info i = smp::analyse(p, name);
        own.print = printOf(i);
        own.kind = i.kind;
      } else {
        own.print = printOfAudio(L, R, a.sr);
        own.kind = "one-shot";
      }
    }
  }
  fOwn[key] = own;
  out = own.print;
  kind = own.kind;
  return out.ok();
}

// ---------------------------------------------------------------- the plan of one target
Swapper::Plan Swapper::plan(const Target& t) {
  Plan p;
  p.t = t;
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  dev::DevicesDock* dock = fApp.devicesDock();
  if (!S || !dock) { p.why = "Open a song first"; return p; }
  load();
  smp::SamplesFeature* F = fApp.samples();
  Sound curSound;
  auto fromBook = [&](const std::string& key, Print& out, const Sound& sound) {
    if (const Print* b = fBook.find(key)) out = *b;
    else if (!key.empty() && !fBook.failed(key)) p.hear.push_back(sound);
  };
  // the samples of the library that sound most like the first sound
  auto library = [&](const std::string& kind, double longest, size_t most) {
    if (!F || !p.s.fp.ok()) return;
    for (auto& [it, score] : F->lib.similarTo(infoOf(p.s.fp), 400)) {
      (void)score;
      if (it.a.fp.size() != 34 || (!kind.empty() && it.a.kind != kind) || (longest > 0 && it.a.d > longest)) continue;
      Choice c;
      c.key = "s:" + it.path;
      c.name = plainName(it.name);
      c.from = "Samples";
      c.path = it.path;
      c.print = printOf(it.a);
      p.choices.push_back(std::move(c));
      if (--most == 0) break;
    }
  };
  Value inst;
  const dev::DeviceDef* def = nullptr;
  if (t.kind != Target::Clip) {
    p.track = dock->trackId();
    inst = dock->instNow();
    if (!inst.isObj() || S->trackIndex(p.track) < 0) { p.why = "This track has no instrument"; return p; }
    def = dev::Catalog::get().inst(dev::deviceType(inst));
    if (!def) { p.why = "This track has no instrument"; return p; }
  }
  if (t.kind == Target::Pad) {
    if (def->type != "drums" || t.pad < 0 || t.pad > 15) { p.why = "This is not a pad of the Drum kit"; return p; }
    const Value pad = kitPads(inst).at((size_t)t.pad);
    const std::string type = text(pad.get("type"));
    p.id = "pad:" + p.track + ":" + std::to_string(t.pad);
    p.cur = pad;
    p.curName = pad.get("name").isStr() ? text(pad.get("name")) : std::string(dev::pads::typeOf(type).name);
    p.label = p.curName;
    if (type.empty() || type == "off") { p.why = "This pad is empty"; return p; }
    p.curKind = "one-shot";
    if (type == "smp") printOfBuf(text(pad.get("buf")), num(pad.get("s")), num(pad.get("e")), p.curName, p.curPrint, p.curKind, p.curKey);
    else {
      p.curKey = padKey(pad);
      fromBook(p.curKey, p.curPrint, soundOfPad(pad));
    }
  } else if (t.kind == Target::Preset) {
    p.id = "inst:" + p.track;
    p.label = def->name;
    if (!canListen(*def)) { p.why = "Fortuan cannot listen to " + def->name + " by itself, so it has no similar sounds"; return p; }
    for (auto& c : presetChoices(*def, &dock->ownPresets())) {
      Choice x;
      x.key = c.key;
      x.name = c.name;
      x.preset = c.id;
      fromBook(x.key, x.print, soundOfInst(c.inst));
      p.choices.push_back(std::move(x));
    }
    if (p.choices.size() < 2) { p.why = def->name + " has no other presets to swap to"; return p; }
    dev::DevicePanel* panel = dock->instPanel();
    p.curPreset = panel ? panel->state().preset : text(inst.get("ipk"));
    p.cur = inst;
    for (auto& c : p.choices)
      if (!p.curPreset.empty() && c.preset == p.curPreset) { p.curKey = c.key; p.curName = c.name; p.curPrint = c.print; }
    if (p.curKey.empty()) {  // the dials were moved: what they stand at is listened to
      p.curPreset.clear();
      p.curKey = instKey(inst);
      p.curName = "your own " + def->name + " sound";
      fromBook(p.curKey, p.curPrint, soundOfInst(inst));
    }
  } else if (t.kind == Target::Sample) {
    p.id = "smp:" + p.track;
    p.label = def->name;
    if (!playsSample(def->type)) { p.why = def->name + " does not play a sample"; return p; }
    // a Sampler made from a sound of the song ("To Sampler") plays it as its one zone
    const Value Z = inst.get("npz");
    if (Z.isArr() && Z.size() > 1) { p.why = "This Sampler plays several zones. The swap works on a Sampler that plays one sample"; return p; }
    const std::string buf = Z.isArr() && Z.size() == 1 ? text(Z.at(0).get("f")) : text(inst.get("buf"));
    p.cur = Value::str(buf);
    if (buf.empty() || buf[0] == '@') {  // one of the app's own samples: the instrument is listened to as it stands
      p.curKey = instKey(inst);
      p.curName = "the sample of " + def->name;
      p.curKind = def->type == "sampler" ? "one-shot" : "";  // keys play it: a hit or a note, not a loop
      fromBook(p.curKey, p.curPrint, soundOfInst(inst));
    } else {
      const std::string path = pathOfBuf(buf), zone = Z.isArr() && Z.size() == 1 ? text(Z.at(0).get("name")) : std::string();
      p.curName = !zone.empty() ? zone : path.empty() ? "the recording" : plainName(std::filesystem::path(std::u8string(path.begin(), path.end())).filename().string());
      printOfBuf(buf, 0, 0, p.curName, p.curPrint, p.curKind, p.curKey);
    }
  } else {
    int ti = 0, ci = 0;
    if (!S->findClip(t.clip, ti, ci) || S->tracks[(size_t)ti].clips[(size_t)ci].buf.empty()) { p.why = "Select an audio clip first"; return p; }
    const song::Clip& c = S->tracks[(size_t)ti].clips[(size_t)ci];
    p.id = "clip:" + t.clip;
    p.track = S->tracks[(size_t)ti].id;
    p.cur = S->value().get("tracks").at((size_t)ti).get("clips").at((size_t)ci);
    p.curName = c.name.empty() ? "the clip" : plainName(c.name);
    p.label = p.curName;
    printOfBuf(c.buf, 0, 0, p.curName, p.curPrint, p.curKind, p.curKey);
  }
  // the first sound: the one kept with the song while what sounds now came from it, else what sounds now
  Session* s = session(p.id);
  if (s && (s->k == p.curKey || s->has(p.curKey))) {
    p.s = *s;
    if (!p.s.fp.ok() && p.s.k == p.curKey) { p.s.fp = p.curPrint; p.s.kind = p.curKind; }
  } else {
    p.s = Session();
    p.s.k = p.curKey;
    p.s.n = p.curName;
    p.s.p = p.curPreset;
    p.s.kind = p.curKind;
    p.s.v = p.cur;
    p.s.fp = p.curPrint;
  }
  if (!p.s.fp.ok()) {
    if (p.hear.empty()) p.why = p.curName + " is silent, so there is nothing to compare";
    return p;  // with hear: it has to be listened to first
  }
  if (t.kind == Target::Pad) {
    for (auto& c : padChoices()) {
      Choice x;
      x.key = c.key;
      x.name = c.name;
      x.from = c.from;
      x.v = c.sound;
      Sound snd;
      snd.key = c.key;
      snd.pad = c.sound;
      fromBook(x.key, x.print, snd);
      p.choices.push_back(std::move(x));
    }
    library("one-shot", 4, kLibraryPads);
  } else if (t.kind == Target::Sample || t.kind == Target::Clip) {
    library(p.s.kind, 0, kLibraryMost);
    if (p.choices.empty()) {
      p.why = F && F->lib.size() ? "No similar samples found yet. Fortuan may still be listening to your sample folders"
                                         : "Add a sample folder in the Browser first: the similar sounds come from your samples";
      return p;
    }
  }
  std::vector<const Print*> pool;
  for (auto& c : p.choices) pool.push_back(c.print.ok() && c.key != p.s.k ? &c.print : nullptr);
  p.order = rank(p.s.fp, pool);
  // the very same sound under another name (the clip's own file in the library, a copy of it) is no swap
  p.order.erase(std::remove_if(p.order.begin(), p.order.end(), [&](const std::pair<int, double>& o) {
                  return o.second > 0.9995 && p.choices[(size_t)o.first].key != p.curKey;
                }), p.order.end());
  p.pos = -1;
  if (p.curKey != p.s.k)
    for (size_t i = 0; i < p.order.size(); ++i) if (p.choices[(size_t)p.order[i].first].key == p.curKey) p.pos = (int)i;
  p.ok = !p.order.empty();
  if (!p.ok && p.hear.empty()) p.why = "There are no similar sounds for " + p.curName;
  return p;
}

// ---------------------------------------------------------------- what there is to swap
bool Swapper::isKit() {
  dev::DevicesDock* dock = fApp.devicesDock();
  if (!dock || !fApp.arrangement() || !fApp.arrangement()->song()) return false;
  const Value inst = dock->instNow();
  return inst.isObj() && dev::deviceType(inst) == "drums";
}

bool Swapper::instTarget(Target& out, std::string* why) {
  dev::DevicesDock* dock = fApp.devicesDock();
  const Value inst = dock && fApp.arrangement() && fApp.arrangement()->song() ? dock->instNow() : Value();
  const dev::DeviceDef* def = inst.isObj() ? dev::Catalog::get().inst(dev::deviceType(inst)) : nullptr;
  if (!def) { if (why) *why = "Select a track with an instrument, or an audio clip, first"; return false; }
  out = Target();
  out.kind = playsSample(def->type) ? Target::Sample : Target::Preset;
  return true;
}

std::vector<Target> Swapper::pads() {
  std::vector<Target> out;
  if (!isKit()) return out;
  const Value L = kitPads(fApp.devicesDock()->instNow());
  for (int i = 0; i < 16; ++i) {
    const Value p = L.at((size_t)i);
    if (text(p.get("type")) == "off" || text(p.get("type")).empty() || yes(p.get("lock"))) continue;
    Target t;
    t.kind = Target::Pad;
    t.pad = i;
    out.push_back(t);
  }
  return out;
}

std::vector<Target> Swapper::clips() {
  std::vector<Target> out;
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  if (!S) return out;
  for (auto& id : A->selected()) {
    int t = 0, c = 0;
    if (!S->findClip(id, t, c) || S->tracks[(size_t)t].clips[(size_t)c].buf.empty()) continue;
    Target x;
    x.kind = Target::Clip;
    x.clip = id;
    out.push_back(x);
  }
  return out;
}

bool Swapper::locked(int pad) {
  if (!isKit() || pad < 0 || pad > 15) return false;
  return yes(kitPads(fApp.devicesDock()->instNow()).at((size_t)pad).get("lock"));
}

void Swapper::lock(int pad, bool on) {
  if (!isKit() || pad < 0 || pad > 15) return;
  dev::DevicesDock* dock = fApp.devicesDock();
  const Value inst = dock->instNow(), L = kitPads(inst);
  std::vector<Value> xs;
  for (int i = 0; i < 16; ++i) {
    Value p = L.at((size_t)i);
    if (i == pad) p = on ? with(p, "lock", Value::boolean(true)) : fm::objWithout(p, fm::key("lock"));
    xs.push_back(p);
  }
  dev::DevicePanel* panel = dock->instPanel();
  dock->putInst(with(inst, "pads", fm::makeArr(std::move(xs))), panel ? panel->state().preset : std::string());
}

bool Swapper::away(const Target& t) {
  const Plan p = plan(t);
  return !p.s.k.empty() && p.curKey != p.s.k;
}

std::string Swapper::firstName(const Target& t) {
  const Plan p = plan(t);
  return p.curKey != p.s.k ? p.s.n : std::string();
}

std::vector<Shown> Swapper::list(const Target& t, size_t n, bool* pending) {
  Plan p = plan(t);
  ui::ArrangeScreen* A = fApp.arrangement();
  if (pending) *pending = !p.hear.empty();
  if (!p.hear.empty() && A && !A->playing()) fListener.want(p.hear, true);  // known the next time it is asked
  std::vector<Shown> out;
  for (size_t i = 0; i < p.order.size() && out.size() < n; ++i) {
    const Choice& c = p.choices[(size_t)p.order[i].first];
    out.push_back({c.key, c.name, c.from, p.order[i].second, (int)i == p.pos});
  }
  return out;
}

// ---------------------------------------------------------------- the swap
void Swapper::step(const std::vector<Target>& ts, int dir) { go(ts, dir, "", false); }
void Swapper::first(const std::vector<Target>& ts) { go(ts, 0, "first", false); }
void Swapper::choose(const Target& t, const std::string& key) { go({t}, 0, key, false); }

void Swapper::keep(const std::vector<Target>& ts) {
  int n = 0;
  std::string name;
  for (auto& t : ts) {
    Plan p = plan(t);
    if (p.id.empty() || p.curKey.empty()) continue;
    Session s;
    s.k = p.curKey;
    s.n = p.curName;
    s.p = p.curPreset;
    s.kind = p.curKind;
    s.v = p.cur;
    s.fp = p.curPrint;
    fRefs[p.id] = std::move(s);
    name = p.curName;
    ++n;
  }
  if (!n) return;
  save();
  if (say) say(n == 1 ? name + " is the first sound now: the similar sounds are counted from it" : std::to_string(n) + " sounds are first sounds now", 1);
}

void Swapper::go(std::vector<Target> ts, int dir, const std::string& key, bool waited) {
  ui::ArrangeScreen* A = fApp.arrangement();
  dev::DevicesDock* dock = fApp.devicesDock();
  if (!A || !A->song() || !dock || ts.empty()) { if (say) say("Open a song first", 2); return; }
  std::vector<Move> ms;
  std::vector<Sound> hear;
  std::string why;
  for (auto& t : ts) {
    Plan p = plan(t);
    hear.insert(hear.end(), p.hear.begin(), p.hear.end());
    if (!p.ok && p.hear.empty()) { why = p.why; continue; }
    Move m;
    m.p = std::move(p);
    ms.push_back(std::move(m));
  }
  if (!hear.empty() && !waited) {
    // the app has not heard some of these sounds yet: once, on the side, then the swap goes on by itself
    if (A->playing() || A->recording()) {
      fListener.want(hear, false);
      if (say) say("Stop the song for a moment: Fortuan listens to these sounds once, and never while the song plays", 2);
      return;
    }
    fListener.want(hear, true);
    std::vector<std::string> keys;
    for (auto& h : hear) keys.push_back(h.key);
    std::weak_ptr<int> alive = fAlive;
    const std::string track = dock->trackId();
    const size_t n = fListener.waiting();
    fListener.when(keys, [this, alive, ts, dir, key, track] {
      if (alive.expired()) return;
      dev::DevicesDock* d = fApp.devicesDock();
      if (!d || (ts[0].kind != Target::Clip && d->trackId() != track)) return;  // another track shows by now
      go(ts, dir, key, true);
    });
    if (fListener.waiting() && say) say("Listening to " + std::to_string(std::max<size_t>(n, 1)) + (n == 1 ? " sound" : " sounds") + " once, then the swap follows", 0);
    return;
  }
  int stayFirst = 0, stayEnd = 0;
  for (auto& m : ms) {
    Plan& p = m.p;
    if (!p.ok) { if (why.empty()) why = p.why.empty() ? "There are no similar sounds for " + p.curName : p.why; continue; }
    if (key == "first") { m.to = p.curKey != p.s.k ? -1 : -2; if (m.to == -2) ++stayFirst; continue; }
    if (!key.empty()) {
      for (size_t i = 0; i < p.order.size(); ++i) if (p.choices[(size_t)p.order[i].first].key == key) m.to = (int)i;
      continue;
    }
    const int next = p.pos + dir;
    if (next < -1) ++stayFirst;
    else if (next >= (int)p.order.size()) ++stayEnd;
    else m.to = next;
  }
  const bool any = commit(ms, key == "first" ? "Back to the first sound" : ts.size() > 1 ? "Similar sounds" : "Similar sound");
  if (!say) return;
  int moved = 0;
  const Move* one = nullptr;
  for (auto& m : ms) if (m.to > -2) { ++moved; one = &m; }
  if (!any || !moved) {
    if (!why.empty() && ms.size() <= 1) say(why, 2);
    else if (stayFirst) say(ts.size() > 1 ? "These are the first sounds already" : "This is the first sound", 0);
    else if (stayEnd) say("That was the last similar sound in the list. Previous goes back", 0);
    else if (!why.empty()) say(why, 2);
    return;
  }
  if (moved == 1 && ts.size() == 1) {
    const Plan& p = one->p;
    if (one->to == -1) { say("Back to the first sound: " + p.s.n, 1); return; }
    const Choice& c = p.choices[(size_t)p.order[(size_t)one->to].first];
    say(c.name + (c.from.empty() ? "" : " (" + c.from + ")") + ", " + pct(p.order[(size_t)one->to].second) + " like " + p.s.n, 1);
    return;
  }
  const bool isPads = ts[0].kind == Target::Pad;
  const std::string what = isPads ? (moved == 1 ? " pad" : " pads") : (moved == 1 ? " clip" : " clips");
  int lockedN = 0;
  if (isPads) for (int i = 0; i < 16; ++i) lockedN += locked(i);
  say(std::to_string(moved) + what + (key == "first" ? " back at the first sound" : dir < 0 ? " one step back towards the first sound" : " swapped for similar sounds") +
          (lockedN ? ", " + std::to_string(lockedN) + " locked" : ""), 1);
}

bool Swapper::commit(std::vector<Move>& ms, const char* label) {
  ui::ArrangeScreen* A = fApp.arrangement();
  song::Song* S = A->song();
  dev::DevicesDock* dock = fApp.devicesDock();
  bool any = false;
  auto visited = [&](Move& m) {
    Session s = m.p.s;
    if (m.to >= 0) {
      const std::string& k = m.p.choices[(size_t)m.p.order[(size_t)m.to].first].key;
      if (!s.has(k)) s.seen.push_back(k);
      if (s.seen.size() > kSeenMost) s.seen.erase(s.seen.begin());
    }
    fRefs[m.p.id] = std::move(s);
    ++swaps;
    any = true;
  };
  // ---- the shown track's instrument: its pads, its preset or its sample
  Value inst;
  std::vector<Value> padsNow;
  bool padsChanged = false;
  std::string hearTrack, hearBuf;
  int hearPitch = -1, instMoves = 0;
  for (auto& m : ms) {
    if (m.to == -2 || m.p.t.kind == Target::Clip) continue;
    Plan& p = m.p;
    if (dock->trackId() != p.track) { m.to = -2; continue; }
    if (!inst.isObj()) inst = dock->instNow();
    const Choice* c = m.to >= 0 ? &p.choices[(size_t)p.order[(size_t)m.to].first] : nullptr;
    if (p.t.kind == Target::Pad) {
      if (padsNow.empty()) { const Value L = kitPads(inst); for (int i = 0; i < 16; ++i) padsNow.push_back(L.at((size_t)i)); }
      Value& pad = padsNow[(size_t)p.t.pad];
      if (!c) pad = padWith(pad, padSoundOf(p.s.v), p.s.n);
      else if (!c->path.empty()) {
        double secs = 0;
        const std::string buf = import(c->path, c->name, 30, &secs);
        if (buf.empty()) { m.to = -2; continue; }
        fm::ObjBuilder b;
        b.set(fm::key("type"), Value::str("smp"));
        b.set(fm::key("tune"), Value::num(0));
        b.set(fm::key("dec"), Value::num(1));
        b.set(fm::key("tone"), Value::num(.5));
        b.set(fm::key("buf"), Value::str(buf));
        b.set(fm::key("s"), Value::num(0));
        b.set(fm::key("e"), Value::num(std::round(secs * 1e4) / 1e4));
        pad = padWith(pad, b.build(), c->name);
      } else pad = padWith(pad, c->v, c->name);
      padsChanged = true;
      hearPitch = 36 + p.t.pad;
      ++instMoves;
      visited(m);
    } else if (p.t.kind == Target::Preset) {
      const dev::DeviceDef* def = dev::Catalog::get().inst(dev::deviceType(inst));
      const Value v = c ? (def ? dock->freshDevice(*def, c->preset) : Value()) : p.s.v;
      if (!v.isObj()) { m.to = -2; continue; }
      visited(m);
      save();
      dock->putInst(v, c ? c->preset : p.s.p);
      hearTrack = p.track;
      hearPitch = soundOfInst(v).pitch;
      inst = Value();
    } else {
      std::string buf = c ? std::string() : text(p.s.v);
      if (c) {
        buf = import(c->path, c->name, 600, nullptr);
        if (buf.empty()) { m.to = -2; continue; }
      }
      visited(m);
      save();
      dev::DevicePanel* panel = dock->instPanel();
      const Value Z = inst.get("npz");
      Value next;
      if (Z.isArr() && Z.size() == 1) {  // its one zone gets the new sound, where 421Thalamus reads zone files (rest::ensureZoneFiles)
        next = with(inst, "npz", fm::makeArr({with(with(Z.at(0), "f", Value::str(buf)), "name", Value::str(c ? c->name : p.s.n))}));
        std::string file = buf;
        for (char& ch : file) if (!(std::isalnum((unsigned char)ch) || ch == '_' || ch == '.' || ch == '-')) ch = '_';
        const std::string src = S->wavPath(buf);
        const std::filesystem::path dst = std::filesystem::path(S->audioDir()).parent_path() / (file + ".wav");
        std::error_code ec;
        if (!S->audioDir().empty() && !src.empty() && !std::filesystem::exists(dst, ec))
          std::filesystem::copy_file(std::filesystem::path(std::u8string(src.begin(), src.end())), dst, ec);
      } else next = with(inst, "buf", Value::str(buf));
      dock->putInst(next, panel ? panel->state().preset : std::string());
      hearTrack = p.track;
      hearPitch = 60;
      inst = Value();
    }
  }
  if (padsChanged) {
    save();
    hearTrack = dock->trackId();
    inst = with(inst, "pads", fm::makeArr(std::move(padsNow)));
    if (instMoves == 1) inst = with(inst, "psel", Value::num(hearPitch - 36));  // the dials show the pad that changed
    else hearPitch = -1;  // a whole kit: play it yourself
    dock->putInst(inst, "");
    if (dev::DevicePanel* panel = instMoves == 1 ? dock->instPanel() : nullptr) panel->showPad(hearPitch - 36);
  }
  // ---- audio clips
  const size_t steps = S->history().undoSteps().size();
  int clipMoves = 0;
  for (auto& m : ms) {
    if (m.to == -2 || m.p.t.kind != Target::Clip) continue;
    Plan& p = m.p;
    const Choice* c = m.to >= 0 ? &p.choices[(size_t)p.order[(size_t)m.to].first] : nullptr;
    std::string buf;
    double secs = 0;
    if (c) {
      buf = import(c->path, c->name, 3600, &secs);
      if (buf.empty()) { m.to = -2; continue; }
    }
    const bool done = S->editClip(p.t.clip, label, [&](Value& v) {
      const double start = num(v.get("start"));
      if (!c) {  // the first sound with everything it had, where the clip stands now
        v = with(p.s.v, "start", Value::num(start));
        return true;
      }
      // the new recording from its beginning, never longer than the first sound's clip; its warp markers, warp group and
      // clip devices were made for the old recording
      for (const char* k : {"warp", "wg", "cd"}) v = fm::objWithout(v, fm::key(k));
      v = with(v, "buf", Value::str(buf));
      v = with(v, "dur", Value::num(secs));
      v = with(v, "off", Value::num(0));
      v = with(v, "name", Value::str(c->name));
      v = with(v, "len", Value::num(std::max(0.0625, std::min(num(p.s.v.get("len"), 4), S->beatsFor(start, secs)))));
      return true;
    });
    if (!done) { m.to = -2; continue; }
    hearBuf = c ? buf : text(p.s.v.get("buf"));
    ++clipMoves;
    visited(m);
  }
  if (clipMoves) {
    if (clipMoves > 1) { S->squashSince(steps, label); hearBuf.clear(); }
    save();
    A->edited(true);
  }
  if (any) save();
  if (!A->playing() && !A->recording()) {
    if (hearPitch >= 0 && !hearTrack.empty() && hear) hear(hearTrack, hearPitch);
    if (!hearBuf.empty() && hearAudio) hearAudio(hearBuf);
  }
  return any;
}

}  // namespace fn::sim
