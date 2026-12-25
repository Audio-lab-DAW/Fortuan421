// Fortuan Native: the macro devices in the app (decks/decks.h). Nothing asks around: the system says what is plugged in, a device says
// when it is pressed, and its screens are sent only what changed.
#include "decks/decks.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <sstream>

#include "core/ui/view.h"
#include "decks/draw.h"

namespace fn::decks {
namespace {
double steady() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }

const std::vector<std::vector<const char*>>& themes() {
  static const std::vector<std::vector<const char*>> v = {
      {"cmd:transport.play", "cmd:transport.record", "cmd:edit.undo", "cmd:transport.loop", "cmd:transport.metronome", "cmd:edit.redo", "cmd:transport.home", "cmd:transport.tapTempo", "cmd:transport.barBack"},
      {"tool:pointer", "tool:scissors", "tool:pencil", "tool:eraser", "tool:marquee", "tool:glue", "tool:mute", "tool:fade", "tool:listen"},
      {"cmd:clip.duplicate", "cmd:view.mixer", "cmd:view.noteEditor", "cmd:clip.split", "cmd:view.zoomAll", "cmd:edit.delete", "cmd:edit.copy", "cmd:edit.paste", "cmd:edit.cut"},
      {"cmd:track.mute", "cmd:track.solo", "cmd:rec.arm", "cmd:view.devices", "cmd:view.browser", "cmd:view.automation", "cmd:view.follow", "cmd:project.save", "cmd:view.fullScreen"}};
  return v;
}
}  // namespace

double (*Decks::clock)() = steady;

Decks*& decksOf() {
  static Decks* d = nullptr;
  return d;
}

// ============================================================================================ what is on the keys
Layout starter(const Model& m) {
  Layout l;
  std::vector<int> keys, plain, dials, rings;
  bool turnsPages = false;  // it has something of its own for that
  for (int i = 0; i < (int)m.controls.size(); ++i) {
    const Control& c = m.controls[(size_t)i];
    if (c.part == Part::Key) keys.push_back(i);
    if (c.part == Part::Button) plain.push_back(i);
    if (c.part == Part::Dial) dials.push_back(i);
    if (c.part == Part::Ring) rings.push_back(i);
  }
  auto put = [&](int page, int control, const std::string& id, bool press = false) { if (!id.empty()) l.on[{page, control, press}] = id; };

  // buttons without a screen do the same on every page
  std::vector<std::string> fixed;
  if (m.id == "sd-neo" || m.id == "mx-keypad") fixed = {"page:-", "page:+"}, turnsPages = true;
  else if (m.talk == Talk::Loupedeck && plain.size() >= 8) {
    fixed = {"page:1", "page:2", "page:3", "cmd:edit.undo", "cmd:edit.redo", "cmd:track.mute", "cmd:track.solo", "cmd:project.save",
             "cmd:transport.home", "cmd:edit.undo", "cmd:view.noteEditor", "cmd:transport.play", "cmd:project.save", "cmd:view.mixer", "tool:pointer", "tool:pencil", "cmd:view.browser", "tool:scissors", "tool:eraser", "tool:marquee"};
    turnsPages = true;
  } else if (keys.empty() && plain.size() == 3) fixed = {"cmd:transport.home", "cmd:transport.play", "cmd:transport.record"};  // pedals
  else if (!keys.empty()) fixed = {"cmd:transport.loop", "cmd:transport.metronome", "page:+", "cmd:edit.redo"}, turnsPages = plain.size() >= 3;
  else for (size_t k = 0; k < 9; ++k) for (auto& t : themes()) fixed.push_back(t[k]);  // the most used first

  // the rows of keys, each with one kind of thing
  int cols = 0;
  for (int k : keys) cols += std::fabs(m.controls[(size_t)k].r.top() - m.controls[(size_t)keys[0]].r.top()) < 2;
  const int rows = cols ? (int)keys.size() / cols : 0;
  if (rows) {
    const int more = std::max(0, (int)themes().size() - rows);
    l.pages = 2 + (more ? 1 : 0);
    auto row = [&](int page, int r, const std::vector<const char*>& t) { for (int c = 0; c < cols && c < (int)t.size(); ++c) put(page, keys[(size_t)(r * cols + c)], t[(size_t)c]); };
    for (int r = 0; r < std::min(rows, (int)themes().size()); ++r) row(0, r, themes()[(size_t)r]);
    static const char* tracks[] = {"track:select:", "track:mute:", "track:solo:", "track:arm:"};
    for (int r = 0; r < std::min(rows, 4); ++r) for (int c = 0; c < cols; ++c) put(1, keys[(size_t)(r * cols + c)], (rows == 2 ? tracks[r + 1] : tracks[r]) + std::to_string(c + 1));
    for (int r = 0; r < std::min(rows, more); ++r) row(2, r, themes()[(size_t)(rows + r)]);
    if (!turnsPages) for (int p = 0; p < l.pages; ++p) l.on[{p, keys.back(), false}] = "page:+";
  } else if (dials.size() > 1) l.pages = 2;

  for (int p = 0; p < l.pages; ++p) {
    for (size_t i = 0; i < plain.size() && i < fixed.size(); ++i) put(p, plain[i], fixed[i]);
    for (int r : rings) put(p, r, "turn:position");
    if (dials.size() == 1) {
      put(p, dials[0], rings.empty() ? "turn:vol" : "turn:position");
      if (m.controls[(size_t)dials[0]].presses) put(p, dials[0], "cmd:transport.play", true);
      continue;
    }
    static const std::vector<const char*> sets[3] = {{"turn:position", "turn:zoom", "turn:vol", "turn:pan", "turn:send1", "turn:master"},
                                                     {"turn:dev1", "turn:dev2", "turn:dev3", "turn:dev4", "turn:dev5", "turn:dev6"},
                                                     {"turn:track", "turn:scroll", "turn:tempo", "turn:clipgain", "turn:grid", "turn:loop"}};
    size_t n = 0;
    for (int d : dials) {
      const Control& c = m.controls[(size_t)d];
      if (c.px) { put(p, d, "turn:position"); continue; }  // the big wheel
      if (n >= 6) break;
      const std::string t = sets[p % 3][n++];
      put(p, d, t);
      if (c.presses) put(p, d, t == "turn:position" ? "cmd:transport.play" : t == "turn:zoom" ? "cmd:view.zoomAll" : t == "turn:track" ? "cmd:track.solo" : t == "turn:scroll" ? "cmd:view.follow" :
                                t == "turn:loop" ? "cmd:transport.loop" : t == "turn:tempo" ? "cmd:transport.tapTempo" : t == "turn:clipgain" || t == "turn:grid" ? "" : "reset", true);
    }
  }
  return l;
}

std::string writeLayout(const Layout& l) {
  std::string s = "n=" + std::to_string(l.pages);
  for (auto& [k, id] : l.on)
    if (!id.empty()) s += ";" + std::to_string(k.page) + ":" + std::to_string(k.control) + (k.press ? "!" : "") + "=" + id;
  return s;
}

Layout readLayout(const Model& m, const std::string& text) {
  Layout l;
  std::stringstream in(text);
  for (std::string t; std::getline(in, t, ';');) {
    const size_t eq = t.find('='), c = t.find(':');
    if (eq == std::string::npos || eq + 1 >= t.size()) continue;
    if (t.substr(0, eq) == "n") { l.pages = std::clamp(std::atoi(t.c_str() + eq + 1), 1, kPages); continue; }
    if (c == std::string::npos || c > eq) continue;
    const Slot k{std::atoi(t.c_str()), std::atoi(t.c_str() + c + 1), t[eq - 1] == '!'};
    if (k.page < 0 || k.page >= kPages || k.control < 0 || k.control >= (int)m.controls.size() || !m.controls[(size_t)k.control].acts()) continue;
    l.on[k] = t.substr(eq + 1);
  }
  return l;
}

Layout Decks::layout(const Model& m) const {
  const std::string t = fFr.prefs.text("deck.map." + m.id);
  return t.empty() ? starter(m) : readLayout(m, t);
}
bool Decks::changed(const Model& m) const { return !fFr.prefs.text("deck.map." + m.id).empty(); }
void Decks::keep(const Model& m, const Layout& l) { fFr.prefs.set("deck.map." + m.id, frame::Json(writeLayout(l))); }
void Decks::starterAgain(const Model& m) { fFr.prefs.set("deck.map." + m.id, frame::Json("")); }
void Decks::put(const Model& m, const Slot& s, const std::string& action) {
  Layout l = layout(m);
  if (action.empty()) l.on.erase(s); else l.on[s] = action;
  l.pages = std::max(l.pages, s.page + 1);
  keep(m, l);
}

// ============================================================================================ the devices
class Decks::Tick : public ui::View {
 public:
  Decks* d = nullptr;
  void wake(double) override { if (d) d->tick(); }
};

Decks::Decks(frame::AppFrame& fr, ui::Window& w, Actions::App a, std::unique_ptr<DeckSystem> sys, std::function<void()> wake, std::function<bool(const std::string&)> runs, std::function<void(double)> callLater)
    : fFr(fr), fWin(w), fActs(std::move(a)), fSys(std::move(sys)), fWake(std::move(wake)), fRuns(std::move(runs)), fLater(std::move(callLater)), fTick(std::make_unique<Tick>()) {
  fTick->d = this;
  fr.prefs.define("deck.on", frame::Json(true));
  fr.prefs.define("deck.bright", frame::Json(80));
  fr.prefs.define("deck.show", frame::Json(""));
  fr.prefs.define("deck.pad", frame::Json(""));
  fr.prefs.define("deck.seen", frame::Json(""));
  fObs = fr.prefs.observe([this](const std::string& id) {
    if (!starts(id, "deck.")) return;
    if (id == "deck.on") look();
    if (id == "deck.bright") for (auto& d : fDevs) if (d->link) d->link->brightness((int)fFr.prefs.number("deck.bright"));
    if (starts(id, "deck.map.")) {
      for (auto& d : fDevs) d->page = std::clamp(d->page, 0, layout(*d->model).pages - 1);
      soon();
    }
  });
  fr.cmds.onRun = [this, here = std::weak_ptr<bool>(fHere), before = std::move(fr.cmds.onRun)](const std::string& id, bool after) {
    if (before) before(id, after);
    if (after && !here.expired()) soon();
  };
  if (!fSys) return;
  fSys->changed = [this] {
    fPlugged = true;
    fWake();
  };
  fSys->watch();
  fPlugged = true;  // the first look comes with the first frames, not while the app is still being put together
  later(clock() + 0.5);
}

Decks::~Decks() {
  if (fSys) fSys->changed = nullptr;
  fFr.prefs.unobserve(fObs);
  if (decksOf() == this) decksOf() = nullptr;
  fDevs.clear();  // each gets its own picture back
}

void Decks::later(double due) {
  if (fDue && fDue <= due) return;
  fDue = due;
  fWin.wakeAt(fTick.get(), fWin.now() + std::max(0.0, due - clock()));
}

void Decks::tick() {
  const double now = clock();
  fDue = 0;
  if (fPlugged.exchange(false)) look();
  for (auto& d : fDevs)
    if (d->ring && now >= d->ringDue) {  // a spring ring: the further, the faster
      static const double every[7] = {0.32, 0.2, 0.13, 0.09, 0.065, 0.045, 0.03};
      d->ringDue = now + every[std::min(7, std::abs(d->ring)) - 1];
      const Model& m = *d->model;
      for (int i = 0; i < (int)m.controls.size(); ++i) if (m.controls[(size_t)i].part == Part::Ring) fActs.turn(layout(m).at(d->page, i), d->ring < 0 ? -1 : 1);
      soon();
    }
  if (fSettle && now >= fSettle - 1e-6) { fSettle = fActs.settle(); soon(); }
  if (fStale && now >= fStale) { fStale = 0; refresh(); }
  for (double t : {fSettle, fStale}) if (t) later(t);
  for (auto& d : fDevs) if (d->ring) later(d->ringDue);
}

void Decks::again(double after) {
  fRetry = clock() + after;
  if (fLater) fLater(after);
}
void Decks::timeUp() { if (fRetry && clock() >= fRetry - 0.02) fRetry = 0, look(); }
void Decks::front() { if (fRetry) fWait = 1, fRetry = 0, look(); }

void Decks::look() {
  const std::vector<Port> all = fSys && fFr.prefs.flag("deck.on") ? fSys->ports() : std::vector<Port>();
  bool other = false, wait = false;
  std::erase_if(fDevs, [&](auto& d) {
    const bool there = std::find(all.begin(), all.end(), d->port) != all.end();
    if (!there) {
      std::erase_if(fHeld, [&](auto& h) { return h.first.first == d.get(); });
      other = true;
    }
    return !there;
  });
  for (const Port& p : all) {
    const Model* m = modelOf(p.vendor, p.product);
    if (!m || !usable(*m, p)) continue;
    auto it = std::find_if(fDevs.begin(), fDevs.end(), [&](auto& d) { return d->port == p; });
    if (it == fDevs.end()) {
      fDevs.push_back(std::make_unique<Device>());
      it = std::prev(fDevs.end());
      (*it)->model = m;
      (*it)->port = p;
    }
    Device& d = **it;
    if (d.link) continue;
    const State was = d.state;
    open(d);
    other |= was != d.state;
    wait |= !d.link;
  }
  if (wait) {  // its maker's program may be quit any time; nothing tells of that, so it is looked at again, seldom
    again(fWait);
    fWait = std::min(30.0, fWait * 2);
  } else fWait = 1, fRetry = 0;
  if (other) {
    soon();
    if (onChanged) onChanged();
  }
}

void Decks::open(Device& d) {
  const Model& m = *d.model;
  if (!m.program.empty() && fRuns && fRuns(m.process.empty() ? m.program : m.process)) d.state = State::Program;
  else {
    DeckSystem::Why why = DeckSystem::Why::Busy;
    const auto p = makeProto(m);
    std::unique_ptr<Wire> w = p ? fSys->open(d.port, p->baud(), why) : nullptr;
    d.state = w ? State::Open : why == DeckSystem::Why::NotAllowed ? State::NotAllowed : State::Busy;
    if (w) {
      d.link = std::make_unique<Link>(m, std::move(w), fWake);
      d.shown.clear();
      d.lit.clear();
      d.ring = 0;
      d.link->brightness((int)fFr.prefs.number("deck.bright"));
    }
  }
  tell(d);
}

// once for each kind of device: that it works, and where to change it
void Decks::tell(Device& d) {
  const std::string seen = fFr.prefs.text("deck.seen"), mark = d.model->id + (d.state == State::Open ? "" : "?");
  std::stringstream in(seen);
  for (std::string t; std::getline(in, t, ' ');) if (t == mark) return;
  fFr.prefs.set("deck.seen", frame::Json(seen.empty() ? mark : seen + " " + mark));
  const std::string n = d.model->full();
  std::vector<ui::Window::NoteButton> b{{d.state == State::Open ? "See its keys" : "Show me", [this] { fFr.cmds.run("deck.page"); }}};
  const std::string s = d.state == State::Open ? n + " is connected. Its keys work in Fortuan now." :
                        d.state == State::Program ? n + " is connected, but the " + d.model->program + " app is using it. Quit that app and it works in Fortuan." :
                        d.state == State::NotAllowed ? n + " is connected, but this computer has to allow it first." : n + " is connected, but another app is using it.";
  fWin.notify("deck." + d.model->id, s, d.state == State::Open ? 1 : 0, std::move(b), 14);
}

void Decks::pump() {
  bool lost = false;
  for (size_t i = 0; i < fDevs.size(); ++i) {
    Device& d = *fDevs[i];
    if (!d.link) continue;
    for (const Event& e : d.link->take()) event(d, e);
    if (d.link->gone()) {
      d.link.reset();
      d.state = State::Busy;
      d.ring = 0;
      lost = true;
    }
  }
  if (lost) {
    fWait = 1;
    again(0.5);
    if (onChanged) onChanged();
  }
  if (fPlugged) later(clock() + 0.25);  // a device comes with several channels, one after the other
}

void Decks::soon() {
  if (fStale) return;
  if (!onChanged && std::none_of(fDevs.begin(), fDevs.end(), [](auto& d) { return d->link != nullptr; })) return;
  fStale = clock() + 0.02;
  later(fStale);
}

Face Decks::faceOf(const Model& m, const Layout& l, int page, int control) {
  const Control& c = m.controls[(size_t)control];
  if (c.part != Part::Read) {
    Face f = fActs.face(l.at(page, control));
    if (starts(l.at(page, control), "page:")) f.on = l.at(page, control) == "page:" + std::to_string(page + 1);
    return f;
  }
  if (c.dial >= 0) return fActs.face(l.at(page, c.dial));
  if (c.dial == -2) return fActs.face("turn:tempo");
  if (c.dial == -3) return fActs.face("turn:track");
  Face f;
  f.text = "Page";
  f.value = std::to_string(page + 1) + " / " + std::to_string(l.pages);
  return f;
}

void Decks::refresh() {
  const ui::Ctx x{fWin.theme(), fWin.text(), fWin.now()};
  for (auto& d : fDevs) {
    if (!d->link) continue;
    const Model& m = *d->model;
    const Layout l = layout(m);
    for (int i = 0; i < (int)m.controls.size(); ++i) {
      const Control& c = m.controls[(size_t)i];
      if (!c.px && !c.light && m.talk != Talk::XKeys) continue;
      const Face f = faceOf(m, l, d->page, i);
      if (c.px) {
        if (const std::string k = f.key(); !d->shown.count(i) || d->shown[i] != k) {
          d->shown[i] = k;
          d->link->picture(i, screenOf(x, c, f, c.part));
        }
      } else {
        const uint32_t k = lightOf(f, false);
        if (const auto it = d->lit.find(i); it == d->lit.end() ? k != 0 : it->second != k) d->link->light(i, k);
        d->lit[i] = k;
      }
    }
  }
  if (onChanged) onChanged();
}

// ============================================================================================ what is pressed
void Decks::page(Device& d, int to) {
  const int n = layout(*d.model).pages;
  d.page = ((to % n) + n) % n;
  soon();
  if (onChanged) onChanged();
}
void Decks::showPage(const Model& m, int to) { for (auto& d : fDevs) if (d->model == &m && d->page != to) page(*d, to); }

void Decks::act(Device& d, const std::string& id, bool down) {
  if (starts(id, "page:")) {
    if (!down) return;
    const std::string p = id.substr(5);
    page(d, p == "+" ? d.page + 1 : p == "-" ? d.page - 1 : std::min(std::max(1, std::atoi(p.c_str())), layout(*d.model).pages) - 1);
    return;
  }
  if (down) fActs.down(id); else fActs.up(id);
  soon();
}

void Decks::event(Device& d, const Event& e) {
  const Model& m = *d.model;
  if (capture && capture(m, e)) return;
  if (e.what == Event::Swipe) { page(d, d.page + e.value); return; }
  if (e.control < 0 || e.control >= (int)m.controls.size()) return;
  const Control& c = m.controls[(size_t)e.control];
  const Layout l = layout(m);
  const std::pair<const Device*, int> who{&d, e.control};
  switch (e.what) {
    case Event::Down: {
      const std::string id = l.at(d.page, e.control, c.part == Part::Dial);
      if (id == "reset") fActs.reset(l.at(d.page, e.control)), soon();
      else if (!id.empty()) {
        fHeld[who] = id;
        act(d, id, true);
      }
      break;
    }
    case Event::Up:
      if (const auto it = fHeld.find(who); it != fHeld.end()) {
        const std::string id = it->second;
        fHeld.erase(it);
        act(d, id, false);
      }
      break;
    case Event::Tap:  // a touch on a strip is a press of its dial; on the page's own piece, the next page
      if (c.dial < 0) page(d, d.page + 1);
      else {
        const std::string id = l.at(d.page, c.dial, true);
        if (id == "reset") fActs.reset(l.at(d.page, c.dial)), soon();
        else if (!id.empty()) { act(d, id, true); act(d, id, false); }
      }
      break;
    case Event::Turn:
      fActs.turn(l.at(d.page, e.control), e.value);
      if (const double t = fActs.settle()) { fSettle = t; later(t); }
      soon();
      break;
    case Event::Ring:
      d.ring = e.value;
      d.ringDue = clock();
      if (e.value) later(d.ringDue);
      break;
    default: break;
  }
}

}  // namespace fn::decks
