// Fortuan Native: the Mixer with few channels, made narrow, and at other interface sizes (included by mixer_test.cpp; alone:
// mixer_test --only narrow). Ilja, 24 Dec 2026: the pill was cut off at the right, so the Mixer could not be closed; and
// "why is the master channel so wide?". So at every width: the gear, A, B and the X stand whole inside the window, no two
// buttons of the pills touch, what does not show is in the "…" menu, and the Master keeps its width. And the handle above
// the cables changes the height of the channels, not of the cables.
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "core/ui/win_tab.h"
#include "include/core/SkStream.h"
#include "include/core/SkSurface.h"
#include "include/encode/SkPngEncoder.h"
#include "mixer/cables.h"
#include "mixer_compare_checks.h"

namespace fn {

// pics: also writes pictures of the Mixer, two pixels a point
inline void mixerNarrowChecks(MixRig& R, bool pics) {
  using MO = ui::MixerOpts;
  AppCore& app = R.app;
  ui::ArrangeScreen* A = R.A;
  ui::MixerPanel* M = R.M;
  song::Song* S = R.S;
  auto check = R.check;
  // side by side, but for the pixel grid of this test: one pixel a point
  auto over = [&](ui::View* a, ui::View* b) { return b->winRect().left() < a->winRect().right() - 0.5f - (app.ui().zoom() == 1 ? 0 : 1 / app.ui().zoom()); };
  auto num = [](double v) { return std::to_string((int)std::lround(v)); };
  const MO keep = M->opts;
  const float width0 = M->savedWidth(), height0 = M->panelHeight();
  const SkPoint place0 = M->place();
  const size_t tracks0 = S->tracks.size();
  const fm::Value song0 = S->value();
  ui::WinTab* T = ui::winTabOf(M);
  // the buttons that show, from left to right
  auto pieces = [&] {
    std::vector<ui::View*> v;
    std::function<void(ui::View*)> walk = [&](ui::View* p) {
      for (auto& k : p->children()) {
        if (k->hidden()) continue;
        if (k->canFocus() || !k->describe().empty()) v.push_back(k.get());
        walk(k.get());
      }
    };
    walk(T);
    std::sort(v.begin(), v.end(), [](ui::View* a, ui::View* b) { return a->winRect().left() < b->winRect().left(); });
    return v;
  };
  auto shot = [&](const std::string& name) {
    if (!pics) return;
    auto surf = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(2880, 1800, SkColorSpace::MakeSRGB()));
    app.ui().invalidateAll();
    R.settle(0.05);
    app.draw(surf->getCanvas(), 2880, 1800, 2, app.ui().now(), true);
    const float k = 2 * app.ui().zoom();
    const SkRect r = M->winRect().makeOutset(12, 12);
    SkIRect ir = SkRect::MakeLTRB(r.left() * k, r.top() * k, r.right() * k, r.bottom() * k).roundOut();
    if (std::getenv("NARROW_TRACE")) for (ui::View* v : pieces()) std::printf("  %s %.2f %.2f\n", v->describe().c_str(), v->winRect().left(), v->winRect().right());
    SkPixmap pm, part;
    surf->peekPixels(&pm);
    if (!ir.intersect(SkIRect::MakeWH(2880, 1800)) || !pm.extractSubset(&part, ir)) return;
    SkFILEWStream f((R.out + "/narrow-" + name + ".png").c_str());
    SkPngEncoder::Encode(&f, part, {});
    app.ui().invalidateAll();
    R.settle(0.05);
  };
  auto wrong = [&]() -> std::string {
    const SkRect w = M->winRect();
    const SkSize scr = app.ui().size();
    for (ui::View* v : {(ui::View*)T->gear, (ui::View*)T->shut, M->mixButton(0), M->mixButton(1)})
      if (v->hidden() || v->winRect().right() > std::min(w.right(), scr.width()) - 3 || v->winRect().left() < std::max(w.left(), 0.f) + 3) return v->describe() + " is out of view";
    // 7 points of the pill stand after the X, 4 between the pill and the window's edge
    if (T->shut->winRect().right() > w.right() - 11 + (app.ui().zoom() == 1 ? 0.5f : 2 / app.ui().zoom())) return "the pill's end is cut off";
    const auto p = pieces();
    for (size_t i = 0; i < p.size(); ++i) {
      if (p[i]->winRect().left() < w.left() + 3 || p[i]->winRect().right() > w.right() - 3) return p[i]->describe() + " sticks out";
      if (i && over(p[i - 1], p[i])) return p[i]->describe() + " lies over " + p[i - 1]->describe();
    }
    const auto items = T->moreItems();
    auto there = [&](const ui::View* v, const char* item) {
      if (!v->hidden()) return true;
      for (const auto& m : items) if (m.label == item && m.run) return T->more && !T->more->hidden();
      return false;
    };
    if (!there(M->pictureButton(), "Picture\xE2\x80\xA6")) return "no picture menu";
    if (!there(M->historyButton(), "History")) return "no history";
    if (!there(M->metersButton(), "Level meters")) return "no Level meters";
    if (!there(M->cablesButton(), "Cables")) return "no Cables";
    if (!there(M->volumeButton(), "Output volume")) return "no volume";
    if (!there(M->refButton(), "Hear the reference song")) return "no Ref";
    if (!there(M->compareButton(), "Compare A and B")) return "no compare arrow";
    if (M->linked() && !there(M->linkedMark(), "Unlink the selected channels")) return "no linked mark";
    for (int v = 0; v < MO::kViews; ++v)
      if (M->viewButton(v)->hidden() == M->oneViewButton()->hidden()) return "no views, or twice";
    return "";
  };

  auto legendCut = [&] {
    const SkRect lane = M->cableLane()->winRect();
    std::string cut;
    std::function<void(ui::View*)> walk = [&](ui::View* v) {
      for (auto& k : v->children()) {
        if (k->hidden()) continue;
        if (k->children().empty() && k->winRect().right() > lane.right() + 0.5f) cut += " " + k->describe();
        walk(k.get());
      }
    };
    walk(M->cableLane());
    return cut;
  };

  M->opts = MO{};
  M->optsChanged();
  M->setPlace(10, 86, 0, 420);
  M->selectOnly(0);
  R.settle(0.3);
  // ------------------------------------------------------------------------ few channels and many, every view, every size
  for (size_t left : {(size_t)6, (size_t)4, (size_t)3, (size_t)2, (size_t)1}) {
    for (size_t i = S->tracks.size(); i-- > 0;) if (S->tracks[i].kind == "group") S->ungroup((int)i);  // loose channels only, the last ones deleted
    while (S->tracks.size() > left && S->deleteTrack((int)S->tracks.size() - 1)) {}
    A->edited(true);
    M->selectOnly(0);
    R.settle(0.2);
    for (double zoom : {1.0, 0.5, 0.75, 1.5, 2.0}) {
      app.frame().prefs.set("look.zoom", frame::Json(zoom));
      R.settle(0.2);
      for (int view = 0; view <= 4; ++view) {
        M->opts.meters = view == 3;
        M->opts.compact = view == 4;
        M->opts.view = view < 3 ? view : MO::kConsole;
        M->optsChanged();
        R.settle(0.1);
        const char* const names[] = {"Console", "Focus", "Stage", "Level-meters", "Compact"};
        const std::string bad = wrong(), what = num(left) + (left == 1 ? " channel, " : " channels, ") + names[view] + ", size " + num(zoom * 100) + " %";
        check(bad.empty(), what + ": the pills fit, " + num(M->panelWidth()) + " wide, step " + std::to_string(T->step()) + (bad.empty() ? "" : " (" + bad + ")"));
        if (view < 3 && left > 1) check(M->master()->stripW() == M->opts.masterW, what + ": the Master keeps its width (" + num(M->master()->stripW()) + ")");
        if (view == 0 && zoom <= 1) {
          float last = 0;
          for (ui::MixerStrip* s : M->strips()) last = std::max(last, s->winRect().right());
          check(M->master()->winRect().left() - last < 18, what + ": no empty space");
        }
        if (zoom == 1 || view == 0) shot(num(left) + "-" + names[view] + "-" + num(zoom * 100));
      }
      M->opts.meters = M->opts.compact = false;
      M->opts.view = MO::kConsole;
      M->optsChanged();
    }
    app.frame().prefs.set("look.zoom", frame::Json(1.0));
    R.settle(0.2);
    if (left == 2) {
      M->selectToggle(1);
      R.settle(0.1);
      check(M->linked() == 2 && wrong().empty(), "two linked channels: the pills still fit (" + wrong() + ")");
      shot("2-linked");
      M->setCompare(true);
      R.settle(0.2);
      const float h = M->master()->frame().height();
      check(wrong().empty(), "with the compare bar too (" + wrong() + ")");
      std::vector<SkRect> parts;
      const SkRect w = M->winRect();
      bool in = true, apart = true;
      for (const char* p : {"a", "b", "copy", "match", "blind", "bar", "keep"}) {
        const SkRect r = M->compareRect(p);
        in = in && !r.isEmpty() && r.left() > w.left() + 4 && r.right() < w.right() - 4;
        for (const SkRect& q : parts) apart = apart && !SkRect::Intersects(q, r);
        parts.push_back(r);
      }
      check(in && apart, "the compare bar shows all its parts in two rows (" + std::to_string(in) + std::to_string(apart) + ")");
      shot("2-compare");
      M->setCompare(false);
      R.settle(0.2);
      check(M->master()->frame().height() > h + 50, "closed: the channels have the room back");
      M->selectOnly(0);
      M->opts.cables = true;
      M->optsChanged();
      R.settle(0.2);
      shot("2-cables");
      check(legendCut().empty(), "the cables' legend fits under two channels (" + legendCut() + ")");
      M->opts.cables = false;
      M->optsChanged();
      R.settle(0.1);
    }
  }
  S->restore(song0, "Before the few channels");  // not by undo: a long run's history does not reach back that far
  A->edited(true);
  M->selectOnly(0);
  R.settle(0.3);
  check(S->tracks.size() == tracks0, "the song is as before (" + num(S->tracks.size()) + " of " + num(tracks0) + " channels)");

  // ------------------------------------------------------------------------------------------- every width, by its edge
  auto pull = [&](float to) {  // the window's right edge to that place
    const SkRect g = M->rightGrip().makeOffset(M->winRect().left(), M->winRect().top());
    R.drag(g.centerX(), g.centerY(), to, g.centerY(), 6);
  };
  M->setPlace(10, 86, 0, 420);
  R.settle(0.2);
  std::string bad;
  int most = 0;
  for (int two = 0; two < 2; ++two) {
    if (two) M->selectToggle(1);
    for (float w = 900; w >= 236 && bad.empty(); w -= 4) {
      M->setPanelWidth(w);
      R.settle(0.034);
      most = std::max(most, T->step());
      if (!(bad = wrong()).empty()) bad += " at " + num(w) + (two ? " with two linked" : "");
    }
  }
  check(bad.empty() && most >= 8, "the pills fit at every width from 900 down (" + bad + ", most steps " + std::to_string(most) + ")");
  M->selectOnly(0);
  pull(M->winRect().left() + 60);
  R.settle(0.1);
  check(std::fabs(M->panelWidth() - 240) < 1 && wrong().empty(), "its edge pulled far to the left: the least width, " + num(M->panelWidth()) + " (" + wrong() + ")");
  shot("least");
  M->opts.cables = true;
  M->optsChanged();
  R.settle(0.2);
  check(legendCut().empty(), "the cables' legend at the least width (" + legendCut() + ")");
  shot("least-cables");
  M->opts.cables = false;
  M->optsChanged();
  for (int v : {1, 2, 0}) {
    M->setView(v);
    R.settle(0.2);
    check(wrong().empty(), std::string("the least width, ") + MO::viewName(v) + " (" + wrong() + ")");
    shot(std::string("least-") + MO::viewName(v));
  }
  // moved to the right as far as it goes: the X stays in view
  M->setPlace(10, 86, 0, 420);
  R.settle(0.1);
  M->moveTo(5000, 86);
  R.settle(0.1);
  check(wrong().empty(), "moved to the right edge of the screen, the X is in view (" + wrong() + ")");
  M->moveTo(10, 86);
  // the "…" menu opens and what is in it works; the one button for the views too
  M->setPanelWidth(300);
  R.settle(0.2);
  auto press = [&](const ui::View* v) { const SkRect r = v->winRect(); R.click(r.centerX(), r.centerY(), 1, 0); R.settle(0.2); };
  check(T->more && !T->more->hidden() && !M->oneViewButton()->hidden(), "300 wide: the \"\xE2\x80\xA6\" button and one button for the views");
  press(T->more);
  check(app.ui().topLayer() != nullptr, "a click on it opens its menu");
  shot("more-menu");
  if (app.ui().topLayer()) app.ui().closeLayer(app.ui().topLayer());
  for (const auto& m : T->moreItems()) if (m.label == "Output volume") m.run();
  R.settle(0.2);
  check(M->volumeSlider() != nullptr, "Output volume from there opens the volume");
  if (app.ui().topLayer()) app.ui().closeLayer(app.ui().topLayer());
  press(M->oneViewButton());
  check(app.ui().topLayer() != nullptr, "the views' button opens the three views");
  if (app.ui().topLayer()) app.ui().closeLayer(app.ui().topLayer());
  R.settle(0.1);

  // ------------------------------------------------------------------------------------- the handle above the cables
  M->setPlace(10, 40, 0, 420);
  M->opts.cables = true;
  M->optsChanged();
  R.settle(0.2);
  {
    ui::CableLane* L = M->cableLane();
    const float lane = L->frame().height(), body = M->channelsHeight(), fader = M->strips()[0]->faderRect().height(), all = M->panelHeight();
    auto handle = [&] { const SkRect r = L->winRect(); return SkPoint{r.centerX(), r.top() + 2}; };
    SkPoint h = handle();
    R.drag(h.x(), h.y(), h.x(), h.y() + 60, 12);
    R.settle(0.1);
    check(std::fabs(M->channelsHeight() - body - 60) < 1.5f && M->panelHeight() > all + 50, "the handle above the cables pulled down 60: the channels are taller by " + num(M->channelsHeight() - body));
    check(M->strips()[0]->faderRect().height() > fader + 30, "and so are their levels (" + num(fader) + " to " + num(M->strips()[0]->faderRect().height()) + ")");
    check(std::fabs(L->frame().height() - std::max(lane, L->need())) < 1, "the cables take only what they need (" + num(L->frame().height()) + ")");
    check(std::fabs(handle().y() - h.y() - 60) < 1.5f, "the handle stays under the pointer");
    h = handle();
    R.drag(h.x(), h.y(), h.x(), h.y() - 140, 12);
    R.settle(0.1);
    check(std::fabs(handle().y() - h.y() + 140) < 1.5f && L->frame().height() <= L->need() + 1, "pulled up 140: the channels get shorter (" + num(M->channelsHeight()) + "), the cables no taller (" + num(L->frame().height()) + ")");
    const float b0 = M->channelsHeight();
    const SkRect g = M->resizeGrip().makeOffset(M->winRect().left(), M->winRect().top());
    R.drag(g.centerX(), g.centerY(), g.centerX(), g.centerY() + 40, 8);
    R.settle(0.1);
    check(M->channelsHeight() > b0 + 30 && L->frame().height() <= L->need() + 1, "the Mixer's lower edge does the same");
    shot("cables");
  }
  M->opts.cables = false;
  M->optsChanged();
  M->opts = keep;
  M->optsChanged();
  M->setPlace(place0.x(), place0.y(), width0, height0);
  R.settle(0.2);
}

}  // namespace fn
