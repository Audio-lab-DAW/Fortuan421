// Fortuan Native: the metronome's menu (Ilja, 24 Dec 2026). A right-click on the metronome opens it over the button:
// first only what is used every day (on, volume, sound, count-in, tap tempo). "Advanced" opens two more columns beside
// it with everything else, in small groups: when it clicks, the count-in, the beat with its accents, tap tempo; the
// levels and practice. The menu is as tall as before and only grows to the right, so the everyday part never moves.
// The settings and the sounds are in cmds/metronome.h; the same settings stand in Settings > Record and MIDI.
//
// Cost: nothing here has a clock. A tap flashes the pad for a quarter of a second, the second column fades in once;
// at rest the menu asks for no frame.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/draw_util.h"
#include "core/safe_text.h"
#include "core/ui/anim.h"
#include "core/ui/widgets.h"

namespace fn::ui {
namespace {
constexpr float kPad = 12, kGap = 6, kEasy = 264, kCol = 268, kBetween = 17, kMore = 2 * kCol + kBetween;

// a column that adds up its own height, so the menu is placed before anything is laid out
struct Col {
  View* v;
  float h = 0;
  int n = 0;
  explicit Col(View* x) : v(x) { v->gap(kGap); }
  template <class T, class... A>
  T* add(float rowH, A&&... a) {
    T* t = v->add<T>(std::forward<A>(a)...);
    t->height(rowH);
    h += rowH + (n++ ? kGap : 0);
    return t;
  }
};

// a tick box with its words: a press anywhere on the row turns it
class TickRow : public View {
 public:
  TickRow(std::string words, bool on, std::function<void(bool)> change, int weight = 400) : fChange(std::move(change)) {
    row().alignItems(1).gap(6);
    cursor = Cursor::Point;
    fBox = add<Toggle>(on, [this](bool v) { if (fChange) fChange(v); });
    fWords = add<Label>(std::move(words), 2, Label::Ink, weight);
    fWords->oneLine();
  }
  void set(bool on) { fBox->setOn(on); }
  bool on() const { return fBox->on(); }
  std::string describe() const override { return fWords->text(); }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Down) return true;
    if (e.kind == PointerEvent::Up && hovered()) { fBox->setOn(!fBox->on()); if (fChange) fChange(fBox->on()); }
    return true;
  }

 private:
  std::function<void(bool)> fChange;
  Toggle* fBox;
  Label* fWords;
};

// Tap tempo: every press is a tap. The pad flashes, and from the second tap on it shows the tempo the taps gave.
class TapPad : public View {
 public:
  explicit TapPad(ArrangeScreen* s) : fS(s) {
    cursor = Cursor::Point;
    tip = "Tap tempo: click here in time with the music. From the second tap on the song takes that tempo";
    cmd = "transport.tapTempo";
    fFlash.end();
  }
  std::string describe() const override { return "Tap tempo"; }
  const std::string& read() const { return fRead; }
  // one tap (a press here, the key, a controller): the command sets the tempo and tells the pad what it became
  void tap() { if (fS->runCmd) fS->runCmd("transport.tapTempo"); }
  void tapped(double bpm) {
    char b[32];
    if (bpm > 0) std::snprintf(b, sizeof b, std::fabs(bpm - std::round(bpm)) < 0.05 ? "%.0f BPM" : "%.1f BPM", bpm);
    fRead = bpm > 0 ? b : kAgain;
    fFlash.w.jump(1);
    fFlash.to = 1;
    fFlash.aim(0, 0.25);
    animate();
    wakeAt(now() + 3.1);  // after a pause the next tap starts anew: the pad says so
    invalidate();
  }
  void wake(double) override {
    if (fS->metro.taps && fS->metro.taps() > 0) return;
    if (!fRead.empty()) { fRead.clear(); invalidate(); }
  }
  bool tick(double now) override {
    const bool go = fFlash.step(now);
    invalidate();
    return go;
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.button != 0) return false;
    if (e.kind == PointerEvent::Down) tap();
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    const float k = fFlash.at(x.now), rad = ctlCorner(3);
    c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), fillP(mix(t.accentFill, hovered() ? t.panel2 : t.strip, k)));
    const SkColor ink = mix(t.onAccent, t.ink, k), quiet = mix(t.onAccent, t.lab, k);
    // two lines in the middle: the tempo the taps gave (before that its name), and what to do
    const bool got = !fRead.empty() && fRead != kAgain;
    const std::string& big = got ? fRead : kName;
    const std::string& small = got ? kName : fRead.empty() ? kIdle : fRead;
    SkFont f = x.text.inter(600, got ? t.fs4 : t.fs3), g = x.text.inter(400, t.fs1);
    const float mid = b.centerY();
    utf8::draw(c, big, b.centerX() - utf8::width(f, big) / 2, mid - 3, f, fillP(ink));
    utf8::draw(c, small, b.centerX() - utf8::width(g, small) / 2, mid + 3 + g.getSize(), g, fillP(quiet));
  }

 private:
  inline static const std::string kName = "Tap tempo", kIdle = "Click here in time with the music", kAgain = "Tap again";
  ArrangeScreen* fS;
  std::string fRead;
  Glide fFlash;
};

// The beats of a bar, one block each: how tall it stands is how loud it clicks. A click turns a beat on to the next of
// accent, beat, soft and silent; a right-click brings the usual bar back. It shows the bar at the playhead, and what is
// set belongs to bars of that kind (4/4, 7/8...).
class BeatRow : public View {
 public:
  BeatRow(ArrangeScreen* s, float nameW) : fS(s), fNameW(nameW) {
    cursor = Cursor::Point;
    tip = "The beats of a bar. Click a beat: accent, beat, soft, silent. Right-click: the usual accents. Each time signature keeps its own";
    sync();
  }
  std::string describe() const override { return "Accents"; }
  const std::string& levels() const { return fLv; }
  int beats() const { return fN; }
  void sync() {
    int n = 4, d = 4;
    if (const song::Song* g = fS->song()) { const song::SigPt& q = g->sigs.at(std::max(0.0, fS->playing() ? fS->beatNow() : fS->cursor())); n = q.n; d = q.d; }
    std::string lv = fS->metro.levels ? fS->metro.levels(n, d) : std::string();
    if ((int)lv.size() != n) { lv.assign((size_t)std::max(1, n), '1'); lv[0] = '2'; }
    if (n == fN && d == fD && lv == fLv) return;
    fN = n; fD = d; fLv = lv;
    invalidate();
  }
  SkRect cell(int i) const {
    const SkRect b = bounds();
    const float l = fNameW + 8, e = b.right() - kTag, w = (e - l - 2 * (fN - 1)) / std::max(1, fN);
    return SkRect::MakeXYWH(l + i * (w + 2), 0, std::max(2.f, w), b.height());
  }
  int at(SkPoint p) const {
    for (int i = 0; i < fN; ++i) { const SkRect r = cell(i); if (p.x() >= r.left() - 1 && p.x() < r.right() + 1) return i; }
    return -1;
  }
  void hoverChanged() override { if (!hovered()) fHot = -1; invalidate(); }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int i = at(p);
    if (e.kind == PointerEvent::Move) { if (i != fHot) { fHot = i; invalidate(); } return false; }
    if (e.kind != PointerEvent::Down) return e.button == 0 || e.button == 1;
    if (e.button == 1) { if (fS->metro.setLevels) fS->metro.setLevels(fN, fD, ""); sync(); return true; }
    if (e.button != 0 || i < 0) return e.button == 0;
    static const char next[] = "2130";  // accent, beat, soft, silent, and round again
    const char* q = std::strchr(next, fLv[(size_t)i]);
    const char to = next[q ? (q - next + 1) % 4 : 0];
    std::string lv = fLv;
    lv[(size_t)i] = to;
    if (fS->metro.setLevels) fS->metro.setLevels(fN, fD, lv);
    sync();
    if (to != '0' && fS->metro.hear) fS->metro.hear(to - '0');
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const Theme& t = x.th;
    const SkRect b = bounds();
    SkFont nf = x.text.ui();
    nf.setSize(t.fs1);
    utf8::draw(c, "Accents", 0, b.centerY() + nf.getSize() * 0.36f, nf, fillP(t.lab));
    const float rad = markCorner(2);
    for (int i = 0; i < fN; ++i) {
      const SkRect r = cell(i);
      c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(t.well));
      const char l = fLv[(size_t)i];
      const float k = l == '2' ? 1.f : l == '1' ? 0.62f : l == '3' ? 0.32f : 0.f;
      if (k > 0) {
        const SkRect in = SkRect::MakeLTRB(r.left() + 1, r.bottom() - 1 - (r.height() - 2) * k, r.right() - 1, r.bottom() - 1);
        c->drawRRect(SkRRect::MakeRectXY(in, rad, rad), fillP(l == '2' ? t.accentFill : l == '1' ? t.lab : t.mut));
      }
      if (i == fHot) c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), rad, rad), lineP(t.ink));
    }
    char tag[16];
    std::snprintf(tag, sizeof tag, "%d/%d", fN, fD);
    SkFont v = x.text.mono();
    v.setSize(t.fs1);
    utf8::draw(c, tag, b.right() - utf8::width(v, tag), b.centerY() + v.getSize() * 0.36f, v, fillP(t.mut));
  }

 private:
  static constexpr float kTag = 34;  // the room of "12/8" at the right end
  ArrangeScreen* fS;
  float fNameW;
  int fN = 0, fD = 4, fHot = -1;
  std::string fLv;
};

struct Pick { const char* value; const char* label; };

}  // namespace

class MetroPop : public Box {
 public:
  MetroPop(ArrangeScreen* s, std::shared_ptr<View*> cell, SkPoint foot, bool up) : Box(Box::Panel2, 8, true), fS(s), fCell(std::move(cell)), fFoot(foot), fUp(up) {
    movable = false;  // a menu: it stands at its button
    outset = 12;
    row().padding(kPad).alignItems(up ? 2 : 0);

    // ---- every day
    View* easy = add<View>();
    fEasy = easy;
    easy->width(kEasy).shrink(0);
    Col E(easy);
    const float en = std::max({Slider::nameRoom("Volume"), Slider::nameRoom("Sound"), Slider::nameRoom("Count-in bars")}) + 2;
    fOn = E.add<TickRow>(20, "Metronome", flag("midi.metronome"), [this](bool v) { setFlag("midi.metronome", v); }, 600);
    fOn->tip = "The click plays with the song";
    fOn->cmd = "transport.metronome";
    amount(E, kEasy, en, "Volume", "midi.clickVolume", 0, 100, "%", 1, "How loud the click is");
    choice(E, kEasy, en, "Sound", "midi.clickSound", {{"click", "Click"}, {"wood", "Wood"}, {"beep", "Beep"}, {"sticks", "Sticks"}, {"bell", "Bell"}}, 1,
           "What the click sounds like. Each one is heard when it is chosen");
    {  // the count-in: off, or its length in bars. Two settings behind one row
      Slider* k = E.add<Slider>(18, kEasy);
      k->setLook(Slider::Blocks, "Count-in bars");
      k->nameWidth = en;
      k->options = {"Off", "1", "2", "3", "4"};
      k->tip = "Bars of clicks before the song starts";
      k->onChange = [this](float v) {
        const int i = (int)std::lround(v * 4);
        if (i > 0 && fS->setPref) fS->setPref("midi.countBars", std::to_string(i));
        setFlag("midi.countIn", i > 0);
      };
      fCount = k;
    }
    fTap = E.add<TapPad>(48, s);  // its height is set below: it takes the room the advanced columns leave
    {
      View* foot_ = E.add<View>(22);
      foot_->row().alignItems(1);
      fMoreBtn = foot_->add<Button>("Advanced", [this] { setAdvanced(!fOpen, true); });
      fMoreBtn->glows = false;
      fMoreBtn->tip = "Every setting of the metronome: when it clicks, the beat and its accents, levels, practice";
    }

    // ---- advanced: two columns of small groups
    auto rule = [](View* in) {
      View* l = in->add<View>();
      l->width(kBetween).alignSelf(3).alignItems(1);
      l->add<Box>(Box::Line)->width(1).grow(1);
      return l;
    };
    fLine = rule(this);
    fMore = add<View>();
    fMore->row().width(kMore).shrink(0);
    View* ca = fMore->add<View>();
    ca->width(kCol).shrink(0);
    rule(fMore);
    View* cb = fMore->add<View>();
    cb->width(kCol).shrink(0);
    Col M(ca), N(cb);
    const float mn = std::max({Slider::nameRoom("Before"), Slider::nameRoom("Between"), Slider::nameRoom("Accents")}) + 2;
    const float nn = std::max({Slider::nameRoom("Silent bars"), Slider::nameRoom("After every"), Slider::nameRoom("Between")}) + 2;
    head(M, "Click while");
    {
      View* r = M.add<View>(18);
      r->row().alignItems(1).gap(14);
      fPlay = r->add<TickRow>("Playing", flag("midi.clickPlay"), [this](bool v) { setFlag("midi.clickPlay", v); });
      fRec = r->add<TickRow>("Recording", flag("midi.clickRec"), [this](bool v) { setFlag("midi.clickRec", v); });
      fCin = r->add<TickRow>("Count-in", flag("midi.clickCount"), [this](bool v) { setFlag("midi.clickCount", v); });
      fPlay->tip = "The click is heard while the song plays";
      fRec->tip = "The click is heard while recording. With Playing off: only then";
      fCin->tip = "The count-in is heard. Off: it counts in silence";
    }
    head(M, "Count-in");
    choice(M, kCol, mn, "Before", "midi.countWhen", {{"both", "Play and record"}, {"rec", "Record only"}}, 0, "What is counted in: every start, or only a recording");
    head(M, "Beat");
    choice(M, kCol, mn, "Between", "midi.clickRhythm", {{"beat", "None"}, {"8", "1/8"}, {"8t", "Triplets"}, {"16", "1/16"}}, 4,
           "Softer clicks between the beats");
    fBeats = M.add<BeatRow>(22, s, mn);
    head(M, "Tap tempo");
    {
      View* r = M.add<View>(18);
      r->row().alignItems(1);
      fWhole = r->add<TickRow>("Whole BPM only", flag("midi.tapWhole"), [this](bool v) { setFlag("midi.tapWhole", v); });
      fWhole->tip = "Tapping sets a whole number. Off: one decimal";
    }
    head(N, "Levels");
    amount(N, kCol, nn, "Accent", "midi.clickAccent", 0, 100, "%", 2, "How loud the first beat of a bar is");
    amount(N, kCol, nn, "Beat", "midi.clickBeat", 0, 100, "%", 1, "How loud the other beats are");
    amount(N, kCol, nn, "Between", "midi.clickBetween", 0, 100, "%", 4, "How loud the clicks between the beats are");
    amount(N, kCol, nn, "Pitch", "midi.clickPitch", -12, 12, "st", 2, "Every click higher or lower, in semitones");
    head(N, "Practice");
    choice(N, kCol, nn, "Silent bars", "midi.clickMute", {{"0", "None"}, {"1", "1"}, {"2", "2"}, {"4", "4"}}, 0,
           "The click stops for this many bars and comes back: did you keep time?");
    choice(N, kCol, nn, "After every", "midi.clickEvery", {{"1", "1 bar"}, {"2", "2 bars"}, {"4", "4 bars"}, {"8", "8 bars"}}, 0,
           "How many bars the click plays before its silent bars");
    {
      const float left = std::max(22.f, M.h - N.h - kGap);  // the two buttons stand on the columns' lower edge
      View* r = N.add<View>(left);
      r->row().alignItems(2).justify(3);
      Button* reset = r->add<Button>("Reset", [this] { resetAll(); });
      reset->tip = "Every setting of the metronome back to how it came";
      fBarBtn = r->add<Button>("Button on the bar", [this] {  // hide it, move it, customise it: what its right-click held before
        std::vector<MenuItem> m;
        fS->addControlItems(m, "transport.metronome");
        const SkRect at = fBarBtn->winRect();
        openMenu(*window(), std::move(m), {at.left(), at.bottom() + 2});
      })->drop();
      fBarBtn->tip = "Hide the metronome button, move it on the bar, or customise it";
    }
    fMoreH = std::max(M.h, N.h);
    // the everyday column is as tall as the other two: its tap pad takes what is left, a big pad is easy to hit
    if (fMoreH > E.h) { fTap->height(48 + fMoreH - E.h); E.h = fMoreH; }
    fEasyH = E.h;
    sync();
    setAdvanced(flag("midi.clickAdvanced"), false);
  }
  ~MetroPop() override { *fCell = nullptr; }
  std::string describe() const override { return "Metronome settings"; }
  bool advanced() const { return fOpen; }
  float tall() const { return 2 * kPad + fEasyH; }
  float wide() const { return 2 * kPad + kEasy + (fOpen ? kBetween + kMore : 0); }
  // Where it stands: over its button, and so far left that the advanced columns fit in the window too. So the menu
  // stands in the same place simple and advanced, and the everyday part does not jump when it grows.
  SkPoint place() const {
    float x = fFoot.x();
    if (const Window* w = fS->window()) x = std::max(6.f, std::min(x, w->size().width() - 6 - (2 * kPad + kEasy + kBetween + kMore)));
    return {x, fUp ? fFoot.y() - tall() : fFoot.y()};
  }

  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
  bool tick(double now) override {
    const bool go = fFade.step(now);
    fMore->alpha = fFade.at(now);
    fMore->invalidate();
    return go;
  }

  void setAdvanced(bool on, bool byHand) {
    fOpen = on;
    fLine->setHidden(!on);
    fMore->setHidden(!on);
    fMoreBtn->label()->setText(on ? "Simple" : "Advanced");  // what a press brings
    width(wide()).height(tall());
    if (byHand) {
      setFlag("midi.clickAdvanced", on);
      if (window()) window()->placeLayer(this, place());
      if (on) { fFade.w.jump(0); fFade.to = 0; fFade.aim(1, 0.16); animate(); }
    }
    if (!on || !byHand) { fFade.w.jump(1); fFade.to = 1; fFade.pend = false; fMore->alpha = 1; }
    relayout();
  }

  // every control shows what the settings say now (they also change in Settings, by a key, from a controller)
  void sync() {
    fSyncing = true;
    fOn->set(flag("midi.metronome"));
    fPlay->set(flag("midi.clickPlay"));
    fRec->set(flag("midi.clickRec"));
    fCin->set(flag("midi.clickCount"));
    fWhole->set(flag("midi.tapWhole"));
    const int bars = std::clamp(std::atoi(text("midi.countBars").c_str()), 1, 4);
    fCount->setValue(flag("midi.countIn") ? bars / 4.f : 0);
    for (auto& a : fAmounts) a.s->setValue((float)std::clamp((num(a.id) - a.lo) / (a.hi - a.lo), 0.0, 1.0));
    for (auto& k : fChoices) {
      const std::string v = text(k.id);
      for (size_t i = 0; i < k.values.size(); ++i) if (k.values[i] == v) k.s->setValue(k.values.size() > 1 ? (float)i / (float)(k.values.size() - 1) : 0);
    }
    fBeats->sync();
    const bool gaps = text("midi.clickMute") != "0" && !text("midi.clickMute").empty();
    if (fEvery) fEvery->setEnabled(gaps);
    fSyncing = false;
  }

  TapPad* tapPad() const { return fTap; }
  View* part(const std::string& w) const {  // tests
    if (w == "easy") return fEasy;
    if (w == "more") return fMore;
    if (w == "advanced") return fMoreBtn;
    if (w == "tap") return fTap;
    if (w == "beats") return fBeats;
    if (w == "count") return fCount;
    if (w == "on") return fOn;
    for (auto& a : fAmounts) if (a.id == "midi.click" + w) return a.s;
    for (auto& k : fChoices) if (k.id == "midi.click" + w) return k.s;
    return nullptr;
  }

 private:
  bool flag(const std::string& id) const { return fS->metro.flag && fS->metro.flag(id); }
  void setFlag(const std::string& id, bool v) { if (!fSyncing && fS->metro.setFlag) fS->metro.setFlag(id, v); }
  double num(const std::string& id) const { return fS->metro.num ? fS->metro.num(id) : 0; }
  std::string text(const std::string& id) const { return fS->pref ? fS->pref(id) : std::string(); }

  void head(Col& c, const char* name) {
    View* w = c.add<View>(c.n ? 22.f : 14.f);  // a little air above every group but the first
    w->justify(2);
    w->add<Label>(name, 1, Label::Mut, 600)->oneLine();
  }
  // a number: the name in front, the bar with the number inside. hear = the kind of click it is heard with (0 = none)
  void amount(Col& c, float w, float nameW, const char* name, const char* id, double lo, double hi, const char* unit, int hear, const char* tip_) {
    Slider* k = c.add<Slider>(18, w);
    k->setLook(lo < 0 ? Slider::Under : Slider::Named, name);
    k->nameWidth = nameW;
    k->tip = tip_;
    k->bipolar = lo < 0;
    k->defaultValue = (float)std::clamp(((fS->metro.numDefault ? fS->metro.numDefault(id) : lo) - lo) / (hi - lo), 0.0, 1.0);
    const std::string u = unit;
    k->format = [lo, hi, u](float v) {
      const int q = (int)std::lround(lo + v * (hi - lo));
      return (lo < 0 && q > 0 ? "+" : "") + std::to_string(q) + " " + u;
    };
    const std::string sid = id;
    k->onChange = [this, sid, lo, hi, hear](float v) {
      if (fSyncing || !fS->metro.setNum) return;
      const double q = std::round(lo + v * (hi - lo));
      if (q == num(sid)) return;
      fS->metro.setNum(sid, q);
      if (hear && fS->metro.hear) fS->metro.hear(hear);
    };
    fAmounts.push_back({k, sid, lo, hi});
  }
  // a choice: one block for each option
  void choice(Col& c, float w, float nameW, const char* name, const char* id, std::initializer_list<Pick> picks, int hear, const char* tip_) {
    Slider* k = c.add<Slider>(18, w);
    k->setLook(Slider::Blocks, name);
    k->nameWidth = nameW;
    k->tip = tip_;
    Choice ch{k, id, {}};
    for (const Pick& p : picks) { k->options.push_back(p.label); ch.values.push_back(p.value); }
    const std::string sid = id;
    const std::vector<std::string> values = ch.values;
    k->onChange = [this, sid, values, hear](float v) {
      if (fSyncing || !fS->setPref) return;
      const size_t i = (size_t)std::clamp((int)std::lround(v * (float)(values.size() - 1)), 0, (int)values.size() - 1);
      if (text(sid) == values[i]) return;
      fS->setPref(sid, values[i]);
      if (hear && fS->metro.hear) fS->metro.hear(hear);
    };
    if (sid == "midi.clickEvery") fEvery = k;
    fChoices.push_back(std::move(ch));
  }
  void resetAll() {
    if (fS->metro.reset) fS->metro.reset();
    sync();
    if (fS->metro.hear) fS->metro.hear(2);
  }

  struct Amount { Slider* s; std::string id; double lo, hi; };
  struct Choice { Slider* s; std::string id; std::vector<std::string> values; };
  ArrangeScreen* fS;
  std::shared_ptr<View*> fCell;
  SkPoint fFoot;
  bool fUp, fOpen = false, fSyncing = false;
  float fEasyH = 0, fMoreH = 0;
  TickRow *fOn = nullptr, *fPlay = nullptr, *fRec = nullptr, *fCin = nullptr, *fWhole = nullptr;
  Slider *fCount = nullptr, *fEvery = nullptr;
  TapPad* fTap = nullptr;
  BeatRow* fBeats = nullptr;
  Button *fMoreBtn = nullptr, *fBarBtn = nullptr;
  View *fEasy = nullptr, *fLine = nullptr, *fMore = nullptr;
  std::vector<Amount> fAmounts;
  std::vector<Choice> fChoices;
  Glide fFade;
};

void ArrangeScreen::toggleMetroPop() {
  Window* w = window();
  if (!w || !fMetro) return;
  if (*fMetroPop) { w->closeLayer(*fMetroPop); return; }
  const SkRect r = fMetro->winRect();
  const bool up = r.centerY() >= w->size().height() / 2;  // the bar is at the window's foot: the menu stands over it and grows upwards
  auto v = std::make_unique<MetroPop>(this, fMetroPop, SkPoint{r.left() - kPad, up ? r.top() - 6 : r.bottom() + 6}, up);
  MetroPop* p = v.get();
  *fMetroPop = p;
  w->openLayer(std::move(v), p->place());
}

void ArrangeScreen::metroSync() {
  if (*fMetroPop) static_cast<MetroPop*>(*fMetroPop)->sync();
}

void ArrangeScreen::metroTapped(double bpm) {
  if (*fMetroPop) static_cast<MetroPop*>(*fMetroPop)->tapPad()->tapped(bpm);
}

View* ArrangeScreen::metroPart(const std::string& what) const {
  return *fMetroPop ? static_cast<MetroPop*>(*fMetroPop)->part(what) : nullptr;
}
bool ArrangeScreen::metroAdvanced() const { return *fMetroPop && static_cast<MetroPop*>(*fMetroPop)->advanced(); }
void ArrangeScreen::setMetroAdvanced(bool on) {
  if (*fMetroPop) static_cast<MetroPop*>(*fMetroPop)->setAdvanced(on, true);
}

}  // namespace fn::ui
