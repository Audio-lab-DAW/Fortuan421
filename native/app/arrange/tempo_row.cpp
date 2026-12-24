
#include "core/ui/label_text.h"// Fortuan Native (task RST-A): see tempo_row.h.
#include "arrange/tempo_row.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "clips/clips.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"

namespace fn::ui {
namespace {
constexpr SkColor kTempo = 0xfff5c84c, kSig = 0xffb583ff;

MenuItem item(std::string label, std::function<void()> run) {
  MenuItem m;
  m.label = std::move(label);
  m.run = std::move(run);
  return m;
}
MenuItem line() { return item("-", nullptr); }
MenuItem head(std::string label) { MenuItem m = item(std::move(label), nullptr); m.disabled = true; return m; }

// the tempo changes as the song keeps them now
std::vector<song::TempoPt>& pointsOf(ArrangeScreen* s) { return s->song()->tempo.pts; }

void applyTempo(ArrangeScreen* s, const std::vector<song::TempoPt>& L, const char* label = "Tempo change") {
  if (s->song()->setTempoMap(L, false, label)) s->edited(true);
}

void askBpm(ArrangeScreen* s, int i) {
  if (!s->window() || i < 0 || i >= (int)pointsOf(s).size()) return;
  askText(*s->window(), i ? "Tempo from here (BPM)" : "Tempo at the start (BPM)", bpmText(pointsOf(s)[(size_t)i].bpm), [s, i](const std::string& t) {
    std::string u = t;
    std::replace(u.begin(), u.end(), ',', '.');
    const double v = std::atof(u.c_str());
    if (!s->song() || i >= (int)pointsOf(s).size() || !(v > 0)) return;
    auto L = pointsOf(s);
    L[(size_t)i].bpm = std::clamp(v, 20.0, 400.0);
    applyTempo(s, L);
  });
}
}  // namespace

std::string bpmText(double v) {
  char t[32];
  std::snprintf(t, sizeof t, "%.3f", v);
  std::string s = t;
  while (s.back() == '0') s.pop_back();
  if (s.back() == '.') s.pop_back();
  return s;
}

std::vector<MenuItem> signatureItems(ArrangeScreen* s, double beat) {
  std::vector<MenuItem> v;
  const song::SigMap& G = s->song()->sigs;
  const double b = G.nearestBar(beat);
  const song::SigMap::Pos at = G.pos(b + 1e-6);
  v.push_back(head("Time signature from bar " + std::to_string(at.bar + 1)));
  static const int kinds[][2] = {{4, 4}, {3, 4}, {2, 4}, {5, 4}, {6, 8}, {7, 8}, {9, 8}, {12, 8}, {5, 8}, {7, 4}};
  for (auto& q : kinds) {
    const int n = q[0], d = q[1];
    MenuItem m = item(std::to_string(n) + "/" + std::to_string(d), [s, b, n, d] { if (s->song()->addSig(b, n, d)) s->edited(true); });
    m.check = true;
    m.checked = at.sig->n == n && at.sig->d == d;
    v.push_back(std::move(m));
  }
  v.push_back(item("Other…", [s, b, at0 = std::to_string(at.sig->n) + "/" + std::to_string(at.sig->d)] {
    askText(*s->window(), "Time signature, for example 11/8", at0, [s, b](const std::string& t) {
      int n = 0, d = 0;
      const bool ok = std::sscanf(t.c_str(), " %d / %d", &n, &d) == 2 && n >= 1 && n <= 32 && (d == 1 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32);
      if (!ok) { s->window()->notify("Type it like 7/8 (the second number is 1, 2, 4, 8, 16 or 32)", 2); return; }
      if (s->song() && s->song()->addSig(b, n, d)) s->edited(true);
    });
  }));
  return v;
}

// ============================================================================================ the lane

void ArrTempoRow::scale(double& lo, double& hi) const {
  if (fDot >= 0) { lo = fLo; hi = fHi; return; }
  lo = 1e9; hi = 0;
  for (const song::TempoPt& p : pointsOf(fS)) { lo = std::min(lo, p.bpm); hi = std::max(hi, p.bpm); }
  if (hi - lo < 20) { const double m = (hi + lo) / 2; lo = m - 10; hi = m + 10; }
  lo -= 4; hi += 4;
}

SkPoint ArrTempoRow::dotAt(int i) const {
  double lo, hi;
  scale(lo, hi);
  const song::TempoPt& p = pointsOf(fS)[(size_t)i];
  return {float((p.b - fS->view().x0) * fS->view().ppb), float(4 + (1 - (p.bpm - lo) / (hi - lo)) * (kH - 14))};
}

SkRect ArrTempoRow::tagAt(int i) const {
  const song::SigPt& g = fS->song()->sigs.list[(size_t)i];
  return SkRect::MakeXYWH(float((g.b - fS->view().x0) * fS->view().ppb) + 1, kH - 15, g.n > 9 || g.d > 9 ? 32.f : 25.f, 13);
}

int ArrTempoRow::dotUnder(SkPoint p) const {
  for (int i = (int)pointsOf(fS).size() - 1; i >= 0; --i) { const SkPoint d = dotAt(i); if (std::hypot(p.x() - d.x(), p.y() - d.y()) < 8) return i; }
  return -1;
}
int ArrTempoRow::tagUnder(SkPoint p) const {
  for (int i = (int)fS->song()->sigs.list.size() - 1; i >= 0; --i) if (tagAt(i).contains(p.x(), p.y())) return i;
  return -1;
}

void ArrTempoRow::paint(SkCanvas* c, const Ctx& x) {
  const float W = area().right(), L0 = area().left();
  c->drawRect(area(), fillP(pageC(0xff0f1116)));
  c->drawLine(L0, kH - 0.5f, W, kH - 0.5f, lineP(pageC(0xff24272c)));
  if (!fS->song()) return;
  const ArrView& v = fS->view();
  const auto& P = pointsOf(fS);
  const song::SigMap& G = fS->song()->sigs;
  auto xOf = [&](double b) { return float((b - v.x0) * v.ppb); };
  // bar lines, at least 24 points apart
  {
    const double end = v.x0 + W / v.ppb;
    int bar = G.pos(std::max(0.0, v.x0 + L0 / v.ppb)).bar;
    for (int k = 0; k < 4000; ++k) {
      const double b = G.barStart(bar);
      if (b > end) break;
      const float gx = std::floor(xOf(b)) + 0.5f;
      c->drawLine(gx, 0, gx, kH, lineP(pageC(0xff1d2026)));
      bar += std::max(1, (int)std::ceil(24 / std::max(0.01, G.at(b).barLen() * v.ppb)));
    }
  }
  // the tempo line: level or gliding to the next point, a step where it jumps
  SkPath l;
  l.moveTo(xOf(0), dotAt(0).y());
  for (size_t i = 0; i < P.size(); ++i) {
    const SkPoint d = dotAt((int)i);
    if (i) { if (!P[i - 1].ramp) l.lineTo(d.x(), dotAt((int)i - 1).y()); l.lineTo(d); }
  }
  l.lineTo(std::max(W, dotAt((int)P.size() - 1).x()) + 2, dotAt((int)P.size() - 1).y());
  SkPath f = l;
  f.lineTo(std::max(W, dotAt((int)P.size() - 1).x()) + 2, kH);
  f.lineTo(xOf(0), kH);
  f.close();
  c->drawPath(f, fillP(withAlpha(kTempo, 0.12f)));
  SkPaint lp = lineP(kTempo, 1.6f);
  lp.setAntiAlias(true);
  c->drawPath(l, lp);
  for (size_t i = 0; i < P.size(); ++i) {
    const SkPoint d = dotAt((int)i);
    if (d.x() < L0 - 90 || d.x() > W + 10) continue;
    const bool on = (int)i == fSel || (int)i == fDot;
    c->drawCircle(d.x(), d.y(), on ? 4.5f : 3.5f, fillP(on ? SK_ColorWHITE : kTempo));
    const std::string t = bpmText(P[i].bpm) + (P[i].ramp && i + 1 < P.size() ? " ↗" : "");
    textAt(c, x, t, d.x() + 7, std::clamp(d.y() + (d.y() < 14 ? 11 : -3), 10.f, kH - 17), 10, kTempo, true, true);
  }
  for (size_t i = 0; i < G.list.size(); ++i) {
    const SkRect r = tagAt((int)i);
    if (r.right() < L0 || r.left() > W) continue;
    c->drawRRect(SkRRect::MakeRectXY(r, 3, 3), fillP(withAlpha(kSig, (int)i == fTag ? 0.5f : 0.25f)));
    const std::string t = std::to_string(G.list[i].n) + "/" + std::to_string(G.list[i].d);
    textAt(c, x, t, r.centerX() - textW(x, t, 9.5f, true) / 2, r.bottom() - 3.2f, 9.5f, kSig, true, true);
  }
}

bool ArrTempoRow::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (!S) return false;
  const ArrView& v = fS->view();
  const double b = std::max(0.0, v.x0 + p.x() / v.ppb);
  const bool free = e.mods & kAlt, fine = e.mods & kShift;
  if (e.kind == PointerEvent::Down) {
    const int dot = dotUnder(p), tag = dot < 0 ? tagUnder(p) : -1;
    const SkPoint at{winRect().left() + p.x(), winRect().top() + p.y()};
    if (e.button == 1) {
      std::vector<MenuItem> m;
      if (dot >= 0) {
        fSel = dot;
        invalidate();
        const song::TempoPt q = S->tempo.pts[(size_t)dot];
        const bool next = dot + 1 < (int)S->tempo.pts.size();
        m.push_back(head("Tempo change · " + bpmText(q.bpm) + " BPM"));
        m.push_back(item("Set the tempo…", [this, dot] { askBpm(fS, dot); }));
        for (bool ramp : {false, true}) {
          MenuItem r = item(ramp ? "Glide to the next tempo" : "Jump to the next tempo", [this, dot, ramp] {
            auto L = pointsOf(fS);
            if (dot >= (int)L.size()) return;
            L[(size_t)dot].ramp = ramp;
            applyTempo(fS, L);
          });
          r.check = true;
          r.checked = q.ramp == ramp;
          r.disabled = !next;
          m.push_back(std::move(r));
        }
        m.push_back(line());
        for (auto& i : signatureItems(fS, q.b)) m.push_back(std::move(i));
        if (dot > 0) {
          m.push_back(line());
          MenuItem d = item("Delete this tempo change", [this, dot] {
            auto L = pointsOf(fS);
            if (dot >= (int)L.size()) return;
            L.erase(L.begin() + dot);
            fSel = -1;
            applyTempo(fS, L, "Delete tempo change");
          });
          d.danger = true;
          m.push_back(std::move(d));
        }
      } else {
        const double sb = tag >= 0 ? S->sigs.list[(size_t)tag].b : b;
        if (tag < 0) {
          m.push_back(item("Add a tempo change here", [this, b] { fS->addTempoChange(fS->snapBeat(b, false)); }));
          m.push_back(line());
        }
        for (auto& i : signatureItems(fS, sb)) m.push_back(std::move(i));
        m.push_back(line());
        if (tag > 0) {
          MenuItem d = item("Delete this time signature change", [this, tag] {
            auto L = fS->song()->sigs.list;
            if (tag >= (int)L.size()) return;
            L.erase(L.begin() + tag);
            if (fS->song()->setSigMap(L, false, "Delete time signature")) fS->edited(true);
          });
          d.danger = true;
          m.push_back(std::move(d));
        }
        if (tag < 0) m.push_back(item("Hide the tempo lane", [this] { fS->showTempoLane(false); }));
      }
      openMenu(*window(), std::move(m), at);
      return true;
    }
    if (e.button != 0) return false;
    if (e.clicks >= 2) {
      fDot = fTag = -1;
      if (dot >= 0) askBpm(fS, dot);
      else if (tag < 0) fS->addTempoChange(fS->snapBeat(b, free));
      return true;
    }
    fSel = dot;
    fMoved = false;
    fP0 = p;
    fT0 = S->tempo.pts;
    fG0 = S->sigs.list;
    if (dot >= 0) { double lo, hi; fDot = -1; scale(lo, hi); fLo = lo; fHi = hi; }
    fDot = dot;
    fTag = tag > 0 ? tag : -1;  // the song's first signature stays at bar 1
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && window() && window()->captured() == this) {
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
    if (fDot >= 0 && fDot < (int)fT0.size()) {
      auto L = fT0;
      song::TempoPt& q = L[(size_t)fDot];
      const double per = (fHi - fLo) / (kH - 14), d = (fP0.y() - p.y()) * per;
      q.bpm = fine ? std::round((q.bpm + d * 0.1) * 10) / 10 : std::round(q.bpm + d);
      q.bpm = std::clamp(q.bpm, 20.0, 400.0);
      if (fDot > 0 && std::fabs(p.x() - fP0.x()) >= 3) {
        const double lo = L[(size_t)fDot - 1].b + 0.25, hi = fDot + 1 < (int)L.size() ? L[(size_t)fDot + 1].b - 0.25 : 1e9;
        if (hi >= lo) q.b = std::clamp(fS->snapBeat(q.b + (p.x() - fP0.x()) / v.ppb, free), lo, hi);
      }
      fMoved = true;
      if (S->setTempoMap(L, true)) fS->tempoLive();
    } else if (fTag > 0 && fTag < (int)fG0.size()) {
      auto L = fG0;
      const double lo = L[(size_t)fTag - 1].b + L[(size_t)fTag - 1].barLen(), hi = fTag + 1 < (int)L.size() ? L[(size_t)fTag + 1].b : 1e9;
      const song::SigPt& before = L[(size_t)fTag - 1];  // it moves along the bars of the signature before it
      const double nb = before.b + std::round((b - before.b) / before.barLen()) * before.barLen();
      if (nb < lo - 1e-9 || nb >= hi - 1e-9) return true;
      L[(size_t)fTag].b = nb;
      fMoved = true;
      if (S->setSigMap(L, true)) fS->tempoLive();
    }
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    const bool was = fMoved;
    fDot = fTag = -1;
    fMoved = false;
    if (was) { S->endGesture(); fS->edited(true); }
    invalidate();
    return true;
  }
  return false;
}

// ============================================================================================ its head

void ArrTempoHead::beatTo(double beat) {
  song::Song* S = fS->song();
  if (!S) return;
  const std::string b = bpmText(S->tempo.bpmAt(beat));
  const song::SigPt& g = S->sigs.at(beat);
  const std::string s = std::to_string(g.n) + "/" + std::to_string(g.d);
  if (b != fBpm || s != fSig) { fBpm = b; fSig = s; invalidate(); }
}

void ArrTempoHead::paint(SkCanvas* c, const Ctx& x) {
  SkPaint card = fillP(x.th.panel2);
  card.setAntiAlias(true);
  c->drawRRect(SkRRect::MakeRectXY(bounds().makeInset(0, ArrHeaders::cardGap()), ArrHeaders::masterR(), ArrHeaders::masterR()), card);
  labelAt(c, x, "Tempo", 10, 26.5f, x.th.fs1, x.th.lab, 48);
  textAt(c, x, fBpm, 62, 27, 13, kTempo, true, true);
  textAt(c, x, fSig, bounds().width() - 12 - textW(x, fSig, 12, true), 27, 12, kSig, true, true);
}

bool ArrTempoHead::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 1 && fS->song()) {
    openMenu(*window(), fS->tempoItems(fS->beatNow()), {winRect().left() + p.x(), winRect().top() + p.y()});
    return true;
  }
  return false;
}

// ============================================================================================ the screen's side

void ArrangeScreen::showTempoLane(bool on) {
  if (onTempoLane) onTempoLane(on);  // the setting, which comes back through setTempoLane
  else setTempoLane(on);
}

void ArrangeScreen::setTempoLane(bool on) {
  if (on == !fTempoRow->hidden()) return;
  fTempoRow->setHidden(!on);
  fTempoHead->setHidden(!on);
  if (on) fTempoHead->beatTo(fBeat);
  relayout();
}

void ArrangeScreen::tempoLive() {
  fTempoRow->invalidate();
  fTempoHead->beatTo(fBeat);
  fTimeline->invalidate();
  fRuler->invalidate();
  if (!playing() && fTempoGrab < 0) fTempo->setValue(fSong->bpm);
}

void ArrangeScreen::addTempoChange(double beat) {
  if (!fSong) return;
  beat = std::max(0.25, beat);
  auto L = fSong->tempo.pts;
  for (const song::TempoPt& q : L) if (std::fabs(q.b - beat) < 1e-6) return;
  song::TempoPt p;
  p.b = beat;
  p.bpm = std::round(fSong->tempo.bpmAt(beat) * 1000) / 1000;
  L.push_back(p);
  std::stable_sort(L.begin(), L.end(), [](const song::TempoPt& a, const song::TempoPt& b) { return a.b < b.b; });
  if (fSong->setTempoMap(L, false, "Add tempo change")) edited(true);
  showTempoLane(true);
}

std::vector<MenuItem> ArrangeScreen::tempoItems(double beat) {
  std::vector<MenuItem> v;
  if (!fSong) return v;
  const bool on = !fTempoRow->hidden();
  v.push_back(item(on ? "Hide the tempo and time signature lane" : "Show the tempo and time signature lane", [this, on] { showTempoLane(!on); }));
  v.push_back(item("Add a tempo change at the playhead", [this, beat] { addTempoChange(snapBeat(beat, false)); }));
  MenuItem s = item("Time signature", nullptr);
  s.kids = signatureItems(this, beat);
  v.push_back(std::move(s));
  return v;
}

std::vector<MenuItem> ArrangeScreen::skipItems() {
  std::vector<MenuItem> v;
  if (!fSong) return v;
  if (fSong->skipB > fSong->skipA) {
    v.push_back(item("Loop this part instead", [this] {
      const double a = fSong->skipA, b = fSong->skipB;
      setSkip(0, 0);
      fSong->setLoop(true, a, b);
      fEngine->setLoop(true, a, b);
      edited(false);
    }));
    v.push_back(item("Stop skipping it", [this] { setSkip(0, 0); }));
  }
  if (fSong->loopB > fSong->loopA)
    v.push_back(item("Skip this range when playing", [this] {
      const double a = fSong->loopA, b = fSong->loopB;
      if (fSong->loopOn) toggleLoop();  // the range is left out now, not repeated
      setSkip(a, b);
    }));
  return v;
}

void ArrangeScreen::setSkip(double a, double b) {
  if (fSong && fSong->setSkip(a, b)) edited(false);
}

// While it plays: from the skipped part's start straight to its end. Armed only when the playhead came from before it, so
// a play from inside the part is heard.
void ArrangeScreen::skipStep(double beat) {
  if (!(fSong->skipB > fSong->skipA) || recordingAudio) { fSkipArm = false; return; }
  if (beat < fSong->skipA) { fSkipArm = true; return; }
  if (!fSkipArm) return;
  fSkipArm = false;
  if (beat >= fSong->skipB) return;
  const bool loopEnds = fSong->loopOn && fSong->loopB > fSong->loopA && fSong->loopB <= fSong->skipB && fSong->loopA < fSong->skipA;
  ++stats.skips;
  fEngine->play(loopEnds ? fSong->loopA : fSong->skipB + (beat - fSong->skipA));
}

}  // namespace fn::ui
