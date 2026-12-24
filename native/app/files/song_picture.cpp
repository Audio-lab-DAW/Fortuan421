// Fortuan Native: the picture of a song, the one Ilja picked on 24 Dec 2026 (docs/native-ui/files-export.md). Every .421
// carries it twice at its front: preview/icon.png 512x512 for Finder and Explorer, preview/wide.png 1280x720 for the
// space-bar preview and the start screen. Top: the song's name and the logo. Under it the tempo as one giant number and the
// facts as labelled numbers (the key with a small keyboard whose used notes are lit, length, bars, tracks). Then the
// arrangement under a time ruler that ends in the song's length: a strip of the song's parts, and a row for each track with
// its name beside it, its clips, their notes and envelopes.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>

#include "arrange/fortuan_logo.h"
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

constexpr SkColor kBg = 0xff11141b, kInk = 0xfff3f5f8, kDim = 0xff9aa3b2, kYellow = 0xffffcf3f, kLabel = 0xff7f8898;

SkPaint fill(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }
SkPaint line(SkColor c, float w) { SkPaint p = fill(c); p.setStroke(true); p.setStrokeWidth(w); return p; }
std::string clock(double s) { char t[24]; const int n = (int)std::lround(std::max(0.0, s)); std::snprintf(t, sizeof t, "%d:%02d", n / 60, n % 60); return t; }
void round(SkCanvas* c, float x, float y, float w, float h, float r, const SkPaint& p) { c->drawRoundRect(SkRect::MakeXYWH(x, y, w, h), r, r, p); }

struct Pen {
  SkCanvas* c;
  const TextKit& kit;
  SkFont font(int weight, float size) const {  // 800 = the giant tempo: the bundled bold, made a little heavier
    SkFont f = kit.inter(std::min(weight, 700), size);
    if (weight > 700) f.setEmbolden(true);
    return f;
  }
  float width(const std::string& t, int weight, float size) const { return utf8::width(font(weight, size), t); }
  void text(const std::string& t, float x, float y, int weight, float size, SkColor col) const { utf8::draw(c, t, x, y, font(weight, size), fill(col)); }
  std::string cut(std::string t, float room, int weight, float size) const {  // too long: an ellipsis
    if (width(t, weight, size) <= room) return t;
    while (!t.empty() && width(t + "\u2026", weight, size) > room) utf8::pop(t);
    return t + "\u2026";
  }
};

// the logo with its dots: its end line's right edge at xr, the pill h tall around cy
void logo(SkCanvas* c, float xr, float cy, float h) {
  ui::LogoLook k;
  k.cut = kBg;
  k.dots = true;
  k.unit = h / 390;      // the pill is 390 of the logo's units tall
  k.waveWidth = 42;      // a small picture: a heavier wave
  // drawFortuanLogo puts the logo's x 474 and the middle between the pill's top (317) and the dots' bottom (902.1) on the
  // middle of its box; the end line ends at 867 and the pill's middle is at 512
  const float u = k.unit, mx = xr - (867 - k.mid) * u, my = cy + ((317 + 902.1f) / 2 - 512) * u;
  ui::drawFortuanLogo(c, SkRect::MakeXYWH(mx - 1, my - 1, 2, 2), k);
}

double lastBeat(const song::Song& s) {
  double e = 0;
  for (auto& t : s.tracks) for (auto& k : t.clips) e = std::max(e, k.start + k.len);
  return e;
}

// ---- the key: the notes the song uses, and the key that fits them when the song names none
struct Key {
  std::array<float, 12> use{};  // how much each of the twelve notes sounds, 0..1 (drums and one-note tracks left out)
  int root = -1;                // the key note, -1 = unknown
  std::string name;             // "A min", or what Song info says; "" = no key to show
};

int rootOf(const std::string& k) {  // "F# minor", "Bb", "a min"
  if (k.empty()) return -1;
  static const int base[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
  const char ch = (char)std::toupper((unsigned char)k[0]);
  if (ch < 'A' || ch > 'G') return -1;
  int p = base[ch - 'A'];
  if (k.size() > 1 && k[1] == '#') ++p;
  if (k.size() > 1 && k[1] == 'b') --p;
  if (k.compare(1, 3, "\u266f") == 0) ++p;
  if (k.compare(1, 3, "\u266d") == 0) --p;
  return (p + 12) % 12;
}

Key keyOf(const song::Song& s, const std::string& named) {
  Key k;
  const fm::Value T = s.value().get("tracks");
  for (size_t i = 0; i < s.tracks.size(); ++i) {
    const song::Track& t = s.tracks[i];
    if (t.bus) continue;
    if (i < T.size()) {  // drums and effect sounds say nothing about the key
      const fm::Value pre = T.at(i).get("inst").get("preset");
      static const char* unpitched[] = {"drums", "vxkit", "quasar", "kick", "zsnare", "zclap", "zhat", "ztom", "perc", "sfx"};
      if (pre.isStr() && std::any_of(std::begin(unpitched), std::end(unpitched), [&](const char* u) { return pre.str() == u; })) continue;
    }
    int lo = 127, hi = 0;
    for (auto& c : t.clips) for (auto& n : c.notes) { lo = std::min<int>(lo, n.p); hi = std::max<int>(hi, n.p); }
    if (hi - lo < 3) continue;  // one drum on a track of its own
    for (auto& c : t.clips) if (!c.mute) for (auto& n : c.notes) k.use[n.p % 12] += std::min(n.l, 4.f) + 0.25f;
  }
  const float most = *std::max_element(k.use.begin(), k.use.end());
  if (most > 0) for (float& v : k.use) v /= most;
  if (!named.empty()) { k.name = named; k.root = rootOf(named); return k; }
  if (!(most > 0)) return k;
  // the key whose usual weights (Krumhansl and Kessler's) go best with what sounds
  static const float major[12] = {6.35f, 2.23f, 3.48f, 2.33f, 4.38f, 4.09f, 2.52f, 5.19f, 2.39f, 3.66f, 2.29f, 2.88f};
  static const float minor[12] = {6.33f, 2.68f, 3.52f, 5.38f, 2.6f, 3.53f, 2.54f, 4.75f, 3.98f, 2.69f, 3.34f, 3.17f};
  static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  auto fits = [&](const float* w, int r) {
    float ma = 0, mw = 0, n = 0, da = 0, dw = 0;
    for (int i = 0; i < 12; ++i) { ma += k.use[(i + r) % 12] / 12; mw += w[i] / 12; }
    for (int i = 0; i < 12; ++i) { const float a = k.use[(i + r) % 12] - ma, b = w[i] - mw; n += a * b; da += a * a; dw += b * b; }
    return da > 0 && dw > 0 ? n / std::sqrt(da * dw) : -9.f;
  };
  float best = -9;
  for (int r = 0; r < 12; ++r)
    for (int m = 0; m < 2; ++m)
      if (const float f = fits(m ? minor : major, r); f > best) { best = f; k.root = r; k.name = std::string(names[r]) + (m ? " min" : " maj"); }
  return k;
}

// one octave of piano keys: the notes the song uses are lit, the key note is gold
void miniKeys(SkCanvas* c, float x, float y, float w, float h, const Key& k) {
  static const int white[7] = {0, 2, 4, 5, 7, 9, 11}, black[5][2] = {{1, 0}, {3, 1}, {6, 3}, {8, 4}, {10, 5}};  // note, the white key it follows
  auto lit = [&](int n, SkColor off) { return n == k.root ? kYellow : k.use[n] > 0.12f ? 0xffeef1f6 : off; };
  const float ww = w / 7, gap = std::max(1.f, ww * 0.12f);
  for (int i = 0; i < 7; ++i) round(c, x + i * ww + gap / 2, y, ww - gap, h, std::min(2.5f, ww * 0.22f), fill(lit(white[i], 0xff343b49)));
  for (auto& b : black) {
    const float bw = ww * 0.62f, bx = x + (b[1] + 1) * ww - bw / 2, bh = h * 0.58f;
    c->drawRect(SkRect::MakeXYWH(bx - 1, y - 0.5f, bw + 2, bh + 1.5f), fill(kBg));
    round(c, bx, y, bw, bh, std::min(2.f, bw * 0.25f), fill(lit(b[0], 0xff232936)));
    if (b[0] != k.root && !(k.use[b[0]] > 0.12f)) round(c, bx, y, bw, bh, std::min(2.f, bw * 0.25f), line(0xff3d4555, 1));
  }
}

// ---- the song's parts: its own sections; a song without them gets parts wherever the set of playing tracks changes,
// lettered A, B, C, and a part that comes back gets its letter and colour again
struct Part {
  double start = 0, len = 0;
  std::string name;
  SkColor color = 0;
};

std::vector<Part> partsOf(const song::Song& s, double end) {
  std::vector<Part> out;
  for (auto& x : s.sections) {
    const double a = std::max(0.0, x.start), b = std::min(end, x.start + x.len);
    if (b > a) out.push_back({a, b - a, x.name, x.color});
  }
  if (!out.empty() || !(end > 0)) return out;
  static const SkColor colors[8] = {0xff4cc9f0, 0xfff5c84c, 0xffff6b6b, 0xffb583ff, 0xff3ecf8e, 0xffff9a3c, 0xff7a8bff, 0xffff7ac8};
  const song::SigPt& sig = s.sigs.at(0);
  const double perBar = std::max(0.25, (double)sig.n * 4 / std::max(1.0, (double)sig.d)), bars = std::ceil(end / perBar - 1e-6);
  const double piece = (bars >= 96 ? 16 : bars >= 32 ? 8 : bars >= 12 ? 4 : std::max(1.0, bars)) * perBar;  // pieces of 4, 8 or 16 bars; a short idea is one part
  std::vector<std::string> seen, sigOf;
  for (double b = 0; b < end - 1e-6; b += piece) {
    const double to = std::min(end, b + piece);
    std::string who;  // which tracks play in most of this piece
    for (auto& t : s.tracks) {
      if (t.clips.empty()) continue;
      double on = 0;
      for (auto& k : t.clips) if (!k.mute) on += std::max(0.0, std::min(to, k.start + k.len) - std::max(b, k.start));
      who += on > (to - b) / 2 ? '1' : '0';
    }
    if (!sigOf.empty() && sigOf.back() == who) { out.back().len += to - b; continue; }
    size_t n = std::find(seen.begin(), seen.end(), who) - seen.begin();
    if (n == seen.size()) seen.push_back(who);
    sigOf.push_back(who);
    const int bar = (int)std::lround(s.sigs.barsIn(0, b)) + 1;
    out.push_back({b, to - b, std::string(1, (char)('A' + n % 26)) + "  " + std::to_string(bar), colors[n % 8]});
  }
  return out;
}

void partsStrip(const Pen& p, const std::vector<Part>& parts, double end, float x, float y, float w, float h) {
  const float size = std::min(11.f, h - 5);
  for (auto& q : parts) {
    const float x0 = x + (float)(q.start / end) * w, bw = std::max(2.f, (float)(q.len / end) * w - 2);
    round(p.c, x0 + 1, y, bw, h, 3, fill(q.color));
    if (size < 8 || q.name.empty() || p.width(q.name, 700, size) > bw - 9) continue;
    const float lum = (0.299f * SkColorGetR(q.color) + 0.587f * SkColorGetG(q.color) + 0.114f * SkColorGetB(q.color)) / 255;
    p.text(q.name, x0 + 6, y + size + (h - size) / 2 - 1.5f, 700, size, lum > 0.5f ? kBg : kInk);
  }
}

// the rows: the tracks that have clips (32 at most), also those inside a folded group
std::vector<const song::Track*> rowsOf(const song::Song& s) {
  std::vector<const song::Track*> rows;
  for (auto& t : s.tracks) if (!t.clips.empty() && rows.size() < 32) rows.push_back(&t);
  return rows;
}

struct Arr {
  float W, y, h;      // from the left edge to the right one, from y down to y + h
  float ruler, strip; // the time ruler's and the parts strip's height
  float names;        // room for the track names at the left, as wide as wanted at most
  float tick, total;  // the sizes of the times on the ruler and of the song's length at its end
  float px;           // device pixels per point: names are drawn while a row is 9 pixels tall or more
};

// a ruler, then the parts and a row for each track; the tracks' names stand in a column of their own at the left
void arrangement(const Pen& p, const song::Song& s, const Arr& a) {
  SkCanvas* c = p.c;
  const std::vector<const song::Track*> rows = rowsOf(s);
  const double end = std::max(1.0, lastBeat(s)), len = std::max(1.0, s.tempo.secOf(end));
  const float top = a.y + a.ruler, rowsY = top + a.strip + 4;
  const float rh = (a.y + a.h - rowsY) / (float)std::max<size_t>(rows.size(), 3), gap = rh > 8 ? 2 : 1, hh = rh - gap;
  // the names' column: as wide as the longest name needs; rows too low for text keep their colours only
  const float ns = std::min(13.f, rh * (rh < 10 ? 0.86f : 0.74f));
  float gw = 0;
  if (!rows.empty() && rh * a.px >= 9) {
    for (auto* t : rows) gw = std::max(gw, p.width(t->name, 600, ns));
    gw = std::clamp(gw + 9 + 10, 48.f, a.names);
  } else if (!rows.empty()) {
    gw = 6;
  }
  const float x0 = gw, W = a.W - gw;
  c->drawRect(SkRect::MakeXYWH(0, a.y, a.W, a.ruler), fill(0xff161a23));
  c->drawRect(SkRect::MakeXYWH(0, top, gw, a.h - a.ruler), fill(0xff141821));
  c->drawRect(SkRect::MakeXYWH(x0, top, W, a.h - a.ruler), fill(0xff1b202b));
  const std::string total = clock(lastBeat(s) > 0 ? len : 0);
  const float ew = p.width(total, 700, a.total);
  double step = 600;
  for (double v : {5., 15., 30., 60., 120., 300.}) if (len / v <= 4) { step = v; break; }
  while (len / step > 5) step *= 2;
  for (int i = 0; i * step / 3 < len; ++i) {
    const double sec = i * step / 3;
    const float x = x0 + (float)std::round(s.tempo.beatOf(sec) / end * W);
    const bool big = i % 3 == 0;
    c->drawRect(SkRect::MakeXYWH(x, top - (big ? a.ruler : 8), 2, big ? a.ruler : 8), fill(big ? 0xff4a5466 : 0xff333b4a));
    if (!big) continue;
    c->drawRect(SkRect::MakeXYWH(x, rowsY, 2, a.y + a.h - rowsY), fill(0x0dffffff));
    if (x < a.W - ew - 56) p.text(clock(sec), x + 7, top - a.ruler * 0.36f, 600, a.tick, kDim);
  }
  p.text(total, a.W - 8 - ew, top - a.ruler * 0.3f, 700, a.total, kInk);
  partsStrip(p, partsOf(s, lastBeat(s)), end, x0, top + 2, W, a.strip);
  for (size_t i = 0; i < rows.size(); ++i) {
    const song::Track& t = *rows[i];
    const float yy = rowsY + rh * (float)i + gap / 2;
    c->drawRect(SkRect::MakeXYWH(0, yy, std::min(3.f, gw), hh), fill(t.color));
    if (gw > 20) p.text(p.cut(t.name, gw - 9 - 6, 600, ns), 9, yy + hh / 2 + ns * 0.36f, 600, ns, 0xffc9d0db);
    int lo = 127, hi = 0;
    for (auto& k : t.clips) for (auto& n : k.notes) { lo = std::min<int>(lo, n.p); hi = std::max<int>(hi, n.p); }
    const int span = hi - lo + 1;
    const float nh = std::max(1.5f, std::min(hh * 0.3f, hh / (float)std::max(1, span)));
    const SkPaint full = fill(t.color);
    for (auto& k : t.clips) {
      if (!(k.len > 0)) continue;
      const float x = x0 + (float)(k.start / end) * W, w = std::max(1.5f, (float)(k.len / end) * W), dim = k.mute ? 0.4f : 1;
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

void drawCover(SkCanvas* c, const SkImage* im, const SkRect& to, float r) {
  const float side = (float)std::min(im->width(), im->height());
  c->save();
  c->clipRRect(SkRRect::MakeRectXY(to, r, r), true);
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
  int tracks = 0, audio = 0;
  for (auto& t : s.tracks) { tracks += !t.bus; audio += !t.bus && t.kind == "audio"; }
  const std::string bpm = std::to_string((int)std::lround(s.bpm));
  const double endBeat = lastBeat(s);
  const int bars = (int)std::ceil(s.sigs.barsIn(0, endBeat) - 1e-6);
  const Key key = keyOf(s, info("key"));
  std::string date;
  {
    static const char* mon[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const std::time_t now = std::time(nullptr);
    if (const std::tm* d = std::localtime(&now)) date = std::to_string(d->tm_mday) + " " + mon[d->tm_mon] + " " + std::to_string(1900 + d->tm_year);
  }
  std::vector<std::pair<std::string, std::string>> out;
  for (int wide = 0; wide < 2; ++wide) {
    const float k = wide ? 2.f : 1.f, W = wide ? 640 : 512, H = wide ? 360 : 512;
    sk_sp<SkSurface> surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(wide ? 1280 : 512, wide ? 720 : 512));
    if (!surf) continue;
    SkCanvas* c = surf->getCanvas();
    c->clear(kBg);
    c->scale(k, k);
    const Pen p{c, kit};
    // the top line: the cover if the song has one, its name, the artist if there is room, and the logo at the right
    const float lh = wide ? 28 : 30, lw = lh * 736 / 390, titleY = wide ? 42 : 46;
    logo(c, W - 24, wide ? 30 : 34, lh);
    float left = 24;
    if (cover) { const float side = wide ? 34 : 38; drawCover(c, cover.get(), SkRect::MakeXYWH(left, titleY - side * 0.8f, side, side), 7); left += side + 11; }
    const float room = W - 24 - lw - 18 - left;
    float size = wide ? 30.f : 33.f;
    while (size > 24 && p.width(title, 700, size) > room) size -= 1;
    const std::string shown = p.cut(title, room, 700, size);
    p.text(shown, left, titleY, 700, size, kInk);
    if (const float rest = room - p.width(shown, 700, size) - 14; !info("artist").empty() && rest > 60)
      p.text(p.cut(info("artist"), rest, 600, 15), left + p.width(shown, 700, size) + 14, titleY, 600, 15, kDim);
    // the tempo, giant, and the facts as labelled numbers on its line
    const float base = wide ? 104 : 122, gs = wide ? 54 : 62, bw = p.width(bpm, 800, gs);
    p.text(bpm, 22, base, 800, gs, kInk);
    p.text("BPM", 22 + bw + 6, base, 700, 13, kYellow);
    struct Col { std::string label, value, small; bool keys = false; };
    std::vector<Col> cols;
    if (!key.name.empty()) cols.push_back({"KEY", key.name, "", true});
    cols.push_back({"LENGTH", clock(endBeat > 0 ? s.tempo.secOf(endBeat) : 0), ""});
    cols.push_back({"BARS", std::to_string(std::max(0, bars)), std::to_string((int)s.sigs.at(0).n) + "/" + std::to_string((int)s.sigs.at(0).d)});
    cols.push_back({"TRACKS", std::to_string(tracks), wide && audio ? std::to_string(audio) + " audio" : ""});
    if (wide && !date.empty()) cols.push_back({"SAVED", date, ""});
    const float x0 = 22 + bw + 6 + p.width("BPM", 700, 13) + (wide ? 26 : 18), avail = W - 24 - x0;
    float vs = wide ? 21 : 22, all = 0;
    std::vector<float> ws;
    auto measure = [&] {
      ws.clear();
      all = 0;
      for (auto& q : cols) {
        const float v = (q.keys ? vs * 1.9f + 8 : 0) + p.width(q.value, 700, vs) + (q.small.empty() ? 0 : 5 + p.width(q.small, 600, vs * 0.6f));
        ws.push_back(std::max(p.width(q.label, 700, 10.5f), v));
        all += ws.back();
      }
      return all + 14 * (float)(cols.size() - 1);
    };
    while (measure() > avail && vs > 14) vs -= 1;
    while (measure() > avail && cols.size() > 2) cols.pop_back();  // a very long key or length: the last facts go
    const float gap = cols.size() > 1 ? std::min(wide ? 34.f : 26.f, (avail - all) / (float)(cols.size() - 1)) : 0;
    float x = x0;
    for (size_t i = 0; i < cols.size(); ++i) {
      const Col& q = cols[i];
      p.text(q.label, x, base - vs - 9, 700, 10.5f, kLabel);
      float vx = x;
      if (q.keys) { miniKeys(c, x, base - vs * 0.86f, vs * 1.9f, vs * 0.98f, key); vx += vs * 1.9f + 8; }
      p.text(q.value, vx, base, 700, vs, kInk);
      if (!q.small.empty()) p.text(q.small, vx + p.width(q.value, 700, vs) + 5, base, 600, vs * 0.6f, kDim);
      x += ws[i] + gap;
    }
    if (wide) arrangement(p, s, {W, 114, H - 114, 22, 13, 108, 13, 19, k});
    else arrangement(p, s, {W, 134, H - 134, 26, 15, 98, 14, 21, k});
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
