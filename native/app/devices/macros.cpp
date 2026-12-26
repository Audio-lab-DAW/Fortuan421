// Fortuan Native: the macro device (macros.h).
#include "devices/macros.h"
#include "core/ui/materials.h"
#include "core/ui/flat.h"
#include "core/safe_text.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "devices/panel.h"
#include "mixer/strip_draw.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fn::dev {
using namespace fn::ui;
constexpr SkColor kLearning = 0xffe5484d;  // the link button while a macro learns
using fm::Value;

namespace {
constexpr float kH = 214, kTop = 27, kLeft = 6, kCellW = 48, kGap = 4, kInspW = 270, kSlim = 30;
constexpr float kRowH = (kH - kTop - 3) / 6;
constexpr int kRows = 6;
const char* kCols[] = {"#4cc9f0", "#3ecf8e", "#f5c84c", "#ff9a3c", "#ff6b6b", "#ff7ac8", "#b583ff", "#6fa8ff"};
struct Kind { const char* id; const char* name; int w, h; };
const Kind kKinds[] = {{"dial", "Dial", 1, 2}, {"hs", "Horizontal slider", 3, 1}, {"vs", "Vertical slider", 1, 3},
                       {"xy", "XY pad", 3, 3}, {"btn", "Button", 1, 1}, {"label", "Section label", 8, 1}};

double num(const Value& o, const char* k, double d) { const Value v = o.get(k); return v.isNum() ? v.num() : d; }
bool flag(const Value& o, const char* k) { const Value v = o.get(k); return v.isBool() ? v.boolean() : v.isNum() && v.num() != 0; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }

std::string newId() {
  static unsigned n = 0;
  auto t = std::chrono::steady_clock::now().time_since_epoch().count();
  return "k" + std::to_string((unsigned long long)(t / 1000) % 100000000ULL) + std::to_string(++n);
}

Value itemNew(const std::string& kind, int x, int y, int w, int h, const std::string& name, const std::string& col, double v) {
  fm::ObjBuilder b;
  auto set = [&](const char* k, Value q) { b.set(fm::key(k), std::move(q)); };
  set("id", Value::str(newId()));
  set("kind", Value::str(kind));
  set("x", Value::num(x));
  set("y", Value::num(y));
  set("w", Value::num(w));
  set("h", Value::num(h));
  set("name", Value::str(name));
  set("col", Value::str(col));
  set("v", Value::num(v));
  set("v2", Value::num(.5));
  set("routes", fm::emptyArr());
  return b.build();
}

Value list(const Value& arr, const std::function<void(std::vector<Value>&)>& f) {
  std::vector<Value> xs;
  for (size_t i = 0; i < arr.size(); ++i) xs.push_back(arr.at(i));
  f(xs);
  return fm::makeArr(std::move(xs));
}

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint stroke(SkColor c, float w) { SkPaint p = fill(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }

void word(SkCanvas* c, const Ctx& x, const std::string& s, SkRect r, float size, SkColor col, bool bold, bool centre) {
  auto p = x.text.paragraph(s, size, col, 1000, bold);
  const float w = p->getMaxIntrinsicWidth();
  c->save();
  c->clipRect(r);
  p->paint(c, centre && w < r.width() ? r.centerX() - w / 2 : r.left(), r.centerY() - p->getHeight() / 2);
  c->restore();
}

void sideways(SkCanvas* c, const Ctx& x, const std::string& s, SkRect r) {
  auto p = x.text.paragraph(s, x.th.fs2, flatPage(0xffc9ccd6), 1000, true);
  const float w = std::min(p->getMaxIntrinsicWidth(), r.height()), h = p->getHeight();
  c->save();
  c->translate(r.centerX() - h / 2, r.centerY() + w / 2);
  c->rotate(-90);
  c->clipRect(SkRect::MakeWH(w, h));
  p->paint(c, 0, 0);
  c->restore();
}

void chevron(SkCanvas* c, SkRect r, bool right, SkColor col) {
  const float s = right ? 1 : -1, cx = r.centerX(), cy = r.centerY();
  SkPathBuilder a;
  a.moveTo(cx - 2 * s, cy - 4).lineTo(cx + 2 * s, cy).lineTo(cx - 2 * s, cy + 4);
  c->drawPath(a.detach(), stroke(col, 1.6f));
}
}  // namespace

const std::vector<std::pair<std::string, std::string>>& MacroPanel::kinds() {
  static const auto k = [] {
    std::vector<std::pair<std::string, std::string>> o;
    for (auto& q : kKinds) o.push_back({q.id, q.name});
    return o;
  }();
  return k;
}

Value macroNew() {
  std::vector<Value> xs;
  for (int i = 0; i < 4; ++i) xs.push_back(itemNew("dial", i * 2, 0, 2, 2, "Macro " + std::to_string(i + 1), kCols[i], .5));
  return with(fm::emptyObj(), "items", fm::makeArr(std::move(xs)));
}

double macroRouteAt(const Value& r, double v, double v2) {
  double f = r.get("ax").str() == "y" ? v2 : v;
  if (flag(r, "inv")) f = 1 - f;
  const double a = num(r, "a", 0), b = num(r, "b", 1);
  return std::clamp(a + (b - a) * f, 0.0, 1.0);
}

Value macroItem(const Value& m, const std::string& id) {
  const Value L = m.get("items");
  for (size_t i = 0; i < L.size(); ++i) if (L.at(i).get("id").str() == id) return L.at(i);
  return Value();
}

Value macroWith(const Value& m, const std::string& id, const std::function<Value(const Value&)>& f) {
  return with(m, "items", list(m.get("items"), [&](std::vector<Value>& xs) {
    for (auto& v : xs) if (v.get("id").str() == id) v = f(v);
  }));
}

MacroPanel::MacroPanel() {
  height(kH);
  row();
  card = 10;
  outset = 4;
  View* room = add<View>();  // the grid is painted by this view; the inspector stands beside it
  room->grow(1);
  setHidden(true);
}

void MacroPanel::set(const Value& macro, const Value& tracks, const std::string& tid) {
  fTracks = tracks;
  if (tid != fTid) { fTyped = {}; fTid = tid; fSel.clear(); fEdit = false; fHeld = {}; }
  if (macro.sameNode(fMacro) && hidden() == !macro.isObj()) return;
  fMacro = macro;
  setHidden(!macro.isObj());
  if (parent()) parent()->setHidden(hidden());
  read();
}

void MacroPanel::read() {
  fItems.clear();
  const Value L = fMacro.get("items");
  for (size_t i = 0; i < L.size(); ++i) {
    const Value o = L.at(i);
    It t;
    t.id = std::string(o.get("id").str());
    t.kind = std::string(o.get("kind").str());
    t.name = std::string(o.get("name").str());
    t.x = std::max(0, (int)num(o, "x", 0));
    t.w = std::clamp((int)num(o, "w", 1), 1, 16);
    t.h = std::clamp((int)num(o, "h", 1), 1, kRows);
    t.y = std::clamp((int)num(o, "y", 0), 0, kRows - t.h);
    const Value col = o.get("col");
    t.col = song::parseColor(col.isStr() ? col.str() : "", 0xff4cc9f0);
    t.v = std::clamp(num(o, "v", 0), 0.0, 1.0);
    t.v2 = std::clamp(num(o, "v2", .5), 0.0, 1.0);
    t.tog = flag(o, "tog");
    t.routes = (int)o.get("routes").size();
    fItems.push_back(std::move(t));
  }
  if (!fSel.empty() && !macroItem(fMacro, fSel).isObj()) fSel.clear();
  resize();
  if (!fHeld.part) later();  // while a slider of the inspector is dragged it stays the same views
  invalidate();
}

int MacroPanel::cols() const {
  int n = 8;
  for (auto& t : fItems) n = std::max(n, t.x + t.w);
  return n + (fEdit ? 2 : 0);
}

void MacroPanel::resize() {
  const bool insp = fEdit && !fSel.empty() && !fClosed;
  width(fClosed ? kSlim : kLeft * 2 + cols() * kCellW + (insp ? kInspW : 0));
  relayout();
}

void MacroPanel::setClosed(bool c) {
  if (c == fClosed) return;
  fClosed = c;
  if (c) setDesign(false);
  tip = c ? "Macros: click to open" : "";
  resize();
  later();
  invalidate();
}

void MacroPanel::setDesign(bool on) {
  if (fEdit == on) return;
  fEdit = on;
  fSel.clear();
  resize();
  later();
  invalidate();
}

void MacroPanel::setLearning(const std::string& id) {
  if (id == fLearn) return;
  fLearn = id;
  invalidate();
}

SkRect MacroPanel::cell(const It& t) const {
  return SkRect::MakeXYWH(kLeft + t.x * kCellW, kTop + t.y * kRowH, t.w * kCellW - kGap, t.h * kRowH - kGap);
}

SkRect MacroPanel::rect(Hit h) const {
  if (fClosed) return h.part == Close ? bounds() : SkRect::MakeEmpty();
  const float gridR = kLeft * 2 + cols() * kCellW;
  switch (h.part) {
    case Close: return SkRect::MakeXYWH(4, 4, 18, 18);
    case Title: return SkRect::MakeXYWH(24, 4, 50, 18);
    case Remove: return SkRect::MakeXYWH(gridR - 26, 3, 20, 20);
    case Design: return SkRect::MakeXYWH(gridR - 84, 3, 54, 20);
    case Add: return fEdit && h.i >= 0 && h.i < 6 ? SkRect::MakeXYWH(78 + h.i * 34, 3, 32, 20) : SkRect::MakeEmpty();
    default: break;
  }
  if (h.i < 0 || h.i >= (int)fItems.size()) return SkRect::MakeEmpty();
  const It& t = fItems[(size_t)h.i];
  const SkRect r = cell(t);
  if (h.part == Item) return r;
  if (h.part == Corner) return fEdit ? SkRect::MakeLTRB(r.right() - 11, r.bottom() - 11, r.right(), r.bottom()) : SkRect::MakeEmpty();
  if (t.kind == "label") return h.part == Name ? r : SkRect::MakeEmpty();
  if (h.part == Link) return SkRect::MakeXYWH(r.right() - 15, r.top() + 1, 14, 12);
  if (h.part == Name) return SkRect::MakeLTRB(r.left() + 3, r.top() + 1, r.right() - 16, r.top() + 13);
  if (h.part == Body) return SkRect::MakeLTRB(r.left() + 3, r.top() + 13, r.right() - 3, r.bottom() - (t.h >= 2 && t.kind != "btn" ? 13 : 2));
  return SkRect::MakeEmpty();
}

MacroPanel::Hit MacroPanel::hitAt(SkPoint p) const {
  auto in = [&](Hit h) { return rect(h).contains(p.x(), p.y()); };
  if (in({Close})) return {Close};
  if (fClosed) return {};
  for (Part q : {Design, Remove}) if (in({q})) return {q};
  for (int i = 0; i < 6; ++i) if (in({Add, i})) return {Add, i};
  for (int i = (int)fItems.size(); i-- > 0;) {
    if (!in({Item, i})) continue;
    for (Part q : {Corner, Link, Name, Body}) if (in({q, i})) return {q, i};
    return {Item, i};
  }
  return {};
}

bool MacroPanel::free(int x, int y, int w, int h, int but) const {
  for (int i = 0; i < (int)fItems.size(); ++i) {
    const It& o = fItems[(size_t)i];
    if (i != but && x < o.x + o.w && x + w > o.x && y < o.y + o.h && y + h > o.y) return false;
  }
  return true;
}

void MacroPanel::place(int w, int h, int& x, int& y) const {
  for (x = 0; x < 80; ++x)
    for (y = 0; y <= kRows - h; ++y) if (free(x, y, w, h, -1)) return;
  x = y = 0;
}

void MacroPanel::edit(const std::string& id, const char* key, Value v, bool live) {
  fMacro = macroWith(fMacro, id, [&](const Value& o) { return with(o, key, v); });
  if (write) write(fMacro, live);
}

void MacroPanel::editRoute(int r, const char* key, Value v, bool live) {
  const Value it = macroItem(fMacro, fSel);
  edit(fSel, "routes", list(it.get("routes"), [&](std::vector<Value>& xs) { if (r < (int)xs.size()) xs[(size_t)r] = with(xs[(size_t)r], key, v); }), live);
}

void MacroPanel::turn(int i, SkPoint p, int phase, uint32_t mods) {
  It& t = fItems[(size_t)i];
  const SkRect b = rect({Body, i});
  const double fx = std::clamp((p.x() - b.left()) / b.width(), 0.f, 1.f), fy = std::clamp((b.bottom() - p.y()) / b.height(), 0.f, 1.f);
  if (phase < 2) {
    if (t.tog && t.kind != "xy") {  // an on / off control: a click turns it over, a drag sets it
      const float d = t.kind == "hs" ? p.x() - fFrom.x() : fFrom.y() - p.y();
      if (phase == 1 && std::fabs(d) > 6) { t.v = d > 0; fMoved = true; }
    } else if (t.kind == "dial") {
      t.v = std::clamp(fV0 + (fFrom.y() - p.y()) / (mods & kShift ? 600 : 160), 0.0, 1.0);
    } else if (t.kind == "hs") {
      t.v = fx;
    } else if (t.kind == "vs") {
      t.v = fy;
    } else {
      t.v = fx;
      t.v2 = fy;
    }
  } else if (t.tog && t.kind != "xy" && !fMoved) {
    t.v = t.v > .5 ? 0 : 1;
    if (onTurn) onTurn(t.id, t.v, t.v2, 1);
  }
  invalidate(cell(t).makeOutset(2, 2));
  const std::string id = t.id;
  const double v = t.v, v2 = t.v2;  // (what comes next may read the song again)
  if (onTurn) onTurn(id, v, v2, phase);
  if (phase == 0 && onTurn && t.kind != "dial" && !t.tog) onTurn(id, v, v2, 1);  // a slider jumps to the pointer
}

bool MacroPanel::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Move && !fHeld.part) {
    const Hit h = hitAt(p);
    if (!(h == fHot)) {
      fHot = h;
      tip = fClosed ? "Macros: click to open"
            : h.part == Close ? "Collapse the macros"
            : h.part == Design ? "Design: add, move, resize and link controls"
            : h.part == Remove ? "Remove the macro device"
            : h.part == Add ? std::string("Add: ") + kKinds[h.i].name
            : h.part == Link ? "Link: turn on, then move any control anywhere in Fortuan (other tracks, the Mixer, effects) to put it under this macro. Click again to stop"
                             : "";
      invalidate();
    }
    return false;
  }
  if (e.kind == PointerEvent::Down) {
    if (e.button != 0) return false;
    const Hit h = hitAt(p);
    fFrom = p;
    fMoved = false;
    switch (h.part) {
      case Close: if (onClosed) onClosed(!fClosed); return true;
      case Design: setDesign(!fEdit); return true;
      case Remove: if (onRemove) onRemove(); return true;
      case Add: {
        const Kind& k = kKinds[h.i];
        int x, y;
        place(k.w, k.h, x, y);
        const std::string kind = k.id, nm = k.name;
        const Value it = itemNew(kind, x, y, k.w, k.h, kind == "label" ? "Section" : nm.substr(0, nm.find(' ')) + " " + std::to_string(fItems.size() + 1),
                                 kCols[fItems.size() % 8], kind == "btn" ? 0 : .5);
        fSel = std::string(it.get("id").str());
        if (write) write(with(fMacro, "items", list(fMacro.get("items"), [&](std::vector<Value>& xs) { xs.push_back(it); })), false);
        return true;
      }
      case Link: if (onLearn) onLearn(fItems[(size_t)h.i].id); return true;
      case None: return false;
      default: break;
    }
    It& t = fItems[(size_t)h.i];
    fWas = t;
    if (fEdit || h.part == Name) {
      fHeld = {h.part == Corner ? Corner : Name, h.i};
      if (fEdit && fSel != t.id) { fSel = t.id; resize(); later(); invalidate(); }
      return true;
    }
    if (h.part != Body) return true;
    if (t.kind == "btn") {
      t.v = t.v > .5 ? 0 : 1;
      const std::string id = t.id;
      const double v = t.v;
      invalidate(cell(t));
      if (onTurn) for (int ph = 0; ph < 3; ++ph) onTurn(id, v, .5, ph);
      return true;
    }
    fHeld = h;
    fV0 = t.v;
    turn(h.i, p, 0, e.mods);
    return true;
  }
  if (!fHeld.part || fHeld.i >= (int)fItems.size()) { fHeld = {}; return false; }
  const bool up = e.kind == PointerEvent::Up;
  if (fHeld.part == Body) {
    const int i = fHeld.i;
    if (up) fHeld = {};
    turn(i, p, up ? 2 : 1, e.mods);
    return true;
  }
  // moving or sizing on the grid, never over another control
  It& t = fItems[(size_t)fHeld.i];
  const int dx = (int)std::lround((p.x() - fFrom.x()) / kCellW), dy = (int)std::lround((p.y() - fFrom.y()) / kRowH);
  if (fHeld.part == Corner) {
    const int w = std::clamp(fWas.w + dx, 1, 16), h = std::clamp(fWas.h + dy, 1, kRows - t.y);
    if (free(t.x, t.y, w, h, fHeld.i)) { t.w = w; t.h = h; }
  } else {
    const int x = std::max(0, fWas.x + dx), y = std::clamp(fWas.y + dy, 0, kRows - t.h);
    if (free(x, y, t.w, t.h, fHeld.i)) { t.x = x; t.y = y; }
  }
  invalidate();
  if (up) {
    fHeld = {};
    if (t.x != fWas.x || t.y != fWas.y || t.w != fWas.w || t.h != fWas.h) {
      const It n = t;
      fMacro = macroWith(fMacro, n.id, [&](const Value& o) {
        return with(with(with(with(o, "x", Value::num(n.x)), "y", Value::num(n.y)), "w", Value::num(n.w)), "h", Value::num(n.h));
      });
      resize();
      if (write) write(fMacro, false);
    }
  }
  return true;
}

// ---- drawing
void MacroPanel::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float rad = cardCorner(10);
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fill(cardBody(0xff15171d)));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), stroke(cardEdge(withAlpha(SK_ColorWHITE, 0.1f)), 1));
  const SkColor ink = flatPage(0xffe6e8ee);
  Lit light(this, c, x);
  if (!fClosed) {
    if (fEdit) light.lamp(rect({Design}), x.th.onTop);
    for (int i = 0; i < (int)fItems.size(); ++i) {
      const It& t = fItems[(size_t)i];
      if (t.kind == "label") continue;
      if (fLearn == t.id) light.lamp(rect({Link, i}), kLearning);
      if (pad(t) && t.v > .5) light.lamp(rect({Body, i}), t.col);
    }
  }
  light.ready();
  if (fClosed) {
    chevron(c, SkRect::MakeXYWH(5, 6, 20, 18), true, hovered() ? SK_ColorWHITE : flatPage(0xffa9adba));
    sideways(c, x, "Macros \xC2\xB7 " + std::to_string(fItems.size()), SkRect::MakeLTRB(0, 28, b.right(), b.bottom() - 8));
    return;
  }
  chevron(c, rect({Close}), false, fHot.part == Close ? SK_ColorWHITE : flatPage(0xffa9adba));
  word(c, x, "Macros", rect({Title}), 12.5f, ink, true, false);
  if (fEdit) {
    static const char* names[] = {"Dial", "Hor", "Vert", "XY", "Btn", "Text"};
    for (int i = 0; i < 6; ++i) {
      const SkRect r = rect({Add, i});
      light.button(r, {false, fHot == Hit{Add, i}, false, false, false, 0, 4});
      word(c, x, names[i], r, 10.5f, ink, false, true);
    }
  }
  const SkRect d = rect({Design}), rm = rect({Remove});
  light.button(d, {fEdit, fHot.part == Design, false, false, false, 0, 4});
  word(c, x, fEdit ? "Done" : "Design", d, 11, ink, false, true);
  light.button(rm, {false, fHot.part == Remove, false, false, false, 0, 4});
  const SkPaint q = stroke(flatPage(0xffa9adba), 1.4f);
  c->drawLine(rm.centerX() - 3.5f, rm.centerY() - 3.5f, rm.centerX() + 3.5f, rm.centerY() + 3.5f, q);
  c->drawLine(rm.centerX() + 3.5f, rm.centerY() - 3.5f, rm.centerX() - 3.5f, rm.centerY() + 3.5f, q);
  if (fEdit) {  // the grid shows while designing
    const SkPaint g = stroke(withAlpha(SK_ColorWHITE, 0.05f), 1);
    const float r = kLeft + cols() * kCellW - kGap, bot = kTop + kRows * kRowH - kGap;
    for (int i = 0; i <= cols(); ++i) c->drawLine(kLeft + i * kCellW - 2, kTop, kLeft + i * kCellW - 2, bot, g);
    for (int i = 0; i <= kRows; ++i) c->drawLine(kLeft, kTop + i * kRowH - 2, r, kTop + i * kRowH - 2, g);
  }
  for (int i = 0; i < (int)fItems.size(); ++i) paintItem(c, x, i, light);
}

void MacroPanel::paintItem(SkCanvas* c, const Ctx& x, int i, Lit& light) {
  const It& t = fItems[(size_t)i];
  const SkRect r = cell(t);
  const SkColor ink = flatPage(0xffd9dce6);
  if (t.kind == "label") {
    word(c, x, t.name, r.makeInset(3, 0), 12, t.col, true, false);
    c->drawRect(SkRect::MakeLTRB(r.left(), r.bottom() - 3, r.right(), r.bottom() - 1), fill(t.col));
  } else {
    if (!x.th.flat) c->drawRRect(cornered(r, 7), fill(withAlpha(SK_ColorWHITE, 0.035f)));  // the flat look: no box in the box
    if (!x.th.flat || fEdit) c->drawRRect(cornered(r.makeInset(0.5f, 0.5f), 7), stroke(fEdit ? withAlpha(t.col, 0.5f) : withAlpha(SK_ColorWHITE, 0.07f), 1));
    SkRect nm = rect({Name, i});
    if (t.routes) {  // how many knobs it moves
      const SkRect k = SkRect::MakeXYWH(nm.right() - 11, nm.top() + 1, 11, 10);
      c->drawRRect(cornered(k, 4), fill(t.col));
      word(c, x, std::to_string(t.routes), k, 8.5f, flatPage(0xff111111), true, true);
      nm.fRight -= 13;
    }
    word(c, x, t.name, nm, 10.5f, ink, false, false);
    const SkRect ln = rect({Link, i});
    const bool on = fLearn == t.id;
    if (on) { c->drawRRect(cornered(ln, 3), fill(kLearning)); light.edge(ln, ctlCorner(3), true); }
    const SkPaint lp = stroke(on ? SK_ColorWHITE : fHot == Hit{Link, i} ? SK_ColorWHITE : flatPage(0xff8d92a3), 1.3f);
    c->save();
    c->rotate(-45, ln.centerX(), ln.centerY());
    c->drawRRect(cornered(SkRect::MakeXYWH(ln.centerX() - 5, ln.centerY() - 2, 5.5f, 4), 2), lp);
    c->drawRRect(cornered(SkRect::MakeXYWH(ln.centerX() - 0.5f, ln.centerY() - 2, 5.5f, 4), 2), lp);
    c->restore();
    const SkRect b = rect({Body, i});
    const bool lit = t.v > .5;
    if (pad(t)) {
      light.button(b, {lit, fHot == Hit{Body, i}, false, false, lit, t.col, 5});
      word(c, x, lit ? "On" : "Off", b, 10.5f, lit ? flatPage(0xff111111) : flatPage(0xffa9adba), true, true);
    } else if (t.kind == "dial") {
      const float R = std::min(b.width(), b.height()) / 2 - 2;
      const SkPoint m{b.centerX(), b.centerY()};
      const SkRect a = SkRect::MakeXYWH(m.x() - R, m.y() - R, 2 * R, 2 * R);
      const float w = std::max(2.5f, R * 0.22f);
      if (t.tog) {
        c->drawCircle(m, R, fill(lit ? withAlpha(t.col, 0.22f) : wellGround(0xff12141b)));
        c->drawCircle(m, R, stroke(lit ? t.col : withAlpha(SK_ColorWHITE, 0.12f), w));
        word(c, x, lit ? "On" : "Off", a, 9.5f, lit ? SK_ColorWHITE : flatPage(0xff7d8394), true, true);
      } else if (x.th.flat) {  // the dial system's cap and pointer
        fn::ui::strip::capDial(c, x.th, m, std::min(44.f, (R + 2) * 2), t.v, 135, 405, 0, t.col, x.th.ink);
      } else {
        c->drawCircle(m, R, fill(wellGround(0xff12141b)));
        c->drawArc(a, 135, 270, false, stroke(withAlpha(SK_ColorWHITE, 0.12f), w));
        SkPaint v = stroke(t.col, w);
        v.setStrokeCap(SkPaint::kRound_Cap);
        if (t.v > 0.002) c->drawArc(a, 135, 270 * (float)t.v, false, v);
        const float g = (135 + 270 * (float)t.v) * 3.14159265f / 180;
        SkPaint n = stroke(SK_ColorWHITE, 2);
        n.setStrokeCap(SkPaint::kRound_Cap);
        c->drawLine(m.x() + R * .25f * std::cos(g), m.y() + R * .25f * std::sin(g), m.x() + R * .68f * std::cos(g), m.y() + R * .68f * std::sin(g), n);
      }
    } else if (t.kind == "hs") {
      const SkRect s = SkRect::MakeXYWH(b.left(), b.centerY() - 3, b.width(), 6);
      const float px = s.left() + s.width() * (float)t.v;
      c->drawRRect(cornered(s, 3), fill(wellGround(0xff0c0d12)));
      c->drawRRect(cornered(SkRect::MakeLTRB(s.left(), s.top(), px, s.bottom()), 3), fill(t.col));
      c->drawRRect(cornered(SkRect::MakeXYWH(std::clamp(px - 4, s.left(), s.right() - 8), b.centerY() - 6, 8, 12), 3), fill(flatPage(0xffe8ecf4)));
    } else if (t.kind == "vs") {
      const SkRect s = SkRect::MakeXYWH(b.centerX() - 4, b.top() + 1, 8, b.height() - 2);
      const float py = s.bottom() - s.height() * (float)t.v;
      c->drawRRect(cornered(s, 4), fill(wellGround(0xff0c0d12)));
      c->drawRRect(cornered(SkRect::MakeLTRB(s.left(), py, s.right(), s.bottom()), 4), fill(t.col));
      c->drawRRect(cornered(SkRect::MakeXYWH(s.centerX() - 8, std::clamp(py - 4, s.top(), s.bottom() - 8), 16, 8), 3), fill(flatPage(0xffe8ecf4)));
    } else {  // XY pad
      c->drawRRect(cornered(b, 5), fill(wellGround(0xff0d0e13)));
      const SkPaint g = stroke(withAlpha(SK_ColorWHITE, 0.05f), 1);
      for (int k = 1; k < 4; ++k) {
        c->drawLine(b.left() + b.width() * k / 4, b.top(), b.left() + b.width() * k / 4, b.bottom(), g);
        c->drawLine(b.left(), b.top() + b.height() * k / 4, b.right(), b.top() + b.height() * k / 4, g);
      }
      c->drawRRect(cornered(b.makeInset(0.5f, 0.5f), 5), stroke(withAlpha(SK_ColorWHITE, 0.09f), 1));
      const SkPoint m{b.left() + b.width() * (float)t.v, b.bottom() - b.height() * (float)t.v2};
      c->save();
      c->clipRect(b);
      if (!x.th.flat) c->drawCircle(m, 10, fill(withAlpha(t.col, 0.25f)));
      c->drawCircle(m, 6, fill(t.col));
      c->restore();
    }
    if (t.h >= 2 && t.kind != "btn") {
      std::string s = std::to_string((int)std::lround(t.v * 100));
      if (t.kind == "xy") s += " \xC2\xB7 " + std::to_string((int)std::lround(t.v2 * 100));
      word(c, x, s, SkRect::MakeLTRB(r.left() + 2, r.bottom() - 13, r.right() - 2, r.bottom() - 1), 10, flatPage(0xff9fb4d6), true, true);
    }
  }
  if (!fEdit) return;
  if (fSel == t.id) c->drawRRect(cornered(r, 7), stroke(t.col, 2));
  const SkRect k = rect({Corner, i});
  SkPathBuilder a;
  a.moveTo(k.right() - 2, k.top() + 2).lineTo(k.right() - 2, k.bottom() - 2).lineTo(k.left() + 2, k.bottom() - 2).close();
  c->drawPath(a.detach(), fill(withAlpha(t.col, 0.8f)));
}

// ---- Design: the picked control's name, colour and knobs
std::string MacroPanel::knobName(const std::string& pid) const {
  const song::Knob k = song::findKnob(fTracks, pid);
  if (!k) return "Removed";
  std::string n = k.name();
  if (k.track != fTid && k.ti >= 0) n = std::string(fTracks.at((size_t)k.ti).get("name").str()) + " \xC2\xB7 " + n;
  return n;
}

void MacroPanel::later() { fDirty = true; wakeAt(now()); }
void MacroPanel::wake(double t) {
  if (!fTyped.first.empty()) {
    if (fTypedAt < 0) fTypedAt = t + 0.6;
    if (t >= fTypedAt - 1e-6) typed();
    else wakeAt(fTypedAt);
  }
  if (fDirty) { fDirty = false; inspector(); }
}
void MacroPanel::typed() {
  if (fTyped.first.empty()) return;
  const auto t = fTyped;
  fTyped = {};
  if (macroItem(fMacro, t.first).isObj()) edit(t.first, "name", Value::str(t.second), false);
}

namespace {
class ColorDot : public View {
 public:
  ColorDot(SkColor c, bool on, std::function<void()> f) : fC(c), fOn(on), fRun(std::move(f)) { width(16).height(16); }
  void paint(SkCanvas* c, const Ctx&) override {
    c->drawRRect(cornered(bounds().makeInset(1.5f, 1.5f), 4), fill(fC));
    if (fOn) c->drawRRect(cornered(bounds().makeInset(1, 1), 4), stroke(SK_ColorWHITE, 1.6f));
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    auto f = fRun;
    f();
    return true;
  }
  std::string describe() const override { return "colour"; }
 private:
  SkColor fC;
  bool fOn;
  std::function<void()> fRun;
};
}  // namespace

void MacroPanel::inspector() {
  const Value it = fEdit && !fClosed ? macroItem(fMacro, fSel) : Value();
  // the same control with the same knobs: the fields stay as they are (a name being typed, a slider being dragged)
  std::string sig;
  if (it.isObj()) {
    sig = fSel + "|" + std::string(it.get("col").str());
    const Value R = it.get("routes");
    for (size_t i = 0; i < R.size(); ++i) sig += "|" + std::string(R.at(i).get("pid").str()) + (flag(R.at(i), "inv") ? "i" : "") + std::string(R.at(i).get("ax").str());
  }
  if (sig == fShown) return;
  fShown = sig;
  if (fInsp) { removeChild(fInsp); fInsp = nullptr; }
  if (!it.isObj()) return;
  fInsp = add<ScrollView>();
  fInsp->width(kInspW - 6).height(kH - 6).margin(3);
  fInsp->clips = true;
  View* in = fInsp->content();
  in->padding(5, 6).gap(5);
  View* top = in->add<View>();
  top->row().gap(5).alignItems(1);
  auto* nm = top->add<TextField>(std::string(it.get("name").str()), "Macro name", 170);
  const std::string id = fSel;
  nm->onChange = [this, id](const std::string& s) {  // one step a moment after the last letter
    fTyped = {id, utf8::cut(s, 32)};
    fTypedAt = -1;
    wakeAt(now());
  };
  nm->onEnter = [this](const std::string&) { typed(); };
  auto* del = top->add<Button>("Delete", [this, id] {
    if (write) write(with(fMacro, "items", list(fMacro.get("items"), [&](std::vector<Value>& xs) {
      xs.erase(std::remove_if(xs.begin(), xs.end(), [&](const Value& v) { return v.get("id").str() == id; }), xs.end());
    })), false);
  });
  del->tip = "Delete this control";
  View* cs = in->add<View>();
  cs->row().gap(4);
  for (const char* k : kCols)
    cs->add<ColorDot>(song::parseColor(k, 0), it.get("col").str() == k, [this, id, k] { edit(id, "col", Value::str(k), false); });
  if (it.get("kind").str() == "label") { relayout(); return; }
  const Value R = it.get("routes");
  const bool xy = it.get("kind").str() == "xy";
  if (!R.size()) {
    in->add<Label>("Linked to nothing yet. Click the link button on", 1, Label::Lab);
    in->add<Label>("the control, then move any knob or fader.", 1, Label::Lab);
  }
  for (size_t i = 0; i < R.size(); ++i) {
    const Value r = R.at(i);
    const int ri = (int)i;
    View* line = in->add<View>();
    line->row().gap(4).alignItems(1);
    auto* l = line->add<Label>(knobName(std::string(r.get("pid").str())), 1, Label::Ink);
    l->lines(1).grow(1).shrink(1);
    if (xy) line->add<Button>(r.get("ax").str() == "y" ? "Y" : "X", [this, ri, y = r.get("ax").str() == "y"] { editRoute(ri, "ax", Value::str(y ? "x" : "y"), false); })->tip = "Which direction of the pad moves it";
    auto* inv = line->add<Button>("Invert", [this, ri, on = flag(r, "inv")] { editRoute(ri, "inv", Value::boolean(!on), false); });
    inv->setOn(flag(r, "inv"));
    line->add<IconButton>(IconButton::Close, [this, ri, id] {
      const Value now = macroItem(fMacro, id);
      edit(id, "routes", list(now.get("routes"), [&](std::vector<Value>& xs) { if (ri < (int)xs.size()) xs.erase(xs.begin() + ri); }), false);
    }, "Unlink")->width(18).height(18);
    View* rg = in->add<View>();
    rg->row().gap(5).alignItems(1);
    for (const char* k : {"a", "b"}) {
      rg->add<Label>(*k == 'a' ? "from" : "to", 1, Label::Lab);
      auto* s = rg->add<Slider>(92);
      s->number = true;
      s->setValue((float)num(r, k, *k == 'a' ? 0 : 1));
      s->onRelease = true;
      s->onChange = [this, ri, k, id](float v) {
        editRoute(ri, k, Value::num(std::round(v * 100) / 100), true);
        const Value now = macroItem(fMacro, id);  // its knob goes along, in the same step
        if (onTurn) for (int ph = 0; ph < 3; ++ph) onTurn(id, num(now, "v", 0), num(now, "v2", .5), ph);
      };
    }
  }
  relayout();
}

}  // namespace fn::dev
