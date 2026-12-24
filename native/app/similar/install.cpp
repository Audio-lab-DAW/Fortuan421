// Fortuan Native: similar sounds, wired into the app (see install.h).
#include "similar/install.h"

#include <algorithm>

#include "core/app_core.h"
#include "core/ui/resources.h"
#include "devices/dock.h"
#include "devices/drum_pads.h"
#include "devices/song_link.h"
#include "files/audio.h"
#include "song/song.h"

namespace fn::sim {

namespace {
constexpr double kHearAfter = 0.28;  // the engine has the new sound by then
constexpr double kHearFor = 0.3;
constexpr size_t kListRows = 10;
}  // namespace

SimilarFeature::SimilarFeature(AppCore& app, frame::AppFrame& f)
    : book(f.prefs.dir().empty() ? "" : f.prefs.dir() + "/similar.json"), listener(app, book), swap(app, book, listener), fApp(app) {
  setHidden(true);
  if (auto* b = res::find("similar/prints.json")) book.readBuiltIn(std::string_view((const char*)b->data, b->size));
  book.load();
  listener.later = [this](double s) {
    fPump = now() + s;
    wakeAt(fPump);
  };
  listener.onHeard = [this] {  // kept for the next start, a little later and not after every single render
    if (fSave < 0) { fSave = now() + 5; wakeAt(fSave); }
  };
  swap.say = [this](const std::string& text, int kind) { fApp.ui().notify("similar", text, kind, {}, kind >= 2 ? 6 : 4); };
  swap.hear = [this](const std::string& track, int pitch) {
    ui::ArrangeScreen* A = fApp.arrangement();
    if (fNote.sounding && A) A->engine().note(fNote.track, false, fNote.pitch, 0);
    fNote = Note{track, pitch, now() + kHearAfter, now() + kHearAfter + kHearFor, false};
    wakeAt(fNote.on);
  };
  swap.hearAudio = [this](const std::string& buf) {
    ui::ArrangeScreen* A = fApp.arrangement();
    song::Song* S = A ? A->song() : nullptr;
    if (!S) return;
    files::Pcm a;
    std::string err;
    if (!files::readAudio(S->wavPath(buf), a, err) || a.L.empty()) return;
    const size_t most = (size_t)(4 * a.sr);  // its beginning says what it is
    if (a.L.size() > most) { a.L.resize(most); if (!a.R.empty()) a.R.resize(most); }
    float top = 0;
    for (auto* ch : {&a.L, &a.R}) for (float v : *ch) top = std::max(top, std::fabs(v));
    A->engine().previewStop();
    A->engine().preview(a.L, a.R, a.sr, top > 0.9f ? 0.8f * 0.9f / top : 0.8f);
  };
}

SimilarFeature::~SimilarFeature() { close(); }

void SimilarFeature::close() {
  listener.forget();
  if (book.dirty()) book.save();
}

void SimilarFeature::wake(double t) {
  ui::ArrangeScreen* A = fApp.arrangement();
  if (fNote.pitch >= 0 && A) {
    if (!fNote.sounding && t >= fNote.on - 1e-3) {
      if (!A->playing()) { A->engine().note(fNote.track, true, fNote.pitch, 0.9f); fNote.sounding = true; }
      else fNote.pitch = -1;
    }
    if (fNote.sounding && t >= fNote.off - 1e-3) {
      A->engine().note(fNote.track, false, fNote.pitch, 0);
      fNote = Note();
    }
    if (fNote.pitch >= 0) wakeAt(fNote.sounding ? fNote.off : fNote.on);
  }
  if (fPump >= 0 && t >= fPump - 1e-3) { fPump = -1; listener.pump(); }
  else if (fPump >= 0) wakeAt(fPump);
  if (fSave >= 0 && t >= fSave - 1e-3) { fSave = -1; if (book.dirty()) book.save(); }
  else if (fSave >= 0) wakeAt(fSave);
}

int SimilarFeature::selectedPad() {
  dev::DevicesDock* dock = fApp.devicesDock();
  if (!dock || !swap.isKit()) return -1;
  if (dev::DevicePanel* p = dock->instPanel()) return dev::pads::selected(p->state());
  const fm::Value v = dock->instNow().get("psel");
  return v.isNum() ? std::clamp((int)v.num(), 0, 15) : 0;
}

// what a swap without a place works on, by what the lower panel shows: its Clip tab = the selected audio clips; its
// devices = the track's instrument (a Drum kit: its pads). A track without an instrument: the selected audio clips.
std::vector<Target> SimilarFeature::targets(bool* kit, std::string* why) {
  if (kit) *kit = false;
  std::vector<Target> ts;
  dev::DevicesDock* dock = fApp.devicesDock();
  if (dock && dock->clipShown()) {
    ts = swap.clips();
    if (!ts.empty()) return ts;
  }
  if (swap.isKit()) {
    if (kit) *kit = true;
    ts = swap.pads();
    if (ts.empty() && why) *why = "Every pad of this kit is locked or empty";
    return ts;
  }
  Target t;
  if (swap.instTarget(t, nullptr)) { ts.push_back(t); return ts; }
  ts = swap.clips();
  if (ts.empty() && why) *why = "Select a track with an instrument, or an audio clip, first";
  return ts;
}

bool SimilarFeature::canRun() {
  std::string why;
  return !targets(nullptr, &why).empty();
}

void SimilarFeature::run(int dir) {
  std::string why;
  const std::vector<Target> ts = targets(nullptr, &why);
  if (ts.empty()) { swap.say(why.empty() ? "Select a track with an instrument, or an audio clip, first" : why, 2); return; }
  swap.step(ts, dir);
}

void SimilarFeature::runFirst() {
  std::string why;
  const std::vector<Target> ts = targets(nullptr, &why);
  if (ts.empty()) { swap.say(why.empty() ? "Select a track with an instrument, or an audio clip, first" : why, 2); return; }
  swap.first(ts);
}

void SimilarFeature::runKeep() {
  std::string why;
  const std::vector<Target> ts = targets(nullptr, &why);
  if (ts.empty()) { swap.say(why.empty() ? "Select a track with an instrument, or an audio clip, first" : why, 2); return; }
  swap.keep(ts);
}

bool SimilarFeature::padLocked() {
  const int pad = selectedPad();
  return pad >= 0 && swap.locked(pad);
}

void SimilarFeature::runPad(int what) {
  const int pad = selectedPad();
  if (pad < 0) { swap.say("Select a track with a Drum kit first", 2); return; }
  Target t;
  t.kind = Target::Pad;
  t.pad = pad;
  if (what == 2) {
    const bool on = !swap.locked(pad);
    swap.lock(pad, on);
    swap.say(on ? "This pad is locked: swapping all pads leaves it alone" : "This pad is unlocked", 1);
  } else if (what == 0) swap.first({t});
  else swap.step({t}, what);
}

std::vector<ui::MenuItem> SimilarFeature::menuFor(const std::vector<Target>& ts, int pad, bool kit) {
  std::vector<ui::MenuItem> items;
  if (ts.empty() && pad < 0) return items;
  const bool many = ts.size() > 1;
  auto add = [&](const std::string& label, std::function<void()> run, const std::string& tip, bool disabled = false) {
    ui::MenuItem m{label, std::move(run)};
    m.tip = tip;
    m.disabled = disabled;
    items.push_back(std::move(m));
  };
  if (pad >= 0) {
    Target t;
    t.kind = Target::Pad;
    t.pad = pad;
    const std::string first = swap.firstName(t);
    add("Next similar sound", [this, t] { swap.step({t}, 1); }, "Swap this pad for the next sound that is like its first sound");
    add("Previous similar sound", [this, t] { swap.step({t}, -1); }, "One step back towards the pad's first sound");
    add(first.empty() ? "Back to the first sound" : "Back to the first sound: " + first, [this, t] { swap.first({t}); }, "The sound this pad had before the swaps", first.empty());
    add("Keep this as the first sound", [this, t] { swap.keep({t}); }, "Similar sounds are counted from the sound the pad has now");
    ui::MenuItem lock{"Lock this pad", [this, pad] { swap.lock(pad, !swap.locked(pad)); }};
    lock.check = true;
    lock.checked = swap.locked(pad);
    lock.tip = "A locked pad keeps its sound when all pads are swapped";
    items.push_back(std::move(lock));
    bool pending = false;
    const std::vector<Shown> rows = swap.list(t, kListRows, &pending);
    if (!rows.empty() || pending) {
      ui::MenuItem head{pending && rows.empty() ? "Fortuan is listening to the sounds, open this again in a moment" : "Most similar"};
      head.head = true;
      items.push_back(std::move(head));
      for (auto& r : rows) {
        ui::MenuItem m{r.name, [this, t, key = r.key] { swap.choose(t, key); }};
        m.sub = (r.from.empty() ? "" : r.from + " \xC2\xB7 ") + std::to_string((int)std::lround(r.score * 100)) + "% alike";
        m.check = true;
        m.checked = r.now;
        items.push_back(std::move(m));
      }
    }
    items.push_back({"-", {}});
  }
  if (kit || pad >= 0) {
    add("Swap all pads for similar sounds", [this] { swap.step(swap.pads(), 1); }, "Every pad that is not locked gets the next sound like its first sound: a new kit of the same kind");
    add("All pads one step back", [this] { swap.step(swap.pads(), -1); }, "Every pad that is not locked goes one step back towards its first sound");
    add("All pads back to their first sounds", [this] { swap.first(swap.pads()); }, "The kit as it was before the swaps (locked pads stay)");
    if (pad < 0) add("Keep this kit as the first sounds", [this] { swap.keep(swap.pads()); }, "Similar sounds are counted from the sounds the pads have now");
    return items;
  }
  const Target t0 = ts[0];
  const std::string first = many ? std::string() : swap.firstName(t0);
  add("Next similar sound", [this, ts] { swap.step(ts, 1); }, "Swap for the next sound that is like the first sound");
  add("Previous similar sound", [this, ts] { swap.step(ts, -1); }, "One step back towards the first sound");
  add(first.empty() ? "Back to the first sound" : "Back to the first sound: " + first, [this, ts] { swap.first(ts); }, "The sound from before the swaps",
      !many && first.empty());
  add("Keep this as the first sound", [this, ts] { swap.keep(ts); }, "Similar sounds are counted from the sound of now");
  if (!many) {
    bool pending = false;
    const std::vector<Shown> rows = swap.list(t0, kListRows, &pending);
    if (!rows.empty() || pending) {
      ui::MenuItem head{pending && rows.empty() ? "Fortuan is listening to the sounds, open this again in a moment" : "Most similar"};
      head.head = true;
      items.push_back(std::move(head));
      for (auto& r : rows) {
        ui::MenuItem m{r.name, [this, t0, key = r.key] { swap.choose(t0, key); }};
        m.sub = (r.from.empty() ? "" : r.from + " \xC2\xB7 ") + std::to_string((int)std::lround(r.score * 100)) + "% alike";
        m.check = true;
        m.checked = r.now;
        items.push_back(std::move(m));
      }
    }
  }
  return items;
}

std::vector<ui::MenuItem> SimilarFeature::clipItems(const std::vector<std::string>& ids) {
  std::vector<Target> ts;
  song::Song* S = fApp.arrangement() ? fApp.arrangement()->song() : nullptr;
  for (auto& id : ids) {
    int t = 0, c = 0;
    if (!S || !S->findClip(id, t, c) || S->tracks[(size_t)t].clips[(size_t)c].buf.empty()) continue;
    Target x;
    x.kind = Target::Clip;
    x.clip = id;
    ts.push_back(x);
  }
  return menuFor(ts, -1, false);
}

void SimilarFeature::fromDock(const std::string& what, int dir, SkPoint at) {
  auto padOf = [&](size_t from) { return std::clamp(std::atoi(what.c_str() + from), 0, 15); };
  if (what.rfind("padmenu:", 0) == 0) {
    ui::openMenu(fApp.ui(), menuFor({}, padOf(8), true), at);
    return;
  }
  if (what.rfind("pad:", 0) == 0) {
    Target t;
    t.kind = Target::Pad;
    t.pad = padOf(4);
    swap.step({t}, dir);
    return;
  }
  // the button in the preset pill: a kit swaps all its pads, a Sampler its sample, every other instrument its preset
  std::vector<Target> ts;
  const bool kit = swap.isKit();
  std::string why;
  if (kit) ts = swap.pads();
  else { Target t; if (swap.instTarget(t, &why)) ts.push_back(t); }
  if (what == "menu") {
    auto items = menuFor(ts, -1, kit);
    if (!items.empty()) ui::openMenu(fApp.ui(), std::move(items), at);
    return;
  }
  if (ts.empty()) { swap.say(kit ? "Every pad of this kit is locked or empty" : why, 2); return; }
  swap.step(ts, dir);
}

SimilarFeature* installSimilar(AppCore& app, frame::AppFrame& f, ui::Window& w) {
  if (!w.root()) return nullptr;
  auto* s = w.root()->add<SimilarFeature>(app, f);
  auto C = [&f](const char* id, const char* title, std::function<void()> run, const char* kw, std::function<bool()> checked = {}) {
    frame::CommandDef d;
    d.id = id;
    d.title = title;
    d.group = "Devices";
    d.run = std::move(run);
    d.keywords = kw;
    d.checked = std::move(checked);
    f.cmds.add(std::move(d));
  };
  const char* kw = "similar sound swap alike replace sample preset drum pad kit";
  C("similar.next", "Swap for the Next Similar Sound", [s] { s->run(1); }, kw);
  C("similar.prev", "Swap Back to the Previous Similar Sound", [s] { s->run(-1); }, kw);
  C("similar.first", "Back to the First Sound", [s] { s->runFirst(); }, "similar sound swap reference original return");
  C("similar.keep", "Keep This as the First Sound", [s] { s->runKeep(); }, "similar sound swap reference save");
  C("similar.pad.next", "Drum Kit: Swap the Selected Pad for a Similar Sound", [s] { s->runPad(1); }, kw);
  C("similar.pad.prev", "Drum Kit: Selected Pad One Similar Sound Back", [s] { s->runPad(-1); }, kw);
  C("similar.pad.first", "Drum Kit: Selected Pad Back to Its First Sound", [s] { s->runPad(0); }, kw);
  C("similar.pad.lock", "Drum Kit: Lock the Selected Pad for Similar Swaps", [s] { s->runPad(2); }, "similar sound swap lock pad keep", [s] { return s->padLocked(); });
  if (dev::DevicesDock* dock = app.devicesDock())
    dock->onSimilar = [s](const std::string& what, int dir, SkPoint at) { s->fromDock(what, dir, at); };
  return s;
}

}  // namespace fn::sim
