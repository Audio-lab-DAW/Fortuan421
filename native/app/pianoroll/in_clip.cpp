// Fortuan Native (task WLP stream 5): the note editor inside the clip with the web app's look (the page's PIC design A,
// pic.css): the clip's own name strip with "N notes · B bars", a bar ruler counted from the clip's start with the chord
// names in amber, the Fold button over the keys, "Velocity" right of them, a thin frame in the clip's colour, the Window pill
// over the clip's top right corner and the round tool bar floating under the clip (icon tools, snap, key and scale, lock,
// chords, velocity, quantize, sound, link, capture, keyboard piano, close). Same PianoRoll state and commands as the
// window host; only the look and where things sit differ. Drawing stays in the one frame (docs/perf/cpu-rules.md).
#include <algorithm>
#include <cmath>

#include "core/ui/win_tab.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/pic_look.h"
#include "yoga/Yoga.h"

namespace fn::ui {

SkPaint picStroke(SkColor c, float w) {
  SkPaint p;
  p.setColor(c);
  p.setStroke(true);
  p.setStrokeWidth(w);
  p.setAntiAlias(true);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}

// small line icons in a 14 x 14 box around (cx, cy), drawn in the pill's ink colour
void picIcon(SkCanvas* c, Ic ic, float cx, float cy, SkColor ink) {
  SkPaint s = picStroke(ink), f = fillP(ink);
  const float L = cx - 7, T = cy - 7;
  auto P = [&](float x, float y) { return SkPoint{L + x, T + y}; };
  SkPath p;
  switch (ic) {
    case Ic::None: break;
    case Ic::Select:  // dashed box with an arrow
      for (int i = 0; i < 4; ++i) { c->drawLine(P(1 + i * 3, 1), P(2.2f + i * 3, 1), s); c->drawLine(P(1, 1 + i * 3), P(1, 2.2f + i * 3), s); }
      p.moveTo(P(5, 5)); p.lineTo(P(13, 8.5f)); p.lineTo(P(9.2f, 9.5f)); p.lineTo(P(8, 13)); p.close();
      c->drawPath(p, s);
      break;
    case Ic::Pencil:
      p.moveTo(P(2, 12)); p.lineTo(P(2.6f, 9.2f)); p.lineTo(P(10, 1.8f)); p.lineTo(P(12.2f, 4)); p.lineTo(P(4.8f, 11.4f)); p.close();
      c->drawPath(p, s);
      c->drawLine(P(8.6f, 3.2f), P(10.8f, 5.4f), s);
      break;
    case Ic::Brush:
      c->drawLine(P(12.5f, 1.5f), P(6.5f, 7.5f), s);
      p.moveTo(P(6.5f, 7.5f)); p.cubicTo(P(3.5f, 7.5f), P(4.5f, 11), P(1.5f, 12.5f)); p.cubicTo(P(5, 13), P(8.5f, 12), P(6.5f, 7.5f));
      c->drawPath(p, s);
      break;
    case Ic::Velocity:  // a lollipop: the velocity stem with its dot
      c->drawLine(P(2, 13), P(12, 13), s);
      c->drawLine(P(4.5f, 13), P(4.5f, 6), s); c->drawCircle(L + 4.5f, T + 4.5f, 1.8f, f);
      c->drawLine(P(9.5f, 13), P(9.5f, 3.5f), s); c->drawCircle(L + 9.5f, T + 2.2f, 1.8f, f);
      break;
    case Ic::Eraser:
      p.moveTo(P(1.5f, 9)); p.lineTo(P(8, 2.5f)); p.lineTo(P(12.5f, 7)); p.lineTo(P(7.5f, 12)); p.lineTo(P(4.5f, 12)); p.close();
      c->drawPath(p, s);
      c->drawLine(P(4.8f, 5.7f), P(9.3f, 10.2f), s);
      c->drawLine(P(7.5f, 12.6f), P(13, 12.6f), s);
      break;
    case Ic::Scissors:
      c->drawCircle(L + 3.5f, T + 10.5f, 2.2f, s); c->drawCircle(L + 10.5f, T + 10.5f, 2.2f, s);
      c->drawLine(P(5, 8.8f), P(11, 1.5f), s); c->drawLine(P(9, 8.8f), P(3, 1.5f), s);
      break;
    case Ic::Mute:  // a speaker with a slash
      p.moveTo(P(1.5f, 5)); p.lineTo(P(4, 5)); p.lineTo(P(7.5f, 2)); p.lineTo(P(7.5f, 12)); p.lineTo(P(4, 9)); p.lineTo(P(1.5f, 9)); p.close();
      c->drawPath(p, s);
      c->drawLine(P(9.5f, 5), P(13, 9), s); c->drawLine(P(13, 5), P(9.5f, 9), s);
      break;
    case Ic::Hand:
      for (int i = 0; i < 4; ++i) c->drawLine(P(4 + i * 2.4f, 7), P(4 + i * 2.4f, i == 0 || i == 3 ? 3.5f : 2), s);
      p.moveTo(P(4, 7)); p.lineTo(P(4, 9.5f)); p.cubicTo(P(4, 12), P(6, 13), P(8, 13)); p.cubicTo(P(10.5f, 13), P(11.2f, 11.5f), P(11.2f, 9));
      p.lineTo(P(11.2f, 3.5f));
      c->drawPath(p, s);
      c->drawLine(P(4, 9), P(2, 7.5f), s);
      break;
    case Ic::Phones:
      p.moveTo(P(2, 9)); p.cubicTo(P(2, 1.5f), P(12, 1.5f), P(12, 9));
      c->drawPath(p, s);
      c->drawRoundRect(SkRect::MakeXYWH(L + 1.5f, T + 8, 3, 5), 1, 1, f);
      c->drawRoundRect(SkRect::MakeXYWH(L + 9.5f, T + 8, 3, 5), 1, 1, f);
      break;
    case Ic::Magnet:
      p.moveTo(P(3, 2)); p.lineTo(P(3, 7.5f)); p.cubicTo(P(3, 13), P(11, 13), P(11, 7.5f)); p.lineTo(P(11, 2));
      { SkPaint q = picStroke(ink, 2.6f); q.setStrokeCap(SkPaint::kButt_Cap); c->drawPath(p, q); }
      c->drawRect(SkRect::MakeXYWH(L + 1.7f, T + 1.5f, 2.6f, 2), fillP(pageC(0xffffd35a)));
      c->drawRect(SkRect::MakeXYWH(L + 9.7f, T + 1.5f, 2.6f, 2), fillP(pageC(0xffffd35a)));
      break;
    case Ic::Lock:
      c->drawRoundRect(SkRect::MakeXYWH(L + 2.5f, T + 6, 9, 7), 1.5f, 1.5f, s);
      p.moveTo(P(4.5f, 6)); p.lineTo(P(4.5f, 4.5f)); p.cubicTo(P(4.5f, 0.8f), P(9.5f, 0.8f), P(9.5f, 4.5f)); p.lineTo(P(9.5f, 6));
      c->drawPath(p, s);
      break;
    case Ic::Chord:  // three stacked note heads
      for (int i = 0; i < 3; ++i) c->drawOval(SkRect::MakeXYWH(L + 2 + (i == 1 ? 3 : 0), T + 2 + i * 3.8f, 5.5f, 3.4f), f);
      c->drawLine(P(12, 2), P(12, 12), s);
      break;
    case Ic::Bars:
      for (int i = 0; i < 4; ++i) { float h = 4.f + (i % 3) * 3.f; c->drawRect(SkRect::MakeXYWH(L + 1.5f + i * 3.2f, T + 13 - h, 2, h), f); }
      break;
    case Ic::Quantize:  // a clock
      c->drawCircle(cx, cy, 5.6f, s);
      c->drawLine(P(7, 7), P(7, 3.6f), s); c->drawLine(P(7, 7), P(9.6f, 8.6f), s);
      break;
    case Ic::Dots:
      for (int i = 0; i < 3; ++i) c->drawCircle(L + 3 + i * 4, cy, 1.2f, f);
      break;
    case Ic::Link:
      c->drawRoundRect(SkRect::MakeXYWH(L + 0.8f, T + 4.6f, 7.4f, 4.8f), 2.4f, 2.4f, s);
      c->drawRoundRect(SkRect::MakeXYWH(L + 5.8f, T + 4.6f, 7.4f, 4.8f), 2.4f, 2.4f, s);
      break;
    case Ic::Ghost:
      p.moveTo(P(2.5f, 13)); p.lineTo(P(2.5f, 6.5f)); p.cubicTo(P(2.5f, 0.5f), P(11.5f, 0.5f), P(11.5f, 6.5f)); p.lineTo(P(11.5f, 13));
      p.lineTo(P(9.5f, 11.5f)); p.lineTo(P(7, 13)); p.lineTo(P(4.5f, 11.5f)); p.close();
      c->drawPath(p, s);
      c->drawCircle(L + 5.5f, T + 6, 0.9f, f); c->drawCircle(L + 8.5f, T + 6, 0.9f, f);
      break;
    case Ic::Mic:
      c->drawRoundRect(SkRect::MakeXYWH(L + 4.8f, T + 1, 4.4f, 7.5f), 2.2f, 2.2f, s);
      p.moveTo(P(2.8f, 6.5f)); p.cubicTo(P(2.8f, 11.5f), P(11.2f, 11.5f), P(11.2f, 6.5f));
      c->drawPath(p, s);
      c->drawLine(P(7, 10.6f), P(7, 13), s);
      break;
    case Ic::Note:
      c->drawOval(SkRect::MakeXYWH(L + 1.5f, T + 8.6f, 5, 3.8f), f);
      c->drawOval(SkRect::MakeXYWH(L + 7.5f, T + 7.4f, 5, 3.8f), f);
      c->drawLine(P(6.3f, 10.4f), P(6.3f, 2.4f), s); c->drawLine(P(12.3f, 9.2f), P(12.3f, 1.4f), s);
      c->drawLine(P(6.3f, 2.4f), P(12.3f, 1.4f), picStroke(ink, 2));
      break;
    case Ic::Zoom:
      c->drawCircle(L + 6, T + 6, 4.3f, s);
      c->drawLine(P(9.2f, 9.2f), P(13, 13), s);
      c->drawLine(P(4, 6), P(8, 6), s); c->drawLine(P(6, 4), P(6, 8), s);
      break;
    case Ic::Speaker:
      p.moveTo(P(1.5f, 5)); p.lineTo(P(4, 5)); p.lineTo(P(7.5f, 2)); p.lineTo(P(7.5f, 12)); p.lineTo(P(4, 9)); p.lineTo(P(1.5f, 9)); p.close();
      c->drawPath(p, s);
      c->drawArc(SkRect::MakeXYWH(L + 5.5f, T + 4, 5, 6), -60, 120, false, s);
      c->drawArc(SkRect::MakeXYWH(L + 5, T + 1.5f, 8, 11), -55, 110, false, s);
      break;
    case Ic::Close:
      c->drawLine(P(3.5f, 3.5f), P(10.5f, 10.5f), s); c->drawLine(P(10.5f, 3.5f), P(3.5f, 10.5f), s);
      break;
    case Ic::Window:
      c->drawRoundRect(SkRect::MakeXYWH(L + 1.5f, T + 2.5f, 11, 9), 1.5f, 1.5f, s);
      c->drawLine(P(1.5f, 5.2f), P(12.5f, 5.2f), s);
      break;
  }
}


namespace {
std::string barsText(double bars) {
  char t[32];
  if (std::fabs(bars - std::round(bars)) < 1e-6) std::snprintf(t, sizeof t, "%d bar%s", (int)std::round(bars), std::round(bars) == 1 ? "" : "s");
  else std::snprintf(t, sizeof t, "%.1f bars", bars);
  return t;
}
}  // namespace

// =====================================================================================================================
// the bar

void PianoRoll::buildPicBar() {
  // the Window pill: over the clip's top right corner (absolute; placed by place())
  // over the clip's top right corner: the pill every window has (its name and X), with "Window" as its own button
  fClipPill = add<WinTab>("Notes", [this] { close(); }, nullptr, true);
  fClipPill->plain();
  fClipPill->shut->tip = "Close the note editor (Esc)";
  fWinPill = fClipPill->addTool({"Window", nullptr, [this] { setHost(false); }, "Edit these notes in the window under the tracks"});
  fClipPill->setHidden(true);

  PicBar* bar = add<PicBar>();
  fPicBar = bar;
  YGNodeStyleSetPositionType(bar->node(), YGPositionTypeAbsolute);
  bar->setHidden(true);
  auto pill = [&](Ic ic, const char* text, bool drop, std::function<void()> f, const std::string& tip) {
    PicPill* b = bar->add<PicPill>(ic, text, drop, std::move(f));
    b->tip = tip;
    fPicPills.push_back(b);
    return b;
  };
  auto below = [](Button* b) { SkRect r = b->winRect(); return SkPoint{r.left(), r.bottom() + 4}; };
  // tools, in the page's order
  const std::pair<Tool, Ic> tools[] = {{Tool::Draw, Ic::Pencil}, {Tool::Paint, Ic::Brush}, {Tool::Erase, Ic::Eraser}, {Tool::Mute, Ic::Mute},
                                       {Tool::Slice, Ic::Scissors}, {Tool::Select, Ic::Select}, {Tool::Hand, Ic::Hand}, {Tool::Velocity, Ic::Velocity},
                                       {Tool::Zoom, Ic::Zoom}, {Tool::Listen, Ic::Speaker}};
  for (auto [t, ic] : tools) {
    Button* b = pill(ic, "", false, [this, t = t] { setTool(t); }, std::string(toolName(t)) + ". Right-click: its settings");
    b->cmd = "note.tool" + std::to_string((int)t + 1);
    b->onRightClick = [this, t = t, b] { toolMenu(t, {b->winRect().left(), b->winRect().bottom() + 4}); };
    fPicTool[(int)t] = b;
  }
  fPicSnd = pill(Ic::Phones, "", false, [this] { noteSound = !noteSound; refreshBar(); }, "Hear notes while you draw and move them");
  bar->add<PicSep>(); ++fPicSeps;
  fPicSnap = pill(Ic::Magnet, "1/16", true, nullptr, "Grid for drawing, moving and quantizing");
  fPicSnap->onClick = [this, below] { openMenu(*window(), snapItems(), below(fPicSnap)); };
  bar->add<PicSep>(); ++fPicSeps;
  fPicRoot = pill(Ic::Pencil, "C", true, nullptr, "The key's root note");
  fPicRoot->onClick = [this, below] {
    static const char* NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    std::vector<MenuItem> items;
    for (int i = 0; i < 12; ++i) {
      MenuItem m; m.label = NN[i]; m.check = true; m.checked = scale > 0 && root == i;
      m.run = [this, i] { root = i; if (scale == 0) scale = 1; refreshBar(); fCanvas->invalidate(); keyPicked(); };
      items.push_back(m);
    }
    openMenu(*window(), items, below(fPicRoot));
  };
  fPicScale = pill(Ic::None, "none", true, nullptr, "The song's scale: rows outside it are darker, notes outside it get a mark");
  fPicScale->onClick = [this, below] {
    std::vector<MenuItem> items;
    const auto& S = pr::scales();
    for (size_t i = 0; i < S.size(); ++i) {
      MenuItem m; m.label = i == 0 ? "No key (chromatic)" : S[i].name; m.check = true; m.checked = scale == (int)i;
      m.run = [this, i] { scale = (int)i; refreshBar(); fCanvas->invalidate(); keyPicked(); };
      items.push_back(m);
    }
    openMenu(*window(), items, below(fPicScale));
  };
  fPicScale->onRightClick = [this, below] { keyMenu(below(fPicScale)); };
  fPicLock = pill(Ic::Lock, "", false, [this] { scaleLock = !scaleLock; refreshBar(); }, "Scale lock: the keyboard piano plays only notes of the key");
  bar->add<PicSep>(); ++fPicSeps;
  fPicChord = pill(Ic::Chord, "none", true, nullptr, "Chords: one key of the keyboard piano (its button is on the transport bar) plays a chord of the key, or Chord Match");
  fPicChord->onClick = [this, below] { keyMenu(below(fPicChord)); };
  bar->add<PicSep>(); ++fPicSeps;
  fPicVel = pill(Ic::Bars, "", false, [this] { velLane = !velLane; refreshBar(); fCanvas->invalidate(); }, "Show the velocity lane under the notes. Right-click: how velocity is shown");
  fPicVel->onRightClick = [this, below] { viewMenu(below(fPicVel)); };
  Button* q = pill(Ic::Quantize, "", false, [this] { quantize(); }, "Quantize the selected notes, or all. Right-click: Quantize settings");
  q->cmd = "note.quantize";
  q->onRightClick = [this] { openQuantize(); };
  pill(Ic::Dots, "", false, [this] { openQuantize(); }, "Quantize settings: grid, strength, swing, keep the feel")->cmd = "note.quantizeWindow";
  bar->add<PicSep>(); ++fPicSeps;
  fPicLink = pill(Ic::Link, "", false, [this] { link = !link; refreshBar(); if (link) syncFromArrange(); }, "Line the notes up with the arrangement");
  fPicCap = pill(Ic::Mic, "", false, [this] { capture(); }, "Capture what you just played as a new clip. Right-click: settings");
  fPicCap->onRightClick = [this, below] { captureMenu(below(fPicCap)); };
  // no keyboard piano button (the transport bar has it) and no X (the pill at the top right has it): Ilja, 23 Dec 2026
}

float PianoRoll::picBarWidth() const { return fn::ui::picBarWidth(fPicPills, fPicSeps); }

void PianoRoll::refreshPicBar() {
  if (!fPicBar) return;
  for (int i = 0; i < kTools; ++i) fPicTool[i]->setOn((int)tool == i);
  std::string sn = "Off";
  for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"1 bar", 4}, {"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}, {"1/64", 1 / 16.0}, {"1/8 T", 1 / 3.0}, {"1/16 T", 1 / 6.0}})
    if (std::fabs(snap - v) < 1e-9) sn = l;
  fPicSnap->setText(sn);
  static const char* NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  fPicRoot->setText(scale > 0 ? NN[((root % 12) + 12) % 12] : "–");
  std::string sc = scale > 0 ? pr::scales()[scale].name : "none";
  for (auto& ch : sc) ch = (char)std::tolower((unsigned char)ch);
  fPicScale->setText(sc);
  fPicLock->setOn(scaleLock);
  fPicChord->setText(chordMatch ? "Chord Match" : chords ? "chords" : "none");
  fPicChord->setOn(chords || chordMatch);
  fPicVel->setOn(velLane);
  fPicSnd->setOn(noteSound);
  fPicLink->setOn(link);
  fPicCap->setOn(!played.empty());
  if (fPicLane != velLane) { fPicLane = velLane; place(); }  // the bars float above the lane
}

void PianoRoll::setFold(bool on) {
  fold = on;
  fCanvas->foldCalc();
  fCanvas->fitRows();
  fCanvas->invalidate();
  settingsChanged();
}

// =====================================================================================================================
// other clips behind the notes (Shift-click in the arrangement)

bool PianoRoll::ghosted(const std::string& tid, const song::Clip& c) const {
  return c.midi && c.id != clipId && c.start < clipStart + clipLen && c.start + c.len > clipStart &&
         (inClip ? behind.count(c.id) : ghostTracks.count(tid)) > 0;
}

bool PianoRoll::canPick(const std::string& id) const {
  int t, c;
  return inClip && isOpen() && !stepClip && !id.empty() && id != clipId && fS->song() && fS->song()->findClip(id, t, c);
}

void PianoRoll::pickBehind(const std::string& id) {
  if (!canPick(id)) return;
  song::Song* S = fS->song();
  const std::vector<std::string> ids = S->chainOf(id);  // repeats are one clip
  if (behind.count(id)) {
    for (const std::string& k : ids) behind.erase(k);
  } else {
    bool meets = false;
    for (const std::string& k : ids) {
      int t, c;
      if (k == clipId || !S->findClip(k, t, c)) continue;
      const song::Clip& o = S->tracks[t].clips[c];
      meets |= o.start < clipStart + clipLen && o.start + o.len > clipStart;
    }
    if (!meets) {  // it would be drawn where it plays: outside this clip
      if (window()) window()->notify("That clip plays at another time than this one, so there is nothing to show behind the notes.", 0);
      return;
    }
    for (const std::string& k : ids) if (k != clipId) behind.insert(k);
    fCanvas->showBehind();
  }
  fCanvas->foldCalc();
  fCanvas->invalidate();
  fS->timeline()->invalidate();
}

void PrCanvas::showBehind() {  // the view stays, unless a note behind would be above or below it
  const song::Song* S = fR->screen()->song();
  if (!S) return;
  foldCalc();
  const float gb = gridBottom();
  bool out = false;
  for (const song::Track& t : S->tracks)
    for (const song::Clip& k : t.clips)
      if (fR->ghosted(t.id, k) && !k.notes.empty()) out |= yOf(k.hi) < RUL - 1 || yOf(k.lo) + rowH > gb + 1;
  if (out) fit();
}

void PrCanvas::drawPickedWaves(SkCanvas* c, const Ctx& x, float gb) {  // the arrangement's own wave pictures, where they play
  wavesBehind = 0;
  const song::Song* S = fR->screen()->song();
  if (!fR->inClip || fR->behind.empty() || !S) return;
  const double off = fR->songOff();
  for (size_t t = 0; t < S->tracks.size(); ++t)
    for (size_t i = 0; i < S->tracks[t].clips.size(); ++i) {
      const song::Clip& k = S->tracks[t].clips[i];
      if (k.midi || !fR->behind.count(k.id)) continue;
      const SkRect r = SkRect::MakeLTRB(xOf(k.start - off), RUL + 2, xOf(k.start + k.len - off), gb - 2);
      if (r.right() <= KEYW || r.left() >= bounds().width() || r.height() < 4) continue;
      fR->screen()->timeline()->drawWaveIn(c, x.th, (int)t, (int)i, r, 0.3f);
      ++wavesBehind;
    }
}

// =====================================================================================================================
// the canvas in clip

void PrCanvas::foldCalc() {
  fFoldP.clear();
  if (!fR->fold) return;
  bool has[128] = {};
  for (const pr::Note& n : fR->notes) has[std::clamp(n.p, 0, 127)] = true;
  if (const song::Song* S = fR->screen()->song(); S && !(fR->inClip ? fR->behind : fR->ghostTracks).empty())  // the rows of the notes behind them too
    for (const song::Track& t : S->tracks)
      for (const song::Clip& k : t.clips)
        if (fR->ghosted(t.id, k)) for (const song::Note& n : k.notes) has[std::clamp((int)n.p, 0, 127)] = true;
  fFoldRow.fill(-10000);
  for (int p = 127; p >= 0; --p)
    if (has[p]) { fFoldRow[p] = (int)fFoldP.size(); fFoldP.push_back(p); }
}

bool PrCanvas::drawClipBack(SkCanvas* c, const Ctx& x) {  // the clip itself, as the arrangement paints it (Ilja, 23 Dec 2026)
  const Theme& th = x.th;
  const SkRect b = bounds(), r = SkRect::MakeLTRB(KEYW, 0, b.width(), b.height());
  c->drawRect(b, fillP(ArrTimeline::rowColor(th, true)));
  const song::Song* S = fR->screen()->song();
  int t, k;
  if (!S || !S->findClip(fR->clipId, t, k)) return false;
  ArrTimeline::clipFace(c, th, r, S->tracks[t], S->tracks[t].clips[k], true);
  if (!th.lk) return false;
  const SkColor body = mix(th.clipCol(S->tracks[t].color), th.lkLane, std::min(1.f, th.lkClipA + 0.15f));
  return 0.299f * SkColorGetR(body) + 0.587f * SkColorGetG(body) + 0.114f * SkColorGetB(body) > 118;
}

void PrCanvas::drawClipTop(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float W = bounds().width();
  const SkColor col = fR->color;
  // the clip's name strip (the arrangement's light strip of the open clip): name left, "N notes · B bars" right
  const SkRect strip = SkRect::MakeLTRB(KEYW, 0, W, RUL0);
  c->drawRect(strip, fillP(mix(col, pageC(0xffffffff), 0.45f)));
  std::string name = "Clip";
  const song::SigMap flat, &sigs = fR->screen()->song() ? fR->screen()->song()->sigs : flat;
  if (song::Song* S = fR->screen()->song()) {
    int ti, ci;
    if (S->findClip(fR->clipId, ti, ci) && !S->tracks[ti].clips[ci].name.empty()) name = S->tracks[ti].clips[ci].name;
  }
  const std::string info = std::to_string(fR->notes.size()) + (fR->notes.size() == 1 ? " note · " : " notes · ") + barsText(sigs.barsIn(fR->clipStart, fR->clipStart + fR->clipLen));
  const float iw = textW(x, info, 9.5f);
  c->save();
  c->clipRect(strip);
  textAt(c, x, name, KEYW + 5, RUL0 - 5, 11, pageC(0xff0b0c10), false, true);
  if (W - KEYW > iw + textW(x, name, 11) + 24) textAt(c, x, info, W - iw - 7, RUL0 - 5, 9.5f, withAlpha(pageC(0xff0b0c10), 0.6f));
  c->restore();
  // the bar ruler, counted from the clip's start; the chord lane's names in amber
  const SkRect rul = SkRect::MakeLTRB(KEYW, RUL0, W, RUL);
  c->drawRect(rul, fillP(withAlpha(pageC(0xff12141b), 0.62f)));
  const double b0 = beatAt(KEYW), b1 = beatAt(W);
  // the song's bar lines in the clip; a clip that starts inside a bar counts bars from its own start
  const song::SigMap::Pos first = sigs.pos(std::max(0.0, fR->clipStart) + 1e-6);
  const bool onBar = first.in < 1e-4;
  auto barAt = [&](int k) { return onBar ? sigs.barStart(first.bar + k) - fR->clipStart : k * first.len; };
  int step = 1;
  while (step * first.len * ppb < 36) step *= 2;
  SkPaint tick = lineP(withAlpha(pageC(0xffffffff), 0.16f));
  int from = 0;  // the first number in sight
  if (const double b = b0 - fR->clipOff; b > 0) from = (onBar ? sigs.pos(fR->clipStart + b).bar - first.bar : (int)std::floor(b / first.len)) / step * step;
  for (int k = from; barAt(k) + fR->clipOff <= b1; k += step) {
    const double g = barAt(k);
    const float gx = std::floor(xOf(g + fR->clipOff)) + 0.5f;
    if (gx < KEYW) continue;
    c->drawLine(gx, RUL0, gx, RUL, tick);
    textAt(c, x, std::to_string(k + 1), gx + 4, RUL - 4, 10, pageC(0xffb9c0d0));
  }
  const double off = fR->songOff();
  chordsDrawn = 0;
  c->save();
  c->clipRect(rul);
  for (const auto& k : fR->lane) {
    const float a = xOf(k.b - off), z = xOf(k.b + k.l - off);
    if (z < KEYW || a > W) continue;
    ++chordsDrawn;
    textAt(c, x, pr::chordName(k.r, k.q), std::max(KEYW, a) + 18, RUL - 4, 10, kAmber, false, true);
  }
  c->restore();
  c->drawLine(KEYW, RUL - 0.5f, W, RUL - 0.5f, lineP(withAlpha(0xff000000, 0.6f)));
  (void)th;
}

void PrCanvas::drawClipKeys(SkCanvas* c, const Ctx& x, float gb) {
  const unsigned mask = fR->scale > 0 ? pr::scales()[fR->scale].mask : 0xFFF;
  const bool keyed = mask != 0xFFF;
  constexpr float PW = 16;  // the little piano at the left edge; the names sit to its right
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, RUL, KEYW, gb));
  c->drawRect(SkRect::MakeLTRB(0, RUL, KEYW, gb), fillP(pageC(0xff15171e)));
  int pTop = pitchAt(RUL), pBot = pitchAt(gb - 1);
  if (pBot > pTop) std::swap(pBot, pTop);
  std::vector<int> held = fR->heldPitches();
  const auto blackKey = [](int p) { int k = ((p % 12) + 12) % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; };
  for (int p = pBot; p <= pTop; ++p) {
    const float y = yOf(p);
    if (y + rowH < RUL || y > gb) continue;
    const bool blk = blackKey(p), down = p == pressedKey || std::find(held.begin(), held.end(), p) != held.end();
    c->drawRect(SkRect::MakeLTRB(0, y, PW, y + rowH), fillP(down ? x.th.accent : blk ? 0xff17181d : 0xffe9ebf1));
    c->drawLine(0, y + rowH - 0.5f, PW, y + rowH - 0.5f, lineP(pageC(0xff7d808c), 0.5f));
    if (rowH >= 8.5f) {
      const std::string nm = pr::noteName(p);
      const bool isRoot = keyed && ((p - fR->root) % 12 + 12) % 12 == 0;
      SkColor ink = isRoot ? pageC(0xff5a9bff) : blk ? pageC(0xff8d93a3) : pageC(0xffc9ced9);
      if (keyed && !pr::inScale(p, fR->root, mask)) ink = withAlpha(ink, 0.45f);
      const float fs = std::min(10.f, rowH - 1.5f);
      textAt(c, x, nm, KEYW - 5 - textW(x, nm, fs), y + rowH / 2 + fs * 0.36f, fs, ink, false, isRoot);
    }
  }
  c->restore();
  // Fold over the keys (where the ruler is)
  const SkRect fb = SkRect::MakeLTRB(0, 0, KEYW, RUL);
  c->drawRect(fb, fillP(pageC(0xff15171e)));
  if (fR->fold) c->drawRoundRect(fb.makeInset(4, 7), 6, 6, fillP(pageC(0x29ffd35a)));
  const char* fl = "Fold";
  textAt(c, x, fl, (KEYW - textW(x, fl, 10)) / 2, RUL / 2 + 4, 10, fR->fold ? pageC(kOnInk) : pageC(0xffaab1c0), false, true);
  c->drawLine(KEYW - 0.5f, 0, KEYW - 0.5f, bounds().height(), lineP(withAlpha(pageC(0xffffffff), 0.08f)));
}

}  // namespace fn::ui
