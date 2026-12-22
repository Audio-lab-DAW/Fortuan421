// Fortuan Native (task NUI stage 10): Standard MIDI File writer / small reader (see midi_file.h).
#include "pianoroll/midi_file.h"

#include <algorithm>
#include <cmath>

namespace fn::pr {

namespace {
constexpr int TPQ = 480;
void be32(std::string& o, uint32_t v) { for (int i = 3; i >= 0; --i) o += char((v >> (8 * i)) & 0xff); }
void be16(std::string& o, uint32_t v) { o += char((v >> 8) & 0xff); o += char(v & 0xff); }
void vlq(std::string& o, uint32_t v) {
  char b[5];
  int n = 0;
  b[n++] = char(v & 0x7f);
  while (v >>= 7) b[n++] = char((v & 0x7f) | 0x80);
  while (n--) o += b[n];
}
struct Ev { uint32_t t; int order; std::string bytes; };
std::string chunk(const std::vector<Ev>& in, const std::string& name) {
  std::vector<Ev> ev = in;
  std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) { return a.t < b.t || (a.t == b.t && a.order < b.order); });
  std::string d;
  if (!name.empty()) { vlq(d, 0); d += "\xff\x03"; vlq(d, (uint32_t)name.size()); d += name; }
  uint32_t last = 0;
  for (const Ev& e : ev) { vlq(d, e.t - last); last = e.t; d += e.bytes; }
  vlq(d, 0);
  d += std::string("\xff\x2f\x00", 3);
  std::string o = "MTrk";
  be32(o, (uint32_t)d.size());
  return o + d;
}
}  // namespace

std::string midiFile(const song::Song& s, const std::vector<std::string>& ids) {
  std::vector<std::string> trks;
  int count = 0;
  for (size_t ti = 0; ti < s.tracks.size(); ++ti) {
    const song::Track& t = s.tracks[ti];
    std::vector<Ev> ev;
    int ch = (int)(trks.size() % 16);
    if (ch == 9) ch = 10;  // keep channel 10 for drums out of the way
    for (const song::Clip& c : t.clips) {
      if (!c.midi || c.mute) continue;
      if (!ids.empty() && std::find(ids.begin(), ids.end(), c.id) == ids.end()) continue;
      for (const auto& n : s.clipNotes(c.id)) {
        if (n.m) continue;
        double a = std::max(n.s, c.off), b = std::min(n.s + n.l, c.off + c.len);
        if (b <= a) continue;
        double sb = c.start + (a - c.off), eb = c.start + (b - c.off);
        uint32_t t0 = (uint32_t)std::lround(sb * TPQ), t1 = std::max(t0 + 1, (uint32_t)std::lround(eb * TPQ));
        int v = std::clamp((int)std::lround(n.v * 127), 1, 127);
        ev.push_back({t0, 1, {char(0x90 | ch), char(n.p), char(v)}});
        ev.push_back({t1, 0, {char(0x80 | ch), char(n.p), char(0)}});
        ++count;
      }
    }
    if (!ev.empty()) trks.push_back(chunk(ev, t.name));
  }
  if (!count) return "";
  // the tempo track
  std::vector<Ev> te;
  auto tempo = [&](double beat, double bpm) {
    const uint32_t us = std::min<uint32_t>(0xffffff, (uint32_t)std::lround(60e6 / std::max(1.0, bpm)));
    te.push_back({(uint32_t)std::lround(beat * TPQ), 0, {char(0xff), char(0x51), char(3), char((us >> 16) & 0xff), char((us >> 8) & 0xff), char(us & 0xff)}});
  };
  const std::vector<song::TempoPt>& T = s.tempo.pts;
  for (size_t i = 0; i < T.size(); ++i) {
    if (!T[i].ramp || i + 1 >= T.size()) { tempo(T[i].b, T[i].bpm); continue; }
    // a glide: the format only knows jumps, so steps whose length in time is the glide's own
    const double L = T[i + 1].b - T[i].b;
    const int k = std::max(1, (int)std::ceil(L * 4 - 1e-9));
    for (int j = 0; j < k; ++j) {
      const double a = T[i].b + L * j / k, b = T[i].b + L * (j + 1) / k;
      tempo(a, (b - a) * 60 / s.tempo.span(a, b));
    }
  }
  for (const song::SigPt& g : s.sigs.list)
    te.push_back({(uint32_t)std::lround(g.b * TPQ), 1, {char(0xff), char(0x58), char(4), char(g.n), char(std::clamp((int)std::lround(std::log2(std::max(1, g.d))), 0, 7)), char(24), char(8)}});
  std::string o = "MThd";
  be32(o, 6);
  be16(o, 1);
  be16(o, (uint32_t)trks.size() + 1);
  be16(o, TPQ);
  o += chunk(te, s.name);
  for (auto& t : trks) o += t;
  return o;
}

std::vector<MidiNote> readMidi(const std::string& b, double* bpm, MidiTime* time) {
  std::vector<MidiNote> r;
  auto u8 = [&](size_t i) { return i < b.size() ? (uint8_t)b[i] : 0; };
  if (b.size() < 14 || b.compare(0, 4, "MThd")) return r;
  int ntr = u8(10) << 8 | u8(11), tpq = u8(12) << 8 | u8(13);
  if (tpq <= 0 || (tpq & 0x8000)) return r;  // frames instead of beats: no song position to read
  MidiTime tm;
  size_t p = 14;
  for (int tr = 0; tr < ntr && p + 8 <= b.size(); ++tr) {
    uint32_t len = u8(p + 4) << 24 | u8(p + 5) << 16 | u8(p + 6) << 8 | u8(p + 7);
    size_t q = p + 8, end = std::min(b.size(), q + len);
    uint32_t t = 0;
    uint8_t run = 0;
    std::vector<std::pair<int, uint32_t>> on[128];
    while (q < end) {
      uint32_t d = 0;
      while (q < end) { uint8_t c = u8(q++); d = d << 7 | (c & 0x7f); if (!(c & 0x80)) break; }
      t += d;
      uint8_t st = u8(q);
      if (st & 0x80) ++q; else st = run;
      if (st == 0xff) {
        uint8_t ty = u8(q++);
        uint32_t l = 0;
        while (q < end) { uint8_t c = u8(q++); l = l << 7 | (c & 0x7f); if (!(c & 0x80)) break; }
        if (ty == 0x51 && l >= 3) {
          const int us = u8(q) << 16 | u8(q + 1) << 8 | u8(q + 2);
          if (us > 0) tm.tempo.push_back({t / double(tpq), 60e6 / us, false, 0});
        }
        if (ty == 0x58 && l >= 2 && u8(q) > 0 && u8(q + 1) <= 6) tm.sigs.push_back({t / double(tpq), u8(q), 1 << u8(q + 1), 0});
        q += l;
        continue;
      }
      run = st;
      uint8_t k = u8(q), v = u8(q + 1);
      q += (st & 0xf0) == 0xc0 || (st & 0xf0) == 0xd0 ? 1 : 2;
      if ((st & 0xf0) == 0x90 && v) on[k & 127].push_back({v, t});
      else if (((st & 0xf0) == 0x80 || (st & 0xf0) == 0x90) && !on[k & 127].empty()) {
        auto [vel, t0] = on[k & 127].front();
        on[k & 127].erase(on[k & 127].begin());
        r.push_back({tr, t0 / double(tpq), (t - t0) / double(tpq), k, vel});
      }
    }
    p = p + 8 + len;
  }
  auto byBeat = [](const auto& x, const auto& y) { return x.b < y.b; };
  std::stable_sort(tm.tempo.begin(), tm.tempo.end(), byBeat);
  std::stable_sort(tm.sigs.begin(), tm.sigs.end(), byBeat);
  if (!tm.tempo.empty() && tm.tempo[0].b > 0) tm.tempo.insert(tm.tempo.begin(), {0, 120, false, 0});  // the format's own defaults
  if (!tm.sigs.empty() && tm.sigs[0].b > 0) tm.sigs.insert(tm.sigs.begin(), {0, 4, 4, 0});
  if (bpm && !tm.tempo.empty()) *bpm = tm.tempo[0].bpm;
  if (time) *time = std::move(tm);
  return r;
}

}  // namespace fn::pr
