// Fortuan Native: dragging a track by its header, the way the old app did it. The track (a group with everything in it) moves
// with the hand, the other rows slide out of the way, and the list already has the new order while the button is down.
// Between the tracks of a group means inside it; at a group's lower end moving right goes in, moving left goes out.
// Letting go makes one undo step. The rows' offsets are only drawn: the song and the hit tests know the real places.
#include <algorithm>
#include <cmath>
#include <utility>

#include "arrange/arrange.h"
#include "arrange/audio_bar.h"
#include "arrange/warp_bar.h"
#include "core/ui/anim.h"

namespace fn::ui {

namespace {
constexpr double kGlide = 0.2;   // seconds a row takes to its new place
constexpr double kLanes = 0.18;  // the same when automation lanes open or close
inline float eased(double k) { return 1 - float(std::pow(1 - std::clamp(k, 0.0, 1.0), 3)); }
constexpr float kIndent = 14;    // points a group moves its tracks in
}  // namespace

void ArrHeaders::dragStart(SkPoint) {
  const song::Song* S = fS->fSong.get();
  const int i = fDragTrack;
  fMoved = true;
  fStep = false;
  fDragId = S->tracks[i].id;
  fSelId0 = fS->selTrack >= 0 && fS->selTrack < (int)S->tracks.size() ? S->tracks[fS->selTrack].id : "";
  fOrder0.clear();
  for (const song::Track& t : S->tracks) fOrder0.push_back({t.id, t.grp});
  int e = i + 1;
  while (e < (int)S->tracks.size() && S->tracks[e].depth > S->tracks[i].depth) ++e;
  fS->heldRow = i;
  fS->heldRows = e - i;
  fDepth0 = S->tracks[i].depth;
  fGrab = fP0.y() + fS->fV.y0 - fS->fRowY[i];
  endSlide();
  fEdgeHover = 0;
}

// the slot nearest to the top of the rows in the hand, and the group it is in
ArrHeaders::Plan ArrHeaders::plan(float top, float dx) const {
  const song::Song* S = fS->fSong.get();
  const auto& T = S->tracks;
  std::vector<int> rest;
  for (int i = 0; i < (int)T.size(); ++i) if (!fS->isHeld(i)) rest.push_back(i);
  auto up = [&](int i) { return T[i].grp.empty() ? -1 : S->trackIndex(T[i].grp); };
  const bool ret = T[fS->heldRow].kind == "return";  // a return stays outside the groups
  Plan best{(int)T.size(), ""};
  float y = fS->fRowY[0], bestD = 1e9f;
  for (size_t j = 0; j <= rest.size(); ++j) {
    const int b = j < rest.size() ? rest[j] : -1;
    if (b >= 0 && T[b].hidden) continue;
    int most = 0, chain = -1;  // how deep this slot can be, and the innermost group it can be in
    if (j > 0) {
      int a = rest[j - 1];
      while (T[a].hidden && up(a) >= 0) a = up(a);  // the folded group it is in
      const bool open = T[a].group && !T[a].fold;
      most = T[a].depth + (open ? 1 : 0);
      chain = open ? a : up(a);
    }
    const int least = b >= 0 ? T[b].depth : 0;
    const int d = ret ? 0 : std::clamp(int(std::lround(fDepth0 + dx / (kIndent * 1.6f))), std::min(least, most), most);
    if (!(ret && least > 0) && std::fabs(y - top) < bestD) {
      bestD = std::fabs(y - top);
      int g = d > 0 ? chain : -1;
      while (g >= 0 && T[g].depth != d - 1) g = up(g);
      best = {b >= 0 ? b : (int)T.size(), g >= 0 ? T[g].id : ""};
    }
    if (b >= 0) y += fS->fRowY[b + 1] - fS->fRowY[b];
  }
  return best;
}

void ArrHeaders::dragTo(SkPoint p) {
  song::Song* S = fS->fSong.get();
  fDragP = p;
  const float top = p.y() + fS->fV.y0 - fGrab;
  const Plan to = plan(top, p.x() - fP0.x());
  const int from = fS->heldRow;
  if (S->tracks[from].grp != to.group || (to.at != from && to.at != from + fS->heldRows)) {
    std::unordered_map<std::string, float> was;
    for (size_t i = 0; i < S->tracks.size(); ++i) was[S->tracks[i].id] = fS->fRowY[i] + fS->shiftOf((int)i);
    if (S->moveTrack(from, to.at, to.group, true)) {
      fStep = true;
      fS->updateRows();
      fDragTrack = fS->heldRow = S->trackIndex(fDragId);
      fS->selTrack = fDragTrack;
      fGlide.clear();
      for (size_t i = 0; i < S->tracks.size(); ++i) {
        const float d = was[S->tracks[i].id] - fS->fRowY[i];
        if (!fS->isHeld((int)i) && !S->tracks[i].hidden && std::fabs(d) > 0.5f && !Tween::instant) fGlide[S->tracks[i].id] = {d, -1};
      }
    }
  }
  fPin = top - fS->fRowY[fS->heldRow];
  place(now());
  animate();
}

bool ArrHeaders::place(double t) {
  const song::Song* S = fS->fSong.get();
  const bool held = dragging();
  // a move starts with the first frame that shows it: the clock of the last frame can be seconds old
  if (t >= 0) {
    for (auto& [id, g] : fGlide) if (g.t0 < 0) g.t0 = t;
    for (auto& [id, r] : fTurn) if (r.t0 < 0) r.t0 = t;
    std::erase_if(fGlide, [&](const auto& g) { return t - g.second.t0 >= fGlideS; });
  }
  const bool turned = !fTurn.empty();
  if (!S || (!held && fGlide.empty())) {
    if (fS->rowShift.empty() && fS->heldRow < 0 && !fS->laneSlide && !turned) return false;
    fGlide.clear();
  }
  auto left = [&](const Glide& g) { return g.from * (1 - (g.t0 < 0 ? 0 : eased((t - g.t0) / fGlideS))); };
  fS->rowShift.assign(S ? S->tracks.size() : 0, 0);
  for (size_t i = 0; S && i < S->tracks.size(); ++i) {
    if (held && fS->isHeld((int)i)) { fS->rowShift[i] = fPin; continue; }
    if (auto g = fGlide.find(S->tracks[i].id); g != fGlide.end()) fS->rowShift[i] = left(g->second);
  }
  { auto g = fGlide.find(""); fS->masterShift = g != fGlide.end() ? left(g->second) : 0; }
  float top = held || fS->heldRow >= 0 ? -1e9f : fSlideTop;
  if (!held && fGlide.empty()) {
    endSlide();
    fS->heldRow = -1;
    fS->heldRows = 0;
  }
  if (t >= 0) std::erase_if(fTurn, [&](const auto& r) { return t - r.second.t0 >= kLanes; });
  placeMeters();
  top = std::max(0.f, top - fS->fV.y0);
  const SkRect a = area();
  if (top < a.bottom()) {
    invalidate(SkRect::MakeLTRB(a.left(), top, a.right(), a.bottom()));
    if (const SkRect l = fS->fTimeline->area(); top < l.bottom()) fS->fTimeline->invalidate(SkRect::MakeLTRB(l.left(), top, l.right(), l.bottom()));
  }
  return !fGlide.empty() || !fTurn.empty();
}

void ArrHeaders::endSlide() {
  fGlide.clear();
  fS->rowShift.clear();
  fS->masterShift = 0;
  fS->laneSlide = fSlideNew = false;
  fS->lanesLeaving.clear();
}

float ArrHeaders::laneArrow(int t) const {
  const song::Track& k = fS->fSong->tracks[t];
  auto r = fTurn.find(k.id);
  if (r == fTurn.end()) return k.lanes.empty() ? 0.f : 1.f;
  const Turn& u = r->second;
  return u.from + (u.to - u.from) * (u.t0 < 0 ? 0 : eased((now() - u.t0) / kLanes));
}

// Called after every new layout of the rows. When the only thing that changed is that lanes appeared under a track or went
// from its end (its button, Lanes for all tracks, undo), what is below slides off them or over them.
void ArrHeaders::rowsLaid(const std::vector<float>& was) {
  const song::Song* S = fS->fSong.get();
  const size_t n = S ? S->tracks.size() : 0;
  bool same = n > 0 && fWas.size() == n && was.size() == n + 1 && !Tween::instant && !dragging() && fS->heldRow < 0, any = false;
  float top = 0;
  auto starts = [](const std::vector<song::Lane>& a, const std::vector<song::Lane>& b) {  // the shorter list is the start of the other
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) if (a[i].key != b[i].key) return false;
    return true;
  };
  for (size_t i = 0; same && i < n; ++i) {
    const song::Track& t = S->tracks[i];
    if (fWas[i].id != t.id || fWas[i].h != fS->rowHeight((int)i) || !starts(fWas[i].lanes, t.lanes)) same = false;
    else if (fWas[i].lanes.size() != t.lanes.size() && !t.hidden && !any) { any = true; top = fS->fRowY[i]; }
  }
  // a clip open for editing does not slide: then the lanes are there at once
  auto opened = [&](int row) { return row >= 0 && row < (int)n && std::fabs(was[row] - fS->fRowY[row]) > 0.5f; };
  if (same && any && (opened(fS->pianoRow) || (fS->inClip && opened(fS->inClip->track())) || (fS->fAudioBar && opened(fS->fAudioBar->track())) ||
                      (fS->fWarpBar && opened(fS->fWarpBar->track())))) same = false;
  if (same && any) {
    std::unordered_map<std::string, std::vector<song::Lane>> leave;
    for (size_t i = 0; i < n; ++i) {
      const song::Track& t = S->tracks[i];
      const size_t a = fWas[i].lanes.size(), b = t.lanes.size();
      if (!a != !b) {  // open or closed: the arrow turns from where it is
        const float from = fTurn.count(t.id) ? laneArrow((int)i) : a ? 1.f : 0.f;
        fTurn[t.id] = {from, b ? 1.f : 0.f, -1};
      }
      if (b < a) leave[t.id] = fWas[i].lanes;
      else if (auto l = fS->lanesLeaving.find(t.id); a == b && l != fS->lanesLeaving.end()) leave[t.id] = l->second;  // still on its way
    }
    fGlide.clear();
    for (size_t i = 0; i <= n; ++i) {
      if (i < n && S->tracks[i].hidden) continue;
      if (const float d = was[i] - fS->fRowY[i]; std::fabs(d) > 0.5f) fGlide[i < n ? S->tracks[i].id : ""] = {d, -1};
    }
    fS->laneSlide = fSlideNew = true;
    fS->lanesLeaving = std::move(leave);
    fSlideTop = fSlideTop > -1e8f && fS->rowShift.size() == n ? std::min(fSlideTop, top) : top;
    fSlideY0 = fS->fV.y0;
    fGlideS = kLanes;
    place(-1);
    animate();
  } else if (fS->laneSlide && !(same && !any)) {
    endSlide();
  }
  fWas.resize(n);
  for (size_t i = 0; i < n; ++i) {
    fWas[i].id = S->tracks[i].id;
    fWas[i].h = fS->rowHeight((int)i);
    fWas[i].lanes = S->tracks[i].lanes;
  }
}

void ArrHeaders::viewMoved() {
  if (!std::exchange(fSlideNew, false)) return;
  const float d = fS->fV.y0 - fSlideY0;
  if (std::fabs(d) < 0.5f) return;
  const song::Song* S = fS->fSong.get();
  for (size_t i = 0; i <= S->tracks.size(); ++i) {
    if (i < S->tracks.size() && S->tracks[i].hidden) continue;
    Glide& g = fGlide.try_emplace(i < S->tracks.size() ? S->tracks[i].id : "", Glide{0, -1}).first->second;
    g.from += d;
  }
  fSlideTop = -1e9f;
  place(-1);
}

float ArrHeaders::edgeSpeed(float y) const {
  const float h = bounds().height();
  return y < 24 ? -std::min(18.f, (24 - y) / 3) : y > h - 24 ? std::min(18.f, (y - h + 24) / 3) : 0;
}

bool ArrHeaders::tick(double t) {
  bool scrolls = false;
  const bool swipe = fSwipeTrack >= 0 && std::fabs(fSwipeP.y() - fP0.y()) > 12;  // Mute, Solo or record held and moved on
  if (dragging() || swipe) {  // at the top or the bottom edge the list runs along
    const float v = edgeSpeed(swipe ? fSwipeP.y() : fDragP.y());
    if (v != 0) {
      const float y0 = fS->fV.y0;
      fS->fV.y0 += v * float(std::clamp((t - fScrollT) * 60, 0.25, 3.0));
      fS->viewChanged();
      if (fS->fV.y0 != y0) { swipe ? swipeAt(fSwipeP) : dragTo(fDragP); scrolls = true; }
    }
  }
  fScrollT = t;
  auto& M = fS->fMaking;
  if (!M.id.empty() && M.run.step(t)) {
    M.part = (float)std::clamp(fS->engine().bounceProgress(), 0.0, 1.0);
    signChanged(M.id);
  }
  const bool adds = addStep(t), swells = swellStep(t);
  return place(t) || scrolls || adds || swells || !M.id.empty();
}

void ArrHeaders::dragEnd(bool keep) {
  song::Song* S = fS->fSong.get();
  const int at = fS->heldRow;
  std::string g0;
  bool same = fOrder0.size() == S->tracks.size();
  for (size_t i = 0; i < fOrder0.size(); ++i) {
    if (fOrder0[i].first == fDragId) g0 = fOrder0[i].second;
    if (same && fOrder0[i].first != S->tracks[i].id) same = false;
  }
  const std::string g1 = S->tracks[at].grp, name = S->tracks[at].name;
  fMoved = false;
  fDragTrack = -1;
  if (std::fabs(fPin) > 0.5f && !Tween::instant)
    for (int i = at; i < at + fS->heldRows; ++i) fGlide[S->tracks[i].id] = {fPin, -1};
  if (!keep || (same && g0 == g1)) {  // back where it was: no undo step
    S->endGesture();
    if (fStep) S->undo();
    fGlide.clear();
    fS->heldRow = -1;
    fS->selTrack = std::max(0, S->trackIndex(fSelId0));
    fS->edited(false);
  } else {
    if (g0 != g1) S->clearOutput(at, true);  // it plays through the group it is in now
    S->endGesture();
    fS->edited(true);
    if (fS->onSelTrack) fS->onSelTrack(fS->selTrack);
    if (g0 != g1 && window()) {
      const int a = S->trackIndex(g1), b = S->trackIndex(g0);
      window()->notify(a >= 0 ? name + " moved into " + S->tracks[a].name + ": it plays through that group"
                              : name + " taken out of " + (b >= 0 ? S->tracks[b].name : "the group") + ": it plays straight into the Master", 1);
    }
  }
  place(now());
  animate();
}

void ArrHeaders::fold(int track, bool on) {
  song::Song* S = fS->fSong.get();
  if (track < 0 || track >= (int)S->tracks.size() || S->tracks[track].fold == on) return;
  int end = track + 1;  // the first row under the group: from here on they move, and are drawn over the group's own
  while (end < (int)S->tracks.size() && S->tracks[end].depth > S->tracks[track].depth) ++end;
  std::vector<float> was;
  for (size_t i = 0; i < S->tracks.size(); ++i) was.push_back(fS->fRowY[i] - fS->fV.y0 + fS->shiftOf((int)i));
  if (!S->setFold(track, on)) return;
  fS->edited(false);
  if (Tween::instant) return;
  endSlide();
  for (int i = end; i < (int)S->tracks.size() && i < (int)was.size(); ++i) {
    const float d = was[i] - (fS->fRowY[i] - fS->fV.y0);
    if (!S->tracks[i].hidden && std::fabs(d) > 0.5f) fGlide[S->tracks[i].id] = {d, -1};
  }
  fGlideS = kGlide;
  fSlideTop = -1e9f;
  place(-1);
  animate();
}

bool ArrHeaders::cancelDrag() {
  if (!dragging()) return false;
  dragEnd(false);
  return true;
}

}  // namespace fn::ui
