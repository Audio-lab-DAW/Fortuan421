// Fortuan Native: Electrum's picture (type "etrum"; see inst_pics.h and melt_places.h). Two pools of metal, gold on the left and
// silver on the right, and in each the emblem of the instrument that stands there. Melt lets them run into each other.
//   a click on the upper line   another instrument        a click on the emblem   opens it
//   a click on the lower line   another preset of it      a drag on the emblem    its two main dials, across and up
#include "devices/emblems.h"
#include "devices/inst_pics_kit.h"
#include "devices/melt_places.h"

namespace fn::dev {
using namespace pic;

namespace {
constexpr SkColor kGround = 0xff16151a, kGold = 0xffe8b84a, kSilver = 0xffb9c8d8;  // colour: the two metals, the same picture in every theme (the ground goes through wellGround)

struct Pools {
  float w, h, base;
  explicit Pools(SkSize z) : w(z.width()), h(z.height()), base(z.height() - 26) {}
  float cy() const { return 34 + (base - 36) * .5f; }
  float r() const { return std::min((base - 40) * .44f, w * .17f); }
  float cx(int i, double melt) const {
    const float apart = w * (.13f + .11f * (float)std::fabs(melt * 2 - 1));
    return w / 2 + (i ? apart : -apart);
  }
  float size(int i, double melt) const { return r() * (.7f + .42f * (float)std::sqrt(i ? melt : 1 - melt)); }
  float t0() const { return 26; }
  float t1() const { return w - 26; }
  SkRect line(int i, int row) const { return SkRect::MakeXYWH(i ? w / 2 + 4 : 8, 3 + 15.f * (float)row, w / 2 - (i ? 32 : 12), 15); }
};
SkColor metal(int i) { return i ? kSilver : kGold; }
std::string dialKey(int i, int n) { return std::string(i ? "b" : "a") + (n ? "2" : "1"); }

struct Now { double melt; float loud[2]; int waiting = 0; };

void draw(SkCanvas* c, SkSize z, const PicArgs& a, const Now& n) {
  const Pools G(z);
  const float x[2] = {G.cx(0, n.melt), G.cx(1, n.melt)};
  const SkPath w = poolOutline(x[0], G.size(0, n.melt), x[1], G.size(1, n.melt), G.cy());
  if (ui::flatLook()) {  // no run of colour: each side in its own
    for (int i = 0; i < 2; ++i) {
      c->save();
      c->clipRect(i ? SkRect::MakeLTRB(z.width() / 2, 0, z.width(), z.height()) : SkRect::MakeLTRB(0, 0, z.width() / 2, z.height()));
      c->drawPath(w, fill(withAlpha(metal(i), .14f + .3f * n.loud[i])));
      c->drawPath(w, stroke(metal(i), 1.4f));
      c->restore();
    }
  } else {
    const SkPoint q[2] = {{x[0], 0}, {x[1], 0}};
    const SkColor in[2] = {withAlpha(kGold, .14f + .3f * n.loud[0]), withAlpha(kSilver, .14f + .3f * n.loud[1])}, rim[2] = {kGold, kSilver};
    SkPaint body = fill(SK_ColorWHITE), edge = stroke(SK_ColorWHITE, 1.4f);
    body.setShader(SkGradientShader::MakeLinear(q, in, nullptr, 2, SkTileMode::kClamp));
    edge.setShader(SkGradientShader::MakeLinear(q, rim, nullptr, 2, SkTileMode::kClamp));
    c->drawPath(w, body);
    c->drawPath(w, edge);
  }
  for (int i = 0; i < 2; ++i) {
    const DeviceDef* d = melts::def(a.s, i);
    const float s = G.size(i, n.melt) * .92f, wide = s * 1.5f, high = s * .9f, on = .3f + .7f * (float)std::sqrt(i ? n.melt : 1 - n.melt);
    if (!d) continue;
    SkPaint veil;
    veil.setAlphaf(on);
    const SkRect r = SkRect::MakeXYWH(x[i] - wide / 2, G.cy() - high / 2, wide, high);
    c->saveLayer(&r, &veil);
    if (!drawEmblem(c, r, d->type)) text(c, a, d->name, x[i], G.cy() + 4, metal(i), 11, 1, true);
    c->restore();
  }
  for (int i = 0; i < std::min(n.waiting, 8); ++i) c->drawCircle(z.width() / 2 - 4.f * (float)(std::min(n.waiting, 8) - 1) + 8 * (float)i, G.base - 7, 2, fill(kGold));  // keys that A still holds and B takes over soon
}

void paint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const Pools G(z);
  c->drawRect(SkRect::MakeSize(z), fill(wellGround(kGround)));
  const double melt = v("melt", 50) / 100;
  if (!a.under) draw(c, z, a, {melt, {.5f, .5f}});
  if (a.thumb) return;
  for (int i = 0; i < 2; ++i) {
    const DeviceDef* d = melts::def(a.s, i);
    const std::string p = melts::presetName(a.s, i);
    const float x = i ? z.width() - 32 : 10;  // (the button between picture and dials stands in the corner)
    text(c, a, std::string(i ? "B \xC2\xB7 " : "A \xC2\xB7 ") + (d ? d->name : "") + " \xE2\x96\xBE", x, 15, metal(i), 10.5f, i ? 2 : 0, true);
    text(c, a, (p.empty() ? "Own settings" : p) + " \xE2\x96\xBE", x, 29, white(.62f), 10, i ? 2 : 0, false);
  }
  const float y = G.base + 12, x = G.t0() + (G.t1() - G.t0()) * (float)melt;
  hline(c, G.base, 0, z.width(), stroke(white(.1f), 1));
  text(c, a, "A", 12, y + 4, kGold, 10, 1, true);
  text(c, a, "B", z.width() - 12, y + 4, kSilver, 10, 1, true);
  hline(c, y, G.t0(), x, stroke(kGold, 1.5f));
  hline(c, y, x, G.t1(), stroke(kSilver, 1.5f));
}

void move(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const Heard& H = *a.heard;
  V v{a.d, a.s};
  Now n{v("melt", 50) / 100, {.5f, .5f}};
  if (H.report.size() >= 6) {
    for (int i = 0; i < 2; ++i) n.loud[i] = (float)clampd(std::sqrt(H.rep((size_t)i)), 0, 1);
    n.melt = clampd(H.rep(2), 0, 1);
    n.waiting = (int)H.rep(3);
  }
  draw(c, z, a, n);
}

void handles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Pools G(z);
  const double melt = v("melt", 50);
  const float per = 100 / (G.t1() - G.t0());
  o.push_back(handle("melt", G.t0() + (float)melt / per, G.base + 12, SK_ColorWHITE, "Melt " + pct(melt), {"melt"}, [=](DeviceState& q, SkPoint, SkPoint by) { q.v["melt"] = clampd(std::round(melt + by.x() * per), 0, 100); }));
  for (int i = 0; i < 2; ++i) {
    const std::string kx = dialKey(i, 0), ky = dialKey(i, 1), nx = melts::dialName(s, kx), ny = melts::dialName(s, ky);
    if (nx.empty() && ny.empty()) continue;
    const double x = v(kx.c_str(), 50), y = v(ky.c_str(), 50);
    const float r = G.size(i, melt / 100);
    std::string tag = nx.empty() ? "" : nx + " " + melts::dialValue(s, kx);
    if (!ny.empty()) tag += (tag.empty() ? "" : ", ") + ny + " " + melts::dialValue(s, ky);
    PicHandle h = handle(i ? "bxy" : "axy", G.cx(i, melt / 100), G.cy(), metal(i), tag, {kx, ky}, [=](DeviceState& q, SkPoint, SkPoint by) {
      q.v[kx] = clampd(x + by.x() / r * 50, 0, 100);
      q.v[ky] = clampd(y - by.y() / r * 50, 0, 100);
    });
    h.look = PicHandle::Box;
    h.box = SkRect::MakeLTRB(h.x - r, h.y - r, h.x + r, h.y + r);
    h.click = true;
    o.push_back(std::move(h));
  }
}

bool tap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  const Pools G(z);
  const double melt = V{d, s}("melt", 50) / 100;
  for (int i = 0; i < 2; ++i) {
    const std::string at = i ? "place:b:" : "place:a:";
    if (G.line(i, 0).contains(p.x(), p.y())) { keys = {at + "inst"}; return true; }
    if (G.line(i, 1).contains(p.x(), p.y())) { keys = {at + "preset"}; return true; }
    const float dx = p.x() - G.cx(i, melt), dy = p.y() - G.cy(), r = G.size(i, melt);
    if (dx * dx + dy * dy < r * r) { keys = {at + "open"}; return true; }
  }
  return false;
}

double tail(const DeviceDef&, const DeviceState&) { return 4; }  // the longest of the two is not known here; it stops with the sound
}  // namespace

void addPicsEtrum(std::map<std::string, InstPic>& o) {
  InstPic& p = o["etrum"];
  p.width = 340;
  p.paint = paint;
  p.handles = handles;
  p.tap = tap;
  p.move = move;
  p.tail = tail;
}

}  // namespace fn::dev
