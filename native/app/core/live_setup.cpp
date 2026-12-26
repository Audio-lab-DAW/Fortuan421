// Fortuan Native: the page Live setup of the Push window (see live_setup.h).
#include "core/live_setup.h"

#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "arrange/live_stage.h"
#include "arrange/loop_hand.h"
#include "clips/clips.h"
#include "core/app_core.h"
#include "core/set_list.h"
#include "core/ui/face_button.h"
#include "ctl/controllers.h"
#include "ctl/hub.h"
#include "ctl/push1.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "song/live_play.h"

namespace fn {
using ui::Button;
using ui::fillP;
using ui::Label;
using ui::textAt;
using ui::withAlpha;

namespace {
constexpr float kRow = 28, kGap = 3;

SkPoint inWindow(const ui::View* v, SkPoint p) { return {v->winRect().left() + p.x() * v->winScale(), v->winRect().top() + p.y() * v->winScale()}; }
SkPoint under(const ui::View* v) { return {v->winRect().left(), v->winRect().bottom() + 2}; }
ui::MenuItem head(std::string t) {
  ui::MenuItem m{std::move(t), {}};
  m.head = true;
  return m;
}

// rows under each other in one view: a press, a drag to another place, a menu
class Rows : public ui::View {
 public:
  Rows() { clips = true; }
  virtual int count() const = 0;
  virtual void row(SkCanvas* c, const ui::Ctx& x, int i, const SkRect& q, bool hot) = 0;
  virtual void press(int i, bool twice) = 0;
  virtual void menu(int i, SkPoint at) = 0;
  virtual bool drags() const { return false; }
  virtual void moved(int, int) {}
  SkRect rect(int i) const { return SkRect::MakeXYWH(0, (float)i * (kRow + kGap), bounds().width(), kRow); }
  int at(SkPoint p) const {
    for (int i = 0; i < count(); ++i) if (rect(i).contains(p.x(), p.y())) return i;
    return -1;
  }
  void sync() {
    const float h = std::max(0.f, (float)count() * (kRow + kGap) - kGap);
    if (h != fH) { fH = h; height(h); relayout(); }
    invalidate();
  }
  void paint(SkCanvas* c, const ui::Ctx& x) override {
    for (int i = 0; i < count(); ++i) row(c, x, i, rect(i), fHot == i);
    if (fTo >= 0) c->drawRect(SkRect::MakeXYWH(0, std::clamp((float)(fTo > fPress ? fTo + 1 : fTo) * (kRow + kGap) - 2.5f, 0.f, bounds().height() - 2), bounds().width(), 2), fillP(x.th.accent));
  }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    const int i = at(p);
    if (e.kind == PointerEvent::Down) {
      if (i < 0) return false;
      if (e.button == 1) { menu(i, inWindow(this, p)); return true; }
      if (e.button != 0) return true;
      fPress = i;
      fP0 = p;
      if (!drags()) press(i, e.clicks > 1);
      return true;
    }
    if (e.kind == PointerEvent::Move) {
      if (i != fHot) { fHot = i; invalidate(); }
      if (fPress >= 0 && drags() && (fTo >= 0 || std::fabs(p.y() - fP0.y()) > 5)) {
        const int to = std::clamp((int)std::floor(p.y() / (kRow + kGap)), 0, count() - 1);
        if (to != fTo) { fTo = to; invalidate(); }
      }
      return fPress >= 0;
    }
    if (e.kind == PointerEvent::Up && fPress >= 0) {
      const int from = std::exchange(fPress, -1), to = std::exchange(fTo, -1);
      invalidate();
      if (to >= 0) { if (to != from) moved(from, to); }
      else if (drags() && from < count()) press(from, false);
      return true;
    }
    return false;
  }
  void hoverChanged() override { if (!hovered() && fHot >= 0) { fHot = -1; invalidate(); } }

 private:
  float fH = -1;
  int fHot = -1, fPress = -1, fTo = -1;
  SkPoint fP0{0, 0};
};
void face(SkCanvas* c, const SkRect& q, SkColor f) { c->drawRRect(SkRRect::MakeRectXY(q, ui::ctlCorner(5), ui::ctlCorner(5)), fillP(f)); }

class SongRows : public Rows {
 public:
  explicit SongRows(AppCore& a) : fA(a) {}
  std::string describe() const override { return "songs of the set"; }
  int count() const override { return (int)fA.setList().songs().size(); }
  bool drags() const override { return true; }
  void moved(int from, int to) override { fA.setList().move(from, to); }
  void row(SkCanvas* c, const ui::Ctx& x, int i, const SkRect& q, bool hot) override {
    const SetSong& s = fA.setList().songs()[(size_t)i];
    const bool now = fA.setList().now() == i;
    face(c, q, hot ? ui::shade(x.th.strip, x.th.light ? -0.05f : 0.06f) : x.th.strip);
    if (now) c->drawRect(SkRect::MakeXYWH(q.left(), q.top() + 4, 3, q.height() - 8), fillP(ui::loopCol()));
    const std::string n = std::to_string(i + 1), say = s.missing ? "file not found" : std::to_string(s.parts.size()) + (s.parts.size() == 1 ? " part" : " parts") + (s.onward ? ", goes on" : "");
    textAt(c, x, n, q.left() + 10, q.top() + 18.5f, 12, x.th.mut);
    const float w = ui::textW(x, say, 11);
    textAt(c, x, say, q.right() - 8 - w, q.top() + 18, 11, s.missing ? x.th.warn : x.th.lab);
    textAt(c, x, ui::cutTo(x, s.name, 13, q.width() - 48 - w), q.left() + 30, q.top() + 18.5f, 13, x.th.ink, false, now);
  }
  void press(int i, bool) override { if (fA.setList().now() != i) fA.openSong(fA.setList().songs()[(size_t)i].path); }
  void menu(int i, SkPoint at) override {
    SetList* S = &fA.setList();
    const SetSong s = S->songs()[(size_t)i];
    // the set may change while the menu is open
    auto with = [S, i, path = s.path](std::function<void(int)> f) { return [S, i, path, f] { if (i < (int)S->songs().size() && S->songs()[(size_t)i].path == path) f(i); }; };
    std::vector<ui::MenuItem> v{head(s.name)};
    v.push_back({"Open it here to prepare it", with([a = &fA](int k) { if (a->setList().now() != k) a->openSong(a->setList().songs()[(size_t)k].path); })});
    ui::MenuItem o{"Goes on by itself", with([S](int k) { S->setOnward(k, !S->songs()[(size_t)k].onward); })};
    o.onOff = true;
    o.checked = s.onward;
    o.sub = "it plays through, then the next song follows";
    v.push_back(std::move(o));
    if (s.parts.size() > 1) {
      ui::MenuItem from{"Starts with", {}};
      for (size_t k = 0; k < s.parts.size(); ++k) {
        ui::MenuItem m{s.parts[k].name, with([S, id = s.parts[k].id](int j) { S->startWith(j, id); })};
        m.check = true;
        m.checked = s.from == s.parts[k].id || (s.from.empty() && !k);
        from.kids.push_back(std::move(m));
      }
      v.push_back(std::move(from));
    }
    v.push_back({"-"});
    ui::MenuItem rm{"Take it out of the set", with([S](int k) { S->remove(k); })};
    rm.sub = "the song's file stays";
    v.push_back(std::move(rm));
    ui::openMenu(*window(), std::move(v), at);
  }
  std::string hintAt(SkPoint p) const override { return at(p) < 0 ? std::string() : "Click: open it to prepare it · Drag: another place · Right-click: how it starts and ends"; }

 private:
  AppCore& fA;
};

class PartRows : public Rows {
 public:
  PartRows(AppCore& a, LiveSetup* o) : fA(a), fO(o) {}
  std::string describe() const override { return "parts of the song"; }
  song::Song* S() const { return fA.arrangement()->song(); }
  int count() const override { return S() ? (int)S()->sections.size() : 0; }
  int section(int i) const { return S()->partOrder()[(size_t)i]; }
  void row(SkCanvas* c, const ui::Ctx& x, int i, const SkRect& q, bool hot) override {
    ui::ArrangeScreen* A = fA.arrangement();
    const int k = section(i);
    const song::Section& s = S()->sections[(size_t)k];
    const bool mine = fO->part() == k, plays = A->livePlay().on() && A->livePlay().part() == s.id;
    SkColor f = ui::mix(s.color, x.th.strip, mine ? 0.42f : 0.14f);
    if (hot) f = ui::shade(f, x.th.light ? -0.05f : 0.06f);
    face(c, q, f);
    c->drawRect(SkRect::MakeXYWH(q.left(), q.top() + 4, 3, q.height() - 8), fillP(s.color));
    int n = 0;
    for (const song::PartMacro& m : S()->partMacros(k)) n += !m.to.empty();
    std::string say = ui::partSays(A, s);
    if (n) say += "  \xC2\xB7  " + std::to_string(n) + (n == 1 ? " dial" : " dials");
    if (plays) say = "plays  \xC2\xB7  " + say;
    const float w = ui::textW(x, say, 11);
    textAt(c, x, say, q.right() - 8 - w, q.top() + 18, 11, mine ? x.th.ink : x.th.lab);
    textAt(c, x, ui::cutTo(x, s.name, 13, q.width() - 28 - w), q.left() + 12, q.top() + 18.5f, 13, x.th.ink, false, mine);
  }
  void press(int i, bool twice) override {
    const std::string id = S()->sections[(size_t)section(i)].id;
    fO->choose(id);
    if (twice) fA.arrangement()->renameSection(section(i));
  }
  void menu(int i, SkPoint at) override { fA.arrangement()->partMenu(section(i), at); }
  std::string hintAt(SkPoint p) const override { return at(p) < 0 ? std::string() : "Click: its dials below · Double-click: rename · Right-click: how often it plays, length, its own mix"; }

 private:
  AppCore& fA;
  LiveSetup* fO;
};
}  // namespace

const std::vector<LiveSetup::Form>& LiveSetup::forms() {
  static const std::vector<Form> f = {
      {"Song", "Intro, two verses and choruses, bridge, outro", {{"Intro", 8}, {"Verse", 16}, {"Chorus", 16}, {"Verse 2", 16}, {"Chorus 2", 16}, {"Bridge", 8}, {"Outro", 8}}},
      {"Club", "Intro, build, drop, break, build, drop, outro", {{"Intro", 16}, {"Build", 8}, {"Drop", 16}, {"Break", 16}, {"Build 2", 8}, {"Drop 2", 16}, {"Outro", 16}}},
      {"Eight loops", "Eight parts of 4 bars, one for each button of the Push", {{"Loop 1", 4}, {"Loop 2", 4}, {"Loop 3", 4}, {"Loop 4", 4}, {"Loop 5", 4}, {"Loop 6", 4}, {"Loop 7", 4}, {"Loop 8", 4}}}};
  return f;
}

void LiveSetup::build(const Form& f) {
  ui::ArrangeScreen* A = fA.arrangement();
  song::Song* S = A->song();
  if (!S) return;
  bool empty = S->sections.empty();
  for (const song::Track& t : S->tracks) empty &= t.clips.empty();
  const double bar = std::max(0.25, S->sigs.pos(1e-6).len);
  double at = 0;
  int first = -1, n = 0;
  for (const auto& [name, bars] : f.parts) {
    if (n) S->amendNext();  // one step back takes all of them
    const SkColor col = song::sectionColors()[(size_t)n++ % song::sectionColors().size()];
    const int i = empty ? S->addSection(name, at, bars * bar, col) : S->addSidePart(name, bars * bar, col);
    at += bars * bar;
    if (first < 0 && i >= 0) { S->nameParts(); first = 0; fPart = S->sections[(size_t)i].id; }
  }
  S->nameParts();
  A->edited(true);
  sync();
}

LiveSetup::LiveSetup(AppCore& a) : fA(a), fArr(a.arrangement()) {
  ui::ArrangeScreen* A = a.arrangement();
  // songs and parts scroll, the dials stay in sight under them; in a small window all of it scrolls
  const bool room = a.ui().size().height() > 760;
  fScroll = add<ui::ScrollView>();
  fScroll->grow().shrink(1);
  View* v = fScroll->content();
  v->gap(6).padding(0, 0);
  auto title = [&](const char* t, View* to = nullptr) {
    View* r = (to ? to : v)->add<View>();
    r->row().alignItems(1).gap(6);
    r->add<Label>(t, 3, Label::Ink, 600)->oneLine();
    return r;
  };
  // 1. the songs
  View* r = title("Songs");
  fSet = r->add<ui::FaceButton>(ui::FaceButton::Drop, "", a.setList().names()[(size_t)a.setList().set()], [this] { sets(under(fSet)); });
  fSet->tip = "Another set, a new one, the Set list window";
  r->add<View>()->grow();
  r->add<Button>("Add this", [this] { fA.setList().addShown(); })->tip = "The song on screen goes to the end of the set";
  r->add<Button>("Add\u2026", [this] { fA.host().openFileDialog([a = &fA](std::vector<std::string> f) { if (!f.empty()) a->setList().add(f); }); })->tip = "Choose .421 songs";
  fNoSongs = v->add<Label>("The songs of your show, in a row. While Live is on, the next one takes over without a gap.", 1, Label::Lab);
  fNoSongs->lines(3);
  fSongs = v->add<SongRows>(a);
  // 2. the parts of the one on screen
  r = title("Parts of this song");
  r->padding(8, 0);
  r->add<View>()->grow();
  fAddPart = r->add<Button>("Add part", [this] { fA.arrangement()->newPartMenu(under(fAddPart)); })->drop();
  fAddPart->tip = "An empty one, or a copy with its clips";
  Button* plan = r->add<ui::FaceButton>(ui::FaceButton::Drop, "", "Build ahead", [] {});
  plan->tip = "A whole song of empty parts, to fill as you like";
  plan->onClick = [this, plan] {
    std::vector<ui::MenuItem> m;
    for (const Form& f : forms()) { m.push_back({f.name, [this, &f] { build(f); }}); m.back().sub = f.says; }
    ui::openMenu(*window(), std::move(m), under(plan));
  };
  fNoParts = v->add<Label>("A song in Live is a row of parts. Add one, or build a whole song ahead.", 1, Label::Lab);
  fNoParts->lines(3);
  fParts = v->add<PartRows>(a, this);
  // 3. the eight dials
  View* low = room ? add<View>() : v;
  if (room) low->gap(6).shrink(0);
  r = title("Dials of", low);
  r->padding(8, 0);
  fOf = r->add<Label>("", 3, Label::Accent, 600);
  fOf->oneLine().grow().shrink(1);
  r->add<Button>("Copy to all", [this] { ui::copyHands(fA.arrangement(), part()); sync(); })->tip = "Every part gets these dials. Then change their values part by part";
  fNoDials = low->add<Label>("The eight dials over the Push's display while Live is on. Press Map, then click any knob or fader in Fortuan.", 1, Label::Lab);
  fNoDials->lines(3);
  fDialBox = low->add<View>();
  fDialBox->gap(10);
  View* line = nullptr;
  for (int m = 0; m < 8; ++m) {
    if (m % 4 == 0) { line = fDialBox->add<View>(); line->row().justify(3); }
    View* cell = line->add<View>();
    cell->width(74).alignItems(1).gap(4);
    ui::Dial* d = fDials[m] = cell->add<ui::Dial>("Macro " + std::to_string(m + 1), ui::Dial::kStd);
    d->defaultValue = 0;
    d->format = [](float q) { return std::to_string((int)std::lround(q * 100)) + " %"; };
    d->onPress = [this, A, m] { A->holdPartHand(part(), m, true); };
    d->onChange = [this, A, m](float q) { A->turnPartHand(part(), m, q); };
    d->onRelease = [this, A, m] { A->holdPartHand(part(), m, false); };
    d->onMenu = [this, A, m](SkPoint at) { ui::openHandMenu(A, part(), m, at); };
    cell->add<View>()->grow();
    fMaps[m] = cell->add<Button>("Map", [this, A, m] { A->mapPartHand(part(), m); });
    fMaps[m]->width(66);
    fMaps[m]->tip = "Put knobs on this dial: press this, then click any knob or fader";
  }
  View* f = add<View>();
  f->row().gap(6).padding(8, 0).alignItems(1);
  fLive = f->add<Button>("Live", [this] { fA.frame().cmds.run("live.on"); });
  fLive->tip = "The part you are in goes round until you choose another, here or on the Push";
  f->add<Button>("Stage window", [this] { ui::toggleStage(fA.arrangement()); })->tip = "Large part buttons, the countdown, XY pad and Fill";
  f->add<View>()->grow();
  f->add<Button>("Live on the Push", [this] { if (ctl::Controllers* c = fA.controllers(); c && c->hub().push()) c->hub().push()->goPage(ctl::pic::Session); })->tip = "Shows the parts on the Push";

  auto stale = [this] { fStale = true; wakeAt(now()); };
  A->liveWatch[this] = stale;
  a.setList().watch[this] = stale;
  sync();
}
LiveSetup::~LiveSetup() {
  if (View::alive(fArr)) fArr->liveWatch.erase(this);
  if (SetList* s = fA.setListIf()) s->watch.erase(this);
}
void LiveSetup::wake(double) { if (std::exchange(fStale, false)) sync(); }

int LiveSetup::part() const {
  const ui::ArrangeScreen* A = fA.arrangement();
  const song::Song* S = A->song();
  if (!S) return -1;
  if (const int i = fPart.empty() ? -1 : S->partById(fPart); i >= 0) return i;
  if (const int i = A->handsPart(); i >= 0) return i;
  return S->sections.empty() ? -1 : S->partOrder()[0];
}
void LiveSetup::choose(const std::string& id) {
  fPart = id;
  if (fA.arrangement()->mapping() >= 0) fA.arrangement()->mapPartHand(-1, -1);
  sync();
}

void LiveSetup::sync() {
  ui::ArrangeScreen* A = fA.arrangement();
  song::Song* S = A->song();
  if (!S) return;
  if (!S->sections.empty()) S->nameParts();
  SetList& L = fA.setList();
  fSet->setText(L.names()[(size_t)L.set()]);
  fNoSongs->setHidden(!L.songs().empty());
  static_cast<Rows*>(fSongs)->sync();
  fNoParts->setHidden(!S->sections.empty());
  static_cast<Rows*>(fParts)->sync();
  const int p = part();
  fOf->setText(p < 0 ? "no part yet" : S->sections[(size_t)p].name);
  bool any = false;
  for (int m = 0; m < 8; ++m) {
    any |= !A->partHand(p, m).to.empty();
    ui::showHand(A, fDials[m], p, m);
    const size_t n = A->partHand(p, m).to.size();
    const bool on = A->mapping() == m && p >= 0 && A->mappingPart() == S->sections[(size_t)p].id;
    fMaps[m]->setText(on ? "Mapping" : !n ? "Map" : std::to_string(n) + (n == 1 ? " knob" : " knobs"));
    fMaps[m]->setOn(on);
    fMaps[m]->setEnabled(p >= 0);
  }
  fNoDials->setHidden(any);
  fLive->setText(A->livePlay().on() ? "Live is on" : "Switch Live on");
  fLive->setOn(A->livePlay().on());
}

void LiveSetup::sets(SkPoint at) {
  SetList* s = &fA.setList();
  std::vector<ui::MenuItem> v;
  const std::vector<std::string> names = s->names();
  for (int i = 0; i < (int)names.size(); ++i) {
    ui::MenuItem m{names[(size_t)i], [s, i] { s->pickSet(i); }};
    m.check = true;
    m.checked = i == s->set();
    v.push_back(std::move(m));
  }
  v.push_back({"-"});
  v.push_back({"New set\u2026", [this, s] { ui::askText(fA.ui(), "New set", "Set " + std::to_string(s->names().size() + 1), [s](const std::string& n) { if (!n.empty()) s->newSet(n); }); }});
  v.push_back({"Rename\u2026", [this, s] { ui::askText(fA.ui(), "Rename the set", s->names()[(size_t)s->set()], [s](const std::string& n) { s->renameSet(n); }); }});
  v.push_back({"Set list window", [this] { fA.frame().cmds.run("set.list"); }});
  ui::openMenu(*window(), std::move(v), at);
}

std::unique_ptr<ui::View> makeLiveSetup(AppCore& a) { return std::make_unique<LiveSetup>(a); }

}  // namespace fn
