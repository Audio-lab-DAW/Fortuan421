// The note editor's keys (see note_bars.h). Where every control of the two round bars of 1.839 went:
//   tools, Capture             TOOLS            clip: the bar's left end
//   Snap (with a triplet key)  GRID             clip: the bar
//   root and scale (one key), scale lock, chords (the keyboard piano's and what Draw writes), Fold
//                              KEY              clip: the KEY box in the track
//   Quantize (its own grid: right-click), Advanced (the arrow joined to it), Strength, Swing
//                              TIMING           clip: the bar
//   velocity lane, Ghosts, Link, note sound     SHOW; clip: the bar, Link in More (it is always on there)
//   Shape, Feel, Chance, Slide, Generate, Sing  the NOTE TOOLS box
//   name, In clip, gear, X     WINDOW           clip: Window and X at the bar's right end
#include "pianoroll/note_bars.h"

#include "pianoroll/select_box.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "core/ui/win_tab.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"
#include "include/effects/SkImageFilters.h"

namespace fn::ui {

namespace {
constexpr float kKeyH = 22, kBetween = 3, kPadX = 10, kTitleH = 17, kLineW = 9;
SkPoint under(const View* b, float d = 4) { const SkRect r = b->winRect(); return {r.left(), r.bottom() + d}; }
void put(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  v->width(w);
  v->height(h);
}
MenuItem pickItem(const std::string& l, bool on, std::function<void()> f) { MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); return m; }
const std::pair<PianoRoll::Tool, Ic> kToolKeys[] = {
    {PianoRoll::Tool::Select, Ic::Select}, {PianoRoll::Tool::Draw, Ic::Pencil}, {PianoRoll::Tool::Paint, Ic::Brush}, {PianoRoll::Tool::Erase, Ic::Eraser},
    {PianoRoll::Tool::Slice, Ic::Scissors}, {PianoRoll::Tool::Mute, Ic::Mute}, {PianoRoll::Tool::Velocity, Ic::Velocity}, {PianoRoll::Tool::Slide, Ic::Glide}, {PianoRoll::Tool::Zoom, Ic::Zoom},
    {PianoRoll::Tool::Listen, Ic::Speaker}, {PianoRoll::Tool::Hand, Ic::Hand}};
constexpr int kSeldom = 5;  // from here on the tools go into More when the clip's bar is short
}  // namespace

// =====================================================================================================================
// a key
NoteKey::NoteKey(Ic ic, std::string name, bool drop, std::function<void()> click) : PicPill(ic, std::move(name), drop, std::move(click)) {
  glows = false;
  outset = 2;
  fLabel->colorFn = [this](const Theme& t) { return !enabled() ? t.dis : fOn ? 0xff1d1604 : danger && hovered() ? pageC(0xffffd9d9) : pageC(0xffe3e7f0); };
}

NoteKey* NoteKey::bare(bool on) {
  if (on == fBare) return this;
  fBare = on;
  if (on) fLabel->setHidden(true);  // it comes back once the key is as wide as its name: see laidOut
  YGNodeStyleSetPadding(node(), YGEdgeLeft, on ? 0 : padL);
  YGNodeStyleSetPadding(node(), YGEdgeRight, on ? 0 : padR);
  relayout();
  return this;
}

void NoteKey::laidOut() {
  if (!fBare && fLabel->hidden() && !fLabel->text().empty()) fLabel->setHidden(false);
}

float NoteKey::keyW() const {
  if (fBare) return join == Right ? 18 : fDrop ? 34 : 24;
  return std::max(minW, std::ceil(padL + fLabel->measure(1e4f, false, 1e4f, false).width() + padR));
}

void NoteKey::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float r = 5.5f, l = join == Right ? 0.f : r, q = join == Left ? 0.f : r;
  const SkVector v[4] = {{l, l}, {q, q}, {q, q}, {l, l}};
  SkRRect face;
  face.setRectRadii(b.makeInset(0.5f, 0.5f), v);
  const bool hot = hovered() && enabled(), down = fPressed && hovered();
  SkColor hi = fOn ? 0xffffd96b : pageC(0xff363c4a), lo = fOn ? 0xffe9b93f : pageC(0xff272c38);
  if (danger && hot) { hi = 0xff8a3b42; lo = 0xff6c2b32; }
  if (!enabled()) hi = lo = pageC(0xff20242e);
  if (hot) { hi = shade(hi, 0.09f); lo = shade(lo, 0.09f); }
  if (down) std::swap(hi, lo);
  c->drawRRect(face.makeOffset(0, 1), fillP(0x59000000));
  const SkPoint at[2] = {{0, b.top()}, {0, b.bottom()}};
  const SkColor col[2] = {hi, lo};
  SkPaint p;
  p.setAntiAlias(true);
  p.setShader(SkGradientShader::MakeLinear(at, col, nullptr, 2, SkTileMode::kClamp));
  c->drawRRect(face, p);
  c->drawRRect(face, picStroke(fOn ? 0x66fff1c0 : pageC(0x1fffffff), 1));
  const SkColor ink = fLabel->colorFn(x.th);
  if (fIc != Ic::None) picIcon(c, fIc, fBare ? (fDrop ? b.left() + 13 : b.centerX()) : b.left() + 13, b.centerY(), ink);
  if (fDrop) {
    SkPathBuilder d;
    const float vx = b.right() - 9, vy = b.centerY();
    d.moveTo(vx - 3, vy - 1.5f).lineTo(vx, vy + 1.5f).lineTo(vx + 3, vy - 1.5f);
    c->drawPath(d.detach(), picStroke(withAlpha(ink, 0.8f), 1.3f));
  }
}

// =====================================================================================================================
// the bar
NoteKey* NoteBar::make(int group, Ic ic, const char* name, bool drop, bool isBare, std::function<void()> f, const std::string& t) {
  NoteKey* b = add<NoteKey>(ic, name, drop, std::move(f));
  b->bare(isBare);
  b->tip = t;
  fItems.push_back({b, group, 0});
  return b;
}

NoteBar::NoteBar(PianoRoll* r) : fR(r) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  outset = 4;
  for (auto [t, ic] : kToolKeys) {
    NoteKey* b = make(Tools, ic, PianoRoll::toolName(t), false, true, [r, t = t] { r->setTool(t); }, std::string(PianoRoll::toolTip(t)) + ". Right-click: its settings");
    b->cmd = "note.tool" + std::to_string((int)t + 1);
    b->onRightClick = [r, t = t, b] { r->toolMenu(t, under(b)); };
    b->menuMark = false;  // ten marks in a row are noise; the tip says it
    tool[(int)t] = b;
  }
  capture = make(Tools, Ic::Mic, "Capture", false, true, [r] { r->capture(); }, "Capture what you just played as a new clip. Right-click: settings");
  capture->onRightClick = [this] { fR->captureMenu(under(capture)); };
  step = make(Tools, Ic::Keys, "Step input", false, true, [r] { r->setStepIn(!r->stepIn()); }, "Step input: play a key, or type A to K, and the note goes in at the playhead, which steps on by the grid. Right arrow: a rest. Backspace: one step back");

  snap = make(Grid, Ic::Magnet, "1/16", true, false, nullptr, "Snap: the grid for drawing, moving and quantizing");
  snap->onClick = [this] { openMenu(*window(), fR->snapItems(), under(snap)); };
  triplet = make(Grid, Ic::None, "3", false, false, nullptr, "Triplets: three grid steps where there were two");
  triplet->onClick = [this] { fR->setTriplet(!fR->isTriplet()); };

  key = make(Key, Ic::Keys, "No key", true, false, nullptr, "The song's key: rows outside it are darker, notes outside it get a mark");
  key->onClick = [this] { fR->keyMenu(under(key)); };
  lock = make(Key, Ic::Lock, "Scale lock", false, true, [r] { r->scaleLock = !r->scaleLock; r->refreshBar(); }, "Scale lock: the keyboard piano plays only notes of the key");
  chord = make(Key, Ic::Chord, "Chords", true, true, nullptr, "Chords: Draw and Paint write a whole chord, or one key of the keyboard piano plays one");
  chord->onClick = [this] { openMenu(*window(), fR->chordItems(), under(chord)); };
  foldKey = make(Key, Ic::Fold, "Fold", false, true, [r] { r->setFold(!r->foldOn()); }, "Fold: only the rows of the key and the rows that hold notes. Right-click: which rows");
  foldKey->onRightClick = [this] { openMenu(*window(), fR->foldItems(), under(foldKey)); };
  foldKey->cmd = "note.fold";

  quant = make(Timing, Ic::Quantize, "Quantize", false, false, [r] { r->quantize(); }, "Quantize the selected notes, or all, with the grid, strength and swing beside it. Right-click: another grid than Snap");
  quant->cmd = "note.quantize";
  quant->join = NoteKey::Left;
  quant->onRightClick = [this] { openMenu(*window(), fR->gridItems(), under(quant)); };
  quant->menuMark = false;
  adv = make(Timing, Ic::Down, "Advanced", false, true, [this] { fR->openQuantSheet(adv->winRect()); }, "Advanced: a picture of what quantizing does, the ends, a human touch. Its Window key has the rest");
  adv->join = NoteKey::Right;
  auto slider = [&](const char* name, float w, const char* t) {
    Slider* s = add<Slider>(w);
    s->setLook(Slider::Flat, name);
    s->tip = t;
    s->defaultValue = 0;
    s->onDone = [r] { r->quant().edit(true); };
    fItems.push_back({s, Timing, w});
    return s;
  };
  strength = slider("Strength", 118, "How far the notes go from where they were played (0 %) to the grid (100 %). You hear it while you drag");
  strength->onChange = [r](float v) { r->quant().setStrength((int)std::lround(v * 100), false); };
  swing = slider("Swing", 98, "Every second grid line comes later: 50 % is straight, 67 % a triplet shuffle");
  swing->onChange = [r](float v) { r->q.sw = 50 + (int)std::lround(v * 25); r->quant().moved(false); };

  ghost = make(Show, Ic::Ghost, "Ghosts", false, true, [this] { fR->ghostMenu(under(ghost)); }, "Ghosts: show other tracks' notes faintly behind these, to compare");
  link = make(Show, Ic::Link, "Link", false, true, [r] { r->link = !r->link; r->refreshBar(); if (r->link) r->syncFromArrange(); }, "Link: line the notes up with the arrangement");
  sound = make(Show, Ic::Phones, "Note sound", false, true, [r] { r->noteSound = !r->noteSound; r->refreshBar(); }, "Hear notes while you draw and move them");

  more = make(Win, Ic::None, "More", true, false, nullptr, "The controls there is no room for here");
  more->onClick = [this] { openMenu(*window(), fR->moreItems(), under(more)); };
  window_ = make(Win, Ic::Window, "Window", false, false, [r] { r->setHost(false); }, "Edit these notes in a floating window of their own");
  shut = make(Win, Ic::Close, "Close", false, true, [r] { r->close(); }, "Close the note editor (Esc)");
  shut->danger = true;
}

NoteKey* NoteBar::keyNamed(const std::string& n) const {
  for (const Item& i : fItems)
    if (i.v != strength && i.v != swing && !i.v->hidden() && i.v->describe() == n) return static_cast<NoteKey*>(i.v);
  return nullptr;
}

float NoteBar::widthOf(const Item& i) const { return i.w > 0 ? i.w : static_cast<NoteKey*>(i.v)->keyW(); }

float NoteBar::layWindow(float w, float winW) {
  fClip = false;
  fFold = 0;
  float need[kGroups] = {};
  for (const bool tight : {false, true, false}) {  // shorter sliders when that keeps all groups in one row
    float all = winW;
    std::fill(need, need + kGroups, 0.f);
    for (Item& i : fItems) {
      if (i.v == strength) i.w = tight ? 92 : 118;
      if (i.v == swing) i.w = tight ? 88 : 98;
      i.v->setHidden(i.group == Win);  // the window's own pill has them
      if (i.group == Win) continue;
      float& n = need[i.group];
      n += (n > 0 && i.v != adv ? kBetween : 0) + (i.v == capture ? kLineW : 0) + widthOf(i);
    }
    for (int g = 0; g < Win; ++g) all += need[g] + 2 * kPadX + kGap;
    if (all <= w) break;
  }
  static const char* kNames[] = {"TOOLS", "GRID", "KEY", "TIMING", "SHOW", "WINDOW"};
  fIsles.clear();
  fNames.clear();
  fLines.clear();
  const float winX = w - winW;
  float x = 0, y = 0;
  for (int g = 0; g < Win; ++g) {
    const float iw = need[g] + 2 * kPadX;
    if (x > 0 && x + iw > (y == 0 ? winX - kGap : w)) { x = 0; y += kIsleH + kGap; }
    fIsles.push_back(SkRect::MakeXYWH(x, y, iw, kIsleH));
    fNames.push_back(kNames[g]);
    float at = x + kPadX;
    for (const Item& i : fItems) {
      if (i.group != g) continue;
      if (i.v == capture) { fLines.push_back(at + kLineW / 2 - kBetween / 2); at += kLineW; }
      if (i.v == adv) at -= kBetween;
      put(i.v, at, y + kTitleH, widthOf(i), kKeyH);
      at += widthOf(i) + kBetween;
    }
    x += iw + kGap;
  }
  fIsles.push_back(SkRect::MakeXYWH(winX, 0, winW, kIsleH));
  fNames.push_back(kNames[Win]);
  invalidate();
  return y + kIsleH;
}

std::vector<View*> NoteBar::clipRow() const {  // null = a hairline; what is after `more` stands at the right end
  std::vector<View*> v;
  for (auto [t, ic] : kToolKeys) v.push_back(tool[(int)t]);
  v.insert(v.end(), {capture, step, nullptr, snap, triplet, nullptr, quant, adv, strength, swing, nullptr, sound, more, nullptr, window_, shut});
  return v;
}

// 1: shorter sliders, Window without its name; 2: Capture and note sound into More; 3: the seldom used tools; 4: Swing;
// 5: Quantize and More without their names. Quantize, its arrow, Strength, Window and the X always stay.
void NoteBar::clipFold(int f) {
  fFold = f;
  for (Item& i : fItems) {
    bool in = i.v != ghost && i.v != link && i.group != Key;  // Shift-click on a clip is Ghosts here, Link is always on, the KEY box is in the track
    if (i.v == capture || i.v == sound || i.v == step) in = f < 2;
    if (i.v == swing) in = f < 4;
    if (i.v == strength) i.w = f < 1 ? 118 : f < 5 ? 98 : 86;
    if (i.v == swing) i.w = f < 1 ? 98 : 88;
    i.v->setHidden(!in);
  }
  for (int i = kSeldom; i < PianoRoll::kTools; ++i) tool[(int)kToolKeys[i].first]->setHidden(f >= 3 && fR->tool != kToolKeys[i].first);
  window_->bare(f >= 1);
  quant->bare(f >= 5);
}

float NoteBar::clipNeed(int f) {
  clipFold(f);
  float w = 2 * 8;
  bool first = true;
  for (View* v : clipRow()) {
    if (!v) { w += kLineW; continue; }
    if (v->hidden()) continue;
    for (const Item& i : fItems) if (i.v == v) w += (first || v == adv ? 0 : kBetween) + widthOf(i);
    first = false;
  }
  return w;
}

static constexpr float kPartsW = 176;
float NoteBar::layClip(float clipW, float room) {
  fClip = true;
  fIsles.clear();
  fNames.clear();
  fLines.clear();
  const float most = std::max(clipW, room);
  int f = 0;
  float need = clipNeed(0);
  if (need > clipW) need = clipNeed(++f);  // nothing goes: the bar stays the clip's foot a little longer
  while (f < 5 && need > most) need = clipNeed(++f);
  if (fR->several() && need + kPartsW <= most) need += kPartsW;  // "2 clips · 5 notes selected"
  const float w = std::max(clipW, need), y = (PianoRoll::kClipBar - kKeyH) / 2;
  float x = 8, end = 0;
  for (View* v : {(View*)window_, (View*)shut}) end += static_cast<NoteKey*>(v)->keyW() + kBetween;
  bool line = false, right = false;
  for (View* v : clipRow()) {
    if (!v) { line = true; continue; }
    if (v->hidden()) continue;
    if (v == window_) { fFree = {x, w - 8 - end}; x = w - 8 - end + kBetween; right = true; }
    if (line && !right) { fLines.push_back(x + kLineW / 2 - kBetween / 2); x += kLineW; }
    line = false;
    if (v == adv) x -= kBetween;
    for (const Item& i : fItems) if (i.v == v) { put(v, x, y, widthOf(i), kKeyH); x += widthOf(i) + kBetween; }
  }
  invalidate();
  return w;
}

void NoteBar::refresh() {
  PianoRoll* R = fR;
  for (int i = 0; i < PianoRoll::kTools; ++i) tool[i]->setOn((int)R->tool == i);
  capture->setOn(!R->played.empty());
  step->setOn(R->stepIn());
  bool wide = false;  // a text became wider or narrower: the places move
  auto say = [&](NoteKey* k, const std::string& t) { if (k->label()->text() != t) { k->setText(t); wide = true; } };
  std::string at = R->snapName();
  if (const std::string id = R->snapTrack(); !id.empty()) {  // to another track's hits
    const song::Song* S = R->screen()->song();
    const std::string& n = S->tracks[(size_t)S->trackIndex(id)].name;
    at = "To " + utf8::cut(n, 10) + (n.size() > 10 ? "…" : "");
  }
  say(snap, at);
  triplet->setOn(R->isTriplet());
  triplet->setEnabled(R->snap > 0 && R->snap < 4);
  say(key, R->keyShort());
  lock->setOn(R->scaleLock);
  chord->setOn(R->chords || R->chordMatch || R->opts.stamp > 0);
  foldKey->setOn(R->foldOn());
  const pr::QOpts& q = R->q;
  const std::string g = pr::gridName(q, R->snapStep());
  pr::QOpts same = q;
  same.g = 0;
  same.src = 0;
  say(quant, q.src == 1 ? "Quantize · Groove" : q.src == 2 ? "Quantize · Track" : q.g && g != pr::gridName(same, R->snapStep()) ? "Quantize · " + g : "Quantize");
  const int str = R->quant().str;
  strength->setValue(str / 100.f);
  strength->setRead(std::to_string(str) + " %");
  swing->setValue((q.sw - 50) / 25.f);
  swing->setRead(std::to_string(q.sw) + " %");
  adv->setOn(R->quantizeWindow() && window() && window()->hasLayer(R->quantizeWindow()));
  ghost->setOn(R->anyGhosts());
  link->setOn(R->link);
  sound->setOn(R->noteSound);
  more->setOn(R->inClip && R->hiddenOn());
  if (wide || (fClip && fFold >= 3)) R->barChanged();
}

void NoteBar::covers(std::vector<SkRRect>& out) const {
  const SkRect w = winRect();
  const float k = winScale();
  if (fClip) { out.push_back(SkRRect::MakeRect(w)); return; }
  for (const SkRect& r : fIsles) out.push_back(SkRRect::MakeRectXY(SkRect::MakeXYWH(w.left() + r.left() * k, w.top() + r.top() * k, r.width() * k, r.height() * k), 11 * k, 11 * k));
}

void NoteBar::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  if (fClip) {  // the clip's foot: its own colour as the edge, solid inside
    SkRRect foot;
    const SkVector v[4] = {{0, 0}, {0, 0}, {5, 5}, {5, 5}};
    foot.setRectRadii(b.makeInset(0.5f, 0.5f), v);
    c->drawRRect(foot, fillP(pageC(0xff10131b)));
    c->drawRRect(foot, picStroke(mix(fR->color, pageC(0xffffffff), 0.3f), 1));
    for (float at : fLines) c->drawRect(SkRect::MakeXYWH(std::round(at), 10, 1, b.height() - 20), fillP(pageC(0x24ffffff)));
    if (fR->several()) {  // which clips it serves, where there is room
      const std::string s = fR->partsText();
      const SkFont f = x.text.inter(500, 10.5f);
      if (const float tw = utf8::width(f, s); tw + 24 < fFree.second - fFree.first) utf8::draw(c, s, fFree.second - tw - 10, b.centerY() + 3.8f, f, fillP(pageC(0xff98a0b0)));
    }
    return;
  }
  // the islands: one pane of frosted glass, cut into pieces. What is behind them is painted anyway only when it changes
  SkPathBuilder pb;
  for (const SkRect& r : fIsles) pb.addRRect(SkRRect::MakeRectXY(r, 11, 11));
  const SkPath path = pb.detach();
  const SkColor smoke = pageC(0xff07080a);
  for (const SkRect& r : fIsles) c->drawRRect(SkRRect::MakeRectXY(r.makeOffset(0, 2), 12, 12), fillP(0x40000000));
  if (texturesOn && window()) {
    constexpr float kBlur = 8;
    window()->materials().addBackdrop(this, kBlur * 3);
    window()->materials().meters.flush(c, x.th);  // the levels behind it blur too
    c->save();
    c->clipPath(path, true);
    const auto blur = SkImageFilters::Blur(kBlur, kBlur, SkTileMode::kClamp, nullptr);
    c->saveLayer(SkCanvas::SaveLayerRec(&b, nullptr, blur.get(), 0));
    c->restore();
    c->drawRect(b, fillP(withAlpha(smoke, 0.62f)));
    c->restore();
  } else c->drawPath(path, fillP(pageC(0xff15181f)));
  size_t line = 0;
  for (size_t i = 0; i < fIsles.size(); ++i) {
    const SkRect r = fIsles[i];
    const SkPoint at[2] = {{0, r.top()}, {0, r.bottom()}};
    const SkColor col[2] = {pageC(0x40ffffff), pageC(0x12ffffff)};
    SkPaint rim = picStroke(SK_ColorWHITE, 1);
    rim.setShader(SkGradientShader::MakeLinear(at, col, nullptr, 2, SkTileMode::kClamp));
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), 10.5f, 10.5f), rim);
    utf8::draw(c, fNames[i], r.left() + kPadX, r.top() + 12, x.text.inter(600, 8.5f), fillP(pageC(0xffb4bccb)));
    if (i == 0 && line < fLines.size()) c->drawRect(SkRect::MakeXYWH(std::round(fLines[line++]), r.top() + kTitleH + 4, 1, kKeyH - 8), fillP(pageC(0x33ffffff)));
  }
}

// =====================================================================================================================
// the editor's side of it
void PianoRoll::buildBar() {
  fSelBar = add<SelectBar>(this);
  fBar = add<NoteBar>(this);
  fSide = add<ScrollView>();
  YGNodeStyleSetPositionType(fSide->node(), YGPositionTypeAbsolute);
  fBoxes = fSide->content()->add<NoteBoxes>(this, NoteBoxes::Window);
  fTrackBoxes = fS->headers()->add<NoteBoxes>(this, NoteBoxes::Track);
  fTrackBoxes->setHidden(true);
}

Button* PianoRoll::toolButton(Tool t) const { return fBar->tool[(int)t]; }
Button* PianoRoll::quantizeButton() const { return fBar->quant; }
Button* PianoRoll::windowPill() const { return fBar->window_; }
Button* PianoRoll::shutPill() const { return fBar->shut; }
NoteBoxes* PianoRoll::boxes() const { return inClip ? fTrackBoxes : fBoxes; }

View* PianoRoll::fxAnchor(int w) const {
  if (!inClip) return fBoxes->note(w);
  return fTrackBoxes->hidden() || !fTrackBoxes->has(NoteBoxes::NoteTools) ? (View*)fBar->more : fTrackBoxes->note(w);
}

void PianoRoll::barChanged() {  // a key's text or its place: lay the bar out again, once
  if (fBarBusy || !isOpen()) return;
  fBarBusy = true;
  place();
  fBarBusy = false;
}

std::string PianoRoll::snapName() const {
  for (auto [l, v] : std::vector<std::pair<const char*, double>>{{"1 bar", 4}, {"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}, {"1/64", 1 / 16.0},
                                                                 {"1/4 T", 2 / 3.0}, {"1/8 T", 1 / 3.0}, {"1/16 T", 1 / 6.0}, {"1/32 T", 1 / 12.0}, {"1/64 T", 1 / 24.0}})
    if (std::fabs(snap - v) < 1e-9) return l;
  return "Off";
}
bool PianoRoll::isTriplet() const { return snap > 0 && snapName().back() == 'T'; }
void PianoRoll::setTriplet(bool on) {
  if (snap <= 0 || snap >= 4 || on == isTriplet()) return;
  setSnap(on ? snap * 2 / 3 : snap * 1.5);
}

std::string PianoRoll::keyShort() const {
  static const char* NN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return scale > 0 ? std::string(NN[((root % 12) + 12) % 12]) + " " + scaleKey() : "No key";
}

// ---- fold
void PianoRoll::setFold(bool on) { setFoldMode(!on ? 0 : scale > 0 ? 1 : 2); }

void PianoRoll::setFoldMode(int m) {
  if (drums()) {  // on a kit: the pads without notes
    padsHide = m > 0;
    for (PrCanvas* c : canvases()) { c->foldCalc(); c->fitRows(); c->invalidate(); }
    refreshBar();
    settingsChanged();
    return;
  }
  fold = m > 0;
  if (m) foldKind = m;
  if (!inClip) fWinFold = m;
  else if (!clipId.empty()) {  // this clip opens like this from now on
    auto& f = fFoldOf;
    f.erase(std::remove_if(f.begin(), f.end(), [&](const auto& p) { return p.first == clipId; }), f.end());
    f.push_back({clipId, m});
    if (f.size() > 200) f.erase(f.begin());
  }
  for (PrCanvas* c : canvases()) { c->foldCalc(); c->fitRows(); }
  fCanvas->invalidate();
  refreshBar();
}

void PianoRoll::startFold() {  // a clip opens folded to its key, unless it was left another way
  int m = fWinFold;
  if (inClip) {
    m = scale > 0 ? 1 : 0;
    for (const auto& [id, was] : fFoldOf) if (id == clipId) m = was;
  }
  fold = m > 0;
  if (m) foldKind = m;
}

std::vector<MenuItem> PianoRoll::foldItems() {
  if (drums()) return kitItems();
  MenuItem k = pickItem("Fold to the key: its rows, and every row that holds a note", fold && foldKind == 1, [this] { setFoldMode(1); });
  k.disabled = scale <= 0;
  return {k, pickItem("Only the rows that hold notes", fold && foldKind == 2, [this] { setFoldMode(2); }), pickItem("Every row", !fold, [this] { setFoldMode(0); })};
}

// ---- menus
std::vector<MenuItem> PianoRoll::chordItems() {
  MenuItem head;
  head.label = "Draw and Paint write";
  head.head = true;
  std::vector<MenuItem> it{head};
  for (MenuItem& m : stampItems()) it.push_back(std::move(m));
  head.label = "Keyboard piano";
  it.push_back(head);
  for (MenuItem& m : pianoItems()) it.push_back(std::move(m));
  return it;
}

bool PianoRoll::hiddenOn() const {  // something behind More is on
  bool in = false;
  if (fBar->fold() >= 2) in |= !played.empty() || fStepIn;
  if (fTrackBoxes->hidden() || !fTrackBoxes->has(NoteBoxes::NoteTools)) for (View* w : fWin) in |= w != nullptr;
  if (fTrackBoxes->hidden() || !fTrackBoxes->has(NoteBoxes::Keys)) in |= opts.stamp > 0 || chords || chordMatch || scaleLock;
  return in;
}

std::vector<MenuItem> PianoRoll::moreItems() {
  std::vector<MenuItem> it;
  auto line = [&] { if (!it.empty() && it.back().label != "-") it.push_back({"-"}); };
  auto head = [&](const char* l) { MenuItem m; m.label = l; m.head = true; it.push_back(m); };
  const int f = fBar->fold();
  if (f >= 3) {
    head("Tools");
    for (int i = kSeldom; i < kTools; ++i) {
      const Tool t = kToolKeys[i].first;
      MenuItem m = pickItem(toolName(t), tool == t, [this, t] { setTool(t); });
      m.icon = [ic = kToolKeys[i].second](SkCanvas* c, SkPoint p, SkColor ink) { picIcon(c, ic, p.x(), p.y(), ink); };
      it.push_back(std::move(m));
    }
    line();
  }
  if (f >= 4) {
    MenuItem s;
    s.label = "Swing: " + std::to_string(q.sw) + " %";
    for (int v : {50, 54, 58, 62, 67, 71, 75}) s.kids.push_back(pickItem(std::to_string(v) + " %", q.sw == v, [this, v] { q.sw = v; fQuant.moved(); }));
    it.push_back(s);
  }
  if (f >= 2) {
    it.push_back({"Capture what you just played", [this] { capture(); }});
    it.push_back(pickItem("Step input", fStepIn, [this] { setStepIn(!fStepIn); }));
    it.push_back({"Capture settings…", [this] { captureMenu(under(fBar->more)); }});
    it.push_back(pickItem("Hear notes while you draw", noteSound, [this] { noteSound = !noteSound; refreshBar(); }));
  }
  if (!slotClip) {
    MenuItem v;
    v.label = "Clip version: " + versionNow();
    v.kids = versionItems();
    it.push_back(std::move(v));
  }
  MenuItem lk = pickItem("Lined up with the arrangement (always, in a clip)", true, nullptr);
  lk.disabled = true;
  it.push_back(lk);
  const bool none = fTrackBoxes->hidden();
  if (none || !fTrackBoxes->has(NoteBoxes::Keys)) {
    line();
    MenuItem k, c, w;
    k.label = "Key: " + keyShort(); k.kids = keyItems();
    c.label = "Chords"; c.kids = chordItems();
    w.label = "Fold"; w.kids = foldItems();
    it.insert(it.end(), {k, c, w, pickItem("Scale lock", scaleLock, [this] { scaleLock = !scaleLock; refreshBar(); })});
  }
  if (none || !fTrackBoxes->has(NoteBoxes::Selected)) {
    line();
    it.push_back({"Pitch, start, length and velocity…", [this] { openNumbers(); }});
  }
  if (none || !fTrackBoxes->has(NoteBoxes::NoteTools)) {
    line();
    MenuItem s;
    s.label = "Shape"; s.kids = shapeItems();
    it.push_back(s);
    for (auto [n, w] : {std::pair{"Feel", (int)WFeel}, {"Chance", (int)WChance}, {"Slide", (int)WSlide}, {"Generate", -1}, {"Sing", (int)WSing}})
      it.push_back(w >= 0 ? pickItem(n, fWin[w], [this, w = w] { openFx(w); }) : MenuItem{n, [this] { openFx(-1); }});
  }
  return it;
}

void PianoRoll::openNumbers() {  // the SELECTED box on its own, where the track has no room for it
  if (!window() || clipId.empty()) return;
  if (fNumbers && window()->hasLayer(fNumbers)) window()->closeLayer(fNumbers);
  auto b = std::make_unique<NoteBoxes>(this, NoteBoxes::Pop);
  fNumbers = b.get();
  const float h = b->lay(200, 400);
  b->width(200);
  b->height(h);
  const SkRect r = fBar->more->winRect();
  window()->openLayer(std::move(b), {r.left(), std::max(4.f, r.top() - h - 6)}, false, true);
  fNumbers->refreshNotes();
}

void PianoRoll::refreshQuant() {  // the quantize keys follow the panel, and the panel them
  if (fBar) { fBar->refresh(); fSelBar->refresh(); }
}

void PianoRoll::refreshBoxes(bool all) {
  for (NoteBoxes* b : {fBoxes, fTrackBoxes, fNumbers && window() && window()->hasLayer(fNumbers) ? fNumbers : nullptr}) {
    if (!b) continue;
    if (all) b->refresh();
    b->refreshNotes();
  }
}

std::vector<std::string> PianoRoll::hintWords(const std::string& hint) {
#if defined(__APPLE__)
  const std::string mod = "Cmd:", alt = "Option:";
#else
  const std::string mod = "Ctrl:", alt = "Alt:";
#endif
  std::vector<std::string> out;
  const std::string sep = " · ";
  for (size_t i = 0; i < hint.size();) {
    const size_t e = std::min(hint.find(sep, i), hint.size());
    std::string s = hint.substr(i, e - i);
    if (s.rfind("Mod:", 0) == 0) s = mod + s.substr(4);
    if (s.rfind("Alt:", 0) == 0) s = alt + s.substr(4);
    out.push_back(std::move(s));
    i = e + sep.size();
  }
  return out;
}

std::string PianoRoll::selText() const {
  int n = 0, lo = 127, hi = 0;
  double a = 1e18;
  for (size_t i = 0; i < notes.size() && i < sel.size(); ++i)
    if (sel[i]) { ++n; lo = std::min(lo, notes[i].p); hi = std::max(hi, notes[i].p); a = std::min(a, notes[i].s); }
  if (!n) return {};
  const song::SigMap flat, &sig = fS->song() ? fS->song()->sigs : flat;
  return std::to_string(n) + (n == 1 ? " note · " : " notes · ") + pitchName(lo) + (hi > lo ? " … " + pitchName(hi) : "") + " · " + pr::startText(a - selPart().from(), selPart().start, sig);
}

// ---- the hint line at the window's foot: what the tool does, and which notes are selected
std::string PianoRoll::toolHint() const {
  switch (tool) {
    case Tool::Select: if (drums()) return "Drag: select · Drag a hit: move it · Wheel on a selected hit: nudge it · Shift: copy · Double-click: new hit";
      return "Drag: select · Drag a note: move it · Wheel on a selected note: nudge it · Shift: copy · Double-click: new note, or a point on a note";
    case Tool::Draw: return "Click: new note · Alt: off the grid · Mod: select notes";
    case Tool::Paint: return "Drag: paint notes · Alt: off the grid · Mod: select notes";
    case Tool::Velocity: return "Drag up or down: how hard a note plays · Shift: slide · Alt: pressure";
    case Tool::Erase: return "Click or drag: remove notes";
    case Tool::Slice: return "Drag a line over notes: cut them there · Alt: at the grid";
    case Tool::Mute: return "Click or drag: mute or unmute notes";
    case Tool::Hand: return "Drag: move the view · Shift: select notes";
    case Tool::Zoom: return "Click: zoom in · Drag: zoom to a box · Alt: zoom out";
    case Tool::Listen: return "Drag over the notes: hear them";
    case Tool::Slide: return "Draw into a note or out of it: it slides · On to the next note: they join · Shift: between the rows";
  }
  return {};
}

}  // namespace fn::ui
