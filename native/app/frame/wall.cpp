// Fortuan Native: see wall.h.
#include "frame/wall.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "core/ui/resources.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkM44.h"
#include "include/core/SkPaint.h"
#include "include/core/SkShader.h"
#include "include/effects/SkRuntimeEffect.h"

namespace fn::frame {
namespace {

// the cartouche of the wall (pill and end line), in parts of the wall's width: its light runs outwards from this oval
constexpr float kLogoW = 373.f / 1280.f;

const char* kWallSkSL = R"(
uniform shader torchPic;
uniform shader lampPic;
uniform shader signPic;
uniform float2 mid;      // the cartouche's middle, in the picture's pixels
uniform float2 oval;     // half its width and height
uniform float torch;
uniform float glow;
uniform float fall;      // how fast the signs' light falls off with the distance, against the baked one
float3 dark(half4 c) { return max(1.0 - pow(float3(c.rgb), float3(2.2)), float3(0.0001)); }
half4 main(float2 p) {
  float d = length((p - mid) / oval);
  float signs = glow * exp(-max(d - 0.9, 0.0) * fall);
  float3 k = pow(dark(torchPic.eval(p)), float3(torch))
           * pow(dark(lampPic.eval(p)), float3(2.0 * glow))   // baked at half its light, so its brightest parts keep their steps
           * pow(dark(signPic.eval(p)), float3(signs));
  return half4(half3(pow(1.0 - k, float3(1.0 / 2.2))), 1.0);
}
)";

SkRuntimeEffect* wallEffect() {
  static sk_sp<SkRuntimeEffect> e = [] {
    auto r = SkRuntimeEffect::MakeForShader(SkString(kWallSkSL));
    if (!r.effect) std::fprintf(stderr, "wall shader: %s\n", r.errorText.c_str());
    return r.effect;
  }();
  return e.get();
}

sk_sp<SkImage> decode(const char* name) {
  const res::Blob* b = res::find(name);
  if (!b) return nullptr;
  SkCodec::Result r;
  auto codec = SkJpegDecoder::Decode(SkData::MakeWithoutCopy(b->data, b->size), &r);
  return codec ? std::get<0>(codec->getImage()) : nullptr;
}

float part(uint32_t& s) {  // 0..1, always the same row of numbers
  s = s * 1664525u + 1013904223u;
  return (float)(s >> 8) / 16777216.f;
}

// dust in the air: 120 specks drifting slowly upwards, seen where the torch or the cartouche lights them
void drawDust(SkCanvas* c, const SkRect& dst, const WallLight& l) {
  uint32_t s = 16;
  SkPaint p;
  p.setAntiAlias(true);
  p.setBlendMode(SkBlendMode::kPlus);
  auto turn = [](float v) { return v - std::floor(v); };
  for (int i = 0; i < 120; ++i) {
    const float mx = part(s), my = part(s), size = 0.6f + part(s) * 2.2f, bright = part(s), ph = part(s) * 6.283f;
    const float x = turn(mx + 0.01f * std::sin(l.time * 0.7f + ph) + l.time * 0.004f * (bright - 0.3f));
    const float y = turn(my - l.time * 0.006f * (0.5f + bright) + 0.008f * std::cos(l.time * 0.5f + ph));
    const float dx = (x - 0.5f) / (kLogoW * 0.5f), dy = (y - 0.5f) / (kLogoW * 0.27f * Wall::kAspect);
    const float lit = 0.5f * l.torch * std::exp(-x * 2.2f) + 0.45f * l.glow * std::exp(-0.7f * std::max(0.f, std::sqrt(dx * dx + dy * dy) - 0.9f));
    p.setColor4f({1, 0.88f, 0.66f, std::min(1.f, (0.24f + 0.74f * bright) * lit)});
    c->drawCircle(dst.left() + x * dst.width(), dst.top() + y * dst.height(), size * dst.width() / 2400, p);
  }
}

}  // namespace

Wall::Wall() {
  static const char* const names[3] = {"art/wall-torch.jpg", "art/wall-lamp.jpg", "art/wall-signs.jpg"};
  for (int i = 0; i < 3; ++i) {
#ifdef __EMSCRIPTEN__  // the browser preview has no second thread
    fPic[i] = decode(names[i]);
#else
    fReader[i] = std::thread([this, i] { fPic[i] = decode(names[i]); });
#endif
  }
}
Wall::~Wall() { wait(); }
void Wall::wait() {
  for (auto& t : fReader)
    if (t.joinable()) t.join();
}

bool Wall::draw(SkCanvas* c, const SkRect& dst, const WallLight& l) {
  wait();
  SkRuntimeEffect* fx = wallEffect();
  if (!fPic[0] || !fPic[1] || !fPic[2] || !fx) {
    SkPaint p;
    p.setColor(SkColorSetRGB(58, 36, 20));
    c->drawRect(dst, p);
    return false;
  }
  const float w = (float)fPic[0]->width(), h = (float)fPic[0]->height();
  const SkMatrix m = SkMatrix::RectToRect(SkRect::MakeWH(w, h), dst);
  const float px = m.getScaleX() * c->getTotalMatrix().getScaleX();  // screen pixels for one of the picture's
  const SkSamplingOptions how(SkFilterMode::kLinear, px < 0.75f ? SkMipmapMode::kLinear : SkMipmapMode::kNone);
  SkRuntimeShaderBuilder sb(sk_ref_sp(fx));
  const char* const child[3] = {"torchPic", "lampPic", "signPic"};
  for (int i = 0; i < 3; ++i) sb.child(child[i]) = fPic[i]->makeShader(SkTileMode::kClamp, SkTileMode::kClamp, how);
  sb.uniform("mid") = SkV2{w / 2, h / 2};
  sb.uniform("oval") = SkV2{w * kLogoW * 0.5f, w * kLogoW * 0.27f};
  sb.uniform("torch") = l.torch;
  sb.uniform("glow") = l.glow;
  // the signs were baked with their light reaching 0.81 ovals far; asleep it reaches 0.135
  sb.uniform("fall") = 1 / (0.135f + 0.675f * std::clamp(l.reach, 0.f, 1.f)) - 1 / 0.81f;
  SkPaint p;
  p.setShader(sb.makeShader(&m));
  c->drawRect(dst, p);
  drawDust(c, dst, l);
  return true;
}

}  // namespace fn::frame
