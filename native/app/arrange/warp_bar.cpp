// Fortuan Native (task WLP stream 5): the warp view's round bar under the clip (see warp_bar.h).
#include "core/ui/win_tab.h"
#include "arrange/warp_bar.h"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "arrange/arrange.h"
#include "pianoroll/pic_look.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {
constexpr float kBarH = 30, kGap = 5, kSlide = 46, kAmountW = 46, kSensW = 60, kHitsW = 158, kHitsTight = 84;
constexpr std::pair<double, const char*> kGrids[] = {{0, "Off"}, {1, "1/4"}, {0.5, "1/8"}, {0.25, "1/16"}, {0.125, "1/32"},
                                                     {2 / 3.0, "1/4 triplets"}, {1 / 3.0, "1/8 triplets"}, {1 / 6.0, "1/16 triplets"}};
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
             {"pitch", "Re-Pitch", "speed and pitch together, like tape"}, {"cx", "Complex", "whole mixes"},
             {"ton", "Tones", "one voice or instrument, note by note"}, {"tex", "Texture", "noise, crowds, soundscapes"}}) {
      MenuItem o; o.label = std::string(l) + "  ·  " + t; o.check = true; o.checked = now == m; o.run = mode(m);
      items.push_back(o);
    }
    SkRect r = fMode->winRect();
    if (window()) openMenu(*window(), items, {r.left(), r.bottom() + 4});
  };
  fLink = pill(Ic::None, "Linked: 2", true, [this] { linkMenu(); },
               "These clips warp together: a marker moved in one moves at the same moment in all of them. Cmd-click a clip right above or below adds it or takes it out");
  fLink->setHidden(true);
  add<PicSep>();
  fSnap = pill(Ic::None, "Snap: Song grid", true, [this] { snapMenu(); }, "Snap while dragging a marker (hold Cmd or Alt: no snap)");
  fQ = pill(Ic::None, "Quantize: Off", true, [this] { quantizeMenu(); }, "Quantize: the markers sit on this grid, as far as Amount says. Off puts them back");
  fHits = pill(Ic::None, "Find Hit Markers", false, [this] { hitsPress(); },
               "A marker on every loud start. Sensitivity sets how many; press again to take them away. Markers you moved stay");
  fClear = pill(Ic::None, "Clear all", false, [this] { clearAll(); }, "Clear all: remove every marker between the clip's first and last");
  auto ab = [this](bool warped) {
    return [this, warped] {
      song::Song* S = fS->song();
      int a, b;
      if (S && !fId.empty() && S->findClip(fId, a, b) && S->tracks[a].clips[b].warpOn != warped && S->setWarp(fId, warped, nullptr, false)) fS->edited();
    };
  };
  fA = pill(Ic::None, "A", false, ab(false), "A: hear the clip as it was recorded");
  fB = pill(Ic::None, "B", false, ab(true), "B: hear the clip warped");
  pill(Ic::None, "A\xE2\x86\x92" "B", false, [this] { if (copyAB() && window()) window()->notify("B is a copy of A now, the clip as it was recorded: no markers moved. Cmd+Z brings them back.", 0); },
       "Copy A into B: B starts again from the clip as it was recorded (undo with Cmd+Z)");
  pill(Ic::None, "Reset", false, [this] { if (!reset() && window()) window()->notify("Nothing to reset: the clip is as it was when you opened the warp view.", 0); },
       "Put the clip back to how it was when you opened the warp view (undo with Cmd+Z)");
  add<PicSep>();
  auto slide = [this](const char* name, float w, double v, const char* tip, void (WarpBar::*set)(double, bool)) {
    add<Label>(name, 1, Label::Mut)->width(w);
    Slider* s = add<Slider>(kSlide);
    s->tip = tip;
    s->defaultValue = (float)v;
    s->setValue((float)v);
    s->number = true;
    s->format = [](float x) { return std::to_string((int)std::lround(x * 100)) + "%"; };
    s->onChange = [this, s, set](float x) { (this->*set)(x, s->dragging()); };
    s->onDone = [this] { settled(); };
    return s;
  };
  fAmount = slide("Amount", kAmountW, fS->wzAmount, "How far Quantize pulls the markers to the grid (100% = onto it). The markers follow while you slide", &WarpBar::setAmount);
  fSens = slide("Sensitivity", kSensW, fS->wzSens, "Higher finds quieter hits too. The hit markers follow while you slide", &WarpBar::setSensitivity);
  add<PicSep>();
  auto* x = static_cast<PicPill*>(pill(Ic::Close, "", false, [this] { fS->setTool(ArrangeScreen::Tool::Pointer); }, "Leave the warp view (Shift+W)"));
  x->danger = true;
}

bool WarpBar::tick(double) { place(); return false; }

void WarpBar::paint(SkCanvas* c, const Ctx&) {
  if (fS->timeline()->winRect().width() != fFitW) animate();  // the window got another width: back into view with the next frame
  paintPicBar(c, bounds());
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
  std::vector<std::string> ids;
  std::vector<int> tracks;
  if (!id.empty())
    for (const std::string& k : S->warpGroup(id))
      if (int ka, kb; S->findClip(k, ka, kb) && (k == id || !S->tracks[ka].hidden)) { ids.push_back(k); tracks.push_back(ka); }
  const bool set = ids != fIds, other = id != fId, rows = other || set || tracks != fTracks;
  if (id != fId && !fId.empty()) fS->timeline()->invalidate();
  fId = id;
  fTrack = track;
  fIds = std::move(ids);
  fTracks = std::move(tracks);
  if (rows) { fS->updateRows(); fS->viewChanged(); fS->fHeaders->invalidate(); }  // the warp view's row grows / shrinks
  if (set) {  // task WLP5e: what Reset goes back to
    std::erase_if(fOrg, [&](const auto& o) { return !has(o.first); });
    keep(fIds);
  }
  if (set) fS->warpPicks.clear();
  if (set || id.empty()) fS->wzFollow(id);  // task WLP5c: the clip in view, its loop, and the view back on leave (the page's wzEnter/wzLeave)
  if (id.empty()) { if (!hidden()) setHidden(true); if (fPill && !fPill->hidden()) fPill->setHidden(true); return; }
  S->findClip(id, a, b);
  const song::Clip& c = S->tracks[a].clips[b];
  fMode->setEnabled(c.warpOn);
  fA->setOn(!c.warpOn);
  fB->setOn(c.warpOn);
  if (other) {  // the sliders show this clip's settings
    fGridSnap = false;
    if (c.warpGrid > 0) fS->wzAmount = c.warpAmount;
    if (c.warpSens >= 0 && count()) fS->wzSens = c.warpSens;
  }
  fit();
  if (hidden()) setHidden(false);
  if (fPill && fPill->hidden()) fPill->setHidden(false);
  fS->timeline()->invalidate();
  place();
  if (fS->onInClip) fS->onInClip();
}

// the texts of the pills; in a narrow window the short ones, so every button stays in view
void WarpBar::fit() {
  fFitW = fS->timeline()->winRect().width();
  for (bool tight : {false, true}) {
    fTight = tight;
    const float w = tight ? kHitsTight : kHitsW;  // the hits' text grows while the slider beside it moves: its width stays
    if (fHits->minW != w) { fHits->minW = w; YGNodeStyleSetMinWidth(fHits->node(), w); }
    syncSnap();
    syncTools();
    if (barWidth() <= fFitW - 8) break;
  }
}

// what Mode, Quantize, Find Hit Markers and the sliders show
void WarpBar::syncTools() {
  song::Song* S = fS->song();
  int a, b;
  if (!S || !S->findClip(fId, a, b)) return;
  const song::Clip& c = S->tracks[a].clips[b];
  const std::string m = c.warpMode == "smooth" ? "" : c.warpMode;
  fMode->setText(std::string(fTight ? "" : "Mode: ") + (m == "beats" ? "Beats" : m == "pitch" ? "Re-Pitch" : m == "cx" ? "Complex" : m == "ton" ? "Tones" : m == "tex" ? "Texture" : "Smooth"));
  if (!fAmount->dragging()) fAmount->setValue((float)fS->wzAmount);
  if (!fSens->dragging()) fSens->setValue((float)fS->wzSens);
  std::string q = "Off";
  for (auto [v, l] : kGrids) if (std::fabs(c.warpGrid - v) < 1e-9 && v > 0) q = l;
  if (c.groove) q = "Groove";
  if (const size_t t = q.find(" triplets"); fTight && t != std::string::npos) q = q.substr(0, t) + " T";
  fClear->setText(fTight ? "Clear" : "Clear all");
  fQ->setText((fTight ? "Q: " : "Quantize: ") + q);
  fQ->setOn(c.warpGrid > 0);
  const int n = count();
  const bool sliding = fSens->dragging();
  char t[64];
  std::snprintf(t, sizeof t, fTight ? "Hits %d%% · %d" : "Hit markers · %d%% · %d", (int)std::lround(fS->wzSens * 100), n);
  fHits->setText(n || sliding ? t : fTight ? "Find Hits" : "Find Hit Markers");
  fHits->setOn(sliding);
  fLink->setHidden(fIds.size() < 2);
  fLink->setText((fTight ? "× " : "Linked: ") + std::to_string(fIds.size()));
}

int WarpBar::count() const {
  song::Song* S = fS->song();
  int a, b;
  if (!S || fId.empty() || !S->findClip(fId, a, b)) return 0;
  const auto& w = S->tracks[a].clips[b].warp;
  return (int)std::count_if(w.begin(), w.end(), [](const song::WarpPt& q) { return q.hit; });
}

void WarpBar::keep(const std::vector<std::string>& ids) {
  for (const std::string& k : ids) if (!fOrg.count(k)) fOrg[k] = fS->song()->clipValue(k).get("warp");
}

void WarpBar::settled() {
  if (song::Song* S = fS->song(); S && !fId.empty()) { S->endGesture(); fS->edited(); }
}

void WarpBar::setAmount(double v, bool live) {
  fS->wzAmount = std::clamp(v, 0.0, 1.0);
  if (fS->onWarpPrefs) fS->onWarpPrefs();
  song::Song* S = fS->song();
  int a, b;
  if (!S || fId.empty() || !S->findClip(fId, a, b)) return;
  const song::Clip& k = S->tracks[a].clips[b];
  const double g = k.warpGrid;
  if (k.groove) {  // the groove, further or less far
    song::GrooveSet s = k.grooveSet;
    s.timing = fS->wzAmount;
    s.off = false;
    const auto G = k.groove;
    if (!S->setGroove({fId}, G.get(), s, live)) return;
    if (live) { fS->liveEdited(); syncTools(); }
    else fS->edited();
    return;
  }
  if (g <= 0 || !S->setWarpQuantize(fId, g, fS->wzAmount, live)) return;
  if (live) { fS->liveEdited(); syncTools(); }
  else fS->edited();
}

void WarpBar::setSensitivity(double v, bool live) {
  fS->wzSens = std::clamp(v, 0.0, 1.0);
  if (fS->onWarpPrefs) fS->onWarpPrefs();
  song::Song* S = fS->song();
  if (!S || fId.empty()) return;
  if (S->setWarpHits(fId, hits(), fS->wzSens, false, live) < 0) { syncTools(); return; }
  if (live) { fS->liveEdited(); syncTools(); }
  else fS->edited();
}

double WarpBar::grid() const {
  song::Song* S = fS->song();
  int a, b;
  if (!S || fId.empty() || !S->findClip(fId, a, b)) return 0;
  if (const double q = S->tracks[a].clips[b].warpGrid; q > 0 && !fGridSnap) return q;
  return fS->wzSnapStep();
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
  int top = ti, low = ti;  // under all the clips that warp together
  for (int t : fTracks) { top = std::min(top, t); low = std::max(low, t); }
  const float y0 = tl.top() + fS->rowTop(top) - v.y0, y1 = tl.top() + fS->rowTop(low) - v.y0 + fS->rowHeight(low);
  if (tl.width() != fFitW) fit();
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
  if (fPill) {  // over the clip's top right corner; inside it when there is no room above
    const float w = fPill->fullWidth(), R = std::clamp(x1, tl.left() + w + 6, tl.right()) - 2;
    float pt = y0 - WinTab::kH - 2;
    if (pt < tl.top() + 2) pt = y0 + 2;
    YGNodeStyleSetPosition(fPill->node(), YGEdgeLeft, R - w - ar.left());
    YGNodeStyleSetPosition(fPill->node(), YGEdgeTop, pt - ar.top());
    fPill->width(w);
    fPill->relayout();
  }
}

void WarpBar::setPill(WinTab* p) {
  fPill = p;
  p->plain();
  p->shut->tip = "Leave the warp view (Shift+W)";
  p->setHidden(true);
}

// ---- commands

// the loud starts of a recording, in seconds. 50% = the plain thresholds; more takes quieter and softer starts
void loudStarts(const song::Peaks& P, double sens, double shift, std::vector<double>& out) {
  if (P.n() < 4 || P.sr <= 0) return;
  const double spb = P.frames / P.sr / P.n();  // seconds per peak bin
  const double loud = std::min(0.9, 0.12 * std::pow(8, 1 - 2 * sens)), rise = 1 + 1.2 * std::pow(4, 1 - 2 * sens);
  double env = 0, last = -1;
  for (int i = 0; i < P.n(); ++i) {
    const double s = i * spb;
    const double a = std::max(std::abs((double)P.mm[2 * i]), std::abs((double)P.mm[2 * i + 1])) / 32767.0;
    if (a > loud && a > env * rise && s - last >= 0.09) { out.push_back(s + shift); last = s; }
    env = std::max(a, env * 0.85);
  }
}

std::vector<double> WarpBar::hits() const {
  song::Song* S = fS->song();
  std::vector<double> all, out;
  int a, b;
  if (!S || !S->findClip(fId, a, b)) return out;
  const song::Clip& L = S->tracks[a].clips[b];
  std::vector<const song::Clip*> from;
  for (const std::string& id : fIds) if (S->findClip(id, a, b)) from.push_back(&S->tracks[a].clips[b]);
  for (const song::Clip* k : from) if (k->wgRef) { from = {k}; break; }  // the reference: only its hits
  for (const song::Clip* k : from)
    if (auto pk = S->peaks.find(k->buf); pk != S->peaks.end()) loudStarts(pk->second, fS->wzSens, S->warpShift(*k, L), all);
  std::sort(all.begin(), all.end());
  for (double s : all) if (out.empty() || s - out.back() >= 0.09) out.push_back(s);
  return out;
}

bool WarpBar::findHits() {
  song::Song* S = fS->song();
  if (!S || fId.empty()) return false;
  const std::vector<double> h = hits();
  if (h.empty() || S->setWarpHits(fId, h, fS->wzSens, true, false) < 0) return false;
  fS->edited();
  return count() > 0;
}

void WarpBar::hitsPress() {
  song::Song* S = fS->song();
  if (!S || fId.empty()) return;
  if (count()) {  // they are on: off again
    if (S->setWarpHits(fId, {}, fS->wzSens, false, false) >= 0) fS->edited();
  } else if (!findHits() && window()) window()->notify("No clear hits found in this clip. A higher Sensitivity finds quieter ones", 1);
}

namespace {
const std::pair<const char*, const char*> kSnaps[] = {{"song", "Song grid (the Grid button)"}, {"1", "1/4"}, {"0.5", "1/8"}, {"0.25", "1/16"},
                                                       {"0.125", "1/32"}, {"t4", "1/4 triplets"}, {"t8", "1/8 triplets"}, {"t16", "1/16 triplets"}, {"hits", "Only hits on other tracks"},
                                                       {"free", "Free (no snap)"}};
}

void WarpBar::syncSnap() {
  std::string l = "Song grid";
  for (auto [v, n] : kSnaps)
    if (fS->wzSnap == v) { l = n; if (l == "Song grid (the Grid button)") l = "Song grid"; }
  if (const size_t t = l.find(" triplets"); fTight && t != std::string::npos) l = l.substr(0, t) + " T";
  fSnap->setText((fTight ? "Snap " : "Snap: ") + (fTight && l == "Song grid" ? "song" : fTight && l.rfind("Only", 0) == 0 ? "hits" : fTight && l.rfind("Free", 0) == 0 ? "off" : l));
  fSnap->setOn(true);
}

void WarpBar::snapMenu() {
  std::vector<MenuItem> items;
  MenuItem h; h.label = "Snap while dragging a marker"; h.disabled = true; items.push_back(h);
  for (auto [v, n] : kSnaps) {
    MenuItem m; m.label = n; m.check = true; m.checked = fS->wzSnap == v;
    m.run = [this, v = std::string(v)] { fS->wzSnap = v; fGridSnap = true; fit(); place(); fS->timeline()->invalidate(); if (fS->onWarpPrefs) fS->onWarpPrefs(); };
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
  // the page: back to the warp each clip had (or the plain warp when it had none), and warp stays on in the view
  std::vector<std::pair<std::string, fm::Value>> back;
  for (const std::string& id : fIds) {
    if (!S->findClip(id, ti, ci)) continue;
    fm::Value w = fOrg[id];
    if (!w.isObj()) w = fm::emptyObj();
    w = fm::objWith(w, fm::key("on"), fm::Value::boolean(true));
    if (w.get("pts").size() < 2) w = fm::objWith(w, fm::key("pts"), song::Song::warpPtsValue(S->plainWarp(S->tracks[ti].clips[ci])));
    if (!w.get("mode").isStr()) w = fm::objWith(w, fm::key("mode"), fm::Value::str("beats"));
    back.push_back({id, w});
  }
  if (!S->setWarpValues(back, "Reset warp")) return false;
  fS->edited();
  return true;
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

bool WarpBar::copyAB() {
  song::Song* S = fS->song();
  int a, b;
  if (!S || fId.empty() || !S->findClip(fId, a, b)) return false;
  fm::Value w = S->clipValue(fId).get("warp");
  if (!w.isObj()) w = fm::emptyObj();
  w = fm::objWith(w, fm::key("on"), fm::Value::boolean(true));
  w = fm::objWith(w, fm::key("pts"), song::Song::warpPtsValue(S->plainWarp(S->tracks[a].clips[b])));
  for (const char* k : {"qg", "qa", "gr", "hs"}) if (w.find(k)) w = fm::objWithout(w, fm::key(k));  // nothing pulls at it either
  if (!S->editClip(fId, "Copy A to B", [&](fm::Value& v) { v = fm::objWith(v, fm::key("warp"), w); return true; }, false)) return false;
  fS->warpPicks.clear();
  fS->edited();
  return true;
}

bool WarpBar::quantize(double grid) {
  song::Song* S = fS->song();
  int ti, ci;
  if (!S || fId.empty() || !S->findClip(fId, ti, ci)) return false;
  fGridSnap = false;
  const bool find = grid > 0 && S->tracks[ti].clips[ci].warp.size() <= 2;  // nothing to pull yet: the hits first, one undo step
  if (!S->setWarpQuantize(fId, grid, fS->wzAmount, find)) return false;
  if (find) {
    S->setWarpHits(fId, hits(), fS->wzSens, true, true);
    S->endGesture();
  }
  fS->edited();
  return true;
}

void WarpBar::quantizeMenu() {
  song::Song* S = fS->song();
  int a, b;
  if (!S || !window() || !S->findClip(fId, a, b)) return;
  const double now = S->tracks[a].clips[b].groove ? -1 : S->tracks[a].clips[b].warpGrid;
  std::vector<MenuItem> items;
  for (auto [g, l] : kGrids) {
    MenuItem m; m.label = l; m.check = true; m.checked = std::fabs(now - g) < 1e-9;
    m.run = [this, g = g] { quantize(g); };
    items.push_back(m);
    if (g == 0 || g == 0.125) items.push_back({"-"});
  }
  if (fS->onGroove) {
    MenuItem m; m.label = "Groove…"; m.check = true; m.checked = now < 0;
    m.run = [this] { fS->onGroove(); };
    items.push_back(m);
  }
  MenuItem h; h.label = "Off puts the markers back where they were"; h.disabled = true;
  items.push_back({"-"});
  items.push_back(h);
  const SkRect r = fQ->winRect();
  openMenu(*window(), items, {r.left(), r.bottom() + 4});
}

void WarpBar::linkMenu() {
  song::Song* S = fS->song();
  if (!S || !window()) return;
  std::vector<MenuItem> items;
  MenuItem h; h.label = "Warped together: a marker moves in all of them"; h.disabled = true; items.push_back(h);
  MenuItem h2; h2.label = "Take the hits from:"; h2.disabled = true; items.push_back(h2);
  bool ref = false;
  std::vector<MenuItem> each;
  std::string star;
  for (const std::string& id : fIds) {
    int a, b;
    if (!S->findClip(id, a, b)) continue;
    const bool r = S->tracks[a].clips[b].wgRef;
    if (r) { ref = true; star = id; }
    MenuItem m; m.label = S->tracks[a].name + "  ·  only this one"; m.check = true; m.checked = r;
    m.run = [this, id, r] { if (!r && fS->song()->starWarp(id)) fS->edited(); };
    each.push_back(m);
  }
  MenuItem all; all.label = "All of them"; all.check = true; all.checked = !ref;
  all.run = [this, star] { if (!star.empty() && fS->song()->starWarp(star)) fS->edited(); };
  items.push_back(all);
  for (MenuItem& m : each) items.push_back(m);
  items.push_back({"-"});
  MenuItem u; u.label = "Unlink this clip";
  u.run = [this] { if (fS->song()->unlinkWarps({fId})) fS->edited(); };
  items.push_back(u);
  MenuItem ua; ua.label = "Unlink all";
  ua.run = [this] { if (fS->song()->unlinkWarps(fIds)) fS->edited(); };
  items.push_back(ua);
  const SkRect r = fLink->winRect();
  openMenu(*window(), items, {r.left(), r.bottom() + 4});
}

// ---- the picked markers

bool ArrangeScreen::warpPicked(const song::Clip& c, double s) const {
  for (double q : warpPicks) if (std::fabs(q + c.wgO - s) < 1e-6) return true;
  return false;
}

void ArrangeScreen::pickWarp(const song::Clip& c, double s, bool toggle) {
  const bool inner = c.warp.size() > 2 && s > c.warp.front().s && s < c.warp.back().s;
  const bool was = warpPicked(c, s);
  if (!toggle) warpPicks.clear();
  if (inner && toggle && was) std::erase_if(warpPicks, [&](double q) { return std::fabs(q + c.wgO - s) < 1e-6; });
  else if (inner) warpPicks.push_back(s - c.wgO);
  fTimeline->invalidate();
}

void ArrangeScreen::pickWarpBetween(const song::Clip& c, double b0, double b1, const std::vector<double>& with) {
  std::vector<double> p = with;
  const double og = c.start - c.off;
  for (size_t i = 1; i + 1 < c.warp.size(); ++i) {
    const double b = og + c.warp[i].b, s = c.warp[i].s - c.wgO;
    if (b >= b0 && b <= b1 && std::none_of(p.begin(), p.end(), [&](double q) { return std::fabs(q - s) < 1e-6; })) p.push_back(s);
  }
  if (p == warpPicks) return;
  warpPicks = std::move(p);
  fTimeline->invalidate();
}

bool ArrangeScreen::deletePickedWarp() {
  int ti, ci;
  if (!fSong || !fWarpBar || warpPicks.empty() || !fSong->findClip(fWarpBar->clipId(), ti, ci)) return false;
  const song::Clip& c = fSong->tracks[ti].clips[ci];
  std::vector<song::WarpPt> w;
  for (size_t i = 0; i < c.warp.size(); ++i)
    if (i == 0 || i + 1 == c.warp.size() || !warpPicked(c, c.warp[i].s)) w.push_back(c.warp[i]);
  if (w.size() == c.warp.size()) return false;
  warpPicks.clear();
  if (!fSong->setWarp(fWarpBar->clipId(), true, &w, false)) return false;
  edited();
  return true;
}

bool ArrangeScreen::deleteWarpMarker(const std::string& id, double s) {
  int ti, ci;
  if (!fSong || !fSong->findClip(id, ti, ci)) return false;
  std::vector<song::WarpPt> w = fSong->tracks[ti].clips[ci].warp;
  std::sort(w.begin(), w.end(), [](const song::WarpPt& a, const song::WarpPt& b) { return a.s < b.s; });
  for (size_t i = 1; i + 1 < w.size(); ++i) {
    if (std::fabs(w[i].s - s) > 1e-6) continue;
    w.erase(w.begin() + (long)i);
    warpPicks.clear();
    if (!fSong->setWarp(id, true, &w, false)) return false;
    edited();
    return true;
  }
  return false;
}

}  // namespace fn::ui
