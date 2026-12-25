// Fortuan Native: the name of a low clip (Ilja, 25 Dec 2026). Zoomed out this far a clip has no name strip: its notes, its wave and
// its automation have the whole clip, and the name floats over them, small. While the pointer is near the name it steps back a
// little, never away, so what lies under it reads. Moves only when the pointer comes or goes (the timeline's tick).
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"

namespace fn::ui {

void ArrTimeline::drawClipName(SkCanvas* c, const Ctx& x, const SkRect& r, const std::string& name, float left, float end, SkColor ink, SkColor ground, float alpha) {
  const float strip = stripShare(r);
  const SkPoint at = {left, r.top() + 9 + 3 * headShare(r)};
  const SkFont f = x.text.inter(500, nameSize(r));  // the page's 500 weight
  alpha *= std::clamp((r.height() - 7) / 4, 0.f, 1.f);  // on the lowest clips it is gone
  if (alpha <= 0) return;
  ink = withAlpha(ink, SkColorGetA(ink) / 255.f * alpha);
  if (strip >= 1) { utf8::draw(c, name, at.x(), at.y(), f, fillP(ink)); return; }
  // whole letters only: a letter cut in half by the clip's end reads as another one
  std::string s = name;
  while (!s.empty() && utf8::width(f, s) > end - at.x()) utf8::pop(s);
  if (s.size() < name.size())
    for (const char* tail : {" ", "\xC2\xB7", " "}) while (s.size() >= std::string(tail).size() && s.compare(s.size() - std::string(tail).size(), std::string::npos, tail) == 0) s.resize(s.size() - std::string(tail).size());
  if (s.empty()) return;
  SkPaint edge = lineP(withAlpha(ground, SkColorGetA(ink) / 255.f * 0.6f * (1 - strip)), 2.4f);  // the clip's own colour around the letters
  edge.setAntiAlias(true);
  edge.setStrokeJoin(SkPaint::kRound_Join);
  utf8::draw(c, s, at.x(), at.y(), f, edge);
  utf8::draw(c, s, at.x(), at.y(), f, fillP(ink));
}

float ArrTimeline::nameLeft(int ti, int ci, const SkRect& whole) const {
  const std::vector<song::Clip>& cs = fS->fSong->tracks[(size_t)ti].clips;
  const song::Clip& k = cs[(size_t)ci];
  float l = std::max(whole.left(), 0.f);
  // a later clip lies over an earlier one: the name begins where this clip shows
  for (size_t j = (size_t)ci + 1; j < cs.size(); ++j) {
    const song::Clip& q = cs[j];
    if (k.chain >= 0 && q.chain == k.chain) continue;
    if (const float a = xOf(q.start), b = xOf(q.start + q.len); a <= l + 1 && b > l && b < whole.right()) l = b;
  }
  return l + 5;
}

std::string ArrTimeline::nameNear(SkPoint p) const {
  const song::Song* S = fS->fSong.get();
  if (!S || S->liveOn) return {};
  constexpr float kNear = 10;
  std::string best;
  int last = -1;
  for (const float dy : {-kNear, kNear, 0.f}) {  // the row under the pointer goes last: it wins
    int lane = -1;
    const int ti = fS->trackAtY(p.y() + dy + fS->fV.y0, &lane);
    if (ti < 0 || ti >= (int)S->tracks.size() || lane >= 0 || ti == last) continue;
    last = ti;
    const std::vector<song::Clip>& cs = S->tracks[(size_t)ti].clips;
    for (size_t j = 0; j < cs.size(); ++j) {
      if (cs[j].chain >= 0 && cs[j].repI > 0) continue;
      const SkRect r = clipRect(ti, (int)j);
      if (headShare(r) >= 1) break;  // the whole row is tall
      const float l = std::max(r.left(), 0.f);
      if (p.x() < l - kNear || p.y() < r.top() - kNear || p.y() > r.top() + 12 + kNear) continue;
      const SkRect w = cs[j].chain >= 0 ? wholeRect(ti, (int)j) : r;
      const float wide = (float)fS->shownName(cs[j].id, cs[j].name).size() * 4.6f + 6;  // about: near is not a border
      if (p.x() <= std::min(w.right(), l + wide) + kNear) best = cs[j].id;
    }
  }
  return best;
}

void ArrTimeline::nameAim(const std::string& id) {
  bool known = id.empty(), move = false;
  for (NameFade& n : fNames) {
    known |= n.id == id;
    move |= n.k.aim(n.id == id ? 1.f : 0.f, n.id == id ? 0.35 : 0.5);
  }
  if (!known) { fNames.push_back({id, {}}); move |= fNames.back().k.aim(1, 0.35); }
  if (move) animate();
}

bool ArrTimeline::nameStep(double now) {
  bool more = false;
  for (size_t i = fNames.size(); i-- > 0;) {
    NameFade& n = fNames[i];
    const bool was = n.k.pend || n.k.at(now) != n.k.to || n.k.w.dur > 0;
    if (!was) continue;  // stands
    const bool on = n.k.step(now);
    if (int a, b; fS->fSong && fS->fSong->findClip(n.id, a, b)) invalidate(wholeRect(a, b));
    if (on) { more = true; continue; }
    n.k.end();
    if (n.k.to == 0) fNames.erase(fNames.begin() + (long)i);
  }
  return more;
}

float ArrTimeline::nameBack(const std::string& id) const {
  for (const NameFade& n : fNames) if (n.id == id) return window() ? n.k.at(window()->now()) : n.k.to;
  return 0;
}

}  // namespace fn::ui
