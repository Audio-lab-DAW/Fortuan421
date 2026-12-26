// Fortuan Native: where the things a tutorial speaks of stand on the screen (runner.h). Everything is looked up anew each time:
// the user scrolls, zooms and opens other panels while a tutorial runs.
#include "arrange/sections.h"
#include "core/ui/win_tab.h"
#include "devices/dock.h"
#include "devices/panel.h"
#include "devices/browser.h"
#include "devices/quick_add.h"
#include "lessons/guide.h"
#include "lessons/runner.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"

namespace fn::lessons {

namespace {
SkRect toWin(const ui::View* v, const SkRect& r) {
  const SkRect w = v->winRect();
  const float k = v->winScale();
  return SkRect::MakeXYWH(w.left() + r.left() * k, w.top() + r.top() * k, r.width() * k, r.height() * k);
}
bool shown(const ui::View* v) {
  if (!v || !v->window()) return false;
  for (const ui::View* p = v; p; p = p->parent()) if (p->hidden()) return false;
  return true;
}
// what of a piece of a view can be seen: not scrolled out of the views that clip it, and inside the window
SkRect seen(const ui::View* v, SkRect r) {
  if (!shown(v)) return SkRect::MakeEmpty();
  for (const ui::View* p = v; p; p = p->parent())
    if (p->clips && !r.intersect(p->winArea())) return SkRect::MakeEmpty();
  const SkSize s = v->window()->size();
  return r.intersect(SkRect::MakeWH(s.width(), s.height())) && r.width() >= 3 && r.height() >= 3 ? r : SkRect::MakeEmpty();
}
bool knobIn(Runner& R, ui::View* v, const std::string& pid, SkRect& out) {
  if (v->hidden()) return false;
  std::vector<ui::View::KnobSpot> spots;
  v->knobSpots(spots);
  for (auto& s : spots)
    if (s.pid == pid) if (const SkRect r = seen(v, toWin(v, s.r)); !r.isEmpty()) { out = r; return true; }
  for (auto& k : v->children()) if (knobIn(R, k.get(), pid, out)) return true;
  return false;
}
std::string pidTrackOf(const std::string& pid) { return song::pidTrack(pid); }
}  // namespace

ui::View* findView(ui::View* top, const std::function<bool(ui::View*)>& is) {
  if (!top || top->hidden()) return nullptr;
  if (is(top)) return top;
  for (auto& k : top->children()) if (ui::View* v = findView(k.get(), is)) return v;
  return nullptr;
}

SkRect viewRect(Runner&, const ui::View* v) { return shown(v) ? seen(v, v->winRect()) : SkRect::MakeEmpty(); }

Place barPlace(Runner& R, const char* id) {
  Place p;
  if (const ui::BarControl* c = R.A()->findControl(id)) p.r = viewRect(R, c->view);
  return p;
}

Place headPlace(Runner& R, int track, int button) {
  Place p;
  const ui::ArrHeaders* H = R.A()->headers();
  if (track < 0 || !H) return p;
  SkRect r = button < 0 ? H->nameRect(track) : H->buttonRect(track, button);
  if (r.isEmpty()) r = H->card(track);
  p.r = seen(H, toWin(H, r));
  return p;
}

namespace {
// the rows of a list in a window: this one when it is in sight, else its search field and what to type there
void inList(Runner& R, Place& p, const dev::BrowseList* L, const ui::TextField* find, const std::string& name) {
  for (int i = 0; L && i < (int)L->count(); ++i)
    if (const dev::BrowseItem* it = L->at(i); it && it->name == name)
      if (const SkRect r = seen(L, toWin(L, L->row(i))); r.height() > 20) { p.r = r; return; }
  p.r = viewRect(R, find);
  p.type = name;
}
}  // namespace

Place addFxPlace(Runner& R, int track, const char* type) {
  const dev::DeviceDef* d = dev::Catalog::get().fx(type);
  if (d)
    for (ui::View* l : R.app.ui().layers())
      if (l->describe() == "quick add") {
        const dev::QuickAdd* q = static_cast<const dev::QuickAdd*>(l);
        Place p;
        inList(R, p, q->list(), q->searchField(), d->name);
        p.around = q->winRect();
        return p;
      }
  return devicePlace(R, track, "", false);
}

Place menuPlace(Runner& R, Place base, const std::vector<std::string>& rows) {
  Place p;
  for (auto& row : rows)  // the last one that shows: it stands in the submenu of the one before
    for (ui::View* l : R.app.ui().layers()) {
      if (l == R.guide || R.app.ui().isNotice(l)) continue;
      const SkRect r = viewRect(R, findView(l, [&](ui::View* v) { return v != l && v->describe() == row || (row.size() > 9 && v->describe().rfind(row, 0) == 0); }));
      if (r.isEmpty()) continue;
      p.r = r;
      if (p.around.isEmpty()) p.around = l->winRect(); else p.around.join(l->winRect());
    }
  if (!p.r.isEmpty()) return p;
  base.act = Place::Right;
  return base;
}

Place keysPlace(Runner&, const SkRect& r, std::vector<std::string> cmds) {
  Place p;
  p.r = r;
  p.act = Place::Keys;
  p.keys = std::move(cmds);
  return p;
}

Place addTrackPlace(Runner& R, bool audio, const std::string& say, std::function<void()> go, const char* inst) {
  Place p;
  if (dev::DevicesDock* D = R.app.devicesDock(); !audio && D && D->browserShows() && D->browser() && D->browser()->asking()) {  // + Instrument was pressed
    if (const dev::DeviceDef* d = dev::Catalog::get().inst(inst)) {
      p.r = viewRect(R, findView(D->browser(), [&](ui::View* v) { return v->describe() == d->name; }));
      p.act = Place::Twice;
      if (p.r.height() < 14) { p.r = viewRect(R, D->browser()->searchField()); p.act = Place::Click; p.type = d->name; }
      p.first = "Double-click " + d->name + ", or any other that fits";
      p.go = std::move(go);
      if (!p.r.isEmpty()) return p;
      p = Place{};
    }
  }
  const ui::ArrHeaders* H = R.A()->headers();
  if (!H) return p;
  p.r = seen(H, toWin(H, H->masterRect(H->addOpen() ? (audio ? 6 : 7) : 10)));
  if (p.r.isEmpty()) p.r = seen(H, toWin(H, H->masterRect(5)));
  p.first = say;
  p.go = std::move(go);
  return p;
}

bool knobSpot(Runner& R, const std::string& pid, SkRect& r, bool inMixer) {
  if (inMixer) return R.A()->mixer() && knobIn(R, R.A()->mixer(), pid, r);
  if (dev::DevicesDock* D = R.app.devicesDock(); D && knobIn(R, D, pid, r)) return true;
  return knobIn(R, R.app.ui().root(), pid, r);
}

bool needDevices(Runner& R, int track, Place& p) {
  dev::DevicesDock* D = R.app.devicesDock();
  if (!D || track < 0) return false;
  if (!shown(D) || D->folded()) {
    p = headPlace(R, track, 3);
    p.first = "First open Devices: the button on the " + R.S()->tracks[(size_t)track].name + " track";
    Runner* r = &R;
    p.go = [r, track] {
      r->A()->selectTrack(track);
      r->app.showDevices(true);
      if (dev::DevicesDock* d = r->app.devicesDock(); d->folded()) d->setFolded(false);
    };
    return true;
  }
  if (D->track() != track) {
    p = headPlace(R, track, -1);
    p.first = "First click the " + R.S()->tracks[(size_t)track].name + " track";
    Runner* r = &R;
    p.go = [r, track] { r->A()->selectTrack(track); };
    return true;
  }
  return false;
}

Place knobPlace(Runner& R, const std::string& pid, double a, double b, double to, const std::string& goal, bool inMixer) {
  Place p;
  const int t = R.trackOf(pidTrackOf(pid));
  const bool own = pid.rfind("t:", 0) == 0;  // a track's own knob stands on its header or its channel
  if (!inMixer && !own && needDevices(R, t, p)) return p;
  if (!knobSpot(R, pid, p.r, inMixer)) return Place{};
  p.act = Place::Drag;
  const SkPoint mid{p.r.centerX(), p.r.centerY()};
  if (const ui::View* v = R.app.ui().viewUnder(mid, R.guide); v && v->describe() == "dial") {
    const ui::Dial* d = static_cast<const ui::Dial*>(v);
    const SkRect w = d->winRect();
    const float k = d->winScale(), q = d->size() / 2 * k, y = w.top() + 2 * k + q;
    p.dial = SkRect::MakeLTRB(w.centerX() - q, y - q, w.centerX() + q, y + q);
    if (d->face() == ui::Dial::Needle) a = b = -1;  // its travel is no arc
  }
  p.zoneA = (float)a;
  p.zoneB = (float)b;
  p.goal = goal;
  const double now = R.A()->knobNow(pid);
  const float d = float(to - (now < 0 ? to : now));
  if (p.r.width() > 2.2f * p.r.height()) p.by = {d * p.r.width() * .8f, 0};
  else p.by = {0, -d * (p.r.height() > 2.2f * p.r.width() ? p.r.height() * .8f : 90)};
  return p;
}

Place devicePlace(Runner& R, int track, const std::string& fxId, bool power) {
  Place p;
  if (needDevices(R, track, p)) return p;
  dev::DevicesDock* D = R.app.devicesDock();
  // the chain is scrolled to it once for each step; after that the view is the user's
  auto bring = [&](const std::string& id) {
    if (R.note["chain"] == std::to_string(R.i) + id) return false;
    R.note["chain"] = std::to_string(R.i) + id;
    if (id.empty()) D->chain()->toEnd(); else D->showDevice(id);
    return true;
  };
  if (fxId.empty()) {
    ui::View* add = findView(D, [](ui::View* v) { return v->describe() == "\xEF\xBC\x8B Add effect"; });
    if (add && viewRect(R, add).width() < add->winRect().width() - 1) bring("");
    p.r = viewRect(R, findView(D, [](ui::View* v) { return v->describe() == "\xEF\xBC\x8B Add effect"; }));
    return p;
  }
  for (dev::DevicePanel* d : D->chain()->panels())
    if (d->state().id == fxId) {
      if (viewRect(R, d).width() < d->winRect().width() - 1) bring(fxId);
      if (power) p.r = viewRect(R, findView(d, [](ui::View* v) { return v->tip.rfind("On / off", 0) == 0; }));
      if (p.r.isEmpty()) p.r = viewRect(R, d);
    }
  return p;
}

void intoView(Runner& R, ui::View* v) {
  if (!v || viewRect(R, v).height() >= v->winRect().height() - 1 || R.note["scrolled"] == std::to_string(R.i)) return;
  for (ui::View* p = v->parent(); p; p = p->parent())
    if (p->clips && p->scrolls == 2) {  // a ScrollView
      ui::ScrollView* s = static_cast<ui::ScrollView*>(p);
      R.note["scrolled"] = std::to_string(R.i);
      const float k = std::max(.01f, s->winScale());
      s->scrollTo(s->offset() + (v->winRect().centerY() - s->winRect().centerY()) / k);
      return;
    }
}

Place clipPlace(Runner& R, int track, const std::string& clip) {
  Place p;
  int t, c;
  if (!R.S()->findClip(clip, t, c) || t != track) return p;
  const ui::ArrTimeline* T = R.A()->timeline();
  p.r = seen(T, toWin(T, T->clipRect(t, c)));
  p.act = Place::Twice;
  return p;
}

Notes missing(Runner& R, const std::string& clip, const Notes& want) {
  Notes L;
  const Notes have = R.S()->clipNotes(clip);
  for (auto& w : want) {
    bool there = false;
    for (auto& n : have) there = there || (n.p == w.p && std::fabs(n.s - w.s) < .06);
    if (!there) L.push_back(w);
  }
  return L;
}

Place notesPlace(Runner& R, int track, const std::string& clip, const Notes& want, const Notes* there) {
  ui::PianoRoll* P = R.A()->pianoRoll();
  if (!P->isOpen() || !P->edits(clip)) {
    Place p = clipPlace(R, track, clip);
    p.first = "First open the clip: double-click it";
    Runner* r = &R;
    p.go = [r, clip] { r->A()->openPianoRoll(clip); };
    return p;
  }
  Place p;
  p.act = Place::Draw;
  p.inNotes = true;
  if (P->tool == ui::PianoRoll::Tool::Draw) p.way = "Click";
  ui::PrCanvas* C = P->canvasOf(clip);
  if (!C) C = P->canvas();
  if (!C || !shown(C)) return p;
  const Notes add = there ? *there : missing(R, clip, want);  // there: notes that are in it already
  // the rows of the notes to place are brought into view once; after that the view is the user's
  // (for a moment: an editor that has just opened still finds its own view)
  if (const std::string aim = std::to_string(R.i) + clip; R.note["aim"] != aim) { R.note["aim"] = aim; R.num["aim"] = R.now() + 1.5; }
  if (!add.empty() && !C->needFit && R.now() < R.num["aim"]) {
    double from = 1e9, to = -1e9;
    for (auto& n : add) { from = std::min(from, n.s); to = std::max(to, n.s + n.l); }
    if (P->partAt(0).clipId == clip && (C->xOf(from) < C->KEYW - 1 || C->xOf(std::min(to, from + 4)) > C->bounds().width() + 1)) C->fit();
    float top = 1e9f, foot = -1e9f;
    for (auto& n : add) { const float y = C->yOf(n.p); top = std::min(top, y); foot = std::max(foot, y + C->rowH); }
    if (top < ui::PrCanvas::RUL || foot > C->gridBottom()) {
      C->y0 = std::max(0.f, C->y0 + (top + foot) / 2 - (ui::PrCanvas::RUL + C->gridBottom()) / 2);
      C->invalidate();
    }
  }
  const SkRect grid = SkRect::MakeLTRB(C->KEYW, ui::PrCanvas::RUL, C->bounds().width(), C->gridBottom());
  const double shift = P->partAt(0).clipId == clip ? 0 : [&] { for (auto& q : P->parts) if (q.clipId == clip) return q.shift; return 0.0; }();
  for (auto& n : add) {
    SkRect g = SkRect::MakeLTRB(C->xOf(n.s + shift), C->yOf(n.p), C->xOf(n.s + n.l + shift), C->yOf(n.p) + C->rowH);
    if (!g.intersect(grid)) continue;
    if (g = seen(C, toWin(C, g)); !g.isEmpty()) p.ghost.push_back(g);
  }
  if (p.ghost.empty()) { p.r = seen(C, toWin(C, grid)); return p; }
  p.r = p.ghost[0];
  for (auto& g : p.ghost) p.r.join(g);
  return p;
}

Place lanePlace(Runner& R, double a, double b, int row) {
  Place p;
  const ui::ArrangeScreen* A = R.A();
  const ui::View* v = row == 0 ? (const ui::View*)A->sectionRow : row == 1 ? A->chordRow : (const ui::View*)A->ruler();
  if (!shown(v)) return p;
  const ui::ArrTimeline* T = A->timeline();
  p.r = seen(v, toWin(v, SkRect::MakeLTRB(T->xOf(a), 0, T->xOf(b), v->bounds().height())));
  if (p.r.isEmpty()) p.r = seen(v, v->winRect());
  return p;
}

std::string instPid(Runner& R, int track, const std::string& key) { return track < 0 ? "" : "i:" + R.S()->tracks[(size_t)track].id + ":" + key; }
std::string fxPid(Runner& R, int track, int slot, const std::string& key) {
  if (track < 0 || slot < 0 || slot >= (int)R.S()->tracks[(size_t)track].fx.size()) return "";
  return "f:" + R.S()->tracks[(size_t)track].id + ":" + R.S()->tracks[(size_t)track].fx[(size_t)slot].id + ":" + key;
}
double knobReal(Runner& R, const std::string& pid) {
  const song::Knob k = song::findKnob(song::knobTracks(R.S()->shown(), pid), pid);
  return k ? k.value : std::nan("");
}

Slide turnSlide(Runner& R, const std::string& pid, double real) {
  const song::Knob k = song::findKnob(song::knobTracks(R.S()->shown(), pid), pid);
  if (!k) return nullptr;
  const double from = std::max(0.0, R.A()->knobNow(pid)), to = k.norm(real);
  Runner* r = &R;
  auto held = std::make_shared<bool>(false);
  return [r, pid, from, to, held](double x) {
    if (!r->A()) return;
    if (!*held) { *held = true; r->A()->holdKnob(pid, true); }
    r->A()->turnKnob(pid, from + (to - from) * x);
    if (x >= 1) r->A()->holdKnob(pid, false);
  };
}

Slide drawSlide(Runner& R, const std::string& clip, const Notes& add) {
  const Notes had = R.S()->clipNotes(clip);
  Runner* r = &R;
  auto n0 = std::make_shared<size_t>(0);
  return [r, clip, had, add, n0](double x) {
    const size_t n = std::min(add.size(), (size_t)std::ceil(x * (double)add.size() - 1e-9));
    if (n <= *n0 || !r->S()) return;
    *n0 = n;
    Notes L = had;
    L.insert(L.end(), add.begin(), add.begin() + (long)n);
    std::sort(L.begin(), L.end(), [](auto& p, auto& q) { return p.s < q.s; });
    r->S()->setClipNotes(clip, std::move(L), false, "Tutorial: add notes");
    r->A()->edited(true);
  };
}

}  // namespace fn::lessons
