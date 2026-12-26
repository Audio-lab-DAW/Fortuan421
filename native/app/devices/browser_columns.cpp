// Fortuan Native: the Browser's Columns (see browser_columns.h).
#include "devices/browser_columns.h"

#include <algorithm>
#include <cmath>

#include "core/ui/menu_icons.h"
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
  const int level = fLevel;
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
  fHotL = fHotI = -1;
  invalidate();
}

void ColumnsView::put(int level, std::vector<ColNode> nodes) {
  if (level < 0 || level >= levels()) return;
  fCols[(size_t)level].nodes = std::move(nodes);
  fCols[(size_t)level].sel = -1;
  invalidate();
}

// the chosen row and the column after it in sight
void ColumnsView::reveal() {
  if (fCols.empty()) return;
  if (bounds().width() < 2) { fReveal = true; return; }
  for (auto& k : fCols) {
    if (k.sel >= 0) {
      const float y = 3 + k.sel * kRow;
      if (y < k.off) k.off = y - 3;
      else if (y + kRow > k.off + bounds().height()) k.off = y + kRow + 3 - bounds().height();
    }
    k.off = std::clamp(k.off, 0.f, mostY(k));
  }
  const int last = std::min(levels() - 1, fLevel + 1);
  if ((float)(last + 1) * fW > fOff + bounds().width()) fOff = (float)(last + 1) * fW - bounds().width();
  if ((float)fLevel * fW < fOff) fOff = (float)fLevel * fW;
  fOff = std::clamp(fOff, 0.f, mostX());
}

void ColumnsView::laidOut() { if (fReveal) wakeAt(now()); else fOff = std::clamp(fOff, 0.f, mostX()); }
void ColumnsView::wake(double) { if (fReveal) { fReveal = false; reveal(); invalidate(); } }

bool ColumnsView::open(int level, int i, bool tell) {
  if (level < 0 || level >= levels() || i < 0 || i >= (int)fCols[(size_t)level].nodes.size() || fCols[(size_t)level].nodes[(size_t)i].note) return false;
  Col& k = fCols[(size_t)level];
  fLevel = level;
  if (k.sel != i || levels() > level + 2) {
    k.sel = i;
    fill(level);
  } else if (level + 1 < levels()) fCols[(size_t)level + 1].sel = -1;  // back to this column: nothing is chosen after it
  reveal();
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
  Col& k = fCols[(size_t)std::min(fLevel, levels() - 1)];
  if (dy) {
    const int n = (int)k.nodes.size(), i = k.sel < 0 ? 0 : k.sel + dy;
    return i >= 0 && i < n && open(fLevel, i);
  }
  if (dx > 0) return k.sel >= 0 && fLevel + 1 < levels() && !fCols[(size_t)fLevel + 1].nodes.empty() && open(fLevel + 1, std::max(0, fCols[(size_t)fLevel + 1].sel));
  return fLevel > 0 && open(fLevel - 1, fCols[(size_t)fLevel - 1].sel);
}

void ColumnsView::mark(const std::string& key, bool fav, unsigned tags) {
  for (auto& k : fCols) for (auto& n : k.nodes) if (n.item && n.it.key == key) { n.it.fav = fav; n.it.tags = tags; }
  invalidate();
}

SkRect ColumnsView::row(int level, int i) const {
  if (level < 0 || level >= levels()) return SkRect::MakeEmpty();
  return SkRect::MakeXYWH((float)level * fW - fOff + 3, 3 + i * kRow - fCols[(size_t)level].off, fW - 10, kRow - 1);
}
SkRect ColumnsView::dot(const SkRect& r, const ColNode& n) const {
  const SkRect s = star(r);
  return SkRect::MakeLTRB(s.left() - 20 - tagDotsWidth(n.it.tags), s.top(), s.left(), s.bottom());
}

bool ColumnsView::hit(SkPoint p, int& level, int& i) const {
  level = column(p.x());
  if (level < 0 || level >= levels()) return false;
  const Col& k = fCols[(size_t)level];
  i = (int)std::floor((p.y() - 3 + k.off) / kRow);
  return i >= 0 && i < (int)k.nodes.size() && !k.nodes[(size_t)i].note && row(level, i).contains(p.x(), p.y());
}
int ColumnsView::edge(float x) const {
  const int l = (int)std::lround((x + fOff) / fW) - 1;
  return l >= 0 && l < levels() && std::fabs((float)(l + 1) * fW - fOff - x - 2) < 4 ? l : -1;
}
Cursor ColumnsView::cursorAt(SkPoint p, uint32_t) const {
  if (fPull >= 0 || edge(p.x()) >= 0) return Cursor::SizeH;
  int l, i;
  return hit(p, l, i) ? Cursor::Point : Cursor::None;
}

void ColumnsView::paint(SkCanvas* c, const Ctx& x) {
  SkPaint p;
  p.setAntiAlias(true);
  const float H = bounds().height(), W = bounds().width();
  for (int l = 0; l < levels(); ++l) {
    const Col& k = fCols[(size_t)l];
    const float left = (float)l * fW - fOff;
    if (left > W || left + fW < 0) continue;
    p.setColor(x.th.line);
    c->drawRect(SkRect::MakeXYWH(left + fW - 2, 0, 1, H), p);
    c->save();
    c->clipRect(SkRect::MakeXYWH(left, 0, fW - 2, H));
    for (int i = std::max(0, (int)((k.off - 3) / kRow)); i < (int)k.nodes.size(); ++i) {
      const SkRect r = row(l, i);
      if (r.top() > H) break;
      const ColNode& n = k.nodes[(size_t)i];
      const bool on = i == k.sel, now = on && l == std::min(fLevel, levels() - 1), hot = l == fHotL && i == fHotI;
      if (now) drawBrowseRow(c, x.th, r, true, hot);
      else if (on) {  // the way there: a quiet mark
        p.setColor(withAlpha(x.th.ink, 0.1f));
        c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(5), ctlCorner(5)), p);
      } else drawBrowseRow(c, x.th, r, false, hot);
      const float cy = r.centerY();
      if (n.note) { browseWords(c, x, n.name, r.left() + 8, cy, r.width() - 14, x.th.fs1, x.th.mut); continue; }
      float tx = r.left() + 8, end = r.right() - 6;
      if (n.item && n.icon.empty()) {
        const SkRect pic = SkRect::MakeXYWH(r.left() + 3, cy - 11, 38, 22);
        fPics->draw(c, x, n.it, pic, true);
        tx = pic.right() + 8;
        if (n.it.def && n.it.kind != BrowseItem::Saved && !n.it.def->inst && drawFxLogo(c, SkRect::MakeXYWH(tx - 1, cy - 8, 16, 16), n.it.def->type, n.it.def->color)) tx += 21;
      } else if (!n.icon.empty()) {
        drawGlyph(c, glyphNamed(n.icon), {tx + 6, cy}, n.color ? n.color : x.th.lab, 14);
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
        q.setColor(on ? x.th.ink : x.th.mut);
        c->drawPath(b.detach(), q);
        end -= 12;
      }
      const bool own = marks && n.item && (hot || n.it.fav || n.it.tags);
      if (own) {  // the marks stand left of the arrow
        const SkRect at = SkRect::MakeLTRB(r.left(), r.top(), end + 4, r.bottom());
        const SkPoint o{star(at).left() - 10, cy};
        if (n.it.tags) drawTagDots(c, o, 4.5f, n.it.tags);
        else if (hot) drawTagDot(c, o, 4.5f, withAlpha(x.th.ink, 0.5f), false);
        if (n.it.fav || hot) drawBrowserStar(c, star(at).center(), 5.5f, n.it.fav ? kStarCol : withAlpha(x.th.ink, 0.6f), n.it.fav);
        end = n.it.tags || hot ? dot(at, n).left() : star(at).left();
      } else {
        const std::string w = n.n >= 0 ? std::to_string(n.n) : n.sub;
        if (!w.empty()) end -= browseWords(c, x, w, end - 80, cy, 80, x.th.fs1, x.th.mut, 400, 2) + 8;
      }
      browseWords(c, x, n.name, tx, cy, end - tx, x.th.fs2, x.th.ink, now ? 600 : 400);
    }
    if (const float most = mostY(k); most > 0) {
      const float h = std::max(24.f, H * H / (H + most));
      p.setColor(withAlpha(x.th.ink, 0.2f));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(left + fW - 6, (H - h) * k.off / most, 3, h), 1.5f, 1.5f), p);
    }
    c->restore();
  }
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
  if (const int phase = fGrab.step(e)) { if (onDrag) onDrag(fHeld, phase, {e.x, e.y}); return true; }
  if (std::exchange(fGrab.let, false) && onLet) onLet();
  int l = -1, i = -1;
  const bool in = hit(p, l, i);
  if (!in) l = i = -1;
  if (e.kind == PointerEvent::Move) {
    if (l != fHotL || i != fHotI) {
      fHotL = l;
      fHotI = i;
      tip = in ? nodes(l)[(size_t)i].name + (nodes(l)[(size_t)i].it.sub.empty() ? "" : " \xC2\xB7 " + nodes(l)[(size_t)i].it.sub) : "";
      invalidate();
    }
    return false;
  }
  if (e.kind != PointerEvent::Down) return false;
  if (e.button == 0 && edge(p.x()) >= 0) {
    fPull = edge(p.x());
    fPullX = p.x();
    fPullW = fW;
    return true;
  }
  if (!in) return false;
  const ColNode n = nodes(l)[(size_t)i];  // (a click may ask for other columns)
  SkRect r = row(l, i);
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
    open(l, i);
  } else if (onPick) onPick(n, e.clicks);
  return true;
}

bool ColumnsView::scroll(const ScrollEvent& e, SkPoint p) {
  if (std::fabs(e.dx) > std::fabs(e.dy) || (e.mods & kShift)) {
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
  if (hovered() || fHotL < 0) return;
  fHotL = fHotI = -1;
  invalidate();
}

std::string ColumnsView::helpAt(SkPoint p, SkRect* area) const {
  int l, i;
  if (edge(p.x()) >= 0) return "Drag it: the columns get wider or narrower";
  if (!hit(p, l, i)) return "";
  if (area) *area = row(l, i);
  return !help.empty() ? help : "Click opens it and tries a device on the track, double-click keeps it. The arrow keys go up, down, in and out";
}

}  // namespace fn::dev
