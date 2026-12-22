// Fortuan Native (task NUI stage 11): Clips view, loop dock and Live view (see clips.h).
#include "clips/clips.h"

#include <algorithm>
#include <cmath>
#include <memory>

#include "arrange/draw_util.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::ui {
namespace {
const char* quantLabel(double q) {
  if (q == 0) return "Now";
  if (q < 0) return "1 beat";
  if (q == 1) return "1 bar";
  if (q == 2) return "2 bars";
  return "4 bars";
}
std::string clipLabel(const song::Clip& c) { return c.name.empty() ? "Clip" : c.name; }
void roundRect(SkCanvas* c, SkRect r, float rad, const SkPaint& p) { c->drawRoundRect(r, rad, rad, p); }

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
  auto box = std::make_unique<Box>(Box::Panel, 6, true);
  Box* b = box.get();
  b->padding(14).gap(8);
  b->width(300);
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
    for (size_t i = 0; i < S->ses.scenes.size(); ++i) if (!song::Session::isDock(S->ses.scenes[i])) r.push_back((int)i);
  return r;
}
SkRect ClipsCanvas::cellRect(int col, int row) const {
  return SkRect::MakeXYWH(kSceneW + col * (kCellW + kGap) - ox, kHeadH + row * (kCellH + kGap) - oy, kCellW, kCellH);
}
SkRect ClipsCanvas::sceneRect(int row) const { return SkRect::MakeXYWH(2, kHeadH + row * (kCellH + kGap) - oy, kSceneW - 8, kCellH); }
SkRect ClipsCanvas::stopRect(int col) const { return SkRect::MakeXYWH(kSceneW + col * (kCellW + kGap) - ox + kCellW - 26, 4, 22, 22); }
SkRect ClipsCanvas::backRect(int col) const { return stopRect(col).makeOffset(-25, 0); }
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
      h.k = stopRect((int)i).contains(p.x(), p.y()) ? K::Stop : fH->hLauncher().state(S->tracks[C[i]].id) && backRect((int)i).contains(p.x(), p.y()) ? K::Back : K::Head;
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
  c->clipRect(bounds());
  const Theme& th = x.th;
  c->drawRect(bounds(), fillP(th.bg));
  song::Song* S = fH->hSong();
  if (!S) { textAt(c, x, "Open a song to see its clip slots", 20, 40, 13, th.mut); return; }
  auto C = cols();
  auto R = rows();
  // cells
  c->save();
  c->clipRect(SkRect::MakeLTRB(kSceneW, kHeadH, bounds().width(), bounds().height()));
  for (size_t r = 0; r < R.size(); ++r) {
    const std::string sid = S->ses.scenes[R[r]].id;
    for (size_t k = 0; k < C.size(); ++k) {
      SkRect cr = cellRect((int)k, (int)r);
      if (cr.right() < kSceneW || cr.left() > bounds().width() || cr.bottom() < kHeadH || cr.top() > bounds().height()) continue;
      const song::Track& t = S->tracks[C[k]];
      const song::SlotClip* clip = S->ses.slot(t.id, sid);
      const song::LaunchState* st = fH->hLauncher().state(t.id);
      const bool picked = t.id == selTrack && sid == selScene, over = fDragging && (int)k == fOverCol && (int)r == fOverRow;
      struct Ring {  // the selected slot, and the slot a dragged clip would land in
        SkCanvas* c; SkRect r; bool on; SkColor col;
        ~Ring() { if (on) { SkPaint p = lineP(col, 2); p.setAntiAlias(true); c->drawRoundRect(r, 4, 4, p); } }
      } ring{c, cr.makeInset(1, 1), picked || over, over ? withAlpha(0xffffffff, 0.8f) : th.accent};
      if (!clip) { roundRect(c, cr.makeInset(0.5f, 0.5f), 4, fillP(withAlpha(th.panel2, 0.5f))); continue; }
      const bool playing = st && st->playing == sid, queued = st && st->queued == sid;
      SkColor col = clip->midi ? t.color : th.dis;
      roundRect(c, cr, 4, fillP(withAlpha(col, playing ? 0.95f : queued ? 0.6f : 0.42f)));
      if (queued) roundRect(c, cr.makeInset(1, 1), 4, lineP(withAlpha(0xffffffff, 0.8f), 1.5f));
      miniNotes(c, cr.makeInset(6, 14).makeOffset(0, 4), *clip, withAlpha(playing ? 0xff0b0c10 : 0xffffffff, 0.75f));
      textAt(c, x, std::string(playing ? "■ " : "▶ ") + clipLabel(*clip), cr.left() + 6, cr.top() + 11, 10, playing ? 0xff0b0c10 : th.ink, false, true);
      if (!clip->midi) textAt(c, x, "audio", cr.right() - 34, cr.bottom() - 5, 9, th.mut);
      const std::string tag = std::string(clip->press == "hold" ? "G" : clip->press == "tog" ? "T" : "") + (clip->then.empty() && clip->orThen.empty() ? "" : "→");
      if (!tag.empty()) textAt(c, x, tag, cr.right() - 6 - textW(x, tag, 9.5f), cr.top() + 11, 9.5f, playing ? 0xff0b0c10 : th.ink);
    }
  }
  if (fDragging && fDragCol >= 0 && fDragRow < (int)R.size()) {  // the clip in hand
    const song::Track& t = S->tracks[C[fDragCol]];
    if (const song::Clip* k = S->ses.slot(t.id, S->ses.scenes[R[fDragRow]].id)) {
      SkRect g = SkRect::MakeXYWH(fAt.x() - kCellW / 2, fAt.y() - kCellH / 2, kCellW, kCellH).makeInset(3, 3);
      roundRect(c, g, 4, fillP(withAlpha(t.color, 0.75f)));
      textAt(c, x, clipLabel(*k), g.left() + 8, g.centerY() + 4, 11, 0xffffffff, false, true);
    }
  }
  c->restore();
  // scene labels (left, sticky) and the "+ scene" row
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, kHeadH, kSceneW, bounds().height()));
  c->drawRect(SkRect::MakeLTRB(0, kHeadH, kSceneW, bounds().height()), fillP(th.chrome));
  for (size_t r = 0; r < R.size(); ++r) {
    SkRect sr = sceneRect((int)r);
    roundRect(c, sr, 4, fillP(th.panel));
    textAt(c, x, "▶", sr.left() + 8, sr.centerY() + 4, 11, th.accent);
    textAt(c, x, S->ses.scenes[R[r]].name, sr.left() + 26, sr.centerY() + 4, 11.5f, th.ink, false, true);
    if (S->ses.scenes[R[r]].keep) textAt(c, x, "+", sr.right() - 14, sr.centerY() + 4, 11, th.mut);  // the other tracks play on
  }
  SkRect ns = newSceneRect();
  roundRect(c, ns, 4, lineP(th.line));
  textAt(c, x, "+ New scene", ns.left() + 12, ns.centerY() + 4, 11, th.mut);
  c->restore();
  // header (sticky): track names and stop buttons
  c->save();
  c->clipRect(SkRect::MakeLTRB(kSceneW, 0, bounds().width(), kHeadH));
  c->drawRect(SkRect::MakeLTRB(0, 0, bounds().width(), kHeadH), fillP(th.chrome));
  for (size_t k = 0; k < C.size(); ++k) {
    const song::Track& t = S->tracks[C[k]];
    SkRect cr = cellRect((int)k, 0);
    c->drawRect(SkRect::MakeXYWH(cr.left(), 30, kCellW, 3), fillP(t.color));
    c->save();
    const bool off = fH->hLauncher().state(t.id) != nullptr;  // on the launcher, its song clips are silent
    c->clipRect(SkRect::MakeXYWH(cr.left(), 0, kCellW - (off ? 55 : 30), kHeadH));
    textAt(c, x, t.name, cr.left() + 4, 19, 11.5f, C[k] == fH->hSelTrack() ? th.accent : th.ink, false, true);
    c->restore();
    if (off) {
      SkRect b = backRect((int)k);
      roundRect(c, b, 4, fillP(0xffd9822b));
      textAt(c, x, "↩", b.centerX() - textW(x, "↩", 12) / 2, b.centerY() + 4, 12, 0xff160c02);
    }
    SkRect sr = stopRect((int)k);
    roundRect(c, sr, 4, fillP(th.panel2));
    c->drawRect(SkRect::MakeXYWH(sr.centerX() - 4, sr.centerY() - 4, 8, 8), fillP(th.ink));
  }
  c->restore();
  c->drawRect(SkRect::MakeLTRB(0, 0, kSceneW, kHeadH), fillP(th.chrome));
  textAt(c, x, "Scenes", 12, 26, 12, th.mut, false, true);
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
  c->clipRect(SkRect::MakeLTRB(kSceneW, kHeadH, bounds().width(), bounds().height()));
  lines([&](const SkRect& r) { c->drawRect(r, fillP(0xff0b0c10)); });
}

void ClipsCanvas::beatTo(double) {
  song::Song* S = fH->hSong();
  if (!S) return;
  std::string st = launchState(*S, fH->hLauncher());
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
void ClipsCanvas::newClip(const std::string& track, const std::string& scene) {
  if (!fH->hSong()->newSlotClip(track, scene, 4)) { fH->hNotify("Empty MIDI clips go on instrument tracks. Copy an audio clip in from the arrangement instead.", 0); return; }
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
    else if (h.k == K::Head || h.k == K::Stop || h.k == K::Back) headMenu(h.col, winPt(p));
    else emptyMenu(winPt(p));
    return true;
  }
  if (e.button != 0) return false;
  switch (h.k) {
    case K::Cell: {
      const std::string tid = S->tracks[C[h.col]].id, sid = S->ses.scenes[R[h.row]].id;
      const song::SlotClip* clip = S->ses.slot(tid, sid);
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
    case K::Head: fH->hSelectTrack(C[h.col]); invalidate(); return true;
    case K::NewScene: if (!S->addScene("").empty()) fH->hEdited(false); return true;
    default: return false;
  }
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
  const SkRect r = cellRect(col, row);
  if (r.left() < kSceneW) ox -= kSceneW - r.left(); else if (r.right() > bounds().width()) ox += r.right() - bounds().width();
  if (r.top() < kHeadH) oy -= kHeadH - r.top(); else if (r.bottom() > bounds().height()) oy += r.bottom() - bounds().height();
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
double barOf(double beat) { return std::floor(beat / 4 + 1e-6) * 4; }
std::string barName(double beat) { return "bar " + std::to_string((int)std::lround(beat / 4) + 1); }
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
      const double b = barOf(H->hBeat());
      if (H->hSong()->placeSlot(tid, sid, b)) { H->hEdited(true); H->hNotify("Placed " + name + " at " + barName(b) + ".", 1); }
    });
    m.add("Duplicate into the next scene", [=, this] { std::string to = H->hSong()->duplicateSlotNext(tid, sid); if (!to.empty()) { H->hEdited(false); select(tid, to); } });
    m.add("Rename…", [=] {
      askText(*H->hWindow(), "Rename clip", name, [=](const std::string& v) { if (!v.empty() && H->hSong()->setSlotName(tid, sid, v)) H->hEdited(false); });
    });
    m.add("Replace with the selected arrangement clip", take, from.empty());
    MenuItem len; len.label = "Loop length";
    for (double b : {1.0, 2.0, 4.0, 8.0, 16.0, 32.0}) {
      MenuItem k; k.label = std::to_string((int)b) + (b == 1 ? " beat" : " beats"); k.check = true; k.checked = std::fabs(clip->len - b) < 1e-6;
      k.run = [=] { if (H->hSong()->setSlotLen(tid, sid, b)) H->hEdited(false); };
      len.kids.push_back(k);
    }
    m.items.push_back(len);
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
    const double b = barOf(H->hBeat());
    if (H->hSong()->placeScene(sid, b)) { H->hEdited(true); H->hNotify("Placed the scene at " + barName(b) + ".", 1); } else H->hNotify("This scene has no clips yet.", 0);
  });
  m.add("Rename…", [=] {
    std::string cur;
    for (auto& s : H->hSong()->ses.scenes) if (s.id == sid) cur = s.name;
    askText(*H->hWindow(), "Rename scene", cur, [=](const std::string& v) { if (!v.empty() && H->hSong()->renameScene(sid, v)) H->hEdited(false); });
  });
  m.add("Duplicate", [=] { if (!H->hSong()->duplicateScene(sid).empty()) H->hEdited(false); });
  m.add("Move up", [=] { if (H->hSong()->moveScene(sid, -1)) H->hEdited(false); }, row == 0);
  m.add("Move down", [=] { if (H->hSong()->moveScene(sid, 1)) H->hEdited(false); }, row + 1 >= (int)R.size());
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
std::string lengthLabel(double beats) {
  const double b = beats / 4;
  if (std::fabs(b - std::round(b)) < 1e-6) return std::to_string((int)std::lround(b)) + (std::lround(b) == 1 ? " bar" : " bars");
  char t[32];
  std::snprintf(t, sizeof t, "%.4g beats", beats);
  return t;
}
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
    Button* b = add<Button>(o[1], [this, k] { set("pm", k == "re" ? fm::Value() : fm::Value::str(k)); });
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
  });
  quant->tip = "This clip's own launch quantise";
  then = add<Button>("Then: Keep looping", [this] { actionMenu(false); });
  then->tip = "What happens after the clip has played";
  chance = add<NumberField>(100, 0, 100, "%", 0);
  chance->step = 5;
  chance->tip = "Chance of the first action; otherwise the second one happens";
  chance->onChange = [this](double v) { setFollow(nullptr, nullptr, v, -1); };
  orThen = add<Button>("Else: Keep looping", [this] { actionMenu(true); });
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
  fLen->setText(lengthLabel(k->len));
  quant->setText(std::string("Quantise: ") + (k->q == song::SlotClip::kGlobalQ ? "Global" : quantLabel(k->q)));
  then->setText(std::string("Then: ") + actionLabel(k->then));
  orThen->setText(std::string("Else: ") + actionLabel(k->orThen));
  if (!chance->editing()) chance->setValue(k->chance);
  if (!loops->editing()) loops->setValue(k->loops);
  notes->setHidden(!k->midi);
}

ClipsView::ClipsView(ClipsHost* h) : fH(h) {
  grow();
  View* bar = add<Box>(Box::Chrome);
  bar->row().alignItems(1).padding(4, 10).gap(8);
  bar->height(38);
  fQ = bar->add<Button>("Quantise: 1 bar", [this] {
    std::vector<MenuItem> items;
    for (double q : {0.0, -1.0, 1.0, 2.0, 4.0}) {
      MenuItem m; m.label = quantLabel(q); m.check = true; m.checked = fH->hSong() && fH->hSong()->ses.q == q;
      m.run = [this, q] { if (fH->hSong() && fH->hSong()->setQuant(q)) { fH->hEdited(false); } };
      items.push_back(m);
    }
    SkRect r = fQ->winRect();
    openMenu(*fH->hWindow(), items, {r.left(), r.bottom() + 2});
  });
  fQ->tip = "When a launched clip starts";
  bar->add<Button>("+ Scene", [this] { if (fH->hSong() && !fH->hSong()->addScene("").empty()) fH->hEdited(false); })->tip = "Add a scene row";
  bar->add<Button>("Scenes from sections", [this] {
    if (!fH->hSong()) return;
    int n = fH->hSong()->scenesFromSections();
    if (n) fH->hEdited(false); else fH->hNotify("This song has no sections yet. Add sections, or use + Scene.", 0);
  })->tip = "One new scene per section of the song, with its clips";
  bar->add<Button>("Capture", [this] { fH->hCommand("ses.capture"); })->tip = "A new scene from the clips selected in the arrangement, or the section at the playhead";
  bar->add<Button>("Stop all", [this] { fH->hLauncher().stopAll(fH->hBeat()); fCanvas->invalidate(); })->tip = "Stop every launched clip";
  bar->add<Button>("Back to arrangement", [this] { fH->hLauncher().backAll(fH->hBeat()); fCanvas->invalidate(); })->tip = "Every track plays its song clips again";
  fRec = bar->add<Button>("Record to song", [this] { fH->hCommand("ses.record"); fRec->setOn(fH->hCommandOn("ses.record")); });
  fRec->tip = "While it is lit, every clip you launch is written into the arrangement when you stop";
  auto canvas = std::make_unique<ClipsCanvas>(h);
  fBox = add<ClipBox>(h, canvas.get());
  fCanvas = canvas.get();
  addChild(std::move(canvas));
  fCanvas->onSelect = [this] { fBox->sync(); };
}
void ClipsView::refresh() {
  if (fH->hSong()) fQ->setText(std::string("Quantise: ") + quantLabel(fH->hSong()->ses.q));
  fRec->setOn(fH->hCommandOn("ses.record"));
  fBox->sync();
  fCanvas->dataChanged();
}

// ================================================================================================== Loop dock

std::vector<int> LoopDock::dockScenes() const {
  std::vector<int> r;
  if (song::Song* S = fH->hSong())
    for (size_t i = 0; i < S->ses.scenes.size(); ++i) if (song::Session::isDock(S->ses.scenes[i])) r.push_back((int)i);
  return r;
}
float LoopDock::wantedWidth() const { return std::min(260.f, 14.f + std::max<size_t>(2, dockScenes().size()) * kColW); }
SkRect LoopDock::cellRect(int track, int col) const {
  float y = fH->hRowTop(track) - fH->hY0() + kHead;
  return SkRect::MakeXYWH(6 + col * kColW, y + 2, kColW - 4, std::max(8.f, fH->hRowH(track) - 4));
}

void LoopDock::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  c->clipRect(bounds());
  const Theme& th = x.th;
  c->drawRect(bounds(), fillP(th.panel));
  song::Song* S = fH->hSong();
  auto D = dockScenes();
  c->drawRect(SkRect::MakeXYWH(0, 0, bounds().width(), kHead), fillP(th.panel2));
  textAt(c, x, "Loop dock  ⋯", 8, 24, 11, th.mut, false, true);
  if (!S) return;
  if (D.empty()) {
    c->save();
    c->clipRect(SkRect::MakeLTRB(0, kHead, bounds().width(), bounds().height()));
    textAt(c, x, "Right-click a clip,", 8, kHead + 22, 10, th.mut);
    textAt(c, x, "Park in the loop dock", 8, kHead + 36, 10, th.mut);
    c->restore();
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, kHead, bounds().width(), bounds().height()));
  for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
    const song::Track& t = S->tracks[ti];
    if (t.hidden || t.bus) continue;
    const song::LaunchState* st = fH->hLauncher().state(t.id);
    for (size_t k = 0; k < D.size(); ++k) {
      const std::string sid = S->ses.scenes[D[k]].id;
      const song::Clip* clip = S->ses.slot(t.id, sid);
      SkRect r = cellRect((int)ti, (int)k);
      if (r.bottom() < kHead || r.top() > bounds().height()) continue;
      if (!clip) { roundRect(c, r, 3, fillP(withAlpha(th.panel2, 0.6f))); continue; }
      const bool playing = st && st->playing == sid, queued = st && st->queued == sid;
      roundRect(c, r, 3, fillP(withAlpha(t.color, playing ? 0.95f : queued ? 0.6f : 0.4f)));
      miniNotes(c, r.makeInset(3, 3), *clip, withAlpha(playing ? 0xff0b0c10 : 0xffffffff, 0.8f));
    }
  }
  c->restore();
  c->drawRect(SkRect::MakeXYWH(0, kHead - 1, bounds().width(), 1), fillP(th.line));
}

void LoopDock::lines(const std::function<void(const SkRect&)>& f) const {
  song::Song* S = fH->hSong();
  if (!S) return;
  const double beat = fH->hBeat();
  auto D = dockScenes();
  for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
    const song::Track& t = S->tracks[ti];
    if (t.hidden || t.bus) continue;
    const song::LaunchState* st = fH->hLauncher().state(t.id);
    if (!st || st->playing.empty() || beat < st->since) continue;
    for (size_t k = 0; k < D.size(); ++k) {
      if (S->ses.scenes[D[k]].id != st->playing) continue;
      const song::Clip* clip = S->ses.slot(t.id, st->playing);
      if (!clip || clip->len <= 0) continue;
      const SkRect r = cellRect((int)ti, (int)k);
      const float at = (float)(std::fmod(beat - st->since, clip->len) / clip->len);
      f(SkRect::MakeXYWH(LinePos::snap(this, r.left() + at * (r.width() - 1)), r.top(), 1.5f, r.height()));
    }
  }
}

void LoopDock::paintOverlay(SkCanvas* c, const Ctx& x) {
  c->clipRect(SkRect::MakeLTRB(0, kHead, bounds().width(), bounds().height()));
  lines([&](const SkRect& r) { c->drawRect(r, fillP(0xff0b0c10)); });
}

void LoopDock::beatTo(double) {
  song::Song* S = fH->hSong();
  if (!S) return;
  std::string st = launchState(*S, fH->hLauncher());
  if (st != fLines.state) { fLines.state.swap(st); invalidate(); }
  if (linesMoved(this, fLines, [this](auto& f) { lines(f); })) overlayMoved();
}

bool LoopDock::scroll(const ScrollEvent& e, SkPoint) { fH->hScrollY(e.dy); return true; }

bool LoopDock::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down) return e.kind == PointerEvent::Up;
  song::Song* S = fH->hSong();
  if (!S) return false;
  if (p.y() < kHead) { headMenu(winPt(p)); return true; }
  auto D = dockScenes();
  for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
    if (S->tracks[ti].hidden || S->tracks[ti].bus) continue;
    for (size_t k = 0; k < D.size(); ++k) {
      if (!cellRect((int)ti, (int)k).contains(p.x(), p.y())) continue;
      const std::string tid = S->tracks[ti].id, sid = S->ses.scenes[D[k]].id;
      if (!S->ses.slot(tid, sid)) return true;
      if (e.button == 1) { cellMenu((int)ti, (int)k, winPt(p)); return true; }
      if (!fH->hPress(tid, sid)) fH->hNotify("Could not launch this loop", 1);
      invalidate();
      return true;
    }
  }
  return false;
}

void LoopDock::cellMenu(int track, int col, SkPoint at) {
  song::Song* S = fH->hSong();
  const std::string tid = S->tracks[track].id, sid = S->ses.scenes[dockScenes()[col]].id;
  ClipsHost* H = fH;
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; items.push_back(m); };
  add("Hand back to the song", [=] { H->hLauncher().back(tid, H->hBeat()); });
  MenuItem len; len.label = "Loop length";
  for (double b : {1.0, 2.0, 4.0, 8.0, 16.0}) {
    MenuItem m; m.label = std::to_string((int)b) + (b == 1 ? " beat" : " beats");
    m.run = [=] { if (H->hSong()->setSlotLen(tid, sid, b)) H->hEdited(false); };
    len.kids.push_back(m);
  }
  items.push_back(len);
  add("Remove from the dock", [=] { if (H->hSong()->clearSlot(tid, sid)) H->hEdited(false); }, true);
  openMenu(*window(), items, at);
}

void LoopDock::headMenu(SkPoint at) {
  ClipsHost* H = fH;
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; items.push_back(m); };
  add("Stop all loops", [=] { H->hLauncher().stopAll(H->hBeat()); });
  add("All tracks back to the song", [=] { H->hLauncher().backAll(H->hBeat()); });
  add("Empty the loop dock", [=] {
    song::Song* S = H->hSong();
    std::vector<std::string> ids;
    for (auto& sc : S->ses.scenes) if (song::Session::isDock(sc)) ids.push_back(sc.id);
    for (auto& id : ids) S->deleteScene(id);
    H->hEdited(false);
  }, true);
  openMenu(*window(), items, at);
}

// ================================================================================================== Live view

int LivePads::column(double beat) const {
  if (beat < pageStart() || beat >= pageEnd()) return -1;
  return std::clamp(int((beat - pageStart()) / (pageEnd() - pageStart()) * 8), 0, 7);
}
bool LivePads::hasContent(int track, int pad) const {
  song::Song* S = fH->hSong();
  if (!S || track < 0 || track >= (int)S->tracks.size()) return false;
  double a = pageStart() + pad * (pageEnd() - pageStart()) / 8, b = a + (pageEnd() - pageStart()) / 8;
  for (const song::Clip& k : S->tracks[track].clips)
    if (!k.mute && k.start < b - 1e-9 && k.start + k.len > a + 1e-9) return true;
  return false;
}

void LivePads::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());
  const Theme& th = x.th;
  c->drawRect(bounds(), fillP(th.bg));
  textAt(c, x, "Live", bounds().width() / 2 - 40, 58, 44, withAlpha(th.ink, 0.07f), false, true);
  song::Song* S = fH->hSong();
  if (!S) return;
  const float nameW = 170, top = 74, rh = 36, gap = 5;
  const float pw = std::max(10.f, (bounds().width() - nameW - 24 - 7 * gap) / 8);
  const int col = column(fH->hBeat());
  float y = top - oy;
  for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
    const song::Track& t = S->tracks[ti];
    if (t.bus) continue;
    if (y + rh >= top - 2 && y < bounds().height()) {
      c->drawRect(SkRect::MakeXYWH(12, y + 4, 4, rh - 8), fillP(t.color));
      textAt(c, x, t.name, 24, y + rh / 2 + 4, 12, th.ink, false, true);
      for (int j = 0; j < 8; ++j) {
        SkRect pr = SkRect::MakeXYWH(nameW + j * (pw + gap), y + 2, pw, rh - 4);
        const bool has = hasContent((int)ti, j), now = j == col && fH->hPlaying();
        float a = has ? (now ? 1.0f : 0.3f) : (now ? 0.22f : 0.07f);
        roundRect(c, pr, 4, fillP(withAlpha(has ? t.color : th.ink, a)));
      }
    }
    y += rh;
  }
}
bool LivePads::scroll(const ScrollEvent& e, SkPoint) { oy = std::max(0.f, oy - e.dy); invalidate(); return true; }
void LivePads::beatTo(double beat) {
  int col = fH->hPlaying() ? column(beat) : -1;
  if (col == fLastCol) return;
  fLastCol = col;
  invalidate();  // 8 pads per track change brightness; the whole view is small
}

LiveView::LiveView(ClipsHost* h) : fH(h) {
  grow();
  View* bar = add<Box>(Box::Chrome);
  bar->row().alignItems(1).padding(4, 10).gap(6);
  bar->height(38);
  bar->add<Label>("Page length (bars)", 1, Label::Mut);
  for (int b : {1, 2, 4, 8, 16, 32}) {
    Button* bt = bar->add<Button>(std::to_string(b), [this, b] { setBars(b, fH->hBeat(), fH->hPlaying()); });
    bt->tip = "Loop this many bars; while playing the change waits for the pass end";
    fLen.push_back(bt);
  }
  bar->add<View>()->width(14);
  bar->add<Button>("◀", [this] { movePage(-1); })->tip = "Previous page";
  fPageLbl = bar->add<Label>("A", 3, Label::Ink, 600);
  bar->add<Button>("▶", [this] { movePage(1); })->tip = "Next page";
  fPads = add<LivePads>(h);
  fPads->bars = 4;
  for (size_t i = 0; i < fLen.size(); ++i) fLen[i]->setOn(i == 2);
}

void LiveView::applyLoop() {
  if (!fOn) return;
  fH->hEngineLoop(true, fPads->pageStart(), fPads->pageEnd());
  fPads->invalidate();
}
void LiveView::setBars(int b, double beatNow, bool playing) {
  if (b == fPads->bars && !fPads->pending) return;
  if (playing && fOn) { fPads->pending = b; }
  else {
    double start = fPads->pageStart();
    fPads->bars = b;
    fPads->page = std::max(0, (int)std::floor(start / (b * 4.0) + 1e-9));
    fPads->pending = 0;
    applyLoop();
  }
  for (size_t i = 0; i < fLen.size(); ++i) fLen[i]->setOn((int)std::lround(std::pow(2, i)) == (fPads->pending ? fPads->pending : fPads->bars));
  (void)beatNow;
}
void LiveView::movePage(int d) {
  fPads->page = std::max(0, std::min(25, fPads->page + d));
  fPageLbl->setText(std::string(1, char('A' + fPads->page)));
  applyLoop();
}
void LiveView::activate() { fOn = true; applyLoop(); }
void LiveView::deactivate() { fOn = false; fPads->pending = 0; fH->hRestoreLoop(); }
void LiveView::beatTo(double beat, bool playing) {
  if (!fOn) return;
  // the pass end: the playhead wrapped (or reached the page end) and a new length waits
  if (fPads->pending && playing && (beat < fLast - 0.01 || beat >= fPads->pageEnd())) {
    int b = fPads->pending;
    fPads->pending = 0;
    setBars(b, beat, false);
  }
  fLast = beat;
  fPads->beatTo(beat);
}

}  // namespace fn::ui
