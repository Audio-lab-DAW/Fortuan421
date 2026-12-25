// Fortuan Native (task NUI stage 11): the clip launcher's data (S.ses = {v:1, sc:[{id,n}], sl:{trackId:{sceneId:clip}}, q})
// and its edits. Same shapes as the page (ftF8*): a slot clip is a normal clip with start 0 whose len is its loop length;
// a scene with dock:true (older songs: named "Dock N") was made by docking a clip. Every edit is one undo step in the stage 2 store.
#include <algorithm>
#include <cmath>

#include "edits.h"
#include "json.h"
#include "scene.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value N(double d) { return Value::num(d); }
Value Str(std::string_view s) { return Value::str(s); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, K(k)); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::string text(const Value& v) {
  if (v.isStr()) return std::string(v.str());
  if (v.isNum()) { std::string o; fm::json::writeNumber(o, v.num()); return o; }
  return "";
}
std::vector<Value> items(const Value& a) {
  std::vector<Value> r;
  for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i));
  return r;
}
std::string rid() { return fm::edits::newId(); }
fm::Path sesP() { return {Seg::key(K("ses"))}; }

Value emptySes() {
  fm::ObjBuilder o;
  o.set(K("v"), N(1));
  o.set(K("sc"), fm::emptyArr());
  o.set(K("sl"), fm::emptyObj());
  return o.build();
}
Value sesOf(const Value& root) {
  Value s = root.get("ses");
  if (!s.isObj() || !s.get("sc").isArr()) return emptySes();
  if (!s.get("sl").isObj()) s = with(s, "sl", fm::emptyObj());
  return s;
}
// puts (or with a null clip removes) one slot; empty rows are dropped as the page's ftF8Done does
Value setSlotIn(Value s, const std::string& track, const std::string& scene, const Value& clip, bool remove) {
  Value sl = s.get("sl");
  Value row = sl.get(track.c_str());
  if (!row.isObj()) row = fm::emptyObj();
  row = remove ? without(row, scene.c_str()) : with(row, scene.c_str(), clip);
  bool empty = row.obj() && row.obj()->size() == 0;
  sl = empty ? without(sl, track.c_str()) : with(sl, track.c_str(), row);
  return with(s, "sl", sl);
}
Value slotClip(const Value& c, double len = -1) {
  Value x = c;
  x = with(x, "id", Str("c" + rid()));
  x = with(x, "start", N(0));
  if (len > 0) x = with(x, "len", N(len));
  for (const char* k : {"rg", "rgL", "rgO", "link"}) if (x.find(k)) x = without(x, k);
  return x;
}
Value newScene(const std::string& id, const std::string& name, bool dock = false) {
  fm::ObjBuilder o;
  o.set(K("id"), Str(id));
  o.set(K("n"), Str(name));
  if (dock) o.set(K("dock"), Value::boolean(true));
  return o.build();
}
bool dockName(const std::string& n) { return n.rfind("Dock ", 0) == 0; }
bool dockScene(const Value& sc) { const Value d = sc.get("dock"); return d.isNull() ? dockName(text(sc.get("n"))) : fm::scene::truthy(d); }
// a scene name nobody has yet: "Verse", "Verse 2", "Verse 3"
std::string freeName(const std::vector<Value>& sc, const std::string& want) {
  auto taken = [&](const std::string& n) { for (const Value& v : sc) if (text(v.get("n")) == n) return true; return false; };
  std::string n = want.empty() ? "Scene " + std::to_string(sc.size() + 1) : want;
  for (int i = 2; taken(n); ++i) n = (want.empty() ? "Scene" : want) + " " + std::to_string(i);
  return n;
}
bool isMidi(const Value& c) { return c.get("notes").isArr(); }
// the pieces of a track's clips between a and b (clips crossing an edge are cut there)
std::vector<Value> piecesIn(const std::vector<Value>& clips, double a, double b, const TempoMap& tempo) {
  std::vector<Value> r;
  for (Value c : clips) {
    double s = num(c.get("start")), e = s + num(c.get("len"), 4);
    if (fm::scene::truthy(c.get("mute")) || s >= b - 1e-6 || e <= a + 1e-6) continue;
    Value l, m;
    if (s < a - 1e-6) { cutClipBy(c, a - s, l, m, tempo); c = m; s = a; }
    if (e > b + 1e-6) { cutClipBy(c, b - s, l, m, tempo); c = l; }
    r.push_back(c);
  }
  std::sort(r.begin(), r.end(), [](const Value& x, const Value& y) { return num(x.get("start")) < num(y.get("start")); });
  return r;
}
// one track's clips between a and b as one slot clip: MIDI pieces merge into a loop of the range's length, audio keeps its first piece
Value grab(const std::vector<Value>& clips, bool midiTrack, double a, double b, const TempoMap& tempo) {
  std::vector<Value> P = piecesIn(clips, a, b, tempo);
  if (P.empty() || isMidi(P[0]) != midiTrack) return Value();
  Value k = slotClip(P[0]);
  if (!midiTrack) return k;
  const double L = b - a;
  std::vector<Value> notes;
  for (const Value& c : P) {
    const double off = num(c.get("off")), len = num(c.get("len"), 4), at = num(c.get("start")) - off - a;
    for (const Value& n : items(c.get("notes"))) {
      const double s = num(n.get("s"));
      if (s < off || s >= off + len) continue;
      const double t = std::max(0.0, at + s);
      if (t >= L - 1e-9) continue;
      notes.push_back(with(with(n, "s", N(std::round(t * 1e6) / 1e6)), "l", N(std::round(std::min({num(n.get("l"), 0.25), off + len - s, L - t}) * 1e6) / 1e6)));
    }
  }
  const bool whole = P.size() == 1 && std::fabs(num(P[0].get("start")) - a) < 1e-6 && num(P[0].get("off")) == 0;
  if (!whole) k = without(without(k, "env"), "envL");
  return with(with(with(k, "off", N(0)), "len", N(L)), "notes", fm::makeArr(std::move(notes)));
}
// a slot clip or a parked clip as a song clip at a beat (without its launch options)
Value songClip(const Value& slot, double at) {
  Value k = with(slotClip(bakeLoopEnv(slot, 0)), "start", N(at));
  for (const char* key : {"pm", "lg", "q", "fa", "mute"}) if (k.find(key)) k = without(k, key);
  return k;
}
// a slot clip laid into a track's clips at a beat; what was there in its range is cut away
std::vector<Value> laid(const std::vector<Value>& clips, const Value& slot, double at, const TempoMap& tempo) {
  const double e = at + num(slot.get("len"), 4);
  std::vector<Value> r;
  for (const Value& c : clips) {
    const double s = num(c.get("start")), end = s + num(c.get("len"), 4);
    if (s >= e - 1e-6 || end <= at + 1e-6) { r.push_back(c); continue; }
    Value l, m;
    if (s < at - 1e-6) { cutClipBy(c, at - s, l, m, tempo); r.push_back(l); }
    if (end > e + 1e-6) { cutClipBy(c, e - s, l, m, tempo); r.push_back(m); }
  }
  r.push_back(songClip(slot, at));
  return r;
}
fm::Path clipsP(int ti) { return {Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}; }
Value dropAt(const Value& clips, int i) {
  std::vector<Value> cl = items(clips);
  cl.erase(cl.begin() + i);
  return fm::makeArr(std::move(cl));
}
// a copy of the clip as a loop of the track: the first dock scene where the track is free, else a new "Dock N"
Value dockIn(Value s, const std::string& track, const Value& c, std::string& scene) {
  std::vector<Value> sc = items(s.get("sc"));
  int nDock = 0;
  scene.clear();
  for (const Value& v : sc) {
    const std::string n = text(v.get("n"));
    if (dockName(n)) nDock = std::max(nDock, std::atoi(n.c_str() + 5));
    if (!dockScene(v)) continue;
    if (scene.empty() && !s.get("sl").get(track.c_str()).get(text(v.get("id")).c_str()).isObj()) scene = text(v.get("id"));
  }
  if (scene.empty()) {
    scene = "sc" + rid();
    sc.push_back(newScene(scene, "Dock " + std::to_string(nDock + 1), true));
    s = with(s, "sc", fm::makeArr(std::move(sc)));
  }
  return setSlotIn(s, track, scene, without(slotClip(c), "mute"), false);
}
}  // namespace

void Song::readSes() {
  ses = Session();
  Value S = fStore.root().get("ses");
  if (!S.isObj()) return;
  ses.q = num(S.get("q"), 1);
  Value sc = S.get("sc");
  for (size_t i = 0; i < sc.size(); ++i) ses.scenes.push_back({text(sc.at(i).get("id")), text(sc.at(i).get("n")), fm::scene::truthy(sc.at(i).get("keep")), dockScene(sc.at(i))});
  Value sl = S.get("sl");
  if (const fm::ObjRep* o = sl.obj())
    for (uint32_t i = 0; i < o->size(); ++i) {
      std::string tid(fm::Keys::get().text(o->keyAt(i)));
      Value row = o->valAt(i);
      const fm::ObjRep* r = row.obj();
      if (!r) continue;
      for (uint32_t j = 0; j < r->size(); ++j) {
        std::string sid(fm::Keys::get().text(r->keyAt(j)));
        Value c = r->valAt(j);
        if (!c.isObj()) continue;
        SlotClip x;
        static_cast<Clip&>(x) = clipFrom(c);
        x.press = text(c.get("pm"));
        if (x.press != "re" && x.press != "tog" && x.press != "hold") x.press.clear();
        x.takeOver = text(c.get("lg"));
        x.q = num(c.get("q"), SlotClip::kGlobalQ);
        Value fa = c.get("fa");
        x.then = text(fa.get("a"));
        x.orThen = text(fa.get("b"));
        x.loops = std::clamp((int)num(fa.get("n"), 1), 1, 64);
        x.chance = std::clamp(num(fa.get("p"), 100), 0.0, 100.0);
        ses.slots[tid][sid] = std::move(x);
      }
    }
}

std::string Song::addScene(const std::string& name) {
  fm::Tx t = tx("Add scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  std::string id = "sc" + rid();
  sc.push_back(newScene(id, freeName(sc, name)));
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit() ? id : "";
}

static int sceneIdx(const std::vector<Value>& sc, const std::string& id) {
  for (size_t i = 0; i < sc.size(); ++i) if (text(sc[i].get("id")) == id) return (int)i;
  return -1;
}

bool Song::renameScene(const std::string& id, const std::string& name) {
  fm::Tx t = tx("Rename scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, id);
  if (i < 0) return false;
  const bool dock = dockScene(sc[i]);  // the name does not decide what it is
  sc[i] = with(sc[i], "n", Str(name));
  if (dockScene(sc[i]) != dock) sc[i] = with(sc[i], "dock", Value::boolean(dock));
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit();
}

bool Song::deleteScene(const std::string& id) {
  fm::Tx t = tx("Delete scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, id);
  if (i < 0) return false;
  sc.erase(sc.begin() + i);
  s = with(s, "sc", fm::makeArr(std::move(sc)));
  Value sl = s.get("sl");
  if (const fm::ObjRep* o = sl.obj()) {
    std::vector<std::string> tids;
    for (uint32_t k = 0; k < o->size(); ++k) tids.push_back(std::string(fm::Keys::get().text(o->keyAt(k))));
    for (const std::string& tid : tids) s = setSlotIn(s, tid, id, Value(), true);
  }
  t.set(sesP(), s);
  return t.commit();
}

bool Song::moveScene(const std::string& id, int dir) {
  fm::Tx t = tx("Move scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  const int i = sceneIdx(sc, id);
  int j = i + dir;
  while (i >= 0 && j >= 0 && j < (int)sc.size() && dockScene(sc[j]) != dockScene(sc[i])) j += dir;  // past what is shown elsewhere
  if (i < 0 || j < 0 || j >= (int)sc.size()) return false;
  std::swap(sc[i], sc[j]);
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit();
}

std::string Song::duplicateScene(const std::string& id) {
  fm::Tx t = tx("Duplicate scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, id);
  if (i < 0) return "";
  std::string nid = "sc" + rid();
  sc.insert(sc.begin() + i + 1, with(with(sc[i], "id", Str(nid)), "n", Str(freeName(sc, text(sc[i].get("n"))))));
  s = with(s, "sc", fm::makeArr(std::move(sc)));
  std::vector<std::pair<std::string, Value>> add;
  if (const fm::ObjRep* r = s.get("sl").obj())
    for (uint32_t k = 0; k < r->size(); ++k) {
      Value c = r->valAt(k).get(id.c_str());
      if (c.isObj()) add.push_back({std::string(fm::Keys::get().text(r->keyAt(k))), slotClip(c)});
    }
  for (auto& [tid, c] : add) s = setSlotIn(s, tid, nid, c, false);
  t.set(sesP(), s);
  return t.commit() ? nid : "";
}

int Song::scenesFromSections() {
  fm::Tx t = tx("Scenes from sections", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  std::vector<Section> L = sections;
  std::sort(L.begin(), L.end(), [](const Section& x, const Section& y) { return x.start < y.start; });
  for (const Section& x : L) {
    const std::string id = "sc" + rid();
    sc.push_back(newScene(id, freeName(sc, x.name.empty() ? "Scene" : x.name)));
    for (const Track& k : tracks) {
      if (k.bus) continue;
      Value c = grab(songClips(k.id), k.kind != "audio", x.start, x.start + x.len, tempo);
      if (c.isObj()) s = setSlotIn(s, k.id, id, c, false);
    }
  }
  if (L.empty()) return 0;
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit() ? (int)L.size() : 0;
}

std::string Song::captureScene(double a, double b, const std::vector<std::string>& only, const std::string& name, int* clips) {
  if (clips) *clips = 0;
  if (!(b > a)) return "";
  fm::Tx t = tx("Capture as a scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  const std::string id = "sc" + rid();
  int n = 0;
  for (const Track& k : tracks) {
    if (k.bus || (!only.empty() && std::find(only.begin(), only.end(), k.id) == only.end())) continue;
    Value c = grab(songClips(k.id), k.kind != "audio", a, b, tempo);
    if (c.isObj()) { s = setSlotIn(s, k.id, id, c, false); ++n; }
  }
  if (!n) return "";
  sc.push_back(newScene(id, freeName(sc, name)));
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  if (clips) *clips = n;
  return t.commit() ? id : "";
}

bool Song::fits(int track, const Clip& c) const {
  return track >= 0 && track < (int)tracks.size() && !tracks[track].bus && (tracks[track].kind != "audio") == c.midi;
}

bool Song::newSlotClip(const std::string& track, const std::string& scene, double len) {
  int ti = trackIndex(track);
  if (ti < 0 || tracks[ti].bus || tracks[ti].kind == "audio") return false;
  fm::Tx t = tx("New clip in a slot", false);
  Value s = sesOf(t.root());
  if (sceneIdx(items(s.get("sc")), scene) < 0) return false;
  fm::ObjBuilder o;
  o.set(K("id"), Str("c" + rid()));
  o.set(K("name"), Str("Clip"));
  o.set(K("start"), N(0));
  o.set(K("len"), N(std::max(1.0, len)));
  o.set(K("off"), N(0));
  o.set(K("notes"), fm::emptyArr());
  t.set(sesP(), setSlotIn(s, track, scene, o.build(), false));
  return t.commit();
}

static Value noteOf(const Note& n) {
  auto r5 = [](double d) { return N(std::round(d * 1e5) / 1e5); };
  fm::ObjBuilder o;
  o.set(K("id"), Str(rid()));
  o.set(K("p"), N(n.p));
  o.set(K("s"), r5(n.s));
  o.set(K("l"), r5(n.l));
  o.set(K("v"), N(std::round(n.v * 1000) / 1000));
  return o.build();
}

bool Song::recordSlot(const std::string& track, const std::string& scene, const std::string& name, double len) {
  const int ti = trackIndex(track);
  if (ti < 0 || tracks[ti].bus || tracks[ti].kind == "audio") return false;
  fm::Tx t = tx("Record into a slot", false);
  Value s = sesOf(t.root());
  if (sceneIdx(items(s.get("sc")), scene) < 0) return false;
  fm::ObjBuilder o;
  o.set(K("id"), Str("c" + rid()));
  o.set(K("name"), Str(name));
  o.set(K("start"), N(0));
  o.set(K("len"), N(len));
  o.set(K("off"), N(0));
  o.set(K("notes"), fm::emptyArr());
  o.set(K("rec"), N(1));
  o.set(K("lg"), Str("start"));              // the take begins at its first beat whatever played before
  if (ses.q <= 0) o.set(K("q"), N(1));       // and on a bar
  t.set(sesP(), setSlotIn(s, track, scene, o.build(), false));
  return t.commit();
}

bool Song::setSlotTake(const std::string& track, const std::string& scene, const std::vector<Note>& notes, double len, bool done) {
  Value c = slotValue(track, scene);
  if (!c.isObj()) return false;
  std::vector<Value> ns;
  for (const Note& n : notes)
    if (n.s < len - 1e-6) { Note k = n; k.l = (float)std::min<double>(k.l, len - k.s); ns.push_back(noteOf(k)); }
  c = with(with(c, "notes", fm::makeArr(std::move(ns))), "len", N(len));
  if (done) c = without(without(without(c, "rec"), "lg"), "q");
  if (undoLabel() == "Record into a slot") amendNext();
  fm::Tx t = tx("Record into a slot", false);
  t.set(sesP(), setSlotIn(sesOf(t.root()), track, scene, c, false));
  return t.commit();
}

bool Song::setSlotSound(const std::string& track, const std::string& scene, const std::string& buf, const std::string& name, double len) {
  const int ti = trackIndex(track);
  const auto a = audio.find(buf);
  if (ti < 0 || tracks[ti].bus || tracks[ti].kind != "audio" || a == audio.end() || a->second.sr <= 0 || !(len > 0)) return false;
  fm::Tx t = tx("Record into a slot", false);
  Value s = sesOf(t.root());
  if (sceneIdx(items(s.get("sc")), scene) < 0) return false;
  fm::ObjBuilder o;
  o.set(K("id"), Str("c" + rid()));
  o.set(K("name"), Str(name));
  o.set(K("start"), N(0));
  o.set(K("len"), N(len));
  o.set(K("off"), N(0));
  o.set(K("buf"), Str(buf));
  o.set(K("dur"), N((double)a->second.len / a->second.sr));
  t.set(sesP(), setSlotIn(s, track, scene, o.build(), false));
  return t.commit();
}

bool Song::addSlotNote(const std::string& track, const std::string& scene, const Note& n) {
  Value c = slotValue(track, scene);
  if (!c.isObj() || !c.get("notes").isArr()) return false;
  std::vector<Value> ns = items(c.get("notes"));
  Note k = n;
  k.s += (float)num(c.get("off"));
  ns.push_back(noteOf(k));
  if (undoLabel() == "Overdub") amendNext();
  fm::Tx t = tx("Overdub", false);
  t.set(sesP(), setSlotIn(sesOf(t.root()), track, scene, with(c, "notes", fm::makeArr(std::move(ns))), false));
  return t.commit();
}

bool Song::slotFromClip(const std::string& clipId, const std::string& scene, bool move, const std::string& toTrack) {
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return false;
  const std::string to = toTrack.empty() ? tracks[ti].id : toTrack;
  if (!fits(trackIndex(to), tracks[ti].clips[ci])) return false;
  fm::Tx t = tx(move ? "Move clip to a slot" : "Copy clip to a slot", false);
  Value root = t.root();
  Value c = root.get("tracks").at(ti).get("clips").at(ci);
  Value s = sesOf(root);
  if (sceneIdx(items(s.get("sc")), scene) < 0) return false;
  t.set(sesP(), setSlotIn(s, to, scene, slotClip(c), false));
  if (move) {
    std::vector<Value> cl = items(root.get("tracks").at(ti).get("clips"));
    cl.erase(cl.begin() + ci);
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}, fm::makeArr(std::move(cl)));
  }
  return t.commit();
}

bool Song::clearSlot(const std::string& track, const std::string& scene) {
  if (!ses.slot(track, scene)) return false;
  fm::Tx t = tx("Clear slot", false);
  t.set(sesP(), setSlotIn(sesOf(t.root()), track, scene, Value(), true));
  return t.commit();
}

bool Song::setSlotLen(const std::string& track, const std::string& scene, double len) {
  if (!ses.slot(track, scene)) return false;
  fm::Tx t = tx("Slot loop length", false);
  Value s = sesOf(t.root());
  Value c = s.get("sl").get(track.c_str()).get(scene.c_str());
  t.set(sesP(), setSlotIn(s, track, scene, with(c, "len", N(std::max(0.25, len))), false));
  return t.commit();
}

bool Song::setQuant(double q) {
  fm::Tx t = tx("Launch quantise", false);
  t.set(sesP(), with(sesOf(t.root()), "q", N(q)));
  return t.commit();
}

bool Song::moveSlot(const std::string& track, const std::string& from, const std::string& to, bool copy, const std::string& toTrack) {
  const std::string tt = toTrack.empty() ? track : toTrack;
  const SlotClip* src = ses.slot(track, from);
  if ((from == to && tt == track) || !src || !fits(trackIndex(tt), *src)) return false;
  fm::Tx t = tx(copy ? "Copy slot" : "Move slot", false);
  Value s = sesOf(t.root());
  Value c = s.get("sl").get(track.c_str()).get(from.c_str());
  if (sceneIdx(items(s.get("sc")), to) < 0 || !c.isObj()) return false;
  if (!copy) s = setSlotIn(s, track, from, Value(), true);
  s = setSlotIn(s, tt, to, copy ? slotClip(c) : c, false);
  t.set(sesP(), s);
  return t.commit();
}

bool Song::setSlotName(const std::string& track, const std::string& scene, const std::string& name) {
  if (!ses.slot(track, scene)) return false;
  fm::Tx t = tx("Rename clip", false);
  Value s = sesOf(t.root());
  Value c = s.get("sl").get(track.c_str()).get(scene.c_str());
  t.set(sesP(), setSlotIn(s, track, scene, with(c, "name", Str(name)), false));
  return t.commit();
}

std::string Song::dockClip(const std::string& clipId, const std::string& toTrack, bool move) {
  int ti, ci;
  if (!findClip(clipId, ti, ci)) return "";
  const std::string to = toTrack.empty() ? tracks[ti].id : toTrack;
  if (!fits(trackIndex(to), tracks[ti].clips[ci])) return "";
  fm::Tx t = tx(move ? "Move clip to the loop dock" : "Park clip in the loop dock", false);
  Value root = t.root(), c = root.get("tracks").at(ti).get("clips").at(ci);
  std::string scene;
  t.set(sesP(), dockIn(sesOf(root), to, c, scene));
  if (move) t.set(clipsP(ti), dropAt(root.get("tracks").at(ti).get("clips"), ci));
  return t.commit() ? scene : "";
}

bool Song::dockMove(const std::string& track, const std::string& scene, const std::string& toTrack) {
  const SlotClip* k = ses.slot(track, scene);
  if (!k || track == toTrack || !fits(trackIndex(toTrack), *k)) return false;
  Value c = slotValue(track, scene);
  fm::Tx t = tx("Move loop", false);
  std::string to;
  t.set(sesP(), dockIn(setSlotIn(sesOf(t.root()), track, scene, Value(), true), toTrack, c, to));
  return t.commit();
}

bool Song::emptyDock() {
  if (!ses.anyDock()) return false;
  fm::Tx t = tx("Empty the loop dock", false);
  Value s = sesOf(t.root());
  std::vector<Value> keep;
  for (const Value& v : items(s.get("sc"))) {
    if (!dockScene(v)) { keep.push_back(v); continue; }
    for (const Track& k : tracks) if (ses.slot(k.id, text(v.get("id")))) s = setSlotIn(s, k.id, text(v.get("id")), Value(), true);
  }
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(keep))));
  return t.commit();
}

bool Song::loopToSong(const std::string& track, const std::string& scene, const std::string& toTrack, double at) {
  const SlotClip* k = ses.slot(track, scene);
  const int ti = trackIndex(toTrack);
  if (!k || !fits(ti, *k)) return false;
  Value c = slotValue(track, scene);
  fm::Tx t = tx("Copy loop into the song", false);
  std::vector<Value> cl = items(t.root().get("tracks").at(ti).get("clips"));
  cl.push_back(songClip(c, at));
  t.set(clipsP(ti), fm::makeArr(std::move(cl)));
  return t.commit();
}

// ---- the Stash: clips kept out of the song (the Browser's Stash tab)

namespace {
fm::Path shelfP() { return {Seg::key(K("shelf"))}; }
Value stashedOf(const std::string& id, const Value& clip, double at, const std::string& track) {
  Value c = slotClip(clip);
  for (const char* k : {"mute", "tie", "lock"}) if (c.find(k)) c = without(c, k);  // a clip of its own
  fm::ObjBuilder o;
  o.set(K("id"), Str(id));
  o.set(K("at"), N(at));
  o.set(K("c"), c);
  o.set(K("tk"), Str(track));
  return o.build();
}
int stashedIdx(const std::vector<Value>& L, const std::string& id) {
  for (size_t i = 0; i < L.size(); ++i) if (text(L[i].get("id")) == id) return (int)i;
  return -1;
}
}  // namespace

void Song::readShelf() {
  shelf.clear();
  Value S = fStore.root().get("shelf");
  for (size_t i = 0; i < S.size(); ++i) {
    Value v = S.at(i);
    if (!v.isObj() || !v.get("c").isObj()) continue;
    Parked p;
    p.id = text(v.get("id"));
    p.track = text(v.get("tk"));
    p.home = v.get("at").isNum();
    p.at = std::max(0.0, num(v.get("at")));
    p.clip = clipFrom(v.get("c"));
    p.span = p.clip.len;
    if (const Value r = v.get("rep"); r.isObj() && num(r.get("l")) > 0) {
      p.span = std::max(p.span, num(r.get("len")));
      p.times = p.span / num(r.get("l"));
    }
    shelf.push_back(std::move(p));
  }
}

// a clip with its repeats is one entry: the whole repeat, and in "rep" how it was laid out
std::vector<std::string> Song::stashClips(const std::vector<std::string>& clipIds, bool copy) {
  std::vector<std::string> made, gone;
  std::vector<std::pair<int, std::vector<std::string>>> todo;  // track, the clip or its repeats
  for (const std::string& id : clipIds) {
    int ti, ci;
    if (std::find(gone.begin(), gone.end(), id) != gone.end() || !findClip(id, ti, ci) || (!copy && held(id))) continue;
    todo.push_back({ti, chainOf(id)});
    gone.insert(gone.end(), todo.back().second.begin(), todo.back().second.end());
  }
  if (todo.empty()) return made;
  auto startOf = [this](const std::string& id) { int t, c; return findClip(id, t, c) ? tracks[(size_t)t].clips[(size_t)c].start : 0.0; };
  std::stable_sort(todo.begin(), todo.end(), [&](const auto& a, const auto& b) { return a.first != b.first ? a.first < b.first : startOf(a.second[0]) < startOf(b.second[0]); });
  const std::string many = std::to_string(todo.size()) + " clips";
  const std::string label = todo.size() == 1 ? (copy ? "Copy clip to the Stash" : "Stash clip") : copy ? "Copy " + many + " to the Stash" : "Stash " + many;
  fm::Tx t = tx(label.c_str(), false);
  std::vector<Value> L = items(t.root().get("shelf"));
  for (const auto& [ti, ids] : todo) {
    made.push_back(rid());
    Repeats r;
    if (ids.size() > 1 && !held(ids[0]) && openRepeats(ids[0], r)) {
      fm::ObjBuilder o;
      for (const auto& [k, v] : {std::pair<const char*, double>{"l", r.l}, {"o", r.o}, {"p", r.p - r.a}, {"len", r.b - r.a}, {"fi", r.fi}, {"fo", r.fo}}) o.set(K(k), N(v));
      L.push_back(with(stashedOf(made.back(), with(with(r.tmpl, "len", N(r.l)), "off", N(r.o)), r.a, tracks[(size_t)ti].id), "rep", o.build()));
    } else L.push_back(stashedOf(made.back(), clipValue(ids[0]), startOf(ids[0]), tracks[(size_t)ti].id));
  }
  t.set(shelfP(), fm::makeArr(std::move(L)));
  if (!copy)
    for (size_t i = 0; i < tracks.size(); ++i) {  // each track once, without those that went
      if (std::none_of(todo.begin(), todo.end(), [&](const auto& q) { return q.first == (int)i; })) continue;
      std::vector<Value> keep;
      for (const Value& c : items(t.root().get("tracks").at(i).get("clips")))
        if (std::find(gone.begin(), gone.end(), text(c.get("id"))) == gone.end()) keep.push_back(c);
      t.set(clipsP((int)i), fm::makeArr(std::move(keep)));
    }
  if (!t.commit()) made.clear();
  return made;
}

bool Song::removeStashed(const std::string& id) {
  if (shelf.empty()) return false;
  fm::Tx t = tx(id.empty() ? "Empty the Stash" : "Delete from the Stash", false);
  std::vector<Value> L;
  if (!id.empty()) {
    L = items(t.root().get("shelf"));
    const int i = stashedIdx(L, id);
    if (i < 0) return false;
    L.erase(L.begin() + i);
  }
  t.set(shelfP(), fm::makeArr(std::move(L)));
  return t.commit();
}

bool Song::renameStashed(const std::string& id, const std::string& name) {
  fm::Tx t = tx("Rename stashed clip", false);
  std::vector<Value> L = items(t.root().get("shelf"));
  const int i = stashedIdx(L, id);
  if (i < 0) return false;
  L[i] = with(L[i], "c", with(L[i].get("c"), "name", Str(name)));
  t.set(shelfP(), fm::makeArr(std::move(L)));
  return t.commit();
}

std::string Song::unstash(const std::string& id, const std::string& track, double at, bool keep) {
  const int ti = trackIndex(track);
  const std::vector<Value> L = items(value().get("shelf"));
  const int i = stashedIdx(L, id);
  if (i < 0 || ti < 0 || !fits(ti, clipFrom(L[(size_t)i].get("c")))) return "";
  const char* label = keep ? "Copy stashed clip into the song" : "Take clip out of the Stash";
  const size_t steps = history().undoSteps().size();
  at = std::max(0.0, at);
  const Value k = songClip(L[(size_t)i].get("c"), at), rep = L[(size_t)i].get("rep");
  std::string made = text(k.get("id"));
  if (const double l = num(rep.get("l")), len = num(rep.get("len")); l > 0 && len > 0) {
    Repeats r;
    r.track = ti;
    r.tmpl = k;
    r.l = l;
    r.o = num(rep.get("o"));
    r.p = at + num(rep.get("p"));
    r.fi = num(rep.get("fi"));
    r.fo = num(rep.get("fo"));
    r.rg = "rg" + rid();
    if (!layRepeats(r, at, at + len, false, label) || r.ids.empty()) return "";
    made = r.ids[0];
  } else {
    fm::Tx t = tx(label, false);
    std::vector<Value> cl = items(t.root().get("tracks").at(ti).get("clips"));
    cl.push_back(k);
    t.set(clipsP(ti), fm::makeArr(std::move(cl)));
    if (!t.commit()) return "";
  }
  if (!keep) {
    fm::Tx t = tx(label, false);
    std::vector<Value> rest = items(t.root().get("shelf"));
    if (const int j = stashedIdx(rest, id); j >= 0) rest.erase(rest.begin() + j);
    t.set(shelfP(), fm::makeArr(std::move(rest)));
    t.commit();
    squashSince(steps, label);
  }
  return made;
}

bool Song::stashHome(const std::string& id, std::string* track, double* at) const {
  for (const Parked& p : shelf) {
    if (p.id != id) continue;
    const int ti = trackIndex(p.track);
    if (!p.home || ti < 0 || !fits(ti, p.clip)) return false;
    if (track) *track = p.track;
    if (at) *at = p.at;
    return true;
  }
  return false;
}

bool Song::placeScene(const std::string& scene, double at) {
  fm::Tx t = tx("Place scene in the song", false);
  bool any = false;
  for (size_t ti = 0; ti < tracks.size(); ++ti) {
    Value c = slotValue(tracks[ti].id, scene);
    if (!c.isObj()) continue;
    t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}, fm::makeArr(laid(songClips(tracks[ti].id), c, std::max(0.0, at), tempo)));
    any = true;
  }
  return any && t.commit();
}

bool Song::placeSlot(const std::string& track, const std::string& scene, double at) {
  const int ti = trackIndex(track);
  Value c = slotValue(track, scene);
  if (ti < 0 || !c.isObj()) return false;
  fm::Tx t = tx("Place clip in the song", false);
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}, fm::makeArr(laid(songClips(track), c, std::max(0.0, at), tempo)));
  return t.commit();
}

bool Song::layLoop(const std::string& track, const std::string& scene, double a, double b) {
  const int ti = trackIndex(track);
  const Value c = slotValue(track, scene);
  const double L = num(c.get("len"), 4);
  if (ti < 0 || !c.isObj() || !(b > a) || !(L > 1e-3)) return false;
  fm::Tx t = tx("Launcher recording", false);
  std::vector<Value> cl = songClips(track);
  for (double at = a; at < b - 1e-6; at += L) {
    Value k = c, rest;
    k = bakeLoopEnv(c, at - a);
    if (at + L > b + 1e-6) { const Value whole = k; cutClipBy(whole, b - at, k, rest, tempo); }
    cl = laid(cl, k, at, tempo);
  }
  t.set({Seg::key(K("tracks")), Seg::idx((uint32_t)ti), Seg::key(K("clips"))}, fm::makeArr(std::move(cl)));
  return t.commit();
}

std::string Song::duplicateSlotNext(const std::string& track, const std::string& scene) {
  Value c = slotValue(track, scene);
  if (!c.isObj()) return "";
  fm::Tx t = tx("Duplicate into the next scene", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  const int from = sceneIdx(sc, scene);
  if (from < 0) return "";
  const bool dock = dockScene(sc[(size_t)from]);
  size_t i = (size_t)from + 1;
  while (i < sc.size() && dockScene(sc[i]) != dock) ++i;
  std::string to;
  if (i < sc.size()) to = text(sc[i].get("id"));
  else {
    to = "sc" + rid();
    sc.push_back(newScene(to, freeName(sc, dock ? "Dock " + std::to_string(sc.size() + 1) : ""), dock));
    s = with(s, "sc", fm::makeArr(std::move(sc)));
  }
  t.set(sesP(), setSlotIn(s, track, to, slotClip(c), false));
  return t.commit() ? to : "";
}

bool Song::putSlot(const std::string& track, const std::string& scene, const Value& clip, const char* label, bool live) {
  fm::Tx t = tx(label, live);
  t.set(sesP(), setSlotIn(sesOf(t.root()), track, scene, clip, false));
  return done(t, live);
}

bool Song::setSlotKey(const std::string& track, const std::string& scene, const char* key, Value v) {
  Value c = slotValue(track, scene);
  if (!c.isObj()) return false;
  fm::Tx t = tx("Launch options", false);
  t.set(sesP(), setSlotIn(sesOf(t.root()), track, scene, v.isNull() ? without(c, key) : with(c, key, v), false));
  return t.commit();
}

bool Song::setSlotPress(const std::string& track, const std::string& scene, const std::string& mode) {
  return setSlotKey(track, scene, "pm", mode == (ses.dockScene(scene) ? "tog" : "re") ? Value() : Str(mode));  // the scene's own way is not written
}

bool Song::setSlotFollow(const std::string& track, const std::string& scene, const std::string& then, const std::string& orThen, double chance, int loops) {
  if (then.empty() && orThen.empty()) return setSlotKey(track, scene, "fa", Value());
  fm::ObjBuilder o;
  o.set(K("a"), Str(then));
  o.set(K("n"), N(std::clamp(loops, 1, 64)));
  if (!orThen.empty()) o.set(K("b"), Str(orThen));
  if (chance < 100) o.set(K("p"), N(std::round(std::max(0.0, chance))));
  return setSlotKey(track, scene, "fa", o.build());
}

bool Song::setSceneKeep(const std::string& scene, bool keep) {
  fm::Tx t = tx("Scene option", false);
  Value s = sesOf(t.root());
  std::vector<Value> sc = items(s.get("sc"));
  int i = sceneIdx(sc, scene);
  if (i < 0) return false;
  sc[i] = keep ? with(sc[i], "keep", Value::boolean(true)) : without(sc[i], "keep");
  t.set(sesP(), with(s, "sc", fm::makeArr(std::move(sc))));
  return t.commit();
}

bool Song::findSlot(const std::string& clipId, std::string& track, std::string& scene) const {
  for (const auto& [t, row] : ses.slots) for (const auto& [s, c] : row) if (c.id == clipId) { track = t; scene = s; return true; }
  return false;
}
fm::Path Song::slotPath(const std::string& track, const std::string& scene) {
  return {Seg::key(K("ses")), Seg::key(K("sl")), Seg::key(K(track.c_str())), Seg::key(K(scene.c_str()))};
}

Value Song::slotValue(const std::string& track, const std::string& scene) const {
  return value().get("ses").get("sl").get(track.c_str()).get(scene.c_str());
}

}  // namespace fn::song
