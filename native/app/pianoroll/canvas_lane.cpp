// Fortuan Native: the lane under the notes (Ilja's picks of 23 Dec 2026): loudness as flags, or as ribbon, dots, bars, lines,
// stems or heat; a note's chance, slide and pressure in lanes of their own; the lane names in the key column, never over a
// note's mark; and lines and curves pulled across a lane, which every note under them follows.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "pianoroll/feel.h"
#include "pianoroll/note_calm.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/glide.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

// =====================================================================================================================
// what a lane shows of a note, 0..1

namespace {
constexpr double kSlide = 12;  // semitones from the lane's middle to its edge

double lastOf(const pr::Note& n, const char* key, double none) {  // the last point of a drawn curve
  if (!n.raw.isObj() || !n.raw.get("nex").isObj()) return none;
  const fm::Value p = n.raw.get("nex").get(key);
  return p.size() ? p.at(p.size() - 1).at(1).num() : none;
}
double pressDepth(const pr::Note& n) {
  if (!n.raw.isObj() || !n.raw.get("nex").isObj()) return 0;
  const fm::Value p = n.raw.get("nex").get("pp");
  double lo = 1;
  for (size_t i = 0; i < p.size(); ++i) lo = std::min(lo, p.at(i).at(1).num());
  return std::clamp(1 - lo, 0.0, 1.0);
}
bool upward(const std::string& id) { return id == "up" || id == "lift" || id == "drop"; }
}  // namespace

bool PianoRoll::noteLane() const { return laneKey.empty() || laneKey == "vel" || laneKey == "ch" || laneKey == "ps" || laneKey == "pp" || laneKey == "pt"; }

double PianoRoll::laneVal(const pr::Note& n) const {
  if (laneKey == "ch") return pr::chanceOf(n);
  if (laneKey == "pp") return pressDepth(n);
  if (laneKey == "pt") return pr::padAt(pr::padOf(n), 0);  // where the finger lands
  if (laneKey == "ps") {
    double a = 0;
    const std::string id = pr::slideShapeOf(n, &a);
    return std::clamp(0.5 + (id.empty() ? pr::glidePeak(pr::glideOf(n)) : upward(id) ? a : -a) / (2 * kSlide), 0.0, 1.0);
  }
  return n.v;
}

double PianoRoll::laneRest() const { return laneKey == "ch" ? 1 : laneKey == "ps" || laneKey == "pt" ? 0.5 : laneKey == "pp" ? 0 : 0.8; }

void PianoRoll::setLaneVal(pr::Note& n, double v, bool fine) const {
  v = std::clamp(v, 0.0, 1.0);
  if (laneKey == "ch") pr::setChance(n, fine ? v : std::round(v * 20) / 20);
  else if (laneKey == "pt") {  // the whole path moves with its start
    if (!fine) v = std::fabs(v - 0.5) < 0.02 ? 0.5 : std::round(v * 100) / 100;
    pr::Glide g = pr::padOf(n);
    const double by = v - pr::padAt(g, 0);
    if (g.empty()) g = {{0, 0.5, false}};
    for (pr::GlidePt& p : g) p.v += by;
    pr::setPad(n, g);
  } else if (laneKey == "pp") {
    const std::string id = pr::pressShapeOf(n, nullptr);
    pr::setPressShape(n, v < 0.02 ? "" : id.empty() ? "in" : id, v);
  } else if (laneKey == "ps") {  // whole semitones; the shape stays, turned over when the slide changes sides
    const double st = fine ? 0.25 : 1, a = std::round((v - 0.5) * 2 * kSlide / st) * st;
    std::string id = pr::slideShapeOf(n, nullptr);
    if (pr::Glide g = pr::glideOf(n); id.empty() && a != 0 && pr::glidePeak(g) != 0) {  // drawn by hand: its shape stays, further or less far
      const double k = a / pr::glidePeak(g);
      for (pr::GlidePt& q : g) q.v *= k;
      pr::setGlide(n, g);
      return;
    }
    if (id.empty()) id = "up";
    if (upward(id) != (a > 0)) {
      for (auto [u, d] : {std::pair{"up", "down"}, {"lift", "fall"}, {"drop", "scoop"}})
        if (id == u) { id = d; break; }
        else if (id == d) { id = u; break; }
    }
    pr::setSlideShape(n, a == 0 ? "" : id, std::fabs(a));
  } else n.v = std::max(0.02, v);
}

std::string PianoRoll::laneText(double v) const {
  char t[24];
  if (laneKey == "ch" || laneKey == "pp" || laneKey == "pt") std::snprintf(t, sizeof t, "%d%%", (int)std::lround(v * 100));
  else if (laneKey == "ps") std::snprintf(t, sizeof t, "%+g st", std::round((v - 0.5) * 2 * kSlide * 4) / 4 + 0.0);
  else std::snprintf(t, sizeof t, "%d", (int)std::lround(v * 127));
  return t;
}

// what the undo list calls it
const char* PianoRoll::laneLabel() const { return laneKey == "ch" ? "Chance" : laneKey == "ps" ? "Note slide" : laneKey == "pp" ? "Note pressure" : laneKey == "pt" ? "Pad slide" : "Velocity"; }

// =====================================================================================================================
// the names in the key column

static std::string laneTitle(const std::string& k) {
  if (k.empty() || k == "vel") return "Velocity";
  static const std::pair<const char*, const char*> N[] = {{"ch", "Chance"}, {"ps", "Slide"}, {"pp", "Pressure"}, {"pt", "Pad slide"}, {"pb", "Bend"}, {"1", "Mod"}, {"7", "Volume"}, {"10", "Pan"},
                                                          {"11", "Express."}, {"64", "Sustain"}, {"74", "Bright"}};
  for (auto [id, l] : N) if (k == id) return l;
  return "CC " + k;
}

std::vector<PrCanvas::LaneName> PrCanvas::laneNames() const {
  std::vector<LaneName> out;
  if (!fR->velLane) return out;
  std::vector<std::string> all = {"vel", "ch", "ps", "pp", "pt"};
  const std::string now = fR->laneKey.empty() ? "vel" : fR->laneKey;
  if (!fR->noteLane()) all.push_back(now);
  constexpr float H = 15;
  const size_t room = (size_t)std::max(2.f, std::floor((laneH() - 7) / H)) - 1;  // the last row opens the list of every lane
  if (all.size() > room) {
    all.resize(room);
    if (std::find(all.begin(), all.end(), now) == all.end()) all.back() = now;
  }
  all.push_back("");
  const float step = std::min(H, (laneH() - 7) / (float)all.size());
  for (size_t i = 0; i < all.size(); ++i) out.push_back({all[i], SkRect::MakeXYWH(2, gridBottom() + 6 + (float)i * step, KEYW - 5, step - 1)});
  return out;
}

SkRect PrCanvas::laneNameRect(const std::string& key) const {  // "" = More
  for (const LaneName& n : laneNames()) if (n.key == key) return n.r;
  return SkRect::MakeEmpty();
}

SkRect PrCanvas::viewBtn() const {  // the small arrow in the lit name: how the lane is shown, or which controller it holds
  const SkRect r = fR->velLane ? laneNameRect(fR->laneKey.empty() ? "vel" : fR->laneKey) : SkRect::MakeEmpty();
  return r.isEmpty() ? r : SkRect::MakeLTRB(r.right() - 11, r.top(), r.right(), r.bottom());
}

SkRect PrCanvas::velBtn() const {  // the closed lane's name, right of the keys: a click opens it again
  return fR->velLane ? SkRect::MakeEmpty() : SkRect::MakeXYWH(KEYW + 5, gridBottom() - foot - 21, 66, 16);
}

static void chevron(SkCanvas* c, float cx, float cy, float d, SkColor ink) {
  SkPath v;
  v.moveTo(cx - 2.5f, cy - d); v.lineTo(cx, cy + d); v.lineTo(cx + 2.5f, cy - d);
  c->drawPath(v, picStroke(ink, 1.2f));
}

void PrCanvas::drawLaneNames(SkCanvas* c, const Ctx& x, Lit& lit) {
  const Theme& th = x.th;
  const bool light = !fR->inClip && th.light;
  const SkColor ink = light ? th.lab : pageC(0xffb9c0d0);
  if (const SkRect b = velBtn(); !b.isEmpty()) {
    c->drawRoundRect(b, 5, 5, fillP(light ? mix(th.panel, th.ink, 0.88f) : withAlpha(pageC(0xff1a1d28), 0.92f)));
    chevron(c, b.left() + 10, b.centerY(), -1.5f, ink);
    const std::string s = laneTitle(fR->laneKey);
    const SkFont f = x.text.inter(600, 9.5f);
    utf8::draw(c, s, b.left() + 17, b.centerY() + 3.4f, f, fillP(ink));
    return;
  }
  const std::string now = fR->laneKey.empty() ? "vel" : fR->laneKey;
  for (const LaneName& n : laneNames()) {
    const bool on = n.key == now, more = n.key.empty();
    const std::string s = more ? "More" : laneTitle(n.key);
    float fs = std::min(9.5f, n.r.height() - 3);
    SkFont f = x.text.inter(600, fs);
    if (const float w = utf8::width(f, s), room = n.r.width() - 3 - (on || more ? 11 : 2); w > room) f = x.text.inter(600, fs *= room / w);
    if (const float rad = std::min(th.radius + 1, 4.f); on) {
      c->drawRoundRect(n.r, rad, rad, fillP(th.accentFill));
      lit.edge(n.r, rad, true);
    }
    const SkColor k = on ? th.onAccent : ink;
    utf8::draw(c, s, n.r.left() + 3, n.r.centerY() + fs * 0.36f, f, fillP(k));
    if (on || more) chevron(c, n.r.right() - 6, n.r.centerY(), 1.4f, withAlpha(k, 0.8f));
  }
}

bool PrCanvas::laneNameDown(const PointerEvent& e, SkPoint p) {
  const SkRect w = winRect();
  auto below = [&](const SkRect& r) { return SkPoint{w.left() + r.left(), w.top() + r.bottom() + 2}; };
  auto menu = [&](SkPoint at) { fR->noteLane() ? fR->viewMenu(at) : fR->laneMenu(at); };
  if (const SkRect b = velBtn(); b.contains(p.x(), p.y())) {
    if (e.button == 1) { menu({w.left() + p.x(), w.top() + p.y()}); return true; }
    fR->velLane = true;
  } else {
    const std::string now = fR->laneKey.empty() ? "vel" : fR->laneKey;
    const std::vector<LaneName> names = laneNames();
    const auto hit = std::find_if(names.begin(), names.end(), [&](const LaneName& n) { return n.r.contains(p.x(), p.y()); });
    if (hit == names.end()) return false;
    if (hit->key.empty()) { fR->laneMenu(below(hit->r)); return true; }
    if (e.button == 1) {  // how it is shown
      if (hit->key != now) fR->setLane(hit->key);
      menu({w.left() + p.x(), w.top() + p.y()});
      return true;
    }
    if (hit->key != now) { fR->setLane(hit->key); fR->settingsChanged(); return true; }
    if (viewBtn().contains(p.x(), p.y())) { menu(below(hit->r)); return true; }
    fR->velLane = false;
  }
  fR->drawAll();
  fR->refreshBar();
  fR->settingsChanged();
  for (PrCanvas* k : fR->canvases()) k->needFit = fR->fold;
  invalidate();
  return true;
}

// =====================================================================================================================
// the lane

float PrCanvas::laneY(double v) const { return gridBottom() + 7 + float(1 - v) * (laneH() - 13); }
double PrCanvas::laneV(float y) const { return std::clamp(1.0 - (y - gridBottom() - 7) / (laneH() - 13), 0.0, 1.0); }

void PrCanvas::drawVel(SkCanvas* c, const Ctx& x, bool bright) {
  const Theme& th = x.th;
  const bool light = fR->inClip ? bright : th.light;
  const float top = gridBottom(), W = bounds().width(), H = bounds().height();
  const SkColor line = light ? SK_ColorBLACK : SK_ColorWHITE;
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, top, W, H));
  c->drawRect(SkRect::MakeLTRB(KEYW, top, W, H), fillP(fR->inClip ? withAlpha(SK_ColorBLACK, light ? 0.06f : 0.15f) : light ? withAlpha(SK_ColorWHITE, 0.3f) : withAlpha(0xff0a0c12, 0.33f)));
  drawGrid(c, top, H, line, true);
  if (fR->laneRest() == 0.5) c->drawRect(SkRect::MakeLTRB(KEYW, std::round(laneY(0.5)), W, std::round(laneY(0.5)) + 1), fillP(withAlpha(line, 0.16f)));
  if (fR->noteLane()) drawVelBars(c, x, bright);
  else if (part <= 0) drawCc(c, x);
  drawLine(c, light);
  c->restore();
  const SkColor ground = calmKeys(th, fR->inClip).ground;
  c->drawRect(SkRect::MakeLTRB(0, top, KEYW, H), fillP(ground));
  c->drawLine(0, top + 0.5f, W, top + 0.5f, lineP(withAlpha(line, 0.16f)));
  c->drawRect(SkRect::MakeXYWH(std::round(W / 2) - 14, top + 2, 28, 2), fillP(withAlpha(line, 0.22f)));  // the grip: drag to resize
}

void PrCanvas::drawVelBars(SkCanvas* c, const Ctx& x, bool bright) {
  const float W = bounds().width(), base = fR->laneRest() == 0.5 ? laneY(0.5) : bounds().height() - 5;
  const int look = fR->velView;
  const NoteInk K = noteInk(x.th, bright);
  const SkColor ink = K.flag;  // clearly the clip's colour beside the white of the selected ones
  std::vector<SkColor> inks;  // the window with several clips: each in its own
  if (part < 0 && fR->several()) for (int i = 0; i < (int)fR->parts.size(); ++i) inks.push_back(noteInk(x.th, bright, i).flag);
  const auto& N = fR->notes;
  struct Mark { int i; float x, w, y; double v; SkColor k; bool sel; };
  static thread_local std::vector<Mark> M;
  M.clear();
  float before = -1e9f, after = 1e9f;  // the ribbon runs on to the notes just outside the view
  for (int i = 0; i < (int)N.size(); ++i) {
    if (!mine(N[(size_t)i])) continue;
    const float bx = xOf(N[(size_t)i].s);
    if (bx < KEYW) before = std::max(before, bx);
    if (bx > W) after = std::min(after, bx);
  }
  for (int i = 0; i < (int)N.size(); ++i) {
    const pr::Note& n = N[(size_t)i];
    if (!mine(n)) continue;
    const float bx = xOf(n.s), w = std::max(3.f, float(n.l * ppb) - 2);
    if (look == 5 ? bx < std::min(before, KEYW) || bx > std::max(after, W) : bx > W || bx + w < KEYW - 5) continue;
    const bool s = i < (int)fR->sel.size() && fR->sel[(size_t)i] != 0;
    const double v = fR->laneVal(n);
    M.push_back({i, bx, w, laneY(v), v, n.m ? withAlpha(K.mute, 0.55f) : look == 3 && !s ? velHeat(v) : s ? K.lamp : (size_t)n.part < inks.size() ? inks[(size_t)n.part] : ink, s});
  }
  // loud ones first, so soft ones stay in sight; the selected ones on top
  std::stable_sort(M.begin(), M.end(), [](const Mark& a, const Mark& b) { return a.sel != b.sel ? b.sel : a.v > b.v; });
  if (look == 5) {  // the line through the loudest note of every start
    std::vector<SkPoint> P;
    for (const Mark& m : M) if (!N[(size_t)m.i].m) P.push_back({m.x, m.y});
    std::sort(P.begin(), P.end(), [](SkPoint a, SkPoint b) { return a.fX != b.fX ? a.fX < b.fX : a.fY < b.fY; });
    P.erase(std::unique(P.begin(), P.end(), [](SkPoint a, SkPoint b) { return b.fX - a.fX < 0.5f; }), P.end());
    if (P.size() > 1) {
      SkPath p = SkPath::Polygon({P.data(), P.size()}, false);
      c->drawPath(p, picStroke(withAlpha(ink, 0.85f), 1.5f));
      p.lineTo(P.back().x(), base); p.lineTo(P.front().x(), base); p.close();
      c->drawPath(p, fillP(withAlpha(ink, 0.15f)));
    }
  }
  NoteMesh m(c);
  const auto col = [&](float l, float y, float r, SkColor k) { m.rect(l, std::min(y, base), r, std::max(y, base), k, k); };
  const auto flat = [&](const Mark& b, float h) { const float y = m.y(b.y); m.rect(b.x, y - h / 2, b.x + b.w, y + h / 2, b.k, b.k); };
  for (const Mark& b : M) switch (look) {
      case 0: col(b.x, b.y, b.x + b.w, withAlpha(b.k, b.sel ? 0.5f : 0.28f)); flat(b, 1.5f); break;
      case 1: col(b.x, b.y, b.x + 1, withAlpha(b.k, 0.35f)); flat(b, 2); break;
      case 2: col(b.x, b.y, b.x + 1.5f, b.k); break;
      case 3: col(b.x, b.y, b.x + b.w, withAlpha(b.k, 0.85f)); break;
      case 5: break;
      case 6: col(b.x - 0.5f, b.y, b.x + 0.5f, withAlpha(b.k, 0.35f)); break;
      default: col(b.x, b.y, b.x + 2, b.k); flat(b, 3); break;
    }
  m.draw(c);
  if (fR->laneKey == "pt")  // the way the finger went on the pad, across the note
    for (const Mark& b : M)
      if (const pr::Glide g = pr::padOf(N[(size_t)b.i]); g.size() > 1) {
        SkPath p;
        const float w = float(N[(size_t)b.i].l * ppb);
        p.moveTo(b.x, laneY(g.front().v));
        for (const pr::GlidePt& q : g) p.lineTo(b.x + float(q.t) * w, laneY(q.v));
        p.lineTo(b.x + w, laneY(g.back().v));
        c->drawPath(p, picStroke(b.k, 1.4f));
      }
  if (look == 2 || look == 5 || look == 6)
    for (const Mark& b : M) c->drawCircle(look == 2 ? b.x + 0.75f : b.x, b.y, look == 2 ? 3 : 3.8f, fillP(b.k));
  if (look == 0) {  // a bar says its value where there is room
    std::vector<SkPoint> txt;
    for (const Mark& b : M) {
      const float ty = b.y + 11;
      if (b.w < 30 || base - b.y < 14 || std::any_of(txt.begin(), txt.end(), [&](SkPoint q) { return std::fabs(q.x() - b.x) < 30 && std::fabs(q.y() - ty) < 11; })) continue;
      txt.push_back({b.x, ty});
      textAt(c, x, fR->laneText(b.v), b.x + 4, ty, 9, b.sel ? K.lamp : K.text, true);
    }
  } else if ((fG == G::VelLane || fG == G::Ribbon) && fMoved && fLaneAt >= 0 && fLaneAt < (int)N.size()) {  // the dragged one says its value, quietly
    const pr::Note& n = N[(size_t)fLaneAt];
    const std::string s = fR->laneText(fR->laneVal(n));
    const float w = textW(x, s, 9, true), y = laneY(fR->laneVal(n));
    textAt(c, x, s, std::clamp(xOf(n.s) + 5, KEYW + 2, W - w - 3), y - gridBottom() > 18 ? y - 5 : y + 12, 9, withAlpha(K.text, 0.8f), true);
  }
}

// the notes of the lane at x: the ones starting there, or (the looks as wide as the note) the last one started
std::vector<int> PrCanvas::velHits(float px) const {
  const auto& N = fR->notes;
  std::vector<int> h;
  for (int i = 0; i < (int)N.size(); ++i) if (mine(N[(size_t)i]) && std::fabs(xOf(N[(size_t)i].s) - px) < 5) h.push_back(i);
  if (!h.empty() || fR->velView == 2 || fR->velView == 5 || fR->velView == 6) return h;
  const double b = beatAt(px);
  double last = -1e9;
  for (const auto& n : N) if (mine(n) && b >= n.s && b < n.s + n.l) last = std::max(last, n.s);
  for (int i = 0; i < (int)N.size(); ++i) if (mine(N[(size_t)i]) && N[(size_t)i].s == last && b < N[(size_t)i].s + N[(size_t)i].l) h.push_back(i);
  return h;
}

// the ribbon between two dots: the notes at both its ends
std::vector<int> PrCanvas::ribbonHits(SkPoint p) const {
  const auto& N = fR->notes;
  double a = -1e9, z = 1e9;
  const double b = beatAt(p.x());
  for (const auto& n : N) if (!n.m && mine(n)) { if (n.s <= b) a = std::max(a, n.s); else z = std::min(z, n.s); }
  std::vector<int> h;
  if (a < -1e8 || z > 1e8) return h;
  double va = 0, vz = 0;
  for (int i = 0; i < (int)N.size(); ++i) {
    const pr::Note& n = N[(size_t)i];
    if (n.m || !mine(n) || (n.s != a && n.s != z)) continue;
    h.push_back(i);
    double& v = n.s == a ? va : vz;
    v = std::max(v, fR->laneVal(n));
  }
  if (std::fabs(laneY(va + (vz - va) * (b - a) / (z - a)) - p.y()) > 7) h.clear();
  return h;
}

void PrCanvas::laneDown(const PointerEvent& e, SkPoint p) {
  PianoRoll* R = fR;
  auto& N = R->notes;
  auto& S = R->sel;
  const bool notes = R->noteLane();
  fLaneAt = -1;
  if (!notes && part > 0) return;  // the controller lane is the first clip's
  if (const int k = lineAt(p); k >= 0 && e.button == 0) {  // a dot of the line that was just drawn
    fG = G::Line;
    fLineEnd = k;
    return;
  }
  dropLine();
  if ((e.mods & kShift) || (notes && e.button == 1)) {  // a line across the lane, from the first move on
    fG = G::Line;
    fLineEnd = -1;
    return;
  }
  if (!notes) {  // a controller: draw it; right button or Alt erases
    fG = G::Cc;
    fFlip = e.button == 1 || (e.mods & kAlt);
    fCcLast = pr::ccDraw(R->ccPts, std::max(R->clipOff, beatAt(p.x())), laneV(p.y()), fFlip, nullptr);
    invalidate();
    return;
  }
  const std::vector<int> ix = velHits(p.x());
  if (e.clicks >= 2) {  // a double-click: back to the default
    N = fBase;
    bool any = false;
    for (int i : ix) if (std::fabs(R->laneVal(N[(size_t)i]) - R->laneRest()) > 1e-6) { R->setLaneVal(N[(size_t)i], R->laneRest(), true); any = true; }
    if (any) R->commit(R->laneLabel());
    return;
  }
  if (ix.empty() && R->velView == 5) {
    fRibbon = ribbonHits(p);
    if (!fRibbon.empty()) { fG = G::Ribbon; fLaneAt = fRibbon.front(); return; }
  }
  // a press selects its note; a selected one keeps the selection
  if (!ix.empty() && std::none_of(ix.begin(), ix.end(), [&](int i) { return S[(size_t)i] != 0; })) R->selectIdx(ix, false);
  fG = G::VelLane;
  fLaneX = p.x();
  fLaneV = laneV(p.y());
  laneTo(p, e.mods & kAlt);
}

void PrCanvas::laneTo(SkPoint p, bool fine) {
  // the notes under the pointer take its height, and so do those it passed since the last move; with selected ones among
  // the notes of a place, only those
  PianoRoll* R = fR;
  const double v = laneV(p.y());
  auto put = [&](float px, double val) {
    const std::vector<int> h = velHits(px);
    const bool some = std::any_of(h.begin(), h.end(), [&](int i) { return R->sel[(size_t)i] != 0; });
    for (int i : h) if (!some || R->sel[(size_t)i]) {
      if ((R->laneKey == "ps" || R->laneKey == "pt") && fBase.size() == R->notes.size()) R->notes[(size_t)i].raw = fBase[(size_t)i].raw;  // the glide as it was, also after a move through 0
      R->setLaneVal(R->notes[(size_t)i], val, fine);
      fLaneAt = i;
    }
  };
  const float a = std::min(fLaneX, p.x()), z = std::max(fLaneX, p.x());
  if (z - a > 5)
    for (size_t i = 0; i < R->notes.size(); ++i)
      if (const float nx = xOf(R->notes[i].s); mine(R->notes[i]) && nx > a + 5 && nx < z - 5) put(nx, fLaneV + (v - fLaneV) * (nx - fLaneX) / (p.x() - fLaneX));
  put(p.x(), v);
  fLaneX = p.x();
  fLaneV = v;
  if (fLaneAt >= 0) {
    if (R->laneKey == "vel" || R->laneKey.empty()) R->lastVel = R->notes[(size_t)fLaneAt].v;
    invalidate();
  }
}

// =====================================================================================================================
// lines and curves: three dots, its ends and its bend

SkPoint PrCanvas::linePoint(int k) const {
  const double b = k == 0 ? fLine.b0 : k == 1 ? fLine.b1 : (fLine.b0 + fLine.b1) / 2;
  return {xOf(b), laneY(std::clamp(fLine.at(b), 0.0, 1.0))};
}
int PrCanvas::lineAt(SkPoint p) const {
  if (!fLine.on) return -1;
  for (int k : {2, 1, 0}) if (SkPoint::Distance(linePoint(k), p) < 8) return k;
  return -1;
}
void PrCanvas::dropLine() {
  if (fLine.on) invalidate();
  fLine = {};
}

std::vector<double> PrCanvas::laneState() const {  // what the lane holds: after any other edit the line is gone
  std::vector<double> s;
  if (fR->noteLane()) for (const pr::Note& n : fR->notes) { s.push_back(n.s); s.push_back(fR->laneVal(n)); }
  else for (auto [b, v] : fR->ccPts) { s.push_back(b); s.push_back(v); }
  return s;
}

void PrCanvas::lineTo(SkPoint p, bool fine) {
  PianoRoll* R = fR;
  const double b = std::max(0.0, beatAt(std::clamp(p.x(), KEYW, bounds().width()))), v = laneV(p.y());
  if (fLineEnd < 0) {
    fLine = {};
    fLine.on = true;
    fLine.b0 = fLine.b1 = std::max(0.0, fB0);
    fLine.v0 = fLine.v1 = laneV(fP0.y());
    fLine.key = R->laneKey;
    fLine.notes = R->notes;
    fLine.cc = R->ccPts;
    fLineEnd = 1;
  }
  if (fLineEnd == 0) { fLine.b0 = b; fLine.v0 = v; }
  if (fLineEnd == 1) { fLine.b1 = b; fLine.v1 = v; }
  if (fLineEnd == 2) fLine.bend = std::fabs(v - (fLine.v0 + fLine.v1) / 2) < 0.03 ? 0 : v - (fLine.v0 + fLine.v1) / 2;
  const double a = std::min(fLine.b0, fLine.b1), z = std::max(fLine.b0, fLine.b1);
  if (R->noteLane()) {  // with notes selected under it, only those follow
    R->notes = fLine.notes;
    auto in = [&](const pr::Note& n) { return mine(n) && n.s >= a - 1e-6 && n.s <= z + 1e-6; };
    bool some = false;
    for (size_t i = 0; i < R->notes.size(); ++i) some |= in(R->notes[i]) && i < R->sel.size() && R->sel[i];
    for (size_t i = 0; i < R->notes.size(); ++i)
      if (in(R->notes[i]) && (!some || (i < R->sel.size() && R->sel[i]))) R->setLaneVal(R->notes[i], fLine.at(R->notes[i].s), fine);
  } else {
    R->ccPts = fLine.cc;
    std::pair<double, double> last;
    const double st = std::max(1 / 32.0, 0.5 / ppb);
    bool first = true;
    for (double q = std::max(a, R->clipOff);; q += st) {
      const double at = std::min(q, z);
      last = pr::ccDraw(R->ccPts, at, fLine.at(at), false, first ? nullptr : &last);
      first = false;
      if (q >= z) break;
    }
  }
  invalidate();
}

void PrCanvas::lineUp() {
  if (!fLine.on) return;
  if (fR->noteLane()) fR->commit(fR->laneLabel());
  else fR->commitLane();
  fLine.after = laneState();
}

void PrCanvas::drawLine(SkCanvas* c, bool light) {
  if (!fLine.on) return;
  if (fLine.key != fR->laneKey || (fG != G::Line && fLine.after != laneState())) { fLine = {}; return; }
  const SkColor k = light ? mix(kAmber, SK_ColorBLACK, 0.7f) : (SkColor)kAmber;
  SkPath p;
  for (int i = 0; i <= 32; ++i) {
    const double b = fLine.b0 + (fLine.b1 - fLine.b0) * i / 32;
    const SkPoint q{xOf(b), laneY(std::clamp(fLine.at(b), 0.0, 1.0))};
    i ? p.lineTo(q) : p.moveTo(q);
  }
  c->drawPath(p, picStroke(k, 1.5f));
  for (int i = 0; i < 3; ++i) {
    const SkPoint q = linePoint(i);
    c->drawCircle(q, 4.5f, fillP(k));
    if (i == 2) c->drawCircle(q, 2.5f, fillP(light ? SK_ColorWHITE : 0xff14161d));  // the bend
  }
}

}  // namespace fn::ui
