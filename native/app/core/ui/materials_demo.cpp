// Fortuan Native (task NUI stage 5): see materials_demo.h.
#include "core/ui/materials_demo.h"

#include <algorithm>
#include <cmath>

#include "yoga/Yoga.h"

namespace fn::ui {

void MeterFeed::stop() {
  fRun = false;
  for (MeterView* m : meters) {
    if (m->kind() == MeterView::Scope) m->setScope({});
    else m->setLevel(0, 0);
  }
}

bool MeterFeed::tick(double t) {
  if (!fRun) return false;
  uint32_t seed = (uint32_t)(t * 1000);
  auto rnd = [&seed] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.f; };
  int i = 0;
  for (MeterView* m : meters) {
    float base = 0.55f + 0.35f * std::sin(float(t) * (1.3f + 0.07f * i) + i * 0.9f);
    if (m->kind() == MeterView::Scope) {
      std::vector<SkPoint> pts(96);
      float w = 0.25f + 0.2f * std::sin(float(t) * 0.7f + i);
      for (auto& p : pts) {
        float mid = (rnd() + rnd() + rnd() - 1.5f) * 0.6f * base, side = (rnd() + rnd() - 1) * w * base;
        p = {side, mid};
      }
      m->setScope(pts);
    } else {
      m->setLevel(std::clamp(base + (rnd() - 0.5f) * 0.12f, 0.f, 1.f), std::clamp(base + (rnd() - 0.5f) * 0.14f, 0.f, 1.f));
    }
    ++i;
  }
  return true;
}

void buildMaterialsTab(View* page, MaterialsDemo& d) {
  d.page = page;
  page->padding(12).gap(12);
  d.feed = page->add<MeterFeed>();
  d.feed->width(0).height(0);

  View* top = page->add<View>();
  top->row().gap(12);

  // ---- device body: grain, lamps, dial screens, meter wells, glass over it
  d.device = top->add<MatPanel>(Texture::Grain, 6);
  d.device->padding(12).gap(10).width(640);
  d.device->add<Label>("DEVICE BODY  ·  grain, lamps, dial screens", 1, Label::Mut, 600);
  View* btns = d.device->add<View>();
  btns->row().gap(8).alignItems(1);
  struct L { const char* n; SkColor c; } ls[] = {
      {"Play", 0xff2fd06a}, {"Rec", 0xffef4b4b}, {"Loop", 0xff3b78e0}, {"Solo", 0xfff2c94c}, {"Mute", 0xff3b78e0}};
  for (auto& l : ls) {
    LitButton* b = btns->add<LitButton>(l.n, nullptr, l.c);
    b->padding(5, 14);
    b->onClick = [b] { b->setLit(!b->on()); };
    d.lamps.push_back(b);
  }
  d.feedBtn = btns->add<Button>("Meters running");
  d.feedBtn->padding(5, 12);
  d.feedBtn->toggles();
  d.feedBtn->onClick = [btn = d.feedBtn, feed = d.feed] { if (btn->on()) feed->start(); else feed->stop(); };

  View* dialsLine = d.device->add<View>();
  dialsLine->row().gap(10).alignItems(1);
  DialRow* r1 = dialsLine->add<DialRow>();
  const SkColor cols[] = {0xff3b78e0, 0xff2fd06a, 0xfff2c94c, 0xffc06cf0};
  const char* names[] = {"Cutoff", "Reso", "Drive", "Mix"};
  for (int i = 0; i < 4; ++i) {
    Dial* k = r1->addDial(names[i], cols[i]);
    k->setValue(0.2f + 0.2f * i);
    d.dials.push_back(k);
  }
  DialRow* r2 = dialsLine->add<DialRow>();
  Dial* single = r2->addDial("Gain", 0xffef4b4b);
  single->bipolar = true;
  d.dials.push_back(single);
  d.rows = {r1, r2};

  View* wells = d.device->add<View>();
  wells->row().gap(5);
  for (int i = 0; i < 8; ++i) {
    MeterWell* w = wells->add<MeterWell>();
    d.meters.push_back(w->add<MeterView>(MeterView::StereoBar, 9, 70));
  }
  for (int i = 0; i < 2; ++i) {
    MeterWell* w = wells->add<MeterWell>();
    d.scopes.push_back(w->add<MeterView>(MeterView::Scope, 70, 70));
  }

  d.glass = d.device->add<Glass>(10, 12);
  d.glass->draggable = true;
  YGNodeStyleSetPositionType(d.glass->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(d.glass->node(), YGEdgeLeft, 380);
  YGNodeStyleSetPosition(d.glass->node(), YGEdgeTop, 118);
  d.glass->width(230).height(96).padding(12).gap(4);
  d.glass->add<Label>("Frosted glass", 2, Label::Ink, 600);
  d.glass->add<Label>("Blurs what is under it. Drag it around.", 1, Label::Lab)->lines(2);

  // ---- notes
  MatPanel* note = top->add<MatPanel>(Texture::Grain, 6);
  note->texAmount = 0.25f;
  note->padding(12).gap(6).grow();
  note->add<Label>("HOW IT WORKS", 1, Label::Mut, 600);
  for (const char* s : {"Lamps are numbers: a lit button relights only the receivers in its reach.",
                        "Bands, walls and pools are one shader on the GPU.",
                        "Every meter of a redrawn area is one draw call, 30 values a second.",
                        "Glass redraws itself whole when anything under it changes."})
    note->add<Label>(s, 1, Label::Lab)->lines(3);

  // ---- Mixer on paper: the heavy meter scene
  d.mixer = page->add<MatPanel>(Texture::Paper, 6);
  d.mixer->texAmount = 0.45f;
  d.mixer->padding(12).gap(10).grow();
  d.mixer->add<Label>("MIXER PAPER  ·  56 stereo strips + 8 stereoscopes, one meter pass", 1, Label::Mut, 600);
  View* strips = d.mixer->add<View>();
  strips->row().gap(4);
  for (int i = 0; i < 56; ++i) {
    MeterWell* w = strips->add<MeterWell>();
    d.meters.push_back(w->add<MeterView>(MeterView::StereoBar, 11, 150));
  }
  View* sc = d.mixer->add<View>();
  sc->row().gap(8);
  for (int i = 0; i < 8; ++i) {
    MeterWell* w = sc->add<MeterWell>();
    d.scopes.push_back(w->add<MeterView>(MeterView::Scope, 96, 96));
  }
  d.feed->meters = d.meters;
  d.feed->meters.insert(d.feed->meters.end(), d.scopes.begin(), d.scopes.end());
}

}  // namespace fn::ui
