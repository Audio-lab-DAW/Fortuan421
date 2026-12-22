// Fortuan Native (task W1-E): the Mix check window, see mixcheck.h. One window for what used to be nine: Check my mix, Gain
// staging, Clashes, Mono loss, High-pass hints, Fit to headroom, Where it clipped, Frequency map, Kick and bass lab and
// Level journey. Every page reads the same measurements (mixstore.h). Their old commands open the page they are now.
#include "rest/mixcheck.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "ai/ai.h"
#include "arrange/arrange.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "frame/frame.h"
#include "include/core/SkBitmap.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkImage.h"
#include "include/core/SkPaint.h"
#include "include/core/SkPath.h"
#include "rest/analysis.h"
#include "rest/mixstore.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "samples/install.h"
#include "samples/views.h"

namespace fn::rest {

using fm::Value;
using ui::withAlpha;

namespace {
constexpr float kW = 640, kPageH = 392;
const char* kTabs[] = {"fix", "levels", "map", "kick", "clips"};

SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint lineP(SkColor c, float w = 1.5f) { SkPaint p = fillP(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }
double db20(double v) { return v > 1e-7 ? 20 * std::log10(v) : -140; }
std::string dbs(double v) { char b[24]; std::snprintf(b, sizeof b, "%.1f", v); return v <= -120 ? "-inf" : b; }
std::string fit(const Ctx& x, std::string s, float size, float w) {  // the text, shortened to w points
  const SkFont f = x.text.inter(400, size);
  auto W = [&](const std::string& t) { return f.measureText(t.data(), t.size(), SkTextEncoding::kUTF8); };
  if (W(s) <= w) return s;
  while (s.size() > 1 && W(s + "\xE2\x80\xA6") > w) { while (s.size() > 1 && (s.back() & 0xC0) == 0x80) s.pop_back(); s.pop_back(); }
  return s + "\xE2\x80\xA6";
}
std::string barOf(double beat) { char b[32]; std::snprintf(b, sizeof b, "bar %d.%d", (int)std::floor(beat / 4) + 1, (int)std::floor(std::fmod(beat, 4)) + 1); return b; }

std::vector<Clip0> clipped(AppCore& app) {
  std::vector<Clip0> out;
  if (!app.samples()) return out;
  for (auto& p : app.samples()->clipLog.places()) {
    auto it = std::find_if(out.begin(), out.end(), [&](const Clip0& c) { return c.track == p.track; });
    if (it == out.end()) { out.push_back({p.track, p.hits, p.firstBeat, p.peak}); continue; }
    it->hits += p.hits;
    if (p.peak > it->peak) { it->peak = p.peak; it->beat = p.firstBeat; }
  }
  return out;
}

// ---- one line of the list
class FindingRow : public ui::Box {
 public:
  FindingRow(AppCore& app, const Finding& f) : ui::Box(ui::Box::Panel, 6, true) {
    AppCore* ap = &app;
    row().alignItems(1).gap(10).padding(8, 10);
    View* l = add<View>();
    l->gap(2).grow().shrink(1);
    l->add<ui::Label>(f.title, 2, ui::Label::Ink, 600)->lines(2);
    if (!f.detail.empty()) l->add<ui::Label>(f.detail, 1, ui::Label::Lab)->lines(3);
    if (f.fix != Finding::None) l->add<ui::Label>("Fix: " + f.fixText, 1, ui::Label::Accent)->lines(2);
    if (f.beat >= 0 || (!f.tracks.empty() && !f.tracks[0].empty()))
      add<ui::Button>("Show me", [ap, f] { showFinding(*ap, f); })->tip = f.beat >= 0 ? "Go to " + barOf(f.beat) : "Select the track";
    if (f.fix != Finding::None) add<ui::Button>("Fix", [ap, f] { applyFix(*ap, f); })->tip = f.fixText + " (one undo step)";
  }
};

// ---- levels: every track's loudness and peak; the selected one's level after each device
class LevelsView : public View {
 public:
  LevelsView(AppCore& app, MixStore::Snap s, std::vector<TrackInfo> t) : fApp(app), fS(std::move(s)), fT(std::move(t)) {
    for (size_t i = 0; i < fT.size(); ++i) { const int k = fS->find(fT[i].id); if (k >= 0) fRows.push_back({(int)i, k}); }
    fRows.push_back({-1, fS->find("@master")});
    height(kHead + kRow * (float)fRows.size() + 8);
  }
  static constexpr float kRow = 22, kHead = 20, kName = 150, kNum = 110;
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width(), bw = w - kName - kNum;
    auto W = [&](double db) { return (float)std::clamp((db + 60) / 66, 0.0, 1.0) * bw; };
    drawText(c, x, "Track", 4, 13, 10, x.th.mut);
    drawText(c, x, "bar: loudness in the mix, tick: peak before the fader", kName, 13, 10, x.th.mut);
    drawText(c, x, "LUFS / dBFS", w - 4, 13, 10, x.th.mut, true);
    for (size_t r = 0; r < fRows.size(); ++r) {
      const auto [ti, k] = fRows[r];
      if (k < 0) continue;
      const auto& p = fS->per[k];
      const float y = kHead + r * kRow;
      if (ti >= 0 && ti == sel()) c->drawRoundRect(SkRect::MakeXYWH(0, y, w, kRow - 2), 4, 4, fillP(withAlpha(x.th.accent, 0.16f)));
      drawText(c, x, fit(x, ti >= 0 ? fT[ti].name : "Mix", 11, kName - 12), 4, y + 14, 11, ti < 0 ? x.th.ink : x.th.lab);
      const SkRect b = SkRect::MakeXYWH(kName, y + 5, bw, 10);
      c->drawRoundRect(b, 3, 3, fillP(x.th.display));
      if (p.silent) { drawText(c, x, "silent", w - 4, y + 14, 11, x.th.mut, true); continue; }
      c->drawRoundRect(SkRect::MakeXYWH(b.x(), b.y(), std::max(2.f, W(p.outLufs)), 10), 3, 3, fillP(withAlpha(x.th.accent, 0.8f)));
      c->drawRect(SkRect::MakeXYWH(b.x() + W(p.peakDb) - 1, b.y() - 2, 2, 14), fillP(p.peakDb > -0.1 ? x.th.warn : x.th.ink));
      drawText(c, x, dbs(p.outLufs) + " / " + dbs(p.peakDb), w - 4, y + 14, 11, x.th.mut, true);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down || e.button != 0) return false;
    const int r = (int)std::floor((p.y() - kHead) / kRow);
    if (r < 0 || r >= (int)fRows.size() || fRows[r].first < 0) return false;
    fApp.arrangement()->selectTrack(fRows[r].first);
    if (onPick) onPick();
    return true;
  }
  int sel() const { return fApp.arrangement()->selTrack; }
  std::function<void()> onPick;

 private:
  AppCore& fApp;
  MixStore::Snap fS;
  std::vector<TrackInfo> fT;
  std::vector<std::pair<int, int>> fRows;  // the song's track, the measurement's
};

class JourneyView : public View {
 public:
  JourneyView(const al::mm::Track& t, const TrackInfo& T) {
    for (size_t i = 0; i < t.slots.size(); ++i) {
      std::string n = i ? t.slots[i].type : "Into the devices";
      for (auto& d : T.devices) if (i && d.first == t.slots[i].id) n = d.second;
      if (i && t.slots[i].id.empty()) n = "Gain and Width";
      fR.push_back({n, db20(t.slots[i].peak), t.slots[i].power > 0 ? 10 * std::log10(t.slots[i].power) : -140});
    }
    height(kRow * (float)fR.size() + 4);
  }
  static constexpr float kRow = 22, kName = 150, kNum = 160;
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width(), bw = w - kName - kNum;
    auto W = [&](double db) { return (float)std::clamp((db + 60) / 66, 0.0, 1.0) * bw; };
    for (size_t i = 0; i < fR.size(); ++i) {
      const float y = i * kRow;
      drawText(c, x, fit(x, fR[i].name, 11, kName - 12), 4, y + 14, 11, x.th.lab);
      c->drawRoundRect(SkRect::MakeXYWH(kName, y + 5, bw, 10), 3, 3, fillP(x.th.display));
      c->drawRoundRect(SkRect::MakeXYWH(kName, y + 5, W(fR[i].rms), 10), 3, 3, fillP(withAlpha(x.th.accent, 0.55f)));
      c->drawRect(SkRect::MakeXYWH(kName + W(fR[i].peak) - 1, y + 3, 2, 14), fillP(fR[i].peak > -0.1 ? x.th.warn : x.th.ink));
      const double d = i ? fR[i].rms - fR[i - 1].rms : 0;
      char b[48];
      std::snprintf(b, sizeof b, i && std::fabs(d) < 60 ? "%s / %s  (%+.1f)" : "%s / %s", dbs(fR[i].rms).c_str(), dbs(fR[i].peak).c_str(), std::fabs(d) < 0.05 ? 0.0 : d);
      drawText(c, x, b, w - 4, y + 14, 11, std::fabs(d) >= 6 && i ? x.th.ink : x.th.mut, true);
    }
  }

 private:
  struct R { std::string name; double peak, rms; };
  std::vector<R> fR;
};

// ---- the frequency map: drawn once into a small picture, then only stretched
class MapView : public View {
 public:
  MapView(AppCore& app, MixStore::Snap s, std::vector<SkColor> cols) : fApp(app), fS(std::move(s)) {
    height(kPageH - 62);
    const int nt = fS->mapNt, nb = al::mm::kBandsN;
    if (!nt) return;
    SkBitmap bm;
    bm.allocN32Pixels(nt, nb);
    bm.eraseColor(SK_ColorTRANSPARENT);
    float top = -140;
    for (float v : fS->mapDb) top = std::max(top, v);
    for (int t = 0; t < nt; ++t)
      for (int b = 0; b < nb; ++b) {
        const size_t k = (size_t)t * nb + b;
        const int o = fS->mapOwn[k];
        if (o < 0) continue;
        const float al = std::clamp((fS->mapDb[k] - top + 54) / 54, 0.f, 1.f);
        if (al > 0.02f) *bm.getAddr32(t, nb - 1 - b) = SkPreMultiplyColor(withAlpha(o < (int)cols.size() ? cols[o] : SK_ColorWHITE, al));
      }
    bm.setImmutable();
    fImg = bm.asImage();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = bounds();
    c->drawRoundRect(r, 6, 6, fillP(x.th.display));
    if (fImg) c->drawImageRect(fImg, r.makeInset(1, 1), SkSamplingOptions());
    for (double hz : {50.0, 100.0, 250.0, 500.0, 1000.0, 2500.0, 5000.0, 10000.0}) {
      const float y = r.height() * (1 - (float)(std::log(hz / al::mm::kLoHz) / std::log(al::mm::kHiHz / al::mm::kLoHz)));
      c->drawLine(0, y, r.width(), y, lineP(withAlpha(x.th.ink, 0.12f), 1));
      drawText(c, x, hz >= 1000 ? (hz == 2500 ? "2.5k" : std::to_string((int)(hz / 1000)) + "k") : std::to_string((int)hz), 4, y - 2, 9, withAlpha(x.th.ink, 0.7f));
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {  // a click goes there, on the track heard most
    if (e.kind != PointerEvent::Down || e.button != 0 || !fS->mapNt) return false;
    const int nb = al::mm::kBandsN, t = std::clamp((int)(p.x() / bounds().width() * fS->mapNt), 0, fS->mapNt - 1),
              b = std::clamp((int)((1 - p.y() / bounds().height()) * nb), 0, nb - 1), o = fS->mapOwn[(size_t)t * nb + b];
    Finding f;
    f.tracks = {o >= 0 ? fS->r.tracks[o].id : std::string()};
    f.beat = fS->beatAt(t * fS->mapSec);
    showFinding(fApp, f);
    return true;
  }

 private:
  AppCore& fApp;
  MixStore::Snap fS;
  sk_sp<SkImage> fImg;
};

// ---- kick and bass: both low waves over one bar, where they sound together loudest
class LowWaves : public View {
 public:
  LowWaves(const al::mm::Track& a, const al::mm::Track& b, double sec, double len) : fRate(a.lowRate) {
    height(170);
    const size_t i0 = (size_t)std::max(0.0, sec * fRate), n = (size_t)(len * fRate);
    auto cut = [&](const al::mm::Track& t, std::vector<float>& o) { for (size_t i = i0; i < i0 + n; ++i) { o.push_back(i < t.low.size() ? t.low[i] / 16384.f : 0); fMax = std::max(fMax, std::fabs(o.back())); } };
    cut(a, fA);
    cut(b, fB);
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = bounds();
    c->drawRoundRect(r, 6, 6, fillP(x.th.display));
    auto wave = [&](const std::vector<float>& v, SkColor col) {
      if (v.empty()) return;
      const int px = (int)r.width() - 8;
      for (int i = 0; i < px; ++i) {
        const size_t s = v.size() * (size_t)i / (size_t)px, e = std::max(s + 1, v.size() * (size_t)(i + 1) / (size_t)px);
        float lo = 1e9f, hi = -1e9f;
        for (size_t k = s; k < std::min(e, v.size()); ++k) { lo = std::min(lo, v[k]); hi = std::max(hi, v[k]); }
        const float m = r.height() / 2, g = (m - 6) / fMax;
        c->drawRect(SkRect::MakeLTRB(4.f + i, m - hi * g - 0.5f, 5.f + i, m - lo * g + 0.5f), fillP(col));
      }
    };
    wave(fB, withAlpha(x.th.warn, 0.7f));
    wave(fA, withAlpha(x.th.accent, 0.75f));
  }

 private:
  double fRate;
  float fMax = 1e-4f;
  std::vector<float> fA, fB;
};

// ======================================================================= the window
class MixSheet : public Sheet {
 public:
  MixSheet(AppCore& app) : Sheet("Mix check", kW), fApp(app) {
    View* top = body->add<View>();
    top->row().alignItems(1).gap(6);
    static const char* names[] = {"To fix", "Levels", "Frequencies", "Kick and bass", "Where it clipped"};
    for (int i = 0; i < 5; ++i) {
      const std::string t = kTabs[i];
      fTab.push_back(top->add<ui::Button>(names[i], [this, t] { show(t, ""); }));
    }
    fPage = body->add<View>();
    fPage->height(kPageH).gap(6);
    fAgain = add<ui::Button>("Measure again", [this] { MixStore::of(fApp).want(); });
    fAgain->setHidden(true);
    MixStore& st = MixStore::of(app);
    fHad = st.latest();
    st.listen(this, [this] { changed(); }, true);
    if (!st.fresh()) st.want();
  }
  ~MixSheet() override { if (fApp.ui().root()) MixStore::of(fApp).forget(this); }
  std::string tab, kind;
  void show(const std::string& t, const std::string& k) { tab = t; kind = k; fill(); }
  void wake(double) override { fill(); }  // a chip was clicked: the page is made anew after the click, not inside it

 private:
  // something about the measurements changed: the page again when they are new, else only the line below
  void changed() {
    auto s = MixStore::of(fApp).latest();
    if (s != fHad) { fHad = s; fill(); return; }
    say();
  }
  void say() {
    MixStore& st = MixStore::of(fApp);
    std::string m = st.status();
    if (m.empty() && fHad) m = "Measured over " + fHad->what + ", every track after its devices.";
    if (!st.wanted() && fHad && !st.fresh()) m += ".";
    if (m != fSaid) { fSaid = m; note->setText(m); }
    const bool again = fHad && !st.fresh() && !st.wanted();
    if (again == fAgain->hidden()) fAgain->setHidden(!again);
  }
  void fill() {
    for (size_t i = 0; i < fTab.size(); ++i) fTab[i]->setOn(tab == kTabs[i]);
    fPage->clearChildren();
    if (tab == "clips") {
      if (fApp.samples()) smp::buildClipLog(fPage, fApp.samples()->clipLog, fApp.samples()->clipHost, nullptr);
    } else if (!songOf(fApp)) {
      wait("Open a song first.");
    } else if (!fHad) {
      wait("Listening to every track once. This runs quietly in the background and stops when you press Play.");
    } else if (tab == "levels") fillLevels();
    else if (tab == "map") fillMap();
    else if (tab == "kick") fillKick();
    else fillFix();
    say();
    fPage->relayout();
    invalidate();
  }
  void wait(const std::string& t) { fPage->add<ui::Label>(t, 2, ui::Label::Mut)->lines(3); }

  void fillFix() {
    const auto all = mixFindings(fApp);
    std::vector<std::pair<std::string, int>> kinds;
    for (auto& f : all) {
      auto it = std::find_if(kinds.begin(), kinds.end(), [&](auto& k) { return k.first == f.kind; });
      if (it == kinds.end()) kinds.push_back({f.kind, 1}); else ++it->second;
    }
    if (!kind.empty() && std::none_of(kinds.begin(), kinds.end(), [&](auto& k) { return k.first == kind; })) kinds.push_back({kind, 0});
    View* chips = fPage->add<View>();
    chips->row().wrap().gap(6);
    auto chip = [&](const std::string& k, const std::string& t) {
      ui::Button* b = chips->add<ui::Button>(t, [this, k] { kind = k; wakeAt(now()); });
      b->setOn(kind == k);
    };
    chip("", "All " + std::to_string(all.size()));
    for (auto& k : kinds) chip(k.first, std::string(kindName(k.first)) + " " + std::to_string(k.second));
    auto* sc = fPage->add<ui::ScrollView>();
    sc->grow().shrink(1);
    View* list = sc->content();
    list->gap(6);
    int n = 0;
    for (auto& f : all) if (kind.empty() || f.kind == kind) { list->add<FindingRow>(fApp, f); ++n; }
    if (!n) list->add<ui::Label>(kind.empty() ? "Nothing to fix: levels, low end and mono look fine." : "Nothing found here.", 2, ui::Label::Mut);
  }
  void fillLevels() {
    const auto infos = trackInfos(fApp);
    auto* sc = fPage->add<ui::ScrollView>();
    sc->grow(1.4f).shrink(1);
    auto* lv = sc->content()->add<LevelsView>(fApp, fHad, infos);
    View* below = fPage->add<View>();
    below->gap(4).grow(1).shrink(1);
    auto journey = [this, infos, below] {
      below->clearChildren();
      const int t = fApp.arrangement()->selTrack;
      const int k = t >= 0 && t < (int)infos.size() ? fHad->find(infos[t].id) : -1;
      if (k < 0) { below->add<ui::Label>("Click a track to follow its level through its devices.", 1, ui::Label::Mut); below->relayout(); return; }
      below->add<ui::Label>(infos[t].name + " through its devices (bar: RMS, tick: peak, and what each device adds)", 1, ui::Label::Lab, 600);
      auto* s2 = below->add<ui::ScrollView>();
      s2->grow().shrink(1);
      s2->content()->add<JourneyView>(fHad->r.tracks[k], infos[t]);
      below->relayout();
    };
    journey();
    lv->onPick = [lv, journey] { lv->invalidate(); journey(); };
  }
  void fillMap() {
    song::Song* S = songOf(fApp);
    std::vector<SkColor> cols(fHad->r.tracks.size(), SK_ColorWHITE);
    std::vector<std::pair<std::string, SkColor>> names;
    std::vector<int> cells(fHad->r.tracks.size(), 0);
    for (int16_t o : fHad->mapOwn) if (o >= 0) ++cells[o];
    for (auto& t : S->tracks) { const int k = fHad->find(t.id); if (k >= 0) { cols[k] = t.color; if (cells[k]) names.push_back({t.name, t.color}); } }
    fPage->add<MapView>(fApp, fHad, cols);
    View* leg = fPage->add<View>();
    leg->row().wrap().gap(10);
    for (size_t i = 0; i < names.size() && i < 14; ++i) leg->add<ui::Label>("\xE2\x96\xA0 " + names[i].first, 1, ui::Label::Custom)->setColor(names[i].second);
    if (names.size() > 14) leg->add<ui::Label>("and " + std::to_string(names.size() - 14) + " more", 1, ui::Label::Mut);
  }
  void fillKick() {
    const auto infos = trackInfos(fApp);
    const int k = kickOf(infos), b = bassOf(infos);
    if (k < 0 || b < 0) return wait("Name the tracks Kick and Bass (or Sub, 808) so this page finds them.");
    const int ki = fHad->find(infos[k].id), bi = fHad->find(infos[b].id);
    if (ki < 0 || bi < 0 || fHad->per[ki].silent || fHad->per[bi].silent) return wait(infos[k].name + " or " + infos[b].name + " is silent here.");
    const al::mm::Track &K = fHad->r.tracks[ki], &B = fHad->r.tracks[bi];
    const double kh = lowPitch(K, 30, 120), bh = lowPitch(B, 30, 200);
    auto line = [&](const std::string& n, double hz) {
      double c = 0;
      const std::string note_ = noteName(hz, &c);
      char s[160];
      std::snprintf(s, sizeof s, "%s: %.1f Hz = %s (%+.0f cents)", n.c_str(), hz, note_.c_str(), c);
      fPage->add<ui::Label>(hz > 0 ? s : n + ": no clear low pitch", 2, ui::Label::Ink, 600);
    };
    line(infos[k].name, kh);
    line(infos[b].name, bh);
    fPage->add<ui::Label>(kickBassVerdict(kh, bh, nullptr), 2, ui::Label::Lab)->lines(3);
    double at = 0;
    const double share = together(fHad->per[ki], fHad->per[bi], &at);
    // do they help or cancel each other where both sound?
    double ka = 0, ba = 0, sum = 0;
    const float tk = fHad->per[ki].envMax * 0.25f, tb = fHad->per[bi].envMax * 0.25f;
    const size_t n = (size_t)std::max(1.0, K.lowRate * 0.025);
    for (size_t i = 0; i < std::min(K.low.size(), B.low.size()); ++i) {
      const size_t e = i / n;
      if (e >= fHad->per[ki].env.size() || e >= fHad->per[bi].env.size() || fHad->per[ki].env[e] < tk || fHad->per[bi].env[e] < tb) continue;
      const double x = K.low[i] / 16384.0, y = B.low[i] / 16384.0;
      ka += x * x;
      ba += y * y;
      sum += (x + y) * (x + y);
    }
    const double d = ka + ba > 1e-9 ? 10 * std::log10(std::max(sum, 1e-12) / (ka + ba)) : 0;
    char s[220];
    std::snprintf(s, sizeof s, "They sound together %.0f %% of the time%s.", 100 * share,
                  share < 0.1 ? "" : d < -1 ? ", and there they cancel each other: try the phase switch on one of them" : d > 1 ? ", and there they add up" : "");
    fPage->add<ui::Label>(s, 2, ui::Label::Lab)->lines(3);
    const double bar = 240 / fHad->bpm;
    fPage->add<LowWaves>(K, B, std::floor(at / bar) * bar, bar);
    View* leg = fPage->add<View>();
    leg->row().alignItems(1).gap(10);
    leg->add<ui::Label>("\xE2\x96\xA0 " + infos[k].name, 1, ui::Label::Accent);
    leg->add<ui::Label>("\xE2\x96\xA0 " + infos[b].name + " (below 200 Hz, " + barOf(std::floor(fHad->beatAt(at) / 4) * 4) + ")", 1, ui::Label::Custom)->setColor(fApp.ui().theme().warn);
    leg->add<View>()->grow();
    Finding f;
    f.tracks = {infos[k].id};
    f.beat = std::floor(fHad->beatAt(at) / 4) * 4;
    AppCore* ap = &fApp;
    leg->add<ui::Button>("Show me", [ap, f] { showFinding(*ap, f); });
  }

  AppCore& fApp;
  std::vector<ui::Button*> fTab;
  View* fPage = nullptr;
  ui::Button* fAgain = nullptr;
  MixStore::Snap fHad;
  std::string fSaid;
};
}  // namespace

std::vector<Finding> mixFindings(AppCore& app) {
  auto s = MixStore::of(app).latest();
  return s && songOf(app) ? findAll(*s, trackInfos(app), clipped(app)) : std::vector<Finding>();
}

void showFinding(AppCore& app, const Finding& f) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!A || !S) return;
  const int t = f.tracks.empty() ? -1 : S->trackIndex(f.tracks[0]);
  if (t >= 0) { A->selectTrack(t); app.showDevices(true); }
  if (f.beat >= 0) A->locate(std::floor(f.beat));
  A->viewChanged();
}

namespace {
// the track's devices with one more Pro EQ at the end, with this one band
Value withBand(song::Song& S, int t, const dev::Band& b) {
  Value F = S.trackValue(t).get("fx");
  std::vector<Value> xs;
  for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
  const dev::DeviceDef* d = dev::Catalog::get().fx("eq");
  if (!d) return Value();
  dev::DeviceState st = dev::DeviceState::fresh(*d, "mx" + std::to_string(S.history().seq()) + "-" + std::to_string(t));
  st.bands = {b};
  xs.push_back(dev::fxValue(Value(), st));
  return fm::makeArr(std::move(xs));
}
}  // namespace

bool applyFix(AppCore& app, const Finding& f) {
  song::Song* S = songOf(app);
  if (!S || f.fix == Finding::None || f.tracks.empty()) return false;
  const size_t before = S->history().undoSteps().size();
  const int t = S->trackIndex(f.tracks[0]);
  if (t < 0) return false;
  const std::string name = S->tracks[t].name;
  const double g = std::pow(10, f.amount / 20);
  switch (f.fix) {
    case Finding::Fit:
      for (auto& id : f.tracks) { const int i = S->trackIndex(id); if (i >= 0) S->setTrackNum(i, "vol", S->tracks[i].vol / g); }
      break;
    case Finding::TrimDown: {
      const Value v = S->trackValue(t).get("trim");
      const double vol = S->tracks[t].vol;
      S->setMixValue(t, "trim", Value::num(std::round(((v.isNum() ? v.num() : 0) - f.amount) * 100) / 100));
      S->setTrackNum(t, "vol", std::min(1.25, vol * g));
      break;
    }
    case Finding::Width: S->setMixValue(t, "width", Value::num(f.amount)); break;
    case Finding::LowCut: { dev::Band b; b.t = "highpass"; b.f = f.hz; b.q = .7; S->setTrackDevices(t, "fx", withBand(*S, t, b), false); break; }
    case Finding::Dip: { dev::Band b; b.t = "peaking"; b.f = f.hz; b.q = 1.4; b.g = -f.amount; S->setTrackDevices(t, "fx", withBand(*S, t, b), false); break; }
    default: return false;
  }
  if (S->history().undoSteps().size() <= before) return false;
  S->squashSince(before, "Mix check: " + (f.fix == Finding::Fit ? std::string("fit to headroom") : name));
  app.arrangement()->edited(true);
  app.ui().notify(f.fixText, 1);
  MixStore::of(app).want();
  return true;
}

void openMixCheck(AppCore& app, const std::string& tab, const std::string& kind) {
  if (!songOf(app) && tab != "clips") return needSong(app);
  auto* s = static_cast<MixSheet*>(findSheet("mixCheck"));
  if (!s) s = static_cast<MixSheet*>(openSheet(app, "mixCheck", std::make_unique<MixSheet>(app)));
  s->show(tab, kind);
}

std::string mixAnswer(AppCore& app, const std::string& kind) {
  if (!songOf(app)) return "No song is open: open one and ask again.";
  MixStore& st = MixStore::of(app);
  auto s = st.latest();
  if (!s || !st.fresh()) {
    openMixCheck(app, "fix", kind);
    return "I am measuring every track after its effects now. The Mix check window lists what I find, with Show me and Fix; ask again when it is done and I go through it with you.";
  }
  const auto tr = trackInfos(app);
  const int m = s->find("@master");
  std::string out = "Measured every track over " + s->what + ", after its effects.";
  if (m >= 0) out += " Mix: peak " + dbs(s->per[m].outPeakDb) + " dBFS, " + dbs(s->per[m].outLufs) + " LUFS.";
  out += "\n";
  int n = 0;
  for (auto& f : mixFindings(app)) {
    if (!kind.empty() && f.kind != kind) continue;
    if (++n > 12) continue;
    out += "\xE2\x80\xA2 " + f.title + ". " + f.detail + (f.fix != Finding::None ? " Fix: " + f.fixText + "." : "") + (f.beat >= 0 ? " (" + barOf(f.beat) + ")" : "") + "\n";
  }
  if (n > 12) out += "and " + std::to_string(n - 12) + " more in the Mix check window.\n";
  if (!n) out += kind.empty() ? "Nothing to fix: levels, low end and mono look fine.\n" : "Nothing found for this check.\n";
  if (app.ai()) app.ai()->lastMixReport = mixReport(*s, tr);
  return out;
}

// every entry the checks had before stays where it was, under its own name, and opens its page (Ilja, 22 Dec 2026)
void installMix(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  C("ni.mixCheck", "Check my mix (levels, clashes, mono, high-pass)", "View", "check my mix analyse loudness lufs levels", [ap] { openMixCheck(*ap); });
  C("ni.gainStaging", "Gain staging check (tracks too hot or too quiet, the master's headroom)", "View", "gain level headroom hot", [ap] { openMixCheck(*ap, "fix", "hot"); });
  C("ni.clashes", "Show clashes between tracks", "View", "masking clash frequency", [ap] { openMixCheck(*ap, "fix", "clash"); });
  C("ni.monoLoss", "Mono loss map (what each track loses in mono)", "View", "mono phase width", [ap] { openMixCheck(*ap, "fix", "mono"); });
  C("ni.hpHints", "High-pass hints (tracks with low end they do not need)", "View", "high pass low cut rumble", [ap] { openMixCheck(*ap, "fix", "highpass"); });
  C("mix.mfit", "Fit to headroom (the song's loudest moments and the tracks that make them)", "Mix", "headroom loudest peak fit limiter", [ap] { openMixCheck(*ap, "fix", "headroom"); });
  C("ni.levelJourney", "Level journey of the selected track (level after each device)", "View", "gain staging level device chain journey", [ap] { openMixCheck(*ap, "levels"); });
  C("ni.freqMap", "Frequency map of the whole song", "View", "frequency map masking spectrum tracks", [ap] { openMixCheck(*ap, "map"); });
  C("ni.kickBass", "Kick and bass lab (is the kick in tune with the bass?)", "View", "kick bass tune pitch low end lab", [ap] { openMixCheck(*ap, "kick"); });
  if (app.samples()) app.samples()->onOpenClips = [ap] { openMixCheck(*ap, "clips"); };
  if (app.ai()) app.ai()->mixAnswer = [ap](const std::string& kind) { return mixAnswer(*ap, kind); };
}

}  // namespace fn::rest
