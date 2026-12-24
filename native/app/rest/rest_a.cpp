// Fortuan Native (task NGP7): device A/B and renders, Quality for the whole song, timing nudge, linked clips, note chance
// and slide windows, automation over a range, fair compare, settings toggles, record to arrangement, stems by group.
#include "rest/rest.h"
#include "core/safe_text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <thread>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "core/ui/widgets.h"
#include "devices/catalog.h"
#include "devices/song_link.h"
#include "edits.h"
#include "files/audio.h"
#include "files/files.h"
#include "frame/frame.h"
#include "frame/json.h"
#include "json.h"
#include "pianoroll/piano_roll.h"
#include "rest/rest_util.h"
#include "timing/timing_util.h"
#include "scene.h"
#include "song/launcher.h"
#include "song/song.h"

namespace fn::rest {

namespace fs = std::filesystem;
using fm::Value;
using frame::Json;

// ---------------------------------------------------------------- pure helpers
Value snapB(const Value& knobs) {
  static const std::set<std::string> skip = {"b", "morph", "preset", "sname", "abd", "buf", "ipk", "name", "type", "id", "on", "iso"};
  fm::ObjBuilder o;
  if (knobs.isObj())
    for (uint32_t i = 0; i < knobs.obj()->size(); ++i) {
      const std::string& k = fm::keyText(knobs.obj()->keyAt(i));
      Value v = knobs.obj()->valAt(i);
      if (skip.count(k) || !(v.isNum() || v.isStr() || v.isBool())) continue;
      o.set(knobs.obj()->keyAt(i), v);
    }
  return o.build();
}

bool flipAB(Value& knobs) {
  Value b = knobs.get("b");
  if (!b.isObj() || b.obj()->size() == 0) return false;
  const double m = knobs.get("morph").isNum() ? knobs.get("morph").num() : 0;
  knobs = fm::objWith(knobs, fm::key("morph"), Value::num(m >= 50 ? 0 : 100));
  return true;
}

std::vector<std::pair<std::string, int>> nudgePlan(const Value& song, double sr) {
  fm::scene::Options o;
  o.sampleRate = sr;
  fm::scene::Builder b(song, o);
  int lead = 0;
  std::vector<std::pair<std::string, int>> out;
  for (auto& [id, us] : b.nudgeUs(&lead)) out.push_back({id, (int)std::lround(us * sr / 1e6)});
  std::sort(out.begin(), out.end());
  return out;
}

bool setTiming(Value& track, double ms) {
  ms = std::clamp(std::round(ms * 1e4) / 1e4, -fm::scene::kTimingMax, fm::scene::kTimingMax);
  const double now = fm::scene::timingMs(track);
  if (ms == now) return false;
  std::vector<Value> fx;
  Value F = track.get("fx");
  int at = -1;
  for (size_t i = 0; i < F.size(); ++i) {
    Value f = F.at(i), on = f.get("on");
    if (at < 0 && f.get("type").str() == "sdly" && !(on.isBool() && !on.boolean())) at = (int)i;
    fx.push_back(f);
  }
  track = fm::objWithout(track, fm::key("ltNg"));  // an old song's own nudge moves into the device
  double rest = 0;                                 // what the other Sample Delays of the track do
  for (int i = 0; i < (int)fx.size(); ++i) if (i != at) rest += fm::scene::sampleDelayMs(fx[(size_t)i]);
  if (at < 0) {
    if (std::fabs(ms - rest) < 1e-9) return true;
    const dev::DeviceDef* d = dev::Catalog::get().fx("sdly");
    if (!d) return false;
    fx.insert(fx.begin(), dev::newFx(*d, "fx" + fm::edits::newId()));
    at = 0;
  }
  Value& f = fx[(size_t)at];
  f = fm::objWith(f, fm::key("p"), fm::objWith(f.get("p").isObj() ? f.get("p") : fm::emptyObj(), fm::key("ms"),
                  Value::num(std::clamp(ms - rest, -fm::scene::kTimingMax, fm::scene::kTimingMax))));
  track = fm::objWith(track, fm::key("fx"), fm::makeArr(std::move(fx)));
  return true;
}

std::vector<RangePt> rangeShape(const std::string& shape, double a, double b, double from, double to) {
  const double m = (a + b) / 2;
  if (shape == "fadeIn") return {{a, 0}, {b, to}};
  if (shape == "fadeOut") return {{a, from}, {b, 0}};
  if (shape == "swell") return {{a, from}, {m, std::min(1.0, from + 0.35)}, {b, from}};
  if (shape == "dip") return {{a, from}, {a + (b - a) * 0.1, std::max(0.0, from - 0.35)}, {b - (b - a) * 0.1, std::max(0.0, from - 0.35)}, {b, from}};
  if (shape == "hold") return {{a, from}, {b - 1e-3, from}};
  if (shape == "ramp") return {{a, from}, {b, to}};
  return {};
}

std::vector<std::string> linkedClips(const song::Song& s, const std::string& clipId) {
  Value c = s.clipValue(clipId);
  std::string L = c.get("link").isStr() ? std::string(c.get("link").str()) : "";
  if (L.empty()) return {clipId};
  std::vector<std::string> out;
  Value T = s.value().get("tracks");
  for (size_t i = 0; i < T.size(); ++i) {
    Value C = T.at(i).get("clips");
    for (size_t j = 0; j < C.size(); ++j)
      if (C.at(j).get("link").isStr() && std::string(C.at(j).get("link").str()) == L) out.push_back(std::string(C.at(j).get("id").str()));
  }
  return out;
}

// ---------------------------------------------------------------- the commands
namespace {

struct Ctx {
  AppCore* app;
  ui::ArrangeScreen* A;
};

// the instrument track of a preset: the selected one, else the first in the song
int instTrack(song::Song* s, int sel, const std::string& preset) {
  auto is = [&](int t) { Value v = s->trackValue(t).get("inst").get("preset"); return v.isStr() && std::string(v.str()) == preset; };
  if (sel >= 0 && sel < (int)s->tracks.size() && is(sel)) return sel;
  for (int t = 0; t < (int)s->tracks.size(); ++t) if (is(t)) return t;
  return -1;
}
// a device of an effect type: the selected track first
bool fxSlot(song::Song* s, int sel, const std::string& type, int& tr, int& slot) {
  auto find = [&](int t) {
    Value F = s->trackValue(t).get("fx");
    for (size_t i = 0; i < F.size(); ++i) if (F.at(i).get("type").isStr() && std::string(F.at(i).get("type").str()) == type) { tr = t; slot = (int)i; return true; }
    return false;
  };
  if (sel >= 0 && sel < (int)s->tracks.size() && find(sel)) return true;
  for (int t = 0; t < (int)s->tracks.size(); ++t) if (find(t)) return true;
  return false;
}

// an edit of a device's knobs (instrument: the inst object; effect: fx[slot].p): f returns false = nothing changed
bool editKnobs(song::Song* s, int track, int slot, const char* label, const std::function<bool(Value&)>& f) {
  return s->editTrack(track, label, [&](Value& t) {
    if (slot < 0) {
      Value I = t.get("inst");
      if (!f(I)) return false;
      t = fm::objWith(t, fm::key("inst"), I);
      return true;
    }
    Value F = t.get("fx");
    std::vector<Value> xs;
    bool ok = false;
    for (size_t i = 0; i < F.size(); ++i) {
      Value x = F.at(i);
      if ((int)i == slot) {
        Value p = x.get("p");
        if (f(p)) { x = fm::objWith(x, fm::key("p"), p); ok = true; }
      }
      xs.push_back(x);
    }
    if (ok) t = fm::objWith(t, fm::key("fx"), fm::makeArr(std::move(xs)));
    return ok;
  });
}

const char* kRenders[][3] = {{"inst.fila.render", "fila", "Filament"},       {"inst.rmat.render", "rmat", "Resonant Matter"},
                             {"inst.latt.render", "latt", "Lattice"},        {"inst.mlth.render", "mlth", "Monolith"},
                             {"inst.topo.render", "topo", "Topograph"},      {"inst.acen.render", "acen", "Proxima Centauri"},
                             {"inst.cortex.render", "cortex", "Cortex"}};

}  // namespace

// a short render of an instrument track (middle C, one bar, 2 s tail) to a new audio track; one undo step
bool renderTestNote(AppCore& app, int track, const std::string& name) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A ? A->song() : nullptr;
  if (!S || track < 0 || track >= (int)S->tracks.size()) return false;
  const std::string tid = S->tracks[track].id;
  Value sc;
  std::string err;
  if (!fm::json::read(S->sceneJsonOnly(48000, S->audioDir(), {tid}), sc, err)) return false;
  sc = fm::scene::withoutTiming(sc);
  Value N = sc.get("nodes");
  std::vector<Value> ns;
  for (size_t i = 0; i < N.size(); ++i) {
    Value n = N.at(i);
    if (n.get("clips").isArr()) {
      std::vector<Value> clips;
      if (std::string(n.get("id").str()) == tid) {
        fm::ObjBuilder note, clip;
        note.set(fm::key("s"), Value::num(0)); note.set(fm::key("l"), Value::num(2)); note.set(fm::key("p"), Value::num(60)); note.set(fm::key("v"), Value::num(0.8));
        clip.set(fm::key("s"), Value::num(0)); clip.set(fm::key("l"), Value::num(4)); clip.set(fm::key("off"), Value::num(0));
        clip.set(fm::key("notes"), fm::makeArr({note.build()}));
        clips.push_back(clip.build());
        n = fm::objWith(n, fm::key("vol"), Value::num(1));
      }
      n = fm::objWith(n, fm::key("clips"), fm::makeArr(std::move(clips)));
    }
    ns.push_back(n);
  }
  sc = fm::objWith(sc, fm::key("nodes"), fm::makeArr(std::move(ns)));
  const std::string work = (fs::temp_directory_path() / "fortuan-render").string();
  fs::create_directories(work);
  song::Engine::BounceJob j;
  j.scene = fm::json::toText(sc);
  { song::Song::AutoArgs a; a.only = {tid}; j.autoList = S->autoListJson(a); }
  j.out = work + "/" + tid + "-c4.wav";
  j.from = 0;
  j.to = 4;
  j.tail = 2;
  j.rate = 48000;
  j.seed = S->exportSeed();
  app.ui().notify(name + ": rendering middle C…", 0);
  AppCore* ap = &app;
  const std::string out = j.out;
  bouncePending(app, 1);
  A->engine().bounce(j, work, [ap, out, name](bool ok, std::string res) {
    bouncePending(*ap, -1);
    ui::ArrangeScreen* A = ap->arrangement();
    song::Song* S = A ? A->song() : nullptr;
    files::Pcm pcm;
    std::string err;
    if (!ok || !S || !files::readAudio(out, pcm, err)) { ap->ui().notify(name + ": the render failed " + (ok ? err : res), 3); return; }
    std::string buf = S->addAudio(pcm.L, pcm.R, pcm.sr, err);
    int tr = -1;
    if (buf.empty() || S->addAudioClip(-1, buf, A->cursor(), name + " C4", &tr).empty()) { ap->ui().notify(name + ": " + err, 3); return; }
    A->edited(true);
    if (tr >= 0) A->selectTrack(tr);
    ap->ui().notify(name + ": middle C is on a new audio track", 1);
  });
  return true;
}

void installA(AppCore& app, Reg& C) {
  ui::ArrangeScreen* A = app.arrangement();
  AppCore* ap = &app;
  auto& P = app.frame().prefs;
  frame::Prefs* pp = &P;

  // ---- settings toggles (the Settings rows; the parts that read them follow the value)
  auto tog = [&](const char* id, const char* title, const char* group, const char* kw, const char* key, bool def, const char* on, const char* off,
                 std::function<void(bool)> then = nullptr) {
    P.define(key, Json(def));
    std::string k = key, a = on, b = off;
    C(id, title, group, kw, [pp, ap, k, a, b, then] {
      const bool v = !pp->flag(k);
      pp->set(k, Json(v));
      ap->ui().notify(v ? a : b, 0);
      if (then) then(v);
    }, [pp, k] { return pp->flag(k); });
  };
  tog("xlt.toggle", "Extra light on or off", "View", "lightest light old computer performance", "performance.lightest", false,
      "Extra light is on: no glass, shadows, lights or animations", "Extra light is off");
  tog("bma.half", "Lightest: half resolution on or off", "View", "retina half resolution pixels", "performance.halfRes", false,
      "Half resolution is on from the next start", "Full resolution from the next start");
  tog("midi.pressure", "Pad and key pressure on or off", "Edit", "aftertouch pressure pad key", "midi.pressure", true,
      "Pad and key pressure is on: press harder on a held pad or key", "Pad and key pressure is off");
  tog("midi.mpe", "MPE input on or off", "Edit", "mpe polyphonic expression", "midi.mpe", false,
      "MPE input is on: every finger bends and presses its own note (channels 2 to 16)", "MPE input is off");
  tog("view.midiio", "MIDI In / Out display on or off", "View", "midi in out activity display", "view.midiio", true,
      "MIDI In / Out display is on", "MIDI In / Out display is off");
  tog("rec.midiTakes", "Loop recording of notes: take lanes or one take", "Edit", "takes loop overdub comp", "midi.takesOverdub", false,
      "Loop recording of notes: every pass goes into one take (overdub)", "Loop recording of notes: every pass becomes its own take lane");
  // Dual Path Latency: the selected track is the played one (the engine's 'played' list: no compensation hold on it)
  auto played = [ap, pp] {
    ui::ArrangeScreen* a = ap->arrangement();
    if (!a) return;
    std::string ids = "[]";
    if (pp->flag("audio.dualPath") && a->song() && a->selTrack >= 0 && a->selTrack < (int)a->song()->tracks.size())
      ids = "[\"" + a->song()->tracks[a->selTrack].id + "\"]";
    std::string q;
    fm::json::writeString(q, ids);
    a->engine().send("{\"cmd\":\"played\",\"ids\":" + q + "}", nullptr);
  };
  tog("mx.dualPath", "Dual Path Latency on or off", "Edit", "dual path latency monitoring live slow devices", "audio.dualPath", false,
      "Dual Path Latency is on: the track you play sounds at once, slow devices join in time", "Dual Path Latency is off",
      [played](bool) { played(); });
  {
    auto prev = A->onSelTrack;
    A->onSelTrack = [prev, played, pp, A](int t) {
      if (prev) prev(t);
      if (pp->flag("audio.dualPath")) played();
      (void)A;
    };
  }
  tog("view.autozoom", "Auto track zoom (selected track opens tall)", "View", "zoom track height tall selected", "arrange.autozoom", false,
      "Auto track zoom is on: the selected track opens tall", "Auto track zoom is off", [A](bool on) { A->setAutoZoom(on); });
  A->setAutoZoom(P.flag("arrange.autozoom"));
  // task RST-A: the tempo lane and the clock's format
  tog("view.tempoLane", "Tempo and time signature lane", "View", "tempo changes map bpm meter signature", "arrange.tempoLane", false,
      "Tempo lane: double-click to add a tempo change, drag the dots, right-click for time signatures.", "The tempo lane is hidden", [A](bool on) { A->setTempoLane(on); });
  A->setTempoLane(P.flag("arrange.tempoLane"));
  A->onTempoLane = [A, pp, ap](bool on) { if (pp->flag("arrange.tempoLane") != on) ap->frame().cmds.run("view.tempoLane"); else A->setTempoLane(on); };
  A->onClockFormat = [pp](const std::string& f) { pp->set("arrange.clock", Json(f)); };
  pp->observe([A, pp](const std::string& id) { if (id == "arrange.clock") A->setClockFormat(pp->text(id)); });
  A->setClockFormat(P.text("arrange.clock"));
  // task RST-A: what the Master lane shows, its lines and its height
  P.define("arrange.master", Json(std::string("loud")));
  P.define("arrange.masterBeats", Json(true));
  P.define("arrange.masterScale", Json(1.0));
  A->setMasterView(ui::MasterMap::fromKey(P.text("arrange.master")), P.flag("arrange.masterBeats"));
  A->setMasterScale((float)P.number("arrange.masterScale"));
  A->onMasterLook = [A, pp] {
    pp->set("arrange.master", Json(std::string(ui::MasterMap::key(A->master.view))));
    pp->set("arrange.masterBeats", Json(A->master.beats));
    pp->set("arrange.masterScale", Json((double)A->masterScale()));
  };
  C("arrange.addTempo", "Add a tempo change at the playhead", "Edit", "tempo bpm change", [ap] {
      if (!songOf(*ap)) return needSong(*ap);
      ap->arrangement()->addTempoChange(ap->arrangement()->snapBeat(ap->arrangement()->beatNow(), false));
    });
  C("arrange.skip", "Skip the loop range when playing (on or off)", "Transport", "skip part leave out jump", [ap] {
      song::Song* S = songOf(*ap);
      if (!S) return needSong(*ap);
      ui::ArrangeScreen* a = ap->arrangement();
      if (S->skipB > S->skipA) return a->setSkip(0, 0);
      if (!(S->loopB > S->loopA)) { a->window()->notify("Draw a loop range in the ruler first", 0); return; }
      const double x0 = S->loopA, x1 = S->loopB;
      if (S->loopOn) a->toggleLoop();
      a->setSkip(x0, x1);
    });
  // task WLP: the Controls menu over the track headers
  tog("hdr.picture", "Show header picture", "View", "controls track header icon", "arrange.hdr.picture", true, "Track pictures are shown",
      "Track pictures are hidden", [A](bool on) { A->setHdr(ui::ArrangeScreen::HdrPicture, on); });
  tog("hdr.volume", "Show header volume", "View", "controls track header fader", "arrange.hdr.volume", true, "Track volumes are shown",
      "Track volumes are hidden", [A](bool on) { A->setHdr(ui::ArrangeScreen::HdrVolume, on); });
  tog("hdr.pan", "Show header pan", "View", "controls track header", "arrange.hdr.pan", true, "Track pans are shown", "Track pans are hidden",
      [A](bool on) { A->setHdr(ui::ArrangeScreen::HdrPan, on); });
  tog("hdr.buttons", "Show header button row", "View", "controls track header automation lanes read", "arrange.hdr.buttons", true,
      "The track buttons are shown", "The track buttons are hidden (shorter tracks)", [A](bool on) { A->setHdr(ui::ArrangeScreen::HdrButtons, on); });
  // task RST-A: the Track controls window's layouts; the four switches above follow the normal one
  P.define("arrange.hdr.layout", Json());
  {
    static const char* const keys[] = {"arrange.hdr.picture", "arrange.hdr.volume", "arrange.hdr.pan", "arrange.hdr.buttons"};
    if (const Json j = P.get("arrange.hdr.layout"); !j.isNull()) A->loadHdr(j);
    else for (int i = 0; i < ui::ArrangeScreen::HdrCount; ++i) A->setHdr(i, P.flag(keys[i]));
    auto follow = [A, pp] { for (int i = 0; i < ui::ArrangeScreen::HdrCount; ++i) if (pp->flag(keys[i]) != A->hdrShow[i]) pp->set(keys[i], Json(A->hdrShow[i])); };
    follow();
    A->onHdrLayout = [A, pp, follow] {
      pp->set("arrange.hdr.layout", A->hdr.json());
      follow();
    };
  }
  C("hdr.window", "Track controls: arrange the parts of every track", "View", "customise header layout compact per track buttons drag", [A, ap] {
    // from its row in Settings: Settings closes, the window opens (never a second click that shuts it)
    if (ui::View* top = ap->ui().topLayer(); top && top->winId == "settings") {
      ap->ui().closeLayer(top);
      if (A->hdrWindow()) return;
    }
    A->toggleHdrWindow();
  });
  C("hdr.reset", "Track controls: back to the default layout", "View", "header layout reset standard", [A, ap] {
    A->hdrReset();
    ap->ui().notify("Track controls are back to the default layout", 1);
  });

  // ---- CPU per track and device (the engine's status costs, measured when the window opens and on Measure)
  C("view.cpuPer", "CPU per track and device", "View", "cpu cost track device performance", [ap] { openCpuPer(*ap); });

  // ---- the Quality switch for the whole song: one undo step
  auto quality = [ap](const std::string& q) {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    const size_t before = S->history().undoSteps().size();
    S->setSongKey("sq", Value::str(q));
    for (int t = 0; t < (int)S->tracks.size(); ++t)
      S->editTrack(t, "Quality", [&](Value& tv) {
        bool ch = false;
        if (tv.get("inst").isObj()) { tv = fm::objWith(tv, fm::key("inst"), fm::objWith(tv.get("inst"), fm::key("quality"), Value::str(q))); ch = true; }
        Value F = tv.get("fx");
        if (F.size()) {
          std::vector<Value> xs;
          for (size_t i = 0; i < F.size(); ++i) xs.push_back(F.at(i).isObj() ? fm::objWith(F.at(i), fm::key("q"), Value::str(q)) : F.at(i));
          tv = fm::objWith(tv, fm::key("fx"), fm::makeArr(std::move(xs)));
          ch = true;
        }
        return ch;
      });
    S->squashSince(before, q == "clean" ? "High quality everywhere" : "High quality off everywhere");
    ap->arrangement()->edited(true);
    ap->ui().notify(q == "clean" ? "High quality everywhere in this song. One undo puts it back." : "High quality off everywhere in this song. One undo puts it back.", 1);
  };
  C("sq.cleanAll", "High quality everywhere in this song", "Edit", "quality clean oversampling", [quality] { quality("clean"); });
  C("sq.classicAll", "High quality off everywhere in this song", "Edit", "quality classic light fast", [quality] { quality("classic"); });

  // ---- timing of the selected channel: its first Sample Delay moves; without one it is added at the start of the chain
  auto nudge = [ap](double d, bool reset) {
    song::Song* S = songOf(*ap);
    ui::ArrangeScreen* a = ap->arrangement();
    if (!S) return needSong(*ap);
    const int t = a->selTrack;
    Value tv = S->trackValue(t);
    if (tv.isNull()) return;
    double v = reset ? 0 : fm::scene::timingMs(tv) + d;
    if (std::string(tv.get("kind").str()) == "return" && v < 0) { ap->ui().notify("A return can only be played later: its sound comes from the sends.", 2); return; }
    S->editTrack(t, "Sample Delay", [&](Value& x) { return setTiming(x, v); });
    a->edited(true);
    char b[96];
    std::snprintf(b, sizeof b, ": Sample Delay %s", dev::delayText(fm::scene::timingMs(S->trackValue(t)), false).c_str());
    ap->ui().notify(S->tracks[t].name + b, 0);
  };
  C("lt.nudgeEarly", "Nudge selected channel earlier (1 ms)", "Mixer", "nudge early timing delay", [nudge] { nudge(-1, false); });
  C("lt.nudgeLate", "Nudge selected channel later (1 ms)", "Mixer", "nudge late timing delay", [nudge] { nudge(1, false); });
  C("lt.nudgeReset", "Nudge reset for the selected channel", "Mixer", "nudge reset timing", [nudge] { nudge(0, true); });

  // ---- device A/B (Proxima Centauri, Quasar: the instrument; Black Hole: the effect) and the Abduction pull
  auto ab = [ap](const std::string& preset, const std::string& fxType, const std::string& name, bool setB) {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    ui::ArrangeScreen* a = ap->arrangement();
    int t = -1, slot = -1;
    if (!fxType.empty()) { if (!fxSlot(S, a->selTrack, fxType, t, slot)) { ap->ui().notify("Add " + name + " to a track first", 2); return; } }
    else if ((t = instTrack(S, a->selTrack, preset)) < 0) { ap->ui().notify("Add " + name + " to a track first", 2); return; }
    bool noB = false;
    bool ok = editKnobs(S, t, slot, setB ? "Store state B" : "A/B", [&](Value& k) {
      if (setB) { k = fm::objWith(k, fm::key("b"), snapB(k)); return true; }
      if (!flipAB(k)) { noB = true; return false; }
      return true;
    });
    if (noB) { ap->ui().notify(name + ": press Set B first.", 2); return; }
    if (!ok) return;
    a->edited(true);
    ap->ui().notify(setB ? name + ": state B stored. Morph moves toward it, A/B jumps." : name + ": jumped to the other state", 0);
  };
  C("inst.acen.setB", "Proxima Centauri: store the knobs as state B", "Devices", "a b morph state", [ab] { ab("acen", "", "Proxima Centauri", true); });
  C("inst.acen.ab", "Proxima Centauri: jump between A and B", "Devices", "a b morph state", [ab] { ab("acen", "", "Proxima Centauri", false); });
  C("inst.quasar.setB", "Quasar: store the knobs as state B", "Devices", "a b morph state", [ab] { ab("quasar", "", "Quasar", true); });
  C("inst.quasar.ab", "Quasar: jump between A and B", "Devices", "a b morph state", [ab] { ab("quasar", "", "Quasar", false); });
  C("fx.blackHole.setB", "Black Hole: store the knobs as state B", "Devices", "a b morph state", [ab] { ab("", "bhole", "Black Hole", true); });
  C("fx.blackHole.ab", "Black Hole: jump between A and B", "Devices", "a b morph state", [ab] { ab("", "bhole", "Black Hole", false); });
  C("inst.acen.abduct", "Proxima Centauri: start or stop the Abduction pull", "Devices", "abduct pull", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    int t = instTrack(S, ap->arrangement()->selTrack, "acen");
    if (t < 0) { ap->ui().notify("Add Proxima Centauri to a track first", 2); return; }
    bool on = false;
    editKnobs(S, t, -1, "Abduction", [&](Value& k) { on = !(k.get("abd").isNum() && k.get("abd").num() != 0); k = fm::objWith(k, fm::key("abd"), Value::num(on ? 1 : 0)); return true; });
    ap->arrangement()->edited(true);
    ap->ui().notify(on ? "Proxima Centauri: the Abduction pull is on" : "Proxima Centauri: the Abduction pull let go", 0);
  });
  C("inst.acen.loadSample", "Proxima Centauri: load a sample as the isotope", "Devices", "sample isotope file", [ap] {
    song::Song* S = songOf(*ap);
    if (!S) return needSong(*ap);
    int t = instTrack(S, ap->arrangement()->selTrack, "acen");
    if (t < 0) { ap->ui().notify("Add Proxima Centauri to a track first", 2); return; }
    std::string tid = S->tracks[t].id;
    ap->host().openFileDialog([ap, tid](std::vector<std::string> paths) {
      song::Song* S = songOf(*ap);
      if (paths.empty() || !S) return;
      files::Pcm pcm;
      std::string err;
      int t = S->trackIndex(tid);
      if (t < 0 || !files::readAudio(paths[0], pcm, err)) { ap->ui().notify("Could not read that file. Try a WAV, FLAC or MP3.", 3); return; }
      std::string buf = S->addAudio(pcm.L, pcm.R, pcm.sr, err);
      if (buf.empty()) { ap->ui().notify(err, 3); return; }
      std::string nm = utf8::cut(fs::u8path(paths[0]).filename().string(), 80);
      editKnobs(S, t, -1, "Load an isotope sample", [&](Value& k) {
        k = fm::objWith(fm::objWith(fm::objWith(k, fm::key("buf"), Value::str(buf)), fm::key("sname"), Value::str(nm)), fm::key("iso"), Value::str("sample"));
        return true;
      });
      ap->arrangement()->edited(true);
      ap->ui().notify(nm + " is the isotope of Proxima Centauri.", 1);
    });
  });
  for (auto& r : kRenders) {
    std::string preset = r[1], name = r[2];
    C(r[0], (name + (preset == "acen" ? ": render the test note to a new audio track" : ": render a C4 note to a new audio track")).c_str(), "Devices",
      "render bounce test note audio", [ap, preset, name] {
        song::Song* S = songOf(*ap);
        if (!S) return needSong(*ap);
        int t = instTrack(S, ap->arrangement()->selTrack, preset);
        if (t < 0) { ap->ui().notify("Add " + name + " to a track first", 2); return; }
        renderTestNote(*ap, t, name);
      });
  }

  // ---- stems by group: the Export window with stems on, one file per group
  C("export.groupStems", "Export stems by group…", "File", "stems groups bounce", [ap, pp] {
    pp->set("export.stemsByGroup", Json(true));
    ap->fileServices().openExport(true);
  });

  installClips(app, C);
  timing::install(app, C);  // the tempo follows a clip, line up with the lead
}

}  // namespace fn::rest
