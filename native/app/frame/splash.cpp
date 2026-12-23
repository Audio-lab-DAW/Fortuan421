// Fortuan Native (task SPN): see splash.h.
#include "frame/splash.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/resources.h"
#include "arrange/fortuan_logo.h"
#include "core/safe_text.h"
#include "frame/axolotl.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "include/core/SkRRect.h"
#include "include/core/SkTextBlob.h"
#include "include/effects/SkGradientShader.h"

namespace fn::frame {
using namespace ui;

namespace {

// One title line, in pixels of Ilja's ORIGINAL picture (measured on it): size = font size, ls = letter spacing,
// cx = centre of the inked glyphs, base = baseline. cells > 0: the characters sit in cells that far apart (4 : 2 : 1).
struct Line {
  float size, ls, cx, base;
  SkColor color;
  int weight;
  float cells;
};
struct Spec {
  const char* res;
  float W, H;  // the original picture
  Line n, d, v;
};
// About: 2816 x 1408 (tools/edits/spn/about-source.png)
const Spec kAbout = {"art/about.jpg", 2816, 1408,
                     {116.9f, 2.2f, 2117.5f, 991, SkColorSetRGB(255, 255, 255), 700, 0},
                     {61.9f, 0, 2117, 1095, SkColorSetRGB(0x92, 0xd9, 0xe9), 400, 120},
                     {56.4f, 8.87f, 2112.5f, 1174, SkColorSetRGB(0x90, 0xcd, 0xdf), 400, 0}};

std::string gVersionLine = "Axolotl";

sk_sp<SkImage> image() {
  static sk_sp<SkImage> cache;
  static bool tried = false;
  if (!tried) {  // decoded once, the first time it is drawn
    tried = true;
    if (const res::Blob* b = res::find(kAbout.res)) {
      SkCodec::Result r;
      if (auto codec = SkJpegDecoder::Decode(SkData::MakeWithoutCopy(b->data, b->size), &r))
        cache = std::get<0>(codec->getImage());
    }
  }
  return cache;
}

// draws utf8 with its glyph box centred on cx (letter spacing ls between characters); anchor 0 = it starts at cx, 1 = it ends there
void drawLine(SkCanvas* c, const SkFont& f, const std::string& s, float cx, float base, float ls, SkColor col, float anchor = 0.5f) {
  size_t n = f.countText(s.data(), s.size(), SkTextEncoding::kUTF8);
  if (!n) return;
  std::vector<SkGlyphID> g(n);
  f.textToGlyphs(s.data(), s.size(), SkTextEncoding::kUTF8, {g.data(), n});
  std::vector<SkScalar> w(n);
  f.getWidths({g.data(), n}, {w.data(), n});
  float total = 0;
  for (size_t i = 0; i < n; ++i) total += w[i] + (i + 1 < n ? ls : 0);
  SkTextBlobBuilder bld;
  const auto& run = bld.allocRunPosH(f, (int)n, 0);
  float x = 0;
  for (size_t i = 0; i < n; ++i) {
    run.glyphs[i] = g[i];
    run.pos[i] = x;
    x += w[i] + ls;
  }
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  c->drawTextBlob(bld.make(), cx - total * anchor, base, p);
}

}  // namespace

void setArtVersion(const std::string& version, const std::string& release) {
  gVersionLine = (version.empty() ? std::string() : "v" + version + " · ") + (release.empty() ? std::string("Axolotl") : release);
}
const std::string& artVersionLine() { return gVersionLine; }

bool drawArt(SkCanvas* c, const SkRect& dst, Art art, const TextKit& text, bool title, float ax, float ay) {
  const Spec& sp = kAbout;
  c->save();
  c->clipRect(dst, true);
  const float s = std::max(dst.width() / sp.W, dst.height() / sp.H);  // cover
  const float x0 = dst.left() + (dst.width() - sp.W * s) * ax, y0 = dst.top() + (dst.height() - sp.H * s) * ay;
  sk_sp<SkImage> img = image();
  if (img) {
    c->drawImageRect(img, SkRect::MakeXYWH(x0, y0, sp.W * s, sp.H * s), SkSamplingOptions(SkCubicResampler::Mitchell()));
  } else {
    SkPaint p;
    p.setColor(SkColorSetRGB(4, 17, 26));
    c->drawRect(dst, p);
  }
  if (title) drawArtTitle(c, dst, art, text, ax, ay);
  c->restore();
  return img != nullptr;
}

void drawArtTitle(SkCanvas* c, const SkRect& dst, Art art, const TextKit& text, float ax, float ay) {
  const Spec& sp = kAbout;
  const float s = std::max(dst.width() / sp.W, dst.height() / sp.H);
  const float x0 = dst.left() + (dst.width() - sp.W * s) * ax, y0 = dst.top() + (dst.height() - sp.H * s) * ay;
  {
    const Line& n = sp.n;
    drawLine(c, text.inter(n.weight, n.size * s), "Fortuan", x0 + n.cx * s, y0 + n.base * s, n.ls * s, n.color);
    const Line& d = sp.d;
    const SkFont fd = text.inter(d.weight, d.size * s);
    const char* parts[5] = {"4", ":", "2", ":", "1"};
    for (int i = 0; i < 5; ++i) drawLine(c, fd, parts[i], x0 + (d.cx + (i - 2) * d.cells) * s, y0 + d.base * s, 0, d.color);
    const Line& v = sp.v;
    drawLine(c, text.inter(v.weight, v.size * s), gVersionLine, x0 + v.cx * s, y0 + v.base * s, v.ls * s, v.color);
  }
}

namespace {

// the start-up splash: the whole window, the splash card in the middle (480 x 512 at most; Ilja, 23 Dec 2026: smaller)
class SplashView : public View {
 public:
  SplashView(std::function<bool()> step, std::function<void()> done) : fStep(std::move(step)), fDone(std::move(done)) { movable = false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkSize ws = window() ? window()->size() : SkSize{0, 0};
    if (ws.width() > 0 && (std::fabs(ws.width() - bounds().width()) > 0.5f || std::fabs(ws.height() - bounds().height()) > 0.5f)) {
      width(ws.width()).height(ws.height());  // follows the window
      relayout();
    }
    if (fPhase == Shown && !fWaiting) {  // first frame on screen: the loading starts on the next one
      fWaiting = true;
      wakeAt(x.now + 0.03);
    }
    const SkRect b = bounds();
    const float k = fPhase >= Going ? fOut.at(x.now) : 0.f;
    SkPaint bg;
    bg.setColor(SkColorSetARGB((U8CPU)std::lround(255 * (1 - k)), 3, 5, 7));
    c->drawRect(b, bg);
    const float cw = std::max(40.f, std::min({480.f, b.width() * 0.8f, b.height() * 0.82f * 1200.f / 1279.f}));
    const float ch = cw * 1279.f / 1200.f;
    const SkRect card = SkRect::MakeXYWH(std::round(b.centerX() - cw / 2), std::round(b.centerY() - ch / 2), cw, ch);
    c->save();
    if (k > 0) {  // dive in: grows to 1.22x while it fades (the page's fade 2)
      const float s = 1 + 0.22f * k;
      c->translate(card.centerX(), card.centerY());
      c->scale(s, s);
      c->translate(-card.centerX(), -card.centerY());
      c->saveLayerAlphaf(nullptr, 1 - k);
    }
    c->clipRRect(SkRRect::MakeRectXY(card, 12, 12), true);
    drawCard(c, card, x, fPhase >= Staying ? "Ready" : "Starting Fortuan…");
    if (k > 0) c->restore();
    c->restore();
  }
  void wake(double now) override {
    if (fPhase == Shown) {
      fPhase = Loading;
      fLast = window() ? window()->now() : now;
      animate();  // every frame: one step of the loading, and the axolotl turns
    } else if (fPhase == Staying) {
      startOut(now);
    }
  }
  bool tick(double now) override {
    // the axolotl turns with the frames; a frame that came late (a step that took long) does not make it jump
    if (!Tween::instant) fTurn = (float)std::fmod(fTurn + std::min(now - fLast, 0.05) * 360 / kRound, 360.0);
    fLast = now;
    invalidate();
    if (fPhase == Loading) {
      if (!fStep || fStep()) {  // loaded: it stays a second
        fPhase = Staying;
        wakeAt((window() ? window()->now() : now) + kHold);
      }
      return true;
    }
    if (fPhase == Staying) return true;
    if (fPhase != Going) return false;
    if (fOut.running(now)) return true;
    fPhase = Gone;
    auto done = std::move(fDone);
    if (window()) window()->closeLayer(this);
    if (done) done();
    return false;
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && fPhase == Staying) startOut(now());
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (fPhase == Staying) startOut(now());
    return true;
  }
  bool ownsSpace() const override { return true; }  // any key ends it
  std::string describe() const override { return "Splash"; }

 private:
  enum Phase { Shown, Loading, Staying, Going, Gone };
  static constexpr double kHold = 1.0;   // it stays this long once everything is loaded (Ilja, 23 Dec 2026)
  static constexpr double kRound = 3.6;  // seconds for one turn of the axolotl
  // Ilja's splash (23 Dec 2026, design A): the white and gold wireframe axolotl turning on the logo's navy, under it a
  // darker band with the logo, "Fortuan" and the version at the lower left. Measures in pixels of the 1200 x 1279 design.
  void drawCard(SkCanvas* c, const SkRect& card, const Ctx& x, const char* status) const {
    const float u = card.width() / 1200, top = 860 * u, L = card.left(), T = card.top();
    const SkColor band = SkColorSetRGB(8, 10, 34), pale = SkColorSetRGB(0xcd, 0xd4, 0xfa);
    SkPaint p;
    p.setColor(band);
    c->drawRect(card, p);
    {
      const SkRect sky = SkRect::MakeXYWH(L, T, card.width(), top);
      const SkPoint v[2] = {{0, T}, {0, T + top}};
      const SkColor col[2] = {SkColorSetRGB(0x2c, 0x32, 0x84), SkColorSetRGB(0x0f, 0x13, 0x3d)};
      p.setShader(SkGradientShader::MakeLinear(v, col, nullptr, 2, SkTileMode::kClamp));
      c->drawRect(sky, p);
      const SkColor glow[5] = {SkColorSetARGB(128, 0x4a, 0x56, 0xc8), SkColorSetARGB(72, 0x4a, 0x56, 0xc8), SkColorSetARGB(32, 0x4a, 0x56, 0xc8), SkColorSetARGB(8, 0x4a, 0x56, 0xc8), SkColorSetARGB(0, 0x4a, 0x56, 0xc8)};
      p.setShader(SkGradientShader::MakeRadial({L + 624 * u, T + top / 2}, 840 * u, glow, nullptr, 5, SkTileMode::kClamp));
      c->drawRect(sky, p);
      p.setShader(nullptr);
      AxoLook k = axoWhiteGold();
      k.lw = 1.2f * u; k.gw = 1.6f * u; k.sil = 1.6f * u;   // fine lines, no heavy outline (Ilja, 23 Dec 2026)
      c->save();
      c->clipRect(sky);
      // its body sits a little under the middle of the sky (Ilja, 23 Dec 2026: lower, the tail may be cut off): over a
      // whole turn it reaches 1.31 units down from its centre, so the tail dips behind the gold line at some angles
      drawAxolotl(c, {L + 600 * u, T + 455 * u}, 365 * u, kAngle + fTurn, k, 10, 8);
      c->restore();
      p.setColor(SkColorSetRGB(0xe6, 0xa7, 0x30));
      c->drawRect(SkRect::MakeXYWH(L, T + top, card.width(), std::max(1.f, 4 * u)), p);
    }
    // the logo and the name are one mark (Ilja, 23 Dec 2026): the pill is as tall as the name's capitals and stands on
    // its baseline, the name follows right after the end line; the dots hang under the baseline
    const float base = T + top + 200 * u, lu = 118 * u * 0.727f / 390;  // Inter's capitals are 0.727 of its size; the pill is 390 tall
    LogoLook logo;
    logo.cut = band;
    logo.dots = true;
    logo.unit = lu;
    // in the logo's units: its leftmost dot is at 69.8, its middle at logo.mid, the pill's foot at 707, the picture's middle at 609.55
    const SkPoint mid{L + 88 * u + (logo.mid - 69.8f) * lu, base - (707 - 609.55f) * lu};
    drawFortuanLogo(c, SkRect::MakeLTRB(mid.fX - 1, mid.fY - 1, mid.fX + 1, mid.fY + 1), logo);
    drawLine(c, x.text.inter(700, 118 * u), "Fortuan", L + 88 * u + (867 - 69.8f) * lu + 30 * u, base, -1.5f * u, SK_ColorWHITE, 0);
    drawLine(c, x.text.inter(400, 36 * u), gVersionLine, L + 88 * u, T + top + 322 * u, 3.2f * u, SkColorSetA(pale, 214), 0);
    drawLine(c, x.text.inter(400, 23 * u), status, L + 1116 * u, T + top + 322 * u, 0.4f * u, SkColorSetA(pale, 140), 1);
  }
  static constexpr float kAngle = -38;   // the angle of the still picture Ilja picked
  void startOut(double now) {
    if (fPhase != Staying) return;
    fPhase = Going;
    fOut.start(0, 1, now, 0.8);
    invalidate();
    animate();
  }
  std::function<bool()> fStep;
  std::function<void()> fDone;
  Tween fOut;
  Phase fPhase = Shown;
  bool fWaiting = false;
  float fTurn = 0;     // degrees turned since the first frame
  double fLast = 0;    // frame clock of the last tick
};

}  // namespace

View* openSplash(Window& w, std::function<bool()> step, std::function<void()> done) {
  auto v = std::make_unique<SplashView>(std::move(step), std::move(done));
  SkSize s = w.size();
  v->width(std::max(1.f, s.width())).height(std::max(1.f, s.height()));
  return w.openLayer(std::move(v), {0, 0}, true);
}

}  // namespace fn::frame
