// Fortuan Native: Settings > Layout. A small picture of the window. What can move says so (Ilja, 23 Dec 2026: "it isn't
// clear what you can move and what you can't"): each of the four blocks has a handle in its own colour, lights up under the
// mouse, and has an up and a down arrow; the top bar wears a lock; the track headers have a two-way handle; the Map has an
// eye. A block that moves glides to its place. Under it a legend and the presets as small pictures in the same colours.
// The Map can also be dragged to the left or the right end of the tracks, where it stands as a column (Ilja, 26 Dec 2026).
// It writes layout.order, layout.mapSide, layout.headersRight and layout.map; AppCore::applyLayout moves the real rows.
#include <algorithm>
#include <cmath>
#include <map>

#include "arrange/map_side.h"
#include "frame/settings.h"
#include "frame/settings_look.h"
#include "core/safe_text.h"
#include "core/ui/anim.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"

namespace fn::frame {
using namespace ui;

std::vector<std::string> layoutOrder(const std::string& text) {
  std::vector<std::string> r;
  for (size_t a = 0; a <= text.size();) {
    const size_t e = std::min(text.find(',', a), text.size());
    r.push_back(text.substr(a, e - a));
    a = e + 1;
  }
  std::vector<std::string> all = r;
  std::sort(all.begin(), all.end());
  if (all != std::vector<std::string>{"arr", "fx", "map", "tr"}) return {"arr", "fx", "tr", "map"};
  return r;
}

namespace {

struct Preset { const char *name, *order; bool right; };
constexpr Preset kPresets[] = {{"Classic", "arr,fx,tr,map", false},      {"Map on top", "map,arr,fx,tr", false},
                               {"Ableton-style", "tr,map,arr,fx", false}, {"Cubase-style", "tr,arr,fx,map", false},
                               {"Focus", "arr,tr,map,fx", false},         {"Headers right", "arr,fx,tr,map", true}};
const char* const kKeys[4] = {"arr", "fx", "tr", "map"};
MapSide sideIn(const std::vector<std::string>& o) { return std::find(o.begin(), o.end(), "map") < std::find(o.begin(), o.end(), "arr") ? MapSide::Top : MapSide::Bottom; }
void setSide(Prefs& p, MapSide s) { p.set("layout.mapSide", Json(std::string(mapSideId(s)))); }

// each block has a colour of its own, in the picture and in the presets
SkColor blockColor(const std::string& k) { return k == "arr" ? 0xff4fd1c5 : k == "fx" ? 0xff5b9dff : k == "tr" ? 0xfff2b84b : 0xffb79bff; }
const char* blockName(const std::string& k) { return k == "arr" ? "Tracks" : k == "fx" ? "Devices" : k == "tr" ? "Transport" : "Map"; }

const SkColor cols[5] = {0xffff6b6b, 0xff4c8dff, 0xffb583ff, 0xfff5c84c, 0xff3ecf8e};  // five tracks

SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
SkPaint penOf(SkColor c, float w = 1.4f) {
  SkPaint p = fillOf(c);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  return p;
}
void box(SkCanvas* c, const SkRect& r, SkColor col, float rad = 1.5f) {
  if (ui::flatLook()) rad = std::min(rad, 2.f);
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillOf(col));
}

// the small signs of the picture, also used by the legend
void grip(SkCanvas* c, float cx, float cy, SkColor col) {
  for (int i = 0; i < 6; ++i) c->drawCircle(cx - 2.5f + (i % 2) * 5, cy - 5 + (i / 2) * 5, 1.25f, fillOf(col));
}
void chevron(SkCanvas* c, float cx, float cy, bool up, SkColor col) {
  const float d = up ? -1.f : 1.f;
  SkPathBuilder p;
  p.moveTo(cx - 3.5f, cy - d * 1.8f).lineTo(cx, cy + d * 1.8f).lineTo(cx + 3.5f, cy - d * 1.8f);
  c->drawPath(p.detach(), penOf(col, 1.6f));
}
void sideways(SkCanvas* c, float cx, float cy, SkColor col) {  // two arrows, left and right
  for (float d : {-1.f, 1.f}) {
    const float y = cy + d * 2.3f;
    c->drawLine(cx - 5, y, cx + 5, y, penOf(col, 1.3f));
    c->drawLine(cx + d * 5, y, cx + d * 2.6f, y - 2.2f, penOf(col, 1.3f));
    c->drawLine(cx + d * 5, y, cx + d * 2.6f, y + 2.2f, penOf(col, 1.3f));
  }
}
void eye(SkCanvas* c, float cx, float cy, bool open, SkColor col) {
  SkPathBuilder p;
  p.moveTo(cx - 6.5f, cy).quadTo(cx, cy - 6, cx + 6.5f, cy).quadTo(cx, cy + 6, cx - 6.5f, cy).close();
  c->drawPath(p.detach(), penOf(col, 1.3f));
  c->drawCircle(cx, cy, 1.9f, fillOf(col));
  if (!open) c->drawLine(cx - 5.5f, cy + 5, cx + 5.5f, cy - 5, penOf(col, 1.5f));
}
void lock(SkCanvas* c, float cx, float cy, SkColor col) {
  box(c, SkRect::MakeXYWH(cx - 3.6f, cy - 0.8f, 7.2f, 5.6f), col, 1.2f);
  c->drawArc(SkRect::MakeXYWH(cx - 2.4f, cy - 4.6f, 4.8f, 6.4f), 180, 180, false, penOf(col, 1.3f));
}

class LayoutMini : public View {
 public:
  explicit LayoutMini(Prefs& p) : fP(p) {
    height(300);
    clips = true;
    fObs = fP.observe([this](const std::string& id) { if (id.rfind("layout.", 0) == 0) changed(); });
  }
  ~LayoutMini() override { fP.unobserve(fObs); }
  std::string describe() const override { return "Miniature layout"; }
  bool canFocus() const override { return true; }

  // ---- where things are
  SkRect inner() const { return bounds().makeInset(8, 8); }
  SkRect topBar() const { const SkRect in = inner(); return SkRect::MakeXYWH(in.left(), in.top(), in.width(), 16); }
  MapSide mapAt() const { return mapSideOf(fP.text("layout.mapSide")); }
  bool beside(const std::string& k) const { return k == "map" && upright(mapAt()); }  // the Map stands as a column
  std::vector<std::string> order() const {  // the rows from top to bottom
    std::vector<std::string> o = layoutOrder(fP.text("layout.order"));
    if (upright(mapAt())) o.erase(std::find(o.begin(), o.end(), "map"));
    return o;
  }
  void setOrder(std::vector<std::string> o) {
    if (o.size() == 3) o.insert(sideIn(layoutOrder(fP.text("layout.order"))) == MapSide::Top ? o.begin() : o.end(), "map");  // a column: the row it had
    fP.set("layout.order", Json(o[0] + "," + o[1] + "," + o[2] + "," + o[3]));
  }
  float tall(const std::string& k) const {
    if (k == "fx") return 56;
    if (k == "tr") return 24;
    if (k == "map") return 34;
    return std::max(60.f, inner().height() - 20 - 56 - 24 - 34 - 12 + (upright(mapAt()) ? 38 : 0));
  }
  // where a block belongs; the Map block stays (dimmed) while the Map is hidden
  static constexpr float kCol = 74;
  SkRect blockRect(const std::string& k) const {
    const SkRect in = inner();
    if (upright(mapAt()) && (k == "map" || k == "arr")) {
      const SkRect r = rowRect("arr");
      const bool left = mapAt() == MapSide::Left;
      if (k == "map") return SkRect::MakeXYWH(left ? r.left() : r.right() - kCol, r.top(), kCol, r.height());
      return SkRect::MakeLTRB(r.left() + (left ? kCol + 4 : 0), r.top(), r.right() - (left ? 0 : kCol + 4), r.bottom());
    }
    return rowRect(k);
  }
  SkRect rowRect(const std::string& k) const {
    const SkRect in = inner();
    float y = in.top() + 20;
    for (auto& o : order()) {
      const float h = tall(o);
      if (o == k) return SkRect::MakeXYWH(in.left(), y, in.width(), h);
      y += h + 4;
    }
    return SkRect::MakeEmpty();
  }
  static SkRect upOf(const SkRect& r) { const float h = std::min(13.f, r.height() / 2 - 1.5f); return SkRect::MakeXYWH(r.right() - 20, r.centerY() - h - 0.5f, 16, h); }
  static SkRect downOf(const SkRect& r) { const float h = std::min(13.f, r.height() / 2 - 1.5f); return SkRect::MakeXYWH(r.right() - 20, r.centerY() + 0.5f, 16, h); }
  static SkRect eyeOf(const SkRect& r) { return SkRect::MakeXYWH(r.right() - 44, r.centerY() - 9, 20, 18); }
  static SkRect colEyeOf(const SkRect& r) { return SkRect::MakeXYWH(r.right() - 26, r.top() + 6, 20, 18); }
  static SkRect bodyOf(const SkRect& r) { return SkRect::MakeLTRB(r.left() + 18, r.top(), r.right() - 24, r.bottom()); }
  static SkRect headOf(const SkRect& arr, float side) {  // side: 0 = left, 1 = right
    const SkRect b = bodyOf(arr);
    const float w = b.width() * 0.22f;
    return SkRect::MakeXYWH(b.left() + (b.width() - w) * side, b.top(), w, b.height());
  }

  enum What { Nothing, Top, Block, Up, Down, Eye, Head };
  struct Hit { What what = Nothing; std::string key; bool operator==(const Hit& o) const { return what == o.what && key == o.key; } };
  Hit hit(SkPoint p) const {
    if (topBar().contains(p.x(), p.y())) return {Top, ""};
    for (const char* k : kKeys) {
      const SkRect r = blockRect(k);
      if (!r.contains(p.x(), p.y())) continue;
      if (beside(k)) return {colEyeOf(r).contains(p.x(), p.y()) ? Eye : Block, k};
      if (upOf(r).makeOutset(2, 0.5f).contains(p.x(), p.y())) return {Up, k};
      if (downOf(r).makeOutset(2, 0.5f).contains(p.x(), p.y())) return {Down, k};
      if (std::string(k) == "map" && eyeOf(r).contains(p.x(), p.y())) return {Eye, k};
      if (std::string(k) == "arr" && headOf(r, fP.flag("layout.headersRight") ? 1.f : 0.f).contains(p.x(), p.y())) return {Head, k};
      return {Block, k};
    }
    return {};
  }
  bool canStep(const std::string& k, int dir) const {
    const auto o = order();
    const int i = (int)(std::find(o.begin(), o.end(), k) - o.begin()) + dir;
    return i >= 0 && i < (int)o.size();
  }
  void step(const std::string& k, int dir) {
    auto o = order();
    if (beside(k)) return;
    const int i = (int)(std::find(o.begin(), o.end(), k) - o.begin());
    if (i + dir < 0 || i + dir >= (int)o.size()) return;
    std::swap(o[i], o[i + dir]);
    setOrder(std::move(o));
  }

  // ---- the pointer
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Move && fDown.what == Nothing) {
      const Hit h = hit(p);
      if (!(h == fHot)) { fHot = h; invalidate(); }
      return true;
    }
    if (e.kind == PointerEvent::Down) {
      if (e.button != 0) return false;
      const Hit h = hit(p);
      if (h.what == Nothing || h.what == Top) return false;  // an empty place moves the window, as everywhere
      fDown = fHot = h;
      fAt0 = p;
      fMoved = false;
      fDrag.clear();
      if (h.what == Block) { fDrag = h.key; fOff = p.y() - blockRect(h.key).centerY(); fY = p.y(); fX = p.x(); fKey = h.key; }
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move) {
      if (fDown.what != Block && fDown.what != Head) return true;
      if (std::hypot(p.x() - fAt0.x(), p.y() - fAt0.y()) > 3) fMoved = true;
      if (!fMoved) return true;
      if (fDown.what == Head) fP.set("layout.headersRight", Json(p.x() > bodyOf(blockRect("arr")).centerX()));
      else { fY = p.y(); fX = p.x(); reorder(); }
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Up && fDown.what != Nothing) {
      const Hit d = std::exchange(fDown, Hit{});
      const Hit h = hit(p);
      if (d.what == Up && h == d) step(d.key, -1);
      else if (d.what == Down && h == d) step(d.key, 1);
      else if (d.what == Eye && h == d) fP.set("layout.map", Json(!fP.flag("layout.map")));
      else if (d.what == Head && !fMoved) fP.set("layout.headersRight", Json(!fP.flag("layout.headersRight")));
      else if (d.what == Block && fMoved) {  // let go: it glides from under the mouse into its place
        if (!fAnim) fAt = fSeen;
        fAt[fDrag] = dragTop();
        glide();
      }
      fDrag.clear();
      fMoved = false;
      fHot = hit(p);
      invalidate();
      return true;
    }
    return false;
  }
  void hoverChanged() override { if (!hovered() && fDown.what == Nothing) fHot = {}; invalidate(); }
  Cursor cursorAt(SkPoint p, uint32_t) const override {
    if (!fDrag.empty() && fMoved) return Cursor::Grabbing;
    const What w = hit(p).what;
    return w == Block || w == Head ? Cursor::Grab : w == Nothing || w == Top ? Cursor::None : Cursor::Point;
  }
  std::string hintAt(SkPoint p) const override {
    const Hit h = hit(p);
    const std::string n = blockName(h.key);
    switch (h.what) {
      case Top: return "The top bar stays at the top";
      case Block: return h.key == "map" ? "Drag: move the Map above or under the tracks, or to their left or right end" : "Drag: move the " + n + " up or down";
      case Up: return canStep(h.key, -1) ? "Move the " + n + " one place up" : "The " + n + " is at the top already";
      case Down: return canStep(h.key, 1) ? "Move the " + n + " one place down" : "The " + n + " is at the bottom already";
      case Eye: return fP.flag("layout.map") ? "Hide the Map" : "Show the Map";
      case Head: return "Click or drag: track headers on the other side";
      default: return "Drag a block by its handle, or use its arrows";
    }
  }
  std::string helpAt(SkPoint p, SkRect* area) const override {
    const Hit h = hit(p);
    if (h.what == Nothing) return {};
    if (area && h.what != Top) *area = blockRect(h.key);
    return hintAt(p);
  }
  // Up and Down choose a block, with Shift they move it; Left and Right put the headers on that side
  bool key(const KeyEvent& e) override {
    const auto o = order();
    const int i = (int)(std::find(o.begin(), o.end(), fKey) - o.begin());
    if (e.key == Key::Up || e.key == Key::Down) {
      const int d = e.key == Key::Up ? -1 : 1;
      if (e.mods & kShift) step(fKey, d);
      else fKey = o[(size_t)std::clamp(i + d, 0, (int)o.size() - 1)];
      invalidate();
      return true;
    }
    if (e.key == Key::Left || e.key == Key::Right) { fP.set("layout.headersRight", Json(e.key == Key::Right)); return true; }
    return false;
  }

  // ---- gliding
  bool tick(double now) override {
    const float dt = fLast < 0 ? 1 / 60.f : (float)std::min(0.05, now - fLast), k = 1 - std::exp(-dt * 20);
    fLast = now;
    bool more = false;
    for (const char* key : kKeys) {
      if (fDrag == key && fMoved) continue;
      const float to = blockRect(key).top();
      float& at = fAt[key];
      if (std::fabs(to - at) > 0.4f) { at += (to - at) * k; more = true; } else at = to;
    }
    const float side = fP.flag("layout.headersRight") ? 1.f : 0.f;
    if (std::fabs(side - fHeadAt) > 0.004f) { fHeadAt += (side - fHeadAt) * k; more = true; } else fHeadAt = side;
    if (!more) { fAnim = false; fLast = -1; }
    invalidate();
    return more;
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    box(c, bounds(), t.bg, t.radiusL);
    paintTop(c, x);
    const bool lifting = !fDrag.empty() && fMoved;
    if (lifting) {  // where the block in the hand will land
      SkPaint s = penOf(withAlpha(blockColor(fDrag), 0.9f), 1.3f);
      const SkScalar dash[2] = {4, 3};
      s.setPathEffect(SkDashPathEffect::Make({dash, 2}, 0));
      const SkRect to = blockRect(fDrag).makeInset(0.75f, 0.75f);
      box(c, to, withAlpha(blockColor(fDrag), 0.08f), 5);
      c->drawRRect(SkRRect::MakeRectXY(to, ui::ctlCorner(5), ui::ctlCorner(5)), s);
    }
    for (const char* k : kKeys) {
      const SkRect at = blockRect(k);
      const float y = lifting && fDrag == k ? dragTop() : fAnim ? fAt[k] : at.top();
      fSeen[k] = y;
      if (!(lifting && fDrag == k)) block(c, x, k, at.makeOffset(0, y - at.top()), false);
    }
    fSeenHead = side();
    if (lifting) {
      const SkRect at = blockRect(fDrag), r = at.makeOffset(0, fSeen[fDrag] - at.top());
      box(c, r.makeOffset(0, 3).makeOutset(1, 1), withAlpha(SK_ColorBLACK, 0.35f), 6);
      block(c, x, fDrag, r, true);
    }
    if (focused() && !fKey.empty() && fDrag.empty())
      c->drawRRect(SkRRect::MakeRectXY(blockRect(fKey).makeInset(0.75f, 0.75f), ui::ctlCorner(5), ui::ctlCorner(5)), penOf(t.accent, 1.5f));
  }

 private:
  float side() const { return fAnim ? fHeadAt : fP.flag("layout.headersRight") ? 1.f : 0.f; }
  float dragTop() const {
    if (beside(fDrag)) return blockRect(fDrag).top();
    const SkRect in = inner();
    const float h = tall(fDrag);
    return std::clamp(fY - fOff - h / 2, in.top() + 18, in.bottom() - h);
  }
  // a layout setting changed (here, a preset, the real window): the blocks glide from where they were drawn last
  void changed() {
    if (fSeen.empty() || Tween::instant) { fAnim = false; invalidate(); return; }
    if (!fAnim) { fAt = fSeen; fHeadAt = fSeenHead; }
    glide();
  }
  void glide() {
    if (Tween::instant) { fAnim = false; invalidate(); return; }
    fAnim = true;
    animate();
    invalidate();
  }
  // the dragged block goes before the first other block whose middle lies under the mouse
  void reorder() {
    if (fDrag == "map") {  // to an end of the tracks: a column there
      const SkRect r = rowRect("arr");
      const float zone = kCol * 0.8f;
      if (fY >= r.top() && fY <= r.bottom() && (fX < r.left() + zone || fX > r.right() - zone)) return setSide(fP, fX < r.centerX() ? MapSide::Left : MapSide::Right);
    }
    std::vector<std::string> now = order(), next;
    bool in = false;
    for (auto& k : now) {
      if (k == fDrag) continue;
      if (!in && fY < blockRect(k).centerY()) { next.push_back(fDrag); in = true; }
      next.push_back(k);
    }
    if (!in) next.push_back(fDrag);
    if (next == now) return;
    if (beside(fDrag)) setSide(fP, sideIn(next));  // a row again
    setOrder(std::move(next));
  }

  void paintTop(SkCanvas* c, const Ctx& x) const {  // the top bar: it stays, and says so
    const Theme& t = x.th;
    const SkRect r = topBar();
    const bool hot = fHot.what == Top;
    box(c, r, withAlpha(mix(t.chrome, t.ink, 0.92f), 0.7f), 4);
    for (int i = 0; i < 3; ++i) box(c, SkRect::MakeXYWH(r.left() + 6 + i * 34, r.top() + 4.5f, 28, 7), withAlpha(t.mut, i == 0 ? 0.45f : 0.22f), 2);
    SkFont f = x.text.ui();
    f.setSize(10);
    const std::string s = "Top bar";
    const float w = utf8::width(f, s);
    const SkColor col = withAlpha(t.mut, hot ? 1.f : 0.8f);
    utf8::draw(c, s, r.right() - 8 - w, r.centerY() + 3.5f, f, fillOf(col));
    lock(c, r.right() - 8 - w - 10, r.centerY() - 0.5f, col);
  }
  void block(SkCanvas* c, const Ctx& x, const std::string& k, const SkRect& r, bool lifted) const {
    const Theme& t = x.th;
    const SkColor col = blockColor(k), btn = mix(t.btnTop, t.btnBot, 0.6f), base = k == "arr" ? t.panel2 : k == "map" ? t.display : t.panel;
    const bool mine = fHot.key == k && fHot.what != Nothing, hot = lifted || (mine && fHot.what == Block);
    const bool off = k == "map" && !fP.flag("layout.map");
    const SkRRect rr = SkRRect::MakeRectXY(r, ui::ctlCorner(5), ui::ctlCorner(5));
    c->drawRRect(rr, fillOf(base));
    c->save();
    c->clipRRect(rr, true);
    // the handle: a strip in the block's colour with six dots
    c->drawRect(SkRect::MakeXYWH(r.left(), r.top(), 18, r.height()), fillOf(mix(col, base, hot ? 0.6f : 0.3f)));
    grip(c, r.left() + 9, r.centerY(), hot ? SK_ColorWHITE : mix(col, SK_ColorWHITE, 0.45f));
    if (beside(k)) { column(c, x, r, col, off, mine && fHot.what == Eye); c->restore(); if (hot) outline(c, r, col); return; }
    const SkRect b = bodyOf(r);
    c->save();
    c->clipRect(b);
    float textX = b.right() - 4;
    if (k == "arr") {
      const SkRect h = headOf(r, side());
      const bool right = side() > 0.5f;
      const float rowH = (b.height() - 14) / 5, w = b.width() - h.width() - 8, x0 = b.left() + 4 + (h.width()) * (1 - side());
      static const float at[5][4] = {{0, .4f, .45f, .4f}, {.1f, .3f, .45f, .5f}, {.26f, .4f, 0, 0}, {0, .2f, .63f, .35f}, {.45f, .5f, 0, 0}};
      for (int i = 0; i < 5; ++i) {
        const float y = r.top() + 11 + i * rowH, hh = rowH - 3;
        for (int q = 0; q < 4; q += 2)
          if (at[i][q + 1] > 0) box(c, SkRect::MakeXYWH(x0 + w * at[i][q], y, w * at[i][q + 1], hh), withAlpha(cols[i], 0.6f), 2);
      }
      const bool hHot = mine && fHot.what == Head;
      box(c, h, hHot ? mix(blockColor("arr"), t.panel, 0.22f) : t.panel, 4);
      for (int i = 0; i < 5; ++i) {
        const float y = r.top() + 11 + i * rowH, hh = rowH - 3;
        box(c, SkRect::MakeXYWH(h.left() + 3, y, 3, hh), cols[i]);
        box(c, SkRect::MakeXYWH(h.left() + 10, y + hh / 2 - 1.5f, h.width() * 0.36f, 3), t.mut);
        box(c, SkRect::MakeXYWH(h.right() - 23, y + hh / 2 - 4, 8, 8), btn, 2);
        box(c, SkRect::MakeXYWH(h.right() - 13, y + hh / 2 - 4, 8, 8), btn, 2);
      }
      // its two-way handle, at the foot of the header column
      const SkRect tag = SkRect::MakeXYWH(h.centerX() - 13, h.bottom() - 17, 26, 13);
      box(c, tag, hHot ? col : mix(col, t.panel, 0.55f), ui::ctlCorner(6.5f));
      sideways(c, tag.centerX(), tag.centerY(), hHot ? SK_ColorBLACK : SK_ColorWHITE);
      if (hHot) c->drawRRect(SkRRect::MakeRectXY(h.makeInset(0.75f, 0.75f), ui::ctlCorner(4), ui::ctlCorner(4)), penOf(col, 1.5f));
      if (right) textX = h.left() - 6;
    } else if (k == "fx") {
      for (int i = 0; i < 3; ++i) {
        const SkRect d = SkRect::MakeXYWH(b.left() + 6 + i * b.width() * 0.24f, r.top() + 6, b.width() * 0.22f, r.height() - 12);
        box(c, d, t.panel2, 3);
        for (int q = 0; q < 3; ++q) c->drawCircle(d.left() + d.width() * (0.22f + 0.28f * q), d.centerY(), 6, fillOf(q == 0 ? t.accent : btn));
      }
    } else if (k == "tr") {
      for (int i = 0; i < 4; ++i) c->drawCircle(b.left() + 12 + i * 14, r.centerY(), 4, fillOf(i == 2 ? 0xffe5484d : btn));
      box(c, SkRect::MakeXYWH(b.centerX() - 40, r.top() + 5, 80, r.height() - 10), t.display, 2);
    } else {
      for (int i = 0; i < 4; ++i) box(c, SkRect::MakeXYWH(b.left() + b.width() * (0.04f + 0.06f * i), r.top() + 5 + 6 * i, b.width() * (0.5f - 0.08f * i), 3), withAlpha(cols[i], off ? 0.25f : 0.9f));
      c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(b.left() + b.width() * 0.1f, r.top() + 2.5f, b.width() * 0.25f, r.height() - 5), ui::markCorner(2), ui::markCorner(2)), penOf(withAlpha(t.ink, off ? 0.2f : 0.7f), 1));
    }
    c->restore();
    // its name
    const std::string name = std::string(blockName(k)) + (off ? " (hidden)" : "");
    SkFont f = x.text.ui();
    f.setSize(10);
    if (k == "map") textX = eyeOf(r).left() - 4;
    const float w = utf8::width(f, name), y = k == "arr" ? r.bottom() - 12 : r.centerY();
    box(c, SkRect::MakeLTRB(textX - w - 10, y - 7.5f, textX, y + 7.5f), withAlpha(t.bg, 0.8f), 4);
    utf8::draw(c, name, textX - w - 5, y + 3.5f, f, fillOf(t.ink));
    // the arrows: one place up, one place down
    for (int d : {-1, 1}) {
      const SkRect a = d < 0 ? upOf(r) : downOf(r);
      const bool can = canStep(k, d), on = mine && fHot.what == (d < 0 ? Up : Down) && can;
      box(c, a, on ? col : withAlpha(t.ink, can ? 0.1f : 0.04f), 3);
      chevron(c, a.centerX(), a.centerY(), d < 0, on ? SK_ColorBLACK : can ? t.lab : withAlpha(t.mut, 0.35f));
    }
    if (k == "map") {
      const SkRect a = eyeOf(r);
      const bool on = mine && fHot.what == Eye;
      box(c, a, on ? col : withAlpha(t.ink, 0.1f), 3);
      eye(c, a.centerX(), a.centerY(), !off, on ? SK_ColorBLACK : off ? t.mut : t.lab);
    }
    c->restore();
    if (hot) outline(c, r, col);
  }
  static void outline(SkCanvas* c, const SkRect& r, SkColor col) { c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.75f, 0.75f), ui::ctlCorner(5), ui::ctlCorner(5)), penOf(col, 1.5f)); }
  // the Map beside the tracks: its pictures one under the other
  void column(SkCanvas* c, const Ctx& x, const SkRect& r, SkColor col, bool off, bool onEye) const {
    const Theme& t = x.th;
    const SkRect b = SkRect::MakeLTRB(r.left() + 22, r.top() + 30, r.right() - 5, r.bottom() - 20);
    const float h = b.height() / 4;
    for (int i = 0; i < 4; ++i) {
      const SkRect q = SkRect::MakeXYWH(b.left(), b.top() + h * i, b.width(), h - 4);
      box(c, q, withAlpha(t.ink, off ? 0.04f : 0.08f), 2);
      box(c, SkRect::MakeXYWH(q.left() + 3, q.centerY() - 1.5f, q.width() * (0.35f + 0.12f * i), 3), withAlpha(cols[i], off ? 0.25f : 0.9f));
    }
    const SkRect a = colEyeOf(r);
    box(c, a, onEye ? col : withAlpha(t.ink, 0.1f), 3);
    eye(c, a.centerX(), a.centerY(), !off, onEye ? SK_ColorBLACK : off ? t.mut : t.lab);
    SkFont f = x.text.ui();
    f.setSize(10);
    const std::string name = off ? "hidden" : "Map";
    utf8::draw(c, name, b.centerX() - utf8::width(f, name) / 2, r.bottom() - 7, f, fillOf(t.ink));
  }

  Prefs& fP;
  int fObs = 0;
  Hit fHot, fDown;
  std::string fDrag, fKey = "arr";
  bool fMoved = false, fAnim = false;
  SkPoint fAt0{0, 0};
  float fOff = 0, fX = 0, fY = 0, fHeadAt = 0;
  double fLast = -1;
  std::map<std::string, float> fAt;                   // where each block is drawn while it glides
  mutable std::map<std::string, float> fSeen;         // where each was drawn last
  mutable float fSeenHead = 0;
};

// what the signs in the picture mean, in one line under it
class LayoutLegend : public View {
 public:
  LayoutLegend() { height(18); }
  bool hitSelf(SkPoint) const override { return false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkColor teal = tabColor("layout", t), col = t.lab;
    SkFont f = x.text.ui();
    f.setSize(10.5f);
    static const char* const say[4] = {"Drag a block to move it", "One place up or down", "Headers left or right", "Show or hide the Map"};
    float all = 0;
    for (const char* s : say) all += 22 + utf8::width(f, s);
    const float gap = std::clamp((bounds().width() - all - 4) / 3, 6.f, 22.f), k = std::min(1.f, (bounds().width() - 4 - 3 * gap) / all);
    if (k < 1) f.setSize(std::max(7.f, 10.5f * k));
    float px = 2;
    const float cy = bounds().centerY();
    for (int i = 0; i < 4; ++i) {
      if (i == 0) { c->save(); c->translate(px + 7, cy); c->scale(0.8f, 0.8f); grip(c, 0, 0, teal); c->restore(); }
      else if (i == 1) { chevron(c, px + 7, cy - 3, true, teal); chevron(c, px + 7, cy + 3, false, teal); }
      else if (i == 2) sideways(c, px + 7, cy, teal);
      else eye(c, px + 7, cy, true, teal);
      utf8::draw(c, say[i], px + 18, cy + 3.8f, f, fillOf(col));
      px += 22 * k + utf8::width(f, say[i]) + gap;
    }
  }
};

// a preset as a small picture of its order, in the blocks' colours
class PresetTile : public View {
 public:
  PresetTile(Prefs& p, const Preset& q) : fP(p), fQ(q) {
    width(86).height(74);
    cursor = Cursor::Point;
    tip = std::string(q.name) + ": " + words();
  }
  std::string describe() const override { return fQ.name; }
  bool canFocus() const override { return true; }
  bool on() const { return !upright(mapSideOf(fP.text("layout.mapSide"))) && fP.text("layout.order") == fQ.order && fP.flag("layout.headersRight") == fQ.right; }
  void pick() {
    setSide(fP, sideIn(layoutOrder(fQ.order)));
    fP.set("layout.order", Json(std::string(fQ.order)));
    fP.set("layout.headersRight", Json(fQ.right));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) { fDown = e.button == 0; return fDown; }
    if (e.kind == PointerEvent::Up && std::exchange(fDown, false) && bounds().contains(p.x(), p.y())) pick();
    return e.kind == PointerEvent::Up;
  }
  bool key(const KeyEvent& e) override {
    if (e.key != Key::Enter && e.key != Key::Space) return false;
    pick();
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    const bool lit = on();
    const SkRRect rr = SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), ui::ctlCorner(5), ui::ctlCorner(5));
    c->drawRRect(rr, fillOf(lit ? mix(t.accentFill, t.panel2, 0.34f) : mix(t.ink, t.panel2, hovered() ? 0.12f : 0.05f)));
    c->drawRRect(rr, penOf(lit ? t.accent : withAlpha(t.ink, hovered() ? 0.25f : 0.1f), lit ? 1.5f : 1));
    const SkRect pic = SkRect::MakeLTRB(b.left() + 13, b.top() + 7, b.right() - 13, b.bottom() - 21);
    box(c, pic.makeOutset(2, 2), t.bg, 3);
    const float a = lit || hovered() ? 1.f : 0.75f, unit = (pic.height() - 6) / 9.f;  // tracks 4, devices 2.5, transport 1, map 1.5
    float y = pic.top();
    for (auto& k : layoutOrder(fQ.order)) {
      const float h = unit * (k == "arr" ? 4 : k == "fx" ? 2.5f : k == "tr" ? 1 : 1.5f);
      const SkRect r = SkRect::MakeXYWH(pic.left(), y, pic.width(), h);
      box(c, r, withAlpha(blockColor(k), (k == "arr" ? 0.38f : 0.85f) * a), 1.5f);
      if (k == "arr") box(c, SkRect::MakeXYWH(fQ.right ? r.right() - r.width() * 0.26f : r.left(), y, r.width() * 0.26f, h), withAlpha(blockColor(k), a), 1.5f);
      y += h + 2;
    }
    SkFont f = x.text.ui();
    f.setSize(10.5f);
    float w = utf8::width(f, fQ.name);
    if (w > b.width() - 6) { f.setSize(std::max(7.f, 10.5f * (b.width() - 6) / w - 0.05f)); w = utf8::width(f, fQ.name); }
    utf8::draw(c, fQ.name, b.centerX() - w / 2, b.bottom() - 6.5f, f, fillOf(lit ? t.ink : t.lab));
    if (focused()) c->drawRRect(rr, penOf(t.accent, 1.5f));
  }

 private:
  std::string words() const {
    std::string s;
    for (auto& k : layoutOrder(fQ.order)) s += (s.empty() ? "" : ", ") + std::string(blockName(k));
    return s + (fQ.right ? ", with the track headers on the right" : "");
  }
  Prefs& fP;
  const Preset& fQ;
  bool fDown = false;
};

class PresetRow : public View {
 public:
  explicit PresetRow(Prefs& p) : fP(p) {
    row().wrap().gap(5);
    for (auto& q : kPresets) add<PresetTile>(p, q);
    fObs = fP.observe([this](const std::string& id) { if (id.rfind("layout.", 0) == 0) invalidate(); });
  }
  ~PresetRow() override { fP.unobserve(fObs); }

 private:
  Prefs& fP;
  int fObs = 0;
};

}  // namespace

std::string layoutPresetName(const Prefs& p) {
  for (auto& q : kPresets)
    if (!upright(mapSideOf(p.text("layout.mapSide"))) && p.text("layout.order") == q.order && p.flag("layout.headersRight") == q.right) return q.name;
  return "Your own";
}

void addLayoutPreview(View* page, Prefs& p) {
  page->add<LayoutMini>(p);
  page->add<LayoutLegend>();
  page->add<PresetRow>(p);
}

}  // namespace fn::frame
