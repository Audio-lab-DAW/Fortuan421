// Fortuan Native (task NGP8): the Pitch tool (the page's cpt.tool and the Pitch Editor's data, task CPE / CPT).
// cpt.tool turns the arrangement's Pitch tool on: an audio clip pressed with it gets its notes found in 421Thalamus (a2m, then
// cpeCurve + cpeSeg, native/engine/jobs/aj_pitch.h) and shows them as blobs on the clip; drag a blob up or down to retune it
// (whole semitones, Alt = free), double-click it to put it back. The notes live in the clip (c.cd.pe = {on, f, n: [{s, e, p, d}]},
// seconds of the recording, the page's format) and the clip renders once through the render stage 'pitchEdit' (order 25) with
// 421Thalamus' pitch-synchronous shifter (cpeRender): untouched audio stays as it is.
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "arrange/arrange.h"
#include "clipfx/audio.h"
#include "clipfx/pipeline.h"
#include "core/ui/view.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "json.h"
#include "rest/rest.h"
#include "rest/analysis.h"
#include "rest/rest_util.h"
#include "../../engine/jobs/aj_pitch.h"

namespace fn::rest {

using fm::Value;

namespace {
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o.isObj() ? o : fm::emptyObj(), fm::key(k), std::move(v)); }
struct Drag { std::string clip; int note = -1; float y0 = 0; double d0 = 0, d = 0; bool moved = false; } gDrag;
bool gFinding = false;
std::string gFindingClip;
PitchPick gPick;
void pick(const std::string& clip, int note) { gPick = {clip, note}; if (onPitchPick()) onPitchPick()(); }
}  // namespace

const PitchPick& pitchPick() { return gPick; }
std::function<void()>& onPitchPick() { static std::function<void()> f; return f; }

std::vector<PeNote> peNotes(const Value& clip) {
  std::vector<PeNote> o;
  Value pe = clip.get("cd").get("pe");
  if (!pe.isObj()) return o;
  Value N = pe.get("n");
  for (size_t i = 0; i < N.size(); ++i) {
    Value n = N.at(i);
    PeNote q;
    q.s = n.get("s").num(); q.e = n.get("e").num(); q.p = n.get("p").num(); q.d = n.get("d").num();
    q.dr = n.get("dr").num(); q.vb = n.get("vb").isNum() ? n.get("vb").num() : 1; q.fm = n.get("fm").num(); q.g = n.get("g").num();
    o.push_back(q);
  }
  return o;
}

bool peEdited(const PeNote& n) { return n.d != 0 || n.dr != 0 || n.vb != 1 || n.fm != 0 || n.g != 0; }

bool peActive(const Value& clip) {
  Value pe = clip.get("cd").get("pe");
  if (!pe.isObj() || (pe.get("on").isBool() && !pe.get("on").boolean())) return false;
  for (const PeNote& n : peNotes(clip)) if (peEdited(n)) return true;
  return false;
}

Value peWithFound(const Value& clip, const std::vector<PeNote>& found) {
  // edits move over to the new note that overlaps them most (the page's cpeFind again)
  std::vector<PeNote> old = peNotes(clip);
  std::vector<Value> N;
  for (PeNote n : found) {
    const PeNote* best = nullptr; double bo = 0;
    for (const PeNote& o : old) { const double ov = std::min(n.e, o.e) - std::max(n.s, o.s); if (ov > bo) { bo = ov; best = &o; } }
    if (best && bo > .5 * (n.e - n.s) && peEdited(*best)) { n.d = std::round((best->p + best->d - n.p) * 1000) / 1000; n.dr = best->dr; n.vb = best->vb; n.fm = best->fm; n.g = best->g; }
    fm::ObjBuilder b;
    b.set(fm::key("s"), Value::num(n.s)); b.set(fm::key("e"), Value::num(n.e)); b.set(fm::key("p"), Value::num(n.p));
    if (n.d) b.set(fm::key("d"), Value::num(n.d));
    if (n.dr) b.set(fm::key("dr"), Value::num(n.dr));
    if (n.vb != 1) b.set(fm::key("vb"), Value::num(n.vb));
    if (n.fm) b.set(fm::key("fm"), Value::num(n.fm));
    if (n.g) b.set(fm::key("g"), Value::num(n.g));
    N.push_back(b.build());
  }
  Value cd = clip.get("cd");
  Value pe = with(with(with(cd.get("pe"), "on", Value::boolean(true)), "f", Value::num(1)), "n", fm::makeArr(std::move(N)));
  return with(clip, "cd", with(cd, "pe", pe));
}

Value peSetShift(const Value& clip, int note, double d) {
  Value cd = clip.get("cd"), pe = cd.get("pe"), N = pe.get("n");
  std::vector<Value> L;
  for (size_t i = 0; i < N.size(); ++i) {
    Value n = N.at(i);
    if ((int)i == note) n = std::fabs(d) < 1e-4 ? fm::objWithout(n, fm::key("d")) : with(n, "d", Value::num(std::round(d * 1000) / 1000));
    L.push_back(n);
  }
  return with(clip, "cd", with(cd, "pe", with(pe, "n", fm::makeArr(std::move(L)))));
}

Value peSetField(const Value& clip, int note, const char* key, double v) {
  Value cd = clip.get("cd"), pe = cd.get("pe"), N = pe.get("n");
  const double def = std::string(key) == "vb" ? 1 : 0;
  std::vector<Value> L;
  for (size_t i = 0; i < N.size(); ++i) L.push_back((int)i != note ? N.at(i) : std::fabs(v - def) < 1e-4 ? fm::objWithout(N.at(i), fm::key(key)) : with(N.at(i), key, Value::num(std::round(v * 1000) / 1000)));
  return with(clip, "cd", with(cd, "pe", with(pe, "n", fm::makeArr(std::move(L)))));
}

Value peSplit(const Value& clip, int note, double sec) {
  Value cd = clip.get("cd"), pe = cd.get("pe"), N = pe.get("n");
  if (note < 0 || note >= (int)N.size()) return Value();
  Value n = N.at((size_t)note);
  if (sec < n.get("s").num() + 0.03 || sec > n.get("e").num() - 0.03) return Value();
  std::vector<Value> L;
  for (size_t i = 0; i < N.size(); ++i) {
    if ((int)i != note) { L.push_back(N.at(i)); continue; }
    n = fm::objWithout(n, fm::key("pl"));  // a drawn line belongs to the whole note
    L.push_back(with(n, "e", Value::num(sec)));
    L.push_back(with(n, "s", Value::num(sec)));
  }
  return with(clip, "cd", with(cd, "pe", with(pe, "n", fm::makeArr(std::move(L)))));
}

Value peJoin(const Value& clip, int note) {
  Value cd = clip.get("cd"), pe = cd.get("pe"), N = pe.get("n");
  std::vector<PeNote> Q = peNotes(clip);
  if (note < 0 || note >= (int)Q.size()) return Value();
  int next = -1;
  for (int i = 0; i < (int)Q.size(); ++i)
    if (i != note && Q[i].s >= Q[note].e - 0.02 && (next < 0 || Q[i].s < Q[next].s)) next = i;
  if (next < 0 || Q[next].s - Q[note].e > 0.3) return Value();
  const PeNote &a = Q[note], &b = Q[next];
  const double la = a.e - a.s, lb = b.e - b.s, w = lb / std::max(1e-9, la + lb);
  auto mix = [&](double x, double y) { return std::round((x + (y - x) * w) * 1000) / 1000; };  // the longer note counts more
  Value n = fm::objWithout(N.at((size_t)note), fm::key("pl"));
  n = with(n, "e", Value::num(b.e));
  n = with(n, "p", Value::num(mix(a.p, b.p)));
  for (auto [k, x, y, def] : {std::tuple{"d", a.d, b.d, 0.0}, {"dr", a.dr, b.dr, 0.0}, {"vb", a.vb, b.vb, 1.0}, {"fm", a.fm, b.fm, 0.0}, {"g", a.g, b.g, 0.0}}) {
    const double v = mix(x, y);
    n = std::fabs(v - def) < 1e-4 ? fm::objWithout(n, fm::key(k)) : with(n, k, Value::num(v));
  }
  std::vector<Value> L;
  for (int i = 0; i < (int)N.size(); ++i) if (i != next) L.push_back(i == note ? n : N.at((size_t)i));
  return with(clip, "cd", with(cd, "pe", with(pe, "n", fm::makeArr(std::move(L)))));
}

std::vector<PeNote> peFind(const std::vector<float>& mono, double sr) {
  std::vector<PeNote> o;
  if (mono.size() < 4096) return o;
  const al::aj::A2m A = al::aj::a2m(mono.data(), mono.size(), sr);
  const al::aj::CpeCurve C = al::aj::cpeCurve(A, 0, 1, sr);
  for (const auto& n : al::aj::cpeSeg(C)) { PeNote q; q.s = n.s; q.e = n.e; q.p = n.p; o.push_back(q); }
  return o;
}

// the render stage: the used part of the clip, its notes moved by cpeRender (the clip's transpose is already in the audio)
void peStage(clipfx::Buf& b, const clipfx::StageCtx& c) {
  if (b.frames() < 4096 || b.ch.empty()) return;
  const double sr = b.sr, t0 = c.off * c.spb();   // seconds of the recording where the used part starts
  const double sh = c.clip.get("cd").get("st").num() + c.clip.get("cd").get("ct").num() / 100;
  std::vector<float> m(b.frames(), 0.f);
  for (auto& ch : b.ch) for (size_t i = 0; i < m.size(); ++i) m[i] += ch[i] / (float)b.ch.size();
  const al::aj::A2m A = al::aj::a2m(m.data(), m.size(), sr);
  const al::aj::CpeCurve C = al::aj::cpeCurve(A, 0, 1, sr);
  std::vector<al::aj::CpeNote> notes;
  for (const PeNote& n : peNotes(c.clip)) {
    if (!peEdited(n)) continue;
    const double a = (n.s - t0) * sr, e = (n.e - t0) * sr;
    if (e <= 0 || a >= (double)b.frames()) continue;
    notes.push_back({a, e, n.p + sh, n.d, n.dr, n.vb, n.fm, n.g});
  }
  if (notes.empty()) return;
  al::aj::cpeRender(b.ch, sr, C.cv, C.hop, C.o0, notes, {});
}

namespace {

// the clip's notes as blobs: the clip's rectangle, the pitch range shown (two semitones of room)
struct Geo { double lo = 60, hi = 72; };
Geo geoOf(const std::vector<PeNote>& N) {
  Geo g; bool any = false;
  for (const PeNote& n : N) {
    const double p = n.p + n.d;
    if (!any) { g.lo = std::min(n.p, p); g.hi = std::max(n.p, p); any = true; }
    g.lo = std::min({g.lo, n.p, p}); g.hi = std::max({g.hi, n.p, p});
  }
  g.lo -= 2; g.hi += 2;
  if (g.hi - g.lo < 8) { const double m = (g.lo + g.hi) / 2; g.lo = m - 4; g.hi = m + 4; }
  return g;
}
float yOfP(const SkRect& r, const Geo& g, double p) { return r.bottom() - 4 - float((p - g.lo) / (g.hi - g.lo)) * (r.height() - 8); }
SkRect blob(const SkRect& r, const Geo& g, const song::Clip& c, double spb, const PeNote& n, double d, double x0, double ppb) {
  const double b0 = c.start + n.s / spb - c.off, b1 = c.start + n.e / spb - c.off;
  const float y = yOfP(r, g, n.p + d), h = std::max(4.f, std::min(10.f, r.height() / float(g.hi - g.lo)));
  return SkRect::MakeLTRB(float((b0 - x0) * ppb), y - h / 2, float((b1 - x0) * ppb), y + h / 2);
}
int noteAt(const SkRect& r, const Geo& g, const song::Clip& c, double spb, const std::vector<PeNote>& N, SkPoint p, double x0, double ppb) {
  for (int i = 0; i < (int)N.size(); ++i) if (blob(r, g, c, spb, N[(size_t)i], N[(size_t)i].d, x0, ppb).makeOutset(2, 4).contains(p.x(), p.y())) return i;
  return -1;
}

void findNotes(AppCore& app, const std::string& clipId) {
  song::Song* S = songOf(app);
  int ti, ci;
  if (!S || !S->findClip(clipId, ti, ci)) return;
  const song::Clip& c = S->tracks[ti].clips[ci];
  if (c.midi || c.buf.empty()) return;
  const std::string path = S->wavPath(c.buf);
  const double spb = 60.0 / S->bpm, a = std::max(0.0, c.off * spb - .25), b = (c.off + c.len) * spb + .25;
  gFinding = true; gFindingClip = clipId;
  AppCore* ap = &app;
  app.ui().notify("Finding the notes of the clip\u2026", 0);
  background(app, [ap, path, a, b, clipId]() -> std::function<void()> {
    clipfx::Buf w;
    std::string err;
    std::vector<PeNote> N;
    if (clipfx::readWav(path, w, &err) && w.frames()) {
      const size_t s0 = (size_t)std::min<double>((double)w.frames(), a * w.sr), s1 = (size_t)std::min<double>((double)w.frames(), b * w.sr);
      std::vector<float> m(s1 > s0 ? s1 - s0 : 0, 0.f);
      for (auto& ch : w.ch) for (size_t i = 0; i < m.size(); ++i) m[i] += ch[s0 + i] / (float)w.ch.size();
      N = peFind(m, w.sr);
      for (PeNote& n : N) { n.s += (double)s0 / w.sr; n.e += (double)s0 / w.sr; }
    }
    return [ap, clipId, N, err] {
      gFinding = false;
      song::Song* S = songOf(*ap);
      if (!S) return;
      if (N.empty()) { ap->ui().notify(err.empty() ? "No sung or played notes found in this clip (the Pitch tool works on one voice or instrument at a time)" : "Can't read the clip's audio: " + err, 2); return; }
      S->editClip(clipId, "Find the notes", [&](Value& c) { c = peWithFound(c, N); return true; });
      ap->arrangement()->edited(false);
      ap->ui().notify(std::to_string(N.size()) + " notes found: drag one up or down to retune it (Alt: free)", 1);
    };
  });
}

// the picked note, or null when it is gone
const song::Clip* picked(AppCore& app, PeNote* n) {
  song::Song* S = songOf(app);
  int ti, ci;
  if (!S || gPick.note < 0 || !S->findClip(gPick.clip, ti, ci)) return nullptr;
  std::vector<PeNote> N = peNotes(S->clipValue(gPick.clip));
  if (gPick.note >= (int)N.size()) return nullptr;
  *n = N[(size_t)gPick.note];
  return &S->tracks[ti].clips[ci];
}
bool change(AppCore& app, const char* label, const std::function<Value(const Value&)>& f) {
  song::Song* S = songOf(app);
  bool ok = false;
  S->editClip(gPick.clip, label, [&](Value& c) { Value v = f(c); ok = !v.isNull(); if (ok) c = v; return ok; });
  if (ok) { app.arrangement()->edited(false); pick(gPick.clip, gPick.note); }
  return ok;
}
}  // namespace

void pitchNeedNotes(AppCore& app, const std::string& clipId) {
  if (song::Song* S = songOf(app); S && !gFinding && peNotes(S->clipValue(clipId)).empty()) findNotes(app, clipId);
}
bool pitchField(AppCore& app, const char* key, double v) {
  PeNote n;
  if (!picked(app, &n)) return false;
  const std::string k = key;
  return change(app, k == "g" ? "Note level" : k == "fm" ? "Note formant" : "Note vibrato", [&](const Value& c) { return peSetField(c, gPick.note, key, v); });
}
bool pitchSplit(AppCore& app, double sec) {
  PeNote n;
  const song::Clip* c = picked(app, &n);
  if (!c) return false;
  if (sec < 0) {
    sec = (app.arrangement()->cursor() - c->start + c->off) * 60.0 / songOf(app)->bpm;
    if (sec < n.s + 0.03 || sec > n.e - 0.03) sec = (n.s + n.e) / 2;
  }
  return change(app, "Split a note", [&](const Value& v) { return peSplit(v, gPick.note, sec); });
}
bool pitchJoin(AppCore& app) {
  PeNote n;
  if (!picked(app, &n)) return false;
  return change(app, "Join two notes", [&](const Value& v) { return peJoin(v, gPick.note); });
}

void installPitch(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  clipfx::registerStage(25, "pitchEdit", [](clipfx::Buf& b, const clipfx::StageCtx& c) { peStage(b, c); },
                        [](const Value& clip) { return peActive(clip); });
  ui::ArrangeScreen* A = app.arrangement();
  // the blobs, over the clips while the tool is on
  auto before = A->timelineOver;
  A->timelineOver = [ap, before](SkCanvas* cv, const SkRect& area, double x0, double ppb) {
    if (before) before(cv, area, x0, ppb);
    ui::ArrangeScreen* A = ap->arrangement();
    song::Song* S = songOf(*ap);
    if (!S || A->tool != ui::ArrangeScreen::Tool::Pitch) return;
    const double spb = 60.0 / S->bpm;
    SkPaint fill, line, ghost;
    fill.setAntiAlias(true); line.setAntiAlias(true); ghost.setAntiAlias(true);
    line.setStyle(SkPaint::kStroke_Style); line.setStrokeWidth(1.2f);
    ghost.setStyle(SkPaint::kStroke_Style); ghost.setStrokeWidth(1); ghost.setColor(0x66ffffff);
    for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
      if (S->tracks[ti].hidden) continue;
      for (size_t ci = 0; ci < S->tracks[ti].clips.size(); ++ci) {
        const song::Clip& c = S->tracks[ti].clips[ci];
        if (c.midi) continue;
        std::vector<PeNote> N = peNotes(S->clipValue(c.id));
        if (N.empty()) continue;
        const float y = A->rowTop((int)ti) - A->view().y0, h = A->rowHeight((int)ti);
        const SkRect r = SkRect::MakeLTRB(float((c.start - x0) * ppb), y + 2, float((c.start + c.len - x0) * ppb), y + h - 2);
        if (r.right() < 0 || r.left() > area.width() || r.bottom() < 0 || r.top() > area.height()) continue;
        cv->save();
        cv->clipRect(r);
        const Geo g = geoOf(N);
        for (int i = 0; i < (int)N.size(); ++i) {
          const PeNote& n = N[(size_t)i];
          const bool drag = gDrag.clip == c.id && gDrag.note == i;
          const double d = drag ? gDrag.d : n.d;
          const SkRect b = blob(r, g, c, spb, n, d, x0, ppb);
          if (std::fabs(d) > 1e-4) cv->drawRoundRect(blob(r, g, c, spb, n, 0, x0, ppb), 3, 3, ghost);
          fill.setColor(drag ? 0xffffd166 : std::fabs(d) > 1e-4 ? 0xe0ffb35c : 0xd08fd3ff);
          cv->drawRoundRect(b, 3, 3, fill);
          const bool on = gPick.clip == c.id && gPick.note == i;
          line.setColor(on ? 0xffffffff : 0xaa000000);
          cv->drawRoundRect(b, 3, 3, line);
          if (n.g != 0 || n.fm != 0 || n.vb != 1) {  // level, formant or vibrato changed: a small dot
            fill.setColor(0xffffd166);
            cv->drawCircle(b.right() - 4, b.top() - 4, 2, fill);
          }
        }
        cv->restore();
      }
    }
  };
  // press a blob and drag it; press a clip without notes: find them
  A->toolGesture = [ap](int phase, const std::string& clipId, SkPoint p, const SkRect& r, uint32_t mods, int clicks) -> bool {
    song::Song* S = songOf(*ap);
    ui::ArrangeScreen* A = ap->arrangement();
    if (!S) return false;
    int ti, ci;
    if (phase == 0) {
      if (!S->findClip(clipId, ti, ci)) return false;
      const song::Clip& c = S->tracks[ti].clips[ci];
      if (c.midi || c.buf.empty()) { ap->ui().notify("The Pitch tool works on audio clips", 0); return true; }
      std::vector<PeNote> N = peNotes(S->clipValue(clipId));
      if (N.empty()) { if (!gFinding) findNotes(*ap, clipId); return true; }
      const double spb = 60.0 / S->bpm;
      const int k = noteAt(r, geoOf(N), c, spb, N, p, A->view().x0, A->view().ppb);
      pick(clipId, k);
      A->timeline()->invalidate();
      if (k < 0) return true;
      if (clicks >= 2) {  // double-click: the note back where it was sung
        S->editClip(clipId, "Reset a note's pitch", [&](Value& v) { v = peSetShift(v, k, 0); return true; });
        A->edited(false);
        return true;
      }
      gDrag = {clipId, k, p.y(), N[(size_t)k].d, N[(size_t)k].d, false};
      return true;
    }
    if (gDrag.note < 0 || gDrag.clip != clipId) return true;
    if (phase == 1) {
      std::vector<PeNote> N = peNotes(S->clipValue(clipId));
      const Geo g = geoOf(N);
      const double perSemi = (r.height() - 8) / (g.hi - g.lo);
      double d = gDrag.d0 + (gDrag.y0 - p.y()) / std::max(1.0, perSemi);
      if (!(mods & kAlt)) d = std::round(N[(size_t)gDrag.note].p + d) - N[(size_t)gDrag.note].p;  // to the nearest semitone
      gDrag.moved = gDrag.moved || std::fabs(d - gDrag.d) > 1e-6;
      gDrag.d = d;
      A->liveEdited();
      return true;
    }
    // up: one undo step
    if (gDrag.moved) {
      const int k = gDrag.note; const double d = gDrag.d;
      S->editClip(clipId, "Retune a note", [&](Value& v) { v = peSetShift(v, k, d); return true; });
      A->edited(false);
    }
    gDrag = Drag();
    return true;
  };
  // right-click a note with the tool on: its commands, on top of the clip's own menu
  auto clipMenu = A->clipMenuExtra;
  A->clipMenuExtra = [ap, clipMenu](const std::string& id, std::vector<ui::MenuItem>& items) {
    if (clipMenu) clipMenu(id, items);
    ui::ArrangeScreen* A = ap->arrangement();
    song::Song* S = songOf(*ap);
    int ti, ci;
    if (A->tool != ui::ArrangeScreen::Tool::Pitch || !S || !S->findClip(id, ti, ci) || S->tracks[ti].clips[ci].midi) return;
    const song::Clip& c = S->tracks[ti].clips[ci];
    std::vector<PeNote> N = peNotes(S->clipValue(id));
    if (N.empty()) return;
    const SkRect tl = A->timeline()->winRect();
    const SkPoint p{A->menuAt.x() - tl.left(), A->menuAt.y() - tl.top()};
    const double spb = 60.0 / S->bpm;
    const int k = noteAt(A->timeline()->clipRect(ti, ci), geoOf(N), c, spb, N, p, A->view().x0, A->view().ppb);
    if (k < 0) return;
    pick(id, k);
    const double sec = (A->view().x0 + p.x() / A->view().ppb - c.start + c.off) * spb;
    std::vector<ui::MenuItem> top;
    top.push_back({"Split the note here", [ap, sec] { if (!pitchSplit(*ap, sec)) ap->ui().notify("Too close to the note's end to split", 0); }});
    top.push_back({"Join with the next note", [ap] { if (!pitchJoin(*ap)) ap->ui().notify("No note close behind this one", 0); }});
    top.push_back({"Put the note back as sung", [ap, id, k] {
      songOf(*ap)->editClip(id, "Reset a note", [&](Value& v) { v = peSetShift(v, k, 0); for (const char* f : {"g", "fm", "dr"}) v = peSetField(v, k, f, 0); v = peSetField(v, k, "vb", 1); return true; });
      ap->arrangement()->edited(false);
      pick(id, k);
    }});
    top.push_back({"-"});
    items.insert(items.begin(), top.begin(), top.end());
  };
  C("cpt.tool", "Pitch tool: retune the notes of an audio clip right on the clip", "Edit", "pitch tool retune tune notes vocal melodyne correct", [ap] {
    ui::ArrangeScreen* A = ap->arrangement();
    const bool on = A->tool != ui::ArrangeScreen::Tool::Pitch;
    A->setTool(on ? ui::ArrangeScreen::Tool::Pitch : ui::ArrangeScreen::Tool::Pointer);
    if (on) {
      ap->ui().notify("Pitch tool: press an audio clip to find its notes, drag a note up or down to retune it (Alt: free)", 0);
      song::Song* S = songOf(*ap);  // the selected audio clip: its notes at once
      if (S) for (const std::string& id : A->selected()) {
        int ti, ci;
        if (S->findClip(id, ti, ci) && !S->tracks[ti].clips[ci].midi && peNotes(S->clipValue(id)).empty()) { findNotes(*ap, id); break; }
      }
    } else ap->ui().notify("Pointer tool", 0);
  }, [ap] { return ap->arrangement()->tool == ui::ArrangeScreen::Tool::Pitch; });
}

}  // namespace fn::rest
