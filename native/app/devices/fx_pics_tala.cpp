// Fortuan Native: Talavera's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics3.cpp).
// A wall of 14 x 10 painted tiles: every tile is a place in the sound the wall was made of, dark sounds at the left, bright ones at
// the right, loud ones on top. The tiles that sound light up, a line joins the last ones, the white dot is the sound that comes in
// (engine/core/dev_tala.h, drRead). At rest a made-up phrase shows what the dials do: Tile size as the length of its steps, Layers as
// the tiles lit at once, Faithful as how closely the line follows the dots, Sticky as steps that stay where they are.
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <memory>

#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr int kCols = 14, kRows = 10, kCells = kCols * kRows;
constexpr float kTile = 17, kLeft = 7, kTop = 8, kWide = kCols * kTile, kHigh = kRows * kTile, kFoot = kTop + kHigh;

// the glazes: two paints on a pale tile, by the set the tiles come from
struct Glaze { const char* set; SkColor one, two; };
constexpr Glaze kGlaze[] = {
    {"bells", 0xff2f5fc4, 0xffe0a92e},      // colour: the paint on the tiles, cobalt and yellow
    {"choir", 0xff7a4fc0, 0xffe58a5a},      // colour: the paint on the tiles, violet and terracotta
    {"growls", 0xffb8452f, 0xff2d2f45},     // colour: the paint on the tiles, red clay and ink
    {"drums", 0xffd2602c, 0xff2f5fc4},      // colour: the paint on the tiles, terracotta and cobalt
    {"strings", 0xff8a4a2c, 0xffd9b04a},    // colour: the paint on the tiles, walnut and honey
    {"plucks", 0xff2c8f7c, 0xffe0a92e},     // colour: the paint on the tiles, copper green and yellow
    {"wood", 0xff9a6a35, 0xff4a7a3c},       // colour: the paint on the tiles, oak and leaf
    {"keys", 0xff2f7f9c, 0xffe3b45c},       // colour: the paint on the tiles, lagoon and brass
    {"muted", 0xffa8552f, 0xff3c5f8a},      // colour: the paint on the tiles, rust and denim
    {"metal", 0xff4d6476, 0xff9fb4c4},      // colour: the paint on the tiles, steel and tin
    {"creatures", 0xff3f8f3a, 0xffc23f7a},  // colour: the paint on the tiles, moss and pink
    {"air", 0xff3f9ac8, 0xff8fc9b0},        // colour: the paint on the tiles, sky and mint
};
constexpr Glaze kOther = {"", 0xff5a6fa8, 0xffc9a24a};  // colour: the paint on the tiles, slate blue and sand (own sounds, a track, the past)
constexpr SkColor kClay = 0xffece4d2;                   // colour: the pale ground of a glazed tile

uint32_t dice(uint32_t a, uint32_t b) { uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu; h ^= h >> 15; h *= 0xC2B2AE3Du; return h ^ (h >> 13); }
float chance(uint32_t a, uint32_t b) { return (float)(dice(a, b) & 0xffff) / 65536.f; }

struct TalaBox {
  std::string set;
  double size, faith, stick, keep, pitch, mix;
  int layers;
  bool back, live;
  TalaBox(const DeviceDef& d, const DeviceState& st) {
    V v{d, st};
    set = v.text("tiles", "bells");
    size = clampd(v("size", 80), 25, 400); faith = clampd(v("faith", 100), 0, 100) / 100; stick = clampd(v("stick", 40), 0, 100) / 100;
    keep = clampd(v("keep"), 0, 600); pitch = clampd(v("pitch"), -24, 24); mix = clampd(v("mix", 100), 0, 100) / 100;
    layers = (int)std::lround(clampd(v("layers", 4), 1, 6)); back = v("rev") > 0; live = set == "track" || set == "self";
  }
  const Glaze& glaze() const { for (const Glaze& g : kGlaze) if (set == g.set) return g; return kOther; }
  static SkPoint mid(int cell) { return {kLeft + ((float)(cell % kCols) + .5f) * kTile, kTop + ((float)(cell / kCols) + .5f) * kTile}; }
  static int cellAt(double x, double y) { return (int)clampd(x * kCols, 0, kCols - 1) + kCols * (int)clampd((1 - y) * kRows, 0, kRows - 1); }
  float sizeX() const { return kLeft + 12 + (kWide - 24) * (float)(std::log(size / 25) / std::log(16.)); }
  float layersY() const { return kFoot - 14 - (kHigh - 30) * (float)(layers - 1) / 5; }
  float keepX() const { return kLeft + 4.5f * kTile * (float)std::sqrt(keep / 600); }
  // the made-up phrase: where the sound is at step i, and the tile that is laid for it
  static SkPoint sound(int i) { return {(float)(.5 + .38 * std::sin(i * 1.15 + .6)), (float)(.52 + .34 * std::sin(i * .74 + 2.1))}; }
  int steps() const { return (int)clampd(std::lround(620 / size), 3, 12); }
  int laid(int i, int layer) const {
    int at = i;
    while (at > 0 && layer == 0 && chance(77, (uint32_t)at) < .75f * stick) --at;  // it stays on its tile
    const SkPoint t = sound(at);
    const float off = 1 - (float)faith;
    const double x = t.x() + pitch / 90 + (chance(3 + (uint32_t)layer, (uint32_t)at) - .5) * (layer ? .5 : 0) + off * (chance(9 + (uint32_t)layer, (uint32_t)at) - .5) * 1.1;
    const double y = t.y() + (chance(5 + (uint32_t)layer, (uint32_t)at) - .5) * (layer ? .45 : 0) + off * (chance(11 + (uint32_t)layer, (uint32_t)at) - .5) * 1.1;
    return cellAt(x, y);
  }
};

// one tile's painting, k = which of five, turned by quarters
void motif(SkCanvas* c, SkRect r, int k, int turn, const Glaze& g, float a) {
  const float x = r.left(), y = r.top(), s = r.width(), m = s / 2;
  const SkPaint one = fill(withAlpha(g.one, a)), two = fill(withAlpha(g.two, a));
  c->save();
  c->clipRect(r);
  c->translate(x + m, y + m);
  c->rotate(90.f * (float)turn);
  if (k == 0) {  // quarter circles in two corners
    c->drawCircle(-m, -m, s * .62f, one);
    c->drawCircle(-m, -m, s * .3f, two);
    c->drawCircle(m, m, s * .34f, one);
  } else if (k == 1) {  // a star of eight
    SkPathBuilder p;
    for (int i = 0; i < 16; ++i) {
      const float w = (float)i * .392699f, q = i & 1 ? s * .2f : s * .46f;
      i ? p.lineTo(q * std::cos(w), q * std::sin(w)) : p.moveTo(q * std::cos(w), q * std::sin(w));
    }
    p.close();
    c->drawPath(p.detach(), one);
    c->drawCircle(0, 0, s * .13f, two);
  } else if (k == 2) {  // four petals
    for (int i = 0; i < 4; ++i) {
      c->save();
      c->rotate(45.f + 90.f * (float)i);
      c->drawOval(SkRect::MakeLTRB(s * .06f, -s * .13f, s * .56f, s * .13f), i & 1 ? two : one);
      c->restore();
    }
  } else if (k == 3) {  // a diamond in a frame
    SkPathBuilder p;
    p.moveTo(0, -m).lineTo(m, 0).lineTo(0, m).lineTo(-m, 0).close();
    c->drawPath(p.detach(), one);
    c->drawRect(SkRect::MakeLTRB(-s * .15f, -s * .15f, s * .15f, s * .15f), two);
  } else {  // a wave from corner to corner
    c->drawCircle(-m, m, s * .75f, two);
    c->drawCircle(-m, m, s * .5f, fill(withAlpha(kClay, a)));
    c->drawCircle(-m, m, s * .27f, one);
  }
  c->restore();
}

void lit(SkCanvas* c, int cell, SkColor col, float a) {  // a tile that sounds
  const SkPoint m = TalaBox::mid(cell);
  const SkRect r = SkRect::MakeXYWH(m.x() - kTile / 2, m.y() - kTile / 2, kTile, kTile);
  c->drawRect(r.makeInset(1, 1), fill(withAlpha(SK_ColorWHITE, .55f * a)));
  c->drawRect(r.makeInset(.5f, .5f), stroke(withAlpha(col, a), 2));
}
void trail(SkCanvas* c, const std::vector<int>& cells, float a) {
  for (size_t i = 1; i < cells.size(); ++i) {
    const float u = (float)i / (float)cells.size();
    c->drawLine(TalaBox::mid(cells[i - 1]), TalaBox::mid(cells[i]), stroke(withAlpha(SK_ColorBLACK, .55f * a * u), 3.6f));
    c->drawLine(TalaBox::mid(cells[i - 1]), TalaBox::mid(cells[i]), stroke(white(a * (.25f + .75f * u)), 1.6f));
  }
}

void talaPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const TalaBox M(a.d, a.s);
  const SkRect all = SkRect::MakeSize(z);
  c->drawRect(all, fill(wellGround(0xff14161d)));  // colour: the night the wall stands in, in the older themes
  const Glaze& g = M.glaze();
  const float full = M.live ? .38f : 1.f;  // a wall that is laid while the sound plays is bare until then
  for (int i = 0; i < kCells; ++i) {
    const SkPoint m = TalaBox::mid(i);
    const SkRect r = SkRect::MakeXYWH(m.x() - kTile / 2 + .5f, m.y() - kTile / 2 + .5f, kTile - 1, kTile - 1);
    // the dark side of the wall lies in the shade
    const float light = full * (.42f + .5f * (float)(i % kCols) / (kCols - 1) + .08f * (1 - (float)(i / kCols) / (kRows - 1)));
    c->drawRect(r, fill(withAlpha(kClay, light * .9f)));
    // four tiles make one figure, as such walls are laid: the same painting, each turned a quarter further
    const int q = (i / kCols / 2) * (kCols / 2) + i % kCols / 2, turn = (i % kCols & 1) ? ((i / kCols & 1) ? 2 : 1) : ((i / kCols & 1) ? 3 : 0);
    motif(c, r, (int)(dice(41, (uint32_t)q) % 5), turn + (M.back ? 2 : 0), g, light);
  }
  if (M.keep > 0) {  // Keep lows: there the sound itself stays, the wall is plaster
    const float x = M.keepX();
    c->drawRect(SkRect::MakeLTRB(kLeft, kTop, x, kFoot), fill(withAlpha(wellGround(0xff14161d), .82f)));  // colour: the same night
    vline(c, x, kTop, kFoot, stroke(kSoft, 1.4f));
  }
  if (!a.under && !a.thumb) {
    std::vector<int> way;
    const int n = M.steps();
    for (int i = 0; i < n; ++i) way.push_back(M.laid(i, 0));
    for (int l = M.layers - 1; l >= 0; --l) lit(c, M.laid(n - 1, l), a.col, l ? .55f : 1.f);
    trail(c, way, .9f);
    for (int i = 0; i < n; ++i) { const SkPoint t = TalaBox::sound(i); c->drawCircle(kLeft + t.x() * kWide, kTop + (1 - t.y()) * kHigh, 2, fill(white(.95f))); }
  }
  const SkColor say = white(.62f);
  text(c, a, "dark", kLeft, z.height() - 8, say, 9.5f);
  text(c, a, "bright", kLeft + kWide, z.height() - 8, say, 9.5f, 2);
  text(c, a, M.live ? (M.set == "self" ? "laid from its own past" : "laid from another track") : fmt("%.0f ms", M.size), kLeft + kWide / 2, z.height() - 8, say, 9.5f, 1);
}

bool talaTold(const std::vector<float>& r) { return r.size() >= 22 && (r[2] > kQuiet || r[1] > .02f); }
struct TalaKept { std::deque<int> way; std::array<float, kCells> glow{}; float x = 0, y = 0; double t = 0; bool begun = false; };
void talaMove(SkCanvas* c, SkSize, const PicArgs& a, const PicUi&) {
  const std::vector<float>& r = a.heard->report;
  if (r.size() < 22) return;
  if (!a.heard->kept) a.heard->kept = std::make_shared<TalaKept>();
  TalaKept& k = *std::static_pointer_cast<TalaKept>(a.heard->kept);
  const TalaBox M(a.d, a.s);
  const float dt = (float)clampd(a.heard->now - k.t, 0, .2);
  k.t = a.heard->now;
  // cells that hold no tile yet, or never (a small sound of the user's)
  for (int i = 0; i < kCells; ++i) {
    const bool there = ((uint32_t)r[16 + (size_t)(i / 24)] >> (i % 24)) & 1u;
    const SkPoint m = TalaBox::mid(i);
    const SkRect q = SkRect::MakeXYWH(m.x() - kTile / 2 + .5f, m.y() - kTile / 2 + .5f, kTile - 1, kTile - 1);
    if (M.live ? there : !there) c->drawRect(q, fill(M.live ? white(.2f) : withAlpha(SK_ColorBLACK, .3f)));
  }
  float top = 1e-6f;
  for (int i = 0; i < 6; ++i) top = std::max(top, r[5 + 2 * (size_t)i]);
  int main = -1;
  float most = 0;
  for (float& g : k.glow) g = std::max(0.f, g - dt * 5);
  if (r[2] > kQuiet) for (int i = 0; i < 6; ++i) {
    const int cell = (int)r[4 + 2 * (size_t)i];
    if (cell < 0 || cell >= kCells) continue;
    const float g = std::sqrt(r[5 + 2 * (size_t)i] / top);
    k.glow[(size_t)cell] = std::max(k.glow[(size_t)cell], g);
    if (g > most) { most = g; main = cell; }
  }
  if (main >= 0 && (k.way.empty() || k.way.back() != main)) { k.way.push_back(main); if (k.way.size() > 9) k.way.pop_front(); }
  for (int i = 0; i < kCells; ++i) if (k.glow[(size_t)i] > .03f) lit(c, i, a.col, k.glow[(size_t)i]);
  trail(c, {k.way.begin(), k.way.end()}, .85f);
  if (r[1] > .02f) {
    const float x = kLeft + 4 + (kWide - 8) * (float)clampd(r[0], 0, 1), y = kFoot - 4 - (kHigh - 8) * (float)clampd(r[1], 0, 1), u = k.begun ? 1 - std::exp(-dt * 18) : 1;
    k.x += (x - k.x) * u; k.y += (y - k.y) * u; k.begun = true;
    liveSpot(c, k.x, k.y, k.y);
  }
}

void talaHandles(const DeviceDef& d, const DeviceState& st, SkSize, const PicUi&, std::vector<PicHandle>& o) {
  const TalaBox M(d, st);
  PicHandle h = handle("size", M.sizeX(), M.layersY(), d.color, fmt("Tile size %.0f ms, %d layer%s", M.size, M.layers, M.layers == 1 ? "" : "s"), {"size", "layers"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["size"] = std::round(clampd(M.size * std::pow(16., m.x() / (kWide - 24)), 25, 400));
    s.v["layers"] = std::round(clampd(M.layers - m.y() / (kHigh - 30) * 5, 1, 6));
  });
  h.look = PicHandle::Ring;
  o.push_back(std::move(h));
  PicHandle k = handle("keep", M.keepX(), kTop, kSoft, M.keep > 0 ? fmt("Keeps the sound under %.0f Hz", M.keep) : "Keep lows: off", {"keep"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    const double u = clampd((M.keepX() - kLeft + m.x()) / (4.5 * kTile), 0, 1);
    s.v["keep"] = u < .15 ? 0 : std::round(u * u * 600);
  });
  k.look = PicHandle::Line;
  k.y1 = kFoot;
  k.reach = 7;
  o.push_back(std::move(k));
}
}  // namespace

void talaveraPic(std::map<std::string, InstPic>& o) {
  InstPic p{kWide + 2 * kLeft, talaPaint, talaHandles};
  p.move = talaMove;
  p.told = talaTold;
  o["tala"] = p;
}
}  // namespace fn::dev
