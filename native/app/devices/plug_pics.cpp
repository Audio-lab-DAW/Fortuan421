// Fortuan Native: the small pictures of plug-ins (plug_pics.h).
#include "devices/plug_pics.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <set>
#include <unordered_map>

#include "core/safe_text.h"
#include "core/text.h"
#include "core/ui/theme.h"
#include "devices/catalog.h"
#include "devices/plug_marks.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkMatrix.h"
#include "include/core/SkPaint.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkGradientShader.h"

namespace fn::dev {
std::function<void(const std::string&)> askLargePlugPic;

namespace {
struct Store {
  std::unordered_map<std::string, PlugPic> pics;
  std::unordered_map<std::string, sk_sp<SkImage>> makers;
  std::set<std::string> asked;
  uint64_t version = 1;
  const TextKit* text = nullptr;
};
Store& store() { static Store s; return s; }

bool up(char c) { return std::isupper((unsigned char)c); }
bool low(char c) { return std::islower((unsigned char)c); }
bool dig(char c) { return std::isdigit((unsigned char)c); }

SkColor shade(SkColor c, float f) {  // f < 1 darker, f > 1 towards white
  auto ch = [&](int v) { return (U8CPU)std::clamp(f <= 1 ? v * f : v + (255 - v) * (f - 1), 0.f, 255.f); };
  return SkColorSetRGB(ch(SkColorGetR(c)), ch(SkColorGetG(c)), ch(SkColorGetB(c)));
}

void plate(SkCanvas* c, const SkRect& r, SkColor a, SkColor b) {
  SkPoint pts[2] = {{r.left(), r.top()}, {r.left(), r.bottom()}};
  SkColor cs[2] = {a, b};
  SkPaint p;
  if (ui::flatLook()) p.setColor(ui::flatRun(a, b)); else p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
  c->drawRect(r, p);
}

// one line of letters, as large as fits, its middle on (cx, cy)
void letters(SkCanvas* c, const std::string& s, float cx, float cy, float size, float room, int weight, SkColor col) {
  const TextKit* t = store().text;
  if (!t || s.empty()) return;
  SkFont f = t->inter(weight, size);
  float w = utf8::width(f, s);
  if (w > room) { f.setSize(size * room / w); w = room; }
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(col);
  utf8::draw(c, s, cx - w / 2, cy + f.getSize() * 0.364f, f, p);  // 0.364: half the height of Inter's capitals
}

void image(SkCanvas* c, const SkImage* im, const SkRect& box) {  // whole, in the middle, never stretched
  const float k = std::min(box.width() / (float)im->width(), box.height() / (float)im->height());
  const float w = (float)im->width() * k, h = (float)im->height() * k;
  c->drawImageRect(im, SkRect::MakeXYWH(box.centerX() - w / 2, box.centerY() - h / 2, w, h),
                   SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
}
}  // namespace

uint64_t plugPicVersion() { return store().version; }
void setPlugPic(const std::string& type, PlugPic p) {
  store().asked.erase(type);
  store().pics[type] = std::move(p);
}
void plugPicsMoved() { ++store().version; }
const PlugPic* plugPic(const std::string& type) {
  auto it = store().pics.find(type);
  return it == store().pics.end() ? nullptr : &it->second;
}
void clearPlugPics() { store().pics.clear(); store().asked.clear(); ++store().version; }
void setPlugPicText(const TextKit* text) { store().text = text; }
void setMakerLogo(const std::string& key, sk_sp<SkImage> logo) {
  if (logo) store().makers[key] = std::move(logo); else store().makers.erase(key);
}
const SkImage* makerLogo(const std::string& key) {
  auto it = store().makers.find(key);
  return it == store().makers.end() ? nullptr : it->second.get();
}
std::string plugKindOf(const DeviceDef& d) { return plugKind(d.name, plugMaker(d), d.cats, d.inst); }

std::string plugMaker(const DeviceDef& d) {  // browserDefs() writes "maker · VST3 · version 2"
  const std::string m = d.desc.substr(0, d.desc.find(" \xC2\xB7 "));
  return m == "VST3" || m == "CLAP" || m == "AU" ? "" : m;
}

std::string plugInitials(const std::string& name, const std::string& maker) {
  std::string n = name;
  auto same = [](char a, char b) { return std::tolower((unsigned char)a) == std::tolower((unsigned char)b); };
  if (!maker.empty() && n.size() > maker.size() + 1 && n[maker.size()] == ' ' && std::equal(maker.begin(), maker.end(), n.begin(), same))
    n.erase(0, maker.size() + 1);  // "FabFilter Pro-Q 4"
  std::string out;
  for (size_t i = 0; i < n.size() && out.size() < 3; ++i) {
    const char c = n[i], b = i ? n[i - 1] : ' ';
    if (dig(c)) {  // a number whole, when it is short: "808" stays
      if (dig(b)) continue;
      size_t e = i;
      while (e < n.size() && dig(n[e])) ++e;
      if (out.size() + (e - i) <= 3) out += n.substr(i, e - i);
    } else if (std::isalpha((unsigned char)c) && (!std::isalpha((unsigned char)b) || (up(c) && low(b)))) {
      if (dig(b) && low(c)) continue;  // "2nd"
      out += (char)std::toupper((unsigned char)c);
    }
  }
  if (out.size() == 1) {  // one word: its first two letters, or all of a short one in capitals ("OTT")
    const size_t s = n.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
    size_t e = s;
    while (e < n.size() && up(n[e])) ++e;
    if (s != std::string::npos && e - s >= 2 && e - s <= 3 && (e == n.size() || !low(n[e]))) return n.substr(s, e - s);
    for (size_t i = n.find_first_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"); i != std::string::npos && i + 1 < n.size();) {
      if (std::isalpha((unsigned char)n[i + 1])) out += (char)std::tolower((unsigned char)n[i + 1]);
      break;
    }
  }
  if (out.empty()) {  // no Latin letter: its first character, whole
    const size_t len = std::max<size_t>(1, utf8::charLen(n, 0));
    out = utf8::fix(n.substr(0, len));
  }
  return out;
}

SkColor makerColor(const std::string& maker) {
  static const SkColor cs[] = {0xff3d7fd6, 0xffc2554a, 0xff2f9b7a, 0xff8c5fd0, 0xffc98a2b, 0xff2c9db3, 0xffc4568f, 0xff6f9a35,
                               0xff5a67d2, 0xffb9693a, 0xff3f8f56, 0xffa44fb0, 0xff57789c, 0xff9b8a3a};
  if (maker.empty()) return 0xff6b7486;
  uint32_t h = 2166136261u;
  for (char c : maker) h = (h ^ (unsigned char)std::tolower((unsigned char)c)) * 16777619u;
  h ^= h >> 15;
  return cs[h % std::size(cs)];
}

namespace {
uint32_t hashOf(const std::string& s) {
  uint32_t h = 2166136261u;
  for (char c : s) h = (h ^ (unsigned char)std::tolower((unsigned char)c)) * 16777619u;
  return h ^ (h >> 15);
}
float hueOf(SkColor c) { SkScalar hsv[3]; SkColorToHSV(c, hsv); return hsv[0]; }
SkColor turned(SkColor c, float degrees) {
  SkScalar hsv[3];
  SkColorToHSV(c, hsv);
  hsv[0] = std::fmod(hsv[0] + degrees + 360, 360.f);
  return SkHSVToColor(hsv);
}

// the logo tile: the maker's colour, the mark of what the plug-in does, the maker's logo beside it when there is one.
// Plug-ins of one maker differ a little in hue, and some stand on the solid colour, as the products of one company do.
void logoTile(SkCanvas* c, const SkRect& r, const DeviceDef& d, const std::string& maker, const SkImage* makerPic) {
  const PlugMaker pm = plugMakerOf(maker, d.name);
  const uint32_t h = hashOf(d.name);
  SkColor col = pm.color ? pm.color : makerColor(maker.empty() ? pm.name : maker);
  col = turned(col, ((int)(h % 5) - 2) * 6.f);
  const bool solid = (h >> 4) % 5 >= 3;
  MarkInk ink;
  if (solid) {
    plate(c, r, shade(col, 1.0f), shade(col, 0.64f));
    ink = {SK_ColorWHITE, shade(col, 1.8f), shade(col, 0.3f), shade(col, 0.4f)};
  } else {
    plate(c, r, shade(col, 0.24f), shade(col, 0.09f));
    static const SkColor accents[] = {0xffffd166, 0xff7df9ff, 0xffff9bd0, 0xffc8ff7a};
    SkColor acc = accents[(h >> 8) % 4];
    for (int i = 0; i < 4; ++i) {  // an accent that stands off the tile's own colour
      const float apart = std::fabs(std::fmod(hueOf(acc) - hueOf(col) + 540, 360.f) - 180);
      if (apart > 50) break;
      acc = accents[((h >> 8) + i + 1) % 4];
    }
    ink = {shade(col, 1.92f), shade(col, 1.36f), acc, shade(col, 0.11f)};
  }
  const std::string kind = plugKindOf(d);
  const bool named = r.height() >= 70;  // large: its name under the mark
  SkRect box = named ? SkRect::MakeLTRB(r.left(), r.top() + r.height() * 0.05f, r.right(), r.top() + r.height() * 0.66f) : r;
  if (makerPic) {
    const float s = (named ? box.height() : r.height()) * 0.56f, x = r.left() + r.width() * 0.085f;
    const SkRect at = SkRect::MakeXYWH(x, box.centerY() - s / 2, s, s);
    c->save();
    c->clipRRect(SkRRect::MakeRectXY(at, s * 0.2f, s * 0.2f), true);
    image(c, makerPic, at);
    c->restore();
    box.fLeft = at.right() - r.width() * 0.02f;
  }
  drawPlugMark(c, box, kind, ink);
  if (named) {
    const SkColor text = solid ? SK_ColorWHITE : 0xfff1f3f7;
    letters(c, d.name, r.centerX(), r.bottom() - r.height() * 0.235f, std::max(10.f, r.height() * 0.115f), r.width() * 0.88f, 700, text);
    if (!maker.empty()) letters(c, maker, r.centerX(), r.bottom() - r.height() * 0.095f, std::max(8.5f, r.height() * 0.082f), r.width() * 0.88f, 600, ui::withAlpha(text, 0.66f));
  }
}
}  // namespace

void drawPlugPic(SkCanvas* c, const SkRect& r, const DeviceDef& d, float round, PlugTile tile) {
  if (ui::flatLook()) round = ui::flatCorner(round);
  Store& S = store();
  const PlugPic* p = plugPic(d.type);
  const bool pic = p && p->small && p->kind != PlugPic::None;
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(r, round, round), true);
  const std::string maker = plugMaker(d);
  const SkImage* im = pic ? p->small.get() : nullptr;
  if (pic && (p->kind != PlugPic::Window || tile == PlugTile::Window) && r.width() * c->getTotalMatrix().mapRadius(1) > (float)kPlugPicSmallW) {
    if (p->large) im = p->large.get();
    else if (askLargePlugPic && S.asked.insert(d.type).second) askLargePlugPic(d.type);
  }
  if (pic && p->kind == PlugPic::Window && tile == PlugTile::Window) {
    c->drawColor(p->back);
    image(c, im, r);
  } else if (pic && p->kind == PlugPic::Logo) {  // its own logo
    plate(c, r, shade(p->back, 1.06f), shade(p->back, 0.72f));
    image(c, im, r.makeInset(r.width() * 0.05f, r.height() * 0.07f));
  } else {
    const SkImage* m = pic && p->kind == PlugPic::MakerLogo ? im : nullptr;
    if (!m) m = makerLogo(plugMakerOf(maker, d.name).key);
    logoTile(c, r, d, maker, m);
  }
  SkPaint edge;  // a faint edge of light, so a dark picture stands off the dark page
  edge.setAntiAlias(true);
  edge.setStyle(SkPaint::kStroke_Style);
  edge.setStrokeWidth(1);
  edge.setColor(0x1effffff);
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), std::max(0.f, round - 0.5f), std::max(0.f, round - 0.5f)), edge);
  c->restore();
}

}  // namespace fn::dev
