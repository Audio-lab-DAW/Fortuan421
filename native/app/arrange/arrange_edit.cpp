// Fortuan Native (task NUI stage 7): arrangement editing. Clip select / move / copy, Logic-style edges (upper half of a
// side edge = repeat, lower half = resize), repeats drawn as one clip, fades, scissors, glue, right-drag marquee,
// multi-delete, track groups (fold, drag in and out), archive, automation lanes (pencil, dots, trim, live value line,
// lane ✕ = remove or archive), clip envelopes and their menu, warp markers, loop drawing on the ruler.
// Every change goes through the song's edit history (song/edit.cpp); a drag is one undo step from press to release.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <functional>
#include <thread>

#include "arrange/arrange.h"
#include "ai/audio.h"
#include "arrange/warp_bar.h"
#include "arrange/draw_util.h"
#include "mixer/mixer.h"
#include "pianoroll/piano_roll.h"
#include "song/shape.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathEffect.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/effects/SkGradientShader.h"
#include "include/core/SkRRect.h"

namespace fn::ui {

namespace {
constexpr float kEdge = 6;     // the side-edge grab width (points)
constexpr float kFadeW = 9;    // the fade dots' grab size
SkRRect rr(const SkRect& r, float k) { return SkRRect::MakeRectXY(r, k, k); }
SkPath tri(SkPoint a, SkPoint b, SkPoint c) {
  SkPath p;
  p.moveTo(a);
  p.lineTo(b);
  p.lineTo(c);
  p.close();
  return p;
}

std::vector<song::Pt> simplify(const std::vector<song::Pt>& p, double tol) { return song::simplifyPts(p, tol); }
double valueAt(const std::vector<song::Pt>& p, double b, double def) { return song::ptsAt(p, b, def); }
double laneDef(const std::string& k) {
  if (k == "vol" || k.size() > 4 && k.compare(k.size() - 4, 4, ":vol") == 0) return 0.75;
  if (k == "pan" || k.size() > 4 && k.compare(k.size() - 4, 4, ":pan") == 0) return 0.5;
  return k == "cut" ? 1 : 0;
}
std::string pct(double v) { char t[16]; std::snprintf(t, sizeof t, "%d%%", (int)std::lround(v * 100)); return t; }
}  // namespace

// ============================================================================================ screen: commands

void ArrangeScreen::setTool(Tool t) {
  tool = t;
  if (fToolBtn) fToolBtn->setOn(t == Tool::Scissors);
  if (t != Tool::Warp) warpClip.clear();
  if (fWarpBar) fWarpBar->sync();
  if (fClipBar) fClipBar->sync();
  if (fTimeline) fTimeline->invalidate();
  frameStateChanged();
}

void ArrangeScreen::select(const std::vector<std::string>& ids, bool add) {
  if (!add) sel.clear();
  for (const std::string& id : ids) sel.insert(id);
  // a repeat selects its whole chain (block move)
  if (fSong) {
    std::set<std::string> chains;
    for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (sel.count(c.id) && !c.rg.empty()) chains.insert(c.rg);
    for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (!c.rg.empty() && chains.count(c.rg)) sel.insert(c.id);
  }
  fTimeline->invalidate();
  if (fClipBar) fClipBar->sync();
  if (fWarpBar) fWarpBar->sync();
}

double ArrangeScreen::snapStep() const {
  if (snap == "Off") return 0;
  if (snap == "1 bar") return 4;
  if (snap == "1/2") return 2;
  if (snap == "1/4") return 1;
  if (snap == "1/8") return 0.5;
  if (snap == "1/32") return 0.125;
  double s = 0.25;
  while (s * fV.ppb < 5 && s < 16) s *= 2;  // never finer than the eye can hit
  return s;
}
double ArrangeScreen::snapBeat(double b, bool free) const {
  double s = snapStep();
  if (free || s <= 0) return b;
  if (s >= 4 && fSong && !fSong->sigs.flat()) return fSong->sigs.nearestBar(b);
  return std::round(b / s) * s;
}

void ArrangeScreen::refreshButtons() {
  if (!fSong) return;
  fUndoBtn->setEnabled(fSong->canUndo());
  fRedoBtn->setEnabled(fSong->canRedo());
  fUndoBtn->tip = fSong->canUndo() ? "Undo " + fSong->undoLabel() + " (Cmd/Ctrl+Z)" : "Nothing to undo";
  fRedoBtn->tip = fSong->canRedo() ? "Redo " + fSong->redoLabel() + " (Shift+Cmd/Ctrl+Z)" : "Nothing to redo";
  fArchBtn->setText(fSong->arch.empty() ? "Archive" : "Archive (" + std::to_string(fSong->arch.size()) + ")");
  fName->setText((fSong->dirty() ? "• " : "") + fSong->name);
  frameStateChanged();
}

void ArrangeScreen::edited(bool reload) {
  if (!fSong) return;
  // drop selected clips that are gone
  for (auto it = sel.begin(); it != sel.end();) { int a, b; it = fSong->findClip(*it, a, b) ? std::next(it) : sel.erase(it); }
  selTrack = std::clamp(selTrack, 0, std::max(0, (int)fSong->tracks.size() - 1));
  updateRows();
  songChanged(reload);
  fTempo->setValue(tempoShown(fBeat));
  fLoopBtn->setOn(fSong->loopOn);
  fMixer->songChanged();
  if (fClipBar) fClipBar->sync();
  if (fWarpBar) fWarpBar->sync();
}

void ArrangeScreen::liveEdited() {
  // a drag step: only the timeline redraws (rows when a clip changes track); the rest follows on release
  updateRows();
  fTimeline->invalidate();
}

void ArrangeScreen::autoChanged() {
  if (!fSong) return;
  refreshButtons();
  fTimeline->invalidate();
  fHeaders->invalidate();
  pushAuto();
  updateLiveValues(fBeat);
}

double ArrangeScreen::laneRest(const song::Lane& L) const {
  if (L.param && fSong)
    if (const song::Knob k = song::findKnob(fSong->value().get("tracks"), L.key.substr(2))) return k.base();
  return laneDef(L.key);
}

// the engine gets a new list only when it says something new. A knob that left the list (its lane is off or gone, its modulator
// removed) goes to its own value; a send that was closed until now needs its connection, so the scene loads again.
void ArrangeScreen::pushAuto(bool fresh) {
  if (!fSong || (!fresh && fEngine->loading())) return;  // a load brings its own list
  if (!fresh)
    for (const std::string& l : fSong->sendLinks())
      if (!fLinks.count(l)) { reloadEngine(); return; }
  std::vector<std::string> pids;
  song::Song::AutoArgs a;
  a.pids = &pids;
  if (fRec.active) { a.held = fRec.id; a.heldV = fRec.last; }
  std::string l = fSong->autoListJson(a), rest;
  if (!fresh) {
    const fm::Value T = fSong->value().get("tracks");
    for (const std::string& id : fAutoPids) {
      if (std::find(pids.begin(), pids.end(), id) != pids.end()) continue;
      const song::Knob k = song::findKnob(T, id);
      if (!k) continue;
      std::string e = song::knobParam(k, fRec.active && fRec.id == id ? fRec.last : k.base(), fSong->liveGain(k.ti));
      if (!e.empty()) rest += (rest.empty() ? "" : ",") + e;
    }
  }
  fAutoPids = std::move(pids);
  if (!fresh && rest.empty() && l == fAutoText) return;
  fAutoText = l;
  fEngine->setAuto(l, rest.empty() ? rest : "[" + rest + "]");
}

// a knob in the hand, heard now
void ArrangeScreen::sendKnob(const song::Knob& k, double n) {
  if (std::find(fAutoPids.begin(), fAutoPids.end(), k.pid) != fAutoPids.end()) {
    char b[32];
    std::snprintf(b, sizeof b, ",\"b\":%.6g}", n);
    fEngine->autoBase("{" + song::knobAddress(k) + b);
    return;
  }
  std::string e = song::knobParam(k, n, fSong->liveGain(k.ti));
  if (!e.empty()) fEngine->params("[" + e + "]");
}

bool ArrangeScreen::knobOwned(const std::string& pid) const {
  if (!fSong) return false;
  if (playing() && autoRec != AutoRec::Off) return true;
  auto it = fSong->pauto.find(pid);
  return (it != fSong->pauto.end() && !it->second.empty()) || std::find(fAutoPids.begin(), fAutoPids.end(), pid) != fAutoPids.end();
}

ArrangeScreen::KnobLook ArrangeScreen::knobLook(const std::string& pid) const {
  KnobLook o;
  if (!fSong) return o;
  auto it = fSong->pauto.find(pid);
  if (it != fSong->pauto.end() && !it->second.empty()) {
    o.lane = true;
    o.on = !fSong->value().get("pautoOff").get(pid).isBool();
    o.v = song::ptsAt(it->second, fBeat, 0);
  }
  const int ti = fSong->trackIndex(song::pidTrack(pid));
  if (ti >= 0) o.mod = song::modReach(fSong->value().get("tracks").at((size_t)ti), pid, fBeat);
  if (!playing()) o.mod.live = false;
  return o;
}

bool ArrangeScreen::showKnobLane(const std::string& pid) {
  if (!fSong) return false;
  const int ti = fSong->trackIndex(song::pidTrack(pid));
  if (ti < 0 || !song::findKnob(fSong->value().get("tracks"), pid)) return false;
  const std::string key = "p:" + pid;
  if (fSong->showLane(ti, key, true)) edited(false);
  selectTrack(ti);
  const auto& L = fSong->tracks[ti].lanes;
  for (size_t l = 0; l < L.size(); ++l) {
    if (L[l].key != key) continue;
    const float top = laneTop(ti, (int)l), h = fTimeline->frame().height();
    if (h > 0 && (top < fV.y0 || top + fV.laneH > fV.y0 + h)) fV.y0 = std::clamp(top - h / 2, 0.f, std::max(0.f, contentHeight() - h));
  }
  viewChanged();
  return true;
}

bool ArrangeScreen::showLastKnob() { return !fLastKnob.empty() && showKnobLane(fLastKnob); }

void ArrangeScreen::knobLaneOff(const std::string& pid, bool off) {
  if (!fSong || !fSong->setLaneOff(fSong->trackIndex(song::pidTrack(pid)), "p:" + pid, off)) return;
  edited(false);
  autoChanged();
}

void ArrangeScreen::modsEdited(int track, fm::Value v, bool done) {
  if (!fSong) return;
  if (!done) { fSong->setTrackDevices(track, "mods", std::move(v), true); pushAuto(); return; }
  fSong->endGesture();
  edited(false);
}

std::vector<MenuItem> ArrangeScreen::laneItems(int ti) {
  std::vector<MenuItem> out;
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return out;
  std::set<std::string> shown;
  for (const song::Lane& l : fSong->tracks[ti].lanes) shown.insert(l.key);
  MenuItem sends;
  sends.label = "Sends";
  std::string dev;  // one submenu per device, in chain order
  int devFx = -2;
  for (const song::Knob& k : song::knobsOf(fSong->value().get("tracks"), ti)) {
    MenuItem m;
    const std::string key = "p:" + k.pid;
    m.label = k.label;
    m.check = true;
    m.checked = shown.count(key) > 0;
    auto pts = fSong->pauto.find(k.pid);
    if (pts != fSong->pauto.end() && !pts->second.empty() && !m.checked) m.shortcut = "drawn";  // hidden, but it has a line
    m.run = [this, ti, key, pid = k.pid, on = !m.checked] {
      if (on) showKnobLane(pid);
      else if (fSong->showLane(ti, key, false)) edited(false);
    };
    if (k.kind == song::Knob::Vol || k.kind == song::Knob::Pan) { out.push_back(m); continue; }
    if (k.kind == song::Knob::Send) { m.label = k.label.substr(std::string("Send to ").size()); sends.kids.push_back(m); continue; }
    const std::string id = k.pid.substr(0, k.pid.rfind(':'));
    if (id != dev) {
      if (devFx == -2 && !sends.kids.empty()) out.push_back(sends);
      dev = id;
      devFx = k.fx;
      MenuItem d;
      d.label = k.device;
      out.push_back(d);
    }
    out.back().kids.push_back(m);
  }
  if (devFx == -2 && !sends.kids.empty()) out.push_back(sends);
  return out;
}

void ArrangeScreen::updateLiveValues(double beat, bool numbers) {
  if (!fSong) return;
  for (size_t i = 0; i < fSong->tracks.size(); ++i) {
    const song::Track& t = fSong->tracks[i];
    for (size_t l = 0; l < t.lanes.size(); ++l) {
      const song::Lane& L = t.lanes[l];
      std::string k = t.id + "|" + L.key;
      double v = -1;
      if (L.param) {
        auto it = fSong->pauto.find(L.key.substr(2));
        if (it != fSong->pauto.end() && !it->second.empty()) v = valueAt(it->second, beat, 0);
      } else {
        for (const song::Clip& c : t.clips)
          if (beat >= c.start && beat < c.start + c.len) {
            auto e = c.env.find(L.key);
            if (e != c.env.end() && !e->second.empty()) v = valueAt(e->second, beat - c.start, laneDef(L.key));
          }
      }
      auto it = liveValues.find(k);
      if (v < 0) { if (it != liveValues.end()) { liveValues.erase(it); fLiveDirty.insert({(int)i, (int)l}); } continue; }
      if (it == liveValues.end() || std::fabs(it->second - v) > 0.004) { liveValues[k] = v; fLiveDirty.insert({(int)i, (int)l}); }
    }
  }
  if (!numbers) return;
  for (auto [t, l] : fLiveDirty)
    if (t < (int)fSong->tracks.size() && l < (int)fSong->tracks[t].lanes.size()) fHeaders->liveChanged(t, l);
  fLiveDirty.clear();
}

bool ArrangeScreen::undo() {
  if (!fSong || !fSong->undo()) return false;
  fTimeline->dropPictures();
  edited(true);
  return true;
}
bool ArrangeScreen::redo() {
  if (!fSong || !fSong->redo()) return false;
  fTimeline->dropPictures();
  edited(true);
  return true;
}
bool ArrangeScreen::save(std::string* errOut) {
  if (!fSong) return false;
  std::string err;
  bool ok = fSong->save("", err);
  if (errOut) *errOut = err;
  if (window()) window()->notify(ok ? "Saved " + fSong->path : "Could not save: " + err, ok ? 0 : 3);
  refreshButtons();
  return ok;
}

void ArrangeScreen::deleteSelection() {
  if (!fSong || sel.empty()) return;
  if (fSong->deleteClips(selected())) { sel.clear(); edited(); }
}
void ArrangeScreen::duplicateSelection() {
  if (!fSong || sel.empty()) return;
  auto ids = fSong->duplicateClips(selected());
  if (!ids.empty()) { select(ids, false); edited(); }
}
void ArrangeScreen::splitAtPlayhead() {
  if (!fSong) return;
  std::vector<std::string> ids = selected();
  if (ids.empty() && selTrack < (int)fSong->tracks.size())  // nothing selected: the clips of the current track
    for (const song::Clip& c : fSong->tracks[selTrack].clips) ids.push_back(c.id);
  if (fSong->splitClips(ids, fCursor > 0 ? fCursor : fBeat)) edited();
}
void ArrangeScreen::glueSelection() {
  if (!fSong || sel.size() < 2) return;
  if (fSong->glueClips(selected())) { edited(); }
  else if (window()) window()->notify("Only MIDI clips, or audio pieces of one recording laid end to end, can be glued", 1);
}
void ArrangeScreen::copySelection(bool cut) {
  if (!fSong || sel.empty()) return;
  double first;
  int ft;
  fClipboard = fSong->copyClips(selected(), first, ft);
  fClipboardRows.clear();
  for (const fm::Value& v : fClipboard) fClipboardRows.push_back((int)v.get("_t").num() - ft);
  if (cut) deleteSelection();
}
void ArrangeScreen::paste() {
  if (!fSong || fClipboard.empty()) return;
  auto ids = fSong->pasteClips(fClipboard, fClipboardRows, snapBeat(fCursor, false), selTrack);
  select(ids, false);
  edited();
}
void ArrangeScreen::selectAll() {
  if (!fSong) return;
  std::vector<std::string> ids;
  for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) ids.push_back(c.id);
  select(ids, false);
}

void ArrangeScreen::archiveMenu(SkPoint at) {
  if (!fSong || !window()) return;
  std::vector<MenuItem> items;
  if (fSong->arch.empty()) { MenuItem m; m.label = "Nothing archived"; m.disabled = true; items.push_back(m); }
  for (const song::ArchEntry& e : fSong->arch) {
    MenuItem m;
    m.label = (e.kind == "auto" ? "Automation: " : "") + e.label;
    std::string id = e.id;
    MenuItem back; back.label = "Bring back"; back.run = [this, id] { if (fSong->restoreArchive(id)) edited(); };
    MenuItem del; del.label = "Delete for good"; del.danger = true; del.run = [this, id] { if (fSong->dropArchive(id)) edited(false); };
    m.kids = {back, del};
    items.push_back(m);
  }
  if (fSong->arch.size() > 1) {
    items.push_back({"-"});
    MenuItem all; all.label = "Bring all back";
    all.run = [this] { std::vector<std::string> ids; for (auto& e : fSong->arch) ids.push_back(e.id); for (auto& id : ids) fSong->restoreArchive(id); edited(); };
    items.push_back(all);
  }
  openMenu(*window(), items, at);
}

std::vector<int> ArrangeScreen::severalTracks(int ti) const {
  std::vector<int> v;
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || trackSel.size() < 2 || !trackSel.count(fSong->tracks[ti].id)) return v;
  for (size_t i = 0; i < fSong->tracks.size(); ++i) if (trackSel.count(fSong->tracks[i].id)) v.push_back((int)i);
  return v.size() > 1 ? v : std::vector<int>{};
}

void ArrangeScreen::setTrackSel(std::set<std::string> ids) {
  if (ids == trackSel) return;
  trackSel = std::move(ids);
  fHeaders->invalidate();
}

void ArrangeScreen::emptyMenu(SkPoint at) {
  if (fSong && window() && emptyMenuFill) openMenu(*window(), emptyMenuFill(), at);
}

void ArrangeScreen::trackMenu(int ti, SkPoint at, double beat, bool single) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || !window()) return;
  const song::Track& t = fSong->tracks[ti];
  if (beat < 0) beat = fCursor;
  TrackMenu tm;
  if (trackMenuFill) tm = trackMenuFill(ti, beat, single, at);
  std::vector<MenuItem> items = std::move(tm.top);
  if (!tm.several) {
    // what the native app added to the web app's menu
    auto laneItem = [&](const std::string& label, const std::string& key) {
      MenuItem m;
      m.label = label;
      m.check = true;
      for (const song::Lane& l : t.lanes) if (l.key == key) m.checked = true;
      bool on = !m.checked;
      m.run = [this, ti, key, on] { if (fSong->showLane(ti, key, on)) edited(false); };
      return m;
    };
    MenuItem lanes;
    lanes.label = "Automation lanes";
    lanes.kids = laneItems(ti);
    for (MenuItem m : {MenuItem{"-"}, laneItem("Clip envelope: Volume", "vol"), laneItem("Clip envelope: Pan", "pan"),
                       laneItem("Clip envelope: Filter cutoff", "cut"), laneItem("Clip envelope: Resonance", "res")}) lanes.kids.push_back(m);
    if (!items.empty()) items.push_back({"-"});
    items.push_back(lanes);
    if (fPiano) {  // stage 10b: takes, the chord lane row (step clips and following the chords stand further up)
      std::vector<MenuItem> more;
      fPiano->trackMenuMore(ti, more);
      for (MenuItem& m : more)
        if (std::none_of(items.begin(), items.end(), [&](const MenuItem& o) { return o.label == m.label; })) items.push_back(std::move(m));
    }
  }
  if (!tm.end.empty()) items.push_back({"-"});
  for (MenuItem& m : tm.end) items.push_back(std::move(m));
  openMenu(*window(), items, at);
}

void ArrangeScreen::clipMenu(const std::string& id, SkPoint at) {
  int ti, ci;
  if (!fSong || !fSong->findClip(id, ti, ci) || !window()) return;
  if (!sel.count(id)) select({id}, false);
  const song::Clip& c = fSong->tracks[ti].clips[ci];
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, const std::string& sc = "", bool danger = false) {
    MenuItem m; m.label = l; m.run = std::move(f); m.shortcut = sc; m.danger = danger; items.push_back(m);
  };
  if (c.midi) { std::string cid = id; add("Open in piano roll", [this, cid] { openPianoRoll(cid); }, "P"); items.push_back({"-"}); }
  add("Split at playhead", [this] { splitAtPlayhead(); }, "⌘E");
  add("Duplicate", [this] { duplicateSelection(); }, "⌘D");
  if (sel.size() == 1 && c.midi) {
    std::string cid0 = id;
    add("Copy to the Clips view", [this, cid0] { toSlot(cid0); });
    add("Park in the loop dock", [this, cid0] { toDock(cid0); });
  }
  if (sel.size() > 1) add("Glue", [this] { glueSelection(); }, "⌘J");
  add(c.mute ? "Unmute" : "Mute", [this] { if (fSong->muteClips(selected())) edited(); });
  if (!c.rg.empty()) add("Make all repeats separate clips", [this] { if (fSong->unchainClips(selected())) edited(); });
  if (fSong->loopB > fSong->loopA) add("Crop to the loop range", [this] { if (fSong->cropClips(selected(), fSong->loopA, fSong->loopB)) edited(); });
  if (!c.midi) {
    items.push_back({"-"});
    std::string cid = id;
    MenuItem wm; wm.label = "Warp";
    { MenuItem o; o.label = "Warp on"; o.check = true; o.checked = c.warpOn; o.run = [this, cid, on = !c.warpOn] { if (fSong->setWarp(cid, on, nullptr, false)) edited(); }; wm.kids.push_back(o); }
    wm.kids.push_back({"-"});
    for (auto [m, l] : std::vector<std::pair<std::string, std::string>>{{"", "Smooth"}, {"beats", "Beats"}, {"pitch", "Re-Pitch"}, {"cx", "Complex"}}) {
      MenuItem o; o.label = l; o.check = true; o.checked = c.warpOn && (c.warpMode == m || (m.empty() && c.warpMode == "smooth"));
      o.run = [this, cid, m = m] { if (fSong->setWarpMode(cid, m)) edited(); };
      wm.kids.push_back(o);
    }
    items.push_back(wm);
    add("Split at hits", [this, cid] { if (fSong->splitAtHits(cid, 0.5)) edited(); else if (window()) window()->notify("No clear hits found in this clip", 1); });
    if (c.fi > 0 || c.fo > 0) add("Remove fades", [this, cid] { if (fSong->setFades(cid, 0, 0, false)) edited(); });
  }
  items.push_back({"-"});
  MenuItem env; env.label = "Envelopes";
  const song::Track& t = fSong->tracks[ti];
  for (auto [k, l] : std::vector<std::pair<std::string, std::string>>{{"vol", "Volume"}, {"pan", "Pan"}, {"cut", "Filter cutoff"}, {"res", "Resonance"}}) {
    MenuItem m; m.label = l; m.check = true;
    for (const song::Lane& x : t.lanes) if (x.key == k) m.checked = true;
    std::string key = k;
    bool on = !m.checked;
    m.run = [this, ti, key, on] { if (fSong->showLane(ti, key, on)) edited(false); };
    env.kids.push_back(m);
  }
  items.push_back(env);
  if (fPiano) fPiano->clipMenuMore(id, items);  // stage 10b: step clips, takes
  if (clipMenuExtra) clipMenuExtra(id, items);
  items.push_back({"-"});
  add(sel.size() > 1 ? "Delete clips" : "Delete", [this] { deleteSelection(); }, "⌫", true);
  openMenu(*window(), items, at);
}

void ArrangeScreen::laneMenu(int ti, int li, SkPoint at) {
  if (!fSong || !window()) return;
  const song::Lane L = fSong->tracks[ti].lanes[li];
  std::vector<MenuItem> items;
  // the commands work on the lane's points: a parameter lane's, or every clip envelope of that key on the track
  auto each = [this, ti, L](const char* label, std::function<std::vector<song::Pt>(std::vector<song::Pt>, double)> f) {
    return [this, ti, L, label, f] {
      const song::Track& t = fSong->tracks[ti];
      if (L.param) {
        auto it = fSong->pauto.find(L.key.substr(2));
        if (it == fSong->pauto.end()) return;
        double end = it->second.empty() ? 0 : it->second.back().b;
        fSong->setPoints(ti, L.key, "", f(it->second, end), false, label);
      } else {
        std::vector<std::pair<std::string, std::vector<song::Pt>>> todo;
        for (const song::Clip& c : t.clips) { auto e = c.env.find(L.key); if (e != c.env.end()) todo.push_back({c.id, f(e->second, c.len)}); }
        for (size_t i = 0; i < todo.size(); ++i) { fSong->setPoints(ti, L.key, todo[i].first, todo[i].second, i > 0, label); }
        fSong->endGesture();
      }
      autoChanged();
    };
  };
  auto add = [&](const char* l, std::function<void()> f, bool danger = false) { MenuItem m; m.label = l; m.run = std::move(f); m.danger = danger; items.push_back(m); };
  add("Automation editor…", [this, ti, li] {
    std::string cid;
    for (const std::string& id : sel) { int a, b; if (fSong->findClip(id, a, b) && a == ti) { cid = id; break; } }
    if (!fSong->tracks[ti].lanes[li].param && cid.empty())
      for (const song::Clip& c : fSong->tracks[ti].clips) if (c.env.count(fSong->tracks[ti].lanes[li].key)) { cid = c.id; break; }
    openAutoEditor(ti, li, cid);
  });
  items.push_back({"-"});
  add("Simplify", each("Simplify", [](std::vector<song::Pt> p, double) { return simplify(p, 0.02); }));
  add("Reverse", each("Reverse", [](std::vector<song::Pt> p, double end) {
        for (auto& q : p) { q.b = end - q.b; q.c = -q.c; }
        std::reverse(p.begin(), p.end());
        return p; }));
  add("Flip", each("Flip", [](std::vector<song::Pt> p, double) { for (auto& q : p) q.v = 1 - q.v; return p; }));
  add("Reset", each("Reset", [d = laneRest(L)](std::vector<song::Pt> p, double end) {
        song::Pt a; a.b = 0; a.v = d;
        (void)p; (void)end;
        return std::vector<song::Pt>{a}; }));
  items.push_back({"-"});
  add(L.off ? "Turn on" : "Bypass", [this, ti, L] { if (fSong->setLaneOff(ti, L.key, !L.off)) { edited(false); autoChanged(); } });
  { MenuItem m; m.label = "Add a lane"; m.kids = laneItems(ti); items.push_back(m); }
  add("Hide lane (keeps the automation)", [this, ti, L] { if (fSong->showLane(ti, L.key, false)) edited(false); });
  items.push_back({"-"});
  add("Archive automation", [this, ti, L] { if (fSong->removeLane(ti, L.key, true)) { edited(false); autoChanged(); } });
  add("Remove automation", [this, ti, L] { if (fSong->removeLane(ti, L.key, false)) { edited(false); autoChanged(); } }, true);
  openMenu(*window(), items, at);
}

void ArrangeScreen::shapeMenu(int ti, int li, const std::string& clipId, int seg, SkPoint at) {
  if (!fSong || !window()) return;
  const song::Lane L = fSong->tracks[ti].lanes[li];
  const std::vector<song::Pt>* cur = fSong->lanePoints(ti, L.key, clipId);
  if (!cur || seg < 0 || seg + 1 >= (int)cur->size()) return;
  const song::Pt p0 = (*cur)[seg];
  auto set = [this, ti, L, clipId, seg](std::string s, double c, const char* label) {
    return [=] {
      const std::vector<song::Pt>* now = fSong->lanePoints(ti, L.key, clipId);
      if (!now || seg + 1 >= (int)now->size()) return;
      std::vector<song::Pt> q = *now;
      q[seg].s = s;
      q[seg].c = std::clamp(c, -1.0, 1.0);
      fSong->setPoints(ti, L.key, clipId, q, false, label);
      autoChanged();
    };
  };
  std::vector<MenuItem> items;
  auto add = [&](const char* l, const std::string& s, double c, bool checked) {
    MenuItem m; m.label = l; m.check = true; m.checked = checked; m.run = set(s, c, "Shape"); items.push_back(m);
  };
  const bool plain = p0.s.empty();
  add("Line", "", 0, plain && p0.c == 0);
  add("Curve, slow start", "", 0.6, plain && p0.c > 0);
  add("Curve, fast start", "", -0.6, plain && p0.c < 0);
  add("Hold", "h", 0, p0.s == "h");
  add("S-curve", "sc", 0, p0.s == "sc");
  add("Stairs", "st", 0, p0.s == "st");
  add("Sine", "sn", 0, p0.s == "sn");
  add("Pulse", "pu", 0, p0.s == "pu");
  if (p0.s == "st" || p0.s == "sn" || p0.s == "pu" || p0.s == "sc") {
    items.push_back({"-"});
    MenuItem more; more.label = p0.s == "sc" ? "Steeper" : "More"; more.run = set(p0.s, p0.c + 2 / 7.0, "Shape"); items.push_back(more);
    MenuItem fewer; fewer.label = p0.s == "sc" ? "Softer" : "Fewer"; fewer.run = set(p0.s, p0.c - 2 / 7.0, "Shape"); items.push_back(fewer);
  }
  items.push_back({"-"});
  MenuItem ed; ed.label = "Automation editor…"; ed.run = [this, ti, li, clipId] { openAutoEditor(ti, li, clipId); }; items.push_back(ed);
  openMenu(*window(), items, at);
}

void ArrangeScreen::laneRemoveAsk(int ti, int li, SkPoint at) {
  if (!fSong || !window()) return;
  const song::Lane L = fSong->tracks[ti].lanes[li];
  bool empty = true;
  if (L.param) { auto it = fSong->pauto.find(L.key.substr(2)); empty = it == fSong->pauto.end() || it->second.empty(); }
  else for (const song::Clip& c : fSong->tracks[ti].clips) if (c.env.count(L.key)) empty = false;
  if (empty) { if (fSong->removeLane(ti, L.key, false)) edited(false); return; }  // an empty lane just closes
  std::vector<MenuItem> items;
  MenuItem a; a.label = "Archive automation"; a.run = [this, ti, L] { if (fSong->removeLane(ti, L.key, true)) { edited(false); autoChanged(); } };
  MenuItem r; r.label = "Remove automation"; r.danger = true; r.run = [this, ti, L] { if (fSong->removeLane(ti, L.key, false)) { edited(false); autoChanged(); } };
  MenuItem c; c.label = "Cancel"; c.run = [] {};
  items = {a, r, {"-"}, c};
  openMenu(*window(), items, at);
}

// ============================================================================================ timeline: drawing

SkRect ArrTimeline::clipRect(int ti, int ci) const {
  const song::Clip& k = fS->fSong->tracks[ti].clips[ci];
  float y = fS->fRowY[ti] - fS->fV.y0, h = fS->rowHeight(ti);
  return SkRect::MakeLTRB(xOf(k.start) + 0.5f, y + 1.5f, xOf(k.start + k.len) - 0.5f, y + h - 1.5f);
}

void ArrTimeline::drawClip(SkCanvas* c, const Ctx& x, int ti, int ci, float y, float h) {
  const Theme& th = x.th;
  const song::Track& t = fS->fSong->tracks[ti];
  const song::Clip& k = t.clips[ci];
  ++clipsDrawn;
  SkRect r = SkRect::MakeLTRB(xOf(k.start) + 0.5f, y + 1.5f, xOf(k.start + k.len) - 0.5f, y + h - 1.5f);
  const bool dim = t.mute || k.mute, seld = fS->sel.count(k.id) > 0;
  // repeats: one clip made of repeats; the first whole one is the template, later ones are a little dimmer
  bool later = false, lastOfChain = false;
  int chainN = 0;
  if (!k.rg.empty()) {
    double first = k.start, last = k.start;
    for (const song::Clip& o : t.clips) if (o.rg == k.rg) { ++chainN; first = std::min(first, o.start); last = std::max(last, o.start); }
    later = k.start > first + 1e-6;
    lastOfChain = k.start >= last - 1e-6;
    if (later) r.fLeft -= 0.5f;  // seams touch
  }
  // task WLP2: the web's clip: the track colour as a deep tinted body, the name in a light tint of the colour on top
  SkColor base = dim ? th.panel2 : t.color;
  float bodyA = dim ? 0.8f : (seld ? 0.62f : 0.46f) * (later ? 0.9f : 1.f);
  c->drawRRect(rr(r, 4), fillP(mix(base, 0xff1e2023, bodyA)));
  SkRect top = SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + 15);
  c->save();
  c->clipRRect(rr(r, 4), true);
  if (seld) c->drawRect(top, fillP(withAlpha(mix(base, 0xffffffff, 0.5f), 0.55f)));
  const SkColor nameInk = dim ? th.mut : seld ? 0xff101114 : mix(base, 0xffffffff, 0.38f);
  if (r.width() > 24 && !later) {
    c->save();
    c->clipRect(top.makeInset(3, 0));
    std::string nm = k.name;
    textAt(c, x, nm, r.left() + 5, r.top() + 11.5f, 11, nameInk, false, true);
    c->restore();
  }
  if (lastOfChain && chainN > 1 && r.width() > 30) {
    std::string n = "×" + std::to_string(chainN);
    textAt(c, x, n, r.right() - textW(x, n, 9.5f) - 4, r.top() + 11.5f, 9.5f, nameInk, false, true);
  }
  SkRect body = SkRect::MakeLTRB(r.left(), r.top() + 16, r.right(), r.bottom() - 3);
  if (body.height() > 3 && r.width() > 2 && !fS->latencyActive()) {   // Latency: no waveform / note pictures
    sk_sp<SkPicture> pic = picture(ti, ci, th);
    SkMatrix m = SkMatrix::Translate(xOf(k.start), body.top());
    m.preScale((float)fS->fV.ppb, body.height());
    c->save();
    c->clipRect(body);
    c->drawPicture(pic, &m, nullptr);
    c->restore();
  }
  // fades (audio): a shaded corner triangle each side
  if (!k.midi && (k.fi > 0 || k.fo > 0)) {
    SkPaint fp = fillP(withAlpha(0xff000000, 0.35f));
    SkPaint fl = lineP(withAlpha(0xffffffff, 0.7f), 1);
    fl.setAntiAlias(true);
    if (k.fi > 0) {
      float fx = xOf(k.start + k.fi);
      SkPath p = tri({r.left(), body.top()}, {fx, body.top()}, {r.left(), r.bottom()});
      c->drawPath(p, fp);
      c->drawLine(r.left(), r.bottom(), fx, body.top(), fl);
    }
    if (k.fo > 0) {
      float fx = xOf(k.start + k.len - k.fo);
      SkPath p = tri({fx, body.top()}, {r.right(), body.top()}, {r.right(), r.bottom()});
      c->drawPath(p, fp);
      c->drawLine(fx, body.top(), r.right(), r.bottom(), fl);
    }
  }
  // warp markers (audio clips with warp on); the clip under the warp tool shows the web's warp view (warp_bar_draw.cpp)
  if (!k.midi) drawWarp(c, x, k, r, top);
  if (!k.midi && fS->clipDecor) fS->clipDecor(c, k.id, body, xOf(k.start), (float)fS->fV.ppb);  // task NGP clipfx: the gain line
  c->restore();
  // later repeats: a small notch on the seam
  if (later) c->drawRect(SkRect::MakeXYWH(r.left() - 0.5f, r.top(), 1, 5), fillP(withAlpha(0xff000000, 0.6f)));
  c->drawRRect(rr(r, 4), [&] { SkPaint p = lineP(seld ? 0xfff1f2f5 : withAlpha(mix(base, 0xffffffff, 0.75f), dim ? 0.5f : 0.85f)); p.setAntiAlias(true); return p; }());
  // the hovered edge says what it does: dotted upper half = repeat, plain lower half = resize; fade dots on audio
  if (fHover.clipId == k.id && fS->tool == ArrangeScreen::Tool::Pointer) {
    SkPaint hint = lineP(withAlpha(0xffffffff, 0.85f), 1.5f);
    float ex = fHover.zone == ArrHit::ResizeL ? r.left() + 1 : r.right() - 1;
    if (fHover.zone == ArrHit::Repeat) {
      SkPaint d = hint;
      const SkScalar iv[] = {2, 2};
      d.setPathEffect(SkDashPathEffect::Make(iv, 0));
      c->drawLine(r.right() - 1, r.top(), r.right() - 1, r.centerY(), d);
      textAt(c, x, "↻", r.right() + 2, r.top() + 10, 10, th.ink);
    } else if (fHover.zone == ArrHit::ResizeR || fHover.zone == ArrHit::ResizeL) {
      c->drawLine(ex, r.centerY(), ex, r.bottom(), hint);
    }
    if (!k.midi && r.width() > 3 * kFadeW) {
      c->drawCircle(xOf(k.start + k.fi) + 10, r.top() + 5, 3, fillP(fHover.zone == ArrHit::FadeIn ? th.ink : withAlpha(th.ink, 0.6f)));
      c->drawCircle(xOf(k.start + k.len - k.fo) - 10, r.top() + 5, 3, fillP(fHover.zone == ArrHit::FadeOut ? th.ink : withAlpha(th.ink, 0.6f)));
    }
  }
}

void ArrTimeline::drawLane(SkCanvas* c, const Ctx& x, int ti, int li, float y, float h, double b0, double b1) {
  const Theme& th = x.th;
  const song::Track& t = fS->fSong->tracks[ti];
  const song::Lane& L = t.lanes[li];
  SkRect clip = c->getLocalClipBounds();
  c->drawRect(SkRect::MakeLTRB(clip.left(), y, clip.right(), y + h), fillP(withAlpha(th.chrome, 0.55f)));
  SkColor col = L.off ? th.dis : mix(t.color, 0xffffffff, 0.75f);
  SkPaint line = lineP(col, 1.5f);
  line.setAntiAlias(true);
  auto drawPts = [&](const std::vector<song::Pt>& p, double origin, double lo, double hi, bool) {
    if (p.empty()) return;
    const double a = std::max(lo, b0 - 1), b = std::min(hi, b1 + 1);
    if (b <= a) return;
    SkPath path;
    path.moveTo(xOf(a), laneY(song::ptsAt(p, a - origin, p[0].v), y, h));
    if (origin + p[0].b > a) path.lineTo(xOf(std::min(b, origin + p[0].b)), laneY(p[0].v, y, h));
    for (size_t i = 0; i + 1 < p.size(); ++i) {
      const double sa = origin + p[i].b, sb = origin + p[i + 1].b;
      if (sb < a) continue;
      if (sa > b) break;
      if (p[i].s.empty() && p[i].c == 0) { path.lineTo(xOf(sa), laneY(p[i].v, y, h)); path.lineTo(xOf(sb), laneY(p[i + 1].v, y, h)); continue; }
      if (p[i].s == "h" || p[i].s == "st" || p[i].s == "pu") {  // stepped: the baked corners
        for (const song::Pt& q : song::bake({p[i], p[i + 1]})) path.lineTo(xOf(origin + q.b), laneY(q.v, y, h));
        continue;
      }
      const float px = xOf(sb) - xOf(sa);
      const int n = std::clamp((int)(px / 2), 2, p[i].s == "sn" ? 2000 : 400);
      for (int k = 0; k <= n; ++k) {
        double t = (double)k / n;
        path.lineTo(xOf(sa + (sb - sa) * t), laneY(p[i].v + (p[i + 1].v - p[i].v) * song::segF(t, p[i]), y, h));
      }
    }
    if (origin + p.back().b < b) path.lineTo(xOf(b), laneY(p.back().v, y, h));
    c->drawPath(path, line);
    if (h > 18)
      for (size_t i = 0; i < p.size(); ++i) {
        double pb = origin + p[i].b;
        if (pb < lo - 1e-9 || pb > hi + 1e-9 || pb < b0 - 1 || pb > b1 + 1) continue;
        c->drawCircle(xOf(pb), laneY(p[i].v, y, h), 2.6f, fillP(col));
      }
  };
  if (L.param) {
    auto it = fS->fSong->pauto.find(L.key.substr(2));
    if (it != fS->fSong->pauto.end()) drawPts(it->second, 0, 0, 1e9, false);
    else {  // no dots yet: a dashed line at the knob's own value
      SkPaint d = lineP(withAlpha(col, 0.35f));
      const SkScalar iv[] = {3, 3};
      d.setPathEffect(SkDashPathEffect::Make(iv, 0));
      const float vy = laneY(fS->laneRest(L), y, h);
      c->drawLine(clip.left(), vy, clip.right(), vy, d);
      textAt(c, x, "Draw here", xOf(std::max(b0, 0.0)) + 8, y + h / 2 + 4, 10, th.mut);
    }
  } else {
    for (const song::Clip& k : t.clips) {
      if (k.start + k.len < b0 || k.start > b1) continue;
      SkRect r = SkRect::MakeLTRB(xOf(k.start), y + 1, xOf(k.start + k.len), y + h - 1);
      c->drawRect(r, fillP(withAlpha(t.color, 0.08f)));
      c->save();
      c->clipRect(r);
      auto e = k.env.find(L.key);
      if (e != k.env.end()) {
        bool off = k.envOff.count(L.key) > 0;
        SkColor keep = line.getColor();
        if (off) line.setColor(th.dis);
        drawPts(e->second, k.start, k.start, k.start + k.len, true);
        line.setColor(keep);
      } else {
        SkPaint d = lineP(withAlpha(col, 0.35f));
        const SkScalar iv[] = {3, 3};
        d.setPathEffect(SkDashPathEffect::Make(iv, 0));
        float vy = laneY(laneDef(L.key), y, h);
        c->drawLine(r.left(), vy, r.right(), vy, d);
      }
      c->restore();
    }
  }
  c->drawLine(clip.left(), std::floor(y + h) - 0.5f, clip.right(), std::floor(y + h) - 0.5f, lineP(withAlpha(th.line, 0.5f)));
}

// ============================================================================================ timeline: input

ArrHit ArrTimeline::hitAt(SkPoint p) const {
  ArrHit h;
  song::Song* S = fS->fSong.get();
  if (!S) return h;
  int lane = -1;
  int ti = fS->trackAtY(p.y() + fS->fV.y0, &lane);
  if (ti < 0 || ti >= (int)S->tracks.size()) return h;
  h.track = ti;
  if (lane >= 0) {
    h.zone = ArrHit::Lane;
    h.lane = lane;
    const double b = beatAt(p.x());
    for (size_t j = 0; j < S->tracks[ti].clips.size(); ++j) {
      const song::Clip& c = S->tracks[ti].clips[j];
      if (b >= c.start && b < c.start + c.len) { h.clip = (int)j; h.clipId = c.id; }
    }
    return h;
  }
  // the topmost clip (drawn last) under the pointer
  for (int j = (int)S->tracks[ti].clips.size() - 1; j >= 0; --j) {
    SkRect r = clipRect(ti, j);
    const song::Clip& c = S->tracks[ti].clips[j];
    if (!r.makeOutset(c.midi ? 2 : 2, 0).contains(p.x(), p.y())) continue;
    h.clip = j;
    h.clipId = c.id;
    h.zone = ArrHit::Body;
    const bool upper = p.y() < r.centerY();
    if (c.warpOn)
      for (size_t i = 0; i < c.warp.size(); ++i)
        if (std::fabs(p.x() - xOf(c.start + c.warp[i].b - c.off)) < 4.5f && p.y() < r.top() + 14) { h.zone = ArrHit::WarpMarker; h.marker = (int)i; return h; }
    if (!c.midi && p.y() < r.top() + 13 && r.width() > 3 * kFadeW) {
      if (std::fabs(p.x() - (xOf(c.start + c.fi) + 10)) < kFadeW / 2 + 1 && p.x() > r.left() + kEdge) { h.zone = ArrHit::FadeIn; return h; }
      if (std::fabs(p.x() - (xOf(c.start + c.len - c.fo) - 10)) < kFadeW / 2 + 1 && p.x() < r.right() - kEdge) { h.zone = ArrHit::FadeOut; return h; }
    }
    float ew = std::min(kEdge, r.width() / 4);
    if (p.x() >= r.right() - ew) { h.zone = upper ? ArrHit::Repeat : ArrHit::ResizeR; return h; }
    if (p.x() <= r.left() + ew) { h.zone = ArrHit::ResizeL; return h; }
    return h;
  }
  return h;
}

bool ArrTimeline::lanePointer(const PointerEvent& e, SkPoint p, const ArrHit& h) {
  song::Song* S = fS->fSong.get();
  const song::Lane& L = S->tracks[h.track].lanes[h.lane];
  const float top = fS->laneTop(h.track, h.lane) - fS->fV.y0, lh = fS->fV.laneH;
  if (e.kind == PointerEvent::Down) {
    fLaneTrack = h.track;
    fLaneIdx = h.lane;
    fClipId = L.param ? "" : h.clipId;
    if (!L.param && fClipId.empty()) return true;  // clip envelopes live in clips
    const std::vector<song::Pt>* cur = S->lanePoints(h.track, L.key, fClipId);
    fPts0 = cur ? *cur : std::vector<song::Pt>{};
    double origin = 0;
    if (!L.param) { int a, b; if (S->findClip(fClipId, a, b)) origin = S->tracks[a].clips[b].start; }
    fB0 = origin;
    fDotIdx = -1;
    for (size_t i = 0; i < fPts0.size(); ++i)
      if (std::fabs(xOf(origin + fPts0[i].b) - p.x()) < 5 && std::fabs(laneY(fPts0[i].v, top, lh) - p.y()) < 6) fDotIdx = (int)i;
    fSegIdx = -1;  // the line between two dots under the pointer
    if (fDotIdx < 0) {
      const double lb = beatAt(p.x()) - origin;
      for (size_t i = 0; i + 1 < fPts0.size(); ++i)
        if (lb >= fPts0[i].b && lb < fPts0[i + 1].b && std::fabs(laneY(song::ptsAt(fPts0, lb, 0), top, lh) - p.y()) < 8) fSegIdx = (int)i;
    }
    if (e.button == 1) {  // right: the line's shapes, else the lane's menu
      fG = G::None;
      SkRect wr = winRect();
      if (fSegIdx >= 0) fS->shapeMenu(h.track, h.lane, fClipId, fSegIdx, {wr.left() + p.x(), wr.top() + p.y()});
      else fS->laneMenu(h.track, h.lane, {wr.left() + p.x(), wr.top() + p.y()});
      return true;
    }
    if ((e.mods & kPrimary) && fSegIdx >= 0) { fG = G::Bend; fP0 = p; return true; }
    if (e.clicks >= 2 && fDotIdx >= 0) {  // double-click a dot: away
      std::vector<song::Pt> q = fPts0;
      q.erase(q.begin() + fDotIdx);
      S->setPoints(h.track, L.key, fClipId, q, false, "Delete dot");
      fS->autoChanged();
      fG = G::None;
      return true;
    }
    if (e.mods & kAlt) { fG = G::Trim; fP0 = p; return true; }
    fG = fDotIdx >= 0 ? G::Dot : G::Pencil;
    fP0 = p;
    fMoved = false;
    return true;
  }
  return false;
}

bool ArrTimeline::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->fSong.get();
  if (!S) return e.kind == PointerEvent::Down;
  const bool free = e.mods & kShift;
  if (e.kind == PointerEvent::Move && fG == G::None && (!window() || window()->captured() != this)) {
    ArrHit h = hitAt(p);
    if (h.zone != fHover.zone || h.clipId != fHover.clipId || h.marker != fHover.marker) {
      auto inval = [&](const ArrHit& x) { if (x.track >= 0 && x.clip >= 0 && x.zone != ArrHit::Lane) invalidate(clipRect(x.track, x.clip).makeOutset(16, 4)); };
      inval(fHover);
      fHover = h;
      inval(fHover);
    }
    return false;
  }
  if (fMasterEdge && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    fS->masterDrag(e.kind == PointerEvent::Up ? 2 : 1, fMasterEdge, p.y());
    if (e.kind == PointerEvent::Up) fMasterEdge = 0;
    return true;
  }
  if (e.kind == PointerEvent::Down) {
    fS->focus();
    fP0 = p;
    fMoved = false;
    fCopied = false;
    if (e.button == 2) { fG = G::Pan; fLast = p; return true; }  // middle drag pans
    if (e.button == 0 && (fMasterEdge = fS->masterEdge(p.y()))) { fS->masterDrag(0, fMasterEdge, p.y()); return true; }
    ArrHit h = hitAt(p);
    fHover = h;
    if (h.track >= 0 && h.zone != ArrHit::Lane) { fS->selectTrack(h.track); fS->fHeaders->invalidate(); }
    if (h.zone == ArrHit::Lane) return lanePointer(e, p, h);
    if (e.button == 1) {  // right: a press, then a marquee if it moves, else the menu
      fG = G::RightPress;
      fClipId = h.clipId;
      return true;
    }
    if (h.clip < 0) {  // empty: locate; a drag draws a selection box
      if (!(e.mods & (kShift | kPrimary))) fS->select({}, false);
      fS->locate(fS->snapBeat(beatAt(p.x()), free));
      fG = G::Marquee;
      fBox = SkRect::MakeEmpty();
      return true;
    }
    const song::Clip& c = S->tracks[h.track].clips[h.clip];
    if (fS->tool == ArrangeScreen::Tool::Scissors) {
      double at = fS->snapBeat(beatAt(p.x()), free);
      std::vector<std::string> ids = fS->sel.count(c.id) ? fS->selected() : std::vector<std::string>{c.id};
      if (S->splitClips(ids, at)) fS->edited();
      fG = G::None;
      return true;
    }
    fClipId = c.id;
    fB0 = beatAt(p.x());
    // task NGP8: a tool from outside (the Pitch tool) takes the press on a clip
    if (fS->tool == ArrangeScreen::Tool::Pitch && fS->toolGesture && fS->toolGesture(0, c.id, p, clipRect(h.track, h.clip), e.mods, e.clicks)) {
      fG = G::Hook;
      return true;
    }
    // task NGP7: the warp tool: a press on an audio clip turns its warp on (markers on its hits) and drags the nearest marker
    if (fS->tool == ArrangeScreen::Tool::Warp && !c.midi && !c.buf.empty()) {
      const std::string cid = c.id;
      if (fS->warpClip != cid) { fS->warpClip = cid; if (fS->warpBar()) fS->warpBar()->sync(); }  // task WLP: its warp view
      if (!c.warpOn && S->setWarp(cid, true, nullptr, false)) fS->edited();
      int ti, ci;
      if (!S->findClip(cid, ti, ci) || S->tracks[ti].clips[ci].warp.empty()) { fG = G::None; return true; }
      const song::Clip& w = S->tracks[ti].clips[ci];
      const double cb = beatAt(p.x()) - w.start + w.off;
      int best = 0;
      for (int i = 1; i < (int)w.warp.size(); ++i) if (std::fabs(w.warp[i].b - cb) < std::fabs(w.warp[best].b - cb)) best = i;
      fWarp0 = w.warp;
      fDotIdx = best;
      fG = G::Warp;
      return true;
    }
    if (h.zone == ArrHit::WarpMarker) {
      fWarp0 = c.warp;
      fDotIdx = h.marker;
      fG = G::Warp;
      return true;
    }
    if (e.clicks >= 2 && c.midi) {  // double-click a MIDI clip: the piano roll (stage 10)
      fS->openPianoRoll(c.id);
      fG = G::None;
      return true;
    }
    if (e.clicks >= 2 && c.warpOn) {  // double-click a warped clip: a new warp marker there
      double cb = beatAt(p.x()) - c.start + c.off;
      std::vector<song::WarpPt> w = c.warp;
      double s = 0;
      for (size_t i = 1; i < w.size(); ++i)
        if (cb <= w[i].b) { s = w[i - 1].s + (w[i].s - w[i - 1].s) * (cb - w[i - 1].b) / std::max(1e-9, w[i].b - w[i - 1].b); break; }
      w.push_back({s, cb});
      if (S->setWarp(c.id, true, &w, false)) fS->edited();
      fG = G::None;
      return true;
    }
    // selection: Shift/Cmd adds or takes away; a press on an unselected clip selects only it
    fShiftOff.clear();
    if (e.mods & (kShift | kPrimary)) {
      // task NGP7: Shift on a selected clip waits for the release (a Shift-drag copies the selection)
      if (fS->sel.count(c.id)) { if (e.mods & kShift) fShiftOff = c.id; else { fS->sel.erase(c.id); fS->fTimeline->invalidate(); } }
      else fS->select({c.id}, true);
    } else if (!fS->sel.count(c.id)) fS->select({c.id}, false);
    fOrig.clear();
    for (const std::string& id : fS->sel) {
      int a, b;
      if (S->findClip(id, a, b)) { const song::Clip& k = S->tracks[a].clips[b]; fOrig.push_back({id, k.start, k.len, k.fi, k.fo, a}); }
    }
    fOrig.push_back({c.id, c.start, c.len, c.fi, c.fo, h.track});  // the pressed one last (edges use it)
    fRow0 = h.track;
    fCopy = (e.mods & kAlt) || (e.mods & kShift);  // task NGP7: Shift-drag copies too (the page's ajdup), Alt+Shift links
    fLink = (e.mods & kAlt) && (e.mods & kShift);
    fCopyIds.clear();
    fCopySrc.clear();
    fSteps0 = S->history().undoSteps().size();
    switch (h.zone) {
      case ArrHit::Repeat: fG = G::Repeat; break;
      case ArrHit::ResizeR: fG = G::ResizeR; break;
      case ArrHit::ResizeL: fG = G::ResizeL; break;
      case ArrHit::FadeIn: fG = G::FadeIn; break;
      case ArrHit::FadeOut: fG = G::FadeOut; break;
      default: fG = G::Move;
    }
    return true;
  }

  if (e.kind == PointerEvent::Move) {
    if (fG == G::Pan) { fS->scrollBy(-(p.x() - fLast.x()) / fS->fV.ppb, -(p.y() - fLast.y())); fLast = p; return true; }
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
    fMoved = true;
    const double b = beatAt(p.x());
    switch (fG) {
      case G::Hook: {
        int a, bb;
        if (fS->toolGesture && S->findClip(fClipId, a, bb)) fS->toolGesture(1, fClipId, p, clipRect(a, bb), e.mods, 0);
        return true;
      }
      case G::RightPress:
      case G::Marquee: {
        fG = G::Marquee;
        SkRect old = fBox;
        fBox = SkRect::MakeLTRB(std::min(fP0.x(), p.x()), std::min(fP0.y(), p.y()), std::max(fP0.x(), p.x()), std::max(fP0.y(), p.y()));
        invalidate(old.makeOutset(2, 2));
        invalidate(fBox.makeOutset(2, 2));
        return true;
      }
      case G::Move: {
        const Orig& me = fOrig.back();
        double d = fS->snapBeat(me.start + (b - fB0), free) - me.start;
        double lo = 1e300;
        for (const Orig& o : fOrig) lo = std::min(lo, o.start);
        d = std::max(d, -lo);  // the whole block stops at the song start
        int row = fS->trackAtY(p.y() + fS->fV.y0);
        int dt = row < 0 ? 0 : row - fRow0;
        // a block keeps its shape across tracks: each clip moves by the same number of visible tracks
        std::vector<song::Song::ClipMove> m;
        std::set<std::string> seen;
        for (const Orig& o : fOrig) {
          if (!seen.insert(o.id).second) continue;
          int to = std::clamp(o.track + dt, 0, (int)S->tracks.size() - 1);
          m.push_back({o.id, o.start + d, to});
        }
        if (fCopy && !fCopied) {  // Alt: the copies stay where they were, the originals move
          std::vector<song::Song::ClipMove> stay;
          for (const auto& x : m) stay.push_back({x.id, 0, -1});
          for (size_t i = 0; i < stay.size(); ++i) { int a, bb; if (S->findClip(stay[i].id, a, bb)) stay[i].start = S->tracks[a].clips[bb].start; }
          S->moveClips(stay, true, true, &fCopyIds);
          for (const auto& x : stay) fCopySrc.push_back(x.id);
          fCopied = true;
        }
        S->moveClips(m, false, true);
        fS->liveEdited();
        return true;
      }
      case G::ResizeR: {
        const Orig& o = fOrig.back();
        S->setClipEdges(fClipId, o.start, std::max(fS->snapStep() > 0 && !free ? fS->snapStep() : 1 / 16.0, fS->snapBeat(b, free) - o.start), true);
        fS->liveEdited();
        return true;
      }
      case G::ResizeL: {
        const Orig& o = fOrig.back();
        double ns = std::min(fS->snapBeat(b, free), o.start + o.len - 1 / 16.0);
        S->setClipEdges(fClipId, ns, o.start + o.len - ns, true);
        fS->liveEdited();
        return true;
      }
      case G::Repeat: {
        S->repeatClip(fClipId, fS->snapBeat(b, free), true);
        fS->liveEdited();
        return true;
      }
      case G::FadeIn:
      case G::FadeOut: {
        const Orig& o = fOrig.back();
        double fi = o.fi, fo = o.fo;
        const double dot = 10 / fS->fV.ppb;  // the dot sits 10 points inside the fade's end
        if (fG == G::FadeIn) fi = std::max(0.0, b - dot - o.start);
        else fo = std::max(0.0, o.start + o.len - (b + dot));
        S->setFades(fClipId, fi, fo, true);
        fS->liveEdited();
        return true;
      }
      case G::Warp: {
        int a, bb;
        if (!S->findClip(fClipId, a, bb)) return true;
        const song::Clip& c = S->tracks[a].clips[bb];
        std::vector<song::WarpPt> w = fWarp0;
        if (fDotIdx < 0 || fDotIdx >= (int)w.size()) return true;
        double nb = fS->snapBeat(b, free) - c.start + c.off;
        double lo = fDotIdx > 0 ? w[fDotIdx - 1].b + 1 / 64.0 : -1e9, hi = fDotIdx + 1 < (int)w.size() ? w[fDotIdx + 1].b - 1 / 64.0 : 1e9;
        w[fDotIdx].b = std::clamp(nb, lo, hi);
        S->setWarp(fClipId, true, &w, true);
        fS->liveEdited();
        return true;
      }
      case G::Bend: {  // Cmd-drag a line: its bend (or a shape's steepness / count)
        const song::Lane& L = S->tracks[fLaneTrack].lanes[fLaneIdx];
        std::vector<song::Pt> q = fPts0;
        if (fSegIdx < 0 || fSegIdx + 1 >= (int)q.size()) return true;
        const bool rising = q[fSegIdx + 1].v >= q[fSegIdx].v;
        double dy = (p.y() - fP0.y()) / 60.0;
        q[fSegIdx].c = std::clamp(fPts0[fSegIdx].c + (q[fSegIdx].s.empty() ? (rising ? dy : -dy) : -dy), -1.0, 1.0);
        S->setPoints(fLaneTrack, L.key, fClipId, q, true, "Bend");
        fS->autoChanged();
        return true;
      }
      case G::Dot:
      case G::Pencil:
      case G::Trim: {
        const song::Lane& L = S->tracks[fLaneTrack].lanes[fLaneIdx];
        const float top = fS->laneTop(fLaneTrack, fLaneIdx) - fS->fV.y0, lh = fS->fV.laneH;
        std::vector<song::Pt> q = fPts0;
        double lb = b - fB0, v = laneV(p.y(), top, lh);
        if (fG == G::Trim) {
          double dv = (fP0.y() - p.y()) / std::max(1.f, lh - 8);
          for (auto& x : q) x.v = std::clamp(x.v + dv, 0.0, 1.0);
        } else if (fG == G::Dot) {
          double nb = fS->snapBeat(lb + fB0, free) - fB0;
          double lo = fDotIdx > 0 ? q[fDotIdx - 1].b : 0, hi = fDotIdx + 1 < (int)q.size() ? q[fDotIdx + 1].b : 1e9;
          q[fDotIdx].b = std::clamp(nb, lo, hi);
          q[fDotIdx].v = v;
        } else {  // pencil: what was under the drawn stretch is replaced by the drawn line
          double a0 = std::min(fS->snapBeat(beatAt(fP0.x()), free), fS->snapBeat(b, free)) - fB0;
          double a1 = std::max(fS->snapBeat(beatAt(fP0.x()), free), fS->snapBeat(b, free)) - fB0;
          double v0 = laneV(fP0.y(), top, lh);
          bool fwd = p.x() >= fP0.x();
          q.erase(std::remove_if(q.begin(), q.end(), [&](const song::Pt& x) { return x.b >= a0 - 1e-9 && x.b <= a1 + 1e-9; }), q.end());
          song::Pt pa, pb;
          pa.b = std::max(0.0, a0); pa.v = fwd ? v0 : v;
          pb.b = std::max(0.0, a1); pb.v = fwd ? v : v0;
          q.push_back(pa);
          if (a1 > a0) q.push_back(pb);
          if (!L.param) {  // clip envelopes stay inside the clip
            int ca, cb;
            if (S->findClip(fClipId, ca, cb)) for (auto& x : q) x.b = std::clamp(x.b, 0.0, S->tracks[ca].clips[cb].len);
          }
        }
        S->setPoints(fLaneTrack, L.key, fClipId, q, true);
        fS->autoChanged();
        return true;
      }
      default: return true;
    }
  }

  if (e.kind == PointerEvent::Up) {
    G g = fG;
    fG = G::None;
    if (g == G::Pan) return true;
    if (g == G::Hook) {
      int a, bb;
      if (fS->toolGesture && S->findClip(fClipId, a, bb)) fS->toolGesture(2, fClipId, p, clipRect(a, bb), e.mods, 0);
      return true;
    }
    if (g == G::RightPress && !fMoved) {  // a right click: the clip's menu (or the track's on empty space)
      SkRect wr = winRect();
      SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
      if (!fClipId.empty()) fS->clipMenu(fClipId, at);
      else {
        int t = fS->trackAtY(p.y() + fS->fV.y0);
        if (t >= 0) fS->trackMenu(t, at, std::max(0.0, beatAt(p.x())));
        else if (p.y() + fS->fV.y0 >= fS->contentHeight()) fS->emptyMenu(at);  // under the Master row
        else if (p.y() + fS->fV.y0 < fS->masterTop() + 30) fS->emptyMenu(at);  // the add-track row
      }
      return true;
    }
    if (g == G::Marquee || g == G::RightPress) {
      if (fMoved) {  // every clip the box touches
        std::vector<std::string> ids;
        for (size_t i = 0; i < S->tracks.size(); ++i) {
          if (S->tracks[i].hidden) continue;
          for (size_t j = 0; j < S->tracks[i].clips.size(); ++j)
            if (SkRect::Intersects(clipRect((int)i, (int)j), fBox)) ids.push_back(S->tracks[i].clips[j].id);
        }
        fS->select(ids, e.mods & (kShift | kPrimary));
      }
      invalidate(fBox.makeOutset(2, 2));
      fBox = SkRect::MakeEmpty();
      return true;
    }
    if ((g == G::Dot || g == G::Pencil) && !fMoved && fLaneTrack >= 0) {  // a click on a lane: a dot there
      const song::Lane& L = S->tracks[fLaneTrack].lanes[fLaneIdx];
      if (g == G::Pencil && (L.param || !fClipId.empty())) {
        const float top = fS->laneTop(fLaneTrack, fLaneIdx) - fS->fV.y0;
        std::vector<song::Pt> q = fPts0;
        song::Pt d;
        d.b = std::max(0.0, fS->snapBeat(beatAt(p.x()), free) - fB0);
        d.v = laneV(p.y(), top, fS->fV.laneH);
        q.push_back(d);
        S->setPoints(fLaneTrack, L.key, fClipId, q, false, "Add dot");
        fS->autoChanged();
      }
      return true;
    }
    if (g == G::Dot || g == G::Pencil || g == G::Trim || g == G::Bend) { S->endGesture(); fS->autoChanged(); return true; }
    if (g == G::Move && !fMoved && !fShiftOff.empty()) {  // Shift-click on a selected clip: it leaves the selection
      fS->sel.erase(fShiftOff);
      fShiftOff.clear();
      fS->fTimeline->invalidate();
      return true;
    }
    if (g == G::Move && fMoved && fCopied && fLink && fCopySrc.size() == fCopyIds.size()) {  // linked copies (one undo step)
      S->endGesture();
      if (S->linkClips(fCopySrc, fCopyIds)) S->squashSince(fSteps0, "Linked copy");
      fS->edited(true);
      return true;
    }
    if (g == G::Move && !fMoved && !(e.mods & (kShift | kPrimary))) {  // a click on a selected clip: only it
      int a, b;
      if (S->findClip(fClipId, a, b)) fS->select({fClipId}, false);
      return true;
    }
    if (g == G::Move && fMoved && fS->onMidiOnAudio) {  // task NGP7: MIDI clips that landed on an audio track
      S->endGesture();
      std::vector<std::pair<std::string, int>> drop;
      std::vector<song::Song::ClipMove> back;
      std::set<std::string> seen;
      for (const Orig& o : fOrig) {
        int a, b;
        if (!seen.insert(o.id).second || !S->findClip(o.id, a, b)) continue;
        if (S->tracks[a].clips[b].midi && S->tracks[a].kind == "audio" && o.track != a && S->tracks[o.track].kind != "audio") {
          drop.push_back({o.id, a});
          back.push_back({o.id, o.start, o.track});
        }
      }
      if (!back.empty()) {
        std::vector<std::pair<std::string, double>> at;
        for (auto& [id, t] : drop) { int a, b; if (S->findClip(id, a, b)) at.push_back({id, S->tracks[a].clips[b].start}); }
        S->moveClips(back, false, false);
        fS->edited(true);
        for (size_t i = 0; i < drop.size() && i < at.size(); ++i) fS->onMidiOnAudio(drop[i].first, drop[i].second, at[i].second);
        return true;
      }
      fS->edited(true);
      return true;
    }
    if (g != G::None && fMoved) { S->endGesture(); fS->edited(true); }
    return true;
  }
  return false;
}

// ============================================================================================ headers

float ArrHeaders::laneTopV(int t, int lane) const { return fS->laneTop(t, lane) - fS->fV.y0; }
SkRect ArrHeaders::panRect(int t) const {  // task WLP2: the pan box right of the volume box (drag sideways or up/down)
  if (fS->hdrGrid(t)) { const SkRect r = gridRect(t, HpPan); return r.isEmpty() ? SkRect::MakeXYWH(-4000, 0, 51, 15) : r; }
  float y = fS->fRowY[t] - fS->fV.y0, w = bounds().width();
  if (!fS->hdrShow[ArrangeScreen::HdrPan]) return SkRect::MakeXYWH(-4000, y + 28, 51, 15);
  return SkRect::MakeLTRB(w - 72, y + 28, w - 21, y + 43);
}
SkRect ArrHeaders::foldRect(int t) const {  // the fold arrow in a group's colour column
  float y = fS->fRowY[t] - fS->fV.y0;
  if (const HdrLayout* L = fS->hdrGrid(t)) {  // in the colour strip at the side, else before the name
    const float h = fS->rowHeight(t);
    const bool side = L->on[HpStrip] && (L->side == 'L' || L->side == 'R');
    const SkRect r = gridRect(t, side ? HpStrip : L->on[HpTitle] ? HpTitle : HpIcon);
    if (side) return SkRect::MakeXYWH(r.left() + 2, h < 40 ? y + h / 2 - 7 : y + 22, 14, 14);
    if (!r.isEmpty()) return SkRect::MakeXYWH(r.left(), L->on[HpTitle] ? r.centerY() - 7 : r.bottom() - 14, 14, 14);
    return SkRect::MakeXYWH(fS->fSong->tracks[t].depth * 14.f + 4, y + 3, 14, 14);
  }
  return SkRect::MakeXYWH(fS->fSong->tracks[t].depth * 14.f + 2, y + 22, 14, 14);
}
SkRect ArrHeaders::laneButton(int t, int lane, int which) const {
  float y = laneTopV(t, lane);
  return SkRect::MakeXYWH(bounds().width() - 46 + which * 22, y + 4, 19, 16);
}

// task WLP2: the track picture in a header's box, chosen from the name (and kind) like the web app's icons
static void drawTrackIcon(SkCanvas* c, const song::Track& t, SkRect box, SkColor col) {
  std::string n = t.name;
  for (char& ch : n) ch = (char)std::tolower((unsigned char)ch);
  auto has = [&](const char* k) { return n.find(k) != std::string::npos; };
  const float cx = box.centerX(), cy = box.centerY();
  SkPaint p = lineP(col, 1.4f);
  p.setAntiAlias(true);
  p.setStrokeCap(SkPaint::kRound_Cap);
  p.setStrokeJoin(SkPaint::kRound_Join);
  SkPath path;
  if (t.group || t.bus) {  // folder
    path.moveTo(cx - 8, cy - 5); path.lineTo(cx - 3, cy - 5); path.lineTo(cx - 1.5f, cy - 3); path.lineTo(cx + 8, cy - 3);
    path.lineTo(cx + 8, cy + 6); path.lineTo(cx - 8, cy + 6); path.close();
    c->drawPath(path, p);
  } else if (has("kick") || has("drum") || has("tom")) {  // a drum seen from the front
    c->drawOval(SkRect::MakeLTRB(cx - 9, cy - 8, cx + 9, cy - 2), p);
    c->drawLine(cx - 9, cy - 5, cx - 9, cy + 5, p);
    c->drawLine(cx + 9, cy - 5, cx + 9, cy + 5, p);
    c->drawArc(SkRect::MakeLTRB(cx - 9, cy + 2, cx + 9, cy + 8), 0, 180, false, p);
    for (int i = -1; i <= 1; ++i) { c->drawLine(cx + i * 5.f - 2, cy + 1, cx + i * 5.f + 2, cy + 5, p); }
  } else if (has("bass") || has("sub")) {  // a pulse
    path.moveTo(cx - 9, cy); path.lineTo(cx - 3, cy); path.lineTo(cx - 1, cy - 6); path.lineTo(cx + 2, cy + 6); path.lineTo(cx + 4, cy);
    path.lineTo(cx + 9, cy);
    c->drawPath(path, p);
  } else if (has("clap") || has("shak") || has("perc")) {  // asterisk
    for (int i = 0; i < 3; ++i) {
      float a = float(i * 3.14159265 / 3 + 3.14159265 / 2);
      c->drawLine(cx - 7 * std::cos(a), cy - 7 * std::sin(a), cx + 7 * std::cos(a), cy + 7 * std::sin(a), p);
    }
  } else if (has("snare") || has("crash") || has("hat") || has("ride") || has("cymb")) {  // rings
    c->drawCircle(cx, cy, 8, p);
    c->drawCircle(cx, cy, 4.5f, p);
    c->drawCircle(cx, cy, 1.2f, fillP(col));
  } else if (t.kind == "audio" || has("voc") || has("vox")) {  // a wave
    for (int i = -3; i <= 3; ++i) {
      float hh = (i == 0 ? 8.f : std::abs(i) == 1 ? 6.f : std::abs(i) == 2 ? 4.f : 2.f);
      c->drawLine(cx + i * 2.6f, cy - hh, cx + i * 2.6f, cy + hh, p);
    }
  } else {  // keys
    SkRect k = SkRect::MakeLTRB(cx - 9, cy - 6, cx + 9, cy + 6);
    c->drawRoundRect(k, 1.5f, 1.5f, p);
    for (int i = 1; i < 4; ++i) c->drawLine(k.left() + i * 4.5f, k.top(), k.left() + i * 4.5f, k.bottom(), p);
    for (int i : {1, 2}) c->drawRect(SkRect::MakeXYWH(k.left() + i * 4.5f - 1.3f + (i == 2 ? 4.5f : 0), k.top(), 2.6f, 6.5f), fillP(col));
  }
}

// a small grey button (web .zw buttons): face, rim, text or a picture
static void hdrButton(SkCanvas* c, const Ctx& x, SkRect r, const char* label, bool on, SkColor onFace, SkColor onInk, bool off = false) {
  flatFace(c, x.th, r, {on, false, false, false, onFace, 3});
  if (label && *label) {
    SkColor ink = on ? onInk : (off ? 0xff6c7079 : 0xffd9dce2);
    textAt(c, x, label, r.centerX() - textW(x, label, 10.5f) / 2, r.centerY() + 3.8f, 10.5f, ink, false, true);
  }
}

static void drawKind(SkCanvas* c, bool audio, float l, float t, SkColor ink) {
  const SkRect k = SkRect::MakeXYWH(l, t, 12, 8);
  SkPaint kp = lineP(ink, 1.2f);
  kp.setAntiAlias(true);
  if (audio) {
    for (int q = 0; q < 5; ++q) { float hh = q == 2 ? 4.f : q % 2 ? 2.8f : 1.5f; c->drawLine(k.left() + 1 + q * 2.5f, k.centerY() - hh, k.left() + 1 + q * 2.5f, k.centerY() + hh, kp); }
  } else {
    c->drawRect(k, kp);
    for (int q = 1; q < 4; ++q) c->drawLine(k.left() + q * 3.f, k.top(), k.left() + q * 3.f, k.bottom(), kp);
  }
}

// ---- the grid layout (task RST-A)
const HdrLayout* ArrangeScreen::hdrGrid(int t) const {
  if (!fSong || t < 0 || t >= (int)fSong->tracks.size()) return nullptr;
  return hdr.of(fSong->tracks[t], rowHeight(t));
}

HdrState ArrangeScreen::hdrState(int ti, int part) const {
  HdrState s;
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return s;
  const song::Track& t = fSong->tracks[ti];
  const bool bus = t.group || t.bus, ret = t.kind == "return";
  auto live = [&](const char* k, double stored) {
    const std::string pid = "t:" + t.id + ":" + k;
    auto lv = liveValues.find(t.id + "|p:" + pid);
    return lv != liveValues.end() && !fSong->value().get("pautoOff").get(pid).isBool() ? lv->second : stored;
  };
  s.name = t.name;
  s.color = t.color;
  s.mute = t.mute;
  s.group = bus;
  s.frozen = t.frozen;
  s.lanes = (int)t.lanes.size();
  auto raw = [&] { return fSong->value().get("tracks").at((size_t)ti); };
  switch (part) {
    case HpStrip: s.number = std::to_string(ti + 1); break;
    case HpIcon: s.icon = [t = &t, col = bus ? t.color : SkColor(0xff9a9ea7)](SkCanvas* c, SkRect r) { drawTrackIcon(c, *t, r, col); }; break;
    case HpMute: s.on = t.mute; break;
    case HpSolo: s.on = t.solo; break;
    case HpVol: s.vol = live("vol", t.vol); break;
    case HpPan: s.pan = live("pan", (t.pan + 1) / 2) * 2 - 1; break;
    case HpArm: s.na = bus; s.on = armTrack == t.id; break;
    case HpRead: s.on = std::none_of(t.lanes.begin(), t.lanes.end(), [](const song::Lane& l) { return l.off; }); break;
    case HpWrite: s.on = std::any_of(t.lanes.begin(), t.lanes.end(), [&](const song::Lane& l) { return l.key == "p:t:" + t.id + ":vol"; }); break;
    case HpFreeze: s.na = bus; s.on = t.frozen; break;
    case HpByp: { const fm::Value v = raw().get("fxByp"); s.on = v.isBool() && v.boolean(); break; }
    case HpOut: s.na = ret; s.on = !t.grp.empty(); break;
    case HpSends: s.na = ret; s.on = std::any_of(t.sends.begin(), t.sends.end(), [](auto& q) { return q.second > 0; }); break;
    case HpPhase: { const fm::Value v = raw().get("phase"); s.on = v.isBool() && v.boolean(); break; }
    case HpMono: { const fm::Value v = raw().get("width"); s.on = v.isNum() && v.num() == 0; break; }
    default: break;
  }
  return s;
}

void ArrHeaders::paintGridRow(SkCanvas* c, const Ctx& x, int i, const HdrLayout& L) {
  const song::Track& t = fS->fSong->tracks[i];
  const float y = fS->fRowY[i] - fS->fV.y0, h = fS->rowHeight(i);
  const HdrGrid g = HdrGrid::of(L, SkRect::MakeXYWH(0, y, bounds().width(), h), t.depth * 14.f);
  const bool sideStrip = g.side == 'L' || g.side == 'R';
  for (int k = 0; k < HpCount; ++k) {
    const SkRect r = g.rect(L, k);
    if (r.isEmpty() || !L.on[k]) continue;
    HdrState s = fS->hdrState(i, k);
    if (k == HpTitle && t.group && !sideStrip) s.indent = 14;
    drawHdrPart(c, x, k, r, s, L.pan, g.small);
    if (k != HpStrip || !sideStrip) continue;
    const SkColor ink = 0xff15161a;
    if (!t.group && !t.bus) { if (h >= 40) drawKind(c, t.kind == "audio", r.left() + 3, y + 20, ink); continue; }
    if (h < 40) continue;
    drawTrackIcon(c, t, SkRect::MakeXYWH(r.left() + 1, y + 3, 16, 14), ink);
    if (!t.group) continue;
    int n = 0;
    const auto& T = fS->fSong->tracks;
    for (size_t j = i + 1; j < T.size() && T[j].depth > t.depth; ++j) n += T[j].depth == t.depth + 1;
    const std::string cs = std::to_string(n);
    textAt(c, x, cs, r.centerX() - textW(x, cs, 12) / 2, y + h - 7, 12, ink, false, true);
  }
  if (t.group) {
    const SkRect f = foldRect(i);
    c->drawPath(t.fold ? tri({f.left() + 5, f.top() + 3}, {f.right() - 4, f.centerY()}, {f.left() + 5, f.bottom() - 3})
                       : tri({f.left() + 3, f.top() + 4}, {f.right() - 3, f.top() + 4}, {f.centerX(), f.bottom() - 3}),
                fillP(sideStrip ? SkColor(0xff15161a) : SkColor(0xffd9dce2)));
  }
}

void ArrHeaders::paint(SkCanvas* c, const Ctx& x) {
  c->clipRect(bounds());
  const Theme& th = x.th;
  c->drawRect(bounds(), fillP(0xff16181b));
  song::Song* S = fS->fSong.get();
  if (!S) return;
  SkRect clip = c->getLocalClipBounds();
  const float w = bounds().width();
  // the colour of the group a track sits in (for the dark indent strip)
  std::vector<SkColor> grpCol(S->tracks.size(), 0);
  {
    std::vector<std::pair<int, SkColor>> open;  // depth, colour
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      const song::Track& t = S->tracks[i];
      while (!open.empty() && open.back().first >= t.depth) open.pop_back();
      grpCol[i] = open.empty() ? 0 : open.back().second;
      if (t.group) open.push_back({t.depth, t.color});
    }
  }
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (t.hidden) continue;
    float y = fS->fRowY[i] - fS->fV.y0, h = fS->rowHeight((int)i);
    float yEnd = fS->fRowY[i + 1] - fS->fV.y0;
    if (y > clip.bottom() || yEnd < clip.top()) continue;
    SkRect row = SkRect::MakeXYWH(0, y, w, h);
    const float ind = t.depth * 14.f;
    const bool grp = t.group || t.bus;
    // the row: groups tinted with their colour, tracks dark
    c->drawRect(row, fillP(grp ? mix(t.color, 0xff17191c, 0.20f) : 0xff1b1d20));
    if (grp) {  // the tint fades to the right like the web's group card
      SkPoint pts[2] = {{0, y}, {w, y}};
      SkColor cols[2] = {withAlpha(t.color, 0.12f), withAlpha(t.color, 0.0f)};
      SkPaint g;
      g.setShader(SkGradientShader::MakeLinear(pts, cols, nullptr, 2, SkTileMode::kClamp));
      c->drawRect(row, g);
    }
    if ((int)i == fS->selTrack) c->drawRect(row, fillP(withAlpha(0xffffffff, 0.05f)));
    if (fS->trackSel.count(t.id)) c->drawRect(row, fillP(withAlpha(th.accent, 0.22f)));  // one of several selected tracks
    // the group indent strip (dark, a hint of the group's colour)
    if (ind > 0) c->drawRect(SkRect::MakeXYWH(0, y, ind, h), fillP(mix(grpCol[i] ? grpCol[i] : th.line, 0xff111214, 0.12f)));
    const HdrLayout* grid = fS->hdrGrid((int)i);
    if (grid) {  // moved by hand in Track controls
      paintGridRow(c, x, (int)i, *grid);
      c->drawLine(0, std::floor(y + h) - 0.5f, w, std::floor(y + h) - 0.5f, lineP(0xff0f1012));
      if (h < 40) continue;
    } else {  // the look Fortuan starts with (not indented)
    // the colour column: number + kind for tracks; folder, fold arrow and count for groups
    SkRect col = SkRect::MakeXYWH(ind, y, 18, h);
    c->drawRect(col, fillP(t.mute ? th.dis : t.color));
    const SkColor colInk = 0xff15161a;
    if (grp) {
      SkRect ic = SkRect::MakeXYWH(col.left() + 1, y + 3, 16, 14);
      drawTrackIcon(c, t, ic, colInk);
      if (t.group) {
        SkRect f = foldRect((int)i);
        SkPath arrow = t.fold ? tri({f.left() + 5, f.top() + 3}, {f.right() - 4, f.centerY()}, {f.left() + 5, f.bottom() - 3})
                              : tri({f.left() + 3, f.top() + 4}, {f.right() - 3, f.top() + 4}, {f.centerX(), f.bottom() - 3});
        c->drawPath(arrow, fillP(colInk));
        int n = 0;
        for (size_t j = i + 1; j < S->tracks.size() && S->tracks[j].depth > t.depth; ++j) if (S->tracks[j].depth == t.depth + 1) ++n;
        std::string cs = std::to_string(n);
        textAt(c, x, cs, col.centerX() - textW(x, cs, 12) / 2, y + h - 7, 12, colInk, false, true);
      }
    } else {
      std::string num = std::to_string(i + 1);
      textAt(c, x, num, col.centerX() - textW(x, num, 11) / 2, y + 14, 11, colInk, false, true);
      drawKind(c, t.kind == "audio", col.left() + 3, y + 20, colInk);  // MIDI keys / audio wave under the number
    }
    if (h < 40) {  // task WLP2: collapsed rows: colour column, name, M S
      SkRect mb0 = buttonRect((int)i, 0);
      c->save();
      c->clipRect(SkRect::MakeLTRB(ind + 22, y, mb0.left() - 3, y + h));
      textAt(c, x, t.name, ind + 24, y + h / 2 + 4.5f, 12, t.mute ? th.dis : 0xfff1f2f5, false, true);
      c->restore();
      hdrButton(c, x, buttonRect((int)i, 0), "M", t.mute, 0xffe0a03b, 0xff101114);
      hdrButton(c, x, buttonRect((int)i, 1), "S", t.solo, 0xff3b78e0, 0xffffffff);
      c->drawLine(0, std::floor(y + h) - 0.5f, w, std::floor(y + h) - 0.5f, lineP(0xff0f1012));
      continue;
    }
    // the picture box
    SkRect ib = iconRect((int)i);
    {
      SkPoint pts[2] = {{0, ib.top()}, {0, ib.bottom()}};
      SkColor cols[2] = {0xff2b2e33, 0xff1d1f23};
      SkPaint g;
      g.setShader(SkGradientShader::MakeLinear(pts, cols, nullptr, 2, SkTileMode::kClamp));
      g.setAntiAlias(true);
      c->drawRRect(SkRRect::MakeRectXY(ib, 5, 5), g);
      SkPaint rim = lineP(0xff41454c);
      rim.setAntiAlias(true);
      c->drawRRect(SkRRect::MakeRectXY(ib.makeInset(0.5f, 0.5f), 5, 5), rim);
      drawTrackIcon(c, t, ib, grp ? t.color : 0xff9a9ea7);
    }
    // the name
    SkRect mb = buttonRect((int)i, 0);
    c->save();
    float nx = fS->hdrShow[ArrangeScreen::HdrPicture] ? ib.right() + 6 : contentX((int)i) + 4;
    if (t.frozen) {  // a frozen track: the snowflake before its name
      SkPaint fp = lineP(0xff7fd0ff, 1.4f);
      fp.setAntiAlias(true);
      const float cx = nx + 5, cy = y + 14.5f;
      for (int q = 0; q < 3; ++q) { const float a = 1.5707963f + q * 1.0471976f, dx = std::cos(a) * 5, dy = std::sin(a) * 5; c->drawLine(cx - dx, cy - dy, cx + dx, cy + dy, fp); }
      nx += 15;
    }
    c->clipRect(SkRect::MakeLTRB(nx - 2, y, mb.left() - 3, y + h));
    std::string nm = t.name;
    if (textW(x, nm, 13) > mb.left() - 5 - nx) {  // cut with an ellipsis like the web (Kick & B...)
      while (nm.size() > 1 && textW(x, nm + "...", 13) > mb.left() - 5 - nx) nm.pop_back();
      nm += "...";
    }
    textAt(c, x, nm, nx, y + 19, 13, t.mute ? th.dis : 0xfff1f2f5, false, true);
    c->restore();
    // M S record
    hdrButton(c, x, buttonRect((int)i, 0), "M", t.mute, 0xffe0a03b, 0xff101114);
    hdrButton(c, x, buttonRect((int)i, 1), "S", t.solo, 0xff3b78e0, 0xffffffff);
    {
      SkRect rb = buttonRect((int)i, 2);
      bool armed = !grp && fS->armTrack == t.id;
      hdrButton(c, x, rb, "", armed, 0xffd8404a, 0xffffffff);
      c->drawCircle(rb.centerX(), rb.centerY(), 3.6f, fillP(grp ? 0xff55585f : armed ? 0xffffffff : 0xffd9dce2));
    }
    // volume box: number on the left, the handle where the fader sits
    {
      SkRect vr = volRect((int)i);
      c->drawRRect(SkRRect::MakeRectXY(vr, 3, 3), fillP(0xff0d0e10));
      SkPaint rim = lineP(0xff2b2e34);
      rim.setAntiAlias(true);
      c->drawRRect(SkRRect::MakeRectXY(vr.makeInset(0.5f, 0.5f), 3, 3), rim);
      double vol = t.vol;
      auto lv = fS->liveValues.find(t.id + "|p:t:" + t.id + ":vol");
      if (lv != fS->liveValues.end() && !S->value().get("pautoOff").get("t:" + t.id + ":vol").isBool()) vol = lv->second;
      double db = vol > 1e-6 ? 20 * std::log10(vol) : -99;
      char dv[16];
      std::snprintf(dv, sizeof dv, db <= -60 ? "-inf" : "%.1f", db);
      textAt(c, x, dv, vr.left() + 7, vr.centerY() + 4.2f, 12, 0xffeef0f3, true);
      float hx = vr.left() + 4 + float(std::clamp(vol, 0.0, 1.0)) * (vr.width() - 8);
      SkPath hnd;  // the web's Y-shaped fader handle
      hnd.moveTo(hx - 4.5f, vr.top() + 2); hnd.lineTo(hx + 4.5f, vr.top() + 2); hnd.lineTo(hx + 1, vr.top() + 7);
      hnd.lineTo(hx + 1, vr.bottom() - 2); hnd.lineTo(hx - 1, vr.bottom() - 2); hnd.lineTo(hx - 1, vr.top() + 7); hnd.close();
      c->drawPath(hnd, fillP(0xfff4f5f7));
      float zx = vr.left() + 4 + 0.82f * (vr.width() - 8);  // 0 dB mark
      if (std::fabs(zx - hx) > 4) c->drawLine(zx, vr.top() + 4, zx, vr.bottom() - 4, lineP(0xff4a4e56));
    }
    // pan box: a line where the sound sits, centred = middle
    {
      SkRect pr = panRect((int)i);
      c->drawRRect(SkRRect::MakeRectXY(pr, 3, 3), fillP(0xff0d0e10));
      SkPaint rim = lineP(0xff2b2e34);
      rim.setAntiAlias(true);
      c->drawRRect(SkRRect::MakeRectXY(pr.makeInset(0.5f, 0.5f), 3, 3), rim);
      double pan = t.pan;
      auto lv = fS->liveValues.find(t.id + "|p:t:" + t.id + ":pan");
      if (lv != fS->liveValues.end() && !S->value().get("pautoOff").get("t:" + t.id + ":pan").isBool()) pan = lv->second * 2 - 1;
      float mid = pr.centerX(), px = mid + float(std::clamp(pan, -1.0, 1.0)) * (pr.width() / 2 - 4);
      if (std::fabs(pan) > 0.01) c->drawRect(SkRect::MakeLTRB(std::min(mid, px), pr.top() + 5, std::max(mid, px), pr.bottom() - 5), fillP(withAlpha(th.accent, 0.55f)));
      c->drawRect(SkRect::MakeXYWH(px - 0.75f, pr.top() + 3, 1.5f, pr.height() - 6), fillP(0xfff4f5f7));
    }
    // e R automation lanes
    hdrButton(c, x, buttonRect((int)i, 3), "e", false, 0, 0);
    bool readOn = true;
    for (const song::Lane& L : t.lanes) if (L.off) readOn = false;
    hdrButton(c, x, buttonRect((int)i, 4), "R", readOn, 0xff2f9e57, 0xffffffff);
    {
      SkRect ar = buttonRect((int)i, 5);
      bool volShown = false;
      for (const song::Lane& L : t.lanes) if (L.key == "p:t:" + t.id + ":vol") volShown = true;
      hdrButton(c, x, ar, "", volShown, 0xff4c6fd8, 0xffffffff);
      SkPaint lp = lineP(0xffd9dce2, 1.3f);
      lp.setAntiAlias(true);
      SkPath z;
      z.moveTo(ar.left() + 3, ar.bottom() - 4); z.lineTo(ar.left() + 6.5f, ar.top() + 8); z.lineTo(ar.left() + 8.5f, ar.top() + 9.5f);
      z.lineTo(ar.right() - 3, ar.top() + 4);
      c->drawPath(z, lp);
    }
    {
      SkRect lr = buttonRect((int)i, 6);
      hdrButton(c, x, lr, "", false, 0, 0);
      SkPaint lp = lineP(0xffd9dce2, 1.3f);
      lp.setAntiAlias(true);
      SkPath z;  // the web's node-curve picture, the lane count, a chevron
      z.moveTo(lr.left() + 4, lr.bottom() - 4); z.lineTo(lr.left() + 8, lr.top() + 5); z.lineTo(lr.left() + 11, lr.top() + 9); z.lineTo(lr.left() + 15, lr.top() + 4);
      c->drawPath(z, lp);
      for (SkPoint q : {SkPoint{lr.left() + 4, lr.bottom() - 4}, SkPoint{lr.left() + 8, lr.top() + 5}, SkPoint{lr.left() + 15, lr.top() + 4}}) c->drawCircle(q, 1.4f, fillP(0xffd9dce2));
      if (!t.lanes.empty()) { std::string n = std::to_string(t.lanes.size()); textAt(c, x, n, lr.left() + 18, lr.centerY() + 4, 10.5f, 0xffd9dce2, false, true); }
      SkPath ch;
      ch.moveTo(lr.right() - 7, lr.top() + 4.5f); ch.lineTo(lr.right() - 4.5f, lr.centerY()); ch.lineTo(lr.right() - 7, lr.bottom() - 4.5f);
      c->drawPath(ch, lp);
    }
    // the meter's well (the MeterView child draws the levels)
    c->drawRRect(SkRRect::MakeRectXY(meterRect((int)i).makeOutset(1.5f, 1.5f), 2, 2), fillP(0xff0b0c0e));
    c->drawLine(0, std::floor(y + h) - 0.5f, w, std::floor(y + h) - 0.5f, lineP(0xff0f1012));
    }
    // lanes: name, live value, on/off, ✕
    for (size_t l = 0; l < t.lanes.size(); ++l) {
      const song::Lane& L = t.lanes[l];
      float ly = laneTopV((int)i, (int)l), lh = fS->fV.laneH;
      c->drawRect(SkRect::MakeXYWH(0, ly, w, lh), fillP(0xff15171a));
      if (ind > 0) c->drawRect(SkRect::MakeXYWH(0, ly, ind, lh), fillP(mix(grpCol[i] ? grpCol[i] : th.line, 0xff111214, 0.12f)));
      c->drawRect(SkRect::MakeXYWH(ind, ly, 18, lh), fillP(withAlpha(t.color, 0.55f)));
      c->save();
      c->clipRect(SkRect::MakeLTRB(ind + 22, ly, w - 50, ly + lh));
      const std::string own = t.name + " \xC2\xB7 ";  // the lane is under its track: without the track's name
      textAt(c, x, L.label.rfind(own, 0) == 0 ? L.label.substr(own.size()) : L.label, ind + 24, ly + 15, 11, L.off ? th.dis : th.lab);
      auto it = fS->liveValues.find(t.id + "|" + L.key);
      if (it != fS->liveValues.end()) {
        const song::Knob k = L.param ? song::findKnob(S->value().get("tracks"), L.key.substr(2)) : song::Knob();
        textAt(c, x, k ? k.text(it->second) : pct(it->second), ind + 24, ly + 30, 10, th.unit, true);
      }
      c->restore();
      for (int b = 0; b < 2; ++b) {
        SkRect br = laneButton((int)i, (int)l, b);
        bool lit = b == 0 && !L.off;
        hdrButton(c, x, br, b == 0 ? "" : "×", lit, 0xff2f9e57, 0xffffffff);
        if (b == 0) c->drawCircle(br.centerX(), br.centerY(), 3, fillP(lit ? 0xffffffff : 0xffd9dce2));
      }
      c->drawLine(0, std::floor(ly + lh) - 0.5f, w, std::floor(ly + lh) - 0.5f, lineP(0xff0f1012));
    }
  }
  // task WLP2: the add-track row over the Master (the web's + Audio / + Instrument)
  {
    SkRect ar = masterRect(5);
    if (ar.top() < clip.bottom() && ar.bottom() > clip.top()) {
      c->drawRect(ar, fillP(0xff16181b));
      for (int b = 6; b <= 7; ++b) {
        SkRect r = masterRect(b);
        hdrButton(c, x, r, "", false, 0, 0);
        const char* l = b == 6 ? "+  Audio" : "+  Instrument";
        textAt(c, x, l, r.centerX() - textW(x, l, 10.5f) / 2, r.centerY() + 3.8f, 10.5f, 0xffc9ccd3, false, true);
      }
    }
  }
  // task WLP2: the Master row (the web's .mhdr): speaker column, MASTER and its level, the master gain box, FX / Mixer / Map
  {
    SkRect mr = masterRect(0);
    if (mr.top() < clip.bottom() && mr.bottom() > clip.top()) {
      c->drawRect(mr, fillP(0xff1a1c1f));
      c->drawRect(SkRect::MakeXYWH(0, mr.top(), 18, mr.height()), fillP(0xff2a2d32));
      {  // the speaker / output picture
        SkPaint sp = lineP(0xffc9ccd3, 1.3f);
        sp.setAntiAlias(true);
        float cx = 9, cy = mr.top() + 14;
        c->drawCircle(cx, cy, 1.8f, fillP(0xffc9ccd3));
        c->drawArc(SkRect::MakeLTRB(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f), 135, 90, false, sp);
        c->drawArc(SkRect::MakeLTRB(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f), -45, 90, false, sp);
        c->drawArc(SkRect::MakeLTRB(cx - 7.5f, cy - 7.5f, cx + 7.5f, cy + 7.5f), 135, 90, false, sp);
        c->drawArc(SkRect::MakeLTRB(cx - 7.5f, cy - 7.5f, cx + 7.5f, cy + 7.5f), -45, 90, false, sp);
      }
      {  // MASTER, letter-spaced like the web
        float tx = 26;
        for (char ch : std::string("MASTER")) { std::string q(1, ch); textAt(c, x, q, tx, mr.top() + 16, 11, 0xffc9ccd3, false, true); tx += textW(x, q, 11) + 2.2f; }
        float lv = fS->masterLv;
        char d[16];
        std::snprintf(d, sizeof d, lv > 1e-5f ? "%.1f" : "-inf", lv > 1e-5f ? 20 * std::log10(lv) : 0.f);
        textAt(c, x, d, w - 22 - textW(x, d, 10.5f, true), mr.top() + 16, 10.5f, 0xff9a9ea7, true);
      }
      {  // the master gain box (drag sideways; -60 dB = off .. +6 dB)
        SkRect gr = masterRect(1);
        c->drawRRect(SkRRect::MakeRectXY(gr, 3, 3), fillP(0xff0d0e10));
        SkPaint rim = lineP(0xff2b2e34);
        rim.setAntiAlias(true);
        c->drawRRect(SkRRect::MakeRectXY(gr.makeInset(0.5f, 0.5f), 3, 3), rim);
        const double db = fS->fSong->masterDb;
        const float pos = float(std::clamp((db + 60) / 66, 0.0, 1.0));
        c->drawRect(SkRect::MakeLTRB(gr.left() + 2, gr.top() + 2, gr.left() + 2 + pos * (gr.width() - 4), gr.bottom() - 2), fillP(withAlpha(0xff4c7fe0, 0.75f)));
        char d[16];
        std::snprintf(d, sizeof d, db <= -60 ? "-inf" : "%.1f", db);
        textAt(c, x, std::string(d) + " dB", gr.left() + 6, gr.centerY() + 4, 11, 0xffeef0f3, true);
        float hx = gr.left() + 2 + pos * (gr.width() - 4);
        c->drawRect(SkRect::MakeXYWH(hx - 1, gr.top() + 1, 2, gr.height() - 2), fillP(0xfff4f5f7));
      }
      hdrButton(c, x, masterRect(2), "FX", false, 0, 0);
      hdrButton(c, x, masterRect(3), "Mixer", fS->fMixer && !fS->fMixer->hidden(), 0xff4c6fd8, 0xffffffff);
      {
        SkRect mb = masterRect(4);
        hdrButton(c, x, mb, "", false, 0, 0);
        textAt(c, x, "Map", mb.left() + 12, mb.centerY() + 3.8f, 10.5f, 0xffd9dce2, false, true);
        SkPaint cp = lineP(0xffd9dce2, 1.2f);
        cp.setAntiAlias(true);
        SkPath ch;
        ch.moveTo(mb.right() - 15, mb.centerY() - 1.5f); ch.lineTo(mb.right() - 12, mb.centerY() + 1.5f); ch.lineTo(mb.right() - 9, mb.centerY() - 1.5f);
        c->drawPath(ch, cp);
      }
      c->drawLine(0, std::floor(mr.bottom()) - 0.5f, w, std::floor(mr.bottom()) - 0.5f, lineP(0xff0f1012));
    }
  }
  // the group frames: a rounded line in the group's colour around the group's row and every row inside it
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (!t.group || t.hidden) continue;
    size_t e = i + 1;
    while (e < S->tracks.size() && S->tracks[e].depth > t.depth) ++e;
    float y0 = fS->fRowY[i] - fS->fV.y0, y1 = fS->fRowY[e] - fS->fV.y0;
    if (y0 > clip.bottom() || y1 < clip.top()) continue;
    SkPaint fp = lineP(withAlpha(t.color, 0.95f), 1.5f);
    fp.setAntiAlias(true);
    const float l = t.depth * 14.f + 0.75f;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, y0 + 0.75f, w - 1.5f, y1 - 0.75f), 8, 8), fp);
  }
  if (dropIndex >= 0) {  // where a dragged track lands
    float y = (dropIndex < (int)S->tracks.size() ? fS->fRowY[dropIndex] : fS->masterTop()) - fS->fV.y0;
    c->drawRect(SkRect::MakeXYWH(0, y - 1, w, 2), fillP(th.accent));
    if (!dropGroup.empty()) textAt(c, x, "into group", w - 80, y - 4, 10, th.accent);
  }
}

bool ArrHeaders::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->fSong.get();
  if (!S) return e.kind == PointerEvent::Down;
  if (e.kind == PointerEvent::Down) {
    fS->focus();
    fMoved = false;
    fDragTrack = -1;
    int lane = -1;
    if (e.button == 0 && (fMasterEdge = fS->masterEdge(p.y()))) { fS->masterDrag(0, fMasterEdge, p.y()); return true; }
    if (masterRect(5).contains(p.x(), p.y())) {  // task WLP2: + Audio / + Instrument
      if (fS->onCommand) {
        if (masterRect(6).makeOutset(1, 1).contains(p.x(), p.y())) fS->onCommand("track.newAudio");
        else if (masterRect(7).makeOutset(1, 1).contains(p.x(), p.y())) fS->onCommand("track.newInstrument");
      }
      return true;
    }
    if (masterRect(0).contains(p.x(), p.y())) {  // task WLP2: the Master row
      SkRect wr = winRect();
      if (masterRect(1).contains(p.x(), p.y())) {
        fMasterDrag = true;
        fP0 = p;
        fMasterDb0 = e.clicks >= 2 ? 0.0 : S->masterDb;
        return true;
      }
      if (masterRect(2).makeOutset(1, 1).contains(p.x(), p.y()) || masterRect(3).makeOutset(1, 1).contains(p.x(), p.y())) {
        if (fS->fMixer && fS->fMixer->hidden()) fS->toggleMixer();  // the master's effects live on the Mixer's Master strip
        if (masterRect(2).makeOutset(1, 1).contains(p.x(), p.y()) && fS->fMixer) fS->fMixer->openAddEffect(-1, {wr.left() + masterRect(2).left(), wr.top() + masterRect(2).bottom() + 2});
        invalidate();
        return true;
      }
      if (masterRect(4).makeOutset(1, 1).contains(p.x(), p.y())) {
        const SkRect r = masterRect(4);
        fS->masterMenu({wr.left() + r.left(), wr.top() + r.bottom() + 2});
        return true;
      }
      return true;
    }
    int ti = fS->trackAtY(p.y() + fS->fV.y0, &lane);
    if (ti < 0 || ti >= (int)S->tracks.size()) return true;
    SkRect wr = winRect();
    SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
    if (lane >= 0) {
      if (laneButton(ti, lane, 0).makeOutset(2, 2).contains(p.x(), p.y())) {
        const song::Lane& L = S->tracks[ti].lanes[lane];
        if (S->setLaneOff(ti, L.key, !L.off)) { fS->edited(false); fS->autoChanged(); }
      } else if (laneButton(ti, lane, 1).makeOutset(2, 2).contains(p.x(), p.y()) || e.button == 1) {
        if (e.button == 1) fS->laneMenu(ti, lane, at);
        else fS->laneRemoveAsk(ti, lane, at);
      }
      return true;
    }
    if (e.button == 1) { fS->trackMenu(ti, at); return true; }
    const std::vector<int> several = fS->severalTracks(ti);
    if (!several.empty() && !(e.mods & (kPrimary | kShift)))  // Mute, Solo and record on one of several selected tracks: all of them
      for (int b : {0, 1, 2}) {
        if (!buttonRect(ti, b).makeOutset(1, 1).contains(p.x(), p.y()) || (b == 2 && !partsOn(ti))) continue;
        if (b == 2) break;  // one track is armed at a time
        const char* k = b == 0 ? "mute" : "solo";
        const bool on = b == 0 ? !S->tracks[ti].mute : !S->tracks[ti].solo;
        if (S->editTracks(several, b == 0 ? "Mute tracks" : "Solo tracks", [&](fm::Value& t) { t = fm::objWith(t, fm::key(k), fm::Value::boolean(on)); })) fS->edited(true);
        return true;
      }
    if (fS->hdrGrid(ti))  // the parts only a grid layout has
      for (int k : {HpFreeze, HpByp, HpOut, HpSends, HpColor, HpPhase, HpMono}) {
        const SkRect r = gridRect(ti, k);
        if (r.isEmpty() || !r.makeOutset(1, 1).contains(p.x(), p.y())) continue;
        if (fS->onHdrPart && !fS->hdrState(ti, k).na) fS->onHdrPart(ti, k, {wr.left() + r.left(), wr.top() + r.bottom() + 2});
        invalidate();
        return true;
      }
    for (int b = 0; b < 2; ++b)
      if (buttonRect(ti, b).makeOutset(1, 1).contains(p.x(), p.y())) { fS->toggleTrack(ti, b == 0 ? "mute" : "solo"); return true; }
    if (partsOn(ti)) {  // task WLP2: record arm, e (devices), R (read automation), automation (volume lane), lanes
      const song::Track& T = S->tracks[ti];
      const bool grp = T.group || T.bus;
      if (buttonRect(ti, 2).makeOutset(1, 1).contains(p.x(), p.y())) {
        if (!grp) { fS->armTrack = fS->armTrack == T.id ? "" : T.id; fS->selectTrack(ti); fS->syncLiveTracks(); invalidate(); }
        return true;
      }
      if (buttonRect(ti, 3).makeOutset(1, 1).contains(p.x(), p.y())) {
        fS->selectTrack(ti);
        if (fS->onEditTrack) fS->onEditTrack(ti);
        invalidate();
        return true;
      }
      if (buttonRect(ti, 4).makeOutset(1, 1).contains(p.x(), p.y())) {
        bool anyOff = false;
        for (const song::Lane& L : T.lanes) anyOff |= L.off;
        bool changed = false;
        std::vector<std::string> keys;
        for (const song::Lane& L : T.lanes) keys.push_back(L.key);
        for (const std::string& k : keys) changed |= S->setLaneOff(ti, k, !anyOff);
        if (changed) { fS->edited(false); fS->autoChanged(); }
        invalidate();
        return true;
      }
      if (buttonRect(ti, 5).makeOutset(1, 1).contains(p.x(), p.y())) {
        const std::string k = "p:t:" + T.id + ":vol";
        bool shown = false;
        for (const song::Lane& L : T.lanes) shown |= L.key == k;
        S->showLane(ti, k, !shown);
        fS->edited(false);
        return true;
      }
      if (buttonRect(ti, 6).makeOutset(1, 1).contains(p.x(), p.y())) {
        SkRect lr = buttonRect(ti, 6);
        fS->trackMenu(ti, {wr.left() + lr.left(), wr.top() + lr.bottom() + 2});
        return true;
      }
      if (!grp && volRect(ti).contains(p.x(), p.y())) {  // the volume box: drag sideways (or up), double click = 0 dB
        fVolTrack = ti;
        fP0 = p;
        fVolV0 = e.clicks >= 2 ? 1.0 : T.vol;
        fS->touchParam(ti, "vol", fVolV0, 0);
        return true;
      }
    }
    if (S->tracks[ti].group && foldRect(ti).makeOutset(3, 3).contains(p.x(), p.y())) {
      if (S->setFold(ti, !S->tracks[ti].fold)) fS->edited(false);
      return true;
    }
    if (!S->tracks[ti].bus && partsOn(ti) && panRect(ti).contains(p.x(), p.y())) {  // the pan arc: drag up/right = right (a knob: Touch/Latch record it)
      fPanTrack = ti;
      fP0 = p;
      fPanV0 = e.clicks >= 2 ? 0.5 : (S->tracks[ti].pan + 1) / 2;
      fS->touchParam(ti, "pan", fPanV0, 0);
      return true;
    }
    if (e.mods & (kPrimary | kShift)) {  // several tracks, as in the web app
      std::set<std::string> ids = fS->trackSel;
      const std::string id = S->tracks[ti].id;
      const int from = fS->selTrack;
      if (e.mods & kPrimary) {
        if (ids.empty() && from >= 0 && from < (int)S->tracks.size()) ids.insert(S->tracks[from].id);
        if (!ids.erase(id)) ids.insert(id);
      } else {
        ids.clear();
        if (from >= 0 && from < (int)S->tracks.size())
          for (int i = std::min(from, ti); i <= std::max(from, ti); ++i) if (!S->tracks[i].hidden) ids.insert(S->tracks[i].id);
      }
      fS->setTrackSel(std::move(ids));
      return true;
    }
    fS->setTrackSel({});
    fS->selectTrack(ti);
    invalidate();
    fS->fTimeline->invalidate();
    fDragTrack = ti;
    fP0 = p;
    return true;
  }
  if (fMasterEdge && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    fS->masterDrag(e.kind == PointerEvent::Up ? 2 : 1, fMasterEdge, p.y());
    if (e.kind == PointerEvent::Up) fMasterEdge = 0;
    return true;
  }
  if (fMasterDrag && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {  // task WLP2: the Master gain box
    const float span = std::max(20.f, masterRect(1).width() - 4);
    double db = std::clamp(fMasterDb0 + ((p.x() - fP0.x()) - (p.y() - fP0.y())) / span * 66 * ((e.mods & kShift) ? 0.2 : 1.0), -60.0, 6.0);
    if (e.kind == PointerEvent::Up) {
      fMasterDrag = false;
      S->masterDb = fMasterDb0;  // the drag drew from the typed copy; the history gets one step from where it started
      S->label("Master level");
      S->setMasterDb(db);
      if (fS->fMixer) fS->fMixer->commit(false);
      fS->edited(false);
    } else {
      S->masterDb = db;  // drawn now, written to the history on release
    }
    if (fS->fMixer) fS->fMixer->live("@master", "gain", db <= -60 ? 0 : std::pow(10, -6.0 / 20) * std::pow(10, db / 20));
    invalidate();
    return true;
  }
  if (fVolTrack >= 0 && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    const float span = std::max(20.f, volRect(fVolTrack).width() - 8);
    double v = fVolV0 + ((p.x() - fP0.x()) - (p.y() - fP0.y())) / span * ((e.mods & kShift) ? 0.2 : 1.0);
    fS->touchParam(fVolTrack, "vol", v, e.kind == PointerEvent::Up ? 2 : 1);
    invalidate();
    if (e.kind == PointerEvent::Up) fVolTrack = -1;
    return true;
  }
  if (fPanTrack >= 0 && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    double v = fPanV0 + ((p.x() - fP0.x()) - (p.y() - fP0.y())) / 120.0;
    fS->touchParam(fPanTrack, "pan", v, e.kind == PointerEvent::Up ? 2 : 1);
    invalidate();
    if (e.kind == PointerEvent::Up) fPanTrack = -1;
    return true;
  }
  if (e.kind == PointerEvent::Move && fDragTrack >= 0 && window() && window()->captured() == this) {
    if (!fMoved && std::fabs(p.y() - fP0.y()) < 4) return true;
    fMoved = true;
    // the insertion point: between rows; over the middle of a group's row = into that group
    float yc = p.y() + fS->fV.y0;
    int ti = fS->trackAtY(yc);
    dropGroup.clear();
    if (ti < 0) dropIndex = (int)S->tracks.size();
    else {
      float top = fS->fRowY[ti], h = fS->fRowY[ti + 1] - top;
      const song::Track& t = S->tracks[ti];
      if (t.group && yc > top + h * 0.3f && yc < top + h * 0.7f && ti != fDragTrack) { dropIndex = ti + 1; dropGroup = t.id; }
      else {
        dropIndex = yc < top + h / 2 ? ti : ti + 1;
        while (dropIndex < (int)S->tracks.size() && S->tracks[dropIndex].hidden) ++dropIndex;
        // the group of the track right under the line (or the one above at a group's end)
        if (dropIndex < (int)S->tracks.size()) dropGroup = S->tracks[dropIndex].grp;
        else dropGroup.clear();
      }
    }
    invalidate();
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    if (fMoved && fDragTrack >= 0 && dropIndex >= 0) {
      std::string g = dropGroup;
      if (g == S->tracks[fDragTrack].id) g.clear();
      if (S->moveTrack(fDragTrack, dropIndex, g)) fS->edited();
    }
    dropIndex = -1;
    dropGroup.clear();
    fDragTrack = -1;
    invalidate();
    return true;
  }
  return false;
}

// ============================================================================================ ruler: locate + loop drawing

bool ArrRuler::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->fSong.get();
  const double b = fS->fV.x0 + p.x() / fS->fV.ppb;
  const bool free = e.mods & kShift;
  if (e.kind == PointerEvent::Down) {
    if (S && p.y() >= kRowA && p.y() < kRowB) {  // the loop strip (task WLP: the page's time row)
      if (e.button == 1 && b >= S->skipA && b < S->skipB) {  // task RST-A: the skipped part's own menu
        openMenu(*window(), fS->skipItems(), {winRect().left() + p.x(), winRect().top() + p.y()});
        return true;
      }
      if (e.button == 1) { fS->toggleLoop(); return true; }  // right click: loop on / off
      fLoopDraw = true;
      fLoopB0 = fS->snapBeat(b, free);
      fX0 = p.x();
      return true;
    }
    fS->locate(b);
    return true;
  }
  if (e.kind == PointerEvent::Move && window() && window()->captured() == this) {
    if (fLoopDraw) {
      if (std::fabs(p.x() - fX0) < 3) return true;
      double step = std::max(fS->snapStep(), 1 / 16.0), b1 = fS->snapBeat(b, free);
      double a = std::min(fLoopB0, b1), z = std::max(fLoopB0, b1);
      if (z - a < step) z = a + step;  // min length = the snap step
      S->setLoop(true, a, z, true);
      fS->engine().setLoop(true, a, z);
      fS->loopButton()->setOn(true);
      invalidate();
      fS->timeline()->invalidate();
      return true;
    }
    fS->locate(b);
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    if (fLoopDraw && std::fabs(p.x() - fX0) < 3) fS->locate(b);  // a click in the strip only locates
    if (fLoopDraw && S) { S->endGesture(); fS->edited(false); }
    fLoopDraw = false;
    return true;
  }
  return false;
}

}  // namespace fn::ui

// ============================================================================================ automation recording
namespace fn::ui {

void ArrangeScreen::setAutoRec(AutoRec m) {
  if (fRec.active) recFinish(fBeat);
  autoRec = m;
  if (fRecBtn) {
    fRecBtn->setText(m == AutoRec::Off ? "Auto: Read" : m == AutoRec::Touch ? "Auto: Touch" : "Auto: Latch");
    fRecBtn->setOn(m != AutoRec::Off);
  }
}

void ArrangeScreen::touchParam(int ti, const std::string& k, double v, int phase) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return;
  const bool vol = k == "vol";
  v = std::clamp(v, 0.0, vol ? 2.0 : 1.0);
  const std::string id = "t:" + fSong->tracks[ti].id + ":" + k;
  const double n = vol ? song::gainPos(v) : v;  // a lane draws the fader's travel, the song keeps the gain
  const Touched t = touchKnob(id, n, phase);
  if (t == Touched::Written) return;
  fSong->setTrackValue(ti, k.c_str(), vol ? v : v * 2 - 1, true);
  if (t == Touched::Free) sendKnob(song::findKnob(fSong->value().get("tracks"), id), n);
  fHeaders->invalidate();
  if (vol && masterTop() - fV.y0 < fTimeline->bounds().height()) fTimeline->invalidate(SkRect::MakeXYWH(0, masterTop() - fV.y0 + 30, fTimeline->bounds().width(), fV.masterH - 30));  // the Master lane follows the fader
  if (phase == 2) { fSong->endGesture(); refreshButtons(); pushAuto(); }
}

ArrangeScreen::Touched ArrangeScreen::touchKnob(const std::string& id, double v, int phase) {
  if (!fSong) return Touched::Free;
  const song::Knob k = song::findKnob(fSong->value().get("tracks"), id);
  if (!k) return Touched::Free;
  v = std::clamp(v, 0.0, 1.0);
  fLastKnob = id;
  const std::string lane = "p:" + id;
  const int ti = k.ti;
  if (phase == 0) fHeldKnob = id;
  const bool start = phase == 0 || phase == 3 || (phase == 1 && fHeldKnob == id && !fRec.active);  // 1: held on over the loop's end
  if (phase == 2) fHeldKnob.clear();
  if (start && playing() && autoRec != AutoRec::Off) {
    if (fRec.active && fRec.id != id) recFinish(fBeat);
    fRec.last = v;
    if (!fRec.active) {
      fRec = Rec{};
      fRec.active = true;
      fRec.track = ti;
      fRec.id = id;
      fRec.b0 = fBeat;
      fRec.last = v;
      auto it = fSong->pauto.find(id);
      if (it != fSong->pauto.end()) fRec.old = it->second;
      if (!fRec.old.empty()) {  // punch in from the old line
        song::Pt a; a.b = std::max(0.0, fRec.b0 - 1e-3); a.v = song::ptsAt(fRec.old, a.b, v);
        fRec.pts.push_back(a);
      }
      fSong->showLane(ti, lane, true);
      if (fSong->value().get("pautoOff").get(id).isBool()) fSong->setLaneOff(ti, lane, false);
      edited(false);
    }
    fRec.held = true;
    fRec.letGo = phase == 3 ? now() + 0.4 : 0;
    recStep(fBeat, true);
  } else if (phase == 0 || phase == 3) {
    // not recording: moving an automated knob turns its automation off (the page's override)
    auto it = fSong->pauto.find(id);
    if (it != fSong->pauto.end() && !it->second.empty() && !fSong->value().get("pautoOff").get(id).isBool()) {
      fSong->setLaneOff(ti, lane, true);
      edited(false);
      autoChanged();
    }
  }
  if (fRec.active && fRec.id == id) {
    fRec.last = v;
    sendKnob(k, v);
    if (phase == 2) { fRec.held = false; if (autoRec == AutoRec::Touch) recFinish(fBeat); }
    return Touched::Written;
  }
  if (std::find(fAutoPids.begin(), fAutoPids.end(), id) == fAutoPids.end()) return Touched::Free;
  sendKnob(k, v);
  return Touched::Moved;
}

void ArrangeScreen::recStep(double beat, bool force) {
  if (!fRec.active || !fSong) return;
  if (!fRec.pts.empty() && beat < fRec.pts.back().b - 0.05) { recFinish(fRec.pts.back().b); return; }  // the loop jumped back
  // a dot when the value moved (or once a beat while it holds): a long take stays small
  if (force || fRec.pts.empty() || (beat - fRec.pts.back().b >= 1 / 64.0 && std::fabs(fRec.last - fRec.pts.back().v) > 0.002) ||
      beat - fRec.pts.back().b >= 1) {
    song::Pt p; p.b = beat; p.v = fRec.last;
    fRec.pts.push_back(p);
  }
  const double a = fRec.b0 - 1e-3, e = std::max(beat, fRec.pts.back().b);
  std::vector<song::Pt> q;
  for (const song::Pt& p : fRec.old) if (p.b < a || p.b > e) q.push_back(p);
  q.insert(q.end(), fRec.pts.begin(), fRec.pts.end());
  // while writing, the line lives in the typed copy only (drawing, the engine's list); the history gets it once, at the end
  song::Pt hold; hold.b = beat; hold.v = fRec.last;
  if (beat > fRec.pts.back().b) q.push_back(hold);
  std::stable_sort(q.begin(), q.end(), [](const song::Pt& x, const song::Pt& y) { return x.b < y.b; });
  fSong->pauto[fRec.id] = q;
  fTimeline->invalidate();  // the engine follows the hand (sendKnob); the lane is its again when the writing ends
}

void ArrangeScreen::recFinish(double beat) {
  if (!fRec.active || !fSong) return;
  song::Pt p; p.b = std::max(beat, fRec.pts.empty() ? beat : fRec.pts.back().b); p.v = fRec.last;
  fRec.pts.push_back(p);
  std::vector<song::Pt> pts = song::simplifyPts(fRec.pts, 0.004);
  double gEnd = p.b;
  if (!fRec.old.empty()) {  // glide back to the old line
    song::Pt g; g.b = p.b + autoGlideMs / 1000.0 * fSong->bpm / 60.0; g.v = song::ptsAt(fRec.old, g.b, p.v);
    pts.push_back(g);
    gEnd = g.b;
  }
  const double a = fRec.b0 - 1e-3;
  std::vector<song::Pt> q;
  for (const song::Pt& o : fRec.old) if (o.b < a || o.b > gEnd + 1e-9) q.push_back(o);
  q.insert(q.end(), pts.begin(), pts.end());
  fSong->setPoints(fRec.track, "p:" + fRec.id, "", q, false, "Record automation");
  fRec = Rec{};
  edited(false);  // the devices and the Mixer show the lane again
  autoChanged();
}

void ArrangeScreen::prepareWarps() {
  if (!fSong) return;
  fSong->warpWav.clear();
  const std::string dir = fWorkDir + "/warp";
  std::error_code ec;
  for (const song::Track& t : fSong->tracks)
    for (const song::Clip& c : t.clips) {
      std::string key;
      if (fSong->warpJob(c, fWorkDir + "/audio", "", key).empty()) continue;
      char h[24];
      std::snprintf(h, sizeof h, "%016llx", (unsigned long long)std::hash<std::string>{}(key));
      const std::string wav = dir + "/w_" + h + ".wav", raw = dir + "/w_" + h + ".raw";
      if (std::filesystem::exists(wav, ec)) { fSong->warpWav[c.id] = wav; continue; }
      if (!fWarpTried.insert(h).second) continue;  // rendering, or it failed once: plays unwarped
      std::filesystem::create_directories(dir, ec);
      const std::string job = fSong->warpJob(c, fWorkDir + "/audio", raw, key);
      const double secs = std::strtod(key.c_str() + key.rfind(',') + 1, nullptr);
      auto au = fSong->audio.find(c.buf);
      const int sr = au != fSong->audio.end() ? (int)std::lround(au->second.sr) : 48000;
      ++*fWarpPending;
      song::Engine* eng = fEngine.get();
      fWarpThreads.emplace_back([eng, job, raw, wav, secs, sr, done = fWarpDone, pending = fWarpPending] {
        std::string r = eng->runJob(job);
        if (r.find("\"ok\":true") != std::string::npos && song::Song::warpRawToWav(raw, wav + ".part", secs, sr)) {
          std::error_code e;
          std::filesystem::rename(wav + ".part", wav, e);
          ++*done;
        }
        std::error_code e;
        std::filesystem::remove(raw, e);
        --*pending;
      });
    }
}

}  // namespace fn::ui

// ============================================================================================ corner (task WLP2)
namespace fn::ui {

void ArrCorner::paint(SkCanvas* c, const Ctx& x) {
  c->drawRect(bounds(), fillP(0xff16181b));
  c->drawLine(0, bounds().height() - 0.5f, bounds().width(), bounds().height() - 0.5f, lineP(0xff0f1012));
  for (int b = 0; b < 2; ++b) {
    SkRect r = button(b);
    bool on = b == 0 ? fS->autoZoom : fS->collapsed;
    hdrButton(c, x, r, "", on, 0xff3b6fd8, 0xffffffff);
    SkPaint ip = lineP(0xffe6e8ec, 1.3f);
    ip.setAntiAlias(true);
    const float l = r.left() + 7, rr2 = r.right() - 7;
    if (b == 0) {  // one tall row among thin ones
      c->drawRoundRect(SkRect::MakeLTRB(l, r.top() + 4, rr2, r.top() + 11), 1.5f, 1.5f, ip);
      c->drawLine(l, r.top() + 14, rr2, r.top() + 14, ip);
    } else {  // thin strips
      for (int q = 0; q < 3; ++q) c->drawLine(l, r.top() + 5.5f + q * 4, rr2, r.top() + 5.5f + q * 4, ip);
    }
  }
  hdrButton(c, x, controls(), "Controls", fS->hdrWindow() != nullptr, 0xff3b6fd8, 0xffffffff);
}

void ArrangeScreen::controlsMenu(SkPoint at) {
  static const char* const names[] = {"Picture", "Volume", "Pan", "Buttons (e, R, automation, lanes)"};
  static const char* const cmds[] = {"hdr.picture", "hdr.volume", "hdr.pan", "hdr.buttons"};
  std::vector<MenuItem> items;
  for (int i = 0; i < HdrCount; ++i) {
    MenuItem m;
    m.label = names[i];
    m.check = true;
    m.checked = hdrShow[i];
    m.run = [this, i] { if (onCommand) onCommand(cmds[i]); };
    items.push_back(std::move(m));
  }
  MenuItem w;
  w.label = "Track controls\u2026";
  w.sub = "Drag every part of the track headers where you want it";
  w.run = [this] { if (!hdrWindow()) toggleHdrWindow(); };
  items.push_back({"-"});
  items.push_back(std::move(w));
  if (window()) openMenu(*window(), std::move(items), at);
}

bool ArrCorner::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind == PointerEvent::Down && e.button == 1 && controls().contains(p.x(), p.y())) {  // the quick switches
    const SkRect wr = winRect(), r = controls();
    fS->controlsMenu({wr.left() + r.left(), wr.top() + r.bottom() + 2});
    return true;
  }
  if (e.kind != PointerEvent::Down || e.button != 0) return e.kind == PointerEvent::Down;
  if (button(0).makeOutset(2, 2).contains(p.x(), p.y())) { fS->setAutoZoom(!fS->autoZoom); fS->viewChanged(); invalidate(); }
  else if (button(1).makeOutset(2, 2).contains(p.x(), p.y())) { fS->setCollapsed(!fS->collapsed); invalidate(); }
  else if (controls().contains(p.x(), p.y())) fS->toggleHdrWindow();  // as in the web app: the Track controls window
  return true;
}
}  // namespace fn::ui

namespace fn::ui {
// ---- the Master lane (task RST-A)
int ArrangeScreen::masterEdge(float y) const {
  if (!fSong) return 0;
  const float top = masterTop() - fV.y0 + 30, h = fV.masterH - 30;
  return std::fabs(y - top) <= 3 ? 1 : std::fabs(y - top - h) <= 4 ? 2 : 0;
}

void ArrangeScreen::masterDrag(int phase, int edge, float y) {
  if (phase == 0) { fMasterSize = {edge, y, fV.masterH - 30, fV.y0}; return; }
  const float d = edge == 1 ? fMasterSize.y0 - y : y - fMasterSize.y0;
  const float h = std::clamp(fMasterSize.h0 + d, 64.f, 260.f), unit = std::max(1.f, fV.rowH * fTrackScale * 0.5f);
  if (h != fV.masterH - 30) setMasterScale(h / unit);
  if (phase == 2 && onMasterLook) onMasterLook();
}

void ArrangeScreen::setMasterScale(float s) {
  fMasterScale = std::clamp(s, 0.3f, 12.f);
  updateRows();
  viewChanged();
}

void ArrangeScreen::setMasterView(int view, bool beats) {
  master.view = view;
  master.beats = beats;
  if (fTimeline) fTimeline->invalidate();
}

void ArrangeScreen::masterMenu(SkPoint at) {
  std::vector<MenuItem> v;
  auto head = [&](const char* l) { MenuItem m; m.label = l; m.head = true; v.push_back(m); };
  auto look = [this](int view, bool beats) { setMasterView(view, beats); if (onMasterLook) onMasterLook(); };
  auto cmd = [this](const char* id) { return [this, id = std::string(id)] { if (onCommand) onCommand(id); }; };
  head("Master lane shows");
  const char* const names[] = {"Loudness map", "Waveform", "Colour waveform (low · mid · high)", "Outline waveform"};
  for (int i = 0; i < MasterMap::ViewCount; ++i) {
    MenuItem m;
    m.label = names[i];
    m.check = true;
    m.checked = master.view == i;
    m.run = [this, look, i] { look(i, master.beats); };
    v.push_back(m);
  }
  v.push_back({"-"});
  head("Grid and analysis");
  MenuItem b;
  b.label = "Beat and bar lines";
  b.check = true;
  b.checked = master.beats;
  b.run = [this, look] { look(master.view, !master.beats); };
  v.push_back(b);
  MenuItem a;
  a.label = mapRendering ? "Analysing…" : "Re-analyse now";
  a.sub = "Measures the whole song without playing it";
  a.disabled = mapRendering;
  a.run = [this] { drawMapNow(); };
  v.push_back(a);
  v.push_back({"Clear live loudness", [this] { master.clearHeard(); fTimeline->invalidate(); }});
  v.push_back({"Reset height", [this] { setMasterScale(1); if (onMasterLook) onMasterLook(); }});
  v.push_back({"-"});
  head("Reference song");
  MenuItem r;
  r.label = "Reference tracks…";
  r.sub = "Several at once, loudness matched";
  r.run = cmd("ref.panel");
  v.push_back(r);
  v.push_back({"Load a reference song…", cmd("ref.add")});
  const fm::Value refs = fSong ? fSong->value().get("refs") : fm::Value();
  const size_t n = refs.size();
  MenuItem o;
  o.label = "Reference on";
  o.check = true;
  o.checked = refIsOn && refIsOn();
  o.disabled = !n;
  o.sub = n && refs.at(0).get("name").isStr() ? std::string(refs.at(0).get("name").str()) : "none loaded";
  o.run = cmd("ref.flip");
  v.push_back(o);
  MenuItem x;
  x.label = "Remove reference";
  x.danger = true;
  x.disabled = !n;
  x.run = cmd("ref.remove");
  v.push_back(x);
  openMenu(*window(), std::move(v), at);
}

// the whole song measured without playing: 421Thalamus renders it once (as an export does), then a thread of its own works out
// each quarter beat; tick() takes the result
void ArrangeScreen::drawMapNow() {
  if (!fSong || mapRendering) return;
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path dir = fs::path(fWorkDir) / "map";  // this window's own folder: another open app must not write the same file
  fs::create_directories(dir, ec);
  master.update(*fSong);
  song::Engine::BounceJob b;
  b.rate = 48000;
  b.scene = fSong->sceneJson(b.rate, fSong->audioDir());
  b.out = (dir / "map.wav").string();
  b.from = 0;
  b.to = std::max(4.0, master.cells() / double(MasterMap::kPerBeat));
  b.tail = 0;
  mapRendering = true;
  fMapJob = std::make_shared<MapJob>();
  fTimeline->invalidate();
  animate();  // tick() polls the engine for the answer
  fEngine->bounce(b, dir.string(), [job = std::weak_ptr<MapJob>(fMapJob), map = fSong->tempo, bpm = fSong->bpm, n = master.cells(), mg = masterGainOf(*fSong), out = b.out](bool ok, std::string answer) {
    std::shared_ptr<MapJob> j = job.lock();
    if (!j) return;  // another song was opened meanwhile
    if (!ok) { j->error = answer.empty() ? "no answer" : answer; j->done = true; return; }
    std::thread([j, map, bpm, n, mg, out] {
      j->cells = MasterMap::analyse(out, map, bpm, n, mg);
      std::error_code e2;
      std::filesystem::remove(out, e2);
      j->done = true;
    }).detach();
  });
}
}  // namespace fn::ui
