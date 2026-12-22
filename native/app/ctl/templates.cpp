// Fortuan Native: controller templates (see templates.h). Message numbers: the makers' factory settings, as in the old app.
#include "ctl/templates.h"
#include "core/safe_text.h"

#include <algorithm>
#include <chrono>
#include <regex>

#include "frame/store.h"

namespace fn::ctl {

namespace {
using Slot = Template::Slot;
using Slots = std::vector<Slot>;
int keyOf(char type, int ch, int num) { return (type == 'n' ? 1 : type == 'p' ? 2 : 0) << 16 | ch << 8 | num; }
Slots row(const char* label, const char* target, int count, const std::vector<int>& nums = {}) {
  Slots r;
  for (int i = 0; i < count; ++i) r.push_back({std::string(label) + " " + std::to_string(i + 1), target + std::to_string(i), 'c', 0, i < (int)nums.size() ? nums[i] : -1});
  return r;
}
Slots knobs(const std::vector<int>& nums = {}) { return row("Knob", "@dev:", 8, nums); }
Slots faders(int count, const std::vector<int>& nums = {}) { return row("Fader", "@vol:", count, nums); }
Slots pads(int count, int first = -1) {
  Slots r;
  for (int i = 0; i < count; ++i) r.push_back({"Pad " + std::to_string(i + 1), "@pad:" + std::to_string(i), 'n', 9, first < 0 ? -1 : first + i});
  return r;
}
Slots buttons(std::initializer_list<std::pair<const char*, const char*>> list) {
  Slots r;
  for (auto& [label, cmd] : list) r.push_back({std::string(label) + " button", std::string("@cmd:") + cmd});
  return r;
}
Slots transport() { return buttons({{"Play", "play"}, {"Stop", "stop"}, {"Record", "rec"}, {"Loop", "loop"}}); }
Slots navigation() {
  return buttons({{"Previous device", "devPrev"}, {"Next device", "devNext"}, {"Faders back 8 tracks", "tbPrev"}, {"Faders on 8 tracks", "tbNext"}});
}
Slots master() { return {{"Master fader", "@ms"}}; }
Slots join(std::initializer_list<Slots> parts) {
  Slots r;
  for (auto& p : parts) r.insert(r.end(), p.begin(), p.end());
  return r;
}
std::vector<Template> builtIn() {
  auto t = [](const char* id, const char* name, const char* info, Slots s) {
    Template x;
    x.id = id; x.name = name; x.info = info; x.slots = std::move(s);
    return x;
  };
  return {
      t("mpkmini", "Akai MPK mini", "Factory program: the 8 knobs (CC 70 to 77) move the selected device, the pads (channel 10, banks A and B from note 36) play the drum kit.",
        join({knobs({70, 71, 72, 73, 74, 75, 76, 77}), pads(16, 36)})),
      t("minilab3", "Arturia MiniLab 3", "Factory settings: the 8 knobs move the selected device, the 4 faders the levels of 4 tracks, the pads (channel 10 from note 36) play the drum kit.",
        join({knobs({74, 71, 76, 77, 93, 18, 19, 16}), faders(4, {82, 83, 85, 17}), pads(8, 36)})),
      t("launchkey", "Novation Launchkey", "MIDI port, factory settings: the 8 knobs (CC 21 to 28) move the selected device, the pads in drum mode (channel 10 from note 36) play the drum kit. Faders and buttons: set up by moving.",
        join({knobs({21, 22, 23, 24, 25, 26, 27, 28}), pads(16, 36), faders(8), master(), transport(), navigation()})),
      t("minilab2", "Arturia MiniLab mkII", "Set up by moving: 8 knobs for the selected device, 8 pads for the drum kit.", join({knobs(), pads(8)})),
      t("keylab", "Arturia KeyLab", "Set up by moving: knobs for the selected device, faders for 8 track levels and the master, transport and navigation buttons. Play, Stop and Record that send transport messages (MMC) work without it.",
        join({knobs(), faders(8), master(), pads(8), transport(), navigation()})),
      t("kontrol", "Komplete Kontrol (MIDI mode)", "In MIDI mode. Set up by moving: the 8 knobs for the selected device, transport and navigation buttons.",
        join({knobs(), transport(), navigation()})),
      t("g88", "Any controller: 8 knobs and 8 faders", "Set up by moving: 8 knobs for the selected device, 8 faders for track levels, a master fader, transport and navigation buttons. Skip what your controller does not have.",
        join({knobs(), faders(8), master(), transport(), navigation()})),
      t("gpad", "Any pad controller: 16 pads and 8 knobs", "Pads on channel 10 from note 36 (the usual drum notes) play the drum kit; the knobs: set up by moving.",
        join({pads(16, 36), knobs()})),
  };
}
}  // namespace

bool Template::ready() const {
  return std::any_of(slots.begin(), slots.end(), [](const Template::Slot& s) { return s.num >= 0; });
}

Templates::Templates(Maps& maps, frame::Prefs* prefs) : fMaps(maps), fPrefs(prefs), fAll(builtIn()) {
  if (!fPrefs) return;
  for (auto& j : fPrefs->get("midi.templates").a) {
    Template t;
    t.user = true;
    t.id = j.get("id");
    t.name = j.get("name");
    t.from = j.get("from");
    if (const frame::Json* s = j.find("slots"))
      for (auto& x : s->a) {
        const std::string type = x.get("type", "c");
        t.slots.push_back({x.get("l"), x.get("target"), type.empty() ? 'c' : type[0], (int)x.getNum("ch"), (int)x.getNum("num", -1),
                           (Enc)std::clamp((int)x.getNum("enc"), 0, 3)});
      }
    t.info = "Your template, " + std::to_string(t.slots.size()) + " controls" + (t.from.empty() ? "" : ", made on " + t.from) + ".";
    if (!t.id.empty() && !t.slots.empty()) fAll.push_back(std::move(t));
  }
}

void Templates::store() {
  if (!fPrefs) return;
  frame::Json a = frame::Json::array();
  for (auto& t : fAll) {
    if (!t.user) continue;
    frame::Json slots = frame::Json::array();
    for (auto& s : t.slots) {
      frame::Json j = frame::Json::object();
      j.set("l", s.label).set("target", s.target).set("type", std::string(1, s.type)).set("ch", s.ch).set("num", s.num).set("enc", (int)s.enc);
      slots.push(j);
    }
    frame::Json j = frame::Json::object();
    j.set("id", t.id).set("name", t.name).set("from", t.from).set("slots", slots);
    a.push(j);
  }
  fPrefs->set("midi.templates", a);
}

const Template* Templates::find(const std::string& id) const {
  for (auto& t : fAll)
    if (t.id == id) return &t;
  return nullptr;
}

const Template* Templates::match(const std::string& device) const {
  static const std::pair<const char*, std::regex> kNames[] = {
      {"mpkmini", std::regex("mpk\\s*mini", std::regex::icase)},
      {"minilab3", std::regex("minilab\\s*3", std::regex::icase)},
      {"launchkey", std::regex("launchkey", std::regex::icase)},
      {"minilab2", std::regex("minilab\\s*mk\\s*ii", std::regex::icase)},
      {"keylab", std::regex("keylab", std::regex::icase)},
      {"kontrol", std::regex("komplete\\s*kontrol|kontrol\\s*[ams]\\d", std::regex::icase)}};
  static const std::regex kDaw("daw|incontrol", std::regex::icase);  // the Launchkey's second port
  for (auto& [id, re] : kNames)
    if (std::regex_search(device, re) && !(std::string(id) == "launchkey" && std::regex_search(device, kDaw))) return find(id);
  return nullptr;
}

std::string Templates::inUse(const std::string& device) const {
  for (auto& m : fMaps.all())
    if (m.dev == device && !m.tpl.empty()) return m.tpl;
  return {};
}

int Templates::apply(const std::string& device, const Template& t) {
  std::set<int> used;
  for (auto& m : fMaps.all())
    if ((m.dev == device && m.tpl.empty()) || m.dev == "*") used.insert(keyOf(m.type, m.ch, m.num));
  std::vector<Mapping> add;
  for (auto& s : t.slots) {
    if (s.num < 0 || !used.insert(keyOf(s.type, s.ch, s.num)).second) continue;
    Mapping m;
    m.dev = device; m.type = s.type; m.ch = s.ch; m.num = s.num; m.target = s.target;
    m.tpl = t.id; m.slot = s.label;
    m.enc = s.enc;
    m.fb = false;
    const bool knob = s.type == 'c' && s.target.rfind("@cmd:", 0) != 0;
    m.take = knob ? fMaps.newTake() : Take::Jump;
    m.find = knob && s.enc == Enc::Abs;
    add.push_back(std::move(m));
  }
  const int n = (int)add.size();
  fMaps.replace([&](const Mapping& m) { return m.dev == device && !m.tpl.empty(); }, std::move(add));
  return n;
}

int Templates::remove(const std::string& device) {
  return fMaps.replace([&](const Mapping& m) { return m.dev == device && !m.tpl.empty(); }, {});
}

bool Templates::save(const std::string& device, const std::string& name) {
  Template t;
  for (auto& m : fMaps.all())
    if (m.dev == device) t.slots.push_back({m.slot.empty() ? fMaps.label(m.target) : m.slot, m.target, m.type, m.ch, m.num, m.enc});
  if (t.slots.empty()) {
    if (say) say("This device has no links to save yet.");
    return false;
  }
  t.user = true;
  t.id = "u" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
  t.name = name.empty() ? "My " + device : utf8::cut(name, 60);
  t.from = device;
  t.info = "Your template, " + std::to_string(t.slots.size()) + " controls, made on " + device + ".";
  if (say) say("Saved as your template \"" + t.name + "\".");
  fAll.push_back(std::move(t));
  store();
  changed();
  return true;
}

void Templates::erase(const std::string& id) {
  fAll.erase(std::remove_if(fAll.begin(), fAll.end(), [&](const Template& t) { return t.user && t.id == id; }), fAll.end());
  store();
  changed();
}

void Templates::greet(const std::string& device) {
  const Template* t = match(device);
  if (!t || !fPrefs) return;
  frame::Json seen = fPrefs->get("midi.templatesSeen");
  if (seen.find(device)) return;
  if (seen.type != frame::Json::Obj) seen = frame::Json::object();
  seen.set(device, true);
  fPrefs->set("midi.templatesSeen", seen);
  if (!t->ready()) return;
  for (auto& m : fMaps.all())
    if (m.dev == device) return;
  const bool drums = std::any_of(t->slots.begin(), t->slots.end(), [](const Template::Slot& s) { return s.type == 'n'; });
  if (apply(device, *t) && say)
    say(device + ": its knobs now move the selected device" + (drums ? " and its pads play the drum kit" : "") + " (" + t->name + " template). Change it in Controllers.");
}

// ---------------------------------------------------------------- set up by moving
void Templates::guide(const std::string& device, const std::string& id) {
  const Template* t = find(id);
  if (!t) return;
  if (fMaps.learnOn()) fMaps.learnMode(false);
  if (!fMaps.relearning().empty()) fMaps.relearn("");
  fDev = device;
  fId = id;
  fSteps = t->slots;
  for (auto& s : fSteps) s.num = -1;
  fStep = 0;
  fGot.clear();
  changed();
}

void Templates::skip() {
  if (!guiding()) return;
  if (++fStep >= fSteps.size()) finish(true);
  else changed();
}

void Templates::finish(bool keep) {
  if (!guiding()) return;
  Template t;
  t.id = fId;
  t.slots = std::move(fSteps);
  fSteps.clear();
  if (keep) {
    const int n = t.ready() ? apply(fDev, t) : 0;
    if (say)
      say(n ? fDev + " is set up: " + std::to_string(n) + " controls now work in Fortuan. Save it as your template to use it again." : "Nothing was set up.");
  }
  changed();
}

bool Templates::input(const std::string& device, char type, int ch, int num, int raw) {
  if (!guiding() || device != fDev) return false;
  if (type == 'p' || (type == 'n' && raw == 0)) return true;
  Template::Slot& s = fSteps[fStep];
  const bool button = s.target.rfind("@cmd:", 0) == 0, pad = s.target.rfind("@pad:", 0) == 0;
  if ((pad && type != 'n') || (!button && !pad && type != 'c')) return true;
  if (!fGot.insert(keyOf(type, ch, num)).second) return true;  // one that is set already: keep going
  s.type = type; s.ch = ch; s.num = num;
  skip();
  return true;
}

}  // namespace fn::ctl
