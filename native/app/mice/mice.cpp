// Fortuan Native: the pictures of the mice (mice/mice.h).
#include "mice/mice.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "include/core/SkBlurTypes.h"
#include "include/core/SkMaskFilter.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkPaint.h"
#include "include/core/SkShader.h"
#include "include/effects/SkGradientShader.h"
#include "include/pathops/SkPathOps.h"
#include "include/utils/SkParsePath.h"

namespace fn::mice {

namespace {
SkColor mixed(SkColor a, SkColor b, float t) {  // t = share of b
  auto ch = [&](int s) { return (uint8_t)std::lround(float((a >> s) & 255) * (1 - t) + float((b >> s) & 255) * t); };
  return SkColorSetRGB(ch(16), ch(8), ch(0));
}
SkColor lit(SkColor c, float t) { return t > 0 ? mixed(c, SK_ColorWHITE, t) : mixed(c, SK_ColorBLACK, -t); }
SkColor thin(SkColor c, float a) { return SkColorSetA(c, (U8CPU)std::lround(std::clamp(a, 0.f, 1.f) * 255)); }
SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint pen(SkColor c, float w) { SkPaint p = solid(c); p.setStroke(true); p.setStrokeWidth(w); p.setStrokeJoin(SkPaint::kRound_Join); return p; }
SkPaint soft(SkPaint p, float s) { p.setMaskFilter(SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, s)); return p; }
std::string lower(std::string s) {
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}
}  // namespace

const Model* model(const std::string& id) {
  for (const Model& m : models()) if (id == m.id) return &m;
  return nullptr;
}

const Model* modelOf(const MouseDevice& d) {
  const uint32_t id = (uint32_t)d.vendor << 16 | (uint32_t)(d.product & 0xffff);
  for (const Model& m : models()) if (std::find(m.ids.begin(), m.ids.end(), id) != m.ids.end()) return &m;
  const std::string n = lower(d.name);
  const Model* best = nullptr;  // the longest name that is in it: "mx master 3s" before "mx master"
  size_t len = 0;
  for (const Model& m : models())
    for (const char* w : m.names)
      if (const size_t k = std::strlen(w); k > len && n.find(w) != std::string::npos) best = &m, len = k;
  return best;
}

bool manyMice(const MouseDevice& d) {
  if (d.vendor != 0x046d) return false;
  static constexpr int kReceivers[] = {0xc52b, 0xc532, 0xc534, 0xc52f, 0xc548, 0xc547, 0xc539, 0xc53a, 0xc53f, 0xc541, 0xc545, 0xc54d, 0xc52e, 0xc531};
  return std::find(std::begin(kReceivers), std::end(kReceivers), d.product) != std::end(kReceivers) || lower(d.name).find("receiver") != std::string::npos;
}

Picture::Picture(const Model& m) : fM(m) {
  const char* t = m.look;
  for (SkColor& c : fLook) {
    char* end = nullptr;
    c = SK_ColorBLACK | (SkColor)std::strtoul(t, &end, 16);
    t = end;
  }
  SkPath body;
  for (const Layer& l : shapes()[(size_t)m.shape]) {
    SkPath p = SkParsePath::FromSVGString(l.path).value_or(SkPath());
    if (l.cut) p = Op(p, body, kIntersect_SkPathOp).value_or(p);
    if (l.role != 'L' && l.role != 'H') fAll = Op(fAll, p, kUnion_SkPathOp).value_or(fAll);
    if (l.role == 'B') body = Op(body, p, kUnion_SkPathOp).value_or(p);
    fParts.push_back({l.role, l.button, std::move(p)});
  }
}

SkMatrix Picture::fit(const SkRect& box) const {
  const float k = std::min(box.width() / (float)fM.w, box.height() / (float)fM.h);
  SkMatrix t = SkMatrix::Translate(box.centerX() - (float)fM.w * k / 2, box.centerY() - (float)fM.h * k / 2);
  t.preScale(k, k);
  return t;
}

void Picture::draw(SkCanvas* c, const SkRect& box, bool lightPage) const {
  const SkMatrix t = fit(box);
  const float u = 10;  // the shapes are 4000 high, the light is thought for 400
  c->save();
  c->concat(t);
  const SkRect all = fAll.getBounds();
  {  // it stands on the page
    SkAutoCanvasRestore back(c, true);
    c->translate(0, 9 * u);
    c->drawPath(fAll, soft(solid(thin(SK_ColorBLACK, lightPage ? 0.28f : 0.55f)), 13 * u));
  }
  const bool white = SkColorGetR(fLook[0]) > 150;
  for (const Part& q : fParts) {
    const SkRect b = q.path.getBounds();
    if (q.role == 'H') continue;
    if (q.role == 'L') { c->drawPath(q.path, pen(thin(SK_ColorBLACK, white ? 0.22f : 0.5f), 1.4f * u)); continue; }
    SkColor col = q.role == 'P' ? fLook[1] : q.role == 'S' ? fLook[2] : q.role == 'A' ? fLook[3] : fLook[0];
    if (q.role == 'T') col = lit(fLook[0], white ? -0.55f : -0.5f);
    if (q.role == 'G') col = lit(fLook[0], white ? -0.12f : -0.22f);
    SkAutoCanvasRestore back(c, true);
    if (q.role == 'W') {  // the wheel: a cylinder with ribs
      if (b.width() * b.height() < 60000) continue;
      const SkColor w = lit(fLook[3], -0.25f);
      const SkColor cs[] = {(lit(w, -0.75f)), (lit(w, -0.2f)), (lit(w, 0.18f)), (lit(w, -0.25f)), (lit(w, -0.8f))};
      const float at[] = {0, 0.28f, 0.44f, 0.68f, 1};
      const SkPoint pt[] = {{0, b.top()}, {0, b.bottom()}};
      SkPaint p = solid(SK_ColorBLACK);
      p.setShader(SkGradientShader::MakeLinear(pt, cs, at, (int)std::size(cs), SkTileMode::kClamp));
      c->drawPath(q.path, p);
      c->clipPath(q.path, true);
      const int ribs = 13;
      for (int i = 1; i < ribs; ++i) {  // closer together where the wheel turns away
        const float y = b.centerY() - std::cos((float)i / ribs * 3.14159f) * b.height() / 2;
        c->drawLine(b.left(), y, b.right(), y, pen(thin(SK_ColorBLACK, 0.42f), 1.5f * u * std::sin((float)i / ribs * 3.14159f)));
      }
      c->drawPath(q.path, pen(thin(SK_ColorBLACK, 0.6f), 1.6f * u));
      continue;
    }
    if (q.role == 'O') {  // a ball
      const SkColor cs[] = {(lit(fLook[3], 0.62f)), (lit(fLook[3], 0.08f)), (fLook[3]), (lit(fLook[3], -0.72f))};
      const float at[] = {0, 0.22f, 0.5f, 1};
      SkPaint p = solid(SK_ColorBLACK);
      p.setShader(SkGradientShader::MakeRadial({b.left() + b.width() * 0.36f, b.top() + b.height() * 0.3f}, b.width() * 0.72f, cs, at, (int)std::size(cs), SkTileMode::kClamp));
      c->drawPath(q.path, p);
      continue;
    }
    const float top = std::min(b.top(), all.top() + all.height() * 0.1f), low = std::max(b.bottom(), all.bottom() - all.height() * 0.3f);
    const bool small = q.role == 'S' || q.role == 'A';
    const SkPoint pt[] = {{0, small ? b.top() : top}, {0, small ? b.bottom() : low}};
    const SkColor cs[] = {(lit(col, small ? 0.16f : 0.1f)), (col), (lit(col, small ? -0.22f : -0.16f))};
    const float at[] = {0, 0.45f, 1};
    SkPaint p = solid(SK_ColorBLACK);
    p.setShader(SkGradientShader::MakeLinear(pt, cs, at, (int)std::size(cs), SkTileMode::kClamp));
    c->drawPath(q.path, p);
    if (q.role == 'T' || q.role == 'A') continue;
    c->clipPath(q.path, true);
    c->drawPath(q.path, soft(pen(thin(SK_ColorBLACK, white ? 0.2f : 0.45f), 5 * u), 2.4f * u));
    {  // the edge that faces the light
      SkAutoCanvasRestore b2(c, true);
      c->translate(0.8f * u, 1.7f * u);
      c->drawPath(q.path, soft(pen(thin(SK_ColorWHITE, white ? 0.75f : 0.2f), 1.7f * u), 0.55f * u));
    }
    c->drawPath(q.path, pen(thin(SK_ColorBLACK, white ? 0.3f : 0.62f), 1.7f * u));
  }
  {  // the roundness of the whole: it falls away to the sides and shines above on the left
    SkAutoCanvasRestore back(c, true);
    c->clipPath(fAll, true);
    c->drawPath(fAll, soft(pen(thin(SK_ColorBLACK, white ? 0.2f : 0.5f), 34 * u), 16 * u));
    const SkColor cs[] = {(thin(SK_ColorWHITE, white ? 0.5f : 0.17f)), (thin(SK_ColorWHITE, 0))};
    SkPaint p = solid(SK_ColorBLACK);
    const float r = std::min(all.width(), all.height());
    p.setShader(SkGradientShader::MakeRadial({all.centerX() - r * 0.12f, all.top() + all.height() * 0.34f}, r * 0.52f, cs, nullptr, (int)std::size(cs), SkTileMode::kClamp));
    c->drawRect(all, p);
  }
  if (!lightPage) c->drawPath(fAll, pen(thin(SK_ColorWHITE, 0.13f), 1.5f * u));
  c->restore();
}

void Picture::light(SkCanvas* c, const SkRect& box, int button, SkColor col, float a) const {
  c->save();
  c->concat(fit(box));
  for (const Part& q : fParts)
    if (q.button == button && q.role != 'L') {
      c->drawPath(q.path, solid(thin(col, a)));
      c->drawPath(q.path, pen(thin(col, std::min(1.f, a * 2.4f)), 16));
    }
  c->restore();
}

int Picture::at(const SkRect& box, SkPoint p) const {
  const SkMatrix t = fit(box);
  const SkPoint q = t.invert().value_or(SkMatrix::I()).mapPoint(p);
  for (size_t i = fParts.size(); i-- > 0;)
    if (fParts[i].button >= 0 && fParts[i].path.contains(q.x(), q.y())) return fParts[i].button;
  int best = -1;  // the thin ones on the side are hard to hit
  float d = 7 / std::max(t.getScaleX(), 1e-4f);
  for (const Part& k : fParts) {
    if (k.button < 0) continue;
    const SkRect b = k.path.getBounds();
    const float dx = std::max({b.left() - q.x(), 0.f, q.x() - b.right()}), dy = std::max({b.top() - q.y(), 0.f, q.y() - b.bottom()});
    if (const float e = std::hypot(dx, dy); e < d && !fAll.contains(q.x(), q.y())) best = k.button, d = e;
  }
  return best;
}

SkPoint Picture::spot(const SkRect& box, int button) const {
  const Part* big = nullptr;
  for (const Part& q : fParts)
    if (q.button == button && q.role != 'L')
      if (!big || q.path.getBounds().width() * q.path.getBounds().height() > big->path.getBounds().width() * big->path.getBounds().height()) big = &q;
  if (!big) return {box.centerX(), box.centerY()};
  const SkRect b = big->path.getBounds();
  SkPoint p{b.centerX(), b.centerY()};
  auto on = [&](SkPoint q) {  // nothing else lies over it there
    for (size_t i = fParts.size(); i-- > 0;)
      if (fParts[i].button >= 0 && fParts[i].path.contains(q.x(), q.y())) return fParts[i].button == button;
    return false;
  };
  if (!on(p)) {  // a bent one, or one with a smaller button in its middle: the nearest point that is its own
    float best = 1e9f;
    const SkPoint mid = p;
    for (int i = 1; i < 32; ++i)
      for (int k = 1; k < 32; ++k)
        if (const SkPoint q{b.left() + b.width() * (float)i / 32, b.top() + b.height() * (float)k / 32}; on(q))
          if (const float d = SkPoint::Distance(q, mid); d < best) best = d, p = q;
  }
  return fit(box).mapPoint(p);
}

}  // namespace fn::mice
