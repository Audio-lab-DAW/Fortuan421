// Fortuan Native: automation by hand. See lane_hand.h.
#include "arrange/lane_hand.h"
#include "arrange/range_box.h"

#include <algorithm>
#include <cmath>

#include "arrange/auto_editor.h"
#include "arrange/draw_util.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "song/auto_random.h"
#include "song/env_layers.h"
#include "song/knobs.h"
#include "song/shape.h"

namespace fn::ui {
using song::Pt;

namespace {
constexpr float kDotHit = 5, kBendHit = 8, kLineHit = 8, kTab = 8;
constexpr double kFitTol = 0.01;   // 1 % of the knob's travel (the page's Simplify at 50)
constexpr double kMinEnv = 0.25;   // the shortest envelope window, beats

const char* envName(const std::string& k) { return k == "vol" ? "Volume" : k == "pan" ? "Pan" : k == "cut" ? "Filter cutoff" : "Resonance"; }
void sortPts(std::vector<Pt>& p) { std::stable_sort(p.begin(), p.end(), [](const Pt& a, const Pt& b) { return a.b < b.b; }); }
SkRect unite(SkRect a, const SkRect& b) { if (a.isEmpty()) return b; if (!b.isEmpty()) a.join(b); return a; }
}  // namespace

// ================================================================================================ where things are

float LaneHand::xOf(double b) const { return fT->xOf(b); }
double LaneHand::beatAt(float x) const { return fT->beatAt(x); }

// the dots grow a little with the tracks and the zoom, and fade out when the song is zoomed far out (the page's lfAutoDot)
float LaneHand::dotR() const { return std::clamp(1.5f + (fS->view().rowH * fS->trackScale() - 52) * 0.015f, 1.8f, 4.5f) + (fS->view().ppb >= 32 ? 1.f : 0.4f); }
float LaneHand::dotA() const { return std::clamp((float(fS->view().ppb) - 4) / 4, 0.f, 1.f); }

LaneHand::Place LaneHand::place(int ti, int li) const {
  Place P;
  song::Song* S = fS->song();
  if (!S || ti < 0 || ti >= (int)S->tracks.size() || li < 0 || li >= (int)S->tracks[ti].lanes.size() || S->tracks[ti].hidden || fS->rowGone(ti)) return P;
  if (S->tracks[ti].lanes[li].take >= 0) return P;  // a take lane: arrange/take_lanes.cpp
  P.track = ti;
  P.lane = li;
  P.L = &S->tracks[ti].lanes[li];
  P.param = P.L->param;
  P.top = fS->laneTop(ti, li) - fS->view().y0;
  P.h = fS->laneHeight(ti, li);
  return P;
}
LaneHand::Place LaneHand::place(const std::string& track, const std::string& key) const {
  song::Song* S = fS->song();
  const int ti = S ? S->trackIndex(track) : -1;
  if (ti >= 0)
    for (size_t l = 0; l < S->tracks[ti].lanes.size(); ++l) if (S->tracks[ti].lanes[l].key == key) return place(ti, (int)l);
  return Place();
}

song::Clip* LaneHand::clip(const std::string& id, int* track) const {
  int ti, ci;
  if (!fS->song() || !fS->song()->findClip(id, ti, ci)) return nullptr;
  if (track) *track = ti;
  return &fS->song()->tracks[ti].clips[ci];
}
song::EnvLayer* LaneHand::layer(const std::string&, const std::string& key, const std::string& clipId, const std::string& id) const {
  song::Clip* c = clip(clipId);
  if (!c) return nullptr;
  auto it = c->envL.find(key);
  if (it == c->envL.end()) return nullptr;
  for (song::EnvLayer& l : it->second) if (l.id == id) return &l;
  return nullptr;
}
const song::EnvPiece* LaneHand::pieceAt(const Place& P, double beat, int* idx) const {
  if (!P.L || P.param) return nullptr;
  const song::Track& t = fS->song()->tracks[P.track];
  auto it = t.envP.find(P.L->key);
  if (it == t.envP.end()) return nullptr;
  for (size_t i = 0; i < it->second.size(); ++i)
    if (beat >= it->second[i].as - 1e-6 && beat <= it->second[i].ae + 1e-6) { if (idx) *idx = (int)i; return &it->second[i]; }
  return nullptr;
}

LaneHand::Line LaneHand::lineAt(const Place& P, double beat, bool make) const {
  Line l;
  if (!P.L) return l;
  const song::Track& t = fS->song()->tracks[P.track];
  if (P.param) { l.track = t.id; l.key = P.L->key; return l; }
  if (const song::EnvPiece* p = pieceAt(P, beat)) {
    l.track = t.id; l.key = P.L->key; l.clip = t.clips[p->clip].id; l.layer = p->layer;
    return l;
  }
  if (!make) return l;
  for (int j = (int)t.clips.size() - 1; j >= 0; --j) {  // a new envelope: the free stretch of the clip under the pointer
    const song::Clip& c = t.clips[j];
    if (beat < c.start || beat >= c.start + c.len) continue;
    l.track = t.id; l.key = P.L->key; l.clip = c.id;
    double s = 0, e = c.len;
    if (auto it = t.envP.find(P.L->key); it != t.envP.end())
      for (const song::EnvPiece& p : it->second) {
        if (p.ae <= beat + 1e-6) s = std::max(s, p.ae - c.start);
        else if (p.as >= beat - 1e-6) e = std::min(e, p.as - c.start);
      }
    l.s = s;
    l.e = e;
    return l;
  }
  return l;
}
const std::vector<Pt>* LaneHand::points(const Line& l) const {
  song::Song* S = fS->song();
  if (!S || !l.ok()) return nullptr;
  if (l.param()) { auto it = S->pauto.find(l.key.substr(2)); return it == S->pauto.end() ? nullptr : &it->second; }
  const song::EnvLayer* e = layer(l.track, l.key, l.clip, l.layer);
  return e ? &e->pts : nullptr;
}
double LaneHand::origin(const Line& l) const { const song::Clip* c = l.param() ? nullptr : clip(l.clip); return c ? c->start : 0; }
void LaneHand::range(const Line& l, double& lo, double& hi) const {
  lo = 0;
  hi = 1e12;
  if (l.param()) return;
  const song::Clip* c = clip(l.clip);
  if (!c) return;
  if (const song::EnvLayer* e = layer(l.track, l.key, l.clip, l.layer)) { const song::EnvWin w = song::envWin(*c, *e); lo = w.s; hi = w.e; }
  else { lo = l.s; hi = l.e > l.s ? l.e : c->len; }
}

// ================================================================================================ changing the song

void LaneHand::touch(const std::string& track, const std::string& key) {
  const Place P = place(track, key);
  if (P.L) fT->invalidate(SkRect::MakeXYWH(fT->area().left(), P.top - 1, fT->area().width(), P.h + 2));
}

void LaneHand::put(Line& l, std::vector<Pt> pts) {
  song::Song* S = fS->song();
  sortPts(pts);
  if (l.param()) S->pauto[l.key.substr(2)] = std::move(pts);
  else {
    int ti;
    song::Clip* c = clip(l.clip, &ti);
    if (!c) return;
    song::EnvLayer* e = layer(l.track, l.key, l.clip, l.layer);
    if (!e) {
      song::EnvLayer n;
      n.id = song::newLayerId();
      n.z = song::envTopZ(*S);
      if (l.e > l.s) song::setEnvWin(*c, n, l.s, l.e);
      l.layer = n.id;
      c->envL[l.key].push_back(n);
      e = &c->envL[l.key].back();
    }
    e->pts = std::move(pts);
    song::deriveEnv(S->tracks[ti], l.key);
  }
  touch(l.track, l.key);
  if (l.param()) fS->laneHeld();  // the sound follows while the song plays; a clip envelope is part of the scene (on release)
}

void LaneHand::commitEnv(const std::string& key, const std::set<std::string>& clips, const char* label) {
  std::vector<song::Song::EnvEdit> e;
  for (const std::string& id : clips)
    if (const song::Clip* c = clip(id)) {
      auto it = c->envL.find(key);
      e.push_back({id, key, it == c->envL.end() ? std::vector<song::EnvLayer>{} : it->second});
    }
  fS->song()->setEnvLayers(e, label);
  fS->envelopesChanged();
}
void LaneHand::commit(const Line& l, const char* label) {
  song::Song* S = fS->song();
  if (!l.param()) { commitEnv(l.key, {l.clip}, label); return; }
  const std::vector<Pt> q = S->pauto[l.key.substr(2)];
  S->setPoints(S->trackIndex(l.track), l.key, "", q, false, label);
  fS->autoChanged();
}

void LaneHand::editEnv(const EnvSel& s, const char* label, const std::function<void(song::Clip&, song::EnvLayer&)>& f) {
  song::Clip* c = clip(s.clip);
  song::EnvLayer* l = layer(s.track, s.key, s.clip, s.layer);
  if (!c || !l) return;
  f(*c, *l);
  commitEnv(s.key, {s.clip}, label);
}

// ================================================================================================ selection

std::vector<int> LaneHand::dots() const {
  if (fSel.empty()) return {};
  const std::vector<Pt>* p = points(fSelLine);
  if (!p) return {};
  for (size_t i = 0; i < fSel.size(); ++i) {
    if (fSel[i] >= (int)p->size()) return {};
    const Pt& q = (*p)[fSel[i]];
    if (std::fabs(q.b - fSelAt[i].first) > 1e-4 || std::fabs(q.v - fSelAt[i].second) > 1e-3) return {};
  }
  return fSel;
}
void LaneHand::select(const Line& l, std::vector<int> idx) {
  if (fSelLine.ok()) touch(fSelLine.track, fSelLine.key);
  std::sort(idx.begin(), idx.end());
  idx.erase(std::unique(idx.begin(), idx.end()), idx.end());
  fSelLine = l;
  fSel = std::move(idx);
  fSelAt.clear();
  const std::vector<Pt>* p = points(l);
  for (int i : fSel) if (p && i < (int)p->size()) fSelAt.push_back({(*p)[i].b, (*p)[i].v}); else { fSel.clear(); fSelAt.clear(); break; }
  if (l.ok()) touch(l.track, l.key);
}
void LaneHand::clearSelection() {
  if (!fSel.empty()) select(Line(), {});
  for (const EnvSel& s : fEnv) touch(s.track, s.key);
  fEnv.clear();
}

bool LaneHand::deleteSelected() {
  if (const std::vector<int> d = dots(); !d.empty()) {
    Line l = fSelLine;
    std::vector<Pt> p = *points(l);
    for (size_t i = d.size(); i-- > 0;) p.erase(p.begin() + d[i]);
    select(Line(), {});
    put(l, std::move(p));
    commit(l, d.size() == 1 ? "Delete dot" : "Delete dots");
    return true;
  }
  if (fEnv.empty()) return false;
  const std::set<EnvSel> which = fEnv;
  clearSelection();
  std::vector<song::Song::EnvEdit> e;
  std::map<std::pair<std::string, std::string>, std::set<std::string>> by;
  for (const EnvSel& s : which) if (layer(s.track, s.key, s.clip, s.layer)) by[{s.clip, s.key}].insert(s.layer);
  for (const auto& [ck, ids] : by) {
    std::vector<song::EnvLayer> keep;
    for (const song::EnvLayer& l : clip(ck.first)->envL[ck.second]) if (!ids.count(l.id)) keep.push_back(l);
    e.push_back({ck.first, ck.second, keep});
  }
  if (e.empty()) return false;
  fS->song()->setEnvLayers(e, which.size() == 1 ? "Delete envelope" : "Delete envelopes");
  fS->envelopesChanged();
  return true;
}

bool LaneHand::copyDots() {
  const std::vector<int> d = dots();
  if (d.empty()) return false;
  fClip.clear();
  const std::vector<Pt>& p = *points(fSelLine);
  for (int i : d) { fClip.push_back(p[i]); fClip.back().b -= p[d[0]].b; }
  return true;
}
bool LaneHand::pasteDots(double beat) {
  if (fClip.empty() || !fSelLine.ok()) return false;
  Line l = fSelLine;
  if (!l.param()) { const Place P = place(l.track, l.key); l = lineAt(P, beat, true); }  // the envelope under the play position
  if (!l.ok()) return false;
  double lo, hi;
  range(l, lo, hi);
  const double b0 = beat - origin(l), b1 = b0 + fClip.back().b;
  std::vector<Pt> q;
  if (const std::vector<Pt>* p = points(l)) for (const Pt& x : *p) if (x.b < b0 - 1e-6 || x.b > b1 + 1e-6) q.push_back(x);
  size_t at = 0;
  while (at < q.size() && q[at].b < b0) ++at;
  std::vector<int> idx;
  for (const Pt& x : fClip) {
    Pt n = x;
    n.b += b0;
    if (n.b < lo - 1e-6 || n.b > hi + 1e-6) continue;
    idx.push_back((int)at);
    q.insert(q.begin() + (long)at++, n);
  }
  if (idx.empty()) return false;
  put(l, std::move(q));
  commit(l, "Paste dots");
  select(l, idx);
  return true;
}

bool LaneHand::key(const KeyEvent& e) {
  if (!e.down || !fS->song()) return false;
  if (e.key == Key::Escape && any()) { clearSelection(); return true; }
  if (e.mods & (kPrimary | kAlt)) return false;
  if (e.key != Key::Left && e.key != Key::Right) return false;
  const std::vector<int> d = dots();
  if (d.empty()) return false;
  // a grid step earlier or later (Shift: 4 steps, as for clips)
  Line l = fSelLine;
  std::vector<Pt> p = *points(l);
  double lo, hi, db = std::max(fS->snapStep(), 0.25) * (e.mods & kShift ? 4 : 1) * (e.key == Key::Left ? -1 : 1);
  range(l, lo, hi);
  db = std::clamp(db, lo - p[d.front()].b, hi - p[d.back()].b);
  std::vector<Pt> mv, rest;
  for (size_t i = 0, k = 0; i < p.size(); ++i) { if (k < d.size() && d[k] == (int)i) { mv.push_back(p[i]); mv.back().b += db; ++k; } else rest.push_back(p[i]); }
  std::vector<int> idx;
  for (const Pt& m : mv) {
    auto at = std::upper_bound(rest.begin(), rest.end(), m.b, [](double b, const Pt& x) { return b < x.b; });
    idx.push_back(int(at - rest.begin()));
    rest.insert(at, m);
  }
  put(l, std::move(rest));
  commit(l, "Move dots");
  select(l, idx);
  return true;
}

// ================================================================================================ what is under the pointer

int LaneHand::dotAt(const Line& l, const Place& P, SkPoint p, float r) const {
  const std::vector<Pt>* q = points(l);
  if (!q || !P.L) return -1;
  double lo, hi;
  range(l, lo, hi);
  const double o = origin(l), b0 = beatAt(p.x() - r) - o, b1 = beatAt(p.x() + r) - o;
  int best = -1;
  float bd = r;
  auto it = std::lower_bound(q->begin(), q->end(), b0, [](const Pt& a, double b) { return a.b < b; });
  for (; it != q->end() && it->b <= b1; ++it) {
    if (it->b < lo - 1e-6 || it->b > hi + 1e-6) continue;
    const float d = std::hypot(xOf(o + it->b) - p.x(), yOf(it->v, P.top, P.h, P.param) - p.y());
    if (d < bd) { bd = d; best = int(it - q->begin()); }
  }
  if (best < 0 && l.param() && fS->song()->pass && song::anyRandom(*q)) {  // playing: a random dot stands where this pass has put it
    const std::vector<Pt> now = shown(*q, l.key);
    for (size_t i = 0; i < now.size(); ++i)
      if (now[i].r > 0 && now[i].b >= b0 && now[i].b <= b1)
        if (const float d = std::hypot(xOf(o + now[i].b) - p.x(), yOf(now[i].v, P.top, P.h, true) - p.y()); d < bd) { bd = d; best = (int)i; }
  }
  return best;
}
int LaneHand::segAt(const Line& l, const Place& P, SkPoint p, float reach) const {
  const std::vector<Pt>* q = points(l);
  if (!q || q->size() < 2 || !P.L) return -1;
  const double b = beatAt(p.x()) - origin(l);
  auto it = std::upper_bound(q->begin(), q->end(), b, [](double x, const Pt& a) { return x < a.b; });
  if (it == q->begin() || it == q->end()) return -1;
  if (std::fabs(yOf(song::ptsAt(*q, b, 0), P.top, P.h, P.param) - p.y()) > reach) return -1;
  return int(it - q->begin()) - 1;
}
int LaneHand::bendAt(const Line& l, const Place& P, SkPoint p) const {
  const std::vector<Pt>* q = points(l);
  if (!q || !P.L || fS->view().ppb < 11) return -1;
  const double o = origin(l), b = beatAt(p.x()) - o;
  auto it = std::upper_bound(q->begin(), q->end(), b, [](double x, const Pt& a) { return x < a.b; });
  if (it == q->begin() || it == q->end()) return -1;
  const int i = int(it - q->begin()) - 1;
  const Pt &a = (*q)[i], &z = (*q)[i + 1];
  const double w = (z.b - a.b) * fS->view().ppb;
  if (P.param) {  // a parameter lane shows the diamonds next to the selected dots
    if (w < 44 || !(l == fSelLine)) return -1;
    const std::vector<int> d = dots();
    if (std::find(d.begin(), d.end(), i) == d.end() && std::find(d.begin(), d.end(), i + 1) == d.end()) return -1;
  } else if (w < 30) return -1;
  const float x = xOf(o + (a.b + z.b) / 2), y = yOf(a.v + (z.v - a.v) * song::segF(0.5, a), P.top, P.h, P.param);
  return std::hypot(x - p.x(), y - p.y()) < kBendHit ? i : -1;
}

// a clip envelope's trim handle: just left of the line's first dot when there is room, else inside, off the dots and near the middle of the
// line's height (with dots selected: theirs). Worked out from song positions, only for the line under the pointer.
SkRect LaneHand::handleRect(const Line& l, const Place& P) const {
  const std::vector<Pt>* q = points(l);
  if (!q || q->empty() || !P.L || P.param || P.h < 30 || dotA() < 0.15f) return SkRect::MakeEmpty();
  if (fG == G::Trim) return fHandle0;
  double lo, hi;
  range(l, lo, hi);
  const double o = origin(l);
  std::vector<int> d;
  if (l == fSelLine) d = dots();
  double b0 = -1, vlo = 1, vhi = 0;
  auto take = [&](const Pt& x) { if (x.b < lo - 1e-6 || x.b > hi + 1e-6) return; if (b0 < 0) b0 = x.b; vlo = std::min(vlo, x.v); vhi = std::max(vhi, x.v); };
  if (d.empty()) for (const Pt& x : *q) take(x); else for (int i : d) take((*q)[i]);
  if (b0 < 0) return SkRect::MakeEmpty();
  const float hw = 5, hh = 8, fx = xOf(o + b0), left = l.param() ? xOf(0) : xOf(o + lo), right = l.param() ? 1e9f : xOf(o + hi);
  const float yl = P.top + inset(P.param) + hh + 1, yh = P.top + P.h - hh - 1;
  const float ym = std::clamp(yOf((vlo + vhi) / 2, P.top, P.h, P.param), std::min(yl, yh), std::max(yl, yh));
  auto hits = [&](float cx, float cy) {
    const double a = beatAt(cx - hw - 8) - o, z = beatAt(cx + hw + 8) - o;
    for (auto it = std::lower_bound(q->begin(), q->end(), a, [](const Pt& x, double b) { return x.b < b; }); it != q->end() && it->b <= z; ++it)
      if (it->r > 0 ? std::fabs(xOf(o + it->b) - cx) < hw + 8 && cy > yOf(song::rndHigh(*it), P.top, P.h, P.param) - hh - 3 && cy < yOf(song::rndLow(*it), P.top, P.h, P.param) + hh + 3  // its bar
                    : std::fabs(xOf(o + it->b) - cx) < hw + 5 && std::fabs(yOf(it->v, P.top, P.h, P.param) - cy) < hh + 4) return true;
    return false;
  };
  std::vector<float> xs = {fx - 9, fx - 20};
  for (int n = 0; n < 26; ++n) xs.push_back(fx + 10 + n * 6);
  for (float cx : xs) {
    if (cx - hw < left || cx + hw > right) continue;
    for (float dy = 0; dy <= yh - yl + 1; dy += 5)
      for (float cy : {ym - dy, ym + dy}) if (cy >= yl - 0.5f && cy <= yh + 0.5f && !hits(cx, cy)) return SkRect::MakeXYWH(cx - 4.5f, cy - 8, 9, 16);
  }
  return SkRect::MakeEmpty();
}
bool LaneHand::handleAt(int ti, int li, SkPoint* at) const {
  const Place P = place(ti, li);
  if (!P.L || !fHover.ok() || fHover.track != fS->song()->tracks[ti].id || fHover.key != P.L->key) return false;
  const SkRect r = handleRect(fHover, P);
  if (at) *at = {r.centerX(), r.centerY()};
  return !r.isEmpty();
}

bool LaneHand::onDot(SkPoint p, const ArrHit& h) const {
  if (h.zone != ArrHit::Lane) return false;
  const Place P = place(h.track, h.lane);
  if (!P.L) return false;
  const Line l = lineAt(P, beatAt(p.x()), false);
  return l.ok() && dotAt(l, P, p, 9) >= 0;
}

void LaneHand::hover(SkPoint p, const ArrHit& h) {
  fTrimP = p;
  trimHover(p, h);
  Line l;
  if (h.zone == ArrHit::Lane) l = lineAt(place(h.track, h.lane), beatAt(p.x()), false);
  if (h.zone == ArrHit::Lane && !l.ok()) {  // the handle of the next envelope may reach a little to the left
    l = lineAt(place(h.track, h.lane), beatAt(p.x() + 12), false);
  }
  if (l == fHover) return;
  if (fHover.ok()) touch(fHover.track, fHover.key);
  fHover = l;
  if (l.ok()) touch(l.track, l.key);
}

// ================================================================================================ pressing

bool LaneHand::pointer(const PointerEvent& e, SkPoint p, const ArrHit& h, bool* pan) {
  song::Song* S = fS->song();
  if (!S) return false;
  if (e.kind == PointerEvent::Down) {
    if (h.zone != ArrHit::Lane) { if (e.button == 0 && any()) clearSelection(); return false; }
    const Place P = place(h.track, h.lane);
    if (!P.L || e.button == 2) return false;
    fG = G::None;
    fP0 = fPN = p;
    fMoved = false;
    fPT = S->tracks[P.track].id;
    fPK = P.L->key;
    if (e.button == 1) { fG = G::Right; return true; }  // a menu or a dot on release, a box when it moves
    press(e, p, P, lineAt(P, beatAt(p.x()), true), pan);
    return true;
  }
  if (fG == G::None) return false;
  if (e.kind == PointerEvent::Move) {
    fPN = p;
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
    fMoved = true;
    drag(e, p);
    return true;
  }
  if (e.kind == PointerEvent::Up) { release(e, p); return true; }
  return true;
}

void LaneHand::press(const PointerEvent& e, SkPoint p, const Place& P, const Line& l0, bool* pan) {
  song::Song* S = fS->song();
  const double beat = beatAt(p.x());
  // clip envelopes: the name bar holds the block (its tabs resize a selected one, the little line at its end opens the editor)
  if (!P.param && p.y() < P.top + kBar + 1) {
    if (const song::EnvPiece* pc = pieceAt(P, beat)) {
      const song::Clip& c = S->tracks[P.track].clips[pc->clip];
      const EnvSel s{fPT, fPK, c.id, pc->layer};
      const song::EnvLayer* L = layer(s.track, s.key, s.clip, s.layer);
      if (L) {
        const float xl = xOf(pc->as), xr = xOf(pc->ae);
        fHeld = s;
        fHeldL = *L;
        const song::EnvWin w = song::envWin(c, *L);
        fHs = c.start + w.s;
        fHe = c.start + w.e;
        snapshot(s.key);
        if (fEnv.count(s) && pc->whole && xr - xl > 22 && (p.x() <= xl + kTab || p.x() >= xr - kTab)) {
          fRightEdge = p.x() >= xr - kTab;
          fG = G::Edge;
          return;
        }
        if (xr - xl >= 60 && p.x() >= xr - 24 && p.x() < xr - kTab) {  // the editor on this envelope
          fG = G::None;
          fS->openAutoEditor(P.track, P.lane, c.id);
          return;
        }
        fWas = fEnv.count(s) > 0;
        fToggle = e.mods & (kShift | kPrimary);
        if (!fSel.empty()) select(Line(), {});
        if (!fWas) { if (!fToggle) clearSelection(); fEnv.insert(s); }
        touch(s.track, s.key);
        fLand = Land();
        fG = G::Env;
        return;
      }
    }
  }
  if (P.param && !fNoTrim && trimPress(e, p, P, l0)) return;
  Line l = l0;
  // the trim handle can sit a little outside its line
  for (const Line& c : {l, fHover}) {
    if (!c.ok() || c.track != fPT || c.key != fPK || !points(c)) continue;
    const SkRect r = handleRect(c, P);
    if (r.isEmpty() || !r.makeOutset(2.5f, 2.5f).contains(p.x(), p.y())) continue;
    l = c;
    fHandle0 = r;
    fIdx = -2;
  }
  auto background = [&] {  // away from the automation the lane is background: the hand
    if (any()) clearSelection();
    fG = G::None;
    if (pan) *pan = true;
  };
  if (!l.ok()) { background(); return; }
  fLine = l;
  fOrg = origin(l);
  const std::vector<Pt>* cur = points(l);
  fPts0 = cur ? *cur : std::vector<Pt>{};
  const bool trim = fIdx == -2;
  fIdx = -1;
  auto startTrim = [&] {
    fG = G::Trim;
    if (!trim) fHandle0 = SkRect::MakeEmpty();
    fTrIdx = l == fSelLine ? dots() : std::vector<int>{};
    const bool all = fTrIdx.empty();
    if (all) for (size_t i = 0; i < fPts0.size(); ++i) fTrIdx.push_back((int)i);
    Trim t;
    for (int i : fTrIdx) { t.o.push_back(fPts0[i].v); t.b.push_back(fPts0[i].b); }
    if (all)
      if (auto it = fTrims.find(l.id()); it != fTrims.end() && it->second.o.size() == t.o.size()) {  // the earlier trim still stands: go on from it
        bool same = true;
        const Trim& r = it->second;
        for (size_t i = 0; i < t.o.size() && same; ++i)
          same = std::fabs(r.b[i] - t.b[i]) < 1e-4 && std::fabs(std::clamp(r.m + (r.o[i] - r.m) * r.k + r.d, 0.0, 1.0) - t.o[i]) < 1e-3;
        if (same) { fTr = fTr0 = r; return; }
      }
    t.m = t.o.empty() ? 0.5 : (*std::min_element(t.o.begin(), t.o.end()) + *std::max_element(t.o.begin(), t.o.end())) / 2;
    fTr = fTr0 = t;
  };
  if (trim) { startTrim(); touch(l.track, l.key); return; }
  const int dot = dotAt(l, P, p, kDotHit + 1);
  if (dot >= 0 && (e.mods & kPrimary) && (e.mods & kAlt)) { randomPress(dot); return; }
  if (dot >= 0) {
    if (e.clicks >= 2) {  // double-click a dot: away
      std::vector<Pt> q = fPts0;
      q.erase(q.begin() + dot);
      select(Line(), {});
      put(fLine, std::move(q));
      commit(fLine, "Delete dot");
      fG = G::None;
      return;
    }
    std::vector<int> d = l == fSelLine ? dots() : std::vector<int>{};
    const bool in = std::find(d.begin(), d.end(), dot) != d.end();
    fToggle = in && (e.mods & kShift);  // Shift on a selected dot: out of the selection, unless it is dragged (a copy)
    fCopy = e.mods & kShift;
    if (!in) { if (!(e.mods & kShift)) d.clear(); d.push_back(dot); fEnv.clear(); select(l, d); }
    fIdx = dot;
    fG = G::Dots;
    fS->dropClipSelection();
    return;
  }
  const int bend = bendAt(l, P, p);
  if (bend >= 0) { fIdx = bend; fG = G::Bend; return; }
  const int seg = segAt(l, P, p, kLineHit);
  if (seg >= 0 && (e.mods & kPrimary)) { fIdx = seg; fG = G::BendKey; return; }
  if (e.mods & kAlt) {
    if (seg >= 0) { fIdx = seg; fG = G::Seg; } else if (P.param && trimHold(P.track, P.lane)) { fTrimV0 = song::ptsAt(fPts0, beat, 0); fTrimSpan = std::max(1.f, P.h - 8); fG = G::Lift; } else if (!fPts0.empty()) startTrim();
    return;
  }
  // more than 24 pt left of a parameter lane's first dot the lane is background
  if (P.param && !fPts0.empty() && p.x() < xOf(fPts0.front().b) - 24) { background(); return; }
  if (any()) clearSelection();
  fG = G::Paint;
  range(l, fLo, fHi);
}

// ================================================================================================ dragging

// the pencil: what lies under the stroke goes, and the line is a few bent lines from the start. fRaw keeps the hand's own trail
// (a dot every 4 points). Only the line being drawn is fitted again; the dots behind it stay where they are.
void LaneHand::paintTo(double b, double v) {
  double lo, hi;
  range(fLine, lo, hi);
  b = std::clamp(b, lo, hi);
  auto from = [](std::vector<Pt>& q, double x) { return std::lower_bound(q.begin(), q.end(), x - 1e-9, [](const Pt& y, double z) { return y.b < z; }); };
  auto past = [](std::vector<Pt>& q, double x) { return std::upper_bound(q.begin(), q.end(), x + 1e-9, [](double z, const Pt& y) { return z < y.b; }); };
  const double a = std::min(fLastB, b), z = std::max(fLastB, b);
  std::vector<Pt> N;
  auto add = [&N](double bb, double vv) { Pt d; d.b = bb; d.v = vv; N.push_back(d); };
  if (z - a < 1e-9) add(b, v);
  else {
    const int n = std::max(1, (int)std::ceil((z - a) * fS->view().ppb / 4));
    for (int i = 0; i <= n; ++i) {
      const double bb = i == n ? z : a + (z - a) * i / n;
      add(bb, fLastV + (v - fLastV) * (bb - fLastB) / (b - fLastB));
    }
    const int dir = b > fLastB ? 1 : -1;
    if (dir != fDir) { fDir = dir; fAnchor = fLastB; }  // the hand turned: a new line starts there
  }
  fRaw.insert(fRaw.erase(from(fRaw, a), past(fRaw, z)), N.begin(), N.end());
  const bool right = fDir >= 0;

  std::vector<Pt> q;
  if (const std::vector<Pt>* p = points(fLine)) q = *p;
  // going back over the stroke cuts one of its lines: what is left of it, up to its next dot, is fitted again too
  double farEnd = b;
  if (right && b < fHi - 1e-9) { if (auto i = past(q, b); i != q.end()) farEnd = std::min(i->b, fHi); }
  else if (!right && b > fLo + 1e-9) { if (auto i = from(q, b); i != q.begin()) farEnd = std::max((i - 1)->b, fLo); }
  auto fit = [&](double x, double y, bool fromRight) { return song::fitFrom(std::vector<Pt>(from(fRaw, x), past(fRaw, y)), fromRight, kFitTol); };
  std::vector<Pt> L = fit(std::min(fAnchor, b), std::max(fAnchor, b), !right);
  if (L.size() > 2) fAnchor = right ? L[L.size() - 2].b : L[1].b;
  double l = L.front().b, r = L.back().b;
  if (std::fabs(farEnd - b) > 1e-9) {  // both lists have the pointer's dot
    std::vector<Pt> R = fit(std::min(farEnd, b), std::max(farEnd, b), right);
    if (!right) std::swap(L, R);
    L.pop_back();
    L.insert(L.end(), R.begin(), R.end());
    l = std::min(l, farEnd);
    r = std::max(r, farEnd);
  }
  const auto i0 = from(q, l), i1 = past(q, r);
  if (i1 != i0 && std::fabs((i1 - 1)->b - r) < 1e-9) { L.back().c = (i1 - 1)->c; L.back().s = (i1 - 1)->s; }  // the line after it stays
  q.insert(q.erase(i0, i1), L.begin(), L.end());
  put(fLine, std::move(q));
  fLastB = b;
  fLastV = v;
  fLo = std::min(fLo, a);
  fHi = std::max(fHi, z);
}

void LaneHand::drag(const PointerEvent& e, SkPoint p) {
  const Place P = place(fPT, fPK);
  if (!P.L) return;
  const double v = vOf(p.y(), P.top, P.h, P.param), b = beatAt(p.x()) - fOrg;
  const float span = std::max(1.f, P.h - inset(P.param) - 8);
  if (fG == G::TrimWait) trimStart(p);
  switch (fG) {
    case G::Paint: {
      if (fLo <= fHi && fTip != "paint") {  // the stroke starts where the button went down
        fTip = "paint";
        double lo, hi;
        range(fLine, lo, hi);
        fLastB = std::clamp(beatAt(fP0.x()) - fOrg, lo, hi);
        fLastV = vOf(fP0.y(), P.top, P.h, P.param);
        fLo = fHi = fAnchor = fLastB;
        fDir = 0;
        fRaw.clear();
      }
      paintTo(b, v);
      return;
    }
    case G::Dots: {
      std::vector<int> d = fSel;
      if (d.empty() || fIdx < 0 || fIdx >= (int)fPts0.size()) return;
      double lo, hi;
      range(fLine, lo, hi);
      double db = 0, dv = v - vOf(fP0.y(), P.top, P.h, P.param);
      if (std::fabs(p.x() - fP0.x()) >= 3) {  // straight up or down keeps the dot's beat
        const double at = fPts0[fIdx].b + (p.x() - fP0.x()) / fS->view().ppb;
        db = fS->snapBeat(at + fOrg, (e.mods & (kPrimary | kAlt)) || !fS->snapOpt.dots) - fOrg - fPts0[fIdx].b;
      }
      db = std::clamp(db, lo - fPts0[fTrIdx.empty() ? d.front() : fTrIdx.front()].b, hi - fPts0[fTrIdx.empty() ? d.back() : fTrIdx.back()].b);
      if (d.size() == 1 && fTrIdx.size() <= 1) dv = v - fPts0[fIdx].v;  // one dot sits under the pointer
      const std::vector<int>& src = fTrIdx.empty() ? d : fTrIdx;  // the places in fPts0 (the selection's own places move while dots pass each other)
      if (fTrIdx.empty()) fTrIdx = d;
      std::vector<Pt> q, mv;
      size_t k = 0;
      for (size_t i = 0; i < fPts0.size(); ++i) {
        if (k < src.size() && src[k] == (int)i) {
          Pt m = fPts0[i];
          if (fCopy) q.push_back(m);
          m.b += db;
          m.v = std::clamp(m.v + dv, 0.0, 1.0);
          mv.push_back(m);
          ++k;
        } else q.push_back(fPts0[i]);
      }
      std::vector<int> idx;
      for (const Pt& m : mv) {
        auto at = std::upper_bound(q.begin(), q.end(), m.b, [](double x, const Pt& y) { return x < y.b; });
        idx.push_back(int(at - q.begin()));
        q.insert(at, m);
      }
      put(fLine, std::move(q));
      select(fLine, idx);
      return;
    }
    case G::Bend:
    case G::BendKey: {
      std::vector<Pt> q = fPts0;
      if (fIdx + 1 >= (int)q.size()) return;
      Pt& a = q[fIdx];
      const double rise = q[fIdx + 1].v - a.v;
      if (!a.s.empty()) a.c = std::clamp(fPts0[fIdx].c + (fP0.y() - p.y()) / 50.0, -1.0, 1.0);  // a shape: how steep, how many
      else if (fG == G::Bend) { if (std::fabs(rise) > 0.02) a.c = song::bendFor((v - a.v) / rise); }
      else a.c = std::clamp(fPts0[fIdx].c + (rise >= 0 ? 1 : -1) * (p.y() - fP0.y()) / 60.0, -1.0, 1.0);
      put(fLine, std::move(q));
      return;
    }
    case G::Seg: {
      std::vector<Pt> q = fPts0;
      if (fIdx + 1 >= (int)q.size()) return;
      Pt &a = q[fIdx], &z = q[fIdx + 1];
      const double dv = std::clamp(double(fP0.y() - p.y()) / span, -std::min(a.v, z.v), 1 - std::max(a.v, z.v));
      a.v += dv;
      z.v += dv;
      put(fLine, std::move(q));
      return;
    }
    case G::Trim: {
      const double dv = (fP0.y() - p.y()) / span;
      char t[24];
      if ((e.mods & kShift)) { fTr.k = std::max(0.0, fTr0.k * (1 + dv * 2)); fTr.d = fTr0.d; std::snprintf(t, sizeof t, "\xC3\x97%.2f", fTr.k); }
      else { fTr.d = fTr0.d + dv; fTr.k = fTr0.k; std::snprintf(t, sizeof t, "%+d%%", (int)std::lround(fTr.d * 100)); }
      if (!fTr.o.empty()) {  // no further than flat against the edge, so pulling back answers at once
        const auto [lo, hi] = std::minmax_element(fTr.o.begin(), fTr.o.end());
        fTr.d = std::clamp(fTr.d, -(fTr.m + (*hi - fTr.m) * fTr.k), 1 - (fTr.m + (*lo - fTr.m) * fTr.k));
        if (!(e.mods & kShift)) std::snprintf(t, sizeof t, "%+d%%", (int)std::lround(fTr.d * 100));
      }
      fTip = t;
      std::vector<Pt> q = fPts0;
      for (size_t i = 0; i < fTrIdx.size(); ++i) q[fTrIdx[i]].v = std::clamp(fTr.m + (fTr.o[i] - fTr.m) * fTr.k + fTr.d, 0.0, 1.0);
      const std::vector<int> d = fLine == fSelLine ? dots() : std::vector<int>{};
      put(fLine, std::move(q));
      if (!d.empty()) select(fLine, d);
      return;
    }
    case G::Right: {
      fG = G::Box;
      fEnv0 = e.mods & (kShift | kPrimary) ? fEnv : std::set<EnvSel>{};
      fBoxEnv = !P.param && !pieceAt(P, beatAt(fP0.x()));  // from outside every envelope the box takes whole envelopes
      if (!(e.mods & (kShift | kPrimary))) clearSelection();
      [[fallthrough]];
    }
    case G::Box: {
      const SkRect old = fBox;
      fBox = SkRect::MakeLTRB(std::min(fP0.x(), p.x()), std::min(fP0.y(), p.y()), std::max(fP0.x(), p.x()), std::max(fP0.y(), p.y()));
      fT->invalidate(unite(old, fBox).makeOutset(2, 2));
      boxSelect();
      return;
    }
    case G::Random: randomDrag(p); return;
    case G::Lift:
    case G::TrimDot: trimDrag(e, p); return;
    case G::Env:
    case G::Edge: envDrag(e, p); return;
    default: return;
  }
}

void LaneHand::boxSelect() {
  song::Song* S = fS->song();
  const double b0 = beatAt(fBox.left()), b1 = beatAt(fBox.right());
  if (fBoxEnv) {
    std::set<EnvSel> now = fEnv0;
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      const song::Track& t = S->tracks[i];
      for (size_t l = 0; l < t.lanes.size(); ++l) {
        const Place P = place((int)i, (int)l);
        if (!P.L || P.param || P.top > fBox.bottom() || P.top + P.h < fBox.top()) continue;
        auto it = t.envP.find(P.L->key);
        if (it == t.envP.end()) continue;
        for (const song::EnvPiece& q : it->second) if (q.ae >= b0 && q.as <= b1) now.insert({t.id, P.L->key, t.clips[q.clip].id, q.layer});
      }
    }
    for (const EnvSel& s : now) if (!fEnv.count(s)) touch(s.track, s.key);
    for (const EnvSel& s : fEnv) if (!now.count(s)) touch(s.track, s.key);
    fEnv = std::move(now);
    return;
  }
  // dots of one line: the one under the start of the box, else the one with most dots in it
  Line best;
  std::vector<int> pick;
  bool bestStart = false;
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    for (size_t l = 0; l < t.lanes.size(); ++l) {
      const Place P = place((int)i, (int)l);
      if (!P.L || P.top > fBox.bottom() || P.top + P.h < fBox.top()) continue;
      std::vector<Line> lines;
      if (P.param) lines.push_back(lineAt(P, 0, false));
      else if (auto it = t.envP.find(P.L->key); it != t.envP.end())
        for (const song::EnvPiece& q : it->second) if (q.ae >= b0 && q.as <= b1) { Line x; x.track = t.id; x.key = P.L->key; x.clip = t.clips[q.clip].id; x.layer = q.layer; lines.push_back(x); }
      for (const Line& x : lines) {
        const std::vector<Pt>* q = points(x);
        if (!q) continue;
        double lo, hi;
        range(x, lo, hi);
        const double o = origin(x);
        std::vector<int> d;
        for (auto it = std::lower_bound(q->begin(), q->end(), b0 - o, [](const Pt& a, double b) { return a.b < b; }); it != q->end() && it->b <= b1 - o; ++it) {
          const float y = yOf(it->v, P.top, P.h, P.param);
          if (it->b >= lo - 1e-6 && it->b <= hi + 1e-6 && y >= fBox.top() && y <= fBox.bottom()) d.push_back(int(it - q->begin()));
        }
        const bool start = fP0.y() >= P.top && fP0.y() < P.top + P.h;
        if (d.empty() || (bestStart && !start)) continue;
        if ((start && !bestStart) || d.size() > pick.size()) { best = x; pick = d; bestStart = start; }
      }
    }
  }
  if (!(best == fSelLine) || pick != fSel) select(best, pick);
}

// ================================================================================================ envelopes as blocks

void LaneHand::snapshot(const std::string& key) {
  fSnap.clear();
  std::set<std::string> keys = {key};
  for (const EnvSel& s : fEnv) keys.insert(s.key);
  for (const song::Track& t : fS->song()->tracks)
    for (const song::Clip& c : t.clips)
      for (const std::string& k : keys) { auto it = c.envL.find(k); fSnap[c.id + "|" + k] = it == c.envL.end() ? std::vector<song::EnvLayer>{} : it->second; }
}
void LaneHand::restore() {
  for (song::Track& t : fS->song()->tracks) {
    std::set<std::string> ks;
    for (song::Clip& c : t.clips)
      for (const char* k : {"vol", "pan", "cut", "res"}) {
        auto it = fSnap.find(c.id + "|" + k);
        if (it == fSnap.end()) continue;
        if (it->second.empty()) { if (!c.envL.erase(k)) continue; } else c.envL[k] = it->second;
        ks.insert(k);
      }
    for (const std::string& k : ks) song::deriveEnv(t, k);
  }
}

void LaneHand::envDrag(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  const bool free = e.mods & kShift;
  if (fG == G::Edge) {  // the window's end; Alt: the dots stretch with it. Always from the press, so nothing is lost on the way
    restore();
    int ti;
    song::Clip* c = clip(fHeld.clip, &ti);
    song::EnvLayer* L = layer(fHeld.track, fHeld.key, fHeld.clip, fHeld.layer);
    if (!c || !L) return;
    double s = fHs, x = fHe;
    const double at = fS->snapBeat((fRightEdge ? fHe : fHs) + (p.x() - fP0.x()) / fS->view().ppb, free);
    if (fRightEdge) x = std::max(at, fHs + kMinEnv); else s = std::max(0.0, std::min(at, fHe - kMinEnv));
    if (e.mods & kAlt) {
      const double f = (x - s) / (fHe - fHs);
      for (Pt& q : L->pts) q.b = (s - c->start) + (q.b - (fHs - c->start)) * f;
    }
    song::setEnvWin(*c, *L, s - c->start, x - c->start);
    L->z = song::envTopZ(*S);
    song::deriveEnv(S->tracks[ti], fHeld.key);
    touch(fHeld.track, fHeld.key);
    return;
  }
  const double raw = (p.x() - fP0.x()) / fS->view().ppb;
  if (fEnv.size() > 1 && fEnv.count(fHeld) && !(e.mods & kAlt)) {  // several: together in time, each on its own clip and lane
    restore();
    double db = fS->snapBeat(fHs + raw, free) - fHs, first = 1e300;
    for (const EnvSel& s : fEnv)
      if (const song::EnvLayer* L = layer(s.track, s.key, s.clip, s.layer)) { const song::Clip* c = clip(s.clip); first = std::min(first, c->start + song::envWin(*c, *L).s); }
    db = std::max(db, -first);
    double z = song::envTopZ(*S);
    std::set<std::pair<int, std::string>> done;
    for (const EnvSel& s : fEnv) {
      int ti;
      song::Clip* c = clip(s.clip, &ti);
      song::EnvLayer* L = layer(s.track, s.key, s.clip, s.layer);
      if (!c || !L) continue;
      const song::EnvWin w = song::envWin(*c, *L);
      for (Pt& q : L->pts) q.b += db;
      song::setEnvWin(*c, *L, w.s + db, w.e + db);
      L->z = z++;
      done.insert({ti, s.key});
    }
    for (const auto& [ti, k] : done) { song::deriveEnv(S->tracks[ti], k); touch(S->tracks[ti].id, k); }
    fLand = Land();
    fLand.on = true;
    return;
  }
  const bool slide = e.mods & kPrimary, copy = e.mods & kAlt;
  if (slide) {  // Ctrl/Cmd: only the line moves, inside its window
    restore();
    int ti;
    song::Clip* c = clip(fHeld.clip, &ti);
    song::EnvLayer* L = layer(fHeld.track, fHeld.key, fHeld.clip, fHeld.layer);
    if (!c || !L || L->pts.empty()) return;
    const song::EnvWin w = song::envWin(*c, *L);
    double db = fS->snapBeat(fHs + raw, free) - fHs, a = 1e300, z = -1e300;
    for (const Pt& q : L->pts) if (q.b >= w.s - 1e-6 && q.b <= w.e + 1e-6) { a = std::min(a, q.b); z = std::max(z, q.b); }
    if (a <= z) db = std::clamp(db, w.s - a, w.e - z);
    for (Pt& q : L->pts) q.b += db;
    song::deriveEnv(S->tracks[ti], fHeld.key);
    touch(fHeld.track, fHeld.key);
    fT->invalidate(fLand.r.makeOutset(3, 3));
    fLand = Land();
    fLand.on = true;
    return;
  }
  // one envelope: it is lifted out of its lane (what it covered shows again) and follows the pointer; it lands in the clip it
  // lies over most, on whatever track the pointer is
  const bool first = !fLand.on || fCopy != copy || fLand.clip.empty();
  fCopy = copy;
  if (first) {
    restore();
    int ti;
    song::Clip* c = clip(fHeld.clip, &ti);
    if (c && !copy) {
      auto& L = c->envL[fHeld.key];
      L.erase(std::remove_if(L.begin(), L.end(), [&](const song::EnvLayer& l) { return l.id == fHeld.layer; }), L.end());
      if (L.empty()) c->envL.erase(fHeld.key);
      song::deriveEnv(S->tracks[ti], fHeld.key);
    }
    touch(fHeld.track, fHeld.key);
  }
  fLand.on = true;
  const double s = std::max(0.0, fS->snapBeat(fHs + raw, free)), z = s + (fHe - fHs);
  int row = fS->trackAtY(p.y() + fS->view().y0);
  if (row < 0 || row >= (int)S->tracks.size() || S->tracks[row].clips.empty()) row = S->trackIndex(fHeld.track);
  if (row < 0) return;
  const song::Track& t = S->tracks[row];
  const song::Clip* to = nullptr;
  double bo = 0, bd = 1e300;
  for (const song::Clip& c : t.clips) {
    const double ov = std::min(z, c.start + c.len) - std::max(s, c.start), d = std::min(std::fabs(s - (c.start + c.len)), std::fabs(c.start - z));
    if (ov > 1e-9 ? ov > bo : (bo <= 0 && d < bd)) { to = &c; bo = std::max(ov, 0.0); bd = d; }
  }
  if (!to) return;
  fLand.track = row;
  fLand.clip = to->id;
  fLand.s = s;
  fLand.e = z;
  const Place P = place(t.id, fHeld.key);
  const float top = P.L ? P.top : fS->rowTop(row) - fS->view().y0 + fS->rowHeight(row) - fS->view().laneH, high = P.L ? P.h : fS->view().laneH;
  const SkRect r = SkRect::MakeLTRB(xOf(s), top, xOf(z), top + high);
  fT->invalidate(unite(fLand.r, r).makeOutset(3, 3));
  fLand.r = r;
}

void LaneHand::envDrop(const PointerEvent&) {
  song::Song* S = fS->song();
  std::set<std::string> touched;
  if (fG == G::Edge) { commitEnv(fHeld.key, {fHeld.clip}, "Resize envelope"); return; }
  if (fLand.clip.empty()) {  // several, or a slide inside the window: already in place
    std::vector<song::Song::EnvEdit> e;
    std::set<std::pair<std::string, std::string>> seen;
    std::set<EnvSel> which = fEnv;
    which.insert(fHeld);
    for (const EnvSel& s : which)
      if (seen.insert({s.clip, s.key}).second) if (const song::Clip* c = clip(s.clip)) if (auto it = c->envL.find(s.key); it != c->envL.end()) e.push_back({s.clip, s.key, it->second});
    S->setEnvLayers(e, which.size() > 1 ? "Move envelopes" : "Move envelope");
    fS->envelopesChanged();
    return;
  }
  int ti;
  song::Clip* to = clip(fLand.clip, &ti);
  if (!to) { restore(); touch(fHeld.track, fHeld.key); return; }
  const std::string tid = S->tracks[ti].id;
  const song::Clip* from = clip(fHeld.clip);
  song::EnvLayer L = fHeldL;
  const double shift = (from ? from->start : 0) + (fLand.s - fHs) - to->start;
  for (Pt& q : L.pts) q.b += shift;
  song::setEnvWin(*to, L, fLand.s - to->start, fLand.e - to->start);
  L.z = song::envTopZ(*S);
  auto& list = to->envL[fHeld.key];
  if (fCopy || std::any_of(list.begin(), list.end(), [&](const song::EnvLayer& l) { return l.id == L.id; })) L.id = song::newLayerId();
  list.push_back(L);
  const EnvSel now{tid, fHeld.key, to->id, L.id};
  touched = {fHeld.clip, to->id};
  const size_t steps = S->history().undoSteps().size();
  const char* label = fCopy ? "Copy envelope" : "Move envelope";
  std::vector<song::Song::EnvEdit> e;
  for (const std::string& id : touched)
    if (const song::Clip* c = clip(id)) { auto it = c->envL.find(fHeld.key); e.push_back({id, fHeld.key, it == c->envL.end() ? std::vector<song::EnvLayer>{} : it->second}); }
  S->setEnvLayers(e, label);
  bool lane = false;
  for (const song::Lane& l : S->tracks[ti].lanes) lane = lane || l.key == fHeld.key;
  if (!lane) { S->showLane(ti, fHeld.key, true); S->squashSince(steps, label); }  // another track: its lane opens, in the same undo step
  fEnv = {now};
  fS->envelopesChanged(!lane);
}

// ================================================================================================ letting go

void LaneHand::release(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->song();
  if (fG == G::TrimWait) trimStart(fP0);  // a click on the trim line: a dot
  const G g = fG;
  const bool moved = fMoved;
  const Place P = place(fPT, fPK);
  if (g != G::Env && g != G::Edge) fG = G::None;
  fTip.clear();
  switch (g) {
    case G::Paint: {
      if (!P.L) return;
      if (!moved) {  // a click: one dot on the grid
        double lo, hi;
        range(fLine, lo, hi);
        Pt d;
        d.b = std::clamp(fS->snapBeat(beatAt(p.x()), (e.mods & (kPrimary | kAlt | kShift)) || !fS->snapOpt.dots) - fOrg, lo, hi);
        d.v = vOf(p.y(), P.top, P.h, P.param);
        std::vector<Pt> q = fPts0;
        auto at = std::upper_bound(q.begin(), q.end(), d.b, [](double x, const Pt& y) { return x < y.b; });
        const int i = int(at - q.begin());
        q.insert(at, d);
        put(fLine, std::move(q));
        commit(fLine, "Add dot");
        select(fLine, {i});
        return;
      }
      commit(fLine, "Draw automation");  // as it was drawn: nothing moves on release
      return;
    }
    case G::Dots:
      fTrIdx.clear();
      if (moved) { const std::vector<int> d = fSel; commit(fLine, fCopy ? "Copy dots" : d.size() == 1 ? "Move dot" : "Move dots"); select(fLine, d); }
      else if (fToggle) { std::vector<int> d = fSel; d.erase(std::remove(d.begin(), d.end(), fIdx), d.end()); select(fLine, d); }
      else if (!(e.mods & kShift) && fSel.size() > 1) select(fLine, {fIdx});
      return;
    case G::Bend:
    case G::BendKey: if (moved) commit(fLine, "Bend"); return;
    case G::Seg: if (moved) commit(fLine, "Move line"); return;
    case G::Trim: {
      if (moved) {
        const bool all = fTrIdx.size() == fPts0.size();
        const std::vector<int> d = fLine == fSelLine ? dots() : std::vector<int>{};
        commit(fLine, "Trim automation");
        if (all) fTrims[fLine.id()] = fTr;
        if (!d.empty()) select(fLine, d);
      }
      fTrIdx.clear();
      if (P.L) touch(fPT, fPK);
      return;
    }
    case G::Lift:
    case G::TrimDot: trimDrop(g == G::Lift ? "Trim automation" : "Trim line"); return;
    case G::Random:
      if (moved) { const std::vector<int> d = fTrIdx; commit(fLine, "Random range"); select(fLine, d); }
      fTrIdx.clear();
      return;
    case G::Right: rightClick(e, p); return;
    case G::Box:
      fT->invalidate(fBox.makeOutset(2, 2));
      fBox = SkRect::MakeEmpty();
      if (any()) fS->dropClipSelection();
      return;
    case G::Env:
    case G::Edge:
      if (moved) envDrop(e);
      else if (g == G::Env) {
        if (fToggle && fWas) fEnv.erase(fHeld);
        else if (!fToggle && fWas && fEnv.size() > 1) { clearSelection(); fEnv.insert(fHeld); }
      }
      fG = G::None;
      fT->invalidate(fLand.r.makeOutset(3, 3));
      fLand = Land();
      fSnap.clear();
      fCopy = false;
      touch(fHeld.track, fHeld.key);
      if (!fEnv.empty()) fS->dropClipSelection();
      (void)S;
      return;
    default: return;
  }
}

void LaneHand::rightClick(const PointerEvent& e, SkPoint p) {
  const Place P = place(fPT, fPK);
  if (!P.L || !fT->window()) return;
  const SkRect wr = fT->winRect();
  const SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
  if (const TrimHit t = trimHit(P.track, P.lane, p); t.what == TrimHit::Dot) {
    if (trimHold(P.track, P.lane)) trimDelete(t.dot);
    return;
  }
  const Line l = lineAt(P, beatAt(p.x()), false);
  if (l.ok()) {
    const int dot = dotAt(l, P, p, 9);
    if (dot >= 0) {
      std::vector<int> d = l == fSelLine ? dots() : std::vector<int>{};
      const auto in = std::find(d.begin(), d.end(), dot);
      if (!(e.mods & (kShift | kPrimary))) {
        if (d.size() > 1 && in != d.end()) { shapeMenu(l, P, d[0], at); return; }  // one of several: the shape of all their lines
        // a plain right-click takes the dot away at once, one undo step (Ilja, 13 Dec 2026)
        Line x = l;
        std::vector<Pt> q = *points(l);
        q.erase(q.begin() + dot);
        clearSelection();
        put(x, std::move(q));
        commit(x, "Delete dot");
        return;
      } else if (in != d.end()) d.erase(in);
      else d.push_back(dot);
      for (const EnvSel& s : fEnv) touch(s.track, s.key);
      fEnv.clear();
      select(l, d);
      fS->dropClipSelection();
      return;
    }
    const int seg = segAt(l, P, p, P.param ? 1e9f : kLineHit);
    if (seg >= 0 && (P.param || p.y() > P.top + kBar)) { shapeMenu(l, P, seg, at); return; }
    if (!P.param) {
      const EnvSel s{l.track, l.key, l.clip, l.layer};
      if (fEnv.size() > 1 && fEnv.count(s)) { envsMenu(at); return; }
      clearSelection();
      fEnv = {s};
      touch(s.track, s.key);
      envMenu(s, P, at);
      return;
    }
  }
  fS->laneMenu(P.track, P.lane, at);
}

// ================================================================================================ menus

void LaneHand::shapeMenu(const Line& l, const Place& P, int seg, SkPoint at) {
  const std::vector<Pt>* cur = points(l);
  if (!cur) return;
  // every selected dot's line when the clicked one belongs to the selection
  std::vector<int> segs = {seg};
  if (l == fSelLine) { const std::vector<int> d = dots(); if (std::find(d.begin(), d.end(), seg) != d.end()) segs = d; }
  segs.erase(std::remove_if(segs.begin(), segs.end(), [&](int i) { return i + 1 >= (int)cur->size(); }), segs.end());
  if (segs.empty()) return;
  const std::vector<Pt> was = *cur;
  const Pt p0 = was[segs[0]];
  using Shape = std::pair<std::string, double>;
  auto apply = [this, l, segs, was](const std::function<void(Pt&)>& f) {
    std::vector<Pt> q = was;
    for (int i : segs) if (i < (int)q.size()) f(q[i]);
    Line x = l;
    put(x, std::move(q));
  };
  auto still = [this, l, was] { const std::vector<Pt>* now = points(l); return now && now->size() == was.size(); };
  ArrangeScreen* S = fS;
  std::vector<MenuItem> items;
  auto add = [&](const char* label, Shape sh, bool checked) {
    auto set = [sh](Pt& q) { q.s = sh.first; q.c = sh.second; };
    MenuItem m;
    m.label = label;
    m.check = true;
    m.checked = checked;
    // the lane shows the shape while the pointer rests on it; nothing is kept until it is chosen
    m.hover = [apply, still, set, S](bool on) { if (!View::alive(S) || !still()) return; if (on) apply(set); else apply([](Pt&) {}); };
    m.run = [this, apply, still, set, l] { if (!still()) return; apply(set); const std::vector<int> d = l == fSelLine ? dots() : std::vector<int>{}; commit(l, "Shape"); if (!d.empty()) select(l, d); };
    items.push_back(std::move(m));
  };
  const bool plain = p0.s.empty();
  add("Line", {"", 0}, plain && p0.c == 0);
  add("Curve, slow start", {"", 0.6}, plain && p0.c > 0);
  add("Curve, fast start", {"", -0.6}, plain && p0.c < 0);
  add("Hold", {"h", 0}, p0.s == "h");
  add("S-curve", {"sc", 0}, p0.s == "sc");
  add("Stairs", {"st", 0}, p0.s == "st");
  add("Sine", {"sn", 0}, p0.s == "sn");
  add("Pulse", {"pu", 0}, p0.s == "pu");
  if (!plain && p0.s != "h") {
    const double st = p0.s == "st" ? 1 / 3.0 : p0.s == "sc" ? 0.2 : 2 / 7.0;
    items.push_back({"-"});
    for (int d : {1, -1}) {
      MenuItem m;
      m.label = p0.s == "sc" ? (d > 0 ? "Steeper" : "Softer") : (d > 0 ? "More" : "Fewer");
      m.run = [this, apply, still, l, d, st] { if (!still()) return; apply([&](Pt& q) { if (!q.s.empty()) q.c = std::clamp(q.c + d * st, -1.0, 1.0); }); commit(l, "Shape"); };
      items.push_back(std::move(m));
    }
  }
  items.push_back({"-"});
  if (l == fSelLine && !dots().empty()) {
    MenuItem rnd;
    rnd.label = "Random range of the selected dots";
    rnd.kids = randomItems();
    items.push_back(std::move(rnd));
    if (dots().size() > 1) { MenuItem b; b.label = "Box around the selected dots"; b.run = [this] { boxSelected(); }; items.push_back(std::move(b)); }
  }
  MenuItem ed;
  ed.label = "Automation editor\xE2\x80\xA6";
  ed.run = [S, ti = P.track, li = P.lane, id = l.clip] { S->openAutoEditor(ti, li, id); };
  items.push_back(ed);
  MenuItem lane;
  lane.label = "Whole lane";
  lane.kids = fS->laneMenuItems(P.track, P.lane);
  items.push_back(lane);
  openMenu(*fT->window(), std::move(items), at);
}

void LaneHand::envMenu(const EnvSel& s, const Place& P, SkPoint at) {
  const song::Clip* c = clip(s.clip);
  const song::EnvLayer* L = layer(s.track, s.key, s.clip, s.layer);
  if (!c || !L) return;
  const bool off = c->envOff.count(s.key) > 0;
  const size_t n = L->pts.size();
  std::vector<MenuItem> items;
  auto add = [&](const std::string& label, std::function<void()> f, bool danger = false, bool disabled = false) {
    MenuItem m; m.label = label; m.run = std::move(f); m.danger = danger; m.disabled = disabled; items.push_back(std::move(m));
  };
  { MenuItem h; h.label = std::string("Envelope \xC2\xB7 ") + envName(s.key); h.disabled = true; items.push_back(h); }
  add("Bypass", [this, s] { bypass({s}); });
  items.back().check = true;
  items.back().checked = off;
  add("Duplicate", [this, s] {
    const song::Clip* c = clip(s.clip);
    const song::EnvLayer* L = layer(s.track, s.key, s.clip, s.layer);
    if (!c || !L) return;
    const song::EnvWin w = song::envWin(*c, *L);
    const double d = w.e - w.s;
    if (w.e + d > c->len + 1e-6) { if (fT->window()) fT->window()->notify("No room after this envelope in its clip. Make the clip longer or the envelope shorter.", 2); return; }
    song::EnvLayer n = *L;
    n.id = song::newLayerId();
    n.z = song::envTopZ(*fS->song());
    for (Pt& q : n.pts) q.b += d;
    const EnvSel now{s.track, s.key, s.clip, n.id};
    editEnv(s, "Duplicate envelope", [&](song::Clip& c, song::EnvLayer&) { song::setEnvWin(c, n, w.e, w.e + d); c.envL[s.key].push_back(n); });
    fEnv = {now};
    touch(s.track, s.key);
  });
  add("Delete", [this, s] { fEnv = {s}; fSel.clear(); deleteSelected(); }, true);
  add("Open in Automation editor", [this, ti = P.track, li = P.lane, s] { fS->openAutoEditor(ti, li, s.clip); });
  add("Simplify (" + std::to_string(n) + " dots now)", [this, s] {
    editEnv(s, "Simplify envelope", [](song::Clip& c, song::EnvLayer& l) { const song::EnvWin w = song::envWin(c, l); l.pts = song::fitPts(l.pts, w.s, w.e, kFitTol); });
  }, false, n < 3);
  items.push_back({"-"});
  add("Reverse", [this, s] {
    editEnv(s, "Reverse envelope", [](song::Clip& c, song::EnvLayer& l) {
      const song::EnvWin w = song::envWin(c, l);
      std::vector<Pt> in, out;
      for (const Pt& q : l.pts) (q.b >= w.s - 1e-6 && q.b <= w.e + 1e-6 ? in : out).push_back(q);
      // a line that runs on past an end is cut there, so its visible part turns around too
      auto cut = [&](double b) {
        Pt q;
        q.b = b;
        q.v = song::ptsAt(l.pts, b, 0);
        for (const Pt& o : l.pts) if (o.b < b - 1e-6 && o.s.empty()) q.c = o.c;
        return q;
      };
      if (!l.pts.empty() && l.pts.front().b < w.s - 1e-6 && (in.empty() || in.front().b > w.s + 1e-6)) in.insert(in.begin(), cut(w.s));
      if (!l.pts.empty() && l.pts.back().b > w.e + 1e-6 && (in.empty() || in.back().b < w.e - 1e-6)) in.push_back(cut(w.e));
      const size_t n = in.size();
      for (size_t j = 0; j < n; ++j) {
        Pt q = in[n - 1 - j];
        q.b = w.s + w.e - q.b;
        q.c = 0;
        q.s.clear();
        if (j + 1 < n) { q.s = in[n - 2 - j].s; q.c = q.s.empty() ? -in[n - 2 - j].c : in[n - 2 - j].c; }  // the line after it is the one that led to it
        out.push_back(q);
      }
      sortPts(out);
      l.pts = std::move(out);
    });
  });
  add("Flip upside down", [this, s] { editEnv(s, "Flip envelope", [](song::Clip&, song::EnvLayer& l) { for (Pt& q : l.pts) q.v = 1 - q.v; }); });
  add("Reset to flat", [this, s] {
    editEnv(s, "Reset envelope", [&](song::Clip& c, song::EnvLayer& l) {
      const song::EnvWin w = song::envWin(c, l);
      l.pts.erase(std::remove_if(l.pts.begin(), l.pts.end(), [&](const Pt& q) { return q.b >= w.s - 1e-6 && q.b <= w.e + 1e-6; }), l.pts.end());
      for (double b : {w.s, w.e}) { Pt q; q.b = b; q.v = song::envRest(s.key); l.pts.push_back(q); }
      sortPts(l.pts);
    });
  });
  items.push_back({"-"});
  MenuItem lane;
  lane.label = "Whole lane";
  lane.kids = fS->laneMenuItems(P.track, P.lane);
  items.push_back(lane);
  openMenu(*fT->window(), std::move(items), at);
}

void LaneHand::bypass(const std::set<EnvSel>& which) {
  std::set<std::pair<std::string, std::string>> ck;
  bool all = true;
  for (const EnvSel& s : which) if (const song::Clip* c = clip(s.clip)) { ck.insert({s.clip, s.key}); all = all && c->envOff.count(s.key); }
  if (ck.empty()) return;
  fS->song()->setEnvOff({ck.begin(), ck.end()}, !all);
  fS->envelopesChanged();
}

void LaneHand::envsMenu(SkPoint at) {
  std::map<std::string, int> per;
  std::set<std::string> keys;
  bool off = true;
  for (const EnvSel& s : fEnv) { ++per[s.track + "|" + s.key]; keys.insert(s.key); if (const song::Clip* c = clip(s.clip)) off = off && c->envOff.count(s.key); }
  const bool can = std::any_of(per.begin(), per.end(), [](const auto& p) { return p.second > 1; });
  std::vector<MenuItem> items(5);
  items[0].label = std::to_string(fEnv.size()) + " envelopes \xC2\xB7 " + (keys.size() == 1 ? envName(*keys.begin()) : "several lanes");
  items[0].disabled = true;
  items[1].label = "Merge into one envelope";
  items[1].disabled = !can;
  items[1].run = [this] { merge(); };
  items[2].label = "Bypass";
  items[2].check = true;
  items[2].checked = off;
  items[2].run = [this] { bypass(fEnv); };
  items[3].label = "-";
  items[4].label = "Delete";
  items[4].danger = true;
  items[4].run = [this] { fSel.clear(); deleteSelected(); };
  openMenu(*fT->window(), std::move(items), at);
}

// the selected envelopes of each lane become one, from the first to the last: what plays there now is written into it, so the
// sound stays the same (gaps play the rest value, as they do now). One undo step.
bool LaneHand::merge() {
  song::Song* S = fS->song();
  auto say = [&](const char* t) { if (fT->window()) fT->window()->notify(t, 2); };
  std::map<std::pair<std::string, std::string>, std::vector<EnvSel>> lanes;
  for (const EnvSel& s : fEnv) {
    const song::Clip* c = clip(s.clip);
    if (!c || !layer(s.track, s.key, s.clip, s.layer)) continue;
    if (c->envOff.count(s.key)) { say("Turn Bypass off on the selected envelopes first: a bypassed envelope cannot be merged without changing the sound."); return false; }
    lanes[{s.track, s.key}].push_back(s);
  }
  std::vector<song::Song::EnvEdit> edits;
  std::set<EnvSel> now;
  for (auto& [tk, v] : lanes) {
    if (v.size() < 2) continue;
    const int ti = S->trackIndex(tk.first);
    if (ti < 0) continue;
    song::Track& t = S->tracks[ti];
    const std::string& key = tk.second;
    double a = 1e300, z = -1e300;
    song::Clip* host = nullptr;
    for (const EnvSel& s : v) {
      song::Clip* c = clip(s.clip);
      const song::EnvWin w = song::envWin(*c, *layer(s.track, s.key, s.clip, s.layer));
      if (c->start + w.s < a) { a = c->start + w.s; host = c; }
      z = std::max(z, c->start + w.e);
    }
    const double rest = song::envRest(key);
    std::vector<Pt> q;
    double end = a;
    auto dot = [&](double b, double val) { Pt d; d.b = b; d.v = val; q.push_back(d); };
    for (const song::EnvPiece& p : t.envP[key]) {
      if (p.ae <= a + 1e-6 || p.as >= z - 1e-6 || t.clips[p.clip].envOff.count(key)) continue;
      std::vector<Pt> d = song::pieceDots(t, p, a, z, rest);
      const double lo = std::max(p.as, a);
      if (!q.empty()) {
        if (lo - end > 3e-4) { dot(end + 1e-4, rest); dot(lo - 1e-4, rest); }
        else if (std::fabs(q.back().v - d.front().v) < 1e-9 && q.back().s.empty() && q.back().c == 0) q.pop_back();
        else q.back().b = std::max(d.front().b - 1e-4, q.size() > 1 ? q[q.size() - 2].b + 1e-6 : 0.0);  // a jump stays a jump
      }
      q.insert(q.end(), d.begin(), d.end());
      end = std::min(p.ae, z);
    }
    if (q.empty() || !host) continue;
    song::EnvLayer n;
    n.id = song::newLayerId();
    n.z = song::envTopZ(*S);
    n.pts = q;
    for (Pt& d : n.pts) d.b -= host->start;
    song::setEnvWin(*host, n, a - host->start, z - host->start);
    std::set<std::string> clips;
    for (const EnvSel& s : v) {
      auto& L = clip(s.clip)->envL[key];
      L.erase(std::remove_if(L.begin(), L.end(), [&](const song::EnvLayer& l) { return l.id == s.layer; }), L.end());
      clips.insert(s.clip);
    }
    host->envL[key].push_back(n);
    for (const std::string& id : clips) edits.push_back({id, key, clip(id)->envL[key]});
    now.insert({t.id, key, host->id, n.id});
  }
  if (edits.empty()) { say("Select two or more envelopes on the same lane to merge them."); return false; }
  const size_t was = fEnv.size();
  S->setEnvLayers(edits, "Merge envelopes");
  fEnv = now;
  fSel.clear();
  fS->envelopesChanged();
  if (fT->window()) fT->window()->notify(std::to_string(was) + " envelopes merged into " + (now.size() > 1 ? std::to_string(now.size()) + " (one per lane)." : "one."), 1);
  return true;
}

// ================================================================================================ drawing

// every automation has its own colour (song/auto_colours.h, saved with the song), the same one over the clips, in its lane,
// in the lane's header, in the Automation editor and in the overview
SkColor LaneHand::colour(const std::string& track, const std::string& key) {
  song::Song* S = fS->song();
  if (fColSong != S || fColAt != S->version) {
    fColSong = S;
    fColAt = S->version;
    fCols = song::autoColours(S->value());
    fIds.clear();
    for (const auto& [id, c] : fCols) {  // "<kind>:<track>:<key>", in order
      const size_t a = id.find(':'), b = a == std::string::npos ? a : id.find(':', a + 1);
      if (b != std::string::npos) fIds[id.substr(a + 1, b - a - 1)].push_back(id);
    }
  }
  if (key.rfind("p:", 0) == 0) {
    if (song::isLiveLane(key.substr(2))) return colour(track, "p:" + song::laneKnob(key.substr(2)));  // a Live lane has the colour of its knob's own lane
    const auto it = fCols.find(key.substr(2));
    return it != fCols.end() ? it->second : song::parseColor(S->value().get("acol").get(key).str(), song::nextAutoColour(fCols, track));
  }
  return song::parseColor(S->value().get("acol").get(key).str(), key == "pan" ? 0xff8fe3ff : key == "cut" ? 0xffb583ff : key == "res" ? 0xffff9a8a : 0xffffe08a);
}

const std::vector<std::string>& LaneHand::idsOf(const std::string& track) {
  static const std::vector<std::string> none;
  colour(track, "vol");  // up to date
  auto it = fIds.find(track);
  return it == fIds.end() ? none : it->second;
}

void LaneHand::foldTrack(int ti) {
  song::Song* S = fS->song();
  const song::Track& t = S->tracks[ti];
  fFold.clear();
  fFoldOn = t.lanes.empty();
  if (!fFoldOn || S->pauto.empty()) return;
  for (const std::string& id : idsOf(t.id))
    if (!S->laneOff(id)) fFold.push_back({&S->pauto.at(id), colour(t.id, "p:" + id), "p:" + id});
}

static const char* const kEnvKeys[] = {"vol", "pan", "cut", "res"};
float LaneHand::foldY(const SkRect& body, double v) {  // on a low clip the line has nearly all of its height
  const float in = std::clamp(body.height() * 0.1f, 1.f, 3.f);
  return body.top() + in + float(1 - v) * (body.height() - 2 * in);
}

bool LaneHand::nearFolded(SkPoint p, const ArrHit& h) {
  song::Song* S = fS->song();
  std::string track, key;
  if (S && h.zone != ArrHit::None && h.zone != ArrHit::Lane && h.track >= 0 && h.track < (int)S->tracks.size() && h.clip >= 0 &&
      h.clip < (int)S->tracks[(size_t)h.track].clips.size() && S->tracks[(size_t)h.track].lanes.empty()) {
    const song::Track& t = S->tracks[(size_t)h.track];
    const song::Clip& k = t.clips[(size_t)h.clip];
    const SkRect body = ArrTimeline::clipBody(fT->clipRect(h.track, h.clip));
    if (body.height() >= 16 && body.width() >= 6 && body.contains(p.x(), p.y())) {
      const double b = beatAt(p.x());
      float best = 5.5f;  // points: how close the pointer has to be
      auto see = [&](const std::vector<Pt>& q, double o, const std::string& name) {
        if (q.empty()) return;
        const float d = std::fabs(foldY(body, song::ptsAt(q, b - o, q[0].v)) - p.y());
        if (d < best) { best = d; key = name; }
      };
      for (const char* e : kEnvKeys) {
        auto it = k.env.find(e);
        if (it != k.env.end() && !k.envOff.count(e)) see(it->second, k.start, e);
      }
      if (!S->pauto.empty()) {
        for (const std::string& id : idsOf(t.id))
          if (!S->laneOff(id)) see(S->pauto.at(id), 0, "p:" + id);
      }
      if (!key.empty()) track = t.id;
    }
  }
  if (track == fNearTrack && key == fNearKey) return false;
  auto row = [&](const std::string& id) {
    const int ti = id.empty() ? -1 : S->trackIndex(id);
    if (ti >= 0) fT->invalidate(SkRect::MakeXYWH(fT->area().left(), fS->rowTop(ti) - float(fS->view().y0) - 1, fT->area().width(), fS->rowHeight(ti) + 2));
  };
  if (S) { row(fNearTrack); if (track != fNearTrack) row(track); }
  fNearTrack = track;
  fNearKey = key;
  return true;
}

void LaneHand::drawFolded(SkCanvas* c, int ti, int ci, const SkRect& body, int which) {
  song::Song* S = fS->song();
  const song::Track& t = S->tracks[ti];
  const song::Clip& k = t.clips[ci];
  if (!fFoldOn || body.height() < 8 || body.width() < 6 || (fFold.empty() && k.env.empty())) return;
  const SkRect seen = c->getLocalClipBounds();
  const float xa = std::max(body.left(), seen.left() - 2), xb = std::min(body.right(), seen.right() + 2);
  if (xb <= xa) return;
  // the line under the pointer is bright and in front, the track's others faint, so one line can be followed among many
  const bool pick = fNearTrack == t.id && !fNearKey.empty();
  if (which == 2 && !pick) return;
  struct Drawn { SkPath path; SkColor col; bool hot; };
  std::vector<Drawn> lines;
  auto add = [&](const std::vector<Pt>& p, double o, SkColor col, const std::string& name) {
    const bool hot = pick && name == fNearKey;
    if (p.empty() || (which == 1 && hot) || (which == 2 && !hot)) return;
    auto Y = [&](double v) { return foldY(body, v); };
    const double A = beatAt(xa) - o, B = beatAt(xb) - o;
    SkPath path;
    path.moveTo(xa, Y(song::ptsAt(p, A, p[0].v)));
    size_t i = size_t(std::lower_bound(p.begin(), p.end(), A, [](const Pt& q, double z) { return q.b < z; }) - p.begin());
    if (i) --i;
    // dots closer than half a point: the first, the lowest, the highest and the last of them, so a step (two dots on one beat)
    // stays a step and a long recorded move stays cheap
    SkPoint lo{}, hi{}, z{};
    float col0 = -1e9f;
    auto rest = [&] {
      if (col0 < -1e8f) return;
      const SkPoint *a = &lo, *b = &hi;
      if (a->fX > b->fX) std::swap(a, b);
      for (const SkPoint* q : {a, b, (const SkPoint*)&z}) {
        SkPoint had;
        if (!path.getLastPt(&had) || had != *q) path.lineTo(*q);
      }
      col0 = -1e9f;
    };
    for (; i < p.size() && p[i].b < B; ++i) {
      const SkPoint q{xOf(o + p[i].b), Y(p[i].v)};
      if (q.fX > xa) {
        if (q.fX - col0 >= 0.5f) { rest(); path.lineTo(q); col0 = q.fX; lo = hi = z = q; }
        else { z = q; if (q.fY < lo.fY) lo = q; if (q.fY > hi.fY) hi = q; }
      }
      if (i + 1 == p.size() || (p[i].c == 0 && p[i].s.empty())) continue;
      rest();
      const double b0 = std::max(A, p[i].b), b1 = std::min(B, p[i + 1].b);
      const int n = std::clamp((int)((b1 - b0) * fS->view().ppb / 3), 2, 600);
      for (int q = 1; q < n; ++q) { const double b = b0 + (b1 - b0) * q / n; path.lineTo(xOf(o + b), Y(song::ptsAt(p, b, 0))); }
    }
    rest();
    path.lineTo(xb, Y(song::ptsAt(p, B, p.back().v)));
    lines.push_back({std::move(path), col, hot});
  };
  if (!k.env.empty()) {
    for (const char* key : kEnvKeys) {
      auto e = k.env.find(key);
      if (e != k.env.end() && !e->second.empty() && !k.envOff.count(key)) add(e->second, k.start, colour(t.id, key), key);
    }
  }
  for (const Fold& f : fFold) add(*f.p, 0, f.col, f.key);
  if (lines.empty()) return;
  c->save();
  c->clipRect(body.makeInset(1, 0));
  for (const Drawn& l : lines) if (!l.hot) hairPath(c, l.path, pick ? withAlpha(l.col, 0.28f) : l.col);
  for (const Drawn& l : lines) if (l.hot) hairPath(c, l.path, mix(l.col, 0xffffffff, 0.7f), 2);  // two device pixels, lighter, no glow
  c->restore();
}

// writing on a lit name bar or handle in a line's own colour
static SkColor onBar(SkColor col) { return flatLook() ? inkOn(col) : 0xff14151a; }

void LaneHand::draw(SkCanvas* c, const Ctx& x, int ti, int li, float y, float h, double b0, double b1) {
  const Theme& th = x.th;
  song::Song* S = fS->song();
  const song::Track& t = S->tracks[ti];
  const song::Lane& L = t.lanes[li];
  const SkRect clipR = c->getLocalClipBounds();
  const bool P = L.param;
  c->drawRect(SkRect::MakeLTRB(clipR.left(), y, clipR.right(), y + h), fillP(withAlpha(th.flat ? th.well : th.chrome, 0.55f)));  // flat: a well in its track
  const SkColor on = colour(t.id, L.key), col = L.off ? th.dis : on;
  const float r = dotR(), a = h > 18 && dotA() >= 0.5f ? 1 : 0;  // the dots are there or not: a faint one looks like a glow on the line
  auto Y = [&](double v) { return yOf(v, y, h, P); };
  // the line, a light fill under it, the dots and the bend diamonds of one list of dots
  drawTrim(c, x, ti, li, y, h);  // behind the line
  auto line = [&](const std::vector<Pt>& p, double o, double lo, double hi, SkColor k, const std::vector<int>* sel, bool diamonds) {
    if (p.empty()) return;
    const double A = std::max(lo, b0 - 1), B = std::min(hi, b1 + 1);
    if (B <= A) return;
    auto lower = [&](double b) { return size_t(std::lower_bound(p.begin(), p.end(), b, [](const Pt& q, double z) { return q.b < z; }) - p.begin()); };
    size_t i = lower(A - o);
    if (i) --i;
    SkPath path;
    path.moveTo(xOf(A), Y(song::ptsAt(p, A - o, p[0].v)));
    if (o + p[0].b > A) path.lineTo(xOf(std::min(B, o + p[0].b)), Y(p[0].v));
    float lastX = -1e9f;
    for (; i + 1 < p.size(); ++i) {
      const double sa = o + p[i].b, sb = o + p[i + 1].b;
      if (sa > B) break;
      const float xa = xOf(sa), xb = xOf(sb);
      auto to = [&](double b, double v) { if (b > A && b < B) path.lineTo(xOf(b), Y(v)); };
      if (p[i].s.empty() && p[i].c == 0) {
        if (xb - lastX < 0.4f && i + 2 < p.size()) continue;  // many dots on one pixel column: one is enough
        to(sa, p[i].v);
        to(sb, p[i + 1].v);
        lastX = xb;
        continue;
      }
      if (p[i].s == "h" || p[i].s == "st" || p[i].s == "pu") { for (const Pt& q : song::bake({p[i], p[i + 1]})) to(o + q.b, q.v); continue; }
      const int n = std::clamp((int)((std::min(xb, xOf(B)) - std::max(xa, xOf(A))) / 2), 2, 2000);
      const double t0 = std::max(0.0, (A - sa) / (sb - sa)), t1 = std::min(1.0, (B - sa) / (sb - sa));
      for (int k2 = 0; k2 <= n; ++k2) { const double u = t0 + (t1 - t0) * k2 / n; path.lineTo(xOf(sa + (sb - sa) * u), Y(p[i].v + (p[i + 1].v - p[i].v) * song::segF(u, p[i]))); }
    }
    path.lineTo(xOf(B), Y(song::ptsAt(p, B - o, p.back().v)));
    if (!L.off) {
      SkPath f = path;
      f.lineTo(xOf(B), y + h);
      f.lineTo(xOf(A), y + h);
      f.close();
      c->drawPath(f, fillP(withAlpha(k, 0.10f)));
    }
    hairPath(c, path, k);
    const size_t j0 = lower(A - o - 1e-9);
    float px = -1e9f;
    if (a > 0)
      for (size_t j = j0; j < p.size() && o + p[j].b <= B + 1e-9; ++j) {
        if (p[j].edge) continue;
        const float q = xOf(o + p[j].b);
        if (q - px < 0.5f && j + 1 < p.size()) continue;
        px = q;
        c->drawCircle(q, Y(p[j].v), r, fillP(k));
      }
    if (sel)
      for (int j : *sel) {
        if (j >= (int)p.size() || o + p[j].b < A - 1e-9 || o + p[j].b > B + 1e-9) continue;
        SkPaint ring = lineP(0xffffffff, 1.5f);
        ring.setAntiAlias(true);
        c->drawCircle(xOf(o + p[j].b), Y(p[j].v), r, fillP(k));
        c->drawCircle(xOf(o + p[j].b), Y(p[j].v), r + 2, ring);
      }
    if (diamonds && fS->view().ppb >= 11) {
      const float ha = std::clamp((float(fS->view().ppb) - 10) / 10, 0.f, 1.f), hs = std::min(3.6f, r * 1.15f);
      for (size_t j = j0 ? j0 - 1 : 0; j + 1 < p.size() && o + p[j].b <= B; ++j) {
        const Pt &q = p[j], &z = p[j + 1];
        if ((z.b - q.b) * fS->view().ppb < (P ? 44 : 30)) continue;
        if (P && !(sel && (std::find(sel->begin(), sel->end(), (int)j) != sel->end() || std::find(sel->begin(), sel->end(), (int)j + 1) != sel->end()))) continue;
        const float mx = xOf(o + (q.b + z.b) / 2), my = Y(q.v + (z.v - q.v) * song::segF(0.5, q));
        SkPath d;
        d.moveTo(mx, my - hs);
        d.lineTo(mx + hs, my);
        d.lineTo(mx, my + hs);
        d.lineTo(mx - hs, my);
        d.close();
        c->drawPath(d, fillP(withAlpha(q.c != 0 ? k : th.flat ? th.well : 0xff0a0b0f, ha)));
        SkPaint o1 = lineP(withAlpha(k, ha), 1);
        o1.setAntiAlias(true);
        c->drawPath(d, o1);
      }
    }
  };
  auto dashed = [&](float x0, float x1, float vy) {
    SkPaint d = lineP(withAlpha(col, 0.35f));
    const SkScalar iv[] = {3, 3};
    d.setPathEffect(SkDashPathEffect::Make(iv, 0));
    c->drawLine(x0, vy, x1, vy, d);
  };
  std::vector<int> sel;
  if (fSelLine.ok() && fSelLine.track == t.id && fSelLine.key == L.key) sel = dots();
  if (L.liveOnly) {  // Live automation: a line of its own in each part
    const auto it = S->pauto.find(L.key.substr(2));
    for (const song::Section& s : S->sections) {
      if (s.start + s.len < b0 || s.start > b1) continue;
      const SkRect r2 = SkRect::MakeLTRB(xOf(s.start), y + 1, xOf(s.start + s.len), y + h - 1);
      c->drawRect(r2, fillP(withAlpha(s.color, 0.10f)));
      c->drawRect(SkRect::MakeXYWH(r2.left(), r2.top(), 1, r2.height()), fillP(withAlpha(s.color, 0.6f)));
      std::vector<Pt> own;
      std::vector<int> mine;
      if (it != S->pauto.end())
        for (size_t i = 0; i < it->second.size(); ++i)
          if (const Pt& q = it->second[i]; q.b >= s.start - 1e-6 && q.b < s.start + s.len - 1e-6) {
            if (std::find(sel.begin(), sel.end(), (int)i) != sel.end()) mine.push_back((int)own.size());
            own.push_back(q);
          }
      if (own.empty()) dashed(std::max(r2.left(), clipR.left()), std::min(r2.right(), clipR.right()), Y(fS->laneRest(L)));
      else {
        c->save();
        c->clipRect(SkRect::MakeLTRB(r2.left() - 4, y, r2.right() + 4, y + h));
        line(own, 0, s.start, s.start + s.len, col, mine.empty() ? nullptr : &mine, !sel.empty());
        c->restore();
      }
      if (h >= 26 && r2.width() > 90) textAt(c, x, own.empty() ? "Draw here, for Live" : "Live only", own.empty() ? std::max(r2.left(), clipR.left()) + 6 : r2.right() - 48, y + h - 6, 9.5f, th.mut);
    }
    if (S->sections.empty()) textAt(c, x, "This song has no parts yet: name one in the ruler", xOf(std::max(b0, 0.0)) + 8, y + h / 2 + 4, 10, th.mut);
  } else if (P) {
    auto it = S->pauto.find(L.key.substr(2));
    if (it != S->pauto.end() && !it->second.empty()) {
      const bool rnd = song::anyRandom(it->second);
      if (rnd) randomBars(c, it->second, 0, b0 - 1, b1 + 1, col, y, h, true);
      // held dots show where they were drawn, else random ones where this pass has put them
      line(rnd && fG == G::None ? shown(it->second, L.key) : it->second, 0, 0, 1e12, col, sel.empty() ? nullptr : &sel, !sel.empty());
    }
    else {  // no dots yet: a dashed line at the knob's own value
      // the line begins where the song does, and leaves room for the words when it would run through them
      const float a = std::max(0.f, xOf(0)), at = Y(fS->laneRest(L)), fs = std::clamp(h * 0.62f, 8.f, 10.f), tx = a + 8, tw = textW(x, "Draw here", fs), base = y + h / 2 + fs * 0.36f;
      const bool cross = at > base - fs && at < base + fs * 0.35f;
      if (cross) dashed(a, tx - 3, at);
      dashed(cross ? tx + tw + 5 : a, fT->bounds().width(), at);
      textAt(c, x, "Draw here", tx, base, fs, th.mut);
    }
  } else {
    auto lane = t.envP.find(L.key);
    const bool any = lane != t.envP.end();
    for (const song::Clip& k : t.clips) {
      if (k.start + k.len < b0 || k.start > b1) continue;
      const SkRect cr = SkRect::MakeLTRB(xOf(k.start), y + 1, xOf(k.start + k.len), y + h - 1);
      c->drawRect(cr, fillP(withAlpha(t.color, 0.08f)));
      if (!any) dashed(std::max(cr.left(), clipR.left()), std::min(cr.right(), clipR.right()), Y(song::envRest(L.key)));
    }
    if (any)
      for (const song::EnvPiece& p : lane->second) {
        if (p.ae < b0 || p.as > b1) continue;
        const song::Clip& k = t.clips[p.clip];
        const bool off = L.off || k.envOff.count(L.key), es = fEnv.count({t.id, L.key, k.id, p.layer}) > 0;
        const SkColor pc = off ? th.dis : on;
        const float xl = xOf(p.as), xr = xOf(p.ae), vl = std::max(xl, clipR.left() - 4), vr = std::min(xr, clipR.right() + 4);
        c->save();
        c->clipRect(SkRect::MakeLTRB(vl - 5, y, vr + 5, y + h));
        std::vector<int> ps;  // the selected dots of this layer, as places in the piece
        if (!sel.empty() && fSelLine.clip == k.id && fSelLine.layer == p.layer)
          if (const std::vector<Pt>* all = points(fSelLine))
            for (int i : sel) for (size_t j = 0; j < p.pts.size(); ++j) if (!p.pts[j].edge && p.pts[j].b == (*all)[i].b && p.pts[j].v == (*all)[i].v) { ps.push_back((int)j); break; }
        randomBars(c, p.pts, k.start, std::max(p.as, b0 - 1), std::min(p.ae, b1 + 1), pc, y, h, false);
        line(p.pts, k.start, p.as, p.ae, pc, ps.empty() ? nullptr : &ps, !off);
        c->restore();
        // the block: a name bar to hold it by, a hairline around it; a selected one has a tab at each end
        c->drawRect(SkRect::MakeLTRB(vl, y + 1, vr, y + 1 + kBar), fillP(withAlpha(pc, es ? 0.8f : 0.25f)));
        c->drawRect(SkRect::MakeLTRB(vl, y + kBar, vr, y + kBar + 1), fillP(pc));
        c->drawRect(SkRect::MakeLTRB(xl + 0.5f, y + 0.5f, std::max(xl + 1.5f, xr - 0.5f), y + h - 0.5f), lineP(withAlpha(pc, es ? 1.f : 0.5f)));
        const bool tabs = es && p.whole && xr - xl > 22;
        if (tabs)
          for (float tx : {xl, xr - kTab}) {
            c->drawRect(SkRect::MakeXYWH(tx, y, kTab, kBar + 1), fillP(mix(pc, 0xffffffff, 0.4f)));
            for (float g : {2.f, kTab - 3}) c->drawRect(SkRect::MakeXYWH(tx + g, y + 3, 1, kBar - 5), fillP(0xb0141519));
          }
        if (xr - xl > 30) {
          c->save();
          c->clipRect(SkRect::MakeLTRB(vl, y, std::max(vl, xr - 24), y + kBar + 1));
          textAt(c, x, envName(L.key), xl + (tabs ? kTab + 3 : 4), y + 9, 8, es ? onBar(pc) : withAlpha(0xffffffff, 0.85f));
          c->restore();
        }
        if (xr - xl >= 60) {  // opens the Automation editor
          SkPath g;
          const float ix = xr - 22;
          g.moveTo(ix, y + 8);
          g.lineTo(ix + 3, y + 3.5f);
          g.lineTo(ix + 6, y + 6.5f);
          g.lineTo(ix + 9, y + 2.5f);
          SkPaint gp = lineP(es ? onBar(pc) : withAlpha(0xffffffff, 0.9f), 1.2f);
          gp.setAntiAlias(true);
          c->drawPath(g, gp);
        }
      }
  }
  // the trim handle of the line under the pointer
  const Line& hl = fG == G::Trim ? fLine : fHover;
  if (hl.ok() && hl.track == t.id && hl.key == L.key && (fG == G::None || fG == G::Trim)) {
    const SkRect hr = handleRect(hl, place(ti, li));
    if (!hr.isEmpty()) {
      const bool held = fG == G::Trim;
      SkRect q = hr;
      if (held) q.offset(0, std::clamp(fPN.y() - fP0.y(), y + 1 - hr.top(), y + h - 1 - hr.bottom()));
      c->drawRRect(SkRRect::MakeRectXY(q, ctlCorner(4), ctlCorner(4)), fillP(held ? col : mix(col, th.chrome, 0.25f)));
      SkPaint o = lineP(col, 1.2f);
      o.setAntiAlias(true);
      c->drawRRect(SkRRect::MakeRectXY(q, ctlCorner(4), ctlCorner(4)), o);
      SkPaint g = lineP(held ? onBar(col) : col, 1.3f);
      g.setAntiAlias(true);
      for (int s : {-1, 1}) {
        c->drawLine(q.centerX() - 2.2f, q.centerY() + s * 2.5f, q.centerX(), q.centerY() + s * 4.8f, g);
        c->drawLine(q.centerX(), q.centerY() + s * 4.8f, q.centerX() + 2.2f, q.centerY() + s * 2.5f, g);
      }
      if (held && !fTip.empty()) {
        const float tw = textW(x, fTip, 10) + 8, lx = q.left() - tw - 4 > 0 ? q.left() - tw - 4 : q.right() + 4;
        c->drawRect(SkRect::MakeXYWH(lx, q.centerY() - 7, tw, 14), fillP(th.flat ? th.tip : 0xeb0e0f14));
        textAt(c, x, fTip, lx + 4, q.centerY() + 3.5f, 10, th.flat ? th.tipInk : 0xffffffff);
      }
    }
  }
  c->drawLine(clipR.left(), std::floor(y + h) - 0.5f, clipR.right(), std::floor(y + h) - 0.5f, lineP(withAlpha(th.line, 0.5f)));
}

void LaneHand::drawOver(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  if (!fBox.isEmpty()) {
    RangeBox::pickBox(c, x, fBox);
    if (fBox.width() >= 60 && fBox.height() >= 14) textAt(c, x, fBoxEnv ? "Envelopes" : "Dots", fBox.left() + 5, fBox.top() + 12, 10, th.ink);
  }
  drawTip(c, x);
  if (fG != G::Env || fLand.r.isEmpty() || !fS->song()) return;
  // the envelope in the hand, drawn where it would land
  const SkRect r = fLand.r;
  const int ti = fLand.track;
  if (ti < 0 || ti >= (int)fS->song()->tracks.size()) return;
  const SkColor col = colour(fS->song()->tracks[ti].id, fHeld.key);
  c->save();
  c->clipRect(r.makeOutset(2, 2));
  c->drawRect(r, fillP(withAlpha(th.chrome, 0.8f)));
  c->drawRect(r, fillP(withAlpha(col, 0.16f)));
  SkPath path;
  const double hb = fHs, o = fHeldL.win ? fHs - fHeldL.s : fHs, rest = song::envRest(fHeld.key);
  const int n = std::clamp((int)(r.width() / 2), 2, 800);
  for (int i = 0; i <= n; ++i) {
    const double b = hb - o + (fHe - fHs) * i / n;
    const float px = r.left() + r.width() * i / n, py = yOf(song::ptsAt(fHeldL.pts, b, rest), r.top(), r.height(), false);
    i ? path.lineTo(px, py) : path.moveTo(px, py);
  }
  hairPath(c, path, col);
  c->drawRect(SkRect::MakeLTRB(r.left(), r.top() + 1, r.right(), r.top() + 1 + kBar), fillP(withAlpha(col, 0.8f)));
  textAt(c, x, envName(fHeld.key), r.left() + 4, r.top() + 9, 8, onBar(col));
  SkPaint d = lineP(col, 1.2f);
  const SkScalar iv[] = {4, 3};
  d.setPathEffect(SkDashPathEffect::Make(iv, 0));
  c->drawRect(r.makeInset(0.5f, 0.5f), d);
  c->restore();
}

}  // namespace fn::ui
