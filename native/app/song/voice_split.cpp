#include "song/voice_split.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>
#include <set>

#include "ai/studio.h"
#include "edits.h"
#include "pianoroll/drum_rows.h"
#include "pianoroll/note_ops.h"

namespace fn::song {
using fm::Value;

namespace {
using Notes = std::vector<Song::ENote>;
constexpr double kTogether = 0.12;  // beats: notes this close are struck together, an overlap this short is legato

std::string text(const Value& v) { return v.isStr() ? std::string(v.str()) : std::string(); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

std::vector<int> byStart(const Notes& ns) {
  std::vector<int> o(ns.size());
  std::iota(o.begin(), o.end(), 0);
  std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return ns[(size_t)a].s < ns[(size_t)b].s; });
  return o;
}
// still sounding, and not just let go of, when the notes at `at` are struck
bool rings(const Song::ENote& n, double at) { return n.s + n.l > at + kTogether; }

struct Voice { int last = -1; double end = -1; };

// the best places for notes struck together (from the highest down): never a higher note below a lower one
struct Seats {
  const std::vector<Voice>& v;
  const std::vector<int>& p;
  double at;
  std::vector<int> now, best;
  double least = 1e300;
  int top = -1, low = 128, sounding = 0;
  bool ringing(int i) const { return v[(size_t)i].end > at + kTogether; }
  Seats(const std::vector<Voice>& voices, const std::vector<int>& pitches, double t) : v(voices), p(pitches), at(t), now(pitches.size()) {
    for (int i = 0; i < (int)v.size(); ++i) if (ringing(i)) { top = std::max(top, v[(size_t)i].last); low = std::min(low, v[(size_t)i].last); ++sounding; }
    for (int q : p) { top = std::max(top, q); low = std::min(low, q); ++sounding; }
    seat(0, 0, 0);
  }
  void seat(size_t k, int from, double cost) {
    if (cost >= least) return;
    if (k == p.size()) { least = cost; best = now; return; }
    const int n = (int)v.size();
    for (int i = from; i < n; ++i) {
      double c = cost;
      if ((k && now[k - 1] == i) || ringing(i)) c += 1000;       // two notes in one voice: only when there are more notes than voices
      for (size_t j = 0; j < k; ++j) if (now[j] == i) c += 10;  // and then spread evenly
      if (p[k] == top && i != 0) c += 100;
      if (p[k] == low && sounding > 1 && p[k] != top && i != n - 1) c += 100;
      for (int j = 0; j < n; ++j) if (ringing(j) && j != i && (j < i ? v[(size_t)j].last < p[k] : v[(size_t)j].last > p[k])) c += 50;
      if (v[(size_t)i].last >= 0) c += std::abs(v[(size_t)i].last - p[k]) * .1;
      now[k] = i;
      seat(k + 1, i, c);
    }
  }
};
}  // namespace

int voicesIn(const Notes& ns) {
  int most = 1;
  for (const auto& a : ns) {
    int n = 0;
    for (const auto& b : ns) n += b.s <= a.s + kTogether && (rings(b, a.s) || std::fabs(b.s - a.s) <= kTogether);
    most = std::max(most, n);
  }
  return std::min(most, kMostVoices);
}

std::vector<int> voicesOf(const Notes& ns, int n) {
  n = std::clamp(n, 1, kMostVoices);
  std::vector<int> out(ns.size(), 0);
  if (n == 1) return out;
  std::vector<Voice> v((size_t)n);
  const std::vector<int> order = byStart(ns);
  for (size_t a = 0; a < order.size();) {
    const double at = ns[(size_t)order[a]].s;
    std::vector<int> hit;
    for (; a < order.size() && ns[(size_t)order[a]].s <= at + kTogether; ++a) hit.push_back(order[a]);
    std::stable_sort(hit.begin(), hit.end(), [&](int x, int y) { return ns[(size_t)x].p > ns[(size_t)y].p; });
    // a hand holds ten: what is struck beyond that joins the middle, so the search stays small
    std::vector<int> held = hit;
    while (held.size() > 10) held.erase(held.begin() + (long)held.size() / 2);
    std::vector<int> ps;
    for (int i : held) ps.push_back(ns[(size_t)i].p);
    const Seats s(v, ps, at);
    for (int i : hit) {
      size_t k = 0;
      while (k + 1 < held.size() && ps[k] > ns[(size_t)i].p) ++k;
      if (const auto it = std::find(held.begin(), held.end(), i); it != held.end()) k = (size_t)(it - held.begin());
      const int seat = s.best[k];
      out[(size_t)i] = seat;
      v[(size_t)seat] = {ns[(size_t)i].p, std::max(v[(size_t)seat].end, ns[(size_t)i].s + ns[(size_t)i].l)};
    }
  }
  return out;
}

std::string voiceName(int i, int n) {
  if (n <= 1) return "Voice";
  if (n > 4) return i == 0 ? "High" : i == n - 1 ? "Low" : "Voice " + std::to_string(i + 1);
  if (i == 0) return "High";
  if (i == n - 1) return "Low";
  return n == 3 ? "Middle" : i == 1 ? "Upper middle" : "Lower middle";
}

bool drumClips(const Song& s, const std::vector<std::string>& ids) {
  bool any = false;
  for (const auto& id : ids) {
    int t, c;
    if (!s.findClip(id, t, c) || !s.tracks[(size_t)t].clips[(size_t)c].midi) continue;
    const Value v = s.trackValue(t);
    if (pr::padsOf(v.get("inst")).empty() && !ai::isDrumRole(ai::roleOf(v))) return false;
    any = true;
  }
  return any;
}

VoicePlan voicePlan(const Song& s, const std::vector<std::string>& ids, const VoiceSplit& how) {
  VoicePlan P;
  std::map<int, std::vector<std::pair<double, std::string>>> by;
  for (const auto& id : std::set<std::string>(ids.begin(), ids.end())) {
    int t, c;
    if (!s.findClip(id, t, c) || !s.tracks[(size_t)t].clips[(size_t)c].midi) continue;
    if (s.tracks[(size_t)t].frozen) { P.frozen = true; continue; }
    by[t].push_back({s.tracks[(size_t)t].clips[(size_t)c].start, id});
  }
  for (auto& [t, L] : by) {
    std::sort(L.begin(), L.end());
    VoicePlan::One o;
    o.track = t;
    int most = 0;
    std::set<int> keys;
    for (const auto& [at, id] : L) {
      const Value v = s.clipValue(id);
      const double a = v.get("off").num(), b = a + v.get("len").num();
      Notes seen;  // what is heard decides, not notes behind the clip's ends
      for (const auto& n : s.clipNotes(id)) if (n.s < b - 1e-6 && n.s >= a - 1e-6) seen.push_back(n);
      if (seen.empty()) continue;
      o.clips.push_back(id);
      most = std::max(most, voicesIn(seen));
      for (const auto& n : seen) keys.insert(n.p);
    }
    if (o.clips.empty()) continue;
    P.most = std::max(P.most, most);
    if (how.drums) {
      if ((int)keys.size() > kMostDrums) { P.many = true; continue; }
      const auto pads = pr::padsOf(s.trackValue(t).get("inst"));
      std::map<std::string, int> twice;
      for (int p : keys) {
        std::string nm = pr::noteName(p);
        for (const auto& d : pads) if (d.p == p && !d.name.empty()) nm = d.name;
        if (const int k = ++twice[nm]; k > 1) nm += " " + std::to_string(k);
        o.names.push_back(nm);
        o.pitch.push_back(p);
      }
    } else {
      const int n = std::clamp(how.voices ? how.voices : most, 1, kMostVoices);
      for (int i = 0; i < n; ++i) o.names.push_back(voiceName(i, n));
    }
    if (o.names.size() < 2) continue;  // one voice, one drum: there is nothing to take apart
    P.clips += (int)o.clips.size();
    P.tracks += (int)o.names.size();
    P.of.push_back(std::move(o));
  }
  return P;
}

std::vector<std::string> Song::splitVoices(const std::vector<std::string>& ids, const VoiceSplit& how) {
  std::vector<std::string> made;
  const VoicePlan P = voicePlan(*this, ids, how);
  const size_t steps = fStore.undoSteps().size();
  std::map<std::string, std::string> links;  // copies of a clip stay linked, voice by voice
  for (auto it = P.of.rbegin(); it != P.of.rend(); ++it) {  // from the lowest track up: the tracks above keep their places
    const VoicePlan::One& one = *it;
    const Value src = trackValue(one.track);
    const std::string name = text(src.get("name"));
    const int n = (int)one.names.size();
    const std::set<std::string> take(one.clips.begin(), one.clips.end());
    std::vector<std::string> ids2((size_t)n);
    for (int i = n - 1; i >= 0; --i) {  // each copy lands right below the first track, so the highest comes last
      const auto id = duplicateTracks({one.track});
      if (id.empty()) return made;
      ids2[(size_t)i] = id[0];
    }
    // the notes of each voice, clip by clip as they lie in the track
    const Value C = src.get("clips");
    std::vector<std::vector<int>> voice(C.size());
    std::vector<Notes> notes(C.size());
    for (size_t c = 0; c < C.size(); ++c) {
      if (!take.count(text(C.at(c).get("id")))) continue;
      notes[c] = notesFrom(C.at(c).get("notes"));
      if (how.drums) for (const auto& e : notes[c]) voice[c].push_back((int)(std::find(one.pitch.begin(), one.pitch.end(), e.p) - one.pitch.begin()));
      else voice[c] = voicesOf(notes[c], n);
    }
    std::vector<int> where{one.track};
    for (const auto& id : ids2) where.push_back(trackIndex(id));
    editTracks(where, "Split into tracks", [&](Value& t) {
      const std::string tid = text(t.get("id"));
      const Value L = t.get("clips");
      std::vector<Value> out;
      const int i = (int)(std::find(ids2.begin(), ids2.end(), tid) - ids2.begin());
      if (i == n) {  // the track they came from
        for (size_t c = 0; c < L.size(); ++c) {
          if (!take.count(text(L.at(c).get("id")))) out.push_back(L.at(c));
          else if (!how.remove) out.push_back(with(L.at(c), "mute", Value::boolean(true)));
        }
        if (const Value f = t.get("chf"); how.remove && f.isObj()) t = with(t, "chf", with(f, "p", Value::boolean(true)));  // it wrote them from the chord lane: not again by itself
        t = with(t, "clips", fm::makeArr(std::move(out)));
        return;
      }
      for (size_t c = 0; c < L.size() && c < voice.size(); ++c) {
        Notes mine;
        for (size_t k = 0; k < voice[c].size(); ++k) if (voice[c][k] == i) mine.push_back(notes[c][k]);
        if (mine.empty()) continue;
        Value v = with(L.at(c), "notes", notesValue(mine));
        // a step clip becomes notes; its versions and what the chord lane kept of it belong to the whole chord
        for (const char* k : {"steps", "vers", "ver", "clnG", "clnH", "clnS", "ltTk", "ltPass"}) if (v.find(k)) v = fm::objWithout(v, fm::key(k));
        if (const std::string l = text(v.get("link")); !l.empty()) {
          std::string& to = links[l + "/" + std::to_string(i) + "/" + std::to_string(n)];
          if (to.empty()) to = "lk" + fm::edits::newId();
          v = with(v, "link", Value::str(to));
        }
        made.push_back(text(v.get("id")));
        out.push_back(v);
      }
      t = with(t, "clips", fm::makeArr(std::move(out)));
      t = with(t, "name", Value::str((name.empty() ? "" : name + " ") + one.names[(size_t)i]));
      for (const char* k : {"chf", "tk", "tv"}) if (t.find(k)) t = fm::objWithout(t, fm::key(k));
    });
  }
  if (!made.empty()) squashSince(steps, "Split into tracks");
  return made;
}

}  // namespace fn::song
