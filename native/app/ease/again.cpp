// Fortuan Native: Do that again (Ilja, 24 Dec 2026, number 47). One key runs the last edit once more, on what is selected now.
// The last edit is the newest step of the undo history, so it does not matter how it was made:
//   a command or an entry of the clip menu   runs again (Reverse, Quantize, Transpose +1 octave, Duplicate ...)
//   a drag, a field, a knob                  is read from the step itself: the song before and after it. Fades, colours, volume,
//                                            pan and mute are set to the same value; gain, moves, lengths and notes change by
//                                            the same amount
// What is neither (an effect's knob, a drawn line) says that it can't be done again. Nothing here draws or keeps a timer.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <set>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "ease/daw_util.h"
#include "ease/ease.h"
#include "frame/frame.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "scene.h"

namespace fn::ease {
using fm::Value;
using ui::MenuItem;

namespace {
constexpr const char* kId = "edit.again";

struct Made {
  Value root;                     // the song after the edit; for a waiting one (it opened a window, or it renders) before it
  std::string cmd;                // a command, or
  std::vector<std::string> menu;  // the way to an entry of the clip menu
  bool same(const Made& o) const { return cmd == o.cmd && menu == o.menu; }
};
struct State {
  std::deque<Made> made;          // the newest first
  std::optional<Made> waits;
  Value before;
  int depth = 0;                  // a command that runs another one: the outer one counts
};

// they turn a switch over: on another clip that could do the opposite, so what the step did is read from the song
bool turnsOver(const std::string& id) {
  static const std::set<std::string> k = {"clip.mute", "track.mute", "track.solo", "edit.deactivate", "range.mute", "clip.rename", "track.rename", "edit.rename", "clip.note", "track.note"};
  return k.count(id) > 0;
}
bool never(const std::string& id) { return id == kId || id == "edit.undo" || id == "edit.redo" || id == "edit.undoHistory"; }

void began(State& st, const song::Song* S) { if (st.depth++ == 0) st.before = S ? S->history().root() : Value(); }
void ended(State& st, const song::Song* S, Made m) {
  if (st.depth <= 0 || --st.depth > 0) return;
  const Value was = std::move(st.before);
  st.before = Value();
  if (!S || was.isNull()) return;
  const Value now = S->history().root();
  if (now.sameNode(was)) { m.root = was; st.waits = std::move(m); return; }
  m.root = now;
  st.made.push_front(std::move(m));
  if (st.made.size() > 8) st.made.pop_back();
}

// ---------------------------------------------------------------- what a step did
struct Did {
  // clips
  double gain = 0, start = 0, len = 0, left = 0;  // by how much (left = the start edge was pulled)
  int rows = 0;                                   // tracks down
  std::map<std::string, Value> clip;              // set to (Null = taken away)
  double fi = -1, fo = -1;
  // notes
  int p = 0;
  double ns = 0, nl = 0, nv = 0;
  bool notes = false, someNotes = false;          // someNotes: not all of the clip, so it is about the selected ones
  // tracks
  std::map<std::string, Value> track;
  bool clips = false, tracks = false, ok = true;
};

std::string idOf(const Value& v) { return v.get("id").isStr() ? std::string(v.get("id").str()) : ""; }
double numOf(const Value& v, double d = 0) { return v.isNum() ? v.num() : d; }
bool about(double a, double b) { return std::fabs(a - b) < 1e-4; }

// the names of what differs between two objects
std::vector<std::string> differs(const Value& a, const Value& b) {
  std::set<std::string> ks;
  for (const Value* v : {&a, &b}) if (const fm::ObjRep* o = v->obj()) for (uint32_t i = 0; i < o->size(); ++i) ks.insert(std::string(fm::keyText(o->keyAt(i))));
  std::vector<std::string> out;
  for (const std::string& k : ks) if (!a.get(k).sameNode(b.get(k)) && !fm::equal(a.get(k), b.get(k))) out.push_back(k);
  return out;
}

template <class T> void agree(Did& d, bool first, T& have, T v, bool larger = false) {
  if (first) have = v;
  else if (larger) { if (std::fabs((double)v) > std::fabs((double)have)) have = v; }  // some were stopped at the end of what is possible
  else if (!about((double)have, (double)v)) d.ok = false;
}
void put(Did& d, std::map<std::string, Value>& m, const std::string& k, const Value& v) {
  auto [it, fresh] = m.emplace(k, v);
  if (!fresh && !fm::equal(it->second, v)) d.ok = false;
}

void readNotes(Did& d, const Value& a, const Value& b) {
  const std::vector<song::Song::ENote> x = song::Song::notesFrom(a), y = song::Song::notesFrom(b);
  if (x.size() != y.size() || x.empty()) { d.ok = false; return; }
  bool all = true;
  for (size_t i = 0; i < x.size(); ++i) {
    const int p = y[i].p - x[i].p;
    const double s = y[i].s - x[i].s, l = y[i].l - x[i].l, v = y[i].v - x[i].v;
    if (x[i].m != y[i].m) { d.ok = false; return; }
    if (!p && about(s, 0) && about(l, 0) && about(v, 0)) { all = false; continue; }
    const bool first = !d.notes;
    if (first) { d.p = p; d.ns = s; d.nl = l; }
    else if (d.p != p || !about(d.ns, s) || !about(d.nl, l)) { d.ok = false; return; }
    agree(d, first, d.nv, v, true);
    d.notes = true;
  }
  if (!all) d.someNotes = true;
}

void readClip(Did& d, const Value& a, const Value& b, int rows) {
  static const std::set<std::string> kSet = {"mute", "color", "col", "note", "name", "fic", "foc", "fis", "fos", "fi", "fo", "pbr"};
  const std::vector<std::string> ks = differs(a, b);
  auto has = [&](const char* k) { return std::find(ks.begin(), ks.end(), k) != ks.end(); };
  const bool first = !d.clips;
  d.clips = true;
  double gain = 0, start = 0, len = 0, left = 0;
  for (const std::string& k : ks) {
    if (k == "gain") gain = numOf(b.get(k)) - numOf(a.get(k));
    else if (k == "start" || k == "len" || k == "off") continue;
    else if (k == "notes") readNotes(d, a.get(k), b.get(k));
    else if (k == "fi" || k == "fo") {
      double& f = k == "fi" ? d.fi : d.fo;
      f = std::max(f, numOf(b.get(k)));
    } else if (kSet.count(k)) put(d, d.clip, k, b.get(k));
    else d.ok = false;
  }
  const double ds = numOf(b.get("start")) - numOf(a.get("start")), dl = numOf(b.get("len"), 4) - numOf(a.get("len"), 4), doff = numOf(b.get("off")) - numOf(a.get("off"));
  if (has("len") && has("start") && about(ds, -dl)) left = ds;
  else if (has("len") && !has("start") && !has("off")) len = dl;
  else if (has("start") && !has("len") && !has("off")) start = ds;
  else if (has("len") || has("start") || !about(doff, 0)) d.ok = false;
  if (d.notes && has("len")) { len = 0; }  // the clip grew with its notes
  agree(d, first, d.gain, gain, true);
  agree(d, first, d.start, start);
  agree(d, first, d.len, len);
  agree(d, first, d.left, left);
  if (first) d.rows = rows;
  else if (d.rows != rows) d.ok = false;
}

Did read(const Value& a, const Value& b) {
  static const std::set<std::string> kTrack = {"color", "vol", "pan", "mute", "solo", "name", "note", "phase", "width", "fxByp", "frozen"};
  Did d;
  for (const std::string& k : differs(a, b)) if (k != "tracks" && k != "pautoL") d.ok = false;
  const Value A = a.get("tracks"), B = b.get("tracks");
  if (A.size() != B.size()) d.ok = false;
  if (!d.ok) return d;
  struct At { Value v; int t; };
  std::map<std::string, At> was, now;
  for (size_t i = 0; i < A.size() && d.ok; ++i) {
    const Value x = A.at(i), y = B.at(i);
    if (x.sameNode(y)) continue;
    if (idOf(x) != idOf(y)) { d.ok = false; break; }
    for (const std::string& k : differs(x, y)) {
      if (k == "clips") {
        const Value cx = x.get(k), cy = y.get(k);
        for (size_t j = 0; j < cx.size(); ++j) was[idOf(cx.at(j))] = {cx.at(j), (int)i};
        for (size_t j = 0; j < cy.size(); ++j) now[idOf(cy.at(j))] = {cy.at(j), (int)i};
      } else if (kTrack.count(k)) { d.tracks = true; put(d, d.track, k, y.get(k)); }
      else d.ok = false;
    }
  }
  if (was.size() != now.size()) d.ok = false;  // clips came or went
  for (auto& [id, w] : was) {
    auto it = now.find(id);
    if (it == now.end()) { d.ok = false; break; }
    if (w.t != it->second.t || !fm::equal(w.v, it->second.v)) readClip(d, w.v, it->second.v, it->second.t - w.t);
  }
  if (!d.clips && !d.tracks) d.ok = false;
  if (d.clips && d.tracks) d.ok = false;
  return d;
}

std::string signedNum(double v, const char* unit) {
  char b[48];
  std::snprintf(b, sizeof b, "%+.4g%s", std::round(v * 100) / 100, unit);
  return b;
}
std::string words(const Did& d, const std::string& label) {
  if (d.notes && d.p && about(d.ns, 0)) return "Transpose " + signedNum(d.p, "");
  if (d.clips && !d.notes && d.clip.empty() && d.fi < 0 && d.fo < 0) {
    const char* beats = about(std::fabs(d.start + d.len + d.left), 1) ? " beat" : " beats";
    if (d.gain) return "Gain " + signedNum(d.gain, " dB");
    if (d.start && !d.rows) return "Move " + signedNum(d.start, beats);
    if (d.len) return "Length " + signedNum(d.len, beats);
    if (d.left) return "Clip start " + signedNum(d.left, beats);
  }
  return label;
}

// ---------------------------------------------------------------- the same on what is selected now ("" = done, else why not)
std::string applyNotes(Screen* A, song::Song* S, const Did& d, const std::string& label) {
  ui::PianoRoll* R = A->pianoRoll();
  auto change = [&](std::vector<song::Song::ENote>& ns, const std::vector<int>* only) {
    for (size_t i = 0; i < ns.size(); ++i) {
      if (only && std::find(only->begin(), only->end(), (int)i) == only->end()) continue;
      song::Song::ENote& n = ns[i];
      n.p = std::clamp(n.p + d.p, 0, 127);
      n.s = std::max(0.0, n.s + d.ns);
      n.l = std::max(1.0 / 64, n.l + d.nl);
      n.v = std::clamp(n.v + d.nv, 0.01, 1.0);
    }
  };
  if (R && R->isOpen() && R->selCount()) {
    const std::vector<int> sel = R->selected();
    std::vector<song::Song::ENote> ns = S->clipNotes(R->clipId);
    if (sel.back() >= (int)ns.size()) return "Close the other clips in the note editor first";
    change(ns, &sel);
    if (!S->setClipNotes(R->clipId, ns, false, label.c_str())) return "Nothing changed";
    R->songChanged();
    if (about(d.ns, 0)) R->selectIdx(sel, false);  // still the same ones: the key can be pressed again
    return "";
  }
  if (d.someNotes) return "Select the notes it is meant for first";
  int n = 0;
  for (const std::string& id : A->selected()) {
    int t, c;
    if (!S->findClip(id, t, c) || !S->tracks[t].clips[c].midi) continue;
    std::vector<song::Song::ENote> ns = S->clipNotes(id);
    change(ns, nullptr);
    n += S->setClipNotes(id, ns, false, label.c_str());
  }
  return n ? "" : "Select a clip with notes first";
}

std::string applyClips(Screen* A, song::Song* S, const Did& d, const std::string& label) {
  const std::vector<std::string> ids = A->selected();
  if (ids.empty()) return "Select a clip first";
  const bool sound = d.gain || d.fi >= 0 || d.fo >= 0 || d.clip.count("fic") || d.clip.count("foc") || d.clip.count("fis") || d.clip.count("fos");
  int n = 0;
  if (d.start || d.rows) {
    std::vector<song::Song::ClipMove> m;
    double least = 0;
    for (const std::string& id : ids) {
      int t, c;
      if (!S->findClip(id, t, c)) continue;
      const int to = t + d.rows;
      if (to < 0 || to >= (int)S->tracks.size()) return "There is no track there";
      const song::Track &from = S->tracks[t], &dest = S->tracks[to];
      if (d.rows && (dest.group || dest.bus || dest.frozen || (dest.kind == "audio") != (from.kind == "audio"))) return "The track there is of another kind";
      least = std::min(least, S->tracks[t].clips[c].start + d.start);
      m.push_back({id, S->tracks[t].clips[c].start + d.start, to});
    }
    if (least < -kEps) return "It would begin before the song";
    return S->moveClips(m, false, false) ? "" : "Nothing changed";
  }
  for (const std::string& id : ids) {
    int t, c;
    if (!S->findClip(id, t, c)) continue;
    const song::Clip k = S->tracks[t].clips[c];
    if (sound && k.midi) continue;
    bool any = false;
    if (d.gain) any |= S->setClipGain(id, std::clamp(k.gain + d.gain, -24.0, 24.0));
    if (d.fi >= 0 || d.fo >= 0) any |= S->setFades(id, d.fi >= 0 ? std::min(d.fi, k.len) : k.fi, d.fo >= 0 ? std::min(d.fo, k.len) : k.fo, false);
    if (d.len && k.len + d.len > 0.01) any |= S->setClipEdges(id, k.start, k.len + d.len, false);
    if (d.left && k.len - d.left > 0.01 && k.start + d.left >= 0) any |= S->setClipEdges(id, k.start + d.left, k.len - d.left, false);
    if (!d.clip.empty())
      any |= S->editClip(id, label.c_str(), [&](Value& v) {
        const Value v0 = v;
        for (auto& [key, x] : d.clip) v = x.isNull() ? fm::objWithout(v, fm::key(key)) : fm::objWith(v, fm::key(key), x);
        return !fm::equal(v0, v);
      });
    n += any;
  }
  return n ? "" : sound ? "Select an audio clip it changes something on" : "Nothing changed: the selected clips have it already";
}

std::string applyTracks(Screen* A, song::Song* S, const Did& d, const std::string& label) {
  std::vector<int> ts = A->severalTracks(A->selTrack);
  if (ts.empty() && A->selTrack >= 0 && A->selTrack < (int)S->tracks.size()) ts = {A->selTrack};
  if (ts.empty()) return "Select a track first";
  if (auto it = d.track.find("name"); it != d.track.end() && it->second.isStr()) {  // the names of its lanes go with it
    bool any = false;
    for (int t : ts) any |= S->renameTrack(t, std::string(it->second.str()));
    if (d.track.size() == 1) return any ? "" : "Nothing changed";
  }
  const Value was = S->history().root();
  auto mixes = [&](const std::string& k) { return S->mixesOn() && (k == "vol" || k == "pan" || k == "mute" || k == "solo"); };
  for (auto& [key, x] : d.track) {  // a section with a mix of its own keeps these itself (song/section_mix.h)
    if (!mixes(key)) continue;
    if (key == "vol" || key == "pan") {
      std::vector<std::pair<int, double>> to;
      for (int t : ts) to.push_back({t, numOf(x, key == "vol" ? 0.8 : 0)});
      S->setTrackValues(to, key.c_str(), {}, false);
    } else {
      std::vector<std::pair<int, bool>> to;
      for (int t : ts) to.push_back({t, fm::scene::truthy(x)});
      S->setTrackFlags(to, key.c_str(), label.c_str(), false);
    }
  }
  S->editTracks(ts, label.c_str(), [&](Value& v) {
    for (auto& [key, x] : d.track) if (key != "name" && !mixes(key)) v = x.isNull() ? fm::objWithout(v, fm::key(key)) : fm::objWith(v, fm::key(key), x);
  });
  return fm::equal(was, S->history().root()) ? "Nothing changed: the selected track has it already" : "";
}

// ---------------------------------------------------------------- the clip menu's entries
std::string noDigits(const std::string& s) { std::string o; for (char c : s) if (c < '0' || c > '9') o += c; return o; }

const MenuItem* findItem(const std::vector<MenuItem>& items, const std::vector<std::string>& way, size_t i, bool loose) {
  for (const MenuItem& m : items) {
    if (m.label != way[i] && !(loose && noDigits(m.label) == noDigits(way[i]))) continue;  // "Join 3 clips" is "Join 2 clips" now
    if (i + 1 == way.size()) { if (m.run) return &m; continue; }
    if (const MenuItem* k = findItem(m.kids, way, i + 1, loose)) return k;
  }
  if (i == 0)  // the row of icons
    for (const MenuItem& m : items) if (m.icons) if (const MenuItem* k = findItem(m.kids, way, i, loose)) return k;
  return nullptr;
}

void remember(AppCore* ap, const std::shared_ptr<State>& st, std::vector<MenuItem>& items, const std::vector<std::string>& way) {
  for (MenuItem& m : items) {
    std::vector<std::string> w = way;
    if (!m.icons) w.push_back(m.label);
    if (m.run && !m.disabled)
      m.run = [ap, st, w, run = std::move(m.run)] {
        began(*st, ap->arrangement()->song());
        run();
        ended(*st, ap->arrangement()->song(), {Value(), "", w});
      };
    remember(ap, st, m.kids, w);
  }
}

// ----------------------------------------------------------------
void tell(AppCore* ap, const std::string& t, int kind = 0) { ap->ui().notify("again", t, kind, {}, 3); }

void again(AppCore* ap, const std::shared_ptr<State>& st) {
  Screen* A = ap->arrangement();
  song::Song* S = A->song();
  if (!S) return;
  if (ap->devicesDock()) ap->devicesDock()->flush();  // a dial moved a moment ago is the last edit
  const auto& steps = S->history().undoSteps();
  if (steps.empty()) { tell(ap, "Do that again: nothing was changed yet"); return; }
  const fm::Step top = steps.back();
  const std::string label = top.label.empty() ? "The last change" : top.label;
  const Made* m = nullptr;
  for (const Made& x : st->made) if (x.root.sameNode(top.after)) { m = &x; break; }
  const bool waited = !m && st->waits && st->waits->root.sameNode(top.before);
  const Made waits = waited ? *st->waits : Made{};
  const Did d = read(top.before, top.after);

  // a command or a menu entry, once more. false = it is not there for what is selected now
  auto rerun = [&](const Made made, bool sure) {
    const Value was = S->history().root();
    if (!made.cmd.empty()) { if (!ap->frame().cmds.run(made.cmd)) return false; }
    else {
      const std::vector<std::string> ids = A->selected();
      if (ids.empty()) { tell(ap, "Again: " + label + ". Select a clip first"); return true; }
      std::vector<MenuItem> items = A->clipItems(ids[0]);
      const MenuItem* it = findItem(items, made.menu, 0, false);
      if (!it) it = findItem(items, made.menu, 0, true);
      if (!it || it->disabled) return false;
      auto run = it->run;
      run();
    }
    if (A->song() != S) return true;
    if (!S->history().root().sameNode(was)) tell(ap, "Again: " + label, 1);
    else if (sure) tell(ap, "Again: " + label + ". Nothing changed on what is selected now");
    return true;
  };

  if (m && !(d.ok && turnsOver(m->cmd))) {
    const Made made = *m;
    if (rerun(made, true)) return;
    tell(ap, "\"" + label + "\" can't be done again on what is selected now");
    return;
  }
  if (d.ok) {
    const std::string what = words(d, label);
    const size_t n = S->history().undoSteps().size();
    const std::string why = d.tracks ? applyTracks(A, S, d, label) : d.notes ? applyNotes(A, S, d, label) : applyClips(A, S, d, label);
    if (!why.empty()) { tell(ap, "Again: " + what + ". " + why); return; }
    S->squashSince(n, label);
    A->edited(true);
    tell(ap, "Again: " + what, 1);
    return;
  }
  if (waited && rerun(waits, false)) return;
  tell(ap, "\"" + label + "\" can't be done again");
}
}  // namespace

void installAgain(AppCore& app) {
  AppCore* ap = &app;
  frame::Registry& R = app.frame().cmds;
  auto st = std::make_shared<State>();
  R.onRun = [ap, st, before = std::move(R.onRun)](const std::string& id, bool after) {
    if (before) before(id, after);  // the macro devices' lights
    if (never(id)) return;
    const song::Song* S = ap->arrangement() ? ap->arrangement()->song() : nullptr;
    if (!after) began(*st, S);
    else ended(*st, S, {Value(), id, {}});
  };
  if (auto build = app.arrangement()->clipMenuBuild)
    app.arrangement()->clipMenuBuild = [ap, st, build](const std::string& id, std::vector<MenuItem> own) {
      std::vector<MenuItem> v = build(id, std::move(own));
      remember(ap, st, v, {});
      return v;
    };
  frame::CommandDef c;
  c.id = kId;
  c.title = "Do that again: the last edit on what is selected now";
  c.group = "Edit";
  c.keywords = "repeat last command redo same edit apply fade gain transpose";
  c.run = [ap, st] { again(ap, st); };
  R.add(std::move(c));
}

}  // namespace fn::ease
