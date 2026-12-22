#include "frame/panels.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <filesystem>

#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"
#include "frame/splash.h"
#include "yoga/Yoga.h"

namespace fn::frame {
using namespace ui;

namespace {

// a clickable list row with a coloured left bar when current
class ListRow : public View {
 public:
  ListRow(std::string a, std::string b, std::string c, std::function<void(int clicks)> click) : fClick(std::move(click)) {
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
    p.setColor(fCur ? withAlpha(x.th.accentFill, 0.8f) : withAlpha(x.th.accentFill, 0.3f));
    c->drawRRect(SkRRect::MakeRectXY(bounds(), x.th.radius, x.th.radius), p);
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

View* openHistory(Window& w, HistoryModel& m, SkPoint at) {
  auto box = std::make_unique<PanelBox>(380);
  PanelBox* b = box.get();
  b->add<Label>("History", 3, Label::Ink, 600);
  ScrollView* sv = b->add<ScrollView>();
  sv->height(300);
  View* c = sv->content();
  c->gap(1);
  auto redo = m.redoList(), undo = m.undoList();
  Window* win = &w;
  for (int i = (int)redo.size() - 1; i >= 0; --i) {  // furthest redo on top, so time runs downwards… up to now
    int steps = i + 1;
    auto* r = c->add<ListRow>(redo[i].verb, redo[i].name, redo[i].detail, [&m, win, b, steps](int) { win->closeLayer(b); m.jump(steps); });
    r->dim(true);
  }
  c->add<Label>(redo.empty() && undo.empty() ? "Nothing to undo yet" : "— now —", 1, Label::Accent, 600)->center();
  for (size_t i = 0; i < undo.size(); ++i) {
    int steps = -(int)(i + 1);
    auto* r = c->add<ListRow>(undo[i].verb, undo[i].name, undo[i].detail, [&m, win, b, steps](int) { win->closeLayer(b); m.jump(steps); });
    if (i == 0) r->setCurrent(true);
  }
  return w.openLayer(std::move(box), at, false, true);
}

// ---- Time Machine store

TimeMachine::TimeMachine(std::string dir, int keep) : fDir(std::move(dir)), fKeep(keep) {
  std::string t;
  if (readFile(fDir + "/index.json", &t)) {
    bool ok = false;
    Json j = Json::parse(t, &ok);
    if (ok)
      for (auto& s : j.a) {
        Snapshot sn;
        sn.id = (int)s.getNum("id");
        sn.time = s.getNum("time");
        sn.label = s.get("label");
        sn.bytes = s.getNum("bytes");
        if (std::filesystem::exists(fDir + "/" + std::to_string(sn.id) + ".snap")) { fSnaps.push_back(sn); fNext = std::max(fNext, sn.id + 1); }
      }
  }
}

void TimeMachine::saveIndex() const {
  Json a = Json::array();
  for (auto& s : fSnaps) {
    Json o = Json::object();
    o.set("id", s.id).set("time", s.time).set("label", s.label).set("bytes", s.bytes);
    a.push(std::move(o));
  }
  writeFileAtomic(fDir + "/index.json", a.dump());
}

Snapshot TimeMachine::add(const std::string& label, const std::string& data, double now) {
  Snapshot s;
  s.id = fNext++;
  s.time = now;
  s.label = label;
  s.bytes = (double)data.size();
  writeFileAtomic(fDir + "/" + std::to_string(s.id) + ".snap", data);
  fSnaps.push_back(s);
  prune();
  saveIndex();
  return s;
}

bool TimeMachine::read(int id, std::string* data) const { return readFile(fDir + "/" + std::to_string(id) + ".snap", data); }

void TimeMachine::prune() {
  while ((int)fSnaps.size() > fKeep) {
    auto it = std::find_if(fSnaps.begin(), fSnaps.end(), [](const Snapshot& s) { return s.label.rfind("Before", 0) != 0; });
    if (it == fSnaps.end()) it = fSnaps.begin();
    std::error_code ec;
    std::filesystem::remove(fDir + "/" + std::to_string(it->id) + ".snap", ec);
    fSnaps.erase(it);
  }
  saveIndex();
}

static std::string clockText(double t) {
  std::time_t tt = (std::time_t)t;
  std::tm tmv{};
#if defined(_WIN32)
  localtime_s(&tmv, &tt);
#else
  localtime_r(&tt, &tmv);
#endif
  char b[32];
  std::strftime(b, sizeof b, "%d %b %H:%M", &tmv);
  return b;
}

View* openTimeMachine(Window& w, TimeMachine& tm, std::function<void(const Snapshot&, const std::string&)> restore) {
  auto box = std::make_unique<PanelBox>(460);
  PanelBox* b = box.get();
  b->add<Label>("Time Machine", 4, Label::Ink, 600);
  const auto& snaps = tm.list();
  if (snaps.empty()) {
    b->add<Label>("No versions yet. One is kept at each save.", 2, Label::Mut);
    View* row = b->add<View>();
    row->row().justify(2);
    row->add<Button>("Close", [b, &w] { w.closeLayer(b); })->setOn(true);
    return w.openLayer(std::move(box), {0, 0}, true);
  }
  Label* cap = b->add<Label>("", 2, Label::Lab);
  Slider* sl = b->add<Slider>(430.f);
  ScrollView* sv = b->add<ScrollView>();
  sv->height(220);
  View* c = sv->content();
  c->gap(1);
  auto rowsP = std::make_shared<std::vector<ListRow*>>();
  auto& rows = *rowsP;
  auto sel = std::make_shared<int>((int)snaps.size() - 1);
  auto show = [cap, sl, rowsP, &snaps, sel](int i) {
    *sel = i;
    const Snapshot& s = snaps[i];
    cap->setText(s.label + " · " + clockText(s.time));
    for (size_t k = 0; k < rowsP->size(); ++k) (*rowsP)[k]->setCurrent((int)k == i);
    float f = snaps.size() > 1 ? float(i) / float(snaps.size() - 1) : 1.f;
    if (std::fabs(sl->value() - f) > 1e-4f) sl->setValue(f);
  };
  auto go = [&w, &tm, restore, b, sel](int i) {
    std::string data;
    Snapshot s = tm.list()[i];
    if (!tm.read(s.id, &data)) { w.notify("That version could not be read", 3); return; }
    w.closeLayer(b);
    if (restore) restore(s, data);
  };
  for (int i = (int)snaps.size() - 1; i >= 0; --i) {  // newest on top
    std::string kb = std::to_string((int)(snaps[i].bytes / 1024)) + " KB";
    rows.push_back(nullptr);
    rows.back() = c->add<ListRow>(clockText(snaps[i].time), snaps[i].label, kb, [i, show, go](int clicks) { show(i); if (clicks >= 2) go(i); });
  }
  std::reverse(rows.begin(), rows.end());  // index = snapshot index (oldest first)
  sl->onChange = [show, &snaps](float v) { show(std::clamp((int)std::lround(v * (snaps.size() - 1)), 0, (int)snaps.size() - 1)); };
  View* row = b->add<View>();
  row->row().gap(8).justify(2);
  row->add<Button>("Cancel", [b, &w] { w.closeLayer(b); });
  row->add<Button>("Restore this version", [go, sel] { go(*sel); })->setOn(true);
  show((int)snaps.size() - 1);
  return w.openLayer(std::move(box), {0, 0}, true);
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
  auto box = std::make_unique<PanelBox>(760);
  PanelBox* b = box.get();
  Window* win = &w;
  View* top = b->add<View>();
  top->row().alignItems(1).gap(10);
  top->add<Label>("Fortuan", 4, Label::Ink, 600);
  top->add<View>()->grow();
  top->add<Button>("Open a file…", [a, win, b] { win->closeLayer(b); if (a.openFile) a.openFile(); });
  View* body = b->add<View>();
  body->row().gap(18);
  View* left = body->add<View>();
  left->width(360).gap(6);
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
  View* right = body->add<View>();
  right->grow().gap(6);
  right->add<Label>("Recent", 1, Label::Mut, 600);
  if (recent.empty()) right->add<Label>("Projects you open or save show up here.", 2, Label::Mut);
  for (size_t i = 0; i < recent.size() && i < 8; ++i) {
    std::string p = recent[i];
    std::string name = std::filesystem::path(p).stem().string();
    right->add<ListRow>(name, std::filesystem::path(p).parent_path().filename().string(), "", [a, win, b, p](int) { win->closeLayer(b); if (a.openRecent) a.openRecent(p); });
  }
  View* foot = b->add<View>();
  foot->row().alignItems(1).gap(8);
  foot->add<Toggle>(showAtStart, [a](bool on) { if (a.showAtStart) a.showAtStart(on); });
  foot->add<Label>("Show this at start-up", 2, Label::Lab);
  foot->add<View>()->grow();
  foot->add<Button>("Close", [win, b] { win->closeLayer(b); })->setOn(true);
  return w.openLayer(std::move(box), {0, 0}, true);
}

// ---- About

const std::vector<std::pair<std::string, std::string>>& featureList() {
  static const std::vector<std::pair<std::string, std::string>> f = {
      {"421Thalamus engine", "Your song plays in its own native sound engine, so a busy screen cannot make the music stutter."},
      {"Fast start", "The splash is the real loading screen and appears almost at once."},
      {"Updates inside the app", "Finds, shows and installs updates, and waits until you are not working."},
      {"One drawing surface", "The whole window is drawn on the graphics card at the display's refresh rate; nothing is drawn when nothing changes."},
      {"Open source", "Fortuan is free software under the GPL; the list of parts it is built from is in NOTICE.md."},
  };
  return f;
}

View* openAbout(Window& w, const AboutInfo& i) {
  auto box = std::make_unique<PanelBox>(520);
  PanelBox* b = box.get();
  // task SPN (Ilja 21 Dec 2026): his wide axolotl picture on top, with Fortuan / 4 : 2 : 1 / v<version> · Axolotl drawn on it
  b->add<ArtView>(Art::About, 1.f, 0.5f, 8.f)->height(246);
  b->add<Label>("Version " + (i.product.empty() ? i.version : i.product + " (app " + i.version + ")") + (i.release.empty() ? "" : " · " + i.release), 2, Label::Lab);
  b->add<Label>(i.engine + " · " + i.platform + (i.build.empty() ? "" : " · build " + i.build), 1, Label::Mut);
  for (auto& f : featureList()) {
    View* r = b->add<View>();
    r->gap(1);
    r->add<Label>(f.first, 2, Label::Ink, 600);
    r->add<Label>(f.second, 1, Label::Lab)->lines(3);
  }
  View* row = b->add<View>();
  row->row().gap(8).justify(2);
  Window* win = &w;
  std::string info = "Fortuan " + i.version + " · " + i.engine + " · " + i.platform + " · " + i.build;
  row->add<Button>("Copy details", [win, info] { win->host().setClipboardText(info); win->notify("Copied", 1); });
  row->add<Button>("Close", [win, b] { win->closeLayer(b); })->setOn(true);
  return w.openLayer(std::move(box), {0, 0}, true);
}

}  // namespace fn::frame
