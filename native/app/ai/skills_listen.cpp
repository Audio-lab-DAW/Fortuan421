// Fortuan Native: the assistant's listening skills for the mix (studio.h, ear.h): the mix check, gain staging, a rough balance,
// making room with EQ, and mastering. Everything is measured on renders of this song; every change is worked out on a copy,
// heard there, and made in one undo step.
#include <algorithm>
#include <cmath>
#include <set>

#include "ai/ai.h"
#include "ai/ear.h"
#include "ai/moves.h"
#include "ai/rx.h"
#include "ai/studio.h"
#include "devices/catalog.h"
#include "files/audio.h"
#include "scene.h"
#include "song/song.h"

namespace fn::ai {
namespace {

using Then = Studio::Then;
Then saying(const std::string& t) { return [t] { return t; }; }
const char* kSilent = "Nothing is playing in the song yet, so there is nothing to measure.";

double half(double v) { return std::round(v * 2) / 2; }
double r1(double v) { return std::round(v * 10) / 10; }
std::string cap(std::string s) { if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]); return s; }

// ---------------------------------------------------------------------------------------------------- the mix check
struct Note { int level; std::string text, why, fix; };  // level 0 = first to fix
std::vector<Note> notesOn(const MixHeard& m) {
  std::vector<Note> N;
  auto add = [&](int level, const std::string& t, const std::string& why, const char* fix) { N.push_back({level, t, why, fix}); };
  if (m.out.peak >= -.05) add(0, "The master clips: it peaks at " + fmtDb(m.out.peak) + " dBFS.", "Anything at or over 0 dBFS distorts on every player.", "gain");
  else if (m.bus.peak > -3)
    add(m.bus.peak > -1 ? 0 : 1, "The mix is hot: it peaks at " + fmtDb(m.bus.peak) + " dBFS before the master effects.", "Peaks around -6 dBFS leave the master chain 3 to 6 dB of room.", "gain");
  double loudest = -70;
  for (auto& t : m.tracks) loudest = std::max(loudest, t.mom);
  for (auto& t : m.tracks) {
    if (t.peak > -3) add(1, t.name + " is hot: peaks at " + fmtDb(t.peak) + " dBFS.", "Tracks that peak between -12 and -6 dBFS add up with room to spare, and drive and dynamics behave as designed.", "gain");
    if (loudest - t.mom > 25 && t.frac > .2) add(2, t.name + " is very quiet: its loudest moments are " + fmtNum(loudest - t.mom) + " LU under the loudest track.", "It may be forgotten or turned down by mistake.", "balance");
    if (!livesLow(t.role, t.name) && t.role != "other" && t.lowShare > .15) add(1, t.name + " has " + fmtNum(t.lowShare * 100, 0) + " % of its energy under 60 Hz.", "Rumble from a sound that is not the kick or the bass eats headroom and blurs the low end.", "eq");
    const double punch = t.peak - t.loud;
    if (punch > 0 && (((t.role == "drums" || t.role == "snare") && punch < 6) || (t.role == "kick" && punch < 3.5)))
      add(1, t.name + " sounds squashed: its peaks are only " + fmtNum(punch) + " dB over its loud parts.", "Drums need about 6 dB between peak and average to hit.", "ear");
    if (t.drop < -3) add(1, t.name + " loses " + fmtNum(-t.drop) + " dB in mono.", "Its sides cancel when left and right are added, as on a phone or a club system.", "width");
  }
  for (size_t i = 0; i < m.clash.size() && i < 5; ++i) {
    const Clash& c = m.clash[i];
    add(c.score > .4 ? 1 : 2, m.tracks[(size_t)c.a].name + " and " + m.tracks[(size_t)c.b].name + " fight in the " + kZone[c.zone].name + " (" + fmtHz(kZone[c.zone].lo) + " to " + fmtHz(kZone[c.zone].hi) + ").",
        "Both have their weight there at about the same level, so one hides the other.", "eq");
  }
  if (const double plr = m.bus.peak - m.bus.lufs; plr < 8 && !m.bus.silent())
    add(1, "The mix is already dense before the master: peak to loudness is " + fmtNum(plr) + " dB.", "Under about 8 dB a limiter has no transients left to work with.", "ear");
  std::stable_sort(N.begin(), N.end(), [](const Note& a, const Note& b) { return a.level < b.level; });
  return N;
}

std::string levels(const MixHeard& m) {
  std::string s = "I listened to " + m.where + ". The mix peaks at " + fmtDb(m.bus.peak) + " dBFS at " + fmtNum(m.bus.lufs) + " LUFS, peak to loudness " + fmtNum(m.bus.peak - m.bus.lufs) + " dB";
  if (std::fabs(m.out.lufs - m.bus.lufs) > .05 || std::fabs(m.out.peak - m.bus.peak) > .05) s += "; after the master effects " + fmtDb(m.out.peak) + " dBFS at " + fmtNum(m.out.lufs) + " LUFS";
  return s + ".";
}

std::string report(const MixHeard& m, const std::string& focus, bool teach) {
  std::string out = levels(m);
  bool gain = false, eq = false, bal = false, width = false;
  int n = 0;
  for (auto& f : notesOn(m)) {
    if (!focus.empty() && f.fix != focus) continue;
    if (++n > 9) break;
    out += "\n• " + f.text + (teach ? " " + f.why : "");
    gain = gain || f.fix == "gain";
    eq = eq || f.fix == "eq";
    bal = bal || f.fix == "balance";
    width = width || f.fix == "width";
  }
  if (!n) out += focus == "gain" ? "\nThe levels are fine: there is headroom and no track is hot." : focus == "eq" ? "\nNo two sounds fight for the same space." : "\nNo problems: the levels have headroom and nothing fights for the same space.";
  std::vector<std::string> say;
  if (gain) say.push_back("“Fix gain staging”");
  if (eq) say.push_back("“Make room with EQ”");
  if (bal) say.push_back("“Balance the mix”");
  if (width) say.push_back("“Stage the stereo width”");
  if (!say.empty()) out += "\nSay " + joinText(say, " or ") + " and I do it in one undo step.";
  return out;
}

Json asJson(const MixHeard& m) {
  auto n1 = [](double v) { return r1(v); };
  Json j = Json::object(), mix = Json::object(), out = Json::object(), tr = Json::array(), cl = Json::array(), fi = Json::array();
  j.set("heard", m.where);
  mix.set("peak_dbfs", n1(m.bus.peak)).set("lufs", n1(m.bus.lufs)).set("mono_change_db", n1(m.bus.drop));
  out.set("peak_dbfs", n1(m.out.peak)).set("lufs", n1(m.out.lufs));
  for (auto& t : m.tracks) {
    Json q = Json::object(), b = Json::object();
    for (int z = 0; z < kZones; ++z) b.set(kZone[z].name, n1(t.band[z]));
    q.set("id", t.id).set("name", t.name).set("role", t.role).set("peak_dbfs", n1(t.peak)).set("lufs", n1(t.lufs)).set("loudest_moments_lufs", n1(t.mom));
    q.set("crest_db", n1(t.crest)).set("low_hz", std::round(t.low)).set("centroid_hz", std::round(t.cent)).set("mono_change_db", n1(t.drop)).set("bands_db", b);
    tr.push(q);
  }
  for (auto& c : m.clash) {
    Json q = Json::object();
    q.set("a", m.tracks[(size_t)c.a].name).set("b", m.tracks[(size_t)c.b].name).set("band", kZone[c.zone].name).set("level_gap_db", n1(c.gap)).set("score", std::round(c.score * 100) / 100);
    cl.push(q);
  }
  for (auto& f : notesOn(m)) fi.push(f.text);
  j.set("mix", mix).set("after_master_effects", out).set("tracks", tr).set("clashes", cl).set("findings", fi);
  return j;
}

std::string check(Studio& S, const std::string& focus, bool json = false) {
  return S.listen("Listening to the mix…", [&S, focus, json, teach = S.teaching()](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    if (m->tracks.empty()) return saying(kSilent);
    const std::string t = json ? asJson(*m).dump() : report(*m, focus, teach);
    return [&S, t, m] { S.ai.lastMixReport = t; return t; };
  });
}

// ---------------------------------------------------------------------------------------------------- levels
// devices that react to how loud their input is
bool reactsToLevel(const Value& chain) {
  for (auto& f : listOf(chain))
    if (fxOn(f) && rx(textOf(f.get("type")), "^(comp|glue|dbus|limit|clip|sat|drive|gate|mband|ott|trans|crush|deess)$")) return true;
  return false;
}

// one Gain change for every track that makes sound, also the ones that rest in the bars heard: the balance stays
struct Staged { double by = 0; int n = 0; std::string text; };
Staged stage(Edit& e, double busPeak, double hottest, const std::string& hotName, double target) {
  Staged s;
  const double want = target - busPeak;
  s.by = r1(std::clamp(std::min(want, -3 - hottest), -24., 24.));  // no track ends up over -3
  if (std::fabs(s.by) < .5) { s.by = 0; return s; }
  for (size_t i = 0; i < e.tracks.size(); ++i)
    if (e.kind((int)i) != "group" && e.kind((int)i) != "return") { addGain(e, (int)i, s.by); ++s.n; }
  s.text = "Gain " + fmtDb(s.by) + " dB on all " + std::to_string(s.n) + " tracks brings the mix peak from " + fmtDb(busPeak) + " to about " + fmtDb(busPeak + s.by) + " dBFS. The balance and the faders stay.";
  if (s.by < want - .05) s.text += " I stopped short of " + fmtNum(target) + " because " + hotName + " alone peaks at " + fmtDb(hottest) + " dBFS.";
  std::vector<std::string> dyn;
  for (size_t i = 0; i < e.tracks.size(); ++i)
    if ((e.kind((int)i) == "group" || e.kind((int)i) == "return") && reactsToLevel(e.tracks[i].get("fx"))) dyn.push_back(e.name((int)i));
  if (reactsToLevel(e.top("mfx"))) dyn.push_back("the master");
  if (dyn.size() > 4) dyn.resize(4);
  if (!dyn.empty()) s.text += " The dynamics on " + joinText(dyn) + " now get " + fmtNum(std::fabs(s.by)) + " dB " + (s.by < 0 ? "less" : "more") + ": check their thresholds.";
  return s;
}
const char* kStageWhy = "Gain sits after each track's devices, so their sound does not change, and the same move on every track keeps the balance while the master chain gets its room.";

std::string gainStage(Studio& S, double target) {
  return S.listen("Listening to the levels…", [&S, target](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    if (m->tracks.empty()) return saying(kSilent);
    const Heard& hot = *std::max_element(m->tracks.begin(), m->tracks.end(), [](const Heard& a, const Heard& b) { return a.peak < b.peak; });
    Edit e(ear.song);
    const Staged s = stage(e, m->bus.peak, hot.peak, hot.name, target);
    if (s.by == 0) return saying("Gain staging is fine: the mix peaks at " + fmtDb(m->bus.peak) + " dBFS in " + m->where + ", near the " + fmtNum(target) + " dBFS target.");
    return [&S, s, was = ear.song, now = e.build()] {
      S.apply(was, now, "Gain staging");
      S.did("Gain " + fmtDb(s.by) + " dB on every track", kStageWhy);
      return s.text + S.why();
    };
  });
}

// how loud each part's loudest moments sit against the anchor (LU): a song around its voice, or a track around its kick
double place(const std::string& r, bool voice) {
  struct P { const char* role; double club, song; };
  static const P all[] = {{"kick", 0, -1}, {"drums", 0, -1}, {"snare", -2, -2}, {"bass", -2, -3}, {"sub", -2, -3}, {"vocal", -3, 0}, {"lead", -5, -6}, {"chords", -8, -9},
                          {"keys", -8, -9}, {"pluck", -8, -9}, {"synth", -8, -9}, {"other", -9, -10}, {"hats", -9, -10}, {"pad", -11, -12}, {"perc", -11, -12}, {"fx", -14, -14}};
  for (auto& p : all) if (r == p.role) return voice ? p.song : p.club;
  return -9;
}

std::string balance(Studio& S, const std::string& q) {
  return S.listen("Listening to every track…", [&S, q](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    if (m->tracks.empty()) return saying(kSilent);
    auto first = [&](const char* role) -> const Heard* {
      for (auto& t : m->tracks) if (t.role == role) return &t;
      return nullptr;
    };
    const Heard* voc = first("vocal");
    const bool voice = voc && !rx(q, "\\b(club|house|techno|kick)\\b");
    const Heard* anchor = voice ? voc : nullptr;
    for (const char* r : {"kick", "drums", "bass", "sub"}) if (!anchor) anchor = first(r);
    if (!anchor) anchor = &*std::max_element(m->tracks.begin(), m->tracks.end(), [](const Heard& a, const Heard& b) { return a.mom < b.mom; });
    const double ref = anchor->mom - place(anchor->role, voice);
    Edit e(ear.song);
    std::vector<std::string> did, stopped;
    std::vector<std::pair<std::string, std::string>> whys;
    double hottest = -120;
    std::string hotName;
    for (auto& t : m->tracks) {
      double real = 0;
      const double want = ref + place(t.role, voice) - t.mom;
      if (&t != anchor && std::fabs(want) >= 1.5) {
        real = addFader(e, e.track(t.id), std::clamp(want, -6., 6.));
        if (std::fabs(real) >= .3) {
          did.push_back(t.name + " " + fmtDb(real) + " dB");
          if (std::fabs(want - real) > .5) stopped.push_back(t.name + " (" + fmtDb(want) + " wanted)");
          whys.push_back({t.name + " fader " + fmtDb(real) + " dB", "Every part is set against " + anchor->name + " by its loudest moments, so short hits and held notes compare fairly."});
        }
      }
      if (t.peak + real > hottest) { hottest = t.peak + real; hotName = t.name; }
    }
    const std::string kind = voice ? "vocal-led" : "kick-led";
    if (did.empty()) return saying("The balance is within 1.5 dB of a " + kind + " mix around " + anchor->name + ", so I left the faders alone.");
    ear.say("Listening to the new balance…");
    const Heard now = ear.bus(e.build(), {m->from, m->to, m->where});
    if (ear.off()) return nullptr;
    const Staged s = stage(e, now.peak, hottest, hotName, -6);
    std::string text = "Rough balance around " + anchor->name + " (" + kind + ", at most 6 dB per fader): " + joinText(did) + ".";
    if (!stopped.empty()) { if (stopped.size() > 3) stopped.resize(3); text += " Stopped at the limit on " + joinText(stopped) + ": judge those by ear."; }
    if (s.by != 0) text += " " + s.text;
    return [&S, text, whys, staged = s.by != 0, was = ear.song, done = e.build()] {
      S.apply(was, done, "Balance the mix");
      for (auto& [w, y] : whys) S.did(w, y);
      if (staged) S.did("Gain on every track", kStageWhy);
      return text + S.why();
    };
  });
}

// ---------------------------------------------------------------------------------------------------- room with EQ
bool sub808(const std::string& q) { return rx(q, "trap|drill|hip|dubstep|808|phonk|reggaeton|\\brap\\b"); }

std::string carve(Studio& S, const std::string& q) {
  return S.listen("Listening to every track…", [&S, q](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    if (m->tracks.empty()) return saying(kSilent);
    bool bassFirst = sub808(q);
    for (auto& t : m->tracks) bassFirst = bassFirst || rx(lowerText(t.name), "808");
    Edit e(ear.song);
    std::vector<std::pair<std::string, std::string>> did;
    std::set<std::string> cut;
    // low cuts where a sound has little of its own down there
    for (auto& t : m->tracks) {
      const double hz = livesLow(t.role, t.name) ? 0 : lowCutFor(t.role);
      if (hz <= 0) continue;
      const double top = *std::max_element(t.band, t.band + kZones), below = std::max(t.band[0], t.band[1]) - top;
      if (t.low < hz * .8 && below > -6 && t.lowShare <= .15 && t.role != "hats") continue;  // it plays real notes there
      cut.insert(t.id);
      if (lowCut(e, e.track(t.id), hz)) did.push_back({t.name + ": low cut at " + fmtHz(hz), "What is not kick or bass does not need the lows; without them the low end is clear."});
    }
    // under the lowest note of the low sounds
    for (auto& t : m->tracks) {
      if (!isLow(t.role) || t.role == "drums") continue;
      const double hz = std::clamp(std::round((t.low > 0 ? t.low : 50) * .5), 20., t.role == "kick" ? 28. : 24.);
      if (lowCut(e, e.track(t.id), hz, 12))
        did.push_back({t.name + ": gentle cut under " + fmtHz(hz), "Nobody hears what is under 25 Hz, but it takes headroom. The cut is an octave under the " + fmtHz(t.low) + " note, so its weight stays."});
    }
    // the pairs that hide each other
    for (size_t i = 0; i < m->clash.size() && i < 6; ++i) {
      const Clash& c = m->clash[i];
      const Heard *keep = &m->tracks[(size_t)c.a], *yield = &m->tracks[(size_t)c.b];
      const bool low = c.zone <= 1;
      auto drum = [](const Heard* h) { return h->role == "kick" || h->role == "drums"; };
      auto bass = [](const Heard* h) { return h->role == "bass" || h->role == "sub"; };
      if (low && ((drum(keep) && bass(yield)) || (bass(keep) && drum(yield)))) { if (drum(keep) == bassFirst) std::swap(keep, yield); }
      else if (priorityOf(yield->role) > priorityOf(keep->role)) std::swap(keep, yield);
      const Zone& z = kZone[c.zone];
      if (cut.count(yield->id) && z.hi <= lowCutFor(yield->role)) continue;  // the low cut made the room
      auto inside = [&](double v, double def) { return v >= z.lo && v <= z.hi ? v : def; };
      const double hard = std::min(1., c.score / .45);
      double hz, g, Q;
      if (low) { hz = std::clamp(keep->low > 0 ? keep->low : 58, 35., 110.); g = -half(3 + 2 * hard); Q = 2; }
      else if (c.zone <= 3) { hz = inside(yield->top[c.zone], c.zone == 2 ? 200 : 320); g = -half(2 + 1.5 * hard); Q = 1.4; }
      else { hz = std::clamp(inside(keep->top[c.zone], std::sqrt(z.lo * z.hi)), 800., 5000.); g = -half(1.5 + 1.5 * hard); Q = 1.2; }
      g = bell(e, e.track(yield->id), hz, std::max(g, -6.), Q);
      did.push_back({yield->name + ": " + fmtDb(g) + " dB at " + fmtHz(hz), keep->name + " keeps the " + z.name + ", so " + yield->name + " steps back a little exactly there."});
    }
    // reverbs and delays: only the middle is needed
    for (size_t i = 0; i < e.tracks.size(); ++i) {
      if (e.kind((int)i) != "return") continue;
      bool space = false;
      for (auto& f : listOf(e.tracks[i].get("fx"))) space = space || rx(textOf(f.get("type")), "reverb|hall|conv|delay|etape");
      if (!space || !lowCut(e, (int)i, 250)) continue;
      e.setBand((int)i, marked(e, (int)i, "eq", "eq"), 6, {{"t", vStr("lowpass")}, {"f", vNum(10000)}, {"on", vBool(true)}});
      did.push_back({e.name((int)i) + ": low cut 250 Hz, high cut 10 kHz", "The lows and highs of a reverb smear the mix; space is heard in the middle."});
    }
    if (did.empty()) return saying("I found no clash that is worth an EQ move.");
    std::vector<std::string> names;
    for (size_t i = 0; i < did.size() && i < 10; ++i) names.push_back(did[i].first);
    const std::string text = "Made room with " + std::to_string(did.size()) + " EQ move" + (did.size() == 1 ? "" : "s") + " (a Pro EQ on each track): " + joinText(names, "; ") + (did.size() > names.size() ? "; and more" : "") +
                             ". For a dip that only works while the other sound plays, say “sidechain the bass to the kick with a dynamic EQ”.";
    return [&S, text, did, was = ear.song, done = e.build()] {
      S.apply(was, done, "Make room with EQ");
      for (auto& [w, y] : did) S.did(w, y);
      return text + S.why();
    };
  });
}

// ---------------------------------------------------------------------------------------------------- mastering
struct Style { const char *name, *words; double lufs, tp; int weight; };  // weight 0 light, 1 medium, 2 heavy
const Style kStyles[] = {{"streaming", "stream|spotify|youtube|apple|tidal|soundcloud|deezer", -14, -1, 1},
                         {"hip-hop", "hip.?hop|trap|drill|\\brap\\b|phonk|boom.?bap", -8, -1, 2},
                         {"drum and bass", "dnb|drum.?(and|&|n).?bass|jungle|dubstep|bass music|neuro", -7, -.3, 2},
                         {"psytrance", "psy", -7, -1, 2},
                         {"house", "house|techno|\\bedm\\b|trance|club|garage|disco|electro|hardstyle|big room", -8, -.3, 2},
                         {"rock", "rock|metal|punk|grunge", -9, -1, 1},
                         {"r&b", "r&b|\\brnb\\b|soul", -10, -1, 1},
                         {"lo-fi", "lo.?fi|chill|lounge", -12, -1, 1},
                         {"reggaeton", "reggaeton|dembow|afro|amapiano|dancehall", -8, -1, 2},
                         {"jazz", "jazz|acoustic|folk|singer|blues|country", -16, -1, 0},
                         {"cinematic", "classical|orchestr|cinematic|film|score|ambient", -18, -1, 0},
                         {"pop", "\\bpop\\b", -9, -1, 1}};
const Style& styleFor(const std::string& q, double bpm) {
  for (auto& s : kStyles) if (rx(q, s.words)) return s;
  return bpm >= 160 ? kStyles[2] : bpm >= 118 && bpm <= 150 ? kStyles[4] : bpm < 100 ? kStyles[1] : kStyles[11];
}

struct Goal { std::string q; double lufs = 0, tp = 1; };  // 0 and 1 = by the style
std::string master(Studio& S, const Goal& goal) {
  const Style& G = styleFor(goal.q, S.bpm());
  const double target = std::clamp(goal.lufs < 0 ? goal.lufs : G.lufs, -24., -5.), tp = std::clamp(goal.tp <= 0 ? goal.tp : G.tp, -3., 0.);
  return S.listen("Listening to the mix…", [&S, &G, target, tp](Ear& ear) -> Then {
    const Ear::Span w = ear.busiest(16);
    const Heard mix = ear.bus(ear.song, w);
    if (ear.off()) return nullptr;
    if (mix.silent()) return saying(kSilent);
    // its own older chain goes; limiters, clippers and loudness devices that were there are switched off, the rest stays
    Edit e(ear.song);
    std::vector<std::string> off;
    {
      std::vector<Value> fx;
      for (auto& f : listOf(e.top("mfx"))) {
        if (textOf(f.get("ax")) == "master") continue;
        const std::string ty = textOf(f.get("type"));
        if (fxOn(f) && rx(ty, "^(limit|clip|loud)$")) {
          fx.push_back(fm::objWith(f, fm::key("on"), vBool(false)));
          const dev::DeviceDef* d = dev::Catalog::get().fx(ty);
          off.push_back(d ? d->name : ty);
        } else fx.push_back(f);
      }
      e.setTop("mfx", fm::makeArr(std::move(fx)));
    }
    // the loudest eight bars of what I heard
    Ear::Span at = w;
    if (w.to - w.from > 32) {
      double best = -999;
      for (double b = w.from; b + 32 <= w.to + 1e-6; b += 32) {
        const Heard h = ear.bus(ear.song, {b, b + 32, ""});
        if (ear.off()) return nullptr;
        if (h.lufs > best) { best = h.lufs; at.from = b; }
      }
      at.to = at.from + 32;
    }
    Audio sounds;
    auto hearIt = [&](const std::string& what) {
      ear.say("Mastering… " + what);
      sounds = ear.render(e.build(), {}, at.from, at.to, true);
      return hear(sounds);
    };
    std::vector<std::string> chain;
    auto put = [&](const char* type, const Params& p) {
      const std::string id = e.addFx(-1, type, "", p);
      e.editFx(-1, id, [](Value& f) { f = fm::objWith(f, fm::key("ax"), vStr("master")); });
      chain.push_back(dev::Catalog::get().fx(type)->name);
      return id;
    };
    const Heard before = hearIt("the mix as it is");
    if (ear.off()) return nullptr;
    // tone: against a line that falls 4.5 dB per octave through the presence, half the difference, 2 dB at most
    double line[kZones];
    for (int z = 0; z < kZones; ++z) line[z] = mix.den[z] - (mix.den[5] - 4.5 * std::log2(std::sqrt(kZone[z].lo * kZone[z].hi / (kZone[5].lo * kZone[5].hi))));
    const double lows = (line[0] + line[1]) / 2, highs = (line[7] + line[8]) / 2, mud = line[3] - (line[2] + line[4]) / 2, lowGoal = G.weight == 2 ? 3 : G.weight == 0 ? -2 : 0;
    double ls = r1(std::clamp((lowGoal - lows) / 2, -2., 2.)), hs = r1(std::clamp(-highs / 2, -2., 2.));
    if (std::fabs(ls) < .5) ls = 0;
    if (std::fabs(hs) < .5) hs = 0;
    const std::string eq = put("eq", {});
    e.setBand(-1, eq, 0, {{"on", vBool(true)}, {"f", vNum(24)}, {"sl", vNum(12)}});
    e.setBand(-1, eq, 1, {{"g", vNum(ls)}});
    e.setBand(-1, eq, 5, {{"g", vNum(hs)}});
    if (mud > 3) e.setBand(-1, eq, 2, {{"f", vNum(300)}, {"g", vNum(-1.5)}, {"q", vNum(1)}});
    // every stage plays as loud as what goes into it, so switching it off compares its tone and not its volume
    const double loud = before.lufs;
    Heard now = hearIt("tone");
    auto level = [&](const std::string& id, const char* key, double lo, double hi) {
      const double d = r1(std::clamp(loud - now.lufs + fxNum(e, -1, id, key), lo, hi)), was = fxNum(e, -1, id, key);
      e.setParam(-1, id, key, vNum(d));
      shift(now, d - was);
    };
    level(eq, "out", -6, 6);
    // glue: 2:1 and slow, one or two dB on the loud parts
    const double thr = std::round(std::clamp(now.loud - 3, -40., -4.));
    const std::string glue = put("glue", {{"thr", vNum(thr)}, {"makeup", vNum(0)}, {"range", vNum(6)}, {"hpf", vNum(60)}, {"mix", vNum(100)}, {"ratio", vStr("2")}, {"att", vStr("30")}, {"rel", vStr("auto")}, {"clip", vBool(false)}});
    now = hearIt("glue");
    level(glue, "makeup", 0, 6);
    if (G.weight == 2) {  // density for the loud styles: the drive that takes about 1 dB off peak to loudness
      const double plr = now.peak - now.lufs;
      double k = 1;
      const std::string sat = put("sat", {{"d1", vNum(4)}, {"d2", vNum(8)}, {"d3", vNum(8)}, {"mix", vNum(40)}, {"out", vNum(0)}});
      now = hearIt("saturation");
      if (const double loss = plr - (now.peak - now.lufs); loss > 1.8 || loss < .4) {
        k = loss > 1.8 ? .5 : 1.6;
        e.setParam(-1, sat, "d1", vNum(std::round(4 * k)));
        e.setParam(-1, sat, "d2", vNum(std::round(8 * k)));
        e.setParam(-1, sat, "d3", vNum(std::round(8 * k)));
        now = hearIt("saturation, second try");
      }
      level(sat, "out", -24, 6);
    }
    put("imager", {{"x1", vNum(120)}, {"w1", vNum(0)}, {"w2", vNum(100)}, {"w3", vNum(105)}, {"w4", vNum(110)}});
    now = hearIt("width");
    if (ear.off()) return nullptr;
    double g = std::clamp(target - now.lufs, -12., 24.);
    // a clipper only when the peaks would end up far over the ceiling: it rounds the tallest ones first
    if (const double over = now.peak + g - tp; over > 6)
      put("clip", {{"gain", vNum(0)}, {"ceil", vNum(r1(std::clamp(now.peak - std::min(3., over - 4), -24., -.5)))}, {"mix", vNum(100)}, {"out", vNum(0)}});
    const std::string lim = put("limit", {{"ceil", vNum(tp)}, {"rel", vNum(120)}, {"look", vNum(3)}, {"tp", vBool(true)}, {"out", vNum(0)}, {"gain", vNum(0)}});
    put("measure", {{"tgt", vStr("custom")}, {"tlufs", vNum(target)}, {"ttp", vNum(tp)}});
    Heard fin;
    for (int pass = 0; pass < 5 && !ear.off(); ++pass) {
      e.setParam(-1, lim, "gain", vNum(r1(std::max(0., g))));
      e.setParam(-1, lim, "out", vNum(r1(std::min(0., g))));
      fin = hearIt("limiter " + fmtDb(g) + " dB");
      const double d = target - fin.lufs;
      if (std::fabs(d) <= .3 || (pass && d > 0 && g >= 24)) break;
      if (pass < 4) g = std::clamp(g + d * (pass && d > 0 ? 1.25 : 1), -12., 24.);
    }
    if (ear.off()) return nullptr;
    // the peaks between the samples: the ceiling comes down by what still gets over it
    if (sounds.frames()) {
      files::Pcm p;
      p.sr = sounds.sr;
      p.L = sounds.ch[0];
      if (sounds.ch.size() > 1) p.R = sounds.ch[1];
      if (const double over = files::measure(p).truePeak - tp; over > .05) {
        e.setParam(-1, lim, "ceil", vNum(std::floor((tp - over) * 10) / 10));
        fin = hearIt("true peak");
        if (ear.off()) return nullptr;
      }
    }
    g = r1(g);
    const double limited = std::max(0., now.lufs + g - fin.lufs), plr = fin.peak - fin.lufs, added = r1(fin.lufs - before.lufs);
    e.editFx(-1, lim, [&](Value& f) { f = fm::objWith(f, fm::key("axGain"), vNum(added)); });
    std::string text = std::string("Mastered for ") + G.name + ": " + fmtNum(fin.lufs) + " LUFS on the loudest 8 bars (target " + fmtNum(target) + "), ceiling " + fmtNum(tp) + " dBTP. The limiter takes off about " + fmtNum(limited) + " dB, peak to loudness is " +
                       fmtNum(plr) + " dB. On the master: " + joinText(chain) + "; each one is level-matched.";
    if (!off.empty()) text += " I switched off your " + joinText(off) + ".";
    if (std::fabs(target - fin.lufs) > .5) text += " It landed " + fmtNum(std::fabs(target - fin.lufs)) + " LU " + (fin.lufs < target ? "under the target: the mix needs more level or density first." : "over the target: the mix is louder than the limiter can turn down.");
    if (limited > 4) text += " That is a lot of limiting: a target 2 dB lower keeps more punch.";
    if (target > -14) text += " Streaming services turn it down by about " + fmtNum(target + 14) + " dB.";
    text += " Say “level match the master” to compare it with the mix at the same loudness.";
    std::vector<std::pair<std::string, std::string>> whys = {
        {"Master chain: " + joinText(chain), "The usual order: correct the tone, hold it together with gentle 2:1 compression, keep the lows in the middle, then let the limiter raise the loudness without going over the ceiling."}};
    if (ls != 0 || hs != 0 || mud > 3)
      whys.push_back({"Tone: lows " + fmtDb(ls) + " dB, highs " + fmtDb(hs) + " dB" + (mud > 3 ? ", -1.5 dB at 300 Hz" : ""), "Against a typical balance the mix had " + fmtDb(lows - lowGoal) + " dB in the lows and " + fmtDb(highs) + " dB in the highs; half of that is corrected, 2 dB at most."});
    return [&S, text, whys, was = ear.song, done = e.build()] {
      S.apply(was, done, "Master");
      for (auto& [a, b] : whys) S.did(a, b);
      return text + S.why();
    };
  });
}

// the master as loud as the mix was, to judge its tone and punch; and back
std::string levelMatch(Studio& S, bool on) {
  if (!S.song()) return "Open a song first.";
  Edit e(S.song()->value());
  const std::string lim = marked(e, -1, "limit", "master");
  const Value f = fxOf(e, -1, lim), was = f.get("axOut");
  if (lim.empty()) return "There is no master chain of mine to compare yet. Say “master it” first.";
  const double out = fxNum(e, -1, lim, "out");
  if (!on) {
    if (was.isNull()) return "The master already plays at full loudness.";
    e.setParam(-1, lim, "out", was);
    e.editFx(-1, lim, [](Value& x) { x = fm::objWithout(x, fm::key("axOut")); });
    S.commit(e.build(), "Master at full loudness");
    return "The master is back at full loudness.";
  }
  if (!was.isNull()) return "The master is level-matched already. Say “master at full loudness” to end it.";
  if (numOf(f.get("axGain")) < .1) return "Mastering added no loudness here, so the master plays as loud as the mix already. Switch its effects off and on to compare.";
  const double added = numOf(f.get("axGain")), to = r1(std::max(-12., out - added));
  e.setParam(-1, lim, "out", vNum(to));
  e.editFx(-1, lim, [&](Value& x) { x = fm::objWith(x, fm::key("axOut"), vNum(out)); });
  S.commit(e.build(), "Level match the master");
  return "The limiter's output is down " + fmtNum(out - to) + " dB, so the master plays as loud as the mix" + (to > out - added + .05 ? " or nearly (its range ends there)" : "") +
         ". Switch the master effects off and on to judge tone and punch. Say “master at full loudness” before you export.";
}

// ---------------------------------------------------------------------------------------------------- sentences
std::string rule(Studio& S, const std::string& text) {
  const std::string s = rxErase(trimText(lowerText(text)), "^please\\s+|[.!]+$");
  const bool ask = isQuestion(s), can = S.song() && S.ai.bridge.listen;
  RxGroups m;
  // checks: the one thing a question may start, when it is about this song's mix
  if (can) {
    if (rx(s, "^gain.?staging\\??$|\\b(check|are|is) (my |the )?(levels?|gain.?staging|headroom)\\b")) return check(S, "gain");
    if (rx(s, "\\bwhat clash(es)?\\b|\\bany clashes\\b|\\bwhat(('| i)?s)? (fight|mask)|\\bcheck (for )?(clashes|masking)")) return check(S, "eq");
    const bool mixy = rx(s, "\\bmix\\b|\\blevels?\\b|\\bheadroom|\\bclip(ping)?\\b");
    if (rx(s, "\\b(check|analy[sz]e|listen to|review|how is|how's|hows|what('s| is|s) wrong|problems?)\\b") && (mixy || rx(s, "\\b(song|track|master)\\b")) && !rx(s, "drum|chord|melod|mono|width|export|vocal|energy|arrange|phase|fix") &&
        (!ask || rx(s, "\\b(my|the|this) (mix|song|track|master)\\b")))
      return check(S, "");
  }
  if (ask || !S.song()) return "";
  if (rx(s, "^level.?match(ed)?( the master| it)?$|^(compare|listen) at (equal|the same) loudness$|^(equal|same) loudness$")) return levelMatch(S, true);
  if (rx(s, "^full loudness$|^level.?match(ed)? off$|^stop level.?match(ing)?$|^master (at )?full( loudness)?$")) return levelMatch(S, false);
  if (rx(s, "\\b(fix|set|do|correct|sort out)\\b.*\\b(gain.?stag|levels|gain\\b|headroom|clipping)|\\bmore headroom\\b|\\bstop (it |the )?clipping\\b|\\bnormali[sz]e (the )?(tracks|levels)")) {
    const double t = rx(s, "(-\\d+(\\.\\d+)?) ?db", m) ? std::clamp(std::atof(m[1].c_str()), -12., -1.) : -6;
    return gainStage(S, t);
  }
  if (rx(s, "\\b(balance|rough mix|static mix) (my |the |this )?(mix|tracks|levels|song|volumes)\\b|^(balance (it|everything)|rough mix|static mix)\\b|\\b(make|give me|do) a (rough|static) mix\\b")) return balance(S, s);
  if (rx(s, "\\b(carve|eq space|unmask|make (some )?room|clean up the (mix|low|mud)|separate the (tracks|sounds)|(fix|remove|less|clear) (the )?(mud|clash|masking))") && !rx(s, "drum|chord|arrang|reverb|\\ba room\\b")) return carve(S, s);
  if (rx(s, "^master(ing)?( it| this)?$|^master (it |this |the (song|mix|track) |my (song|mix|track) )?(for|to|at) |\\bmaster (it|this|that|(the|my) (song|track|mix|tune|beat))\\b|\\bmastering chain\\b|\\b(do|run|make|apply|put|add|give|need|want)\\b.*\\b(a|the) master(ing)?$") &&
      !rx(s, "\\bmaster (volume|fader|track|channel|bus|meter|section)\\b|\\breference\\b")) {
    Goal g;
    g.q = s;
    if (rx(s, "(-\\d+(\\.\\d+)?)( ?(lufs|lu|db))?\\b", m)) g.lufs = std::atof(m[1].c_str());
    return master(S, g);
  }
  if (S.lastSkill == "listen" && rx(s, "^(master (it )?)?(more dynamic|less loud|softer)$")) { Edit e(S.song()->value()); return master(S, {s, std::clamp(fxNum(e, -1, marked(e, -1, "measure", "master"), "tlufs", -10) - 2, -24., -5.), 1}); }
  if (S.lastSkill == "listen" && rx(s, "^(master (it )?)?louder$")) { Edit e(S.song()->value()); if (!marked(e, -1, "measure", "master").empty()) return master(S, {s, std::clamp(fxNum(e, -1, marked(e, -1, "measure", "master"), "tlufs", -10) + 1.5, -24., -5.), 1}); }
  // the selected track, a little
  if (rx(s, "^(make (it|this|this track) )?(a (bit|little) )?(louder|quieter)$")) {
    const int t = S.selectedTrack();
    if (t < 0) return "Select a track first, or name one: for example “Turn the bass down 2 dB”.";
    Edit e(S.song()->value());
    const double d = addFader(e, t, rx(s, "louder") ? 1.6 : -2);
    if (std::fabs(d) < .05) return e.name(t) + " is at the top of its fader already.";
    S.commit(e.build(), e.name(t) + " volume");
    return e.name(t) + " " + fmtDb(d) + " dB.";
  }
  return "";
}

}  // namespace

std::string masterTo(Studio& st, double lufs, double tp) { return master(st, {"", lufs, tp}); }

void addListenSkills(Studio& st) {
  Studio* S = &st;
  Skill s;
  s.id = "listen";
  s.title = "Levels, EQ space and mastering";
  s.menu = {{"Mix", "Levels and space", "Fix gain staging"}, {"Mix", "Levels and space", "Balance the mix"}, {"Mix", "Levels and space", "Balance the mix around the kick"}, {"Mix", "Levels and space", "Make room with EQ"},
            {"Mix", "Levels and space", "Make room with EQ for trap"},
            {"Mix", "Levels and space", "Louder"}, {"Mix", "Levels and space", "Quieter"},
            {"Mix", "Master", "Master it"}, {"Mix", "Master", "Master it for streaming"}, {"Mix", "Master", "Master it for the club"}, {"Mix", "Master", "Master it for hip-hop"}, {"Mix", "Master", "Master it for pop"},
            {"Mix", "Master", "Master it for lo-fi"}, {"Mix", "Master", "Master it for cinematic"}, {"Mix", "Master", "Level match the master"}, {"Mix", "Master", "Master at full loudness"}};
  s.local = [S](const std::string& t) { return rule(*S, t); };
  s.sys = [] {
    return std::string("Listening: check_mix renders the busiest 16 bars (or the loop) track by track and measures them; it only runs when the user asks and only while the song is stopped. fix_gain_staging, balance_mix, make_eq_room "
                       "and master_song listen first, change the song in one undo step and say what they measured. Never guess levels: measure or say you did not.");
  };
  s.tools = {{"check_mix", "Listen to the mix: per track peak, LUFS, crest, lowest note, nine bands, mono loss; the mix before and after the master effects; clashes and findings. Only when the user asks.", toolSchema({}),
              [S](const Json&) { return check(*S, "", true); }},
             {"fix_gain_staging", "The same Gain change on every track so the mix peaks at a target before the master effects. Balance and faders stay.", toolSchema({{"target_peak_db", "number", "-12..-1, default -6"}}),
              [S](const Json& in) { return gainStage(*S, std::clamp(in.getNum("target_peak_db", -6), -12., -1.)); }},
             {"balance_mix", "A rough balance with the faders (at most 6 dB each), measured on each part's loudest moments, around the vocal or the kick, then gain staging.", toolSchema({{"around", "string", "vocal | kick; default by what the song has"}}),
              [S](const Json& in) { return balance(*S, in.get("around") == "kick" ? "kick" : ""); }},
             {"make_eq_room", "Low cuts by role, a gentle cut under kick and bass, and a dip on the less important of two sounds that hide each other, where the other one has its peak.",
              toolSchema({{"genre", "string", "in trap, hip-hop and dubstep the 808 keeps the sub instead of the kick"}}), [S](const Json& in) { return carve(*S, lowerText(in.get("genre"))); }},
             {"master_song", "Build a measured master chain (tone, glue, saturation for loud genres, mono lows, limiter, meter), every stage level-matched, the limiter set to the loudness target.",
              toolSchema({{"genre", "string", "house, techno, hip-hop, pop, rock, streaming, ..."}, {"target_lufs", "number", "-24..-5"}, {"true_peak", "number", "ceiling, -3..0 dBTP"}}),
              [S](const Json& in) { return master(*S, {lowerText(in.get("genre")), in.getNum("target_lufs", 0), in.getNum("true_peak", 1)}); }},
             {"level_match_master", "Play the master as loud as the unmastered mix, to compare fairly; off = full loudness again.", toolSchema({{"on", "boolean", ""}}, {"on"}), [S](const Json& in) { return levelMatch(*S, argOn(in, "on", true)); }}};
  st.ai.skills.add(std::move(s), true);
}

}  // namespace fn::ai
