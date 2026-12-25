// Fortuan Native: controller mappings (see maps.h).
#include "ctl/maps.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>

#include "ctl/follow.h"
#include "frame/store.h"

namespace fn::ctl {

static const std::string kFill = "lm:fill";  // Live's Fill (ui::ArrangeScreen::liveMacroOf)

namespace {
const char* kTakeId[] = {"pickup", "scale", "jump"};
const char* kEncId[] = {"abs", "rel2c", "relsb", "rel64"};
template <size_t N>
int indexOf(const char* (&names)[N], const std::string& s) {
  for (size_t i = 0; i < N; ++i)
    if (s == names[i]) return (int)i;
  return 0;
}
std::string newId() {
  static uint64_t n = (uint64_t)std::chrono::system_clock::now().time_since_epoch().count();
  return "m" + std::to_string(++n);
}
frame::Json toJson(const Mapping& m) {
  frame::Json j = frame::Json::object();
  j.set("id", m.id).set("dev", m.dev).set("type", std::string(m.type == 'n' ? "note" : m.type == 'p' ? "pb" : "cc"));
  j.set("ch", m.ch).set("num", m.num).set("target", m.target).set("min", m.lo).set("max", m.hi);
  j.set("take", std::string(kTakeId[(int)m.take])).set("enc", std::string(kEncId[(int)m.enc])).set("fb", m.fb);
  if (m.sens != 1) j.set("sens", m.sens);
  if (m.find) j.set("auto", true);
  if (!m.tpl.empty()) j.set("tpl", m.tpl);
  if (!m.slot.empty()) j.set("slot", m.slot);
  return j;
}
bool flag(const frame::Json& j, const char* k, bool d) {
  const frame::Json* v = j.find(k);
  return v ? v->boolean(d) : d;
}
Mapping fromJson(const frame::Json& j, bool project) {
  Mapping m;
  m.id = j.get("id");
  if (m.id.empty()) m.id = newId();
  m.dev = j.get("dev", "*");
  const std::string t = j.get("type", "cc");  // the first native builds wrote one letter
  m.type = t == "note" || t == "n" ? 'n' : t == "pb" || t == "p" ? 'p' : 'c';
  m.ch = std::clamp((int)j.getNum("ch"), 0, 15);
  m.num = std::clamp((int)j.getNum("num"), 0, 127);
  m.target = j.get("target");
  m.lo = std::clamp(j.getNum("min", 0), 0.0, 1.0);
  m.hi = std::clamp(j.getNum("max", 1), 0.0, 1.0);
  m.take = (Take)indexOf(kTakeId, j.get("take", "jump"));
  m.enc = flag(j, "rel", false) ? Enc::Rel2c : (Enc)indexOf(kEncId, j.get("enc", "abs"));
  m.sens = std::clamp(j.getNum("sens", 1), 0.05, 16.0);
  m.fb = flag(j, "fb", true);
  m.find = flag(j, "auto", false);
  m.tpl = j.get("tpl");
  m.slot = j.get("slot");
  m.project = project;
  return m;
}
bool sameControl(const Mapping& m, const std::string& dev, char type, int ch, int num) {
  return m.type == type && m.ch == ch && m.num == num && (m.dev == "*" || m.dev == dev);
}
}  // namespace

Maps::Maps(Model& m, frame::Prefs* prefs) : fM(m), fPrefs(prefs) {
  loadGlobal();
  songChanged();
}

void Maps::loadGlobal() {
  if (!fPrefs) return;
  for (auto& j : fPrefs->get("midi.maps").a) {
    Mapping m = fromJson(j, false);
    if (!m.target.empty()) fAll.push_back(std::move(m));
  }
}

void Maps::songChanged() {
  if (fSaving) return;
  const std::string text = fM.songMaps();
  if (text == fSongText) return;
  fSongText = text;
  std::vector<Mapping> next;
  if (!text.empty()) {
    const frame::Json j = frame::Json::parse(text);
    if (const frame::Json* a = j.find("maps"))
      for (auto& x : a->a) {
        Mapping m = fromJson(x, true);
        if (!m.target.empty()) next.push_back(std::move(m));
      }
  }
  for (auto& m : fAll)
    if (!m.project) next.push_back(std::move(m));
  fAll = std::move(next);
  changed();
}

void Maps::save(bool project) {
  frame::Json a = frame::Json::array();
  for (auto& m : fAll)
    if (m.project == project) a.push(toJson(m));
  if (!project) {
    if (fPrefs) fPrefs->set("midi.maps", a);
    return;
  }
  std::string text;
  if (!a.a.empty()) {
    frame::Json o = frame::Json::object();
    o.set("v", 1).set("maps", a);
    text = o.dump();
  }
  fSaving = true;
  fM.setSongMaps(text);
  fSongText = fM.songMaps();
  fSaving = false;
}

void Maps::changed() {
  if (onChanged) onChanged();
}

const Mapping* Maps::find(const std::string& id) const {
  for (auto& m : fAll)
    if (m.id == id) return &m;
  return nullptr;
}
const Mapping* Maps::of(const std::string& target) const {
  for (auto& m : fAll)
    if (m.target == target) return &m;
  return nullptr;
}

bool Maps::edit(const std::string& id, const std::function<void(Mapping&)>& change) {
  for (auto& m : fAll) {
    if (m.id != id) continue;
    const bool was = m.project;
    change(m);
    m.lo = std::clamp(m.lo, 0.0, 1.0);
    m.hi = std::clamp(m.hi, 0.0, 1.0);
    const bool is = m.project;
    fRt.erase(id);
    fSent.erase(id);
    std::stable_partition(fAll.begin(), fAll.end(), [](const Mapping& q) { return q.project; });
    save(is);
    if (was != is) save(was);
    changed();
    return true;
  }
  return false;
}

bool Maps::remove(const std::string& id) {
  auto it = std::find_if(fAll.begin(), fAll.end(), [&](const Mapping& m) { return m.id == id; });
  if (it == fAll.end()) return false;
  const bool project = it->project;
  fAll.erase(it);
  fRt.erase(id);
  if (fRe == id) fRe.clear();
  save(project);
  changed();
  return true;
}

int Maps::replace(const std::function<bool(const Mapping&)>& out, std::vector<Mapping> in) {
  const size_t was = fAll.size();
  fAll.erase(std::remove_if(fAll.begin(), fAll.end(), [&](const Mapping& m) { return !m.project && out(m); }), fAll.end());
  const int gone = (int)(was - fAll.size());
  if (!gone && in.empty()) return 0;
  for (auto& m : in) {
    m.project = false;
    if (m.id.empty()) m.id = newId();
    fAll.push_back(std::move(m));
  }
  save(false);
  changed();
  return gone;
}

Take Maps::newTake() const {
  const std::string s = fPrefs ? fPrefs->text("midi.take") : "";
  return (Take)indexOf(kTakeId, s.empty() ? "pickup" : s);
}

int Maps::unmap(const std::string& target) {
  int n[2] = {0, 0};
  for (auto& m : fAll)
    if (m.target == target) ++n[m.project];
  if (!n[0] && !n[1]) return 0;
  fAll.erase(std::remove_if(fAll.begin(), fAll.end(), [&](const Mapping& m) { return m.target == target; }), fAll.end());
  if (n[0]) save(false);
  if (n[1]) save(true);
  changed();
  return n[0] + n[1];
}

// ---------------------------------------------------------------- learning
void Maps::learnMode(bool on) {
  if (on == fMode && !fOne) return;
  fMode = on;
  fOne = false;
  fPick.clear();
  fPickProject = -1;
  fRe.clear();
  if (on && say)
    say("MIDI learn: click a knob or fader, then move one on your controller. Shift-click: this project only. Alt-click: remove. Esc: done.");
  else if (say)
    say("MIDI learn off");
  changed();
}
void Maps::pick(const std::string& target, int project) {
  fPick = target;
  fPickProject = project;
  if (!target.empty()) last = target;
  changed();
}
void Maps::learnOne(const std::string& target) {
  fMode = !target.empty();
  fOne = fMode;
  fRe.clear();
  if (fMode && say) say("Move a knob, fader or button on your controller to link it to " + label(target) + ".");
  pick(target);
}
void Maps::relearn(const std::string& id) {
  fRe = fRe == id ? "" : id;
  if (!fRe.empty()) { fMode = fOne = false; fPick.clear(); }
  changed();
}

bool Maps::uses(const std::string& dev, char type, int ch, int num) const {
  for (auto& m : fAll)
    if (sameControl(m, dev, type, ch, num)) return true;
  return false;
}

bool Maps::input(const std::string& dev, char type, int ch, int num, int raw) {
  if (!fRe.empty()) {  // "Learn again" in the list
    if (type == 'n' && raw == 0) return true;
    const std::string id = fRe;
    fRe.clear();
    const Mapping* had = find(id);
    if (!had) return false;
    const bool proj = had->project;
    fAll.erase(std::remove_if(fAll.begin(), fAll.end(), [&](const Mapping& m) {
                 return m.id != id && m.project == proj && sameControl(m, dev, type, ch, num);
               }), fAll.end());
    edit(id, [&](Mapping& m) {
      const bool wasNote = m.type == 'n';
      m.dev = dev; m.type = type; m.ch = ch; m.num = num;
      m.enc = Enc::Abs;
      m.find = type == 'c';
      if (type == 'n') m.take = Take::Jump;
      else if (wasNote) m.take = newTake();
    });
    if (const Mapping* m = find(id); m && say) say(messageName(*m) + " on " + dev + " now moves " + label(m->target) + ".");
    return true;
  }
  if (fMode) {
    if (type != 'c' && fPick.empty()) return false;  // notes play on until a control is chosen
    if (type == 'n' && raw == 0) return true;        // a key's release
    const std::string target = fPick.empty() ? last : fPick;
    if (target.empty()) return true;
    const bool proj = fPickProject >= 0 ? fPickProject == 1 : (fPrefs && fPrefs->text("midi.keep") == "project");
    fAll.erase(std::remove_if(fAll.begin(), fAll.end(), [&](const Mapping& m) {
                 return m.project == proj && (m.target == target || sameControl(m, dev, type, ch, num));
               }), fAll.end());
    Mapping m;
    m.id = newId();
    m.dev = dev; m.type = type; m.ch = ch; m.num = num; m.target = target;
    m.take = type == 'n' ? Take::Jump : newTake();
    m.find = type == 'c';
    m.project = proj;
    fAll.insert(proj ? fAll.begin() : fAll.end(), m);
    fPick.clear();
    fPickProject = -1;
    if (fOne) fMode = fOne = false;
    save(proj);
    if (say) say("Linked " + messageName(m) + " on " + dev + " to " + label(target) + (proj ? ", in this project only." : "."));
    changed();
    return true;
  }
  bool any = false, project = false;
  for (auto& m : fAll)
    if (sameControl(m, dev, type, ch, num)) { any = true; project |= m.project; }
  if (!any) return false;
  if (type == 'n')
    for (auto& m : fAll)
      if (sameControl(m, dev, type, ch, num) && m.project == project && m.target.rfind("@pad:", 0) == 0)
        return pad && pad(dev, ch, num, std::atoi(m.target.c_str() + 5), raw);  // no drum kit there: the note plays as before
  if (type == 'n' && raw == 0) {  // a key let go: only Live's Fill is held with it
    for (auto& m : fAll) if (sameControl(m, dev, type, ch, num) && m.project == project && m.target == kFill) fM.setParam(kFill, 0);
    return true;
  }
  std::vector<std::string> ids;  // the song's own mappings win over the general ones
  for (auto& m : fAll)
    if (sameControl(m, dev, type, ch, num) && m.project == project) ids.push_back(m.id);
  for (auto& id : ids)
    for (auto& m : fAll)
      if (m.id == id) { move(m, raw); break; }
  return true;
}

// ---------------------------------------------------------------- moving
// An endless knob sends small steps (1, 2, 3 up; 127, 126 or 65, 66 down). False while it can still be either kind.
bool Maps::settle(Mapping& m, int raw, Rt& r) {
  r.seen.push_back(raw);
  auto all = [&](auto f) { return std::all_of(r.seen.begin(), r.seen.end(), f); };
  auto any = [&](auto f) { return std::any_of(r.seen.begin(), r.seen.end(), f); };
  auto up = [](int v) { return v >= 1 && v <= 6; };
  auto dn2 = [](int v) { return v >= 122; };
  auto dnS = [](int v) { return v >= 65 && v <= 70; };
  const bool c2 = all([&](int v) { return up(v) || dn2(v); }), sb = all([&](int v) { return up(v) || dnS(v); });
  if (any(up) && ((c2 && any(dn2)) || (sb && any(dnS)))) m.enc = c2 && any(dn2) ? Enc::Rel2c : Enc::RelSb;
  else if ((c2 || sb) && r.seen.size() < 16) return false;
  m.find = false;
  save(m.project);
  changed();
  return true;
}

bool takeOver(Take take, double c, double cur, double L, double H, Caught& r, double* n) {
  if (r.set >= 0 && std::fabs(cur - r.set) > .004) r.ok = false;  // moved by the mouse or a lane since: catch it again
  const double tol = std::max(.004, (H - L) / 127 * 1.01), was = r.lc;
  r.lc = c;
  *n = c;
  if (take == Take::Jump || r.ok) return true;
  const bool closeBy = std::fabs(c - cur) <= tol;
  if (take == Take::Pickup) return r.ok = closeBy || (was >= 0 && (was - cur) * (c - cur) <= 0);  // reached, or passed
  if (was < 0) return r.ok = closeBy;
  const double dl = c - was;  // scale: the control moves toward its end as the knob does, until they meet
  if (dl > 0 && H - was > 1e-6) *n = cur + dl * (H - cur) / (H - was);
  else if (dl < 0 && was - L > 1e-6) *n = cur + dl * (cur - L) / (was - L);
  else if (dl == 0) *n = cur;
  if (std::fabs(*n - c) <= tol) { r.ok = true; *n = c; }
  return true;
}

void Maps::move(Mapping& m, int raw) {
  Rt& r = fRt[m.id];
  if (m.target.rfind("@cmd:", 0) == 0) {  // a button: once per press
    const bool on = raw > 0, was = r.ok;
    r.ok = m.type == 'c' && on;
    if (on && !was && command) command(m.target.substr(5));
    return;
  }
  const std::string id = now(m);
  if (id != r.id) { r = Rt{}; r.id = id; }  // it means another knob now: catch that one first
  const CParam p = fM.param(id);
  if (!p.valid()) return;
  if (id == kFill) { fM.setParam(id, m.type == 'n' ? raw > 0 : raw >= (m.type == 'p' ? 8192 : 64)); return; }  // as long as it is down
  if (m.find && !settle(m, raw, r)) return;
  const double L = std::min(m.lo, m.hi), H = std::max(m.lo, m.hi), cur = p.norm;
  double n;
  if (m.type == 'n') {
    n = std::fabs(cur - m.hi) < .004 ? m.lo : m.hi;
  } else if (m.enc != Enc::Abs) {
    const int dl = m.enc == Enc::Rel2c ? (raw < 64 ? raw : raw - 128) : m.enc == Enc::RelSb ? (raw < 64 ? raw : -(raw - 64)) : raw - 64;
    n = std::clamp(cur + dl / 127.0 * m.sens * (H > L ? H - L : 1) * (m.hi < m.lo ? -1 : 1), L, H);
  } else {
    const double c = m.lo + (m.type == 'p' ? raw / 16383.0 : raw / 127.0) * (m.hi - m.lo);
    if (!takeOver(m.take, c, cur, L, H, r, &n)) return;
  }
  n = std::clamp(n, 0.0, 1.0);
  fM.setParam(id, n);
  r.set = n;
  fSent[m.id] = outValue(m);  // the knob that moved it knows already
}

// ---------------------------------------------------------------- feedback
std::string Maps::now(const Mapping& m) const { return Follow::follows(m.target) ? (resolve ? resolve(m.target) : "") : m.target; }

int Maps::outValue(const Mapping& m) const {
  const std::string id = now(m);
  const CParam p = id.empty() ? CParam() : fM.param(id);
  if (!p.valid()) return -1;
  const double v = m.hi == m.lo ? 0 : std::clamp((p.norm - m.lo) / (m.hi - m.lo), 0.0, 1.0);
  return m.type == 'p' ? (int)std::lround(v * 16383) : m.type == 'n' ? (std::fabs(p.norm - m.hi) < .004 ? 127 : 0) : (int)std::lround(v * 127);
}

bool Maps::wantsFeedback(const std::function<bool(const std::string&)>& surface) const {
  for (auto& m : fAll)
    if (m.fb && m.enc == Enc::Abs && surface(m.dev)) return true;
  return false;
}

std::vector<Maps::Out> Maps::feedback(const std::function<bool(const std::string&)>& surface) {
  std::vector<Out> r;
  for (auto& m : fAll) {
    if (!m.fb || m.enc != Enc::Abs || !surface(m.dev)) continue;
    const int v = outValue(m);
    auto it = fSent.find(m.id);
    if (v < 0 || (it != fSent.end() && it->second == v)) continue;
    fSent[m.id] = v;
    const uint8_t ch = (uint8_t)m.ch;
    if (m.type == 'p') r.push_back({m.dev, {(uint8_t)(0xE0 | ch), (uint8_t)(v & 127), (uint8_t)(v >> 7)}});
    else r.push_back({m.dev, {(uint8_t)((m.type == 'n' ? 0x90 : 0xB0) | ch), (uint8_t)m.num, (uint8_t)v}});
  }
  return r;
}

std::string Maps::label(const std::string& target) const {
  if (Follow::follows(target)) return Follow::label(target);
  const std::string l = fM.paramLabel(target);
  return l.empty() ? "a control that is not in this song" : l;
}

std::string Maps::messageName(const Mapping& m) {
  return (m.type == 'c' ? "CC " + std::to_string(m.num) : m.type == 'p' ? std::string("Pitch bend") : "Note " + std::to_string(m.num)) +
         " (channel " + std::to_string(m.ch + 1) + ")";
}

}  // namespace fn::ctl
