// Fortuan Native: the Mixer's part 3, checked on the open Mixer with the test song (included by mixer_test.cpp).
// A and B on the pill, the compare bar (differ count, Copy, Match loudness, Blind test, Switch on the bar, Keep as a
// version), Ref, the Mixer's own history, notes on channels, the Clash marks and the opened channel sections.
#pragma once

#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "core/app_core.h"
#include "devices/dock.h"
#include "devices/track_strip.h"
#include "include/core/SkColor.h"
#include "mixer/blind.h"
#include "mixer/mixer.h"
#include "mixer/pic_view.h"

namespace fn {

struct MixRig {
  AppCore& app;
  ui::ArrangeScreen* A;
  ui::MixerPanel* M;
  song::Song* S;
  std::string out;
  std::function<bool()> frame;                                 // one frame of the test clock (1/60 s)
  std::function<void(double)> settle;
  std::function<void(double)> step;                            // the clock moves on and the window is drawn, whatever needs it
  std::function<void(const std::string&)> shot;                // a full redraw into a PNG (the pixels stay for px)
  std::function<SkColor(int, int)> px;
  std::function<void(float, float, int, int)> click;           // x, y, clicks, button
  std::function<void(float, float, float, float, int)> drag;   // from, to, steps
  std::function<void(bool, const std::string&)> check;
  std::function<int()> redrawDiff;                             // pixels in which a full redraw differs from what the frames so far drew
};

inline void mixerCompareChecks(MixRig& R) {
  using MP = ui::MixerPanel;
  using MO = ui::MixerOpts;
  AppCore& app = R.app;
  ui::ArrangeScreen* A = R.A;
  MP* M = R.M;
  song::Song* S = R.S;
  auto check = R.check;
  auto num = [](double v) { char b[32]; std::snprintf(b, sizeof b, "%.3f", v); return std::string(b); };
  auto st = [&](int i) { return M->strips()[(size_t)i]; };
  auto at = [](ui::View* v, const SkRect& r) { const SkRect w = v->winRect(); return SkPoint{w.left() + r.centerX(), w.top() + r.centerY()}; };
  auto tapView = [&](ui::View* v, int clicks = 1, int button = 0) { const SkRect r = v->winRect(); R.click(r.centerX(), r.centerY(), clicks, button); R.settle(0.1); };
  auto tapRect = [&](const SkRect& r, int clicks = 1, int button = 0) { R.click(r.centerX(), r.centerY(), clicks, button); R.settle(0.1); };
  auto closeAll = [&] { for (int i = 0; i < 8 && app.ui().topLayer(); ++i) { app.key({true, false, Key::Escape, 0}); R.frame(); } R.settle(0.05); };
  std::function<ui::View*(ui::View*, const std::string&)> find = [&](ui::View* v, const std::string& t) -> ui::View* {
    for (auto& k : v->children()) {
      if (k->hidden()) continue;
      if (k->describe() == t) return k.get();
      if (ui::View* r = find(k.get(), t)) return r;
    }
    return nullptr;
  };
  auto undo = [&] { S->undo(); M->songChanged(); R.settle(0.1); };
  auto space = [&] { app.key({true, false, Key::Space, 0}); R.settle(0.2); };
  // the mean brightness of a part of the window, and how many of its pixels are the Clash mark's red (a red that leans to
  // pink: a red channel's own picture is not counted)
  auto light = [&](const SkRect& r) {
    double sum = 0;
    int n = 0;
    for (int y = (int)r.top(); y < (int)r.bottom(); y += 2)
      for (int x = (int)r.left(); x < (int)r.right(); x += 2) { const SkColor c = R.px(x, y); sum += SkColorGetR(c) + SkColorGetG(c) + SkColorGetB(c); ++n; }
    return n ? sum / (3.0 * n) : 0.0;
  };
  auto reds = [&](const SkRect& r) {
    int n = 0;
    for (int y = (int)r.top(); y < (int)std::ceil(r.bottom()); ++y)
      for (int x = (int)r.left(); x < (int)std::ceil(r.right()); ++x) { const SkColor c = R.px(x, y); n += SkColorGetR(c) > 190 && SkColorGetG(c) < 120 && SkColorGetB(c) > SkColorGetG(c) + 14 && SkColorGetB(c) < 150; }
    return n;
  };

  if (A->playing()) space();
  closeAll();
  const MO keep = M->opts;
  const float height0 = M->winRect().height();
  M->opts.meters = false;
  M->opts.picture = true;
  M->opts.pic = MO::kWave;
  M->opts.fx = M->opts.sends = M->opts.scale = M->opts.pan = true;
  M->optsChanged();
  M->setPanelHeight(600);
  M->openSection(-1, MP::kSecNone);
  M->setCompare(false);
  M->stripsArea()->scrollOff = {0, 0};
  R.settle(0.3);

  // ------------------------------------------------------------------------------------------ the pill
  {
    check(M->showButton() && M->mixButton(0) && M->mixButton(1) && M->compareButton() && M->refButton(), "the title has Show, A, B, the compare arrow and Ref");
    const SkRect h = M->showButton()->winRect(), a = M->mixButton(0)->winRect(), b = M->mixButton(1)->winRect(), c = M->compareButton()->winRect(), r = M->refButton()->winRect();
    check(!h.isEmpty() && h.right() <= a.left() + 0.5f && a.right() <= b.left() + 0.5f && b.right() <= c.left() + 0.5f && c.right() <= r.left() + 0.5f,
          "in the order Show, A, B, arrow, Ref (" + num(h.left()) + ", " + num(a.left()) + ", " + num(b.left()) + ", " + num(c.left()) + ", " + num(r.left()) + ")");
    check(std::fabs(c.width() - c.height()) < 4.5f && c.width() < 24, "the compare arrow is a small square (" + num(c.width()) + " x " + num(c.height()) + ")");
  }

  // ------------------------------------------------------------------------------------------ the compare bar
  const float rows0 = M->stripsArea()->winRect().height();
  {
    const SkRect arrow0 = M->compareButton()->winRect();
    tapView(M->compareButton());
    R.settle(0.2);
    check(M->compareOpen() && M->compareBar() && !M->compareBar()->hidden(), "the square arrow opens the compare bar");
    const SkRect bar = M->compareBar()->winRect(), win = M->winRect();
    check(bar.left() >= win.left() && bar.right() <= win.right() + 0.5f && bar.top() >= win.top() && std::fabs(bar.height() - 30) < 0.5f && bar.bottom() <= M->stripsArea()->winRect().top() + 0.5f,
          "it stands at the top of the Mixer, above the channels (" + num(bar.top() - win.top()) + " under the edge, " + num(bar.height()) + " high)");
    check(std::fabs(rows0 - M->stripsArea()->winRect().height() - 36) < 1.5f, "and takes 36 points from the channels (" + num(rows0 - M->stripsArea()->winRect().height()) + ")");
    check(M->compareButton()->winRect() == arrow0, "the arrow keeps its size and its place when the bar is open");
    float x = bar.left();
    bool ok = true;
    for (const char* n : {"differ", "a", "b", "copy", "match", "blind", "bar", "keep"}) {
      const SkRect r = M->compareRect(n);
      ok = ok && !r.isEmpty() && r.left() >= x - 0.5f && r.right() <= bar.right() && r.top() >= bar.top() && r.bottom() <= bar.bottom();
      x = r.right();
    }
    check(ok, "the bar holds how the mixes differ, A, B, Copy, Match loudness, Blind test, Switch on the bar and Keep as a version, side by side");
    check(M->matchOn() && !M->blind() && !M->onBar(), "Match loudness starts on, Blind test and Switch on the bar off");
  }

  // ------------------------------------------------------------------------------------------ the two mixes
  const double v1 = S->tracks[1].vol, p2 = S->tracks[2].pan, m0 = S->masterDb;
  const double pB = p2 > 0 ? -0.4 : 0.4;
  {
    if (M->mixAB()) M->switchMix(0);
    M->copyMix();
    R.settle(0.1);
    check(M->mixDiffer() == 0 && M->compareText() == "A and B are the same", "after a copy the two mixes are the same (\"" + M->compareText() + "\")");
    tapRect(M->compareRect("b"));
    const fm::Value ab = S->value().get("mxab");
    check(M->mixAB() == 1 && ab.get("cur").isNum() && ab.get("cur").num() == 1 && ab.get("other").get("tracks").get(S->tracks[1].id).isObj(),
          "a click on B in the bar: mix B is on, and the song holds which one is on and the other mix");
    S->setTrackNum(1, "vol", v1 * 0.5);
    S->setTrackNum(2, "pan", pB);
    S->setMasterDb(m0 - 2);
    M->commit(false);
    R.settle(0.1);
    check(M->mixDiffer() == 3 && M->compareText() == "3 channels differ between A and B", "two channels and the Master moved in B: three differ (\"" + M->compareText() + "\")");
    tapView(M->mixButton(0));
    check(M->mixAB() == 0 && std::fabs(S->tracks[1].vol - v1) < 1e-9 && std::fabs(S->tracks[2].pan - p2) < 1e-9 && std::fabs(S->masterDb - m0) < 1e-9 && M->mixDiffer() == 3,
          "A on the pill: mix A stands as it stood, B keeps its own");
    undo();
    check(M->mixAB() == 1 && std::fabs(S->tracks[1].vol - v1 * 0.5) < 1e-9 && std::fabs(S->masterDb - (m0 - 2)) < 1e-9, "a switch is one undo step: mix B is on again with its settings");
    S->redo();
    M->songChanged();
    R.settle(0.1);
    check(M->mixAB() == 0 && std::fabs(S->tracks[1].vol - v1) < 1e-9, "and redo switches again");
    tapView(M->mixButton(1));

    M->setMixName(1, "Louder vocal");
    check(M->mixName(1) == "Louder vocal" && M->mixName(0) == "Mix A", "a mix gets a name of its own");
    R.settle(0.1);
    tapRect(M->compareRect("a"), 2);
    check(app.ui().topLayer() != nullptr && M->mixAB() == 1, "a double-click on a mix in the bar asks for its name");
    closeAll();

    // saved with the song, with a note on a channel
    S->setNote(2, "Too bright?");
    M->commit(false);
    std::string err;
    const std::string file = R.out + "/state/part3.421";
    check(S->saveCopy(file, err), "the song saves " + err);
    song::Song back;
    const bool opened = back.open(file, err);
    check(opened && back.tracks.size() == S->tracks.size(), "and opens again " + err);
    if (opened && back.tracks.size() == S->tracks.size()) {
      const fm::Value b = back.value().get("mxab");
      const fm::Value o = b.get("other").get("tracks").get(S->tracks[1].id);
      check(b.get("cur").isNum() && b.get("cur").num() == 1 && o.get("vol").isNum() && std::fabs(o.get("vol").num() - v1) < 1e-9 && std::fabs(back.tracks[1].vol - v1 * 0.5) < 1e-9 &&
                b.get("names").size() == 2 && b.get("names").at(1).isStr() && std::string(b.get("names").at(1).str()) == "Louder vocal",
            "the reopened song has mix B on, mix A beside it and the mix's name");
      check(back.tracks[2].note == "Too bright?", "and the note on the channel (\"" + back.tracks[2].note + "\")");
    }
    S->setNote(2, "");
    M->commit(false);
  }

  // ------------------------------------------------------------------------------------------ Match loudness
  // The test engine's own Master loudness is the same for every mix, so it is switched off here and the Master's meter is
  // fed by hand: -5 LUFS while mix A plays, -15 while mix B plays.
  {
    auto send0 = M->sendListen;
    int sent = 0;
    bool may = true;
    M->sendListen = [&] { ++sent; return may; };
    song::setSimMeters(false);
    M->switchMix(0);
    M->setMatch(true);
    space();
    check(A->playing(), "the song plays");
    auto play = [&](float lufs, int frames) {
      for (int i = 0; i < frames; ++i) {
        song::Meter q;
        q.l = q.r = 0.6f;
        q.lufsS = lufs;
        M->metersIn({{"@master", q}});
        R.frame();
      }
    };
    M->switchMix(1);
    play(-15, 1500);
    const float lb = M->mixLufs(1);
    check(lb > -15.6f && lb < -14.5f, "mix B's loudness is measured while it plays (" + num(lb) + " LUFS)");
    M->switchMix(0);
    R.settle(0.1);
    const uint64_t params0 = A->engine().paramsSent;
    play(-5, 1500);
    const float la = M->mixLufs(0), d = M->matchDb();
    check(la > -6.5f && la < -4.9f, "and mix A's (" + num(la) + " LUFS)");
    check(d < -7 && std::fabs(d + (la - lb)) < 0.11f && sent > 0, "the louder mix is turned down by the difference, through the listening stage (" + num(d) + " dB for " + num(la - lb) + ")");
    check(std::fabs(S->masterDb - m0) < 1e-9 && A->engine().paramsSent == params0, "the Master's own level is not touched, in the song or in the engine");
    R.shot("mixer-compare-bar");
    const int n0 = sent;
    M->switchMix(1);
    check(M->matchDb() == 0 && sent > n0, "mix B, the quieter one, plays as it is");
    M->switchMix(0);
    check(std::fabs(M->matchDb() - d) < 0.11f, "back on A it is turned down again at once");
    tapRect(M->compareRect("match"));
    check(!M->matchOn() && M->matchDb() == 0, "Match loudness off: nothing is turned down");
    tapRect(M->compareRect("match"));
    check(M->matchOn() && std::fabs(M->matchDb() - d) < 0.11f, "and on again");
    may = false;  // Settings > Audio, Bit perfect: nothing may stand between the Master and the converter
    M->setMatch(false);
    M->setMatch(true);
    check(M->matchDb() == 0 && !M->matchCan(), "where the listening stage may not turn down, nothing is");
    may = true;
    M->setMatch(false);
    M->setMatch(true);
    check(M->matchCan() && M->matchDb() < -7, "and again where it may");
    song::setSimMeters(true);
    M->sendListen = send0;
    if (send0) send0();
  }

  // ------------------------------------------------------------------------------------------ Switch on the bar
  {
    tapRect(M->compareRect("bar"));
    check(M->onBar(), "Switch on the bar goes on");
    const double b0 = A->playBeat();
    tapView(M->mixButton(1));
    check(M->mixAB() == 0 && M->mixWaiting() == 1 && M->compareText() == "Louder vocal comes at the next bar", "while the song plays a switch waits (\"" + M->compareText() + "\")");
    int n = 0;
    double f1 = b0, f2 = b0;  // where the song stood when the frame of the switch began, and the frame before it
    while (M->mixWaiting() >= 0 && n++ < 900) { f2 = f1; f1 = A->playBeat(); R.frame(); }
    const double line = S->sigs.barEnd(b0 + 1e-3), b1 = A->playBeat();
    // In the first frame that reaches the line: the frame before it began in front of the line (the song runs on the real
    // clock here, so a frame is as long as this machine takes to draw it), and never early. Or the song's loop jumped back.
    check(M->mixAB() == 1 && ((f2 < line && b1 > line - 0.05) || b1 < b0),
          "and comes on the bar line (asked at beat " + num(b0) + ", line " + num(line) + ", came at " + num(b1) + ", the frame before began at " + num(f2) + ")");
    tapView(M->mixButton(0));
    check(M->mixWaiting() == 0, "the other way round waits too");
    tapView(M->mixButton(1));
    check(M->mixWaiting() < 0 && M->mixAB() == 1, "a click on the mix that is on calls the wait off");
    tapView(M->mixButton(0));
    space();
    R.settle(0.3);
    check(!A->playing() && M->mixAB() == 0 && M->mixWaiting() < 0, "when the song stops, the mix that waited comes at once");
    tapRect(M->compareRect("bar"));
    check(!M->onBar(), "Switch on the bar off");
    tapView(M->mixButton(1));
    check(M->mixAB() == 1, "without it a switch is at once");
    tapView(M->mixButton(0));
  }

  // ------------------------------------------------------------------------------------------ Blind test
  {
    const SkRect rows = M->stripsArea()->winRect();
    tapRect(M->compareRect("blind"));
    R.settle(0.2);
    ui::View* cover = M->blindCover();
    check(M->blind() && cover && !cover->hidden() && cover->winRect().top() <= rows.top() + 0.5f && cover->winRect().bottom() >= rows.bottom() - 0.5f && cover->winRect().left() <= rows.left() + 0.5f,
          "Blind test covers the channels");
    check(M->compareRect("a").isEmpty() && M->compareRect("b").isEmpty() && M->compareRect("copy").isEmpty() && !M->compareRect("blind").isEmpty() && M->compareText().rfind("Blind test", 0) == 0,
          "the bar no longer says which mix is on");
    tapView(M->mixButton(1));
    check(M->mixAB() == M->blindMix(1), "button 2 plays the mix behind it");
    tapView(M->mixButton(0));
    check(M->mixAB() == M->blindMix(0), "button 1 the other");
    {  // Nothing outside the Mixer may tell the two apart (hands-on test of 1.845: the track headers still showed the volumes).
      // The Mixer is made short so that tracks show below it, and B gets a muted track there: its M lights in the header and
      // the arrangement draws its clips pale.
      tapRect(M->compareRect("blind"));
      const SkPoint p0 = M->place();
      const float w0 = M->savedWidth(), h0 = M->panelHeight();
      M->setPlace(p0.x(), p0.y(), w0, 230);
      app.showDevices(true);  // the strip beside the devices shows the selected track's volume, pan, mute and solo
      R.settle(0.6);
      dev::TrackStrip* strip = app.devicesDock() ? app.devicesDock()->strip() : nullptr;
      const SkRect sr = strip && !app.devicesDock()->hidden() ? strip->winRect() : SkRect::MakeEmpty();
      const SkRect mr = M->winRect(), hw = A->headers()->winRect();
      const int W = (int)app.ui().size().width(), H = (int)app.ui().size().height(), y0 = (int)mr.bottom() + 14, hx = (int)hw.right();
      int tk = -1;
      for (int i = 0; i < (int)S->tracks.size() && tk < 0; ++i) {
        const SkRect r = A->headers()->card(i).makeOffset(hw.left(), hw.top());
        if (r.top() > y0 && r.height() > 20 && (sr.isEmpty() || r.top() + 30 < app.devicesDock()->winRect().top()) && !S->tracks[(size_t)i].mute) tk = i;
      }
      if (tk >= 0) A->selectTrack(tk);
      if (!M->mixAB()) M->switchMix(1);
      if (tk >= 0) A->toggleTrack(tk, "mute");
      R.settle(0.2);
      M->switchMix(0);
      auto grab = [&](int x1) {
        std::vector<SkColor> v;
        for (int y = y0; y < H; ++y) for (int x = 0; x < x1; ++x) v.push_back(R.px(x, y));
        return v;
      };
      auto differ = [&](const std::vector<SkColor>& a, const std::vector<SkColor>& b, int x1, std::string* where = nullptr) {
        int n = 0, l = 1 << 30, t = 1 << 30, r = -1, bt = -1;
        for (size_t i = 0; i < a.size() && i < b.size(); ++i)
          if (a[i] != b[i]) { const int x = (int)i % x1, y = y0 + (int)i / x1; ++n; l = std::min(l, x); r = std::max(r, x); t = std::min(t, y); bt = std::max(bt, y); }
        if (where && n) *where = ", within " + std::to_string(l) + "," + std::to_string(t) + " to " + std::to_string(r) + "," + std::to_string(bt);
        return n + (a.size() != b.size() ? 1 : 0);
      };
      // Every picture compared here is a full redraw (R.shot): after a part redraw a few pixels at the redrawn area's
      // edges stand differently, whatever the mix.
      R.settle(8);  // notices go by themselves
      R.shot("mixer-open-headers");
      const auto openA = grab(hx);
      std::vector<SkColor> stripA;
      auto grabStrip = [&] {
        std::vector<SkColor> v;
        for (int y = (int)sr.top(); y < (int)sr.bottom(); ++y) for (int x = (int)sr.left(); x < (int)sr.right(); ++x) v.push_back(R.px(x, y));
        return v;
      };
      stripA = grabStrip();
      M->switchMix(1);
      R.settle(8);
      R.shot("mixer-open-headers");
      const int shows = differ(openA, grab(hx), hx);
      check(tk >= 0 && shows > 0, "without a Blind test the track headers below the Mixer show which mix is on (track " + std::to_string(tk) + ", " +
                                      std::to_string(shows) + " pixels differ)");
      {
        const auto stripB = grabStrip();
        int n = 0;
        for (size_t i = 0; i < stripA.size(); ++i) n += stripA[i] != stripB[i];
        check(!sr.isEmpty() && sr.top() > y0 && n > 0, "and so does the strip beside the devices (" + std::to_string(n) + " pixels differ in " +
                                                           std::to_string((int)sr.left()) + "," + std::to_string((int)sr.top()) + " " + std::to_string((int)sr.width()) + "x" +
                                                           std::to_string((int)sr.height()) + ")");
      }
      M->switchMix(0);
      tapRect(M->compareRect("blind"));
      R.settle(8);
      R.shot("mixer-blind-headers");
      const auto still = grab(W);
      R.settle(0.5);
      R.shot("mixer-blind-headers");
      std::string at;
      const int moves = differ(still, grab(W), W, &at);
      tapView(M->mixButton(M->mixAB() == M->blindMix(0) ? 1 : 0));
      R.settle(0.5);
      R.shot("mixer-blind-headers-switched");
      const int tells = differ(still, grab(W), W, &at);
      check(strip && strip->meter() && strip->meter()->hidden(), "the strip's meter is hidden in a Blind test");
      check(M->blind() && ui::mixHidden() && moves == 0 && tells == 0,
            "in a Blind test a switch changes nothing in the window outside the Mixer: headers, the strip beside the devices, clips (" +
                std::to_string(tells) + " pixels differ, " + std::to_string(moves) + " moved by themselves" + at + ")");
      {
        const SkRect mt = M->compareRect("match"), cb = M->compareBar()->winRect();
        const std::string tip = M->compareBar()->hintAt({mt.centerX() - cb.left(), mt.centerY() - cb.top()});
        check(tip.rfind("Match loudness", 0) == 0 && tip.find("the mix that is on") == std::string::npos, "the Match loudness tip does not say which of the two is the louder one");
      }
      for (int k : {0, 1})
        check(M->mixButton(k)->tip.find("Mix A") == std::string::npos && M->mixButton(k)->tip.find("Mix B") == std::string::npos,
              "and the tip of button " + std::to_string(k + 1) + " does not name a mix");
      tapView(M->mixButton(M->mixAB() == M->blindMix(0) ? 1 : 0));
      tapRect(M->compareRect("blind"));
      check(!M->blind() && !ui::mixHidden() && M->mixButton(0)->tip.rfind("Mix A", 0) == 0, "Blind test off: the headers show again");
      if (!M->mixAB()) M->switchMix(1);
      if (tk >= 0) A->toggleTrack(tk, "mute");
      R.settle(0.2);
      M->switchMix(0);
      check(strip && strip->meter() && !strip->meter()->hidden(), "and the strip has its meter again");
      app.showDevices(false);
      M->setPlace(p0.x(), p0.y(), w0, h0);
      R.settle(0.6);
      tapRect(M->compareRect("blind"));
      R.settle(0.2);
    }
    M->openSettings({300, 100});
    R.settle(0.2);
    R.shot("mixer-blind");
    M->closeSettings();
    tapRect(M->compareRect("blind"));
    check(!M->blind() && cover->hidden() && !M->compareRect("a").isEmpty() && std::fabs(M->stripsArea()->winRect().height() - rows.height()) < 0.5f, "Blind test off: the channels and the two mixes show again");
    M->setBlind(true);
    tapView(M->compareButton());
    R.settle(0.2);
    check(!M->compareOpen() && !M->blind() && std::fabs(M->stripsArea()->winRect().height() - rows0) < 1.5f, "closing the bar ends a blind test and gives the channels their height back");
    tapView(M->compareButton());
    R.settle(0.2);
    if (M->mixAB()) M->switchMix(0);
  }

  // ------------------------------------------------------------------------------------------ Keep as a version
  {
    const size_t n0 = S->value().get("snaps").size();
    tapRect(M->compareRect("keep"));
    check(app.ui().topLayer() != nullptr, "Keep as a version asks for a name");
    app.key({true, false, Key::Enter});
    R.settle(0.2);
    const fm::Value L = S->value().get("snaps");
    check(L.size() == n0 + 1 && !app.ui().topLayer(), "Enter keeps it as a snapshot");
    if (L.size() == n0 + 1) {
      const fm::Value s = L.at(n0);
      check(s.get("name").isStr() && std::string(s.get("name").str()) == "Mix A" && s.get("d").get("tracks").get(S->tracks[1].id).isObj(), "under the mix's name, with every channel");
    }
    undo();
    check(S->value().get("snaps").size() == n0, "one undo takes the version away");
  }

  // ------------------------------------------------------------------------------------------ Ref
  {
    auto ref0 = A->refIsOn;
    auto name0 = M->refName;
    auto cmd0 = M->runCmd;
    bool on = false;
    std::string got;
    A->refIsOn = [&] { return on; };
    M->refName = [] { return std::string("Night drive"); };
    M->runCmd = [&](const std::string& c) { got = c; if (c == "ref.flip") on = !on; };
    R.shot("mixer-ref-off");
    const SkRect r1 = st(1)->winRect(), rm = M->master()->winRect();
    const double l0 = light(r1), lm0 = light(rm);
    tapView(M->refButton());
    R.settle(0.3);
    check(got == "ref.flip" && M->refShown(), "Ref on the pill switches to the reference song");
    R.shot("mixer-ref");
    const double l1 = light(r1), lm1 = light(rm);
    check(l1 < l0 * 0.88 && l1 > l0 * 0.35, "while it sounds the channels step back (brightness " + num(l0) + " to " + num(l1) + ")");
    check(std::fabs(lm1 - lm0) < lm0 * 0.12, "the Master stays lit: it carries the reference (" + num(lm0) + " to " + num(lm1) + ")");
    tapView(M->refButton(), 1, 1);
    {  // its menu: the reference songs, and the thin line in the Map
      std::string all;
      std::function<void(const ui::View*)> walk = [&](const ui::View* v) { all += v->describe() + "|"; for (auto& k : v->children()) walk(k.get()); };
      if (app.ui().topLayer()) walk(app.ui().topLayer());
      check(all.find("Reference songs") != std::string::npos && all.find("Reference line in Map") != std::string::npos, "a right-click on Ref has the reference songs and the thin line in the Map");
    }
    closeAll();
    tapView(M->refButton());
    R.settle(0.3);
    R.shot("mixer-ref-off");
    check(!M->refShown() && std::fabs(light(r1) - l0) < 1.0, "Ref again: the mix is back and the channels are lit as before");
    A->refIsOn = ref0;
    M->refName = name0;
    M->runCmd = cmd0;
    M->refChanged();
  }

  // ------------------------------------------------------------------------------------------ the Mixer's history
  {
    auto last = [&] { return M->history().empty() ? std::string() : M->history().back().text; };
    auto grown = [&](size_t before, int by) { return M->history().size() == std::min<size_t>(80, before + (size_t)by); };
    R.settle(1.2);  // a new move, not the tail of the one before
    const std::string n1 = S->tracks[1].name, n2 = S->tracks[2].name;
    size_t n0 = M->history().size();
    check(n0 >= 1 && M->historyAt() == (int)n0 - 1, "the history has followed the Mixer so far (" + std::to_string(n0) + " lines)");
    const double v = S->tracks[1].vol;
    SkPoint f = at(st(1), st(1)->faderRect());
    R.drag(f.x(), f.y(), f.x(), f.y() - 24, 6);
    check(std::fabs(S->tracks[1].vol - v) > 1e-4 && grown(n0, 1) && last().rfind(n1 + " ", 0) == 0 && last().find("dB") != std::string::npos,
          "a whole fader drag is one line that says from where to where: \"" + last() + "\"");
    R.settle(1.2);
    n0 = M->history().size();
    SkPoint m = at(st(2), st(2)->muteRect());
    R.click(m.x(), m.y(), 1, 0);
    check(S->tracks[2].mute && grown(n0, 1) && last() == n2 + " muted", "a mute is a line: \"" + last() + "\"");
    R.click(m.x(), m.y(), 1, 0);
    check(!S->tracks[2].mute && M->history().size() == n0 && last() != n2 + " muted", "taken back within a second it leaves no line");
    R.settle(1.2);
    R.click(m.x(), m.y(), 1, 0);
    R.settle(1.2);
    S->setTrackNum(2, "pan", S->tracks[2].pan > 0 ? -0.3 : 0.3);
    M->commit(false);
    check(last().rfind(n2 + " pan ", 0) == 0, "a pan move is a line: \"" + last() + "\"");
    const int top = M->historyAt();
    const size_t all = M->history().size();
    const double panNow = S->tracks[2].pan;
    // the window: newest first, a click on a line goes back to it
    tapView(M->showButton());
    tapView(find(app.ui().topLayer(), "History\xE2\x80\xA6"));
    R.settle(0.2);
    ui::View* pop = app.ui().topLayer();
    check(pop && pop->describe() == "Mixer history" && find(pop, last()), "History in the Show menu opens the list, the newest line in it");
    R.shot("mixer-history");
    ui::View* row = pop ? find(pop, M->history()[(size_t)top - 2].text) : nullptr;
    check(row != nullptr, "the line from before the mute is in the list");
    if (row) {
      tapView(row);
      check(!S->tracks[2].mute && std::fabs(S->tracks[2].pan - panNow) > 1e-6 && M->historyAt() == top - 2 && M->history().size() == all,
            "a click on it: the Mixer stands as it stood then, and the later lines stay");
      check(app.ui().topLayer() == pop, "the list stays open");
      R.shot("mixer-history-back");
      undo();
      check(S->tracks[2].mute && std::fabs(S->tracks[2].pan - panNow) < 1e-9 && M->historyAt() == top && M->history().size() == all, "going back is one undo step, and the history follows the undo");
    }
    closeAll();
    // the arrangement's undo walks the same lines
    undo();
    check(M->historyAt() == top - 1 && M->history().size() == all, "an undo of the pan move: the history stands one line back and loses none");
    undo();
    R.settle(0.1);
    {  // the list is closed: a window that gets its address (as on a Mac, 24 Dec 2026) must not be filled as if it were the list
      struct Other : ui::Box {
        Other() : Box(Box::Panel, 10, true) { width(120).height(40); }
        void* same = nullptr;  // as large as the list, so that it gets its place
      };
      tapView(M->showButton());
    tapView(find(app.ui().topLayer(), "History\xE2\x80\xA6"));
      ui::View* list = app.ui().topLayer();
      closeAll();
      std::vector<ui::View*> open;
      ui::View* twin = nullptr;
      for (int i = 0; i < 40 && !twin; ++i) {
        open.push_back(app.ui().openLayer(std::make_unique<Other>(), {40, 40}, false, false));
        if (open.back() == list) twin = open.back();
      }
      S->setTrackNum(2, "pan", panNow > 0 ? -0.2 : 0.2);
      M->commit(false);
      bool untouched = true;
      for (ui::View* v : open) untouched = untouched && v->children().empty();
      check(untouched, std::string("a move after the list is closed leaves other windows alone") + (twin ? " (one stands at the list's address)" : ""));
      for (ui::View* v : open) app.ui().closeLayer(v);
      undo();
      R.settle(0.1);
    }
    // a switch of the mix is one line
    R.settle(1.2);
    n0 = M->history().size();
    M->switchMix(1);
    check(last() == "Mix B on", "a switch to mix B is one line: \"" + last() + "\"");
    M->switchMix(0);
    check(last() == "Mix A on", "and back: \"" + last() + "\"");
    {  // Copy takes the loudness along, and an undo takes it back (hands-on test of 1.846: B kept the copied -10.7 LUFS)
      R.settle(1.2);
      const int on = M->mixAB();
      const float heardOn = M->mixLufs(on), heardOther = M->mixLufs(1 - on);
      M->copyMix();
      R.settle(0.2);
      check(std::fabs(heardOn - heardOther) > 1 && std::fabs(M->mixLufs(1 - on) - heardOn) < 0.01f,
            "a copy gives the other mix the loudness of the one that is on (" + num(heardOther) + " becomes " + num(M->mixLufs(1 - on)) + " LUFS)");
      undo();
      check(std::fabs(M->mixLufs(1 - on) - heardOther) < 0.01f && std::fabs(M->mixLufs(on) - heardOn) < 0.01f,
            "an undo of the copy gives it its own loudness back (" + num(M->mixLufs(1 - on)) + " LUFS)");
      S->redo();
      M->songChanged();
      R.settle(0.1);
      check(std::fabs(M->mixLufs(1 - on) - heardOn) < 0.01f, "and a redo the copied one (" + num(M->mixLufs(1 - on)) + " LUFS)");
      undo();
    }
    {  // a switch to a mix that equals the other one is a line too (hands-on test of 1.845: B right after opening a song was not)
      R.settle(1.2);
      M->copyMix();
      R.settle(1.2);
      const size_t nb = M->history().size();
      const int was = M->mixAB();
      M->switchMix(1 - was);
      check(M->mixDiffer() == 0 && grown(nb, 1) && last() == (was ? "Mix A on" : "Mix B on"), "a switch between two equal mixes is a line: \"" + last() + "\"");
      R.settle(1.2);
      M->switchMix(was);
      R.settle(1.2);
    }
  }

  // ------------------------------------------------------------------------------------------ notes on channels
  {
    check(!keep.notes && MO{}.notes == false, "notes are off until you switch them on");
    M->opts.notes = false;
    M->optsChanged();
    R.settle(0.1);
    check(st(1)->noteRect().isEmpty(), "without them a channel has no note line");
    const float pic0 = st(1)->picRect().top();
    M->opts.notes = true;
    M->optsChanged();
    R.settle(0.1);
    const SkRect nr = st(1)->noteRect();
    check(!nr.isEmpty() && nr.top() >= st(1)->nameRect().bottom() - 4 && st(1)->picRect().top() > pic0 + 8, "switched on, every channel has a line under its name");
    SkPoint p = at(st(1), nr);
    R.click(p.x(), p.y(), 1, 0);
    R.settle(0.2);
    check(M->notePop() != nullptr, "a click on it asks for the note");
    TextEvent te;
    te.utf8 = "Check the low end";
    app.text(te);
    app.key({true, false, Key::Enter});
    R.settle(0.2);
    check(S->tracks[1].note == "Check the low end" && !M->notePop(), "Enter writes it on the channel (\"" + S->tracks[1].note + "\")");
    R.shot("mixer-notes");
    undo();
    check(S->tracks[1].note.empty(), "one undo takes it off");
    S->redo();
    M->songChanged();
    R.settle(0.1);
    check(S->tracks[1].note == "Check the low end", "redo writes it again");
    S->setNote(1, "");
    M->commit(false);
    M->opts.notes = false;
    M->optsChanged();
    R.settle(0.1);
  }

  // ------------------------------------------------------------------------------------------ the Clash marks
  {
    M->opts.clashMarks = true;
    M->opts.pic = MO::kWave;
    M->optsChanged();
    std::vector<int> leaves;
    for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind != "group" && S->tracks[i].kind != "return" && M->audible((int)i)) leaves.push_back((int)i);
    std::string muted;
    for (auto& t : S->tracks) if (t.mute || t.solo) muted += std::string(t.mute ? ", muted " : ", solo ") + t.name;
    check(leaves.size() >= 3 && M->clashLive, "with the marks on, the channels are compared under any picture (" + std::to_string(leaves.size()) + " sounding channels, comparing " + std::to_string(M->clashLive) + muted + ")");
    if (leaves.size() >= 3) {
      auto sine = [](double hz) { std::vector<int8_t> sc; for (int i = 0; i < 256; ++i) { const int v = (int)std::lround(std::sin(i * 2 * 3.14159265 * hz / 48000) * 127); sc.push_back((int8_t)v); sc.push_back((int8_t)v); } return sc; };
      const int a = leaves[0], b = leaves[1], c = leaves[2];
      auto feed = [&](int frames) {
        for (int i = 0; i < frames; ++i) {
          std::vector<std::pair<std::string, song::Meter>> ms;
          for (int t : {a, b, c}) { song::Meter q; q.l = q.r = .7f; q.rms = .5f; q.scope = sine(t == c ? 9000 : 187.5); ms.push_back({S->tracks[(size_t)t].id, q}); }
          M->metersIn(ms);
          R.step(1 / 30.0);
        }
      };
      feed(90);
      check(M->rivalOf(a) == b && M->rivalOf(b) == a && M->rivalOf(c) < 0, "two channels with the same low sound fight each other, the third nobody");
      check(M->rivalName(b) == std::to_string(b + 1), "a channel is named by its number (\"" + M->rivalName(b) + "\")");
      R.shot("mixer-clash-marks");
      auto mark = [&](int t) { const SkRect w = st(t)->winRect(), r = st(t)->clashMarkRect(); return SkRect::MakeXYWH(w.left() + r.left(), w.top() + r.top(), r.width(), r.height()); };
      // a small digit: 11 full red pixels with the fonts of Linux and Windows, 5 or 6 with the thinner one of some Macs
      const int ra = reds(mark(a)), rb = reds(mark(b)), rc = reds(mark(c));
      check(ra > 3 && rb > 3 && rc == 0, "the Wave pictures of the two carry the other's number in red at the upper right, the third none (" + std::to_string(ra) + ", " + std::to_string(rb) + ", " + std::to_string(rc) + " red pixels)");
      // the switch: under the picture menu's left half
      ui::View* menu = M->openPictures(-2, {300, 120});
      R.settle(0.2);
      ui::View* sw = menu ? find(menu, "Clash marks on every picture") : nullptr;
      check(sw != nullptr, "the picture menu has the switch Clash marks on every picture");
      R.shot("mixer-clash-switch");
      if (sw) {
        tapView(sw);
        check(!M->opts.clashMarks, "a click switches the marks off");
        closeAll();
        feed(30);
        R.shot("mixer-clash-marks-off");
        check(reds(mark(a)) == 0 && reds(mark(b)) == 0 && !M->clashLive, "no mark is drawn then, and nothing is measured for it (" + std::to_string(reds(mark(a))) + ", " + std::to_string(reds(mark(b))) + " red pixels)");
        check(!app.frame().prefs.flag("mixer.clashMarks"), "the choice is kept in the settings");
        M->opts.clashMarks = true;
        M->optsChanged();
      }
      closeAll();
      std::vector<std::pair<std::string, song::Meter>> quiet;
      for (int t : {a, b, c}) quiet.push_back({S->tracks[(size_t)t].id, song::Meter{}});
      for (int i = 0; i < 150; ++i) { M->metersIn(quiet); R.step(1 / 30.0); }
      check(M->rivalOf(a) < 0 && M->rivalOf(b) < 0, "after the sound nobody fights");
      R.settle(1);
    }
  }

  // ------------------------------------------------------------------------------------------ an opened channel
  {
    M->openSection(-1, MP::kSecNone);
    R.settle(0.2);
    const float w1 = st(1)->stripW(), w2 = st(2)->stripW(), fw = st(1)->faderRect().width(), ph = st(1)->picRect().height();
    const float winW = M->winRect().width();
    SkPoint p = at(st(1), st(1)->picRect());
    R.click(p.x(), p.y(), 1, 0);
    R.settle(0.3);
    check(M->openTrack() == 1 && M->openSec() == MP::kSecPic && st(1)->openSec() == MP::kSecPic && st(2)->openSec() == 0, "a click on a channel's picture opens that channel");
    check(std::fabs(st(1)->stripW() - std::max(134.f, w1)) < 0.5f && st(2)->stripW() == w2, "it stands 134 wide, the others keep their width (" + num(st(1)->stripW()) + ")");
    check(st(1)->picRect().height() > ph + 20 && std::fabs(st(1)->picRect().height() - 108) < 12.5f, "its picture is large (" + num(ph) + " to " + num(st(1)->picRect().height()) + " high)");
    check(std::fabs(st(1)->faderRect().width() - fw) < 0.5f, "its level does not get fat (" + num(st(1)->faderRect().width()) + " for " + num(fw) + ")");
    check(A->selTrack == 1 && M->isSelected(1), "an opened channel is selected like any other");
    check(M->winRect().width() >= winW - 0.5f, "the window makes room for it");
    R.shot("mixer-open-picture");
    p = at(st(3), st(3)->picRect());
    R.click(p.x(), p.y(), 1, 0);
    R.settle(0.3);
    check(M->openTrack() == 3 && st(1)->openSec() == 0 && std::fabs(st(1)->stripW() - w1) < 0.5f, "one channel at a time: opening another closes the first");
    p = at(st(3), st(3)->picRect());
    R.click(p.x(), p.y(), 1, 0);
    R.settle(0.3);
    check(M->openTrack() < 0 && std::fabs(st(3)->picRect().height() - ph) < 0.5f && std::fabs(M->winRect().width() - winW) < 1.5f, "a click on the opened picture closes it again");

    // the effects: every effect with its name, and dials for its first settings
    const int nfx = (int)S->tracks[2].fx.size();
    p = at(st(2), st(2)->fxRect(1));
    R.click(p.x(), p.y(), 1, 0);
    R.settle(0.8);  // past the time of a double-click
    check(M->openTrack() == 2 && M->openSec() == MP::kSecFx && M->openFx() == 1 && !st(2)->moreRect().isEmpty(), "a click on an effect opens the channel's effects");
    int heads = 0, dialed = -1;
    for (int i = 0; i < nfx; ++i) {
      heads += !st(2)->headRect(i).isEmpty();
      if (dialed < 0 && st(2)->dialsOf(i) > 0) dialed = i;
    }
    check(heads == nfx && st(2)->dialsOf(1) > 0, "every effect stands there with its name, the clicked one with its dials (" + std::to_string(heads) + " of " + std::to_string(nfx) + ", " + std::to_string(st(2)->dialsOf(1)) + " dials)");
    R.shot("mixer-open-effects");
    if (dialed >= 0) {
      const std::string pid = st(2)->dialId(dialed, 0);
      const SkRect dr = st(2)->dialRect(dialed, 0);
      check(pid.rfind("f:", 0) == 0 && dr.width() >= 24 && dr.height() >= 24, "a dial is a knob of that effect, at normal size (" + pid + ", " + num(dr.width()) + " x " + num(dr.height()) + ")");
      const double k0 = A->knobNow(pid);
      SkPoint d = at(st(2), dr);
      d.fY -= dr.height() / 2 - 12;  // on the dial, not on its name
      R.drag(d.x(), d.y(), d.x(), d.y() + (k0 > 0.5 ? 40 : -40), 8);
      const double k1 = A->knobNow(pid);
      check(std::fabs(k1 - k0) > 0.05 && M->openTrack() == 2 && !st(2)->dialRect(dialed, 0).isEmpty(), "dragging it turns the knob, and the channel stays open (" + num(k0) + " to " + num(k1) + ")");
      undo();
      check(std::fabs(A->knobNow(pid) - k0) < 1e-6, "the whole turn is one undo step (" + num(A->knobNow(pid)) + ")");
    }
    {  // the dot in front of an effect's name switches it
      const bool was = S->tracks[2].fx[1].on;
      const SkRect h = st(2)->headRect(1), w = st(2)->winRect();
      R.click(w.left() + h.left() + 6, w.top() + h.centerY(), 1, 0);
      R.settle(0.2);
      check(S->tracks[2].fx[1].on != was && M->openTrack() == 2, "the dot in front of an effect's name switches it on and off");
      const SkRect h2 = st(2)->headRect(1), ww = st(2)->winRect();
      R.click(ww.left() + h2.left() + 6, ww.top() + h2.centerY(), 1, 0);
      R.settle(0.8);
      check(S->tracks[2].fx[1].on == was, "and back");
      // its name closes the section again
      const SkRect h3 = st(2)->headRect(1), w3 = st(2)->winRect();
      R.click(w3.left() + h3.centerX() + 10, w3.top() + h3.centerY(), 1, 1);
      R.settle(0.2);
      check(app.ui().topLayer() != nullptr, "a right-click on an effect's name opens the effect's menu");
      closeAll();
    }
    M->openSection(-1, MP::kSecNone);
    R.settle(0.2);

    // the sends
    int ret = -1, at0 = 0;
    for (size_t i = 0; i < S->tracks.size(); ++i) if (S->tracks[i].kind == "return") { ret = (int)i; break; }
    if (ret < 0) { ret = S->addReturn("reverb", {}, -1); M->songChanged(); R.settle(0.3); }
    check(ret >= 0, "a return to send to");
    if (ret >= 0) {
      const std::string rid = S->tracks[(size_t)ret].id;
      for (size_t i = 0; i < (size_t)ret; ++i) at0 += S->tracks[i].kind == "return";
      S->setSend(1, rid, 0.4);
      M->commit(false);
      R.settle(0.2);
      auto level = [&] { for (auto& [k, v] : S->tracks[1].sends) if (k == rid) return v; return 0.0; };
      const SkRect sr = st(1)->sendRect(at0), w = st(1)->winRect();
      check(!sr.isEmpty(), "the channel shows its send");
      R.click(w.left() + sr.left() + 6, w.top() + sr.centerY(), 1, 0);
      R.settle(0.3);
      check(M->openTrack() == 1 && M->openSec() == MP::kSecSends && !st(1)->sendDialRect(at0).isEmpty() && std::fabs(level() - 0.4) < 1e-9, "a click on a send's name opens the sends, and leaves the send as it is");
      R.shot("mixer-open-sends");
      SkPoint d = at(st(1), st(1)->sendDialRect(at0));
      R.drag(d.x(), d.y(), d.x(), d.y() - 30, 8);
      check(level() > 0.45 && M->openTrack() == 1, "its dial sets how much goes there (" + num(level()) + ")");
      M->openSection(-1, MP::kSecNone);
      R.settle(0.2);
    }

    // the level: its numbers beside it
    {
      const SkRect f = st(1)->faderRect(), w = st(1)->winRect();
      R.click(w.left() + f.left() - 19, w.top() + f.centerY(), 1, 0);
      R.settle(0.3);
      const SkRect reads = st(1)->levelReadsRect();
      check(M->openTrack() == 1 && M->openSec() == MP::kSecLevel && !reads.isEmpty(), "a click on the dB numbers opens the level");
      check(std::fabs(st(1)->faderRect().width() - fw) < 0.5f && reads.left() > st(1)->faderRect().right() && reads.width() >= 52,
            "the level stays as slim, with Peak, Average, Range and Comp as numbers beside it (" + num(reads.width()) + " wide)");
      for (int i = 0; i < 40; ++i) {
        song::Meter q;
        q.l = q.r = 0.5f;
        q.rms = 0.2f;
        M->metersIn({{S->tracks[1].id, q}});
        R.step(1 / 30.0);
      }
      R.shot("mixer-open-level");
      const SkRect w2r = st(1)->winRect();
      check(light(SkRect::MakeXYWH(w2r.left() + reads.left(), w2r.top() + reads.top(), reads.width(), reads.height())) > light(SkRect::MakeXYWH(w2r.left() + reads.left(), w2r.top() + reads.bottom() + 6, reads.width(), 12)) + 2,
            "the numbers are written there");
      R.click(w2r.left() + reads.centerX(), w2r.top() + reads.centerY(), 1, 0);
      R.settle(0.3);
      check(M->openTrack() < 0, "a click on them closes it again");
    }
    // the Level meters view has no opened channels
    p = at(st(1), st(1)->picRect());
    R.click(p.x(), p.y(), 1, 0);
    R.settle(0.3);
    M->opts.meters = true;
    M->optsChanged();
    R.settle(0.2);
    check(M->openTrack() < 0, "the Level meters view opens nothing");
    M->opts.meters = false;
    M->optsChanged();
    M->openSection(-1, MP::kSecNone);
    R.settle(0.2);
  }

  // back to where the rest of the test expects the Mixer
  closeAll();
  if (A->playing()) space();
  if (M->mixAB()) M->switchMix(0);
  S->setTrackNum(1, "vol", v1);
  S->setTrackNum(2, "pan", p2);
  S->setMasterDb(m0);
  if (S->tracks[2].mute) A->toggleTrack(2, "mute");
  M->commit(false);
  M->copyMix();
  M->setMixName(1, "");
  M->setCompare(false);
  M->opts = keep;
  M->optsChanged();
  M->setPanelHeight(height0);
  R.settle(0.3);
  check(!M->compareOpen() && M->openTrack() < 0 && M->mixAB() == 0 && M->mixDiffer() == 0, "all of it closed again");
}

}  // namespace fn
