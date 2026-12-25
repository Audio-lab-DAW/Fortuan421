// Fortuan Native: Chimera's picture (25 Dec 2026), the same touch engine as the other effects' (fx_pics3.cpp).
// Three animals, each the shape of a sound: its lows are the chin, its highs the ears, what is loud bulges. The first sound stands
// at the left, the second at the right, and the one melted out of both on the field between them. The white dot on the field is
// Colour (sideways) and Rhythm (up), the bead on the rope below is Notes, the animal's outer rim is Size. While sound passes the
// shapes are the real ones (engine/core/dev_chim.h, drRead) and their eyes open with their loudness. At rest they stand still, made
// up from the second sound's name, melted as the dials say.
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#include "devices/live_kit.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
constexpr float kWide = 292, kMidY = 78, kRad = 34, kLeftX = 41, kRightX = kWide - 41, kFieldL = 86, kFieldR = kWide - 86, kFieldT = 12, kFieldB = 144, kRopeY = 165;
constexpr int kBands = 16;
using Shape = std::array<float, kBands>;   // 0 .. 1 from the lows to the highs

constexpr SkColor kFur = 0xffef7d3c;    // colour: the first animal, a fox
constexpr SkColor kScale = 0xff2fb5b0;  // colour: the second animal, a lizard

SkColor blend(SkColor a, SkColor b, float u) {
  auto m = [&](unsigned x, unsigned y) { return (U8CPU)std::lround((float)x + ((float)y - (float)x) * u); };
  return SkColorSetRGB(m(SkColorGetR(a), SkColorGetR(b)), m(SkColorGetG(a), SkColorGetG(b)), m(SkColorGetB(a), SkColorGetB(b)));
}

struct ChimBox {
  std::string who;
  double colour, rhythm, note, breath, size, detail, smooth, keep;
  bool fade;
  ChimBox(const DeviceDef& d, const DeviceState& st) {
    V v{d, st};
    who = v.text("tiles", "speak"); fade = v.text("meet", "glide") == "fade";
    colour = clampd(v("colour", 100), 0, 100) / 100; rhythm = clampd(v("rhythm", 100), 0, 100) / 100; note = clampd(v("note"), 0, 100) / 100; breath = clampd(v("breath", 40), 0, 100) / 100;
    size = clampd(v("size"), -12, 12); detail = clampd(v("detail", 80), 0, 100) / 100; smooth = clampd(v("smooth"), 0, 500); keep = clampd(v("keep"), 0, 600);
  }
  SkPoint dot() const { return {kFieldL + (kFieldR - kFieldL) * (float)colour, kFieldB - (kFieldB - kFieldT) * (float)rhythm}; }
  float bead() const { return kLeftX + (kRightX - kLeftX) * (float)note; }
  float body() const { return 1.f - (float)size * .022f; }   // a small animal has a high voice
  std::string name() const {
    static const std::pair<const char*, const char*> N[] = {{"speak", "Speaking"}, {"choir", "Choir"}, {"beast", "Beast"}, {"robot", "Robot"}, {"drums", "Drums"}, {"bells", "Bells"}, {"strings", "Strings"}, {"track", "Another track"}};
    for (auto& [k, n] : N) if (who == k) return n;
    return "Second";
  }
  // made-up shapes for the picture at rest
  static Shape first() { return {.62f, .78f, .84f, .7f, .74f, .66f, .52f, .56f, .46f, .4f, .42f, .36f, .4f, .52f, .6f, .38f}; }
  Shape second() const {
    if (who == "choir") return {.3f, .5f, .7f, .82f, .7f, .55f, .62f, .58f, .4f, .5f, .56f, .42f, .3f, .3f, .24f, .2f};
    if (who == "beast") return {.95f, .9f, .6f, .72f, .4f, .62f, .35f, .7f, .45f, .5f, .3f, .55f, .3f, .85f, .55f, .2f};
    if (who == "robot") return {.5f, .9f, .4f, .9f, .4f, .8f, .4f, .8f, .4f, .7f, .4f, .7f, .3f, .6f, .3f, .4f};
    if (who == "drums") return {1.f, .85f, .5f, .4f, .42f, .38f, .36f, .4f, .4f, .46f, .5f, .56f, .62f, .7f, .74f, .7f};
    if (who == "bells") return {.2f, .24f, .3f, .4f, .74f, .4f, .8f, .4f, .72f, .36f, .8f, .4f, .66f, .4f, .9f, .4f};
    if (who == "strings") return {.5f, .7f, .8f, .74f, .7f, .68f, .6f, .62f, .5f, .52f, .4f, .44f, .34f, .4f, .3f, .24f};
    if (who == "track") return {.55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f, .55f};
    return {.4f, .6f, .86f, .7f, .5f, .84f, .6f, .4f, .74f, .66f, .4f, .56f, .44f, .3f, .5f, .3f};  // speaking
  }
  Shape melted(const Shape& a, const Shape& b) const {
    Shape o{};
    for (int i = 0; i < kBands; ++i) {
      const float at = clampd(i - size * .5, 0, kBands - 1), u = at - std::floor(at);
      const int k = (int)at, n = std::min(k + 1, kBands - 1);
      auto of = [&](const Shape& s) { return s[(size_t)k] + (s[(size_t)n] - s[(size_t)k]) * u; };
      o[(size_t)i] = of(a) + (of(b) - of(a)) * (float)colour;
    }
    if (detail < .8) {  // coarser: the bulges run into each other
      const float w = (float)(1 - detail / .8);
      float mean = 0;
      for (float v : o) mean += v / kBands;
      for (float& v : o) v += (mean - v) * w * .8f;
    }
    return o;
  }
};

// the outline: up the right side from the chin to the ears, down the left side
SkPath outline(SkPoint m, float rad, const Shape& s) {
  std::array<SkPoint, 2 * kBands> p;
  for (int i = 0; i < kBands; ++i) {
    const float w = 3.14159265f * ((float)i + .5f) / kBands, r = rad * (.5f + .62f * s[(size_t)i]), x = r * std::sin(w), y = r * std::cos(w);
    p[(size_t)i] = {m.x() + x, m.y() + y};
    p[(size_t)(2 * kBands - 1 - i)] = {m.x() - x, m.y() + y};
  }
  SkPathBuilder b;
  auto mid = [](SkPoint a, SkPoint q) { return SkPoint{(a.x() + q.x()) / 2, (a.y() + q.y()) / 2}; };
  b.moveTo(mid(p.back(), p[0]));
  for (size_t i = 0; i < p.size(); ++i) b.quadTo(p[i], mid(p[i], p[(i + 1) % p.size()]));
  b.close();
  return b.detach();
}

// open: 0 asleep .. 1 wide awake
void animal(SkCanvas* c, SkPoint m, float rad, const Shape& s, SkColor col, SkColor rightEye, float open, float alpha) {
  const SkPath p = outline(m, rad, s);
  c->drawPath(p, fill(withAlpha(col, .26f * alpha)));
  c->drawPath(p, stroke(withAlpha(col, alpha), 2));
  const float ex = rad * .25f, ey = m.y() - rad * .08f, er = rad * .115f;
  for (int k = 0; k < 2; ++k) {
    const float x = m.x() + (k ? ex : -ex);
    const SkColor e = k ? rightEye : col;
    if (open < .12f) { c->drawLine(x - er, ey, x + er, ey, stroke(withAlpha(e, alpha), 1.8f)); continue; }
    c->drawOval(SkRect::MakeLTRB(x - er, ey - er * 1.25f * open, x + er, ey + er * 1.25f * open), fill(withAlpha(e, alpha)));
    c->drawOval(SkRect::MakeLTRB(x - er * .34f, ey - er * open, x + er * .34f, ey + er * open), fill(withAlpha(SK_ColorBLACK, .75f * alpha)));
  }
}

void scene(SkCanvas* c, const PicArgs& a, const ChimBox& M, const Shape& A, const Shape& B, const Shape& C, float oa, float ob, float oc) {
  const SkColor mix = blend(kFur, kScale, (float)(.65 * M.colour + .35 * M.note));
  animal(c, {kLeftX, kMidY}, kRad, A, kFur, kFur, oa, 1);
  animal(c, {kRightX, kMidY}, kRad, B, kScale, kScale, ob, 1);
  const SkPoint m{(kFieldL + kFieldR) / 2, kMidY + 2};
  const float R = 47 * M.body();
  if (M.smooth > 0) for (int i = 1; i <= 2; ++i) c->drawPath(outline(m, R * (1 + .07f * (float)i * (float)std::sqrt(M.smooth / 500)), C), stroke(withAlpha(mix, .3f / (float)i), 1.4f));
  animal(c, m, R, C, mix, blend(kFur, kScale, (float)clampd(M.colour * 1.5, 0, 1)), oc, 1);
  if (M.breath > 0 && !a.thumb) for (int i = 0; i < 3; ++i)  // Breath: what it breathes out over the ears
    c->drawCircle(m.x() + (float)(i - 1) * 9, kFieldT + 9 - (float)(i == 1) * 3, 1.f + 1.7f * (float)M.breath, fill(withAlpha(kScale, (float)M.breath * (.35f + .5f * oc))));
}

void chimPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const ChimBox M(a.d, a.s);
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(0xff14161d)));  // colour: the night the animals stand in, in the older themes
  const SkRect field = SkRect::MakeLTRB(kFieldL, kFieldT, kFieldR, kFieldB);
  c->drawRRect(cornered(field, 6), fill(white(.045f)));
  for (int i = 1; i < 4; ++i) {
    vline(c, kFieldL + field.width() * (float)i / 4, kFieldT, kFieldB, stroke(white(.05f), 1));
    c->drawLine(kFieldL, kFieldT + field.height() * (float)i / 4, kFieldR, kFieldT + field.height() * (float)i / 4, stroke(white(.05f), 1));
  }
  // the rope of notes: the first sound's lines at the left, the second's at the right; what is played lies under the bead
  c->drawLine(kLeftX, kRopeY, kRightX, kRopeY, stroke(white(.2f), 1.4f));
  c->drawLine(kLeftX, kRopeY, M.bead(), kRopeY, stroke(withAlpha(kFur, .9f), 1.8f, M.fade));
  for (int i = 0; i < 5; ++i) c->drawLine(kLeftX - 14, kRopeY - 8 + (float)i * 4, kLeftX - 6, kRopeY - 8 + (float)i * 4, stroke(withAlpha(kFur, .9f - .15f * (float)i), 1.4f));
  for (int i = 0; i < 4; ++i) c->drawLine(kRightX + 6, kRopeY - 8 + (float)i * 5.4f, kRightX + 14, kRopeY - 8 + (float)i * 5.4f, stroke(withAlpha(kScale, .9f - .18f * (float)i), 1.4f));
  if (!a.under) { const Shape A = ChimBox::first(), B = M.second(); scene(c, a, M, A, B, M.melted(A, B), .8f, .8f, .8f); }
  const SkColor say = white(.62f);
  text(c, a, "This sound", kLeftX, 130, say, 9.5f, 1);
  text(c, a, M.name(), kRightX, 130, say, 9.5f, 1);
  text(c, a, "Colour", kFieldR - 4, kFieldB - 5, white(.4f), 9, 2);
  text(c, a, "Rhythm", kFieldL + 4, kFieldT + 11, white(.4f), 9);
  text(c, a, "Notes", (kLeftX + kRightX) / 2, z.height() - 6, say, 9.5f, 1);
}

bool chimTold(const std::vector<float>& r) { return r.size() >= 52 && (r[51] > kQuiet || r[48] > -70); }
struct ChimKept { Shape s[3]{}; float open[3] = {0, 0, 0}; double t = 0; bool begun = false; };
void chimMove(SkCanvas* c, SkSize, const PicArgs& a, const PicUi&) {
  const std::vector<float>& r = a.heard->report;
  if (r.size() < 52) return;
  if (!a.heard->kept) a.heard->kept = std::make_shared<ChimKept>();
  ChimKept& k = *std::static_pointer_cast<ChimKept>(a.heard->kept);
  const ChimBox M(a.d, a.s);
  const float dt = (float)clampd(a.heard->now - k.t, 0, .2), u = k.begun ? 1 - std::exp(-dt * 16) : 1;
  k.t = a.heard->now; k.begun = true;
  float top = -200;
  for (int i = 0; i < 3; ++i) top = std::max(top, r[48 + (size_t)i]);
  for (int i = 0; i < 3; ++i) {
    const float lv = (float)clampd((r[48 + (size_t)i] + 66) / 50, 0, 1);
    k.open[i] += (lv - k.open[i]) * (lv > k.open[i] ? 1 : u);
    for (int b = 0; b < kBands; ++b) { const float v = (float)clampd((r[(size_t)(i * kBands + b)] + 42) / 42, 0, 1) * (.35f + .65f * lv); float& s = k.s[i][(size_t)b]; s += (v - s) * u; }
  }
  if (r[51] < kQuiet) k.open[2] = std::min(k.open[2], .1f);
  scene(c, a, M, k.s[0], k.s[1], k.s[2], k.open[0], k.open[1], k.open[2]);
}

void chimHandles(const DeviceDef& d, const DeviceState& st, SkSize, const PicUi&, std::vector<PicHandle>& o) {
  const ChimBox M(d, st);
  const SkPoint p = M.dot();
  PicHandle h = handle("melt", p.x(), p.y(), SK_ColorWHITE, fmt("Colour %.0f%%, Rhythm %.0f%%", M.colour * 100, M.rhythm * 100), {"colour", "rhythm"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["colour"] = std::round(clampd(M.colour * 100 + m.x() / (kFieldR - kFieldL) * 100, 0, 100));
    s.v["rhythm"] = std::round(clampd(M.rhythm * 100 - m.y() / (kFieldB - kFieldT) * 100, 0, 100));
  });
  h.look = PicHandle::Bright;
  h.reach = 18;
  o.push_back(std::move(h));
  PicHandle n = handle("note", M.bead(), kRopeY, blend(kFur, kScale, (float)M.note), M.note == 0 ? "Notes: this sound's" : M.note == 1 ? "Notes: the second's" : fmt("Notes %.0f%% of the way", M.note * 100), {"note"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["note"] = std::round(clampd(M.note * 100 + m.x() / (kRightX - kLeftX) * 100, 0, 100));
  });
  n.look = PicHandle::Bright;
  o.push_back(std::move(n));
}
}  // namespace

void chimeraPic(std::map<std::string, InstPic>& o) {
  InstPic p{kWide, chimPaint, chimHandles};
  p.move = chimMove;
  p.told = chimTold;
  o["chim"] = p;
}
}  // namespace fn::dev
