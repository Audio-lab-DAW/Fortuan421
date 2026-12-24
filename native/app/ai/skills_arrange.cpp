// Fortuan Native: the assistant's arranging skills (studio.h): transitions into a bar, a bass line locked to the kick, B versions
// of a clip, shared spaces, and a whole arrangement from a loop. All of them read the notes, the tempo and the chords that are in
// the song and write notes, automation lines, returns and sends; nothing is rendered or measured.
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <set>

#include "ai/ai.h"
#include "ai/rx.h"
#include "ai/moves.h"
#include "ai/studio.h"
#include "devices/catalog.h"
#include "edits.h"
#include "scene.h"
#include "song/song.h"

namespace fn::ai {
namespace {

using fm::key;
constexpr double kEps = 1e-6;
double beatOfBar(int bar) { return (bar - 1) * 4.0; }
int barOf(double beat) { return (int)std::lround(std::floor(beat / 4 + kEps)) + 1; }
bool hasNotes(const Value& c) { return c.get("notes").isArr() && c.get("notes").size() > 0; }
bool muted(const Value& c) { return fm::scene::truthy(c.get("mute")); }
double startOf(const Value& c) { return numOf(c.get("start")); }
double endOf(const Value& c) { return startOf(c) + numOf(c.get("len")); }
Value put(const Value& o, const char* k, Value v) { return fm::objWith(o, key(k), std::move(v)); }
std::string plural(size_t n, const char* word) { return std::to_string(n) + " " + word + (n == 1 ? "" : "s"); }

// the loop of the transport, in beats (b = 0: none)
std::pair<double, double> loopOf(const Edit& e) {
  const Value l = e.top("loopRange");
  const double a = numOf(l.get("a")), b = numOf(l.get("b"));
  return b > a ? std::pair{a, b} : std::pair{0.0, 0.0};
}
Value withNotes(const Value& clip, std::vector<GNote> ns) {  // the clip's notes replaced (positions inside the clip's own time)
  std::stable_sort(ns.begin(), ns.end(), [](const GNote& a, const GNote& b) { return a.s != b.s ? a.s < b.s : a.p < b.p; });
  std::vector<Value> v;
  for (auto& n : ns) v.push_back(noteValue(n));
  return put(clip, "notes", fm::makeArr(std::move(v)));
}
Value addNotes(const Value& clip, const std::vector<GNote>& ns) {  // in song beats, next to the notes that are there
  const double off = numOf(clip.get("off")) - startOf(clip);
  std::vector<Value> v = listOf(clip.get("notes"));
  for (auto n : ns) { n.s += off; v.push_back(noteValue(n)); }
  std::stable_sort(v.begin(), v.end(), [](const Value& a, const Value& b) { return numOf(a.get("s")) < numOf(b.get("s")); });
  return put(clip, "notes", fm::makeArr(std::move(v)));
}
Value dropNotes(const Value& clip, const std::function<bool(double songBeat, int pitch)>& gone) {
  const double at = startOf(clip) - numOf(clip.get("off"));
  std::vector<Value> v;
  for (auto& n : listOf(clip.get("notes"))) if (!gone(numOf(n.get("s")) + at, (int)numOf(n.get("p"), 60))) v.push_back(n);
  return put(clip, "notes", fm::makeArr(std::move(v)));
}
bool freeAt(const Edit& e, int t, double a, double b) {
  for (auto& c : listOf(e.tracks[(size_t)t].get("clips"))) if (startOf(c) < b - kEps && endOf(c) > a + kEps) return false;
  return true;
}
bool sounding(const Value& t, double a, double b) {
  for (auto& c : listOf(t.get("clips"))) if (!muted(c) && startOf(c) < b - kEps && endOf(c) > a + kEps) return true;
  return false;
}
bool isSource(const Value& t) { const std::string k = textOf(t.get("kind")); return k != "return" && k != "group"; }

// a filter that moves between two cutoffs from beat a to b and is wide open everywhere else
void sweep(Edit& e, int t, double a, double b, double from, double to) {
  const dev::DeviceDef* d = dev::Catalog::get().fx("filter2");
  const dev::ParamDef* f = d ? d->param("freq") : nullptr;
  if (!f) return;
  std::string id;
  for (auto& x : listOf(e.tracks[(size_t)t].get("fx"))) if (textOf(x.get("type")) == "filter2" && numOf(x.get("ai")) == 1) id = textOf(x.get("id"));
  if (id.empty()) {
    id = e.addFx(t, "filter2", "", {{"freq", vNum(20000)}, {"res", vNum(10)}, {"mode", vStr("lp")}});
    if (id.empty()) return;
    e.editFx(t, id, [](Value& x) { x = put(x, "ai", vNum(1)); });
  }
  e.line("f:" + e.id(t) + ":" + id + ":freq", e.name(t) + ": Filter Freq", a, b, {{a + .01, f->toNorm(from)}, {b - .02, f->toNorm(to)}}, f->toNorm(20000));
}
const char* kMusic = "^(pad|chords|keys|lead|pluck|synth|vocal|audio|bass|sub)$";

int drumTrack(const Studio& st, const Edit& e) {
  const int sel = st.selectedTrack();
  if (sel >= 0 && isKit(e.tracks[(size_t)sel])) return sel;
  for (int i = 0; i < (int)e.tracks.size(); ++i) if (isKit(e.tracks[(size_t)i])) return i;
  for (int i = 0; i < (int)e.tracks.size(); ++i) if (roleOf(e.tracks[(size_t)i]) == "drums" && e.kind(i) == "inst") return i;
  return -1;
}

// ==================================================================================================== transitions
struct TrAsk {
  int bar = 0, bars = 1, variants = 3;
  std::vector<std::string> parts;
  double gap = 0, fill = 0, tape = 0;
};
const std::pair<const char*, const char*> kParts[] = {
    {"fill", "\\bfills?\\b|roll|drum break"}, {"crash", "\\bcrash|cymbal"}, {"reverse", "\\breverse|rev tail"}, {"riser", "\\brisers?|build.?up"},
    {"sweep", "\\bsweep|filter|low.?pass|high.?pass"}, {"tape", "\\btape.?stops?|vinyl stop|slow.?down"},
    {"gap", "\\bsilence|\\bgap|drop.?out|\\bstop\\b|\\bcut out|\\bbreath"}, {"impact", "\\bimpact|boom|hit\\b"}};

// one part of a transition into beat X, style 0..2; returns what it did ("" + skip = why not)
std::string trPart(Studio& st, Edit& e, const std::string& part, double X, int style, const TrAsk& q, const std::string& hint, std::string& skip) {
  const int bar = barOf(X);
  if (part == "fill" || part == "crash") {
    const int t = drumTrack(st, e);
    if (t < 0) { skip = "no drum kit track"; return ""; }
    const Value T = e.tracks[(size_t)t];
    if (part == "crash") {  // the crash belongs to the new part: into the clip that plays on the downbeat, else into a clip of its own
      const int p = padOf(T, "cr");
      bool done = false;
      e.editClips(t, [&](std::vector<Value>& cs) {
        for (auto& c : cs) if (!done && c.get("notes").isArr() && !muted(c) && startOf(c) <= X + kEps && endOf(c) > X + kEps) { c = addNotes(c, {{X, 1, p, .9}}); done = true; }
      });
      if (done) return "crash";
      if (!freeAt(e, t, X, X + 4)) { skip = "no room for a crash on bar " + std::to_string(bar); return ""; }
      e.addClip(t, X, 4, "Crash", {{0, 1, p, .9}});
      return "crash in its own clip";
    }
    const char* names[] = {"snare roll", "tom run", "stutter"};
    const double want = std::clamp(q.fill > 0 ? q.fill : style == 1 ? 4. : 2., .5, 8.);
    double span = 0;
    e.editClips(t, [&](std::vector<Value>& cs) {
      for (auto& c : cs) {
        if (span > 0 || !c.get("notes").isArr() || muted(c) || startOf(c) > X - 1 + kEps || endOf(c) < X - kEps) continue;
        const double f0 = std::max(startOf(c), X - want);
        span = X - f0;
        const std::set<int> own = {padOf(T, "s"), padOf(T, "c"), padOf(T, "o"), padOf(T, "t1"), padOf(T, "t2"), padOf(T, "t3")};
        std::set<int> kicks;
        for (auto& n : notesOf(c)) if (n.p == padOf(T, "k")) kicks.insert((int)std::lround(n.s * 4));
        c = dropNotes(c, [&](double s, int p) { return s >= f0 - kEps && s < X - kEps && own.count(p); });
        std::vector<GNote> add;
        const int n16 = (int)std::lround(span * 4);
        for (int i = 0; i < n16; ++i) {
          const double s = f0 + i * .25, u = i / std::max(1., n16 - 1.), v = .45 + .5 * u;
          if (style == 0) add.push_back({s, .2, padOf(T, "s"), v});
          else if (style == 1) add.push_back({s, .2, padOf(T, u < .34 ? "t1" : u < .67 ? "t2" : "t3"), v});
          else {
            if (i % 2 == 0) add.push_back({s, .12, padOf(T, "s"), v});
            if (i >= n16 - 4) add.push_back({s + .125, .1, padOf(T, "s"), v * .8});
            if (i % 4 == 0 && !kicks.count((int)std::lround(s * 4))) add.push_back({s, .2, padOf(T, "k"), .8});
          }
        }
        c = addNotes(c, add);
      }
    });
    if (span <= 0) { skip = "no drum clip under bar " + std::to_string(bar - 1); return ""; }
    return std::string(names[style]) + " (" + (span == 4 ? "1 bar" : fmtNum(span) + (span == 1 ? " beat" : " beats")) + ")";
  }
  if (part == "impact") { fxHit(e, "impact", X, 4, hint); return "impact"; }
  if (part == "reverse" || part == "riser") {
    const double len = std::min(X, std::max(1, q.bars) * 4.);
    fxHit(e, part.c_str(), X - len, len, hint);
    return part == "riser" ? "riser" : "reverse tail";
  }
  if (part == "sweep") {
    const double L = std::min(X, std::max(1, q.bars) * 4.);
    const bool down = style == 1;
    int n = 0;
    for (int i = 0; i < (int)e.tracks.size(); ++i)
      if (isSource(e.tracks[(size_t)i]) && rx(roleOf(e.tracks[(size_t)i]), kMusic) && sounding(e.tracks[(size_t)i], X - L, X)) { sweep(e, i, X - L, X, down ? 20000 : 250, down ? 300 : 12000); ++n; }
    if (!n) { skip = "no clips under the sweep"; return ""; }
    return std::string("filter ") + (down ? "closing" : "opening") + " over " + plural((size_t)q.bars, "bar");
  }
  // tape stop and gap: every sounding track fades or stops, and is back on the downbeat
  const bool tape = part == "tape";
  const double len = tape ? std::clamp(q.tape > 0 ? q.tape : (const double[]){1.5, 1, 2}[style], .5, 4.) : std::clamp(q.gap > 0 ? q.gap : (const double[]){1, .5, 2}[style], .25, 4.);
  int n = 0;
  for (int i = 0; i < (int)e.tracks.size(); ++i) {
    const Value T = e.tracks[(size_t)i];
    if (!isSource(T) || roleOf(T) == "fx" || !sounding(T, X - len, X)) continue;
    const std::string pid = "t:" + e.id(i) + ":vol";
    const double own = faderPos(numOf(T.get("vol"), .8)), v0 = e.lineAt(pid, X - len, own);
    using Pts = std::vector<std::pair<double, double>>;
    n += e.line(pid, e.name(i) + ": Volume", X - len, X, tape ? Pts{{X - len * .65, v0 * .85}, {X - .03, 0}} : Pts{{X - len + .02, 0}, {X - .02, 0}}, own);
    if (tape && rx(roleOf(T), kMusic)) sweep(e, i, X - len, X, 20000, 200);
  }
  if (!n) { skip = "nothing plays there"; return ""; }
  return (tape ? "tape-stop style fade (" : "silence (") + fmtNum(len) + (len == 1 ? " beat)" : " beats)");
}

std::string transitions(Studio& st, TrAsk q) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  const Edit base(s->value());
  if (q.bar < 2) { const auto [a, b] = loopOf(base); q.bar = b > a ? std::max(2, barOf(b)) : 9; }
  const double X = beatOfBar(q.bar);
  static const std::vector<std::string> combos[] = {{"fill", "crash", "reverse"}, {"sweep", "gap"}, {"tape", "impact"}};
  static const char* names[] = {"Fill, crash and reverse tail", "Filter sweep and silence", "Tape stop and impact"};
  VariantSet set;
  set.kind = "transitions";
  set.title = "Transition into bar " + std::to_string(q.bar);
  set.off = s->value();
  const std::string hint = "t" + fm::edits::newId();
  std::vector<std::string> skips;
  for (int i = 0; i < std::clamp(q.variants, 1, 3); ++i) {
    Edit e = base;
    std::vector<std::string> what;
    for (auto& p : q.parts.empty() ? combos[i] : q.parts) {
      std::string skip;
      const std::string w = trPart(st, e, p, X, i, q, hint, skip);
      if (!w.empty()) what.push_back(w);
      else if (!skip.empty() && !std::count(skips.begin(), skips.end(), skip)) skips.push_back(skip);
    }
    if (what.empty()) continue;
    set.v.push_back({q.parts.empty() ? names[i] : i ? std::string("Version ") + (char)('A' + i) : "As asked", joinText(what), "", e.build()});
  }
  if (set.v.empty()) return "Nothing to do at bar " + std::to_string(q.bar) + ": " + joinText(skips) + ". Put a drum clip or other clips before it first.";
  st.did(set.title, "A transition marks a new part: energy drops or rises in the last one or two bars, then the new part lands at full level on the downbeat.");
  return st.make(std::move(set), "Everything is back at full level on the downbeat of bar " + std::to_string(q.bar) + "." + (skips.empty() ? "" : " Skipped: " + joinText(skips) + "."));
}

// ==================================================================================================== bass locked to the kick
std::vector<double> kickHits(const Edit& e, double a, double b) {
  std::set<int> on;  // thousandths of a beat
  for (auto& t : e.tracks) {
    if (!isSource(t)) continue;
    const bool kick = roleOf(t) == "kick";
    if (!kick && !isKit(t)) continue;
    const int pad = padOf(t, "k");
    for (auto& c : listOf(t.get("clips"))) {
      if (muted(c)) continue;
      for (auto& n : notesOf(c)) if ((kick || n.p == pad) && n.s >= a - kEps && n.s < b - kEps) on.insert((int)std::lround(n.s * 1000));
    }
  }
  std::vector<double> out;
  for (int x : on) out.push_back(x / 1000.);
  return out;
}
MusicKey songKeyOf(const Edit& e) {
  std::vector<GNote> all;
  for (auto& t : e.tracks) if (!isKit(t) && !isDrumRole(roleOf(t)) && roleOf(t) != "fx") for (auto& c : listOf(t.get("clips"))) for (auto& n : notesOf(c)) all.push_back({n.s, n.l, n.p, n.v});
  return all.size() >= 8 ? matchKey(all) : MusicKey{};
}

struct BassAsk { std::string track; int bar = 0, bars = 0; std::vector<std::string> kinds; };

std::string bassLock(Studio& st, const BassAsk& q) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  Edit base(s->value());
  const auto [la, lb] = loopOf(base);
  double a = q.bar > 0 ? beatOfBar(q.bar) : lb > la ? std::floor(la / 4 + kEps) * 4 : 0;
  double b = a + std::clamp(q.bars > 0 ? q.bars : lb > la ? (int)std::lround((lb - la) / 4) : 8, 1, 32) * 4.;
  auto bassy = [&](int i) { const std::string r = roleOf(base.tracks[(size_t)i]); return base.kind(i) == "inst" && (r == "bass" || r == "sub"); };
  int t = q.track.empty() ? -1 : base.track(q.track);
  if (t >= 0 && base.kind(t) != "inst") return base.name(t) + " cannot hold notes.";
  const int sel = st.selectedTrack();
  if (t < 0 && sel >= 0 && bassy(sel)) t = sel;
  for (int i = 0; i < (int)base.tracks.size() && t < 0; ++i) if (bassy(i)) t = i;
  // clips under the range are swapped out whole while a version is on, so the range grows to their edges
  std::vector<Value> over;
  if (t >= 0)
    for (int k = 0; k < 8; ++k) {
      over.clear();
      double a2 = a, b2 = b;
      for (auto& c : listOf(base.tracks[(size_t)t].get("clips"))) {
        if (startOf(c) >= b - kEps || endOf(c) <= a + kEps) continue;
        over.push_back(c);
        a2 = std::min(a2, std::floor(startOf(c) / 4 + kEps) * 4);
        b2 = std::max(b2, std::ceil(endOf(c) / 4 - kEps) * 4);
      }
      if (a2 == a && b2 == b) break;
      a = a2;
      b = b2;
    }
  const int bars = (int)std::lround((b - a) / 4);
  if (bars > 128) return "The bass clips under that range are " + std::to_string(bars) + " bars long. Set the loop over the part to lock, or split the clip, and ask again.";
  const std::vector<double> hits = kickHits(base, a, b);
  if (hits.size() < 2) return "I need a kick pattern to lock to: there are no kick hits in bars " + std::to_string(barOf(a)) + " to " + std::to_string(barOf(b) - 1) + ". Write drums first, for example “write house drums”.";
  std::vector<SongNote> old;
  double vel = 0;
  for (auto& c : over) if (!muted(c)) for (auto& n : notesOf(c)) { old.push_back(n); vel += n.v; }
  std::stable_sort(old.begin(), old.end(), [](auto& x, auto& y) { return x.s < y.s; });
  vel = old.empty() ? .8 : vel / (double)old.size();
  const MusicKey K = songKeyOf(base);
  const auto lane = s->chords();
  auto pit = [&](double x) {  // the bass line that is there, else the chord lane's root, else the key's
    const double x0 = std::floor(x / 4 + kEps) * 4;
    const SongNote *on = nullptr, *bef = nullptr, *first = nullptr;
    for (auto& n : old) {
      if (n.s < x0 - kEps || n.s >= x0 + 4 - kEps) continue;
      if (!first) first = &n;
      if (n.s <= x + kEps) { bef = &n; if (!on && n.s + std::max(n.l, .25) > x + kEps) on = &n; }
    }
    if (const SongNote* n = on ? on : bef ? bef : first) return n->p;
    int pc = K.root;
    for (auto& c : lane) if (x >= c.b - kEps && x < c.b + c.l - kEps) { pc = ((c.r % 12) + 12) % 12; break; }
    return pc < 4 ? 36 + pc : 24 + pc;
  };
  struct Kind { const char *id, *name, *why; };
  static const Kind kinds[] = {{"gap", "Between the kicks", "the bass sits in the gaps, the kick owns each hit"},
                               {"hit", "On the kick, tight", "every note starts with a kick and stays short"},
                               {"push", "Pushing into the kick", "notes land a 16th before each kick"}};
  auto lineOf = [&](const std::string& kind) {
    std::vector<GNote> out;
    for (int i = 0; i < bars; ++i) {
      const double x0 = a + i * 4, x1 = x0 + 4;
      std::vector<double> ks;
      for (double h : hits) if (h >= x0 - kEps && h < x1 - kEps) ks.push_back(h);
      if (ks.empty()) {
        bool any = false;
        for (auto& n : old) if (n.s >= x0 - kEps && n.s < x1 - kEps) { out.push_back({n.s, n.l, n.p, vel}); any = true; }
        if (!any) out.push_back({x0, 3.5, pit(x0), vel});
        continue;
      }
      const size_t nk = ks.size();
      ks.push_back(x1);
      for (size_t j = 0; j < nk; ++j) {
        const double g = ks[j + 1] - ks[j];
        if (kind == "gap") {
          if (g < .75) continue;
          const double at = ks[j] + std::min(.5, std::round(g * 2) / 4), l = std::min(g - (at - ks[j]) - .05, 1.);
          const int p = pit(at);
          if (l >= .1) out.push_back({at, l, (i + (int)j) % 4 == 3 && p + 12 <= 52 ? p + 12 : p, vel});
        } else if (kind == "hit") out.push_back({ks[j], std::max(.1, std::min(g * .6, .75)), pit(ks[j]), vel});
        else {
          const double at = ks[j] - .25;
          bool clash = at < x0 - kEps;
          for (size_t k = 0; k < nk; ++k) clash = clash || std::abs(ks[k] - at) < .01;
          if (!clash) out.push_back({at, .2, pit(ks[j]) + (j == nk - 1 && j > 0 ? 7 : 0), vel});
        }
      }
      if (kind == "push" && ks[1] - ks[0] >= 1) out.push_back({ks[0] + .5, std::min(ks[1] - ks[0] - .6, .75), pit(ks[0]), vel});
    }
    for (auto& n : out) n.s -= a;
    return out;
  };
  const std::string hint = "t" + fm::edits::newId();
  const bool made = t < 0;
  VariantSet set;
  set.kind = "bass";
  set.title = "Bass locked to the kick";
  set.off = s->value();
  for (auto& k : kinds) {
    if (!q.kinds.empty() && !std::count(q.kinds.begin(), q.kinds.end(), k.id)) continue;
    Edit e = base;
    const int bt = made ? e.addInstrument("bass", "Bass", hint) : t;
    e.editClips(bt, [&](std::vector<Value>& cs) {
      cs.erase(std::remove_if(cs.begin(), cs.end(), [&](const Value& c) { return startOf(c) < b - kEps && endOf(c) > a + kEps; }), cs.end());
    });
    e.addClip(bt, a, b - a, std::string("Bass lock ") + (char)('A' + set.v.size()), lineOf(k.id));
    set.v.push_back({k.name, k.why, k.id, e.build()});
  }
  if (set.v.empty()) return "The bass can sit in the gaps (gap), on the kick (hit) or push into it (push).";
  st.did(set.title, "Kick and bass fight for the same low frequencies, so the bass is placed against the kick pattern: in its gaps, together with it, or leading into it.");
  const std::string from = !old.empty() ? "your bass line (same notes, new rhythm)" : !lane.empty() ? "the chord lane" : "the key (" + K.name() + ")";
  return st.make(std::move(set), plural(hits.size(), "kick hit") + " in " + plural((size_t)bars, "bar") + "; the notes come from " + from + (made ? ", on a new Bass track." : ", on " + base.name(t) + ".") +
                                     (over.empty() ? "" : " The old " + std::string(over.size() == 1 ? "clip is" : "clips are") + " back with “off”.") + " If the lows still clash, say “sidechain the bass to the kick”.");
}

// ==================================================================================================== B versions
std::vector<GNote> varyNotes(const std::string& kind, std::vector<GNote> src, Rand& rnd) {
  std::vector<GNote> out;
  auto frac = [](double x) { return x - std::floor(x); };
  if (kind == "rhythm") {  // off-beat eighths push early, some beats lag, the bar starts stay
    for (auto n : src) {
      const double bar = std::fmod(n.s, 4);
      if (bar > .02 && bar < 3.98) {
        if (std::abs(frac(n.s) - .5) < .02) n.s -= .25;
        else if (frac(n.s) < .02 && rnd() < .4) n.s += .25;
      }
      out.push_back(n);
    }
    return out;
  }
  if (kind == "invert") {
    std::vector<std::vector<GNote>> groups;
    size_t big = 0;
    for (auto& n : src) {
      if (!groups.empty() && std::abs(groups.back()[0].s - n.s) < .03) groups.back().push_back(n);
      else groups.push_back({n});
      big = std::max(big, groups.back().size());
    }
    if (big >= 3) {  // chords turn over: one or two of the lowest notes go up an octave
      for (auto& g : groups) {
        std::sort(g.begin(), g.end(), [](auto& x, auto& y) { return x.p < y.p; });
        const size_t k = g.size() >= 3 ? 1 + (size_t)std::floor(g[0].s / 4) % 2 : 0;
        for (size_t i = 0; i < g.size(); ++i) { if (i < k && g[i].p + 12 <= 108) g[i].p += 12; out.push_back(g[i]); }
      }
      return out;
    }
    std::set<int> pcs;
    int lo = 127, hi = 0;
    for (auto& n : src) { pcs.insert(n.p % 12); lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
    for (auto n : src) {  // a line is mirrored around its middle, on the notes it already uses
      const int p = lo + hi - n.p;
      int best = p, d = 99;
      for (int c = p - 6; c <= p + 6; ++c) if (pcs.count(((c % 12) + 12) % 12) && std::abs(c - p) < d) { d = std::abs(c - p); best = c; }
      n.p = std::clamp(best, 12, 108);
      out.push_back(n);
    }
    return out;
  }
  // the second half of each bar an octave up, the quietest off-beat notes out
  std::vector<size_t> cand;
  double top = 0;
  for (auto& n : src) top = std::max(top, n.v);
  for (size_t i = 0; i < src.size(); ++i) if (frac(src[i].s) > .02 && frac(src[i].s) < .98 && src[i].v <= top * .95) cand.push_back(i);
  std::stable_sort(cand.begin(), cand.end(), [&](size_t x, size_t y) { return src[x].v < src[y].v; });
  cand.resize(std::min(cand.size(), src.size() / 4));
  for (size_t i = 0; i < src.size(); ++i) {
    if (std::count(cand.begin(), cand.end(), i)) continue;
    GNote n = src[i];
    if (std::fmod(n.s, 4) >= 2 && n.p + 12 <= 96) n.p += 12;
    out.push_back(n);
  }
  return out;
}

// drums: a pitch is a pad, so nothing moves to another note; only which hits play and how hard
std::vector<GNote> varyDrums(const std::string& kind, const Value& track, const std::vector<GNote>& src, double len) {
  const bool kit = isKit(track);
  std::map<int, int> count;
  for (auto& n : src) ++count[n.p];
  const int sn = padOf(track, "s"), ch = padOf(track, "h"), oh = padOf(track, "o"), kk = padOf(track, "k");
  auto freeHit = [&](int p, double s) { for (auto& n : src) if (n.p == p && std::abs(n.s - s) < .05) return false; return true; };
  std::vector<GNote> out = src;
  if (kind == "ghost") {
    if (!kit) {  // one sound: accents on the beat, ghosts between
      for (auto& n : out) { const double f = n.s - std::floor(n.s); n.v = std::clamp(n.v * (f < .02 ? 1.1 : std::abs(f - .5) < .02 ? .8 : .55), .05, 1.); }
      return out;
    }
    if (count[sn]) for (auto& n : src) if (n.p == sn) for (double d : {-.25, .75}) if (n.s + d >= 0 && n.s + d < len - kEps && freeHit(sn, n.s + d) && freeHit(kk, n.s + d)) out.push_back({n.s + d, .1, sn, .28});
    if (count[ch] && oh != ch) for (double x = 4; x < len + kEps; x += 8) for (auto& n : out) if (n.p == ch && std::abs(n.s - x - 3.5) < .05) { n.p = oh; n.l = .4; }
    return out;
  }
  if (kind == "thin") {
    int busy = -1, k = 0;
    for (auto& [p, c] : count) if (busy < 0 || c > count[busy]) busy = p;
    out.clear();
    for (auto& n : src) {
      if (n.p != busy) { out.push_back(n); continue; }
      ++k;
      if (std::fmod(n.s, 4) < .02 || k % 2) out.push_back(n);
    }
    return out;
  }
  const double x0 = std::max(0., len - 1);  // turnaround: the last beat gets busier
  if (kit) {
    out.erase(std::remove_if(out.begin(), out.end(), [&](auto& n) { return n.s >= x0 - kEps && (n.p == ch || n.p == oh); }), out.end());
    for (int i = 0; i < 4; ++i) if (freeHit(sn, x0 + i * .25)) out.push_back({x0 + i * .25, .15, sn, .5 + .14 * i});
    if (count[kk] && freeHit(kk, x0 + .5)) out.push_back({x0 + .5, .2, kk, .8});
  } else
    for (auto n : src) if (n.s >= x0 - kEps && n.s + .25 < len - kEps && freeHit(n.p, n.s + .25)) { n.s += .25; n.v *= .75; out.push_back(n); }
  return out;
}

struct Src { int t = -1; Value clip; };
Src sourceClip(const Studio& st, const Edit& e, const std::string& id) {
  auto byId = [&](const std::string& c) -> Src {
    for (int i = 0; i < (int)e.tracks.size(); ++i) for (auto& x : listOf(e.tracks[(size_t)i].get("clips"))) if (textOf(x.get("id")) == c) return {i, x};
    return {};
  };
  if (!id.empty()) return byId(id);
  if (st.ai.bridge.openClip) if (const Src s = byId(st.ai.bridge.openClip()); s.t >= 0 && hasNotes(s.clip)) return s;
  if (st.ai.bridge.selectedClips) for (auto& c : st.ai.bridge.selectedClips()) if (const Src s = byId(c); s.t >= 0 && hasNotes(s.clip)) return s;
  const auto [a, b] = loopOf(e);
  if (const int t = st.selectedTrack(); t >= 0)
    for (auto& c : listOf(e.tracks[(size_t)t].get("clips"))) if (hasNotes(c) && (b <= a || (startOf(c) < b && endOf(c) > a))) return {t, c};
  return {};
}

std::string variation(Studio& st, const std::string& clipId, const std::vector<std::string>& want, int seed) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  const Edit base(s->value());
  const Src src = sourceClip(st, base, clipId);
  if (src.t < 0) return "Select a MIDI clip, or open it in the piano roll, and I make a B version of it.";
  const Value T = base.tracks[(size_t)src.t];
  const double start = startOf(src.clip), len = numOf(src.clip.get("len")), at = start + len;
  std::vector<GNote> ns;
  double mean = 0;
  for (auto& n : notesOf(src.clip)) { ns.push_back({n.s - start, n.l, n.p, n.v}); mean += n.v; }
  if (ns.empty()) return "That clip has no notes. Variations work on MIDI clips.";
  mean /= (double)ns.size();
  std::stable_sort(ns.begin(), ns.end(), [](auto& x, auto& y) { return x.s != y.s ? x.s < y.s : x.p < y.p; });
  const bool drums = isKit(T) || isDrumRole(roleOf(T)), room = freeAt(base, src.t, at, at + len);
  struct Kind { const char *id, *name, *why; };
  static const Kind music[] = {{"rhythm", "Rhythm shift", "off-beats push early, a few beats lag, same notes"},
                               {"invert", "Inversion", "chords turn over, a line is mirrored inside its own notes"},
                               {"octave", "Octave and fewer notes", "second half of each bar up an octave, a quarter of the quiet off-beats out"}},
                    kit[] = {{"ghost", "Ghost notes", "quiet hits around the backbeat"}, {"thin", "Thinner", "every second hit of the busiest part out, the bar starts stay"},
                             {"turn", "Turnaround", "the last beat gets busier"}};
  const std::string name = textOf(src.clip.get("name")).empty() ? textOf(T.get("name")) : textOf(src.clip.get("name")), hint = "t" + fm::edits::newId();
  VariantSet set;
  set.kind = "variation";
  set.title = "B version of " + name;
  set.off = s->value();
  Rand rnd(seed * 131 + (int)std::lround(len));
  for (auto& k : drums ? kit : music) {
    if (!want.empty() && !std::count(want.begin(), want.end(), k.id)) continue;
    std::vector<GNote> out = drums ? varyDrums(k.id, T, ns, len) : varyNotes(k.id, ns, rnd);
    if (!drums) {  // no doubles and overlaps on one pitch, the same average velocity
      std::stable_sort(out.begin(), out.end(), [](auto& x, auto& y) { return x.p != y.p ? x.p < y.p : x.s < y.s; });
      std::vector<GNote> tidy;
      for (auto& n : out) {
        if (!tidy.empty() && tidy.back().p == n.p) {
          if (std::abs(tidy.back().s - n.s) < .01) continue;
          if (tidy.back().s + tidy.back().l > n.s - .01) tidy.back().l = std::max(.05, n.s - tidy.back().s - .01);
        }
        tidy.push_back(n);
      }
      double m = 0;
      for (auto& n : tidy) m += n.v;
      m /= (double)std::max<size_t>(1, tidy.size());
      for (auto& n : tidy) n.v = std::clamp(m > 0 ? n.v * mean / m : n.v, .05, 1.);
      out = tidy;
    }
    Edit e = base;
    int t = src.t;
    if (!room) {  // the place after the clip is taken: the same sound on a new track
      t = e.addTrack("inst", textOf(T.get("name")) + " B", textOf(T.get("color")), hint);
      e.set(t, "inst", T.get("inst"));
      for (const char* p : {"vol", "pan", "split", "trim", "grp"}) if (!T.get(p).isNull()) e.set(t, p, T.get(p));
      std::vector<Value> fx;
      for (auto& f : listOf(T.get("fx"))) fx.push_back(put(f, "id", vStr(hint + "f" + std::to_string(fx.size()))));
      e.set(t, "fx", fm::makeArr(std::move(fx)));
    }
    e.addClip(t, at, len, name + " B", out);
    set.v.push_back({k.name, std::string(k.why) + ", " + plural(out.size(), "note"), k.id, e.build()});
  }
  if (set.v.empty()) return drums ? "Drum variations: ghost, thin, turn." : "Variations: rhythm, invert, octave.";
  st.did(set.title, "A loop that repeats unchanged for 16 bars stops being heard after about 4. A B version keeps the sound and the feel, so it still belongs, but moves something.");
  return st.make(std::move(set), "B is at bar " + std::to_string(barOf(at)) + ", right after the original" + (room ? "." : " (on a new track, the place was taken)."));
}

// ==================================================================================================== shared spaces
std::string spaces(Studio& st, bool two, bool replace) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  Edit base(s->value());
  std::vector<int> src;
  for (int i = 0; i < (int)base.tracks.size(); ++i) if (isSource(base.tracks[(size_t)i])) src.push_back(i);
  if (src.empty()) return "There are no tracks to send anywhere yet.";
  const double beat = 60 / st.bpm();
  // the send of each role: room, hall, echo; kick and bass stay dry
  static const std::map<std::string, std::array<double, 3>> sends = {
      {"kick", {0, 0, 0}}, {"sub", {0, 0, 0}}, {"bass", {0, 0, 0}}, {"snare", {.22, .1, 0}}, {"drums", {.12, .05, 0}}, {"hats", {.08, 0, 0}}, {"perc", {.14, .06, .06}},
      {"vocal", {.08, .22, .2}}, {"lead", {.08, .18, .18}}, {"pluck", {.1, .16, .12}}, {"pad", {.05, .26, .04}}, {"chords", {.08, .22, .08}}, {"keys", {.1, .2, .1}},
      {"synth", {.08, .18, .1}}, {"fx", {0, .28, .12}}, {"audio", {.1, .16, .08}}};
  struct Way { const char* name; double room, hall, pre1, pre2, echo; int fb; };  // times in beats
  static const Way ways[] = {{"Tight and clean", .75, 4, 1 / 16., 1 / 8., 1, 30}, {"Roomy", 1.5, 6, 1 / 16., 1 / 8., .75, 38}, {"Big and slow", 2, 10, 1 / 8., 1 / 4., 1.5, 42}};
  struct Space { const char *tag, *name, *type; };
  static const Space all[] = {{"room", "Room", "reverb"}, {"hall", "Hall", "reverb"}, {"echo", "Echo", "delay"}};
  const std::string hint = "t" + fm::edits::newId();
  std::array<std::string, 3> ret, fx;
  std::vector<std::string> names;
  for (int k = 0; k < 3; ++k) {
    if (two && k == 1) continue;
    int r = -1;
    for (int i = 0; i < (int)base.tracks.size(); ++i) if (base.kind(i) == "return" && textOf(base.tracks[(size_t)i].get("space")) == all[k].tag) r = i;
    const bool isNew = r < 0;
    if (isNew) {
      r = k == 0   ? base.addReturn("reverb", "Room", {{"damp", vNum(7000)}, {"lowcut", vNum(200)}}, hint + "r")
          : k == 1 ? base.addReturn("reverb", "Hall", {{"damp", vNum(5500)}, {"lowcut", vNum(300)}}, hint + "h")
                   : base.addReturn("delay", "Echo", {{"lowcut", vNum(350)}, {"highcut", vNum(5500)}}, hint + "e");
      base.set(r, "space", vStr(all[k].tag));
    }
    ret[(size_t)k] = base.id(r);
    for (auto& f : listOf(base.tracks[(size_t)r].get("fx"))) if (fx[(size_t)k].empty() && textOf(f.get("type")) == all[k].type) fx[(size_t)k] = textOf(f.get("id"));
    names.push_back(base.name(r) + (isNew ? " (new)" : ""));
  }
  const char* isRev = "reverb|hall|conv|room|plate";
  std::vector<std::string> own;
  for (int i : src) for (auto& f : listOf(base.tracks[(size_t)i].get("fx"))) if (rx(textOf(f.get("type")), isRev)) { own.push_back(base.name(i)); break; }
  VariantSet set;
  set.kind = "spaces";
  set.title = "Shared spaces";
  set.off = s->value();
  for (auto& w : ways) {
    Edit e = base;
    const std::array<double, 3> even = {std::clamp(std::sqrt(ways[0].room / w.room), .55, 1.3), std::clamp(std::sqrt(ways[0].hall / w.hall), .55, 1.3), 1};  // longer tails get lower sends
    for (size_t k = 0; k < 3; ++k) {
      if (ret[k].empty()) continue;
      const int r = e.track(ret[k]);
      if (!fx[k].empty()) {
        if (k == 2) {
          e.setParam(r, fx[k], "time", vNum(std::clamp(w.echo * beat, .02, 2.)));
          e.setParam(r, fx[k], "feedback", vNum(w.fb));
        } else {
          e.setParam(r, fx[k], "decay", vNum(std::clamp((k ? w.hall : w.room) * beat, .3, 8.)));
          e.setParam(r, fx[k], "predelay", vNum(std::round(std::clamp((k ? w.pre2 : w.pre1) * beat * 1000, 0., 200.))));
        }
      }
      for (int i : src) {
        const auto it = sends.find(roleOf(e.tracks[(size_t)i]));
        const double lv = (it == sends.end() ? sends.at("synth") : it->second)[k] * even[k];
        const bool had = numOf(e.tracks[(size_t)i].get("sends").get(ret[k])) > 0;
        if ((lv > 0 || had) && !e.feeds(ret[k], e.id(i))) e.send(i, ret[k], std::round(lv * 1000) / 1000);
      }
    }
    if (replace)
      for (int i : src) for (auto& f : listOf(e.tracks[(size_t)i].get("fx"))) if (rx(textOf(f.get("type")), isRev)) e.editFx(i, textOf(f.get("id")), [](Value& x) { x = put(x, "on", vBool(false)); });
    set.v.push_back({w.name, "room " + fmtNum(w.room, 2) + (w.room > 1 ? " beats" : " beat") + (two ? "" : ", hall " + fmtNum(w.hall / 4) + (w.hall > 4 ? " bars" : " bar")) + ", echo " +
                                 (w.echo == .75 ? "dotted 8th" : w.echo == 1 ? "quarter" : "dotted quarter"), "", e.build()});
  }
  st.did("Shared spaces", "One reverb on a return is one place for the sound to be, so the parts sit together and the mix stays clear. Tails timed to the tempo end before the next hit, and a short pre-delay keeps the dry sound in front.");
  return st.make(std::move(set), "Returns: " + joinText(names) + ". Kick and bass stay dry." +
                                     (own.empty() ? "" : replace ? " Bypassed the reverbs on " + joinText(own) + "." : " " + joinText(own) + (own.size() == 1 ? " has its" : " have their") + " own reverb: say “replace the reverbs with shared spaces” to bypass that."));
}

// ==================================================================================================== a whole arrangement from the loop
struct Sec { const char* name; int bars; const char* kind; };
struct Style { const char *id, *name; std::vector<Sec> secs; };
const std::vector<Style>& styles() {
  static const std::vector<Style> S = {
      {"club", "Club", {{"Intro", 16, "intro"}, {"Groove", 16, "groove"}, {"Breakdown", 16, "break"}, {"Build", 8, "build"}, {"Drop", 16, "drop"}, {"Break", 8, "break"}, {"Drop 2", 16, "drop2"}, {"Outro", 16, "outro"}}},
      {"edm", "EDM", {{"Intro", 8, "intro"}, {"Verse", 16, "groove"}, {"Build", 8, "build"}, {"Drop", 16, "drop"}, {"Break", 8, "break"}, {"Build", 8, "build"}, {"Drop 2", 16, "drop2"}, {"Outro", 8, "outro"}}},
      {"bass", "Bass music", {{"Intro", 16, "intro"}, {"Build", 8, "build"}, {"Drop", 16, "drop"}, {"Break", 16, "break"}, {"Build", 8, "build"}, {"Drop 2", 16, "drop2"}, {"Outro", 8, "outro"}}},
      {"dnb", "Drum and bass", {{"Intro", 32, "intro"}, {"Drop", 32, "drop"}, {"Breakdown", 16, "break"}, {"Build", 8, "build"}, {"Drop 2", 32, "drop2"}, {"Outro", 16, "outro"}}},
      {"trance", "Trance", {{"Intro", 32, "intro"}, {"Build", 16, "build"}, {"Breakdown", 32, "break"}, {"Build", 16, "build"}, {"Climax", 32, "drop2"}, {"Outro", 32, "outro"}}},
      {"song", "Song", {{"Intro", 8, "intro"}, {"Verse", 16, "groove"}, {"Hook", 8, "drop"}, {"Verse 2", 16, "groove"}, {"Hook", 8, "drop"}, {"Bridge", 8, "break"}, {"Hook", 8, "drop2"}, {"Outro", 8, "outro"}}},
      {"lofi", "Lo-fi", {{"Intro", 4, "intro"}, {"A", 16, "groove"}, {"B", 16, "drop"}, {"A", 16, "groove"}, {"Outro", 4, "outro"}}}};
  return S;
}
const Style& styleFor(const std::string& text, double bpm) {
  const std::string s = lowerText(text);
  std::string id;
  for (auto& x : styles()) if (s == x.id) return x;
  static const std::pair<const char*, const char*> words[] = {{"trance|psy", "trance"}, {"dnb|drum.?(and|&|n).?bass|jungle", "dnb"}, {"dubstep|bass music|riddim|trap edm|future bass", "bass"},
                                                              {"house|techno|club|tech", "club"}, {"edm|big room|festival", "edm"}, {"lo.?fi|chill|jazz", "lofi"},
                                                              {"\\bpop|hip.?hop|\\brap|trap|verse|chorus|hook|rnb|r&b|\\bas a song|song form", "song"}};
  for (auto& [p, k] : words) if (id.empty() && rx(s, p)) id = k;
  if (id.empty()) id = bpm >= 165 ? "dnb" : bpm >= 136 ? "trance" : bpm >= 118 ? "club" : bpm >= 100 ? "edm" : bpm >= 80 ? "song" : "lofi";
  for (auto& x : styles()) if (id == x.id) return x;
  return styles()[0];
}
bool playsIn(const std::string& kind, const Value& t) {
  if (kind == "drop" || kind == "drop2") return true;
  const char* who = kind == "intro" ? "hats|perc|drums|kick|pad|chords|fx|keys" : kind == "groove" ? "kick|snare|hats|perc|drums|bass|sub|chords|keys|pad|pluck|synth|audio"
                    : kind == "build" ? "snare|hats|perc|drums|chords|keys|pad|pluck|lead|synth|vocal" : kind == "break" ? "chords|keys|pad|lead|vocal|pluck|fx|synth" : "kick|hats|perc|drums|pad|chords";
  return rx("|" + std::string(who) + "|", ("\\|" + roleOf(t) + "\\|").c_str()) || (isKit(t) && kind != "break");
}

std::string arrange(Studio& st, const std::string& words, int startBar) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  Edit e(s->value());
  // the loop to arrange: the loop range, else the busiest 8 (4, 16, 2, 1) bars
  auto [a, b] = loopOf(e);
  double end = 0;
  for (auto& t : e.tracks) if (isSource(t)) for (auto& c : listOf(t.get("clips"))) end = std::max(end, endOf(c));
  const int N = (int)std::ceil(end / 4 - kEps);
  if (b <= a) {
    std::vector<int> busy((size_t)std::max(1, N), 0);
    for (auto& t : e.tracks) if (isSource(t)) for (int i = 0; i < N; ++i) busy[(size_t)i] += sounding(t, i * 4, i * 4 + 4);
    for (int L : {8, 4, 16, 2, 1}) {
      if (L > N || b > a) continue;
      int best = 0, most = 0;
      for (int i = 0; i + L <= N; ++i) { int n = 0; for (int k = i; k < i + L; ++k) n += busy[(size_t)k]; if (n > most) { most = n; best = i; } }
      if (most) { a = best * 4; b = (best + L) * 4; }
    }
  }
  std::vector<int> T;
  for (int i = 0; i < (int)e.tracks.size(); ++i) if (isSource(e.tracks[(size_t)i]) && roleOf(e.tracks[(size_t)i]) != "fx" && sounding(e.tracks[(size_t)i], a, b)) T.push_back(i);
  if (b <= a || T.empty()) return "There are no clips to arrange yet. Make a loop of 4 or 8 bars first (drums, bass, chords), then ask again.";
  const Style& A = styleFor(words, st.bpm());
  const double L = b - a;
  const bool fresh = N <= 32;  // a short song is rebuilt from bar 1, a long one keeps what it has and gets the arrangement after its end
  const double start = startBar > 0 ? beatOfBar(startBar) : fresh ? 0 : std::ceil(end / 16) * 16;
  double total = 0;
  for (auto& x : A.secs) total += x.bars * 4;
  if (startBar > 0) for (int t : T) if (!freeAt(e, t, start, start + total)) return "Bars " + std::to_string(startBar) + " to " + std::to_string(startBar + (int)(total / 4) - 1) + " are not empty on " + e.name(t) + ".";
  struct Part { Value clip; double rel, len; };
  std::map<int, std::vector<Part>> mat;
  for (int t : T) {
    for (auto& c : listOf(e.tracks[(size_t)t].get("clips"))) if (!muted(c) && startOf(c) >= a - kEps && startOf(c) < b - kEps) mat[t].push_back({c, startOf(c) - a, std::min(numOf(c.get("len")), b - startOf(c))});
    if (fresh && !startBar) e.editClips(t, [](std::vector<Value>& cs) { cs.clear(); });
  }
  static const char* colors[] = {"#5aa9e6", "#7fc8a9", "#f2b880", "#e07a5f", "#b48ead", "#88c0d0", "#d08770", "#a3be8c"};
  std::vector<Value> secs;
  for (auto& x : listOf(e.top("sections"))) if (startOf(x) + numOf(x.get("len")) <= start + kEps || startOf(x) >= start + total - kEps) secs.push_back(x);
  struct Placed { std::string name, kind; double at, len; };
  std::vector<Placed> placed;
  double at = start;
  std::map<int, std::vector<Value>> clips;
  for (auto& sec : A.secs) {
    const double len = sec.bars * 4;
    const std::string kind = sec.kind;
    for (int t : T) {
      const Value Tr = e.tracks[(size_t)t];
      if (!playsIn(kind, Tr)) continue;
      const bool kit = isKit(Tr);
      const std::string role = roleOf(Tr);
      const int kick = padOf(Tr, "k"), snare = padOf(Tr, "s");
      for (double x = 0; x < len - kEps; x += L)
        for (auto& m : mat[t]) {
          const double p = at + x + m.rel;
          if (p >= at + len - kEps) continue;
          double l = std::min(m.len, at + len - p);
          Value c = put(put(put(m.clip, "id", vStr("c" + fm::edits::newId())), "start", vNum(p)), "len", vNum(l));
          if (kit && hasNotes(c)) {
            if (kind == "intro" && std::string(A.id) == "song") c = dropNotes(c, [&](double, int q) { return q == kick; });
            if (kind == "build") {  // the kick leaves for the last bar, a snare roll speeds up
              c = dropNotes(c, [&](double q, int pp) { return pp == kick && q >= at + len - 4 - kEps; });
              std::vector<GNote> roll;
              for (double q = 0; q < len; q += 1) {
                if (at + q < p - kEps || at + q >= p + l - kEps) continue;
                const double u = q / len, div = u < .5 ? 1 : u < .75 ? .5 : .25;
                for (double y = 0; y < 1 - kEps; y += div) roll.push_back({at + q + y, .15, snare, .45 + .5 * (q + y) / len});
              }
              c = addNotes(c, roll);
            }
          }
          if (kind == "drop2" && (role == "lead" || role == "pluck") && hasNotes(c) && x >= len / 2 - kEps) {  // the last lead comes with its octave
            std::vector<GNote> up;
            for (auto& n : notesOf(c)) if (n.p + 12 <= 96) up.push_back({n.s, n.l, n.p + 12, n.v * .7});
            c = addNotes(c, up);
          }
          if (kind == "build") {  // a beat of silence before the drop
            const double cut = at + len - 1;
            if (hasNotes(c)) c = dropNotes(c, [&](double q, int) { return q >= cut - kEps; });
            if (p >= cut - kEps) continue;
            if (p + l > cut + kEps) c = put(c, "len", vNum(cut - p));
          }
          clips[t].push_back(c);
        }
    }
    fm::ObjBuilder o;
    o.set(key("id"), vStr("s" + fm::edits::newId()));
    o.set(key("name"), vStr(sec.name));
    o.set(key("start"), vNum(at));
    o.set(key("len"), vNum(len));
    o.set(key("color"), vStr(colors[placed.size() % 8]));
    secs.push_back(o.build());
    placed.push_back({sec.name, kind, at, len});
    at += len;
  }
  for (auto& [t, cs] : clips) e.editClips(t, [&, &add = cs](std::vector<Value>& v) { v.insert(v.end(), add.begin(), add.end()); });
  e.setTop("sections", fm::makeArr(std::move(secs)));
  const std::string hint = "t" + fm::edits::newId();
  for (size_t i = 0; i < placed.size(); ++i) {
    const Placed& p = placed[i];
    if (p.kind == "build") { const double l = std::min(32., p.len); fxHit(e, "riser", p.at + p.len - l, l, hint); }
    if (i && (p.kind == "drop" || p.kind == "drop2")) {
      fxHit(e, "impact", p.at, 4, hint);
      for (int t : T) if (isKit(e.tracks[(size_t)t])) {
        const int cr = padOf(e.tracks[(size_t)t], "cr");
        bool done = false;
        e.editClips(t, [&](std::vector<Value>& cs) { for (auto& c : cs) if (!done && hasNotes(c) && std::abs(startOf(c) - p.at) < kEps) { c = addNotes(c, {{p.at, 1, cr, .9}}); done = true; } });
      }
    }
    if (i && p.kind == "break") fxHit(e, "downer", p.at, std::min(16., p.len), hint);
    if (p.kind == "intro" || p.kind == "build")
      for (int t : T) { const std::string r = roleOf(e.tracks[(size_t)t]); if (r == "pad" || r == "chords" || r == "keys") sweep(e, t, p.at, p.at + p.len, 350, 18000); }
  }
  std::vector<std::string> list;
  for (auto& p : placed) list.push_back(p.name + " " + fmtNum(p.len / 4));
  st.did(std::string(A.name) + " arrangement", "Parts come in 8, 16 or 32 bars so listeners feel the changes: no kick or bass in breakdowns, the kick out in the last bar of a build, a snare roll that speeds up, a riser into each drop and an impact and crash on its first beat.");
  st.commit(e.build(), std::string(A.name) + " arrangement");
  return "Arranged your " + fmtNum(L / 4) + "-bar loop as " + A.name + " (" + fmtNum(total / 4) + " bars" + (fresh && !startBar ? "" : " from bar " + std::to_string(barOf(start))) + "): " + joinText(list) +
         ". Risers, impacts, a snare roll and filter sweeps are in; one undo takes it all back." + st.why();
}

// ==================================================================================================== sentences
int intIn(const std::string& s, const char* p, int def = 0) {
  RxGroups m;
  return rx(s, p, m) ? std::atoi(m[1].c_str()) : def;
}
double beatsWord(const std::string& w) { return w == "half a" || w == "half" ? .5 : w == "a" || w == "one" ? 1 : w == "two" ? 2 : w == "three" ? 3 : w == "four" ? 4 : std::atof(w.c_str()); }

std::string rule(Studio& st, const std::string& text) {
  const std::string s = trimText(lowerText(text));
  RxGroups m;
  const bool mixy = rx(s, "\\bsidechain|\\bduck|\\bpump|\\bglue\\b");
  const bool drumsAsked = rx(s, "\\b(?:beat|drums|write|trap|house|techno|dnb|hip.?hop)\\b");
  const bool fill = rx(s, "\\bfills?\\b") && !rx(s, "\\bno fills?\\b|without (?:a |any )?fills?") && rx(s, "\\b(?:add|put|insert|place|need|want|give me)\\b.*\\bfills?\\b|\\bfills? (?:at|into|before)\\b") && !drumsAsked;
  const bool tr = !mixy && (fill || rx(s, "\\btransitions?\\b|reverse (?:tail|cymbal)|tape.?stop|filter sweep|silence gap|section change|\\bturnaround|\\b(?:risers?|impact|crash|sweep|gap)\\b.*\\b(?:into|before|at|on) (?:bar \\d+|the (?:drop|chorus|break|verse))|\\b(?:add|build|make|need|want|put|give me|create)\\b.*\\b(?:before|into) the drop"));
  const bool bass = rx(s, "\\block(?:ed|ing|s)?\\b.*\\bbass\\b|\\bbass\\b.*\\block(?:ed|s)?\\b.*\\bkick\\b|\\bbass ?line\\b.*\\bkick\\b|\\bkick\\b.*\\bbass ?line\\b|\\bbass\\b.*\\bkick pattern|\\bbass\\b.*\\b(?:follow\\w*|groov\\w* (?:with|to)|play\\w* (?:with|around|against|off))\\b.*\\bkick\\b|\\b(?:tie|tighten)\\b.*\\bbass\\b.*\\b(?:to|with)\\b.*\\bkick\\b|\\b(?:write|make|build|create|generate|give me)\\b.*\\bbass\\b.*\\b(?:fit\\w*|match\\w*|around|against|with)\\b.*\\bkick\\b") &&
                    !rx(s, "\\bsidechain|\\bduck|\\bpump|\\bphase|\\bpolarity|\\beq\\b|\\bcarv|\\bclash|\\bfight|\\bmud|\\bmask|\\bmake room|\\blevels?\\b|\\bvolume|\\bloud|\\bglue\\b");
  const bool var = rx(s, "\\b(b version|b-version|b section|variation|variations|vary|varied|a variant|so (?:the )?\\d+ bars? (?:do ?n[o']?t|don'?t) repeat|not repeat|stop repeating|alternate (?:version|take)|second version)\\b") &&
                   !rx(s, "\\bsidechain|\\bduck|\\bvelocit|\\bhumani[sz]|\\bswing\\b|\\btiming\\b|\\bglue\\b") && !(st.lastSkill == "write" && rx(s, "^(another|one more|different|new) variation$"));
  const bool space = rx(s, "\\b(?:how many|which|what) (?:reverbs?|delays?|spaces?) (?:should|do i need|to use|would you|are best)\\b|\\bshared (?:spaces?|reverbs?|rooms?)|\\breverb (?:design|bus|returns?)|\\b(?:two|2|three|3) (?:shared )?(?:reverbs?|spaces)\\b|(?:one|a) reverb (?:for|on) (?:everything|all|the mix)|instead of (?:a )?reverb on every|replace the reverbs?|reverbs? (?:on|for) every track|set up (?:the )?(?:reverbs?|reverb and delay)");
  const bool arr = !rx(s, "\\bchords?\\b") && rx(s, "\\b(arrange|arrangement|full song|whole song|into a song|song structure|structure (it|this|my)|make (it|this) a (song|track))\\b");
  if (!tr && !bass && !var && !space && !arr) return "";
  if (isQuestion(s)) {
    if (st.ai.assistant.hasKey()) return "";
    if (space) return "Two or three shared returns (a short room, a hall, an echo in time with the song) instead of a reverb on every track: the parts sit in one space, the mix stays clear and the CPU stays low. Say “set up shared spaces”.";
    if (bass) return "A bass locked to the kick plays against its pattern so the two never fight for the same low frequencies: in the gaps after each kick, together with it (short), or leading into it. Say “lock the bass to the kick”.";
    if (var) return "A B version keeps the notes and the feel but moves the rhythm, turns the chords over, or lifts half a bar an octave with fewer notes, so 16 bars do not repeat. Select the clip and say “make a B version”.";
    if (tr) return "A transition tells the listener a new part is coming: take energy away (a gap, a closing filter) or add it (fill, riser, reverse tail) in the last one or two bars, then land everything at full level on the downbeat. Say for example “transition into bar 17”.";
    return "Arrangements run in 8, 16 or 32 bars: a club track is intro 16, groove 16, breakdown 16, build 8, drop 16, break 8, drop 16, outro 16. Kick and bass leave in breakdowns and risers lead into drops. “Arrange my loop” builds it from your loop; “arrange as a trance track” picks the style.";
  }
  if (space) return spaces(st, rx(s, "\\b(two|2)\\b") && !rx(s, "\\b(three|3)\\b"), rx(s, "\\b(replace|instead of|remove|clean up|consolidate|bypass|every track|each track)\\b"));
  if (bass) {
    BassAsk q;
    if (rx(s, "\\b(gap|between|offbeat|off-beat)")) q.kinds.push_back("gap");
    if (rx(s, "\\b(on the kick|with the kick|tight|unison)")) q.kinds.push_back("hit");
    if (rx(s, "\\b(push|anticipat|leading|into the kick)")) q.kinds.push_back("push");
    q.bars = intIn(s, "(\\d+)\\s*bars?");
    q.bar = intIn(s, "\\bfrom bar\\s*(\\d+)");
    return bassLock(st, q);
  }
  if (var) {
    std::vector<std::string> kinds;
    for (auto& [id, p] : {std::pair{"rhythm", "shift|rhythm|syncop"}, {"invert", "invert|inversion|voicing"}, {"octave", "octave|fewer|sparser|less notes"}, {"ghost", "ghost"}, {"thin", "thinner"}, {"turn", "turnaround"}}) if (rx(s, p)) kinds.push_back(id);
    const std::string out = variation(st, "", kinds, rx(s, "another|again|different") ? 2 : 1);
    return out.rfind("Drum variations", 0) == 0 || out.rfind("Variations:", 0) == 0 ? variation(st, "", {}, 1) : out;  // a kind the clip cannot have: all of its own
  }
  if (tr) {
    TrAsk q;
    q.bar = intIn(s, "\\bbars?\\s*(\\d+)");
    if (!q.bar) q.bar = intIn(s, "\\b(?:into|at|before)\\s+(\\d+)\\b");
    for (auto& [id, p] : kParts) if (rx(s, p)) q.parts.push_back(id);
    q.bars = rx(s, "\\b(2|two)\\s*bars?\\b") ? 2 : rx(s, "\\b(4|four)\\s*bars?\\b") ? 4 : 1;
    if (rx(s, "\\bhalf a beat\\b")) q.gap = .5;
    if (rx(s, "(\\d+(?:\\.\\d+)?|half a|half|one|two|a)[\\s-]*(beat|bar)s?[\\s-]+(?:long )?(?:drum |snare |tom )?(?:fill|roll)", m)) q.fill = beatsWord(m[1]) * (m[2] == "bar" ? 4 : 1);
    if (rx(s, "tape.?stop\\s*(?:of|for)?\\s*(\\d+(?:\\.\\d+)?|half a|one|two|three|four)\\s*(beat|bar)s?", m)) q.tape = beatsWord(m[1]) * (m[2] == "bar" ? 4 : 1);
    return transitions(st, q);
  }
  return arrange(st, s, intIn(s, "\\bfrom bar\\s*(\\d+)"));
}

std::vector<std::string> strings(const Json& in, const char* k) {
  std::vector<std::string> out;
  if (const Json* j = in.find(k)) for (auto& x : j->a) out.push_back(lowerText(x.str()));
  return out;
}

}  // namespace

void addArrangeSkills(Studio& st) {
  Studio* S = &st;
  Skill s;
  s.id = "arrange";
  s.title = "Arranging";
  s.menu = {{"Arrange", "Transitions", "Transition into bar 17"}, {"Arrange", "Transitions", "Add a 2 bar fill into bar 9"}, {"Arrange", "Transitions", "Filter sweep into bar 17"},
            {"Arrange", "Transitions", "Silence gap before bar 17"}, {"Arrange", "Transitions", "Tape stop and fill into bar 17"}, {"Arrange", "Transitions", "Riser and crash into bar 17"},
            {"Arrange", "Variations", "Make a B version"}, {"Arrange", "Variations", "Make a B version with a rhythm shift"}, {"Arrange", "Variations", "Make a B version with inverted chords"},
            {"Arrange", "Variations", "Make a B version, octave and fewer notes"}, {"Arrange", "Whole song", "Arrange my loop"}, {"Arrange", "Whole song", "Arrange it as a club track"},
            {"Arrange", "Whole song", "Arrange it as an EDM track"}, {"Arrange", "Whole song", "Arrange it as a drum and bass track"}, {"Arrange", "Whole song", "Arrange it as a trance track"},
            {"Arrange", "Whole song", "Arrange it as a pop song form"}, {"Arrange", "Whole song", "Arrange it as a lo-fi track"},
            {"Write", "Bass", "Lock the bass to the kick"}, {"Write", "Bass", "Lock the bass to the kick, between the kicks"}, {"Write", "Bass", "Lock the bass to the kick, tight"},
            {"Mix", "Spaces", "Set up shared spaces"}, {"Mix", "Spaces", "Set up two shared spaces"}, {"Mix", "Spaces", "Replace the reverbs with shared spaces"}};
  s.local = [S](const std::string& t) { return rule(*S, t); };
  s.sys = [] {
    return std::string("Arranging: transitions, bass_lock, variation and spaces each build up to three versions to compare (A is on, switch with compare); arrange_song turns the loop into a full structure. "
                       "Bars count from 1. Never use them to answer a question.");
  };
  s.tools = {
      {"transitions", "Build versions of a transition into a bar (the downbeat the new part starts on). parts: fill, crash, reverse, riser, sweep, tape, gap, impact; none = three ready combinations.",
       toolSchema({{"bar", "number", "the downbeat"}, {"parts", "strings", ""}, {"bars_before", "number", "length of a sweep or riser, default 1"}, {"fill_beats", "number", ""}, {"gap_beats", "number", ""}, {"tape_beats", "number", ""}, {"variants", "number", "1..3"}}, {"bar"}),
       [S](const Json& in) {
         TrAsk q;
         q.bar = (int)in.getNum("bar", 0);
         q.bars = std::clamp((int)in.getNum("bars_before", 1), 1, 16);
         q.fill = in.getNum("fill_beats", 0);
         q.gap = in.getNum("gap_beats", 0);
         q.tape = in.getNum("tape_beats", 0);
         q.variants = (int)in.getNum("variants", 3);
         for (auto& p : strings(in, "parts")) for (auto& [id, x] : kParts) if (p == id) q.parts.push_back(id);
         return transitions(*S, q);
       }},
      {"bass_lock", "Write a bass line against the kick pattern as versions: gap (between the kicks), hit (on the kick, short), push (into the kick). Keeps the notes of the bass line that is there, else the chord lane's roots, else the key. Needs drums.",
       toolSchema({{"track", "string", "bass track; default the selected or first one"}, {"start_bar", "number", ""}, {"bars", "number", "default the loop or 8"}, {"kinds", "strings", "gap, hit, push"}}),
       [S](const Json& in) {
         BassAsk q;
         const auto t = S->trackArgs(in, "track");
         if (!in.get("track").empty() && t.empty()) return std::string("No such track.");
         if (!t.empty()) q.track = t[0];
         q.bar = (int)in.getNum("start_bar", 0);
         q.bars = (int)in.getNum("bars", 0);
         q.kinds = strings(in, "kinds");
         return bassLock(*S, q);
       }},
      {"variation", "Make B versions of a MIDI clip right after it: rhythm, invert, octave (drum clips: ghost, thin, turn).", toolSchema({{"clip", "string", "clip id; default the open or selected clip"}, {"kinds", "strings", ""}, {"seed", "number", ""}}),
       [S](const Json& in) { return variation(*S, in.get("clip"), strings(in, "kinds"), std::max(1, (int)in.getNum("seed", 1))); }},
      {"spaces", "Shared Room, Hall and Echo returns in time with the song, sends by role (kick and bass dry), three sizes to compare.", toolSchema({{"two", "boolean", "only room and echo"}, {"replace_track_reverbs", "boolean", "bypass reverbs on single tracks"}}),
       [S](const Json& in) { return spaces(*S, argOn(in, "two"), argOn(in, "replace_track_reverbs")); }},
      {"arrange_song", "Turn the loop (loop range, else the busiest 8 bars) into a full arrangement with sections, risers, impacts, a snare roll and filter sweeps. A song up to 32 bars is rebuilt from bar 1; a longer one gets it after its end.",
       toolSchema({{"style", "string", "club, edm, bass, dnb, trance, song, lofi; default by tempo"}, {"start_bar", "number", ""}}), [S](const Json& in) { return arrange(*S, in.get("style"), (int)in.getNum("start_bar", 0)); }}};
  st.ai.skills.add(std::move(s));
}

}  // namespace fn::ai
