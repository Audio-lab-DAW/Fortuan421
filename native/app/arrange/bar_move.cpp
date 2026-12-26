#include "arrange/bar_move.h"

#include <algorithm>
#include <cmath>
#include <set>

#include "arrange/bar_extras.h"
#include "arrange/bar_parts.h"
#include "arrange/bar_pics.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "core/ui/label_text.h"
#include "core/ui/widgets.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

constexpr float kLoose = 7;       // between two loose parts
constexpr float kRoom = 16;       // the least width of a flexible room
constexpr float kDragAt = 3.5f;   // so far the pointer moves before a press is a drag
constexpr float kReach = 22;      // a dragged part belongs to a bar while it is this close to it
constexpr double kMove = 0.16, kDark = 0.18;
constexpr float kTile = 52, kPadS = 12;
constexpr const char* kElsewhere[] = {"top.snap", "top.follow", "top.drag", "top.archive"};  // buttons of the row over the tracks

bool isRoom(const std::string& id) { return id[0] == '|' || id.rfind("transport.extra.gap.", 0) == 0; }
SkPaint edgeP(SkColor c, float w = 1) { SkPaint p = lineP(c, w); p.setAntiAlias(true); return p; }
void box(SkCanvas* c, const SkRect& r, float rad, SkColor fill, SkColor edge, float w = 1) {
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(fill));
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(w / 2, w / 2), rad, rad), edgeP(edge, w));
}
template <class T> void drop(std::vector<T>& v, const T& k) { v.erase(std::remove(v.begin(), v.end(), k), v.end()); }
template <class T> bool in(const std::vector<T>& v, const T& k) { return std::find(v.begin(), v.end(), k) != v.end(); }
std::string capital(std::string s) {
  if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]);
  return s;
}
const char* sample(const std::string& kind) {  // what a tile of the shelf shows
  static const std::map<std::string, const char*> s = {{"tod", "12:20"}, {"prog", "36 %"}, {"tap", "Tap"}, {"sel", "Loop 16 bars"}, {"work", "1:42h"}, {"sect", "The drop"}, {"midi", "C#3"}, {"clip", "3"}};
  auto it = s.find(kind);
  return it == s.end() ? "" : it->second;
}

}  // namespace

BarMover::BarMover(ArrangeScreen* s) : fS(s) {
  wholeWindow = true;
  dimsUnder = false;
  movable = false;
  outset = 0;
}

// at every layout, after the bars got their places
void BarMover::fitTo(SkSize s) {
  width(s.width());
  height(s.height());
  if (!fRead || fDrag) return;
  const SkRect was[2] = {fStrip[0].r, fStrip[1].r};
  strips();
  if (was[0] == fStrip[0].r && was[1] == fStrip[1].r) return;
  shelf();
  aim(true);
  fFresh = true;  // another window size: the parts have other pictures now
  animate();
}

// ---- what there is

void BarMover::strips() {
  const View* v[2] = {fS->topBar(), fS->transportBar()};
  for (int i = 0; i < 2; ++i) {
    Strip& s = fStrip[i];
    const bool shown = v[i] && !v[i]->hidden() && v[i]->parent() && !v[i]->parent()->hidden();
    s.r = shown ? v[i]->winRect() : SkRect::MakeEmpty();
    const float k = shown ? v[i]->winScale() : 1;
    s.x0 = s.r.left() + 8 * k;
    s.x1 = s.r.right() - 8 * k;
    s.h = (i ? 28 : 21) * k;
  }
}

void BarMover::read() {
  strips();
  const ArrangeScreen::BarPlan p = fS->barPlan();
  fStrip[0].ids = p.top;
  fStrip[1].ids = p.bar;
  std::map<std::string, Part> old;
  old.swap(fParts);
  for (auto& s : fStrip)
    for (auto& id : s.ids) {
      Part q = old.count(id) ? old[id] : Part{};
      q.id = id;
      q.view = nullptr;
      const BarControl* k = fS->findControl(id);
      if (k) {
        if (k->gone || fS->controlHidden(*k)) continue;
        q.view = k->view;
        q.name = capital(k->name);
        q.keeps = k->keep;
        q.space = id.rfind("transport.extra.space.", 0) == 0;
        q.logo = id == "transport.logo";
      } else {
        q.view = fS->barPart(id);
        if (!q.view || q.view->hidden()) continue;
        q.fixed = id[0] == '~';
        q.keeps = true;
        q.name = id[0] == '+' ? "Automation buttons" : "Flexible gap";
      }
      const float kw = q.view->winScale() / q.view->fitScale();
      q.room = isRoom(id) || (q.fixed && YGNodeStyleGetFlexGrow(q.view->node()) > 0);
      q.w = q.view->frame().width() * kw;
      if (k && q.w < 1) q.w = k->width;
      q.weight = q.room ? std::max(1.f, q.w) : 0;
      q.size = {q.view->frame().width() * kw, q.view->frame().height() * kw};
      if (!q.placed) { q.x.w.jump(q.view->winRect().left()); q.x.to = q.x.w.to; q.wide.w.jump(q.w); q.wide.to = q.w; q.placed = true; }
      fParts[id] = std::move(q);
    }
  std::vector<std::string> sel;
  for (auto& id : fSel) if (fParts.count(id)) sel.push_back(id);
  fSel = sel;
  fRead = true;
  snap();
}

const BarMover::Part* BarMover::find(const std::string& id) const {
  auto it = fParts.find(id);
  return it == fParts.end() ? nullptr : &it->second;
}

int BarMover::barOf(const std::string& id) const {
  for (int i = 0; i < 2; ++i) if (in(fStrip[i].ids, id)) return i;
  return -1;
}

bool BarMover::may(const std::string& id, int bar) const {
  if (id[0] == '+' && id.find('.') == std::string::npos) return true;  // a new part from the shelf
  if (!fS->findControl(id)) return bar == barOf(id);                   // the rooms of the transport bar, the automation buttons
  return bar == 1 ? true : fS->fitsTopRow(id);
}

void BarMover::snap() {
  Window* w = window();
  if (!w) return;
  for (auto& [id, q] : fParts) if (q.view && !q.room && !q.space) { q.pic = w->picture(q.view); q.px = pixelScale() / winScale() * fitScale(); }
  invalidate();
}

// ---- where everything goes

void BarMover::aim(bool jump) {
  for (int b = 0; b < 2; ++b) {
    Strip& s = fStrip[b];
    if (s.r.isEmpty()) continue;
    std::vector<std::string> ids = fDrag ? fRest[b] : s.ids;
    if (fDrag && fAtBar == b) ids.insert(ids.begin() + (long)std::min(fAtPlace, ids.size()), fMoving.begin(), fMoving.end());
    float need = 0, weight = 0;
    int n = 0;
    for (auto& id : ids) {
      const Part* q = find(id);
      if (!q) continue;
      ++n;
      need += q->room ? kRoom : q->w;
      weight += q->weight;
    }
    const float all = s.x1 - s.x0;
    need += kLoose * std::max(0, n - 1);
    s.k = need > all && need > 0 ? all / need : 1;
    const float left = std::max(0.f, all - need);
    float x = s.x0;
    for (auto& id : ids) {
      Part* q = find(id);
      if (!q) continue;
      const float w = (q->room ? kRoom + (weight > 0 ? left * q->weight / weight : 0) : q->w) * s.k;
      q->left = x;
      q->right = x + w;
      x += w + kLoose * s.k;
      q->x.aim(q->left, jump ? 0 : kMove);
      q->wide.aim(w, jump ? 0 : kMove);
      if (jump) { q->x.end(); q->wide.end(); }
    }
  }
  invalidate();
  if (!jump) animate();
}

SkRect BarMover::now(const Part& q, int bar) const {
  const Strip& s = fStrip[bar];
  const float x = q.x.at(fNow), h = s.h * std::max(s.k, 0.6f);
  return SkRect::MakeXYWH(x, s.r.centerY() - h / 2, q.wide.at(fNow), h);
}

SkRect BarMover::corner(const Part& q, int bar) const {
  if (barPictures(q.id).empty()) return SkRect::MakeEmpty();
  const SkRect r = now(q, bar);
  const float s = bar ? 11 : 9;
  return SkRect::MakeLTRB(r.right() - s, r.bottom() - s, r.right(), r.bottom());
}

bool BarMover::edge(const Part& q, int bar, SkPoint p) const {
  const SkRect r = now(q, bar);
  return q.space && p.y() > r.top() - 3 && p.y() < r.bottom() + 3 && std::fabs(p.x() - r.right()) < 5;
}

const BarMover::Part* BarMover::partAt(SkPoint p, int* bar) const {
  for (int b = 0; b < 2; ++b)
    for (auto& id : fStrip[b].ids)
      if (const Part* q = find(id); q && now(*q, b).makeOutset(kLoose / 2, 4).contains(p.x(), p.y())) {
        if (bar) *bar = b;
        return q;
      }
  return nullptr;
}

const BarMover::Tile* BarMover::tileAt(SkPoint p) const {
  for (auto& t : fTiles) if (t.r.contains(p.x(), p.y())) return &t;
  return nullptr;
}

// ---- the shelf

void BarMover::shelf() {
  Window* w = window();
  fTiles.clear();
  fPresses.clear();
  fHeads.clear();
  if (!w || fStrip[1].r.isEmpty()) { fShelf = SkRect::MakeEmpty(); return; }
  SkFont f = w->text().ui();
  auto wide = [&](const std::string& s, float size) { f.setSize(size); return std::ceil(utf8::width(f, s)); };
  const SkRect bar = fStrip[1].r;
  const float x0 = bar.left() + kPadS, x1 = bar.right() - kPadS;
  float y = 8;
  auto press = [&](std::string label, float x, std::function<void()> run) -> Press& {
    fPresses.push_back({label, SkRect::MakeXYWH(x, y, wide(label, 12) + 22, 26), std::move(run), {}, false, false});
    return fPresses.back();
  };
  // the head: what to do, and at the right end Undo, Put all back, Done
  float rx = x1;
  auto right = [&](const char* label, std::function<void()> run) -> Press& {
    rx -= wide(label, 12) + 22;
    Press& q = press(label, rx, std::move(run));
    rx -= 6;
    return q;
  };
  right("Done", [this] { done(); }).primary = true;
  right("Put all back", [this] { commit([this] { fS->setBarState(""); }); });
  if (!fUndo.empty()) right("Undo", [this] {
    const std::string s = fUndo.back();
    fUndo.pop_back();
    fS->setBarState(s);
    fFresh = true;
    read();
    shelf();
    aim();
  });
  // the bars that were kept (X1), beside it
  const std::string state = fS->barState();
  float x = x0 + wide("Drag a part onto the bar, or click it", 12) + 26;
  const auto saved = fS->savedBars();
  auto keptBar = [&](const std::string& name, const std::string& s) -> Press* {
    const float bw = wide(name, 12) + 22;
    if (x + bw > rx - wide("Save this bar…", 12) - 34) return nullptr;
    Press& q = press(name, x, [this, s] { commit([this, s] { fS->setBarState(s); }); });
    q.on = s == state;
    x += bw + 4;
    return &q;
  };
  if (!saved.empty()) keptBar("As it came", "");
  for (auto& [name, st] : saved)
    if (Press* q = keptBar(name, st == "-" ? "" : st))
      q->menu = [this, name = name] {
        std::vector<MenuItem> m;
        MenuItem again, away;
        again.label = "Save the bar as it is now under this name";
        again.run = [this, name] { const std::string s = fS->barState(); fS->saveBar(name, s.empty() ? "-" : s); shelf(); invalidate(); };
        away.label = "Delete “" + name + "”";
        away.run = [this, name] { fS->saveBar(name, ""); shelf(); invalidate(); };
        m.push_back(std::move(again));
        m.push_back(std::move(away));
        openMenu(*window(), std::move(m), fPt, this);
      };
  if (x + wide("Save this bar…", 12) + 22 < rx) press("Save this bar…", x, [this] { saveNow(); });
  y += 34;
  // the parts, group by group
  std::vector<std::pair<std::string, std::vector<Tile>>> groups{{"Space", {}}, {"Extra parts", {}}, {"Taken off the bars", {}}, {"From the row over the tracks", {}}};
  for (auto& k : extraKinds()) {
    const std::string id = k.id;
    groups[id == "gap" || id == "space" || id == "line" ? 0 : 1].second.push_back({id, k.name, {}, true});
  }
  std::set<std::string> elsewhere(std::begin(kElsewhere), std::end(kElsewhere));
  for (auto& k : fS->barControls()) {
    if (k.gone || k.id.rfind("transport.extra.", 0) == 0) continue;
    const bool other = elsewhere.count(k.id) > 0;
    if (other ? barOf(k.id) < 0 : fS->homeBar(k.id) != 2 && fS->controlHidden(k)) {
      std::string n = capital(k.name);
      if (n.size() > 7 && n.compare(n.size() - 7, 7, " button") == 0) n.resize(n.size() - 7);
      groups[other ? 3 : 2].second.push_back({k.id, n, {}, false});
    }
  }
  x = x0;
  bool any = false;
  for (auto& [head, tiles] : groups) {
    if (tiles.empty()) continue;
    float total = 0;
    for (auto& t : tiles) total += std::max({wide(t.name, 11) + 16, wide(sample(t.id), 12) + 24, 56.f}) + 4;
    if (any && x + total > x1) { x = x0; y += kTile + 24; }
    any = true;
    fHeads.push_back({head, {x, y + 10}});
    const float gx = x, gy = y;
    for (auto& t : tiles) {
      const float tw = std::max({wide(t.name, 11) + 16, wide(sample(t.id), 12) + 24, 56.f});
      if (x + tw > x1 && x > gx) { x = x0; y += kTile + 6; }
      t.r = SkRect::MakeXYWH(x, y + 16, tw, kTile);
      fTiles.push_back(t);
      x += tw + 4;
    }
    x = std::max(x, y == gy ? gx + wide(head, 11) : 0) + 16;
  }
  const float h = y + 16 + kTile + 12;
  const bool below = bar.centerY() < w->size().height() / 2;
  const float top = below ? bar.bottom() + 5 : bar.top() - 5 - h;
  fShelf = SkRect::MakeXYWH(bar.left(), top, bar.width(), h);
  for (auto& t : fTiles) t.r.offset(0, top);
  for (auto& q : fPresses) q.r.offset(0, top);
  for (auto& t : fHeads) t.second.offset(0, top);
}

void BarMover::saveNow() {
  fS->askLine("Keep this bar", "Both bars as they stand now, to come back to later. A name you already use is replaced.", "", "Recording", "Save", [this](std::string n) {
    if (n.empty()) return;
    const std::string s = fS->barState();
    fS->saveBar(n, s.empty() ? "-" : s);
    shelf();
    invalidate();
  });
}

// ---- changes

void BarMover::commit(const std::function<void()>& change) {
  const std::string was = fS->barState();
  change();
  if (fS->barState() != was) fUndo.push_back(was);
  fFresh = true;  // the real bars are laid out at the next frame: their rooms are looked at again after it
  read();
  shelf();
  aim();
}

void BarMover::done() { if (window()) window()->closeLayer(this); }

void BarMover::takeOff(const std::vector<std::string>& ids) {
  std::string stays;
  commit([&] {
    ArrangeScreen::BarPlan p = fS->barPlan();
    std::vector<std::string> gone;
    for (auto& id : ids) {
      const Part* q = find(id);
      const BarControl* k = fS->findControl(id);
      if (!k || k->keep) { if (q) stays = q->name; continue; }
      if (id.rfind("transport.extra.", 0) == 0 || fS->homeBar(id) == 2) { fn::ui::drop(p.top, id); fn::ui::drop(p.bar, id); }
      gone.push_back(id);
    }
    fS->setBarPlan(p);
    for (auto& id : gone) {
      if (id.rfind("transport.extra.", 0) == 0) fS->removeExtra(id);
      else if (fS->homeBar(id) != 2) fS->setPref("ui.hide." + id, fS->findControl(id)->off ? "" : "1");
    }
  });
  if (!stays.empty() && window()) window()->notify(stays + ": this one always stays on the bar");
}

void BarMover::putOn(const Tile& t) {  // a click: at the end of the middle of the transport bar
  const Tile k = t;
  commit([&] {
    const std::string id = k.kind ? fS->addExtra(k.id) : k.id;
    if (!k.kind && fS->homeBar(id) != 2) fS->setPref("ui.hide." + id, fS->findControl(id)->off ? "0" : "");
    ArrangeScreen::BarPlan p = fS->barPlan();
    if (!k.kind && fS->homeBar(id) != 2) return;  // back where it stood
    fn::ui::drop(p.bar, id);
    p.bar.insert(std::find(p.bar.begin(), p.bar.end(), "|2"), id);
    fS->setBarPlan(p);
  });
}

void BarMover::over(SkPoint p) {
  int b = -1;
  for (int i = 0; i < 2; ++i) {
    const SkRect r = fStrip[i].r;
    if (r.isEmpty() || p.y() < r.top() - (i ? 4 : kReach) || p.y() > r.bottom() + kReach) continue;
    if (std::all_of(fMoving.begin(), fMoving.end(), [&](auto& id) { return may(id, i); })) b = i;
  }
  const int was = fAtBar;
  fAtBar = b;
  if (b >= 0) {
    if (was != b) {  // it comes onto this bar
      aim();
      fAtPlace = fRest[b].size();
      for (size_t i = 0; i < fRest[b].size(); ++i)
        if (const Part* q = find(fRest[b][i]); q && (q->left + q->right) / 2 > p.x()) { fAtPlace = i; break; }
    }
    // one neighbour after the other: past its middle, the two change places
    for (int step = 0; step < 80; ++step) {
      aim();
      size_t next = fAtPlace, prev = fAtPlace;
      while (next < fRest[b].size() && !find(fRest[b][next])) ++next;
      while (prev > 0 && !find(fRest[b][prev - 1])) --prev;
      const Part* a = next < fRest[b].size() ? find(fRest[b][next]) : nullptr;
      const Part* z = prev > 0 ? find(fRest[b][prev - 1]) : nullptr;
      if (a && p.x() > (a->left + a->right) / 2) fAtPlace = next + 1;
      else if (z && p.x() < (z->left + z->right) / 2) fAtPlace = prev - 1;
      else break;
    }
  } else if (was >= 0) {
    aim();
  }
  invalidate();
}

void BarMover::drop() {
  const std::vector<std::string> ids = fMoving;
  const int b = fAtBar;
  const size_t at = fAtPlace;
  std::vector<std::string> rest[2] = {fRest[0], fRest[1]};
  const bool fresh = ids.size() == 1 && ids[0][0] == '+' && ids[0].find('.') == std::string::npos;
  const bool tile = !fDownTile.empty();
  // let go where it is: from there it glides to its place
  float x = fPt.x() - fHold.x();
  for (auto& id : ids)
    if (Part* q = find(id)) { q->x.w.jump(x); q->x.to = x - 1; x += q->w + kLoose; }
  fDrag = false;
  fMoving.clear();
  fDownTile.clear();
  if (fresh) fParts.erase(ids[0]);
  if (b < 0) {
    if (!tile) { takeOff(ids); return; }
    read();
    aim();
    return;
  }
  commit([&] {
    std::vector<std::string> put = ids;
    if (fresh) {
      put[0] = fS->addExtra(ids[0].substr(1));
      Part q;
      q.x.w.jump(fPt.x() - fHold.x());
      q.x.to = q.x.w.to;
      q.wide.w.jump(20);
      q.wide.to = 20;
      q.placed = true;
      fParts[put[0]] = q;
    } else if (tile && fS->homeBar(put[0]) != 2) {
      fS->setPref("ui.hide." + put[0], fS->findControl(put[0])->off ? "0" : "");
    }
    rest[b].insert(rest[b].begin() + (long)std::min(at, rest[b].size()), put.begin(), put.end());
    fS->setBarPlan({rest[0], rest[1]});
  });
}

// ---- the pointer and the keys

void BarMover::grabNow(const std::string& id, SkPoint p) {
  if (!fRead) read();
  const int b = barOf(id);
  const Part* q = find(id);
  if (b < 0 || !q) return;
  fIsDown = true;
  fDown = id;
  fPt = fDownAt = p;
  fHold = {std::clamp(p.x() - q->view->winRect().left(), 0.f, q->w), 0};
  invalidate();
}

bool BarMover::pointer(const PointerEvent& e, SkPoint p) {
  fShift = e.mods & kShift;
  fPt = p;
  if (e.kind == PointerEvent::Leave) { invalidate(); return true; }
  if (e.button == 1) {
    if (e.kind != PointerEvent::Up || fDrag) return true;
    for (auto& q : fPresses) if (q.menu && q.r.contains(p.x(), p.y())) { auto m = q.menu; m(); return true; }
    if (const Part* q = partAt(p); q && !q->fixed) partMenu(q->id, p);
    return true;
  }
  if (e.kind == PointerEvent::Down) {
    fIsDown = true;
    fDownAt = p;
    fDown.clear();
    fDownTile.clear();
    fPull.clear();
    int b = 0;
    for (int i = 0; i < 2; ++i)
      for (auto& id : fStrip[i].ids) if (const Part* q = find(id); q && edge(*q, i, p)) { fPull = id; fPullW = q->w; return true; }
    if (const Part* q = partAt(p, &b); q && !q->fixed) {
      fDown = q->id;
      fHold = {p.x() - now(*q, b).left(), 0};
    } else if (const Tile* t = tileAt(p)) {
      fDownTile = t->id;
    }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    if (fIsDown && !fPull.empty()) {
      if (Part* q = find(fPull)) { q->w = std::clamp(fPullW + p.x() - fDownAt.x(), 4.f, 600.f); aim(true); }
      return true;
    }
    if (fIsDown && !fDrag && SkPoint::Distance(p, fDownAt) > kDragAt && (!fDown.empty() || !fDownTile.empty())) {
      for (int i = 0; i < 2; ++i) fRest[i] = fStrip[i].ids;
      fAtBar = -1;
      if (!fDown.empty()) {
        fAtBar = barOf(fDown);
        fMoving = {fDown};
        if (in(fSel, fDown) && fSel.size() > 1) {  // the chosen ones go together, in the order they stand in
          fMoving.clear();
          float before = 0;
          for (int i = 0; i < 2; ++i)
            for (auto& id : fStrip[i].ids) if (in(fSel, id)) { if (id == fDown) fHold.fX += before; before += find(id)->w + kLoose; fMoving.push_back(id); }
        } else if (!in(fSel, fDown)) {
          fSel.clear();
        }
        const auto& ids = fStrip[fAtBar].ids;
        fAtPlace = 0;
        for (auto& id : ids) { if (id == fMoving[0]) break; if (!in(fMoving, id)) ++fAtPlace; }
      } else {
        const Tile* t = nullptr;
        for (auto& q : fTiles) if (q.id == fDownTile) t = &q;
        if (!t) return true;
        const std::string id = t->kind ? "+" + t->id : t->id;
        Part q;
        q.id = id;
        q.name = t->name;
        const BarControl* k = fS->findControl(id);
        q.w = k ? k->width : extraKind(t->id)->width;
        q.space = t->id == "space";
        if (t->id == "gap") { q.room = true; q.w = 60; q.weight = 60; }
        q.placed = true;
        q.x.w.jump(p.x());
        q.x.to = p.x();
        q.wide.w.jump(q.w);
        q.wide.to = q.w;
        fParts[id] = q;
        fMoving = {id};
        fHold = {std::min(q.w, 90.f) / 2, 0};
      }
      for (auto& id : fMoving) for (auto& r : fRest) fn::ui::drop(r, id);
      fDrag = true;
    }
    if (fDrag) over(p);
    invalidate();
    return true;
  }
  if (e.kind != PointerEvent::Up || !fIsDown) return true;
  fIsDown = false;
  if (!fPull.empty()) {
    const std::string id = fPull;
    const Part* q = find(id);
    fPull.clear();
    if (q) commit([&] { fS->setPref("ui.space." + id, std::to_string((int)std::lround(q->w))); });
    return true;
  }
  if (fDrag) { drop(); return true; }
  invalidate();
  for (auto& q : fPresses) if (q.r.contains(p.x(), p.y()) && q.r.contains(fDownAt.x(), fDownAt.y())) { auto run = q.run; run(); return true; }
  if (const Tile* t = tileAt(p); t && t->id == fDownTile) { fDownTile.clear(); putOn(*t); return true; }
  fDownTile.clear();
  int b = 0;
  const Part* q = partAt(p, &b);
  if (!q || q->fixed || q->id != fDown) {
    if (!fShelf.contains(p.x(), p.y())) { if (fSel.empty() && !fStrip[0].r.contains(p.x(), p.y()) && !fStrip[1].r.contains(p.x(), p.y())) done(); else fSel.clear(); }
    return true;
  }
  if (!fShift && corner(*q, b).contains(p.x(), p.y())) { pictures(q->id); return true; }
  if (fShift) { if (in(fSel, q->id)) fn::ui::drop(fSel, q->id); else fSel.push_back(q->id); }
  else fSel = fSel == std::vector<std::string>{q->id} ? std::vector<std::string>{} : std::vector<std::string>{q->id};
  return true;
}

bool BarMover::key(const KeyEvent& e) {
  if (e.key == Key::Escape && fDrag) {  // the drag is called off
    fDrag = fIsDown = false;
    if (!fDownTile.empty()) { fParts.erase(fMoving[0]); fDownTile.clear(); }
    fMoving.clear();
    aim();
    return true;
  }
  if (e.key == Key::Escape || e.key == Key::Enter) { done(); return true; }
  if (e.key == Key::Z && (e.mods & kPrimary) && !(e.mods & kShift)) {
    for (auto& q : fPresses) if (q.label == "Undo") { auto run = q.run; run(); break; }
    return true;
  }
  if ((e.key == Key::Delete || e.key == Key::Backspace) && !fSel.empty() && !fDrag) {
    const auto ids = fSel;
    fSel.clear();
    takeOff(ids);
  }
  return true;  // nothing else of the app runs while the bars are open; Space still plays (Window::key)
}

void BarMover::partMenu(const std::string& id, SkPoint at) {
  const Part* q = find(id);
  if (!q) return;
  std::vector<MenuItem> m;
  MenuItem h;
  h.label = q->name;
  h.head = true;
  m.push_back(h);
  if (!barPictures(id).empty()) { MenuItem i; i.label = "Change the picture…"; i.run = [this, id] { pictures(id); }; m.push_back(std::move(i)); }
  const BarControl* k = fS->findControl(id);
  if (k && k->rename) { MenuItem i; i.label = "Rename…"; i.run = [this, id] { fS->askControlName(id); fFresh = true; animate(); }; m.push_back(std::move(i)); }
  MenuItem i;
  const std::vector<std::string> ids = in(fSel, id) ? fSel : std::vector<std::string>{id};
  i.label = ids.size() > 1 ? "Take these " + std::to_string(ids.size()) + " off the bar" : "Take it off the bar";
  i.disabled = q->keeps && ids.size() < 2;
  if (i.disabled) i.sub = "this one always stays";
  i.run = [this, ids] { takeOff(ids); };
  m.push_back(std::move(i));
  openMenu(*window(), std::move(m), at, this);
}

void BarMover::pictures(const std::string& id) {
  const int b = barOf(id);
  const Part* q = find(id);
  if (b < 0 || !q) return;
  const std::string was = fS->barState();
  fS->choosePicture(id, now(*q, b), [this, was] {
    if (fS->barState() != was && (fUndo.empty() || fUndo.back() != was)) fUndo.push_back(was);
    fFresh = true;
    read();
    shelf();
    aim();
  });
}

// ---- frames

bool BarMover::tick(double now) {
  fNow = now;
  if (!fBegun) {
    fBegun = true;
    if (!fRead) read();
    shelf();
    fIn.aim(1, kDark);
    aim();
    wakeAt(now + 0.1);
  } else if (fFresh && window() && !window()->layoutPending() && !fDrag) {
    fFresh = false;
    read();
    shelf();
    aim();
  }
  bool run = fIn.step(now) || fFresh;
  for (auto& [id, q] : fParts) {
    run |= q.x.step(now);
    run |= q.wide.step(now);
  }
  invalidate();
  return run;
}

void BarMover::wake(double now) {
  fNow = now;
  const bool live = fS->playing();
  if (live || fSnapAt >= 0) snap();
  fSnapAt = live ? now : -1;
  wakeAt(now + (live ? 0.1 : 0.25));
}

Cursor BarMover::cursorAt(SkPoint p, uint32_t) const {
  if (fDrag) return Cursor::Grabbing;
  for (int b = 0; b < 2; ++b) for (auto& id : fStrip[b].ids) if (const Part* q = find(id); q && edge(*q, b, p)) return Cursor::SizeH;
  int b = 0;
  if (const Part* q = partAt(p, &b); q && !q->fixed) return corner(*q, b).contains(p.x(), p.y()) ? Cursor::Point : Cursor::Grab;
  if (tileAt(p)) return Cursor::Grab;
  for (auto& q : fPresses) if (q.r.contains(p.x(), p.y())) return Cursor::Point;
  return Cursor::None;
}

std::string BarMover::hintAt(SkPoint p) const {
  if (const Part* q = partAt(p); q && !q->fixed)
    return q->name + ": drag it anywhere on the two bars" + (q->keeps ? "" : ", or off them to take it away") + " · Shift: click to move several together · Right-click: more";
  if (const Tile* t = tileAt(p)) return t->name + ": drag it onto a bar, or click it";
  return "Drag any part of the two bars · Shift: click to choose several · Escape: done";
}

// ---- the drawing

// A flexible gap (G3, much quieter: Ilja, 26 Dec 2026, "it should look like it is a gap"): the bar's own ground with a
// breath of black or white stripes, no colour.
void BarMover::field(SkCanvas* c, const Ctx& x, const SkRect& r, float strength) const {
  const float rad = ctlCorner(4);
  const SkColor ink = x.th.light ? SK_ColorBLACK : SK_ColorWHITE;
  c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), edgeP(withAlpha(ink, 0.05f * strength), 1));
  SkAutoCanvasRestore ar(c, true);
  c->clipRRect(SkRRect::MakeRectXY(r, rad, rad), true);
  SkPaint p = edgeP(withAlpha(ink, 0.045f * strength), 1.5f);
  for (float a = r.left() - r.height(); a < r.right(); a += 9) c->drawLine(a, r.bottom(), a + r.height(), r.top(), p);
}

void BarMover::part(SkCanvas* c, const Ctx& x, const Part& q, const SkRect& r, float k, float strength, bool lifted) const {
  const Theme& th = x.th;
  const float rad = ctlCorner(4);
  if (strength < 1) c->saveLayerAlphaf(&r, strength);
  const bool chosen = in(fSel, q.id);
  if (q.room) {
    field(c, x, r, lifted ? 2.f : 1);
    if (chosen || lifted) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), edgeP(th.accent, 1));
  } else if (q.space) {
    box(c, r, rad, withAlpha(th.accent, 0.07f), withAlpha(th.accent, chosen || lifted ? 1.f : 0.5f));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(r.right() - 2.5f, r.centerY() - 6, 3, 12), 1.5f, 1.5f), fillP(th.accent));  // its end can be pulled
  } else {
    const bool lcd = th.screen && q.id == "transport.tempo";  // its number is written for the dark read-out it stands in
    const SkColor face = lcd ? th.screen->well : lifted ? mix(faceBody(th.strip), th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.9f) : faceBody(th.strip);
    box(c, r, rad, face, chosen || lifted ? th.accent : mix(th.ink, face, 0.16f), chosen || lifted ? 1.5f : 1);
    if (q.pic && q.size.height() > 0) {
      SkAutoCanvasRestore ar(c, true);
      c->clipRRect(SkRRect::MakeRectXY(r.makeInset(1, 1), rad, rad), true);
      const float s = std::min(k, (r.height() - 2) / q.size.height()), o = q.view->outset * q.view->winScale() / q.view->fitScale();
      c->translate(r.centerX() - q.size.width() * s / 2, r.centerY() - q.size.height() * s / 2);
      c->scale(s, s);
      if (q.logo) {  // the pill is drawn over the finished picture, never in it
        SkAutoCanvasRestore in(c, true);
        const float w = q.view->winScale();
        c->scale(w, w);
        c->translate(5, 0);  // it stands at the left end of its button
        q.view->paintOverlay(c, x);
      }
      c->translate(-o, -o);
      c->scale(1 / q.px, 1 / q.px);
      c->drawPicture(q.pic);
    } else {
      SkAutoCanvasRestore ar(c, true);
      c->clipRect(r.makeInset(3, 0));
      textAt(c, x, q.name, std::max(r.left() + 4, r.centerX() - textW(x, q.name, 11) / 2), r.centerY() + 4, 11, th.ink);
    }
  }
  if (strength < 1) c->restore();
}

void BarMover::tile(SkCanvas* c, const Ctx& x, const Tile& t, const SkRect& r, bool hot) const {
  const Theme& th = x.th;
  const float rad = ctlCorner(4);
  box(c, r, rad, hot ? mix(faceBody(th.strip), th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.92f) : th.well, hot ? th.accent : th.line);
  const float cx = r.centerX(), cy = r.top() + 19;
  if (t.id == "gap") field(c, x, SkRect::MakeXYWH(r.left() + 10, cy - 10, r.width() - 20, 20), 3);
  else if (t.id == "space") c->drawRect(SkRect::MakeXYWH(cx - 9, cy - 10, 18, 20), edgeP(th.lab));
  else if (t.id == "line") c->drawLine(cx, cy - 10, cx, cy + 10, edgeP(th.lab));
  else if (t.id == "nav") {
    for (int d : {-1, 1}) {
      const SkPoint p[3] = {{cx + d * 12, cy}, {cx + d * 5, cy - 5}, {cx + d * 5, cy + 5}};
      c->drawPath(SkPath::Polygon({p, 3}, true), fillP(th.ink));
    }
  } else if (t.kind) {
    const std::string s = sample(t.id);
    textAt(c, x, s, cx - textW(x, s, 12) / 2, cy + 4, 12, th.ink);
  } else {
    const BarControl* k = fS->findControl(t.id);
    const auto& pics = barPictures(t.id);
    const WebButton* web = k && k->button ? static_cast<const WebButton*>(k->button) : nullptr;
    if (!pics.empty()) drawBarPicture(c, pics[0], SkRect::MakeXYWH(cx - 16, cy - 10, 32, 20), th.ink, 0);
    else if (web && (web->icon() || web->pictured)) web->drawPicture(c, x, SkRect::MakeXYWH(cx - 8, cy - 8, 16, 16), th.ink);
    else textAt(c, x, "+", cx - textW(x, "+", 16) / 2, cy + 5, 16, th.lab);
  }
  textAt(c, x, t.name, cx - textW(x, t.name, 11) / 2, r.bottom() - 9, 11, th.lab);
}

void BarMover::paint(SkCanvas* c, const Ctx& x) {
  const Theme& th = x.th;
  if (!fRead) { animate(); return; }
  const float in01 = fIn.at(fNow);
  c->drawRect(bounds(), fillP(veilC(168 * in01)));  // S5: the rest goes dark
  if (!fShelf.isEmpty() && in01 > 0) {
    SkAutoCanvasRestore ar(c, true);
    if (in01 < 1) c->saveLayerAlphaf(&fShelf, in01);
    box(c, fShelf, cardCorner(8), cardBody(0xff1b1c20), cardEdge(0xff34363f));
    textAt(c, x, "Drag a part onto the bar, or click it", fShelf.left() + kPadS, fShelf.top() + 26, 12, th.lab);
    for (auto& h : fHeads) textAt(c, x, h.first, h.second.x(), h.second.y(), 11, th.mut);
    for (auto& q : fPresses) {
      const bool hot = q.r.contains(fPt.x(), fPt.y()) && !fDrag;
      const SkColor face = q.primary ? th.accentFill : q.on ? mix(th.accent, faceBody(th.strip), 0.35f) : faceBody(th.strip);
      c->drawRRect(SkRRect::MakeRectXY(q.r, ctlCorner(5), ctlCorner(5)), fillP(hot ? mix(face, th.light ? SK_ColorBLACK : SK_ColorWHITE, 0.9f) : face));
      textAt(c, x, q.label, q.r.centerX() - textW(x, q.label, 12) / 2, q.r.centerY() + 4.2f, 12, q.primary ? th.onAccent : th.ink);
    }
    for (auto& t : fTiles) tile(c, x, t, t.r, !fDrag && t.r.contains(fPt.x(), fPt.y()));
    if (fDrag && fAtBar < 0 && fShelf.contains(fPt.x(), fPt.y())) c->drawRRect(SkRRect::MakeRectXY(fShelf.makeInset(1, 1), cardCorner(8), cardCorner(8)), edgeP(th.accent, 2));
  }
  int hotBar = 0;
  const Part* hot = fDrag || fIsDown ? nullptr : partAt(fPt, &hotBar);
  for (int b = 0; b < 2; ++b) {
    const Strip& s = fStrip[b];
    if (s.r.isEmpty()) continue;
    const float rad = b ? cardCorner(13) : 0;
    box(c, s.r, rad, cardBody(0xff1b1c20), cardEdge(0xff34363f));
    SkAutoCanvasRestore ar(c, true);
    c->clipRect(s.r);
    for (auto& id : fDrag ? fRest[b] : s.ids) {
      const Part* q = find(id);
      if (!q) continue;
      const SkRect r = now(*q, b);
      if (q->fixed) {  // the song tabs and the status line stay where they are, and look it
        if (q->pic) {
          SkAutoCanvasRestore fx(c, true);
          c->clipRect(r);
          const float o = q->view->outset * q->view->winScale() / q->view->fitScale();
          c->saveLayerAlphaf(&r, 0.35f);
          c->translate(r.left() - o, r.centerY() - q->size.height() / 2 - o);
          c->scale(1 / q->px, 1 / q->px);
          c->drawPicture(q->pic);
          c->restore();
        }
        continue;
      }
      part(c, x, *q, r, s.k, 1, false);
      if (q == hot) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), ctlCorner(4), ctlCorner(4)), edgeP(withAlpha(th.accent, 0.8f)));
      if (const SkRect m = corner(*q, b); !m.isEmpty()) {  // I1: a small blue corner says there are more pictures
        const bool on = q == hot;
        const float g = on ? 0 : 4;
        const SkPoint t[3] = {{m.right(), m.top() + g}, {m.right(), m.bottom()}, {m.left() + g, m.bottom()}};
        if (!on) c->drawPath(SkPath::Polygon({t, 3}, true), fillP(th.accent));
        else {
          c->drawCircle(m.centerX() + 1, m.centerY() + 1, 6.5f, fillP(th.accent));
          const SkPoint v[3] = {{m.centerX() - 1.8f, m.centerY()}, {m.centerX() + 1, m.centerY() + 2.8f}, {m.centerX() + 3.8f, m.centerY()}};
          c->drawPath(SkPath::Polygon({v, 3}, false), edgeP(th.onAccent, 1.5f));
        }
      }
    }
    if (fDrag && fAtBar == b)  // D4: a faint copy where it lands
      for (auto& id : fMoving) if (const Part* q = find(id)) {
        const float h = s.h * std::max(s.k, 0.6f);
        part(c, x, *q, SkRect::MakeLTRB(q->left, s.r.centerY() - h / 2, q->right, s.r.centerY() + h / 2), s.k, 0.36f, false);
      }
  }
  auto word = [&](const std::string& s, float cx, float y, bool warn) {
    const float w = textW(x, s, 11) + 16;
    const SkRect r = SkRect::MakeXYWH(std::clamp(cx - w / 2, 4.f, bounds().width() - w - 4), y, w, 20);
    box(c, r, ctlCorner(5), th.tip, warn ? th.warn : th.tipEdge);
    textAt(c, x, s, r.left() + 8, r.centerY() + 4, 11, th.tipInk);
  };
  if (hot && !hot->fixed && !fPull.size()) {
    const SkRect r = now(*hot, hotBar);
    word(hot->name, r.centerX(), hotBar && r.centerY() > bounds().height() / 2 ? fStrip[1].r.top() - 23 : fStrip[hotBar].r.bottom() + 3, false);
  }
  if (!fDrag) return;
  float px = fPt.x() - fHold.x();
  const float h = 28;
  bool stays = false;
  for (auto& id : fMoving) if (const Part* q = find(id)) {
    const float w = std::min(q->room ? 60.f : q->w, 260.f);
    part(c, x, *q, SkRect::MakeXYWH(px, fPt.y() - h / 2, w, h), 1, 0.94f, true);
    stays |= q->keeps;
    px += w + kLoose;
  }
  if (fAtBar < 0 && fDownTile.empty()) word(stays ? "This one stays on its bar" : "Let go to take it off the bar", fPt.x(), fPt.y() + 20, stays);
}

// ---- for the tests

SkRect BarMover::partRect(const std::string& id) const {
  const int b = barOf(id);
  const Part* q = find(id);
  return b < 0 || !q ? SkRect::MakeEmpty() : now(*q, b);
}
SkRect BarMover::tileRect(const std::string& id) const {
  for (auto& t : fTiles) if (t.id == id) return t.r;
  return SkRect::MakeEmpty();
}
SkRect BarMover::buttonRect(const std::string& label) const {
  for (auto& q : fPresses) if (q.label == label) return q.r;
  return SkRect::MakeEmpty();
}
SkRect BarMover::ghostRect() const {
  const Part* q = fDrag && fAtBar >= 0 && !fMoving.empty() ? find(fMoving[0]) : nullptr;
  return q ? SkRect::MakeLTRB(q->left, fStrip[fAtBar].r.top(), q->right, fStrip[fAtBar].r.bottom()) : SkRect::MakeEmpty();
}

// ---- on the screen

View* ArrangeScreen::barPart(const std::string& key) const {
  for (const View* bar : {fTopBar, fTransport})
    if (bar) for (auto& c : bar->children()) if (orderKey(c.get()) == key) return c.get();
  return nullptr;
}

bool ArrangeScreen::holdMoves(const View* v) const {
  if (!setPref || movingButtons()) return false;
  const std::string id = controlAt(v);
  const BarControl* k = findControl(id);
  if (!k || homeBar(id) == 2) return false;
  return k->button == v || id == "transport.keyboard" || id.rfind("transport.extra.", 0) == 0;
}

bool ArrangeScreen::movingButtons() const { return View::alive(*fMover) && window() && window()->hasLayer(*fMover); }

void ArrangeScreen::moveButtons(const std::string& grab) {
  Window* w = window();
  if (!w || !setPref || movingButtons()) return;
  auto v = std::make_unique<BarMover>(this);
  BarMover* m = v.get();
  *fMover = m;
  w->openLayer(std::move(v), {0, 0}, true);
  m->animate();
  if (grab.empty()) return;
  w->layoutNow();
  m->grabNow(grab, w->pointerPos());
  w->grab(m);
}

}  // namespace fn::ui
