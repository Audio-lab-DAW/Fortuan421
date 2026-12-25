// Fortuan Native: the Mixer's part 6, the views switch on the pill and the Focus view, checked on the open Mixer with the
// test song (included by mixer_test.cpp): thin channels, the panel with the selected channel large (its picture and the
// picker, its effects with their dials, its sends, pan, width and note), what a narrow or low window leaves out, that the
// view is saved, and that nothing of it costs anything while the song stands still.
#pragma once

#include <chrono>
#include <cmath>
#include <string>
#include <thread>
#include <vector>

#include "mixer/focus.h"
#include "mixer_compare_checks.h"
#include "mixer/strip_draw.h"
#include "json.h"
#include "song/engine.h"

namespace fn {

inline void mixerFocusChecks(MixRig& R) {
  using MP = ui::MixerPanel;
  using MO = ui::MixerOpts;
  AppCore& app = R.app;
  ui::ArrangeScreen* A = R.A;
  MP* M = R.M;
  song::Song* S = R.S;
  auto check = R.check;
  auto num = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return std::string(b); };
  auto space = [&] { app.key({true, false, Key::Space, 0}); };
  auto closeAll = [&] { for (int i = 0; i < 8 && app.ui().topLayer(); ++i) { app.key({true, false, Key::Escape, 0}); R.frame(); } R.settle(0.05); };
  auto tap = [&](ui::View* v, const SkRect& r, int clicks = 1, int button = 0) {
    const SkRect w = v->winRect();
    R.click(w.left() + r.centerX(), w.top() + r.centerY(), clicks, button);
    R.settle(0.15);
  };
  auto tapView = [&](ui::View* v) { const SkRect r = v->winRect(); R.click(r.centerX(), r.centerY(), 1, 0); R.settle(0.2); };
  if (A->playing()) space();
  closeAll();
  const MO keep = M->opts;
  std::vector<bool> folds;
  for (const auto& t : S->tracks) folds.push_back(t.fold);
  const float width0 = M->savedWidth(), height0 = M->panelHeight();
  const SkPoint place0 = M->place();
  M->setPlace(10, 40, 0, 560);
  M->opts.meters = M->opts.compact = false;
  M->opts.picture = M->opts.fx = true;
  M->opts.pic = MO::kWave;
  M->opts.view = MO::kConsole;
  M->optsChanged();
  M->selectOnly(1);
  R.settle(0.3);

  // ------------------------------------------------------------------------------------------ the switch
  ui::FocusPane* P = M->focusPane();
  check(M->viewButton(MO::kConsole) && M->viewButton(MO::kFocus) && P && P->hidden() && M->view() == MO::kConsole, "the pill has Console and Focus, the Console view shows");
  {
    const SkRect a = M->viewButton(0)->winRect(), b = M->viewButton(1)->winRect(), h = M->showButton()->winRect();
    check(!a.isEmpty() && a.right() <= b.left() + 0.5f && b.right() <= h.left(), "they stand beside the name, before the tools");
  }
  const float w0 = M->panelWidth();
  tapView(M->viewButton(MO::kFocus));
  check(M->focusView() && !P->hidden() && P->winRect().width() > 300, "a click on Focus shows the panel (" + num(P->winRect().width()) + " wide)");
  check(M->panelWidth() >= w0 - 0.5f, "the window does not get narrower (" + num(w0) + " to " + num(M->panelWidth()) + ")");
  auto frameOk = [&](const std::string& when) {
    const SkRect p = P->winRect(), a = M->stripsArea()->winRect(), w = M->winRect();
    check(p.top() >= a.bottom() - 1 && p.top() - a.bottom() < 12 && std::fabs(p.width() - a.width()) < 1 && w.right() - p.right() < 12 && p.left() - w.left() < 12 && p.bottom() <= w.bottom() && a.height() >= 3 * MP::kRowH - 1,
          when + ": the rows, and the panel under them over the whole width (rows " + num(a.height()) + ", panel " + num(p.height()) + ", window " + num(w.width()) + ")");
  };
  frameOk("Focus");
  {
    bool row = true, parts = true;
    float last = -1e9f;
    for (ui::MixerStrip* s : M->strips()) {
      if (s->hidden()) continue;
      const SkRect w = s->winRect();
      row &= std::fabs(w.height() - MP::kRowH) < 0.1f && w.top() >= last - 0.1f && std::fabs(w.width() - M->stripsArea()->winRect().width()) < 1;
      last = w.bottom();
      parts &= !s->nameRect().isEmpty() && !s->muteRect().isEmpty() && !s->soloRect().isEmpty() && !s->panRect().isEmpty() && !s->volumeRect().isEmpty() && !s->peakRect().isEmpty() &&
               s->faderRect().width() > 100 && s->faderRect().width() > s->faderRect().height();
      SkRect all[] = {s->nameRect(), s->muteRect(), s->soloRect(), s->armRect(), s->panRect(), s->faderRect(), s->volumeRect(), s->peakRect(), s->fxRect(0), s->fxRect(1), s->outRect()};
      for (int i = 0; i < 11; ++i) for (int j = i + 1; j < 11; ++j) { SkRect q = all[i]; parts &= all[i].isEmpty() || all[j].isEmpty() || !q.intersect(all[j]) || q.width() < 0.6f; }
    }
    check(row && parts, "every channel is a row under the last one: name, M, S, pan, level, volume, peak, effects, none over another");
    ui::MixerStrip* m = M->master();
    check(m->parent() == M->stripsArea() && m->winRect().top() >= last - 0.1f && !m->faderRect().isEmpty() && !m->toolRect(ui::MixerStrip::Mono).isEmpty(), "the Master is the last row");
  }
  check(P->track() == 1, "the panel shows the selected channel");

  // ------------------------------------------------------------------------------------------ choosing a channel
  int vis[3] = {-1, -1, -1}, nv = 0;
  for (size_t i = 0; i < M->strips().size() && nv < 3; ++i)
    if (!M->strips()[i]->hidden() && S->tracks[i].kind != "group" && S->tracks[i].kind != "return") vis[nv++] = (int)i;
  M->showStrips(vis[0], vis[2]);
  R.settle(0.1);
  auto st = [&](int i) { return M->strips()[(size_t)i]; };
  tap(st(vis[0]), st(vis[0])->nameRect());
  check(P->track() == vis[0] && M->isSelected(vis[0]), "a click on a channel's name shows that channel");
  tap(st(vis[0]), st(vis[0])->nameRect());
  check(P->track() == vis[0] && M->isSelected(vis[0]), "a second click keeps it");
  {
    const double v = S->tracks[(size_t)vis[1]].vol;
    const SkRect f = st(vis[1])->faderRect();
    tap(st(vis[1]), SkRect::MakeXYWH(f.left() + 10, f.top(), 6, f.height()));
    check(P->track() == vis[1] && S->tracks[(size_t)vis[1]].vol == v, "a click on a row's level shows that channel and leaves its volume");
    const SkRect w = st(vis[1])->winRect();
    const float x = w.left() + f.left() + 20, y = w.top() + f.centerY();
    const size_t undo = S->history().undoSteps().size();
    R.drag(x, y, x + 25, y, 6);
    R.settle(0.1);
    check(S->tracks[(size_t)vis[1]].vol > v && S->history().undoSteps().size() == undo + 1, "a drag to the right turns it up from where it was (" + num(v) + " to " + num(S->tracks[(size_t)vis[1]].vol) + "), one undo step");
    S->undo();
    M->songChanged();
  }
  M->selectOnly(-1);
  R.settle(0.1);
  check(P->track() == -1 && P->effects() == (int)S->masterFx.size() && !P->dial("width"), "the Master selected: the panel shows the Master, without sends, pan and note");
  R.shot("mixer-focus-master");
  for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind == "group") { M->selectOnly((int)i); R.settle(0.1); check(P->track() == (int)i, "a group can be shown too"); R.shot("mixer-focus-group"); break; }

  // ------------------------------------------------------------------------------------------ a channel with much on it
  const size_t undo0 = S->history().undoSteps().size();
  const int k = vis[1];
  if (const ui::FxInfo* d = ui::fxInfo("reverb")) S->addReturn(d->type, d->defaults, k);
  if (const ui::FxInfo* d = ui::fxInfo("delay")) S->addReturn(d->type, d->defaults, k);
  while (!S->tracks[(size_t)k].fx.empty()) S->removeFx(k, 0);
  for (const char* ty : {"comp", "drive", "delay"}) if (const ui::FxInfo* d = ui::fxInfo(ty)) S->addFx(k, ty, d->defaults);
  {
    fm::Value v;
    std::string err;
    fm::json::read(R"({"id":"focuseq1","type":"eq","on":true,"p":{"out":0,"bands":[{"t":"peaking","f":400,"g":3,"q":1,"on":true,"sl":12,"pl":"st"},)"
                   R"({"t":"peaking","f":2500,"g":-2,"q":1.2,"on":true,"sl":12,"pl":"st","dyn":true,"dr":-6,"th":-30}]}})", v, err);
    S->insertFx(k, v);
  }
  A->edited(true);
  M->songChanged();
  M->selectOnly(k);
  R.settle(0.3);
  check(P->track() == k && P->effects() == 4, "a channel with four effects");
  const std::string kid = S->tracks[(size_t)k].id;
  {
    int heads = 0, dials = 0;
    bool in = true, one = true;
    for (int i = 0; i < 4; ++i) {
      heads += !P->headRect(i).isEmpty();
      P->openFx(i);
      R.settle(0.05);
      int open = 0;
      for (int j = 0; j < 4; ++j) open += P->dialsOf(j) > 0;
      one &= open == (P->dialsOf(i) > 0 ? 1 : open);
      dials += P->dialsOf(i);
      in &= P->headRect(i).right() <= P->bounds().right() && P->headRect(i).bottom() <= P->bounds().bottom();
    }
    check(heads == 4 && dials >= 6 && in && one, "each effect has its name, and the one that was clicked shows its dials (" + std::to_string(dials) + " dials)");
  }
  P->openFx(1);  // the Compressor or the Drive: an effect with dials
  R.settle(0.1);
  std::string send;
  for (const auto& t : S->tracks) if (t.kind == "return") { send = "t:" + kid + ":sd-" + t.id; break; }
  check(P->dial("width") && P->dial("width")->read() == "100 %", "Width stands at 100% on a channel that has none of its own (" + (P->dial("width") ? P->dial("width")->read() : "") + ")");
  check(P->dial("t:" + kid + ":pan") && P->dial("width") && P->dial(send) && !P->noteRect().isEmpty(), "beside them pan and width as dials, its sends as bars, and its note");
  {
    bool apart = true;  // no dial over another one, none outside the panel
    std::vector<SkRect> all;
    std::function<void(ui::View*)> walk = [&](ui::View* v) { for (auto& c : v->children()) { if (c->hidden()) continue; if (c->describe() == "dial") all.push_back(c->frame()); } };
    walk(P);
    for (size_t i = 0; i < all.size(); ++i) {
      apart &= P->bounds().makeOutset(0.5f, 0.5f).contains(all[i]);
      for (size_t j = i + 1; j < all.size(); ++j) { SkRect q = all[i]; apart &= !(q.intersect(all[j]) && q.width() > 1 && q.height() > 1); }
    }
    check(apart && all.size() >= 5, "none of its " + std::to_string(all.size()) + " dials covers another or leaves the panel");
  }
  R.shot("mixer-focus");

  // the dials
  auto turn = [&](ui::Dial* d, float dy) {
    const SkRect w = d->winRect();
    R.drag(w.centerX(), w.top() + 16, w.centerX(), w.top() + 16 - dy, 6);
    R.settle(0.9);
  };
  {
    const size_t u = S->history().undoSteps().size();
    const double p = S->tracks[(size_t)k].pan;
    turn(P->dial("t:" + kid + ":pan"), 30);
    check(S->tracks[(size_t)k].pan > p + 0.02 && S->history().undoSteps().size() == u + 1, "the pan dial moves the pan, one undo step (" + num(p) + " to " + num(S->tracks[(size_t)k].pan) + ")");
    auto level = [&] { double lv = 0; for (auto& [r, v] : S->tracks[(size_t)k].sends) if (send == "t:" + kid + ":sd-" + r) lv = v; return lv; };
    const double l0 = level();
    { const SkRect w = P->dial(send)->winRect(); R.drag(w.left() + 20, w.centerY(), w.left() + 60, w.centerY(), 6); R.settle(0.9); }
    check(level() > l0 + 0.05, "a send's bar dragged to the right turns it up (" + num(l0) + " to " + num(level()) + ")");
    auto wide = [&] { const fm::Value w = S->trackValue(k).get("width"); return w.isNum() ? w.num() : 100; };
    const size_t u2 = S->history().undoSteps().size();
    turn(P->dial("width"), 24);
    check(wide() > 104 && S->history().undoSteps().size() == u2 + 1, "the width dial sets the channel's width when it is let go, one undo step (" + num(wide()) + "%)");
    const std::string pid = [&] { std::string f; const fm::Value T = S->value().get("tracks"); for (const song::Knob& q : song::knobsOf(T, k)) if (q.kind == song::Knob::Fx && P->dial(q.pid)) { f = q.pid; break; } return f; }();
    const double n0 = A->knobNow(pid);
    turn(P->dial(pid), n0 > 0.5 ? -30 : 30);
    check(std::fabs(A->knobNow(pid) - n0) > 0.03, "an effect's dial turns the effect (" + pid + ", " + num(n0) + " to " + num(A->knobNow(pid)) + ")");
    if (ui::Dial* d = P->dial(pid)) check(std::fabs(d->value() - A->knobNow(pid)) < 0.02, "and shows where it stands");
  }

  // the effects: on and off, dragged to another place, the menu
  {
    const SkRect h = P->headRect(1);
    tap(P, SkRect::MakeXYWH(h.left() + 2, h.top() + 4, 8, 10));
    check(!S->tracks[(size_t)k].fx[1].on, "the dot switches an effect off");
    tap(P, SkRect::MakeXYWH(P->headRect(1).left() + 2, P->headRect(1).top() + 4, 8, 10));
    check(S->tracks[(size_t)k].fx[1].on, "and on");
    const std::string id = S->tracks[(size_t)k].fx[0].id;
    const SkRect w = P->winRect(), a = P->headRect(0), z = P->addRect();
    R.drag(w.left() + a.left() + 60, w.top() + a.centerY(), w.left() + a.left() + 60, w.top() + z.centerY(), 8);
    R.settle(0.2);
    check(S->tracks[(size_t)k].fx.back().id == id, "an effect dragged down by its name goes to the end");
    S->undo();
    M->songChanged();
    R.settle(0.2);
    tap(P, SkRect::MakeXYWH(P->headRect(0).left() + 40, P->headRect(0).top(), 40, 18), 1, 1);
    check(app.ui().topLayer() != nullptr, "a right-click on it opens its menu");
    closeAll();
    tap(P, P->outRect());
    check(app.ui().topLayer() != nullptr, "a click on where it goes opens the outputs");
    closeAll();
    tap(P, P->noteRect());
    check(M->notePop() != nullptr, "a click on the note writes one");
    closeAll();
    S->setNote(k, "Too bright at the drop, try less 8 kHz and a slower attack");
    M->commit(false);
    R.settle(0.1);
  }

  // ------------------------------------------------------------------------------------------ the picture
  {
    M->opts.pic = MO::kPicOrder[8];
    M->optsChanged();
    int shown = 0;
    for (int i = 0; i < 9; ++i) {
      tap(P, P->pickRect(2));
      const int p = MO::kPicOrder[i];
      const bool scrolls = p == MO::kWave || p == MO::kSgram;
      shown += P->picture() == p && M->opts.pic == p && !P->historyView()->hidden() == scrolls && !P->picView()->hidden() == (!scrolls && p != MO::kEq);
    }
    check(shown == 9, "the arrow beside the picture's name goes through all nine (" + std::to_string(shown) + ")");
    tap(P, P->pickRect(0));
    check(P->picture() == MO::kPicOrder[7], "and the other one back");
    tap(P, P->pickRect(1));
    check(app.ui().topLayer() != nullptr, "a click on the name opens the list of pictures");
    closeAll();
    S->setPicture(k, "ride");
    M->commit(false);
    tap(P, P->pickRect(2));
    check(S->tracks[(size_t)k].mxv != "ride" && !S->tracks[(size_t)k].mxv.empty() && M->opts.pic == MO::kPicOrder[7], "a channel with a picture of its own: the arrows change that one");
    S->setPicture(k, "");
    M->commit(false);
  }
  {  // the stereo picture: sideways the pan, up and down the width
    const SkRect w = P->winRect(), b = P->stereoRect();
    const double p0 = S->tracks[(size_t)k].pan;
    const size_t u = S->history().undoSteps().size();
    R.drag(w.left() + b.centerX(), w.top() + b.centerY(), w.left() + b.centerX() - 30, w.top() + b.centerY(), 6);
    R.settle(0.2);
    check(!b.isEmpty() && S->tracks[(size_t)k].pan < p0 - 0.1 && S->history().undoSteps().size() == u + 1, "a drag sideways in the stereo picture moves the pan, one undo step (" + num(p0) + " to " + num(S->tracks[(size_t)k].pan) + ")");
    S->undo();
    M->songChanged();
  }
  M->opts.pic = MO::kSpec;
  M->optsChanged();

  // ------------------------------------------------------------------------------------------ playing and resting
  R.settle(4.0);
  {
    int drawn = 0;
    for (int i = 0; i < 90; ++i) drawn += R.frame();
    check(drawn == 0, "standing still, nothing is drawn (" + std::to_string(drawn) + " frames in 1.5 s)");
  }
  const int builds = P->builds;
  space();
  for (int i = 0; i < 60; ++i) R.frame();
  check(P->builds == builds, "playing does not make the panel's parts again");
  check(P->signView(0) && P->signView(1) && P->signView(1)->shownLevel() > 0.02f, "the live signs move under the effects' names (Drive " + num(P->signView(1) ? P->signView(1)->shownLevel() : -1) + ")");
  if (R.redrawDiff) {
    const int diff = R.redrawDiff();
    check(diff < 1300, "what the playing frames drew equals a full redraw (" + std::to_string(diff) + " pixels differ)");
  }
  R.shot("mixer-focus-playing");
  for (int p : {(int)MO::kWave, (int)MO::kClash, (int)MO::kEq, (int)MO::kStereo}) {
    M->opts.pic = p;
    M->optsChanged();
    for (int i = 0; i < 60; ++i) R.frame();
    R.shot(std::string("mixer-focus-") + MP::picId(p));
  }
  check(P->eqDrawn > 1, "the EQ curve moves with the band that reacts");
  space();
  R.settle(5.0);
  {
    int drawn = 0;
    for (int i = 0; i < 90; ++i) drawn += R.frame();
    check(drawn == 0, "after a stop the app rests again (" + std::to_string(drawn) + " frames in 1.5 s)");
  }

  // ------------------------------------------------------------------------------------------ small windows
  for (float w : {1400.f, 900.f, 700.f, 560.f, 420.f}) {
    M->setPanelWidth(w);
    R.settle(0.2);
    frameOk(std::to_string((int)w) + " wide");
    R.shot("mixer-focus-w" + std::to_string((int)w));
  }
  {  // few channels: the panel takes the room they leave
    M->setPanelWidth(1400);
    R.settle(0.2);
    const float p0 = P->winRect().height();
    std::vector<int> folded;
    for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind == "group" && !S->tracks[i].fold && S->tracks[i].grp.empty()) { S->setFold((int)i, true); folded.push_back((int)i); }
    M->songChanged();
    R.settle(0.2);
    check(P->winRect().height() >= p0, "with the groups folded the panel grows into the free room (" + num(p0) + " to " + num(P->winRect().height()) + ")");
    frameOk("groups folded");
    check(P->track() == k, "and still shows the selected channel, also inside a folded group");
    R.shot("mixer-focus-wide");
    for (int i : folded) S->setFold(i, false);
    M->songChanged();
    R.settle(0.2);
  }
  {  // a dial that a modulator moves: an LFO on the first dial of the first effect
    std::string pid;
    const fm::Value T = S->value().get("tracks");
    for (const song::Knob& q : song::knobsOf(T, k)) if (pid.empty() && q.kind == song::Knob::Fx && P->dial(q.pid)) pid = q.pid;
    fm::Value mods;
    std::string err;
    fm::json::read(R"([{"id":"focm1","type":"lfo","p":{"rate":2},"routes":[{"pid":")" + pid + R"(","d":0.3}]}])", mods, err);
    fm::Tx tx = S->store().begin("Modulator");
    tx.set({fm::Seg::key(fm::key("tracks")), fm::Seg::idx((uint32_t)k), fm::Seg::key(fm::key("mods"))}, mods);
    tx.commit();
    M->songChanged();
    R.settle(0.2);
    check(P->dial(pid) && P->dial(pid)->look().mod, "a dial with a modulator shows its range (" + pid + ")");
    space();
    int builds0 = P->builds;
    for (int i = 0; i < 90; ++i) R.frame();
    R.shot("mixer-focus-moved");
    check(P->builds == builds0, "playing with it makes no part again");
    space();
    R.settle(5.0);
    int drawn = 0;
    int moves = 0;
    // The modulator goes by the computer's clock while the song stands, the frames here by the test's: a fast computer draws 60
    // of them in a moment, in which the wave hardly moves. So each frame takes its 1/60 s. When the wave is just then beyond
    // the end of the dial, the dial stands: up to ten seconds (longer than a wave) for a second that moves.
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    do {
      moves = 0;
      auto next = std::chrono::steady_clock::now();
      for (int i = 0; i < 60; ++i) {
        const float was = P->dial(pid)->look().now;
        drawn += R.frame();
        moves += P->dial(pid)->look().now != was;
        std::this_thread::sleep_until(next += std::chrono::microseconds(16667));
      }
    } while (moves <= 5 && std::chrono::steady_clock::now() < end);
    check(moves > 5 && moves <= 32, "it goes on moving while the song stands, as in the devices, 30 times a second at most (" + std::to_string(moves) + " moves in 60 frames)");
    S->undo();
    M->songChanged();
    R.settle(4.0);
    drawn = 0;
    for (int i = 0; i < 60; ++i) drawn += R.frame();
    check(drawn == 0, "without a modulator the panel rests (" + std::to_string(drawn) + " frames)");
  }
  M->setPanelWidth(1200);
  for (float h : {400.f, 280.f, 180.f}) {
    M->setPanelHeight(h);
    R.settle(0.2);
    bool in = true;
    for (auto& c : P->children()) if (!c->hidden()) in &= c->frame().bottom() <= P->bounds().bottom() + 0.5f && c->frame().top() >= 0;
    check(in, std::to_string((int)h) + " high: nothing hangs out of the panel");
    R.shot("mixer-focus-h" + std::to_string((int)h));
  }
  M->setPanelHeight(560);

  // ------------------------------------------------------------------------------------------ with the ⚙ menu's looks (part 5)
  tap(st(k), st(k)->nameRect());
  const int fx0 = P->effects();
  for (int look = 0; look < ui::strip::kTileLooks; ++look) {  // the names at the foot, and the tiles' looks, which the panel's own rows don't follow
    M->opts.nameLow = true;
    M->opts.tileLook = look;
    M->optsChanged();
    R.settle(0.1);
    ui::MixerStrip* s = st(vis[0]);
    if (look == 0) {
      tap(s, s->nameRect());
      check(P->track() == vis[0], "names at the bottom in the Console: a row keeps its name, and a click on it shows the channel");
    }
    tap(st(k), st(k)->nameRect());
    check(M->focusView() && !P->hidden() && fx0 > 0 && P->track() == k && P->effects() == fx0, std::string("the panel stands with the tile look ") + ui::kTileLookIds[look]);
  }
  M->opts.nameLow = false;
  M->opts.tileLook = 0;
  M->optsChanged();
  R.settle(0.1);

  // ------------------------------------------------------------------------------------------ saved, and back
  check(app.frame().prefs.get("window.mixerView").get("view") == "focus", "the settings keep the view");
  M->openSection(k, MP::kSecPic);
  check(M->openTrack() < 0, "no channel opens in the Focus view");
  M->opts.meters = true;
  M->optsChanged();
  R.settle(0.2);
  check(P->hidden() && M->view() == -1, "Level meters stands over the view");
  tapView(M->viewButton(MO::kFocus));
  check(!M->opts.meters && M->focusView() && !P->hidden(), "and a click on Focus leaves it");
  while (S->history().undoSteps().size() > undo0) S->undo();
  for (size_t i = 0; i < S->tracks.size() && i < folds.size(); ++i) if (S->tracks[i].fold != folds[i]) S->setFold((int)i, folds[i]);
  M->songChanged();
  R.settle(0.2);
  check(P->track() >= 0 && P->track() < (int)S->tracks.size(), "after undoing it all the panel shows a channel that exists");
  tapView(M->viewButton(MO::kConsole));
  check(M->view() == MO::kConsole && P->hidden() && !st(vis[0])->picRect().isEmpty() && st(vis[0])->stripW() > 50, "a click on Console brings the channels back as they were");
  M->opts = keep;
  M->optsChanged();
  M->setPlace(place0.x(), place0.y(), width0, height0);
  R.settle(0.3);
}

}  // namespace fn
