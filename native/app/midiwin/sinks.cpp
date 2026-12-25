// Fortuan Native (task NGP, worker midiwin): the song adapter for Capture and the chord lane (see sinks.h).
#include "midiwin/sinks.h"

#include <algorithm>
#include <cmath>

#include "edits.h"
#include "song/song.h"

namespace fn::midiwin {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(std::round(d * 1e5) / 1e5); }
Value Str(std::string_view s) { return Value::str(s); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
}  // namespace

int NoteSink::targetFor(const std::string& playedOn) const {
  int i = indexOf(playedOn);
  if (i >= 0 && canHoldNotes(i)) return i;
  i = selectedTrack();
  if (i >= 0 && i < trackCount() && canHoldNotes(i)) return i;
  for (int k = 0; k < trackCount(); ++k) if (canHoldNotes(k)) return k;
  return -1;
}

int SongSink::trackCount() const { song::Song* s = song ? song() : nullptr; return s ? (int)s->tracks.size() : 0; }
std::string SongSink::trackId(int i) const { song::Song* s = song ? song() : nullptr; return s && i >= 0 && i < (int)s->tracks.size() ? s->tracks[i].id : ""; }
std::string SongSink::trackName(int i) const { song::Song* s = song ? song() : nullptr; return s && i >= 0 && i < (int)s->tracks.size() ? s->tracks[i].name : ""; }
uint32_t SongSink::trackColor(int i) const { song::Song* s = song ? song() : nullptr; return s && i >= 0 && i < (int)s->tracks.size() ? s->tracks[i].color : 0; }
bool SongSink::canHoldNotes(int i) const {
  song::Song* s = song ? song() : nullptr;
  if (!s || i < 0 || i >= (int)s->tracks.size()) return false;
  const song::Track& t = s->tracks[i];
  return !t.bus && !t.group && t.kind != "audio";
}
double SongSink::bpm() const { song::Song* s = song ? song() : nullptr; return s ? s->tempo.bpmAt(playhead()) : 120; }
bool SongSink::blank() const {
  song::Song* s = song ? song() : nullptr;
  if (!s || s->tempo.on()) return false;
  for (const song::Track& t : s->tracks) if (!t.clips.empty()) return false;
  return true;
}
const song::SigMap* SongSink::sigs() const { song::Song* s = song ? song() : nullptr; return s ? &s->sigs : nullptr; }

std::string SongSink::place(int track, double beat, const CapturedClip& c) {
  song::Song* s = song ? song() : nullptr;
  if (!s || !canHoldNotes(track) || c.notes.empty()) return "";
  std::vector<Value> ns;
  for (const CapturedNote& n : c.notes) {
    fm::ObjBuilder o;
    o.set(K("id"), Str(fm::edits::newId()));
    o.set(K("p"), N(n.p));
    o.set(K("s"), N(n.s));
    o.set(K("l"), N(n.l));
    o.set(K("v"), N(n.v));
    ns.push_back(o.build());
  }
  std::string id = fm::edits::newId();
  fm::ObjBuilder o;
  o.set(K("id"), Str(id));
  o.set(K("name"), Str("Captured"));
  o.set(K("start"), N(std::max(0.0, beat)));
  o.set(K("len"), N(c.len));
  o.set(K("off"), N(0));
  o.set(K("notes"), fm::makeArr(std::move(ns)));
  fm::Tx t = s->store().begin("Capture MIDI");
  Value cl = t.root().get("tracks").at((uint32_t)track).get("clips");
  std::vector<Value> items;
  for (size_t i = 0; i < cl.size(); ++i) items.push_back(cl.at(i));
  items.push_back(o.build());
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)track), Seg::key(K("clips"))}, fm::makeArr(std::move(items)));
  if (!std::isnan(c.setBpm) && !s->tempo.on()) t.set({Seg::key(K("bpm"))}, N(std::clamp(c.setBpm, 20.0, 999.0)));  // task CPT: one undo step with the clip
  if (!t.commit()) return "";
  if (edited) edited();
  return id;
}

std::vector<LaneChord> readChordLane(const song::Song& s) {
  std::vector<LaneChord> r;
  Value a = s.value().get("chords");
  for (size_t i = 0; i < a.size(); ++i) {
    Value c = a.at(i);
    LaneChord x;
    x.b = num(c.get("b"));
    x.l = num(c.get("l"), 4);
    x.r = ((int)num(c.get("r")) % 12 + 12) % 12;
    Value q = c.get("q");
    x.q = q.isStr() ? std::string(q.str()) : "maj";
    r.push_back(x);
  }
  std::sort(r.begin(), r.end(), [](const LaneChord& a, const LaneChord& b) { return a.b < b.b; });
  return r;
}

bool writeChordLane(song::Song& s, const std::vector<LaneChord>& lane, const char* label) {
  std::vector<LaneChord> L = lane;
  std::sort(L.begin(), L.end(), [](const LaneChord& a, const LaneChord& b) { return a.b < b.b; });
  std::vector<Value> out;
  for (const LaneChord& c : L) {
    fm::ObjBuilder o;
    o.set(K("b"), N(c.b));
    o.set(K("l"), N(c.l));
    o.set(K("r"), N(c.r));
    o.set(K("q"), Str(c.q));
    out.push_back(o.build());
  }
  fm::Tx t = s.store().begin(label);
  t.set({Seg::key(K("chords"))}, fm::makeArr(std::move(out)));
  return t.commit();
}

}  // namespace fn::midiwin
