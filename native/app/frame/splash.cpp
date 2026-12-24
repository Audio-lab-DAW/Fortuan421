// Fortuan Native (task SPN): see splash.h.
#include "frame/splash.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include "core/ui/anim.h"
#include "core/ui/resources.h"
#include "core/safe_text.h"
#include "frame/wall.h"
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

// the start-up splash: the whole window, the splash card in the middle
class SplashView : public View {
 public:
  SplashView(std::function<bool()> step, std::function<void()> done) : fStep(std::move(step)), fDone(std::move(done)) { movable = false; wholeWindow = true; }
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
    bg.setColor(SkColorSetARGB((U8CPU)std::lround(255 * (1 - k)), 5, 3, 2));
    c->drawRect(b, bg);
    const float cw = std::round(std::max(40.f, std::min({kCardW, b.width() * 0.8f, b.height() * 0.82f * kCardW / kCardH})));
    const float ch = std::round(cw * kCardH / kCardW);
    const SkRect card = SkRect::MakeXYWH(std::round(b.centerX() - cw / 2), std::round(b.centerY() - ch / 2), cw, ch);
    c->save();
    if (k > 0) {  // dive into the cartouche: grows to 1.22x while it fades
      const float s = 1 + 0.22f * k, cy = card.top() + cw / Wall::kAspect / 2;
      c->translate(card.centerX(), cy);
      c->scale(s, s);
      c->translate(-card.centerX(), -cy);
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
      animate();  // every frame: one step of the loading, and the light moves
    } else if (fPhase == Staying) {
      startOut(now);
    }
  }
  bool tick(double now) override {
    // a frame that came late (a step that took long) does not make the light jump
    const double dt = std::clamp(now - fLast, 0.0, 0.05);
    fLast = now;
    moveLight(dt, now);
    invalidate();
    if (fPhase == Loading) {
      if (!fStep || fStep()) {  // loaded: it stays a second
        fPhase = Staying;
        fLoaded = window() ? window()->now() : now;
        fAwakeThen = fAwake;
        wakeAt(fLoaded + kHold);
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
  static constexpr float kCardW = 960, kCardH = 612;  // at most: the wall's pictures are 1920 wide, one to one on a retina screen
  static constexpr double kHold = 1.0;    // it stays this long once everything is loaded (Ilja, 23 Dec 2026)
  static constexpr double kWaking = 2.6;  // seconds the cartouche takes to wake while the loading runs (the clip's pace)
  static constexpr double kHurry = 0.75;  // loaded sooner: it is fully awake this long after, so it is always seen lit

  // the clip's light (Ilja's pick M1): the torch flickers, the cartouche wakes, its light runs through the signs, then it breathes
  void moveLight(double dt, double now) {
    if (Tween::instant) {
      fAwake = 1;
      return;
    }
    fTime += dt;
    if (fPhase == Loading) fAwake = std::min(1.0, fAwake + dt / kWaking);
    else if (fPhase >= Staying) fAwake = fAwakeThen + (1 - fAwakeThen) * std::clamp((now - fLoaded) / kHurry, 0.0, 1.0);
    for (fFlickAt += dt * 24; fFlickAt >= 1; fFlickAt -= 1) {  // 24 new values a second, evened out
      float n = -6;
      for (int i = 0; i < 12; ++i) n += (float)((fSeed = fSeed * 1664525u + 1013904223u) >> 8) / 16777216.f;
      fFlick[0] = fFlick[1];
      fFlick[1] = fFlick[1] * 0.7f + 0.3f * (1 + n * 0.1f);
    }
  }
  WallLight light() const {
    WallLight l;
    const float a = (float)fAwake, up = a * a * (3 - 2 * a);
    l.torch = fFlick[0] + (fFlick[1] - fFlick[0]) * (float)fFlickAt;
    l.glow = 0.08f + 0.92f * up * (1 + (Tween::instant ? 0.f : 0.06f * (float)std::sin(fTime * 2.2)));
    l.reach = up;
    l.time = (float)fTime;
    return l;
  }
  // the wall, and under it a dark band with the name, the version and what is going on. Measures in points of the
  // 960 wide card. The wall has the logo already, so the band has the name alone.
  void drawCard(SkCanvas* c, const SkRect& card, const Ctx& x, const char* status) {
    const float u = card.width() / kCardW, L = card.left(), R = card.right();
    const float foot = std::round(card.top() + card.width() / Wall::kAspect);
    const SkColor sand = SkColorSetRGB(0xf0, 0xd9, 0xb4);
    fWall.draw(c, SkRect::MakeLTRB(L, card.top(), R, foot), light());
    SkPaint p;
    p.setColor(SkColorSetRGB(20, 12, 7));
    c->drawRect(SkRect::MakeLTRB(L, foot, R, card.bottom()), p);
    p.setColor(SkColorSetRGB(0xe6, 0xa7, 0x30));
    c->drawRect(SkRect::MakeXYWH(L, foot, card.width(), 1), p);
    const float base = foot + 46 * u;
    const SkFont name = x.text.inter(700, 30 * u);
    drawLine(c, name, "Fortuan", L + 28 * u, base, -0.4f * u, SK_ColorWHITE, 0);
    const float nw = name.measureText("Fortuan", 7, SkTextEncoding::kUTF8);
    drawLine(c, x.text.inter(400, 15 * u), gVersionLine, L + 28 * u + nw + 14 * u, base, 0.6f * u, SkColorSetA(sand, 225), 0);
    drawLine(c, x.text.inter(400, 13 * u), status, R - 28 * u, base, 0.2f * u, SkColorSetA(sand, 170), 1);
  }
  void startOut(double now) {
    if (fPhase != Staying) return;
    fPhase = Going;
    fOut.start(0, 1, now, 0.8);
    invalidate();
    animate();
  }
  std::function<bool()> fStep;
  std::function<void()> fDone;
  Wall fWall;
  Tween fOut;
  Phase fPhase = Shown;
  bool fWaiting = false;
  double fLast = 0;                       // frame clock of the last tick
  double fTime = 0;                       // seconds of light so far
  double fAwake = 0;                      // 0 the cartouche sleeps, 1 fully awake
  double fAwakeThen = 0, fLoaded = 0;     // how far it was when the loading was done, and when that was
  float fFlick[2] = {1, 1};               // the torch: the last value and the next one
  double fFlickAt = 0;                    // how far between the two
  uint32_t fSeed = 1;
};

}  // namespace

View* openSplash(Window& w, std::function<bool()> step, std::function<void()> done) {
  auto v = std::make_unique<SplashView>(std::move(step), std::move(done));
  SkSize s = w.size();
  v->width(std::max(1.f, s.width())).height(std::max(1.f, s.height()));
  return w.openLayer(std::move(v), {0, 0}, true);
}

}  // namespace fn::frame
