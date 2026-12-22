// Fortuan Native (task NGP8): the Pitch tool (the page's cpt.tool and the Pitch Editor's data, task CPE / CPT).
// The notes live in the clip (c.cd.pe = {on, f, key, sc, n: [{s, e, p, d, dr, vb, fm, g, t, k, pl}]}, seconds of the recording,
// the page's format) and the clip renders once through the render stage 'pitchEdit' (order 25) with 421Thalamus'
// pitch-synchronous shifter (cpeRender): untouched audio stays as it is. What you see and drag: pitch_bar.cpp.
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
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
#include "rest/clip_modes.h"
#include "rest/pitch_bar.h"
#include "rest/rest_util.h"
#include "spectral/view.h"
#include "../../engine/jobs/aj_pitch.h"

namespace fn::rest {

using fm::Value;

namespace {
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o.isObj() ? o : fm::emptyObj(), fm::key(k), std::move(v)); }
}  // namespace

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
    q.t = n.get("t").num(); q.k = n.get("k").isNum() && n.get("k").num() > 0 ? n.get("k").num() : 1;
    Value l = n.get("pl");
    bool drawn = false;
    for (size_t k = 0; k < l.size(); ++k) { drawn = drawn || l.at(k).isNum(); q.pl.push_back(l.at(k).isNum() ? l.at(k).num() : std::nan("")); }
    if (!drawn || q.pl.size() < 2) q.pl.clear();
    o.push_back(q);
  }
  return o;
}

bool peEdited(const PeNote& n) { return n.d != 0 || n.dr != 0 || n.vb != 1 || n.fm != 0 || n.g != 0 || n.t != 0 || n.k != 1 || !n.pl.empty(); }

bool peActive(const Value& clip) {
  Value pe = clip.get("cd").get("pe");
  if (!pe.isObj() || (pe.get("on").isBool() && !pe.get("on").boolean())) return false;
  for (const PeNote& n : peNotes(clip)) if (peEdited(n)) return true;
  return false;
}

Value peWithNotes(const Value& clip, const std::vector<PeNote>& notes) {
  std::vector<Value> N;
  for (const PeNote& n : notes) {
    fm::ObjBuilder b;
    auto num = [&](const char* k, double v, double def) { if (v != def) b.set(fm::key(k), Value::num(v)); };
    b.set(fm::key("s"), Value::num(n.s)); b.set(fm::key("e"), Value::num(n.e)); b.set(fm::key("p"), Value::num(n.p));
    num("d", n.d, 0); num("dr", n.dr, 0); num("vb", n.vb, 1); num("fm", n.fm, 0); num("g", n.g, 0); num("t", n.t, 0); num("k", n.k, 1);
    if (!n.pl.empty()) {
      std::vector<Value> l;
      for (double v : n.pl) l.push_back(std::isnan(v) ? Value::null() : Value::num(v));
      b.set(fm::key("pl"), fm::makeArr(std::move(l)));
    }
    N.push_back(b.build());
  }
  Value cd = clip.get("cd");
  return with(clip, "cd", with(cd, "pe", with(cd.get("pe"), "n", fm::makeArr(std::move(N)))));
}

std::vector<std::pair<double, double>> peTimeMap(const std::vector<PeNote>& notes, double t0, double len, double sr) {
  std::vector<std::pair<double, double>> o;
  if (std::none_of(notes.begin(), notes.end(), [](const PeNote& n) { return n.t != 0 || n.k != 1; })) return o;
  std::vector<PeNote> L = notes;
  std::sort(L.begin(), L.end(), [](const PeNote& a, const PeNote& b) { return a.s < b.s; });
  o.push_back({0, 0});
  for (const PeNote& n : L) {
    const double a = std::max(n.s, t0), e = std::min(n.e, t0 + len);  // the part of the note this audio has
    if (e <= a) continue;
    o.push_back({(a - t0) * sr, (n.at(a) - t0) * sr});
    o.push_back({(e - t0) * sr, (n.at(e) - t0) * sr});
  }
  o.push_back({len * sr, len * sr});
  const double q = sr / 44100;
  for (size_t i = 1; i < o.size(); ++i) { o[i].first = std::max(o[i].first, o[i - 1].first + q); o[i].second = std::max(o[i].second, o[i - 1].second + q); }
  return o;
}

Value peWithFound(const Value& clip, const std::vector<PeNote>& found) {
  // edits move over to the new note that overlaps them most (the page's cpeFind again)
  const std::vector<PeNote> old = peNotes(clip);
  std::vector<PeNote> N = found;
  for (PeNote& n : N) {
    const PeNote* best = nullptr; double bo = 0;
    for (const PeNote& o : old) { const double ov = std::min(n.e, o.e) - std::max(n.s, o.s); if (ov > bo) { bo = ov; best = &o; } }
    if (!best || bo <= .5 * (n.e - n.s) || !peEdited(*best)) continue;
    const PeNote f = n;
    n = *best;
    n.s = f.s; n.e = f.e; n.p = f.p;
    if (best->d != 0) n.d = std::round((best->p + best->d - f.p) * 1000) / 1000;
  }
  Value cd = clip.get("cd");
  Value pe = with(with(cd.get("pe"), "on", Value::boolean(true)), "f", Value::num(1));
  return peWithNotes(with(clip, "cd", with(cd, "pe", pe)), N);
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
  const std::vector<PeNote> all = peNotes(c.clip);
  for (const PeNote& n : all) {
    if (!peEdited(n)) continue;
    const double a = (n.s - t0) * sr, e = (n.e - t0) * sr;
    if (e <= 0 || a >= (double)b.frames()) continue;
    notes.push_back({a, e, n.p + sh, n.d, n.dr, n.vb, n.fm, n.g, !n.pl.empty(), n.pl});
  }
  if (notes.empty()) return;
  al::aj::cpeRender(b.ch, sr, C.cv, C.hop, C.o0, notes, peTimeMap(all, t0, (double)b.frames() / sr, sr));
}

void installPitch(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  clipfx::registerStage(25, "pitchEdit", [](clipfx::Buf& b, const clipfx::StageCtx& c) { peStage(b, c); },
                        [](const Value& clip) { return peActive(clip); });
  ui::ArrangeScreen* A = app.arrangement();
  PitchBar* B = A->add<PitchBar>(app, A);
  A->inClip = B;
  installClipModes(app, B);
  spectral::notesHook() = [B](const std::string& id) { if (B->clipId() != id) B->open(id); };  // the Spectrum window's Notes button
  // the Pitch tool pressed on a clip: it opens there; inside the open clip the press belongs to its notes
  A->toolGesture = [A, B](int phase, const std::string& id, SkPoint p, const SkRect&, uint32_t mods, int clicks) -> bool {
    if (A->inClip != B && A->editingIn(id)) return A->inClip->press(phase, p, mods, clicks) || phase > 0;  // Slices, Spectral
    if (B->clipId() == id) return B->press(phase, p, mods, clicks) || phase > 0;
    if (phase == 0) B->open(id);
    return true;
  };
  C("cpt.tool", "Pitch tool: retune the notes of an audio clip right on the clip", "Edit", "pitch tool retune tune notes vocal melodyne correct", [ap, B] {
    ui::ArrangeScreen* A = ap->arrangement();
    const bool on = A->tool != ui::ArrangeScreen::Tool::Pitch;
    A->setTool(on ? ui::ArrangeScreen::Tool::Pitch : ui::ArrangeScreen::Tool::Pointer);
    if (!on) return;
    song::Song* S = songOf(*ap);  // the selected audio clip opens at once
    if (S) for (const std::string& id : A->selected()) {
      int ti, ci;
      if (S->findClip(id, ti, ci) && !S->tracks[ti].clips[ci].midi) { B->open(id); return; }
    }
    ap->ui().notify("Click an audio clip: its sung or played notes show on the clip, drag them up or down to retune", 0);
  }, [ap] { return ap->arrangement()->tool == ui::ArrangeScreen::Tool::Pitch; });
}

}  // namespace fn::rest
