#include "frame/settings_look.h"

#include <algorithm>
#include <cmath>
#include <map>

#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/utils/SkParsePath.h"

namespace fn::frame {
using namespace ui;
namespace {

SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}

void box(SkCanvas* c, float x, float y, float w, float h, SkColor col, float r = 1.5f) {
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(x, y, w, h), r, r), fillOf(col));
}

const SkPath* iconOf(const std::string& tab) {  // 16 x 16
  static const std::map<std::string, SkPath> m = [] {
    std::map<std::string, SkPath> r;
    auto add = [&r](const char* id, const char* d) { r[id] = SkParsePath::FromSVGString(d).value_or(SkPath()); };
    add("general", "M2.5 4.5H9M13 4.5H13.5M2.5 11.5H3M7 11.5H13.5M9 4.5a2 2 0 1 0 4 0a2 2 0 1 0 -4 0M3 11.5a2 2 0 1 0 4 0a2 2 0 1 0 -4 0");
    add("look", "M8 2a6 6 0 1 0 0 12a1.6 1.6 0 0 0 1.2 -2.7a1.5 1.5 0 0 1 1.1 -2.5H12a2 2 0 0 0 2 -2C14 4 11.3 2 8 2M5 7.5h.01M7 4.8h.01M10.3 5.2h.01");
    add("layout", "M2.5 2.5H13.5V13.5H2.5ZM2.5 9.5H13.5M6 2.5V9.5");
    add("audio", "M2.5 6V10H5L8.5 13V3L5 6ZM11 5.8a3 3 0 0 1 0 4.4M12.8 4a5.6 5.6 0 0 1 0 8");
    add("midi", "M2.5 3H13.5V13H2.5ZM6.2 3V9M9.8 3V9M5.2 3V8.5H7.2V3M8.8 3V8.5H10.8V3");
    add("mixer", "M4 2.5V13.5M8 2.5V13.5M12 2.5V13.5M2.6 9.5H5.4M6.6 5H9.4M10.6 11H13.4");
    add("arrange", "M2.5 3H8V5.6H2.5ZM6 6.8H13.5V9.4H6ZM3.5 10.6H10V13.2H3.5Z");
    add("project", "M2.5 12.5V4H6.5L8 5.8H13.5V12.5Z");
    add("export", "M8 9.5V2.5M5 5.2L8 2.3L11 5.2M3 9V13.5H13V9");
    add("performance", "M2.5 12a6 6 0 1 1 11 0M8 10.5L11 6.2M7 11.2a1 1 0 1 0 2 0a1 1 0 1 0 -2 0");
    add("developer", "M5.5 4.5L2 8L5.5 11.5M10.5 4.5L14 8L10.5 11.5M9 3L7 13");
    return r;
  }();
  auto it = m.find(tab);
  return it == m.end() ? nullptr : &it->second;
}

// ---- a small arrangement in the colours of the chosen theme

class LookPreview : public View {
 public:
  LookPreview() { height(112); clips = true; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(b, t.radiusL, t.radiusL), true);
    c->drawRect(b, fillOf(t.bg));
    box(c, 0, 0, b.width(), 18, t.chrome, 0);
    box(c, 8, 5, 34, 8, mix(t.btnTop, t.btnBot, 0.6f), 2);
    box(c, 46, 5, 34, 8, t.accentFill, 2);
    box(c, 84, 5, 34, 8, mix(t.btnTop, t.btnBot, 0.6f), 2);
    const float head = std::min(110.f, b.width() * 0.26f), rowH = 24;
    static const SkColor cols[3] = {0xff4f8dff, 0xffff9d3c, 0xff35c48d};
    static const float clipAt[3][4] = {{0.02f, 0.40f, 0.44f, 0.96f}, {0.12f, 0.52f, 0.62f, 0.80f}, {0.02f, 0.25f, 0.30f, 0.74f}};
    const float w = b.width() - head - 8;
    for (int i = 0; i < 3; ++i) {
      const float y = 22 + i * (rowH + 3);
      box(c, 0, y, head, rowH, t.panel, 0);
      box(c, 0, y, 4, rowH, cols[i], 0);
      box(c, 12, y + 6, head * 0.42f, 4, t.ink, 2);
      box(c, 12, y + 14, head * 0.28f, 3, t.mut, 1.5f);
      box(c, head - 26, y + 7, 9, 9, mix(t.btnTop, t.btnBot, 0.6f), 2);
      box(c, head - 14, y + 7, 9, 9, i == 1 ? t.accentFill : mix(t.btnTop, t.btnBot, 0.6f), 2);
      for (int k = 0; k < 4; k += 2) {
        const float l = head + 4 + w * clipAt[i][k], r = head + 4 + w * clipAt[i][k + 1];
        box(c, l, y, r - l, rowH, mix(cols[i], t.bg, 0.55f), 3);
        box(c, l, y, r - l, 6, cols[i], 2);
        for (float q = l + 6; q < r - 8; q += 9) {
          const float hh = 3 + 9 * std::fabs(std::sin(q * 0.31f + i));
          box(c, q, y + 15 - hh / 2, 2, hh, mix(0xffffffff, cols[i], 0.6f), 1);
        }
      }
    }
    c->drawRect(SkRect::MakeXYWH(head + 4 + w * 0.36f, 18, 1.5f, b.height()), fillOf(t.ink));
    c->restore();
  }
  std::string describe() const override { return "Look preview"; }
};

// ---- one channel and the Master, with the parts the rows below switch on and off

class MixerPreview : public View {
 public:
  explicit MixerPreview(Prefs& p) : fP(p) {
    height(150);
    fObs = p.observe([this](const std::string& id) { if (id.rfind("mixer.", 0) == 0) invalidate(); });
  }
  ~MixerPreview() override { fP.unobserve(fObs); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    box(c, 0, 0, b.width(), b.height(), t.bg, t.radiusL);
    const bool compact = fP.flag("mixer.compact");
    const float wide = (compact ? 64.f : (float)fP.number("mixer.stripPx")) * 0.8f, master = (float)fP.number("mixer.masterPx") * 0.8f;
    static const SkColor cols[4] = {0xff4f8dff, 0xffff9d3c, 0xff35c48d, 0xffc56bff};
    c->save();
    c->clipRect(b);
    float at = 8;
    for (int i = 0; at + wide < b.width() - master - 14; ++i, at += wide + 4) strip(c, t, at, wide, cols[i % 4], i, false);
    strip(c, t, b.width() - master - 8, master, t.accent, 0, true);
    c->restore();
  }
  std::string describe() const override { return "Mixer preview"; }

 private:
  void strip(SkCanvas* c, const Theme& t, float x, float w, SkColor col, int i, bool master) const {
    const float top = 8, bottom = bounds().height() - 8;
    const SkColor btn = mix(t.btnTop, t.btnBot, 0.6f);
    box(c, x, top, w, bottom - top, t.strip, 3);
    box(c, x, top, w, 3, col, 1.5f);
    float y = top + 7, l = x + 5, in = w - 10;
    if (!master && fP.flag("mixer.channelNumber")) { box(c, l, y, 6, 5, t.mut, 1); box(c, l + 9, y, std::max(4.f, in - 16), 5, t.ink, 2); }
    else box(c, l, y, in * 0.7f, 5, t.ink, 2);
    y += 10;
    if (master && fP.flag("mixer.masterLoudness")) { box(c, l, y, in, 13, t.display, 2); box(c, l + 3, y + 4, in * 0.4f, 5, t.unit, 1); y += 17; }
    if (!master && fP.flag("mixer.showFx")) { box(c, l, y, in, 6, btn, 1.5f); box(c, l, y + 8, in, 6, btn, 1.5f); y += 17; }
    if (!master && fP.flag("mixer.showSends")) { box(c, l, y, in, 3, t.line); box(c, l, y, in * (0.35f + 0.12f * (i % 4)), 3, t.accent); y += 7; }
    if (!master && fP.flag("mixer.showOut")) { box(c, l, y, in, 6, t.display, 1.5f); y += 9; }
    const int pic = std::atoi(fP.text("mixer.picture").c_str());
    if (!master && pic > 0) {
      box(c, l, y, in, 18, t.display, 2);
      for (float q = 0; q < in - 5; q += 3) {
        const float v = std::fabs(std::sin(q * 0.35f + i * 1.3f));
        if (pic == 2) box(c, l + 2 + q, y + 9 - 6 * v, 1.5f, 12 * v + 1, col, 0.7f);
        else if (pic == 4) box(c, l + 2 + q, y + 3, 2.5f, 12, withAlpha(col, 0.15f + 0.7f * v), 0);
        else box(c, l + in / 2 + (q - in / 2) * 0.5f * v, y + 3 + std::fmod(q * 5, 12.f), 1.5f, 1.5f, col, 0.7f);
      }
      y += 21;
    }
    float end = bottom - 5;
    if (fP.flag("mixer.showButtons")) { box(c, l, end - 8, in / 2 - 1.5f, 8, btn, 2); box(c, l + in / 2 + 1.5f, end - 8, in / 2 - 1.5f, 8, i == 1 ? t.accentFill : btn, 2); end -= 12; }
    if (!master && fP.flag("mixer.showPan")) { box(c, l, end - 4, in, 3, t.line); box(c, l + in * (0.4f + 0.1f * (i % 3)), end - 6, 2, 7, t.ink, 1); end -= 10; }
    if (end - y < 12) return;
    const float mid = x + w / 2, h = end - y;
    const bool wells = fP.flag("mixer.levelWells");
    const float mw = wells ? std::min(9.f, in * 0.18f) : 3.5f;
    for (int k = 0; k < 2; ++k) {  // the meters
      const float mx = wells ? mid - mw - 1 + k * (mw + 2) : mid + 7 + k * (mw + 1.5f), v = 0.55f + 0.1f * ((i * 2 + k) % 4);
      box(c, mx, y, mw, h, t.display, 1);
      box(c, mx, end - h * v, mw, h * v, t.ok, 1);
      if (fP.flag("mixer.peakHold")) box(c, mx, end - h * std::min(0.97f, v + 0.1f), mw, 1.5f, t.ink, 0);
    }
    if (!wells) {  // the fader
      box(c, mid - 3, y, 2, h, t.line, 1);
      box(c, mid - 8, end - h * (0.62f + 0.06f * (i % 3)) - 3, 12, 6, t.ink, 1.5f);
    }
    if (fP.flag("mixer.showScale")) for (int k = 0; k < 4; ++k) box(c, l, y + 2 + k * (h - 5) / 3, 5, 1, t.mut, 0);
  }
  Prefs& fP;
  int fObs = 0;
};

}  // namespace

void drawTabIcon(SkCanvas* c, const std::string& tab, const SkRect& r, SkColor col) {
  const SkPath* p = iconOf(tab);
  if (!p) return;
  SkPaint s = fillOf(col);
  s.setStyle(SkPaint::kStroke_Style);
  s.setStrokeWidth(1.4f);
  s.setStrokeCap(SkPaint::kRound_Cap);
  s.setStrokeJoin(SkPaint::kRound_Join);
  c->save();
  c->translate(r.x(), r.y());
  c->scale(r.width() / 16, r.height() / 16);
  c->drawPath(*p, s);
  c->restore();
}

std::string tabAbout(const std::string& tab) {
  static const std::map<std::string, std::string> m = {
      {"general", "What happens when Fortuan starts, closes and tells you something"},
      {"look", "Colours and size of the whole app"},
      {"layout", "Drag the blocks up or down. Click or drag the track headers to put them on the other side"},
      {"audio", "Sound card, listening and plug-ins"},
      {"midi", "Controllers, capture, count-in and metronome"},
      {"mixer", "What each channel shows and how the meters move"},
      {"arrange", "Grid, playhead, zoom and scroll"},
      {"project", "Copies that keep your songs safe"},
      {"export", "The file you get when you export a song"},
      {"performance", "How much the drawing may cost"},
      {"developer", "Advanced tools and resets"},
  };
  auto it = m.find(tab);
  return it == m.end() ? "" : it->second;
}

Card::Card() { gap(0).padding(2, 8); }

void Card::paint(SkCanvas* c, const Ctx& x) {
  const SkRRect r = SkRRect::MakeRectXY(bounds().makeInset(0.5f, 0.5f), x.th.radiusL, x.th.radiusL);
  c->drawRRect(r, fillOf(mix(x.th.ink, x.th.panel2, 0.035f)));
  SkPaint s = fillOf(withAlpha(x.th.ink, 0.08f));
  s.setStyle(SkPaint::kStroke_Style);
  c->drawRRect(r, s);
}

void addPreview(View* page, const std::string& tab, Prefs& p) {
  if (tab == "look") page->add<LookPreview>();
  if (tab == "layout") addLayoutPreview(page, p);
  if (tab == "mixer") page->add<MixerPreview>(p);
}

}  // namespace fn::frame
