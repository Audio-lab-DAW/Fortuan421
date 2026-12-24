// Fortuan Native: the looping envelopes under the docked loops (the old app's odkEnvStrip and its mouse). Each envelope is a
// strip at its real length from the dock's start line, with its own sweep line (LoopDock::moving). Drag a dot, click empty
// space for a new one, double-click a dot to remove it, right-click for the length and the shapes. The dots in hand are kept
// here and written once, when the mouse lets go. What they do to the sound: song/env_loop.cpp.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "song/shape.h"

namespace fn::ui {
namespace {
struct Look { const char *key, *name; SkColor col; };
constexpr Look kLooks[] = {{"vol", "Volume", 0xffffe08a}, {"pan", "Pan", 0xff8fe3ff}, {"cut", "Filter cutoff", 0xffb583ff}, {"res", "Resonance", 0xffff9a8a}};
const Look& lookOf(const std::string& k) { for (const Look& l : kLooks) if (k == l.key) return l; return kLooks[0]; }
std::string lenText(double b) {
  if (std::fabs(b - 2) < 1e-6) return "½ bar";
  if (b < 4 - 1e-6) return b == 1 ? "1 beat" : std::to_string((int)std::lround(b)) + " beats";
  const int n = (int)std::lround(b / 4);
  return std::to_string(n) + (n == 1 ? " bar" : " bars");
}
MenuItem row(const std::string& label, bool on, std::function<void()> run) { MenuItem m; m.label = label; m.check = true; m.checked = on; m.run = std::move(run); return m; }
}  // namespace

std::vector<LoopDock::Strip> LoopDock::strips() const {
  std::vector<Strip> r;
  const song::Song* S = fS->song();
  if (!S) return r;
  for (const Loop& l : loops()) {
    if (l.eh <= 0) continue;
    const song::SlotClip& k = *S->ses.slot(S->tracks[l.track].id, l.scene);
    float y = l.r.bottom() + 1;
    for (const std::string& q : song::loopEnvKeys()) {
      if (!k.env.count(q)) continue;
      const double len = song::envLoopLen(k, q);
      r.push_back({SkRect::MakeXYWH(l.r.left(), y, float(len * fS->view().ppb), l.eh - 2), l.track, l.scene, q, len});
      y += l.eh;
    }
  }
  return r;
}

void LoopDock::paintStrips(SkCanvas* c, const Ctx& x) {
  const song::Song& S = *fS->song();
  const SkRect clip = c->getLocalClipBounds();
  for (const Strip& s : strips()) {
    if (!SkRect::Intersects(s.r, clip)) continue;
    const std::string& tid = S.tracks[s.track].id;
    const song::SlotClip& k = *S.ses.slot(tid, s.scene);
    const song::LaunchState* st = fS->launcher().state(tid);
    const Look& L = lookOf(s.key);
    const bool held = fG == G::Env && fStrip.track == s.track && fStrip.scene == s.scene && fStrip.key == s.key;
    const std::vector<song::Pt>& P = held ? fEnvPts : k.env.at(s.key);
    const float a = (k.envOff.count(s.key) ? 0.3f : 1.f) * (held || (st && st->playing == s.scene) ? 0.95f : 0.6f);
    c->drawRRect(SkRRect::MakeRectXY(s.r, markCorner(3), markCorner(3)), fillP(x.th.flat ? x.th.display : SkColorSetARGB(184, 8, 10, 16)));
    c->drawRRect(SkRRect::MakeRectXY(s.r.makeInset(0.5f, 0.5f), markCorner(3), markCorner(3)), lineP(withAlpha(L.col, a)));
    c->save();
    c->clipRect(s.r);
    SkPath path;
    path.moveTo(stripAt(s, 0, song::ptsAt(P, 0, 0.5)));
    for (const song::Pt& q : song::bake(P)) if (q.b <= s.len + 1e-6) path.lineTo(stripAt(s, q.b, q.v));
    path.lineTo(stripAt(s, s.len, song::ptsAt(P, s.len, 0.5)));
    SkPaint line = lineP(withAlpha(L.col, a), 1.4f);
    line.setAntiAlias(true);
    c->drawPath(path, line);
    if (s.r.height() >= 8 && fS->view().ppb >= 6)
      for (const song::Pt& q : P) if (q.b <= s.len + 1e-6) c->drawCircle(stripAt(s, q.b, q.v), 2, fillP(withAlpha(L.col, a)));
    if (s.r.width() >= 74 && s.r.height() >= 10) {
      const std::string t = std::string(L.name) + " · " + lenText(s.len);
      textAt(c, x, t, s.r.right() - 4 - textW(x, t, 9), s.r.centerY() + 3, 9, withAlpha(pageC(0xffffffff), 0.75f * a));
    }
    c->restore();
  }
}

void LoopDock::setEnv(const std::string& t, const std::string& s, const std::string& k, const std::vector<song::Pt>& pts, double len, bool off, const char* label) {
  if (fS->song()->setSlotEnv(t, s, k, pts, len, off, label)) done();
}
void LoopDock::addEnv(const std::string& t, const std::string& s, const std::string& k) {
  const song::SlotClip* c = fS->song()->ses.slot(t, s);
  if (!c) return;
  const double len = std::min(c->len, 4.0);
  setEnv(t, s, k, song::loopEnvShape(k, k == "pan" ? "tri" : k == "cut" ? "down" : "up", len), len, false, "Add looping envelope");
  for (const Loop& l : loops())
    if (l.scene == s && fS->song()->tracks[l.track].id == t && l.eh <= 0) fS->hNotify("The envelope plays. Make the track taller to see and edit it.", 0);
}

bool LoopDock::stripPointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (fG == G::Env) {
    if (e.kind == PointerEvent::Down) return true;
    std::vector<song::Pt>& P = fEnvPts;
    if (e.kind == PointerEvent::Move && fEnvDot >= 0) {
      if (!fMoved && !fEnvNew && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 2) return true;
      fMoved = true;
      const double ppb = fS->view().ppb, step = e.mods & kAlt ? 0 : ppb >= 40 ? 0.25 : ppb >= 14 ? 0.5 : 1;
      double b = (p.x() - fStrip.r.left()) / ppb;
      if (step > 0) b = std::round(b / step) * step;
      const size_t i = (size_t)fEnvDot;
      P[i].b = std::clamp(b, i ? P[i - 1].b : 0.0, i + 1 < P.size() ? std::max(P[i + 1].b, i ? P[i - 1].b : 0.0) : fStrip.len);
      P[i].v = std::clamp(1.0 - (p.y() - fStrip.r.top() - 2) / std::max(1.f, fStrip.r.height() - 4), 0.0, 1.0);
      fT->invalidate(fStrip.r.makeOutset(3, 3));
    }
    if (e.kind == PointerEvent::Up) {
      const bool write = fMoved || fEnvNew;
      fG = G::None;
      fMoved = false;
      const std::string tid = S->tracks[fStrip.track].id;
      if (const song::SlotClip* k = S->ses.slot(tid, fStrip.scene); write && k) setEnv(tid, fStrip.scene, fStrip.key, P, fStrip.len, k->envOff.count(fStrip.key) > 0, "Looping envelope");
      fT->invalidate(fStrip.r.makeOutset(3, 3));
    }
    return true;
  }
  if (e.kind != PointerEvent::Down || e.button == 2 || page || p.x() >= xOf(0) - 4 || p.y() < firstTop()) return false;
  for (const Strip& s : strips()) {
    if (!s.r.contains(p.x(), p.y())) continue;
    fS->focus();
    const std::string tid = S->tracks[s.track].id;
    const song::SlotClip& k = *S->ses.slot(tid, s.scene);
    if (e.button == 1) { fG = G::Eat; stripMenu(s, winPt(p)); return true; }
    fStrip = s;
    fEnvPts = k.env.at(s.key);
    fEnvDot = -1;
    float best = 7;
    for (size_t i = 0; i < fEnvPts.size(); ++i) {
      const SkPoint q = stripAt(s, fEnvPts[i].b, fEnvPts[i].v);
      if (const float d = std::hypot(q.x() - p.x(), q.y() - p.y()); d < best) { best = d; fEnvDot = (int)i; }
    }
    if (e.clicks >= 2 && fEnvDot >= 0) {
      fG = G::Eat;
      if (fEnvPts.size() < 2) return true;
      fEnvPts.erase(fEnvPts.begin() + fEnvDot);
      setEnv(tid, s.scene, s.key, fEnvPts, s.len, k.envOff.count(s.key) > 0, "Remove dot");
      return true;
    }
    fEnvNew = fEnvDot < 0;
    if (fEnvNew) {
      song::Pt q;
      q.b = std::clamp((p.x() - s.r.left()) / fS->view().ppb, 0.0, s.len);
      q.v = std::clamp(1.0 - (p.y() - s.r.top() - 2) / std::max(1.f, s.r.height() - 4), 0.0, 1.0);
      size_t i = 0;
      while (i < fEnvPts.size() && fEnvPts[i].b <= q.b) ++i;
      fEnvPts.insert(fEnvPts.begin() + (long)i, q);
      fEnvDot = (int)i;
    }
    fG = G::Env;
    fMoved = false;
    fP0 = p;
    fT->invalidate(s.r.makeOutset(3, 3));
    return true;
  }
  return false;
}

void LoopDock::stripMenu(const Strip& s, SkPoint at) {
  const std::string tid = fS->song()->tracks[s.track].id, sid = s.scene, key = s.key;
  const song::SlotClip k = *fS->song()->ses.slot(tid, sid);
  const std::vector<song::Pt> pts = k.env.at(key);
  const double len = s.len;
  const bool off = k.envOff.count(key) > 0;
  std::vector<MenuItem> m;
  MenuItem head;
  head.label = std::string(lookOf(key).name) + " envelope of " + k.name;
  head.disabled = true;
  m.push_back(head);
  MenuItem own;
  own.label = "Its own length";
  auto setLen = [=, this](double L) {
    std::vector<song::Pt> p = pts;
    for (song::Pt& q : p) q.b *= L / len;
    setEnv(tid, sid, key, p, L, off, "Envelope length");
  };
  for (double b : {1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0}) own.kids.push_back(row(lenText(b), std::fabs(len - b) < 1e-6, [=] { setLen(b); }));
  m.push_back(own);
  m.push_back(row("Same length as the loop", std::fabs(len - k.len) < 1e-6, [=, loop = k.len] { setLen(loop); }));
  MenuItem sh;
  sh.label = "Shape";
  static const std::pair<const char*, const char*> kShapes[] = {{"up", "Ramp up"}, {"down", "Ramp down"}, {"tri", "Triangle"}, {"sine", "Sine"}, {"gate", "Gate"}, {"flat", "Flat"}};
  for (auto [id, name] : kShapes) {
    MenuItem q;
    q.label = name;
    q.run = [=, this, id = std::string(id)] { setEnv(tid, sid, key, song::loopEnvShape(key, id, len), len, off, "Envelope shape"); };
    sh.kids.push_back(q);
  }
  m.push_back(sh);
  m.push_back({"-"});
  MenuItem sw;
  sw.label = off ? "Switch this envelope on" : "Switch this envelope off";
  sw.run = [=, this] { setEnv(tid, sid, key, pts, len, !off, off ? "Envelope on" : "Envelope off"); };
  m.push_back(sw);
  MenuItem rm;
  rm.label = "Remove this envelope";
  rm.danger = true;
  rm.run = [=, this] { setEnv(tid, sid, key, {}, 0, false, "Remove looping envelope"); };
  m.push_back(rm);
  openMenu(*fS->window(), std::move(m), at);
}

}  // namespace fn::ui
