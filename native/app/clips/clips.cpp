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
SkRect ClipsCanvas::newSceneRect() const { return SkRect::MakeXYWH(2, kHeadH + (float)rows().size() * (kCellH + kGap) - oy, kSceneW - 8, 26); }

ClipsCanvas::Hit ClipsCanvas::hit(SkPoint p) const {
  Hit h;
  song::Song* S = fH->hSong();
  if (!S) return h;
  auto C = cols();
  auto R = rows();
  if (p.y() < kHeadH) {
    for (size_t i = 0; i < C.size(); ++i) if (stopRect((int)i).contains(p.x(), p.y())) { h.k = K::Stop; h.col = (int)i; }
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
      const song::Clip* clip = S->ses.slot(t.id, sid);
      const song::LaunchState* st = fH->hLauncher().state(t.id);
      if (!clip) { roundRect(c, cr.makeInset(0.5f, 0.5f), 4, fillP(withAlpha(th.panel2, 0.5f))); continue; }
      const bool playing = st && st->playing == sid, queued = st && st->queued == sid;
      SkColor col = clip->midi ? t.color : th.dis;
      roundRect(c, cr, 4, fillP(withAlpha(col, playing ? 0.95f : queued ? 0.6f : 0.42f)));
      if (queued) roundRect(c, cr.makeInset(1, 1), 4, lineP(withAlpha(0xffffffff, 0.8f), 1.5f));
      miniNotes(c, cr.makeInset(6, 14).makeOffset(0, 4), *clip, withAlpha(playing ? 0xff0b0c10 : 0xffffffff, 0.75f));
      textAt(c, x, std::string(playing ? "■ " : "▶ ") + clipLabel(*clip), cr.left() + 6, cr.top() + 11, 10, playing ? 0xff0b0c10 : th.ink, false, true);
      if (!clip->midi) textAt(c, x, "audio", cr.right() - 34, cr.bottom() - 5, 9, th.mut);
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
    c->clipRect(SkRect::MakeXYWH(cr.left(), 0, kCellW - 30, kHeadH));
    textAt(c, x, t.name, cr.left() + 4, 19, 11.5f, th.ink, false, true);
    c->restore();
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

bool ClipsCanvas::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fH->hSong();
  if (!S) return false;
  auto C = cols();
  auto R = rows();
  const double now = fH->hBeat();
  song::Launcher& L = fH->hLauncher();
  L.transport = fH->hPlaying();
  // a slot dragged to another scene row of its track (Alt copies)
  if (fDragCol >= 0) {
    if (e.kind == PointerEvent::Move) {
      if (std::fabs(p.y() - fDown.y()) > 6) fDragging = true;
      return true;
    }
    if (e.kind == PointerEvent::Up) {
      int c = fDragCol, r = fDragRow;
      bool dragging = fDragging;
      fDragCol = fDragRow = -1;
      fDragging = false;
      Hit h = hit(p);
      const std::string tid = S->tracks[C[c]].id, from = S->ses.scenes[R[r]].id;
      if (dragging) {
        if (h.k == K::Cell && h.col == c && h.row != r) {
          if (S->moveSlot(tid, from, S->ses.scenes[R[h.row]].id, e.mods & kAlt)) fH->hEdited(false);
        } else if (h.k == K::Cell && h.col != c) fH->hNotify("A clip stays on its own track", 1);
        return true;
      }
      const song::Clip* clip = S->ses.slot(tid, from);
      if (clip && !L.launch(tid, from, now)) fH->hNotify(clip->midi ? "Could not launch this clip" : "Audio slots play in a later stage", 1);
      invalidate();
      return true;
    }
    return true;
  }
  if (e.kind != PointerEvent::Down) return e.kind == PointerEvent::Up;
  Hit h = hit(p);
  if (e.button == 1) {
    if (h.k == K::Cell) cellMenu(h.col, h.row, winPt(p));
    else if (h.k == K::Scene) sceneMenu(h.row, winPt(p));
    return true;
  }
  if (e.button != 0) return false;
  switch (h.k) {
    case K::Cell: {
      const song::Track& t = S->tracks[C[h.col]];
      const std::string sid = S->ses.scenes[R[h.row]].id;
      if (!S->ses.slot(t.id, sid)) { if (S->newSlotClip(t.id, sid, 4)) fH->hEdited(false); return true; }
      fDragCol = h.col; fDragRow = h.row; fDown = p; fDragging = false;  // launches on release unless it was dragged
      return true;
    }
    case K::Scene: {
      int n = L.launchScene(S->ses.scenes[R[h.row]].id, now);
      if (!n) fH->hNotify("This scene has no clips to launch", 1);
      invalidate();
      return true;
    }
    case K::Stop: L.stop(S->tracks[C[h.col]].id, now); invalidate(); return true;
    case K::NewScene: if (!S->addScene("").empty()) fH->hEdited(false); return true;
    default: return false;
  }
}

void ClipsCanvas::cellMenu(int col, int row, SkPoint at) {
  song::Song* S = fH->hSong();
  auto C = cols();
  auto R = rows();
  const song::Track& t = S->tracks[C[col]];
  const std::string tid = t.id, sid = S->ses.scenes[R[row]].id;
  const song::Clip* clip = S->ses.slot(tid, sid);
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; items.push_back(m); };
  ClipsHost* H = fH;
  if (!clip) {
    if (t.kind != "audio") add("New MIDI clip", [=] { if (H->hSong()->newSlotClip(tid, sid, 4)) H->hEdited(false); });
  } else {
    add("Launch", [=] { H->hLauncher().transport = H->hPlaying(); H->hLauncher().launch(tid, sid, H->hBeat()); });
    add("Stop this track", [=] { H->hLauncher().stop(tid, H->hBeat()); });
    add("Back to the song on this track", [=] { H->hLauncher().back(tid, H->hBeat()); });
    add("Rename…", [=] {
      askText(*H->hWindow(), "Rename clip", clip ? clipLabel(*clip) : "", [=](const std::string& v) { if (!v.empty() && H->hSong()->setSlotName(tid, sid, v)) H->hEdited(false); });
    });
    items.push_back({"-"});
    MenuItem len; len.label = "Loop length";
    for (double b : {1.0, 2.0, 4.0, 8.0, 16.0, 32.0}) {
      MenuItem m; m.label = std::to_string((int)b) + (b == 1 ? " beat" : " beats"); m.check = true; m.checked = std::fabs(clip->len - b) < 1e-6;
      m.run = [=] { if (H->hSong()->setSlotLen(tid, sid, b)) H->hEdited(false); };
      len.kids.push_back(m);
    }
    items.push_back(len);
    add("Clear slot", [=] { if (H->hSong()->clearSlot(tid, sid)) H->hEdited(false); }, true);
  }
  openMenu(*window(), items, at);
}

void ClipsCanvas::sceneMenu(int row, SkPoint at) {
  song::Song* S = fH->hSong();
  const std::string sid = S->ses.scenes[rows()[row]].id;
  ClipsHost* H = fH;
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; items.push_back(m); };
  add("Launch this scene", [=] { H->hLauncher().transport = H->hPlaying(); H->hLauncher().launchScene(sid, H->hBeat()); });
  add("Place in the song at the playhead", [=] { if (H->hSong()->placeScene(sid, H->hBeat())) H->hEdited(true); });
  add("Rename…", [=] {
    std::string cur;
    for (auto& sc : H->hSong()->ses.scenes) if (sc.id == sid) cur = sc.name;
    askText(*H->hWindow(), "Rename scene", cur, [=](const std::string& v) { if (!v.empty() && H->hSong()->renameScene(sid, v)) H->hEdited(false); });
  });
  add("Duplicate", [=] { if (!H->hSong()->duplicateScene(sid).empty()) H->hEdited(false); });
  add("Move up", [=] { if (H->hSong()->moveScene(sid, -1)) H->hEdited(false); });
  add("Move down", [=] { if (H->hSong()->moveScene(sid, 1)) H->hEdited(false); });
  add("Delete scene", [=] { if (H->hSong()->deleteScene(sid)) H->hEdited(false); }, true);
  openMenu(*window(), items, at);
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
    if (n) fH->hEdited(false); else fH->hNotify("Every section already has a scene", 0);
  });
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
  fCanvas = add<ClipsCanvas>(h);
}
void ClipsView::refresh() {
  if (fH->hSong()) fQ->setText(std::string("Quantise: ") + quantLabel(fH->hSong()->ses.q));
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
  float y = fH->hRowTop(track) - fH->hY0() + headH();
  return SkRect::MakeXYWH(6 + col * kColW, y + 2, kColW - 4, std::max(8.f, fH->hRowH(track) - 4));
}

void LoopDock::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  c->clipRect(bounds());
  const Theme& th = x.th;
  c->drawRect(bounds(), fillP(th.panel));
  song::Song* S = fH->hSong();
  auto D = dockScenes();
  c->drawRect(SkRect::MakeXYWH(0, 0, bounds().width(), headH()), fillP(th.panel2));
  textAt(c, x, "Loop dock  ⋯", 8, 24, 11, th.mut, false, true);
  if (!S) return;
  if (D.empty()) {
    c->save();
    c->clipRect(SkRect::MakeLTRB(0, headH(), bounds().width(), bounds().height()));
    textAt(c, x, "Right-click a clip,", 8, headH() + 22, 10, th.mut);
    textAt(c, x, "Park in the loop dock", 8, headH() + 36, 10, th.mut);
    c->restore();
  }
  c->save();
  c->clipRect(SkRect::MakeLTRB(0, headH(), bounds().width(), bounds().height()));
  for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
    const song::Track& t = S->tracks[ti];
    if (t.hidden || t.bus) continue;
    const song::LaunchState* st = fH->hLauncher().state(t.id);
    for (size_t k = 0; k < D.size(); ++k) {
      const std::string sid = S->ses.scenes[D[k]].id;
      const song::Clip* clip = S->ses.slot(t.id, sid);
      SkRect r = cellRect((int)ti, (int)k);
      if (r.bottom() < headH() || r.top() > bounds().height()) continue;
      if (!clip) { roundRect(c, r, 3, fillP(withAlpha(th.panel2, 0.6f))); continue; }
      const bool playing = st && st->playing == sid, queued = st && st->queued == sid;
      roundRect(c, r, 3, fillP(withAlpha(t.color, playing ? 0.95f : queued ? 0.6f : 0.4f)));
      miniNotes(c, r.makeInset(3, 3), *clip, withAlpha(playing ? 0xff0b0c10 : 0xffffffff, 0.8f));
    }
  }
  c->restore();
  c->drawRect(SkRect::MakeXYWH(0, headH() - 1, bounds().width(), 1), fillP(th.line));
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
  c->clipRect(SkRect::MakeLTRB(0, headH(), bounds().width(), bounds().height()));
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
  if (p.y() < headH()) { headMenu(winPt(p)); return true; }
  auto D = dockScenes();
  for (size_t ti = 0; ti < S->tracks.size(); ++ti) {
    if (S->tracks[ti].hidden || S->tracks[ti].bus) continue;
    for (size_t k = 0; k < D.size(); ++k) {
      if (!cellRect((int)ti, (int)k).contains(p.x(), p.y())) continue;
      const std::string tid = S->tracks[ti].id, sid = S->ses.scenes[D[k]].id;
      if (!S->ses.slot(tid, sid)) return true;
      if (e.button == 1) { cellMenu((int)ti, (int)k, winPt(p)); return true; }
      song::Launcher& L = fH->hLauncher();
      L.transport = fH->hPlaying();
      const song::LaunchState* st = L.state(tid);
      if (st && (st->playing == sid || st->queued == sid)) L.back(tid, fH->hBeat());   // a click on a playing loop hands the track back
      else if (!L.launch(tid, sid, fH->hBeat())) fH->hNotify("Could not launch this loop", 1);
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
