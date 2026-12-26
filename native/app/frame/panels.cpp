#include "frame/panels.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>

#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "core/safe_text.h"
#include "frame/splash.h"
#include "core/ui/win_tab.h"
#include "include/core/SkImage.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

namespace {

// a clickable list row with a coloured left bar when current
class ListRow : public View {
 public:
  ListRow(std::string a, std::string b, std::string c, std::function<void(int clicks)> click) : fClick(std::move(click)) {
    cursor = Cursor::Point;
    row().alignItems(1).gap(8).padding(4, 8);
    fA = add<Label>(std::move(a), 2, Label::Ink, 600);
    fB = add<Label>(std::move(b), 2, Label::Lab);
    fB->grow();
    fC = add<Label>(std::move(c), 1, Label::Mut);
  }
  std::function<void(SkPoint)> onMenu;  // right-click
  void setNote(const std::string& t) { fC->setText(t); }
  void setCurrent(bool c) { if (c != fCur) { fCur = c; invalidate(); } }
  void dim(bool d) { fA->setRole(d ? Label::Dis : Label::Ink); fB->setRole(d ? Label::Dis : Label::Lab); }
  void paint(SkCanvas* c, const Ctx& x) override {
    if (!fCur && !hovered()) return;
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(fCur ? ui::accentBody(withAlpha(x.th.accentFill, 0.8f)) : ui::faceBody(withAlpha(x.th.accentFill, 0.3f)));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), ui::ctlCorner(x.th.radius), ui::ctlCorner(x.th.radius)), p);
  }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 1 && onMenu) { onMenu({e.x, e.y}); return true; }
    if (e.kind == PointerEvent::Up && e.button == 0 && fClick) { fClick(e.clicks); return true; }
    return e.kind == PointerEvent::Down;
  }
  std::string describe() const override { return fA->text() + " " + fB->text(); }

 private:
  std::function<void(int)> fClick;
  Label *fA, *fB, *fC;
  bool fCur = false;
};

// a recent song: the large picture its file carries, its name and folder under it. The pictures are read one per frame after
// the start screen opened, so it opens at once.
class SongCard : public View {
 public:
  static constexpr float W = 306, PH = 172;  // 16:9
  SongCard(const std::string& path, const StartActions& a, std::function<void()> open) : fPath(path), fPicture(a.picture), fOpen(std::move(open)) {
    cursor = Cursor::Point;
    width(W);
    padding(0).gap(1);
    View* room = add<View>();
    room->height(PH + 5);
    const std::filesystem::path p(std::u8string(path.begin(), path.end()));
    auto u8 = [](const std::filesystem::path& q) { const auto s = q.u8string(); return std::string(s.begin(), s.end()); };
    std::error_code ec;
    fThere = std::filesystem::exists(p, ec);
    fName = add<Label>(u8(p.stem()), 2, fThere ? Label::Ink : Label::Dis, 600);
    fName->lines(1);
    fPlace = add<Label>(fThere ? u8(p.parent_path().filename()) : "The file is not there any more", 1, Label::Mut);
    fPlace->lines(1);
    tip = path;
  }
  bool pending() const { return fThere && fPicture && !fRead; }
  void read() {
    fRead = true;
    fImage = fPicture(fPath, (int)std::lround(W * 2));
    invalidate();
  }
  bool hasPicture() const { return fImage != nullptr; }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkRect r = SkRect::MakeWH(bounds().width(), PH);
    const SkRRect rr = SkRRect::MakeRectXY(r, cardCorner(6), cardCorner(6));
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(x.th.display);
    c->drawRRect(rr, p);
    if (fImage) {
      c->save();
      c->clipRRect(rr, true);
      c->drawImageRect(fImage, r, SkSamplingOptions(SkFilterMode::kLinear, SkMipmapMode::kLinear));
      c->restore();
    } else if (!pending()) {
      const std::string t = fThere ? "Save this song to give it a picture" : "";
      SkFont f = x.text.ui();
      p.setColor(x.th.mut);
      utf8::draw(c, t, (r.width() - utf8::width(f, t)) / 2, r.centerY() + 4, f, p);
    }
    p.setStroke(true);
    p.setStrokeWidth(hovered() ? 2.f : 1.f);
    p.setColor(hovered() ? x.th.accent : x.th.line);
    c->drawRRect(SkRRect::MakeRectXY(r.makeInset(0.5f, 0.5f), cardCorner(6), cardCorner(6)), p);
  }
  bool pointer(const PointerEvent& e, SkPoint at) override {
    if (e.kind == PointerEvent::Up && e.button == 0 && bounds().contains(at.x(), at.y())) { auto open = fOpen; open(); return true; }
    return e.kind == PointerEvent::Down && e.button == 0;
  }
  std::string describe() const override { return fName->text() + " " + fPlace->text(); }

 private:
  std::string fPath;
  std::function<sk_sp<SkImage>(const std::string&, int)> fPicture;
  std::function<void()> fOpen;
  sk_sp<SkImage> fImage;
  Label *fName, *fPlace;
  bool fThere = true, fRead = false;
};
class SongCards : public View {  // two beside each other
 public:
  bool tick(double) override {
    for (SongCard* k : cards) if (k->pending()) { k->read(); break; }
    for (SongCard* k : cards) if (k->pending()) return true;
    return false;
  }
  std::vector<SongCard*> cards;
};

class PanelBox : public Box {
 public:
  PanelBox(float w) : Box(Box::Panel2, 8, true) { width(w).padding(14).gap(8); outset = 14; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
};

}  // namespace

// ---- history

std::string agoText(double s) {
  if (s < 5) return "now";
  if (s < 60) return std::to_string((int)s) + " s ago";
  if (s < 3600) return std::to_string((int)(s / 60)) + " min ago";
  if (s < 86400) return std::to_string((int)(s / 3600)) + " h ago";
  return std::to_string((int)(s / 86400)) + " d ago";
}

View* openHistory(Window& w, HistoryModel& m, SkPoint at, int dir, std::function<void()> older, const std::string& customise, std::function<void()> onCustomise) {
  auto box = std::make_unique<PanelBox>(380);
  PanelBox* b = box.get();
  std::vector<HistoryEntry> redo, undo;
  if (dir >= 0) redo = m.redoList();
  if (dir <= 0) undo = m.undoList();
  const size_t n = redo.size() + undo.size();
  View* top = b->add<View>();
  top->row().alignItems(1);
  top->add<Label>(std::to_string(n) + (n == 1 ? " step" : " steps"), 1, Label::Mut);
  addWinTab(b, top, dir < 0 ? "Undo history" : dir > 0 ? "Redo history" : "History");
  ScrollView* sv = b->add<ScrollView>();
  sv->height(300);
  View* c = sv->content();
  c->gap(1);
  Window* win = &w;
  const double t = (double)std::time(nullptr);
  auto entry = [&](const HistoryEntry& e, int steps) {
    const std::string when = e.time > 0 ? agoText(t - e.time) : "";
    auto* r = c->add<ListRow>(e.verb, e.name + (e.detail.empty() ? "" : (e.name.empty() ? "" : " · ") + e.detail), when,
                              [&m, win, b, steps](int) { win->closeLayer(b); m.jump(steps); });
    r->tip = std::string(steps < 0 ? "Undo " : "Redo ") + std::to_string(std::abs(steps)) + (std::abs(steps) == 1 ? " step" : " steps");
    return r;
  };
  if (dir == 0)
    for (int i = (int)redo.size() - 1; i >= 0; --i) entry(redo[i], i + 1)->dim(true);  // furthest redo on top: time runs down
  c->add<Label>(n ? "— now —" : dir > 0 ? "Nothing to redo" : "Nothing to undo yet", 1, Label::Accent, 600)->center();
  if (dir > 0)
    for (size_t i = 0; i < redo.size(); ++i) entry(redo[i], (int)i + 1);
  for (size_t i = 0; i < undo.size(); ++i) entry(undo[i], -(int)(i + 1))->setCurrent(dir == 0 && i == 0);
  if (older && dir <= 0) b->add<Button>("Older steps are in the Time Machine", [win, b, older] { win->closeLayer(b); older(); });
  if (onCustomise) b->add<Button>(customise, [win, b, onCustomise] { win->closeLayer(b); onCustomise(); });
  return w.openLayer(std::move(box), at, false, true);
}

// ---- start screen

const std::vector<Template>& builtinTemplates() {
  static const std::vector<Template> t = {
      {"beat", "Beatmaking", "Drums, bass and music groups, vocal chops, FX, reverb and delay returns.", 128},
      {"band", "Band recording", "Drum mics, bass, guitars, keys and vocals in groups, metronome on.", 120},
      {"song", "Songwriter", "Vocal, guitar, piano, drums and bass with the song form marked out.", 100},
      {"voice", "Podcast and voice", "Host and two guests with a voice chain, music and sound effects, a safe master.", 120},
      {"mix", "Mix session", "Drum, bass, music and vocal buses for stems, three returns, a master chain.", 120},
  };
  return t;
}

View* openStart(Window& w, const std::vector<std::string>& recent, StartActions a, bool showAtStart) {
  auto box = std::make_unique<PanelBox>(1006);
  PanelBox* b = box.get();
  Window* win = &w;
  View* top = b->add<View>();
  top->row().alignItems(1).gap(10);
  top->add<Button>("Open a file…", [a, win, b] { win->closeLayer(b); if (a.openFile) a.openFile(); });
  addWinTab(b, top, "Fortuan");
  View* body = b->add<View>();
  body->row().gap(18);
  View* left = body->add<View>();
  left->width(324).gap(6);
  left->add<Label>("New project", 1, Label::Mut, 600);
  auto rows = std::make_shared<std::vector<std::pair<ListRow*, Template>>>();
  auto cur = std::make_shared<std::string>(a.forNew);
  auto notes = [rows, cur] {
    for (auto& [r, t] : *rows) r->setNote(!t.key.empty() && t.key == *cur ? "for new songs" : t.bpm > 0 ? std::to_string((int)t.bpm) : "");
  };
  auto row = [&](View* to, const Template& tc) {
    ListRow* r = to->add<ListRow>(tc.name, tc.hint, "", [a, win, b, tc](int) { win->closeLayer(b); if (a.newFrom) a.newFrom(tc); });
    r->tip = "A new song from it";
    if (tc.key.rfind("my:", 0) == 0 && a.remove) r->onMenu = [a, win, b, tc, cur, notes](SkPoint p) {
      std::vector<ui::MenuItem> m;
      if (tc.key.rfind("my:", 0) == 0 && a.remove) {
        ui::MenuItem del{"Delete template…", [a, win, b, tc] { win->closeLayer(b); a.remove(tc.key); }};
        del.danger = true;
        m.push_back(std::move(del));
      }
      openMenu(*win, std::move(m), p);
    };
    rows->push_back({r, tc});
  };
  row(left, {"", "Empty song", "One instrument and one audio track", 120});
  for (auto& t : builtinTemplates()) row(left, t);
  left->add<Label>("Your templates", 1, Label::Mut, 600);
  if (a.mine.empty()) left->add<Label>("File > Save as template… puts the open song here.", 2, Label::Mut);
  View* own = left;
  if (a.mine.size() > 6) {
    auto* sv = left->add<ScrollView>();
    sv->height(170);
    own = sv->content();
  }
  for (auto& t : a.mine) row(own, t);
  notes();
  SongCards* cards = nullptr;
  View* right = body->add<View>();
  right->width(SongCard::W * 2 + 24).gap(6);
  right->add<Label>("Recent songs", 1, Label::Mut, 600);
  if (recent.empty()) right->add<Label>("Songs you open or save show up here.", 2, Label::Mut);
  else {
    auto* sv = right->add<ScrollView>();
    sv->height(recent.size() > 2 ? 440.f : 214.f);
    SongCards* grid = sv->content()->add<SongCards>();
    grid->gap(12);
    View* two = nullptr;
    for (size_t i = 0; i < recent.size(); ++i) {
      if (i % 2 == 0) { two = grid->add<View>(); two->row().gap(12); }
      const std::string p = recent[i];
      grid->cards.push_back(two->add<SongCard>(p, a, [a, win, b, p] { win->closeLayer(b); if (a.openRecent) a.openRecent(p); }));
    }
    cards = grid;
  }
  View* foot = b->add<View>();
  foot->row().alignItems(1).gap(8);
  foot->add<Toggle>(showAtStart, [a](bool on) { if (a.showAtStart) a.showAtStart(on); });
  foot->add<Label>("Show this at start-up", 2, Label::Lab);
  foot->add<View>()->grow();
  foot->add<Button>("Close", [win, b] { win->closeLayer(b); })->setOn(true);
  View* v = w.openLayer(std::move(box), {0, 0}, true);
  if (cards) cards->animate();
  return v;
}

}  // namespace fn::frame
