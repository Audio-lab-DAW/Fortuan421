// Fortuan Native: the Browser's Columns (see browser_columns.h).
#include "devices/browser_columns.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/ui/menu_icons.h"
#include "devices/browse_part.h"
#include "devices/fx_cards.h"
#include "devices/tags.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using namespace fn::ui;

void ColumnsView::clear() {
  fCols.clear();
  fLevel = 0;
  fOff = 0;
  fFirst = 0;
  fHotL = fHotI = -1;
  invalidate();
}

std::vector<const ColNode*> ColumnsView::path() const {
  std::vector<const ColNode*> p;
  for (auto& k : fCols) {
    if (k.sel < 0) break;
    p.push_back(&k.nodes[(size_t)k.sel]);
  }
  return p;
}

const ColNode* ColumnsView::current() const {
  for (int l = std::min(fLevel, levels() - 1); l >= 0; --l)
    if (const Col& k = fCols[(size_t)l]; k.sel >= 0) return &k.nodes[(size_t)k.sel];
  return nullptr;
}

void ColumnsView::fill(int level) {
  fCols.resize((size_t)level + 1);
  const Col& k = fCols[(size_t)level];
  if (k.sel < 0 || !k.nodes[(size_t)k.sel].more || !ask) return;
  Col next;
  next.nodes = ask(path());
  fCols.push_back(std::move(next));
}

void ColumnsView::reset() {
  if (!ask) return;
  struct Was { std::string name; float off; };
  std::vector<Was> was;
  for (auto& k : fCols) was.push_back({k.sel >= 0 ? k.nodes[(size_t)k.sel].it.key + "\n" + k.nodes[(size_t)k.sel].name : "", k.off});
  const int level = fLevel, first = fFirst;
  const float off = fOff;
  fCols.assign(1, Col());
  fCols[0].nodes = ask({});
  fLevel = 0;
  for (size_t l = 0; l < was.size() && l < fCols.size(); ++l) {
    Col& k = fCols[l];
    k.off = std::clamp(was[l].off, 0.f, mostY(k));
    if (was[l].name.empty()) break;
    for (size_t i = 0; i < k.nodes.size(); ++i) if (k.nodes[i].it.key + "\n" + k.nodes[i].name == was[l].name) { k.sel = (int)i; break; }
    if (k.sel < 0) break;
    fLevel = std::min((int)l, level);
    fill((int)l);
  }
  fOff = std::clamp(off, 0.f, mostX());
  fFirst = std::clamp(first, 0, std::max(0, levels() - fit()));
  fHotL = fHotI = -1;
  invalidate();
}

void ColumnsView::put(int level, std::vector<ColNode> nodes) {
  if (level < 0 || level >= levels()) return;
  fCols[(size_t)level].nodes = std::move(nodes);
  fCols[(size_t)level].sel = -1;
  invalidate();
}

void ColumnsView::setSlim(bool on) {
  if (on == fSlim) return;
  fSlim = on;
  fFirst = 0;
  fHotL = fHotI = -1;
  fHotBack = false;
  fReveal = true;  // (the width comes with the next layout)
  wakeAt(now());
  invalidate();
}

std::vector<std::string> ColumnsView::steps() const {
  std::vector<std::string> v;
  if (!root.empty()) v.push_back(root);
  for (int l = 0; l < fFirst; ++l) if (const Col& k = fCols[(size_t)l]; k.sel >= 0) v.push_back(k.nodes[(size_t)k.sel].name);
  return v;
}

void ColumnsView::goBack() { goTo(fFirst - 1); }
void ColumnsView::goTo(int first) {
  if (!backTo() || first < 0 || first >= fFirst) return;
  fFirst = first;
  fHotStep = -1;
  fLevel = std::min(fLevel, fFirst);  // the keys go on in the column that came back
  fHotL = fHotI = -1;
  for (Col& k : fCols) k.off = std::clamp(k.off, 0.f, mostY(k));
  invalidate();
  if (onBack) onBack();
}

// the chosen row and the column after it in sight
void ColumnsView::reveal(bool in) {
  if (fCols.empty()) return;
  if (bounds().width() < 2) { fReveal = true; return; }
  if (fSlim) {
    const int last = std::min(levels() - 1, fLevel + (in ? 1 : 0));
    fFirst = std::clamp(fFirst, std::max(0, last - fit() + 1), std::max(0, in ? last : fLevel));
    fFirst = std::clamp(fFirst, 0, std::max(0, levels() - fit()));
  }
  for (auto& k : fCols) {
    if (k.sel >= 0) {
      const float y = 2 + k.sel * kRow;
      if (y < k.off) k.off = y - 2;
      else if (y + kRow > k.off + high()) k.off = y + kRow + 2 - high();
    }
    k.off = std::clamp(k.off, 0.f, mostY(k));
  }
  const int last = std::min(levels() - 1, fLevel + 1);
  if ((float)(last + 1) * fW > fOff + bounds().width()) fOff = (float)(last + 1) * fW - bounds().width();
  if ((float)fLevel * fW < fOff) fOff = (float)fLevel * fW;
  fOff = std::clamp(fOff, 0.f, mostX());
}

void ColumnsView::laidOut() {
  if (fReveal) wakeAt(now());
  else if (fSlim) fFirst = std::clamp(fFirst, 0, std::max(0, levels() - fit()));
  else fOff = std::clamp(fOff, 0.f, mostX());
}
void ColumnsView::wake(double) { if (fReveal) { fReveal = false; reveal(false); invalidate(); } }

bool ColumnsView::open(int level, int i, bool tell) {
  if (level < 0 || level >= levels() || i < 0 || i >= (int)fCols[(size_t)level].nodes.size() || fCols[(size_t)level].nodes[(size_t)i].note) return false;
  Col& k = fCols[(size_t)level];
  fLevel = level;
  if (k.sel != i || levels() > level + 2) {
    k.sel = i;
    fill(level);
  } else if (level + 1 < levels()) fCols[(size_t)level + 1].sel = -1;  // back to this column: nothing is chosen after it
  const ColNode& n = fCols[(size_t)level].nodes[(size_t)i];
  reveal(n.more && !n.stay);
  invalidate();
  if (tell && onPick) onPick(ColNode(fCols[(size_t)level].nodes[(size_t)i]), 1);
  return true;
}

bool ColumnsView::openPath(const std::vector<std::string>& names) {
  if (fCols.empty()) reset();
  for (size_t l = 0; l < names.size(); ++l) {
    if ((int)l >= levels()) return false;
    int at = -1;
    const auto& n = fCols[l].nodes;
    for (size_t i = 0; i < n.size(); ++i) if (n[i].name == names[l]) { at = (int)i; break; }
    if (at < 0 || !open((int)l, at, false)) return false;
  }
  return true;
}

bool ColumnsView::step(int dx, int dy) {
  if (fCols.empty()) return false;
  if (fSlim && fFirst > fLevel) {  // a click went in already: the keys go on in the column that shows
    if (dx < 0) { goBack(); return true; }
    return !fCols[(size_t)fFirst].nodes.empty() && slimOpen(fFirst, std::max(0, fCols[(size_t)fFirst].sel));
  }
  Col& k = fCols[(size_t)std::min(fLevel, levels() - 1)];
  if (dy) {
    const int n = (int)k.nodes.size(), i = k.sel < 0 ? 0 : k.sel + dy;
    return i >= 0 && i < n && slimOpen(fLevel, i);
  }
  if (dx > 0) return k.sel >= 0 && fLevel + 1 < levels() && !fCols[(size_t)fLevel + 1].nodes.empty() && slimOpen(fLevel + 1, std::max(0, fCols[(size_t)fLevel + 1].sel));
  return fLevel > 0 && slimOpen(fLevel - 1, fCols[(size_t)fLevel - 1].sel);
}

// the arrow keys choose a row and stay in its column; only a click goes in at once
bool ColumnsView::slimOpen(int level, int i, bool tell) {
  const int first = fFirst;
  if (!open(level, i, tell)) return false;
  if (fSlim) {
    fFirst = first;
    reveal(false);
    invalidate();
  }
  return true;
}

void ColumnsView::mark(const std::string& key, bool fav, unsigned tags) {
  for (auto& k : fCols) for (auto& n : k.nodes) if (n.item && n.it.key == key) { n.it.fav = fav; n.it.tags = tags; }
  invalidate();
}

SkRect ColumnsView::row(int level, int i) const {
  if (level < 0 || level >= levels()) return SkRect::MakeEmpty();
  return SkRect::MakeXYWH((float)level * colW() - offX(), top() + 2 + i * kRow - fCols[(size_t)level].off, colW() - (fSlim && fit() == 1 ? 0 : 2), kRow);
}
SkRect ColumnsView::arrow(int level, int i) const {
  const SkRect r = row(level, i);
  return !fSlim || r.isEmpty() || !fCols[(size_t)level].nodes[(size_t)i].more ? SkRect::MakeEmpty() : SkRect::MakeLTRB(r.right() - 26, r.top(), r.right(), r.bottom());
}
SkRect ColumnsView::dot(const SkRect& r, const ColNode& n) const {
  const SkRect s = star(r);
  return SkRect::MakeLTRB(s.left() - 20 - tagDotsWidth(n.it.tags), s.top(), s.left(), s.bottom());
}

bool ColumnsView::hit(SkPoint p, int& level, int& i) const {
  level = column(p.x());
  if (level < 0 || level >= levels() || p.y() < top()) return false;
  const Col& k = fCols[(size_t)level];
  i = (int)std::floor((p.y() - top() - 2 + k.off) / kRow);
  return i >= 0 && i < (int)k.nodes.size() && !k.nodes[(size_t)i].note && row(level, i).contains(p.x(), p.y());
}
int ColumnsView::edge(float x) const {
  if (fSlim) return -1;  // they are as wide as the panel gives
  const int l = (int)std::lround((x + fOff) / fW) - 1;
  return l >= 0 && l < levels() && std::fabs((float)(l + 1) * fW - fOff - x - 2) < 4 ? l : -1;
}
Cursor ColumnsView::cursorAt(SkPoint p, uint32_t) const {
  if (fPull >= 0 || edge(p.x()) >= 0) return Cursor::SizeH;
  int l, i;
  return hit(p, l, i) || (backTo() && p.y() < kBack) ? Cursor::Point : Cursor::None;
}

void ColumnsView::paint(SkCanvas* c, const Ctx& x) {
  SkPaint p;
  p.setAntiAlias(true);
  const float H = bounds().height(), W = bounds().width(), cw = colW();
  if (backTo()) {  // where this column belongs, and the way back
    SkPathBuilder b;
    const float cy = kBack / 2;
    b.moveTo(13, cy - 4).lineTo(9, cy).lineTo(13, cy + 4);
    SkPaint q;
    q.setAntiAlias(true);
    q.setStyle(SkPaint::kStroke_Style);
    q.setStrokeWidth(1.5f);
    q.setColor(fHotBack ? x.th.ink : x.th.lab);
    c->drawPath(b.detach(), q);
    const auto s = steps();
    drawPath(c, x, SkRect::MakeLTRB(12, 0, W, kBack), s, fHotStep, fSteps);
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, top(), W, H));
  for (int l = 0; l < levels(); ++l) {
    const Col& k = fCols[(size_t)l];
    const float left = (float)l * cw - offX();
    if (left > W - 1 || left + cw < 1) continue;
    p.setColor(x.th.line);
    if (!fSlim || left + cw < W - 1) c->drawRect(SkRect::MakeXYWH(left + cw - 2, 0, 1, H), p);
    c->save();
    c->clipRect(SkRect::MakeXYWH(left, 0, cw - (fSlim && fit() == 1 ? 0 : 2), H));
    for (int i = std::max(0, (int)((k.off - 2) / kRow)); i < (int)k.nodes.size(); ++i) {
      const SkRect r = row(l, i);
      if (r.top() > H) break;
      const ColNode& n = k.nodes[(size_t)i];
      const bool on = i == k.sel, now = on && l == std::min(fLevel, levels() - 1), hot = l == fHotL && i == fHotI;
      if (now) drawBrowseRow(c, x.th, r, true, hot);
      else if (on) {  // the way there: a quiet mark
        p.setColor(withAlpha(x.th.ink, 0.1f));
        c->drawRect(r, p);
      } else drawBrowseRow(c, x.th, r, false, hot);
      const float cy = r.centerY();
      const SkColor ink = browseInk(x.th, now, x.th.ink), quiet = browseQuiet(x.th, now, x.th.mut);
      if (n.note) { browseWords(c, x, n.name, r.left() + 8, cy, r.width() - 14, x.th.fs1, x.th.mut); continue; }
      float tx = r.left() + 10, end = r.right() - 9;
      if (n.item && n.icon.empty()) {
        const SkRect pic = SkRect::MakeXYWH(r.left() + 8, std::round(cy - 8.5f), 30, 17);
        fPics->draw(c, x, n.it, pic, true);
        tx = pic.right() + 8;
        if (n.it.def && n.it.kind != BrowseItem::Saved && !n.it.def->inst && drawFxLogo(c, SkRect::MakeXYWH(tx - 1, cy - 7.5f, 15, 15), n.it.def->type, n.it.def->color)) tx += 20;
      } else if (!n.icon.empty()) {
        drawGlyph(c, glyphNamed(n.icon), {tx + 6, cy}, n.color ? n.color : browseInk(x.th, now, x.th.lab), 14);
        tx += 20;
      } else if (n.color) {
        p.setColor(n.color);
        c->drawCircle(tx + 3, cy, 3.5f, p);
        tx += 14;
      }
      if (n.more) {
        SkPathBuilder b;
        b.moveTo(end - 4, cy - 3.5f).lineTo(end, cy).lineTo(end - 4, cy + 3.5f);
        SkPaint q;
        q.setAntiAlias(true);
        q.setStyle(SkPaint::kStroke_Style);
        q.setStrokeWidth(1.3f);
        q.setColor(now ? ink : on ? x.th.ink : x.th.mut);
        c->drawPath(b.detach(), q);
        end -= 12;
      }
      const bool own = marks && n.item && (hot || n.it.fav || n.it.tags);
      if (own) {  // the marks stand left of the arrow
        const SkRect at = SkRect::MakeLTRB(r.left(), r.top(), end + 4, r.bottom());
        const SkPoint o{star(at).left() - 10, cy};
        if (n.it.tags) drawTagDots(c, o, 4.5f, n.it.tags);
        else if (hot) drawTagDot(c, o, 4.5f, withAlpha(ink, 0.5f), false);
        if (n.it.fav || hot) drawBrowserStar(c, star(at).center(), 5.5f, n.it.fav ? kStarCol : withAlpha(ink, 0.6f), n.it.fav);
        end = n.it.tags || hot ? dot(at, n).left() : star(at).left();
      } else {
        if (n.n >= 0) end -= drawCount(c, x, end, cy, n.n, true, now) + 8;
        else if (!n.sub.empty()) end -= browseWords(c, x, n.sub, end - 80, cy, 80, x.th.fs1, quiet, 400, 2) + 8;
      }
      browseWords(c, x, n.name, tx, cy, end - tx, x.th.fs2, ink, now ? 600 : 400);
    }
    if (const float most = mostY(k); most > 0) {
      const float V = high(), h = std::max(24.f, V * V / (V + most));
      p.setColor(withAlpha(x.th.ink, 0.2f));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(left + cw - 6, top() + (V - h) * k.off / most, 3, h), 1.5f, 1.5f), p);
    }
    c->restore();
  }
  c->restore();
}

bool ColumnsView::pointer(const PointerEvent& e, SkPoint p) {
  if (fPull >= 0) {
    if (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up) {
      const float w = std::clamp(fPullW + (p.x() - fPullX) / (float)(fPull + 1), 130.f, 420.f);
      fW = w;
      fOff = std::clamp(fOff, 0.f, mostX());
      invalidate();
      if (onColumn) onColumn(w, e.kind == PointerEvent::Up);
      if (e.kind == PointerEvent::Up) fPull = -1;
    }
    return true;
  }
  if (const int phase = fGrab.step(e)) { fGoIn = false; if (onDrag) onDrag(fHeld, phase, {e.x, e.y}); return true; }
  if (std::exchange(fGrab.let, false) && onLet) onLet();
  if (e.kind == PointerEvent::Up && std::exchange(fGoIn, false)) {
    const int first = fFirst;
    reveal(true);
    fSlid = fFirst != first;
    invalidate();
    return true;
  }
  int l = -1, i = -1;
  const bool in = hit(p, l, i);
  if (!in) l = i = -1;
  const bool back = backTo() && p.y() < kBack;
  if (e.kind == PointerEvent::Move) {
    if (const int s = back ? stepAt(p) : -1; back != fHotBack || s != fHotStep) { fHotBack = back; fHotStep = s; invalidate(SkRect::MakeXYWH(0, 0, bounds().width(), kBack)); }
    if (l != fHotL || i != fHotI) {
      fHotL = l;
      fHotI = i;
      tip = in ? nodes(l)[(size_t)i].name + (nodes(l)[(size_t)i].it.sub.empty() ? "" : " \xC2\xB7 " + nodes(l)[(size_t)i].it.sub) : "";
      invalidate();
    }
    return false;
  }
  if (e.kind != PointerEvent::Down) return false;
  if (e.clicks > 1 && fSlid) return true;  // what was pressed first is no longer under the pointer
  fSlid = fGoIn = false;
  if (back && e.button == 0) {  // a step of the line: what is in it; the last one and the arrow: one column back
    const int s = stepAt(p), at = s - (root.empty() ? 0 : 1) + 1;  // the column that shows what is in that step
    goTo(s >= 0 && at < fFirst ? at : fFirst - 1);
    fSlid = true;
    return true;
  }
  if (e.button == 0 && edge(p.x()) >= 0) {
    fPull = edge(p.x());
    fPullX = p.x();
    fPullW = fW;
    return true;
  }
  if (!in) return false;
  const ColNode n = nodes(l)[(size_t)i];  // (a click may ask for other columns)
  SkRect r = row(l, i);
  if (n.stay && e.button == 0 && arrow(l, i).contains(p.x(), p.y())) {  // only looked into: nothing is tried
    slimOpen(l, i, false);
    fGoIn = true;
    if (onBack) onBack();
    return true;
  }
  if (n.more) r.fRight -= 14;
  if (e.button == 1) { open(l, i, false); if (onMenu) onMenu(n, {e.x, e.y}); return true; }
  if (e.button != 0) return false;
  if (marks && n.item && star(r).contains(p.x(), p.y())) { if (onStar) onStar(n); return true; }
  if (marks && n.item && dot(r, n).contains(p.x(), p.y())) {
    const SkRect w = winRect();
    if (onDot) onDot(n, {w.left() + dot(r, n).left() * winScale(), w.top() + r.bottom() * winScale()});
    return true;
  }
  if (e.clicks == 1) {
    if (n.item) { fGrab.down(e); fHeld = n; }
    slimOpen(l, i);
    fGoIn = fSlim && n.more && !n.stay;  // when it is let go: until then it can be dragged away
  } else if (onPick) onPick(n, e.clicks);
  return true;
}

bool ColumnsView::scroll(const ScrollEvent& e, SkPoint p) {
  if (std::fabs(e.dx) > std::fabs(e.dy) || (e.mods & kShift)) {
    if (fSlim) return true;
    const float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
    if (const float o = std::clamp(fOff - d, 0.f, mostX()); o != fOff) { fOff = o; invalidate(); }
    return true;
  }
  const int l = column(p.x());
  if (l < 0 || l >= levels()) return true;
  Col& k = fCols[(size_t)l];
  if (const float o = std::clamp(k.off - e.dy, 0.f, mostY(k)); o != k.off) { k.off = o; fHotL = fHotI = -1; invalidate(); }
  return true;
}

void ColumnsView::hoverChanged() {
  if (hovered() || (fHotL < 0 && !fHotBack)) return;
  fHotL = fHotI = -1;
  fHotBack = false;
  fHotStep = -1;
  invalidate();
}

std::string ColumnsView::helpAt(SkPoint p, SkRect* area) const {
  int l, i;
  if (edge(p.x()) >= 0) return "Drag it: the columns get wider or narrower";
  if (backTo() && p.y() < kBack) { if (area) *area = SkRect::MakeXYWH(0, 0, bounds().width(), kBack); return "Back to the column before"; }
  if (!hit(p, l, i)) return "";
  if (fCols[(size_t)l].nodes[(size_t)i].stay && arrow(l, i).contains(p.x(), p.y())) { if (area) *area = arrow(l, i); return "Show its presets"; }
  if (area) *area = row(l, i);
  return !help.empty() ? help : "Click opens it and tries a device on the track, double-click keeps it. The arrow keys go up, down, in and out";
}

}  // namespace fn::dev
