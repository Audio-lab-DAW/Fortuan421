// Fortuan Native: grooves in the arrangement, see groove_window.h. The window from top to bottom:
//   the grooves: the song's own, then the ready-made ones. A click puts one on the selected clips, at once
//   the picture: the groove's 1/16 (thin line = the straight grid, block = where it plays, its height = how loud), and under
//     it the selected clips on the same lines: notes as an outline where they were and filled where they are, audio as the
//     wave before, the wave now and a line from each hit to its new place. Orange = earlier, blue = later, as in Quantize
//   what it did, in words
//   Timing, Accents, Before / After, Take it off
// Nothing runs on a timer: the picture is drawn when the song, the selection or the view changes.
#include "rest/groove_window.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "../../engine/jobs/aj_listen.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/warp_bar.h"
#include "clipfx/panel.h"
#include "clips/clips.h"
#include "core/ui/face_button.h"
#include "core/ui/win_tab.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathBuilder.h"
#include "pianoroll/extras.h"
#include "rest/rest_util.h"

namespace fn::rest {
using fm::Value;
using song::Groove;
using song::GrooveSet;
using ui::FaceButton;
using ui::fillP;
using ui::Label;
using ui::lineP;
using ui::MenuItem;
using ui::pageC;
using ui::textAt;
using ui::textW;
using ui::withAlpha;

namespace {
constexpr SkColor kEarlier = 0xffff9f43, kLater = 0xff4cc9f0;  // colour: as in the note editor's quantize picture
constexpr float kW = 700, kTile = 129;
constexpr double kStep = 0.25, kStill = 3;  // a 1/16; so many milliseconds nobody hears: it counts as in place

song::Song* songOf(const GrooveHost& h) { return h.screen && h.screen->song() && !h.screen->song()->empty() ? h.screen->song() : nullptr; }
using rest::songOf;  // the app's
const song::Clip* clipOf(const song::Song* S, const std::string& id, int* track = nullptr) {
  int t, c;
  if (!S || !S->findClip(id, t, c)) return nullptr;
  if (track) *track = t;
  return &S->tracks[(size_t)t].clips[(size_t)c];
}
bool alike(const Groove& a, const Groove& b) {
  if (a.steps() != b.steps() || a.bar != b.bar) return false;
  for (size_t i = 0; i < a.t.size(); ++i) if (std::fabs(a.t[i] - b.t[i]) > 1e-3 || std::fabs(a.v[i] - b.v[i]) > 2e-3) return false;
  return true;
}
std::string plural(int n, const char* one) { return std::to_string(n) + " " + one + (n == 1 ? "" : "s"); }

// where its sound hits, in seconds of the recording; heard once
const std::vector<double>& hitsOf(const GrooveHost& app, const song::Clip& c) {
  static std::map<std::string, std::vector<double>> heard;
  static const std::vector<double> none;
  if (const auto it = heard.find(c.buf); it != heard.end()) return it->second;
  song::Song* S = songOf(app);
  auto fx = clipfx::lastInstalled().lock();
  if (const auto b = fx ? fx->model().source(c.buf) : nullptr; b && b->frames()) {
    if (heard.size() > 64) heard.clear();
    return heard[c.buf] = al::aj::onsets(b->ch[0].data(), b->ch.back().data(), b->frames(), b->sr);
  }
  const auto pk = S->peaks.find(c.buf);  // the sound itself is not loaded: from the picture of its wave
  if (pk == S->peaks.end()) return none;
  static std::vector<double> rough;
  rough.clear();
  ui::loudStarts(pk->second, app.screen->wzSens, 0, rough);
  std::sort(rough.begin(), rough.end());
  return rough;
}
double loudAt(const song::Song& S, const song::Clip& c, double s) {  // of the 40 ms after a hit, 0..1
  const auto it = S.peaks.find(c.buf);
  if (it == S.peaks.end() || it->second.n() < 1 || it->second.sr <= 0) return 1;
  const song::Peaks& P = it->second;
  const double bin = P.frames / P.sr / P.n();
  int v = 0;
  for (int i = std::max(0, (int)(s / bin)); i < P.n() && i * bin <= s + .04; ++i) v = std::max({v, std::abs((int)P.mm[2 * (size_t)i]), std::abs((int)P.mm[2 * (size_t)i + 1])});
  return v / 32767.0;
}
double lineAt(const std::vector<song::WarpPt>& P, double x, bool fromSec, bool before) {  // along the markers, either way
  auto a = [&](size_t i) { return fromSec ? P[i].s : before ? P[i].base() : P[i].b; };
  auto z = [&](size_t i) { return fromSec ? (before ? P[i].base() : P[i].b) : P[i].s; };
  size_t i = 1;
  while (i + 1 < P.size() && a(i) < x) ++i;
  return z(i - 1) + (z(i) - z(i - 1)) * (x - a(i - 1)) / std::max(1e-9, a(i) - a(i - 1));
}

std::string freeName(const song::Song& S, const std::string& want) {
  std::set<std::string> have;
  for (const Groove& g : S.ownGrooves()) have.insert(g.name);
  std::string n = want;
  for (int k = 2; have.count(n); ++k) n = want + " " + std::to_string(k);
  return n;
}
void keep(song::Song& S, const Groove& g, int at = -1) {  // in the song's list; at = instead of that one, an empty groove = without it
  const Value L = S.value().get("grooves");
  std::vector<Value> v;
  for (size_t i = 0; i < L.size(); ++i) {
    if ((int)i != at) v.push_back(L.at(i));
    else if (!g.empty()) v.push_back(g.value());
  }
  if (at < 0) v.push_back(g.value());
  S.setSongKey("grooves", fm::makeArr(std::move(v)), at < 0 ? "Extract groove" : g.empty() ? "Delete groove" : "Rename groove");
}
std::vector<std::string> withGroove(const song::Song& S, const std::vector<std::string>& ids) {
  std::vector<std::string> r;
  for (const std::string& id : ids) if (const song::Clip* c = clipOf(&S, id); c && c->groove) r.push_back(id);
  return r;
}

// a groove's 1/16 as blocks on the straight grid: x0 = where its first one is, w = a 1/16 wide; foot = the ground they stand on
void drawBlocks(SkCanvas* c, const ui::Theme& th, const Groove& g, float x0, float w, float foot, float tall, bool lit) {
  const SkColor ink = lit ? th.onAccent : pageC(0xffffffff);
  for (int i = 0; i < g.steps(); ++i) {
    const double t = g.t[(size_t)i];
    const float px = x0 + (i + (float)t) * w, h = 3 + float(std::min(1.5, g.v[(size_t)i])) / 1.5f * (tall - 3);
    const SkColor col = lit ? withAlpha(ink, i % 4 ? 0.7f : 1.f) : t < -0.01 ? pageC(kEarlier) : t > 0.01 ? pageC(kLater) : withAlpha(ink, i % 4 ? 0.34f : 0.6f);
    c->drawRect(SkRect::MakeXYWH(px, foot - h, std::max(1.5f, w * 0.5f), h), fillP(col));
  }
}

class Tile : public ui::Button {
 public:
  Tile(const Groove& g, std::function<void()> f) : Button(g.name, std::move(f)), fT(g) {
    width(kTile).height(48).padding(0, 7).shrink(0);
    alignItems(0).justify(0);
    fLabel->lines(1);
    menuMark = false;
    const int n = (int)std::count_if(g.t.begin(), g.t.end(), [](double t) { return std::fabs(t) > 0.01; });
    tip = g.name + (n ? "" : ": only accents, the timing stays");
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    const Groove one = [&] { Groove o = fT; const size_t n = (size_t)std::min(o.steps(), 32); o.t.resize(n); o.v.resize(n); return o; }();
    drawBlocks(c, x.th, one, 8, (bounds().width() - 16) / (float)one.steps(), bounds().bottom() - 7, 18, on() && ui::flatLook());
  }

 private:
  Groove fT;
};

// ======================================================================= the picture
class Picture : public ui::View {
 public:
  explicit Picture(const GrooveHost& a) : fApp(a) {
    height(kGroove + kRow);
    clips = true;
    scrolls = 7;
    cursor = Cursor::Point;
  }
  static constexpr float kRuler = 16, kGroove = 92, kRow = 150, kSide = 10;
  static constexpr int kRows = 3;

  struct Mark { double was, now; float v0, v1; int p; float l; };  // beats from the bar the clip starts in
  struct Row {
    std::string id, name, has;  // has: its groove
    SkColor col = 0;
    double bar = 0, from = 0, to = 0;  // the song beat of that bar; the clip in it
    bool midi = false, grooved = false;
    std::vector<Mark> marks;
    std::vector<song::WarpPt> warp;
    double org = 0;  // audio: the recording's start, beats from that bar
  };
  Groove g;
  GrooveSet set;
  std::vector<Row> rows;
  double longest = 4;

  std::string describe() const override { return "groove picture"; }
  std::string hintAt(SkPoint) const override { return "Orange: earlier, blue: later · Drag: move along · Wheel: zoom"; }
  float xOf(double b) const { return kSide + float((b - fX0) / fSpan) * (bounds().width() - 2 * kSide); }
  double msPerBeat() const {
    song::Song* S = songOf(fApp);
    return S ? 60000 / S->tempo.bpmAt(rows.empty() ? 0 : rows[0].bar + rows[0].from) : 500;
  }

  void refresh(const std::vector<std::string>& ids) {
    song::Song* S = songOf(fApp);
    const std::string first = rows.empty() ? "" : rows[0].id;
    rows.clear();
    longest = std::max(4.0, g.steps() * kStep);
    for (const std::string& id : ids) {
      int ti = 0;
      const song::Clip* c = clipOf(S, id, &ti);
      if (!c || (c->chain >= 0 && c->repI > 0) || (int)rows.size() == kRows) continue;  // a repeated clip is one clip
      Row r;
      r.id = id;
      r.name = c->name.empty() ? S->tracks[(size_t)ti].name : c->name;
      r.col = S->tracks[(size_t)ti].color;
      r.bar = S->sigs.barAt(c->start + 1e-6);
      r.from = c->start - r.bar;
      r.to = r.from + c->len;
      r.midi = c->midi;
      r.grooved = c->groove != nullptr;
      if (r.grooved) r.has = c->groove->name;
      longest = std::max(longest, r.to);
      if (c->midi) {
        for (const song::Song::ENote& n : S->clipNotes(id)) {
          const double at = n.s - c->off;
          if (at + n.l <= 0 || at >= c->len) continue;
          r.marks.push_back({r.from + song::Song::ownStart(n) - c->off, r.from + at, (float)song::Song::ownVel(n), (float)n.v, n.p, (float)n.l});
        }
      } else {
        r.warp = S->warpMarks(*c);
        r.org = c->warpOn ? r.from - c->off : S->recStart(*c) - r.bar;
        for (size_t i = 1; i + 1 < r.warp.size(); ++i) {
          const double w = r.org + r.warp[i].base(), n = r.org + r.warp[i].b;
          if (n > r.from - 0.1 && n < r.to) r.marks.push_back({w, n, 1, 1, 0, 0});
        }
      }
      rows.push_back(std::move(r));
    }
    const float h = kGroove + kRow * (rows.size() < 2 ? 1.f : rows.size() == 2 ? 1.5f : 1.8f);
    if (h != fH) { fH = h; height(h); }
    if (rows.empty() || rows[0].id != first) { fX0 = rows.empty() ? 0 : std::floor(rows[0].from / 4 + 1e-6) * 4; fSpan = 4; }
    show(fX0, fSpan);
  }
  void show(double from, double beats) {
    fSpan = std::clamp(beats, 0.5, std::max(4.0, longest));
    fX0 = std::clamp(from, 0.0, std::max(0.0, longest - fSpan));
    invalidate();
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { fDown = p.x(); fFrom = fX0; return true; }
    if (e.kind == PointerEvent::Move && fDown >= 0) { show(fFrom - (p.x() - fDown) / (bounds().width() - 2 * kSide) * fSpan, fSpan); return true; }
    if (e.kind == PointerEvent::Up) { fDown = -1; return true; }
    return false;
  }
  bool pinches() const override { return true; }
  bool scroll(const ScrollEvent& e, SkPoint p) override {
    if (std::fabs(e.dx) > std::fabs(e.dy)) { show(fX0 - e.dx / (bounds().width() - 2 * kSide) * fSpan, fSpan); return true; }
    const double f = std::clamp((p.x() - kSide) / (bounds().width() - 2 * kSide), 0.f, 1.f), at = fX0 + f * fSpan;
    const double s = std::clamp(fSpan * (e.pinch ? 1 / e.pinchZoom() : std::exp(-e.dy * 0.004)), 0.5, std::max(4.0, longest));
    show(at - f * s, s);
    return true;
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    const float W = bounds().width(), H = bounds().height(), px = float(kStep / fSpan) * (W - 2 * kSide);
    c->drawRoundRect(bounds(), ui::ctlCorner(6), ui::ctlCorner(6), fillP(x.th.display));
    const SkColor ink = pageC(0xffffffff);
    c->save();
    c->clipRect(SkRect::MakeLTRB(1, 1, W - 1, H - 1));
    // the straight grid, through everything
    const long k0 = std::max(0l, (long)std::floor(fX0 / kStep)), k1 = (long)std::ceil((fX0 + fSpan) / kStep);
    const song::Song* S = songOf(fApp);
    for (long k = k0; k <= k1; ++k) {
      if (px < 5 && k % 4) continue;
      const float gx = xOf(k * kStep);
      c->drawRect(SkRect::MakeXYWH(std::round(gx), k % 4 ? kRuler : 2, 1, H), fillP(withAlpha(ink, k % 4 ? 0.10f : k % 16 ? 0.20f : 0.34f)));
      if (k % 4 || (px * 4 < 26 && k % 16) || gx > W - 20) continue;
      std::string l;
      if (S && !rows.empty()) l = S->sigs.barBeat(rows[0].bar + k * kStep);
      else l = std::to_string(k / 16 + 1) + "." + std::to_string(k / 4 % 4 + 1);
      textAt(c, x, l, gx + 3, 12, 9, withAlpha(ink, k % 16 ? 0.4f : 0.65f));
    }
    const float foot = kGroove - 6;
    if (g.empty()) {
      ui::emptyLine(c, x, rows.empty() ? "Right-click a clip and choose Extract groove, or pick a groove above" : "This clip has no groove: pick one above", SkRect::MakeLTRB(0, kRuler, W, foot), (kRuler + foot) / 2 + 4);
    } else {
      const double ms = msPerBeat() * kStep, amount = set.off ? 0 : 1;
      const float tall = foot - kRuler - 16;
      for (long k = k0; k <= k1; ++k) {
        const size_t i = (size_t)(k % g.steps());
        const double t = g.t[i];
        const bool moves = std::fabs(t * ms) >= kStill;
        const float gx = xOf(k * kStep), bx = xOf((k + t) * kStep), h = 4 + float(std::min(1.5, g.v[i])) / 1.5f * (tall - 4), w = std::clamp(px * 0.36f, 2.f, 9.f);
        const SkColor col = !moves ? withAlpha(ink, 0.62f) : t < 0 ? pageC(kEarlier) : pageC(kLater);
        const float a = amount > 0 ? 1.f : 0.45f;
        // the way from the line to the block, and the block's own line down through the clips
        if (moves) {
          c->drawRect(SkRect::MakeLTRB(std::min(gx, bx), foot - 3, std::max(gx, bx), foot), fillP(withAlpha(col, 0.8f * a)));
          if (px >= 5 && g.hit[i]) c->drawRect(SkRect::MakeXYWH(bx, foot, 1, H - foot), fillP(withAlpha(col, 0.34f * a)));
        }
        const SkRect b = SkRect::MakeXYWH(bx, foot - h, w, h);
        if (g.hit[i]) c->drawRect(b, fillP(withAlpha(col, (moves ? 1.f : 0.62f) * a)));
        else c->drawRect(b.makeInset(0.5f, 0.5f), lineP(withAlpha(col, 0.45f * a)));  // nobody played there: filled in from the steps around it
        const long n = std::lround(t * ms);
        if (moves && g.hit[i]) {
          const std::string s = (n > 0 ? "+" : "\xE2\x88\x92") + std::to_string(std::labs(n));
          if (const float tw = textW(x, s, 9.5f); tw + 3 < px * (i + 1 < g.hit.size() && !g.hit[i + 1] ? 1.9f : 1.f)) textAt(c, x, s, bx, foot - h - 3, 9.5f, withAlpha(col, a));
        }
      }
      if (px > 14) textAt(c, x, "ms", W - 18, kRuler + 10, 9, withAlpha(ink, 0.45f));
    }
    c->drawRect(SkRect::MakeXYWH(0, foot, W, 1), fillP(withAlpha(ink, 0.25f)));
    if (rows.empty()) ui::emptyLine(c, x, "Select the clips that should have the groove", SkRect::MakeLTRB(0, kGroove, W, H), (kGroove + H) / 2);
    const float rh = rows.empty() ? 0 : (H - kGroove) / (float)rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
      const SkRect r = SkRect::MakeXYWH(0, kGroove + rh * (float)i, W, rh);
      if (i) c->drawRect(SkRect::MakeXYWH(0, r.top(), W, 1), fillP(withAlpha(ink, 0.18f)));
      c->save();
      c->clipRect(r);
      if (rows[i].midi) drawNotes(c, x, rows[i], r, ink); else drawWave(c, x, rows[i], r, ink);
      const std::string nm = rows[i].name + (rows.size() > 1 && rows[i].grooved ? " · " + rows[i].has : "");
      const float nw = textW(x, nm, 10);
      c->drawRect(SkRect::MakeXYWH(4, r.top() + 4, nw + 8, 14), fillP(withAlpha(x.th.display, 0.85f)));
      textAt(c, x, nm, 8, r.top() + 14.5f, 10, x.th.clipCol(rows[i].col));
      c->restore();
    }
    c->restore();
  }

 private:
  void way(SkCanvas* c, float a, float b, float y) const {  // from where it was to where it is
    if (std::fabs(a - b) < 1.2f) return;
    const float d = b < a ? 1.f : -1.f, head = std::min(4.f, std::fabs(a - b));
    const SkPaint p = fillP(b < a ? pageC(kEarlier) : pageC(kLater));
    c->drawRect(SkRect::MakeLTRB(std::min(a, b), y - 1, std::max(a, b), y + 1), p);
    SkPathBuilder t;
    t.moveTo(b, y); t.lineTo(b + d * head, y - 3.5f); t.lineTo(b + d * head, y + 3.5f); t.close();
    c->drawPath(t.detach(), p);
  }
  void drawNotes(SkCanvas* c, const Ctx& x, const Row& r, const SkRect& box, SkColor ink) const {
    auto seen = [&](const Mark& m) { return std::min(m.was, m.now) < fX0 + fSpan && std::max(m.was, m.now) + m.l > fX0; };
    std::map<int, float, std::greater<int>> row;
    for (const Mark& m : r.marks) if (seen(m)) row[m.p] = 0;
    if (row.empty()) { ui::emptyLine(c, x, r.marks.empty() ? "This clip is empty" : "No notes in this stretch: drag or scroll along", box, box.centerY()); return; }
    const float vel = std::min(26.f, box.height() * 0.2f), top = box.top() + 20, room = box.height() - 24 - vel, h = std::min(16.f, room / (float)row.size());
    float y = top + (room - h * (float)row.size()) / 2;
    for (auto& [p, at] : row) { at = y; y += h; }
    const SkColor col = x.th.clipCol(r.col);
    auto rect = [&](const Mark& m, double s) {
      const float a = xOf(s);
      return SkRect::MakeLTRB(a, row.at(m.p) + 1, std::max(a + 3, xOf(s + m.l) - 1), row.at(m.p) + std::max(2.5f, h - 1));
    };
    const float cr = ui::markCorner(2), end = box.bottom() - 3;
    for (const Mark& m : r.marks) if (seen(m)) c->drawRoundRect(rect(m, m.now), cr, cr, fillP(col));
    SkPaint line = lineP(withAlpha(ink, 0.62f));
    line.setAntiAlias(true);
    for (const Mark& m : r.marks) {
      if (!seen(m)) continue;
      if (std::fabs(m.was - m.now) > 1e-5) {
        c->drawRoundRect(rect(m, m.was).makeInset(0.5f, 0.5f), cr, cr, line);
        way(c, xOf(m.was), xOf(m.now), row.at(m.p) + h / 2);
      }
      c->drawRect(SkRect::MakeXYWH(xOf(m.now), end - (vel - 4) * m.v1, 3, (vel - 4) * m.v1), fillP(withAlpha(col, 0.85f)));
      if (std::fabs(m.v0 - m.v1) > 0.004) c->drawRect(SkRect::MakeXYWH(xOf(m.now) - 2, end - (vel - 4) * m.v0, 7, 1), fillP(withAlpha(ink, 0.7f)));
    }
  }
  void drawWave(SkCanvas* c, const Ctx& x, const Row& r, const SkRect& box, SkColor ink) const {
    const song::Song* S = songOf(fApp);
    const song::Clip* k = clipOf(S, r.id);
    const auto it = k ? S->peaks.find(k->buf) : S->peaks.end();
    if (it == S->peaks.end() || it->second.n() < 1 || r.warp.size() < 2) { ui::emptyLine(c, x, "This clip's audio is not loaded", box, box.centerY()); return; }
    const song::Peaks& P = it->second;
    const double bin = P.frames / P.sr / P.n();
    int most = 1;
    for (int16_t v : P.mm) most = std::max(most, std::abs((int)v));
    const float mid = box.top() + 18 + (box.height() - 22) * 0.36f;  // above: before, below: now
    auto wave = [&](float top, float bottom, bool before, SkColor col) {
      const float cy = (top + bottom) / 2, hh = (bottom - top) / 2 - 1;
      const int a = (int)std::max(0.f, xOf(r.from)), b = (int)std::min(bounds().width(), xOf(r.to));
      std::vector<SkPoint> up, dn;
      double s1 = lineAt(r.warp, fX0 + (a - kSide) / (bounds().width() - 2 * kSide) * fSpan - r.org, false, before);
      for (int i = a; i <= b; ++i) {
        const double s0 = s1;
        s1 = lineAt(r.warp, fX0 + (i + 1 - kSide) / (bounds().width() - 2 * kSide) * fSpan - r.org, false, before);
        int lo = 0, hi = 0;
        for (int q = std::max(0, (int)(s0 / bin)); q < P.n() && q * bin <= s1; ++q) { lo = std::min(lo, (int)P.mm[2 * (size_t)q]); hi = std::max(hi, (int)P.mm[2 * (size_t)q + 1]); }
        up.push_back({(float)i, cy - std::max(0.5f, hh * (float)hi / (float)most)});
        dn.push_back({(float)i, cy + std::max(0.5f, hh * (float)-lo / (float)most)});
      }
      if (up.size() < 2) return;
      up.insert(up.end(), dn.rbegin(), dn.rend());
      c->drawPath(SkPath::Polygon({up.data(), up.size()}, true), fillP(col));
    };
    const SkColor col = x.th.clipCol(r.col);
    const float top = box.top() + 20, end = box.bottom() - 3;
    wave(top, mid - 7, true, withAlpha(ink, 0.30f));
    wave(mid + 7, end, false, withAlpha(col, 0.9f));
    for (const Mark& m : r.marks) {
      const float a = xOf(m.was), b = xOf(m.now);
      if (std::max(a, b) < 0 || std::min(a, b) > bounds().width()) continue;
      const bool still = std::fabs(m.was - m.now) * msPerBeat() < kStill;
      const SkColor way = still ? withAlpha(ink, 0.35f) : m.now < m.was ? pageC(kEarlier) : pageC(kLater);
      SkPaint l = lineP(way, still ? 1.f : 1.6f);
      l.setAntiAlias(true);
      c->drawLine(a, top, a, mid - 7, lineP(withAlpha(way, 0.55f)));
      c->drawLine(a, mid - 7, b, mid + 7, l);
      c->drawLine(b, mid + 7, b, end, lineP(withAlpha(way, 0.8f)));
    }
    const char *s0 = "before", *s1 = "now";
    textAt(c, x, s0, bounds().width() - 6 - textW(x, s0, 9), top + 8, 9, withAlpha(ink, 0.6f));
    textAt(c, x, s1, bounds().width() - 6 - textW(x, s1, 9), mid + 15, 9, withAlpha(ink, 0.6f));
  }

  GrooveHost fApp;
  double fX0 = 0, fSpan = 4, fFrom = 0;
  float fDown = -1, fH = 0;
};

// ======================================================================= the window
class GrooveWindow : public GrooveSheet {
 public:
  explicit GrooveWindow(GrooveHost app) : GrooveSheet("Groove", kW), fApp(std::move(app)) {
    if (!fApp.show) fApp.show = [this](const Groove& g) { refresh(); look(g); };
    View* head = body->add<View>();
    head->row().alignItems(1).gap(8);
    fFor = head->add<Label>("", 2, Label::Lab, 500);
    fFor->lines(1).grow().shrink(1);
    fRead = head->add<FaceButton>(FaceButton::Key, "", "Extract groove", [this] { if (const auto ids = targets(); !ids.empty()) extractGroove(fApp, ids[0]); });
    fRead->tip = "Read the timing and accents of the selected clip, notes or audio, and keep them as a groove";
    fList = body->add<ui::ScrollView>();
    fList->height(kList);
    fPic = body->add<Picture>(fApp);
    fSaid = body->add<Label>("", 2, Label::Ink);
    fSaid->lines(2);
    fSaid->minWidth(kW - 28).height(34);
    View* r = body->add<View>();
    r->row().alignItems(1).gap(10);
    auto slider = [&](const char* name, const char* tip, auto change) {
      ui::Slider* s = r->add<ui::Slider>(176.f);
      s->setLook(ui::Slider::Named, name);
      s->defaultValue = 1;
      s->tip = tip;
      s->onChange = [this, change](float v) { change(v); push(true); };
      s->onDone = [this] { settle(); };
      return s;
    };
    fTiming = slider("Timing", "How far the notes and hits go to the groove: 0 % = as they were, 100 % = right on it", [this](float v) { fPic->set.timing = std::round(v * 100) / 100; });
    fAccents = slider("Accents", "How much of the groove's loud and soft the notes take. Audio keeps its own loudness", [this](float v) { fPic->set.accents = std::round(v * 100) / 100; });
    r->add<View>()->grow();
    ui::ChoiceBox* box = r->add<ui::ChoiceBox>(2.f);
    fBefore = box->add<FaceButton>(FaceButton::Choice, "", "Before", [this] { turn(true); });
    fAfter = box->add<FaceButton>(FaceButton::Choice, "", "After", [this] { turn(false); });
    fBefore->tip = "See and hear the clip as it was; the groove stays on it";
    fAfter->tip = "See and hear it with the groove";
    fOff = r->add<FaceButton>(FaceButton::Key, "", "Take it off", [this] { takeGrooveOff(fApp, targets()); });
    note->setHidden(true);  // what it did is said above the sliders
    fOff->tip = "No groove: every note and hit goes back to its own place";
    refresh();
  }

  // the song or the selection changed
  void refresh() override {
    song::Song* S = songOf(fApp);
    if (!S || fPushing) return;
    const std::vector<std::string> ids = targets();
    const song::Clip* lead = nullptr;
    int n = 0, on = 0, notes = 0;
    bool mixed = false;  // not all of them have the same one
    for (const std::string& id : ids) {
      const song::Clip* c = clipOf(S, id);
      if (c->chain >= 0 && c->repI > 0) continue;
      ++n;
      notes += c->midi;
      if (c->groove) { ++on; if (!lead) lead = c; mixed |= c->groove->name != lead->groove->name; }
    }
    if (lead) { fPic->g = *lead->groove; fPic->set = lead->grooveSet; fShown = false; }
    else if (!fShown) { fPic->g = {}; fPic->set = {}; }
    fPic->refresh(ids);
    const song::Clip* first = ids.empty() ? nullptr : clipOf(S, ids[0]);
    const std::string name = !first ? "" : fPic->rows.empty() ? first->name : fPic->rows[0].name;
    fFor->setText(!n ? "No clip selected" : n == 1 ? name + (on ? " has the groove \"" + lead->groove->name + "\"" : "") : plural(n, "clip") + (on == n && mixed ? " with different grooves" : on == n ? " with the groove \"" + lead->groove->name + "\"" : ""));
    fRead->setEnabled(n == 1);
    tiles();
    if (!fTiming->dragging()) fTiming->setValue((float)fPic->set.timing);
    if (!fAccents->dragging()) fAccents->setValue((float)fPic->set.accents);
    fTiming->setEnabled(on);
    fAccents->setEnabled(on && notes);
    fBefore->setOn(on && fPic->set.off);
    fAfter->setOn(on && !fPic->set.off);
    for (ui::Button* b : {(ui::Button*)fBefore, (ui::Button*)fAfter, (ui::Button*)fOff}) b->setEnabled(on);
    fSaid->setText(words(n, on));
  }
  // a groove to look at that no selected clip has yet (just extracted)
  void look(const Groove& g) override {
    fPic->g = g;
    fPic->set = {};
    fShown = true;
    refresh();
  }
  std::string said() const { return fSaid->text(); }
  const Picture& picture() const { return *fPic; }

 private:
  static constexpr float kList = 156;
  std::vector<std::string> targets() const {
    std::vector<std::string> r;
    const song::Song* S = songOf(fApp);
    for (const std::string& id : fApp.screen->selected()) if (clipOf(S, id)) r.push_back(id);
    std::sort(r.begin(), r.end(), [&](const std::string& a, const std::string& b) {  // from the top, then from the left
      int ta = 0, tb = 0;
      const double sa = clipOf(S, a, &ta)->start, sb = clipOf(S, b, &tb)->start;
      return ta != tb ? ta < tb : sa < sb;
    });
    return r;
  }

  void tiles() {
    song::Song* S = songOf(fApp);
    std::vector<Groove> own = S->ownGrooves();
    std::string key;
    for (const Groove& g : own) key += g.name + "\n" + std::to_string(g.steps()) + "|";
    if (key != fKey || fTiles.empty()) {
      fKey = key;
      fTiles.clear();
      View* C = fList->content();
      C->clearChildren();
      C->gap(5);
      auto group = [&](const char* title, const std::vector<Groove>& gs, bool mine) {
        if (gs.empty()) return;
        C->add<Label>(title, 1, Label::Mut);
        View* row = nullptr;
        int k = 0;
        for (size_t i = 0; i < gs.size(); ++i) {
          const size_t at = mine ? gs.size() - 1 - i : i;  // the newest first
          if (gs[at].empty()) continue;
          if (k++ % 5 == 0) { row = C->add<View>(); row->row().gap(5); }
          Tile* t = row->add<Tile>(gs[at], [this, g = gs[at]] { pick(g); });
          if (mine) { t->onRightClick = [this, t, at] { ownMenu(t, (int)at); }; t->tip += ". Right-click: rename or delete"; }
          fTiles.push_back({t, gs[at]});
        }
      };
      group("From your clips", own, true);
      group("Ready-made", readyGrooves(), false);
    }
    bool found = false;  // the same groove under two names lights once, its own name first
    for (auto& [t, g] : fTiles) { const bool on = !fPic->g.empty() && g.name == fPic->g.name && alike(g, fPic->g); t->setOn(on); found |= on; }
    if (!found && !fPic->g.empty()) for (auto& [t, g] : fTiles) if (alike(g, fPic->g)) { t->setOn(true); break; }
  }

  void pick(const Groove& g) {
    const auto ids = targets();
    if (ids.empty()) { look(g); return; }
    putGroove(fApp, ids, g);
  }
  void ownMenu(View* t, int at) {
    std::vector<MenuItem> m;
    MenuItem r; r.label = "Rename…";
    r.run = [this, at] {
      const auto own = songOf(fApp)->ownGrooves();
      if (at < (int)own.size()) ui::askText(*window(), "Groove name", own[(size_t)at].name, [ap = fApp, at](const std::string& s) {
        song::Song* S = songOf(ap);
        auto G = S ? S->ownGrooves() : std::vector<Groove>();
        if (s.empty() || at >= (int)G.size()) return;
        G[(size_t)at].name = s;
        keep(*S, G[(size_t)at], at);
        ap.screen->edited(false);
      });
    };
    MenuItem d; d.label = "Delete"; d.danger = true;
    d.tip = "Out of the list; clips that have it keep it";
    d.run = [this, at] { if (song::Song* S = songOf(fApp)) { keep(*S, {}, at); fApp.screen->edited(false); } };
    m.push_back(r);
    m.push_back(d);
    const SkRect b = t->winRect();
    ui::openMenu(*window(), m, {b.left(), b.bottom() + 4});
  }

  void push(bool live) {
    song::Song* S = songOf(fApp);
    const auto ids = withGroove(*S, targets());
    if (ids.empty()) return;
    const Groove g = fPic->g;
    fPushing = true;  // each clip keeps its own groove, only the amounts are the same
    std::map<const Groove*, std::vector<std::string>> by;
    if (std::all_of(ids.begin(), ids.end(), [&](const std::string& id) { return clipOf(S, id)->groove->same(g); })) S->setGroove(ids, &g, fPic->set, live);
    else for (const std::string& id : ids) { const auto own = clipOf(S, id)->groove; S->setGroove({id}, own.get(), fPic->set, live); }
    fPushing = false;
    if (live) { fApp.screen->timeline()->dropPictures(); fApp.screen->liveEdited(); }
    fPic->refresh(targets());
    fSaid->setText(words((int)targets().size(), (int)ids.size()));
  }
  void settle() {
    if (song::Song* S = songOf(fApp)) { S->endGesture(); fApp.screen->timeline()->dropPictures(); fApp.screen->edited(true); }
  }
  void turn(bool off) {
    if (fPic->set.off != off) grooveOnOff(fApp, targets());
  }

  std::string words(int n, int on) const {
    if (fPic->g.empty()) return !n ? "" : "Pick a groove: you hear it at once, and you can take it off again at any time.";
    const double ms = fPic->msPerBeat();
    if (!on) {
      std::string s = "\"" + fPic->g.name + "\": ";
      const double beat = ms * kStep;
      double a = 0, z = 0;
      for (size_t i = 0; i < fPic->g.t.size(); ++i) if (fPic->g.hit[i]) { a = std::min(a, fPic->g.t[i]); z = std::max(z, fPic->g.t[i]); }
      if (a * beat > -kStill && z * beat < kStill) s += "only accents, its timing is straight";
      else s += (z * beat >= kStill ? "up to " + song::grooveMs(z * beat) : "") + (z * beat >= kStill && a * beat <= -kStill ? ", " : "") + (a * beat <= -kStill ? "up to " + song::grooveMs(a * beat) : "");
      return s + ". Select the clips that should play like this, then click it.";
    }
    int moved = 0, still = 0, soft = 0;
    double a = 0, z = 0;
    bool midi = false, audio = false;
    for (const Picture::Row& r : fPic->rows) {
      if (!r.grooved) continue;
      (r.midi ? midi : audio) = true;
      for (const Picture::Mark& m : r.marks) {
        const double d = (m.now - m.was) * ms;
        if (std::fabs(d) < kStill) ++still; else ++moved;
        a = std::min(a, d); z = std::max(z, d);
        soft += std::fabs(m.v1 - m.v0) > 0.004;
      }
    }
    if (fPic->set.off) return "Before: as it was, without the groove. After brings it back.";
    const char* what = midi && audio ? "note or hit" : audio ? "hit" : "note";
    std::string s;
    if (!moved) s = std::string("No ") + what + " moved";
    else {
      s = (midi && audio ? std::to_string(moved) + " notes and hits" : plural(moved, what)) + " moved: ";
      if (z >= kStill) s += "up to " + song::grooveMs(z);
      if (z >= kStill && a <= -kStill) s += ", ";
      if (a <= -kStill) s += "up to " + song::grooveMs(a);
      if (still) s += ". " + std::to_string(still) + (still == 1 ? " stays" : " stay") + " in place";
    }
    if (soft) s += ". " + std::to_string(soft) + (soft == 1 ? " is" : " are") + " louder or softer";
    if (n > on) s += ". " + std::to_string(n - on) + " of the selected clips " + (n - on == 1 ? "has" : "have") + " no groove";
    return s + ".";
  }

  GrooveHost fApp;
  Label *fFor, *fSaid;
  ui::Button *fRead, *fBefore, *fAfter, *fOff;
  ui::ScrollView* fList;
  Picture* fPic;
  ui::Slider *fTiming, *fAccents;
  std::vector<std::pair<Tile*, Groove>> fTiles;
  std::string fKey;
  bool fPushing = false, fShown = false;
};
GrooveWindow* theWindow() { return static_cast<GrooveWindow*>(findSheet("groove")); }

void heardAndSeen(const GrooveHost& app) {
  app.screen->timeline()->dropPictures();
  app.screen->edited(true);
}
}  // namespace

std::vector<Groove> readyGrooves() {
  std::vector<Groove> r;
  for (const pr::Groove& g : pr::grooves()) {
    Groove o;
    o.name = g.name;
    for (int i = 0; i < 16; ++i) { o.t.push_back(g.t[i]); o.v.push_back(g.v[i]); o.hit.push_back(1); }
    r.push_back(std::move(o));
  }
  return r;
}

std::string readGroove(const GrooveHost& app, const std::string& id, Groove& out) {
  song::Song* S = songOf(app);
  int ti = 0;
  const song::Clip* c = clipOf(S, id, &ti);
  if (!c) return "Select a clip first";
  std::vector<song::GrooveHit> h;
  if (c->midi) {
    for (const song::Song::ENote& n : S->clipNotes(id)) if (!n.m && n.s >= c->off - 1e-9 && n.s < c->off + c->len) h.push_back({c->start + n.s - c->off, n.v});
  } else {
    const auto P = S->warpMarks(*c);
    if (P.size() < 2) return "This clip's audio is not loaded";
    const double org = c->warpOn ? c->start - c->off : S->recStart(*c);
    for (double s : hitsOf(app, *c)) h.push_back({org + lineAt(P, s, true, false), std::pow(loudAt(*S, *c, s), 0.6)});
  }
  const std::string name = c->name.empty() ? S->tracks[(size_t)ti].name : c->name;
  const std::string why = song::grooveFrom(h, S->sigs, c->start, c->start + c->len, name, out);
  // a hit in a recording is found to about 4 ms: less than that is not its feel
  if (const double least = 4 / (60000 / S->tempo.bpmAt(c->start) * kStep); why.empty() && !c->midi) for (double& t : out.t) if (std::fabs(t) < least) t = 0;
  return why;
}

bool extractGroove(const GrooveHost& app, const std::string& id) {
  Groove g;
  if (const std::string why = readGroove(app, id, g); !why.empty()) { if (app.say) app.say(why); return false; }
  song::Song* S = songOf(app);
  g = Groove::from(g.value());  // as the song keeps it
  g.name = freeName(*S, g.name);
  keep(*S, g);
  app.screen->edited(false);
  if (app.show) app.show(g);
  return true;
}

int putGroove(const GrooveHost& app, const std::vector<std::string>& ids, const Groove& g) {
  song::Song* S = songOf(app);
  if (!S || g.empty()) return 0;
  const size_t steps = S->history().undoSteps().size();
  std::vector<std::string> to;
  std::string why;
  GrooveSet set;
  for (const std::string& id : ids) if (const song::Clip* c = clipOf(S, id); c && c->groove) { set = c->grooveSet; set.off = false; break; }  // another groove: as far as the one before
  for (const std::string& id : ids) {
    const song::Clip* c = clipOf(S, id);
    if (!c) continue;
    if (!c->midi && !c->groove) {  // the hits it is going to move
      const bool warped = c->warpOn;
      if (Groove own; !warped) if (const std::string w = readGroove(app, id, own); !w.empty()) { why = w; continue; }
      if (c->warp.size() < 3) {
        if (S->setWarpHits(id, hitsOf(app, *c), app.screen->wzSens, true, false) < 1) { why = "No clear hits were found in this audio"; continue; }
        if (!warped) S->editClip(id, "Groove", [](Value& v) {  // no warp again without the groove
          Value w = v.get("warp");
          v = fm::objWith(v, fm::key("warp"), fm::objWith(w, fm::key("gr"), fm::objWith(fm::emptyObj(), fm::key("was"), Value::num(1))));
          return true;
        });
      }
    }
    to.push_back(id);
  }
  const int n = to.empty() ? 0 : S->setGroove(to, &g, set, false, "Groove");
  if (n) S->squashSince(steps, "Groove");
  if (!why.empty() && app.say) app.say(why);
  if (n) heardAndSeen(app);
  return n;
}

bool takeGrooveOff(const GrooveHost& app, const std::vector<std::string>& ids) {
  song::Song* S = songOf(app);
  if (!S || !S->setGroove(withGroove(*S, ids), nullptr, {}, false, "Take the groove off")) return false;
  heardAndSeen(app);
  return true;
}

bool grooveOnOff(const GrooveHost& app, const std::vector<std::string>& all) {
  song::Song* S = songOf(app);
  if (!S) return false;
  const auto ids = withGroove(*S, all);
  if (ids.empty()) return false;
  const bool off = !clipOf(S, ids[0])->grooveSet.off;
  const size_t steps = S->history().undoSteps().size();
  for (const std::string& id : ids) {
    const song::Clip* c = clipOf(S, id);
    GrooveSet s = c->grooveSet;
    s.off = off;
    const auto g = c->groove;
    S->setGroove({id}, g.get(), s, false, off ? "Groove off" : "Groove on");
  }
  S->squashSince(steps, off ? "Groove off" : "Groove on");
  heardAndSeen(app);
  return true;
}

std::unique_ptr<GrooveSheet> grooveWindow(GrooveHost h) { return std::make_unique<GrooveWindow>(std::move(h)); }

// ======================================================================= in the app
namespace {
GrooveHost hostOf(AppCore& app) {
  AppCore* ap = &app;
  return {app.arrangement(), [ap](const std::string& why) { ap->ui().notify(why, 1); },
          [ap](const Groove& g) { openGroove(*ap); if (GrooveWindow* w = theWindow()) w->look(g); }};
}
}  // namespace

std::string readGroove(AppCore& app, const std::string& id, Groove& out) { return readGroove(hostOf(app), id, out); }
bool extractGroove(AppCore& app, const std::string& id) { return extractGroove(hostOf(app), id); }
int putGroove(AppCore& app, const std::vector<std::string>& ids, const Groove& g) { return putGroove(hostOf(app), ids, g); }
bool takeGrooveOff(AppCore& app, const std::vector<std::string>& ids) { return takeGrooveOff(hostOf(app), ids); }
bool grooveOnOff(AppCore& app, const std::vector<std::string>& ids) { return grooveOnOff(hostOf(app), ids); }

std::vector<MenuItem> grooveMenu(AppCore* ap, const std::string& id, const std::vector<std::string>& sel) {
  song::Song* S = songOf(*ap);
  const song::Clip* c = clipOf(S, id);
  std::vector<MenuItem> m;
  if (!c) return m;
  auto add = [](std::vector<MenuItem>& to, const std::string& l, std::function<void()> f, const char* tip = "") -> MenuItem& {
    MenuItem i;
    i.label = l; i.run = std::move(f); i.tip = tip;
    to.push_back(std::move(i));
    return to.back();
  };
  auto grooves = [&](std::vector<MenuItem>& to, const std::vector<Groove>& gs) {
    for (const Groove& g : gs) {
      if (g.empty()) continue;
      MenuItem& i = add(to, g.name, [ap, sel, g] { putGroove(*ap, sel, g); });
      i.check = true;
      i.checked = c->groove && c->groove->name == g.name && alike(*c->groove, g);
    }
  };
  add(m, "Extract groove", [ap, id] { extractGroove(*ap, id); }, "Reads how early, late, loud and soft this clip plays, to put it on other clips");
  add(m, "Groove window…", [ap] { openGroove(*ap); }, "All grooves, and a picture of what the groove did to the clip");
  m.push_back({"-"});
  MenuItem h; h.label = sel.size() > 1 ? "Put on " + std::to_string(sel.size()) + " clips" : "Put on this clip"; h.head = true;
  m.push_back(h);
  std::vector<Groove> own = S->ownGrooves();
  std::reverse(own.begin(), own.end());
  if (own.size() > 8) own.resize(8);  // the newest; all of them are in the window
  grooves(m, own);
  MenuItem r; r.label = "Ready-made";
  grooves(r.kids, readyGrooves());
  m.push_back(r);
  if (c->groove) {
    m.push_back({"-"});
    MenuItem& on = add(m, "Groove on", [ap, sel] { grooveOnOff(*ap, sel); }, "Off: as it was before, the groove stays on the clip");
    on.onOff = true;
    on.checked = !c->grooveSet.off;
    add(m, "Take the groove off", [ap, sel] { takeGrooveOff(*ap, sel); }, "Every note and hit goes back to its own place");
  }
  return m;
}

void openGroove(AppCore& app) {
  if (!songOf(app)) return needSong(app);
  if (GrooveWindow* w = theWindow()) { w->refresh(); return; }
  ui::Window& w = app.ui();
  Sheet* s = openSheet(app, "groove", std::make_unique<GrooveWindow>(hostOf(app)));
  (void)w; (void)s;
}

void installGroove(AppCore& app) {
  AppCore* ap = &app;
  ui::ArrangeScreen* A = app.arrangement();
  A->onGroove = [ap] { openGroove(*ap); };
  auto chain = [](std::function<void()>& f) { f = [before = f] { if (before) before(); if (GrooveWindow* w = theWindow()) w->refresh(); }; };
  chain(A->onSongChanged);
  chain(A->onSelection);
}

}  // namespace fn::rest
