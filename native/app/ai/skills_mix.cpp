// Fortuan Native: the assistant's sidechain and glue skill, and the routing tools (studio.h).
// Every way to make one sound give way to another (S1..S18) and to make parts move as one (G1..G16) is a recipe: what it is
// called, when it is the right one, and how it is built from the app's own devices. A request builds up to four of them as
// versions to compare. Thresholds are starting points; nothing is measured here.
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>

#include "ai/ai.h"
#include "core/safe_text.h"
#include "ai/rx.h"
#include "ai/studio.h"
#include "devices/catalog.h"
#include "edits.h"
#include "song/song.h"

namespace fn::ai {
namespace {

struct Recipe {
  const char *id, *name, *when;
  bool glue, needsKey, info;  // info: explained, not built automatically
};
const Recipe kRecipes[] = {
    {"S1", "Keyed compressor", "A classic pump that follows the real kick, also when the kick pattern changes.", false, true, false},
    {"S2", "Ducker", "The same pump with hold, curve and look-ahead: cleaner and easier to shape than a compressor.", false, true, false},
    {"S3", "Volume Shaper", "Kick on every beat: the tightest, most even duck, no latency; it does not follow the kick level.", false, true, false},
    {"S4", "Tempo pump", "Pads and chords that should breathe as an effect, locked to the tempo.", false, false, false},
    {"S5", "Ghost trigger", "A pump in a rhythm no track plays (off-beats), or a steady pump while the kick drops out: a silent trigger track drives a Ducker.", false, true, false},
    {"S6", "Multiband ducking", "Only the lows clash: the low band ducks hard under the kick, the top stays.", false, true, false},
    {"S7", "Dynamic EQ", "The most transparent: one narrow dip exactly where the trigger lives, only while it plays.", false, true, false},
    {"S8", "Spectral ducking", "Make room for the trigger without choosing frequencies.", false, true, false},
    {"S9", "Keyed Resonance Suppressor", "Finer than spectral ducking: only the partials where both sounds collide move, moment by moment.", false, true, false},
    {"S10", "Keyed Transient Shaper", "The shortest duck of all: only the first milliseconds of this sound duck under each hit, the body stays.", false, true, false},
    {"S11", "Softer attack (no key)", "Kick fit without ducking: soften the attack of the sound that fights.", false, false, false},
    {"S12", "Keyed gate", "Rhythmic chop, or a part that should only sound with the trigger.", false, true, false},
    {"S13", "Envelope follower", "The trigger moves any knob (opens a filter, lowers a reverb): add a Sidechain modulator to that device.", false, true, true},
    {"S14", "Reverb and delay ducking", "The space stays out of the way while the dry sound plays and blooms after it.", false, false, false},
    {"S15", "Mid/side ducking", "Only the centre ducks under the vocal or kick, the sides stay wide.", false, true, false},
    {"S16", "Elbow room", "Balance, not effect: the music moves 1 to 2 dB under the vocal or drums.", false, true, false},
    {"S17", "Detector shaping", "A bus compressor pumping from the bass, or a long kick tail over-triggering: the key is high-passed and taken before its effects.", false, true, false},
    {"S18", "Delayed trigger", "The duck lands late for a bouncy feel: a ghost trigger whose notes start late.", false, true, true},
    {"G1", "Gentle bus compression", "Parts that should move as one: slow, soft compression on the group.", true, false, false},
    {"G2", "Drum bus punch", "Drums that should hit together: the attack passes, the body tightens.", true, false, false},
    {"G3", "Parallel compression", "Density and sustain while the hits stay natural: a crushed copy under the dry sound.", true, false, false},
    {"G4", "One shared room", "A short room on a return fed lightly from every part, so low you only miss it when it is off.", true, false, false},
    {"G5", "Shared saturation", "One shared colour and density on the group; lows almost clean.", true, false, false},
    {"G6", "Soft clip", "Density on a drum bus: the tallest peaks rounded by 1 to 2 dB.", true, false, false},
    {"G7", "Common ducking", "Everything musical dips 1 to 3 dB with the kick, so the parts feel bonded to the beat.", true, true, false},
    {"G8", "Light OTT", "Even out a synth or music bus a little, band by band.", true, false, false},
    {"G9", "Softer transients", "Hits stop poking out of the group, and a compressor after it works more gently.", true, false, false},
    {"G10", "Smooth build-up", "Layered sounds pile up resonances: a soft Resonance Suppressor on the group.", true, false, false},
    {"G11", "One gentle bus EQ", "One or two broad moves of 1 to 2 dB on the group; more belongs on the source.", true, false, true},
    {"G12", "Shared stereo picture", "Lows mono, mids tight, highs a little wider, for the whole group.", true, false, false},
    {"G13", "Shared echo", "One ducked echo return fed lightly from every part.", true, false, false},
    {"G14", "Top-down on the master", "Gentle compression and saturation on the master, switched on early so you mix into it.", true, false, false},
    {"G15", "Room keyed to the snare", "The room pumps with the backbeat: its return is compressed by the snare.", true, false, false},
    {"G16", "Drum Bus", "One kit, one sound: a little drive, firmer hits and a tighter low end on the drum group.", true, false, false}};
const Recipe* recipe(const std::string& id) {
  for (auto& r : kRecipes) if (id == r.id) return &r;
  return nullptr;
}

// is the kick on every beat (then a drawn curve is the tidiest duck)?
bool kickRegular(const Edit& e, const std::string& id) {
  const int t = e.track(id);
  if (t < 0) return false;
  const Value& T = e.tracks[(size_t)t];
  const bool kick = roleOf(T) == "kick";
  const int pad = padOf(T, "k");
  std::set<int> on;
  for (auto& c : listOf(T.get("clips"))) {
    if (c.get("mute").boolean()) continue;
    for (auto& n : notesOf(c)) if (std::abs(n.s - std::round(n.s)) < .02 && (kick || n.p == pad)) on.insert((int)std::lround(n.s));
  }
  if (on.size() < 4) return false;
  int gaps = 0, last = *on.begin() - 1;
  for (int b : on) { gaps += b - last != 1; last = b; }
  return gaps <= (double)on.size() * .15;
}

struct Job {
  std::vector<std::string> targets;
  std::string key;             // the trigger track ("" = none)
  double amount = 1;
  double beatMs = 500, bpm = 120;
  std::string setId;           // parts several versions share get ids from it
  std::string group;           // glue: the group's id
};

// one recipe, built on `e`; the note says what was done, a text in `err` says why it cannot be done here
std::string build(const std::string& id, const Job& j, Edit& e, std::string& err) {
  const double a = j.amount, beat = j.beatMs;
  const Recipe* R = recipe(id);
  auto at = [&](const std::string& x) { return e.track(x); };
  auto name = [&](const std::string& x) { return e.name(at(x)); };
  auto rnd = [](double v, double lo, double hi) { return vNum(std::round(std::clamp(v, lo, hi))); };
  const std::string keyRole = j.key.empty() ? "" : roleOf(e.tracks[(size_t)at(j.key)]);
  const bool voc = keyRole == "vocal" || keyRole == "lead", low = keyRole == "kick" || keyRole == "sub";
  if (!R || R->info) { err = R ? std::string(R->name) + " is set up by hand: " + R->when : "unknown recipe " + id; return ""; }
  if (R->needsKey && j.key.empty()) { err = "which track should trigger it? For example “to the kick”"; return ""; }
  auto keyed = [&](const std::string& t, const std::string& fx, const std::string& key, const char* tap = "fx") {
    if (e.feeds(t, key)) { err = name(t) + " already plays into " + name(key) + ", so this would make a loop"; return; }
    if (tap[0] == 'd') e.setParam(at(t), fx, "src", vStr(key));  // the Ducker names its source itself
    else {
      fm::ObjBuilder o;
      o.set(fm::key("src"), vStr(key));
      o.set(fm::key("tap"), vStr(tap));
      e.setParam(at(t), fx, "sc", o.build());
    }
  };
  auto each = [&](const char* type, const char* preset, const Params& p, const char* tap = "fx") {
    for (auto& t : j.targets) {
      const std::string f = e.addFx(at(t), type, preset, p);
      if (tap) keyed(t, f, j.key, tap);
    }
  };
  auto duck = [&](const std::string& t, const char* preset, double amt, const std::string& key, double release) {
    const std::string f = e.addFx(at(t), "duck", preset, {{"amt", rnd(amt, 5, 100)}});
    if (release > 0) e.setParam(at(t), f, "rl", rnd(release, 60, 600));
    keyed(t, f, key, "d");
  };
  // ---- sidechain
  if (id == "S1") { each("comp", "", {{"threshold", vNum(-30)}, {"ratio", vNum(std::clamp(8 * a, 3., 16.))}, {"attack", vNum(1)}, {"release", rnd(beat * .5, 60, 600)}, {"knee", vNum(6)}, {"makeup", vNum(0)}, {"rms", vNum(0)}}); return fmtNum(std::clamp(8 * a, 3., 16.)) + ":1 from -30 dB, released by the next half beat"; }
  if (id == "S2") {
    for (auto& t : j.targets) {
      const std::string r = roleOf(e.tracks[(size_t)at(t)]);
      const bool fast = (r == "bass" || r == "sub") && j.bpm >= 135;
      duck(t, fast ? "bass" : a > 1.2 ? "pump" : "kick", 75 * a, j.key, fast ? 0 : std::clamp(beat * .45, 60., 500.));
    }
    return fmtNum(std::min(100., 75 * a), 0) + " %, back to full before the next beat";
  }
  if (id == "S3") {
    if (!kickRegular(e, j.key)) { err = "the kick is not on every beat, so a drawn curve would duck where nothing plays"; return ""; }
    each("ftvs", a < .8 ? "kgentle" : "k4", {{"depth", rnd(85 * a, 20, 100)}}, nullptr);
    return "drawn curve, every beat";
  }
  if (id == "S4") { each("shaper", a > 1.2 ? "scdeep" : a < .8 ? "sc4s" : "sc4", {{"depth", rnd(100 * a, 20, 100)}}, nullptr); return "locked to the tempo"; }
  if (id == "S5") {
    const int g = e.addInstrument("kick", "Ghost trigger", j.setId + "ghost");
    e.set(g, "vol", vNum(0));
    std::vector<GNote> ns;
    double end = 16;
    for (auto& t : j.targets) for (auto& c : listOf(e.tracks[(size_t)at(t)].get("clips"))) end = std::max(end, numOf(c.get("start")) + numOf(c.get("len")));
    end = std::ceil(std::min(end, 1024.) / 4) * 4;
    for (double b = 0; b < end; ++b) ns.push_back({b + .5, .1, 36, .9});
    e.addClip(g, 0, end, "Off-beats", ns);
    for (auto& t : j.targets) duck(t, "kick", 75 * a, e.id(g), 0);
    return "driven by a silent off-beat track “Ghost trigger”: edit its notes to change the rhythm";
  }
  if (id == "S6") { each("mband", "", {{"mode", vStr("multi")}, {"x1", vNum(180)}, {"t1", vNum(-36)}, {"r1", vNum(std::clamp(8 * a, 2., 20.))}, {"a1", vNum(1)}, {"l1", rnd(beat * .4, 30, 600)}, {"t2", vNum(-30)}, {"r2", vNum(std::clamp(2 * a, 1., 6.))}, {"a2", vNum(5)}, {"l2", rnd(beat * .4, 30, 600)}, {"t3", vNum(0)}, {"r3", vNum(1)}, {"out", vNum(0)}}); return "under 180 Hz ducks, the top stays"; }
  if (id == "S7") {
    struct Dip { double f, dr; };
    const std::vector<Dip> dips = voc ? std::vector<Dip>{{400, -3 * a}, {2500, -3 * a}} : std::vector<Dip>{{keyRole == "snare" ? 200. : 55., -8 * a}};
    for (auto& t : j.targets) {
      const std::string f = e.addFx(at(t), "eq", "", {});
      int b = 2;
      for (auto& d : dips) e.setBand(at(t), f, b++, {{"t", vStr("peaking")}, {"f", vNum(d.f)}, {"q", vNum(1.2)}, {"g", vNum(0)}, {"on", vBool(true)}, {"dyn", vNum(1)}, {"dr", vNum(std::round(d.dr * 10) / 10)}, {"th", vNum(-30)}});
      keyed(t, f, j.key);
    }
    return voc ? "dips near 400 Hz and 2.5 kHz, at most " + fmtNum(3 * a) + " dB" : "dip at " + fmtNum(dips[0].f) + " Hz, at most " + fmtNum(8 * a) + " dB";
  }
  if (id == "S8") { for (auto& t : j.targets) duck(t, "mxspec", (voc ? 50 : 85) * a, j.key, 0); return "band by band, " + fmtNum(std::min(100., (voc ? 50 : 85) * a), 0) + " %"; }
  if (id == "S9") { each("reson", "", {{"depth", rnd(60 * a, 10, 100)}, {"lo", vNum(low ? 40 : voc ? 300 : 80)}, {"hi", vNum(low ? 400 : voc ? 6000 : 12000)}, {"att", vNum(5)}, {"rel", rnd(beat * .35, 40, 600)}, {"mode", vStr("hard")}}); return std::string("only where both collide, ") + (low ? "40 to 400 Hz" : voc ? "300 Hz to 6 kHz" : "80 Hz to 12 kHz"); }
  if (id == "S10") { each("trans", "", {{"attack", rnd(-70 * a, -100, -10)}, {"sustain", vNum(0)}, {"focus", vStr(keyRole == "kick" ? "low" : "full")}, {"look", vNum(2)}}); return "only the first milliseconds"; }
  if (id == "S11") { each("trans", "", {{"attack", rnd(-30 * a, -100, -5)}, {"sustain", vNum(5)}, {"focus", vStr("low")}}, nullptr); return "no trigger needed"; }
  if (id == "S12") { each("gate", "", {{"thr", vNum(-30)}, {"att", vNum(1)}, {"hold", vNum(40)}, {"rel", rnd(beat * .25, 60, 400)}, {"floor", vNum(a > 1.2 ? -80 : a < .8 ? -12 : -24)}}); return "opens with the trigger"; }
  if (id == "S14") {
    std::vector<std::string> rets;
    std::string src = j.key;
    for (auto& t : j.targets) {
      if (e.kind(at(t)) == "return") { rets.push_back(t); continue; }
      if (src.empty()) src = t;
      if (const fm::ObjRep* s = e.tracks[(size_t)at(t)].get("sends").obj())
        for (uint32_t i = 0; i < s->size(); ++i) {
          const std::string& r = fm::keyText(s->keyAt(i));
          if (numOf(s->valAt(i)) > 0 && at(r) >= 0 && !std::count(rets.begin(), rets.end(), r)) rets.push_back(r);
        }
    }
    if (rets.empty()) { err = "there is no reverb or delay return to duck (say “set up shared spaces” first)"; return ""; }
    if (src.empty()) { err = "which track should the space duck under?"; return ""; }
    for (auto& r : rets) {
      const std::string f = e.addFx(at(r), "duck", "", {{"amt", rnd(50 * a, 10, 100)}, {"th", vNum(-30)}, {"at", vNum(10)}, {"hd", vNum(80)}, {"rl", rnd(beat * .8, 250, 600)}, {"fo", vStr("all")}});
      e.setParam(at(r), f, "src", vStr(src));
    }
    return "the space ducks under " + name(src);
  }
  if (id == "S15") { each("mband", "", {{"mode", vStr("ms")}, {"t1", vNum(-34)}, {"r1", vNum(std::clamp(4 * a, 1.5, 12.))}, {"a1", vNum(2)}, {"l1", rnd(beat * .4, 30, 600)}, {"t2", vNum(0)}, {"r2", vNum(1)}, {"out", vNum(0)}}); return "centre only"; }
  if (id == "S16") { each("comp", "", {{"threshold", vNum(-26)}, {"ratio", vNum(std::clamp(2 * a, 1.3, 3.))}, {"attack", vNum(10)}, {"release", vNum(200)}, {"knee", vNum(10)}, {"makeup", vNum(0)}, {"rms", vNum(50)}}); return "meant for 1 to 2 dB: turn the threshold until the meter shows it"; }
  if (id == "S17") { each("comp", "", {{"threshold", vNum(-28)}, {"ratio", vNum(std::clamp(6 * a, 2., 12.))}, {"attack", vNum(2)}, {"release", rnd(beat * .45, 60, 500)}, {"knee", vNum(6)}, {"makeup", vNum(0)}, {"hpf", vNum(120)}}, "pre"); return "key high-passed at 120 Hz, taken before its effects"; }
  // ---- glue, on the group
  const int g = at(j.group);
  auto bus = [&](const char* preset, double over, const Params& p) {  // over = dB the loud parts of a bus near -14 dB sit above the threshold
    Params q{{"thr", rnd(-14 - over, -40, 0)}, {"makeup", vNum(0)}};
    q.insert(q.end(), p.begin(), p.end());
    e.addFx(g, "glue", preset, q);
  };
  if (id == "G1") { bus("gentle", 3 * a, {{"ratio", vStr("2")}, {"att", vStr("30")}, {"rel", vStr("auto")}, {"hpf", vNum(100)}}); return "2:1, 30 ms attack, meant for 1 to 2 dB"; }
  if (id == "G2") { bus("punch", 4.5 * a, {{"ratio", vStr("4")}, {"att", vStr("30")}, {"rel", vStr("0.1")}, {"hpf", vNum(60)}}); return "4:1, 30 ms attack so the hit passes, meant for 3 to 4 dB"; }
  if (id == "G3") {
    const double mix = std::round(std::clamp(40 * a, 15., 70.));
    bus("", 18, {{"ratio", vStr("10")}, {"att", vStr("0.3")}, {"rel", vStr("0.1")}, {"mix", vNum(mix)}});
    return "crushed copy at " + fmtNum(mix) + " %";
  }
  if (id == "G5") { e.addFx(g, "sat", "", {{"d1", vNum(2)}, {"d2", rnd(6 * a, 2, 30)}, {"d3", rnd(5 * a, 2, 25)}, {"mix", vNum(45)}, {"out", vNum(0)}}); return "lows almost clean"; }
  if (id == "G6") { e.addFx(g, "clip", "", {{"gain", vNum(std::round(20 * a) / 10)}, {"knee", vNum(60)}}); return "peaks rounded"; }
  if (id == "G8") { e.addFx(g, "ott", "", {{"depth", rnd(18 * a, 5, 40)}}); return "depth " + fmtNum(std::round(std::clamp(18 * a, 5., 40.))) + " %"; }
  if (id == "G9") { e.addFx(g, "trans", "", {{"attack", rnd(-20 * a, -60, -5)}, {"sustain", vNum(0)}}, true); return "hits softer"; }
  if (id == "G10") { e.addFx(g, "reson", "", {{"depth", rnd(25 * a, 10, 60)}, {"mode", vStr("soft")}, {"lo", vNum(100)}, {"hi", vNum(12000)}}); return "soft mode"; }
  if (id == "G12") { e.addFx(g, "imager", "", {{"bmono", vBool(true)}, {"x1", vNum(120)}, {"w2", vNum(90)}, {"w3", vNum(105)}, {"w4", rnd(100 + 15 * a, 100, 140)}}); return "mono under 120 Hz"; }
  if (id == "G16") { e.addFx(g, "dbus", "warm", {{"drive", rnd(20 * a, 5, 60)}, {"trans", rnd(15 * a, 0, 45)}}); return "drive " + fmtNum(std::round(std::clamp(20 * a, 5., 60.))) + " % and firmer hits on " + e.name(g); }
  if (id == "G14") {
    e.addFx(-1, "glue", "master", {{"thr", rnd(-12 - 3 * a, -40, 0)}, {"makeup", vNum(0)}, {"range", vNum(6)}});
    e.addFx(-1, "sat", "", {{"d1", vNum(2)}, {"d2", vNum(5)}, {"d3", vNum(4)}, {"mix", vNum(35)}, {"out", vNum(0)}});
    return "on the master, half strength";
  }
  if (id == "G7") {
    int n = 0;
    for (auto& t : j.targets) {
      if (t == j.key || isDrumRole(roleOf(e.tracks[(size_t)at(t)]))) continue;
      duck(t, "soft", 25 * a, j.key, 0);
      ++n;
    }
    if (!n) err = "there is nothing musical to duck in that selection";
    return std::to_string(n) + " part" + (n == 1 ? " dips" : "s dip") + " with the kick";
  }
  // a shared return, fed from every part
  auto feed = [&](int r, double level) {
    const std::string rid = e.id(r);
    for (auto& t : j.targets) if (e.kind(at(t)) != "return") e.send(at(t), rid, level);
    return "send " + fmtNum(level * 100, 0) + " % from each part";
  };
  if (id == "G4") return feed(e.addReturn("hall", "Glue room", {{"decay", vNum(.9)}, {"pdl", vNum(15)}, {"lowcut", vNum(250)}, {"damp", vNum(6000)}, {"size", vNum(.7)}}, j.setId + "room"), std::clamp(.15 * a, .05, .35));
  if (id == "G13") return "ducked echo, " + feed(e.addReturn("delay", "Glue echo", {{"feedback", vNum(30)}, {"lowcut", vNum(300)}, {"highcut", vNum(5000)}, {"duck", vNum(40)}}, j.setId + "echo"), std::clamp(.12 * a, .04, .3));
  if (id == "G15") {
    std::string sn;
    for (auto& t : e.tracks) if (sn.empty() && roleOf(t) == "snare") sn = textOf(t.get("id"));
    if (sn.empty()) { err = "there is no snare or clap track to key the room from"; return ""; }
    const int r = e.addReturn("hall", "Snare room", {{"decay", vNum(1.1)}, {"pdl", vNum(10)}, {"lowcut", vNum(250)}, {"damp", vNum(6500)}}, j.setId + "snroom");
    const std::string rid = e.id(r), f = e.addFx(r, "comp", "", {{"threshold", vNum(-30)}, {"ratio", vNum(4)}, {"attack", vNum(5)}, {"release", rnd(beat * .5, 80, 400)}, {"makeup", vNum(0)}});
    const std::string s = feed(r, std::clamp(.18 * a, .05, .4));
    keyed(rid, f, sn);
    return "the room pumps with " + name(sn) + ", " + s;
  }
  err = "unknown recipe " + id;
  return "";
}

struct Ask {
  bool glue = false;
  std::vector<std::string> targets, recipes;
  std::string key;
  double amount = 1;
};

std::string makeSet(Studio& st, Ask q) {
  song::Song* s = st.song();
  if (!s) return "Open a song first.";
  Edit base(s->value());
  q.targets.erase(std::remove(q.targets.begin(), q.targets.end(), q.glue ? "" : q.key), q.targets.end());
  if (q.targets.empty()) return q.glue ? "Which tracks should I glue? Name them, for example “glue the drums”." : "Which track should duck? For example “sidechain the bass to the kick”.";
  auto role = [&](const std::string& id) { return roleOf(base.tracks[(size_t)base.track(id)]); };
  bool drums = true;
  for (auto& t : q.targets) drums = drums && (isDrumRole(role(t)) || (base.kind(base.track(t)) == "group" && rx(lowerText(base.name(base.track(t))), "drum")));
  if (q.recipes.empty()) {
    if (q.glue) q.recipes = drums ? std::vector<std::string>{"G2", "G3", "G16"} : std::vector<std::string>{"G1", "G3", "G5"};
    else q.recipes = {"S2", kickRegular(base, q.key) ? "S3" : "S9", "S7"};
  }
  if (q.recipes.size() > 4) q.recipes.resize(4);
  Job j;
  j.targets = q.targets;
  j.key = q.key;
  j.amount = q.amount;
  j.bpm = st.bpm();
  j.beatMs = 60000 / j.bpm;
  j.setId = "t" + fm::edits::newId();
  std::vector<std::string> names;
  for (auto& t : q.targets) names.push_back(base.name(base.track(t)));
  const std::string all = utf8::cut(joinText(names), 48);
  if (q.glue) {  // the group is there once, for every version that needs it
    bool need = false;
    for (auto& r : q.recipes) need = need || !(r == "G4" || r == "G7" || r == "G13" || r == "G14" || r == "G15");
    if (need) {
      const std::string g0 = textOf(base.tracks[(size_t)base.track(q.targets[0])].get("grp"));
      size_t inIt = 0, members = 0;
      for (auto& t : base.tracks) members += !g0.empty() && textOf(t.get("grp")) == g0;
      for (auto& t : q.targets) inIt += !g0.empty() && textOf(base.tracks[(size_t)base.track(t)].get("grp")) == g0;
      if (q.targets.size() == 1 && base.kind(base.track(q.targets[0])) == "group") j.group = q.targets[0];
      else if (!g0.empty() && inIt == q.targets.size() && inIt == members) j.group = g0;
      else j.group = base.id(base.group(q.targets, drums ? "Drum bus" : names.size() <= 3 ? utf8::cut(joinText(names, " + "), 28) : "Glue bus", j.setId + "grp"));
    }
  }
  VariantSet set;
  set.kind = q.glue ? "glue" : "sidechain";
  set.title = q.glue ? "Glue " + all : all + (q.key.empty() ? " duck" : " under " + base.name(base.track(q.key)));
  set.off = s->value();
  std::vector<std::string> skipped;
  for (auto& id : q.recipes) {
    Edit e = base;
    std::string err, note = build(id, j, e, err);
    const Recipe* r = recipe(id);
    if (!err.empty()) { skipped.push_back((r ? r->name : id) + std::string(": ") + err); continue; }
    set.v.push_back({r->name, note, id, e.build()});
    st.did(r->name, r->when);
  }
  if (set.v.empty()) return "Nothing was built. " + joinText(skipped, "; ") + ".";
  std::string extra;
  if (q.glue && set.v.size() > 1) extra = "The versions are not level-matched: louder often sounds better, so compare them at the same loudness.";
  if (!skipped.empty()) extra += (extra.empty() ? "" : " ") + std::string("Not built: ") + joinText(skipped, "; ") + ".";
  return st.make(std::move(set), extra);
}

std::string ways(bool glue, bool when) {
  std::string out = glue ? "Glue makes parts move as one. The ways here: " : "Sidechaining makes one sound give way while another plays. The ways here: ";
  bool first = true;
  for (auto& r : kRecipes) {
    if (r.glue != glue) continue;
    out += (first ? "" : when ? "\n" : ", ") + std::string(when && first ? "\n" : "") + r.id + " " + r.name + (when ? ": " + std::string(r.when) : "");
    first = false;
  }
  return out + (when ? "\n" : ". ") + (glue ? "Say for example “glue the drums”." : "Say for example “sidechain the bass to the kick, 3 ways”.");
}

double amountIn(const std::string& s) {
  if (rx(s, "\\b(subtle|gentle|light)(ly)?\\b")) return .6;
  if (rx(s, "\\b(heavy|hard|big|strong)\\b")) return 1.4;
  return 1;
}
size_t waysIn(const std::string& s) {
  RxGroups m;
  if (!rx(s, "\\b(two|three|four|2|3|4) (?:ways|variants|versions|options)\\b", m)) return 0;
  return m[1] == "two" || m[1] == "2" ? 2 : m[1] == "three" || m[1] == "3" ? 3 : 4;
}

std::string rule(Studio& st, const std::string& text) {
  const std::string s = trimText(lowerText(text));
  RxGroups m;
  const bool aboutGlue = rx(s, "\\bglue|\\bbus comp|\\bparallel comp|\\bgel\\b|\\bdrum ?bus\\b"), aboutDuck = rx(s, "side.?chain|\\bduck|\\bpump");
  if (!aboutGlue && !aboutDuck) return "";
  if (isQuestion(s)) {
    if (st.ai.assistant.hasKey()) return "";  // the AI answers questions in more words
    if (rx(s, "\\bdrum ?bus\\b"))
      return "The Drum Bus is one device for a whole kit on its group: a little drive for density, a transient control for firmer or softer hits, and a "
             "tighter low end, so the kit sounds like one instrument. It is not a compressor: use it for character, the Glue Compressor for movement. "
             "Say “put a drum bus on the drums”, or “glue the drums” to compare it with bus and parallel compression.";
    return ways(aboutGlue && !aboutDuck, true);
  }
  if (rx(s, "\\bways to (sidechain|duck|glue)\\b|\\b(sidechain|ducking|glue)\\b.*\\b(recipes|techniques|kinds|types)\\b")) return ways(aboutGlue && !aboutDuck, false);
  song::Song* so = st.song();
  if (!so) return "Open a song first.";
  const Edit e(so->value());
  auto named = [&](std::initializer_list<std::pair<const char*, const char*>> l) {
    std::vector<std::string> out;
    for (auto& [p, id] : l) if (rx(s, p) && !std::count(out.begin(), out.end(), id)) out.push_back(id);
    return out;
  };
  Ask q;
  q.amount = amountIn(s);
  if (rx(s, "\\bduck (?:the )?(reverb|delay|echo|hall|room|space)s? (?:under|below|to|with|for) (?:the )?(.+?)[.!]?$", m)) {
    q.targets = st.find(e, m[1]);
    q.key = st.trigger(e, m[2]);
    if (q.targets.empty()) return "There is no " + m[1] + " return to duck yet. Say “set up shared spaces” and I make one.";
    if (q.key.empty()) return "I could not find “" + m[2] + "”. Which track should the " + m[1] + " duck under?";
    q.recipes = {"S14"};
    return makeSet(st, q);
  }
  if (rx(s, "\\b(?:side.?chain|duck|pump)\\s+(?:the\\s+|my\\s+)?(.+?)\\s+(?:to|under|below|with|from|by)\\s+(?:the\\s+|my\\s+)?(.+?)(?:,|\\.|\\s+(?:in|with|using)\\b.*|\\s+(?:two|three|four|\\d)\\s+ways.*|$)", m)) {
    q.key = st.trigger(e, m[2]);
    if (q.key.empty()) return "I could not find the trigger “" + m[2] + "”. Which track should it duck under?";
    for (auto& t : st.find(e, m[1], q.key)) if (e.kind(e.track(t)) != "return") q.targets.push_back(t);
    if (q.targets.empty()) return "I could not find “" + m[1] + "”. Which track should duck?";
    q.recipes = named({{"\\bcompressor\\b", "S1"}, {"\\bducker\\b", "S2"}, {"\\bvolume shaper|drawn curve", "S3"}, {"\\btempo pump|\\blfo", "S4"}, {"\\bghost", "S5"}, {"\\bmultiband", "S6"}, {"\\bdynamic eq", "S7"},
                       {"\\bspectral", "S8"}, {"\\bresonance", "S9"}, {"\\btransient", "S10"}, {"\\bgate\\b", "S12"}, {"\\bmid.?side", "S15"}});
    if (const size_t n = waysIn(s); n && q.recipes.empty()) {
      q.recipes = kickRegular(e, q.key) ? std::vector<std::string>{"S2", "S3", "S7", "S9"} : std::vector<std::string>{"S2", "S7", "S9", "S10"};
      q.recipes.resize(n);
    }
    return makeSet(st, q);
  }
  if (!aboutGlue) return "What should duck, and under what? For example “sidechain the bass to the kick” or “duck the pads under the vocal”.";
  std::string who;
  if (rx(s, "\\bdrum ?bus\\b\\s*(?:on|to|for|over|across)\\s+(.*)$", m) || rx(s, "\\b(?:glue|bus compress(?:ion)?|parallel compress(?:ion)?|gel)\\s+(?:(?:on|to|for|over|across)\\s+)?(.*)$", m)) who = m[1];
  who = trimText(rxErase(who, "\\b(together|tracks?|please|selected|selection|the|my|these|this|with|using|by|and|a|an|in|room|reverb|saturat\\w*|clip\\w*|ott|transients?|resonance|imager|stereo|echo|delay|punch\\w*|two|three|four|\\d|ways|subtly|gentl[ey]|heav[yi]\\w*|hard|light(ly)?)\\b|[,.!]"));
  q.glue = true;
  if (!who.empty()) q.targets = st.find(e, who);
  if (q.targets.empty() && rx(s, "drum|beat")) q.targets = st.find(e, "drums");
  if (q.targets.empty() && who.empty()) {  // the tracks of the selection
    if (st.ai.bridge.selectedTracks) for (int t : st.ai.bridge.selectedTracks()) if (t >= 0 && t < (int)e.tracks.size() && e.kind(t) != "return") q.targets.push_back(e.id(t));
  }
  q.key = st.trigger(e, "");
  q.recipes = named({{"\\bparallel", "G3"}, {"\\bsaturat", "G5"}, {"\\bclip", "G6"}, {"\\bott\\b", "G8"}, {"\\btransient", "G9"}, {"\\bresonance", "G10"}, {"\\bimager|\\bstereo", "G12"}, {"\\becho|\\bdelay", "G13"}, {"\\bpunch", "G2"}, {"\\bdrum ?bus\\b", "G16"}});
  if (rx(s, "\\broom|\\breverb")) q.recipes.push_back("G4");
  return makeSet(st, q);
}

Ask fromTool(Studio& st, const Json& in, bool glue, const char* targetsKey) {
  Ask q;
  q.glue = glue;
  q.targets = st.trackArgs(in, targetsKey);
  q.amount = in.find("amount") && in.find("amount")->type == Json::Num ? std::clamp(in.getNum("amount", 1), .3, 2.) : amountIn(lowerText(in.get("amount")));
  if (const Json* r = in.find("recipes")) for (auto& x : r->a) {
    std::string id = x.str();
    for (auto& c : id) c = (char)std::toupper((unsigned char)c);
    const Recipe* rc = recipe(id);
    if (rc && rc->glue == glue) q.recipes.push_back(id);
  }
  const auto k = st.trackArgs(in, "trigger");
  if (!k.empty()) q.key = k[0];
  else if (st.song()) q.key = st.trigger(Edit(st.song()->value()), "");
  return q;
}

}  // namespace

void addMixSkills(Studio& st) {
  Studio* S = &st;
  Skills& sk = st.ai.skills;
  Skill s;
  s.id = "sidechain";
  s.title = "Sidechain and glue";
  s.menu = {{"Dynamics", "Sidechain", "Sidechain the bass to the kick, 3 ways"}, {"Dynamics", "Sidechain", "Sidechain the pads to the kick"}, {"Dynamics", "Sidechain", "Duck the music under the vocal"},
            {"Dynamics", "Sidechain", "Duck the reverb under the lead"}, {"Dynamics", "Sidechain", "Sidechain the bass to the kick with a dynamic EQ"}, {"Dynamics", "Sidechain", "Sidechain the bass to the kick with multiband ducking"},
            {"Dynamics", "Sidechain", "Sidechain the pads to the kick with a ghost trigger"}, {"Dynamics", "Sidechain", "Ways to sidechain"},
            {"Dynamics", "Glue", "Glue the drums"}, {"Dynamics", "Glue", "Glue the selected tracks"}, {"Dynamics", "Glue", "Parallel compression on the drums"}, {"Dynamics", "Glue", "Put a drum bus on the drums"},
            {"Dynamics", "Glue", "Glue the drums with a room"}, {"Dynamics", "Glue", "Glue the drums with saturation"}, {"Dynamics", "Glue", "Ways to glue"}};
  s.local = [S](const std::string& t) { return rule(*S, t); };
  s.sys = [] {
    return std::string("Sidechain and glue: list_mix_recipes gives the techniques and when each is right. sidechain and glue build one to four of them as versions to compare "
                       "(A is on; compare switches, keeps or removes them). Without a named method build three so the user can compare. Thresholds are starting points, say so.");
  };
  s.tools = {
      {"list_mix_recipes", "The sidechain (S1-S18) and glue (G1-G16) techniques: id, name, when it is the right one.", toolSchema({{"kind", "string", "sidechain | glue"}}),
       [](const Json& in) { return ways(in.get("kind") == "glue", true); }},
      {"sidechain", "Make tracks duck under a trigger track, one to four ways as versions A..D to compare. Default: Ducker, Volume Shaper or Resonance Suppressor, Dynamic EQ.",
       toolSchema({{"targets", "strings", "tracks that duck (name or id)"}, {"trigger", "string", "track to duck under; default the kick"}, {"recipes", "strings", "S ids from list_mix_recipes"}, {"amount", "string", "subtle | normal | heavy"}}, {"targets"}),
       [S](const Json& in) { return makeSet(*S, fromTool(*S, in, false, "targets")); }},
      {"glue", "Glue tracks together: groups them when needed, one to four ways as versions A..D to compare. Default: gentle bus compression, parallel compression, shared saturation (drums: punch, parallel, Drum Bus).",
       toolSchema({{"tracks", "strings", "tracks (name or id)"}, {"recipes", "strings", "G ids from list_mix_recipes"}, {"trigger", "string", "for G7"}, {"amount", "string", "subtle | normal | heavy"}}, {"tracks"}),
       [S](const Json& in) { return makeSet(*S, fromTool(*S, in, true, "tracks")); }},
      {"compare", "The newest set of versions: pick a letter to hear it, 'off' for the song without them, keep a letter, or remove. Without input: the list.",
       toolSchema({{"pick", "string", "A..D or off"}, {"keep", "string", "A..D"}, {"remove", "boolean", ""}}),
       [S](const Json& in) {
         const std::string p = lowerText(in.get("pick")), k = lowerText(in.get("keep"));
         if (argOn(in, "remove")) return S->drop();
         if (!k.empty()) return S->keep(k[0] - 'a');
         if (!p.empty()) return S->pick(p == "off" ? -1 : p[0] - 'a');
         VariantSet* v = S->set();
         if (!v) return std::string("There are no versions to compare.");
         std::string out = v->title + ":";
         for (size_t i = 0; i < v->v.size(); ++i) out += std::string(" ") + (char)('A' + i) + " " + v->v[i].name + ((int)i == v->cur ? " (on)" : "") + ";";
         return out;
       }},
      {"group_tracks", "Put tracks into one group (bus).", toolSchema({{"tracks", "strings", "tracks (name or id)"}, {"name", "string", "the group's name"}}, {"tracks"}),
       [S](const Json& in) {
         const auto ids = S->trackArgs(in, "tracks");
         if (ids.empty()) return std::string("No such tracks.");
         Edit e(S->song()->value());
         for (auto& id : ids) if (e.kind(e.track(id)) == "return") return std::string("A return cannot go into a group.");
         const int g = e.group(ids, in.get("name", "Group"));
         const std::string name = e.name(g), id = e.id(g);
         S->commit(e.build(), "Group tracks");
         return "Grouped " + std::to_string(ids.size()) + " track" + (ids.size() == 1 ? "" : "s") + " into " + name + " (id " + id + ").";
       }},
      {"add_return", "Add a return track with one effect at 100 % wet (hall, reverb, delay, tdelay, conv ...). Feed it with set_send.", toolSchema({{"effect", "string", "effect type id"}, {"name", "string", ""}}, {"effect"}),
       [S](const Json& in) {
         if (!S->song()) return std::string("Open a song first.");
         const std::string type = in.get("effect", "hall");
         const dev::DeviceDef* d = dev::Catalog::get().fx(type);
         if (!d) return "Unknown effect " + type + ".";
         Edit e(S->song()->value());
         Params p;
         if (!d->param("mix")) p.clear();
         const int r = e.addReturn(type, in.get("name", d->name), p);
         const std::string id = e.id(r), name = e.name(r);
         S->commit(e.build(), "Add a return");
         return "Added the return " + name + " (id " + id + ") with " + d->name + ".";
       }},
      {"set_send", "How much of a track goes to a return, 0..1; pre = before the fader.", toolSchema({{"track", "string", ""}, {"return", "string", ""}, {"level", "number", "0..1"}, {"pre", "boolean", ""}}, {"track", "return", "level"}),
       [S](const Json& in) {
         const auto t = S->trackArgs(in, "track"), r = S->trackArgs(in, "return");
         if (t.empty() || r.empty()) return std::string("No such track or return.");
         Edit e(S->song()->value());
         if (e.kind(e.track(r[0])) != "return") return e.name(e.track(r[0])) + " is not a return.";
         if (e.feeds(r[0], t[0])) return std::string("That send would make a loop.");
         const double lv = std::clamp(in.getNum("level"), 0., 1.);
         const int ti = e.track(t[0]);
         e.send(ti, r[0], lv);
         if (in.find("pre")) {
           const Value o = e.tracks[(size_t)ti].get("sendPre");
           e.set(ti, "sendPre", fm::objWith(o.isObj() ? o : fm::emptyObj(), fm::key(r[0]), vBool(argOn(in, "pre"))));
         }
         const std::string out = "Send from " + e.name(ti) + " to " + e.name(e.track(r[0])) + " at " + fmtNum(lv * 100, 0) + " %.";
         S->commit(e.build(), "Send level");
         return out;
       }},
      {"set_sidechain_source", "What a device on a track listens to: another track (source) or its own sound (source ''). Works for duck, comp, gate, mband, ott, eq (dynamic bands), trans, reson.",
       toolSchema({{"track", "string", ""}, {"effect", "string", "effect id or type"}, {"source", "string", ""}, {"tap", "string", "fx (after its effects) | pre"}}, {"track", "effect"}),
       [S](const Json& in) {
         const auto t = S->trackArgs(in, "track");
         if (t.empty()) return std::string("No such track.");
         Edit e(S->song()->value());
         const int ti = e.track(t[0]);
         const auto src = in.get("source").empty() ? std::vector<std::string>{} : S->trackArgs(in, "source");
         if (!in.get("source").empty() && src.empty()) return "No track “" + in.get("source") + "”.";
         std::string id, type;
         for (auto& f : listOf(e.tracks[(size_t)ti].get("fx"))) if (id.empty() && (textOf(f.get("id")) == in.get("effect") || textOf(f.get("type")) == in.get("effect"))) { id = textOf(f.get("id")); type = textOf(f.get("type")); }
         if (id.empty()) return "No such effect on " + e.name(ti) + ".";
         if (!rx(type, "^(duck|comp|gate|mband|ott|eq|trans|reson)$")) return std::string("That device has no sidechain input.");
         if (!src.empty() && e.feeds(t[0], src[0])) return e.name(ti) + " already plays into " + e.name(e.track(src[0])) + ", so this would make a loop.";
         Value v;
         if (!src.empty() && type != "duck") {
           fm::ObjBuilder o;
           o.set(fm::key("src"), vStr(src[0]));
           o.set(fm::key("tap"), vStr(in.get("tap", "fx") == "pre" ? "pre" : "fx"));
           v = o.build();
         } else if (!src.empty()) v = vStr(src[0]);
         e.setParam(ti, id, type == "duck" ? "src" : "sc", v);
         const std::string out = e.name(ti) + ": " + dev::Catalog::get().fx(type)->name + (src.empty() ? " listens to its own sound." : " listens to " + e.name(e.track(src[0])) + ".");
         S->commit(e.build(), "Sidechain source");
         return out;
       }}};
  sk.add(std::move(s));
}

}  // namespace fn::ai
