// Fortuan Native: what stands where on the top row and the transport bar when every button can be moved by itself (Ilja,
// 25 Dec 2026: "let's have everything become movable"). The window for it is bar_move.cpp.
// The order of a bar is still its setting ui.order.<bar> (controls.cpp). New in it: "=id", a control that stands by itself,
// out of its button group, or on another bar than its own. So an order saved before reads as it always did, and without the
// settings the bars are as they came. A plan (ArrangeScreen::BarPlan) is the same thing button by button.
#include <algorithm>
#include <map>
#include <sstream>

#include "arrange/arrange.h"
#include "arrange/bar_extras.h"
#include "arrange/bar_parts.h"
#include "arrange/frame_bars.h"
#include "yoga/Yoga.h"

namespace fn::ui {

namespace {

constexpr float kTopH = 20, kTopMargin = 3, kBarH = 28;  // a button group on the top row, and on the transport bar

std::vector<std::string> split(const std::string& s, char by) {
  std::vector<std::string> v;
  std::stringstream in(s);
  for (std::string t; std::getline(in, t, by);) if (!t.empty()) v.push_back(t);
  return v;
}
std::string join(const std::vector<std::string>& v, char by) {
  std::string s;
  for (auto& t : v) s += (s.empty() ? "" : std::string(1, by)) + t;
  return s;
}
bool has(const std::vector<std::string>& v, const std::string& k) { return std::find(v.begin(), v.end(), k) != v.end(); }
void heightOf(View* v, float h) { if (h > 0) YGNodeStyleSetHeight(v->node(), h); else YGNodeStyleSetHeightAuto(v->node()); }

}  // namespace

ArrangeScreen::BarRow* ArrangeScreen::rowOf(const View* row) {
  for (auto& r : fRows) if (r.row == row) return &r;
  return nullptr;
}
const ArrangeScreen::BarRow* ArrangeScreen::rowOf(const View* row) const { return const_cast<ArrangeScreen*>(this)->rowOf(row); }

// the order as built. What stands on another bar now is left out, what came from one is not in it
std::vector<std::string> ArrangeScreen::builtKeys(const BarRow& r) const {
  std::vector<std::string> v;
  for (View* c : r.built) if (const std::string k = orderKey(c); !k.empty()) v.push_back(k);
  return v;
}

int ArrangeScreen::homeBar(const std::string& id) const {
  const BarControl* k = findControl(id);
  if (!k) return 2;
  const View* v = k->home ? k->home : k->view;
  for (int i = 0; i < 2; ++i)
    if (const BarRow* r = rowOf(i ? fTransport : fTopBar)) if (std::find(r->built.begin(), r->built.end(), v) != r->built.end()) return i;
  return 2;
}

// the read-outs, the assistant, Capture and the Mixer have a drawing of their own that needs the height of the transport bar
bool ArrangeScreen::fitsTopRow(const std::string& id) const {
  if (id.rfind("transport.extra.", 0) == 0 || homeBar(id) != 1) return true;
  static const char* const small[] = {"transport.home", "transport.loop", "transport.play", "transport.record", "transport.metronome", "transport.latency", "transport.spectrum", "transport.live"};
  return std::any_of(std::begin(small), std::end(small), [&](const char* s) { return id == s; });
}

// ---- standing alone

void ArrangeScreen::soloHome(size_t i) {
  const SoloPart s = fSolo[i];
  fSolo.erase(fSolo.begin() + (long)i);
  if (BarRow* r = rowOf(s.at)) r->guests.erase(std::remove(r->guests.begin(), r->guests.end(), s.box), r->guests.end());
  for (auto& k : fBarControls) {
    if (k.id != s.id) continue;
    k.group = k.home;
    if (k.button) {
      auto* b = static_cast<WebButton*>(k.button);
      b->stacked = s.stacked;
      b->showText = s.showText;
      b->ground = (WebButton::Ground)s.ground;
    }
    heightOf(k.view, s.height);
    YGNodeStyleSetMargin(k.view->node(), YGEdgeTop, s.marginTop);
    if (std::unique_ptr<View> own = s.box->takeChild(k.view)) s.from->addChild(std::move(own));
  }
  s.at->removeChild(s.box);
}

void ArrangeScreen::placeSolos() {
  View* const at[2] = {fTopBar, fTransport};
  std::map<std::string, View*> want;
  for (View* bar : at)
    if (const BarRow* r = rowOf(bar))
      for (auto& t : split(pref(orderPref(r->row)), ',')) if (t[0] == '=' && findControl(t.substr(1))) want.emplace(t.substr(1), bar);
  for (size_t i = fSolo.size(); i-- > 0;) {
    auto it = want.find(fSolo[i].id);
    if (it == want.end() || it->second != fSolo[i].at) soloHome(i);
    else want.erase(it);
  }
  for (auto& [id, bar] : want) {
    BarControl* k = nullptr;
    for (auto& q : fBarControls) if (q.id == id) k = &q;
    View* from = k->home ? k->home : k->view->parent();
    if (!from || k->view->parent() != from) continue;
    const bool top = bar == fTopBar;
    auto* box = bar->add<WebGroup>(top);
    SoloPart s{id, box, bar, from, false, true, 0, 0, 0};
    const YGValue h = YGNodeStyleGetHeight(k->view->node()), m = YGNodeStyleGetMargin(k->view->node(), YGEdgeTop);
    s.height = h.unit == YGUnitPoint ? h.value : 0;
    s.marginTop = m.unit == YGUnitPoint ? m.value : 0;
    box->height(top ? kTopH : kBarH);
    box->width(k->width + 2);
    if (top) YGNodeStyleSetMargin(box->node(), YGEdgeTop, kTopMargin);
    box->ground = top ? WebButton::Ghost : WebButton::Own;
    if (k->button) {
      auto* b = static_cast<WebButton*>(k->button);
      s.stacked = b->stacked;
      s.showText = b->showText;
      s.ground = b->ground;
      if (top && b->stacked) b->stacked = b->showText = false;  // no room for the name under the icon
      b->ground = box->ground;
      b->first = true;
    } else {
      box->bare = true;
      if (id == "transport.keyboard") box->card = 0;  // it does not fill its room (KeysPart)
    }
    YGNodeStyleSetMargin(k->view->node(), YGEdgeTop, 0);
    heightOf(k->view, 0);
    if (std::unique_ptr<View> own = from->takeChild(k->view)) box->addChild(std::move(own));
    k->group = box;
    rowOf(bar)->guests.push_back(box);
    fSolo.push_back(s);
  }
}

// ---- the plan

ArrangeScreen::BarPlan ArrangeScreen::barPlan() const {
  BarPlan p;
  for (int i = 0; i < 2; ++i) {
    std::vector<std::string>& out = i ? p.bar : p.top;
    const BarRow* r = rowOf(i ? fTransport : fTopBar);
    if (!r) continue;
    std::vector<const View*> on;
    for (auto& c : r->row->children()) on.push_back(c.get());
    for (size_t n = 0; n < r->built.size(); ++n) {  // what a narrow window sent to the second row stands after its old neighbour
      if (r->built[n]->parent() == r->row) continue;
      auto it = n ? std::find(on.begin(), on.end(), r->built[n - 1]) : on.end();
      on.insert(it == on.end() ? on.begin() : it + 1, r->built[n]);
    }
    for (const View* c : on) {
      const std::string key = orderKey(c);
      if (key.empty()) continue;
      if (key[0] == '=') out.push_back(key.substr(1));
      else if (key[0] != '+' || c == fAutoGroup) out.push_back(key);
      else for (auto& v : c->children()) if (const std::string id = orderKey(v.get()); !id.empty()) out.push_back(id);
    }
  }
  return p;
}

// The other way round. Of a button group, the buttons that still stand side by side stay the group (the longest run of them);
// each of the others stands by itself
void ArrangeScreen::setBarPlan(const BarPlan& p) {
  if (!setPref) return;
  fBarsHeld = true;
  auto seen = [&](const std::string& id) { const BarControl* k = findControl(id); return k && !k->gone && !controlHidden(*k); };
  std::map<const View*, std::vector<std::string>> stay;  // of each group: what stays in it, in order
  for (int i = 0; i < 2; ++i) {
    std::vector<std::vector<std::string>> runs;
    const View* last = nullptr;
    auto keep = [&] {
      if (last) {
        auto score = [&](const std::vector<std::string>& v) {
          int n = 0;
          for (auto& id : v) n += findControl(id)->button ? 1 : 100;  // what is no button (the tempo) never leaves its box
          return n;
        };
        std::vector<std::string>& best = stay[last];
        if (score(runs.back()) > score(best)) best = runs.back();
      }
      last = nullptr;
    };
    for (auto& id : i ? p.bar : p.top) {
      const BarControl* k = findControl(id);
      if (k && !seen(id)) continue;
      const View* g = k && k->home && homeBar(id) == i ? k->home : nullptr;
      if (g != last || !g) { keep(); if (g) runs.push_back({}); }
      last = g;
      if (g) runs.back().push_back(id);
    }
    keep();
  }
  for (int i = 0; i < 2; ++i) {
    std::vector<std::string> out;
    for (auto& id : i ? p.bar : p.top) {
      const BarControl* k = findControl(id);
      if (!k) { out.push_back(id); continue; }  // a room, or a group that stays together
      const bool own = homeBar(id) == i;
      if (!k->home) { out.push_back(own ? id : "=" + id); continue; }
      if (own && (!seen(id) || has(stay[k->home], id))) {  // a hidden one stays in its group
        const std::string g = orderKey(k->home);
        if (!has(out, g) && (seen(id) || stay[k->home].empty())) out.push_back(g);
        continue;
      }
      out.push_back("=" + id);
    }
    const BarRow* r = rowOf(i ? fTransport : fTopBar);
    if (r) setPref(orderPref(r->row), out == builtKeys(*r) ? "" : join(out, ','));
  }
  for (auto& r : fRows) {
    auto it = stay.find(r.row);
    if (it == stay.end() || r.row == fAutoGroup) continue;
    std::vector<std::string> built;
    for (auto& k : builtKeys(r)) if (has(it->second, k)) built.push_back(k);
    setPref(orderPref(r.row), built == it->second ? "" : join(it->second, ','));
  }
  fBarsHeld = false;
  applyControls();
}

// ---- all of it as one text: "setting=value", one a tab. For undo and for the bars the user keeps

std::string ArrangeScreen::barState() const {
  std::string s;
  auto put = [&](const std::string& id) { if (const std::string v = pref ? pref(id) : ""; !v.empty()) s += (s.empty() ? "" : "\t") + id + "=" + v; };
  put("ui.extras");
  for (auto& r : fRows) put(orderPref(r.row));
  for (auto& k : fBarControls) { put("ui.hide." + k.id); put("ui.space." + k.id); put("ui.picture." + k.id); }
  return s;
}

void ArrangeScreen::setBarState(const std::string& s) {
  if (!setPref) return;
  std::map<std::string, std::string> to;
  for (auto& t : split(barState(), '\t')) to[t.substr(0, t.find('='))] = "";
  for (auto& t : split(s, '\t')) if (const size_t e = t.find('='); e != std::string::npos && t.rfind("ui.", 0) == 0) to[t.substr(0, e)] = t.substr(e + 1);
  fBarsHeld = true;
  for (auto& [id, v] : to) if (pref(id) != v) setPref(id, v);
  fBarsHeld = false;
  applyControls();
}

std::vector<std::pair<std::string, std::string>> ArrangeScreen::savedBars() const {
  std::vector<std::pair<std::string, std::string>> v;
  for (auto& t : split(pref ? pref("ui.bars") : "", '\n'))
    if (const size_t e = t.find('\t'); e != std::string::npos) v.push_back({t.substr(0, e), t.substr(e + 1)});
  return v;
}

void ArrangeScreen::saveBar(const std::string& name, const std::string& state) {
  if (!setPref || name.empty()) return;
  auto v = savedBars();
  auto it = std::find_if(v.begin(), v.end(), [&](auto& b) { return b.first == name; });
  if (state.empty()) { if (it != v.end()) v.erase(it); }
  else if (it != v.end()) it->second = state;
  else v.push_back({name, state});
  std::string s;
  for (auto& [n, st] : v) s += (s.empty() ? "" : "\n") + n + "\t" + st;
  setPref("ui.bars", s);
}

}  // namespace fn::ui
