#include "devices/melt_places.h"

#include <algorithm>
#include <cmath>

#include "devices/family.h"
#include "devices/grid_patch.h"
#include "devices/main_dials.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "core/ui/theme.h"
#include "core/ui/win_tab.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkRRect.h"

namespace fn::dev {
using fm::Value;

namespace melts {
namespace {
const char* const kNest[2] = {"a", "b"};
const char* const kMap[2] = {"am", "bm"};
const char* const kFirst[2] = {"saw", "plant"};   // what stands in an empty place (engine: instruments/etrum.cpp)

Value held(const DeviceState& s, int i) {
  auto it = s.nest.find(kNest[i & 1]);
  return it != s.nest.end() && it->second.isObj() ? it->second : Value();
}
// "a1" to "b2" as place and number; false: another setting
bool main(const std::string& key, int& place, int& n) {
  if (key.size() != 2 || (key[0] != 'a' && key[0] != 'b') || (key[1] != '1' && key[1] != '2')) return false;
  place = key[0] - 'a';
  n = key[1] - '1';
  return true;
}
const ParamDef* turned(const DeviceDef* d, int n) { return d ? d->param(n ? mainDials(*d).b : mainDials(*d).a) : nullptr; }
std::string mainKey(int place, int n) { return std::string(1, (char)('a' + place)) + (n ? "2" : "1"); }
}  // namespace

bool holds(const DeviceDef& d) { return d.inst && d.offered && !d.plug() && d.type != "etrum" && d.type != "vst3" && d.type != "snps" && d.type != "vxsyn"; }

const DeviceDef* def(const DeviceState& s, int i) {
  const Value v = held(s, i);
  const DeviceDef* d = v.isObj() ? Catalog::get().inst(std::string(v.get("preset").str())) : nullptr;
  return d ? d : Catalog::get().inst(kFirst[i & 1]);
}

DeviceState state(const DeviceState& s, int i) {
  const DeviceDef* d = def(s, i);
  if (!d) return {};
  const Value v = held(s, i);
  DeviceState in = stateOf(v.isObj() ? v : newInst(*d), true);
  in.id = std::string("place:") + kNest[i & 1];
  for (int n = 0; n < 2; ++n)
    if (const ParamDef* q = turned(d, n)) if (auto it = s.v.find(mainKey(i & 1, n)); it != s.v.end() && v.isObj()) {
      const double now = in.get(*d, q->k), to = q->fromNorm(it->second / 100);
      if (std::fabs(to - now) > 1e-7 * (std::fabs(now) + 1e-6)) { in.v[q->k] = to; in.preset.clear(); }
    }
  return in;
}

void put(DeviceState& s, int i, const DeviceState& in) {
  i &= 1;
  const DeviceDef* d = Catalog::get().inst(in.type);
  if (!d) return;
  Value v = instValue(held(s, i).get("preset").str() == in.type ? held(s, i) : Value(), in);
  if (in.preset.empty()) v = fm::objWithout(fm::objWithout(v, fm::key("ipk")), fm::key("kp"));  // its own settings now
  s.nest[kNest[i]] = v;
  std::vector<Value> m;
  for (int n = 0; n < 2; ++n) {
    const ParamDef* q = turned(d, n);
    fm::ObjBuilder o;
    o.set(fm::key("k"), Value::str(q ? q->k : ""));
    o.set(fm::key("lo"), Value::num(q ? q->lo : 0));
    o.set(fm::key("hi"), Value::num(q ? q->hi : 1));
    o.set(fm::key("log"), Value::num(q && q->log && q->lo > 0 && q->hi > 0 ? 1 : 0));
    m.push_back(o.build());
    s.v[mainKey(i, n)] = q ? q->toNorm(in.get(*d, q->k)) * 100 : 50;
  }
  s.nest[kMap[i]] = fm::makeArr(std::move(m));
}

void swap(DeviceState& s) {
  const DeviceState a = state(s, 0), b = state(s, 1);
  put(s, 0, b);
  put(s, 1, a);
  for (const char* k : {"lev", "pan", "oct"}) std::swap(s.v[std::string("a") + k], s.v[std::string("b") + k]);
}

std::string presetName(const DeviceState& s, int i) {
  const DeviceDef* d = def(s, i);
  if (!d) return "";
  const std::string id = state(s, i).preset;
  for (auto& p : d->presets) if (p.id == id) return p.name;
  return "";
}

std::string dialName(const DeviceState& s, const std::string& key) {
  int i, n;
  if (!main(key, i, n)) return "";
  const ParamDef* q = turned(def(s, i), n);
  return q ? q->label : "";
}

std::string dialValue(const DeviceState& s, const std::string& key) {
  int i, n;
  if (!main(key, i, n)) return "";
  const ParamDef* q = turned(def(s, i), n);
  auto it = s.v.find(key);
  return q ? q->format(q->fromNorm((it == s.v.end() ? 50 : it->second) / 100)) : "";
}

bool liveNumber(const DeviceState& s, const std::string& key, std::string& name, double& v) {
  if (!s.inst || s.type != "etrum" || key.size() < 3 || key[1] != ':' || (key[0] != 'a' && key[0] != 'b')) return false;
  const int i = key[0] - 'a';
  const std::string k = key.substr(2), at = std::string(1, key[0]) + ".";
  if (!held(s, i).isObj()) return false;
  const DeviceState in = state(s, i);
  if ((in.type == "grid" && in.nest.count("g") && grid::liveNumber(in.nest.at("g"), k, name, v))) { name = at + name; return true; }
  const DeviceDef* d = def(s, i);
  if (in.type == "drums" || in.type == "vxkit" || !d || !d->param(k)) return false;  // a kit's dials belong to a pad
  auto it = in.v.find(k);
  if (it == in.v.end()) return false;
  name = at + k;
  v = it->second;
  return true;
}

std::vector<ui::MenuItem> instruments(const DeviceState& s, int i, std::function<void(DeviceState)> pick) {
  std::vector<ui::MenuItem> items;
  const DeviceDef* now = def(s, i);
  for (auto& g : Catalog::get().groups(true)) {
    ui::MenuItem m{g.name};
    for (const DeviceDef* d : g.items) {
      if (!holds(*d)) continue;
      ui::MenuItem k{d->name, [d, pick] { pick(stateOf(newInst(*d), true)); }};
      k.check = true;
      k.checked = d == now;
      k.tip = d->desc;
      m.kids.push_back(std::move(k));
    }
    if (!m.kids.empty()) items.push_back(std::move(m));
  }
  return items;
}

std::vector<ui::MenuItem> presets(const DeviceState& s, int i, std::function<void(DeviceState)> pick) {
  std::vector<ui::MenuItem> items;
  const DeviceDef* d = def(s, i);
  if (!d) return items;
  const DeviceState now = state(s, i);
  for (auto& p : d->presets) {
    if (p.twin >= 0) continue;
    auto go = [d, now, pick, q = &p] { DeviceState t = now; t.apply(*d, *q); pick(std::move(t)); };
    ui::MenuItem k{p.name, go};
    k.preview = go;
    k.check = true;
    k.checked = p.id == now.preset;
    if (p.folder.empty()) { items.push_back(std::move(k)); continue; }
    auto g = std::find_if(items.begin(), items.end(), [&](const ui::MenuItem& m) { return m.label == p.folder && !m.kids.empty(); });
    if (g == items.end()) { items.push_back({p.folder}); g = items.end() - 1; }
    g->kids.push_back(std::move(k));
  }
  return items;
}
}  // namespace melts

// ------------------------------------------------------------------------------------------------- PlaceWindow
PlaceWindow::PlaceWindow(int place, std::function<DeviceState()> get, std::function<void(const DeviceState&, const std::string&)> edit, const DeviceHost& from)
    : fPlace(place), fGet(std::move(get)), fEdit(std::move(edit)), fHost(std::make_unique<DeviceHost>()) {
  winId = place ? "Electrum B" : "Electrum A";
  setGlass("device");
  outset = 10;
  padding(5).gap(5);
  // what an instrument needs from the app without a track of its own: no lanes, no modulators, no moving about
  fHost->placed = true;
  fHost->hear = from.hear;
  fHost->samples = from.samples;
  fHost->loadSample = from.loadSample;
  fHost->loadPicture = from.loadPicture;
  fHost->tables = from.tables;
  fHost->models = from.models;
  fHost->seconds = from.seconds;
  fHost->trackLook = from.trackLook;
  fHost->noteTracks = from.noteTracks;
  fHost->trackNotes = from.trackNotes;
  fHost->changed = [this](const DeviceState& s, const std::string& k) { fEdit(s, k); };
  fHost->panelOf = [this](const std::string& id) { return fPanel && fPanel->state().id == id ? fPanel : nullptr; };
  View* head = add<View>();
  head->row().alignItems(1).gap(6).height(22).padding(0, 5);
  head->add<View>()->grow(1);
  fTab = ui::addWinTab(this, head, "", [this] { close(); });
  fBox = add<View>();
  build(melts::state(fGet(), fPlace));
}

PlaceWindow::~PlaceWindow() { if (onGone) onGone(); }

void PlaceWindow::build(const DeviceState& in) {
  const DeviceDef* d = Catalog::get().inst(in.type);
  fPanel = nullptr;
  fBox->clearChildren();
  if (d) fPanel = fBox->add<DevicePanel>(*d, in, fHost.get());
  setTrack(fTrack);
  relayout();
}

void PlaceWindow::setTrack(const std::string& name) {
  fTrack = name;
  fTab->setName(std::string(fPlace ? "B" : "A") + (fPanel ? " \xC2\xB7 " + fPanel->def().name : "") + (name.empty() ? "" : " \xC2\xB7 " + name));
}

void PlaceWindow::refresh() {
  const DeviceState all = fGet();
  if (all.type != "etrum") { close(); return; }
  DeviceState in = melts::state(all, fPlace);
  if (!fPanel || fPanel->def().type != in.type) { build(in); return; }
  if (!in.same(fPanel->state())) fPanel->setState(in);
}

void PlaceWindow::close() {
  if (!window()) return;
  invalidate();
  window()->closeLayer(this);
  if (auto f = std::move(onGone)) { onGone = nullptr; f(); }
}

void PlaceWindow::heard(const std::vector<NoteIn>& in, float level, bool stopped) {
  if (fPanel && fPanel->wantsNotes()) fPanel->heard(in, level, stopped, nullptr);
}

bool PlaceWindow::key(const KeyEvent& e) {
  if (e.key != Key::Escape) return false;
  close();
  return true;
}

void PlaceWindow::paint(SkCanvas* c, const ui::Ctx& x) {
  const SkRect b = bounds();
  const float rad = ui::winCorner(12);
  SkPaint p;
  p.setAntiAlias(true);
  if (!x.th.flat) {
    p.setColor(SkColorSetARGB(80, 0, 0, 0));
    c->drawRRect(SkRRect::MakeRectXY(b.makeOffset(0, 3).makeOutset(2, 2), 13, 13), p);
  }
  p.setColor(ui::winBody(0xff1b1d24));
  c->drawRRect(SkRRect::MakeRectXY(b, rad, rad), p);
  p.setStyle(SkPaint::kStroke_Style);
  p.setStrokeWidth(1);
  p.setColor(ui::winEdge(SkColorSetA(SK_ColorWHITE, 41)));
  c->drawRRect(SkRRect::MakeRectXY(b.makeInset(.5f, .5f), rad, rad), p);
}

}  // namespace fn::dev
