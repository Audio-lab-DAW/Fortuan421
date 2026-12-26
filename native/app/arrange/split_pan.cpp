#include "arrange/split_pan.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "mixer/mixer.h"

namespace fn::ui {

std::string panNumber(double pan) {
  const int v = (int)std::lround(pan * 50);
  return v == 0 ? "C" : (v < 0 ? "L" : "R") + std::to_string(std::abs(v));
}

float SplitPan::spot(const SkRect& b, double at) { return b.centerX() + (float)std::clamp(at, -1.0, 1.0) * (b.width() / 2 - 4); }

SplitPan::Part SplitPan::partAt(const SkRect& b, SkPoint p, Sides s, uint32_t mods) {
  if (mods & kAlt) return Both;
  const float l = spot(b, s.l), r = spot(b, s.r), dl = std::fabs(p.x() - l), dr = std::fabs(p.x() - r), gap = std::fabs(r - l);
  const float reach = std::clamp(gap / 3, 3.f, 7.f);  // inside, each bracket is taken this far from its line
  const bool between = p.x() > std::min(l, r) && p.x() < std::max(l, r);
  if (between && gap >= 9 && dl > reach && dr > reach) return Both;
  if (std::fabs(dl - dr) > .5f) return dl < dr ? Left : Right;
  return p.x() < (l + r) / 2 || s.l + s.r > 1.9 ? Left : Right;  // both on one spot: the side of it that was pressed
}

void SplitPan::draw(SkCanvas* c, const Ctx& x, const SkRect& b, Sides s, Part held, bool number) {
  const Theme& th = x.th;
  const float l = spot(b, s.l), r = spot(b, s.r), cy = b.centerY(), top = b.top() + 2.5f, bot = b.bottom() - 2.5f;
  const bool turned = s.l > s.r + 1e-3;
  const SkColor band = turned ? th.warn : th.accent, line = pageC(0xfff4f5f7);
  c->drawRect(SkRect::MakeXYWH(b.centerX() - .5f, b.top() + 3, 1, b.height() - 6), fillP(withAlpha(line, .28f)));
  const float t = std::min(2.f, b.height() / 6);
  c->drawRect(SkRect::MakeLTRB(std::min(l, r), cy - t, std::max(l, r), cy + t), fillP(withAlpha(band, held == Both ? 1 : th.flat ? .85f : .6f)));
  auto bracket = [&](float at, float dir, bool on) {
    const SkPaint p = fillP(on ? band : line);
    c->drawRect(SkRect::MakeXYWH(at - .75f, top, 1.5f, bot - top), p);
    const float a = std::min(at, at + dir * 4), e = std::max(at, at + dir * 4);
    c->drawRect(SkRect::MakeLTRB(a, top, e, top + 1.5f), p);
    c->drawRect(SkRect::MakeLTRB(a, bot - 1.5f, e, bot), p);
  };
  bracket(l, 1, held == Left);
  bracket(r, -1, held == Right);
  if (!number || held == None) return;
  const double v = held == Left ? s.l : held == Right ? s.r : (s.l + s.r) / 2;
  const std::string n = panNumber(v);
  const float w = textW(x, n, 9, true), at = spot(b, v), nx = at < b.centerX() ? b.right() - 3 - w : b.left() + 3;
  c->drawRect(SkRect::MakeLTRB(nx - 2, b.top() + 1, nx + w + 2, b.bottom() - 1), fillP(withAlpha(th.flat ? th.well : pageC(0xff0b0c0e), .85f)));  // over the band
  textAt(c, x, n, nx, cy + 3.2f, 9, line, true);
}

SplitPan::Sides SplitPan::of(const ArrangeScreen& A, int track) {
  const song::Song* S = A.song();
  return S && track >= 0 && track < (int)S->tracks.size() ? A.sidesNow(S->tracks[(size_t)track]) : Sides{};
}

void SplitPan::down(ArrangeScreen* A, int track, const SkRect& box, SkPoint p, const PointerEvent& e) {
  song::Song* S = A->song();
  const song::Track& t = S->tracks[(size_t)track];
  const Sides s = A->sidesNow(t);
  const Part part = partAt(box, p, s, e.mods);
  if (e.clicks >= 2) {  // back to where it starts
    std::vector<song::Song::SplitAt> to;
    std::vector<int> all = e.mods & kPrimary ? std::vector<int>{} : A->severalTracks(track);  // of several selected ones: all of them
    if (all.empty()) all = {track};
    for (int i : all) {
      const song::Track& q = S->tracks[(size_t)i];
      if (q.bus || (!q.split && part != Both)) continue;
      song::Song::SplitAt a{i, q.split, q.panL, q.panR, q.pan};
      if (part != Right && q.split) a.l = -1;
      if (part != Left && q.split) a.r = 1;
      if (part == Both && !S->panRuled(i)) a.pan = 0;
      to.push_back(a);
    }
    A->setSplit(to, part == Both ? "Reset pan" : part == Left ? "Reset pan left" : "Reset pan right");
    return;
  }
  fA = A;
  fTrack = track;
  fId = t.id;
  fPart = part;
  fMoving = false;
  fX = p.x();
  fUnit = std::max(50.f, box.width() / 2 - 4);
  fV = fV0 = part == Left ? s.l : part == Right ? s.r : A->panNow(t);
  fAlone = e.mods & kPrimary;
}

void SplitPan::put(int phase) {
  double v = std::clamp(fV, -1.0, 1.0);
  if (std::fabs(v) < .012) v = 0;
  if (phase == 0) fA->withStart(fAlone ? -1 : fTrack, fPart == Both ? "pan" : fPart == Left ? "panl" : "panr", (fV0 + 1) / 2);
  else fA->withMove((v + 1) / 2);  // before the touch that ends the undo step
  if (fPart == Both) fA->touchParam(fTrack, "pan", (v + 1) / 2, phase);
  else fA->moveSide(fTrack, fPart == Right, v, phase);
  if (phase == 0) fA->withMove((v + 1) / 2);
  if (phase == 2) fA->withEnd();
}

bool SplitPan::drag(const PointerEvent& e, SkPoint p) {
  if (fPart == None) return false;
  if (e.kind != PointerEvent::Move && e.kind != PointerEvent::Up) return true;
  const song::Song* S = fA->song();
  if (!S || S->trackIndex(fId) != fTrack) { fPart = None; return true; }  // the track went meanwhile
  if (p.x() != fX) {
    fV = std::clamp(fV + (p.x() - fX) / fUnit * ((e.mods & kShift) ? .1 : 1.), -1.1, 1.1);
    fX = p.x();
    if (!std::exchange(fMoving, true)) put(0);
    else if (e.kind == PointerEvent::Move) put(1);
  }
  if (e.kind == PointerEvent::Up) {
    if (fMoving) put(2);
    fPart = None;
  }
  return true;
}

// ---- ArrangeScreen: a pan's right-click menu, and a side's place in the song and in the sound

SplitPan::Sides ArrangeScreen::sidesNow(const song::Track& t) const {
  const double p = panNow(t);
  return {song::panSide(autoNow(t, song::Knob::Pan, "panl", t.panL), p), song::panSide(autoNow(t, song::Knob::Pan, "panr", t.panR), p)};
}

void ArrangeScreen::moveSide(int ti, bool right, double at, int phase) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || !fSong->tracks[ti].split) return;
  const song::Track& t = fSong->tracks[ti];
  const std::string pid = "t:" + t.id + ":";
  if (phase == 0 && t.pan != 0 && !knobOwned(pid + "pan") && !fSong->panRuled(ti)) {
    // both were moved by the pan: their places become their own, so that each reaches both ends again
    const SplitPan::Sides s = sidesNow(t);
    const bool lanes = knobOwned(pid + "panl") || knobOwned(pid + "panr");  // a lane's dots stay as they were drawn
    if (!lanes) { fSong->setSplit({{ti, true, s.l, s.r, 0}}, "Pan", true); sendPan(ti); }
  }
  const song::Track& n = fSong->tracks[ti];
  const double v = song::sideBack(at, panNow(n), right ? n.panR : n.panL);
  touchParam(ti, right ? "panr" : "panl", (v + 1) / 2, phase);
}

void ArrangeScreen::sendPan(int ti) {
  const fm::Value T = fSong->value().get("tracks");
  const song::Track& t = fSong->tracks[ti];
  for (auto [k, v] : {std::pair{"pan", t.pan}, {"panl", t.panL}, {"panr", t.panR}})
    if (const song::Knob q = song::findKnob(T, "t:" + t.id + ":" + k)) sendKnob(q, (v + 1) / 2);
}

bool ArrangeScreen::setSplit(const std::vector<song::Song::SplitAt>& to, const char* label) {
  if (!fSong) return false;
  std::vector<double> was;
  for (const auto& a : to) was.push_back(a.track >= 0 && a.track < (int)fSong->tracks.size() ? fSong->tracks[(size_t)a.track].panMid() : 0);
  if (!fSong->setSplit(to, label)) return false;
  for (size_t i = 0; i < to.size(); ++i) {  // a sound in the Stage's room goes along
    const int t = to[i].track;
    if (t < 0 || t >= (int)fSong->tracks.size() || std::fabs(fSong->tracks[(size_t)t].panMid() - was[i]) < 1e-3) continue;
    fMixer->alongBegin(t);
    fMixer->along(t, -9, fSong->tracks[(size_t)t].panMid(), 2);
  }
  edited(true);
  autoChanged();
  if (onMix) onMix();
  return true;
}

void ArrangeScreen::moveWidth(int ti, double mid, double w, int phase) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || fSong->tracks[(size_t)ti].bus) return;
  const song::Track& t = fSong->tracks[(size_t)ti];
  const bool ruled = fSong->panRuled(ti), was = t.split;
  if (ruled) mid = 0;  // the pan goes on moving, and carries both sides
  const double most = 1 - std::fabs(mid);
  w = std::clamp(w, 0.0, most);
  const bool plain = phase == 2 && w > most - .005;
  song::Song::SplitAt a{ti, !plain, mid - w, mid + w, ruled ? t.pan : plain ? mid : 0};
  if (plain) { a.l = -1; a.r = 1; }
  if (!fSong->setSplit({a}, "Stereo width", true)) return;
  if (phase == 2) fSong->endLive();
  if (was == a.on && phase != 2) sendPan(ti);
  else edited(true);
  if (phase == 2) { autoChanged(); if (onMix) onMix(); }
}

std::vector<int> ArrangeScreen::panTracks(int ti) const {
  std::vector<int> v = severalTracks(ti);
  if (v.empty() && fSong && ti >= 0 && ti < (int)fSong->tracks.size()) v = {ti};
  v.erase(std::remove_if(v.begin(), v.end(), [&](int i) { return fSong->tracks[(size_t)i].bus; }), v.end());
  return v;
}

bool ArrangeScreen::splitPan(int ti, bool on) {
  std::vector<song::Song::SplitAt> to;
  for (int i : panTracks(ti)) if (fSong->tracks[(size_t)i].split != on) to.push_back(fSong->splitTurned(i, on));
  return setSplit(to, on ? "Split stereo pan" : "Stereo pan");
}

std::vector<MenuItem> ArrangeScreen::panItems(int ti) {
  const std::vector<int> all = panTracks(ti);
  if (all.empty()) return {};
  const song::Track& t = fSong->tracks[(size_t)ti];
  const bool split = t.split;
  std::vector<std::string> ids;
  for (int i : all) ids.push_back(fSong->tracks[(size_t)i].id);
  // the menu can stay open for a while: the tracks are looked up again when an entry runs
  auto each = [this, ids](const char* label, std::function<void(song::Song::SplitAt&, bool ruled)> f) {
    std::vector<song::Song::SplitAt> to;
    for (const std::string& id : ids) {
      const int i = fSong ? fSong->trackIndex(id) : -1;
      if (i < 0) continue;
      const song::Track& q = fSong->tracks[(size_t)i];
      song::Song::SplitAt a{i, q.split, q.panL, q.panR, q.pan};
      f(a, fSong->panRuled(i));
      to.push_back(a);
    }
    setSplit(to, label);
  };
  std::vector<MenuItem> v;
  MenuItem h;
  h.label = all.size() > 1 ? "Pan \xC2\xB7 " + std::to_string(all.size()) + " tracks" : "Pan \xC2\xB7 " + t.name;
  h.head = true;
  v.push_back(h);
  auto mode = [&](const char* label, const char* sub, bool on) {
    MenuItem m;
    m.label = label;
    m.sub = sub;
    m.check = true;
    m.checked = split == on;
    m.run = [this, id = t.id, on] { if (const int i = fSong ? fSong->trackIndex(id) : -1; i >= 0) splitPan(i, on); };
    v.push_back(m);
  };
  mode("Stereo pan", "One place for the whole sound", false);
  mode("Split stereo pan", "Left and right each in a place", true);
  v.push_back({"-"});
  if (split) v.push_back({"Swap left and right", [each] { each("Swap left and right", [](auto& a, bool) { if (a.on) std::swap(a.l, a.r); }); }});
  if (split) v.push_back({"Both to one place", [each] { each("Pan to one place", [](auto& a, bool) { if (a.on) a.l = a.r = (a.l + a.r) / 2; }); }});
  v.push_back({"Reset pan", [each] { each("Reset pan", [](auto& a, bool ruled) { a.l = -1; a.r = 1; if (!ruled) a.pan = 0; }); }});
  if (all.size() == 1) {
    v.push_back({"-"});
    auto lane = [&](const char* label, const char* key) {
      MenuItem m;
      m.label = label;
      m.check = true;
      const std::string k = "p:t:" + t.id + ":" + key;
      for (const song::Lane& l : t.lanes) m.checked |= l.key == k;
      m.run = [this, id = t.id, k, on = !m.checked] { if (const int i = fSong ? fSong->trackIndex(id) : -1; i >= 0 && fSong->showLane(i, k, on)) edited(false); };
      v.push_back(m);
    };
    lane(split ? "Automation lane: both" : "Automation lane", "pan");
    if (split) { lane("Automation lane: left channel", "panl"); lane("Automation lane: right channel", "panr"); }
  }
  return v;
}

void ArrangeScreen::panMenu(int ti, SkPoint at) {
  if (std::vector<MenuItem> v = panItems(ti); !v.empty() && window()) openMenu(*window(), std::move(v), at);
}

}  // namespace fn::ui
