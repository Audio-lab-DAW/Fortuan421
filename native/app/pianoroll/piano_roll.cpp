// Fortuan Native (task NUI stage 10): the piano roll (see piano_roll.h).
#include "pianoroll/piano_roll.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "pianoroll/midi_file.h"
#include <filesystem>
#include <fstream>
#include "include/core/SkPath.h"
#include "include/core/SkPathEffect.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::ui {

namespace {
const char* kToolTip[] = {
    "Select: click, drag to move, edges resize, drag empty space for a box",
    "Draw: click to add a note, keep dragging to place it; drag its edge for the length",
    "Paint: drag to paint notes one step each",
    "Velocity: drag a note up or down to change how hard it plays",
    "Erase: click or drag over notes to remove them",
    "Slice: drag a line across notes to cut them where it crosses (Alt = to the grid)",
    "Mute: click or drag over notes to mute or unmute them",
    "Hand: drag to move the view",
    "Zoom: click to zoom in (Alt = out), drag a box to zoom to it",
    "Listen: drag over the notes to hear them"};
bool isBlack(int p) { int k = ((p % 12) + 12) % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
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
  static const char* n[] = {"Select", "Draw", "Paint", "Velocity", "Erase", "Slice", "Mute", "Hand", "Zoom", "Listen"};
  return n[(int)t];
}

PianoRoll::PianoRoll(ArrangeScreen* s) : fS(s) {
  height(dockH);
  setHidden(true);
  View* bar = add<Box>(Box::Chrome);
  fBar = bar;
  bar->row().alignItems(1).padding(4, 8).gap(4);
  bar->height(36);
  fName = bar->add<Label>("Piano roll", 2, Label::Ink, 600);
  fName->width(150);
  fName->lines(1);
  for (int i = 0; i < kTools; ++i) {
    Tool t = (Tool)i;
    Button* b = bar->add<Button>(toolName(t), [this, t] { setTool(t); });
    b->tip = std::string(kToolTip[i]) + ". Right-click: its settings";
    b->cmd = "note.tool" + std::to_string(i + 1);
    b->onRightClick = [this, t, b] { SkRect r = b->winRect(); toolMenu(t, {r.left(), r.bottom() + 2}); };
    fToolBtn[i] = b;
  }
  bar->add<View>()->width(8);
  fSnapBtn = bar->add<Button>("Snap 1/16");
  fSnapBtn->tip = "Grid for drawing, moving and quantizing";
  fSnapBtn->onClick = [this] { SkRect r = fSnapBtn->winRect(); openMenu(*window(), snapItems(), {r.left(), r.bottom() + 2}); };
  bar->add<View>()->width(8);
  fKeyBtn = bar->add<Button>("Key: none", [this] { SkRect r = fKeyBtn->winRect(); keyMenu({r.left(), r.bottom() + 2}); });
  fKeyBtn->tip = "The song's key and scale: rows outside it are darker, notes outside it get a mark";
  fVelBtn = bar->add<Button>("Velocity", [this] { velLane = !velLane; refreshBar(); fCanvas->invalidate(); });
  fVelBtn->tip = "Show the velocity lane under the notes. Right-click: how velocity is shown";
  fVelBtn->onRightClick = [this] { SkRect r = fVelBtn->winRect(); viewMenu({r.left(), r.bottom() + 2}); };
  fSndBtn = bar->add<Button>("Sound", [this] { noteSound = !noteSound; refreshBar(); });
  fSndBtn->tip = "Hear notes while you draw and move them (the keys at the left always sound)";
  fLinkBtn = bar->add<Button>("Link", [this] { link = !link; refreshBar(); if (link) syncFromArrange(); });
  fLinkBtn->tip = "Line the notes up with the arrangement above: zoom and scroll move both";
  fCapBtn = bar->add<Button>("Capture", [this] { capture(); });
  fCapBtn->onRightClick = [this] { SkRect r = fCapBtn->winRect(); captureMenu({r.left(), r.bottom() + 2}); };
  fCapBtn->tip = "Capture what you just played (keyboard piano) as a new clip. Right-click: settings";
  fGhostBtn = bar->add<Button>("Ghosts", [this] { SkRect r = fGhostBtn->winRect(); ghostMenu({r.left(), r.bottom() + 2}); });
  fGhostBtn->tip = "Show other tracks' notes faintly behind these (to compare)";
  fKeysBtn = bar->add<Button>("Keys", [this] { keysOn = !keysOn; refreshBar(); if (keysOn) focus(); });
  fKeysBtn->onRightClick = [this] { SkRect r = fKeysBtn->winRect(); keyMenu({r.left(), r.bottom() + 2}); };
  fKeysBtn->tip = "Keyboard piano: A W S E D F T G Y H U J K play notes, Z / X change the octave. Right-click: scale lock and chords";
  bar->add<View>()->grow();
  fHostBtn = bar->add<Button>("In clip", [this] { setHost(!inClip); });
  fHostBtn->tip = "Edit the notes inside the clip in the arrangement (lined up with the other clips), or in the window under the tracks";
  bar->add<Button>("×", [this] { close(); })->tip = "Close the piano roll (Esc)";
  buildFxBar();
  fCanvas = add<PrCanvas>(this);
  fSteps = add<StepGrid>(this);
  fSteps->setHidden(true);
  buildPicBar();
  addChild(takeChild(fFx[1].bar));  // both round bars float over the notes
  fDockEdge = addDockEdge(this);  // last child: over the bar's top edge
  setHost(true);  // task WLP5b: the note editor opens inside the clip (the web app's default); Window docks it under the tracks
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
  for (int i = 0; i < kTools; ++i) fToolBtn[i]->setOn((int)tool == i);
  std::string sn = "Off";
  for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"1 bar", 4}, {"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}, {"1/64", 1 / 16.0}, {"1/8 T", 1 / 3.0}, {"1/16 T", 1 / 6.0}})
    if (std::fabs(snap - v) < 1e-9) sn = l;
  fSnapBtn->setText("Snap " + sn);
  const auto& S = pr::scales();
  fKeyBtn->setText(scale <= 0 ? "Key: none" : "Key: " + pr::noteName(root).substr(0, pr::noteName(root).size() - 1) + " " + S[scale].name);
  fVelBtn->setOn(velLane);
  fSndBtn->setOn(noteSound);
  fKeysBtn->setOn(keysOn);
  fGhostBtn->setOn(!ghostTracks.empty());
  fLinkBtn->setOn(link);
  fCapBtn->setText(played.empty() ? "Capture" : "Capture (" + std::to_string(played.size()) + ")");
  fKeysBtn->setText(keysOn ? "Keys C" + std::to_string(octave) + (chordMatch ? " Chord Match" : chords ? " chords" : "") : "Keys");
  if (fHostBtn) fHostBtn->setText(inClip ? "Window" : "In clip");
  refreshPicBar();
  refreshFxBar();
  settingsChanged();
}

void PianoRoll::setTool(Tool t) {
  tool = t;
  refreshBar();
}

double PianoRoll::snapB(double b, bool free) const {
  if (free || snap <= 0) return b;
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

bool PianoRoll::openClip(const std::string& id) {
  song::Song* S = fS->song();
  int ti;
  const song::Clip* k = S ? S->anyClip(id, &ti) : nullptr;
  if (!k || !k->midi || ti < 0) return false;
  slotClip = S->findSlot(id, slotTrack, slotScene);
  if (slotClip && inClip) { setHost(false); fInClipAfter = true; }  // a slot has no clip in the timeline to sit in: the panel below
  else if (!slotClip && fInClipAfter) { fInClipAfter = false; setHost(true); }
  if (fHostBtn) fHostBtn->setHidden(slotClip);
  const bool same = id == clipId;
  clipId = id;
  if (!same) { sel.clear(); ghost.clear(); }
  loadNotes();
  setHidden(false);
  relayout();
  rowFollow();  // task WLP5c: in the clip, zoom to the clip and grow its track first, so the notes are fitted into that box
  if (inClip) place();
  if (!same) { fCanvas->fit(); fCanvas->needFit = true; }
  fCanvas->invalidate();
  fCanvas->focus();
  return true;
}

void PianoRoll::close() {
  closeSing();  // a running take goes into the clip first
  if (fQWin && window()) { window()->closeLayer(fQWin); fQWin = nullptr; fQRefresh = nullptr; }
  for (int i = 0; i < kWins; ++i) if (fWin[i] && window()) { window()->closeLayer(fWin[i]); fWin[i] = nullptr; fWinRefresh[i] = nullptr; }
  for (auto& h : fHeld) for (int p : h.second) preview(p, 0, false);
  fHeld.clear();
  clipId.clear();
  behind.clear();
  slotClip = false;
  ghost.clear();
  setHidden(true);
  if (fInClipAfter) { fInClipAfter = false; setHost(true); }
  relayout();
  rowFollow();
  fS->focus();
}

void PianoRoll::loadNotes() {
  song::Song* S = fS->song();
  int ti = -1;
  const song::Clip* k = S && !clipId.empty() ? S->anyClip(clipId, &ti) : nullptr;
  if (!k || ti < 0) { if (!clipId.empty()) close(); return; }
  const song::Clip& c = *k;
  track = ti;
  trackId = S->tracks[ti].id;
  color = S->tracks[ti].color;
  clipStart = c.start; clipLen = c.len; clipOff = c.off;
  const size_t n0 = notes.size();
  notes = S->clipNotes(clipId);
  lane = S->chords();
  if (sel.size() != notes.size() || n0 != notes.size()) sel.assign(notes.size(), 0);
  fName->setText(c.name.empty() ? S->tracks[ti].name : c.name);
  // stage 10b: a step sequencer clip shows its step grid instead of the notes
  fm::Value sv = S->clipValue(clipId).get("steps");
  stepClip = sv.isObj();
  if (stepClip) steps = pr::stepsFrom(sv);
  if (fSteps && fSteps->hidden() == stepClip) { fSteps->setHidden(!stepClip); fCanvas->setHidden(stepClip); relayout(); }
  if (fSteps && stepClip) fSteps->sync();
  ++stats.loads;
  loadLane();
  if (fCanvas) fCanvas->invalidate();
  waveTouch();
  notesChanged();
}

void PianoRoll::songChanged() {
  if (fCommitting || clipId.empty() || hidden()) return;
  loadNotes();
}

std::vector<int> PianoRoll::selected() const {
  std::vector<int> r;
  for (size_t i = 0; i < sel.size(); ++i) if (sel[i]) r.push_back((int)i);
  return r;
}
int PianoRoll::selCount() const { return (int)std::count(sel.begin(), sel.end(), 1); }
void PianoRoll::selectAll(bool on) { sel.assign(notes.size(), on ? 1 : 0); fCanvas->invalidate(); notesChanged(); }
void PianoRoll::selectIdx(const std::vector<int>& ix, bool add) {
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
  sel.resize(notes.size(), 0);
  // sort here the way the song does, carrying the selection
  std::vector<size_t> ord(notes.size());
  for (size_t i = 0; i < ord.size(); ++i) ord[i] = i;
  std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) { return notes[a].s < notes[b].s || (notes[a].s == notes[b].s && notes[a].p < notes[b].p); });
  std::vector<pr::Note> ns;
  std::vector<char> ss;
  for (size_t i : ord) { ns.push_back(notes[i]); ss.push_back(sel[i]); }
  notes = ns;
  sel = ss;
  if (!fQuant.busy()) fQuant.stale();
  fCommitting = true;
  bool ok = S->setClipNotes(clipId, notes, live, label);
  if (ok) {
    ++stats.commits;
    fS->timeline()->dropPictures();
    fS->edited(!slotClip);  // a slot's notes go to the engine as the launcher's clips, without loading the song again
  }
  fCommitting = false;
  if (const song::Clip* k = S->anyClip(clipId)) clipLen = k->len;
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
  r = pr::quantize(r, which, q, snapStep(), &quantizeStrums);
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
  double at = fS->beatNow() - clipStart + clipOff;
  if (at < clipOff || at > clipOff + clipLen) {  // the playhead is not in the clip: after the selection, or at the start
    std::vector<int> s = selected();
    at = clipOff;
    for (int i : s) at = std::max(at, notes[i].s + notes[i].l);
  }
  at = snapB(at, false);
  sel.assign(notes.size(), 0);
  for (pr::Note n : fClip) { n.s += at; n.raw = fm::Value(); notes.push_back(n); sel.push_back(1); }
  commit("Paste notes");
}

void PianoRoll::transposeSel(int d) {
  std::vector<int> s = selected();
  if (s.empty()) return;
  pr::transpose(notes, s, d);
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
  nudgeSel(!line ? dir * st : (dir > 0 ? std::floor(a / g + 1e-6) * g + g : std::ceil(a / g - 1e-6) * g - g) - a);
}

void PianoRoll::velocity(pr::Vel how, double v) {
  pr::velocity(notes, selected(), how, v);
  commit("Velocity");
}

void PianoRoll::length(pr::Len how) {
  pr::length(notes, selected(), how, snapStep());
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
  float shift = fS->timeline()->winRect().left() - fCanvas->winRect().left() - PrCanvas::KEYW;
  fCanvas->ppb = v.ppb;
  fCanvas->x0 = v.x0 - songOff - shift / v.ppb;
  fCanvas->invalidate();
}

void PianoRoll::pushToArrange() {
  if ((!link && !inClip) || !isOpen()) return;
  ArrView& v = fS->view();
  const double songOff = clipStart - clipOff;
  float shift = fS->timeline()->winRect().left() - fCanvas->winRect().left() - PrCanvas::KEYW;
  v.ppb = fCanvas->ppb;
  v.x0 = fCanvas->x0 + songOff + shift / v.ppb;
  fS->viewChanged();
}

void PianoRoll::keyPlayed(int p, bool on) {
  preview(p, on ? 0.8f : 0, on);
  if (!trackId.empty()) fS->played(trackId, p, on ? 0.8f : 0, on, 0);  // Capture, Record
}

void PianoRoll::notePlayed(int p, float v, bool on) {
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
  for (int i : which) {
    pr::Note& n = notes[i];
    fm::Value raw = n.raw.isObj() ? n.raw : fm::emptyObj();
    fm::Value nex = raw.get("nex").isObj() ? raw.get("nex") : fm::emptyObj();
    semis = std::round(semis * 4) / 4;
    if (std::fabs(semis) < 0.01) nex = fm::objWithout(nex, fm::key("ps"));
    else nex = fm::objWith(nex, fm::key("ps"), fm::makeArr({fm::makeArr({fm::Value::num(0), fm::Value::num(0)}), fm::makeArr({fm::Value::num(0.35), fm::Value::num(0)}),
                                                             fm::makeArr({fm::Value::num(1), fm::Value::num(semis)})}));
    n.raw = nex.obj() && nex.size() ? fm::objWith(raw, fm::key("nex"), nex) : fm::objWithout(raw, fm::key("nex"));
  }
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
  std::string base = (S->name.empty() ? "Song" : S->name) + (whole ? "" : " - " + fName->text());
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
  if (fQWin && window()->hasLayer(fQWin)) { window()->closeLayer(fQWin); quantizeWindowClosed(); return; }
  const SkRect r = winRect();
  const View* b = fFx[inClip].adv;
  fQWin = openQuantizeWindow(this, b && !b->hidden() ? b->winRect() : r);
  refreshBar();
}

void PianoRoll::quantizeWindowClosed() {
  fQWin = nullptr;
  fQRefresh = nullptr;
  ghost.clear();
  refreshBar();
}

void PianoRoll::notesChanged() {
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
  fS->engine().note(trackId, on, p, v);
}

void PianoRoll::keyMenu(SkPoint at) {
  std::vector<MenuItem> items;
  MenuItem rt; rt.label = "Root";
  static const char* NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  for (int i = 0; i < 12; ++i) {
    MenuItem m; m.label = NN[i]; m.check = true; m.checked = root == i;
    m.run = [this, i] { root = i; if (scale == 0) scale = 1; refreshBar(); fCanvas->invalidate(); keyPicked(); };
    rt.kids.push_back(m);
  }
  items.push_back(rt);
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
  MenuItem kp; kp.label = "Keyboard piano";
  { MenuItem m; m.label = "Scale lock (keys play only notes of the key)"; m.check = true; m.checked = scaleLock; m.run = [this] { scaleLock = !scaleLock; refreshBar(); }; kp.kids.push_back(m); }
  { MenuItem m; m.label = "Chords (one key plays a chord of the key)"; m.check = true; m.checked = chords; m.run = [this] { chords = !chords; if (chords) chordMatch = false; refreshBar(); }; kp.kids.push_back(m); }
  items.push_back(kp);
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
  const bool prim = e.mods & kPrimary, sh = e.mods & kShift, alt = e.mods & kAlt;
  if (keysOn && !prim && !alt) {  // the keyboard piano first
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
  const float h = fR->inClip && !folded() ? std::min(kNoteH, rowH - 2) : rowH - 2;
  return SkRect::MakeXYWH(x, yOf(n.p) + (rowH - h) / 2, w, h);
}

int PrCanvas::noteAt(SkPoint p) const {
  for (int i = (int)fR->notes.size() - 1; i >= 0; --i)
    if (noteRect(fR->notes[i]).makeOutset(0, 1).contains(p.x(), p.y())) return i;
  return -1;
}

void PrCanvas::fit() {
  float w = std::max(100.f, bounds().width() - KEYW);
  double len = std::max(4.0, fR->clipLen);
  ppb = std::clamp(w / (len + 0.5), 4.0, 400.0);
  x0 = fR->clipOff - 0.25;
  fitRows();
}

void PrCanvas::fitRows() {
  int lo = 127, hi = 0;
  for (auto& n : fR->notes)
    if (!fR->inClip || (n.s >= fR->clipOff - 1e-6 && n.s < fR->clipOff + fR->clipLen)) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }  // in the clip: those it shows
  if (song::Song* S = fR->screen()->song())  // the notes drawn behind count too
    for (const song::Track& t : S->tracks)
      for (const song::Clip& gc : t.clips)
        if (fR->ghosted(t.id, gc) && !gc.notes.empty()) { lo = std::min(lo, gc.lo); hi = std::max(hi, gc.hi); }
  if (lo > hi) { lo = 55; hi = 72; }
  float gh = std::max(60.f, gridBottom() - RUL);
  foldCalc();
  if (folded()) {
    stretch();
    if (fR->inClip) fR->place();
    return;
  }
  if (fR->inClip) {  // every note at the height it has in the clip on its track (Ilja, 23 Dec 2026)
    if (hi == lo) rowH = std::clamp(gh / 16, 14.f, kNoteH + 2);
    else {
      const ArrTimeline::NoteRows r = ArrTimeline::noteRows(lo, hi, gh, kNoteH);
      rowH = std::clamp(r.step, 4.f, maxRow());
    }
    y0 = std::clamp((127.5f - (lo + hi) / 2.f) * rowH - gh / 2, 0.f, std::max(0.f, rows() * rowH - gh));
    fR->place();  // the time stays locked to the arrangement
    return;
  }
  rowH = std::clamp(gh / float(hi - lo + 7), 7.f, 18.f);
  float mid = (127 - (lo + hi) / 2.f) * rowH;
  y0 = std::clamp(mid - gh / 2, 0.f, std::max(0.f, rows() * rowH - gh));
}

// Fold: the rows fill the space from top to bottom, also after the editor, the velocity lane or the notes changed (Ilja, 16 Dec)
void PrCanvas::stretch() {
  const float gh = gridBottom() - foot - RUL;
  if (!folded() || gh < 20) return;
  rowH = std::max(1.5f, gh / float(rows()));
  y0 = 0;
}

void PrCanvas::playheadTo(double cb) {
  fPlayB = cb;
  fPlayOn = true;
  if (fPlay.moved(this, KEYW + (cb - x0) * ppb, KEYW, bounds().width())) overlayMoved();
}

void PrCanvas::paintOverlay(SkCanvas* c, const Ctx& x) {
  if (fR->inClip) return;  // the arrangement's own line runs through (PianoRoll::covers)
  const float px = xOf(fPlayB);
  if (fPlayOn && px >= KEYW && px <= bounds().width()) c->drawRect(LinePos::line(this, px, 1.5f, 0, bounds().height()), fillP(x.th.ink));
}

void PrCanvas::paint(SkCanvas* c, const Ctx& x) {
  ++paints;
  if (needFit && bounds().width() > 100 && bounds().height() > 80) { needFit = false; fit(); }
  if (fG == G::None) foldCalc();
  if (folded()) stretch();
  c->clipRect(bounds());
  const Theme& th = x.th;
  const SkRect b = bounds();
  const float gb = gridBottom(), W = b.width();
  const bool pic = fR->inClip;  // in clip: the web app's PIC look (in_clip.cpp)
  bool bright = false;  // a clip body that reads as light: its lines are dark
  if (pic) bright = drawClipBack(c, x);
  else c->drawRect(b, fillP(mix(th.bg, deep(th), 0.85f)));
  const unsigned mask = fR->scale > 0 ? pr::scales()[fR->scale].mask : 0xFFF;
  // rows
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, RUL, W, gb));
  int pTop = pitchAt(RUL), pBot = pitchAt(gb - 1);
  for (int p = pBot; p <= pTop; ++p) {
    float y = yOf(p);
    if (y + rowH < RUL || y > gb) continue;
    if (pic) {  // the clip's own colour; the black keys' rows a breath darker
      const float d = (isBlack(p) ? (bright ? 0.06f : 0.13f) : 0.f) + (mask != 0xFFF && !pr::inScale(p, fR->root, mask) ? 0.16f : 0.f);
      if (d > 0) c->drawRect(SkRect::MakeLTRB(KEYW, y, W, y + rowH), fillP(withAlpha(SK_ColorBLACK, d)));
      if (p % 12 == 0 || folded()) c->drawLine(KEYW, y + rowH - 0.5f, W, y + rowH - 0.5f, lineP(withAlpha(bright ? SK_ColorBLACK : SK_ColorWHITE, 0.12f)));
      continue;
    }
    SkColor rc = isBlack(p) ? mix(th.bg, deep(th), 0.6f) : th.bg;
    if (mask != 0xFFF && !pr::inScale(p, fR->root, mask)) rc = mix(rc, deep(th), 0.55f);
    c->drawRect(SkRect::MakeLTRB(KEYW, y, W, y + rowH), fillP(rc));
    if (p % 12 == 0 || folded()) c->drawLine(KEYW, y + rowH - 0.5f, W, y + rowH - 0.5f, lineP(withAlpha(th.line, folded() ? 0.5f : 0.9f)));
  }
  // outside the clip: dimmer
  float cx0 = xOf(fR->clipOff), cx1 = xOf(fR->clipOff + fR->clipLen);
  if (cx0 > KEYW) c->drawRect(SkRect::MakeLTRB(KEYW, RUL, cx0, gb), fillP(withAlpha(0xff000000, 0.35f)));
  if (cx1 < W) c->drawRect(SkRect::MakeLTRB(std::max(KEYW, cx1), RUL, W, gb), fillP(withAlpha(0xff000000, 0.35f)));
  // grid: snap steps faint, beats, bars strong (bars counted in song beats)
  const double b0 = beatAt(KEYW), b1 = beatAt(W);
  double minor = fR->snapStep();
  while (minor * ppb < 6) minor *= 2;
  const double songOff = fR->clipStart - fR->clipOff;  // song beat = clip beat + songOff
  SkPaint pm = lineP(withAlpha(th.line, 0.35f)), pb = lineP(withAlpha(th.line, 0.8f)), pB = lineP(mix(th.line, th.ink, 0.75f));
  if (pic) { const SkColor k = bright ? SK_ColorBLACK : SK_ColorWHITE; pm = lineP(withAlpha(k, 0.05f)); pb = lineP(withAlpha(k, 0.10f)); pB = lineP(withAlpha(k, 0.24f)); }
  const song::SigMap flat, &sigs = fR->screen()->song() ? fR->screen()->song()->sigs : flat;
  for (double g = std::floor(b0 / minor) * minor; g <= b1; g += minor) {
    float gx = std::floor(xOf(g)) + 0.5f;
    double sb = g + songOff;
    const song::SigMap::Pos at = sigs.pos(sb + 1e-6);
    const double part = at.in * at.sig->d / 4.0;  // the signature's own beats: eighths in 7/8
    const bool bar = std::fabs(at.in) < 3e-6, beat = std::fabs(part - std::round(part)) < 6e-6;
    c->drawLine(gx, RUL, gx, gb, bar ? pB : beat ? pb : pm);
  }
  drawWaveBehind(c, gb);
  drawPickedWaves(c, x, gb);
  // ghost notes of the picked tracks (in the clip: of the picked clips) (song time mapped into this clip's beats)
  ghostsDrawn = 0;
  if (song::Song* S = fR->screen()->song(); S && !(pic ? fR->behind : fR->ghostTracks).empty()) {
    const double songOff0 = fR->clipStart - fR->clipOff;
    for (const song::Track& t : S->tracks) {
      for (const song::Clip& gc : t.clips) {
        if (!fR->ghosted(t.id, gc)) continue;
        double a = gc.start - songOff0, z = gc.start + gc.len - songOff0;
        if (z < b0 || a > b1) continue;
        for (const song::Note& n : gc.notes) {  // typed notes: s is after the clip's offset
          double s0 = gc.start + n.s - songOff0;
          SkRect r = SkRect::MakeXYWH(xOf(s0), yOf(n.p) + 1, std::max(3.f, float(n.l * ppb) - 1), rowH - 2);
          if (r.right() < KEYW || r.left() > W) continue;
          c->drawRect(r, fillP(withAlpha(t.color, 0.22f)));
          c->drawRect(r.makeInset(0.5f, 0.5f), lineP(withAlpha(t.color, 0.5f)));
          ++ghostsDrawn;
        }
      }
    }
  }
  // notes
  notesDrawn = 0;
  const auto& N = fR->notes;
  emptyHint.clear();
  if (N.empty() && fG == G::None) {  // what to do first (task EASE)
    using T = PianoRoll::Tool;
    const std::string say = fR->tool == T::Draw ? "Click to make a note" : fR->tool == T::Paint ? "Drag to paint notes" : "Double-click to make a note";
    if (emptyLine(c, x, say, SkRect::MakeLTRB(std::max(KEYW, cx0), RUL, std::min(W, std::max(cx1, KEYW + 260)), gb), (RUL + gb) / 2)) emptyHint = say;
  }
  for (size_t i = 0; i < N.size(); ++i) {
    const pr::Note& n = N[i];
    SkRect r = noteRect(n);
    if (r.right() < KEYW || r.left() > W || r.bottom() < RUL || r.top() > gb) continue;
    ++notesDrawn;
    const bool s = i < fR->sel.size() && fR->sel[i];
    SkColor base = n.m ? pageC(0xff6b6e78) : fR->color;
    SkColor fill = mix(base, pageC(0xff101014), float(0.45 + 0.55 * n.v));
    if (fR->noteView == 1) fill = mix(base, pageC(0xff101014), float(0.28 + 0.72 * n.v));
    if (fR->noteView == 3 && !n.m) fill = base = velHeat(n.v);
    if (s) fill = mix(fill, pageC(0xffffffff), 0.72f);
    if (pic) {  // the page's notes in the clip: bright, slightly rounded, no velocity bar
      // mix(a, b, t): t = share of a
      if (fR->noteView != 3) base = ArrTimeline::clipInk(fR->color, th, n.m);  // the colour the notes have in the clip on its track
      SkColor pf = n.m ? base : s ? pageC(0xffffffff) : mix(base, pageC(0xff101014), fR->noteView == 1 ? float(0.28 + 0.72 * n.v) : float(0.7 + 0.3 * n.v));
      c->drawRoundRect(r, 1.5f, 1.5f, fillP(pf));
      drawWaveIn(c, r);
      if (fR->noteView == 2) drawLevelLine(c, r, n.v);
      if (s) c->drawRoundRect(r.makeInset(0.5f, 0.5f), 1.5f, 1.5f, [] { SkPaint q = lineP(pageC(0xffffffff), 1.2f); q.setAntiAlias(true); return q; }());
      if (mask != 0xFFF && !pr::inScale(n.p, fR->root, mask)) c->drawCircle(r.left() + 3.5f, r.centerY(), 2.2f, fillP(th.rec));
      drawMarks(c, x, n, r, s);
      continue;
    }
    c->drawRect(r, fillP(n.m ? withAlpha(fill, 0.35f) : fill));
    drawWaveIn(c, r);
    if (fR->noteView == 2) drawLevelLine(c, r, n.v);
    // velocity as a bar along the top
    c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), r.width() * float(n.v), 1.5f), fillP(withAlpha(pageC(0xffffffff), 0.55f)));
    if (s) c->drawRect(r.makeInset(0.5f, 0.5f), lineP(pageC(0xffffffff), 1.2f));  // the selection light
    else c->drawRect(r.makeInset(0.5f, 0.5f), lineP(withAlpha(0xff000000, 0.5f)));
    drawMarks(c, x, n, r, s);
    if (mask != 0xFFF && !pr::inScale(n.p, fR->root, mask))  // out of the key: a mark at the start
      c->drawCircle(r.left() + 3.5f, r.centerY(), 2.2f, fillP(th.rec));
    if (r.width() > 30 && rowH >= 10)
      textAt(c, x, pr::noteName(n.p), r.left() + (mask != 0xFFF && !pr::inScale(n.p, fR->root, mask) ? 8 : 3), r.bottom() - 2, std::min(10.f, rowH - 2),
             withAlpha(s ? pageC(0xff101014) : pageC(0xffffffff), 0.85f));
  }
  // the quantize preview: where each note lands (dashed; orange = moves earlier, blue = later)
  if (!fR->ghost.empty() && fR->ghost.size() == N.size()) {
    const float iv[] = {3, 2};
    for (size_t i = 0; i < N.size(); ++i) {
      const pr::Note& g = fR->ghost[i];
      if (std::fabs(g.s - N[i].s) < 1e-6 && std::fabs(g.l - N[i].l) < 1e-6) continue;
      SkPaint p = lineP(g.s < N[i].s ? pageC(0xffff9f43) : pageC(0xff4cc9f0), 1.2f);
      p.setPathEffect(SkDashPathEffect::Make(iv, 0));
      c->drawRect(noteRect(g).makeInset(0.5f, 0.5f), p);
    }
  }
  c->restore();
  if (pic) {
    drawClipTop(c, x);
    if (fR->velLane) drawVel(c, x);
    drawClipKeys(c, x, gb);  // after the lane, so its label is over the keys column
    drawViewBtns(c, x);
    return;
  }
  // ruler
  c->drawRect(SkRect::MakeLTRB(KEYW, 0, W, RUL0), fillP(th.panel));
  {
    int step = 1;
    while (step * sigs.at(b0 + songOff).barLen() * ppb < 44) step *= 2;
    for (int bar = sigs.pos(b0 + songOff).bar / step * step - (b0 + songOff < 0 ? step : 0);; bar += step) {
      const double g = sigs.barStart(bar);
      if (g > b1 + songOff) break;
      float gx = xOf(g - songOff);
      if (gx < KEYW) continue;
      c->drawLine(gx + 0.5f, RUL0 - 6, gx + 0.5f, RUL0, lineP(th.mut));
      textAt(c, x, std::to_string(bar + 1), gx + 3, RUL0 - 5, 10, th.lab);
    }
    // the clip's ends
    c->drawRect(SkRect::MakeLTRB(std::max(KEYW, cx0), RUL0 - 3, std::min(W, cx1), RUL0), fillP(withAlpha(fR->color, 0.8f)));
  }
  drawChords(c, x);
  c->drawLine(KEYW, RUL - 0.5f, W, RUL - 0.5f, lineP(th.line));
  drawKeys(c, x, gb);
  if (fR->velLane) drawVel(c, x);
  drawViewBtns(c, x);
}

// slide and pressure (n.nex), ratchet cuts, chance (a dotted top edge with its percentage) and condition
void PrCanvas::drawMarks(SkCanvas* c, const Ctx& x, const pr::Note& n, const SkRect& r, bool selected) {
  if (!n.raw.isObj()) return;
  if (n.raw.isObj() && n.raw.get("nex").isObj()) {  // slide (a line from the note's middle) and pressure (bars at the bottom)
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
    fm::Value ps = nx.get("ps"), pp = nx.get("pp");
    if (ps.size()) {
      SkPath path;
      for (int k = 0; k <= 24; ++k) {
        double t = k / 24.0;
        float px = r.left() + float(t) * r.width(), py = r.centerY() - float(at(ps, t, 0)) * rowH;
        k ? path.lineTo(px, py) : path.moveTo(px, py);
      }
      SkPaint sp = lineP(selected ? 0xff101014 : 0xffffffff, 1.5f);
      sp.setAntiAlias(true);
      c->drawPath(path, sp);
    }
    if (pp.size()) {
      int bars = std::max(1, (int)(r.width() / 3));
      for (int k = 0; k < bars; ++k) {
        float hh = float(at(pp, (k + 0.5) / bars, 1)) * (rowH - 3);
        c->drawRect(SkRect::MakeXYWH(r.left() + k * 3, r.bottom() - hh, 2, hh), fillP(withAlpha(0xff000000, 0.45f)));
      }
    }
  }
  const int rt = pr::ratchetOf(n);
  const double ch = pr::chanceOf(n);
  const std::string cd = pr::condOf(n);
  if (rt > 1 && r.width() > rt * 3)
    for (int k = 1; k < rt; ++k) c->drawRect(SkRect::MakeXYWH(std::round(r.left() + r.width() * k / rt), r.top() + 1, 1, r.height() - 2), fillP(0x8c000000));
  if (ch < 1) {
    const float iv[] = {2, 2};
    SkPaint p = lineP(0x99000000, 1.5f);
    p.setPathEffect(SkDashPathEffect::Make(iv, 0));
    c->drawLine(r.left() + 1, r.top() + 1, r.right() - 1, r.top() + 1, p);
    const std::string t = std::to_string((int)std::lround(ch * 100)) + "%";
    if (r.width() > 30 && rowH >= 12) textAt(c, x, t, r.right() - textW(x, t, 8) - 3, r.bottom() - 2, 8, 0xbf000000);
  }
  if (!cd.empty() && r.width() > 20 && rowH >= 12)
    textAt(c, x, cd == "first" ? "1st" : cd == "!first" ? "not 1st" : cd, r.left() + 3, r.bottom() - 2, 8, 0xbf000000);
}

void PrCanvas::drawKeys(SkCanvas* c, const Ctx& x, float gb) {
  const Theme& th = x.th;
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, RUL, KEYW, gb));
  int pTop = pitchAt(RUL), pBot = pitchAt(gb - 1);
  std::vector<int> held = fR->heldPitches();
  for (int p = pBot; p <= pTop; ++p) {
    float y = yOf(p);
    if (y + rowH < RUL || y > gb) continue;
    bool blk = isBlack(p), down = p == pressedKey || std::find(held.begin(), held.end(), p) != held.end();
    SkColor k = blk ? 0xff1b1c22 : 0xffe4e6ee;
    if (down) k = th.accent;
    c->drawRect(SkRect::MakeLTRB(0, y, blk ? KEYW * 0.62f : KEYW, y + rowH), fillP(k));
    c->drawLine(0, y + rowH - 0.5f, KEYW, y + rowH - 0.5f, lineP(0xff8a8d99, 0.5f));
    if (folded() && rowH >= 8) {  // no octaves to count by: every row says its name
      const std::string nm = pr::noteName(p);
      textAt(c, x, nm, blk && !down ? 4 : KEYW - 5 - textW(x, nm, 10), y + rowH / 2 + 3.5f, std::min(10.f, rowH - 1), blk && !down ? 0xffc9ced9 : 0xff30323a);
    } else if (p % 12 == 0 && rowH >= 8) textAt(c, x, pr::noteName(p), KEYW - 24, y + rowH - 2, std::min(10.f, rowH - 1), 0xff30323a);
  }
  c->restore();
  c->drawRect(SkRect::MakeLTRB(0, 0, KEYW, RUL), fillP(th.panel));
  {  // Fold over the keys, as in the clip
    Face f;
    f.on = f.lamp = fR->fold;
    flatFace(c, th, SkRect::MakeLTRB(3, 2, KEYW - 4, RUL0), f);
    textAt(c, x, "Fold", (KEYW - 1 - textW(x, "Fold", 10)) / 2, RUL0 - 4.5f, 10, fR->fold ? th.onAccent : th.lab);
  }
  textAt(c, x, "Chords", 6, RUL - 5, 10, th.mut);
  c->drawLine(KEYW - 0.5f, 0, KEYW - 0.5f, bounds().height(), lineP(th.line));
}

void PrCanvas::drawChords(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float W = bounds().width();
  c->drawRect(SkRect::MakeLTRB(KEYW, RUL0, W, RUL), fillP(mix(th.panel, deep(th), 0.25f)));
  c->drawLine(KEYW, RUL0 + 0.5f, W, RUL0 + 0.5f, lineP(withAlpha(th.line, 0.6f)));
  const double off = fR->songOff();
  chordsDrawn = 0;
  for (const auto& k : fR->lane) {
    float a = std::max(KEYW, xOf(k.b - off)), z = std::min(W, xOf(k.b + k.l - off));
    if (z <= a + 1) continue;
    ++chordsDrawn;
    SkRect r = SkRect::MakeLTRB(a + 1, RUL0 + 2, z - 1, RUL - 2);
    c->drawRoundRect(r, 3, 3, fillP(withAlpha(th.accent, 0.28f)));
    c->drawRoundRect(r.makeInset(0.5f, 0.5f), 3, 3, lineP(withAlpha(th.accent, 0.7f)));
    if (r.width() > 18) {
      c->save(); c->clipRect(r);
      textAt(c, x, pr::chordName(k.r, k.q), r.left() + 4, RUL - 5, 10, th.ink);
      c->restore();
    }
  }
  if (fR->lane.empty()) textAt(c, x, "Chord lane: right-click to add chords or read them from this clip", KEYW + 6, RUL - 5, 10, th.mut);
}

// the lane's short name over the keys column
static std::string laneTitle(const std::string& k) {
  if (k.empty() || k == "vel") return "Velocity";
  return k == "pb" ? "Bend" : "CC " + k.substr(k.find_first_of("0123456789") == std::string::npos ? 0 : k.find_first_of("0123456789"));
}

void PrCanvas::drawVel(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float top = gridBottom(), W = bounds().width();
  c->drawRect(SkRect::MakeLTRB(0, top, W, bounds().height()), fillP(th.panel));
  c->drawLine(0, top + 0.5f, W, top + 0.5f, lineP(th.line));
  textAt(c, x, laneTitle(fR->laneKey), 6, top + 14, 10, th.mut);
  c->drawRect(SkRect::MakeXYWH(std::round(W / 2) - 14, top + 2, 28, 2), fillP(withAlpha(th.ink, 0.22f)));  // the grip: drag to resize
  {  // which controller the lane edits
    const SkRect b = laneBtn();
    const std::string nm = pr::ccName(fR->laneKey);
    c->drawRoundRect(b, 4, 4, fillP(withAlpha(th.ink, 0.08f)));
    textAt(c, x, nm, b.left() + 7, b.bottom() - 5, 10, th.lab);
    SkPath v;
    v.moveTo(b.right() - 12, b.centerY() - 1.5f); v.lineTo(b.right() - 9, b.centerY() + 1.5f); v.lineTo(b.right() - 6, b.centerY() - 1.5f);
    SkPaint p = lineP(th.lab, 1.2f);
    p.setAntiAlias(true);
    c->drawPath(v, p);
  }
  if (fR->laneKey != "vel") { drawCc(c, x); return; }
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, top + 1, W, bounds().height()));
  drawVelBars(c, x);
  c->restore();
}

void PrCanvas::paintOver(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());
  drawToolMarks(c, x);
  if ((fG == G::Box || fG == G::Zoom) && !fBox.isEmpty()) {
    c->drawRect(fBox, fillP(withAlpha(x.th.accent, 0.12f)));
    c->drawRect(fBox.makeInset(0.5f, 0.5f), lineP(withAlpha(x.th.accent, 0.85f)));
  }
}

bool PrCanvas::scroll(const ScrollEvent& e, SkPoint p) {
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
  fR->pushToArrange();
  return true;
}

bool PrCanvas::pointer(const PointerEvent& e, SkPoint p) {
  PianoRoll* R = fR;
  auto& N = R->notes;
  auto& S = R->sel;
  S.resize(N.size(), 0);
  const bool free = e.mods & kShift && fG != G::Move;  // Shift while drawing = no snap
  if (e.kind == PointerEvent::Down) {
    focus();
    fP0 = p;
    fMoved = false;
    fRight = e.button == 1;
    fB0 = beatAt(p.x());
    fPitch0 = pitchAt(p.y());
    fBase = N;
    fSel0 = S;
    fIdx = -1;
    fG = G::None;
    const bool lane = R->velLane;
    if (velBtn().contains(p.x(), p.y())) {  // right-click: how velocity is shown, as on the bar's button
      if (e.button == 1) { fRight = false; R->viewMenu({winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
      R->velLane = !R->velLane;
      R->refreshBar();
      needFit = R->fold;
      invalidate();
      return true;
    }
    if (viewBtnDown(p)) return true;
    if (lane && e.button == 0 && laneBtn().contains(p.x(), p.y())) { const SkRect b = laneBtn(); R->laneMenu({winRect().left() + b.left(), winRect().top() + b.bottom() + 2}); return true; }
    if (lane && e.button == 0 && std::fabs(p.y() - gridBottom()) < 5 && !(R->inClip && p.x() < KEYW)) { fG = G::LaneH; fH0 = laneH(); return true; }
    if (!R->inClip && e.button == 0 && p.x() < KEYW && p.y() < RUL0) { R->setFold(!R->fold); return true; }
    // in clip: Fold over the keys
    if (R->inClip && p.x() < KEYW && e.button == 0) {
      if (p.y() < RUL) { R->setFold(!R->fold); return true; }
    }
    // keys: play the note (Shift = select every note of that pitch)
    if (p.x() < KEYW && p.y() > RUL && p.y() < gridBottom()) {
      int k = pitchAt(p.y());
      if (e.mods & kShift) { std::vector<int> ix; for (size_t i = 0; i < N.size(); ++i) if (N[i].p == k) ix.push_back((int)i); R->selectIdx(ix, e.mods & kPrimary); return true; }
      pressedKey = k;
      fLastPitch = k;
      R->preview(k, 0.8f, true);
      fG = G::Key;
      invalidate();
      return true;
    }
    if (p.y() < RUL0) {  // the ruler: move the play position there
      R->screen()->locate(std::max(0.0, fB0 - R->clipOff + R->clipStart));
      return true;
    }
    if (p.y() < RUL) {  // the chord lane: hear a chord; right-click = the chord lane menu
      const double sb = fB0 + R->songOff();
      if (fRight) { R->chordMenu({winRect().left() + p.x(), winRect().top() + p.y()}, sb); fRight = false; fMoved = true; return true; }
      if (const auto* k = pr::chordAt(R->lane, sb)) {
        fChordHeld = pr::chordPitches(k->r, k->q, 48);
        for (int q : fChordHeld) R->preview(q, 0.75f, true);
      }
      return true;
    }
    // the velocity lane
    if (R->velLane && p.y() >= gridBottom() && R->laneKey != "vel") {  // a controller: draw it; right button or Alt erases
      if (p.x() < KEYW) return true;
      fG = G::Cc;
      fFlip = e.button == 1 || (e.mods & kAlt);
      fCcLast = pr::ccDraw(R->ccPts, std::max(R->clipOff, beatAt(p.x())), 1 - (p.y() - gridBottom() - 6) / (laneH() - 12), fFlip, nullptr);
      invalidate();
      return true;
    }
    if (R->velLane && p.y() >= gridBottom()) {
      if (e.clicks >= 2) {  // a double-click: back to the default velocity
        N = fBase;
        bool any = false;
        for (int i : velHits(p.x())) if (std::fabs(N[i].v - 0.8) > 1e-6) { N[i].v = 0.8; any = true; }
        if (any) R->commit("Velocity");
        return true;
      }
      // a press on a velocity selects its note (Shift adds it); a selected one keeps the selection
      if (const std::vector<int> ix = velHits(p.x()); !ix.empty() && std::none_of(ix.begin(), ix.end(), [&](int i) { return S[i] != 0; }))
        R->selectIdx(ix, e.mods & kShift);
      fG = G::VelLane;
      pointer({PointerEvent::Move, e.x, e.y, e.button, e.clicks, e.mods}, p);
      return true;
    }
    int hit = noteAt(p);
    using T = PianoRoll::Tool;
    const T tool = R->tool;
    const bool prim = e.mods & (kPrimary | kCtrl), shift = e.mods & kShift, alt = e.mods & kAlt;
    fToggled = fWasSel = fPlaced = fCopy = fBoxSel = false;
    fIdx = hit;
    if (e.button == 2) { fG = G::Pan; return true; }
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
    const double st = paint && R->opts.paintStep > 0 ? R->opts.paintStep : alt ? 0 : R->snap;
    const double s0 = std::max(0.0, st > 0 ? std::floor(fB0 / st + 1e-9) * st : fB0);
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
    if (fG == G::None) return false;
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
        fCcLast = pr::ccDraw(R->ccPts, std::max(R->clipOff, beatAt(p.x())), 1 - (p.y() - gridBottom() - 6) / (laneH() - 12), fFlip, &fCcLast);
        invalidate();
        break;
      case G::Pan:
        if (R->opts.hand != 2) x0 -= (p.x() - fP0.x()) / ppb;
        if (R->opts.hand != 1) y0 = std::clamp(y0 - (p.y() - fP0.y()), 0.f, maxY());
        fP0 = p;
        invalidate();
        fR->pushToArrange();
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
        const bool offGrid = ((e.mods & kAlt) && !fCopy) || (e.mods & (kPrimary | kCtrl)) || R->snap <= 0;
        double d = offGrid ? db : std::round(db / R->snap) * R->snap;
        const int dp = pitchAt(p.y()) - fPitch0;
        double lo = 1e9;
        for (size_t i = 0; i < fBase.size(); ++i) if (fSel0[i]) lo = std::min(lo, fBase[i].s);
        d = std::max(d, -lo);
        const unsigned mask = R->scaleLock && R->scale > 0 ? pr::scales()[R->scale].mask : 0;
        auto put = [&](pr::Note& n) { n.s += d; if (dp) n.p = pr::lockPitch(std::clamp(n.p + dp, 0, 127), R->root, mask); };
        N = fBase;
        S = fSel0;
        if (fCopy) {  // Shift or Alt: the originals stay, copies move
          for (size_t i = 0; i < fBase.size(); ++i)
            if (fSel0[i]) { pr::Note c = fBase[i]; c.qo = c.ql = 0; put(c); N.push_back(c); S[i] = 0; S.push_back(1); }
        } else {
          for (size_t i = 0; i < N.size(); ++i) if (S[i]) put(N[i]);
        }
        const int np = std::clamp(fBase[fIdx].p + dp, 0, 127);
        if (pitchAt(p.y()) != fLastPitch) { fLastPitch = pitchAt(p.y()); R->hear({np}, (float)fBase[fIdx].v); }
        invalidate();
        break;
      }
      case G::ResizeR:
      case G::ResizeL: {
        const bool offGrid = (e.mods & (kAlt | kPrimary | kCtrl)) || R->snap <= 0;
        const double sn = offGrid ? 0 : R->snap, mn = sn > 0 ? sn : 1 / 32.0, d = sn > 0 ? std::round(db / sn) * sn : db;
        N = fBase;
        for (size_t i = 0; i < N.size(); ++i) {
          if (!fSel0[i]) continue;
          pr::Note& n = N[i];
          if (fG == G::ResizeR) n.l = std::max(std::min(mn, n.l), n.l + d);
          else {
            const double dd = std::clamp(d, -n.s, std::max(-n.s, n.l - std::min(mn, n.l)));
            n.s += dd;
            n.l -= dd;
          }
        }
        R->lastLen = N[fIdx].l;
        invalidate();
        break;
      }
      case G::Paint: {
        const double st = R->opts.paintStep > 0 ? R->opts.paintStep : (e.mods & kAlt) ? 0 : R->snap;
        const double b = beatAt(p.x()), s0 = st > 0 ? std::floor(b / st + 1e-9) * st : b;
        const int pp = pitchAt(p.y());
        if (R->opts.paintFollow && pp != fLastPitch) { fLastPitch = pp; fPaintEnd = -1e9; }
        if (s0 < 0 || std::fabs(s0 - fPaintEnd) < (st > 0 ? st : R->lastLen) - 1e-6) break;
        bool taken = false;
        for (auto& n : N) taken |= n.p == fLastPitch && std::fabs(n.s - s0) < 1e-6;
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
      case G::Vel: {
        N = fBase;
        double dv = -dyp / 120.0;
        for (size_t i = 0; i < N.size(); ++i) if (S[i]) N[i].v = std::clamp(fBase[i].v + dv, 0.05, 1.0);
        invalidate();
        break;
      }
      case G::VelLane: {
        // the notes under the pointer take its height; with selected ones among them, only those
        const double v = std::clamp(1.0 - (p.y() - gridBottom() - 6) / (laneH() - 12), 0.02, 1.0);
        const std::vector<int> h = velHits(p.x());
        const bool anySel = std::any_of(h.begin(), h.end(), [&](int i) { return S[i] != 0; });
        for (int i : h) if (!anySel || S[i]) N[i].v = v;
        if (!h.empty()) { R->lastVel = v; invalidate(); }
        break;
      }
      case G::Box: {
        fBox = SkRect::MakeLTRB(std::min(fP0.x(), p.x()), std::min(fP0.y(), p.y()), std::max(fP0.x(), p.x()), std::max(fP0.y(), p.y()));
        S = fSel0;
        const bool in = fBoxSel && R->opts.selectInside, tall = fBoxSel && R->opts.selectTall;  // the Select tool's options
        for (size_t i = 0; i < N.size(); ++i) {
          const SkRect r = noteRect(N[i]);
          const bool row = tall || (r.bottom() > fBox.top() && r.top() < fBox.bottom());
          if (row && (in ? r.left() >= fBox.left() - 1 && r.right() <= fBox.right() + 1 : r.right() > fBox.left() && r.left() < fBox.right())) S[i] = 1;
        }
        invalidate();
        break;
      }
      default: break;
    }
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    for (int q : fChordHeld) R->preview(q, 0, false);
    fChordHeld.clear();
    G g = fG;
    fG = G::None;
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
      case G::Move:
        if (fPlaced) R->commit("Draw note");
        else if (fMoved) R->commit(fCopy ? "Copy notes" : "Move notes");
        else if (fToggled) { if (fWasSel && fIdx < (int)S.size()) { S[fIdx] = 0; invalidate(); } }
        else if (fIdx >= 0) R->selectIdx({fIdx}, false);
        break;
      case G::ResizeR:
      case G::ResizeL:
        if (fMoved) R->commit("Note length");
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
        if (!R->opts.zoomTimeOnly) {
          rowH = std::clamp((gridBottom() - RUL) / float(std::max(3, hi - lo + 1)), 5.f, 40.f);
          y0 = 0;
          y0 = std::clamp(yOf(hi) - RUL, 0.f, maxY());
        }
        invalidate();
        R->pushToArrange();
        break;
      }
      case G::Slide:
        if (fMoved) R->commit("Note slide");
        break;
      case G::Press:
        R->commit("Note pressure");
        break;
      case G::Vel:
      case G::VelLane:
        R->commit("Velocity");
        break;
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
