// Fortuan Native: the controls of a Tide modulator in the Modulators tab (mods.h): the water with its floats on the left; beside it
// the knobs they move, the water, or its stones.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>

#include "devices/inst_pics.h"
#include "devices/mods.h"
#include "devices/note_lengths.h"
#include "song/knobs.h"
#include "song/mod_dials.h"
#include "song/tide_mod.h"

namespace fn::dev {
using namespace fn::ui;
using fm::Value;

namespace {
double num(const Value& o, const char* k, double d) { Value v = o.get(k); return v.isNum() ? v.num() : v.isBool() ? v.boolean() : d; }
struct Item { std::string name, tip; std::function<void()> run; bool on; };
Value routesWith(const Value& R, size_t i, const char* k, const Value& v) {
  std::vector<Value> xs;
  for (size_t r = 0; r < R.size(); ++r) xs.push_back(r == i ? fm::objWith(R.at(r), fm::key(k), v) : R.at(r));
  return fm::makeArr(std::move(xs));
}
}  // namespace

void ModulatorsView::buildTide() {
  const Value m = fMods.at((size_t)fSel), P = m.get("p");
  const SkColor col = colorOf(m);
  const std::string tab = P.get("tab").str() == "w" ? "w" : P.get("tab").str() == "s" ? "s" : "o";
  View* all = fBody->add<View>();
  all->row().gap(8).alignItems(3).height(fIn ? 162.f : 136.f);
  fTide = all->add<TideField>(fIn ? 230.f : 200.f, fIn ? 160.f : 134.f);
  fTide->setMod(m);
  fTide->onMove = [this] { tideNow(); };
  auto setR = [this](size_t i, const char* k, Value v) {
    const Value now = fMods.at((size_t)fSel), L = now.get("routes");
    if (i < L.size()) put(fm::objWith(now, fm::key("routes"), routesWith(L, i, k, v)));
  };
  fTide->onPlace = [this, setR](int i, double u) {
    const std::string key = "s@" + std::string(fMods.at((size_t)fSel).get("routes").at((size_t)i).get("pid").str());
    setR((size_t)i, "s", Value::num(u));
    for (auto& [k, b] : fBars) if (k == key) b->setValue((float)u);
  };
  fTide->onWater = [this](double ph, double lv) {
    const Value now = fMods.at((size_t)fSel);
    put(fm::objWith(now, fm::key("p"), fm::objWith(fm::objWith(now.get("p"), fm::key("ph"), Value::num(ph)), fm::key("lv"), Value::num(lv))));
    if (Dial* d = dial("ph")) d->setValue((float)ph);
    if (Dial* d = dial("lv")) d->setValue((float)(lv * .5 + .5));
  };

  View* side = all->add<View>();
  side->gap(5).grow(1).shrink(1);
  auto rowOf = [&] { View* r = side->add<View>(); r->row().gap(4).alignItems(1); return r; };
  View* top = rowOf();
  auto list = [this](View* in, const std::string& word, const char* tip, std::function<std::vector<Item>()> items) {
    auto* b = in->add<Button>(word + " \xE2\x96\xBE");
    b->tip = tip;
    b->onClick = [this, b, items = std::move(items)] {
      std::vector<ui::MenuItem> o;
      for (Item& i : items()) {
        ui::MenuItem k{i.name, i.run};
        k.check = true;
        k.checked = i.on;
        k.sub = i.tip;
        o.push_back(std::move(k));
      }
      const SkRect r = b->winRect();
      if (window()) openMenu(*window(), std::move(o), {r.left(), r.bottom() + 2});
    };
    return b;
  };
  auto set = [this](const char* k, Value v) { return [this, k, v] { setP(k, v); later(); }; };
  const std::string pre(P.get("pre").str());
  std::string preName = song::tmPresets()[0].second;
  for (auto& [id, name] : song::tmPresets()) if (id == pre) preName = name;
  list(top, preName, "Ready-made waters. Your outputs stay as they are", [this, pre] {
    std::vector<Item> o;
    for (auto& [id, name] : song::tmPresets())
      o.push_back({name, "", [this, id = id] {
        const Value now = fMods.at((size_t)fSel);
        put(fm::objWith(now, fm::key("p"), song::tmWith(now.get("p"), id)));
        later();
      }, id == pre});
    return o;
  });
  for (auto [v, name, tip] : {std::tuple<const char*, const char*, const char*>{"o", "Outputs", "The knobs it moves, a float for each"},
                              {"w", "Water", "How the waves run"}, {"s", "Stones", "Notes or a sound throw stones in, and their rings move the knobs"}}) {
    auto* b = top->add<Button>(name, set("tab", Value::str(v)));
    b->setOn(tab == v);
    b->tip = tip;
  }
  if (!fIn) {
    top->add<Button>("Remove", [this] { removeSelected(); })->tip = "Remove this modulator";
    top->add<View>()->grow(1);
    top->add<Button>("\xE2\x9C\x95", [this] { if (onClose) onClose(); })->tip = "Close the modulators";
  }

  // the dials, from the same list as the knobs (song/mod_dials.h)
  const bool syn = num(P, "syn", 1) != 0;
  auto dials = [&](std::initializer_list<std::pair<const char*, const char*>> keys) {
    DialRow* dr = side->add<DialRow>();
    dr->row().padding(2, 3).gap(4);
    for (auto [k, tip] : keys) {
      const song::ModDial* q = song::modDial("tide", k);
      const std::string key = k;
      Dial* d = dr->addDial(key == "hz" ? "Speed" : q->def.label, col, 30);
      auto norm = [q, key](double v) { return key == "sync" ? song::noteNorm("tide", v) : q->def.toNorm(v); };
      auto real = [q, key](double t) { return key == "sync" ? song::modNotes("tide")[(size_t)song::noteAt("tide", t)].beats : q->def.fromNorm(t); };
      d->bipolar = q->def.lo < 0;
      if (key == "sync") d->steps = (int)song::modNotes("tide").size();
      if (key == "q") d->steps = 17;
      if (key == "ph") d->endless = true;
      d->defaultValue = (float)norm(q->def.def);
      d->setValue((float)norm(num(P, k, q->def.def)));
      const ParamDef* time = modTime("tide", key == "sync" ? "hz" : key);  // Speed and Calm after can be held to a note length
      const double nl = !time ? 0 : key == "sync" ? num(P, "sync", 4) : num(fMods.at((size_t)fSel).get("noteLen"), k, 0);
      const double held = nl > 0 && (key == "sync" || holdsNote(*time, num(P, k, q->def.def), nl, picTempo())) ? nl : 0;
      const std::string note = key != "sync" && held > 0 ? noteShort(held) : "";
      d->format = [key, real, q, note, at = d->value()](float t) {
        if (!note.empty() && t == at) return note;
        char b[24];
        if (key == "sync") return std::string(song::modNotes("tide")[(size_t)song::noteAt("tide", t)].name);
        if (key == "ph") return std::to_string((int)std::lround(t * 360)) + "\xC2\xB0";
        if (key == "q" && real(t) < 2) return std::string("smooth");
        if (key == "wa" || key == "sp") { std::snprintf(b, sizeof b, key == "wa" ? "%.2g\xC3\x97" : "%.2g/s", real(t)); return std::string(b); }
        return q->def.format(real(t));
      };
      d->refresh();
      d->tip = std::string(q->def.label) + ": " + tip;
      wire(d, key, [this, k = std::string(k), real](float t) {
        const double v = std::round(real(t) * 1e4) / 1e4;
        if (num(fMods.at((size_t)fSel).get("p"), k.c_str(), -1e9) != v) setP(k, Value::num(k == "sync" ? real(t) : v));
      }, !time ? std::function<ui::MenuItem()>() : [this, time, held] {
        return noteMenu(*time, held, [this, time](double b) { setNote(*time, b); }, [this, time] { setNote(*time, 0); });
      });
    }
  };
  auto thrower = [&](View* r) {
    const bool sound = P.get("by").str() == "s";
    list(r, sound ? "Thrown by: a sound" : "Thrown by: notes", "What throws the stones", [set, sound] {
      return std::vector<Item>{{"Every note on this track", "", set("by", Value::str("n")), !sound}, {"Every hit in a sound", "", set("by", Value::str("s")), sound}};
    });
    if (!sound) return;
    std::string src = "this track";
    if (tracks) { const Value T = tracks(); for (size_t i = 0; i < T.size(); ++i) if (!P.get("src").str().empty() && T.at(i).get("id").str() == P.get("src").str()) src = std::string(T.at(i).get("name").str()); }
    auto* sb = r->add<Button>(src + " \xE2\x96\xBE");
    sb->tip = "The track whose hits throw the stones";
    sb->onClick = [this, sb] { const SkRect q = sb->winRect(); if (window()) openMenu(*window(), sources(), {q.left(), q.bottom() + 2}); };
  };
  if (tab == "w") {
    dials({{syn ? "sync" : "hz", "how long the water takes until it is back where it was"},
           {"wa", "how many crests lie between the banks. One: a wave passes the floats one after the other"},
           {"ri", "smaller, faster waves on top"},
           {"de", "in deep water long waves overtake short ones, so the shape keeps changing"},
           {"re", "the banks throw the waves back. All the way up it only rises and falls"},
           {"lv", "lifts or lowers all the water"},
           {"ph", "where the water starts"},
           {"q", "the floats only stand on so many heights"},
           {"amt", "how far all its knobs move"}});
    View* r = rowOf();
    r->wrap();
    auto* s = r->add<Button>(syn ? "In time" : "Free (Hz)", [this, syn] { setP("syn", Value::boolean(!syn)); later(); });
    s->setOn(syn);
    s->tip = "In time: a wave is a note length, and every bar of the song always has the same water. Free: a speed in Hz";
    const bool left = P.get("dir").str() == "l";
    list(r, left ? "To the left" : "To the right", "Which way the waves run", [set, left] {
      return std::vector<Item>{{"To the right", "", set("dir", Value::str("r")), !left}, {"To the left", "", set("dir", Value::str("l")), left}};
    });
    static const char* const over[] = {"With the song", "On every note", "Free"};
    const int rt = std::clamp((int)num(P, "rt", 0), 0, 2);
    list(r, over[rt], "Where it starts over", [set, rt] {
      std::vector<Item> o;
      for (int i = 0; i < 3; ++i) o.push_back({over[i], "", set("rt", Value::num(i)), i == rt});
      return o;
    });
  } else if (tab == "s") {
    dials({{"st", "how high the rings are"},
           {"wh", "where a stone falls: the white mark over the water"},
           {"sp", "how fast a ring runs, in widths of the water a second"},
           {"ca", "how long until a ring is gone"},
           {"lv", "lower the water, and only the rings are felt"}});
    View* r = rowOf();
    r->wrap();
    thrower(r);
  } else {
    auto* sc = side->add<ScrollView>();
    sc->grow(1).shrink(1);
    sc->height(80);
    View* rows = sc->content();
    rows->gap(3);
    const Value R = m.get("routes");
    if (!R.size()) rows->add<Label>("No outputs yet. Add one, then click any knob in the devices. That knob then rides on the water.", 1, Label::Lab)->width(360);
    for (size_t i = 0; i < R.size(); ++i) {
      const std::string pid(R.at(i).get("pid").str());
      const song::TmOut out = song::tmOut(m, i);
      const SkColor pc = sigilColor((int)i);
      View* row = rows->add<View>();
      row->row().gap(3).alignItems(1);
      auto* n = row->add<Label>(std::to_string(i + 1), 1, Label::Ink, 600);
      n->colorFn = [pc](const Theme&) { return pc; };
      n->refresh();
      n->width(10);
      list(row, song::kTmValues[out.at].name, song::kTmValues[out.at].tip, [this, setR, cur = out.at, i] {
        std::vector<Item> o;
        for (int k = 0; k < al::tidemod::VALUES; ++k) o.push_back({song::kTmValues[k].name, song::kTmValues[k].tip, [this, setR, i, k] { setR(i, "at", Value::str(song::kTmValues[k].id)); later(); }, k == cur});
        return o;
      })->width(104);
      auto* bar = row->add<DepthBar>(knobName(pid), (float)out.d, pc);
      wire(bar, "d@" + pid, [setR, i](float t) { setR(i, "d", Value::num(std::round((t * 2 - 1) * 1000) / 1000)); });
      fDepths.push_back(bar);
      auto* ce = row->add<DepthBar>("Centre", (float)out.c, pc);
      ce->setPlain(false, .5f);
      ce->grow(0).shrink(0).minWidth(88);
      ce->tip = "Centre: shifts the whole movement up or down. Drag sideways, double-click for 0";
      wire(ce, "c@" + pid, [setR, i](float t) { setR(i, "c", Value::num(std::round((t * 2 - 1) * 1000) / 1000)); });
      auto* pl = row->add<DepthBar>("Place", (float)out.s * 2 - 1, pc);
      pl->setPlain(true, .5f);
      pl->grow(0).shrink(0).minWidth(84);
      pl->tip = "Place: where its float lies between the banks. Drag sideways, or drag the float in the picture";
      wire(pl, "s@" + pid, [setR, i](float t) { setR(i, "s", Value::num(std::round(t * 1000) / 1000)); });
      if (!fIn) bar->grow(0).minWidth(240);
      row->add<Button>("\xE2\x9C\x95", [this, i] {
        const Value now = fMods.at((size_t)fSel), L = now.get("routes");
        std::vector<Value> xs;
        for (size_t r = 0; r < L.size(); ++r) if (r != i) xs.push_back(L.at(r));
        put(fm::objWith(now, fm::key("routes"), fm::makeArr(std::move(xs))));
        later();
      })->tip = "Stop moving this knob";
    }
    View* row = rows->add<View>();
    row->row().gap(4).alignItems(1);
    if (R.size() >= song::kVmOutputs) row->add<Label>("All 8 outputs are in use.", 1, Label::Lab);
    else {
      if (fIn) {
        auto* b = row->add<Button>("\xEF\xBC\x8B Add an output  " + std::to_string(R.size()) + " of 8");
        b->tip = "Click here, then click any knob in the devices, also one of another modulator";
        b->onClick = [this, b] { if (onMap) onMap(b); };
      }
      auto* c = row->add<Button>("Move a knob  \xE2\x96\xBE");
      c->tip = "Choose a knob this modulator moves (or right-click a dial)";
      c->onClick = [this, c] { const SkRect q = c->winRect(); if (window()) openMenu(*window(), targets(), {q.left(), q.bottom() + 2}); };
    }
    const bool key = num(P, "key", 0) != 0;
    auto* k = row->add<Button>("In key", [this, key] { setP("key", Value::boolean(!key)); later(); });
    k->setOn(key);
    k->tip = "Pitch and frequency knobs move in steps of the song's scale, counted from where the knob stands. The song needs a key";
  }
  tideNow();
}

void ModulatorsView::tideNow() {
  if (!fTide || fSel >= count()) return;
  const Value m = fMods.at((size_t)fSel);
  const bool off = song::modOff(m);
  for (size_t i = 0; i < fDepths.size(); ++i) fDepths[i]->setNow(off ? 0 : fTide->value((int)i), song::tmOut(m, i).at != al::tidemod::OVER);
}

}  // namespace fn::dev
