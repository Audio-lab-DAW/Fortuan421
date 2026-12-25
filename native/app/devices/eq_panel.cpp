// Fortuan Native: the Pro EQ's hands: the pointer on its graph and the controls beside it (parts of PictureView and
// DevicePanel, panel.h; the graph itself is eq.h).
#include <algorithm>
#include <cmath>

#include "devices/duck.h"
#include "devices/eq.h"
#include "devices/gauge.h"
#include "devices/panel.h"

namespace fn::dev {
using namespace fn::ui;

constexpr int kMaxBands = 12;
constexpr int kSlopes[] = {12, 24, 36, 48, 72, 96};
constexpr int kSlopeN = (int)(sizeof kSlopes / sizeof kSlopes[0]);

namespace {
// a band type as a button with its curve on it
class ShapeButton : public Button {
 public:
  ShapeButton(std::string type, std::function<void()> click) : Button("", std::move(click)), fType(std::move(type)) { width(27).height(22); }
  void paint(SkCanvas* c, const Ctx& x) override {
    Button::paint(c, x);
    eqShapeIcon(c, bounds().makeInset(6, 5.5f), fType, fOn ? SK_ColorWHITE : withAlpha(x.th.btnInk, hovered() ? 1 : .75f));
  }
  std::string describe() const override { return bandTypeName(fType); }

 private:
  std::string fType;
};
}  // namespace

// ------------------------------------------------------------------------------------------------- the graph
PictureView::~PictureView() = default;

void PictureView::hoverChanged() {
  if (fEq && !hovered()) { fEq->hover = -1; fEq->hoverX = -1; fEq->ghost.reset(); }
  if (!hovered() && !fDrag) { fHot.clear(); fUi.hover = -1; }
  if (!hovered()) fUi.at = {-1, -1};
  invalidate();
}

void PictureView::setSpectrum(const std::vector<float>& post, const std::vector<float>& pre, const std::vector<float>& moves) {
  if (!fEq) return;
  fEq->put(post, pre, moves, now());
  animate();
}

void PictureView::setDuck(int count, float key, float gain) {
  if (!fDuck) return;
  fDuck->put(count, key, gain, now());
  animate();
}

void PictureView::measured() {
  if (fInst && fInst->live) animate();
}

// a measuring device: at most 30 pictures a second, on the window's beat; where only numbers and the history show, one for
// every reading (ten a second). It rests when nothing sounds
bool PictureView::gaugeTick(double t) {
  if (t - fEqDrawn < 1 / 31.0 || !window()->beat(t)) return true;
  fEqDrawn = t;
  Gauge* g = gauges().find(fS.id);
  if (!g) return false;
  const bool more = g->step(gaugeMotion(fD, fS), t);
  auto view = fS.s.find("view");
  const bool slow = fD.type == "loud" || (fD.type == "measure" && view != fS.s.end() && (view->second == "loud" || view->second == "mini"));
  if (!slow || !more || g->readings != fSeen) {
    fSeen = g->readings;
    View::invalidate();
  }
  return more;
}

bool PictureView::tick(double t) {
  if (fInst && fInst->live) return gaugeTick(t);
  if (fDuck) {
    if (t - fEqDrawn < 1 / 31.0 || !window()->beat(t)) return true;
    fEqDrawn = t;
    const bool more = fDuck->step(t);
    if (fInst && fInst->over && more) View::invalidate(); else invalidate();  // what stands still is kept
    return more;
  }
  if (!fEq) return moveTick(t);
  if (t - fEqDrawn < 1 / 31.0 || !window()->beat(t)) return true;  // at most 30 pictures a second, on the window's beat
  fEqDrawn = t;
  const bool more = fEq->step(fS, t);
  invalidate();
  return more;
}

int PictureView::addBand(double hz, double db, std::string type, double q) {
  if ((int)fS.bands.size() >= kMaxBands) return -1;
  if (type.empty()) type = hz < 35 ? "highpass" : hz > 16000 ? "lowpass" : "peaking";
  Band b{type, hz, q > 0 ? q : type == "peaking" ? 1 : .7, 0, true};
  if (eqHasGain(b) && type != "tilt") b.g = std::round(db * 10) / 10;
  fS.bands.push_back(b);
  fEq->sel = {(int)fS.bands.size() - 1};
  invalidate();
  if (onBands) onBands(true);
  return (int)fS.bands.size() - 1;
}

bool PictureView::scroll(const ScrollEvent& e, SkPoint p) {
  if (fInst && fInst->wheel && e.dy != 0) {
    std::vector<std::string> keys;
    if (fInst->wheel(fD, fS, SkSize::Make(bounds().width(), bounds().height()), p, e.dy, keys)) sent(keys);
    return true;
  }
  if (!fEq || e.dy == 0) return false;
  const int at = fEq->hit(eqmap::inner(bounds()), fS, p);
  const std::set<int> ids = at >= 0 ? std::set<int>{at} : fEq->sel;
  bool rebuild = false;
  if (ids.empty()) return false;
  for (int i : ids) {
    if (i >= (int)fS.bands.size()) continue;
    Band& b = fS.bands[i];
    if ((e.mods & kShift) && b.dyn) b.dr = std::clamp(b.dr + (e.dy > 0 ? 1 : -1), -24.0, 24.0);
    else if (eqIsPass(b)) {  // a cut: the next slope, once per notch (a trackpad: every 30 points)
      fSlope += e.precise ? e.dy : e.dy > 0 ? 30 : -30;
      if (std::fabs(fSlope) < 30) continue;
      int k = (int)(std::lower_bound(std::begin(kSlopes), std::end(kSlopes), b.sl) - std::begin(kSlopes));
      b.sl = kSlopes[std::clamp(k + (fSlope > 0 ? 1 : -1), 0, kSlopeN - 1)];
      fSlope = 0;
      rebuild = true;
    } else {
      b.q = std::clamp(b.q * std::exp(e.dy * 0.003), 0.1, 18.0);  // up = narrower, as in the old app
    }
  }
  invalidate();
  if (onBands) onBands(rebuild);
  return true;
}

bool PictureView::eqPointer(const PointerEvent& e, SkPoint p) {
  const SkRect in = eqmap::inner(bounds());
  const double H = EqGraph::half(fS);
  auto changed = [&](bool rebuild) { invalidate(); if (onBands) onBands(rebuild); };
  auto take = [&] {  // the drag of the selected dots starts here
    fEqFrom.clear();
    fEqQ.clear();
    for (auto& b : fS.bands) { fEqFrom.push_back({b.f, b.g}); fEqQ.push_back(b.q); }
    fDrag = true;
    fMoved = false;
  };
  auto selected = [&] { invalidate(); if (onSelect) onSelect(); };
  auto& sel = fEq->sel;
  if (e.kind == PointerEvent::Down) {
    const int hit = fEq->hit(in, fS, p);
    if (e.button == 1) {
      if (hit >= 0) { sel = {hit}; selected(); }
      const SkRect w = winRect();
      if (onEqMenu) onEqMenu({w.left() + p.x(), w.top() + p.y()}, hit, eqmap::hz(in, p.x()), eqmap::db(in, p.y(), H));
      return true;
    }
    if (e.button != 0) return false;
    fLast = p;
    if (hit >= 0 && (e.mods & kAlt)) {
      fS.bands.erase(fS.bands.begin() + hit);
      sel.clear();
      if (!fS.bands.empty()) sel = {std::min(hit, (int)fS.bands.size() - 1)};
      changed(true);
      return true;
    }
    if (hit >= 0 && e.clicks >= 2) {
      fS.bands[hit].on = !fS.bands[hit].on;
      changed(true);
      return true;
    }
    if (hit < 0 && (e.clicks >= 2 || (e.mods & kAlt))) {
      addBand(eqmap::hz(in, p.x()), eqmap::db(in, p.y(), H), e.mods & kAlt ? "peaking" : "");
      return true;
    }
    if (hit < 0 && !(e.mods & kShift) && (int)fS.bands.size() < kMaxBands) {
      // a hump of the spectrum, or the curve itself: one press makes the band, the same drag sets it
      const EqGraph::Peak* k = fEq->peakAt(p);
      const bool onCurve = !k && fEq->ghost && SkPoint::Distance(*fEq->ghost, p) < 9;
      if (k || onCurve) {
        fEqNew = true;  // made once the pointer moves: a plain click changes nothing
        fEqNewHz = k ? k->hz : eqmap::hz(in, p.x());
        fEqNewQ = k ? k->q : 0;
        return true;
      }
    }
    if (hit < 0) {  // a box from here
      fEqBase = e.mods & kShift ? sel : std::set<int>{};
      fBoxing = true;
      return true;
    }
    if (e.mods & kShift) { if (!sel.erase(hit)) sel.insert(hit); selected(); }
    else if (!sel.count(hit)) { sel = {hit}; selected(); }
    take();
    fEq->held = true;
    return true;
  }
  if (e.kind == PointerEvent::Move && fEqNew) {
    if (SkPoint::Distance(p, fLast) < 3) return true;
    fEqNew = false;
    fEq->ghost.reset();
    if (addBand(fEqNewHz, 0, fEqNewQ > 0 ? "peaking" : "", fEqNewQ) < 0) return true;
    take();
    fEq->held = true;
  }
  if (e.kind == PointerEvent::Up && fEqNew) {
    fEqNew = false;
    return true;
  }
  if (e.kind == PointerEvent::Move && fBoxing) {
    SkRect b = SkRect::MakeLTRB(std::min(p.x(), fLast.x()), std::min(p.y(), fLast.y()), std::max(p.x(), fLast.x()), std::max(p.y(), fLast.y()));
    if (!fEq->box && b.width() + b.height() < 4) return true;
    fEq->box = b;
    std::set<int> got = fEqBase;
    for (int i = 0; i < (int)fS.bands.size(); ++i) {
      const SkPoint d = fEq->dot(in, fS, i);
      if (b.contains(d.x(), d.y())) got.insert(i);
    }
    sel = std::move(got);
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    if (!fMoved && SkPoint::Distance(p, fLast) < 2) return true;
    fMoved = true;
    const double k = std::pow(1000.0, (p.x() - fLast.x()) / in.width()), gs = std::max(.01, std::fabs(eqScale(fS))),
                 dg = (fLast.y() - p.y()) / in.height() * 2 * H / gs;
    const bool width = e.mods & kPrimary;  // Ctrl / Cmd: up and down is the width, the dots stay where they are
    bool woke = false;
    for (int i : sel) {
      if (i >= (int)fS.bands.size() || i >= (int)fEqFrom.size()) continue;
      Band& b = fS.bands[i];
      if (width) {
        b.f = fEqFrom[i].first;
        b.g = fEqFrom[i].second;
        if (!eqIsPass(b) && b.t != "tilt") b.q = std::clamp(fEqQ[i] * std::exp((fLast.y() - p.y()) * 0.02), 0.1, 18.0);
        woke |= !b.on;
        b.on = true;
        continue;
      }
      b.q = fEqQ[i];
      b.f = std::clamp(fEqFrom[i].first * k, 20.0, 20000.0);
      if (eqHasGain(b) && !(e.mods & kShift)) b.g = std::clamp(fEqFrom[i].second + dg * (eqScale(fS) < 0 ? -1 : 1), -30.0, 30.0);
      woke |= !b.on;
      b.on = true;
    }
    changed(woke);
    return true;
  }
  if (e.kind == PointerEvent::Up && (fDrag || fBoxing)) {
    if (fBoxing) { fEq->box.reset(); fBoxing = false; selected(); }
    fDrag = false;
    fEq->held = false;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    const int h = fEq->hit(in, fS, p);
    const float x = in.contains(p.x(), p.y()) ? p.x() : -1;
    // on a marked hump, or within reach of the curve: a band can start here
    std::optional<SkPoint> g;
    if (h < 0 && x >= 0 && (int)fS.bands.size() < kMaxBands) {
      if (const EqGraph::Peak* k = fEq->peakAt(p)) g = SkPoint{k->x, k->y};
      else if (const float y = fEq->sumY(in, fS, p.x()); std::fabs(y - p.y()) < 7) g = SkPoint{p.x(), y};
    }
    if (h != fEq->hover || x != fEq->hoverX || g != fEq->ghost) { fEq->hover = h; fEq->hoverX = x; fEq->ghost = g; invalidate(); }
  }
  return false;
}

// ------------------------------------------------------------------------------------------------- the controls
const ParamDef& eqBandParam(const std::string& key) {
  static const ParamDef f{"band.f", "Freq", "Hz", 20, 20000, 1000, true}, g{"band.g", "Gain", "dB", -30, 30, 0}, q{"band.q", "Q", "", 0.1, 18, 1, true},
      dr{"band.dr", "Range", "dB", -24, 24, -6}, th{"band.th", "Thresh", "dB", -60, 0, -24};
  return key == "band.f" ? f : key == "band.g" ? g : key == "band.q" ? q : key == "band.dr" ? dr : th;
}
double eqBandValue(const Band& b, const std::string& k) {
  return k == "band.f" ? b.f : k == "band.g" ? b.g : k == "band.q" ? b.q : k == "band.dr" ? b.dr : b.th;
}

void DevicePanel::setBand(const std::string& k, double v) {  // from a dial's right-click menu
  if (fBand < 0 || fBand >= (int)fS.bands.size()) return;
  const ParamDef& q = eqBandParam(k);
  if (Dial* d = dial(k)) { d->setValue((float)q.toNorm(v)); d->refresh(); if (d->onChange) d->onChange(d->value()); }
}

song::MeasureAsk DevicePanel::wantsMeasure() const {
  return fFolded || !fShowVis || !fS.on ? song::MeasureAsk{} : gaugeAsk(fD, fS);
}

std::string DevicePanel::wantsSpectrum() const {
  if (fD.type != "eq" || fFolded || !fShowVis || !fS.on) return "";
  auto it = fS.s.find("an");
  return it == fS.s.end() ? "post" : it->second == "off" ? "" : it->second;
}

void DevicePanel::buildEq(View* side) {
  fEqBox = side->add<View>();
  fEqBox->gap(4);
  fEqBox->minWidth(312);  // the dials beside it keep their place whatever is selected
  if (!fS.bands.empty()) fPic->eq()->sel = {0};
  fPic->onBands = [this](bool rebuild) {
    fS.preset.clear();
    if (rebuild) eqBands(); else sync();
    emit("bands");
  };
  fPic->onSelect = [this] { eqBands(); };
  fPic->onEqMenu = [this](SkPoint at, int band, double hz, double db) { band >= 0 ? eqBandMenu(band, at) : eqGraphMenu(at, hz, db); };
  eqBands();
}

void DevicePanel::eqLater() {  // a button inside the band area asked: rebuild after its click returns
  fEqDirty = true;
  wakeAt(now());
}

void DevicePanel::wake(double) {
  if (fEqDirty) {
    fEqDirty = false;
    eqBands();
  }
  if (fRcDirty) {
    fRcDirty = false;
    if (fRcOpen) buildRemotes();
  }
}

void DevicePanel::eqEdit(const std::function<void(Band&)>& f) {
  for (int i : fPic->eq()->sel) if (i < (int)fS.bands.size()) f(fS.bands[i]);
  fS.preset.clear();
  fPic->invalidate();
  eqLater();
  emit("bands");
}

void DevicePanel::eqRemove() {
  auto& sel = fPic->eq()->sel;
  for (auto it = sel.rbegin(); it != sel.rend(); ++it) if (*it < (int)fS.bands.size()) fS.bands.erase(fS.bands.begin() + *it);
  const int next = sel.empty() ? 0 : *sel.begin();
  sel.clear();
  if (!fS.bands.empty()) sel = {std::min(next, (int)fS.bands.size() - 1)};
  eqEdit([](Band&) {});
}

void DevicePanel::eqBands() {
  if (!fEqBox) return;
  fEqBox->clearChildren();
  fDials.erase(std::remove_if(fDials.begin(), fDials.end(), [](auto& d) { return d.first.rfind("band.", 0) == 0; }), fDials.end());
  auto& sel = fPic->eq()->sel;
  while (!sel.empty() && *sel.rbegin() >= (int)fS.bands.size()) sel.erase(std::prev(sel.end()));
  fBand = sel.size() == 1 ? *sel.begin() : -1;
  View* chips = fEqBox->add<View>();
  chips->row().gap(2).alignItems(1);
  for (int i = 0; i < (int)fS.bands.size(); ++i) {
    auto* b = chips->add<Button>(std::to_string(i + 1), [this, i] {
      auto& s = fPic->eq()->sel;
      if (window()->mods() & (kShift | kPrimary)) { if (!s.erase(i)) s.insert(i); }
      else s = {i};
      fPic->invalidate();
      eqLater();
    });
    b->onRightClick = [this, b, i] {
      fPic->eq()->sel = {i};
      eqLater();
      const SkRect r = b->winRect();
      eqBandMenu(i, {r.left(), r.bottom() + 2});
    };
    b->tip = "Band " + std::to_string(i + 1) + ": " + eqBandText(fS.bands[i]) + ". Shift + click adds it to the selection";
    b->setOn(sel.count(i) > 0);
    // in its band's colour; a picked one lies on the accent, where most of those colours can't be read: white there
    b->label()->colorFn = [i, b, this](const Theme& th) {
      const bool on = i < (int)fS.bands.size() && fS.bands[i].on;
      if (b->on()) return on ? th.onAccent : withAlpha(th.onAccent, 0.7f);
      return on ? eqmap::bandColor(i) : th.dis;
    };
    b->label()->refresh();
  }
  if ((int)fS.bands.size() < kMaxBands)
    chips->add<IconButton>(IconButton::Plus, [this] {  // where the bands leave the widest gap
      double best = 1000, gap = -1;
      for (int k = 0; k < 40; ++k) {
        const double hz = 30 * std::pow(600.0, k / 39.0);
        double d = 9;
        for (auto& b : fS.bands) d = std::min(d, std::fabs(std::log10(b.f / hz)));
        if (d > gap) { gap = d; best = hz; }
      }
      fS.bands.push_back(Band{"peaking", std::round(best), 1, 0, true});
      fPic->eq()->sel = {(int)fS.bands.size() - 1};
      eqEdit([](Band&) {});
    }, "Add a band");

  if (sel.size() > 1) {  // several bands
    fEqBox->add<Label>(std::to_string(sel.size()) + " bands selected", 2, Label::Ink, 600);
    View* row = fEqBox->add<View>();
    row->row().gap(4);
    row->add<Button>("Off", [this] { eqEdit([](Band& b) { b.on = false; }); });
    row->add<Button>("On", [this] { eqEdit([](Band& b) { b.on = true; }); });
    row->add<Button>("Gain 0", [this] { eqEdit([](Band& b) { b.g = 0; }); });
    row->add<Button>("Remove", [this] { eqRemove(); });
    fEqBox->add<Label>("Drag one of their dots to move them together.", 1, Label::Mut);
  }
  if (fBand < 0) {
    if (sel.empty())
      fEqBox->add<Label>(fS.bands.empty() ? "Drag the yellow line up or down to make a band.\nA double-click on the graph adds one too." : "Click a dot or a number to work on that band.\nDrag the yellow line to make a new one.", 1, Label::Mut)->lines(2);
    sync();
    relayout();
    return;
  }

  const Band& B = fS.bands[fBand];
  const SkColor col = eqmap::bandColor(fBand);
  auto strip = [&] {
    View* v = fEqBox->add<View>();
    v->row().gap(4).alignItems(1);
    return v;
  };
  auto group = [&](View* in) {  // buttons that belong together stand closer
    View* v = in->add<View>();
    v->row().gap(1);
    return v;
  };
  // the shape: one click on its picture
  View* shapes = group(strip());
  for (auto& t : kBandTypes) {
    auto* b = shapes->add<ShapeButton>(t, [this, t] { eqEdit([&](Band& x) { x.t = t; }); });
    b->setOn(B.t == t);
    b->tip = std::string(bandTypeName(t)) + (t == "tilt" ? ": turns the whole sound darker or brighter around this frequency" : "");
  }
  // its numbers
  View* nums = strip();
  DialRow* dr = nums->add<DialRow>();
  dr->row().padding(4, 4).gap(2);
  // only the dials this shape has: a cut has no gain, a shelf and a tilt no width
  std::vector<std::string> keys{"band.f"};
  if (eqHasGain(B)) keys.push_back("band.g");
  if (B.t != "lowshelf" && B.t != "highshelf" && B.t != "tilt") keys.push_back("band.q");
  if (B.dyn && eqHasGain(B)) keys.insert(keys.end(), {"band.dr", "band.th"});
  for (const std::string& k : keys) {
    const ParamDef* q = &eqBandParam(k);
    Dial* d = dr->addDial(q->label, col, 32);
    d->defaultValue = (float)q->toNorm(q->def);
    d->bipolar = q->lo < 0 && q->hi > 0;
    d->format = [q](float t) { return q->format(q->fromNorm(t)); };
    d->tip = k == "band.dr" ? "How far the band moves when its own part of the sound gets loud" : k == "band.th" ? "The level it starts to react at" : q->label;
    d->onChange = [this, q](float t) {
      if (fSyncing || fBand < 0) return;
      Band& b = fS.bands[fBand];
      const double v = q->fromNorm(t);
      (q->k == "band.f" ? b.f : q->k == "band.g" ? b.g : q->k == "band.q" ? b.q : q->k == "band.dr" ? b.dr : b.th) = v;
      if (!b.on) { b.on = true; if (fEqOn) { fEqOn->on = true; fEqOn->invalidate(); } }
      fS.preset.clear();
      fPic->invalidate();
      emit("bands");
    };
    d->onMenu = [this, q](SkPoint at) { if (fHost && fHost->knobMenu) fHost->knobMenu(fS, q->k, at); };
    fDials.push_back({q->k, d});
  }
  if (eqIsPass(B)) {  // how steep the cut is, beside its dials
    View* steep = nums->add<View>();
    steep->gap(3);
    steep->add<Label>("Slope, dB an octave", 1, Label::Mut);
    for (int row = 0; row < kSlopeN; row += 3) {
      View* g = group(steep);
      for (int k = row; k < std::min(kSlopeN, row + 3); ++k) {
        const int sl = kSlopes[k];
        auto* b = g->add<Button>(std::to_string(sl), [this, sl] { eqEdit([&](Band& x) { x.sl = sl; }); });
        b->minWidth(31);
        b->setOn(B.sl == sl);
        b->tip = std::to_string(sl) + " dB an octave (also: the wheel over its dot)";
      }
    }
  }
  // what it does: on, alone, reacting, where, away
  View* more = strip();
  fEqOn = more->add<IconButton>(IconButton::Power, [this] { const bool on = !fS.bands[fBand].on; eqEdit([&](Band& b) { b.on = on; }); }, "Band on / off (also: double-click its dot)");
  fEqOn->on = B.on;
  fEqOn->lit = col;
  auto* solo = more->add<Button>("Solo", [this] {
    const bool on = !fS.bands[fBand].solo;
    for (auto& b : fS.bands) b.solo = false;
    eqEdit([&](Band& b) { b.solo = on; });
  });
  solo->setOn(B.solo);
  solo->tip = "Hear only what this band works on";
  if (eqHasGain(B)) {
    auto* dyn = more->add<Button>("Dynamic", [this] { eqEdit([](Band& b) { b.dyn = !b.dyn; }); });
    dyn->setOn(B.dyn);
    dyn->tip = "The gain reacts to the level in this band: Range is how far, Thresh from which level";
  }
  View* place = group(more);
  static const char* const kPlace[3][3] = {{"st", "Stereo", "This band works on both sides"}, {"m", "Mid", "Only on the middle"}, {"s", "Side", "Only on the sides"}};
  for (auto& q : kPlace) {
    auto* b = place->add<Button>(q[1], [this, k = std::string(q[0])] { eqEdit([&](Band& x) { x.pl = k; }); });
    b->setOn(B.pl == q[0]);
    b->tip = q[2];
  }
  more->add<IconButton>(IconButton::Trash, [this] { eqRemove(); }, "Remove this band (also: Alt + click its dot)");
  sync();
  relayout();
}

// ---- the menus, in the web app's order
void DevicePanel::eqBandMenu(int i, SkPoint at) {
  const Band b = fS.bands[i];
  std::vector<ui::MenuItem> items;
  ui::MenuItem h;
  h.label = "Band " + std::to_string(i + 1) + " · " + bandTypeName(b.t);
  h.head = true;
  items.push_back(h);
  auto pick = [&](const std::string& l, bool on, std::function<void(Band&)> f) {
    ui::MenuItem m{l, [this, i, f] { fPic->eq()->sel = {i}; eqEdit(f); }};
    m.check = true;
    m.checked = on;
    items.push_back(m);
  };
  auto act = [&](const std::string& l, std::function<void(Band&)> f) { items.push_back({l, [this, i, f] { fPic->eq()->sel = {i}; eqEdit(f); }}); };
  for (auto& t : kBandTypes) pick(bandTypeName(t), b.t == t, [t](Band& x) { x.t = t; });
  items.push_back({"-"});
  if (eqIsPass(b)) {
    for (int s : kSlopes) pick(std::to_string(s) + " dB/oct", b.sl == s, [s](Band& x) { x.sl = s; });
    items.push_back({"-"});
  }
  pick("Stereo", b.pl == "st", [](Band& x) { x.pl = "st"; });
  pick("Mid only", b.pl == "m", [](Band& x) { x.pl = "m"; });
  pick("Side only", b.pl == "s", [](Band& x) { x.pl = "s"; });
  items.push_back({"-"});
  if (eqHasGain(b)) act(b.dyn ? "Make static" : "Make dynamic", [](Band& x) { x.dyn = !x.dyn; });
  items.push_back({b.solo ? "Unsolo" : "Solo band", [this, i] {
    const bool on = !fS.bands[i].solo;
    for (auto& x : fS.bands) x.solo = false;
    fPic->eq()->sel = {i};
    eqEdit([&](Band& x) { x.solo = on; });
  }});
  act(b.on ? "Bypass band" : "Enable band", [](Band& x) { x.on = !x.on; });
  ui::MenuItem del{"Delete band", [this, i] { fPic->eq()->sel = {i}; eqRemove(); }};
  del.danger = true;
  items.push_back(del);
  openMenu(*window(), items, at);
}

std::vector<ui::MenuItem> DevicePanel::eqDisplayItems() {
  std::vector<ui::MenuItem> items;
  auto head = [&](const char* t) { ui::MenuItem m; m.label = t; m.head = true; items.push_back(m); };
  auto chips = [&](const char* title, const std::vector<std::pair<std::string, std::string>>& opts, const std::string& cur, std::function<void(const std::string&)> set) {
    head(title);
    ui::MenuItem row;
    row.label = title;
    row.chips = true;
    for (auto& [v, l] : opts) {
      ui::MenuItem m{l, [set, v = v] { set(v); }};
      m.check = m.keep = true;
      m.checked = v == cur;
      row.kids.push_back(m);
    }
    items.push_back(row);
  };
  auto view = [this](const char* key) {
    return [this, key](const std::string& v) {
      fS.eqs[key] = v;
      if (std::string(key) == "pk") fPic->eq()->resetPeak();
      fPic->invalidate();
      emit("eqs");
    };
  };
  const EqDisplay d = EqDisplay::of(fS);
  chips("Spectrum", {{"off", "Off"}, {"post", "Post"}, {"prepost", "Pre+Post"}}, fS.s.count("an") ? fS.s.at("an") : "post", [this](const std::string& v) {
    fS.s["an"] = v;
    sync();
    fPic->invalidate();
    emit("c:an");
  });
  chips("Analyser speed", {{"s", "Slow"}, {"m", "Medium"}, {"f", "Fast"}, {"v", "Very fast"}}, d.speed, view("sp"));
  chips("Resolution", {{"l", "Low"}, {"m", "Medium"}, {"h", "High"}, {"x", "Maximum"}}, d.res, view("res"));
  chips("Tilt, dB an octave", {{"0", "0"}, {"3", "3"}, {"4.5", "4.5"}, {"6", "6"}}, d.tilt == 4.5 ? "4.5" : std::to_string((int)d.tilt), view("tilt"));
  chips("Range", {{"60", "60 dB"}, {"90", "90 dB"}, {"120", "120 dB"}}, std::to_string(d.range), view("rng"));
  chips("Peak line", {{"off", "Off"}, {"hold", "Hold"}, {"freeze", "Freeze"}}, d.peak, view("pk"));
  chips("Gain range of the graph", {{"6", "6 dB"}, {"12", "12 dB"}, {"24", "24 dB"}, {"30", "30 dB"}}, std::to_string(d.gain), view("gr"));
  items.push_back({"Reset the peak line", [this] { fPic->eq()->resetPeak(); fPic->invalidate(); }});
  return items;
}

void DevicePanel::eqDisplayMenu() {
  const SkRect r = fEqDisplay->winRect();
  openMenu(*window(), eqDisplayItems(), {r.left(), r.bottom() + 2});
}

void DevicePanel::eqGraphMenu(SkPoint at, double hz, double db) {
  std::vector<ui::MenuItem> items;
  ui::MenuItem h;
  h.label = "Add band";
  h.head = true;
  items.push_back(h);
  for (size_t i = 0; i < kBandTypes.size(); i += 4) {  // two rows of four, as the web app's grid
    ui::MenuItem row;
    row.label = "Add band";
    row.chips = true;
    for (size_t k = i; k < std::min(kBandTypes.size(), i + 4); ++k) {
      ui::MenuItem m{bandTypeName(kBandTypes[k]), [this, t = kBandTypes[k], hz, db] { fPic->addBand(hz, db, t); }};
      m.disabled = (int)fS.bands.size() >= kMaxBands;
      row.kids.push_back(m);
    }
    items.push_back(row);
  }
  for (auto& m : eqDisplayItems()) items.push_back(m);
  openMenu(*window(), items, at);
}

}  // namespace fn::dev
