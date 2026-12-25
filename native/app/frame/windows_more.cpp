#include "frame/windows_more.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <sstream>

#include "core/ui/value_table.h"
#include "core/ui/win_tab.h"
#include "core/ui/resources.h"

namespace fn::frame {
using namespace ui;

namespace {
std::string lower(std::string s) {
  for (char& c : s) c = (char)std::tolower((unsigned char)c);
  return s;
}

class PopBox : public Box {
 public:
  PopBox(float w) : Box(Box::Panel2, 8, true) { width(w).padding(14).gap(8); outset = 14; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) { window()->closeLayer(this); return true; }
    return false;
  }
};

// ---- keyboard shortcuts window
class KeysView : public PopBox {
 public:
  KeysView(Registry& r, std::function<void()> toSettings) : PopBox(640), fReg(r) {
    height(540);
    View* top = add<View>();
    top->row().alignItems(1).gap(10);
    fCount = top->add<Label>("", 1, Label::Mut);
    fCount->mono();
    addWinTab(this, top, "Keyboard shortcuts");
    if (!fReg.keySets.empty()) {  // the shortcuts of another DAW (ease/key_sets.h), the same setting as in Settings > General
      View* row = add<View>();
      row->row().alignItems(1).gap(10);
      row->add<Label>("Shortcuts like", 2, Label::Ink);
      fSet = row->add<Button>("", [this] { openSets(); });
      fSet->minWidth(150);
      fSet->tip = "The keys of the program you know. Keys you set yourself stay as they are";
      fSetNote = row->add<Label>("", 1, Label::Mut);
      fSetNote->grow().shrink(1);
      fReg.keysChanged = [this] { later([this] { fill(); }); };
    }
    fSearch = add<TextField>("", "Find a shortcut or a key", 612.f);
    fSearch->onChange = [this](const std::string&) { fill(); };
    fScroll = add<ScrollView>();
    fScroll->grow();
    View* foot = add<View>();
    foot->row().alignItems(1).gap(8);
    fFoot = foot->add<Label>("", 1, Label::Mut);
    foot->add<View>()->grow();
    fReset = foot->add<Button>("Reset all", [this] { later([this] { fReg.resetKey(""); fill(); }); });
    fReset->tip = "Every shortcut back to its default";
    if (toSettings) foot->add<Button>("Command palette…", [this, toSettings] { window()->closeLayer(this); toSettings(); });
    foot->add<Button>("Close", [this] { window()->closeLayer(this); })->setOn(true);
    fill();
  }
  void setQuery(const std::string& q) { fSearch->setValue(q); fill(); }
  int shown() const { return fShown; }
  ~KeysView() override { fReg.keysChanged = nullptr; if (window()) window()->keyCapture = false; }
  bool key(const KeyEvent& e) override {
    if (fCap.empty()) return PopBox::key(e);
    if (e.key == Key::Unknown || e.repeat) return true;
    if (e.key != Key::Escape) {
      const std::string say = fReg.ownKey(fCap, e.pad != Key::Unknown ? e.pad : e.key, e.mods & (kCtrl | kCmd | kShift | kAlt));
      if (!say.empty()) window()->notify(say, 0);
    }
    capture("");
    return true;
  }
  void wake(double) override {
    auto q = std::move(fLater);
    fLater.clear();
    for (auto& f : q) f();
  }
  void capture(const std::string& id) {
    fCap = id;
    window()->keyCapture = !id.empty();
    if (!id.empty()) window()->focus(nullptr);
    fill();
  }

 private:
  void later(std::function<void()> f) { fLater.push_back(std::move(f)); if (window()) wakeAt(window()->now()); }
  void openSets() {
    std::vector<ui::MenuItem> items;
    const std::string now = fReg.keySet();
    for (auto& [id, name] : fReg.keySets) {
      ui::MenuItem m;
      m.label = name;
      m.check = true;
      m.checked = id == now;
      m.run = [this, id = id] { later([this, id] { fReg.useKeySet(id); }); };
      items.push_back(std::move(m));
    }
    const SkRect r = fSet->winRect();
    openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2}, fSet);
  }
  // the keys that do something in the other DAW and nothing here, after the commands: so a search for one finds an answer
  void fillQuiet(View* c, const std::string& set) {
    bool head = false;
    for (auto& q : fReg.quiet) {
      if (fReg.keyed(q.where, q.key, q.mods)) continue;  // an own key took it
      const std::string keys = Registry::shortcutText(q.key, q.mods);
      if (!wordsIn(fSearch->value(), q.what + " " + keys)) continue;
      if (!head) c->add<Label>("In " + set + ", not in Fortuan", 1, Label::Mut, 600)->margin(2);
      head = true;
      View* row = c->add<View>();
      row->row().alignItems(1).gap(10).padding(3, 6);
      row->add<Label>(q.what, 2, Label::Mut)->grow();
      row->add<Label>(keys, 2, Label::Mut)->mono();
    }
  }
  void fill() {
    std::string set;
    if (fSet) {
      const std::string id = fReg.keySet();
      for (auto& s : fReg.keySets) if (s.first == id) set = s.second;
      fSet->setText(set + "  ▾");
      fSetNote->setText(id == "fortuan" ? "You know another DAW? Take its keys" : "Keys you set yourself stay");
      if (id == "fortuan") set.clear();
    }
    fFoot->setText("Esc close" + (fReg.keyText("app.palette").empty() ? "" : " · " + fReg.keyText("app.palette") + " commands"));
    const float at = fScroll->offset();
    View* c = fScroll->content();
    c->clearChildren();
    auto rows = keyRows(fReg, fSearch->value());
    int conflicts = 0;
    for (auto& k : keyRows(fReg)) conflicts += k.conflict;
    std::string g;
    for (auto& k : rows) {
      if (k.group != g) {
        g = k.group;
        c->add<Label>(g, 1, Label::Mut, 600)->margin(2);
      }
      View* row = c->add<View>();
      row->row().alignItems(1).gap(10).padding(3, 6);
      row->add<Label>(k.title, 2, Label::Ink)->grow();
      if (!fReg.ownKey) {
        row->add<Label>(k.keys, 2, Label::Unit)->mono();
        continue;
      }
      const std::string id = k.id;
      const bool changed = fReg.keyChanged(id);
      if (changed) row->add<Button>("↺", [this, id] { later([this, id] { fReg.resetKey(id); fill(); }); })->tip = "Back to the default key";
      auto* b = row->add<Button>(fCap == id ? "Press the new keys… Esc to cancel" : k.keys.empty() ? "not set" : k.keys,
                                 [this, id] { later([this, id] { capture(id); }); });
      b->tip = k.conflict ? "Two commands share this key. Click, then press the new keys" : "Click, then press the new keys";
      b->setOn(fCap == id);
      if (!k.keys.empty()) row->add<Button>("✕", [this, id] { later([this, id] { fReg.ownKey(id, Key::Unknown, 0); fill(); }); })->tip = "Remove this shortcut";
    }
    if (!set.empty()) fillQuiet(c, set);
    if (rows.empty()) c->add<Label>("No shortcut matches “" + fSearch->value() + "”.", 2, Label::Mut);
    fShown = (int)rows.size();
    char b[64];
    std::snprintf(b, sizeof b, "%d keys · %d in conflict", (int)keyRows(fReg).size(), conflicts);
    fCount->setText(b);
    fReset->setHidden(!fReg.keyChanged || !fReg.keyChanged(""));
    fScroll->scrollTo(fQuery == fSearch->value() ? at : 0);
    fQuery = fSearch->value();
    relayout();
  }
  Registry& fReg;
  Button *fReset = nullptr, *fSet = nullptr;
  Label *fSetNote = nullptr, *fFoot = nullptr;
  std::string fCap;                     // the command that waits for its new key
  std::vector<std::function<void()>> fLater;  // a click changes the list: after the click is over
  TextField* fSearch;
  ScrollView* fScroll;
  Label* fCount;
  int fShown = 0;
  std::string fQuery;
};

// ---- CPU and frame box: refreshed by one wake a second while open
class CpuView : public PopBox {
 public:
  CpuView(PerfRecorder& r, double hz, std::function<double()> load, std::function<std::vector<std::string>()> eng, std::function<std::string()> lat,
          std::function<void()> report)
      : PopBox(300), fRec(r), fHz(hz), fLoad(std::move(load)), fEng(std::move(eng)), fLat(std::move(lat)) {
    addFloatPill(this, "CPU and frames");
    fBig = add<Label>("", 4, Label::Ink, 600);
    fBig->mono();
    fBar = add<Box>(Box::Display, 3);
    fBar->height(8);
    fFill = fBar->add<Box>(Box::Line, 3);
    fFill->height(8);
    fGrid = add<ValueTable>(12);
    fNote = add<Label>("", 1, Label::Mut);
    fNote->lines(2);
    View* row = add<View>();
    row->row().gap(8).justify(2);
    if (report) row->add<Button>("Performance report…", [this, report] { window()->closeLayer(this); report(); });
    row->add<Button>("Close", [this] { window()->closeLayer(this); });
    refresh();
  }
  void wake(double) override { refresh(); }
  void refresh() {
    CpuNumbers n = cpuNumbers(fRec, fHz);
    char b[256];
    // the big number is the one the transport bar shows: the sound engine; without an engine, the drawing
    const double eng = fLoad ? fLoad() : -1, big = eng >= 0 ? eng : n.load;
    std::snprintf(b, sizeof b, "%s %.0f %%", eng >= 0 ? "Sound" : "Drawing", big);
    fBig->setText(b);
    float pct = (float)std::clamp(big, 0.0, 100.0);
    fFill->widthPct(std::max(1.f, pct));
    std::string t;
    std::snprintf(b, sizeof b, "Drawing load     %5.0f %%\nFrames a second  %6.1f\nUI ms (median)   %6.2f\nUI ms (95 %%)     %6.2f\nDropped frames   %6d\n", n.load, n.fps, n.uiP50, n.uiP95, n.dropped);
    t = b;
    if (fLat) t += "Latency          " + fLat() + "\n";
    if (fEng) for (auto& l : fEng()) t += l + "\n";
    fGrid->setText(t);
    fNote->setText(n.frames == 0 ? "Nothing was drawn in the last 5 s: the screen rests while nothing changes."
                                 : n.dropped > 0 ? "Some frames came late in the last 5 s." : "Every frame on time in the last 5 s.");
    relayout();
    if (window()) wakeAt(window()->now() + 1.0);
  }

 private:
  PerfRecorder& fRec;
  double fHz;
  std::function<double()> fLoad;
  std::function<std::vector<std::string>()> fEng;
  std::function<std::string()> fLat;
  Label *fBig, *fNote;
  ValueTable* fGrid;
  Box *fBar, *fFill;
};

// "1.10" > "1.2": part by part as whole numbers
bool versionNewer(const std::string& a, const std::string& b) {
  size_t i = 0, j = 0;
  while (i < a.size() || j < b.size()) {
    long x = 0, y = 0;
    while (i < a.size() && a[i] != '.') x = x * 10 + (a[i++] - '0');
    while (j < b.size() && b[j] != '.') y = y * 10 + (b[j++] - '0');
    if (x != y) return x > y;
    ++i; ++j;
  }
  return false;
}

}  // namespace

// ---------------------------------------------------------------- keys

std::vector<KeyRow> keyRows(const Registry& r, const std::string& query) {
  auto clashes = [&](const CommandDef& c) {
    return std::any_of(r.all().begin(), r.all().end(), [&](const CommandDef& o) { return &o != &c && Registry::clash(o, c); });
  };
  std::vector<std::string> groups = r.groups();
  std::string q = lower(query);
  std::vector<KeyRow> out;
  for (auto& g : groups)
    for (const bool keyed : {true, false})  // in a group the commands with a key come first
    for (auto& c : r.all()) {
      if (c.group != g || c.title.empty() || (c.key != Key::Unknown) != keyed) continue;
      if (c.key == Key::Unknown && q.empty() && !(r.keyChanged && r.keyChanged(c.id))) continue;  // a search also finds commands without a key
      KeyRow k{c.group, c.title, r.keysText(c.id), c.id, clashes(c)};
      if (!q.empty() && lower(k.title + " " + k.group + " " + k.keys + " " + c.keywords).find(q) == std::string::npos) continue;
      out.push_back(std::move(k));
    }
  return out;
}

View* openKeys(Window& w, Registry& r, std::function<void()> toSettings) {
  auto v = std::make_unique<KeysView>(r, std::move(toSettings));
  v->winId = "keys";
  v->floats = true;
  return w.openLayer(std::move(v), {0, 0}, true);
}

// ---------------------------------------------------------------- CPU box

CpuNumbers cpuNumbers(const PerfRecorder& r, double hz, double seconds) {
  PerfSummary s = r.lastSeconds(seconds);
  CpuNumbers n;
  n.frames = s.frames;
  n.dropped = s.dropped;
  n.fps = s.fps;
  n.uiP50 = s.uiP50;
  n.uiP95 = s.uiP95;
  double budget = 1000.0 / (hz > 0 ? hz : 60);
  n.load = s.frames ? 100.0 * s.uiP50 / budget : 0;
  return n;
}

View* openCpuBox(Window& w, PerfRecorder& r, double hz, std::function<double()> load, std::function<std::vector<std::string>()> eng,
                 std::function<std::string()> lat, std::function<void()> report) {
  auto v = std::make_unique<CpuView>(r, hz, std::move(load), std::move(eng), std::move(lat), std::move(report));
  CpuView* p = v.get();
  View* l = w.openLayer(std::move(v), {std::max(8.f, w.size().width() - 320), 44}, false, true);
  p->wakeAt(w.now() + 1.0);
  return l;
}

// ---------------------------------------------------------------- what is new

std::vector<NoteLine> parseUpdateNotes(const std::string& text) {
  std::vector<NoteLine> out;
  std::istringstream in(text);
  std::string line;
  while (std::getline(in, line)) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (line.empty()) continue;
    size_t i = (line[0] == 'v' || line[0] == 'V') ? 1 : 0;
    size_t j = i;
    while (j < line.size() && (std::isdigit((unsigned char)line[j]) || line[j] == '.')) ++j;
    if (j == i) continue;  // not a release line
    NoteLine n;
    n.version = line.substr(i, j - i);
    size_t k = j;
    if (k < line.size() && line[k] == ':') ++k;
    while (k < line.size() && line[k] == ' ') ++k;
    n.text = line.substr(k);
    out.push_back(std::move(n));
  }
  std::stable_sort(out.begin(), out.end(), [](const NoteLine& a, const NoteLine& b) { return versionNewer(a.version, b.version); });
  return out;
}

std::string embeddedUpdateNotes() {
  const res::Blob* b = res::find("notes/update-notes.txt");
  return b ? std::string((const char*)b->data, b->size) : std::string();
}

View* openWhatsNew(Window& w, const std::vector<NoteLine>& notes, const std::string& appVersion) {
  auto box = std::make_unique<PopBox>(620);
  PopBox* b = box.get();
  b->height(520);
  View* top = b->add<View>();
  top->row().alignItems(1).gap(10);
  top->add<Label>("Fortuan " + appVersion + (notes.empty() ? "" : " · newest change " + notes[0].version), 2, Label::Lab);
  addWinTab(b, top, "What is new");
  ScrollView* sv = b->add<ScrollView>();
  sv->grow();
  View* c = sv->content();
  for (auto& n : notes) {
    View* r = c->add<View>();
    r->row().gap(10).padding(4, 4);
    Label* v = r->add<Label>(n.version, 2, Label::Accent, 600);
    v->mono();
    v->width(56);
    r->add<Label>(n.text, 2, Label::Ink)->lines(5).grow().shrink(1);
  }
  if (notes.empty()) c->add<Label>("No update notes in this build.", 2, Label::Mut);
  View* row = b->add<View>();
  row->row().gap(8).justify(2);
  Window* win = &w;
  std::string all;
  for (auto& n : notes) all += n.version + "  " + n.text + "\n";
  row->add<Button>("Copy", [win, all] { win->host().setClipboardText(all); win->notify("Copied", 1); });
  row->add<Button>("Close", [win, b] { win->closeLayer(b); })->setOn(true);
  return w.openLayer(std::move(box), {0, 0}, true);
}

// ---------------------------------------------------------------- wiring

std::string snapForArrangement(const std::string& v) {
  if (v == "off") return "Off";
  if (v == "bar") return "1 bar";
  return v.empty() ? "auto" : v;
}

void installMore(AppFrame& f, MoreHooks h) {
  AppFrame* F = &f;
  auto C = [F](const char* id, const char* title, const char* group, std::function<void()> run, const char* kw) {
    CommandDef d;
    d.id = id; d.title = title; d.group = group; d.run = std::move(run); d.keywords = kw;
    F->cmds.add(std::move(d));
  };
  C("help.shortcuts", "Keyboard shortcuts", "Help", [F] {
      openKeys(F->window(), F->cmds, [F] { F->cmds.run("app.palette"); });
    }, "keys key sheet hotkeys");
  C("view.cpu", "CPU and frame box", "View", [F] {
      openCpuBox(F->window(), F->perf, F->host().displayHz() > 0 ? F->host().displayHz() : 60,
                 [F] { return F->engineLoad ? F->engineLoad() : -1.0; },
                 [F] { return F->engineLines ? F->engineLines() : std::vector<std::string>{}; },
                 [F] {
                   std::string b = F->prefs.text("audio.buffer"), r = F->prefs.text("audio.sampleRate");
                   if (b == "auto") return std::string("automatic buffer");
                   double rate = r == "auto" ? 48000 : std::atof(r.c_str());
                   char t[64];
                   std::snprintf(t, sizeof t, "%.1f ms (%s samples)", 1000.0 * std::atof(b.c_str()) / (rate > 0 ? rate : 48000), b.c_str());
                   return std::string(t);
                 },
                 [F] { F->cmds.run("view.performance"); });
    }, "cpu load fps dropped performance");
  C("help.whatsNew", "What is new", "Help", [F] {
      openWhatsNew(F->window(), parseUpdateNotes(embeddedUpdateNotes()), F->info.version);
    }, "update notes release changes changelog");
  // rows whose native code is on main: Snap and Follow reach the arrangement
  auto apply = [F, h](const std::string& id) {
    if (id == "arrange.snap" && h.snap) h.snap(snapForArrangement(F->prefs.text("arrange.snap")));
    if (id == "arrange.follow" && h.follow) h.follow(F->prefs.flag("arrange.follow"));
    if ((id.rfind("arrange.ph", 0) == 0 || id == "arrange.loopColor") && h.playhead) h.playhead();
    if ((id == "arrange.followMode" || id == "arrange.followResume") && h.followHow) h.followHow(F->prefs.text("arrange.followMode"), F->prefs.flag("arrange.followResume"));
  };
  apply("arrange.snap");
  apply("arrange.follow");
  apply("arrange.followMode");
  apply("arrange.phStyle");
  f.prefs.observe(apply);
  f.cmds.install(f.window());
}

}  // namespace fn::frame
