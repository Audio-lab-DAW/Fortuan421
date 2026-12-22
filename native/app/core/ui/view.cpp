// Fortuan Native (task NUI stage 4): see view.h.
#include "core/ui/view.h"

#include <algorithm>
#include <cmath>

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkRegion.h"
#include "include/core/SkSurface.h"
#include "yoga/Yoga.h"

#include <unordered_set>

namespace fn::ui {

static YGConfigRef cfg() {
  static YGConfigRef c = [] {
    YGConfigRef k = YGConfigNew();
    YGConfigSetPointScaleFactor(k, 2);
    return k;
  }();
  return c;
}

// ======================================================================= View

// every live view (task WLP crash fix, build 270: a mouse-up reached a captured view that was already freed). The window
// checks a remembered view (capture, hover, focus) against this set before it calls it.
static std::unordered_set<const View*>& liveViews() {
  static std::unordered_set<const View*> s;
  return s;
}
bool View::alive(const View* v) { return v && liveViews().count(v); }

View::View() : fNode(YGNodeNewWithConfig(cfg())) {
  YGNodeSetContext(fNode, this);
  liveViews().insert(this);
}

View::~View() {
  liveViews().erase(this);
  if (fWin) fWin->forget(this);
  for (auto& k : fKids) YGNodeRemoveChild(fNode, k->fNode);
  fKids.clear();
  YGNodeFree(fNode);
}

void View::attach(Window* w) {
  if (fWin && fWin != w) {
    fWin->forget(this);
    fHover = fFocus = false;
  }
  fWin = w;
  for (auto& k : fKids) k->attach(w);
}

View* View::addChild(std::unique_ptr<View> v) {
  v->fParent = this;
  YGNodeInsertChild(fNode, v->fNode, YGNodeGetChildCount(fNode));
  v->attach(fWin);
  fKids.push_back(std::move(v));
  relayout();
  return fKids.back().get();
}

void View::removeChild(View* v) {
  for (size_t i = 0; i < fKids.size(); ++i)
    if (fKids[i].get() == v) {
      invalidate();
      YGNodeRemoveChild(fNode, v->fNode);
      fKids.erase(fKids.begin() + i);
      relayout();
      return;
    }
}

void View::clearChildren() {
  invalidate();
  for (auto& k : fKids) YGNodeRemoveChild(fNode, k->fNode);
  fKids.clear();
  relayout();
}

View& View::width(float w) { YGNodeStyleSetWidth(fNode, w); relayout(); return *this; }
View& View::height(float h) { YGNodeStyleSetHeight(fNode, h); relayout(); return *this; }
View& View::widthPct(float p) { YGNodeStyleSetWidthPercent(fNode, p); relayout(); return *this; }
View& View::minWidth(float w) { YGNodeStyleSetMinWidth(fNode, w); relayout(); return *this; }
View& View::grow(float g) { YGNodeStyleSetFlexGrow(fNode, g); YGNodeStyleSetFlexBasis(fNode, 0); relayout(); return *this; }
View& View::shrink(float s) { YGNodeStyleSetFlexShrink(fNode, s); relayout(); return *this; }
View& View::row() { YGNodeStyleSetFlexDirection(fNode, YGFlexDirectionRow); relayout(); return *this; }
View& View::wrap() { YGNodeStyleSetFlexWrap(fNode, YGWrapWrap); relayout(); return *this; }
View& View::padding(float a) { YGNodeStyleSetPadding(fNode, YGEdgeAll, a); relayout(); return *this; }
View& View::padding(float v, float h) {
  YGNodeStyleSetPadding(fNode, YGEdgeVertical, v);
  YGNodeStyleSetPadding(fNode, YGEdgeHorizontal, h);
  relayout();
  return *this;
}
View& View::margin(float a) { YGNodeStyleSetMargin(fNode, YGEdgeAll, a); relayout(); return *this; }
View& View::gap(float g) { YGNodeStyleSetGap(fNode, YGGutterAll, g); relayout(); return *this; }
static YGAlign al(int a) { return a == 1 ? YGAlignCenter : a == 2 ? YGAlignFlexEnd : a == 3 ? YGAlignStretch : YGAlignFlexStart; }
View& View::alignItems(int a) { YGNodeStyleSetAlignItems(fNode, al(a)); relayout(); return *this; }
View& View::alignSelf(int a) { YGNodeStyleSetAlignSelf(fNode, al(a)); relayout(); return *this; }
View& View::justify(int j) {
  YGNodeStyleSetJustifyContent(fNode, j == 1 ? YGJustifyCenter : j == 2 ? YGJustifyFlexEnd : j == 3 ? YGJustifySpaceBetween
                                                                                                    : YGJustifyFlexStart);
  relayout();
  return *this;
}

static YGSize measureThunk(YGNodeConstRef n, float w, YGMeasureMode wm, float h, YGMeasureMode hm) {
  View* v = (View*)YGNodeGetContext(n);
  SkSize s = v->measure(wm == YGMeasureModeUndefined ? 1e6f : w, wm == YGMeasureModeExactly,
                        hm == YGMeasureModeUndefined ? 1e6f : h, hm == YGMeasureModeExactly);
  return {s.width(), s.height()};
}
void View::setMeasured() { YGNodeSetMeasureFunc(fNode, measureThunk); }

SkRect View::winRect() const {
  SkRect r = fFrame;
  for (const View* p = fParent; p; p = p->fParent) r.offset(p->fFrame.x() + p->scrollOff.x(), p->fFrame.y() + p->scrollOff.y());
  return r;
}

SkPoint View::toLocal(SkPoint win) const {
  SkRect r = winRect();
  return {win.x() - r.x(), win.y() - r.y()};
}

void View::setHidden(bool h) {
  if (h == fHidden) return;
  if (h) invalidate();
  fHidden = h;
  YGNodeStyleSetDisplay(fNode, h ? YGDisplayNone : YGDisplayFlex);
  if (h && fWin) fWin->forget(this);
  relayout();
}

void View::setEnabled(bool e) {
  if (e == fEnabled) return;
  fEnabled = e;
  themeChanged();  // drops cached text, which is drawn in the disabled colour
  invalidate();
  for (auto& k : fKids) k->setEnabled(e);
}

void View::invalidate() { invalidate(bounds()); }
void View::invalidate(const SkRect& local) {
  if (!fWin || fHidden) return;
  SkRect r = winRect();
  SkRect l = local.makeOffset(r.x(), r.y()).makeOutset(outset, outset);
  // clip to every clipping ancestor (a scrolled-away child dirties nothing)
  for (const View* p = fParent; p; p = p->fParent)
    if (p->clips && !l.intersect(p->winRect())) return;
  fWin->invalidateWin(l);
}
void View::relayout() {
  if (YGNodeHasMeasureFunc(fNode)) YGNodeMarkDirty(fNode);
  if (fWin) fWin->layoutDirty();
}
void View::animate() { if (fWin) fWin->animate(this); }
void View::wakeAt(double t) { if (fWin) fWin->wakeAt(this, t); }
void View::focus() { if (fWin) fWin->focus(this); }
double View::now() const { return fWin ? fWin->now() : 0; }

// ======================================================================= Window

Window::Window(Host& host, const TextKit& text) : fHost(host), fText(text), fTheme(Theme::load("orbit")) {}

Window::~Window() {
  fLayers.clear();
  fRoot.reset();
}

Materials& Window::materials() {
  if (!fMat) fMat = std::make_unique<Materials>(*this);
  return *fMat;
}

void Window::setRoot(std::unique_ptr<View> r) {
  fRoot = std::move(r);
  fRoot->attach(this);
  invalidateAll();
  layoutDirty();
}

static void themeWalk(View* v) {
  v->themeChanged();
  v->relayout();
  for (auto& k : v->children()) themeWalk(k.get());
}

void Window::setTheme(const std::string& id) {
  float z = fTheme.zoom;
  fTheme = Theme::load(id);
  fTheme.zoom = z;
  if (fRoot) themeWalk(fRoot.get());
  for (auto& l : fLayers) themeWalk(l.v.get());
  invalidateAll();
  layoutDirty();
}

void Window::setZoom(float z) {
  z = std::clamp(z, 0.75f, 1.5f);
  if (z == fTheme.zoom) return;
  fTheme.zoom = z;
  invalidateAll();
  layoutDirty();
}

void Window::invalidateWin(const SkRect& r) {
  if (fAllDirty || r.isEmpty()) return;
  SkRect u = r;
  // glass blurs what is under it: an area touching a glass view is redrawn with the whole glass and the blur's reach
  auto glass = [this](SkRect& u) {
    if (fMat)
      for (auto& b : fMat->backdrops) {
        if (b.v->hidden()) continue;
        SkRect g = b.v->winRect().makeOutset(b.reach, b.reach);
        if (SkRect::Intersects(g, u) && !u.contains(g)) u.join(g);
      }
  };
  glass(u);
  // merge with any rectangle it touches, or a close neighbour of the same height in the same row (a row of meters
  // becomes one band instead of collapsing the whole window into one box); past 24 rectangles, one bounding box
  auto area = [](const SkRect& a) { return a.width() * a.height(); };
  for (size_t i = 0; i < fDirty.size();) {
    SkRect j = u;
    j.join(fDirty[i]);
    const SkRect& d = fDirty[i];
    bool sameRow = std::fabs(d.top() - u.top()) < 1 && std::fabs(d.bottom() - u.bottom()) < 1 &&
                   SkRect::Intersects(d, u.makeOutset(16, 0));
    if (SkRect::Intersects(d, u.makeOutset(2, 2)) || (sameRow && area(j) <= 1.8f * (area(u) + area(d)))) {
      u = j;
      fDirty.erase(fDirty.begin() + i);
      i = 0;
    } else {
      ++i;
    }
  }
  glass(u);
  fDirty.push_back(u);
  if (fDirty.size() > 24) {
    SkRect b = fDirty[0];
    for (auto& d : fDirty) b.join(d);
    glass(b);  // the bounding box may now cut through a glass
    fDirty = {b};
  }
  fHost.requestFrame();
}

void Window::invalidateAll() {
  fAllDirty = true;
  fDirty.clear();
  fHost.requestFrame();
}

void Window::animate(View* v) {
  if (std::find(fAnim.begin(), fAnim.end(), v) == fAnim.end()) fAnim.push_back(v);
  fHost.requestFrame();
}

void Window::wakeAt(View* v, double t) {
  for (auto& w : fWakes)
    if (w.v == v) { w.t = std::min(w.t, t); return; }
  fWakes.push_back({v, t});
  fHost.requestFrame();
}

void Window::forget(View* v) {
  if (fHover == v) fHover = nullptr;
  if (fCapture == v) fCapture = nullptr;
  if (fFocus == v) fFocus = nullptr;
  if (fTipFor == v) { fTipFor = nullptr; fTipDue = -1; }
  if (fTip == v) fTip = nullptr;
  if (fArea == v) fArea = nullptr;
  fAnim.erase(std::remove(fAnim.begin(), fAnim.end(), v), fAnim.end());
  fWakes.erase(std::remove_if(fWakes.begin(), fWakes.end(), [v](const Wake& w) { return w.v == v; }), fWakes.end());
  fToasts.erase(std::remove(fToasts.begin(), fToasts.end(), v), fToasts.end());
  if (fMat) fMat->forget(v);
}

bool Window::needsFrame(double now) const {
  // pending wakes keep the clock running until they come due (the platform has no timers to give us; the cost is a
  // cheap frame that only copies the backing surface, see DrawStats::framesBlitOnly)
  return fAllDirty || !fDirty.empty() || fLayoutDirty || !fAnim.empty() || !fWakes.empty() || fTipDue >= 0;
}

// ---- layout

void Window::collectMoved(View* v, float ox, float oy) {
  SkRect f = SkRect::MakeXYWH(YGNodeLayoutGetLeft(v->fNode), YGNodeLayoutGetTop(v->fNode), YGNodeLayoutGetWidth(v->fNode),
                              YGNodeLayoutGetHeight(v->fNode));
  v->fFrame = f;
  SkRect w = f.makeOffset(ox, oy);
  if (w != v->fLastWin && !v->fHidden) {
    invalidateWin(v->fLastWin.makeOutset(v->outset, v->outset));
    invalidateWin(w.makeOutset(v->outset, v->outset));
    v->fLastWin = w;
  }
  for (auto& k : v->fKids)
    if (!k->fHidden) collectMoved(k.get(), w.x() + v->scrollOff.x(), w.y() + v->scrollOff.y());
}

void Window::layoutLayer(Layer& l) {
  View* v = l.v.get();
  YGNodeCalculateLayout(v->fNode, YGUndefined, YGUndefined, YGDirectionLTR);
  float w = YGNodeLayoutGetWidth(v->fNode), h = YGNodeLayoutGetHeight(v->fNode);
  float x = std::clamp(l.at.x(), 4.f, std::max(4.f, fSize.width() - w - 4));
  float y = std::clamp(l.at.y(), 4.f, std::max(4.f, fSize.height() - h - 4));
  if (l.modal) {  // dialogs centre
    x = std::round((fSize.width() - w) / 2);
    y = std::round((fSize.height() - h) / 2.5f);
  }
  YGNodeStyleSetPosition(v->fNode, YGEdgeLeft, x);
  YGNodeStyleSetPosition(v->fNode, YGEdgeTop, y);
  YGNodeStyleSetPositionType(v->fNode, YGPositionTypeAbsolute);
  YGNodeCalculateLayout(v->fNode, YGUndefined, YGUndefined, YGDirectionLTR);
  v->fFrame = SkRect::MakeXYWH(x, y, w, h);
  SkRect old = v->fLastWin;
  for (auto& k : v->fKids) collectMoved(k.get(), x, y);
  if (old != v->fFrame) {
    invalidateWin(old.makeOutset(12, 12));
    invalidateWin(v->fFrame.makeOutset(12, 12));
    v->fLastWin = v->fFrame;
  }
}

void Window::layoutAll() {
  fLayoutDirty = false;
  YGConfigSetPointScaleFactor(cfg(), fScale * fTheme.zoom);
  if (fRoot) {
    YGNodeCalculateLayout(fRoot->fNode, fSize.width(), fSize.height(), YGDirectionLTR);
    collectMoved(fRoot.get(), 0, 0);
  }
  // toasts stack up from the bottom right
  float y = fSize.height() - 12;
  for (auto it = fToasts.rbegin(); it != fToasts.rend(); ++it)
    for (auto& l : fLayers)
      if (l.v.get() == *it) {
        YGNodeCalculateLayout(l.v->fNode, YGUndefined, YGUndefined, YGDirectionLTR);
        y -= YGNodeLayoutGetHeight(l.v->fNode);
        l.at = {fSize.width() - YGNodeLayoutGetWidth(l.v->fNode) - 12, y};
        y -= 8;
      }
  for (auto& l : fLayers) layoutLayer(l);
}

// ---- drawing

void Window::paintTree(View* v, SkCanvas* c, const Ctx& x, const SkRect& clip) {
  if (v->fHidden) return;
  SkRect r = v->fFrame;
  if (!SkRect::Intersects(r.makeOutset(v->outset, v->outset), clip)) return;
  // task NPF: meters under an opaque view are drawn now, so the view covers them instead of the pass drawing them on top
  if (fMat && v->coversMeters && fMat->meters.pending()) fMat->meters.flush(c, fTheme);
  c->save();
  c->translate(r.x(), r.y());
  if (v->alpha < 1) {
    if (v->alpha <= 0.004f) { c->restore(); return; }
    SkRect lb = v->bounds().makeOutset(v->outset, v->outset);
    c->saveLayerAlphaf(&lb, v->alpha);
  }
  const size_t metersBefore = fMat ? fMat->meters.pending() : 0;
  v->paint(c, x);
  ++fStats.viewsPainted;
  if (!v->fKids.empty()) {
    c->save();
    SkRect cl = clip.makeOffset(-r.x(), -r.y());
    if (v->clips) {
      c->clipRect(v->bounds());
      if (!cl.intersect(v->bounds())) cl.setEmpty();
    }
    c->translate(v->scrollOff.x(), v->scrollOff.y());
    cl.offset(-v->scrollOff.x(), -v->scrollOff.y());
    if (!cl.isEmpty())
      for (auto& k : v->fKids) paintTree(k.get(), c, x, cl);
    c->restore();
  }
  // a fader cap or pan line over its own meters: draw those meters first (one small draw for this view)
  if (fMat && v->paintsOverMeters && fMat->meters.pending() > metersBefore) fMat->meters.flush(c, fTheme);
  v->paintOver(c, x);
  if (v->alpha < 1) c->restore();
  c->restore();
}

void Window::runWakes() {
  for (size_t i = 0; i < fWakes.size();) {
    if (fWakes[i].t <= fNow) {
      View* v = fWakes[i].v;
      fWakes.erase(fWakes.begin() + i);
      v->wake(fNow);
      i = 0;
    } else {
      ++i;
    }
  }
  if (fTipDue >= 0 && fNow >= fTipDue) showTip();
}

void Window::draw(SkCanvas* target, int widthPx, int heightPx, float scale, double now, bool full) {
  fNow = now;
  fGrave.clear();
  const float k = scale * fTheme.zoom;
  SkSize sz{widthPx / k, heightPx / k};
  if (sz != fSize || scale != fScale) {
    fSize = sz;
    fScale = scale;
    fLayoutDirty = true;
    fAllDirty = true;
  }
  runWakes();
  // animations: walk a copy (a tick may start, stop or destroy others); a destroyed or closed view has already been
  // removed from fAnim by forget(), so membership is checked before each tick
  auto anim = fAnim;
  for (View* v : anim) {
    auto it = std::find(fAnim.begin(), fAnim.end(), v);
    if (it == fAnim.end()) continue;
    if (!v->tick(now)) {
      it = std::find(fAnim.begin(), fAnim.end(), v);
      if (it != fAnim.end()) fAnim.erase(it);
    }
  }
  if (fLayoutDirty) layoutAll();
  if (View* a = activeArea(); fArea || !fAreaRect.isEmpty()) {  // the outline follows its area when that moves or hides
    bool shown = a != nullptr;
    for (View* v = a; v; v = v->fParent) shown = shown && !v->fHidden;
    const SkRect now2 = shown ? a->winRect() : SkRect::MakeEmpty();
    if (now2 != fAreaRect) {
      for (const SkRect& r : {fAreaRect, now2})
        if (!r.isEmpty())
          for (const SkRect& e : {SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 2), SkRect::MakeLTRB(r.left(), r.bottom() - 2, r.right(), r.bottom()),
                                  SkRect::MakeLTRB(r.left(), r.top(), r.left() + 2, r.bottom()), SkRect::MakeLTRB(r.right() - 2, r.top(), r.right(), r.bottom())})
            invalidateWin(e);
      fAreaRect = now2;
    }
    if (!shown) fArea = nullptr;
  }

  if (!fBacking || fBacking->width() != widthPx || fBacking->height() != heightPx) {
    SkImageInfo ii = SkImageInfo::MakeN32Premul(widthPx, heightPx, target->imageInfo().refColorSpace());
    fBacking = target->makeSurface(ii);
    if (!fBacking) fBacking = SkSurfaces::Raster(ii);
    fAllDirty = true;
  }
  if (full) fAllDirty = true;

  fStats.viewsPainted = 0;
  const SkRect win = SkRect::MakeWH(fSize.width(), fSize.height());
  std::vector<SkRect> rects;
  if (fAllDirty) {
    rects = {win};
  } else {
    for (auto& d : fDirty) {
      // snap to whole device pixels so antialiased edges are redrawn completely
      SkRect px = SkRect::Make(SkRect::MakeLTRB(d.left() * k, d.top() * k, d.right() * k, d.bottom() * k).roundOut());
      SkRect pt = SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k);
      if (pt.intersect(win)) rects.push_back(pt);
    }
  }
  fDirty.clear();
  const bool wasAll = fAllDirty;
  fAllDirty = false;

  if (!rects.empty()) {
    SkCanvas* c = fBacking->getCanvas();
    Ctx x{fTheme, fText, now};
    double area = 0;
    for (const SkRect& r : rects) {
      area += r.width() * r.height();
      c->save();
      c->scale(k, k);
      c->clipRect(r);
      c->drawColor(fTheme.bg, SkBlendMode::kSrc);
      if (fMat) fMat->meters.beginRect();
      if (fRoot) paintTree(fRoot.get(), c, x, r);
      if (fMat) fMat->meters.flush(c, fTheme);  // every meter of this area in one draw, over the tree, under the layers
      paintArea(c, r);
      for (auto& l : fLayers) {
        if (l.modal) {  // dim what is under a dialog
          c->save();
          c->drawColor(SkColorSetARGB(110, 0, 0, 0));
          c->restore();
        }
        paintTree(l.v.get(), c, x, r);
        if (fMat) fMat->meters.flush(c, fTheme);  // meters of a floating window or dialog: inside it, under the next layer
      }
      c->restore();
    }
    ++fStats.framesDrawn;
    if (wasAll) ++fStats.framesFull;
    fStats.dirtyRects = (int)rects.size();
    fStats.dirtyShare = std::min(1.0, area / std::max(1.0, (double)win.width() * win.height()));
  } else {
    ++fStats.framesBlitOnly;
  }
  SkPaint copy;
  copy.setBlendMode(SkBlendMode::kSrc);  // a plain copy, no blending
  fBacking->draw(target, 0, 0, SkSamplingOptions(), &copy);
}

// ---- hit testing and input

View* Window::hitIn(View* v, SkPoint p) const {
  if (v->fHidden || !v->fFrame.makeOutset(v->hitPad, v->hitPad).contains(p.x(), p.y())) return nullptr;
  SkPoint q{p.x() - v->fFrame.x() - v->scrollOff.x(), p.y() - v->fFrame.y() - v->scrollOff.y()};
  for (auto it = v->fKids.rbegin(); it != v->fKids.rend(); ++it)
    if (View* h = hitIn(it->get(), q)) return h;
  return v->hitSelf({p.x() - v->fFrame.x(), p.y() - v->fFrame.y()}) ? v : nullptr;
}

View* Window::hitTest(SkPoint p, View** layerOut) const {
  for (auto it = fLayers.rbegin(); it != fLayers.rend(); ++it) {
    if (it->v.get() == fTip) continue;  // tooltips never take the pointer
    if (View* h = hitIn(it->v.get(), p)) {
      if (layerOut) *layerOut = it->v.get();
      return h;
    }
    if (it->modal) return nullptr;  // a dialog blocks everything under it
  }
  if (layerOut) *layerOut = nullptr;
  return fRoot ? hitIn(fRoot.get(), p) : nullptr;
}

void Window::setHover(View* v) {
  if (v == fHover) return;
  View* old = View::alive(fHover) ? fHover : nullptr;
  fHover = v;
  if (old) { old->fHover = false; old->hoverChanged(); }
  if (v) { v->fHover = true; v->hoverChanged(); }
  // tooltip: the nearest view with a tip
  View* t = v;
  while (t && t->tip.empty() && t->cmd.empty()) t = t->fParent;
  tooltipTarget(t);
}

void Window::tooltipTarget(View* t) {
  if (t == fTipFor) return;
  fTipFor = t;
  if (fTip) { closeLayer(fTip); fTip = nullptr; }
  fTipDue = t ? fNow + 0.6 : -1;
  if (t) fHost.requestFrame();
}

void Window::showTip() {
  fTipDue = -1;
  if (!tipsOn || !fTipFor || fCapture) return;
  SkRect r = fTipFor->winRect();
  fTip = openLayer(makeTooltip(tipText(fTipFor)), {r.x(), r.bottom() + 6}, false, false);
}

std::string Window::tipText(const View* v) const {
  const std::string k = !v->cmd.empty() && keyOf ? keyOf(v->cmd) : std::string();
  if (k.empty()) return v->tip;
  // the key goes behind the first sentence: "Play / stop (Space)", "Metronome (K). Right-click: count-in"
  const size_t dot = v->tip.find(". ");
  return dot == std::string::npos ? v->tip + " (" + k + ")" : v->tip.substr(0, dot) + " (" + k + ")" + v->tip.substr(dot);
}

void Window::updatePointer() {
  View* v = fCapture ? fCapture : fHover;
  if (v && !View::alive(v)) v = nullptr;
  Cursor c = Cursor::None;
  std::string hint;
  for (View* w = v; w && (c == Cursor::None || hint.empty()); w = w->fParent) {
    const SkPoint q = w->toLocal(fPtr);
    if (c == Cursor::None && w->fEnabled) c = w->cursorAt(q, fMods);
    if (hint.empty()) hint = w->hintAt(q);
    if (hint.empty() && !w->tip.empty()) hint = tipText(w);
  }
  if (c == Cursor::None) c = Cursor::Arrow;
  if (c != fCursor) { fCursor = c; fHost.setCursor(c); }
  if (hint != fHint) { fHint = hint; if (onHint) onHint(fHint, fMods); }
}

void Window::modifiers(uint32_t mods) {
  if (mods == fMods) return;
  fMods = mods;
  if (onHint) onHint(fHint, fMods);
  updatePointer();
}

// ---- areas

static void collectFocusable(View* v, std::vector<View*>& out) {
  if (v->hidden() || !v->enabled()) return;
  if (v->canFocus()) out.push_back(v);
  for (auto& k : v->children()) collectFocusable(k.get(), out);
}

void Window::setArea(View* a) {
  if (a == fArea) return;
  fArea = a;
  fHost.requestFrame();
}

void Window::nextArea(bool back) {
  if (!areas) return;
  std::vector<View*> all;
  for (View* a : areas()) {
    bool shown = a != nullptr;
    for (View* v = a; v; v = v->fParent) shown = shown && !v->fHidden;
    if (shown) all.push_back(a);
  }
  if (all.empty()) return;
  auto it = std::find(all.begin(), all.end(), fArea);
  int i = it == all.end() ? (back ? 0 : -1) : int(it - all.begin());
  i = (i + (back ? -1 : 1) + (int)all.size()) % (int)all.size();
  std::vector<View*> in;
  collectFocusable(all[i], in);
  keyFocus = true;
  focus(in.empty() ? nullptr : in[0]);
  setArea(all[i]);
}

void Window::paintArea(SkCanvas* c, const SkRect& clip) {
  if (!fArea || fAreaRect.isEmpty() || !SkRect::Intersects(fAreaRect, clip)) return;
  SkPaint p;
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1);
  p.setColor(withAlpha(fTheme.accent, 0.6f));
  c->drawRect(fAreaRect.makeInset(0.5f, 0.5f), p);
}

void Window::pointer(const PointerEvent& in) {
  fMods = in.kind == PointerEvent::Leave ? fMods : in.mods;
  route(in);
  updatePointer();
}

void Window::route(const PointerEvent& in) {
  PointerEvent e = in;
  e.x /= fTheme.zoom;
  e.y /= fTheme.zoom;
  SkPoint p{e.x, e.y};
  fPtr = p;
  if (e.kind == PointerEvent::Leave) {
    setHover(nullptr);
    return;
  }
  if (fCapture && !View::alive(fCapture)) fCapture = nullptr;  // freed without the window hearing of it
  if (fHover && !View::alive(fHover)) fHover = nullptr;
  if (fFocus && !View::alive(fFocus)) fFocus = nullptr;
  if (fCapture && e.kind != PointerEvent::Down) {
    View* c = fCapture;
    c->pointer(e, c->toLocal(p));
    if (e.kind == PointerEvent::Up) {
      fCapture = nullptr;
      View* layer = nullptr;
      setHover(hitTest(p, &layer));
    }
    return;
  }
  View* layer = nullptr;
  View* h = hitTest(p, &layer);
  if (e.kind == PointerEvent::Move) {
    setHover(h);
    for (View* v = h; v; v = v->fParent)
      if ((v->fEnabled && v->pointer(e, v->toLocal(p))) || !View::alive(v)) break;
    return;
  }
  if (e.kind == PointerEvent::Down) {
    keyFocus = false;
    if (fTip) { closeLayer(fTip); fTip = nullptr; }
    fTipDue = -1;
    // a press outside the open menus closes them and is used up (as the page's menus do)
    bool insideMenu = false;
    for (auto& l : fLayers)
      if (l.v.get() == layer) insideMenu = true;
    std::vector<View*> close;
    for (auto& l : fLayers)
      if (l.closeOutside && !l.modal && !insideMenu) close.push_back(l.v.get());
    for (View* v : close) closeLayer(v);
    if (!close.empty()) return;
    View* f = h;
    while (f && !(f->canFocus() && f->fEnabled)) f = f->fParent;
    if (f || !layer) focus(f);
    for (View* v = h; v; v = v->fParent) {
      if (v->fEnabled && v->pointer(e, v->toLocal(p))) {
        fCapture = View::alive(v) ? v : nullptr;
        break;
      }
      if (!View::alive(v)) break;  // the handler freed its own tree: stop walking up through freed parents
    }
  }
}

void Window::scroll(const ScrollEvent& in) {
  ScrollEvent e = in;
  e.x /= fTheme.zoom;
  e.y /= fTheme.zoom;
  SkPoint p{e.x, e.y};
  for (View* v = hitTest(p); v; v = v->fParent)
    if (v->scroll(e, v->toLocal(p))) {
      setHover(hitTest(p));  // content moved under the pointer
      updatePointer();
      return;
    }
}

void Window::focus(View* v) {
  if (v == fFocus) return;
  View* old = View::alive(fFocus) ? fFocus : nullptr;
  fFocus = v;
  if (old) { old->fFocus = false; old->focusChanged(); }
  if (v) { v->fFocus = true; v->focusChanged(); }
  if (v && areas) {  // the innermost area that holds the focus
    const std::vector<View*> all = areas();
    for (View* p = v; p; p = p->fParent)
      if (std::find(all.begin(), all.end(), p) != all.end()) { setArea(p); break; }
  }
}


void Window::cycleFocus(bool back) {
  std::vector<View*> all;
  View* scope = nullptr;
  for (auto& l : fLayers)
    if (l.modal) scope = l.v.get();
  collectFocusable(scope ? scope : fRoot.get(), all);
  keyFocus = true;
  if (all.empty()) return;
  auto it = std::find(all.begin(), all.end(), fFocus);
  int i = it == all.end() ? (back ? 0 : -1) : int(it - all.begin());
  i = (i + (back ? -1 : 1) + (int)all.size()) % (int)all.size();
  focus(all[i]);
}

void Window::replaceShortcuts(const std::string& owner, std::vector<Shortcut> list) {
  std::vector<Shortcut> out;
  bool placed = false;
  for (auto& s : fShortcuts) {
    if (s.owner != owner) { out.push_back(std::move(s)); continue; }
    if (!placed) { for (auto& n : list) out.push_back(n); placed = true; }
  }
  if (!placed) for (auto& n : list) out.push_back(n);
  fShortcuts = std::move(out);
}

bool Window::key(const KeyEvent& e) {
  if (fFocus && !View::alive(fFocus)) fFocus = nullptr;
  if (!e.down) {
    for (View* v = fFocus; v; v = v->fParent)
      if (v->fEnabled && v->keyUp(e)) return true;
    return false;
  }
  // the top layer (an open menu or dialog) gets keys first
  if (View* t = topLayer()) {
    if (t->key(e)) return true;
    if (e.key == Key::Escape) { closeLayer(t); return true; }
  }
  for (View* v = fFocus; v; v = v->fParent)
    if (v->fEnabled && v->key(e)) return true;
  const uint32_t mods = e.mods & (kPrimary | kShift | kAlt);
  for (auto& s : fShortcuts)
    if (s.key == e.key && s.mods == mods) {
      s.run();
      return true;
    }
  if (e.key == Key::Tab && !(e.mods & (kPrimary | kAlt))) {
    cycleFocus(e.mods & kShift);
    return true;
  }
  if (e.key == Key::Escape && fFocus) {
    focus(nullptr);
    return true;
  }
  return false;
}

bool Window::text(const TextEvent& e) {
  if (fFocus && !View::alive(fFocus)) fFocus = nullptr;
  for (View* v = fFocus; v; v = v->fParent)
    if (v->fEnabled && v->text(e)) return true;
  return false;
}

// ---- layers

View* Window::openLayer(std::unique_ptr<View> v, SkPoint at, bool modal, bool closeOutside) {
  View* p = v.get();
  v->attach(this);
  fLayers.push_back({std::move(v), at, modal, closeOutside});
  if (modal) invalidateAll();  // the dim covers the whole window
  layoutDirty();
  return p;
}

void Window::closeLayer(View* v) {
  for (size_t i = 0; i < fLayers.size(); ++i)
    if (fLayers[i].v.get() == v) {
      invalidateWin(v->fFrame.makeOutset(12, 12));
      if (fLayers[i].modal) invalidateAll();
      v->attach(nullptr);  // forgets hover, capture, focus, ticks and wakes of the whole layer
      fGrave.push_back(std::move(fLayers[i].v));  // freed at the next frame: the caller may be the layer itself
      fLayers.erase(fLayers.begin() + i);
      layoutDirty();
      return;
    }
}

void Window::closeLayersAbove(View* keep) {
  for (size_t i = fLayers.size(); i-- > 0;) {
    if (fLayers[i].v.get() == keep) return;
    // task NUI13: floating windows (opened with closeOutside = false: plug-in windows, device layers) stay
    if (!fLayers[i].modal && fLayers[i].closeOutside && fLayers[i].v.get() != fTip &&
        std::find(fToasts.begin(), fToasts.end(), fLayers[i].v.get()) == fToasts.end())
      closeLayer(fLayers[i].v.get());
  }
}

bool Window::hasLayer(const View* v) const {
  for (auto& l : fLayers)
    if (l.v.get() == v) return true;
  return false;
}

View* Window::topLayer() const {
  for (auto it = fLayers.rbegin(); it != fLayers.rend(); ++it)
    if (it->v.get() != fTip && std::find(fToasts.begin(), fToasts.end(), it->v.get()) == fToasts.end())
      return it->v.get();
  return nullptr;
}

void Window::placeLayer(View* v, SkPoint at) {
  for (auto& l : fLayers)
    if (l.v.get() == v) l.at = at;
  layoutDirty();
}

void Window::notify(const std::string& text, int kind) {
  View* t = openLayer(makeToast(text, kind), {0, 0}, false, false);
  fToasts.push_back(t);
  t->animate();
  if (fToasts.size() > 4) closeLayer(fToasts.front());
}

}  // namespace fn::ui
