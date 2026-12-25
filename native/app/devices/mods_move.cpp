// Fortuan Native: the controls of the Weather, the Web and the Morph pad, and what they share: ready-made settings, tabs, dials
// from the list of knobs (song/mod_dials.h), one row per output, and a hand in the picture that moves dials (ModulatorsView::pull).
#include <algorithm>
#include <cmath>

#include "devices/mods.h"
#include "song/knobs.h"
#include "song/mod_dials.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;

namespace {
double num(const Value& o, const char* k, double d) { const Value v = o.get(k); return v.isNum() ? v.num() : v.isBool() ? v.boolean() : d; }
const char* kArrow = " \xE2\x96\xBE";

struct Grid { const char* name; double beats; };
const Grid kGrids[] = {{"1 bar", 4}, {"1/2", 2}, {"1/4", 1}, {"1/8", .5}, {"1/8T", 1 / 3.0}, {"1/16", .25}, {"1/16T", 1 / 6.0}, {"1/32", .125}};
}  // namespace

// ---------------------------------------------------------------- shared
struct ModulatorsView::Side {
  ModulatorsView* v;
  Value m, P;
  std::string type;
  SkColor col;
  View* box;

  View* row() { View* r = box->add<View>(); r->row().gap(4).alignItems(1); return r; }
  std::function<void()> set(const char* k, Value x) { return [v = v, k, x] { v->setP(k, x); v->later(); }; }
  Button* list(View* in, const std::string& word, const std::string& tip, std::function<std::vector<Choice>()> items) {
    auto* b = in->add<Button>(word + kArrow);
    b->tip = tip;
    b->onClick = [v = v, b, items = std::move(items)] {
      std::vector<ui::MenuItem> o;
      for (Choice& i : items()) {
        ui::MenuItem k{i.name, i.run};
        k.check = true;
        k.checked = i.on;
        k.sub = i.tip;
        o.push_back(std::move(k));
      }
      const SkRect r = b->winRect();
      if (v->window()) openMenu(*v->window(), std::move(o), {r.left(), r.bottom() + 2});
    };
    return b;
  }
  // the ready-made settings, then the tabs
  void head(const std::vector<std::pair<std::string, std::string>>& presets, Value (*with)(const Value&, const std::string&), const char* tip,
            const std::string& tab, std::initializer_list<Tab> tabs) {
    View* top = row();
    const std::string pre(P.get("pre").str());
    std::string name = presets[0].second;
    for (auto& [id, n] : presets) if (id == pre) name = n;
    list(top, name, tip, [v = v, &presets, with, pre] {
      std::vector<Choice> o;
      for (auto& [id, n] : presets)
        o.push_back({n, "", [v, with, id = id] {
          const Value now = v->fMods.at((size_t)v->fSel);
          v->put(fm::objWith(now, fm::key("p"), with(now.get("p"), id)));
          v->later();
        }, id == pre});
      return o;
    });
    for (const Tab& t : tabs) {
      auto* b = top->add<Button>(t.name, set("tab", Value::str(t.id)));
      b->setOn(tab == t.id);
      b->tip = t.tip;
    }
    if (v->fIn) return;
    top->add<Button>("Remove", [v = v] { v->removeSelected(); })->tip = "Remove this modulator";
    top->add<View>()->grow(1);
    top->add<Button>("\xE2\x9C\x95", [v = v] { if (v->onClose) v->onClose(); })->tip = "Close the modulators";
  }
  void dials(std::initializer_list<DialTip> keys) {
    DialRow* dr = box->add<DialRow>();
    dr->row().padding(2, 3).gap(4);
    for (const DialTip& t : keys) {
      const song::ModDial* q = song::modDial(type, t.key);
      const std::string key = t.key;
      const auto& notes = song::modNotes(type);
      std::string word = t.word ? t.word : q->def.label;
      Dial* d = dr->addDial(word, col, 30);
      const std::string ty = type;
      auto norm = [q, key, ty](double x) { return key == "sync" ? song::noteNorm(ty, x) : q->def.toNorm(x); };
      auto real = [q, key, ty, &notes](double t) { return key == "sync" ? notes[(size_t)song::noteAt(ty, t)].beats : q->def.fromNorm(t); };
      d->bipolar = q->def.lo < 0;
      if (key == "sync") d->steps = (int)notes.size();
      d->defaultValue = (float)norm(q->def.def);
      d->setValue((float)norm(num(P, t.key, q->def.def)));
      d->format = [key, real, q, ty, &notes](float t) { return key == "sync" ? std::string(notes[(size_t)song::noteAt(ty, t)].name) : q->def.format(real(t)); };
      d->refresh();
      d->tip = std::string(q->def.label) + ": " + t.tip;
      v->wire(d, key, [v = v, k = std::string(t.key), real](float t) {
        const double x = k == "sync" ? real(t) : std::round(real(t) * 1e4) / 1e4;
        if (num(v->fMods.at((size_t)v->fSel).get("p"), k.c_str(), -1e9) != x) v->setP(k, Value::num(x));
      });
    }
  }
  // one row per output: its number, what `extra` puts there, how far it moves its knob, its centre and, with ahead, how far ahead it is
  void outputs(const char* empty, size_t most, bool ahead, const std::function<void(View* row, size_t i)>& extra) {
    auto* sc = box->add<ScrollView>();
    sc->grow(1).shrink(1);
    sc->height(80);
    View* rows = sc->content();
    rows->gap(3);
    const Value R = m.get("routes");
    if (!R.size()) rows->add<Label>(empty, 1, Label::Lab)->width(360);
    for (size_t i = 0; i < R.size(); ++i) {
      const std::string pid(R.at(i).get("pid").str());
      const SkColor pc = sigilColor((int)i);
      View* r = rows->add<View>();
      r->row().gap(3).alignItems(1);
      auto* n = r->add<Label>(std::to_string(i + 1), 1, Label::Ink, 600);
      n->colorFn = [pc](const Theme&) { return pc; };
      n->refresh();
      n->width(i > 8 ? 14 : 10);
      extra(r, i);
      auto* bar = r->add<DepthBar>(v->knobName(pid), (float)num(R.at(i), "d", .35), pc);
      v->wire(bar, "d@" + pid, [v = v, i](float t) { v->setRoute(i, "d", Value::num(std::round((t * 2 - 1) * 1000) / 1000)); });
      v->fDepths.push_back(bar);
      auto* ce = r->add<DepthBar>("Centre", (float)num(R.at(i), "c", 0), pc);
      ce->setPlain(false, .5f);
      ce->grow(0).shrink(0).minWidth(88);
      ce->tip = "Centre: shifts the whole movement up or down. Drag sideways, double-click for 0";
      v->wire(ce, "c@" + pid, [v = v, i](float t) { v->setRoute(i, "c", Value::num(std::round((t * 2 - 1) * 1000) / 1000)); });
      if (ahead) {
        auto* ah = r->add<DepthBar>("Ahead", (float)num(R.at(i), "s", 0) * 2 - 1, pc);
        ah->setPlain(true, 0);
        ah->grow(0).shrink(0).minWidth(84);
        ah->tip = "Ahead: this knob gets the weather earlier, up to one low. Drag sideways, double-click for 0";
        v->wire(ah, "s@" + pid, [v = v, i](float t) { v->setRoute(i, "s", Value::num(std::round(t * 1000) / 1000)); });
      }
      if (!v->fIn) bar->grow(0).minWidth(240);
      r->add<Button>("\xE2\x9C\x95", [v = v, i] {
        const Value now = v->fMods.at((size_t)v->fSel), L = now.get("routes");
        std::vector<Value> rs;
        for (size_t k = 0; k < L.size(); ++k) if (k != i) rs.push_back(L.at(k));
        v->put(fm::objWith(now, fm::key("routes"), fm::makeArr(std::move(rs))));
        v->later();
      })->tip = "Stop moving this knob";
    }
    if (R.size() >= most) { rows->add<Label>("All " + std::to_string(most) + " outputs are in use.", 1, Label::Lab); return; }
    View* r = rows->add<View>();
    r->row().gap(4).alignItems(1);
    if (v->fIn) {
      auto* b = r->add<Button>("\xEF\xBC\x8B Add an output  " + std::to_string(R.size()) + " of " + std::to_string(most));
      b->tip = "Click here, then click any knob in the devices, also one of another modulator";
      b->onClick = [v = v, b] { if (v->onMap) v->onMap(b); };
    }
    auto* c = r->add<Button>(std::string("Move a knob ") + kArrow);
    c->tip = "Choose a knob this modulator moves (or right-click a dial)";
    c->onClick = [v = v, c] { const SkRect q = c->winRect(); if (v->window()) openMenu(*v->window(), v->targets(), {q.left(), q.bottom() + 2}); };
  }
};

void ModulatorsView::setRoute(size_t i, const char* k, Value x) {
  const Value now = fMods.at((size_t)fSel), L = now.get("routes");
  if (i >= L.size()) return;
  std::vector<Value> rs;
  for (size_t q = 0; q < L.size(); ++q) rs.push_back(q == i ? fm::objWith(L.at(q), fm::key(k), x) : L.at(q));
  put(fm::objWith(now, fm::key("routes"), fm::makeArr(std::move(rs))));
}

void ModulatorsView::pull(const std::vector<std::pair<std::string, double>>& to, int phase) {
  if (fSel >= count()) return;
  const std::string type(fMods.at((size_t)fSel).get("type").str());
  if (phase == 0 && pullKnobs) {
    std::vector<std::string> pids;
    for (auto& [k, v] : to) pids.push_back(dialPid(k));
    pullKnobs(pids);
  }
  Value p = fMods.at((size_t)fSel).get("p");
  bool some = false;
  for (auto& [k, v] : to) {
    const song::ModDial* q = song::modDial(type, k);
    if (!q) continue;
    const double n = q->def.toNorm(v);
    if (touch && touch(dialPid(k), n, phase) == 2) continue;  // its lane takes it
    if (Dial* d = dial(k)) d->setValue((float)n);
    if (phase == 0) continue;
    const double x = std::round(v * 1e4) / 1e4;
    if (num(p, k.c_str(), -1e9) == x) continue;
    p = fm::objWith(p, fm::key(k), Value::num(x));
    some = true;
  }
  if (some) put(fm::objWith(fMods.at((size_t)fSel), fm::key("p"), p));
}

// ---------------------------------------------------------------- Weather
// The map and the forecast on the left. Beside them the knobs it moves, the weather itself, or the place and its drops.
void ModulatorsView::buildWeather() {
  const Value m = fMods.at((size_t)fSel), P = m.get("p");
  const std::string tab = P.get("tab").str() == "w" ? "w" : P.get("tab").str() == "p" ? "p" : "o";
  View* all = fBody->add<View>();
  all->row().gap(8).alignItems(3).height(fIn ? 162.f : 136.f);
  fWeather = all->add<WeatherField>(fIn ? 160.f : 134.f);
  fWeather->setMod(m);
  fWeather->onMove = [this] { weatherNow(); };
  fWeather->onPlace = [this](double x, double y, int phase) { pull({{"px", x}, {"py", y}}, phase); };
  fWeather->onShift = [this](double lows, int phase) { pull({{"ph", lows}}, phase); };
  View* box = all->add<View>();
  box->gap(5).grow(1).shrink(1);
  Side s{this, m, P, "weather", colorOf(m), box};
  s.head(song::wtPresets(), song::wtWith, "Ready-made weather. Your outputs stay as they are", tab,
         {{"o", "Outputs", "The knobs it moves"}, {"w", "Weather", "How stormy it is and how fast it passes"}, {"p", "Place and drops", "Where it is listened to, and the single drops"}});
  const bool syn = num(P, "syn", 1) != 0;
  if (tab == "w") {
    s.dials({{syn ? "sync" : "hz", "Pace", "how long one low takes to pass"},
             {"storm", nullptr, "how far everything swings, from a calm day to a hurricane"},
             {"rain", nullptr, "how easily it rains. At 0 it stays dry"},
             {"gust", nullptr, "quick gusts on top of the wind"},
             {"ph", nullptr, "moves the whole sky in time, in lows. Drag the forecast for it"},
             {"amt", nullptr, "how far all its knobs move"}});
    View* r = s.row();
    r->wrap();
    auto* t = r->add<Button>(syn ? "In time" : "Free (Hz)", [this, syn] { setP("syn", Value::boolean(!syn)); later(); });
    t->setOn(syn);
    t->tip = "In time: a low passes in a note length, and every bar of the song always has the same weather. Free: a speed in Hz";
    const int sky = song::wtSky(P);
    auto go = [this](int k) { return [this, k] { setP("sky", Value::num(k)); later(); }; };
    r->add<Button>("\xE2\x80\xB9", go((sky + al::weather::SKIES - 2) % al::weather::SKIES + 1))->tip = "The sky before";
    s.list(r, "Sky No. " + std::to_string(sky), "The number of the sky. Every number is another weather, and always the same one", [sky, go] {
      std::vector<Choice> o;
      for (int k = 1; k <= al::weather::SKIES; ++k) o.push_back({"Sky No. " + std::to_string(k), "", go(k), k == sky});
      return o;
    });
    r->add<Button>("\xE2\x80\xBA", go(sky % al::weather::SKIES + 1))->tip = "The next sky";
    static const char* kStart[] = {"With the song", "On every note", "Free"};
    const int rt = std::clamp((int)num(P, "rt", 0), 0, 2);
    s.list(r, kStart[rt], "Where the weather starts over", [set = &s, this, rt] {
      std::vector<Choice> o;
      for (int i = 0; i < 3; ++i) o.push_back({kStart[i], "", [this, i] { setP("rt", Value::num(i)); later(); }, i == rt});
      return o;
    });
  } else if (tab == "p") {
    s.dials({{"px", nullptr, "where on the map it is listened to, from left to right. Drag the cross in the picture"},
             {"py", nullptr, "further up on the map. Lows pass in the middle, at the edges it stays calmer"},
             {"dlen", nullptr, "how long one drop rings"}});
    View* r = s.row();
    r->wrap();
    const double dg = num(P, "dg", .25);
    std::string g = "1/16";
    for (const Grid& q : kGrids) if (std::fabs(q.beats - dg) < 1e-6) g = q.name;
    s.list(r, "Drops on " + g, "The grid that single drops fall on", [this, dg] {
      std::vector<Choice> o;
      for (const Grid& q : kGrids) o.push_back({q.name, "", [this, b = q.beats] { setP("dg", Value::num(b)); later(); }, std::fabs(q.beats - dg) < 1e-6});
      return o;
    });
    const bool lo = num(P, "lo", 0) != 0;
    auto* b = r->add<Button>("Loose", [this, lo] { setP("lo", Value::boolean(!lo)); later(); });
    b->setOn(lo);
    auto* w = r->add<Button>("Drops as notes", [this] { if (rainNotes) rainNotes(std::string(fMods.at((size_t)fSel).get("id").str())); });
    w->tip = "Writes the drops into a new clip on this track, in the song's key: over the loop when it is on, else four bars from the playhead";
    b->tip = "Drops fall a little after the grid, never twice the same way, but the same each time the song plays";
  } else {
    s.outputs("No outputs yet. Add one, then click any knob in the devices. That knob then follows the weather.", song::kVmOutputs, true, [&](View* row, size_t i) {
      const int at = song::wtOut(m, i).at;
      s.list(row, song::kWtValues[at].name, song::kWtValues[at].tip, [this, i, at] {
        std::vector<Choice> o;
        for (int k = 0; k < al::weather::VALUES; ++k) o.push_back({song::kWtValues[k].name, song::kWtValues[k].tip, [this, i, k] { setRoute(i, "at", Value::str(song::kWtValues[k].id)); later(); }, k == at});
        return o;
      })->width(82);
    });
  }
  weatherNow();
}

void ModulatorsView::weatherNow() {
  if (!fWeather || fSel >= count()) return;
  const Value m = fMods.at((size_t)fSel);
  const bool off = song::modOff(m);
  for (size_t i = 0; i < fDepths.size(); ++i) fDepths[i]->setNow(off ? 0 : fWeather->value((int)i), !al::weather::oneWay(song::wtOut(m, i).at));
}

// ---------------------------------------------------------------- Web
// The net on the left. Beside it the knobs its knots move, the net itself, or who plucks it.
void ModulatorsView::buildWeb() {
  const Value m = fMods.at((size_t)fSel), P = m.get("p");
  const std::string tab = P.get("tab").str() == "w" ? "w" : P.get("tab").str() == "p" ? "p" : "o";
  const int n = song::wbKnots(P);
  View* all = fBody->add<View>();
  all->row().gap(8).alignItems(3).height(fIn ? 162.f : 136.f);
  fWeb = all->add<WebField>(fIn ? 160.f : 134.f);
  fWeb->setMod(m);
  for (size_t i = 0; i < m.get("routes").size(); ++i) fWeb->names.push_back(knobName(std::string(m.get("routes").at(i).get("pid").str())));
  fWeb->onMove = [this] { webNow(); };
  // the hand itself goes to the engine at once (al::web::desk); here it is only written, as three lanes
  fWeb->onPull = [this](int knot, double x, double y, int phase) {
    if (phase == 0) fPulls = pullKnobs && pullKnobs({dialPid("gk"), dialPid("gx"), dialPid("gy")});
    if (!fPulls || !touch) return;
    const double k = (knot + 1) / 16.0, X = x * .5 + .5, Y = y * .5 + .5;
    auto all = [&](double a, double b, double c, int ph) { touch(dialPid("gx"), b, ph); touch(dialPid("gy"), c, ph); touch(dialPid("gk"), a, ph); };
    if (phase == 0) all(0, X, Y, 0);
    if (phase < 2) all(k, X, Y, 1); else { all(0, X, Y, 2); fPulls = false; }
  };
  View* box = all->add<View>();
  box->gap(5).grow(1).shrink(1);
  Side s{this, m, P, "web", colorOf(m), box};
  s.head(song::wbPresets(), song::wbWith, "Ready-made webs. Your outputs stay as they are", tab,
         {{"o", "Outputs", "The knobs it moves"}, {"w", "Net", "The net, and how it swings"}, {"p", "Plucks", "Who plucks it"}});
  const bool syn = num(P, "syn", 1) != 0;
  const std::string by(P.get("by").str());
  if (tab == "w") {
    s.dials({{syn ? "sync" : "hz", "Swing", "how long the net takes to swing out and back once"},
             {"sw", nullptr, "how many times it swings until it rests"},
             {"ho", nullptr, "how much a knot pulls its neighbours along. At 0 every knot swings alone"},
             {"wi", nullptr, "a wind from the left that keeps the net moving while the song plays"},
             {"amt", nullptr, "how far all its knobs move"}});
    View* r = s.row();
    r->wrap();
    auto* t = r->add<Button>(syn ? "In time" : "Free (Hz)", [this, syn] { setP("syn", Value::boolean(!syn)); later(); });
    t->setOn(syn);
    t->tip = "In time: a swing is a note length, and every bar of the song always moves the same. Free: a speed in Hz";
    const int kind = song::wbKind(P);
    s.list(r, song::kWbNets[kind].name, "What the net is tied like", [this, kind] {
      std::vector<Choice> o;
      for (int k = 0; k < al::web::KINDS; ++k) o.push_back({song::kWbNets[k].name, song::kWbNets[k].tip, [this, k] { setP("net", Value::str(song::kWbNets[k].id)); later(); }, k == kind});
      return o;
    });
    s.list(r, std::to_string(n) + " knots", "How many knots the net has", [this, n] {
      std::vector<Choice> o;
      for (int k = 3; k <= al::web::MOST; ++k) o.push_back({std::to_string(k) + " knots", "", [this, k] { setP("num", Value::num(k)); later(); }, k == n});
      return o;
    });
  } else if (tab == "p") {
    s.dials({{"pl", nullptr, "how hard a pluck throws a knot"}, {"gx", nullptr, "the recorded hand: how far it pulls to the side"},
             {"gy", nullptr, "the recorded hand: how far it pulls up or down"}, {"gk", nullptr, "the recorded hand: the knot it holds, 0 for none"}});
    View* r = s.row();
    r->wrap();
    const double pg = num(P, "pg", 0);
    static const std::pair<const char*, double> kPlucks[] = {{"Every 8 bars", 32}, {"Every 4 bars", 16}, {"Every 2 bars", 8}, {"Every bar", 4}, {"Every 1/2", 2}, {"Every 1/4", 1}, {"Every 1/8", .5}};
    std::string word = by == "n" ? "Notes pluck" : by == "s" ? "A sound plucks" : "Only the hand";
    if (by == "g") for (auto& [name, b] : kPlucks) if (std::fabs(b - pg) < 1e-6) word = name;
    auto with = [this](const char* who, double grid) {
      return [this, who, grid] {
        const Value now = fMods.at((size_t)fSel);
        put(fm::objWith(now, fm::key("p"), fm::objWith(fm::objWith(now.get("p"), fm::key("by"), Value::str(who)), fm::key("pg"), Value::num(grid))));
        later();
      };
    };
    s.list(r, word, "Who plucks the net besides your hand", [with, by, pg] {
      std::vector<Choice> o{{"Only the hand", "", with("g", 0), by == "g" && pg <= 0}};
      for (auto& [name, b] : kPlucks) o.push_back({name, "", with("g", b), by == "g" && std::fabs(b - pg) < 1e-6});
      o.push_back({"Notes pluck", "Every note on this track", with("n", 0), by == "n"});
      o.push_back({"A sound plucks", "Every hit of a track, a kick for example", with("s", 0), by == "s"});
      return o;
    });
    const int pk = std::clamp((int)std::lround(num(P, "pk", -1)), -1, n - 1);
    s.list(r, pk < 0 ? "Each knot in turn" : "Knot " + std::to_string(pk + 1), "Which knot is plucked", [this, n, pk] {
      std::vector<Choice> o{{"Each knot in turn", "", [this] { setP("pk", Value::num(-1)); later(); }, pk < 0}};
      for (int k = 0; k < n; ++k) o.push_back({"Knot " + std::to_string(k + 1), "", [this, k] { setP("pk", Value::num(k)); later(); }, k == pk});
      return o;
    });
    if (by == "s") {
      std::string src = "this track";
      if (tracks) { const Value T = tracks(); for (size_t i = 0; i < T.size(); ++i) if (!P.get("src").str().empty() && T.at(i).get("id").str() == P.get("src").str()) src = std::string(T.at(i).get("name").str()); }
      auto* sb = r->add<Button>("Plucked by: " + src + kArrow);
      sb->tip = "The track whose hits pluck the net";
      sb->onClick = [this, sb] { const SkRect q = sb->winRect(); if (window()) openMenu(*window(), sources(), {q.left(), q.bottom() + 2}); };
    }
  } else {
    s.outputs("No outputs yet. Add one, then click any knob in the devices. That knob then hangs on a knot.", song::kWbOutputs, false, [&](View* row, size_t i) {
      const song::WbOut out = song::wbOut(m, i);
      const int kn = std::min(out.kn, n - 1);
      s.list(row, "Knot " + std::to_string(kn + 1), "The knot this knob hangs on", [this, i, n, kn] {
        std::vector<Choice> o;
        for (int k = 0; k < n; ++k) o.push_back({"Knot " + std::to_string(k + 1), "", [this, i, k] { setRoute(i, "kn", Value::num(k)); later(); }, k == kn});
        return o;
      })->width(76);
      s.list(row, song::kWbValues[out.at].name, song::kWbValues[out.at].tip, [this, i, at = out.at] {
        std::vector<Choice> o;
        for (int k = 0; k < al::web::VALUES; ++k) o.push_back({song::kWbValues[k].name, song::kWbValues[k].tip, [this, i, k] { setRoute(i, "at", Value::str(song::kWbValues[k].id)); later(); }, k == at});
        return o;
      })->width(112);
    });
  }
  webNow();
}

void ModulatorsView::webNow() {
  if (!fWeb || fSel >= count()) return;
  const Value m = fMods.at((size_t)fSel);
  const bool off = song::modOff(m);
  for (size_t i = 0; i < fDepths.size(); ++i) fDepths[i]->setNow(off ? 0 : fWeb->value((int)i), !al::web::oneWay(song::wbOut(m, i).at));
}

// ---------------------------------------------------------------- Morph pad
// The pad on the left. Beside it what fills it, its dials, and one row per dot.
void ModulatorsView::buildMorph() {
  const Value m = fMods.at((size_t)fSel), P = m.get("p"), dots = P.get("dots");
  const std::string id(m.get("id").str());
  View* all = fBody->add<View>();
  all->row().gap(8).alignItems(3).height(fIn ? 162.f : 136.f);
  fMorph = all->add<MorphField>(fIn ? 160.f : 134.f);
  fMorph->setMod(m);
  auto keep = [this, id](int dot, double x, double y, double fx, double fy) {
    if (!editTrack) return;
    if (dot < 0 && fMods.at((size_t)fSel).get("p").get("dots").size() >= song::kMpDots) {
      if (window()) window()->notify("The pad has five dots, the most it can hold. Right-click one to store this sound there.");
      return;
    }
    editTrack("Morph pad", [=](const Value& T, int t) { return song::mpStore(T, t, id, dot, x, y, fx, fy); });
  };
  auto rename = [this](int dot) {
    if (!askName) return;
    const std::string now(fMods.at((size_t)fSel).get("p").get("dots").at((size_t)dot).get("name").str());
    askName("Name of the dot", now, [this, dot](const std::string& to) {
      if (to.empty() || fSel >= count()) return;
      const Value one = fMods.at((size_t)fSel);
      if (!song::isMp(one)) return;
      put(fm::objWith(one, fm::key("p"), song::mpDotSet(one.get("p"), (size_t)dot, "name", Value::str(to.substr(0, 24)))));
      later();
    });
  };
  auto drop = [this, id](int dot) { if (editTrack) editTrack("Remove a dot", [=](const Value& T, int t) { return song::mpWithout(T.at((size_t)t), id, (size_t)dot); }); };
  fMorph->onFinger = [this](double x, double y, int phase) { pull({{"px", x}, {"py", y}}, phase); };
  fMorph->onDot = [this](int k, double x, double y) {
    const Value now = fMods.at((size_t)fSel);
    auto r = [](double v) { return Value::num(std::round(v * 1e4) / 1e4); };
    put(fm::objWith(now, fm::key("p"), song::mpDotSet(song::mpDotSet(now.get("p"), (size_t)k, "x", r(x)), (size_t)k, "y", r(y))));
  };
  fMorph->onKeep = keep;
  fMorph->onMenu = [this, keep, rename, drop](int k, SkPoint at) {
    if (!window()) return;
    const SkPoint f = fMorph->finger();
    std::vector<ui::MenuItem> o;
    if (k < 0) {
      double x, y;
      fMorph->toPad(at, x, y);
      o.push_back({"Keep this sound as a dot here", [=] { keep(-1, x, y, f.x(), f.y()); }});
    } else {
      o.push_back({"Store this sound here", [=] { keep(k, 0, 0, f.x(), f.y()); }});
      o.push_back({"Rename", [=] { rename(k); }});
      ui::MenuItem d{"Remove", [=] { drop(k); }};
      d.danger = true;
      o.push_back(std::move(d));
    }
    const SkRect r = fMorph->winRect();
    openMenu(*window(), std::move(o), {r.left() + at.x(), r.top() + at.y()});
  };
  View* box = all->add<View>();
  box->gap(5).grow(1).shrink(1);
  Side s{this, m, P, "morph", colorOf(m), box};
  View* top = s.row();
  s.list(top, "Fill the pad", "Five dots at once: from the device's own presets, or variations of the sound as it is now", [this, id] {
    std::vector<Choice> o;
    for (auto& [key, name, tip] : song::mpFills())
      o.push_back({name, tip, [this, id, key = key] { if (editTrack) editTrack("Fill the Morph pad", [=](const Value& T, int t) { return song::mpFill(T, t, id, key); }); }, false});
    return o;
  });
  auto* k = top->add<Button>("Keep this sound", [this, keep] {
    // a free place: where the finger is, or the corner with the most room
    const Value p = fMods.at((size_t)fSel).get("p");
    const al::morph::Pad D = song::mpPad(p);
    const SkPoint f = fMorph->finger();
    double bx = f.x(), by = f.y();
    auto room = [&](double x, double y) { double d = 9; for (int i = 0; i < D.n; ++i) d = std::min(d, std::hypot(x - D.x[i], y - D.y[i])); return d; };
    if (room(bx, by) < .12)
      for (auto [x, y] : {std::pair<double, double>{.12, .85}, {.88, .85}, {.88, .15}, {.12, .15}, {.5, .5}}) if (room(x, y) > room(bx, by) + 1e-9) { bx = x; by = y; }
    keep(-1, bx, by, f.x(), f.y());
  });
  k->tip = "The device as it sounds now becomes a dot. Turn its dials, press here again, and the finger glides between the two";
  if (!fIn) {
    top->add<Button>("Remove", [this] { removeSelected(); })->tip = "Remove this modulator";
    top->add<View>()->grow(1);
    top->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); })->tip = "Close the modulators";
  }
  s.dials({{"px", "Across", "the finger from left to right. A lane or another modulator can move it"},
           {"py", "Up", "the finger from the bottom to the top. A lane or another modulator can move it"},
           {"amt", nullptr, "how far the pad moves the device. At 0 it stands at its own settings"}});
  View* rows = box->add<View>();
  rows->row().wrap().gap(4).alignItems(1);
  for (size_t i = 0; i < dots.size(); ++i) {
    auto* b = rows->add<Button>(std::string(dots.at(i).get("name").str()), [this, i] {
      const al::morph::Pad D = song::mpPad(fMods.at((size_t)fSel).get("p"));
      if ((int)i >= D.n) return;
      const SkPoint f = fMorph->finger();
      pull({{"px", f.x()}, {"py", f.y()}}, 0);
      pull({{"px", D.x[i]}, {"py", D.y[i]}}, 1);
      pull({{"px", D.x[i]}, {"py", D.y[i]}}, 2);
    });
    b->label()->colorFn = [c = morphColor((int)i)](const Theme&) { return c; };
    b->label()->refresh();
    b->tip = "Go to this dot. Right-click it on the pad to store, rename or remove it";
  }
  const size_t n = m.get("routes").size();
  if (dots.size() > 1) rows->add<Label>(n == 1 ? "1 dial moves" : std::to_string(n) + " dials move", 1, Label::Lab);
  morphNow();
}

void ModulatorsView::morphNow() {
  if (!fMorph || fSel >= count()) return;
  auto at = [&](const char* k) {
    const Dial* d = dial(k);
    if (!d) return .5;
    const ui::DialLook& l = d->look();
    const double base = l.lane && l.on ? l.v : d->value();
    return std::clamp(base + (l.mod && (l.live || l.shown) ? l.now : 0), 0.0, 1.0);
  };
  fMorph->setFinger(at("px"), at("py"));
}

}  // namespace fn::dev
