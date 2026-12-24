// Fortuan Native: Sing's picture (24 Dec 2026), the same touch engine as the other effects' (fx_pics3.cpp).
// While it listens: the voice of the last seconds, the notes it plays with their harmony, how loud it is against the Gate. While
// it does not: the same for a made-up voice, found by the engine's own note finder, so every dial shows what it does. In Drums
// mode the pads take the place of the notes.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "devices/inst_pics_kit.h"
#include "devices/inst_sound.h"
#include "devices/mouth_kit.h"
#include "devices/voice.h"
#include "scene.h"

namespace fn::dev {
using namespace pic;
using namespace pic::fxc;

namespace {
int gVoiceLo = 48;  // the lowest note shown while it listens: the rows follow the voice, an octave at a time
constexpr int kVoiceRows = 25;
struct Beat { double t; int pad; double db; };  // an example of beatboxing: kick, hats, snare and one soft hit
constexpr Beat kBeats[] = {{.12, 0, -14}, {.5, 2, -24}, {.88, 1, -16}, {1.26, 2, -26}, {1.45, 0, -36}, {1.64, 0, -17}, {2.02, 3, -22}, {2.4, 1, -13}, {2.68, 6, -20}};

struct SungBox {
  float L = 26, R, T = 23, B, sT, sB;
  bool drums, keyed;            // keyed: the song has a key and something here uses it
  int mask, root, oct, lo = 0, hi = 1;
  double gate, vel, rel, hlev, span;
  std::string harm;
  sound::SungLine line;
  SungBox(const DeviceDef& d, const DeviceState& s, SkSize z, const VoiceLive* mic) {
    V v{d, s};
    R = z.width() - 9; sB = z.height() - 9; sT = sB - 40; B = sT - 9;
    drums = v.text("mode", "melody") == "drums";
    harm = drums ? "off" : v.text("harm", "off");
    mask = picKeyRoot() < 0 ? 0 : fm::scene::scaleBits(picKeyScale());
    root = mask ? picKeyRoot() : 0;
    keyed = mask && !drums && (v.text("key", "free") == "project" || (harm != "off" && harm != "8dn"));
    oct = (int)std::lround(clampd(v("oct"), -2, 2));
    gate = clampd(v("gate", -48), -70, -20); vel = clampd(v("vel", 100), 0, 100) / 100; rel = clampd(v("rel", 60), 30, 300); hlev = clampd(v("hlev", 70), 0, 100) / 100;
    span = mic ? 4 : 3;
    if (drums) return;
    if (mic) {
      lo = gVoiceLo + std::min(0, 12 * oct) - (harm == "8dn" ? 12 : harm == "3dn" ? 4 : 0);
      hi = gVoiceLo + kVoiceRows + std::max(0, 12 * oct) + (harm == "3" || harm == "35" || harm == "chord" ? 7 : 0);
      return;
    }
    line = sound::sungLine(s.v, s.s, mask, root);
    double a = 200, b = 0;
    for (float p : line.pitch) if (p > 0) { a = std::min(a, (double)p); b = std::max(b, (double)p); }
    for (auto& n : line.notes) for (int q : with(n.p + 12 * oct, true)) { a = std::min(a, (double)q); b = std::max(b, (double)q); }
    lo = (int)std::floor(a) - 2;
    hi = std::max((int)std::ceil(b) + 3, lo + 20);
  }
  float x(double t) const { return L + (R - L) * (float)(t / span); }
  float y(double p) const { return B - (B - T) * (float)((p - lo) / (hi - lo)); }
  float row() const { return (B - T) / (float)(hi - lo); }
  float ly(double db) const { return sB - (sB - sT) * (float)clampd((db + 76) / 68, 0, 1); }
  float vy(double v) const { return sB - (sB - sT) * (float)clampd(v, 0, 1); }
  float lane(int pad) const { return T + (B - T) * ((float)pad + .5f) / mouth::kPads; }
  SkRect word(int i) const { static constexpr float X[4] = {8, 62, 156, 288}; return SkRect::MakeLTRB(X[i], 1, X[i + 1] - 3, 19); }  // Mode, the key, the harmony
  bool in(int p) const { return !mask || ((mask >> ((((p - root) % 12) + 12) % 12)) & 1); }
  int step(int q, int n) const {  // n notes of the key up or down (midi::Sing::step)
    int b = q;
    for (int i = 0; i < 12 && !in(b); ++i) --b;
    for (int k = 0; k < std::abs(n); ++k) { b += n > 0 ? 1 : -1; for (int i = 0; i < 12 && !in(b); ++i) b += n > 0 ? 1 : -1; }
    return b;
  }
  std::vector<int> with(int q, bool itself = false) const {  // the harmony of a played note; the song's chords stand here as third and fifth, which play where it has none
    std::vector<int> o;
    if (itself) o.push_back(q);
    if (harm == "3" || harm == "35" || harm == "chord") o.push_back(mask ? step(q, 2) : q + 4);
    if (harm == "35" || harm == "chord") o.push_back(mask ? step(q, 4) : q + 7);
    if (harm == "3dn") o.push_back(mask ? step(q, -2) : q - 3);
    if (harm == "8dn") o.push_back(q - 12);
    return o;
  }
  double loud(double v) const { return .85 * (1 - vel) + vel * v; }                                            // Loudness: 0 = every note the same
  double hitVel(double db) const { return loud(std::clamp(.35 + .65 * (db + 42) / 30, .3, 1.)); }              // as the hits' ear without taught pads
  size_t held() const {  // the note that shows the Release: the last one before the voice rests longest
    size_t k = 0;
    for (size_t i = 0; i < line.notes.size(); ++i) if (line.notes[i].t0 < 1.98 && line.notes[i].t1 > 1.6) k = i;
    return k;
  }
};
std::string singSays(const DeviceDef& d, const DeviceState& s, const char* key) {
  const std::string v = V{d, s}.text(key, "");
  if (const ChoiceDef* q = d.choice(key)) {
    for (auto& [id, name] : q->opts) if (id == v) return name;
    if (!q->opts.empty()) return q->opts[0].second;
  }
  return v;
}
std::string keyWords(const SungBox& M, const std::string& key) {
  if (key != "project") return "Any note";
  if (!M.mask) return "Song has no key";
  static const char* const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  return std::string(N[M.root % 12]) + " " + picKeyScale();
}

void singFxPaint(SkCanvas* c, SkSize z, const PicArgs& a, const PicUi&) {
  const VoiceLive* mic = a.voice && a.voice->on ? a.voice : nullptr;
  V v{a.d, a.s};
  if (!a.thumb) {
    const std::string range = v.text("range", "mid");
    if (!mic) gVoiceLo = range == "low" ? 36 : range == "high" ? 65 : 48;
    else if (!mic->sung.empty() && mic->sung.back().raw > 0) {
      while (mic->sung.back().raw < gVoiceLo) gVoiceLo -= 12;
      while (mic->sung.back().raw >= gVoiceLo + kVoiceRows) gVoiceLo += 12;
    }
  }
  const SungBox M(a.d, a.s, z, mic);
  const SkColor col = a.col, bar = withAlpha(col, .95f);
  // ---- its three choices in words
  auto word = [&](int i, const std::string& s, SkColor k, bool bold) { c->save(); c->clipRect(M.word(i)); text(c, a, s, M.word(i).left(), 13, k, 9.5f, 0, bold); c->restore(); };
  word(0, M.drums ? "Drums" : "Melody", col, true);
  if (M.drums) text(c, a, "beatbox plays the drum pads", M.word(1).left(), 13, white(.55f), 9.5f);
  else {
    word(1, keyWords(M, v.text("key", "free")), withAlpha(kSoft, .95f), false);
    word(2, M.harm == "off" ? "No harmony" : singSays(a.d, a.s, "harm"), M.harm == "off" ? white(.45f) : withAlpha(kAmber, .95f), false);
  }
  const auto now = [&](double t) { return M.x(M.span - (mic->now - t)); };  // a moment of the last seconds
  // ---- the strip below: how loud the voice is, the Gate over it
  c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(M.L, M.sT, M.R, M.sB), 3, 3), fill(white(.035f)));
  c->save();
  c->clipRect(SkRect::MakeLTRB(M.L, M.sT, M.R, M.sB));
  {
    SkPathBuilder p;
    bool any = false;
    float x0 = M.L, x1 = M.L;
    auto add = [&](float x, double db) { if (any) p.lineTo(x, M.ly(db)); else { p.moveTo(x, M.ly(db)); x0 = x; } any = true; x1 = x; };
    if (mic) for (const auto& q : mic->sung) add(now(q.t), q.db);
    else if (!M.drums) for (size_t i = 0; i < M.line.level.size(); i += 4) add(M.x((double)i * sound::SungLine::kStep), M.line.level[i]);
    else for (int i = 0; i <= 300; ++i) {
      const double t = i * .01;
      double db = -66 + 1.5 * std::sin(t * 31);
      for (auto& q : kBeats) if (t >= q.t) db = std::max(db, q.db - (t - q.t) * (q.pad == 3 ? 130 : 330));
      add(M.x(t), db);
    }
    if (any) {
      const SkPath l = p.snapshot();
      p.lineTo(x1, M.sB).lineTo(x0, M.sB).close();
      const SkPath under = p.detach();
      c->drawPath(under, fill(white(.1f)));
      c->save();
      c->clipRect(SkRect::MakeLTRB(M.L, M.sT, M.R, M.ly(M.gate)));  // over the Gate it is heard
      c->drawPath(under, fill(withAlpha(col, .38f)));
      c->restore();
      c->drawPath(l, stroke(white(.42f), 1));
    }
  }
  c->restore();
  hline(c, M.ly(M.gate), M.L, M.R, stroke(withAlpha(kAmber, .9f), 1));
  auto strength = [&](float x, double vel, bool lead) {  // how hard a note is played
    const float y = M.vy(vel);
    vline(c, x, y, M.sB, stroke(withAlpha(lead ? col : kAmber, lead ? .9f : .8f), 1.4f));
    c->drawCircle(x + .5f, y, 2.2f, fill(lead ? bar : withAlpha(kAmber, .95f)));
  };
  // ---- Drums: a row for each pad
  if (M.drums) {
    for (int i = 0; i < mouth::kPads; ++i) {
      hline(c, M.lane(i), M.L + 34, M.R, stroke(white(.07f), 1));
      const std::string n = mouth::name(i);
      text(c, a, n, 8, M.lane(i) + 3, white(mic && !mic->hits.empty() && mic->hits.back().pad == i && mic->now - mic->hits.back().t < .25 ? 1.f : .5f), 8.5f);
    }
    auto hit = [&](float x, int pad, double vel, float alpha) {
      if (x < M.L + 36) return;
      c->drawCircle(x, M.lane(pad), 2.5f + 4 * (float)vel, fill(withAlpha(col, alpha)));
    };
    if (mic) for (const auto& h : mic->hits) { if (mic->now - h.t < M.span) { hit(now(h.t), h.pad, h.vel, .95f); strength(now(h.t), h.vel, true); } }
    else for (auto& q : kBeats) if (q.db > M.gate) { hit(M.x(q.t), q.pad, M.hitVel(q.db), .85f); strength(M.x(q.t), M.hitVel(q.db), true); }
    if (!mic) text(c, a, "an example: press Listen and beatbox", M.R, M.B + 6, white(.38f), 8.5f, 2);
    return;
  }
  // ---- Melody: the notes of the key, the voice, what is played
  const float rh = M.row();
  for (int p = M.lo; p < M.hi; ++p) {
    if (M.keyed && M.in(p)) c->drawRect(SkRect::MakeLTRB(M.L, M.y(p + .5), M.R, M.y(p - .5) - .5f), fill(p % 12 == M.root ? withAlpha(col, .13f) : white(.035f)));
    if (p % 12) continue;
    if (!M.keyed) hline(c, M.y(p), M.L, M.R, stroke(white(.09f), 1));
    if (p > M.lo) text(c, a, noteName(p), 8, M.y(p) + 3, white(.4f), 8);
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(M.L, M.T - 2, M.R, M.B + 1));
  const float th = std::clamp(rh * .9f, 2.4f, 6.f);
  auto note = [&](float x0, float x1, int p, SkColor k) { c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(x0, M.y(p) - th / 2, std::max(x1, x0 + 1.5f), M.y(p) + th / 2), 1.5f, 1.5f), fill(k)); };
  auto voice = [&](auto&& at) {  // at(i, x, pitch): false = the end
    SkPathBuilder b;
    bool down = false;
    float x = 0;
    double m = 0;
    for (size_t i = 0; at(i, x, m); ++i) {
      if (!(m > 0)) { down = false; continue; }
      if (down) b.lineTo(x, M.y(m)); else b.moveTo(x, M.y(m));
      down = true;
    }
    return b.detach();
  };
  if (mic) {
    const auto& S = mic->sung;
    for (size_t i = 0, k; i < S.size(); i = k) {
      for (k = i + 1; k < S.size() && S[k].out == S[i].out && S[k].no == S[i].no; ++k) {}
      if (S[i].out <= 0) continue;
      const float x0 = now(S[i].t), x1 = k < S.size() ? now(S[k].t) : M.R;
      for (float w : S[i].with) if (w > 0) note(x0, x1, (int)w, withAlpha(kAmber, .6f));
      note(x0, x1, (int)S[i].out, bar);
      c->restore();
      strength(x0, S[i].vel, true);
      c->save();
      c->clipRect(SkRect::MakeLTRB(M.L, M.T - 2, M.R, M.B + 1));
    }
    c->drawPath(voice([&](size_t i, float& x, double& m) { if (i >= S.size()) return false; x = now(S[i].t); m = S[i].raw; return true; }), stroke(white(.75f), 1.2f));
  } else {
    for (auto& n : M.line.notes) {
      const int p = n.p + 12 * M.oct;
      for (int q : M.with(p)) note(M.x(n.t0), M.x(n.t1), q, withAlpha(kAmber, .25f + .5f * (float)M.hlev));
      note(M.x(n.voiceEnd), M.x(n.t1), p, withAlpha(col, .45f));  // the Release: on after the voice stopped
      note(M.x(n.t0), M.x(n.voiceEnd), p, bar);
    }
    const size_t N = M.line.pitch.size();
    c->drawPath(voice([&](size_t i, float& x, double& m) { if (i * 2 >= N) return false; x = M.x((double)(i * 2) * sound::SungLine::kStep); m = M.line.pitch[i * 2]; return true; }), stroke(white(.6f), 1.1f));
    if (v("glide") > 0)  // where Glide bends the notes to
      for (auto& n : M.line.notes) {
        const size_t i0 = (size_t)(n.t0 / sound::SungLine::kStep), i1 = std::min(N, (size_t)(n.voiceEnd / sound::SungLine::kStep));
        c->drawPath(voice([&](size_t i, float& x, double& m) { if (i0 + i >= i1) return false; x = M.x((double)(i0 + i) * sound::SungLine::kStep); m = n.p + 12 * M.oct + M.line.bend[i0 + i]; return true; }), stroke(SkColorSetARGB(230, 20, 14, 34), 1.2f));
      }
  }
  c->restore();
  if (!mic) {
    for (auto& n : M.line.notes) { const auto w = M.with(n.p); if (!w.empty()) strength(M.x(n.t0) + 5, n.vel * M.hlev, false); strength(M.x(n.t0), n.vel, true); }
    text(c, a, "an example: press Listen and sing", M.R, M.B + 6, white(.38f), 8.5f, 2);
    return;
  }
  // ---- what is sung now, and how far beside the note
  const auto& last = mic->sung;
  if (!last.empty() && last.back().raw > 0) {
    const double m = last.back().raw;
    const int p = (int)std::lround(m), cents = (int)std::lround((m - p) * 100);
    const float w = text(c, a, fmt("%+d cents", cents), M.R - 2, M.T + 13, std::abs(cents) <= 15 ? 0xff7fd99a : kAmber, 9, 2);
    text(c, a, noteName(p), M.R - 8 - w, M.T + 13, white(1), 13, 2, true);
    if (mic->note > 0 && mic->note != p) text(c, a, "plays " + noteName(mic->note), M.R - 2, M.T + 25, withAlpha(col, 1), 9, 2);
  } else text(c, a, "Listening: hum, sing or whistle", M.R - 2, M.T + 12, white(.5f), 9, 2);
}

void singFxHandles(const DeviceDef& d, const DeviceState& s, SkSize z, const PicUi& ui, std::vector<PicHandle>& o) {
  static const VoiceLive on;
  const SungBox M(d, s, z, ui.mic ? &on : nullptr);
  o.push_back(handle("gate", M.R - 7, M.ly(M.gate), kAmber, fmt("Gate %.0f dB", M.gate), {"gate"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["gate"] = clampd(std::round(M.gate - m.y() / (M.sB - M.sT) * 68), -70, -20);
  }));
  if (ui.mic) return;  // the rest belongs to the example
  // Loudness: the softest note that is heard; pulled up it plays as hard as the others
  double x = -1, soft = 2;
  if (M.drums) { for (auto& q : kBeats) if (q.db > M.gate) { const double v = std::clamp(.35 + .65 * (q.db + 42) / 30, .3, 1.); if (v < soft) { soft = v; x = q.t; } } }
  else for (auto& n : M.line.notes) { const double v = M.vel > 0 ? (n.vel - .85 * (1 - M.vel)) / M.vel : .3; if (v < soft) { soft = v; x = n.t0; } }
  if (x >= 0 && soft < .8) {
    PicHandle h = handle("vel", M.x(x) + .5f, M.vy(M.loud(soft)), d.color, "Loudness " + pct(M.vel * 100), {"vel"}, [M, soft](DeviceState& s, SkPoint p, SkPoint) {
      const double y = (M.sB - p.y()) / (M.sB - M.sT);
      s.v["vel"] = std::round(clampd((.85 - y) / (.85 - soft), 0, 1) * 100);
    });
    h.reach = 10;
    o.push_back(std::move(h));
  }
  if (M.drums || M.line.notes.empty()) return;
  const auto& n = M.line.notes[M.held()];
  PicHandle oct = handle("oct", M.x((n.t0 + n.voiceEnd) / 2), M.y(n.p + 12 * M.oct), d.color, fmt("Octave %+d", M.oct), {"oct"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["oct"] = clampd(std::round(M.oct - m.y() / 26), -2, 2);
  });
  oct.reach = 11;
  o.push_back(std::move(oct));
  PicHandle rel = handle("rel", M.x(n.t1), M.y(n.p + 12 * M.oct), kSoft, "Release " + fmt("%.0f ms", M.rel), {"rel"}, [M](DeviceState& s, SkPoint, SkPoint m) {
    s.v["rel"] = clampd(std::round((M.rel + m.x() / (M.R - M.L) * M.span * 1000) / 5) * 5, 30, 300);
  });
  rel.look = PicHandle::Ring;
  rel.reach = 10;
  o.push_back(std::move(rel));
  if (M.harm != "off") {
    PicHandle h = handle("hlev", M.x(n.t0) + 5.5f, M.vy(n.vel * M.hlev), kAmber, "Harmony level " + pct(M.hlev * 100), {"hlev"}, [M, vel = std::max(.1, n.vel)](DeviceState& s, SkPoint, SkPoint m) {
      s.v["hlev"] = std::round(clampd(M.hlev - m.y() / (M.sB - M.sT) / vel, 0, 1) * 100);
    });
    h.reach = 9;
    o.push_back(std::move(h));
  }
}
bool singFxTap(const DeviceDef& d, DeviceState& s, SkSize z, SkPoint p, std::vector<std::string>& keys) {
  static const char* const K[3] = {"menu:mode", "menu:key", "menu:harm"};
  static const VoiceLive on;
  const SungBox M(d, s, z, &on);
  for (int i = 0; i < (M.drums ? 1 : 3); ++i) if (M.word(i).contains(p.x(), p.y())) { keys.push_back(K[i]); return true; }
  return false;
}
}  // namespace

void singPics(std::map<std::string, InstPic>& o) {
  InstPic p{340, singFxPaint, singFxHandles};
  p.tap = singFxTap;
  o["sing"] = p;
}
}  // namespace fn::dev
