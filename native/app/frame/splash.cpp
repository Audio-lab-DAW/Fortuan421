// Fortuan Native (task SPN): see splash.h.
#include "frame/splash.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/resources.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "include/core/SkRRect.h"
#include "include/core/SkTextBlob.h"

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
// splash: 1920 x 2044 (tools/edits/spn/splash-source.png); About: 2816 x 1408 (about-source.png)
const Spec kSpecs[2] = {
    {"art/splash.jpg", 1920, 2044,
     {170, -3.5f, 968, 1438, SkColorSetRGB(255, 255, 255), 700, 0},
     {91, 0, 967.6f, 1589, SkColorSetRGB(0x8c, 0xd6, 0xdc), 400, 163.6f},
     {81, 10.2f, 961.5f, 1703, SkColorSetRGB(0x8e, 0xb4, 0xc0), 400, 0}},
    {"art/about.jpg", 2816, 1408,
     {116.9f, 2.2f, 2117.5f, 991, SkColorSetRGB(255, 255, 255), 700, 0},
     {61.9f, 0, 2117, 1095, SkColorSetRGB(0x92, 0xd9, 0xe9), 400, 120},
     {56.4f, 8.87f, 2112.5f, 1174, SkColorSetRGB(0x90, 0xcd, 0xdf), 400, 0}},
};

std::string gVersionLine = "Axolotl";

sk_sp<SkImage> image(Art a) {
  static sk_sp<SkImage> cache[2];
  static bool tried[2] = {false, false};
  int i = a == Art::About ? 1 : 0;
  if (!tried[i]) {  // decoded once, the first time it is drawn
    tried[i] = true;
    if (const res::Blob* b = res::find(kSpecs[i].res)) {
      SkCodec::Result r;
      if (auto codec = SkJpegDecoder::Decode(SkData::MakeWithoutCopy(b->data, b->size), &r))
        cache[i] = std::get<0>(codec->getImage());
    }
  }
  return cache[i];
}

// draws utf8 with its glyph box centred on cx (letter spacing ls between characters)
void drawLine(SkCanvas* c, const SkFont& f, const std::string& s, float cx, float base, float ls, SkColor col) {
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
  c->drawTextBlob(bld.make(), cx - total / 2, base, p);
}

}  // namespace

void setArtVersion(const std::string& version, const std::string& release) {
  gVersionLine = (version.empty() ? std::string() : "v" + version + " · ") + (release.empty() ? std::string("Axolotl") : release);
}
const std::string& artVersionLine() { return gVersionLine; }

bool drawArt(SkCanvas* c, const SkRect& dst, Art art, const TextKit& text, bool title, float ax, float ay) {
  const Spec& sp = kSpecs[art == Art::About ? 1 : 0];
  c->save();
  c->clipRect(dst, true);
  const float s = std::max(dst.width() / sp.W, dst.height() / sp.H);  // cover
  const float x0 = dst.left() + (dst.width() - sp.W * s) * ax, y0 = dst.top() + (dst.height() - sp.H * s) * ay;
  sk_sp<SkImage> img = image(art);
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
  const Spec& sp = kSpecs[art == Art::About ? 1 : 0];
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

bool ArtView::pointer(const PointerEvent& e, SkPoint p) {
  if (!onClick || e.button != 0) return false;
  if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) onClick();
  return e.kind == PointerEvent::Down || e.kind == PointerEvent::Up;
}

bool ArtView::key(const KeyEvent& e) {
  if (!onClick || e.key != Key::Enter) return false;
  onClick();
  return true;
}

void ArtView::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  if (b.isEmpty()) return;
  c->save();
  if (fR > 0) c->clipRRect(SkRRect::MakeRectXY(b, fR, fR), true);
  drawArt(c, b, fArt, x.text, true, fAx, fAy);
  c->restore();
}

namespace {

// the start-up splash: the whole window, the splash card in the middle (600 x 640 at most, like the page's splash window)
class SplashView : public View {
 public:
  SplashView(std::function<void()> work, std::function<void()> done) : fWork(std::move(work)), fDone(std::move(done)) { movable = false; }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkSize ws = window() ? window()->size() : SkSize{0, 0};
    if (ws.width() > 0 && (std::fabs(ws.width() - bounds().width()) > 0.5f || std::fabs(ws.height() - bounds().height()) > 0.5f)) {
      width(ws.width()).height(ws.height());  // follows the window
      relayout();
    }
    if (fPhase == 0 && !fWaiting) {  // first frame on screen: the start-up work runs on the next one
      fWaiting = true;
      fT0 = x.now;
      wakeAt(x.now + 0.03);
    }
    const SkRect b = bounds();
    const float k = fPhase >= 2 ? fOut.at(x.now) : 0.f;
    SkPaint bg;
    bg.setColor(SkColorSetARGB((U8CPU)std::lround(255 * (1 - k)), 3, 5, 7));
    c->drawRect(b, bg);
    const float cw = std::max(40.f, std::min({600.f, b.width() * 0.8f, b.height() * 0.82f * 1200.f / 1279.f}));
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
    drawArt(c, card, Art::Splash, x.text, true);
    const char* st = fPhase >= 2 ? "Ready" : "Starting Fortuan…";
    const float u = cw / 100;
    SkFont f = x.text.inter(400, 1.9f * u);
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(SkColorSetARGB(140, 190, 215, 218));
    float w = f.measureText(st, std::strlen(st), SkTextEncoding::kUTF8);
    c->drawSimpleText(st, std::strlen(st), SkTextEncoding::kUTF8, card.centerX() - w / 2, card.bottom() - 3.4f * u - 0.45f * u, f, p);
    if (k > 0) c->restore();
    c->restore();
  }
  void wake(double now) override {
    if (fPhase == 0) {
      fPhase = 1;
      if (fWork) fWork();
      const double t = window() ? window()->now() : now;
      wakeAt(std::max(fT0 + kHold, t + 0.25));
    } else if (fPhase == 1) {
      startOut(now);
    }
  }
  bool tick(double now) override {
    invalidate();
    if (fOut.running(now)) return true;
    fPhase = 3;
    auto done = std::move(fDone);
    if (window()) window()->closeLayer(this);
    if (done) done();
    return false;
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && fPhase == 1) startOut(now());
    return true;
  }
  bool key(const KeyEvent& e) override {
    if (fPhase == 1) startOut(now());
    return true;
  }
  bool ownsSpace() const override { return true; }  // any key ends it
  std::string describe() const override { return "Splash"; }

 private:
  static constexpr double kHold = 1.4;  // shown at least this long
  void startOut(double now) {
    if (fPhase != 1) return;
    fPhase = 2;
    fOut.start(0, 1, now, 0.8);
    invalidate();
    animate();
  }
  std::function<void()> fWork, fDone;
  Tween fOut;
  int fPhase = 0;
  bool fWaiting = false;
  double fT0 = 0;
};

}  // namespace

View* openSplash(Window& w, std::function<void()> work, std::function<void()> done) {
  auto v = std::make_unique<SplashView>(std::move(work), std::move(done));
  SkSize s = w.size();
  v->width(std::max(1.f, s.width())).height(std::max(1.f, s.height()));
  return w.openLayer(std::move(v), {0, 0}, true);
}

}  // namespace fn::frame
