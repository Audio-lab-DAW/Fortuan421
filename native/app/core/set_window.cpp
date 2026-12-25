// Fortuan Native: the Set list window (docs/native-ui/set-list.md; the list and the changes: core/set_list.h). A card for every
// song with its parts as buttons, in the look of the row of parts above the ruler. Drawn again when the set, or what a song of it
// does, changes; nothing here moves on a clock.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/live_row.h"
#include "arrange/loop_hand.h"
#include "core/app_core.h"
#include "core/set_list.h"
#include "core/ui/face_button.h"
#include "core/ui/widgets.h"
#include "frame/frame.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "include/effects/SkDashPathEffect.h"
#include "rest/rest_util.h"
#include "song/live_play.h"

namespace fn {
using ui::fillP;
using ui::lineP;
using ui::textAt;
using ui::textW;
using ui::withAlpha;
namespace {

constexpr float kW = 560, kHead = 30, kChipW = 100, kChipH = 28, kGap = 4, kSide = 10, kPassW = 116, kBetween = 6, kMostH = 470;

std::string cutTo(const ui::Ctx& x, std::string s, float size, float room) {
  if (room <= 0) return {};
  if (textW(x, s, size) <= room) return s;
  while (!s.empty()) {
    utf8::pop(s);
    if (textW(x, s + "…", size) <= room) return s + "…";
  }
  return s;
}

class SetView : public ui::View {
 public:
  explicit SetView(AppCore& a) : fA(a), fS(a.setList()) { clips = true; outset = 0; }
  std::string describe() const override { return "set list"; }

  struct Hit { int song = -1, part = -1; bool pass = false; bool operator==(const Hit&) const = default; };
  int columns() const { return std::max(1, (int)((width() - 2 * kSide + kGap) / (kChipW + kGap))); }
  float width() const { return bounds().width() > 50 ? bounds().width() : kW - 28; }
  float tall(int i) const {
    const int n = (int)fS.songs()[(size_t)i].parts.size();
    return kHead + (n ? (float)((n + columns() - 1) / columns()) * (kChipH + kGap) + 6 : 4);
  }
  SkRect card(int i) const {
    float y = 0;
    for (int k = 0; k < i; ++k) y += tall(k) + kBetween;
    return SkRect::MakeXYWH(0, y, width(), tall(i));
  }
  SkRect chip(int i, int p) const {
    const SkRect c = card(i);
    const int n = columns();
    return SkRect::MakeXYWH(kSide + (float)(p % n) * (kChipW + kGap), c.top() + kHead + (float)(p / n) * (kChipH + kGap), kChipW, kChipH);
  }
  SkRect pass(int i) const { const SkRect c = card(i); return SkRect::MakeXYWH(c.right() - 6 - kPassW, c.top() + 5, kPassW, 20); }
  float total() const { return fS.songs().empty() ? 96 : card((int)fS.songs().size() - 1).bottom(); }

  void sync() {
    if (const float h = total(); h != fH) { fH = h; height(h); relayout(); }
    invalidate();
  }

  void paint(SkCanvas* c, const ui::Ctx& x) override {
    const ui::Theme& th = x.th;
    const auto& L = fS.songs();
    if (L.empty()) {
      textAt(c, x, "The songs of a show, in a row", kSide, 26, 13, th.ink);
      textAt(c, x, "Add your .421 songs, or drop their files here. While Live is on, the next one is loaded", kSide, 48, 11.5f, th.lab);
      textAt(c, x, "ahead, so it takes over on the bar without a gap.", kSide, 64, 11.5f, th.lab);
      return;
    }
    const song::LivePlay& P = fA.arrangement()->livePlay();
    const float r = ui::ctlCorner(5);
    for (int i = 0; i < (int)L.size(); ++i) {
      const SetSong& s = L[(size_t)i];
      const SkRect q = card(i);
      const SetList::Look k = fS.look(i);
      const bool now = k == SetList::Look::Now, waits = k == SetList::Look::Waits;
      c->drawRRect(SkRRect::MakeRectXY(q, r, r), fillP(fHot.song == i && fHot.part < 0 && !fHot.pass ? ui::shade(th.strip, th.light ? -0.03f : 0.04f) : th.strip));
      if (now || waits) edge(c, q, r, now ? ui::loopCol() : th.accent, waits);
      const float base = q.top() + 19.5f;
      const std::string n = std::to_string(i + 1);
      textAt(c, x, n, q.left() + kSide + 14 - textW(x, n, 11), base, 11, th.lab);
      // right to left: what comes after the song, what the song does now; then the name has the rest
      const SkRect g = pass(i);
      c->drawRRect(SkRRect::MakeRectXY(g, r, r), fillP(s.onward ? withAlpha(th.accent, 0.22f) : withAlpha(th.ink, fHot.song == i && fHot.pass ? 0.12f : 0.06f)));
      const std::string rule = s.onward ? "Goes on by itself" : "Waits for you";
      textAt(c, x, rule, std::round(g.centerX() - textW(x, rule, 11) / 2), g.top() + 14, 11, s.onward ? th.ink : th.lab);
      float right = g.left() - 10;
      const float left = q.left() + kSide + 22;
      std::string say = fS.words(i);
      if (say.empty() && s.bpm <= 0) say = "reading the song";
      const float nameW = std::min(textW(x, s.name, 13), 180.f);
      say = cutTo(x, say, 11, right - left - nameW - 60);
      const float w = textW(x, say, 11);
      textAt(c, x, say, right - w, base, 11, k == SetList::Look::Missing ? th.rec : waits ? th.accent : th.lab);
      right -= w + 10;
      const std::string name = cutTo(x, s.name, 13, std::max(60.f, right - left - 50));
      textAt(c, x, name, left, base, 13, th.ink, false, now);
      if (s.bpm > 0) {
        char t[24];
        std::snprintf(t, sizeof t, std::fabs(s.bpm - std::round(s.bpm)) < 0.005 ? "%.0f BPM" : "%.2f BPM", s.bpm);
        const float at = left + textW(x, name, 13) + 10;
        if (at + textW(x, t, 11) < right) textAt(c, x, t, at, base, 11, th.lab);
      }
      const std::string from = i == fS.next() ? fS.nextPart() : s.from;
      for (int p = 0; p < (int)s.parts.size(); ++p) {
        const SetPart& t = s.parts[(size_t)p];
        const SkRect b = chip(i, p);
        const bool plays = now && P.on() && P.part() == t.id, comes = now && P.waiting() == t.id;
        const bool first = !s.parts.empty() && (t.id == from || (p == 0 && std::none_of(s.parts.begin(), s.parts.end(), [&](const SetPart& o) { return o.id == from; })));
        SkColor f = ui::mix(t.color, th.strip, plays ? 0.30f : 0.14f);
        if (fHot.song == i && fHot.part == p) f = ui::shade(f, th.light ? -0.05f : 0.08f);
        c->drawRRect(SkRRect::MakeRectXY(b, r, r), fillP(f));
        c->save();
        c->clipRRect(SkRRect::MakeRectXY(b, r, r), true);
        c->drawRect(SkRect::MakeXYWH(b.left(), b.top(), 3, b.height()), fillP(t.color));
        c->restore();
        if (first && !now) ui::playArrow(c, {b.right() - 9, b.centerY()}, 3.5f, waits ? th.accent : th.lab);
        textAt(c, x, cutTo(x, t.name, 12, b.width() - (first && !now ? 26 : 14)), b.left() + 9, b.centerY() + 4, 12, th.ink, false, plays);
        if (plays || comes || (waits && first)) edge(c, b, r, plays ? ui::loopCol() : th.accent, !plays);
      }
    }
    if (fTo >= 0) {  // where the song in the hand goes
      const float y = fTo < (int)L.size() ? card(fTo).top() - kBetween / 2 : total();
      c->drawRect(SkRect::MakeLTRB(0, std::max(0.f, y - 1), width(), std::max(2.f, y + 1)), fillP(th.accent));
    }
  }

  Hit at(SkPoint p) const {
    for (int i = 0; i < (int)fS.songs().size(); ++i) {
      if (!card(i).contains(p.x(), p.y())) continue;
      if (pass(i).contains(p.x(), p.y())) return {i, -1, true};
      for (int k = 0; k < (int)fS.songs()[(size_t)i].parts.size(); ++k) if (chip(i, k).contains(p.x(), p.y())) return {i, k, false};
      return {i, -1, false};
    }
    return {};
  }

  void hoverChanged() override { View::hoverChanged(); if (!hovered()) hot({}); }
  std::string hintAt(SkPoint p) const override {
    const Hit h = at(p);
    if (h.song < 0) return {};
    const SetSong& s = fS.songs()[(size_t)h.song];
    if (h.pass) return s.onward ? "It plays through, then the next song follows. Click: its parts wait for you" : "Its parts go round until you choose. Click: it plays through and the next song follows";
    const bool again = fS.look(h.song) == SetList::Look::Waits;
    if (h.part >= 0) return "Click: play " + s.parts[(size_t)h.part].name + (h.song == fS.now() ? "" : " of " + s.name) + " · Right-click: start the song with it";
    return (again ? "Click: don't change the song" : "Click: play " + s.name) + " · Drag: another place in the set · Right-click: more";
  }

  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Move) {
      if (fPress >= 0 && window() && window()->captured() == this) {
        if (!fDrags && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) > 4) fDrags = true;
        if (fDrags) {
          int to = (int)fS.songs().size();
          for (int i = (int)fS.songs().size() - 1; i >= 0; --i) if (p.y() < card(i).centerY()) to = i;
          if (to != fTo) { fTo = to; invalidate(); }
        }
        return true;
      }
      hot(at(p));
      return false;
    }
    if (e.kind == PointerEvent::Leave) { hot({}); return false; }
    const Hit h = at(p);
    if (e.kind == PointerEvent::Down) {
      fPress = -1;
      fDrags = false;
      if (h.song < 0 || e.clicks > 1) return true;
      if (e.button == 1) { menu(h, {winRect().left() + p.x() * winScale(), winRect().top() + p.y() * winScale()}); return true; }
      if (e.button != 0) return true;
      if (h.pass) fS.setOnward(h.song, !fS.songs()[(size_t)h.song].onward);
      else if (h.part >= 0) fS.play(h.song, std::string(fS.songs()[(size_t)h.song].parts[(size_t)h.part].id));
      else { fPress = h.song; fP0 = p; }
      return true;
    }
    if (e.kind == PointerEvent::Up && fPress >= 0) {
      const int from = std::exchange(fPress, -1), to = std::exchange(fTo, -1);
      invalidate();
      if (!std::exchange(fDrags, false)) fS.play(from);
      else if (to >= 0) fS.move(from, to > from ? to - 1 : to);
      return true;
    }
    return true;
  }

 private:
  static void edge(SkCanvas* c, const SkRect& q, float r, SkColor col, bool dashed) {
    SkPaint e = lineP(col, 1.5f);
    e.setAntiAlias(true);
    static const SkScalar on[2] = {4, 3};
    if (dashed) e.setPathEffect(SkDashPathEffect::Make(SkSpan<const SkScalar>(on, 2), 0));
    c->drawRRect(SkRRect::MakeRectXY(q.makeInset(0.75f, 0.75f), r, r), e);
  }
  void hot(const Hit& h) { if (!(h == fHot)) { fHot = h; invalidate(); } }
  void menu(const Hit& h, SkPoint at) {
    const SetSong s = fS.songs()[(size_t)h.song];
    // the menu may stay open while the set changes: the song is looked up again
    auto with = [this, path = s.path, i = h.song](std::function<void(int)> f) {
      return [this, path, i, f] { if (i < (int)fS.songs().size() && fS.songs()[(size_t)i].path == path) f(i); };
    };
    auto entry = [](std::string label, std::function<void()> run, std::string sub = {}) { ui::MenuItem m{std::move(label), std::move(run)}; m.sub = std::move(sub); return m; };
    std::vector<ui::MenuItem> v;
    ui::MenuItem head = entry(h.part >= 0 ? s.name + ": " + s.parts[(size_t)h.part].name : s.name, {});
    head.head = true;
    v.push_back(head);
    if (h.part >= 0) {
      const std::string id = s.parts[(size_t)h.part].id;
      v.push_back(entry("Play this part", with([this, id](int i) { fS.play(i, id); })));
      ui::MenuItem f = entry("Start the song with this part", with([this, id](int i) { fS.startWith(i, id); }));
      f.check = true;
      f.checked = s.from == id || (s.from.empty() && h.part == 0);
      v.push_back(f);
    } else {
      v.push_back(entry("Play it", with([this](int i) { fS.play(i); })));
      ui::MenuItem o = entry("Goes on by itself", with([this](int i) { fS.setOnward(i, !fS.songs()[(size_t)i].onward); }), "it plays through, then the next song follows");
      o.onOff = true;
      o.checked = s.onward;
      v.push_back(o);
      v.push_back(entry("Open it in a tab", with([this, path = s.path](int) { fA.openSong(path); }), "to change something in it"));
      v.push_back({"-"});
      v.push_back(entry("Take it out of the set", with([this](int i) { fS.remove(i); }), "the song's file stays"));
    }
    ui::openMenu(*window(), std::move(v), at);
  }
  AppCore& fA;
  SetList& fS;
  Hit fHot;
  float fH = 0;
  int fPress = -1, fTo = -1;
  bool fDrags = false;
  SkPoint fP0{0, 0};
};

class SetSheet : public rest::Sheet {
 public:
  explicit SetSheet(AppCore& a) : Sheet("Set list", kW), fA(a) {
    note->setHidden(true);
    View* r = body->add<View>();
    r->row().alignItems(1).gap(8);
    fName = r->add<ui::FaceButton>(ui::FaceButton::Drop, "", a.setList().names()[(size_t)a.setList().set()], [this] { sets(); });
    fName->tip = "Another set, a new one, its name";
    r->add<View>()->grow();
    fThis = r->add<ui::FaceButton>(ui::FaceButton::Key, "", "Add this song", [this] { fA.setList().addShown(); });
    fThis->tip = "Put the song on screen at the end of the set";
    ui::Button* add = r->add<ui::FaceButton>(ui::FaceButton::Key, "", "Add songs…", [this] {
      fA.host().openFileDialog([a = &fA](std::vector<std::string> f) { if (!f.empty()) a->setList().add(f); });
    });
    add->tip = "Choose .421 files. You can also drop them here";
    fScroll = body->add<ui::ScrollView>();
    fView = fScroll->content()->add<SetView>(a);
    View* f = body->add<View>();
    f->row().alignItems(1).gap(8);
    fSay = f->add<ui::Label>("", 1, ui::Label::Lab);
    fSay->lines(1).grow().shrink(1);
    fLast = f->add<ui::FaceButton>(ui::FaceButton::Key, "", "Last song", [this] { fA.frame().cmds.run("set.prev"); });
    fNext = f->add<ui::FaceButton>(ui::FaceButton::Key, "", "Next song", [this] { fA.frame().cmds.run("set.next"); });
    fNext->tip = "While Live plays it waits for the next bar, like a part. Press again: it does not change. Key: Shift+N";
    a.setList().onChanged = [this] { sync(); };
    sync();
  }
  ~SetSheet() override { fA.setList().onChanged = nullptr; }
  void sync() {
    SetList& S = fA.setList();
    fName->setText(S.names()[(size_t)S.set()]);
    const float h = std::min(kMostH, fView->total() + 2);
    if (h != fH) { fH = h; fScroll->height(h); fScroll->relayout(); }
    fView->sync();
    const bool live = fA.arrangement()->livePlay().on();
    const int n = (int)S.songs().size();
    fNext->setEnabled(n > 0);
    fLast->setEnabled(n > 0 && S.now() > 0);
    fSay->setText(!n ? "" : !live ? "Switch Live on: then the next song takes over without a gap" : S.now() < 0 ? "The song on screen is not in this set" : S.next() < 0 ? "This is the last song" : "");
  }
  SetView* view() const { return fView; }

 private:
  void sets() {
    SetList& S = fA.setList();
    SetList* s = &S;
    std::vector<ui::MenuItem> v;
    const std::vector<std::string> names = S.names();
    for (int i = 0; i < (int)names.size(); ++i) {
      ui::MenuItem m{names[(size_t)i], [s, i] { s->pickSet(i); }};
      m.check = true;
      m.checked = i == S.set();
      v.push_back(std::move(m));
    }
    v.push_back({"-"});
    v.push_back({"New set…", [this, s] { ui::askText(fA.ui(), "New set", "Set " + std::to_string(s->names().size() + 1), [s](const std::string& n) { if (!n.empty()) s->newSet(n); }); }});
    v.push_back({"Rename…", [this, s] { ui::askText(fA.ui(), "Rename the set", s->names()[(size_t)s->set()], [s](const std::string& n) { s->renameSet(n); }); }});
    ui::MenuItem d{"Delete this set", [this, s] {
      ui::openDialog(fA.ui(), "Delete “" + s->names()[(size_t)s->set()] + "”?", "Only the list goes. The songs stay where they are.", {"Cancel", "Delete"}, [s](int i) { if (i == 1) s->removeSet(); });
    }};
    d.danger = true;
    v.push_back(std::move(d));
    const SkRect r = fName->winRect();
    ui::openMenu(fA.ui(), std::move(v), {r.left(), r.bottom() + 2}, this);
  }
  AppCore& fA;
  ui::FaceButton *fName = nullptr, *fThis = nullptr, *fLast = nullptr, *fNext = nullptr;
  ui::ScrollView* fScroll = nullptr;
  SetView* fView = nullptr;
  ui::Label* fSay = nullptr;
  float fH = -1;
};

SetSheet* theSheet() { return static_cast<SetSheet*>(rest::findSheet("set list")); }
}  // namespace

void openSetList(AppCore& app) {
  if (SetSheet* s = theSheet()) { s->close(); return; }
  rest::Sheet* s = rest::openSheet(app, "set list", std::make_unique<SetSheet>(app));
  const ui::ArrangeScreen* A = app.arrangement();  // under the row of parts, which stays free
  const float top = A->timeline()->winRect().top() + ui::LiveRow::kH - A->liveRowH() + 8;
  app.ui().placeLayer(s, {std::max(8.f, app.ui().size().width() - kW - 16), std::clamp(top, 48.f, std::max(48.f, app.ui().size().height() * 0.4f))});
}

bool setListTakes(AppCore& app, const std::vector<std::string>& files, float x, float y) {
  SetSheet* s = theSheet();
  if (!s || !s->winRect().contains(x, y)) return false;
  std::vector<std::string> songs;
  for (const std::string& f : files) if (f.size() > 4 && f.compare(f.size() - 4, 4, ".421") == 0) songs.push_back(f);
  if (songs.empty()) return false;
  app.setList().add(songs);
  return true;
}

}  // namespace fn
