// Fortuan Native: the Pro EQ's hands: the pointer on its graph and the controls beside it (parts of PictureView and
// DevicePanel, panel.h; the graph itself is eq.h).
#include <algorithm>
#include <cmath>

#include "devices/duck.h"
#include "devices/eq.h"
#include "devices/panel.h"

namespace fn::dev {
using namespace fn::ui;

constexpr int kMaxBands = 12;
constexpr int kSlopes[] = {12, 24, 36, 48};

// ------------------------------------------------------------------------------------------------- the graph
PictureView::~PictureView() = default;

void PictureView::hoverChanged() {
  if (fEq && !hovered()) { fEq->hover = -1; fEq->hoverX = -1; }
  if (!hovered() && !fDrag) { fHot.clear(); fUi.hover = -1; }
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

bool PictureView::tick(double t) {
  if (fDuck) {
    if (t - fEqDrawn < 1 / 31.0) return true;
    fEqDrawn = t;
    invalidate();
    return fDuck->step(t);
  }
  if (!fEq) return moveTick(t);
  if (t - fEqDrawn < 1 / 31.0) return true;  // at most 30 pictures a second
  fEqDrawn = t;
  const bool more = fEq->step(fS, t);
  invalidate();
  return more;
}

int PictureView::addBand(double hz, double db, std::string type) {
  if ((int)fS.bands.size() >= kMaxBands) return -1;
  if (type.empty()) type = hz < 35 ? "highpass" : hz > 16000 ? "lowpass" : "peaking";
  Band b{type, hz, type == "peaking" ? 1 : .7, 0, true};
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
      b.sl = kSlopes[std::clamp(k + (fSlope > 0 ? 1 : -1), 0, 3)];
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
  auto changed = [&](bool rebuild) { invalidate(); if (onBands) onBands(rebuild); };
  auto selected = [&] { invalidate(); if (onSelect) onSelect(); };
  auto& sel = fEq->sel;
  if (e.kind == PointerEvent::Down) {
    const int hit = fEq->hit(in, fS, p);
    if (e.button == 1) {
      if (hit >= 0) { sel = {hit}; selected(); }
      const SkRect w = winRect();
      if (onEqMenu) onEqMenu({w.left() + p.x(), w.top() + p.y()}, hit, eqmap::hz(in, p.x()), eqmap::db(in, p.y()));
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
      addBand(eqmap::hz(in, p.x()), eqmap::db(in, p.y()), e.mods & kAlt ? "peaking" : "");
      return true;
    }
    if (hit < 0) {  // a box from here
      fEqBase = e.mods & kShift ? sel : std::set<int>{};
      fBoxing = true;
      return true;
    }
    if (e.mods & kShift) { if (!sel.erase(hit)) sel.insert(hit); selected(); }
    else if (!sel.count(hit)) { sel = {hit}; selected(); }
    fEqFrom.clear();
    for (auto& b : fS.bands) fEqFrom.push_back({b.f, b.g});
    fDrag = true;
    fMoved = false;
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
                 dg = (fLast.y() - p.y()) / in.height() * 48 / gs;
    bool woke = false;
    for (int i : sel) {
      if (i >= (int)fS.bands.size() || i >= (int)fEqFrom.size()) continue;
      Band& b = fS.bands[i];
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
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move) {
    const int h = fEq->hit(in, fS, p);
    const float x = in.contains(p.x(), p.y()) ? p.x() : -1;
    if (h != fEq->hover || x != fEq->hoverX) { fEq->hover = h; fEq->hoverX = x; invalidate(); }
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

std::string DevicePanel::wantsSpectrum() const {
  if (fD.type != "eq" || fFolded || !fShowVis || !fS.on) return "";
  auto it = fS.s.find("an");
  return it == fS.s.end() ? "post" : it->second == "off" ? "" : it->second;
}

void DevicePanel::buildEq(View* side) {
  fEqBox = side->add<View>();
  fEqBox->gap(4);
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
    b->label()->colorFn = [i, this](const Theme& th) { return i < (int)fS.bands.size() && fS.bands[i].on ? eqmap::bandColor(i) : th.dis; };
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
  if (fBand < 0) { sync(); relayout(); return; }

  const Band& B = fS.bands[fBand];
  View* row = fEqBox->add<View>();
  row->row().gap(6).alignItems(0);
  DialRow* dr = row->add<DialRow>();
  dr->row().padding(4, 4).gap(2);
  std::vector<std::string> keys{"band.f", "band.g", "band.q"};
  if (B.dyn && eqHasGain(B)) keys.insert(keys.end(), {"band.dr", "band.th"});
  for (const std::string& k : keys) {
    const ParamDef* q = &eqBandParam(k);
    Dial* d = dr->addDial(q->label, eqmap::bandColor(fBand), 32);
    d->defaultValue = (float)q->toNorm(q->def);
    d->bipolar = q->lo < 0 && q->hi > 0;
    d->format = [q](float t) { return q->format(q->fromNorm(t)); };
    d->tip = k == "band.dr" ? "How far the band moves when its own part of the sound gets loud" : k == "band.th" ? "The level it starts to react at" : q->label;
    d->onChange = [this, q](float t) {
      if (fSyncing || fBand < 0) return;
      Band& b = fS.bands[fBand];
      const double v = q->fromNorm(t);
      (q->k == "band.f" ? b.f : q->k == "band.g" ? b.g : q->k == "band.q" ? b.q : q->k == "band.dr" ? b.dr : b.th) = v;
      if (!b.on) { b.on = true; if (fEqOn) fEqOn->setOn(true); }
      fS.preset.clear();
      fPic->invalidate();
      emit("bands");
    };
    fDials.push_back({q->k, d});
  }
  View* col = row->add<View>();
  col->gap(4);
  auto menuUnder = [this](Button* b, std::vector<ui::MenuItem> items) {
    const SkRect r = b->winRect();
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
  };
  auto* type = col->add<Button>(bandTypeName(B.t));
  type->onClick = [this, type, menuUnder] {
    std::vector<ui::MenuItem> items;
    for (auto& t : kBandTypes) {
      ui::MenuItem m{bandTypeName(t), [this, t] { eqEdit([&](Band& b) { b.t = t; }); }};
      m.check = true;
      m.checked = fS.bands[fBand].t == t;
      items.push_back(m);
    }
    menuUnder(type, std::move(items));
  };
  fEqOn = col->add<Button>("On");
  fEqOn->toggles();
  fEqOn->setOn(B.on);
  fEqOn->onClick = [this] { const bool on = fEqOn->on(); eqEdit([&](Band& b) { b.on = on; }); };
  col->add<Button>("Remove", [this] { eqRemove(); });

  View* more = fEqBox->add<View>();
  more->row().gap(4).alignItems(1);
  auto* solo = more->add<Button>("Solo", [this] {
    const bool on = !fS.bands[fBand].solo;
    for (auto& b : fS.bands) b.solo = false;
    eqEdit([&](Band& b) { b.solo = on; });
  });
  solo->setOn(B.solo);
  solo->tip = "Hear only this band";
  if (eqHasGain(B)) {
    auto* dyn = more->add<Button>("Dynamic", [this] { eqEdit([](Band& b) { b.dyn = !b.dyn; }); });
    dyn->setOn(B.dyn);
    dyn->tip = "The gain reacts to the level in this band";
  }
  View* place = more->add<View>();
  place->row().gap(1);
  static const char* const kPlace[3][3] = {{"st", "Stereo", "This band works on both sides"}, {"m", "Mid", "Only on the middle"}, {"s", "Side", "Only on the sides"}};
  for (auto& q : kPlace) {
    auto* b = place->add<Button>(q[1], [this, k = std::string(q[0])] { eqEdit([&](Band& x) { x.pl = k; }); });
    b->setOn(B.pl == q[0]);
    b->tip = q[2];
  }
  if (eqIsPass(B)) {
    auto* sl = more->add<Button>(std::to_string(B.sl) + " dB/oct");
    sl->tip = "How steep the cut is";
    sl->onClick = [this, sl, menuUnder] {
      std::vector<ui::MenuItem> items;
      for (int s : kSlopes) {
        ui::MenuItem m{std::to_string(s) + " dB/oct", [this, s] { eqEdit([&](Band& b) { b.sl = s; }); }};
        m.check = true;
        m.checked = fS.bands[fBand].sl == s;
        items.push_back(m);
      }
      menuUnder(sl, std::move(items));
    };
  }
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
