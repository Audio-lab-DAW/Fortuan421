// Fortuan Native: checks of the two main dials, the dice and the slide on the pads (devices/main_dials.h, devices/dice.h,
// song/pad_slide.h), called from devices_test.cpp.
#pragma once
#include "devices/dice.h"
#include "devices/dice_window.h"
#include "devices/main_dials.h"
#include "song/knobs.h"
#include "song/pad_slide.h"

template <class C>
void mainDialChecks(C&& check) {
  const Catalog& cat = Catalog::get();
  std::string bad, none, still;
  int n = 0;
  for (const bool inst : {true, false})
    for (const DeviceDef& d : inst ? cat.instruments() : cat.effects()) {
      const MainDials& m = mainDials(d);
      for (const std::string& k : {m.a, m.b, m.slide}) if (!k.empty() && !d.param(k)) bad += " " + d.type + ":" + k;
      if (!m.a.empty() && m.a == m.b) bad += " " + d.type + " twice";
      const std::string g = glideDial(d);
      if (!g.empty() && !d.param(g)) bad += " " + d.type + ":" + g;
      const auto o = dialOrder(d);
      if (o.size() != d.params.size() || std::set<const ParamDef*>(o.begin(), o.end()).size() != o.size()) still += " " + d.type;
      if (!m.a.empty() && (o.empty() || o[0]->k != m.a || (!m.b.empty() && o[1]->k != m.b))) still += " " + d.type;
      if (d.params.size() < 2 || d.type == "vst3") continue;
      ++n;
      if (m.a.empty() && d.type != "drums" && d.type != "vxkit" && d.type != "eq" && d.type != "ftsf" && d.type != "nmono") none += " " + d.type;
      if (inst && m.slide.empty() && d.type != "drums" && d.type != "vxkit") none += " " + d.type + " (slide)";
    }
  check(n > 100 && bad.empty(), "main dials: every one named is a dial of its device" + bad);
  check(none.empty(), "main dials: every device names its two, every instrument the one a finger slides" + none);
  check(still.empty(), "main dials: they come first, no dial is lost" + still);
  fm::Value T;
  std::string err;
  fm::json::read(R"([{"id":"a","name":"Bass","inst":{"preset":"venom"},"fx":[{"id":"f","type":"hall","on":true,"p":{}}]}])", T, err);
  auto firstOf = [&](bool mainFirst, const std::string& dev) {
    std::string o;
    int k = 0;
    for (const song::Knob& q : song::knobsOf(T, 0, mainFirst)) if ((q.kind == song::Knob::Inst ? "inst" : q.kind == song::Knob::Fx ? "fx" : "") == dev && k++ < 2) o += q.key + " ";
    return o;
  };
  check(firstOf(true, "inst") == "fc ap " && firstOf(true, "fx") == "decay size ", "main dials: first on a controller (" + firstOf(true, "inst") + firstOf(true, "fx") + ")");
}

template <class C>
void diceChecks(C&& check) {
  const Catalog& cat = Catalog::get();
  std::string loud, out, moved, held, same;
  int with = 0;
  for (const DeviceDef& d : cat.instruments()) {
    const auto groups = diceGroups(d);
    if (groups.empty()) continue;
    ++with;
    std::set<std::string> may, names;
    for (const DiceGroup& g : groups) {
      if (!names.insert(g.name).second) same += " " + d.type + ":" + g.name;
      for (auto& k : g.dials) {
        may.insert(k);
        const std::string l = d.param(k)->label;
        if (l == "Gain" || l == "Level" || l == "Volume" || l == "Tune" || l == "Fine" || l == "Mix" || l == "Voices") loud += " " + d.type + ":" + l;
      }
      may.insert(g.choices.begin(), g.choices.end());
    }
    fm::Value v = fm::objWith(fm::emptyObj(), fm::key("preset"), fm::Value::str(d.type));
    v = fm::objWith(v, fm::key("buf"), fm::Value::str("mine"));
    double way[2] = {0, 0};
    for (int f = 0; f < 2; ++f)
      for (uint32_t seed = 1; seed <= 12; ++seed) {
        const fm::Value w = rollInst(d, v, f ? 1 : .1, {}, seed);
        if (fm::json::toText(w) != fm::json::toText(rollInst(d, v, f ? 1 : .1, {}, seed))) out += " " + d.type + " (not the same twice)";
        const fm::ObjRep* r = w.obj();
        for (uint32_t i = 0; r && i < r->size(); ++i) {
          const std::string k = fm::keyText(r->keyAt(i));
          if (k == "preset" || k == "buf") { if (fm::json::toText(r->valAt(i)) != fm::json::toText(v.get(k))) moved += " " + d.type + ":" + k; continue; }
          if (!may.count(k)) moved += " " + d.type + ":" + k;
          if (const ParamDef* q = d.param(k)) {
            const double x = r->valAt(i).num();
            if (!(x >= q->lo - 1e-9 && x <= q->hi + 1e-9)) out += " " + d.type + ":" + k;
            way[f] += std::fabs(q->toNorm(x) - q->toNorm(q->def));
          }
        }
        const std::set<std::string> lock = {groups[0].name};
        const fm::Value L = rollInst(d, v, 1, lock, seed), A = rollInst(d, v, 1, {}, seed);
        for (const DiceGroup& g : groups)
          for (const std::string& k : g.dials)
            if (fm::json::toText(L.get(k)) != fm::json::toText((&g == &groups[0] ? v : A).get(k))) held += " " + d.type + ":" + k;
      }
    if (!(way[1] > way[0] * 3)) out += " " + d.type + " (How far)";
  }
  check(with >= 45, "dice: " + std::to_string(with) + " instruments have them");
  check(same.empty(), "dice: every group has its own name" + same);
  check(loud.empty() && moved.empty(), "dice: no level, tuning or mix is rolled, nothing else either" + loud + moved);
  check(out.empty(), "dice: every value stays in its dial's range, far goes further than close" + out);
  check(held.empty(), "dice: a locked group stays, the others roll as they would have" + held);
}

template <class C>
void padSlideChecks(C&& check) {
  fm::Value T, sc;
  std::string err;
  auto read = [&](const char* t) { fm::Value v; fm::json::read(t, v, err); return v; };
  T = read(R"([{"id":"a","inst":{"preset":"saw"}},{"id":"b","inst":{"preset":"drums"}},{"id":"c","inst":{"preset":"saw"},"slide":{"k":"res","a":-1}},{"id":"d","inst":{"preset":"saw"},"slide":{"k":"-","a":0.5}},{"id":"e","inst":{"preset":"venom"},"slide":{"k":"cutoff","a":1}}])");
  auto dial = [&](int t) { const song::PadSlide s = song::padSlide(T.at((size_t)t)); return s.dial ? s.dial->k : std::string("none"); };
  check(dial(0) == "cutoff" && song::padSlide(T.at(0)).amount == .5, "pad slide: an instrument names its dial, half way as it comes");
  check(dial(1) == "none" && dial(2) == "res" && song::padSlide(T.at(2)).amount == -1 && dial(3) == "none", "pad slide: a kit has none, another dial or nothing can be chosen");
  check(dial(4) == "fc", "pad slide: another instrument came: its own dial (" + dial(4) + ")");
  sc = read(R"({"nodes":[{"id":"a","inst":{},"clips":[{"notes":[{"p":60}]}]},{"id":"c","inst":{},"clips":[{"notes":[{"p":60,"nex":{"pt":[[0,1]]}}]}]},{"id":"e","inst":{},"npmpe":8,"clips":[]}]})");
  const fm::Value o = song::withPadSlides(sc, T);
  check(!o.get("nodes").at(0).get("slide").isObj(), "pad slide: a track nobody slides on is written as before");
  check(o.get("nodes").at(1).get("slide").get("k").str() == "res" && o.get("nodes").at(1).get("slide").get("hi").num() > 0 && o.get("nodes").at(2).get("slide").get("k").str() == "fc", "pad slide: drawn or played, the engine hears which dial");
  ui::MenuItem m = song::padSlideItem(T.at(0), [](const fm::Value&) {});
  check(m.label == "Slide on the pads" && m.value == "Cutoff" && m.kids.size() > 4 && song::padSlideItem(T.at(1), [](const fm::Value&) {}).label.empty(), "pad slide: its menu");
}
