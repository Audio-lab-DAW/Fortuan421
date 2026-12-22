// Fortuan Native: the assistant's checks (studio.h, ear.h): do kick and bass add up, what is left in mono and on a small
// speaker, stereo width, a vocal chain made from the take, volume rides, and the export before it is written. A check only
// measures; "line up", "fix", "stage", "build" and "ride" change the song, in one undo step.
#include <algorithm>
#include <cmath>

#include "ai/ai.h"
#include "ai/ear.h"
#include "ai/moves.h"
#include "ai/rx.h"
#include "ai/studio.h"
#include "files/audio.h"
#include "files/files.h"
#include "frame/frame.h"
#include "scene.h"
#include "song/song.h"

namespace fn::ai {
namespace {

using Then = Studio::Then;
Then saying(const std::string& t) { return [t] { return t; }; }
double r1(double v) { return std::round(v * 10) / 10; }
using Whys = std::vector<std::pair<std::string, std::string>>;
// the change at the end of a listening skill: one undo step, the reasons, the answer
Then changing(Studio& S, const Value& was, const Value& now, const std::string& label, const Whys& whys, const std::string& text) {
  return [&S, was, now, label, whys, text] {
    S.apply(was, now, label);
    for (auto& [a, b] : whys) S.did(a, b);
    return text + S.why();
  };
}

bool hasClips(const Value& t) {
  for (auto& c : listOf(t.get("clips"))) if (!fm::scene::truthy(c.get("mute"))) return true;
  return false;
}
// the track with one of these roles: the selected one if it is one, else the first that plays
std::string withRole(const Studio& S, const Edit& e, const char* roles, bool selected = true) {
  const int sel = S.selectedTrack();
  auto is = [&](int i) { return e.kind(i) != "group" && e.kind(i) != "return" && hasClips(e.tracks[(size_t)i]) && rx(roleOf(e.tracks[(size_t)i]), roles); };
  if (selected && sel >= 0 && sel < (int)e.tracks.size() && is(sel)) return e.id(sel);
  for (int i = 0; i < (int)e.tracks.size(); ++i) if (is(i)) return e.id(i);
  return "";
}
// a track the sentence calls by its name (the longest name wins)
int named(const Edit& e, const std::string& s) {
  int best = -1;
  for (int i = 0; i < (int)e.tracks.size(); ++i) {
    const std::string n = trimText(lowerText(e.name(i)));
    if (n.size() < 2 || (best >= 0 && n.size() <= e.name(best).size())) continue;
    auto word = [](char c) { return std::isalnum((unsigned char)c) != 0; };
    for (size_t p = s.find(n); p != std::string::npos; p = s.find(n, p + 1))
      if ((p == 0 || !word(s[p - 1])) && (p + n.size() >= s.size() || !word(s[p + n.size()]))) { best = i; break; }
  }
  return best;
}

// ---------------------------------------------------------------------------------------------------- kick and bass
std::string wayText(const PhaseWay& w) {
  std::string s = w.flip ? "flipped" : "";
  if (std::fabs(w.ms) >= .05) s += (s.empty() ? "" : " and ") + fmtNum(std::fabs(w.ms)) + " ms " + (w.ms > 0 ? "later" : "earlier");
  return s.empty() ? "as it is" : s;
}
std::string phase(Studio& S, bool apply, std::string kick = "", std::string bass = "") {
  if (!S.song()) return "Open a song first, then I can listen to it.";
  const Edit now(S.song()->value());
  if (kick.empty()) kick = withRole(S, now, "^kick$", false);
  if (kick.empty()) kick = withRole(S, now, "^drums$", false);
  if (bass.empty()) bass = withRole(S, now, "^sub$", false);
  if (bass.empty()) bass = withRole(S, now, "^bass$", false);
  if (kick.empty() || bass.empty() || kick == bass) return "I need a kick (or drum kit) track and a bass track that play together. Name them Kick and Bass, or tell me which ones.";
  return S.listen("Listening to the kick and the bass…", [&S, apply, kick, bass](Ear& ear) -> Then {
    const Ear::Span w = ear.busiest(8, {kick, bass});
    Edit e(ear.song);
    const int B = e.track(bass);
    const std::string kn = e.name(e.track(kick)), bn = e.name(B);
    const Audio k = ear.render(ear.song, {kick}, w.from, w.to, false), b = ear.render(ear.song, {bass}, w.from, w.to, false);
    if (ear.off()) return nullptr;
    const Phase P = kickBass(k, b, 8);
    if (!P.ok) return saying("The " + kn + " and the " + bn + " do not sound together in " + w.where + ", so there is no low end to line up.");
    const double gain = P.best.db - P.asIs.db;
    std::string t = "Kick and bass phase (" + w.where + "): where the " + kn + " hits, the low end under 150 Hz adds up to " + fmtDb(P.asIs.db) + " dB as it is, against the two side by side. " + bn + " " + wayText(P.flip) + ": " + fmtDb(P.flip.db) + " dB";
    for (const PhaseWay* x : {&P.nudge, &P.both}) if (std::fabs(x->ms) >= .05) t += "; " + wayText(*x) + ": " + fmtDb(x->db) + " dB";
    t += ". Correlation " + fmtNum(P.corr, 2) + ".";
    if (gain < 1) return saying(t + "\nThey line up well: less than 1 dB to win, so nothing needs to change.");
    const std::string more = gain > 40 ? "more than 40 dB" : fmtNum(gain) + " dB";
    if (!apply) return saying(t + "\nBest: " + bn + " " + wayText(P.best) + ", " + more + " more low end on the hits. Say “Line up the kick and bass phase” and I do it.");
    Whys whys;
    if (P.best.flip) {
      const bool on = !fm::scene::truthy(e.tracks[(size_t)B].get("phase"));
      e.set(B, "phase", on ? vBool(true) : Value());
      whys.push_back({bn + ": polarity " + (on ? "flipped" : "back to normal"), "The two waves pushed against each other under the hits; flipped they push together."});
    }
    if (std::fabs(P.best.ms) >= .05) {
      const double ms = std::clamp(std::round((numOf(e.tracks[(size_t)B].get("ltNg")) + P.best.ms) * 100) / 100, -50., 50.);
      e.set(B, "ltNg", ms != 0 ? vNum(ms) : Value());
      whys.push_back({bn + ": timing nudge " + fmtNum(ms, 2) + " ms", "The shift moves the bass wave under the kick wave, so the lows add up instead of cancelling."});
    }
    ear.say("Listening again…");
    const Value done = e.build();
    const Audio k2 = ear.render(done, {kick}, w.from, w.to, false), b2 = ear.render(done, {bass}, w.from, w.to, false);
    if (ear.off()) return nullptr;
    const double after = kickBass(k2, b2, 1).asIs.db;
    if (after < P.asIs.db + .5) return saying(t + "\nI tried " + bn + " " + wayText(P.best) + " and heard no gain (" + fmtDb(after) + " dB), so I changed nothing.");
    return changing(S, ear.song, done, "Line up kick and bass", whys,
                    "Lined up: " + bn + " " + wayText(P.best) + ". The low end on the hits went from " + fmtDb(P.asIs.db) + " to " + fmtDb(after) + " dB.");
  });
}

// ---------------------------------------------------------------------------------------------------- mono
bool stereoLow(const Heard& t) { return t.sideLow > -15 && t.lowPow > 1e-8; }
bool lostOnPhone(const Heard& t) { return (t.role == "bass" || t.role == "sub") && t.phone < -10; }

std::string monoCheck(Studio& S) {
  return S.listen("Listening to the mix in mono…", [](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    if (m->tracks.empty()) return saying("Nothing is playing in the song yet, so there is nothing to measure.");
    std::string t = "Mono check (" + m->where + "): the mix " + (m->out.drop > -.5 ? "keeps its level" : "loses " + fmtNum(-m->out.drop) + " dB") + " in mono (correlation " + fmtNum(m->out.corr, 2) + ").";
    std::vector<const Heard*> gone, phone;
    std::vector<std::string> low, say;
    for (auto& x : m->tracks) {
      if (x.drop < -3) gone.push_back(&x);
      if (lostOnPhone(x)) phone.push_back(&x);
      if (stereoLow(x)) low.push_back(x.name);
    }
    std::sort(gone.begin(), gone.end(), [](const Heard* a, const Heard* b) { return a->drop < b->drop; });
    for (size_t i = 0; i < gone.size() && i < 5; ++i) t += "\n• " + gone[i]->name + " loses " + fmtNum(-gone[i]->drop) + " dB in mono" + (gone[i]->corr < 0 ? ": its sides are out of phase, a mono speaker nearly swallows it." : ".");
    if (!low.empty()) t += "\n• Stereo under 150 Hz on " + joinText(low) + ": on club systems and vinyl the lows belong in the middle.";
    t += "\n• On a phone or laptop speaker (nothing under 150 Hz) the mix is " + fmtNum(std::max(0., -m->out.phone)) + " dB quieter.";
    for (auto* x : phone) t += "\n• " + x->name + " loses " + fmtNum(-x->phone) + " dB there: it has almost nothing over 150 Hz.";
    if (gone.empty() && low.empty() && phone.empty()) return saying(t + "\nNothing disappears in mono, and the low end reaches small speakers.");
    if (!low.empty()) say.push_back("“Make the lows mono”");
    if (!phone.empty()) say.push_back("“Add harmonics to the bass”");
    if (!gone.empty()) say.push_back("“Set up the stereo width”");
    return saying(t + "\nSay " + joinText(say, " or ") + " and I do it.");
  });
}

const char* kLowsWhy = "Under about 120 Hz nobody hears direction, but stereo lows cancel on mono systems and vinyl.";
void lowsMono(Edit& e) {
  const std::string id = ownFx(e, -1, "imager", "mono", 0);  // before the limiter: it must be the last to touch the peaks
  e.setParam(-1, id, "x1", vNum(120));
  e.setParam(-1, id, "w1", vNum(0));
}
std::string lowsMonoNow(Studio& S) {  // a plain setting, nothing to measure
  if (!S.song()) return "Open a song first.";
  Edit e(S.song()->value());
  for (auto& f : listOf(e.top("mfx")))
    if (textOf(f.get("type")) == "imager" && fxOn(f) && (fm::scene::truthy(f.get("p").get("bmono")) || (!f.get("p").get("w1").isNull() && numOf(f.get("p").get("w1"), 100) == 0)))
      return "The lows are mono already: the master has a Stereo Imager with no width in its low band.";
  lowsMono(e);
  S.commit(e.build(), "Lows in mono");
  S.did("Stereo Imager on the master", kLowsWhy);
  return "Everything under 120 Hz is mono now, with a Stereo Imager first on the master." + S.why();
}

// overtones for a bass that small speakers cannot play; its low end keeps the level it had
struct Overtones { bool done = false; std::string text; };
Overtones overtones(Ear& ear, Edit& e, const std::string& id, const Ear::Span& w) {
  Overtones o;
  const int t = e.track(id);
  const Heard was = hear(ear.render(e.build(), {id}, w.from, w.to, false));
  if (ear.off() || was.lowPow < 1e-10) return o;
  const std::string fx = ownFx(e, t, "sat", "harm");
  for (auto [k, v] : {std::pair<const char*, double>{"d1", 10}, {"d2", 0}, {"d3", 0}, {"mix", 50}, {"out", 0}}) e.setParam(t, fx, k, vNum(v));
  Heard now;
  double out = 0;
  for (int pass = 0; pass < 4; ++pass) {
    ear.say("Matching the low end of " + e.name(t) + "…");
    now = hear(ear.render(e.build(), {id}, w.from, w.to, false));
    if (ear.off()) return o;
    const double d = dbPow(was.lowPow) - dbPow(now.lowPow);
    if (std::fabs(d) < .3) break;
    e.setParam(t, fx, "out", vNum(out = r1(std::clamp(out + d, -24., 24.))));
  }
  o.done = true;
  o.text = e.name(t) + ": Saturate on its low band, output " + fmtDb(out) + " dB. Over 150 Hz it is " + fmtDb(dbPow(now.highPow) - dbPow(was.highPow)) + " dB, under 150 Hz " + fmtDb(dbPow(now.lowPow) - dbPow(was.lowPow)) + " dB.";
  return o;
}
const char* kHarmWhy = "Saturation adds overtones at two and three times the bass note. A phone can play those, and the ear fills in the low note.";
std::string harmonics(Studio& S, std::string id) {
  if (!S.song()) return "Open a song first, then I can listen to it.";
  const Edit now(S.song()->value());
  if (id.empty()) id = withRole(S, now, "^sub$");
  if (id.empty()) id = withRole(S, now, "^bass$");
  if (id.empty()) return "I need a bass track: name it Bass, or select it and ask again.";
  return S.listen("Listening to " + now.name(now.track(id)) + "…", [&S, id](Ear& ear) -> Then {
    Edit e(ear.song);
    if (!marked(e, e.track(id), "sat", "harm").empty()) return saying(e.name(e.track(id)) + " has my Saturate for overtones already.");
    const Overtones o = overtones(ear, e, id, ear.busiest(8, {id}));
    if (ear.off()) return nullptr;
    if (!o.done) return saying(e.name(e.track(id)) + " has no low end I could hear.");
    return changing(S, ear.song, e.build(), "Overtones for the bass", {{o.text, kHarmWhy}}, "Added overtones. " + o.text);
  });
}
std::string monoFix(Studio& S) {
  return S.listen("Listening to the mix in mono…", [&S](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    Edit e(ear.song);
    std::vector<std::string> did;
    Whys whys;
    bool low = false;
    for (auto& x : m->tracks) low = low || stereoLow(x);
    if (low) { lowsMono(e); did.push_back("Everything under 120 Hz is mono, with a Stereo Imager on the master."); whys.push_back({"Lows in mono", kLowsWhy}); }
    int n = 0;
    for (auto& x : m->tracks) {
      if (!lostOnPhone(x) || n >= 2 || !marked(e, e.track(x.id), "sat", "harm").empty()) continue;
      const Overtones o = overtones(ear, e, x.id, {m->from, m->to, m->where});
      if (ear.off()) return nullptr;
      if (o.done) { ++n; did.push_back(o.text); whys.push_back({o.text, kHarmWhy}); }
    }
    if (did.empty()) return saying("Nothing to fix for mono in " + m->where + ".");
    return changing(S, ear.song, e.build(), "Fix for mono", whys, joinText(did, " "));
  });
}

// ---------------------------------------------------------------------------------------------------- width
struct Place { double width; bool centre; };
Place placeOf(const std::string& r) {
  static const std::pair<const char*, Place> all[] = {{"kick", {0, true}}, {"sub", {0, true}}, {"bass", {100, true}}, {"snare", {80, true}}, {"vocal", {100, true}}, {"chords", {120, false}},
                                                      {"keys", {110, false}}, {"pluck", {120, false}}, {"synth", {110, false}}, {"pad", {140, false}}, {"fx", {140, false}}};
  for (auto& [k, p] : all) if (r == k) return p;
  return {100, false};
}
std::string width(Studio& S, bool apply) {
  return S.listen("Listening to the stereo width…", [&S, apply](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    if (m->tracks.empty()) return saying("Nothing is playing in the song yet, so there is nothing to measure.");
    Edit e(ear.song);
    std::vector<std::string> warn, plan;
    Whys whys;
    std::vector<int> perc;
    bool low = false;
    for (auto& x : m->tracks) {
      const int t = e.track(x.id);
      const Place P = placeOf(x.role);
      const double cur = numOf(e.tracks[(size_t)t].get("width"), 100), pan = numOf(e.tracks[(size_t)t].get("pan"));
      const bool bad = x.drop < -3 || x.corr < .2;
      double w = P.width;
      if (bad) w = std::min({w, cur, 80.});
      else if (w > 100) {
        // more width scales the sides, so what mono loses afterwards is known now: never more than 2 dB; and nothing to widen in a mono sound
        const double side = std::pow(10, x.side / 10), most = side > 1e-3 ? std::floor(std::sqrt((std::pow(10, .2) - 1) / side) * cur / 5) * 5 : 100;
        w = std::max(std::min(cur, w), std::min(w, std::max(100., most)));
      }
      if (x.side < -30 && w < 100 && cur == 100) w = cur;  // mono already
      if (bad) warn.push_back(x.name + " cancels in mono (" + fmtNum(-x.drop) + " dB lost, correlation " + fmtNum(x.corr, 2) + ")");
      std::string d;
      if (w != cur) {
        e.set(t, "width", vNum(w));
        d = " width " + fmtNum(cur, 0) + " to " + fmtNum(w, 0) + " %";
        whys.push_back({x.name + " width " + fmtNum(w, 0) + " %", w < cur ? "Less width keeps it in the mix on every speaker." : "Wide supporting parts leave the middle to the kick, the bass and the lead."});
      }
      if (P.centre && pan != 0 && (isLow(x.role) || std::fabs(pan) < .15)) {
        e.set(t, "pan", vNum(0));
        d += std::string(d.empty() ? "" : ",") + " to the centre";
        whys.push_back({x.name + " in the centre", "Low and leading parts hit hardest from the middle."});
      }
      if ((x.role == "hats" || x.role == "perc") && std::fabs(pan) < .05) perc.push_back(t);
      if (!d.empty()) plan.push_back(x.name + d);
      low = low || stereoLow(x);
    }
    if (perc.size() >= 2)
      for (size_t i = 0; i < perc.size(); ++i) {
        const double p = (i % 2 ? -1 : 1) * std::min(.5, .15 + .1 * (double)(i / 2));
        e.set(perc[i], "pan", vNum(p));
        plan.push_back(e.name(perc[i]) + " " + fmtNum(std::fabs(p) * 100, 0) + " % " + (p > 0 ? "right" : "left"));
        whys.push_back({plan.back(), "Small opposite pans open the percussion without moving the beat."});
      }
    if (low && marked(e, -1, "imager", "mono").empty() && marked(e, -1, "imager", "master").empty()) { lowsMono(e); plan.push_back("everything under 120 Hz mono"); whys.push_back({"Lows in mono", kLowsWhy}); }
    std::string t = warn.empty() ? "" : "\n• " + joinText(warn, "\n• ");
    if (plan.empty()) return saying("Stereo width (" + m->where + "): already set up, nothing to change." + t);
    if (!apply) return saying("Stereo width (" + m->where + ")." + t + "\nMy plan: " + joinText(plan, "; ") + ". Say “Set up the stereo width” and I do it.");
    return changing(S, ear.song, e.build(), "Stereo width", whys, "Width set up: " + joinText(plan, "; ") + "." + (warn.empty() ? "" : " Watch: " + joinText(warn, "; ") + "."));
  });
}
std::string widthOne(Studio& S, int t, double w) {
  Edit e(S.song()->value());
  const double cur = numOf(e.tracks[(size_t)t].get("width"), 100);
  w = std::clamp(std::round(w / 5) * 5, 0., 200.);
  if (w == cur) return e.name(t) + " is at " + fmtNum(w, 0) + " % width already.";
  e.set(t, "width", vNum(w));
  S.commit(e.build(), e.name(t) + " width");
  S.did(e.name(t) + " width " + fmtNum(w, 0) + " %", w == 0 ? "A mono track sits in the centre and sounds the same on every speaker." : w < cur ? "Less width moves a part to the centre and is safer in mono." : "More width takes a supporting part out of the middle.");
  return e.name(t) + " width: " + fmtNum(cur, 0) + " to " + fmtNum(w, 0) + " %." + (w == 0 ? " It is mono now." : "") + S.why();
}

// ---------------------------------------------------------------------------------------------------- a vocal chain
bool ofVocal(const Value& f) { return textOf(f.get("ax")).rfind("vocal", 0) == 0; }
std::string vocal(Studio& S, std::string id, bool sends) {
  if (!S.song()) return "Open a song first, then I can listen to it.";
  {
    const Edit now(S.song()->value());
    if (id.empty()) id = withRole(S, now, "^vocal$");
    if (id.empty()) id = withRole(S, now, "^(audio|other)$");  // the selected audio track, or the only kind it can be
    const int sel = S.selectedTrack();
    if (id.empty() || (now.track(id) != sel && roleOf(now.tracks[(size_t)now.track(id)]) != "vocal")) return "I need a vocal track: name it Vocal, or select the track with the voice and ask again.";
  }
  return S.listen("Listening to the voice…", [&S, id, sends](Ear& ear) -> Then {
    Edit e(ear.song);
    const int t = e.track(id);
    const std::string name = e.name(t);
    // the take without an older chain of mine
    std::vector<Value> fx;
    for (auto& f : listOf(e.tracks[(size_t)t].get("fx"))) if (!ofVocal(f)) fx.push_back(f);
    e.set(t, "fx", fm::makeArr(std::move(fx)));
    const Ear::Span w = ear.busiest(16, {id});
    auto take = [&] { return ear.render(e.build(), {id}, w.from, w.to, false); };
    const VoiceTake V = voiceOf(take());
    if (ear.off()) return nullptr;
    if (V.lufs < -60) return saying(name + " is silent in " + w.where + ".");
    Whys whys;
    // clean up: under the voice, what rings, mud
    const std::string e1 = ownFx(e, t, "eq", "vocal1");
    e.setBand(t, e1, 0, {{"on", vBool(true)}, {"f", vNum(std::round(V.hp))}, {"sl", vNum(24)}});
    std::vector<std::string> rings;
    for (size_t i = 0; i < V.rings.size() && i < 2; ++i) {
      const auto [hz, over] = V.rings[i];
      const double g = -r1(std::clamp(over - 1, 2., 4.));
      e.setBand(t, e1, 2 + (int)i, {{"t", vStr("peaking")}, {"on", vBool(true)}, {"f", vNum(std::round(hz))}, {"g", vNum(g)}, {"q", vNum(5)}});
      rings.push_back(fmtDb(g) + " dB at " + fmtHz(hz));
    }
    if (V.mud - V.mid > 3) e.setBand(t, e1, 4, {{"t", vStr("peaking")}, {"on", vBool(true)}, {"f", vNum(350)}, {"g", vNum(-2)}, {"q", vNum(1)}});
    whys.push_back({"Low cut at " + fmtHz(V.hp) + (rings.empty() ? "" : ", " + joinText(rings, " and ")), "The voice sits around " + fmtHz(V.f0) + ", so nothing useful is under the cut" + (rings.empty() ? "." : "; the narrow cuts take down what rings, away from the sung notes.")});
    // the esses
    const double ess = std::clamp(V.sibHz, 4000., 11000.);
    const std::string ds = ownFx(e, t, "deess", "vocal2");
    for (auto [k, v] : {std::pair<const char*, double>{"freq", std::round(ess)}, {"q", 1.5}, {"thr", std::round(V.sibThr)}, {"ratio", 4}, {"range", V.sibDb > -12 ? 10. : 5.}, {"att", 1}, {"rel", 60}, {"out", 0}}) e.setParam(t, ds, k, vNum(v));
    whys.push_back({"De-Esser at " + fmtHz(ess), "The threshold sits just under the loudest esses, so only they are turned down."});
    // peaks first, then the phrases
    auto comp = [&](const char* mark, double thr, double ratio, double att, double rel, double knee, double rms) {
      const std::string c = ownFx(e, t, "comp", mark);
      for (auto [k, v] : {std::pair<const char*, double>{"threshold", std::round(std::clamp(thr, -40., -6.))}, {"ratio", ratio}, {"attack", att}, {"release", rel}, {"knee", knee}, {"rms", rms}, {"makeup", 0}, {"mix", 100}}) e.setParam(t, c, k, vNum(v));
    };
    comp("vocal3", V.peak - 8, 4, 3, 60, 3, 0);
    ear.say("Listening after the first compressor…");
    const double phrases = phraseLevel(take());  // what the second one really gets
    if (ear.off()) return nullptr;
    comp("vocal4", phrases - 1, 2, 15, 250, 6, 80);
    whys.push_back({"Two compressors, 4:1 fast and 2:1 slow", "The fast one catches the peaks, the slow one evens out whole phrases. Two gentle stages sound more natural than one hard one."});
    // the words forward, and the level it had
    const std::string e2 = ownFx(e, t, "eq", "vocal5");
    const double lift = V.presence < V.mid - 4 ? 3 : V.presence < V.mid - 1 ? 2 : 1, at = V.lower ? 3500 : 4500;
    e.setBand(t, e2, 3, {{"t", vStr("peaking")}, {"on", vBool(true)}, {"f", vNum(at)}, {"g", vNum(lift)}, {"q", vNum(.8)}});
    if (V.air < V.presence - 18) e.setBand(t, e2, 5, {{"on", vBool(true)}, {"f", vNum(12000)}, {"g", vNum(1.5)}});
    whys.push_back({"Presence " + fmtDb(lift) + " dB at " + fmtHz(at), "It measured " + fmtDb(V.presence - V.mid) + " dB against the mids; the lift brings the words forward."});
    double out = 0, off = 0;
    for (int pass = 0; pass < 4; ++pass) {
      ear.say("Matching the level of the chain…");
      const Heard h = hear(take());
      if (ear.off()) return nullptr;
      off = V.lufs - h.lufs;
      if (std::fabs(off) < .3 || pass == 3) break;
      e.setParam(t, e2, "out", vNum(out = r1(std::clamp(out + off, -12., 12.))));
    }
    if (sends) {
      const double beat = 60 / ear.bpm;
      auto space = [&](const char* mark, const char* type, const std::string& nm, const Params& p, double level) {
        int r = -1;
        for (int i = 0; i < (int)e.tracks.size(); ++i) if (textOf(e.tracks[(size_t)i].get("ax")) == id + mark) r = i;
        if (r < 0) { r = e.addReturn(type, nm, p); e.set(r, "ax", vStr(id + mark)); }
        if (numOf(e.tracks[(size_t)t].get("sends").get(e.id(r))) <= 0) e.send(t, e.id(r), level);
      };
      space("|delay", "tdelay", name + " delay", {{"time", vNum(std::round(std::clamp(beat * .75, .05, 2.) * 1000) / 1000)}, {"feedback", vNum(28)}, {"lowcut", vNum(300)}, {"highcut", vNum(6000)}, {"drive", vNum(10)}, {"wow", vNum(10)}, {"duck", vNum(60)}}, .18);
      space("|reverb", "hall", name + " reverb", {{"decay", vNum(r1(std::clamp(beat * 3.6, 1.2, 2.6)))}, {"pdl", vNum(std::round(std::clamp(beat * 125, 15., 80.)))}, {"size", vNum(.7)}, {"lowcut", vNum(250)}, {"damp", vNum(7000)}, {"duck", vNum(35)}, {"width", vNum(110)}}, .2);
      whys.push_back({"Sends to a dotted 1/8 delay and a short reverb", "Both duck while the voice sings and bloom in the gaps, so the words stay clear."});
    }
    return changing(S, ear.song, e.build(), "Vocal chain", whys,
                    "Vocal chain on " + name + ", made from the take in " + w.where + " (a " + (V.lower ? "lower" : "higher") + " voice around " + fmtHz(V.f0) + "): low cut at " + fmtHz(V.hp) + (rings.empty() ? "" : ", " + joinText(rings, " and ")) + ", De-Esser at " + fmtHz(ess) +
                        ", two compressors, presence " + fmtDb(lift) + " dB" + (sends ? ", a delay and a reverb that duck under the voice" : "") + ". It plays as loud as before within " + fmtNum(std::max(.1, std::fabs(off))) + " LU, so “Vocal chain off” and “Vocal chain on” compare fairly.");
  });
}
std::string vocalOn(Studio& S, bool on) {
  if (!S.song()) return "Open a song first.";
  Edit e(S.song()->value());
  std::string names;
  bool any = false;
  for (int i = 0; i < (int)e.tracks.size(); ++i) {
    std::vector<Value> fx = listOf(e.tracks[(size_t)i].get("fx"));
    bool here = false, moved = false;
    for (auto& f : fx) if (ofVocal(f)) { here = true; if (fxOn(f) != on) { moved = true; f = fm::objWith(f, fm::key("on"), vBool(on)); } }
    any = any || here;
    if (moved) { e.set(i, "fx", fm::makeArr(std::move(fx))); names += (names.empty() ? "" : ", ") + e.name(i); }
  }
  if (!any) return "There is no vocal chain of mine yet. Say “Build a vocal chain”.";
  if (names.empty()) return std::string("The vocal chain is ") + (on ? "on" : "off") + " already.";
  S.commit(e.build(), on ? "Vocal chain on" : "Vocal chain off");
  return "The vocal chain of " + names + " is " + (on ? "on" : "off") + ". It is as loud either way; the sends stay.";
}

// ---------------------------------------------------------------------------------------------------- rides
std::string ride(Studio& S, std::string id, double amount, double range) {
  if (!S.song()) return "Open a song first, then I can listen to it.";
  const Edit now(S.song()->value());
  if (id.empty()) id = withRole(S, now, "^vocal$");
  if (id.empty()) id = withRole(S, now, "^lead$");
  if (id.empty()) return "I need a vocal or lead track: name it, or say “Ride” and the track's name.";
  if (fm::scene::truthy(now.top("pautoOff").get("t:" + id + ":vol"))) return "The volume automation of " + now.name(now.track(id)) + " is switched off. Switch its lane on and ask again.";
  amount = std::clamp(amount, 5., 100.) / 100;
  range = std::clamp(range, 1., 12.);
  return S.listen("Listening to " + now.name(now.track(id)) + "…", [&S, id, amount, range](Ear& ear) -> Then {
    Edit e(ear.song);
    const int t = e.track(id);
    const std::string name = e.name(t), pid = "t:" + id + ":vol";
    double a = 1e9, b = 0;
    for (auto& c : listOf(e.tracks[(size_t)t].get("clips"))) if (!fm::scene::truthy(c.get("mute"))) { a = std::min(a, numOf(c.get("start"))); b = std::max(b, numOf(c.get("start")) + numOf(c.get("len"))); }
    if (b <= a) return saying(name + " has no clips.");
    b = std::min(b, a + 1024);
    Audio au = ear.render(ear.song, {id}, a, b, false);
    if (ear.off()) return nullptr;
    const Ride R = rideOf(au, amount, range);
    const std::string where = "bars " + std::to_string(barOf(a)) + " to " + std::to_string(barOf(b - .01));
    if (!R.ok) return saying(name + " barely plays in " + where + ", so there is nothing to ride.");
    auto rideAt = [&](double sec) {
      for (size_t i = 0; i < R.pts.size(); ++i)
        if (sec <= R.pts[i].first) {
          if (!i) return R.pts[0].second;
          const auto [x0, y0] = R.pts[i - 1];
          const auto [x1, y1] = R.pts[i];
          return y0 + (y1 - y0) * (sec - x0) / std::max(1e-9, x1 - x0);
        }
      return R.pts.back().second;
    };
    // on top of the line that is there: its points and the ride's, each at what the line says there plus the ride
    const double own = faderPos(numOf(e.tracks[(size_t)t].get("vol"), .8));
    std::vector<std::pair<double, double>> at;  // beat, ride dB
    for (auto& [sec, db] : R.pts) at.push_back({a + sec * ear.bpm / 60, db});
    for (auto& p : listOf(ear.song.get("pauto").get(pid))) if (const double x = numOf(p.get("b")); x > a && x < b) at.push_back({x, rideAt((x - a) * 60 / ear.bpm)});
    std::sort(at.begin(), at.end());
    // what the fader cannot give goes into the track's Gain, and the ride comes down by as much
    double lift = 0, lo = 0, hi = 0;
    for (auto& [x, db] : at) { lift = std::max(lift, db + 20 * std::log10(std::max(1e-6, faderGain(e.lineAt(pid, x, own)) / faderGain(1)))); lo = std::min(lo, db); hi = std::max(hi, db); }
    if (hi - lo < 1) return saying(name + " is even already in " + where + ": its phrases are " + fmtNum(R.spread) + " LU apart, so there is nothing to ride.");
    if (lift > .05) lift = addGain(e, t, std::ceil(lift * 10) / 10);
    else lift = 0;
    std::vector<std::pair<double, double>> mid;
    for (auto& [x, db] : at) mid.push_back({x, faderPos(faderGain(e.lineAt(pid, x, own)) * std::pow(10, (db - lift) / 20))});
    // with the Gain up, what is outside the ride comes down to where it was
    if (lift > 0) {
      std::vector<Value> pts;
      for (auto& p : listOf(e.top("pauto").get(pid))) pts.push_back(fm::objWith(p, fm::key("v"), vNum(faderPos(faderGain(numOf(p.get("v"))) * std::pow(10, -lift / 20)))));
      if (!pts.empty()) e.setTop("pauto", fm::objWith(e.top("pauto"), fm::key(pid), fm::makeArr(std::move(pts))));
      e.set(t, "vol", vNum(numOf(e.tracks[(size_t)t].get("vol"), .8) * std::pow(10, -lift / 20)));
    }
    const double rest = faderPos(numOf(e.tracks[(size_t)t].get("vol"), .8));
    e.line(pid, name + ": Volume", a, b, mid, rest);
    // what it does, on the audio I have
    const double before = spreadOf(au);
    for (auto& ch : au.ch)
      for (size_t i = 0; i < ch.size(); i += 64) {
        const float g = (float)std::pow(10, rideAt((double)i / au.sr) / 20);
        for (size_t j = i; j < std::min(ch.size(), i + 64); ++j) ch[j] *= g;
      }
    const double after = spreadOf(au);
    return changing(S, ear.song, e.build(), "Ride " + name,
                    {{name + ": volume rides of " + fmtDb(lo) + " to " + fmtDb(hi) + " dB", "They move every phrase towards the usual level (" + fmtNum(R.target) + " LUFS), so nothing gets lost and nothing jumps out. Breaths and gaps are not lifted."}},
                    "Rode " + name + " in " + where + ": " + std::to_string(mid.size()) + " points on its volume line, " + fmtDb(lo) + " to " + fmtDb(hi) + " dB at " + fmtNum(amount * 100, 0) + " %. Quiet to loud phrases: " + fmtNum(before) + " LU before, about " + fmtNum(after) + " LU now." +
                        (lift > 0 ? " Its Gain is up " + fmtNum(lift) + " dB and the fader down as much, to make room for the ride." : "") + " Every point is yours to drag.");
  });
}

// ---------------------------------------------------------------------------------------------------- the export
struct ExportSeen { bool ok = false; double truePeak = -120, dc = -120, tail = 2; bool clips = false, cut = false, grainy = false; };
std::string clock(double sec) { const int s = (int)std::lround(sec); return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60); }

std::string exportCheck(Studio& S, std::shared_ptr<ExportSeen> seen) {
  const files::ExportSettings es = files::ExportSettings::fromPrefs(S.ai.frame.prefs);
  return S.listen("Rendering the song as it would be exported…", [es, seen](Ear& ear) -> Then {
    double from = 0, to = ear.end;
    if (es.range == "loop" && ear.loop) { from = ear.loopA; to = ear.loopB; }
    Audio a = ear.render(ear.song, {}, from, to, true, es.tail);
    if (ear.off()) return nullptr;
    ear.say("Measuring true peak and loudness…");
    files::Pcm p;
    p.sr = a.sr;
    p.L = std::move(a.ch[0]);
    p.R = a.ch.size() > 1 ? std::move(a.ch[1]) : p.L;
    files::PostOpts o;
    o.lufsTarget = es.lufs;
    o.normalizePeak = es.normPeak;
    o.limiter = es.limiter;
    o.ceiling = es.ceiling;
    const files::PostReport rep = files::postProcess(p, o);
    const files::Loudness L = rep.after;
    const size_t n = p.frames();
    if (L.integrated < -60) return saying("The export would be silent: nothing plays in the song.");
    ExportSeen x;
    x.ok = true;
    x.tail = es.tail;
    x.truePeak = L.truePeak;
    x.grainy = es.bits <= 16 && es.dither == "off" && es.format != files::Format::Mp3;
    auto loud = [&](size_t i) { return std::max(std::fabs(p.L[i]), std::fabs(p.R[i])); };
    double dl = 0, dr = 0;
    int clips = 0, run = 0;
    size_t first = n, last = 0;
    std::vector<std::pair<double, double>> gaps;
    size_t quiet = 0;
    for (size_t i = 0; i < n; ++i) {
      dl += p.L[i];
      dr += p.R[i];
      const float v = loud(i);
      if (v >= .999f) { if (++run == 3) ++clips; } else run = 0;
      if (v > 1e-3f) { if (first == n) first = i; last = i; }
      if (v < 3e-4f) ++quiet;
      else { if (quiet >= 2 * p.sr && first < i - quiet) gaps.push_back({(i - quiet) / p.sr, i / p.sr}); quiet = 0; }
    }
    x.clips = clips > 0;
    x.dc = 20 * std::log10(std::max(1e-9, std::max(std::fabs(dl), std::fabs(dr)) / std::max<size_t>(1, n)));
    const size_t ms = (size_t)(p.sr * .001), q = std::min(n, (size_t)(p.sr * .25));
    float head = 0, tail = 0;
    double e = 0;
    for (size_t i = 0; i < std::min(n, ms); ++i) { head = std::max(head, loud(i)); tail = std::max(tail, loud(n - 1 - i)); }
    for (size_t i = n - q; i < n; ++i) e += p.L[i] * p.L[i] + p.R[i] * p.R[i];
    const double end = dbPow(e / std::max<size_t>(1, 2 * q));
    x.cut = tail > .003f || end > -50;
    std::vector<std::string> bad, fix;
    if (x.truePeak > -.95) { bad.push_back("True peak " + fmtDb(x.truePeak) + " dBTP: over -1 dBTP the MP3 and AAC versions on streaming services can distort."); fix.push_back("limit the true peak"); }
    if (x.clips) bad.push_back(std::to_string(clips) + " places hit full scale.");
    if (head > .02f) bad.push_back("The file starts at full level on the first sample, which can click.");
    if (tail > .003f) bad.push_back("The file stops while sound still plays (" + fmtDb(20 * std::log10((double)tail)) + " dBFS at the end).");
    else if (end > -50) bad.push_back("The ring-out is cut: the last quarter second is still at " + fmtDb(end) + " dBFS.");
    if (x.cut) fix.push_back("lengthen the tail");
    if (first < n && first > .5 * p.sr) bad.push_back(fmtNum(first / p.sr) + " s of silence at the start.");
    if (n - last > (es.tail + 1.5) * p.sr) bad.push_back(fmtNum((n - last) / p.sr) + " s of silence at the end.");
    for (size_t i = 0; i < gaps.size() && i < 3; ++i) {
      auto bar = [&](double s) { return std::to_string(barOf(from + s * ear.bpm / 60)); };
      bad.push_back("Silent from " + clock(gaps[i].first) + " to " + clock(gaps[i].second) + " (bar " + bar(gaps[i].first) + " to " + bar(gaps[i].second) + "): check that it is meant.");
    }
    if (x.dc > -60) { bad.push_back("DC offset at " + fmtDb(x.dc) + " dBFS: the wave is off centre, which wastes headroom."); fix.push_back("remove the DC offset"); }
    if (x.grainy) { bad.push_back("16 bit without dither: quiet fades get grainy."); fix.push_back("turn on dither"); }
    std::string t = "Export check (" + clock(n / p.sr) + ", with your export settings: tail " + fmtNum(es.tail) + " s, safety limiter " + (es.limiter ? "on" : "off") + "): " + fmtNum(L.integrated) + " LUFS, peak " + fmtDb(L.samplePeak) + " dBFS, true peak " + fmtDb(L.truePeak) + " dBTP.";
    if (bad.empty()) t += "\nNo clicks, no gaps, no clipping: ready to export.";
    for (auto& b : bad) t += "\n• " + b;
    // what the platforms do with it
    struct Pf { const char* name; double lufs; bool up; };
    std::vector<std::string> pf;
    for (const Pf& f : {Pf{"Spotify", -14, true}, {"Apple Music", -16, true}, {"YouTube", -14, false}, {"Tidal", -14, false}, {"Amazon Music", -14, false}, {"Deezer", -15, false}}) {
      const double d = f.lufs - L.integrated, room = std::max(0., -1 - x.truePeak);
      if (d < -.5) pf.push_back(std::string(f.name) + " turns it down " + fmtNum(-d) + " dB");
      else if (d <= .5) pf.push_back(std::string(f.name) + " leaves it");
      else pf.push_back(std::string(f.name) + (f.up ? " turns it up " + fmtNum(std::min(d, room)) + " dB" : " leaves it " + fmtNum(d) + " dB quieter than loud songs"));
    }
    t += "\nAbout: " + joinText(pf) + ". SoundCloud and clubs play it as it is.";
    if (!fix.empty()) t += "\nSay “Fix the export” and I " + joinText(fix, " and ") + ".";
    return [t, x, seen] { *seen = x; return t; };
  });
}
std::string exportFix(Studio& S, std::shared_ptr<ExportSeen> seen) {
  if (!seen->ok || !S.song()) return "Run the export check first: say “Export check”.";
  frame::Prefs& P = S.ai.frame.prefs;
  Edit e(S.song()->value());
  std::vector<std::string> did;
  bool song = false;
  if (seen->truePeak > -.95 || seen->clips) {
    std::string lim;
    for (auto& f : listOf(e.top("mfx"))) if (textOf(f.get("type")) == "limit" && fxOn(f)) lim = textOf(f.get("id"));
    if (!lim.empty()) {
      e.setParam(-1, lim, "ceil", vNum(std::min(fxNum(e, -1, lim, "ceil", -.3), -1.)));
      e.setParam(-1, lim, "tp", vBool(true));
      song = true;
      did.push_back("the master Limiter holds the true peak at -1 dBTP");
    }
    P.set("export.truePeak", Json(true));
    if (P.text("export.ceiling") == "-0.5") P.set("export.ceiling", Json("-1"));
    did.push_back("the safety limiter of the export is on at -1 dBTP");
  }
  if (seen->cut)
    for (const char* v : {"1", "2", "4", "8"}) if (std::atof(v) > seen->tail) { P.set("export.tail", Json(v)); did.push_back(std::string("the tail is ") + v + " s"); break; }
  if (seen->dc > -60) {
    const std::string id = ownFx(e, -1, "eq", "dc", 0);
    e.setBand(-1, id, 0, {{"on", vBool(true)}, {"t", vStr("highpass")}, {"f", vNum(20)}, {"sl", vNum(12)}});
    song = true;
    did.push_back("a 20 Hz low cut on the master takes the DC offset out");
  }
  if (seen->grainy) { P.set("export.dither", Json("tpdf")); did.push_back("dither is on"); }
  if (did.empty()) return "Nothing to fix: the export check found nothing that I can change here.";
  if (song) S.commit(e.build(), "Fix the export");
  *seen = {};
  std::string t = joinText(did, "; ");
  t[0] = (char)std::toupper((unsigned char)t[0]);
  return t + ". Say “Export check” to measure again.";
}

// ---------------------------------------------------------------------------------------------------- sentences
std::string rule(Studio& S, const std::string& text, std::shared_ptr<ExportSeen> seen) {
  const std::string s = rxErase(trimText(lowerText(text)), "^please\\s+|[.!]+$");
  const bool ask = isQuestion(s), checks = rx(s, "\\b(check|test|measure|analy[sz]e|is|are)\\b");
  RxGroups m;
  if (((rx(s, "\\b(kick|bd)\\b") && rx(s, "\\b(bass|808|sub)\\b")) || rx(s, "\\blow end\\b")) && rx(s, "\\b(phase|polarity|line(d)? ?up|align|cancel|flip|nudge)\\b") && !rx(s, "^(what|why|how) "))
    return phase(S, !ask && !checks && rx(s, "\\b(fix|line ?up|align|correct|flip|nudge|sort out)\\b"));
  if (rx(s, "\\b(vocal|vox)\\b.*\\bchain\\b") && !ask && !rx(s, "\\b(build|make|set up|add|create)\\b")) {
    if (rx(s, "\\b(off|bypass|dry)\\b")) return vocalOn(S, false);
    if (rx(s, "\\bon\\b")) return vocalOn(S, true);
  }
  // riding a fader, not a ride cymbal
  if ((rx(s, "\\b(ride|rides|riding)\\b") && !rx(s, "cymbal|ride (pattern|bell|hit|sound|sample)|\\bdrums?\\b|\\bhats?\\b|\\bbeat\\b|\\bgroove\\b|\\b(add|put|write|program)\\b")) || rx(s, "\\bgain rid|\\b(even|level|smooth) out\\b.*\\b(vocal|vox|lead)")) {
    if (ask) return "I can ride the vocal or the lead: I measure how loud each phrase is and write volume automation towards the usual level, at 70 % and 6 dB at most. Say “Ride the vocal”, or “Ride the lead at 50 %”.";
    std::string id;
    if (S.song()) {
      const Edit e(S.song()->value());
      if (const int t = named(e, s); t >= 0 && e.kind(t) != "return") id = e.id(t);
      else id = withRole(S, e, rx(s, "\\blead\\b") ? "^lead$" : rx(s, "\\bbass\\b") ? "^(bass|sub)$" : "^vocal$");
    }
    return ride(S, id, rx(s, "(\\d+) ?%", m) ? std::atof(m[1].c_str()) : 70, rx(s, "(\\d+) ?db", m) ? std::atof(m[1].c_str()) : 6);
  }
  if (rx(s, "\\b(vocal|vox|voice)\\b.*\\bchain\\b|\\b(mix|process|treat|polish)\\b.*\\b(vocal|vox|voice)s?\\b|\\bde.?ess\\b.*\\b(vocal|vox|voice)")) {
    if (ask) return "I can build a vocal chain from the take: low cut, cuts where it rings, De-Esser, two compressors, presence, and a delay and a reverb that duck under the voice, level-matched so you can compare. Say “Build a vocal chain”.";
    return vocal(S, "", !rx(s, "\\b(no|without) (sends?|reverb|delay|effects)\\b"));
  }
  if (rx(s, "\\bfix (the |my )?export\\b") && !ask) return exportFix(S, seen);
  if ((rx(s, "\\bexport|\\bbounc") && rx(s, "\\b(check|ready|before|safe|problems?|ok)\\b")) || rx(s, "\\b(check|what('?s| is)) (the |my )?true.?peak\\b") || (rx(s, "\\b(loudness|lufs)\\b.*\\b(platforms?|spotify|apple music|youtube|tidal|streaming)\\b") && !rx(s, "\\bmaster\\b|^(what|why|how) (is|are|does|do)")))
    return exportCheck(S, seen);
  const bool other = rx(s, "\\b(eq|cut|bell|band|notch|shelf|reverb|delay|echo|filter|chorus|k?hz|pulse|synth|lows?|low end)\\b");
  if (S.song() && !ask) {
    const Edit e(S.song()->value());
    const int t = named(e, s);
    if (t >= 0 && e.kind(t) != "return" && !other) {
      const double cur = numOf(e.tracks[(size_t)t].get("width"), 100);
      if (rx(s, "\\bmono\\b") && rx(s, "\\b(make|set|put|turn|switch|keep|fold)\\b") && !checks) return widthOne(S, t, 0);
      if (!rx(s, "\\bmono\\b") && !rx(s, "\\bmake (a|an|me)\\b") && (rx(s, "\\b(widen|wider|narrow(er)?)\\b") || (rx(s, "\\b(wide|width)\\b") && rx(s, "\\b(make|set|put|turn)\\b"))))
        return widthOne(S, t, rx(s, "(\\d+) ?%", m) ? std::atof(m[1].c_str()) : rx(s, "\\bnarrow") ? cur - 30 : cur < 100 ? 100 : cur + 20);
    }
  }
  if (!ask && rx(s, "\\b(make|put|keep|set|turn) (the )?(lows?|low end|bass(es)?|sub)( frequencies)? (in |to |into )?mono\\b|\\bmono (the )?(lows?|low end|bass)\\b")) return lowsMonoNow(S);
  if (!ask && rx(s, "\\badd (some )?(harmonics|overtones)\\b|\\b(harmonics|overtones) (to|on)\\b")) {
    std::string id;
    if (S.song()) { const Edit e(S.song()->value()); if (const int t = named(e, s); t >= 0) id = e.id(t); }
    return harmonics(S, id);
  }
  if (!rx(s, "\\bmono\\b|\\bmake (a|an|me)\\b|\\b(eq|reverb|delay|chorus|hz|pulse)\\b") && !rx(s, "^(what|why|how) (is|are|does|do)\\b") &&
      (rx(s, "\\bstereo (width|image|field|staging|spread)\\b|\\bwidth\\b|\\bwiden\\b.*\\bmix\\b") || (rx(s, "\\b(wide|narrow)\\b") && rx(s, "\\b(stereo|mix|too)\\b"))))
    return width(S, !ask && !rx(s, "\\b(check|analy[sz]e|look|how)\\b") && rx(s, "\\b(stage|set( up)?|fix|do|apply|sort|organi[sz]e|widen)\\b"));
  if (((rx(s, "\\bmono\\b") && (rx(s, "\\b(check|test|compat\\w*|fold\\w*|collaps\\w*|how|sounds?|listen|hear|fix)\\b|\\bin mono\\b|^mono\\??$"))) || (rx(s, "\\btranslat") && rx(s, "\\b(mix|song|track|master|speakers?|phones?|systems?|car|club)\\b")) ||
       rx(s, "\\b(small|phone|laptop|tiny|car) speakers?\\b|\\bon (a )?phone\\b")) && !rx(s, "\\bmono (synth|mode)\\b|^what (is|are|does)\\b"))
    return !S.ai.bridge.listen || !S.song() ? "" : !ask && rx(s, "\\bfix\\b") ? monoFix(S) : monoCheck(S);
  return "";
}

}  // namespace

void addCheckSkills(Studio& st) {
  Studio* S = &st;
  auto seen = std::make_shared<ExportSeen>();
  Skill s;
  s.id = "checks";
  s.title = "Phase, mono, width, vocals, export";
  s.menu = {{"Mix", "Low end", "Check the kick and bass phase"}, {"Mix", "Low end", "Line up the kick and bass phase"}, {"Mix", "Low end", "Make the lows mono"}, {"Mix", "Low end", "Add harmonics to the bass"},
            {"Mix", "Stereo", "Check my mix in mono"}, {"Mix", "Stereo", "Fix the mix for mono"}, {"Mix", "Stereo", "Stereo width check"}, {"Mix", "Stereo", "Set up the stereo width"},
            {"Mix", "Vocals and lead", "Build a vocal chain"}, {"Mix", "Vocals and lead", "Vocal chain off"}, {"Mix", "Vocals and lead", "Vocal chain on"}, {"Mix", "Vocals and lead", "Ride the vocal"}, {"Mix", "Vocals and lead", "Ride the lead"},
            {"Mix", "Export", "Export check"}, {"Mix", "Export", "Fix the export"}};
  s.local = [S, seen](const std::string& t) { return rule(*S, t, seen); };
  s.sys = [] {
    return std::string("Checks listen and never change the song: check_kick_bass_phase, mono_check, stereo_width and export_check. With apply, and with mono_fix, vocal_chain, ride_track and export_fix, the song is changed; only when the user asks for the change.");
  };
  s.tools = {{"check_kick_bass_phase", "How the low end of kick and bass adds up on the hits: as it is, bass flipped, bass nudged up to 8 ms, both. apply = flip or nudge the bass the best way and listen again.",
              toolSchema({{"apply", "boolean", ""}, {"kick", "string", "track, default the kick or drums"}, {"bass", "string", "track, default the sub or bass"}}),
              [S](const Json& in) {
                if (!S->song()) return std::string("Open a song first.");
                const Edit e(S->song()->value());
                auto id = [&](const char* k) { return in.get(k).empty() ? std::string() : S->trackArg(e, Json(in.get(k))); };
                return phase(*S, argOn(in, "apply"), id("kick"), id("bass"));
              }},
             {"mono_check", "Fold the mix to mono: tracks that lose level, stereo lows, and what a phone speaker loses.", toolSchema({}), [S](const Json&) { return monoCheck(*S); }},
             {"mono_fix", "Lows mono under 120 Hz on the master, and overtones for basses that small speakers cannot play.", toolSchema({}), [S](const Json&) { return monoFix(*S); }},
             {"stereo_width", "Measure and plan width per track: kick, bass, snare and vocal in the centre, chords and pads wide, never more than 2 dB lost in mono. apply = do it.", toolSchema({{"apply", "boolean", ""}}),
              [S](const Json& in) { return width(*S, argOn(in, "apply")); }},
             {"vocal_chain", "Build a vocal chain from the measured take, level-matched, with a ducked delay and reverb; or switch it on and off to compare.",
              toolSchema({{"track", "string", "default the vocal, or the selected audio track"}, {"sends", "boolean", "default true"}, {"switch", "string", "on | off"}}),
              [S](const Json& in) {
                if (in.get("switch") == "on" || in.get("switch") == "off") return vocalOn(*S, in.get("switch") == "on");
                if (!S->song()) return std::string("Open a song first.");
                const Edit e(S->song()->value());
                return vocal(*S, in.get("track").empty() ? "" : S->trackArg(e, Json(in.get("track"))), argOn(in, "sends", true));
              }},
             {"ride_track", "Write volume automation that moves each phrase towards the usual level.", toolSchema({{"track", "string", "default the vocal, else the lead"}, {"amount", "number", "5..100 %, default 70"}, {"range_db", "number", "1..12, default 6"}}),
              [S](const Json& in) {
                if (!S->song()) return std::string("Open a song first.");
                const Edit e(S->song()->value());
                return ride(*S, in.get("track").empty() ? "" : S->trackArg(e, Json(in.get("track"))), in.getNum("amount", 70), in.getNum("range_db", 6));
              }},
             {"export_check", "Render the song with the export settings: loudness, true peak, clicks, gaps, cut tails, DC offset, dither, and what each platform does with it.", toolSchema({}), [S, seen](const Json&) { return exportCheck(*S, seen); }},
             {"export_fix", "After export_check: fix what can be fixed (true peak limit, tail, DC offset, dither).", toolSchema({}), [S, seen](const Json&) { return exportFix(*S, seen); }}};
  st.ai.skills.add(std::move(s), true);
}

}  // namespace fn::ai
