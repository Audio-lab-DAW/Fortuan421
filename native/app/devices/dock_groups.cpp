// Fortuan Native: devices picked in the chain, their groups, and the way into the user's library (Ilja, 24 Dec 2026).
//   Pick: a click on a device's name; Cmd / Ctrl + click = one more or less, Shift + click = up to there, a click on a group's
//   name = all of it. While the keyboard is with the devices the editing commands (Group, Copy, Delete ...) mean them.
//   A group: song/fx_groups.h. Its head in the chain: ChainHead (panel.h).
#include <algorithm>

#include "devices/dock.h"
#include "devices/plug_face.h"
#include "devices/track_pick.h"
#include "song/fx_groups.h"

namespace fn::dev {
using namespace fn::ui;

namespace {
bool in(const std::vector<std::string>& ids, const std::string& id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }
std::string idOf(const fm::Value& f) { return std::string(f.get("id").str()); }
std::vector<fm::Value> list(const fm::Value& F) {
  std::vector<fm::Value> xs;
  for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i));
  return xs;
}
std::string many(size_t n) { return std::to_string(n) + (n == 1 ? " device" : " devices"); }

// the marks of the groups that are here as a whole stay (fresh: under a new id), devices out of the middle of one lose theirs
void marks(std::vector<fm::Value>& some, const std::vector<fm::Value>& all, bool fresh, bool keepParts) {
  std::vector<std::pair<std::string, std::string>> now;
  for (fm::Value& f : some) {
    song::FxTag t = song::fxTag(f);
    if (t.id.empty()) continue;
    auto count = [&](const std::vector<fm::Value>& v) { return std::count_if(v.begin(), v.end(), [&](const fm::Value& x) { return song::fxTag(x) == t; }); };
    if (count(some) + (long)std::count_if(now.begin(), now.end(), [&](auto& p) { return p.first == t.id; }) < count(all)) {
      if (!keepParts) f = song::fxTagged(f, {});
      continue;
    }
    if (!fresh) continue;
    auto it = std::find_if(now.begin(), now.end(), [&](auto& p) { return p.first == t.id; });
    const std::string id = it != now.end() ? it->second : song::newFxGroup();
    now.push_back({t.id, id});  // (once for each: they count above)
    t.id = id;
    t.inst = false;  // the instrument stays where it is
    f = song::fxTagged(f, t);
  }
}
// a block that was put in at `at`: devices of several groups stay as they are, else they settle in
void settle(std::vector<fm::Value>& xs, size_t at, size_t n) {
  for (size_t i = at; i < at + n; ++i) if (!(song::fxTag(xs[i]) == song::fxTag(xs[at]))) return;
  song::fxSettle(xs, at, n);
}
}  // namespace

// ------------------------------------------------------------------------------------------------- picking
std::vector<std::string> DevicesDock::order() const {
  std::vector<std::string> ids;
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return ids;
  for (auto& s : shownDevices(fTracks.at((size_t)fTrack))) if (s.pad < 0) ids.push_back(s.id);
  return ids;
}

void DevicesDock::showPicks() {
  const auto all = order();
  std::vector<std::string> now;
  for (auto& id : all) if (in(fPicks, id)) now.push_back(id);
  fPicks = std::move(now);
  fChain->showPicked(fPicks);
}

void DevicesDock::pick(std::vector<std::string> ids) {
  fPicks = std::move(ids);
  if (fPicks.empty()) fPickFrom.clear();
  showPicks();
  if (!fPicks.empty() && !hasKeys()) focus();
}

void DevicesDock::pickDevice(const std::string& id, uint32_t mods) {
  const auto all = order();
  auto at = [&](const std::string& s) { return std::find(all.begin(), all.end(), s) - all.begin(); };
  if ((mods & kShift) && in(all, fPickFrom) && in(all, id)) {
    const auto a = std::min(at(id), at(fPickFrom)), b = std::max(at(id), at(fPickFrom));
    pick({all.begin() + a, all.begin() + b + 1});
    return;
  }
  auto ids = fPicks;
  if (mods & kPrimary) {
    if (in(ids, id)) ids.erase(std::find(ids.begin(), ids.end(), id));
    else ids.push_back(id);
  } else ids = {id};
  fPickFrom = in(ids, id) || ids.empty() ? id : ids.back();  // (one that was dropped is no place to start from)
  pick(std::move(ids));
}

bool DevicesDock::hasKeys() const {
  if (!window()) return false;
  for (const View* v = window()->focused(); v; v = v->parent()) {
    if (v == fBrowser || v == fDrawerBox || v == fMods) return false;
    if (v == this) return true;
  }
  return false;
}

bool DevicesDock::key(const KeyEvent& e) {
  if (!e.down || fPicks.empty() || !hasKeys()) return false;
  if (e.key == Key::Escape && window()->focused() == this) { pick({}); return true; }
  return areaKey && areaKey(e);  // (only a command that takesCommand() knows)
}

bool DevicesDock::takesCommand(const std::string& id) const {
  if (fPicks.empty() || !hasKeys()) return false;
  if (id == "edit.paste") return !devicesClip().empty();
  for (const char* k : {"track.group", "track.ungroup", "edit.copy", "edit.cut", "edit.delete", "clip.duplicate", "edit.rename", "edit.deactivate", "edit.selectAll"})
    if (id == k) return true;
  return false;
}

bool DevicesDock::runCommand(const std::string& id) {
  if (!takesCommand(id)) return false;
  const auto ids = fPicks;
  if (id == "track.group") groupPicked();
  else if (id == "track.ungroup") ungroupPicked();
  else if (id == "edit.copy") copyDevices(ids);
  else if (id == "edit.cut") { copyDevices(ids); deleteDevices(ids); }
  else if (id == "edit.paste") pasteDevices(ids.back());
  else if (id == "edit.delete") deleteDevices(ids);
  else if (id == "clip.duplicate") duplicateDevices(ids);
  else if (id == "edit.deactivate") switchDevices(ids);
  else if (id == "edit.selectAll") pick(order());
  else if (id == "edit.rename") {
    for (auto& g : fGroups) if (std::any_of(g.ids.begin(), g.ids.end(), [&](auto& k) { return in(ids, k); })) { renameGroup(g.id); return true; }
    window()->notify("Only a group has a name to change. Group the devices first.");
  }
  return true;
}

// ------------------------------------------------------------------------------------------------- groups
bool DevicesDock::folded(const std::string& g) const { return viewValue && viewValue("devGroups").get(g).boolean(); }

std::vector<ChainGroup> DevicesDock::groupsNow() const {
  std::vector<ChainGroup> out;
  if (fTrack < 0 || (size_t)fTrack >= fTracks.size()) return out;
  const fm::Value t = fTracks.at((size_t)fTrack);
  const std::vector<fm::Value> xs = list(t.get("fx"));
  if (std::none_of(xs.begin(), xs.end(), [](const fm::Value& f) { return !song::fxTag(f).id.empty(); })) return out;
  const auto all = shownDevices(t);
  std::vector<song::FxTag> tags(all.size());
  for (size_t i = 0; i < all.size(); ++i)
    if (!all[i].inst) for (auto& f : xs) if (idOf(f) == all[i].id) tags[i] = song::fxTag(f);
  for (size_t i = 0; i < all.size(); ++i) {  // the instrument: with the device beside it that says so
    if (!all[i].inst) continue;
    size_t n = i;
    while (n < all.size() && all[n].inst) ++n;  // (a drum pad's kick beside its kit)
    const song::FxTag a = i ? tags[i - 1] : song::FxTag(), b = n < all.size() ? tags[n] : song::FxTag();
    const song::FxTag g = b.inst || (!b.id.empty() && a == b) ? b : a.inst ? a : song::FxTag();
    for (; i < n; ++i) tags[i] = g;
    --i;
  }
  for (size_t i = 0; i < all.size(); ++i) {
    if (tags[i].id.empty()) continue;
    if (!i || !(tags[i - 1] == tags[i])) {
      ChainGroup g;
      g.id = tags[i].id;
      g.name = tags[i].name.empty() ? "Group" : tags[i].name;
      for (auto& k : out) if (k.id == g.id) g.id += "+";  // a second piece of it (moved apart in the Mixer) works on its own
      g.note = true;
      g.folded = folded(g.id);
      out.push_back(std::move(g));
    }
    ChainGroup& g = out.back();
    const DeviceDef* d = defOf(all[i]);
    if (all[i].inst) g.inst = true;
    g.note = g.note && !all[i].inst && d && d->midi;
    if (all[i].pad >= 0) { g.ids.push_back(all[i].id); continue; }
    g.ids.push_back(all[i].id);
    std::string name = d ? d->name : all[i].type;
    if (all[i].type == "vst3") if (auto it = all[i].s.find("name"); it != all[i].s.end()) name = it->second;
    g.names.push_back(name);
  }
  for (auto& g : out) g.on = song::fxAnyOn(xs, g.ids);
  return out;
}

const ChainGroup* DevicesDock::groupOf(const std::string& id) const {
  for (auto& g : fGroups) if (g.id == id) return &g;
  return nullptr;
}

void DevicesDock::foldGroup(const std::string& g) {
  if (!viewValue || !setViewValue) return;
  const fm::Value v = viewValue("devGroups");
  setViewValue("devGroups", fm::objWith(v.isObj() ? v : fm::emptyObj(), fm::key(g), fm::Value::boolean(!folded(g))));
  if (shape() != fShape) later();
}

bool DevicesDock::groupPicked() {
  if (fTrack < 0 || fPicks.empty()) return false;
  for (auto& g : fGroups)
    if (g.ids.size() == fPicks.size() && std::all_of(g.ids.begin(), g.ids.end(), [&](auto& k) { return in(fPicks, k); })) {
      window()->notify("These devices are a group already.");
      return false;
    }
  const auto all = order();
  bool inst = in(fPicks, "inst"), notes = false, others = false;
  size_t n = 0;
  for (auto& f : list(trackValue().get("fx")))
    if (in(fPicks, idOf(f))) { ++n; (song::fxIsNote(f) ? notes : others) = true; }
  if (!n) {
    window()->notify("A group needs at least one effect. Shift + click one to pick it with the instrument.");
    return false;
  }
  inst = inst || (notes && others && in(all, "inst"));  // what stands on both sides of the instrument holds it too
  int most = 0;
  for (auto& g : fGroups) if (g.name.rfind("Group ", 0) == 0) most = std::max(most, std::atoi(g.name.c_str() + 6));
  const song::FxTag tag{song::newFxGroup(), "Group " + std::to_string(most + 1), inst};
  const auto picks = fPicks;
  editFx([&](std::vector<fm::Value>& xs) {
    std::vector<fm::Value> mine, rest;
    size_t at = xs.size();
    for (size_t i = 0; i < xs.size(); ++i) {
      if (!in(picks, idOf(xs[i]))) { rest.push_back(xs[i]); continue; }
      if (mine.empty()) at = rest.size();
      mine.push_back(song::fxTagged(xs[i], tag));
    }
    if (!inst) rest.insert(rest.begin() + (std::ptrdiff_t)at, mine.begin(), mine.end());  // they come together where the first one stands
    else {  // on both sides of the instrument, next to it: the note effects last of theirs, the others first of theirs
      std::vector<fm::Value> o;
      for (auto& f : rest) if (song::fxIsNote(f)) o.push_back(f);
      for (bool note : {true, false}) for (auto& f : mine) if (song::fxIsNote(f) == note) o.push_back(f);
      for (auto& f : rest) if (!song::fxIsNote(f)) o.push_back(f);
      rest = std::move(o);
    }
    xs = std::move(rest);
  }, "Group devices");
  if (inst && !in(fPicks, "inst")) fPicks.push_back("inst");
  return true;
}

void DevicesDock::ungroup(const std::string& id) {
  const ChainGroup* g = groupOf(id);
  if (!g) return;
  editFx([ids = g->ids](std::vector<fm::Value>& xs) { for (auto& f : xs) if (in(ids, idOf(f))) f = song::fxTagged(f, {}); }, "Ungroup devices");
}

bool DevicesDock::ungroupPicked() {
  std::vector<std::string> ids;
  for (auto& g : fGroups) if (std::any_of(g.ids.begin(), g.ids.end(), [&](auto& k) { return in(fPicks, k); })) ids.insert(ids.end(), g.ids.begin(), g.ids.end());
  if (ids.empty()) { window()->notify("These devices are in no group."); return false; }
  editFx([&](std::vector<fm::Value>& xs) { for (auto& f : xs) if (in(ids, idOf(f))) f = song::fxTagged(f, {}); }, "Ungroup devices");
  return true;
}

void DevicesDock::renameGroup(const std::string& id) {
  const ChainGroup* g = groupOf(id);
  if (!g || !askName) return;
  askName("Name of the group", g->name, [this, ids = g->ids, tid = trackId()](const std::string& typed) {
    const std::string name = OwnPresets::clean(typed);
    const int t = trackIndex(tid);
    if (name.empty() || t < 0) return;
    Scope at(this, t);
    editFx([&](std::vector<fm::Value>& xs) {
      for (auto& f : xs) if (in(ids, idOf(f))) if (song::FxTag k = song::fxTag(f); !k.id.empty()) { k.name = name; f = song::fxTagged(f, k); }
    }, "Rename the group");
  });
}

// ------------------------------------------------------------------------------------------------- what the commands do
void DevicesDock::switchDevices(const std::vector<std::string>& ids, int on) {
  const std::vector<fm::Value> now = list(trackValue().get("fx"));
  const bool to = on < 0 ? !song::fxAnyOn(now, ids) : on > 0;
  editFx([&](std::vector<fm::Value>& xs) { song::fxSwitch(xs, ids, to); }, to ? "Devices on" : "Devices off");
}

void DevicesDock::copyDevices(const std::vector<std::string>& ids) {
  flush();
  const std::vector<fm::Value> all = list(trackValue().get("fx"));
  std::vector<fm::Value> xs;
  for (auto& id : ids) for (auto& f : all) if (idOf(f) == id) xs.push_back(f);
  if (xs.empty()) { window()->notify("An instrument is not copied by itself. Save it in your library, or duplicate the track."); return; }
  marks(xs, all, false, false);
  for (auto& f : xs) f = cloneFx(f);
  const size_t n = xs.size();
  setDevicesClip(std::move(xs));
  window()->notify((n == 1 ? fxTitle(deviceClip()) : many(n)) + " copied. Paste them on any track's devices.");
}

void DevicesDock::pasteDevices(const std::string& after) {
  std::vector<fm::Value> in_ = devicesClip();
  if (in_.empty()) return;
  marks(in_, in_, true, false);
  for (auto& f : in_) f = cloneFx(f);
  std::vector<std::string> ids;
  for (auto& f : in_) ids.push_back(idOf(f));
  editFx([&](std::vector<fm::Value>& xs) {
    size_t at = after == "inst" ? 0 : xs.size();
    for (size_t i = 0; i < xs.size(); ++i) if (idOf(xs[i]) == after) at = i + 1;
    xs.insert(xs.begin() + (std::ptrdiff_t)at, in_.begin(), in_.end());
    settle(xs, at, in_.size());
  }, "Paste devices");
  pick(ids);
}

void DevicesDock::duplicateDevices(const std::vector<std::string>& ids) {
  std::vector<std::string> made;
  editFx([&](std::vector<fm::Value>& xs) {
    std::vector<fm::Value> more;
    size_t at = 0;
    for (size_t i = 0; i < xs.size(); ++i) if (in(ids, idOf(xs[i]))) { more.push_back(xs[i]); at = i + 1; }
    if (more.empty()) return;
    marks(more, xs, true, true);
    for (auto& f : more) { f = cloneFx(f); made.push_back(idOf(f)); }
    xs.insert(xs.begin() + (std::ptrdiff_t)at, more.begin(), more.end());
    settle(xs, at, more.size());
  }, "Duplicate devices");
  if (made.empty()) window()->notify("An instrument stands once on a track. Duplicate the track to have it twice.");
  else pick(made);
}

void DevicesDock::deleteDevices(const std::vector<std::string>& ids) {
  if (ids.size() == 1 && ids[0] == "inst") { window()->notify("A track keeps its instrument. Use Change on it to try another one."); return; }
  editFx([&](std::vector<fm::Value>& xs) { xs.erase(std::remove_if(xs.begin(), xs.end(), [&](const fm::Value& f) { return in(ids, idOf(f)); }), xs.end()); }, "Delete devices");
  pick({});
}

// ------------------------------------------------------------------------------------------------- folding
// ids empty: every device of the row. at: the one that was clicked, it stays in view
void DevicesDock::foldDevices(const std::vector<std::string>& ids, bool fold, const std::string& at) {
  if (!at.empty()) fChain->follow(at);
  for (DevicePanel* p : fChain->panels()) if (ids.empty() || in(ids, p->state().id)) p->setFolded(fold);
}

bool DevicesDock::anyOpen(const std::vector<std::string>& ids) const {
  const auto ps = fChain->panels();
  return std::any_of(ps.begin(), ps.end(), [&](DevicePanel* p) { return (ids.empty() || in(ids, p->state().id)) && !p->folded(); });
}

void DevicesDock::foldPicked() {
  const auto ids = fPicks;
  if (!ids.empty()) foldDevices(ids, anyOpen(ids), ids[0]);
  else if (window()) window()->notify("Click a device's name first");
}

void DevicesDock::foldAll() { foldDevices({}, anyOpen({})); }

// Fold or Unfold for these, then both for the whole row, where they would change something
void DevicesDock::foldItems(std::vector<ui::MenuItem>& v, const std::vector<std::string>& ids) {
  const auto ps = fChain->panels();
  const size_t n = ps.size(), folded = (size_t)std::count_if(ps.begin(), ps.end(), [](DevicePanel* p) { return p->folded(); });
  const bool some = std::any_of(ps.begin(), ps.end(), [&](DevicePanel* p) { return in(ids, p->state().id); });
  if (!n || (!some && n < 2)) return;
  v.push_back({"-"});
  if (some) {
    const bool open = anyOpen(ids);
    v.push_back({open ? "Fold" : "Unfold", [this, ids, open] { foldDevices(ids, open, ids[0]); }, "=view.foldDevice"});
  }
  if (n < 2) return;
  if (folded < n) v.push_back({"Fold all", [this] { foldDevices({}, true); }, folded ? "" : "=view.foldDevices"});
  if (folded) v.push_back({"Unfold all", [this] { foldDevices({}, false); }, folded == n ? "=view.foldDevices" : ""});
}

// ------------------------------------------------------------------------------------------------- menus
std::vector<ui::MenuItem> DevicesDock::pickedMenu() {
  std::vector<ui::MenuItem> v;
  const auto ids = fPicks;
  ui::MenuItem head{many(ids.size())};
  head.head = true;
  v.push_back(std::move(head));
  v.push_back({"Group", [this] { groupPicked(); }, "=track.group"});
  bool some = false;
  for (auto& g : fGroups) for (auto& k : g.ids) some = some || in(ids, k);
  if (some) v.push_back({"Ungroup", [this] { ungroupPicked(); }, "=track.ungroup"});
  if (saveChain) v.push_back({"Save in your library\xE2\x80\xA6", [this, ids] { keepInLibrary(ids); }});
  foldItems(v, ids);
  v.push_back({"-"});
  const bool on = song::fxAnyOn(list(trackValue().get("fx")), ids);
  v.push_back({on ? "Turn off" : "Turn on", [this, ids, on] { switchDevices(ids, !on); }, "=edit.deactivate"});
  v.push_back({"Copy", [this, ids] { copyDevices(ids); }, "=edit.copy"});
  v.push_back({"Duplicate", [this, ids] { duplicateDevices(ids); }, "=clip.duplicate"});
  v.push_back({"-"});
  ui::MenuItem del{"Delete", [this, ids] { deleteDevices(ids); }, "=edit.delete"};
  del.danger = true;
  v.push_back(std::move(del));
  return v;
}

std::vector<ui::MenuItem> DevicesDock::groupMenu(const std::string& id) {
  std::vector<ui::MenuItem> v;
  const ChainGroup* g = groupOf(id);
  if (!g) return v;
  const auto ids = g->ids;
  pick(ids);
  ui::MenuItem head{g->name + " \xC2\xB7 " + many(ids.size())};
  head.head = true;
  v.push_back(std::move(head));
  if (saveChain) v.push_back({"Save in your library\xE2\x80\xA6", [this, id] { fHost.saveGroup(id); }});
  v.push_back({"Rename\xE2\x80\xA6", [this, id] { renameGroup(id); }, "=edit.rename"});
  v.push_back({g->folded ? "Show its devices" : "Fold", [this, id] { foldGroup(id); }});
  v.push_back({"Ungroup", [this, id] { ungroup(id); }, "=track.ungroup"});
  v.push_back({"-"});
  v.push_back({g->on ? "Turn off" : "Turn on", [this, ids, on = g->on] { switchDevices(ids, !on); }, "=edit.deactivate"});
  v.push_back({"Copy", [this, ids] { copyDevices(ids); }, "=edit.copy"});
  ui::MenuItem paste{"Paste after this", [this, ids] { pasteDevices(ids.back()); }, "=edit.paste"};
  paste.disabled = devicesClip().empty();
  v.push_back(std::move(paste));
  v.push_back({"Duplicate", [this, ids] { duplicateDevices(ids); }, "=clip.duplicate"});
  v.push_back({"-"});
  ui::MenuItem del{"Delete the group and its devices", [this, ids] { deleteDevices(ids); }, "=edit.delete"};
  del.danger = true;
  v.push_back(std::move(del));
  return v;
}

// the menu of one effect: what a group needs, before its Delete
std::vector<ui::MenuItem> DevicesDock::withGroup(std::vector<ui::MenuItem> v, const std::string& id) {
  if (v.empty()) return v;
  std::vector<ui::MenuItem> more;
  const ChainGroup* g = nullptr;
  for (auto& k : fGroups) if (in(k.ids, id)) g = &k;
  if (!g) more.push_back({"Group", [this, id] { pick({id}); groupPicked(); }, "=track.group"});
  else {
    more.push_back({"Take out of " + g->name, [this, id] {
      editFx([&](std::vector<fm::Value>& xs) {  // behind the others: it can't stay between them
        int at = -1, last = -1;
        for (size_t i = 0; i < xs.size(); ++i) if (idOf(xs[i]) == id) at = (int)i;
        if (at < 0) return;
        const song::FxTag t = song::fxTag(xs[(size_t)at]);
        for (size_t i = 0; i < xs.size(); ++i) if ((int)i != at && song::fxTag(xs[i]) == t && song::fxIsNote(xs[i]) == song::fxIsNote(xs[(size_t)at])) last = (int)i;
        fm::Value f = song::fxTagged(xs[(size_t)at], {});
        bool before = false;
        for (int i = 0; i < at; ++i) before = before || song::fxTag(xs[(size_t)i]) == t;
        xs[(size_t)at] = f;
        if (!before && !t.inst) return;  // the first one: it already stands in front of them
        if (last > at) { xs.erase(xs.begin() + at); xs.insert(xs.begin() + last, f); }
      }, "Take out of the group");
    }});
    more.push_back({"Ungroup", [this, k = g->id] { ungroup(k); }, "=track.ungroup"});
  }
  if (saveChain) more.push_back({"Save in your library\xE2\x80\xA6", [this, id] { keepInLibrary({id}); }});
  size_t at = v.size();
  while (at > 0 && v[at - 1].label != "-") --at;
  if (at) --at;
  more.insert(more.begin(), ui::MenuItem{"-"});
  v.insert(v.begin() + (std::ptrdiff_t)at, std::make_move_iterator(more.begin()), std::make_move_iterator(more.end()));
  return v;
}

// ------------------------------------------------------------------------------------------------- in the hand
bool DevicesDock::overLibrary(SkPoint win) {
  if (fLibAt.contains(win.x(), win.y())) return true;
  return browserOpen() && !fChosen && !fChg.on && fBrowser->winRect().contains(win.x(), win.y());
}

// one device with nothing around it is a preset of that device; a plug-in and several devices are a chain
void DevicesDock::keepInLibrary(const std::vector<std::string>& ids) {
  if (ids.empty()) return;
  flush();
  if (ids.size() == 1)
    if (DevicePanel* p = panelOf(ids[0]); p && !p->def().plug()) { p->askSave(); return; }
  if (!saveChain) return;
  std::string name;
  for (auto& g : fGroups) if (g.ids == ids) name = g.name;
  for (auto& s : shownDevices(trackValue())) {
    if (!name.empty() || s.id != ids[0]) continue;
    const DeviceDef* d = defOf(s);
    name = d ? d->name : "My chain";
    if (ids.size() > 1) name += " chain";
  }
  saveChain(cur(), ids, name);
}

void DevicesDock::dragSome(const std::vector<std::string>& ids, const std::string& what, int phase, SkPoint win, bool copy) {
  if (phase == 3 || cur() < 0 || !window()) { dragEnd(); return; }
  const int from = cur(), master = (int)fTracks.size() - 1;
  const std::vector<fm::Value> all = list(trackValue().get("fx"));
  std::vector<fm::Value> mine;
  for (auto& f : all) if (in(ids, idOf(f))) mine.push_back(f);
  const bool inst = in(ids, "inst") && trackValue().get("inst").isObj();
  if (mine.empty() && !inst) { dragEnd(); return; }
  const bool note = !mine.empty() && std::all_of(mine.begin(), mine.end(), [](const fm::Value& f) { return song::fxIsNote(f); });
  const DeviceDef* d = mine.empty() ? Catalog::get().inst(deviceType(trackValue().get("inst"))) : Catalog::get().fx(std::string(mine[0].get("type").str()));
  const std::string name = !what.empty() ? what : mine.empty() ? (d ? d->name : "The instrument") : fxTitle(mine[0]);
  const SkColor col = ids.size() == 1 && d ? d->color : 0xff4cc9f0;  // colour: as a device without one of its own is drawn while dragged
  // the place that keeps it: over the devices for as long as something is in the hand
  if (saveChain) {
    const SkRect b = fBar->winRect();
    const float k = winScale(), w = std::min(250 * k, b.width() - 150 * k);
    fLibAt = w > 120 * k ? SkRect::MakeXYWH(std::max(b.left() + 130 * k, b.centerX() - w / 2), b.top(), w, 24 * k) : SkRect::MakeEmpty();
    fLibOn = true;
  }
  const bool lib = saveChain && overLibrary(win);
  if (lib && phase == 2) {
    dragEnd();
    keepInLibrary(ids);
    return;
  }
  int to = -2;
  SkRect mark = SkRect::MakeEmpty();
  std::string before, text = name;
  int g = -1;
  if (lib) {
    fChain->edge(0);
    if (!fLibAt.contains(win.x(), win.y())) mark = fBrowser->winRect();
    text = "Save " + name + " in your library";
  } else if (overRow(win)) {  // along the chain of the track on show
    const auto& S = fChain->spots();
    if (inst && fTrack == from) { landing(win, false); text = mine.empty() ? name + " keeps its place" : name + ": its instrument keeps its place"; }
    else g = inst ? (int)S.size() : landing(win, note);
    if (g >= 0 && fTrack == from && !copy) {  // where they stand already
      int a = -1, b = -1, n = 0;
      for (size_t i = 0; i < S.size(); ++i) if (in(ids, S[i].id)) { if (a < 0) a = (int)i; b = (int)i; ++n; }
      if (a >= 0 && b - a + 1 == n && g >= a && g <= b + 1) g = -1;
    }
    if (g >= 0) { to = fTrack; before = inst ? "" : fChain->gap(g)->before(); }
  } else {
    fChain->edge(0);
    if (trackAt) to = trackAt(win, mark);
    if (to == -1) to = master;
    if (to == from && !copy) { to = -2; mark = SkRect::MakeEmpty(); }
    if (inst && to == master) { to = -2; mark = SkRect::MakeEmpty(); text = "The Master takes effects only"; }
  }
  if (phase == 2) {
    dragEnd();
    if (to < 0) return;
    flush();
    if (inst) {
      const fm::Value v = trackValue().get("inst");
      if (songPlug(v).isObj()) { window()->notify("A plug-in instrument goes to another track by way of your library.", 2); return; }
      std::vector<fm::Value> xs = list(fTracks.at((size_t)to).get("fx")), more;
      for (auto& f : xs) if (song::FxTag t = song::fxTag(f); t.inst) { t.inst = false; f = song::fxTagged(f, t); }
      const std::string id = song::newFxGroup();
      for (auto& f : mine) {
        song::FxTag t = song::fxTag(f);
        t.id = t.inst ? id : "";
        more.push_back(song::fxTagged(cloneFx(f), t));
      }
      xs.insert(xs.begin(), more.begin(), more.end());
      if (writeDevices) writeDevices(to, v, fm::makeArr(std::move(xs)), "Copy devices");
      if (onMoved) onMoved(to, true);
      return;
    }
    moveSome(from, ids, to, before, note, copy);
    return;
  }
  fChain->slot(inst ? -1 : g, col);
  if (to >= 0) text = std::string(copy || inst ? "Copy " : "Move ") + name + (to == from ? "" : " to " + std::string(fTracks.at((size_t)to).get("name").str()));
  dragMark(win, mark, false, col, text);
  fDrag->zone(fLibOn ? fLibAt : SkRect::MakeEmpty(), lib, "Drop here: save in your library");
  fDragOn = [this, ids, what, win, copy] { dragSome(ids, what, 1, win, copy); };
}

void DevicesDock::moveSome(int from, const std::vector<std::string>& ids, int to, const std::string& before, bool note, bool copy) {
  std::vector<fm::Value> src = list(fTracks.at((size_t)from).get("fx")), rest, mine;
  for (auto& f : src) (in(ids, idOf(f)) ? mine : rest).push_back(f);
  if (mine.empty()) return;
  if (copy) {
    marks(mine, src, true, false);
    for (auto& f : mine) f = cloneFx(f);
  } else if (from != to) marks(mine, src, false, false);
  for (auto& f : mine) if (song::FxTag t = song::fxTag(f); t.inst && from != to) { t.inst = false; f = song::fxTagged(f, t); }
  std::vector<fm::Value> dst = from == to ? (copy ? src : rest) : list(fTracks.at((size_t)to).get("fx"));
  // "" = the end of its part of the chain. `before` may be one of those that move: then the next one that stays
  std::string at = before;
  if (!at.empty() && from == to && !copy) {
    bool past = false;
    std::string next;
    for (auto& f : src) {
      past = past || idOf(f) == before;
      if (past && next.empty() && !in(ids, idOf(f)) && song::fxIsNote(f) == note) next = idOf(f);
    }
    at = next;
  }
  size_t i = at.empty() && note ? 0 : dst.size();
  for (size_t k = 0; k < dst.size(); ++k) if (at.empty() ? note && song::fxIsNote(dst[k]) : idOf(dst[k]) == at) i = k + at.empty();
  std::vector<std::string> now;
  for (auto& f : mine) now.push_back(idOf(f));
  dst.insert(dst.begin() + (std::ptrdiff_t)i, mine.begin(), mine.end());
  settle(dst, i, mine.size());
  const char* label = copy ? "Copy devices" : "Move devices";
  std::vector<std::pair<int, fm::Value>> out;
  if (from != to && !copy) out.push_back({from, fm::makeArr(std::move(rest))});
  out.push_back({to, fm::makeArr(std::move(dst))});
  if (writeEffects) writeFx(std::move(out), label);
  else for (auto& [t, v] : out) { Scope s(this, t); put("fx", v, true); }
  if (to != from) { if (onMoved) onMoved(to, copy); }
  else pick(now);
}

// ------------------------------------------------------------------------------------------------- out of the library
void DevicesDock::dragChain(const ChainInfo& k, int phase, SkPoint win) {
  if (phase == 3 || fTrack < 0 || !window()) { dragEnd(); return; }
  const bool row = overRow(win);
  int to = -1, g = -1;
  SkRect mark = SkRect::MakeEmpty();
  std::string text = k.name;
  if (row) {
    if (k.inst) {
      fChain->edge(0);
      if (!onMaster()) to = fTrack;
      for (auto& s : fChain->spots()) if (s.inst && mark.isEmpty() && to >= 0) mark = s.v->winRect();
      if (!mark.intersect(fChain->winRect())) mark = SkRect::MakeEmpty();
      text = to < 0 ? "The Master takes effects only" : (mark.isEmpty() ? "Use " : "Change to ") + k.name;
    } else {
      g = landing(win, k.note);
      if (g < 0) {  // where it can't stand (an effect before the instrument): the closest place that takes it
        const int n = (int)fChain->spots().size(), want = fChain->gapAt(win.x());
        for (int d = 1; d <= n && g < 0; ++d) for (int i : {want + d, want - d}) if (g < 0 && i >= 0 && i <= n && fChain->takes(i, k.note)) g = i;
      }
      if (g >= 0) { to = fTrack; text = "Add " + k.name; }
    }
  } else {
    fChain->edge(0);
    const int t = trackAt ? trackAt(win, mark) : -2;
    if (t > -2 && !(t == -1 && k.inst)) to = t == -1 ? (int)fTracks.size() - 1 : t;
    else mark = SkRect::MakeEmpty();
    if (to >= 0) text = "Add " + k.name + " to " + std::string(fTracks.at((size_t)to).get("name").str());
  }
  if (phase == 2) {
    const std::string before = g >= 0 ? fChain->gap(g)->before() : "";
    dragEnd();
    if (to < 0 || !addChain) return;
    flush();
    addChain(to, k.path, before);
    return;
  }
  fChain->slot(g, 0xff4cc9f0);  // colour: as in dragSome
  dragMark(win, mark, false, 0xff4cc9f0, text);  // colour: as in dragSome
  fDragOn = [this, k, win] { dragChain(k, 1, win); };
}

}  // namespace fn::dev
