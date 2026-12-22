// Fortuan Native: dragging a track by its header, the way the old app did it. The track (a group with everything in it) moves
// with the hand, the other rows slide out of the way, and the list already has the new order while the button is down.
// Between the tracks of a group means inside it; at a group's lower end moving right goes in, moving left goes out.
// Letting go makes one undo step. The rows' offsets are only drawn: the song and the hit tests know the real places.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "core/ui/anim.h"

namespace fn::ui {

namespace {
constexpr double kGlide = 0.2;   // seconds a row takes to its new place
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
  fGlide.clear();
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
  float y = 0, bestD = 1e9f;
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
        if (!fS->isHeld((int)i) && !S->tracks[i].hidden && std::fabs(d) > 0.5f && !Tween::instant) fGlide[S->tracks[i].id] = {d, now()};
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
  if (!S || (!held && fGlide.empty())) {
    if (fS->rowShift.empty() && fS->heldRow < 0) return false;
    fGlide.clear();
  }
  fS->rowShift.assign(S ? S->tracks.size() : 0, 0);
  for (size_t i = 0; S && i < S->tracks.size(); ++i) {
    if (held && fS->isHeld((int)i)) { fS->rowShift[i] = fPin; continue; }
    auto g = fGlide.find(S->tracks[i].id);
    if (g == fGlide.end()) continue;
    const double k = (t - g->second.t0) / kGlide;
    if (k >= 1) fGlide.erase(g);
    else fS->rowShift[i] = g->second.from * float(std::pow(1 - std::max(0.0, k), 3));
  }
  if (!held && fGlide.empty()) {
    fS->rowShift.clear();
    fS->heldRow = -1;
    fS->heldRows = 0;
  }
  placeMeters();
  invalidate();
  fS->fTimeline->invalidate();
  return !fGlide.empty();
}

bool ArrHeaders::tick(double t) {
  bool scrolls = false;
  if (dragging()) {  // near the top or the bottom edge the list runs along
    const float h = bounds().height(), y = fDragP.y();
    const float v = y < 24 ? -std::min(18.f, (24 - y) / 3) : y > h - 24 ? std::min(18.f, (y - h + 24) / 3) : 0;
    if (v != 0) {
      const float y0 = fS->fV.y0;
      fS->fV.y0 += v * float(std::clamp((t - fScrollT) * 60, 0.25, 3.0));
      fS->viewChanged();
      if (fS->fV.y0 != y0) { dragTo(fDragP); scrolls = true; }
    }
  }
  fScrollT = t;
  return place(t) || scrolls;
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
    for (int i = at; i < at + fS->heldRows; ++i) fGlide[S->tracks[i].id] = {fPin, now()};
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
  for (int i = end; i < (int)S->tracks.size() && i < (int)was.size(); ++i) {
    const float d = was[i] - (fS->fRowY[i] - fS->fV.y0);
    if (!S->tracks[i].hidden && std::fabs(d) > 0.5f) fGlide[S->tracks[i].id] = {d, now()};
  }
  place(now());
  animate();
}

bool ArrHeaders::cancelDrag() {
  if (!dragging()) return false;
  dragEnd(false);
  return true;
}

}  // namespace fn::ui
