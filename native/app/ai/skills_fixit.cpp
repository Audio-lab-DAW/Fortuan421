// Fortuan Native: the assistant's lists (studio.h FixList): what to fix in the mix, what differs from a reference track, and
// where the arrangement's energy sags. Each finding has a number and, where a move exists, "fix 3" makes it as one undo step
// and "undo 3" takes just that one back. The rest is said as advice for the ear.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "ai/ai.h"
#include "ai/ear.h"
#include "ai/moves.h"
#include "ai/rx.h"
#include "ai/studio.h"
#include "devices/catalog.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "scene.h"
#include "song/song.h"

namespace fn::ai {
namespace {

using Then = Studio::Then;
Then saying(const std::string& t) { return [t] { return t; }; }
double half(double v) { return std::round(v * 2) / 2; }
double r1(double v) { return std::round(v * 10) / 10; }
std::string clock(double sec) { const int s = (int)std::lround(sec); return std::to_string(s / 60) + (s % 60 < 10 ? ":0" : ":") + std::to_string(s % 60); }
std::string plural(size_t n, const char* w) { return std::to_string(n) + " " + w + (n == 1 ? "" : "s"); }

struct Items {
  std::vector<FixItem> v, late;  // late = after everything else (loudness)
  void add(int level, std::string text, std::string fix, std::function<void(Edit&)> move, std::string why, bool last = false) { (last ? late : v).push_back({level, std::move(text), std::move(fix), std::move(why), std::move(move), {}, {}, {}, {}}); }
  std::vector<FixItem> sorted() {
    auto by = [](const FixItem& a, const FixItem& b) { return a.level < b.level; };
    std::stable_sort(v.begin(), v.end(), by);
    std::stable_sort(late.begin(), late.end(), by);
    v.insert(v.end(), late.begin(), late.end());
    return std::move(v);
  }
};
std::string listed(const FixList& l) {
  std::string t;
  for (size_t i = 0; i < l.items.size(); ++i) {
    const FixItem& it = l.items[i];
    t += "\n" + std::to_string(i + 1) + ". " + it.text + " " + (it.move || it.run ? "" : "By ear: ") + it.fix;
  }
  return t;
}
const char* kHow = "\nSay “fix 1” or “fix next”, or press a number below. “Undo 1” takes one back, “re-check” listens again.";
Then showing(Studio& S, const std::string& kind, std::vector<FixItem> items, const std::string& head, const std::string& none) {
  auto l = std::make_shared<FixList>();
  l->kind = kind;
  l->items = std::move(items);
  return [&S, l, head, none] {
    S.fixes = l->items.empty() ? nullptr : l;
    if (l->items.empty()) return head + " " + none;
    bool can = false;
    for (auto& it : l->items) can = can || it.move || it.run;
    return head + listed(*l) + (can ? kHow : "");
  };
}

std::string fixOne(Studio& S, size_t n) {
  if (!S.fixes || !S.song()) return "There is no list yet. Say “Fix-it list for my mix” first.";
  if (n < 1 || n > S.fixes->items.size()) return "The list has " + plural(S.fixes->items.size(), "item") + ".";
  FixItem& it = S.fixes->items[n - 1];
  if (S.isDone(it)) return "Item " + std::to_string(n) + " is done already. “Undo " + std::to_string(n) + "” takes it back.";
  if (it.run) return it.run();
  if (!it.move) return "Item " + std::to_string(n) + " is one for your ears: " + it.fix;
  Edit e(S.song()->value());
  it.move(e);
  it.before = S.song()->value();
  S.commit(e.build(), "Fix " + std::to_string(n) + " of the list");
  it.after = it.stamp = S.song()->value();
  S.did(it.fix, it.why);
  size_t open = 0;
  for (auto& x : S.fixes->items) open += (x.move || x.run) && !S.isDone(x);
  return "Done, item " + std::to_string(n) + ": " + it.fix + (open ? " " + std::to_string(open) + " more I can do." : " That was the last one I can do; “re-check” listens again.") + S.why();
}
std::string fixNext(Studio& S) {
  if (S.fixes)
    for (size_t i = 0; i < S.fixes->items.size(); ++i) if ((S.fixes->items[i].move || S.fixes->items[i].run) && !S.isDone(S.fixes->items[i])) return fixOne(S, i + 1);
  return S.fixes ? "Every item that I can do is done. The rest is by ear." : "There is no list yet. Say “Fix-it list for my mix” first.";
}
std::string undoOne(Studio& S, size_t n) {
  if (!S.fixes || !S.song()) return "There is no list yet.";
  if (n < 1 || n > S.fixes->items.size()) return "The list has " + plural(S.fixes->items.size(), "item") + ".";
  FixItem& it = S.fixes->items[n - 1];
  if (!S.isDone(it) || it.after.isNull()) return "Item " + std::to_string(n) + " is not done, so there is nothing to take back.";
  S.commit(mergeChange(it.after, it.before, S.song()->value()), "Take back item " + std::to_string(n));
  it.before = it.after = it.stamp = Value();
  return "Item " + std::to_string(n) + " is taken back. Everything you did since then stays.";
}

// ---- moves the lists share (made on the song as it is when the item is done)
std::function<void(Edit&)> gainMove(const std::string& id, double d) { return [id, d](Edit& e) { if (const int t = e.track(id); t >= 0) addGain(e, t, d); }; }
std::function<void(Edit&)> bellMove(const std::string& id, double hz, double g, double q) {  // "" = the master
  return [id, hz, g, q](Edit& e) { if (const int t = id.empty() ? -1 : e.track(id); id.empty() || t >= 0) bell(e, t, hz, g, q); };
}
std::string masterLimiter(const Value& song) {
  std::string id;
  for (auto& f : listOf(song.get("mfx"))) if (textOf(f.get("type")) == "limit" && fxOn(f)) id = textOf(f.get("id"));
  return id;
}
std::function<void(Edit&)> limiterMove(const std::string& id, double d) {
  return [id, d](Edit& e) {
    const double g = fxNum(e, -1, id, "gain"), now = std::clamp(g + d, 0., 24.);
    e.setParam(-1, id, "gain", vNum(r1(now)));
    if (now != g + d) e.setParam(-1, id, "out", vNum(r1(std::clamp(fxNum(e, -1, id, "out") + g + d - now, -12., 0.))));
  };
}

// ---------------------------------------------------------------------------------------------------- the mix
std::string fixList(Studio& S) {
  return S.listen("Listening to the mix…", [&S](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    if (m->tracks.empty()) return saying("Nothing is playing in the song yet, so there is nothing to list.");
    Items I;
    double off = 0;
    if (m->bus.peak > -3) {
      off = r1(-6 - m->bus.peak);
      I.add(m->bus.peak > -1 ? 0 : 1, "The mix peaks at " + fmtDb(m->bus.peak) + " dBFS before the master effects.", "Gain " + fmtDb(off) + " dB on every track; balance and faders stay.",
            [off](Edit& e) { for (size_t i = 0; i < e.tracks.size(); ++i) if (e.kind((int)i) != "group" && e.kind((int)i) != "return") addGain(e, (int)i, off); },
            "A master chain needs 3 to 6 dB of room over the peaks, and the same move everywhere keeps the balance.");
    }
    if (m->out.peak >= -.05) {
      const double d = -half(std::max(1., m->out.peak + 1.5));
      const std::string lim = masterLimiter(ear.song);
      I.add(0, "The master output clips at " + fmtDb(m->out.peak) + " dBFS.", lim.empty() ? "lower the level into the master by " + fmtNum(-d) + " dB, or say “Master it”." : "Limiter drive " + fmtDb(d) + " dB.",
            lim.empty() ? std::function<void(Edit&)>() : limiterMove(lim, d), "Anything at or over 0 dBFS distorts on every player.");
    }
    std::map<std::string, double> cut;
    double loudest = -70;
    for (auto& t : m->tracks) loudest = std::max(loudest, t.mom);
    for (auto& t : m->tracks) {
      if (const double p = t.peak + off; p > -3) {
        const double d = r1(-6 - p);
        I.add(1, t.name + " peaks at " + fmtDb(t.peak) + " dBFS on its own.", t.name + ": Gain " + fmtDb(d) + " dB.", gainMove(t.id, d), "Drive and compressors behave as designed when a track peaks between -12 and -6 dBFS.");
      }
      if (!livesLow(t.role, t.name) && t.role != "other" && t.lowShare > .15) {
        const double hz = lowCutFor(t.role) > 0 ? lowCutFor(t.role) : 100;
        cut[t.id] = hz;
        I.add(1, t.name + " has " + fmtNum(t.lowShare * 100, 0) + " % of its energy under 60 Hz.", t.name + ": low cut at " + fmtHz(hz) + ".",
              [id = t.id, hz](Edit& e) { if (const int i = e.track(id); i >= 0) lowCut(e, i, hz); }, "Rumble from a sound that is not the kick or the bass eats headroom and blurs the low end.");
      }
      if (const double gap = loudest - t.mom; gap > 25 && t.frac > .2) {
        const double d = half(std::min(6., gap - 18));
        I.add(2, t.name + " sits " + fmtNum(gap) + " LU under the loudest track.", t.name + ": fader " + fmtDb(d) + " dB.",
              [id = t.id, d](Edit& e) { if (const int i = e.track(id); i >= 0) addFader(e, i, d); }, "More than about 25 LU under the loudest track, a part is not heard in the mix.");
      }
      const double punch = t.peak - t.loud;
      if (punch > 0 && (((t.role == "drums" || t.role == "snare") && punch < 6) || (t.role == "kick" && punch < 3.5)))
        I.add(1, t.name + " is squashed: its peaks are " + fmtNum(punch) + " dB over its loud parts.", "ease the compressor or limiter on it, or pick a punchier sample.", nullptr, "Drums under about 6 dB between peak and average lose their punch.");
      if (t.drop < -3) {
        const double w = 60;
        I.add(1, t.name + " loses " + fmtNum(-t.drop) + " dB in mono.", t.name + ": width " + fmtNum(w, 0) + " %.", [id = t.id, w](Edit& e) { if (const int i = e.track(id); i >= 0) e.set(i, "width", vNum(std::min(w, numOf(e.tracks[(size_t)i].get("width"), 100)))); },
              "Its sides cancel when left and right are added, as on a phone or a club system.");
      }
    }
    for (size_t i = 0; i < m->clash.size() && i < 4; ++i) {
      const Clash& c = m->clash[i];
      const Heard &a = m->tracks[(size_t)c.a], &b = m->tracks[(size_t)c.b];
      const int pa = priorityOf(a.role), pb = priorityOf(b.role);
      const bool aYields = pa != pb ? pa < pb : a.lufs <= b.lufs;
      const Heard &yield = aYields ? a : b, &keep = aYields ? b : a;
      const Zone& z = kZone[c.zone];
      if (cut.count(yield.id) && z.hi <= cut[yield.id]) continue;  // the low cut makes that room
      double hz = keep.top[c.zone] >= z.lo && keep.top[c.zone] <= z.hi ? keep.top[c.zone] : std::sqrt(z.lo * z.hi);
      if (z.hi <= 250 && keep.low >= z.lo && keep.low <= z.hi) hz = keep.low;
      const double g = -half(2 + 2 * std::min(1., c.score / .5));
      I.add(c.score > .4 ? 1 : 2, a.name + " and " + b.name + " fight in the " + z.name + " (" + fmtHz(z.lo) + " to " + fmtHz(z.hi) + ").", yield.name + ": " + fmtDb(g) + " dB at " + fmtHz(hz) + "; " + keep.name + " keeps that place.", bellMove(yield.id, hz, g, 1.4),
            "Two sounds at about the same level in one band hide each other, so the one that matters less gives way.");
    }
    if (const double plr = m->bus.peak - m->bus.lufs; plr < 8 && !m->bus.silent())
      I.add(1, "The whole mix is dense: peak to loudness is " + fmtNum(plr) + " dB before the master.", "back off bus compression or saturation until it is over 9 dB.", nullptr, "A limiter needs transients to work with.");
    return showing(S, "fix", I.sorted(), "Fix-it list for " + m->where + ", most urgent first:", "Nothing to fix: the mix peaks at " + fmtDb(m->bus.peak) + " dBFS at " + fmtNum(m->bus.lufs) + " LUFS, and no two sounds hide each other.");
  });
}

// ---------------------------------------------------------------------------------------------------- against a reference
struct Group { const char* name; int a, b; double hz; };  // third octaves from 31 Hz
const Group kGroups[] = {{"sub (31 to 63 Hz)", 0, 3, 45}, {"bass (80 to 125 Hz)", 4, 6, 100}, {"low-mid (160 to 250 Hz)", 7, 9, 200}, {"mud (315 to 500 Hz)", 10, 12, 400}, {"boxy range (630 Hz to 1 kHz)", 13, 15, 800},
                         {"presence (1.25 to 2.5 kHz)", 16, 19, 1800}, {"edge (3 to 5 kHz)", 20, 22, 4000}, {"brilliance (6 to 10 kHz)", 23, 25, 8000}, {"air (12 to 16 kHz)", 26, 27, 13000}};
double toneSum(const Tone& t, int a, int b) { double s = 0; for (int i = a; i <= b; ++i) s += t.mid[i] + t.side[i]; return dbPow(s); }
double sideOver(const Tone& t, int a, int b) { double m = 0, s = 0; for (int i = a; i <= b; ++i) { m += t.mid[i]; s += t.side[i]; } return std::max(-60., dbPow(s) - dbPow(m)); }

// where the loudest `sec` seconds start
size_t loudestFrom(const Audio& a, double sec) {
  const size_t bl = (size_t)(a.sr / 10), n = a.frames() / std::max<size_t>(1, bl), k = (size_t)std::lround(sec * 10);
  if (n <= k || !k) return 0;
  std::vector<double> e(n);
  for (size_t b = 0; b < n; ++b) for (size_t i = b * bl; i < (b + 1) * bl; ++i) e[b] += a.L()[i] * a.L()[i] + a.R()[i] * a.R()[i];
  double s = 0;
  for (size_t b = 0; b < k; ++b) s += e[b];
  double best = s;
  size_t at = 0;
  for (size_t b = k; b < n; ++b) { s += e[b] - e[b - k]; if (s > best) { best = s; at = b - k + 1; } }
  return at * bl;
}

struct Ref { std::string path, name; double lufs = -70; };
Ref refOf(const Studio& S, const std::string& words) {
  Ref r;
  if (S.song())
    for (auto& v : listOf(S.song()->value().get("refs"))) {
      if (textOf(v.get("path")).empty()) continue;
      const std::string nm = textOf(v.get("name"));
      const bool said = nm.size() > 1 && words.find(lowerText(nm)) != std::string::npos;
      if (r.path.empty() || said) r = {textOf(v.get("path")), nm, numOf(v.get("lufs"), -70)};
      if (said) break;
    }
  return r;
}
std::string noRef(Studio& S) {
  S.ai.frame.cmds.run("ref.panel");
  return "Add a reference track in the window that just opened (a WAV or FLAC of a finished song), then say “Match my mix to a reference”.";
}

std::string refMatch(Studio& S, const std::string& words) {
  const Ref ref = refOf(S, words);
  if (ref.path.empty()) return S.song() ? noRef(S) : "Open a song first, then I can listen to it.";
  return S.listen("Listening to the mix…", [&S, ref](Ear& ear) -> Then {
    const auto m = ear.mix();
    if (ear.off()) return nullptr;
    const Tone mix = toneOf(ear.render(ear.song, {}, m->from, m->to, true));
    if (ear.off()) return nullptr;
    if (!mix.ok || mix.lufs < -60) return saying("The mix is silent in " + m->where + ", so there is nothing to compare.");
    ear.say("Reading “" + ref.name + "”…");
    files::Pcm p;
    std::string err;
    if (!files::readAudio(ref.path, p, err)) return saying("I could not read “" + ref.name + "”: " + err + ".");
    Audio r;
    r.sr = p.sr;
    const bool mono = p.R.empty();
    r.ch.push_back(std::move(p.L));
    if (!mono) r.ch.push_back(std::move(p.R));
    const double sec = std::min(r.seconds(), beatSec(ear, m->to - m->from));
    const size_t from = loudestFrom(r, sec), n = std::min(r.frames() - from, (size_t)(sec * r.sr));
    for (auto& c : r.ch) c = std::vector<float>(c.begin() + (long)from, c.begin() + (long)(from + n));
    const Tone rf = toneOf(r);
    if (!rf.ok || rf.lufs < -60) return saying("“" + ref.name + "” is silent, so there is nothing to compare with.");
    double d[9];  // the mix over the reference, at equal loudness
    for (int g = 0; g < 9; ++g) d[g] = (toneSum(mix, kGroups[g].a, kGroups[g].b) - mix.lufs) - (toneSum(rf, kGroups[g].a, kGroups[g].b) - rf.lufs);
    // the one track that clearly carries a zone
    auto owner = [&](int z) -> const Heard* {
      const Heard *a = nullptr, *b = nullptr;
      for (auto& t : m->tracks) { if (!a || t.band[z] > a->band[z]) { b = a; a = &t; } else if (!b || t.band[z] > b->band[z]) b = &t; }
      return a && (!b || a->band[z] - b->band[z] >= 3) ? a : nullptr;
    };
    Items I;
    const char* why = "A reference is a guide: half of the difference is corrected, the rest stays your mix.";
    auto level = [](double x) { return std::fabs(x) >= 4 ? 1 : 2; };
    auto step = [](double x) { return x > 0 ? -half(std::clamp(x / 2, 1., 3.)) : half(std::clamp(-x / 2, 1., 2.)); };
    auto shelf = [](int band, double hz, double g) { return [=](Edit& e) { const std::string id = ownFx(e, -1, "eq", "eq", 0); e.setBand(-1, id, band, {{"f", vNum(hz)}, {"g", vNum(std::clamp(numOf(fxOf(e, -1, id).get("p").get("bands").at((size_t)band).get("g")) + g, -6., 6.))}, {"on", vBool(true)}}); }; };
    auto pair = [&](int a, int b) { return d[a] * d[b] > 0 && std::fabs(d[a]) >= 1.5 && std::fabs(d[b]) >= 1.5 && std::fabs(d[a] + d[b]) >= 4; };
    std::set<int> used;
    if (pair(0, 1)) {
      const double x = (d[0] + d[1]) / 2, g = step(x);
      const Heard *o = owner(0) && owner(0) == owner(1) && isLow(owner(0)->role) ? owner(0) : nullptr;
      I.add(level(x), "The low end is " + fmtNum(std::fabs(x)) + " dB " + (x > 0 ? "over" : "under") + " the reference.", (o ? o->name + ": Gain " : std::string("Low shelf at 110 Hz on the master, ")) + fmtDb(g) + " dB.", o ? gainMove(o->id, g) : std::function<void(Edit&)>(shelf(1, 110, g)), why);
      used = {0, 1};
    }
    if (pair(7, 8)) {
      const double x = (d[7] + d[8]) / 2, g = step(x);
      I.add(level(x), "The top is " + fmtNum(std::fabs(x)) + " dB " + (x > 0 ? "brighter" : "darker") + " than the reference.", "High shelf at 8 kHz on the master, " + fmtDb(g) + " dB.", shelf(5, 8000, g), why);
      used.insert({7, 8});
    }
    std::vector<int> order = {0, 1, 2, 3, 4, 5, 6, 7, 8};
    std::sort(order.begin(), order.end(), [&](int a, int b) { return std::fabs(d[a]) > std::fabs(d[b]); });
    for (int g : order) {
      if (used.count(g) || std::fabs(d[g]) < 2 || I.v.size() >= 5) continue;
      const Heard* o = owner(g);
      if (d[g] < 0 && (!o || g > 1 || !isLow(o->role))) o = nullptr;  // a lift goes to the master, or to the bass itself
      const double x = step(d[g]), hz = o && g <= 1 && o->low > kGroups[g].hz * .6 && o->low < kGroups[g].hz * 1.6 ? o->low : kGroups[g].hz;
      I.add(level(d[g]), std::string("The ") + kGroups[g].name + " is " + fmtNum(std::fabs(d[g])) + " dB " + (d[g] > 0 ? "over" : "under") + " the reference" + (o ? "; " + o->name + " carries it." : "."),
            (o ? o->name : std::string("Master EQ")) + ": " + fmtDb(x) + " dB at " + fmtHz(hz) + ".", bellMove(o ? o->id : "", hz, x, o ? 1 : .7), why);
    }
    const double lowW = sideOver(mix, 0, 6), highW = sideOver(mix, 19, 27), refLow = mono ? -60 : sideOver(rf, 0, 6), refHigh = mono ? -60 : sideOver(rf, 19, 27);
    auto imager = [](Params p) { return [p](Edit& e) { const std::string id = ownFx(e, -1, "imager", "mono", 0); for (auto& [k, v] : p) e.setParam(-1, id, k, v); }; };
    if (lowW > -18 && (mono || lowW > refLow + 4))
      I.add(1, "The low end is wide: its sides are only " + fmtNum(-lowW) + " dB under the middle.", "Stereo Imager on the master: mono under 120 Hz.", imager({{"x1", vNum(120)}, {"w1", vNum(0)}}), "Bass that differs between left and right cancels on club systems and in mono.");
    if (!mono && highW <= -40 && refHigh > -30)
      I.add(2, "Nothing in the mix is wide over 2 kHz; the reference is.", "give the pads, hats or effects width: pan doubles apart, a chorus, a stereo delay.", nullptr, "An imager only widens what already differs between left and right.");
    else if (!mono && refHigh - highW >= 4) {
      const double w4 = std::round(std::clamp(100 + (refHigh - highW) * 4, 110., 125.) / 5) * 5, w3 = std::round((100 + w4) / 10) * 5;
      I.add(2, "The highs are narrower than the reference by " + fmtNum(refHigh - highW) + " dB.", "Stereo Imager on the master: high width " + fmtNum(w4, 0) + " %.", imager({{"w4", vNum(w4)}, {"w3", vNum(w3)}}), "Width in the highs makes a mix feel open, and the lows stay in the middle.");
    } else if (!mono && highW - refHigh >= 5)
      I.add(2, "The highs are wider than the reference by " + fmtNum(highW - refHigh) + " dB.", "check the mix in mono and narrow the widest pad if it thins out.", nullptr, "Very wide highs can collapse in mono.");
    const double dl = mix.lufs - rf.lufs, dp = mix.plr() - rf.plr();
    const std::string lim = masterLimiter(ear.song);
    if (dl <= -1.5) {
      const double to = std::clamp(half(rf.lufs), -16., -6.);
      I.add(2, "The mix is " + fmtNum(-dl) + " LU quieter than the reference.", "Master to " + fmtNum(to) + " LUFS with a -1 dBTP ceiling.", nullptr, "Loudness comes last, because tone and width change how hard the limiter works.", true);
      I.late.back().run = [&S, to] { return masterTo(S, to, -1); };
    } else if (dl >= 1.5)
      I.add(2, "The mix is " + fmtNum(dl) + " LU louder than the reference.", lim.empty() ? "nothing to do unless it sounds strained." : "Limiter drive " + fmtDb(-half(dl)) + " dB.", lim.empty() ? std::function<void(Edit&)>() : limiterMove(lim, -half(dl)), "Louder than a finished master usually means more limiting than it uses.", true);
    else if (!lim.empty() && dp <= -2.5)
      I.add(1, "The mix is denser than the reference: peak to loudness " + fmtNum(mix.plr()) + " against " + fmtNum(rf.plr()) + " dB.", "Limiter drive -2 dB.", limiterMove(lim, -2), "The limiter flattens transients that the reference keeps.", true);
    std::vector<std::string> tone;
    for (int g : order) if (std::fabs(d[g]) >= 2 && tone.size() < 3) tone.push_back(std::string(kGroups[g].name) + " " + fmtDb(d[g]) + " dB");
    return showing(S, "ref", I.sorted(),
                   "Compared " + m->where + " with the loudest " + fmtNum(sec, 0) + " s of “" + ref.name + "” (from " + clock(from / r.sr) + "), both at equal loudness. Loudness " + fmtNum(mix.lufs) + " against " + fmtNum(rf.lufs) + " LUFS. " +
                       (tone.empty() ? "Tone: every band within 2 dB." : "Tone: " + joinText(tone) + "."),
                   "Nothing to move.");
  });
}
std::string masterLikeRef(Studio& S, const std::string& words) {
  const Ref ref = refOf(S, words);
  if (ref.path.empty()) return S.song() ? noRef(S) : "Open a song first, then I can listen to it.";
  if (ref.lufs < -60) return "“" + ref.name + "” has no loudness yet. Open the reference window once and ask again.";
  return masterTo(S, std::clamp(half(ref.lufs), -16., -6.), -1);
}

// ---------------------------------------------------------------------------------------------------- the energy of the arrangement
struct Player { std::string id, name, role; bool fx; std::vector<uint8_t> on, kick; };
struct Sect { int a, b; std::string name; double en = 0, lu = -70, rise = 0; int tracks = 0; bool kick = false; char level = 'm'; };  // l m h, b = build

std::vector<Player> players(const Edit& e, const Ear& ear, int N) {
  std::vector<Player> out;
  for (auto& id : ear.sounding(e, 0, N * 4)) {
    const Value T = e.tracks[(size_t)e.track(id)];
    Player p{id, textOf(T.get("name")), roleOf(T), false, std::vector<uint8_t>((size_t)N), std::vector<uint8_t>((size_t)N)};
    p.fx = p.role == "fx" || textOf(T.get("inst").get("preset")) == "sfx";
    const int pad = isKit(T) ? padOf(T, "k") : -1;
    for (auto& c : listOf(T.get("clips"))) {
      if (fm::scene::truthy(c.get("mute"))) continue;
      const double a = numOf(c.get("start")), b = a + numOf(c.get("len"));
      if (c.get("notes").isArr() && c.get("notes").size())
        for (auto& n : notesOf(c)) {
          const int x = barOf(n.s) - 1;
          if (x < 0 || x >= N) continue;
          p.on[(size_t)x] = 1;
          if (p.role == "kick" || n.p == pad) p.kick[(size_t)x] = 1;
        }
      else if (!textOf(T.get("kind")).empty() && !c.get("notes").isArr())
        for (int x = std::max(0, barOf(a) - 1); x < N && x * 4 < b - 1e-6; ++x) { p.on[(size_t)x] = 1; if (p.role == "kick") p.kick[(size_t)x] = 1; }
    }
    out.push_back(std::move(p));
  }
  return out;
}
// tracks silent for whole bars, with their volume line
void silence(Edit& e, const std::vector<std::string>& ids, double a, double b) {
  for (auto& id : ids) {
    const int t = e.track(id);
    if (t < 0) continue;
    e.line("t:" + id + ":vol", e.name(t) + ": Volume", a, b, {{a + .02, 0}, {b - .02, 0}}, faderPos(numOf(e.tracks[(size_t)t].get("vol"), .8)));
  }
}

std::string energy(Studio& S) {
  if (S.song()) {
    double end = 0;
    for (auto& t : S.song()->tracks) for (auto& c : t.clips) end = std::max(end, c.start + c.len);
    if (end <= 0) return "There is nothing to map yet: the song has no clips.";
    if (end < 64 - 1e-6) return "The song is " + plural((size_t)std::ceil(end / 4 - 1e-6), "bar") + " long. That is a loop, not an arrangement yet. Say “Arrange my loop” first, then ask for the energy map.";
  }
  return S.listen("Listening to the whole song…", [&S](Ear& ear) -> Then {
    const Edit e(ear.song);
    const int N = (int)std::ceil(ear.end / 4 - 1e-6);
    // loudness bar by bar, rendered in stretches so a long song does not fill the memory
    std::vector<double> lu((size_t)N, -70);
    for (int b = 0; b < N && !ear.off(); b += 32) {
      ear.say("Listening to the whole song… " + std::to_string(100 * b / N) + " %");
      const int to = std::min(N, b + 32);
      const Audio a = ear.render(ear.song, {}, b * 4, to * 4, false);
      const double bar = beatSec(ear, 4) * a.sr;
      for (int x = b; x < to && a.frames(); ++x) {
        const size_t i0 = (size_t)((x - b) * bar), i1 = std::min(a.frames(), (size_t)((x - b + 1) * bar));
        Audio one;
        one.sr = a.sr;
        for (auto& c : a.ch) if (i1 > i0) one.ch.push_back(std::vector<float>(c.begin() + (long)i0, c.begin() + (long)i1));
        if (one.frames()) lu[(size_t)x] = std::max(-70., hear(one).lufs);
      }
    }
    if (ear.off()) return nullptr;
    const std::vector<Player> P = players(e, ear, N);
    std::vector<int> tr((size_t)N, 0);
    std::vector<uint8_t> kick((size_t)N, 0), snd((size_t)N, 0);
    std::vector<std::string> set((size_t)N);
    std::vector<double> heard;
    for (int b = 0; b < N; ++b) {
      for (auto& p : P) {
        if (!p.on[(size_t)b]) continue;
        if (!p.fx) { ++tr[(size_t)b]; set[(size_t)b] += p.id + ","; }
        kick[(size_t)b] |= p.kick[(size_t)b];
      }
      if (lu[(size_t)b] > -60) { snd[(size_t)b] = 1; heard.push_back(lu[(size_t)b]); }
    }
    if (heard.empty()) return saying("The song is silent, so there is nothing to map.");
    const double lo = percentile(heard, .03), hi = percentile(heard, .97), range = percentile(heard, .95) - percentile(heard, .05), span = std::max(6., hi - lo);
    std::vector<double> en((size_t)N, 0);
    for (int b = 0; b < N; ++b) if (snd[(size_t)b]) en[(size_t)b] = 100 * std::clamp(1 - (hi - lu[(size_t)b]) / span, 0., 1.);
    auto mean = [](const auto& v, int a, int b) { double s = 0; for (int i = a; i < b; ++i) s += v[(size_t)i]; return b > a ? s / (b - a) : 0; };
    // sections: the song's own when they cover it, else where the level or the kick changes
    std::vector<Sect> G;
    std::vector<Value> own;
    double cover = 0;
    for (auto& x : listOf(ear.song.get("sections"))) if (numOf(x.get("len")) > 0 && numOf(x.get("start")) < N * 4) { own.push_back(x); cover += std::min(N * 4., numOf(x.get("start")) + numOf(x.get("len"))) - numOf(x.get("start")); }
    if (own.size() >= 3 && cover >= N * 4 * .8) {
      std::sort(own.begin(), own.end(), [](const Value& a, const Value& b) { return numOf(a.get("start")) < numOf(b.get("start")); });
      int at = 0;
      for (auto& x : own) {
        const int a = std::max(at, (int)std::lround(numOf(x.get("start")) / 4)), b = std::min(N, (int)std::lround((numOf(x.get("start")) + numOf(x.get("len"))) / 4));
        if (a > at) G.push_back({at, a, ""});
        if (b > a) { G.push_back({a, b, textOf(x.get("name"))}); at = b; }
      }
      if (at < N) G.push_back({at, N, ""});
    } else {
      const int blk = N >= 64 ? 8 : 4;
      int a = 0;
      for (int b = blk; b < N; b += blk) {
        const int to = std::min(N, b + blk);
        if (std::fabs(mean(en, b, to) - mean(en, a, b)) > 20 || (mean(kick, b, to) >= .5) != (mean(kick, a, b) >= .5)) { G.push_back({a, b, ""}); a = b; }
      }
      G.push_back({a, N, ""});
    }
    for (auto& s : G) {
      double pw = 0;
      int n = 0;
      for (int b = s.a; b < s.b; ++b) if (snd[(size_t)b]) { pw += std::pow(10, lu[(size_t)b] / 10); ++n; }
      s.en = mean(en, s.a, s.b);
      s.lu = n ? dbPow(pw / n) : -70;
      s.tracks = (int)std::lround(mean(tr, s.a, s.b));
      s.kick = mean(kick, s.a, s.b) >= .5;
      s.level = s.en >= 66 ? 'h' : s.en <= 33 ? 'l' : 'm';
      const int q = std::max(1, (s.b - s.a) / 4);
      if (s.b - s.a >= 4) s.rise = mean(en, s.b - q, s.b) - mean(en, s.a, s.a + q);
    }
    for (size_t i = 0; i + 1 < G.size(); ++i)
      if (G[i + 1].level == 'h' && G[i + 1].kick && G[i].b - G[i].a <= 16 && (rx(lowerText(G[i].name), "build|rise|riser|lift|pre.?drop") || (G[i].rise >= 25 && G[i].level != 'l'))) G[i].level = 'b';
    std::map<char, int> count;
    for (auto& s : G) if (s.name.empty()) s.name = G.size() == 1 ? "Whole song" : (s.level == 'h' ? "Peak " : s.level == 'l' ? "Low " : s.level == 'b' ? "Build " : "Middle ") + std::to_string(++count[s.level]);

    // ---- what to change
    Items I;
    auto bars = [](int a, int b) { return "bars " + std::to_string(a + 1) + " to " + std::to_string(b); };
    auto who = [&](int a, int b, const char* roles, bool other = false) {
      std::vector<std::string> ids;
      for (auto& p : P) if (!p.fx && rx(p.role, roles) != other && std::any_of(p.on.begin() + a, p.on.begin() + b, [](uint8_t x) { return x != 0; })) ids.push_back(p.id);
      return ids;
    };
    auto names = [&](const std::vector<std::string>& ids) {
      std::vector<std::string> n;
      for (auto& id : ids) for (auto& p : P) if (p.id == id) n.push_back(p.name);
      return joinText(n);
    };
    const char *rhythm = "^(kick|drums|bass|sub)$", *drums = "^(kick|drums)$", *front = "^(bass|sub|lead|vocal|pluck)$";
    const std::string hint = "nrg";
    const double sec = beatSec(ear, 4);
    bool broke = false;
    auto rest = [&](int a, const std::string& text, const char* why) {  // eight bars without the rhythm, and back in with a bang
      const auto ids = who(a, a + 8, rhythm);
      if (ids.empty()) return;
      I.add(1, text, names(ids) + " out in " + bars(a, a + 8) + ", a downer in, a riser back into bar " + std::to_string(a + 9) + ".", [ids, a, hint](Edit& x) {
        silence(x, ids, a * 4, (a + 8) * 4);
        fxHit(x, "downer", a * 4, 8, hint);
        fxHit(x, "riser", (a + 4) * 4, 16, hint);
        fxHit(x, "impact", (a + 8) * 4, 4, hint);
      }, why);
      broke = true;
    };
    int tmin = 99, tmax = 0;
    for (int b = 0; b < N; ++b) if (snd[(size_t)b]) { tmin = std::min(tmin, tr[(size_t)b]); tmax = std::max(tmax, tr[(size_t)b]); }
    const bool flat = N >= 32 && range < 3 && tmax - tmin <= 1;
    if (flat)
      rest(std::clamp((int)std::lround(N * .55 / 8) * 8, 8, std::max(8, N - 16)), "The energy never changes: " + fmtNum(range) + " LU between the quietest and the loudest bar, and the same tracks from start to end.",
           "Energy is contrast: a section only feels big next to a smaller one.");
    else {
      int ba = 0, bl = 0, a = -1;  // the longest stretch at full level with the kick
      for (int b = 0; b <= N; ++b) {
        const bool on = b < N && kick[(size_t)b] && en[(size_t)b] >= 60;
        if (on && a < 0) a = b;
        if (!on && a >= 0) { if (b - a > bl) { bl = b - a; ba = a; } a = -1; }
      }
      if (bl >= 48 && bl * sec > 90)
        rest(std::clamp((int)std::ceil((ba + bl * .5) / 8) * 8, ba + 16, ba + bl - 16), "No break for " + std::to_string(bl) + " bars (" + clock(bl * sec) + "): " + bars(ba, ba + bl) + " run at full energy with the kick.",
             "After about a minute at one level the ear stops hearing it as loud. A short break resets it.");
    }
    // a later peak under the first one
    const Sect* first = nullptr;
    for (auto& h : G) {
      if (h.level != 'h' || !h.kick || h.b - h.a < 4) continue;
      if (!first) { first = &h; continue; }
      if (!(h.lu - first->lu <= -1.5 || (h.tracks < first->tracks && h.en < first->en - 6))) continue;
      const auto one = who(first->a, first->b, "."), two = who(h.a, h.b, ".");
      std::vector<std::string> miss;
      for (auto& id : one) if (!std::count(two.begin(), two.end(), id)) miss.push_back(id);
      I.add(1, h.name + " (" + bars(h.a, h.b) + ") lands " + fmtNum(std::max(0., first->lu - h.lu)) + " LU under " + first->name + (miss.empty() ? "." : "; " + names(miss) + " missing there."),
            (miss.empty() ? "" : "bring " + names(miss) + " back, and ") + std::string("add one new layer, so the last peak is the biggest."), nullptr, "A song that peaks early has nowhere to go.");
      break;
    }
    // a peak that nothing announces
    for (size_t i = 1; i < G.size(); ++i) {
      const int X = G[i].a;
      if (G[i].level != 'h' || G[i - 1].level == 'h' || G[i - 1].level == 'b' || X < 8) continue;
      bool told = kick[(size_t)X - 3] && !kick[(size_t)X - 1];
      for (auto& p : P) told = told || (p.fx && (p.on[(size_t)X - 1] || p.on[(size_t)X - 2]));
      told = told || mean(en, X - 2, X) - mean(en, X - 8, X - 4) > 15;
      const Value lines = ear.song.get("pauto");
      for (auto& t : e.tracks) for (const char* k : {"vol"}) for (auto& p : listOf(lines.get("t:" + textOf(t.get("id")) + ":" + k))) told = told || (numOf(p.get("b")) > (X - 4) * 4 && numOf(p.get("b")) < X * 4 - 1e-6);
      if (told) continue;
      const auto ids = who(X - 1, X, drums);
      I.add(2, "Nothing announces " + G[i].name + " at bar " + std::to_string(X + 1) + ".", "A 4-bar riser into bar " + std::to_string(X + 1) + (ids.empty() ? "" : ", " + names(ids) + " out for the last bar") + ", an impact on the downbeat.", [ids, X, hint](Edit& x) {
        fxHit(x, "riser", (X - 4) * 4, 16, hint);
        silence(x, ids, (X - 1) * 4, X * 4);
        fxHit(x, "impact", X * 4, 4, hint);
      }, "A listener should feel a change coming one phrase ahead.");
    }
    if (N >= 48) {  // a full start, a full ending
      const Sect &f = G.front(), &l = G.back();
      const int n = N >= 96 ? 16 : 8;
      auto hold = [&](int a, int b, const std::string& text, const std::string& how, const std::string& ear2, const char* why) {
        const auto ids = who(a, b, front);
        I.add(2, text, ids.empty() ? ear2 : names(ids) + " " + how, ids.empty() ? std::function<void(Edit&)>() : [ids, a, b](Edit& x) { silence(x, ids, a * 4, b * 4); }, why);
      };
      if (f.level == 'h' && f.kick) hold(0, n, "The song starts at full energy with " + plural((size_t)tr[0], "track") + ".", "silent in " + bars(0, n) + ", so the song grows.", "start with fewer parts and bring one in every 4 or 8 bars.", "An intro gives the first full section something to be bigger than, and a DJ something to mix over.");
      if (l.level == 'h' && l.kick) hold(N - n, N, "The song ends at full energy: it stops instead of ending.", "silent in " + bars(N - n, N) + "; the drums carry the ending.", "take parts out over the last 8 bars.", "An outro lets the energy leave in steps.");
    }
    if (!flat && !broke)  // a long stretch with no change at all
      for (auto& s : G) {
        const int n = s.b - s.a, X = s.a + (int)std::lround(n / 16.) * 8;
        if (n < 32 || n * sec < 60 || std::any_of(set.begin() + s.a, set.begin() + s.b, [&](const std::string& x) { return x != set[(size_t)s.a]; })) continue;
        const auto ids = who(X - 1, X, drums);
        I.add(2, s.name + " (" + bars(s.a, s.b) + ") has the same tracks for " + std::to_string(n) + " bars.", (ids.empty() ? "" : names(ids) + " out for bar " + std::to_string(X) + ", ") + "an impact on bar " + std::to_string(X + 1) + ".", [ids, X, hint](Edit& x) {
          silence(x, ids, (X - 1) * 4, X * 4);
          fxHit(x, "impact", X * 4, 4, hint);
        }, "Something small should change every 8 bars, or the loop is heard as a loop.");
        break;
      }
    std::string head = "Energy map (" + std::to_string(N) + " bars, " + clock(N * sec) + "):";
    size_t shown = 0;
    for (auto& s : G) {
      if (++shown > 12) { head += "\n• and " + plural(G.size() - 12, "more section"); break; }
      head += "\n• " + s.name + ", " + bars(s.a, s.b) + ": " + (s.level == 'h' ? "full" : s.level == 'l' ? "low" : s.level == 'b' ? "building up" : "middle") + ", " + fmtNum(s.lu) + " LUFS, " + plural((size_t)s.tracks, "track") + (s.kick ? ", with the kick" : "");
    }
    std::vector<FixItem> items = I.sorted();
    if (!items.empty()) head += "\nTo change:";
    return showing(S, "nrg", std::move(items), head, "\nThe shape is sound: it builds, breaks and comes back.");
  });
}

// ---------------------------------------------------------------------------------------------------- sentences
std::string rule(Studio& S, const std::string& text) {
  const std::string s = rxErase(trimText(lowerText(text)), "^please\\s+|[.!]+$");
  const bool ask = isQuestion(s), words = rx(s, "^(what is|what's|what are|how does|how do|explain|why)\\b") && !rx(s, "\\bmy (mix|song|track|master|arrangement)\\b");
  RxGroups m;
  if (rx(s, "^(fix|do|apply|tick) (item |number |no\\.? ?|#)?(\\d{1,2})$", m)) return fixOne(S, (size_t)std::atoi(m[3].c_str()));
  if (rx(s, "^(undo|untick|revert|take back) (item |number |no\\.? ?|#)?(\\d{1,2})$", m)) return undoOne(S, (size_t)std::atoi(m[3].c_str()));
  if (rx(s, "^(fix|do|apply) (the )?next( one| item)?$")) return fixNext(S);
  if (S.fixes && rx(s, "^(why|explain|what is|what does|should i)\\b.*(item |number |#)(\\d{1,2})\\??$", m)) {
    const size_t n = (size_t)std::atoi(m[3].c_str());
    if (n >= 1 && n <= S.fixes->items.size()) { const FixItem& it = S.fixes->items[n - 1]; return "Item " + std::to_string(n) + ": " + it.text + " " + it.fix + " " + it.why; }
  }
  if (rx(s, "^re.?check\\b")) {
    if (rx(s, "energy") || (S.fixes && S.fixes->kind == "nrg" && !rx(s, "mix|list"))) return energy(S);
    if (rx(s, "reference") || (S.fixes && S.fixes->kind == "ref" && !rx(s, "mix|list"))) return refMatch(S, s);
    return fixList(S);
  }
  if (rx(s, "\\bfix.?it list\\b|\\b(to.?do|check) ?list (for|of) (my|the) (mix|song)|\\bwhat (should|do) i (need to )?fix( first)?\\b|\\blist (of )?(the )?(what|things) to fix\\b") && !words) return fixList(S);
  if (rx(s, "\\breference (track|song|mix|match|master)|\\b(match|compare|against|like|to|with|versus|vs)\\b.*\\b(reference|ref)\\b|\\bcompare (my |the )?(mix|song|track|master) (to|with|against)\\b") && !words && !rx(s, "\\b(open|panel|window)\\b"))
    return !ask && rx(s, "\\bmaster\\b.*\\b(to|like|as loud as)\\b.*\\breference\\b") ? masterLikeRef(S, s) : refMatch(S, s);
  if (rx(s, "\\benergy (map|arc|curve|flow|check)\\b|\\b(check|show|map|measure|analy[sz]e|review|where|how)\\b.*\\benergy\\b|\\b(check|analy[sz]e|review)\\b.*\\b(arrangement|structure)\\b|\\bwhere (does|is) (it|my song|the song) (sag|drag|get boring|lose)") && !words) return energy(S);
  return "";
}

Json tellList(const Studio& S) {
  Json j = Json::array();
  if (S.fixes)
    for (size_t i = 0; i < S.fixes->items.size(); ++i) {
      const FixItem& it = S.fixes->items[i];
      j.push(Json::object().set("item", (double)(i + 1)).set("problem", it.text).set("fix", it.fix).set("by_ear", !it.move && !it.run).set("done", S.isDone(it)));
    }
  return j;
}

}  // namespace

void addFixSkills(Studio& st) {
  Studio* S = &st;
  Skill s;
  s.id = "fixit";
  s.title = "Fix-it list, reference, energy map";
  s.menu = {{"Mix", "Lists", "Fix-it list for my mix"}, {"Mix", "Lists", "Fix next"}, {"Mix", "Lists", "Re-check"}, {"Mix", "Lists", "Match my mix to a reference"}, {"Mix", "Master", "Master it like the reference"},
            {"Arrange", "Energy", "Energy map of my song"}};
  s.local = [S](const std::string& t) { return rule(*S, t); };
  s.sys = [] {
    return std::string("Lists: fix_list (the mix), match_reference (against the song's reference track) and energy_map (the arrangement) listen and give numbered findings; nothing changes until fix_item is called, and that only when the user asks for the item.");
  };
  s.tools = {{"fix_list", "Listen to the mix and make a numbered list of what to fix, most urgent first.", toolSchema({}), [S](const Json&) { return fixList(*S); }},
             {"match_reference", "Compare the mix with the reference track in tone, width and loudness at equal loudness; gives numbered moves of half the difference.", toolSchema({{"name", "string", "a part of the reference's name"}}),
              [S](const Json& in) { return refMatch(*S, lowerText(in.get("name"))); }},
             {"energy_map", "Loudness and who plays, section by section, and numbered fixes for sagging or flat stretches.", toolSchema({}), [S](const Json&) { return energy(*S); }},
             {"fix_item", "Do an item of the newest list (one undo step), or take it back.", toolSchema({{"item", "integer", "its number"}, {"undo", "boolean", ""}}, {"item"}),
              [S](const Json& in) { const size_t n = (size_t)std::max(0., in.getNum("item")); return argOn(in, "undo") ? undoOne(*S, n) : fixOne(*S, n); }},
             {"show_list", "The newest list, with what is done.", toolSchema({}), [S](const Json&) { return tellList(*S).dump(); }}};
  st.ai.skills.add(std::move(s), true);
}

}  // namespace fn::ai
