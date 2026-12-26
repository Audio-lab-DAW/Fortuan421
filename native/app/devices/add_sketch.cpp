// The drawings of the "+ Add effect" strip and the lot that gives a track one: see add_sketch.h for the rules.
#include "devices/add_sketch.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <map>
#include <sstream>

#include "devices/catalog.h"
#include "devices/song_link.h"
#include "include/utils/SkParsePath.h"

namespace fn::dev {
namespace {
using Sounds = std::array<float, 26>;  // how much of each kind of sound, by its letter

int slot(char c) { return std::tolower((unsigned char)c) - 'a'; }
void add(Sounds& s, std::string_view tags, float k) {
  for (char c : tags) s[(size_t)slot(c)] += k * (std::isupper((unsigned char)c) ? 3.f : 1.f);
}

// what a kind of sound is called, for the search
const char* soundWords(char c) {
  switch (std::tolower((unsigned char)c)) {
    case 'd': return "drums percussion beat";
    case 'b': return "bass sub low";
    case 'l': return "lead synth";
    case 'p': return "pad strings long";
    case 'k': return "keys piano organ";
    case 'q': return "pluck guitar strings";
    case 'm': return "mallet bells metal wood";
    case 'v': return "voice wind brass";
    case 'n': return "noise fx riser";
    case 'e': return "echo delay";
    case 'r': return "reverb space";
    case 'x': return "distortion drive";
    case 'w': return "modulation chorus moving";
    case 'c': return "compressor dynamics";
    case 't': return "eq filter tone";
    case 's': return "meter stereo utility";
    case 'a': return "notes pattern arpeggio midi";
  }
  return "";
}

// what every device is about
std::string_view deviceSounds(const std::string& type, bool inst) {
  static const std::map<std::string, const char*, std::less<>> in = {
      {"saw", "Lx"}, {"square", "Lak"}, {"sub", "Br"}, {"bass", "Ba"}, {"reese", "Bw"}, {"pad", "Pr"}, {"strings", "Pqv"}, {"pluck", "Qm"},
      {"keys", "Kmp"}, {"drums", "D"}, {"acid", "Bxl"}, {"sfx", "Nr"}, {"plant", "Plr"}, {"perc", "Dm"}, {"sampler", "Ndk"}, {"grid", "Lsw"},
      {"kick", "Db"}, {"wtab", "Lwp"}, {"zsnare", "Dn"}, {"zclap", "Dv"}, {"zhat", "Dnm"}, {"ztom", "Dm"}, {"growl", "Bvx"}, {"emit", "Nwr"},
      {"vgrain", "Nwp"}, {"vfm", "Lmw"}, {"fm6", "Kml"}, {"orb", "Law"}, {"sbass", "Br"}, {"bball", "Mad"}, {"psyb", "Bax"}, {"crk", "Bda"},
      {"vxsyn", "Vl"}, {"vxkit", "Dv"}, {"venom", "Lxb"}, {"rmat", "Mq"}, {"fila", "Qv"}, {"mlth", "Mbd"}, {"latt", "Mdq"}, {"topo", "Pwl"},
      {"pno", "Kqm"}, {"acen", "Bnl"}, {"quasar", "Dnb"}, {"cortex", "Vq"}, {"carou", "Mak"}, {"starl", "Pwl"}, {"bfly", "Lwn"}, {"thrt", "Vl"},
      {"canvs", "Pnl"}, {"vst3", "Lkpq"}};
  static const std::map<std::string, const char*, std::less<>> fx = {
      {"eq", "Ts"}, {"filter", "Tw"}, {"afilt", "Twa"}, {"filter2", "Tx"}, {"comb", "Tm"}, {"reson", "Tc"}, {"prism", "Tr"}, {"comp", "Cs"},
      {"ott", "Cx"}, {"side", "Cd"}, {"limit", "Cs"}, {"glue", "Cs"}, {"duck", "Cw"}, {"gate", "Cd"}, {"mband", "Ct"}, {"deess", "Cv"},
      {"trans", "Dc"}, {"dbus", "Dx"}, {"ftvs", "Cw"}, {"drive", "X"}, {"clip", "Xc"}, {"sat", "X"}, {"crush", "Xn"}, {"bsig", "Xn"},
      {"obsid", "Xm"}, {"delay", "E"}, {"tdelay", "Ew"}, {"vdelay", "En"}, {"bdelay", "Ea"}, {"etape", "Ew"}, {"colib", "Eq"}, {"serp", "Ex"},
      {"pcard", "Ea"}, {"abac", "Et"}, {"tstop", "Ne"}, {"sdly", "Se"}, {"ndelay", "Ea"}, {"ncan", "Eav"}, {"nrep", "Ae"}, {"reverb", "R"},
      {"hall", "R"}, {"conv", "Rm"}, {"kstone", "Rk"}, {"bhole", "Rn"}, {"blur", "Rn"}, {"clouds", "Rn"}, {"tide", "Wr"}, {"ntide", "Aw"},
      {"chorus", "W"}, {"phaser", "W"}, {"shaper", "Wc"}, {"ftms", "Wt"}, {"ftsf", "Nd"}, {"fshift", "Wx"}, {"tala", "Wm"}, {"chim", "Wv"},
      {"dune", "Wn"}, {"pshift", "Vw"}, {"pcorr", "V"}, {"voice", "V"}, {"vocoder", "Vl"}, {"thrt", "V"}, {"sing", "V"}, {"snps", "Vl"},
      {"cortex", "V"}, {"ceiba", "Mr"}, {"rmat", "Mq"}, {"fila", "Qv"}, {"latt", "Md"}, {"crk", "Dn"}, {"chord", "Ka"}, {"nharm", "Ak"},
      {"nstrum", "Qa"}, {"nlatch", "Ak"}, {"nbend", "Wa"}, {"nlfo", "Wa"}, {"nans", "Av"}};
  const auto& m = inst ? in : fx;
  if (auto it = m.find(type); it != m.end()) return it->second;
  const DeviceDef* d = Catalog::get().find(type, inst);
  switch (d ? d->family : inst ? Family::Synth : Family::Modulation) {
    case Family::Dynamics: return "C";
    case Family::Eq: return "T";
    case Family::Delay: return "E";
    case Family::Space: return "R";
    case Family::Drive: return "X";
    case Family::Analysis:
    case Family::Stereo: return "S";
    case Family::Midi: return "A";
    case Family::Pitch: return "V";
    case Family::Physical: return "Mq";
    case Family::Bass: return "B";
    case Family::Drums: return "D";
    case Family::Sampler: return "N";
    case Family::Synth: return "Lp";
    default: return "Wst";
  }
}

std::string low(std::string_view s) {
  std::string o(s);
  for (char& c : o) c = (char)std::tolower((unsigned char)c);
  return o;
}

// "Vocals 2", "Big Kick": a name says what a track is, also one without a device
void addName(Sounds& s, std::string_view name, float k) {
  static const std::pair<const char*, const char*> words[] = {
      {"drum", "D"}, {"kick", "Db"}, {"snare", "D"}, {"hat", "Dn"}, {"clap", "D"}, {"perc", "Dm"}, {"beat", "D"}, {"tom", "D"}, {"bass", "B"}, {"sub", "B"},
      {"808", "B"}, {"lead", "L"}, {"synth", "L"}, {"arp", "Al"}, {"pad", "P"}, {"string", "P"}, {"violin", "P"}, {"piano", "K"}, {"keys", "K"}, {"organ", "K"},
      {"rhodes", "K"}, {"chord", "Kp"}, {"guitar", "Q"}, {"pluck", "Q"}, {"harp", "Q"}, {"vox", "V"}, {"vocal", "V"}, {"voice", "V"}, {"choir", "Vp"}, {"sing", "V"},
      {"flute", "V"}, {"brass", "V"}, {"sax", "V"}, {"bell", "M"}, {"fx", "N"}, {"riser", "N"}, {"noise", "N"}, {"atmo", "Pr"}, {"ambi", "Pr"}};
  const std::string n = low(name);
  for (size_t i = 0; i < n.size();) {  // a word begins with it: "Bassline", not "Customs"
    if (!std::isalnum((unsigned char)n[i])) { ++i; continue; }
    for (auto& [w, t] : words) if (n.compare(i, std::string_view(w).size(), w) == 0) { add(s, t, k); break; }
    while (i < n.size() && std::isalnum((unsigned char)n[i])) ++i;
  }
}

bool isOwn(const fm::Value& sk) { const fm::Value o = sk.get("own"); return o.isBool() && o.boolean(); }

std::string instrumentOf(const fm::Value& t) {
  const fm::Value I = t.get("inst");
  return t.get("kind").str() == "inst" && I.isObj() ? std::string(I.get("preset").str()) : "";
}

// what the track is about: its instrument, else its first effect; its name; a little of the effects that follow
Sounds soundsOf(const fm::Value& t) {
  Sounds s{};
  const std::string inst = instrumentOf(t);
  if (!inst.empty()) add(s, deviceSounds(inst, true), 1);
  if (inst == "vst3") addName(s, t.get("inst").get("name").str(), 1);
  const fm::Value F = t.get("fx");
  for (size_t i = 0; i < F.size() && i < 4; ++i) add(s, deviceSounds(std::string(F.at(i).get("type").str()), false), !inst.empty() ? 0.2f : i ? 0.35f : 1.f);
  addName(s, t.get("name").str(), 1);
  return s;
}

float match(const Sketch& k, const Sounds& s) {
  float m = 0;
  for (const char* c = k.tags; *c; ++c) m += s[(size_t)slot(*c)] * (std::isupper((unsigned char)*c) ? 3.f : 1.f);
  return m;
}

uint32_t lot(std::string_view a, std::string_view b) {  // the same track gets the same lot: nothing changes when a song is opened twice
  uint32_t h = 2166136261u;
  for (std::string_view p : {a, std::string_view("/"), b}) for (unsigned char c : p) h = (h ^ c) * 16777619u;
  h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15; h *= 0x846ca68bu; h ^= h >> 16;
  return h;
}

SkPath parsed(const char* d) { return SkParsePath::FromSVGString(d).value_or(SkPath()); }
}  // namespace

const std::vector<Sketch>& allSketches() {
  static const std::vector<Sketch> all = {
#include "devices/add_sketch.inc"
  };
  return all;
}

SkPath Sketch::stroked() const { return parsed(line); }
SkPath Sketch::filled() const { return parsed(fill); }

void drawSketch(SkCanvas* c, const SkPath& line, const SkPath& fill, SkColor ink, float alpha) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(SkColorSetA(ink, (U8CPU)std::lround(255 * alpha * 1.15f)));
  if (!fill.isEmpty()) c->drawPath(fill, p);
  p.setColor(SkColorSetA(ink, (U8CPU)std::lround(255 * alpha)));
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setStrokeCap(SkPaint::kRound_Cap);
  c->drawPath(line, p);
}

const Sketch* findSketch(std::string_view id) {
  for (auto& s : allSketches()) if (id == s.id) return &s;
  return nullptr;
}

const std::vector<std::pair<char, const char*>>& sketchGroups() {
  static const std::vector<std::pair<char, const char*>> g = {{'I', "Instruments"}, {'O', "Old times"}, {'N', "Nature"}, {'C', "Space"}, {'S', "Studio"}, {'F', "Shapes"}};
  return g;
}

bool sketchHas(const Sketch& s, const std::string& words) {
  std::string all = low(std::string(s.name) + " " + s.about);
  for (auto& [c, n] : sketchGroups()) if (c == s.group) all += " " + low(n);
  for (const char* t = s.tags; *t; ++t) all += std::string(" ") + soundWords(*t);
  std::istringstream in(low(words));
  for (std::string w; in >> w;) if (all.find(w) == std::string::npos) return false;
  return true;
}

const Sketch* trackSketch(const fm::Value& track) {
  const fm::Value k = track.get("sk");
  return k.isObj() ? findSketch(k.get("d").str()) : nullptr;
}

fm::Value withSketch(const fm::Value& track, const std::string& id) {
  if (id.empty()) return fm::objWithout(track, fm::key("sk"));
  fm::Value k = fm::objWith(fm::emptyObj(), fm::key("d"), fm::Value::str(id));
  k = fm::objWith(k, fm::key("f"), fm::Value::str(instrumentOf(track)));
  return fm::objWith(track, fm::key("sk"), fm::objWith(k, fm::key("own"), fm::Value::boolean(true)));
}

float sketchFit(const Sketch& s, const fm::Value& track) { return match(s, soundsOf(track)); }

void dressTracks(const fm::Value& tracks, const std::function<void(size_t, fm::Value)>& set, const std::function<bool(size_t)>& again) {
  std::vector<size_t> bare;
  for (size_t i = 0; i < tracks.size(); ++i) {
    const fm::Value t = tracks.at(i), k = t.get("sk");
    const Sketch* s = trackSketch(t);
    if (t.get("id").str() == kMasterId) continue;  // it has one of its own (masterSketch)
    if (s && !hiddenSketches.count(s->id) && !(again && again(i))) {
      if (isOwn(k)) continue;
      const std::string inst = instrumentOf(t);
      if (inst.empty() || inst == k.get("f").str()) continue;
    }
    const Sounds what = soundsOf(t);  // an empty track without a telling name: it waits
    if (std::any_of(what.begin(), what.end(), [](float v) { return v > 0; })) bare.push_back(i);
  }
  if (bare.empty()) return;
  // the whole song: which sounds it is made of, which drawings are taken, which group it has most of
  Sounds song{};
  std::map<std::string, int> used;
  std::map<char, int> worlds;
  for (size_t i = 0; i < tracks.size(); ++i) {
    if (tracks.at(i).get("id").str() == kMasterId) continue;
    const Sounds s = soundsOf(tracks.at(i));
    for (size_t c = 0; c < song.size(); ++c) song[c] += s[c];
    if (std::find(bare.begin(), bare.end(), i) != bare.end()) continue;
    if (const Sketch* k = trackSketch(tracks.at(i))) ++used[k->id], ++worlds[k->group];
  }
  float sum = 0;
  for (float v : song) sum += v;
  if (sum <= 0) return;
  for (float& v : song) v /= sum;
  for (size_t i : bare) {
    const fm::Value t = tracks.at(i);
    const Sounds s = soundsOf(t);
    char world = 0;
    for (auto& [g, n] : worlds) if (n > 1 && (!world || n > worlds[world])) world = g;
    std::vector<std::pair<const Sketch*, float>> fit;
    float best = 0;
    int least = 1 << 20;
    for (auto& k : allSketches())
      if (const float m = hiddenSketches.count(k.id) ? 0 : match(k, s); m > 0) fit.push_back({&k, m}), best = std::max(best, m);
    std::erase_if(fit, [&](auto& f) { return f.second < best * 0.2f; });
    for (auto& f : fit) least = std::min(least, used[f.first->id]);
    std::erase_if(fit, [&](auto& f) { return used[f.first->id] > least; });
    if (fit.empty()) continue;
    float all = 0;
    for (auto& [k, w] : fit) all += w *= (1 + 0.6f * match(*k, song)) * (k->group == world ? 1.5f : 1.f);
    const std::string inst = instrumentOf(t);
    float at = (float)(lot(t.get("id").str(), inst) / 4294967296.0) * all;
    const Sketch* got = fit.back().first;
    for (auto& [k, w] : fit) if ((at -= w) < 0) { got = k; break; }
    ++used[got->id];
    ++worlds[got->group];
    set(i, fm::objWith(fm::objWith(fm::emptyObj(), fm::key("d"), fm::Value::str(got->id)), fm::key("f"), fm::Value::str(inst)));
  }
}

fm::Value dressSong(const fm::Value& song) {
  fm::Value T = song.get("tracks");
  if (!T.isArr()) return song;
  bool any = false;
  const fm::Value was = T;
  dressTracks(was, [&](size_t i, fm::Value sk) { T = fm::arrWith(T, i, fm::objWith(T.at(i), fm::key("sk"), std::move(sk))); any = true; });
  return any ? fm::objWith(song, fm::key("tracks"), T) : song;
}

void dressSong(fm::Tx& tx, const fm::Value& before) {
  const fm::Value T = tx.root().get("tracks"), was = before.get("tracks");
  if (!T.isArr() || T.sameNode(was)) return;
  // a copy of a track that is still there gets a variation, not the same drawing twice
  std::function<bool(size_t)> copy;
  if (T.size() > was.size()) {
    std::set<std::string> old, drawn;
    for (size_t i = 0; i < was.size(); ++i) old.insert(std::string(was.at(i).get("id").str()));
    auto isNew = [T, old](size_t i) { return !old.count(std::string(T.at(i).get("id").str())); };
    for (size_t i = 0; i < T.size(); ++i) if (const Sketch* s = trackSketch(T.at(i)); s && !isNew(i)) drawn.insert(s->id);
    copy = [T, drawn, isNew](size_t i) { return isNew(i) && !isOwn(T.at(i).get("sk")) && drawn.count(trackSketch(T.at(i))->id); };
  }
  dressTracks(T, [&](size_t i, fm::Value sk) { tx.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)i), fm::Seg::key(fm::key("sk"))}, std::move(sk)); }, copy);
}

const Sketch* sketchOf(const fm::Value& tracks, size_t i) {
  if (i >= tracks.size()) return nullptr;
  const Sketch* s = trackSketch(tracks.at(i));
  if (s && !hiddenSketches.count(s->id)) return s;
  s = nullptr;
  if (tracks.at(i).get("id").str() == kMasterId) {  // always the same one, whatever stands on it
    for (const char* id : {"scales", "dials"}) if (!s && !hiddenSketches.count(id)) s = findSketch(id);
    for (auto& k : allSketches()) if (!s && !hiddenSketches.count(k.id) && std::string_view(k.tags).find('S') != std::string_view::npos) s = &k;
    return s;
  }
  dressTracks(tracks, [&](size_t t, fm::Value sk) { if (t == i) s = findSketch(sk.get("d").str()); });
  return s;
}
}  // namespace fn::dev
