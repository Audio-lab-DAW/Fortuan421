// Fortuan Native: a device's own modulators inside its frame, and the line that maps one (dev_mods.h).
#include "devices/dev_mods.h"
#include "core/ui/flat.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "song/knobs.h"
#include "song/mod_dials.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;

namespace {
constexpr int kRows = 3;
constexpr float kSlotW = 104, kSlotH = 64, kEditW = 356, kMoveW = 640, kVectorW = 540, kSigilW = 700, kTideW = 800, kWeatherW = 850, kWebW = 740, kMorphW = 560;
const char* kSub[] = {"A repeating wave, in time or free", "Random values: steps, smooth or slow drift",
                      "4 to 16 steps you draw, in time with the song", "Opens and closes with the notes on this track",
                      "Follows the level of another track (ducking, pumping)", "How hard a pad or key is pressed",
                      "Moving particles: up to 8 controls each follow one particle",
                      "A dot that travels along a shape, also one you draw: up to 8 controls follow it",
                      "Water with floats: every wave lifts up to 8 controls, notes and hits throw stones in",
                      "A small sky with a forecast: wind, warmth, pressure and rain move up to 8 controls together",
                      "Knots on elastic threads: pull one and up to 16 controls swing together",
                      "Up to five settings of this device as dots on a pad: one finger glides between them",
                      "Counts how often a part of the song has come round, up to the number you set"};

void face(SkCanvas* c, const SkRect& r, SkColor fill, SkColor line) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(fill);
  c->drawRRect(cornered(r, 6), p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setColor(line);
  c->drawRRect(cornered(r.makeInset(0.5f, 0.5f), 6), p);
}
}  // namespace

// ---------------------------------------------------------------- one slot: a modulator, or the + that adds one
class DeviceMods::Slot : public View {
 public:
  Slot(DeviceMods* o, Value m, std::string name) : fO(o), fM(std::move(m)), fName(std::move(name)) {
    width(kSlotW).height(kSlotH);
    cursor = Cursor::Point;
    if (fM.isNull()) { tip = "Add a modulator to this device"; return; }
    fId = std::string(fM.get("id").str());
    const size_t n = fM.get("routes").size();
    tip = fName + (n ? " \xC2\xB7 " + std::to_string(n) + (n > 1 ? " targets" : " target") : "") + ": click to " + (fO->fOpened == fId ? "close" : "open") + " its controls";
    row().alignItems(2).padding(2, 3);
    auto* bin = add<IconButton>(IconButton::Trash, [this] { fO->remove(fId); }, "Remove this modulator (undo brings it back)");
    bin->width(18).height(18);
    auto* map = add<IconButton>(IconButton::Mods, nullptr, "Map: click, then click any knob in the devices to modulate it");
    map->onClick = [this, map] { fO->map(fId, map); };
    map->word = "Map";
    map->width(30).height(24).margin(0);
    YGNodeStyleSetMargin(map->node(), YGEdgeLeft, 16);
    map->lit = ModulatorsView::colorOf(fM);
    map->on = true;
    map->setHidden(fM.get("type").str() == "morph");   // (a Morph pad takes its dials from the dots)
  }
  void setMod(const Value& m) { if (!fM.sameNode(m)) { fM = m; invalidate(); } }
  void beat() { if (song::modOff(fM)) return; if (fM.get("type").str() != "pass" && (ModulatorsView::wide(fM) || song::modCycles(fM, 0) >= 0)) invalidate(wave()); }
  std::string describe() const override { return fM.isNull() ? "add a modulator" : "modulator " + fName; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) {
      if (fM.isNull()) fO->addMenu(this);
      else fO->open(fId);
    }
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    if (fM.isNull()) {
      face(c, b, withAlpha(x.th.ink, hovered() ? 0.06f : 0.025f), withAlpha(x.th.ink, 0.07f));
      auto t = x.text.paragraph("\xEF\xBC\x8B", 18, hovered() ? x.th.ink : x.th.mut, b.width());
      t->paint(c, b.centerX() - t->getLongestLine() / 2, b.centerY() - t->getHeight() / 2);
      return;
    }
    const bool off = song::modOff(fM), sel = fO->fOpened == fId;
    const SkColor col = withAlpha(ModulatorsView::colorOf(fM), off ? 0.4f : 1.f);
    face(c, b, x.th.well, sel ? withAlpha(col, 0.85f) : hovered() ? withAlpha(col, 0.45f) : withAlpha(x.th.ink, 0.07f));
    const SkRect w = wave();
    SkPaint p;
    p.setColor(withAlpha(x.th.ink, 0.07f));
    c->drawRect(SkRect::MakeXYWH(w.left(), w.centerY(), w.width(), 1), p);
    if (song::isVm(fM)) drawVectorMini(c, w, fM, fO->fHost->seconds ? fO->fHost->seconds(fO->fBeat) : 0, off ? .4f : 1);
    else if (song::isSg(fM)) drawSigilMini(c, w, fM, fO->fBeat, fO->fHost->seconds ? fO->fHost->seconds(fO->fBeat) : 0, ModulatorsView::colorOf(fM), off ? .4f : 1);
    else if (song::isTm(fM)) drawTideMini(c, w, fM, fO->fBeat, fO->fHost->seconds ? fO->fHost->seconds(fO->fBeat) : 0, ModulatorsView::colorOf(fM), off ? .4f : 1);
    else if (song::isWt(fM)) drawWeatherMini(c, w, fM, fO->fBeat, fO->fHost->seconds ? fO->fHost->seconds(fO->fBeat) : 0, ModulatorsView::colorOf(fM), off ? .4f : 1);
    else if (song::isWb(fM)) drawWebMini(c, w, fM, ModulatorsView::colorOf(fM), off ? .4f : 1);
    else if (song::isMp(fM)) drawMorphMini(c, w, fM, ModulatorsView::colorOf(fM), off ? .4f : 1);
    else drawWave(c, w, col);
    ++fO->wavesDrawn;
    auto t = x.text.paragraph(fName, x.th.fs1, withAlpha(x.th.lab, off ? 0.5f : 1.f), b.width() - 12);
    t->paint(c, b.right() - 6 - t->getLongestLine(), 2);
    if (const size_t n = fM.get("routes").size()) {
      auto k = x.text.paragraph(std::to_string(n), x.th.fs1, col, 20);
      k->paint(c, b.right() - 6 - k->getLongestLine(), b.bottom() - 3 - k->getHeight());
    }
  }

 private:
  SkRect wave() const { return SkRect::MakeLTRB(4, 16, kSlotW - 4, kSlotH - 26); }
  double cycles() const {
    song::PartAt at;
    const bool part = song::modByPart(fM) && fO->fHost->partAt && fO->fHost->partAt(at);
    return song::modCycles(fM, fO->fBeat, part ? &at : nullptr);
  }
  // the last cycles up to now, as the web app's little scope; what only the engine knows stands still
  void drawWave(SkCanvas* c, const SkRect& r, SkColor col) const {
    const std::string_view ty = fM.get("type").str();
    const Value P = fM.get("p");
    const double amt = P.get("amt").isNum() ? P.get("amt").num() : 1;
    auto y = [&](double v) { return r.centerY() - (float)(std::clamp(v * amt, -1.0, 1.0) * (r.height() / 2 - 2)); };
    SkPathBuilder b;
    if (ty == "prs") {
      const int feel = P.get("cv").isNum() ? (int)P.get("cv").num() : 2;
      for (int i = 0; i <= 24; ++i) {
        const SkPoint q{r.left() + r.width() * i / 24, y(std::pow(i / 24.0, feel == 1 ? .6 : feel == 3 ? 1.7 : 1.0))};
        i ? b.lineTo(q) : b.moveTo(q);
      }
    } else if (ty == "env" || ty == "side") {
      const bool duck = ty == "side" && !(P.get("inv").isBool() && !P.get("inv").boolean());
      const double s = P.get("s").isNum() ? P.get("s").num() : 0.6;
      const std::vector<std::pair<double, double>> once = {{0, 0}, {.1, 1}, {.35, s}, {.7, s}, {1, 0}}, laps = {{0, 0}, {.08, 1}, {.2, s}, {.33, s * .05}, {.41, 1}, {.53, s}, {.66, s * .05}, {.74, 1}, {.86, s}, {1, s * .05}},
                                                   saws = {{0, 0}, {.08, 1}, {.33, 0}, {.41, 1}, {.66, 0}, {.74, 1}, {1, 0}};
      const int lp = P.get("loop").isNum() ? (int)P.get("loop").num() : 0;
      const bool up = P.get("how").str() == "up";
      const auto& env = lp == 1 ? laps : lp == 2 ? saws : once;
      const std::pair<double, double> side[] = {{0, 0}, {.08, 1}, {.5, .1}, {.51, 0}, {.58, 1}, {1, .1}};
      bool first = true;
      auto put = [&](double t, double v) {
        const SkPoint q{r.left() + (float)t * r.width(), y(duck != up ? -v : v)};
        first ? b.moveTo(q) : b.lineTo(q);
        first = false;
      };
      if (ty == "env") for (auto& [t, v] : env) put(t, v);
      else for (auto& [t, v] : side) put(t, v);
    } else if (ty == "pass") {  // its stair, once up
      const int n = std::clamp((int)std::lround(P.get("n").isNum() ? P.get("n").num() : 4), 2, 64);
      for (int k = 0; k < n; ++k) {
        const float a = r.left() + r.width() * k / n, z = r.left() + r.width() * (k + 1) / n, h = y(double(k) / (n - 1));
        k ? b.lineTo(a, h) : b.moveTo(a, h);
        b.lineTo(z, h);
      }
    } else {
      const double span = ty == "lfo" ? 2 : ty == "rnd" ? 6 : 16, end = std::max(0.0, cycles());
      const int N = 96;
      song::ModWave w(fM);
      for (int i = 0; i <= N; ++i) {
        const SkPoint q{r.left() + r.width() * i / N, y(w.at(end - span + span * i / N))};
        i ? b.lineTo(q) : b.moveTo(q);
      }
    }
    SkPaint s;
    s.setAntiAlias(true);
    s.setStyle(SkPaint::kStroke_Style);
    s.setStrokeWidth(1.6f);
    s.setColor(col);
    c->drawPath(b.detach(), s);
  }
  DeviceMods* fO;
  Value fM;
  std::string fName, fId;
};

// ---------------------------------------------------------------- the column
DeviceMods::DeviceMods(DevicePanel* p, DeviceHost* h) : fPanel(p), fHost(h) {
  row().gap(4).padding(6, 0).alignItems(0);
  YGNodeStyleSetPadding(node(), YGEdgeLeft, 6);
  fOpened = h->modsView(p->state().id).second;
  fGrid = add<View>();
  fGrid->row().gap(4);
  fBox = add<View>();
}

int DeviceMods::indexOf(const std::string& id) const {
  for (size_t i = 0; i < fMods.size(); ++i) if (fMods.at(i).get("id").str() == id) return (int)i;
  return -1;
}

void DeviceMods::sync() {
  const Value t = fHost->modsTrack();
  const Value M = t.get("mods").isArr() ? t.get("mods") : fm::emptyArr();
  std::vector<int> mine;
  for (size_t i = 0; i < M.size(); ++i)
    if (ModulatorsView::deviceOf(t, M.at(i)) == fPanel->state().id) mine.push_back((int)i);
  // the same ones with other values: the slots stay, so a dial in the controls keeps the hand
  bool same = fBuilt && mine.size() == fMine.size();
  for (size_t i = 0; same && i < mine.size(); ++i) {
    const Value a = fMods.at((size_t)fMine[i]), b = M.at((size_t)mine[i]);
    same = a.get("id").str() == b.get("id").str() && a.get("routes").size() == b.get("routes").size() && mine[i] == fMine[i];
  }
  const bool own = fEdit && fEdit->mods().sameNode(M);
  fMods = M;
  fMine = std::move(mine);
  if (!fPanel->modsOpen()) { fBuilt = false; return; }  // built when it is opened
  if (!same || (fEdit && !own)) { later(); return; }
  for (size_t i = 0; i < fMine.size() && i < fSlots.size(); ++i) fSlots[i]->setMod(song::modReal(M, M.at((size_t)fMine[i])));
}

void DeviceMods::setBeat(double beat) {
  if (beat == fBeat) return;
  fBeat = beat;
  for (size_t i = 0; i < fMine.size() && i < fSlots.size(); ++i) fSlots[i]->beat();
  if (fEdit && fHost->seconds) fEdit->setTime(beat, fHost->seconds(beat));
}

bool DeviceMods::updateLooks(bool moving) {
  if (!fEdit) return false;
  fEdit->updateLooks(moving);
  return fEdit->dialsMove();
}

void DeviceMods::later() {
  if (!window()) { rebuild(); return; }  // the panel is being made
  fDirty = true;
  wakeAt(now());
}
void DeviceMods::wake(double) { if (fDirty) { fDirty = false; rebuild(); } }

void DeviceMods::rebuild() {
  fBuilt = true;
  fSlots.clear();
  const int sel = indexOf(fOpened);
  const bool show = sel >= 0 && std::find(fMine.begin(), fMine.end(), sel) != fMine.end();
  // the controls are kept while the same modulator shows: a dial in the hand stays in the hand
  if (fEdit && (!show || fEdit->selected() != sel)) fEdit = nullptr;
  if (!fEdit) fBox->clearChildren();
  fGrid->clearChildren();
  const int n = (int)fMine.size(), cols = std::max(1, (n + kRows) / kRows);
  for (int c = 0; c < cols; ++c) {
    View* col = fGrid->add<View>();
    col->gap(5);
    for (int r = 0; r < kRows; ++r) {
      const int i = c * kRows + r;
      const bool has = i < n;
      auto* s = col->add<Slot>(this, has ? song::modReal(fMods, fMods.at((size_t)fMine[(size_t)i])) : Value(), has ? ModulatorsView::modName(fMods, fMine[(size_t)i]) : "");
      if (has) fSlots.push_back(s);
    }
  }
  if (show) {
    const bool fresh = !fEdit;
    if (fresh) {
      fEdit = fBox->add<ModulatorsView>(true);
      fEdit->width(song::isVm(fMods.at((size_t)sel)) ? kVectorW : song::isSg(fMods.at((size_t)sel)) ? kSigilW : song::isWt(fMods.at((size_t)sel)) ? kWeatherW : song::isTm(fMods.at((size_t)sel)) ? kTideW : song::isWb(fMods.at((size_t)sel)) ? kWebW : song::isMp(fMods.at((size_t)sel)) ? kMorphW : std::string_view("lfo rnd steps env").find(fMods.at((size_t)sel).get("type").str()) != std::string_view::npos ? kMoveW : kEditW).height(202);
      fEdit->tracks = [this] { return fHost->modsTracks(); };
      fEdit->write = [this](const Value& m) { fHost->setMods(m); };
      fEdit->lookOf = fHost->modLook;
      fEdit->touch = fHost->modTouch;
      fEdit->rainNotes = fHost->modNotes;
      fEdit->pullKnobs = fHost->modPull;
      fEdit->editTrack = fHost->modTrack;
      fEdit->askName = fHost->askName;
      fEdit->knobMenu = fHost->modMenu;
      fEdit->onCopy = [this](const std::string& id) { fOpened = id; fHost->setModsView(fPanel->state().id, true, id); };
      fEdit->onClose = [this] { open(""); };
      fEdit->onMap = [this](View* b) { map(fOpened, b); };
      fEdit->select(sel);
    }
    if (fresh || !fEdit->mods().sameNode(fMods)) fEdit->set(fMods, std::string(fHost->modsTrack().get("id").str()), &fPanel->def(), fPanel->state().id);
    if (fresh) fEdit->select(sel);
  }
  relayout();
  invalidate();
}

void DeviceMods::open(const std::string& id) {
  fOpened = id == fOpened ? "" : id;
  fHost->setModsView(fPanel->state().id, true, fOpened);
  later();
}

void DeviceMods::addMod(const std::string& type) {
  const Value m = ModulatorsView::modNew(type, fPanel->state().id);
  std::vector<Value> xs;
  for (size_t i = 0; i < fMods.size(); ++i) xs.push_back(fMods.at(i));
  xs.push_back(m);
  fOpened = std::string(m.get("id").str());  // a new one opens its controls
  fHost->setModsView(fPanel->state().id, true, fOpened);
  fHost->setMods(fm::makeArr(std::move(xs)));
}

void DeviceMods::remove(const std::string& id) {
  if (id == fOpened) { fOpened.clear(); fHost->setModsView(fPanel->state().id, true, ""); }
  if (const int i = indexOf(id); i >= 0) fHost->setMods(song::modsWithout(fMods, (size_t)i));
}

void DeviceMods::map(const std::string& id, View* from) {
  if (fHost->mapMod) fHost->mapMod(id, from->winRect());
}

void DeviceMods::addMenu(View* from) {
  if (!window()) return;
  std::vector<ui::MenuItem> items;
  ui::MenuItem head{"Add a modulator"};
  head.head = true;
  items.push_back(std::move(head));
  // the panel is looked up again: the song can change while the menu is open
  auto on = [h = fHost, id = fPanel->state().id](std::function<void(DeviceMods&)> f) {
    return [h, id, f = std::move(f)] {
      DevicePanel* p = h->panelOf ? h->panelOf(id) : nullptr;
      if (p && p->modsColumn()) f(*p->modsColumn());
    };
  };
  int i = 0;
  for (auto& [type, name] : ModulatorsView::types(true)) {
    ui::MenuItem m{name, on([t = type](DeviceMods& d) { d.addMod(t); })};
    m.sub = kSub[i++];
    items.push_back(std::move(m));
  }
  if (fHost->addMacros && !fHost->modsTrack().get("macro").isObj()) {
    items.push_back({"-"});
    ui::MenuItem m{"Macros", [h = fHost] { h->addMacros(); }};
    m.sub = "A macro device: your own dials, sliders, XY pads and buttons";
    items.push_back(std::move(m));
  }
  const SkRect r = from->winRect();
  openMenu(*window(), std::move(items), {r.right() + 3, r.top()});
}

// ---------------------------------------------------------------- mapping
ModMapper::ModMapper(SkRect from, SkColor col) : fFrom(from), fCol(col), fAt{from.centerX(), from.centerY()} {
  movable = false;
  dimsUnder = false;
  cursor = Cursor::Cross;
  outset = 0;
}

void ModMapper::fitTo(SkSize s) { width(s.width()).height(s.height()); }
bool ModMapper::hitSelf(SkPoint p) const { return !passes || !passes(p); }

void ModMapper::paint(SkCanvas* c, const Ctx& x) {
  useOverlay();
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1.5f);
  p.setColor(fCol);
  const SkScalar on[] = {4, 3};
  p.setPathEffect(SkDashPathEffect::Make(on, 0));
  for (auto& t : targets()) c->drawRRect(cornered(t.r.makeInset(1, 1), 5), p);
}

void ModMapper::paintOverlay(SkCanvas* c, const Ctx& x) {
  const SkPoint a{fFrom.centerX(), fFrom.centerY()}, b = fOn.empty() ? fAt : SkPoint{fSnap.centerX(), fSnap.centerY()};
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(fCol);
  p.setStrokeWidth(2);
  c->drawLine(a, b, p);
  p.setColor(fOn.empty() ? x.th.well : fCol);
  c->drawCircle(b, 5, p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setColor(fCol);
  c->drawCircle(b, 4, p);
  auto t = x.text.paragraph(fOn.empty() ? "Click a knob \xC2\xB7 right-click or Esc cancels" : "Click to link", x.th.fs1, x.th.ink, 260);
  const float w = t->getLongestLine() + 14, h = t->getHeight() + 6;
  const SkRect r = SkRect::MakeXYWH(std::min(b.x() + 12, bounds().right() - w - 4), std::min(b.y() + 10, bounds().bottom() - h - 4), w, h);
  face(c, r, x.th.well, fCol);
  t->paint(c, r.left() + 7, r.top() + 3);
}

void ModMapper::aim(SkPoint p) {
  fAt = p;
  fOn.clear();
  for (auto& t : targets()) if (t.r.contains(p.x(), p.y())) { fOn = t.pid; fSnap = t.r; }
  overlayMoved();
}

void ModMapper::done(const std::string& pid) {
  if (fDone) return;
  fDone = true;
  if (onDone) onDone(pid);
}

bool ModMapper::pointer(const PointerEvent& e, SkPoint p) {
  aim(p);
  // the release ends it: a press that closed the layer would leave its release to what is under it
  if (e.kind == PointerEvent::Up) done(e.button == 0 ? fOn : "");
  return true;
}

bool ModMapper::scroll(const ScrollEvent& e, SkPoint p) {  // the devices still scroll under the line
  for (View* v = window()->viewUnder(p, this); v; v = v->parent())
    if ((!e.pinch || v->pinches()) && v->scroll(e, v->toLocal(p))) break;
  invalidate();
  aim(p);
  return true;
}

bool ModMapper::key(const KeyEvent& e) {
  if (e.key != Key::Escape) return false;
  done("");
  return true;
}

}  // namespace fn::dev
