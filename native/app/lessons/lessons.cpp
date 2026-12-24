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
      {"cutoff", "Shape the tone with Cutoff", "Move Cutoff on the Bass synth while it plays. Lower is rounder, higher brings out the bite. Between 300 Hz and 2 kHz suits a rolling bass.", false, true}}},
    {"lm.sidechain", "Sidechain kick and bass", 2, "Groove", {
      {"playing", "Press Play", "Listen to the kick and the bass sharing the low end."},
      {"pumpOn", "Turn the pump on", "On the Bass track, switch on its Sidechain device (or add one). The pump lowers the bass each time the kick hits."},
      {"depth", "Duck the bass under the kick", "Set Depth between 50 and 80 %. The dip in its picture is the room the kick gets."},
      {"release", "Let it come back in time", "The release (Shape on the Sidechain device) sets how fast the bass returns. Near one 16th, the bass breathes with the groove."},
      {"compare", "Compare: off, then on", "Switch the pump off and on again. Hearing it without the pump is the quickest way to judge it.", false, true}}},
    {"lm.filterBuild", "A build with a filter sweep", 3, "Arrangement", {
      {"loopBuild", "Loop the Build", "Click the Build section above the tracks (or right-click it and loop it). The loop plays it again and again while you work."},
      {"dark", "Start dark", "Turn the Bass Cutoff all the way down, under 200 Hz. The sweep starts from here."},
      {"writeOn", "Turn on automation write", "Click Read on the transport bar until it says Touch or Latch. While it is on, every knob you move during play is written as a line."},
      {"playing", "Press Play", "Recording starts when you move the knob, not when you press Play."},
      {"sweep", "Sweep Cutoff up across the Build", "Turn Cutoff slowly from low to high while the Build plays. Fortuan writes the movement as a line on the Bass track.", false},
      {"writeOff", "Turn write off and listen", "Set the automation button back to Read. Now the line plays the knob for you: watch Cutoff move on its own."}}},
    {"lm.mixDrop", "Mixing a drop", 4, "Mixing", {
      {"loopDrop", "Loop the Drop and play it", "Click the Drop section above the tracks, then press Play."},
      {"soloKick", "Solo the kick", "Mix from the kick up: on its own it sets the level everything else fits under."},
      {"kickLevel", "Kick peaks near -6 dBFS", "Drag the Kick level until the master peak sits between -8 and -4 dBFS. That leaves room for the bass and the master.", false},
      {"unsolo", "Unsolo the kick", "Bring the whole drop back."},
      {"bassFit", "Fit the bass under the kick", "Set the Bass level so the master peak stays under -1 dBFS and the bass sits at least 2 dB under the kick. These are starting points that leave room, not rules.", false},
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
  song::Song* S() const { auto* a = A(); return a && a->song() && !a->song()->empty() ? a->song() : nullptr; }
  double now() const { return app.ui().now(); }

  // ---- what the lessons look at (LM_G)
  int trk(const std::string& k) const {
    song::Song* s = S();
    if (!s) return -1;
    std::vector<int> L;
    for (size_t t = 0; t < s->tracks.size(); ++t) if (s->tracks[t].kind == "inst") L.push_back((int)t);
    for (int t : L) if (lower(s->tracks[t].name) == k) return t;
    for (int t : L) {
      const std::string n = lower(s->tracks[t].name);
      if (n.find(k) != std::string::npos && !(k == "bass" && n.find("kick") != std::string::npos)) return t;
    }
    for (int t : L) if (lower(sv(s->trackValue(t).get("inst").get("preset"))).find(k) != std::string::npos) return t;
    return -1;
  }
  double six() const { song::Song* s = S(); return 60000.0 / (s ? s->bpm : 120) / 4; }
  const song::Section* sec(std::initializer_list<const char*> ws) const {
    song::Song* s = S();
    if (!s) return nullptr;
    for (auto& x : s->sections) if (has(x.name, ws)) return &x;
    return nullptr;
  }
  const song::Section* build() const { return sec({"build", "rise"}); }
  const song::Section* drop() const { auto* d = sec({"drop"}); return d ? d : sec({"peak", "climax", "full"}); }
  bool loops(const song::Section* sc) const {
    song::Song* s = S();
    return sc && s && s->loopOn && std::fabs(s->loopA - sc->start) < .51 && std::fabs(s->loopB - sc->start - sc->len) < .51;
  }
  bool playing() const { return A() && A()->playing(); }
  double at() const { return playing() ? A()->beatNow() : A()->cursor(); }
  const song::Clip* clipOf(int t) const {
    song::Song* s = S();
    if (!s || t < 0) return nullptr;
    std::vector<const song::Clip*> M;
    for (auto& c : s->tracks[t].clips) if (c.midi && !c.notes.empty()) M.push_back(&c);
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
  struct Roll { int off = 0, on = 0; };
  Roll roll(const song::Clip* c) const {
    Roll r;
    if (!c) return r;
    const double b0 = std::floor(c->off);
    std::set<int> seen;
    for (auto& n : S()->clipNotes(c->id)) {
      const double x = (n.s - b0) * 4;
      const int k = (int)std::lround(x);
      if (k < 0 || k > 15 || std::fabs(x - k) > .12 || seen.count(k)) continue;
      seen.insert(k);
      if (k % 4) ++r.off; else ++r.on;
    }
    return r;
  }
  struct Par { std::string k; double v = 0; };
  bool par(int t, const char* what, Par& p) const {
    if (t < 0) return false;
    static const std::map<std::string, std::vector<const char*>> PK = {{"decay", {"d", "decay", "dec"}}, {"cutoff", {"cut", "cutoff", "fc"}}};
    Value I = S()->trackValue(t).get("inst");
    for (auto* k : PK.at(what)) { Value v = I.get(k); if (v.isNum()) { p.k = k; p.v = v.num(); return true; } }
    return false;
  }
  double decMs(int t) const { Par p; if (!par(t, "decay", p)) return std::nan(""); return p.v < 20 ? p.v * 1000 : p.v; }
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
  bool lane(int t, const song::Section* sc, Lane& best) const {
    if (t < 0 || !sc) return false;
    bool any = false;
    const std::string tid = S()->tracks[t].id;
    for (auto& [id, P] : S()->pauto) {
      if (id.find(tid) == std::string::npos || has(id, {":vol", ":pan"})) continue;
      double lo = 1, hi = 0, b0 = 1e9, b1 = -1e9;
      int n = 0;
      for (auto& q : P) {
        if (q.b < sc->start - 1e-6 || q.b > sc->start + sc->len + 1e-6) continue;
        ++n; lo = std::min(lo, q.v); hi = std::max(hi, q.v); b0 = std::min(b0, q.b); b1 = std::max(b1, q.b);
      }
      if (n < 2) continue;
      Lane L{(b1 - b0) / sc->len, hi - lo};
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
    if (c == "tempo") return S()->bpm >= 143 && S()->bpm <= 147;
    if (c == "playing") return playing();
    if (c == "roll") { auto r = roll(clipById(s0.clip)); return r.off == 12 && r.on == 0; }
    if (c == "decay") { double d = decMs(b); return !std::isnan(d) && d < six(); }
    if (c == "cutoff") return par(b, "cutoff", p) && s0.cut > 0 && std::fabs(std::log2(p.v / s0.cut)) > .4 && p.v >= 300 && p.v <= 2000;
    if (c == "pumpOn") return pump(b, P) && P.on;
    if (c == "depth") return pump(b, P) && P.on && P.depth >= 50 && P.depth <= 85;
    if (c == "release") { if (!pump(b, P) || !P.on) return false; double r = P.rel / six(); return r >= .6 && r <= 1.5; }
    if (c == "compare") return tog - s0.tog >= 2 && pump(b, P) && P.on;
    if (c == "loopBuild") return loops(build());
    if (c == "dark") return par(b, "cutoff", p) && p.v < 200;
    if (c == "writeOn") return autoW();
    if (c == "sweep") return lane(b, build(), L) && L.cover >= .4 && L.span >= .35;
    if (c == "writeOff") return !autoW() && anyLine(b);
    if (c == "loopDrop") return loops(drop()) && playing();
    if (c == "soloKick") return soloOnly(k);
    if (c == "kickLevel") { double m = peak(); return soloOnly(k) && playing() && m >= -8 && m <= -4; }
    if (c == "unsolo") return noSolo();
    if (c == "bassFit") { double m = peak(); return playing() && k >= 0 && b >= 0 && m < -1 && m > -16 && db(b) <= db(k) - 2; }
    if (c == "pumpCheck") return pump(b, P) && P.on && P.depth >= 30;
    return false;
  }

  // ---- LM_LIVE
  std::string live(const std::string& c) const {
    if (!S() || !A()) return "Open a song with a Kick and a Bass track first.";
    const int b = trk("bass"), k = trk("kick");
    Par p;
    Pump P;
    Lane L;
    const std::string bpm = fmt("%.0f", S()->bpm);
    if (c == "tempo") return "Now " + fmt("%.1f", S()->bpm) + " bpm · target 143 to 147";
    if (c == "roll") {
      const song::Clip* cl = clipById(s0.clip);
      if (!cl) return "No MIDI clip on the Bass track yet: draw one first, or use Do it for me.";
      auto r = roll(cl);
      std::string s = std::to_string(r.off) + " of 12 placed in the first bar of \"" + (cl->name.empty() ? "Bass" : cl->name) + "\"";
      if (r.on) s += " · " + std::to_string(r.on) + " on a kick step: clear " + (r.on > 1 ? "those" : "it");
      return s;
    }
    if (c == "decay") {
      double d = decMs(b);
      if (std::isnan(d)) return b < 0 ? "No Bass track in this song." : "This instrument has no Decay the lesson knows. Skip step.";
      return "Decay " + fmt("%.0f", d) + " ms · 1/16 at " + bpm + " bpm = " + fmt("%.0f", six()) + " ms · " + (d < six() ? "fits ✓" : "still overlaps");
    }
    if (c == "cutoff" || c == "dark") {
      if (!par(b, "cutoff", p)) return b < 0 ? "No Bass track in this song." : "This instrument has no Cutoff the lesson knows. Skip step.";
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
      const song::Section* x = c == "loopBuild" ? build() : drop();
      if (!x) return std::string("This song has no section named ") + (c == "loopBuild" ? "Build" : "Drop") + ". Add one, or Skip step.";
      return "The " + x->name + ": bar " + fmt("%.0f", x->start / 4 + 1) + " to " + fmt("%.0f", (x->start + x->len) / 4) + (c == "loopDrop" && !playing() ? " · then press Play" : "");
    }
    if (c == "writeOn" || c == "writeOff") return autoW() ? "Automation write is on" : "Automation write is off (Read)";
    if (c == "sweep") return lane(b, build(), L) ? "Written over " + fmt("%.0f", L.cover * 100) + " % of the Build · moves " + fmt("%.0f", L.span * 100) + " % of the knob" : "Nothing written yet";
    if (c == "kickLevel") return "Master peak " + (peak() <= -89 ? std::string("-∞") : fmt("%.1f", peak())) + " dBFS · target -8 to -4";
    if (c == "bassFit") return "Master peak " + (peak() <= -89 ? std::string("-∞") : fmt("%.1f", peak())) + " dBFS · bass " + (k >= 0 && b >= 0 ? fmt("%.1f", db(b) - db(k)) : std::string("?")) + " dB against the kick";
    if (c == "pumpCheck") return pump(b, P) ? std::string("Pump ") + (P.on ? "on" : "off") + " · Depth " + fmt("%.0f", P.depth) + " %" : "No pump on the Bass.";
    if (c == "playing") return playing() ? "Playing ✓" : "Stopped";
    if (c == "soloKick" || c == "unsolo") return k < 0 ? "No Kick track in this song." : soloOnly(k) ? "The kick plays alone" : noSolo() ? "Nothing soloed" : "Another track is soloed";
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
  void loopTo(const song::Section* sc, bool go) {
    if (!sc) return;
    if (!loops(sc)) {
      S()->setLoop(true, sc->start, sc->start + sc->len);
      A()->edited(false);
      A()->engine().setLoop(true, sc->start, sc->start + sc->len);
      A()->locate(sc->start);
    }
    if (go && !playing()) A()->play(sc->start);
  }
  bool fix(const std::string& c) {
    if (!S() || !A()) return false;
    const int b = trk("bass"), k = trk("kick");
    Par p;
    Pump P;
    if (c == "tempo") { A()->setBpm(145); return true; }
    if (c == "playing") { if (!playing()) A()->play(A()->cursor()); return true; }
    if (c == "roll") {
      const song::Clip* cl = clipById(s0.clip);
      if (!cl) return false;
      auto N = S()->clipNotes(cl->id);
      std::map<int, int> cnt;
      for (auto& n : N) ++cnt[n.p];
      int pk = 33, best = 0;
      for (auto& [pp, nn] : cnt) if (nn > best) { best = nn; pk = pp; }
      const double b0 = cl->off;
      std::vector<song::Song::ENote> L;
      for (auto& n : N) { const double x = (n.s - b0) * 4; const double kq = std::round(x); if (!(std::fabs(x - kq) < .12 && (long long)kq % 4 == 0)) L.push_back(n); }
      for (double q = std::ceil(b0 * 4 - 1e-6) / 4; q < b0 + cl->len - 1e-6; q += .25) {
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
      return true;
    }
    if (c == "decay") { if (!par(b, "decay", p)) return false; const double ms = six() * .7; setInst(b, p.k, p.v < 20 ? std::round(ms) / 1000 : std::round(ms)); return true; }
    if (c == "dark") { if (!par(b, "cutoff", p)) return false; setInst(b, p.k, 150); return true; }
    if (c == "pumpOn" || c == "pumpCheck") {
      if (b < 0) return false;
      if (!pump(b, P)) return cmds::addEffect(app, b, "side");
      if (c == "pumpCheck" && P.depth < 30) setFx(b, P.slot, {{P.side ? "depth" : "amt", 50}});
      else if (!P.on) { S()->setFxOn(b, P.slot, true); A()->edited(true); }
      return true;
    }
    if (c == "depth") { if (!pump(b, P)) return false; setFx(b, P.slot, {{P.side ? "depth" : "amt", 70}}); return true; }
    if (c == "release") {
      if (!pump(b, P)) return false;
      if (P.side) setFx(b, P.slot, {{"shape", std::round(std::clamp(100 * six() / P.per, 5.0, 100.0))}});
      else setFx(b, P.slot, {{"rl", std::round(six())}});
      return true;
    }
    if (c == "loopBuild") { loopTo(build(), false); return build() != nullptr; }
    if (c == "loopDrop") { loopTo(drop(), true); return drop() != nullptr; }
    if (c == "writeOn") { if (!autoW()) A()->setAutoRec(ui::ArrangeScreen::AutoRec::Touch); return true; }
    if (c == "writeOff") { if (autoW()) A()->setAutoRec(ui::ArrangeScreen::AutoRec::Off); return true; }
    if (c == "soloKick") {
      if (k < 0) return false;
      for (size_t t = 0; t < S()->tracks.size(); ++t) if (S()->tracks[t].solo != ((int)t == k)) A()->toggleTrack((int)t, "solo");
      return true;
    }
    if (c == "unsolo") { for (size_t t = 0; t < S()->tracks.size(); ++t) if (S()->tracks[t].solo) A()->toggleTrack((int)t, "solo"); return true; }
    return false;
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
  if (!R->S()) { R->app.ui().notify("Open a song with a Kick and a Bass track first", 0); return false; }
  if (R->les) end();
  R->les = les;
  R->i = std::clamp(at, 0, (int)les->steps.size() - 1);
  R->pk.clear();
  R->pumpWas = -1;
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
  const bool r = gRun->fix(st.check);
  if (!r) gRun->app.ui().notify("This song has nothing the lesson can change for this step. Skip step.", 0);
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
