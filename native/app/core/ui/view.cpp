// Fortuan Native (task NUI stage 4): see view.h.
#include "core/ui/view.h"

#include "include/core/SkPaint.h"

#include "include/core/SkRRect.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <limits>
#include <utility>

#include "core/ui/materials.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkColorFilter.h"
#include "include/core/SkColorSpace.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkRegion.h"
#include "include/core/SkPicture.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkSurface.h"
#include "yoga/Yoga.h"

#include <unordered_set>

namespace fn::ui {

static YGConfigRef cfg() {
  static YGConfigRef c = [] {
    YGConfigRef k = YGConfigNew();
    YGConfigSetPointScaleFactor(k, 0);  // no rounding in Yoga: Window::pixelFrame does it
    return k;
  }();
  return c;
}

// ======================================================================= View

// every live view (task WLP crash fix, build 270: a mouse-up reached a captured view that was already freed). The window
// checks a remembered view (capture, hover, focus) against this set before it calls it.
static std::unordered_set<const View*>& liveViews() {
  // never destroyed: a view that goes while the app exits still takes itself out (libc++ crashes on a destroyed set)
  static auto& s = *new std::unordered_set<const View*>;
  return s;
}
bool View::alive(const View* v) { return v && liveViews().count(v); }

View::View() : fNode(YGNodeNewWithConfig(cfg())) {
  YGNodeSetContext(fNode, this);
  liveViews().insert(this);
}

View::~View() {
  liveViews().erase(this);
  if (!fGlassId.empty()) dropGlass();
  if (fWin) { fWin->forget(this); fWin->dropOverlay(this); }
  for (auto& k : fKids) YGNodeRemoveChild(fNode, k->fNode);
  fKids.clear();
  YGNodeFree(fNode);
}

void View::attach(Window* w) {
  if (fWin && fWin != w) {
    fWin->forget(this);
    fWin->dropOverlay(this);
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

std::unique_ptr<View> View::takeChild(View* v) {
  for (size_t i = 0; i < fKids.size(); ++i)
    if (fKids[i].get() == v) {
      invalidate();
      YGNodeRemoveChild(fNode, v->fNode);
      std::unique_ptr<View> own = std::move(fKids[i]);
      fKids.erase(fKids.begin() + i);
      own->fParent = nullptr;
      relayout();
      return own;
    }
  return nullptr;
}

void View::orderChildren(const std::vector<View*>& order) {
  if (order.size() != fKids.size()) return;
  bool same = true;
  for (size_t i = 0; i < order.size(); ++i) same &= fKids[i].get() == order[i];
  if (same) return;
  std::vector<std::unique_ptr<View>> now;
  for (View* v : order)
    for (auto& k : fKids) if (k && k.get() == v) { now.push_back(std::move(k)); break; }
  for (auto& k : fKids) if (k) now.push_back(std::move(k));  // never lose one
  fKids = std::move(now);
  YGNodeRemoveAllChildren(fNode);
  for (size_t i = 0; i < fKids.size(); ++i) YGNodeInsertChild(fNode, fKids[i]->fNode, i);
  invalidate();
  relayout();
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
  for (const View* p = fParent; p; p = p->fParent) {
    r.offset(p->scrollOff.x(), p->scrollOff.y());
    if (p->fScale != 1) r = SkRect::MakeLTRB(r.left() * p->fScale, r.top() * p->fScale, r.right() * p->fScale, r.bottom() * p->fScale);
    r.offset(p->fFrame.x(), p->fFrame.y());
  }
  return r;
}

SkPoint View::toLocal(SkPoint win) const {
  SkRect r = winRect();
  const float s = winScale();
  return {(win.x() - r.x()) / s, (win.y() - r.y()) / s};
}

void View::setHidden(bool h) {
  if (h == fHidden) return;
  if (h) invalidate();
  fHidden = h;
  YGNodeStyleSetDisplay(fNode, h ? YGDisplayNone : YGDisplayFlex);
  if (h && fWin) { fWin->forget(this); stilled(); }
  relayout();
}

void View::setEnabled(bool e) {
  if (e == fEnabled) return;
  fEnabled = e;
  themeChanged();  // drops cached text, which is drawn in the disabled colour
  invalidate();
  for (auto& k : fKids) k->setEnabled(e);
}

void View::setUnder(float h, float left, float right, float over) {
  if (h == fUnder && left == fUnderL && right == fUnderR && over == fOver) return;
  if (h < fUnder || left < fUnderL || right < fUnderR || over < fOver) invalidate();
  fOver = over;
  fUnder = h;
  fUnderL = left;
  fUnderR = right;
  invalidate();
}

void View::invalidate() { invalidate(area()); }
void View::invalidate(const SkRect& local) {
  if (!fWin || fHidden) return;
  for (const View* p = fParent; p; p = p->fParent)
    if (p->stand && p->alpha <= 0.004f) { p->stand->behind(); return; }  // not drawn: nothing to redraw
  SkRect r = winRect();
  const float s = winScale();
  SkRect l = local.makeOutset(outset, outset);
  l = SkRect::MakeXYWH(r.x() + l.x() * s, r.y() + l.y() * s, l.width() * s, l.height() * s);
  // clip to every clipping ancestor (a scrolled-away child dirties nothing), but not a window's title to its window: it
  // stands across the window's edge and is painted outside the clip (paintTree)
  for (const View *k = this, *p = fParent; p; k = p, p = p->fParent)
    if (p->clips && p->ear != k && !l.intersect(p->winArea())) return;
  fWin->invalidateFrom(this, l);
}
void View::relayout() {
  if (YGNodeHasMeasureFunc(fNode)) YGNodeMarkDirty(fNode);
  if (fWin) fWin->layoutDirty();
}
void View::placeNow(SkRect r) {
  YGNodeStyleSetPositionType(fNode, YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(fNode, YGEdgeLeft, r.left());
  YGNodeStyleSetPosition(fNode, YGEdgeTop, r.top());
  YGNodeStyleSetWidth(fNode, r.width());
  YGNodeStyleSetHeight(fNode, r.height());
  // not laid out yet, or a layout is coming anyway: that one places it
  if (!fWin || !fParent || fWin->layoutPending() || !fKids.empty() || fParent->fLastWin.isEmpty()) { relayout(); return; }
  // what Window::pixelFrame makes of these numbers: the place rounded to the pixel grid on its own, the size from the
  // rounded edges in the window
  double ax = 0, ay = 0;
  for (YGNodeRef p = YGNodeGetParent(fNode); p; p = YGNodeGetParent(p)) { ax += YGNodeLayoutGetLeft(p); ay += YGNodeLayoutGetTop(p); }
  const double k = fWin->pixelScale();
  auto grid = [k](double v) { return k > 0 ? std::floor(v * k + 0.5) / k : v; };
  SkRect f = SkRect::MakeXYWH((float)grid(r.left()), (float)grid(r.top()), (float)(grid(ax + r.right()) - grid(ax + r.left())),
                              (float)(grid(ay + r.bottom()) - grid(ay + r.top())));
  if (fScale != 1) f = SkRect::MakeXYWH(f.x(), f.y(), f.width() * fScale, f.height() * fScale);
  if (f == fFrame) return;
  fFrame = f;
  const SkRect w = winArea();
  if (w != fLastWin && !fHidden) {
    fWin->invalidateFrom(this, fLastWin.makeOutset(outset, outset));
    fWin->invalidateFrom(this, w.makeOutset(outset, outset));
  }
  fLastWin = w;
  laidOut();
}
void View::animate() { if (fWin) fWin->animate(this); }
void View::wakeAt(double t) { if (fWin) fWin->wakeAt(this, t); }
void View::useOverlay() { if (fWin) fWin->useOverlay(this); }
void View::overlayMoved() { if (fWin) fWin->overlayMoved(this); }
bool LinePos::moved(const View* v, double x, double lo, double hi) {
  const int p = x < lo || x > hi ? kGone : (int)std::lround(x * v->pixelScale());
  if (p == px) return false;
  px = p;
  return true;
}
float LinePos::snap(const View* v, float x) { return std::round(x * v->pixelScale()) / v->pixelScale(); }
SkRect LinePos::line(const View* v, float x, float width, float top, float bottom) {
  const float k = v->pixelScale(), w = std::max(1.f, std::round(width * k));
  return SkRect::MakeLTRB((std::round(x * k) - std::floor(w / 2)) / k, top, (std::round(x * k) - std::floor(w / 2) + w) / k, bottom);
}
std::string View::helpAt(SkPoint, SkRect*) const { return fWin ? fWin->tipText(this) : tip; }
float View::pixelScale() const { return fWin ? fWin->pixelScale() : 1; }
void View::focus() { if (fWin) fWin->focus(this); }
double View::now() const { return fWin ? fWin->now() : 0; }

// ======================================================================= Window

Window::Window(Host& host, const TextKit& text) : fHost(host), fText(text), fTheme(Theme::load(Theme::kDefault)) { setPageTheme(fTheme); }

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

static void themeWalk(View* v, bool sizes) {
  std::optional<ScreenColours> dark;
  if (v->screen) dark.emplace();
  v->themeChanged();
  if (sizes) v->relayout();
  for (auto& k : v->children()) themeWalk(k.get(), sizes);
}

void Window::setTheme(const std::string& id) {
  const Theme was = std::move(fTheme);
  fTheme = Theme::load(id);
  setPageTheme(fTheme);
  fTheme.zoom = was.zoom;
  if (fTheme.screen) fTheme.screen->zoom = was.zoom;
  // themes differ in their colours: nothing changes its size, so a drag on a theme slider lays nothing out
  const bool sizes = fTheme.fs1 != was.fs1 || fTheme.fs2 != was.fs2 || fTheme.fs3 != was.fs3 || fTheme.fs4 != was.fs4 || fTheme.radius != was.radius ||
                     fTheme.radiusL != was.radiusL || fTheme.radiusW != was.radiusW || fTheme.flat != was.flat;
  if (fRoot) themeWalk(fRoot.get(), sizes);
  for (auto& l : fLayers) themeWalk(l.v.get(), sizes);
  invalidateAll();
  if (sizes) layoutDirty();
}

void Window::setZoom(float z) {
  fZoomAsked = std::clamp(z, kZoomMin, kZoomMax);
  fitZoom();
}

void Window::fitZoom() {
  float z = fZoomAsked;
  if (fPtsW > 0 && z > 1) z = std::clamp(std::min(fPtsW / 480, fPtsH / 300), 1.f, z);
  if (z == fTheme.zoom) return;
  fTheme.zoom = z;
  if (fTheme.screen) fTheme.screen->zoom = z;
  invalidateAll();
  layoutDirty();
}

void Window::invalidateFrom(const View* v, const SkRect& r) {
  if (onInvalid) onInvalid(v, r);
  keptStale(v, r);  // also what a glass window hides: it comes back into sight later
  if (v && (fWinGlass || fPartGlass) && behindGlass(v, r)) return;
  if (v && split()) {  // a window behind the Mixer: what the Mixer hides of it is not drawn (a level that moves there costs nothing)
    const View* top = v;
    while (top->fParent) top = top->fParent;
    if (behindOver(top)) {
      std::vector<SkRRect> hides;
      over->covers(hides);
      SkRect in = SkRect::MakeEmpty();
      if (!hides.empty() && over->alpha >= 1) {
        in = hides[0].rect();
        in.inset(0, hides[0].getSimpleRadii().y() + 1);  // without the bands of its round corners
      }
      if (!in.intersect(r)) { invalidateWin(r); return; }
      invalidateWin(SkRect::MakeLTRB(r.left(), r.top(), r.right(), in.top()));
      invalidateWin(SkRect::MakeLTRB(r.left(), in.bottom(), r.right(), r.bottom()));
      invalidateWin(SkRect::MakeLTRB(r.left(), in.top(), in.left(), in.bottom()));
      invalidateWin(SkRect::MakeLTRB(in.right(), in.top(), r.right(), in.bottom()));
      return;
    }
  }
  bool hit = false;
  if (floating.main) for (const SkRect& f : floating.rects) hit |= SkRect::Intersects(f, r);
  if (hit) {
    const View* p = v;
    while (p && p != floating.main) p = p->parent();
    hit = p != nullptr;
  }
  if (!hit) { pastSheet(v, r); return; }
  std::vector<SkRect> rest{r};
  float gone = 0;
  for (const SkRect& f : floating.rects) {
    std::vector<SkRect> next;
    for (const SkRect& q : rest) {
      SkRect in = q;
      if (!in.intersect(f)) { next.push_back(q); continue; }
      gone += in.width() * in.height();
      if (q.top() < in.top()) next.push_back(SkRect::MakeLTRB(q.left(), q.top(), q.right(), in.top()));
      if (q.bottom() > in.bottom()) next.push_back(SkRect::MakeLTRB(q.left(), in.bottom(), q.right(), q.bottom()));
      if (q.left() < in.left()) next.push_back(SkRect::MakeLTRB(q.left(), in.top(), in.left(), in.bottom()));
      if (q.right() > in.right()) next.push_back(SkRect::MakeLTRB(in.right(), in.top(), q.right(), in.bottom()));
    }
    rest = std::move(next);
  }
  if (floating.changed && !fAllDirty) floating.changed(gone);
  for (const SkRect& q : rest) pastSheet(v, q);
}

// ---- the sheet (Window::Sheet)
bool Window::sheetOn() const { return sheet.v && View::alive(const_cast<View*>(sheet.v)) && sheet.v->fParent == fRoot.get() && shown(sheet.v) && sheet.v->alpha >= 1 && sheet.pane && !sheet.pane().isEmpty(); }

bool Window::underSheet(const View* v) const {  // painted before it
  const View* top = v;
  while (top && top->fParent && top->fParent != fRoot.get()) top = top->fParent;
  if (!top || top == sheet.v || top->fParent != fRoot.get()) return false;
  for (auto& k : fRoot->fKids) {
    if (k.get() == top) return true;
    if (k.get() == sheet.v) return false;
  }
  return false;
}

void Window::pastSheet(const View* v, const SkRect& r) {
  if (fAllDirty || !sheet.v || !sheetOn() || !underSheet(v)) { invalidateWin(r); return; }
  SkRect in = sheet.pane();
  if (!in.intersect(r)) { invalidateWin(r); return; }
  sheetChanged(in.width() * in.height());
  if (r.top() < in.top()) invalidateWin(SkRect::MakeLTRB(r.left(), r.top(), r.right(), in.top()));
  if (r.bottom() > in.bottom()) invalidateWin(SkRect::MakeLTRB(r.left(), in.bottom(), r.right(), r.bottom()));
  if (r.left() < in.left()) invalidateWin(SkRect::MakeLTRB(r.left(), in.top(), in.left(), in.bottom()));
  if (r.right() > in.right()) invalidateWin(SkRect::MakeLTRB(in.right(), in.top(), r.right(), in.bottom()));
}

void Window::sheetChanged(float area) {
  if (!sheet.glass) return;
  fSheetStale = true;
  const SkRect p = sheet.pane();
  const bool big = area >= p.width() * p.height() * 0.02f;
  const double due = fSheetTaken + (big ? 0.032 : 0.125), hz = std::clamp(fHost.displayHz(), 30.0, 480.0);
  if (fNow + 1 / hz >= due) renewSheet();
  else wakeAt(const_cast<View*>(sheet.v), due);
}

void Window::renewSheet() {
  fSheetDue = true;
  fHost.requestFrame();
}

void Window::wakeSheet() { if (fSheetStale && sheetOn()) renewSheet(); }

// what is behind the sheet, painted beside the screen
void Window::takeSheet(SkCanvas* c, const Ctx& x) {
  fSheetDue = fSheetStale = false;
  if (!sheet.glass || !sheetOn()) return;
  const float k = pixelScale();
  SkRect r = sheet.reads();
  if (!r.intersect(SkRect::MakeWH(fSize.width(), fSize.height()))) return;
  const SkIRect px = SkRect::MakeLTRB(r.left() * k, r.top() * k, r.right() * k, r.bottom() * k).roundOut();
  sk_sp<SkSurface> s = c->makeSurface(SkImageInfo::MakeN32Premul(px.size(), c->imageInfo().refColorSpace()));
  if (!s) return;
  paintAside(s->getCanvas(), x, px, k, Part::Before, sheet.v, SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k));
  sheet.take(c, s->makeImageSnapshot(), SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k), k);
  fSheetTaken = fNow;
}

void Window::paintAside(SkCanvas* q, const Ctx& x, const SkIRect& px, float k, Part part, const View* at, const SkRect& r) {  // px = the picture, k = its pixels a point, r = what of it is painted
  q->translate(-(float)px.left(), -(float)px.top());
  q->scale(k, k);
  q->drawColor(fTheme.bg, SkBlendMode::kSrc);
  auto told = std::move(onPaint);  // it counts what the screen shows
  onPaint = nullptr;
  if (fMat) fMat->meters.beginRect();
  fPart = part;
  fPartAt = at;
  fPastGlass = false;
  fAside = true;
  paintTree(fRoot.get(), q, x, r);
  fAside = false;
  fPart = Part::All;
  fPastGlass = false;
  if (fMat) fMat->meters.flush(q, fTheme);
  onPaint = std::move(told);
}

static constexpr size_t kMaxDirty = 24;  // changed areas kept apart in one frame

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
  // becomes one band instead of collapsing the whole window into one box)
  auto area = [](const SkRect& a) { return a.width() * a.height(); };
  auto add = [&](SkRect n) {
    for (size_t i = 0; i < fDirty.size();) {
      SkRect j = n;
      j.join(fDirty[i]);
      const SkRect& d = fDirty[i];
      bool sameRow = std::fabs(d.top() - n.top()) < 1 && std::fabs(d.bottom() - n.bottom()) < 1 &&
                     SkRect::Intersects(d, n.makeOutset(16, 0));
      // rectangles that only touch stay apart when their box would hold much more than they do: the gaps between the floating
      // devices are redrawn without the devices
      const bool over = SkRect::Intersects(d, n), near = !over && SkRect::Intersects(d, n.makeOutset(2, 2)) && area(j) <= 1.3f * (area(n) + area(d));
      if (over || near || (sameRow && area(j) <= 1.8f * (area(n) + area(d)))) {
        n = j;
        fDirty.erase(fDirty.begin() + i);
        i = 0;
      } else {
        ++i;
      }
    }
    glass(n);
    fDirty.push_back(n);
  };
  add(u);
  // Past kMaxDirty rectangles the two whose box adds the least area become one, until the list fits. (Until 24 Dec 2026
  // all of them became one bounding box: a top bar number, a track's level and the bottom strip in one frame then redrew
  // the whole window. Benchmark B1 on the Mac mini, Heavy: the eight long frames while playing were all such frames.)
  while (fDirty.size() > kMaxDirty) {
    size_t bi = 0, bj = 1;
    float best = std::numeric_limits<float>::max();
    for (size_t i = 0; i < fDirty.size(); ++i)
      for (size_t j = i + 1; j < fDirty.size(); ++j) {
        SkRect q = fDirty[i];
        q.join(fDirty[j]);
        const float more = area(q) - area(fDirty[i]) - area(fDirty[j]);
        if (more < best) { best = more; bi = i; bj = j; }
      }
    SkRect q = fDirty[bi];
    q.join(fDirty[bj]);
    fDirty.erase(fDirty.begin() + bj);
    fDirty.erase(fDirty.begin() + bi);
    add(q);  // takes in what the box now touches; the glass rule holds for it too
  }
  fHost.requestFrame();
}

bool Window::beat(double t) {
  if (t == fBeatSeen) return fBeat;
  fBeatSeen = t;
  fBeat = t < fBeatAt || t - fBeatAt >= kBeatGap;
  if (fBeat) fBeatAt = t;
  return fBeat;
}

void Window::invalidateAll() {
  fAllDirty = true;
  fKept.all = true;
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
  if (fHoldOn == v) fHoldOn = nullptr;
  fWithin.erase(std::remove(fWithin.begin(), fWithin.end(), v), fWithin.end());  // a new view may get the same address: it has to hear hoverWithin()
  if (fCapture == v) fCapture = nullptr;
  if (fScrollTo == v) fScrollTo = nullptr;
  if (fFocus == v) fFocus = nullptr;
  if (fTipFor == v) { fTipFor = nullptr; fTipDue = -1; }
  if (fTip == v) fTip = nullptr;
  if (fArea == v) fArea = nullptr;
  fWatch.erase(std::remove(fWatch.begin(), fWatch.end(), v), fWatch.end());
  fAnim.erase(std::remove(fAnim.begin(), fAnim.end(), v), fAnim.end());
  fWakes.erase(std::remove_if(fWakes.begin(), fWakes.end(), [v](const Wake& w) { return w.v == v; }), fWakes.end());
  fToasts.erase(std::remove(fToasts.begin(), fToasts.end(), v), fToasts.end());
  fNotes.erase(std::remove_if(fNotes.begin(), fNotes.end(), [v](auto& n) { return n.second == v; }), fNotes.end());
  if (fMat) fMat->forget(v);
  if (sheet.v == v) sheet = {};
  if (fKept.v == v) fKept = {};
  std::erase_if(fKeptParts, [v](const Kept& q) { return q.v == v; });
}

bool Window::needsFrame(double now) const {
  // pending wakes keep the clock running until they come due (the platform has no timers to give us; the cost is a
  // cheap frame that only copies the backing surface, see DrawStats::framesBlitOnly)
  return fPresent || fAllDirty || fGlassDue || fSheetDue || !fDirty.empty() || fLayoutDirty || !fAnim.empty() || !fWakes.empty() || fTipDue >= 0;
}

// ---- layout

// Frames lie on whole device pixels. The rounding is done here, from Yoga's exact numbers, and not by Yoga: Yoga rounds its
// kept results again at every layout, so a text box that was not measured again could grow by a pixel each time, and its
// centred text walked out of its button (the note editor's bars while zooming, at an interface size other than 100 %).
static double onPixel(double v, double k, bool up = false, bool down = false) {
  const double s = v * k, f = s - std::floor(s);
  if (f < 1e-3 || f > 1 - 1e-3) return std::round(s) / k;  // on a pixel already
  return (up ? std::ceil(s) : down ? std::floor(s) : std::floor(s + 0.5)) / k;
}

SkRect Window::pixelFrame(const View* v, double ax, double ay) const {
  const double k = fScale * fTheme.zoom, l = YGNodeLayoutGetLeft(v->fNode), t = YGNodeLayoutGetTop(v->fNode), w = YGNodeLayoutGetWidth(v->fNode),
               h = YGNodeLayoutGetHeight(v->fNode);
  const bool text = YGNodeGetNodeType(v->fNode) == YGNodeTypeText;  // a text box never gets narrower than its text
  auto whole = [k](double d) { const double f = d * k - std::floor(d * k); return f < 1e-3 || f > 1 - 1e-3; };
  auto size = [&](double at, double d) { return float(onPixel(at + d, k, text && !whole(d), text && whole(d)) - onPixel(at, k, false, text)); };
  return SkRect::MakeXYWH((float)onPixel(l, k, false, text), (float)onPixel(t, k, false, text), size(ax + l, w), size(ay + t, h));
}

void Window::collectMoved(View* v, float ox, float oy, float scale, double ax, double ay) {
  SkRect f = pixelFrame(v, ax, ay);
  ax += YGNodeLayoutGetLeft(v->fNode);  // exact, from the top of this layout
  ay += YGNodeLayoutGetTop(v->fNode);
  if (v->fScale != 1) f = SkRect::MakeXYWH(f.x(), f.y(), f.width() * v->fScale, f.height() * v->fScale);
  v->fFrame = f;
  const SkPoint at{ox + f.x() * scale, oy + f.y() * scale};
  const SkRect w = v->widened(SkRect::MakeXYWH(at.x(), at.y(), f.width() * scale, f.height() * scale), v->fScale * scale);
  scale *= v->fScale;
  if (w != v->fLastWin && !v->fHidden) {
    invalidateFrom(v, v->fLastWin.makeOutset(v->outset, v->outset));
    invalidateFrom(v, w.makeOutset(v->outset, v->outset));
    v->fLastWin = w;
  }
  v->laidOut();
  for (auto& k : v->fKids)
    if (!k->fHidden) collectMoved(k.get(), at.x() + v->scrollOff.x() * scale, at.y() + v->scrollOff.y() * scale, scale, ax, ay);
}

// ---- task CTX: parts that do not fit are drawn smaller (View::fit)

static constexpr float kMainRoom = 130;  // height the main view keeps above the dock and the bottom bars

void Window::setFitScale(View* v, float s, float room) {
  v->fScale = s;
  YGNodeStyleSetWidth(v->fNode, room / s);  // laid out in the bigger room it needs, drawn at s
  YGNodeStyleSetMargin(v->fNode, YGEdgeBottom, -YGNodeLayoutGetHeight(v->fNode) * (1 - s));
}

void Window::fitTree(View* v, bool reset, bool& again) {
  if (v->fHidden) return;
  if (v->fFit && reset && v->fScale != 1) {
    v->fScale = 1;
    YGNodeStyleSetWidthAuto(v->fNode);
    YGNodeStyleSetMargin(v->fNode, YGEdgeBottom, 0);
  }
  if (!reset && (v->fFit & 1)) {
    const float w = YGNodeLayoutGetWidth(v->fNode);
    float need = 0;
    for (auto& k : v->fKids)
      if (!k->fHidden) need = std::max(need, YGNodeLayoutGetLeft(k->fNode) + YGNodeLayoutGetWidth(k->fNode) + YGNodeLayoutGetMargin(k->fNode, YGEdgeRight));
    need += YGNodeLayoutGetPadding(v->fNode, YGEdgeRight);
    if (need > w + 0.5f && w > 0) { setFitScale(v, w / need, w); again = true; }
  }
  for (auto& k : v->fKids) fitTree(k.get(), reset, again);
}

void Window::layoutLayer(Layer& l) {
  View* v = l.v.get();
  if (l.modal || v->floats || v->ownSize) v->fitTo(fSize);
  YGNodeCalculateLayout(v->fNode, YGUndefined, YGUndefined, YGDirectionLTR);
  const SkRect px = pixelFrame(v, 0, 0);
  float w = px.width(), h = px.height();
  // task CTX: a window bigger than the screen it is on is drawn smaller as a whole: no text or button falls off the edge,
  // nor do the name, gear and X that stand above it (headRoom)
  v->fScale = v->ownSize || v->wholeWindow ? 1.f : std::min({1.f, std::max(50.f, fSize.width() - 8) / std::max(1.f, w), std::max(50.f, fSize.height() - 8) / std::max(1.f, h + v->headRoom)});
  w *= v->fScale;
  h *= v->fScale;
  float x = std::clamp(l.at.x(), 4.f, std::max(4.f, fSize.width() - w - 4));
  const float top = 4 + v->headRoom * v->fScale;  // its pill stays on the screen
  float y = std::clamp(l.at.y(), top, std::max(top, fSize.height() - h - 4));
  if (v->wholeWindow) {
    x = y = 0;
  } else if (l.moved && l.modal) {  // a question that was moved: all of it stays on the screen, its buttons too (Ilja, 13 Dec)
  } else if (l.moved) {  // where the user left it; it may hang over an edge as long as a piece stays to grab
    x = std::clamp(l.at.x(), std::min(4.f, 90 - w), std::max(4.f, fSize.width() - 90));
    y = std::clamp(l.at.y(), top, std::max(top, fSize.height() - 40));
  } else if (l.modal && !v->nearTo.isEmpty()) {  // beside what it is about: right of it, under its row; else above, else left
    const SkRect& n = v->nearTo;
    const float W = fSize.width(), H = fSize.height(), gap = 8;
    x = n.right() + gap;
    y = n.bottom() + gap;
    if (y + h > H - 4) y = n.top() - gap - h;
    if (y < 4) y = std::clamp(n.centerY() - h / 2, 4.f, std::max(4.f, H - h - 4));
    if (x + w > W - 4) x = n.left() - gap - w;
    if (x < 4) x = std::clamp(n.centerX() - w / 2, 4.f, std::max(4.f, W - w - 4));
    x = std::round(x);
    y = std::round(y);
  } else if (l.modal || l.centred) {  // dialogs centre
    x = std::round((fSize.width() - w) / 2);
    y = std::max(std::min(top, std::max(4.f, fSize.height() - h - 4)), std::round((fSize.height() - h) / 2.5f));
  }
  YGNodeStyleSetPosition(v->fNode, YGEdgeLeft, x);
  YGNodeStyleSetPosition(v->fNode, YGEdgeTop, y);
  YGNodeStyleSetPositionType(v->fNode, YGPositionTypeAbsolute);
  YGNodeCalculateLayout(v->fNode, YGUndefined, YGUndefined, YGDirectionLTR);
  v->fFrame = SkRect::MakeXYWH(x, y, w, h);
  SkRect old = v->fLastWin;
  for (auto& k : v->fKids) collectMoved(k.get(), x + v->scrollOff.x() * v->fScale, y + v->scrollOff.y() * v->fScale, v->fScale, 0, 0);
  if (old != v->fFrame) {
    const float out = std::max(12.f, v->outset);
    invalidateWin(old.makeOutset(out, out));
    invalidateWin(v->fFrame.makeOutset(out, out));
    v->fLastWin = v->fFrame;
  }
}

void Window::layoutAll() {
  noteOver();
  fLayoutDirty = false;
  ++fStats.layouts;
  if (fRoot) {
    auto calc = [&] { YGNodeCalculateLayout(fRoot->fNode, fSize.width(), fSize.height(), YGDirectionLTR); };
    bool again = false;
    fitTree(fRoot.get(), true, again);
    calc();
    float fixed = 0;
    for (auto& k : fRoot->fKids) if (!k->fHidden && (k->fFit & 2)) fixed += YGNodeLayoutGetHeight(k->fNode);
    if (fixed > 0 && fixed + kMainRoom > fSize.height()) {
      const float s = std::max(0.3f, (fSize.height() - kMainRoom) / fixed);
      if (s < 1) {
        for (auto& k : fRoot->fKids) if (!k->fHidden && (k->fFit & 2)) setFitScale(k.get(), s, fSize.width());
        calc();
      }
    }
    fitTree(fRoot.get(), false, again);
    if (again) {
      calc();
      // a bar inside got lower: the bars drawn smaller as a whole take their new height
      bool outer = false;
      for (auto& k : fRoot->fKids)
        if (!k->fHidden && (k->fFit & 2) && k->fScale < 1) { setFitScale(k.get(), k->fScale, fSize.width()); outer = true; }
      if (outer) calc();
    }
    collectMoved(fRoot.get(), 0, 0, 1, 0, 0);
    if (onLaidOut) onLaidOut();
  }
  // toasts stack up from the bottom right
  float y = fSize.height() - 12;
  for (auto it = fToasts.rbegin(); it != fToasts.rend(); ++it)
    for (auto& l : fLayers)
      if (l.v.get() == *it) {
        YGNodeCalculateLayout(l.v->fNode, YGUndefined, YGUndefined, YGDirectionLTR);
        const float h = YGNodeLayoutGetHeight(l.v->fNode);
        y -= h;
        if (noteAvoidBottom > noteAvoidTop && y < noteAvoidBottom + 4 && y + h > noteAvoidTop - 4) y = noteAvoidTop - 8 - h;  // over the band
        for (auto& o : fLayers) {  // over a window that asks for it (its place as last laid out)
          const SkRect f = o.v->fFrame;
          if (o.v->noNotes && !f.isEmpty() && y < f.bottom() + 4 && y + h > f.top() - 4 && f.right() > fSize.width() - YGNodeLayoutGetWidth(l.v->fNode) - 16 && f.top() - 8 - h > 4) y = f.top() - 8 - h;
        }
        l.at = {fSize.width() - YGNodeLayoutGetWidth(l.v->fNode) - 12, y};
        y -= 8;
      }
  for (auto& l : fLayers) layoutLayer(l);
}

// ---- drawing

void View::drawMark(SkCanvas* c, const SkRect& b, uint8_t mark) {
  // over the neighbour's edge the lines run on (2 points: half the gap between Mixer strips), its own end lies there
  const SkRect clip = SkRect::MakeLTRB(b.left() - (mark & MarkLeft ? 2 : 0), b.top(), b.right() + (mark & MarkRight ? 2 : 0), b.bottom());
  SkRect r = SkRect::MakeLTRB(b.left() - (mark & MarkLeft ? 20 : 0), b.top(), b.right() + (mark & MarkRight ? 20 : 0), b.bottom());
  c->save();
  c->clipRect(clip);
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  if (!flatLook()) {
    p.setColor(SkColorSetARGB(60, 0x3d, 0x8b, 0xff));  // the faint glow, one wider line instead of a blur
    p.setStrokeWidth(4);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(2, 2), 6, 6), p);
  }
  p.setColor(accentInk(SkColorSetRGB(0x3d, 0x8b, 0xff)));
  p.setStrokeWidth(1.5f);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(.75f, .75f), ctlCorner(7), ctlCorner(7)), p);
  c->restore();
}

void Window::paintTree(View* v, SkCanvas* c, const Ctx& x, const SkRect& clip) {
  if (v->fHidden || v == fSkip) return;
  const bool onGlass = (fWinGlass || fPartGlass) && isGlass(v);
  if (onGlass && fAside && fPart != Part::Before && (fAsidePart ? !v->fGlassPart || v == fNoGlass : !v->fGlassPart)) return;  // the picture the glass shows has none of these windows
  if (fAsidePart && (v->overGlass || v == over || v == sheet.v)) return;
  struct Cards {  // all in a glass part leaves out the ground of its cards
    bool was = glassCard;
    ~Cards() { glassCard = was; }
  } cards;
  if (onGlass) glassCard = v->fGlassPart;
  if (v->screen && x.th.screen) {
    const ScreenColours dark;
    return paintTree(v, c, Ctx{*x.th.screen, x.text, x.now}, clip);
  }
  if (fSheetWay && v == sheet.v) {
    fSheetWay = false;
    if (fMat) fMat->meters.flush(c, fTheme);
    const float k = pixelScale();
    SkRect r = sheet.reads();
    SkSurface* s = c->getSurface();
    if (s && r.intersect(SkRect::MakeWH(fSize.width(), fSize.height()))) {
      const SkIRect px = SkRect::MakeLTRB(r.left() * k, r.top() * k, r.right() * k, r.bottom() * k).roundOut();
      if (sk_sp<SkImage> img = s->makeImageSnapshot(px))
        sheet.take(c, std::move(img), SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k), k);
      fSheetTaken = fNow;
      fSheetDue = fSheetStale = false;
    }
  }
  if (fPart != Part::All && v == fPartAt) {
    if (fPart == Part::Before) {
      if (fMat && v->coversMeters) fMat->meters.flush(c, fTheme);
      fPastGlass = true;
      return;
    }
    fPart = Part::All;
  }
  if (fPastGlass) return;
  if (fPart == Part::From) {  // only what holds the glass leads to it
    const View* p = fPartAt;
    while (p && p != v) p = p->fParent;
    if (!p) return;
  }
  const SkRect r = v->fFrame;
  if (fKept.use && v == fKept.v) {  // its finished picture, pixel on pixel
    c->save();
    c->resetMatrix();
    c->drawImage(fKept.pic, (float)fKept.at.left(), (float)fKept.at.top());
    c->restore();
    return;
  }
  if (onGlass && v->fGlassPart && !fAside && v != fNoGlass)
    for (const Kept& q : fKeptParts) {
      if (!q.use || q.v != v) continue;
      if (!SkRect::Intersects(v->widened(r, v->fScale).makeOutset(v->outset, v->outset), clip)) return;
      if (fMat && fMat->meters.pending()) fMat->meters.flush(c, fTheme);
      c->save();
      c->translate(r.x(), r.y());
      if (v->fScale != 1) c->scale(v->fScale, v->fScale);
      drawGlass(v, c, x);
      c->resetMatrix();
      c->drawImage(q.pic, (float)q.at.left(), (float)q.at.top());
      c->restore();
      return;
    }
  if (!SkRect::Intersects(v->widened(r, v->fScale).makeOutset(v->outset, v->outset), clip)) return;
  // task NPF: meters under an opaque view are drawn now, so the view covers them instead of the pass drawing them on top
  if (fMat && v->coversMeters && fMat->meters.pending()) fMat->meters.flush(c, fTheme);
  c->save();
  c->translate(r.x(), r.y());
  if (v->fScale != 1) c->scale(v->fScale, v->fScale);
  if (v->alpha < 1) {
    if (v->alpha <= 0.004f) { c->restore(); return; }
    SkRect lb = v->area().makeOutset(v->outset, v->outset);
    c->saveLayerAlphaf(&lb, v->alpha);
  }
  const size_t metersBefore = fMat ? fMat->meters.pending() : 0;
  if (onPaint) onPaint(v);
  if (fPart != Part::From) {
    if (onGlass && v != fNoGlass && !fAsidePart) drawGlass(v, c, x);  // (another part behind this one, the tracks behind the devices: only what stands on its glass)
    glassBody = onGlass;
    v->paint(c, x);
    glassBody = false;
    ++fStats.viewsPainted;
  }
  if (!v->fKids.empty()) {
    c->save();
    SkRect cl = clip.makeOffset(-r.x(), -r.y());
    if (v->fScale != 1) cl = SkRect::MakeLTRB(cl.left() / v->fScale, cl.top() / v->fScale, cl.right() / v->fScale, cl.bottom() / v->fScale);
    View* ear = v->clips && v->ear && View::alive(v->ear) ? v->ear : nullptr;  // its pill stands outside what it clips
    SkRect all = cl;
    all.offset(-v->scrollOff.x(), -v->scrollOff.y());
    if (v->clips) {
      c->clipRect(v->area());
      if (!cl.intersect(v->area())) cl.setEmpty();
    }
    c->translate(v->scrollOff.x(), v->scrollOff.y());
    cl.offset(-v->scrollOff.x(), -v->scrollOff.y());
    if (!cl.isEmpty())
      for (auto& k : v->fKids) if (k.get() != ear) paintTree(k.get(), c, x, cl);
    c->restore();
    if (ear) {
      c->save();
      c->translate(v->scrollOff.x(), v->scrollOff.y());
      paintTree(ear, c, x, all);
      c->restore();
    }
  }
  // a fader cap or pan line over its own meters: draw those meters first (one small draw for this view)
  if (fMat && v->paintsOverMeters && fMat->meters.pending() > metersBefore) fMat->meters.flush(c, fTheme);
  if (fPastGlass || fPart == Part::From) { if (v->alpha < 1) c->restore(); c->restore(); return; }  // its look comes after the glass, or was before it
  if (onPaint) onPaint(v);
  v->paintOver(c, x);
  if (v->fMark) View::drawMark(c, v->bounds(), v->fMark);
  if (v->alpha < 1) c->restore();
  c->restore();
}

sk_sp<SkPicture> Window::picture(View* v) {
  if (v->fHidden) return nullptr;
  layoutNow();
  const float k = pixelScale() * v->winScale() / v->fScale;
  const SkRect r = v->fFrame.makeOutset(v->outset, v->outset);
  SkPictureRecorder rec;
  SkCanvas* c = rec.beginRecording(r.width() * k, r.height() * k);
  c->scale(k, k);
  c->translate(-r.left(), -r.top());
  const float a = v->alpha;
  v->alpha = 1;
  if (fMat) fMat->meters.beginRect();
  paintTree(v, c, Ctx{fTheme, fText, fNow}, r);
  if (fMat) fMat->meters.flush(c, fTheme);
  v->alpha = a;
  return rec.finishRecordingAsPicture();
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

// ---- moving lines (task SPB)

void Window::useOverlay(View* v) {
  if (std::find(fOverlays.begin(), fOverlays.end(), v) == fOverlays.end()) fOverlays.push_back(v);
}

void Window::dropOverlay(View* v) { fOverlays.erase(std::remove(fOverlays.begin(), fOverlays.end(), v), fOverlays.end()); }

bool Window::shown(const View* v) const {
  for (; v; v = v->fParent) if (v->fHidden || v->alpha <= 0.004f) return false;
  return true;
}

void Window::overlayMoved(View* v) {
  if (!shown(v)) return;
  useOverlay(v);
  fPresent = true;
  fHost.requestFrame();
}

bool Window::drawUnder(SkCanvas* c, const SkRect& r, float dy, const SkPaint& p) {
  if (!fInOverlays || !fBacking || r.isEmpty()) return false;
  c->save();
  c->clipRect(r);
  c->setMatrix(fOverlayBase);
  const int up = (int)std::lround(dy * pixelScale());
  SkPixmap all, part;
  if (!fBacking->peekPixels(&all)) fBacking->draw(c, 0, (SkScalar)up, SkSamplingOptions(), &p);
  else {  // without a graphics card a draw of the whole picture copies all of it first: hand over only the piece under r
    SkIRect at = c->getDeviceClipBounds();
    at.offset(0, -up);
    if (at.intersect(all.bounds()) && all.extractSubset(&part, at))
      if (sk_sp<SkImage> img = SkImages::RasterFromPixmap(part, nullptr, nullptr)) c->drawImage(img, (SkScalar)at.left(), (SkScalar)(at.top() + up), SkSamplingOptions(), &p);
  }
  c->restore();
  return true;
}

void Window::paintOverlays(SkCanvas* c, const Ctx& x) {
  const float k = pixelScale();
  fInOverlays = true;
  fOverlayBase = c->getTotalMatrix();
  for (View* v : fOverlays) {
    if (!shown(v)) continue;
    SkRect vis = v->winArea();
    {
      const SkRect w = v->winRect(), o = v->overlayArea();
      const float s = v->winScale();
      if (!vis.intersect(SkRect::MakeXYWH(w.left() + o.left() * s, w.top() + o.top() * s, o.width() * s, o.height() * s))) continue;
    }
    float alpha = v->alpha;
    std::vector<SkRRect> hides;  // what was painted after this view
    const bool isOver = inOver(v);
    const View* top = v;
    for (const View* p = v->fParent; p; top = p, p = p->fParent) {
      alpha *= p->alpha;
      if (p->clips && !vis.intersect(p->winArea())) { vis.setEmpty(); break; }
      bool after = false;
      for (auto& s : p->fKids) {
        if (s.get() == top) { after = true; continue; }
        if (after && !s->fHidden && s->alpha > 0.004f) s->covers(hides);
      }
    }
    if (vis.isEmpty()) continue;
    int dims = 0;
    bool above = top == fRoot.get();
    for (auto& l : fLayers) {
      if (l.v.get() == top) { above = true; continue; }
      if (!above || (isOver && behindOver(l.v.get()))) continue;
      if (l.modal && !l.v->dimsUnder) continue;  // see-through: what is under it stays visible
      if (!l.modal && l.v->fFrame.width() >= fSize.width() * 0.95f && !l.v->hitSelf({1, 1})) {  // marks over the whole window (MIDI learn, macro mapping): only the boxes in it
        for (auto& k : l.v->fKids) if (!k->fHidden && k->alpha > 0.004f && k->fFrame.width() < fSize.width() * 0.95f) k->covers(hides);
        continue;
      }
      if (l.modal) ++dims;
      if (!l.v->fHidden) hides.push_back(SkRRect::MakeRect(l.v->fFrame));
    }
    if (!above) continue;  // not in this window's tree
    if (behindOver(top)) over->covers(hides);
    c->save();
    c->scale(k, k);
    c->clipRect(vis);
    for (const SkRRect& o : hides)
      if (SkRect::Intersects(o.rect(), vis)) c->clipRRect(o, SkClipOp::kDifference, !o.isRect());
    const bool layer = alpha < 1 || dims || fVeil;
    if (layer) {  // as dimmed as the picture under it
      SkPaint lp;
      lp.setAlphaf(alpha);
      const float keep = std::pow(1 - 110 / 255.f, (float)dims);
      sk_sp<SkColorFilter> f = dims ? SkColorFilters::Blend(SkColor4f{0, 0, 0, 1 - keep}, nullptr, SkBlendMode::kSrcATop) : nullptr;
      if (fVeil) f = f ? fVeil->makeComposed(f) : fVeil;
      if (f) lp.setColorFilter(f);
      c->saveLayer(&vis, &lp);
    }
    const SkRect r = v->winRect();
    c->translate(r.x(), r.y());
    if (const float ws = v->winScale(); ws != 1) c->scale(ws, ws);
    bool screen = false;
    for (const View* k = v; k && x.th.screen && !screen; k = k->fParent) screen = k->screen;
    if (screen) {
      const ScreenColours dark;
      v->paintOverlay(c, Ctx{*x.th.screen, x.text, x.now});
    } else v->paintOverlay(c, x);
    if (layer) c->restore();
    c->restore();
  }
  fInOverlays = false;
}

// ---- the glass renewed by itself (Floating::glass)

bool Window::glassApart = true;

void Window::renewGlass() {
  if (fAllDirty) return;
  fGlassDue = true;
  fHost.requestFrame();
}

SkMatrix Window::matrixOf(const View* v) const {
  const float k = pixelScale();
  const SkRect at = v->winRect();
  SkMatrix m = SkMatrix::Scale(k, k);
  m.preTranslate(at.left(), at.top());
  m.preScale(v->winScale(), v->winScale());
  return m;
}

bool Window::glassAlone() const {
  const View* g = floating.glass;
  if (!glassApart || !floating.main || !g || !shown(g) || !floating.reads || !floating.take || !floating.panes) return false;
  for (const View* p = g; p; p = p->fParent) if (p->alpha < 1) return false;
  if (fMat && !fMat->backdrops.empty()) {  // a window that blurs what is under it needs all of that painted
    const float k = pixelScale();
    const SkRect in = SkRect::Make(floating.reads(matrixOf(g)));
    for (auto& b : fMat->backdrops)
      if (!b.v->hidden() && SkRect::Intersects(b.v->winRect().makeOutset(b.reach, b.reach), SkRect::MakeLTRB(in.left() / k, in.top() / k, in.right() / k, in.bottom() / k))) return false;
  }
  return true;
}

// what `v` changes in the finished picture of floating.kept: nothing if it is of the arrangement behind it
void Window::keptStale(const View* v, const SkRect& r) {
  keptStale(fKept, v, r);
  for (Kept& q : fKeptParts) keptStale(q, v, r);
}

void Window::keptStale(Kept& kept, const View* v, const SkRect& r) {
  if (kept.all || !kept.v) return;
  for (const View* p = v; p; p = p->fParent) {
    if (p == floating.main) return;
    if (p == kept.v || !p->fParent) break;
  }
  const float k = pixelScale();
  if (!SkRect::Intersects(SkRect::MakeXYWH(kept.at.left() / k, kept.at.top() / k, kept.at.width() / k, kept.at.height() / k), r)) return;
  for (SkRect& s : kept.stale) if (SkRect::Intersects(s, r)) { s.join(r); return; }
  kept.stale.push_back(r);
  if (kept.stale.size() > 12) {
    SkRect b = r;
    for (const SkRect& s : kept.stale) b.join(s);
    kept.stale = {b};
  }
}

bool Window::keepUp(SkCanvas* c, const Ctx& x) { return keepUp(fKept, floating.kept, c, x); }

bool Window::keepUp(Kept& kept, const View* v, SkCanvas* c, const Ctx& x) {
  if (!v || !View::alive(v) || !shown(v) || v->winRect().isEmpty()) { kept = {}; return false; }
  for (const View* p = v; p; p = p->fParent) if (p->alpha < 1) return false;
  const float k = pixelScale();
  const SkRect w = v->winRect().makeOutset(v->outset, v->outset);
  const SkIRect at = SkRect::MakeLTRB(w.left() * k, w.top() * k, w.right() * k, w.bottom() * k).roundOut();
  if (kept.v != v || kept.at != at || !kept.s) {
    if (!kept.s || kept.at.size() != at.size()) kept.s = c->makeSurface(SkImageInfo::MakeN32Premul(at.size(), c->imageInfo().refColorSpace()));
    if (!kept.s) { kept = {}; return false; }
    kept.v = v;
    kept.at = at;
    kept.all = true;
  }
  if (kept.all) kept.stale = {w};
  if (!kept.stale.empty()) {
    kept.pic.reset();  // or the surface keeps the old picture and copies itself
    const View* up = v->fParent;
    const SkMatrix m = up ? matrixOf(up) : SkMatrix::Scale(k, k);
    const SkPoint off = up ? up->scrollOff : SkPoint{0, 0};
    SkMatrix back;
    if (!m.invert(&back)) return false;
    SkCanvas* q = kept.s->getCanvas();
    for (const SkRect& s : kept.stale) {
      SkIRect px = SkRect::MakeLTRB(s.left() * k, s.top() * k, s.right() * k, s.bottom() * k).roundOut();
      if (!px.intersect(at)) continue;
      q->save();
      q->clipIRect(px.makeOffset(-at.left(), -at.top()));
      q->clear(SK_ColorTRANSPARENT);
      q->translate(-(float)at.left(), -(float)at.top());
      q->concat(m);
      q->translate(off.x(), off.y());
      if (fMat) fMat->meters.beginRect();
      paintTree(const_cast<View*>(v), q, x, back.mapRect(SkRect::Make(px)).makeOffset(-off.x(), -off.y()));
      if (fMat) fMat->meters.flush(q, fTheme);
      q->restore();
    }
    kept.stale.clear();
    kept.all = false;
  }
  if (!kept.pic) kept.pic = kept.s->makeImageSnapshot();
  return kept.pic != nullptr;
}

// what the glass reads, as it is before the glass is painted, beside the screen: the devices over it stay as they are
void Window::paintBehind(SkCanvas* c, const Ctx& x) {
  const float k = pixelScale();
  const SkMatrix m = matrixOf(floating.glass);
  SkIRect px = floating.reads(m);
  if (!px.intersect(SkIRect::MakeWH(fBacking->width(), fBacking->height()))) return;
  fBehindPic.reset();
  if (!fBehind || fBehindAt.size() != px.size()) fBehind = c->makeSurface(SkImageInfo::MakeN32Premul(px.size(), c->imageInfo().refColorSpace()));
  if (!fBehind) return;
  fBehindAt = px;
  SkCanvas* q = fBehind->getCanvas();
  q->save();
  q->translate(-(float)px.left(), -(float)px.top());
  q->scale(k, k);
  const SkRect r = SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k);
  q->drawColor(fTheme.bg, SkBlendMode::kSrc);
  if (fMat) fMat->meters.beginRect();
  fPart = Part::Before;
  fPartAt = floating.glass;
  fPastGlass = false;
  if (fRoot) paintTree(fRoot.get(), q, x, r);
  fPart = Part::All;
  fPastGlass = false;
  if (fMat) fMat->meters.flush(q, fTheme);
  q->restore();
  fBehindPic = fBehind->makeImageSnapshot();
  floating.take(c, fBehindPic, px, m);
}

void Window::layBehind(SkCanvas* c) {
  SkPaint copy;
  copy.setBlendMode(SkBlendMode::kSrc);
  c->save();
  c->resetMatrix();
  c->drawImage(fBehindPic, (float)fBehindAt.left(), (float)fBehindAt.top(), SkSamplingOptions(), &copy);
  c->restore();
}

void Window::paintPanes(SkCanvas* c, const Ctx& x) {
  if (!fBehindPic) return;
  const float k = pixelScale();
  for (const SkRect& p : floating.panes()) {
    SkIRect px = SkRect::MakeLTRB(p.left() * k, p.top() * k, p.right() * k, p.bottom() * k).roundOut();
    if (!px.intersect(fBehindAt)) continue;
    c->save();
    c->clipIRect(px);
    layBehind(c);
    c->scale(k, k);
    fPart = Part::From;
    fPartAt = floating.glass;
    paintArea(c, x, SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k));
    c->restore();
  }
  fBehindPic.reset();
}

// the tree and the layers over it, in an area that is set as the clip
void Window::paintArea(SkCanvas* c, const Ctx& x, const SkRect& r) {
  if (fMat) fMat->meters.beginRect();
  paintAll(c, x, r);
}

void Window::paintAll(SkCanvas* c, const Ctx& x, const SkRect& r) {
  const bool test = probe != nullptr;  // the layout check sees every text, and hears where a layer begins
  auto flush = [&] { if (fMat && !test) fMat->meters.flush(c, fTheme); };
  auto layer = [&](Layer& l) {
    if (test) {
      if (onPaint) onPaint(nullptr);
    } else if (l.modal && l.v->dimsUnder) {  // dim what is under a dialog
      c->save();
      c->drawColor(SkColorSetARGB(110, 0, 0, 0));
      c->restore();
    }
    paintTree(l.v.get(), c, x, r);
    flush();  // meters of a floating window or dialog: inside it, under the next layer
  };
  const bool apart = split();
  fSkip = apart ? over : nullptr;
  if (fRoot) paintTree(fRoot.get(), c, x, r);
  fSkip = nullptr;
  fPart = Part::All;
  flush();  // every meter of this area in one draw, over the tree, under the layers
  if (apart) {
    for (auto& l : fLayers) if (l.behind) layer(l);
    if (test && onPaint) onPaint(nullptr);
    const View* v = fRoot.get();  // `over` is its child: painted where it stands in it
    c->save();
    c->translate(v->fFrame.x(), v->fFrame.y());
    c->scale(v->fScale, v->fScale);
    c->translate(v->scrollOff.x(), v->scrollOff.y());
    const float k = 1 / v->fScale;
    paintTree(over, c, x, SkRect::MakeXYWH((r.x() - v->fFrame.x()) * k - v->scrollOff.x(), (r.y() - v->fFrame.y()) * k - v->scrollOff.y(), r.width() * k, r.height() * k));
    c->restore();
    flush();
  }
  for (auto& l : fLayers) if (!apart || !l.behind) layer(l);
}

bool Window::prepare(int widthPx, int heightPx, float scale, double now) {
  fPrepared = step(widthPx, heightPx, scale, now);
  if (!fPrepared) ++fStats.framesSkipped;
  return fPrepared;
}

// due wakes, animation ticks and layout; true = something on the screen has to change
bool Window::step(int widthPx, int heightPx, float scale, double now) {
  fNow = now;
  fGrave.clear();
  if (widthPx / scale != fPtsW || heightPx / scale != fPtsH) {
    fPtsW = widthPx / scale;
    fPtsH = heightPx / scale;
    fitZoom();
  }
  const float k = scale * fTheme.zoom;
  SkSize sz{widthPx / k, heightPx / k};
  if (sz != fSize || scale != fScale) {
    fSize = sz;
    fScale = scale;
    fLayoutDirty = true;
    fAllDirty = true;
  }
  const auto t0 = std::chrono::steady_clock::now();
  runWakes();
  if (fHoldOn && (!View::alive(fHoldOn) || fCapture != fHoldOn)) fHoldOn = nullptr;
  if (fHoldOn && fHoldAt < 0) {
    fHoldAt = now + kHold;
    if (fRoot) wakeAt(fRoot.get(), fHoldAt);
  } else if (fHoldOn && now >= fHoldAt - 1e-4) {
    View* v = fHoldOn;
    fHoldOn = fCapture = nullptr;
    v->pointer({PointerEvent::Up, -1e6f, fHoldPt.y(), 0, 0, fMods}, {-1e6f, v->toLocal(fHoldPt).y()});  // let go beside it: no click
    if (onHold) onHold(v, fHoldPt);
  }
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
  const auto t1 = std::chrono::steady_clock::now();
  if (fLayoutDirty) layoutAll();
  const auto t2 = std::chrono::steady_clock::now();
  fStats.tickMs = std::chrono::duration<double, std::milli>(t1 - t0).count();
  fStats.layoutMs = std::chrono::duration<double, std::milli>(t2 - t1).count();
  if (!fHint.empty() && (!fHover || !shown(fHover))) updateHint();  // what it spoke of went away without a move of the mouse
  if (!fBacking || fBacking->width() != widthPx || fBacking->height() != heightPx) fAllDirty = true;
  return fPresent || fAllDirty || fGlassDue || fSheetDue || glassDue() || !fDirty.empty();
}

void Window::draw(SkCanvas* target, int widthPx, int heightPx, float scale, double now, bool full) {
  if (!fPrepared || now != fNow) step(widthPx, heightPx, scale, now);
  fPrepared = fPresent = false;
  const float k = pixelScale();
  if (probe) {
    Ctx x{fTheme, fText, now};
    const SkRect all = SkRect::MakeWH(fSize.width(), fSize.height());
    probe->save();
    probe->scale(k, k);
    if (fMat) fMat->meters.beginRect();
    paintAll(probe, x, all);
    probe->restore();
    fDirty.clear();
    fAllDirty = true;  // the next real frame draws everything
    return;
  }
  if (!fBacking || fBacking->width() != widthPx || fBacking->height() != heightPx) {
    SkImageInfo ii = SkImageInfo::MakeN32Premul(widthPx, heightPx, target->imageInfo().refColorSpace());
    fBacking = target->makeSurface(ii);
    if (!fBacking) fBacking = SkSurfaces::Raster(ii);
    fAllDirty = true;
  }
  if (full) fAllDirty = true;

  if (fGlassDue && !fAllDirty && !glassAlone()) {  // everything around it is painted with it
    fGlassDue = false;
    if (floating.glass && floating.reads) {
      const SkRect in = SkRect::Make(floating.reads(matrixOf(floating.glass)));
      invalidateWin(SkRect::MakeLTRB(in.left() / k, in.top() / k, in.right() / k, in.bottom() / k));
    }
  }
  readyGlass(fBacking->getCanvas(), Ctx{fTheme, fText, now});
  fSheetWay = fAllDirty && sheet.glass && sheetOn();
  if (fSheetDue && !fAllDirty) {
    takeSheet(fBacking->getCanvas(), Ctx{fTheme, fText, now});
    if (sheetOn()) invalidateWin(sheet.v->winRect());
  }
  SkRect own = SkRect::MakeEmpty();  // what the sheet hides, whole device pixels
  if (sheetOn()) {
    const SkRect p = sheet.pane();
    const SkIRect px = SkRect::MakeLTRB(p.left() * k, p.top() * k, p.right() * k, p.bottom() * k).roundIn();
    own = SkRect::MakeLTRB(px.left() / k, px.top() / k, px.right() / k, px.bottom() / k);
  }
  if (fAllDirty) { fKept.all = true; for (Kept& q : fKeptParts) q.all = true; }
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
  const bool wasAll = fDrawAll = fAllDirty;
  fAllDirty = false;
  const bool glass = fGlassDue && !wasAll;
  fGlassDue = false;

  fStats.paintMs = 0;
  if (!rects.empty() || glass) {
    const auto p0 = std::chrono::steady_clock::now();
    SkCanvas* c = fBacking->getCanvas();
    Ctx x{fTheme, fText, now};
    double area = 0;
    fStats.dirtyBig = SkRect::MakeEmpty();
    // a frame that paints all of what the glass reads takes the picture on its way (FloatHolder::paint)
    bool alone = glass, whole = false;
    if (floating.glass && !wasAll) {
      const SkRect in = SkRect::Make(floating.reads(matrixOf(floating.glass)));
      for (const SkRect& r : rects) whole |= SkRect::MakeLTRB(r.left() * k, r.top() * k, r.right() * k, r.bottom() * k).makeOutset(0.5f, 0.5f).contains(in);
      alone &= !whole;
    }
    if (alone) paintBehind(c, x);
    if (!wasAll) keepParts(c, x);
    fKept.use = glassApart && !wasAll && (alone || whole) && keepUp(c, x);
    // an area that reaches over the sheet's edge goes in pieces: the one inside needs nothing of what is under the sheet
    if (!own.isEmpty() && !wasAll && !whole) {
      std::vector<SkRect> cut;
      for (const SkRect& r : rects) {
        SkRect in = own;
        if (!in.intersect(r) || in == r || in.width() * in.height() < 4000) { cut.push_back(r); continue; }
        for (const SkRect& q : {SkRect::MakeLTRB(r.left(), r.top(), r.right(), in.top()), SkRect::MakeLTRB(r.left(), in.bottom(), r.right(), r.bottom()),
                                SkRect::MakeLTRB(r.left(), in.top(), in.left(), in.bottom()), SkRect::MakeLTRB(in.right(), in.top(), r.right(), in.bottom()), in})
          if (!q.isEmpty()) cut.push_back(q);
      }
      rects = std::move(cut);
    }
    for (const SkRect& r : rects) {
      area += r.width() * r.height();
      if (r.width() * r.height() > fStats.dirtyBig.width() * fStats.dirtyBig.height()) fStats.dirtyBig = r;
      c->save();
      c->scale(k, k);
      c->clipRect(r);
      // beside a renewed glass what lies behind it is painted already: that picture, and the rest over it
      const SkIRect px = SkRect::MakeLTRB(r.left() * k, r.top() * k, r.right() * k, r.bottom() * k).round();
      if (alone && fBehindPic && fBehindAt.contains(px)) {
        layBehind(c);
        fPart = Part::From;
        fPartAt = floating.glass;
      } else if (!own.isEmpty() && !wasAll && own.contains(r)) {  // the sheet hides all there is under it
        fPart = Part::From;
        fPartAt = sheet.v;
      } else c->drawColor(fTheme.bg, SkBlendMode::kSrc);
      paintArea(c, x, r);
      c->restore();
    }
    fSheetWay = false;
    if (alone) {
      if (sheetOn()) for (const SkRect& p : floating.panes()) if (SkRect in = own; in.intersect(p)) { sheetChanged(in.width() * in.height()); break; }
      paintPanes(c, x);
      for (const SkRect& p : floating.panes()) area += p.width() * p.height();
    }
    fKept.use = false;
    for (Kept& q : fKeptParts) q.use = false;
    fStats.paintMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - p0).count();
    ++fStats.framesDrawn;
    if (wasAll) ++fStats.framesFull;
    fStats.dirtyRects = (int)rects.size();
    fStats.dirtyShare = std::min(1.0, area / std::max(1.0, (double)win.width() * win.height()));
  } else {
    ++fStats.framesBlitOnly;
    fStats.dirtyRects = 0;
    fStats.dirtyShare = 0;
  }
  SkPaint copy;
  copy.setBlendMode(SkBlendMode::kSrc);  // a plain copy, no blending
  if (fVeil) copy.setColorFilter(fVeil);
  fBacking->draw(target, 0, 0, SkSamplingOptions(), &copy);
  if (!fOverlays.empty()) paintOverlays(target, Ctx{fTheme, fText, now});
}

// ---- hit testing and input

View* Window::hitIn(View* v, SkPoint p) const {
  const SkRect f = v->widened(v->fFrame, v->fScale);
  if (v->fHidden || !f.contains(p.x(), p.y())) return nullptr;
  const SkPoint me{(p.x() - v->fFrame.x()) / v->fScale, (p.y() - v->fFrame.y()) / v->fScale};
  SkPoint q{me.x() - v->scrollOff.x(), me.y() - v->scrollOff.y()};
  for (auto it = v->fKids.rbegin(); it != v->fKids.rend(); ++it)
    if (View* h = hitIn(it->get(), q)) return h;
  for (auto& k : v->fKids)  // beside every control: a small one that reaches out this far
    if (k->hitPad > 0 && !k->fHidden && !k->fFrame.contains(q.x(), q.y()) && k->fFrame.makeOutset(k->hitPad, k->hitPad).contains(q.x(), q.y())) return k.get();
  return v->hitSelf(me) ? v : nullptr;
}

View* Window::hitLayer(View* v, SkPoint p) const {
  if (View* h = hitIn(v, p)) return h;
  View* e = v->ear;
  if (!e || !View::alive(e) || v->fHidden) return nullptr;
  return hitIn(e, {(p.x() - v->fFrame.x()) / v->fScale - v->scrollOff.x(), (p.y() - v->fFrame.y()) / v->fScale - v->scrollOff.y()});
}

// Task WCN: the few points around a window are a place to take it by (Ilja, 22 Dec 2026: "places around each window
// where you can still move it").
View* Window::ringLayer(SkPoint p) const {
  constexpr float kRing = 6;
  for (auto it = fLayers.rbegin(); it != fLayers.rend(); ++it) {
    View* v = it->v.get();
    if (v == fTip || v->fHidden) continue;
    if (behindOver(v) && hitOver(p)) return nullptr;  // the Mixer lies over that edge
    if (v->fFrame.contains(p.x(), p.y())) return nullptr;
    if (v->movable && v->fFrame.makeOutset(kRing, kRing).contains(p.x(), p.y())) return v;
    if (it->modal) return nullptr;
  }
  return nullptr;
}

void Window::watchPointer(View* v) { if (std::find(fWatch.begin(), fWatch.end(), v) == fWatch.end()) fWatch.push_back(v); }
bool Window::menuOpen(const View* over) const {
  while (over && over->fParent) over = over->fParent;
  bool above = over == fRoot.get();
  for (auto& l : fLayers) {
    if (l.v.get() == over) { above = true; continue; }
    if (above && l.closeOutside && !l.modal && l.v.get() != fTip) return true;
  }
  return false;
}

View* Window::hitTest(SkPoint p, View** layerOut, const View* skip) const {
  if (layerOut) *layerOut = nullptr;
  bool passed = !split();  // `over` is still to come: it stands before the windows behind it
  for (auto it = fLayers.rbegin(); it != fLayers.rend(); ++it) {
    if (!passed && it->behind) {
      passed = true;
      if (View* h = hitOver(p)) return h;
    }
    if (it->v.get() == fTip || it->v.get() == skip) continue;  // tooltips never take the pointer
    if (View* h = hitLayer(it->v.get(), p)) {
      if (layerOut) *layerOut = it->v.get();
      return h;
    }
    if (it->modal) return nullptr;  // a dialog blocks everything under it
  }
  return fRoot ? hitIn(fRoot.get(), p) : nullptr;
}

View* Window::viewUnder(SkPoint p, const View* skip) const { return hitTest(p, nullptr, skip); }

void Window::setHover(View* v) {
  if (v == fHover) return;
  View* old = View::alive(fHover) ? fHover : nullptr;
  fHover = v;
  if (old) { old->fHover = false; old->hoverChanged(); }
  if (v) { v->fHover = true; v->hoverChanged(); }
  std::vector<View*> was = std::move(fWithin);
  fWithin.clear();
  for (View* p = v; p; p = p->fParent) fWithin.push_back(p);
  const std::vector<View*> now = fWithin;
  for (View* p : was) if (View::alive(p) && std::find(now.begin(), now.end(), p) == now.end()) p->hoverWithin(false);
  for (View* p : now) if (View::alive(p) && std::find(was.begin(), was.end(), p) == was.end()) p->hoverWithin(true);
  // tooltip: the nearest view with a tip
  View* t = v;
  while (t && t->tip.empty()) t = t->fParent;
  tooltipTarget(t);
}

void Window::tooltipTarget(View* t) {
  if (t == fTipFor) return;
  fTipFor = t;
  if (fTip) { closeLayer(fTip); fTip = nullptr; }
  fTipDue = t ? fNow + 0.6 : -1;
  if (t && t->tipFirst) t->tipFirst();  // it may have to ask: the answer is there when the tooltip shows
  if (t) fHost.requestFrame();
}

void Window::showTip() {
  fTipDue = -1;
  if (!tipsOn || !fTipFor || fCapture) return;
  SkRect r = fTipFor->winRect();
  fTip = openLayer(makeTooltip(tipText(fTipFor)), {r.x(), r.bottom() + 6}, false, false);
}

void Window::updateCursor() {
  View* v = fCapture ? fCapture : fHover;
  if (v && !View::alive(v)) v = nullptr;
  Cursor c = Cursor::None;
  for (; v && c == Cursor::None; v = v->fParent) c = v->fEnabled ? v->cursorAt(v->toLocal(fPtr), fMods) : Cursor::Arrow;
  if (c == Cursor::None) c = Cursor::Arrow;
  if (!fCapture && ((fMove && fMoving) || (c == Cursor::Arrow && ringLayer(fPtr)))) c = Cursor::Move;  // a window taken by its edge
  if (c != fCursor) { fCursor = c; fHost.setCursor(c); }
}

void Window::modifiers(uint32_t mods) {
  if (mods == fMods) return;
  fMods = mods;
  if (View* v = fCapture ? fCapture : fHover; v && View::alive(v)) v->keysChanged(v->toLocal(fPtr), mods);
  updateCursor();
  updateHint();
}

std::string Window::tipText(const View* v) const {
  const std::string first = v->tipFirst && !v->tip.empty() ? v->tipFirst() : std::string();
  if (!first.empty()) return first + "\n" + v->tip;
  const std::string k = !v->cmd.empty() && !v->tip.empty() && keyOf ? keyOf(v->cmd) : std::string();
  if (k.empty()) return v->tip;
  // the key goes behind the name: "Play / stop (Space)", "Record (F9): onto the armed tracks", "Metronome (O). Right-click: …"
  const size_t at = std::min({v->tip.find(". "), v->tip.find(": "), v->tip.size()});
  return v->tip.substr(0, at) + " (" + k + ")" + v->tip.substr(at);
}

void Window::updateHint() {
  if (!onHint) return;
  if (!fCapture && !fMove) {  // while something is dragged its hint stays
    std::string hint;
    for (const View* v = View::alive(fHover) && shown(fHover) ? fHover : nullptr; v && hint.empty(); v = v->fParent) {
      const SkPoint q = v->toLocal(fPtr);
      hint = v->hintAt(q);
      if (!hint.empty()) break;
      SkRect a;
      hint = v->helpAt(q, &a);
      for (const char* cut : {"|", "\n", ". "})  // "Name|What it is. More." = "Name · What it is · More"
        for (size_t i = 0; (i = hint.find(cut, i)) != std::string::npos; i += 4) hint.replace(i, std::string(cut).size(), " · ");
      if (!hint.empty() && hint.back() == '.') hint.pop_back();
    }
    if (hint != fHint) { fHint = hint; fHintMods = fMods; onHint(fHint, fMods); return; }
  }
  if (fMods != fHintMods) { fHintMods = fMods; onHint(fHint, fMods); }
}

// ---- areas: the part of the window the keys work on (Ilja, 23 Dec 2026: nothing is drawn around it); F6 goes to the next one

static void collectFocusable(View* v, std::vector<View*>& out) {
  if (v->hidden() || !v->enabled()) return;
  if (v->canFocus()) out.push_back(v);
  for (auto& k : v->children()) collectFocusable(k.get(), out);
}

void Window::setArea(View* a) {
  fArea = a;
}

void Window::nextArea(bool back) {
  if (!areas) return;
  std::vector<View*> all;
  for (View* a : areas()) if (a && shown(a)) all.push_back(a);
  if (all.empty()) return;
  auto it = std::find(all.begin(), all.end(), fArea);
  int i = it == all.end() ? (back ? 0 : -1) : int(it - all.begin());
  i = (i + (back ? -1 : 1) + (int)all.size()) % (int)all.size();
  std::vector<View*> in;
  collectFocusable(all[i], in);
  keyFocus = true;
  focus(in.empty() ? nullptr : in[0]);
  setArea(all[i]);
  if (inOver(all[i])) raiseOver();
}

// ---- moving windows (task MWA): one mechanism for every layer, nothing per window

Window::Layer* Window::layerOf(const View* v) {
  for (auto& l : fLayers)
    if (l.v.get() == v) return &l;
  return nullptr;
}

std::string Window::layerName(const View* v) {
  if (!v->winId.empty()) return v->winId;
  std::string s = v->describe();
  for (size_t i = 0; s.empty() && i < v->fKids.size(); ++i) s = layerName(v->fKids[i].get());
  return s;
}

// ---- the Mixer among the windows (Window::over)

bool Window::overOn() const {
  if (!over || !View::alive(over) || !fRoot || over->fParent != fRoot.get() || !shown(over)) return false;
  for (auto& k : over->fKids) if (!k->fHidden && k->alpha > 0.004f) return true;
  return false;
}

bool Window::split() const { return !fLayers.empty() && fLayers[0].behind && overOn(); }

bool Window::behindOver(const View* v) const {
  for (auto& l : fLayers) {
    if (!l.behind) return false;  // they are the first ones
    if (l.v.get() == v) return overOn();
  }
  return false;
}

bool Window::inOver(const View* v) const {
  for (; v; v = v->fParent) if (v == over) return true;
  return false;
}

View* Window::hitOver(SkPoint p) const {
  if (!overOn()) return nullptr;
  const View* r = fRoot.get();
  return hitIn(over, {(p.x() - r->fFrame.x()) / r->fScale - r->scrollOff.x(), (p.y() - r->fFrame.y()) / r->fScale - r->scrollOff.y()});
}

void Window::invalidateLayer(const View* v) {
  SkRect r = v->fFrame.makeOutset(12, 12);
  r.fTop -= std::max(v->headRoom, 24.f) * v->fScale;  // its pill stands above it
  invalidateWin(r);
}

void Window::raiseOver() {
  if (!over) return;
  for (auto& l : fLayers) {
    View* v = l.v.get();
    if (l.behind || l.modal || l.closeOutside || l.menu || !v->movable || v->onTop || v == fTip || isNotice(v)) continue;
    l.behind = true;
    invalidateLayer(v);
  }
  std::stable_partition(fLayers.begin(), fLayers.end(), [](const Layer& l) { return l.behind; });
}

void Window::noteOver() {
  const bool on = overOn();
  if (on == fOverWas) return;
  fOverWas = on;
  if (on) raiseOver();
  else for (auto& l : fLayers) l.behind = false;  // the same order without it
}

bool Window::bringBack(View* v) {
  asked = v;
  if (!behindOver(v)) return false;
  raiseLayer(v);
  return true;
}

View* Window::keyLayer() const {
  View* t = topLayer();
  return behindOver(t) ? nullptr : t;
}

// The pressed window comes to the front, unless a menu, pop-up, dialog or notification is above it.
void Window::raiseLayer(View* v) {
  size_t i = 0;
  while (i < fLayers.size() && fLayers[i].v.get() != v) ++i;
  if (i < fLayers.size() && fLayers[i].behind) {  // in front of the Mixer, still under menus, dialogs and notices
    fLayers[i].behind = false;
    size_t end = i + 1;
    while (end < fLayers.size() && (fLayers[end].behind || !(fLayers[end].modal || fLayers[end].closeOutside || fLayers[end].v->onTop || !fLayers[end].v->movable))) ++end;
    std::rotate(fLayers.begin() + i, fLayers.begin() + i + 1, fLayers.begin() + end);
    invalidateLayer(v);
    return;
  }
  if (i + 1 >= fLayers.size() || !v->movable || fLayers[i].modal) return;
  for (size_t k = i + 1; k < fLayers.size(); ++k)
    if (fLayers[k].modal || fLayers[k].closeOutside || !fLayers[k].v->movable) return;
  std::rotate(fLayers.begin() + i, fLayers.begin() + i + 1, fLayers.end());
  invalidateWin(v->fFrame.makeOutset(12, 12));
}

void Window::moveLayer(const PointerEvent& e) {
  Layer* l = layerOf(fMove);
  if (e.kind == PointerEvent::Move && l) {
    const float dx = e.x - fMoveFrom.x(), dy = e.y - fMoveFrom.y();
    if (!fMoving) {
      if (dx * dx + dy * dy < 9) return;  // a click is not a move
      fMoving = true;
      closeLayersAbove(fMove);  // its open menus
      l = layerOf(fMove);
      l->moved = true;
      l->closeOutside = false;  // a pop-up put somewhere on purpose stays open
      if (l->modal && fMove->floats) { l->modal = false; invalidateAll(); }
    }
    l->at = {fMoveAt.x() + dx, fMoveAt.y() + dy};
    layoutDirty();
    if (onLayerMove) onLayerMove(fMove, {e.x, e.y}, false);
  } else if (e.kind == PointerEvent::Up) {
    View* v = fMove;
    fMove = nullptr;
    if (fMoving && l && !l->modal) {
      const std::string n = layerName(v);
      if (!n.empty()) {
        places[n] = l->at;  // not its frame: that is still the last one drawn
        if (onPlaced) onPlaced();
      }
    }
    const bool moved = std::exchange(fMoving, false);
    setHover(hitTest({e.x, e.y}));
    if (moved && onLayerMove && layerOf(v)) onLayerMove(v, {e.x, e.y}, true);
  }
}

void Window::hoverAgain() {
  if (!fHover || fCapture || fMove) return;
  if (View* v = hitTest(fPtr); v != fHover) { setHover(v); updateCursor(); }
}

void Window::pointer(const PointerEvent& in) {
  if (in.kind != PointerEvent::Leave) fMods = in.mods;
  route(in);
  updateCursor();
  updateHint();
}

static PointerEvent eventFor(const View* v, PointerEvent e) {
  if (e.button > 2 && !v->sideButtons()) e.button = 2;
  return e;
}

void Window::route(const PointerEvent& in) {
  PointerEvent e = in;
  e.x /= fTheme.zoom;
  e.y /= fTheme.zoom;
  SkPoint p{e.x, e.y};
  auto bit = [](int button) { return button >= 0 && button < 31 ? 1u << button : 0u; };
  if (fPassed && e.kind == PointerEvent::Up && (fPassed & bit(e.button))) { fPassed &= ~bit(e.button); return; }
  if (fCapture && fCapBtn >= 0) {
    const uint32_t mine = bit(fCapBtn);
    const bool down = e.held >= 0 && mine && ((uint32_t)e.held & mine);  // the platform says so
    if (e.kind == PointerEvent::Down && down && e.button != fCapBtn) { fPassed |= bit(e.button); return; }  // a second button leaves the press in the hand alone
    // the release never came. Only a press says so, never a move: a program that makes a button press another one can send
    // plain moves while that button is held
    if (e.kind == PointerEvent::Down) endPress();
  }
  if (e.kind == PointerEvent::Down) fPassed = 0;
  fPtr = p;
  if (!fWatch.empty()) {  // the pills that come out when the pointer is near
    const std::vector<View*> w = fWatch;
    for (View* v : w) if (View::alive(v)) v->pointerAt(e.kind == PointerEvent::Leave ? SkPoint{-1e6f, -1e6f} : p);
  }
  if (e.kind == PointerEvent::Leave) {
    setHover(nullptr);
    return;
  }
  if (fPressUsed) {
    if (e.kind == PointerEvent::Up) fPressUsed = false;
    return;
  }
  if (e.kind == PointerEvent::Down && pressFilter && !fCapture && pressFilter(e, p)) { fPressUsed = true; return; }
  if (fCapture && !View::alive(fCapture)) fCapture = nullptr;  // freed without the window hearing of it
  if (fHover && !View::alive(fHover)) fHover = nullptr;
  if (fFocus && !View::alive(fFocus)) fFocus = nullptr;
  if (fMove && e.kind != PointerEvent::Down) { moveLayer(e); return; }
  fMove = nullptr;
  if (e.kind != PointerEvent::Move || SkPoint::Distance(p, fHoldPt) > 4) fHoldOn = nullptr;
  if (fCapture && e.kind != PointerEvent::Down) {
    View* c = fCapture;
    fPressed = e.kind == PointerEvent::Up ? c : nullptr;
    c->pointer(eventFor(c, e), c->toLocal(p));
    fPressed = nullptr;
    if (e.kind == PointerEvent::Up) {
      fCapture = nullptr;
      fCapBtn = -1;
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
    if (e.button == 0 && againModal(p)) { fPressUsed = true; return; }
    // a press outside the open menus closes them and is used up (as the page's menus do)
    bool insideMenu = false;
    for (auto& l : fLayers)
      if (l.v.get() == layer) insideMenu = true;
    std::vector<View*> close;
    // a double right-click goes through the menu its first press opened, to what is under it
    const bool through = e.button == 1 && e.clicks >= 2;
    for (auto& l : fLayers)
      if (l.closeOutside && !l.modal && (!insideMenu || through || (l.menu && l.from == layer))) close.push_back(l.v.get());
    for (View* v : close) closeLayer(v);
    if (!close.empty()) {
      if (!through) return;
      h = hitTest(p, &layer);
    }
    fPressLayer = layer;
    if (View* q = topLayer(); q && !q->nearTo.isEmpty() && !insideMenu) {  // a press beside a small question = Escape
      KeyEvent esc;
      esc.key = Key::Escape;
      q->key(esc);
      return;
    }
    if (e.button == 0 && (!layer || layer->fFrame.contains(p.x(), p.y())))
      if (View* ring = ringLayer(p)) {  // taken by its edge
        raiseLayer(ring);
        fMove = ring;
        fMoving = false;
        fMoveFrom = p;
        fMoveAt = {ring->fFrame.x(), ring->fFrame.y()};
        return;
      }
    View* f = h;
    while (f && !(f->canFocus() && f->fEnabled)) f = f->fParent;
    if (f || !layer) focus(f);
    if (layer) raiseLayer(layer);
    else if (inOver(h)) raiseOver();
    bool grab = layer && layer->movable && e.button == 0;  // nobody takes the press: it moves the window
    for (View* v = h; v; v = v->fParent) {
      if (!v->fEnabled || !v->dragsLayer(v->toLocal(p))) grab = false;
      fPressed = v;
      const bool took = v->fEnabled && v->pointer(eventFor(v, e), v->toLocal(p));
      fPressed = nullptr;
      if (took) {
        fCapture = View::alive(v) ? v : nullptr;
        fCapBtn = fCapture ? e.button : -1;
        if (fCapture && e.button == 0 && holds && holds(v)) {
          fHoldOn = v;
          fHoldPt = p;
          fHoldAt = -1;
          fHost.requestFrame();
        }
        grab = false;
        break;
      }
      if (!View::alive(v)) { grab = false; break; }  // the handler freed its own tree: stop walking up through freed parents
    }
    if (grab && layerOf(layer)) {
      fMove = layer;
      fMoving = false;
      fMoveFrom = p;
      fMoveAt = {layer->fFrame.x(), layer->fFrame.y()};
    }
  }
}

void Window::scroll(const ScrollEvent& in) {
  ScrollEvent e = in;
  e.x /= fTheme.zoom;
  e.y /= fTheme.zoom;
  const SkPoint p{e.x, e.y};
  View* hit = hitTest(p);
  // while the pointer rests, one long scroll stays with the view it began in: between the floating devices, and under a
  // dial that comes by, it does not jump to what is there
  auto rootOf = [](View* v) { while (v && v->fParent) v = v->fParent; return v; };
  if (fScrollTo && fNow - fScrollAt < 0.25 && fScrollMods == e.mods && SkPoint::Distance(p, fScrollPt) < 3 && hit && shown(fScrollTo) &&
      rootOf(hit) == rootOf(fScrollTo) && fScrollTo->winArea().contains(p.x(), p.y()))
    hit = fScrollTo;
  fScrollTo = nullptr;
  for (View* v = hit; v; v = v->fParent)
    if (v->scroll(e, v->toLocal(p))) {
      fScrollTo = v;
      fScrollPt = p;
      fScrollAt = fNow;
      fScrollMods = e.mods;
      setHover(hitTest(p));  // content moved under the pointer
      updateCursor();
      updateHint();
      return;
    }
}

void Window::focus(View* v) {
  if (v == fFocus) return;
  View* old = View::alive(fFocus) ? fFocus : nullptr;
  fFocus = v;
  if (old) { old->fFocus = false; old->focusChanged(); }
  if (v) { v->fFocus = true; v->focusChanged(); }
  if (keysTaken && v && View::alive(v) && v->typing()) keysTaken();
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

bool Window::runShortcut(const KeyEvent& e) {
  const uint32_t mods = e.mods & (kShift | kAlt | kCtrl | kCmd);  // Control and Command are two keys on the Mac (Ctrl+Cmd+F is Full screen there)
  for (const Key k : {e.pad, e.key}) {  // a shortcut of the keypad's own key first
    if (k == Key::Unknown) continue;
    for (auto& s : fShortcuts)
      if (s.key == k && s.mods == mods) {
        s.run();
        return true;
      }
  }
  return false;
}

bool Window::hasShortcut(Key k, uint32_t mods) const {
  return std::any_of(fShortcuts.begin(), fShortcuts.end(), [&](const Shortcut& s) { return s.key == k && s.mods == mods; });
}

// a key that types a character: in a text field it is text, never a shortcut
static bool typesText(const KeyEvent& e) {
  switch (e.key) {
    case Key::Space: case Key::Comma: case Key::Period: case Key::Slash: case Key::Grave: case Key::Semicolon: case Key::Quote:
    case Key::LeftBracket: case Key::RightBracket: case Key::Backslash: return true;
    default: return keyChar(e.key) != 0 || (e.pad != Key::Unknown && e.pad != Key::PadEnter);
  }
}

bool Window::keyButton(const KeyEvent& e) {
  auto press = [&](PointerEvent::Kind kind, Key k) {
    PointerEvent p;
    p.kind = kind;
    p.x = fPtr.x() * fTheme.zoom;
    p.y = fPtr.y() * fTheme.zoom;
    p.button = kKeyButton + (int)k;
    p.mods = e.mods;
    pointer(p);
  };
  if (fKeyHand != Key::Unknown && (e.key == fKeyHand || (e.pos && e.pos == fKeyPos))) {
    const bool fresh = e.down && !e.repeat;  // down again: its release never came
    if (!e.down || fresh) {
      const Key was = std::exchange(fKeyHand, Key::Unknown);
      if (!std::exchange(fKeyOver, false)) press(PointerEvent::Up, was);
    }
    if (!fresh) return true;  // the key repeats while it is held
  } else if (fKeyHand != Key::Unknown) return false;
  if (!e.down || e.repeat || e.key == Key::Unknown || keyCapture || fCapture || (fFocus && View::alive(fFocus) && fFocus->typing())) return false;
  if (!fHover || !View::alive(fHover)) return false;
  if (View* top = keyLayer()) {  // under an open menu or window the keys are not for what the pointer rests on
    View* v = fHover;
    while (v && v != top) v = v->parent();
    if (!v) return false;
  }
  if (!fHover->keyIsButton(e.key, e.mods, fHover->toLocal(fPtr))) return false;
  fKeyHand = e.key;  // first: what the press opens may take the keyboard away
  fKeyPos = e.pos;
  fKeyOver = false;
  press(PointerEvent::Down, e.key);
  return true;
}

void Window::endPress() {
  if (fMove) {
    PointerEvent u;
    u.kind = PointerEvent::Up;
    u.x = fPtr.x(), u.y = fPtr.y();
    moveLayer(u);
  }
  fPressUsed = false;
  fHoldOn = nullptr;
  View* c = std::exchange(fCapture, nullptr);
  const int b = std::exchange(fCapBtn, -1);
  if (b >= kKeyButton) fKeyOver = true;
  if (!c) return;
  if (View::alive(c)) {
    PointerEvent u;
    u.kind = PointerEvent::Up;
    u.x = fPtr.x(), u.y = fPtr.y();
    u.button = std::max(b, 0);
    u.mods = fMods;
    fCapture = c;  // as with a real release: it still has the mouse while it hears of it
    c->pointer(eventFor(c, u), c->toLocal(fPtr));
    fCapture = nullptr;
  }
  setHover(hitTest(fPtr));
}

void Window::keysLost() {
  endPress();
  fKeyHand = Key::Unknown;
  fKeyOver = false;
  fPassed = 0;
  modifiers(0);
}

void Window::askAgain() {
  if (View* v = fCapture ? fCapture : fHover; v && View::alive(v)) v->keysChanged(v->toLocal(fPtr), fMods);
  updateCursor();
  updateHint();
}

bool Window::keysElsewhere() const {
  if (keyCapture || (fFocus && View::alive(fFocus) && fFocus->typing())) return true;
  return std::any_of(fLayers.begin(), fLayers.end(), [](const Layer& l) { return !l.behind && (l.modal || l.closeOutside || l.menu); });
}

bool Window::key(const KeyEvent& e) {
  repeating = e.down && e.repeat;
  const bool used = keyNow(e);
  repeating = false;
  return used;
}

bool Window::keyNow(const KeyEvent& e) {
  if (fFocus && !View::alive(fFocus)) fFocus = nullptr;
  if (!e.down) {
    for (View* v = fFocus; v; v = v->keysTo ? v->keysTo : v->fParent)
      if (v->fEnabled && v->keyUp(e)) return true;
    return false;
  }
  // Space plays and stops the song wherever the focus is: a clicked button, a menu or a dialog never takes it (Enter
  // presses the focused button). Exceptions: typing, setting a new shortcut and views with a use of their own for it.
  if (e.key == Key::Space && !keyCapture && !(fFocus && fFocus->typing())) {
    bool own = keyLayer() && keyLayer()->ownsSpace();
    for (View* v = fFocus; v && !own; v = v->keysTo ? v->keysTo : v->fParent) own = v->ownsSpace();
    if (!own) return runShortcut(e);
  }
  // Enter is a transport key in the shortcuts of some DAWs (Return: go to the start): a button that was clicked does not
  // take it then, one that was reached with Tab still does
  if (e.key == Key::Enter && !e.mods && !keyFocus && !keyCapture && !keyLayer() && fFocus && fFocus->enterPresses() &&
      (hasShortcut(e.pad, 0) || hasShortcut(e.key, 0))) return runShortcut(e);
  // the top layer (an open menu or dialog) gets keys first
  if (View* t = keyLayer()) {
    if (keyFirst && keyFirst(t, e)) return true;
    if (t->key(e)) return true;
    if (e.key == Key::Escape && !t->stays) { closeLayer(t); return true; }
  }
  for (View* v = fFocus; v; v = v->keysTo ? v->keysTo : v->fParent) {
    if (v->fEnabled && v->key(e)) return true;
    // a letter, digit, sign or space typed into a text field is text, never a shortcut, also not one of the area it is in
    // (R would record, Space would play)
    if (v == fFocus && v->typing() && !(e.mods & kPrimary) && typesText(e)) return false;
  }
  if (runShortcut(e)) return true;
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
  // an open menu takes typed letters first (task VMN: typing finds the entry)
  if (View* t = keyLayer(); t && t->text(e)) return true;
  for (View* v = fFocus; v; v = v->keysTo ? v->keysTo : v->fParent)
    if (v->fEnabled && v->text(e)) return true;
  return false;
}

// ---- layers

View* Window::openLayer(std::unique_ptr<View> v, SkPoint at, bool modal, bool closeOutside) {
  View* p = v.get();
  const SkPoint home = at;
  const bool centred = modal;
  bool moved = false;
  noteOver();  // it may have appeared since the last layout: this window is newer
  if (p->movable && (p->floats || (!modal && !closeOutside))) {  // back where it was left
    auto it = places.find(layerName(p));
    if (it != places.end()) { at = it->second; moved = true; closeOutside = false; if (p->floats) modal = false; }
  }
  if (p->floats || closeOutside) {  // one of a kind, also when the first one was moved and so stayed open
    const std::string n = layerName(p);
    for (size_t i = 0; i < fLayers.size(); ++i)
      if (fLayers[i].moved && !n.empty() && layerName(fLayers[i].v.get()) == n) { closeLayer(fLayers[i].v.get()); break; }
  }
  v->attach(this);
  fLayers.push_back({std::move(v), at, modal, closeOutside, home, centred, false, nullptr, moved, View::alive(fFocus) ? fFocus : nullptr});
  if (p->movable || !asked) asked = p;  // a notice that comes with a window is not what was asked for
  if (modal && fPressed && View::alive(fPressed)) {
    const SkRect r = fPressed->winRect();
    if (r.width() <= 170 && r.height() <= 60) fLayers.back().opener = fPressed;  // a button, not a whole panel that draws its own
  }
  if (modal) invalidateAll();  // the dim covers the whole window
  layoutDirty();
  if (keysTaken && (modal || closeOutside)) keysTaken();
  return p;
}

void Window::closeLayer(View* v) {
  for (size_t i = 0; i < fLayers.size(); ++i)
    if (fLayers[i].v.get() == v) {
      if (fMove == v) fMove = nullptr;
      View* back = nullptr;  // it had the keys: they go back to what had them before, so the arrangement's keys work at once
      if (View::alive(fFocus))
        for (View* p = fFocus; p; p = p->fParent) if (p == v) { back = fLayers[i].back; break; }
      invalidateWin(v->fFrame.makeOutset(12, 12));
      for (auto& k : v->fKids) if (!k->fHidden) invalidateWin(k->fLastWin.makeOutset(k->outset, k->outset));  // its pill stands above it
      if (fLayers[i].modal) invalidateAll();
      const bool told = !fLayers[i].by.empty();
      v->attach(nullptr);  // forgets hover, capture, focus, ticks and wakes of the whole layer
      fGrave.push_back(std::move(fLayers[i].v));  // freed at the next frame: the caller may be the layer itself
      fLayers.erase(fLayers.begin() + i);
      layoutDirty();
      if (told && onBy) onBy();
      for (bool more = true; more;) {  // its open menus: their entries point into it
        more = false;
        for (auto& l : fLayers)
          if (l.menu && l.from == v) { closeLayer(l.v.get()); more = true; break; }
      }
      if (back && !fFocus && View::alive(back) && back->window() == this && !back->typing()) focus(back);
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

bool Window::isNotice(const View* v) const { return std::find(fToasts.begin(), fToasts.end(), v) != fToasts.end(); }

View* Window::menuOwner() const {
  for (auto& l : fLayers)
    if (l.v.get() == fPressLayer) return l.menu ? l.from : fPressLayer;
  return nullptr;
}

void Window::setMenuOf(View* menu, View* owner) {
  if (Layer* l = layerOf(menu)) { l->menu = true; l->from = owner; }
}

View* Window::topLayer() const {
  for (auto it = fLayers.rbegin(); it != fLayers.rend(); ++it)
    if (it->v.get() != fTip && std::find(fToasts.begin(), fToasts.end(), it->v.get()) == fToasts.end())
      return it->v.get();
  return nullptr;
}

void Window::homeLayer(View* v) {
  Layer* l = layerOf(v);
  if (!l) return;
  l->at = l->home;
  l->moved = false;
  if (places.erase(layerName(v)) && onPlaced) onPlaced();
  layoutDirty();
}

bool Window::layerMoved(const View* v) const {
  for (auto& l : fLayers) if (l.v.get() == v) return l.moved;
  return false;
}

void Window::standLayer(View* v, SkPoint at, bool closeOutside) {
  Layer* l = layerOf(v);
  if (!l) return;
  l->at = l->home = at;
  l->moved = false;
  l->closeOutside = closeOutside;
  layoutDirty();
}

void Window::placeLayer(View* v, SkPoint at, bool byHand) {
  for (auto& l : fLayers)
    if (l.v.get() == v) { l.at = at; l.moved |= byHand; }
  layoutDirty();
}

void Window::notify(const std::string& text, int kind) {
  View* t = openLayer(makeToast(text, kind), {0, 0}, false, false);
  fToasts.push_back(t);
  t->animate();
  if (fToasts.size() <= 4) return;
  for (View* o : fToasts)  // the oldest without buttons makes room
    if (std::none_of(fNotes.begin(), fNotes.end(), [o](auto& n) { return n.second == o; })) { closeLayer(o); return; }
}

void Window::dropNote(const std::string& key) {
  for (auto& n : fNotes) if (n.first == key) { closeLayer(n.second); return; }
}

void Window::notify(const std::string& key, const std::string& text, int kind, std::vector<NoteButton> buttons, double seconds) {
  dropNote(key);
  View* t = openLayer(makeToast(text, kind, std::move(buttons), seconds), {0, 0}, false, false);
  fToasts.push_back(t);
  fNotes.emplace_back(key, t);
  t->animate();
}

}  // namespace fn::ui
