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
constexpr float kPicW = 52, kPicH = 30;  // every row's picture: an instrument's emblem as large as an effect's picture (Ilja, 24 Dec 2026)
SkPaint fillP(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
}  // namespace

float browseWords(SkCanvas* c, const Ctx& x, const std::string& s, float px, float cy, float w, float size, SkColor col, int weight, int align) {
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

// ------------------------------------------------------------------------------------------------- ItemPics
// the device's own picture, drawn at twice the size in a list so its lines get thinner with it, and kept as drawing
// commands; a sample: its wave
void ItemPics::draw(SkCanvas* c, const Ctx& x, const BrowseItem& it, const SkRect& pic, bool row) {
  if (const uint64_t v = version ? version() : 0; v != fV) { fPics.clear(); fV = v; }
  if (fTheme != x.th.id) { fPics.clear(); fTheme = x.th.id; }
  if (it.kind == BrowseItem::Own && own && own(c, x, it, pic)) return;
  if (it.kind == BrowseItem::Saved && it.defs.size() > 1) {  // a chain: its first devices beside each other
    const int n = (int)std::min<size_t>(it.defs.size(), row ? 2 : 3);
    const float w = (pic.width() - (float)(n - 1)) / (float)n;
    for (int i = 0; i < n; ++i) {
      BrowseItem one;
      one.def = it.defs[(size_t)i];
      draw(c, x, one, SkRect::MakeXYWH(pic.left() + (float)i * (w + 1), pic.top(), w, pic.height()), row);
    }
    return;
  }
  const float rad = markCorner(3);
  const SkRRect rr = SkRRect::MakeRectXY(pic, rad, rad);
  if (it.def) {
    const float k = pic.width() >= 104 && !it.def->plug() ? 1.f : 2.f;  // (a plug-in: enough pixels for a retina screen)
    const Preset* own = nullptr;  // a large one of an effect's preset shows its own curve
    if (!row && !it.def->inst && it.kind == BrowseItem::Preset)
      for (auto& p : it.def->presets) if (p.id == it.preset) { own = &p; break; }
    if (fPics.size() > 600) fPics.clear();
    sk_sp<SkPicture>& pc = fPics[(own ? it.key : (it.def->inst ? "i:" : "f:") + it.def->type) + "@" + std::to_string((int)pic.width()) + "x" + std::to_string((int)pic.height())];
    if (!pc) {
      DeviceState st = DeviceState::fresh(*it.def, "card");
      if (own) st.apply(*it.def, *own);
      else if (!it.def->inst && !it.def->presets.empty()) st.apply(*it.def, it.def->presets[0]);
      SkPictureRecorder rec;
      const SkRect r = SkRect::MakeWH(pic.width() * k, pic.height() * k);
      PicArgs a{*it.def, st, it.def->color, x.th, true};
      a.sign = !own;  // a preset's picture shows that preset's own curve
      drawPicture(rec.beginRecording(r), r, a);
      pc = rec.finishRecordingAsPicture();
    }
    c->save();
    c->clipRRect(rr, true);
    c->translate(pic.left(), pic.top());
    c->scale(1 / k, 1 / k);
    c->drawPicture(pc);
    c->restore();
    return;
  }
  c->drawRRect(rr, fillP(x.th.flat ? x.th.well : withAlpha(x.th.ink, 0.06f)));
  const SkPaint p = fillP(withAlpha(x.th.accent, 0.85f));
  const float bw = (pic.width() - 4) / std::max<size_t>(it.peaks.size(), 1);
  for (size_t k = 0; k < it.peaks.size(); ++k) {
    const char ch = it.peaks[k];
    const float h = std::max(0.5f, (ch >= 'a' ? ch - 'a' + 10 : ch - '0') / 35.f * (pic.height() - 4) / 2);
    c->drawRect(SkRect::MakeXYWH(pic.left() + 2 + k * bw, pic.centerY() - h, std::max(0.6f, bw - 0.2f), 2 * h), p);
  }
}

// ------------------------------------------------------------------------------------------------- BrowseList
void BrowseList::setView(BrowseView v, float size) {
  if (v == fView && size == fSize) return;
  again([&] {
    if (v != fView) fOff = 0;
    fView = v;
    fSize = size;
  });
}

// other places for the same things: what is selected stays so
void BrowseList::again(const std::function<void()>& change) {
  const BrowseItem* it = at(fSel);
  const std::string kept = it ? it->key : "";
  change();
  fHot = fHotHead = fSel = -1;
  fW = 0;
  place();
  if (!kept.empty()) fSel = find(kept);
  invalidate();
  relayout();
}

int BrowseList::find(const std::string& key) const {
  for (int i = 0; i < (int)fFlat.size(); ++i) if (at(i)->key == key) return i;
  return -1;
}

void BrowseList::set(std::vector<Section> s) {
  fS = std::move(s);
  fSel = fHot = fHotHead = -1;
  fW = fOff = 0;
  place();
  invalidate();
  relayout();
}

std::vector<TableColumns::Slot> TableColumns::slots(float w) const {
  constexpr float kName = 170, kText = 120, kPad = 12;  // the least the name and a free column get; the room between two
  std::vector<int> on;
  for (int i = 0; i < (int)all.size(); ++i) if (!i || !all[(size_t)i].off) on.push_back(i);
  const float room = w - 8 - (marks ? kMarks : 0);
  auto least = [&] {
    float s = 0;
    for (int i : on) s += (all[(size_t)i].w > 0 ? all[(size_t)i].w : i ? kText : kName) + kPad;
    return s;
  };
  while (on.size() > 1 && least() > room) on.pop_back();  // too narrow for all of them: the last ones go first
  float left = room, parts = 0;
  for (int i : on) {
    left -= kPad;
    if (all[(size_t)i].w > 0) left -= all[(size_t)i].w;
    else parts += i ? 1.5f : 1;
  }
  std::vector<TableColumns::Slot> o;
  float x = 0;
  for (int i : on) {
    const float cw = all[(size_t)i].w > 0 ? std::min(all[(size_t)i].w, room - kPad) : std::max(40.f, left * (i ? 1.5f : 1) / parts);
    o.push_back({i, x, cw});
    x += cw + kPad;
  }
  return o;
}

void BrowseList::foldAll(bool on) {
  again([&] {
    fFold.clear();
    if (on) for (auto& s : fS) fFold.insert(s.name);
  });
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

float BrowseList::cellW() const {
  if (fView == BrowseView::List) return fW - 8;
  if (fView == BrowseView::Pictures) return cardNow().width();  // cards keep the size that was asked for
  return (fW - 8 - (fCols - 1) * colGap()) / fCols;
}

// where every row stands, for the width there is
void BrowseList::place() {
  const float w = frame().width() > 1 ? bounds().width() : 900;
  if (fW == w) return;
  fW = w;
  const float cw = fView == BrowseView::Overview ? kCol : cardNow().width(), g = colGap();
  fCols = fView == BrowseView::List ? 1 : std::max(1, (int)((w - 8 + g) / (cw + g)));
  fFlat.clear();
  fTop.clear();
  fFirst.clear();
  float y = 0;
  const bool strip = fView == BrowseView::Gallery;
  for (size_t s = 0; s < fS.size(); ++s) {
    fTop.push_back(y);  // (Gallery: how far from the left)
    fFirst.push_back((int)fFlat.size());
    const int n = shown(s);
    for (int i = 0; i < n; ++i) fFlat.push_back({(int)s, i, strip ? 0 : i / fCols, strip ? i : i % fCols});
    y += strip ? n * (cw + g) + 14 : kHead + std::ceil(n / (float)fCols) * line() + 8;
  }
  fOff = std::clamp(fOff, 0.f, most());
  height(strip ? stripHeight() : std::max(y, 1.f));
}

float BrowseList::most() const {
  if (fView != BrowseView::Gallery || fS.empty()) return 0;
  return std::max(0.f, fTop.back() + (float)fS.back().items.size() * (cardNow().width() + colGap()) - fW);
}

SkRect BrowseList::row(int i) const {
  if (i < 0 || i >= (int)fFlat.size()) return SkRect::MakeEmpty();
  const Place& p = fFlat[(size_t)i];
  const float g = colGap(), w = cellW();
  if (fView == BrowseView::Gallery) return SkRect::MakeXYWH(fTop[(size_t)p.s] + p.col * (cardNow().width() + g) - fOff, kHead, cardNow().width(), cardNow().height());
  return SkRect::MakeXYWH(p.col * (w + g), fTop[(size_t)p.s] + kHead + p.line * line(), w, line() - (fView == BrowseView::List ? 0 : fView == BrowseView::Overview ? 2 : 6));
}
SkRect BrowseList::star(int i) const {
  if (!cols.marks) return SkRect::MakeEmpty();
  const SkRect r = row(i);
  return rows() ? SkRect::MakeXYWH(r.right() - 22, r.centerY() - 11, 22, 22) : SkRect::MakeXYWH(r.right() - 24, r.top() + 4, 20, 20);
}
SkRect BrowseList::dot(int i) const {
  if (!cols.marks) return SkRect::MakeEmpty();
  const SkRect s = star(i);
  const BrowseItem* it = at(i);
  const float more = it ? tagDotsWidth(it->tags) : 0;
  return SkRect::MakeLTRB(s.left() - 20 - more, s.top(), s.left(), s.bottom());
}

int BrowseList::hit(SkPoint p) const {
  const float g = colGap(), w = fView == BrowseView::Gallery ? cardNow().width() : cellW();
  if (fView == BrowseView::Gallery) p.fX += fOff;
  for (size_t s = fS.size(); s-- > 0;) {
    if ((fView == BrowseView::Gallery ? p.x() : p.y()) < fTop[s]) continue;
    int i;
    if (fView == BrowseView::Gallery) i = (int)((p.x() - fTop[s]) / (w + g));
    else {
      if (p.y() < fTop[s] + kHead) return -1;
      const int ln = (int)std::floor((p.y() - fTop[s] - kHead) / line()), col = (int)(p.x() / (w + g));
      if (col >= fCols || p.x() < 0) return -1;
      i = ln * fCols + col;
    }
    if (i >= shown(s)) return -1;
    const int f = fFirst[s] + i;
    return row(f).contains(p.x() - (fView == BrowseView::Gallery ? fOff : 0), p.y()) ? f : -1;
  }
  return -1;
}

int BrowseList::head(SkPoint p) const {
  if (fView == BrowseView::Gallery || p.x() < 0 || p.x() > fW - 8) return -1;
  for (size_t s = 0; s < fS.size(); ++s) if (p.y() >= fTop[s] && p.y() < fTop[s] + kHead) return (int)s;
  return -1;
}

void BrowseList::reveal(int i) {
  if (fView != BrowseView::Gallery || i < 0) return;
  const SkRect r = row(i);
  const float to = r.left() < 0 ? fOff + r.left() - 40 : r.right() > fW - 8 ? fOff + r.right() - fW + 48 : fOff;
  if (const float o = std::clamp(to, 0.f, most()); o != fOff) { fOff = o; invalidate(); }
}

bool BrowseList::scroll(const ScrollEvent& e, SkPoint) {
  if (fView != BrowseView::Gallery) return false;
  const float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
  if (const float o = std::clamp(fOff - d, 0.f, most()); o != fOff) { fOff = o; fHot = -1; invalidate(); }
  return true;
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
  if (dx || fView == BrowseView::Gallery) { const int k = fSel + (dx ? dx : dy); return k >= 0 && k < n ? k : -1; }
  const Place p = fFlat[(size_t)fSel];
  auto lines = [&](int s) { return (shown((size_t)s) + fCols - 1) / fCols; };
  int s = p.s, ln = p.line + dy;
  if (ln < 0) { do --s; while (s >= 0 && !lines(s)); if (s < 0) return -1; ln = lines(s) - 1; }
  else if (ln >= lines(s)) { do ++s; while (s < (int)fS.size() && !lines(s)); if (s >= (int)fS.size()) return -1; ln = 0; }
  return fFirst[(size_t)s] + std::min(ln * fCols + p.col, shown((size_t)s) - 1);
}

void BrowseList::mark(const std::string& key, bool fav, unsigned tags) {
  for (size_t s = 0; s < fS.size(); ++s)
    for (size_t i = 0; i < fS[s].items.size(); ++i) {
      BrowseItem& it = fS[s].items[i];
      if (it.key != key) continue;
      it.fav = fav;
      it.tags = tags;
      if ((int)i < shown(s)) invalidate(row(fFirst[s] + (int)i));
    }
}

void BrowseList::paint(SkCanvas* c, const Ctx& x) {
  SkRect clip = SkRect::MakeEmpty();
  c->getLocalClipBounds(&clip);
  const bool strip = fView == BrowseView::Gallery;
  const std::vector<TableColumns::Slot> slot = fView == BrowseView::List ? cols.slots(fW) : std::vector<TableColumns::Slot>();
  for (size_t s = 0; s < fS.size(); ++s) {
    const Section& S = fS[s];
    const int n = shown(s);
    int from, end;
    if (strip) {
      const float l = fTop[s] - fOff, step = cardNow().width() + colGap(), r = l + (float)n * step;
      if (r < clip.left() || l > clip.right()) continue;
      from = std::max(0, (int)std::floor((clip.left() - l) / step));
      end = std::min(n, (int)std::floor((clip.right() - l) / step) + 1);
      if (clip.top() < kHead) {  // its name stays in sight as long as something of it is
        const float hx = std::min(std::max(l, 0.f), std::max(l, r - 90));
        c->drawCircle(hx + 8, 13, 3.5f, fillP(S.color));
        browseWords(c, x, S.name + "  " + std::to_string(S.items.size()), hx + 17, 13, r - hx - 24, x.th.fs1, x.th.lab, 600);
      }
    } else {
      const float bottom = s + 1 < fS.size() ? fTop[s + 1] : bounds().height();
      if (bottom < clip.top() || fTop[s] > clip.bottom()) continue;
      if (fTop[s] + kHead > clip.top()) {
        const float cy = fTop[s] + 13;
        const bool hot = (int)s == fHotHead;
        c->drawCircle(8, cy, 3.5f, fillP(S.color));
        const float w = browseWords(c, x, S.name, 17, cy, fW - 90, x.th.fs1, hot ? x.th.ink : x.th.lab, 600);
        const float nw = browseWords(c, x, std::to_string(S.items.size()), 17 + w + 7, cy, 50, x.th.fs1, x.th.mut);
        if (hot || !n) {  // folded: the arrow points at it; open: down
          SkPathBuilder b;
          const float ax = 17 + w + 7 + nw + 12;
          if (n) b.moveTo(ax - 3.5f, cy - 2).lineTo(ax, cy + 2).lineTo(ax + 3.5f, cy - 2);
          else b.moveTo(ax - 2, cy - 3.5f).lineTo(ax + 2, cy).lineTo(ax - 2, cy + 3.5f);
          SkPaint p = fillP(hot ? x.th.ink : x.th.mut);
          p.setStyle(SkPaint::kStroke_Style);
          p.setStrokeWidth(1.4f);
          c->drawPath(b.detach(), p);
        }
      }
      from = std::max(0, (int)std::floor((clip.top() - fTop[s] - kHead) / line())) * fCols;
      end = std::min(n, ((int)std::floor((clip.bottom() - fTop[s] - kHead) / line()) + 1) * fCols);
    }
    for (int i = from; i < end; ++i) {
      const int f = fFirst[s] + i;
      const SkRect r = row(f);
      if (r.right() < clip.left() || r.left() > clip.right()) continue;
      const BrowseItem& it = S.items[(size_t)i];
      const bool sel = f == fSel, hot = f == fHot;
      const bool list = rows();
      if (fView == BrowseView::List && i % 2) c->drawRect(r, fillP(withAlpha(x.th.ink, 0.025f)));  // every other line, so the eye keeps it over a wide list
      if (x.th.flat) {
        if (!list) c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5)), fillP(x.th.strip));  // a card
        drawBrowseRow(c, x.th, r, sel, hot);
      } else if (sel || hot || !list) {
        c->drawRRect(SkRRect::MakeRectXY(r, 5, 5), fillP(sel ? withAlpha(x.th.accent, 0.24f) : withAlpha(x.th.ink, hot ? 0.09f : 0.035f)));
      }
      auto drawMarks = [&] {
        if (!cols.marks) return;
        const SkPoint o{star(f).left() - 10, star(f).centerY()};
        if (it.tags) drawTagDots(c, o, 4.5f, it.tags);
        else if (hot) drawTagDot(c, o, 4.5f, withAlpha(x.th.ink, 0.5f), false);
        if (it.fav || hot) drawBrowserStar(c, star(f).center(), 5.5f, it.fav ? kStarCol : withAlpha(x.th.ink, 0.6f), it.fav);
      };
      auto logo = [&](const SkRect& at) { return it.def && it.kind != BrowseItem::Saved && !it.def->inst && drawFxLogo(c, at, it.def->type, it.def->color); };
      if (!list) {  // a card: the picture, under it the name and where it comes from
        const bool big = !strip && tall(fSize);
        const float foot = big ? 36 : 25;
        fPics->draw(c, x, it, SkRect::MakeLTRB(r.left() + 4, r.top() + 4, r.right() - 4, r.bottom() - foot), false);
        // an effect's logo stands before its name
        const float lg = logo(SkRect::MakeXYWH(r.left() + 4, r.bottom() - foot + (big ? 3 : 4.5f), 16, 16)) ? 20 : 0;
        browseWords(c, x, it.name, r.left() + 5 + lg, r.bottom() - foot + (big ? 11 : 12.5f), r.width() - 11 - lg, x.th.fs1, x.th.ink, sel ? 600 : 500);
        if (big) browseWords(c, x, it.sub, r.left() + 6, r.bottom() - 9, r.width() - 12, x.th.fs1, x.th.mut);
        if (sel && !x.th.flat) {
          SkPaint p = fillP(x.th.accent);
          p.setStyle(SkPaint::kStroke_Style);
          p.setStrokeWidth(1.5f);
          c->drawRRect(SkRRect::MakeRectXY(r.makeInset(.75f, .75f), 5, 5), p);
        }
        if (cols.marks && (it.tags || it.fav || hot)) {  // the marks stand on the picture: on a dark plate, so they show on any
          const float left = it.tags || hot ? star(f).left() - 18 - tagDotsWidth(it.tags) : star(f).left() + 2;
          const float rad = markCorner(8);
          c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(left, star(f).top() + 2, star(f).right() - 1, star(f).bottom() - 2), rad, rad), fillP(withAlpha(SK_ColorBLACK, x.th.light ? 0.4f : 0.55f)));
        }
        drawMarks();
        continue;
      }
      const bool line1 = fView == BrowseView::List;
      const float pw = line1 ? 38 : kPicW, ph = line1 ? 22 : kPicH, ls = line1 ? 16 : 18;
      const SkRect pic = SkRect::MakeXYWH(r.left() + 3, r.centerY() - ph / 2, pw, ph);
      fPics->draw(c, x, it, pic, true);
      const float lg = logo(SkRect::MakeXYWH(pic.right() + 7, r.centerY() - ls / 2, ls, ls)) ? ls + 6 : 0;
      const float tx = pic.right() + 8 + lg;
      if (line1) {
        for (const TableColumns::Slot& k : slot) {
          if (!k.col) { browseWords(c, x, it.name, tx, r.centerY(), k.w - tx, x.th.fs2, x.th.ink, sel ? 600 : 400); continue; }
          if (cell) browseWords(c, x, cell(it, k.col), k.x, r.centerY(), k.w, x.th.fs1, x.th.lab, 400, cols.all[(size_t)k.col].right ? 2 : 0);
        }
      } else {
        const float room = r.right() - 46 - tagDotsWidth(it.tags) - tx;
        const float w = browseWords(c, x, it.name, tx, r.centerY(), room, x.th.fs2, x.th.ink, sel ? 600 : 400);
        if (room - w > 34) browseWords(c, x, it.sub, tx + w + 10, r.centerY(), room - w - 10, x.th.fs1, x.th.mut, 400, 2);
      }
      drawMarks();
    }
  }
  if (strip && most() > 0) {  // how far along it is
    const float w = fW - 8, k = std::max(30.f, w * fW / (fW + most()));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH((w - k) * fOff / most(), bounds().height() - 4, k, 3), 1.5f, 1.5f), fillP(withAlpha(x.th.ink, 0.22f)));
  }
}

bool BrowseList::pointer(const PointerEvent& e, SkPoint p) {
  if (const int phase = fGrab.step(e)) { if (onDrag) onDrag(fHeld, phase, {e.x, e.y}); return true; }
  if (std::exchange(fGrab.let, false) && onLet) onLet();
  const int i = hit(p);
  const int h = i < 0 ? head(p) : -1;
  if (e.kind == PointerEvent::Move) {
    if (h != fHotHead) { fHotHead = h; invalidate(); }
    if (i != fHot || i < 0) {
      if (fHot >= 0) invalidate(row(fHot));
      fHot = i;
      if (fHot >= 0) invalidate(row(fHot));
      const BrowseItem* it = at(i);
      tip = it ? it->name + (it->sub.empty() ? "" : " \xC2\xB7 " + it->sub) + (it->group.empty() ? "" : " \xC2\xB7 " + it->group) : "";
      cursor = it || h >= 0 ? Cursor::Point : Cursor::None;
    }
    return false;
  }
  if (e.kind == PointerEvent::Down && e.button == 0 && h >= 0) {  // a heading: folds its section; with Alt all of them
    const std::string name = fS[(size_t)h].name;
    const bool fold = !folded(name);
    if (e.mods & kAlt) { foldAll(fold); return true; }
    again([&] { if (fold) fFold.insert(name); else fFold.erase(name); });
    return true;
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
  if (hovered() || (fHot < 0 && fHotHead < 0)) return;
  if (fHotHead >= 0) invalidate(); else invalidate(row(fHot));
  fHot = fHotHead = -1;
}

std::string BrowseList::helpAt(SkPoint p, SkRect* area) const {
  const int i = hit(p);
  if (i < 0) return head(p) >= 0 ? "Click a heading to fold what is under it. Alt-click folds or opens all of them" : "";
  if (area) *area = row(i);
  if (star(i).contains(p.x(), p.y())) { if (area) *area = star(i); return "The star makes it a favourite: it is then in the Favourites tab too"; }
  if (dot(i).contains(p.x(), p.y())) { if (area) *area = dot(i); return "The dot gives it colour tags, as many as you like: it is then in their tabs too"; }
  return !help.empty() ? help : "Click tries a device on the track, double-click keeps it. Right-click: favourite, tags";
}

// ------------------------------------------------------------------------------------------------- TableHead
SkRect TableHead::name(int col) const {
  const auto S = fT->slots(bounds().width());
  for (size_t i = 0; i < S.size(); ++i)
    if (S[i].col == col) return SkRect::MakeLTRB(S[i].x, 0, i + 1 < S.size() ? S[i + 1].x - 6 : S[i].x + S[i].w, bounds().height());
  if (col == kStar && fT->marks) return SkRect::MakeXYWH(bounds().width() - 30, 0, 22, bounds().height());
  return SkRect::MakeEmpty();
}
int TableHead::at(SkPoint p) const {
  for (auto& s : fT->slots(bounds().width())) if (name(s.col).contains(p.x(), p.y())) return s.col;
  return name(kStar).contains(p.x(), p.y()) ? kStar : -1;
}
int TableHead::edge(SkPoint p) const {
  for (auto& s : fT->slots(bounds().width())) if (std::fabs(p.x() - (s.x + s.w + 6)) < 4) return s.col;
  return -1;
}
Cursor TableHead::cursorAt(SkPoint p, uint32_t) const {
  if (fPull >= 0 || edge(p) >= 0) return Cursor::SizeH;
  const int k = at(p);
  return k == kStar || (k >= 0 && fT->all[(size_t)k].sorts) ? Cursor::Point : Cursor::None;
}

void TableHead::paint(SkCanvas* c, const Ctx& x) {
  const float w = bounds().width(), cy = bounds().height() / 2 - 1;
  c->drawRect(SkRect::MakeXYWH(0, bounds().height() - 1, w - 8, 1), fillP(x.th.line));
  auto arrow = [&](float ax) {
    SkPathBuilder b;
    const float d = fBack ? -1.8f : 1.8f;  // down: A to Z, the most first
    b.moveTo(ax - 3.5f, cy - d).lineTo(ax, cy + d).lineTo(ax + 3.5f, cy - d);
    SkPaint p = fillP(x.th.accent);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.5f);
    c->drawPath(b.detach(), p);
  };
  const auto S = fT->slots(w);
  for (size_t i = 0; i < S.size(); ++i) {
    const auto& s = S[i];
    const auto& col = fT->all[(size_t)s.col];
    const bool on = s.col == fCol, hot = s.col == fHot && col.sorts;
    const float in = s.col ? 0 : lead + 5, room = s.w - (on ? 14 : 0) - (s.col ? 0 : lead), px = s.x + in;
    const float tw = browseWords(c, x, col.name, px, cy, room, x.th.fs1, on || hot ? x.th.ink : x.th.mut, on ? 600 : 500, col.right ? 2 : 0);
    if (on) arrow(col.right ? s.x + s.w - 6 : px + tw + 9);
    if (i + 1 < S.size() || s.w < w - 80) c->drawRect(SkRect::MakeXYWH(s.x + s.w + 5.5f, 4, 1, bounds().height() - 10), fillP(x.th.line));
  }
  if (fT->marks) drawBrowserStar(c, {name(kStar).centerX(), cy}, 5, fCol == kStar ? x.th.accent : fHot == kStar ? x.th.ink : x.th.mut, fCol == kStar);
}

bool TableHead::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move) {
    if (fPull >= 0) { if (onWidth) onWidth(fPull, std::max(fPull ? 40.f : 90.f, fPullW + p.x() - fPullX), false); return true; }
    if (const int h = edge(p) >= 0 ? -1 : at(p); h != fHot) { fHot = h; invalidate(); }
    return false;
  }
  if (e.kind == PointerEvent::Up) {
    if (fPull < 0) return false;
    if (onWidth) onWidth(fPull, std::max(fPull ? 40.f : 90.f, fPullW + p.x() - fPullX), true);
    fPull = -1;
    return true;
  }
  if (e.kind != PointerEvent::Down) return false;
  if (e.button == 1) { const SkRect w = winRect(); if (onMenu) onMenu({w.left() + p.x() * winScale(), w.top() + p.y() * winScale()}); return true; }
  if (e.button != 0) return false;
  if (const int k = edge(p); k >= 0) {
    if (e.clicks >= 2) { if (onWidth) onWidth(k, 0, true); return true; }
    fPull = k;
    fPullX = p.x();
    for (auto& s : fT->slots(bounds().width())) if (s.col == k) fPullW = s.w;
    return true;
  }
  const int k = at(p);
  if (k >= 0 && (k == kStar || fT->all[(size_t)k].sorts) && onSort) onSort(k);
  return k >= 0;
}

std::string TableHead::helpAt(SkPoint p, SkRect* area) const {
  if (edge(p) >= 0) return "Drag it: this column gets wider or narrower. Double-click: as wide as it was";
  const int k = at(p);
  if (k < 0) return "";
  if (area) *area = name(k);
  return k == kStar ? "Click: your favourites first" : "Click sorts by this column, once more the other way round. Right-click: which columns there are";
}

void ListScroll::laidOut() {  // the content's new height is in Yoga, its frame comes after this
  const float most = std::max(0.f, YGNodeLayoutGetHeight(content()->node()) - bounds().height());
  if (-scrollOff.y() > most) scrollOff.fY = -most;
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
    browseWords(c, x, r.name, tx, b.centerY(), b.width() - tx - 34, x.th.fs1, browsePlaceInk(x.th, on, x.th.lab), on ? 600 : 400);
    browseWords(c, x, std::to_string(r.n), b.right() - 34, b.centerY(), 30, x.th.fs1, on && x.th.flat ? withAlpha(x.th.onAccent, 0.8f) : x.th.mut, 400, 2);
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
  fName->setHidden(fBrief);
  fN->setHidden(fBrief);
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
void MarkTab::setBrief(bool on) {
  if (on == fBrief) return;
  fBrief = on;
  fName->setHidden(on || renaming());
  fN->setHidden(on || renaming());
  YGNodeStyleSetPadding(node(), YGEdgeLeft, on ? 20 : 23);
  YGNodeStyleSetPadding(node(), YGEdgeRight, on ? 0 : 11);
  minWidth(on ? 20 : 30);
  relayout();
  invalidate();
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
  const float at = fBrief && !renaming() ? b.centerX() : 13;
  if (fStar) drawBrowserStar(c, {at, b.centerY()}, 5.5f, m, true);
  else drawTagDot(c, {at, b.centerY()}, 4, m, true);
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
