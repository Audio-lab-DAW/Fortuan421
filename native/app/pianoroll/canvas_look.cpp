// Fortuan Native: the look of the note editor's canvas, in a clip and in the window alike (Ilja's picks of 23 Dec 2026,
// boards F1 and F2 of the note editor redesign): outlined notes with their names, selected notes plain white that light only
// the edges of the notes around them, a key column with every name and the key's rows lit, the ruler with chord names and the
// loop, the overview strip, and the lane names in the key column.
// Every note and every ghost is one mesh (docs/perf/cpu-rules.md): no layers, no blur, built only when the canvas paints.
#include <algorithm>
#include <cmath>
#include <map>

#include "arrange/arrange.h"
#include "core/ui/materials.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/core/SkVertices.h"
#include "pianoroll/glide.h"
#include "pianoroll/note_light.h"
#include "pianoroll/note_calm.h"
#include "pianoroll/pic_look.h"
#include "pianoroll/piano_roll.h"

namespace fn::ui {

// =====================================================================================================================
// the mesh

NoteMesh::NoteMesh(SkCanvas* c) {
  const SkMatrix m = c->getLocalToDeviceAs3x3();
  kx = std::max(0.1f, m.getScaleX());
  ky = std::max(0.1f, m.getScaleY());
  ty = m.getTranslateY();
  h = 0.5f / kx;
}

void NoteMesh::quad(float x0, float x1, float y0, float y1, SkColor tl, SkColor tr, SkColor bl, SkColor br) {
  if (x1 <= x0 || y1 <= y0) return;
  p.insert(p.end(), {{x0, y0}, {x1, y0}, {x0, y1}, {x1, y0}, {x1, y1}, {x0, y1}});
  k.insert(k.end(), {tl, tr, bl, tr, br, bl});
}

// from l to r, each pixel at the ends with the share of it that is covered: notes keep their place at every zoom
void NoteMesh::rect(float l, float t, float r, float b, SkColor c0, SkColor c1) {
  if (r <= l || b <= t) return;
  const SkColor z0 = SkColorSetA(c0, 0), z1 = SkColorSetA(c1, 0);
  if (r - l < 2 * h) {  // thinner than a pixel
    const float s = (r - l) / (2 * h), m = (l + r) / 2;
    const SkColor q = SkColorSetA(c0, (U8CPU)std::lround(SkColorGetA(c0) * s));
    quad(m - 2 * h, m, t, b, z0, q, z0, q);
    quad(m, m + 2 * h, t, b, q, z0, q, z0);
    return;
  }
  quad(l - h, l + h, t, b, z0, c0, z0, c0);
  quad(l + h, r - h, t, b, c0, c1, c0, c1);
  quad(r - h, r + h, t, b, c1, z1, c1, z1);
}

void NoteMesh::draw(SkCanvas* c) {
  if (p.size() >= 3) c->drawVertices(SkVertices::MakeCopy(SkVertices::kTriangles_VertexMode, (int)p.size(), p.data(), nullptr, k.data()), SkBlendMode::kDst, SkPaint());
  p.clear();
  k.clear();
}

namespace {
float apart(const SkRect& a, const SkRect& b) {
  const float dx = std::max({b.left() - a.right(), a.left() - b.right(), 0.f}), dy = std::max({b.top() - a.bottom(), a.top() - b.bottom(), 0.f});
  return std::hypot(dx, dy);
}
void say(SkCanvas* c, const Ctx& x, const std::string& s, float px, float py, float size, int weight, SkColor col) {
  utf8::draw(c, s, px, py, x.text.inter(weight, size), fillP(col));
}
float widthOf(const Ctx& x, const std::string& s, float size, int weight) { return utf8::width(x.text.inter(weight, size), s); }
bool blackKey(int p) { const int k = ((p % 12) + 12) % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
bool readsLight(SkColor c) { return 0.299f * SkColorGetR(c) + 0.587f * SkColorGetG(c) + 0.114f * SkColorGetB(c) > 118; }
}  // namespace

// =====================================================================================================================
// the notes

// the selected notes near a note, the nearest first: at most six count
void PrCanvas::Lamps::add(const SkRect& r) {
  const int a = (int)std::floor(r.left() / kReach), z = (int)std::floor(r.right() / kReach);
  for (int i = std::max(-2, a); i <= std::min(z, (int)cols.size() - 3); ++i) cols[(size_t)(i + 2)].push_back(r);
  any = true;
}
int PrCanvas::Lamps::nearest(const SkRect& r, SkRect* out) const {
  float d[6];
  int n = 0;
  const int a = std::max(-2, (int)std::floor(r.left() / kReach) - 1), z = std::min((int)cols.size() - 3, (int)std::floor(r.right() / kReach) + 1);
  for (int i = a; i <= z; ++i)
    for (const SkRect& q : cols[(size_t)(i + 2)]) {
      const float g = apart(r, q);
      if (g >= kReach || (n == 6 && g >= d[5]) || std::find(out, out + n, q) != out + n) continue;
      int at = n < 6 ? n++ : 5;
      for (; at > 0 && d[at - 1] > g; --at) { d[at] = d[at - 1]; out[at] = out[at - 1]; }
      d[at] = g;
      out[at] = q;
    }
  return n;
}

PrCanvas::NoteInk PrCanvas::noteInk(const Theme& th, bool bright, int of) const {
  const SkColor color = fR->partAt(of < 0 ? std::max(0, part) : of).color;
  return calmInk(th, th.lk ? th.clipCol(color) : color, bright);
}

PrCanvas::NoteInk PrCanvas::calmInk(const Theme& th, SkColor color, bool bright) const {
  NoteInk k;
  const bool dark = fR->inClip ? !bright : !th.light;
  const SkColor under = fR->inClip ? fGround : calmGround(th.lk ? th.clipCol(fR->color) : fR->color, th.light);  // several clips in the window share one ground
  const CalmNotes q = calmNotes(color, under, fR->inClip, !dark);
  k.body = color;
  k.lamp = q.picked;
  k.edge = q.edge;
  k.text = q.text;
  k.onLamp = q.onPicked;
  k.mute = withAlpha(dark ? 0xffc8cdde : 0xff3a3e4a, 0.45f);
  k.soft = q.body0;
  k.loud = q.body1;
  k.flag = q.flag;
  return k;
}

void PrCanvas::meshNote(NoteMesh& m, const SkRect& r0, SkColor fill, SkColor edge, SkColor lamp, const SkRect* lamps, int lampsN) const {
  const float W = bounds().width();
  // rows on whole pixels, the time to a part of one
  SkRect r = SkRect::MakeLTRB(r0.left(), m.y(r0.top()), r0.right(), m.y(r0.bottom()));
  if (r.height() < 1 / m.ky) r.fBottom = r.fTop + 1 / m.ky;
  const float e = std::max(1.f / m.ky, r.height() >= 6 ? std::round(m.ky) / m.ky : 1.f / m.ky);
  // too small for an outline: only its colour
  if (r.width() < 4 * e + 1 || r.height() < 3 * e) { m.rect(r.left(), r.top(), r.right(), r.bottom(), edge, edge); return; }
  const float l = std::max(r.left(), KEYW - 8), q = std::min(r.right(), W + 8), t = r.top(), b = r.bottom(), cut = std::min(0.75f, r.width() / 6);
  if (!lampsN) {
    m.quad(l + e / 2, q - e / 2, t + e, b - e, fill, fill, fill, fill);
    m.rect(l + (l == r.left() ? cut : 0), t, q - (q == r.right() ? cut : 0), t + e, edge, edge);
    m.rect(l + (l == r.left() ? cut : 0), b - e, q - (q == r.right() ? cut : 0), b, edge, edge);
    if (l == r.left()) m.rect(l, t + e, l + e, b - e, edge, edge);
    if (q == r.right()) m.rect(q - e, t + e, q, b - e, edge, edge);
    return;
  }
  // lit: the edges that face a selected note catch its light, the body stays as it is
  auto at = [&](float px, float py, float nx, float ny, float reach) { return lightAt(lamps, lampsN, px, py, nx, ny, reach); };
  const int n = std::clamp((int)std::ceil((q - l) / 9), 1, 96);
  const float cy = (t + b) / 2, st = (q - l) / n;
  auto rim = [&](float px, float py, float nx, float ny) { return lit(edge, lamp, std::min(1.f, at(px, py, nx, ny, kReach) * 1.6f)); };
  SkColor t0 = rim(l, t, 0, -1), b0 = rim(l, b, 0, 1);
  m.quad(l + e / 2, q - e / 2, t + e, b - e, fill, fill, fill, fill);
  for (int i = 0; i < n; ++i) {
    const float x0 = l + i * st, x1 = i + 1 == n ? q : l + (i + 1) * st;
    const SkColor t1 = rim(x1, t, 0, -1), b1 = rim(x1, b, 0, 1);
    const float a0 = i ? x0 : x0 + cut, a1 = i + 1 == n ? x1 - cut : x1;
    m.quad(a0, a1, t, t + e, t0, t1, t0, t1);
    m.quad(a0, a1, b - e, b, b0, b1, b0, b1);
    t0 = t1; b0 = b1;
  }
  if (l == r.left()) { const SkColor k = rim(l, cy, -1, 0); m.rect(l, t + e, l + e, b - e, k, k); }
  if (q == r.right()) { const SkColor k = rim(q, cy, 1, 0); m.rect(q - e, t + e, q, b - e, k, k); }
}

void PrCanvas::meshMuted(NoteMesh& m, const SkRect& r0, SkColor col) const {  // only a dashed outline
  const float t = m.y(r0.top()), b = std::max(m.y(r0.bottom()), t + 1 / m.ky), e = std::max(1.f, std::round(m.ky)) / m.ky;
  if (b - t < 3 * e || r0.width() < 5) { m.rect(r0.left(), t, r0.right(), b, withAlpha(col, 0.3f), withAlpha(col, 0.3f)); return; }
  for (float px = r0.left() + std::max(0.f, std::floor((KEYW - r0.left()) / 5)) * 5; px < std::min(r0.right(), bounds().width()); px += 5) {
    const float z = std::min(px + 3, r0.right());
    m.rect(px, t, z, t + e, col, col);
    m.rect(px, b - e, z, b, col, col);
  }
  for (float py = t; py < b; py += 5)
    for (float px : {r0.left(), r0.right() - e}) m.rect(px, py, px + e, std::min(py + 3, b), col, col);
}

void PrCanvas::meshHatch(NoteMesh& m, const SkRect& r, SkColor col) const {  // a note that does not always play
  const float l = std::max(r.left() + 1, KEYW - 4), q = std::min(r.right() - 1, bounds().width() + 4), t = m.y(r.top()) + 1, b = m.y(r.bottom()) - 1, H = b - t;
  if (H < 3 || q <= l) return;
  for (float s = std::floor((l - r.left()) / 5) * 5 + r.left(); s < q + H; s += 5) {  // a stripe leans from (s, top) to (s - H, foot)
    auto edge = [&](float x0, float px) { return std::clamp(t + (x0 - px), t, b); };  // where the slanted side meets an upright line
    const float a = std::max(l, s - H), z = std::min(q, s + 2);
    for (float px = a; px < z - 0.01f;) {  // cut upright at its corners, so it ends flush with the note
      float nx = z;
      for (float k : {s, s + 2 - H}) if (k > px + 0.01f) nx = std::min(nx, k);
      m.p.insert(m.p.end(), {{px, edge(s, px)}, {nx, edge(s, nx)}, {px, edge(s + 2, px)}, {nx, edge(s, nx)}, {nx, edge(s + 2, nx)}, {px, edge(s + 2, px)}});
      m.k.insert(m.k.end(), 6, col);
      px = nx;
    }
  }
}

void PrCanvas::drawNotes(SkCanvas* c, const Ctx& x, float gb, bool bright) {
  const Theme& th = x.th;
  const float W = bounds().width();
  NoteInk K = noteInk(th, bright);
  std::vector<NoteInk> inks;  // each clip's notes in its own colour
  if (part < 0 && fR->several()) for (int i = 0; i < (int)fR->parts.size(); ++i) inks.push_back(noteInk(th, bright, i));
  std::map<int, NoteInk> pads;  // a kit's hits: each pad's colour, as calm as a clip's
  auto padInk = [&](int pitch) -> const NoteInk& {
    auto [at, fresh] = pads.try_emplace(pitch);
    if (fresh) at->second = calmInk(th, th.lk ? th.clipCol(padColor(pitch)) : padColor(pitch), bright);
    return at->second;
  };
  const auto& N = fR->notes;
  const unsigned mask = fR->keyMask();
  NoteMesh m(c);
  // other tracks' notes (in the clip: the picked clips'), in song time
  ghostsDrawn = 0;
  if (song::Song* S = fR->screen()->song(); S && fR->anyGhosts()) {
    const double off = fR->songOff(), b0 = beatAt(KEYW), b1 = beatAt(W);
    for (const song::Track& t : S->tracks)
      for (const song::Clip& g : t.clips) {
        if (!fR->ghosted(t.id, g) || g.start + g.len - off < b0 || g.start - off > b1) continue;
        for (const song::Note& n : g.notes) {  // typed notes: s is after the clip's offset
          const float l = xOf(g.start + n.s - off), y = yOf(n.p) + 1;
          const SkRect r = SkRect::MakeXYWH(l, y, std::max(3.f, float(n.l * ppb) - 1), rowH - 2);
          if (r.right() < KEYW || r.left() > W || r.bottom() < RUL || r.top() > gb) continue;
          if (fR->inClip) meshNote(m, r, withAlpha(t.color, 0.16f), withAlpha(t.color, 0.5f), 0, nullptr, 0);
          else meshMuted(m, r, withAlpha(t.color, 0.6f));  // the window: dashes, a click on its tab makes them notes
          ++ghostsDrawn;
        }
      }
  }
  struct Seen { int i; SkRect r; bool sel, bent; };
  static thread_local std::vector<Seen> seen;
  seen.clear();
  Lamps lamps;
  lamps.cols.resize((size_t)(W / kReach) + 6);
  notesDrawn = namesDrawn = 0;
  for (size_t i = 0; i < N.size(); ++i) {
    if (!mine(N[i])) continue;
    const bool s = i < fR->sel.size() && fR->sel[i], bent = this->bent(N[i]);
    const SkRect r = bent ? noteBox(N[i]) : noteRect(N[i]);
    if (s && !N[i].m && bent) { for (const Part& q : partsOf(N[i])) if (q.r.right() > -kReach && q.r.left() < W + kReach) lamps.add(q.r); }
    else if (s && !N[i].m && r.right() > -kReach && r.left() < W + kReach && r.bottom() > RUL - kReach && r.top() < gb + kReach) lamps.add(r);
    if (r.right() < KEYW || r.left() > W || r.bottom() < RUL || r.top() > gb) continue;
    ++notesDrawn;
    seen.push_back({(int)i, r, s, bent});
  }
  std::stable_partition(seen.begin(), seen.end(), [](const Seen& a) { return !a.sel; });  // the selected ones on top
  for (const Seen& a : seen) {
    const pr::Note& n = N[(size_t)a.i];
    if ((size_t)n.part < inks.size()) K = inks[(size_t)n.part];
    if (n.m && !a.sel) {
      if (a.bent) meshGlide(m, n, 0, K.mute, 0, nullptr, 0);
      else meshMuted(m, a.r, K.mute);
      continue;
    }
    SkColor body = K.body, edge = K.edge;
    float f = 1;
    SkColor soft = K.soft, loud = K.loud;
    if (fR->drums()) { const NoteInk& D = padInk(n.p); soft = D.soft; loud = D.loud; edge = D.edge; }
    body = mix(loud, soft, (float)n.v);
    if (fR->noteView == 1) { body = mix(edge, soft, (float)n.v * (float)n.v); f = 0.3f + 0.7f * (float)n.v; }
    if (fR->noteView == 3) { body = velHeat(n.v); edge = mix(K.lamp, body, 0.25f); f = 0.8f; }
    if (a.sel) {
      const SkColor f1 = withAlpha(K.lamp, n.m ? 0.45f : 1), e1 = withAlpha(K.lamp, n.m ? 0.6f : 1);
      if (a.bent) meshGlide(m, n, f1, e1, 0, nullptr, 0);
      else meshNote(m, a.r, f1, e1, 0, nullptr, 0);
    } else {
      SkRect L[6];
      const int k = lamps.any ? lamps.nearest(a.r, L) : 0;
      if (a.bent) meshGlide(m, n, withAlpha(body, f), edge, K.lamp, L, k);
      else meshNote(m, a.r, withAlpha(body, f), edge, K.lamp, L, k);
    }
    if (pr::chanceOf(n) < 1) {
      const SkColor h = withAlpha(a.sel ? K.onLamp : SK_ColorBLACK, a.sel ? 0.12f : 0.26f);
      if (!a.bent) meshHatch(m, a.r, h);
      else for (const Part& q : partsOf(n)) if (q.flat) meshHatch(m, q.r, h);
    }
  }
  m.draw(c);
  // what is written on them
  for (Seen& a : seen) {
    const pr::Note& n = N[(size_t)a.i];
    if ((size_t)n.part < inks.size()) K = inks[(size_t)n.part];
    const SkColor ink = a.sel ? K.onLamp : n.m ? K.mute : K.text;
    if (a.bent) {  // written where the note rests on its own row, else on its longest rest; its other rests say their own pitch
      drawMarks(c, n, noteRect(n), ink);
      SkRect most = SkRect::MakeEmpty();
      const float start = noteRect(n).left(), dot = dotsShown(a.i) ? 5 : 0;  // clear of the point at its left
      bool own = false;
      const std::vector<Part> ps = partsOf(n);
      for (const Part& q : ps)
        if (q.flat && (std::fabs(q.v) < 0.01) >= own && (q.r.width() > most.width() || (std::fabs(q.v) < 0.01) > own)) { most = q.r; own = std::fabs(q.v) < 0.01; }
      for (const Part& q : ps) {
        const float f2 = std::min(10.f, q.r.height() - 3), l2 = std::max(q.r.left() + (q.r.left() > start ? dot : 0), KEYW);
        const int to2 = n.p + (int)std::lround(q.v);
        if (!q.flat || (own && std::fabs(q.v) < 0.01) || std::fabs(q.v - std::round(q.v)) > 0.01 || to2 < 0 || to2 > 127 || f2 < 7) continue;
        const std::string nm = pr::noteName(to2);
        if (const float w2 = widthOf(x, nm, f2, 600); l2 + 4 + w2 <= std::min(q.r.right(), W) - 3) say(c, x, nm, l2 + 4, q.r.centerY() + f2 * 0.36f, f2, 600, ink);
      }
      if (!own) continue;
      if (most.left() > start) most.fLeft += dot;
      a.r = most;
    }
    drawWaveIn(c, a.r, a.sel ? 0x6b000000 : withAlpha(K.edge, 0.5f));
    if (fR->noteView == 2) drawLevelLine(c, a.r, n.v);
    if (!a.bent) drawMarks(c, n, a.r, ink);
    const bool outside = mask != 0xFFF && !pr::inScale(n.p, fR->root, mask);
    const float l = std::max(a.r.left(), KEYW), w = std::min(a.r.right(), W) - l, fs = std::min(10.f, a.r.height() - 3), base = a.r.centerY() + fs * 0.36f;
    const float d = std::min(2.5f, a.r.height() / 4);
    float from = l + 4, to = l + w - 3 - (outside ? 2 * d + 2 : 0);  // the dot of a note out of the key keeps its place
    if (fs >= 7 && w > 14) {  // chance and condition at the right end, the name at the left; with no room for both the name goes
      std::string more;
      if (const double ch = pr::chanceOf(n); ch < 1) more = std::to_string((int)std::lround(ch * 100)) + "%";
      if (const std::string cd = pr::condOf(n); !cd.empty()) more += (more.empty() ? "" : " ") + (cd == "first" ? std::string("1st") : cd == "!first" ? std::string("not 1st") : cd);
      const float ms = std::min(8.5f, fs);
      if (const float mw = more.empty() ? 0 : widthOf(x, more, ms, 600); mw > 0 && mw <= to - from + 1) { say(c, x, more, to - mw, a.r.centerY() + ms * 0.36f, ms, 600, ink); to -= mw + 4; }
      const std::string nm = fR->drums() ? "" : pr::noteName(n.p);  // a hit's pad stands at the left
      if (const float nw = widthOf(x, nm, fs, 600); nw > 0 && nw <= to - from) { say(c, x, nm, from, base, fs, 600, ink); from += nw + 4; ++namesDrawn; }
    }
    if (outside && rowH >= 6) {  // out of the key: a dot
      const float cx = from > l + 5 ? from + d : a.r.centerX();
      if (cx + d <= a.r.right()) { SkPaint q = fillP(ink); q.setAntiAlias(true); c->drawCircle(cx, a.r.centerY(), d, q); }
    }
  }
}

// =====================================================================================================================
// the key column

void PrCanvas::drawKeys(SkCanvas* c, const Ctx& x, float gb, Lit& lit) {
  const Theme& th = x.th;
  const unsigned mask = fR->keyMask();
  const bool keyed = mask != 0xFFF, pic = fR->inClip, light = !pic && th.light;
  constexpr float PW = 11;  // the little piano; the names are right of it, the key's lamps at the notes' edge
  const CalmKeys K = calmKeys(th, pic);
  const SkColor ground = K.ground, ink = K.c, amber = K.root;
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, RUL, KEYW, gb));
  c->drawRect(SkRect::MakeLTRB(0, RUL, KEYW, gb), fillP(ground));
  int pTop = pitchAt(RUL), pBot = pitchAt(gb - 1);
  if (pBot > pTop) std::swap(pBot, pTop);
  const std::vector<int> held = fR->heldPitches();
  NoteMesh m(c);
  keyNames = 0;
  if (fR->drums()) drawPads(c, x, gb, ink);
  else for (int p = pBot; p <= pTop; ++p) {
    if (folded() && fFoldRow[(size_t)p] < 0) continue;
    const float y = yOf(p), t = m.y(y), b = m.y(y + rowH);
    if (y + rowH < RUL || y > gb) continue;
    const bool blk = blackKey(p), down = p == pressedKey || std::find(held.begin(), held.end(), p) != held.end();
    const bool in = pr::inScale(p, fR->root, mask), root = keyed && ((p - fR->root) % 12 + 12) % 12 == 0;
    const float line = rowH >= 4 ? 1 / m.ky : 0;
    const SkColor face = down ? th.accent : blk ? K.black : K.white;
    m.quad(0, PW, t, b - line, face, face, face, face);
    if (keyed && in) { const SkColor k = root ? amber : K.lamp; m.quad(KEYW - 4, KEYW - 1, t + 1, std::max(t + 1.5f, b - 1), k, k, k, k); }
    // the white keys and the key's own rows say their names; rows too low for that leave it to the root (the C without a key)
    if ((rowH >= 8.5f && (!blk || (keyed && in))) || (rowH >= 3 && (keyed ? root : p % 12 == 0))) {
      const float fs = std::clamp(rowH - 1.5f, 8.f, 10.f);
      const std::string nm = pr::noteName(p);
      say(c, x, nm, KEYW - 8 - widthOf(x, nm, fs, 500), y + rowH / 2 + fs * 0.36f, fs, 500, root ? amber : withAlpha(p % 12 == 0 ? K.c : K.name, in ? 1 : 0.55f));
      ++keyNames;
    }
  }
  m.draw(c);
  c->restore();
  // the corner over the keys
  c->drawRect(SkRect::MakeLTRB(0, 0, KEYW, RUL), fillP(ground));
  {  // Fold, at the top left over the keys as in Live
    const SkRect f = foldCorner();
    c->drawRoundRect(f, 5, 5, fillP(fR->foldOn() ? th.accentFill : withAlpha(ink, 0.08f)));
    lit.edge(f, 5, fR->foldOn());
    say(c, x, "Fold", f.centerX() - widthOf(x, "Fold", 10, 600) / 2, f.centerY() + 3.6f, 10, 600, fR->foldOn() ? th.onAccent : withAlpha(ink, 0.8f));
  }
  if (const SkRect b = waveBtn(); !b.isEmpty()) {
    const bool on = fR->waveMode != 0;
    c->drawRoundRect(b, 5, 5, fillP(on ? th.accentFill : withAlpha(ink, 0.08f)));
    lit.edge(b, 5, on);
    static constexpr float H[] = {1, 3, 5, 2.4f, 4, 1.6f, 3.4f, 1.2f};
    SkPaint p = lineP(on ? th.onAccent : withAlpha(ink, 0.8f), 1.2f);
    p.setAntiAlias(true);
    for (int i = 0; i < 8; ++i) { const float px = b.centerX() - 8.75f + i * 2.5f; c->drawLine(px, b.centerY() - H[i], px, b.centerY() + H[i], p); }
  }
  c->drawLine(KEYW - 0.5f, 0, KEYW - 0.5f, bounds().height(), lineP(withAlpha(light ? SK_ColorBLACK : SK_ColorWHITE, 0.08f)));
}

SkRect PrCanvas::foldCorner() const {
  return fR->inClip ? SkRect::MakeLTRB(4, 9, KEYW - 5, RUL - 9) : SkRect::MakeLTRB(3, 2, KEYW - 4, RUL0);
}
SkRect PrCanvas::waveBtn() const { return fR->inClip ? SkRect::MakeEmpty() : SkRect::MakeLTRB(3, RUL0 + 2, KEYW - 4, RUL - 2); }

// =====================================================================================================================
// the ruler: bar numbers and the loop, the chord lane's names, and the clip as a line (drag its ends)

void PrCanvas::drawRuler(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  const bool pic = fR->inClip, light = !pic && th.light;
  const float W = bounds().width();
  const SkRect rul = SkRect::MakeLTRB(KEYW, RUL0, W, RUL);
  const SkColor ink = calmKeys(th, pic).c, line = light ? SK_ColorBLACK : SK_ColorWHITE, amber = calmAmber(light);
  c->save();
  c->clipRect(rul);
  c->drawRect(rul, fillP(pic ? withAlpha(SK_ColorBLACK, th.light ? 0.08f : 0.27f) : light ? withAlpha(SK_ColorWHITE, 0.3f) : withAlpha(0xff0a0c12, 0.33f)));
  const song::SigMap flat, &sigs = fR->screen()->song() ? fR->screen()->song()->sigs : flat;
  const PianoRoll* R = fR;
  const double b0 = beatAt(KEYW), b1 = beatAt(W), off = R->songOff();
  const PianoRoll::Part& me = own();
  const double start = me.start, from0 = me.from();
  // the loop's row, as on the arrangement's ruler (loop_hand.cpp)
  LoopSpan L = loopSpanHere();
  if (R->slotClip) {  // a loop of the launcher: its own length
    L.has = L.on = true;
    L.a = brace().first + off; L.b = brace().second + off;
    L.x1 = xOf(brace().first); L.x2 = xOf(brace().second);
  }
  if (L.on) {
    drawLoopHatch(c, th, KEYW, std::min(W, L.x1), RUL0, LOOPB - RUL0 - 1, beatAt(0) + off, ppb);
    drawLoopHatch(c, th, std::max(KEYW, L.x2), W, RUL0, LOOPB - RUL0 - 1, beatAt(0) + off, ppb);
  }
  if (L.has && L.x2 > KEYW - 8 && L.x1 < W + 8) drawLoopBand(c, th, this, L, RUL0, LOOPB - 1, fGlow);
  const auto numbers = [&](SkColor num, SkColor bars) {
    auto number = [&](int n, double beat) {
      const float gx = std::floor(xOf(beat)) + 0.5f;
      if (gx < KEYW - 1) return;
      const float share = loopShare(L, beat + off);
      if (!L.has || std::fabs(beat + off - L.a) > 1e-6) c->drawLine(gx, RUL0 + 1, gx, LOOPB - 1, lineP(withAlpha(bars, 0.16f * share)));
      utf8::draw(c, std::to_string(n), gx + loopLabelAt(L, fGlow, beat + off, 5), LOOPB - 4, x.text.inter(500, 10), loopNumber(L, beat + off, withAlpha(num, share), RUL0, LOOPB - RUL0 - 1, beatAt(0) + off, ppb));
    };
    if (pic) {  // in a clip the bars count from its start; a clip that starts inside a bar counts from there
      const song::SigMap::Pos first = sigs.pos(std::max(0.0, start) + 1e-6);
      const bool onBar = first.in < 1e-4;
      auto barAt = [&](int k) { return onBar ? sigs.barStart(first.bar + k) - start : k * first.len; };
      int step = 1;
      while (step * first.len * ppb < 36) step *= 2;
      int from = 0;
      if (const double b = b0 - from0; b > 0) from = (onBar ? sigs.pos(start + b).bar - first.bar : (int)std::floor(b / first.len)) / step * step;
      for (int k = from; barAt(k) + from0 <= b1; k += step) number(k + 1, barAt(k) + from0);
    } else {
      int step = 1;
      while (step * sigs.at(b0 + off).barLen() * ppb < 44) step *= 2;
      for (int bar = sigs.pos(b0 + off).bar / step * step - (b0 + off < 0 ? step : 0);; bar += step) {
        const double g = sigs.barStart(bar);
        if (g > b1 + off) break;
        number(bar + 1, g - off);
      }
    }
  };
  numbers(ink, line);
  chordsDrawn = 0;
  fPills.assign(fR->lane.size(), SkRect::MakeEmpty());
  for (size_t i = 0; i < fR->lane.size(); ++i) {  // a chord's name at its start
    const auto& k = fR->lane[i];
    const float a = std::max(KEYW, xOf(k.b - off)), z = std::min(W, xOf(k.b + k.l - off));
    if (z < KEYW || a > W) continue;
    const float l = a + 5;
    const SkRect r = SkRect::MakeLTRB(l, LOOPB, l + widthOf(x, pr::chordName(k.r, k.q), 9.5f, 600) + 12, RUL - 3.5f);
    if (r.right() > z) continue;  // no room for all of it
    fPills[i] = r;
    ++chordsDrawn;
    c->drawRoundRect(r, r.height() / 2, r.height() / 2, fillP(withAlpha(amber, fR->chordSel == (int)i ? 0.3f : 0.13f)));
    say(c, x, pr::chordName(k.r, k.q), r.left() + 6, r.centerY() + 3.4f, 9.5f, 600, light ? th.ink : mix(amber, SK_ColorWHITE, 0.85f));
  }
  // the clip: what of the notes it plays, a line at the foot (as the arrangement shows its sections) with an end to take on
  // each side
  const auto [a, z] = brace();
  const float xa = xOf(a), xz = xOf(z);
  const SkColor mark = withAlpha(line, fG == G::BraceL || fG == G::BraceR ? 0.9f : 0.42f);
  NoteMesh m(c);
  m.rect(std::max(xa, KEYW - 4), m.y(RUL - 3), std::min(xz, W + 4), m.y(RUL - 1), mark, mark);
  m.rect(xa, m.y(RUL - 9), xa + 3, m.y(RUL - 3), mark, mark);
  m.rect(xz - 3, m.y(RUL - 9), xz, m.y(RUL - 3), mark, mark);
  m.draw(c);
  c->restore();
  c->drawLine(KEYW, RUL - 0.5f, W, RUL - 0.5f, lineP(withAlpha(SK_ColorBLACK, light ? 0.15f : 0.5f)));
}

std::pair<double, double> PrCanvas::brace() const {
  if (fSlotLen > 0) return {fR->clipOff, fR->clipOff + fSlotLen};  // a loop of the launcher gets its new length on release
  return {own().from(), own().from() + own().len};
}

char PrCanvas::braceAt(SkPoint p) const {
  // at the ruler's foot, in a clip also on its name strip; the loop has the row between (a loop of the launcher: all of it)
  if (p.x() < KEYW || p.y() >= RUL || !(p.y() >= LOOPB || (fR->slotClip && p.y() >= RUL0) || (fR->inClip && p.y() < RUL0))) return 0;
  const auto [a, z] = brace();
  const float da = std::fabs(p.x() - xOf(a) - 1), dz = std::fabs(p.x() - xOf(z) + 1);
  if (std::min(da, dz) > 5) return 0;
  return dz <= da ? 'r' : fR->slotClip ? 0 : 'l';
}

void PrCanvas::braceDown() {
  song::Song* S = fR->screen()->song();
  fRep = {};
  fChained = false;
  int t, k;
  if (S && S->findClip(own().clipId, t, k) && S->tracks[(size_t)t].clips[(size_t)k].chain >= 0) fChained = S->openRepeats(own().clipId, fRep);
  fRep0 = fRep;
  fBraceA = own().start;
  fBraceB = own().start + own().len;
  fBraceLoop = fR->loopRound();
}

LoopSpan PrCanvas::loopSpanHere() const { return loopSpan(fR->screen(), beatAt(0) + fR->songOff(), ppb); }

int PrCanvas::loopHotAt(SkPoint p) const {
  return fR->slotClip || p.x() < KEYW || p.y() < RUL0 || p.y() >= LOOPB ? 0 : LoopHand::edgeAt(loopSpanHere(), p.x());
}

void PrCanvas::loopMove(SkPoint p, uint32_t mods) {
  PianoRoll* R = fR;
  if (fLoop.d == LoopHand::D::Pending) {
    if (std::fabs(p.x() - fP0.x()) <= 2 || std::fabs(p.x() - fP0.x()) <= std::fabs(p.y() - fP0.y())) return;
    fLoop.newLoop(R->screen());
  }
  const bool free = mods & (kShift | kAlt);
  fLoop.drag(R->screen(), p.x(), ppb, beatAt(p.x()) + R->songOff(), [&](double at) { return R->snapB(at - R->songOff(), free) + R->songOff(); }, free ? 1 / 16.0 : std::max(R->snapStep(), 1 / 16.0));
}

void PrCanvas::loopUp(uint32_t mods) {
  PianoRoll* R = fR;
  if (fLoop.up(R->screen()) == LoopHand::D::Pending) R->screen()->locate(std::max(0.0, R->snapB(fB0, mods & (kShift | kAlt)) + R->songOff()));  // a click
  if (!hovered()) glowAt(0);
  invalidate();
}

void PrCanvas::glowAt(int at) {
  if (at == fGlow.at) return;
  fGlow.at = at;
  fGlowT = -1;
  animate();
}

bool PrCanvas::tick(double now) {
  const float dt = fGlowT >= 0 ? float(std::clamp(now - fGlowT, 0.0, 0.05)) : 0.016f;
  bool changed = false;
  const bool busy = fGlow.step(dt, changed);
  fGlowT = busy ? now : -1;
  if (changed) { invalidate(SkRect::MakeLTRB(KEYW, RUL0, bounds().width(), LOOPB)); overlayMoved(); }
  return busy;
}

// the loop's end in the hand reaches down over the notes, and its band fills as far as the pass has come
void PrCanvas::loopOverlay(SkCanvas* c, const Ctx& x) {
  const LoopSpan L = loopSpanHere();
  if (!L.on || fR->slotClip) return;
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, RUL0, bounds().width(), gridBottom()));
  drawLoopFill(c, x.th, this, L, fR->screen()->beatNow(), RUL0, LOOPB - 1);
  if (fGlow.ends()) drawLoopReach(c, this, L, fGlow, RUL, gridBottom());
  c->restore();
}

// a loop inside the clip: a hairline at each end, behind the notes (as over the arrangement's tracks)
void PrCanvas::drawLoopEnds(SkCanvas* c, float top, float bottom) {
  const LoopSpan L = loopSpanHere();
  if (!L.on || fR->slotClip) return;
  const auto [from, till] = shown();
  const float l = std::max(KEYW, xOf(from)), r = std::min(bounds().width(), xOf(till));
  c->save();
  c->clipRect(SkRect::MakeLTRB(l + 0.5f, top, std::max(l + 0.5f, r - 0.5f), bottom));
  drawLoopLines(c, this, L, top, bottom);
  c->restore();
}

void PrCanvas::braceTo(SkPoint p, bool free) {
  PianoRoll* R = fR;
  ArrangeScreen* A = R->screen();
  song::Song* S = A->song();
  if (!S) return;
  // the song beat under the pointer; in a clip the arrangement's time counts, as the canvas moves with the clip's edge
  const double raw = R->inClip ? A->view().x0 + (winRect().left() + p.x() - A->timeline()->winRect().left()) / A->view().ppb : beatAt(p.x()) + R->songOff();
  const double sb = R->snapB(raw - R->songOff(), free) + R->songOff(), least = free ? 1 / 16.0 : std::max(R->snapStep(), 1 / 16.0);
  if (R->slotClip) { fSlotLen = std::max(0.25, sb - R->clipStart); invalidate(); return; }
  if (fChained) {  // every repeat of the clip gets the new length, as at the clip's edge in the arrangement
    const double d = fG == G::BraceL ? fBraceB - sb : sb - fBraceA;
    S->resizeRepeats(fRep0, fRep, std::max(least, d), fG == G::BraceL, true);
  } else if (fG == G::BraceL) {
    const double a = std::clamp(sb, 0.0, fBraceB - least);
    S->setClipEdges(own().clipId, a, fBraceB - a, true);
  } else S->setClipEdges(own().clipId, fBraceA, std::max(least, sb - fBraceA), true);
  A->liveEdited();
  R->clipMoved();
}

void PrCanvas::braceUp() {
  PianoRoll* R = fR;
  ArrangeScreen* A = R->screen();
  song::Song* S = A->song();
  if (!S) return;
  if (R->slotClip) {
    const double len = fSlotLen;
    fSlotLen = 0;
    if (len > 0 && S->setSlotLen(R->slotTrack, R->slotScene, len)) { A->edited(false); R->loadNotes(); }
    return;
  }
  S->endLive();
  R->loadNotes();
  R->followLoop(fBraceLoop);
  S->endGesture();
  A->edited(true);
  R->place();
}

void PianoRoll::clipMoved() {  // a drag changes the clip's ends: only its place, the notes are the same
  const song::Song* S = fS->song();
  const song::Clip* k = S ? S->anyClip(clipId) : nullptr;
  if (!k) return;
  if (several()) { loadNotes(); place(); return; }
  clipStart = k->start;
  clipLen = k->len;
  clipOff = k->off;
  if (!parts.empty()) { parts[0].start = clipStart; parts[0].len = clipLen; parts[0].off = clipOff; }
  if (inClip) place();
  fCanvas->invalidate();
}

// =====================================================================================================================
// the overview strip (the window's top row): the whole clip small, the part in view as a frame

SkRect PrCanvas::overRect() const { return fR->inClip ? SkRect::MakeEmpty() : SkRect::MakeLTRB(KEYW, 1, bounds().width() - 3, RUL0 - 1); }
double PrCanvas::overBeat(float px) const {
  const SkRect r = overRect();
  const auto [a, z] = shown();
  return a + (px - r.left()) / std::max(1.f, r.width()) * std::max(0.25, z - a);
}
SkRect PrCanvas::overFrame() const {
  const SkRect r = overRect();
  if (r.isEmpty()) return r;
  const auto [from, till] = shown();
  const double k = r.width() / std::max(0.25, till - from);
  float a = std::clamp(r.left() + float((beatAt(KEYW) - from) * k), r.left(), r.right()), z = std::clamp(r.left() + float((beatAt(bounds().width()) - from) * k), r.left(), r.right());
  if (z - a < 14) { a = std::clamp((a + z) / 2 - 7, r.left(), r.right() - 14); z = a + 14; }  // always wide enough to take
  return SkRect::MakeLTRB(a, r.top(), z, r.bottom());
}

void PrCanvas::drawOverview(SkCanvas* c, const Ctx& x) {
  const SkRect r = overRect(), f = overFrame();
  const bool light = x.th.light;
  const NoteInk K = noteInk(x.th, light);
  c->save();
  c->clipRect(SkRect::MakeLTRB(KEYW, 0, bounds().width(), RUL0));
  c->drawRect(SkRect::MakeLTRB(KEYW, 0, bounds().width(), RUL0), fillP(withAlpha(light ? SK_ColorWHITE : SK_ColorBLACK, 0.3f)));
  const auto [from, till] = shown();
  const double k = r.width() / std::max(0.25, till - from);
  int lo = 127, hi = 0;
  for (const pr::Note& n : fR->notes) { lo = std::min(lo, n.p); hi = std::max(hi, n.p); }
  NoteMesh m(c);
  if (lo <= hi) {
    const float room = r.height() - 5, st = room / std::max(8, hi - lo + 1), nh = std::max(1 / m.ky, std::min(2.f, st)), top = r.top() + 2.5f + (room - st * float(hi - lo + 1)) / 2;
    std::vector<SkColor> inks;
    for (int i = 0; i < std::max(1, (int)fR->parts.size()); ++i) inks.push_back(withAlpha(noteInk(x.th, light, i).edge, 0.8f));
    for (int pass = 0; pass < 2; ++pass)
      for (size_t i = 0; i < fR->notes.size(); ++i) {
        const pr::Note& n = fR->notes[i];
        const bool s = i < fR->sel.size() && fR->sel[i];
        if (s != (pass == 1)) continue;
        const SkColor ink = inks[(size_t)n.part < inks.size() ? (size_t)n.part : 0];
        const float a = r.left() + float((n.s - from) * k), w = std::max(1.f, float(n.l * k) - 0.5f), y = m.y(top + (hi - n.p) * st);
        if (a + w < r.left() || a > r.right()) continue;
        const SkColor q = s ? K.lamp : n.m ? withAlpha(ink, 0.3f) : ink;
        m.rect(a, y, a + w, y + nh, q, q);
      }
  }
  const SkColor dim = withAlpha(light ? SK_ColorWHITE : SK_ColorBLACK, 0.3f);
  m.quad(r.left(), f.left(), r.top(), r.bottom(), dim, dim, dim, dim);
  m.quad(f.right(), r.right(), r.top(), r.bottom(), dim, dim, dim, dim);
  m.draw(c);
  const SkColor amber = calmAmber(light);
  c->drawRoundRect(f.makeInset(0.5f, 0.5f), 3, 3, fillP(withAlpha(amber, 0.07f)));
  c->drawRoundRect(f.makeInset(0.5f, 0.5f), 3, 3, picStroke(withAlpha(amber, 0.9f), 1));
  for (float px : {f.left() + 1, f.right() - 3}) c->drawRoundRect(SkRect::MakeXYWH(px, f.centerY() - 3.5f, 2, 7), 1, 1, fillP(amber));  // its ends zoom
  c->restore();
}

char PrCanvas::overAt(SkPoint p) const {  // 'l' 'r' the frame's ends, 'c' in it, 'o' beside it
  const SkRect r = overRect(), f = overFrame();
  if (r.isEmpty() || p.x() < KEYW || p.y() >= RUL0) return 0;
  if (std::fabs(p.x() - f.left()) < 5) return 'l';
  if (std::fabs(p.x() - f.right()) < 5) return 'r';
  return p.x() > f.left() && p.x() < f.right() ? 'c' : 'o';
}

void PrCanvas::overTo(SkPoint p) {
  const double w = bounds().width() - KEYW, b = overBeat(p.x()), from = shown().first, end = shown().second;
  if (fG == G::Over) {
    const double span = w / ppb;
    x0 = std::clamp(b - fOverGrab, from - 0.25, std::max(from - 0.25, end + 0.25 - span));
  } else if (fG == G::OverR) ppb = std::clamp(w / std::max(0.05, std::min(b, end + 0.25) - x0), 4.0, 1200.0);
  else {
    const double z = fOverGrab;  // the right end stays
    ppb = std::clamp(w / std::max(0.05, z - std::max(b, from - 0.25)), 4.0, 1200.0);
    x0 = z - w / ppb;
  }
  invalidate();
  fR->pushToArrange(this);
}

}  // namespace fn::ui
