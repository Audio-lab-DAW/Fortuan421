// Fortuan Native: finds the pictures of plug-ins (pics.h).
#include "plugins/pics.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <thread>

#include "frame/json.h"
#include "include/codec/SkCodec.h"
#include "include/codec/SkIcoDecoder.h"
#include "include/codec/SkJpegDecoder.h"
#include "include/codec/SkPngDecoder.h"
#include "include/codec/SkWebpDecoder.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkData.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"

#ifdef __APPLE__
#include <pthread.h>
#elif defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#undef small  // rpcndr.h makes it a macro; PlugPic has a member of that name
#endif

namespace fn::plug {
namespace fs = std::filesystem;
using dev::PlugPic;
using frame::Json;

namespace {
constexpr uintmax_t kMaxFile = 32u << 20;
constexpr int kMaxSide = 8192;
constexpr int kLook = 1;  // goes up when this file learns new places to look: everything is looked for once more

fs::path u8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string str(const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
std::string lower(std::string s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }

std::string bytesOf(const fs::path& p) {
  std::error_code ec;
  if (!fs::is_regular_file(p, ec)) return "";
  const auto n = fs::file_size(p, ec);
  if (ec || !n || n > kMaxFile) return "";
  std::ifstream f(p, std::ios::binary);
  std::string s((size_t)n, '\0');
  f.read(s.data(), (std::streamsize)n);
  s.resize((size_t)std::max<std::streamsize>(0, f.gcount()));
  return s;
}

std::vector<fs::path> filesIn(const fs::path& dir) {
  std::vector<fs::path> v;
  std::error_code ec;
  for (fs::directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end; it.increment(ec)) v.push_back(it->path());
  std::sort(v.begin(), v.end());
  return v;
}

std::string hashOf(const std::string& s) {
  uint64_t h = 1469598103934665603ull;
  for (char c : s) h = (h ^ (unsigned char)c) * 1099511628211ull;
  char b[20];
  std::snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
  return b;
}

SkBitmap pixels(const SkImage* im) {
  SkBitmap b;
  if (!im || !b.tryAllocPixels(SkImageInfo::Make(im->width(), im->height(), kRGBA_8888_SkColorType, kUnpremul_SkAlphaType)) ||
      !im->readPixels(nullptr, b.pixmap(), 0, 0)) b.reset();
  return b;
}

// im inside w x h, whole; never made larger than it is
sk_sp<SkImage> fit(const sk_sp<SkImage>& im, int w, int h) {
  if (!im) return nullptr;
  const float k = std::min({1.f, (float)w / (float)im->width(), (float)h / (float)im->height()});
  const int W = std::max(1, (int)std::lround((float)im->width() * k)), H = std::max(1, (int)std::lround((float)im->height() * k));
  auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(W, H));
  if (!s) return nullptr;
  s->getCanvas()->clear(SK_ColorTRANSPARENT);
  sk_sp<SkImage> from = im->withDefaultMipmaps();
  s->getCanvas()->drawImageRect(from ? from : im, SkRect::MakeIWH(W, H), SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
  return s->makeImageSnapshot();
}

// a logo without the empty margin around it
sk_sp<SkImage> trimmed(const sk_sp<SkImage>& im) {
  const SkBitmap b = pixels(im.get());
  if (b.isNull()) return im;
  int x0 = b.width(), y0 = b.height(), x1 = -1, y1 = -1;
  for (int y = 0; y < b.height(); ++y)
    for (int x = 0; x < b.width(); ++x)
      if (SkColorGetA(b.getColor(x, y)) > 40) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
  if (x1 < 0 || (!x0 && !y0 && x1 == b.width() - 1 && y1 == b.height() - 1)) return im;
  auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(x1 - x0 + 1, y1 - y0 + 1));
  if (!s) return im;
  s->getCanvas()->clear(SK_ColorTRANSPARENT);
  s->getCanvas()->drawImage(im, (float)-x0, (float)-y0);
  return s->makeImageSnapshot();
}

// the quiet colour around a picture: a window's own edge, darker; behind a logo a dark breath of its colour
SkColor backOf(const SkImage* im, bool window) {
  const SkBitmap b = pixels(im);
  if (b.isNull()) return 0xff14161c;
  double r = 0, g = 0, l = 0, n = 0;
  for (int y = 0; y < b.height(); ++y)
    for (int x = 0; x < b.width(); ++x) {
      if (window && x && y && x < b.width() - 1 && y < b.height() - 1) continue;
      const SkColor c = b.getColor(x, y);
      const double a = SkColorGetA(c) / 255.0;
      r += a * SkColorGetR(c); g += a * SkColorGetG(c); l += a * SkColorGetB(c); n += a;
    }
  if (n <= 0) return 0xff14161c;
  r /= n; g /= n; l /= n;
  if (window) return SkColorSetRGB((U8CPU)(r * 0.6), (U8CPU)(g * 0.6), (U8CPU)(l * 0.6));
  // a dark logo needs a light plate
  const bool dark = 0.3 * r + 0.59 * g + 0.11 * l < 50;
  const double base = dark ? 214 : 26, k = dark ? 0.1 : 0.16;
  return SkColorSetRGB((U8CPU)(base + r * k), (U8CPU)(base + g * k), (U8CPU)(base + l * k));
}

bool writePng(const fs::path& p, const SkImage* im) {
  const SkBitmap b = pixels(im);
  if (b.isNull()) return false;
  SkDynamicMemoryWStream out;
  if (!SkPngEncoder::Encode(&out, b.pixmap(), {})) return false;
  const sk_sp<SkData> d = out.detachAsData();
  const fs::path tmp = u8(str(p) + ".tmp");
  bool ok;
  { std::ofstream f(tmp, std::ios::binary); f.write((const char*)d->data(), (std::streamsize)d->size()); ok = (bool)f.flush(); }
  std::error_code ec;
  if (ok) fs::rename(tmp, p, ec);
  if (!ok || ec) { fs::remove(tmp, ec); return false; }
  return true;
}

uint32_t be32(const std::string& s, size_t p) {
  auto u = [&](size_t i) { return (uint32_t)(unsigned char)s[i]; };
  return u(p) << 24 | u(p + 1) << 16 | u(p + 2) << 8 | u(p + 3);
}

// an icns file: the entry nearest to 256 pixels. Newer entries hold a PNG; the old ones packed colours and a mask beside them.
sk_sp<SkImage> decodeIcns(const std::string& s) {
  struct E { std::string t; size_t at, n; };
  std::vector<E> es;
  for (size_t p = 8; p + 8 <= s.size();) {
    const size_t n = be32(s, p + 4);
    if (n < 8 || n > s.size() - p) break;
    es.push_back({s.substr(p, 4), p + 8, n - 8});
    p += n;
  }
  auto entry = [&](const char* t) -> const E* { for (auto& e : es) if (e.t == t) return &e; return nullptr; };
  for (const char* t : {"ic08", "ic13", "ic07", "ic14", "ic09", "ic12", "ic10", "icp6", "icp5", "ic11"})
    if (const E* e = entry(t); e && e->n > 8 && !s.compare(e->at, 4, "\x89PNG"))
      if (auto im = decodePic(s.substr(e->at, e->n))) return im;
  static const struct { const char *rgb, *mask; int side; } old[] = {{"it32", "t8mk", 128}, {"ih32", "h8mk", 48}, {"il32", "l8mk", 32}};
  for (auto& o : old) {
    const E *c = entry(o.rgb), *m = entry(o.mask);
    const size_t px = (size_t)(o.side * o.side);
    if (!c || !m || m->n < px) continue;
    std::string out;
    size_t p = c->at;
    const size_t end = c->at + c->n;
    if (o.side == 128) p += 4;
    if (c->n == px * 4) continue;  // unpacked: never seen
    while (p < end && out.size() < px * 3) {
      const unsigned k = (unsigned char)s[p++];
      if (k >= 128) { if (p < end) out.append(k - 125, s[p++]); }
      else { const size_t n = std::min<size_t>(k + 1, end - p); out.append(s, p, n); p += n; }
    }
    if (out.size() < px * 3) continue;
    SkBitmap b;
    if (!b.tryAllocPixels(SkImageInfo::Make(o.side, o.side, kRGBA_8888_SkColorType, kUnpremul_SkAlphaType))) return nullptr;
    auto* d = (unsigned char*)b.getPixels();
    for (size_t i = 0; i < px; ++i) {
      for (size_t k = 0; k < 3; ++k) d[i * 4 + k] = (unsigned char)out[k * px + i];
      d[i * 4 + 3] = (unsigned char)s[m->at + i];
    }
    b.setImmutable();
    return b.asImage();
  }
  return nullptr;
}
}  // namespace

// ================================================================================================= reading pictures
sk_sp<SkImage> decodePic(const std::string& s) {
  if (s.size() < 16) return nullptr;
  if (!s.compare(0, 4, "icns")) return decodeIcns(s);
  const auto data = SkData::MakeWithCopy(s.data(), s.size());
  SkCodec::Result r = SkCodec::kInvalidInput;
  std::unique_ptr<SkCodec> c = SkPngDecoder::IsPng(s.data(), s.size())    ? SkPngDecoder::Decode(data, &r)
                               : SkJpegDecoder::IsJpeg(s.data(), s.size()) ? SkJpegDecoder::Decode(data, &r)
                               : SkWebpDecoder::IsWebp(s.data(), s.size()) ? SkWebpDecoder::Decode(data, &r)
                               : SkIcoDecoder::IsIco(s.data(), s.size())   ? SkIcoDecoder::Decode(data, &r)
                                                                           : nullptr;
  if (!c || r != SkCodec::kSuccess) return nullptr;
  const SkISize d = c->dimensions();
  if (d.width() < 8 || d.height() < 8 || d.width() > kMaxSide || d.height() > kMaxSide) return nullptr;
  auto [im, res] = c->getImage(SkImageInfo::MakeN32Premul(d.width(), d.height()));
  return res == SkCodec::kSuccess ? im : nullptr;
}

sk_sp<SkImage> readRaw(const std::string& file) {
  const std::string s = bytesOf(u8(file));
  if (s.size() < 12 || s.compare(0, 4, "FNPX")) return nullptr;
  uint32_t w, h;
  std::memcpy(&w, s.data() + 4, 4);
  std::memcpy(&h, s.data() + 8, 4);
  if (w < 8 || h < 8 || w > (uint32_t)kMaxSide || h > (uint32_t)kMaxSide || s.size() != 12 + (size_t)w * h * 4) return nullptr;
  return SkImages::RasterFromPixmapCopy(SkPixmap(SkImageInfo::Make((int)w, (int)h, kRGBA_8888_SkColorType, kOpaque_SkAlphaType), s.data() + 12, w * 4));
}

bool plainImage(const SkImage* im) {
  const SkBitmap b = pixels(im);
  if (b.isNull()) return true;
  // how far the lights lie apart; a window that was not drawn yet is one colour, perhaps with a line or a few letters
  double sum = 0, sq = 0;
  int n = 0;
  for (int y = 0; y < b.height(); y += std::max(1, b.height() / 90))
    for (int x = 0; x < b.width(); x += std::max(1, b.width() / 120)) {
      const SkColor c = b.getColor(x, y);
      const double a = SkColorGetA(c) / 255.0;
      const double l = a * (0.3 * SkColorGetR(c) + 0.59 * SkColorGetG(c) + 0.11 * SkColorGetB(c)) + (1 - a) * 128;  // a clear place counts as grey: a black mark on nothing is a picture
      sum += l; sq += l * l; ++n;
    }
  const double m = sum / n;
  return std::sqrt(std::max(0.0, sq / n - m * m)) < 3.5;
}

// ================================================================================================= where to look
std::string plainName(const std::string& s) {
  std::string o;
  for (char c : lower(s)) if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) o += c;
  return o;
}

std::map<std::string, std::string> findApps(const std::vector<std::string>& folders) {
  std::map<std::string, std::string> out;
  std::function<void(const fs::path&, int)> walk = [&](const fs::path& dir, int depth) {
    std::error_code ec;
    for (auto& p : filesIn(dir)) {
      if (lower(str(p.extension())) == ".app") out.emplace(plainName(str(p.stem())), str(p));
      else if (depth < 3 && !p.has_extension() && fs::is_directory(p, ec) && !fs::is_symlink(p, ec)) walk(p, depth + 1);
    }
  };
  for (auto& f : folders) walk(u8(f), 0);
  return out;
}

std::string bundleIcon(const std::string& bundle) {
  const fs::path dir = u8(bundle);
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) return "";
  std::vector<fs::path> icons;
  for (auto& p : filesIn(dir / "Contents" / "Resources")) if (lower(str(p.extension())) == ".icns") icons.push_back(p);
  if (!icons.empty()) {
    const std::string plist = bytesOf(dir / "Contents" / "Info.plist");
    if (const size_t k = plist.find("CFBundleIconFile"); k != std::string::npos) {
      std::string named;
      if (const size_t a = plist.find("<string>", k); a != std::string::npos && plist.compare(0, 6, "bplist"))
        if (const size_t b = plist.find('<', a + 8); b != std::string::npos) named = plist.substr(a + 8, b - a - 8);
      for (auto& p : icons)
        if (!named.empty() ? str(p.filename()) == named || str(p.stem()) == named : plist.find(str(p.filename())) != std::string::npos) return bytesOf(p);
    }
    if (icons.size() == 1) return bytesOf(icons[0]);
  }
  for (auto& p : filesIn(dir)) if (lower(str(p.extension())) == ".ico") return bytesOf(p);  // Windows: "PlugIn.ico" beside desktop.ini
  return "";
}

RawPic findPic(const PicWant& w, const std::map<std::string, std::string>& apps) {
  const bool au = w.path.compare(0, 3, "au:") == 0;
  if (!au) {  // <class id>_snapshot.png, _snapshot_2.0x.png
    fs::path best;
    double scale = 0;
    for (auto& p : filesIn(u8(w.path) / "Contents" / "Resources" / "Snapshots")) {
      const std::string n = lower(str(p.filename()));
      if (n.size() < 45 || n.compare(32, 9, "_snapshot") || n.compare(n.size() - 4, 4, ".png")) continue;
      if (n.compare(0, 32, lower(w.uid)) && !w.alone) continue;
      const double k = n[41] == '_' ? std::atof(n.c_str() + 42) : 1;
      if (k > scale) { scale = k; best = p; }
    }
    if (scale > 0)
      if (std::string b = bytesOf(best); decodePic(b)) return {std::move(b), RawPic::Snapshot};
  }
  auto icon = [](std::string b) {
    const auto im = decodePic(b);
    return im && !plainImage(im.get()) ? RawPic{std::move(b), RawPic::Icon} : RawPic{};
  };
  // the maker's app of the same name has the better drawn logo: "Kontakt 8", "FabFilter Pro-Q 4"
  std::vector<std::string> names{plainName(w.name)};
  if (const std::string v = plainName(w.vendor); !v.empty()) {
    if (names[0].size() > v.size() && names[0].compare(0, v.size(), v) == 0) names.push_back(names[0].substr(v.size()));
    else names.push_back(v + names[0]);
  }
  for (auto& n : names)
    if (auto it = n.size() < 3 ? apps.end() : apps.find(n); it != apps.end())
      if (RawPic p = icon(bundleIcon(it->second)); p.kind) return p;
  return icon(au ? audioUnitIcon(w.path) : bundleIcon(w.path));
}

#ifndef __APPLE__
std::string audioUnitIcon(const std::string&) { return ""; }
#endif

// ================================================================================================= the worker
sk_sp<SkImage> fitPic(const sk_sp<SkImage>& im, int w, int h) { return fit(trimmed(im), w, h); }
bool writePicPng(const std::string& file, const SkImage* im) { return writePng(u8(file), im); }

struct PicWork::Shared {
  std::string dir;
  std::function<void()> wake;  // empty once the owner is gone
  mutable std::mutex m;
  std::condition_variable cv;
  struct Job { enum K { Look, Large, Shot } k; std::vector<PicWant> all; std::string type, file; std::function<bool()> take; std::shared_ptr<std::atomic<bool>> stop; };
  std::deque<Job> jobs;
  std::vector<PicGot> got;
  bool running = false, quit = false, taking = false;

  // ---- only the worker's thread
  struct Item {
    std::string stamp, hash, name, vendor;
    int kind = 0, shots = 0;  // RawPic::Kind
    std::string shotStamp;
    std::string why;  // "Take the missing pictures" got none: the reason, to be read in index.json
  };
  std::map<std::string, Item> items;
  std::vector<PicWant> list;
  bool read = false;

  bool quits() const { std::lock_guard<std::mutex> g(m); return quit; }
  fs::path file(const std::string& type, const char* what) const {
    std::string n = type;
    for (char& c : n) if (!std::isalnum((unsigned char)c)) c = '-';
    return u8(dir) / u8(n + what);
  }

  void readIndex() {
    if (read) return;
    read = true;
    std::error_code ec;
    fs::create_directories(u8(dir), ec);
    bool ok = false;
    const Json j = Json::parse(bytesOf(u8(dir) / "index.json"), &ok);
    if (!ok || j.getNum("look") != kLook) return;
    if (auto* l = j.find("items"))
      for (auto& [t, x] : l->o) items[t] = {x.get("stamp"), x.get("hash"), x.get("name"), x.get("vendor"), (int)x.getNum("kind"), (int)x.getNum("shots"), x.get("shotStamp"), x.get("why")};
  }
  void writeIndex() {
    Json l = Json::object();
    for (auto& [t, i] : items) {
      Json x = Json::object();
      x.set("stamp", Json(i.stamp)).set("hash", Json(i.hash)).set("name", Json(i.name)).set("vendor", Json(i.vendor)).set("kind", Json(i.kind))
          .set("shots", Json(i.shots)).set("shotStamp", Json(i.shotStamp));
      if (!i.why.empty()) x.set("why", Json(i.why));
      l.set(t, x);
    }
    Json j = Json::object();
    j.set("look", Json(kLook)).set("items", l);
    const fs::path p = u8(dir) / "index.json", tmp = u8(dir) / "index.json.tmp";
    { std::ofstream f(tmp, std::ios::binary); f << j.dump(true); }
    std::error_code ec;
    fs::rename(tmp, p, ec);
  }

  void give(std::vector<PicGot> v) {
    std::lock_guard<std::mutex> g(m);  // (the owner's destructor waits for this lock: wake never outlives it)
    if (quit) return;
    for (auto& x : v) got.push_back(std::move(x));
    if (wake) wake();
  }

  // which of its pictures a plug-in shows
  enum Use { UseNone, UseOwn, UseShared, UseShot };
  std::map<std::string, std::pair<std::set<std::string>, std::set<std::string>>> icons;  // hash -> makers, names
  void countIcons() {
    icons.clear();
    for (auto& w : list)
      if (auto it = items.find(w.type); it != items.end() && it->second.kind == RawPic::Icon) {
        auto& u = icons[it->second.hash];
        u.first.insert(plainName(w.vendor));
        std::string n = plainName(w.name);  // "FabFilter Pro-Q 4" as Audio Unit is "Pro-Q 4" as VST3
        if (const std::string v = plainName(w.vendor); n.size() > v.size() && n.compare(0, v.size(), v) == 0) n.erase(0, v.size());
        u.second.insert(n);
      }
  }
  Use use(const Item& i) const {
    if (i.kind == RawPic::Snapshot) return UseOwn;
    bool shared = false;
    if (i.kind == RawPic::Icon) {
      auto u = icons.find(i.hash);
      const bool everybody = u != icons.end() && u->second.first.size() > 1;  // the SDK's or macOS's own icon
      if (!everybody && (u == icons.end() || u->second.second.size() < 2)) return UseOwn;
      shared = !everybody;
    }
    return i.shots > 0 ? UseShot : shared ? UseShared : UseNone;
  }
  PicGot load(const std::string& type, bool large) const {
    PicGot g;
    g.type = type;
    auto it = items.find(type);
    if (it == items.end()) return g;
    const Item& i = it->second;
    const Use u = use(i);
    g.shots = i.shotStamp == i.stamp ? i.shots : 0;
    g.wantsShot = u != UseOwn;
    if (u == UseNone) return g;
    const auto im = decodePic(bytesOf(file(type, u == UseShot ? ".window.png" : ".png")));
    if (!im) return g;
    const bool window = u == UseShot || i.kind == RawPic::Snapshot;
    g.pic.kind = window ? PlugPic::Window : u == UseShared ? PlugPic::MakerLogo : PlugPic::Logo;
    g.pic.small = fit(im, dev::kPlugPicSmallW, dev::kPlugPicSmallH);
    if (large) g.pic.large = im->makeRasterImage();
    g.pic.back = backOf(g.pic.small.get(), window);
    return g;
  }

  void look(std::vector<PicWant> all) {
    readIndex();
    list = std::move(all);
    std::map<std::string, std::string> apps;
    bool haveApps = false, moved = false;
    for (auto& w : list) {
      if (quits()) return;
      auto it = items.find(w.type);
      if (it != items.end() && it->second.stamp == w.stamp) continue;
      if (!haveApps) {
        haveApps = true;
#ifdef __APPLE__
        std::vector<std::string> in{"/Applications"};
        if (const char* h = std::getenv("HOME"); h && *h) in.push_back(std::string(h) + "/Applications");
        apps = findApps(in);
#endif
      }
      Item& i = items[w.type];
      i.stamp = w.stamp; i.name = w.name; i.vendor = w.vendor;
      i.kind = RawPic::None;
      i.hash.clear();
      const RawPic p = findPic(w, apps);
      if (sk_sp<SkImage> im = p.kind ? decodePic(p.bytes) : nullptr) {
        if (p.kind == RawPic::Icon) im = trimmed(im);
        if (writePng(file(w.type, ".png"), fit(im, dev::kPlugPicW, dev::kPlugPicH).get())) { i.kind = p.kind; i.hash = hashOf(p.bytes); }
      }
      moved = true;
    }
    if (moved) writeIndex();
    countIcons();
    std::vector<PicGot> v;
    for (auto& w : list) {
      if (quits()) return;
      v.push_back(load(w.type, false));
    }
    give(std::move(v));
  }

  bool shot(const std::string& type, const std::string& from) {
    readIndex();
    const auto im = readRaw(from);
    std::error_code ec;
    fs::remove(u8(from), ec);
    auto it = items.find(type);
    if (it == items.end() || !im || plainImage(im.get()) || !writePng(file(type, ".window.png"), fit(im, dev::kPlugPicW, dev::kPlugPicH).get())) return false;
    Item& i = it->second;
    if (i.shotStamp != i.stamp) i.shots = 0;
    i.shotStamp = i.stamp;
    i.why.clear();
    ++i.shots;
    writeIndex();
    return true;
  }

  // the process that opened the plug-in leaves its reason beside the picture; without one it crashed or was stopped
  void failed(const std::string& type, const std::string& from, bool gave) {
    readIndex();
    const fs::path p = u8(from + ".txt");
    std::string why = bytesOf(p);
    std::error_code ec;
    fs::remove(p, ec);
    auto it = items.find(type);
    if (it == items.end()) return;
    it->second.why = !why.empty() ? why.substr(0, 200) : gave ? "the picture is empty" : "it crashed or took too long";
    writeIndex();
  }

  void run() {
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#elif defined(_WIN32)
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    for (;;) {
      Job j;
      {
        std::lock_guard<std::mutex> g(m);
        if (quit || jobs.empty()) { running = false; cv.notify_all(); return; }
        j = std::move(jobs.front());
        jobs.pop_front();
      }
      if (j.k == Job::Look) look(std::move(j.all));
      else if (j.k == Job::Large) give({load(j.type, true)});
      else {
        bool ok = true;
        if (j.take) {
          { std::lock_guard<std::mutex> g(m); taking = true; }
          ok = j.take();
          std::lock_guard<std::mutex> g(m);
          taking = false;
          if (quit) { running = false; cv.notify_all(); return; }
        }
        const bool gave = ok;
        ok = ok && shot(j.type, j.file);
        if (!ok && j.stop && *j.stop) {
          std::error_code ec;
          for (const char* e : {"", ".txt"}) fs::remove(u8(j.file + e), ec);
        } else if (!ok && j.take) failed(j.type, j.file, gave);
        if (!ok && !j.take) continue;
        PicGot g = load(j.type, ok);
        g.ended = (bool)j.take;
        give({std::move(g)});
      }
    }
  }
  static void add(const std::shared_ptr<Shared>& s, Job j) {
    std::lock_guard<std::mutex> g(s->m);
    s->jobs.push_back(std::move(j));
    if (s->running) return;
    s->running = true;
    std::thread([s] { s->run(); }).detach();  // (the destructor waits for it, but not for a file system that hangs)
  }
};

PicWork::PicWork(std::string dir, std::function<void()> wake) : fS(std::make_shared<Shared>()) {
  fS->dir = std::move(dir);
  fS->wake = std::move(wake);
}
PicWork::~PicWork() {
  std::unique_lock<std::mutex> l(fS->m);
  fS->quit = true;
  fS->wake = nullptr;
  fS->cv.wait_for(l, std::chrono::seconds(2), [&] { return !fS->running || fS->taking; });
}
void PicWork::look(std::vector<PicWant> all) { Shared::add(fS, {Shared::Job::Look, std::move(all), "", "", {}, {}}); }
void PicWork::large(const std::string& type) { Shared::add(fS, {Shared::Job::Large, {}, type, "", {}, {}}); }
void PicWork::shot(const std::string& type, const std::string& f) { Shared::add(fS, {Shared::Job::Shot, {}, type, f, {}, {}}); }
void PicWork::picture(const std::string& type, const std::string& f, std::function<bool()> take, std::shared_ptr<std::atomic<bool>> stop) {
  Shared::add(fS, {Shared::Job::Shot, {}, type, f, std::move(take), std::move(stop)});
}
std::vector<PicGot> PicWork::take() {
  std::lock_guard<std::mutex> g(fS->m);
  return std::exchange(fS->got, {});
}
bool PicWork::idle() const { std::lock_guard<std::mutex> g(fS->m); return !fS->running; }
bool PicWork::wait(double s) {
  std::unique_lock<std::mutex> l(fS->m);
  return fS->cv.wait_for(l, std::chrono::duration<double>(s), [&] { return !fS->running; });
}

}  // namespace fn::plug
