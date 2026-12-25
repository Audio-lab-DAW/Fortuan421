// Fortuan Native: what the keys and dials of a macro device do (decks/actions.h).
#include "decks/actions.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "arrange/mouse_tools.h"
#include "core/ui/menu_icons.h"

namespace fn::decks {
using Tool = ui::ArrangeScreen::Tool;

namespace {
constexpr double kHeld = 0.35;     // seconds: longer than a tap
constexpr double kSettle = 0.45;   // a turn has ended

bool starts(const std::string& s, const char* p) { return s.rfind(p, 0) == 0; }
std::string after(const std::string& s) { return s.substr(s.find(':') + 1); }

// names that fit on a key, and pictures the words don't give
struct Short { const char *id, *name, *glyph; };
constexpr Short kShort[] = {
    {"transport.play", "Play", "play"}, {"transport.stop", "Stop", "stop"}, {"transport.record", "Record", "record"}, {"transport.loop", "Loop", "loop"},
    {"transport.metronome", "Click", "clock"}, {"transport.home", "To start", ""}, {"transport.tapTempo", "Tap tempo", "clock"}, {"transport.barBack", "Bar back", "swap"},
    {"transport.barForward", "Bar on", "swap"}, {"transport.prevMark", "Last mark", "pin"}, {"transport.nextMark", "Next mark", "pin"}, {"edit.undo", "Undo", "back"},
    {"edit.redo", "Redo", "redo"}, {"edit.copy", "Copy", "copy"}, {"edit.paste", "Paste", "paste"}, {"edit.cut", "Cut", "scissors"}, {"edit.delete", "Delete", "bin"},
    {"clip.split", "Split", "split"}, {"clip.duplicate", "Duplicate", "twin"}, {"clip.glue", "Glue", "box"}, {"view.mixer", "Mixer", "sliders"}, {"view.noteEditor", "Notes", "keys"},
    {"view.devices", "Devices", "knob"}, {"view.browser", "Browser", "find"}, {"view.automation", "Automation", "curve"}, {"view.zoomAll", "See all", "fit"},
    {"view.zoomSel", "Zoom to it", "select"}, {"view.follow", "Follow", "play"}, {"view.focus", "Focus", "eye"}, {"view.fullScreen", "Full screen", "window"},
    {"project.save", "Save", "save"}, {"project.export", "Export", "export"}, {"track.mute", "Mute", "mute"}, {"track.solo", "Solo", "phones"}, {"rec.arm", "Arm", "record"},
    {"track.newAudio", "Audio track", "wave"}, {"track.newInstrument", "Instrument", "keys"}, {"track.selPrev", "Track up", "tracks"}, {"track.selNext", "Track down", "tracks"}};
const Short* shortOf(const std::string& id) {
  for (auto& s : kShort) if (id == s.id) return &s;
  return nullptr;
}
std::string plain(std::string t) {  // "Scissors tool on / off (hold ...)" -> "Scissors tool"
  if (const size_t p = t.find(" ("); p != std::string::npos && p > 0) t.resize(p);
  for (const char* end : {" on / off", "…"}) {
    const std::string e = end;
    if (t.size() > e.size() && t.compare(t.size() - e.size(), e.size(), e) == 0) t.resize(t.size() - e.size());
  }
  return t;
}
std::function<void(SkCanvas*, const SkRect&, SkColor)> picture(ui::Glyph g) {
  if (!g) return {};
  return [g](SkCanvas* c, const SkRect& r, SkColor col) { ui::drawGlyph(c, g, {r.centerX(), r.centerY()}, col, r.width()); };
}
std::function<void(SkCanvas*, const SkRect&, SkColor)> flipped(ui::Glyph g) {
  return [g](SkCanvas* c, const SkRect& r, SkColor col) {
    SkAutoCanvasRestore back(c, true);
    c->translate(2 * r.centerX(), 0);
    c->scale(-1, 1);
    ui::drawGlyph(c, g, {r.centerX(), r.centerY()}, col, r.width());
  };
}
// colours on the black screens of these devices, whatever theme the app has
SkColor familyOn(ui::Family f) {
  switch (f) {
    case ui::Family::Danger: return 0xffff5c5c;  // colour: shown on the device's own black screen
    case ui::Family::Add: return 0xff58d68d;  // colour: shown on the device's own black screen
    case ui::Family::Time: return 0xffffb84d;  // colour: shown on the device's own black screen
    case ui::Family::Sound: return 0xff5cb8ff;  // colour: shown on the device's own black screen
    case ui::Family::View: return 0xffb79cff;  // colour: shown on the device's own black screen
    case ui::Family::File: return 0xff7fd8d0;  // colour: shown on the device's own black screen
    default: return 0xffd3d7df;  // colour: shown on the device's own black screen
  }
}

struct Turn {
  const char *id, *name, *text, *less, *more, *glyph, *head, *what;  // less, more: the commands of one step to each side
};
constexpr Turn kTurns[] = {
    {"position", "Song position, by grid step", "Position", "transport.stepBack", "transport.stepForward", "clock", "Song", "One step of the grid at a time"},
    {"bars", "Song position, by bar", "Bars", "transport.barBack", "transport.barForward", "clock", "Song", ""},
    {"marker", "Jump between markers", "Markers", "transport.prevMark", "transport.nextMark", "pin", "Song", ""},
    {"loop", "Move the loop", "Loop", "loop.earlier", "loop.later", "loop", "Song", ""},
    {"tempo", "Tempo", "Tempo", "", "", "clock", "Song", "One BPM at a time"},
    {"zoom", "Zoom in and out", "Zoom", "", "", "fit", "View", ""},
    {"scroll", "Scroll the song", "Scroll", "", "", "swap", "View", ""},
    {"grid", "Finer or wider grid", "Grid", "grid.widen", "grid.narrow", "grid", "View", ""},
    {"undo", "Undo and redo", "Undo", "edit.undo", "edit.redo", "back", "Edit", "To the left goes back in time, to the right comes back again"},
    {"clipmove", "Move the clip", "Move clip", "clip.left", "clip.right", "move", "Edit", ""},
    {"clipgain", "Clip gain", "Clip gain", "clip.gainDown", "clip.gainUp", "level", "Edit", ""},
    {"clippitch", "Transpose the clip", "Transpose", "clip.semiDown", "clip.semiUp", "updown", "Edit", ""},
    {"track", "Select a track", "Track", "track.selPrev", "track.selNext", "tracks", "Selected track", "The next track above or below"},
    {"vol", "Track volume", "Volume", "", "", "bars", "Selected track", ""},
    {"pan", "Track pan", "Pan", "", "", "swap", "Selected track", ""},
    {"send1", "Track send 1", "Send 1", "", "", "into", "Selected track", ""},
    {"send2", "Track send 2", "Send 2", "", "", "into", "Selected track", ""},
    {"send3", "Track send 3", "Send 3", "", "", "into", "Selected track", ""},
    {"master", "Master volume", "Master", "", "", "bars", "Song", ""},
    {"dev1", "Device knob 1", "Knob 1", "", "", "knob", "Selected device", "The first knob of the device of the selected track"},
    {"dev2", "Device knob 2", "Knob 2", "", "", "knob", "Selected device", ""},
    {"dev3", "Device knob 3", "Knob 3", "", "", "knob", "Selected device", ""},
    {"dev4", "Device knob 4", "Knob 4", "", "", "knob", "Selected device", ""},
    {"dev5", "Device knob 5", "Knob 5", "", "", "knob", "Selected device", ""},
    {"dev6", "Device knob 6", "Knob 6", "", "", "knob", "Selected device", ""},
    {"dev7", "Device knob 7", "Knob 7", "", "", "knob", "Selected device", ""},
    {"dev8", "Device knob 8", "Knob 8", "", "", "knob", "Selected device", ""}};
const Turn* turnOf(const std::string& id) {
  if (starts(id, "turn:")) for (auto& t : kTurns) if (after(id) == t.id) return &t;
  return nullptr;
}
const ui::ToolInfo* toolOf(const std::string& id) {
  if (starts(id, "tool:")) for (auto& t : ui::arrangeTools()) if (after(id) == t.id) return &t;
  return nullptr;
}
struct Of { std::string what; int track = -1; };  // "track:mute:3"
Of trackOf(const std::string& id) {
  if (!starts(id, "track:")) return {};
  const std::string s = after(id);
  const size_t c = s.find(':');
  return c == std::string::npos ? Of{} : Of{s.substr(0, c), std::atoi(s.c_str() + c + 1) - 1};
}
}  // namespace

std::string Face::key() const {
  char b[64];
  std::snprintf(b, sizeof b, "|%08x%d%d%d|%d", color, on, dim, both, level < 0 ? -1 : (int)std::lround(level * 200));
  return text + "|" + value + b + (icon ? "i" : "");
}

const std::vector<Actions::Choice>& Actions::turns() {
  static const std::vector<Choice> v = [] {
    std::vector<Choice> all;
    for (const char* head : {"Song", "View", "Edit", "Selected track", "Selected device"})
      for (auto& t : kTurns) if (std::string(head) == t.head) all.push_back({std::string("turn:") + t.id, head});
    return all;
  }();
  return v;
}

std::string Actions::knob(const std::string& id) {
  const std::string t = after(id);
  if (t == "master") return "ms";
  if (starts(t, "dev")) return A.follow->resolve("@dev:" + std::to_string(std::atoi(t.c_str() + 3) - 1));
  const auto ts = A.model->tracks();
  const int s = A.model->selectedTrack();
  if (s < 0 || s >= (int)ts.size()) return {};
  if (t == "vol") return "hd:" + ts[(size_t)s].id;
  if (t == "pan") return "hp:" + ts[(size_t)s].id;
  if (starts(t, "send")) {
    const auto r = A.model->returns();
    const size_t k = (size_t)(std::atoi(t.c_str() + 4) - 1);
    return k < r.size() ? "t:" + ts[(size_t)s].id + ":sd-" + r[k].first : "";
  }
  return {};
}

Face Actions::face(const std::string& id) {
  Face f;
  const auto selected = [&]() -> ctl::CTrack {
    const auto ts = A.model->tracks();
    const int s = A.model->selectedTrack();
    return s >= 0 && s < (int)ts.size() ? ts[(size_t)s] : ctl::CTrack{};
  };
  if (starts(id, "cmd:")) {
    const std::string c = after(id);
    const frame::CommandDef* d = A.cmds->find(c);
    if (!d) return f;
    const Short* s = shortOf(c);
    f.text = s ? s->name : plain(d->title);
    const ui::Glyph g = s && *s->glyph && c != "edit.redo" ? ui::glyphNamed(s->glyph) : ui::menuGlyph(d->title);
    f.icon = c == "edit.redo" ? flipped(ui::glyphNamed("back")) : c == "transport.home" ? flipped(ui::glyphNamed("play")) : c == "transport.barBack" ? flipped(ui::glyphNamed("swap")) : picture(g);
    f.color = familyOn(c == "edit.redo" ? ui::Family::Plain : g.family);
    f.on = d->checked && d->checked();
    f.dim = (d->enabled && !d->enabled()) || (A.cmds->allowed && !A.cmds->allowed(*d));
    if (c == "transport.play") {
      f.on = A.model->playing();
      if (f.on) f.text = "Stop", f.icon = picture(ui::glyphNamed("stop"));
      f.color = 0xff58d68d;  // colour: shown on the device's own black screen
    } else if (c == "transport.record") f.on = A.model->recording();
    else if (c == "track.mute") f.on = selected().mute, f.color = 0xffffb84d;  // colour: shown on the device's own black screen
    else if (c == "track.solo") f.on = selected().solo, f.color = 0xffffe066;  // colour: shown on the device's own black screen
    else if (c == "rec.arm") f.on = selected().arm;
    return f;
  }
  if (const ui::ToolInfo* t = toolOf(id)) {
    f.text = t->name;
    f.icon = [k = t->tool](SkCanvas* c, const SkRect& r, SkColor col) { ui::drawToolIcon(c, k, r, col); };
    f.color = 0xffe9ecf2;  // colour: shown on the device's own black screen
    ui::PianoRoll::Tool n;
    f.on = A.notes && A.notes() ? ui::sameNoteTool(t->tool, n) && A.arr->pianoRoll()->tool == n : A.arr->tool == t->tool;
    return f;
  }
  if (const Turn* t = turnOf(id)) {
    f.text = t->text;
    f.icon = picture(ui::glyphNamed(t->glyph));
    f.color = familyOn(ui::glyphNamed(t->glyph).family);
    const std::string k = t->id;
    if (*t->less) {
      if (k == "track") {
        const ctl::CTrack s = selected();
        f.value = s.name;
        if (!s.id.empty()) f.color = 0xff000000 | s.rgb;
      }
      return f;
    }
    if (k == "tempo") {
      char b[24];
      std::snprintf(b, sizeof b, "%.4g", A.model->bpm());
      f.value = b;
      return f;
    }
    if (k == "zoom" || k == "scroll") return f;
    const std::string p = knob(id);
    const ctl::CParam v = p.empty() ? ctl::CParam{} : A.model->param(p);
    if (!v.valid()) { f.dim = true; return f; }
    if (starts(k, "dev") || starts(k, "send")) if (!v.name.empty()) f.text = v.name;
    f.value = v.text;
    f.level = (float)std::clamp(v.norm, 0.0, 1.0);
    f.both = v.bipolar || k == "pan";
    if (k == "vol" || k == "pan" || starts(k, "send")) f.color = 0xff000000 | selected().rgb;
    return f;
  }
  if (const Of t = trackOf(id); t.track >= 0) {
    const auto ts = A.model->tracks();
    const std::string n = std::to_string(t.track + 1);
    f.text = t.what == "mute" ? "Mute " + n : t.what == "solo" ? "Solo " + n : t.what == "arm" ? "Arm " + n : "Track " + n;
    f.icon = picture(ui::glyphNamed(t.what == "mute" ? "mute" : t.what == "solo" ? "phones" : t.what == "arm" ? "record" : "tracks"));
    if (t.track >= (int)ts.size()) { f.dim = true; return f; }
    const ctl::CTrack& k = ts[(size_t)t.track];
    f.value = k.name;
    f.color = 0xff000000 | k.rgb;
    f.on = t.what == "mute" ? k.mute : t.what == "solo" ? k.solo : t.what == "arm" ? k.arm : A.model->selectedTrack() == t.track;
    return f;
  }
  if (starts(id, "page:")) {
    const std::string p = after(id);
    f.color = 0xff8f96a3;  // colour: shown on the device's own black screen
    if (p == "+" || p == "-") {
      f.text = p == "+" ? "Next page" : "Page back";
      f.icon = [on = p == "+"](SkCanvas* c, const SkRect& r, SkColor col) {
        SkPaint s;
        s.setAntiAlias(true);
        s.setStroke(true);
        s.setStrokeWidth(r.width() * 0.11f);
        s.setStrokeCap(SkPaint::kRound_Cap);
        s.setColor(col);
        const float w = r.width() * (on ? 0.16f : -0.16f), h = r.height() * 0.3f;
        c->drawLine(r.centerX() - w, r.centerY() - h, r.centerX() + w, r.centerY(), s);
        c->drawLine(r.centerX() + w, r.centerY(), r.centerX() - w, r.centerY() + h, s);
      };
    } else f.text = "Page " + p;
    return f;
  }
  if (id == "reset") {
    f.text = "Usual value";
    f.icon = picture(ui::glyphNamed("back"));
  }
  return f;
}

std::string Actions::name(const std::string& id) {
  if (const Turn* t = turnOf(id)) return t->name;
  if (starts(id, "cmd:")) { const auto* d = A.cmds->find(after(id)); return d ? plain(d->title) : ""; }
  if (const Of t = trackOf(id); t.track >= 0) {
    const auto ts = A.model->tracks();
    const std::string n = face(id).text;
    return t.track < (int)ts.size() ? n + ": " + ts[(size_t)t.track].name : n;
  }
  if (id == "reset") return "Back to its usual value";
  return face(id).text;
}
std::string Actions::what(const std::string& id) {
  if (const Turn* t = turnOf(id)) return t->what;
  if (const ui::ToolInfo* t = toolOf(id)) return std::string(t->what) + ". Tap the key to take the tool, hold it to have it only that long";
  return {};
}

void Actions::down(const std::string& id) {
  if (starts(id, "cmd:")) { A.cmds->run(after(id)); return; }
  if (const ui::ToolInfo* t = toolOf(id)) {
    ui::PianoRoll* n = A.arr->pianoRoll();
    const bool notes = A.notes && A.notes();
    ui::PianoRoll::Tool same{};
    if (notes && !ui::sameNoteTool(t->tool, same)) return;
    fHeld[id] = {A.arr->tool, n->tool, notes, A.now()};
    if (notes) n->setTool(same); else A.arr->setTool(t->tool);
    return;
  }
  if (const Of t = trackOf(id); t.track >= 0) {
    const auto ts = A.model->tracks();
    if (t.track >= (int)ts.size()) return;
    const ctl::CTrack& k = ts[(size_t)t.track];
    if (t.what == "mute") A.model->setMute(t.track, !k.mute);
    else if (t.what == "solo") A.model->setSolo(t.track, !k.solo);
    else if (t.what == "arm") A.model->setArm(t.track, !k.arm);
    else A.model->selectTrack(t.track);
  }
}

void Actions::up(const std::string& id) {
  const auto it = fHeld.find(id);
  if (it == fHeld.end()) return;
  const Held h = it->second;
  fHeld.erase(it);
  ui::PianoRoll* n = A.arr->pianoRoll();
  if (h.notes && !n->isOpen()) return;
  const bool was = h.notes ? n->tool == h.note : A.arr->tool == h.tool;  // it was this tool already: a second tap puts it down
  if (A.now() - h.t >= kHeld) {
    if (h.notes) n->setTool(h.note); else A.arr->setTool(h.tool);
  } else if (was) {
    if (h.notes) n->setTool(ui::PianoRoll::Tool::Select); else A.arr->setTool(Tool::Pointer);
  }
}

void Actions::turn(const std::string& id, int steps) {
  const Turn* t = turnOf(id);
  if (!t || !steps) return;
  if (*t->less) {
    for (int i = 0; i < std::min(std::abs(steps), 24); ++i) A.cmds->run(steps < 0 ? t->less : t->more);
    return;
  }
  const std::string k = t->id;
  if (k == "tempo") { A.model->setBpm(std::clamp(std::round(A.model->bpm()) + steps, 20.0, 999.0)); return; }
  if (k == "zoom" || k == "scroll") {
    if (!A.arr->song()) return;
    const ui::ArrView& v = A.arr->view();
    const float w = A.arr->timelineWidth(), x = (float)((A.arr->cursor() - v.x0) * v.ppb);
    if (k == "zoom") A.arr->zoomAt(std::pow(1.12, steps), x >= 0 && x <= w ? x : w / 2);  // around the playhead while it is in sight
    else A.arr->scrollBy(steps * 0.04 * w / v.ppb, 0);
    return;
  }
  const std::string p = knob(id);
  if (p.empty()) return;
  const double now = A.now();
  auto it = fTurning.find(p);
  const bool fast = it != fTurning.end() && now - it->second.t < 0.035;  // turned quickly it goes further
  if (it == fTurning.end()) {
    const ctl::CParam v = A.model->param(p);
    if (!v.valid()) return;
    A.model->gestureBegin(p);
    it = fTurning.emplace(p, Turning{v.norm, now}).first;
  }
  it->second.norm = std::clamp(it->second.norm + steps * (fast ? 0.02 : 0.008), 0.0, 1.0);
  it->second.t = now;
  A.model->setParam(p, it->second.norm);
}

void Actions::reset(const std::string& id) {
  if (!turnOf(id)) return;
  const std::string p = knob(id);
  if (p.empty() || !A.model->param(p).valid()) return;
  fTurning.erase(p);
  A.model->setParam(p, A.model->paramDefault(p));
  A.model->gestureEnd(p);
}

double Actions::settle() {
  const double now = A.now();
  double next = 0;
  for (auto it = fTurning.begin(); it != fTurning.end();) {
    if (now - it->second.t >= kSettle - 1e-6) {
      const std::string p = it->first;
      it = fTurning.erase(it);
      A.model->gestureEnd(p);
    } else {
      const double due = it->second.t + kSettle;
      next = next ? std::min(next, due) : due;
      ++it;
    }
  }
  return next;
}

}  // namespace fn::decks
