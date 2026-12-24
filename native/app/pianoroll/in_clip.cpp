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
#include "pianoroll/glide.h"
#include "pianoroll/note_calm.h"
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
    case Ic::Glide:  // a note that slides up to another row
      p.moveTo(P(1, 11)); p.lineTo(P(4.5f, 11)); p.cubicTo(P(8, 11), P(6, 3), P(9.5f, 3)); p.lineTo(P(13, 3));
      { SkPaint q = picStroke(ink, 2.4f); c->drawPath(p, q); }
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
    case Ic::Mirror:  // two shapes on both sides of a level line
      for (int i = 0; i < 5; ++i) c->drawLine(P(0.8f + i * 2.8f, 7), P(2.2f + i * 2.8f, 7), s);
      p.moveTo(P(2.5f, 4.6f)); p.lineTo(P(11.5f, 4.6f)); p.lineTo(P(11.5f, 0.9f)); p.close();
      c->drawPath(p, f);
      { SkPath q; q.moveTo(P(2.5f, 9.4f)); q.lineTo(P(11.5f, 9.4f)); q.lineTo(P(11.5f, 13.1f)); q.close(); c->drawPath(q, s); }
      break;
    case Ic::Reverse:  // the same on both sides of an upright one
      for (int i = 0; i < 5; ++i) c->drawLine(P(7, 0.8f + i * 2.8f), P(7, 2.2f + i * 2.8f), s);
      p.moveTo(P(4.6f, 2.5f)); p.lineTo(P(4.6f, 11.5f)); p.lineTo(P(0.9f, 11.5f)); p.close();
      c->drawPath(p, f);
      { SkPath q; q.moveTo(P(9.4f, 2.5f)); q.lineTo(P(9.4f, 11.5f)); q.lineTo(P(13.1f, 11.5f)); q.close(); c->drawPath(q, s); }
      break;
    case Ic::Legato:  // notes that touch, under a slur
      p.moveTo(P(1.5f, 5)); p.cubicTo(P(3.5f, 1), P(10.5f, 1), P(12.5f, 5));
      c->drawPath(p, s);
      c->drawRect(SkRect::MakeXYWH(L + 1, T + 8, 5.6f, 3.6f), f);
      c->drawRect(SkRect::MakeXYWH(L + 7.4f, T + 8, 5.6f, 3.6f), f);
      break;
    case Ic::Longer:  // a long bar over a short one
      c->drawRect(SkRect::MakeXYWH(L + 1, T + 2.6f, 5.5f, 3.2f), fillP(withAlpha(ink, 0.45f)));
      c->drawRect(SkRect::MakeXYWH(L + 1, T + 8.2f, 12, 3.2f), f);
      break;
    case Ic::Shorter:
      c->drawRect(SkRect::MakeXYWH(L + 1, T + 2.6f, 12, 3.2f), fillP(withAlpha(ink, 0.45f)));
      c->drawRect(SkRect::MakeXYWH(L + 1, T + 8.2f, 5.5f, 3.2f), f);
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
    case Ic::Fold:  // rows pushed together
      c->drawLine(P(1.5f, 7), P(12.5f, 7), s);
      p.moveTo(P(4.5f, 2)); p.lineTo(P(7, 4.5f)); p.lineTo(P(9.5f, 2));
      p.moveTo(P(4.5f, 12)); p.lineTo(P(7, 9.5f)); p.lineTo(P(9.5f, 12));
      c->drawPath(p, s);
      break;
    case Ic::Down:
      p.moveTo(P(4, 5.5f)); p.lineTo(P(7, 8.5f)); p.lineTo(P(10, 5.5f));
      c->drawPath(p, s);
      break;
    case Ic::Loop:
      p.moveTo(P(9.5f, 1)); p.lineTo(P(12, 3.5f)); p.lineTo(P(9.5f, 6));
      p.moveTo(P(12, 3.5f)); p.lineTo(P(4, 3.5f)); p.cubicTo(P(2, 3.5f), P(1.5f, 5), P(1.5f, 7));
      p.moveTo(P(4.5f, 13)); p.lineTo(P(2, 10.5f)); p.lineTo(P(4.5f, 8));
      p.moveTo(P(2, 10.5f)); p.lineTo(P(10, 10.5f)); p.cubicTo(P(12, 10.5f), P(12.5f, 9), P(12.5f, 7));
      c->drawPath(p, s);
      break;
    case Ic::Keys:  // three piano keys
      c->drawRoundRect(SkRect::MakeXYWH(L + 1.5f, T + 2, 11, 10), 1.2f, 1.2f, s);
      c->drawRect(SkRect::MakeXYWH(L + 4, T + 2, 2, 5.5f), f); c->drawRect(SkRect::MakeXYWH(L + 8, T + 2, 2, 5.5f), f);
      c->drawLine(P(5, 7.5f), P(5, 12), s); c->drawLine(P(9, 7.5f), P(9, 12), s);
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
// other clips behind the notes (Shift-click in the arrangement)

bool PianoRoll::ghosted(const std::string& tid, const song::Clip& c) const {
  if (!c.midi || edits(c.id)) return false;
  if (!inClip && behind.count(c.id)) return true;  // it has a tab in the window
  const auto [a, z] = span();
  const double off = songOff();
  return c.start < z + off && c.start + c.len > a + off && (inClip ? behind.count(c.id) : ghostTracks.count(tid)) > 0;
}

bool PianoRoll::canPick(const std::string& id) const {
  int t, c;
  return inClip && isOpen() && !stepClip && !id.empty() && !edits(id) && fS->song() && fS->song()->findClip(id, t, c);
}

void PianoRoll::pickBehind(const std::string& id) {
  if (!canPick(id)) return;
  song::Song* S = fS->song();
  const std::vector<std::string> ids = S->chainOf(id);  // repeats are one clip
  if (behind.count(id)) {
    for (const std::string& k : ids) behind.erase(k);
  } else {
    bool meets = false;
    const double from = span().first + songOff(), till = span().second + songOff();
    for (const std::string& k : ids) {
      int t, c;
      if (edits(k) || !S->findClip(k, t, c)) continue;
      const song::Clip& o = S->tracks[t].clips[c];
      meets |= o.start < till && o.start + o.len > from;
    }
    if (!meets) {  // it would be drawn where it plays: outside this clip
      if (window()) window()->notify("That clip plays at another time than this one, so there is nothing to show behind the notes.", 0);
      return;
    }
    for (const std::string& k : ids) if (!edits(k)) behind.insert(k);
    for (PrCanvas* c : canvases()) c->showBehind();
  }
  fCanvas->foldCalc();
  fCanvas->invalidate();
  drawAll();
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
  if (fR->drums()) { padCalc(); return; }
  if (!fR->fold) return;
  bool has[128] = {};
  if (!fR->packed())  // the rows of the key, plus every row that holds a note
    for (int p = 0; p < 128; ++p) has[p] = pr::inScale(p, fR->root, pr::scales()[fR->scale].mask);
  for (const pr::Note& n : fR->notes) {
    if (!rowMine(n)) continue;
    has[std::clamp(n.p, 0, 127)] = true;
    if (pr::hasGlide(n)) for (const pr::GlidePt& g : pr::glideOf(n)) has[std::clamp(n.p + (int)std::lround(g.v), 0, 127)] = true;  // the rows it slides to
  }
  if (const song::Song* S = fR->screen()->song(); S && fR->anyGhosts())  // the rows of the notes behind them too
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
  if (!S || !S->findClip(own().clipId, t, k)) return false;
  ArrTimeline::clipFace(c, th, r, S->tracks[t], S->tracks[t].clips[k], true);
  fGround = clipGround(th, S->tracks[t], S->tracks[t].clips[k]);
  if (!th.lk) return th.light;  // a light theme paints clips pale
  const SkColor body = mix(th.clipCol(S->tracks[t].color), th.lkLane, ArrTimeline::clipFill(th, false, true));
  return 0.299f * SkColorGetR(body) + 0.587f * SkColorGetG(body) + 0.114f * SkColorGetB(body) > 118;
}

void PrCanvas::drawClipTop(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float W = bounds().width();
  const PianoRoll::Part& me = own();
  const SkColor col = me.color;
  // the clip's name strip (the arrangement's light strip of the open clip): name left, "N notes · B bars" right
  const SkRect strip = SkRect::MakeLTRB(KEYW, 0, W, RUL0);
  c->drawRect(strip, fillP(mix(col, pageC(0xffffffff), 0.45f)));
  std::string name = "Clip";
  const song::SigMap flat, &sigs = fR->screen()->song() ? fR->screen()->song()->sigs : flat;
  if (song::Song* S = fR->screen()->song()) {
    int ti, ci;
    if (S->findClip(me.clipId, ti, ci) && !S->tracks[ti].clips[ci].name.empty()) name = S->tracks[ti].clips[ci].name;
  }
  const size_t count = (size_t)std::count_if(fR->notes.begin(), fR->notes.end(), [&](const pr::Note& n) { return mine(n); });
  const std::string info = std::to_string(count) + (count == 1 ? " note · " : " notes · ") + barsText(sigs.barsIn(me.start, me.start + me.len));
  const float iw = textW(x, info, 9.5f);
  c->save();
  c->clipRect(strip);
  textAt(c, x, name, KEYW + 5, RUL0 - 5, 11, pageC(0xff0b0c10), false, true);
  if (W - KEYW > iw + textW(x, name, 11) + 24) textAt(c, x, info, W - iw - 7, RUL0 - 5, 9.5f, withAlpha(pageC(0xff0b0c10), 0.6f));
  c->restore();
}

}  // namespace fn::ui
