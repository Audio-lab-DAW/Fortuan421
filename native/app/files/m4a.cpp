#include "files/m4a.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string_view>

#include "neaacdec.h"

namespace fn::files {
namespace {
using View = std::string_view;

uint64_t be(View b, size_t at, int n) {  // 0 past the end: a cut file gives empty tables, never a read outside
  uint64_t v = 0;
  if (at + (size_t)n > b.size()) return 0;
  for (int i = 0; i < n; ++i) v = v << 8 | (uint8_t)b[at + (size_t)i];
  return v;
}

// calls f(type, content) for each box in `b`, until it returns false
template <class F> void boxes(View b, F f) {
  size_t at = 0;
  while (at + 8 <= b.size()) {
    uint64_t n = be(b, at, 4);
    size_t head = 8;
    if (n == 1) { n = be(b, at + 8, 8); head = 16; }
    else if (n == 0) n = b.size() - at;
    if (n < head || n > b.size() - at) return;
    if (!f(b.substr(at + 4, 4), b.substr(at + head, (size_t)n - head))) return;
    at += (size_t)n;
  }
}
View box(View b, std::initializer_list<const char*> path) {
  for (const char* p : path) {
    View got;
    boxes(b, [&](View t, View c) { if (t != p) return true; got = c; return false; });
    b = got;
  }
  return b;
}

struct Track {
  std::string codec, config;         // "mp4a", ...; the decoder's set-up bytes
  std::vector<View> packets;
  double scale = 0;                  // time steps a second
  double skip = 0, len = -1;         // seconds of the encoder's silence at the start, of real sound (-1 = not said)
};

std::string decoderConfig(View es) {  // esds: descriptors inside each other, 3 > 4 > 5
  size_t at = 4;
  while (at + 2 <= es.size()) {
    const int tag = (uint8_t)es[at++];
    size_t n = 0;
    for (int i = 0; i < 4 && at < es.size(); ++i) {
      const uint8_t c = (uint8_t)es[at++];
      n = n << 7 | (c & 0x7f);
      if (!(c & 0x80)) break;
    }
    if (tag == 3) {
      const int f = (int)be(es, at + 2, 1);
      at += 3;
      if (f & 0x80) at += 2;
      if (f & 0x40) at += 1 + (size_t)be(es, at, 1);
      if (f & 0x20) at += 2;
    } else if (tag == 4) at += 13;
    else if (tag == 5) return at <= es.size() ? std::string(es.substr(at, n)) : std::string();
    else at += n;
  }
  return {};
}

bool readTrack(View file, View trak, double movieScale, Track& t) {
  const View mdia = box(trak, {"mdia"});
  if (box(mdia, {"hdlr"}).size() < 12 || box(mdia, {"hdlr"}).substr(8, 4) != "soun") return false;
  const View mdhd = box(mdia, {"mdhd"}), stbl = box(mdia, {"minf", "stbl"}), stsd = box(stbl, {"stsd"});
  t.scale = (double)be(mdhd, be(mdhd, 0, 1) == 1 ? 20 : 12, 4);
  if (stsd.size() < 16) return false;
  const View entry = stsd.substr(8, std::min<size_t>((size_t)be(stsd, 8, 4), stsd.size() - 8));
  t.codec = entry.size() >= 8 ? std::string(entry.substr(4, 4)) : "";
  const int qt = (int)be(entry, 16, 2);  // QuickTime's longer headers
  const size_t head = 36 + (qt == 1 ? 16 : qt == 2 ? 36 : 0);
  if (entry.size() > head) {
    View es = box(entry.substr(head), {"esds"});
    if (es.empty()) es = box(entry.substr(head), {"wave", "esds"});
    t.config = decoderConfig(es);
  }
  // where each packet is
  const View stsz = box(stbl, {"stsz"}), stsc = box(stbl, {"stsc"});
  View stco = box(stbl, {"stco"});
  const bool wide = stco.empty();
  if (wide) stco = box(stbl, {"co64"});
  const uint64_t one = be(stsz, 4, 4), count = be(stsz, 8, 4), chunks = be(stco, 4, 4), rows = be(stsc, 4, 4);
  uint64_t k = 0, row = 0;
  for (uint64_t c = 0; c < chunks && k < count && 8 + (c + 1) * (wide ? 8 : 4) <= stco.size(); ++c) {
    while (row + 1 < rows && 8 + (row + 2) * 12 <= stsc.size() && be(stsc, 8 + (size_t)(row + 1) * 12, 4) <= c + 1) ++row;
    uint64_t at = be(stco, 8 + (size_t)c * (wide ? 8 : 4), wide ? 8 : 4);
    for (uint64_t n = be(stsc, 12 + (size_t)row * 12, 4); n && k < count; --n, ++k) {
      if (!one && 12 + (k + 1) * 4 > stsz.size()) return !t.packets.empty();
      const uint64_t size = one ? one : be(stsz, 12 + (size_t)k * 4, 4);
      if (at > file.size() || size > file.size() - at || !size) return !t.packets.empty();
      t.packets.push_back(file.substr((size_t)at, (size_t)size));
      at += size;
    }
  }
  // the edit list says which part is sound (an empty edit before it is a pause, left out)
  const View elst = box(trak, {"edts", "elst"});
  const bool e64 = be(elst, 0, 1) == 1;
  const size_t es = e64 ? 20 : 12;
  for (uint64_t i = 0; i < be(elst, 4, 4) && 8 + (i + 1) * es <= elst.size(); ++i) {
    const size_t at = 8 + (size_t)i * es;
    const int64_t start = e64 ? (int64_t)be(elst, at + 8, 8) : (int32_t)be(elst, at + 4, 4);
    if (start < 0) continue;
    if (t.scale > 0) t.skip = (double)start / t.scale;
    const double d = (double)be(elst, at, e64 ? 8 : 4);
    if (movieScale > 0 && d > 0) t.len = d / movieScale;
    break;
  }
  return !t.packets.empty();
}

// iTunes' own note: " 00000000 00000840 000001CA 00000000003F31F6 ...": silence before, silence after, samples of sound
bool itunesGap(View moov, double& skip, double& len) {
  View ilst;
  View meta = box(moov, {"udta", "meta"});
  if (meta.size() > 4) ilst = box(meta.substr(4), {"ilst"});
  bool ok = false;
  boxes(ilst, [&](View t, View c) {
    if (t != "----") return true;
    const View name = box(c, {"name"}), data = box(c, {"data"});
    if (name.size() < 5 || name.substr(4) != "iTunSMPB" || data.size() < 9) return true;
    const std::string s(data.substr(8));
    unsigned long long a = 0, b = 0, z = 0, n = 0;
    ok = std::sscanf(s.c_str(), " %llx %llx %llx %llx", &a, &b, &z, &n) == 4 && n > 0;
    if (ok) { skip = (double)b; len = (double)n; }
    return false;
  });
  return ok;
}

struct Closer { void operator()(void* h) const { NeAACDecClose(h); } };
}  // namespace

bool isM4a(const std::string& b) {
  if (b.size() >= 12 && b.compare(4, 4, "ftyp") == 0) return true;
  return b.size() >= 8 && (uint8_t)b[0] == 0xFF && ((uint8_t)b[1] & 0xF6) == 0xF0;  // an ADTS frame
}

bool readM4a(const std::string& b, int64_t maxFrames, std::vector<float>& left, std::vector<float>& right, double& sr, int64_t& total, std::string& err) {
  left.clear();
  right.clear();
  const View file(b);
  const bool mp4 = b.size() >= 12 && b.compare(4, 4, "ftyp") == 0;
  err = "the M4A file could not be read";
  Track t;
  double gapSkip = 0, gapLen = 0;
  bool gap = false;
  if (mp4) {
    const View moov = box(file, {"moov"}), mvhd = box(moov, {"mvhd"});
    const double movie = (double)be(mvhd, be(mvhd, 0, 1) == 1 ? 20 : 12, 4);
    bool found = false;
    boxes(moov, [&](View type, View c) {
      if (type == "trak") { Track q; if (readTrack(file, c, movie, q)) { t = std::move(q); found = true; } }
      return !found;
    });
    if (!found) { err = "there is no sound in this M4A file that can be read"; return false; }
    if (t.codec == "alac") { err = "M4A files with Apple Lossless sound cannot be read yet. Save it as WAV, AIFF or FLAC first"; return false; }
    if (t.codec == "drms") { err = "this M4A file is copy-protected"; return false; }
    if (t.codec != "mp4a" || t.config.empty()) return false;
    gap = itunesGap(moov, gapSkip, gapLen);
  }

  std::unique_ptr<void, Closer> dec(NeAACDecOpen());
  if (!dec) return false;
  NeAACDecConfigurationPtr cfg = NeAACDecGetCurrentConfiguration(dec.get());
  cfg->outputFormat = FAAD_FMT_FLOAT;
  cfg->downMatrix = 1;  // surround becomes stereo
  if (!NeAACDecSetConfiguration(dec.get(), cfg)) return false;
  unsigned long rate = 0;
  unsigned char ch = 0;
  size_t at = 0;
  if (mp4) {
    if (NeAACDecInit2(dec.get(), (unsigned char*)t.config.data(), (unsigned long)t.config.size(), &rate, &ch) < 0) return false;
  } else {
    const long used = NeAACDecInit(dec.get(), (unsigned char*)b.data(), (unsigned long)std::min<size_t>(b.size(), 1 << 20), &rate, &ch);
    if (used < 0) return false;
    at = (size_t)used;
  }
  if (!rate || !ch) return false;
  sr = (double)rate;

  // The decoder says nothing for its first packet; that time counts in the file's own numbers. `drop` = frames still to leave out.
  int64_t drop = -1, want = -1, seen = 0;
  size_t packet = 0, frame = 0;
  int bad = 0;
  const size_t packets = mp4 ? t.packets.size() : SIZE_MAX;
  while (packet < packets && (int64_t)left.size() < maxFrames && (want < 0 || (int64_t)left.size() < want)) {
    View p = mp4 ? t.packets[packet] : file.substr(std::min(at, b.size()), 1 << 16);
    if (p.empty()) break;
    NeAACDecFrameInfo in{};
    const float* s = (const float*)NeAACDecDecode(dec.get(), &in, (unsigned char*)p.data(), (unsigned long)p.size());
    ++packet;
    if (!mp4) {
      if (in.error || !in.bytesconsumed) break;
      at += in.bytesconsumed;
    }
    if (in.error && ++bad > 16) break;  // one damaged packet is a click, a row of them is not sound
    if (in.error || !s || !in.samples || !in.channels) continue;
    bad = 0;
    const size_t c = in.channels, n = in.samples / c;
    if (!frame) {
      frame = n;
      if (in.samplerate) sr = (double)in.samplerate;
      const double base = t.scale > 0 ? t.scale : sr;
      double skip = t.skip, len = t.len;
      if (gap) { skip = gapSkip / base; len = gapLen / base; }
      const bool said = gap || t.skip > 0;
      drop = said ? (int64_t)std::llround(skip * sr) - (int64_t)n : 0;
      if (said && len > 0) want = (int64_t)std::llround(len * sr);
      if (drop < 0) {  // the file wants part of the packet the decoder kept to itself
        left.assign((size_t)-drop, 0.f);
        if (c > 1) right.assign((size_t)-drop, 0.f);
        drop = 0;
      }
    }
    seen += (int64_t)n;
    const size_t from = (size_t)std::min<int64_t>(drop, (int64_t)n);
    drop -= (int64_t)from;
    for (size_t i = from; i < n; ++i) {
      left.push_back(s[i * c]);
      if (!right.empty() || c > 1) { right.resize(left.size() - 1, 0.f); right.push_back(c > 1 ? s[i * c + 1] : s[i * c]); }
    }
  }
  if (left.empty() || !seen) return false;
  if (want < 0) total = mp4 ? std::max<int64_t>((int64_t)left.size(), (int64_t)(t.packets.size() - 1) * (int64_t)frame) : (int64_t)left.size();
  else total = want;
  const int64_t end = std::min(maxFrames, want < 0 ? maxFrames : want);
  if ((int64_t)left.size() > end) {
    left.resize((size_t)end);
    if (!right.empty()) right.resize((size_t)end);
  }
  if ((int64_t)left.size() < maxFrames) total = (int64_t)left.size();  // all of it was read
  err.clear();
  return true;
}

}  // namespace fn::files
