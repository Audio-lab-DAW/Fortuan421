// Fortuan Native: automation lanes and modulators for every knob (feature audit step 1, 22 Dec 2026).
//   fortuan_native_knobs_test --out DIR [--engine]      (exit 0 = every check passed)
// Real pointer events on the devices dock's dials; --engine: exports through 421Thalamus (builds with FN_ENGINE), where a lane or
// a modulator on a device knob, an instrument knob and a send must be heard, and a stem's must not open a muted track.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "ai/audio.h"
#include "arrange/arrange.h"
#include "cmds/track_menu.h"
#include "core/app_core.h"
#include "devices/dock.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "json.h"
#include "mixer/mixer.h"
#include "platform/fontmgr.h"
#include "../engine/core/mod_graph.h"
#include "song/engine.h"
#include "song/auto_random.h"
#include "song/knobs.h"
#include "song/mod_dials.h"
#include "song/sigil.h"
#include "song/tide_mod.h"
#include "song/vector_map.h"
#include "song/weather.h"
#include "song/web.h"
#include "song/song.h"

namespace fs = std::filesystem;
using namespace fn;
using fm::Value;

namespace {
int gFails = 0, gChecks = 0;
void check(bool ok, const std::string& what) {
  ++gChecks;
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what.c_str());
  if (!ok) ++gFails;
}
struct TestHost : Host {
  std::string dir;
  sk_sp<SkFontMgr> fm = makeSystemFontMgr();
  void requestFrame() override {}
  void setClipboardText(const std::string&) override {}
  std::string clipboardText() override { return {}; }
  void openFileDialog(std::function<void(std::vector<std::string>)> done) override { done({}); }
  void saveFileDialog(const std::string& s, std::function<void(std::string)> done) override { done(dir + "/" + fs::path(s).filename().string()); }
  void toggleFullScreen() override {}
  void minimize() override {}
  void quit() override {}
  std::string settingsDir() override { return dir; }
  sk_sp<SkFontMgr> fontMgr() override { return fm; }
  std::string backendName() override { return "CPU raster"; }
  double displayHz() override { return 60; }
};
Value parse(const std::string& t) { Value v; std::string e; if (!fm::json::read(t, v, e)) std::printf("json: %s\n", e.c_str()); return v; }
bool has(const std::string& s, const std::string& x) { return s.find(x) != std::string::npos; }

// a saw held for 8 beats through a low-pass filter, a kick on every beat, a reverb return nobody sends to
const char* kSong = R"({"bpm":120,"master":0,"tracks":[
 {"id":"tk","name":"Kick","kind":"inst","color":"#ff7a7a","vol":0.8,"pan":0,"inst":{"preset":"kick"},"fx":[],"sends":{},"lanes":[],
  "clips":[{"id":"ck","name":"K","start":0,"len":8,"off":0,"notes":[{"s":0,"l":0.5,"p":36,"v":1},{"s":1,"l":0.5,"p":36,"v":1},{"s":2,"l":0.5,"p":36,"v":1},{"s":3,"l":0.5,"p":36,"v":1},{"s":4,"l":0.5,"p":36,"v":1},{"s":5,"l":0.5,"p":36,"v":1},{"s":6,"l":0.5,"p":36,"v":1},{"s":7,"l":0.5,"p":36,"v":1}]}]},
 {"id":"ts","name":"Saw","kind":"inst","color":"#7a8bff","vol":0.8,"pan":0,"inst":{"preset":"saw"},"sends":{},"lanes":[],
  "fx":[{"id":"f1","type":"filter","on":true,"p":{"freq":800,"q":1}},{"id":"f0","type":"chorus","on":false,"p":{}},{"id":"f2","type":"delay","on":true,"p":{"mix":0}}],
  "clips":[{"id":"cs","name":"S","start":0,"len":8,"off":0,"notes":[{"s":0,"l":7.9,"p":48,"v":0.8}]}]},
 {"id":"rv","name":"Verb","kind":"return","color":"#4cc9f0","vol":0.8,"pan":0,"fx":[{"id":"r1","type":"reverb","on":true,"p":{"mix":100}}],"lanes":[],"clips":[]}
]})";

std::string mod(const std::string& type, const std::string& p, const std::string& pid, double d) {
  return "{\"id\":\"m1\",\"type\":\"" + type + "\",\"p\":{" + p + "},\"routes\":[{\"pid\":\"" + pid + "\",\"d\":" + std::to_string(d) + "}]}";
}
}  // namespace

constexpr double kSkyX = 0.588644981, kSkyY = -0.40530014, kSkyZ = 1.51206112;  // Weather 30 after 100 lows, 25 Dec 2026
// Tide, the modulator, without the engine
void testTide() {
  song::Song s;
  s.openValue(parse(R"({"bpm":120,"prKey":{"root":4,"scale":"major"},"tracks":[{"id":"ta","name":"A","kind":"audio","vol":0.5,"pan":0,"fx":[{"id":"f1","type":"filter","on":true,"p":{}}],"sends":{},"lanes":[],"clips":[],"mods":[
    {"id":"w1","type":"tide","p":{"sync":4,"syn":true,"key":true},"routes":[{"pid":"t:ta:vol","d":0.3},{"pid":"f:ta:f1:freq","d":0.3},{"pid":"m:ta:l1:amt","d":0.5}]},
    {"id":"l1","type":"lfo","p":{"sync":4,"syn":true,"sh":0,"amt":1},"routes":[{"pid":"m:ta:w1:wa","d":0.4}]}]}]})"), "Tide");
  const Value M = song::vmFix(s.value().get("tracks").at(0).get("mods"));
  const song::TmOut a = song::tmOut(M.at(0), 0), b = song::tmOut(M.at(0), 1), c = song::tmOut(M.at(0), 2);
  check(a.s != b.s && b.s != c.s && a.s != c.s && std::fabs(b.s - a.s) > .3, "every new float gets a place of its own (" + std::to_string(a.s) + ", " + std::to_string(b.s) + ", " + std::to_string(c.s) + ")");
  s.setTrackDevices(0, "mods", M, false);
  const Value T = s.value().get("tracks");
  const song::Knob pl = song::findKnob(T, "m:ta:w1:s@t:ta:vol"), wa = song::findKnob(T, "m:ta:w1:wa");
  check(pl && pl.label == "Place on Volume" && wa && wa.name() == "Tide 1 \xC2\xB7 Waves", "its dials and a float's Place are knobs: " + pl.label + ", " + wa.name());
  int seen = 0;
  for (const song::Knob& k : song::knobsOf(T, 0)) seen += k.pid.rfind("m:ta:w1:", 0) == 0;
  check(seen == 13 + 3 * 3, "all of them are in the list (" + std::to_string(seen) + ")");
  const std::string j = s.autoListJson(song::Song::AutoArgs{});
  check(has(j, "\"t\":\"tide\"") && has(j, "\"k\":\"wa\"") && has(j, "\"scale\":2741") && has(j, "\"span\":"), "the engine hears the water, what moves its Waves, and the scale for the filter's frequency");
  s.setSongKey("prKey", Value());
  check(!has(s.autoListJson(song::Song::AutoArgs{}), "\"span\":"), "no scale while the song has no key");
  using namespace al::tidemod;
  Sea S; S.w.ready();
  bool same = true, high = false, low = false;
  for (int i = 0; i < 400; ++i) { const double t = i / 100., v = value(S, .3, t, 0, HEIGHT); same = same && std::fabs(v - value(S, .3, t + 7, 0, HEIGHT)) < 1e-9; high = high || v > .7; low = low || v < -.7; }
  check(same && high && low, "the water is back where it was after every wave, and goes up and down");
  check(std::fabs(inKey(4.4 / 48, 48, 0xAB5) * 48 - 4) < 1e-9 && std::fabs(inKey(-1.2 / 48, 48, 0xAB5) * 48 + 1) < 1e-9 && inKey(.3, 0, 0xAB5) == .3, "In key: the scale's steps, up and down");
  S.steps = 3;
  std::set<int> on;
  for (int i = 0; i < 400; ++i) on.insert((int)std::lround(100 * value(S, .3, i / 100., 0, HEIGHT)));
  check(on == std::set<int>{-100, 0, 100}, "three steps are three heights");
}

// 25 Dec 2026: the tools and shapes behind an LFO, looping envelopes, In key, copies. The picture's formula against the engine's own
void testMovement() {
  song::Song s;
  auto open = [&](const std::string& mods) {
    s.openValue(parse(R"({"bpm":120,"prKey":{"root":9,"scale":"minor"},"chords":[{"b":0,"l":4,"r":0,"q":"maj"}],"tracks":[{"id":"ta","name":"A","kind":"inst","vol":0.5,"pan":0,"inst":{"preset":"saw"},"fx":[{"id":"f1","type":"filter","on":true,"p":{}}],"sends":{},"lanes":[],"clips":[],"mods":[)" + mods + "]}]}"), "Movement");
    return s.value().get("tracks").at(0).get("mods");
  };
  auto one = [](const std::string& id, const std::string& type, const std::string& p, const std::string& pid, const std::string& more = "") {
    return "{\"id\":\"" + id + "\",\"type\":\"" + type + "\"," + more + "\"p\":{" + p + "},\"routes\":[" + (pid.empty() ? "" : "{\"pid\":\"" + pid + "\",\"d\":1}") + "]}";
  };
  // what the engine makes of the list, at a beat
  auto engine = [&](const std::string& pid, std::vector<double>& out, double from, double step, int n) {
    al::JValue q; std::string e;
    if (!al::parseJson("[" + song::modsJson(s.value().get("tracks"), 0, pid) + "]", q, e) || q.a.empty()) return false;
    al::ModGraph G;
    const int i = G.addSource(q.a[0], [](const al::JValue&, al::ModGraph::Src& M) { M.node = 0; M.own = 0; return true; }, 120);
    if (i < 0) return false;
    G.seal();
    for (int k = 0; k < n; ++k) { al::ModGraph::Now t; t.beat = from + k * step; t.fs = t.beat / 2; t.bpm = 120; out.push_back(G.valueOf(i, t)); }
    return true;
  };
  const std::string VOL = "t:ta:vol", PAN = "t:ta:pan", FQ = "f:ta:f1:freq";
  double worst = 0; int waves = 0, off1 = 0; bool all = true;  // off1: right at a jump the two may stand on different sides of it
  const char* bases[] = {"\"sh\":0,\"sync\":2", "\"sh\":7,\"sync\":2,\"sa\":0.7", "\"sh\":8,\"sync\":1,\"sa\":0.3", "\"sh\":9,\"sync\":1", "\"sh\":10,\"sync\":4,\"sa\":0.3", "\"sh\":11,\"sync\":4", "\"mode\":2,\"sync\":1", "\"n\":7,\"gl\":0.3,\"sync\":0.5,\"st\":[1,0.2,0.6,0,0.9,0.4,0.1]"};
  for (int b = 0; b < 8; ++b)
    for (int f = 0; f < al::shop::TOOLS; ++f) {
      std::string p = bases[b];
      if (f) p += std::string(",\"f1\":\"") + al::shop::tools()[f].id + "\",\"a1\":0.6,\"f2\":\"" + al::shop::tools()[1 + (f + 4) % (al::shop::TOOLS - 1)].id + "\",\"a2\":0.3";
      const Value M = open(one("m1", b < 6 ? "lfo" : b == 6 ? "rnd" : "steps", p, VOL));
      std::vector<double> v;
      all = all && engine(VOL, v, 3, .031, 200);
      song::ModWave w(M.at(0));
      for (size_t k = 0; k < v.size(); ++k) if (const double d = std::fabs(v[k] - w.at(song::modCycles(M.at(0), 3 + k * .031))); d < .02) worst = std::max(worst, d); else { ++off1; std::printf("  wave %d tool %d at %d: %f\n", b, f, (int)k, d); }
      ++waves;
    }
  check(all && off1 < waves * 200 / 1000, "every shape and tool: the dial's picture is what the engine plays (" + std::to_string(waves) + " waves, at most " + std::to_string(worst) + " apart, " + std::to_string(off1) + " of " + std::to_string(waves * 200) + " places at a jump)");
  // started in the middle
  open(one("m1", "lfo", "\"sync\":1,\"f1\":\"spring\",\"a1\":0.8,\"f2\":\"smooth\",\"a2\":0.5", VOL));
  std::vector<double> run, cold;
  engine(VOL, run, 0, .01, 1000);
  double off = 0;
  for (int k = 100; k < 1000; k += 90) { cold.clear(); engine(VOL, cold, k * .01, .01, 1); off = std::max(off, std::fabs(cold[0] - run[(size_t)k])); }
  check(off < .012, "Spring and Smooth: the same place moves the same, wherever Play starts (" + std::to_string(off) + ")");
  open(one("m1", "lfo", "\"sync\":2,\"sh\":1", VOL) + "," + one("s1", "steps", "\"v2\":1,\"sync\":1", PAN));
  const std::string old = s.autoListJson();
  for (const char* k : {"\"f1\"", "\"f2\"", "\"v1\"", "\"v2\"", "\"sa\"", "\"loop\"", "\"up\"", "\"fast\"", "\"la\"", "\"key\":1", "\"ky\""}) check(!has(old, k), std::string("switched off, the engine hears nothing of ") + k);
  // copies
  for (const char* type : {"lfo", "rnd", "steps"}) {
    const std::string p = std::string(type) == "steps" ? "\"bi\":true,\"sync\":1,\"st\":[1,0.2,0.6,0,0.9,0.4,0.1,0.5]" : "\"sync\":2";
    open(one("a", type, p, VOL) + "," + one("b", type, "\"how\":\"later\",\"by\":0.25", PAN, "\"of\":\"a\",") + "," + one("c", type, "\"how\":\"up\"", "t:ta:gain", "\"of\":\"a\",") + "," + one("d", type, "\"how\":\"fast\"", "t:ta:width", "\"of\":\"a\","));
    std::vector<double> a, b, c, d;
    const double late = std::string(type) == "lfo" ? .5 : std::string(type) == "rnd" ? 2 : 1;   // beats: a quarter of a turn, one step
    engine(VOL, a, 0, .05, 400); engine(PAN, b, late, .05, 200); engine("t:ta:gain", c, 0, .05, 200); engine("t:ta:width", d, 0, .05, 200);
    double x = 0, y = 0, z = 0;
    for (size_t k = 0; k < 200; ++k) { x = std::max(x, std::fabs(a[k] - b[k])); y = std::max(y, std::fabs(a[k] + c[k])); z = std::max(z, std::fabs(a[2 * k] - d[k])); }
    check(x < 1e-6 && y < 1e-6 && z < 1e-6, std::string(type) + ": its copies are later, upside down, twice as fast (" + std::to_string(x) + ", " + std::to_string(y) + ", " + std::to_string(z) + ")");
  }
  {
    const Value M = open(one("a", "lfo", "\"sync\":2,\"f1\":\"fold\"", VOL) + "," + one("b", "lfo", "\"how\":\"later\",\"by\":0.5", PAN, "\"of\":\"a\",") + "," + one("l", "lfo", "\"sync\":4", "m:ta:a:ph"));
    const Value T = s.value().get("tracks");
    int seen = 0;
    for (const song::Knob& k : song::knobsOf(T, 0)) seen += k.pid.rfind("m:ta:b:", 0) == 0;
    check(seen == 2 && song::findKnob(T, "m:ta:b:by"), "a copy has two dials of its own: Later and its depth (" + std::to_string(seen) + ")");
    check(has(song::modsJson(T, 0, PAN), "\"k\":\"ph\"") && has(song::modsJson(T, 0, PAN), "\"la\":0.5"), "what moves a dial of the first one moves the copy too");
    check(song::modLoops(M, "b", "m:ta:a:ph") && song::modLoops(M, "l", "m:ta:b:by") == false, "a copy can't move the one it follows");
    const Value left = song::modsWithout(M, 0);
    check(left.size() == 2 && !left.at(0).get("of").isStr() && left.at(0).get("p").get("f1").str() == "fold" && left.at(0).get("p").get("by").num() == .5, "the first one removed: the copy keeps its movement");
    s.setTrackDevices(0, "mods", left, false);
    std::vector<double> was, now;
    engine(PAN, now, 0, .05, 100);
    open(one("a", "lfo", "\"sync\":2,\"f1\":\"fold\"", VOL) + "," + one("b", "lfo", "\"how\":\"later\",\"by\":0.5", PAN, "\"of\":\"a\","));
    engine(PAN, was, 0, .05, 100);
    double x = 0;
    for (size_t k = 0; k < 100; ++k) x = std::max(x, std::fabs(was[k] - now[k]));
    check(x < 1e-6, "and sounds the same");
  }
  // looping envelopes
  for (int loop = 0; loop < 3; ++loop) {
    al::ModGraph::Src M; al::ModGraph::SrcSt st;
    M.type = al::ModGraph::ENV; M.a = 20; M.dc = 60; M.su = .5; M.rl = 40; M.loop = loop;
    int tops = 0; double last = 0, low = 1; bool rose = false;
    for (int k = 0; k < 400; ++k) {
      al::ModGraph::envStep(M, st, k == 0, k < 300, 2.6667);
      const double v = st.lv.load();
      if (k < 300 && k > 40) low = std::min(low, v);
      if (v < last && rose && last > .8) ++tops;
      rose = v > last; last = v;
    }
    check(last == 0 && (loop ? tops > 5 && low < .1 : tops == 1 && low == .5), loop == 0 ? "an envelope goes round once" : "a looping one goes round while the note is held and ends after it (" + std::to_string(tops) + " times)");
  }
  // In key
  al::ModGraph::InKey K;
  K.lo = -24; K.span = 48; K.whole = true; K.notes.base = 0xAB5; K.notes.root = 0;
  bool on = true;
  for (int k = 0; k < 200; ++k) { const double m = std::sin(k * .13) * .4, r = K.move(.5, m, 0, 62) * 48 + 62; on = on && std::fabs(r - std::round(r)) < 1e-9 && al::SongNotes::in(0xAB5, (int)std::lround(r)); }
  check(on, "In key: a transposed note is always one of the scale");
  open(one("m1", "lfo", "\"key\":2", FQ));
  std::string j = s.autoListJson();
  check(has(j, "\"key\":2") && has(j, "\"ky\":{\"abs\":1") && has(j, "\"src\":\"chords\"") && has(j, "\"tl\":["), "the filter's frequency goes in the chords of the chord lane");
  open(one("m1", "lfo", "\"key\":1", VOL));
  check(!has(s.autoListJson(), "\"ky\""), "a volume has no key");
}

// Gain and Mix, which the app gives every device, as knobs
void testGainAndMix() {
  const auto& C = dev::Catalog::get();
  auto has2 = [&](const char* type, const char* key) { const dev::DeviceDef* d = C.fx(type); return d && d->param(key); };
  check(has2("filter", "og") && has2("filter", "omx") && has2("eq", "omx") && has2("limit", "omx"), "a filter, an EQ and a limiter have a Gain and a Mix");
  check(has2("drive", "og") && !has2("drive", "omx") && !has2("reverb", "omx"), "a drive and a reverb keep the Mix they have, and get the Gain");
  check(!has2("tuner", "omx") && !has2("sdly", "omx") && !has2("arp", "og"), "no Mix for a tuner and Sample Delay, no Gain for a note device");
  check(C.inst("saw")->param("og") && !C.inst("saw")->param("omx"), "an instrument has the Gain");
  check(C.fx("limit")->param("og")->label == "Device gain" && C.fx("filter")->param("og")->label == "Gain", "beside a Gain of its own it is called Device gain");
  int both = 0;
  std::string twice;
  for (const dev::DeviceDef& d : C.effects()) {
    both += d.blends();
    for (auto& q : d.params) if (d.blends() && (q.label == "Mix" || q.label == "Blend" || q.label == "Wet")) twice += d.type + " ";
  }
  check(both == 19 && twice.empty(), "the 18 effects without a balance of their own, and plug-ins (" + std::to_string(both) + ") " + twice);
  song::Song s;
  s.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"inst","vol":0.5,"pan":0,"inst":{"preset":"saw","og":-3},"sends":{},"clips":[],"lanes":[],
    "fx":[{"id":"f1","type":"filter","on":true,"p":{"og":6}},{"id":"f2","type":"filter","on":true,"p":{"omx":40,"olc":200,"oms":2}}],
    "mods":[{"id":"l1","type":"lfo","p":{"sync":4,"syn":true,"sh":0,"amt":1},"routes":[{"pid":"f:ta:f1:omx","d":-0.4},{"pid":"i:ta:og","d":0.1}]}]}]})"), "Gain and Mix");
  const Value T = s.value().get("tracks");
  const song::Knob g = song::findKnob(T, "f:ta:f1:og"), m = song::findKnob(T, "f:ta:f2:omx"), rest = song::findKnob(T, "f:ta:f1:omx"), in = song::findKnob(T, "i:ta:og");
  check(g && g.value == 6 && m && m.value == 40 && rest && rest.value == 100 && in && in.value == -3, "their values: what the song has, 0 dB and 100 % when it says nothing");
  int seen = 0;
  for (const song::Knob& k : song::knobsOf(T, 0)) seen += k.key == "og" || k.key == "omx" || k.key == "olc" || k.key == "ohc";
  check(seen == 9, "they are in the list of what can be automated (" + std::to_string(seen) + ")");
  const std::string j = s.autoListJson(song::Song::AutoArgs{});
  check(has(j, "\"key\":\"omx\"") && has(j, "\"key\":\"og\""), "a modulator on them goes to the engine");
  auto st = dev::devicesOfTrack(s.value().get("tracks").at(0));
  check(st.size() == 3 && st[0].v["og"] == -3 && st[1].v["og"] == 6 && st[2].v["omx"] == 40 && st[2].v["olc"] == 200 && st[2].v["oms"] == 2, "a device's state carries them");
}

// Sigil and the modulators' own dials as knobs, without the engine
void testSigil() {
  using al::sigil::KINDS;
  for (int k = 0; k < KINDS; ++k) {
    const auto P = al::sigil::shape(k);
    double most = 0, jump = 0;
    for (int i = 0; i < 1000; ++i) {
      const auto a = P->at(i / 1000.0, 0), b = P->at((i + 1) % 1000 / 1000.0, 0);
      most = std::max({most, std::fabs(a.x), std::fabs(a.y)});
      jump = std::max(jump, std::hypot(a.x - b.x, a.y - b.y));
    }
    if (most > 1.0001 || most < .5 || jump > .06) check(false, std::string("the shape ") + song::kSgShapes[k].name + " fits and is closed (" + std::to_string(most) + ", " + std::to_string(jump) + ")");
  }
  {  // a drawn line keeps its look with few points
    std::vector<double> xy;
    for (int i = 0; i <= 400; ++i) { const double a = i / 400.0 * 2 * 3.14159265358979; xy.push_back(.8 * std::sin(a)); xy.push_back(.8 * std::cos(a)); }
    const auto s = song::sgSimple(xy);
    const auto P = al::sigil::shape(s);
    double off = 0;
    for (int i = 0; i < 100; ++i) { const auto q = P->at(i / 100.0, 0); off = std::max(off, std::fabs(std::hypot(q.x, q.y) - .8)); }
    check(s.size() / 2 >= 8 && s.size() / 2 <= 64 && off < .03, "a circle drawn by hand stays one with " + std::to_string(s.size() / 2) + " points (" + std::to_string(off) + ")");
  }
  song::Song s;
  s.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"audio","vol":0.5,"pan":0,"fx":[{"id":"f1","type":"filter","on":true,"p":{}}],"sends":{},"lanes":[],"clips":[],"mods":[
    {"id":"s1","type":"sigil","p":{"sa":"star","sync":4,"syn":true},"routes":[{"pid":"t:ta:vol","d":0.3,"at":"x"},{"pid":"m:ta:l1:amt","d":0.5,"at":"y"}]},
    {"id":"l1","type":"lfo","p":{"sync":4,"syn":true,"sh":0,"amt":1},"routes":[{"pid":"t:ta:pan","d":0.4}]}]}]})"), "Sigil");
  const Value T = s.value().get("tracks");
  const song::Knob sp = song::findKnob(T, "m:ta:s1:sync"), dep = song::findKnob(T, "m:ta:s1:d@t:ta:vol");
  check(sp && sp.kind == song::Knob::Mod && sp.text(sp.base()) == "1 bar" && sp.text(1) == "1/32" && sp.name() == "Sigil 1 \xC2\xB7 Speed", "a Sigil's Speed is a knob: " + sp.name() + " " + sp.text(sp.base()));
  check(dep && std::fabs(dep.base() - .65) < 1e-9 && dep.label == "Depth on Volume", "so is how far it moves a knob: " + dep.label);
  check(!song::findKnob(T, "m:ta:s1:hz@x") && !song::findKnob(T, "m:ta:gone:sync") && !song::findKnob(T, "m:ta:s1:d@t:ta:pan"), "and nothing else is");
  int seen = 0;
  bool hz = false;
  for (const song::Knob& k : song::knobsOf(T, 0)) { seen += k.kind == song::Knob::Mod; hz = hz || k.key == "hz"; check(bool(song::findKnob(T, k.pid)) , "found again: " + k.pid); }
  check(seen == 12 + 6 + 3 + 1 && !hz, "all its dials are in the list, not the Speed in Hz while it runs in time (" + std::to_string(seen) + ")");
  check(s.setKnob("m:ta:s1:size", 1.5, false) && s.value().get("tracks").at(0).get("mods").at(0).get("p").get("size").num() == 1.5, "a dial is turned like any knob");
  check(s.setKnob("m:ta:s1:c@t:ta:vol", -.2, false) && std::fabs(song::sgOut(s.value().get("tracks").at(0).get("mods").at(0), 0).c + .2) < 1e-9, "and an output's Centre");
  song::Song::AutoArgs a;
  a.live = true;
  std::string j = s.autoListJson(a);
  check(has(j, "\"pm\":[{\"k\":\"amt\"") && has(j, "\"t\":\"sigil\"") && !has(j, "\"n\":\"ta\",\"k\":\"\""), "the engine hears that Sigil moves the LFO's Amount");
  std::vector<song::Pt> r(2);
  r[1].b = 8; r[1].v = 1;
  s.setPoints(0, "p:m:ta:l1:sync", "", r, false);
  j = s.autoListJson(a);
  check(has(j, "\"k\":\"per\"") && has(j, "\"pts\":[0,0,0,8,1,0]") && has(j, "\"list\":["), "and the lane of its Rate");
  a.held = "m:ta:l1:sync"; a.heldV = .25;
  check(has(s.autoListJson(a), "\"k\":\"per\",\"b\":0.25"), "in the hand it stands where the hand has it");
  // nothing moves itself
  const Value M = s.value().get("tracks").at(0).get("mods");
  check(song::modLoops(M, "s1", "m:ta:s1:size") && song::modLoops(M, "l1", "m:ta:s1:size") && !song::modLoops(M, "s1", "m:ta:l1:ph"), "a modulator can't move itself, also not by way of another one");
  s.setTrackDevices(0, "mods", parse(R"([{"id":"a","type":"lfo","p":{},"routes":[{"pid":"m:ta:b:amt","d":1},{"pid":"t:ta:vol","d":1}]},{"id":"b","type":"lfo","p":{},"routes":[{"pid":"m:ta:a:amt","d":1}]}])"), false);
  check(s.autoListJson(song::Song::AutoArgs{}).size() > 10, "a song with such a circle still plays");
  // a copy of the track has modulators and lanes of its own
  s.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"audio","vol":0.5,"pan":0,"fx":[],"sends":{},"lanes":[],"clips":[],"mods":[
    {"id":"s1","type":"sigil","p":{"sync":4},"routes":[{"pid":"t:ta:vol","d":0.3,"at":"x"}]}]}],"pauto":{"m:ta:s1:size":[{"b":0,"v":0.2}]}})"), "Copy");
  const auto made = s.duplicateTracks({0});
  const std::string nid = made.empty() ? "" : made[0];
  const Value C = s.value().get("tracks").at(1);
  check(C.get("mods").at(0).get("routes").at(0).get("pid").str() == "t:" + nid + ":vol" && s.pauto.count("m:" + nid + ":s1:size") && s.pauto.count("m:ta:s1:size"), "a copied track: its modulators move its own knobs, with their lanes");
}

// the engine's modulation graph, filled from the list the song sends, without a sound
struct Heard {
  al::ModGraph G;
  std::vector<int> at;
  std::vector<double> d;
  Heard(const std::string& list, const std::string& key, double bpm = 120) {
    al::JValue J;
    std::string e;
    if (!al::parseJson(list, J, e)) return;
    for (auto& L : J.a) {
      if (L["k"].str() != key) continue;
      for (auto& q : L["mods"].a) {
        at.push_back(G.addSource(q, [](const al::JValue&, al::ModGraph::Src&) { return true; }, bpm));
        d.push_back(q["d"].num(0));
      }
    }
    G.seal();
  }
  double value(double beat, double bpm = 120) {
    double v = 0;
    for (size_t i = 0; i < at.size(); ++i) if (at[i] >= 0) v += G.valueOf(at[i], {beat, beat * 60 / bpm, bpm, true}) * d[i];
    return v;
  }
};

// Weather: the sky, its knobs, and the engine gets what the picture shows
void testWeather() {
  namespace wt = al::weather;
  {
    double lo[wt::VALUES], hi[wt::VALUES];
    std::fill(lo, lo + wt::VALUES, 9);
    std::fill(hi, hi + wt::VALUES, -9);
    bool ok = true;
    double step = 0;
    for (int n = 1; n <= wt::SKIES; n += 7) {
      const auto T = wt::sky(n, 200);
      for (double storm : {0.0, .45, 1.0}) {
        wt::Look L{storm, .6, .5, .5, .4};
        double was[wt::VALUES] = {};
        for (int i = 0; i < 24000; ++i)
          for (int k = 0; k < wt::VALUES; ++k) {
            if (k == wt::DROPS) continue;
            const double t = i / 600.0, v = wt::value(T->at(t), L, t, n, k);
            ok = ok && std::isfinite(v) && v >= (wt::oneWay(k) ? 0 : -1) && v <= 1;
            lo[k] = std::min(lo[k], v); hi[k] = std::max(hi[k], v);
            if (i && k != wt::WIND) step = std::max(step, std::fabs(v - was[k]));
            was[k] = v;
          }
      }
    }
    check(ok && hi[wt::WIND] > .8 && hi[wt::RAIN] > .8 && lo[wt::PRESSURE] < -.8 && hi[wt::PRESSURE] > .6 && lo[wt::WARMTH] < -.7 && hi[wt::WARMTH] > .7, "every sky stays in its range and uses it");
    check(step < .08, "and moves without a jump, at most " + std::to_string(step) + " in a 600th of a low");
    const auto a = wt::Track::make(30, 64), b = wt::Track::make(30, 128), c = wt::Track::make(31, 64);
    bool same = true;
    double other = 0;
    for (double t = 0; t < 63; t += .37) { same = same && a->at(t).x == b->at(t).x && a->at(t).z == b->at(t).z; other = std::max(other, std::fabs(a->at(t).x - c->at(t).x)); }
    check(same && other > .5, "a longer song keeps its weather, another number has another one");
    // the numbers this sky had on the first machine: the same on every computer
    const wt::Sky q = b->at(100);
    check(std::fabs(q.x - kSkyX) < 1e-6 && std::fabs(q.y - kSkyY) < 1e-6 && std::fabs(q.z - kSkyZ) < 1e-6, "sky 30 after 100 lows is the same on every computer (" + std::to_string(q.x) + ", " + std::to_string(q.y) + ", " + std::to_string(q.z) + ")");
  }
  song::Song s;
  s.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"audio","vol":0.5,"pan":0,"fx":[],"sends":{},"lanes":[],"clips":[{"id":"c","name":"C","start":0,"len":256,"off":0}],"mods":[
    {"id":"w1","type":"weather","p":{},"routes":[{"pid":"t:ta:vol","d":0.3},{"pid":"t:ta:pan","d":0.4}]}]}]})"), "Weather");
  auto M = [&] { return s.value().get("tracks").at(0).get("mods").at(0); };
  auto put = [&](const Value& m) { s.setTrackDevices(0, "mods", song::vmFix(fm::makeArr({m})), false); };
  put(M());
  check(song::wtOut(M(), 0).at == wt::WIND && song::wtOut(M(), 1).at == wt::WARMTH && M().get("routes").at(1).get("at").str() == "warm", "the first output gets the wind, the second the warmth");
  const Value T = s.value().get("tracks");
  const song::Knob pace = song::findKnob(T, "m:ta:w1:sync"), ah = song::findKnob(T, "m:ta:w1:s@t:ta:vol");
  check(pace && pace.name() == "Weather 1 \xC2\xB7 Pace" && pace.text(pace.base()) == "4 bars" && pace.text(1) == "1/4", "its Pace is a knob: " + pace.name() + " " + pace.text(pace.base()));
  check(ah && ah.label == "Ahead on Volume" && song::findKnob(T, "m:ta:w1:c@t:ta:vol"), "so are Ahead and Centre: " + ah.label);
  std::set<std::string> names;
  for (auto& [id, name] : song::wtPresets()) {
    names.insert(name);
    put(fm::objWith(M(), fm::key("p"), song::wtWith(M().get("p"), id)));
    Heard h(s.autoListJson(), "pan");
    double off = 0, most = 0;
    for (double b = 0; b < 200; b += .73) { const auto o = song::wtOut(M(), 1); const double want = song::wtValue(M(), o, b, b / 2) * o.d; off = std::max(off, std::fabs(h.value(b) - want)); most = std::max(most, std::fabs(want)); }
    if (off > 1e-6 || most < .02) check(false, name + ": the engine moves the knob as the picture says (" + std::to_string(off) + ", " + std::to_string(most) + ")");
  }
  check(names.size() == 12, "twelve ready-made skies, all heard as shown");
  // drops, the places ahead, a centre
  Value m = fm::objWith(M(), fm::key("p"), song::wtDefaults("storm"));
  m = fm::objWith(m, fm::key("routes"), parse(R"([{"pid":"t:ta:pan","d":0.5,"at":"drops","c":0.1,"s":0.25}])"));
  put(m);
  {
    Heard h(s.autoListJson(), "pan");
    double off = 0, most = 0;
    int up = 0;
    bool was = false;
    for (int i = 0; i < 64000; ++i) {
      const double b = i / 500.0, v = h.value(b), want = song::wtValue(M(), song::wtOut(M(), 0), b, b / 2) * .5 + .1;
      off = std::max(off, std::fabs(v - want)); most = std::max(most, v);
      const bool on = v > .25;
      up += on && !was;
      was = on;
    }
    check(off < 1e-6 && most > .4 && up > 40, "single drops fall, " + std::to_string(up) + " in 32 bars, as the picture says (" + std::to_string(off) + ")");
  }
  // its dials move: the storm grows, the pace changes. Every start in the middle is the same weather
  put(fm::objWith(m, fm::key("routes"), parse(R"([{"pid":"t:ta:pan","d":0.5,"at":"press"}])")));
  std::vector<song::Pt> r(2);
  r[1].b = 64; r[1].v = 1;
  s.setPoints(0, "p:m:ta:w1:storm", "", r, false);
  r[0].v = .3; r[1].v = .8;
  s.setPoints(0, "p:m:ta:w1:sync", "", r, false);
  {
    const std::string l = s.autoListJson();
    check(has(l, "\"k\":\"sto\"") && has(l, "\"k\":\"per\""), "lanes on Storm and Pace go to the engine");
    Heard h(l, "pan");
    double off = 0, jump = 0, was = h.value(0), quiet = 0, loud = 0;
    for (int i = 1; i < 32000; ++i) {
      const double b = i / 500.0, v = h.value(b);
      jump = std::max(jump, std::fabs(v - was));
      was = v;
      if (b < 8) quiet = std::max(quiet, std::fabs(v));
      if (b > 48) loud = std::max(loud, std::fabs(v));
      if (i % 4000 == 0) { Heard g(l, "pan"); off = std::max(off, std::fabs(g.value(b) - v)); }
    }
    check(off < 1e-9 && jump < .05 && loud > quiet * 1.5, "the storm grows without a jump (" + std::to_string(jump) + "), and a start in the middle is the same weather (" + std::to_string(quiet) + ", " + std::to_string(loud) + ")");
  }
}

// Pressure: what a pad's pressure moves, its knobs, and what the engine makes of it
void testPressure() {
  using MG = al::ModGraph;
  song::Song s;
  auto track = [](const char* type, const char* more = "") { return std::string(R"({"id":"ta","name":"A","kind":"inst","vol":0.5,"pan":0,"fx":[],"sends":{},"lanes":[],"clips":[],"inst":{"preset":")") + type + "\"" + more + "}}"; };
  auto knob = [&](const std::string& t) { s.openValue(parse("{\"bpm\":120,\"tracks\":[" + t + "]}"), "Pressure"); return song::pressureKnob(s.value().get("tracks"), 0); };
  check(knob(track("saw")) == "i:ta:cutoff" && knob(track("acid")) == "i:ta:cut" && knob(track("growl")) == "i:ta:mouth" && knob(track("acen")) == "i:ta:charge", "pressing harder opens the filter, Growl's mouth, Proxima's charge");
  check(knob(track("fila", R"(,"exc":"Bow")")) == "i:ta:bpres" && knob(track("fila", R"(,"exc":"Mallet")")) == "i:ta:bright", "a bowed string gets the bow's pressure, a struck one is brighter");
  check(knob(track("vst3")).empty() && knob(track("pno")).empty() && knob(track("drums")).empty(), "a plug-in, a piano and a kit get none by themselves");
  s.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"inst","vol":0.5,"pan":0,"fx":[],"sends":{},"lanes":[],"clips":[],"inst":{"preset":"saw"},"mods":[
    {"id":"p1","type":"prs","p":{"cv":3,"sm":30,"amt":0.5},"routes":[{"pid":"t:ta:vol","d":0.4}]}]}]})"), "Pressure");
  const Value T = s.value().get("tracks");
  const song::Knob sm = song::findKnob(T, "m:ta:p1:sm");
  check(sm && sm.name() == "Pressure 1 \xC2\xB7 Smooth", "its Smooth is a knob: " + sm.name());
  Heard h(s.autoListJson(), "vol");
  check(h.at.size() == 1 && h.at[0] >= 0 && h.G.src[(size_t)h.at[0]].type == MG::PRESS, "the engine takes it");
  if (h.at.size() != 1 || h.at[0] < 0) return;
  auto& M = h.G.src[(size_t)h.at[0]];
  auto& st = h.G.ss[h.at[0]];
  auto held = [&](double x, int sh, double ms) { M.sh = sh; for (double t = 0; t < ms; t += 2.67) MG::pressStep(M, st, x, 2.67); return h.value(0); };
  check(M.sh == 2 && M.rl == 30, "with its feel and its smoothing");
  check(std::fabs(held(1, 1, 400) - .2) < 1e-3, "pressed all the way: Amount times depth");
  const double soft = held(.5, 0, 400), even = held(.5, 1, 400), firm = held(.5, 2, 400);
  check(soft > even && even > firm && firm > 0, "Soft, Even and Firm differ in between");
  check(held(.03, 1, 400) < 1e-6, "a resting finger does nothing");
  held(1, 1, 400);
  const double early = held(0, 1, 6), late = held(0, 1, 300);
  check(early > .02 && late < 1e-4, "let go: it glides back");
}

// Web: the springs, and the engine's movement from any start and at any buffer size
void testWeb() {
  namespace wb = al::web;
  song::Song s;
  s.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"audio","vol":0.5,"pan":0,"fx":[],"sends":{},"lanes":[],"clips":[{"id":"c","name":"C","start":0,"len":64,"off":0}],"mods":[
    {"id":"wb1","type":"web","p":{"net":"orb","by":"g","pg":2},"routes":[{"pid":"t:ta:vol","d":0.3},{"pid":"t:ta:pan","d":0.4}]}]}]})"), "Web");
  auto M = [&] { return s.value().get("tracks").at(0).get("mods").at(0); };
  auto put = [&](const Value& m) { s.setTrackDevices(0, "mods", song::vmFix(fm::makeArr({m})), false); };
  put(M());
  check(song::wbOut(M(), 0).kn == 1 && song::wbOut(M(), 1).kn == 2, "the first outputs hang on knots of their own");
  const song::Knob sw = song::findKnob(s.value().get("tracks"), "m:ta:wb1:sync"), hand = song::findKnob(s.value().get("tracks"), "m:ta:wb1:gk");
  check(sw && sw.name() == "Web 1 \xC2\xB7 Swing" && hand && !song::findKnob(s.value().get("tracks"), "m:ta:wb1:s@t:ta:vol"), "its Swing and the hand are knobs, it has no Ahead");
  std::set<std::string> names;
  bool fine = true;
  std::string worst;
  for (auto& [id, name] : song::wbPresets()) {
    names.insert(name);
    put(fm::objWith(M(), fm::key("p"), song::wbWith(M().get("p"), id)));
    const std::string l = s.autoListJson(), by(M().get("p").get("by").str());
    if (by != "g") continue;  // notes and sounds come from the engine itself
    Heard a(l, "pan");
    double most = 0, off = 0, size = 0;
    Heard b(l, "pan");
    for (int i = 0; i <= 3200; ++i) {
      const double at = i / 100.0, v = a.value(at);
      if (!std::isfinite(v)) off = 9;
      most = std::max(most, std::fabs(v));
      if (i % 7 == 0) size = std::max(size, std::fabs(b.value(at) - v));                       // another buffer size
      if (i % 800 == 500) { Heard g(l, "pan"); off = std::max(off, std::fabs(g.value(at) - v)); }  // Play in the middle
    }
    if (off > .002 || size > 1e-5 || most < .01) { fine = false; worst += name + " (" + std::to_string(off) + ", " + std::to_string(size) + ", " + std::to_string(most) + ") "; }
  }
  check(names.size() == 12 && fine, "twelve ready-made webs move the same from every start and at every buffer size " + worst);
  // a recorded pull: three lanes hold knot 3 to the right from beat 4 to 6
  Value m = fm::objWith(fm::objWith(M(), fm::key("p"), fm::objWith(song::wbDefaults("rubber"), fm::key("pg"), Value::num(0))), fm::key("routes"), parse(R"([{"pid":"t:ta:pan","d":1,"at":"x","kn":2},{"pid":"t:ta:vol","d":1,"at":"x","kn":5}])"));
  put(m);
  auto lane = [&](const char* k, std::vector<std::pair<double, double>> v) { std::vector<song::Pt> q; for (auto& [b, x] : v) { song::Pt p; p.b = b; p.v = x; q.push_back(p); } s.setPoints(0, std::string("p:m:ta:wb1:") + k, "", q, false); };
  lane("gk", {{4, 0}, {4.001, 3 / 16.0}, {6, 3 / 16.0}, {6.001, 0}});
  lane("gx", {{4, .5}, {5, .6}});
  Heard h(s.autoListJson(), "pan"), o(s.autoListJson(), "vol");
  const double before = h.value(3.9), in = h.value(5.5), other = o.value(5.5);
  double after = 0, last = 0, jump = 0, was = h.value(5.5);
  for (int i = 0; i < 3000; ++i) { const double b = 5.5 + i / 250.0, v = h.value(b); jump = std::max(jump, std::fabs(v - was)); was = v; if (b > 6.05) after = std::min(after, v); if (b > 16) last = std::max(last, std::fabs(v)); }
  check(std::fabs(before) < 1e-6 && std::fabs(in - al::web::value(.2, 0, 1)) < .02 && other > .02 && other < in, "a recorded hand holds a knot where the lanes say, its neighbours follow (" + std::to_string(in) + ", " + std::to_string(other) + ")");
  check(after < -.15 && last < .02 && jump < .05, "let go, it swings through to the other side and rests, without a jump (" + std::to_string(after) + ", " + std::to_string(last) + ", " + std::to_string(jump) + ")");
}

// Morph pad: how the dots count, a device's settings as dots, and what the engine makes of them
void testMorph() {
  namespace mp = al::morph;
  {
    bool ok = true;
    double step = 0, sum = 0;
    for (int n = 1; n <= mp::MOST; ++n) {
      mp::Pad P;
      P.n = n;
      const double X[] = {.1, .9, .85, .2, .5}, Y[] = {.9, .8, .1, .15, .5};
      for (int i = 0; i < n; ++i) { P.x[i] = X[i]; P.y[i] = Y[i]; }
      double w[mp::MOST], was[mp::MOST] = {};
      for (int i = 0; i < n; ++i) { mp::weights(P, X[i], Y[i], w); ok = ok && std::fabs(w[i] - 1) < 1e-9; }
      for (int row = 0; row <= 20; ++row)
        for (int i = 0; i <= 200; ++i) {
          mp::weights(P, i / 200.0, row / 20.0, w);
          double all = 0;
          for (int q = 0; q < n; ++q) { ok = ok && w[q] >= 0 && w[q] <= 1 + 1e-12; all += w[q]; if (i) step = std::max(step, std::fabs(w[q] - was[q])); was[q] = w[q]; }
          sum = std::max(sum, std::fabs(all - 1));
        }
    }
    mp::Pad twin;  // two dots on one place, a finger outside
    twin.n = 2; twin.x[0] = twin.x[1] = .4; twin.y[0] = twin.y[1] = .4;
    double w[mp::MOST];
    mp::weights(twin, 7, -3, w);
    check(ok && sum < 1e-9 && step < .06 && std::fabs(w[0] + w[1] - 1) < 1e-9, "the dots together count 1, each alone at its place, without a jump (" + std::to_string(step) + " in a 200th)");
  }
  song::Song s;
  s.openValue(parse(R"({"bpm":120,"tracks":[{"id":"ta","name":"A","kind":"audio","vol":0.5,"pan":0,"fx":[{"id":"f1","type":"afilt","on":true,"p":{"freq":200,"res":1.2,"type":"lp12"}}],"sends":{},"lanes":[],"clips":[{"id":"c","name":"C","start":0,"len":64,"off":0}],"mods":[
    {"id":"mp1","type":"morph","dev":"f1","p":{},"routes":[]}]}]})"), "Morph");
  auto T = [&] { return s.value().get("tracks"); };
  auto M = [&] { return T().at(0).get("mods").at(0); };
  auto fp = [&](const char* q) { return T().at(0).get("fx").at(0).get("p").get(q); };
  auto put = [&](const Value& t) { return t.isObj() && s.editTrack(0, "Morph", [&](Value& v) { v = t; return true; }); };
  auto dial = [&](const char* q, Value v) { s.editTrack(0, "Dial", [&](Value& t) { const Value f = t.get("fx").at(0); t = fm::objWith(t, fm::key("fx"), fm::makeArr({fm::objWith(f, fm::key("p"), fm::objWith(f.get("p"), fm::key(q), v))})); return true; }); };
  const std::string FQ = "f:ta:f1:freq";
  auto hz = [&](double x, double y) { const song::Knob k = song::findKnob(T(), FQ); return k.real(k.base() + song::mpValue(M(), FQ, x, y)); };
  check(put(song::mpStore(T(), 0, "mp1", -1, .1, .5, .5, .5)) && M().get("routes").size() == 0 && std::fabs(hz(.1, .5) - 200) < .01, "the first dot is the sound as it is, nothing moves yet");
  dial("freq", Value::num(3200));
  dial("type", Value::str("hp12"));
  check(put(song::mpStore(T(), 0, "mp1", -1, .9, .5, .1, .5)), "the second dot");
  check(std::fabs(fp("freq").num() - 200) < .01 && fp("type").str() == "lp12" && M().get("p").get("px").num() == .9, "the device's own dials go back to where the dots count from, the finger stands on the new one");
  check(M().get("routes").size() == 1 && std::fabs(hz(.1, .5) - 200) < .1 && std::fabs(hz(.9, .5) - 3200) < 2 && std::fabs(hz(.5, .5) - 800) < 2, "200 Hz and 3200 Hz, half way 800 Hz: by ratio (" + std::to_string(hz(.5, .5)) + ")");
  // the engine's numbers are the picture's
  Heard h(s.autoListJson(), "fx");
  check(h.at.size() == 2 && h.at[0] >= 0 && h.at[1] >= 0, "the engine takes the dial and the choice");
  if (h.at.size() == 2 && h.at[1] >= 0) {
    check(std::fabs(h.G.valueOf(h.at[0], {1, .5, 120, true}) - song::mpValue(M(), FQ, .9, .5)) < 1e-6, "both give the dial the same");
    check(h.G.valueOf(h.at[1], {1, .5, 120, true}) == 1, "the choice is the closest dot's");
  }
  const std::string l = s.autoListJson();
  check(l.find("\"vals\":[\"lp12\",\"hp12\"]") != std::string::npos, "with its two words");
  // the finger drawn as a lane
  { std::vector<song::Pt> q; for (auto [b, v] : {std::pair<double, double>{0, .1}, {8, .9}}) { song::Pt p; p.b = b; p.v = v; q.push_back(p); } s.setPoints(0, "p:m:ta:mp1:px", "", q, false); }
  Heard g(s.autoListJson(), "fx");
  if (g.at.size() == 2 && g.at[1] >= 0) {
    double off = 0;
    for (double b = 0; b <= 8; b += .25) off = std::max(off, std::fabs(g.G.valueOf(g.at[0], {b, b / 2, 120, true}) - song::mpValue(M(), FQ, .1 + b / 10, .5)));
    check(off < 1e-5 && g.G.valueOf(g.at[1], {3.8, 1.9, 120, true}) == 0 && g.G.valueOf(g.at[1], {4.2, 2.1, 120, true}) == 1, "a lane moves the finger, the choice changes half way (" + std::to_string(off) + ")");
  } else check(false, "a lane of the finger reaches the engine");
  dial("type", Value::str("bp"));
  check(s.autoListJson().find("\"vals\"") == std::string::npos, "a choice changed by hand holds");
  dial("type", Value::str("lp12"));
  check(put(song::mpWithout(T().at(0), "mp1", 1)) && M().get("routes").size() == 0 && M().get("p").get("dots").size() == 1, "a dot removed: nothing moves again");
  // every ready-made pad on every effect that can: five dots at most, all in range, the middle is the sound as it was
  int made = 0;
  std::string bad;
  std::set<std::string> kinds;
  for (const dev::DeviceDef& d : dev::Catalog::get().effects()) {
    if (!d.automates() || d.plug()) continue;
    for (auto& f : song::mpFills()) {
      const Value fx = dev::newFx(d, "f1");
      const Value t = fm::objWith(fm::objWith(T().at(0), fm::key("fx"), fm::makeArr({fx})), fm::key("mods"), parse(R"([{"id":"mp1","type":"morph","dev":"f1","p":{},"routes":[]}])"));
      const Value o = song::mpFill(fm::makeArr({t}), 0, "mp1", f.id);
      if (!o.isObj()) continue;
      ++made;
      kinds.insert(f.id);
      const Value m = o.get("mods").at(0), D = m.get("p").get("dots");
      if (D.size() < 2 || D.size() > 5) bad += d.type + "/" + f.id + " ";
      if (f.id.rfind("pre", 0) != 0)
        for (size_t r = 0; r < m.get("routes").size(); ++r)
          if (std::fabs(song::mpValue(m, std::string(m.get("routes").at(r).get("pid").str()), .5, .5)) > 1e-5) { bad += d.type + "/" + f.id + " middle "; break; }
    }
  }
  check(song::mpFills().size() == 12 && kinds.size() == 12 && made > 300 && bad.empty(), "twelve ready-made pads: " + std::to_string(made) + " pads on the effects " + bad.substr(0, 300));
}

int main(int argc, char** argv) {
  bool engine = false;
  std::string out = "knobs-out";
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out" && i + 1 < argc) out = argv[++i];
    else if (a == "--engine") engine = true;
  }
#ifdef FN_KNOBS_ENGINE
  { int code = 0; if (song::pluginScannerChild(argc, argv, code)) return code; }
#endif
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  fs::remove_all(out);
  fs::create_directories(out + "/state");
  out = fs::absolute(out).string();
  const std::string FQ = "f:ts:f1:freq", CUT = "i:ts:cutoff", SD = "t:ts:sd-rv", VOL = "t:ts:vol";
  std::string err;

  testSigil();
  testGainAndMix();
  testTide();
  testMovement();
  testWeather();
  testPressure();
  testWeb();
  testMorph();
  check(song::playsAsKit("drums", "Bass") && song::playsAsKit("vst3", "Live Drums") && song::playsAsKit("", "My KIT 2"), "a kit is a kit, a plug-in when its name says so");
  check(!song::playsAsKit("keys", "Instrument") && !song::playsAsKit("vst3", "Instrument") && !song::playsAsKit("", "Kitchen") && !song::playsAsKit("saw", "Drums"), "an Instrument is no drum");
  // ---- the list for the engine
  {
    song::Song s;
    check(s.openValue(parse(kSong), "Knobs"), "the test song opens");
    const Value T = s.value().get("tracks");
    song::Knob k = song::findKnob(T, FQ);
    check(k && k.name() == "Low-pass filter \xC2\xB7 Cutoff" && std::fabs(k.value - 800) < 1e-9 && std::fabs(k.real(k.base()) - 800) < 0.01, "a device knob by its id: " + k.name() + ", " + k.text(k.base()));
    check(song::findKnob(T, "f:ts:f2:mix").fx == 1, "the engine's effect number skips switched-off devices");
    check(!song::findKnob(T, "f:ts:gone:freq") && !song::findKnob(T, "f:nobody:f1:freq") && !song::findKnob(T, "x"), "a removed device's knob is no knob");
    for (double g : {0.0, 0.1, 0.5, 0.8, 1.0, 1.9}) check(std::fabs(std::pow(10, song::taperDb(song::gainPos(g)) / 20) - g) < 0.002, "volume " + std::to_string(g).substr(0, 3) + " to the fader's travel and back");
    check(s.autoListJson() == "[]", "no lanes, no modulators: an empty list");
    std::vector<song::Pt> up(2);
    up[0].b = 0; up[0].v = 0; up[1].b = 8; up[1].v = 1;
    s.setPoints(1, "p:" + FQ, "", up, false);
    s.setPoints(1, "p:" + CUT, "", up, false);
    s.setPoints(1, "p:" + SD, "", up, false);
    const std::string l = s.autoListJson();
    check(has(l, "\"k\":\"fx\",\"i\":0,\"key\":\"freq\"") && has(l, "\"k\":\"inst\",\"key\":\"cutoff\"") && has(l, "\"n\":\"rv\",\"k\":\"send\",\"from\":\"ts\""), "device, instrument and send lanes go to the engine");
    check(!parse(l).isNull() && parse(l).size() == 3, "the list is valid JSON");
    check(has(l, "\"map\":[40,") && has(l, ",18000]"), "the cutoff's own scale goes along (40 Hz to 18 kHz)");
    check(s.value().get("pautoL").get(FQ).str() == "Saw \xC2\xB7 Low-pass filter \xC2\xB7 Cutoff", "the lane is named after its knob");
    check(s.sendLinks().size() == 1 && has(s.sceneJson(48000, ""), "\"send\":0"), "a send at 0 with a lane has its connection in the scene");
    s.setLaneOff(1, "p:" + FQ, true);
    check(!has(s.autoListJson(), "\"freq\""), "a lane that is off does not go");
    s.setTrackDevices(1, "mods", parse("[" + mod("side", "\"src\":\"tk\",\"inv\":true", FQ, -0.5) + "," + mod("lfo", "\"sh\":4,\"sync\":2,\"syn\":true", FQ, 0.25) + "]"), false);
    const std::string m = s.autoListJson();
    check(has(m, "\"pts\":[],\"b\":") && has(m, "\"t\":\"side\"") && has(m, "\"src\":\"tk\"") && has(m, "\"sh\":4") && has(m, "\"per\":2") && has(m, "\"on\":\"ts\""), "a modulated knob goes with its own value, its modulators and the track they listen to");
    song::ModReach r = song::modReach(s.value().get("tracks").at(1), FQ, 0.5);
    check(r.any && std::fabs(r.lo + 0.25) < 1e-6 && std::fabs(r.hi - 0.75) < 1e-6 && !r.live, "the range on the dial: every modulator's reach together");
    s.setTrackFlag(1, "mute", true);
    std::vector<song::Pt> one(1); one[0].v = 0.8;
    s.setPoints(1, "p:" + VOL, "", one, false);
    check(!has(s.autoListJson(), "\"k\":\"vol\""), "a volume lane does not open a muted track");
    s.setTrackFlag(1, "mute", false);
    song::Song::AutoArgs st;
    st.only = {"tk"};
    check(has(s.autoListJson(), "\"k\":\"vol\"") && !has(s.autoListJson(st), "\"k\":\"vol\""), "nor in another track's stem");
    s.deleteTrack(1);
    check(s.pauto.empty(), "deleting the track takes its device, instrument and send lanes along");
  }

  // ---- the app: dials, lanes, Touch and Latch
  song::Song seed;
  seed.openValue(parse(kSong), "Knobs");
  const std::string file = out + "/knobs.421";
  check(seed.save(file, err), "the song saves " + err);
  TestHost host;
  host.dir = out + "/state";
  const int W = 1500, H = 900;
  auto app = std::make_unique<AppCore>(host, 0, false);
  auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H, SkColorSpace::MakeSRGB()));
  double now = 0;
  auto frame = [&](double dt = 1 / 60.0) {
    now += dt;
    if (!app->needsFrame(now)) return;
    app->draw(surf->getCanvas(), W, H, 1, now);
    app->frameDone({2.0, -1, dt * 1000});
  };
  auto settle = [&](double s = 0.3) { for (double t = 0; t < s; t += 1 / 60.0) frame(); };
  auto png = [&](const std::string& n) {
    SkPixmap pm;
    SkFILEWStream f((out + "/" + n).c_str());
    if (surf->peekPixels(&pm)) SkPngEncoder::Encode(&f, pm, {});
  };
  settle(0.2);
  check(app->openSong(file), "the app opens it");
  app->showArrangement(true);
  app->showDevices(true);
  settle(0.4);
  ui::ArrangeScreen* A = app->arrangement();
  song::Song* S = A->song();
  dev::DevicesDock* D = app->devicesDock();
  if (!S || !D) return 1;
  A->selectTrack(1);
  settle(0.3);
  auto dial = [&](const char* dev, const char* key) { auto* p = D->chain()->panel(dev); return p ? p->dial(key) : nullptr; };
  auto at = [&](ui::Dial* d) { SkRect r = d->winRect(); return SkPoint{r.centerX(), r.top() + 2 + d->size() / 2}; };
  auto down = [&](SkPoint p, int button = 0, int clicks = 1) { app->pointer({PointerEvent::Move, p.x(), p.y()}); app->pointer({PointerEvent::Down, p.x(), p.y(), button, clicks, 0}); };
  auto move = [&](SkPoint p) { app->pointer({PointerEvent::Move, p.x(), p.y(), 0, 1, 0}); };
  auto up = [&](SkPoint p, int button = 0) { app->pointer({PointerEvent::Up, p.x(), p.y(), button, 1, 0}); };
  ui::Dial* fq = dial("f1", "freq");
  check(fq != nullptr, "the filter's Cutoff dial shows");
  if (!fq) return 1;
  auto& E = A->engine();
  auto freq = [&] { return S->value().get("tracks").at(1).get("fx").at(0).get("p").get("freq").num(); };

  // turning it, then the key for the last knob
  SkPoint c = at(fq);
  down(c); move({c.x(), c.y() - 15}); frame();
  check(has(E.lastParams, "\"freq\""), "turning a dial is heard at once");
  up({c.x(), c.y() - 15});
  settle(0.6);
  check(freq() > 900 && A->lastKnob() == FQ, "and is in the song (" + std::to_string((int)freq()) + " Hz)");
  const int loads0 = A->stats.loads;
  app->key({true, false, Key::A, kShift});
  settle();
  auto lanes = [&] { std::string o; for (auto& l : S->tracks[1].lanes) o += l.key + ";"; return o; };
  check(has(lanes(), "p:" + FQ), "Shift+A opens the lane of the last knob touched (" + S->tracks[1].lanes.back().label + ")");

  {  // the first point drawn on a new lane (LaneHand::commit): the dial knows its lane at once, not after another track was shown
    std::vector<song::Pt> one(1);
    one[0].b = 0; one[0].v = 0.3;
    S->setPoints(1, "p:" + FQ, "", one, false);
    A->autoChanged();
    settle();
    check(fq->look().lane && std::fabs(fq->shown() - 0.3) < 0.01, "a line drawn on a new lane shows on its dial at once");
  }

  // a line: the dial follows it, with a dot
  std::vector<song::Pt> line(2);
  line[0].b = 0; line[0].v = 0.2; line[1].b = 8; line[1].v = 0.8;
  S->setPoints(1, "p:" + FQ, "", line, false);
  A->edited(false);
  A->autoChanged();
  A->locate(4);
  settle();
  check(fq->look().lane && fq->look().on && std::fabs(fq->shown() - 0.5) < 0.01, "an automated dial has its dot and stands where the lane is (" + std::to_string(fq->shown()) + ")");
  check(has(E.lastAuto, "\"key\":\"freq\"") && A->stats.loads == loads0, "the lane goes to the engine without a new scene");
  A->play(0);
  for (int i = 0; i < 60; ++i) frame();
  check(std::fabs(fq->shown() - (0.2 + 0.6 * A->beatNow() / 8)) < 0.03, "it moves with the song");
  png("dock-lane.png");
  A->stop();
  settle(0.1);

  // Touch from the dial
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Touch);
  A->locate(2);
  A->play(2);
  frame();
  const double f0 = freq();
  c = at(fq);
  down(c);
  for (int i = 1; i <= 20; ++i) { move({c.x(), c.y() - i * 3.f}); frame(); }
  check(A->recording() && has(E.lastParams, "\"freq\"") && !has(E.lastAuto, "\"key\":\"freq\""), "Touch: the held dial writes its lane, and the sound follows the hand");
  up({c.x(), c.y() - 60});
  settle(0.5);
  check(!A->recording() && S->pauto[FQ].size() > 3 && std::fabs(freq() - f0) < 1e-6 && has(E.lastAuto, "\"key\":\"freq\""), "let go: the lane keeps it, the knob's own value stays (" + std::to_string(S->pauto[FQ].size()) + " dots)");
  // Latch goes on until Stop
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Latch);
  c = at(fq);
  down(c); move({c.x(), c.y() + 20}); frame(); up({c.x(), c.y() + 20});
  settle(0.2);
  check(A->recording(), "Latch goes on after the dial is let go");
  A->stop();
  settle(0.2);
  check(!A->recording(), "until Stop");
  // Read: the hand takes it over
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
  const float was = fq->shown();
  c = at(fq);
  down(c); frame(); move({c.x(), c.y() - 6}); frame(); up({c.x(), c.y() - 6});
  settle(0.6);
  check(S->value().get("pautoOff").get(FQ).isBool() && fq->look().lane && !fq->look().on && std::fabs(fq->value() - (was + 0.04f)) < 0.02, "in Read, turning it switches its lane off and goes on from where the lane had it");
  check(!has(E.lastAuto, "\"key\":\"freq\"") && has(E.lastAutoParams, "\"freq\""), "the engine drops the lane and gets the knob's own value");
  // a wheel step keeps the new value
  { const float v0 = fq->value(); SkPoint q = at(fq); app->pointer({PointerEvent::Move, q.x(), q.y()}); ScrollEvent w; w.x = q.x(); w.y = q.y(); w.dy = -1; app->scroll(w); settle(0.6);
    check(std::fabs(fq->value() - v0) > 0.005 && std::fabs(song::findKnob(S->value().get("tracks"), FQ).base() - fq->value()) < 0.01, "a wheel step over the dial is kept"); }

  // modulators: from the dial's menu, the range on the dial, the hand moves the middle
  const int loads1 = A->stats.loads;
  c = at(fq);
  down(c, 1); up(c, 1);
  settle(0.1);
  check(!app->ui().layers().empty(), "a right click on the dial opens its menu");
  app->key({true, false, Key::Escape, 0});
  settle(0.1);
  D->openModulators("f1");
  D->modulatorsView()->addMod("lfo");
  D->modulatorsView()->addPid(FQ);
  settle(0.6);
  check(has(E.lastAuto, "\"b\":") && has(E.lastAuto, "\"mods\":[{\"t\":0"), "a new LFO on it goes to the engine");
  check(fq->look().mod && std::fabs(fq->look().hi - 0.35f) < 0.01 && std::fabs(fq->look().lo + 0.35f) < 0.01, "the dial shows how far it moves");
  A->play(0.5);
  for (int i = 0; i < 20; ++i) frame();
  check(fq->look().live, "and where it stands while the song plays");
  {  // the orbit: a sync of 4 beats, no phase of its own
    const double ph = D->modulatorsView()->picture()->phase(), want = std::fmod(A->beatNow() / 4, 1.0);
    check(ph >= 0 && std::fabs(ph - want) < 0.03, "the LFO's orbit shows its phase (" + std::to_string(ph) + ", the song says " + std::to_string(want) + ")");
    png("lfo-orbit.png");
    app->frame().prefs.set("look.lfoOrbit", frame::Json(false));
    frame();
    check(D->modulatorsView()->picture()->phase() < 0, "the orbit's switch");
    app->frame().prefs.reset("look.lfoOrbit");
  }
  settle(0.1);
  png("dock-mods.png");
  A->stop();
  settle(0.2);
  c = at(fq);
  const uint64_t sent = E.autosSent;
  E.lastBase.clear();
  down(c); for (int i = 1; i < 10; ++i) { move({c.x(), c.y() + i * 2.f}); frame(); }
  check(has(E.lastBase, "\"key\":\"freq\"") && has(E.lastBase, "\"b\":") && E.autosSent == sent, "turning a modulated dial only moves its middle (no new list per move)");
  up({c.x(), c.y() + 18});
  settle(0.6);
  check(A->stats.loads == loads1, "none of it loads a new scene");
  size_t u0 = S->history().undoSteps().size();
  if (auto* m = D->modulatorsView()) {
    std::vector<ui::Dial*> ds;
    std::function<void(ui::View*)> walk = [&](ui::View* v) { for (auto& k : v->children()) { if (k->describe().rfind("dial", 0) == 0) ds.push_back(static_cast<ui::Dial*>(k.get())); walk(k.get()); } };
    walk(m);
    check(ds.size() >= 4, "the LFO's dials: rate, phase, amount, depth");
    if (!ds.empty()) for (int i = 0; i < 8; ++i) { ds[1]->setValue(0.1f + i * 0.05f, true); frame(); }
    settle(0.6);
    std::printf("  undo %zu -> %zu, loads %d -> %d\n", u0, S->history().undoSteps().size(), loads1, A->stats.loads);
    check(S->history().undoSteps().size() == u0 + 1 && A->stats.loads == loads1, "a turn of a modulator's dial is one undo step, heard without a new scene");
  }
  A->undo();
  settle(0.3);
  check(std::fabs(D->modulatorsView()->mods().at(0).get("p").get("ph").num()) < 1e-9, "undo shows in the Modulators tab");
  // a send that was closed: its connection comes with a new scene, once
  const int loads2 = A->stats.loads;
  D->modulatorsView()->addPid(SD);
  settle(0.6);
  check(A->stats.loads == loads2 + 1 && has(E.lastAuto, "\"k\":\"send\""), "a modulator on a send at 0 opens the send");
  settle(0.6);
  check(A->stats.loads == loads2 + 1, "(once)");

  // the list of lanes to add
  {
    auto items = A->laneItems(1);
    std::string names;
    for (auto& m : items) names += m.label + (m.kids.empty() ? "" : "(" + std::to_string(m.kids.size()) + ")") + " ";
    check(items.size() == 10 && items.back().label == "LFO 1" && items[0].label == "Volume" && items[2].label == "Gain" && items[3].label == "Width" && items[4].label == "Sends" && items[5].kids.size() > 3 && items[6].label == "Low-pass filter" && items[6].kids[0].checked, "the lane list: " + names);
    A->trackMenu(1, {60, 200});
    settle(0.1);
    png("track-menu.png");
    app->key({true, false, Key::Escape, 0});
    items[4].kids[0].run();
    settle(0.2);
    check(has(lanes(), "p:" + SD), "choosing one adds its lane");
  }
  png("lanes.png");
  // the Mixer's send bar records its lane as well
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Touch);
  A->play(0);
  frame();
  A->touchKnob(SD, 0.3, 0);
  for (int i = 0; i < 20; ++i) { A->touchKnob(SD, 0.3 + i * 0.02, 1); frame(); }
  A->touchKnob(SD, 0.7, 2);
  settle(0.2);
  check(S->pauto[SD].size() >= 2, "a send records with Touch");
  // volume: the lane draws the fader's travel
  A->touchParam(1, "vol", 1.0, 0);
  for (int i = 0; i < 20; ++i) frame();
  A->touchParam(1, "vol", 1.0, 2);
  A->stop();
  settle(0.2);
  check(!S->pauto[VOL].empty() && std::fabs(S->pauto[VOL].back().v - 0.82) < 0.01, "a volume of 0 dB is written at the fader's 0 dB");
  A->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
  // nothing moves, nothing is asked
  settle(1);
  uint64_t q0 = 0, q1 = 0;
  for (auto* p : D->chain()->panels()) q0 += p->looksAsked;
  settle(1);
  for (auto* p : D->chain()->panels()) q1 += p->looksAsked;
  // a dial a modulator moves goes on showing it while the song stands (Ilja, 22 Dec 2026): only those dials are asked,
  // 30 times a second at most; without one, nothing is asked at all
  bool moving = false;
  for (auto* p : D->chain()->panels()) moving = moving || p->modsMove();
  std::printf("     at rest: %llu looks asked in a second, a modulator moves a shown dial: %s\n", (unsigned long long)(q1 - q0), moving ? "yes" : "no");
  check(moving ? q1 - q0 <= 31 * 12 : q0 == q1, "at rest only the dials a modulator moves are asked, 30 times a second");
  app.reset();

  // ---- the Stage's room (docs/stage-space.md): the room in S.space, a track's place in t.sp, and that place as three knobs
  {
    song::Song s;
    s.openValue(parse(kSong), "Knobs");
    auto scene = [&] { return parse(s.sceneJson(48000, "")); };
    auto node = [&](const Value& sc, const std::string& id) { const Value N = sc.get("nodes"); for (size_t i = 0; i < N.size(); ++i) if (N.at(i).get("id").str() == id) return N.at(i); return Value(); };
    auto lastFx = [&](const Value& n) { const Value F = n.get("fx"); return F.size() ? F.at(F.size() - 1) : Value(); };
    const std::string SX = "t:ts:sx", SY = "t:ts:sy", SZ = "t:ts:sz";
    check(!s.place(1).on && !s.placed(1) && s.space().get("room").str() == "studio" && s.space().get("wall").str() == "wood" && s.space().get("out").str() == "speakers" && !s.space().get("on").boolean(),
          "a song that never heard of the room: off, the studio with wooden walls, on speakers, nobody placed");
    check(!has(s.sceneJson(48000, ""), "stage") && !has(s.sceneJson(48000, ""), "@space"), "and its scene has nothing of the room");
    { bool any = false; for (const song::Knob& k : song::knobsOf(s.value().get("tracks"), 1)) any = any || k.kind == song::Knob::Stage; check(!any, "a track that is not in the room offers no place lanes"); }
    check(s.movePlace(1, -3, 2.5, 0.5, false) && s.place(1).on && std::fabs(s.place(1).x + 3) < 1e-9 && std::fabs(s.place(1).y - 2.5) < 1e-9, "moving a track puts it into the room");
    check(!s.placed(1) && !has(s.sceneJson(48000, ""), "stage"), "while the room is off the scene stays as it was");
    check(s.setSpace("on", Value::boolean(true)) && s.placed(1) && !s.placed(0), "the room on: that track is heard from its place, the others are not");
    {
      const Value sc = scene(), n = node(sc, "ts"), f = lastFx(n), ring = node(sc, "@space");
      check(f.get("type").str() == "stage" && n.get("fx").size() == 3 && std::fabs(f.get("p").get("x").num() + 3) < 1e-9 && f.get("p").get("room").num() == 1 && f.get("p").get("out").num() == 0,
            "its node ends with its place in the room (after its two effects)");
      check(ring.get("kind").str() == "return" && ring.get("fx").at(0).get("type").str() == "stagetail" && node(sc, "tk").get("fx").size() == 0, "one hidden return carries the room's ring; a track outside the room is untouched");
      const Value in = sc.get("inputs");
      bool send = false, toMaster = false;
      for (size_t i = 0; i < in.get("@space").size(); ++i) send = send || (in.get("@space").at(i).get("from").str() == "ts" && in.get("@space").at(i).get("sp").boolean());
      for (size_t i = 0; i < in.get("@master").size(); ++i) toMaster = toMaster || in.get("@master").at(i).get("from").str() == "@space";
      check(send && toMaster && in.get("@space").size() == 1, "the placed track sends to the ring, the ring plays into the Master");
    }
    {
      const Value T = s.value().get("tracks");
      const song::Knob x = song::findKnob(T, SX), y = song::findKnob(T, SY), z = song::findKnob(T, SZ);
      check(x.kind == song::Knob::Stage && x.fx == 2 && x.key == "x" && std::fabs(x.value + 3) < 1e-9 && std::fabs(x.real(x.base()) + 3) < 1e-6 && x.name() == "Stage \xC2\xB7 Left / right",
            "its place is three knobs: " + x.name() + " " + x.text(x.base()) + ", " + y.label + " " + y.text(y.base()) + ", " + z.label + " " + z.text(z.base()));
      check(x.text(x.base()) == "3.0 m left" && y.text(y.base()) == "2.5 m in front" && z.text(z.base()) == "1.7 m high" && x.text(0.5) == "middle", "shown in metres, as a listener would say it");
      check(std::fabs(x.real(0) + 20) < 1e-9 && std::fabs(x.real(1) - 20) < 1e-9 && std::fabs(z.real(0) + 1.2) < 1e-9, "a lane reaches 20 m to each side and down to the floor");
      int n = 0; for (const song::Knob& k : song::knobsOf(T, 1)) n += k.kind == song::Knob::Stage;
      check(n == 3 && !song::findKnob(T, "t:rv:sx"), "a placed track offers them for lanes; a return has none");
    }
    s.setMixValue(1, "trim", Value::num(-3));
    {
      const Value n = node(scene(), "ts"), F = n.get("fx");
      check(F.size() == 4 && F.at(2).get("type").str() == "util" && F.at(2).get("p").get("gain").num() == -3 && n.get("trim").isNull() && song::findKnob(s.value().get("tracks"), SX).fx == 3,
            "the track's own Gain comes before its place (as a device), and the knobs follow to the new number");
    }
    std::vector<song::Pt> up(2);
    up[0].b = 0; up[0].v = 0; up[1].b = 8; up[1].v = 1;
    s.setPoints(1, "p:" + SX, "", up, false);
    {
      const std::string l = s.autoListJson();
      check(has(l, "\"n\":\"ts\",\"k\":\"fx\",\"d\":\"@stage\",\"key\":\"x\"") && has(l, "\"map\":[-20,") && has(l, ",20]"), "a lane on Left / right goes to the engine as a lane of its place, in metres");
      s.setSpace("on", Value::boolean(false));
      check(!has(s.autoListJson(), "\"key\":\"x\""), "with the room off the lane rests");
      s.undo();
      check(s.space().get("on").boolean() && has(s.autoListJson(), "\"key\":\"x\""), "Undo brings the room back");
    }
    check(s.setKnob(SY, 6, false) && std::fabs(s.place(1).y - 6) < 1e-9, "a knob turned (a recorded move) writes the place");
    s.undo();
    check(std::fabs(s.place(1).y - 2.5) < 1e-9, "and Undo takes it back");
    check(s.setSpace("room", Value::str("hall")) && s.setSpace("wall", Value::str("glass")) && s.setSpace("out", Value::str("headphones")) && s.setSpace("tail", Value::num(150)) && s.setSpace("amt", Value::num(-4)), "another room, walls, headphones, tail and amount are set");
    {
      const Value p = lastFx(node(scene(), "ts")).get("p"), r = node(scene(), "@space").get("fx").at(0).get("p");
      check(p.get("room").num() == 3 && p.get("wall").num() == 3 && p.get("out").num() == 1 && p.get("tail").num() == 150 && p.get("ramt").num() == -4 && r.get("room").num() == 3 && r.get("ramt").num() == -4,
            "and reach both the placed sound and the ring as numbers (so they change while the song plays)");
    }
    check(!has(s.trackRenderScene(1, song::Song::Render::Post, true, 48000), "stage"), "a freeze or bounce records the track without the room (it is placed again when it plays)");
    {  // the room's test sound: the song says which room, the engine is asked (the engine without sound keeps what was asked)
      const song::RoomTest t = s.roomTest(3, -2, 11, 0.5, true);
      check(t.on && t.sound == 3 && t.x == -2 && t.y == 11 && t.z == 0.5 && t.round && t.room == 3 && t.wall == 3 && t.headphones && t.tail == 150 && t.amt == -4,
            "the test sound takes the song's room, walls, headphones, tail and amount, and the place it is given");
      auto e = song::makeSimEngine();
      int woke = 0;
      e->onSound = [&] { woke++; };
      double x = 9, y = 9, z = 9;
      const bool before = e->roomTestWhere(x, y, z);
      e->roomTest(t);
      const bool playing = e->roomTestWhere(x, y, z);
      check(!before && playing && x == -2 && y == 11 && z == 0.5 && e->roomTests == 1 && e->lastRoomTest.sound == 3 && woke == 1, "asked of the engine, it is there where it was put");
      song::RoomTest off;
      e->roomTest(off);
      check(!e->roomTestWhere(x, y, z) && e->roomTests == 2 && woke == 1, "and off again");
      song::Song plain;
      plain.openValue(parse(kSong), "Knobs");
      const song::RoomTest d = plain.roomTest(0, 0, 1, 0);
      check(d.room == 1 && d.wall == 0 && !d.headphones && d.tail == 100 && d.amt == 0 && !d.round, "in a song that never had the room on it sounds in the standard room (studio, wood, speakers)");
    }
    {  // save, open again: everything is there
      const std::string f = out + "/stage.421";
      song::Song b;
      const bool saved = s.save(f, err), opened = saved && b.open(f, err);
      check(saved && opened && b.space().get("room").str() == "hall" && b.space().get("out").str() == "headphones" && b.place(1).on && std::fabs(b.place(1).x + 3) < 1e-9 && b.placed(1) && b.pauto.count(SX) == 1,
            "saved and opened again: the room, the place and its lane are all there" + (err.empty() ? "" : " (" + err + ")"));
    }
    {  // a group in the room: its tracks come from the group's place
      song::Song g;
      g.openValue(parse(R"({"bpm":120,"space":{"on":true},"tracks":[
        {"id":"g1","name":"Drums","kind":"group","vol":0.8,"pan":0,"fx":[],"clips":[],"sp":{"on":true,"x":2,"y":3,"z":0}},
        {"id":"a","name":"A","kind":"audio","vol":0.8,"pan":0.5,"grp":"g1","fx":[],"clips":[],"sp":{"on":true,"x":-4,"y":1,"z":0}},
        {"id":"b","name":"B","kind":"audio","vol":0.8,"pan":-0.5,"fx":[],"clips":[],"sp":{"on":true,"x":-4,"y":1,"z":0}},
        {"id":"r","name":"R","kind":"return","vol":0.8,"pan":0,"fx":[],"clips":[],"sp":{"on":true}}]})"), "Group");
      const Value sc = parse(g.sceneJson(48000, ""));
      check(g.placed(0) && !g.placed(1) && g.placed(2) && !g.placed(3) && node(sc, "a").get("fx").size() == 0 && node(sc, "a").get("pan").num() == 0.5 && lastFx(node(sc, "g1")).get("type").str() == "stage" && node(sc, "r").get("fx").size() == 0,
            "a group in the room: its tracks come from the group's place, not their own; a return stays outside");
      check(song::findKnob(g.value().get("tracks"), "t:a:sx").fx == -1 && song::findKnob(g.value().get("tracks"), "t:b:sx").fx == 0, "and their own place lanes rest meanwhile");
      check(lastFx(node(sc, "b")).get("type").str() == "stage" && node(sc, "b").get("pan").num() == -0.5, "a placed track's pan stays in its scene: it does not turn the track there, it keeps the loudness it gave");
    }
  }

#ifdef FN_KNOBS_ENGINE
  // ---- heard: exports through 421Thalamus
  if (engine) {
    song::useThalamus(argv[0]);
    auto e = song::makeEngine();
    const std::string dir = out + "/thal";
    fs::create_directories(dir);
    int n = 0;
    std::string answer;
    auto wait = [&](bool& done) { for (int i = 0; i < 1500 && !done; ++i) { e->poll(); std::this_thread::sleep_for(std::chrono::milliseconds(10)); } };
    auto render = [&](song::Song& s, std::vector<std::string> only = {}) {
      song::Engine::BounceJob j;
      j.scene = only.empty() ? s.sceneJson(48000, s.audioDir()) : s.sceneJsonOnly(48000, s.audioDir(), only);
      song::Song::AutoArgs a;
      a.only = only;
      j.autoList = s.autoListJson(a);
      j.out = dir + "/r" + std::to_string(++n) + ".wav";
      j.to = 8;
      bool done = false, ok = false;
      e->bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; answer = r; });
      wait(done);
      ai::Audio au;
      std::string er;
      if (!ok || !ai::readWav(j.out, au, er)) std::printf("  (%s %s)\n", answer.c_str(), er.c_str());
      return au.ch.empty() ? std::vector<float>() : au.ch[0];
    };
    auto rms = [](const std::vector<float>& x, double b0, double b1) {  // beats at 120 bpm
      double q = 0; size_t i0 = (size_t)(b0 * 24000), i1 = std::min(x.size(), (size_t)(b1 * 24000));
      for (size_t i = i0; i < i1; ++i) q += x[i] * x[i];
      return i1 > i0 ? std::sqrt(q / (double)(i1 - i0)) : 0;
    };
    auto highs = [&](std::vector<float> x, double b0, double b1) {  // the energy of the overtones: the step from sample to sample
      for (size_t i = x.size(); i-- > 1;) x[i] -= x[i - 1];
      return rms(x, b0, b1);
    };
    auto fresh = [&](song::Song& s) { s.openValue(parse(kSong), "Knobs"); s.setTrackFlag(0, "mute", true); };
    {  // the engine needs a project playing for its device; load one
      song::Song s; fresh(s);
      bool done = false, ok = false;
      e->load(s.sceneJson(48000, ""), dir, [&](bool o, std::string) { done = true; ok = o; });
      wait(done);
      check(ok, "421Thalamus loads the song");
    }
    {  // Fold, Spring and a copy, exported from the start and from the middle; an instrument's pitch in key
      auto part = [&](song::Song& s, double from) {
        song::Engine::BounceJob j;
        j.scene = s.sceneJson(48000, s.audioDir());
        j.autoList = s.autoListJson();
        j.out = dir + "/mv" + std::to_string(++n) + ".wav";
        j.from = from; j.to = 8;
        bool done = false, ok = false;
        e->bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; answer = r; });
        wait(done);
        ai::Audio au; std::string er;
        if (!ok || !ai::readWav(j.out, au, er)) std::printf("  (%s %s)\n", answer.c_str(), er.c_str());
        return au.ch.empty() ? std::vector<float>() : au.ch[0];
      };
      std::string noise = R"({"bpm":120,"master":0,"prKey":{"root":0,"scale":"major"},"tracks":[{"id":"ts","name":"Saw","kind":"inst","vol":0.4,"pan":0,"inst":{"preset":"saw"},"fx":[],"sends":{},"lanes":[],"clips":[{"id":"cs","name":"S","start":0,"len":8,"off":0,"notes":[)";
      std::string notes;
      for (int b = 0; b < 8; ++b) notes += std::string(b ? "," : "") + "{\"s\":" + std::to_string(b) + ",\"l\":0.98,\"p\":60,\"v\":0.8}";
      auto song = [&](song::Song& s, const std::string& mods) { return s.openValue(parse(noise + notes + "]}],\"mods\":[" + mods + "]}]}"), "Movement"); };
      song::Song s;
      song(s, R"({"id":"a","type":"lfo","p":{"sync":1,"f1":"spring","a1":0.7,"f2":"fold","a2":0.3},"routes":[]},{"id":"b","type":"lfo","of":"a","p":{"how":"up"},"routes":[{"pid":"t:ts:vol","d":0.3}]})");
      const auto A = part(s, 0), B = part(s, 4);
      double apart = 0, loud = 0;
      for (double b = 4.5; b < 7.8; b += .125) { const double x = rms(A, b, b + .1), y = rms(B, b - 4, b - 3.9); apart = std::max(apart, std::fabs(x - y)); loud = std::max(loud, x); }
      check(loud > .01 && apart < loud * .06, "exported from the middle it moves as from the start (" + std::to_string(apart) + " of " + std::to_string(loud) + ")");
      std::string tune;
      const size_t saw = noise.find("\"saw\"");
      noise.replace(saw, 5, "\"fm6\"");  // it has a transpose knob
      song(s, "");
      for (const song::Knob& k : song::knobsOf(s.value().get("tracks"), 0)) if (tune.empty() && k.pid.rfind("i:", 0) == 0 && song::keySpan(k) >= 24 && k.def->lo < 0) tune = k.pid;
      check(!tune.empty(), "the instrument has a transpose knob: " + tune);
      song(s, "{\"id\":\"a\",\"type\":\"steps\",\"p\":{\"sync\":1,\"n\":8,\"gl\":0,\"key\":1,\"bi\":false,\"st\":[0,0.1,0.22,0.27,0.35,0.41,0.55,0.8]},\"routes\":[{\"pid\":\"" + tune + "\",\"d\":0.25}]}");
      const auto Q = part(s, 0);
      const song::Knob tk = song::findKnob(s.value().get("tracks"), tune);
      std::string heard; bool inKey = !Q.empty();
      const double raw[] = {0, .1, .22, .27, .35, .41, .55, .8};
      for (int b = 0; b < 8 && inKey; ++b) {  // the pitch: a sine's ways up through zero
        const size_t i0 = (size_t)((b + .45) * 24000); double first = -1, last = -1; int n2 = -1;
        for (size_t i = i0; i < i0 + 6000 && i + 1 < Q.size(); ++i) if (Q[i] <= 0 && Q[i + 1] > 0) { last = (double)i - Q[i] / (Q[i + 1] - Q[i]); if (first < 0) first = last; ++n2; }
        const double note = n2 > 0 ? 69 + 12 * std::log2(48000.0 * n2 / (last - first) / 440) : 0;
        int want = 60; double off = 99;
        for (int k = 40; k < 90; ++k) if (al::SongNotes::in(0xAB5, k) && std::fabs(k - (60 + raw[b] * .25 * song::keySpan(tk))) < off - 1e-9) { off = std::fabs(k - (60 + raw[b] * .25 * song::keySpan(tk))); want = k; }
        char t[40]; std::snprintf(t, sizeof t, " %.2f(%d)", note, want); heard += t;
        inKey = inKey && std::fabs(note - want) < .02;
      }
      check(inKey, "Steps on the pitch, in key: C major notes only:" + heard);
    }
    song::Song plain; fresh(plain);
    const auto P = render(plain);
    const double p1 = rms(P, 1, 2), p7 = rms(P, 6, 7);
    check(p1 > 0.005, "the saw sounds (" + std::to_string(p1) + ")");
    {  // the Stage's room, heard: a sound put to the right is on the right, a lane moves it from left to right, as loud as before
      auto both = [&](song::Song& s, std::vector<float>& L, std::vector<float>& R) {
        song::Engine::BounceJob j;
        j.scene = s.sceneJson(48000, s.audioDir());
        j.autoList = s.autoListJson();
        j.out = dir + "/sp" + std::to_string(++n) + ".wav";
        j.to = 8;
        bool done = false, ok = false;
        e->bounce(j, dir, [&](bool o, std::string r) { done = true; ok = o; answer = r; });
        wait(done);
        ai::Audio au;
        std::string er;
        if (!ok || !ai::readWav(j.out, au, er)) std::printf("  (%s %s)\n", answer.c_str(), er.c_str());
        L = au.ch.size() > 0 ? au.ch[0] : std::vector<float>();
        R = au.ch.size() > 1 ? au.ch[1] : L;
      };
      std::vector<float> L, R, L0, R0;
      both(plain, L0, R0);
      { song::Song s; fresh(s); s.setSpace("on", Value::boolean(true)); s.movePlace(1, 2.5, 2.5, 0, false); both(s, L, R);
        const double all = std::sqrt((rms(L, 1, 7) * rms(L, 1, 7) + rms(R, 1, 7) * rms(R, 1, 7)) / (rms(L0, 1, 7) * rms(L0, 1, 7) + rms(R0, 1, 7) * rms(R0, 1, 7)));
        check(rms(R, 1, 7) > 1.5 * rms(L, 1, 7) && has(answer, "\"autoMissing\":[]"), "Stage: a sound placed to the right is heard on the right (" + std::to_string(rms(R, 1, 7) / std::max(1e-9, rms(L, 1, 7))) + ")");
        // (one held note of six partials: each meets a peak or a gap of the echoes, so a little more or less than 1;
        // native/tests/stage_check.cpp measures the loudness itself, with noise, to 1.5 dB)
        check(all > 0.7 && all < 1.4, "Stage: in the room the song is as loud as without it (" + std::to_string(all) + ")"); }
      { song::Song s; fresh(s); s.setSpace("on", Value::boolean(true)); s.movePlace(1, 0, 2, 0, false);
        std::vector<song::Pt> sweep(2);
        sweep[0].b = 0; sweep[0].v = 0.25; sweep[1].b = 8; sweep[1].v = 0.75;
        s.setPoints(1, "p:t:ts:sx", "", sweep, false); both(s, L, R);
        check(rms(L, 0.5, 1.5) > 1.5 * rms(R, 0.5, 1.5) && rms(R, 6.5, 7.5) > 1.5 * rms(L, 6.5, 7.5) && has(answer, "\"autoMissing\":[]"),
              "Stage: a lane on Left / right moves the sound from the left to the right (" + std::to_string(rms(L, 0.5, 1.5) / std::max(1e-9, rms(R, 0.5, 1.5))) + ", " + std::to_string(rms(R, 6.5, 7.5) / std::max(1e-9, rms(L, 6.5, 7.5))) + ")"); }
    }
    std::vector<song::Pt> ramp(2);
    ramp[0].b = 0; ramp[0].v = 0; ramp[1].b = 8; ramp[1].v = 1;
    { song::Song s; fresh(s); s.setPoints(1, "p:" + FQ, "", ramp, false); auto x = render(s);
      check(rms(x, 0.5, 1) < 0.6 * p1 && highs(x, 6, 7) > 1.3 * highs(P, 6, 7) && has(answer, "\"autoMissing\":[]"), "a lane on the filter's Cutoff is in the export (" + std::to_string(rms(x, 0.5, 1) / p1) + ", " + std::to_string(highs(x, 6, 7) / highs(P, 6, 7)) + ")"); }
    {  // Gain and Mix, which the song says nothing about until they are moved
      song::Song s; fresh(s); s.setPoints(1, "p:f:ts:f2:og", "", ramp, false); auto x = render(s);
      check(rms(x, 0.5, 1) < 0.2 * p1 && rms(x, 6, 7) > 4 * p7 && has(answer, "\"autoMissing\":[]"), "a lane on a device's Gain (" + std::to_string(rms(x, 0.5, 1) / p1) + ", " + std::to_string(rms(x, 6, 7) / p7) + ")");
      song::Song m; fresh(m); m.setTrackDevices(1, "mods", parse("[" + mod("lfo", "\"sh\":4,\"sync\":4,\"syn\":true", "f:ts:f1:omx", -1) + "]"), false); auto y = render(m);
      const double shut = highs(P, .5, 1.5), a = highs(y, .5, 1.5), b = highs(y, 2.5, 3.5);
      check(std::max(a, b) > 1.3 * shut && std::min(a, b) < 1.1 * shut && has(answer, "\"autoMissing\":[]"), "an LFO on the filter's Mix lets the untouched saw through, half a bar at a time (" + std::to_string(a / shut) + ", " + std::to_string(b / shut) + ")");
    }
    {  // the track's own Gain and Width (the channel panel): the Gain drives the devices, in an older song it is a second volume behind them
      const std::string G = "t:ts:gain", W = "t:ts:width";
      const char* drive = R"([{"id":"d1","type":"drive","on":true,"p":{"drive":60,"mix":100}}])";
      song::Song d; fresh(d); d.setTrackDevices(1, "fx", parse(drive), false);
      const double dry = rms(render(d), 1, 7);
      check(d.setKnob(G, 12, false) && d.trackValue(1).get("trimIn").boolean(), "a Gain turned for the first time sits before the devices");
      const double in = rms(render(d), 1, 7) / dry;
      d.setMixValue(1, "trimIn", Value::boolean(false));
      const double out = rms(render(d), 1, 7) / dry;
      check(std::fabs(out - 3.981) < 0.01 && in < 0.8 * out && std::fabs(in - 1) > 0.01, "+12 dB: behind a Distortion exactly that, before it the Distortion is driven harder (" + std::to_string(in) + ", " + std::to_string(out) + ")");
      song::Song o; fresh(o); o.setMixValue(1, "trim", Value::num(-6));
      const auto x = render(o);
      double worst = 0;
      for (size_t i = 0; i < std::min(x.size(), P.size()); ++i) worst = std::max(worst, std::fabs(x[i] - P[i] * std::pow(10, -.3)));
      check(worst < 2e-5 && !o.trackValue(1).find("trimIn"), "an older song's Gain stays behind the devices (" + std::to_string(worst) + ")");
      check(o.setKnob(G, 0, false) && o.setKnob(G, 3, false) && !song::findKnob(o.value().get("tracks"), G).front, "also when it is turned, and through 0");
      std::vector<song::Pt> up(2);
      up[0].b = 0; up[0].v = .25; up[1].b = 8; up[1].v = .75;  // -12 to +12 dB
      song::Song l; fresh(l); l.setPoints(1, "p:" + G, "", up, false);
      const auto y = render(l);
      check(rms(y, .5, 1) < 0.45 * p1 && rms(y, 6.5, 7.5) > 2 * rms(P, 6.5, 7.5) && has(answer, "\"autoMissing\":[]"), "a lane on the Gain, at rest in the song (" + std::to_string(rms(y, .5, 1) / p1) + ", " + std::to_string(rms(y, 6.5, 7.5) / rms(P, 6.5, 7.5)) + ")");
      check(l.sendLinks() == std::vector<std::string>{G}, "its device is in the scene because of the lane");
      song::Song w; fresh(w); w.setPoints(1, "p:" + W, "", up, false); render(w);
      check(has(answer, "\"autoMissing\":[]") && has(w.autoListJson(), "\"d\":\"@own\",\"key\":\"width\""), "a lane on the Width");
      const std::string post = d.trackRenderScene(1, song::Song::Render::Post, false, 48000);
      d.setMixValue(1, "trimIn", Value::boolean(true));
      check(!has(post, "@in") && !has(post, "@own") && has(d.trackRenderScene(1, song::Song::Render::Post, false, 48000), "@in") && !has(d.trackRenderScene(1, song::Song::Render::Pre, false, 48000), "@in"),
            "a freeze with the effects has the Gain before them in it, and the one behind them stays live");
      const std::string wide = w.trackRenderScene(1, song::Song::Render::Post, false, 48000);
      check(!has(wide, "@own") && !has(cmds::recordingAuto(w, 1, true), "@own") && has(cmds::recordingAuto(w, 1, true) + w.autoListJson(), "@own"),
            "a moving Width is not in the recording, it stays live behind it");
      // "=": what a version adds is taken off the level that plays, not off the song or an export
      song::Song q; fresh(q); const double v0 = q.liveVols()[1];
      q.setEven("ts", true); q.even["ts"].db[0] = -6;
      check(std::fabs(q.liveVols()[1] / v0 - 0.5012) < 1e-3 && render(q) == P, "same loudness: only what you hear");
      q.setMixValue(1, "fxByp", Value::boolean(true));
      check(q.liveVols()[1] == v0, "Dry plays as it is");
    }
    {  // the level at each device of the track in sight
      song::Song s; fresh(s);
      s.setTrackDevices(1, "fx", parse(R"([{"id":"f1","type":"filter","on":true,"p":{"freq":60,"q":0.7}},{"id":"f2","type":"delay","on":true,"p":{"mix":0,"og":6}}])"), false);
      bool done = false;
      e->load(s.sceneJson(48000, ""), dir, [&](bool, std::string) { done = true; });
      wait(done);
      std::vector<song::Engine::DeviceLevel> got, last;
      e->deviceLevels(got);
      e->play(0);
      auto listen = [&] { last.clear(); for (int i = 0; i < 150; ++i) { e->poll(); if (e->deviceLevels(got)) last = got; std::this_thread::sleep_for(std::chrono::milliseconds(10)); } };
      listen();
      check(last.empty(), "no track in sight: no levels");
      e->showLevels("ts");
      listen();
      auto of = [&](const char* id) { for (auto& l : last) if (l.id == id) return l; return song::Engine::DeviceLevel{}; };
      check(last.size() == 3 && of("inst").peak > 0.005 && of("f2").peak > 0.005 && std::fabs(of("f2").louder - 6) < 0.2 && of("f1").louder < 0, "the level at each device: 6 dB louder at the one with that Gain (" + std::to_string(last.size()) + ", " + std::to_string(of("f2").louder) + ", " + std::to_string(of("f1").louder) + ")");
      e->showLevels("");
      listen();
      listen();
      check(last.empty(), "and none again when the devices are out of sight");
      e->stop();
    }
    {  // a dot with a random range, on a shaped line: an export plays the first pass, and what the lane shows for it is what is heard
      song::Song s, t; fresh(s); fresh(t);
      std::vector<song::Pt> r(2);
      r[0].b = 0; r[0].v = 0.4; r[0].r = 0.3; r[0].s = "sc"; r[1].b = 8; r[1].v = 0.5; r[1].r = 0.2;
      s.setPoints(1, "p:" + VOL, "", r, false);
      std::vector<song::Pt> first = song::pickedPts(r, 1, song::rndSalt(VOL));
      for (song::Pt& q : first) q.r = 0;
      t.setPoints(1, "p:" + VOL, "", first, false);
      const auto x = render(s), y = render(s), z = render(t);
      double worst = 0;
      for (size_t i = 0; i < std::min(x.size(), z.size()); ++i) worst = std::max(worst, (double)std::fabs(x[i] - z[i]));
      check(!x.empty() && x == y && has(answer, "\"autoMissing\":[]"), "random dots: the same song gives the same export");
      check(z.size() == x.size() && rms(z, 1, 7) > 1e-3 && worst < 1e-3, "and it sounds as the lane shows it (" + std::to_string(worst) + ")");
    }
    { song::Song s; fresh(s); auto X = ramp; std::swap(X[0].v, X[1].v); X[1].v = 0; s.setPoints(1, "p:" + CUT, "", X, false); auto x = render(s);
      check(rms(x, 7, 7.8) < 0.6 * p7 && has(answer, "\"autoMissing\":[]"), "a lane on the instrument's Cutoff (" + std::to_string(rms(x, 7, 7.8) / p7) + ")"); }
    { song::Song s; fresh(s); s.setPoints(1, "p:" + SD, "", ramp, false); auto x = render(s);
      std::vector<float> d(std::min(x.size(), P.size())); for (size_t i = 0; i < d.size(); ++i) d[i] = x[i] - P[i];
      check(rms(d, 6, 7.5) > 0.05 * p7 && rms(d, 6, 7.5) > 2 * rms(d, 0.5, 1.5), "a lane on a send opens the reverb"); }
    { song::Song s; fresh(s); s.setTrackDevices(1, "mods", parse("[" + mod("lfo", "\"sh\":4,\"sync\":4,\"syn\":true", VOL, 0.8) + "]"), false); auto x = render(s);
      check(rms(x, 2.5, 3.5) < 0.05 * rms(x, 0.5, 1.5) && rms(x, 4.5, 5.5) > 0.5 * p1, "a square LFO on the volume: on for half a bar, off for half a bar"); }
    { song::Song s; fresh(s); s.setTrackFlag(0, "mute", false);
      auto K = render(s, {"tk"});
      s.setTrackDevices(1, "mods", parse("[" + mod("side", "\"src\":\"tk\",\"th\":-40,\"at\":2,\"rl\":60,\"inv\":true", VOL, 1) + "]"), false);
      auto x = render(s);
      std::vector<float> d(std::min(x.size(), K.size())); for (size_t i = 0; i < d.size(); ++i) d[i] = x[i] - K[i];
      const double hit = rms(d, 4.05, 4.2), rest = rms(d, 4.85, 4.98);
      check(hit < 0.6 * rest && rest > 0.3 * p1, "the Sidechain modulator ducks the saw under the kick (" + std::to_string(hit) + " against " + std::to_string(rest) + ")"); }
    {  // clip envelopes: on an instrument clip and on an audio clip, a volume that falls to nothing, then a filter that closes
      std::vector<song::Pt> fall(2);
      fall[0].b = 0; fall[0].v = 0.75; fall[1].b = 8; fall[1].v = 0;
      song::Song s; fresh(s);
      s.setPoints(1, "vol", "cs", fall, false);
      const auto x = render(s);
      check(rms(x, 0.2, 0.6) > 0.7 * rms(P, 0.2, 0.6) && rms(x, 7, 7.8) < 0.1 * p7, "a Volume envelope on an instrument clip is heard (" + std::to_string(rms(x, 7, 7.8) / p7) + ")");
      s.setEnvOff({{"cs", "vol"}}, true);
      check(std::fabs(rms(render(s), 7, 7.8) / rms(P, 7, 7.8) - 1) < 0.02, "Bypass gives the clip's own sound back");
      song::Song f; fresh(f);
      f.setPoints(1, "cut", "cs", fall, false);
      check(highs(render(f), 6, 7) < 0.3 * highs(P, 6, 7), "a Filter cutoff envelope closes the sound");
      song::Song w; w.openValue(parse(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Tone","kind":"audio","color":"#7a8bff","vol":0.8,"pan":0,"fx":[],"sends":{},"lanes":[],
        "clips":[{"id":"ca","name":"T","start":0,"len":8,"off":0,"buf":"tone"}]}]})"), "Tone");
      std::string ae;
      w.writeAudio(dir, ae);
      std::vector<float> tone(192000);
      for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.3f * (float)std::sin(i * 2 * 3.14159265358979 * 220 / 48000);
      std::string er;
      check(w.addAudioAs("tone", tone, tone, 48000, er) == "tone", "a tone as an audio clip " + er);
      const auto T0 = render(w);
      w.setPoints(0, "vol", "ca", fall, false);
      const auto T1 = render(w);
      check(rms(T0, 7, 7.8) > 0.02 && rms(T1, 7, 7.8) < 0.1 * rms(T0, 7, 7.8) && rms(T1, 0.2, 0.6) > 0.7 * rms(T0, 0.2, 0.6), "a Volume envelope on an audio clip is heard (" + std::to_string(rms(T1, 7, 7.8) / std::max(1e-9, rms(T0, 7, 7.8))) + ")");
    }
    {  // a Vector Map on the volume of a steady tone: the export follows the particle the picture shows, and does so every time
      song::Song w; w.openValue(parse(R"({"bpm":90,"master":0,"tracks":[{"id":"ta","name":"Tone","kind":"audio","color":"#7a8bff","vol":0.4,"pan":0,"fx":[],"sends":{},"lanes":[],
        "clips":[{"id":"ca","name":"T","start":0,"len":8,"off":0,"buf":"tone"}]}]})"), "Tone");
      std::string er;
      w.writeAudio(dir, er);
      std::vector<float> tone(48000 * 6);
      for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.3f * (float)std::sin(i * 2 * 3.14159265358979 * 500 / 48000);
      w.addAudioAs("tone", tone, tone, 48000, er);
      const auto T0 = render(w);
      Value m = fm::objWith(parse(R"({"id":"v1","type":"vmap","routes":[{"pid":"t:ta:vol","d":0.4},{"pid":"t:ta:pan","d":0,"pt":2,"at":"d"}]})"), fm::key("p"), song::vmDefaults("orbit"));
      w.setTrackDevices(0, "mods", song::vmFix(fm::makeArr({m})), false);
      m = w.value().get("tracks").at(0).get("mods").at(0);
      check(song::vmOut(m, 0).pt == 0 && m.get("routes").at(0).get("at").str() == "x" && song::vmOut(m, 1).pt == 2 && song::vmOut(m, 1).at == al::vmap::DIST, "a new output follows the next particle, one that has its own keeps it");
      const auto T1 = render(w), T2 = render(w);
      const auto t = al::vmap::find(song::vmPar(m));
      check(t && has(answer, "\"autoMissing\":[]"), "421Thalamus worked its movement out");
      const song::Knob k = song::findKnob(w.value().get("tracks"), "t:ta:vol");
      double worst = 0, lo = 9, hi = 0, again = 0;
      const size_t win = 960;  // 20 ms
      for (size_t i = 4; t && (i + 1) * win < std::min(T0.size(), T1.size()) && i < 250; ++i) {
        double a = 0, b = 0;
        for (size_t j = i * win; j < (i + 1) * win; ++j) { a += T0[j] * T0[j]; b += T1[j] * T1[j]; }
        const double got = std::sqrt(b / a) * k.value, want = k.real(k.base() + .4 * al::vmap::value(song::vmPar(m), t->at((i + .5) * .02, 0), al::vmap::AX));
        worst = std::max(worst, std::fabs(got - want)); lo = std::min(lo, got); hi = std::max(hi, got);
      }
      for (size_t i = 0; i < std::min(T1.size(), T2.size()); ++i) again = std::max(again, (double)std::fabs(T1[i] - T2[i]));
      check(worst < 0.03 && hi > 2 * lo, "a Vector Map moves the volume as its particle flies (" + std::to_string(lo) + " to " + std::to_string(hi) + ", off by " + std::to_string(worst) + " at most)");
      check(!T1.empty() && again == 0, "and the same way in every export");
    }
    {  // Sigil on the volume of a steady tone: the export follows the dot of the picture, also when its own dials are moved
      auto tune = [&](song::Song& w, double start) {
        w.openValue(parse(R"({"bpm":120,"master":0,"tracks":[{"id":"ta","name":"Tone","kind":"audio","color":"#7a8bff","vol":0.4,"pan":0,"fx":[],"sends":{},"lanes":[],
          "clips":[{"id":"ca","name":"T","start":)" + std::to_string(start) + R"(,"len":16,"off":0,"buf":"tone"}]}]})"), "Tone");
        std::string er;
        w.writeAudio(dir, er);
        std::vector<float> tone(48000 * 9);
        for (size_t i = 0; i < tone.size(); ++i) tone[i] = 0.3f * (float)std::sin(i * 2 * 3.14159265358979 * 500 / 48000);
        w.addAudioAs("tone", tone, tone, 48000, er);
      };
      auto sigil = [&](const char* p, const char* routes) {
        Value P = song::sgDefaults("round");
        const Value q = parse(p);
        for (uint32_t i = 0; i < q.obj()->size(); ++i) P = fm::objWith(P, q.obj()->keyAt(i), q.obj()->valAt(i));
        return fm::objWith(fm::objWith(parse(R"({"id":"s1","type":"sigil"})"), fm::key("p"), P), fm::key("routes"), parse(routes));
      };
      song::Song w;
      tune(w, 0);
      const auto T0 = render(w);
      const song::Knob k = song::findKnob(w.value().get("tracks"), "t:ta:vol");
      // how loud each 20 ms are, as the fader's travel from where it stands
      auto follow = [&](const std::vector<float>& T1, const std::function<double(double)>& want, double* lo, double* hi) {
        double worst = 0;
        *lo = 9; *hi = -9;
        const size_t win = 960;
        for (size_t i = 4; (i + 1) * win < std::min(T0.size(), T1.size()) && i < 380; ++i) {
          double a = 0, b = 0;
          for (size_t j = i * win; j < (i + 1) * win; ++j) { a += T0[j] * T0[j]; b += T1[j] * T1[j]; }
          const double got = std::sqrt(b / a) * k.value, v = k.real(k.base() + want((i + .5) * .02));
          worst = std::max(worst, std::fabs(got - v)); *lo = std::min(*lo, got); *hi = std::max(*hi, got);
        }
        return worst;
      };
      double lo, hi;
      Value m = sigil(R"({"sa":"star","sync":4,"turn":1,"re":0.2,"size":0.9,"ro":0.3})", R"([{"pid":"t:ta:vol","d":0.3,"x":-1,"s":0.25,"c":-0.05,"at":"y"}])");
      w.setTrackDevices(0, "mods", fm::makeArr({m}), false);
      const auto T1 = render(w), T1b = render(w);
      double off = follow(T1, [&](double t) { const song::SgOut o = song::sgOut(m, 0); return .3 * al::sigil::value(song::sgPlace(m, &o, t * 2, t), al::sigil::AY) - .05; }, &lo, &hi);
      check(has(answer, "\"autoMissing\":[]") && off < .03 && hi > 1.5 * lo, "Sigil: the volume goes where the picture's dot is (" + std::to_string(lo) + " to " + std::to_string(hi) + ", off by " + std::to_string(off) + " at most)");
      check(!T1.empty() && T1 == T1b, "Sigil: the same way in every export");
      // an LFO in time moves its Speed: one lap takes a bar, a half or two. The same bar is the same again after a start from anywhere
      Value fast = parse(R"({"id":"l1","type":"lfo","p":{"sh":4,"sync":8,"syn":true,"ph":0,"uni":true,"amt":1},"routes":[{"pid":"m:ta:s1:sync","d":0.0833333333}]})");
      m = sigil(R"({"sa":"circle","sync":4})", R"([{"pid":"t:ta:vol","d":0.3,"at":"x"}])");
      w.setTrackDevices(0, "mods", fm::makeArr({m, fast}), false);
      const auto T2 = render(w);
      off = follow(T2, [&](double t) { const double b = t * 2, half = std::fmod(b, 8); const double laps = std::floor(b / 8) * 3 + (half < 4 ? half / 2 : 2 + (half - 4) / 4); return .3 * std::sin(2 * 3.14159265358979 * laps); }, &lo, &hi);
      check(has(answer, "\"autoMissing\":[]") && off < .03, "Sigil: an LFO moves its Speed, whole note lengths, without a jump (off by " + std::to_string(off) + ")");
      // automation of another dial: Size from nothing to full
      w.setTrackDevices(0, "mods", fm::makeArr({m}), false);
      std::vector<song::Pt> grow(2);
      grow[0].b = 0; grow[0].v = 0; grow[1].b = 16; grow[1].v = .5;
      w.setPoints(0, "p:m:ta:s1:size", "", grow, false);
      const auto T3 = render(w);
      off = follow(T3, [&](double t) { return .3 * (t / 8) * std::sin(2 * 3.14159265358979 * t / 2); }, &lo, &hi);
      check(off < .03, "Sigil: automation of its Size (" + std::to_string(off) + ")");
      w.setLaneOff(0, "p:m:ta:s1:size", true);
      // an Envelope and the sound itself: the dot runs on, and the export is still the same every time
      Value push = sigil(R"({"sa":"square","sync":16,"pu":1})", R"([{"pid":"t:ta:pan","d":0.5,"at":"x"},{"pid":"t:ta:vol","d":0.2,"at":"y"}])");
      w.setTrackDevices(0, "mods", fm::makeArr({push}), false);
      const auto T4 = render(w), T4b = render(w);
      Value calm = sigil(R"({"sa":"square","sync":16,"pu":0})", R"([{"pid":"t:ta:pan","d":0.5,"at":"x"},{"pid":"t:ta:vol","d":0.2,"at":"y"}])");
      w.setTrackDevices(0, "mods", fm::makeArr({calm}), false);
      const auto T5 = render(w);
      auto turns = [&](const std::vector<float>& T) {  // how often the loudness passes its middle
        std::vector<double> e;
        double sum = 0;
        for (size_t i = 4; (i + 1) * 960 < std::min(T.size(), T0.size()) && i < 380; ++i) { e.push_back(rms(T, i * .04, (i + 1) * .04)); sum += e.back(); }
        while (!e.empty() && e.back() < 1e-5) e.pop_back();
        int n = 0;
        const double mid = sum / std::max<size_t>(1, e.size());
        for (size_t i = 1; i < e.size(); ++i) n += (e[i] > mid) != (e[i - 1] > mid);
        return n;
      };
      check(T4 == T4b && turns(T4) >= turns(T5) + 6, "Sigil: a loud sound pushes the dot on (" + std::to_string(turns(T5)) + " turns without, " + std::to_string(turns(T4)) + " with Push)");

      // Tide: two floats on the volume: the export goes where the water of the picture stands
      auto tide = [&](const char* p, const char* routes) {
        Value P = song::tmDefaults("swell");
        const Value q = parse(p);
        for (uint32_t i = 0; i < q.obj()->size(); ++i) P = fm::objWith(P, q.obj()->keyAt(i), q.obj()->valAt(i));
        return fm::objWith(fm::objWith(parse(R"({"id":"w1","type":"tide"})"), fm::key("p"), P), fm::key("routes"), parse(routes));
      };
      Value sea = tide(R"({"sync":4,"wa":2,"ri":0.6,"re":0.3,"lv":0.1})", R"([{"pid":"t:ta:vol","d":0.3,"s":0.7,"c":-0.05,"at":"h"}])");
      w.setTrackDevices(0, "mods", fm::makeArr({sea}), false);
      const auto W1 = render(w), W1b = render(w);
      off = follow(W1, [&](double t) { return song::tmValue(sea, song::tmOut(sea, 0), t * 2, t); }, &lo, &hi);
      check(has(answer, "\"autoMissing\":[]") && off < .03 && hi > 1.5 * lo && W1 == W1b, "Tide: the volume rides on the picture's water, the same way every time (off by " + std::to_string(off) + ")");
      // an LFO moves its Waves
      Value more = parse(R"({"id":"l1","type":"lfo","p":{"sh":4,"sync":8,"syn":true,"ph":0,"uni":true,"amt":1},"routes":[{"pid":"m:ta:w1:wa","d":0.2}]})");
      w.setTrackDevices(0, "mods", fm::makeArr({sea, more}), false);
      const auto W2 = render(w);
      off = follow(W2, [&](double t) {
        const song::Knob q = song::findKnob(w.value().get("tracks"), "m:ta:w1:wa");
        return song::tmValue(song::modDialSet(sea, "wa", q.real(q.base() + (std::fmod(t * 2, 8) < 4 ? .2 : 0))), song::tmOut(sea, 0), t * 2, t);
      }, &lo, &hi);
      check(off < .06, "Tide: an LFO moves its Waves (off by " + std::to_string(off) + ")");
      // the sound itself throws a stone when it begins: the ring lifts the float, then the water is calm again
      song::Song w2;
      tune(w2, 4);
      const Value calmSea = tide(R"({"sync":64,"wa":0.25,"ri":0,"lv":-1,"st":1,"wh":0.5,"by":"s","ca":0.8})", R"([{"pid":"t:ta:vol","d":0.1,"s":0.5,"at":"h"}])");
      w2.setTrackDevices(0, "mods", fm::makeArr({calmSea}), false);
      const auto W3 = render(w2), W3b = render(w2);
      w2.setTrackDevices(0, "mods", fm::makeArr({song::modDialSet(calmSea, "st", 0)}), false);
      const auto W4 = render(w2);  // the same water without stones
      const double hit = rms(W3, 4, 4.2), none = rms(W4, 4, 4.2), after = rms(W3, 7, 7.9), still = rms(W4, 7, 7.9);
      check(W3 == W3b && hit > 1.15 * none && none > 0 && std::fabs(after / still - 1) < .05, "Tide: a hit throws a stone, its ring lifts the float and the water is calm again (" + std::to_string(hit) + " with it, " + std::to_string(none) + " without; later " + std::to_string(after) + ", " + std::to_string(still) + ")");
    }
    { song::Song s; fresh(s); s.setTrackFlag(0, "mute", false); std::vector<song::Pt> one(1); one[0].v = 0.9; s.setPoints(1, "p:" + VOL, "", one, false);
      song::Song k; k.openValue(parse(kSong), "Knobs");
      auto a = render(s, {"tk"}), b = render(k, {"tk"});
      double worst = 0; for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) worst = std::max(worst, (double)std::fabs(a[i] - b[i]));
      check(!a.empty() && worst < 1e-6, "the kick's stem has only the kick, although the saw has a volume lane"); }
  }
#endif
  (void)engine;
  std::printf("%d checks, %d failed\n", gChecks, gFails);
  return gFails ? 1 : 0;
}
