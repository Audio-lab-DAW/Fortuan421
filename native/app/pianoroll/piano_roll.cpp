// Fortuan Native (task NUI stage 10): the piano roll (see piano_roll.h).
#include "core/ui/materials.h"
#include "core/ui/glass_windows.h"
#include "pianoroll/clip_tabs.h"
#include "pianoroll/note_bars.h"
#include "pianoroll/select_box.h"
#include "pianoroll/note_calm.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/glide.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "pianoroll/midi_file.h"
#include "yoga/Yoga.h"
#include <filesystem>
#include <fstream>
#include "include/core/SkPath.h"
#include "include/core/SkPathEffect.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::ui {

namespace {
}  // namespace
const char* PianoRoll::toolTip(Tool t) {
  static const char* kToolTip[] = {
    "Select: click, drag to move, edges resize, drag empty space for a box",
    "Draw: click to add a note, keep dragging to place it; drag its edge for the length",
    "Paint: drag to paint notes one step each",
    "Velocity: drag a note up or down to change how hard it plays",
    "Erase: click or drag over notes to remove them",
    "Slice: drag a line across notes to cut them where it crosses (Alt = to the grid)",
    "Mute: click or drag over notes to mute or unmute them",
    "Hand: drag to move the view",
    "Zoom: click to zoom in (Alt = out), drag a box to zoom to it",
    "Listen: drag over the notes to hear them",
    "Slide: draw into a note for a scoop, out of it for a fall, or on to the next note (Shift = between the rows)"};
  return kToolTip[(int)t];
}
namespace {
// QWERTY piano: the page's keyboard layout (A = C, W = C#, ... K = C an octave up)
int qwertyOffset(Key k) {
  switch (k) {
    case Key::A: return 0; case Key::W: return 1; case Key::S: return 2; case Key::E: return 3; case Key::D: return 4;
    case Key::F: return 5; case Key::T: return 6; case Key::G: return 7; case Key::Y: return 8; case Key::H: return 9;
    case Key::U: return 10; case Key::J: return 11; case Key::K: return 12; case Key::O: return 13; case Key::L: return 14;
    case Key::P: return 15;
    default: return -1;
  }
}
}  // namespace

const char* PianoRoll::toolName(Tool t) {
  static const char* n[] = {"Select", "Draw", "Paint", "Velocity", "Erase", "Slice", "Mute", "Hand", "Zoom", "Listen", "Slide"};
  return n[(int)t];
}

PianoRoll::PianoRoll(ArrangeScreen* s) : fS(s) {
  // One editor, two places: inside the clip (place()) or a floating window over the arrangement (placeWindow()). Both use
  // the same keys and boxes (note_bars.h); nothing is laid out by Yoga here, the host puts every part where it belongs.
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  setHidden(true);
  fCanvas = add<PrCanvas>(this);
  fSteps = add<StepGrid>(this);
  fSteps->setHidden(true);
  buildBar();
  fTabs = add<ClipTabs>(this);
  buildWindow();  // the window's pill, last: over everything in it
  keysTo = s;
  setHost(false);  // the window is the standard (Ilja, 24 Dec 2026); the editor in the clip comes back if it was used last
  refreshBar();
}

std::string PianoRoll::scaleKey() const {
  std::string n = pr::scales()[(size_t)std::max(0, scale)].name;
  for (char& c : n) c = (char)std::tolower((unsigned char)c);
  return n;
}

void PianoRoll::setKey(int r, const std::string& name) {
  const int was = scale, wasRoot = root;
  for (size_t i = 0; i < pr::scales().size(); ++i) {
    scale = (int)i;
    if (scaleKey() == name) { root = ((r % 12) + 12) % 12; break; }
    scale = was;
  }
  if (scale == was && root == wasRoot) return;
  refreshBar();
  fCanvas->invalidate();
}

void PianoRoll::refreshBar() {
  if (!fBar) return;
  fBar->refresh();
  fSelBar->refresh();
  refreshBoxes(true);
  if (!inClip) invalidate();  // the hint line names the tool
  drawAll();
  if (!inClip && isOpen() && fTabs->sync() == fTabs->hidden()) place();  // the first tab, or no longer any
  settingsChanged();
}

void PianoRoll::setTool(Tool t) {
  tool = t;
  refreshBar();
}

double PianoRoll::snapB(double b, bool free, bool fixed) const {
  if (free) return b;
  if (!snapHits().empty()) return nearestHit(b);
  if (snap <= 0) return b;
  if (smart && !fixed) { const double st = gridNow(); return std::round(b / st) * st; }
  if (const song::Song* S = fS->song(); S && snap >= 4 && !S->sigs.flat()) return S->sigs.nearestBar(b + songOff()) - songOff();  // the song's bar lines
  return std::round(b / snap) * snap;
}

void PianoRoll::setKey(int r, int sc) {
  root = std::clamp(r, 0, 11);
  scale = std::clamp(sc, 0, (int)pr::scales().size() - 1);
  refreshBar();
  fCanvas->invalidate();
  settingsChanged();
}

bool PianoRoll::openClips(const std::vector<std::string>& ids) {
  if (ids.empty()) return false;
  const std::string id = ids[0];
  song::Song* S = fS->song();
  int ti;
  const song::Clip* k = S ? S->anyClip(id, &ti) : nullptr;
  if (!k || !k->midi || ti < 0) return false;
  slotClip = S->findSlot(id, slotTrack, slotScene);
  if (slotClip && inClip) { setHost(false); fInClipAfter = true; }  // a slot has no clip in the timeline to sit in: the panel below
  else if (!slotClip && fInClipAfter) { fInClipAfter = false; setHost(true); }
  if (fInClipBtn) fInClipBtn->setHidden(slotClip);
  const bool same = id == clipId;
  if (several() || ids.size() > 1) closeSing();  // a take belongs to the clips it began with
  clipId = id;
  const std::vector<std::string> all = joinable(ids, true);
  const bool sameAll = same && all == partIds();
  if (!same) { sel.clear(); ghost.clear(); startFold(); }
  if (!sameAll) into = 0;
  for (const std::string& p : all) behind.erase(p);
  loadParts(all);
  setHidden(false);
  useCanvases();
  refreshBar();
  relayout();
  rowFollow();  // task WLP5c: in the clip, zoom to the clip and grow its track first, so the notes are fitted into that box
  place();
  if (!sameAll) for (PrCanvas* c : canvases()) { c->fit(); c->needFit = true; }
  fCanvas->invalidate();
  drawAll();
  fCanvas->focus();
  return true;
}

void PianoRoll::close() {
  for (PrCanvas* q : canvases()) q->endNudge();
  closeSing();  // a running take goes into the clip first
  if (fQWin && window()) { window()->closeLayer(fQWin); fQWin = nullptr; fQRefresh = nullptr; }
  for (int i = 0; i < kWins; ++i) if (fWin[i] && window()) { window()->closeLayer(fWin[i]); fWin[i] = nullptr; fWinRefresh[i] = nullptr; }
  for (auto& h : fHeld) for (int p : h.second) preview(p, 0, false);
  fHeld.clear();
  clipId.clear();
  parts.clear();
  into = 0;
  fStepIn = false;
  fStepDown.clear();
  useCanvases();
  behind.clear();
  slotClip = false;
  ghost.clear();
  setHidden(true);
  fTrackBoxes->setHidden(true);
  glassFor();
  if (fNumbers && window() && window()->hasLayer(fNumbers)) window()->closeLayer(fNumbers);
  fNumbers = nullptr;
  if (fInClipAfter) { fInClipAfter = false; setHost(true); }
  relayout();
  rowFollow();
  fS->focus();
}

void PianoRoll::loadNotes() {
  const std::vector<std::string> was = partIds();
  loadParts(was);
  if (isOpen() && partIds() != was) { useCanvases(); rowFollow(); place(); }  // one of several is gone
  else if (isOpen() && several()) rowFollow();  // their tracks may stand elsewhere now
}

void PianoRoll::loadParts(const std::vector<std::string>& want) {
  song::Song* S = fS->song();
  int ti = -1;
  std::vector<std::string> ids;
  for (const std::string& id : want) if (id != clipId && fits(id)) ids.push_back(id);
  if (S && !clipId.empty() && !ids.empty() && !S->anyClip(clipId)) {  // the first one is gone: the next takes its place
    clipId = ids.front();
    ids.erase(ids.begin());
  }
  const song::Clip* k = S && !clipId.empty() ? S->anyClip(clipId, &ti) : nullptr;
  if (!k || ti < 0) { if (!clipId.empty()) close(); return; }
  const song::Clip& c = *k;
  track = ti;
  trackId = S->tracks[ti].id;
  color = S->tracks[ti].color;
  const std::string cname = c.name.empty() ? S->tracks[ti].name : c.name;
  const size_t n0 = notes.size();
  if (!ids.empty() && S->clipValue(clipId).get("steps").isObj()) ids.clear();  // a step clip is edited on its own
  ids.insert(ids.begin(), clipId);
  parts.clear();
  for (const std::string& id : ids) {
    int t = -1;
    const song::Clip* q = S->anyClip(id, &t);
    if (!q || t < 0) continue;
    parts.push_back({id, S->tracks[t].id, q->name.empty() ? S->tracks[t].name : q->name, t, S->tracks[t].color, q->start, q->len, q->off, 0});
  }
  // the beats of the first clip; one that begins earlier in the song would have notes before 0, so all move on by whole bars
  const double lead = c.start - c.off, had = fFrame;
  fFrame = 0;
  for (const Part& p : parts) fFrame = std::max(fFrame, lead - (p.start - p.off));
  if (fFrame > 0) fFrame = std::ceil(fFrame / 1680 - 1e-9) * 1680;  // whole bars in every signature
  fCanvas->x0 += fFrame - had;
  clipStart = c.start; clipLen = c.len; clipOff = c.off + fFrame;
  notes.clear();
  for (size_t i = 0; i < parts.size(); ++i) {
    parts[i].shift = parts[i].start - parts[i].off - songOff();
    for (pr::Note& n : S->clipNotes(parts[i].clipId)) {
      n.s += parts[i].shift;
      n.part = (int)i;
      notes.push_back(std::move(n));
    }
  }
  loadPads();
  if (several()) std::stable_sort(notes.begin(), notes.end(), [](const pr::Note& a, const pr::Note& b) { return a.s < b.s || (a.s == b.s && (a.p < b.p || (a.p == b.p && a.part < b.part))); });
  if (into >= (int)parts.size()) into = 0;
  lane = S->chords();
  if (sel.size() != notes.size() || n0 != notes.size()) sel.assign(notes.size(), 0);
  fClipName = cname;
  nameWindow(S->tracks[ti].name);
  // stage 10b: a step sequencer clip shows its step grid instead of the notes
  fm::Value sv = S->clipValue(clipId).get("steps");
  stepClip = sv.isObj();
  if (stepClip) steps = pr::stepsFrom(sv);
  if (fSteps && fSteps->hidden() == stepClip) { fSteps->setHidden(!stepClip); fCanvas->setHidden(stepClip); relayout(); }
  if (fSteps && stepClip) fSteps->sync();
  ++stats.loads;
  for (PrCanvas* q : canvases()) q->dropNudge();
  loadLane();
  if (fCanvas) fCanvas->invalidate();
  drawAll();
  waveTouch();
  notesChanged();
}

void PianoRoll::songChanged() {
  if (fCommitting || clipId.empty() || hidden()) return;
  loadNotes();
  if (inClip && !clipId.empty()) fS->followClip(span().first + songOff(), span().second + songOff());  // undo of a clip's end too
}

std::vector<int> PianoRoll::selected() const {
  std::vector<int> r;
  for (size_t i = 0; i < sel.size(); ++i) if (sel[i]) r.push_back((int)i);
  return r;
}
int PianoRoll::selCount() const { return (int)std::count(sel.begin(), sel.end(), 1); }
void PianoRoll::selectAll(bool on) { for (PrCanvas* q : canvases()) q->oldSelection(); sel.assign(notes.size(), on ? 1 : 0); fCanvas->invalidate(); notesChanged(); }
void PianoRoll::selectIdx(const std::vector<int>& ix, bool add) {
  for (PrCanvas* q : canvases()) q->oldSelection();
  if (!add) sel.assign(notes.size(), 0);
  sel.resize(notes.size(), 0);
  for (int i : ix) if (i >= 0 && i < (int)sel.size()) sel[i] = 1;
  fCanvas->invalidate();
  notesChanged();
}

void PianoRoll::commit(const char* label) {
  if (!fLiveLabel.empty()) { if (song::Song* S = fS->song()) S->endGesture(); fLiveLabel.clear(); }
  write(label, false);
}

void PianoRoll::write(const char* label, bool live) {
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return;
  for (PrCanvas* q : canvases()) q->written(label);
  sel.resize(notes.size(), 0);
  if (!live) followGroove();
  // sort here the way the song does, carrying the selection
  std::vector<size_t> ord(notes.size());
  for (size_t i = 0; i < ord.size(); ++i) ord[i] = i;
  std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) { return notes[a].s < notes[b].s || (notes[a].s == notes[b].s && (notes[a].p < notes[b].p || (notes[a].p == notes[b].p && notes[a].part < notes[b].part))); });
  std::vector<pr::Note> ns;
  std::vector<char> ss;
  for (size_t i : ord) { ns.push_back(notes[i]); ss.push_back(sel[i]); }
  notes = ns;
  sel = ss;
  if (!fQuant.busy()) fQuant.stale();
  fCommitting = true;
  bool ok = several() ? writeParts(label, live) : S->setClipNotes(clipId, notes, live, label);
  if (ok) {
    ++stats.commits;
    fS->timeline()->dropPictures();
    fS->edited(!slotClip);  // a slot's notes go to the engine as the launcher's clips, without loading the song again
  }
  fCommitting = false;
  if (const song::Clip* k = S->anyClip(clipId)) clipLen = k->len;
  for (Part& p : parts) if (const song::Clip* k = S->anyClip(p.clipId)) p.len = k->len;
  waveTouch();
  fCanvas->invalidate();
  notesChanged();
}

void PianoRoll::playheadTo(double b) {
  if (!isOpen()) return;
  if (slotClip) {  // the place in the slot's own loop, while it plays
    const song::LaunchState* st = fS->launcher().state(slotTrack);
    b = st && st->playing == slotScene && clipLen > 0 ? std::fmod(std::max(0.0, b - st->since), clipLen) : -1;
  }
  if (stepClip && fSteps) {
    const double P = steps.n * steps.res, cb = b - clipStart + clipOff;
    int st = cb < 0 || b > clipStart + clipLen ? -1 : (int)std::floor(std::fmod(cb, P) / steps.res);
    if (st != fSteps->playStep) { fSteps->playStep = st; fSteps->invalidate(); }
    return;
  }
  fCanvas->playheadTo(b - clipStart + clipOff);
}

// ---- commands
void PianoRoll::quantize(bool previewOnly) {
  if (notes.empty()) { if (!previewOnly && window()) window()->notify("There are no notes to quantize.", 0); return; }
  std::vector<int> which = selected();
  prepareQuantize();
  settingsChanged();
  std::vector<pr::Note> r = notes;  // always from where they were played, so a second Q changes nothing
  auto back = [](pr::Note& n) { n.s = std::max(0.0, n.s + n.qo); n.qo = 0; };
  if (which.empty()) for (auto& n : r) back(n);
  else for (int i : which) back(r[i]);
  std::vector<char> on = sel;
  pr::eachPart(r, on, [&](std::vector<pr::Note>& ns, std::vector<char>& s) {
    std::vector<int> w;
    for (size_t i = 0; i < s.size(); ++i) if (s[i]) w.push_back((int)i);
    ns = pr::quantize(ns, w, q, snapStep(), &quantizeStrums);
  });
  if (previewOnly) { ghost = r; fCanvas->invalidate(); return; }
  ghost.clear();
  notes = r;
  commitQuant("Quantize", which.empty() ? q.str : -1, true);
  if (window()) {
    std::string what = which.empty() ? "all " + std::to_string(notes.size()) + " notes" : std::to_string(which.size()) + " selected note" + (which.size() == 1 ? "" : "s");
    window()->notify("Quantized " + what + " to " + (q.src == 1 ? std::string("the ") + pr::grooves()[q.gv].name + " groove" : q.src == 2 ? std::string("another track's hits") : pr::gridName(q, snapStep())) + (q.str < 100 ? " at " + std::to_string(q.str) + "%" : "") + ".", 1);
  }
}

void PianoRoll::backToPlayed() {
  std::vector<int> which = selected();
  int n = 0;
  for (int i : which.empty() ? std::vector<int>() : which) if (notes[i].qo != 0 || notes[i].ql != 0) ++n;
  if (which.empty()) for (auto& x : notes) if (x.qo != 0 || x.ql != 0) ++n;
  if (!n) { if (window()) window()->notify("These notes are where they were played.", 0); return; }
  notes = pr::played(notes, which);
  ghost.clear();
  commitQuant("Back to played timing", which.empty() ? 0 : -1, true);
  if (window()) window()->notify(std::to_string(n) + " note" + (n == 1 ? "" : "s") + " back to the played timing.", 1);
}

void PianoRoll::deleteSel() {
  std::vector<int> s = selected();
  if (s.empty()) return;
  pr::erase(notes, s);
  sel.assign(notes.size(), 0);
  commit("Delete notes");
}

void PianoRoll::duplicateSel() {
  std::vector<int> s = selected();
  if (s.empty()) return;
  double a = 1e9, b = -1e9;
  for (int i : s) { a = std::min(a, notes[i].s); b = std::max(b, notes[i].s + notes[i].l); }
  double d = std::max(snapStep(), std::ceil((b - a) / snapStep() - 1e-9) * snapStep());
  sel.assign(notes.size(), 0);
  for (int i : s) { pr::Note n = notes[i]; n.s += d; n.qo = n.ql = 0; notes.push_back(n); sel.push_back(1); }
  commit("Duplicate notes");
}

void PianoRoll::copySel(bool cut) {
  std::vector<int> s = selected();
  if (s.empty()) return;
  fClip.clear();
  double a = 1e9;
  for (int i : s) a = std::min(a, notes[i].s);
  for (int i : s) { pr::Note n = notes[i]; n.s -= a; fClip.push_back(n); }
  if (cut) deleteSel();
}

void PianoRoll::paste() {
  if (fClip.empty()) return;
  // into the clip that was clicked last; notes copied from several clips go back to their own
  const bool mixed = several() && std::any_of(fClip.begin(), fClip.end(), [&](const pr::Note& n) { return n.part != fClip[0].part; });
  const Part& to = partAt(into);
  double at = fS->beatNow() - songOff();
  if (at < to.from() || at > to.from() + to.len) {  // the playhead is not in the clip: after the selection, or at the start
    std::vector<int> s = selected();
    at = to.from();
    for (int i : s) at = std::max(at, notes[i].s + notes[i].l);
  }
  at = snapB(at, false);
  sel.assign(notes.size(), 0);
  for (pr::Note n : fClip) {
    n.s += at;
    n.raw = fm::Value();
    n.part = mixed ? std::clamp(n.part, 0, (int)parts.size() - 1) : into;
    notes.push_back(n);
    sel.push_back(1);
  }
  commit("Paste notes");
}

void PianoRoll::transposeSel(int d) {
  std::vector<int> s = selected();
  if (s.empty()) return;
  if (drums() && std::abs(d) == 1) { if (!fCanvas->stepSel(-d)) return; }  // on a kit: to the next pad's row
  else pr::transpose(notes, s, d);
  commit("Transpose notes");
  if (noteSound) { preview(notes[s[0]].p, (float)notes[s[0]].v, true); preview(notes[s[0]].p, 0, false); }
}

void PianoRoll::nudgeSel(double d) {
  std::vector<int> s = selected();
  if (s.empty()) return;
  pr::nudge(notes, s, d);
  commit("Move notes");
}

// left / right on the selected notes: a grid step (Alt: 1/64 note); Shift: their length; Cmd/Ctrl: to the next grid line
void PianoRoll::arrowSel(int dir, bool length, bool line, bool fine) {
  std::vector<int> s = selected();
  if (s.empty()) return;
  const double g = snapStep() > 0 ? snapStep() : 0.25, st = fine ? 1 / 64.0 : g;
  if (length) {
    for (int i : s) notes[i].l = std::max(1 / 64.0, notes[i].l + dir * st);
    commit("Note length");
    return;
  }
  double a = 1e9;
  for (int i : s) a = std::min(a, notes[i].s);
  if (const auto& h = snapHits(); !fine && !h.empty()) {  // to the next hit
    const auto up = std::upper_bound(h.begin(), h.end(), a + 1e-6), low = std::lower_bound(h.begin(), h.end(), a - 1e-6);
    if (dir > 0 ? up != h.end() : low != h.begin()) nudgeSel((dir > 0 ? *up : *(low - 1)) - a);
    return;
  }
  nudgeSel(!line ? dir * st : (dir > 0 ? std::floor(a / g + 1e-6) * g + g : std::ceil(a / g - 1e-6) * g - g) - a);
}

void PianoRoll::velocity(pr::Vel how, double v) {
  pr::velocity(notes, selected(), how, v);
  commit("Velocity");
}

void PianoRoll::length(pr::Len how) {
  pr::eachPart(notes, sel, [&](std::vector<pr::Note>& ns, std::vector<char>& s) {
    std::vector<int> w;
    for (size_t i = 0; i < s.size(); ++i) if (s[i]) w.push_back((int)i);
    pr::length(ns, w, how, snapStep());
  });
  commit("Note length");
}

void PianoRoll::muteSel() {
  std::vector<int> s = selected();
  if (s.empty()) return;
  bool any = false;
  for (int i : s) any |= !notes[i].m;
  for (int i : s) notes[i].m = any;
  commit(any ? "Mute notes" : "Unmute notes");
}

void PianoRoll::syncFromArrange() {
  if (inClip && isOpen()) { place(); return; }
  if (!link || !isOpen()) return;
  const ArrView& v = fS->view();
  const double songOff = clipStart - clipOff;
  float shift = fS->timeline()->winRect().left() - fCanvas->winRect().left() - fCanvas->KEYW;
  fCanvas->ppb = v.ppb;
  fCanvas->x0 = v.x0 - songOff - shift / v.ppb;
  fCanvas->invalidate();
}

void PianoRoll::pushToArrange(const PrCanvas* from) {
  if (!from) from = fCanvas;
  if ((!link && !inClip) || !isOpen()) return;
  ArrView& v = fS->view();
  const double songOff = clipStart - clipOff;
  float shift = fS->timeline()->winRect().left() - from->winRect().left() - from->KEYW;
  v.ppb = from->ppb;
  v.x0 = from->x0 + songOff + shift / v.ppb;
  fS->viewChanged();
}

void PianoRoll::keyPlayed(int p, bool on) {
  preview(p, on ? 0.8f : 0, on);
  if (!trackId.empty()) fS->played(trackId, p, on ? 0.8f : 0, on, 0);  // Capture, Record
}

void PianoRoll::notePlayed(int p, float v, bool on) {
  stepNote(p, v, on);
  const double t = now();
  if (on) {
    Played x;
    x.t = t; x.p = p; x.v = v;
    x.beat = fS->playing() ? fS->beatNow() : -1;
    played.push_back(x);
    if (played.size() > 4000) played.erase(played.begin(), played.begin() + 1000);
  } else {
    for (auto it = played.rbegin(); it != played.rend(); ++it)
      if (it->open && it->p == p) { it->open = false; it->len = std::max(0.01, t - it->t); break; }
  }
  refreshBar();
}

std::string PianoRoll::capture() {
  song::Song* S = fS->song();
  if (!S || played.empty() || track < 0) { if (window()) window()->notify("Nothing played yet: turn on Keys and play.", 0); return ""; }
  // the last phrase: back from the newest note until a silence longer than capGap
  size_t a = played.size() - 1;
  double phraseEnd = played[a].t + played[a].len;
  while (a > 0) {
    double prevEnd = played[a - 1].t + std::max(played[a - 1].len, 0.0);
    if (played[a].t - std::max(prevEnd, played[a - 1].t) > capGap) break;
    --a;
  }
  (void)phraseEnd;
  const bool where = capWherePlayed && played[a].beat >= 0;
  double startBeat = where ? played[a].beat : std::max(0.0, fS->cursor());
  std::vector<pr::Note> ns;
  for (size_t i = a; i < played.size(); ++i) {
    const Played& x = played[i];
    double b = where && x.beat >= 0 ? x.beat : startBeat + S->beatsFor(startBeat, x.t - played[a].t);
    double l = S->beatsFor(b, x.open ? std::max(0.1, now() - x.t) : x.len);
    pr::Note n;
    n.s = b; n.l = std::max(1 / 64.0, l); n.p = x.p; n.v = x.v;
    ns.push_back(n);
  }
  double lo = 1e9, hi = 0;
  for (auto& n : ns) { lo = std::min(lo, n.s); hi = std::max(hi, n.s + n.l); }
  const song::SigMap::Pos b0 = S->sigs.pos(std::max(0.0, lo));
  const double cs = b0.start, cl = std::max(cs + b0.len, S->sigs.barEnd(hi)) - cs;
  for (auto& n : ns) n.s -= cs;
  if (capQuant > 0) { pr::QOpts q; q.g = capQuant; ns = pr::quantize(ns, {}, q, 0.25); }
  std::string id = S->addMidiClip(track, cs, cl);
  if (id.empty()) return "";
  S->setClipNotes(id, ns, false, "Capture");
  played.clear();
  fS->timeline()->dropPictures();
  fS->edited(true);
  fS->openPianoRoll(id);
  if (window()) window()->notify("Captured " + std::to_string(ns.size()) + " note" + (ns.size() == 1 ? "" : "s") + " into a new clip.", 1);
  refreshBar();
  return id;
}

void PianoRoll::captureMenu(SkPoint at) {
  std::vector<MenuItem> items;
  items.push_back({"Capture MIDI now", [this] { capture(); }});
  items.push_back({"-"});
  MenuItem g; g.label = "A phrase ends after a silence of";
  for (double s : {4.0, 10.0, 30.0}) { MenuItem m; m.label = std::to_string((int)s) + " seconds"; m.check = true; m.checked = capGap == s; m.run = [this, s] { capGap = s; }; g.kids.push_back(m); }
  items.push_back(g);
  MenuItem q; q.label = "Quantize the capture";
  for (auto [l, v] : std::vector<std::pair<const char*, int>>{{"Off: keep my timing", 0}, {"1/16 notes", 16}, {"1/8 notes", 8}, {"1/4 notes", 4}}) {
    MenuItem m; m.label = l; m.check = true; m.checked = capQuant == v; m.run = [this, v = v] { capQuant = v; }; q.kids.push_back(m);
  }
  items.push_back(q);
  MenuItem pl; pl.label = "Place it";
  { MenuItem m; m.label = "Where I played it (when the song was running)"; m.check = true; m.checked = capWherePlayed; m.run = [this] { capWherePlayed = true; }; pl.kids.push_back(m); }
  { MenuItem m; m.label = "At the playhead"; m.check = true; m.checked = !capWherePlayed; m.run = [this] { capWherePlayed = false; }; pl.kids.push_back(m); }
  items.push_back(pl);
  items.push_back({"-"});
  items.push_back({"Forget the notes played so far", [this] { played.clear(); refreshBar(); }});
  openMenu(*window(), items, at);
}

void PianoRoll::ghostMenu(SkPoint at) {
  song::Song* S = fS->song();
  if (!S) return;
  std::vector<MenuItem> items;
  for (const song::Track& t : S->tracks) {
    if (t.id == trackId || t.group || t.bus) continue;
    bool midi = false;
    for (const song::Clip& c : t.clips) midi |= c.midi;
    if (!midi) continue;
    MenuItem m; m.label = t.name; m.check = true; m.checked = ghostTracks.count(t.id);
    std::string id = t.id;
    m.run = [this, id] { if (!ghostTracks.erase(id)) ghostTracks.insert(id); refreshBar(); fCanvas->invalidate(); };
    items.push_back(m);
  }
  if (items.empty()) { MenuItem m; m.label = "No other instrument tracks"; m.disabled = true; items.push_back(m); }
  else { items.push_back({"-"}); items.push_back({"None", [this] { ghostTracks.clear(); refreshBar(); fCanvas->invalidate(); }}); }
  openMenu(*window(), items, at);
}

void PianoRoll::setSlide(const std::vector<int>& which, double semis) {
  semis = std::round(semis * 4) / 4;
  for (int i : which) pr::setGlide(notes[(size_t)i], semis == 0 ? pr::Glide{} : pr::Glide{{0, 0}, {0.35, 0}, {1, semis}});
}

void PianoRoll::clearExpr(const std::vector<int>& which) {
  for (int i : which) if (notes[i].raw.isObj()) notes[i].raw = fm::objWithout(notes[i].raw, fm::key("nex"));
}

std::string PianoRoll::exportMidi(bool whole) {
  song::Song* S = fS->song();
  if (!S) return "";
  std::string bytes = pr::midiFile(*S, whole ? std::vector<std::string>{} : std::vector<std::string>{clipId});
  if (bytes.empty()) { if (window()) window()->notify("There are no notes to export.", 2); return ""; }
  namespace fs = std::filesystem;
  fs::path dir = S->path.empty() ? fs::temp_directory_path() : fs::path(S->path).parent_path();
  std::string base = (S->name.empty() ? "Song" : S->name) + (whole ? "" : " - " + fClipName);
  for (char& ch : base) if (ch == '/' || ch == '\\' || ch == ':') ch = '-';
  fs::path f = dir / (base + ".mid");
  std::ofstream o(f, std::ios::binary);
  o << bytes;
  bool ok = bool(o);
  if (window()) window()->notify(ok ? "Exported MIDI: " + f.string() : "Could not write " + f.string(), ok ? 1 : 3);
  return ok ? f.string() : "";
}

void PianoRoll::openQuantize() {
  if (!window()) return;
  if (fQWin && window()->hasLayer(fQWin)) {
    const bool brief = fQShort;
    window()->closeLayer(fQWin);
    quantizeWindowClosed();
    if (!brief) return;  // the short version grows into the window
  }
  const SkRect r = winRect();
  const View* b = fBar->adv;
  fQWin = openQuantizeWindow(this, b && !b->hidden() ? b->winRect() : r);
  fQShort = false;
  refreshBar();
}

void PianoRoll::openQuantSheet(const SkRect& by) {
  if (!window()) return;
  if (fQWin && window()->hasLayer(fQWin)) { window()->closeLayer(fQWin); quantizeWindowClosed(); return; }
  for (PrCanvas* q : canvases()) q->endNudge();
  fQWin = openQuantizeSheet(this, by);
  fQShort = true;
  refreshBar();
}

void PianoRoll::quantizeWindowClosed() {
  fQWin = nullptr;
  fQRefresh = nullptr;
  ghost.clear();
  refreshBar();
}

void PianoRoll::notesChanged() {
  drawAll();
  refreshBoxes(false);
  if (!inClip) invalidate(SkRect::MakeLTRB(0, bounds().height() - 24, bounds().width(), bounds().height()));  // the hint line counts them
  for (auto& f : fWinRefresh) if (f) f();
  if (fQuant.busy()) return;  // it tells them itself, once the notes are in
  const QuantEdit::Found f = fQuant.rebase();
  if (f == QuantEdit::Same) return;
  refreshQuant();
  if (fQWin && fQRefresh && window() && window()->hasLayer(fQWin)) fQRefresh(f);
}

void PianoRoll::quantShown() {
  refreshQuant();
  if (fQWin && fQRefresh && window() && window()->hasLayer(fQWin)) fQRefresh(QuantEdit::Same);
}

void PianoRoll::preview(int p, float v, bool on) {
  if (trackId.empty()) return;
  ++stats.previews;
  std::string& at = fSound[(size_t)std::clamp(p, 0, 127)];  // a key ends on the track it began on
  if (on || at.empty()) at = partAt(into).trackId;
  fS->engine().note(at, on, p, v);
  if (!on) at.clear();
}

std::vector<MenuItem> PianoRoll::keyItems() {
  std::vector<MenuItem> items;
  MenuItem rt, h; rt.label = "Root"; rt.chips = true;
  h.label = "Root"; h.head = true;
  items.push_back(h);
  static const char* NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  for (int i = 0; i < 12; ++i) {
    MenuItem m; m.label = NN[i]; m.check = true; m.checked = scale > 0 && root == i;
    m.run = [this, i] { root = i; if (scale == 0) scale = 1; refreshBar(); fCanvas->invalidate(); keyPicked(); };
    rt.kids.push_back(m);
  }
  items.push_back(rt);
  h.label = "Scale";
  items.push_back(h);
  const auto& S = pr::scales();
  for (size_t i = 0; i < S.size(); ++i) {
    MenuItem m; m.label = i == 0 ? "No key (chromatic)" : S[i].name; m.check = true; m.checked = scale == (int)i;
    m.run = [this, i] { scale = (int)i; refreshBar(); fCanvas->invalidate(); keyPicked(); };
    items.push_back(m);
  }
  items.push_back({"-"});
  items.push_back({"Fit the selected notes into the key", [this] {
    if (scale <= 0) return;
    std::vector<int> s = selected();
    if (s.empty()) for (size_t i = 0; i < notes.size(); ++i) s.push_back((int)i);
    for (int i : s) notes[i].p = pr::snapToScale(notes[i].p, root, pr::scales()[scale].mask);
    commit("Fit notes into the key");
  }});
  return items;
}

// the keyboard piano: one key plays a chord, scale lock, Chord Match
std::vector<MenuItem> PianoRoll::pianoItems() {
  std::vector<MenuItem> items;
  { MenuItem m; m.label = "Scale lock (keys play only notes of the key)"; m.check = true; m.checked = scaleLock; m.run = [this] { scaleLock = !scaleLock; refreshBar(); }; items.push_back(m); }
  { MenuItem m; m.label = "Chords (one key plays a chord of the key)"; m.check = true; m.checked = chords; m.run = [this] { chords = !chords; if (chords) chordMatch = false; refreshBar(); }; items.push_back(m); }
  MenuItem cm; cm.label = "Chord Match";
  { MenuItem m; m.label = "On (A S D F G H J K chords, W E T Y U O P notes that fit)"; m.check = true; m.checked = chordMatch;
    m.run = [this] { chordMatch = !chordMatch; keysOn = chordMatch; if (chordMatch) { chords = false; if (scale <= 0) scale = 1; } refreshBar(); fCanvas->invalidate(); }; cm.kids.push_back(m); }
  cm.kids.push_back({"-"});
  const auto& CS = pr::chordSets();
  for (size_t i = 0; i < CS.size(); ++i) {
    MenuItem m; m.label = CS[i].name; m.check = true; m.checked = chordSet == (int)i;
    m.run = [this, i] { chordSet = (int)i; cmLast = 0; chordMatch = true; chords = false; keysOn = true; if (scale <= 0) scale = 1; refreshBar(); };
    cm.kids.push_back(m);
  }
  items.push_back(cm);
  return items;
}

void PianoRoll::keyMenu(SkPoint at) {
  std::vector<MenuItem> items = keyItems();
  MenuItem kp; kp.label = "Keyboard piano";
  kp.kids = pianoItems();
  items.push_back(kp);
  openMenu(*window(), items, at);
}

int PianoRoll::chordsFromClip() {
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return 0;
  const double off = songOff(), a = clipOff + off, z = clipOff + clipLen + off;
  std::vector<pr::Note> ns;
  for (const auto& n : notes) if (n.s + n.l > clipOff && n.s < clipOff + clipLen) ns.push_back(n);
  auto found = pr::detectChords(ns, off, clipOff, clipOff + clipLen, 4);
  if (found.empty()) return 0;
  std::vector<song::Song::LaneChord> keep;
  for (const auto& k : lane) {  // chords outside this clip stay; the ones under it are replaced
    if (k.b + k.l <= a + 1e-9 || k.b >= z - 1e-9) { keep.push_back(k); continue; }
    if (k.b < a) { auto l = k; l.l = a - k.b; keep.push_back(l); }
    if (k.b + k.l > z) { auto r = k; r.l = k.b + k.l - z; r.b = z; keep.push_back(r); }
  }
  keep.insert(keep.end(), found.begin(), found.end());
  fCommitting = true;
  S->setChords(keep, "Chords from this clip");
  fCommitting = false;
  lane = S->chords();
  fS->edited(true);
  chordLaneChanged();
  return (int)found.size();
}

int PianoRoll::fitToLane() {
  if (lane.empty()) return 0;
  int n = pr::fitToChords(notes, selected(), lane, songOff());
  if (n) commit("Fit notes to the chord lane");
  return n;
}

std::vector<int> PianoRoll::heldPitches() const {
  std::vector<int> r;
  for (auto& h : fHeld) r.insert(r.end(), h.second.begin(), h.second.end());
  return r;
}

std::vector<int> PianoRoll::shaped(const std::vector<int>& played) const {
  if (played.size() != 1 || (!chords && !scaleLock)) return played;
  const unsigned mask = scale > 0 ? pr::scales()[scale].mask : 0xFFF;
  const int p = scaleLock && scale > 0 ? pr::snapToScale(played[0], root, mask) : played[0];
  return chords ? pr::chordOf(p, root, mask, 3) : std::vector<int>{p};
}

bool PianoRoll::key(const KeyEvent& e) {
  if (!e.down || clipId.empty()) return false;
  for (PrCanvas* q : canvases()) q->endNudge();
  const bool prim = e.mods & kPrimary, sh = e.mods & kShift, alt = e.mods & kAlt;
  if (stepKey(e)) return true;
  if ((keysOn || fStepIn) && !prim && !alt) {  // the keyboard piano first
    if (e.key == Key::Z || e.key == Key::X) { if (!e.repeat) { octave = std::clamp(octave + (e.key == Key::X ? 1 : -1), 0, 9); refreshBar(); } return true; }
    if (chordMatch) {
      static const Key CK[] = {Key::A, Key::S, Key::D, Key::F, Key::G, Key::H, Key::J, Key::K};
      static const Key MK[] = {Key::W, Key::E, Key::T, Key::Y, Key::U, Key::O, Key::P};
      const auto& set = pr::chordSets()[std::clamp(chordSet, 0, (int)pr::chordSets().size() - 1)].ch;
      std::vector<int> ps;
      bool hit = false;
      for (int i = 0; i < 8; ++i)
        if (e.key == CK[i]) {
          hit = true;
          if (i < (int)set.size()) { cmLast = i; ps = pr::chordPitches((root + set[i].first) % 12, set[i].second, (octave - 1) * 12); }
        }
      for (int i = 0; i < 7; ++i)
        if (e.key == MK[i]) {
          hit = true;
          const auto& c = set[std::clamp(cmLast, 0, (int)set.size() - 1)];
          unsigned mask = scale > 0 ? pr::scales()[scale].mask : 0xFFF;
          std::vector<int> pcs = pr::easyNotes((root + c.first) % 12, c.second, root, mask);
          if (!pcs.empty()) {
            int pc = pcs[i % pcs.size()], oct = i / (int)pcs.size();
            int base = octave * 12 + (root + c.first) % 12;  // from the chord's root up
            ps = {std::clamp(base + ((pc - base) % 12 + 12) % 12 + 12 * oct, 0, 127)};
          }
        }
      if (hit) {
        if (e.repeat) return true;
        for (auto& h : fHeld) if (h.first == e.key) return true;
        for (int x : ps) keyPlayed(x, true);
        fHeld.push_back({e.key, ps});
        fCanvas->invalidate();
        return true;
      }
    }
    int off = qwertyOffset(e.key);
    if (off >= 0) {
      if (e.repeat) return true;
      for (auto& h : fHeld) if (h.first == e.key) return true;
      int p = std::clamp(octave * 12 + off, 0, 127);
      unsigned mask = scale > 0 ? pr::scales()[scale].mask : 0xFFF;
      if (scaleLock && scale > 0) p = pr::snapToScale(p, root, mask);
      std::vector<int> ps = chords ? pr::chordOf(p, root, mask, 3) : std::vector<int>{p};
      for (int x : ps) keyPlayed(x, true);
      fHeld.push_back({e.key, ps});
      fCanvas->pressedKey = p;
      fCanvas->invalidate();
      return true;
    }
  }
  if (areaKey && areaKey(e)) return true;  // quantize, mute, the tools: the registry's keys
  if (prim) {
    switch (e.key) {
      case Key::A: selectAll(); return true;
      case Key::C: copySel(false); return true;
      case Key::X: copySel(true); return true;
      case Key::V: paste(); return true;
      case Key::D: duplicateSel(); return true;
      case Key::Left: if (!selCount()) return false; arrowSel(-1, sh, true, alt); return true;
      case Key::Right: if (!selCount()) return false; arrowSel(1, sh, true, alt); return true;
      case Key::E: if (sh) { exportMidi(true); return true; } return false;
      default: return false;  // undo / save go to the arrangement
    }
  }
  switch (e.key) {
    case Key::Delete:
    case Key::Backspace: deleteSel(); return true;
    case Key::Escape:
      if (selCount()) { selectAll(false); return true; }
      close();
      return true;
    case Key::Up: transposeSel(sh ? 12 : 1); return true;
    case Key::Down: transposeSel(sh ? -12 : -1); return true;
    case Key::Left: arrowSel(-1, sh, false, alt); return true;
    case Key::Right: arrowSel(1, sh, false, alt); return true;
    default: return false;
  }
}

bool PianoRoll::keyUp(const KeyEvent& e) {
  for (size_t i = 0; i < fHeld.size(); ++i)
    if (fHeld[i].first == e.key) {
      for (int p : fHeld[i].second) keyPlayed(p, false);
      fHeld.erase(fHeld.begin() + i);
      fCanvas->pressedKey = -1;
      fCanvas->invalidate();
      return true;
    }
  return false;
}

// =====================================================================================================================
// the canvas

SkRect PrCanvas::noteRect(const pr::Note& n) const {
  float x = xOf(n.s), w = std::max(3.f, float(n.l * ppb) - 1);
  const float h = (fR->inClip || fR->drums()) && !(folded() && fR->packed()) ? std::min(kNoteH, rowH - 2) : rowH - 2;
  return SkRect::MakeXYWH(x, yOf(n.p) + (rowH - h) / 2, w, h);
}

int PrCanvas::noteIn(const std::vector<pr::Note>& ns, SkPoint p) const {
  for (int i = (int)ns.size() - 1; i >= 0; --i)
    if (mine(ns[i]) && (bent(ns[i]) ? overNote(ns[i], p) : noteRect(ns[i]).makeOutset(0, 1).contains(p.x(), p.y()))) return i;
  return -1;
}

void PrCanvas::fit() {
  float w = std::max(100.f, bounds().width() - KEYW);
  const auto [a, z] = shown();
  double len = std::max(4.0, z - a);
  ppb = std::clamp(w / (len + 0.5), 4.0, 400.0);
  x0 = a - 0.25;
  fitRows();
}

void PrCanvas::fitRows() {
  int lo = 127, hi = 0;
  for (auto& n : fR->notes)
    if (const auto& p = fR->partAt(n.part); rowMine(n) && (!fR->inClip || (n.s >= p.from() - 1e-6 && n.s < p.from() + p.len))) pr::glideSpan(n, lo, hi);  // in the clip: those it shows
  if (song::Song* S = fR->screen()->song())  // the notes drawn behind count too
    for (const song::Track& t : S->tracks)
      for (const song::Clip& gc : t.clips)
        if (fR->ghosted(t.id, gc) && !gc.notes.empty()) { lo = std::min(lo, gc.lo); hi = std::max(hi, gc.hi); }
  if (lo > hi) { lo = 55; hi = 72; }
  float gh = std::max(60.f, gridBottom() - RUL);
  foldCalc();
  if (fR->drums()) {
    fPadFit = true;
    padStretch();
    if (fR->inClip) fR->place();
    return;
  }
  if (folded()) {
    if (fR->packed()) stretch();
    else {  // folded to the key: the notes in sight fill the height, with a row of air; the rest scrolls
      const int a = fFoldRow[std::clamp(hi, 0, 127)], z = fFoldRow[std::clamp(lo, 0, 127)];
      const int top = a >= 0 ? a : 0, low = z >= 0 ? z : rows() - 1;
      rowH = std::clamp(gh / float(std::max(8, low - top + 3)), fR->inClip ? 5.f : 9.f, kNoteH + 2);
      y0 = std::clamp((top + low + 1) / 2.f * rowH - gh / 2, 0.f, maxY());
    }
    if (fR->inClip && !fR->several()) fR->place();
    return;
  }
  if (fR->inClip) {  // every note at the height it has in the clip on its track (Ilja, 23 Dec 2026)
    if (hi == lo) rowH = std::clamp(gh / 16, 14.f, kNoteH + 2);
    else {
      const ArrTimeline::NoteRows r = ArrTimeline::noteRows(lo, hi, gh, kNoteH);
      rowH = std::clamp(r.step, 4.f, maxRow());
    }
    y0 = std::clamp((127.5f - (lo + hi) / 2.f) * rowH - gh / 2, 0.f, std::max(0.f, rows() * rowH - gh));
    if (!fR->several()) fR->place();  // the time stays locked to the arrangement
    return;
  }
  rowH = std::clamp(gh / float(hi - lo + 7), 7.f, 18.f);
  float mid = (127 - (lo + hi) / 2.f) * rowH;
  y0 = std::clamp(mid - gh / 2, 0.f, std::max(0.f, rows() * rowH - gh));
}

// Fold: the rows fill the space from top to bottom, also after the editor, the velocity lane or the notes changed (Ilja, 16 Dec)
void PrCanvas::stretch() {
  const float gh = gridBottom() - foot - RUL;
  if (!folded() || !fR->packed() || gh < 20) return;
  rowH = std::max(1.5f, gh / float(rows()));
  y0 = 0;
  if (rows() > 2 || rowH <= kFewRowMost) return;
  rowH = kFewRowMost;  // one or two pitches are a line of notes in the middle, not a wall
  y0 = -(gh - rowH * rows()) / 2;
}

void PrCanvas::playheadTo(double cb) {
  fPlayB = cb;
  fPlayOn = true;
  if (fPlay.moved(this, KEYW + (cb - x0) * ppb, KEYW, bounds().width())) {
    overlayMoved();
    if (fR->stepIn() && !fR->screen()->playing()) invalidate();  // the next step's place
  }
}

void PrCanvas::paintOverlay(SkCanvas* c, const Ctx& x) {
  loopOverlay(c, x);
  if (fR->inClip) return;  // the arrangement's own line runs through (PianoRoll::covers)
  const float px = xOf(fPlayB);
  if (fPlayOn && px >= KEYW && px <= bounds().width()) c->drawRect(LinePos::line(this, px, 1.5f, 0, bounds().height()), fillP(withAlpha(x.th.ink, 0.72f)));
}

void PrCanvas::paint(SkCanvas* c, const Ctx& x) {
  ++paints;
  if (needFit && bounds().width() > 100 && bounds().height() > 80) { needFit = false; fit(); }
  if (!fR->dragging()) foldCalc();
  if (fR->drums()) padStretch();
  else if (folded()) stretch();
  c->clipRect(bounds());
  const Theme& th = x.th;
  // the lit buttons at the left edge: Fold, the waveform's and the chosen lane's name
  Lit lit(this, c, x);
  if (fR->foldOn()) lit.lamp(foldCorner(), th.accentFill);
  if (fR->waveMode != 0) lit.lamp(waveBtn(), th.accentFill);
  if (fR->velLane) lit.lamp(laneNameRect(fR->laneKey.empty() ? "vel" : fR->laneKey), th.accentFill);
  lit.ready();
  const SkRect b = bounds();
  const float gb = gridBottom(), W = b.width();
  const bool pic = fR->inClip;  // in clip: the web app's PIC look (in_clip.cpp)
  bool bright = false;  // a clip body that reads as light: its lines are dark
  if (pic) bright = drawClipBack(c, x);
  else {
    fGround = calmGround(th.lk ? th.clipCol(fR->color) : fR->color, th.light);
    c->drawRect(SkRect::MakeLTRB(KEYW, RUL, W, gb), fillP(withAlpha(fGround, texturesOn && fullGlass("notes") ? 0.5f : 0.92f)));
  }
  const bool dark = pic ? !bright : !th.light;
  const SkColor line = dark ? SK_ColorWHITE : SK_ColorBLACK;
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, RUL, W, gb));
  if (fR->drums()) drawPadRows(c, gb, line);
  // outside the clip: dimmer
  const auto [from, till] = shown();
  float cx0 = xOf(from), cx1 = xOf(till);
  if (cx0 > KEYW) c->drawRect(SkRect::MakeLTRB(KEYW, RUL, cx0, gb), fillP(withAlpha(0xff000000, dark ? 0.25f : 0.1f)));
  if (cx1 < W) c->drawRect(SkRect::MakeLTRB(std::max(KEYW, cx1), RUL, W, gb), fillP(withAlpha(0xff000000, dark ? 0.25f : 0.1f)));
  drawGlideRows(c, x);
  drawGrid(c, RUL, gb, line, false);
  drawLoopEnds(c, RUL, gb);
  drawHits(c, RUL, gb);
  drawStep(c, RUL, gb);
  drawWaveBehind(c, gb);
  drawPickedWaves(c, x, gb);
  const auto& N = fR->notes;
  emptyHint.clear();
  if (std::none_of(N.begin(), N.end(), [&](const pr::Note& n) { return mine(n); }) && fG == G::None) {  // what to do first (task EASE)
    using T = PianoRoll::Tool;
    const std::string say = fR->tool == T::Draw ? "Click to make a note" : fR->tool == T::Paint ? "Drag to paint notes" : "Double-click to make a note";
    if (emptyLine(c, x, say, SkRect::MakeLTRB(std::max(KEYW, cx0), RUL, std::min(W, std::max(cx1, KEYW + 260)), gb), (RUL + gb) / 2)) emptyHint = say;
  }
  drawNotes(c, x, gb, bright);
  drawBox(c, x, bright);
  // the quantize preview: where each note lands (dashed; orange = moves earlier, blue = later)
  if (!fR->ghost.empty() && fR->ghost.size() == N.size()) {
    const float iv[] = {3, 2};
    for (size_t i = 0; i < N.size(); ++i) {
      const pr::Note& g = fR->ghost[i];
      if (!mine(g)) continue;
      if (std::fabs(g.s - N[i].s) < 1e-6 && std::fabs(g.l - N[i].l) < 1e-6) continue;
      SkPaint p = lineP(g.s < N[i].s ? pageC(0xffff9f43) : pageC(0xff4cc9f0), 1.2f);
      p.setPathEffect(SkDashPathEffect::Make(iv, 0));
      c->drawRect(noteRect(g).makeInset(0.5f, 0.5f), p);
    }
  }
  drawGlideDots(c, x);
  drawCurve(c, x, dark);
  drawVelocity(c, x);
  c->restore();
  if (pic) drawClipTop(c, x);
  else drawOverview(c, x);
  drawRuler(c, x);
  if (fR->velLane) drawVel(c, x, bright);
  drawKeys(c, x, gb, lit);
  drawLaneNames(c, x, lit);
}

// Every second bar a touch lighter, a hairline between all rows, then bars (counted in song beats), beats and snap steps, each
// fainter (Ilja's pick of 24 Dec 2026; no rows shaded by the black keys). It stays calm when zoomed out: a kind of line that
// would come closer than 9 points is left out, and bars thin out to every 2nd, 4th... (Ilja, 23 Dec 2026: no wall of lines).
// lane: the lane under the notes has only bars and beats, and quieter. All of it is one mesh
void PrCanvas::drawGrid(SkCanvas* c, float y0, float y1, SkColor ink, bool lane) {
  const bool pic = fR->inClip;
  const float W = bounds().width();
  const CalmGrid g = calmGrid(pic);
  const float k = lane ? 0.6f : 1;
  const SkColor fine = withAlpha(ink, g.fine), beatC = withAlpha(ink, g.beat * k), barC = withAlpha(ink, g.bar * k), band = withAlpha(ink, g.band), row = withAlpha(ink, g.row);
  const double b0 = beatAt(KEYW), b1 = beatAt(W), off = fR->songOff();
  double minor = step() > 0 ? step() : 1 / 16.0;
  while (minor * ppb < (pic ? 6 : 9)) minor *= 2;
  const song::SigMap flat, &sigs = fR->screen()->song() ? fR->screen()->song()->sigs : flat;
  const double barPx = sigs.at(b0 + off).barLen() * ppb;
  int barStep = 1, barStrong = 1;  // which bars get a line at all, and which of those the strong one
  if (!pic) while (barStep * barPx < 12) barStep *= 2;
  while (barStrong * barPx < 44) barStrong *= 2;  // the bars the ruler numbers
  NoteMesh m(c);
  if (!lane) {
    const int first = sigs.pos(std::max(0.0, own().start) + 1e-6).bar;  // the clip's second bar is the light one
    auto group = [&](int bar) { return (int)std::floor(double(bar - first) / barStrong); };
    for (int q = group(sigs.pos(b0 + off + 1e-6).bar);; ++q) {
      const float l = xOf(sigs.barStart(first + q * barStrong) - off);
      if (l >= W) break;
      if (q & 1) m.rect(std::max(KEYW, l), y0, std::min(W, xOf(sigs.barStart(first + (q + 1) * barStrong) - off)), y1, band, band);
    }
    if (rowH >= 5 && !fR->drums())  // a kit's rows: drawPadRows
      for (int p = pitchAt(y1 - 1), top = pitchAt(y0); p <= top; ++p) {
        if (folded() && fFoldRow[(size_t)p] < 0) continue;
        const float y = m.y(yOf(p) + rowH) - 1;
        if (y > y0 && y < y1) m.quad(KEYW, W, y, y + 1, row, row, row, row);
      }
  }
  const bool beats = pic || barPx / std::max(1, sigs.at(b0 + off).n) >= 9;
  for (double at0 = std::floor(b0 / minor) * minor; at0 <= b1; at0 += minor) {
    const song::SigMap::Pos at = sigs.pos(at0 + off + 1e-6);
    const double part = at.in * at.sig->d / 4.0;  // the signature's own beats: eighths in 7/8
    const bool bar = std::fabs(at.in) < 3e-6, beat = std::fabs(part - std::round(part)) < 6e-6;
    if (bar ? at.bar % barStep != 0 : !beats || (lane && !beat)) continue;
    const float gx = std::floor(xOf(at0));
    if (gx < KEYW - 1) continue;
    const SkColor q = bar ? (pic || at.bar % barStrong == 0 ? barC : barPx < 24 ? fine : beatC) : beat ? beatC : fine;
    m.quad(gx, gx + 1, y0, y1, q, q, q, q);
  }
  m.draw(c);
}

// pressure (n.nex) and ratchet cuts, in the note's ink; a slide is the note's own shape (canvas_glide.cpp)
void PrCanvas::drawMarks(SkCanvas* c, const pr::Note& n, const SkRect& r, SkColor ink) {
  if (!n.raw.isObj()) return;
  if (n.raw.get("nex").isObj()) {  // pressure: bars at the bottom
    fm::Value nx = n.raw.get("nex");
    auto at = [](const fm::Value& pts, double t, double def) {
      size_t k = pts.size();
      if (!k) return def;
      auto P = [&](size_t i, int j) { fm::Value q = pts.at(i).at(j); return q.isNum() ? q.num() : 0.0; };
      if (t <= P(0, 0)) return P(0, 1);
      for (size_t i = 1; i < k; ++i)
        if (t < P(i, 0)) return P(i - 1, 1) + (P(i, 1) - P(i - 1, 1)) * ((t - P(i - 1, 0)) / std::max(1e-6, P(i, 0) - P(i - 1, 0)));
      return P(k - 1, 1);
    };
    fm::Value pp = nx.get("pp");
    if (pp.size()) {
      const int bars = std::max(1, (int)(r.width() / 3));
      const pr::Glide g = pr::glideOf(n);
      for (int k = 0; k < bars; ++k) {
        const double t = (k + 0.5) / bars;
        const float hh = float(at(pp, t, 1)) * (r.height() - 1), foot = g.empty() ? r.bottom() : pitchY(n.p + pr::glideAt(g, t)) + r.height() / 2;
        c->drawRect(SkRect::MakeXYWH(r.left() + k * 3, foot - hh, 2, hh), fillP(withAlpha(ink, 0.22f)));
      }
    }
  }
  const int rt = pr::ratchetOf(n);
  if (rt > 1 && r.width() > rt * 3)
    for (int k = 1; k < rt; ++k) c->drawRect(SkRect::MakeXYWH(std::round(r.left() + r.width() * k / rt), r.top() + 1, 1, r.height() - 2), fillP(withAlpha(ink, 0.8f)));
}

void PrCanvas::paintOver(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());
  drawToolMarks(c, x);
  drawSnapGuide(c, x);
  if (chopN > 0) {
    SkRect r = SkRect::MakeEmpty();
    for (size_t i = 0; i < fR->notes.size() && i < fR->sel.size(); ++i) if (fR->sel[i] && mine(fR->notes[i])) r.join(noteRect(fR->notes[i]));
    const float lo = std::max(KEYW, r.left()), hi = std::min(bounds().width(), r.right());
    if (hi > lo) drawCount(c, x, chopN, (lo + hi) / 2, std::clamp(r.bottom() + 20, RUL + 13.f, gridBottom() - 13));
  }
  if ((fG == G::Box || fG == G::Zoom) && !fBox.isEmpty()) {
    c->drawRect(fBox, fillP(withAlpha(x.th.accent, 0.12f)));
    c->drawRect(fBox.makeInset(0.5f, 0.5f), lineP(withAlpha(x.th.accent, 0.85f)));
  }
}

bool PrCanvas::scroll(const ScrollEvent& e, SkPoint p) { return wheelNudge(e, p) || scrollView(e, p); }

bool PrCanvas::scrollView(const ScrollEvent& e, SkPoint p) {
  fScrolledAt = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  if (p.x() < KEYW && (e.pinch || (e.mods & (kPrimary | kCtrl)))) {  // over the keys only the rows zoom, also in a clip (Ilja, 23 Dec 2026)
    const float d = e.dy == 0 && (e.mods & kShift) ? e.dx : e.dy;
    zoomBy(e.pinch ? std::exp(-d * 0.01f) : (float)fR->screen()->wheelZoom(d), p, false, true);
    return true;
  }
  if (fR->inClip && (e.pinch || (e.mods & (kPrimary | kCtrl))) && !(e.mods & kAlt)) {  // in a clip the arrangement zooms, in its own style or (its key) the other
    ArrangeScreen* A = fR->screen();
    const SkRect a = winRect(), t = A->timeline()->winRect();
    const float d = e.dy == 0 && (e.mods & kShift) ? e.dx : e.dy;  // the Mac turns the wheel sideways with Shift
    A->timeline()->wheelZoomBy(e.pinch ? std::exp(-d * 0.01) : A->wheelZoom(d), A->zoomX(p.x() + a.left() - t.left()), p.y() + a.top() - t.top(), A->zoomTall(A->zoomBy(e)));
    return true;
  }
  if (e.pinch && (e.mods & kAlt)) {  // Alt: only the rows
    zoomBy(std::exp(-e.dy * 0.01f), p, false, true);
    return true;
  }
  if (e.pinch || (e.mods & (kPrimary | kCtrl))) {  // wheel up = closer, around the pointer, time and rows together (Shift = rows only)
    zoomBy(std::exp((e.pinch ? -e.dy : e.dy) * 0.01f), p, !(e.mods & kShift), true);
    return true;
  }
  if (e.mods & kAlt) {  // Alt: only the rows get taller or shorter
    zoomBy(std::exp(std::clamp(e.dy, -60.f, 60.f) * 0.005f), p, false, true);
    return true;
  }
  float dx = e.dx, dy = e.dy;
  if (e.mods & kShift && dx == 0) { dx = dy; dy = 0; }
  x0 -= dx / ppb;
  y0 = std::clamp(y0 - dy, 0.f, maxY());
  invalidate();
  fR->pushToArrange(this);
  fR->shareRows(this);
  return true;
}

bool PrCanvas::pressAll(const PointerEvent& e, SkPoint p) {
  if (!fR->several()) return press(e, p);
  if (e.kind == PointerEvent::Down) {
    if (e.button == 0 && (e.mods & kShift) && part >= 0 && p.y() < RUL0 && p.x() >= KEYW) { fR->joinClip(std::string(own().clipId)); return true; }  // its name: not this one any more
    if (part >= 0) fR->into = part;
    else if (const int h = p.x() >= KEYW && p.y() >= RUL ? noteAt(p) : -1; h >= 0) fR->into = fR->notes[(size_t)h].part;
  }
  const bool r = press(e, p);
  if (e.kind != PointerEvent::Move || busy()) fR->drawAll();  // the others show the same selection and the same gesture
  fR->shareRows(this);
  return r;
}

double PrCanvas::gridDrag(double from, double by) const {
  if (!fR->snapHits().empty()) return std::fabs(by) * ppb < 3 ? 0 : fR->nearestHit(from + by) - from;
  const double st = step();
  return st > 0 ? std::round(by / st) * st : by;
}

bool PrCanvas::press(const PointerEvent& e, SkPoint p) {
  PianoRoll* R = fR;
  auto& N = R->notes;
  auto& S = R->sel;
  S.resize(N.size(), 0);
  const bool free = e.mods & kShift && fG != G::Move;  // Shift while drawing = no snap
  if (e.kind == PointerEvent::Down) {
    focus();
    endNudge();
    S.resize(N.size(), 0);
    fFresh = false;
    fP0 = p;
    fMoved = false;
    fRight = e.button == 1;
    fB0 = beatAt(p.x());
    fPitch0 = pitchAt(p.y());
    fBase = N;
    fSel0 = S;
    fIdx = -1;
    fG = G::None;
    fLaneAt = -1;
    if (R->velLane && e.button == 0 && std::fabs(p.y() - gridBottom()) < 5 && !(R->inClip && p.x() < KEYW)) { fG = G::LaneH; fH0 = laneH(); return true; }
    if (laneNameDown(e, p)) { fRight = false; return true; }
    if (!(R->velLane && p.y() >= gridBottom())) dropLine();
    if (const SkRect b = waveBtn(); b.contains(p.x(), p.y())) { fRight = false; R->waveMenu({winRect().left() + b.left(), winRect().top() + b.bottom() + 2}); return true; }
    if (const SkRect f = foldCorner(); f.contains(p.x(), p.y())) {
      fRight = false;
      if (e.button == 0) R->setFold(!R->foldOn());
      else if (e.button == 1) openMenu(*window(), R->foldItems(), {winRect().left() + f.left(), winRect().top() + f.bottom() + 2});
      return true;
    }
    if (p.x() < KEYW && (p.y() < RUL || p.y() >= gridBottom())) { fRight = false; return true; }
    // keys: play the note (Shift = select every note of that pitch)
    if (p.x() < KEYW && p.y() > RUL && p.y() < gridBottom()) {
      if (R->drums() && fRight) { fRight = false; openMenu(*R->window(), R->kitItems(), {winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
      if (const int g = kitGroupAt(p); g >= 0 && !(e.mods & kShift)) { R->closeKitGroup(g, !R->kitClosed.count(g)); return true; }
      int k = pitchAt(p.y());
      if (e.mods & kShift) { std::vector<int> ix; for (size_t i = 0; i < N.size(); ++i) if (sameRow(N[i].p, k) && mine(N[i])) ix.push_back((int)i); R->selectIdx(ix, e.mods & kPrimary); return true; }
      pressedKey = k;
      fLastPitch = k;
      R->preview(k, 0.8f, true);
      fG = G::Key;
      invalidate();
      return true;
    }
    if (const char o = overAt(p)) {  // the overview: drag the frame or its ends; beside it: the view goes there
      if (e.button != 0) { fRight = false; return true; }
      if (e.clicks >= 2) { fit(); invalidate(); R->pushToArrange(this); return true; }
      if (o == 'o') { x0 = overBeat(p.x()) - (bounds().width() - KEYW) / ppb / 2; }
      fG = o == 'l' ? G::OverL : o == 'r' ? G::OverR : G::Over;
      fOverGrab = o == 'l' ? beatAt(bounds().width()) : overBeat(p.x()) - x0;
      if (o == 'o') overTo(p);
      return true;
    }
    if (const char k = braceAt(p); k && e.button == 0) { fG = k == 'l' ? G::BraceL : G::BraceR; braceDown(); return true; }
    const bool loopRow = p.x() >= KEYW && p.y() >= RUL0 && p.y() < LOOPB && !R->slotClip;
    if (fRight && loopRow && LoopHand::inBand(loopSpanHere(), p.x())) { fRight = false; LoopHand::off(R->screen()); return true; }
    if (p.y() >= RUL0 && p.y() < RUL) {  // a chord's name: hear it; right-click = the chord lane's menu
      if (fRight) { R->chordMenu({winRect().left() + p.x(), winRect().top() + p.y()}, fB0 + R->songOff()); fRight = false; fMoved = true; return true; }
      for (size_t i = 0; i < std::min(fPills.size(), R->lane.size()); ++i)
        if (fPills[i].contains(p.x(), p.y())) {
          fChordHeld = pr::chordPitches(R->lane[i].r, R->lane[i].q, 48);
          for (int q : fChordHeld) R->preview(q, 0.75f, true);
          return true;
        }
    }
    if (p.y() >= RUL0 && p.y() < RUL && !R->slotClip) {  // the loop, as on the arrangement's ruler; a click moves the play position there
      if (e.button != 0) return true;
      if (e.clicks >= 2) { R->screen()->play(std::max(0.0, R->snapB(fB0, e.mods & (kShift | kAlt)) + R->songOff())); return true; }
      fLoop.down(loopSpanHere(), p.x(), fB0 + R->songOff(), loopRow, loopRow);
      fG = G::Loop;
      return true;
    }
    if (p.y() < RUL) {  // move the play position there
      R->screen()->locate(std::max(0.0, fB0 + R->songOff()));
      return true;
    }
    if (R->velLane && p.y() >= gridBottom()) { laneDown(e, p); return true; }
    if (fBoxHand) {
      fG = G::Box;
      fBox = SkRect::MakeEmpty();
      fBoxSel = true;
      fWasPlaced = fPlaced = fToggled = fWasSel = fCopy = false;
      if (!(e.mods & (kShift | kPrimary | kCtrl))) R->selectIdx({}, false);  // with Shift the ones it finds come to the picked ones
      fSel0 = S;
      return true;
    }
    if (e.button == 0 && onCurveDot(p)) {
      if (e.clicks >= 2) R->moves().straight(); else fG = G::Speed;
      return true;
    }
    if (e.button == 0) if (const int h = handleAt(p)) { fG = G::Stretch; fHand = h; return true; }
    int hit = noteAt(p);
    using T = PianoRoll::Tool;
    const T tool = R->toolNow();
    const bool prim = e.mods & (kPrimary | kCtrl), shift = e.mods & kShift, alt = e.mods & kAlt;
    fWasPlaced = fPlaced;
    fToggled = fWasSel = fPlaced = fCopy = fBoxSel = false;
    fIdx = hit;
    fJoin = -1;
    if (e.button == 2) { fG = G::Pan; return true; }
    fOnNote = e.button == 0 && velocityAt(hit, e.mods);
    if (fOnNote) { fG = G::Vel; R->lastLen = N[(size_t)hit].l; return true; }  // the selection waits for what comes: a drag or a click
    if (glideDown(e, p, hit)) return true;
    if (fRight && tool != T::Erase) {  // a right-drag draws a box; a right-click (on release) deletes the note, or opens the menu
      fG = G::Box;
      fBox = SkRect::MakeEmpty();
      if (!shift && !prim) std::fill(fSel0.begin(), fSel0.end(), 0);
      return true;
    }
    if (tool == T::Erase) { fG = G::Erase; fRight = false; eraseAt(p); return true; }
    if (tool == T::Slice) { fG = G::Slice; fP1 = p; fFlip = alt; invalidate(); return true; }
    if (tool == T::Zoom) { fG = G::Zoom; fBox = SkRect::MakeEmpty(); fFlip = alt; return true; }
    if (tool == T::Listen) { fG = G::Listen; listenAt(p); return true; }
    if (tool == T::Mute) { fG = G::Mute; fMuteTo = -1; muteAt(p); return true; }
    if (tool == T::Velocity) {
      if (hit < 0) return true;
      if (!S[hit]) R->selectIdx({hit}, false);
      fBase = N;
      fG = alt ? G::Press : shift ? G::Slide : G::Vel;
      if (fG == G::Press) { fPress = R->pressureOf(hit); fPressT = -1; pointer({PointerEvent::Move, e.x, e.y, e.button, e.clicks, e.mods}, p); }
      return true;
    }
    if (hit >= 0) {
      const SkRect r = noteRect(N[hit]);
      fToggled = shift || prim;  // a modifier click adds the note to the selection or takes it out (on release)
      fWasSel = S[hit];
      if (!fWasSel) R->selectIdx({hit}, fToggled);
      fSel0 = S;
      R->lastLen = N[hit].l;
      R->lastVel = N[hit].v;
      fCopy = shift || alt;
      const bool big = r.width() > 14;
      fG = fToggled ? G::Move : big && p.x() > r.right() - 7 ? G::ResizeR : big && p.x() < r.left() + 6 ? G::ResizeL : G::Move;
      if (fG == G::Move) { R->hear({N[hit].p}, (float)N[hit].v); fLastPitch = N[hit].p; }
      return true;
    }
    // empty grid
    if (tool == T::Hand && !shift && !prim) { R->selectIdx({}, false); fG = G::Pan; return true; }
    const bool box = prim || tool == T::Hand || tool == T::Select;
    if (box && !(tool == T::Select && e.clicks >= 2)) {
      fG = G::Box;
      fBox = SkRect::MakeEmpty();
      fBoxSel = tool == T::Select;
      if (!shift && !(prim && (tool == T::Select || tool == T::Hand))) R->selectIdx({}, false);
      fSel0 = S;
      return true;
    }
    // Draw, Paint, or a double-click with Select: new notes
    const bool paint = tool == T::Paint;
    const double st = paint && R->opts.paintStep > 0 ? R->opts.paintStep : alt ? 0 : step();
    const double s0 = std::max(R->partAt(R->into).shift, st > 0 && !R->snapHits().empty() ? R->nearestHit(fB0) : st > 0 ? std::floor(fB0 / st + 1e-9) * st : fB0);
    std::fill(S.begin(), S.end(), 0);
    stampAt(s0, fPitch0, paint);
    if (paint) { fG = G::Paint; fPaintEnd = s0; fLastPitch = fPitch0; return true; }
    fBase = N;  // the new notes follow the pointer until it is released
    fSel0 = S;
    fIdx = (int)N.size() - 1;
    fPlaced = true;
    fG = G::Move;
    fLastPitch = fPitch0;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fG == G::None) {
      const int end = loopHotAt(p);
      glowAt(end ? end : !R->slotClip && p.x() >= KEYW && p.y() >= RUL0 && p.y() < LOOPB && LoopHand::inBand(loopSpanHere(), p.x()) ? 3 : 0);
      return false;
    }
    if (fG == G::Loop) { loopMove(p, e.mods); glowAt(fLoop.hot()); return true; }
    const float dxp = p.x() - fP0.x(), dyp = p.y() - fP0.y();
    if (!fMoved && std::fabs(dxp) < 3 && std::fabs(dyp) < 3 && fG != G::VelLane && fG != G::Cc && fG != G::Paint && fG != G::Erase && fG != G::Press && fG != G::Listen && fG != G::Mute) return true;
    fMoved = true;
    const double db = (p.x() - fP0.x()) / ppb;
    switch (fG) {
      case G::LaneH:
        velH = std::clamp(fH0 - (p.y() - fP0.y()), 32.f, std::max(32.f, bounds().height() - RUL - 60));
        invalidate();
        break;
      case G::Cc:
        fCcLast = pr::ccDraw(R->ccPts, std::max(R->clipOff, beatAt(p.x())), laneV(p.y()), fFlip, &fCcLast);
        invalidate();
        break;
      case G::Over: case G::OverL: case G::OverR: overTo(p); break;
      case G::Stretch: stretchTo(p, e.mods & kShift); break;
      case G::BraceL: case G::BraceR: braceTo(p, e.mods & (kAlt | kPrimary | kCtrl)); break;
      case G::Line: lineTo(p, e.mods & kAlt); break;
      case G::Ribbon: {
        N = fBase;
        const double dv = laneV(p.y()) - laneV(fP0.y());
        for (int i : fRibbon) R->setLaneVal(N[(size_t)i], R->laneVal(fBase[(size_t)i]) + dv, e.mods & kAlt);
        invalidate();
        break;
      }
      case G::Pan:
        if (R->opts.hand != 2) x0 -= (p.x() - fP0.x()) / ppb;
        if (R->opts.hand != 1) y0 = std::clamp(y0 - (p.y() - fP0.y()), 0.f, maxY());
        fP0 = p;
        invalidate();
        fR->pushToArrange(this);
        break;
      case G::Key:  // held and moved: the key goes silent and the rows follow the mouse, sideways = zoom, up and down = scroll
        if (std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 4) break;
        R->preview(fLastPitch, 0, false);
        pressedKey = -1;
        fP1 = p;
        fG = G::KeyZoom;
        invalidate();
        break;
      case G::KeyZoom:
        y0 = std::clamp(y0 - (p.y() - fP1.y()), 0.f, maxY());
        zoomBy(std::exp((p.x() - fP1.x()) * 0.01f), p, false, true);
        fP1 = p;
        break;
      case G::Move: {
        // steps of the grid from where the note was (a note off the grid keeps its offset); Alt (unless it copies), Cmd = free
        const bool offGrid = ((e.mods & kAlt) && !fCopy) || (e.mods & (kPrimary | kCtrl)) || (R->snap <= 0 && R->snapHits().empty());
        const pr::Note& held = fBase[(size_t)fIdx];
        guide = {};
        double d = offGrid ? db : R->smart && R->snapHits().empty() ? smartDrag(held.s, db, held.s + held.l) : gridDrag(held.s, db);
        int dp = pitchAt(p.y()) - fPitch0, down = 0;
        const bool kit = R->drums();
        if (kit) {  // rows, not semitones; the outermost note stops them all
          int hi = 1 << 20, lo2 = -1;
          for (size_t i = 0; i < fBase.size(); ++i) if (fSel0[i]) { const int r = fFoldRow[(size_t)std::clamp(fBase[i].p, 0, 127)]; hi = std::min(hi, r); lo2 = std::max(lo2, r); }
          down = std::clamp(rowOf(p.y()) - rowOf(fP0.y()), -std::max(0, hi), std::max(0, rows() - 1 - lo2));
          dp = 0;
        }
        double lo = 1e9;
        for (size_t i = 0; i < fBase.size(); ++i) if (fSel0[i]) lo = std::min(lo, fBase[i].s - R->partAt(fBase[i].part).shift);
        d = std::max(d, -lo);
        const unsigned mask = R->scaleLock && R->scale > 0 && !kit ? pr::scales()[R->scale].mask : 0;
        auto put = [&](pr::Note& n) { n.s += d; if (down) n.p = rowStep(n.p, down); if (dp) n.p = pr::lockPitch(std::clamp(n.p + dp, 0, 127), R->root, mask); };
        N = fBase;
        S = fSel0;
        if (fCopy) {  // Shift or Alt: the originals stay, copies move
          for (size_t i = 0; i < fBase.size(); ++i)
            if (fSel0[i]) { pr::Note c = fBase[i]; c.qo = c.ql = 0; put(c); N.push_back(c); S[i] = 0; S.push_back(1); }
        } else {
          for (size_t i = 0; i < N.size(); ++i) if (S[i]) put(N[i]);
        }
        const int np = kit ? rowStep(fBase[fIdx].p, down) : std::clamp(fBase[fIdx].p + dp, 0, 127);
        guide.b = np;
        if (pitchAt(p.y()) != fLastPitch) { fLastPitch = pitchAt(p.y()); R->hear({np}, (float)fBase[fIdx].v); }
        invalidate();
        break;
      }
      case G::ResizeR:
      case G::ResizeL: {
        const bool offGrid = (e.mods & (kAlt | kPrimary | kCtrl)) || R->snap <= 0;
        const bool hits = !(e.mods & (kAlt | kPrimary | kCtrl)) && !R->snapHits().empty();
        const pr::Note& held = fBase[(size_t)fIdx];
        const double sn = offGrid || hits ? 0 : step(), mn = sn > 0 && !R->smart ? sn : 1 / 32.0, edge = fG == G::ResizeR ? held.s + held.l : held.s;
        guide = {};
        const double d = hits ? gridDrag(edge, db) : sn <= 0 ? db : R->smart ? smartDrag(edge, db, edge) : std::round(db / sn) * sn;
        if (fG == G::ResizeR && joinAt(p, 0)) break;  // its end on the next note: one note that slides there
        N = fBase;
        S = fSel0;
        for (size_t i = 0; i < N.size(); ++i) {
          if (!fSel0[i]) continue;
          pr::Note& n = N[i];
          if (fG == G::ResizeR) pr::reframe(n, n.s, std::max(std::min(mn, n.l), n.l + d));
          else {
            const double room = R->partAt(n.part).shift - n.s, dd = std::clamp(d, room, std::max(room, n.l - std::min(mn, n.l)));
            pr::reframe(n, n.s + dd, n.l - dd);
          }
        }
        R->lastLen = N[fIdx].l;
        invalidate();
        break;
      }
      case G::Paint: {
        const double st = R->opts.paintStep > 0 ? R->opts.paintStep : (e.mods & kAlt) ? 0 : step();
        const bool hits = !R->snapHits().empty();
        const double b = beatAt(p.x()), s0 = st > 0 && hits ? R->nearestHit(b) : st > 0 ? std::floor(b / st + 1e-9) * st : b;
        const int pp = pitchAt(p.y());
        if (R->opts.paintFollow && pp != fLastPitch) { fLastPitch = pp; fPaintEnd = -1e9; }
        if (s0 < 0 || std::fabs(s0 - fPaintEnd) < (st > 0 && hits ? 2e-6 : st > 0 ? st : R->lastLen) - 1e-6) break;
        bool taken = false;
        for (auto& n : N) taken |= mine(n) && n.p == fLastPitch && std::fabs(n.s - s0) < 1e-6;
        if (taken) break;
        fPaintEnd = s0;
        stampAt(s0, fLastPitch, true);
        break;
      }
      case G::Erase: eraseAt(p); break;
      case G::Mute: muteAt(p); break;
      case G::Listen: listenAt(p); break;
      case G::Slice:
        fP1 = {R->opts.sliceUpright ? fP0.x() : p.x(), p.y()};
        fFlip = e.mods & kAlt;
        invalidate();
        break;
      case G::Zoom:
        fBox = SkRect::MakeLTRB(std::min(fP0.x(), p.x()), std::min(fP0.y(), p.y()), std::max(fP0.x(), p.x()), std::max(fP0.y(), p.y()));
        invalidate();
        break;
      case G::Press: {  // draw the note's pressure: left to right along the note, height = pressure
        if (fIdx < 0 || fIdx >= (int)N.size()) break;
        const pr::Note& n = N[fIdx];
        SkRect r = noteRect(n);
        float t = std::clamp(float((beatAt(p.x()) - n.s) / std::max(1e-6, n.l)), 0.f, 1.f);
        float v = std::clamp(0.5f - (p.y() - r.centerY()) / 60.f, 0.f, 1.f);
        if (fPressT < 0) { fPressT = t; fPressV = v; }
        int a = (int)std::round(std::min(fPressT, t) * 32), z = (int)std::round(std::max(fPressT, t) * 32);
        for (int i = a; i <= z; ++i) {
          float f = z == a ? 1.f : float(i - a) / float(z - a);
          fPress[i] = fPressT <= t ? fPressV + (v - fPressV) * f : v + (fPressV - v) * f;
        }
        fPressT = t; fPressV = v;
        R->setPressure(fIdx, fPress);
        fMoved = true;
        invalidate();
        break;
      }
      case G::Slide: {
        N = fBase;
        R->setSlide(R->selected(), -dyp / rowH);
        invalidate();
        break;
      }
      case G::Speed: curveTo(p, false); break;
      case G::Vel: {
        if (fOnNote) { velocityTo(dyp); break; }
        N = fBase;
        double dv = -dyp / 120.0;
        for (size_t i = 0; i < N.size(); ++i) if (S[i]) N[i].v = std::clamp(fBase[i].v + dv, 0.05, 1.0);
        invalidate();
        break;
      }
      case G::VelLane: laneTo(p, e.mods & kAlt); break;
      case G::Box: {
        fBox = SkRect::MakeLTRB(std::min(fP0.x(), p.x()), std::min(fP0.y(), p.y()), std::max(fP0.x(), p.x()), std::max(fP0.y(), p.y()));
        S = fSel0;
        const bool in = fBoxSel && R->opts.selectInside, tall = fBoxSel && R->opts.selectTall;  // the Select tool's options
        for (size_t i = 0; i < N.size(); ++i) {
          if (!mine(N[i])) continue;
          const SkRect r = noteBox(N[i]);
          const bool row = tall || (r.bottom() > fBox.top() && r.top() < fBox.bottom());
          if (row && (in ? r.left() >= fBox.left() - 1 && r.right() <= fBox.right() + 1 : r.right() > fBox.left() && r.left() < fBox.right())) S[i] = 1;
        }
        invalidate();
        break;
      }
      case G::Dot: dotTo(p, e.mods); break;
      case G::Bend: bendTo(p, e.mods); break;
      default: break;
    }
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    for (int q : fChordHeld) R->preview(q, 0, false);
    fChordHeld.clear();
    G g = fG;
    fG = G::None;
    if (guide.on) { guide = {}; invalidate(); }
    if (fLastPitch >= 0 && g == G::Key) R->preview(fLastPitch, 0, false);
    if (g != G::Key) R->hearOff();
    fLastPitch = -1;
    if (g == G::Key || g == G::KeyZoom) { pressedKey = -1; invalidate(); return true; }
    if (fRight && !fMoved && g == G::Box) {  // a right-click: the note goes; in a selection of several, or beside the notes: the menu
      if (fIdx >= 0 && fIdx < (int)N.size() && !(S[fIdx] && R->selCount() > 1)) {
        pr::erase(N, {fIdx});
        S.erase(S.begin() + fIdx);
        R->commit("Delete note");
        return true;
      }
      R->notesMenu({winRect().left() + p.x(), winRect().top() + p.y()});
      return true;
    }
    switch (g) {
      case G::LaneH: R->settingsChanged(); break;
      case G::Cc: R->commitLane(); break;
      case G::Stretch: if (fMoved) stretchUp(); break;
      case G::BraceL: case G::BraceR: if (fMoved) braceUp(); break;
      case G::Loop: loopUp(e.mods); break;
      case G::Line:
        if (fMoved) lineUp();
        else if (fRight) R->viewMenu({winRect().left() + p.x(), winRect().top() + p.y()});
        else if (R->noteLane() && fLineEnd < 0) R->selectIdx(velHits(p.x()), true);  // Shift-click: its note joins the selection
        break;
      case G::Ribbon: if (fMoved) R->commit(R->laneLabel()); break;
      case G::Move:
        if (fPlaced) R->commit("Draw note");
        else if (fMoved) R->commit(fCopy ? "Copy notes" : "Move notes");
        else if (fToggled) { if (fWasSel && fIdx < (int)S.size()) { S[fIdx] = 0; invalidate(); } }
        else if (fIdx >= 0) R->selectIdx({fIdx}, false);
        break;
      case G::ResizeR:
      case G::ResizeL:
        if (fMoved) R->commit(fJoin >= 0 ? "Join notes" : "Note length");
        if (fJoin >= 0) { R->glideSay(); glideUp(); }
        break;
      case G::Paint: R->commit("Paint notes"); break;
      case G::Erase:
        if (N.size() != fBase.size()) R->commit("Erase notes");
        break;
      case G::Mute:
        if (fMuteTo >= 0) R->commit(fMuteTo ? "Mute notes" : "Unmute notes");
        break;
      case G::Listen: fListenX = -1; invalidate(); break;
      case G::Slice: {
        const auto cuts = cutsOf(fP0, fP1, fFlip);
        if (pr::cutNotes(N, S, cuts, (pr::CutSel)std::clamp(R->opts.sliceSel, 0, 2))) R->commit("Slice notes");
        invalidate();
        break;
      }
      case G::Zoom: {
        const SkRect z = fBox;
        fBox = SkRect::MakeEmpty();
        if (z.width() < 6) { zoomBy(float(fFlip ? 1 / R->opts.zoom : R->opts.zoom), fP0); break; }
        const double a = beatAt(std::max(KEYW, z.left())), w = beatAt(z.right()) - a;
        const int hi = pitchAt(z.top()), lo = pitchAt(z.bottom());
        ppb = std::clamp((bounds().width() - KEYW) / std::max(0.25, w), 8.0, 1200.0);
        x0 = a;
        if (!R->opts.zoomTimeOnly && !R->drums()) {
          rowH = std::clamp((gridBottom() - RUL) / float(std::max(3, hi - lo + 1)), 5.f, 40.f);
          y0 = 0;
          y0 = std::clamp(yOf(hi) - RUL, 0.f, maxY());
        }
        invalidate();
        R->pushToArrange(this);
        break;
      }
      case G::Slide:
        if (fMoved) R->commit("Note slide");
        break;
      case G::Press:
        R->commit("Note pressure");
        break;
      case G::Dot: case G::Bend: fG = g; glideUp(); break;
      case G::Vel: if (fOnNote) velocityUp(); else R->commit("Velocity"); break;
      case G::Speed: if (fMoved) curveTo(p, true); break;
      case G::VelLane: if (fLaneAt >= 0) R->commit(R->laneLabel()); break;
      case G::Box:
        fBox = SkRect::MakeEmpty();
        invalidate();
        break;
      default: break;
    }
    R->notesChanged();  // another selection: the open windows work on it
    return true;
  }
  return false;
}

}  // namespace fn::ui
