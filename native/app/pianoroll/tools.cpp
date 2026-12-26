// Fortuan Native (task NTE): the note editor's tools as in the old web app (its tasks PRT and PQZ): every tool's own
// right-click settings (PianoRoll::opts), the Slice line that cuts each note where it crosses, Zoom, Listen, chord stamps,
// nudging, the notes menu, and the Timing / Length / Shape commands. Gestures live in PrCanvas::pointer (piano_roll.cpp).
#include <algorithm>
#include <cmath>
#include <random>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "pianoroll/glide.h"
#include "pianoroll/piano_roll.h"
#include "rest/clip_menu.h"

namespace fn::ui {

namespace {
const std::vector<std::pair<const char*, double>>& snaps() {
  static const std::vector<std::pair<const char*, double>> s = {{"Off", 0}, {"1 bar", 4}, {"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}, {"1/64", 1 / 16.0}, {"1/4 T", 2 / 3.0}, {"1/8 T", 1 / 3.0}, {"1/16 T", 1 / 6.0}, {"1/32 T", 1 / 12.0}};
  return s;
}
const std::vector<std::pair<const char*, double>> kSteps = {{"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}, {"1/8 T", 1 / 3.0}, {"1/16 T", 1 / 6.0}};
MenuItem head(const std::string& l) { MenuItem m; m.label = l; m.head = true; return m; }
MenuItem act(const std::string& l, std::function<void()> f, const std::string& key = "", bool dis = false) {
  MenuItem m; m.label = l; m.run = std::move(f); m.shortcut = key; m.disabled = dis; return m;
}
MenuItem tickItem(const std::string& l, bool on, std::function<void()> f) {
  MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); return m;
}
MenuItem group(const std::string& l, std::vector<MenuItem> kids, bool dis = false) {
  MenuItem m; m.label = l; m.kids = std::move(kids); m.disabled = dis; return m;
}
MenuItem chips(const std::string& l, std::vector<MenuItem> kids) {  // a row of small choices (the label is not drawn)
  MenuItem m; m.label = l; m.chips = true; m.kids = std::move(kids); return m;
}
bool same(double a, double b) { return std::fabs(a - b) < 1e-6; }
}  // namespace

// =====================================================================================================================
// commands
void PianoRoll::setSnap(double v) {
  snap = v;
  smart = false;
  if (v > 0) lastLen = v;  // new notes start as long as the grid just picked
  refreshBar();
  fCanvas->invalidate();
}

std::vector<MenuItem> PianoRoll::snapItems() {
  std::vector<MenuItem> it;
  it.push_back(tickItem("Smart (follows the zoom and the notes)", smart, [this] { setSmart(true); }));
  for (auto [l, v] : snaps()) it.push_back(tickItem(l, !smart && same(snap, v), [this, v = v] { setSnap(v); }));
  it.push_back({"-"});
  it.push_back(hitsItem());
  return it;
}

std::vector<MenuItem> PianoRoll::stampItems() {
  std::vector<MenuItem> it;
  const auto& n = pr::stampNames();
  for (int i = 0; i < (int)n.size(); ++i) it.push_back(tickItem(n[i], opts.stamp == i, [this, i] { opts.stamp = i; refreshBar(); }));
  return it;
}

void PianoRoll::hear(const std::vector<int>& ps, float vel, bool always) {
  if (ps == fHear) return;
  for (int p : fHear) preview(p, 0, false);
  fHear.clear();
  if (!noteSound && !always) return;
  for (int p : ps) if (fHear.size() < 8) fHear.push_back(p);
  for (int p : fHear) preview(p, vel * (fHear.size() > 1 ? 0.7f : 1.f), true);
}

double PianoRoll::fineStep() const {
  const double bps = (fS->song() ? std::max(1.0, fS->song()->tempo.bpmAt(clipStart)) : 120.0) / 60.0;
  switch (opts.nudgeFine) {
    case 0: return 0.001 * bps;
    case 1: return 0.005 * bps;
    case 2: return 0.010 * bps;
    case 3: return 1 / 16.0;   // a 1/64 note
    default: return 1 / 32.0;  // a 1/128 note
  }
}

void PianoRoll::nudgeNotes(pr::Nudge how, int dir, bool fine) {
  std::vector<int> s = selected();
  if (s.empty()) for (int i = 0; i < (int)notes.size(); ++i) s.push_back(i);
  if (s.empty()) return;
  pr::nudgeBy(notes, s, how, dir, fine ? fineStep() : snapStep(), snapStep());
  commit(how == pr::Nudge::Length ? "Note length" : "Move notes");
}

void PianoRoll::noteFx(pr::Fx how, bool say) {
  static const char* kDone[] = {"Quantize 50%", "Quantize ends", "Humanize", "Humanize more", "Legato", "Chop", "Glue", "Half length", "Double length",
                                "Strum", "Flip", "Reverse", "Octave up", "Octave down"};
  if (notes.empty()) return;
  const bool some = selCount() > 0;
  pr::eachPart(notes, sel, [&](std::vector<pr::Note>& ns, std::vector<char>& s) { pr::noteFx(ns, s, how, snapStep()); });
  if (how == pr::Fx::Flip && scaleLock && scale > 0 && !drums())
    for (size_t i = 0; i < notes.size(); ++i) if (!some || sel[i]) notes[i].p = pr::lockPitch(notes[i].p, root, pr::scales()[(size_t)scale].mask);
  ghost.clear();
  commit(kDone[(int)how]);
  if (say && window()) window()->notify(std::string(kDone[(int)how]) + (some ? " applied to the selected notes." : " applied to all notes."), 1);
}

void PianoRoll::quantizeTo(int g, char mod) {
  const int g0 = q.g, src0 = q.src;
  const char m0 = q.mod;
  q.g = g; q.mod = mod; q.src = 0;
  quantize();
  q.g = g0; q.mod = m0; q.src = src0;
  settingsChanged();
}

void PianoRoll::selectSamePitch() {
  bool on[128] = {};
  for (int i : selected()) on[std::clamp(notes[i].p, 0, 127)] = true;
  std::vector<int> ix;
  for (int i = 0; i < (int)notes.size(); ++i) if (on[std::clamp(notes[i].p, 0, 127)]) ix.push_back(i);
  selectIdx(ix, false);
}

// =====================================================================================================================
// menus
std::vector<MenuItem> PianoRoll::nudgeItems() {
  using N = pr::Nudge;
  std::vector<MenuItem> it = {
      act("Later (one grid step)", [this] { nudgeNotes(N::Move, 1, false); }, "→"),
      act("Earlier (one grid step)", [this] { nudgeNotes(N::Move, -1, false); }, "←"),
      act("Later, fine", [this] { nudgeFine(1); }, "=note.rightFine|⌥→"),
      act("Earlier, fine", [this] { nudgeFine(-1); }, "=note.leftFine|⌥←"),
      act("To the next grid line", [this] { nudgeToGrid(1); }, "=note.right|⌘→"),
      act("To the previous grid line", [this] { nudgeToGrid(-1); }, "=note.left|⌘←"),
      act("Longer", [this] { lengthStep(1); }, "=note.longer|⇧→"),
      act("Shorter", [this] { lengthStep(-1); }, "=note.shorter|⇧←"),
  };
  std::vector<MenuItem> f;
  const char* n[] = {"1 ms", "5 ms", "10 ms", "1/64", "1/128"};
  for (int i = 0; i < 5; ++i) {
    f.push_back(tickItem(n[i], opts.nudgeFine == i, [this, i] { opts.nudgeFine = i; settingsChanged(); }));
    f.back().keep = true;
  }
  it.push_back(head("Fine step"));
  it.push_back(chips("Fine step", f));
  return it;
}

void PianoRoll::notesMenu(SkPoint at) {  // the old app's entries in its order (pqzMenu), then what this app added
  const int ns = selCount(), n = ns ? ns : (int)notes.size();  // nothing selected = every note
  std::vector<MenuItem> items;
  if (!n) {
    items = {head("Piano roll"), act("Quantize settings…", [this] { openQuantize(); }, "=note.quantizeWindow"), {"-"}, act("Paste", [this] { paste(); }, "=edit.paste", fClip.empty())};
    openMenu(*window(), items, at);
    return;
  }
  auto all = [this](auto f) { return [this, f] { if (!selCount()) selectAll(); f(); }; };  // commands that need a selection
  items.push_back(head(ns ? std::to_string(ns) + " selected note" + (ns == 1 ? "" : "s") : "All " + std::to_string(n) + " notes (none selected)"));
  items.push_back(act("Quantize (" + pr::gridName(q, snapStep()) + ")", [this] { quantize(); }, "=note.quantize"));
  {
    std::vector<MenuItem> k;
    for (auto [l, g, m] : std::vector<std::tuple<const char*, int, char>>{{"1/4", 4, 's'}, {"1/8", 8, 's'}, {"1/16", 16, 's'}, {"1/32", 32, 's'}, {"1/8T", 8, 't'}, {"1/16T", 16, 't'}})
      k.push_back(act(l, [this, g = g, m = m] { quantizeTo(g, m); }));
    items.push_back(chips("Quantize now to", k));
  }
  items.push_back(act("Quantize settings…", [this] { openQuantize(); }, "=note.quantizeWindow"));
  bool played = false, muted = true;
  for (int i = 0; i < (int)notes.size(); ++i) {
    if (ns && !sel[i]) continue;
    played |= notes[i].qo != 0 || notes[i].ql != 0;
    muted &= notes[i].m;
  }
  items.push_back(act("Back to played timing", [this] { backToPlayed(); }, "", !played));
  items.push_back({"-"});
  {
    std::vector<MenuItem> set;
    for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"32", 0.25}, {"64", 0.5}, {"96", 0.75}, {"127", 1}}) set.push_back(act(l, [this, v = v] { velocity(pr::Vel::Set, v); }));
    items.push_back(group("Velocity", {
        act("Louder", [this] { velocity(pr::Vel::Louder); }), act("Softer", [this] { velocity(pr::Vel::Softer); }), head("Set to"), chips("Set to", set),
        act("Even out", [this] { velocity(pr::Vel::Even); }, "", n < 2), act("Fade in", [this] { velocity(pr::Vel::FadeIn); }, "", n < 2),
        act("Fade out", [this] { velocity(pr::Vel::FadeOut); }, "", n < 2), act("A little random", [this] { velocity(pr::Vel::Random); }), act("Type a number...", [this] { openTypeVelocity(); }, "=note.typeVelocity")}));
  }
  items.push_back(group("Length", {
      act("One grid step", [this] { length(pr::Len::Grid); }), act("Half", [this] { noteFx(pr::Fx::Half); }), act("Double", [this] { noteFx(pr::Fx::Double); }),
      act("Legato", [this] { noteFx(pr::Fx::Legato); }), act("Quantize ends", [this] { quantizeEnds(); }), {"-"},
      act("Chop into grid steps", [this] { noteFx(pr::Fx::Chop); }), act("Glue touching notes", [this] { noteFx(pr::Fx::Glue); })}));
  items.push_back(group("Nudge", nudgeItems()));
  {
    std::vector<MenuItem> k;
    for (auto [l, d, key] : std::vector<std::tuple<const char*, int, const char*>>{{"Semitone up", 1, "=note.up|↑"}, {"Semitone down", -1, "=note.down|↓"}, {"Octave up", 12, "=note.octUp|⇧↑"}, {"Octave down", -12, "=note.octDown|⇧↓"}})
      k.push_back(act(l, all([this, d = d] { transposeSel(d); }), key));
    items.push_back(group("Transpose", k));
  }
  items.push_back(group("Select", {
      act("All notes", [this] { selectAll(); }, "=edit.selectAll"), act("Same pitch", all([this] { selectSamePitch(); })),
      act("Invert", [this] { sel.resize(notes.size(), 0); for (auto& s : sel) s = !s; fCanvas->invalidate(); }), act("None", [this] { selectAll(false); }, "Esc")}));
  items.push_back({"-"});
  {  // the old menu's icon row, with the clip menu's pictures
    auto cell = [&](rest::MenuIcon k, const char* l, const char* tip, std::function<void()> f) {
      MenuItem m = act(l, all(std::move(f)));
      m.icon = rest::menuIcon(k);
      m.tip = tip;
      return m;
    };
    MenuItem row;
    row.label = "Duplicate | Mute | Delete";  // the row's name, not drawn
    row.icons = true;
    row.kids = {cell(rest::MenuIcon::Duplicate, "Duplicate", "Duplicate", [this] { duplicateSel(); }),
                cell(rest::MenuIcon::Mute, muted ? "Unmute" : "Mute", "Mute or unmute", [this] { muteSel(); }),
                cell(rest::MenuIcon::Delete, "Delete", "Delete (⌫)", [this] { deleteSel(); })};
    row.kids[0].shortcut = "=note.duplicate";
    row.kids[1].shortcut = "=note.mute";
    row.kids[1].checked = muted;
    row.kids[2].danger = true;
    items.push_back(std::move(row));
  }
  items.push_back({"-"});
  items.push_back(group("Timing", {
      act("Quantize 50% (halfway to the grid)", [this] { noteFx(pr::Fx::Half50); }), act("Humanize", [this] { noteFx(pr::Fx::Humanize); }),
      act("Humanize more", [this] { noteFx(pr::Fx::HumanizeMore); })}));
  {
    std::vector<MenuItem> k = {act("Strum", [this] { noteFx(pr::Fx::Strum); }), act("Flip upside down", [this] { noteFx(pr::Fx::Flip); }), act("Reverse", [this] { noteFx(pr::Fx::Reverse); }), {"-"}};
    for (MenuItem& m : moveItems()) k.push_back(std::move(m));
    items.push_back(group("Shape", k));
  }
  {
    std::vector<MenuItem> k;
    for (auto [l, d] : std::vector<std::pair<const char*, double>>{{"Slide up a semitone", 1}, {"Slide up a whole tone", 2}, {"Slide down a semitone", -1}, {"Slide down a whole tone", -2}})
      k.push_back(act(l, [this, d = d] { setSlide(selected(), d); commit("Note slide"); }));
    for (auto [l, a, z] : std::vector<std::tuple<const char*, double, double>>{{"Pad slide that rises", .5, 1}, {"Pad slide that falls", .5, 0}, {"Pad slide back to the middle", .5, .5}})
      k.push_back(act(l, [this, a = a, z = z] { for (int i : selected()) pr::setPad(notes[(size_t)i], {{0, a}, {1, z}}); commit("Pad slide"); }));
    k.push_back(act("Clear slide and pressure", [this] { clearExpr(selected()); commit("Clear slide and pressure"); }));
    k.push_back(act("Join the notes with slides", [this] { if (!joinSel() && window()) window()->notify("Select notes of different pitches, one after the other.", 0); }, "", ns < 2));
    k.push_back(head("Double-click a note to add a point to its slide"));
    k.push_back(head("Shift-drag a note with the Velocity tool to draw its slide"));
    items.push_back(group("Slide and pressure", k, !ns));
  }
  items.push_back(act("Fit to the chord lane", [this] { fitToLane(); }, "", lane.empty()));
  items.push_back(act("Copy", [this] { copySel(false); }, "=edit.copy", !ns));
  items.push_back(act("Cut", [this] { copySel(true); }, "=edit.cut", !ns));
  items.push_back(act("Paste", [this] { paste(); }, "=edit.paste", fClip.empty()));
  items.push_back({"-"});
  items.push_back(act("Export this clip as a MIDI file", [this] { exportMidi(false); }));
  items.push_back(act("Export the song as a MIDI file", [this] { exportMidi(true); }, "=project.exportMidi"));
  for (MenuItem& m : items)  // these lists start with their name, as before
    if (!m.chips && !m.icons && !m.kids.empty()) m.kids.insert(m.kids.begin(), head(m.label));
  openMenu(*window(), items, at);
}

void PianoRoll::toolMenu(Tool t, SkPoint at) {
  setTool(t);
  std::vector<MenuItem> items;
  ToolOpts& o = opts;
  // a row that sets a value / flips a switch, remembered with the note editor's settings
  auto pick = [&](std::vector<MenuItem>& to, const std::string& l, auto& field, auto value) {
    to.push_back(tickItem(l, same((double)field, (double)value), [this, f = &field, value] { *f = value; settingsChanged(); }));
  };
  auto flip = [&](const std::string& l, bool& field) { items.push_back(tickItem(l, field, [this, f = &field] { *f = !*f; settingsChanged(); })); };
  auto fits = [&] {
    items.push_back({"-"});
    items.push_back(act("Show the whole clip", [this] { fCanvas->fitNotes(false); }));
    items.push_back(act("Show the selected notes", [this] { fCanvas->fitNotes(true); }, "", !selCount()));
  };
  switch (t) {
    case Tool::Slice: {
      items.push_back(head("Slice"));
      pick(items, "Precise: exactly where the line crosses each note", o.sliceGrid, false);
      pick(items, "Cut to grid: the nearest grid line inside the note", o.sliceGrid, true);
      std::vector<MenuItem> g;
      pick(g, "Follow Snap", o.sliceStep, 0.0);
      for (auto [l, v] : kSteps) pick(g, l, o.sliceStep, v);
      items.push_back(group("Grid for cuts", g));
      flip("Straight up and down", o.sliceUpright);
      items.push_back({"-"});
      items.push_back(head("After cutting, select"));
      pick(items, "Nothing new", o.sliceSel, 0);
      pick(items, "The right-hand pieces", o.sliceSel, 1);
      pick(items, "Both pieces", o.sliceSel, 2);
      items.push_back(head("Alt while cutting switches Precise and grid for that cut"));
      break;
    }
    case Tool::Draw: {
      items.push_back(head("New note length"));
      pick(items, "Last used", drawLen, 0.0);
      pick(items, "Grid step", drawLen, -1.0);
      for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"1/16", 0.25}, {"1/8", 0.5}, {"1/4", 1}, {"1/2", 2}, {"1 bar", 4}}) pick(items, l, drawLen, v);
      items.push_back({"-"});
      items.push_back(head("Velocity"));
      pick(items, "Last used", o.velFixed, false);
      std::vector<MenuItem> f;
      for (int v : {64, 96, 100, 127})
        f.push_back(tickItem(std::to_string(v), o.velFixed && same(std::round(o.vel * 127), v), [this, v] { opts.velFixed = true; opts.vel = v / 127.0; settingsChanged(); }));
      MenuItem fx = group("Fixed", f);
      fx.check = true;
      fx.checked = o.velFixed;
      items.push_back(fx);
      flip("Humanize velocity (each new note ±10%)", o.humanize);
      items.push_back({"-"});
      flip("Hear notes while drawing (also for Paint)", o.hear);
      break;
    }
    case Tool::Paint:
      items.push_back(head("Paint: one note per"));
      pick(items, "Grid step (Snap)", o.paintStep, 0.0);
      for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"1/32", 0.125}, {"1/16", 0.25}, {"1/8", 0.5}, {"1/4", 1}, {"1/8 T", 1 / 3.0}}) pick(items, l, o.paintStep, v);
      items.push_back({"-"});
      flip("Follow the mouse up and down", o.paintFollow);
      flip("Replace what is under the brush", o.paintReplace);
      break;
    case Tool::Erase:
      items.push_back(head("Erase"));
      pick(items, "Any note", o.erase, 0);
      pick(items, "Only one row (the pitch you start on)", o.erase, 1);
      pick(items, "Only selected notes", o.erase, 2);
      pick(items, "Only muted notes", o.erase, 3);
      items.push_back({"-"});
      items.push_back(act("Delete the selected notes", [this] { deleteSel(); }, "⌫", !selCount()));
      break;
    case Tool::Mute:
      items.push_back(head("Mute"));
      pick(items, "Switch", o.mute, 0);
      pick(items, "Mute only", o.mute, 1);
      pick(items, "Unmute only", o.mute, 2);
      items.push_back({"-"});
      flip("Whole chord", o.muteChord);
      items.push_back(act("Mute / unmute the selection", [this] { muteSel(); }, "=note.mute", !selCount()));
      break;
    case Tool::Select:
      items.push_back(head("Select"));
      pick(items, "Notes the box touches", o.selectInside, false);
      pick(items, "Only notes fully inside the box", o.selectInside, true);
      items.push_back({"-"});
      flip("Whole height (every pitch in the box's time)", o.selectTall);
      items.push_back(act("Select all", [this] { selectAll(); }, "=edit.selectAll"));
      items.push_back(act("Invert selection", [this] { sel.resize(notes.size(), 0); for (auto& s : sel) s = !s; fCanvas->invalidate(); }));
      items.push_back({"-"});
      for (MenuItem& m : pickItems()) items.push_back(std::move(m));
      break;
    case Tool::Hand:
      items.push_back(head("Hand: drag direction"));
      pick(items, "Free", o.hand, 0);
      pick(items, "Sideways only", o.hand, 1);
      pick(items, "Up and down only", o.hand, 2);
      fits();
      break;
    case Tool::Zoom:
      items.push_back(head("Zoom: one click"));
      pick(items, "1.25×", o.zoom, 1.25);
      pick(items, "1.6×", o.zoom, 1.6);
      pick(items, "2×", o.zoom, 2.0);
      items.push_back(head("Zoom to a box"));
      pick(items, "Time and pitch", o.zoomTimeOnly, false);
      pick(items, "Time only", o.zoomTimeOnly, true);
      fits();
      break;
    case Tool::Listen:
      items.push_back(head("Listen: hear"));
      pick(items, "Every note under the pointer", o.listen, 0);
      pick(items, "Only the row under the pointer", o.listen, 1);
      pick(items, "Only selected notes", o.listen, 2);
      items.push_back({"-"});
      flip("At the notes' own velocity", o.listenVel);
      break;
    case Tool::Slide:
      items.push_back(head("Slide"));
      pick(items, "Eases in and out", o.slideSoft, true);
      pick(items, "Straight line", o.slideSoft, false);
      items.push_back(head("Two notes that join: the slide takes"));
      pick(items, "By the grid, at most half the first note", o.slideLen, 0.0);
      for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"1/32", 0.125}, {"1/16", 0.25}, {"1/8", 0.5}, {"1/4", 1}}) pick(items, l, o.slideLen, v);
      items.push_back({"-"});
      items.push_back(act("Join the selected notes with slides", [this] { joinSel(); }, "", selCount() < 2));
      break;
    case Tool::Velocity:
      for (auto [l, v] : std::vector<std::pair<const char*, pr::Vel>>{{"Even out", pr::Vel::Even}, {"Fade in", pr::Vel::FadeIn}, {"Fade out", pr::Vel::FadeOut}})
        items.push_back(act(l, [this, v = v] { velocity(v); }));
      break;
  }
  openMenu(*window(), items, at);
}

// =====================================================================================================================
// the canvas side
void PrCanvas::zoomBy(float f, SkPoint at, bool time, bool tall) {
  const float px = std::max(KEYW, at.x());
  if (time) {
    const double b = beatAt(px);
    ppb = std::clamp(ppb * f, 2.0, 1200.0);
    x0 = b - (px - KEYW) / ppb;
  }
  if (tall && !(folded() && fR->packed())) {
    fPadFit = false;
    const float row = (at.y() - RUL + y0) / rowH;
    rowH = std::clamp(rowH * f, 4.f, maxRow());
    y0 = std::clamp(row * rowH - (at.y() - RUL), 0.f, maxY());
  }
  invalidate();
  fR->shareRows(this);
  if (time) fR->pushToArrange(this);
  fR->settingsChanged();
}

void PrCanvas::fitNotes(bool onlySel) {
  const auto& N = fR->notes;
  const bool some = onlySel && fR->selCount() > 0;
  double a = 1e9, z = -1e9;
  int lo = 127, hi = 0;
  for (size_t i = 0; i < N.size(); ++i) {
    if (!mine(N[i]) || (some && !(i < fR->sel.size() && fR->sel[i]))) continue;
    a = std::min(a, N[i].s); z = std::max(z, N[i].s + N[i].l);
    pr::glideSpan(N[i], lo, hi);
  }
  if (!some || z < a) { a = std::min(a, shown().first); z = std::max(z, shown().second); }
  ppb = std::clamp((bounds().width() - KEYW - 24) / std::max(0.25, z - a), 8.0, 1200.0);
  x0 = a - 12 / ppb;
  if (fR->drums()) { fPadFit = true; }
  else if (lo <= hi) {
    const float gh = gridBottom() - RUL;
    const int n = folded() ? int((pitchY(lo) - pitchY(hi)) / rowH) : hi - lo;
    rowH = std::clamp(gh / float(std::max(8, n + 3)), 5.f, 40.f);
    y0 = 0;
    y0 = std::clamp((pitchY(hi) + pitchY(lo)) / 2 - RUL - gh / 2, 0.f, maxY());
  }
  invalidate();
  fR->pushToArrange(this);
}

std::vector<pr::Cut> PrCanvas::cutsOf(SkPoint a, SkPoint b, bool flip) const {
  const auto& o = fR->opts;
  const auto& N = fR->notes;
  const double G = o.sliceGrid != flip ? (o.sliceStep > 0 ? o.sliceStep : step() > 0 ? step() : 1 / 16.0) : 0;
  const float dx = b.x() - a.x(), dy = b.y() - a.y(), padX = 4, padY = std::min(3.f, rowH * 0.2f);
  const bool click = std::fabs(dx) < 3 && std::fabs(dy) < 3;
  std::vector<pr::Cut> out;
  for (int i = 0; i < (int)N.size(); ++i) {
    const pr::Note& n = N[i];
    if (!mine(n)) continue;
    const bool bent = this->bent(n);
    const float top = yOf(n.p), bot = top + rowH, l = xOf(n.s), r = l + std::max(3.f, float(n.l * ppb));
    float xa, xb;  // the part of the line inside the note's row
    if (bent) {  // where the line runs over its body
      int in = 0;
      float sum = 0;
      const int steps = click ? 0 : std::max(1, (int)std::ceil(std::hypot(dx, dy)));
      for (int k = 0; k <= steps; ++k)
        if (const SkPoint q{a.x() + dx * k / std::max(1, steps), a.y() + dy * k / std::max(1, steps)}; overNote(n, q)) { sum += q.x(); ++in; }
      if (!in) continue;
      xa = xb = sum / in;
    } else if (click || std::fabs(dy) < 0.5f) {
      if (a.y() < top || a.y() >= bot) continue;
      xa = click ? a.x() : std::min(a.x(), b.x());
      xb = click ? a.x() : std::max(a.x(), b.x());
    } else {
      auto span = [&](float t, float u, float& s, float& e) {
        s = (t - a.y()) / dy; e = (u - a.y()) / dy;
        if (s > e) std::swap(s, e);
        s = std::max(0.f, s); e = std::min(1.f, e);
        return s <= e;
      };
      float s, e, s2, e2;
      if (!span(top - padY, bot + padY, s, e)) continue;
      if (span(top, bot, s2, e2)) { s = s2; e = e2; }
      xa = a.x() + dx * s; xb = a.x() + dx * e;
      if (xa > xb) std::swap(xa, xb);
    }
    if (xb < l - padX || xa > r + padX) continue;
    const float ia = std::max(xa, l), ib = std::min(xb, r);
    double at = beatAt(ia <= ib ? (ia + ib) / 2 : xb < l ? l : r);
    if (G > 0) {
      double best = -1;
      for (double v : {std::round(at / G) * G, std::floor(at / G) * G, std::ceil(at / G) * G})
        if (v > n.s + 1e-4 && v < n.s + n.l - 1e-4 && (best < 0 || std::fabs(v - at) < std::fabs(best - at))) best = v;
      if (best < 0) continue;
      at = best;
    } else {
      const double mn = std::min(n.l * 0.25, std::max(1 / 192.0, 1 / ppb));
      at = std::clamp(at, n.s + mn, n.s + n.l - mn);
    }
    out.push_back({i, at});
  }
  return out;
}

void PrCanvas::stampAt(double beat, int pitch, bool paint) {
  static std::mt19937 rng{std::random_device{}()};
  const auto& o = fR->opts;
  auto& N = fR->notes;
  auto& S = fR->sel;
  const double len = paint && o.paintStep > 0 ? o.paintStep : fR->drawLen > 0 ? fR->drawLen : fR->drawLen < 0 ? fR->snapStep() : fR->lastLen;
  double v = o.velFixed ? o.vel : fR->lastVel;
  if (o.humanize) v *= std::uniform_real_distribution<double>(0.9, 1.1)(rng);
  int to = fR->into;  // the window with several clips: into the one clicked last, or the one that plays there
  if (auto in = [&](int i) { const auto& q = fR->partAt(i); return beat >= q.from() - 1e-6 && beat < q.from() + q.len; }; part < 0 && fR->several() && !in(to))
    for (int i = 0; i < (int)fR->parts.size(); ++i) if (in(i)) { to = i; break; }
  if (paint && o.paintReplace)
    for (int i = (int)N.size() - 1; i >= 0; --i)
      if (N[i].part == to && N[i].s < beat + len - 1e-6 && N[i].s + N[i].l > beat + 1e-6) { N.erase(N.begin() + i); S.erase(S.begin() + i); }
  const unsigned mask = fR->keyMask();
  const std::vector<int> ps = fR->drums() ? std::vector<int>{pitch} : pr::stampPitches(pitch, o.stamp, fR->scaleLock, fR->root, mask);
  for (int p : ps) {
    pr::Note n;
    n.s = beat; n.l = len; n.p = p; n.v = std::clamp(v, 0.05, 1.0); n.part = to;
    N.push_back(n);
    S.push_back(1);
  }
  fFresh = true;
  if (o.hear) fR->hear(ps, (float)v);
  invalidate();
}

void PrCanvas::eraseAt(SkPoint p) {
  const int h = noteAt(p);
  if (h < 0) return;
  const pr::Note& n = fR->notes[h];
  const int m = fR->opts.erase;
  if (m == 1) { if (fLastPitch < 0) fLastPitch = n.p; if (n.p != fLastPitch) return; }
  if (m == 2 && !fR->sel[h]) return;
  if (m == 3 && !n.m) return;
  fR->notes.erase(fR->notes.begin() + h);
  fR->sel.erase(fR->sel.begin() + h);
  invalidate();
}

void PrCanvas::muteAt(SkPoint p) {
  const int h = noteAt(p);
  if (h < 0) return;
  auto& N = fR->notes;
  if (fMuteTo < 0) fMuteTo = fR->opts.mute == 1 ? 1 : fR->opts.mute == 2 ? 0 : !N[h].m;  // the first note decides for the drag
  for (int i = 0; i < (int)N.size(); ++i)
    if (i == h || (fR->opts.muteChord && mine(N[i]) && std::fabs(N[i].s - N[h].s) < 1 / 64.0)) N[i].m = fMuteTo;
  invalidate();
}

void PrCanvas::listenAt(SkPoint p) {
  const double b = beatAt(p.x());
  const int row = pitchAt(p.y());
  std::vector<int> ps;
  double v = 0;
  for (int i = 0; i < (int)fR->notes.size(); ++i) {
    const pr::Note& n = fR->notes[i];
    if (!mine(n) || n.m || b < n.s || b >= n.s + n.l) continue;
    if ((fR->opts.listen == 1 && !sameRow(n.p, row)) || (fR->opts.listen == 2 && !fR->sel[i])) continue;
    ps.push_back(n.p);
    v = std::max(v, n.v);
  }
  fR->hear(ps, fR->opts.listenVel ? (float)v : 0.8f, true);
  const float x = std::max(KEYW, p.x()), h = bounds().height();
  if (fListenX >= 0) invalidate(SkRect::MakeXYWH(fListenX - 2, 0, 5, h));
  invalidate(SkRect::MakeXYWH(x - 2, 0, 5, h));
  fListenX = x;
}

void PrCanvas::drawToolMarks(SkCanvas* c, const Ctx&) {
  if (fListenX >= 0) c->drawRect(SkRect::MakeXYWH(fListenX, RUL, 2, bounds().height() - RUL), fillP(0xff3ecf8e));
  if (fG != G::Slice) return;
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, RUL, bounds().width(), gridBottom()));
  SkPaint dark = lineP(0x8c000000, 1), red = lineP(0xffff6b6b, 1), dot = fillP(0xffff6b6b);
  dark.setAntiAlias(true); red.setAntiAlias(true); dot.setAntiAlias(true);
  c->drawLine(fP0.x(), fP0.y() + 1, fP1.x(), fP1.y() + 1, dark);
  c->drawLine(fP0, fP1, red);
  c->drawCircle(fP0, 1.6f, dot);
  c->drawCircle(fP1, 1.6f, dot);
  for (const pr::Cut& k : cutsOf(fP0, fP1, fFlip)) {  // where each note will be cut
    const pr::Note& n = fR->notes[k.i];
    const float x = std::round(xOf(k.at)), y = pitchY(n.p + pr::glideAt(pr::glideOf(n), (k.at - n.s) / std::max(1e-9, n.l))) - rowH / 2;
    c->drawRect(SkRect::MakeXYWH(x, y + 1, 1, rowH - 2), fillP(0xf2ffffff));
    c->drawRect(SkRect::MakeXYWH(x + 1, y + 1, 1, rowH - 2), fillP(0x80000000));
  }
  c->restore();
}

}  // namespace fn::ui
