#include "rest/clip_menu.h"
#include "core/live_parts.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <set>

#include "../../engine/jobs/aj_listen.h"
#include "ai/ai.h"
#include "arrange/arrange.h"
#include "arrange/notes_mark.h"
#include "arrange/rename_many.h"
#include "clipfx/panel.h"
#include "clipfx/tools.h"
#include "cmds/track_menu.h"
#include "edits.h"
#include "frame/frame.h"
#include "json.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/piano_roll.h"
#include "rest/analysis.h"
#include "rest/audio_notes.h"
#include "rest/casts.h"
#include "rest/groove_window.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "samples/install.h"
#include "similar/install.h"
#include "timing/timing_util.h"
#include "include/core/SkCanvas.h"

namespace fn::rest {
namespace fs = std::filesystem;
using fm::Value;
using ui::MenuItem;

namespace {
Value with(const Value& v, const char* k, Value x) { return fm::objWith(v, fm::key(k), std::move(x)); }
Value without(const Value& v, const char* k) { return fm::objWithout(v, fm::key(k)); }
std::string txt(const Value& v) { return v.isStr() ? std::string(v.str()) : ""; }

const song::Clip* clipOf(song::Song* S, const std::string& id, int* track = nullptr) {
  int t, c;
  if (!S || !S->findClip(id, t, c)) return nullptr;
  if (track) *track = t;
  return &S->tracks[t].clips[c];
}
std::shared_ptr<const clipfx::Buf> sound(AppCore& app, const std::string& buf) {
  auto fx = clipfx::lastInstalled().lock();
  auto b = fx ? fx->model().source(buf) : nullptr;
  if (!b || !b->frames()) { app.ui().notify("This clip's audio is not loaded", 2); return nullptr; }
  return b;
}
// the clip's warp markers, or the ones that change nothing; and its start in their beats (from the recording's start)
std::vector<song::WarpPt> ptsOf(const song::Song& S, const song::Clip& c) { return c.warp.size() > 1 ? c.warp : S.plainWarp(c); }
double offOf(const song::Song& S, const song::Clip& c) { return c.start - S.recStart(c); }
double beatOf(const std::vector<song::WarpPt>& P, double s) {
  size_t i = 1;
  while (i < P.size() - 1 && P[i].s < s) ++i;
  return P[i - 1].b + (P[i].b - P[i - 1].b) * (s - P[i - 1].s) / std::max(1e-9, P[i].s - P[i - 1].s);
}
double secOf(const std::vector<song::WarpPt>& P, double b) {
  size_t i = 1;
  while (i < P.size() - 1 && P[i].b < b) ++i;
  return P[i - 1].s + (P[i].s - P[i - 1].s) * (b - P[i - 1].b) / std::max(1e-9, P[i].b - P[i - 1].b);
}
std::vector<double> hitsOf(const clipfx::Buf& b) { return al::aj::onsets(b.ch[0].data(), b.ch.back().data(), b.frames(), b.sr); }
double drumScore(const clipfx::Buf& b, const std::vector<double>& on) { return al::aj::drum(b.ch[0].data(), b.ch.back().data(), b.frames(), b.sr, on); }

// writes warp points, with a mode when the clip has none picked
bool setWarpPts(song::Song& S, const std::string& id, std::vector<song::WarpPt> p, const char* label, const char* mode = nullptr) {
  return S.editClip(id, label, [&](Value& c) {
    Value w = c.get("warp").isObj() ? c.get("warp") : fm::emptyObj();
    std::vector<Value> a;
    for (auto& q : p) a.push_back(with(with(fm::emptyObj(), "s", Value::num(q.s)), "b", Value::num(q.b)));
    w = with(with(w, "on", Value::boolean(true)), "pts", fm::makeArr(std::move(a)));
    if (mode && !w.get("mp").isStr()) w = with(w, "mode", Value::str(mode));
    else if (!w.get("mode").isStr()) w = with(w, "mode", Value::str("cx"));
    c = with(c, "warp", w);
    return true;
  });
}
// markers keep their order with a little room between them
void spread(std::vector<song::WarpPt>& p) {
  std::sort(p.begin(), p.end(), [](auto& a, auto& b) { return a.s < b.s; });
  std::vector<song::WarpPt> o{p[0]};
  for (size_t i = 1; i + 1 < p.size(); ++i) if (p[i].b > o.back().b + .01 && p[i].b < p.back().b - .01 && p[i].s > o.back().s + .004) o.push_back(p[i]);
  o.push_back(p.back());
  p = std::move(o);
}
}  // namespace

// ---------------------------------------------------------------- warp
void warpReset(AppCore& app, const std::string& id) {
  song::Song* S = songOf(app);
  if (const song::Clip* c = clipOf(S, id); c && setWarpPts(*S, id, S->plainWarp(*c), "Reset warp markers")) app.arrangement()->edited(true);
}

bool warpAuto(AppCore& app, const std::string& id) {
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  auto b = c ? sound(app, c->buf) : nullptr;
  if (!b) return false;
  const bool drums = drumScore(*b, hitsOf(*b)) >= 6;
  const auto pts = ptsOf(*S, *c);
  const std::string name = c->name;
  const size_t steps = S->history().undoSteps().size();
  setWarpPts(*S, id, pts, "Warp");
  S->editClip(id, "Warp", [&](Value& v) {
    Value w = with(with(without(v.get("warp"), "mp"), "mode", Value::str(drums ? "beats" : "cx")), "au", Value::num(1));
    v = with(v, "warp", w);
    return true;
  });
  S->squashSince(steps, "Warp");
  app.arrangement()->edited(true);
  app.ui().notify(drums ? "Drums found in " + name + ": Auto picked Beats so every hit stays sharp" : "Auto picked Complex: it keeps voices, chords and full mixes whole", 0);
  return true;
}

void warpFit(AppCore& app, const std::vector<std::string>& ids) {
  song::Song* S = songOf(app);
  auto fx = clipfx::lastInstalled().lock();
  std::map<std::string, bool> drums;  // by recording
  for (const std::string& id : ids) {
    const song::Clip* c = clipOf(S, id);
    const auto b = c && fx ? fx->model().source(c->buf) : nullptr;
    if (!b || !b->frames()) continue;  // not loaded: it stays Complex, which suits anything
    if (!drums.count(c->buf)) drums[c->buf] = drumScore(*b, hitsOf(*b)) >= 6;
    const bool d = drums[c->buf];
    S->editClip(id, "Warp", [d](Value& v) {
      v = with(v, "warp", with(with(v.get("warp"), "mode", Value::str(d ? "beats" : "cx")), "au", Value::num(1)));
      return true;
    });
  }
}

int warpToHits(AppCore& app, const std::string& id) {
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  auto b = c ? sound(app, c->buf) : nullptr;
  if (!b) return 0;
  std::vector<song::WarpPt> P = ptsOf(*S, *c), N = P;
  int n = 0;
  for (double s : hitsOf(*b)) {
    if (s < .01 || s > c->dur - .01 || std::any_of(N.begin(), N.end(), [&](auto& q) { return std::fabs(q.s - s) < .03; })) continue;
    const double at = beatOf(P, s);
    if (at < offOf(*S, *c) - .5 || at > offOf(*S, *c) + c->len + .5) continue;
    N.push_back({s, at});
    ++n;
  }
  if (!n) { app.ui().notify("No clear hits found in this audio", 1); return 0; }
  spread(N);
  setWarpPts(*S, id, N, "Find the hits");
  app.arrangement()->edited(true);
  app.ui().notify("Found " + std::to_string(n) + " hits and put a warp marker on each. Drag a marker to move a hit, or quantize the clip.", 1);
  return n;
}

int quantizeAudio(AppCore& app, const std::string& id, double grid, double strength) {
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  auto b = c ? sound(app, c->buf) : nullptr;
  if (!b) return 0;
  const std::vector<song::WarpPt> P = ptsOf(*S, *c);
  const std::vector<double> H = hitsOf(*b);
  auto level = [&](double s) {  // how loud the 30 ms after a hit are
    double e = 0;
    const size_t a = (size_t)(s * b->sr), z = std::min(b->frames(), a + (size_t)(.03 * b->sr));
    for (auto& ch : b->ch) for (size_t i = a; i < z; ++i) e += ch[i] * ch[i];
    return e;
  };
  struct Best { double s, b, v; };
  std::map<long, Best> best;  // grid line -> its strongest hit
  const double og = S->recStart(*c), off = c->start - og;
  for (double s : H) {
    if (s < P.front().s + .005 || s > P.back().s - .005) continue;
    const double at = beatOf(P, s), v = level(s);
    if (at < off - 1e-6 || at > off + c->len + 1e-6) continue;
    const long L = std::lround((og + at) / grid);
    auto it = best.find(L);
    if (it == best.end() || v > it->second.v) best[L] = {s, at, v};
  }
  if (best.empty()) { app.ui().notify("No clear hits found in this audio", 1); return 0; }
  std::vector<song::WarpPt> N{P.front(), P.back()};
  for (auto& [L, h] : best) N.push_back({h.s, h.b + (L * grid - og - h.b) * strength});
  for (size_t i = 1; i + 1 < P.size(); ++i)  // markers set by hand stay; the ones on hits are replaced
    if (std::none_of(H.begin(), H.end(), [&](double s) { return std::fabs(s - P[i].s) < .03; })) N.push_back(P[i]);
  spread(N);
  setWarpPts(*S, id, N, "Quantize audio", "beats");
  app.arrangement()->edited(true);
  app.ui().notify("Quantized " + std::to_string(best.size()) + (best.size() == 1 ? " hit" : " hits") + (strength < 1 ? " at " + std::to_string((int)std::lround(strength * 100)) + "%" : ""), 1);
  return (int)best.size();
}

bool warpToBeats(AppCore& app, const std::string& id, bool markers) {
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  auto b = c ? sound(app, c->buf) : nullptr;
  if (!b) return false;
  const double bpm = guessBpm(b->ch[0], b->sr);
  if (bpm <= 0) { app.ui().notify("No steady beat was found in this audio", 1); return false; }
  const double dur = c->dur, P = 60 / bpm;
  std::vector<song::WarpPt> p{{0, 0}};
  if (markers) {
    const double first = beatPhase(b->ch[0], b->sr, bpm);
    int j = first >= .005 ? 1 : 0;
    for (double t = first; t < dur - .001; t += P, ++j) if (j) p.push_back({t, (double)j});
    p.push_back({dur, p.back().b + (dur - p.back().s) / P});
  } else p.push_back({dur, dur * bpm / 60});
  setWarpPts(*S, id, p, markers ? "Warp to beats" : "Warp to tempo");
  app.arrangement()->edited(true);
  char t[120];
  std::snprintf(t, sizeof t, "Warped from %g BPM to the song's tempo (%g BPM)", bpm, S->bpm);
  app.ui().notify(t, 1);
  return true;
}

// ---------------------------------------------------------------- the clip's own sound
bool reverseClips(AppCore& app, const std::vector<std::string>& ids) {
  song::Song* S = songOf(app);
  if (!S) return false;
  const size_t steps = S->history().undoSteps().size();
  int n = 0;
  for (auto& id : ids) {
    const song::Clip* c = clipOf(S, id);
    if (!c || c->midi) continue;
    n += S->editClip(id, "Reverse", [](Value& v) {
      Value cd = v.get("cd").isObj() ? v.get("cd") : fm::emptyObj();
      const Value r = cd.get("rev");
      const bool on = !(r.isBool() ? r.boolean() : r.isNum() && r.num() != 0);
      v = with(v, "cd", on ? with(cd, "rev", Value::boolean(true)) : without(cd, "rev"));
      for (auto [a, b] : {std::pair{"fi", "fo"}, {"fic", "foc"}, {"fis", "fos"}}) {  // the fades change ends too
        const Value x = v.get(a), y = v.get(b);
        v = y.isNull() ? without(v, a) : with(v, a, y);
        v = x.isNull() ? without(v, b) : with(v, b, x);
      }
      std::string nm = txt(v.get("name"));
      const std::string tail = " (rev)";
      const bool has = nm.size() >= tail.size() && nm.compare(nm.size() - tail.size(), tail.size(), tail) == 0;
      if (on && !has) nm += tail;
      if (!on && has) nm.resize(nm.size() - tail.size());
      v = with(v, "name", Value::str(nm));
      return true;
    });
  }
  if (!n) return false;
  S->squashSince(steps, "Reverse");
  app.arrangement()->edited(true);
  return true;
}

bool cropAudio(AppCore& app, const std::string& id) {
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  auto b = c && !c->midi ? sound(app, c->buf) : nullptr;
  if (!b) return false;
  const double from = S->offSec(*c), upto = from + S->tempo.span(c->start, c->start + c->len);
  const std::vector<song::WarpPt> P = ptsOf(*S, *c);
  const double off = c->off, len = c->len;
  double s0 = std::max(0.0, c->warpOn ? secOf(P, off) : from), s1 = std::min(b->seconds(), c->warpOn ? secOf(P, off + len) : upto);
  if (s1 - s0 < .001) return false;
  const size_t f0 = (size_t)std::llround(s0 * b->sr), n = (size_t)std::llround((s1 - s0) * b->sr);
  if (f0 == 0 && n >= b->frames()) { app.ui().notify("The clip already uses all of its audio", 0); return false; }
  const clipfx::Buf a = b->slice(f0, n);
  std::string err;
  const std::string buf = S->addAudio(a.ch[0], a.ch.size() > 1 ? a.ch[1] : std::vector<float>(), a.sr, err);
  if (buf.empty()) { app.ui().notify("Could not crop the audio: " + err, 3); return false; }
  const bool warped = c->warpOn;
  S->editClip(id, "Crop to clip", [&](Value& v) {
    v = with(with(with(v, "buf", Value::str(buf)), "off", Value::num(0)), "dur", Value::num((double)n / a.sr));
    if (warped) {
      std::vector<Value> p;
      auto pt = [&](double s, double at) { p.push_back(with(with(fm::emptyObj(), "s", Value::num(s)), "b", Value::num(at))); };
      pt(0, 0);
      for (auto& q : P) if (q.s > s0 + .002 && q.s < s1 - .002) pt(q.s - s0, q.b - off);
      pt(s1 - s0, len);
      v = with(v, "warp", with(v.get("warp"), "pts", fm::makeArr(std::move(p))));
    } else v = without(v, "warp");
    Value cd = v.get("cd"), pe = cd.get("pe"), N = pe.get("n"), gl = cd.get("gl");
    if (N.isArr()) {  // the pitch notes count in seconds of the recording, the gain line in its beats
      std::vector<Value> o;
      for (size_t i = 0; i < N.size(); ++i) o.push_back(with(with(N.at(i), "s", Value::num(N.at(i).get("s").num() - s0)), "e", Value::num(N.at(i).get("e").num() - s0)));
      cd = with(cd, "pe", with(pe, "n", fm::makeArr(std::move(o))));
    }
    if (gl.isArr()) {
      std::vector<Value> o;
      for (size_t i = 0; i < gl.size(); ++i) o.push_back(with(gl.at(i), "x", Value::num(gl.at(i).get("x").num() - off)));
      cd = with(cd, "gl", fm::makeArr(std::move(o)));
    }
    if (cd.isObj()) v = with(v, "cd", cd);
    return true;
  });
  app.arrangement()->edited(true);
  app.ui().notify("Cropped: the clip keeps only the audio it plays", 1);
  return true;
}

bool normalizeClips(AppCore& app, const std::vector<std::string>& ids, double db) {
  song::Song* S = songOf(app);
  if (!S) return false;
  const size_t steps = S->history().undoSteps().size();
  int n = 0;
  for (auto& id : ids) {
    const song::Clip* c = clipOf(S, id);
    if (!c || c->midi) continue;
    auto b = sound(app, c->buf);
    if (!b) continue;
    const double from = S->offSec(*c), upto = from + S->tempo.span(c->start, c->start + c->len);
    const auto P = ptsOf(*S, *c);
    const double s0 = c->warpOn ? secOf(P, c->off) : from, s1 = c->warpOn ? secOf(P, c->off + c->len) : upto;
    const float pk = b->slice((size_t)std::max(0.0, s0 * b->sr), (size_t)std::max(1.0, (s1 - s0) * b->sr)).peak();
    if (pk > 1e-6f) n += S->setClipGain(id, std::clamp(db - 20 * std::log10((double)pk), -24.0, 24.0));
  }
  if (!n) { app.ui().notify("Nothing to normalize: already at that level, or silent", 0); return false; }
  S->squashSince(steps, "Normalize");
  app.arrangement()->edited(true);
  return true;
}

// ---------------------------------------------------------------- crossfades
namespace {
const song::Clip* nextOf(const song::Track& t, const song::Clip& c) {  // the next audio clip, at most a beat away
  const song::Clip* n = nullptr;
  const double e = c.start + c.len;
  for (auto& k : t.clips)
    if (&k != &c && !k.midi && !k.mute && k.start >= c.start - 1e-4 && k.start <= e + 1 + 1e-4 && k.start + k.len > e + 1e-4 && (!n || k.start < n->start)) n = &k;
  return n;
}
std::string joinClips(song::Song& S, const std::string& ia, const std::string& ib, bool linear) {  // "" = done, else why not
  const song::Clip *a = clipOf(&S, ia), *b = clipOf(&S, ib);
  if (!a || !b) return "Crossfades need two audio clips on one track";
  if (a->start > b->start) std::swap(a, b);
  const std::string A = a->id, B = b->id;
  const double gap = b->start - a->start - a->len, full = a->dur * S.bpm / 60;
  if (gap > 1 + 1e-4) return "The clips are more than a beat apart";
  double ov = std::min(std::max(.02, .06 * S.tempo.bpmAt(b->start) / 60), std::min(a->len, b->len) / 3), ea = 0, eb = 0;
  if (gap > -1e-4) {  // the clips meet or leave a gap: play a little more of each
    const double need = gap + ov;
    if (!a->warpOn) ea = std::clamp(S.tempo.unline(S.tempo.line(a->start) + full - a->off) - a->start - a->len, 0.0, need);
    if (ea < need - 1e-6 && !b->warpOn) eb = std::clamp(b->start - S.recStart(*b), 0.0, need - ea);
    if (ea + eb < need - 1e-6 && ea + eb - gap < .02) return "There is no spare sound after the first clip or before the second to fade over";
  }
  const double alen = a->len + ea, bst = b->start - eb, boff = b->warpOn ? b->off - eb : std::max(0.0, b->off - (S.tempo.line(b->start) - S.tempo.line(b->start - eb))), blen = b->len + eb, x = std::round((a->start + alen - bst) * 1e5) / 1e5;
  if (x < .0199) return "Nothing to fade over";
  const double k = linear ? 0 : .5;
  S.editClip(A, "Crossfade", [&](Value& v) {
    v = with(with(with(without(v, "fos"), "len", Value::num(alen)), "fo", Value::num(x)), "foc", Value::num(k));
    v = linear ? without(v, "xo") : with(v, "xo", Value::num(x));
    return true;
  });
  S.editClip(B, "Crossfade", [&](Value& v) {
    v = with(with(with(v, "start", Value::num(bst)), "off", Value::num(boff)), "len", Value::num(blen));
    v = with(with(without(v, "fis"), "fi", Value::num(x)), "fic", Value::num(k));
    v = linear ? without(v, "xi") : with(v, "xi", Value::num(x));
    return true;
  });
  return "";
}
}  // namespace

bool crossfade(AppCore& app, const std::string& id, bool linear) {
  song::Song* S = songOf(app);
  if (!S) return false;
  std::vector<std::pair<std::string, std::string>> joins;
  for (auto& t : S->tracks) {
    std::vector<const song::Clip*> cs;
    for (auto& c : t.clips) if (!c.midi && (c.id == id || app.arrangement()->sel.count(c.id))) cs.push_back(&c);
    std::sort(cs.begin(), cs.end(), [](auto* a, auto* b) { return a->start < b->start; });
    if (cs.size() == 1) { if (auto* n = nextOf(t, *cs[0])) joins.push_back({cs[0]->id, n->id}); }
    else for (size_t i = 0; i + 1 < cs.size(); ++i) joins.push_back({cs[i]->id, cs[i + 1]->id});
  }
  std::string why = "There is no clip after this one to crossfade with";
  const size_t steps = S->history().undoSteps().size();
  int n = 0;
  for (auto& [a, b] : joins) { const std::string w = joinClips(*S, a, b, linear); if (w.empty()) ++n; else why = w; }
  if (!n) { app.ui().notify(why, 1); return false; }
  S->squashSince(steps, "Crossfade");
  app.arrangement()->edited(true);
  app.ui().notify("Crossfaded " + std::to_string(n) + (n == 1 ? " join" : " joins") + (linear ? " (linear)" : " (equal power)"), 1);
  return true;
}

// ---------------------------------------------------------------- chords and copies
namespace {
void layChords(AppCore& app, double a, double z, const std::vector<song::Song::LaneChord>& found) {
  song::Song* S = songOf(app);
  ui::ArrangeScreen* A = app.arrangement();
  if (!S) return;
  if (found.empty()) { app.ui().notify("No chords found in this clip", 1); return; }
  std::vector<song::Song::LaneChord> keep;
  for (auto k : S->chords()) {  // chords outside the clip stay
    if (k.b + k.l <= a + 1e-9 || k.b >= z - 1e-9) { keep.push_back(k); continue; }
    if (k.b < a) { auto l = k; l.l = a - k.b; keep.push_back(l); }
    if (k.b + k.l > z) { auto r = k; r.l = k.b + k.l - z; r.b = z; keep.push_back(r); }
  }
  keep.insert(keep.end(), found.begin(), found.end());
  S->setChords(keep, "Chords from this clip");
  A->chordRowOn = true;
  A->updateChordRow();
  A->edited(true);
  app.ui().notify(std::to_string(found.size()) + (found.size() == 1 ? " chord" : " chords") + " put on the chord lane", 1);
}
}  // namespace

bool chordsToLane(AppCore& app, const std::string& id) {
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  if (!c) return false;
  const double start = c->start, len = c->len, off = c->off, offS = off * 60 / S->bpm, lenS = S->tempo.span(start, start + len), spb = lenS / std::max(1e-6, len);
  if (c->midi) {
    std::vector<pr::Note> ns;
    for (auto& n : S->clipNotes(id)) if (n.s + n.l > off && n.s < off + len) { pr::Note x; x.s = n.s; x.l = n.l; x.p = n.p; x.v = n.v; ns.push_back(x); }
    std::vector<song::Song::LaneChord> found;
    for (auto& k : pr::detectChords(ns, start - off, off, off + len, 4)) found.push_back(k);
    layChords(app, start, start + len, found);
    return !found.empty();
  }
  auto b = sound(app, c->buf);
  if (!b) return false;
  app.ui().notify("Listening to \"" + c->name + "\" for chords…", 0);
  AppCore* ap = &app;
  background(app, [ap, b, start, len, offS, lenS, spb]() -> std::function<void()> {
    const clipfx::Buf part = b->slice((size_t)(offS * b->sr), (size_t)(lenS * b->sr));
    std::vector<song::Song::LaneChord> found;
    for (auto& h : audioChords(hear(part.ch, part.sr, spb, len), start)) { song::Song::LaneChord k; k.b = h.b; k.l = h.l; k.r = h.r; k.q = h.q; found.push_back(k); }
    return [ap, start, len, found] { layChords(*ap, start, start + len, found); };
  });
  return true;
}

std::vector<std::string> sameClips(const song::Song& s, const std::string& id) {
  std::vector<std::string> out;
  const Value c = s.clipValue(id);
  const bool midi = c.get("notes").isArr();
  if (!c.isObj() || (midi && !c.get("notes").size())) return out;
  auto key = [midi](const Value& v) {
    return midi ? fm::json::toText(v.get("notes")) + "|" + fm::json::toText(v.get("off"))
                : txt(v.get("buf")) + "|" + fm::json::toText(v.get("off")) + "|" + fm::json::toText(v.get("cd")) + "|" + fm::json::toText(v.get("warp"));
  };
  const std::string k = key(c), link = txt(c.get("link"));
  for (int t = 0; t < (int)s.tracks.size(); ++t)
    for (auto& x : s.tracks[t].clips) {
      if (x.id == id || x.midi != midi || std::fabs(x.len - c.get("len").num()) > 1e-9) continue;
      const Value v = s.clipValue(x.id);
      if ((link.empty() || txt(v.get("link")) != link) && key(v) == k) out.push_back(x.id);
    }
  return out;
}

// ---------------------------------------------------------------- bounces
void renderPart(AppCore& app, const song::Song::BouncePart& part, double from, double to, double tail, std::function<void(files::Pcm)> done,
                std::function<void()> failed) {
  song::Song* S = songOf(app);
  if (!S) return;
  const std::string work = (fs::temp_directory_path() / "fortuan-render").string();
  std::error_code ec;
  fs::create_directories(work, ec);
  song::Engine::BounceJob j;
  j.scene = S->sceneJsonPart(48000, S->audioDir(), part);
  j.out = work + "/bounce-" + fm::edits::newId() + ".wav";
  j.from = from;
  j.to = to;
  j.tail = tail;
  j.rate = 48000;
  if (part.tracks.size() == 1) j.autoList = cmds::recordingAuto(*S, S->trackIndex(part.tracks[0]), part.fx);  // knobs of its effects that move
  const double keep = S->tempo.span(from, to);
  AppCore* ap = &app;
  bouncePending(app, 1);
  app.arrangement()->engine().bounce(j, work, [ap, out = j.out, keep, done, failed](bool ok, std::string res) {
    bouncePending(*ap, -1);
    files::Pcm a;
    std::string err;
    const bool read = ok && files::readAudio(out, a, err);
    std::error_code ec;
    fs::remove(out, ec);
    if (!read) { ap->ui().notify("The bounce failed: " + (ok ? err : res), 3); if (failed) failed(); return; }
    size_t n = a.L.size();  // silence after the last sound goes, never the clip's own length
    while (n > (size_t)(keep * a.sr) && std::fabs(a.L[n - 1]) < 1e-4f && (a.R.empty() || std::fabs(a.R[n - 1]) < 1e-4f)) --n;
    a.L.resize(n);
    if (!a.R.empty()) a.R.resize(n);
    done(std::move(a));
  });
}

bool placeAudio(AppCore& app, const files::Pcm& a, const Placed& p, const char* label) {
  song::Song* S = songOf(app);
  if (!S || !a.frames()) return false;
  std::string err, buf;
  float top = 0;
  for (auto* c : {&a.L, &a.R}) for (float v : *c) top = std::max(top, std::fabs(v));
  if (top > 1) {  // the song file keeps 24 bits up to full scale: louder goes in lower, with the clip's gain up
    std::vector<float> L = a.L, R = a.R;
    for (auto* c : {&L, &R}) for (float& v : *c) v /= top;
    buf = S->addAudio(L, R, a.sr, err);
  } else buf = S->addAudio(a.L, a.R, a.sr, err);
  if (buf.empty()) { app.ui().notify("Could not add the audio: " + err, 3); return false; }
  const double secs = a.frames() / a.sr;
  fm::ObjBuilder c;
  const std::string cid = fm::edits::newId();
  c.set(fm::key("id"), Value::str(cid));
  c.set(fm::key("name"), Value::str(p.name));
  c.set(fm::key("start"), Value::num(std::max(0.0, p.at)));
  c.set(fm::key("len"), Value::num(p.len > 0 ? p.len : S->beatsFor(std::max(0.0, p.at), secs)));
  c.set(fm::key("off"), Value::num(0));
  c.set(fm::key("buf"), Value::str(buf));
  c.set(fm::key("dur"), Value::num(secs));
  if (top > 1) c.set(fm::key("gain"), Value::num(20 * std::log10((double)top)));
  fm::Tx tx = S->store().begin(label);
  const Value T = tx.root().get("tracks");
  std::vector<Value> ts;
  int src = -1, dst = -1;
  for (size_t i = 0; i < T.size(); ++i) {
    Value t = T.at(i);
    const Value C = t.get("clips");
    std::vector<Value> cl;
    bool any = false;
    for (size_t k = 0; k < C.size(); ++k) {
      Value v = C.at(k);
      const std::string id = txt(v.get("id"));
      if (std::find(p.remove.begin(), p.remove.end(), id) != p.remove.end()) { any = true; continue; }
      if (std::find(p.mute.begin(), p.mute.end(), id) != p.mute.end()) { v = with(v, "mute", Value::boolean(true)); any = true; }
      cl.push_back(v);
    }
    if (any) t = with(t, "clips", fm::makeArr(std::move(cl)));
    if (txt(t.get("id")) == p.src) src = (int)i;
    if (!p.dst.empty() && txt(t.get("id")) == p.dst) dst = (int)i;
    ts.push_back(t);
  }
  if (dst < 0) {
    const Value from = src >= 0 ? ts[src] : Value();
    dst = src >= 0 ? src + 1 : (int)ts.size();
    fm::ObjBuilder n;
    n.set(fm::key("id"), Value::str("t" + fm::edits::newId()));
    n.set(fm::key("name"), Value::str(p.trackName.empty() ? p.name : p.trackName));
    n.set(fm::key("kind"), Value::str("audio"));
    n.set(fm::key("color"), from.get("color").isStr() ? from.get("color") : Value::str("#4cc9f0"));
    if (from.get("grp").isStr()) n.set(fm::key("grp"), from.get("grp"));
    n.set(fm::key("vol"), p.keepLevel && from.get("vol").isNum() ? from.get("vol") : Value::num(1));
    n.set(fm::key("pan"), p.keepLevel && from.get("pan").isNum() ? from.get("pan") : Value::num(0));
    if (p.keepLevel && from.get("split").isObj()) n.set(fm::key("split"), from.get("split"));
    n.set(fm::key("mute"), Value::boolean(false));
    n.set(fm::key("solo"), Value::boolean(false));
    n.set(fm::key("fx"), fm::emptyArr());
    n.set(fm::key("clips"), fm::emptyArr());
    ts.insert(ts.begin() + dst, n.build());
  }
  std::vector<Value> cl;
  const Value C = ts[dst].get("clips");
  for (size_t k = 0; k < C.size(); ++k) cl.push_back(C.at(k));
  cl.push_back(c.build());
  ts[dst] = with(ts[dst], "clips", fm::makeArr(std::move(cl)));
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(ts)));
  if (!tx.commit()) return false;
  app.arrangement()->select({cid}, false);  // first: the clip's effects follow the selection when the edit is told
  app.arrangement()->edited(true);
  return true;
}

// ---------------------------------------------------------------- the menu
namespace {
SkPaint pen(SkColor c, float w = 1.4f) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setColor(c);
  return p;
}
enum class I { Rename, Duplicate, Split, Mute, Delete, Warp };
std::function<void(SkCanvas*, SkPoint, SkColor)> icon(I k) {
  return [k](SkCanvas* c, SkPoint o, SkColor ink) {
    const SkPaint p = pen(ink);
    auto L = [&](float a, float b, float x, float y) { c->drawLine(o.x() + a, o.y() + b, o.x() + x, o.y() + y, p); };
    auto R = [&](float x, float y, float w, float h, float r) { c->drawRoundRect(SkRect::MakeXYWH(o.x() + x, o.y() + y, w, h), r, r, p); };
    switch (k) {
      case I::Rename: L(-5, 5, -4, 1.5f); L(-4, 1.5f, 3, -5.5f); L(3, -5.5f, 5.5f, -3); L(5.5f, -3, -1.5f, 4); L(-1.5f, 4, -5, 5); break;
      case I::Duplicate: R(-2.5f, -2.5f, 8, 8, 1.5f); L(-5.5f, 2, -5.5f, -5.5f); L(-5.5f, -5.5f, 2, -5.5f); break;
      case I::Split: L(0, -6, 0, 6); L(-3, -3, -6, 0); L(-6, 0, -3, 3); L(3, -3, 6, 0); L(6, 0, 3, 3); break;
      case I::Mute:
        L(-6, -2, -3.5f, -2); L(-3.5f, -2, 0, -5); L(0, -5, 0, 5); L(0, 5, -3.5f, 2); L(-3.5f, 2, -6, 2); L(-6, 2, -6, -2);
        c->drawArc(SkRect::MakeXYWH(o.x() - 2.5f, o.y() - 3, 6, 6), -50, 100, false, p);
        c->drawArc(SkRect::MakeXYWH(o.x() - 4.5f, o.y() - 5.5f, 11, 11), -50, 100, false, p);
        break;
      case I::Delete: L(-5, -3.5f, 5, -3.5f); L(-2, -5.5f, 2, -5.5f); R(-3.8f, -3.5f, 7.6f, 9, 1.2f); L(-1.3f, -1, -1.3f, 3); L(1.3f, -1, 1.3f, 3); break;
      case I::Warp: L(-6, -5, -6, 5); L(6, -5, 6, 5); L(-3, 0, 3, 0); L(-3, 0, -1, -2); L(-3, 0, -1, 2); L(3, 0, 1, -2); L(3, 0, 1, 2); break;
    }
  };
}

struct Menu {
  std::vector<MenuItem> items;
  MenuItem& add(const std::string& label, std::function<void()> run, const char* tip = "", const char* keys = "") {
    MenuItem m;
    m.label = label;
    m.run = std::move(run);
    m.tip = tip;
    m.shortcut = keys;
    items.push_back(std::move(m));
    return items.back();
  }
  void sep() { items.push_back({"-"}); }
  void head(const std::string& t) { MenuItem m; m.label = t; m.head = true; items.push_back(m); }
  MenuItem& row(std::vector<MenuItem> kids, bool icons = false) {
    MenuItem m;
    for (auto& k : kids) m.label += (m.label.empty() ? "" : " | ") + k.label;  // the row's name, not drawn
    m.kids = std::move(kids);
    (icons ? m.icons : m.chips) = true;
    items.push_back(std::move(m));
    return items.back();
  }
  MenuItem& sub(const std::string& label, Menu kids) { MenuItem m; m.label = label; m.kids = std::move(kids.items); items.push_back(std::move(m)); return items.back(); }
};
// the clip's sound as a cast (casts.h): on an oscillator of one of the song's Ballistic tracks, or on a new track
void castTo(AppCore& app, const std::string& id, const std::string& track, int osc) {
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  auto b = c ? sound(app, c->buf) : nullptr;
  if (!b) return;
  CastSource s;
  s.name = c->name;
  const double from = std::max(0.0, c->off * 60 / S->bpm), len = std::min(dev::cast::kLongest, S->tempo.span(c->start, c->start + c->len)), all = b->frames() / b->sr;
  if (from < .001 && len >= all - .001) s.audio = c->buf;  // the whole recording: it is in the song already
  else {
    const clipfx::Buf u = b->slice((size_t)(from * b->sr), (size_t)(std::min(len, std::max(.01, all - from)) * b->sr));
    s.pcm.sr = u.sr;
    s.pcm.L = u.ch[0];
    if (u.channels() > 1) s.pcm.R = u.ch[1];
  }
  if (track.empty()) castOnNewTrack(app, std::move(s));
  else castFromSound(app, track, osc, std::move(s));
}

void castEntry(AppCore& app, const std::string& id, Menu& m) {
  AppCore* ap = &app;
  const std::string word = dev::cast::kShownName;
  const char* tip = "Ballistic plays this sound over the keys, with its own pitch and level curves";
  Menu kids;
  song::Song* S = songOf(app);
  for (size_t i = 0; S && i < S->tracks.size(); ++i) {
    if (S->trackValue((int)i).get("inst").get("preset").str() != "venom") continue;
    for (int osc = 0; osc < 2; ++osc)
      kids.add(S->tracks[i].name + (osc ? ", oscillator B" : ", oscillator A"), [ap, id, t = S->tracks[i].id, osc] { castTo(*ap, id, t, osc); }, tip);
  }
  std::string low = word;
  if (!low.empty()) low[0] = (char)std::tolower((unsigned char)low[0]);
  if (kids.items.empty()) { m.add("To a Ballistic " + low, [ap, id] { castTo(*ap, id, "", 0); }, tip); return; }
  kids.add("On a new track", [ap, id] { castTo(*ap, id, "", 0); }, tip);
  m.sub("To a Ballistic " + low, std::move(kids)).tip = tip;
}
MenuItem chip(const std::string& l, bool on, std::function<void()> f) { MenuItem m; m.label = l; m.check = true; m.checked = on; m.run = std::move(f); return m; }

// what other parts put into the menu: an entry goes to its old place by its label, the rest follows the old entries
bool take(std::vector<MenuItem>& from, const std::string& label, Menu& to) {
  for (size_t i = 0; i < from.size(); ++i)
    if (from[i].label == label) { to.items.push_back(from[i]); from.erase(from.begin() + (long)i); return true; }
  return false;
}
void drop(std::vector<MenuItem>& from, const std::string& label) {
  from.erase(std::remove_if(from.begin(), from.end(), [&](auto& m) { return m.label == label; }), from.end());
}

constexpr const char* kGrooveTip = "Take how this clip swings, put it on others, and see what it changed";
Menu warpMenu(AppCore* ap, const std::string& id) {
  song::Song* S = songOf(*ap);
  ui::ArrangeScreen* A = ap->arrangement();
  const song::Clip& c = *clipOf(S, id);
  const Value w = S->clipValue(id).get("warp");
  const bool on = c.warpOn, au = on && w.get("au").isNum() && !w.get("mp").isStr();
  const std::string mode = c.warpMode == "smooth" ? "" : c.warpMode;
  Menu m;
  m.add("Warp in the arrangement", [ap, id] { openWarp(*ap, id); }, "Open the warp view inside the clip: drag the hits, quantize, find hits", "W");
  m.add("Reset warp markers", [ap, id] { warpReset(*ap, id); }, "Only the first and last marker stay").disabled = !on;
  m.head("Warp mode");
  std::vector<MenuItem> modes{chip("Auto", au, [ap, id] { warpAuto(*ap, id); })};
  for (auto [k, l] : {std::pair{"beats", "Beats"}, {"cx", "Complex"}, {"pitch", "Re-Pitch"}, {"ton", "Tones"}, {"tex", "Texture"}, {"", "Smooth"}})
    modes.push_back(chip(l, on && !au && mode == k, [ap, A, id, k = std::string(k)] {
      song::Song* S = songOf(*ap);
      if (S && S->setWarpMode(id, k)) A->edited();
    }));
  m.row(modes).tip = "Auto = Beats for drums, Complex for everything else";
  if (on && mode == "cx") {
    m.head("Complex quality (render time, nothing while playing)");
    std::vector<MenuItem> q;
    for (auto [k, l] : {std::pair{"l", "Light"}, {"", "Normal"}, {"h", "High"}})
      q.push_back(chip(l, c.warpQ == k, [ap, A, id, k = std::string(k)] {
        songOf(*ap)->editClip(id, "Complex quality", [&](Value& v) { v = with(v, "warp", k.empty() ? without(v.get("warp"), "q") : with(v.get("warp"), "q", Value::str(k))); return true; });
        A->edited();
      }));
    m.row(q);
  }
  m.add("Find the hits (warp markers on transients)", [ap, id] { warpToHits(*ap, id); }, "A marker on every hit, nothing moves yet");
  m.head("Quantize audio: pull the hits onto the grid");
  for (double str : {1.0, .5}) {
    std::vector<MenuItem> g;
    for (auto [l, b] : {std::pair{"1/4", 1.0}, {"1/8", .5}, {"1/16", .25}, {"1/32", .125}})
      if (str == 1 || b > .2) g.push_back(chip(std::string(l) + (str < 1 ? " · 50%" : ""), false, [ap, id, b = b, str] { quantizeAudio(*ap, id, b, str); }));
    m.row(g);
  }
  if (auto fx = clipfx::lastInstalled().lock())
    if (auto b = fx->model().source(c.buf)) {
      static std::map<std::string, double> known;  // heard once per recording
      auto it = known.find(c.buf);
      if (it == known.end()) it = known.emplace(c.buf, guessBpm(b->ch[0], b->sr)).first;
      if (it->second > 0) {
        char t[48];
        std::snprintf(t, sizeof t, " (%g BPM)", it->second);
        m.add(std::string("Warp to beats") + t, [ap, id] { warpToBeats(*ap, id, true); }, "A marker on every beat of the recording");
        m.add(std::string("Warp to tempo only") + t, [ap, id] { warpToBeats(*ap, id, false); }, "Stretched from its own tempo to the song's");
      }
    }
  return m;
}

// Duplicate as linked copy, the link commands, and the commands for repeats
void copyEntries(Menu& m, AppCore* ap, const std::string& id, std::vector<MenuItem>& own) {
  song::Song* S = songOf(*ap);
  ui::ArrangeScreen* A = ap->arrangement();
  const song::Clip c = *clipOf(S, id);
  const std::string link = txt(S->clipValue(id).get("link"));
  m.add("Duplicate as linked copy", [ap] { ap->frame().cmds.run("clip.linkedDup"); }, "An edit in one copy changes all of them", kPrimary == kCmd ? "⇧⌘-drag" : "Ctrl+Shift-drag");
  if (!link.empty() && S->chainOf(id).size() < 2) {  // (repeats share a link too: they have their own entries below)
    m.add("Make unique", [ap] { ap->frame().cmds.run("clip.unique"); }, "Break the link: its edits stay its own");
    m.add("Select linked copies", [A, S, link] {
      std::vector<std::string> ids;
      for (auto& t : S->tracks) for (auto& k : t.clips) if (txt(S->clipValue(k.id).get("link")) == link) ids.push_back(k.id);
      A->select(ids, false);
    });
  }
  std::vector<std::string> mates;
  for (auto& s : A->selected()) { const song::Clip* k = clipOf(S, s); if (k && s != id && k->midi == c.midi && (c.rg.empty() || k->rg != c.rg)) mates.push_back(s); }
  const bool picked = !mates.empty();
  if (!picked) mates = sameClips(*S, id);
  if (!mates.empty())
    m.add(picked ? "Link " + std::to_string(mates.size() + 1) + " selected clips" : "Link with its " + std::to_string(mates.size()) + (mates.size() == 1 ? " copy" : " copies"),
          [ap, A, id, mates] {
            song::Song* S = songOf(*ap);
            if (!S) return;
            const size_t steps = S->history().undoSteps().size();
            if (S->linkClips({id}, {mates[0]}) && mates.size() > 1) S->linkClips(std::vector<std::string>(mates.size() - 1, id), {mates.begin() + 1, mates.end()});
            S->squashSince(steps, "Link clips");
            A->edited(true);
            ap->ui().notify(std::to_string(mates.size() + 1) + " clips are linked: an edit in one changes all", 1);
          });
  if (c.rg.empty()) return;
  const std::vector<std::string> chain = S->chainOf(id);
  if (chain.size() < 2) return;
  m.head("Repeats (" + std::to_string(chain.size()) + ")");
  take(own, "Make this repeat a single clip", m);
  take(own, "Make all repeats separate clips", m);
  m.add("Delete clip (" + std::to_string(chain.size()) + " repeats)", [ap, A, chain] { if (songOf(*ap)->deleteClips(chain)) A->edited(); }).danger = true;
}

void clipboardEntries(Menu& m, AppCore* ap, const std::string& id) {
  ui::ArrangeScreen* A = ap->arrangement();
  m.sep();
  m.add("Copy", [A] { A->copySelection(false); }, "", "=edit.copy");
  if (liveParts) m.add("Copy to the Clips view", [A, id] { A->toSlot(id); }, "A copy in the first free slot of its track");  // "Copy to Live" (the Live page) stands further down
  m.add("Cut", [A] { A->copySelection(true); }, "", "=edit.cut");
  m.add("Paste at playhead", [A] { A->paste(); }, "", "=edit.paste");
  m.add("Stash", [ap, A, id] { if (!A->sel.count(id)) A->select({id}, false); ap->frame().cmds.run("clip.stash"); }, "Out of the song, into the Browser's Stash. It is saved with the song", "=clip.stash");
  m.sep();
  m.add("Automation editor…", [ap, A, id] {
    song::Song* S = songOf(*ap);
    int t;
    if (!clipOf(S, id, &t)) return;
    auto lane = [&] { for (size_t i = 0; i < S->tracks[t].lanes.size(); ++i) if (!S->tracks[t].lanes[i].param) return (int)i; return -1; };
    if (lane() < 0 && S->showLane(t, "vol", true)) A->edited(false);
    A->openAutoEditor(t, lane(), id);
  }, "Zooms in on the clip's envelope, with shapes and controls under it");
  if (song::Song* S = songOf(*ap)) {
    MenuItem& s = m.add("Lock automation to the song", [ap] { ap->frame().cmds.run("auto.stay"); }, "On: a track's automation stays in place when you move a clip. Off: it moves along", "=auto.stay");
    s.onOff = true;
    s.checked = S->autoStays();
  }
}

// the old menu; `own` holds the native app's entries by their labels
std::vector<MenuItem> build(AppCore* ap, const std::string& id, std::vector<MenuItem> own) {
  song::Song* S = songOf(*ap);
  ui::ArrangeScreen* A = ap->arrangement();
  int ti = 0;
  const song::Clip c = *clipOf(S, id, &ti);
  const std::vector<std::string> sel = A->selected();
  Menu m;
  m.head((c.name.empty() ? S->tracks[ti].name : c.name) + (c.midi ? " · MIDI clip" : " · audio clip"));
  {
    auto cell = [](I k, const char* l, const char* tip, std::function<void()> f) { MenuItem i; i.label = l; i.tip = tip; i.icon = icon(k); i.run = std::move(f); return i; };
    MenuItem rn = cell(I::Rename, "Rename", ui::clipUnits(A).size() > 1 ? "Rename the selected clips" : "Rename the clip", [ap, A, id] { if (!A->sel.count(id)) A->select({id}, false); ap->frame().cmds.run("clip.rename"); });
    MenuItem du = cell(I::Duplicate, "Duplicate", "Duplicate", [A] { A->duplicateSelection(); });
    du.shortcut = "=clip.duplicate";
    MenuItem sp = cell(I::Split, "Split", "Split at the playhead", [A] { A->splitAtPlayhead(); });
    sp.shortcut = "=clip.split";
    sp.disabled = !(A->cursor() > c.start + 1e-6 && A->cursor() < c.start + c.len - 1e-6);
    MenuItem mu = cell(I::Mute, "Mute", c.mute ? "Unmute" : "Mute", [ap, A] { if (songOf(*ap)->muteClips(A->selected())) A->edited(); });
    mu.checked = c.mute;
    MenuItem de = cell(I::Delete, "Delete", "Delete (⌫)", [A] { A->deleteSelection(); });
    de.danger = true;
    m.row({rn, du, sp, mu, de}, true);
  }
  for (const char* k : {"Split at playhead", "Duplicate", "Mute", "Unmute", "Delete", "Delete clips", "Copy to the Clips view"}) drop(own, k);
  drop(own, "Join clips");
  const song::Song::JoinPlan join = S->joinPlan(sel);
  if (!join.ids.empty()) {
    m.sep();
    m.add("Join " + std::to_string(join.ids.size()) + " clips" + (join.gaps ? " and fill the gaps" : join.tracks > 1 ? ", one on each track" : " into one"), [A] { A->glueSelection(); },
          c.midi ? "One clip from the first to the last; every note stays where it is" : "One clip from the first to the last, with silence where there was nothing", "=clip.glue");
  }
  auto joinNext = [&] {  // one clip picked
    if (!join.ids.empty()) return;
    bool any = false;
    for (const song::Clip& k : S->tracks[ti].clips) any |= k.midi == c.midi && k.id != id && k.start > c.start + 1e-6;
    m.add("Join with the next clip", [A, id, ti] { A->glueNext(ti, id); }, "One clip instead of two; the space between them is filled").disabled = !any;
  };
  m.sep();
  if (c.tied || sel.size() > 1) m.add(c.tied ? "Untie from the other clips" : "Tie the clips together", [A, S = songOf(*ap), tied = c.tied, id] {
      if (tied) { if (S->untieClips({id})) A->edited(false); } else A->tieSelection();
    }, c.tied ? "Each clip is on its own again" : "A click on one selects all of them: they move, copy and delete together", "=clip.tie");
  m.add(c.held ? "Unlock" : "Lock", [ap, A, id, on = !c.held] { song::Song* S = songOf(*ap); if (S && S->lockClips(A->selected().empty() ? std::vector<std::string>{id} : A->selected(), on)) A->edited(false); },
        c.held ? "It can be moved, cut and changed again" : "It can't be moved, trimmed, cut or deleted by accident", "=clip.lock");
  {
    Menu r;
    r.add("Later by a step", [A] { A->rotateSelection(1); }, "What leaves at the end comes back at the start", "=clip.rotateLater");
    r.add("Earlier by a step", [A] { A->rotateSelection(-1); }, "What leaves at the start comes back at the end", "=clip.rotateEarlier");
    m.sub("Rotate what is in it", std::move(r)).tip = kPrimary == kCmd ? "Or drag the clip with ⇧⌥⌘ held" : "Or drag the clip with Ctrl+Alt+Shift held";
  }
  m.sep();
  if (c.midi) {
    take(own, "Open in piano roll", m);
    if (!take(own, "Make step sequencer clip", m)) take(own, "Make a normal clip (keep the notes)", m);
  }
  m.add("Chords from this clip → chord lane", [ap, id] { chordsToLane(*ap, id); }, "Finds the chords and writes them on the chord lane");
  if (c.midi) m.add("Make the tempo follow this clip…", [ap, id] { timing::openFollow(*ap, id); }, "Finds the beats in what was played freely and puts the song's bars onto them; it sounds as before", "=clip.tempoFollow");
  copyEntries(m, ap, id, own);

  if (!c.midi) {
    std::vector<MenuItem> edit;
    for (auto& k : own) if (k.label == "Edit audio") edit = k.kids;
    drop(own, "Edit audio");
    const size_t run = c.warpOn && !c.wg.empty() ? 1 : A->warpRun(id).size();
    MenuItem& w = m.add(run > 1 ? "Warp " + std::to_string(run) + " clips together" : "Warp", [ap, A, id, on = c.warpOn && run < 2] {
      song::Song* S = songOf(*ap);
      if (on) {
        if (A->tool == ui::ArrangeScreen::Tool::Warp) A->setTool(ui::ArrangeScreen::Tool::Pointer);
        if (S->setWarp(id, false, nullptr, false)) A->edited();
      } else openWarp(*ap, id);
    }, run > 1 ? "One set of markers for all of them: a marker moved in one moves at the same moment in the others" : c.warpOn ? "Warp off: the clip plays at its own speed" : "Turn warp on and open the warp view inside the clip");
    w.icon = icon(I::Warp);
    w.onOff = true;
    w.checked = c.warpOn;
    drop(own, "Warp");
    m.sub("Warp markers and quantize", warpMenu(ap, id));
    m.sub("Groove", Menu{grooveMenu(ap, id, sel)}).tip = kGrooveTip;
    m.add("Make the tempo follow this clip…", [ap, id] { timing::openFollow(*ap, id); }, "Finds the beats in a free recording and puts the song's bars onto them; the clip stays as it was played", "=clip.tempoFollow");
    m.add("Line up with the lead…", [ap, id] { timing::openLineUp(*ap, id); }, "Moves the words of this clip onto the words of another track; the lead is not changed", "=clip.lineUp");
    m.sep();
    m.add("Split into stems…", [ap, id] {
      const song::Clip* c = clipOf(songOf(*ap), id);
      if (c && ap->ai()) ap->ai()->openSplit(songOf(*ap)->wavPath(c->buf), id);
    }, "Vocals, drums, bass and the rest on their own tracks");
    m.add("Convert to MIDI…", [ap, id] { openAudioToMidi(*ap, id); }, "Turns the melody, chords or drums into notes");
    if (ap->plugins().araClips()) {  // task ARA: Melodyne and other ARA plug-ins edit the clip itself
      const std::string on = ap->araOnClip(id);
      if (!on.empty()) m.add("Edit in " + on, [ap, id] { ap->araEdit(id); }, "Opens the plug-in with this clip in it");
      else {
        int n = 0;
        for (const plug::Found& p : ap->plugins().list().plugins)
          if (p.ara && p.fx && n++ < 6) m.add("Edit with " + p.name, [ap, id, p] { ap->araEdit(id, &p); }, "Puts it first on the track and opens this clip in it; its edits are saved with the song");
      }
    }
    m.add("Slice…", [ap, id] { openSlicer(*ap, id); }, "Cuts it into slices for drum pads or the Sampler");
    m.add("Find similar samples", [ap, id] {
      song::Song* S = songOf(*ap);
      const song::Clip* c = clipOf(S, id);
      smp::SamplesFeature* sf = ap->samples();
      auto b = c && sf ? sound(*ap, c->buf) : nullptr;
      if (!b) return;
      if (!sf->lib.size()) { ap->frame().cmds.run("smp.panel"); ap->ui().notify("Add a sample folder first; then this finds the sounds closest to the clip", 0); return; }
      const clipfx::Buf u = b->slice((size_t)(c->off * 60 / S->bpm * b->sr), (size_t)std::min(60 * b->sr, S->tempo.span(c->start, c->start + c->len) * b->sr));
      background(*ap, [ap, sf, u, name = c->name]() -> std::function<void()> {
        smp::Pcm p;
        p.sr = u.sr;
        p.ch = u.channels();
        p.frames = (int64_t)u.frames();
        p.L = u.ch[0];
        p.R = u.ch.back();
        const smp::Info info = smp::analyse(p, name);
        return [sf, info, name] { smp::SampleBrowser* b = nullptr; sf->openBrowser(&b); if (b) b->showSimilarTo(info, name); };
      });
    }, "The samples in your folders that sound closest to this clip");
    m.sep();
    Menu e;
    for (const char* k : {"Remove silence…"}) take(edit, k, e);
    take(own, "Split at hits", e);
    e.head("Crop");
    e.add("Crop to clip", [ap, id] { cropAudio(*ap, id); }, "Throws away the audio before and after the clip");
    const double a = S->loopA, b = S->loopB;
    e.add("Crop to selection", [ap, A, id, a, b] {
      song::Song* S = songOf(*ap);
      const size_t steps = S->history().undoSteps().size();
      if (!S->cropClips({id}, a, b)) return;
      cropAudio(*ap, id);
      S->squashSince(steps, "Crop to selection");
      A->edited();
    }, "Keeps the part inside the loop range").disabled = !(b > a && a < c.start + c.len - 1e-6 && b > c.start + 1e-6 && (a > c.start + 1e-6 || b < c.start + c.len - 1e-6));
    if (!edit.empty()) e.sep();
    for (auto& k : edit) e.items.push_back(k);
    m.sub("Edit audio", e);
    int same = 0;
    for (auto& s : sel) { int t; const song::Clip* k = clipOf(S, s, &t); same += k && !k->midi && t == ti; }
    m.add("Consolidate", [ap, sel] { consolidateClips(*ap, sel); }, "The selected clips of the track become one, without the track's devices").disabled = same < 2;
    m.add("Bounce in place", [ap, sel, id] { bounceInPlace(*ap, sel.empty() ? std::vector<std::string>{id} : sel); }, "New audio with the track's devices, on a track right below; the original is muted");
    m.add("Pitch on the clip", [A, id] {
      if (A->toolGesture && !A->editingIn(id)) A->toolGesture(0, id, {}, {}, 0, 1);
    }, "Shows the notes that were sung or played: drag one to retune it");
    Menu n;
    for (int db : {-1, 0, -3, -6}) n.add("Peak to " + std::string(db ? "−" + std::to_string(-db) : "0") + " dBFS", [ap, sel, db] { normalizeClips(*ap, sel, db); });
    m.sub("Normalize", n);
    m.add("Reverse", [ap, sel] { reverseClips(*ap, sel); }, "Plays it backwards");
    if (!take(own, "Remove fades", m)) m.add("Remove fades", {}).disabled = true;
    {
      MenuItem f = chip("Short fades at the edges", c.ef > 0, [ap, A, sel = sel.empty() ? std::vector<std::string>{id} : sel, on = c.ef == 0] { if (song::Song* S = songOf(*ap); S && S->setEdgeFades(sel, on)) A->edited(true); });
      f.tip = "A few milliseconds where the clip cuts into its recording, against clicks. New clips have them when Settings > Arrange says so";
      m.items.push_back(f);
    }
    const song::Clip* next = nextOf(S->tracks[ti], *clipOf(S, id));
    const bool fade = same > 1 || next;
    m.add("Crossfade with next clip", [ap, id] { crossfade(*ap, id, false); }, "Equal power, for different sounds").disabled = !fade;
    m.add("Crossfade (linear)", [ap, id] { crossfade(*ap, id, true); }, "For two parts of the same recording").disabled = !fade;
    joinNext();
    m.add("Reset clip gain", [ap, A, sel] {
      song::Song* S = songOf(*ap);
      const size_t steps = S->history().undoSteps().size();
      for (auto& s : sel) if (const song::Clip* k = clipOf(S, s); k && !k->midi && k->gain != 0) S->setClipGain(s, 0);
      S->squashSince(steps, "Reset clip gain");
      A->edited();
    }).disabled = c.gain == 0;
  } else {
    m.sep();
    m.add("Quantize notes (1/16)", [ap] { ap->frame().cmds.run("clip.quantize16"); });
    m.sub("Groove", Menu{grooveMenu(ap, id, sel)}).tip = kGrooveTip;
    for (int d : {12, -12})
      m.add(d > 0 ? "Transpose +1 octave" : "Transpose −1 octave", [ap, A, sel, d] {
        song::Song* S = songOf(*ap);
        const size_t steps = S->history().undoSteps().size();
        for (auto& s : sel) {
          const song::Clip* k = clipOf(S, s);
          if (!k || !k->midi) continue;
          auto ns = S->clipNotes(s);
          for (auto& x : ns) x.p = std::clamp(x.p + d, 0, 127);
          S->setClipNotes(s, ns, false, "Transpose");
        }
        S->squashSince(steps, d > 0 ? "Transpose +1 octave" : "Transpose -1 octave");
        A->edited(true);
      });
    joinNext();
    m.add("Bounce to audio", [ap, id] { openMidiBounce(*ap, id); }, "Records the clip with its instrument and effects as audio");
    m.add("Export as MIDI file…", [ap] { ap->frame().cmds.run("project.exportMidi"); }, "", "=project.exportMidi");
    const Value pv = S->clipValue(id).get("pbr");
    const int pbr = pv.isNum() ? (int)pv.num() : 2, to = pbr == 2 ? 7 : pbr == 7 ? 12 : pbr == 12 ? 24 : 2;
    m.add("Pitch bend range: " + std::to_string(pbr) + " semitones", [ap, A, id, to] {
      songOf(*ap)->editClip(id, "Pitch bend range", [to](Value& v) { v = with(v, "pbr", Value::num(to)); return true; });
      A->edited(true);
      ap->ui().notify("Pitch bend range: " + std::to_string(to) + " semitones", 0);
    }, "Click to switch 2 · 7 · 12 · 24");
  }
  clipboardEntries(m, ap, id);
  for (auto& k : own) if (k.label == "Envelopes") { MenuItem e = k; e.label = "Show envelope"; for (auto& x : e.kids) x.label = "Envelope: " + x.label; m.items.push_back(e); }
  drop(own, "Envelopes");
  // what the native app added, after the old entries
  own.erase(std::remove_if(own.begin(), own.end(), [](auto& k) { return k.label == "-"; }), own.end());
  if (!own.empty()) m.sep();
  m.add(c.note.empty() ? "Add a note…" : "Edit the note…", [A, id, at = ap->ui().pointerPos()] { A->noteMarks->edit(false, id, at); }, "A yellow corner on the clip shows there is one; it is saved with the song and goes with every copy", "=clip.note");
  for (auto& k : own) m.items.push_back(k);
  if (const song::Clip* k = clipOf(songOf(*ap), id); k && k->midi)
    m.add("Split into tracks…", [ap] { ap->frame().cmds.run("clip.splitVoices"); }, "Chords by voice, or a drum clip by drum: each on a new track with the same instrument", "=clip.splitVoices");
  const song::Clip* audioClip = clipOf(songOf(*ap), id);
  if (sim::SimilarFeature* sf = audioClip && !audioClip->midi ? ap->similar() : nullptr) {  // similar sounds: the clip's audio swapped for a sample that sounds like it
    Menu k;
    k.items = sf->clipItems(sel.empty() ? std::vector<std::string>{id} : sel);
    if (!k.items.empty()) m.sub("Swap for a similar sample", k).tip = "Puts a sample of your folders that sounds like this clip in its place; Previous and Back to the first sound bring the old one back";
  }
  if (audioClip && !audioClip->midi) castEntry(*ap, id, m);
  m.add("Paste as audio", [ap] { pasteAsAudio(*ap); }, "The copied clips as they sound, with their track's instrument and effects", "=edit.pasteAudio").disabled = A->clipboard().empty();
  return m.items;
}
}  // namespace

// the arrangement's own command for the warp view where it has one (branch wlp5c), else the Warp tool on this clip
template <class Arr>
void showWarpView(Arr* A, const std::string& id) {
  if constexpr (requires { A->openWarpView(id); }) A->openWarpView(id);
  else { A->warpClip = id; A->setTool(Arr::Tool::Warp); }
}

void openWarp(AppCore& app, const std::string& id) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  const song::Clip* c = clipOf(S, id);
  if (!c || c->midi) return;
  if (!c->warpOn) {
    if (S->clipValue(id).get("warp").get("mp").isStr()) { S->setWarp(id, true, nullptr, false); A->edited(); }
    else if (!warpAuto(app, id)) return;
  }
  if (A->warpRun(id).size() < 2) A->select({id}, false);  // several clips picked above each other stay picked: they warp together
  showWarpView(A, id);
}

void installClipMenu(AppCore& app) {
  AppCore* ap = &app;
  app.arrangement()->sampleToSampler = [ap](const std::string& name, const std::string& buf) { return sampleToSampler(*ap, name, buf); };
  app.arrangement()->clipMenuBuild = [ap](const std::string& id, std::vector<MenuItem> own) { return build(ap, id, std::move(own)); };
}

std::function<void(SkCanvas*, SkPoint, SkColor)> menuIcon(MenuIcon k) {
  return icon(k == MenuIcon::Duplicate ? I::Duplicate : k == MenuIcon::Mute ? I::Mute : I::Delete);
}

}  // namespace fn::rest
