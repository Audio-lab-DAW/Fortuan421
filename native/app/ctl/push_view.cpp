// Fortuan Native: the Push window (see push_view.h).
#include "ctl/push_view.h"

#include <algorithm>
#include <cmath>

#include "core/safe_text.h"
#include "core/ui/win_tab.h"
#include "ctl/controllers.h"
#include "ctl/hub.h"
#include "ctl/push1.h"
#include "ctl/push_editor.h"
#include "ctl/push_help.h"
#include "ctl/push_learn.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkFont.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "midiwin/midiwin.h"

namespace fn::ctl {
using ui::Button;
using ui::Label;
using ui::MenuItem;
using ui::View;

namespace {
constexpr float kSide = PushView::kSide, kWhereH = 92, kTileW = 47, kTileH = 44;

SkColor rgbColor(uint32_t rgb) { return SkColorSetRGB((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255); }
SkFont fontOf(const ui::Ctx& x, float size) {
  SkFont f = x.text.ui();
  f.setSize(size);
  return f;
}
SkPaint fillOf(SkColor c) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(c);
  return p;
}
void box(SkCanvas* c, const SkRect& r, float q, SkColor col) { c->drawRRect(SkRRect::MakeRectXY(r, q, q), fillOf(col)); }
}  // namespace

SkColor pushButtonColor(int cc, uint8_t v) {
  if (v == 0 || v == 255) return SkColorSetRGB(28, 28, 30);
  const bool bi = (cc >= p1::Row1 && cc < p1::Row1 + 8) || (cc >= p1::RateLo && cc <= p1::RateHi);
  if (cc >= p1::Row2 && cc < p1::Row2 + 8) return rgbColor(p1::rgbOf(v));
  if (bi) {
    static const SkColor base[4] = {SkColorSetRGB(255, 50, 40), SkColorSetRGB(255, 150, 30), SkColorSetRGB(250, 230, 60),
                                    SkColorSetRGB(70, 230, 90)};
    const int g = std::min(3, (v - 1) / 6), lvl = (v - 1) % 6;
    const float k = lvl < 3 ? .35f : 1.f;
    const SkColor c = base[g];
    return SkColorSetRGB(SkColorGetR(c) * k, SkColorGetG(c) * k, SkColorGetB(c) * k);
  }
  if (v >= 100) return SkColorSetRGB(255, 214, 120);
  if (v >= 4) return SkColorSetRGB(240, 170, 60);
  return SkColorSetRGB(96, 70, 30);
}

// the LCD: amber cells on a dark glass, four blocks of 17
void paintPushScreen(SkCanvas* c, const SkRect& lcd, const Push1* ps, const ui::Ctx& x) {
  const SkColor amber = SkColorSetRGB(255, 186, 72), glass = SkColorSetRGB(24, 20, 10);
  const float lh = (lcd.height() - 10) / 4;
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(glass);
  c->drawRRect(SkRRect::MakeRectXY(lcd, ui::ctlCorner(4), ui::ctlCorner(4)), p);
  const float cw = lcd.width() / 68.f;
  SkFont f = x.text.typewriter();  // the display's own cells: a typewriter face
  f.setSize(std::min(13.f, lh * .72f));
  for (int l = 0; l < 4; l++) {
    const std::string s = ps ? ps->lcd()[l] : (l == 1 ? std::string("                  No Push 1 connected") : std::string());
    const float y0 = lcd.top() + 5 + l * lh;
    const auto spans = p1::selSpans(s, ps && ps->wideLines());  // what is chosen: a lit bar with dark letters
    auto chosen = [&](int i) { for (auto [at, w] : spans) if (i >= at && i < at + w) return true; return false; };
    for (int i = 0; i < 68; i++) {
      const float cx = lcd.left() + i * cw;
      p.setColor(SkColorSetARGB(18, 255, 190, 80));  // the faint LCD cell
      c->drawRect(SkRect::MakeXYWH(cx + .5f, y0 + 1, cw - 1, lh - 2), p);
      const unsigned char ch = i < (int)s.size() ? (unsigned char)s[i] : ' ';
      p.setColor(amber);
      if (chosen(i)) {
        c->drawRect(SkRect::MakeXYWH(cx, y0 + 1, cw, lh - 2), p);
        p.setColor(glass);
        if (ch == 127) continue;
      }
      if (ch == (unsigned char)p1::kFullGlyph) c->drawRect(SkRect::MakeXYWH(cx + 1, y0 + 3, cw - 2, lh - 6), p);
      else if (ch == (unsigned char)p1::kHalfGlyph) c->drawRect(SkRect::MakeXYWH(cx + 1, y0 + 3, (cw - 2) / 2, lh - 6), p);
      else if (ch == (unsigned char)p1::kEmptyGlyph) c->drawRect(SkRect::MakeXYWH(cx + 1, y0 + lh / 2 - .5f, cw - 2, 1), p);
      else if (ch == 127) {
        SkPath t;
        t.moveTo(cx + 2, y0 + 4).lineTo(cx + cw - 1, y0 + lh / 2).lineTo(cx + 2, y0 + lh - 4).close();
        c->drawPath(t, p);
      } else if (ch == 31) {
        SkPath t;
        t.moveTo(cx + 1, y0 + 6).lineTo(cx + cw - 1, y0 + 6).lineTo(cx + cw / 2, y0 + lh - 5).close();
        c->drawPath(t, p);
      } else if (ch > 32 && ch < 127) {
        const char str[2] = {(char)ch, 0};
        utf8::draw(c, str, cx + 1, y0 + lh - 5, f, p);
      }
    }
  }
}


// ================================================================ a picture of the pads
PicView::PicView(pic::Id p, float size) : fP(p) { width(size).height(size).shrink(0); }
void PicView::draw(SkCanvas* c, const SkRect& r, pic::Id p, float k, float dark) {
  const float s = r.width() / 8, g = std::max(.5f, s * .12f), q = std::min(1.5f, s * .15f);
  std::array<uint32_t, 64> at{};
  if (p >= 0) pic::draw(p, k, 0, [&](int x, int y, float l, uint32_t rgb) { at[(size_t)(y * 8 + x)] = padShown({rgb, (int8_t)std::max(1, (int)std::lround(l * 11))}); });
  for (int y = 0; y < 8; y++)
    for (int x = 0; x < 8; x++) {
      const SkRect d = SkRect::MakeXYWH(r.left() + x * s + g / 2, r.top() + y * s + g / 2, s - g, s - g);
      const uint32_t v = at[(size_t)(y * 8 + x)];
      if (v) box(c, d, q, ui::withAlpha(rgbColor(v), dark));
      else if (s > 4) box(c, d, q, ui::withAlpha(SK_ColorWHITE, .05f));
    }
}
void PicView::paint(SkCanvas* c, const ui::Ctx& x) {
  const float s = std::min(bounds().width(), bounds().height());
  box(c, SkRect::MakeWH(s, s), ui::ctlCorner(4), SkColorSetRGB(17, 17, 19));  // colour: the Push itself, black in every theme
  draw(c, SkRect::MakeWH(s, s).makeInset(s * .06f, s * .06f), fP, fK);
}

// ================================================================ the top: where you are, and where you can go
class PushWhere : public View {
 public:
  explicit PushWhere(PushView& v) : fV(v) { height(kWhereH).clips = true; }
  std::string describe() const override { return "Push pages"; }

  // what it shows, to draw only when that changes
  struct State {
    bool push = false;
    pic::Id page = pic::None;
    bool dials = false;     // and the dials turn the device
    std::string name, sub;
    std::vector<std::string> on;
    bool operator==(const State&) const = default;
  };
  State state() const {
    State s;
    Push1* p = fV.hub().push();
    if (!p) return s;
    s.push = true;
    s.page = p->pageNow();
    s.dials = p->deviceDials();
    s.name = p->pageName();
    s.on = p->switchedOn();
    Model& m = fV.hub().model();
    const auto ts = m.tracks();
    const int t = m.selectedTrack();
    static const char* nn[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    s.sub = (t >= 0 && t < (int)ts.size() ? ts[(size_t)t].name : std::string("No track")) + "  \xC2\xB7  " + nn[(m.keyRoot() % 12 + 12) % 12] + " " + m.scaleName() + "  \xC2\xB7  octave " + std::to_string(p->shownOct());
    return s;
  }
  void sync() {
    State s = state();
    if (s == fS) return;
    fS = std::move(s);
    invalidate();
  }
  SkRect tile(int i) const { return SkRect::MakeXYWH(bounds().width() - 8 * kTileW + (i % 8) * kTileW, (i / 8) * (kTileH + 4), kTileW - 4, kTileH); }

  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const ui::Theme& th = x.th;
    const float room = tile(0).left() - 12;
    const SkRect big = SkRect::MakeXYWH(0, 2, 84, 84);
    box(c, big, ui::ctlCorner(6), SkColorSetRGB(17, 17, 19));  // colour: the Push itself, black in every theme
    if (fS.push) PicView::draw(c, big.makeInset(5, 5), fS.page);
    const float tx = big.right() + 14;
    SkFont f = fontOf(x, 24);
    utf8::draw(c, fitText(fS.push ? fS.name : "No Push is on", f, room - tx), tx, 28, f, fillOf(th.ink));
    f = fontOf(x, 12);
    utf8::draw(c, fitText(fS.push ? fS.sub : "Switch it on, or practise on the picture", f, room - tx), tx, 48, f, fillOf(th.lab));
    float cx = tx;
    f = fontOf(x, 11);
    for (const std::string& s : fS.on) {  // what is switched on
      const float w = utf8::width(f, s) + 14;
      if (cx + w > room) break;
      box(c, SkRect::MakeXYWH(cx, 60, w, 20), ui::ctlCorner(4), ui::withAlpha(th.accent, .25f));
      utf8::draw(c, s, cx + 7, 74, f, fillOf(th.ink));
      cx += w + 5;
    }
    f = fontOf(x, 9);
    for (int i = 0; i < pic::kPages; i++) {
      const SkRect r = tile(i);
      const bool here = fS.push && (fS.page == (pic::Id)i || (i == pic::Device && fS.dials));
      box(c, r, ui::ctlCorner(4), here ? ui::withAlpha(th.accent, .30f) : fHot == i ? ui::withAlpha(th.ink, .12f) : ui::withAlpha(th.ink, .05f));
      const SkRect d = SkRect::MakeXYWH(r.centerX() - 13, r.top() + 3, 26, 26);
      box(c, d, 2, SkColorSetRGB(17, 17, 19));  // colour: the Push itself, black in every theme
      PicView::draw(c, d.makeInset(1, 1), (pic::Id)i, 1, fS.push ? 1 : .4f);
      const std::string n = fitText(pic::info((pic::Id)i).name, f, r.width() - 2);
      utf8::draw(c, n, r.centerX() - utf8::width(f, n) / 2, r.bottom() - 4.5f, f, fillOf(here ? th.ink : th.lab));
    }
  }
  int at(SkPoint p) const {
    for (int i = 0; i < pic::kPages; i++) if (tile(i).contains(p.x(), p.y())) return i;
    return -1;
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int i = e.kind == PointerEvent::Leave ? -1 : at(p);
    if (i != fHot) { fHot = i; invalidate(); }
    if (e.kind != PointerEvent::Down || i < 0) return false;
    fV.go((pic::Id)i);
    return true;
  }
  std::string hintAt(SkPoint p) const override {
    const int i = at(p);
    return i < 0 ? std::string() : std::string("Go to ") + pic::info((pic::Id)i).name + " \xC2\xB7 On the Push: hold Select, press its picture";
  }

 private:
  PushView& fV;
  State fS;
  int fHot = -1;
};

// ================================================================ Now: what the control in the hand does
class PushNow : public View {
 public:
  explicit PushNow(PushView& v) : fV(v) {
    gap(10);
    View* head = add<View>();
    head->row().gap(12).alignItems(1);
    fPic = head->add<PicView>(pic::Help, 56);
    View* t = head->add<View>();
    t->grow().shrink(1).gap(2);
    fName = t->add<Label>("", 4, Label::Ink, 600);
    fSub = t->add<Label>("", 1, Label::Mut);
    static const char* kinds[4] = {"Tap", "Hold", "Shift", "Left dial"};
    for (int i = 0; i < 4; i++) {
      fRow[i] = add<View>();
      fRow[i]->row().gap(10);
      Label* k = fRow[i]->add<Label>(kinds[i], 2, Label::Mut);
      k->width(56).shrink(0);
      fText[i] = fRow[i]->add<Label>("", 2, Label::Ink);
      fText[i]->lines(3).grow().shrink(1);
    }
    View* b = add<View>();
    b->row().gap(6);
    fTeach = b->add<Button>("Teach me this", [this] { if (const Lesson* l = lessonFor(fId)) fV.learn(l->id); });
    fEdit = b->add<Button>("Change it", [this] { if (fV.hub().editPush) fV.hub().editPush(fId); });
    fEdit->tip = "Another job for this button, and how it lights";
    fHere = add<View>();
    fHere->gap(6).padding(10, 0);
    add<View>()->grow();
    View* sw = add<View>();
    sw->gap(6);
    static const char* names[4] = {"Repeat (arpeggiator)", "Scales: stay in key", "A chord on every pad", "Chord Match"};
    for (int i = 0; i < 4; i++) {
      View* r = sw->add<View>();
      r->row().alignItems(1).gap(8);
      fSwitch[i] = r->add<ui::Toggle>(false, [this, i](bool on) { if (Push1* p = fV.hub().push(); p && p->tabOn((Push1::Tab)i) != on) p->switchTab((Push1::Tab)i); });
      r->add<Label>(names[i], 2, Label::Ink)->grow();
      Button* s = r->add<Button>("Show", [this, i] { if (Push1* p = fV.hub().push()) p->showTab((Push1::Tab)i); });
      s->quiet = true;
      s->tip = "Its page on the Push. Again: back";
    }
    View* r = add<View>();
    r->row().alignItems(1).gap(8);
    fSteps = r->add<Label>("", 1, Label::Mut);
    fSteps->lines(2).grow().shrink(1);
    r->add<Button>("Light check", [this] { fV.learn("light"); })->tip = "Two pads light, you press the brighter one. Then every light is set for your eyes and your Push";
    show("");
  }
  void show(const std::string& id) {
    fId = id;
    const PushHelp* h = id.empty() ? nullptr : pushHelpFor(id);
    const PushControl* c = id.empty() ? nullptr : pushControl(id);
    fPic->set(h ? h->pic : pic::Help);
    fName->setText(h ? h->name : "Press anything");
    fSub->setText(h ? "" : "On the Push or on the picture. Here stands what it does");
    const std::string t[4] = {h ? h->tap : "", h ? h->hold : "", h ? h->shift : "", h ? h->dial : ""};
    for (int i = 0; i < 4; i++) {
      fText[i]->setText(t[i]);
      fRow[i]->setHidden(t[i].empty());
    }
    fSub->setHidden(h != nullptr);
    fTeach->setHidden(!h || !lessonFor(id));
    fEdit->setHidden(!c || c->kind != PushControl::Button || id == "shift");
  }
  const std::string& shown() const { return fId; }
  void sync() {
    Push1* p = fV.hub().push();
    for (int i = 0; i < 4; i++) fSwitch[i]->setOn(p && p->tabOn((Push1::Tab)i));
    if (const pic::Id at = p ? p->pageNow() : pic::None; at != fAt) {
      fAt = at;
      fHere->clearChildren();
      if (!pageTips(at).empty()) fHere->add<Label>(std::string("On the page ") + pic::info(at).name, 1, Label::Mut, 600);
      for (const PageTip& t : pageTips(at)) {
        View* r = fHere->add<View>();
        r->row().gap(9).alignItems(1);
        const PushHelp* h = pushHelpFor(t.id);
        r->add<PicView>(h->pic, 22);
        Label* n = r->add<Label>(h->name, 2, Label::Ink);
        n->oneLine().width(92).shrink(0);
        r->add<Label>(t.say, 1, Label::Lab)->lines(2).grow().shrink(1);
      }
      fHere->relayout();
    }
    fSteps->setText(p ? std::to_string(p->eye().steps()) + " steps of brightness" : "");
  }

 private:
  PushView& fV;
  std::string fId;
  PicView* fPic;
  Label *fName, *fSub, *fText[4], *fSteps;
  View* fRow[4];
  View* fHere;            // what one does on this page
  pic::Id fAt = pic::None;
  Button *fTeach, *fEdit;
  ui::Toggle* fSwitch[4];
};

// ================================================================ Learn
class LessonRow : public View {
 public:
  LessonRow(const Lesson& l, bool done, bool next, std::function<void()> run) : fL(l), fDone(done), fNext(next), fRun(std::move(run)) { height(30).shrink(0); }
  std::string describe() const override { return fL.title; }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const SkRect b = bounds();
    if (fNext || hovered()) box(c, b, ui::ctlCorner(4), fNext ? ui::withAlpha(x.th.accent, hovered() ? .32f : .22f) : ui::withAlpha(x.th.ink, .07f));
    const SkRect d = SkRect::MakeXYWH(4, 3, 24, 24);
    box(c, d, 2, SkColorSetRGB(17, 17, 19));  // colour: the Push itself, black in every theme
    PicView::draw(c, d.makeInset(1, 1), fL.pic);
    const SkFont f = fontOf(x, 12.5f);
    utf8::draw(c, fitText(fL.title, f, b.width() - 70), 37, 19.5f, f, fillOf(x.th.ink));
    if (fDone) {
      SkPaint p = fillOf(x.th.ok);
      p.setStyle(SkPaint::kStroke_Style);
      p.setStrokeWidth(2);
      p.setStrokeCap(SkPaint::kRound_Cap);
      const float cx = b.right() - 16, cy = b.centerY();
      SkPath t;
      t.moveTo(cx - 5, cy).lineTo(cx - 1.5f, cy + 4).lineTo(cx + 5, cy - 4);
      c->drawPath(t, p);
    }
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Down) return e.button == 0;
    if (e.kind == PointerEvent::Up && bounds().contains(p.x(), p.y())) { fRun(); return true; }
    return false;
  }
  void hoverChanged() override { View::hoverChanged(); invalidate(); }

 private:
  const Lesson& fL;
  bool fDone, fNext;
  std::function<void()> fRun;
};

class StepDots : public View {
 public:
  StepDots(int n, int at) : fN(n), fAt(at) { height(8); }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const float w = (bounds().width() - (fN - 1) * 5) / fN;
    for (int i = 0; i < fN; i++) box(c, SkRect::MakeXYWH(i * (w + 5), 2, w, 4), 2, i < fAt ? x.th.ok : i == fAt ? x.th.accent : ui::withAlpha(x.th.ink, .15f));
  }

 private:
  int fN, fAt;
};

class PushLearnPage : public View {
 public:
  explicit PushLearnPage(PushView& v) : fV(v) { rebuild(); }
  void changed() { wakeAt(now()); fStale = true; }  // the button that asked for it may stand in here
  void wake(double) override { if (std::exchange(fStale, false)) rebuild(); }

  void rebuild() {
    PushLearn& L = fV.lessons();
    float at = 0;
    if (fScroll) at = fScroll->offset();
    clearChildren();
    fScroll = nullptr;
    gap(10);
    if (L.lesson()) card(L); else list(L);
    if (fScroll && at > 0) fScroll->scrollTo(at);
    relayout();
  }

 private:
  void list(PushLearn& L) {
    const Lesson* next = L.next();
    const int all = (int)lessons().size(), n = L.doneCount();
    add<Label>(!next ? "You know your Push now. Pick anything to do it again." : n ? "Go on where you were, or pick what you want to learn." : "Learn it by doing it. What to press blinks on the Push. Each lesson takes less than a minute.", 2, Label::Lab)->lines(3);
    View* r = add<View>();
    r->row().gap(8).alignItems(1);
    if (next) {
      Button* b = r->add<Button>(n ? "Go on: " + std::string(next->title) : "Start", [this] { fV.learn(""); });
      b->setOn(true);
      b->glows = false;
      b->setEnabled(fV.hub().push() != nullptr);
    }
    r->add<View>()->grow();
    r->add<Label>(std::to_string(n) + " of " + std::to_string(all), 1, Label::Mut)->oneLine();
    fScroll = add<ui::ScrollView>();
    fScroll->grow().shrink(1);
    int chapter = -1;
    for (const Lesson& l : lessons()) {
      if (l.chapter != chapter) {
        chapter = l.chapter;
        Label* h = fScroll->content()->add<Label>(lessonChapters()[(size_t)chapter], 1, Label::Mut, 600);
        h->padding(chapter ? 10 : 0, 4);
      }
      fScroll->content()->add<LessonRow>(l, L.done(l.id), &l == next, [this, id = std::string(l.id)] { fV.learn(id); });
    }
    if (n) {
      Button* b = fScroll->content()->add<Button>("Forget what I did and begin again", [this] { fV.lessons().forget(); });
      b->quiet = true;
      b->alignSelf(0);
    }
  }

  void card(PushLearn& L) {
    const Lesson& l = *L.lesson();
    View* head = add<View>();
    head->row().gap(8).alignItems(1);
    head->add<Label>(l.title, 3, Label::Ink, 600)->oneLine().grow().shrink(1);
    head->add<Button>("Leave", [this] { fV.lessons().stop(); })->tip = "You can go on at any time";
    add<StepDots>((int)l.steps.size(), L.step());
    if (L.finished()) {
      View* m = add<View>();
      m->padding(16, 0).alignItems(1).gap(12);
      m->add<PicView>(pic::Tick, 120);
      m->add<Label>("Done", 4, Label::Ink, 600);
      const Lesson* next = L.next();
      View* r = add<View>();
      r->row().gap(8).justify(1);
      if (next) {
        Button* b = r->add<Button>("Next: " + std::string(next->title), [this] { fV.learn(""); });
        b->setOn(true);
        b->glows = false;
      }
      r->add<Button>("All lessons", [this] { fV.lessons().stop(); });
      return;
    }
    const LearnStep& s = *L.now();
    View* m = add<View>();
    m->padding(10, 0).gap(12);
    const PushHelp* h = s.ids.empty() ? nullptr : pushHelpFor(s.ids.back());
    m->add<PicView>(L.right() ? pic::Tick : l.recall ? pic::Lock : h ? h->pic : l.pic, 120)->alignSelf(1);
    m->add<Label>(s.say, 4, Label::Ink, 600)->center().lines(3);
    if (*s.why) m->add<Label>(s.why, 2, Label::Lab)->center().lines(5);
    if (s.n > 1) m->add<Label>(std::to_string(L.count()) + " of " + std::to_string(s.n), 2, Label::Mut)->center();
    if (L.showing()) m->add<Label>("Watch the pads. Then it is your turn", 2, Label::Accent)->center();
    add<View>()->grow();
    View* r = add<View>();
    r->row().gap(6);
    if (s.act != LearnStep::Light) {
      Button* b = r->add<Button>(L.lights() ? "Show me" : "Where is it?", [this] { PushLearn& L = fV.lessons(); if (L.lights()) L.show(); else L.light(); });
      b->tip = L.lights() ? "Fortuan does it once" : "Light the button";
      b->setEnabled(!L.showing() && !L.right());
    }
    r->add<View>()->grow();
    r->add<Button>("Back", [this] { fV.lessons().back(); })->setEnabled(L.step() > 0);
    r->add<Button>("Skip", [this] { fV.lessons().skip(); });
  }
  PushView& fV;
  ui::ScrollView* fScroll = nullptr;
  bool fStale = false;
};

// ================================================================ the window
PushView::PushView(Controllers& c) : ui::Box(ui::Box::Panel, 10, true), fC(c), fLearn(std::make_unique<PushLearn>(c.hub())) {
  padding(14).gap(12);
  build();
  fLearn->onChange = [this] {
    fPic->marks = fLearn->marks();
    fPic->invalidate();
    fLessons->changed();
  };
  fLearn->wakeAt = [this](double due) {
    fLearnAt = due;
    wakeAt(now() + std::max(0.0, due - hub().now()));
  };
  hub().pushPaint[this] = [this] { fStale = true; wakeAt(now()); };
  sync();
}
PushView::~PushView() {
  hub().pushPaint.erase(this);
  fLearn->onChange = nullptr;
  fLearn->wakeAt = nullptr;
  fLearn.reset();
  if (hub().practising()) hub().practise(false);
}
Hub& PushView::hub() { return fC.hub(); }

void PushView::build() {
  View* top = add<View>();
  top->row().alignItems(1).height(ui::WinTab::kH);
  ui::addWinTab(this, top, "Push 1", {}, [this] {
    MenuItem p{"Practise without a Push", [this] { hub().practise(!hub().practising()); }};
    p.check = true;
    p.checked = hub().practising();
    p.disabled = hub().push() && !hub().practising();
    MenuItem light{"Light check", [this] { learn("light"); }};
    return std::vector<MenuItem>{{"Push editor: what the buttons do", [this] { fC.openPushEditor(); }}, light, p, {"-"}, {"Controllers and MIDI", [this] { fC.openWindow(); }}};
  });
  fWhere = add<PushWhere>(*this);
  View* body = add<View>();
  body->row().gap(14);
  const SkSize win = fC.window().size();
  const float k = std::clamp(std::min((win.width() - kSide - 90) / kPushW, (win.height() - kWhereH - 130) / kPushH), 1.2f, 2.f);
  View* left = body->add<View>();
  fPic = left->add<PushPicture>(fC, k);
  fPic->play = fPic->live = true;
  fPic->onSelect = [this](const std::string& id) { fMine = 12; touched(id); };
  fPic->onMenu = [this](const std::string& id, SkPoint at) {
    Push1* p = hub().push();
    if (pushButton(pushControl(id)->num) && pushControl(id)->kind == PushControl::Button) { if (hub().editPush) hub().editPush(id); return; }
    midiwin::Hub* cm = hub().model().chordMatch();  // a Chord Match pad: its colour, effect and brightness
    if (p && cm && pushControl(id)->kind == PushControl::Pad && p->mode() == Push1::Mode::Chord && !p->setsOpen()) midiwin::chordPadMenu(*window(), *cm, pushControl(id)->num - 36, at);
  };
  fNone = left->add<View>();
  fNone->row().gap(10).alignItems(1).padding(8, 0);
  fNone->add<Label>("No Push is on. Switch it on, or learn and prepare on the picture.", 2, Label::Lab)->grow().shrink(1);
  fNone->add<Button>("Practise on the picture", [this] { hub().practise(true); });
  View* side = body->add<View>();
  side->width(kSide).height(k * kPushH).shrink(0);
  fTabs = side->add<ui::Tabs>();
  fTabs->grow();
  fNow = fTabs->addTab("Now")->add<PushNow>(*this);
  fNow->grow();
  fLessons = fTabs->addTab("Learn")->add<PushLearnPage>(*this);
  fLessons->grow();
  addLive();
}
void PushView::addLive() {
  if (fLive || !fC.livePage) return;
  fLive = fTabs->addTab("Live setup")->addChild(fC.livePage());
  fLive->grow();
}

void PushView::sync() {
  Push1* p = hub().push();
  fNone->setHidden(p != nullptr);
  fWhere->sync();
  fNow->sync();
  if (p && p->lastControl() >= 0 && p->lastControlAt() != fTouchT) {
    fTouchT = p->lastControlAt();
    if (const PushControl* c = pushButton(p->lastControl())) touched(c->id);
  }
}
void PushView::go(pic::Id page) {
  fMine = 12;  // counted, not timed: on a slow machine the Mixer may come late
  if (Push1* p = hub().push()) p->goPage(page);
  wakeAt(now());
}
void PushView::stay() {
  if (window()->behindOver(this) && (fLearn->lesson() || fMine > 0)) window()->raise(this);
  if (fMine > 0 && --fMine > 0) wakeAt(now() + .05);  // the Mixer comes a moment later
}
void PushView::wake(double) {
  stay();
  if (std::exchange(fStale, false)) sync();
  if (fLearnAt >= 0) {
    if (hub().now() >= fLearnAt - .002) { fLearnAt = -1; fLearn->tick(hub().now()); }
    else wakeAt(now() + std::max(0.0, fLearnAt - hub().now()));
  }
}
void PushView::hubChanged() {
  addLive();
  fLearn->pushChanged();
  fLessons->changed();
  fPic->invalidate();
  sync();
}
void PushView::showPage(Page p) {
  addLive();
  if ((int)p < fTabs->count()) fTabs->select((int)p);
}
PushView::Page PushView::page() const { return (Page)fTabs->selected(); }
void PushView::touched(const std::string& id) { fNow->show(id); }
void PushView::learn(const std::string& id) {
  const Lesson* next = fLearn->next();
  const std::string want = !id.empty() ? id : next ? next->id : "";
  if (want.empty()) return;
  if (!hub().push()) hub().practise(true);
  fLearn->start(want);
  showPage(Learn);
}

PushView* pushWindow(ui::Window& w) {
  for (View* l : w.layers()) if (l->describe() == "Push 1") return static_cast<PushView*>(l);
  return nullptr;
}
PushView* openPushWindow(Controllers& c) {
  if (PushView* v = pushWindow(c.window())) { c.window().bringBack(v); return v; }
  return static_cast<PushView*>(c.window().openLayer(std::make_unique<PushView>(c), {40, 60}, false, false));
}

}  // namespace fn::ctl
