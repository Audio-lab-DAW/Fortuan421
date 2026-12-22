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
    "Select: click, drag to move (Alt = copy), edges resize, drag empty space for a box (1)",
    "Draw: click to add a note, drag for its length; drag a note to move it (2)",
    "Paint: drag to paint notes one grid step each (3)",
    "Velocity: drag a note up or down to change how hard it plays (4)",
    "Erase: click or drag over notes to remove them (5)",
    "Slice: click a note to cut it at the grid (Alt = exactly there, Shift = every note under the line) (6)",
    "Mute: click notes to mute or unmute them (7)",
    "Hand: drag to move the view (8)"};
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
  static const char* n[] = {"Select", "Draw", "Paint", "Velocity", "Erase", "Slice", "Mute", "Hand"};
  return n[(int)t];
}

PianoRoll::PianoRoll(ArrangeScreen* s) : fS(s) {
  height(340);
  setHidden(true);
  View* bar = add<Box>(Box::Chrome);
  fBar = bar;
  bar->row().alignItems(1).padding(4, 8).gap(4);
  bar->height(36);
  fName = bar->add<Label>("Piano roll", 2, Label::Ink, 600);
  fName->width(150);
  fName->lines(1);
  for (int i = 0; i < 8; ++i) {
    Tool t = (Tool)i;
    Button* b = bar->add<Button>(toolName(t), [this, t] { setTool(t); });
    b->tip = std::string(kToolTip[i]) + " · right-click: its settings";
    b->onRightClick = [this, t, b] { SkRect r = b->winRect(); toolMenu(t, {r.left(), r.bottom() + 2}); };
    fToolBtn[i] = b;
  }
  bar->add<View>()->width(8);
  fSnapBtn = bar->add<Button>("Snap 1/16");
  fSnapBtn->tip = "Grid for drawing, moving and quantizing";
  fSnapBtn->onClick = [this] {
    std::vector<MenuItem> items;
    for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"Off", 0}, {"1 bar", 4}, {"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}, {"1/64", 1 / 16.0}, {"1/8 T", 1 / 3.0}, {"1/16 T", 1 / 6.0}}) {
      MenuItem m;
      m.label = l; m.check = true; m.checked = std::fabs(snap - v) < 1e-9;
      double val = v;
      m.run = [this, val] { snap = val; refreshBar(); fCanvas->invalidate(); };
      items.push_back(m);
    }
    SkRect r = fSnapBtn->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  fQBtn = bar->add<Button>("Quantize", [this] { quantize(); });
  fQBtn->onRightClick = [this] { openQuantize(); };
  fQBtn->tip = "Quantize the selected notes, or all (Q) · Shift+Q or right-click: Quantize settings";
  bar->add<Button>("…", [this] { openQuantize(); })->tip = "Quantize settings: grid, strength, swing, keep the feel (Shift+Q)";
  bar->add<View>()->width(8);
  fKeyBtn = bar->add<Button>("Key: none", [this] { SkRect r = fKeyBtn->winRect(); keyMenu({r.left(), r.bottom() + 2}); });
  fKeyBtn->tip = "The song's key and scale: rows outside it are darker, notes outside it get a mark";
  fVelBtn = bar->add<Button>("Velocity", [this] { velLane = !velLane; refreshBar(); fCanvas->invalidate(); });
  fVelBtn->tip = "Show the velocity lane under the notes";
  fSndBtn = bar->add<Button>("Sound", [this] { noteSound = !noteSound; refreshBar(); });
  fSndBtn->tip = "Hear notes while you draw and move them (the keys at the left always sound)";
  fLinkBtn = bar->add<Button>("Link", [this] { link = !link; refreshBar(); if (link) syncFromArrange(); });
  fLinkBtn->tip = "Line the notes up with the arrangement above: zoom and scroll move both";
  fCapBtn = bar->add<Button>("Capture", [this] { capture(); });
  fCapBtn->onRightClick = [this] { SkRect r = fCapBtn->winRect(); captureMenu({r.left(), r.bottom() + 2}); };
  fCapBtn->tip = "Capture what you just played (keyboard piano) as a new clip · right-click: settings";
  fGhostBtn = bar->add<Button>("Ghosts", [this] { SkRect r = fGhostBtn->winRect(); ghostMenu({r.left(), r.bottom() + 2}); });
  fGhostBtn->tip = "Show other tracks' notes faintly behind these (to compare)";
  fKeysBtn = bar->add<Button>("Keys", [this] { keysOn = !keysOn; refreshBar(); if (keysOn) focus(); });
  fKeysBtn->onRightClick = [this] { SkRect r = fKeysBtn->winRect(); keyMenu({r.left(), r.bottom() + 2}); };
  fKeysBtn->tip = "Keyboard piano: A W S E D F T G Y H U J K play notes, Z / X change the octave. Right-click: scale lock and chords";
  bar->add<View>()->grow();
  fHostBtn = bar->add<Button>("In clip", [this] { setHost(!inClip); });
  fHostBtn->tip = "Edit the notes inside the clip in the arrangement (lined up with the other clips), or in the window under the tracks";
  bar->add<Button>("×", [this] { close(); })->tip = "Close the piano roll (Esc)";
  fCanvas = add<PrCanvas>(this);
  fSteps = add<StepGrid>(this);
  fSteps->setHidden(true);
  buildPicBar();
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
  for (int i = 0; i < 8; ++i) fToolBtn[i]->setOn((int)tool == i);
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
  settingsChanged();
}

void PianoRoll::setTool(Tool t) {
  tool = t;
  refreshBar();
}

double PianoRoll::snapB(double b, bool free) const {
  if (free || snap <= 0) return b;
  return std::round(b / snap) * snap;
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
  if (!same) { fCanvas->fit(); fCanvas->needFit = true; }
  if (inClip) place();
  fCanvas->invalidate();
  fCanvas->focus();
  return true;
}

void PianoRoll::close() {
  if (fQWin && window()) { window()->closeLayer(fQWin); fQWin = nullptr; }
  for (auto& h : fHeld) for (int p : h.second) preview(p, 0, false);
  fHeld.clear();
  clipId.clear();
  slotClip = false;
  ghost.clear();
  setHidden(true);
  if (fInClipAfter) { fInClipAfter = false; setHost(true); }
  relayout();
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
  if (fCanvas) fCanvas->invalidate();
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
void PianoRoll::selectAll(bool on) { sel.assign(notes.size(), on ? 1 : 0); fCanvas->invalidate(); }
void PianoRoll::selectIdx(const std::vector<int>& ix, bool add) {
  if (!add) sel.assign(notes.size(), 0);
  sel.resize(notes.size(), 0);
  for (int i : ix) if (i >= 0 && i < (int)sel.size()) sel[i] = 1;
  fCanvas->invalidate();
}

void PianoRoll::commit(const char* label) {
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
  fCommitting = true;
  bool ok = S->setClipNotes(clipId, notes, false, label);
  if (ok) {
    ++stats.commits;
    fS->timeline()->dropPictures();
    fS->edited(!slotClip);  // a slot's notes go to the engine as the launcher's clips, without loading the song again
  }
  fCommitting = false;
  if (const song::Clip* k = S->anyClip(clipId)) clipLen = k->len;
  fCanvas->invalidate();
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
  std::vector<pr::Note> r = pr::quantize(notes, which, q, snapStep(), &quantizeStrums);
  if (previewOnly) { ghost = r; fCanvas->invalidate(); return; }
  ghost.clear();
  notes = r;
  commit("Quantize");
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
  commit("Back to played timing");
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
  if (!link || !isOpen()) return;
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
  const double spb = 60.0 / std::max(1.0, S->bpm);
  const bool where = capWherePlayed && played[a].beat >= 0;
  double startBeat = where ? played[a].beat : std::max(0.0, fS->cursor());
  std::vector<pr::Note> ns;
  for (size_t i = a; i < played.size(); ++i) {
    const Played& x = played[i];
    double b = where && x.beat >= 0 ? x.beat : startBeat + (x.t - played[a].t) / spb;
    double l = (x.open ? std::max(0.1, now() - x.t) : x.len) / spb;
    pr::Note n;
    n.s = b; n.l = std::max(1 / 64.0, l); n.p = x.p; n.v = x.v;
    ns.push_back(n);
  }
  double lo = 1e9, hi = 0;
  for (auto& n : ns) { lo = std::min(lo, n.s); hi = std::max(hi, n.s + n.l); }
  double cs = std::floor(lo / 4) * 4, cl = std::max(4.0, std::ceil((hi - cs) / 4 - 1e-9) * 4);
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
  if (fQWin && window() && window()->hasLayer(fQWin)) { window()->closeLayer(fQWin); quantizeWindowClosed(); return; }
  SkRect r = fCanvas->winRect();  // over the right end of the notes, out of the way of the clip's start
  fQWin = openQuantizeWindow(this, {r.right() - 446, r.top() + 4});
  quantize(true);
}

void PianoRoll::preview(int p, float v, bool on) {
  if (trackId.empty()) return;
  ++stats.previews;
  fS->engine().note(trackId, on, p, v);
}

void PianoRoll::notesMenu(SkPoint at) {
  std::vector<MenuItem> items;
  auto add = [&](std::vector<MenuItem>& to, const std::string& l, std::function<void()> f, const std::string& sc = "", bool dis = false) {
    MenuItem m; m.label = l; m.run = std::move(f); m.shortcut = sc; m.disabled = dis; to.push_back(m);
  };
  bool any = !notes.empty();
  int ns = selCount();
  add(items, "Quantize " + std::string(ns ? "the selection" : "all notes") + " (" + pr::gridName(q, snapStep()) + ")", [this] { quantize(); }, "Q", !any);
  add(items, "Quantize settings…", [this] { openQuantize(); }, "⇧Q");
  bool rem = false;
  for (auto& n : notes) rem |= n.qo != 0 || n.ql != 0;
  add(items, "Back to played timing", [this] { backToPlayed(); }, "", !rem);
  items.push_back({"-"});
  MenuItem vel; vel.label = "Velocity";
  add(vel.kids, "Louder", [this] { velocity(pr::Vel::Louder); });
  add(vel.kids, "Softer", [this] { velocity(pr::Vel::Softer); });
  MenuItem set; set.label = "Set to";
  for (int pct : {25, 50, 75, 100}) add(set.kids, std::to_string(pct) + "%", [this, pct] { velocity(pr::Vel::Set, pct / 100.0); });
  vel.kids.push_back(set);
  add(vel.kids, "Even out", [this] { velocity(pr::Vel::Even); });
  add(vel.kids, "Fade in", [this] { velocity(pr::Vel::FadeIn); });
  add(vel.kids, "Fade out", [this] { velocity(pr::Vel::FadeOut); });
  add(vel.kids, "A little random", [this] { velocity(pr::Vel::Random); });
  vel.disabled = !any;
  items.push_back(vel);
  MenuItem len; len.label = "Length";
  add(len.kids, "One grid step", [this] { length(pr::Len::Grid); });
  add(len.kids, "Half", [this] { length(pr::Len::Half); });
  add(len.kids, "Double", [this] { length(pr::Len::Double); });
  add(len.kids, "Legato (to the next note)", [this] { length(pr::Len::Legato); });
  len.disabled = !any;
  items.push_back(len);
  MenuItem tr; tr.label = "Transpose";
  for (auto [l, d] : std::vector<std::pair<const char*, int>>{{"Up an octave", 12}, {"Up a semitone", 1}, {"Down a semitone", -1}, {"Down an octave", -12}})
    add(tr.kids, l, [this, d = d] { if (!selCount()) selectAll(); transposeSel(d); });
  tr.disabled = !any;
  items.push_back(tr);
  MenuItem ex; ex.label = "Slide and pressure";
  for (auto [l, d] : std::vector<std::pair<const char*, double>>{{"Slide up a semitone", 1}, {"Slide up a whole tone", 2}, {"Slide down a semitone", -1}, {"Slide down a whole tone", -2}})
    add(ex.kids, l, [this, d = d] { setSlide(selected(), d); commit("Note slide"); });
  add(ex.kids, "Clear slide and pressure", [this] { clearExpr(selected()); commit("Clear slide and pressure"); });
  MenuItem tip; tip.label = "Shift-drag a note with the Velocity tool to draw its slide"; tip.disabled = true; ex.kids.push_back(tip);
  ex.disabled = !ns;
  items.push_back(ex);
  items.push_back({"-"});
  add(items, "Fit to the chord lane", [this] { fitToLane(); }, "", lane.empty() || !any);
  add(items, "Mute / unmute", [this] { muteSel(); }, "M", !ns);
  add(items, "Duplicate", [this] { duplicateSel(); }, "⌘D", !ns);
  add(items, "Copy", [this] { copySel(false); }, "⌘C", !ns);
  add(items, "Cut", [this] { copySel(true); }, "⌘X", !ns);
  add(items, "Paste", [this] { paste(); }, "⌘V", fClip.empty());
  add(items, "Select all", [this] { selectAll(); }, "⌘A", !any);
  items.push_back({"-"});
  add(items, "Export this clip as a MIDI file", [this] { exportMidi(false); }, "", !any);
  add(items, "Export the song as a MIDI file", [this] { exportMidi(true); }, "⇧⌘E");
  MenuItem del; del.label = "Delete"; del.danger = true; del.disabled = !ns; del.shortcut = "⌫"; del.run = [this] { deleteSel(); };
  items.push_back(del);
  openMenu(*window(), items, at);
}

void PianoRoll::toolMenu(Tool t, SkPoint at) {
  std::vector<MenuItem> items;
  MenuItem head; head.label = std::string(toolName(t)); head.disabled = true; items.push_back(head);
  auto chk = [&](const std::string& l, bool on, std::function<void()> f) {
    MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); items.push_back(m);
  };
  switch (t) {
    case Tool::Draw:
    case Tool::Paint:
      for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"New note length: last used", 0}, {"New note length: grid", -1}, {"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}})
        chk(l, std::fabs(drawLen - v) < 1e-9, [this, v = v] { drawLen = v; });
      break;
    case Tool::Slice:
      chk("After cutting, select the right-hand pieces", sliceSelect, [this] { sliceSelect = !sliceSelect; });
      { MenuItem m; m.label = "Alt while cutting: exactly where you click (no grid)"; m.disabled = true; items.push_back(m); }
      { MenuItem m; m.label = "Shift: cut every note under the line"; m.disabled = true; items.push_back(m); }
      break;
    case Tool::Select:
      items.push_back({"Select all", [this] { selectAll(); }, "⌘A"});
      items.push_back({"Invert selection", [this] { for (auto& s : sel) s = !s; fCanvas->invalidate(); }});
      break;
    case Tool::Hand:
      items.push_back({"Show the whole clip", [this] { fCanvas->fit(); fCanvas->invalidate(); }});
      break;
    case Tool::Velocity:
      for (auto [l, v] : std::vector<std::pair<const char*, pr::Vel>>{{"Even out", pr::Vel::Even}, {"Fade in", pr::Vel::FadeIn}, {"Fade out", pr::Vel::FadeOut}})
        items.push_back({l, [this, v = v] { velocity(v); }});
      break;
    case Tool::Erase:
      items.push_back({"Delete the selected notes", [this] { deleteSel(); }, "⌫"});
      break;
    case Tool::Mute:
      items.push_back({"Mute / unmute the selection", [this] { muteSel(); }, "M"});
      break;
  }
  openMenu(*window(), items, at);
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
    m.run = [this] { chordMatch = !chordMatch; if (chordMatch) { chords = false; keysOn = true; if (scale <= 0) scale = 1; } refreshBar(); fCanvas->invalidate(); }; cm.kids.push_back(m); }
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

void PianoRoll::chordMenu(SkPoint at, double sb) {
  song::Song* S = fS->song();
  if (!S) return;
  std::vector<MenuItem> items;
  lane = S->chords();
  const auto* here = pr::chordAt(lane, sb);
  const double bar = std::floor(sb / 4) * 4;
  auto write = [this, S](std::vector<song::Song::LaneChord> cs, const char* label) {
    fCommitting = true;
    S->setChords(std::move(cs), label);
    fCommitting = false;
    lane = S->chords();
    fS->edited(true);
    chordLaneChanged();
  };
  MenuItem from; from.label = "Chords from this clip"; from.disabled = clipId.empty(); from.run = [this] { chordsFromClip(); };
  items.push_back(from);
  MenuItem add; add.label = here ? "Change this chord" : "Add a chord in this bar";
  static const char* NN[] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
  for (int r = 0; r < 12; ++r) {
    MenuItem rm; rm.label = NN[r];
    for (const auto& q : pr::chordQualities()) {
      MenuItem m; m.label = pr::chordName(r, q.id);
      std::string qid = q.id;
      m.run = [this, write, here, bar, r, qid] {
        auto cs = lane;
        if (here) { for (auto& k : cs) if (std::fabs(k.b - here->b) < 1e-9) { k.r = r; k.q = qid; } }
        else {
          song::Song::LaneChord k; k.b = bar; k.l = 4; k.r = r; k.q = qid;
          for (const auto& o : cs) if (o.b > bar && o.b < bar + k.l) k.l = o.b - bar;  // never over the next chord
          cs.push_back(k);
        }
        write(cs, here ? "Change chord" : "Add chord");
      };
      rm.kids.push_back(m);
    }
    add.kids.push_back(rm);
  }
  items.push_back(add);
  MenuItem del; del.label = "Remove this chord"; del.disabled = !here;
  if (here) { double b0 = here->b; del.run = [this, write, b0] { auto cs = lane; cs.erase(std::remove_if(cs.begin(), cs.end(), [&](auto& k) { return std::fabs(k.b - b0) < 1e-9; }), cs.end()); write(cs, "Remove chord"); }; }
  items.push_back(del);
  items.push_back({"-"});
  MenuItem fit; fit.label = "Fit the notes to the chord lane"; fit.disabled = lane.empty() || clipId.empty(); fit.run = [this] { fitToLane(); };
  items.push_back(fit);
  MenuItem clr; clr.label = "Clear the chord lane"; clr.danger = true; clr.disabled = lane.empty(); clr.run = [write] { write({}, "Clear the chord lane"); };
  items.push_back(clr);
  openMenu(*window(), items, at);
}

std::vector<int> PianoRoll::heldPitches() const {
  std::vector<int> r;
  for (auto& h : fHeld) r.insert(r.end(), h.second.begin(), h.second.end());
  return r;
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
  if (prim) {
    switch (e.key) {
      case Key::A: selectAll(); return true;
      case Key::C: copySel(false); return true;
      case Key::X: copySel(true); return true;
      case Key::V: paste(); return true;
      case Key::D: duplicateSel(); return true;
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
    case Key::Left: nudgeSel(-(alt ? 1 / 64.0 : snapStep())); return true;
    case Key::Right: nudgeSel(alt ? 1 / 64.0 : snapStep()); return true;
    case Key::Q: if (sh) openQuantize(); else quantize(); return true;
    case Key::M: muteSel(); return true;
    case Key::Num1: case Key::Num2: case Key::Num3: case Key::Num4:
    case Key::Num5: case Key::Num6: case Key::Num7: case Key::Num8:
      setTool((Tool)((int)e.key - (int)Key::Num1));
      return true;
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
  return SkRect::MakeXYWH(x, yOf(n.p) + 1, w, rowH - 2);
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
  int lo = 127, hi = 0;
  for (auto& n : fR->notes) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
  if (song::Song* S = fR->screen()->song())  // ghost tracks' notes in this clip's time count too
    for (const song::Track& t : S->tracks)
      if (fR->ghostTracks.count(t.id))
        for (const song::Clip& gc : t.clips)
          if (gc.midi && gc.start < fR->clipStart + fR->clipLen && gc.start + gc.len > fR->clipStart) { lo = std::min(lo, gc.lo); hi = std::max(hi, gc.hi); }
  if (lo > hi) { lo = 55; hi = 72; }
  float gh = std::max(60.f, gridBottom() - RUL);
  foldCalc();
  if (folded()) {  // Fold: every row that holds notes, as tall as fits
    rowH = std::clamp(gh / float(rows()), 7.f, 18.f);
    y0 = 0;
    if (fR->inClip) fR->place();
    return;
  }
  rowH = std::clamp(gh / float(hi - lo + 7), 7.f, 18.f);
  float mid = (127 - (lo + hi) / 2.f) * rowH;
  y0 = std::clamp(mid - gh / 2, 0.f, std::max(0.f, rows() * rowH - gh));
  if (fR->inClip) fR->place();  // in clip the time stays locked to the arrangement
}

void PrCanvas::playheadTo(double cb) {
  fPlayB = cb;
  fPlayOn = true;
  if (fPlay.moved(this, KEYW + (cb - x0) * ppb, KEYW, bounds().width())) overlayMoved();
}

void PrCanvas::paintOverlay(SkCanvas* c, const Ctx& x) {
  const float px = xOf(fPlayB);
  if (fPlayOn && px >= KEYW && px <= bounds().width()) c->drawRect(LinePos::line(this, px, 1.5f, 0, bounds().height()), fillP(x.th.ink));
}

void PrCanvas::paint(SkCanvas* c, const Ctx& x) {
  ++paints;
  if (needFit && bounds().width() > 100 && bounds().height() > 80) { needFit = false; fit(); }
  if (fG == G::None) foldCalc();
  c->clipRect(bounds());
  const Theme& th = x.th;
  const SkRect b = bounds();
  const float gb = gridBottom(), W = b.width();
  const bool pic = fR->inClip;  // in clip: the web app's PIC look (in_clip.cpp)
  c->drawRect(b, fillP(pic ? 0xff12141a : mix(th.bg, 0xff000000, 0.85f)));
  const unsigned mask = fR->scale > 0 ? pr::scales()[fR->scale].mask : 0xFFF;
  // rows
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, RUL, W, gb));
  int pTop = pitchAt(RUL), pBot = pitchAt(gb - 1);
  for (int p = pBot; p <= pTop; ++p) {
    float y = yOf(p);
    if (y + rowH < RUL || y > gb) continue;
    SkColor rc = pic ? (isBlack(p) ? 0xff13151c : 0xff181b23) : isBlack(p) ? mix(th.bg, 0xff000000, 0.6f) : th.bg;
    if (mask != 0xFFF && !pr::inScale(p, fR->root, mask)) rc = mix(rc, 0xff000000, 0.55f);
    c->drawRect(SkRect::MakeLTRB(KEYW, y, W, y + rowH), fillP(rc));
    if (p % 12 == 0) c->drawLine(KEYW, y + rowH - 0.5f, W, y + rowH - 0.5f, lineP(withAlpha(th.line, 0.9f)));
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
  if (pic) { pm = lineP(0x0dffffff); pb = lineP(0x17ffffff); pB = lineP(0x33ffffff); }
  for (double g = std::floor(b0 / minor) * minor; g <= b1; g += minor) {
    float gx = std::floor(xOf(g)) + 0.5f;
    double sb = g + songOff;
    bool bar = std::fabs(sb / 4 - std::round(sb / 4)) < 1e-6, beat = std::fabs(sb - std::round(sb)) < 1e-6;
    c->drawLine(gx, RUL, gx, gb, bar ? pB : beat ? pb : pm);
  }
  // ghost notes of the picked tracks (song time mapped into this clip's beats)
  ghostsDrawn = 0;
  if (song::Song* S = fR->screen()->song(); S && !fR->ghostTracks.empty()) {
    const double songOff0 = fR->clipStart - fR->clipOff;
    for (const song::Track& t : S->tracks) {
      if (!fR->ghostTracks.count(t.id)) continue;
      for (const song::Clip& gc : t.clips) {
        if (!gc.midi) continue;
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
  for (size_t i = 0; i < N.size(); ++i) {
    const pr::Note& n = N[i];
    SkRect r = noteRect(n);
    if (r.right() < KEYW || r.left() > W || r.bottom() < RUL || r.top() > gb) continue;
    ++notesDrawn;
    const bool s = i < fR->sel.size() && fR->sel[i];
    SkColor base = n.m ? 0xff6b6e78 : fR->color;
    SkColor fill = mix(base, 0xff101014, float(0.45 + 0.55 * n.v));
    if (s) fill = mix(fill, 0xffffffff, 0.72f);
    if (pic) {  // the page's notes in the clip: bright, slightly rounded, no velocity bar
      // mix(a, b, t): t = share of a
      SkColor pf = n.m ? withAlpha(mix(base, 0xff101014, 0.5f), 0.4f) : s ? mix(0xffffffff, base, 0.6f) : mix(base, 0xff101014, float(0.7 + 0.3 * n.v));
      c->drawRoundRect(r, 1.5f, 1.5f, fillP(pf));
      if (s) c->drawRoundRect(r.makeInset(0.5f, 0.5f), 1.5f, 1.5f, [] { SkPaint q = lineP(0xffffffff, 1.2f); q.setAntiAlias(true); return q; }());
      if (mask != 0xFFF && !pr::inScale(n.p, fR->root, mask)) c->drawCircle(r.left() + 3.5f, r.centerY(), 2.2f, fillP(th.rec));
      continue;
    }
    c->drawRect(r, fillP(n.m ? withAlpha(fill, 0.35f) : fill));
    // velocity as a bar along the top
    c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), r.width() * float(n.v), 1.5f), fillP(withAlpha(0xffffffff, 0.55f)));
    if (s) c->drawRect(r.makeInset(0.5f, 0.5f), lineP(0xffffffff, 1.2f));  // the selection light
    else c->drawRect(r.makeInset(0.5f, 0.5f), lineP(withAlpha(0xff000000, 0.5f)));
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
        SkPaint sp = lineP(s ? 0xff101014 : 0xffffffff, 1.5f);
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
    if (mask != 0xFFF && !pr::inScale(n.p, fR->root, mask))  // out of the key: a mark at the start
      c->drawCircle(r.left() + 3.5f, r.centerY(), 2.2f, fillP(th.rec));
    if (r.width() > 30 && rowH >= 10)
      textAt(c, x, pr::noteName(n.p), r.left() + (mask != 0xFFF && !pr::inScale(n.p, fR->root, mask) ? 8 : 3), r.bottom() - 2, std::min(10.f, rowH - 2),
             withAlpha(s ? 0xff101014 : 0xffffffff, 0.85f));
  }
  // the quantize preview: where each note lands (dashed; orange = moves earlier, blue = later)
  if (!fR->ghost.empty() && fR->ghost.size() == N.size()) {
    const float iv[] = {3, 2};
    for (size_t i = 0; i < N.size(); ++i) {
      const pr::Note& g = fR->ghost[i];
      if (std::fabs(g.s - N[i].s) < 1e-6 && std::fabs(g.l - N[i].l) < 1e-6) continue;
      SkPaint p = lineP(g.s < N[i].s ? 0xffff9f43 : 0xff4cc9f0, 1.2f);
      p.setPathEffect(SkDashPathEffect::Make(iv, 0));
      c->drawRect(noteRect(g).makeInset(0.5f, 0.5f), p);
    }
  }
  c->restore();
  if (pic) {
    drawClipTop(c, x);
    if (fR->velLane) drawVel(c, x);
    drawClipKeys(c, x, gb);  // after the lane: the Velocity toggle sits over its label
    return;
  }
  // ruler
  c->drawRect(SkRect::MakeLTRB(KEYW, 0, W, RUL0), fillP(th.panel));
  {
    double step = 4;
    while (step * ppb < 44) step *= 2;
    for (double g = std::floor((b0 + songOff) / step) * step; g <= b1 + songOff; g += step) {
      float gx = xOf(g - songOff);
      if (gx < KEYW) continue;
      c->drawLine(gx + 0.5f, RUL0 - 6, gx + 0.5f, RUL0, lineP(th.mut));
      textAt(c, x, std::to_string((int)std::floor(g / 4) + 1), gx + 3, RUL0 - 5, 10, th.lab);
    }
    // the clip's ends
    c->drawRect(SkRect::MakeLTRB(std::max(KEYW, cx0), RUL0 - 3, std::min(W, cx1), RUL0), fillP(withAlpha(fR->color, 0.8f)));
  }
  drawChords(c, x);
  c->drawLine(KEYW, RUL - 0.5f, W, RUL - 0.5f, lineP(th.line));
  drawKeys(c, x, gb);
  if (fR->velLane) drawVel(c, x);
}

void PrCanvas::drawKeys(SkCanvas* c, const Ctx& x, float gb) {
  const Theme& th = x.th;
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, RUL, KEYW, gb));
  int pTop = pitchAt(RUL), pBot = pitchAt(gb - 1);
  std::vector<int> held = fR->heldPitches();
  for (int p = pBot; p <= pTop; ++p) {
    float y = yOf(p);
    bool blk = isBlack(p), down = p == pressedKey || std::find(held.begin(), held.end(), p) != held.end();
    SkColor k = blk ? 0xff1b1c22 : 0xffe4e6ee;
    if (down) k = th.accent;
    c->drawRect(SkRect::MakeLTRB(0, y, blk ? KEYW * 0.62f : KEYW, y + rowH), fillP(k));
    c->drawLine(0, y + rowH - 0.5f, KEYW, y + rowH - 0.5f, lineP(0xff8a8d99, 0.5f));
    if (p % 12 == 0 && rowH >= 8) textAt(c, x, pr::noteName(p), KEYW - 24, y + rowH - 2, std::min(10.f, rowH - 1), 0xff30323a);
  }
  c->restore();
  c->drawRect(SkRect::MakeLTRB(0, 0, KEYW, RUL), fillP(th.panel));
  textAt(c, x, "Chords", 6, RUL - 5, 10, th.mut);
  c->drawLine(KEYW - 0.5f, 0, KEYW - 0.5f, bounds().height(), lineP(th.line));
}

void PrCanvas::drawChords(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float W = bounds().width();
  c->drawRect(SkRect::MakeLTRB(KEYW, RUL0, W, RUL), fillP(mix(th.panel, 0xff000000, 0.25f)));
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

void PrCanvas::drawVel(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float top = gridBottom(), W = bounds().width();
  c->drawRect(SkRect::MakeLTRB(0, top, W, bounds().height()), fillP(th.panel));
  c->drawLine(0, top + 0.5f, W, top + 0.5f, lineP(th.line));
  textAt(c, x, "Velocity", 6, top + 14, 10, th.mut);
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, top + 1, W, bounds().height()));
  const float h = velH - 10;
  const auto& N = fR->notes;
  for (size_t i = 0; i < N.size(); ++i) {
    float nx = xOf(N[i].s);
    if (nx < KEYW - 4 || nx > W) continue;
    bool s = i < fR->sel.size() && fR->sel[i];
    float vy = top + 5 + h * float(1 - N[i].v);
    SkColor col = s ? 0xffffffff : N[i].m ? 0xff6b6e78 : fR->color;
    c->drawLine(nx + 0.5f, top + velH - 4, nx + 0.5f, vy, lineP(col, 1.5f));
    c->drawCircle(nx + 0.5f, vy, 2.8f, fillP(col));
  }
  c->restore();
}

void PrCanvas::paintOver(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());
  if (fG == G::Box && !fBox.isEmpty()) {
    c->drawRect(fBox, fillP(withAlpha(x.th.accent, 0.12f)));
    c->drawRect(fBox.makeInset(0.5f, 0.5f), lineP(withAlpha(x.th.accent, 0.85f)));
  }
  if (fR->inClip) {  // the frame in the clip's colour (the page's #pr.pic::before), from the clip's start
    SkPaint fp = lineP(fR->color, 1.5f);
    fp.setAntiAlias(true);
    c->drawRoundRect(SkRect::MakeLTRB(KEYW + 0.75f, 0.75f, bounds().width() - 0.75f, bounds().height() - 0.75f), 6, 6, fp);
  }
}

bool PrCanvas::scroll(const ScrollEvent& e, SkPoint p) {
  if (e.mods & (kPrimary | kCtrl)) {  // zoom around the pointer (Shift = rows taller / shorter)
    if (e.mods & kShift) {
      float f = std::exp(-e.dy * 0.01f);
      int pc = pitchAt(p.y());
      float rel = p.y() - yOf(pc);
      rowH = std::clamp(rowH * f, 5.f, 30.f);
      y0 = std::max(0.f, y0 + (yOf(pc) + rel - p.y()));
    } else {
      double b = beatAt(std::max(KEYW, p.x()));
      ppb = std::clamp(ppb * std::exp(-e.dy * 0.01), 2.0, 1200.0);
      x0 = b - (std::max(KEYW, p.x()) - KEYW) / ppb;
    }
  } else {
    float dx = e.dx, dy = e.dy;
    if (e.mods & kShift && dx == 0) { dx = dy; dy = 0; }
    x0 -= dx / ppb;
    y0 = std::clamp(y0 - dy, 0.f, std::max(0.f, rows() * rowH - (gridBottom() - RUL)));
  }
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
    // in clip: Fold over the keys, Velocity under them
    if (R->inClip && p.x() < KEYW && e.button == 0) {
      const float gb = gridBottom(), vy = R->velLane ? gb : gb - 16;
      if (p.y() < RUL) { R->setFold(!R->fold); return true; }
      if (p.y() >= vy && p.y() < vy + 16) { R->velLane = !R->velLane; R->refreshBar(); needFit = R->fold; invalidate(); return true; }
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
    if (R->velLane && p.y() >= gridBottom()) {
      fG = G::VelLane;
      pointer({PointerEvent::Move, e.x, e.y, e.button, e.clicks, e.mods}, p);
      return true;
    }
    int hit = noteAt(p);
    if (fRight) {  // right-click: the notes menu (on release, so a right-drag can draw a box)
      if (hit >= 0 && !S[hit]) R->selectIdx({hit}, e.mods & kShift);
      fIdx = hit;
      fG = hit >= 0 ? G::None : G::Box;
      fBox = SkRect::MakeEmpty();
      return true;
    }
    using T = PianoRoll::Tool;
    T tool = R->tool;
    if (tool == T::Hand || e.button == 2) { fG = G::Pan; return true; }
    if (tool == T::Erase) { fG = G::Erase; if (hit >= 0) { pr::erase(N, {hit}); S.assign(N.size(), 0); invalidate(); fMoved = true; } return true; }
    if (tool == T::Mute) {
      if (hit >= 0) { N[hit].m = !N[hit].m; R->commit(N[hit].m ? "Mute note" : "Unmute note"); }
      return true;
    }
    if (tool == T::Slice) {
      if (hit < 0) return true;
      double at = (e.mods & kAlt) ? fB0 : R->snapB(fB0, false);
      std::vector<int> which;
      if (e.mods & kShift) { for (size_t i = 0; i < N.size(); ++i) which.push_back((int)i); }
      else which = S[hit] ? R->selected() : std::vector<int>{hit};
      size_t before = N.size();
      int cut = pr::slice(N, which, at);
      if (cut) {
        S.assign(N.size(), 0);
        if (R->sliceSelect) for (size_t i = before; i < N.size(); ++i) S[i] = 1;
        R->commit("Slice notes");
      }
      return true;
    }
    if (tool == T::Velocity) {
      if (hit < 0) return true;
      if (!S[hit]) R->selectIdx({hit}, false);
      fBase = N;
      fG = (e.mods & kAlt) ? G::Press : (e.mods & kShift) ? G::Slide : G::Vel;
      if (fG == G::Press) { fIdx = hit; fPress = R->pressureOf(hit); fPressT = -1; pointer({PointerEvent::Move, e.x, e.y, e.button, e.clicks, e.mods}, p); }
      return true;
    }
    if (hit >= 0) {
      SkRect r = noteRect(N[hit]);
      if (e.mods & (kShift | kPrimary)) { S[hit] = !S[hit]; invalidate(); if (!S[hit]) return true; }
      else if (!S[hit]) R->selectIdx({hit}, false);
      fSel0 = S;
      fIdx = hit;
      fCopy = e.mods & kAlt;
      const float edge = std::min(6.f, r.width() / 3);
      fG = p.x() > r.right() - edge ? G::ResizeR : (p.x() < r.left() + edge && r.width() > 12) ? G::ResizeL : G::Move;
      if (R->noteSound && fG == G::Move) { R->preview(N[hit].p, (float)N[hit].v, true); fLastPitch = N[hit].p; }
      return true;
    }
    // empty grid
    if (tool == T::Draw || (tool == T::Select && e.clicks >= 2)) {
      pr::Note n;
      n.s = std::max(0.0, std::floor(fB0 / R->snapStep()) * R->snapStep());
      if (free || R->snap <= 0) n.s = std::max(0.0, fB0);
      n.l = R->drawLen > 0 ? R->drawLen : R->drawLen < 0 ? R->snapStep() : R->lastLen;
      n.p = fPitch0;
      n.v = 0.8;
      unsigned mask = R->scale > 0 ? pr::scales()[R->scale].mask : 0xFFF;
      if (R->scaleLock && R->scale > 0) n.p = pr::snapToScale(n.p, R->root, mask);
      N.push_back(n);
      S.assign(N.size(), 0);
      S.back() = 1;
      fIdx = (int)N.size() - 1;
      fBase = N;
      fG = G::Draw;
      if (R->noteSound) { R->preview(n.p, 0.8f, true); fLastPitch = n.p; }
      invalidate();
      return true;
    }
    if (tool == T::Paint) {
      fG = G::Paint;
      fPaintEnd = -1;
      pointer({PointerEvent::Move, e.x, e.y, e.button, e.clicks, e.mods}, p);
      return true;
    }
    // Select: a box
    fG = G::Box;
    fBox = SkRect::MakeEmpty();
    if (!(e.mods & (kShift | kPrimary))) R->selectIdx({}, false);
    fSel0 = S;
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fG == G::None) return false;
    const float dxp = p.x() - fP0.x(), dyp = p.y() - fP0.y();
    if (!fMoved && std::fabs(dxp) < 3 && std::fabs(dyp) < 3 && fG != G::VelLane && fG != G::Paint && fG != G::Erase && fG != G::Press) return true;
    fMoved = true;
    const double db = (p.x() - fP0.x()) / ppb;
    switch (fG) {
      case G::Pan:
        x0 -= (p.x() - fP0.x()) / ppb;
        y0 = std::clamp(y0 - (p.y() - fP0.y()), 0.f, std::max(0.f, rows() * rowH - (gridBottom() - RUL)));
        fP0 = p;
        invalidate();
        fR->pushToArrange();
        break;
      case G::Key: {
        int k = pitchAt(p.y());
        if (k != fLastPitch) { R->preview(fLastPitch, 0, false); R->preview(k, 0.8f, true); fLastPitch = k; pressedKey = k; invalidate(); }
        break;
      }
      case G::Move: {
        const pr::Note& a = fBase[fIdx];
        double ns = a.s + db;
        double d = (e.mods & kShift || R->snap <= 0) ? db : R->snapB(ns, false) - a.s;
        int dp = pitchAt(p.y()) - fPitch0;
        // keep every note inside 0..127 and at or after the clip's beat 0
        double lo = 1e9;
        int pmin = 127, pmax = 0;
        for (size_t i = 0; i < fBase.size(); ++i) if (fSel0[i]) { lo = std::min(lo, fBase[i].s); pmin = std::min(pmin, fBase[i].p); pmax = std::max(pmax, fBase[i].p); }
        d = std::max(d, -lo);
        dp = std::clamp(dp, -pmin, 127 - pmax);
        N = fBase;
        S = fSel0;
        if (fCopy) {  // Alt: the originals stay, copies move
          for (size_t i = 0; i < fBase.size(); ++i) if (fSel0[i]) { pr::Note c = fBase[i]; c.qo = c.ql = 0; c.raw = fm::Value(); N.push_back(c); S[i] = 0; S.push_back(1); }
          for (size_t i = fBase.size(); i < N.size(); ++i) { N[i].s += d; N[i].p += dp; }
        } else {
          for (size_t i = 0; i < N.size(); ++i) if (S[i]) { N[i].s += d; N[i].p += dp; }
        }
        int np = fBase[fIdx].p + dp;
        if (R->noteSound && np != fLastPitch) { R->preview(fLastPitch, 0, false); R->preview(np, (float)fBase[fIdx].v, true); fLastPitch = np; }
        invalidate();
        break;
      }
      case G::ResizeR:
      case G::ResizeL: {
        N = fBase;
        for (size_t i = 0; i < N.size(); ++i) {
          if (!fSel0[i]) continue;
          pr::Note& n = N[i];
          if (fG == G::ResizeR) {
            double e2 = n.s + n.l + db;
            if (!(e.mods & kShift) && R->snap > 0) e2 = std::round(e2 / R->snap) * R->snap;
            n.l = std::max(1 / 64.0, e2 - n.s);
          } else {
            double end = n.s + n.l, s2 = n.s + db;
            if (!(e.mods & kShift) && R->snap > 0) s2 = std::round(s2 / R->snap) * R->snap;
            s2 = std::clamp(s2, 0.0, end - 1 / 64.0);
            n.s = s2;
            n.l = end - s2;
          }
        }
        invalidate();
        break;
      }
      case G::Draw: {
        N = fBase;
        pr::Note& n = N[fIdx];
        double e2 = beatAt(p.x());
        if (!free && R->snap > 0) e2 = std::ceil(e2 / R->snap - 1e-9) * R->snap;
        n.l = std::max(free || R->snap <= 0 ? 1 / 64.0 : R->snap, e2 - n.s);
        invalidate();
        break;
      }
      case G::Paint: {
        double st = R->snapStep(), b = std::floor(beatAt(p.x()) / st) * st;
        if (b < 0 || b < fPaintEnd - 1e-9) break;
        int pp = pitchAt(p.y());
        bool taken = false;
        for (auto& n : N) if (n.p == pp && n.s < b + st - 1e-9 && n.s + n.l > b + 1e-9) taken = true;
        if (taken) break;
        pr::Note n; n.s = b; n.l = st; n.p = pp; n.v = 0.8;
        N.push_back(n);
        S.push_back(1);
        fPaintEnd = b + st;
        if (R->noteSound) { R->preview(pp, 0.8f, true); R->preview(pp, 0, false); }
        invalidate();
        break;
      }
      case G::Erase: {
        int h = noteAt(p);
        if (h >= 0) { pr::erase(N, {h}); S.assign(N.size(), 0); invalidate(); }
        break;
      }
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
        // the note nearest the pointer (selected ones first) takes the height
        float top = gridBottom() + 5, h = velH - 10;
        double v = std::clamp(1.0 - (p.y() - top) / h, 0.05, 1.0);
        int best = -1;
        float bd = 8;
        bool anySel = R->selCount() > 0;
        for (size_t i = 0; i < N.size(); ++i) {
          if (anySel && !S[i]) continue;
          float d = std::fabs(xOf(N[i].s) - p.x());
          if (d < bd) { bd = d; best = (int)i; }
        }
        if (best >= 0) { N[best].v = v; for (size_t i = 0; i < N.size(); ++i) if (S[i] && std::fabs(N[i].s - N[best].s) < 1e-6) N[i].v = v; invalidate(); }
        break;
      }
      case G::Box: {
        fBox = SkRect::MakeLTRB(std::min(fP0.x(), p.x()), std::min(fP0.y(), p.y()), std::max(fP0.x(), p.x()), std::max(fP0.y(), p.y()));
        S = fSel0;
        for (size_t i = 0; i < N.size(); ++i) if (SkRect::Intersects(noteRect(N[i]), fBox)) S[i] = 1;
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
    if (fLastPitch >= 0 && (g == G::Key || g == G::Move || g == G::Draw)) R->preview(fLastPitch, 0, false);
    fLastPitch = -1;
    if (g == G::Key) { pressedKey = -1; invalidate(); return true; }
    if (fRight && !fMoved) { R->notesMenu({winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
    switch (g) {
      case G::Move:
        if (fMoved) R->commit(fCopy ? "Copy notes" : "Move notes");
        else if (!(e.mods & (kShift | kPrimary)) && fIdx >= 0) R->selectIdx({fIdx}, false);
        break;
      case G::ResizeR:
      case G::ResizeL:
        if (fMoved) { if (fIdx >= 0) R->lastLen = N[fIdx].l; R->commit("Note length"); }
        break;
      case G::Draw:
        if (fIdx >= 0 && fIdx < (int)N.size()) R->lastLen = N[fIdx].l;
        R->commit("Draw note");
        break;
      case G::Paint:
        if (N.size() != fBase.size()) R->commit("Paint notes");
        break;
      case G::Erase:
        if (N.size() != fBase.size()) R->commit("Erase notes");
        break;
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
    return true;
  }
  return false;
}

}  // namespace fn::ui
