// Fortuan Native: the Browser's long lists (see browser_list.h).
#include "devices/browser_list.h"

#include "devices/fx_cards.h"

#include <algorithm>
#include <cmath>

#include "devices/pictures.h"
#include "devices/tags.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkPictureRecorder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
constexpr SkColor kStar = 0xffffd166;
constexpr float kPicW = 52, kPicH = 30;  // every row's picture: an instrument's emblem as large as an effect's picture (Ilja, 24 Dec 2026)
SkPaint fillP(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
// one line, an ellipsis when it does not fit; returns its width
float words1(SkCanvas* c, const Ctx& x, const std::string& s, float px, float cy, float w, float size, SkColor col, int weight = 400, int align = 0) {
  if (s.empty() || w < 6) return 0;
  TextStyle st;
  st.size = size;
  st.color = col;
  st.weight = weight;
  st.maxLines = 1;
  st.align = align;
  auto p = x.text.layout(s, st, w);
  p->paint(c, px, cy - p->getHeight() / 2);
  return p->getLongestLine();
}
}  // namespace

void drawBrowseRow(SkCanvas* c, const Theme& t, const SkRect& r, bool picked, bool hot, float own) {
  if (!picked && !hot) return;
  const float rad = ctlCorner(own);
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(picked ? withAlpha(t.accent, 0.24f) : withAlpha(t.ink, t.flat ? 0.06f : 0.07f)));
  if (!picked || !t.flat) return;
  SkPaint p = fillP(t.accent);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), p);
}

void drawBrowsePlace(SkCanvas* c, const Theme& t, const SkRect& r, bool on, bool hot, float own) {
  if (!on && !hot) return;
  const float rad = ctlCorner(own);
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(on ? (t.flat ? t.accentFill : withAlpha(t.accent, 0.26f)) : withAlpha(t.ink, t.flat ? 0.06f : 0.07f)));
}

void drawBrowserStar(SkCanvas* c, SkPoint o, float r, SkColor col, bool full) {
  SkPathBuilder b;
  for (int i = 0; i < 10; ++i) {
    const float a = -1.5708f + i * 0.62832f, k = i % 2 ? r * 0.45f : r;
    const SkPoint p{o.x() + k * std::cos(a), o.y() + k * std::sin(a)};
    if (i) b.lineTo(p); else b.moveTo(p);
  }
  b.close();
  SkPaint p = fillP(col);
  if (!full) { p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(1.1f); }
  c->drawPath(b.detach(), p);
}

void drawTagDot(SkCanvas* c, SkPoint o, float r, SkColor col, bool full) {
  SkPaint p = fillP(col);
  if (!full) { p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(1.1f); }
  c->drawCircle(o.x(), o.y(), r, p);
}

constexpr float kDotStep = 7;
float tagDotsWidth(unsigned tags) { return std::max(0, tagsIn(tags) - 1) * kDotStep; }
void drawTagDots(SkCanvas* c, SkPoint o, float r, unsigned tags) {
  float px = o.x() - tagDotsWidth(tags);
  for (int t = 1; t <= kTags; ++t) {
    if (!(tags & tagBit(t))) continue;
    drawTagDot(c, {px, o.y()}, r, kTagColors[t - 1], true);
    px += kDotStep;
  }
}

// ------------------------------------------------------------------------------------------------- BrowseList
void BrowseList::setView(BrowseView v) {
  if (v == fView) return;
  fView = v;
  fPics.clear();  // another size
  fHot = -1;
  fW = 0;
  place();
  invalidate();
  relayout();
}

void BrowseList::set(std::vector<Section> s) {
  fS = std::move(s);
  fSel = fHot = -1;
  fW = 0;
  place();
  invalidate();
  relayout();
}

void BrowseList::laidOut() {  // another width: other columns, in the next frame (not in the middle of a layout)
  if (std::fabs(frame().width() - fW) > 0.5f && !fPlace) { fPlace = true; wakeAt(now()); }
}
void BrowseList::wake(double) {
  if (!fPlace) return;
  fPlace = false;
  place();
  invalidate();
  relayout();
}

// where every row stands, for the width there is
void BrowseList::place() {
  const float w = frame().width() > 1 ? bounds().width() : 900;
  if (fW == w) return;
  fW = w;
  const float cw = fView == BrowseView::List ? kCol : card(fView).width(), g = colGap();
  fCols = std::max(1, (int)((w - 8 + g) / (cw + g)));
  fFlat.clear();
  fTop.clear();
  fFirst.clear();
  float y = 0;
  for (size_t s = 0; s < fS.size(); ++s) {
    fTop.push_back(y);
    fFirst.push_back((int)fFlat.size());
    const int n = (int)fS[s].items.size();
    for (int i = 0; i < n; ++i) fFlat.push_back({(int)s, i, i / fCols, i % fCols});
    y += kHead + std::ceil(n / (float)fCols) * line() + 8;
  }
  height(std::max(y, 1.f));
}

SkRect BrowseList::row(int i) const {
  if (i < 0 || i >= (int)fFlat.size()) return SkRect::MakeEmpty();
  const Place& p = fFlat[(size_t)i];
  const float g = colGap(), w = (fW - 8 - (fCols - 1) * g) / fCols;
  return SkRect::MakeXYWH(p.col * (w + g), fTop[(size_t)p.s] + kHead + p.line * line(), w, line() - (fView == BrowseView::List ? 2 : 6));
}
SkRect BrowseList::star(int i) const {
  const SkRect r = row(i);
  return fView == BrowseView::List ? SkRect::MakeXYWH(r.right() - 22, r.centerY() - 11, 22, 22) : SkRect::MakeXYWH(r.right() - 24, r.top() + 4, 20, 20);
}
SkRect BrowseList::dot(int i) const {
  const SkRect s = star(i);
  const BrowseItem* it = at(i);
  const float more = it ? tagDotsWidth(it->tags) : 0;
  return SkRect::MakeLTRB(s.left() - 20 - more, s.top(), s.left(), s.bottom());
}

int BrowseList::hit(SkPoint p) const {
  for (size_t s = fS.size(); s-- > 0;) {
    if (p.y() < fTop[s]) continue;
    const int ln = (int)std::floor((p.y() - fTop[s] - kHead) / line());
    if (p.y() < fTop[s] + kHead) return -1;
    const float g = colGap(), w = (fW - 8 - (fCols - 1) * g) / fCols;
    const int col = (int)(p.x() / (w + g)), i = ln * fCols + col;
    if (col >= fCols || p.x() < 0 || i >= (int)fS[s].items.size()) return -1;
    const int f = fFirst[s] + i;
    return row(f).contains(p.x(), p.y()) ? f : -1;
  }
  return -1;
}

void BrowseList::select(int i) {
  if (i == fSel) return;
  if (fSel >= 0) invalidate(row(fSel));
  fSel = i >= 0 && i < (int)fFlat.size() ? i : -1;
  if (fSel >= 0) invalidate(row(fSel));
}

int BrowseList::next(int dx, int dy) const {
  const int n = (int)fFlat.size();
  if (!n) return -1;
  if (fSel < 0) return 0;
  if (dx) { const int k = fSel + dx; return k >= 0 && k < n ? k : -1; }
  const Place p = fFlat[(size_t)fSel];
  auto lines = [&](int s) { return ((int)fS[(size_t)s].items.size() + fCols - 1) / fCols; };
  int s = p.s, ln = p.line + dy;
  if (ln < 0) { do --s; while (s >= 0 && fS[(size_t)s].items.empty()); if (s < 0) return -1; ln = lines(s) - 1; }
  else if (ln >= lines(s)) { do ++s; while (s < (int)fS.size() && fS[(size_t)s].items.empty()); if (s >= (int)fS.size()) return -1; ln = 0; }
  return fFirst[(size_t)s] + std::min(ln * fCols + p.col, (int)fS[(size_t)s].items.size() - 1);
}

void BrowseList::mark(const std::string& key, bool fav, unsigned tags) {
  int f = 0;
  for (auto& s : fS)
    for (auto& it : s.items) {
      if (it.key == key) { it.fav = fav; it.tags = tags; invalidate(row(f)); }
      ++f;
    }
}

// the device's own picture, drawn at twice the size in the list so its lines get thinner with it, and kept as drawing
// commands; a sample: its wave
void BrowseList::picture(SkCanvas* c, const Ctx& x, const BrowseItem& it, const SkRect& pic) {
  if (it.kind == BrowseItem::Saved && it.defs.size() > 1) {  // a chain: its first devices beside each other
    const int n = (int)std::min<size_t>(it.defs.size(), fView == BrowseView::List ? 2 : 3);
    const float w = (pic.width() - (float)(n - 1)) / (float)n;
    for (int i = 0; i < n; ++i) {
      BrowseItem one;
      one.def = it.defs[(size_t)i];
      picture(c, x, one, SkRect::MakeXYWH(pic.left() + (float)i * (w + 1), pic.top(), w, pic.height()));
    }
    return;
  }
  if (it.def) {
    const float k = fView == BrowseView::Large && !it.def->plug() ? 1.f : 2.f;  // (a plug-in: enough pixels for a retina screen)
    const Preset* own = nullptr;  // on a card an effect's preset shows its own curve
    if (fView != BrowseView::List && !it.def->inst && it.kind == BrowseItem::Preset)
      for (auto& p : it.def->presets) if (p.id == it.preset) { own = &p; break; }
    if (fPics.size() > 600) fPics.clear();
    sk_sp<SkPicture>& pc = fPics[(own ? it.key : (it.def->inst ? "i:" : "f:") + it.def->type) + "@" + std::to_string((int)pic.width())];
    if (!pc) {
      DeviceState st = DeviceState::fresh(*it.def, "card");
      if (own) st.apply(*it.def, *own);
      else if (!it.def->inst && !it.def->presets.empty()) st.apply(*it.def, it.def->presets[0]);
      SkPictureRecorder rec;
      const SkRect r = SkRect::MakeWH(pic.width() * k, pic.height() * k);
      PicArgs a{*it.def, st, it.def->color, x.th, true};
      a.sign = !own;  // a preset's card shows that preset's own curve
      drawPicture(rec.beginRecording(r), r, a);
      pc = rec.finishRecordingAsPicture();
    }
    c->save();
    const float rad = markCorner(3);
    c->clipRRect(SkRRect::MakeRectXY(pic, rad, rad), true);
    c->translate(pic.left(), pic.top());
    c->scale(1 / k, 1 / k);
    c->drawPicture(pc);
    c->restore();
    return;
  }
  c->drawRRect(SkRRect::MakeRectXY(pic, markCorner(3), markCorner(3)), fillP(x.th.flat ? x.th.display : withAlpha(x.th.ink, 0.06f)));
  const SkPaint p = fillP(withAlpha(x.th.accent, 0.85f));
  const float bw = (pic.width() - 4) / std::max<size_t>(it.peaks.size(), 1);
  for (size_t k = 0; k < it.peaks.size(); ++k) {
    const char ch = it.peaks[k];
    const float h = std::max(0.5f, (ch >= 'a' ? ch - 'a' + 10 : ch - '0') / 35.f * (pic.height() - 4) / 2);
    c->drawRect(SkRect::MakeXYWH(pic.left() + 2 + k * bw, pic.centerY() - h, std::max(0.6f, bw - 0.2f), 2 * h), p);
  }
}

void BrowseList::paint(SkCanvas* c, const Ctx& x) {
  if (const uint64_t v = picsVersion ? picsVersion() : 0; v != fPicsV) { fPics.clear(); fPicsV = v; }
  if (fPicsOf != x.th.id) { fPics.clear(); fPicsOf = x.th.id; }
  SkRect clip = SkRect::MakeEmpty();
  c->getLocalClipBounds(&clip);
  for (size_t s = 0; s < fS.size(); ++s) {
    const float end = s + 1 < fS.size() ? fTop[s + 1] : bounds().height();
    if (end < clip.top() || fTop[s] > clip.bottom()) continue;
    const Section& S = fS[s];
    if (fTop[s] + kHead > clip.top()) {
      const float cy = fTop[s] + 13;
      c->drawCircle(8, cy, 3.5f, fillP(S.color));
      const float w = words1(c, x, S.name, 17, cy, fW - 70, x.th.fs1, x.th.lab, 600);
      words1(c, x, std::to_string(S.items.size()), 17 + w + 7, cy, 40, x.th.fs1, x.th.mut);
    }
    const int n = (int)S.items.size();
    const int l0 = std::max(0, (int)std::floor((clip.top() - fTop[s] - kHead) / line())), l1 = (int)std::floor((clip.bottom() - fTop[s] - kHead) / line());
    for (int i = l0 * fCols; i < std::min(n, (l1 + 1) * fCols); ++i) {
      const int f = fFirst[s] + i;
      const SkRect r = row(f);
      if (r.right() < clip.left() || r.left() > clip.right()) continue;
      const BrowseItem& it = S.items[(size_t)i];
      const bool sel = f == fSel, hot = f == fHot;
      const bool list = fView == BrowseView::List;
      if (x.th.flat) {
        if (!list) c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5)), fillP(x.th.strip));  // a card
        drawBrowseRow(c, x.th, r, sel, hot);
      } else if (sel || hot || !list) {
        c->drawRRect(SkRRect::MakeRectXY(r, 5, 5), fillP(sel ? withAlpha(x.th.accent, 0.24f) : withAlpha(x.th.ink, hot ? 0.09f : 0.035f)));
      }
      auto marks = [&] {
        const SkPoint o{star(f).left() - 10, star(f).centerY()};
        if (it.tags) drawTagDots(c, o, 4.5f, it.tags);
        else if (hot) drawTagDot(c, o, 4.5f, withAlpha(x.th.ink, 0.5f), false);
        if (it.fav || hot) drawBrowserStar(c, star(f).center(), 5.5f, it.fav ? kStar : withAlpha(x.th.ink, 0.6f), it.fav);
      };
      if (!list) {  // a card: the picture, under it the name and where it comes from
        const bool big = fView == BrowseView::Large;
        const float foot = big ? 36 : 25;
        picture(c, x, it, SkRect::MakeLTRB(r.left() + 4, r.top() + 4, r.right() - 4, r.bottom() - foot));
        // an effect's logo stands before its name
        const float lg = it.def && it.kind != BrowseItem::Saved && !it.def->inst && drawFxLogo(c, SkRect::MakeXYWH(r.left() + 4, r.bottom() - foot + (big ? 3 : 4.5f), 16, 16), it.def->type, it.def->color) ? 20 : 0;
        words1(c, x, it.name, r.left() + 5 + lg, r.bottom() - foot + (big ? 11 : 12.5f), r.width() - 11 - lg, x.th.fs1, x.th.ink, sel ? 600 : 500);
        if (big) words1(c, x, it.sub, r.left() + 6, r.bottom() - 9, r.width() - 12, x.th.fs1, x.th.mut);
        if (sel && !x.th.flat) {
          SkPaint p = fillP(x.th.accent);
          p.setStyle(SkPaint::kStroke_Style);
          p.setStrokeWidth(1.5f);
          c->drawRRect(SkRRect::MakeRectXY(r.makeInset(.75f, .75f), 5, 5), p);
        }
        if (it.tags || it.fav || hot) {  // the marks stand on the picture: on a dark plate, so they show on any
          const float left = it.tags || hot ? star(f).left() - 18 - tagDotsWidth(it.tags) : star(f).left() + 2;
          const float rad = markCorner(8);
          c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(left, star(f).top() + 2, star(f).right() - 1, star(f).bottom() - 2), rad, rad), fillP(withAlpha(SK_ColorBLACK, x.th.light ? 0.4f : 0.55f)));
        }
        marks();
        continue;
      }
      const SkRect pic = SkRect::MakeXYWH(r.left() + 3, r.centerY() - kPicH / 2, kPicW, kPicH);
      picture(c, x, it, pic);
      const float lg = it.def && it.kind != BrowseItem::Saved && !it.def->inst && drawFxLogo(c, SkRect::MakeXYWH(pic.right() + 7, r.centerY() - 9, 18, 18), it.def->type, it.def->color) ? 24 : 0;
      const float tx = pic.right() + 8 + lg, room = r.right() - 46 - tagDotsWidth(it.tags) - tx;
      const float w = words1(c, x, it.name, tx, r.centerY(), room, x.th.fs2, x.th.ink, sel ? 600 : 400);
      if (room - w > 34) words1(c, x, it.sub, tx + w + 10, r.centerY(), room - w - 10, x.th.fs1, x.th.mut, 400, 2);
      marks();
    }
  }
}

bool BrowseList::pointer(const PointerEvent& e, SkPoint p) {
  if (const int phase = fGrab.step(e)) { if (onDrag) onDrag(fHeld, phase, {e.x, e.y}); return true; }
  const int i = hit(p);
  if (e.kind == PointerEvent::Move) {
    if (i != fHot) {
      if (fHot >= 0) invalidate(row(fHot));
      fHot = i;
      if (fHot >= 0) invalidate(row(fHot));
      const BrowseItem* it = at(i);
      tip = it ? it->name + (it->sub.empty() ? "" : " \xC2\xB7 " + it->sub) + (it->group.empty() ? "" : " \xC2\xB7 " + it->group) : "";
      cursor = it ? Cursor::Point : Cursor::None;
    }
    return false;
  }
  if (e.kind != PointerEvent::Down || i < 0) return false;
  auto win = [&](const SkRect& r) { const SkRect w = winRect(); const float k = winScale(); return SkPoint{w.left() + r.left() * k, w.top() + r.bottom() * k}; };
  if (e.button == 1) {
    if (onMenu) { const SkRect w = winRect(); onMenu(i, {w.left() + p.x() * winScale(), w.top() + p.y() * winScale()}); }
    return true;
  }
  if (e.button != 0) return false;
  if (star(i).contains(p.x(), p.y())) { if (onStar) onStar(i); return true; }
  if (dot(i).contains(p.x(), p.y())) { if (onDot) onDot(i, win(dot(i))); return true; }
  if (e.clicks == 1) { fGrab.down(e); fHeld = *at(i); }
  if (onClick) onClick(i, e.clicks);
  return true;
}

void BrowseList::hoverChanged() {
  if (hovered() || fHot < 0) return;
  invalidate(row(fHot));
  fHot = -1;
}

std::string BrowseList::helpAt(SkPoint p, SkRect* area) const {
  const int i = hit(p);
  if (i < 0) return "";
  if (area) *area = row(i);
  if (star(i).contains(p.x(), p.y())) { if (area) *area = star(i); return "The star makes it a favourite: it is then in the Favourites tab too"; }
  if (dot(i).contains(p.x(), p.y())) { if (area) *area = dot(i); return "The dot gives it colour tags, as many as you like: it is then in their tabs too"; }
  return "Click to select it (an instrument's preset is heard while the song stands), double-click to use it. Right-click: favourite, tags";
}

// ------------------------------------------------------------------------------------------------- FacetList
void FacetList::set(std::vector<Row> rows, const std::string& on) {
  fR = std::move(rows);
  fOn = on;
  fHot = -1;
  height(std::max<size_t>(fR.size(), 1) * kRow);
  invalidate();
  relayout();
}

void FacetList::paint(SkCanvas* c, const Ctx& x) {
  SkRect clip = SkRect::MakeEmpty();
  c->getLocalClipBounds(&clip);
  for (int i = std::max(0, (int)(clip.top() / kRow)); i < (int)fR.size() && i * kRow < clip.bottom(); ++i) {
    const Row& r = fR[(size_t)i];
    const SkRect b = SkRect::MakeXYWH(0, i * kRow, bounds().width() - 8, kRow - 1);
    const bool on = r.id == fOn;
    drawBrowsePlace(c, x.th, b, on, i == fHot, 4);
    if (r.color) c->drawCircle(9, b.centerY(), 3, fillP(r.color));
    const float tx = r.color ? 18 : 8;
    words1(c, x, r.name, tx, b.centerY(), b.width() - tx - 34, x.th.fs1, browsePlaceInk(x.th, on, x.th.lab), on ? 600 : 400);
    words1(c, x, std::to_string(r.n), b.right() - 34, b.centerY(), 30, x.th.fs1, on && x.th.flat ? withAlpha(x.th.onAccent, 0.8f) : x.th.mut, 400, 2);
  }
}

bool FacetList::pointer(const PointerEvent& e, SkPoint p) {
  int i = (int)(p.y() / kRow);
  if (p.y() < 0 || i >= (int)fR.size()) i = -1;
  if (e.kind == PointerEvent::Move) { if (i != fHot) { fHot = i; cursor = i >= 0 ? Cursor::Point : Cursor::None; invalidate(); } return false; }
  if (e.kind != PointerEvent::Down || e.button != 0 || i < 0) return false;
  if (onPick) onPick(fR[(size_t)i].id == fOn ? "" : fR[(size_t)i].id);
  return true;
}

// ------------------------------------------------------------------------------------------------- MarkTab
namespace {
class NameField : public TextField {  // a click elsewhere keeps the name
 public:
  using TextField::TextField;
  std::function<void()> onLeave;
  void focusChanged() override { TextField::focusChanged(); if (!focused() && onLeave) onLeave(); }
};
}  // namespace

void MarkTab::rename() {
  if (!onName) return;
  if (!fEdit) {
    auto* e = add<NameField>("", "Name of the tag", 96);
    e->height(20);
    YGNodeStyleSetMinHeight(e->node(), 0);
    e->onEnter = [this](const std::string&) { named(true); };
    e->onLeave = [this] { if (renaming()) { fEndEdit = true; wakeAt(now()); } };  // (not in the middle of a change of focus)
    fEdit = e;
  }
  fEdit->setValue(fName->text());
  fEdit->setHidden(false);
  fName->setHidden(true);
  fN->setHidden(true);
  shrink(0);
  relayout();
  fEdit->focus();
  fEdit->selectAll();
}
void MarkTab::wake(double) { if (fEndEdit) { fEndEdit = false; named(true); } }
void MarkTab::named(bool keep) {
  if (!renaming()) return;
  const std::string v = fEdit->value();
  fEdit->setHidden(true);
  fName->setHidden(false);
  fN->setHidden(false);
  shrink(1);
  relayout();
  if (keep && onName) onName(v);
}

MarkTab::MarkTab(const std::string& name, SkColor col, bool star, std::function<void()> click)
    : fCol(col), fStar(star), fClick(std::move(click)) {
  row().alignItems(1).gap(5).height(24).padding(0, 11).shrink(1);
  YGNodeStyleSetPadding(node(), YGEdgeLeft, 23);
  minWidth(30);  // a narrow window: only its dot
  cursor = Cursor::Point;
  fName = add<Label>(name, 1, Label::Custom, 600);
  fName->oneLine();
  fName->shrink(1);
  YGNodeStyleSetMaxWidth(fName->node(), 130);
  fN = add<Label>("", 1, Label::Custom);
  fN->oneLine();
  fN->shrink(0);
  fName->colorFn = [this](const Theme& t) { return ink(t); };
  fN->colorFn = [this](const Theme& t) { return withAlpha(ink(t), fOn ? 0.75f : 0.55f); };
}
SkColor MarkTab::ink(const Theme& t) const {
  if (!fOn) return t.ink;
  const float lum = 0.299f * SkColorGetR(fCol) + 0.587f * SkColorGetG(fCol) + 0.114f * SkColorGetB(fCol);
  return lum > 140 ? 0xff14151a : 0xffffffff;
}
void MarkTab::set(const std::string& name, int n) {
  if (fName->text() != name) fName->setText(name);
  const std::string t = n > 0 ? std::to_string(n) : "";
  if (fN->text() != t) fN->setText(t);
}
void MarkTab::setOn(bool on) {
  if (on == fOn) return;
  fOn = on;
  fName->refresh();
  fN->refresh();
  invalidate();
}
void MarkTab::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds().makeInset(0.5f, 0.5f);
  const float r = ctlCorner(b.height() / 2);
  if (fOn || !x.th.flat) c->drawRRect(SkRRect::MakeRectXY(b, r, r), fillP(fOn ? fCol : withAlpha(fCol, hovered() ? 0.3f : 0.16f)));
  else if (hovered()) c->drawRRect(SkRRect::MakeRectXY(b, r, r), fillP(withAlpha(x.th.ink, 0.06f)));
  if (!fOn) {
    SkPaint p = fillP(withAlpha(fCol, 0.65f));
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1);
    c->drawRRect(SkRRect::MakeRectXY(b, r, r), p);
  }
  const SkColor m = fOn ? ink(x.th) : fCol;
  if (fStar) drawBrowserStar(c, {13, b.centerY()}, 5.5f, m, true);
  else drawTagDot(c, {13, b.centerY()}, 4, m, true);
}
bool MarkTab::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind != PointerEvent::Down) return false;
  if (e.button == 1) { if (onRight) onRight(); return true; }
  if (e.button != 0) return false;
  if (e.clicks >= 2 && onName) { rename(); return true; }
  if (fClick) fClick();
  return true;
}
bool MarkTab::key(const KeyEvent& e) {
  if (renaming()) {
    if (e.down && e.key == Key::Escape) { named(false); return true; }
    return false;
  }
  if (!e.down || (e.key != Key::Enter && e.key != Key::Space)) return false;
  if (fClick) fClick();
  return true;
}

}  // namespace fn::dev
