// Fortuan Native (task NUI stage 10b): the rest of the piano roll. Quantize to a groove or another track's hits,
// pressure curves, editing inside the zoomed clip, step sequencer clips, follow tracks and the arrangement's chord lane
// row, loop-record takes, and the piano roll's settings kept in Prefs. See piano_roll.h and docs/native-ui/pianoroll.md.
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>

#include "core/ui/win_tab.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "edits.h"
#include "frame/json.h"
#include "arrange/takes.h"
#include "pianoroll/note_bars.h"
#include "pianoroll/piano_roll.h"
#include "pianoroll/select_box.h"
#include "song/knobs.h"
#include "yoga/Yoga.h"

namespace fn::ui {
using fm::Value;

namespace {
fm::KeyId K(const char* k) { return fm::key(k); }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, K(k), std::move(v)); }
Value without(const Value& o, const char* k) { return fm::objWithout(o, K(k)); }
double num(const Value& v, double d = 0) { return v.isNum() && std::isfinite(v.num()) ? v.num() : d; }
std::vector<Value> items(const Value& a) { std::vector<Value> r; for (size_t i = 0; i < a.size(); ++i) r.push_back(a.at(i)); return r; }
double ptAt(const Value& pts, double t, double def) {
  size_t k = pts.size();
  if (!k) return def;
  auto P = [&](size_t i, int j) { Value q = pts.at(i).at(j); return q.isNum() ? q.num() : 0.0; };
  if (t <= P(0, 0)) return P(0, 1);
  for (size_t i = 1; i < k; ++i)
    if (t < P(i, 0)) return P(i - 1, 1) + (P(i, 1) - P(i - 1, 1)) * ((t - P(i - 1, 0)) / std::max(1e-6, P(i, 0) - P(i - 1, 0)));
  return P(k - 1, 1);
}
}  // namespace

// =====================================================================================================================
// Quantize to a track
std::vector<std::pair<std::string, std::string>> PianoRoll::hitTracks() const {
  std::vector<std::pair<std::string, std::string>> r;
  song::Song* S = fS->song();
  if (!S) return r;
  for (const auto& t : S->tracks) {
    if (t.id == trackId) continue;
    for (const auto& c : t.clips) if (c.midi && !c.notes.empty()) { r.push_back({t.id, t.name}); break; }
  }
  return r;
}

void PianoRoll::prepareQuantize() {
  q.base = songOff();
  q.hits.clear();
  q.bpm = fS->song() ? std::max(1.0, fS->song()->tempo.bpmAt(clipStart)) : 120;
  song::Song* S = fS->song();
  if (q.src != 2 || !S) return;
  int ti = S->trackIndex(q.tk);
  if (ti < 0) { auto h = hitTracks(); if (h.empty()) return; q.tk = h[0].first; ti = S->trackIndex(q.tk); }
  q.hits = hitsOf(q.tk);
}

std::vector<double> PianoRoll::hitsOf(const std::string& id) const {  // where the notes of a track start, in the beats of `notes`
  std::vector<double> r;
  const song::Song* S = fS->song();
  const int ti = S ? S->trackIndex(id) : -1;
  if (ti < 0) return r;
  for (const auto& c : S->tracks[(size_t)ti].clips) {
    if (!c.midi) continue;
    const double og = c.start - c.off;
    for (const auto& n : S->clipNotes(c.id))
      if (!n.m && n.s >= c.off - 1e-6 && n.s < c.off + c.len) r.push_back(og + n.s - songOff());
  }
  std::sort(r.begin(), r.end());
  return r;
}

// =====================================================================================================================
// pressure curves
std::vector<double> PianoRoll::pressureOf(int idx) const {
  std::vector<double> v(33, 1.0);
  if (idx < 0 || idx >= (int)notes.size() || !notes[idx].raw.isObj()) return v;
  Value pp = notes[idx].raw.get("nex").get("pp");
  if (!pp.size()) return v;
  for (int i = 0; i <= 32; ++i) v[i] = ptAt(pp, i / 32.0, 1);
  return v;
}

void PianoRoll::setPressure(int idx, const std::vector<double>& v) {
  if (idx < 0 || idx >= (int)notes.size() || v.size() < 2) return;
  pr::Note& n = notes[idx];
  Value raw = n.raw.isObj() ? n.raw : fm::emptyObj();
  Value nex = raw.get("nex").isObj() ? raw.get("nex") : fm::emptyObj();
  // keep only the corners of the line (points where the slope changes), the page's pp [[t, 0..1]]
  std::vector<Value> pts;
  const size_t L = v.size() - 1;
  for (size_t i = 0; i <= L; ++i) {
    if (i > 0 && i < L && std::fabs((v[i] - v[i - 1]) - (v[i + 1] - v[i])) < 1e-3) continue;
    pts.push_back(fm::makeArr({Value::num(std::round(i * 1e4 / L) / 1e4), Value::num(std::round(std::clamp(v[i], 0.0, 1.0) * 1e3) / 1e3)}));
  }
  bool flat = true;
  for (double x : v) if (std::fabs(x - 1) > 1e-3) flat = false;
  nex = flat ? without(nex, "pp") : with(nex, "pp", fm::makeArr(std::move(pts)));
  n.raw = nex.size() ? with(raw, "nex", nex) : without(raw, "nex");
}

// =====================================================================================================================
// in clip (PIC design A)
SkRect PianoRoll::clipBox() const {
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || clipId.empty() || !S->findClip(clipId, ti, ci) || S->tracks[ti].hidden) return SkRect::MakeEmpty();
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const ArrView& v = fS->view();
  const auto& c = S->tracks[ti].clips[ci];
  float x0 = tl.left() + float((c.start - v.x0) * v.ppb), x1 = tl.left() + float((c.start + c.len - v.x0) * v.ppb);
  float y0 = tl.top() + fS->rowTop(ti) - v.y0;
  return SkRect::MakeLTRB(x0 - ar.left(), y0 - ar.top(), x1 - ar.left(), y0 + fS->rowHeight(ti) - ar.top());
}

namespace {
void setAbs(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  if (w >= 0) v->width(w); else YGNodeStyleSetWidthAuto(v->node());
  if (h >= 0) v->height(h);
}
void setFlow(View* v) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeRelative);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, YGUndefined);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, YGUndefined);
  YGNodeStyleSetWidthAuto(v->node());
  YGNodeStyleSetHeightAuto(v->node());
}
constexpr float kPicH = 120;  // in clip: the least box height (the track grows to fit)
}  // namespace

void PianoRoll::setHost(bool clip) {
  if (clip && slotClip) return;  // a slot's loop is not in the timeline
  const bool was = inClip;
  inClip = clip;
  fPlacedH = fPicCut = fPicZoom = 0;
  if (inClip) { link = true; velLane = false; keysOn = chordMatch; }  // the editor's own keys have no button here
  else {
    clips = false;
    setUnder(0);
    if (was) { link = false; velLane = true; }  // the window has its own zoom, and room for the velocity lane
    if (!behind.empty()) {  // notes shown behind get a tab; a sound has no place in the window
      std::erase_if(behind, [&](const std::string& id) { return !fits(id); });
      fS->timeline()->invalidate();
    }
  }
  waveTouch();
  if (window()) window()->invalidateWin(winArea().makeOutset(18, 18));  // where it was
  hostLook();
  rehome();
  if (inClip) glassFor();
  if (was != clip && isOpen()) startFold();
  if (isOpen()) useCanvases();
  fCanvas->foot = 0;
  fCanvas->foldCalc();
  refreshBar();
  if (inClip && isOpen() && window()) { relayout(); window()->layoutNow(); }  // the zoom fits the room there is now
  rowFollow();
  place();
  if (isOpen()) for (PrCanvas* c : canvases()) { c->needFit = true; c->invalidate(); }
  relayout();
  settingsChanged();
}

void PianoRoll::rowFollow() {
  const bool on = inClip && !clipId.empty() && !hidden();
  fS->picFollow(on ? track : -1, on ? clipId : std::string(), on ? partIds() : std::vector<std::string>{});
  if (!on || fS->picMoving()) fTrackBoxes->setHidden(true);  // they come when the track has grown
}

void PianoRoll::coverClip(std::vector<SkRRect>& out) const {
  const SkRect all = winArea();
  auto put = [&](SkRect r) { if (!clips || r.intersect(all)) out.push_back(SkRRect::MakeRect(r)); };
  if (!fSteps->hidden()) put(fSteps->winRect());  // a step clip's columns are not the arrangement's time
  for (const PrCanvas* k : canvases()) {
    if (k->hidden()) continue;
    const SkRect c = k->winRect();
    const float s = k->winScale();
    put(SkRect::MakeXYWH(c.left(), c.top(), k->KEYW * s, c.height()));
    if (const SkRect b = k->velBtn(); !b.isEmpty()) put(SkRect::MakeXYWH(c.left() + b.left() * s, c.top() + b.top() * s, b.width() * s, b.height() * s));
  }
  if (const SkRect b = fSelBar->barRect(); !b.isEmpty()) put(b);
  put(fBar->winRect());
}

void PianoRoll::roomChanged(float w) {
  if (!inClip) { windowRoom(); return; }
  const float h = fS->timeline()->winRect().height();
  if ((w == fRoomW && h == fRoomH) || fS->picMoving()) return;  // the end of the opening zoom places it
  fRoomW = w;
  fRoomH = h;
  place();
}

// the boxes inside the open track, under its own controls. While the row is cut by the view's top they stand at its edge
void PianoRoll::placeTrackBoxes(float keysLeft) {
  ArrHeaders* h = fS->headers();
  const SkRect hr = h->winRect();
  const float top = fS->rowTop(track) - fS->view().y0, foot = std::min(top + fS->rowHeight(track), h->bounds().height());
  const float y = std::max(h->controlsFoot(track) + 6, 4.f), x = h->boxLeft(track);
  const float w = std::min(h->bounds().width() - 21, keysLeft - hr.left() - 4) - x, room = foot - 8 - y;
  const float ht = w < 120 || room < 40 ? 0 : fTrackBoxes->lay(w, room);
  fTrackBoxes->setHidden(ht <= 0);
  if (ht > 0) setAbs(fTrackBoxes, x, y, w, ht);
}

void PianoRoll::place() {
  if (!inClip) { placeWindow(); return; }
  if (clipId.empty() || hidden() || fS->picMoving()) return;  // on its way there: it is laid out for the end already
  if (several()) { placeSeveral(); return; }
  SkRect b = clipBox();
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const float tlL = tl.left() - ar.left(), tlR = tl.right() - ar.left(), tlT = tl.top() - ar.top();
  if (b.isEmpty()) b = SkRect::MakeXYWH(tlL + 40, tlT + 40, 400, 46);
  // the canvas: keys just left of the clip start (never left of the timeline), the clip's width (room for short clips)
  const float KW = fCanvas->KEYW;
  float cL = std::max(tlL - KW, b.left() - KW);
  float cR = std::min(tlR, std::max(b.right(), cL + KW + 240));
  if (cR - cL < KW + 240) cL = std::max(tlL - KW, cR - KW - 240);
  const float cW = cR - cL;
  // a track zoomed taller than the view: the box is the part of it from the view's top on
  const float full = std::max(kPicH, b.height()), cut = std::min(std::max(0.f, tlT - b.top()), full - std::min(full, 220.f));
  float H = full - cut;
  // the canvas is the clip: from its top (the name strip is drawn by the canvas) down to its foot or the view's
  const float bottom = tl.bottom() - ar.top();
  float cT = std::max(tlT, b.top() + cut);
  H = std::max(std::min(H, bottom - cT), std::min(H, 220.f));
  if (cT + H > bottom) cT = std::max(tlT, bottom - H);  // only its top is in view: the editor moves up
  // The editor belongs to its clip (Ilja, 23 Dec 2026): while enough of the clip is in view its keys and bars stay in view
  // with it; past that all of it goes on with the clip as one piece, out of the view and back.
  const float least = std::min(240.f, tlR - tlL), leastH = std::min({full, 220.f, bottom - tlT});
  const float outL = std::max(b.right(), b.left() + least) - least - tlL, outR = b.left() + least - tlR;
  const float outT = b.top() + full - leastH - tlT, outB = b.top() + leastH - bottom;
  const float dx = outL < 0 ? outL : std::max(0.f, outR), dy = outT < 0 ? outT : std::max(0.f, outB);
  // the bar is the clip's foot, as wide as the clip; one too narrow for its keys has them reach over its neighbours
  const float chH = H - kClipBar;  // the notes'
  const float barW = fBar->layClip(cR - cL - KW, std::max(cR, tlR) - std::min(tlL - KW, cL));
  const float bx = std::max(std::min(cL + KW, std::max(cR, tlR) - barW), std::min(tlL - KW, tlR - barW));
  fCanvas->foot = 0;
  // the overlay spans the canvas and the bar; it is transparent to the pointer elsewhere (hitSelf)
  const float L = std::min(cL, bx), R = std::max(cR, bx + barW), T = std::max(0.f, cT), top = cT - T;
  const float B = cT + H;
  YGNodeStyleSetPosition(node(), YGEdgeLeft, L + dx);
  YGNodeStyleSetPosition(node(), YGEdgeTop, T + dy);
  width(R - L);
  height(B - T);
  // on its way out it goes behind the tracks, the ruler and the devices: the keys, which stand on the tracks' edge, first
  clips = dx != 0 || dy != 0;
  if (clips) {
    const float w = R - L, h = B - T, foot2 = fS->timeline()->winArea().bottom() - ar.top();
    const float l = std::clamp(tlL - KW + std::clamp(-dx, 0.f, KW) - L - dx, 0.f, w), r = std::clamp(R + dx - tlR, 0.f, w - l);
    const float t = std::clamp(tlT - T - dy, 0.f, h), u = std::clamp(B + dy - foot2, 0.f, h - t);
    setUnder(-u, -l, -r, -t);
  } else setUnder(0);
  // task WLP5c: when the box changes height (the track grew; not where the view only cuts it off), the same pitch stays in the middle, so the
  // fitted notes never slide out of view (they did in build 288: fitted in the docked size, then the box shrank)
  const float k = fS->trackScale();
  if (fPlacedH > 0 && fPicZoom > 0 && k != fPicZoom) {  // the zoom changed the tracks: the keys by as much, in their place on the track
    float& row = fCanvas->rowH;
    if (row != fPicRow) fPicRowRaw = row;
    fPicRowRaw *= k / fPicZoom;
    fPicRow = std::clamp(fPicRowRaw, 4.f, fCanvas->maxRow());
    fCanvas->y0 = std::max(0.f, (fCanvas->y0 - fPicCut) * fPicRow / row + cut);
    row = fPicRow;
  } else if (fPlacedH > 0 && std::fabs(cut - fPicCut) > 0.01f) fCanvas->y0 = std::max(0.f, fCanvas->y0 + cut - fPicCut);
  else if (fPlacedH > 0 && std::fabs(full - fPlacedH) > 0.5f) fCanvas->y0 = std::max(0.f, fCanvas->y0 + (fPlacedH - full) / 2);
  fPlacedH = full;
  fPicCut = cut;
  fPicZoom = k;
  setAbs(fCanvas, cL - L, top, cW, chH);
  setAbs(fSelBar, cL - L, top, cW, chH);
  setAbs(fSteps, cL - L, top, cW, chH);
  setAbs(fBar, bx - L, top + chH, barW, kClipBar);
  placeTrackBoxes(cL + ar.left() + dx);
  relayout();
  // the notes line up with the arrangement: same points per beat, a song beat at the same x
  const ArrView& v = fS->view();
  fCanvas->ppb = v.ppb;
  fCanvas->x0 = v.x0 - songOff() - ((tl.left() - ar.left()) - cL - dx - KW) / v.ppb;
  fCanvas->invalidate();
  invalidate();
}

// =====================================================================================================================
// step clips
void PianoRoll::stepsChanged(const char* label) {
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return;
  const song::Clip* k = S->anyClip(clipId);
  if (!k) return;
  const song::Clip& c = *k;
  std::vector<pr::Note> ns = pr::stepsNotes(steps, c.off + c.len);
  Value sv = pr::stepsValue(steps);
  fCommitting = true;
  S->editClip(clipId, label, [&](Value& cv) {
    cv = with(cv, "steps", sv);
    cv = with(cv, "notes", song::Song::notesValue(ns));
    return true;
  });
  fCommitting = false;
  notes = S->clipNotes(clipId);
  sel.assign(notes.size(), 0);
  fS->timeline()->dropPictures();
  fS->edited(!slotClip);
  if (fSteps) fSteps->sync();
}

void PianoRoll::stepsToNormal() {
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return;
  S->editClip(clipId, "Make a normal clip", [](Value& cv) { cv = without(cv, "steps"); return true; });
  stepClip = false;
  loadNotes();
  fS->edited(!slotClip);
}

StepGrid::StepGrid(PianoRoll* r) : fR(r) {
  grow();
  clips = true;
  outset = 0;
  View* bar = add<View>();
  bar->row().alignItems(1).gap(4).padding(4, 8);
  bar->height(TOP);
  bar->add<Label>("Steps", 2, Label::Ink, 600)->width(LW - 16);
  for (int n : {16, 32, 64}) {
    Button* b = bar->add<Button>(std::to_string(n), [this, n] { fR->steps.n = n; fR->steps.fit(); fR->stepsChanged("Step count"); });
    b->tip = "How many steps the pattern has";
    fN.push_back(b);
  }
  bar->add<View>()->width(8);
  for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}}) {
    Button* b = bar->add<Button>(l, [this, v = v] { fR->steps.res = v; fR->stepsChanged("Step length"); });
    b->tip = "How long a step is";
    fRes.push_back(b);
  }
  bar->add<View>()->width(8);
  bar->add<Button>("Clear", [this] { for (auto& a : fR->steps.on) std::fill(a.begin(), a.end(), 0); fR->steps.cells.clear(); fR->stepsChanged("Clear steps"); })->tip = "Clear every step";
  bar->add<Button>("Edit as notes", [this] { fR->stepsToNormal(); })->tip = "Make it a normal MIDI clip: the notes stay, the step pattern goes";
}

void StepGrid::sync() {
  const int ns[] = {16, 32, 64};
  for (size_t i = 0; i < fN.size(); ++i) fN[i]->setOn(fR->steps.n == ns[i]);
  const double rs[] = {0.5, 0.25, 0.125};
  for (size_t i = 0; i < fRes.size(); ++i) fRes[i]->setOn(std::fabs(fR->steps.res - rs[i]) < 1e-9);
  invalidate();
}

SkRect StepGrid::cellRect(int r, int i) const {
  const float W = bounds().width() - LW - 8;
  const float cw = std::max(4.f, W / std::max(1, fR->steps.n));
  return SkRect::MakeXYWH(LW + i * cw, TOP + 4 + r * RH, cw - 2, RH - 3);
}

bool StepGrid::cellAt(SkPoint p, int& r, int& i) const {
  const float W = bounds().width() - LW - 8;
  const float cw = std::max(4.f, W / std::max(1, fR->steps.n));
  if (p.x() < LW || p.y() < TOP + 4) return false;
  r = (int)((p.y() - TOP - 4) / RH);
  i = (int)((p.x() - LW) / cw);
  return r >= 0 && r < (int)fR->steps.rows.size() && i >= 0 && i < fR->steps.n;
}

void StepGrid::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  c->drawRect(bounds(), fillP(fR->inClip ? th.panel : withAlpha(th.panel, 0.4f)));  // in the window its glass shows
  const auto& st = fR->steps;
  for (size_t r = 0; r < st.rows.size(); ++r) {
    SkRect lr = SkRect::MakeXYWH(6, TOP + 4 + r * RH, LW - 12, RH - 3);
    textAt(c, x, st.rows[r].nm, lr.left() + 2, lr.bottom() - 5, 10, th.ink);
    for (int i = 0; i < st.n; ++i) {
      SkRect cr = cellRect((int)r, i);
      const pr::Step* q = st.at((int)r, i);
      SkColor base = withAlpha(th.ink, (i / 4) % 2 ? 0.07f : 0.13f);
      c->drawRoundRect(cr, 2, 2, fillP(base));
      if (q) {
        SkRect lv = cr;
        lv.fTop = cr.bottom() - cr.height() * float(std::clamp(q->lv, 0.1, 1.0));
        c->drawRoundRect(lv, 2, 2, fillP(withAlpha(fR->color, q->ch < 1 ? 0.55f : 1.f)));
        if (q->ac) c->drawRect(SkRect::MakeXYWH(cr.left(), cr.top(), cr.width(), 2), fillP(pageC(0xffffffff)));
        if (q->sl) c->drawRect(SkRect::MakeXYWH(cr.right() - 3, cr.centerY() - 1, 5, 2), fillP(pageC(0xffffffff)));
        for (int k = 1; k < q->rt; ++k) c->drawRect(SkRect::MakeXYWH(cr.left() + cr.width() * k / q->rt, cr.top() + 3, 1, cr.height() - 6), fillP(withAlpha(0xff000000, 0.6f)));
      }
      if (i == playStep) c->drawRoundRect(cr.makeOutset(0.5f, 0.5f), 2, 2, lineP(th.ink));
    }
  }
}

bool StepGrid::pointer(const PointerEvent& e, SkPoint p) {
  auto& st = fR->steps;
  if (e.kind == PointerEvent::Down) {
    int r, i;
    fRow = fStep = -1;
    if (!cellAt(p, r, i)) return false;
    const pr::Step* q = st.at(r, i);
    if (e.button == 1) {  // right-click: the step's options
      if (!q) return true;
      std::vector<MenuItem> items;
      pr::Step cur = *q;
      auto set = [this, r, i](pr::Step s) { fR->steps.set(r, i, &s); fR->stepsChanged("Edit step"); };
      MenuItem ac; ac.label = "Accent"; ac.check = true; ac.checked = cur.ac; ac.run = [set, cur] { auto s = cur; s.ac = !s.ac; set(s); };
      MenuItem sl; sl.label = "Slide (holds into the next step)"; sl.check = true; sl.checked = cur.sl; sl.run = [set, cur] { auto s = cur; s.sl = !s.sl; set(s); };
      items.push_back(ac);
      items.push_back(sl);
      MenuItem ch; ch.label = "Chance";
      for (int pc : {100, 75, 50, 25}) { MenuItem m; m.label = std::to_string(pc) + " %"; m.check = true; m.checked = std::fabs(cur.ch * 100 - pc) < 0.5; m.run = [set, cur, pc] { auto s = cur; s.ch = pc / 100.0; set(s); }; ch.kids.push_back(m); }
      items.push_back(ch);
      MenuItem rt; rt.label = "Ratchet";
      for (int k = 1; k <= 4; ++k) { MenuItem m; m.label = k == 1 ? "1 hit" : std::to_string(k) + " hits"; m.check = true; m.checked = cur.rt == k; m.run = [set, cur, k] { auto s = cur; s.rt = k; set(s); }; rt.kids.push_back(m); }
      items.push_back(rt);
      items.push_back({"-"});
      MenuItem del; del.label = "Clear this step"; del.run = [this, r, i] { fR->steps.set(r, i, nullptr); fR->stepsChanged("Clear step"); };
      items.push_back(del);
      openMenu(*window(), items, {winRect().left() + p.x(), winRect().top() + p.y()});
      return true;
    }
    fRow = r; fStep = i; fY0 = p.y(); fMoved = false; fAdded = false;
    if (!q) { pr::Step s; st.set(r, i, &s); fAdded = true; fR->preview(st.rows[r].p, 0.75f, true); fR->preview(st.rows[r].p, 0, false); }
    fLv0 = st.at(r, i)->lv;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fRow >= 0) {
    if (std::fabs(p.y() - fY0) > 3) fMoved = true;
    if (fMoved) {
      pr::Step s = *st.at(fRow, fStep);
      s.lv = std::clamp(fLv0 - (p.y() - fY0) / 80.0, 0.05, 1.0);
      st.set(fRow, fStep, &s);
      invalidate();
    }
    return true;
  }
  if (e.kind == PointerEvent::Up && fRow >= 0) {
    if (!fMoved && !fAdded) st.set(fRow, fStep, nullptr);
    fR->stepsChanged(fAdded ? "Add step" : fMoved ? "Step level" : "Clear step");
    fRow = -1;
    return true;
  }
  return false;
}

// =====================================================================================================================
// follow tracks
int PianoRoll::followAll(bool force) {
  song::Song* S = fS->song();
  if (!S) return 0;
  const auto lane = S->chords();
  int written = 0;
  std::vector<std::string> paused;
  for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
    Value tv = S->trackValue((int)ti);
    if (!tv.get("chf").isObj()) continue;
    pr::Follow f = pr::followFrom(tv.get("chf"));
    if (f.m == "fit") {
      Value cs = tv.get("clips");
      std::vector<Value> out;
      bool any = false;
      for (size_t i = 0; i < cs.size(); ++i) {
        Value c = cs.at(i);
        const std::string id(c.get("id").str());
        if (!c.get("notes").isArr() || c.get("clnG").boolean() || c.get("steps").isObj()) { out.push_back(c); continue; }
        // the notes as written: kept beside the fitted ones; a hand edit since then becomes the new original
        std::vector<pr::Note> now = S->clipNotes(id), own = now;
        const bool ours = c.get("clnS").isArr() && std::string(c.get("clnH").str()) == pr::notesHash(now);
        if (ours) own = song::Song::notesFrom(c.get("clnS"));
        const double off = num(c.get("start")) - num(c.get("off"));
        std::vector<pr::Note> fit = own;
        const unsigned mask = scale > 0 ? pr::scales()[(size_t)scale].mask : 0;
        for (auto& n : fit) n.p = pr::fitNote(n.p, n.s + off, n.l, f.fs, lane, root, mask);
        const std::string h = pr::notesHash(fit);
        if (ours && h == pr::notesHash(now)) { out.push_back(c); continue; }
        c = with(c, "clnS", song::Song::notesValue(own));
        c = with(c, "notes", song::Song::notesValue(fit));
        c = with(c, "clnH", Value::str(h));
        out.push_back(c);
        any = true;
      }
      if (any) {
        S->editTrack((int)ti, "Fit to the chord lane", [&](Value& t) { t = with(t, "clips", fm::makeArr(std::move(out))); return true; });
        ++written;
      }
      continue;
    }
    if (f.p && !force) continue;
    if (lane.empty()) continue;
    const double from = S->sigs.barAt(lane.front().b);
    double to = from;
    for (const auto& k : lane) to = std::max(to, k.b + k.l);
    std::vector<pr::Note> ns = pr::followNotes(lane, f, from);
    const std::string h = pr::notesHash(ns);
    // the clip it wrote last time: a hand edit pauses following until Rebuild
    Value clips = tv.get("clips");
    int ci = -1;
    for (size_t i = 0; i < clips.size(); ++i) if (!f.cid.empty() && clips.at(i).get("id").str() == f.cid) ci = (int)i;
    if (ci >= 0 && !force) {
      Value c = clips.at(ci);
      std::string had = std::string(c.get("clnH").str());
      if (!had.empty() && pr::notesHash(S->clipNotes(f.cid)) != had) {
        f.p = true;
        Value fv = pr::followValue(f);
        S->editTrack((int)ti, "Follow paused", [&](Value& t) { t = with(t, "chf", fv); return true; });
        paused.push_back(S->tracks[ti].name);
        continue;
      }
      if (had == h && std::fabs(num(c.get("start")) - from) < 1e-9) continue;  // nothing new
    }
    f.p = false;
    if (f.cid.empty() || ci < 0) f.cid = fm::edits::newId();
    const std::string cid = f.cid;
    Value fv = pr::followValue(f), nv = song::Song::notesValue(ns);
    const double len = std::max(4.0, std::ceil((to - from) / 4 - 1e-9) * 4);
    S->editTrack((int)ti, "Follow the chord lane", [&](Value& t) {
      std::vector<Value> cs = items(t.get("clips"));
      Value c = fm::emptyObj();
      for (auto& x : cs) if (x.get("id").str() == cid) c = x;
      cs.erase(std::remove_if(cs.begin(), cs.end(), [&](const Value& x) { return x.get("id").str() == cid; }), cs.end());
      c = with(c, "id", Value::str(cid));
      if (!c.get("name").isStr()) c = with(c, "name", Value::str("Chords · " + f.m));
      c = with(c, "start", Value::num(from));
      c = with(c, "len", Value::num(len));
      c = with(c, "off", Value::num(0));
      c = with(c, "notes", nv);
      c = with(c, "clnG", Value::boolean(true));
      c = with(c, "clnH", Value::str(h));
      cs.push_back(c);
      t = with(t, "clips", fm::makeArr(std::move(cs)));
      t = with(t, "chf", fv);
      return true;
    });
    ++written;
  }
  if (!paused.empty() && window()) window()->notify("Following paused on " + paused[0] + (paused.size() > 1 ? " and others" : "") + ": its clip was edited by hand. Track menu > Follow the chord lane > Rebuild.", 1);
  if (written) { fS->timeline()->dropPictures(); fS->edited(true); }
  return written;
}

void PianoRoll::chordLaneChanged() {
  song::Song* S = fS->song();
  if (S) lane = S->chords();
  followAll();
  if (fS->chordRow) { fS->chordRow->invalidate(); fS->updateChordRow(); }
  if (fCanvas) fCanvas->invalidate();
  refreshChords();
}

void PianoRoll::leaveFollow(int ti, const char* label) {
  song::Song* S = fS->song();
  std::map<std::string, std::string> now;
  Value cs = S->trackValue(ti).get("clips");
  for (size_t i = 0; i < cs.size(); ++i) if (cs.at(i).get("clnS").isArr()) { const std::string id(cs.at(i).get("id").str()); now[id] = pr::notesHash(S->clipNotes(id)); }
  S->editTrack(ti, label, [&](Value& t) {
    std::vector<Value> out;
    for (auto c : items(t.get("clips"))) {
      if (c.get("clnS").isArr() && now[std::string(c.get("id").str())] == std::string(c.get("clnH").str())) c = with(c, "notes", c.get("clnS"));
      for (const char* k : {"clnS", "clnG", "clnH"}) if (!c.get(k).isNull()) c = without(c, k);
      out.push_back(c);
    }
    t = without(with(t, "clips", fm::makeArr(std::move(out))), "chf");
    return true;
  });
}

char ArrChordRow::part(const pr::Lane& l, float px, int& i) const {
  const ArrView& v = fS->view();
  for (i = (int)l.size() - 1; i >= 0; --i) {
    const float a = float((l[(size_t)i].b - v.x0) * v.ppb), z = float((l[(size_t)i].b + l[(size_t)i].l - v.x0) * v.ppb);
    if (px < a - 1 || px > z + 1) continue;
    const float ed = std::min(6.f, (z - a) / 4);
    return px >= z - ed ? 'r' : px <= a + ed ? 'l' : 'c';
  }
  return 0;
}

void ArrChordRow::sound(bool on) {
  if (!on) {
    for (int q : fHeld) fS->engine().note(fHeldTrack, false, q, 0);
    fHeld.clear();
    return;
  }
  song::Song* S = fS->song();
  if (fIdx < 0 || fS->selTrack < 0 || fS->selTrack >= (int)S->tracks.size()) return;
  fHeldTrack = S->tracks[(size_t)fS->selTrack].id;
  fHeld = pr::chordPitches(fBase[(size_t)fIdx].r, fBase[(size_t)fIdx].q, 48);
  for (int q : fHeld) fS->engine().note(fHeldTrack, true, q, 0.75f);
}

void ArrChordRow::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const float W = area().right(), X = area().left(), H = bounds().height();
  c->drawRect(area(), fillP(mix(th.panel, deep(th), 0.25f)));
  c->drawLine(X, H - 0.5f, W, H - 0.5f, lineP(withAlpha(th.line, 0.6f)));
  chordsDrawn = 0;
  song::Song* S = fS->song();
  if (!S) return;
  const ArrView& v = fS->view();
  PianoRoll* R = fS->pianoRoll();
  const pr::Lane lane = fMoved && fMode != 'n' ? fShow : S->chords();
  const pr::Key7 k7 = R->laneKey7();
  static const SkColor kJob[] = {0xff3ecf8e, 0xff4c8dff, 0xfff59f4c, 0xffb583ff};  // home, away, tension, outside the key
  for (size_t i = 0; i < lane.size(); ++i) {
    const auto& k = lane[i];
    float a = std::max(X - 4, float((k.b - v.x0) * v.ppb)), z = std::min(W + 4, float((k.b + k.l - v.x0) * v.ppb));
    if (z <= a + 1) continue;
    ++chordsDrawn;
    const SkColor col = kJob[pr::chordJob(k7, k)];
    const bool on = (int)i == R->chordSel;
    SkRect r = SkRect::MakeLTRB(a + 1, 2, z - 1, H - 3);
    c->drawRoundRect(r, 3, 3, fillP(withAlpha(col, on ? 0.42f : 0.22f)));
    c->drawRoundRect(r.makeInset(0.5f, 0.5f), 3, 3, lineP(on ? 0xffffffff : withAlpha(col, 0.8f)));
    c->drawRect(SkRect::MakeXYWH(r.left(), 2, 2.5f, H - 5), fillP(col));
    if (r.width() > 14) {
      c->save();
      c->clipRect(r);
      const std::string nm = pr::chordName(k.r, k.q);
      const float tx = std::max(r.left(), 0.f) + 7, tw = textW(x, nm, 10);
      textAt(c, x, nm, tx, H - 7, 10, th.ink);
      if (r.width() > 64) textAt(c, x, pr::roman(k7, k), tx + tw + 7, H - 7, 10, th.mut);
      c->restore();
    }
  }
  if (fMode == 'n' && fNew.l > 0) {
    const float a = float((fNew.b - v.x0) * v.ppb), z = float((fNew.b + fNew.l - v.x0) * v.ppb);
    c->drawRoundRect(SkRect::MakeLTRB(a + 1.5f, 2.5f, z - 1.5f, H - 3.5f), 3, 3, lineP(0xccffffff));
  } else if (lane.empty()) textAt(c, x, "Chord lane: double-click to add a chord, right-click for progressions and tracks that follow", 6, H - 7, 10, th.mut);
}

bool ArrChordRow::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return false;
  PianoRoll* R = fS->pianoRoll();
  const ArrView& v = fS->view();
  const double sb = v.x0 + p.x() / v.ppb;
  const bool free = e.mods & (kAlt | kShift);
  const SkPoint at{winRect().left() + p.x(), winRect().top() + p.y()};
  if (e.kind == PointerEvent::Down) {
    if (e.button == 1) { focus(); R->chordMenu(at, std::max(0.0, sb)); return true; }
    if (e.button != 0) return true;
    focus();
    fBase = S->chords();
    fMoved = false;
    fX0 = p.x();
    fMode = part(fBase, p.x(), fIdx);
    if (e.clicks >= 2) {
      const bool there = fMode != 0;
      fMode = 0;
      const int i = there ? fIdx : R->addChord(sb);
      if (i >= 0) R->chordPick(at, i);
      return true;
    }
    R->chordSel = fIdx;
    R->refreshChords();
    if (fMode) {
      fGrab = sb - fBase[(size_t)fIdx].b;
      sound(true);
    } else {
      fMode = 'n';
      fNew = {};
      fNew.l = 0;
      fA = std::max(0.0, fS->snapBeat(sb, free));
    }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fMode) {
    if (!fMoved && std::fabs(p.x() - fX0) < 3) return true;
    fMoved = true;
    const double s = std::max(0.0, fS->snapBeat(sb, free));
    if (fMode == 'n') {
      fNew.b = std::min(fA, s);
      fNew.l = std::fabs(s - fA);
    } else {
      const pr::LaneChord o = fBase[(size_t)fIdx];
      pr::LaneChord c = o;
      if (fMode == 'c') c.b = std::max(0.0, fS->snapBeat(sb - fGrab, free));
      else if (fMode == 'r') c.l = std::max(1.0, s - o.b);
      else { c.b = std::min(o.b + o.l - std::min(1.0, o.l), s); c.l = o.b + o.l - c.b; }
      pr::Lane rest = fBase;
      rest.erase(rest.begin() + fIdx);
      fShow = pr::lanePlace(rest, c);
      R->chordSel = pr::laneFind(fShow, c.b);
    }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    sound(false);
    const char m = fMode;
    fMode = 0;
    if (m == 'n' && fNew.l > 1e-3) {
      pr::LaneChord c = pr::degree(R->laneKey7(), 1);
      for (const auto& k : fBase) if (k.b < fNew.b) { c.r = k.r; c.q = k.q; }
      c.b = fNew.b;
      c.l = fNew.l;
      R->writeLane(pr::lanePlace(fBase, c), "Add chord", c.b);
      R->chordPick(at, R->chordSel);
    } else if (m && m != 'n' && fMoved && R->chordSel >= 0) {
      const double b = fShow[(size_t)R->chordSel].b;
      R->writeLane(fShow, m == 'c' ? "Move chord" : "Chord length", b);
    }
    fMoved = false;
    invalidate();
    return true;
  }
  return e.kind == PointerEvent::Move;
}

bool ArrChordRow::key(const KeyEvent& e) {
  if (!e.down || (e.mods & (kPrimary | kAlt)) || !fS->song()) return false;
  PianoRoll* R = fS->pianoRoll();
  const pr::Lane l = fS->song()->chords();
  const int i = R->chordSel, n = (int)l.size();
  static const Key kDeg[] = {Key::Num1, Key::Num2, Key::Num3, Key::Num4, Key::Num5, Key::Num6, Key::Num7};
  if (e.key == Key::Escape && i >= 0) R->chordSel = -1;
  else if ((e.key == Key::Right || e.key == Key::Left) && n) R->chordSel = std::clamp(i + (e.key == Key::Right ? 1 : -1), 0, n - 1);
  else if (i < 0 || i >= n) return false;
  else if (e.key == Key::Delete || e.key == Key::Backspace) R->deleteChord(i);
  else {
    int d = 0;
    while (d < 7 && e.key != kDeg[d]) ++d;
    if (d == 7) return false;
    pr::LaneChord c = l[(size_t)i];
    const pr::LaneChord k = pr::degree(R->laneKey7(), d + 1);
    c.r = k.r;
    c.q = k.q;
    R->setLaneChord(i, c, "Change chord");
  }
  R->refreshChords();
  invalidate();
  return true;
}

// =====================================================================================================================
// the arrangement's menus
void PianoRoll::trackMenuMore(int ti, std::vector<MenuItem>& out, double beat) {
  song::Song* S = fS->song();
  if (!S || ti < 0 || ti >= (int)S->tracks.size()) return;
  const song::Track& t = S->tracks[ti];
  Value tv = S->trackValue(ti);
  const bool inst = !t.group && !t.bus && t.kind != "audio";
  if (inst) {
    MenuItem st; st.label = "Add step sequencer clip here";
    st.run = [this, ti, beat] {
      song::Song* S = fS->song();
      const double at = S->sigs.pos(beat < 0 ? std::max(0.0, fS->cursor()) : beat).start;
      std::string id = S->addMidiClip(ti, at, 4);
      if (id.empty()) return;
      unsigned mask = scale > 0 ? pr::scales()[scale].mask : 0;
      std::string nm = S->tracks[ti].name;
      const std::string kind(S->trackValue(ti).get("inst").get("preset").str());
      const bool drums = song::playsAsKit(kind, nm) || kind == "kick" || kind == "perc" || nm.find("kick") != std::string::npos;
      pr::Steps s = pr::newSteps(drums, root, mask);
      Value sv = pr::stepsValue(s);
      S->editClip(id, "Add step sequencer clip", [&](Value& c) { c = with(with(c, "steps", sv), "name", Value::str("Steps")); return true; });
      fS->edited();
      fS->openPianoRoll(id);
    };
    out.push_back(st);
    // follow the chord lane (t.chf)
    pr::Follow f = pr::followFrom(tv.get("chf"));
    const bool on = tv.get("chf").isObj();
    MenuItem fo; fo.label = "Follow the chord lane";
    auto setF = [this, ti](std::optional<pr::Follow> nf, const char* label) {
      song::Song* S = fS->song();
      if (!nf) { leaveFollow(ti, label); fS->timeline()->dropPictures(); fS->edited(true); refreshChords(); return; }
      S->editTrack(ti, label, [&](Value& t) { t = with(t, "chf", pr::followValue(*nf)); return true; });
      followAll(true);
      refreshChords();
    };
    MenuItem off; off.label = "Off"; off.check = true; off.checked = !on; off.run = [setF] { setF(std::nullopt, "Stop following"); };
    fo.kids.push_back(off);
    for (auto [m, l] : std::vector<std::pair<const char*, const char*>>{{"chords", "Chords"}, {"bass", "Bass (the roots)"}, {"arp", "Arpeggio"}}) {
      MenuItem x; x.label = l; x.check = true; x.checked = on && f.m == m;
      x.run = [setF, f, m = std::string(m)] { pr::Follow g = f; g.m = m; g.p = false; setF(g, "Follow the chord lane"); };
      fo.kids.push_back(x);
    }
    fo.kids.push_back({"-"});
    MenuItem rh; rh.label = "Rhythm"; rh.disabled = !on;
    for (auto [l, r] : std::vector<std::pair<const char*, double>>{{"Held (one per chord)", 0}, {"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}}) {
      MenuItem x; x.label = l; x.check = true; x.checked = on && std::fabs(f.r - r) < 1e-9;
      x.run = [setF, f, r = r] { pr::Follow g = f; g.r = r; setF(g, "Follow rhythm"); };
      rh.kids.push_back(x);
    }
    fo.kids.push_back(rh);
    MenuItem oc; oc.label = "Octave"; oc.disabled = !on;
    for (int o = 1; o <= 5; ++o) { MenuItem x; x.label = noteName(pr::followC(f, o)); x.check = true; x.checked = on && f.o == o; x.run = [setF, f, o] { pr::Follow g = f; g.o = o; setF(g, "Follow octave"); }; oc.kids.push_back(x); }
    fo.kids.push_back(oc);
    MenuItem rb; rb.label = f.p ? "Rebuild (paused: edited by hand)" : "Rebuild"; rb.disabled = !on;
    MenuItem fw; fw.label = "All settings…"; fw.sub = "Rhythms, bass patterns, arpeggio, voice leading, or fit this track's own notes";
    fw.run = [this, ti] { openFollow(ti); };
    rb.run = [setF, f] { pr::Follow g = f; g.p = false; setF(g, "Rebuild follow clip"); };
    fo.kids.push_back(rb);
    fo.kids.push_back(fw);
    out.push_back(fo);
  }
  fS->takesMenu(ti, out);
  MenuItem cr; cr.label = "Show the chord lane"; cr.check = true; cr.checked = !fS->chordRow->hidden();
  cr.run = [this] { showChordRow(fS->chordRow->hidden()); };
  out.push_back(cr);
}

void PianoRoll::clipMenuMore(const std::string& id, std::vector<MenuItem>& out) {
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || !S->findClip(id, ti, ci)) return;
  Value cv = S->clipValue(id);
  const song::Clip& c = S->tracks[ti].clips[ci];
  if (c.midi && !cv.get("steps").isObj()) {
    MenuItem m; m.label = "Make step sequencer clip";
    m.run = [this, id] {
      song::Song* S = fS->song();
      pr::Steps s = pr::stepsFromNotes(S->clipNotes(id), 16, 0.25);
      if (s.rows.empty()) { unsigned mask = scale > 0 ? pr::scales()[scale].mask : 0; s = pr::newSteps(false, root, mask); }
      Value sv = pr::stepsValue(s);
      S->editClip(id, "Make step sequencer clip", [&](Value& c) { c = with(c, "steps", sv); return true; });
      fS->edited();
      fS->openPianoRoll(id);
    };
    out.push_back(m);
  }
  if (cv.get("steps").isObj()) {
    MenuItem m; m.label = "Make a normal clip (keep the notes)";
    m.run = [this, id] { fS->song()->editClip(id, "Make a normal clip", [](Value& c) { c = without(c, "steps"); return true; }); if (clipId == id) { stepClip = false; loadNotes(); } fS->edited(); };
    out.push_back(m);
  }
  // a loop recording (clip.ltLoop {a, L, o, n}, written by the recorder) becomes take lanes
  Value lp = cv.get("ltLoop");
  if (!c.midi && lp.isObj()) {
    MenuItem m; m.label = "Cut the loop recording into takes";
    m.run = [this, id, ti] {
      song::Song* S = fS->song();
      const Value lp = S->clipValue(id).get("ltLoop");
      const double la = num(lp.get("a")), L = num(lp.get("L"));
      int t, ci;
      if (!S->findClip(id, t, ci)) return;
      // the clip starts where the recording met the loop: `o` beats before the loop's second start
      const double o = num(lp.get("o")), at = o > 0.01 ? la + L - o : la;
      S->editClip(id, "Cut into takes", [&](Value& c) {
        c = with(with(without(c, "ltLoop"), "start", Value::num(at)), "off", Value::num(0));
        if (num(c.get("dur")) > 0) c = with(c, "len", Value::num(S->beatsFor(at, num(c.get("dur")))));
        return true;
      });
      S->amendNext();
      if (takes::recorded(*S, ti, id, true, la, la + L, "Cut into takes") < 2) {
        S->undo();
        if (window()) window()->notify("This recording has fewer than two passes of the loop.", 1);
        return;
      }
      fS->edited();
    };
    out.push_back(m);
  }
}

// =====================================================================================================================
// settings
std::string PianoRoll::settingsJson() const {
  frame::Json j = frame::Json::object();
  j.set("snap", snap);
  j.set("smart", smart);
  j.set("drawLen", drawLen);
  j.set("root", root);
  j.set("scale", scale);
  j.set("velLane", velLane);
  j.set("velView", velView <= 3 ? velView : 0);  // what versions before the flags know
  j.set("velLook", velView);
  j.set("noteView", noteView);
  j.set("wave", waveMode);
  j.set("waveAlpha", waveAlpha);
  j.set("noteSound", noteSound);
  j.set("link", link);
  j.set("opens", inClip || fInClipAfter ? "clip" : "window");  // a new key on 24 Dec 2026, when the window became the standard: "host" said "clip" in every settings folder
  j.set("fold", fWinFold > 0);
  j.set("foldKind", fWinFold);
  j.set("padsHide", padsHide);
  int shut = 0;
  for (int g : kitClosed) shut |= 1 << g;
  j.set("kitClosed", shut);
  frame::Json t = frame::Json::object();
  t.set("sliceGrid", opts.sliceGrid);
  t.set("sliceStep", opts.sliceStep);
  t.set("sliceUpright", opts.sliceUpright);
  t.set("sliceSel", opts.sliceSel);
  t.set("velFixed", opts.velFixed);
  t.set("vel", opts.vel);
  t.set("humanize", opts.humanize);
  t.set("hear", opts.hear);
  t.set("paintStep", opts.paintStep);
  t.set("paintFollow", opts.paintFollow);
  t.set("paintReplace", opts.paintReplace);
  t.set("erase", opts.erase);
  t.set("mute", opts.mute);
  t.set("muteChord", opts.muteChord);
  t.set("selectInside", opts.selectInside);
  t.set("selectTall", opts.selectTall);
  t.set("hand", opts.hand);
  t.set("zoom", opts.zoom);
  t.set("zoomTimeOnly", opts.zoomTimeOnly);
  t.set("listen", opts.listen);
  t.set("listenVel", opts.listenVel);
  t.set("slideSoft", opts.slideSoft);
  t.set("slideLen", opts.slideLen);
  t.set("nudgeFine", opts.nudgeFine);
  t.set("stamp", opts.stamp);
  j.set("tools", t);
  j.set("tool", (int)tool);
  j.set("lane", laneKey);
  j.set("laneH", fCanvas ? fCanvas->velH : 88.f);
  j.set("winOut", fWinOut);
  j.set("winX", win.left());
  j.set("winY", win.top());
  j.set("winW", win.width());
  j.set("winH", win.height());
  j.set("scaleLock", scaleLock);
  j.set("octave", octave);
  j.set("chordSet", chordSet);
  j.set("capGap", capGap);
  j.set("capQuant", capQuant);
  j.set("capWherePlayed", capWherePlayed);
  j.set("chordRow", fS->chordRowOn);
  j.set("chordRowOff", fS->chordRowOff);
  j.set("height", fCanvas ? (double)fCanvas->rowH : 12.0);
  j.set("q", frame::Json::parse(quantJson(q, {})));
  frame::Json qs = frame::Json::object();
  for (int i = 0; i < 4; ++i) if (!qSlots[i].empty()) qs.set(std::string(1, char('A' + i)), qSlots[i]);
  j.set("quantSlots", qs);
  const pr::SingOpts& so = singOpts;
  frame::Json sj = frame::Json::object();
  sj.set("key", so.key);
  sj.set("root", so.root);
  sj.set("scale", so.scale);
  sj.set("voice", so.voice);
  sj.set("resp", so.resp);
  sj.set("gate", so.gate);
  sj.set("minMs", so.minMs);
  sj.set("relMs", so.relMs);
  sj.set("quant", so.quant);
  sj.set("oct", so.oct);
  sj.set("vel", so.vel);
  sj.set("chord", so.chord);
  sj.set("bass", so.bass);
  sj.set("replace", so.replace);
  sj.set("mode", so.mode);
  for (int k = 0; k < 3; ++k) {
    if (!so.taught[k]) continue;
    frame::Json d = frame::Json::object();
    d.set("zc", so.drum[k].zc);
    d.set("hf", so.drum[k].hf);
    d.set("lf", so.drum[k].lf);
    sj.set(pr::singDrumName(k), d);
  }
  j.set("sing", sj);
  return j.dump();
}

// the Quantize panel's settings as text: the piano roll's own (without the lengths) and the slots A to D
std::string PianoRoll::quantJson(const pr::QOpts& o, const pr::QLen& l) {
  frame::Json j = frame::Json::object();
  j.set("g", o.g); j.set("mod", std::string(1, o.mod)); j.set("str", o.str); j.set("sw", o.sw);
  j.set("rg", o.rg); j.set("ob", o.ob); j.set("kf", o.kf); j.set("ch", o.ch);
  j.set("src", o.src); j.set("gv", o.gv); j.set("tk", o.tk); j.set("push", o.push); j.set("hum", o.hum); j.set("seed", o.seed);
  if (l.changes()) {
    frame::Json n = frame::Json::object();
    n.set("mode", l.mode); n.set("pull", l.pull); n.set("scale", l.scale); n.set("gap", l.gap); n.set("glue", l.glue); n.set("chop", l.chop);
    n.set("trim", l.trim); n.set("loud", l.loud); n.set("accents", l.accents);
    j.set("len", n);
  }
  return j.dump();
}

void PianoRoll::quantFrom(const std::string& text, pr::QOpts& o, pr::QLen& l) {
  bool ok = false;
  const frame::Json j = frame::Json::parse(text, &ok);
  if (!ok || j.type != frame::Json::Obj) return;
  auto num = [](const frame::Json& f, const char* k, int& v, int lo, int hi) { v = std::clamp((int)f.getNum(k, v), lo, hi); };
  auto flag = [](const frame::Json& f, const char* k, bool& v) { const frame::Json* x = f.find(k); if (x && x->type == frame::Json::Bool) v = x->b; };
  const std::string m = j.get("mod", std::string(1, o.mod));
  if (!m.empty() && std::string("std57a").find(m[0]) != std::string::npos) o.mod = m[0];
  num(j, "g", o.g, 0, 64); num(j, "str", o.str, 0, 100); num(j, "sw", o.sw, 50, 75); num(j, "rg", o.rg, 0, 90); num(j, "ob", o.ob, 0, 100);
  num(j, "kf", o.kf, 0, 100); num(j, "src", o.src, 0, 2); num(j, "gv", o.gv, 0, (int)pr::grooves().size() - 1);
  num(j, "push", o.push, -50, 50); num(j, "hum", o.hum, 0, 40); num(j, "seed", o.seed, 1, 1000000);
  flag(j, "ch", o.ch);
  o.tk = j.get("tk", o.tk);
  l = {};
  if (const frame::Json* n = j.find("len"); n && n->type == frame::Json::Obj) {
    num(*n, "mode", l.mode, 0, 4); num(*n, "pull", l.pull, 0, 100); num(*n, "scale", l.scale, 10, 200); num(*n, "gap", l.gap, -50, 100);
    num(*n, "loud", l.loud, 0, 50); num(*n, "accents", l.accents, 0, 100);
    flag(*n, "glue", l.glue); flag(*n, "chop", l.chop); flag(*n, "trim", l.trim);
  }
}

void PianoRoll::applySettings(const std::string& text) {
  if (text.empty()) return;
  bool ok = false;
  frame::Json j = frame::Json::parse(text, &ok);
  if (!ok || j.type != frame::Json::Obj) return;
  auto b = [&](const char* k, bool d) { const frame::Json* v = j.find(k); return v && v->type == frame::Json::Bool ? v->b : d; };
  snap = j.getNum("snap", snap);
  smart = b("smart", std::fabs(snap - 0.25) < 1e-9) && snap > 0;  // from before Smart: a grid that was picked stays
  drawLen = j.getNum("drawLen", drawLen);
  root = std::clamp((int)j.getNum("root", root), 0, 11);
  scale = std::clamp((int)j.getNum("scale", scale), 0, (int)pr::scales().size() - 1);
  velLane = b("velLane", velLane);
  const int old = (int)j.getNum("velView", 0);  // settings from before the flags: their first look, the tabs, was the standard one
  velView = std::clamp((int)j.getNum("velLook", old > 0 && old <= 3 ? old : kFlags), 0, 6);
  noteView = std::clamp((int)j.getNum("noteView", noteView), 0, 3);
  waveMode = std::clamp((int)j.getNum("wave", waveMode), 0, 3);
  waveAlpha = std::clamp(j.getNum("waveAlpha", waveAlpha), 0.04, 0.45);
  noteSound = b("noteSound", noteSound);
  link = b("link", link);
  scaleLock = b("scaleLock", scaleLock);
  laneKey = j.get("lane", laneKey);
  if (fCanvas) fCanvas->velH = std::clamp((float)j.getNum("laneH", fCanvas->velH), 32.f, 400.f);
  if (const float w = (float)j.getNum("winW", 0), h = (float)j.getNum("winH", 0); w > 100 && h > 100)
    win = SkRect::MakeXYWH((float)j.getNum("winX", 0), (float)j.getNum("winY", 0), w, h);
  fWinOut = b("winOut", fWinOut);
  tool = (Tool)std::clamp((int)j.getNum("tool", (double)(int)tool), 0, kTools - 1);
  if (const frame::Json* t = j.find("tools"); t && t->type == frame::Json::Obj) {
    auto tb = [&](const char* k, bool& v) { const frame::Json* q = t->find(k); if (q && q->type == frame::Json::Bool) v = q->b; };
    auto ti = [&](const char* k, int& v, int hi) { v = std::clamp((int)t->getNum(k, v), 0, hi); };
    tb("sliceGrid", opts.sliceGrid); tb("sliceUpright", opts.sliceUpright); tb("velFixed", opts.velFixed); tb("humanize", opts.humanize);
    tb("hear", opts.hear); tb("paintFollow", opts.paintFollow); tb("paintReplace", opts.paintReplace); tb("muteChord", opts.muteChord);
    tb("selectInside", opts.selectInside); tb("selectTall", opts.selectTall); tb("zoomTimeOnly", opts.zoomTimeOnly); tb("listenVel", opts.listenVel); tb("slideSoft", opts.slideSoft);
    ti("sliceSel", opts.sliceSel, 2); ti("erase", opts.erase, 3); ti("mute", opts.mute, 2); ti("hand", opts.hand, 2); ti("listen", opts.listen, 2);
    ti("nudgeFine", opts.nudgeFine, 4); ti("stamp", opts.stamp, (int)pr::stampNames().size() - 1);
    opts.sliceStep = std::clamp(t->getNum("sliceStep", 0), 0.0, 4.0);
    opts.paintStep = std::clamp(t->getNum("paintStep", 0), 0.0, 4.0);
    opts.slideLen = std::clamp(t->getNum("slideLen", 0), 0.0, 4.0);
    opts.vel = std::clamp(t->getNum("vel", opts.vel), 0.05, 1.0);
    opts.zoom = std::clamp(t->getNum("zoom", opts.zoom), 1.05, 4.0);
  }
  octave = std::clamp((int)j.getNum("octave", octave), 0, 9);
  chordSet = std::clamp((int)j.getNum("chordSet", chordSet), 0, (int)pr::chordSets().size() - 1);
  capGap = j.getNum("capGap", capGap);
  capQuant = (int)j.getNum("capQuant", capQuant);
  capWherePlayed = b("capWherePlayed", capWherePlayed);
  fS->chordRowOn = b("chordRow", fS->chordRowOn);
  fS->chordRowOff = b("chordRowOff", fS->chordRowOff);
  if (fCanvas) fCanvas->rowH = std::clamp((float)j.getNum("height", fCanvas->rowH), 4.f, 40.f);
  if (const frame::Json* sj = j.find("sing"); sj && sj->type == frame::Json::Obj) {
    pr::SingOpts& so = singOpts;
    auto si = [&](const char* k, int& v, int lo, int hi) { v = std::clamp((int)sj->getNum(k, v), lo, hi); };
    auto sb = [&](const char* k, bool& v) { const frame::Json* x = sj->find(k); if (x && x->type == frame::Json::Bool) v = x->b; };
    si("key", so.key, 0, 2); si("root", so.root, 0, 11); si("voice", so.voice, 0, 2); si("resp", so.resp, 0, 2); si("gate", so.gate, -70, -20);
    si("minMs", so.minMs, 20, 250); si("relMs", so.relMs, 30, 300); si("oct", so.oct, -2, 2); si("chord", so.chord, 0, (int)pr::singChords().size() - 1); si("mode", so.mode, 0, 2);
    sb("vel", so.vel); sb("bass", so.bass); sb("replace", so.replace);
    so.scale = sj->get("scale", so.scale);
    so.quant = std::clamp(sj->getNum("quant", so.quant), 0.0, 1.0);
    for (int k = 0; k < 3; ++k)
      if (const frame::Json* d = sj->find(pr::singDrumName(k)); d && d->type == frame::Json::Obj) { so.taught[k] = true; so.drum[k] = {d->getNum("zc", 0), d->getNum("hf", 0), d->getNum("lf", 0)}; }
  }
  if (const frame::Json* qj = j.find("q"); qj && qj->type == frame::Json::Obj) { pr::QLen none; quantFrom(qj->dump(), q, none); }
  if (const frame::Json* qs = j.find("quantSlots"); qs && qs->type == frame::Json::Obj)
    for (int i = 0; i < 4; ++i) qSlots[i] = qs->get(std::string(1, char('A' + i)));
  padsHide = b("padsHide", padsHide);
  if (const int shut = (int)j.getNum("kitClosed", -1); shut >= 0) { kitClosed.clear(); for (int g = 0; g < 5; ++g) if (shut >> g & 1) kitClosed.insert(g); }
  fWinFold = b("fold", fWinFold > 0) ? std::clamp((int)j.getNum("foldKind", 2), 1, 2) : 0;
  if (!inClip) startFold();
  const frame::Json* hj = j.find("opens");
  if (!hj && !inClip) { velLane = true; link = false; }  // from before 24 Dec 2026: how these stood belonged to the editor in the clip
  const bool clip = hj && hj->type == frame::Json::Str ? hj->s != "window" : inClip;
  if (clip != inClip) setHost(clip); else place();
  fS->updateChordRow();
  refreshBar();
}

}  // namespace fn::ui
