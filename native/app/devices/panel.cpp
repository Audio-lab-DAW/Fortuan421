// Fortuan Native (task NUI stage 9): device panels (see panel.h).
#include "devices/panel.h"

#include <algorithm>
#include <cmath>

#include "include/core/SkCanvas.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "yoga/Yoga.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
SkPaint line(SkColor c, float w) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(w);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  p.setColor(c);
  return p;
}
constexpr float kPanelH = 214;   // the page's device height
constexpr float kPicW = 196, kPicH = 150;
}  // namespace

void drawMapIcon(SkCanvas* c, const SkRect& r, SkColor col, float w) {
  // a folded map: three panels, zig-zag top and bottom, a route across
  float x0 = r.left(), x3 = r.right(), y0 = r.top(), y1 = r.bottom();
  float x1 = x0 + r.width() / 3, x2 = x0 + 2 * r.width() / 3, d = r.height() * 0.12f;
  SkPathBuilder p;
  p.moveTo(x0, y0 + d).lineTo(x1, y0).lineTo(x2, y0 + d).lineTo(x3, y0).lineTo(x3, y1 - d).lineTo(x2, y1).lineTo(x1, y1 - d)
      .lineTo(x0, y1).close();
  c->drawPath(p.detach(), line(col, w));
  c->drawLine(x1, y0, x1, y1 - d, line(withAlpha(col, 0.7f), w * 0.8f));
  c->drawLine(x2, y0 + d, x2, y1, line(withAlpha(col, 0.7f), w * 0.8f));
}

// ------------------------------------------------------------------------------------------------- IconButton
IconButton::IconButton(Icon i, std::function<void()> click, std::string t) : onClick(std::move(click)), fIcon(i) {
  tip = std::move(t);
  width(20).height(18);
}

void IconButton::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkColor ink = on && lit ? lit : (hovered() ? x.th.ink : x.th.lab);
  if (hovered() || fDown) {
    SkPaint bg;
    bg.setAntiAlias(true);
    bg.setColor(withAlpha(x.th.ink, fDown ? 0.16f : 0.08f));
    c->drawRRect(SkRRect::MakeRectXY(b, 3, 3), bg);
  }
  SkRect r = SkRect::MakeXYWH(b.centerX() - 5.5f, b.centerY() - 5.5f, 11, 11);
  SkPaint p = line(ink, 1.5f);
  switch (fIcon) {
    case Power: {
      SkPathBuilder a;
      a.addArc(r, -60, 300);
      c->drawPath(a.detach(), p);
      c->drawLine(r.centerX(), r.top() - 1, r.centerX(), r.centerY(), p);
      if (on && lit) {
        SkPaint g;
        g.setAntiAlias(true);
        g.setColor(withAlpha(lit, 0.25f));
        c->drawCircle(r.centerX(), r.centerY(), 8, g);
      }
      break;
    }
    case Map: drawMapIcon(c, r.makeOutset(1, 0), ink, 1.3f); break;
    case Fold: c->drawLine(r.left(), r.centerY(), r.right(), r.centerY(), p); break;
    case Close:
      c->drawLine(r.left() + 1, r.top() + 1, r.right() - 1, r.bottom() - 1, p);
      c->drawLine(r.right() - 1, r.top() + 1, r.left() + 1, r.bottom() - 1, p);
      break;
    case Prev: case Next: {
      float s = fIcon == Prev ? 1 : -1, cx = r.centerX();
      SkPathBuilder a;
      a.moveTo(cx + 2.5f * s, r.top() + 1).lineTo(cx - 2.5f * s, r.centerY()).lineTo(cx + 2.5f * s, r.bottom() - 1);
      c->drawPath(a.detach(), p);
      break;
    }
    case Plus:
      c->drawLine(r.left(), r.centerY(), r.right(), r.centerY(), p);
      c->drawLine(r.centerX(), r.top(), r.centerX(), r.bottom(), p);
      break;
  }
}

bool IconButton::pointer(const PointerEvent& e, SkPoint p) {
  if (e.button != 0) return false;
  if (e.kind == PointerEvent::Down) { fDown = true; invalidate(); return true; }
  if (e.kind == PointerEvent::Up && fDown) {
    fDown = false;
    invalidate();
    if (bounds().contains(p.x(), p.y()) && onClick) onClick();
    return true;
  }
  return fDown;
}

// ------------------------------------------------------------------------------------------------- PictureView
PictureView::PictureView(const DeviceDef& d, DeviceState& s, float w, float h) : fD(d), fS(s), fPair(touchPair(d)) {
  width(w).height(h);
  tip = fPair.x ? "Drag the picture: " + fPair.x->label + (fPair.y ? " left/right, " + fPair.y->label + " up/down" : "") : "";
}

void PictureView::paint(SkCanvas* c, const Ctx& x) {
  drawPicture(c, bounds(), PicArgs{fD, fS, fD.color, x.th, false, live});
  if ((fDrag || hovered()) && (fPair.x || fPair.y)) {  // numbers while touching (the page's instrument touch engine)
    std::string t;
    if (fPair.x) t += fPair.x->label + " " + fPair.x->format(fS.get(fD, fPair.x->k));
    if (fPair.y) t += (t.empty() ? "" : "   ") + fPair.y->label + " " + fPair.y->format(fS.get(fD, fPair.y->k));
    auto para = x.text.paragraph(t, x.th.fs1, withAlpha(x.th.ink, fDrag ? 0.95f : 0.6f), bounds().width() - 12);
    para->paint(c, 6, bounds().bottom() - 18);
  }
}

bool PictureView::scroll(const ScrollEvent& e, SkPoint) {
  if (fD.type != "eq" || selBand < 0 || selBand >= (int)fS.bands.size()) return false;
  auto& b = fS.bands[selBand];
  b.q = std::clamp(b.q * std::pow(1.01, -e.dy), 0.1, 18.0);
  invalidate();
  if (onBand) onBand(selBand, false);
  return true;
}

bool PictureView::pointer(const PointerEvent& e, SkPoint p) {
  if (fD.type == "eq") {  // the band editor
    SkRect in = eqmap::inner(bounds());
    auto dotOf = [&](const Band& b) {
      bool cut = b.t == "highpass" || b.t == "lowpass" || b.t == "notch" || b.t == "bandpass";
      return SkPoint{eqmap::x(in, b.f), cut ? in.centerY() : eqmap::y(in, b.g)};
    };
    if (e.kind == PointerEvent::Down && e.button == 0) {
      int hit = -1;
      float best = 12;
      for (int i = 0; i < (int)fS.bands.size(); ++i) {
        float d = SkPoint::Distance(dotOf(fS.bands[i]), p);
        if (d < best) { best = d; hit = i; }
      }
      if (hit >= 0 && (e.mods & kAlt)) {
        fS.bands.erase(fS.bands.begin() + hit);
        selBand = std::min(selBand, (int)fS.bands.size() - 1);
        invalidate();
        if (onBand) onBand(selBand, true);
        return true;
      }
      if (hit < 0 && e.clicks >= 2 && fS.bands.size() < 12) {
        fS.bands.push_back(Band{"peaking", eqmap::hz(in, p.x()), 1, eqmap::db(in, p.y()), true});
        selBand = (int)fS.bands.size() - 1;
        invalidate();
        if (onBand) onBand(selBand, true);
        return true;
      }
      if (hit < 0) return false;
      selBand = hit;
      fDrag = true;
      fLast = p;
      if (onBand) onBand(hit, false);
      invalidate();
      return true;
    }
    if (e.kind == PointerEvent::Move && fDrag && selBand >= 0 && selBand < (int)fS.bands.size()) {
      auto& b = fS.bands[selBand];
      b.f = eqmap::hz(in, p.x());
      if (b.t != "highpass" && b.t != "lowpass" && b.t != "notch" && b.t != "bandpass") b.g = eqmap::db(in, p.y());
      b.on = true;
      invalidate();
      if (onBand) onBand(selBand, false);
      return true;
    }
    if (e.kind == PointerEvent::Up && fDrag) { fDrag = false; invalidate(); return true; }
    return false;
  }
  if (e.button != 0 && e.kind != PointerEvent::Move) return false;
  if (e.kind == PointerEvent::Down) {
    if (!fPair.x && !fPair.y) return false;
    fDrag = true;
    fLast = p;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Move && fDrag) {
    float k = (e.mods & kShift) ? 0.1f : 1.f;
    auto move = [&](const ParamDef* q, float d) {
      if (!q) return;
      double t = q->toNorm(fS.get(fD, q->k)) + d * k;
      fS.v[q->k] = q->fromNorm(std::clamp(t, 0.0, 1.0));
      if (onTouch) onTouch(q->k);
    };
    move(fPair.x, (p.x() - fLast.x()) / bounds().width());
    move(fPair.y, (fLast.y() - p.y()) / bounds().height());
    fLast = p;
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up && fDrag) {
    fDrag = false;
    invalidate();
    return true;
  }
  return false;
}

// ------------------------------------------------------------------------------------------------- DevicePanel
DevicePanel::DevicePanel(const DeviceDef& d, DeviceState s, DeviceHost* host) : fD(d), fS(std::move(s)), fHost(host) {
  build();
}

void DevicePanel::paint(SkCanvas* c, const Ctx& x) {
  SkRect b = bounds();
  SkRRect rr = SkRRect::MakeRectXY(b, 7, 7);
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(mix(x.th.panel, x.th.bg, 0.85f));
  c->drawRRect(rr, p);
  // the device colour: top line and a faint header tint
  c->save();
  c->clipRRect(rr, true);
  p.setColor(withAlpha(fD.color, fS.on ? 0.9f : 0.3f));
  c->drawRect(SkRect::MakeXYWH(0, 0, b.width(), 2), p);
  p.setColor(withAlpha(fD.color, 0.07f));
  c->drawRect(SkRect::MakeXYWH(0, 2, b.width(), 22), p);
  c->restore();
  c->drawRRect(rr, line(withAlpha(SK_ColorBLACK, 0.55f), 1));
}

std::string DevicePanel::presetText() const {
  for (auto& p : fD.presets)
    if (p.id == fS.preset) return p.name;
  return fD.presets.empty() ? "No presets" : "Presets";
}

void DevicePanel::build() {
  height(kPanelH).padding(0).alignItems(3);
  clips = true;
  // ---- title strip
  View* head = add<View>();
  head->row().alignItems(1).height(24).padding(3, 6).gap(4);
  fPower = head->add<IconButton>(IconButton::Power, [this] {
    fS.on = !fS.on;
    fPower->on = fS.on;
    fPower->invalidate();
    invalidate();
    emit("on");
  }, "On / off");
  fPower->on = fS.on;
  fPower->lit = fD.color;
  fName = head->add<Label>(fD.name, 2, Label::Ink, 600);
  fName->grow(1).shrink(1);
  head->add<IconButton>(IconButton::Map, [this] { if (fHost && fHost->modulators) fHost->modulators(fS.id); }, "Modulators");
  head->add<IconButton>(IconButton::Fold, [this] { setFolded(!fFolded); }, "Fold");
  head->add<IconButton>(IconButton::Close, [this] { if (fHost && fHost->remove) fHost->remove(fS.id); }, "Remove");
  // ---- body: picture | parameters
  fBody = add<View>();
  fBody->row().grow(1).padding(4, 8).gap(10);
  fPic = fBody->add<PictureView>(fD, fS, fD.type == "eq" ? 300 : kPicW, kPicH);
  fPic->onTouch = [this](const std::string& k) { sync(); emit(k); };
  if (wantsLive()) {  // stage 9b: a level meter at the picture's right edge (drawn in the window's one meter pass)
    fPic->live = &fLive;
    fPic->row().justify(2).alignItems(2).padding(6);
    fMeter = fPic->add<MeterView>(MeterView::StereoBar, 8, kPicH - 12);
  }
  View* side = fBody->add<View>();
  side->alignItems(0).gap(4);
  // the preset row (top left) with the tabs next to it
  View* top = side->add<View>();
  top->row().alignItems(1).gap(3);
  top->add<IconButton>(IconButton::Prev, [this] { stepPreset(-1); }, "Previous preset");
  auto* pb = top->add<PresetButton>(presetText());
  pb->onStep = [this](int d) { stepPreset(d); };
  pb->tip = "Presets (scroll to step through them)";
  pb->minWidth(96);
  fPresetLabel = pb->label();
  pb->onClick = [this, pb] {
    std::vector<ui::MenuItem> items;
    std::string folder;
    std::vector<ui::MenuItem>* into = &items;
    for (int i = 0; i < (int)fD.presets.size(); ++i) {
      auto& p = fD.presets[i];
      if (p.folder != folder) {  // the page's "Group|Name" presets: one submenu per group
        folder = p.folder;
        if (folder.empty()) into = &items;
        else {
          items.push_back(ui::MenuItem{folder});
          into = &items.back().kids;
        }
      }
      ui::MenuItem m{p.name, [this, i] { applyPreset(i); }};
      m.check = true;
      m.checked = p.id == fS.preset;
      into->push_back(m);
    }
    if (items.empty()) items.push_back(ui::MenuItem{"No presets yet", nullptr, "", false, false, false, true});
    SkRect r = pb->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  top->add<IconButton>(IconButton::Next, [this] { stepPreset(1); }, "Next preset");
  fTabsBar = top->add<View>();
  fTabsBar->row().gap(2);
  YGNodeStyleSetMargin(fTabsBar->node(), YGEdgeLeft, 8);
  for (int i = 0; i < (int)fD.tabs.size() && fD.tabs.size() > 1; ++i) {
    auto* b = fTabsBar->add<Button>(fD.tabs[i].name, [this, i] { selectTab(i); });
    b->tip = fD.tabs[i].tip;
    fTabBtns.push_back(b);
  }
  View* pagesIn = side;
  if (fD.type == "eq") {  // the band editor, with the EQ's own dials beside it
    pagesIn = side->add<View>();
    pagesIn->row().gap(8).alignItems(0);
    buildEq(pagesIn);
  }
  // pages
  for (auto& t : fD.tabs) {
    View* page = pagesIn->add<View>();
    page->row().wrap().gap(6).alignItems(0);
    for (auto& s : t.sections) {
      View* sec = page->add<View>();
      sec->gap(3);
      std::vector<const ParamDef*> ps;
      for (auto& k : s.params) if (auto* q = fD.param(k)) ps.push_back(q);
      if (t.sections.size() > 1 && !s.name.empty()) sec->add<Label>(s.name, 1, Label::Mut, 600);
      View* bodyRow = sec->add<View>();
      bodyRow->row().gap(6).alignItems(0);
      View* dialsCol = bodyRow->add<View>();
      dialsCol->gap(3);
      // dials in rows of 6 on one lit screen per row
      for (size_t i = 0; i < ps.size(); i += 6) {
        DialRow* row = dialsCol->add<DialRow>();
        row->row().padding(4, 4).gap(2);
        for (size_t j = i; j < std::min(ps.size(), i + 6); ++j) {
          const ParamDef* q = ps[j];
          Dial* d = row->addDial(q->label, fD.color, ps.size() > 6 ? 28 : 32);
          d->defaultValue = (float)q->toNorm(q->def);
          d->bipolar = q->lo < 0 && q->hi > 0;
          d->format = [q](float t) { return q->format(q->fromNorm(t)); };
          d->tip = q->label;
          d->onChange = [this, q](float t) {
            if (fSyncing) return;
            fS.v[q->k] = q->fromNorm(t);
            fS.preset.clear();
            fPic->invalidate();
            emit(q->k);
          };
          fDials.push_back({q->k, d});
        }
      }
      if (!s.choices.empty()) {
        // choices: under one row of dials, beside two (a column that wraps into more columns)
        View* cr;
        if (ps.size() > 6 || (ps.empty() && s.choices.size() > 4)) {
          cr = bodyRow->add<View>();
          cr->wrap().gap(4).height(ps.empty() ? 150 : 140);
        } else {
          cr = dialsCol->add<View>();
          cr->row().wrap().gap(4);
        }
        for (auto& k : s.choices) {
          const ChoiceDef* ch = fD.choice(k);
          if (!ch) continue;
          auto* b = cr->add<Button>(ch->label);
          b->tip = ch->label;
          if (ch->check) {
            b->toggles();
            b->onClick = [this, ch, b] {
              fS.s[ch->k] = b->on() ? "1" : "0";
              emit("c:" + ch->k);
            };
          } else {
            b->onClick = [this, ch, b] {
              std::vector<ui::MenuItem> items;
              for (auto& [v, l] : ch->opts) {
                ui::MenuItem m{l, [this, ch, v = v] { fS.s[ch->k] = v; sync(); emit("c:" + ch->k); }};
                m.check = true;
                m.checked = fS.s[ch->k] == v;
                items.push_back(m);
              }
              SkRect r = b->winRect();
              openMenu(*window(), items, {r.left(), r.bottom() + 2});
            };
          }
          fChoices.push_back({k, b});
        }
      }
    }
    fPages.push_back(page);
  }
  selectTab(0);
  sync();
}

// ---- Pro EQ: band chips, then the selected band's frequency / gain / width, type, on and remove
void DevicePanel::buildEq(View* side) {
  fEqBox = side->add<View>();
  fEqBox->gap(4);
  fPic->selBand = fS.bands.empty() ? -1 : 0;
  fPic->onBand = [this](int b, bool rebuild) {
    fS.preset.clear();
    if (rebuild) { fBand = b; eqBands(); }
    else if (b != fBand) selectBand(b);
    else sync();
    emit("bands");
  };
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
}

void DevicePanel::selectBand(int i) {
  fBand = i;
  fPic->selBand = i;
  eqBands();
}

void DevicePanel::eqBands() {
  if (!fEqBox) return;
  fEqBox->clearChildren();
  fDials.erase(std::remove_if(fDials.begin(), fDials.end(), [](auto& d) { return d.first.rfind("band.", 0) == 0; }), fDials.end());
  fBand = fS.bands.empty() ? -1 : std::clamp(fBand, 0, (int)fS.bands.size() - 1);
  fPic->selBand = fBand;
  View* chips = fEqBox->add<View>();
  chips->row().gap(2).alignItems(1);
  for (int i = 0; i < (int)fS.bands.size(); ++i) {
    auto* b = chips->add<Button>(std::to_string(i + 1), [this, i] { fBand = i; eqLater(); });
    b->tip = std::string("Band ") + std::to_string(i + 1) + ": " + bandTypeName(fS.bands[i].t);
    b->setOn(i == fBand);
    b->label()->colorFn = [i, this](const Theme& th) { return fS.bands[i].on ? eqmap::bandColor(i) : th.dis; };
    b->label()->refresh();
  }
  if (fS.bands.size() < 12)
    chips->add<IconButton>(IconButton::Plus, [this] {
      fS.bands.push_back(Band{"peaking", 1000, 1, 0, true});
      fBand = (int)fS.bands.size() - 1;
      eqLater();
      fPic->invalidate();
      emit("bands");
    }, "Add a band");
  if (fBand < 0) { relayout(); return; }
  Band& B = fS.bands[fBand];
  View* row = fEqBox->add<View>();
  row->row().gap(6).alignItems(0);
  DialRow* dr = row->add<DialRow>();
  dr->row().padding(4, 4).gap(2);
  static const ParamDef kF{"band.f", "Freq", "Hz", 20, 20000, 1000, true}, kG{"band.g", "Gain", "dB", -18, 18, 0},
      kQ{"band.q", "Q", "", 0.1, 18, 1, true};
  for (const ParamDef* q : {&kF, &kG, &kQ}) {
    Dial* d = dr->addDial(q->label, eqmap::bandColor(fBand), 32);
    d->defaultValue = (float)q->toNorm(q->def);
    d->bipolar = q == &kG;
    d->format = [q](float t) { return q->format(q->fromNorm(t)); };
    d->onChange = [this, q](float t) {
      if (fSyncing || fBand < 0) return;
      Band& b = fS.bands[fBand];
      double v = q->fromNorm(t);
      if (q->k == "band.f") b.f = v; else if (q->k == "band.g") b.g = v; else b.q = v;
      b.on = true;
      fS.preset.clear();
      fPic->invalidate();
      emit("bands");
    };
    fDials.push_back({q->k, d});
  }
  View* col = row->add<View>();
  col->gap(4);
  auto* type = col->add<Button>(bandTypeName(B.t));
  type->onClick = [this, type] {
    std::vector<ui::MenuItem> items;
    for (auto& t : kBandTypes) {
      ui::MenuItem m{bandTypeName(t), [this, t] { fS.bands[fBand].t = t; eqLater(); fPic->invalidate(); emit("bands"); }};
      m.check = true;
      m.checked = fS.bands[fBand].t == t;
      items.push_back(m);
    }
    SkRect r = type->winRect();
    openMenu(*window(), items, {r.left(), r.bottom() + 2});
  };
  auto* on = col->add<Button>("On");
  on->toggles();
  on->setOn(B.on);
  on->onClick = [this, on] { fS.bands[fBand].on = on->on(); eqLater(); fPic->invalidate(); emit("bands"); };
  col->add<Button>("Remove", [this] {
    fS.bands.erase(fS.bands.begin() + fBand);
    eqLater();
    fPic->invalidate();
    emit("bands");
  });
  sync();
  relayout();
}

void DevicePanel::sync() {
  fSyncing = true;
  for (auto& [k, d] : fDials) {
    if (k.rfind("band.", 0) == 0) {
      if (fBand < 0 || fBand >= (int)fS.bands.size()) continue;
      const Band& b = fS.bands[fBand];
      double v = k == "band.f" ? b.f : k == "band.g" ? b.g : b.q;
      ParamDef q{k, "", k == "band.f" ? "Hz" : k == "band.g" ? "dB" : "", k == "band.f" ? 20. : k == "band.g" ? -18. : 0.1,
                 k == "band.f" ? 20000. : k == "band.g" ? 18. : 18., 0, k != "band.g"};
      d->setValue((float)q.toNorm(v));
      d->refresh();
      continue;
    }
    const ParamDef* q = fD.param(k);
    d->setValue((float)q->toNorm(fS.get(fD, k)));
    d->refresh();
  }
  for (auto& [k, b] : fChoices) {
    const ChoiceDef* ch = fD.choice(k);
    std::string v = fS.s.count(k) ? fS.s.at(k) : "";
    if (ch->check) b->setOn(v == "1" || v == "true");
    else {
      std::string shown = ch->label;
      for (auto& [ov, ol] : ch->opts)
        if (ov == v) shown = ch->label + ": " + ol;
      if (shown.size() > 30) {  // keep the button short; the whole text is in its tooltip
        b->tip = shown;
        size_t cut = 28;
        while (cut > 0 && (shown[cut] & 0xC0) == 0x80) --cut;  // not inside a UTF-8 character
        shown = shown.substr(0, cut) + "\xE2\x80\xA6";
      }
      b->setText(shown);
    }
  }
  if (fPresetLabel) fPresetLabel->setText(presetText());
  fPower->on = fS.on;
  fPower->invalidate();
  fPic->invalidate();
  fSyncing = false;
}

void DevicePanel::emit(const std::string& k) {
  if (fHost && fHost->changed) fHost->changed(fS, k);
}

void DevicePanel::setState(const DeviceState& s) {
  fS = s;
  if (fEqBox) eqBands();
  sync();
  invalidate();
}

void DevicePanel::setValue(const std::string& k, double v) {
  fS.v[k] = v;
  fS.preset.clear();
  sync();
  emit(k);
}

void DevicePanel::applyPreset(int i) {
  if (i < 0 || i >= (int)fD.presets.size()) return;
  fS.apply(fD, fD.presets[i]);
  if (fEqBox) eqBands();
  sync();
  emit("preset");
}

void DevicePanel::selectTab(int i) {
  fTab = std::clamp(i, 0, (int)fPages.size() - 1);
  for (int k = 0; k < (int)fPages.size(); ++k) fPages[k]->setHidden(k != fTab);
  for (int k = 0; k < (int)fTabBtns.size(); ++k) fTabBtns[k]->setOn(k == fTab);
}

// the preset wheel: one step per wheel notch (or ~30 points of trackpad travel)
bool PresetButton::scroll(const ScrollEvent& e, SkPoint) {
  fAcc += std::fabs(e.dy) >= std::fabs(e.dx) ? e.dy : e.dx;
  float step = e.precise ? 30.f : 1.f;
  while (std::fabs(fAcc) >= step) {
    int d = fAcc > 0 ? -1 : 1;  // wheel up = previous
    fAcc += d * step;
    if (onStep) onStep(d);
  }
  return true;
}

void DevicePanel::stepPreset(int d) {
  int n = (int)fD.presets.size();
  if (!n) return;
  int i = -1;
  for (int k = 0; k < n; ++k) if (fD.presets[k].id == fS.preset) i = k;
  if (i < 0) i = d > 0 ? -1 : 0;
  applyPreset(((i + d) % n + n) % n);
}

// fold / unfold with a short height motion (the window's one frame clock, no timer)
void DevicePanel::setFolded(bool f) {
  if (f == fFolded) return;
  fFolded = f;
  fFoldFrom = bounds().height() > 0 ? bounds().height() : (f ? kPanelH : 24.f);
  fFoldT0 = now();
  if (!f) fBody->setHidden(false);
  if (!window()) { fFoldT0 = -1; height(f ? 24 : kPanelH); fBody->setHidden(f); relayout(); return; }
  animate();
}

bool DevicePanel::tick(double t) {
  if (fFoldT0 < 0) return false;
  const float to = fFolded ? 24.f : kPanelH;
  double k = std::clamp((t - fFoldT0) / 0.16, 0.0, 1.0);
  k = 1 - (1 - k) * (1 - k);  // ease out
  height(fFoldFrom + float(k) * (to - fFoldFrom));
  relayout();
  if (k >= 1) {
    fFoldT0 = -1;
    fBody->setHidden(fFolded);
    return false;
  }
  return true;
}

Dial* DevicePanel::dial(const std::string& k) const {
  for (auto& [kk, d] : fDials) if (kk == k) return d;
  return nullptr;
}

// ------------------------------------------------------------------------------------------------- DeviceChain
namespace {
class ChainRow : public View {  // scrolls sideways with the wheel / trackpad
 public:
  bool scroll(const ScrollEvent& e, SkPoint) override {
    View* row = children().empty() ? nullptr : children()[0].get();
    if (!row) return false;
    float over = std::max(0.f, row->frame().width() - bounds().width());
    float d = std::fabs(e.dx) > std::fabs(e.dy) ? e.dx : e.dy;
    scrollOff.fX = std::clamp(scrollOff.x() + d, -over, 0.f);
    invalidate();
    return true;
  }
  bool hitSelf(SkPoint) const override { return true; }
};
}  // namespace

DeviceChain::DeviceChain(DeviceHost* host) : fHost(host) {
  auto* s = add<ChainRow>();
  s->clips = true;
  s->grow(1);
  fScroll = nullptr;
  fRow = s->add<View>();
  fRow->row().alignItems(0).gap(6).padding(6);
  YGNodeStyleSetPositionType(fRow->node(), YGPositionTypeAbsolute);
}

DevicePanel* DeviceChain::panel(const std::string& id) const {
  for (auto* p : fPanels) if (p->state().id == id) return p;
  return nullptr;
}

void DeviceChain::setDevices(const std::vector<DeviceState>& list) {
  fRow->clearChildren();
  fPanels.clear();
  const Catalog& cat = Catalog::get();
  for (auto& s : list) {
    if (s.type == "vst3") {  // a plug-in: a slim card in the chain; its own panel opens from it (stage 13's PluginDevice)
      View* card = fRow->add<View>();
      card->width(150).height(214).padding(8).gap(6);
      auto nm = s.s.count("name") ? s.s.at("name") : std::string("Plug-in");
      card->add<Label>(nm, 2, Label::Ink, 600);
      card->add<Label>("VST3", 1, Label::Lab);
      DeviceState st = s;
      card->add<Button>("Open", [this, st] { if (fHost && fHost->openPlugin) fHost->openPlugin(st); })->tip = "Open " + nm;
      card->add<Button>("Remove", [this, id = s.id] { if (fHost && fHost->remove) fHost->remove(id); });
      continue;
    }
    const DeviceDef* d = cat.find(s.type, s.inst);
    if (!d) continue;
    fPanels.push_back(fRow->add<DevicePanel>(*d, s, fHost));
  }
  auto* add = fRow->add<Button>("\xEF\xBC\x8B Add effect", [this] { if (fHost && fHost->browse) fHost->browse(false); });
  add->height(30);
  relayout();
}

void DevicePanel::setLive(float l, float r, float corr, const std::vector<int8_t>* scope) {
  if (!wantsLive()) return;
  if (fMeter) fMeter->setLevel(l, r);
  bool was = fLive.on;
  fLive.on = l > 0.0005f || r > 0.0005f;
  if (!fLive.on && !was) return;
  double t = now();
  if (t - fLiveT < 1.0 / 30 && fLive.on) return;  // the picture follows at most 30 times a second
  fLiveT = t;
  fLive.l = l;
  fLive.r = r;
  fLive.corr = corr;
  if (scope) fLive.scope = *scope; else fLive.scope.clear();
  fLive.hist.push_back(std::max(l, r));
  if (fLive.hist.size() > 120) fLive.hist.erase(fLive.hist.begin());
  if (fPic && !fFolded) fPic->invalidate();
}

}  // namespace fn::dev
