// Fortuan Native: how the tutorials work inside (lessons.h says what they are). The Runner looks at the open song: is this step
// right, what does its live line say, how is it done. A step's Work says where it happens (Place), so the box can stand beside
// that thing, the ring and the green ghost of the result lie on it, and the hand can do it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "cmds/more_commands.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "files/files.h"
#include "frame/frame.h"
#include "lessons/lessons.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fn::lessons {

using fm::Value;
using Notes = std::vector<song::Song::ENote>;

inline std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
inline bool has(const std::string& s, std::initializer_list<const char*> ws) { std::string l = lower(s); for (auto* w : ws) if (l.find(w) != std::string::npos) return true; return false; }
inline std::string fmt(const char* f, double a) { char b[96]; std::snprintf(b, sizeof b, f, a); return b; }
inline std::string sv(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }

inline double syncBeats(const std::string& s) {
  static const std::map<std::string, double> M = {{"1/2", 2}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/4 triplet", 2.0 / 3}, {"1/8", .5}, {"1/8 dotted", .75}, {"1/8 triplet", 1.0 / 3}, {"1/16", .25}};
  auto it = M.find(s);
  return it == M.end() ? 1 : it->second;
}

// where a step happens on the screen, now
struct Place {
  SkRect r = SkRect::MakeEmpty();   // window points; empty = nowhere on the screen
  std::string first;                // what has to be done before it ("Open Devices"); "" = this is the thing itself
  std::function<void()> go;         // what the hand's click does then
  // Draw: a double-click on each green place. Right: the right button. Sweep: the right button held, over all of it. Keys: `keys`
  enum Act { Click, Twice, Drag, Draw, Right, Sweep, Keys } act = Click;
  std::vector<std::string> keys;    // Keys: the commands whose keys are pressed, one after the other
  std::string type;                 // what is typed into it, then Enter
  std::string way;                  // how to press it, said beside the ring ("Double-click"); empty: as `act` says
  SkPoint hold{-1, -1};             // where to take hold of it, in window points; (-1, -1) = its middle
  bool inNotes = false;             // it stands in the note editor (else the editor is closed first when it lies over it)
  SkRect around = SkRect::MakeEmpty();  // the menu it stands in: the box keeps off it and the marks go in front of it
  SkPoint by{0, 0};                 // Drag: the way of the hand
  std::vector<SkRect> ghost;        // the result in green: the notes to place, the bars to loop
  float zoneA = -1, zoneB = -1;     // the green part of a knob's travel, 0..1
  SkRect dial = SkRect::MakeEmpty();  // a dial's round face, when it is one
  std::string goal;                 // a word or number beside it: "145"
  bool operator==(const Place& o) const {
    return r == o.r && first == o.first && act == o.act && keys == o.keys && type == o.type && way == o.way && around == o.around && ghost == o.ghost && zoneA == o.zoneA && zoneB == o.zoneB && goal == o.goal;
  }
};

class Runner;
class Guide;
using Slide = std::function<void(double k)>;  // 0..1 while the hand moves; 1 is always sent, also when it is stopped
// how a step works. What a lesson of the first four checks, says and does stands in Runner; the others say it here
struct Work {
  std::function<bool(Runner&)> check;
  std::function<std::string(Runner&)> live;
  std::function<bool(Runner&)> fix;
  std::function<void(Runner&)> prepare;   // adds what is missing (a track, a clip): it stays after "Show me"
  std::function<Place(Runner&)> place;
  std::function<Slide(Runner&)> slide;    // how it moves while the hand does it (null = at once, by fix)
  double secs = 0.9;                      // how long the hand takes for that
  bool points = false;                    // "Show me" only points: it writes a file or listens to the microphone
  std::function<void(Runner&)> enter, leave;
};
const Work* workOf(const std::string& check);
void addFirstWorks(std::map<std::string, Work>& W);  // first_steps.cpp: where the first four lessons happen
void addMoreWorks(std::map<std::string, Work>& W);   // more_steps.cpp: Your first beat, Chords that fit ...
void addMoreLessons(std::vector<LessonDef>& L);


class Runner {
 public:
  explicit Runner(AppCore& a) : app(a) {}
  AppCore& app;
  const LessonDef* les = nullptr;
  int i = 0;
  bool ok = false;
  struct Snap { double cut = 0; int tog = 0; std::string clip; } s0;
  int tog = 0;
  int pumpWas = -1;  // -1 unknown, 0 off, 1 on
  std::deque<std::pair<double, double>> pk;  // (time, master peak dBFS)
  Guide* guide = nullptr;   // the marks on the screen and the box beside the thing (guide.cpp)
  bool ended = false;       // over: the box asks what to do with the added tracks
  bool finished = false, answered = false, kept = false;  // to its end; the question has its answer, and which
  std::set<int> did;        // the steps that were right once
  std::set<ui::View*> stood, opened;  // the windows that were open when it began; those that came since (only compared, never used)
  std::set<ui::View*> windows() const {
    std::set<ui::View*> L;
    for (ui::View* l : app.ui().layers()) if (l->winId != "tutorial" && !app.ui().isNotice(l)) L.insert(l);
    return L;
  }
  const Work* inWork = nullptr;  // the step that was entered
  std::set<std::string> atStart;  // the tracks the song had when the tutorial began
  std::vector<std::string> added() const {
    std::vector<std::string> v;
    if (S()) for (auto& t : S()->tracks) if (!atStart.count(t.id)) v.push_back(t.id);
    return v;
  }
  std::set<std::string> clips0;   // and its clips
  std::map<std::string, std::string> note;  // what steps of the newer lessons remember
  std::map<std::string, double> num;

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
  const song::Clip* stepClip() const {
    auto* c = clipById(s0.clip);
    if (!c) c = clipOf(trk("bass"));
    int t, k;
    if (ui::PianoRoll* P = A()->pianoRoll(); !c && P->isOpen() && S()->findClip(P->clipId, t, k) && t == trk("bass")) c = &S()->tracks[(size_t)t].clips[(size_t)k];  // open and empty just now
    return c;
  }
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
  // the 16ths between the beats in the clip's first bar, on the pitch most of its notes have
  static bool onKick(double s) { return std::fabs(s - std::round(s)) < .06; }
  Notes offbeats(const song::Clip* c) const {
    Notes L;
    if (!c) return L;
    std::map<int, int> cnt;
    for (auto& n : S()->clipNotes(c->id)) ++cnt[n.p];
    int p = 33, best = 0;
    for (auto& [pp, nn] : cnt) if (nn > best) { best = nn; p = pp; }
    const double b0 = std::floor(c->off);
    for (int k = 0; k < 16; ++k) {
      const double q = b0 + k * .25;
      if (k % 4 == 0 || q < c->off - 1e-6 || q >= c->off + c->len - 1e-6) continue;
      song::Song::ENote e;
      e.p = p; e.s = q; e.l = .145; e.v = k % 4 == 1 ? .8 : 1;
      L.push_back(e);
    }
    return L;
  }
  double cutTo() const {  // a Cutoff well away from where the step began
    for (double hz : {800.0, 1500.0, 450.0}) if (s0.cut <= 0 || std::fabs(std::log2(hz / s0.cut)) > .45) return hz;
    return 800;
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
  bool heardAWhile() const { return !pk.empty() && pk.back().first - pk.front().first > .9; }  // between two kicks the level is low, too
  double peak() const { double m = -90; for (auto& x : pk) m = std::max(m, x.second); return m; }

  // ---- LM_CHECK
  bool check(const std::string& c) {
    if (!S() || !A()) return false;
    if (const Work* w = workOf(c); w && w->check) return w->check(*this);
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
    if (c == "kickLevel") { double m = peak(); return soloOnly(k) && playing() && heardAWhile() && m >= -8 && m <= -4; }
    if (c == "unsolo") return noSolo();
    if (c == "bassFit") return playing() && k >= 0 && b >= 0 && db(b) <= db(k) - 2;
    if (c == "pumpCheck") return pump(b, P) && P.on && P.depth >= 30;
    return false;
  }

  // ---- LM_LIVE
  std::string live(const std::string& c) {
    if (!S() || !A()) return "Open a song first.";
    if (const Work* w = workOf(c); w && w->live) return w->live(*this);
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
    S()->editTrack(t, "Tutorial: set a knob", [&](Value& T) {
      Value I = T.get("inst");
      if (!I.isObj()) return false;
      T = fm::objWith(T, fm::key("inst"), fm::objWith(I, fm::key(k), Value::num(v)));
      return true;
    });
    A()->edited(true);
  }
  void setFx(int t, int slot, std::initializer_list<std::pair<const char*, double>> kv) {
    S()->editTrack(t, "Tutorial: set the pump", [&](Value& T) {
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
    const std::string id = S()->addMidiClip(t, r.a, r.b - r.a, "Tutorial: add a clip");
    if (id.empty() || !S()->setClipNotes(id, beats(bass, r.b - r.a), false, "Tutorial: add notes")) return false;
    A()->edited(true);
    return true;
  }
  // a track of the lesson's own at the end of the song; who = what the steps call it. inst "" = an audio track
  int newTrack(const std::string& who, const char* inst, std::string name, const char* color, double vol, const Notes& notes, double len = 0) {
    const dev::DeviceDef* d = *inst ? dev::Catalog::get().inst(inst) : nullptr;
    if (*inst && !d) return -1;
    const std::string id = "t" + fm::edits::newId();
    for (auto& t : S()->tracks) if (lower(t.name) == lower(name)) { name = "Tutorial " + lower(name); break; }
    fm::ObjBuilder T;
    T.set(fm::key("id"), Value::str(id));
    T.set(fm::key("kind"), Value::str(d ? "inst" : "audio"));
    T.set(fm::key("name"), Value::str(name));
    T.set(fm::key("color"), Value::str(color));
    T.set(fm::key("vol"), Value::num(vol));
    T.set(fm::key("pan"), Value::num(0));
    T.set(fm::key("mute"), Value::boolean(false));
    T.set(fm::key("solo"), Value::boolean(false));
    T.set(fm::key("fx"), fm::makeArr({}));
    T.set(fm::key("clips"), fm::makeArr({}));
    if (d) T.set(fm::key("inst"), dev::newInst(*d));
    fm::Tx tx = S()->store().begin("Tutorial: add a track");
    const Value old = tx.root().get("tracks");
    std::vector<Value> xs;
    size_t at = 0;
    for (size_t i = 0; i < old.size(); ++i) { xs.push_back(old.at(i)); if (old.at(i).get("kind").str() != "return") at = i + 1; }
    xs.insert(xs.begin() + (long)at, T.build());  // before the returns
    tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(xs)));
    if (!tx.commit()) return -1;
    A()->edited(true);
    if (at >= S()->tracks.size() || S()->tracks[at].id != id) return -1;
    if (len > 0) {
      const Span r = here();
      const std::string clip = S()->addMidiClip((int)at, r.a, std::max(len, r.b - r.a), "Tutorial: add a clip");
      Notes all;
      for (double b = 0; b < std::max(len, r.b - r.a) - 1e-6 && !notes.empty(); b += len)
        for (auto n : notes) { n.s += b; if (n.s < std::max(len, r.b - r.a) - 1e-6) all.push_back(n); }
      if (!all.empty()) S()->setClipNotes(clip, all, false, "Tutorial: add notes");
      A()->edited(true);
    }
    mine[who] = id;
    A()->selectTrack((int)at);  // its devices show: the next steps turn their dials
    A()->showRow((int)at);
    return (int)at;
  }
  int addTrack(bool bass) {
    const bool empty = bass && les && i < (int)les->steps.size() && std::string(les->steps[(size_t)i].check) == "roll";  // there the notes are the step
    return newTrack(bass ? "bass" : "kick", bass ? "bass" : "kick", bass ? "Bass" : "Kick", bass ? "#7a8bff" : "#ff7a59", bass ? .6 : .8, empty ? Notes{} : beats(bass, 4), 4);
  }
  int trackOf(const std::string& id) const { return S() ? S()->trackIndex(id) : -1; }
  int own(const std::string& who) const { auto m = mine.find(who); return m == mine.end() ? -1 : trackOf(m->second); }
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
    S()->editTrack(b, "Tutorial: add a Sidechain", [&](Value& T) {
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
    if (!S()->setPoints(b, "p:" + id, "", std::move(pts), false, "Tutorial: sweep Cutoff")) return false;
    A()->autoChanged();
    if (!playing()) A()->play(r.a);
    return true;
  }
  bool fix(const std::string& c) {
    if (!S() || !A()) return false;
    if (const Work* w = workOf(c); w && w->fix) return w->fix(*this);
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
      S()->setClipNotes(cl->id, std::move(L), false, "Tutorial: rolling bass");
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
      setInst(b, p.k, std::clamp(cutTo(), p.lo, p.hi));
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
    if (auto r = num.find("stopRecord"); r != num.end() && t >= r->second) {  // the take "Do it for me" records
      if (app.fileServices().recording()) { r->second = t + 1; app.fileServices().toggleRecord(); }  // again when it was just starting
      else num.erase("stopRecord");
    }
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
  void leaveStep();
  void pass();
  void finish();
  void show();
  void saveProgress(const std::string& id, int n);
  const StepDef& step() const { return les->steps[(size_t)i]; }
  const Work* work() const { return les ? workOf(step().check) : nullptr; }
  Place place();  // where the step happens now

  // ---- the hand: "Show me" (it does the step and puts it back) and "Do it for me" (hand.cpp)
  struct Look {  // what no undo step holds
    bool play = false, mixer = false, devices = false, browser = false, chords = false, count = false, stems = false, diff = false, exporting = false;
    int write = 0;
    std::string clip, preset;
    std::vector<std::string> armed;
  };
  Look look() const;
  void lookBack(const Look& was);
  struct Hand {
    enum Ph { Aim, Go, Click, Act, Rest } ph = Aim;
    bool on = false, show = false, down = false, acted = false, did = false;
    double t0 = 0, secs = 0, downAt = -9;
    int hops = 0;
    SkPoint at{0, 0}, from{0, 0}, to{0, 0};
    Place pl;
    Slide slide;
    Look was;
    Snap s0;
    int tog = 0;
    size_t base = 0, after = 0;  // the song's undo steps before and after it did the step
  } hand;
  bool turn = false;           // "Show me" has shown it: now the user
  bool startHand(bool show);
  bool handStep(double t);     // a frame; false = it rests
  void stopHand();             // at once: what "Do it for me" began is finished, what "Show me" did is put back
  void begin();
  void handAct();              // the step itself, all of it one undo step
  void handBack();
  bool shows() const { return hand.on && hand.show; }
};

// ---- where things are, for Work::place (places.cpp). All of them answer with an empty rectangle for what is not on the screen
SkRect viewRect(Runner& R, const ui::View* v);                                  // a view, when it can be seen
Place barPlace(Runner& R, const char* id);                                      // a control of the bars: "transport.play"
Place headPlace(Runner& R, int track, int button);                              // a small button of a track (ArrHeaders::buttonRect); -1 its name
// + Instrument or + Audio under the tracks; with the Browser asking for an instrument: `inst` in its list
Place addTrackPlace(Runner& R, bool audio, const std::string& say, std::function<void()> go, const char* inst = "keys");
Place addFxPlace(Runner& R, int track, const char* type);                       // + Add effect, then this effect in its small list
Place menuPlace(Runner& R, Place base, const std::vector<std::string>& rows);   // a right-click on it, then these rows of its menu
Place keysPlace(Runner& R, const SkRect& r, std::vector<std::string> cmds);     // the keys of these commands, r = what they work on
Place helpPlace(Runner& R, const char* cmd, const char* typed);                  // a command found with the ? menu: the button, its search, the line
ui::View* findView(ui::View* top, const std::function<bool(ui::View*)>& is);
void intoView(Runner& R, ui::View* v);                                          // scrolls the list it stands in, once for each step
bool knobSpot(Runner& R, const std::string& pid, SkRect& r, bool inMixer = false);
// a knob to go to n = to (0..1), its green part a..b: first Devices, then its track
Place knobPlace(Runner& R, const std::string& pid, double a, double b, double to, const std::string& goal = "", bool inMixer = false);
Place devicePlace(Runner& R, int track, const std::string& fxId, bool power);   // an effect of the dock; "" = + Add effect
Place clipPlace(Runner& R, int track, const std::string& clip);
Place notesPlace(Runner& R, int track, const std::string& clip, const Notes& want, const Notes* there = nullptr);  // the clip opened, then the empty places in it
Place emptyPlace(Runner& R, int track, double len);                             // where a double-click makes a clip
Place needNotes(Runner& R, int track, const std::string& say);                  // no notes there yet: an empty place, or the empty clip
Place lanePlace(Runner& R, double a, double b, int row);                        // beats of the sections' row (0), the chord track (1), the ruler (2)
bool needDevices(Runner& R, int track, Place& p);                               // true = p says what comes first
Slide turnSlide(Runner& R, const std::string& pid, double real);                // a knob goes there, heard all the way
Slide drawSlide(Runner& R, const std::string& clip, const Notes& add);          // notes come one after the other
Notes missing(Runner& R, const std::string& clip, const Notes& want);
std::string instPid(Runner& R, int track, const std::string& key);
std::string fxPid(Runner& R, int track, int slot, const std::string& key);
double knobReal(Runner& R, const std::string& pid);                             // what it stands at, nan = there is none
ui::View* exportWindow(Runner& R, ui::View** go = nullptr);                      // the open Export window, and its Export… button
Runner* theRunner();

}  // namespace fn::lessons
