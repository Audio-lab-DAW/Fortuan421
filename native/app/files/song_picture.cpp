// Fortuan Native: the picture of a song, the one Ilja picked on 6 Dec 2026 (docs/native-ui/files-export.md). Every .421 carries
// it twice at its front: preview/icon.png 512x512 for Finder and Explorer, preview/wide.png 1280x720 for the space-bar preview
// and the start screen. The arrangement runs from edge to edge under a time ruler that ends in the song's length; clips show
// their notes and envelopes; the tempo sits in an outlined pill; a faint sun with three planets (4:2:1) lies behind the top.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "core/safe_text.h"
#include "core/text.h"
#include "files/files.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkPngDecoder.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkImage.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "song/song.h"
#include "../../pf-thumb/pf_zip.h"

namespace fn::files {
namespace {

constexpr SkColor kBg = 0xff11141b, kInk = 0xfff3f5f8, kDim = 0xff9aa3b2, kYellow = 0xffffcf3f;

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint line(SkColor c, float w) { SkPaint p = fill(c); p.setStroke(true); p.setStrokeWidth(w); return p; }
SkColor grey(float a) { return SkColorSetARGB((U8CPU)std::lround(255 * std::clamp(a, 0.f, 1.f)), 190, 200, 215); }
std::string clock(double s) { char t[24]; const int n = (int)std::lround(std::max(0.0, s)); std::snprintf(t, sizeof t, "%d:%02d", n / 60, n % 60); return t; }

struct Pen {
  SkCanvas* c;
  const TextKit& kit;
  float width(const std::string& t, int weight, float size) const { return utf8::width(kit.inter(weight, size), t); }
  void text(const std::string& t, float x, float y, int weight, float size, SkColor col) const { utf8::draw(c, t, x, y, kit.inter(weight, size), fill(col)); }
  std::string cut(std::string t, float room, int weight, float size) const {  // too long: an ellipsis
    if (width(t, weight, size) <= room) return t;
    while (!t.empty() && width(t + "\u2026", weight, size) > room) utf8::pop(t);
    return t + "\u2026";
  }
};

void sun(SkCanvas* c, float cx, float cy, float R) {
  constexpr float a = 0.13f, k = 0.42f;
  c->save();
  c->translate(cx, cy);
  c->rotate(-11.5f);
  auto ring = [&](float r, float alpha, float w) { c->drawOval(SkRect::MakeLTRB(-r, -r * k, r, r * k), line(grey(alpha), w)); };
  const float rs[3] = {R / 2.52f, R * 1.587f / 2.52f, R}, an[3] = {2.6f, 0.35f, 3.35f}, pr[3] = {R * 0.035f, R * 0.048f, R * 0.062f};
  for (float r : rs) ring(r, a * 1.5f, 2);
  for (int i = 1; i <= 3; ++i) ring(R * (1 + (float)i * 0.32f), a * 0.45f / (float)i, 1);
  for (int i = 8; i > 0; --i) c->drawCircle(0, 0, R * 0.3f * (float)i / 8, fill(grey(a * 0.7f / 8)));  // its glow
  c->drawCircle(0, 0, R * 0.1f, fill(grey(a * 2.2f)));
  for (int i = 0; i < 3; ++i) c->drawCircle(std::cos(an[i]) * rs[i], std::sin(an[i]) * rs[i] * k, pr[i], fill(grey(a * 2.6f)));
  c->restore();
}

// the tempo, its right edge at xr, centred on cy; returns its left edge
float pill(const Pen& p, float xr, float cy, const std::string& bpm) {
  constexpr float H = 84, ns = 60, ls = 21;
  const float nw = p.width(bpm, 700, ns), w = 28 + nw + 8 + p.width("BPM", 700, ls) + 26, x = xr - w;
  const SkRect r = SkRect::MakeXYWH(x, cy - H / 2, w, H);
  p.c->drawRoundRect(r, H / 2, H / 2, fill(0x9911141b));
  p.c->drawRoundRect(r, H / 2, H / 2, line(kYellow, 3));
  p.text(bpm, x + 28, cy + ns * 0.36f, 700, ns, kInk);
  p.text("BPM", x + 28 + nw + 8, cy + ns * 0.36f, 700, ls, kYellow);
  return x;
}

double lastBeat(const song::Song& s) {
  double e = 0;
  for (auto& t : s.tracks) for (auto& k : t.clips) e = std::max(e, k.start + k.len);
  return e;
}

// from the left edge to the right one: a ruler of `top` points, then a row for each track that has clips (32 at most)
void arrangement(const Pen& p, const song::Song& s, float W, float y, float h, float top) {
  SkCanvas* c = p.c;
  std::vector<const song::Track*> rows;  // also those inside a folded group
  for (auto& t : s.tracks) if (!t.clips.empty() && rows.size() < 32) rows.push_back(&t);
  const double end = std::max(1.0, lastBeat(s)), len = std::max(1.0, s.tempo.secOf(end));
  c->drawRect(SkRect::MakeXYWH(0, y, W, h), fill(0xff1b202b));
  c->drawRect(SkRect::MakeXYWH(0, y, W, top), fill(0xff161a23));
  const std::string total = clock(lastBeat(s) > 0 ? len : 0);
  const float ew = p.width(total, 700, 30);
  double step = 600;
  for (double v : {5., 15., 30., 60., 120., 300.}) if (len / v <= 4) { step = v; break; }
  while (len / step > 5) step *= 2;
  for (int i = 0; i * step / 3 < len; ++i) {
    const double sec = i * step / 3;
    const float x = (float)std::round(s.tempo.beatOf(sec) / end * W);
    const bool big = i % 3 == 0;
    c->drawRect(SkRect::MakeXYWH(x, y + top - (big ? top : 9), 2, big ? top : 9), fill(big ? 0xff4a5466 : 0xff333b4a));
    if (!big) continue;
    c->drawRect(SkRect::MakeXYWH(x, y + top, 2, h - top), fill(0x0dffffff));
    if (x < W - ew - 70) p.text(clock(sec), x + 7, y + top - 11, 600, 19, kDim);
  }
  p.text(total, W - 8 - ew, y + top - 8, 700, 30, kInk);
  if (rows.empty()) return;
  const float rh = (h - top) / (float)std::max<size_t>(rows.size(), 3), gap = rh > 8 ? 2 : 1, hh = rh - gap;
  for (size_t i = 0; i < rows.size(); ++i) {
    const song::Track& t = *rows[i];
    const float yy = y + top + rh * (float)i + gap / 2;
    int lo = 127, hi = 0;
    for (auto& k : t.clips) for (auto& n : k.notes) { lo = std::min<int>(lo, n.p); hi = std::max<int>(hi, n.p); }
    const int span = hi - lo + 1;
    const float nh = std::max(1.5f, std::min(hh * 0.3f, hh / (float)std::max(1, span)));
    const SkPaint full = fill(t.color);
    for (auto& k : t.clips) {
      if (!(k.len > 0)) continue;
      const float x = (float)(k.start / end) * W, w = std::max(1.5f, (float)(k.len / end) * W), dim = k.mute ? 0.4f : 1;
      SkPaint body = full, note = full;
      body.setAlphaf((k.notes.empty() ? 0.92f : 0.3f) * dim);
      note.setAlphaf(dim);
      const SkRect box = SkRect::MakeXYWH(x, yy, std::max(1.5f, w - 1), hh);
      c->drawRect(box, body);
      c->save();
      c->clipRect(box);
      for (auto& n : k.notes) {
        if (n.s < 0 || n.s >= k.len) continue;
        const float ny = span <= 1 ? yy + (hh - nh) / 2 : yy + (hh - nh) * (1 - (float)(n.p - lo) / (float)(span - 1));
        c->drawRect(SkRect::MakeXYWH(x + (float)(n.s / end) * W, ny, std::max(1.6f, (float)(std::min<double>(n.l, k.len - n.s) / end) * W - 0.6f), nh), note);
      }
      if (hh >= 6)
        for (auto& [key, pts] : k.env) {
          auto off = k.envOff.find(key);
          if (pts.size() < 2 || (off != k.envOff.end() && off->second)) continue;
          SkPath path;
          bool first = true;
          for (auto& pt : pts) {
            const SkPoint at{x + (float)(std::clamp(pt.b, 0.0, k.len) / end) * W, yy + hh - 2 - (float)std::clamp(pt.v, 0.0, 1.0) * (hh - 4)};
            first ? path.moveTo(at) : path.lineTo(at);
            first = false;
          }
          c->drawPath(path, line(0xd9ffffff, 1.6f));
        }
      c->restore();
    }
  }
}

std::string png(SkSurface* surf) {
  SkPixmap pm;
  SkDynamicMemoryWStream out;
  if (!surf->peekPixels(&pm) || !SkPngEncoder::Encode(&out, pm, {})) return "";
  sk_sp<SkData> d = out.detachAsData();
  return std::string((const char*)d->data(), d->size());
}

void drawCover(SkCanvas* c, const SkImage* im, const SkRect& to) {
  const float side = (float)std::min(im->width(), im->height());
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(to, 12, 12), true);
  c->drawImageRect(im, SkRect::MakeXYWH(((float)im->width() - side) / 2, ((float)im->height() - side) / 2, side, side), to,
                   SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear), nullptr, SkCanvas::kStrict_SrcRectConstraint);
  c->restore();
}
}  // namespace

std::vector<std::pair<std::string, std::string>> songPreviews(const song::Song& s, sk_sp<SkFontMgr> fonts) {
  static const TextKit kit(fonts);
  const fm::Value I = s.value().get("info");
  auto info = [&](const char* k) { fm::Value v = I.get(k); return v.isStr() ? std::string(v.str()) : std::string(); };
  const std::string coverBytes = s.cover(info("coverId"));
  const sk_sp<SkImage> cover = coverBytes.empty() ? nullptr : decodePicture(coverBytes);
  const std::string title = !info("title").empty() ? info("title") : s.name.empty() ? "Fortuan song" : s.name;
  int tracks = 0;
  for (auto& t : s.tracks) tracks += !t.bus;
  const std::string count = std::to_string(tracks), word = tracks == 1 ? "track" : "tracks", bpm = std::to_string((int)std::lround(s.bpm));
  std::vector<std::string> facts;  // one small line; what does not fit goes from the front
  if (!info("artist").empty()) facts.push_back(info("artist"));
  if (const int bars = (int)std::ceil(s.sigs.barsIn(0, lastBeat(s)) - 1e-6); bars > 0) facts.push_back(std::to_string(bars) + (bars == 1 ? " bar" : " bars"));
  facts.push_back(std::to_string((int)s.sigs.at(0).n) + "/" + std::to_string((int)s.sigs.at(0).d));
  if (!info("key").empty()) facts.push_back(info("key"));
  {
    static const char* mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const std::time_t now = std::time(nullptr);
    if (const std::tm* d = std::localtime(&now)) facts.push_back(std::to_string(d->tm_mday) + " " + mon[d->tm_mon] + " " + std::to_string(1900 + d->tm_year));
  }
  auto factLine = [&](const Pen& p, float room, float size) {
    size_t from = 0;
    for (;; ++from) {
      std::string t;
      for (size_t i = from; i < facts.size(); ++i) t += (i > from ? "  \u00b7  " : "") + facts[i];
      if (from + 1 >= facts.size() || p.width(t, 600, size) <= room) return t;
    }
  };
  std::vector<std::pair<std::string, std::string>> out;
  for (int wide = 0; wide < 2; ++wide) {
    const float k = wide ? 1.5f : 1.f, W = wide ? 1280 / 1.5f : 512, H = wide ? 480 : 512;
    sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(wide ? 1280 : 512, wide ? 720 : 512));
    if (!surf) continue;
    SkCanvas* c = surf->getCanvas();
    c->clear(kBg);
    c->scale(k, k);
    const Pen p{c, kit};
    // the headline: title, tracks and tempo; the square one has them on two lines and the facts under them
    const float left = wide && cover ? 158 : 26, titleY = wide ? 62 : 64, bigY = wide ? 134 : 152;
    if (wide) sun(c, 560, 78, 230); else sun(c, 300, 112, 170);
    if (cover) drawCover(c, cover.get(), wide ? SkRect::MakeXYWH(20, 18, 120, 120) : SkRect::MakeXYWH(430, 18, 60, 60));
    const float px = pill(p, W - 24, wide ? 62 : 126, bpm);
    const float room = wide ? px - 20 - left : cover ? 384.f : 460.f;
    float size = wide ? 56.f : 48.f;
    while (size > 38 && p.width(title, 700, size) > room) size -= 2;
    p.text(p.cut(title, room, 700, size), left, titleY, 700, size, kInk);
    float ts = wide ? 62.f : 72.f;
    while (!wide && ts > 40 && left + p.width(count, 700, ts) + 10 + p.width(word, 600, ts * 0.44f) > px - 12) ts -= 4;
    const float nw = p.width(count, 700, ts), ww = p.width(word, 600, ts * 0.44f);
    p.text(count, left, bigY, 700, ts, kInk);
    p.text(word, left + 10 + nw, bigY, 600, ts * 0.44f, 0xffc9d0db);
    if (wide) {
      const std::string t = factLine(p, W - 28 - (left + nw + ww + 50), 23);
      p.text(t, W - 28 - p.width(t, 600, 23), bigY, 600, 23, 0xffb4bcc9);
      arrangement(p, s, W, 152, H - 152, 40);
    } else {
      p.text(p.cut(factLine(p, 460, 21), 460, 600, 21), 28, 194, 600, 21, 0xffb4bcc9);
      arrangement(p, s, W, 208, H - 208, 40);
    }
    out.push_back({wide ? "preview/wide.png" : "preview/icon.png", png(surf.get())});
  }
  return out;
}

sk_sp<SkImage> songPicture(const std::string& path, int width) {
  std::ifstream f(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary);
  if (!f) return nullptr;
  std::string b(1 << 20, '\0');  // the pictures sit at the very front of the file
  f.read(b.data(), (std::streamsize)b.size());
  b.resize((size_t)std::max<std::streamsize>(0, f.gcount()));
  size_t at = 0, len = 0;
  if (!pf_find((const unsigned char*)b.data(), b.size(), "preview/wide.png", &at, &len)) return nullptr;
  sk_sp<SkImage> im = decodePicture(b.substr(at, len));
  if (!im || width <= 0) return im;
  const int w = std::min(width, im->width()), h = std::max(1, (int)std::lround((double)im->height() * w / im->width()));
  sk_sp<SkSurface> small = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, h));  // decoded once, at the size it is shown
  if (!small) return nullptr;
  small->getCanvas()->drawImageRect(im, SkRect::MakeWH((float)w, (float)h), SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
  return small->makeImageSnapshot();
}

}  // namespace fn::files
