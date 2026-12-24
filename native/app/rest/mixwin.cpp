// Fortuan Native (task W1-E): the mix windows, see mixwin.h. All of them read the store of measurements (mixstore.h); the sums
// are in mixcalc.cpp. A window draws only when its numbers change; nothing here runs while the song plays but the map's line.
#include "rest/mixwin.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>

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
#include "pianoroll/note_ops.h"
#include "rest/analysis.h"
#include "rest/mixcalc.h"
#include "rest/mixcheck.h"
#include "rest/mixstore.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "samples/install.h"
#include "core/safe_text.h"

namespace fn::rest {

using al::mm::kBandsN;
using fm::Value;
using ui::withAlpha;

namespace {
constexpr SkColor kGood = 0xff3ecf8e, kWarn = 0xffffb547, kBad = 0xffff6b6b, kBlue = 0xff8fb7ff;

SkPaint fillP(SkColor c) { SkPaint p; p.setColor(c); p.setAntiAlias(true); return p; }
SkPaint lineP(SkColor c, float w = 1) { SkPaint p = fillP(c); p.setStyle(SkPaint::kStroke_Style); p.setStrokeWidth(w); return p; }
std::string fmt(const char* f, double v) { char b[64]; std::snprintf(b, sizeof b, f, v); return b; }
std::string db1(double v) { return v <= -139 ? "silent" : fmt("%.1f dB", std::fabs(v) < .05 ? 0 : v); }
std::string sdb(double v) { return std::fabs(v) < .05 ? "0.0 dB" : fmt("%+.1f dB", v); }
song::SigMap barsOf(AppCore& app) { const song::Song* S = songOf(app); return S ? S->sigs : song::SigMap(); }
std::string bars(const song::SigMap& g, double a, double b) { return "bars " + g.bar(a) + " to " + g.bar(std::max(a, b - 1e-4)); }
std::string fitText(const Ctx& x, std::string s, float size, float w) {
  const SkFont f = x.text.inter(400, size);
  auto W = [&](const std::string& t) { return utf8::width(f, t); };
  if (W(s) <= w) return s;
  while (s.size() > 1 && W(s + "…") > w) { while (s.size() > 1 && (s.back() & 0xC0) == 0x80) s.pop_back(); s.pop_back(); }
  return s + "…";
}
float textW(const Ctx& x, const std::string& s, float size) { return utf8::width(x.text.inter(400, size), s); }
bool isBus(const song::Track& t) { return t.bus || t.group; }
bool plays(const song::Track& t, double a, double b) {
  if (isBus(t) || t.mute) return false;
  for (auto& c : t.clips) if (!c.mute && c.start < b && c.start + c.len > a) return true;
  return false;
}
void select(AppCore& app, const std::string& id) { if (song::Song* S = songOf(app)) if (const int t = S->trackIndex(id); t >= 0) app.arrangement()->selectTrack(t); }
SkColor heardColor(const song::Track& t) { return t.color; }

// a line that can be clicked
class Row : public ui::Box {
 public:
  Row(std::function<void()> f) : ui::Box(ui::Box::Panel, 6, false), fF(std::move(f)) { row().alignItems(1).gap(8).padding(5, 8); }
  bool pointer(const PointerEvent& e, SkPoint) override { if (e.kind != PointerEvent::Down || e.button != 0) return false; fF(); return true; }
  void paint(SkCanvas* c, const Ctx& x) override { ui::Box::paint(c, x); if (hovered()) c->drawRoundRect(bounds(), ui::ctlCorner(6), ui::ctlCorner(6), fillP(withAlpha(x.th.ink, .05f))); }

 private:
  std::function<void()> fF;
};
ui::Label* nameTag(View* v, const std::string& name, SkColor col, float w) {
  View* b = v->add<View>();
  b->row().alignItems(1).gap(5).width(w);
  b->add<ui::Label>("■", 1, ui::Label::Custom)->setColor(col);
  auto* l = b->add<ui::Label>(name, 1, ui::Label::Ink, 600);
  l->lines(1).shrink(1);
  return l;
}
// a button that opens a list under itself
ui::Button* choice(View* v, const std::string& text, std::function<std::vector<ui::MenuItem>()> items) {
  auto* b = v->add<ui::Button>(text + " ▾");
  b->onClick = [b, items] { const SkRect r = b->winRect(); ui::openMenu(*b->window(), items(), {r.left(), r.bottom() + 2}); };
  return b;
}
ui::MenuItem item(const std::string& label, bool on, std::function<void()> run) { ui::MenuItem m; m.label = label; m.check = true; m.checked = on; m.run = std::move(run); return m; }

// ======================================================================= what the windows share
class MixWin : public Sheet {
 public:
  MixWin(AppCore& app, const std::string& title, float w, MixStore::Scope sc) : Sheet(title, w), fApp(app), fScope(sc) {}
  ~MixWin() override { if (fApp.ui().root()) store().forget(this); }
  virtual void begin() {   // after the window is open
    follow();
    fill();
  }
  virtual void placed() { store().look(); }  // another track, or the playhead moved
  void hoverChanged() override { store().look(); }
  void wake(double) override { fill(); }     // made anew after the click, not inside it
  void refill() { wakeAt(now()); }

 protected:
  MixStore& store() const { return MixStore::of(fApp, fScope); }
  void follow() {
    MixStore& st = store();
    fHad = st.latest();
    st.listen(this, [this] { changed(); }, true);
    if (!st.fresh()) st.want();
  }
  void setScope(MixStore::Scope s) { store().forget(this); fScope = s; follow(); refill(); }
  void changed() {
    auto s = store().latest();
    if (s != fHad) { fHad = s; refill(); return; }
    say();
  }
  // the top line: what a window adds, "Measure again", and what is going on
  View* topRow() {
    View* t = body->add<View>();
    t->row().alignItems(1).gap(8);
    return t;
  }
  void againAndStatus(View* t) {
    t->add<ui::Button>("Measure again", [this] { store().again(); })->tip = "Measure this again now";
    fState = t->add<ui::Label>("", 1, ui::Label::Mut);
    fState->lines(2).shrink(1);
  }
  virtual void say() {
    if (!fState) return;
    std::string m = store().status();
    if (m.empty() && fHad) m = found() + bars(fHad->sigs, fHad->from, fHad->to) + " (" + fHad->what + ")";
    if (fState->text() != m) fState->setText(m);
  }
  virtual std::string found() { return ""; }
  virtual void build() = 0;
  void fill() {
    body->clearChildren();
    fState = nullptr;
    if (!songOf(fApp)) body->add<ui::Label>("Open a song first.", 2, ui::Label::Mut);
    else build();
    say();
    body->relayout();
    invalidate();
  }
  View* list(float h) { auto* sc = body->add<ui::ScrollView>(); sc->height(h); sc->content()->gap(4); return sc->content(); }
  void quiet(View* v, const std::string& t) { v->add<ui::Label>(t, 2, ui::Label::Mut)->lines(4); }
  std::vector<int> sounding() const {   // indices into the measurements: the song's tracks that play there
    std::vector<int> out;
    for (auto& t : songOf(fApp)->tracks) if (plays(t, fHad->from, fHad->to)) if (const int k = fHad->find(t.id); k >= 0 && !fHad->per[k].silent) out.push_back(k);
    return out;
  }
  const song::Track& track(int k) const { song::Song* S = songOf(fApp); return S->tracks[std::max(0, S->trackIndex(fHad->r.tracks[k].id))]; }
  AppCore& fApp;
  MixStore::Scope fScope;
  MixStore::Snap fHad;
  ui::Label* fState = nullptr;
};
template <class W>
W* openWin(AppCore& app, const char* id) {
  if (!songOf(app)) { needSong(app); return nullptr; }
  if (Sheet* s = findSheet(id)) return static_cast<W*>(s);
  W* w = static_cast<W*>(openSheet(app, id, std::make_unique<W>(app)));
  w->begin();
  return w;
}
}  // namespace
std::vector<Step> stepsOf(AppCore& app, const al::mm::Track& m, const song::Track& t) {
  std::vector<SlotInfo> d;
  const auto& cat = dev::Catalog::get();
  for (auto& f : t.fx) { const auto* D = cat.fx(f.type); d.push_back({f.id, D ? D->name : f.type, f.on}); }
  std::string into = "Master", src = "clips";
  song::Song* S = songOf(app);
  const int g = S->trackIndex(t.out.empty() ? t.grp : t.out);
  if (g >= 0) into = S->tracks[g].name;
  const Value I = S->trackValue(S->trackIndex(t.id)).get("inst");
  if (I.isObj()) { const auto* D = cat.inst(std::string(I.get("preset").str())); src = "instrument" + (D ? " (" + D->name + ")" : std::string()); }
  return journey(m, src, d, into);
}
namespace {

// ======================================================================= Gain staging
class GainWin : public MixWin {
 public:
  explicit GainWin(AppCore& app) : MixWin(app, "Gain staging", 540, MixStore::Bars) {
    note->setText("Each track on its own, measured in the background: peaks after its clips or instrument, after each device and after its fader. Hot means over -1 dBFS before the fader; quiet means under -30 dBFS into a compressor, drive or limiter, or under -40 dBFS after the fader.");
  }
  std::string found() override { return (fN ? std::to_string(fN) + " to look at, " : "nothing to fix, "); }
  void build() override {
    View* t = topRow();
    t->add<ui::Label>("Levels into each device and out of each fader", 1, ui::Label::Lab);
    againAndStatus(t);
    if (!fHad) return quiet(body, "Listening to the tracks…");
    View* l = list(280);
    struct R { int track; GainNote n; };
    std::vector<R> rows;
    const auto ks = sounding();
    for (int k : ks) for (auto& n : gainNotes(track(k).name, stepsOf(fApp, fHad->r.tracks[k], track(k)))) rows.push_back({k, n});
    const int m = fHad->find("@master");
    const double pk = m >= 0 ? fHad->per[m].outPeakDb : -140;
    std::string lim;
    for (auto& f : songOf(fApp)->masterFx) if (f.on && (f.type.find("limit") != std::string::npos || f.type.find("clip") != std::string::npos || f.type.find("maxim") != std::string::npos)) { const auto* D = dev::Catalog::get().fx(f.type); lim = D ? D->name : f.type; }
    if (pk > -1 && lim.empty()) rows.push_back({-1, {GainNote::Master, "peaks at " + fmt("%+.1f dBFS", pk) + (pk >= 0 ? ": it clips" : ": under 1 dB of headroom"), "Lower the loudest tracks, or all faders a little, so it peaks around -6 dBFS while you mix.", pk}});
    std::stable_sort(rows.begin(), rows.end(), [](const R& a, const R& b) { return a.n.kind != b.n.kind ? a.n.kind < b.n.kind : a.n.peak > b.n.peak; });
    fN = (int)rows.size();
    if (ks.empty()) quiet(l, "No track plays in this range. Move the playhead or set a loop over a part that plays.");
    else if (rows.empty()) l->add<ui::Label>("Nothing to fix: every track enters its devices under -1 dBFS and comes out of its fader at a usable level.", 2, ui::Label::Custom)->setColor(kGood);
    AppCore* ap = &fApp;
    for (auto& r : rows) {
      const std::string id = r.track >= 0 ? track(r.track).id : "";
      Row* w = l->add<Row>([ap, id] { if (!id.empty()) select(*ap, id); });
      w->tip = r.n.tip;
      nameTag(w, r.track >= 0 ? track(r.track).name : "Master", r.track >= 0 ? heardColor(track(r.track)) : 0xffececf1, 120);
      auto* x = w->add<ui::Label>(r.n.text, 1, ui::Label::Custom);
      x->setColor(r.n.kind <= GainNote::Hot ? kBad : kWarn);
      x->lines(2).grow().shrink(1);
      if (!id.empty()) w->add<ui::Button>("Journey", [ap, id] { select(*ap, id); openJourney(*ap, id); })->tip = "Select it and see the level after each of its devices";
    }
    body->add<ui::Label>("Master: peaks at " + (pk <= -139 ? std::string("silence") : fmt("%+.1f dBFS", pk) + (pk < 0 ? ", " + db1(-pk) + " of headroom" : ", no headroom")) + (lim.empty() ? "" : " (after its " + lim + ")"), 2, ui::Label::Ink);
  }

 private:
  int fN = 0;
};

// ======================================================================= Mono loss
SkColor lossColor(float L) {
  static const struct { float db; int c[3]; } st[] = {{0, {76, 201, 240}}, {3, {139, 139, 151}}, {6, {255, 181, 71}}, {12, {255, 107, 107}}};
  L = std::clamp(L, 0.f, 12.f);
  int i = 1;
  while (i < 3 && L > st[i].db) ++i;
  const float f = (L - st[i - 1].db) / (st[i].db - st[i - 1].db);
  auto m = [&](int q) { return (U8CPU)std::lround(st[i - 1].c[q] + (st[i].c[q] - st[i - 1].c[q]) * f); };
  return SkColorSetRGB(m(0), m(1), m(2));
}
constexpr float kMonoL = 134, kMonoR = 214, kMonoRow = 20, kMonoHead = 16;
class MonoGrid : public View {
 public:
  struct R { std::string id, name; SkColor col; MonoRow m; };
  MonoGrid(AppCore& app, std::vector<R> r, std::vector<Cancel> c, std::vector<int> ks) : fApp(app), fR(std::move(r)), fC(std::move(c)), fK(std::move(ks)) { height(kMonoHead + kMonoRow * (float)fR.size() + 4); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width(), bw = w - kMonoL - kMonoR;
    auto X = [&](double hz) { return kMonoL + bw * (float)(std::log(hz / al::mm::kLoHz) / std::log(al::mm::kHiHz / al::mm::kLoHz)); };
    drawText(c, x, "Track", 18, 11, 9, x.th.mut);
    for (double f : {50.0, 200.0, 1000.0, 5000.0}) drawText(c, x, f >= 1000 ? fmt("%.0fk", f / 1000) : fmt("%.0f", f), X(f) - 6, 11, 9, x.th.mut);
    drawText(c, x, "Mono", w - kMonoR + 52, 11, 9, x.th.mut, true);
    drawText(c, x, "Where", w - kMonoR + 62, 11, 9, x.th.mut);
    for (size_t i = 0; i < fR.size(); ++i) {
      const auto& r = fR[i];
      const float y = kMonoHead + (float)i * kMonoRow;
      c->drawRect(SkRect::MakeXYWH(18, y + 5, 7, 7), fillP(r.col));
      drawText(c, x, fitText(x, r.name, 11, kMonoL - 36), 29, y + 13, 11, x.th.lab);
      c->drawRect(SkRect::MakeXYWH(kMonoL, y + 2, bw, kMonoRow - 5), fillP(x.th.display));
      for (int b = 0; b < kBandsN; ++b)
        if (r.m.weight[b] > .01f) c->drawRect(SkRect::MakeLTRB(X(al::mm::bandHz(b)), y + 2, X(al::mm::bandHz(b + 1)) + .5f, y + kMonoRow - 3), fillP(withAlpha(lossColor(r.m.loss[b]), r.m.weight[b] * .95f)));
      drawText(c, x, sdb(-r.m.total), w - kMonoR + 52, y + 13, 10, r.m.total >= 6 ? kBad : r.m.total >= 3.5 ? kWarn : x.th.lab, true);
      const bool bad = r.m.worst >= 3.5;
      drawText(c, x, bad ? sdb(-r.m.worst) + " at " + hzText(r.m.lo) + " to " + hzText(r.m.hi) : r.m.total >= 2 ? "wide, nothing cancels" : "holds up in mono", w - kMonoR + 62, y + 13, 10,
               bad ? (r.m.worst >= 6 ? kBad : kWarn) : r.m.total >= 2 ? x.th.mut : kGood);
    }
    // the lines between tracks that cancel each other
    auto rowOf = [&](int k) { for (size_t i = 0; i < fK.size(); ++i) if (fK[i] == k) return (float)i; return -1.f; };
    int lane = 0;
    for (auto& q : fC) {
      const float a = rowOf(q.a), b = rowOf(q.b);
      if (a < 0 || b < 0 || lane > 3) continue;
      const float lx = 3 + 4 * (float)lane++;
      c->drawLine(lx, kMonoHead + (std::min(a, b) + .45f) * kMonoRow, lx, kMonoHead + (std::max(a, b) + .45f) * kMonoRow, lineP(q.mono <= -6 ? kBad : kWarn, 2));
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int r = (int)std::floor((p.y() - kMonoHead) / kMonoRow);
    if (e.kind != PointerEvent::Down || e.button != 0 || r < 0 || r >= (int)fR.size()) return false;
    select(fApp, fR[r].id);
    return true;
  }

 private:
  AppCore& fApp;
  std::vector<R> fR;
  std::vector<Cancel> fC;
  std::vector<int> fK;
};
class MonoWin : public MixWin {
 public:
  explicit MonoWin(AppCore& app) : MixWin(app, "Mono loss", 640, MixStore::Bars) { note->setText("What each track loses when left and right are added up, as phones and many clubs do. Brighter means more of the track lies there."); }
  void build() override {
    View* t = topRow();
    AppCore* ap = &fApp;
    ui::Button* hear = t->add<ui::Button>("Hear in mono", [ap] { auto& p = ap->frame().prefs; p.set("audio.monoCheck", frame::Json(!p.flag("audio.monoCheck"))); if (Sheet* s = findSheet("niMono")) static_cast<MonoWin*>(s)->refill(); });
    hear->tip = "Listen to the master in mono (the Mono switch)";
    hear->setOn(fApp.frame().prefs.flag("audio.monoCheck"));
    ui::Button* whole = t->add<ui::Button>("Whole song", [this] { setScope(fScope == MixStore::Bars ? MixStore::Whole : MixStore::Bars); });
    whole->setOn(fScope == MixStore::Whole);
    whole->tip = "Measure the whole song, not only the loop or the 8 bars around the playhead";
    againAndStatus(t);
    View* key = body->add<View>();
    key->row().gap(12);
    for (auto& [db, n] : std::vector<std::pair<float, const char*>>{{0, "■ holds"}, {3, "■ -3 dB, one side only"}, {6, "■ -6 dB"}, {12, "■ -12 dB, cancels"}}) key->add<ui::Label>(n, 1, ui::Label::Custom)->setColor(lossColor(db));
    if (!fHad) return quiet(body, "Listening to the tracks…");
    const auto ks = sounding();
    View* l = list(270);
    if (ks.empty()) return quiet(l, "No track plays in this range.");
    if (fOf != fHad) { fOf = fHad; fPairs = cancels(fHad->r, ks); fPairsRead = !fHad->r.tracks.empty() && !fHad->r.tracks[0].wave.empty(); }
    std::vector<MonoGrid::R> rows;
    for (int k : ks) rows.push_back({track(k).id, track(k).name, heardColor(track(k)), monoRow(fHad->r.tracks[k])});
    l->add<MonoGrid>(fApp, std::move(rows), fPairs, ks);
    if (!fPairsRead) { body->add<ui::Label>("Which tracks cancel each other is checked over up to 16 bars: turn Whole song off, or set a loop.", 1, ui::Label::Mut)->lines(2); return; }
    const int n = std::min<int>(8, (int)ks.size());
    if (fPairs.empty()) { body->add<ui::Label>("No tracks cancel each other in mono (" + std::to_string(n) + " loudest tracks compared).", 1, ui::Label::Lab); return; }
    body->add<ui::Label>("Tracks that cancel each other in mono:", 1, ui::Label::Lab, 600);
    for (size_t i = 0; i < fPairs.size() && i < 4; ++i) {
      const Cancel& q = fPairs[i];
      const std::string a = track(q.a).id;
      Row* r = body->add<Row>([ap, a] { select(*ap, a); });
      r->tip = "Often one of them has its polarity flipped, or is a copy a few milliseconds late. Click to select " + track(q.a).name;
      r->add<ui::Label>(track(q.a).name + " and " + track(q.b).name + " cancel at " + hzText(q.lo) + " to " + hzText(q.hi) + ": " + (q.mono <= -30 ? "they cancel out" : sdb(q.mono) + " together") + " in mono" +
                            (q.stereo <= -3 ? ", in stereo too (" + sdb(q.stereo) + ")" : ", fine in stereo"), 1, ui::Label::Custom)->setColor(q.mono <= -6 ? kBad : kWarn);
    }
  }

 private:
  MixStore::Snap fOf;
  std::vector<Cancel> fPairs;
  bool fPairsRead = false;
};

// ======================================================================= High-pass hints
class HpWin : public MixWin {
 public:
  explicit HpWin(AppCore& app) : MixWin(app, "High-pass hints", 560, MixStore::Whole) { note->setText("Tracks with notes: nothing under 0.6 times their lowest note is needed. Other tracks: nothing under 150 Hz. Kicks, basses and drum kits are left alone. Listen before and after: some sounds need their low end."); }
  std::string found() override { return fN ? std::to_string(fN) + (fN > 1 ? " hints, " : " hint, ") : "all clean, "; }
  void build() override {
    View* t = topRow();
    t->add<ui::Label>("Suggestions: click to cut, Undo takes it back", 1, ui::Label::Lab);
    againAndStatus(t);
    if (!fHad) return quiet(body, "Listening to the whole song. This runs in the background and stops when you press Play.");
    struct H { int k; double cut, share; std::string why; };
    std::vector<H> hs;
    std::string skipped;
    auto skip = [&](const song::Track& t, const std::string& why) { skipped += (skipped.empty() ? "Not checked: " : ", ") + t.name + " (" + why + ")"; };
    song::Song* S = songOf(fApp);
    for (int k : sounding()) {
      const song::Track& T = track(k);
      const Value I = S->trackValue(S->trackIndex(T.id)).get("inst");
      const std::string pr(I.isObj() ? std::string(I.get("preset").str()) : ""), n = lower(T.name);
      const bool drum = pr == "drums" || n.find("drum") != std::string::npos;
      if (pr == "kick" || n.find("kick") != std::string::npos) { skip(T, "a kick"); continue; }
      if (drum) { skip(T, "a drum kit, it may hold the kick"); continue; }
      if (n.find("sub") != std::string::npos || n.find("808") != std::string::npos) { skip(T, "a sub"); continue; }
      if (n.find("bass") != std::string::npos) { skip(T, "a bass"); continue; }
      int low = 999;
      for (auto& c : T.clips) if (!c.mute) for (auto& q : c.notes) low = std::min(low, (int)q.p);
      double hz = 150;
      std::string why = "a usual line for a sound that is not a kick or a bass";
      if (low < 999) {
        hz = std::min(300.0, .6 * hzOf(low));
        why = "below its lowest note (" + noteText(low) + ", " + hzText(hzOf(low)) + ")";
        if (hz < 40) { skip(T, "its notes reach the lowest octave"); continue; }
      }
      const double cut = hz < 100 ? std::max(5.0, std::round(hz / 5) * 5) : std::round(hz / 10) * 10, share = shareBelow(fHad->r.tracks[k], cut);
      if (share < .01) continue;
      if (low == 999 && share > .2) { skip(T, "much of its sound is low: probably needed"); continue; }
      hs.push_back({k, cut, share, why});
    }
    std::sort(hs.begin(), hs.end(), [](const H& a, const H& b) { return a.share > b.share; });
    fN = (int)hs.size();
    View* l = list(260);
    if (hs.empty()) quiet(l, "No track has level under a line it does not need. Nothing to cut.");
    AppCore* ap = &fApp;
    for (auto& h : hs) {
      const std::string id = track(h.k).id;
      Row* r = l->add<Row>([ap, id] { select(*ap, id); });
      nameTag(r, track(h.k).name, heardColor(track(h.k)), 120);
      r->add<ui::Label>((h.share >= .095 ? fmt("%.0f %%", h.share * 100) : fmt("%.1f %%", h.share * 100)) + " under " + hzText(h.cut) + ", " + h.why, 1, ui::Label::Lab)->lines(2).grow().shrink(1);
      const double cut = h.cut;
      r->add<ui::Button>("Cut under " + hzText(cut), [ap, id, cut] { lowCut(*ap, id, cut); })->tip = "A gentle high-pass on this track's Pro EQ. One undo step";
    }
    if (!skipped.empty()) body->add<ui::Label>(skipped + ".", 1, ui::Label::Mut)->lines(3);
  }

 private:
  static std::string lower(std::string s) { for (auto& c : s) c = (char)std::tolower((unsigned char)c); return s; }
  int fN = 0;
};

// ======================================================================= Level journey
class JourneyRows : public View {
 public:
  JourneyRows(std::vector<Step> s, SkColor col) : fS(std::move(s)), fCol(col) { height(kHead + kRow * (float)fS.size() + 2); }
  static constexpr float kRow = 22, kHead = 16, kName = 150, kR = 190;
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width(), bw = w - kName - kR;
    auto X = [&](double db) { return kName + (float)std::clamp((db + 60) / 66, 0.0, 1.0) * bw; };
    drawText(c, x, "Step", 4, 11, 9, x.th.mut);
    for (int v = -60; v <= 0; v += 12) { drawText(c, x, std::to_string(v), X(v) - 7, 11, 9, x.th.mut); c->drawRect(SkRect::MakeXYWH(X(v), kHead, 1, kRow * (float)fS.size()), fillP(withAlpha(x.th.ink, .07f))); }
    const float c1 = w - 128, c2 = w - 70, c3 = w - 4;
    drawText(c, x, "Level", c1, 11, 9, x.th.mut, true);
    drawText(c, x, "Peak", c2, 11, 9, x.th.mut, true);
    drawText(c, x, "Change", c3, 11, 9, x.th.mut, true);
    for (size_t i = 0; i < fS.size(); ++i) {
      const Step& s = fS[i];
      const bool off = s.kind == Step::Off;
      const float y = kHead + (float)i * kRow, ty = y + 15;
      std::string n = s.name;
      if (i == 0) n[0] = (char)std::toupper((unsigned char)n[0]);
      drawText(c, x, fitText(x, n, 11, kName - 12), 4, ty, 11, off ? x.th.dis : x.th.lab);
      if (off) { drawText(c, x, "off", kName + 4, ty, 10, x.th.dis); continue; }
      c->drawRoundRect(SkRect::MakeLTRB(kName, y + 6, X(s.rms), y + 16), ui::markCorner(2), ui::markCorner(2), fillP(withAlpha(fCol, s.kind == Step::Dest ? .45f : .85f)));
      if (s.peak > -139) c->drawRect(SkRect::MakeXYWH(X(s.peak) - 1, y + 4, 2, 14), fillP(s.peak > -1 && s.kind != Step::Dest ? kBad : x.th.ink));
      drawText(c, x, db1(s.rms), c1, ty, 10, x.th.lab, true);
      drawText(c, x, db1(s.peak), c2, ty, 10, s.peak > 0 ? kBad : x.th.lab, true);
      if (i && s.kind != Step::Dest) drawText(c, x, (s.rise ? "▲ " : s.drop ? "▼ " : "") + sdb(s.delta), c3, ty, 10, s.rise ? kWarn : s.drop ? kBlue : x.th.mut, true);
    }
  }

 private:
  std::vector<Step> fS;
  SkColor fCol;
};
class JourneyWin : public MixWin {
 public:
  explicit JourneyWin(AppCore& app) : MixWin(app, "Level journey", 560, MixStore::Bars) { note->setText("Measured on this track alone: its clips, devices, fader and pan. ▲ is the biggest rise, ▼ the biggest drop."); }
  void show(const std::string& id) { fFollow = id.empty(); fTrack = id; refill(); }
  void placed() override {
    MixWin::placed();
    if (fFollow && selected() != fTrack) refill();
  }
  void build() override {
    if (fFollow || fTrack.empty() || songOf(fApp)->trackIndex(fTrack) < 0) fTrack = selected();
    song::Song* S = songOf(fApp);
    const int t = S->trackIndex(fTrack);
    View* top = topRow();
    if (t >= 0) nameTag(top, S->tracks[t].name, S->tracks[t].color, 110);
    ui::Button* f = top->add<ui::Button>("Follow the selection", [this] { fFollow = !fFollow; refill(); });
    f->setOn(fFollow);
    f->tip = "Pick another track and the journey shows that one";
    againAndStatus(top);
    if (t < 0) return quiet(body, "Select a track to see its level journey.");
    if (isBus(S->tracks[t])) return quiet(body, std::string(S->tracks[t].group ? "A group" : "A return") + " gets its sound from other tracks: select one of them.");
    if (S->tracks[t].clips.empty()) return quiet(body, "This track has no clips to measure.");
    if (!fHad) return quiet(body, "Listening to the track…");
    const int k = fHad->find(fTrack);
    if (k < 0) return quiet(body, "Not measured yet.");
    const auto st = stepsOf(fApp, fHad->r.tracks[k], S->tracks[t]);
    auto* sc = body->add<ui::ScrollView>();
    sc->height(std::min(330.f, JourneyRows::kHead + JourneyRows::kRow * (float)st.size() + 6));
    sc->content()->add<JourneyRows>(st, S->tracks[t].color);
  }

 private:
  std::string selected() const { song::Song* S = songOf(fApp); const int t = fApp.arrangement()->selTrack; return S && t >= 0 && t < (int)S->tracks.size() ? S->tracks[t].id : ""; }
  bool fFollow = true;
  std::string fTrack;
};

// ======================================================================= Frequency map
class MapPic : public View {
 public:
  static constexpr float kL = 34, kT = 16, kB = 14;
  MapPic(AppCore& app, MixStore::Snap s) : fApp(app), fS(std::move(s)) { height(300); }
  std::string layer;             // a track or group shown alone, "" = all
  std::map<int, SkColor> cols;   // by index into the measurements
  std::vector<int> only;         // the layer's tracks
  SkColor layerCol = SK_ColorWHITE;
  std::function<void(const std::string&)> say;
  SkRect plot() const { return SkRect::MakeLTRB(kL, kT, bounds().width() - 6, bounds().height() - kB); }
  void make() {
    const int nt = fS->mapNt, nb = kBandsN;
    if (!nt) return;
    SkBitmap bm;
    bm.allocN32Pixels(nt, nb);
    const std::vector<float> own = only.empty() ? std::vector<float>() : fS->mapLevels(only);
    for (int t = 0; t < nt; ++t)
      for (int b = 0; b < nb; ++b) {
        const size_t k = (size_t)t * nb + b;
        const int o = fS->mapOwn[k];
        const float br = std::clamp((fS->mapDb[k] + 84) / 66, 0.f, 1.f);
        SkColor col = SK_ColorBLACK;
        auto lit = [](SkColor c, float f) { return SkColorSetRGB((U8CPU)(SkColorGetR(c) * f), (U8CPU)(SkColorGetG(c) * f), (U8CPU)(SkColorGetB(c) * f)); };
        if (only.empty()) { if (o >= 0 && fS->mapDb[k] > -90) col = lit(cols.count(o) ? cols[o] : SK_ColorWHITE, .12f + .88f * std::pow(br, 1.15f)); }
        else {
          const float ob = std::clamp((own[k] + 84) / 66, 0.f, 1.f);
          const U8CPU g = o >= 0 ? (U8CPU)(18 + 40 * br) : 0;
          col = ob > 0 ? lit(layerCol, .15f + .85f * std::pow(ob, 1.1f)) : SkColorSetRGB(g, g, g);
        }
        *bm.getAddr32(t, nb - 1 - b) = SkPreMultiplyColor(col);
      }
    bm.setImmutable();
    fImg = bm.asImage();
    invalidate();
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = plot();
    c->drawRect(bounds(), fillP(x.th.display));
    if (fImg) c->drawImageRect(fImg, r, SkSamplingOptions());
    for (double hz : {20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0}) {
      const bool dec = hz == 100 || hz == 1000 || hz == 10000;
      const float y = r.bottom() - r.height() * (float)(std::log(hz / al::mm::kLoHz) / std::log(al::mm::kHiHz / al::mm::kLoHz));
      c->drawRect(SkRect::MakeXYWH(r.left(), y, r.width(), 1), fillP(withAlpha(x.th.ink, dec ? .16f : .07f)));
      drawText(c, x, hz >= 1000 ? fmt("%.0fk", hz / 1000) : fmt("%.0f", hz), kL - 4, y + 3, 8, dec ? x.th.lab : x.th.mut, true);
    }
    const double len = fS->to - fS->from;
    auto X = [&](double b) { return r.left() + (float)((b - fS->from) / len) * r.width(); };
    int step = 1;
    const song::SigMap& G = fS->sigs;
    const int first = G.pos(fS->from + 1e-6).bar;
    while (X(fS->from + step * G.at(fS->from).barLen()) - r.left() < 34) step *= 2;
    for (int b = first; G.barStart(b) < fS->to; b += step) if (const double at = G.barStart(b); at >= fS->from - 1e-6) drawText(c, x, std::to_string(b + 1), X(at), bounds().height() - 3, 8, x.th.mut);
    if (song::Song* S = songOf(fApp))
      for (auto& s : S->sections) {
        const float a = X(s.start), b = std::min(r.right(), X(s.start + s.len));
        if (b <= r.left() || a >= r.right()) continue;
        c->drawRect(SkRect::MakeLTRB(a, 2, std::max(a + 1, b - 1), 5), fillP(s.color));
        c->drawRect(SkRect::MakeXYWH(a, r.top(), 1, r.height()), fillP(withAlpha(x.th.ink, .18f)));
        if (textW(x, s.name, 9) < b - a - 4) drawText(c, x, s.name, a + 3, 13, 9, x.th.lab);
      }
    if (fLine >= 0) c->drawRect(SkRect::MakeXYWH(fLine, r.top(), 1.5f, r.height()), fillP(x.th.ink));
  }
  // the playhead while the song plays: four times a second, only its own strip is drawn
  void wake(double) override { line(); }
  void line() {
    ui::ArrangeScreen* A = fApp.arrangement();
    const SkRect r = plot();
    const double b = A->beatNow();
    const float at = A->playing() && b >= fS->from && b <= fS->to ? r.left() + (float)((b - fS->from) / (fS->to - fS->from)) * r.width() : -1;
    if (A->playing()) wakeAt(now() + .25);
    if (at == fLine) return;
    for (float v : {fLine, at}) if (v >= 0) invalidate(SkRect::MakeXYWH(v - 2, r.top(), 6, r.height()));
    fLine = at;
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const SkRect r = plot();
    if (e.kind != PointerEvent::Move && e.kind != PointerEvent::Down) return false;
    if (!fS->mapNt || !r.contains(p.x(), p.y())) { if (say) say(""); return false; }
    const int t = std::min(fS->mapNt - 1, (int)((p.x() - r.left()) / r.width() * fS->mapNt)), b = std::min(kBandsN - 1, (int)((r.bottom() - p.y()) / r.height() * kBandsN));
    const double at = fS->from + (p.x() - r.left()) / r.width() * (fS->to - fS->from);
    if (t != fHotT || b != fHotB || e.kind == PointerEvent::Down) {
      fHotT = t;
      fHotB = b;
      fWho.clear();
      for (int k : fS->mapOf) { const float d = fS->mapLevel(k, t, b); if (d > -90) fWho.push_back({d, k}); }
      std::sort(fWho.rbegin(), fWho.rend());
    }
    auto name = [&](int k) { song::Song* S = songOf(fApp); const int i = S ? S->trackIndex(fS->r.tracks[k].id) : -1; return i >= 0 ? S->tracks[i].name : std::string("?"); };
    if (e.kind == PointerEvent::Move) {
      const double hz = std::sqrt(al::mm::bandHz(b) * al::mm::bandHz(b + 1));
      std::string s = "bar " + fS->sigs.barBeat(at) + " · " + hzText(hz) + " (" + noteText(std::round(midiOf(hz))) + ")";
      if (fWho.empty()) s += " · silent";
      else { s += " · " + name(fWho[0].second) + " " + db1(fWho[0].first); if (fWho.size() > 1) s += ", then " + name(fWho[1].second) + " " + db1(fWho[1].first); }
      if (say) say(s);
      return true;
    }
    if (e.button != 0) return false;
    int k = -1;
    for (auto& w : fWho) if (only.empty() || std::find(only.begin(), only.end(), w.second) != only.end()) { k = w.second; break; }
    fApp.arrangement()->locate(std::floor(at));
    if (k >= 0) select(fApp, fS->r.tracks[k].id);
    fApp.arrangement()->viewChanged();
    fApp.ui().notify("Bar " + fS->sigs.barBeat(at) + (k >= 0 ? ": " + name(k) + " selected." : "."), 0);
    return true;
  }
  void hoverChanged() override { if (!hovered() && say) say(""); }

 private:
  AppCore& fApp;
  MixStore::Snap fS;
  sk_sp<SkImage> fImg;
  float fLine = -1;
  int fHotT = -1, fHotB = -1;
  std::vector<std::pair<float, int>> fWho;
};
class MapWin : public MixWin {
 public:
  explicit MapWin(AppCore& app) : MixWin(app, "Frequency map", 800, MixStore::Whole) { note->setText("Point at a spot to read its time, frequency and owner. Click to move the playhead there and select that track."); }
  void placed() override { MixWin::placed(); if (fPic) fPic->line(); }
  void build() override {
    fPic = nullptr;
    song::Song* S = songOf(fApp);
    View* top = topRow();
    const int li = S->trackIndex(fLayer);
    if (li < 0) fLayer.clear();
    std::vector<int> own;   // the song's tracks that make sound
    for (size_t i = 0; i < S->tracks.size(); ++i) if (!isBus(S->tracks[i]) && !S->tracks[i].clips.empty()) own.push_back((int)i);
    const bool byGroup = fCol == 2 || (fCol == 0 && own.size() > 12);
    choice(top, "Layer: " + (li < 0 ? std::string("All tracks") : S->tracks[li].name), [this] {
      song::Song* S = songOf(fApp);
      std::vector<ui::MenuItem> m{item("All tracks", fLayer.empty(), [this] { fLayer.clear(); refill(); })};
      for (auto& t : S->tracks) if (t.group || (!t.bus && !t.clips.empty())) { const std::string id = t.id; m.push_back(item(t.name + (t.group ? " (group)" : ""), fLayer == id, [this, id] { fLayer = id; refill(); })); }
      return m;
    })->tip = "Show every track, or one track or group glowing over the rest";
    static const char* cn[] = {"Auto", "By track", "By group"};
    choice(top, std::string("Colours: ") + cn[fCol], [this] {
      std::vector<ui::MenuItem> m;
      for (int i = 0; i < 3; ++i) m.push_back(item(cn[i], fCol == i, [this, i] { fCol = i; refill(); }));
      return m;
    })->tip = "Colour each spot by its track or by the group the track is in. Auto: by group when the song has more than 12 tracks";
    againAndStatus(top);
    if (!fHad) return quiet(body, "Listening to the whole song. This runs in the background and stops when you press Play.");
    fPic = body->add<MapPic>(fApp, fHad);
    auto groupOf = [&](const song::Track& t) { return byGroup ? S->trackIndex(t.grp) : -1; };
    std::map<int, int> cells;
    for (size_t c = 0; c < fHad->mapOwn.size(); ++c) if (fHad->mapOwn[c] >= 0 && fHad->mapDb[c] > -60) ++cells[fHad->mapOwn[c]];
    std::map<int, int> who;  // the song's track or group -> how many spots
    int all = 0;
    for (int i : own) {
      const int k = fHad->find(S->tracks[i].id), g = groupOf(S->tracks[i]), h = g >= 0 ? g : i;
      if (k < 0) continue;
      fPic->cols[k] = S->tracks[h].color;
      if (cells[k]) { who[h] += cells[k]; all += cells[k]; }
      if (!fLayer.empty() && (S->tracks[i].id == fLayer || S->tracks[i].grp == fLayer)) fPic->only.push_back(k);
    }
    if (!fLayer.empty()) fPic->layerCol = S->tracks[S->trackIndex(fLayer)].color;
    if (!fLayer.empty() && fPic->only.empty()) fPic->only.push_back(-1);
    fPic->make();
    ui::Label* read = body->add<ui::Label>(" ", 1, ui::Label::Lab);
    fPic->say = [read](const std::string& s) { const std::string t = s.empty() ? " " : s; if (read->text() != t) read->setText(t); };
    fPic->line();
    std::vector<std::pair<int, int>> ord;
    for (auto& [h, n] : who) ord.push_back({n, h});
    std::sort(ord.rbegin(), ord.rend());
    View* leg = body->add<View>();
    leg->row().wrap().gap(4);
    for (size_t i = 0; i < ord.size() && i < 24; ++i) {
      const song::Track& t = S->tracks[ord[i].second];
      const std::string id = t.id;
      Row* r = leg->add<Row>([this, id] { fLayer = fLayer == id ? "" : id; refill(); });
      r->padding(3, 6);
      r->tip = t.name + " owns " + std::to_string((int)std::lround(100.0 * ord[i].first / std::max(1, all))) + " % of the sounding spots. Click to show it alone, click again for all";
      r->add<ui::Label>("■ " + t.name, 1, ui::Label::Custom, fLayer == id ? 700 : 400)->setColor(t.color);
    }
  }

 private:
  std::string fLayer;
  int fCol = 0;
  MapPic* fPic = nullptr;
};

// ======================================================================= Kick and bass lab
struct Lab {   // everything the window shows about one bar
  int kick = -1, bass = -1, root = 0;
  unsigned mask = 0;           // the key's notes above the root (0 = none chosen)
  double b0 = 0;
  song::SigMap::Pos bar;  // the bar from b0
  int beats = 4;
  KickCurve k;
  int pad = -1;                // the drum pad the kick is on
  bool knobs = false;          // its pitch can be set
  double tuneNow = 0;
  struct N { int p; double b, l; Pair pair; };
  std::vector<N> notes;
  struct Hit { double b, end; int gapMs = -1; double next = 0; };
  std::vector<Hit> hits;
  std::string keyName, why;
  bool inKey(int p) const { return !mask || (mask >> (((p - root) % 12 + 12) % 12) & 1); }
};
class LabPic : public View {
 public:
  explicit LabPic(Lab l) : L(std::move(l)) { height(268); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width(), h = bounds().height(), top = 16, bot = h - 44, rh = (bot - top) / 36, kx0 = 34, kx1 = 160, bx0 = 176, bx1 = w - 8;
    c->drawRoundRect(bounds(), ui::ctlCorner(6), ui::ctlCorner(6), fillP(x.th.display));
    if (!L.k.ok) { drawText(c, x, "Nothing measured", w / 2 - 40, h / 2, 11, x.th.mut); return; }
    auto Y = [&](double m) { return bot - (float)((std::clamp(m, 12.0, 48.0) - 12) / 36) * (bot - top); };
    const SkColor grid = withAlpha(x.th.ink, .07f);
    for (int m = 12; m < 48; ++m) {   // the ruler: C0 to C3, the key lit
      const int pc = m % 12;
      const bool blk = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10, in = L.mask && L.inKey(m), root = L.mask && pc == L.root;
      const SkRect r = SkRect::MakeXYWH(17, Y(m + 1) + .5f, 13, rh - 1);
      c->drawRect(r, fillP(blk ? 0xff15171d : 0xff2a2d36));
      if (in) { c->drawRect(r, fillP(withAlpha(0xff4cc9f0, root ? .6f : .22f))); c->drawRect(SkRect::MakeLTRB(kx0, Y(m + 1), bx1, Y(m)), fillP(withAlpha(0xff4cc9f0, root ? .09f : .035f))); }
      if (!pc) { c->drawRect(SkRect::MakeXYWH(kx0, Y(m), bx1 - kx0, 1), fillP(grid)); drawText(c, x, "C" + std::to_string(m / 12 - 1), 2, Y(m) + 3, 8, x.th.lab); }
    }
    drawText(c, x, "Kick, ms after the hit", kx0, 11, 9, x.th.mut);
    drawText(c, x, "Bar " + std::to_string(L.bar.bar + 1), bx0, 11, 9, x.th.mut);
    const double life = std::max(60.0, L.k.lifeMs), em = midiOf(L.k.endHz);
    auto X = [&](double ms) { return kx0 + (float)(ms / life) * (kx1 - kx0); };
    c->drawRect(SkRect::MakeLTRB(kx0, top, kx1, bot), lineP(withAlpha(x.th.ink, .1f)));
    for (int ms : {0, 100, 200, 300, 400, 600, 800, 1000, 1500, 2000}) if (ms <= life && (life < 500 || ms % 200 == 0)) { c->drawRect(SkRect::MakeXYWH(X(ms), top, 1, bot - top), fillP(grid)); drawText(c, x, std::to_string(ms), X(ms), bot + 10, 8, x.th.mut); }
    if (!L.k.exact) { const float a = Y(midiOf(L.k.hi)), b = Y(midiOf(L.k.lo)); c->drawRect(SkRect::MakeXYWH(kx0, a - rh / 2, bx1 - kx0, std::max(2.f, b - a + rh)), fillP(withAlpha(kBad, .14f))); }
    SkPoint prev{-1, 0};
    for (auto& p : L.k.curve) {
      const SkPoint q{X(p.ms), Y(midiOf(p.hz))};
      if (prev.x() >= 0) c->drawLine(prev, q, lineP(withAlpha(kBad, (float)std::clamp(.25 + p.amp * .75, 0.0, 1.0)), 2));
      prev = q;
    }
    const float ye = Y(em);
    for (float a = kx0; a < bx1; a += 7) c->drawRect(SkRect::MakeXYWH(a, ye, 4, 1), fillP(withAlpha(kBad, .8f)));
    const std::string et = (L.k.exact ? "" : "about ") + noteText(L.k.exact ? em : std::round(em)) + "  " + fmt("%.1f Hz", L.k.endHz);
    drawText(c, x, et, kx1 - 4, ye < top + 14 ? ye + 11 : ye - 4, 9, kBad, true);
    // the bar
    auto BX = [&](double b) { return bx0 + (float)((std::min(b, L.b0 + L.bar.len) - L.b0) / L.bar.len) * (bx1 - bx0); };
    c->drawRect(SkRect::MakeLTRB(bx0, top, bx1, bot), lineP(withAlpha(x.th.ink, .1f)));
    for (int b = 0; b < L.beats; ++b) { const double q = L.b0 + b * L.bar.len / L.beats; c->drawRect(SkRect::MakeXYWH(BX(q), top, 1, bot - top), fillP(withAlpha(x.th.ink, b ? .07f : .16f))); drawText(c, x, std::to_string(L.bar.bar + 1) + "." + std::to_string(b + 1), BX(q) + 2, bot + 10, 8, x.th.mut); }
    for (auto& q : L.hits) { c->drawRect(SkRect::MakeXYWH(BX(q.b), ye - 1, std::max(2.f, BX(q.end) - BX(q.b)), 2), fillP(withAlpha(kBad, .45f))); c->drawRect(SkRect::MakeXYWH(BX(q.b), ye - rh / 2, 2, rh), fillP(kBad)); }
    std::vector<int> said;
    for (auto& n : L.notes) {
      const SkColor col = n.pair.state == Pair::Tuned ? kGood : n.pair.state == Pair::Clash ? 0xffff5a5a : kBlue;
      const float a = BX(n.b), nw = std::max(3.f, BX(n.b + n.l) - a - 1), y = Y(n.p) - rh * .45f, hh = rh * .9f;
      if (n.p > 48 || n.p < 12) { if (std::find(said.begin(), said.end(), n.p) == said.end()) { drawText(c, x, (n.p > 48 ? "↑ " : "↓ ") + noteText(n.p), a, n.p > 48 ? top + 9 : bot - 3, 8, col); said.push_back(n.p); } continue; }
      c->drawRect(SkRect::MakeXYWH(a, y, nw, hh), fillP(col));
      if (n.pair.state == Pair::Clash) { c->save(); c->clipRect(SkRect::MakeXYWH(a, y, nw, hh)); for (float i = -hh; i < nw; i += 4) c->drawLine(a + i, y + hh, a + i + hh, y, lineP(withAlpha(SK_ColorWHITE, .55f))); c->restore(); }
      if (std::find(said.begin(), said.end(), n.p) != said.end()) continue;
      said.push_back(n.p);
      drawText(c, x, noteText(n.p) + (n.pair.state == Pair::Clash ? " beating at " + fmt("%.1f Hz", n.pair.beatHz) : n.pair.state == Pair::Tuned ? " in tune" : ""), std::min(a, bx1 - 110), n.p < em ? y + hh + 9 : y - 3, 8, n.pair.state == Pair::Clash ? 0xffffb3b3 : x.th.lab);
    }
    if (L.notes.empty()) drawText(c, x, L.why, bx0 + 20, (top + bot) / 2, 9, x.th.mut);
    // the gaps
    const float gy = h - 24, gh = 12;
    c->drawRect(SkRect::MakeLTRB(bx0, gy, bx1, gy + gh), fillP(withAlpha(x.th.ink, .04f)));
    drawText(c, x, "In time", kx1, gy + 9, 8, x.th.mut, true);
    for (auto& n : L.notes) c->drawRect(SkRect::MakeXYWH(BX(n.b), gy + gh / 2, std::max(2.f, BX(n.b + n.l) - BX(n.b) - 1), gh / 2), fillP(withAlpha(kBlue, .75f)));
    for (auto& q : L.hits) {
      c->drawRect(SkRect::MakeXYWH(BX(q.b), gy, std::max(2.f, BX(q.end) - BX(q.b)), gh / 2), fillP(withAlpha(kBad, .8f)));
      if (q.gapMs >= 0 && BX(q.next) - BX(q.b) > 30) drawText(c, x, std::to_string(q.gapMs) + " ms", (BX(q.b) + BX(q.next)) / 2 - 12, gy + gh + 9, 8, x.th.mut);
    }
    drawText(c, x, "kick", bx1, gy - 2, 8, kBad, true);
    drawText(c, x, "bass", bx1 - 24, gy - 2, 8, kBlue, true);
  }

 private:
  Lab L;
};
class LabWin : public MixWin {
 public:
  explicit LabWin(AppCore& app) : MixWin(app, "Kick and bass lab", 560, MixStore::Bars) {}
  void begin() override { fill(); }   // it measures one bar, and only for a sampled kick
  void say() override {}
  void hoverChanged() override { const uint64_t q = seqNow(); if (q != fDrawnOf) refill(); }   // the song was edited since
  void placed() override {}   // it stays on its bar until "At the playhead"
  void look(double bar) { fBar = bar; }
  void build() override {
    song::Song* S = songOf(fApp);
    if (fBar < 0) fBar = S->sigs.barAt(fApp.arrangement()->beatNow());
    Lab L = read(*S);
    picks(*S, L);
    View* nav = topRow();
    nav->add<ui::Button>("‹", [this] { fBar = barsOf(fApp).barAt(std::max(0.0, fBar - 1e-3)); refill(); })->tip = "The bar before";
    nav->add<ui::Label>("bar " + S->sigs.bar(fBar), 2, ui::Label::Ink, 600);
    nav->add<ui::Button>("›", [this] { fBar += barsOf(fApp).at(fBar).barLen(); refill(); })->tip = "The next bar";
    nav->add<ui::Button>("At the playhead", [this] { fBar = -1; refill(); })->tip = "The bar under the playhead";
    fDrawnOf = seqNow();
    // the read-outs
    View* rd = body->add<View>();
    rd->row().gap(8);
    auto tile = [&](const std::string& n, const std::string& v, SkColor col, const std::string& tip) {
      auto* b = rd->add<ui::Box>(ui::Box::Panel, 6.f, false);
      b->padding(6, 8).grow();
      b->tip = tip;
      b->add<ui::Label>(n, 1, ui::Label::Mut);
      auto* l = b->add<ui::Label>(v, 2, ui::Label::Ink, 600);
      if (col) l->setColor(col);
    };
    const double em = L.k.ok ? midiOf(L.k.endHz) : 0;
    tile("Kick note", L.k.ok ? (L.k.exact ? noteText(em) : "≈ " + noteText(std::round(em))) + "  " + fmt("%.1f Hz", L.k.endHz) : "–", 0, "The note the kick settles on at the end of its pitch drop. Exact when read from the Kick designer or a drum pad, a range when measured from a sample");
    tile("Key", L.keyName, 0, "The song's key: the piano roll's scale and root");
    const Lab::N* cl = nullptr;
    for (auto& n : L.notes) if (n.pair.state == Pair::Clash && (!cl || n.pair.beatHz < cl->pair.beatHz)) cl = &n;
    tile("Clash", !L.k.ok || L.notes.empty() ? "–" : cl ? fmt("%.1f Hz", cl->pair.beatHz) + "  " + noteText(cl->p) : "none", !L.k.ok || L.notes.empty() ? 0 : cl ? kBad : kGood, "How fast the kick beats against a bass note one or two semitones away. Slow beating is heard as a wobble or a hole in the low end");
    int gap = -1;
    for (auto& h : L.hits) if (h.gapMs >= 0 && (gap < 0 || h.gapMs < gap)) gap = h.gapMs;
    tile("Gap", gap < 0 ? "–" : std::to_string(gap) + " ms", 0, "The shortest time from a kick to the next bass note: the room the bass leaves for the kick");
    body->add<LabPic>(L);
    if (!L.k.ok) { body->add<ui::Label>(L.kick < 0 ? "No kick found. Name a track Kick, use the Kick designer, or pick it above." : L.why, 2, ui::Label::Lab)->lines(3); return; }
    body->add<ui::Label>(words(L), 2, ui::Label::Lab)->lines(4);
    View* fx = body->add<View>();
    fx->row().gap(6);
    if (double to = 0, v = 0; tuneTarget(L, to, v)) {
      fx->add<ui::Button>("Tune the kick to " + noteText(to), [this, L, to, v] { tune(L, to, v); })->tip = "So the kick settles on the root of the key. One undo step";
    }
    if (const auto cs = octaveClips(*S, L); !cs.empty())
      fx->add<ui::Button>("Bass down an octave", [this, cs] { octave(cs); })->tip = "Moves every note of the bass clips in this bar down 12 semitones, so the bass sits under the kick. One undo step";
    fx->add<ui::Button>("Play this bar", [this] {
      ui::ArrangeScreen* A = fApp.arrangement();
      if (A->playing()) A->stop();
      songOf(fApp)->setLoop(true, fBar, fBar + songOf(fApp)->sigs.at(fBar).barLen());
      A->edited(true);
      A->play(fBar);
      fApp.ui().notify("Looping bar " + barsOf(fApp).bar(fBar) + ". The loop button turns it off.", 0);
    })->tip = "Loops this bar and plays it, so you hear the kick and the bass together";
    note->setText(L.k.exact ? "" : "This kick is measured from its sound, so its note is a range. A sample is tuned with its own pitch, so the lab does not change it.");
  }

 private:
  void picks(const song::Song& S, const Lab& L) {
    View* top = topRow();
    auto pick = [&](const char* what, int cur, std::string* id) {
      choice(top, std::string(what) + ": " + (cur < 0 ? "none" : S.tracks[cur].name), [this, id, cur] {
        song::Song* S = songOf(fApp);
        std::vector<ui::MenuItem> m{item("Find it by itself", id->empty(), [this, id] { id->clear(); refill(); })};
        for (size_t i = 0; i < S->tracks.size(); ++i) {
          const auto& t = S->tracks[i];
          if (isBus(t) || t.clips.empty()) continue;
          const std::string x = t.id;
          m.push_back(item(t.name, (int)i == cur, [this, id, x] { *id = x; refill(); }));
        }
        return m;
      })->tip = "The track that plays it. Found by itself; pick another here";
    };
    pick("Kick", L.kick, &fKick);
    pick("Bass", L.bass, &fBass);
  }
  static std::vector<song::Song::ENote> in(const song::Song& S, int t, double a, double b) {
    std::vector<song::Song::ENote> out;
    for (auto& c : S.tracks[t].clips) {
      if (c.mute || !c.midi || c.start >= b || c.start + c.len <= a) continue;
      for (auto& n : S.clipNotes(c.id)) {
        if (n.m || n.s < -1e-6 || n.s >= c.len) continue;
        song::Song::ENote q = n;
        q.s += c.start;
        q.l = std::min(n.l, c.len - n.s);
        if (q.s < b - 1e-6 && q.s + q.l > a + 1e-6) out.push_back(q);
      }
    }
    std::sort(out.begin(), out.end(), [](auto& x, auto& y) { return x.s < y.s || (x.s == y.s && x.p < y.p); });
    return out;
  }
  static std::string preset(const song::Song& S, int t) { const Value I = S.trackValue(t).get("inst"); return I.isObj() ? std::string(I.get("preset").str()) : ""; }
  static Value pads(const song::Song& S, int t) { return S.trackValue(t).get("inst").get("pads"); }
  static bool kickPad(const song::Song& S, int t, int p) {
    const int i = p - 36;
    if (i < 0 || i > 15) return false;
    const Value P = pads(S, t);
    if (!P.isArr() || i >= (int)P.size()) return !P.isArr() && i == 0;   // an untouched kit: its first pad is the kick
    const std::string ty(P.at(i).get("type").str());
    return (ty == "kick" || ty == "kd") && !(P.at(i).get("mute").isBool() && P.at(i).get("mute").boolean());
  }
  int findKick(const song::Song& S) const {
    int best = -1, bs = 0;
    for (size_t i = 0; i < S.tracks.size(); ++i) {
      const auto& t = S.tracks[i];
      if (isBus(t) || t.clips.empty()) continue;
      if (t.id == fKick) return (int)i;
      const std::string p = preset(S, (int)i);
      int s = p == "kick" ? 10 : 0;
      if (p == "drums") for (auto& c : t.clips) { bool h = false; for (auto& n : c.notes) h = h || kickPad(S, (int)i, n.p); if (h) { s += 6; break; } }
      if (kickOf({trackInfo(t)}) == 0) s += 6;
      if (s > bs) { bs = s; best = (int)i; }
    }
    return best;
  }
  int findBass(const song::Song& S, int kick) const {
    int best = -1, bs = 0;
    for (size_t i = 0; i < S.tracks.size(); ++i) {
      const auto& t = S.tracks[i];
      if (isBus(t) || t.clips.empty()) continue;
      if (t.id == fBass) return (int)i;
      const std::string p = preset(S, (int)i);
      if ((int)i == kick || p.empty() || p == "kick" || p == "drums") continue;
      double sum = 0, n = 0;
      for (auto& c : t.clips) for (auto& q : c.notes) { sum += q.p; ++n; }
      if (n == 0) continue;
      int s = bassOf({trackInfo(t)}) == 0 ? 6 : 0;
      s += sum / n < 52 ? 3 : sum / n < 60 ? 1 : 0;
      if (s > bs) { bs = s; best = (int)i; }
    }
    return best;
  }
  static TrackInfo trackInfo(const song::Track& t) { TrackInfo x; x.id = t.id; x.name = t.name; return x; }
  Lab read(song::Song& S) {
    Lab L;
    L.b0 = fBar;
    L.bar = S.sigs.pos(fBar);
    L.beats = L.bar.sig->n;
    L.bar.sig = nullptr;  // it points into the song
    L.kick = findKick(S);
    L.bass = findBass(S, L.kick);
    const Value K = S.value().get("prKey");
    L.root = K.get("root").isNum() ? ((int)K.get("root").num() % 12 + 12) % 12 : 0;
    const auto& sc = pr::scales();
    const Value sv = K.get("scale");
    for (size_t i = 1; i < sc.size(); ++i) {
      std::string a = sc[i].name, b(sv.isStr() ? std::string(sv.str()) : "");
      for (auto* q : {&a, &b}) for (auto& ch : *q) ch = (char)std::tolower((unsigned char)ch);
      if ((sv.isNum() && (int)sv.num() == (int)i) || (sv.isStr() && a == b)) { L.mask = sc[i].mask; L.keyName = sc[i].name; }
    }
    { std::string r = noteText(60 + L.root); r.pop_back(); L.keyName = L.mask ? r + " " + L.keyName : "none"; }
    if (L.bass >= 0) for (auto& n : in(S, L.bass, fBar, fBar + L.bar.len)) L.notes.push_back({n.p, n.s, n.l, {}});
    if (L.notes.empty()) L.why = L.bass < 0 ? "No bass found" : "No bass notes in this bar";
    if (L.kick < 0) return L;
    // the kick: from its knobs, else from its sound
    const std::string p = preset(S, L.kick);
    std::vector<double> hits;
    int note = -1;
    for (auto& n : in(S, L.kick, fBar, fBar + L.bar.len)) if (p != "drums" || kickPad(S, L.kick, n.p)) { if (n.s >= fBar - 1e-6) hits.push_back(n.s); if (note < 0) note = n.p; }
    if (p == "kick") {
      const auto ds = dev::devicesOfTrack(S.trackValue(L.kick));
      const dev::DeviceDef* D = dev::Catalog::get().inst("kick");
      if (D && !ds.empty() && ds[0].inst) {
        auto g = [&](const char* k) { return ds[0].get(*D, k); };
        const Value kt = S.trackValue(L.kick).get("inst").get("kt");
        const double tr = kt.isBool() && kt.boolean() && note >= 0 ? note - 36 : 0;
        L.k = kickFromKnobs(g("tune") + tr, std::max(1.0, g("start")) * std::pow(2, tr / 12), g("sweep"), g("bend"), g("len"), g("tail"), "from the Kick designer's settings");
        L.knobs = true;
        L.tuneNow = g("tune");
      }
    } else if (p == "drums") {
      const Value P = pads(S, L.kick);
      const int i = note >= 0 ? note - 36 : 0;
      const Value d = P.isArr() && i < (int)P.size() ? P.at(i) : Value();
      auto num = [](const Value& v, const char* k, double def) { return v.isObj() && v.get(k).isNum() ? v.get(k).num() : def; };
      struct R { const char* n; double tune, start, sweep, bend, len, tail; };   // the kits' kicks (instruments/drumkit.cpp)
      static const R T[] = {{"house", 33, 360, .04, 50, .3, 28}, {"psyzap", 30, 3000, .05, 78, .3, 22}, {"psyroll", 31, 2200, .032, 82, .24, 12}, {"bigroom", 31, 620, .085, 55, .46, 45}, {"techno", 31, 300, .05, 40, .36, 30},
                            {"melodic", 31, 480, .05, 58, .42, 45}, {"hardstyle", 30, 1300, .13, 68, .5, 52}, {"trap", 29, 115, .05, 30, 1.6, 88}, {"deep", 28, 210, .06, 45, .6, 62}, {"lofi", 35, 230, .03, 35, .22, 10}};
      const bool kd = d.isObj() && d.get("type").str() == "kd";
      const std::string want = kd ? "psyzap" : d.isObj() && d.get("kp").isStr() ? std::string(d.get("kp").str()) : "house";
      R r = T[0];
      for (auto& x : T) if (want == x.n) r = x;
      const Value k = kd ? d.get("k") : Value();
      L.tuneNow = num(d, "tune", 0);
      L.pad = i;
      L.knobs = P.isArr();
      L.k = kickFromKnobs(num(k, "tune", r.tune) + L.tuneNow, num(k, "start", r.start), num(k, "sweep", r.sweep), num(k, "bend", r.bend), std::min(2.5, num(k, "len", r.len) * num(d, "dec", 1)), num(k, "tail", r.tail), "from the drum pad's settings");
    } else measured(S, L, hits);
    if (!L.k.ok) { L.why = fWait.empty() ? "The kick is silent in this bar, or too short to read a pitch." : fWait; return L; }
    for (auto& n : L.notes) n.pair = kickAgainst(L.k.endHz, hzOf(n.p));
    const double spb = 60 / std::max(1.0, S.tempo.bpmAt(fBar));
    for (double h : hits) {
      Lab::Hit q{h, h + L.k.lifeMs / 1000 / spb, -1, 0};
      for (auto& n : L.notes) if (n.b >= h - 1e-6) { q.gapMs = (int)std::lround((n.b - h) * spb * 1000); q.next = n.b; break; }
      L.hits.push_back(q);
    }
    return L;
  }
  // a sampled kick: one short pass over this bar
  void measured(song::Song& S, Lab& L, std::vector<double>& hits) {
    fWait.clear();
    const std::string id = S.tracks[L.kick].id;
    const uint64_t seq = S.history().seq();
    if (!fBarSnap || fBarSnap->from != fBar || fBarSeq != seq) {
      if (!fAsked) {
        fAsked = true;
        const double bar = fBar;
        store().pass(bar, bar + 4, "one bar", [this, bar, seq](MixStore::Snap s, bool again) {
          if (findSheet("niKB") != this) return;
          fAsked = false;
          fTry = again;
          if (s) { fBarSnap = s; fBarSeq = seq; }
          else if (again) { wakeAt(now() + (fApp.arrangement()->playing() ? 2 : .5)); return; }
          else fBarSeq = seq, fBarSnap = nullptr, fFailed = true;
          refill();
        });
      }
      if (!fBarSnap || fBarSnap->from != fBar) { fWait = fFailed ? "The kick could not be measured." : fApp.arrangement()->playing() ? "Measures the kick when you stop." : "Measuring the kick…"; fFailed = false; return; }
    }
    const int k = fBarSnap->find(id);
    if (k < 0) return;
    L.k = kickFromSound(fBarSnap->r.tracks[k]);
    if (hits.empty()) for (double h : L.k.hits) if (const double b = fBar + h * S.tempo.bpmAt(fBar) / 60; b < fBar + 3.98) hits.push_back(b);
  }
  std::string words(const Lab& L) const {
    const double em = midiOf(L.k.endHz);
    std::string w = "The kick settles on " + (L.k.exact ? noteText(em) : "about " + noteText(std::round(midiOf(L.k.lo))) + " to " + noteText(std::round(midiOf(L.k.hi)))) + " (" + fmt("%.1f Hz", L.k.endHz) + ", " + L.k.label + ")";
    if (L.mask && !L.inKey((int)std::lround(em))) w += ", outside the key";
    w += ".";
    std::vector<int> seen;
    std::string b;
    for (auto& n : L.notes) {
      if (std::find(seen.begin(), seen.end(), n.p) != seen.end()) continue;
      seen.push_back(n.p);
      b += (b.empty() ? "" : "; ") + noteText(n.p) + (n.pair.state == Pair::Tuned ? " in tune with the kick" : n.pair.state == Pair::Clash ? " beating at " + fmt("%.1f Hz", n.pair.beatHz) : fmt(" %.1f semitones from the kick", std::fabs(n.pair.off)));
    }
    return w + (b.empty() ? " " + L.why + "." : " Bass: " + b + ".");
  }
  bool tuneTarget(const Lab& L, double& to, double& value) const {
    if (!L.k.exact || !L.knobs || !L.mask) return false;
    const double m = midiOf(L.k.endHz), lo = L.pad >= 0 ? -24 : 21, hi = L.pad >= 0 ? 24 : 45;
    double best = 1e9;
    for (int n = L.root; n <= 60; n += 12) { const double v = L.tuneNow + n - m; if (v >= lo && v <= hi && std::fabs(n - m) < std::fabs(best)) { best = n - m; to = n; value = std::round(v * 100) / 100; } }
    return best < 1e8 && std::fabs(best) >= .005;
  }
  void tune(const Lab& L, double to, double v) {
    song::Song* S = songOf(fApp);
    const int pad = L.pad;
    S->editTrack(L.kick, "Tune the kick", [&](Value& t) {
      Value I = t.get("inst");
      if (pad < 0) I = fm::objWith(I, fm::key("tune"), Value::num(v));
      else {
        const Value P = I.get("pads");
        std::vector<Value> xs;
        for (size_t i = 0; i < P.size(); ++i) xs.push_back((int)i == pad ? fm::objWith(P.at(i), fm::key("tune"), Value::num(v)) : P.at(i));
        I = fm::objWith(I, fm::key("pads"), fm::makeArr(std::move(xs)));
      }
      t = fm::objWith(t, fm::key("inst"), I);
      return true;
    });
    fApp.arrangement()->edited(true);
    fApp.ui().notify("The kick settles on " + noteText(to) + " now. Undo puts it back.", 1);
    refill();
  }
  std::vector<std::string> octaveClips(const song::Song& S, const Lab& L) const {
    std::vector<std::string> out;
    if (L.bass < 0 || L.notes.empty()) return out;
    for (auto& c : S.tracks[L.bass].clips) {
      if (c.mute || !c.midi || c.start >= fBar + L.bar.len || c.start + c.len <= fBar) continue;
      for (auto& n : c.notes) if (n.p < 24) return {};
      out.push_back(c.id);
    }
    return out;
  }
  void octave(const std::vector<std::string>& cs) {
    song::Song* S = songOf(fApp);
    const size_t before = S->history().undoSteps().size();
    for (auto& id : cs) {
      auto ns = S->clipNotes(id);
      if (std::any_of(ns.begin(), ns.end(), [](auto& n) { return n.p < 24; })) continue;   // a linked copy that already moved
      for (auto& n : ns) n.p -= 12;
      S->setClipNotes(id, std::move(ns), false);
    }
    S->squashSince(before, "Bass down an octave");
    fApp.arrangement()->edited(true);
    fApp.ui().notify("The bass is an octave lower. Undo puts it back.", 1);
    refill();
  }
  uint64_t seqNow() const { song::Song* S = songOf(fApp); return S ? S->history().seq() : 0; }
  uint64_t fDrawnOf = 0;
  double fBar = -1;
  std::string fKick, fBass, fWait;
  MixStore::Snap fBarSnap;
  uint64_t fBarSeq = 0;
  bool fAsked = false, fTry = false, fFailed = false;
};

// ======================================================================= Why is this clipping?
class PeakBars : public View {
 public:
  struct R { std::string name; SkColor col; double share; };
  explicit PeakBars(std::vector<R> r) : fR(std::move(r)) { for (auto& q : fR) { fLo = std::min(fLo, q.share); fHi = std::max(fHi, q.share); } height(14 + 20 * (float)fR.size()); }
  void paint(SkCanvas* c, const Ctx& x) override {
    const float w = bounds().width(), l = 150, bw = w - l - 50;
    auto X = [&](double v) { return l + (float)((v - fLo) / (fHi - fLo)) * bw; };
    drawText(c, x, "Share of the peak", 4, 10, 9, x.th.mut);
    for (size_t i = 0; i < fR.size(); ++i) {
      const float y = 14 + 20 * (float)i;
      c->drawRect(SkRect::MakeXYWH(4, y + 6, 7, 7), fillP(fR[i].col));
      drawText(c, x, fitText(x, fR[i].name, 11, l - 24), 15, y + 13, 11, x.th.lab);
      c->drawRect(SkRect::MakeXYWH(l, y + 3, bw, 13), fillP(x.th.display));
      c->drawRect(SkRect::MakeLTRB(X(std::min(0.0, fR[i].share)), y + 3, std::max(X(std::max(0.0, fR[i].share)), X(0) + 1), y + 16), fillP(withAlpha(fR[i].col, .85f)));
      c->drawRect(SkRect::MakeXYWH(X(0), y + 1, 1, 17), fillP(withAlpha(x.th.ink, .4f)));
      drawText(c, x, fmt("%.0f %%", fR[i].share * 100), w - 4, y + 13, 11, x.th.lab, true);
    }
  }

 private:
  std::vector<R> fR;
  double fLo = 0, fHi = 1;
};
class ClipWin : public MixWin {
 public:
  explicit ClipWin(AppCore& app) : MixWin(app, "Why is this clipping?", 480, MixStore::Bars) {}
  void begin() override {}            // show() fills it; it measures this one moment
  void say() override {}
  void hoverChanged() override { if (fSnap && fSeq != songOf(fApp)->history().seq()) refill(); }
  void placed() override { if (fTry) refill(); }
  void show(const std::string& track) {
    const auto L = events();
    fEv = {};
    if (const smp::ClipPlace* p = track.empty() && fApp.samples() ? fApp.samples()->clipLog.chosen() : nullptr) fEv = *p;  // picked in Where it clipped
    else for (auto& p : L) if (track.empty() || p.track == track) { fEv = p; break; }
    fSnap = nullptr;
    refill();
  }
  void build() override {
    song::Song* S = songOf(fApp);
    AppCore* ap = &fApp;
    const auto L = events();
    if (fEv.track.empty() && !L.empty()) fEv = L[0];
    if (fEv.track.empty()) return quiet(body, "No clips in this song yet. They are noted while the song plays.");
    auto label = [S](const smp::ClipPlace& p) { const int t = S->trackIndex(p.track); return "bar " + std::to_string(p.bar) + " · " + (t >= 0 ? S->tracks[t].name : std::string("Master")) + " · " + fmt("%+.1f dB", 20 * std::log10(std::max(1e-6f, p.peak))); };
    if (L.size() > 1)
      choice(body, label(fEv), [this, label] {
        std::vector<ui::MenuItem> m;
        auto L = events();
        for (size_t i = 0; i < L.size() && i < 30; ++i) { const auto p = L[i]; m.push_back(item(label(p), p.seq == fEv.seq, [this, p] { fEv = p; fSnap = nullptr; refill(); })); }
        return m;
      })->tip = "The moments this song went over while it played, newest first";
    const double spb = 60 / std::max(1.0, S->tempo.bpmAt(fEv.firstBeat)), a = std::max(0.0, fEv.firstBeat - .25 / spb), b = std::max(a + .05, fEv.firstBeat + .25 / spb);
    const uint64_t seq = S->history().seq();
    fState = body->add<ui::Label>("", 1, ui::Label::Mut);
    PeakWhy w;
    std::vector<int> ks;
    if (fSnap && fSeq == seq) {
      for (auto& t : S->tracks) if (!isBus(t)) if (const int k = fSnap->find(t.id); k >= 0) ks.push_back(k);
      w = whyPeak(fSnap->r, ks);
      if (!w.ok) fState->setText("Nothing sounds here now: the song may have changed since it clipped.");
    } else {
      fState->setText(fApp.arrangement()->playing() ? "Measures this moment when you stop." : "Measuring this moment…");
      if (!fAsked) {
        fAsked = true;
        store().pass(a, b, "this moment", [this, seq](MixStore::Snap s, bool again) {
          if (findSheet("niClip") != this) return;
          fAsked = false;
          fTry = !s && again;
          if (s) { fSnap = s; fSeq = seq; refill(); }
          else if (again && !fApp.arrangement()->playing()) wakeAt(now() + .5);
          else if (!again && fState) fState->setText("Could not measure this moment.");
        });
      }
    }
    const int ti = S->trackIndex(fEv.track);
    double lower = 0;
    int who = -1;
    if (w.ok) {
      auto tr = [&](int k) -> const song::Track& { return S->tracks[S->trackIndex(fSnap->r.tracks[k].id)]; };
      const bool clip = w.peakDb > 0;
      std::string names, big;
      int nn = 0;
      for (auto& p : w.parts) if (p.share >= .1 && nn < 4) { ++nn; names += (names.empty() ? "" : " + ") + tr(p.track).name; big += (big.empty() ? "" : ", ") + tr(p.track).name + fmt(" (%.0f %%)", p.share * 100); }
      std::string s = !clip ? "No clip here: the peak is " + fmt("%+.1f dB", w.peakDb) : (nn > 1 ? names + " add up here: " : nn ? names + " goes over here: " : "The mix goes over here: ") + fmt("%+.1f dB over 0 dBFS", w.peakDb);
      const double at = fSnap->beatAt(w.sec);
      s += " at " + fSnap->sigs.barBeat(at) + ".";
      if (!big.empty()) s += " Biggest share: " + big + ".";
      std::string neg;
      for (auto& p : w.parts) if (p.share <= -.05) neg += (neg.empty() ? "" : ", ") + tr(p.track).name;
      if (!neg.empty()) s += " Pulling the other way: " + neg + ".";
      double own = -140;
      if (ti >= 0) {
        const int k = fSnap->find(fEv.track);
        own = k >= 0 ? fSnap->per[k].outPeakDb : -140;
        s = (own > 0 ? S->tracks[ti].name + " goes over on its own here: its peak is " + fmt("%+.1f dB", own) : S->tracks[ti].name + " went over while it played; measured here on its own: " + db1(own)) + ". In the mix: " + s;
      }
      body->add<ui::Label>(s, 2, ui::Label::Ink)->lines(6);
      View* rd = body->add<View>();
      rd->row().gap(8);
      for (auto& [n, v, over] : std::vector<std::tuple<std::string, std::string, bool>>{{"Where", fSnap->sigs.barBeat(at), false}, {"Peak", fmt("%+.1f dBFS", w.peakDb), w.peakDb > 0}, {"Inter-sample", fmt("%+.1f dBTP", w.truePeakDb), w.truePeakDb > 0}}) {
        auto* t = rd->add<ui::Box>(ui::Box::Panel, 6.f, false);
        t->padding(6, 8).grow();
        t->add<ui::Label>(n, 1, ui::Label::Mut);
        auto* l = t->add<ui::Label>(v, 2, ui::Label::Ink, 600);
        if (over) l->setColor(kBad);
      }
      std::vector<PeakBars::R> rows;
      for (auto& p : w.parts) if (std::fabs(p.share) >= .005 && rows.size() < 8) rows.push_back({tr(p.track).name, tr(p.track).color, p.share});
      if (std::fabs(w.rest) >= .02) rows.push_back({"Sends, groups, master", 0xff8b8b97, w.rest});
      if (!rows.empty()) body->add<PeakBars>(rows);
      if (!clip && w.truePeakDb > 0) body->add<ui::Label>("The samples stay under 0 dBFS, but the wave between them does not: a limiter with true peak catches that.", 1, ui::Label::Mut)->lines(2);
      if (ti >= 0 && own > 0) { who = ti; lower = std::ceil((own + .5) * 10) / 10; }
      else if (clip && !w.parts.empty() && w.parts[0].share > 0) {
        who = S->trackIndex(fSnap->r.tracks[w.parts[0].track].id);
        const double g = std::clamp(1 - (w.peak - std::pow(10, -.5 / 20)) / (w.parts[0].share * w.peak), .03, 1.0);
        lower = std::ceil(std::max(-20 * std::log10(g), w.peakDb + .5) * 10) / 10;
      }
    }
    View* fx = body->add<View>();
    fx->row().wrap().gap(6);
    if (who >= 0)
      fx->add<ui::Button>("Lower " + S->tracks[who].name + " by " + fmt("%.1f dB", lower), [this, who, lower] {
        song::Song* S = songOf(fApp);
        S->setTrackNum(who, "vol", S->tracks[who].vol * std::pow(10, -lower / 20));
        fApp.arrangement()->edited(true);
        fApp.ui().notify(S->tracks[who].name + " is " + fmt("%.1f dB", lower) + " lower. Undo puts it back.", 1);
        refill();
      })->tip = "So this peak lands at -0.5 dBFS. One undo step";
    int lim = -1;
    for (size_t i = 0; i < S->masterFx.size(); ++i) if (S->masterFx[i].type == "limit") lim = (int)i;
    if (w.ok && (w.peakDb > 0 || w.truePeakDb > 0) && !(lim >= 0 && S->masterFx[lim].on))
      fx->add<ui::Button>(lim >= 0 ? "Turn the master limiter on" : "Limiter on the master", [this, lim] {
        song::Song* S = songOf(fApp);
        if (lim >= 0) S->setFxOn(-1, lim, true);
        else S->addFx(-1, "limit", {{"gain", 0}, {"ceil", -1}, {"rel", 200}, {"look", 5}, {"out", 0}});
        fApp.arrangement()->edited(true);
        fApp.ui().notify("A limiter (ceiling -1 dB) is on the master now. Undo takes it away.", 1);
        refill();
      })->tip = "Adds the Limiter at the end of the master's effects (no gain, ceiling -1 dB), or turns it on if it is there. One undo step";
    fx->add<ui::Button>("Play the moment", [this] {
      ui::ArrangeScreen* A = fApp.arrangement();
      const song::SigMap G = barsOf(fApp);
      const int bar = std::max(0, G.pos(std::max(0.0, (double)fEv.firstBeat)).bar - 1);
      const double s = G.barStart(bar), e = G.barStart(bar + 2);
      if (A->playing()) A->stop();
      songOf(fApp)->setLoop(true, s, e);
      A->edited(true);
      A->play(s);
      fApp.ui().notify("Looping " + bars(G, s, e) + ". The loop button turns it off.", 0);
    })->tip = "Loops the 2 bars around this moment and plays them";
    fx->add<ui::Button>("Where it clipped", [ap] { ap->frame().cmds.run("mix.whereClipped"); })->tip = "A small picture of the song with every place that clipped";
    fx->add<ui::Button>("Clear", [ap] { ap->frame().cmds.run("mix.clearClips"); if (Sheet* s = findSheet("niClip")) s->close(); })->tip = "Forget the clip events of this song and reset the clip lights";
  }

 private:
  std::vector<smp::ClipPlace> events() const { return fApp.samples() ? fApp.samples()->clipLog.newestFirst() : std::vector<smp::ClipPlace>(); }
  smp::ClipPlace fEv;
  MixStore::Snap fSnap;
  uint64_t fSeq = 0;
  bool fAsked = false, fTry = false;
};
}  // namespace

void openGainStaging(AppCore& app) { openWin<GainWin>(app, "niGain"); }
void openMonoLoss(AppCore& app) { openWin<MonoWin>(app, "niMono"); }
void openHighPass(AppCore& app) { openWin<HpWin>(app, "niHp"); }
void openJourney(AppCore& app, const std::string& track) { if (auto* w = openWin<JourneyWin>(app, "niJour")) w->show(track); }
void openKickBass(AppCore& app) { openWin<LabWin>(app, "niKB"); }
void openFreqMap(AppCore& app) { openWin<MapWin>(app, "niMap"); }
void openClipWhy(AppCore& app, const std::string& track) { if (auto* w = openWin<ClipWin>(app, "niClip")) w->show(track); }

void mixPlaced(AppCore& app) {
  (void)app;
  for (const char* s : {"niGain", "niMono", "niHp", "niJour", "niKB", "niMap", "niClip"}) if (Sheet* w = findSheet(s)) static_cast<MixWin*>(w)->placed();
}

}  // namespace fn::rest
