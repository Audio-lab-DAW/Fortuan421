// Fortuan Native: the small pictures of plug-ins (plug_pics.h).
#include "devices/plug_pics.h"

#include <algorithm>
#include <cctype>
#include <set>
#include <unordered_map>

#include "core/safe_text.h"
#include "core/text.h"
#include "devices/catalog.h"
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
  p.setShader(SkGradientShader::MakeLinear(pts, cs, nullptr, 2, SkTileMode::kClamp));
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

void drawPlugPic(SkCanvas* c, const SkRect& r, const DeviceDef& d, float round) {
  Store& S = store();
  const PlugPic* p = plugPic(d.type);
  const bool pic = p && p->small && p->kind != PlugPic::None;
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(r, round, round), true);
  const std::string maker = plugMaker(d);
  if (pic) {
    const SkImage* im = p->small.get();
    if (r.width() * c->getTotalMatrix().mapRadius(1) > (float)kPlugPicSmallW) {
      if (p->large) im = p->large.get();
      else if (askLargePlugPic && S.asked.insert(d.type).second) askLargePlugPic(d.type);
    }
    if (p->kind == PlugPic::Window) {
      c->drawColor(p->back);
      image(c, im, r);
    } else {
      plate(c, r, shade(p->back, 1.06f), shade(p->back, 0.72f));
      if (p->kind == PlugPic::Logo) image(c, im, r.makeInset(r.width() * 0.05f, r.height() * 0.07f));
      else {  // the maker's logo is on several of its plug-ins: the initials tell which one this is
        const float s = r.height() * 0.62f, x = r.left() + r.width() * 0.08f;
        image(c, im, SkRect::MakeXYWH(x, r.centerY() - s / 2, s, s));
        const float l = x + s + r.width() * 0.05f, e = r.right() - r.width() * 0.08f;
        letters(c, plugInitials(d.name, maker), (l + e) / 2, r.centerY(), r.height() * 0.40f, e - l, 700, 0xfff1f3f7);
      }
    }
  } else {
    const SkColor col = makerColor(maker);
    plate(c, r, shade(col, 0.78f), shade(col, 0.42f));
    const bool named = r.height() >= 70 && !maker.empty();
    letters(c, plugInitials(d.name, maker), r.centerX(), r.centerY() - (named ? r.height() * 0.08f : 0), r.height() * 0.50f, r.width() * 0.84f, 700, 0xfffbfcfe);
    if (named) letters(c, maker, r.centerX(), r.bottom() - r.height() * 0.17f, std::max(9.f, r.height() * 0.105f), r.width() * 0.88f, 600, 0xc8ffffff);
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
