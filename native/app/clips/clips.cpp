// Fortuan Native (task NUI stage 11): Clips view and Live view (see clips.h).
#include "clips/clips.h"
#include "core/ui/materials.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

#include "arrange/draw_util.h"
#include "arrange/flat_clip.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "yoga/Yoga.h"

namespace fn::ui {
namespace {
std::string clipLabel(const song::Clip& c) { return c.name.empty() ? "Clip" : c.name; }
void roundRect(SkCanvas* c, SkRect r, float rad, const SkPaint& p) { c->drawRoundRect(r, rad, rad, p); }
// the play and the stop sign of the flat look, 8 pt high, their middle at (x, y)
void playSign(SkCanvas* c, float x, float y, SkColor col) {
  SkPathBuilder p;
  p.moveTo(x - 3, y - 4).lineTo(x + 4, y).lineTo(x - 3, y + 4).close();
  c->drawPath(p.detach(), fillP(col));
}
void stopSign(SkCanvas* c, float x, float y, SkColor col) { c->drawRect(SkRect::MakeXYWH(x - 3.5f, y - 3.5f, 7, 7), fillP(col)); }

// the notes of a loop as thin bars inside r
void miniNotes(SkCanvas* c, SkRect r, const song::Clip& k, SkColor col) {
  if (k.notes.empty() || k.len <= 0) return;
  int lo = k.lo, hi = std::max(k.hi, k.lo + 6);
  float h = r.height();
  for (const song::Note& n : k.notes) {
    float x0 = r.left() + std::max(0.f, n.s) / (float)k.len * r.width();
    float x1 = r.left() + std::min((float)k.len, n.s + n.l) / (float)k.len * r.width();
    float y = r.bottom() - (n.p - lo + 0.5f) / (hi - lo + 1) * h;
    c->drawRect(SkRect::MakeLTRB(x0, y - 0.8f, std::max(x0 + 1, x1), y + 0.8f), fillP(col));
  }
}
std::string sceneAt(song::Song* S, int idx) { return idx >= 0 && idx < (int)S->ses.scenes.size() ? S->ses.scenes[idx].id : ""; }
}  // namespace

void askText(Window& w, const std::string& title, const std::string& initial, std::function<void(const std::string&)> done) {
  auto box = std::make_unique<Box>(Box::Panel, kWindowCorner, true);
  Box* b = box.get();
  b->padding(14).gap(8);
  b->width(300);
  b->question = true;
  b->add<Label>(title, 4, Label::Ink, 600);
  TextField* tf = b->add<TextField>(initial, "Name", 270);
  View* row = b->add<View>();
  row->row().justify(2).gap(8);
  Window* W = &w;
  View** self = new View*(nullptr);
  auto finish = [W, self, tf, done](bool ok) {
    std::string v = tf->value();
    View* me = *self;
    delete self;
    if (me) W->closeLayer(me);
    if (ok && done) done(v);
  };
  auto fin = std::make_shared<decltype(finish)>(finish);
  auto once = std::make_shared<bool>(false);
  auto go = [fin, once](bool ok) { if (*once) return; *once = true; (*fin)(ok); };
  row->add<Button>("Cancel", [go] { go(false); });
  Button* ok = row->add<Button>("OK", [go] { go(true); });
  ok->setOn(true);
  tf->onEnter = [go](const std::string&) { go(true); };
  *self = w.openLayer(std::move(box), {0, 0}, true);
  tf->focus();
  tf->key({true, false, Key::A, kPrimary});  // the suggested name is selected: typing replaces it
  tf->selectAll();
}

// ================================================================================================== Clips grid

std::vector<int> ClipsCanvas::cols() const {
  std::vector<int> r;
  if (song::Song* S = fH->hSong())
    for (size_t i = 0; i < S->tracks.size(); ++i) if (!S->tracks[i].bus) r.push_back((int)i);
  return r;
}
std::vector<int> ClipsCanvas::rows() const {
  std::vector<int> r;
  if (song::Song* S = fH->hSong())
    r = S->ses.order();
  return r;
}
SkRect ClipsCanvas::cellRect(int col, int row) const {
  return SkRect::MakeXYWH(kSceneW + col * (kCellW + kGap) - ox, kHeadH + row * (kCellH + kGap) - oy, kCellW, kCellH);
}
SkRect ClipsCanvas::sceneRect(int row) const { return SkRect::MakeXYWH(2, kHeadH + row * (kCellH + kGap) - oy, kSceneW - 8, kCellH); }
SkRect ClipsCanvas::stopRect(int col) const { return SkRect::MakeXYWH(kSceneW + col * (kCellW + kGap) - ox + kCellW - 26, 4, 22, 22); }
SkRect ClipsCanvas::backRect(int col) const { return stopRect(col).makeOffset(-25, 0); }
SkRect ClipsCanvas::armRect(int col) const {
  const song::Song* S = fH->hSong();
  const int t = cols()[col];
  if (!S) return SkRect::MakeEmpty();
  return backRect(col).makeOffset(fH->hLauncher().state(S->tracks[t].id) ? -25 : 0, 0);
}
SkRect ClipsCanvas::newSceneRect() const { return SkRect::MakeXYWH(2, kHeadH + (float)rows().size() * (kCellH + kGap) - oy, kSceneW - 8, 26); }

ClipsCanvas::Hit ClipsCanvas::hit(SkPoint p) const {
  Hit h;
  song::Song* S = fH->hSong();
  if (!S) return h;
  auto C = cols();
  auto R = rows();
  if (p.y() < kHeadH) {
    if (p.x() < kSceneW) return h;
    for (size_t i = 0; i < C.size(); ++i) {
      const SkRect cr = cellRect((int)i, 0);
      if (p.x() < cr.left() || p.x() >= cr.right()) continue;
      h.col = (int)i;
      h.k = stopRect((int)i).contains(p.x(), p.y()) ? K::Stop : fH->hLauncher().state(S->tracks[C[i]].id) && backRect((int)i).contains(p.x(), p.y()) ? K::Back : armRect((int)i).contains(p.x(), p.y()) ? K::Arm : K::Head;
    }
    return h;
  }
  if (newSceneRect().contains(p.x(), p.y())) { h.k = K::NewScene; return h; }
  for (size_t r = 0; r < R.size(); ++r) {
    if (sceneRect((int)r).contains(p.x(), p.y())) { h.k = K::Scene; h.row = (int)r; return h; }
    for (size_t c = 0; c < C.size(); ++c)
      if (p.x() >= kSceneW && cellRect((int)c, (int)r).contains(p.x(), p.y())) { h.k = K::Cell; h.col = (int)c; h.row = (int)r; return h; }
  }
  return h;
}

void ClipsCanvas::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  c->clipRect(area());
  const Theme& th = x.th;
  c->drawRect(area(), fillP(th.bg));
  song::Song* S = fH->hSong();
  Lit lit(this, c, x);
  if (!S) { lit.ready(); textAt(c, x, "Open a song to see its clip slots", 20, 40, 13, th.mut); return; }
  auto C = cols();
  auto R = rows();
  // the way back to the song, in the header of every track that is on the launcher: lit while it shows
  auto backAt = [&](size_t k) {
    const SkRect b = backRect((int)k);
    return fH->hLauncher().state(S->tracks[C[k]].id) && b.right() > kSceneW && b.left() < bounds().width() ? b : SkRect::MakeEmpty();
  };
  for (size_t k = 0; k < C.size(); ++k) lit.lamp(backAt(k), th.flat ? th.warn : SkColor(0xffd9822b));
  lit.ready();
  const bool flat = th.flat;  // the flat look: clips as in the arrangement, square corners, plain faces for the buttons
  const float cr4 = markCorner(4);  // a slot's corner
  // cells
  c->save();
  c->clipRect(SkRect::MakeLTRB(kSceneW, kHeadH, bounds().width(), area().height()));
  for (size_t r = 0; r < R.size(); ++r) {
    const std::string sid = S->ses.scenes[R[r]].id;
    for (size_t k = 0; k < C.size(); ++k) {
      SkRect cr = cellRect((int)k, (int)r);
      if (cr.right() < kSceneW || cr.left() > bounds().width() || cr.bottom() < kHeadH || cr.top() > area().height()) continue;
      const song::Track& t = S->tracks[C[k]];
      const song::SlotClip* clip = S->ses.slot(t.id, sid);
      const song::LaunchState* st = fH->hLauncher().state(t.id);
      const bool picked = t.id == selTrack && sid == selScene, over = fDragging && (int)k == fOverCol && (int)r == fOverRow;
      struct Ring {  // the selected slot, and the slot a dragged clip would land in
        SkCanvas* c; SkRect r; bool on; SkColor col; float q;
        ~Ring() { if (on) { SkPaint p = lineP(col, 2); p.setAntiAlias(true); c->drawRoundRect(r, q, q, p); } }
      } ring{c, cr.makeInset(1, 1), picked || over, over ? withAlpha(0xffffffff, 0.8f) : th.accent, cr4};
      if (fH->hSlotRec().on(t.id, sid)) {  // the take: red, with where it is
        const SlotRec& R0 = fH->hSlotRec();
        roundRect(c, cr, cr4, fillP(flat ? mix(th.rec, th.lkLane, R0.running() ? 0.55f : 0.2f) : SkColorSetARGB(R0.running() ? 140 : 46, 230, 60, 60)));
        roundRect(c, cr.makeInset(0.5f, 0.5f), cr4, lineP(flat ? th.rec : 0xffe64040));
        c->drawCircle(cr.left() + 11, cr.top() + 12, 4, fillP(flat ? th.rec : 0xffff5a5a));
        textAt(c, x, "Recording", cr.left() + 20, cr.top() + 16, 10.5f, th.ink, false, true);
        textAt(c, x, R0.look(), cr.left() + 8, cr.bottom() - 9, 10.5f, th.ink);
        continue;
      }
      if (!clip) {
        roundRect(c, flat ? cr : cr.makeInset(0.5f, 0.5f), cr4, fillP(flat ? th.panel : withAlpha(th.panel2, 0.5f)));
        if (recordable(C[k])) c->drawCircle(cr.centerX(), cr.centerY(), 4.2f, fillP(flat ? th.rec : SkColorSetARGB(217, 230, 70, 70)));
        continue;
      }
      const bool playing = st && st->playing == sid, queued = st && st->queued == sid;
      const std::string tag = std::string(clip->press == "hold" ? "G" : clip->press == "tog" ? "T" : "") + (clip->then.empty() && clip->orThen.empty() ? "" : "→");
      if (flat) {  // playing = its full colour, waiting = a dashed light line around it
        const SkColor ink = flatClip(c, th, cr, *clip, t.color, false, playing);
        miniNotes(c, cr.makeInset(6, 14).makeOffset(0, 5), *clip, playing ? withAlpha(ink, 0.8f) : ArrTimeline::clipInk(t.color, th, false));
        (playing ? stopSign : playSign)(c, cr.left() + 10, cr.top() + 7.5f, ink);
        const float tw = tag.empty() ? 0 : textW(x, tag, 9.5f) + 6;
        if (tw) textAt(c, x, tag, cr.right() - tw, cr.top() + 11.5f, 9.5f, ink);
        c->save();
        c->clipRect(SkRect::MakeLTRB(cr.left(), cr.top(), cr.right() - tw - 4, cr.bottom()));
        textAt(c, x, clipLabel(*clip), cr.left() + 18, cr.top() + 11.5f, 10, ink, false, true);
        c->restore();
        if (!clip->midi) textAt(c, x, "audio", cr.right() - 6 - textW(x, "audio", 9), cr.bottom() - 5, 9, playing ? ink : th.lab);
        if (queued) {
          SkPaint p = lineP(withAlpha(SK_ColorWHITE, 0.9f), 1.5f);
          const SkScalar on[] = {5, 4};  // dashed: it waits; inside the outline of the selected slot
          p.setPathEffect(SkDashPathEffect::Make(on, 0));
          p.setAntiAlias(true);
          const float in = picked || over ? 3 : 1;
          roundRect(c, cr.makeInset(in, in), cr4, p);
        }
        continue;
      }
      SkColor col = clip->midi ? t.color : th.dis;
      roundRect(c, cr, 4, fillP(withAlpha(col, playing ? 0.95f : queued ? 0.6f : 0.42f)));
      if (queued) roundRect(c, cr.makeInset(1, 1), 4, lineP(withAlpha(pageC(0xffffffff), 0.8f), 1.5f));
      miniNotes(c, cr.makeInset(6, 14).makeOffset(0, 4), *clip, withAlpha(playing ? 0xff0b0c10 : pageC(0xffffffff), 0.75f));
      textAt(c, x, std::string(playing ? "■ " : "▶ ") + clipLabel(*clip), cr.left() + 6, cr.top() + 11, 10, playing ? 0xff0b0c10 : th.ink, false, true);
      if (!clip->midi) textAt(c, x, "audio", cr.right() - 34, cr.bottom() - 5, 9, th.mut);
      if (!tag.empty()) textAt(c, x, tag, cr.right() - 6 - textW(x, tag, 9.5f), cr.top() + 11, 9.5f, playing ? 0xff0b0c10 : th.ink);
    }
  }
  if (fDragging && fDragCol >= 0 && fDragRow < (int)R.size()) {  // the clip in hand
    const song::Track& t = S->tracks[C[fDragCol]];
    if (const song::Clip* k = S->ses.slot(t.id, S->ses.scenes[R[fDragRow]].id)) {
      SkRect g = SkRect::MakeXYWH(fAt.x() - kCellW / 2, fAt.y() - kCellH / 2, kCellW, kCellH).makeInset(3, 3);
      if (flat) {
        const SkColor ink = flatClip(c, th, g, *k, t.color, false);
        textAt(c, x, clipLabel(*k), g.left() + 8, g.top() + 11.5f, 10, ink, false, true);
      } else {
        roundRect(c, g, 4, fillP(withAlpha(t.color, 0.75f)));
        textAt(c, x, clipLabel(*k), g.left() + 8, g.centerY() + 4, 11, 0xffffffff, false, true);
      }
    }
  }
  c->restore();
  // no clip in any slot: what to do first (task EASE)
  emptyHint.clear();
  if (std::none_of(R.begin(), R.end(), [&](int r) { return std::any_of(C.begin(), C.end(), [&](int k) { return S->ses.slot(S->tracks[k].id, S->ses.scenes[r].id) != nullptr; }); })) {
    const std::string say = C.empty() ? "Add a track to get clip slots" : R.empty() ? "Press “+ New scene” to get a row of slots" : "Double-click a slot to make a clip. A click plays it, a scene's name plays its row";
    const float end = R.empty() ? kHeadH : cellRect(0, (int)R.size() - 1).bottom();
    if (emptyLine(c, x, say, SkRect::MakeLTRB(kSceneW, kHeadH, bounds().width(), bounds().height()), end + 40)) emptyHint = say;
  }
  // scene labels (left, sticky) and the "+ scene" row
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, kHeadH, kSceneW, area().height()));
  c->drawRect(SkRect::MakeLTRB(0, kHeadH, kSceneW, area().height()), fillP(th.chrome));
  for (size_t r = 0; r < R.size(); ++r) {
    SkRect sr = sceneRect((int)r);
    if (flat) {
      flatFace(c, th, sr, {});
      playSign(c, sr.left() + 13, sr.centerY(), th.accent);
    } else {
      roundRect(c, sr, 4, fillP(th.panel));
      textAt(c, x, "▶", sr.left() + 8, sr.centerY() + 4, 11, th.accent);
    }
    textAt(c, x, S->ses.scenes[R[r]].name, sr.left() + 26, sr.centerY() + 4, 11.5f, th.ink, false, true);
    if (S->ses.scenes[R[r]].keep) textAt(c, x, "+", sr.right() - 14, sr.centerY() + 4, 11, th.mut);  // the other tracks play on
  }
  SkRect ns = newSceneRect();
  roundRect(c, flat ? ns.makeInset(0.5f, 0.5f) : ns, ctlCorner(4), lineP(flat ? th.tipEdge : th.line));
  textAt(c, x, "+ New scene", ns.left() + 12, ns.centerY() + 4, 11, flat ? th.lab : th.mut);
  c->restore();
  // header (sticky): track names and stop buttons
  c->save();
  c->clipRect(SkRect::MakeLTRB(kSceneW, 0, bounds().width(), kHeadH));
  c->drawRect(SkRect::MakeLTRB(0, 0, bounds().width(), kHeadH), fillP(th.chrome));
  for (size_t k = 0; k < C.size(); ++k) {
    const song::Track& t = S->tracks[C[k]];
    SkRect cr = cellRect((int)k, 0);
    c->drawRect(SkRect::MakeXYWH(cr.left(), 30, kCellW, 3), fillP(th.trackCol(t.color)));
    c->save();
    const bool off = fH->hLauncher().state(t.id) != nullptr;  // on the launcher, its song clips are silent
    c->clipRect(SkRect::MakeXYWH(cr.left(), 0, kCellW - (off ? 78 : 53), kHeadH));
    textAt(c, x, t.name, cr.left() + 4, 19, 11.5f, C[k] == fH->hSelTrack() ? th.accent : th.ink, false, true);
    c->restore();
    if (const SkRect b = backAt(k); !b.isEmpty()) {
      if (flat) lit.button(b, {.on = true, .onColor = th.warn});
      else { roundRect(c, b, 4, fillP(0xffd9822b)); lit.edge(b, 4, true); }
      textAt(c, x, "↩", b.centerX() - textW(x, "↩", 12) / 2, b.centerY() + 4, 12, flat ? inkOn(th.warn) : 0xff160c02);
    }
    if (const SkRect a = armRect((int)k); !a.isEmpty()) {
      const bool on = fH->hArmed(t.id);
      if (on) c->drawCircle(a.centerX(), a.centerY(), 5, fillP(flat ? th.rec : 0xffff4d4d));
      else c->drawCircle(a.centerX(), a.centerY(), 4.5f, lineP(withAlpha(th.ink, 0.45f), 1.3f));
    }
    SkRect sr = stopRect((int)k);
    if (flat) lit.button(sr, {});
    else { roundRect(c, sr, 4, fillP(th.panel2)); lit.edge(sr, 4); }
    c->drawRect(SkRect::MakeXYWH(sr.centerX() - 4, sr.centerY() - 4, 8, 8), fillP(th.ink));
  }
  c->restore();
  c->drawRect(SkRect::MakeLTRB(0, 0, kSceneW, kHeadH), fillP(th.chrome));
  textAt(c, x, "Scenes", 12, 26, 12, flat ? th.lab : th.mut, false, true);
  c->drawRect(SkRect::MakeXYWH(0, kHeadH - 1, bounds().width(), 1), fillP(th.line));
}

// one string per launch state (what plays, what waits): when it changes the cells look different
static std::string launchState(song::Song& S, song::Launcher& L) {
  std::string k;
  if (!L.anyLaunched()) return k;
  for (const song::Track& t : S.tracks)
    if (const song::LaunchState* st = L.state(t.id)) k += t.id + ">" + st->playing + ">" + st->queued + ";";
  return k;
}
static bool linesMoved(View* v, LineSet& was, const std::function<void(const std::function<void(const SkRect&)>&)>& lines) {
  std::vector<int> px;
  lines([&](const SkRect& r) { px.push_back((int)std::lround(r.left() * v->pixelScale())); });
  if (px == was.px) return false;
  was.px.swap(px);
  return true;
}

void ClipsCanvas::lines(const std::function<void(const SkRect&)>& f) const {
  song::Song* S = fH->hSong();
  if (!S) return;
  const double beat = fH->hBeat();
  auto C = cols();
  auto R = rows();
  for (size_t k = 0; k < C.size(); ++k) {
    const std::string& tid = S->tracks[C[k]].id;
    const song::LaunchState* st = fH->hLauncher().state(tid);
    if (!st || st->playing.empty() || beat < st->since) continue;
    for (size_t r = 0; r < R.size(); ++r) {
      if (S->ses.scenes[R[r]].id != st->playing) continue;
      const song::Clip* clip = S->ses.slot(tid, st->playing);
      if (!clip || clip->len <= 0) continue;
      const SkRect cr = cellRect((int)k, (int)r);
      const float at = (float)(std::fmod(beat - st->since, clip->len) / clip->len);
      f(SkRect::MakeXYWH(LinePos::snap(this, cr.left() + 3 + at * (cr.width() - 6)), cr.top() + 14, 1.5f, cr.height() - 18));
    }
  }
}

void ClipsCanvas::paintOverlay(SkCanvas* c, const Ctx& x) {
  c->clipRect(SkRect::MakeLTRB(kSceneW, kHeadH, bounds().width(), area().height()));
  lines([&](const SkRect& r) { c->drawRect(r, fillP(0xff0b0c10)); });  // colour: dark on the bright cell that plays
}

void ClipsCanvas::beatTo(double) {
  song::Song* S = fH->hSong();
  if (!S) return;
  std::string st = launchState(*S, fH->hLauncher());
  if (fH->hSlotRec().active()) st += "rec " + fH->hSlotRec().look();
  if (st != fLines.state) { fLines.state.swap(st); invalidate(); }
  if (linesMoved(this, fLines, [this](auto& f) { lines(f); })) overlayMoved();
}

bool ClipsCanvas::scroll(const ScrollEvent& e, SkPoint) {
  float cw = kSceneW + cols().size() * (kCellW + kGap), ch = kHeadH + (rows().size() + 1) * (kCellH + kGap);
  ox = std::clamp(ox - e.dx, 0.f, std::max(0.f, cw - bounds().width()));
  oy = std::clamp(oy - e.dy, 0.f, std::max(0.f, ch - bounds().height()));
  invalidate();
  return true;
}

void ClipsCanvas::select(const std::string& track, const std::string& scene) {
  selTrack = track;
  selScene = scene;
  if (song::Song* S = fH->hSong()) if (int t = S->trackIndex(track); t >= 0) fH->hSelectTrack(t);
  if (onSelect) onSelect();
  invalidate();
}
void ClipsCanvas::play(const std::string& track, const std::string& scene) {
  if (!fH->hPress(track, scene)) fH->hNotify("Could not launch this clip", 1);
  invalidate();
}
bool ClipsCanvas::recordable(int t) const {
  const song::Song* S = fH->hSong();
  return S && t >= 0 && t < (int)S->tracks.size() && !S->tracks[t].bus && !S->tracks[t].group && fH->hArmed(S->tracks[t].id);
}
void ClipsCanvas::newClip(const std::string& track, const std::string& scene) {
  if (!fH->hSong()->newSlotClip(track, scene, fH->hSong()->barBeats())) { fH->hNotify("Empty MIDI clips go on instrument tracks. Copy an audio clip in from the arrangement instead.", 0); return; }
  fH->hEdited(false);
  select(track, scene);
  fH->hEditSlot(track, scene);
}
void ClipsCanvas::remove(const std::string& track, const std::string& scene) {
  if (fH->hSong()->clearSlot(track, scene)) fH->hEdited(false);
}

bool ClipsCanvas::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fH->hSong();
  if (!S) return false;
  auto C = cols();
  auto R = rows();
  const double now = fH->hBeat();
  song::Launcher& L = fH->hLauncher();
  if (e.kind == PointerEvent::Up) L.release(now);  // a Gate clip plays while the button is held
  // a slot dragged to another slot it fits in (Alt copies)
  if (fDragCol >= 0) {
    if (e.kind == PointerEvent::Move) {
      if (std::hypot(p.x() - fDown.x(), p.y() - fDown.y()) > 6) fDragging = true;
      if (!fDragging) return true;
      Hit h = hit(p);
      fOverCol = h.k == K::Cell ? h.col : -1;
      fOverRow = h.k == K::Cell ? h.row : -1;
      fAt = p;
      invalidate();
      return true;
    }
    if (e.kind != PointerEvent::Up) return true;
    const int c = fDragCol, r = fDragRow;
    const bool dragging = fDragging;
    fDragCol = fDragRow = fOverCol = fOverRow = -1;
    fDragging = false;
    invalidate();
    if (c >= (int)C.size() || r >= (int)R.size()) return true;
    Hit h = hit(p);
    const std::string tid = S->tracks[C[c]].id, from = S->ses.scenes[R[r]].id;
    if (!dragging) { play(tid, from); return true; }
    if (h.k != K::Cell || (h.col == c && h.row == r)) return true;
    const song::Clip* clip = S->ses.slot(tid, from);
    const std::string toT = S->tracks[C[h.col]].id, toS = S->ses.scenes[R[h.row]].id;
    if (clip && !S->fits(C[h.col], *clip)) fH->hNotify(clip->midi ? "A MIDI clip goes on an instrument track." : "An audio clip goes on an audio track.", 1);
    else if (S->moveSlot(tid, from, toS, e.mods & kAlt, toT)) { fH->hEdited(false); select(toT, toS); }
    return true;
  }
  if (e.kind != PointerEvent::Down) return e.kind == PointerEvent::Up;
  focus();
  Hit h = hit(p);
  if (e.button == 1) {
    if (h.k == K::Cell) cellMenu(h.col, h.row, winPt(p));
    else if (h.k == K::Scene) sceneMenu(h.row, winPt(p));
    else if (h.k == K::Head || h.k == K::Stop || h.k == K::Back || h.k == K::Arm) headMenu(h.col, winPt(p));
    else emptyMenu(winPt(p));
    return true;
  }
  if (e.button != 0) return false;
  switch (h.k) {
    case K::Cell: {
      const std::string tid = S->tracks[C[h.col]].id, sid = S->ses.scenes[R[h.row]].id;
      const song::SlotClip* clip = S->ses.slot(tid, sid);
      if (e.button == 0 && (fH->hSlotRec().on(tid, sid) || (!clip && recordable(C[h.col])))) {
        select(tid, sid);
        if (e.clicks < 2) fH->hSlotRec().press(tid, sid);
        return true;
      }
      if (e.clicks == 2) {  // the notes; an empty slot gets a new clip
        if (clip) fH->hEditSlot(tid, sid); else newClip(tid, sid);
        return true;
      }
      select(tid, sid);
      if (!clip) { L.stop(tid, now); return true; }
      if (S->ses.pressOf(tid, sid) == "hold" && !(e.mods & (kAlt | kShift))) { play(tid, sid); return true; }
      fDragCol = h.col; fDragRow = h.row; fDown = p; fDragging = false;  // launches on release unless it was dragged
      return true;
    }
    case K::Scene:
      if (!fH->hScene(S->ses.scenes[R[h.row]].id)) fH->hNotify("This scene has no clips yet.", 1);
      invalidate();
      return true;
    case K::Stop: L.stop(S->tracks[C[h.col]].id, now); invalidate(); return true;
    case K::Back: L.back(S->tracks[C[h.col]].id, now); invalidate(); return true;
    case K::Arm: { const std::string id = S->tracks[C[h.col]].id; fH->hArm(id, !fH->hArmed(id)); invalidate(); return true; }
    case K::Head: fH->hSelectTrack(C[h.col]); invalidate(); return true;
    case K::NewScene: if (!S->addScene("").empty()) fH->hEdited(false); return true;
    default: return false;
  }
}

void ClipsCanvas::show(const std::string& track, const std::string& scene) {
  song::Song* S = fH->hSong();
  if (!S) return;
  const std::vector<int> C = cols();
  const int row = S->ses.row(scene);
  int col = -1;
  for (size_t k = 0; k < C.size(); ++k) if (S->tracks[C[k]].id == track) col = (int)k;
  if (col < 0 || row < 0) return;
  if (track != selTrack || scene != selScene) select(track, scene);
  const SkRect r = cellRect(col, row);
  if (r.left() < kSceneW) ox -= kSceneW - r.left(); else if (r.right() > bounds().width()) ox = std::max(0.f, ox + r.right() - bounds().width());
  if (r.top() < kHeadH) oy -= kHeadH - r.top(); else if (r.bottom() > bounds().height()) oy = std::max(0.f, oy + r.bottom() - bounds().height());
  invalidate();
}

bool ClipsCanvas::key(const KeyEvent& e) {
  song::Song* S = fH->hSong();
  if (!S || (e.mods & (kPrimary | kAlt))) return false;
  auto C = cols();
  auto R = rows();
  if (C.empty() || R.empty()) return false;
  int col = 0, row = 0;
  for (size_t k = 0; k < C.size(); ++k) if (S->tracks[C[k]].id == selTrack) col = (int)k;
  for (size_t k = 0; k < R.size(); ++k) if (S->ses.scenes[R[k]].id == selScene) row = (int)k;
  const bool any = !selScene.empty();
  switch (e.key) {
    case Key::Left: --col; break;
    case Key::Right: ++col; break;
    case Key::Up: --row; break;
    case Key::Down: ++row; break;
    case Key::Enter: {
      if (!any) return false;
      if (e.repeat) return true;
      const std::string tid = S->tracks[C[col]].id, sid = S->ses.scenes[R[row]].id;
      if (e.mods & kShift) {  // the scene, and the box steps to the next one
        fH->hScene(sid);
        if (row + 1 < (int)R.size()) select(tid, S->ses.scenes[R[row + 1]].id);
      } else if (S->ses.slot(tid, sid)) play(tid, sid);
      else fH->hLauncher().stop(tid, fH->hBeat());
      return true;
    }
    case Key::Delete:
    case Key::Backspace: if (any) remove(selTrack, selScene); return any;
    default: return false;
  }
  col = std::clamp(col, 0, (int)C.size() - 1);
  row = std::clamp(row, 0, (int)R.size() - 1);
  select(S->tracks[C[col]].id, S->ses.scenes[R[row]].id);
  show(selTrack, selScene);
  return true;
}
bool ClipsCanvas::keyUp(const KeyEvent& e) {
  if (e.key == Key::Enter) fH->hLauncher().release(fH->hBeat());
  return false;
}

namespace {
struct Menu {  // rows added one after the other
  std::vector<MenuItem> items;
  MenuItem& add(const std::string& l, std::function<void()> f, bool disabled = false, bool danger = false) {
    MenuItem m;
    m.label = l; m.run = std::move(f); m.disabled = disabled; m.danger = danger;
    items.push_back(std::move(m));
    return items.back();
  }
  void line() { items.push_back({"-"}); }
};
double barOf(ClipsHost* h, double beat) { return h->hSong()->sigs.pos(std::max(0.0, beat)).start; }
std::string barName(ClipsHost* h, double beat) { return "bar " + std::to_string(h->hSong()->sigs.pos(beat).bar + 1); }
}  // namespace

void ClipsCanvas::cellMenu(int col, int row, SkPoint at) {
  song::Song* S = fH->hSong();
  const int ti = cols()[col];
  const std::string tid = S->tracks[ti].id, sid = S->ses.scenes[rows()[row]].id;
  const song::SlotClip* clip = S->ses.slot(tid, sid);
  select(tid, sid);
  ClipsHost* H = fH;
  // the first clip selected in the arrangement that fits this track
  std::string from;
  for (const std::string& id : fH->hSelClips()) { int a, b; if (from.empty() && S->findClip(id, a, b) && S->fits(ti, S->tracks[a].clips[b])) from = id; }
  auto take = [=] { if (H->hSong()->slotFromClip(from, sid, false, tid)) H->hEdited(false); };
  Menu m;
  if (!clip) {
    m.add("New MIDI clip", [=, this] { newClip(tid, sid); }, S->tracks[ti].kind == "audio");
    m.add("Copy the selected arrangement clip here", take, from.empty());
  } else {
    const std::string name = clipLabel(*clip);
    m.add("Launch", [=, this] { play(tid, sid); });
    m.add("Stop this track", [=] { H->hLauncher().stop(tid, H->hBeat()); });
    m.add("Back to the song on this track", [=] { H->hLauncher().back(tid, H->hBeat()); });
    m.line();
    if (clip->midi) m.add("Edit notes", [=] { H->hEditSlot(tid, sid); });
    m.add("Place in the song at the playhead", [=] {
      const double b = barOf(H, H->hBeat());
      if (H->hSong()->placeSlot(tid, sid, b)) { H->hEdited(true); H->hNotify("Placed " + name + " at " + barName(H, b) + ".", 1); }
    });
    m.add("Duplicate into the next scene", [=, this] { std::string to = H->hSong()->duplicateSlotNext(tid, sid); if (!to.empty()) { H->hEdited(false); select(tid, to); } });
    m.add("Rename…", [=] {
      askText(*H->hWindow(), "Rename clip", name, [=](const std::string& v) { if (!v.empty() && H->hSong()->setSlotName(tid, sid, v)) H->hEdited(false); });
    });
    m.add("Replace with the selected arrangement clip", take, from.empty());
    m.line();
    for (MenuItem& r : slotRules(H, tid, sid, [=] { H->hEdited(false); })) m.items.push_back(std::move(r));
    m.line();
    m.add("Copy to Live", [=] { slotToLive(H, tid, sid); });
    m.line();
    m.add("Clear slot", [=, this] { remove(tid, sid); }, false, true);
  }
  openMenu(*window(), m.items, at);
}

void ClipsCanvas::sceneMenu(int row, SkPoint at) {
  song::Song* S = fH->hSong();
  auto R = rows();
  const song::SesScene& sc = S->ses.scenes[R[row]];
  const std::string sid = sc.id;
  const bool keep = sc.keep;
  ClipsHost* H = fH;
  Menu m;
  m.add("Launch this scene", [=] { H->hScene(sid); });
  MenuItem& k = m.add("Other tracks keep playing", [=] { if (H->hSong()->setSceneKeep(sid, !keep)) H->hEdited(false); });
  k.check = true; k.checked = keep;
  m.add("Place in the song at the playhead", [=] {
    const double b = barOf(H, H->hBeat());
    if (H->hSong()->placeScene(sid, b)) { H->hEdited(true); H->hNotify("Placed the scene at " + barName(H, b) + ".", 1); } else H->hNotify("This scene has no clips yet.", 0);
  });
  m.add("Copy to Live", [=] { slotToLive(H, "", sid); });
  m.add("Rename…", [=] {
    std::string cur;
    for (auto& s : H->hSong()->ses.scenes) if (s.id == sid) cur = s.name;
    askText(*H->hWindow(), "Rename scene", cur, [=](const std::string& v) { if (!v.empty() && H->hSong()->renameScene(sid, v)) H->hEdited(false); });
  });
  m.add("Duplicate", [=] { if (!H->hSong()->duplicateScene(sid).empty()) H->hEdited(false); });
  m.add("Move up", [=] { if (H->hSong()->moveScene(sid, -1)) H->hEdited(false); }, row == 0 || S->ses.scenes[R[row - 1]].dock != sc.dock);
  m.add("Move down", [=] { if (H->hSong()->moveScene(sid, 1)) H->hEdited(false); }, row + 1 >= (int)R.size() || S->ses.scenes[R[row + 1]].dock != sc.dock);
  m.add("Delete scene", [=] { if (H->hSong()->deleteScene(sid)) H->hEdited(false); }, false, true);
  openMenu(*window(), m.items, at);
}

void ClipsCanvas::headMenu(int col, SkPoint at) {
  const std::string tid = fH->hSong()->tracks[cols()[col]].id;
  const bool off = !fH->hLauncher().state(tid);
  ClipsHost* H = fH;
  Menu m;
  m.add("Stop this track", [=] { H->hLauncher().stop(tid, H->hBeat()); }, off);
  m.add("Back to the song on this track", [=] { H->hLauncher().back(tid, H->hBeat()); }, off);
  openMenu(*window(), m.items, at);
}

void ClipsCanvas::emptyMenu(SkPoint at) {
  ClipsHost* H = fH;
  Menu m;
  m.add("New scene", [=] { if (!H->hSong()->addScene("").empty()) H->hEdited(false); });
  m.add("Scenes from sections", [=] { if (H->hSong()->scenesFromSections()) H->hEdited(false); else H->hNotify("This song has no sections yet.", 0); });
  m.add("Stop all clips", [=] { H->hLauncher().stopAll(H->hBeat()); });
  m.add("Back to arrangement", [=] { H->hLauncher().backAll(H->hBeat()); }, !fH->hLauncher().anyLaunched());
  openMenu(*window(), m.items, at);
}

// ================================================================================================== the clip box

namespace {
const std::pair<const char*, const char*> kActions[] = {{"", "Keep looping"}, {"next", "Next"}, {"prev", "Previous"}, {"rand", "Any"}, {"other", "Other"}, {"again", "Again"}, {"stop", "Stop"}};
const char* actionLabel(const std::string& a) { for (auto& k : kActions) if (a == k.first) return k.second; return "Keep looping"; }
}  // namespace

ClipBox::ClipBox(ClipsHost* h, ClipsCanvas* g) : Box(Box::Chrome), fH(h), fG(g) {
  row().wrap().alignItems(1).padding(4, 10).gap(6);
  fName = add<Label>("", 2, Label::Ink, 600);
  fLen = add<Label>("", 1, Label::Mut);
  add<Label>("Click", 1, Label::Mut);
  const std::vector<std::vector<const char*>> P = {{"re", "Trigger", "A click starts it again from the top"}, {"tog", "Toggle", "A click starts it, the next click stops it"},
                                                   {"hold", "Gate", "It plays while you hold the mouse button or Enter"}};
  for (auto& o : P) {
    const std::string k = o[0];
    Button* b = add<Button>(o[1], [this, k] { if (clip() && fH->hSong()->setSlotPress(fG->selTrack, fG->selScene, k)) fH->hEdited(false); });
    b->tip = o[2];
    press.push_back(b);
  }
  add<Label>("Start", 1, Label::Mut);
  const std::vector<std::vector<const char*>> T = {{"", "Continue", "Takes over the place in the loop of the clip it replaces, so the groove carries on"},
                                                   {"start", "From start", "Starts from its beginning at the launch point"},
                                                   {"sync", "Synced", "Starts where it would be if it had been playing since bar 1"}};
  for (auto& o : T) {
    const std::string k = o[0];
    Button* b = add<Button>(o[1], [this, k] { set("lg", k.empty() ? fm::Value() : fm::Value::str(k)); });
    b->tip = o[2];
    start.push_back(b);
  }
  quant = add<Button>("Quantise: Global", [this] {
    const song::SlotClip* k = clip();
    if (!k) return;
    std::vector<MenuItem> items;
    for (double q : {song::SlotClip::kGlobalQ, 0.0, -1.0, 1.0, 2.0, 4.0}) {
      const bool global = q == song::SlotClip::kGlobalQ;
      MenuItem m; m.label = global ? "Global" : quantLabel(q); m.check = true; m.checked = k->q == q;
      m.run = [this, q, global] { set("q", global ? fm::Value() : fm::Value::num(q)); };
      items.push_back(m);
    }
    SkRect r = quant->winRect();
    openMenu(*fH->hWindow(), items, {r.left(), r.bottom() + 2});
  })->drop();
  quant->tip = "This clip's own launch quantise";
  then = add<Button>("Then: Keep looping", [this] { actionMenu(false); })->drop();
  then->tip = "What happens after the clip has played";
  chance = add<NumberField>(100, 0, 100, "%", 0);
  chance->step = 5;
  chance->tip = "Chance of the first action; otherwise the second one happens";
  chance->onChange = [this](double v) { setFollow(nullptr, nullptr, v, -1); };
  orThen = add<Button>("Else: Keep looping", [this] { actionMenu(true); })->drop();
  orThen->tip = "The second action, by chance";
  loops = add<NumberField>(1, 1, 64, "loops", 0);
  loops->step = 1;
  loops->tip = "How often the clip plays before that";
  loops->onChange = [this](double v) { setFollow(nullptr, nullptr, -1, (int)std::lround(v)); };
  notes = add<Button>("Edit notes", [this] { fH->hEditSlot(fG->selTrack, fG->selScene); });
  notes->tip = "Edit the notes in the piano roll";
  setHidden(true);
}
const song::SlotClip* ClipBox::clip() const { return fH->hSong() ? fH->hSong()->ses.slot(fG->selTrack, fG->selScene) : nullptr; }
void ClipBox::set(const char* key, fm::Value v) {
  if (clip() && fH->hSong()->setSlotKey(fG->selTrack, fG->selScene, key, std::move(v))) fH->hEdited(false);
}
void ClipBox::setFollow(const std::string* a, const std::string* b, double ch, int n) {
  const song::SlotClip* k = clip();
  if (!k) return;
  const double c = ch < 0 ? chance->value() : ch;
  if (fH->hSong()->setSlotFollow(fG->selTrack, fG->selScene, a ? *a : k->then, b ? *b : k->orThen, c, n < 0 ? k->loops : n)) fH->hEdited(false);
}
void ClipBox::actionMenu(bool second) {
  const song::SlotClip* k = clip();
  if (!k) return;
  std::vector<MenuItem> items;
  for (auto& a : kActions) {
    const std::string id = a.first;
    MenuItem m; m.label = a.second; m.check = true; m.checked = (second ? k->orThen : k->then) == id;
    m.run = [this, id, second] { setFollow(second ? nullptr : &id, second ? &id : nullptr, -1, -1); };
    items.push_back(m);
  }
  SkRect r = (second ? orThen : then)->winRect();
  openMenu(*fH->hWindow(), items, {r.left(), r.bottom() + 2});
}
void ClipBox::sync() {
  const song::SlotClip* k = clip();
  if (hidden() == !!k) { setHidden(!k); relayout(); }
  if (!k) return;
  const std::string m = fH->hSong()->ses.pressOf(fG->selTrack, fG->selScene);
  const char* pm[] = {"re", "tog", "hold"};
  const char* lg[] = {"", "start", "sync"};
  for (size_t i = 0; i < 3; ++i) { press[i]->setOn(m == pm[i]); start[i]->setOn(k->takeOver == lg[i]); }
  fName->setText(clipLabel(*k));
  fLen->setText(barsLabel(*fH->hSong(), k->len));
  quant->setText(std::string("Quantise: ") + (k->q == song::SlotClip::kGlobalQ ? "Global" : quantLabel(k->q)));
  then->setText(std::string("Then: ") + actionLabel(k->then));
  orThen->setText(std::string("Else: ") + actionLabel(k->orThen));
  if (!chance->editing()) chance->setValue(k->chance);
  if (!loops->editing()) loops->setValue(k->loops);
  notes->setHidden(!k->midi);
}

ClipsView::ClipsView(ClipsHost* h) : fH(h) {
  grow();
  View* hold = add<Box>(Box::Chrome);  // keeps its height when a narrow window draws the bar in it smaller
  hold->height(2 * kModesY + 20).justify(1);
  fBar = hold;
  modesRight(false);
  View* bar = hold->add<View>();
  bar->row().alignItems(1).padding(4, 10).gap(8);
  fQ = bar->add<Button>("Quantise: 1 bar", [this] {
    std::vector<MenuItem> items;
    for (double q : {0.0, -1.0, 1.0, 2.0, 4.0}) {
      MenuItem m; m.label = quantLabel(q); m.check = true; m.checked = fH->hSong() && fH->hSong()->ses.q == q;
      m.run = [this, q] { if (fH->hSong() && fH->hSong()->setQuant(q)) { fH->hEdited(false); } };
      items.push_back(m);
    }
    SkRect r = fQ->winRect();
    openMenu(*fH->hWindow(), items, {r.left(), r.bottom() + 2});
  })->drop();
  fQ->tip = "When a launched clip starts";
  bar->add<Button>("+ Scene", [this] { if (fH->hSong() && !fH->hSong()->addScene("").empty()) fH->hEdited(false); })->tip = "Add a scene row";
  bar->add<Button>("Scenes from sections", [this] {
    if (!fH->hSong()) return;
    int n = fH->hSong()->scenesFromSections();
    if (n) fH->hEdited(false); else fH->hNotify("This song has no sections yet. Add sections, or use + Scene.", 0);
  })->tip = "One new scene per section of the song, with its clips";
  bar->add<Button>("Capture", [this] { fH->hCommand("ses.capture"); })->tip = "A new scene from the clips selected in the arrangement, or the section at the playhead";
  bar->add<Button>("Stop all", [this] { fH->hLauncher().stopAll(fH->hBeat()); fCanvas->invalidate(); })->tip = "Stop every launched clip";
  Button* lay = bar->add<Button>("Lay out as a song");  // task W1-C
  lay->tip = "Every scene one after another in the arrangement, with a section for each";
  lay->onClick = [this, lay] {
    std::vector<MenuItem> items;
    for (int n : {4, 8, 16, 32}) {
      MenuItem m;
      m.label = "Each scene " + std::to_string(n) + " bars";
      m.run = [this, n] { fH->hLayOutScenes(n); };
      items.push_back(std::move(m));
    }
    const SkRect r = lay->winRect();
    openMenu(*fH->hWindow(), std::move(items), {r.left(), r.bottom() + 2});
  };
  bar->add<Button>("Back to arrangement", [this] { fH->hLauncher().backAll(fH->hBeat()); fCanvas->invalidate(); })->tip = "Every track plays its song clips again";
  fRec = bar->add<Button>("Record to song", [this] { fH->hCommand("ses.record"); fRec->setOn(fH->hCommandOn("ses.record")); });
  fRec->tip = "While it is lit, every clip you launch is written into the arrangement when you stop";
  fLen = bar->add<Button>("Record: 4 bars", [this] {
    std::vector<MenuItem> items;
    for (int b : {0, 1, 2, 4, 8}) {
      MenuItem m;
      m.label = b ? std::to_string(b) + (b == 1 ? " bar" : " bars") : "Open: click the slot again to end it";
      m.check = true;
      m.checked = fH->hSlotRec().bars == b;
      m.run = [this, b] { fH->hSlotRec().bars = b; fH->hPref("clips.recordBars", std::to_string(b)); refresh(); };
      items.push_back(m);
    }
    SkRect r = fLen->winRect();
    openMenu(*fH->hWindow(), items, {r.left(), r.bottom() + 2});
  })->drop();
  fLen->tip = "How long a clip you record into an empty slot gets. Arm the track (its round record button), then click a red dot";
  fDub = bar->add<Button>("Overdub", [this] {
    SlotRec& r = fH->hSlotRec();
    r.overdub = !r.overdub;
    fH->hPref("clips.overdub", r.overdub ? "on" : "off");
    refresh();
  });
  fDub->tip = "What you play on an armed track goes into the clip it is playing";
  bar->fit(1);
  auto canvas = std::make_unique<ClipsCanvas>(h);
  fBox = add<ClipBox>(h, canvas.get());
  fCanvas = canvas.get();
  addChild(std::move(canvas));
  fCanvas->onSelect = [this] { fBox->sync(); };
}
void ClipsView::modesRight(bool on) {
  YGNodeStyleSetPadding(fBar->node(), YGEdgeLeft, on ? 0 : kModesX + kModesW);
  YGNodeStyleSetPadding(fBar->node(), YGEdgeRight, on ? kModesX + kModesW : 0);
}

void ClipsView::refresh() {
  if (fH->hSong()) fQ->setText(std::string("Quantise: ") + quantLabel(fH->hSong()->ses.q));
  fRec->setOn(fH->hCommandOn("ses.record"));
  const int b = fH->hSlotRec().bars;
  fLen->setText(b ? "Record: " + std::to_string(b) + (b == 1 ? " bar" : " bars") : "Record: open");
  fDub->setOn(fH->hSlotRec().overdub);
  fBox->sync();
  fCanvas->dataChanged();
}

// ================================================================================================== Live view

LiveView::LiveView(ClipsHost* h) : fH(h) {
  height(kH);
  justify(1);
  View* bar = add<View>();
  bar->row().alignItems(1).padding(2, 10).gap(6);
  bar->add<Label>("Page length (bars)", 1, Label::Mut);
  fHalf = bar->add<Button>("÷2", [this] { stepBars(false); });
  fHalf->tip = "Half as long (at the end of the pass while playing)";
  for (int b : {1, 2, 4, 8, 16, 32, 3, 6}) {
    Button* bt = bar->add<Button>(std::to_string(b), [this, b] { setBars(b); });
    bt->tip = "Loop this many bars; while playing the change waits for the pass end";
    fLen.push_back({b, bt});
  }
  fTwice = bar->add<Button>("×2", [this] { stepBars(true); });
  fTwice->tip = "Twice as long, the new bars are empty. Right-click: copy the clips into the new half";
  fTwice->onRightClick = [this] {
    if (!fH->hWindow() || !fH->hSong()) return;
    MenuItem d;
    d.label = "Double page (copy its clips into the new half)";
    d.disabled = fH->hSong()->livePages[fH->hSong()->liveCur].bars * 2 > 64;
    d.run = [this] { doublePage(); };
    openMenu(*fH->hWindow(), {d}, SkPoint{fTwice->winRect().left(), fTwice->winRect().bottom() + 2});
  };
  fNext = bar->add<Label>("", 1, Label::Mut);
  fNext->width(96);  // the buttons beside it stay where they are
  bar->add<View>()->width(14);
  bar->add<Button>("◀", [this] { movePage(-1); })->tip = "Previous page";
  fPage = bar->add<Button>("A", [this] { pageMenu(); })->drop();
  fPage->onRightClick = [this] { pageMenu(); };
  fPage->tip = "The Live page: choose, add, rename or remove pages";
  bar->add<Button>("▶", [this] { movePage(1); })->tip = "Next page; after the last one a new page";
  bar->add<View>()->width(14);
  fPadsBtn = bar->add<Button>("Pads", [this] { pads = !pads; refresh(); if (onLook) onLook(); });
  fPadsBtn->tip = "8 pads per track, like steps on the Push. Off: the plain timeline for fine placing";
  bar->fit(1);
}

void LiveView::paint(SkCanvas* c, const Ctx& x) { c->drawRect(area(), fillP(x.th.chrome)); }  // also behind the view switch

int LiveView::now() const {
  const song::Song* S = fH->hSong();
  return nextBars ? nextBars : S ? S->livePages[S->liveCur].bars : 8;
}

static int stepped(int n, bool up) {
  if (up) return n * 2 <= 64 ? n * 2 : n;
  return n % 2 == 0 ? n / 2 : n;
}

void LiveView::refresh() {
  const song::Song* S = fH->hSong();
  if (!S) return;
  const int n = now();
  bool listed = false;
  for (auto& [b, bt] : fLen) { bt->setOn(b == n); listed |= b == n; }
  fHalf->setEnabled(stepped(n, false) != n);
  fTwice->setEnabled(stepped(n, true) != n);
  fNext->setText(nextPage == (int)S->livePages.size() ? "next: new page" : nextPage >= 0 && nextPage < (int)S->livePages.size() ? "next: page " + S->livePages[nextPage].title()
                 : nextBars ? "next: " + std::to_string(nextBars) : listed ? "" : std::to_string(n) + " bars");
  fPage->setText(S->livePages[S->liveCur].title());
  fPadsBtn->setOn(pads);
}

void LiveView::setBars(int b) {
  song::Song* S = fH->hSong();
  if (!S || b < 1 || b > 64) return;
  nextBars = b == S->livePages[S->liveCur].bars ? 0 : b;
  if (!fH->hPlaying()) apply(); else if (onLook) onLook();
  refresh();
}
void LiveView::stepBars(bool up) { setBars(stepped(now(), up)); }

void LiveView::movePage(int d) {
  song::Song* S = fH->hSong();
  if (!S) return;
  const int at = (nextPage >= 0 ? nextPage : S->liveCur) + d;
  if (at < 0) return;
  if (at >= (int)S->livePages.size()) {
    bool any = false;
    for (const song::Track& t : S->tracks) any |= !t.clips.empty();
    if (fH->hPlaying()) fH->hNotify("A new page can be added while stopped", 0);
    else if (!any) fH->hNotify("This page is still empty: put clips on it first", 0);
    else if (S->addLivePage()) fH->hLiveChanged();
    return;
  }
  nextPage = at == S->liveCur ? -1 : at;
  if (!fH->hPlaying()) apply(); else if (onLook) onLook();
  refresh();
}

bool LiveView::goPage(int i) {
  song::Song* S = fH->hSong();
  const int n = S ? (int)S->livePages.size() : 0;
  if (!S || i < 0 || i > n) return true;
  if (i == n && std::none_of(S->tracks.begin(), S->tracks.end(), [](const song::Track& t) { return !t.bus && !t.clips.empty(); })) return false;
  nextPage = i == S->liveCur ? -1 : i;
  if (!fH->hPlaying()) apply(); else if (onLook) onLook();
  refresh();
  return true;
}

void LiveView::doublePage() {
  song::Song* S = fH->hSong();
  if (!S) return;
  if (fH->hPlaying()) { fH->hNotify("Double page works while stopped", 0); return; }
  if (S->doubleLivePage()) fH->hLiveChanged();
}

void LiveView::apply() {
  song::Song* S = fH->hSong();
  const int b = std::exchange(nextBars, 0), p = std::exchange(nextPage, -1);
  if (!S || (!b && p < 0)) return;
  bool changed = b && S->setLiveBars(b);
  if (p >= 0 && p != S->liveCur && p < (int)S->livePages.size()) { S->setLivePage(p); changed = true; }
  else if (p >= 0 && p == (int)S->livePages.size()) changed |= S->addLivePage();
  if (changed) fH->hLiveChanged();
  refresh();
}

void LiveView::pageMenu() {
  song::Song* S = fH->hSong();
  if (!S || !fH->hWindow()) return;
  std::vector<MenuItem> m;
  for (int i = 0; i < (int)S->livePages.size(); ++i) {
    MenuItem it;
    it.label = "Page " + S->livePages[i].title();
    it.check = true;
    it.checked = i == S->liveCur;
    it.run = [this, i] { if (song::Song* s = fH->hSong()) movePage(i - (nextPage >= 0 ? nextPage : s->liveCur)); };
    m.push_back(it);
  }
  m.push_back({"-", {}});
  const bool pl = fH->hPlaying();
  auto edit = [&](const char* label, bool off, std::function<void()> run) {
    MenuItem it;
    it.label = label;
    it.disabled = off;
    it.run = std::move(run);
    m.push_back(it);
  };
  edit("New page", pl || S->livePages.size() >= 26, [this] { if (fH->hSong()->addLivePage()) fH->hLiveChanged(); });
  edit("Rename page…", false, [this] {
    askText(*fH->hWindow(), "Page name", fH->hSong()->livePages[fH->hSong()->liveCur].name, [this](const std::string& n) {
      if (fH->hSong()) { fH->hSong()->renameLivePage(n); fH->hEdited(false); refresh(); }
    });
  });
  edit("Double page (copy its clips)", pl || S->livePages[S->liveCur].bars * 2 > 64, [this] { doublePage(); });
  bool some = false;
  for (const song::Track& t : S->tracks) some |= !t.bus && !t.clips.empty();
  edit("Make a scene of this page", !some, [this] {
    song::Song* s = fH->hSong();
    int n = 0;
    const std::string title = s->livePages[s->liveCur].title();
    if (s->captureScene(0, s->liveBeats(), {}, "Live " + title, &n).empty()) return;
    fH->hEdited(false);
    fH->hNotify("New scene Live " + title + " in the Clips view, " + std::to_string(n) + (n == 1 ? " clip. " : " clips. ") + "Of several sounds on one track it holds the first.", 0);
  });
  edit("Remove page", pl || S->livePages.size() < 2, [this] { if (fH->hSong()->removeLivePage()) fH->hLiveChanged(); });
  openMenu(*fH->hWindow(), std::move(m), SkPoint{fPage->winRect().left(), fPage->winRect().bottom() + 2});
}

void LiveView::beatTo(double beat, bool playing) {
  // the pass end: the playhead went back to the start and a new length or page waits; stopped, it goes in at once
  if ((nextBars || nextPage >= 0) && (!playing || beat < fLast - 0.01)) apply();
  fLast = beat;
}

}  // namespace fn::ui
