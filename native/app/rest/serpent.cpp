// Fortuan Native: the window "Inside the Serpent" (25 Dec 2026): the effects that stand in Serpent's loop (p.ch, one chain in the
// Rack's form, native/engine/core/dev_serp.h), each with its whole panel: picture, presets, every dial. One at a time is open;
// the row on top is the order the sound takes on every lap. A moved dial goes to the engine at once (song_link.cpp), so the
// loop goes on while the hand turns; a new, moved, removed or switched effect is a new scene.
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "devices/catalog.h"
#include "devices/dock.h"
#include "devices/family.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "edits.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "rest/track_sheet.h"

namespace fn::rest {
using fm::Value;

namespace {
std::vector<Value> listOf(const Value& v) { std::vector<Value> o; for (size_t i = 0; i < v.size(); ++i) o.push_back(v.at(i)); return o; }
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o.isObj() ? o : fm::emptyObj(), fm::key(k), std::move(v)); }
std::string idOf(const Value& v) { return std::string(v.get("id").str()); }
bool isOn(const Value& v) { return !(v.get("on").isBool() && !v.get("on").boolean()); }

class SerpentSheet : public TrackSheet {
 public:
  SerpentSheet(AppCore& app, const std::string& track, std::string fx) : TrackSheet(app, "Inside the Serpent", 720, track), fFx(std::move(fx)) {
    body->gap(8);
    fHost.changed = [this](const dev::DeviceState& s, const std::string& key) { changed(s, key); };
    fHost.remove = [this](const std::string& id) {
      edit("Take an effect out of Serpent", [id](std::vector<Value>& L) { std::erase_if(L, [&](const Value& v) { return idOf(v) == id; }); });
    };
    if (dev::DevicesDock* D = app.devicesDock()) fHost.noteTracks = D->noteTracks();
  }
  void start() { fill(); }
  void songChanged() override {
    const std::vector<Value> L = inside();
    if (track() < 0 || device().isNull()) { close(); return; }
    if (shape(L) != fShape) { later(); return; }
    for (const Value& v : L)
      if (fPanel && idOf(v) == fOpen) {
        dev::DeviceState s = dev::stateOf(v, false);
        if (!fPanel->state().same(s) || fPanel->state().on != s.on) fPanel->setState(s);
      }
  }

 private:
  Value device() const {
    song::Song* S = songOf(fApp);
    const int t = track();
    if (!S || t < 0) return Value();
    const Value F = S->trackValue(t).get("fx");
    for (size_t i = 0; i < F.size(); ++i) if (idOf(F.at(i)) == fFx) return F.at(i);
    return Value();
  }
  static std::vector<Value> of(const Value& p) { const Value ch = p.get("ch"); return ch.size() ? listOf(ch.at(0).get("fx")) : std::vector<Value>(); }
  static Value chain(const Value& p, std::vector<Value> L) {
    const Value ch = p.get("ch");
    const Value one = ch.size() ? ch.at(0) : rackChain("Inside");
    return fm::makeArr({with(one, "fx", fm::makeArr(std::move(L)))});
  }
  std::vector<Value> inside() const { return of(device().get("p")); }
  static std::string shape(const std::vector<Value>& L) {
    std::string s;
    for (const Value& v : L) s += idOf(v) + ":" + std::string(v.get("type").str()) + (isOn(v) ? "+" : "-");
    return s;
  }
  // a new scene, as one undo step
  void edit(const char* label, const std::function<void(std::vector<Value>&)>& f) {
    song::Song* S = ready();
    const int t = track();
    if (!S || t < 0) return;
    const bool ok = S->editTrack(t, label, [&](Value& tr) {
      std::vector<Value> F = listOf(tr.get("fx"));
      for (Value& d : F) {
        if (idOf(d) != fFx) continue;
        std::vector<Value> L = of(d.get("p"));
        f(L);
        d = with(d, "p", with(d.get("p"), "ch", chain(d.get("p"), std::move(L))));
        tr = with(tr, "fx", fm::makeArr(std::move(F)));
        return true;
      }
      return false;
    });
    if (ok) fApp.arrangement()->edited(true);
    later();
  }
  void changed(const dev::DeviceState& s, const std::string& key) {
    dev::DevicesDock* D = fApp.devicesDock();
    if (D && key != "on" && key != "preset" && (s.v.count(key) || dev::liveText(s, key) || key.rfind("band", 0) == 0)) {  // a dial: heard while it moves
      const Value now = D->fxList(fTrack, fFx, "ch");
      if (now.size()) {
        std::vector<Value> L = listOf(now.at(0).get("fx"));
        for (Value& v : L) if (idOf(v) == s.id) v = dev::fxValue(v, s);
        if (D->setFxList(fTrack, fFx, "ch", fm::makeArr({with(now.at(0), "fx", fm::makeArr(std::move(L)))}))) return;
      }
    }
    edit(key == "on" ? "An effect inside Serpent on or off" : "An effect inside Serpent", [&](std::vector<Value>& L) {
      for (Value& v : L) if (idOf(v) == s.id) v = dev::fxValue(v, s);
    });
  }
  void addMenu(SkPoint at) {
    std::vector<ui::MenuItem> groups;
    for (const auto& g : dev::Catalog::get().groups(false)) {
      ui::MenuItem gi;
      gi.label = g.name;
      for (const dev::DeviceDef* d : g.items) {
        if (d->type == "serp" || !rackDeviceOk(d->type)) continue;
        gi.kids.push_back({d->name, [this, d] {
          const std::string id = "fx" + fm::edits::newId();
          fOpen = id;
          edit("Put an effect into Serpent", [&](std::vector<Value>& L) { L.push_back(dev::newFx(*d, id)); });
        }});
      }
      if (!gi.kids.empty()) groups.push_back(std::move(gi));
    }
    ui::openMenu(fApp.ui(), groups, at);
  }
  void fill() override {
    const std::vector<Value> L = inside();
    fShape = shape(L);
    body->clearChildren();
    fPanel = nullptr;
    if (std::none_of(L.begin(), L.end(), [&](const Value& v) { return idOf(v) == fOpen; })) fOpen = L.empty() ? std::string() : idOf(L[0]);
    View* r = body->add<View>();
    r->row().wrap().alignItems(1).gap(6);
    size_t at = 0;
    for (size_t i = 0; i < L.size(); ++i) {
      const std::string id = idOf(L[i]), type(L[i].get("type").str());
      const dev::DeviceDef* d = dev::Catalog::get().fx(type);
      if (i) r->add<ui::Label>("\xE2\x80\xBA", 1, ui::Label::Mut);
      auto* b = r->add<ui::Button>((d ? d->name : type) + (isOn(L[i]) ? "" : " (off)"), [this, id] { fOpen = id; later(); });
      b->tip = "Open this effect";
      b->setOn(id == fOpen);
      if (id == fOpen) at = i;
    }
    fPlus = r->add<ui::Button>("+ Effect", [this] { const SkRect q = fPlus->winRect(); addMenu({q.left(), q.bottom() + 4}); })->drop();
    fPlus->tip = "Any effect of Fortuan: the sound goes through it again on every lap";
    r->add<View>()->grow();
    if (L.size() > 1) {
      auto move = [this](int by) {
        return [this, by] {
          edit("Move an effect inside Serpent", [&](std::vector<Value>& L) {
            for (int i = 0; i < (int)L.size(); ++i)
              if (idOf(L[(size_t)i]) == fOpen) { if (i + by >= 0 && i + by < (int)L.size()) std::swap(L[(size_t)i], L[(size_t)(i + by)]); return; }
          });
        };
      };
      auto* a = r->add<ui::Button>("Earlier", move(-1));
      a->tip = "The sound comes to the open effect earlier in the lap";
      a->setEnabled(at > 0);
      auto* z = r->add<ui::Button>("Later", move(1));
      z->tip = "The sound comes to the open effect later in the lap";
      z->setEnabled(at + 1 < L.size());
    }
    if (L.empty()) {
      body->add<ui::Label>("Nothing yet. Put any effect in: a hall makes every lap a bigger room, a chorus a choir, a crusher eats the echoes up.", 2, ui::Label::Mut)->lines(2);
      return;
    }
    if (const dev::DeviceDef* d = dev::Catalog::get().fx(std::string(L[at].get("type").str()))) fPanel = body->add<dev::DevicePanel>(*d, dev::stateOf(L[at], false), &fHost);
  }

  std::string fFx, fOpen, fShape;
  dev::DeviceHost fHost;
  dev::DevicePanel* fPanel = nullptr;
  ui::Button* fPlus = nullptr;
};
}  // namespace

void openSerpent(AppCore& app, const std::string& track, const std::string& fx) {
  showSheet(app, "serpent", std::make_unique<SerpentSheet>(app, track, fx));
}

}  // namespace fn::rest
