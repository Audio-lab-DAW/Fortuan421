// Fortuan Native (task NGP8): Racks. The page's Rack (FT-F33, type "ftrack"): effects in chains that run side by side, with
// four macros. 421Thalamus plays it as one device (native/engine/core/dev_rack.h); here are the commands and the Rack window:
//   fx.rack        put the selected track's effects in a rack (they become chain 1)
//   fx.rackPreset  add a saved rack to the selected track
//   fx.rackPanel   the Rack window: chains (gain, pan, mute, solo), their devices, macros and what they move, presets
// Saved racks live in the prefs (rack.presets, the page's UI.ftRackPre: [{id, n, at, p}]).
#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/safe_text.h"
#include "clips/clips.h"
#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/song_link.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "json.h"
#include "edits.h"
#include "rest/rest.h"
#include "rest/rest_util.h"

namespace fn::rest {

using fm::Value;
using frame::Json;

namespace {
Value parse(const std::string& t) { Value v; std::string e; fm::json::read(t, v, e); return v; }
std::string S_(const Value& v) { return std::string(v.str()); }
Value arrOf(const Value& v) { return v.isArr() ? v : fm::emptyArr(); }
std::vector<Value> listOf(const Value& v) { std::vector<Value> o; for (size_t i = 0; i < v.size(); ++i) o.push_back(v.at(i)); return o; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o.isObj() ? o : fm::emptyObj(), fm::key(k), std::move(v)); }
}  // namespace

bool rackDeviceOk(const std::string& type) {
  if (type.empty() || type == "ftrack" || type.compare(0, 4, "vst3") == 0 || type == "duck" || type == "sdly") return false;
  const dev::DeviceDef* d = dev::Catalog::get().fx(type);
  return d && !d->midi && d->offered;
}

Value rackChain(const std::string& name) {
  fm::ObjBuilder b;
  b.set(fm::key("id"), Value::str("ch" + fm::edits::newId()));
  b.set(fm::key("n"), Value::str(name));
  b.set(fm::key("g"), Value::num(0));
  b.set(fm::key("pan"), Value::num(0));
  b.set(fm::key("m"), Value::boolean(false));
  b.set(fm::key("s"), Value::boolean(false));
  b.set(fm::key("fx"), fm::emptyArr());
  return b.build();
}

Value newRack(const std::string& id) {
  if (const dev::DeviceDef* d = dev::Catalog::get().fx("ftrack")) return dev::newFx(*d, id);
  fm::ObjBuilder b;
  b.set(fm::key("id"), Value::str(id));
  b.set(fm::key("type"), Value::str("ftrack"));
  b.set(fm::key("on"), Value::boolean(true));
  b.set(fm::key("p"), fm::emptyObj());
  return b.build();
}

// ftF33Wrap: the effects a rack can hold leave the list and become chain 1 of a new rack, at the first one's place
Value rackWrap(const Value& fxList, const std::string& rackId, int* moved) {
  std::vector<Value> keep, mv;
  int at = -1;
  for (size_t i = 0; i < fxList.size(); ++i) {
    Value f = fxList.at(i);
    if (rackDeviceOk(S_(f.get("type")))) { if (at < 0) at = (int)keep.size(); mv.push_back(f); }
    else keep.push_back(f);
  }
  Value r = newRack(rackId);
  if (!mv.empty()) {
    Value c = with(rackChain("Chain 1"), "fx", fm::makeArr(std::vector<Value>(mv)));
    r = with(r, "p", with(r.get("p"), "ch", fm::makeArr({c})));
    keep.insert(keep.begin() + std::min<int>(at, (int)keep.size()), r);
  } else {
    keep.push_back(r);
  }
  if (moved) *moved = (int)mv.size();
  return fm::makeArr(std::move(keep));
}

// ftF33Fresh: a saved rack's settings with new chain and device ids (the macro mappings follow their devices)
Value rackFresh(const Value& p) {
  std::vector<std::pair<std::string, std::string>> ren;
  std::vector<Value> chs;
  for (const Value& c : listOf(p.get("ch"))) {
    if (!c.isObj()) continue;
    std::vector<Value> fx;
    for (const Value& d : listOf(c.get("fx"))) {
      if (!d.isObj() || !rackDeviceOk(S_(d.get("type")))) continue;
      const std::string nid = "fx" + fm::edits::newId();
      ren.push_back({S_(d.get("id")), nid});
      fx.push_back(with(d, "id", Value::str(nid)));
    }
    chs.push_back(with(with(c, "id", Value::str("ch" + fm::edits::newId())), "fx", fm::makeArr(std::move(fx))));
  }
  std::vector<Value> mm;
  for (const Value& q : listOf(p.get("mm"))) {
    for (auto& r : ren)
      if (r.first == S_(q.get("d"))) { mm.push_back(with(q, "d", Value::str(r.second))); break; }
  }
  return with(with(p, "ch", fm::makeArr(std::move(chs))), "mm", fm::makeArr(std::move(mm)));
}

// a macro mapping: device id, knob, macro 1..4, the part of the knob's range it moves (0..1), and the range itself for the engine
Value rackMap(const std::string& devId, const std::string& devType, const std::string& knob, int macro, double lo, double hi) {
  fm::ObjBuilder b;
  b.set(fm::key("d"), Value::str(devId));
  b.set(fm::key("k"), Value::str(knob));
  b.set(fm::key("m"), Value::num(macro));
  b.set(fm::key("lo"), Value::num(lo));
  b.set(fm::key("hi"), Value::num(hi));
  if (const dev::DeviceDef* d = dev::Catalog::get().fx(devType))
    if (const dev::ParamDef* pd = d->param(knob))
      b.set(fm::key("s"), fm::makeArr({Value::num(pd->lo), Value::num(pd->hi), Value::num(pd->log ? 1 : 0)}));
  return b.build();
}

namespace {

std::string gRack;  // the Rack whose window was opened from its device; empty or gone: the track's first one

int rackIndex(const Value& fx) {
  if (!gRack.empty())
    for (size_t i = 0; i < fx.size(); ++i) if (S_(fx.at(i).get("type")) == "ftrack" && S_(fx.at(i).get("id")) == gRack) return (int)i;
  for (size_t i = 0; i < fx.size(); ++i) if (S_(fx.at(i).get("type")) == "ftrack") return (int)i;
  return -1;
}

// one change to the selected track's first rack's settings, as one undo step
bool editRack(AppCore& app, const char* label, const std::function<bool(Value& p)>& f, bool reload = true) {
  song::Song* S = songOf(app);
  ui::ArrangeScreen* A = app.arrangement();
  if (!S) return false;
  const int t = A->selTrack;
  if (t < 0 || t >= (int)S->tracks.size()) return false;
  const bool ok = S->editTrack(t, label, [&](Value& tr) {
    Value fx = tr.get("fx");
    const int k = rackIndex(fx);
    if (k < 0) return false;
    std::vector<Value> L = listOf(fx);
    Value p = L[(size_t)k].get("p");
    if (!p.isObj()) p = fm::emptyObj();
    if (!f(p)) return false;
    L[(size_t)k] = with(L[(size_t)k], "p", p);
    tr = with(tr, "fx", fm::makeArr(std::move(L)));
    return true;
  });
  if (ok) A->edited(reload);
  return ok;
}

// change chain ci of p with f
bool chainEdit(Value& p, int ci, const std::function<void(Value& c)>& f) {
  std::vector<Value> ch = listOf(p.get("ch"));
  if (ci < 0 || ci >= (int)ch.size()) return false;
  f(ch[(size_t)ci]);
  p = with(p, "ch", fm::makeArr(std::move(ch)));
  return true;
}

Value presets(frame::Prefs& P) { return arrOf(parse(P.text("rack.presets"))); }

void fillRack(AppCore& app, Sheet* sh);
void refill(AppCore& app) { if (Sheet* s = findSheet("rack")) fillRack(app, s); }

std::string dbText(double v) { char b[32]; snprintf(b, sizeof b, "%+.1f dB", v); return b; }

void addDeviceMenu(AppCore& app, int ci) {
  AppCore* ap = &app;
  std::vector<ui::MenuItem> groups;
  for (const auto& g : dev::Catalog::get().groups(false)) {
    ui::MenuItem gi; gi.label = g.name;
    for (const dev::DeviceDef* d : g.items) {
      if (!rackDeviceOk(d->type)) continue;
      const std::string type = d->type;
      gi.kids.push_back({d->name, [ap, ci, type] {
        const dev::DeviceDef* dd = dev::Catalog::get().fx(type);
        if (!dd) return;
        Value nd = dev::newFx(*dd, "fx" + fm::edits::newId());
        editRack(*ap, "Add a device to a rack chain", [&](Value& p) {
          return chainEdit(p, ci, [&](Value& c) { std::vector<Value> fx = listOf(c.get("fx")); fx.push_back(nd); c = with(c, "fx", fm::makeArr(std::move(fx))); });
        });
        refill(*ap);
      }});
    }
    if (!gi.kids.empty()) groups.push_back(std::move(gi));
  }
  ui::openMenu(app.ui(), groups, {260, 90});
}

void mapMenu(AppCore& app, const std::string& devId, const std::string& type) {
  AppCore* ap = &app;
  const dev::DeviceDef* d = dev::Catalog::get().fx(type);
  if (!d) return;
  std::vector<ui::MenuItem> items;
  for (int m = 1; m <= 4; ++m) {
    ui::MenuItem mi; mi.label = "Macro " + std::to_string(m);
    for (const dev::ParamDef& pd : d->params) {
      const std::string k = pd.k;
      mi.kids.push_back({pd.label, [ap, devId, type, k, m] {
        editRack(*ap, "Map a knob to a rack macro", [&](Value& p) {
          std::vector<Value> mm;
          for (const Value& q : listOf(p.get("mm"))) if (!(S_(q.get("d")) == devId && S_(q.get("k")) == k)) mm.push_back(q);
          mm.push_back(rackMap(devId, type, k, m, 0, 1));
          p = with(p, "mm", fm::makeArr(std::move(mm)));
          return true;
        });
        refill(*ap);
      }});
    }
    items.push_back(std::move(mi));
  }
  ui::openMenu(app.ui(), items, {300, 110});
}

void fillRack(AppCore& app, Sheet* sh) {
  AppCore* ap = &app;
  sh->body->clearChildren();
  song::Song* S = songOf(app);
  const int t = app.arrangement()->selTrack;
  if (!S || t < 0 || t >= (int)S->tracks.size()) { sh->body->add<ui::Label>("Select a track.", 2, ui::Label::Mut); return; }
  Value fx = S->trackValue(t).get("fx");
  const int k = rackIndex(fx);
  if (k < 0) {
    sh->body->add<ui::Label>("This track has no Rack.", 2, ui::Label::Mut);
    View* r = sh->body->add<View>();
    r->row().gap(6);
    r->add<ui::Button>("Put the effects in a rack", [ap] { ap->frame().cmds.run("fx.rack"); refill(*ap); });
    return;
  }
  Value p = fx.at((size_t)k).get("p");
  const std::vector<Value> ch = listOf(p.get("ch"));
  const dev::Catalog& C = dev::Catalog::get();

  View* top = sh->body->add<View>();
  top->row().alignItems(1).gap(6);
  top->add<ui::Button>("Add chain", [ap] {
    editRack(*ap, "Add a rack chain", [&](Value& p) {
      std::vector<Value> L = listOf(p.get("ch"));
      L.push_back(rackChain("Chain " + std::to_string(L.size() + 1)));
      p = with(p, "ch", fm::makeArr(std::move(L)));
      return true;
    });
    refill(*ap);
  });
  top->add<ui::Button>("Save as preset…", [ap, p] {
    ui::askText(ap->ui(), "Rack preset name", "My rack", [ap, p](const std::string& name) {
      if (name.empty()) return;
      frame::Prefs& P = ap->frame().prefs;
      fm::ObjBuilder o;
      o.set(fm::key("id"), Value::str("rp" + fm::edits::newId()));
      o.set(fm::key("n"), Value::str(utf8::cut(name, 60)));
      o.set(fm::key("at"), Value::num((double)std::time(nullptr) * 1000.0));
      o.set(fm::key("p"), p);
      std::vector<Value> L{o.build()};
      for (const Value& x : listOf(presets(P))) if (S_(x.get("n")) != name && L.size() < 60) L.push_back(x);
      P.set("rack.presets", Json(fm::json::toText(fm::makeArr(std::move(L)))));
      ap->ui().notify("Saved the rack \u201c" + name + "\u201d", 1);
    });
  });
  top->add<View>()->grow();
  top->add<ui::Label>("Output", 1, ui::Label::Mut);
  auto* og = top->add<ui::NumberField>(p.get("out").num(), -24, 12, "dB", 1);
  og->width(70);
  og->onChange = [ap](double v) { editRack(*ap, "Rack output", [&](Value& p) { p = with(p, "out", Value::num(v)); return true; }); };

  // macros: four values and what each moves
  View* mr = sh->body->add<View>();
  mr->row().alignItems(1).gap(6);
  for (int m = 1; m <= 4; ++m) {
    const std::string mk = "m" + std::to_string(m);
    Value names = p.get("mn");
    std::string nm = m - 1 < (int)names.size() ? S_(names.at((size_t)m - 1)) : "";
    mr->add<ui::Label>(nm.empty() ? "Macro " + std::to_string(m) : nm, 1, ui::Label::Mut);
    auto* f = mr->add<ui::NumberField>(p.get(mk).num(), 0, 100, "%", 0);
    f->width(58);
    f->onChange = [ap, mk](double v) { editRack(*ap, "Rack macro", [&](Value& p) { p = with(p, mk.c_str(), Value::num(v)); return true; }); };
  }
  const std::vector<Value> mm = listOf(p.get("mm"));
  for (size_t qi = 0; qi < mm.size(); ++qi) {
    const Value q = mm[qi];
    std::string dn = S_(q.get("d")), kn = S_(q.get("k"));
    for (const Value& c : ch) for (const Value& d : listOf(c.get("fx")))
      if (S_(d.get("id")) == S_(q.get("d"))) {
        if (const dev::DeviceDef* dd = C.fx(S_(d.get("type")))) { dn = dd->name; if (const dev::ParamDef* pd = dd->param(kn)) kn = pd->label; }
      }
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(4);
    r->add<ui::Label>("Macro " + std::to_string((int)q.get("m").num()) + " \u2192 " + dn + " " + kn, 1, ui::Label::Ink)->width(260);
    r->add<View>()->grow();
    for (const char* key : {"lo", "hi"}) {
      r->add<ui::Label>(std::string(key) == "lo" ? "from" : "to", 1, ui::Label::Mut);
      auto* f = r->add<ui::NumberField>(q.get(key).num() * 100, 0, 100, "%", 0);
      f->width(56);
      std::string kk = key;
      f->onChange = [ap, qi, kk](double v) {
        editRack(*ap, "Macro range", [&](Value& p) {
          std::vector<Value> L = listOf(p.get("mm"));
          if (qi >= L.size()) return false;
          L[qi] = with(L[qi], kk.c_str(), Value::num(std::clamp(v / 100.0, 0.0, 1.0)));
          p = with(p, "mm", fm::makeArr(std::move(L)));
          return true;
        });
      };
    }
    r->add<ui::Button>("Unmap", [ap, qi] {
      editRack(*ap, "Unmap a rack macro", [&](Value& p) {
        std::vector<Value> L = listOf(p.get("mm"));
        if (qi >= L.size()) return false;
        L.erase(L.begin() + (long)qi);
        p = with(p, "mm", fm::makeArr(std::move(L)));
        return true;
      });
      refill(*ap);
    });
  }

  if (ch.empty()) sh->body->add<ui::Label>("No chains: the rack passes its input. Add a chain.", 2, ui::Label::Mut);
  bool solo = false;
  for (const Value& c : ch) if (c.get("s").boolean()) solo = true;
  for (int ci = 0; ci < (int)ch.size(); ++ci) {
    const Value c = ch[(size_t)ci];
    const bool playing = solo ? c.get("s").boolean() : !c.get("m").boolean();
    View* r = sh->body->add<View>();
    r->row().alignItems(1).gap(4);
    std::string nm = S_(c.get("n"));
    r->add<ui::Label>((nm.empty() ? "Chain " + std::to_string(ci + 1) : nm) + (playing ? "" : " (silent)"), 2, playing ? ui::Label::Ink : ui::Label::Mut)->width(150);
    r->add<View>()->grow();
    auto* g = r->add<ui::NumberField>(c.get("g").num(), -60, 12, "dB", 1);
    g->width(70);
    g->onChange = [ap, ci](double v) { editRack(*ap, "Rack chain level", [&](Value& p) { return chainEdit(p, ci, [&](Value& c) { c = with(c, "g", Value::num(v)); }); }); };
    auto* pn = r->add<ui::NumberField>(c.get("pan").num() * 100, -100, 100, "pan", 0);
    pn->width(70);
    pn->onChange = [ap, ci](double v) { editRack(*ap, "Rack chain pan", [&](Value& p) { return chainEdit(p, ci, [&](Value& c) { c = with(c, "pan", Value::num(std::clamp(v / 100.0, -1.0, 1.0))); }); }); };
    for (const char* key : {"m", "s"}) {
      const bool on = c.get(key).boolean();
      std::string kk = key;
      auto* b = r->add<ui::Button>(kk == "m" ? "Mute" : "Solo", [ap, ci, kk, on] {
        editRack(*ap, kk == "m" ? "Mute a rack chain" : "Solo a rack chain", [&](Value& p) { return chainEdit(p, ci, [&](Value& c) { c = with(c, kk.c_str(), Value::boolean(!on)); }); });
        refill(*ap);
      });
      b->toggles().setOn(on);
    }
    r->add<ui::Button>("+ Device", [ap, ci] { addDeviceMenu(*ap, ci); })->drop();
    r->add<ui::Button>("Remove", [ap, ci] {
      editRack(*ap, "Remove a rack chain", [&](Value& p) {
        std::vector<Value> L = listOf(p.get("ch"));
        if (ci >= (int)L.size()) return false;
        L.erase(L.begin() + ci);
        p = with(p, "ch", fm::makeArr(std::move(L)));
        return true;
      });
      refill(*ap);
    });
    const std::vector<Value> devs = listOf(c.get("fx"));
    for (int di = 0; di < (int)devs.size(); ++di) {
      const Value d = devs[(size_t)di];
      const std::string type = S_(d.get("type")), did = S_(d.get("id"));
      const dev::DeviceDef* dd = C.fx(type);
      const bool on = !(d.get("on").isBool() && !d.get("on").boolean());
      View* dr = sh->body->add<View>();
      dr->row().alignItems(1).gap(4);
      dr->add<View>()->width(24);
      dr->add<ui::Label>((dd ? dd->name : type) + (on ? "" : " (off)"), 1, on ? ui::Label::Ink : ui::Label::Mut)->width(170);
      dr->add<View>()->grow();
      dr->add<ui::Button>(on ? "Turn off" : "Turn on", [ap, ci, di, on] {
        editRack(*ap, "Turn a rack device on or off", [&](Value& p) {
          return chainEdit(p, ci, [&](Value& c) { std::vector<Value> fx = listOf(c.get("fx")); if (di < (int)fx.size()) fx[(size_t)di] = with(fx[(size_t)di], "on", Value::boolean(!on)); c = with(c, "fx", fm::makeArr(std::move(fx))); });
        });
        refill(*ap);
      });
      dr->add<ui::Button>("Map to macro…", [ap, did, type] { mapMenu(*ap, did, type); })->drop();
      dr->add<ui::Button>("Move out", [ap, ci, di] {
        song::Song* S = songOf(*ap);
        const int t = ap->arrangement()->selTrack;
        if (!S) return;
        S->editTrack(t, "Move a device out of the rack", [&](Value& tr) {
          std::vector<Value> L = listOf(tr.get("fx"));
          const int k = rackIndex(tr.get("fx"));
          if (k < 0) return false;
          Value p = L[(size_t)k].get("p"), out;
          if (!chainEdit(p, ci, [&](Value& c) { std::vector<Value> fx = listOf(c.get("fx")); if (di < (int)fx.size()) { out = fx[(size_t)di]; fx.erase(fx.begin() + di); } c = with(c, "fx", fm::makeArr(std::move(fx))); })) return false;
          if (out.isNull()) return false;
          L[(size_t)k] = with(L[(size_t)k], "p", p);
          L.insert(L.begin() + k + 1, out);
          tr = with(tr, "fx", fm::makeArr(std::move(L)));
          return true;
        });
        ap->arrangement()->edited(true);
        refill(*ap);
      });
      dr->add<ui::Button>("Remove", [ap, ci, di, did] {
        editRack(*ap, "Remove a rack device", [&](Value& p) {
          std::vector<Value> mm;
          for (const Value& q : listOf(p.get("mm"))) if (S_(q.get("d")) != did) mm.push_back(q);
          p = with(p, "mm", fm::makeArr(std::move(mm)));
          return chainEdit(p, ci, [&](Value& c) { std::vector<Value> fx = listOf(c.get("fx")); if (di < (int)fx.size()) fx.erase(fx.begin() + di); c = with(c, "fx", fm::makeArr(std::move(fx))); });
        });
        refill(*ap);
      });
    }
  }
  sh->note->setText("Every chain hears the track; their outputs are added. Solo plays only soloed chains.");
}

}  // namespace

bool rackAddPreset(AppCore& app, int track, const Value& preset) {
  song::Song* S = songOf(app);
  if (!S || track < 0 || track >= (int)S->tracks.size() || !preset.get("p").isObj()) return false;
  Value r = newRack("fx" + fm::edits::newId());
  Value p = r.get("p");
  Value fresh = rackFresh(preset.get("p"));
  if (const auto* o = fresh.obj())
    for (uint32_t i = 0; i < o->size(); ++i) p = fm::objWith(p, o->keyAt(i), o->valAt(i));
  r = with(r, "p", p);
  const bool ok = S->editTrack(track, "Add a saved rack", [&](Value& tr) {
    std::vector<Value> L = listOf(tr.get("fx"));
    L.push_back(r);
    tr = with(tr, "fx", fm::makeArr(std::move(L)));
    return true;
  });
  if (ok) app.arrangement()->edited(true);
  return ok;
}

bool rackWrapTrack(AppCore& app, int track, int* moved) {
  song::Song* S = songOf(app);
  if (!S || track < 0 || track >= (int)S->tracks.size()) return false;
  const bool ok = S->editTrack(track, "Put the effects in a rack", [&](Value& tr) {
    tr = with(tr, "fx", rackWrap(tr.get("fx"), "fx" + fm::edits::newId(), moved));
    return true;
  });
  if (ok) app.arrangement()->edited(true);
  return ok;
}

void installRacks(AppCore& app, Reg& C) {
  AppCore* ap = &app;
  app.frame().prefs.define("rack.presets", Json(std::string("[]")));
  C("fx.rack", "Put the selected track\u2019s effects in a rack", "Devices", "rack parallel chains wrap group effects", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    const int t = ap->arrangement()->selTrack;
    int moved = 0;
    if (!rackWrapTrack(*ap, t, &moved)) { ap->ui().notify("Pick a track first", 0); return; }
    ap->ui().notify(moved ? "The track\u2019s effects are in a rack now (Chain 1). Add a chain to run effects side by side."
                          : "Added an empty rack: add chains and devices in it.", 1);
    refill(*ap);
  });
  C("fx.rackPreset", "Add a saved rack", "Devices", "rack preset saved chains macros", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    const Value L = presets(ap->frame().prefs);
    if (!L.size()) { ap->ui().notify("No saved racks yet: open the Rack window and save one", 0); return; }
    std::vector<ui::MenuItem> items;
    for (size_t i = 0; i < L.size(); ++i) {
      Value o = L.at(i);
      const size_t n = o.get("p").get("ch").size();
      items.push_back({S_(o.get("n")) + "  (" + std::to_string(n) + (n == 1 ? " chain)" : " chains)"), [ap, o] {
        if (rackAddPreset(*ap, ap->arrangement()->selTrack, o)) { ap->ui().notify("Added the rack \u201c" + S_(o.get("n")) + "\u201d", 1); refill(*ap); }
      }});
    }
    ui::openMenu(ap->ui(), items, {240, 80});
  });
  C("fx.rackPanel", "Rack: chains, devices and macros\u2026", "Devices", "rack chains parallel macros window", [ap] {
    if (!songOf(*ap)) return needSong(*ap);
    gRack.clear();
    fillRack(*ap, openSheet(*ap, "rack", std::make_unique<Sheet>("Rack", 640)));
  });
  if (dev::DevicesDock* D = app.devicesDock())
    D->rackWindow = [ap](const std::string& track, const std::string& id) {
      if (song::Song* S = songOf(*ap)) {
        const int t = S->trackIndex(track);
        const Value fx = t < 0 ? Value() : S->trackValue(t).get("fx");
        for (size_t i = 0; i < fx.size(); ++i) if (S_(fx.at(i).get("id")) == id && S_(fx.at(i).get("type")) == "serp") { openSerpent(*ap, track, id); return; }
      }
      gRack = id;
      fillRack(*ap, openSheet(*ap, "rack", std::make_unique<Sheet>("Rack", 640)));
    };
}

}  // namespace fn::rest
