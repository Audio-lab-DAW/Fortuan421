// Fortuan Native: macros (devices/macros.h) and the knobs they move, both ways. Everything goes through turnKnob, so a macro is
// heard at once, writes automation in Touch and Latch like a hand would, and one drag is one undo step.
//  - turnMacro: a macro moves its knobs.
//  - macroTouched: a linked knob was moved by hand anywhere: its macro follows, and the macro's other knobs with it.
//  - learning: the next knob moved is linked to the macro whose link button is on. It has to travel a little, a nudge does not
//    count; moving another one links that one instead, Shift adds it.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "devices/macros.h"

namespace fn::ui {
using fm::Value;

namespace {
Value with(const Value& o, const char* k, Value v) { return fm::objWith(o, fm::key(k), std::move(v)); }
double num(const Value& o, const char* k, double d) { const Value v = o.get(k); return v.isNum() ? v.num() : d; }
bool flag(const Value& o, const char* k) { const Value v = o.get(k); return v.isBool() ? v.boolean() : v.isNum() && v.num() != 0; }
}  // namespace

bool ArrangeScreen::macroLinked(const std::string& pid) const {
  if (!fSong) return false;
  if (!fLearn.item.empty()) return true;
  const Value T = fSong->shown().get("tracks");
  for (size_t t = 0; t < T.size(); ++t) {
    const Value L = T.at(t).get("macro").get("items");
    for (size_t i = 0; i < L.size(); ++i) {
      const Value R = L.at(i).get("routes");
      for (size_t r = 0; r < R.size(); ++r) if (R.at(r).get("pid").str() == pid) return true;
    }
  }
  return false;
}

void ArrangeScreen::setMacro(int track, Value macro, bool live) {
  if (!fSong || !fSong->setTrackDevices(track, "macro", std::move(macro), live) || live) return;
  edited(false);
}

void ArrangeScreen::turnMacro(int track, const std::string& item, double v, double v2, int phase) {
  if (!fSong || track < 0 || track >= (int)fSong->tracks.size()) return;
  const Value M = fSong->value().get("tracks").at((size_t)track).get("macro");
  const Value it = dev::macroItem(M, item);
  if (!it.isObj()) return;
  const Value R = it.get("routes");
  fMacroBusy = true;
  if (phase == 1) {
    fSong->setTrackDevices(track, "macro", dev::macroWith(M, item, [&](const Value& o) { return with(with(o, "v", Value::num(v)), "v2", Value::num(v2)); }), true);
    for (size_t i = 0; i < R.size(); ++i) turnKnob(std::string(R.at(i).get("pid").str()), dev::macroRouteAt(R.at(i), v, v2));
  } else {
    for (size_t i = 0; i < R.size(); ++i) holdKnob(std::string(R.at(i).get("pid").str()), phase == 0);
  }
  fMacroBusy = false;
  if (phase == 2 && fTurns.empty()) { fSong->endGesture(); edited(false); }
}

void ArrangeScreen::learnMacro(int track, const std::string& item) {
  const bool off = item.empty() || !fSong || track < 0 || track >= (int)fSong->tracks.size() || (fLearn.item == item && fLearn.tid == fSong->tracks[(size_t)track].id);
  std::string was = fLearn.item;
  std::string tid = fLearn.tid;
  fLearn = {};
  if (!off) { fLearn.tid = fSong->tracks[(size_t)track].id; fLearn.item = item; }
  if (onMacroLearn) onMacroLearn(fLearn.item);
  if (!window() || !fSong) return;
  const int ti = off ? fSong->trackIndex(tid) : track;
  if (ti < 0) return;
  const std::string name(dev::macroItem(fSong->value().get("tracks").at((size_t)ti).get("macro"), off ? was : item).get("name").str());
  if (name.empty()) return;
  window()->notify(off ? "Stopped linking to " + name + "."
                       : "Linking to " + name + ": move any knob or fader, on any track, in the Mixer or on an effect. Click the link button again when done.");
}

void ArrangeScreen::macroLearnTouch(const song::Knob& k, double n, int phase) {
  if (!fLearn.base.count(k.pid)) fLearn.base[k.pid] = phase == 0 ? n : k.base();
  if (phase != 1 && phase != 3) return;
  const bool add = window() && (window()->mods() & kShift);
  if (fLearn.pid == k.pid || std::fabs(n - fLearn.base[k.pid]) < (add ? .01 : .07)) return;  // (Shift also makes a dial turn finely)
  const int ti = fSong->trackIndex(fLearn.tid);
  const Value M = ti < 0 ? Value() : fSong->value().get("tracks").at((size_t)ti).get("macro");
  const Value it = dev::macroItem(M, fLearn.item);
  if (!it.isObj()) { fLearn = {}; if (onMacroLearn) onMacroLearn(""); return; }
  std::vector<Value> xs;
  const Value R = it.get("routes");
  Value route;
  for (size_t i = 0; i < R.size(); ++i) {
    const std::string p(R.at(i).get("pid").str());
    if (!add && fLearn.made && p == fLearn.pid) continue;  // the link goes over to this knob
    if (p == k.pid) route = R.at(i);
    xs.push_back(R.at(i));
  }
  fLearn.made = !route.isObj();
  if (fLearn.made) {
    route = with(with(with(with(with(fm::emptyObj(), "pid", Value::str(k.pid)), "a", Value::num(0)), "b", Value::num(1)), "inv", Value::boolean(false)), "ax", Value::str("x"));
    xs.push_back(route);
  }
  fLearn.pid = k.pid;
  // the macro goes to where the knob is
  fSong->setTrackDevices(ti, "macro", dev::macroWith(M, fLearn.item, [&](const Value& o) { return with(o, "routes", fm::makeArr(std::move(xs))); }), true);
  if (window())
    window()->notify(std::string(it.get("name").str()) + " is linked to " + k.name() + ". " +
                     (add ? "Added as one more. Click the link button to finish." : "Move another control to link that one instead (hold Shift to add it), or click the link button to finish."), 1);
}

void ArrangeScreen::macroTouched(const song::Knob& k, double n, int phase) {
  if (fMacroBusy) return;
  if (!fLearn.item.empty()) macroLearnTouch(k, n, phase);
  if (phase == 2) {
    std::vector<std::string> held;
    held.swap(fMacroHeld);
    fMacroBusy = true;
    for (auto& p : held) holdKnob(p, false);
    fMacroBusy = false;
    return;
  }
  if (phase != 1 && phase != 3) return;
  const Value T = fSong->shown().get("tracks");
  for (size_t t = 0; t < T.size(); ++t) {
    const Value M = T.at(t).get("macro"), L = M.get("items");
    for (size_t i = 0; i < L.size(); ++i) {
      const Value it = L.at(i), R = it.get("routes");
      for (size_t r = 0; r < R.size(); ++r) {
        if (R.at(r).get("pid").str() != k.pid) continue;
        const double a = num(R.at(r), "a", 0), b = num(R.at(r), "b", 1);
        if (std::fabs(a - b) < 1e-6) break;
        double f = std::clamp((n - a) / (b - a), 0.0, 1.0);
        if (flag(R.at(r), "inv")) f = 1 - f;
        const bool y = R.at(r).get("ax").str() == "y" && it.get("kind").str() == "xy";
        double v = num(it, "v", 0), v2 = num(it, "v2", .5);
        if (std::fabs((y ? v2 : v) - f) < 1e-4) break;
        (y ? v2 : v) = f;
        // (read again: an earlier macro of the same track may just have been written)
        const Value now = fSong->value().get("tracks").at(t).get("macro");
        fSong->setTrackDevices((int)t, "macro", dev::macroWith(now, std::string(it.get("id").str()), [&](const Value& o) { return with(with(o, "v", Value::num(v)), "v2", Value::num(v2)); }), true);
        fMacroBusy = true;
        for (size_t q = 0; q < R.size(); ++q) {
          const std::string p(R.at(q).get("pid").str());
          if (q == r || p == k.pid) continue;
          if (phase == 1 && !fHands.count(p)) { holdKnob(p, true); fMacroHeld.push_back(p); }
          turnKnob(p, dev::macroRouteAt(R.at(q), v, v2));
        }
        fMacroBusy = false;
        break;
      }
    }
  }
}

}  // namespace fn::ui
