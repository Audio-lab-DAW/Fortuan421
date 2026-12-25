// Fortuan Native: Canvas's picture, the sheet you paint on (group G5, 25 Dec 2026; see inst_pics.h, canvas_paper.h).
//
// The sheet is an image that is made anew only when its text changed. While it plays, lines go over it and what they touch lights up: a few boxes,
// nothing of the sheet is drawn again.
#include "devices/canvas_paper.h"

#include <cctype>
#include <chrono>

#include "../engine/core/canvas_pic.h"
#include "core/note_name.h"
#include "devices/inst_pics_kit.h"
#include "files/files.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkImage.h"
#include "include/core/SkSurface.h"

namespace fn::dev {
using namespace pic;
namespace cv = al::canvas;

namespace {
constexpr SkColor kSheet = 0xff0c0e13, kInkLow = 0xff4a2a16, kInkMid = 0xffffa63c, kInkHigh = 0xfffff3d8, kLeft = 0xffff5d4a, kRight = 0xff58c8ff;  // colour: the paint, how loud and from which side, the same picture in every theme (the ground goes through wellGround)
constexpr float kTwin = 26;  // the show / hide button covers this much of the picture's top right corner

// how the next stroke is painted. One brush for every Canvas, kept while the app runs: it is no part of the song
struct Hand { double size = 3, loud = 85, side = 0; bool wipe = false; };
Hand& hand() { static Hand h; return h; }

struct Paper {
  float w, h, x0 = 24, y0 = 0, x1, y1, rule;           // the sheet, and the line with the bars under it
  explicit Paper(SkSize z) : w(z.width()), h(z.height()), x1(z.width()), y1(z.height() - 38), rule(z.height() - 25) {}
  SkRect sheet() const { return SkRect::MakeLTRB(x0, y0, x1, y1); }
  double col(float x) const { return (x - x0) / (x1 - x0) * cv::W; }
  double row(float y) const { return (y1 - y) / (y1 - y0) * cv::H; }
  float x(double u) const { return x0 + (x1 - x0) * (float)u; }
  float y(double r) const { return y1 - (y1 - y0) * (float)(r / cv::H); }
  // the brush's three sliders under it
  float sx0(int i) const { return 98 + (w - 104) / 3 * (float)i + 34; }
  float sx1(int i) const { return 98 + (w - 104) / 3 * (float)(i + 1) - 14; }
  float sy() const { return h - 12; }
  SkRect mode(int i) const { return SkRect::MakeXYWH(4 + 42 * (float)i, h - 21, 40, 17); }
};

std::string textOf(const DeviceState& s) { auto it = s.s.find("pic"); return it == s.s.end() || it->second.empty() ? "@421" : it->second; }
bool hasSound(const V& v) { return !v.text("buf", "").empty(); }

// the last sheets that were drawn, by their text
struct Drawn { std::string text; SkColor ground = 0; cv::Sheet sheet; sk_sp<SkImage> img; long used = 0; };
SkColor paint(uint8_t cell) {
  const float v = (float)cv::levelOf(cell) / 31, s = (float)cv::sideOf(cell) / 3;
  const SkColor c = v < .6f ? ui::mix(kInkLow, kInkMid, v / .6f) : ui::mix(kInkMid, kInkHigh, (v - .6f) / .4f);
  return s == 0 ? c : ui::mix(c, ui::mix(kInkLow, s < 0 ? kLeft : kRight, std::min(1.f, .25f + v)), .7f * std::fabs(s));
}
void colour(Drawn& d) {
  SkPMColor ink[256];
  for (int i = 0; i < 256; ++i) ink[i] = i == 0 ? 0 : cv::levelOf((uint8_t)i) == 0 ? SkPreMultiplyColor(d.ground) : SkPreMultiplyColor(ui::mix(d.ground, paint((uint8_t)i), .35f + .65f * (float)cv::levelOf((uint8_t)i) / 31));
  SkBitmap b;
  b.allocPixels(SkImageInfo::MakeN32Premul(cv::W, cv::H));
  for (int r = 0; r < cv::H; ++r) {
    SkPMColor* o = b.getAddr32(0, cv::H - 1 - r);
    const uint8_t* q = &d.sheet.c[(size_t)r * cv::W];
    for (int x = 0; x < cv::W; ++x) o[x] = ink[q[x]];
  }
  b.setImmutable();
  d.img = b.asImage();
}
Drawn& drawn(const std::string& text, const cv::Sheet* made = nullptr) {
  static std::vector<Drawn> kept;
  static long uses = 0;
  const SkColor ground = wellGround(kSheet);
  for (Drawn& d : kept) if (d.text == text && d.ground == ground) { d.used = ++uses; return d; }
  if (kept.size() < 40) kept.emplace_back();            // as many as a browser page or the preset list shows
  Drawn* d = &kept.back();
  if (!d->text.empty()) for (Drawn& q : kept) if (q.used < d->used) d = &q;
  d->text = text; d->ground = ground; d->used = ++uses;
  if (made) d->sheet = *made; else cv::open(text, d->sheet.c.data());
  colour(*d);
  return *d;
}

void sheetPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  V v{a.d, a.s};
  const SkColor ground = wellGround(kSheet);
  c->drawRect(SkRect::MakeSize(z), fill(ground));
  const SkSamplingOptions soft(SkFilterMode::kLinear, SkMipmapMode::kLinear);
  if (a.thumb) { c->drawImageRect(drawn(textOf(a.s)).img, SkRect::MakeSize(z), soft); return; }
  const Paper P(z);
  const SkRect S = P.sheet();
  const double low = v("low", 24), range = v("range", 96);
  // the octaves, so the eye finds a note
  for (int n = (int)std::ceil(low / 12) * 12; n < low + range; n += 12) {
    const float y = P.y((n - low) / range * cv::H + .5);
    hline(c, y, P.x0, P.x1, stroke(white(.07f), 1));
    if (y > 14 && y < P.y1 - 12) text(c, a, noteName(n), P.x0 - 5, y + 3, white(.45f), 9, 2);
  }
  // where the sound in it is loud; paint and wiped places cover it
  if (hasSound(v)) if (const sk_sp<SkImage> s = soundPicture(v.text("buf", ""))) {
    auto up = [&](double hz) { return (69 + 12 * std::log2(hz / 440) - low) / range * cv::H; };
    SkPaint p;
    p.setAlphaf(.5f);
    p.setBlendMode(SkBlendMode::kPlus);
    c->save();
    c->clipRect(S);
    c->drawImageRect(s, SkRect::MakeLTRB(P.x0, P.y(up(16000)), P.x1, P.y(up(40))), soft, &p);
    c->restore();
  }
  c->drawImageRect(drawn(textOf(a.s)).img, S, soft);
  // the bars
  const std::string len = v.text("len", "4");
  const int bars = std::atoi(len.c_str());
  const int cells = len == "1/4" ? 4 : len == "1/2" ? 8 : bars >= 8 ? bars : bars >= 1 ? bars * 4 : 8;
  for (int i = 0; i <= cells; ++i) {
    const bool strong = i % 4 == 0;
    vline(c, std::min(P.x((double)i / cells), P.x1 - 1), P.y1 + 1, P.y1 + (strong ? 7 : 4), stroke(white(strong ? .4f : .2f), 1));
    if (strong && i < cells) vline(c, P.x((double)i / cells), P.y0, P.y1, stroke(white(.05f), 1));
  }
  hline(c, P.y1, 0, z.width(), stroke(white(.12f), 1));
  hline(c, P.rule, 0, z.width(), stroke(white(.08f), 1));
  if (v.text("way", "on") == "still") vline(c, P.x(v("pos") / 100), P.y0, P.y1, stroke(white(.5f), 1));
  // the brush
  const Hand& B = hand();
  for (int i = 0; i < 2; ++i) {
    const bool on = (i == 1) == B.wipe;
    if (on) c->drawRRect(cornered(P.mode(i), 3), fill(withAlpha(a.col, .22f)));
    text(c, a, i ? "Wipe" : "Paint", P.mode(i).centerX(), P.sy() + 3.5f, on ? a.col : white(.55f), 10, 1);
  }
  static const char* const kName[3] = {"Size", "Loud", "Side"};
  const double at[3] = {std::sqrt((B.size - 1) / 39), B.loud / 100, B.side / 6 + .5};
  for (int i = 0; i < 3; ++i) {
    const float x0 = P.sx0(i), x1 = P.sx1(i), x = x0 + (x1 - x0) * (float)at[i], dim = B.wipe && i ? .4f : 1;
    text(c, a, kName[i], x0 - 8, P.sy() + 3.5f, white(.55f * dim), 9, 2);
    hline(c, P.sy(), x0, x1, stroke(white(.2f * dim), 1.5f));
    if (i == 2) vline(c, (x0 + x1) / 2, P.sy() - 3, P.sy() + 3, stroke(white(.3f * dim), 1));
    c->drawLine(i == 2 ? (x0 + x1) / 2 : x0, P.sy(), x, P.sy(), stroke(withAlpha(a.col, dim), 1.5f));
  }
}

void sheetMove(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {  // the lines where the engine has them, and the tones they touch
  const Heard& E = *a.heard;
  if (E.report.size() < 57) return;
  V v{a.d, a.s};
  const Paper P(z);
  const bool free = v.text("src", "off") == "off" && v.text("keys", "move") != "held";
  const double low = v("low", 24), range = v("range", 96);
  float x[8];
  int n = 0;
  for (int i = 0; i < 8; ++i) if (E.rep(i) >= 0) x[n++] = P.x(clampd(E.rep(i), 0, 1));
  if (!n) return;
  float top = 1e-4f;
  for (int i = 0; i < 48; ++i) top = std::max(top, (float)E.rep(8 + i));
  c->save();
  c->clipRect(P.sheet());
  SkPathBuilder lit[3];
  const float tall = free ? (P.y1 - P.y0) / 48 : (float)(4 / range) * (P.y1 - P.y0);
  for (int i = 0; i < 48; ++i) {
    const float k = (float)E.rep(8 + i) / top, y = free ? P.y(i * 4 + 4) : P.y((i * 4 + 3.5 - low) / range * cv::H);
    if (k < .02f || y < P.y0 - 8 || y > P.y1) continue;
    for (int j = 0; j < n; ++j) lit[k > .5f ? 2 : k > .15f ? 1 : 0].addRect(SkRect::MakeXYWH(x[j] - (3 + 5 * k), y, 6 + 10 * k, tall));
  }
  static const float kA[3] = {.12f, .24f, .42f};
  for (int i = 0; i < 3; ++i) c->drawPath(lit[i].detach(), fill(withAlpha(kInkHigh, kA[i])));
  for (int j = 0; j < n; ++j) playline(c, x[j] - .75f, P.y0, P.y1, j ? .4f : .85f);
  c->restore();
}

void sheetHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi&, std::vector<PicHandle>& o) {
  V v{d, s};
  const Paper P(z);
  const double pos = v("pos"), low = v("low", 24), range = v("range", 96), semi = range / (P.y1 - P.y0);
  o.push_back(handle("pos", P.x(pos / 100), P.y1 + 5, kInkHigh, (v.text("way", "on") == "still" ? "Stands at " : "Starts at ") + pct(pos), {"pos"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["pos"] = clampd(std::round((pos + q.x() / (P.x1 - P.x0) * 100) * 2) / 2, 0, 100); }));
  o.back().reach = 10;
  o.push_back(handle("top", 11, 9, kInkHigh, "Highest " + noteName((int)std::lround(low + range)), {"range"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["range"] = clampd(std::round(range - q.y() * std::max(.25, semi)), 12, 120); }));
  o.back().reach = 9;
  o.push_back(handle("low", 11, P.y1 - 7, kInkHigh, "Lowest " + noteName((int)std::lround(low)), {"low"}, [=](DeviceState& s, SkPoint, SkPoint q) { s.v["low"] = clampd(std::round(low - q.y() * std::max(.25, semi)), 12, 84); }));
  o.back().reach = 9;
  const Hand B = hand();
  auto slider = [&](int i, const char* id, double at, const std::string& tag, std::function<void(double)> to) {
    const float x0 = P.sx0(i), x1 = P.sx1(i);
    PicHandle q = handle(id, x0 + (x1 - x0) * (float)at, P.sy(), i == 0 ? kInkHigh : i == 1 ? kInkMid : B.side < 0 ? kLeft : B.side > 0 ? kRight : kInkMid, tag, {}, [=](DeviceState&, SkPoint, SkPoint q) { to(clampd(at + q.x() / (x1 - x0), 0, 1)); });
    q.view = true;                                      // the brush: the song hears nothing of it until it paints
    o.push_back(std::move(q));
  };
  slider(0, "size", std::sqrt((B.size - 1) / 39), fmt("Brush %.0f rows", B.size), [](double t) { hand().size = std::round(1 + 39 * t * t); });
  slider(1, "loud", B.loud / 100, fmt("Paints at %.0f dB", (std::max(1., std::round(B.loud * .31)) - 31) * 1.5), [](double t) { hand().loud = std::round(t * 100); });
  slider(2, "side", B.side / 6 + .5, B.side == 0 ? "Paints in the middle" : fmt(B.side < 0 ? "Paints %.0f%% left" : "Paints %.0f%% right", std::fabs(B.side) * 33.4), [](double t) { hand().side = std::round(t * 6 - 3); });
}
bool sheetTap(const DeviceDef&, DeviceState&, SkSize z, SkPoint p, std::vector<std::string>&) {  // Paint or Wipe
  const Paper P(z);
  for (int i = 0; i < 2; ++i) if (P.mode(i).makeOutset(2, 3).contains(p.x(), p.y())) { hand().wipe = i == 1; return true; }
  return false;
}
bool onSheet(SkSize z, SkPoint p) { return Paper(z).sheet().contains(p.x(), p.y()); }

// ---- a stroke
struct Stroke { cv::Sheet sheet; SkPoint last{0, 0}; double told = 0, seen = 0; bool on = false; };
Stroke& now() { static Stroke s; return s; }
double clockNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

bool write(DeviceState& s, const cv::Sheet& q) {
  std::string t = cv::encode(q);
  if (t == textOf(s)) return false;
  drawn(t, &q);
  s.s["pic"] = std::move(t);
  return true;
}

double sheetTail(const DeviceDef& d, const DeviceState& s) { V v{d, s}; return std::min(16., (v("rel", .4) + v("ring", 0)) * 1.2); }

const std::vector<PicTool> kTools = {{"photo", "Photo\xE2\x80\xA6", "a photo or a drawing becomes the picture"}, {"sound", "Sound\xE2\x80\xA6", "a sound lies under the picture: paint over it, wipe parts of it out"},
                                     {"rev", "Reverse", "right becomes left"}, {"inv", "Upside down", "high becomes low"}, {"clr", "Clear", "an empty sheet"}};
bool sheetTool(const DeviceDef&, DeviceState& s, const std::string& id, std::vector<std::string>& keys) {
  if (id == "clr") {
    if (textOf(s) == "@empty") return false;
    s.s["pic"] = "@empty";
  } else {
    const cv::Sheet q = drawn(textOf(s)).sheet;
    cv::Sheet o;
    for (int r = 0; r < cv::H; ++r) for (int x = 0; x < cv::W; ++x) o.at(x, r) = id == "rev" ? q.at(cv::W - 1 - x, r) : q.at(x, cv::H - 1 - r);
    if (!write(s, o)) return false;
  }
  keys.push_back("pic");
  return true;
}
}  // namespace

bool sheetStroke(DeviceState& s, SkSize z, SkPoint p, int phase, bool wipe, std::vector<std::string>& keys) {
  Stroke& S = now();
  const Paper P(z);
  if (phase == 0) { S.sheet = drawn(textOf(s)).sheet; S.last = p; S.on = true; S.told = 0; }
  if (!S.on) return false;
  S.seen = clockNow();
  if (phase < 2) {
    const Hand& B = hand();
    cv::Brush b;
    b.size = B.size;
    b.level = (int)clampd(std::round(B.loud * .31), 1, 31);
    b.side = (int)B.side;
    b.wipe = B.wipe != wipe;                            // Shift does the other of the two
    b.soft = B.size >= 4;
    b.flat = ((P.y1 - P.y0) / cv::H) / ((P.x1 - P.x0) / cv::W);
    cv::stroke(S.sheet.c.data(), P.col(S.last.x()), P.row(S.last.y()), P.col(p.x()), P.row(p.y()), b);
    auto it = s.s.find("buf");
    if (b.wipe && (it == s.s.end() || it->second.empty())) for (uint8_t& q : S.sheet.c) if (q == cv::kWiped) q = 0;  // nothing lies under it
    S.last = p;
  }
  if (!write(s, S.sheet) && phase < 2) return false;
  if (phase == 2) S.on = false;
  const double t = clockNow();
  if (phase == 1 && t - S.told < .03) return false;     // the engine hears of it thirty times a second, and at the end
  S.told = t;
  keys.push_back("pic");
  return true;
}

bool sheetHeld() { return now().on && clockNow() - now().seen < 20; }  // (a panel that went away under the hand never lets go)

void addPics8(std::map<std::string, InstPic>& o) {
  InstPic& q = o["canvs"];
  q.width = 460;
  q.paint = sheetPaint;
  q.handles = sheetHandles;
  q.tap = sheetTap;
  q.paper = onSheet;
  q.move = sheetMove;
  q.tail = sheetTail;
  q.tools = &kTools;
  q.tool = sheetTool;
}

// ------------------------------------------------------------------------------------------------- a photo
bool canvasPhotoFile(const std::string& path) {
  const size_t dot = path.rfind('.');
  std::string e = dot == std::string::npos ? "" : path.substr(dot);
  for (char& c : e) c = (char)std::tolower((unsigned char)c);
  return e == ".png" || e == ".jpg" || e == ".jpeg";
}

std::string canvasPhoto(const std::string& bytes) {
  sk_sp<SkImage> im = files::decodePicture(bytes);
  if (!im) return "";
  sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(cv::W, cv::H));
  if (!surf) return "";
  surf->getCanvas()->clear(SK_ColorTRANSPARENT);
  surf->getCanvas()->drawImageRect(im, SkRect::MakeWH(cv::W, cv::H), SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
  SkBitmap b;
  b.allocPixels(SkImageInfo::Make(cv::W, cv::H, kRGBA_8888_SkColorType, kUnpremul_SkAlphaType));
  if (!surf->readPixels(b, 0, 0)) return "";
  const size_t n = (size_t)cv::W * cv::H;
  std::vector<float> light(n), warm(n);
  int hist[256] = {};
  double edge = 0;
  int edges = 0;
  for (int y = 0; y < cv::H; ++y) for (int x = 0; x < cv::W; ++x) {
    const uint8_t* q = (const uint8_t*)b.getAddr(x, y);
    const size_t i = (size_t)(cv::H - 1 - y) * cv::W + (size_t)x;
    const float A = q[3] / 255.f, r = q[0] / 255.f, g = q[1] / 255.f, u = q[2] / 255.f;
    light[i] = (.2126f * r + .7152f * g + .0722f * u) * A;
    warm[i] = (u - r) * A;                              // cool stands right
    ++hist[(int)(light[i] * 255)];
    if (x < 12 || y < 6 || x >= cv::W - 12 || y >= cv::H - 6) { edge += light[i]; ++edges; }
  }
  const bool paper = edge / edges > .62;                // dark lines on a light sheet: the lines are the sound
  int a = 0, z = 255;
  for (int sum = 0; a < 255 && (sum += hist[a]) < (int)n / 50; ++a) {}
  for (int sum = 0; z > a && (sum += hist[z]) < (int)n / 200; --z) {}
  const float lo = a / 255.f, span = std::max(.05f, (z - a) / 255.f);
  cv::Sheet s;
  for (size_t i = 0; i < n; ++i) {
    float k = std::min(1.f, std::max(0.f, (light[i] - lo) / span));
    if (paper) k = 1 - k;
    const int level = k < .1f ? 0 : 2 * (int)std::lround(15.5f * std::pow(k, .8f));  // 3 dB apart: the song stays small
    s.c[i] = cv::cell(std::min(31, level), (int)std::lround(3 * std::min(1.f, std::max(-1.f, warm[i] * 2.2f))));
  }
  return cv::encode(s);
}

}  // namespace fn::dev
