// Fortuan Native: the assistant's writing skills (studio.h): drum grooves for 19 genres, chords from the chord sets, melodies and
// bass lines over them, sound recipes, short technical answers and the teaching mode. Every request is one undo step.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>
#include <memory>
#include <set>

#include "ai/ai.h"
#include "ai/rx.h"
#include "ai/studio.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "frame/frame.h"
#include "midiwin/chordmatch.h"
#include "scene.h"
#include "song/song.h"

namespace fn::ai {
namespace {

using fm::key;
namespace mw = fn::midiwin;

double startOf(const Value& c) { return numOf(c.get("start")); }
double endOf(const Value& c) { return startOf(c) + numOf(c.get("len")); }
int barOf(double beat) { return (int)std::floor(beat / 4 + 1e-6) + 1; }
Value put(const Value& o, const char* k, Value v) { return fm::objWith(o, key(k), std::move(v)); }
std::pair<double, double> loopOf(const Edit& e) {
  const Value l = e.top("loopRange");
  const double a = numOf(l.get("a")), b = numOf(l.get("b"));
  return b > a ? std::pair{a, b} : std::pair{0.0, 0.0};
}
int intIn(const std::string& s, const char* p, int def = 0) {
  RxGroups m;
  return rx(s, p, m) ? std::atoi(m[1].c_str()) : def;
}
bool freeAt(const Edit& e, int t, double a, double b, const std::string& but = "") {
  for (auto& c : listOf(e.tracks[(size_t)t].get("clips"))) if (startOf(c) < b - 1e-6 && endOf(c) > a + 1e-6 && textOf(c.get("id")) != but) return false;
  return true;
}
std::string freeName(const Edit& e, const std::string& n) {
  for (int k = 1;; ++k) {
    const std::string x = k == 1 ? n : n + " " + std::to_string(k);
    bool used = false;
    for (int i = 0; i < (int)e.tracks.size(); ++i) used = used || e.name(i) == x;
    if (!used) return x;
  }
}
// the notes of a clip between two points of its own time are replaced
Value withPart(const Value& clip, double a, double b, const std::vector<GNote>& notes) {
  std::vector<Value> v;
  for (auto& n : listOf(clip.get("notes"))) { const double s = numOf(n.get("s")); if (s + numOf(n.get("l")) <= a + 1e-6 || s >= b - 1e-6) v.push_back(n); }
  for (auto n : notes) {
    n.s += a;
    if (n.s >= b - 1e-6) continue;
    n.l = std::clamp(n.l, 1 / 64., b - n.s);
    v.push_back(noteValue(n));
  }
  std::stable_sort(v.begin(), v.end(), [](const Value& x, const Value& y) { return numOf(x.get("s")) < numOf(y.get("s")); });
  return put(clip, "notes", fm::makeArr(std::move(v)));
}
struct Place { int t = -1; std::string clip; };
Place byId(const Edit& e, const std::string& id) {
  for (int i = 0; !id.empty() && i < (int)e.tracks.size(); ++i) for (auto& c : listOf(e.tracks[(size_t)i].get("clips"))) if (textOf(c.get("id")) == id) return {i, id};
  return {};
}
Value clipOf(const Edit& e, const Place& p) {
  for (auto& c : listOf(e.tracks[(size_t)p.t].get("clips"))) if (textOf(c.get("id")) == p.clip) return c;
  return {};
}

// what was written last, for "another one"
struct DrumAsk { std::string genre, track, reuse; int bars = 0, bar = 0, swing = 0, seed = 1; bool fills = true, human = true; };
struct ChordAsk { std::string set, track, reuse, style, words; std::vector<int> pads; bool rich = false, bass = false, lane = true; int root = -1, minor = -1, bars = 0, bar = 0, seed = 1; double perChord = 1; };
struct MelAsk { std::string role = "lead", track, reuse; int bars = 0, bar = 0, density = 0, seed = 1; int root = -1, minor = -1; };
struct Memory { std::string kind; DrumAsk d; ChordAsk c; MelAsk m; std::string chordClip; };

// ==================================================================================================== drums
// parts: k kick, s snare, c clap, r rim, h closed hat, o open hat, sh shaker, cg conga, rd ride. Steps 1-16 per bar ("|" splits
// bar 1 and bar 2); ~N ghost, >N accent, N/2 a 1/32 double, N/3 a triplet roll from N.
struct Groove {
  const char *id, *name;
  int lo, hi, swing;
  const char* fill;
  std::vector<std::pair<const char*, const char*>> parts;
};
const std::vector<Groove>& grooves() {
  static const std::vector<Groove> G = {
    {"house", "House", 120, 128, 56, "snare", {{"k", "1 5 9 13"}, {"c", "5 13"}, {"o", "3 7 11 15"}, {"h", "1 2 4 5 6 8 9 10 12 13 14 16"}, {"sh", "1 3 5 7 9 11 13 15"}}},
    {"deephouse", "Deep house", 118, 124, 58, "snare", {{"k", "1 5 9 13"}, {"c", "5 13"}, {"r", "~4 ~11 ~16"}, {"o", "3 7 11 15"}, {"sh", "2 4 6 8 10 12 14 16"}, {"cg", "8 12"}}},
    {"techno", "Techno", 125, 140, 52, "clap", {{"k", ">1 5 9 13"}, {"c", "~5 ~13"}, {"h", "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16"}, {"o", "3 7 11 15"}, {"r", "4 11"}}},
    {"trance", "Trance / psytrance", 136, 148, 50, "snare", {{"k", ">1 5 9 13"}, {"c", "13"}, {"o", "3 7 11 15"}, {"h", "2 4 6 8 10 12 14 16"}, {"rd", "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16"}}},
    {"hardstyle", "Hardstyle", 150, 160, 50, "snare", {{"k", ">1 5 9 13"}, {"c", "5 13"}, {"o", "3 7 11 15"}}},
    {"trap", "Trap", 130, 150, 50, "trap", {{"k", ">1 8 11|1 4 11"}, {"c", "9|9"}, {"h", "1 3 5 7/2 9 11 13 15/3|1 3 5 7 9 11/2 13 15/2"}, {"o", "|16"}}},
    {"drill", "Drill", 140, 145, 50, "trap", {{"k", ">1 4 11|3 8 11"}, {"s", "9|13"}, {"h", "1 4 7 9 12 15/3|1 4 7 9 12/2 15"}, {"o", "|7"}}},
    {"boombap", "Boom bap", 85, 95, 60, "snare", {{"k", ">1 4 11|1 8 11"}, {"s", "5 13 ~16|5 13"}, {"h", "1 3 5 7 9 11 13 15"}}},
    {"lofi", "Lo-fi hip-hop", 70, 90, 63, "snare", {{"k", "1 8 11"}, {"s", "5 ~7 13 ~15"}, {"h", "1 3 5 7 9 11 13"}, {"o", "15"}, {"sh", "2 4 6 8 10 12 14 16"}}},
    {"dnb", "Drum and bass", 170, 176, 52, "snare", {{"k", ">1 11"}, {"s", "5 ~8 ~10 13"}, {"h", "1 3 5 7 9 11 13 15"}, {"rd", "1 3 5 7 9 11 13 15"}}},
    {"jungle", "Jungle / breakbeat", 160, 170, 54, "snare", {{"k", ">1 3 11"}, {"s", "5 ~8 ~10 13 ~16"}, {"h", "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16"}}},
    {"dubstep", "Dubstep", 138, 142, 50, "snare", {{"k", ">1 11"}, {"s", "9"}, {"h", "1 3 5 7 9 11 13 15"}, {"o", "|15"}}},
    {"garage", "UK garage (2-step)", 130, 136, 62, "snare", {{"k", ">1 11|1 8 11"}, {"s", "5 13"}, {"h", "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16"}, {"o", "3 11"}, {"r", "8"}}},
    {"reggaeton", "Reggaeton (dembow)", 88, 100, 50, "snare", {{"k", ">1 5 9 13"}, {"s", "4 7 12 15"}, {"h", "1 3 5 7 9 11 13 15"}}},
    {"afrobeats", "Afrobeats", 100, 115, 55, "tom", {{"k", ">1 7 9 15"}, {"r", "4 7 12 15"}, {"c", "13"}, {"sh", "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16"}, {"cg", "3 11"}}},
    {"amapiano", "Amapiano", 110, 115, 57, "tom", {{"k", "1 5 9 13"}, {"c", "5 13"}, {"sh", "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16"}, {"o", "15"}, {"cg", "4 7 11"}}},
    {"pop", "Pop / rock", 90, 130, 50, "tom", {{"k", ">1 9 11"}, {"s", "5 13"}, {"h", "1 3 5 7 9 11 13 15"}}},
    {"funk", "Funk", 95, 110, 54, "snare", {{"k", ">1 3 11"}, {"s", "5 ~8 ~10 13"}, {"h", "1 2 3 4 5 6 7 8 9 10 11 12 13 14"}, {"o", "15"}}},
    {"jersey", "Jersey club", 140, 145, 50, "clap", {{"k", "1 5 9 12 15"}, {"c", "5 13"}, {"h", "1 3 5 7 9 11 13 15"}}},
  };
  return G;
}
const Groove& grooveFor(const std::string& text, double bpm) {
  const std::string s = lowerText(text);
  std::string id;
  for (auto& g : grooves()) if (s == g.id) return g;
  static const std::pair<const char*, const char*> words[] = {
    {"deephouse", "deep house|deep-house"},
    {"techno", "techno"},
    {"trance", "trance|psy"},
    {"hardstyle", "hardstyle|hardcore"},
    {"drill", "drill"},
    {"trap", "trap|phonk"},
    {"lofi", "lo.?fi|chill"},
    {"boombap", "boom.?bap|hip.?hop|90s"},
    {"dnb", "dnb|drum.?(and|&|n).?bass|liquid|neuro"},
    {"jungle", "jungle|breakbeat|amen|breaks"},
    {"dubstep", "dubstep|riddim|bass music"},
    {"garage", "garage|2.?step|ukg"},
    {"reggaeton", "reggaeton|dembow|latin"},
    {"afrobeats", "afro"},
    {"amapiano", "amapiano|piano"},
    {"funk", "funk|disco"},
    {"jersey", "jersey|club beat"},
    {"house", "house|edm"},
    {"pop", "pop|rock|indie"}};
  for (auto& [k, p] : words) if (id.empty() && rx(s, p)) id = k;
  if (id.empty()) id = bpm >= 165 ? "dnb" : bpm >= 150 ? "hardstyle" : bpm >= 136 ? "trance" : bpm >= 118 ? "house" : bpm >= 96 ? "pop" : bpm >= 80 ? "boombap" : "lofi";
  for (auto& g : grooves()) if (id == g.id) return g;
  return grooves()[0];
}
void grooveBar(const Groove& G, int bar, int swing, bool human, const Value& t, Rand& rnd, std::vector<GNote>& out) {
  const double s0 = bar * 4;
  for (auto& [part, steps] : G.parts) {
    const std::string p = part, all = steps;
    const size_t cut = all.find('|');
    const std::string str = cut == std::string::npos ? all : bar % 2 ? all.substr(cut + 1) : all.substr(0, cut);
    const int pad = padOf(t, p);
    for (const char* c = str.c_str(); *c;) {
      if (*c == ' ') { ++c; continue; }
      const char mod = *c == '~' || *c == '>' ? *c++ : 0;
      char* end = nullptr;
      const int st = (int)std::strtol(c, &end, 10);
      if (end == c) break;
      c = end;
      const int n = *c == '/' ? c[1] - '0' : 1;
      if (*c == '/') c += 2;
      if (st < 1 || st > 16) continue;
      const int i = st - 1;
      const double base = s0 + i / 2 * .5 + (i % 2 ? .5 * swing / 100 : 0), step = n == 3 ? .5 / 3 : .125;  // the even 16ths come late
      const double v0 = mod == '~' ? .34 : mod == '>' ? 1 : p == "k" ? .95 : p == "s" || p == "c" ? .9 : p == "h" || p == "sh" || p == "rd" ? (st % 4 == 1 ? .8 : st % 2 ? .66 : .5) : p == "o" ? .72 : .75;
      for (int j = 0; j < n; ++j) {
        double s = base + j * step, v = n > 1 ? std::min(1., v0 * (.75 + .25 * j / (n - 1))) : v0;
        if (human && !(p == "k" && st % 4 == 1)) { s += (rnd() - .5) * .03; v *= 1 + (rnd() - .5) * .12; }
        out.push_back({std::max(s0, s), p == "o" || p == "rd" ? .45 : .2, pad, std::clamp(v, .08, 1.)});
      }
    }
  }
}
void grooveFill(const std::string& kind, bool big, int bar, const Value& t, std::vector<GNote>& out) {
  const int from = big ? 9 : 13, L = 17 - from;
  const double s0 = bar * 4;
  const std::set<int> gone = {padOf(t, "s"), padOf(t, "c"), padOf(t, "o")};
  out.erase(std::remove_if(out.begin(), out.end(), [&](const GNote& n) { return n.s >= s0 + (from - 1) * .25 - 1e-6 && n.s < s0 + 4 && gone.count(n.p); }), out.end());
  for (int i = 0; i < L; ++i) {
    const double s = s0 + (from + i - 1) * .25, v = .5 + .5 * i / (L - 1);
    if (kind == "tom") out.push_back({s, .2, padOf(t, i < L / 3. ? "t1" : i < 2 * L / 3. ? "t2" : "t3"), v});
    else if (kind == "trap") {
      for (int j = 0; j < 2; ++j) out.push_back({s + j * .125, .1, padOf(t, "h"), v * .9});
      if (i == L - 1) out.push_back({s, .4, padOf(t, "o"), .8});
    } else if (kind == "clap") { if (i % 2 == 0 || i >= L - 4) out.push_back({s, .2, padOf(t, "c"), v}); }
    else out.push_back({s, .18, padOf(t, "s"), v});
  }
}

std::string writeDrums(Studio& st, Memory& mem, DrumAsk q) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  Edit e(s->value());
  const Groove& G = grooveFor(q.genre, st.bpm());
  const auto [la, lb] = loopOf(e);
  const int bars = std::clamp(q.bars > 0 ? q.bars : lb > la ? (int)std::lround((lb - la) / 4) : 8, 1, 32), bar = q.bar > 0 ? q.bar : lb > la ? barOf(la) : 1;
  Place old = byId(e, q.reuse);
  double a = (bar - 1) * 4., b = a + bars * 4;
  int t = q.track.empty() ? -1 : e.track(q.track);
  bool made = false;
  if (t >= 0 && !freeAt(e, t, a, b, q.reuse)) return "Those bars on " + e.name(t) + " are taken. Name other bars or an empty track.";
  if (old.t >= 0) t = old.t;
  // never over other clips: the selected kit when its bars are free, else another free kit, else a new kit
  auto good = [&](int i) { return i >= 0 && isKit(e.tracks[(size_t)i]) && freeAt(e, i, a, b); };
  if (t < 0 && good(st.selectedTrack())) t = st.selectedTrack();
  for (int i = 0; t < 0 && i < (int)e.tracks.size(); ++i) if (good(i)) t = i;
  if (t < 0) { t = e.addInstrument("drums", freeName(e, "Drums")); made = true; }
  if (t < 0) return "The drum kit is not available.";
  const Value T = e.tracks[(size_t)t];
  const int swing = q.swing ? std::clamp(q.swing, 50, 75) : G.swing;
  Rand rnd(q.seed * 7919 + bars);
  std::vector<GNote> ns;
  for (int k = 0; k < bars; ++k) {
    grooveBar(G, k, swing, q.human, T, rnd, ns);
    if (!q.fills || bars < 4) continue;
    const bool last = k == bars - 1;
    const std::string kinds[] = {G.fill, "snare", "tom"};
    if ((k + 1) % 4 == 0 || last) grooveFill(q.seed > 1 ? kinds[q.seed % 3] : G.fill, last || (k + 1) % (bars >= 8 ? 8 : 4) == 0, k, T, ns);
    if (k && k % 4 == 0) ns.push_back({k * 4., 1, padOf(T, "cr"), .85});
  }
  if (old.t >= 0)
    e.editClips(t, [&](std::vector<Value>& cs) { for (auto& c : cs) if (textOf(c.get("id")) == old.clip) { const double off = numOf(c.get("off")); c = withPart(c, off, off + numOf(c.get("len")), ns); } });
  else q.reuse = e.addClip(t, a, b - a, G.name, ns);
  const std::string on = e.name(t);
  q.genre = G.id;
  q.track = "";
  mem.kind = "drums";
  mem.d = q;
  st.ai.generated = ns;
  st.commit(e.build(), std::string(G.name) + " drums");
  if (st.ai.bridge.selectTrack) st.ai.bridge.selectTrack(t);
  st.did(std::string(G.name) + " drums", std::string(G.name) + " sits at " + std::to_string(G.lo) + " to " + std::to_string(G.hi) + " BPM with " + (G.swing > 50 ? "about " + std::to_string(G.swing) + " % swing (the even 16ths come late)" : "a straight grid") + "; fills mark the phrase ends so the listener feels the parts.");
  const double bpm = st.bpm();
  return std::string("Wrote ") + G.name + " drums: " + std::to_string(bars) + " bars from bar " + std::to_string(bar) + " on " + on + (made ? " (new track)" : "") + ", " + std::to_string(swing) + " % swing" + (q.fills && bars >= 4 ? ", fills at the phrase ends." : ".") +
         (bpm >= G.lo - 4 && bpm <= G.hi + 4 ? "" : std::string(" ") + G.name + " is usually " + std::to_string(G.lo) + " to " + std::to_string(G.hi) + " BPM; the song is at " + fmtNum(bpm) + ".") + st.why();
}

// ==================================================================================================== chords
const char* kNote[] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
bool word(const std::string& s, const std::string& w) {
  for (size_t p = 0; (p = s.find(w, p)) != std::string::npos; ++p) {
    auto in = [&](size_t i) { return i < s.size() && std::isalnum((unsigned char)s[i]); };
    if (!(p && in(p - 1)) && !in(p + w.size())) return true;
  }
  return false;
}
int findSet(const std::string& text) {  // a set's own name, then a word of it, then a style word; -1 = none
  const std::string s = lowerText(text);
  int best = -1;
  size_t score = 0;
  static const std::set<std::string> dull = {"chord", "chords", "bars", "with", "minor", "major", "write", "easy"};
  for (int k = 0; k < mw::libCount(); ++k) {
    const std::string n = lowerText(mw::libSet(k).name);
    size_t sc = 0;
    if (n.size() > 2 && word(s, n)) sc = 100 + n.size();
    else if (k < 48) {
      std::string w;
      for (char c : n + " ") {
        if (std::isalnum((unsigned char)c) || c == '-' || c == '&') { w += c; continue; }
        if (w.size() >= 4 && !dull.count(w) && word(s, w)) sc = std::max(sc, 10 + w.size());
        w.clear();
      }
    }
    if (sc > score) { score = sc; best = k; }
  }
  if (best >= 0) return best;
  static const std::pair<const char*, const char*> styles[] = {
      {"jazz", "Jazz ii-V-I"}, {"soul", "Neo-soul"}, {"r&b", "R&B slow jam"}, {"rnb", "R&B slow jam"}, {"hip hop", "Boom bap"}, {"hip-hop", "Boom bap"}, {"hiphop", "Boom bap"}, {"lo-fi", "Lofi"}, {"lo fi", "Lofi"},
      {"dnb", "Liquid DnB"}, {"drum and bass", "Liquid DnB"}, {"drum & bass", "Liquid DnB"}, {"house", "Deep house"}, {"techno", "Melodic techno"}, {"edm", "Progressive"}, {"sad", "Emo trap"}, {"happy", "Pop four"},
      {"epic", "Cinematic epic"}, {"cinematic", "Cinematic epic"}, {"film", "Film piano"}, {"ambient", "Ambient lydian"}, {"garage", "UK garage"}, {"dub", "Dub techno"}, {"rock", "Rock power"}, {"country", "Folk & country"},
      {"folk", "Folk & country"}, {"disco", "Nu-disco"}, {"latin", "Bossa nova"}, {"bossa", "Bossa nova"}, {"dark", "Techno drone"}, {"rave", "Rave stabs"}, {"dubstep", "Bass music"}, {"hardstyle", "Rave stabs"},
      {"hardcore", "Rave stabs"}, {"psy", "Trance"}, {"80s", "Synthwave"}, {"retro", "Synthwave"}, {"pop", "Pop four"}, {"chill", "Lofi"}, {"blues", "Jazz blues"}};
  for (auto& [w, n] : styles) if (word(s, w)) for (int k = 0; k < mw::libCount(); ++k) if (mw::libSet(k).name == n) return k;
  return -1;
}
bool scaleOrder(const mw::ChordSet& S) {  // is row 1 in scale order: pad 1 home, 4 the fourth, 5 the fifth?
  const int k = mw::keyOf(S).r;
  auto d = [&](int i) { return S.has[(size_t)i] ? ((S.ch[(size_t)i].r - k) % 12 + 12) % 12 : -1; };
  return d(0) == 0 && d(3) == 5 && d(4) == 7;
}
struct KeyIn { int root = -1, minor = -1; };
KeyIn keyIn(const std::string& s0) {  // "in A minor", "in the key of F#", "in g for 8 bars"
  const std::string s = lowerText(s0);
  RxGroups m;
  KeyIn k;
  if (!rx(s, "\\bin\\s+(?:the\\s+)?(key\\s+of\\s+)?([a-g])\\s*(#|b|sharp|flat)?\\s*(major|minor|maj|min|m)?(?=$|[\\s,.;!?])(.*)$", m)) return k;
  // "in a jazz style": a bare letter is a key only at the end or before for / with / and / a number
  if (m[1].empty() && m[3].empty() && m[4].empty() && !trimText(m[5]).empty() && !rx(trimText(m[5]), "^(for|with|and|over|on|at|from|[,.;!?]|\\d)")) return k;
  static const int base[] = {9, 11, 0, 2, 4, 5, 7};
  k.root = (base[m[2][0] - 'a'] + (m[3] == "#" || m[3] == "sharp" ? 1 : m[3] == "b" || m[3] == "flat" ? 11 : 0)) % 12;
  if (!m[4].empty()) k.minor = m[4].compare(0, 3, "maj") != 0;
  return k;
}
std::vector<int> padsIn(const std::string& s0) {  // "1 5 6 4", "1-6-4-5" or roman numerals "I V vi IV"
  const std::string s = lowerText(s0);
  RxGroups m;
  std::vector<int> out;
  if (rx(s, "(?:^|\\s)([1-8](?:[-,\\s]+[1-8]){2,7})(?![\\d]|\\s*(?:bars?|beats?|x|times))", m)) {
    for (char c : m[1]) if (std::isdigit((unsigned char)c)) out.push_back(c - '0');
    return out;
  }
  static const std::map<std::string, int> roman = {{"i", 1}, {"ii", 2}, {"iii", 3}, {"iv", 4}, {"v", 5}, {"vi", 6}, {"vii", 7}};
  std::string w;
  for (char c : s + " ") {
    if (c != ' ' && c != ',' && c != '-') { w += c; continue; }
    if (w.empty()) continue;
    const auto it = roman.find(rxErase(w, "(maj7|m7|7)$"));
    w.clear();
    if (it != roman.end() && out.size() < 8) out.push_back(it->second);
    else if (out.size() >= 3) break;
    else out.clear();
  }
  return out.size() >= 3 ? out : std::vector<int>{};
}

struct Voiced { mw::Chord c; std::vector<int> notes; int bass = 36; };
std::vector<Voiced> voice(const std::vector<mw::Chord>& ch, bool fixed) {  // each chord close to the one before, around middle C
  std::vector<Voiced> out;
  std::vector<int> prev;
  for (auto& c : ch) {
    const auto& iv = mw::chordType(c.q).iv;
    std::vector<int> pcs;
    for (int i : iv) { const int p = ((c.r + i) % 12 + 12) % 12; if (!std::count(pcs.begin(), pcs.end(), p)) pcs.push_back(p); }
    std::vector<std::vector<int>> cands;
    if (fixed) {
      const int b = 48 + c.r > 56 ? 36 + c.r : 48 + c.r;
      std::vector<int> a;
      for (int i : iv) a.push_back(b + i);
      cands.push_back(a);
    } else
      for (size_t k = 0; k < pcs.size(); ++k)
        for (int lo : {48, 52, 56}) {
          std::vector<int> a = {lo + ((pcs[k] - lo) % 12 + 12) % 12};
          for (size_t j = 1; j < pcs.size(); ++j) { const int q = a.back() + 1; a.push_back(q + ((pcs[(k + j) % pcs.size()] - q) % 12 + 12) % 12); }
          cands.push_back(a);
        }
    const std::vector<int>* best = &cands[0];
    double bc = 1e9;
    for (auto& a : cands) {
      double cost = prev.empty() ? std::abs(a[0] - 55) + std::abs(a.back() - 67) * .5 : std::max(0, a.back() - 76) * 2 + std::max(0, 48 - a[0]) * 2;
      for (int p : a) { int d = 99; for (int q : prev) d = std::min(d, std::abs(p - q)); if (!prev.empty()) cost += d; }
      if (cost < bc) { bc = cost; best = &a; }
    }
    prev = *best;
    out.push_back({c, prev, c.r <= 7 ? 36 + c.r : 24 + c.r});
  }
  return out;
}
std::vector<GNote> playChords(const std::vector<Voiced>& V, double per, double total, const std::string& style, bool bass) {
  std::vector<GNote> out;
  size_t i = 0;
  for (double s = 0; s < total - 1e-9; s += per, ++i) {
    const Voiced& v = V[i % V.size()];
    const double l = std::min(per, total - s);
    if (bass) out.push_back({s, l * .95, v.bass, .85});
    auto all = [&](double at, double len, double vel) { for (int p : v.notes) out.push_back({s + at, len, p, vel}); };
    if (style == "stab") for (double b = .5; b < l - 1e-9; b += 1) all(b, .22, .8);
    else if (style == "pulse") for (double b = 0; b < l - 1e-9; b += .5) all(b, .4, b == std::floor(b) ? .8 : .62);
    else if (style == "arp") {
      std::vector<int> a = v.notes;
      for (int p : v.notes) a.push_back(p + 12);
      size_t k = 0;
      for (double b = 0; b < l - 1e-9; b += .5, ++k) out.push_back({s + b, .45, a[k % a.size()], k % 2 ? .62 : .82});
    } else
      for (size_t j = 0; j < v.notes.size(); ++j) { const double off = style == "strum" ? (double)j * .05 : 0; out.push_back({s + off, std::max(.1, l * .97 - off), v.notes[j], style == "pad" ? .6 : .75}); }
  }
  return out;
}
std::string styleIn(const std::string& s, const mw::ChordSet* S) {
  for (auto& [id, p] : {std::pair{"stab", "\\bstab|off.?beat|chop"}, {"arp", "\\barp|arpeggi|broken"}, {"strum", "\\bstrum|guitar"}, {"pad", "\\bpad|ambient|sustain|long"}, {"pulse", "\\bpuls|eighth|8th|pump"}, {"block", "\\bblock|plain|whole"}}) if (rx(s, p)) return id;
  return S && S->cfg.cs >= 40 ? "pad" : S && S->cfg.cs >= 20 ? "strum" : "block";
}

// where notes go: the clip open in the piano roll, the clip written last (another one), or a new clip on a new track
struct Target { Place at; double from = 0, len = 0, start = 0; bool open = false, made = false; std::string name; };
bool chordClip(const Value& c) {  // mostly three or more notes together
  const auto ns = notesOf(c);
  size_t together = 0;
  for (auto& n : ns) { int k = 0; for (auto& x : ns) k += x.s <= n.s + n.l / 2 && x.s + x.l > n.s + n.l / 2; together += k >= 3; }
  return ns.size() >= 3 && together * 2 >= ns.size();
}
std::string target(Studio& st, Edit& e, Target& T, const std::string& reuse, const std::string& track, int bars, int bar, const std::string& inst, const std::string& name, bool chords, double& start) {
  Place p = byId(e, reuse);
  if (p.t < 0 && track.empty() && !bar && st.ai.bridge.openClip) {
    p = byId(e, st.ai.bridge.openClip());
    if (p.t >= 0 && (isKit(e.tracks[(size_t)p.t]) || (!chords && chordClip(clipOf(e, p))))) {  // a melody never goes over the chords
      const Value c = clipOf(e, p);
      bar = barOf(startOf(c));
      bars = std::max(1, (int)std::lround(numOf(c.get("len")) / 4));
      p = {};
    }
    T.open = p.t >= 0;
  }
  if (p.t < 0) {
    const auto [la, lb] = loopOf(e);
    const int n = std::clamp(bars > 0 ? bars : lb > la ? (int)std::lround((lb - la) / 4) : 8, 1, 64);
    start = ((bar > 0 ? bar : lb > la ? barOf(la) : 1) - 1) * 4.;
    int t = track.empty() ? -1 : e.track(track);
    if (t >= 0 && e.kind(t) != "inst") return e.name(t) + " cannot hold notes.";
    if (t >= 0 && !freeAt(e, t, start, start + n * 4)) return "Those bars on " + e.name(t) + " are taken. Name other bars or an empty track.";
    if (t < 0) { t = e.addInstrument(inst, freeName(e, name)); T.made = true; }
    if (t < 0) return "That instrument is not available.";
    p = {t, e.addClip(t, start, n * 4, name, {})};
  }
  const Value c = clipOf(e, p);
  T.at = p;
  T.from = numOf(c.get("off"));
  T.len = numOf(c.get("len"));
  T.start = startOf(c);
  T.name = T.open ? "the open clip" : e.name(p.t) + (T.made ? " (new track)" : "");
  return "";
}
void writeInto(Edit& e, const Target& T, const std::vector<GNote>& ns) {
  e.editClips(T.at.t, [&](std::vector<Value>& cs) { for (auto& c : cs) if (textOf(c.get("id")) == T.at.clip) c = withPart(c, T.from, T.from + T.len, ns); });
}

std::vector<GNote> tuned(const Edit& e) {  // every note of the song that has a pitch (no drums)
  std::vector<GNote> all;
  for (auto& t : e.tracks) if (!isKit(t) && !isDrumRole(roleOf(t))) for (auto& c : listOf(t.get("clips"))) for (auto& n : notesOf(c)) all.push_back({n.s, n.l, n.p, n.v});
  return all;
}

std::string writeChords(Studio& st, Memory& mem, ChordAsk q) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  if (q.root < 0)  // no key asked for: the song's own, once it has enough notes to tell
    if (const auto all = tuned(Edit(s->value())); all.size() >= 8) {
      const MusicKey own = matchKey(all);
      q.root = own.root;
      if (q.minor < 0) q.minor = own.minor;
    }
  int k = q.set.empty() ? -1 : findSet(q.set);
  if (k < 0) {  // no set named: one in scale order in the mode asked for, so "1 5 6 4" are the degrees
    const bool minor = q.minor == 1;
    for (int i = 0; i < 48 && k < 0; ++i) if (scaleOrder(mw::libSet(i)) && mw::keyIsMinor(mw::keyOf(mw::libSet(i))) == minor) k = i;
    if (k < 0) k = 0;
  }
  const mw::ChordSet& S = mw::libSet(k);
  mw::ScaleKey key0 = mw::keyOf(S);
  const bool minor = mw::keyIsMinor(key0);
  static const int prog[][4] = {{1, 5, 6, 4}, {1, 6, 4, 5}, {6, 4, 1, 5}, {1, 4, 6, 5}, {1, 6, 2, 5}, {4, 5, 3, 6}, {1, 3, 4, 5}, {2, 5, 1, 6}, {1, 4, 1, 5}, {6, 5, 4, 5}},
                   progm[][4] = {{1, 6, 3, 7}, {1, 7, 6, 7}, {1, 4, 6, 5}, {1, 6, 7, 5}, {1, 3, 7, 6}, {6, 7, 1, 1}, {1, 4, 7, 3}, {1, 5, 6, 4}, {1, 7, 6, 5}, {4, 1, 5, 1}};
  std::vector<int> pads = q.pads;
  if (pads.empty() && scaleOrder(S)) { const auto& p = (minor ? progm : prog)[(q.seed - 1) % 10]; pads.assign(p, p + 4); }
  if (pads.empty()) pads = q.seed % 2 ? std::vector<int>{1, 2, 3, 4} : std::vector<int>{5, 6, 7, 8};
  std::vector<mw::Chord> ch;
  bool fixed = true;
  for (int p : pads) {
    p = std::clamp(p, 1, 8);
    const size_t i = q.rich && S.has[(size_t)(7 + p)] ? (size_t)(7 + p) : (size_t)(p - 1);
    if (!S.has[i]) continue;
    ch.push_back(S.ch[i]);
    fixed = fixed && S.ch[i].inv == 0;
  }
  if (ch.empty()) return "The chord set " + S.name + " has no chords on those pads.";
  mw::SetCfg cfg = S.cfg;
  if (q.root >= 0) {  // another key: a minor key on a major set lands on its relative major, and the other way round
    const int base = q.minor == 1 && !minor ? (q.root + 3) % 12 : q.minor == 0 && minor ? (q.root + 9) % 12 : q.root, shift = ((base - key0.r) % 12 + 12) % 12;
    for (auto& c : ch) c.r = (c.r + shift) % 12;
    key0.r = (key0.r + shift) % 12;
    cfg.kr = key0.r;
    cfg.ks = key0.sn;
  }
  Edit e(s->value());
  const std::string style = q.style.empty() ? styleIn(q.words, &S) : q.style;
  Target T;
  double start = 0;
  if (const std::string err = target(st, e, T, q.reuse, q.track, q.bars, q.bar, style == "pad" ? "pad" : "keys", "Chords", true, start); !err.empty()) return err;
  const double per = std::clamp(q.perChord * 4, .5, 16.);
  const std::vector<GNote> ns = playChords(voice(ch, fixed), per, T.len, style, q.bass);
  writeInto(e, T, ns);
  if (q.lane) {  // the chord lane of these bars, so a melody or a bass line follows
    static const std::map<std::string, const char*> simple = {{"min", "min"}, {"dim", "dim"}, {"aug", "aug"}, {"sus2", "sus2"}, {"sus4", "sus4"}, {"maj7", "maj7"}, {"maj9", "maj7"}, {"maj7#11", "maj7"}, {"7", "dom7"}, {"9", "dom7"},
                                                              {"13", "dom7"}, {"7b9", "dom7"}, {"7#9", "dom7"}, {"7#5", "aug"}, {"7sus4", "sus4"}, {"9sus4", "sus4"}, {"m7", "min7"}, {"m9", "min7"}, {"m11", "min7"}, {"m6", "min"},
                                                              {"madd9", "min"}, {"mmaj7", "min"}, {"m7b5", "dim"}, {"dim7", "dim"}};
    const double a = T.start, b = T.start + T.len;
    std::vector<Value> lane;
    for (auto& c : listOf(e.top("chords"))) if (numOf(c.get("b")) + numOf(c.get("l")) <= a + 1e-6 || numOf(c.get("b")) >= b - 1e-6) lane.push_back(c);
    size_t i = 0;
    for (double x = a; x < b - 1e-6; x += per, ++i) {
      const mw::Chord& c = ch[i % ch.size()];
      const auto it = simple.find(c.q);
      fm::ObjBuilder o;
      o.set(key("b"), vNum(x));
      o.set(key("l"), vNum(std::min(per, b - x)));
      o.set(key("r"), vNum(c.r));
      o.set(key("q"), vStr(it != simple.end() ? it->second : c.q == "5" && minor ? "min" : "maj"));
      lane.push_back(o.build());
    }
    std::stable_sort(lane.begin(), lane.end(), [](const Value& x, const Value& y) { return numOf(x.get("b")) < numOf(y.get("b")); });
    e.setTop("chords", fm::makeArr(std::move(lane)));
  }
  std::vector<std::string> names;
  for (auto& c : ch) names.push_back(mw::chordName(c, cfg));
  q.reuse = T.at.clip;
  mem.kind = "chords";
  mem.c = q;
  mem.chordClip = T.at.clip;
  st.ai.generated = ns;
  st.commit(e.build(), "Write chords");
  if (!T.open && st.ai.bridge.selectTrack) st.ai.bridge.selectTrack(T.at.t);
  st.did("Chords " + joinText(names, " "), "Each chord is placed close to the one before, so few notes jump and the part sounds like one player.");
  return "Wrote " + joinText(names, " ") + " from the chord set “" + S.name + "” (" + kNote[key0.r] + " " + key0.sn + "), " + (per == 4 ? "one bar" : per < 4 ? fmtNum(per) + (per == 1 ? " beat" : " beats") : fmtNum(per / 4) + " bars") +
         " per chord, " + style + ", on " + T.name + (q.lane ? ". The chord lane follows, so a melody or bass line fits." : ".") + st.why();
}

// ==================================================================================================== melodies
std::string writeMelody(Studio& st, Memory& mem, MelAsk q) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  struct Role { const char *id, *name, *inst; int dens; const char* form; };
  static const Role roles[] = {{"lead", "Melody", "saw", 55, "AABA"}, {"hook", "Hook", "keys", 45, "ABAB"}, {"pluck", "Pluck", "pluck", 60, "AABA"}, {"arp", "Arp", "pluck", 100, "AAAA"}, {"bassl", "Bass line", "bass", 55, "AABA"}};
  const Role* R = &roles[0];
  for (auto& r : roles) if (q.role == r.id) R = &r;
  Edit e(s->value());
  Target T;
  double start = 0;
  if (const std::string err = target(st, e, T, q.reuse, q.track, q.bars, q.bar, R->inst, R->name, false, start); !err.empty()) return err;
  MelOpts o;
  o.role = R->id;
  o.form = R->form;
  o.bars = std::max(1, (int)std::ceil(T.len / 4 - 1e-6));
  o.density = q.density ? std::clamp(q.density, 10, 100) : R->dens;
  o.seed = (uint32_t)std::max(1, q.seed);
  // the key and the chords: the chord lane under the clip, else the notes of the song
  std::vector<GNote> heard;
  size_t under = 0;
  for (auto& c : s->chords()) {
    if (c.b >= T.start + T.len - 1e-6 || c.b + c.l <= T.start + 1e-6) continue;
    ++under;
    for (int i : chordTones({((c.r % 12) + 12) % 12, c.q == "dom7" ? "7" : c.q})) heard.push_back({c.b, c.l, 60 + ((c.r % 12) + 12) % 12 + i, .8});
  }
  if (!under)
    for (auto& t : e.tracks) if (!isKit(t) && !isDrumRole(roleOf(t)) && roleOf(t) != "fx") for (auto& c : listOf(t.get("clips"))) if (textOf(c.get("id")) != T.at.clip) for (auto& n : notesOf(c)) heard.push_back({n.s, n.l, n.p, n.v});
  if (heard.size() >= 8) o.key = matchKey(heard);
  if (q.root >= 0) { o.key.root = q.root; if (q.minor >= 0) o.key.minor = q.minor == 1; }
  for (int k = 0; under && k < o.bars; ++k) {
    Chord c{o.key.root, o.key.minor ? "min" : "maj"};
    for (auto& x : s->chords()) if (T.start + k * 4 >= x.b - 1e-6 && T.start + k * 4 < x.b + x.l - 1e-6) c = {((x.r % 12) + 12) % 12, x.q == "dom7" ? "7" : x.q};
    o.chords.push_back(c);
  }
  const std::vector<GNote> ns = genMelody(o);
  writeInto(e, T, ns);
  q.reuse = T.at.clip;
  q.track = "";
  mem.kind = "melody";
  mem.m = q;
  st.ai.generated = ns;
  const std::string name = lowerText(R->name);
  st.commit(e.build(), "Write a " + name);
  if (!T.open && st.ai.bridge.selectTrack) st.ai.bridge.selectTrack(T.at.t);
  st.did("A " + name, "Strong beats land on notes of the chord, the phrase repeats with one change (" + std::string(R->form) + ") and ends on the home note, so it is easy to remember.");
  return std::string("Wrote ") + (name == "arp" ? "an " : "a ") + name + " (" + std::to_string(ns.size()) + " notes, " + o.key.name() + ") on " + T.name + (under ? ", following the chord lane." : ". There is no chord lane here yet, so it follows the key only.") + st.why();
}

// ==================================================================================================== sound recipes
struct SoundFx { const char* type; Params p; double hp = 0; };
struct Sound { const char *id, *name, *words, *inst; Params p; std::vector<SoundFx> fx; const char* why; };
const std::vector<Sound>& sounds() {
  const Value saw = vNum(2 / 7.), sq = vNum(3 / 7.);
  auto N = [](double v) { return vNum(v); };
  static const std::vector<Sound> S = {
      {"warmpad", "Warm pad", "warm pad|lush pad|soft pad|warm.*pad|pad.*warm", "wtab", {{"pos", saw}, {"uni", N(5)}, {"det", N(14)}, {"width", N(80)}, {"cut", N(1400)}, {"res", N(.8)}, {"a", N(.9)}, {"d", N(1)}, {"s", N(.85)}, {"r", N(2.5)}, {"gain", N(.4)}},
       {{"chorus", {{"rate", N(.3)}, {"depth", N(45)}, {"mix", N(35)}}}, {"hall", {{"decay", N(4.5)}, {"mix", N(35)}, {"lowcut", N(200)}}}, {"eq", {}, 150}},
       "Five slightly detuned saws beat against each other (that is the warmth), the filter at 1.4 kHz rounds off the top, a slow 0.9 s attack swells in, chorus and a long hall widen it, and the low cut keeps it out of the bass."},
      {"darkpad", "Dark pad", "dark pad|evil pad|horror|dark.*atmos", "wtab", {{"pos", sq}, {"uni", N(4)}, {"det", N(10)}, {"width", N(70)}, {"cut", N(700)}, {"res", N(1.2)}, {"noise", N(4)}, {"a", N(1.2)}, {"d", N(1)}, {"s", N(.9)}, {"r", N(3)}, {"gain", N(.4)}},
       {{"hall", {{"decay", N(6)}, {"mix", N(40)}, {"lowcut", N(150)}}}, {"filter2", {{"freq", N(2500)}, {"res", N(10)}}}}, "Square-like waves with the filter low at 700 Hz and a touch of noise sound hollow and shadowy; a 6 s hall makes it huge."},
      {"strings", "Airy strings", "string|airy pad|orchestra", "strings", {{"cutoff", N(4000)}, {"a", N(.4)}, {"r", N(1.4)}}, {{"chorus", {{"mix", N(25)}}}, {"hall", {{"decay", N(3)}, {"mix", N(30)}}}},
       "A slower 0.4 s attack like a bow, the filter open to 4 kHz for air, chorus for ensemble width."},
      {"reese", "Reese bass", "reese", "wtab", {{"pos", saw}, {"uni", N(2)}, {"det", N(28)}, {"width", N(0)}, {"cut", N(650)}, {"res", N(2)}, {"a", N(.01)}, {"d", N(.3)}, {"s", N(1)}, {"r", N(.15)}, {"gain", N(.45)}},
       {{"drive", {{"drive", N(30)}, {"tone", N(6000)}}}, {"chorus", {{"rate", N(.15)}, {"depth", N(30)}, {"mix", N(20)}}}, {"imager", {{"x1", N(120)}, {"w1", N(0)}}}},
       "Two saws detuned 28 cents phase against each other: that slow swirl is the reese. The filter at 650 Hz keeps it dark, drive adds grit, and the lows stay mono so it hits in clubs."},
      {"wobble", "Wobble bass", "wobble|dubstep bass|\\bwub", "wtab", {{"pos", saw}, {"uni", N(2)}, {"det", N(22)}, {"width", N(0)}, {"cut", N(900)}, {"res", N(3)}, {"a", N(.01)}, {"d", N(.3)}, {"s", N(1)}, {"r", N(.15)}, {"gain", N(.45)}},
       {{"afilt", {{"freq", N(400)}, {"res", N(5)}, {"lamt", N(70)}, {"lsync", vStr("1/4")}, {"mix", N(100)}}}, {"drive", {{"drive", N(35)}}}, {"imager", {{"x1", N(120)}, {"w1", N(0)}}}}, "A detuned saw bass through an Auto Filter whose LFO opens and closes it on the beat: that is the wobble."},
      {"sub", "Sub bass", "\\bsub bass|\\bsub\\b|deep bass|clean bass", "sbass", {}, {{"sat", {{"d1", N(10)}, {"d2", N(0)}, {"d3", N(0)}, {"mix", N(100)}}}},
       "A pure sine has only the fundamental, so it fills 30 to 60 Hz cleanly; a little saturation adds harmonics so it is heard on small speakers too."},
      {"b808", "808", "\\b808\\b|trap bass", "sbass", {{"drv", N(25)}, {"rel", N(.5)}}, {{"sat", {{"d1", N(20)}, {"d2", N(15)}, {"d3", N(5)}, {"mix", N(100)}}}, {"clip", {{"gain", N(3)}, {"ceil", N(-1)}, {"mix", N(100)}}}},
       "A long sine tail with drive, saturation and a clipper, so it is audible on phones as well as felt in the club."},
      {"supersaw", "Supersaw lead", "supersaw|super saw|trance lead|festival lead|big lead", "wtab", {{"pos", saw}, {"uni", N(5)}, {"det", N(22)}, {"width", N(100)}, {"cut", N(7000)}, {"res", N(1)}, {"a", N(.005)}, {"d", N(.3)}, {"s", N(.8)}, {"r", N(.3)}, {"gain", N(.4)}},
       {{"chorus", {{"mix", N(30)}}}, {"hall", {{"decay", N(2.2)}, {"mix", N(18)}}}, {"tdelay", {{"mix", N(15)}}}}, "Five saws spread 22 cents and fully wide make the classic wall of saw; chorus, a 2 s hall and a delay give it size without mud."},
      {"pluck", "Pluck", "\\bpluck", "pluck", {{"cutoff", N(3500)}, {"res", N(4)}, {"a", N(.002)}, {"d", N(.2)}, {"s", N(0)}, {"r", N(.25)}}, {{"delay", {{"mix", N(20)}}}, {"reverb", {{"mix", N(20)}}}},
       "No sustain and a 0.2 s decay make a short pluck; resonance at the cutoff gives the snap; a delay fills the gaps between notes."},
      {"acid", "Acid line", "\\bacid|303", "acid", {{"cut", N(450)}, {"res", N(21)}, {"env", N(78)}, {"acc", N(70)}}, {{"drive", {{"drive", N(25)}}}, {"delay", {{"mix", N(15)}}}}, "A resonant filter with a strong envelope and accents squelches on every note: the 303 sound."},
      {"lofikeys", "Lo-fi keys", "lo.?fi (keys|piano|rhodes|ep)|dusty keys", "keys", {}, {{"crush", {{"bits", N(12)}, {"mix", N(30)}}}, {"chorus", {{"rate", N(.5)}, {"depth", N(35)}, {"mix", N(20)}}}, {"filter", {{"freq", N(4500)}, {"q", N(.7)}}}},
       "Bit reduction adds grit, a slow chorus wobbles like old tape, and the low-pass at 4.5 kHz takes the shine off."},
      {"stab", "House stab", "\\bstab|organ", "square", {{"cutoff", N(2200)}, {"res", N(3)}, {"a", N(.003)}, {"d", N(.15)}, {"s", N(0)}, {"r", N(.1)}}, {{"reverb", {{"mix", N(25)}}}}, "A 0.15 s decay with no sustain makes a stab: play short minor 7th chords on the off-beats."},
      {"bell", "Bell", "\\bbell|chime|glass", "pluck", {{"wave", vStr("triangle")}, {"cutoff", N(8000)}, {"res", N(1)}, {"a", N(.001)}, {"d", N(1.2)}, {"s", N(0)}, {"r", N(1.2)}}, {{"hall", {{"decay", N(3)}, {"mix", N(30)}}}},
       "A bright triangle with a long 1.2 s decay and no sustain rings like a bell; the hall gives it a room."}};
  return S;
}
const Sound* findSound(const std::string& text) {
  const std::string s = lowerText(text);
  for (auto& x : sounds()) if (s == x.id) return &x;
  for (auto& x : sounds()) if (rx(s, x.words)) return &x;
  return nullptr;
}
std::string makeSound(Studio& st, Memory& mem, const Sound& R, int t, bool fxOnly) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  Edit e(s->value());
  const bool made = t < 0;
  if (made) t = e.addInstrument(R.inst, freeName(e, R.name));
  else if (e.kind(t) != "inst" && !fxOnly) return e.name(t) + " is not an instrument track.";
  else if (!fxOnly) { const dev::DeviceDef* d = dev::Catalog::get().inst(R.inst); if (d) e.set(t, "inst", dev::newInst(*d)); }
  if (t < 0) return "That instrument is not available.";
  if (!fxOnly) {
    Value in = e.tracks[(size_t)t].get("inst");
    for (auto& [k, v] : R.p) in = put(in, k, v);
    e.set(t, "inst", in);
  }
  std::vector<std::string> fx;
  for (auto& f : R.fx) {
    const std::string id = e.addFx(t, f.type, "", f.p);
    if (id.empty()) continue;
    if (f.hp > 0) e.setBand(t, id, 0, {{"on", vBool(true)}, {"f", vNum(f.hp)}});
    fx.push_back(dev::Catalog::get().fx(f.type)->name);
  }
  const std::string name = e.name(t);
  mem.kind = "sound";
  st.commit(e.build(), R.name);
  if (st.ai.bridge.selectTrack) st.ai.bridge.selectTrack(t);
  st.did(R.name, R.why);
  const std::string low = std::string(R.name) == "808" ? "808" : lowerText(R.name);
  if (fxOnly) return "Added the " + low + " effects to " + name + ": " + joinText(fx) + "." + st.why();
  return "Made " + std::string(low.back() == 's' ? "" : rx(low, "^[aeio8]") ? "an " : "a ") + low + " on " + (made ? "a new track “" + name + "”" : name) + (fx.empty() ? "" : " with " + joinText(fx)) + ". Play a few notes; every knob is yours to change." + st.why();
}

// ==================================================================================================== short answers and the sentences
std::string faq(const std::string& s) {
  static const std::pair<const char*, const char*> all[] = {
      {"\\bgain.?stag|headroom\\b", "Gain staging sets levels so every stage has room: tracks peaking around -12 to -6 dBFS, the mix near -6 dBFS before the master chain. Fortuan does not clip inside a track, but compressors, saturation and the limiter react to level. “Check my mix” shows where you are."},
      {"\\bmaster(ing|ed)?\\b|\\blufs\\b|\\bloud(ness)?\\b|true.?peak|\\bdbtp\\b", "A master chain corrects the tone (at most 2 dB), glues with 2:1 compression at 30 ms attack for 1 to 2 dB, keeps the lows mono under 120 Hz, then a true-peak limiter sets the loudness. Usual targets, integrated: club -8 LUFS, pop and rock -9, hip-hop -8, drum and bass -7, R&B -10, lo-fi -12, acoustic -16, streaming -14 at -1 dBTP (services turn louder masters down)."},
      {"\\bmud(dy)?\\b|\\bmask|\\bclash|\\bfight|\\bcarv|\\beq\\b|\\bclarity\\b|\\bmake room\\b", "Two sounds with their main energy in the same band at a similar level hide each other, most often 120 to 500 Hz (pads, chords and keys against bass) and 1 to 5 kHz (chords against lead or vocal). Cut rather than boost: low cuts by part (pad 150 Hz, chords 120 Hz, hats 350 Hz), then a 2 to 5 dB dip on the less important track. “What clashes?” lists the pairs."},
      {"\\bbalanc|\\bstatic mix|\\brough mix|\\bfader", "A static balance starts from one anchor (the kick in club music, the vocal in songs) and places the rest under it: snare and bass about 2 LU under the kick, lead 5, chords and keys 8, hats 9, pads 11, effects 14."},
      {"\\bdrum|\\bbeat\\b|\\bgroove|\\bswing\\b", "Grooves here are 16 steps per bar with swing (50 % straight, 66 % triplet): house has the kick on every beat with off-beat open hats at 56 %, trap is half-time with the clap on beat 3 and fast hat rolls, drum and bass has the kick on 1 and the and of 3 with snares on 2 and 4. Say for example “write drill drums, 8 bars”."},
      {"\\bpad\\b|\\breese\\b|\\b808\\b|\\bsupersaw|\\bpluck\\b|\\bsound design|\\brecipe", "Sound recipes build a patch with its effects: warm pad, dark pad, strings, reese, wobble, sub, 808, supersaw, pluck, stab, acid, lo-fi keys, bell. Say “make a reese bass”; with teaching on, each one says how it is built."}};
  for (auto& [p, t] : all) if (rx(s, p)) return t;
  return "";
}
std::string diatonic(const KeyIn& k) {
  static const int st[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};
  static const char *q[2][7] = {{"", "m", "m", "", "", "m", "dim"}, {"m", "dim", "", "m", "m", "", ""}}, *rn[2][7] = {{"I", "ii", "iii", "IV", "V", "vi", "vii°"}, {"i", "ii°", "III", "iv", "v", "VI", "VII"}};
  const int mi = k.minor == 1;
  std::vector<std::string> l;
  for (int i = 0; i < 7; ++i) l.push_back(std::string(rn[mi][i]) + " " + kNote[(k.root + st[mi][i]) % 12] + q[mi][i]);
  const std::string name = std::string(kNote[k.root]) + (mi ? " minor" : " major");
  return "Chords in " + name + ": " + joinText(l) + ". " + (mi ? "Common moves: i VI III VII, i VII VI VII, i iv VI v." : "Common moves: I V vi IV, I vi IV V, ii V I, vi IV I V.") + " Say “chords in " + name + " for 8 bars” and I write them.";
}
std::string listSets(const std::string& find) {
  std::string out, words = trimText(rxErase(lowerText(find), "\\b(list|show|which|what|chords?|sets?|are|there|for|me|the|all|do|you|have|of|kinds?|any)\\b"));
  for (int g = 0; g < mw::libGroupCount(); ++g) {
    std::vector<std::string> names;
    for (int k = 0; k < mw::libCount(); ++k) if (mw::libSet(k).group == g && (words.empty() || lowerText(mw::libSet(k).name + " " + mw::libGroup(g).name).find(words) != std::string::npos)) names.push_back(mw::libSet(k).name);
    if (!names.empty()) out += (out.empty() ? "" : "\n") + std::string(mw::libGroup(g).name) + ": " + joinText(names);
  }
  return out.empty() && !words.empty() ? listSets("") : "Chord sets\n" + out + "\nSay for example “Neo-soul chords for 8 bars”.";
}
std::string roleIn(const std::string& s) {
  if (rx(s, "\\bbass ?line|\\bwrite (a |the )?bass\\b|\\bbass melody")) return "bassl";
  if (rx(s, "\\barp(eggio|eggiate|s)?\\b") && !rx(s, "\\bchords\\b(?! *$)")) return "arp";
  if (rx(s, "\\bhook|\\btopline")) return "hook";
  if (rx(s, "\\bpluck") && rx(s, "\\bmelod|\\bline\\b|over")) return "pluck";
  return rx(s, "\\bmelod|\\btune\\b|\\briff\\b|\\bcounter|\\blead (line|melody)\\b") ? "lead" : "";
}
std::string setTeach(Studio& st, bool on) {
  st.ai.frame.prefs.set("assistant.teach", Json(on));
  return on ? "Teaching mode on: after every change I say why, with the numbers. Say “teaching off” to stop." : "Teaching mode off.";
}

std::string rule(Studio& st, Memory& mem, const std::string& text) {
  const std::string s = rxErase(trimText(lowerText(text)), "[.!]+$");
  if (rx(s, "^(teach me|teaching( mode)?( on)?|explain as you go)$|\\bturn (on )?teach")) return setTeach(st, s != "teach me" || !st.teaching());
  if (rx(s, "^(teaching( mode)? off|stop teaching|turn off teaching|no explanations?)$")) return setTeach(st, false);
  if (!st.lastWhy.empty() && rx(s, "^(explain( that| it)?|why did you.*|what did you (do|change).*|tell me why)\\??$")) {
    std::string out;
    for (auto& [w, y] : st.lastWhy) out += (out.empty() ? "" : "\n") + w + (y.empty() ? "" : ": " + y);
    return out;
  }
  if (!st.song()) return "";
  if (rx(s, "\\b(what|which)\\s+key\\b") && !rx(s, "chords?\\b")) {
    const std::vector<GNote> all = tuned(Edit(st.song()->value()));
    const size_t n = st.song()->chords().size();
    if (all.size() < 8) return "There are too few notes to tell a key yet.";
    return "The notes of the song fit " + matchKey(all).name() + " best." + (n ? " The chord lane has " + std::to_string(n) + (n == 1 ? " chord." : " chords.") : "");
  }
  if (rx(s, "\\bchord sets?\\b") && rx(s, "\\b(list|show|which|what|any|have|all)\\b")) return listSets(s);
  if (isQuestion(s)) {
    const KeyIn k = keyIn([&] { RxGroups m; std::string x = s; return rx(s, "\\b(?:with|for|of|to|in)\\s+([a-g]\\s*(?:#|b|sharp|flat)?\\s*(?:major|minor|maj|min)\\b)", m) ? "in " + m[1] : x; }());
    if (k.root >= 0 && rx(s, "\\bchords?\\b|progression|harmon|\\bkey\\b|scale")) return diatonic(k);
    return st.ai.assistant.hasKey() ? "" : faq(s);
  }
  const bool music = rx(s, "\\bchords?\\b|progression|\\bharmon|melod|bass ?line|\\barp(eggio)?s?\\b|\\bhook\\b|\\briff\\b|\\btopline");
  // another take of what was written last
  if (!mem.kind.empty() && mem.kind != "sound" && st.lastSkill == "write" && rx(s, "^(another|again|try again|try another|one more|different|something else|next|redo|new one)\\b|^(another|different|new) (one|version|take|melody|progression|variation|beat|groove)\\b")) {
    if (mem.kind == "drums") { ++mem.d.seed; return "Another one. " + writeDrums(st, mem, mem.d); }
    if (mem.kind == "chords") { ++mem.c.seed; if (mem.c.pads.size() && mem.c.words.empty()) mem.c.pads.clear(); return "Another one. " + writeChords(st, mem, mem.c); }
    ++mem.m.seed;
    return "Another one. " + writeMelody(st, mem, mem.m);
  }
  const int bars = intIn(s, "(\\d+)\\s*bars?(?!\\s*(?:per|each|a))");
  if (!music && !rx(s, "\\bdrum ?bus|drum (eq|mix)") && rx(s, "\\bdrums?\\b|\\bbeat\\b|\\bgroove\\b|drum pattern|\\brhythm\\b") && rx(s, "\\b(write|make|program|give|add|create|build|new|another|some|a)\\b")) {
    DrumAsk q;
    q.genre = s;
    q.bars = bars;
    q.bar = intIn(s, "\\b(?:from|at) bar\\s*(\\d+)");
    q.swing = intIn(s, "(\\d{2})\\s*%?\\s*swing");
    if (!q.swing) q.swing = intIn(s, "swing\\s*(\\d{2})");
    q.fills = !rx(s, "\\bno fills?\\b|without fills?");
    q.human = !rx(s, "\\b(straight|robotic|quantized|no humani[sz]e)\\b");
    return writeDrums(st, mem, q);
  }
  if (music) {
    const std::string role = roleIn(s);
    const bool over = !role.empty() && rx(s, "\\b(over|on|to|with|follow\\w*|fits?|under)\\s+(the|these|this|my|those|our)?\\s*(chords?|progression|harmony)\\b");
    const bool chords = !over && rx(s, "\\bchords?\\b|\\bprogression|\\bharmon");
    const KeyIn k = keyIn(s);
    std::string out;
    if (chords) {
      ChordAsk q;
      q.words = s;
      q.set = rxErase(s, "\\b(with|and) (a )?bass( ?line)?\\b");
      q.pads = padsIn(s);
      q.rich = rx(s, "\\brich|jazz|7th|seventh|9th|lush|fancy|colou?r");
      q.bass = role.empty() && rx(s, "\\bwith (a )?bass|\\band bass\\b|\\broot");
      q.bars = bars;
      q.root = k.root;
      q.minor = k.minor;
      RxGroups m;
      if (rx(s, "(\\d+|one|two|four|half)\\s*(bars?|beats?)?\\s*(?:a )?(?:per|each|a)\\s*chord", m)) {
        const double n = m[1] == "one" ? 1 : m[1] == "two" ? 2 : m[1] == "four" ? 4 : m[1] == "half" ? .5 : std::atof(m[1].c_str());
        q.perChord = m[2].rfind("beat", 0) == 0 ? n / 4 : n;
      } else if (rx(s, "\\bslow\\b|ballad|half.?time")) q.perChord = 2;
      else if (rx(s, "\\bfast\\b|double")) q.perChord = .5;
      out = writeChords(st, mem, q);
      if (role.empty() || mem.kind != "chords") return out;
      out += " ";
    }
    if (role.empty()) return "";
    MelAsk q;
    q.role = role;
    q.bars = bars;
    q.root = k.root;
    q.minor = k.minor;
    q.density = rx(s, "\\bsparse|simple|few|calm") ? 30 : rx(s, "\\bbusy|dense|fast|lots") ? 85 : 0;
    // over the chords written last: the same bars
    if (over || chords) if (const Edit e(st.song()->value()); byId(e, mem.chordClip).t >= 0) {
      const Value c = clipOf(e, byId(e, mem.chordClip));
      q.bar = barOf(startOf(c));
      if (!q.bars) q.bars = std::max(1, (int)std::lround(numOf(c.get("len")) / 4));
    }
    return out + writeMelody(st, mem, q);
  }
  if (rx(s, "\\b(recipes?|sound design)\\b")) {
    std::vector<std::string> l;
    for (auto& x : sounds()) l.push_back(x.name);
    return "Sound recipes: " + joinText(l) + ". Say for example “make a warm pad” or “give me a reese bass”.";
  }
  if (const Sound* R = findSound(s); R && !rx(s, "\\b(eq|level|loud|quiet|louder|volume|pan|mute|solo|compress|sidechain|duck|glue|reverb|delay)\\b"))
    if (rx(s, "\\b(make|give|create|build|design|want|need|add|a |an |turn)\\b") || std::count(s.begin(), s.end(), ' ') < 3) {
      const bool sel = rx(s, "\\b(this|selected|my)\\b") && st.selectedTrack() >= 0;
      return makeSound(st, mem, *R, sel ? st.selectedTrack() : -1, sel && rx(s, "\\beffects?"));
    }
  return "";
}

}  // namespace

void addWriteSkills(Studio& st) {
  Studio* S = &st;
  auto mem = std::make_shared<Memory>();
  Skill s;
  s.id = "write";
  s.title = "Writing music";
  s.menu = {{"Write", "Chords", "Chords in A minor for 8 bars"}, {"Write", "Chords", "Neo-soul chords for 8 bars"}, {"Write", "Chords", "Rich chords in A minor for 8 bars"}, {"Write", "Chords", "Chords 1 6 4 5 for 8 bars"},
            {"Write", "Chords", "Strummed chords for 8 bars"}, {"Write", "Chords", "Pad chords for 8 bars, 2 bars per chord"}, {"Write", "Chords", "Chords with bass for 8 bars"}, {"Write", "Chords", "List the chord sets"}, {"Write", "Chords", "What key is this in?"},
            {"Write", "Melody", "Melody over the chords"}, {"Write", "Melody", "Sparse melody over the chords"}, {"Write", "Melody", "Hook over the chords"}, {"Write", "Melody", "Pluck melody over the chords"}, {"Write", "Melody", "Arp over the chords"},
            {"Write", "Bass", "Bass line over the chords"}};
  for (auto& g : grooves()) s.menu.push_back({"Write", "Drums", std::string("Write ") + (g.id == std::string("dnb") ? "drum and bass" : lowerText(g.name)) + " drums"});
  for (auto& x : sounds()) {
    const std::string n = x.id == std::string("b808") ? "808" : lowerText(x.name);
    s.menu.push_back({"Sound", "Recipes", (n.back() == 's' && n.size() > 4 ? "Make " : rx(n, "^[aeio8]") ? "Make an " : "Make a ") + n});
  }
  s.local = [S, mem](const std::string& t) { return rule(*S, *mem, t); };
  s.sys = [S] {
    std::string t = "Writing: write_drums, write_chords (from the chord sets; also writes the chord lane) and write_melody (follows the chord lane) make a new clip, or fill the clip open in the piano roll. sound_recipe builds a patch with its effects. Prefer them to single notes.";
    if (S->teaching()) t += " Teaching mode: after your edits explain in two or three plain sentences why each change helps, with the numbers, and what to listen for.";
    return t;
  };
  s.tools = {
      {"write_drums", "Program a drum groove on a kit track (the selected one when its bars are free, else another or a new one). genre: house, deephouse, techno, trance, hardstyle, trap, drill, boombap, lofi, dnb, jungle, dubstep, garage, reggaeton, afrobeats, amapiano, pop, funk, jersey.",
       toolSchema({{"genre", "string", ""}, {"bars", "number", "1..32, default the loop or 8"}, {"start_bar", "number", ""}, {"track", "string", ""}, {"swing", "number", "50..75"}, {"fills", "boolean", "default true"}, {"humanize", "boolean", "default true"}, {"seed", "number", "another take"}}),
       [S, mem](const Json& in) {
         DrumAsk q;
         q.genre = in.get("genre");
         const auto t = S->trackArgs(in, "track");
         if (!in.get("track").empty() && t.empty()) return std::string("No such track.");
         if (!t.empty()) q.track = t[0];
         q.bars = (int)in.getNum("bars", 0);
         q.bar = (int)in.getNum("start_bar", 0);
         q.swing = (int)in.getNum("swing", 0);
         q.fills = argOn(in, "fills", true);
         q.human = argOn(in, "humanize", true);
         q.seed = std::max(1, (int)in.getNum("seed", 1));
         return writeDrums(*S, *mem, q);
       }},
      {"list_chord_sets", "The built-in chord sets by family; find filters by words.", toolSchema({{"find", "string", ""}}), [](const Json& in) { return listSets(in.get("find")); }},
      {"write_chords", "Write a voice-led chord progression from a chord set and, by default, the chord lane of the same bars. pads = pad numbers of row 1 in order, e.g. [1,5,6,4]; rich = row 2 (7ths, 9ths); key transposes the set.",
       toolSchema({{"set", "string", "chord set name or style word"}, {"pads", "numbers", ""}, {"rich", "boolean", ""}, {"key", "string", "e.g. A minor"}, {"bars", "number", ""}, {"bars_per_chord", "number", ""}, {"start_bar", "number", ""}, {"track", "string", ""},
                   {"style", "string", "block, stab, strum, arp, pad, pulse"}, {"bass", "boolean", "add the roots an octave down"}, {"chord_lane", "boolean", "default true"}, {"seed", "number", ""}}),
       [S, mem](const Json& in) {
         ChordAsk q;
         q.set = in.get("set");
         if (const Json* p = in.find("pads")) for (auto& x : p->a) q.pads.push_back((int)x.num());
         q.rich = argOn(in, "rich");
         const KeyIn k = keyIn("in " + in.get("key"));
         q.root = k.root;
         q.minor = k.minor;
         q.bars = (int)in.getNum("bars", 0);
         q.perChord = in.getNum("bars_per_chord", 1);
         q.bar = (int)in.getNum("start_bar", 0);
         const auto t = S->trackArgs(in, "track");
         if (!in.get("track").empty() && t.empty()) return std::string("No such track.");
         if (!t.empty()) q.track = t[0];
         q.style = in.get("style");
         q.bass = argOn(in, "bass");
         q.lane = argOn(in, "chord_lane", true);
         q.seed = std::max(1, (int)in.getNum("seed", 1));
         return writeChords(*S, *mem, q);
       }},
      {"write_melody", "Write a melody over the chord lane (write_chords first). role: lead, hook, pluck, arp, bassl (bass line).",
       toolSchema({{"role", "string", ""}, {"key", "string", "default from the chords"}, {"bars", "number", ""}, {"start_bar", "number", ""}, {"track", "string", ""}, {"density", "number", "10..100"}, {"seed", "number", ""}}),
       [S, mem](const Json& in) {
         MelAsk q;
         q.role = in.get("role", "lead");
         const KeyIn k = keyIn("in " + in.get("key"));
         q.root = k.root;
         q.minor = k.minor;
         q.bars = (int)in.getNum("bars", 0);
         q.bar = (int)in.getNum("start_bar", 0);
         const auto t = S->trackArgs(in, "track");
         if (!in.get("track").empty() && t.empty()) return std::string("No such track.");
         if (!t.empty()) q.track = t[0];
         q.density = (int)in.getNum("density", 0);
         q.seed = std::max(1, (int)in.getNum("seed", 1));
         return writeMelody(*S, *mem, q);
       }},
      {"sound_recipe", "Build a sound from a recipe: warmpad, darkpad, strings, reese, wobble, sub, b808, supersaw, pluck, stab, acid, lofikeys, bell. A new track by default; with track that track gets the sound; fx_only adds only the effects.",
       toolSchema({{"recipe", "string", ""}, {"track", "string", ""}, {"fx_only", "boolean", ""}}, {"recipe"}),
       [S, mem](const Json& in) {
         const Sound* R = findSound(in.get("recipe"));
         if (!R) return std::string("Unknown recipe.");
         const auto t = S->trackArgs(in, "track");
         if (!in.get("track").empty() && t.empty()) return std::string("No such track.");
         return makeSound(*S, *mem, *R, t.empty() ? -1 : Edit(S->song()->value()).track(t[0]), !t.empty() && argOn(in, "fx_only"));
       }},
      {"set_teaching", "Teaching mode: explain every change with its reason.", toolSchema({{"on", "boolean", ""}}, {"on"}), [S](const Json& in) { return setTeach(*S, argOn(in, "on")); }}};
  st.ai.skills.add(std::move(s));
}

}  // namespace fn::ai
