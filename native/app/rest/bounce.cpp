// Fortuan Native: Bounce, the one command that turns clips, a track or a group into audio. It does the work
// behind Bounce in place, Consolidate, Commit, Glue on audio and "MIDI clip to audio", which all keep their own entries. Audio clips in place are rendered here (clipfx::bounce);
// everything that needs the engine (instruments, track effects, groups) is a bounce of a part of the song
// (Song::sceneJsonPart), one after the other, and lands as one undo step.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>

#include "arrange/arrange.h"
#include "clipfx/panel.h"
#include "clipfx/tools.h"
#include "edits.h"
#include "files/audio.h"
#include "frame/frame.h"
#include "rest/rest_util.h"

namespace fn::rest {
namespace fs = std::filesystem;
using fm::Value;

namespace {

struct Item {  // one render
  song::Song::BouncePart part;
  double from = 0, to = 0, at = 0;
  std::string name, src;  // the clip's name; the track it came from
  files::Pcm pcm;
};
struct Run {
  std::vector<Item> items;
  size_t next = 0;
  BouncePlan plan;
  std::vector<std::string> muteClips;
};
bool gBusy = false;

std::string clipName(const song::Track& t, const song::Clip& c) { return c.name.empty() ? t.name : c.name; }

// silence after the last sound goes, but never the clip's own length
void trimTail(files::Pcm& p, double seconds) {
  const size_t keep = (size_t)std::llround(seconds * p.sr);
  size_t n = p.L.size();
  while (n > keep && std::fabs(p.L[n - 1]) < 1e-4f && (p.R.empty() || std::fabs(p.R[n - 1]) < 1e-4f)) --n;
  p.L.resize(n);
  if (!p.R.empty()) p.R.resize(n);
}

Value newTrack(const std::string& id, const std::string& name, const Value& src) {
  fm::ObjBuilder n;
  n.set(fm::key("id"), Value::str(id));
  n.set(fm::key("name"), Value::str(name));
  n.set(fm::key("kind"), Value::str("audio"));
  n.set(fm::key("color"), src.get("color").isStr() ? src.get("color") : Value::str("#4cc9f0"));
  if (src.get("grp").isStr()) n.set(fm::key("grp"), src.get("grp"));
  n.set(fm::key("vol"), Value::num(1));
  n.set(fm::key("pan"), Value::num(0));
  n.set(fm::key("fx"), fm::emptyArr());
  n.set(fm::key("clips"), fm::emptyArr());
  return n.build();
}

// the renders are there: tracks, clips and mutes in one undo step
void land(AppCore& app, Run& r) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!S) return;
  const BouncePlan& p = r.plan;
  std::vector<std::string> bufs;
  std::string err;
  for (Item& it : r.items) {
    bufs.push_back(S->addAudio(it.pcm.L, it.pcm.R, it.pcm.sr, err));
    if (bufs.back().empty()) { app.ui().notify("The bounce failed: " + err, 3); return; }
  }
  fm::Tx tx = S->store().begin(p.place ? "Paste as audio" : "Bounce");
  Value T = tx.root().get("tracks");
  std::vector<Value> ts;
  for (size_t i = 0; i < T.size(); ++i) ts.push_back(T.at(i));
  auto find = [&](const std::string& id) { for (size_t i = 0; i < ts.size(); ++i) if (std::string(ts[i].get("id").str()) == id) return (int)i; return -1; };
  
  auto muted = [](const Value& v) { return v.isBool() ? v.boolean() : v.num() != 0; };
  std::map<std::string, std::string> made;  // source track -> its new track
  std::vector<std::string> sel;
  for (size_t k = 0; k < r.items.size(); ++k) {
    Item& it = r.items[k];
    int ti = p.place && !p.dst.empty() ? find(p.dst) : -1;
    if (!p.newTrack && !p.place) ti = find(it.src);
    if (ti < 0) {
      const std::string key = p.place ? "" : it.src;
      if (auto m = made.find(key); m != made.end()) ti = find(m->second);
      else {
        int s = find(it.src), at = s < 0 ? (int)ts.size() : s + 1;
        const Value src = s < 0 ? Value() : ts[s];
        if (s >= 0 && src.get("kind").str() == "group") {  // below the group's last member
          std::vector<std::string> in{it.src};
          while (at < (int)ts.size() && std::find(in.begin(), in.end(), std::string(ts[at].get("grp").str())) != in.end()) in.push_back(std::string(ts[at++].get("id").str()));
        }
        const std::string id = "t" + fm::edits::newId();
        ts.insert(ts.begin() + at, newTrack(id, p.place ? it.name : (s < 0 ? it.name : std::string(src.get("name").str()) + " (audio)"), src));
        made[key] = id;
        ti = at;
      }
    }
    fm::ObjBuilder c;
    const std::string cid = fm::edits::newId();
    const double secs = (double)it.pcm.frames() / it.pcm.sr, len = secs * S->bpm / 60;
    c.set(fm::key("id"), Value::str(cid));
    c.set(fm::key("name"), Value::str(it.name));
    c.set(fm::key("start"), Value::num(std::max(0.0, it.at)));
    // in place it takes exactly the room it had; on a track of its own the tail may ring
    c.set(fm::key("len"), Value::num(p.newTrack || p.place ? len : it.to - it.from));
    c.set(fm::key("off"), Value::num(0));
    c.set(fm::key("buf"), Value::str(bufs[k]));
    c.set(fm::key("dur"), Value::num(secs));
    std::vector<Value> cl;
    Value C = ts[ti].get("clips");
    for (size_t i = 0; i < C.size(); ++i)
      if (p.newTrack || p.place || std::find(it.part.clips.begin(), it.part.clips.end(), std::string(C.at(i).get("id").str())) == it.part.clips.end()) cl.push_back(C.at(i));
    cl.push_back(c.build());
    ts[ti] = fm::objWith(ts[ti], fm::key("clips"), fm::makeArr(std::move(cl)));
    sel.push_back(cid);
  }
  if (p.newTrack) {
    if (!p.track.empty()) {
      if (int i = find(p.track); i >= 0) ts[i] = fm::objWith(ts[i], fm::key("mute"), Value::boolean(true));
    } else {
      for (Value& t : ts) {
        std::vector<Value> cl;
        Value C = t.get("clips");
        bool any = false;
        for (size_t i = 0; i < C.size(); ++i) {
          Value c = C.at(i);
          if (std::find(r.muteClips.begin(), r.muteClips.end(), std::string(c.get("id").str())) != r.muteClips.end() && !muted(c.get("mute"))) { c = fm::objWith(c, fm::key("mute"), Value::boolean(true)); any = true; }
          cl.push_back(c);
        }
        if (any) t = fm::objWith(t, fm::key("clips"), fm::makeArr(std::move(cl)));
      }
    }
  }
  tx.set({fm::Seg::key(fm::key("tracks"))}, fm::makeArr(std::move(ts)));
  tx.commit();
  A->edited(true);
  A->select(sel, false);
  app.ui().notify(p.place ? "Pasted as audio" : p.newTrack ? "Bounced to a new audio track; the original is muted" : "Bounced", 1);
}

void step(AppCore& app, std::shared_ptr<Run> r) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!A || !S) { gBusy = false; return; }
  if (r->next >= r->items.size()) { gBusy = false; land(app, *r); return; }
  Item& it = r->items[r->next];
  const std::string work = (fs::temp_directory_path() / "fortuan-render").string();
  std::error_code ec;
  fs::create_directories(work, ec);
  song::Engine::BounceJob j;
  j.scene = S->sceneJsonPart(48000, S->audioDir(), it.part);
  j.out = work + "/bounce-" + fm::edits::newId() + ".wav";
  j.from = it.from;
  j.to = it.to;
  j.tail = r->plan.newTrack || r->plan.place ? 4 : 0;
  j.rate = 48000;
  AppCore* ap = &app;
  const double secs = (it.to - it.from) * 60 / S->bpm;
  bouncePending(app, 1);
  A->engine().bounce(j, work, [ap, r, out = j.out, secs](bool ok, std::string res) {
    bouncePending(*ap, -1);
    Item& it = r->items[r->next];
    std::string err;
    const bool read = ok && files::readAudio(out, it.pcm, err);
    std::error_code ec;
    fs::remove(out, ec);
    if (!read) { gBusy = false; ap->ui().notify("The bounce failed: " + (ok ? err : res), 3); return; }
    trimTail(it.pcm, secs);
    ++r->next;
    step(*ap, r);
  });
}

}  // namespace

bool runBounce(AppCore& app, BouncePlan p) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = songOf(app);
  if (!S) { needSong(app); return false; }
  if (gBusy) { app.ui().notify("A bounce is still running", 2); return false; }
  auto r = std::make_shared<Run>();
  if (!p.track.empty()) {  // a whole track or group: one clip with everything on it
    const int ti = S->trackIndex(p.track);
    if (ti < 0) return false;
    p.newTrack = p.one = p.fx = true;
    Item it;
    it.name = it.src = p.track;
    it.name = S->tracks[ti].name;
    double a = 1e300, b = -1e300;
    std::vector<std::string> in{p.track};  // the group's tracks follow it
    for (auto& t : S->tracks) {
      if (t.id != p.track && std::find(in.begin(), in.end(), t.grp) == in.end()) continue;
      in.push_back(t.id);
      for (auto& c : t.clips) if (!c.mute) { a = std::min(a, c.start); b = std::max(b, c.start + c.len); }
    }
    if (!(b > a)) { app.ui().notify("Nothing to bounce: " + it.name + " has no clips", 1); return false; }
    if (S->tracks[ti].group) it.part.group = p.track; else it.part.tracks = {p.track};
    it.at = it.from = a;
    it.to = b;
    r->items.push_back(it);
  } else {
    struct C { int t; const song::Clip* c; };
    std::vector<C> cs;
    for (int t = 0; t < (int)S->tracks.size(); ++t)
      for (auto& c : S->tracks[t].clips) if (std::find(p.clips.begin(), p.clips.end(), c.id) != p.clips.end()) cs.push_back({t, &c});
    if (cs.empty()) { app.ui().notify("Select clips, or a track or group, to bounce", 0); return false; }
    std::stable_sort(cs.begin(), cs.end(), [](const C& a, const C& b) { return a.t != b.t ? a.t < b.t : a.c->start < b.c->start; });
    bool midi = false, env = false;
    double first = 1e300;
    for (auto& x : cs) { midi |= x.c->midi; env |= !x.c->env.empty(); first = std::min(first, x.c->start); }
    if (midi || p.fx) p.newTrack = !p.place;
    if (!p.newTrack && !p.place && !(p.one && env)) {  // audio clips in place: no engine needed
      auto fx = clipfx::lastInstalled().lock();
      if (!fx) return false;
      const size_t steps = S->store().undoSteps().size();
      int n = 0;
      std::map<int, std::vector<std::string>> by;
      for (auto& x : cs) by[x.t].push_back(x.c->id);
      for (auto& [t, ids] : by) n += clipfx::bounce(fx->model(), ids, fx->dir(), {p.one, p.level});
      S->squashSince(steps, "Bounce");
      if (n) A->edited(true);
      app.ui().notify(n ? (n == 1 ? "Bounced" : "Bounced " + std::to_string(n) + " clips") : "Nothing was bounced: the audio is missing", n ? 1 : 2);
      return n > 0;
    }
    for (size_t i = 0; i < cs.size(); ++i) {
      const song::Track& t = S->tracks[cs[i].t];
      const song::Clip& c = *cs[i].c;
      if (p.newTrack) r->muteClips.push_back(c.id);
      if (p.one && !r->items.empty() && r->items.back().src == t.id) {
        Item& it = r->items.back();
        it.part.clips.push_back(c.id);
        it.to = std::max(it.to, c.start + c.len);
        continue;
      }
      Item it;
      it.part.tracks = {t.id};
      it.part.clips = {c.id};
      it.part.fx = p.fx;
      it.from = c.start;
      it.to = c.start + c.len;
      it.at = p.place ? p.at + c.start - first : c.start;
      it.name = clipName(t, c);
      it.src = t.id;
      r->items.push_back(it);
    }
  }
  r->plan = p;
  gBusy = true;
  app.ui().notify("Bouncing…", 0);
  step(app, r);
  return true;
}

namespace {
class BounceSheet : public Sheet {
 public:
  BounceSheet(AppCore& app, std::vector<std::string> clips, std::string track, bool one) : Sheet("Bounce", 440), fApp(app) {
    song::Song* S = songOf(app);
    fP.clips = std::move(clips);
    fP.track = std::move(track);
    fP.one = one;
    int audio = 0, midi = 0;
    for (auto& t : S->tracks)
      for (auto& c : t.clips) if (std::find(fP.clips.begin(), fP.clips.end(), c.id) != fP.clips.end()) ++(c.midi ? midi : audio);
    fMidi = midi > 0;
    auto count = [](int n, const char* w) { return std::to_string(n) + " " + w + (n == 1 ? " clip" : " clips"); };
    std::string what = (audio ? count(audio, "audio") : "") + (audio && midi ? " and " : "") + (midi ? count(midi, "MIDI") : "") + " selected";
    if (!fP.track.empty()) {
      const song::Track& t = S->tracks[S->trackIndex(fP.track)];
      what = (t.group ? "The group " : "The whole track ") + t.name;
    }
    body->gap(10);
    body->add<ui::Label>(what, 2, ui::Label::Lab);
    if (fP.track.empty()) {
      View* r = body->add<View>();
      r->row().gap(6);
      fEach = r->add<ui::Button>("Bounce in place", [this] { fP.one = false; sync(); });
      fOne = r->add<ui::Button>("Consolidate", [this] { fP.one = true; sync(); });
      r = body->add<View>();
      r->row().gap(6);
      fLevel = r->add<ui::Button>("Include gain and fades", [this] { fP.level = !fP.level; sync(); });
      fNew = r->add<ui::Button>("On a new track", [this] { fP.newTrack = !fP.newTrack; if (!fP.newTrack) fP.fx = false; sync(); });
      fFx = r->add<ui::Button>("Track effects", [this] { fP.fx = !fP.fx; if (fP.fx) fP.newTrack = true; sync(); });
      fFx->tip = "Also bake in the track's effects, level and pan";
    }
    fInfo = body->add<ui::Label>("", 1, ui::Label::Mut);
    fInfo->lines(2);
    View* b = body->add<View>();
    b->row().gap(6).justify(2);
    b->add<ui::Button>("Cancel", [this] { close(); });
    b->add<ui::Button>("Bounce", [this] { go(); })->setOn(true);
    sync();
  }
  bool key(const KeyEvent& e) override {
    if (e.down && e.key == Key::Enter) { go(); return true; }
    return Sheet::key(e);
  }
  std::string describe() const override { return "Bounce window"; }

 private:
  void go() {
    AppCore* app = &fApp;
    BouncePlan p = fP;
    close();
    runBounce(*app, p);
  }
  void sync() {
    if (fMidi) fP.newTrack = true;  // audio cannot sit on the instrument's own track
    if (fEach) {
      fEach->setOn(!fP.one);
      fOne->setOn(fP.one);
      fLevel->setOn(fP.level || fP.one || fP.newTrack);
      fNew->setOn(fP.newTrack);
      fFx->setOn(fP.fx);
    }
    fInfo->setText(!fP.track.empty() ? "Everything on it, with effects and sends, becomes one audio clip on a new track. The original is muted."
                   : fP.newTrack     ? "The audio goes on a new track. The original clips stay and are muted."
                   : fP.one          ? "The clips of the track become one clip from the first start to the last end, with their devices, gain and fades."
                                     : "Each clip becomes new audio with its clip devices baked in. Right-click it to bring the original back.");
  }
  AppCore& fApp;
  BouncePlan fP;
  bool fMidi = false;
  ui::Button *fEach = nullptr, *fOne = nullptr, *fLevel = nullptr, *fNew = nullptr, *fFx = nullptr;
  ui::Label* fInfo = nullptr;
};
}  // namespace

void openBounce(AppCore& app, std::vector<std::string> clips, const std::string& track, bool one) {
  if (!songOf(app)) return needSong(app);
  openSheet(app, "bounce", std::make_unique<BounceSheet>(app, std::move(clips), track, one));
}

void installBounce(AppCore& app, Reg& C) {
  ui::ArrangeScreen* A = app.arrangement();
  AppCore* ap = &app;
  auto open = [ap](bool one) {
    song::Song* S = songOf(*ap);
    ui::ArrangeScreen* a = ap->arrangement();
    if (!S) return needSong(*ap);
    if (auto sel = a->selected(); !sel.empty()) return openBounce(*ap, sel, "", one);
    if (a->selTrack >= 0 && a->selTrack < (int)S->tracks.size() && !S->tracks[a->selTrack].bus) return openBounce(*ap, {}, S->tracks[a->selTrack].id);
    ap->ui().notify("Select clips, or a track or group, to bounce", 0);
  };
  C("clip.bounce", "Bounce in place…", "Edit", "render freeze bake audio clip devices midi group track", [open] { open(false); });
  C("clip.consolidate", "Consolidate…", "Edit", "join glue render one clip bounce", [open] { open(true); });
  if (auto* d = const_cast<frame::CommandDef*>(app.frame().cmds.find("clip.bounce")); d && d->key == Key::Unknown) { d->key = Key::B; d->mods = kPrimary; }
  if (auto fx = clipfx::lastInstalled().lock()) fx->onBounce = [ap](std::vector<std::string> ids, bool one) { openBounce(*ap, std::move(ids), "", one); };
  C("clip.dropToAudio", "Drop, copy or paste a MIDI clip on an audio track: it is bounced to audio", "Edit", "bounce midi audio render", [ap] {
    song::Song* S = songOf(*ap);
    ui::ArrangeScreen* a = ap->arrangement();
    if (!S) return needSong(*ap);
    BouncePlan p;
    int t, c;
    p.at = 1e300;
    for (auto& id : a->selected()) if (S->findClip(id, t, c) && S->tracks[t].clips[c].midi) { p.clips.push_back(id); p.at = std::min(p.at, S->tracks[t].clips[c].start); }
    if (p.clips.empty()) return ap->ui().notify("Select a MIDI clip to bounce; drag a MIDI clip onto an audio track to do the same.", 0);
    p.place = true;
    if (a->selTrack >= 0 && a->selTrack < (int)S->tracks.size() && S->tracks[a->selTrack].kind == "audio") p.dst = S->tracks[a->selTrack].id;
    runBounce(*ap, p);
  });
  C("edit.pasteAudio", "Paste as audio", "Edit", "paste bounce render midi audio", [ap] {
    song::Song* S = songOf(*ap);
    ui::ArrangeScreen* a = ap->arrangement();
    if (!S) return needSong(*ap);
    if (a->clipboard().empty()) return ap->ui().notify("Copy clips first", 0);
    BouncePlan p;
    int t, c;
    for (const Value& v : a->clipboard()) if (S->findClip(std::string(v.get("id").str()), t, c)) p.clips.push_back(std::string(v.get("id").str()));
    if (p.clips.empty()) return ap->ui().notify("The copied clips are gone from the song: copy them, do not cut them", 2);
    p.place = true;
    p.at = a->cursor();
    if (a->selTrack >= 0 && a->selTrack < (int)S->tracks.size() && S->tracks[a->selTrack].kind == "audio") p.dst = S->tracks[a->selTrack].id;
    runBounce(*ap, p);
  });
  A->onMidiOnAudio = [ap](const std::string& clipId, int dst, double beat) {
    song::Song* S = songOf(*ap);
    if (!S || dst < 0 || dst >= (int)S->tracks.size()) return;
    BouncePlan p;
    p.clips = {clipId};
    p.place = true;
    p.dst = S->tracks[dst].id;
    p.at = beat;
    runBounce(*ap, p);
  };
  A->onGlueAudio = [ap] {
    song::Song* S = songOf(*ap);
    BouncePlan p;
    p.one = true;
    int t, c;
    std::map<int, int> per;
    for (auto& id : ap->arrangement()->selected()) if (S->findClip(id, t, c) && !S->tracks[t].clips[c].midi) { p.clips.push_back(id); ++per[t]; }
    // tracks with one clip have nothing to join
    p.clips.erase(std::remove_if(p.clips.begin(), p.clips.end(), [&](const std::string& id) { S->findClip(id, t, c); return per[t] < 2; }), p.clips.end());
    return !p.clips.empty() && runBounce(*ap, p);
  };
  auto clipMenu = A->clipMenuExtra;
  A->clipMenuExtra = [ap, clipMenu](const std::string& id, std::vector<ui::MenuItem>& items) {
    if (clipMenu) clipMenu(id, items);  // audio clips: Bounce in place… and Consolidate… are among the clip devices' entries
    song::Song* S = songOf(*ap);
    int t, c;
    if (!S || !S->findClip(id, t, c) || !S->tracks[t].clips[c].midi) return;
    ui::MenuItem m;
    m.label = "Bounce…";
    m.shortcut = "⌘B";
    m.run = [ap, id] { auto s = ap->arrangement()->selected(); openBounce(*ap, s.empty() ? std::vector<std::string>{id} : s, ""); };
    items.push_back(m);
  };
  A->trackMenuExtra = [ap](int ti, std::vector<ui::MenuItem>& items) {
    song::Song* S = songOf(*ap);
    if (!S || S->tracks[ti].bus) return;
    ui::MenuItem m;
    m.label = S->tracks[ti].group ? "Bounce the group…" : "Bounce the track…";
    m.run = [ap, id = S->tracks[ti].id] { openBounce(*ap, {}, id); };
    items.push_back(m);
  };
}

}  // namespace fn::rest
