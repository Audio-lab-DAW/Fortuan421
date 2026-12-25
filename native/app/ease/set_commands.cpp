// Fortuan Native: the functions the shortcuts of other DAWs need and the app did not have (Ilja, 24 Dec 2026: "I think you
// will have to change some features as well to be different to accommodate shortcuts from other DAWs"). They are commands
// like all others (palette, macros, own keys) and have no key in Fortuan's own table; the keys are in key_sets.cpp.
// Commands only: nothing here draws or keeps a timer (docs/perf/cpu-rules.md).
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include "arrange/arrange.h"
#include "arrange/song_overview.h"
#include "core/app_core.h"
#include "ease/daw_util.h"
#include "ease/key_sets.h"
#include "mixer/mixer.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/pick_notes.h"
#include "pianoroll/piano_roll.h"

namespace fn::ease {
using frame::CommandDef;
using frame::Registry;

namespace {

using T = Screen::Tool;
using NT = ui::PianoRoll::Tool;
using song::Clip;
using song::Song;

struct SetState {
  double in = -1, out = -1;                      // a range that has only one end yet (markIn, markOut)
  double noteSnap = 0.25;                        // the note editor's grid before it was switched off
  bool noteSmart = true;
  float rows = 0;                                // the track height before Tallest or Lowest
  ui::View* letters = nullptr;                   // the open tool menu ...
  std::map<Key, std::function<void()>> letter;   // ... and what its letters do
};

double playPos(Screen* a) { return a->playing() ? a->beatNow() : a->cursor(); }
double gridOf(Screen* a) { const double g = a->snapStep(); return g > 0 ? g : 0.25; }

void go(Screen* a, double beat) {
  a->locate(std::max(0.0, beat));
  reveal(a, std::max(0.0, beat));
}

double songEnd(const Song& s) {
  double e = 0;
  for (const song::Track& t : s.tracks) if (!t.hidden) for (const Clip& c : t.clips) e = std::max(e, c.start + c.len);
  return e;
}

// the bar line `n` bars before (n < 0) or after the beat; while the song plays the one just passed does not count
double barStep(const Song& s, double beat, int n, bool playing) {
  for (; n > 0; --n) { const auto p = s.sigs.pos(beat + 1e-6); beat = p.start + p.len; }
  for (; n < 0; ++n) {
    const auto p = s.sigs.pos(beat + 1e-6);
    beat = beat - p.start > (playing ? 1.0 : 1e-4) ? p.start : p.start > 0 ? s.sigs.pos(p.start - 1e-3).start : 0;
  }
  return std::max(0.0, beat);
}

const Clip* clipOf(const Song& s, const std::string& id, int* track = nullptr) {
  int t, c;
  if (!s.findClip(id, t, c)) return nullptr;
  if (track) *track = t;
  return &s.tracks[t].clips[c];
}

// from the first to the last beat of the range, else of the selected clips
bool selSpan(Screen* a, const Song& s, double& lo, double& hi) {
  if (a->timeRange(lo, hi)) return true;
  lo = 1e300;
  hi = -1e300;
  for (const std::string& id : a->selected())
    if (const Clip* c = clipOf(s, id)) { lo = std::min(lo, c->start); hi = std::max(hi, c->start + c->len); }
  return hi > lo;
}

// the selected clips, or with none selected those under the playhead on the selected track
std::vector<std::string> targets(Screen* a, const Song& s) {
  std::vector<std::string> ids = a->selected();
  if (ids.empty() && a->selTrack >= 0 && a->selTrack < (int)s.tracks.size())
    for (const Clip& c : s.tracks[a->selTrack].clips)
      if (c.start < a->cursor() - kEps && c.start + c.len > a->cursor() + kEps) ids.push_back(c.id);
  return ids;
}

// several edits as one undo step
void oneStep(Screen* a, Song* s, const char* label, const std::function<bool()>& edit) {
  const size_t steps = s->history().undoSteps().size();
  if (!edit()) return;
  if (s->history().undoSteps().size() > steps + 1) s->squashSince(steps, label);
  a->edited(true);
}

void moveBy(Screen* a, Song* s, double d) {
  double lo, hi;
  if (a->timeRange(lo, hi)) { a->rangeMove(std::max(0.0, lo + d), 0, false); return; }
  if (!selSpan(a, *s, lo, hi)) return;
  d = std::max(d, -lo);
  std::vector<Song::ClipMove> m;
  for (const std::string& id : a->selected()) { int t; if (const Clip* c = clipOf(*s, id, &t)) m.push_back({id, c->start + d, t}); }
  if (!m.empty() && std::fabs(d) > 1e-9 && s->moveClips(m, false, false)) a->edited(true);
}

// ---------------------------------------------------------------------------------------------------- the time range

void setRows(Screen* a, const Song& s, double lo, double hi) {
  Screen::Range r = a->range;
  if (r.top.empty()) {
    if (s.tracks.empty()) return;
    r.top = r.bottom = rowKey(s, std::clamp(a->selTrack, 0, (int)s.tracks.size() - 1));
  }
  r.a = lo;
  r.b = hi;
  a->select({}, false);
  a->setRange(r);
}

// the range grows or shrinks to `to`: the end at the playhead moves, the other one stays
void extendTo(Screen* a, const Song& s, double to) {
  const double pos = a->cursor();
  double anchor = pos;
  if (a->range.on()) anchor = std::fabs(a->range.a - pos) < 1e-4 ? a->range.b : std::fabs(a->range.b - pos) < 1e-4 ? a->range.a : pos;
  if (std::fabs(to - anchor) < 1e-4) a->setRange({});
  else setRows(a, s, std::min(anchor, to), std::max(anchor, to));
  go(a, to);
}

void markEnd(AppCore* ap, SetState& st, Screen* a, const Song& s, bool in) {
  const double b = playPos(a);
  double lo = -1, hi = -1;
  if (a->range.on()) { lo = a->range.a; hi = a->range.b; }
  else { lo = st.in; hi = st.out; }
  (in ? lo : hi) = b;
  if (lo >= 0 && hi > lo + 1e-6) { st.in = st.out = -1; setRows(a, s, lo, hi); return; }
  a->setRange({});
  st.in = in ? b : -1;
  st.out = in ? -1 : b;
  say(ap, in ? "The selection starts here: set its end next" : "The selection ends here: set its start next");
}

void shiftRange(AppCore* ap, Screen* a, int dir, bool byLength) {
  if (!a->range.on()) { say(ap, "Draw a time range first"); return; }
  Screen::Range r = a->range;
  const double len = r.b - r.a, d = std::max(dir * (byLength ? len : gridOf(a)), -r.a);
  r.a += d;
  r.b = r.a + len;
  a->setRange(r);
  reveal(a, r.a);
}

// ---------------------------------------------------------------------------------------------------- the loop

void setLoop(Screen* a, Song* s, bool on, double lo, double hi) {
  if (hi <= lo) return;
  s->setLoop(on, std::max(0.0, lo), std::max(0.0, hi));
  a->edited(false);
  a->hRestoreLoop();
}

void shiftLoop(AppCore* ap, Screen* a, Song* s, double d) {
  if (s->loopB <= s->loopA) { say(ap, "Set the loop first"); return; }
  d = std::max(d, -s->loopA);
  setLoop(a, s, s->loopOn, s->loopA + d, s->loopB + d);
}

// ---------------------------------------------------------------------------------------------------- markers

// marker number n: the one that carries the number ("3", "3 Drop", "Marker 3"), else the nth in the song
const song::Marker* numbered(const Song& s, int n, bool onlyNamed) {
  const std::string k = std::to_string(n);
  auto carries = [&](std::string name) {
    if (name.rfind("Marker ", 0) == 0) name.erase(0, 7);
    return name == k || name.rfind(k + " ", 0) == 0;
  };
  for (const song::Marker& m : s.markers) if (carries(m.name)) return &m;
  if (onlyNamed || n > (int)s.markers.size()) return nullptr;
  std::vector<const song::Marker*> by;
  for (const song::Marker& m : s.markers) by.push_back(&m);
  std::stable_sort(by.begin(), by.end(), [](const song::Marker* x, const song::Marker* y) { return x->b < y->b; });
  return by[(size_t)n - 1];
}

const song::Marker* markerHere(const Song& s, double beat) {  // the last one at or before the playhead
  const song::Marker* best = nullptr;
  for (const song::Marker& m : s.markers) if (m.b <= beat + 1e-3 && (!best || m.b > best->b)) best = &m;
  return best;
}

// ---------------------------------------------------------------------------------------------------- clips

void clipStep(Screen* a, Song* s, int dir, bool add) {
  if (s->tracks.empty()) return;
  int t = std::clamp(a->selTrack, 0, (int)s->tracks.size() - 1);
  const Clip* cur = nullptr;
  for (const std::string& id : a->selected()) {
    int ti;
    const Clip* c = clipOf(*s, id, &ti);
    if (c && (!cur || (dir > 0 ? c->start > cur->start : c->start < cur->start))) { cur = c; t = ti; }
  }
  const double from = cur ? cur->start : a->cursor() - dir * kEps;
  const Clip* best = nullptr;
  for (const Clip& c : s->tracks[t].clips) {
    if (&c == cur || (dir > 0 ? c.start <= from + (cur ? kEps : -1e-3) : c.start >= from - (cur ? kEps : -1e-3))) continue;
    if (!best || (dir > 0 ? c.start < best->start : c.start > best->start)) best = &c;
  }
  if (!best) return;
  if (a->range.on()) a->setRange({});
  const double at = best->start;
  a->selectTrack(t);
  a->select({best->id}, add);
  reveal(a, at);
}

void selectWhere(AppCore* ap, Screen* a, const Song& s, const std::function<bool(int, const Clip&)>& f, const char* none) {
  std::vector<std::string> ids;
  for (int t = 0; t < (int)s.tracks.size(); ++t)
    if (!s.tracks[t].hidden) for (const Clip& c : s.tracks[t].clips) if (f(t, c)) ids.push_back(c.id);
  if (ids.empty() && none) { say(ap, none); return; }
  if (a->range.on()) a->setRange({});
  a->select(ids, false);
}

// start or end of the clips to the playhead
void trimHere(AppCore* ap, Screen* a, Song* s, bool start) {
  const double at = a->cursor();
  const std::vector<std::string> ids = targets(a, *s);
  bool any = false;
  oneStep(a, s, start ? "Trim start" : "Trim end", [&] {
    for (const std::string& id : ids)
      if (const Clip* c = clipOf(*s, id)) {
        const double b = c->start, e = c->start + c->len;
        if (at <= b + kEps || at >= e - kEps) continue;
        any |= s->setClipEdges(id, start ? at : b, start ? e - at : at - b, false);
      }
    return any;
  });
  if (!any) say(ap, "Put the playhead inside the clip first");
}

void fadeHere(AppCore* ap, Screen* a, Song* s, bool in) {
  const double at = a->cursor();
  bool any = false;
  const std::vector<std::string> ids = targets(a, *s);
  oneStep(a, s, in ? "Fade in" : "Fade out", [&] {
    for (const std::string& id : ids)
      if (const Clip* c = clipOf(*s, id); c && !c->midi && at > c->start + kEps && at < c->start + c->len - kEps) {
        const double fi = c->fi, fo = c->fo, b = c->start, e = c->start + c->len;
        any |= s->setFades(id, in ? at - b : std::min(fi, at - b), in ? std::min(fo, e - at) : e - at, false);
      }
    return any;
  });
  if (!any) say(ap, "Put the playhead inside an audio clip first");
}

// d: how far an edge goes; start: the left one
void edgeBy(Screen* a, Song* s, bool start, double d) {
  oneStep(a, s, "Clip length", [&] {
    bool any = false;
    for (const std::string& id : a->selected())
      if (const Clip* c = clipOf(*s, id)) {
        const double b = c->start, e = b + c->len;
        const double nb = start ? std::clamp(b + d, 0.0, e - 1 / 16.0) : b, ne = start ? e : std::max(b + 1 / 16.0, e + d);
        if (std::fabs(nb - b) + std::fabs(ne - e) > 1e-9) any |= s->setClipEdges(id, nb, ne - nb, false);
      }
    return any;
  });
}

void muteTo(AppCore* ap, Screen* a, Song* s, bool on) {
  std::vector<std::string> ids;
  for (const std::string& id : a->selected()) if (const Clip* c = clipOf(*s, id); c && c->mute != on) ids.push_back(id);
  if (a->sel.empty()) say(ap, "Select clips first");
  if (!ids.empty() && s->muteClips(ids)) a->edited(true);
}

void gainBy(AppCore* ap, Screen* a, Song* s, double dB) {
  double now = 0;
  bool any = false;
  oneStep(a, s, "Clip gain", [&] {
    for (const std::string& id : a->selected())
      if (const Clip* c = clipOf(*s, id); c && !c->midi) { now = std::clamp(c->gain + dB, -60.0, 24.0); any |= s->setClipGain(id, now); }
    return any;
  });
  char b[48];
  std::snprintf(b, sizeof b, "Clip gain %+.1f dB", now);
  say(ap, any ? b : "Select an audio clip first");
}

void transposeClips(AppCore* ap, Screen* a, Song* s, int semis) {
  bool any = false;
  oneStep(a, s, "Transpose clip", [&] {
    std::set<std::string> links;  // linked copies share their notes: once is enough
    for (const std::string& id : a->selected()) {
      const Clip* c = clipOf(*s, id);
      if (!c || !c->midi || (!c->link.empty() && !links.insert(c->link).second) || (!c->rg.empty() && !links.insert(c->rg).second)) continue;
      std::vector<Song::ENote> ns = s->clipNotes(id);
      if (ns.empty() || std::any_of(ns.begin(), ns.end(), [&](const Song::ENote& n) { return n.p + semis < 0 || n.p + semis > 127; })) continue;
      for (Song::ENote& n : ns) n.p += semis;
      any |= s->setClipNotes(id, std::move(ns), false, "Transpose clip");
    }
    return any;
  });
  if (!any) say(ap, "Transpose: select MIDI clips with notes first (an audio clip: its Pitch tool)");
}

// Logic's L and Pro Tools' Loop clip: the clip repeats up to the next one, else to the end of the song; again: it stands alone
void loopClips(AppCore* ap, Screen* a, Song* s) {
  if (a->sel.empty()) { say(ap, "Loop clip: select a clip first"); return; }
  const double end = songEnd(*s);
  std::vector<std::string> keep;
  oneStep(a, s, "Loop clip", [&] {
    bool any = false;
    std::set<std::string> done;
    for (const std::string& id : a->selected()) {
      const Clip* c = clipOf(*s, id);
      if (!c || done.count(id)) continue;
      const std::vector<std::string> chain = s->chainOf(id);
      if (chain.size() > 1) {
        std::string first = id;
        for (const std::string& x : chain) {
          done.insert(x);
          const Clip *f = clipOf(*s, first), *k = clipOf(*s, x);
          if (f && k && k->start < f->start) first = x;
        }
        const Clip* f = clipOf(*s, first);
        if (f) any |= s->repeatClip(first, f->start + f->len, false);  // one repeat is left
        keep.push_back(first);
        continue;
      }
      const double e = c->start + c->len, len = c->len, room = s->roomAfter(id);
      const double to = room < 1e11 ? e + room : end > e + len / 2 ? end : e + 3 * len;
      if (to > e + kEps) any |= s->repeatClip(id, to, false);
      keep.push_back(id);
    }
    return any;
  });
  a->select(keep, false);
}

// ---------------------------------------------------------------------------------------------------- tracks

int visibleFrom(const Song& s, int t, int dir) {
  while (t >= 0 && t < (int)s.tracks.size() && s.tracks[t].hidden) t += dir;
  return t >= 0 && t < (int)s.tracks.size() ? t : -1;
}

void showTrack(Screen* a, int t) {
  ui::ArrView& v = a->view();
  const float h = a->timeline()->frame().height(), top = a->rowTop(t), bot = top + a->rowHeight(t);
  if (top < v.y0) v.y0 = top;
  else if (bot > v.y0 + h) v.y0 = std::max(0.f, bot - h);
  else return;
  a->viewChanged();
}

void trackAdd(Screen* a, const Song& s, int dir) {
  if (a->selTrack < 0 || a->selTrack >= (int)s.tracks.size()) return;
  std::set<std::string> ids = a->trackSel;
  ids.insert(s.tracks[a->selTrack].id);
  const int t = visibleFrom(s, a->selTrack + dir, dir);
  if (t < 0) return;
  if (ids.count(s.tracks[t].id)) ids.erase(s.tracks[a->selTrack].id);  // back again: the last one goes out
  ids.insert(s.tracks[t].id);
  a->selectTrack(t);
  a->setTrackSel(std::move(ids));
  showTrack(a, t);
}

void trackVolume(AppCore* ap, Screen* a, Song* s, double dB) {
  const int t = a->selTrack;
  if (t < 0 || t >= (int)s->tracks.size()) return;
  const double was = 20 * std::log10(std::max(1e-3, (double)s->tracks[t].vol)), now = std::clamp(was + dB, -60.0, 6.0);
  a->mixer()->alongBegin(t);
  const bool ok = s->setTrackValue(t, "vol", std::pow(10, now / 20), false);
  a->mixer()->along(t, ok ? std::pow(10, now / 20) : -9, -9, 2);  // a sound in the Stage's room goes along
  if (!ok) return;
  a->soundChanged(true);
  char b[32];
  std::snprintf(b, sizeof b, ": %+.1f dB", now);
  say(ap, s->tracks[t].name + b);
}

// a new track with the same instrument, effects and settings, without the clips (Logic's Cmd+D)
void trackLike(AppCore* ap, Screen* a, Song* s) {
  if (a->selTrack < 0 || a->selTrack >= (int)s->tracks.size()) return;
  std::set<std::string> was;
  for (const song::Track& t : s->tracks) was.insert(t.id);
  oneStep(a, s, "New track with the same settings", [&] {
    ap->frame().cmds.run("track.duplicate");
    std::vector<std::string> clips;
    bool any = false;
    for (const song::Track& t : s->tracks)
      if (!was.count(t.id)) { any = true; for (const Clip& c : t.clips) clips.push_back(c.id); }
    if (!clips.empty()) s->deleteClips(clips);
    return any;
  });
}

// ---------------------------------------------------------------------------------------------------- modes and tools

void snapTo(AppCore* ap, Screen* a, bool on) { if ((a->snapStep() > 0) != on) ap->frame().cmds.run("snap.toggle"); }

int modeNow(Screen* a) { return a->dragMode == 3 ? 0 : a->snapStep() > 0 ? 2 : 1; }  // Shuffle, Slip, Grid

void setMode(AppCore* ap, Screen* a, int m) {
  static const char* const kSay[] = {"Shuffle: clips close up without gaps", "Slip: clips move freely, the grid is off", "Grid: clips move on the grid"};
  a->setDragMode(m == 0 ? 3 : 0);
  if (m) snapTo(ap, a, m == 2);
  say(ap, kSay[m]);
}

void toolStep(Screen* a, int dir) {
  static const T kRow[] = {T::Pointer, T::Marquee, T::Scissors, T::Glue, T::Eraser, T::Mute, T::Pencil, T::Fade};
  constexpr int n = 8;
  int i = 0;
  while (i < n && kRow[i] != a->tool) ++i;
  a->setTool(kRow[i == n ? 0 : (i + dir + n) % n]);
}

// Logic's tool menu: T opens it at the pointer, the next letter picks the tool
void toolLetters(AppCore* ap, SetState& st) {
  Screen* a = ap->arrangement();
  ui::PianoRoll* p = a->pianoRoll();
  struct Row { Key key; const char* name; std::function<void()> run; };
  std::vector<Row> rows;
  if (noteEditorHasKeys(*ap)) {
    auto tool = [&](Key k, const char* n, NT t) { rows.push_back({k, n, [p, t] { p->setTool(t); }}); };
    tool(Key::T, "Pointer", NT::Select); tool(Key::P, "Pencil", NT::Draw); tool(Key::B, "Brush", NT::Paint); tool(Key::E, "Eraser", NT::Erase);
    tool(Key::I, "Scissors", NT::Slice); tool(Key::M, "Mute", NT::Mute); tool(Key::V, "Velocity", NT::Velocity); tool(Key::Y, "Zoom", NT::Zoom);
    tool(Key::S, "Listen", NT::Listen);
    rows.push_back({Key::J, "Join the selected notes", [p] { p->noteFx(pr::Fx::Glue); }});
    rows.push_back({Key::Q, "Quantize the notes", [p] { p->quantize(); }});
  } else {
    auto tool = [&](Key k, const char* n, T t) { rows.push_back({k, n, [a, t] { a->setTool(t); }}); };
    tool(Key::T, "Pointer", T::Pointer); tool(Key::P, "Pencil", T::Pencil); tool(Key::E, "Eraser", T::Eraser); tool(Key::I, "Scissors", T::Scissors);
    tool(Key::J, "Join (Glue)", T::Glue); tool(Key::M, "Mute", T::Mute); tool(Key::A, "Fade", T::Fade); tool(Key::R, "Marquee", T::Marquee);
    rows.push_back({Key::X, "Flex (Warp)", [ap] { ap->frame().cmds.run("wz.tool"); }});
  }
  std::vector<ui::MenuItem> items(1);
  items[0].label = "Tools: press a letter";
  items[0].head = true;
  st.letter.clear();
  for (Row& r : rows) {
    ui::MenuItem m;
    m.label = r.name;
    m.shortcut = Registry::shortcutText(r.key, 0);
    m.run = r.run;
    items.push_back(std::move(m));
    st.letter[r.key] = std::move(r.run);
  }
  st.letters = ui::openMenu(ap->ui(), std::move(items), ap->ui().pointerPos());
}

// ---------------------------------------------------------------------------------------------------- notes

void splitNotes(AppCore* ap, ui::PianoRoll* p) {
  const double at = ap->arrangement()->cursor() - p->clipStart + p->clipOff;
  std::vector<pr::Cut> cuts;
  const bool some = p->selCount() > 0;
  for (int i = 0; i < (int)p->notes.size(); ++i) {
    const pr::Note& n = p->notes[i];
    if ((!some || p->sel[i]) && n.s < at - 1e-4 && n.s + n.l > at + 1e-4) cuts.push_back({i, at});
  }
  if (cuts.empty()) { say(ap, "Split notes: put the playhead over the notes first"); return; }
  pr::cutNotes(p->notes, p->sel, cuts, pr::CutSel::Right);
  p->commit("Split notes");
}

void zoomNotes(Registry& R, ui::PianoRoll* p, float f, bool time) {
  if (p->inClip && time) { R.run(f > 1 ? "view.zoomTimeIn" : "view.zoomTimeOut"); return; }
  ui::PrCanvas* c = p->canvas();
  c->zoomBy(f, {c->frame().width() / 2, c->frame().height() / 2}, time, !time);
  c->invalidate();
}

}  // namespace

void installSetCommands(AppCore& app) {
  AppCore* ap = &app;
  Registry& R = app.frame().cmds;
  Screen* A = app.arrangement();
  auto st = std::make_shared<SetState>();
  auto C = [&R](const std::string& id, const std::string& title, const char* group, const char* kw, std::function<void()> run,
                std::function<bool()> checked = nullptr) {
    if (R.find(id)) return;
    CommandDef d;
    d.id = id; d.title = title; d.group = group; d.keywords = kw; d.run = std::move(run); d.checked = std::move(checked);
    R.add(std::move(d));
  };
  auto S = [ap](std::function<void(Screen*, Song*)> f) {
    return [ap, f] {
      Song* s = ap->arrangement()->song();
      if (!s) { say(ap, "Open a song first"); return; }
      ap->showArrangement(true);
      f(ap->arrangement(), s);
    };
  };

  // ---- transport
  C("transport.start", "Play (from the playhead; playing already: goes on)", "Transport", "start play enter keypad", S([](Screen* a, Song*) { if (!a->playing()) a->play(a->cursor()); }));
  auto pause = [](Screen* a) { const double b = a->beatNow(); a->stop(); a->locate(b); };
  C("transport.pause", "Pause: stop, the playhead stays where the song is", "Transport", "pause hold stop", S([pause](Screen* a, Song*) { if (a->playing()) pause(a); }));
  C("transport.playPause", "Play / pause (goes on from where it stopped)", "Transport", "play pause start continue", S([pause](Screen* a, Song*) {
      if (a->playing()) pause(a); else a->play(a->cursor());
    }));
  C("transport.stopHome", "Stop; stopped already: back to the start", "Transport", "stop return zero start twice", S([](Screen* a, Song*) { if (a->playing()) a->stop(); else a->home(); }));
  C("transport.toEnd", "Go to the end of the song", "Transport", "end last clip jump", S([](Screen* a, Song* s) { go(a, songEnd(*s)); }));
  C("transport.barBack", "Back a bar", "Transport", "rewind bar previous back", S([](Screen* a, Song* s) { go(a, barStep(*s, playPos(a), -1, a->playing())); }));
  C("transport.barForward", "Forward a bar", "Transport", "fast forward bar next", S([](Screen* a, Song* s) { go(a, barStep(*s, playPos(a), 1, false)); }));
  C("transport.barsBack", "Back four bars", "Transport", "rewind fast bars", S([](Screen* a, Song* s) { go(a, barStep(*s, playPos(a), -4, a->playing())); }));
  C("transport.barsForward", "Forward four bars", "Transport", "fast forward bars", S([](Screen* a, Song* s) { go(a, barStep(*s, playPos(a), 4, false)); }));
  C("transport.stepBack", "Back a grid step", "Transport", "playhead cursor left step grid", S([](Screen* a, Song*) { go(a, playPos(a) - gridOf(a)); }));
  C("transport.stepForward", "Forward a grid step", "Transport", "playhead cursor right step grid", S([](Screen* a, Song*) { go(a, playPos(a) + gridOf(a)); }));
  auto loopAt = [ap, S](bool end) {
    return S([ap, end](Screen* a, Song* s) { if (s->loopB > s->loopA) go(a, end ? s->loopB : s->loopA); else say(ap, "Set the loop first"); });
  };
  C("transport.loopStart", "Go to the start of the loop (left locator)", "Transport", "loop locator left start jump", loopAt(false));
  C("transport.loopEnd", "Go to the end of the loop (right locator)", "Transport", "loop locator right end jump", loopAt(true));
  auto selAt = [ap, S](bool end, bool play) {
    return S([ap, end, play](Screen* a, Song* s) {
      double lo, hi;
      if (!selSpan(a, *s, lo, hi)) { if (play) a->play(a->cursor()); else say(ap, "Select clips or draw a time range first"); return; }
      go(a, end ? hi : lo);
      if (play && !a->playing()) a->play(a->cursor());
    });
  };
  C("transport.playSel", "Play from the start of the selection", "Transport", "play selection range clip start", selAt(false, true));
  C("transport.playSelEnd", "Play from the end of the selection", "Transport", "play selection range clip end", selAt(true, true));
  C("transport.toSel", "Go to the start of the selection", "Transport", "locate selection start", selAt(false, false));
  C("transport.toSelEnd", "Go to the end of the selection", "Transport", "locate selection end", selAt(true, false));
  C("transport.playLoop", "Play the loop from its start", "Transport", "play loop locators cycle", S([ap](Screen* a, Song* s) {
      if (s->loopB <= s->loopA) { say(ap, "Set the loop first"); return; }
      if (!s->loopOn) a->toggleLoop();
      a->play(s->loopA);
    }));
  C("transport.playView", "Play from the left edge of the view", "Transport", "play window edge view", S([](Screen* a, Song*) { a->play(std::max(0.0, a->view().x0)); }));

  // ---- the loop
  C("loop.locators", "Put the loop around the selection (it stays off or on)", "Transport", "locators selection loop set", S([ap](Screen* a, Song* s) {
      double lo, hi;
      if (selSpan(a, *s, lo, hi)) setLoop(a, s, s->loopOn, lo, hi); else say(ap, "Select clips or draw a time range first");
    }));
  C("loop.selBars", "Loop the bars of the selection", "Transport", "loop cycle rounded bars selection", S([ap](Screen* a, Song* s) {
      double lo, hi;
      if (selSpan(a, *s, lo, hi)) setLoop(a, s, true, s->sigs.barAt(lo + 1e-6), s->sigs.barEnd(hi - 1e-6)); else say(ap, "Select clips or draw a time range first");
    }));
  C("loop.selPlay", "Loop the selection and play it", "Transport", "loop selection play", S([ap](Screen* a, Song* s) {
      double lo, hi;
      if (selSpan(a, *s, lo, hi)) setLoop(a, s, true, lo, hi);
      if (s->loopB <= s->loopA) { say(ap, "Select clips or draw a time range first"); return; }
      a->play(s->loopA);
    }));
  C("loop.setStart", "The loop starts at the playhead", "Transport", "loop start locator left set", S([](Screen* a, Song* s) {
      const double b = playPos(a);
      setLoop(a, s, s->loopOn, b, s->loopB > b + kEps ? s->loopB : b + 16);
    }));
  C("loop.setEnd", "The loop ends at the playhead", "Transport", "loop end locator right set", S([ap](Screen* a, Song* s) {
      const double b = playPos(a);
      if (b <= kEps) { say(ap, "Move the playhead on first"); return; }
      setLoop(a, s, s->loopOn, s->loopB > s->loopA && s->loopA < b - kEps ? s->loopA : std::max(0.0, b - 16), b);
    }));
  C("loop.earlier", "Move the loop back by its length", "Transport", "loop cycle move left earlier", S([ap](Screen* a, Song* s) { shiftLoop(ap, a, s, s->loopA - s->loopB); }));
  C("loop.later", "Move the loop on by its length", "Transport", "loop cycle move right later", S([ap](Screen* a, Song* s) { shiftLoop(ap, a, s, s->loopB - s->loopA); }));
  C("loop.earlierBar", "Move the loop back a bar", "Transport", "loop move bar left", S([ap](Screen* a, Song* s) { shiftLoop(ap, a, s, barStep(*s, s->loopA, -1, false) - s->loopA); }));
  C("loop.laterBar", "Move the loop on a bar", "Transport", "loop move bar right", S([ap](Screen* a, Song* s) { shiftLoop(ap, a, s, barStep(*s, s->loopA, 1, false) - s->loopA); }));
  auto loopLen = [ap, S](double f) {
    return S([ap, f](Screen* a, Song* s) {
      if (s->loopB <= s->loopA) { say(ap, "Set the loop first"); return; }
      setLoop(a, s, s->loopOn, s->loopA, s->loopA + std::max(1 / 8.0, (s->loopB - s->loopA) * f));
    });
  };
  C("loop.half", "Loop half as long", "Transport", "loop cycle halve shorter", loopLen(0.5));
  C("loop.double", "Loop twice as long", "Transport", "loop cycle double longer", loopLen(2));

  // ---- markers, tempo
  for (int n = 1; n <= 9; ++n) {
    const std::string k = std::to_string(n);
    C("marker.go" + k, "Go to marker " + k, "Transport", "marker locate number jump", S([ap, n](Screen* a, Song* s) {
        const song::Marker* m = numbered(*s, n, false);
        if (m) go(a, m->b); else say(ap, "This song has no marker " + std::to_string(n));
      }));
    C("marker.set" + k, "Set marker " + k + " at the playhead", "Transport", "marker number set store", S([ap, n](Screen* a, Song* s) {
        const double b = playPos(a);
        const song::Marker* m = numbered(*s, n, true);
        if (m) s->setMarker(std::string(m->id), b, "", 0); else s->addMarker(std::to_string(n), b);
        a->edited(false);
        say(ap, "Marker " + std::to_string(n) + " is here");
      }));
  }
  C("marker.addNamed", "Add a marker at the playhead and name it", "Transport", "marker name insert text", S([](Screen* a, Song* s) {
      const std::string id = s->addMarker("", playPos(a));
      if (id.empty()) return;
      a->edited(false);
      a->renameMarker(id);
    }));
  C("marker.rename", "Rename marker (the last one up to the playhead)", "Transport", "marker name", S([ap](Screen* a, Song* s) {
      if (const song::Marker* m = markerHere(*s, playPos(a))) a->renameMarker(std::string(m->id)); else say(ap, "There is no marker before the playhead");
    }));
  C("marker.delete", "Delete marker (the last one up to the playhead)", "Transport", "marker remove", S([ap](Screen* a, Song* s) {
      const song::Marker* m = markerHere(*s, playPos(a));
      if (!m) { say(ap, "There is no marker before the playhead"); return; }
      if (s->removeMarker(std::string(m->id))) a->edited(false);
    }));
  auto tempo = [S](double d) { return S([d](Screen* a, Song* s) { a->setBpm(std::clamp(s->tempo.bpmAt(0) + d, 20.0, 999.0)); }); };
  C("tempo.up", "Tempo 1 BPM faster", "Transport", "tempo bpm faster plus", tempo(1));
  C("tempo.down", "Tempo 1 BPM slower", "Transport", "tempo bpm slower minus", tempo(-1));

  // ---- the selection
  C("edit.undoToggle", "Undo, and again: redo", "Edit", "undo redo toggle last fl studio", S([](Screen* a, Song* s) { if (s->canRedo()) a->redo(); else a->undo(); }));
  C("edit.selectNone", "Select nothing", "Edit", "deselect all none clear selection", [A] { A->setRange({}); A->select({}, false); });
  C("edit.invertSel", "Invert the selection of clips", "Edit", "invert select others", S([ap](Screen* a, Song* s) {
      const std::set<std::string> was = a->sel;
      selectWhere(ap, a, *s, [&](int, const Clip& c) { return !was.count(c.id); }, nullptr);
    }));
  C("edit.pasteOrigin", "Paste at the same place it was copied from", "Edit", "paste original position origin time", S([ap](Screen* a, Song*) {
      if (!a->pasteOrigin()) say(ap, "Copy clips or a time range first");
    }));
  C("clip.selPrev", "Select the previous clip on the track", "Edit", "select clip region left previous", S([](Screen* a, Song* s) { clipStep(a, s, -1, false); }));
  C("clip.selNext", "Select the next clip on the track", "Edit", "select clip region right next", S([](Screen* a, Song* s) { clipStep(a, s, 1, false); }));
  C("clip.selPrevAdd", "Add the previous clip to the selection", "Edit", "select clip extend left", S([](Screen* a, Song* s) { clipStep(a, s, -1, true); }));
  C("clip.selNextAdd", "Add the next clip to the selection", "Edit", "select clip extend right", S([](Screen* a, Song* s) { clipStep(a, s, 1, true); }));
  C("clip.selFollowing", "Select all clips that follow", "Edit", "select following later rest right", S([ap](Screen* a, Song* s) {
      double lo, hi;
      if (!selSpan(a, *s, lo, hi)) lo = a->cursor();
      std::set<int> ts;
      for (const std::string& id : a->selected()) { int t; if (clipOf(*s, id, &t)) ts.insert(t); }
      selectWhere(ap, a, *s, [&](int t, const Clip& c) { return c.start >= lo - kEps && (ts.empty() || ts.count(t)); }, "Nothing follows");
    }));
  C("clip.selLoop", "Select the clips inside the loop", "Edit", "select loop locators inside", S([ap](Screen* a, Song* s) {
      selectWhere(ap, a, *s, [s](int, const Clip& c) { return c.start < s->loopB - kEps && c.start + c.len > s->loopA + kEps; }, "There is no clip in the loop");
    }));
  C("clip.selMuted", "Select the muted clips", "Edit", "select muted silent", S([ap](Screen* a, Song* s) { selectWhere(ap, a, *s, [](int, const Clip& c) { return c.mute; }, "No clip is muted"); }));
  C("clip.selTrack", "Select every clip on the track", "Edit", "select all track clips", S([ap](Screen* a, Song* s) {
      const int t0 = a->selTrack;
      selectWhere(ap, a, *s, [t0](int t, const Clip&) { return t == t0; }, "This track has no clips");
    }));

  // ---- the time range
  C("range.markIn", "The time range starts at the playhead", "Edit", "selection start in mark left side", S([ap, st](Screen* a, Song* s) { markEnd(ap, *st, a, *s, true); }));
  C("range.markOut", "The time range ends at the playhead", "Edit", "selection end out mark right side", S([ap, st](Screen* a, Song* s) { markEnd(ap, *st, a, *s, false); }));
  C("range.toStart", "Select back to the start of the song", "Edit", "range extend start", S([](Screen* a, Song* s) { extendTo(a, *s, 0); }));
  C("range.toEnd", "Select on to the end of the song", "Edit", "range extend end", S([](Screen* a, Song* s) { extendTo(a, *s, songEnd(*s)); }));
  C("range.stepBack", "Select back a grid step", "Edit", "range extend left step", S([](Screen* a, Song* s) { extendTo(a, *s, std::max(0.0, a->cursor() - gridOf(a))); }));
  C("range.stepForward", "Select on a grid step", "Edit", "range extend right step", S([](Screen* a, Song* s) { extendTo(a, *s, a->cursor() + gridOf(a)); }));
  C("range.left", "Move the time range back a grid step (its content stays)", "Edit", "range selection shift left", S([ap](Screen* a, Song*) { shiftRange(ap, a, -1, false); }));
  C("range.right", "Move the time range on a grid step (its content stays)", "Edit", "range selection shift right", S([ap](Screen* a, Song*) { shiftRange(ap, a, 1, false); }));
  C("range.prevLen", "The time range before this one, as long", "Edit", "range selection previous length before", S([ap](Screen* a, Song*) { shiftRange(ap, a, -1, true); }));
  C("range.nextLen", "The time range after this one, as long", "Edit", "range selection next length after", S([ap](Screen* a, Song*) { shiftRange(ap, a, 1, true); }));
  C("range.fromClips", "A time range around the selected clips", "Edit", "range selection time clips around", S([ap](Screen* a, Song* s) {
      double lo = 0, hi = 0;
      int top = 1 << 30, bottom = -1;
      for (const std::string& id : a->selected()) { int t; if (clipOf(*s, id, &t)) { top = std::min(top, t); bottom = std::max(bottom, t); } }
      if (bottom < 0 || !selSpan(a, *s, lo, hi)) { say(ap, "Select clips first"); return; }
      a->select({}, false);
      a->setRange({lo, hi, rowKey(*s, top), rowKey(*s, bottom)});
    }));

  // ---- moving and shaping clips
  auto move = [S](int dir, std::function<double(Screen*, Song*)> by) { return S([dir, by](Screen* a, Song* s) { moveBy(a, s, dir * by(a, s)); }); };
  auto grid = [](Screen* a, Song*) { return gridOf(a); };
  auto beat = [](Screen*, Song*) { return 1.0; };
  auto bar = [](Screen* a, Song* s) { double lo, hi; return s->sigs.at(selSpan(a, *s, lo, hi) ? lo : 0).barLen(); };
  auto fine = [](Screen*, Song*) { return 1 / 16.0; };
  C("clip.left", "Move the selected clips back a grid step", "Edit", "nudge move left earlier", move(-1, grid));
  C("clip.right", "Move the selected clips on a grid step", "Edit", "nudge move right later", move(1, grid));
  C("clip.leftBeat", "Move the selected clips back a beat", "Edit", "nudge beat left", move(-1, beat));
  C("clip.rightBeat", "Move the selected clips on a beat", "Edit", "nudge beat right", move(1, beat));
  C("clip.leftBig", "Move the selected clips back a bar", "Edit", "nudge bar left", move(-1, bar));
  C("clip.rightBig", "Move the selected clips on a bar", "Edit", "nudge bar right", move(1, bar));
  C("clip.leftFine", "Move the selected clips back by 1/64 note", "Edit", "nudge fine left tick", move(-1, fine));
  C("clip.rightFine", "Move the selected clips on by 1/64 note", "Edit", "nudge fine right tick", move(1, fine));
  auto toHead = [ap, S](bool end) {
    return S([ap, end](Screen* a, Song* s) {
      double lo, hi;
      if (selSpan(a, *s, lo, hi)) moveBy(a, s, a->cursor() - (end ? hi : lo)); else say(ap, "Select clips first");
    });
  };
  C("clip.toPlayhead", "Move the selected clips to the playhead", "Edit", "move cursor snap start spot", toHead(false));
  C("clip.endToPlayhead", "Move the selected clips so that they end at the playhead", "Edit", "move cursor snap end", toHead(true));
  C("clip.trimStart", "The clip starts at the playhead (what is before is cut off)", "Edit", "trim start left cursor resize", S([ap](Screen* a, Song* s) { trimHere(ap, a, s, true); }));
  C("clip.trimEnd", "The clip ends at the playhead (what is after is cut off)", "Edit", "trim end right cursor resize", S([ap](Screen* a, Song* s) { trimHere(ap, a, s, false); }));
  C("clip.fadeInHere", "Fade in up to the playhead", "Edit", "fade in start cursor", S([ap](Screen* a, Song* s) { fadeHere(ap, a, s, true); }));
  C("clip.fadeOutHere", "Fade out from the playhead", "Edit", "fade out end cursor", S([ap](Screen* a, Song* s) { fadeHere(ap, a, s, false); }));
  C("clip.startLeft", "The clip starts a grid step earlier", "Edit", "resize start left longer", S([](Screen* a, Song* s) { edgeBy(a, s, true, -gridOf(a)); }));
  C("clip.startRight", "The clip starts a grid step later", "Edit", "resize start right shorter", S([](Screen* a, Song* s) { edgeBy(a, s, true, gridOf(a)); }));
  C("clip.shorter", "The clip ends a grid step earlier", "Edit", "resize end length shorter", S([](Screen* a, Song* s) { edgeBy(a, s, false, -gridOf(a)); }));
  C("clip.longer", "The clip ends a grid step later", "Edit", "resize end length longer", S([](Screen* a, Song* s) { edgeBy(a, s, false, gridOf(a)); }));
  C("clip.muteOn", "Mute the selected clips", "Edit", "mute silence clip", S([ap](Screen* a, Song* s) { muteTo(ap, a, s, true); }));
  C("clip.muteOff", "Unmute the selected clips", "Edit", "unmute hear clip", S([ap](Screen* a, Song* s) { muteTo(ap, a, s, false); }));
  C("clip.gainUp", "Clip gain 1 dB louder", "Edit", "gain volume louder clip event", S([ap](Screen* a, Song* s) { gainBy(ap, a, s, 1); }));
  C("clip.gainDown", "Clip gain 1 dB softer", "Edit", "gain volume softer clip event", S([ap](Screen* a, Song* s) { gainBy(ap, a, s, -1); }));
  C("clip.semiUp", "Transpose the selected MIDI clips up a semitone", "Edit", "transpose pitch up semitone", S([ap](Screen* a, Song* s) { transposeClips(ap, a, s, 1); }));
  C("clip.semiDown", "Transpose the selected MIDI clips down a semitone", "Edit", "transpose pitch down semitone", S([ap](Screen* a, Song* s) { transposeClips(ap, a, s, -1); }));
  C("clip.octUp", "Transpose the selected MIDI clips up an octave", "Edit", "transpose pitch up octave", S([ap](Screen* a, Song* s) { transposeClips(ap, a, s, 12); }));
  C("clip.octDown", "Transpose the selected MIDI clips down an octave", "Edit", "transpose pitch down octave", S([ap](Screen* a, Song* s) { transposeClips(ap, a, s, -12); }));
  C("clip.loop", "Loop the clip: repeat it up to the next clip, or take the repeats away", "Edit", "loop region repeat fill", S([ap](Screen* a, Song* s) { loopClips(ap, a, s); }));
  C("clip.splitLoop", "Split the clips at the edges of the range, else of the loop", "Edit", "split locators loop marquee", S([ap](Screen* a, Song* s) {
      double lo, hi;
      std::set<int> ts;
      if (a->timeRange(lo, hi)) { const auto r = a->rangeSel().tracks; ts.insert(r.begin(), r.end()); }
      else { lo = s->loopA; hi = s->loopB; }
      if (hi <= lo) { say(ap, "Set the loop or draw a time range first"); return; }
      for (const std::string& id : a->selected()) { int t; if (clipOf(*s, id, &t)) ts.insert(t); }
      if (ts.empty() && a->selTrack >= 0 && a->selTrack < (int)s->tracks.size()) ts.insert(a->selTrack);
      const std::vector<int> v(ts.begin(), ts.end());
      oneStep(a, s, "Split at the loop", [&] { const bool x = s->cutAcross(v, lo), y = s->cutAcross(v, hi); return x || y; });
    }));
  C("clip.splitHits", "Split the audio clips at their hits (transients)", "Edit", "dynamic split transients hits slice", S([ap](Screen* a, Song* s) {
      bool any = false;
      oneStep(a, s, "Split at hits", [&] {
        for (const std::string& id : a->selected()) if (const Clip* c = clipOf(*s, id); c && !c->midi) any |= s->splitAtHits(id, 0.5);
        return any;
      });
      if (!any) say(ap, "Select an audio clip with clear hits first");
    }));

  // ---- tracks
  C("track.delete", "Delete the selected track", "Edit", "remove track", S([](Screen* a, Song* s) {
      if (a->selTrack < 0 || a->selTrack >= (int)s->tracks.size()) return;
      std::vector<std::string> ids;
      for (int i : a->severalTracks(a->selTrack)) ids.push_back(s->tracks[i].id);
      if (ids.empty()) ids.push_back(s->tracks[a->selTrack].id);
      a->deleteTracksAsk(std::move(ids));
    }));
  C("track.newLike", "New track with the same instrument and effects, without clips", "Edit", "duplicate track settings new", S([ap](Screen* a, Song* s) { trackLike(ap, a, s); }));
  C("track.monitor", "Input monitoring of the selected track: off, auto, in", "Edit", "monitor input hear", S([ap](Screen* a, Song*) {
      if (a->monitorOf && a->onMonitor && a->monitorOf(a->selTrack) >= 0) a->onMonitor(a->selTrack); else say(ap, "This track has no input to monitor");
    }));
  C("track.selPrevAdd", "Add the track above to the selection", "Edit", "select tracks extend up", S([](Screen* a, Song* s) { trackAdd(a, *s, -1); }));
  C("track.selNextAdd", "Add the track below to the selection", "Edit", "select tracks extend down", S([](Screen* a, Song* s) { trackAdd(a, *s, 1); }));
  auto edge = [S](bool last) {
    return S([last](Screen* a, Song* s) {
      const int t = visibleFrom(*s, last ? (int)s->tracks.size() - 1 : 0, last ? -1 : 1);
      if (t >= 0) { a->selectTrack(t); showTrack(a, t); }
    });
  };
  C("track.first", "Select the first track", "Edit", "track top home", edge(false));
  C("track.last", "Select the last track", "Edit", "track bottom end", edge(true));
  for (int n = 1; n <= 8; ++n)
    C("track.mute" + std::to_string(n), "Track " + std::to_string(n) + " on / off", "Edit", "track activator mute number", S([n](Screen* a, Song* s) {
        int k = 0;
        for (int t = 0; t < (int)s->tracks.size(); ++t) if (!s->tracks[t].hidden && ++k == n) { a->toggleTrack(t, "mute"); return; }
      }));
  C("track.clearMutes", "Unmute every track", "Edit", "mute off all tracks clear", S([](Screen* a, Song* s) {
      const size_t steps = s->history().undoSteps().size();
      for (int t = 0; t < (int)s->tracks.size(); ++t) if (s->tracks[t].mute) a->toggleTrack(t, "mute");
      if (s->history().undoSteps().size() > steps + 1) s->squashSince(steps, "Unmute every track");
    }));
  C("track.louder", "The selected track 1 dB louder", "Edit", "track volume up fader", S([ap](Screen* a, Song* s) { trackVolume(ap, a, s, 1); }));
  C("track.softer", "The selected track 1 dB softer", "Edit", "track volume down fader", S([ap](Screen* a, Song* s) { trackVolume(ap, a, s, -1); }));
  C("auto.write", "Record automation on / off", "Edit", "automation write touch latch record", [A] { A->setAutoRec(A->autoRec == Screen::AutoRec::Off ? A->autoMode : Screen::AutoRec::Off); },
    [A] { return A->autoRec != Screen::AutoRec::Off; });

  // ---- modes and tools
  auto drag = [ap, A](int m) { return [ap, A, m] { A->setDragMode(A->dragMode == m && keySetNow(*ap) != "protools" ? 0 : m); }; };
  C("mode.shuffle", "Shuffle: clips close up without gaps (ripple)", "Edit", "shuffle ripple edit mode", drag(3), [A] { return A->dragMode == 3; });
  C("mode.xfade", "Clips that overlap crossfade by themselves", "Edit", "auto crossfade mode", drag(2), [A] { return A->dragMode == 2; });
  C("mode.slip", "Slip: clips move freely, off the grid", "Edit", "slip edit mode free", S([ap](Screen* a, Song*) { setMode(ap, a, 1); }));
  C("mode.grid", "Grid: clips move on the grid", "Edit", "grid edit mode snap", S([ap](Screen* a, Song*) { setMode(ap, a, 2); }));
  C("mode.next", "Next edit mode: Shuffle, Slip, Grid", "Edit", "edit mode cycle", S([ap](Screen* a, Song*) { setMode(ap, a, (modeNow(a) + 1) % 3); }));
  auto tool = [ap, A](T t) { return [ap, A, t] { A->setTool(A->tool == t && !keySetOn(*ap) ? T::Pointer : t); }; };
  C("tool.glue", "Glue tool on / off", "Edit", "tool glue join", tool(T::Glue), [A] { return A->tool == T::Glue; });
  C("tool.mute", "Mute tool on / off", "Edit", "tool mute clips", tool(T::Mute), [A] { return A->tool == T::Mute; });
  C("tool.next", "Next tool", "Edit", "tool cycle next", [A] { toolStep(A, 1); });
  C("tool.prev", "Previous tool", "Edit", "tool cycle previous", [A] { toolStep(A, -1); });
  C("tools.letters", "Tool menu: press a letter to pick the tool", "Edit", "tool menu letters logic", S([ap, st](Screen*, Song*) { toolLetters(ap, *st); }));
  app.ui().keyFirst = [ap, st](ui::View* layer, const KeyEvent& e) {
    if (!st->letters || layer != st->letters || (e.mods & (kPrimary | kAlt))) return false;
    auto it = st->letter.find(e.key);
    if (it == st->letter.end()) return false;
    const std::function<void()> f = it->second;
    st->letters = nullptr;
    ap->ui().closeLayer(layer);
    f();
    return true;
  };

  // ---- view
  for (int n = 1; n <= 5; ++n) {
    static const double kPpb[] = {3, 8, 20, 50, 140};
    C("view.zoom" + std::to_string(n), "Zoom level " + std::to_string(n) + (n == 1 ? " (far out)" : n == 5 ? " (close)" : ""), "View", "zoom preset level", S([n](Screen* a, Song*) {
        a->songOverview()->drop();
        ui::ArrView& v = a->view();  // the playhead stays where it is on the screen, else the middle does
        const double w = a->timelineWidth(), at = (a->cursor() - v.x0) * v.ppb, x = at >= 0 && at <= w ? at : w / 2, b = v.x0 + x / v.ppb;
        v.ppb = kPpb[n - 1];
        v.x0 = std::max(0.0, b - x / v.ppb);
        a->viewChanged();
      }));
  }
  auto centre = [](Screen* a, double b) {
    a->view().x0 = std::max(0.0, b - a->timelineWidth() / a->view().ppb / 2);
    a->viewChanged();
  };
  C("view.playheadCentre", "Playhead in the centre of the view", "View", "centre center playhead scroll", S([centre](Screen* a, Song*) { centre(a, playPos(a)); }));
  C("view.toSelStart", "Show the start of the selection", "View", "scroll selection start centre", S([centre](Screen* a, Song* s) { double lo, hi; if (selSpan(a, *s, lo, hi)) centre(a, lo); }));
  C("view.toSelEnd", "Show the end of the selection", "View", "scroll selection end centre", S([centre](Screen* a, Song* s) { double lo, hi; if (selSpan(a, *s, lo, hi)) centre(a, hi); }));
  auto scroll = [S](double pages) { return S([pages](Screen* a, Song*) { a->scrollBy(std::max(pages * a->timelineWidth() / a->view().ppb, -a->view().x0), 0); }); };
  C("view.scrollLeft", "Scroll back", "View", "scroll left earlier", scroll(-0.25));
  C("view.scrollRight", "Scroll on", "View", "scroll right later", scroll(0.25));
  C("view.pageLeft", "A page back", "View", "page left scroll", scroll(-0.9));
  C("view.pageRight", "A page on", "View", "page right scroll", scroll(0.9));
  auto rows = [S, st](float h) {
    return S([st, h](Screen* a, Song*) {
      const bool there = std::fabs(a->trackScale() - h) < 0.01f;
      if (!there) st->rows = a->trackScale();
      a->setTrackScale(there && st->rows > 0 ? st->rows : h);
      if (!there && std::fabs(a->trackScale() - st->rows) < 0.01f) st->rows = 0;
    });
  };
  C("view.tracksTall", "Tall tracks and back", "View", "track height maximum toggle", rows(2.2f));
  C("view.tracksSmall", "Low tracks and back", "View", "track height minimum toggle", rows(0.45f));

  // ---- the note editor
  auto N = [ap](std::function<void(ui::PianoRoll*)> f) {
    return [ap, f] {
      ui::PianoRoll* p = ap->arrangement()->pianoRoll();
      if (p->isOpen()) f(p); else say(ap, "Open the note editor first");
    };
  };
  auto up = [N](int semis) { return N([semis](ui::PianoRoll* p) { if (p->selCount()) p->transposeSel(semis); }); };
  C("note.up", "Selected notes up a semitone", "Notes", "transpose up pitch", up(1));
  C("note.down", "Selected notes down a semitone", "Notes", "transpose down pitch", up(-1));
  C("note.octUp", "Selected notes up an octave", "Notes", "transpose octave up", up(12));
  C("note.octDown", "Selected notes down an octave", "Notes", "transpose octave down", up(-12));
  C("note.left", "Selected notes back a grid step", "Notes", "nudge move left", N([](ui::PianoRoll* p) { p->arrowSel(-1, false, false, false); }));
  C("note.right", "Selected notes on a grid step", "Notes", "nudge move right", N([](ui::PianoRoll* p) { p->arrowSel(1, false, false, false); }));
  C("note.leftFine", "Selected notes back by 1/64 note", "Notes", "nudge fine left", N([](ui::PianoRoll* p) { p->arrowSel(-1, false, false, true); }));
  C("note.rightFine", "Selected notes on by 1/64 note", "Notes", "nudge fine right", N([](ui::PianoRoll* p) { p->arrowSel(1, false, false, true); }));
  auto by = [N, ap](int dir, bool bars) {
    return N([ap, dir, bars](ui::PianoRoll* p) {
      const Song* s = ap->arrangement()->song();
      p->nudgeSel(dir * (bars && s ? s->sigs.at(p->clipStart).barLen() : 1.0));
    });
  };
  C("note.leftBeat", "Selected notes back a beat", "Notes", "nudge beat left", by(-1, false));
  C("note.rightBeat", "Selected notes on a beat", "Notes", "nudge beat right", by(1, false));
  C("note.leftBig", "Selected notes back a bar", "Notes", "nudge bar left", by(-1, true));
  C("note.rightBig", "Selected notes on a bar", "Notes", "nudge bar right", by(1, true));
  C("note.shorter", "Selected notes a grid step shorter", "Notes", "length shorter", N([](ui::PianoRoll* p) { p->arrowSel(-1, true, false, false); }));
  C("note.longer", "Selected notes a grid step longer", "Notes", "length longer", N([](ui::PianoRoll* p) { p->arrowSel(1, true, false, false); }));
  C("note.copy", "Copy the selected notes", "Notes", "copy notes", N([](ui::PianoRoll* p) { p->copySel(false); }));
  C("note.cut", "Cut the selected notes", "Notes", "cut notes", N([](ui::PianoRoll* p) { p->copySel(true); }));
  C("note.paste", "Paste notes", "Notes", "paste notes", N([](ui::PianoRoll* p) { p->paste(); }));
  C("note.selectNone", "Select no note", "Notes", "deselect notes none", N([](ui::PianoRoll* p) { p->selectAll(false); }));
  C("note.selTop", "Select the highest notes", "Notes", "select top highest melody", N([](ui::PianoRoll* p) { p->pickNotes(pr::PickBy::Top); }));
  C("note.selLow", "Select the lowest notes", "Notes", "select lowest bass", N([](ui::PianoRoll* p) { p->pickNotes(pr::PickBy::Low); }));
  auto fx = [N](pr::Fx how) { return N([how](ui::PianoRoll* p) { p->noteFx(how); }); };
  C("note.glue", "Join the notes of one key", "Notes", "glue join merge notes", fx(pr::Fx::Glue));
  C("note.chop", "Chop the notes on the grid", "Notes", "chop slice grid steps", fx(pr::Fx::Chop));
  C("note.legato", "Legato: every note reaches the next one", "Notes", "legato connect length", fx(pr::Fx::Legato));
  C("note.strum", "Strum the chords", "Notes", "strum guitar chords", fx(pr::Fx::Strum));
  auto moves = [N](ui::MoveEdit::Kind k, int what = 0) { return N([k, what](ui::PianoRoll* p) { p->openMoves(k, what); }); };
  using ME = ui::MoveEdit;
  C("note.arpeggiate", "Arpeggiate the chords", "Notes", "arpeggiate arpeggio arp chords broken", moves(ME::Arpeggio));
  C("note.shufflePitch", "Shuffle the pitches of the notes", "Notes", "shuffle random pitches swap", moves(ME::Shuffle, ME::Pitches));
  C("note.shuffleVel", "Shuffle the velocities of the notes", "Notes", "shuffle random velocity loudness swap", moves(ME::Shuffle, ME::Loudness));
  C("note.shuffleLen", "Shuffle the lengths of the notes", "Notes", "shuffle random lengths swap", moves(ME::Shuffle, ME::Lengths));
  C("note.speed", "Speed up or slow down the notes", "Notes", "speed up slow down curve accelerando ritardando warp time", moves(ME::Speed));
  C("note.flam", "Flam and grace notes", "Notes", "flam drag grace notes ruff", moves(ME::Flam));
  C("note.typeVelocity", "Type the velocity of the selected notes", "Notes", "velocity number type loudness", N([](ui::PianoRoll* p) { p->openTypeVelocity(); }));
  C("note.humanize", "Humanize the notes", "Notes", "humanize random timing", fx(pr::Fx::Humanize));
  C("note.flip", "Flip the notes upside down", "Notes", "flip mirror invert pitch", fx(pr::Fx::Flip));
  C("note.quantHalf", "Quantize the notes halfway", "Notes", "quantize 50 percent iterative", fx(pr::Fx::Half50));
  C("note.unquantize", "Back to the timing as played", "Notes", "undo quantize dequantize original", N([](ui::PianoRoll* p) { p->backToPlayed(); }));
  C("note.split", "Split the notes at the playhead", "Notes", "split cut notes playhead", N([ap](ui::PianoRoll* p) { splitNotes(ap, p); }));
  C("note.snap", "Note editor: grid on / off", "Notes", "snap grid notes", N([ap, st](ui::PianoRoll* p) {
      if (p->snap > 0) { st->noteSnap = p->snap; st->noteSmart = p->smart; p->setSnap(0); }
      else { p->setSnap(st->noteSnap); p->setSmart(st->noteSmart); }
      say(ap, p->snap > 0 ? "The note grid is on" : "The note grid is off");
    }), [A] { return A->pianoRoll()->isOpen() && A->pianoRoll()->snap > 0; });
  C("note.stepIn", "Step input on / off", "Notes", "step input record keyboard", N([](ui::PianoRoll* p) { p->setStepIn(!p->stepIn()); }), [A] { return A->pianoRoll()->isOpen() && A->pianoRoll()->stepIn(); });
  C("note.chords", "Chords window", "Notes", "chord progression stamp", N([](ui::PianoRoll* p) { p->openChords(); }));
  C("note.zoomIn", "Note editor: zoom in on time", "Notes", "zoom in time", N([&R](ui::PianoRoll* p) { zoomNotes(R, p, 1.3f, true); }));
  C("note.zoomOut", "Note editor: zoom out on time", "Notes", "zoom out time", N([&R](ui::PianoRoll* p) { zoomNotes(R, p, 1 / 1.3f, true); }));
  C("note.rowsTaller", "Note editor: taller rows", "Notes", "zoom rows keys taller", N([&R](ui::PianoRoll* p) { zoomNotes(R, p, 1.2f, false); }));
  C("note.rowsLower", "Note editor: lower rows", "Notes", "zoom rows keys lower", N([&R](ui::PianoRoll* p) { zoomNotes(R, p, 1 / 1.2f, false); }));
}

}  // namespace fn::ease
