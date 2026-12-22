// Fortuan Native (task WLP stream 5): the warp view's round bar under the clip (see warp_bar.h).
#include "arrange/warp_bar.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "arrange/arrange.h"
#include "pianoroll/pic_look.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kBarH = 30, kGap = 5, kSlide = 52, kAmountW = 46, kSensW = 60;
}

WarpBar::WarpBar(ArrangeScreen* s) : fS(s) {
  row().alignItems(1).gap(4).padding(4, 6);
  height(kBarH);
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  outset = 6;
  setHidden(true);
  auto pill = [&](Ic ic, const char* text, bool drop, std::function<void()> f, const char* tip) {
    PicPill* b = add<PicPill>(ic, text, drop, std::move(f));
    b->tip = tip;
    fPills.push_back(b);
    return b;
  };
  auto mode = [this](const char* m) {
    return [this, m] { if (song::Song* S = fS->song(); S && !fId.empty() && S->setWarpMode(fId, m)) fS->edited(); };
  };
  fMode = pill(Ic::None, "Mode: Beats", true, nullptr, "Warp mode: how the clip is stretched");
  fMode->onClick = [this, mode] {
    std::vector<MenuItem> items;
    song::Song* S = fS->song();
    int a, b;
    std::string now;
    if (S && S->findClip(fId, a, b)) now = S->tracks[a].clips[b].warpMode == "smooth" ? "" : S->tracks[a].clips[b].warpMode;
    for (auto [m, l, t] : std::vector<std::tuple<const char*, const char*, const char*>>{
             {"beats", "Beats", "keeps the hits sharp (drums, loops)"}, {"", "Smooth", "tonal sounds (vocals, pads)"},
             {"pitch", "Re-Pitch", "speed and pitch together, like tape"}, {"cx", "Complex", "whole mixes"}}) {
      MenuItem o; o.label = std::string(l) + "  ·  " + t; o.check = true; o.checked = now == m; o.run = mode(m);
      items.push_back(o);
    }
    SkRect r = fMode->winRect();
    if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 4});
  };
  add<PicSep>();
  fSnap = pill(Ic::None, "Snap: Song grid", true, [this] { snapMenu(); }, "Snap while dragging a marker (hold Cmd or Alt: no snap)");
  fQ = pill(Ic::None, "Quantize", true, nullptr, "Quantize: pull the markers onto the grid");
  fQ->onClick = [this] {
    std::vector<MenuItem> items;
    MenuItem h; h.label = "Quantize: pull the markers onto the grid"; h.disabled = true; items.push_back(h);
    for (auto [l, g] : std::vector<std::pair<const char*, double>>{{"1/4", 1}, {"1/8", 0.5}, {"1/16", 0.25}, {"1/32", 0.125}}) {
      MenuItem m; m.label = l; m.run = [this, g = g] { quantize(g); }; items.push_back(m);
    }
    SkRect r = fQ->winRect();
    if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 4});
  };
  pill(Ic::None, "Find Hit Markers", false, [this] { if (!findHits() && window()) window()->notify("No clear hits found in this clip", 1); },
       "Find hits: a marker on every loud start of the clip");
  pill(Ic::None, "Clear all", false, [this] { clearAll(); }, "Clear all: remove every marker between the clip's first and last");
  auto ab = [this](bool warped) {
    return [this, warped] {
      song::Song* S = fS->song();
      int a, b;
      if (S && !fId.empty() && S->findClip(fId, a, b) && S->tracks[a].clips[b].warpOn != warped && S->setWarp(fId, warped, nullptr, false)) fS->edited();
    };
  };
  fA = pill(Ic::None, "A", false, ab(false), "A: hear the clip as it was recorded");
  fB = pill(Ic::None, "B", false, ab(true), "B: hear the clip warped");
  pill(Ic::None, "Reset", false, [this] { if (!reset() && window()) window()->notify("Nothing to reset: the clip is as it was when you opened the warp view.", 0); },
       "Put the clip back to how it was when you opened the warp view (undo with Cmd+Z)");
  add<PicSep>();
  auto slide = [this](const char* name, float w, double* v, const char* tip) {
    add<Label>(name, 1, Label::Mut)->width(w);
    Slider* s = add<Slider>(kSlide);
    s->tip = tip;
    s->defaultValue = (float)*v;
    s->setValue((float)*v);
    s->number = true;
    s->format = [](float x) { return std::to_string((int)std::lround(x * 100)) + "%"; };
    s->onChange = [this, v](float x) { *v = x; if (fS->onWarpPrefs) fS->onWarpPrefs(); };
    return s;
  };
  fAmount = slide("Amount", kAmountW, &fS->wzAmount, "How far Quantize pulls the markers to the grid (100% = onto it)");
  fSens = slide("Sensitivity", kSensW, &fS->wzSens, "Find Hit Markers: higher finds quieter hits too");
  add<PicSep>();
  auto* x = static_cast<PicPill*>(pill(Ic::Close, "", false, [this] { fS->setTool(ArrangeScreen::Tool::Pointer); }, "Leave the warp view (W)"));
  x->danger = true;
}

void WarpBar::paint(SkCanvas* c, const Ctx&) {
  const SkRect b = bounds().makeInset(0.5f, 0.5f);
  c->drawRoundRect(b.makeOffset(0, 3).makeOutset(1, 1), 17, 17, fillP(0x59000000));
  c->drawRoundRect(b, 16, 16, fillP(kBarBg));
  c->drawRoundRect(b, 16, 16, picStroke(kBarEdge, 1));
}

void WarpBar::sync() {
  song::Song* S = fS->song();
  std::string id;
  int a = -1, b = -1;
  if (S && fS->tool == ArrangeScreen::Tool::Warp) {
    if (!fS->warpClip.empty() && S->findClip(fS->warpClip, a, b) && !S->tracks[a].clips[b].midi) id = fS->warpClip;
    else if (fS->sel.size() == 1 && S->findClip(*fS->sel.begin(), a, b) && !S->tracks[a].clips[b].midi) id = *fS->sel.begin();
  }
  const int track = id.empty() ? -1 : a;
  const bool rows = id != fId || track != fTrack, other = id != fId;
  if (id != fId && !fId.empty()) fS->timeline()->invalidate();
  fId = id;
  fTrack = track;
  if (rows) { fS->updateRows(); fS->viewChanged(); fS->fHeaders->invalidate(); }  // the warp view's row grows / shrinks
  if (other && !id.empty()) {  // task WLP5e: what Reset goes back to
    int oa, ob;
    if (S->findClip(id, oa, ob)) { fOrg = S->tracks[oa].clips[ob].warp; fOrgOn = S->tracks[oa].clips[ob].warpOn; }
  }
  if (other) fS->warpSel = -1;
  if (other) fS->wzFollow(id);  // task WLP5c: the clip in view, its loop, and the view back on leave (the page's wzEnter/wzLeave)
  if (id.empty()) { if (!hidden()) setHidden(true); return; }
  S->findClip(id, a, b);
  const song::Clip& c = S->tracks[a].clips[b];
  const std::string m = c.warpMode == "smooth" ? "" : c.warpMode;
  fMode->setText(std::string("Mode: ") + (m == "beats" ? "Beats" : m == "pitch" ? "Re-Pitch" : m == "cx" ? "Complex" : "Smooth"));
  fMode->setEnabled(c.warpOn);
  fA->setOn(!c.warpOn);
  fB->setOn(c.warpOn);
  syncSnap();
  if (hidden()) setHidden(false);
  fS->timeline()->invalidate();
  place();
  if (fS->onInClip) fS->onInClip();
}

void WarpBar::setTools(double amount, double sensitivity) {
  fS->wzAmount = std::clamp(amount, 0.0, 1.0);
  fS->wzSens = std::clamp(sensitivity, 0.0, 1.0);
  fAmount->setValue((float)fS->wzAmount);
  fSens->setValue((float)fS->wzSens);
}

float WarpBar::barWidth() const { return picBarWidth(fPills, 3) + kAmountW + kSensW + 2 * kSlide + 4 * 4; }

void WarpBar::place() {
  if (fId.empty() || hidden()) return;
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || !S->findClip(fId, ti, ci)) return;
  const song::Clip& c = S->tracks[ti].clips[ci];
  const SkRect ar = fS->winRect(), tl = fS->timeline()->winRect();
  const ArrView& v = fS->view();
  const float x0 = tl.left() + float((c.start - v.x0) * v.ppb), x1 = tl.left() + float((c.start + c.len - v.x0) * v.ppb);
  const float y0 = tl.top() + fS->rowTop(ti) - v.y0, y1 = y0 + fS->rowHeight(ti);
  const float W = barWidth();
  // centred under the visible part of the clip, kept inside the timeline; above the clip when there is no room below
  const float cx = (std::max(x0, tl.left()) + std::min(x1, tl.right())) / 2;
  const float L = std::clamp(cx - W / 2, tl.left() + 4, std::max(tl.left() + 4, tl.right() - W - 4));
  float T = y1 + kGap;
  if (T + kBarH > tl.bottom() - 4) T = std::max(tl.top() + 4, y0 - kGap - kBarH);
  YGNodeStyleSetPosition(node(), YGEdgeLeft, L - ar.left());
  YGNodeStyleSetPosition(node(), YGEdgeTop, T - ar.top());
  width(W);
  relayout();
}

// ---- commands

bool WarpBar::findHits() {
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || fId.empty() || !S->findClip(fId, ti, ci)) return false;
  const song::Clip& c = S->tracks[ti].clips[ci];
  auto pk = S->peaks.find(c.buf);
  if (c.midi || pk == S->peaks.end() || pk->second.n() < 4) return false;
  const song::Peaks& P = pk->second;
  std::vector<song::WarpPt> w = c.warp;
  if (w.size() < 2) { song::Clip k = c; k.dur = P.frames / P.sr; w = S->plainWarp(k); }
  std::sort(w.begin(), w.end(), [](const song::WarpPt& a, const song::WarpPt& b) { return a.s < b.s; });
  const song::WarpPt first = w.front(), last = w.back();
  auto beatOf = [&](double s) {  // seconds in the recording -> beats through the current markers
    for (size_t i = 1; i < w.size(); ++i)
      if (s <= w[i].s) return w[i - 1].b + (w[i].b - w[i - 1].b) * (s - w[i - 1].s) / std::max(1e-9, w[i].s - w[i - 1].s);
    return last.b;
  };
  const double spb = P.frames / P.sr / P.n();  // seconds per peak bin
  std::vector<song::WarpPt> out{first};
  // 50% = the plain thresholds; more takes quieter and softer starts
  const double loud = std::min(0.9, 0.12 * std::pow(8, 1 - 2 * fS->wzSens)), rise = 1 + 1.2 * std::pow(4, 1 - 2 * fS->wzSens);
  double env = 0, lastS = -1;
  for (int i = 0; i < P.n(); ++i) {
    const double s = i * spb;
    const double a = std::max(std::abs((double)P.mm[2 * i]), std::abs((double)P.mm[2 * i + 1])) / 32767.0;
    if (a > loud && a > env * rise && s - lastS >= 0.09 && s > first.s + 0.02 && s < last.s - 0.02) { out.push_back({s, beatOf(s)}); lastS = s; }
    env = std::max(a, env * 0.85);
  }
  out.push_back(last);
  if (out.size() <= 2) return false;
  if (S->setWarp(fId, true, &out, false)) { fS->edited(); return true; }
  return false;
}

namespace {
const std::pair<const char*, const char*> kSnaps[] = {{"song", "Song grid (top bar snap)"}, {"1", "1/4"}, {"0.5", "1/8"}, {"0.25", "1/16"},
                                                       {"0.125", "1/32"}, {"t16", "1/16 triplets"}, {"hits", "Only hits on other tracks"},
                                                       {"free", "Free (no snap)"}};
}

void WarpBar::syncSnap() {
  std::string l = "Song grid";
  for (auto [v, n] : kSnaps)
    if (fS->wzSnap == v) { l = n; if (l == "Song grid (top bar snap)") l = "Song grid"; }
  fSnap->setText("Snap: " + l);
  fSnap->setOn(true);
}

void WarpBar::snapMenu() {
  std::vector<MenuItem> items;
  MenuItem h; h.label = "Snap while dragging a marker"; h.disabled = true; items.push_back(h);
  for (auto [v, n] : kSnaps) {
    MenuItem m; m.label = n; m.check = true; m.checked = fS->wzSnap == v;
    m.run = [this, v = std::string(v)] { fS->wzSnap = v; syncSnap(); place(); if (fS->onWarpPrefs) fS->onWarpPrefs(); };
    items.push_back(m);
  }
  items.push_back({"-"});
  MenuItem hi; hi.label = "Also snap to hits on other tracks"; hi.check = true; hi.checked = fS->wzSnapHits;
  hi.run = [this] { fS->wzSnapHits = !fS->wzSnapHits; if (fS->onWarpPrefs) fS->onWarpPrefs(); };
  items.push_back(hi);
  MenuItem n; n.label = "Hold Cmd or Alt while dragging: no snap"; n.disabled = true; items.push_back(n);
  SkRect r = fSnap->winRect();
  if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 4});
}

bool WarpBar::reset() {
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || fId.empty() || !S->findClip(fId, ti, ci)) return false;
  const song::Clip& c = S->tracks[ti].clips[ci];
  auto same = [](const std::vector<song::WarpPt>& a, const std::vector<song::WarpPt>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) if (std::fabs(a[i].s - b[i].s) > 1e-9 || std::fabs(a[i].b - b[i].b) > 1e-9) return false;
    return true;
  };
  if (same(c.warp, fOrg) && c.warpOn) return false;
  // the page: back to the warp it had (or the plain warp when it had none), and warp stays on in the view
  std::vector<song::WarpPt> w = fOrg;
  if (S->setWarp(fId, true, w.size() >= 2 ? &w : nullptr, false)) { fS->edited(); sync(); return true; }
  return false;
}

bool WarpBar::clearAll() {
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || fId.empty() || !S->findClip(fId, ti, ci)) return false;
  std::vector<song::WarpPt> w = S->tracks[ti].clips[ci].warp;
  if (w.size() <= 2) return false;
  std::sort(w.begin(), w.end(), [](const song::WarpPt& a, const song::WarpPt& b) { return a.s < b.s; });
  std::vector<song::WarpPt> out{w.front(), w.back()};
  if (S->setWarp(fId, true, &out, false)) { fS->edited(); return true; }
  return false;
}

bool WarpBar::quantize(double grid) {
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || fId.empty() || grid <= 0 || !S->findClip(fId, ti, ci)) return false;
  const song::Clip& c = S->tracks[ti].clips[ci];
  std::vector<song::WarpPt> w = c.warp;
  if (w.size() <= 2) return false;
  std::sort(w.begin(), w.end(), [](const song::WarpPt& a, const song::WarpPt& b) { return a.s < b.s; });
  const double og = c.start - c.off;  // song beat of the recording's start
  bool moved = false;
  for (size_t i = 1; i + 1 < w.size(); ++i) {
    double b = std::round((og + w[i].b) / grid) * grid - og;
    b = w[i].b + (b - w[i].b) * fS->wzAmount;
    b = std::clamp(b, w[i - 1].b + 1e-3, w[i + 1].b - 1e-3);  // markers never cross
    if (std::fabs(b - w[i].b) > 1e-9) { w[i].b = b; moved = true; }
  }
  if (moved && S->setWarp(fId, true, &w, false)) { fS->edited(); return true; }
  return false;
}

bool ArrangeScreen::deleteWarpMarker(const std::string& id, double s) {
  int ti, ci;
  if (!fSong || !fSong->findClip(id, ti, ci)) return false;
  std::vector<song::WarpPt> w = fSong->tracks[ti].clips[ci].warp;
  std::sort(w.begin(), w.end(), [](const song::WarpPt& a, const song::WarpPt& b) { return a.s < b.s; });
  for (size_t i = 1; i + 1 < w.size(); ++i) {
    if (std::fabs(w[i].s - s) > 1e-6) continue;
    w.erase(w.begin() + (long)i);
    warpSel = -1;
    if (!fSong->setWarp(id, true, &w, false)) return false;
    edited();
    return true;
  }
  return false;
}

}  // namespace fn::ui
