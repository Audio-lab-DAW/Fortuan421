// Fortuan Native: the functions behind the keys of Ableton Live and Bitwig Studio (Ilja, 24 Dec 2026: "make them exactly
// or very close to like Ableton and Bitwig, and add functions that aren't in the DAW that should be there because it's a
// shortcut that Ableton has"). The key table is in keys.cpp; this file holds the commands those keys run that the app did
// not have yet: fades and crossfades (Cmd+Alt+F), the jump to the previous or next hit of an audio clip (Alt + Left or
// Right), zoom to the selection and back (Z, X), the grid keys (Cmd+1 to 5), loop the selection (Cmd+L), cut and paste
// time, reverse (R), deactivate (0), fold (U), the tool keys and the note editor's selection keys.
// Commands only: nothing here draws or keeps a timer (docs/perf/cpu-rules.md).
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>

#include "arrange/arrange.h"
#include "arrange/song_overview.h"
#include "arrange/snap.h"
#include "arrange/warp_bar.h"
#include "core/app_core.h"
#include "devices/browser.h"
#include "devices/dock.h"
#include "ease/ease.h"
#include "ease/daw_util.h"
#include "ease/holds.h"
#include "ease/key_sets.h"
#include "pianoroll/piano_roll.h"
#include "rest/clip_menu.h"
#include "song/arrange_range.h"

namespace fn::ease {
using frame::CommandDef;
using frame::Registry;

namespace {


struct DawState {
  Screen::ViewState back;              // the arrangement's view before Zoom to selection or Fit (on = there is one)
  bool noteBack = false;               // the same for the note editor
  double nx0 = 0, nppb = 40;
  float nrowH = 12, ny0 = 0;
  std::string lastGrid;                // the fixed grid before Adaptive was switched on
};

// the audio clips the fade keys work on: with a time range the ones it touches on its tracks, else the selected ones
std::vector<const song::Clip*> audioTargets(Screen* a, song::Song* s) {
  std::vector<const song::Clip*> out;
  double ra, rb;
  if (a->timeRange(ra, rb)) {
    for (int t : a->rangeSel().tracks)
      for (const song::Clip& c : s->tracks[t].clips)
        if (!c.midi && c.start < rb - kEps && c.start + c.len > ra + kEps) out.push_back(&c);
    return out;
  }
  for (const std::string& id : a->selected()) {
    int t, c;
    if (s->findClip(id, t, c) && !s->tracks[t].clips[c].midi) out.push_back(&s->tracks[t].clips[c]);
  }
  return out;
}

// ---------------------------------------------------------------------------------------------------- fades

// Create fade or crossfade, as in Live. A range over a clip's start: a fade in up to the range's end; over its end: a
// fade out from the range's start; over the join of two clips: a crossfade. No range: two or more selected clips of a
// track are crossfaded, one clip gets a short fade at both ends.
void fadeCmd(AppCore* ap) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  struct Fade { std::string id; double fi, fo; };
  std::vector<Fade> fades;
  std::vector<std::string> joins;  // the first clip of each join
  auto shortFade = [](const song::Clip& c) { return std::min(0.25, c.len / 4); };
  double ra, rb;
  if (a->timeRange(ra, rb)) {
    for (int t : a->rangeSel().tracks) {
      std::vector<const song::Clip*> cs;
      for (const song::Clip& c : s->tracks[t].clips) if (!c.midi && c.start < rb - kEps && c.start + c.len > ra + kEps) cs.push_back(&c);
      std::sort(cs.begin(), cs.end(), [](const song::Clip* x, const song::Clip* y) { return x->start < y->start; });
      std::vector<char> inUsed(cs.size(), 0), outUsed(cs.size(), 0);
      for (size_t i = 0; i + 1 < cs.size(); ++i) {  // both edges of a join lie in the range
        const double end = cs[i]->start + cs[i]->len;
        if (end > rb + kEps || cs[i + 1]->start < ra - kEps) continue;
        joins.push_back(cs[i]->id);
        outUsed[i] = inUsed[i + 1] = 1;
      }
      for (size_t i = 0; i < cs.size(); ++i) {
        const song::Clip& c = *cs[i];
        const double end = c.start + c.len;
        const bool startIn = c.start >= ra - kEps, endIn = end <= rb + kEps;
        double fi = c.fi, fo = c.fo;
        if (startIn && endIn) {  // the whole clip: a short fade at each free end
          if (!inUsed[i]) fi = std::max(fi, shortFade(c));
          if (!outUsed[i]) fo = std::max(fo, shortFade(c));
        } else if (startIn && !inUsed[i]) {
          fi = rb - c.start;
        } else if (endIn && !outUsed[i]) {
          fo = end - ra;
        }
        if (fi != c.fi || fo != c.fo) fades.push_back({c.id, fi, fo});
      }
    }
  } else {
    std::map<int, int> perTrack;
    std::vector<const song::Clip*> cs = audioTargets(a, s);
    for (const song::Clip* c : cs) { int t, i; if (s->findClip(c->id, t, i)) ++perTrack[t]; }
    bool several = false;
    for (auto& [t, n] : perTrack) several |= n > 1;
    if (several) { rest::crossfade(*ap, cs[0]->id, false); return; }  // between the selected ones
    for (const song::Clip* c : cs) {
      const double d = shortFade(*c);
      if (c->fi < d || c->fo < d) fades.push_back({c->id, std::max(c->fi, d), std::max(c->fo, d)});
    }
  }
  if (fades.empty() && joins.empty()) {
    say(ap, "Fade: select audio clips, or draw a range over the start, the end or the join of audio clips");
    return;
  }
  const size_t steps = s->history().undoSteps().size();
  bool did = false;
  for (const Fade& f : fades) did |= s->setFades(f.id, f.fi, f.fo, false);
  if (did) a->edited(true);
  for (const std::string& id : joins) {
    a->sel.clear();  // crossfade() also takes the selected clips: here only this join
    did |= rest::crossfade(*ap, id, false);
  }
  if (s->history().undoSteps().size() > steps + 1) s->squashSince(steps, joins.empty() ? "Fade" : "Fade and crossfade");
}

void fadesOffCmd(AppCore* ap) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  std::vector<std::string> ids;
  for (const song::Clip* c : audioTargets(a, s)) if (c->fi > 0 || c->fo > 0) ids.push_back(c->id);
  if (ids.empty()) { say(ap, "Delete fades: select audio clips that have a fade"); return; }
  const size_t steps = s->history().undoSteps().size();
  for (const std::string& id : ids) s->setFades(id, 0, 0, false);
  if (ids.size() > 1) s->squashSince(steps, "Delete fades");
  a->edited(true);
}

// ---------------------------------------------------------------------------------------------------- hits

// where the playhead stops on its way with Alt + Left or Right: the hits of the audio clip (the selected one, else the
// one under the playhead on the selected track), the clip edges of that track, the markers and the section starts
// (at the join of two clips: the one on the side the playhead goes to)
std::vector<double> stops(Screen* a, song::Song* s, int dir, int* track) {
  std::vector<double> at{0};
  if (s->tracks.empty()) return at;
  const double pos = a->cursor();
  int t = std::clamp(a->selTrack, 0, (int)s->tracks.size() - 1);
  const song::Clip* c = nullptr;
  for (const std::string& id : a->selected()) {
    int ti, ci;
    if (!s->findClip(id, ti, ci)) continue;
    t = ti;
    if (!s->tracks[ti].clips[ci].midi) c = &s->tracks[ti].clips[ci];
    break;
  }
  if (!c)
    for (const song::Clip& k : s->tracks[t].clips)
      if (!k.midi && pos + dir * 1e-3 >= k.start && pos + dir * 1e-3 < k.start + k.len) { c = &k; break; }
  if (c)
    if (auto pk = s->peaks.find(c->buf); pk != s->peaks.end()) {
      std::vector<double> secs;
      ui::loudStarts(pk->second, a->wzSens, 0, secs);
      for (double x : secs) {
        const double b = s->beatOfSecond(*c, x);
        if (b > c->start + kEps && b < c->start + c->len - kEps) at.push_back(b);
      }
    }
  for (const song::Clip& k : s->tracks[t].clips) { at.push_back(k.start); at.push_back(k.start + k.len); }
  for (const song::Marker& m : s->markers) at.push_back(m.b);
  for (const song::Section& x : s->sections) at.push_back(x.start);
  std::sort(at.begin(), at.end());
  at.erase(std::unique(at.begin(), at.end(), [](double x, double y) { return std::fabs(x - y) < 1e-4; }), at.end());
  if (track) *track = t;
  return at;
}

// dir: -1 = the stop before the playhead, 1 = the one after it. extend: a time range grows or shrinks with it (Shift)
void hitJump(AppCore* ap, int dir, bool extend) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  int t = 0;
  const std::vector<double> at = stops(a, s, dir, &t);
  const double pos = a->cursor();
  double to = -1;
  if (dir > 0) { for (double b : at) if (b > pos + 1e-4) { to = b; break; } }
  else for (auto it = at.rbegin(); it != at.rend(); ++it) if (*it < pos - 1e-4) { to = *it; break; }
  if (to < 0) return;
  if (extend) {
    const Screen::Range old = a->range;
    double anchor = pos;
    if (old.on()) anchor = std::fabs(old.a - pos) < 1e-4 ? old.b : std::fabs(old.b - pos) < 1e-4 ? old.a : pos;
    Screen::Range r;
    if (std::fabs(to - anchor) > 1e-4) {
      r.a = std::min(anchor, to);
      r.b = std::max(anchor, to);
      r.top = old.on() ? old.top : rowKey(*s, t);
      r.bottom = old.on() ? old.bottom : rowKey(*s, t);
    }
    a->setRange(r);
  } else if (a->range.on()) {
    a->setRange({});
  }
  a->locate(to);
  reveal(a, to);
}

// ---------------------------------------------------------------------------------------------------- zoom

void keepView(Screen* a, DawState& st) {
  a->boxBack.on = false;
  if (st.back.on) return;
  st.back = a->viewState();
  st.back.on = true;
}

void zoomSpan(Screen* a, DawState& st, double lo, double hi) {
  a->songOverview()->drop();
  keepView(a, st);
  ui::ArrView& v = a->view();
  const double w = a->timelineWidth();
  v.ppb = std::clamp(w / ((hi - lo) * 1.08), Screen::kPpbMin, Screen::kPpbMax);
  v.x0 = std::max(0.0, lo - (w / v.ppb - (hi - lo)) / 2);
  a->viewChanged();
}

void zoomSelection(AppCore* ap, DawState& st) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  double lo = 1e300, hi = -1e300;
  if (!a->timeRange(lo, hi))
    for (const std::string& id : a->selected()) {
      int t, c;
      if (!s->findClip(id, t, c)) continue;
      lo = std::min(lo, s->tracks[t].clips[c].start);
      hi = std::max(hi, s->tracks[t].clips[c].start + s->tracks[t].clips[c].len);
    }
  if (hi <= lo && s->loopOn && s->loopB > s->loopA) { lo = s->loopA; hi = s->loopB; }
  if (hi <= lo) { say(ap, "Zoom to selection: select clips or draw a time range first"); return; }
  zoomSpan(a, st, lo, hi);
}

void zoomBack(AppCore* ap, DawState& st) {
  Screen* a = ap->arrangement();
  if (a->zoomBoxBack() || !a->song() || !st.back.on) return;
  ui::ArrView& v = a->view();
  v.x0 = st.back.x0;
  v.ppb = st.back.ppb;
  st.back.on = false;
  a->roam();
  a->viewChanged();
}

void fitWidth(AppCore* ap, DawState& st) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  double lo = 1e18, hi = 0;
  for (const song::Track& t : s->tracks)
    for (const song::Clip& c : t.clips) { lo = std::min(lo, c.start); hi = std::max(hi, c.start + c.len); }
  if (lo > hi) { lo = 0; hi = std::max(8.0, s->endBeat); }
  keepView(a, st);
  ui::ArrView& v = a->view();
  v.ppb = std::clamp(a->timelineWidth() / (std::max(8.0, hi - lo) + 2), Screen::kPpbMin, Screen::kPpbMax);
  v.x0 = std::max(0.0, lo - 1);
  a->viewChanged();
}

void fitHeight(AppCore* ap) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s || a->collapsed) return;
  const float h = std::max(1.f, a->timeline()->frame().height());
  for (int i = 0; i < 3; ++i) {  // lanes and the Master row keep their height: the tracks take what is left
    float rows = 0;
    for (size_t t = 0; t < s->tracks.size(); ++t) rows += a->rowHeight((int)t);
    if (rows <= 0) break;
    a->setTrackScale(a->trackScale() * std::max(1.f, h - (a->contentHeight() - rows)) / rows);
  }
  a->view().y0 = 0;
  a->viewChanged();
}

void zoomTime(AppCore* ap, double factor) {
  Screen* a = ap->arrangement();
  if (!a->song()) return;
  const ui::ArrView& v = a->view();
  const float w = a->timelineWidth(), x = float((a->cursor() - v.x0) * v.ppb);
  a->zoomAt(factor, x >= 0 && x <= w ? x : w / 2);  // around the playhead while it is in sight
}

// ---------------------------------------------------------------------------------------------------- grid

const char* const kFixedId[] = {"8bar", "4bar", "2bar", "bar", "1/2", "1/4", "1/8", "1/16", "1/32"};
const double kFixedBeats[] = {32, 16, 8, 4, 2, 1, 0.5, 0.25, 0.125};
const char* const kTripId[] = {"1/4T", "1/8T", "1/16T"};
constexpr int kFixedN = 9;

int fixedOf(const std::string& id) { for (int i = 0; i < kFixedN; ++i) if (id == kFixedId[i]) return i; return -1; }
int tripOf(const std::string& id) { for (int i = 0; i < 3; ++i) if (id == kTripId[i]) return i; return -1; }
int nearestFixed(double beats) { for (int i = 0; i < kFixedN; ++i) if (kFixedBeats[i] <= beats + 1e-9) return i; return kFixedN - 1; }

std::string gridName(double beats) {
  for (const ui::SnapChoice& c : ui::snapChoices()) if (c.beats > 0 && std::fabs(c.beats - beats) < 1e-6) return c.menu;
  if (std::fabs(beats - 1 / 12.0) < 1e-6) return "1/32 triplet";
  if (std::fabs(beats - 1 / 16.0) < 1e-6) return "1/64";
  return "off";
}

void setArrGrid(AppCore* ap, const std::string& id) {
  ap->frame().prefs.set("arrange.snap", frame::Json(id));
  say(ap, std::string("Grid: ") + ui::snapChoice(id).menu);
}

std::string arrGrid(AppCore* ap) {
  const std::string cur = ap->frame().prefs.text("arrange.snap");
  return cur.empty() ? "auto" : cur;
}

// dir: 1 = narrower (Cmd+1), -1 = wider (Cmd+2). The note editor's own grid while it has the keyboard
void gridStep(AppCore* ap, int dir) {
  if (noteEditorHasKeys(*ap)) {
    ui::PianoRoll* p = ap->arrangement()->pianoRoll();
    const double g = std::clamp((p->snap > 0 ? p->gridNow() : 0.25) * (dir > 0 ? 0.5 : 2.0), 1 / 16.0, 4.0);
    p->setSnap(g);
    say(ap, "Grid: " + gridName(g));
    return;
  }
  const std::string cur = arrGrid(ap);
  if (int i = tripOf(cur); i >= 0) { setArrGrid(ap, kTripId[std::clamp(i + dir, 0, 2)]); return; }
  int i = fixedOf(cur);
  if (i < 0) i = nearestFixed(ap->arrangement()->snapStep());  // adaptive, ticks, off: from the step in use now
  setArrGrid(ap, kFixedId[std::clamp(i + dir, 0, kFixedN - 1)]);
}

void gridTriplet(AppCore* ap) {
  if (noteEditorHasKeys(*ap)) {
    ui::PianoRoll* p = ap->arrangement()->pianoRoll();
    const double g = p->snap > 0 ? p->snap : 0.25, l = std::log2(g * 3);
    const bool trip = std::fabs(l - std::round(l)) < 1e-6;
    const double n = trip ? g * 1.5 : g * 2 / 3;
    if (p->smart) { p->setTriplet(!trip); say(ap, trip ? "Grid: Smart" : "Grid: Smart, triplets"); return; }
    p->setSnap(n);
    say(ap, "Grid: " + gridName(n));
    return;
  }
  const std::string cur = arrGrid(ap);
  static const char* const kPlain[] = {"1/4", "1/8", "1/16"};
  if (int i = tripOf(cur); i >= 0) { setArrGrid(ap, kPlain[i]); return; }
  const int i = fixedOf(cur);
  const double b = i >= 0 ? kFixedBeats[i] : ap->arrangement()->snapStep();
  setArrGrid(ap, b >= 1 ? "1/4T" : b >= 0.5 ? "1/8T" : "1/16T");
}

void gridAdaptive(AppCore* ap, DawState& st) {
  if (noteEditorHasKeys(*ap)) {
    ui::PianoRoll* p = ap->arrangement()->pianoRoll();
    p->setSmart(!p->smart);
    say(ap, "Grid: " + (p->smart ? std::string("Smart") : gridName(p->snap)));
    return;
  }
  const std::string cur = arrGrid(ap);
  if (cur != "auto") { st.lastGrid = cur; setArrGrid(ap, "auto"); return; }
  setArrGrid(ap, st.lastGrid.empty() ? kFixedId[nearestFixed(ap->arrangement()->snapStep())] : st.lastGrid);
}

// ---------------------------------------------------------------------------------------------------- tracks, time

void trackStep(AppCore* ap, int dir) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  const int n = (int)s->tracks.size();
  int t = a->masterSelected() ? (dir < 0 ? n - 1 : n) : a->selTrack + dir;
  while (t >= 0 && t < n && s->tracks[t].hidden) t += dir;
  if (t < 0 || t >= n) return;
  if (a->range.on()) {  // the time selection goes along, as in Live
    Screen::Range r = a->range;
    r.top = r.bottom = rowKey(*s, t);
    a->setRange(r);
  } else if (!a->sel.empty()) {
    a->select({}, false);
  }
  a->selectTrack(t);
  ui::ArrView& v = a->view();
  const float h = a->timeline()->frame().height(), top = a->rowTop(t), bot = top + a->rowHeight(t);
  if (top < v.y0) v.y0 = top;
  else if (bot > v.y0 + h) v.y0 = std::max(0.f, bot - h);
  else return;
  a->viewChanged();
}

void clipsToTrack(AppCore* ap, int dir) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  if (double ra, rb; a->timeRange(ra, rb)) { a->rangeMove(ra, dir, false); return; }
  std::vector<song::Song::ClipMove> m;
  for (const std::string& id : a->selected()) {
    int t, c;
    if (!s->findClip(id, t, c)) continue;
    int to = t + dir;
    while (to >= 0 && to < (int)s->tracks.size() && (s->tracks[to].hidden || s->tracks[to].bus)) to += dir;
    if (to < 0 || to >= (int)s->tracks.size()) to = t;
    m.push_back({id, s->tracks[t].clips[c].start, to});
  }
  if (m.empty()) { say(ap, "Select clips to move to another track"); return; }
  if (s->moveClips(m, false, false)) a->edited(true);
}

// the time range to work on: the drawn one, else the loop
bool timeSpan(AppCore* ap, double& lo, double& hi) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (a->timeRange(lo, hi)) return true;
  if (s->loopOn && s->loopB > s->loopA) { lo = s->loopA; hi = s->loopB; return true; }
  say(ap, "Draw a time range or set the loop first");
  return false;
}

// a range over every track and lane, for Cut, Copy and Paste time
Screen::Range allRows(const song::Song& s, double lo, double hi) {
  Screen::Range r;
  for (const song::Track& t : s.tracks) {
    if (t.hidden) continue;
    if (r.top.empty()) r.top = t.id + "|";
    r.bottom = t.id + "|" + (t.lanes.empty() ? "" : t.lanes.back().key);
  }
  r.a = lo;
  r.b = hi;
  return r;
}

void timeCopy(AppCore* ap, bool cut) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  double lo, hi;
  if (!s || !timeSpan(ap, lo, hi)) return;
  const Screen::Range old = a->range;
  const std::vector<Screen::Range> others = a->more;
  a->setRange(allRows(*s, lo, hi));
  const bool ok = a->rangeCopy(false);
  a->setRange(cut ? Screen::Range{} : old);
  if (!cut) a->more = others;
  if (!ok) return;
  a->keepTimeMarks(lo, hi);
  if (!cut) { say(ap, "Time copied: Paste time puts it in at the playhead"); return; }
  if (s->editTime(1, lo, hi)) a->edited(true);
  a->locate(lo);
}

void timePaste(AppCore* ap) {
  Screen* a = ap->arrangement();
  song::Song* s = a->song();
  if (!s) return;
  const double len = a->rangeClipLen(), at = a->cursor();
  if (len <= 0) { say(ap, "Paste time: cut or copy a time range first"); return; }
  const size_t steps = s->history().undoSteps().size();
  if (!s->editTime(0, at, at + len)) return;
  a->edited(true);
  a->setRange(allRows(*s, at, at + len));  // pasted on the tracks it came from, at the gap
  a->rangePaste();
  a->setRange({});
  if (a->pasteTimeMarks(at)) a->edited(false);
  s->squashSince(steps, "Paste time");
}

// ---------------------------------------------------------------------------------------------------- notes

// the next note from the selected one. dx: earlier or later (the same key first, as in Live), dy: lower or higher
// add: it joins the selection
void noteStep(ui::PianoRoll* p, int dx, int dy, bool add = false) {
  const auto& N = p->notes;
  if (N.empty()) return;
  const std::vector<int> sel = p->selected();
  if (sel.empty()) {  // none yet: the first, or the last
    int best = 0;
    for (int i = 1; i < (int)N.size(); ++i) if ((dx < 0 || dy < 0) ? N[i].s > N[best].s : N[i].s < N[best].s) best = i;
    p->selectIdx({best}, false);
    return;
  }
  int cur = sel[0];
  for (int i : sel) if (dx > 0 ? N[i].s > N[cur].s : N[i].s < N[cur].s) cur = i;
  int best = -1;
  double bestD = 1e18;
  for (int pass = 0; pass < 2 && best < 0; ++pass)  // pass 0: the same key; pass 1: any key
    for (int i = 0; i < (int)N.size(); ++i) {
      if (i == cur) continue;
      const double ds = N[i].s - N[cur].s;
      const int dp = (int)N[i].p - (int)N[cur].p;
      double d;
      if (dx) {
        if (pass == 0 && dp != 0) continue;
        if (ds * dx < 1e-6 && !(std::fabs(ds) < 1e-6 && dp * dx > 0 && pass == 1)) continue;
        d = std::fabs(ds) * 1000 + std::abs(dp);
      } else {
        if (pass == 1) break;
        if (dp * dy <= 0) continue;
        d = std::abs(dp) * 1000 + std::fabs(ds);
      }
      if (d < bestD) { bestD = d; best = i; }
    }
  if (best >= 0) p->selectIdx({best}, add);
}

}  // namespace

bool noteEditorHasKeys(AppCore& app) {
  ui::PianoRoll* p = app.arrangement()->pianoRoll();
  if (!p->isOpen()) return false;
  for (ui::View* v = app.ui().focused(); v; v = v->parent()) if (v == p) return true;
  return false;
}

void installDawCommands(AppCore& app) {
  AppCore* ap = &app;
  Registry& R = app.frame().cmds;
  Screen* A = app.arrangement();
  auto st = std::make_shared<DawState>();
  using T = Screen::Tool;
  // `over`: the command exists already and gets this version
  auto C = [&R](const char* id, const char* title, const char* group, const char* kw, std::function<void()> run,
                std::function<bool()> checked = nullptr, bool over = false) {
    if (!over && R.find(id)) return;
    CommandDef d;
    d.id = id; d.title = title; d.group = group; d.keywords = kw; d.run = std::move(run); d.checked = std::move(checked);
    R.add(std::move(d));
  };
  // a song edit: needs a song, the arrangement shown
  auto S = [ap](std::function<void(Screen*, song::Song*)> f) {
    return [ap, f] {
      song::Song* s = ap->arrangement()->song();
      if (!s) { say(ap, "Open a song first"); return; }
      ap->showArrangement(true);
      f(ap->arrangement(), s);
    };
  };
  // the key of the tool in use goes back to the Pointer; with the shortcuts of another DAW it stays, as it does there
  auto tool = [ap, A](T t) { return [ap, A, t] { A->setTool(A->tool == t && !keySetOn(*ap) ? T::Pointer : t); }; };
  auto toolOn = [A](T t) { return [A, t] { return A->tool == t; }; };

  // ---- transport
  C("transport.continue", "Play on from where it stopped / stop", "Transport", "continue resume play stop point shift space ableton",
    [A] { if (!A->song()) return; if (A->playing()) A->stop(); else A->play(A->beatNow()); });
  C("loop.selection", "Loop the selection (nothing selected: loop on / off)", "Transport", "loop selection range clips brace ableton bitwig", S([&R](Screen* a, song::Song*) {
      double lo, hi;
      if (a->timeRange(lo, hi) || !a->sel.empty()) R.run("time.loop");
      else a->toggleLoop();
    }));
  C("loop.select", "Select what is in the loop", "Transport", "select loop contents range brace", S([ap](Screen* a, song::Song* s) {
      if (s->loopB <= s->loopA || s->tracks.empty()) { say(ap, "Set the loop first"); return; }
      const int t = std::clamp(a->selTrack, 0, (int)s->tracks.size() - 1);
      a->select({}, false);
      a->setRange({s->loopA, s->loopB, rowKey(*s, t), rowKey(*s, t)});
    }));
  C("nav.hitPrev", "Previous marker, clip edge or hit (transient)", "Transport", "marker locator clip edge previous hit transient jump insert ableton option left",
    [ap] { hitJump(ap, -1, false); });
  C("nav.hitNext", "Next marker, clip edge or hit (transient)", "Transport", "marker locator clip edge next hit transient jump insert ableton option right",
    [ap] { hitJump(ap, 1, false); });
  C("nav.hitPrevSel", "Select back to the previous hit (transient) or clip edge", "Transport", "transient previous select extend range", [ap] { hitJump(ap, -1, true); });
  C("nav.hitNextSel", "Select on to the next hit (transient) or clip edge", "Transport", "transient next select extend range", [ap] { hitJump(ap, 1, true); });

  // ---- tracks
  C("track.newReturn", "New return track", "Edit", "return send bus aux track new", S([ap](Screen* a, song::Song* s) {
      if (s->addReturn(fm::Value(), -1).empty()) { say(ap, "No return track could be added"); return; }
      a->edited(true);
    }));
  C("track.selPrev", "Select the track above", "Edit", "track up previous select arrow", [ap] { trackStep(ap, -1); });
  C("track.selNext", "Select the track below", "Edit", "track down next select arrow", [ap] { trackStep(ap, 1); });
  C("track.fold", "Fold or unfold the selected track (a group: its tracks, a track: its automation lanes)", "Edit", "fold unfold collapse expand group lanes", S([](Screen* a, song::Song* s) {
      const int t = a->selTrack;
      if (t < 0 || t >= (int)s->tracks.size()) return;
      if (s->tracks[t].group ? s->setFold(t, !s->tracks[t].fold) : s->toggleLanes(t)) a->edited(false);
    }));
  C("track.foldAll", "Fold or unfold every group", "Edit", "fold unfold all groups collapse expand", S([ap](Screen* a, song::Song* s) {
      bool open = false, any = false;
      for (const song::Track& t : s->tracks) if (t.group) { any = true; open |= !t.fold; }
      if (!any) { say(ap, "This song has no groups to fold"); return; }
      const size_t steps = s->history().undoSteps().size();
      for (int t = 0; t < (int)s->tracks.size(); ++t) if (s->tracks[t].group && s->tracks[t].fold != open) s->setFold(t, open);
      s->squashSince(steps, open ? "Fold every group" : "Unfold every group");
      a->edited(false);
    }));
  C("auto.mode", "Automation mode: every track's automation lanes on / off", "View", "automation mode lanes show hide all tracks ableton",
    S([](Screen* a, song::Song*) { a->allLanes(false); }), [A] { return A->allLanesOn(); });
  C("track.taller", "Taller tracks", "View", "track height zoom taller bigger", S([](Screen* a, song::Song*) { a->setTrackScale(a->trackScale() * 1.2f); }));
  C("track.lower", "Lower tracks", "View", "track height zoom lower smaller", S([](Screen* a, song::Song*) { a->setTrackScale(a->trackScale() / 1.2f); }));

  // ---- editing
  C("edit.rename", "Rename (the selected clip, else the selected track)", "Edit", "rename name clip track", S([&R](Screen* a, song::Song*) {
      R.run(a->sel.empty() ? "track.rename" : "clip.rename");  // several selected: all of them (arrange/rename_many.cpp)
    }));
  C("edit.deactivate", "Deactivate (mute) the selection: the range, the clips, else the track", "Edit", "deactivate mute clip track zero ableton", S([&R](Screen* a, song::Song*) {
      R.run(a->range.on() ? "range.mute" : a->sel.empty() ? "track.mute" : "clip.mute");
    }));
  C("clip.split", "Split clip at the playhead (with a time range: at its edges)", "Edit", "split cut clip playhead range", S([](Screen* a, song::Song* s) {
      if (a->range.on()) a->rangeSplit();
      else a->splitAtPlayhead();
    }), nullptr, true);
  for (int n : {2, 3, 4, 6, 8, 16})
    C(("clip.chop" + std::to_string(n)).c_str(), ("Chop into " + std::to_string(n) + " equal pieces (the clips, or the notes selected in the note editor)").c_str(), "Edit",
      "chop slice divide split equal pieces parts clip notes", S([ap, n](Screen*, song::Song*) { chopInto(ap, n); }));
  C("clip.crop", "Crop the clips to the time range", "Edit", "crop trim clip range selection", S([ap](Screen* a, song::Song* s) {
      double lo, hi;
      if (!a->timeRange(lo, hi)) { say(ap, "Crop: draw a time range over the part to keep first"); return; }
      std::vector<std::string> ids;
      for (int t : a->rangeSel().tracks)
        for (const song::Clip& c : s->tracks[t].clips) if (c.start < hi - kEps && c.start + c.len > lo + kEps) ids.push_back(c.id);
      if (!ids.empty() && s->cropClips(ids, lo, hi)) a->edited(true);
    }));
  C("clip.fade", "Create fade or crossfade (the range, or the selected audio clips)", "Edit", "fade crossfade create in out ableton", S([ap](Screen*, song::Song*) { fadeCmd(ap); }));
  C("clip.fadesOff", "Delete the fades (the range, or the selected audio clips)", "Edit", "fade delete remove reset", S([ap](Screen*, song::Song*) { fadesOffCmd(ap); }));
  C("clip.reverse", "Reverse the selected audio clips", "Edit", "reverse backwards audio clip", S([ap](Screen* a, song::Song* s) {
      std::vector<std::string> ids;
      for (const std::string& id : a->selected()) { int t, c; if (s->findClip(id, t, c) && !s->tracks[t].clips[c].midi) ids.push_back(id); }
      if (ids.empty()) { say(ap, "Reverse: select an audio clip first"); return; }
      rest::reverseClips(*ap, ids);
    }));
  C("clip.newMidi", "Insert an empty MIDI clip (the range, else one bar at the playhead)", "Edit", "insert new empty midi clip notes", S([ap](Screen* a, song::Song* s) {
      int t = a->selTrack;
      double lo, hi;
      if (a->timeRange(lo, hi)) { if (auto rows = a->rangeRows(); !rows.empty()) t = rows.front().track; }
      else { lo = s->sigs.barAt(a->cursor()); hi = lo + s->sigs.at(lo).barLen(); }
      const std::string id = t >= 0 && t < (int)s->tracks.size() ? s->addMidiClip(t, lo, hi - lo) : "";
      if (id.empty()) { say(ap, "Insert MIDI clip: select an instrument track first"); return; }
      a->edited(true);
      a->setRange({});
      a->select({id}, false);
    }));
  C("clip.trackUp", "Move the selected clips to the track above", "Edit", "move track up clips", [ap] { clipsToTrack(ap, -1); });
  C("clip.trackDown", "Move the selected clips to the track below", "Edit", "move track down clips", [ap] { clipsToTrack(ap, 1); });
  C("time.cut", "Cut time (the range on every track, closing the gap)", "Edit", "cut time range all tracks", S([ap](Screen*, song::Song*) { timeCopy(ap, true); }));
  C("time.copy", "Copy time (the range on every track)", "Edit", "copy time range all tracks", S([ap](Screen*, song::Song*) { timeCopy(ap, false); }));
  C("time.paste", "Paste time (at the playhead, moving the rest later)", "Edit", "paste time insert range all tracks", S([ap](Screen*, song::Song*) { timePaste(ap); }));

  // ---- tools
  C("tool.pointer", "Pointer tool", "Edit", "tool pointer arrow select", [A] { A->setTool(T::Pointer); }, toolOn(T::Pointer));
  C("tool.pencil", "Draw (pencil) tool on / off", "Edit", "tool pencil draw mode pen", tool(T::Pencil), toolOn(T::Pencil));
  C("tool.eraser", "Eraser tool on / off", "Edit", "tool eraser delete rubber", tool(T::Eraser), toolOn(T::Eraser));
  C("tool.lasso", "Lasso tool on / off: a loose shape around notes or automation dots", "Edit", "tool lasso loose shape select notes dots transform", tool(T::Lasso), toolOn(T::Lasso));
  C("tool.listen", "Listen tool on / off (hold Y: press on a clip to hear only it, drag on the ruler to scrub)", "Edit", "tool listen hear solo clip scrub audition ruler",
    tool(T::Listen), toolOn(T::Listen));
  C("tool.fade", "Fade tool on / off", "Edit", "tool fade handles", tool(T::Fade), toolOn(T::Fade));

  // ---- view
  C("view.zoomSel", "Zoom to the selection", "View", "zoom selection range clips fit", S([ap, st](Screen*, song::Song*) { zoomSelection(ap, *st); }));
  C("view.zoomBack", "Zoom back (the view before Zoom to the selection)", "View", "zoom back previous view", S([ap, st](Screen*, song::Song*) { zoomBack(ap, *st); }));
  C("view.zoomToggle", "Zoom to the selection and back (nothing selected: the whole song)", "View", "zoom toggle selection fit back z", S([ap, st](Screen* a, song::Song*) {
      double lo, hi;
      if (st->back.on || a->boxBack.on) zoomBack(ap, *st);
      else if (a->timeRange(lo, hi) || !a->sel.empty()) zoomSelection(ap, *st);
      else fitWidth(ap, *st);
    }));
  C("view.zoomBox", "Zoom to a box: draw it over the tracks (or hold Z and drag)", "View", "zoom box rectangle drag area", S([ap](Screen* a, song::Song*) {
      a->zoomOnce = true;
      ap->ui().pointerShape();
      say(ap, "Drag a box over the tracks. X zooms back.");
    }));
  C("view.zoomLoop", "Zoom to the loop", "View", "zoom loop cycle locators fit", S([ap, st](Screen* a, song::Song* s) {
      if (s->loopB <= s->loopA) { say(ap, "Set the loop first"); return; }
      zoomSpan(a, *st, s->loopA, s->loopB);
    }));
  C("view.zoomAll", "The whole song in view: its width and all tracks", "View", "zoom fit everything whole song tracks", S([ap, st](Screen*, song::Song*) { fitWidth(ap, *st); fitHeight(ap); }));
  C("view.fitWidth", "Fit the song's width in the view", "View", "zoom fit whole song width", S([ap, st](Screen*, song::Song*) { fitWidth(ap, *st); }));
  C("view.fitHeight", "Fit all tracks in the view's height", "View", "zoom fit tracks height", S([ap](Screen*, song::Song*) { fitHeight(ap); }));
  C("view.zoomTimeIn", "Zoom in on time", "View", "zoom in time wider plus", S([ap](Screen*, song::Song*) { zoomTime(ap, 1.3); }));
  C("view.zoomTimeOut", "Zoom out on time", "View", "zoom out time narrower minus", S([ap](Screen*, song::Song*) { zoomTime(ap, 1 / 1.3); }));
  C("browser.search", "Search in the browser", "View", "search find browser instruments effects presets samples", [ap, &R] {
      if (!ap->arrangement()->song()) return;
      dev::DevicesDock* d = ap->devicesDock();
      if (d->hidden() || !d->browserOpen()) R.run("view.browser");
      if (ui::TextField* f = d->browser()->searchField()) ap->ui().focus(f);
    });

  // ---- grid
  C("grid.narrow", "Narrower grid", "Edit", "grid snap finer narrow halve", [ap] { gridStep(ap, 1); });
  C("grid.widen", "Wider grid", "Edit", "grid snap coarser widen double", [ap] { gridStep(ap, -1); });
  C("grid.triplet", "Triplet grid on / off", "Edit", "grid snap triplet", [ap] { gridTriplet(ap); },
    [ap] { return tripOf(arrGrid(ap)) >= 0; });
  C("grid.adaptive", "Smart snap (follows the zoom and what is there) on / off", "Edit", "grid snap smart adaptive fixed zoom magnetic", [ap, st] { gridAdaptive(ap, *st); },
    [ap] { return arrGrid(ap) == "auto"; });

  // ---- the note editor
  auto N = [ap](std::function<void(ui::PianoRoll*)> f) {
    return [ap, f] {
      ui::PianoRoll* p = ap->arrangement()->pianoRoll();
      if (p->isOpen()) f(p);
      else say(ap, "Open the note editor first");
    };
  };
  using NT = ui::PianoRoll::Tool;
  auto keepNotes = [st](ui::PianoRoll* p) {
    if (st->noteBack) return;
    const ui::PrCanvas* c = p->canvas();
    st->noteBack = true;
    st->nx0 = c->x0; st->nppb = c->ppb; st->nrowH = c->rowH; st->ny0 = c->y0;
  };
  C("note.drawMode", "Draw mode on / off (the note editor's Draw tool)", "Notes", "draw mode pencil pen tool", N([](ui::PianoRoll* p) { p->setTool(p->tool == NT::Draw ? NT::Select : NT::Draw); }),
    [A] { return A->pianoRoll()->isOpen() && A->pianoRoll()->tool == NT::Draw; });
  C("note.invert", "Invert the note selection", "Notes", "invert selection select others", N([](ui::PianoRoll* p) {
      std::vector<int> ix;
      for (int i = 0; i < (int)p->notes.size(); ++i) if (!(i < (int)p->sel.size() && p->sel[i])) ix.push_back(i);
      p->selectIdx(ix, false);
    }));
  C("note.selPrev", "Select the previous note", "Notes", "select previous note left", N([](ui::PianoRoll* p) { noteStep(p, -1, 0); }));
  C("note.selNext", "Select the next note", "Notes", "select next note right", N([](ui::PianoRoll* p) { noteStep(p, 1, 0); }));
  C("note.selPrevAdd", "Add the previous note to the selection", "Notes", "select previous note extend left", N([](ui::PianoRoll* p) { noteStep(p, -1, 0, true); }));
  C("note.selNextAdd", "Add the next note to the selection", "Notes", "select next note extend right", N([](ui::PianoRoll* p) { noteStep(p, 1, 0, true); }));
  C("note.selUp", "Select the nearest higher note", "Notes", "select note above up higher", N([](ui::PianoRoll* p) { noteStep(p, 0, 1); }));
  C("note.selDown", "Select the nearest lower note", "Notes", "select note below down lower", N([](ui::PianoRoll* p) { noteStep(p, 0, -1); }));
  C("note.velUp", "Selected notes louder (velocity up)", "Notes", "velocity louder up", N([](ui::PianoRoll* p) { if (p->selCount()) p->velocity(pr::Vel::Louder); }));
  C("note.velDown", "Selected notes softer (velocity down)", "Notes", "velocity softer down quieter", N([](ui::PianoRoll* p) { if (p->selCount()) p->velocity(pr::Vel::Softer); }));
  // in a clip the notes follow the arrangement's zoom: its own commands answer
  C("note.fitWidth", "Note editor: the whole clip in view", "Notes", "zoom fit width clip", N([&R, keepNotes](ui::PianoRoll* p) {
      if (p->inClip) { R.run("view.fitWidth"); return; }
      keepNotes(p);
      p->canvas()->fit();
      p->canvas()->invalidate();
    }));
  C("note.fitHeight", "Note editor: the notes fill the height", "Notes", "zoom fit height rows notes", N([&R, keepNotes](ui::PianoRoll* p) {
      if (p->inClip) { R.run("view.fitHeight"); return; }
      keepNotes(p);
      p->canvas()->fitRows();
      p->canvas()->invalidate();
    }));
  C("note.zoomSel", "Note editor: zoom to the selected notes", "Notes", "zoom selection notes", N([&R, keepNotes](ui::PianoRoll* p) {
      if (p->inClip) { R.run("view.zoomSel"); return; }
      keepNotes(p);
      p->canvas()->fitNotes(true);
      p->canvas()->invalidate();
    }));
  C("note.zoomToggle", "Note editor: zoom to the selected notes and back (none selected: the whole clip)", "Notes", "zoom toggle selection back z", N([&R, st](ui::PianoRoll* p) {
      if (p->inClip) R.run("view.zoomToggle");
      else R.run(st->noteBack ? "note.zoomBack" : p->selCount() ? "note.zoomSel" : "note.fitWidth");
    }));
  C("note.zoomBack", "Note editor: zoom back", "Notes", "zoom back previous view", N([&R, st](ui::PianoRoll* p) {
      if (p->inClip) { R.run("view.zoomBack"); return; }
      if (!st->noteBack) return;
      ui::PrCanvas* c = p->canvas();
      c->x0 = st->nx0; c->ppb = st->nppb; c->rowH = st->nrowH; c->y0 = st->ny0;
      st->noteBack = false;
      c->invalidate();
    }));
}

}  // namespace fn::ease
