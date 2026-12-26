#include "devices/vol_shape.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "scene.h"

namespace fn::dev::vshape {

namespace {
std::string text(const DeviceState& s, const char* k, const char* none = "") {
  const auto it = s.s.find(k);
  return it == s.s.end() ? none : it->second;
}
double number(const DeviceState& s, const char* k, double none) {
  const auto it = s.v.find(k);
  return it == s.v.end() || !std::isfinite(it->second) || it->second == 0 ? none : it->second;
}
// as it is, a zero too (`number` takes a zero for "not set")
double value(const DeviceState& s, const char* k, double none) {
  const auto it = s.v.find(k);
  return it == s.v.end() || !std::isfinite(it->second) ? none : it->second;
}
bool ticked(const DeviceState& s, const char* k) { const std::string v = text(s, k, "0"); return !(v.empty() || v == "0" || v == "false" || v == "off"); }
}  // namespace

Start start(const DeviceState& s) {
  const std::string t = text(s, "trig");
  return t == "note" ? Start::Notes : t == "audio" ? Start::Hits : Start::Bars;
}

int bands(const DeviceState& s) { return std::clamp(std::atoi(text(s, "bnd", "1").c_str()), 1, 3); }

std::array<double, 2> splits(const DeviceState& s) { return {number(s, "x1", 150), number(s, "x2", 2500)}; }

std::array<bool, 3> follow(const DeviceState& s) {
  const int n = bands(s);
  if (n == 1) return {true, true, true};
  const std::string b = text(s, "bs", "100");
  auto on = [&](size_t i) { return i < b.size() && b[i] == '1'; };
  if (n == 2) return {on(0), false, on(1) || on(2)};
  return {on(0), on(1), on(2)};
}

void setFollow(DeviceState& s, std::array<bool, 3> on) {
  const bool two = bands(s) == 2;
  if (two) on[1] = false;
  if (!on[0] && !on[1] && !on[2]) on = {true, !two, true};
  if (two && on[0] && on[2]) on[1] = true;  // both of two is "All"
  s.s["bs"] = {on[0] ? '1' : '0', on[1] ? '1' : '0', on[2] ? '1' : '0'};
}

double cycle(const DeviceState& s) {
  static const struct { const char* k; double b; } kLen[] = {{"1/16", .25}, {"1/8", .5}, {"1/4", 1}, {"1/2", 2}, {"1", 4}, {"2", 8}, {"4", 16}};
  const std::string c = text(s, "cyc", "1/4");
  for (auto& q : kLen) if (c == q.k) return q.b;
  return 1;
}

bool idle(const std::string& type, const DeviceState& s, const std::string& key) {
  if (type == "ftvs") {
    if (key == "nf") return start(s) != Start::Notes;
    if (key == "thr") return start(s) != Start::Hits;
    if (key == "bs" || key == "x1") return bands(s) < 2;
    if (key == "x2") return bands(s) < 3;
    return false;
  }
  if (type == "venom" || type == "wtab") {  // unison in steps of the key, tools without a tool, a rate that waits for its switch
    const bool v = type == "venom", steps = v ? value(s, "aks", 0) >= .5 || value(s, "bks", 0) >= .5 : value(s, "ust", 0) >= .5 && value(s, "uni", 1) >= 1.5;
    if (!steps && (key == "src" || key == "root" || key == "scale" || key == "srcT")) return true;
    auto pick = [&](const std::string& k) { return std::atoi(text(s, k.c_str(), "0").c_str()); };
    if (!v) {
      if (key == "spos" || key == "scut" || key == "ust") return value(s, "uni", 1) < 1.5;
      if (key == "usd") return !steps;
    } else {
      if (key == "aks" || key == "bks") return value(s, key == "aks" ? "aun" : "bun", 1) < 1.5;
      if (key == "akd" || key == "bkd") return value(s, key == "akd" ? "aks" : "bks", 0) < .5 || value(s, key == "akd" ? "aun" : "bun", 1) < 1.5;
      if (key == "elp") return !pick("e1m") && !pick("e2m") && !pick("e3m") && !pick("e4m");
      if (key == "fcl") { const int f = pick("ft"); return f != 5 && f != 6 && f != 9 && f != 10; }
      if (key.size() > 2 && key[0] == 'l' && (key[1] == '1' || key[1] == '2')) {
        const std::string n = key.substr(0, 2), k = key.substr(2);
        if (k == "ta" || k == "ua") return pick(n + k[0]) == 0;
        if (k == "d") return pick(n + "s") < 8;
        if (k == "q") return !ticked(s, (n + "h").c_str());
        if (k == "r" || k == "i" || k == "y") { if (ticked(s, (n + "h").c_str())) return true; }
      }
    }
  }
  if (fm::scene::songNotesFx(type)) {  // where its notes come from: only what belongs to it counts
    const std::string src = text(s, "src", "song");
    if (key == "root" || key == "scale") return src != "scale";
    if (key == "srcT") return src != "track";
  }
  if (type == "filter2") {  // the models of 25 Dec 2026 (engine/core/filter_models.h) have a Shape and a Vowel of their own, or none
    const std::string m = text(s, "model", "ladder");
    if (key == "mode" || key == "vowel") return m == "dial" || m == "crunch" || m == "switched" || m == "ring";
    if (key == "drive" || key == "os") return m == "ring";  // nothing in it bends the sound
  }
  if (type == "nans") {
    if (key == "srcM") return text(s, "from", "own") != "track";
    if (key == "when") return text(s, "from", "own") == "track";
  }
  if (type == "nffl" && (key == "src" || key == "root" || key == "scale" || key == "srcT") && text(s, "kit", "drums") != "notes") return true;
  if (type == "colny" && key == "ret") return text(s, "life", "slow") == "off";
  if (type == "ncan") {
    if (key == "srcM") return text(s, "from", "own") != "track";
    if (const char n = key.empty() ? 0 : key.back(); n >= '2' && n <= '4' && key.rfind("on", 0) != 0) return !ticked(s, (std::string("on") + n).c_str());
  }
  // a note value sets the time, the dial waits until it is Milliseconds (or Free) again
  if (key == "time" && (type == "delay" || type == "tdelay")) { const std::string v = text(s, "sync", "free"); return !v.empty() && v != "free"; }
  if (key == "time" && (type == "bdelay" || type == "vdelay")) return text(s, "sync", "1/4") != "free";
  if (key == "predelay" && type == "reverb") { const std::string v = text(s, "psync", "free"); return !v.empty() && v != "free"; }
  if (type == "util") return (key == "bmf" || key == "width") && ticked(s, "mono");          // nothing is left at the sides
  if (type == "pcorr" && (key == "key" || key == "scaleN"))  // the notes picked by hand take their place; every note is in every key
    return (ticked(s, "cus") && s.nest.count("mask")) || (key == "key" && text(s, "scaleN", "chrom") == "chrom");
  if (type == "ntide") {
    if (key == "speed" || key == "calm") return value(s, "stones", 0) <= 0;
    if (key == "srcT") return text(s, "src", "key") != "track";
    if (key == "psync" || key == "pwaves") return value(s, "range", 12) <= 0;
    if (key == "fan") return value(s, "range", 12) <= 0;
    return false;
  }
  if (type == "tide") {
    const std::string m = text(s, "mode", "filter");
    const bool boat = m == "boat", stones = value(s, "stones", 0) > 0;
    if (key == "rate") return text(s, "sync", "1 bar") != "free";
    if (key == "speed" || key == "calm") return !stones;
    if (key == "bands" || key == "src" || key == "ring" || key == "hi" || key == "land") return boat;
    if (key == "srcT") return boat || text(s, "src", "even") != "track";
    if (key == "st") return m != "filter";
    if (key == "boat" || key == "drift") return !boat;
    return false;
  }
  if (type == "duck" && key == "bq") return !ticked(s, "bd") || text(s, "fo", "all") == "spec";
  if (type == "tala") {  // Talavera: the song's notes count with In key, its own list of sounds with My sounds
    if (key == "own") return text(s, "tiles", "bells") != "own";
    if (key == "size") { const std::string v = text(s, "sync", "off"); return !v.empty() && v != "off"; }
    const std::string src = text(s, "src", "song");
    if (key == "src") return text(s, "tune", "follow") != "key";
    if (key == "root" || key == "scale") return text(s, "tune", "follow") != "key" || src != "scale";
    if (key == "srcT") return text(s, "tune", "follow") != "key" || src != "track";
    return false;
  }
  if (type == "chim") {  // Chimera: another track brings its own notes
    const bool own = text(s, "tiles", "speak") == "track";
    const std::string src = text(s, "src", "song");
    if (key == "src") return own;
    if (key == "root" || key == "scale") return own || src != "scale";
    if (key == "srcT") return own || src != "track";
    return false;
  }
  if (type == "delay" && (key == "blo" || key == "bhi" || key == "blv")) return text(s, "part", "all") != "band";
  if (type == "tstop") {  // two of its settings belong to one effect each
    if (key == "stop") return text(s, "fx", "tape") != "tape";
    if (key == "slen") return text(s, "fx", "tape") != "stutter";
    if (key == "hit" || key == "curve") return text(s, "fx", "tape") != "rev";
  }
  if (type == "ftsf" && (key == "hit" || key == "curve")) {  // both belong to the Reverse steps
    const auto it = s.nest.find("steps");
    if (it != s.nest.end()) for (size_t i = 0; i < it->second.size(); ++i) if ((int)it->second.at(i).get("t").num() == 2) return false;
    return true;
  }
  if (type == "pcard" && (key == "hit" || key == "curve" || key == "mode")) {  // the first two belong to Reverse, the last to Octave up
    const auto it = s.nest.find("card");
    if (it != s.nest.end()) for (size_t i = 0; i < it->second.size(); ++i) if ((int)it->second.at(i).num() & (key == "mode" ? 32 : 8)) return false;
    return true;
  }
  if (type == "bnotes") {
    const std::string sync = text(s, "sync", "off"), mode = text(s, "bmode", "free");
    const bool tied = !sync.empty() && sync != "off", own = tied && (mode == "steady" || mode == "half" || mode == "third"), rain = ticked(s, "auto");
    if (key == "grav") return tied;
    if (key == "bmode") return !tied;
    if (key == "fric") return own;
    if (key == "ivl") return !rain;
    if (key == "r2" || key == "r3" || key == "r4") return !rain || !tied;
    if (key == "range" || key == "seed") return number(s, "rdir", 0) <= 0 && (key == "range" || number(s, "rlen", 0) <= 0);
    if (key == "prate") {
      for (int i = 0; i < 8; ++i) if (!text(s, ("pg" + std::to_string(i)).c_str(), "").empty()) return false;
      return true;
    }
  }
  if (type == "colib" && key.size() == 2 && key[0] == 'p' && key[1] >= '1' && key[1] <= '4') return key[1] - '0' > (int)std::lround(value(s, "birds", 2));  // a bird that is not there
  if (type == "abac" && (key == "slide" || key == "rep" || key == "width")) {  // nothing is late, or only the bass, which stays in the middle
    for (int k = key == "width" ? 2 : 0; k < 8; ++k) if (value(s, ("b" + std::to_string(k)).c_str(), 0) > 0) return false;
    return true;
  }
  if (type == "ceiba") {  // the key's own choices; the notes let go only where the notes change
    const std::string src = text(s, "src", "song");
    if (key == "root" || key == "scale") return src != "scale";
    if (key == "srcT") return src != "track";
    if (key == "letgo") return src != "chords" && src != "track";
  }
  if (type == "obsid") {
    const std::string src = text(s, "src", "song");
    if (key == "root" || key == "scale") return src != "scale";
    if (key == "srcT") return src != "track";
    if (key == "turn") return number(s, "freeze", 40) <= 0;
    if (key == "ringt" || key == "glass") return number(s, "ring", 35) <= 0;
    if (key == "flyt") return number(s, "fly", 0) <= 0;
  }
  if (type == "serp") {
    const std::string src = text(s, "src", "chords"), lap = text(s, "lap", "free");
    const bool sung = lap == "note", gated = ticked(s, "gate");
    if (key == "len") return lap != "free";
    if (key == "note") return !sung;
    if (key == "src") return !sung && !gated;
    if (key == "root" || key == "scale") return src != "scale" || !sung;
    if (key == "srcT") return src != "track" || (!sung && !gated);
  }
  if (type == "etape") {  // each way of working has its own settings
    const std::string m = text(s, "mode", "One");
    std::string sync = text(s, "sync", "note");
    if (!sync.empty()) sync[0] = (char)std::tolower((unsigned char)sync[0]);
    const bool two = m == "Two" || m == "Bounce", heads = m == "Heads", pat = heads || m == "Pattern", free = sync == "free";
    if (key == "hfb" || (key.size() == 3 && key[0] == 'h' && key[2] >= '1' && key[2] <= '8')) return !heads;
    if (key == "swing" || key == "pulse" || key == "patshape" || key == "patpan") if (heads) return true;
    if (key == "time") return pat || !free;
    if (key == "note") return pat || free;
    if (key == "sync" || key == "lean") return pat;
    if (key == "timeR") return !two || !free;
    if (key == "noteR") return !two || free;
    if (key == "offset") return m != "One";
    if (key == "xfeed" || key == "xbias") return m != "Two";
    if (key == "patshape" || key == "patpan" || key == "patlen") return !pat;
    return false;
  }
  if (type == "sing") {  // in Drums mode hits have no pitch and no length
    if (text(s, "mode", "melody") == "drums") return key != "mode" && key != "resp" && key != "gate" && key != "vel";
    return key == "hlev" && text(s, "harm", "off") == "off";
  }
  // the instruments
  if ((type == "sampler" || type == "plant") && key == "d") return value(s, "s", type == "plant" ? .7 : 1) >= 1;  // a full Sustain: nothing to fall to
  if ((type == "fm6" || type == "sbass") && key == "dec") return value(s, "sus", type == "fm6" ? .6 : 1) >= 1;
  if (type == "fm6") {
    static const int kHeard[8] = {1, 3, 2, 5, 1, 6, 2, 4};
    const int alg = std::clamp(std::atoi(text(s, "alg", "0").c_str()), 0, 7);
    if (key.size() == 2 && (key[0] == 'r' || key[0] == 't') && key[1] >= '1' && key[1] <= '6') return value(s, (std::string("l") + key[1]).c_str(), 0) <= 0;
    if (key == "fb") return value(s, "l6", 0) <= 0;
    if (key == "ei" || key == "vi") return alg == 5;   // Organ: nothing bends anything
    if (key == "wd") return kHeard[alg] < 2;
  }
  if (type == "plant") {
    if (key == "det" || key == "width") return value(s, "uni", 5) < 1.5;
    if (key == "ratio") return value(s, "fm", 0) <= 0;
    if (key == "lfo") return value(s, "lamt", 15) <= 0;
  }
  if (type == "crk") {  // the instrument and the effect
    if (key.size() == 2 && key[0] == 'l' && key[1] >= '1' && key[1] <= '8') return key[1] - '0' > (int)std::lround(value(s, "ns", 3));
    if (key == "seed") return value(s, "rl", 0) <= 0 && value(s, "rt", 0) <= 0;
    if (key == "phr" || key == "phf") return value(s, "pha", 0) <= 0;
    const bool tuned = text(s, "kf", "off") != "off";
    if (key == "spd" || key == "rtg") return tuned;  // the note sets the pulses, and each note starts at A
    if (key == "det") return text(s, "wv", "saw") != "2saw";
    if (key == "sub") return text(s, "wv", "saw") != "sub";
  }
  if (type == "sbass") {
    if (key == "wv") return value(s, "shp", 0) <= 0;
    if (key == "asy") return value(s, "drv", 0) <= 0;
    if (key == "pt") return value(s, "pa", 0) == 0;
    if (key == "gl") return text(s, "gm", "l") == "o";
    if (key == "ph") return text(s, "rt", "1") == "0";
  }
  if (type == "growl") {
    if (key == "rate") return text(s, "lsh", "sine") == "rise";  // it goes over the note once
    if (key == "scrR") return value(s, "scr", 0) <= 0;
    if (key == "sq1" || key == "sq2") return value(s, "sq", 0) <= 0;
    if (key == "gt") return value(s, "gl", 0) == 0;
  }
  if (type == "fila" || type == "rmat" || type == "latt") {  // Filament, Resonant Matter, Lattice (measured: what changes no sample)
    const std::string x = text(s, "exc", s.inst ? "Mallet" : "Audio"), from = text(s, "ksrc", "Fixed");
    const bool rings = !s.inst || text(s, "mode", "Instrument") == "Effect", tube = type == "fila" && text(s, "body", "String").rfind("Tube", 0) == 0;
    const bool followed = from == "MIDI track" && !text(s, "ksrcT", "").empty();
    if (key == "mix" || key == "ksrc") return !rings;
    if (key == "knote") return !rings || followed;  // in the song's key it still says in which octave
    if (key == "ksrcT") return !rings || from != "MIDI track";
    if (key == "voices") return rings;
    if (key == "glide") return rings && !followed;
    if (!s.inst && (key == "exc" || key == "mode")) return true;  // the track's sound excites it
    if (key == "gap" || key == "rtype") return value(s, "rattle", 0) <= 0;
    if (tube) return key == "stiff" || key == "len" || key == "nonlin" || key == "symp" || key == "syset" || key == "bspd" || key == "strike" || key == "pick" || key == "pwid";
    if (key == "stiff" && type == "fila") return text(s, "body", "String") != "Stiff string";
    if (key == "syset") return value(s, "symp", -90) <= -89;
    if (key == "hard") return rings || (x != "Mallet" && x != "Pluck");
    if (key == "bspd") return rings || x != "Bow";
    if (key == "bpres") return rings || (x != "Bow" && x != "Breath");
    if (key.rfind("free", 0) == 0) return text(s, "shape", "Bar") != "Free";
  }
  if (type == "starl") {
    const std::string src = text(s, "src", "off"), from = text(s, "start", "sky");
    if (key == "root" || key == "scale") return src != "scale";
    if (key == "srcT") return src != "track";
    if (key == "hx" || key == "hy") return value(s, "hk", 0) <= 0;
    if (key == "land") return from == "notes" || text(s, "lsync", "off") != "off";
    if (key == "lsync") return from == "notes";
    if (key == "fdec") return value(s, "fenv", 0) == 0;
    if (key == "vow") return value(s, "vox", 0) <= 0;
  }
  if (type == "bfly") {
    if (key == "det" || key == "spread") return value(s, "uni", 1) < 1.5;
    if (key == "flyr") return value(s, "flya", 0) <= 0 || text(s, "flys", "off") != "off";
    if (key == "flys") return value(s, "flya", 0) <= 0;
    if (key == "fdec") return value(s, "fenv", 0) == 0 && value(s, "penv", 0) == 0;
    if (key == "subo") return value(s, "sub", 0) <= 0;
  }
  if (type == "etrum" && key == "after") return value(s, "long", 0) == 0;
  if (type == "meldo") {
    const std::string src = text(s, "src", "song");
    if (key == "root" || key == "scale") return src != "scale";
    if (key == "srcT") return src != "track";
    if (key == "after") return value(s, "long", 0) == 0;
    if (key == "how") return value(s, "into", 0) <= 0;
    if (key == "zkey" || key == "zsoft") return text(s, "zone", "off") != "on";
    if (key == "det" || key == "stk") return value(s, "uni", 1) < 1.5;
    if (key == "gst") return value(s, "glide", 0) < .002;
    for (const char h : {'a', 'b'}) {
      const std::string q(1, h), f = text(s, (q + "ft").c_str(), "clean");
      if (key == q + "cut" || key == q + "res" || key == q + "m") return f == "none";
    }
    const std::string copy = text(s, "copy", "off");
    for (const char n : {'1', '2'}) {
      const std::string q = std::string("l") + n, w = text(s, (q + "w").c_str(), n == '1' ? "sine" : "tri");
      if (key.rfind(q, 0) == 0 && n == '2' && copy != "off") return true;     // it follows LFO 1
      if (key == q + "r") return text(s, (q + "s").c_str(), "off") != "off";
      if (key == q + "a") return w == "sine" || w == "tri" || w == "saw" || w == "square";
      if (key == q + "p") return text(s, (q + "f").c_str(), "none") == "none";
      if (key == q + "q") return text(s, (q + "g").c_str(), "none") == "none";
    }
    if (key.rfind("ma", 0) == 0 && key.size() > 2 && key[2] >= '0' && key[2] <= '9') return text(s, ("ms" + key.substr(2)).c_str(), "none") == "none" || text(s, ("mt" + key.substr(2)).c_str(), "none") == "none";
  }
  if (type == "carou") {
    const std::string src = text(s, "src", "off");
    if (key == "root" || key == "scale") return src != "scale";
    if (key == "srcT") return src != "track";
    if (key == "tun") return src != "off" || text(s, "fill", "all") == "keys";
    if (key == "turn") return text(s, "step", "off") != "off";
    if (key == "gap") return value(s, "pins", 2) < 1.5;
    if (key == "size") return value(s, "case", 0) <= 0;
    if (key == "whirl") return value(s, "width", 0) <= 0;
    if (key.size() > 1 && key[1] >= '0' && key[1] <= '9') {
      const int n = std::atoi(key.c_str() + 1);
      if (key[0] == 'r' || key[0] == 'k') return n > std::lround(value(s, "pins", 2));
      if (key[0] == 's') return n > std::lround(value(s, "strs", 8));
    }
  }
  if (type == "canvs") {
    const std::string src = text(s, "src", "off");
    const bool still = text(s, "way", "on") == "still";
    const bool held = text(s, "keys", "move") == "held";
    if (key == "src") return held;
    if (key == "root" || key == "scale") return held || src != "scale";
    if (key == "srcT") return held || src != "track";
    if (key == "line") return held || src != "off";
    if (key == "secs") return still || text(s, "len", "4") != "off";
    if (key == "len" || key == "pace" || key == "play") return still;
    if (key == "rep") return still || text(s, "play", "note") == "song";
    if (key == "snd") return text(s, "buf", "").empty();
  }
  if (type == "thrt") {
    const double talk = value(s, "talk", 0);
    if (key == "word" || key == "tsync" || key == "once" || key == "start") return talk <= 0 || (key == "once" && !s.inst && text(s, "start", "song") != "hits");
    if (key == "trate") return talk <= 0 || text(s, "tsync", s.inst ? "off" : "1") != "off";
    if (key == "dyn") return value(s, "copy", 0) <= 0;
    if (key == "spread" || key == "width") return value(s, "sing", 1) < 1.5;
    if (key == "vrate" || key == "vdel") return value(s, "vib", 0) <= 0;
  }
  if (type == "sampler" && key == "lfor") return value(s, "lfoa", 0) <= 0;
  if (type == "shaper") {
    if (key == "rate") { const std::string v = text(s, "rsync", "free"); return !v.empty() && v != "free"; }
    if (key == "fbase") return text(s, "tgt", "vol") != "filter";
  }
  return false;
}

}  // namespace fn::dev::vshape
