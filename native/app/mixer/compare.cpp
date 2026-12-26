// Fortuan Native: the Mixer's two mixes to compare, its own history and the notes on channels (Ilja's design of 23 Dec
// 2026; docs/native-ui/mixer.md, "Compare, Ref, history and notes").
//
// A and B. The mix that is on is the song's own mixer. The other one is kept beside it in the song (S.mxab {cur, other,
// names}), so a saved song opens with both, and a switch is one undo step. A mix is what Mix A and B always were: every
// channel's volume, pan, mute and solo, and the Master's level.
//
// The compare bar comes out under the pill, joined to the square arrow that opens it: the two mixes by name with their
// loudness, how many channels differ, Copy, Match loudness, Blind test, Switch on the bar and Keep as a version.
//   Match loudness turns the louder mix down while you listen (the engine's listening stage, behind the Master's effects
//   and the meters; never the song or an export).
//   Each mix's loudness is the Master's short-term loudness averaged while that mix played. The Master's level sits in
//   front of its effects, so a mix is only measured while nothing is turned down, unless the Master has no effect on.
//   Blind test names the pill's two buttons 1 and 2 in an order nobody knows and covers the channels.
//   Switch on the bar makes a switch wait for the next bar line while the song plays.
//
// The history is the Mixer's own list of moves (volume, pan, mute, solo, sends, effects on and off) since the song was
// opened, newest first. A click on a line puts the mixer back as it stood then, as one undo step.
//
// Nothing here owns a timer: the loudness arrives with the meters, a waiting switch is looked at when they come.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <random>

#include "arrange/arrange.h"
#include "core/safe_text.h"
#include "core/ui/materials.h"
#include "core/ui/win_tab.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPathBuilder.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "mixer/fader_looks.h"
#include "mixer/blind.h"
#include "mixer/mixer.h"
#include "mixer/pic_view.h"
#include "mixer/stage.h"
#include "mixer/strip_draw.h"
#include "scene.h"

namespace fn::ui {
using namespace strip;
using fm::Value;

namespace {
constexpr float kBarH = 30, kRowH = 24, kBarGap = 6, kItemH = 20, kTick = 12, kTickRoom = 15;  // a tick box, and how far it moves the words
constexpr SkColor kBarBg = 0xff191c21;

Value abOf(song::Song* S) { return S ? S->value().get("mxab") : Value(); }
int curOf(const Value& ab) { const Value c = ab.get("cur"); return c.isNum() && c.num() >= 0.5 ? 1 : 0; }
Value abWith(const Value& ab, const char* k, Value v) { return fm::objWith(ab.isObj() ? ab : fm::emptyObj(), fm::key(k), std::move(v)); }
double numOr(const Value& v, double d) { return v.isNum() ? v.num() : d; }
bool yes(const Value& v) { return fm::scene::truthy(v); }

std::string newId() {
  static std::mt19937_64 r{std::random_device{}()};
  std::string o;
  uint64_t v = r();
  for (int i = 0; i < 8; ++i) { o += "0123456789abcdefghijklmnopqrstuvwxyz"[v % 36]; v /= 36; }
  return o;
}

std::string lufsText(float v) {
  if (v < -90) return "-";
  char b[24];
  std::snprintf(b, sizeof b, "%.1f", v);
  return b;
}

std::string panText(double p) {
  const int n = (int)std::lround(std::fabs(p) * 50);
  if (!n) return "C";
  return std::to_string(n) + (p < 0 ? " L" : " R");
}

// A small question beside something: one line of text, Enter or OK takes it, a click beside it leaves everything as it was.
View* askLine(Window& w, const std::string& title, const std::string& initial, const std::string& hint, SkPoint at,
              std::function<void(const std::string&)> done) {
  auto box = std::make_unique<Box>(Box::Panel, 8, true);
  Box* b = box.get();
  b->padding(10).gap(6).width(276);
  b->question = true;
  b->add<Label>(title, 1, Label::Lab);
  View* row = b->add<View>();
  row->row().gap(6).alignItems(1);
  TextField* tf = row->add<TextField>(initial, hint, 206);
  Window* W = &w;
  auto self = std::make_shared<View*>(nullptr);
  auto once = std::make_shared<bool>(false);
  auto go = [W, self, once, tf, done] {
    if (*once) return;
    *once = true;
    const std::string v = tf->value();
    if (View* me = *self; me && W->hasLayer(me)) W->closeLayer(me);
    if (done) done(v);
  };
  row->add<Button>("OK", go);
  tf->onEnter = [go](const std::string&) { go(); };
  *self = w.openLayer(std::move(box), at, false, true);
  tf->focus();
  tf->selectAll();
  return *self;
}

// ---- what changed between two pictures of the mixer, as one line of the history
struct Dif { std::string text, key; bool vol = false; double db = 0; };

// a snapshot's split stereo pan: its two sides, or the whole width when it is off
struct Split { bool on; double l, r; };
Split splitIn(const Value& t) {
  const Value s = t.get("split");
  return yes(s.get("on")) ? Split{true, numOr(s.get("l"), -1), numOr(s.get("r"), 1)} : Split{false, -1, 1};
}
bool sameSplit(const Split& a, const Split& b) { return a.on == b.on && std::fabs(a.l - b.l) < 1e-6 && std::fabs(a.r - b.r) < 1e-6; }

std::vector<Dif> difs(song::Song* S, const Value& a, const Value& b) {
  std::vector<Dif> out;
  const Value A = a.get("tracks"), B = b.get("tracks");
  for (const song::Track& t : S->tracks) {
    const Value x = A.get(t.id), y = B.get(t.id);
    if (!x.isObj() || !y.isObj()) continue;
    const double v0 = numOr(x.get("vol"), 0.8), v1 = numOr(y.get("vol"), 0.8);
    if (std::fabs(v0 - v1) > 1e-6) {
      Dif d{t.name + " " + dbText(v0) + " \xE2\x86\x92 " + dbText(v1) + " dB", t.id + ":vol", true, 0};
      d.db = v0 > 0.001 && v1 > 0.001 ? 20 * std::log10(v1 / v0) : 999;
      out.push_back(std::move(d));
    }
    const double p0 = numOr(x.get("pan"), 0), p1 = numOr(y.get("pan"), 0);
    const Split q0 = splitIn(x), q1 = splitIn(y);
    auto places = [](const Split& q, double p) { return q.on ? panText(song::panSide(q.l, p)) + " / " + panText(song::panSide(q.r, p)) : panText(p); };
    if (!sameSplit(q0, q1)) out.push_back({t.name + " pan " + places(q0, p0) + " \xE2\x86\x92 " + places(q1, p1), t.id + ":pan"});
    else if (std::fabs(p0 - p1) > 1e-6) out.push_back({t.name + " pan " + panText(p0) + " \xE2\x86\x92 " + panText(p1), t.id + ":pan"});
    if (yes(x.get("mute")) != yes(y.get("mute"))) out.push_back({t.name + (yes(y.get("mute")) ? " muted" : " not muted"), t.id + ":mute"});
    if (yes(x.get("solo")) != yes(y.get("solo"))) out.push_back({t.name + (yes(y.get("solo")) ? " solo" : " solo off"), t.id + ":solo"});
    // sends: every return either side knows
    const Value s0 = x.get("sends"), s1 = y.get("sends");
    for (const song::Track& r : S->tracks) {
      if (r.kind != "return") continue;
      const double l0 = numOr(s0.get(r.id), 0), l1 = numOr(s1.get(r.id), 0);
      if (std::fabs(l0 - l1) > 1e-6)
        out.push_back({t.name + " send to " + r.name + (l1 <= 0 ? " off" : " " + std::to_string((int)std::lround(l1 * 100)) + "%"), t.id + ":sd-" + r.id});
    }
    if (!fm::equal(x.get("pre"), y.get("pre"))) out.push_back({t.name + ": a send before or after the fader", t.id + ":pre"});
    const Value f0 = x.get("fx"), f1 = y.get("fx");
    for (const song::Fx& f : t.fx) {
      const Value q0 = f0.get(f.id), q1 = f1.get(f.id);
      if (!q0.isObj() || !q1.isObj() || yes(q0.get("on")) == yes(q1.get("on"))) continue;
      const FxInfo* info = fxInfo(f.type);
      out.push_back({t.name + ": " + (info ? std::string(info->name) : f.type) + (yes(q1.get("on")) ? " on" : " off"), t.id + ":fx-" + f.id});
    }
  }
  const double m0 = numOr(a.get("master"), 0), m1 = numOr(b.get("master"), 0);
  if (std::fabs(m0 - m1) > 1e-6) {
    char t[64];
    std::snprintf(t, sizeof t, "Master %.1f \xE2\x86\x92 %.1f dB", m0, m1);
    out.push_back({t, "@master", true, m1 - m0});
  }
  return out;
}

std::string stepText(const std::vector<Dif>& d, std::string* key) {
  key->clear();
  if (d.empty()) return {};
  if (d.size() == 1) { *key = d[0].key; return d[0].text; }
  bool faders = true, same = true;
  for (const Dif& x : d) { faders &= x.vol; same &= x.vol && std::fabs(x.db - d[0].db) < 0.06; }
  if (faders) {
    char t[64];
    if (same && std::fabs(d[0].db) < 100) std::snprintf(t, sizeof t, "%d faders together %+.1f dB", (int)d.size(), d[0].db);
    else std::snprintf(t, sizeof t, "%d faders", (int)d.size());
    return t;
  }
  return d[0].text + " and " + std::to_string(d.size() - 1) + " more";
}

// ============================================================================================ the compare bar

class CompareBar : public View {
 public:
  enum Part { None, Differ, ChipA, ChipB, Copy, Match, Blind, OnBar, Keep, kParts };
  explicit CompareBar(MixerPanel* p) : fP(p) {
    height(kBarH);
    YGNodeStyleSetMargin(node(), YGEdgeTop, 4);
    YGNodeStyleSetMargin(node(), YGEdgeBottom, 2);
    YGNodeStyleSetFlexShrink(node(), 0);
  }
  std::string describe() const override { return "Compare bar"; }
  bool hitSelf(SkPoint) const override { return true; }

  SkRect rect(Part p) { lay(); return fR[p]; }
  // One row, or two where even its shortest texts are wider than the Mixer. The window's least width holds the two.
  int rowsIn(float W) const {
    if (!fP->window()) return 1;
    float w[kParts] = {};
    return widths(kLevels, w) > W - 20 ? 2 : 1;
  }
  std::string text() { lay(); return fLeft; }

  std::string differText(bool brief) const {
    if (fP->blind()) return brief ? "Blind test" : "Blind test: 1 and 2 are your two mixes, in an order you do not know";
    if (const int w = fP->mixWaiting(); w >= 0) return fP->mixName(w) + " comes at the next bar";
    const int n = fP->mixDiffer();
    if (brief) return n ? std::to_string(n) + " differ" : "The same";
    if (!n) return "A and B are the same";
    return std::to_string(n) + (n == 1 ? " channel differs" : " channels differ") + " between A and B";
  }

  void paint(SkCanvas* c, const Ctx& x) override {
    lay();
    const Theme& th = x.th;
    const SkRect b = bounds();
    // a box, so the layout check takes it as covering the arrangement's texts under the Mixer
    c->drawRRect(SkRRect::MakeRectXY(b, corner(8, kBoxR), corner(8, kBoxR)), fillP(pageC(kBarBg)));
    c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), corner(7.5f, kBoxR), corner(7.5f, kBoxR)), strokeP(pageC(kSlateLine)));
    const SkColor lab = labC(), ink = inkC();
    const float rad = corner(5, kCtlR);
    if (!fR[Differ].isEmpty()) drawTxt(c, x, fLeft, fR[Differ].left(), fR[Differ].centerY() + 3.6f, 10, fP->blind() || fP->mixWaiting() >= 0 ? ink : lab, fR[Differ].width());
    const int cur = fP->mixAB();
    Lit lit(this, c, x);
    lit.lamp(fR[cur ? ChipB : ChipA], th.accentFill);  // the chosen mix is lit
    lit.ready();
    for (int k : {0, 1}) {
      const SkRect r = fR[k ? ChipB : ChipA];
      if (r.isEmpty()) continue;
      const bool on = k == cur, wait = fP->mixWaiting() == k;
      // the mix you hear is the chosen one: solid in the accent, like every choice
      c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(on ? th.accentFill : pageC(fHover == (k ? ChipB : ChipA) ? 0xff2a2e37 : kRow)));
      lit.edge(r, rad, on);
      if (wait && !on) {
        SkPaint d = strokeP(th.accent);
        const SkScalar iv[] = {3, 2};
        d.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(iv, 2), 0));
        c->drawRRect(SkRRect::MakeRectXY(r.makeInset(.5f, .5f), rad, rad), d);
      }
      const SkRect q = SkRect::MakeXYWH(r.left() + 3, r.centerY() - 7, 14, 14);
      c->drawRRect(SkRRect::MakeRectXY(q, corner(4, kMarkR), corner(4, kMarkR)), fillP(on ? withAlpha(th.onAccent, 0.22f) : pageC(0xff3a3f4b)));
      drawTxt(c, x, k ? "B" : "A", q.centerX(), q.centerY() + 3.4f, 9.5f, on ? th.onAccent : ink, 99, true, false, true);
      float tx = q.right() + 5;
      if (fLevel < 3) {
        const std::string n = fP->mixName(k);
        drawTxt(c, x, n, tx, r.centerY() + 3.6f, 10, on ? th.onAccent : lab, fNameW[k] + 0.5f, false, false, on);
        tx += fNameW[k] + 7;
      }
      if (fLevel < 1) drawTxt(c, x, lufsText(shownLufs(k)) + " LUFS", tx, r.centerY() + 3.4f, 9, on ? th.onAccent : lab, 99, false, true);
    }
    auto button = [&](Part p, const std::string& label, bool isOn, bool toggle) {
      const SkRect r = fR[p];
      if (r.isEmpty()) return;
      c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(pageC(fHover == p ? 0xff2a2e37 : kRow)));
      lit.edge(r, rad);
      float tx = r.left() + 8;
      if (toggle) {  // a tick box, as for every on and off setting
        drawTick(c, th, SkRect::MakeXYWH(r.left() + 6, r.centerY() - kTick / 2, kTick, kTick), isOn ? 1.f : 0.f, fHover == p);
        tx += kTickRoom;
      }
      drawTxt(c, x, label, tx, r.centerY() + 3.6f, 10, isOn ? ink : lab, r.width() - (tx - r.left()) - 4);
    };
    button(Copy, fLabel[Copy], false, false);
    button(Match, fLabel[Match], fP->matchOn(), true);
    button(Blind, fLabel[Blind], fP->blind(), true);
    button(OnBar, fLabel[OnBar], fP->onBar(), true);
    button(Keep, fLabel[Keep], false, false);
  }

  Part at(SkPoint p) {
    lay();
    for (int i = Differ; i < kParts; ++i) if (!fR[i].isEmpty() && fR[i].contains(p.x(), p.y())) return (Part)i;
    return None;
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind != PointerEvent::Down) return true;
    const Part part = at(p);
    const SkRect w = winRect();
    const SkPoint win{w.left() + p.x(), w.bottom() + 4};
    MixerPanel* P = fP;
    if (part == ChipA || part == ChipB) {
      const int k = part == ChipB;
      if (e.button == 1 || e.clicks >= 2) {  // its name
        if (!window()) return true;
        P->lastLayer = askLine(*window(), k ? "Name of mix B" : "Name of mix A", P->mixName(k), k ? "Mix B" : "Mix A", win,
                               [P, k](const std::string& n) { P->setMixName(k, n); });
        return true;
      }
      P->pickMix(k);
      return true;
    }
    if (e.button != 0) return true;
    switch (part) {
      case Copy: P->copyMix(); break;
      case Match: P->setMatch(!P->matchOn()); break;
      case Blind: P->setBlind(!P->blind()); break;
      case OnBar: P->setOnBar(!P->onBar()); break;
      case Keep: P->askVersion(); break;
      default: break;
    }
    return true;
  }

  std::string hintAt(SkPoint p) const override {
    switch (const_cast<CompareBar*>(this)->at(p)) {
      case Differ: return "How many channels stand differently in the two mixes: volume, pan, mute or solo (the Master counts as one)";
      case ChipA: case ChipB: return "Click: this mix on. Double-click: give it a name. Its loudness is measured while it plays.";
      case Copy: return "Copy the mix that is on into the other one: both are the same again";
      case Match: {
        char t[160];
        if (fP->matchOn() && !fP->matchCan()) std::snprintf(t, sizeof t, "Match loudness cannot turn anything down while Bit perfect is on (Settings, Audio)");
        else if (fP->matchDb() < -0.04f && !fP->blind()) std::snprintf(t, sizeof t, "Match loudness: the mix that is on is the louder one and plays %.1f dB quieter, only while you listen", -fP->matchDb());
        else std::snprintf(t, sizeof t, "Match loudness: the louder mix is turned down while you listen, so louder does not win. The song and exports stay as they are.");
        return t;
      }
      case Blind: return "Blind test: A and B become 1 and 2 in an order you do not know, and the channels are covered. Switch it off to see which was which.";
      case OnBar: return "Switch on the bar: while the song plays, a switch waits for the next bar line";
      case Keep: return "Keep the mix that is on as a version (a snapshot in the Mixer's menu)";
      default: return {};
    }
  }
  std::string helpAt(SkPoint p, SkRect* area) const override {
    const Part q = const_cast<CompareBar*>(this)->at(p);
    if (area && q != None) *area = fR[q];
    return hintAt(p);
  }

  void hoverChanged() override {
    if (hovered() && window()) window()->watchPointer(this);
    else setHover(None);
  }
  void pointerAt(SkPoint win) override {
    const SkRect w = winRect();
    setHover(w.contains(win.x(), win.y()) ? at({(win.x() - w.left()) / winScale(), (win.y() - w.top()) / winScale()}) : None);
  }

 private:
  void setHover(Part p) {
    if (p == Differ) p = None;
    if (p == fHover) return;
    for (Part q : {fHover, p}) if (q != None) invalidate(fR[q].makeOutset(1, 1));
    fHover = p;
  }
  float shownLufs(int k) const { const float v = fP->mixLufs(k); return v < -90 ? v : std::round(v * 10) / 10; }

  // where the parts stand: from the right end to the left, with as much text as the width holds
  void lay() {
    if (!window()) return;
    const float W = bounds().width();
    const bool blind = fP->blind();
    std::string sig = std::to_string(W) + (blind ? "b" : "-") + fP->mixName(0) + "|" + fP->mixName(1) + "|" + std::to_string(fP->mixAB()) + "|" +
                      std::to_string(fP->mixWaiting()) + "|" + std::to_string(fP->mixDiffer()) + "|" + lufsText(shownLufs(0)) + lufsText(shownLufs(1));
    if (sig == fSig) return;
    fSig = std::move(sig);
    SkFont f = window()->text().ui();
    f.setSize(10);
    auto tw = [&](const std::string& s) { return utf8::width(f, s); };
    const float room = W - 20, gap = kBarGap;
    float w[kParts] = {};
    fLevel = 0;
    while (fLevel < kLevels && widths(fLevel, w) > room) ++fLevel;
    const float all = widths(fLevel, w);
    for (int p = 0; p < kParts; ++p) { fR[p] = SkRect::MakeEmpty(); fLabel[p] = words(p, fLevel); }
    for (int k : {0, 1}) fNameW[k] = nameWide(k);
    if (all > room) {  // two rows: the mixes with what is done to them, then how they are compared
      float x = 10;
      for (Part p : {ChipA, ChipB, Copy, Keep}) if (w[p] > 0) { fR[p] = SkRect::MakeXYWH(x, 5, w[p], kItemH); x += w[p] + gap; }
      x = 10;
      for (Part p : {Match, Blind, OnBar}) if (w[p] > 0) { fR[p] = SkRect::MakeXYWH(x, 5 + kRowH, w[p], kItemH); x += w[p] + gap; }
      fLeft.clear();
      return;
    }
    const float y = std::round((kBarH - kItemH) / 2);
    float x1 = W - 10;
    for (int p = kParts - 1; p >= ChipA; --p) {
      if (w[p] <= 0) continue;
      fR[p] = SkRect::MakeXYWH(x1 - w[p], y, w[p], kItemH);
      x1 -= w[p] + gap;
    }
    // what is left at the left end tells how the two mixes differ
    const float left = room - all - 12;
    fLeft = differText(false);
    if (tw(fLeft) > left) fLeft = differText(true);
    if (tw(fLeft) > left && !blind) fLeft.clear();
    if (!fLeft.empty() && left > 20) fR[Differ] = SkRect::MakeXYWH(10, y, std::min(left, tw(fLeft) + 2), kItemH);
  }

  static constexpr int kLevels = 3;  // the texts get shorter in this many steps
  const char* words(int p, int level) const {
    const bool cur = fP->mixAB();
    const char* const longs[kParts] = {"", "", "", "", cur ? "Copy B to A" : "Copy A to B", "Match loudness", "Blind test", "Switch on the bar", "Keep as a version\xE2\x80\xA6"};
    const char* const shorts[kParts] = {"", "", "", "", "Copy", "Match", "Blind", "On the bar", "Keep\xE2\x80\xA6"};
    return level < 2 ? longs[p] : shorts[p];
  }
  float nameWide(int k) const {
    SkFont f = fP->window()->text().ui();
    f.setSize(10);
    f.setEmbolden(k == fP->mixAB());
    return std::min(110.f, utf8::width(f, fP->mixName(k)));
  }
  float widths(int level, float* w) const {  // each part's width, returned: all in one row
    SkFont f = fP->window()->text().ui(), fmono = fP->window()->text().mono();
    f.setSize(10);
    fmono.setSize(9);
    float sum = 0;
    for (int p = ChipA; p < kParts; ++p) {
      w[p] = 0;
      if (fP->blind() && (p == ChipA || p == ChipB || p == Copy || p == Keep)) continue;
      if (p == ChipA || p == ChipB) {
        const int k = p == ChipB;
        w[p] = 3 + 14 + (level < 3 ? 5 + nameWide(k) : 0) + (level < 1 ? 7 + utf8::width(fmono, lufsText(shownLufs(k)) + " LUFS") : 0) + 7;
      } else w[p] = utf8::width(f, words(p, level)) + 16 + (p == Copy || p == Keep ? 0 : kTickRoom);
      sum += w[p] + kBarGap;
    }
    return sum - kBarGap;
  }

  MixerPanel* fP;
  SkRect fR[kParts] = {};
  std::string fLabel[kParts], fLeft, fSig;
  float fNameW[2] = {0, 0};
  int fLevel = 0;
  Part fHover = None;
};

// What stands in the channels' place during a blind test.
class BlindCover : public View {
 public:
  explicit BlindCover(MixerPanel*) { grow(); }
  std::string describe() const override { return "Blind test"; }
  bool hitSelf(SkPoint) const override { return true; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect b = bounds();
    c->drawRect(b, fillP(pageC(kSlate)));
    const SkColor ink = inkC(), lab = labC();
    const float cy = b.centerY();
    drawTxt(c, x, "Blind test", b.centerX(), cy - 16, 15, ink, b.width() - 20, true, false, true);
    drawTxt(c, x, "1 and 2 on the pill are your two mixes, in an order you do not know.", b.centerX(), cy + 4, 11, lab, b.width() - 20, true);
    drawTxt(c, x, "Listen, decide, then switch Blind test off: it tells you which was which.", b.centerX(), cy + 20, 11, lab, b.width() - 20, true);
  }
};

// ---- the history's window: newest first, the line the mixer stands at is lit, later ones (undone) are pale
class HistoryPop;
class HistRow : public View {
 public:
  HistRow(MixerPanel* p, HistoryPop* pop, int i) : fP(p), fPop(pop), fI(i) { height(22); cursor = Cursor::Point; }
  std::string describe() const override { return fI < (int)fP->history().size() ? fP->history()[fI].text : std::string(); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (fI >= (int)fP->history().size()) return;
    const SkRect b = bounds();
    const bool on = fI == fP->historyAt(), later = fI > fP->historyAt();
    const float rad = corner(5, kCtlR);
    if (on) c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(x.th.accentFill));
    else if (hovered()) c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(pageC(kRow)));
    drawTxt(c, x, fP->history()[fI].text, b.left() + 8, b.centerY() + 3.8f, 11, withAlpha(on ? x.th.onAccent : labC(), later ? 0.5f : 1.f), b.width() - 16);
  }
  bool pointer(const PointerEvent& e, SkPoint) override;

 private:
  MixerPanel* fP;
  HistoryPop* fPop;
  int fI;
};

class HistoryPop : public Box {
 public:
  static constexpr int kShown = 14;
  explicit HistoryPop(MixerPanel* p) : Box(Box::Panel, 10, true), fP(p) {
    padding(10).gap(1).width(256);
    question = true;
    fill();
  }
  ~HistoryPop() override { if (View::alive(fP)) fP->popGone(this); }
  std::string describe() const override { return "Mixer history"; }
  void fill() {
    clearChildren();
    add<Label>("Mixer history", 1, Label::Lab, 600);
    add<View>()->height(4);
    const int n = (int)fP->history().size();
    for (int i = n - 1; i >= std::max(0, n - kShown); --i) add<HistRow>(fP, this, i);
    add<View>()->height(5);
    Label* hint = add<Label>(n > 1 ? "Click a line to go back to it. Only Mixer moves are in here."
                                   : "Nothing moved yet. Every move on the Mixer becomes a line here.", 1, Label::Lab);
    hint->lines(2);
    relayout();
  }
  void rows() { for (const auto& k : children()) k->invalidate(); }

 private:
  MixerPanel* fP;
};

bool HistRow::pointer(const PointerEvent& e, SkPoint) {
  if (e.kind == PointerEvent::Down && e.button == 0) {
    fP->historyGo(fI);
    fPop->rows();
  }
  return true;
}
}  // namespace

std::unique_ptr<View> makeCompareBar(MixerPanel* p) { return std::make_unique<CompareBar>(p); }
std::unique_ptr<View> makeBlindCover(MixerPanel* p) { return std::make_unique<BlindCover>(p); }

// ============================================================================================ the two mixes

int MixerPanel::mixAB() const { return curOf(abOf(song())); }

std::string MixerPanel::mixName(int k) const {
  const Value n = abOf(song()).get("names");
  if (n.size() == 2 && n.at(k).isStr() && !n.at(k).str().empty()) return std::string(n.at(k).str());
  return k ? "Mix B" : "Mix A";
}

void MixerPanel::setMixName(int k, const std::string& name) {
  song::Song* S = song();
  if (!S) return;
  std::string n[2] = {mixName(0), mixName(1)};
  n[k] = utf8::cut(name, 40);
  if (n[0] == "Mix A") n[0].clear();
  if (n[1] == "Mix B") n[1].clear();
  S->label("Name of the mix");
  S->setSongKey("mxab", abWith(abOf(S), "names", fm::makeArr({Value::str(n[0]), Value::str(n[1])})));
  commit(false);
  compareChanged();
}

float MixerPanel::mixLufs(int k) const { return fMixW[k] > 0 ? (float)(10 * std::log10(std::max(fMixPow[k], 1e-12))) : -99.f; }

int MixerPanel::mixDiffer() const {
  song::Song* S = song();
  if (!S) return 0;
  const Value o = abOf(S).get("other");
  if (!o.isObj()) return 0;
  const Value T = o.get("tracks");
  int n = 0;
  for (const song::Track& t : S->tracks) {
    const Value r = T.get(t.id);
    if (!r.isObj()) continue;
    if (std::fabs(numOr(r.get("vol"), 0.8) - t.vol) > 1e-6 || std::fabs(numOr(r.get("pan"), 0) - t.pan) > 1e-6 || !sameSplit(splitIn(r), t.split ? Split{true, t.panL, t.panR} : Split{false, -1, 1}) || yes(r.get("mute")) != t.mute || yes(r.get("solo")) != t.solo) ++n;
  }
  if (o.get("master").isNum() && std::fabs(o.get("master").num() - S->masterDb) > 1e-6) ++n;
  return n;
}

void MixerPanel::compareChanged() {
  fMixSeen = mixAB();
  fDifferSeen = mixDiffer();
  for (Button* b : fMixBtn) if (b) b->invalidate();
  if (fCmpBtn) fCmpBtn->invalidate();
  if (fCmpBar && fCmpOpen) fCmpBar->invalidate();
  settingsFollow();
}

void MixerPanel::doSwitch(int to) {
  song::Song* S = song();
  fWaitMix = -1;
  if (!S || to == mixAB()) { compareChanged(); return; }
  noteStep(nullptr, true);  // the history has the mixer as it stood before: a first switch in a song just opened is a line too
  mixHeardLook();
  const Value ab = abOf(S), now = mixCapture(S);
  const Value other = ab.get("other").isObj() ? ab.get("other") : now;  // the first time, B starts as a copy of A
  Value next = abWith(abWith(ab, "cur", Value::num(to)), "other", now);
  S->label(fBlind ? "Switch mix" : to ? "Mix B" : "Mix A");
  S->recallMix(other.get("tracks"), other.get("master"), true, true, true, false, false, "mxab", next);
  fMixSince = -1;  // the loudness looks back three seconds: this mix is measured once only it is in there
  fHistBusy = true;  // one line for the switch, not one for what it moved
  commit(true);
  fHistBusy = false;
  if (onRecall) onRecall();
  fMixOtherOf = abOf(S).get("other");  // the mix that was on is the other one now, with the loudness it was heard at
  fMixCurOf = to;
  noteStep(fBlind ? "Mix switched" : to ? "Mix B on" : "Mix A on");
  valuesChanged();
  compareChanged();
  mixLoudnessIn(-99, fS->playing());  // the match for the mix that is on now, before the next meter comes
  if (window() && !fBlind) window()->notify(mixName(to) + " is on", 0);
}

void MixerPanel::switchMix(int to) { doSwitch(to); }

void MixerPanel::pickMix(int pos) {
  song::Song* S = song();
  if (!S || pos < 0 || pos > 1) return;
  const int to = fBlind ? blindMix(pos) : pos;
  if (to == mixAB()) {  // the one that is on: a switch that waits is called off
    if (fWaitMix >= 0) { fWaitMix = -1; compareChanged(); }
    return;
  }
  if (fOnBar && fS->playing()) {
    fWaitMix = to;
    fWaitLast = fS->playBeat();
    fWaitBeat = S->sigs.barEnd(fWaitLast + 1e-3);
    compareChanged();
    if (window()) window()->notify((fBlind ? std::string(pos ? "2" : "1") : mixName(to)) + " comes at the next bar", 0);
    return;
  }
  doSwitch(to);
}

// Called where the song may have changed under the Mixer (an undo, a redo, another song) and before a copy.
void MixerPanel::mixHeardLook() {
  song::Song* S = song();
  const Value other = abOf(S).get("other");
  const int cur = mixAB();
  bool changed = false;
  if (S != fMixSong) {  // another song: nothing of it was heard yet
    changed = fMixW[0] > 0 || fMixW[1] > 0;
    fMixSong = S;
    fMixPow[0] = fMixPow[1] = fMixW[0] = fMixW[1] = 0;
    fMixKept.clear();
  } else if (cur == fMixCurOf && !other.sameNode(fMixOtherOf) && !fm::equal(other, fMixOtherOf)) {
    // the same mix is on and the other one holds something else: not a switch, the stored mix was written
    double pow = 0, w = 0;
    for (auto it = fMixKept.rbegin(); it != fMixKept.rend(); ++it)
      if (fm::equal(it->of, other)) { pow = it->pow; w = it->w; break; }
    changed = pow != fMixPow[1 - cur] || w != fMixW[1 - cur];
    fMixPow[1 - cur] = pow;
    fMixW[1 - cur] = w;
  }
  fMixOtherOf = other;
  fMixCurOf = cur;
  if (changed && fCmpBar) fCmpBar->invalidate();
}

void MixerPanel::copyMix() {
  song::Song* S = song();
  if (!S) return;
  const int cur = mixAB();
  mixHeardLook();
  fMixKept.push_back({abOf(S).get("other"), fMixPow[1 - cur], fMixW[1 - cur]});  // an undo of the copy brings this mix and its loudness back
  S->label(cur ? "Copy mix B to A" : "Copy mix A to B");
  S->setSongKey("mxab", abWith(abWith(abOf(S), "cur", Value::num(cur)), "other", mixCapture(S)));
  fMixPow[1 - cur] = fMixPow[cur];
  fMixW[1 - cur] = fMixW[cur];
  fMixOtherOf = abOf(S).get("other");
  fMixKept.push_back({fMixOtherOf, fMixPow[cur], fMixW[cur]});  // and a redo this one
  if (fMixKept.size() > 8) fMixKept.erase(fMixKept.begin(), fMixKept.end() - 8);
  commit(false);
  compareChanged();
  if (window()) window()->notify(cur ? "Copied B to A" : "Copied A to B", 1);
}

void MixerPanel::setCompare(bool open) {
  if (open == fCmpOpen || !fCmpBar) return;
  fCmpOpen = open;
  fCmpBar->setHidden(!open);
  if (!open && fBlind) setBlind(false);  // the test ends with the bar: what was which is said
  placeAll();
  compareChanged();
  if (window()) window()->invalidateAll();
}

void MixerPanel::setMatch(bool on) {
  if (on == fMatch) return;
  fMatch = on;
  mixLoudnessIn(-99, fS->playing());
  compareChanged();
}

float MixerPanel::matchDb() const { return fMatchCan ? fMatchDb : 0; }

void MixerPanel::setOnBar(bool on) {
  fOnBar = on;
  if (!on && fWaitMix >= 0) doSwitch(fWaitMix);  // what was waiting comes now
  compareChanged();
}

void MixerPanel::setBlind(bool on) {
  if (on == fBlind) return;
  if (on) {
    static std::mt19937 rng{std::random_device{}()};
    fBlindSwap = (rng() & 1) != 0;
    fBlind = true;
    fStage->close();  // the room's test sound stops, its picture is covered
    closeSettings();  // it names the mix that is on
    if (window() && fHistPop && window()->hasLayer(fHistPop)) window()->closeLayer(fHistPop);
    if (window()) window()->notify("Blind test: 1 and 2 are your two mixes. Switch it off to see which was which.", 0);
  } else {
    fBlind = false;
    if (window()) window()->notify("1 was " + mixName(blindMix(0)) + ", 2 was " + mixName(blindMix(1)) + ". " + mixName(mixAB()) + " is on.", 1);
  }
  for (int k : {0, 1})  // the tips name the mixes: not while 1 and 2 stand for them in an order nobody knows
    if (fMixBtn[k])
      fMixBtn[k]->tip = fBlind ? "One of your two mixes. Switch the Blind test off to see which one it was."
                        : k ? "Mix B: a second mix of the same song (volume, pan, mute, solo). The mix you leave keeps its settings."
                            : "Mix A: the first of two mixes to compare (volume, pan, mute, solo). The mix you leave keeps its settings.";
  mixHiddenFlag() = fBlind;  // the track headers, the strip beside the devices and the clips of muted tracks (mixer/blind.h)
  if (fS->headers()) fS->headers()->placeMeters();
  if (onBlind) onBlind(fBlind);
  if (!fBlind) fS->mixerFadersSync();
  if (fBody) fBody->setHidden(fBlind);
  if (fBlindView) fBlindView->setHidden(!fBlind);
  placeAll();
  compareChanged();
  if (window()) window()->invalidateAll();
}

// From the Master's meter: each mix's loudness while it plays, and how far the louder one is turned down. The turn-down is
// the engine's listening stage (AppCore::sendListen, "trim"): behind the Master's effects and behind the meters, so the
// mix sounds the same only quieter, the measuring never sees it, and the song and exports stay as they are.
void MixerPanel::mixLoudnessIn(float ls, bool playing) {
  song::Song* S = song();
  if (!S || !window()) return;
  if (S != fMixSong) mixHeardLook();  // another song: its mixes were not heard yet
  const double t = now();
  if (!playing || fRefShown) fMixSince = -1;
  else if (fMixSince < 0) fMixSince = t;
  const int k = mixAB();
  const double dt = std::clamp(t - fMixT, 0.0, 0.25);
  fMixT = t;
  if (fMixSince >= 0 && t - fMixSince >= 3.2 && ls > -60 && dt > 0) {
    const double p = std::pow(10.0, ls / 10.0), n = std::min(fMixW[k], 10.0);  // about the last ten seconds
    const long was = std::lround(mixLufs(k) * 10);
    fMixPow[k] = (fMixPow[k] * n + p * dt) / (n + dt);
    fMixW[k] = n + dt;
    if (fCmpOpen && fCmpBar && was != std::lround(mixLufs(k) * 10)) fCmpBar->invalidate();
  }
  float want = 0;
  if (fMatch && !fRefShown && fMixW[0] > 0 && fMixW[1] > 0) {  // the reference has its own matching
    const float d = mixLufs(k) - mixLufs(1 - k);
    if (d > 0) want = -std::min(12.f, std::round(d * 10) / 10);
  }
  if (std::fabs(want - fMatchDb) >= 0.05f) {
    fMatchDb = want;
    fMatchCan = !sendListen || sendListen();
    if (fCmpOpen && fCmpBar) fCmpBar->invalidate();
  }
}

void MixerPanel::keepVersion(const std::string& name) {
  song::Song* S = song();
  if (!S) return;
  const Value L = S->value().get("snaps");
  std::vector<Value> xs;
  for (size_t i = 0; i < L.size(); ++i) xs.push_back(L.at(i));
  const std::string n = name.empty() ? mixName(mixAB()) : utf8::cut(name, 60);
  fm::ObjBuilder b;
  b.set(fm::key("id"), Value::str(newId()));
  b.set(fm::key("name"), Value::str(n));
  b.set(fm::key("at"), Value::num(std::round(std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count() * 1000)));
  b.set(fm::key("d"), mixCapture(S));
  xs.push_back(b.build());
  S->label("Keep the mix as a version");
  S->setSongKey("snaps", fm::makeArr(std::move(xs)));
  commit(false);
  if (window()) window()->notify("Kept as the version \xE2\x80\x9C" + n + "\xE2\x80\x9D (Mixer menu, Snapshots)", 1);
}

void MixerPanel::askVersion() {
  if (!window() || !song()) return;
  const SkRect r = compareRect("keep");
  lastLayer = askLine(*window(), "Keep as a version", mixName(mixAB()), "Name of the version", {std::max(8.f, r.right() - 276), r.bottom() + 6},
                      [this](const std::string& n) { keepVersion(n); });
}

float MixerPanel::compareTakes() const {
  if (!fCmpOpen || !fCmpBar) return 0;
  auto* bar = static_cast<CompareBar*>(fCmpBar);
  const float h = kBarH + (bar->rowsIn(panelWidth() - 10) - 1) * kRowH;  // the window's padding is 5 on both sides
  if (YGNodeStyleGetHeight(bar->node()).value != h) bar->height(h);
  return h + 6;
}

SkRect MixerPanel::compareRect(const char* part) const {
  if (!fCmpBar || !fCmpOpen) return SkRect::MakeEmpty();
  auto* bar = static_cast<CompareBar*>(fCmpBar);
  const std::string p = part;
  const CompareBar::Part q = p == "a" ? CompareBar::ChipA : p == "b" ? CompareBar::ChipB : p == "copy" ? CompareBar::Copy : p == "match" ? CompareBar::Match
                             : p == "blind" ? CompareBar::Blind : p == "bar" ? CompareBar::OnBar : p == "keep" ? CompareBar::Keep : CompareBar::Differ;
  const SkRect r = bar->rect(q), w = bar->winRect();
  const float s = bar->winScale();
  return r.isEmpty() ? r : SkRect::MakeXYWH(w.left() + r.left() * s, w.top() + r.top() * s, r.width() * s, r.height() * s);
}

std::string MixerPanel::compareText() const { return fCmpBar ? static_cast<CompareBar*>(fCmpBar)->differText(false) : std::string(); }

// ============================================================================================ Ref

void MixerPanel::refChanged() {
  const bool on = fS->refIsOn && fS->refIsOn();
  if (on == fRefShown) return;
  fRefShown = on;
  if (fRefBtn) fRefBtn->invalidate();
  valuesChanged();
}

// ============================================================================================ the history

void MixerPanel::noteStep(const char* what, bool outside) {
  song::Song* S = song();
  if (!S || fHistBusy) return;
  const Value now = mixCapture(S, false);
  bool fresh = fHist.empty() || fHistSong != S;
  if (!fresh) {  // another song in the same place: none of its channels was in the last picture
    const Value T = fHist[fHistAt].mix.get("tracks");
    bool any = S->tracks.empty();
    for (const song::Track& t : S->tracks) any |= T.get(t.id).isObj();
    fresh = !any;
  }
  const double at = window() ? this->now() : 0;
  if (fresh) {
    fHist.clear();
    fHist.push_back({"The mixer as it was", now, "", at});
    fHistAt = 0;
    fHistSong = S;
  } else {
    std::string key;
    const std::string found = stepText(difs(S, fHist[fHistAt].mix, now), &key);
    // nothing the history follows has moved: no line, unless the step has a name of its own (a switch to a mix that still
    // equals the other one, as B does right after a song is opened)
    if (found.empty() && !what) return;
    if (outside) {  // an undo or a redo may have brought back a state the history knows: it stands there and loses no line
      for (int d = 1; d < (int)fHist.size(); ++d)
        for (int j : {fHistAt - d, fHistAt + d}) {
          if (j < 0 || j >= (int)fHist.size()) continue;
          std::string k2;
          if (!stepText(difs(S, fHist[j].mix, now), &k2).empty()) continue;
          fHistAt = j;
          if (fHistPop && window() && window()->hasLayer(fHistPop)) static_cast<HistoryPop*>(fHistPop)->fill();
          return;
        }
    }
    fHist.resize(fHistAt + 1);
    // the wheel, or the same control again within a second: one line that says where it came from and where it stands
    Step& last = fHist.back();
    if (!what && !key.empty() && key == last.key && at - last.at < 1.0 && fHistAt >= 1) {
      std::string k2;
      const std::string all = stepText(difs(S, fHist[fHistAt - 1].mix, now), &k2);
      if (all.empty()) { fHist.pop_back(); --fHistAt; }  // back where it was: no line
      else { last.text = all; last.mix = now; last.at = at; }
    } else {
      fHist.push_back({what ? std::string(what) : found, now, what ? std::string() : key, at});
      if (fHist.size() > 80) fHist.erase(fHist.begin());
      fHistAt = (int)fHist.size() - 1;
    }
  }
  if (fHistPop && window() && window()->hasLayer(fHistPop)) static_cast<HistoryPop*>(fHistPop)->fill();
}

void MixerPanel::historyGo(int i) {
  song::Song* S = song();
  if (!S || i < 0 || i >= (int)fHist.size() || i == fHistAt) return;
  const Value d = fHist[i].mix;
  fHistBusy = true;  // going back is not a new line
  S->label("Mixer history");
  S->recallMix(d.get("tracks"), d.get("master"), true, true, true, true, true);
  fHistAt = i;
  commit(true);
  if (onRecall) onRecall();
  valuesChanged();
  fHistBusy = false;
}

View* MixerPanel::openHistory(SkPoint at) {
  if (!window()) return nullptr;
  if (fHistPop && window()->hasLayer(fHistPop)) { window()->closeLayer(fHistPop); fHistPop = nullptr; return nullptr; }
  if (fHist.empty()) noteStep();
  fHistPop = window()->openLayer(std::make_unique<HistoryPop>(this), at, false, true);
  lastLayer = fHistPop;
  return fHistPop;
}

// ============================================================================================ notes

void MixerPanel::editNote(int track, const SkPoint* at) {
  song::Song* S = song();
  if (!S || !window() || track < 0 || track >= (int)S->tracks.size() || track >= (int)fStrips.size()) return;
  const std::string id = S->tracks[track].id, name = S->tracks[track].name;
  const SkRect w = fStrips[track]->winRect(), n = fStrips[track]->noteRect();
  fTextPop = askLine(*window(), "Note on " + name, S->tracks[track].note, "A note to yourself", at ? *at : SkPoint{w.left() + n.left(), w.top() + n.bottom() + 4},
                     [this, id, name](const std::string& text) {
                       song::Song* S = song();
                       const int i = S ? S->trackIndex(id) : -1;
                       if (i < 0 || S->tracks[i].note == text) return;
                       S->label("Note on " + name);
                       S->setNote(i, utf8::cut(text, 160));
                       commit(false);
                     });
  lastLayer = fTextPop;
}

View* MixerPanel::notePop() const { return fTextPop && window() && window()->hasLayer(fTextPop) ? fTextPop : nullptr; }

}  // namespace fn::ui
