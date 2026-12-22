// Fortuan Native: the master's loudness button and window (see loudness.h). Sizes, colours and texts are the web app's.
#include "arrange/loudness.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "arrange/draw_util.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kNone = -69;  // below: no sound
constexpr SkColor kAmber = 0xffffb627, kCyan = 0xff4cc9f0, kYellow = 0xfff5c84c, kRed = 0xffff6b6b, kGreen = 0xff3ecf8e;
const Icon kLoud{24, {{"M3 18 8 10l4 5 5-10 4 8", 2}}};
const Icon kPin{16, {{"M6 2h4l-.5 4 2.5 2.5H4L6.5 6zM8 8.5V14", 1.6f}}};
const Icon kClose{16, {{"M4 4l8 8M12 4l-8 8", 1.6f}}};
constexpr float kW = 400, kH = 280, kPinH = 142;

float dB(float lin) { return lin > 1e-6f ? 20 * std::log10(lin) : -90; }
std::string fixed1(float v) {
  char t[24];
  std::snprintf(t, sizeof t, "%.1f", std::fabs(v));
  return (v < 0 && std::strcmp(t, "0.0") ? "\u2212" : "") + std::string(t);
}
std::string trimmed(float v) {  // "−14", "−0.3"
  return std::fabs(v - std::round(v)) < 1e-4f ? (v < 0 ? "\u2212" : "") + std::to_string((int)std::lround(std::fabs(v))) : fixed1(v);
}
std::string targetText(const LoudTarget& t) {
  return std::string(t.name) + " \u00b7 " + trimmed(t.lufs) + " LUFS, peaks under " + trimmed(t.dbtp) + " dBTP";
}
// the web's rule: green within 1 LU of the target, yellow louder, red more than 3 LU louder
SkColor numberColor(float s, float target) {
  if (s <= kNone) return pageC(0xffe8ebf2);
  const float d = s - target;
  return std::fabs(d) <= 1 ? pageC(0xff6fe6ae) : d > 3 ? pageC(0xffff8a8a) : d > 1 ? kYellow : pageC(0xffe8ebf2);
}

// a small button of the window's title row (an icon or a word)
class HeadButton : public Button {
 public:
  HeadButton(std::string text, const Icon* ic, std::string t, std::function<void()> f) : Button(std::move(text), std::move(f)), fIc(ic) {
    height(24);
    tip = std::move(t);
    if (ic) { fLabel->setHidden(true); width(26); }
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    if (fIc) drawIcon(c, *fIc, SkRect::MakeXYWH(bounds().centerX() - 6.5f, bounds().centerY() - 6.5f, 13, 13), fOn ? SK_ColorWHITE : pageC(0xffcfd3db));
  }
  std::string describe() const override { return fIc ? tip : fLabel->text(); }

 private:
  const Icon* fIc;
};
}  // namespace

const std::vector<LoudTarget>& loudTargets() {
  static const std::vector<LoudTarget> t = {
      {"spot", "Spotify, YouTube, Tidal", -14, -1}, {"apple", "Apple Music", -16, -1},          {"amazon", "Amazon Music", -14, -2},
      {"sc", "SoundCloud", -10, -1},                {"club", "Club / DJ master", -9, -0.3f},    {"psy", "Loud psytrance", -7, -0.3f},
      {"ebu", "Broadcast EBU R128", -23, -1},       {"pod", "Podcast", -16, -1}};
  return t;
}
std::string loudNumber(float v) { return v > kNone ? fixed1(v) : "\u2013"; }

// ============================================================================================ the model

const LoudTarget& LoudModel::target() const {
  for (auto& t : loudTargets()) if (fTarget == t.id) return t;
  return loudTargets()[0];
}

void LoudModel::setTarget(const std::string& id) {
  if (id == fTarget) return;
  fTarget = id;
  if (button) button->invalidate();
  if (window) { window->numbers(); window->sample(); }
  if (onTarget) onTarget(id);
}

std::vector<MenuItem> LoudModel::targetMenu() {
  std::vector<MenuItem> v;
  for (auto& t : loudTargets()) {
    MenuItem m;
    m.label = targetText(t);
    m.check = true;
    m.checked = &t == &target();
    std::string id = t.id;
    m.run = [this, id] { setTarget(id); };
    v.push_back(m);
  }
  return v;
}

void LoudModel::push(float m, float s) {
  fRing[(size_t)fHead] = {m, s};
  fHead = (fHead + 1) % kN;
  fCount = std::min(fCount + 1, kN);
  if (m > -70) ++fBlocks[(size_t)std::min(799.f, (m + 70) * 10)];
}

// the standard error of the integrated value, as the old app reckoned it: the spread of the gated 400 ms readings. One comes every
// 100 ms, so only a quarter of them count as independent
void LoudModel::reckon() {
  const float gate = std::max(-70.f, I - 10);
  double n = 0, sum = 0, sq = 0;
  for (size_t i = (size_t)std::max(0.f, std::ceil((gate + 70) * 10)); i < fBlocks.size(); ++i) {
    if (!fBlocks[i]) continue;
    const double e = std::pow(10.0, (-70 + (i + 0.5) / 10) / 10), k = fBlocks[i];
    n += k; sum += k * e; sq += k * e * e;
  }
  if (n < 20 || I <= -70) { fPm = -1; return; }
  const double mean = sum / n, sd = std::sqrt(std::max(0.0, sq / n - mean * mean));
  fPm = (float)(4.3429 * sd / (mean * std::sqrt(std::max(1.0, n / 4))));
}

void LoudModel::reset() {
  I = -70;
  lra = tpMax = 0;
  fHead = fCount = 0;
  std::fill(fBlocks.begin(), fBlocks.end(), 0u);
  fPm = -1;
  if (onReset) onReset();
  if (button) button->invalidate();
  if (window) { window->numbers(); window->sample(); }
}

std::string LoudModel::look() const {
  char t[96];
  auto px = [](float d) { return (int)std::lround(std::clamp((d + 48) / 48, 0.f, 1.f) * 20); };
  std::snprintf(t, sizeof t, "%s %d %d %d %d", loudNumber(S).c_str(), px(dB(pk[0])), px(dB(pk[1])), px(hold[0]), px(hold[1]));
  return t;
}

void LoudModel::step(double now, const song::Meter* m, bool playing) {
  if (m) {
    M = m->lufsM;
    S = m->lufsS;
    I = m->lufsI;
    lra = m->lra;
    tpMax = m->tpMax;
    pk[0] = m->l;
    pk[1] = m->r;
  } else if (!playing) {
    pk[0] = pk[1] = 0;
  }
  for (int i = 0; i < 2; ++i) {
    const float d = dB(pk[i]);
    if (d >= hold[i] || now - fHoldAt[i] > 1.5) { hold[i] = d; fHoldAt[i] = now; }
  }
  bool added = false;
  if (now - fPushAt >= 0.099 || now < fPushAt) {
    fPushAt = now;
    if (m && (playing || S > kNone || M > kNone)) { push(M, S); added = true; }
  }
  if (window) {
    if (settle && added && (now - fPmAt >= 0.5 || now < fPmAt)) { fPmAt = now; reckon(); }
    window->numbers();
    if (added) window->sample();
  }
  if (button && (now - fButtonAt >= 0.25 || now < fButtonAt)) {
    fButtonAt = now;
    std::string l = look();
    if (added || l != fLook) { fLook = std::move(l); button->invalidate(); }
  }
}

// ============================================================================================ the history

void drawLoudHistory(SkCanvas* c, const Ctx& x, const LoudModel& m, const SkRect& r, float secs, float lo, float hi, bool full) {
  const float T = m.target().lufs;
  auto Y = [&](float v) { return r.bottom() - r.height() * (std::clamp(v, lo, hi) - lo) / (hi - lo); };
  c->drawRect(SkRect::MakeLTRB(r.left(), Y(T + 1), r.right(), Y(T - 1)), fillP(pageC(SkColorSetARGB(31, 62, 207, 142))));
  SkFont f = x.text.mono();
  f.setSize(7.5f);
  auto width = [&](const std::string& s) { return f.measureText(s.data(), s.size(), SkTextEncoding::kUTF8); };
  auto text = [&](const std::string& s, float px, float py, SkColor col) { c->drawSimpleText(s.data(), s.size(), SkTextEncoding::kUTF8, px, py, f, fillP(col)); };
  const SkColor mut = pageC(0xff7d8292);
  const int span = (int)std::lround(secs * 10), n = std::min(m.count(), span);
  const float dx = r.width() / float(span - 1);
  if (full) {
    for (float v = T + std::ceil((lo - T) / 3) * 3; v <= hi; v += 3) {
      const bool major = (int)std::lround(v - T) % 6 == 0;
      const float y = std::round(Y(v)) + 0.5f;
      c->drawLine(r.left(), y, r.right(), y, lineP(pageC(SkColorSetARGB(major ? 30 : 13, 255, 255, 255))));
      if (major && y > r.top() + 3 && y < r.bottom() - 3) { std::string s = trimmed(v); text(s, r.left() - 3 - width(s), y + 2.5f, v == T ? kAmber : mut); }
    }
    for (int s = 0; s <= (int)secs; s += 5) {
      const float px = r.right() - s * 10 * dx;
      c->drawLine(px, r.bottom() - 3, px, r.bottom(), lineP(pageC(SkColorSetARGB(90, 255, 255, 255))));
      std::string t = s ? "\u2212" + std::to_string(s) + " s" : "now";
      const float w = width(t), px0 = s ? px - w / 2 : px - w;
      if (px0 >= r.left()) text(t, px0, r.bottom() + 9, mut);
    }
  }
  if (n > 1) {
    SkPathBuilder mom, line[3];
    bool on = false;
    for (int i = 0; i < n; ++i) {
      const LoudModel::Pt& p = m.at(i, n);
      const float px = r.right() - float(n - 1 - i) * dx;
      if (full) {
        if (p.m <= kNone) on = false;
        else if (on) mom.lineTo(px, Y(p.m));
        else { mom.moveTo(px, Y(p.m)); on = true; }
      }
      if (!i) continue;
      const LoudModel::Pt& q = m.at(i - 1, n);
      if (p.s <= kNone || q.s <= kNone) continue;
      SkPathBuilder& b = line[p.s > T + 3 ? 2 : p.s > T + 1 ? 1 : 0];
      b.moveTo(px - dx, Y(q.s));
      b.lineTo(px, Y(p.s));
    }
    auto stroke = [&](SkPathBuilder& b, SkColor col, float w) {
      SkPaint p = lineP(col, w);
      p.setAntiAlias(true);
      p.setStrokeCap(SkPaint::kRound_Cap);
      c->drawPath(b.detach(), p);
    };
    if (full) stroke(mom, pageC(SkColorSetARGB(64, 255, 255, 255)), 1);
    const SkColor cols[3] = {kCyan, kYellow, kRed};
    for (int k = 0; k < 3; ++k) stroke(line[k], cols[k], full ? 1.4f : 1.3f);
  }
  if (!full) return;
  if (m.I > kNone) {
    SkPaint p = lineP(kAmber, 1);
    const SkScalar d[2] = {4, 3};
    p.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(d, 2), 0));
    const float y = std::round(Y(m.I)) + 0.5f;
    c->drawLine(r.left(), y, r.right(), y, p);
  }
  float lx = r.left() + 4;
  const std::pair<const char*, SkColor> legend[] = {{"S", kCyan}, {"M", pageC(SkColorSetARGB(128, 255, 255, 255))}, {"I", kAmber}, {"TARGET \u00b11 LU", withAlpha(kGreen, 0.9f)}};
  for (auto& [t, col] : legend) { text(t, lx, r.top() + 9, col); lx += width(t) + 7; }
}

// ============================================================================================ the button

LoudButton::LoudButton(LoudModel& m, std::function<void()> f) : WebButton("", nullptr, std::move(f)), fM(m), fAlive(m.alive) {
  m.button = this;
  onFn = [this] { return fM.window != nullptr; };
  tip = "Master loudness: short-term LUFS and the last 30 seconds, green near your target. Click for details, right-click for the target";
  onRightClick = [this] {
    SkRect r = winRect();
    openMenu(*window(), fM.targetMenu(), {r.left(), r.top() - 220});
  };
}
LoudButton::~LoudButton() { if (!fAlive.expired() && fM.button == this) fM.button = nullptr; }

void LoudButton::paint(SkCanvas* c, const Ctx& x) {
  WebButton::paint(c, x);
  const SkRect b = bounds();
  const float top = std::round(b.centerY() - 10);
  for (int i = 0; i < 2; ++i) {
    const SkRect w = SkRect::MakeXYWH(8 + i * 5.f, top, 4, 20);
    c->drawRect(w, fillP(pageC(0xff1b1e26)));
    const float d = dB(fM.pk[i]), h = std::clamp((d + 48) / 48, 0.f, 1.f) * 20, hh = std::clamp((fM.hold[i] + 48) / 48, 0.f, 1.f) * 20;
    c->drawRect(SkRect::MakeLTRB(w.left(), w.bottom() - h, w.right(), w.bottom()), fillP(d > -3 ? kRed : d > -12 ? kYellow : kGreen));
    if (fM.hold[i] > -47) c->drawRect(SkRect::MakeXYWH(w.left(), w.bottom() - hh, 4, 1), fillP(fM.hold[i] >= -0.1f ? pageC(0xffff1d6e) : pageC(SkColorSetARGB(217, 240, 244, 250))));
  }
  const float T = fM.target().lufs;
  if (!compact) {
    const SkRect g = SkRect::MakeXYWH(22, top, 34, 20);
    c->drawRRect(SkRRect::MakeRectXY(g, 3, 3), fillP(pageC(SkColorSetARGB(8, 255, 255, 255))));
    drawLoudHistory(c, x, fM, g.makeInset(0, 1), 30, T - 18, T + 6, false);
  }
  const std::string t = loudNumber(fM.S) + (compact ? "" : " LUFS");
  SkFont f = x.text.inter(600, 10.5f);
  const float w = f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8);
  c->drawSimpleText(t.data(), t.size(), SkTextEncoding::kUTF8, b.right() - 6 - w, b.centerY() + 3.8f, f, fillP(numberColor(fM.S, T)));
}

// ============================================================================================ the window

LoudWindow::LoudWindow(LoudModel& m, bool pinned, std::function<void()> onSpectrum) : fM(m), fAlive(m.alive), fPinned(pinned), fSpectrum(std::move(onSpectrum)) {
  m.window = this;
  width(kW);
  height(pinned ? kPinH : kH);
  padding(8);
  clips = true;
  View* head = add<View>();
  head->row().alignItems(1).gap(4);
  head->height(24);
  head->add<View>()->grow();
  if (!pinned && fSpectrum)
    head->add<HeadButton>("Spectrum overlay", nullptr, "A see-through spectrum of the master you can pin anywhere", [this] {
      auto f = fSpectrum;
      window()->closeLayer(this);
      f();
    });
  head->add<HeadButton>("", &kPin, pinned ? "Unpin" : "Pin: stays open while you work, as see-through glass", [this] { pin(!fPinned); })->setOn(pinned);
  head->add<HeadButton>("", &kClose, "Close", [this] { window()->closeLayer(this); });
  if (pinned) return;
  View* sp = add<View>();
  sp->height(graphRect().bottom() - 32 + 8);
  View* tr = add<View>();
  tr->row().alignItems(1).gap(8);
  tr->add<Label>("Target", 1, Label::Lab);
  auto* tb = tr->add<WebButton>("", nullptr, [this] {
    SkRect r = fTarget->winRect();
    openMenu(*window(), fM.targetMenu(), {r.left(), r.bottom() + 2});
  });
  fTarget = tb;
  tb->style = WebButton::Plain;
  tb->chevron = true;
  tb->ink = 0xffdcdee6;
  tb->textWeight = 500;
  tb->tip = "What the song is compared with";
  fTarget->grow();
  fTarget->height(24);
  fHead = add<Label>("", 1, Label::Ink, 600);
  YGNodeStyleSetMargin(fHead->node(), YGEdgeTop, 7);
  View* low = add<View>();
  low->row().gap(8).alignItems(2);
  fText = low->add<Label>("", 1, Label::Lab);
  fText->lines(3).grow().shrink(1);
  auto* rs = low->add<HeadButton>("Reset", nullptr, "Start the integrated measurement again", [this] { fM.reset(); });
  (void)rs;
  numbers();
}
LoudWindow::~LoudWindow() { if (!fAlive.expired() && fM.window == this) fM.window = nullptr; }

SkRect LoudWindow::graphRect() const { return fPinned ? SkRect::MakeLTRB(2, 38, kW - 2, kPinH - 2) : SkRect::MakeLTRB(8, 66, kW - 8, 162); }

void LoudWindow::sample() { invalidate(graphRect()); }

std::string LoudWindow::message() const { return fHead ? fHead->text() + " " + fText->text() : std::string(); }

void LoudWindow::numbers() {
  const LoudTarget& T = fM.target();
  const float tp = dB(fM.tpMax);
  std::string now = loudNumber(fM.S) + "|" + loudNumber(fM.I) + "|" + (tp > -89 ? fixed1(tp) : "") + "|" + T.id +
                    (LoudModel::settle && fM.plusMinus() >= 0 ? "|" + std::to_string(std::lround(fM.plusMinus() * 100)) : "");
  if (now == fShown) return;
  fShown = now;
  invalidate(SkRect::MakeLTRB(0, fPinned ? 0 : 32, kW, fPinned ? 38 : 66));
  if (!fHead) return;
  fTarget->setText(targetText(T));
  const float d = fM.I - T.lufs;
  std::string h, t;
  if (fM.I <= kNone) {
    t = "Play the song to measure. Integrated loudness is the number streaming services compare with their target.";
  } else if (std::fabs(d) <= 1) {
    h = "On target.";
    t = "The whole song so far measures " + fixed1(fM.I) + " LUFS, within 1 dB of " + trimmed(T.lufs) + ".";
  } else if (d > 0) {
    h = fixed1(d) + " dB louder than " + trimmed(T.lufs) + " LUFS.";
    t = std::string(T.name) + " will turn it down by about that much, so extra limiting buys nothing there.";
  } else {
    h = fixed1(-d) + " dB quieter than " + trimmed(T.lufs) + " LUFS.";
    t = "Raise the level before the limiter, or accept that it plays quieter.";
  }
  if (h != fHead->text()) fHead->setText(h);
  if (t != fText->text()) fText->setText(t);
}

void LoudWindow::paint(SkCanvas* c, const Ctx& x) {
  const SkRect b = bounds();
  const float rad = fPinned ? 10 : 12;
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(fPinned ? pageC(SkColorSetARGB(165, 20, 22, 29)) : pageC(SkColorSetARGB(250, 19, 20, 27))));
  SkPaint edge = lineP(pageC(SkColorSetARGB(fPinned ? 51 : 36, 255, 255, 255)));
  edge.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), rad, rad), edge);
  if (!fPinned) {
    drawIcon(c, kLoud, SkRect::MakeXYWH(10, 12.5f, 15, 15), kCyan);
    SkFont f = x.text.inter(600, 12);
    c->drawSimpleText("Master loudness", 15, SkTextEncoding::kUTF8, 31, 24.5f, f, fillP(pageC(0xffe8ebf3)));
  }
  // the three read-outs
  const LoudTarget& T = fM.target();
  const float tp = dB(fM.tpMax);
  const std::string v[3] = {loudNumber(fM.S), loudNumber(fM.I), tp > -89 ? fixed1(tp) : "\u2013"};
  const char* n[3] = {"Short-term", "Integrated", "True peak max"};
  const float x0 = fPinned ? 4 : 8, w = ((fPinned ? kW - 70 : kW - 16) - 8) / 3;
  SkFont lf = x.text.inter(400, 9.5f), vf = x.text.inter(600, 12);
  for (int i = 0; i < 3; ++i) {
    const SkRect r = SkRect::MakeXYWH(x0 + i * (w + 4), fPinned ? 4 : 37, w, fPinned ? 31 : 24);
    c->drawRRect(SkRRect::MakeRectXY(r, 7, 7), fillP(pageC(SkColorSetARGB(fPinned ? 120 : 153, 6, 7, 10))));
    c->drawSimpleText(n[i], std::strlen(n[i]), SkTextEncoding::kUTF8, r.left() + 7, fPinned ? r.top() + 12 : r.centerY() + 3.5f, lf, fillP(pageC(0xff8d92a3)));
    const float tw = vf.measureText(v[i].data(), v[i].size(), SkTextEncoding::kUTF8);
    if (i == 1 && LoudModel::settle && fM.plusMinus() >= 0 && fM.I > kNone) {  // green = settled
      const float pm = std::max(0.01f, fM.plusMinus());
      char t[16];
      std::snprintf(t, sizeof t, pm < 1 ? "\u00b1%.2f" : "\u00b1%.1f", pm);
      SkFont pf = x.text.inter(400, 8.5f);
      const float pw = pf.measureText(t, std::strlen(t), SkTextEncoding::kUTF8);
      // beside the name when there is room, else under it: never over the number
      c->drawSimpleText(t, std::strlen(t), SkTextEncoding::kUTF8, fPinned ? r.right() - 5 - pw : r.right() - 11 - tw - pw, fPinned ? r.top() + 25 : r.centerY() + 3.8f, pf,
                        fillP(pm < 0.1f ? kGreen : 0xff8d92a3));
    }
    c->drawSimpleText(v[i].data(), v[i].size(), SkTextEncoding::kUTF8, fPinned ? r.left() + 7 : r.right() - 7 - tw, fPinned ? r.top() + 25 : r.centerY() + 4.3f, vf,
                      fillP(i == 2 && tp > T.dbtp ? pageC(0xffff8a8a) : pageC(0xffe8ebf3)));
  }
  const SkRect g = graphRect();
  c->drawRRect(SkRRect::MakeRectXY(g, 7, 7), fillP(fPinned ? pageC(SkColorSetARGB(130, 5, 6, 9)) : pageC(0xff0b0c11)));
  drawLoudHistory(c, x, fM, SkRect::MakeLTRB(g.left() + 28, g.top() + 6, g.right() - 6, g.bottom() - 14), 30, T.lufs - 24, T.lufs + 9, true);
}

bool LoudWindow::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 0) { fDrag = p.y() < graphRect().top() || fPinned; fGrab = p; return true; }
  if (e.kind == PointerEvent::Move && fDrag) {
    const SkRect r = winRect();
    window()->placeLayer(this, {r.left() + p.x() - fGrab.x(), std::max(0.f, r.top() + p.y() - fGrab.y())});
    return true;
  }
  if (e.kind == PointerEvent::Up) fDrag = false;
  return true;
}

// pinned = a layer that a press elsewhere does not close, in the small see-through look, where the window stood
void LoudWindow::pin(bool on) {
  Window* w = window();
  const SkRect r = winRect();
  auto v = std::make_unique<LoudWindow>(fM, on, fSpectrum);
  w->closeLayer(this);
  w->openLayer(std::move(v), {r.left(), r.top()}, false, !on);
}

void LoudWindow::toggle(Window& w, LoudModel& m, View* anchor, std::function<void()> onSpectrum) {
  if (m.window) {
    w.closeLayer(m.window);
    m.window = nullptr;
  } else {
    const SkRect a = anchor ? anchor->winRect() : SkRect::MakeXYWH(w.size().width() / 2, w.size().height() / 2, 0, 0);
    const float left = std::clamp(a.left(), 8.f, std::max(8.f, w.size().width() - kW - 8));
    w.openLayer(std::make_unique<LoudWindow>(m, false, std::move(onSpectrum)), {left, std::max(8.f, a.top() - kH - 8)}, false, true);
  }
  if (m.button) m.button->invalidate();
}

}  // namespace fn::ui
