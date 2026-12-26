// Fortuan Native (task NGP4): Lessons (see lessons.h). Ported from the page's LM_LESSONS / LM_CHECK / LM_LIVE / LM_FIX.
#include "lessons/lessons.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include "arrange/arrange.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "core/ui/win_tab.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "song/song.h"

namespace fn::lessons {

using fm::Value;

const std::vector<LessonDef>& all() {
  static const std::vector<LessonDef> L = {
    {"lm.rollingBass", "A rolling bass", 3, "Bass", {
      {"tempo", "Set a psytrance tempo", "Drag the tempo, scroll on it, or click it and use the arrow keys. Psytrance usually sits between 138 and 148 BPM; this lesson uses 143 to 147."},
      {"playing", "Press Play and keep it playing", "Space works too. From here on every step reacts while you listen."},
      {"roll", "Fill the three 16ths after each kick", "Double-click the Bass clip to open it in the piano roll. The kick plays on every beat; a rolling bass plays the three 16ths in between, and none on the beat."},
      {"decay", "Make each note shorter than a 16th", "Open the Bass synth and turn Decay down while it plays. A note longer than a 16th blurs into the next one and smears the roll."},
      {"cutoff", "Shape the tone with Cutoff", "Move Cutoff on the Bass synth while it plays. Lower is rounder, higher brings out the bite. Between 300 Hz and 2 kHz suits a rolling bass.", true, true}}},
    {"lm.sidechain", "Sidechain kick and bass", 2, "Groove", {
      {"playing", "Press Play", "Listen to the kick and the bass sharing the low end."},
      {"pumpOn", "Turn the pump on", "On the Bass track, switch on its Sidechain device (or add one). The pump lowers the bass each time the kick hits."},
      {"depth", "Duck the bass under the kick", "Set Depth between 50 and 80 %. The dip in its picture is the room the kick gets."},
      {"release", "Let it come back in time", "The release (Shape on the Sidechain device) sets how fast the bass returns. Near one 16th, the bass breathes with the groove."},
      {"compare", "Compare: off, then on", "Switch the pump off and on again. Hearing it without the pump is the quickest way to judge it.", true, true}}},
    {"lm.filterBuild", "A build with a filter sweep", 3, "Arrangement", {
      {"loopBuild", "Loop the Build", "Click the Build section above the tracks (or right-click it and loop it). The loop plays it again and again while you work."},
      {"dark", "Start dark", "Turn the Bass Cutoff all the way down, under 200 Hz. The sweep starts from here."},
      {"writeOn", "Turn on automation write", "Click Read on the transport bar until it says Touch or Latch. While it is on, every knob you move during play is written as a line."},
      {"playing", "Press Play", "Recording starts when you move the knob, not when you press Play."},
      {"sweep", "Sweep Cutoff up across the Build", "Turn Cutoff slowly from low to high while the Build plays. Fortuan writes the movement as a line on the Bass track."},
      {"writeOff", "Turn write off and listen", "Set the automation button back to Read. Now the line plays the knob for you: watch Cutoff move on its own."}}},
    {"lm.mixDrop", "Mixing a drop", 4, "Mixing", {
      {"loopDrop", "Loop the Drop and play it", "Click the Drop section above the tracks, then press Play."},
      {"soloKick", "Solo the kick", "Mix from the kick up: on its own it sets the level everything else fits under."},
      {"kickLevel", "Kick peaks near -6 dBFS", "Drag the Kick level until the master peak sits between -8 and -4 dBFS. That leaves room for the bass and the master."},
      {"unsolo", "Unsolo the kick", "Bring the whole drop back."},
      {"bassFit", "Fit the bass under the kick", "Set the Bass level so the master peak stays under -1 dBFS and the bass sits at least 2 dB under the kick. These are starting points that leave room, not rules."},
      {"pumpCheck", "Check the pump", "With the pump on and at least 30 % Depth, the kick cuts through without turning it up."}}},
  };
  return L;
}

namespace {

std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
bool has(const std::string& s, std::initializer_list<const char*> ws) { std::string l = lower(s); for (auto* w : ws) if (l.find(w) != std::string::npos) return true; return false; }
std::string fmt(const char* f, double a) { char b[96]; std::snprintf(b, sizeof b, f, a); return b; }
std::string sv(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }

double syncBeats(const std::string& s) {
  static const std::map<std::string, double> M = {{"1/2", 2}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/4 triplet", 2.0 / 3}, {"1/8", .5}, {"1/8 dotted", .75}, {"1/8 triplet", 1.0 / 3}, {"1/16", .25}};
  auto it = M.find(s);
  return it == M.end() ? 1 : it->second;
}

class Card;

}  // namespace

class Runner {
 public:
  explicit Runner(AppCore& a) : app(a) {}
  AppCore& app;
  const LessonDef* les = nullptr;
  int i = 0;
  bool ok = false;
  double okAt = -1;
  struct Snap { double cut = 0; int tog = 0; std::string clip; } s0;
  int tog = 0;
  int pumpWas = -1;  // -1 unknown, 0 off, 1 on
  std::deque<std::pair<double, double>> pk;  // (time, master peak dBFS)
  Card* card = nullptr;

  ui::ArrangeScreen* A() const { return app.arrangement(); }
  // an open song, also one without a single track yet: "Do it for me" adds what a step needs
  song::Song* S() const { auto* a = A(); return a && a->song() && !(app.frame().noSong && app.frame().noSong()) ? a->song() : nullptr; }
  double now() const { return app.ui().now(); }

  // ---- what the lessons look at (LM_G)
  std::map<std::string, std::string> mine;  // the tracks "Do it for me" added: "bass" / "kick" -> track id
  bool shapesSound() const { return les && (std::string(les->id) == "lm.rollingBass" || std::string(les->id) == "lm.filterBuild"); }
  // the song's Bass or Kick: by its name, its instrument, then (kick) a drum track. A lesson that turns Decay and Cutoff takes the
  // first Bass that has both
  int trk(const std::string& k) const {
    song::Song* s = S();
    if (!s) return -1;
    if (auto m = mine.find(k); m != mine.end())
      for (size_t t = 0; t < s->tracks.size(); ++t) if (s->tracks[t].id == m->second) return (int)t;
    std::vector<int> L, hit;
    for (const char* kind : {"inst", "audio"})
      for (size_t t = 0; t < s->tracks.size(); ++t) if (s->tracks[t].kind == kind && (s->tracks[t].kind == "inst" || !s->tracks[t].clips.empty())) L.push_back((int)t);
    auto take = [&](auto fits) { for (int t : L) if (std::find(hit.begin(), hit.end(), t) == hit.end() && fits(t)) hit.push_back(t); };
    take([&](int t) { return lower(s->tracks[t].name) == k; });
    take([&](int t) { const std::string n = lower(s->tracks[t].name); return n.find(k) != std::string::npos && !(k == "bass" && n.find("kick") != std::string::npos); });
    take([&](int t) {
      const std::string ty = instOf(t);
      if (lower(ty).find(k) != std::string::npos) return true;
      const dev::DeviceDef* d = dev::Catalog::get().inst(ty);
      return k == "bass" && d && has(d->group, {"bass"}) && !has(s->tracks[t].name, {"kick", "lead"});
    });
    if (k == "kick") take([&](int t) { return has(s->tracks[t].name, {"drum", "beat"}) || instOf(t) == "drums"; });
    if (k == "bass" && shapesSound()) for (int t : hit) if (teaches(t)) return t;
    return hit.empty() ? -1 : hit[0];
  }
  std::string instOf(int t) const { return sv(S()->trackValue(t).get("inst").get("preset")); }
  bool teaches(int t) const { Par p; return par(t, "decay", p) && par(t, "cutoff", p); }
  double six() const { song::Song* s = S(); return 60000.0 / (s ? s->bpm : 120) / 4; }
  // the stretch a lesson works on: the section with that name, or in a song without one the loop that is on
  struct Span { double a = 0, b = 0; std::string name; };
  bool sec(std::initializer_list<const char*> ws, Span& r) const {
    for (auto& x : S()->sections) if (!x.side && has(x.name, ws)) { r = {x.start, x.start + x.len, x.name}; return true; }
    return false;
  }
  bool named(bool drop, Span& r) const {
    return drop ? sec({"drop"}, r) || sec({"peak", "climax", "full", "chorus", "hook"}, r) : sec({"build", "rise"}, r);
  }
  bool span(bool drop, Span& r) const {
    if (named(drop, r)) return true;
    song::Song* s = S();
    if (!s->loopOn || s->loopB - s->loopA < 4 - 1e-6) return false;
    r = {s->loopA, s->loopB, ""};
    return true;
  }
  bool loops(const Span& r) const {
    song::Song* s = S();
    return s->loopOn && std::fabs(s->loopA - r.a) < .51 && std::fabs(s->loopB - r.b) < .51;
  }
  bool loopsOn(bool drop) const { Span r; return span(drop, r) && loops(r); }
  bool playing() const { return A() && A()->playing(); }
  double at() const { return playing() ? A()->beatNow() : A()->cursor(); }
  const song::Clip* clipOf(int t) const {
    song::Song* s = S();
    if (!s || t < 0) return nullptr;
    std::vector<const song::Clip*> M;
    for (auto& c : s->tracks[t].clips) if (c.midi) M.push_back(&c);
    const double b = at();
    for (auto* c : M) if (b >= c->start && b < c->start + c->len) return c;
    if (s->loopOn) for (auto* c : M) if (s->loopA >= c->start && s->loopA < c->start + c->len) return c;
    const song::Clip* best = nullptr;
    for (auto* c : M) if (!best || c->notes.size() > best->notes.size()) best = c;
    return best;
  }
  const song::Clip* clipById(const std::string& id) const {
    song::Song* s = S();
    int t, c;
    return s && !id.empty() && s->findClip(id, t, c) ? &s->tracks[t].clips[c] : nullptr;
  }
  const song::Clip* stepClip() const { auto* c = clipById(s0.clip); return c ? c : clipOf(trk("bass")); }
  struct Roll { int off = 0, on = 0, want = 0; };  // want: the 16ths between the beats in the clip's first bar (12, fewer in a short clip)
  Roll roll(const song::Clip* c) const {
    Roll r;
    if (!c) return r;
    const double b0 = std::floor(c->off);
    for (int k = 0; k < 16; ++k) { const double q = b0 + k * .25; if (k % 4 && q >= c->off - 1e-6 && q < c->off + c->len - 1e-6) ++r.want; }
    std::set<int> seen;
    for (auto& n : S()->clipNotes(c->id)) {
      if (n.s < c->off - .03 || n.s >= c->off + c->len - 1e-6) continue;
      const double x = (n.s - b0) * 4;
      const int k = (int)std::lround(x);
      if (k < 0 || k > 15 || std::fabs(x - k) > .12 || seen.count(k)) continue;
      seen.insert(k);
      if (k % 4) ++r.off; else ++r.on;
    }
    return r;
  }
  bool rolls(const song::Clip* c) const { auto r = roll(c); return r.want > 0 && r.off == r.want && r.on == 0; }
  struct Par { std::string k; double v = 0, lo = 0, hi = 1e9, ms = 1; };  // ms: the value times this = milliseconds
  // a knob by its job: its name and unit come from the catalogue. A setting the song does not hold stands at its start value
  bool par(int t, const char* what, Par& p) const {
    if (t < 0 || !S() || S()->tracks[t].kind != "inst") return false;
    static const std::map<std::string, std::vector<const char*>> PK = {{"decay", {"d", "decay", "dec", "d1", "ad"}}, {"cutoff", {"cut", "cutoff", "fc"}}};
    const bool dec = std::string(what) == "decay";
    const dev::DeviceDef* d = dev::Catalog::get().inst(instOf(t));
    if (!d || d->type == "vst3") return false;
    const Value I = S()->trackValue(t).get("inst");
    for (auto* k : PK.at(what)) {
      const dev::ParamDef* q = d->param(k);
      if (!q || !(dec ? q->unit == "s" || q->unit == "ms" : q->unit == "Hz")) continue;
      const Value v = I.get(k);
      p = {k, v.isNum() ? v.num() : q->def, q->lo, q->hi, q->unit == "s" ? 1000.0 : 1.0};
      return true;
    }
    return false;
  }
  double decMs(int t) const { Par p; return par(t, "decay", p) ? p.v * p.ms : std::nan(""); }
  struct Pump { int slot = -1; bool side = true, on = false; double depth = 0, rel = 0, per = 0; };
  bool pump(int t, Pump& P) const {
    if (t < 0) return false;
    Value F = S()->trackValue(t).get("fx");
    for (size_t i = 0; i < F.size(); ++i) {
      const std::string ty = sv(F.at(i).get("type"));
      if (ty != "side" && ty != "duck") continue;
      Value p = F.at(i).get("p");
      P.slot = (int)i;
      P.side = ty == "side";
      P.on = !(F.at(i).get("on").isBool() && !F.at(i).get("on").boolean());
      auto num = [&](const char* k) { return p.get(k).isNum() ? p.get(k).num() : 0.0; };
      if (P.side) {
        P.per = syncBeats(sv(p.get("sync")).empty() ? "1/4" : sv(p.get("sync"))) * 60000 / S()->bpm;
        P.depth = num("depth");
        P.rel = num("shape") / 100 * P.per;
      } else {
        P.depth = num("amt");
        P.rel = num("rl");
      }
      return true;
    }
    return false;
  }
  double db(int t) const { return t < 0 ? -90 : 20 * std::log10(std::max(1e-6, S()->tracks[t].vol)); }
  bool soloOnly(int t) const { if (t < 0) return false; auto& T = S()->tracks; if (!T[t].solo) return false; for (size_t i = 0; i < T.size(); ++i) if ((int)i != t && T[i].solo) return false; return true; }
  bool noSolo() const { for (auto& x : S()->tracks) if (x.solo) return false; return true; }
  bool autoW() const { return A()->autoRec != ui::ArrangeScreen::AutoRec::Off; }
  struct Lane { double cover = 0, span = 0; };
  bool lane(int t, const Span& sc, Lane& best) const {
    if (t < 0) return false;
    bool any = false;
    const std::string tid = S()->tracks[t].id;
    for (auto& [id, P] : S()->pauto) {
      if (id.find(tid) == std::string::npos || has(id, {":vol", ":pan"})) continue;
      double lo = 1, hi = 0, b0 = 1e9, b1 = -1e9;
      int n = 0;
      for (auto& q : P) {
        if (q.b < sc.a - 1e-6 || q.b > sc.b + 1e-6) continue;
        ++n; lo = std::min(lo, q.v); hi = std::max(hi, q.v); b0 = std::min(b0, q.b); b1 = std::max(b1, q.b);
      }
      if (n < 2) continue;
      Lane L{(b1 - b0) / (sc.b - sc.a), hi - lo};
      if (!any || L.cover + L.span > best.cover + best.span) best = L;
      any = true;
    }
    return any;
  }
  bool anyLine(int t) const {
    if (t < 0) return false;
    const std::string tid = S()->tracks[t].id;
    for (auto& [id, P] : S()->pauto) if (id.find(tid) != std::string::npos && !has(id, {":vol", ":pan"}) && P.size() > 1) return true;
    return false;
  }
  double peak() const { double m = -90; for (auto& x : pk) m = std::max(m, x.second); return m; }

  // ---- LM_CHECK
  bool check(const std::string& c) const {
    if (!S() || !A()) return false;
    const int b = trk("bass"), k = trk("kick");
    Par p;
    Pump P;
    Lane L;
    Span sp;
    if (c == "tempo") return S()->bpm >= 143 && S()->bpm <= 147;
    if (c == "playing") return playing();
    if (c == "roll") return rolls(stepClip());
    if (c == "decay") { double d = decMs(b); return !std::isnan(d) && d < six(); }
    if (c == "cutoff") return par(b, "cutoff", p) && s0.cut > 0 && std::fabs(std::log2(p.v / s0.cut)) > .4 && p.v >= 300 && p.v <= 2000;
    if (c == "pumpOn") return pump(b, P) && P.on;
    if (c == "depth") return pump(b, P) && P.on && P.depth >= 50 && P.depth <= 85;
    if (c == "release") { if (!pump(b, P) || !P.on) return false; double r = P.rel / six(); return r >= .6 && r <= 1.5; }
    if (c == "compare") return tog - s0.tog >= 2 && pump(b, P) && P.on;
    if (c == "loopBuild") return loopsOn(false);
    if (c == "dark") return par(b, "cutoff", p) && p.v < 200;
    if (c == "writeOn") return autoW();
    if (c == "sweep") return span(false, sp) && lane(b, sp, L) && L.cover >= .4 && L.span >= .35;
    if (c == "writeOff") return !autoW() && anyLine(b);
    if (c == "loopDrop") return loopsOn(true) && playing();
    if (c == "soloKick") return soloOnly(k);
    if (c == "kickLevel") { double m = peak(); return soloOnly(k) && playing() && m >= -8 && m <= -4; }
    if (c == "unsolo") return noSolo();
    if (c == "bassFit") { double m = peak(); return playing() && k >= 0 && b >= 0 && m < -1 && m > -16 && db(b) <= db(k) - 2; }
    if (c == "pumpCheck") return pump(b, P) && P.on && P.depth >= 30;
    return false;
  }

  // ---- LM_LIVE
  std::string live(const std::string& c) const {
    if (!S() || !A()) return "Open a song first.";
    const int b = trk("bass"), k = trk("kick");
    Par p;
    Pump P;
    Lane L;
    Span sp;
    const std::string bpm = fmt("%.0f", S()->bpm);
    if (c == "tempo") return "Now " + fmt("%.1f", S()->bpm) + " bpm · target 143 to 147";
    if (c == "roll") {
      const song::Clip* cl = stepClip();
      if (!cl) return b < 0 ? "No Bass track yet. Do it for me adds one." : "No notes on the Bass yet. Do it for me adds them.";
      auto r = roll(cl);
      std::string s = std::to_string(r.off) + " of " + std::to_string(r.want) + " placed in the first bar of \"" + (cl->name.empty() ? "Bass" : cl->name) + "\"";
      if (r.on) s += " · " + std::to_string(r.on) + " on a kick step: clear " + (r.on > 1 ? "those" : "it");
      return s;
    }
    if (c == "decay") {
      double d = decMs(b);
      if (std::isnan(d)) return b < 0 ? "No Bass track yet. Do it for me adds one." : "This Bass has no Decay to turn. Do it for me adds one that has.";
      return "Decay " + fmt("%.0f", d) + " ms · 1/16 at " + bpm + " bpm = " + fmt("%.0f", six()) + " ms · " + (d < six() ? "fits ✓" : "still overlaps");
    }
    if (c == "cutoff" || c == "dark") {
      if (!par(b, "cutoff", p)) return b < 0 ? "No Bass track yet. Do it for me adds one." : "This Bass has no Cutoff to turn. Do it for me adds one that has.";
      if (c == "dark") return "Cutoff " + fmt("%.0f", p.v) + " Hz · under 200";
      return "Cutoff " + fmt("%.0f", p.v) + " Hz · moved " + fmt("%.1f", s0.cut > 0 ? std::fabs(std::log2(p.v / s0.cut)) : 0.0) + " oct · aim for 300 to 2000 Hz";
    }
    if (c == "pumpOn") return pump(b, P) ? std::string(P.on ? "Pump on ✓" : "Pump off") : "No pump on the Bass yet: Do it for me adds a Sidechain device.";
    if (c == "depth") return pump(b, P) ? "Depth " + fmt("%.0f", P.depth) + " % · target 50 to 80" : "Turn the pump on first.";
    if (c == "release") {
      if (!pump(b, P)) return "Turn the pump on first.";
      double r = P.rel / six();
      return "Release " + fmt("%.0f", P.rel) + " ms · 1/16 = " + fmt("%.0f", six()) + " ms · ratio " + fmt("%.2f", r) + (r >= .6 && r <= 1.5 ? " ✓" : "");
    }
    if (c == "compare") return std::to_string(std::min(2, tog - s0.tog)) + " of 2 switches";
    if (c == "loopBuild" || c == "loopDrop") {
      const bool d = c == "loopDrop";
      if (!span(d, sp)) return std::string("No ") + (d ? "Drop" : "Build") + " in this song: loop any 4 bars.";
      return (sp.name.empty() ? "Your loop" : sp.name) + ": bar " + fmt("%.0f", std::floor(sp.a / 4) + 1) + " to " + fmt("%.0f", std::ceil(sp.b / 4)) + (d && !playing() ? " · then press Play" : "");
    }
    if (c == "writeOn" || c == "writeOff") return autoW() ? "Automation write is on" : "Automation write is off (Read)";
    if (c == "sweep") return span(false, sp) && lane(b, sp, L) ? "Written over " + fmt("%.0f", L.cover * 100) + " % of the loop · moves " + fmt("%.0f", L.span * 100) + " % of the knob" : "Nothing written yet";
    if (c == "kickLevel") return "Master peak " + (peak() <= -89 ? std::string("-∞") : fmt("%.1f", peak())) + " dBFS · target -8 to -4";
    if (c == "bassFit") return "Master peak " + (peak() <= -89 ? std::string("-∞") : fmt("%.1f", peak())) + " dBFS · bass " + (k >= 0 && b >= 0 ? fmt("%.1f", db(b) - db(k)) : std::string("?")) + " dB against the kick";
    if (c == "pumpCheck") return pump(b, P) ? std::string("Pump ") + (P.on ? "on" : "off") + " · Depth " + fmt("%.0f", P.depth) + " %" : "No pump on the Bass yet. Do it for me adds one.";
    if (c == "playing") return playing() ? "Playing ✓" : "Stopped";
    if (c == "soloKick" || c == "unsolo") return k < 0 ? "No Kick track yet. Do it for me adds one." : soloOnly(k) ? S()->tracks[k].name + " plays alone" : noSolo() ? "Nothing soloed" : "Another track is soloed";
    return "";
  }

  // ---- LM_FIX (each one undo step)
  void setInst(int t, const std::string& k, double v) {
    S()->editTrack(t, "Lesson: set a knob", [&](Value& T) {
      Value I = T.get("inst");
      if (!I.isObj()) return false;
      T = fm::objWith(T, fm::key("inst"), fm::objWith(I, fm::key(k), Value::num(v)));
      return true;
    });
    A()->edited(true);
  }
  void setFx(int t, int slot, std::initializer_list<std::pair<const char*, double>> kv) {
    S()->editTrack(t, "Lesson: set the pump", [&](Value& T) {
      Value F = T.get("fx");
      std::vector<Value> xs;
      for (size_t i = 0; i < F.size(); ++i) {
        Value f = F.at(i);
        if ((int)i == slot) {
          Value p = f.get("p");
          for (auto& [k, v] : kv) p = fm::objWith(p, fm::key(k), Value::num(v));
          f = fm::objWith(fm::objWith(f, fm::key("p"), p), fm::key("on"), Value::boolean(true));
        }
        xs.push_back(f);
      }
      T = fm::objWith(T, fm::key("fx"), fm::makeArr(std::move(xs)));
      return true;
    });
    A()->edited(true);
  }
  void loopTo(const Span& r, bool go) {
    if (!loops(r)) {
      S()->setLoop(true, r.a, r.b);
      A()->edited(false);
      A()->engine().setLoop(true, r.a, r.b);
      A()->locate(r.a);
    }
    if (go && !playing()) A()->play(r.a);
  }
  // where a lesson puts what it adds: the loop, else four bars from the bar of the playhead
  Span here() const {
    if (S()->loopOn && S()->loopB - S()->loopA >= 1) return {S()->loopA, S()->loopB, ""};
    const double a = std::max(0.0, std::floor(at() / 4 + 1e-6) * 4);
    return {a, a + 16, ""};
  }
  static std::vector<song::Song::ENote> beats(bool bass, double len) {  // a kick on every beat, or the three 16ths after each
    std::vector<song::Song::ENote> L;
    for (int k = 0; k * .25 < len - 1e-6; ++k) {
      if (bass ? k % 4 == 0 : k % 4 != 0) continue;
      song::Song::ENote e;
      e.p = bass ? 33 : 36; e.s = k * .25; e.l = bass ? .145 : .25; e.v = bass && k % 4 == 1 ? .8 : 1;
      L.push_back(e);
    }
    return L;
  }
  bool soundsIn(int t, const Span& r) const {
    for (auto& c : S()->tracks[t].clips) if (!c.mute && c.start < r.b - 1e-6 && c.start + c.len > r.a + 1e-6 && (!c.midi || !c.notes.empty())) return true;
    return false;
  }
  bool addNotes(int t, bool bass, const Span& r) {
    const std::string id = S()->addMidiClip(t, r.a, r.b - r.a, "Lesson: add a clip");
    if (id.empty() || !S()->setClipNotes(id, beats(bass, r.b - r.a), false, "Lesson: add notes")) return false;
    A()->edited(true);
    return true;
  }
  // a Kick or a Bass of the lesson's own, with notes, at the end of the song
  int addTrack(bool bass) {
    const dev::DeviceDef* d = dev::Catalog::get().inst(bass ? "bass" : "kick");
    if (!d) return -1;
    const std::string id = "t" + fm::edits::newId();
    std::string name = bass ? "Bass" : "Kick";
    for (auto& t : S()->tracks) if (lower(t.name) == lower(name)) { name = bass ? "Lesson bass" : "Lesson kick"; break; }
    fm::ObjBuilder T;
    T.set(fm::key("id"), Value::str(id));
    T.set(fm::key("kind"), Value::str("inst"));
    T.set(fm::key("name"), Value::str(name));
    T.set(fm::key("color"), Value::str(bass ? "#7a8bff" : "#ff7a59"));
    T.set(fm::key("vol"), Value::num(bass ? .6 : .8));
    T.set(fm::key("pan"), Value::num(0));
    T.set(fm::key("mute"), Value::boolean(false));
    T.set(fm::key("solo"), Value::boolean(false));
    T.set(fm::key("fx"), fm::makeArr({}));
    T.set(fm::key("clips"), fm::makeArr({}));
    T.set(fm::key("inst"), dev::newInst(*d));
    fm::Tx tx = S()->store().begin("Lesson: add a track");
    const Value old = tx.root().get("tracks");
    std::vector<Value> xs;
    for (size_t i = 0; i < old.size(); ++i) xs.push_back(old.at(i));
    const int at = (int)xs.size();
    xs.push_back(T.build());
    tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(xs)));
    if (!tx.commit()) return -1;
    A()->edited(true);
    if (at >= (int)S()->tracks.size()) return -1;
    addNotes(at, bass, here());
    mine[bass ? "bass" : "kick"] = id;
    A()->selectTrack(at);  // its devices show: the next steps turn their dials
    return at;
  }
  int needKick() { const int k = trk("kick"); return k >= 0 ? k : addTrack(false); }
  int needBass() { const int b = trk("bass"); return b >= 0 && (!shapesSound() || teaches(b)) ? b : addTrack(true); }
  // the track can be heard where the song plays: not muted, with something in the loop
  bool needSound(int t, bool bass) {
    if (t < 0) return false;
    if (S()->tracks[t].mute) A()->toggleTrack(t, "mute");
    const Span r = here();
    if (soundsIn(t, r)) return true;
    if (S()->tracks[t].kind == "inst") return addNotes(t, bass, r);
    for (auto& c : S()->tracks[t].clips) if (!c.mute) { loopTo({c.start, c.start + std::max(4.0, c.len), ""}, false); return true; }
    return false;
  }
  bool addPump(int b) {
    const dev::DeviceDef* d = dev::Catalog::get().fx("side");
    if (!d) return false;
    const Value fx = dev::newFx(*d, "fx" + fm::edits::newId());
    S()->editTrack(b, "Lesson: add a Sidechain", [&](Value& T) {
      const Value F = T.get("fx");
      std::vector<Value> xs;
      for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
      xs.push_back(fx);
      T = fm::objWith(T, fm::key("fx"), fm::makeArr(std::move(xs)));
      return true;
    });
    A()->edited(true);
    return true;
  }
  bool needPump(int& b, Pump& P) {
    b = needBass();
    if (b < 0 || (!pump(b, P) && !(addPump(b) && pump(b, P)))) return false;
    if (!P.on) { S()->setFxOn(b, P.slot, true); A()->edited(true); P.on = true; }
    return true;
  }
  bool sweep() {
    const int b = needBass();
    Par p;
    Span r;
    if (!par(b, "cutoff", p)) return false;
    if (!span(false, r)) { r = here(); r.b = std::max(r.b, r.a + 4); loopTo(r, false); }
    if (!soundsIn(b, r) && !addNotes(b, true, r)) return false;
    const std::string id = "t:" + S()->tracks[b].id + ":" + p.k;
    std::vector<song::Pt> pts;
    if (auto it = S()->pauto.find(id); it != S()->pauto.end())
      for (auto& q : it->second) if (q.b < r.a - 1e-6 || q.b > r.b + 1e-6) pts.push_back(q);
    for (int q = 0; q <= 8; ++q) { song::Pt x; x.b = r.a + (r.b - r.a) * q / 8; x.v = .12 + .73 * q / 8; pts.push_back(x); }
    if (!S()->setPoints(b, "p:" + id, "", std::move(pts), false, "Lesson: sweep Cutoff")) return false;
    A()->autoChanged();
    if (!playing()) A()->play(r.a);
    return true;
  }
  bool fix(const std::string& c) {
    if (!S() || !A()) return false;
    Par p;
    Pump P;
    int b = -1;
    if (c == "tempo") {
      if (S()->tempo.on()) {  // a song whose tempo moves: all of it to the lesson's tempo
        auto L = S()->tempo.pts;
        for (auto& q : L) q.bpm = 145;
        S()->setTempoMap(L, false);
      }
      S()->setBpm(145);
      A()->edited(true);
      return true;
    }
    if (c == "playing") {
      bool any = false;
      for (auto& t : S()->tracks) any = any || !t.clips.empty();
      if (!any && addTrack(false) < 0) return false;  // an empty song: a kick to listen to
      if (!playing()) A()->play(A()->cursor());
      return true;
    }
    if (c == "roll") {
      if (needKick() < 0 || (b = needBass()) < 0) return false;
      const song::Clip* cl = clipById(s0.clip);
      int t = -1, ci = -1;
      if (!cl || !S()->findClip(cl->id, t, ci) || t != b) cl = clipOf(b);
      if (!cl || roll(cl).want == 0) { if (!addNotes(b, true, here())) return false; cl = clipOf(b); }
      s0.clip = cl->id;
      if (rolls(cl)) return true;
      auto N = S()->clipNotes(cl->id);
      std::map<int, int> cnt;
      for (auto& n : N) ++cnt[n.p];
      int pk = 33, best = 0;
      for (auto& [pp, nn] : cnt) if (nn > best) { best = nn; pk = pp; }
      const double b0 = std::floor(cl->off);
      std::vector<song::Song::ENote> L;
      for (auto& n : N) { const double x = (n.s - b0) * 4; const double kq = std::round(x); if (!(std::fabs(x - kq) < .12 && (long long)kq % 4 == 0)) L.push_back(n); }
      for (double q = std::ceil(cl->off * 4 - 1e-6) / 4; q < cl->off + cl->len - 1e-6; q += .25) {
        if (std::fabs(q - std::round(q)) < 1e-6) continue;
        bool there = false;
        for (auto& n : L) if (std::fabs(n.s - q) < .03) there = true;
        if (there) continue;
        song::Song::ENote e;
        e.p = pk; e.s = q; e.l = .145; e.v = std::fabs(std::fmod(q, 1.0) - .25) < 1e-6 ? .8 : 1;
        L.push_back(e);
      }
      std::sort(L.begin(), L.end(), [](auto& x, auto& y) { return x.s < y.s; });
      S()->setClipNotes(cl->id, std::move(L), false, "Lesson: rolling bass");
      A()->edited(true);
      return rolls(clipById(s0.clip));
    }
    if (c == "decay") {
      if (!par(b = needBass(), "decay", p)) return false;
      setInst(b, p.k, std::clamp(std::round(six() * .7) / p.ms, p.lo, p.hi));
      return decMs(b) < six();
    }
    if (c == "cutoff") {
      const bool fresh = !par(trk("bass"), "cutoff", p);
      if (!par(b = needBass(), "cutoff", p)) return false;
      if (fresh || s0.cut <= 0) s0.cut = p.v;
      double to = 800;
      for (double hz : {800.0, 1500.0, 450.0}) if (std::fabs(std::log2(hz / s0.cut)) > .45) { to = hz; break; }
      setInst(b, p.k, std::clamp(to, p.lo, p.hi));
      return true;
    }
    if (c == "dark") { if (!par(b = needBass(), "cutoff", p)) return false; setInst(b, p.k, std::clamp(150.0, p.lo, p.hi)); return true; }
    if (c == "pumpOn") return needPump(b, P);
    if (c == "pumpCheck") {
      if (!needPump(b, P)) return false;
      if (P.depth < 30) setFx(b, P.slot, {{P.side ? "depth" : "amt", 50}});
      return true;
    }
    if (c == "depth") { if (!needPump(b, P)) return false; setFx(b, P.slot, {{P.side ? "depth" : "amt", 70}}); return true; }
    if (c == "release") {
      if (!needPump(b, P)) return false;
      if (P.side) setFx(b, P.slot, {{"shape", std::round(std::clamp(100 * six() / P.per, 5.0, 100.0))}});
      else setFx(b, P.slot, {{"rl", std::round(six())}});
      return true;
    }
    if (c == "compare") {  // off now, on again two seconds later (pass): both are heard
      if (!needPump(b, P) || !needSound(b, true)) return false;
      if (!playing()) A()->play(here().a);
      tog = std::max(tog, s0.tog);
      pumpWas = 1;
      S()->setFxOn(b, P.slot, false);
      A()->edited(true);
      backAt = now() + 2;
      return true;
    }
    if (c == "loopBuild" || c == "loopDrop") {
      const bool drop = c == "loopDrop";
      Span r;
      if (!span(drop, r)) { r = here(); r.b = std::max(r.b, r.a + 4); }
      loopTo(r, drop);
      return loops(r);
    }
    if (c == "writeOn") { if (!autoW()) A()->setAutoRec(ui::ArrangeScreen::AutoRec::Touch); return true; }
    if (c == "sweep") return sweep();
    if (c == "writeOff") {
      if (!anyLine(trk("bass")) && !sweep()) return false;
      if (autoW()) A()->setAutoRec(ui::ArrangeScreen::AutoRec::Off);
      return true;
    }
    if (c == "soloKick") return soloKick();
    if (c == "kickLevel") {
      if (!soloKick() || !needSound(trk("kick"), false)) return false;
      if (!playing()) A()->play(here().a);
      startLevel(1);
      return true;
    }
    if (c == "unsolo") { for (size_t t = 0; t < S()->tracks.size(); ++t) if (S()->tracks[t].solo) A()->toggleTrack((int)t, "solo"); return true; }
    if (c == "bassFit") {
      const int k = needKick();
      b = needBass();
      if (!needSound(k, false) || !needSound(b, true)) return false;
      fix("unsolo");
      if (db(b) > db(k) - 2) setVol(b, S()->tracks[k].vol * std::pow(10, -3 / 20.0));
      if (!playing()) A()->play(here().a);
      startLevel(2);
      return true;
    }
    return false;
  }
  bool soloKick() {
    const int k = needKick();
    if (k < 0) return false;
    if (S()->tracks[k].mute) A()->toggleTrack(k, "mute");
    for (size_t t = 0; t < S()->tracks.size(); ++t) if (S()->tracks[t].solo != ((int)t == k)) A()->toggleTrack((int)t, "solo");
    return soloOnly(k);
  }
  void setVol(int t, double v) {
    S()->setTrackNum(t, "vol", std::clamp(v, .01, 1.0));
    A()->edited(true);
  }

  // ---- what "Do it for me" goes on with while the song plays: the pump comes back on, a level is set by the measured peak
  double backAt = -1;             // when the pump goes on again
  int level = 0, tries = 0;       // 1 the kick, 2 the whole mix
  double levelAt = 0;
  size_t steps0 = 0;              // the undo steps before it began: all of it stays one step
  std::string doing;
  void startLevel(int what) { level = what; tries = 0; levelAt = now(); pk.clear(); }
  void squash() { if (S() && S()->history().undoSteps().size() > steps0 + 1) S()->squashSince(steps0, doing); }
  void pumpBack() {
    backAt = -1;
    Pump P;
    const int b = S() ? trk("bass") : -1;
    if (b >= 0 && pump(b, P) && !P.on) { S()->setFxOn(b, P.slot, true); A()->edited(true); squash(); }
  }
  void goOn(double t) {
    if (backAt >= 0 && t >= backAt) pumpBack();
    if (!level || t - levelAt < 1.2) return;
    const int k = trk("kick"), b = trk("bass");
    auto stop = [&](const char* why) { level = 0; if (why) app.ui().notify(why, 0); };
    if (ok || !playing() || k < 0 || (level == 2 && b < 0)) { stop(nullptr); return; }
    if (pk.empty() && t - levelAt < 4) return;  // nothing measured yet
    const double m = peak();
    if (m <= -89) { stop("Nothing to measure: the kick makes no sound here"); return; }
    double d = 0;
    if (level == 1) d = m >= -8 && m <= -4 ? 0 : -6 - m;
    else d = m >= -1 ? std::min(-3.0, -4 - m) : m <= -16 ? -8 - m : 0;
    if (d == 0) return;
    const double up = std::pow(10, d / 20);
    double top = S()->tracks[k].vol;  // the loudest fader that goes along: the kick's, or every track's so the mix keeps its balance
    if (level == 2) for (auto& T : S()->tracks) if (T.kind == "inst" || T.kind == "audio") top = std::max(top, T.vol);
    if (++tries > 8 || (d > 0 && top > .999)) { stop(level == 1 ? "The kick is as loud as its fader goes. Turn up its instrument" : "The faders are at their end. Turn up the instruments"); return; }
    const double by = std::min(up, 1 / std::max(1e-6, top));
    if (level == 1) setVol(k, S()->tracks[k].vol * by);
    else for (size_t t = 0; t < S()->tracks.size(); ++t) if (S()->tracks[t].kind == "inst" || S()->tracks[t].kind == "audio") setVol((int)t, S()->tracks[t].vol * by);
    squash();
    pk.clear();
    levelAt = t;
  }

  // ---- running
  Snap snap() const {
    Snap s;
    s.tog = tog;
    const int b = trk("bass");
    Par p;
    if (par(b, "cutoff", p)) s.cut = p.v;
    if (auto* c = clipOf(b)) s.clip = c->id;
    return s;
  }
  void stepIn();
  void pass();
  void finish();
  void show();
  void saveProgress(const std::string& id, int n);
};

namespace {

Runner* gRun = nullptr;

// the floating card at the bottom right: lesson, step, its text, the live line and the buttons
class Card : public ui::Box {
 public:
  explicit Card(Runner* r) : ui::Box(ui::Box::Panel2, 10, true), R(r) {
    width(380).padding(14).gap(6);
    onTop = true;  // it guides through the app: never behind the Mixer
    outset = 14;
    head = add<ui::Label>("", 1, ui::Label::Mut, 600);
    title = add<ui::Label>("", 3, ui::Label::Ink, 600);
    body = add<ui::Label>("", 2, ui::Label::Lab);
    liveL = add<ui::Label>("", 2, ui::Label::Accent);
    auto* row = add<ui::View>();
    row->row().gap(6).margin(4);
    backB = row->add<ui::Button>("Back", [this] { act(1); });
    skipB = row->add<ui::Button>("Skip step", [this] { act(2); });
    fixB = row->add<ui::Button>("Do it for me", [this] { act(3); });
    row->add<ui::Button>("Close", [this] { act(4); });
  }
  Runner* R;
  ui::Label *head, *title, *body, *liveL;
  ui::Button *backB, *skipB, *fixB;
  int pending = 0;  // 1 back, 2 skip/next, 3 do it, 4 close: run on the next wake, never inside the button's own click
  void act(int a) { pending = a; wakeAt(window()->now()); }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { act(4); return true; }
    return false;
  }
  void wake(double now) override {
    const int a = pending;
    pending = 0;
    if (a == 4) { lessons::end(); return; }  // deletes this
    if (a == 1) lessons::back();
    else if (a == 2) lessons::next();
    else if (a == 3) lessons::doIt();
    else R->pass();
    if (!gRun || !gRun->les || gRun->card != this) return;  // the lesson ended (this is gone)
    wakeAt(now + 0.15);
  }
  void started() { wakeAt(window()->now()); }
};

}  // namespace

// Runner members that need the card
void Runner::show() {
  if (!card || !les) return;
  const StepDef& st = les->steps[(size_t)i];
  card->head->setText(std::string(les->title) + " · step " + std::to_string(i + 1) + " of " + std::to_string(les->steps.size()));
  card->title->setText(std::string(ok ? "✓ " : "") + st.title);
  card->body->setText(st.body);
  card->liveL->setText(live(st.check));
  card->fixB->setHidden(!st.fix || ok);
  card->backB->setHidden(i == 0);
  card->skipB->setText(i + 1 == (int)les->steps.size() ? "Finish" : ok ? "Next" : "Skip step");
}
void Runner::stepIn() {
  if (backAt >= 0) pumpBack();
  level = 0;
  s0 = snap();
  ok = false;
  okAt = -1;
  const StepDef& st = les->steps[(size_t)i];
  if (!st.mustAct && check(st.check)) { ok = true; okAt = now(); }
  saveProgress(les->id, i);
  show();
}
void Runner::pass() {
  if (!les) return;
  // pump switches for the compare step
  Pump P;
  const int b = trk("bass");
  const int on = pump(b, P) ? (P.on ? 1 : 0) : -1;
  if (pumpWas >= 0 && on >= 0 && on != pumpWas) ++tog;
  pumpWas = on;
  const double t = now();
  if (auto* c = clipById(s0.clip); !c && les->steps[(size_t)i].check == std::string("roll"))  // a clip drawn during the step counts
    if (auto* n = clipOf(b)) s0.clip = n->id;
  goOn(t);
  while (!pk.empty() && pk.front().first < t - 3) pk.pop_front();
  const StepDef& st = les->steps[(size_t)i];
  if (!ok && check(st.check)) { ok = true; okAt = t; }
  if (ok && okAt >= 0 && t - okAt >= 1.3) { okAt = -1; next(); return; }
  show();
}
void Runner::saveProgress(const std::string& id, int n) {
  frame::Prefs& P = app.frame().prefs;
  frame::Json j = frame::Json::parse(P.text("lessons.progress"));
  if (j.type != frame::Json::Obj) j = frame::Json::object();
  const frame::Json* cur = j.find(id);
  if (cur && cur->str() == "done") return;
  if (n < 0) j.set(id, frame::Json("done"));
  else if (!cur || cur->num(-1) < n) j.set(id, frame::Json(n));
  else return;
  P.set("lessons.progress", frame::Json(j.dump()));
}
void Runner::finish() {
  const LessonDef* l = les;
  saveProgress(l->id, -1);
  lessons::end();
  app.ui().notify(std::string(l->title) + ": done ✓ (" + std::to_string(doneCount()) + " of " + std::to_string(all().size()) + " lessons done)", 1);
}

Runner* runner() { return gRun; }

bool start(const std::string& id, int at) {
  Runner* R = gRun;
  if (!R) return false;
  const LessonDef* les = nullptr;
  for (auto& l : all()) if (id == l.id || "lm." + id == l.id) les = &l;
  if (!les) return false;
  if (!R->S()) { R->app.ui().notify("Open a song first", 0); return false; }
  if (R->les) end();
  R->les = les;
  R->i = std::clamp(at, 0, (int)les->steps.size() - 1);
  R->pk.clear();
  R->pumpWas = -1;
  R->backAt = -1;
  R->level = 0;
  R->mine.clear();
  ui::Window& W = R->app.ui();
  auto c = std::make_unique<Card>(R);
  R->card = c.get();
  const SkSize sz = W.size();
  W.openLayer(std::move(c), {std::max(10.f, sz.width() - 400), std::max(60.f, sz.height() - 320)}, false, false);
  R->stepIn();
  R->card->started();
  return true;
}
void end() {
  Runner* R = gRun;
  if (!R || !R->les) return;
  if (R->backAt >= 0) R->pumpBack();
  R->level = 0;
  R->les = nullptr;
  if (R->card) { Card* c = R->card; R->card = nullptr; R->app.ui().closeLayer(c); }
}
bool running() { return gRun && gRun->les; }
std::string current() { return running() ? gRun->les->id : ""; }
int stepIndex() { return running() ? gRun->i : -1; }
bool stepOk() { return running() && gRun->ok; }
std::string liveLine() { return running() ? gRun->live(gRun->les->steps[(size_t)gRun->i].check) : ""; }
bool doIt() {
  if (!running()) return false;
  const StepDef& st = gRun->les->steps[(size_t)gRun->i];
  if (!st.fix) return false;
  if (gRun->S()) gRun->steps0 = gRun->S()->history().undoSteps().size();
  gRun->doing = std::string("Lesson: ") + st.title;
  const bool r = gRun->fix(st.check);
  gRun->squash();
  if (!r) gRun->app.ui().notify("This did not work here. Skip step goes on.", 0);
  tick();
  return r;
}
void next() {
  if (!running()) return;
  Runner* R = gRun;
  if (R->i + 1 >= (int)R->les->steps.size()) { R->finish(); return; }
  ++R->i;
  R->stepIn();
}
void back() { if (running() && gRun->i > 0) { --gRun->i; gRun->stepIn(); } }
void tick() { if (running()) gRun->pass(); }
void notePeak(double dbfs) { if (gRun && gRun->les) gRun->pk.push_back({gRun->now(), dbfs}); }

int progress(const std::string& id) {
  if (!gRun) return 0;
  const LessonDef* les = nullptr;
  for (auto& l : all()) if (id == l.id) les = &l;
  if (!les) return 0;
  const frame::Json all = frame::Json::parse(gRun->app.frame().prefs.text("lessons.progress"));
  const frame::Json* j = all.find(id);
  if (!j) return 0;
  if (j->str() == "done") return (int)les->steps.size();
  return std::min((int)les->steps.size(), (int)j->num(0));
}
int doneCount() { int n = 0; for (auto& l : all()) if (progress(l.id) == (int)l.steps.size()) ++n; return n; }

namespace {
// the list (help.lessons): each lesson with its length, skill and progress; Start opens its card
class ListBox : public ui::Box {
 public:
  ListBox() : ui::Box(ui::Box::Panel2, 10, true) {
    width(420).padding(14).gap(8);
    outset = 14;
    ui::addFloatPill(this, "Lessons");
    add<ui::Label>("Short lessons on the open song. Each step checks what you do while it plays.", 2, ui::Label::Mut);
    for (auto& l : all()) {
      auto* r = add<ui::View>();
      r->row().gap(8).alignItems(1);
      const int p = progress(l.id), n = (int)l.steps.size();
      std::string meta = std::string(l.title) + " · " + std::to_string(l.minutes) + " min · " + l.skill + (p >= n ? " · done ✓" : p > 0 ? " · step " + std::to_string(p + 1) + " of " + std::to_string(n) : "");
      r->add<ui::Label>(meta, 2, ui::Label::Lab)->grow();
      std::string id = l.id;
      r->add<ui::Button>(p >= n ? "Again" : p > 0 ? "Go on" : "Start", [this, id, p, n] { pick = id; at = p >= n ? 0 : p; wakeAt(window()->now()); });
    }
  }
  std::string pick;
  int at = 0;
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
  void wake(double) override {
    if (pick.empty()) return;
    std::string id = pick;
    int a = at;
    ui::Window* w = window();
    w->closeLayer(this);  // deletes this: only locals from here on
    lessons::start(id, a);
  }
};
}  // namespace

Runner* install(AppCore& app) {
  if (gRun) return gRun;
  gRun = new Runner(app);  // lives with the app (one per process; tests make one app)
  frame::AppFrame& F = app.frame();
  F.prefs.define("lessons.progress", frame::Json("{}"));
  frame::Registry& R = F.cmds;
  auto C = [&](const std::string& id, const std::string& title, const std::string& kw, std::function<void()> run) {
    if (R.find(id)) return;
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = "Help";
    d.keywords = kw;
    d.run = std::move(run);
    R.add(std::move(d));
  };
  AppCore* ap = &app;
  C("help.lessons", "Lessons…", "learn lesson tutorial course", [ap] {
    ui::Window& W = ap->ui();
    const SkSize sz = W.size();
    W.openLayer(std::make_unique<ListBox>(), {std::max(10.f, sz.width() / 2 - 210), 80}, false, true);
  });
  for (auto& l : all()) {
    std::string id = l.id;
    C(id, std::string("Lesson: ") + l.title, std::string("learn lesson ") + l.skill, [id] { start(id); });
  }
  if (ui::ArrangeScreen* A = app.arrangement()) {
    auto old = A->onMeters;
    A->onMeters = [old](double beat, bool pl, const std::vector<std::pair<std::string, song::Meter>>* m) {
      if (old) old(beat, pl, m);
      if (!m) return;
      for (auto& [id, v] : *m)
        if (id == "@master") notePeak(20 * std::log10(std::max(1e-6, (double)std::max(v.l, v.r))));
    };
  }
  return gRun;
}

}  // namespace fn::lessons
