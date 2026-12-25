// Fortuan Native (task RST-B): moving the buttons of the bars, and picking one on the screen (the old app's Workshop > Controls).
// A button changes places inside its own button group; a whole group, or a control that stands alone, inside its bar. The order
// is a setting (ui.order.<bar or group>: the ids, one after the other), so "What is changed", backups and resets know it.
// The transport bar has a left, a centre and a right part, which Settings can show as three islands (Ilja, 24 Dec 2026:
// every part can be put on another one). The two free rooms between them stand in its order as "|1" and "|2", so a part
// that changes places with one of them changes its part of the bar. In the code the three are "islands" in both looks.
#include <algorithm>
#include <sstream>

#include "core/live_parts.h"
#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"
#include "frame/controls.h"

namespace fn::ui {

namespace {

std::vector<std::string> parts(const std::string& s) {
  std::vector<std::string> v;
  std::stringstream in(s);
  for (std::string t; std::getline(in, t, ',');) if (!t.empty()) v.push_back(t);
  return v;
}
const char kGap1[] = "|1", kGap2[] = "|2";  // the free room after the left island, and after the centre one
bool isGap(const std::string& k) { return !k.empty() && (k[0] == '|' || k[0] == '~'); }  // no control
std::string joined(const std::vector<std::string>& v) {
  std::string s;
  for (auto& t : v) s += (s.empty() ? "" : ",") + t;
  return s;
}

// a click picks the control under the pointer; nothing under it gets the click
class PickLayer : public View {
 public:
  PickLayer(ArrangeScreen* s, std::function<void(const std::string&)> done) : fS(s), fDone(std::move(done)) {
    dimsUnder = false;
    movable = false;
    outset = 0;
  }
  void fitTo(SkSize s) override { width(s.width()); height(s.height()); }
  std::string describe() const override { return "Pick a control"; }
  bool pointer(const PointerEvent& e, SkPoint p) override {
    if (e.kind == PointerEvent::Move) {
      const std::string id = fS->controlAt(window()->viewUnder(p, this));
      if (id != fId) { fId = id; invalidate(); }
    } else if (e.kind == PointerEvent::Down) {
      const std::string id = fS->controlAt(window()->viewUnder(p, this));
      if (!id.empty()) finish(id);
    }
    return true;
  }
  bool scroll(const ScrollEvent&, SkPoint) override { return true; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Escape) finish("");
    return true;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    const SkColor col = accentInk(0xfff5c84c);
    for (auto& k : fS->barControls())
      if (onScreen(k.view)) c->drawRRect(SkRRect::MakeRectXY(k.view->winRect().makeInset(0.5f, 0.5f), ctlCorner(5), ctlCorner(5)), stroke(withAlpha(col, k.id == fId ? 1.f : 0.45f), k.id == fId ? 2 : 1));
    const BarControl* k = fS->findControl(fId);
    const std::string t = k ? "Click to customise the " + k->name : "Point at a button and click it. Escape: back";
    const float w = textW(x, t, 12) + 28, cx = bounds().centerX(), y = 60;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - w / 2, y, w, 30), cardCorner(8), cardCorner(8)), fillP(faceBody(0xf0181a1f)));
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(cx - w / 2, y, w, 30), cardCorner(8), cardCorner(8)), stroke(withAlpha(col, 0.6f), 1));
    textAt(c, x, t, cx - w / 2 + 14, y + 19, 12, 0xffe6e8ee);
  }

 private:
  static bool onScreen(const View* v) {
    for (; v; v = v->parent()) if (v->hidden()) return false;
    return true;
  }
  static SkPaint stroke(SkColor c, float w) { SkPaint p = lineP(c, w); p.setAntiAlias(true); return p; }
  void finish(const std::string& id) {
    auto done = fDone;
    window()->closeLayer(this);
    done(id);
  }
  ArrangeScreen* fS;
  std::function<void(const std::string&)> fDone;
  std::string fId;
};

}  // namespace

// the name a view of a bar has in the order: a control its id, a button group "+" and the id of its first button as built
std::string ArrangeScreen::orderKey(const View* v) const {
  if (fTransport && v && v->parent() == fTransport) {
    auto* b = static_cast<const BottomBar*>(fTransport);
    if (v == b->gapL) return kGap1;
    if (v == b->gapR) return kGap2;
  }
  if (fTopBar && v && v->parent() == fTopBar)
    for (auto& [w, name] : {std::pair<const View*, const char*>{fTabStrip, "~tabs"}, {userBar, "~mine"}, {fTopSpace, "~room"}, {fStatus, "~status"}})
      if (v == w) return name;
  for (auto& s : fSolo) if (s.box == v) return "=" + s.id;
  for (auto& k : fBarControls) {
    // Capture floats between the two groups since 24 Dec 2026. Under its own name in the order an order saved before that does not
    // know it, so it takes its new place there too; put anywhere else after that, it stays there.
    if (k.home == v) return "+" + k.id + (k.id == "transport.capture" ? ".free" : "");
    if (k.view == v) return k.id;
  }
  return "";
}

std::vector<ArrangeScreen::Bar> ArrangeScreen::bars() const {
  if (!liveParts)  // the row over the ruler holds only the Arrange / Clips / Live switch, which is put away
    return {{fTopBar, "ui.order.top", "Top bar"}, {fHeadTools, "ui.order.tracks", "Over the tracks"}, {fTools, "ui.order.tools", "Over the arrangement"}, {fTransport, "ui.order.transport", "Transport bar"}};
  return {{fTopBar, "ui.order.top", "Top bar"}, {fModeTools, "ui.order.ruler", "Over the time ruler"}, {fHeadTools, "ui.order.tracks", "Over the tracks"}, {fTools, "ui.order.tools", "Over the arrangement"},
          {fTransport, "ui.order.transport", "Transport bar"}};
}

// what the order of a row of buttons is kept under
std::string ArrangeScreen::orderPref(const View* row) const {
  for (auto& b : bars()) if (b.view == row) return b.pref;
  const std::string k = orderKey(row);
  return k.empty() ? "" : "ui.order." + k.substr(1);
}

void ArrangeScreen::orderControls() {
  if (fRows.empty())  // the order as built
    for (auto& k : fBarControls)
      for (View* row : {k.group, k.group ? k.group->parent() : k.view->parent()}) {
        if (!row || orderPref(row).empty() || std::any_of(fRows.begin(), fRows.end(), [&](auto& r) { return r.row == row; })) continue;
        BarRow r{row, {}, {}};
        for (auto& c : row->children()) r.built.push_back(c.get());
        fRows.push_back(std::move(r));
      }
  placeSolos();
  const std::vector<Bar> all = bars();
  for (auto& r : fRows) {
    std::vector<std::string> own, want;  // the movable ones as built, and as wished
    std::vector<View*> here = r.built;
    here.insert(here.end(), r.guests.begin(), r.guests.end());
    for (View* v : here) if (const std::string k = orderKey(v); !k.empty() && v->parent() == r.row) own.push_back(k);
    for (auto& k : parts(pref(orderPref(r.row))))
      if (std::count(own.begin(), own.end(), k) && !std::count(want.begin(), want.end(), k)) want.push_back(k);
    for (size_t i = 0; i < own.size(); ++i) {  // one the order does not know (newer than it, or put back) stands after its old neighbour
      if (std::count(want.begin(), want.end(), own[i])) continue;
      auto at = i ? std::find(want.begin(), want.end(), own[i - 1]) + 1 : want.begin();
      want.insert(at, own[i]);
    }
    // the left island's end comes before the centre one's, whatever a setting written by hand says
    if (auto a = std::find(want.begin(), want.end(), kGap1), b = std::find(want.begin(), want.end(), kGap2); a != want.end() && b != want.end() && b < a) std::iter_swap(a, b);
    std::vector<View*> now;
    size_t n = 0;
    for (View* v : here) {
      if (v->parent() != r.row) continue;
      // what is no control (the free space, the status line) keeps its place
      if (orderKey(v).empty()) { now.push_back(v); continue; }
      for (View* q : here) if (q->parent() == r.row && orderKey(q) == want[n]) now.push_back(q);
      ++n;
    }
    r.row->orderChildren(now);
    bool first = true;  // the first button of a group has no line at its left
    if (std::none_of(all.begin(), all.end(), [&](auto& b) { return b.view == r.row; }))
      for (View* v : now)
        for (auto& k : fBarControls)
          if (k.view == v && k.button && !v->hidden()) { static_cast<WebButton*>(k.button)->first = first; first = false; v->invalidate(); }
  }
}

// the row a key stands in, as it is shown now: the keys that are on the screen
std::vector<std::string> ArrangeScreen::orderNow(const std::string& key, const View** row, bool hiddenToo) const {
  for (auto& r : fRows) {
    std::vector<std::string> v;
    bool here = false;
    for (auto& c : r.row->children()) {
      const std::string k = orderKey(c.get());
      if (k.empty()) continue;
      here |= k == key;
      if (hiddenToo || !c->hidden() || k == key) v.push_back(k);
    }
    if (here) { if (row) *row = r.row; return v; }
  }
  return {};
}

void ArrangeScreen::moveControl(const std::string& key, int dir) {
  const View* row = nullptr;
  const std::vector<std::string> seen = orderNow(key, &row, false);
  std::vector<std::string> all = orderNow(key, nullptr, true);
  auto it = std::find(seen.begin(), seen.end(), key);
  if (!setPref || it == seen.end() || (dir < 0 ? it == seen.begin() : it + 1 == seen.end())) return;
  const std::string next = dir < 0 ? *(it - 1) : *(it + 1);
  all.erase(std::find(all.begin(), all.end(), key));
  all.insert(std::find(all.begin(), all.end(), next) + (dir < 0 ? 0 : 1), key);
  const std::vector<std::string> built = builtKeys(*rowOf(row));
  setPref(orderPref(row), all == built ? "" : joined(all));
}

void ArrangeScreen::resetControl(const std::string& key) {
  if (!setPref) return;
  if (key[0] != '+' && key[0] != '=') {
    setPref("ui.hide." + key, "");
    setPref("ui.name." + key, "");
  }
  const View* row = nullptr;
  orderNow(key, &row, true);
  if (!row) return;
  std::vector<std::string> v = parts(pref(orderPref(row)));
  if (v.empty()) return;
  v.erase(std::remove(v.begin(), v.end(), key), v.end());
  setPref(orderPref(row), joined(v));
  // the others stand as built again: nothing to keep
  const std::vector<std::string> built = builtKeys(*rowOf(row));
  if (orderNow(key, nullptr, true) == built) setPref(orderPref(row), "");
}

// the island a part of the transport bar stands on: a control that stands alone, or a button group ("+id"). A button inside
// a group has none of its own (-1), and neither has a part that a narrow window sent to the second row.
int ArrangeScreen::islandOf(const std::string& key) const {
  if (!fTransport || key.empty() || isGap(key)) return -1;
  for (auto& c : fTransport->children())
    if (orderKey(c.get()) == key) return static_cast<const BottomBar*>(fTransport)->isleOf(c.get());
  return -1;
}

// to the end of another island (or of its own)
void ArrangeScreen::setIsland(const std::string& key, int island) {
  const View* row = nullptr;
  std::vector<std::string> all = orderNow(key, &row, true);
  if (!setPref || row != fTransport || isGap(key) || island < 0 || island > 2) return;
  if (!std::count(all.begin(), all.end(), kGap1) || !std::count(all.begin(), all.end(), kGap2)) return;
  all.erase(std::find(all.begin(), all.end(), key));
  all.insert(island == 2 ? all.end() : std::find(all.begin(), all.end(), island == 0 ? kGap1 : kGap2), key);
  const std::vector<std::string> built = builtKeys(*rowOf(row));
  setPref(orderPref(row), all == built ? "" : joined(all));
}

std::string ArrangeScreen::controlAt(const View* v) const {
  for (; v; v = v->parent()) for (auto& k : fBarControls) if (k.view == v) return k.id;
  return "";
}

void ArrangeScreen::pickControl(std::function<void(const std::string&)> done) {
  if (window()) window()->openLayer(std::make_unique<PickLayer>(this, std::move(done)), {0, 0}, true);
}

void ArrangeScreen::controlsPage() {
  frame::ControlsApi& api = frame::controlsApi();
  api.rows = [this] {
    std::vector<frame::ControlRow> out;
    for (const auto& [bar, order, title] : bars()) {
      auto put = [&](const std::string& key, const View* row, const std::string& name) {
        std::vector<std::string> now = orderNow(key, nullptr, false);
        now.erase(std::remove_if(now.begin(), now.end(), [](const std::string& k) { return k[0] == '~'; }), now.end());
        frame::ControlRow r;
        r.id = key;
        r.name = name;
        r.bar = title;
        r.first = now.empty() || now.front() == key;
        r.last = now.empty() || now.back() == key;
        if (bar == fTransport) {
          r.island = islandOf(key);
          if (r.island >= 0) r.bar = std::string("Transport bar: ") + (r.island == 0 ? "left" : r.island == 1 ? "centre" : "right");
        }
        const std::vector<std::string> saved = parts(pref(orderPref(row)));
        if (!saved.empty())  // it stands between other neighbours than as built
          for (auto& q : fRows) if (q.row == row) {
            auto around = [&](const std::vector<std::string>& v) {
              auto it = std::find(v.begin(), v.end(), key);
              if (it == v.end()) return std::pair<std::string, std::string>("?", "?");  // it was not built here
              return std::pair<std::string, std::string>(it == v.begin() ? "" : *(it - 1), it + 1 == v.end() ? "" : *(it + 1));
            };
            const std::vector<std::string> built = builtKeys(q);
            const auto a = around(built), b = around(orderNow(key, nullptr, true));
            r.moved = a.first != b.first && a.second != b.second;
          }
        return r;
      };
      auto one = [&](const BarControl& k, const View* row) {
        frame::ControlRow r = put(k.id, row, k.name);
        r.shown = pref("ui.name." + k.id);
        r.hidden = controlHidden(k);
        r.off = k.off;
        r.keep = k.keep;
        r.rename = k.rename;
        r.extra = k.id.rfind("transport.extra.", 0) == 0;
        out.push_back(r);
      };
      for (auto& c : bar->children()) {
        const std::string key = orderKey(c.get());
        if (key.empty() || isGap(key)) continue;
        if (key[0] != '+' && key[0] != '=') { if (const BarControl* k = findControl(key); !k->gone) one(*k, bar); continue; }
        std::vector<const BarControl*> in;
        for (auto& v : c->children()) if (const BarControl* k = findControl(orderKey(v.get())); k && !k->gone) in.push_back(k);
        if (in.empty()) continue;
        // the transport bar's groups by what they are; any other by its first and last button
        static const std::pair<const char*, const char*> known[] = {{"+transport.home", "Transport buttons: start, loop, play, record"}, {"+top.backToAutomation", "Automation buttons"}, {"+transport.metronome", "Tempo box with the metronome"}};
        std::string groupName = "Group: " + in[0]->name + " to " + in.back()->name;
        for (auto& [k, n] : known) if (key == k) groupName = n;
        frame::ControlRow g = put(key, bar, in.size() == 1 ? in[0]->name : groupName);
        if (in.size() == 1) {  // a group of one moves as that button does
          const BarControl& k = *in[0];
          one(k, c.get());
          out.back().first = g.first; out.back().last = g.last; out.back().moved = g.moved;
          out.back().island = g.island; out.back().bar = g.bar;
        } else {
          g.group = true;
          out.push_back(g);
          for (auto* k : in) { one(*k, c.get()); out.back().bar = g.bar; }
        }
      }
    }
    return out;
  };
  // a button alone in its group: its group moves
  auto mover = [this](const std::string& id) {
    const BarControl* k = findControl(id);
    if (!k || !k->group) return id;
    int n = 0;
    for (auto& q : fBarControls) n += q.group == k->group && !q.gone;
    return n == 1 ? orderKey(k->group) : id;
  };
  api.hide = [this](const std::string& id, bool h) { hideControl(id, h); };
  api.rename = [this](const std::string& id) { askControlName(id); };
  api.move = [this, mover](const std::string& id, int d) { moveControl(mover(id), d); };
  api.island = [this, mover](const std::string& id, int n) { setIsland(mover(id), n); };
  api.reset = [this, mover](const std::string& id) { resetControl(id); if (mover(id) != id) resetControl(mover(id)); };
  api.resetAll = [this] {
    setBarState("");
    for (auto& k : fBarControls) { setPref("ui.hide." + k.id, ""); setPref("ui.name." + k.id, ""); }
    for (auto& r : fRows) setPref(orderPref(r.row), "");
    setPref("ui.extras", "");
  };
  api.kinds.clear();
  for (auto& k : extraKinds()) api.kinds.push_back({k.id, k.name, k.hint});
  api.add = [this](const std::string& kind) { addExtra(kind); };
  api.remove = [this](const std::string& id) { removeExtra(id); };
  api.pick = [this](std::function<void(const std::string&)> done) { pickControl(std::move(done)); };
}

}  // namespace fn::ui
