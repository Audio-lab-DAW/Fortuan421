// Fortuan Native (task NUI stage 7): arrangement editing. Clip select / move / copy, clip edges (the tab beside the name
// = repeat, the edge below = resize: clip_tabs.cpp), repeats drawn as one clip, fades, scissors, glue, right-drag marquee,
// multi-delete, track groups (fold, drag in and out), archive, automation lanes (pencil, dots, trim, live value line,
// lane ✕ = remove or archive), clip envelopes and their menu, warp markers, loop drawing on the ruler.
// Every change goes through the song's edit history (song/edit.cpp); a drag is one undo step from press to release.
#include <algorithm>
#include <optional>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <functional>
#include <thread>

#include "arrange/range_box.h"
#include "core/ui/type_value.h"
#include "song/auto_trim.h"
#include "arrange/auto_editor.h"
#include "arrange/live_icons.h"
#include "core/live_parts.h"
#include "arrange/arrange.h"
#include "arrange/track_look.h"
#include "arrange/sections.h"
#include "arrange/notes_mark.h"

#include "devices/plug_face.h"
#include "../../dsp/al_level.h"
#include "ai/audio.h"
#include "arrange/lane_hand.h"
#include "arrange/lane_list.h"
#include "arrange/audio_bar.h"
#include "arrange/warp_bar.h"
#include "arrange/clip_info.h"
#include "arrange/draw_util.h"
#include "arrange/measure.h"
#include "arrange/quick.h"
#include "core/ui/materials.h"
#include "core/ui/label_text.h"
#include "mixer/mixer.h"
#include "mixer/blind.h"
#include "pianoroll/piano_roll.h"
#include "song/auto_random.h"
#include "song/shape.h"
#include "core/safe_text.h"
#include "include/effects/SkDashPathEffect.h"
#include "include/core/SkPath.h"
#include "include/core/SkPathEffect.h"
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

double valueAt(const std::vector<song::Pt>& p, double b, double def) { return song::ptsAt(p, b, def); }
double laneDef(const std::string& k) {
  if (k == "vol" || k.size() > 4 && k.compare(k.size() - 4, 4, ":vol") == 0) return 0.75;
  if (k == "pan" || k.size() > 4 && k.compare(k.size() - 4, 4, ":pan") == 0) return 0.5;
  if (k.size() > 5 && k.compare(k.size() - 5, 5, ":panr") == 0) return 1;  // a split pan: the right channel at the right
  return k == "cut" ? 1 : 0;
}
std::string pct(double v) { char t[16]; std::snprintf(t, sizeof t, "%d%%", (int)std::lround(v * 100)); return t; }
}  // namespace

// ============================================================================================ screen: commands

void ArrangeScreen::setTool(Tool t) {
  if (t == Tool::Warp && autoEd) autoEd->finish(true);
  if (t != Tool::Pointer && fAudioBar) fAudioBar->close();
  if (t != tool && inClip) inClip->close();
  tool = t;
  if (fToolBtn) { fToolBtn->setOn(t != Tool::Pointer); fToolBtn->tip = std::string("Left-click tool: ") + toolInfo(t).name + ". Right-click: back to the Pointer"; }
  if (t != Tool::Warp) warpClip.clear();
  if (t == Tool::Warp && warpClip.empty() && fSong && sel.size() > 1)  // several clips picked above each other: warped together
    for (const song::Track& k : fSong->tracks) {
      if (k.hidden) continue;
      for (const song::Clip& c : k.clips)
        if (!c.midi && sel.count(c.id) && warpRun(c.id).size() > 1) { const std::string id = c.id; openWarpView(id); break; }
      if (!warpClip.empty()) break;
    }
  if (fWarpBar) fWarpBar->sync();
  if (fClipBar) fClipBar->sync();
  if (fTimeline) fTimeline->invalidate();
  mixerFadersSync();
  frameStateChanged();
}

void ArrangeScreen::openWarpView(const std::string& clipId) {
  int ti, ci;
  if (!fSong || !fSong->findClip(clipId, ti, ci) || fSong->tracks[ti].clips[ci].midi) return;
  if (fPiano && fPiano->isOpen()) fPiano->close();  // never both open (the page's wzEnter closed the clip piano roll)
  if (!fSong->tracks[ti].clips[ci].warpOn && fSong->setWarp(clipId, true, nullptr, false)) edited();  // wzEnter: warp on
  warpClip = clipId;
  if (tool != Tool::Warp) setTool(Tool::Warp);
  else if (fWarpBar) fWarpBar->sync();
  warpClip = clipId;
  if (fWarpBar) fWarpBar->sync();
  if (sel.size() > 1 && sel.count(clipId)) linkPicked(clipId);
}

void ArrangeScreen::warpToggle(const std::string& id) {
  const std::string open = fWarpBar->clipId();
  if (fWarpBar->has(id)) { if (fSong->unlinkWarps({id})) edited(); return; }
  sel.clear();
  for (const std::string& k : fWarpBar->clips()) sel.insert(k);
  sel.insert(id);
  if (!linkPicked(open)) fTimeline->invalidate();
}

void ArrangeScreen::select(const std::vector<std::string>& ids, bool add) {
  if (fTimeline) fTimeline->hand().clearSelection();  // one kind of thing is selected at a time
  if (!add) sel.clear();
  selectSection(-1);
  for (const std::string& id : ids) sel.insert(id);
  // a repeat selects its whole chain (block move)
  if (fSong) {
    std::set<int> chains;
    for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (c.chain >= 0 && sel.count(c.id)) chains.insert(c.chain);
    if (!chains.empty()) for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (c.chain >= 0 && chains.count(c.chain)) sel.insert(c.id);
    std::set<std::string> ties;  // and a tied clip the ones it is tied to
    for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (c.tied && sel.count(c.id)) ties.insert(c.tie);
    if (!ties.empty()) for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) if (c.tied && ties.count(c.tie)) sel.insert(c.id);
  }
  fTimeline->invalidate();
  if (fClipBar) fClipBar->sync();
  if (fWarpBar) fWarpBar->sync();
  if (autoEd && ids.size() == 1 && !add) autoEd->clipPicked(ids[0]);  // the Automation editor follows the clip that is clicked
  if (onSelection) onSelection();
}

void ArrangeScreen::refreshButtons() {
  if (!fSong) return;
  fUndoBtn->setEnabled(fSong->canUndo());
  fRedoBtn->setEnabled(fSong->canRedo());
  fUndoBtn->tip = fSong->canUndo() ? "Undo " + fSong->undoLabel() : "Nothing to undo";
  fRedoBtn->tip = fSong->canRedo() ? "Redo " + fSong->redoLabel() : "Nothing to redo";
  if (const int off = fSong->lanesOff(); off != fLanesOff) {
    fLanesOff = off;
    fBackBtn->tip = off ? "Back to automation: " + std::to_string(off) + (off == 1 ? " lane is" : " lanes are") + " off and will play again" : "Back to automation: lights up when a lane is off, for example after you moved its knob by hand";
    if (const BarControl* k = findControl("top.backToAutomation")) {
      const_cast<BarControl*>(k)->tip = fBackBtn->tip;
      if (k->named && pref) fBackBtn->tip = pref("ui.name." + k->id) + ". " + k->tip;  // a renamed button keeps its name in front
    }
    fBackBtn->setOn(off > 0);
    fBackBtn->invalidate();
  }
  historySeen();
  static_cast<BoxButton*>(fArchBtn)->holds(fSong->arch.size());
  fArchBtn->setText(fSong->arch.empty() ? "Archive" : "Archive (" + std::to_string(fSong->arch.size()) + ")");
  fName->setText((fSong->dirty() ? "• " : "") + fSong->name);
  frameStateChanged();
}

void ArrangeScreen::edited(bool reload) {
  if (!fSong) return;
  ++phEpoch;
  syncLive();
  if (int a, b; !sel.empty() && fSong->findClip(*sel.begin(), a, b)) { for (ArrOverview* o : fOverviews) o->editedAt(fSong->tracks[(size_t)a].clips[(size_t)b].start); }
  // drop selected clips that are gone
  for (auto it = sel.begin(); it != sel.end();) { int a, b; it = fSong->findClip(*it, a, b) ? std::next(it) : sel.erase(it); }
  selTrack = std::clamp(selTrack, 0, std::max(0, (int)fSong->tracks.size() - 1));
  updateRows();
  songChanged(reload);
  if (fTempoGrab < 0) fTempo->setValue(tempoShown(fBeat));
  { bool on = false; double a, b; loopNow(on, a, b); fLoopBtn->setOn(on); }
  fMixer->songChanged();
  if (fClipBar) fClipBar->sync();
  if (fAudioBar) fAudioBar->sync();
  if (inClip) inClip->sync();
  if (fWarpBar) fWarpBar->sync();
  if (onInClip) onInClip();
  if (autoEd) autoEd->songEdited();
}

void ArrangeScreen::liveEdited() {
  // a drag step: only the timeline redraws (rows when a clip changes track); the rest follows on release
  updateRows();
  fTimeline->invalidate();
}

void ArrangeScreen::backToAutomation() {
  if (!fSong) return;
  const int n = fSong->lanesOff();
  if (!fSong->lanesOn()) return;
  edited(false);
  autoChanged();
  if (window()) window()->notify("Automation is back on " + std::to_string(n) + (n == 1 ? " lane" : " lanes"), 1);
}

void ArrangeScreen::autoChanged() {
  if (!fSong) return;
  refreshButtons();
  fTimeline->invalidate();
  fHeaders->invalidate();
  pushAuto();
  updateLiveValues(fBeat);
  if (autoEd) autoEd->songEdited();
  if (onAutoChanged) onAutoChanged();
}

void ArrangeScreen::trimShown(const std::string& track, const std::string& key) {
  updateLiveValues(fBeat);
  const int t = fSong->trackIndex(track);
  if (t < 0) return;
  for (size_t l = 0; l < fSong->tracks[t].lanes.size(); ++l) if (fSong->tracks[t].lanes[l].key == key) fHeaders->laneChanged(t, (int)l);
  fTimeline->overlayMoved();
}

void ArrangeScreen::laneHeld() {
  if (!playing()) return;  // the release sends it
  const double t = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
  if (t - fHeldSent < 0.05) return;
  fHeldSent = t;
  pushAuto();
}

void ArrangeScreen::plugMoved(bool based) {
  if (!fSong || fRec.active) return;
  if (based) { pushAuto(); return; }
  for (const std::string& id : fAutoPids)
    if (dev::plugParam(id.substr(id.rfind(':') + 1))) { pushAuto(); return; }
}

void ArrangeScreen::envelopesChanged(bool) {
  edited(true);
  updateLiveValues(fBeat);
}

void ArrangeScreen::dropClipSelection() {
  if (sel.empty()) return;
  sel.clear();
  fTimeline->invalidate();
  if (fClipBar) fClipBar->sync();
  if (fWarpBar) fWarpBar->sync();
}

double ArrangeScreen::laneRest(const song::Lane& L) const {
  if (L.param && fSong)
    if (const song::Knob k = song::findKnob(fSong->shown().get("tracks"), song::laneKnob(L.key.substr(2)))) return k.base();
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
  a.silent = &fAutoSilent;
  fAutoSilent.clear();
  a.live = true;
  if (fRec.active) { a.held = fRec.id; a.heldV = fRec.last; for (const Rec& r : fRecAlong) a.along[r.id] = r.last; }
  else if (!fMixHeld.empty()) { a.held = fMixHeld; a.heldV = fMixHeldV; }
  if (fPartPlay.on()) a.parts = &fPartsAuto;
  fMixPush = false;
  std::string l = fSong->autoListJson(a), rest;
  if (!fresh) {
    for (const std::string& id : fAutoPids) {
      if (std::find(pids.begin(), pids.end(), id) != pids.end()) continue;
      if (id == "ms") {
        char g[64];
        std::snprintf(g, sizeof g, "{\"n\":\"@master\",\"k\":\"gain\",\"v\":%.9g}", fMixHeld == id ? fMixHeldV : fSong->masterGainNow(fSong->masterDb, true));
        rest += (rest.empty() ? "" : ",") + std::string(g);
        continue;
      }
      const song::Knob k = song::findKnob(song::knobTracks(fSong->shown(), id), id);
      if (!k) continue;
      const auto hand = fPartsAuto.hand.find(id);  // a macro of Live's part is in the hand
      std::string e = song::knobParam(k, fRec.active && fRec.id == id ? fRec.last : a.along.count(id) ? a.along[id] : fMixHeld == id ? fMixHeldV : hand != fPartsAuto.hand.end() ? hand->second : k.base(), k.ti < (int)fSong->tracks.size() ? fSong->liveGain(k.ti) : 1);
      if (!e.empty()) rest += (rest.empty() ? "" : ",") + e;
    }
  }
  fAutoPids = std::move(pids);
  const bool same = !fresh && rest.empty() && l == fAutoText;
  fAutoText = l;
  if (!same) fEngine->setAuto(l, rest.empty() ? rest : "[" + rest + "]");
  if (!fresh) sendSectionMix();
}

// a knob in the hand, heard now
void ArrangeScreen::sendKnob(const song::Knob& k, double n) {
  if (k.kind == song::Knob::Mod) { laneHeld(); return; }  // a modulator's dial is part of what it moves: the list goes again, at most 20 times a second
  if (std::find(fAutoPids.begin(), fAutoPids.end(), k.pid) != fAutoPids.end()) {
    char b[32];
    std::snprintf(b, sizeof b, ",\"b\":%.6g}", n);
    fEngine->autoBase("{" + song::knobAddress(k) + b);
    return;
  }
  std::string e = song::knobParam(k, n, fSong->liveGain(k.ti));
  if (!e.empty()) fEngine->params("[" + e + "]");
}

double ArrangeScreen::knobMovedAgo(const std::string& pid) const {
  auto it = fMoved.find(pid);
  return it == fMoved.end() ? -1 : std::chrono::duration<double>(std::chrono::steady_clock::now() - it->second).count();
}

bool ArrangeScreen::knobOwned(const std::string& pid) const {
  if (!fSong) return false;
  if (double v; liveKnob(pid, v)) return true;
  if (playing() && writesAuto(song::findKnob(fSong->shown().get("tracks"), pid).ti)) return true;
  auto it = fSong->pauto.find(pid);
  return (it != fSong->pauto.end() && !it->second.empty()) || std::find(fAutoPids.begin(), fAutoPids.end(), pid) != fAutoPids.end();
}

ArrangeScreen::KnobLook ArrangeScreen::knobLook(const std::string& pid) const {
  KnobLook o;
  if (!fSong) return o;
  auto it = fSong->pauto.find(pid);
  if (it != fSong->pauto.end() && !it->second.empty()) {
    o.lane = true;
    o.on = !fSong->laneOff(pid);
    o.v = song::ptsAtPass(it->second, fBeat, 0, fSong->pass, pid);
  }
  if (liveKnob(pid, o.v)) o.lane = o.on = true;  // a macro of the part that plays
  const int ti = fSong->trackIndex(song::pidTrack(pid));
  if (ti >= 0) {
    // while the song stands, the modulators go on by the clock (Ilja, 22 Dec 2026: always show them moving); playing,
    // they are where the song is
    const double bps = fSong->tempo.bpmAt(fBeat) / 60;
    const double idle = playing() ? 0 : std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const fm::Value T = fSong->shown().get("tracks").at((size_t)ti);
    song::PartAt part;
    double b = fBeat;
    const fm::Value M = T.get("mods");
    bool by = false;
    for (size_t i = 0; i < M.size() && !by; ++i) by = song::modByPart(M.at(i));
    by = by && partAtNow(fSong->tracks[(size_t)ti].id, part);
    if (by && fPartPlay.held(fSong->tracks[(size_t)ti].id)) fPartPlay.heldBeat(fSong->tracks[(size_t)ti].id, b);
    o.mod = song::modReach(T, pid, b + idle * bps, fSong->tempo.secOf(fBeat) + idle, bps, by ? &part : nullptr);
  }
  if (!playing()) o.mod.live = false;
  return o;
}

bool ArrangeScreen::showKnobLane(const std::string& pid, bool live) {
  if (!fSong) return false;
  const int ti = fSong->trackIndex(song::pidTrack(pid));
  if (ti < 0 || !song::findKnob(fSong->shown().get("tracks"), pid)) return false;
  const std::string key = "p:" + (live ? song::kLiveLane : "") + pid;
  if (fSong->showLane(ti, key, true)) edited(false);
  selectTrack(ti);
  const auto& L = fSong->tracks[ti].lanes;
  for (size_t l = 0; l < L.size(); ++l) {
    if (L[l].key != key) continue;
    const float top = laneTop(ti, (int)l), h = fTimeline->frame().height();
    if (h > 0 && (top < fV.y0 || top + laneHeight(ti, (int)l) > fV.y0 + h)) fV.y0 = std::clamp(top - h / 2, 0.f, std::max(0.f, contentHeight() - h));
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
  for (const song::Knob& k : song::knobsOf(fSong->shown().get("tracks"), ti)) {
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
    if (k.kind == song::Knob::Vol || k.kind == song::Knob::Pan || k.kind == song::Knob::Own) { out.push_back(m); continue; }
    if (k.kind == song::Knob::Send) { m.label = k.label.substr(std::string("Send to ").size()); sends.kids.push_back(m); continue; }
    const std::string id = k.kind == song::Knob::Mod ? k.pid.substr(0, k.pid.size() - k.key.size()) : k.pid.substr(0, k.pid.rfind(':'));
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
  if (!fSong->sections.empty()) {  // the same knobs' Live lanes, those that have an open lane or a line of their own
    MenuItem live{"Live automation"};
    for (const song::Knob& k : song::knobsOf(fSong->shown().get("tracks"), ti)) {
      const std::string key = "p:" + song::kLiveLane + k.pid;
      const auto L = fSong->pauto.find(key.substr(2));
      const bool drawn = L != fSong->pauto.end() && !L->second.empty(), open = shown.count(key) > 0;
      if (!drawn && !open && !shown.count("p:" + k.pid) && k.kind != song::Knob::Vol && k.kind != song::Knob::Pan) continue;
      MenuItem m{k.name(), [this, ti, key, pid = k.pid, open] {
        if (!open) showKnobLane(pid, true);
        else if (fSong->showLane(ti, key, false)) edited(false);
      }};
      m.check = true;
      m.checked = open;
      if (drawn && !open) m.shortcut = "drawn";
      live.kids.push_back(std::move(m));
    }
    live.sub = "played only in Live, a line per part";
    out.push_back(std::move(live));
  }
  return out;
}

void ArrangeScreen::updateLiveValues(double beat, bool numbers) {
  if (!fSong) return;
  // a new pass of the song: the lanes with random dots show what they picked
  if (const uint32_t pass = playing() ? fEngine->pass() : 0; pass != fSong->pass) {
    fSong->pass = pass;
    for (size_t i = 0; i < fSong->tracks.size(); ++i)
      for (size_t l = 0; l < fSong->tracks[i].lanes.size(); ++l)
        if (const song::Lane& L = fSong->tracks[i].lanes[l]; L.param && !fSong->tracks[i].hidden)
          if (auto it = fSong->pauto.find(L.key.substr(2)); it != fSong->pauto.end() && song::anyRandom(it->second))
            fTimeline->invalidate(SkRect::MakeXYWH(fTimeline->area().left(), laneTop((int)i, (int)l) - (float)fV.y0 - 1, fTimeline->area().width(), laneHeight((int)i, (int)l) + 2));
  }
  for (size_t i = 0; i < fSong->tracks.size(); ++i) {
    const song::Track& t = fSong->tracks[i];
    for (size_t l = 0; l < t.lanes.size(); ++l) {
      const song::Lane& L = t.lanes[l];
      std::string k = t.id + "|" + L.key;
      double v = -1;
      if (L.param) {
        auto it = fSong->pauto.find(L.key.substr(2));
        if (it != fSong->pauto.end() && !it->second.empty()) v = song::ptsAtPass(it->second, beat, 0, fSong->pass, it->first);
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
  updateHdrNumbers();
}

void ArrangeScreen::updateHdrNumbers() {
  if (onNumbers) onNumbers();
  if (fSong->pauto.empty() && !fSong->mixesOn() && !fPartPlay.on()) { fHdrDrawn.clear(); return; }
  for (size_t i = 0; i < fSong->tracks.size(); ++i) {
    const song::Track& t = fSong->tracks[i];
    double v = volNow(t), p = panNow(t), own = t.pan;
    if (t.split) {  // one number for both sides: any of the three lanes moves it
      const SplitPan::Sides s = sidesNow(t);
      p = s.l + 8 * s.r;
      own = song::panSide(t.panL, t.pan) + 8 * song::panSide(t.panR, t.pan);
    }
    auto it = fHdrDrawn.find(t.id);
    if (it == fHdrDrawn.end()) {
      if (v == t.vol && p == own) continue;  // nothing automated, or it stands where the track does
      it = fHdrDrawn.emplace(t.id, std::pair{t.vol, own}).first;
    }
    if (std::fabs(song::gainPos(v) - song::gainPos(it->second.first)) > 0.002) { it->second.first = v; fHeaders->boxMoved((int)i, false); }
    if (std::fabs(p - it->second.second) > 0.01) { it->second.second = p; fHeaders->boxMoved((int)i, true); }
  }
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
  if (ok && onSaved) onSaved();
  if (errOut) *errOut = err;
  if (window()) window()->notify(ok ? "Saved " + fm::pf::baseOf(fSong->path) : "Could not save: " + err, ok ? 1 : 3);
  refreshButtons();
  return ok;
}

void ArrangeScreen::deleteSelection() {
  if (rangeDelete()) return;  // task W1-C
  if (fSong && fTimeline->hand().deleteSelected()) return;  // selected automation dots or envelopes
  if (!fSong || sel.empty()) return;
  if (fSong->deleteClips(selected())) { sel.clear(); edited(); }
}
void ArrangeScreen::deletePress() {
  if (tool == Tool::Warp && deletePickedWarp()) return;  // the marker last taken, or all the picked ones
  double ra, rb;
  if (timeRange(ra, rb) || !sel.empty() || (fSong && fTimeline->hand().any())) { deleteSelection(); return; }  // selected dots and envelopes too
  if (!fSong || fMode != Mode::Arrangement || selTrack < 0 || selTrack >= (int)fSong->tracks.size()) return;
  std::vector<std::string> ids;
  for (int i : severalTracks(selTrack)) ids.push_back(fSong->tracks[i].id);
  if (ids.empty()) ids.push_back(fSong->tracks[selTrack].id);
  deleteTracksAsk(std::move(ids));
}
SkRect ArrangeScreen::trackSpot(int ti) const {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return SkRect::MakeEmpty();
  if (fMixer && !fMixer->hidden())  // the Mixer lies over the tracks
    for (MixerStrip* s : fMixer->strips())
      if (s->track() == ti && !s->hidden()) {
        SkRect r = s->winRect();
        return r.intersect(fMixer->winRect()) && r.width() > 8 ? r : SkRect::MakeEmpty();
      }
  if (!fHeaders || fHeaders->hidden()) return SkRect::MakeEmpty();
  const SkRect h = fHeaders->winRect();
  SkRect r = SkRect::MakeXYWH(h.left(), h.top() + rowTop(ti) - fV.y0, h.width(), rowHeight(ti));
  return r.intersect(h) && r.height() > 4 ? r : SkRect::MakeEmpty();
}
void ArrangeScreen::deleteTracksAsk(std::vector<std::string> ids) {
  if (!fSong || !window()) return;
  bool holds = false;
  int first = -1;
  for (const std::string& id : ids) {
    const int i = fSong->trackIndex(id);
    if (i < 0) continue;
    if (first < 0 || i == selTrack) first = i;
    const song::Track& t = fSong->tracks[i];
    holds |= t.group || !t.clips.empty() || !t.fx.empty() || !t.lanes.empty();
  }
  if (first < 0) return;
  const bool one = ids.size() == 1;
  auto gone = [this, ids, one](bool archive) {  // by id: the song may have changed while the question was open
    if (!fSong) return;
    const size_t steps = fSong->history().undoSteps().size();
    int n = 0;
    for (auto it = ids.rbegin(); it != ids.rend(); ++it) {
      const int i = fSong->trackIndex(*it);
      if (i < 0) continue;
      if (archive ? fSong->archiveTrack(i) : !one && fSong->tracks[i].group ? fSong->ungroup(i) : fSong->deleteTrack(i)) ++n;
    }
    if (!n) return;
    if (!one) { fSong->squashSince(steps, archive ? "Archive tracks" : "Delete tracks"); setTrackSel({}); }
    edited();
    if (window()) window()->notify(archive ? "Archived. Bring it back with the Archive button at the top." : one ? "Track deleted. Press \u2318Z to undo." : "The tracks are deleted. Press \u2318Z to undo.", 1);
  };
  if (!holds) { gone(false); return; }
  const song::Track& t = fSong->tracks[first];
  openAsk(*window(), trackSpot(first), !one ? "Delete " + std::to_string(ids.size()) + " tracks?" : t.group ? "Delete this group?" : "Delete this track?",
          one ? "\u201c" + t.name + "\u201d has " + (t.group ? "tracks in it, and they go with it" : "clips, effects or automation on it") + ". Archive keeps it, silent, for later."
              : "They have clips, effects or automation on them. Archive keeps them, silent, for later.",
          {"Keep", "Archive", "Delete"}, [gone](int b) { if (b > 0) gone(b == 1); });
}
void ArrangeScreen::duplicateSelection() {
  if (rangeDuplicate()) return;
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
  if (fSong) glueIds(selected());
}
void ArrangeScreen::copySelection(bool cut) {
  if (rangeCopy(cut)) { fTimeline->hand().dropClipboard(); return; }
  if (fSong && fTimeline->hand().copyDots()) { fRangeClip.clear(); if (cut) fTimeline->hand().deleteSelected(); return; }
  if (!fSong || sel.empty()) return;
  fTimeline->hand().dropClipboard();  // Paste pastes what was copied last
  fRangeClip.clear();
  double first;
  int ft;
  fClipboard = fSong->copyClips(selected(), first, ft);
  fClipboardRows.clear();
  for (const fm::Value& v : fClipboard) fClipboardRows.push_back((int)v.get("_t").num() - ft);
  if (cut && fSong->cutOut(selected())) { sel.clear(); edited(); }
}
void ArrangeScreen::paste() {
  if (rangePaste()) return;
  if (fSong && fTimeline->hand().hasClipboard()) { fTimeline->hand().pasteDots(snapBeat(fCursor, false)); return; }
  if (!fSong || fClipboard.empty()) return;
  auto ids = fSong->pasteClips(fClipboard, fClipboardRows, snapBeat(fCursor, false), selTrack);
  select(ids, false);
  edited();
  lanesNote();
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

std::string ArrangeScreen::instrumentOf(int ti) const {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || fSong->tracks[(size_t)ti].kind != "inst") return {};
  const fm::Value I = fSong->trackValue(ti).get("inst");
  if (!I.isObj()) return {};
  const std::string type(I.get("preset").str());
  return type.empty() || !instName ? type : instName(type);
}

std::string ArrangeScreen::outputOf(int ti) const {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return {};
  const song::Track& t = fSong->tracks[(size_t)ti];
  const std::string& to = t.out.empty() ? t.grp : t.out;
  const int at = to.empty() || to == "master" ? -1 : fSong->trackIndex(to);
  return at < 0 ? "Master" : shownName(fSong->tracks[(size_t)at].id, fSong->tracks[(size_t)at].name);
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
  fHeaders->swell();
  fTimeline->invalidate();  // the light band behind their clips, and how many there are
  if (!fMixer->hidden()) fMixer->valuesChanged();  // the Mixer shows the same selection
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
    if (!t.bus && !t.group) {
      MenuItem v;
      v.label = t.versions.empty() ? "Track versions" : "Track versions (" + std::to_string(t.versions.size()) + ")";
      versionsMenu(ti, v.kids);
      items.push_back(std::move(v));
    }
    if (fPiano) {  // stage 10b: takes, the chord lane row (step clips and following the chords stand further up)
      std::vector<MenuItem> more;
      fPiano->trackMenuMore(ti, more);
      for (MenuItem& m : more)
        if (std::none_of(items.begin(), items.end(), [&](const MenuItem& o) { return o.label == m.label; })) items.push_back(std::move(m));
    }
  }
  if (!tm.several && onTrackPresets) items.push_back({"Track presets…", [this, ti, at] { onTrackPresets(ti, at); }});
  if (!tm.several && onChannelPresets) items.push_back({"Channel presets…", [this, ti, at] { onChannelPresets(ti, at); }});
  if (!tm.end.empty()) items.push_back({"-"});
  for (MenuItem& m : tm.end) items.push_back(std::move(m));
  openMenu(*window(), items, at);
}

// the inner warp marker under x (its second in the recording), -1 = none: in the warp view anywhere on its line, else on its handle
double ArrTimeline::warpMarkerAt(const song::Clip& c, const ArrHit& h, float x) const {
  if (!c.warpOn || c.warp.size() < 3) return -1;
  auto [lo, hi] = std::minmax_element(c.warp.begin(), c.warp.end(), [](const song::WarpPt& a, const song::WarpPt& b) { return a.s < b.s; });
  const song::WarpPt* m = nullptr;
  if (h.zone == ArrHit::WarpMarker) m = &c.warp[(size_t)h.marker];
  else if (fS->tool == ArrangeScreen::Tool::Warp && fS->warpBar() && fS->warpBar()->has(c.id)) {
    float best = 5;
    for (const song::WarpPt& q : c.warp)
      if (const float d = std::fabs(xOf(c.start + q.b - c.off) - x); d < best) { best = d; m = &q; }
  }
  return m && m->s > lo->s && m->s < hi->s ? m->s : -1;
}

void ArrangeScreen::clipMenu(const std::string& id, SkPoint at, double marker) {
  auto items = clipItems(id);
  if (marker >= 0 && !items.empty()) {
    MenuItem m;
    int ti, ci;
    const bool many = tool == Tool::Warp && warpPicks.size() > 1 && fSong->findClip(id, ti, ci) && warpPicked(fSong->tracks[ti].clips[ci], marker);
    m.label = many ? "Delete the " + std::to_string(warpPicks.size()) + " picked warp markers" : "Delete this warp marker";
    m.run = [this, id, marker, many] { if (many) deletePickedWarp(); else deleteWarpMarker(id, marker); };
    items.push_back({"-"});
    items.push_back(m);
  }
  if (!items.empty() && window()) openMenu(*window(), items, at);
}

std::vector<MenuItem> ArrangeScreen::clipItems(const std::string& id) {
  int ti, ci;
  if (!fSong || !fSong->findClip(id, ti, ci)) return {};
  if (!sel.count(id)) select({id}, false);
  const song::Clip& c = fSong->tracks[ti].clips[ci];
  std::vector<MenuItem> items;
  auto add = [&](const std::string& l, std::function<void()> f, const std::string& sc = "", bool danger = false) {
    MenuItem m; m.label = l; m.run = std::move(f); m.shortcut = sc; m.danger = danger; items.push_back(m);
  };
  if (c.midi) { std::string cid = id; add("Open in piano roll", [this, cid] { openPianoRoll(cid); }, "=view.noteEditor"); items.push_back({"-"}); }
  add("Split at playhead", [this] { splitAtPlayhead(); }, "=clip.split");
  add("Duplicate", [this] { duplicateSelection(); }, "=clip.duplicate");
  if (liveParts && !fSong->liveOn) {  // these lines lead into the parts that are put away (core/live_parts.h)
    const std::string cid = id;
    add(sel.size() > 1 ? "Copy " + std::to_string(sel.size()) + " clips to Live" : "Copy to Live", [this, cid] { toLive(cid); });
  }
  if (liveParts && sel.size() == 1) {
    std::string cid0 = id;
    add("Copy to the Clips view", [this, cid0] { toSlot(cid0); });
  }
  if (sel.size() > 1) add("Join clips", [this] { glueSelection(); }, "=clip.glue");
  add(c.mute ? "Unmute" : "Mute", [this] { if (fSong->muteClips(selected())) edited(); });
  if (c.chain >= 0) {
    add("Make this repeat a single clip", [this, rid = std::string(id)] {
      if (!fSong->unlockRepeat(rid)) return;
      select({rid}, false);
      edited();
      if (window()) window()->notify("This repeat is a single clip now: it moves and edits on its own.", 1);
    });
    add("Make all repeats separate clips", [this, n = c.repN] {
      if (!fSong->unchainClips(selected())) return;
      edited();
      if (window()) window()->notify(std::to_string(n) + " separate clips now. They stay linked copies: right-click, Make unique to edit one on its own.", 1);
    });
  }
  if (fSong->loopB > fSong->loopA) add("Crop to the loop range", [this] { if (fSong->cropClips(selected(), fSong->loopA, fSong->loopB)) edited(); });
  if (!c.midi) {
    items.push_back({"-"});
    std::string cid = id;
    MenuItem wm; wm.label = "Warp";
    { MenuItem o; o.label = "Open the warp view (inside the clip)"; o.run = [this, cid] { if (warpRun(cid).size() < 2) select({cid}, false); openWarpView(cid); }; wm.kids.push_back(o); }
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
  if (clipMenuBuild) items = clipMenuBuild(id, std::move(items));
  return items;
}

void ArrangeScreen::laneMenu(int ti, int li, SkPoint at) {
  if (fSong && window()) openMenu(*window(), laneMenuItems(ti, li), at);
}

std::vector<MenuItem> ArrangeScreen::laneMenuItems(int ti, int li) {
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
        if (L.liveOnly) {  // each part's line by itself
          std::vector<song::Pt> all;
          for (int i = 0; i < (int)fSong->sections.size(); ++i) {
            const song::Section& s = fSong->sections[(size_t)i];
            std::vector<song::Pt> own;
            for (song::Pt p : it->second) if (fSong->partOfBeat(p.b) == i) { p.b -= s.start; own.push_back(p); }
            if (!own.empty()) for (song::Pt& p : own = f(own, s.len)) { p.b = s.start + std::clamp(p.b, 0.0, s.len - 1e-3); all.push_back(p); }
          }
          std::stable_sort(all.begin(), all.end(), [](const song::Pt& a, const song::Pt& b) { return a.b < b.b; });
          fSong->setPoints(ti, L.key, "", all, false, label);
          autoChanged();
          return;
        }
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
  if (const std::string pid = fTimeline->hand().trimPid(ti, li); !pid.empty())
    if (const auto t = fSong->trims.find(pid); t != fSong->trims.end() && !t->second.none()) {  // its trim (lane_trim.cpp)
      items.push_back({"-"});
      if (t->second.level != 0) add("Trim back to 0", [this, ti, li] { fTimeline->hand().trimSet(ti, li, 0); });
      if (!t->second.dots.empty()) add("Straight trim line", [this, ti, li] { fTimeline->hand().trimStraight(ti, li); });
      add("Keep the trim: this is the line now", [this, pid] { if (fSong->keepTrim(pid)) { edited(false); autoChanged(); } });
    }
  items.push_back({"-"});
  add("Simplify", each("Simplify", [](std::vector<song::Pt> p, double) { return song::fewerPts(p, 0.01); }));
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
  add("Add automation lane…", [this, ti] {
    if (!window()) return;
    const SkRect wr = fHeaders->winRect(), r = fHeaders->laneButton(ti, 0, -1);
    openLaneList(this, ti, {wr.left() + r.right(), wr.top() + r.bottom() + 3});
  });
  { MenuItem m; m.label = "Add a lane"; m.kids = laneItems(ti); items.push_back(m); }
  add("Hide lane (keeps the automation)", [this, ti, L] { if (fSong->showLane(ti, L.key, false)) edited(false); });
  items.push_back({"-"});
  if (!L.liveOnly) add("Archive automation", [this, ti, L] { if (fSong->removeLane(ti, L.key, true)) { edited(false); autoChanged(); } });
  add("Remove automation", [this, ti, L] { if (fSong->removeLane(ti, L.key, false)) { edited(false); autoChanged(); } }, true);
  return items;
}

void ArrangeScreen::allLanes(bool hide) {
  if (!fSong) return;
  if (fLanesFor != fSong.get()) { fLanesPrev.clear(); fLanesHid.clear(); fLanesFor = fSong.get(); }
  auto now = [this] {
    std::map<std::string, std::vector<std::string>> m;
    for (const song::Track& t : fSong->tracks) {
      std::vector<std::string>& k = m[t.id];
      for (const song::Lane& l : t.lanes) k.push_back(l.key);
    }
    return m;
  };
  std::map<std::string, std::vector<std::string>> to;
  std::map<std::string, std::vector<std::string>>& back = hide ? fLanesHid : fLanesPrev;
  if (!back.empty()) {
    to.swap(back);
  } else {
    back = to = now();
    for (size_t i = 0; i < fSong->tracks.size(); ++i) {
      std::vector<std::string>& k = to[fSong->tracks[i].id];
      if (hide) { k.clear(); continue; }
      for (const std::string& d : fSong->drawnLanes((int)i)) if (std::find(k.begin(), k.end(), d) == k.end()) k.push_back(d);
      if (k.empty()) k.push_back("p:t:" + fSong->tracks[i].id + ":vol");
    }
  }
  (hide ? fLanesPrev : fLanesHid).clear();
  if (fSong->setAllLanes(to)) edited(false);
  fHeaders->invalidate();
}

bool ArrangeScreen::writesAuto(int ti) const {
  if (!fSong) return false;
  bool any = false;
  for (const song::Track& t : fSong->tracks) any |= t.autoArm;
  if (any) return ti >= 0 && ti < (int)fSong->tracks.size() && fSong->tracks[ti].autoArm;
  return autoRec != AutoRec::Off;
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
  if (L.liveOnly) items = {r, {"-"}, c};
  else items = {a, r, {"-"}, c};
  openMenu(*window(), items, at);
}

// ============================================================================================ timeline: drawing

SkRect ArrTimeline::clipRect(int ti, int ci) const {
  const song::Clip& k = fS->fSong->tracks[ti].clips[ci];
  float y = fS->fRowY[ti] - fS->fV.y0, h = fS->rowHeight(ti);
  return SkRect::MakeLTRB(xOf(k.start) + 0.5f, y + 1.5f, xOf(k.start + k.len) - 0.5f, y + h - 1.5f);
}

float clipTint = 1;
bool clipFull = false;

void ArrTimeline::drawWaveIn(SkCanvas* c, const Theme& th, int ti, int ci, const SkRect& r, float alpha) {
  const song::Clip& k = fS->fSong->tracks[ti].clips[ci];
  sk_sp<SkPicture> pic = wavePicture(ti, ci, th, c->getTotalMatrix().getScaleX());
  SkMatrix m = SkMatrix::Translate(r.left(), r.top());
  m.preScale(r.width() / std::max(1e-3f, (float)k.len), r.height());
  SkPaint p;
  p.setAlphaf(alpha);
  c->save();
  c->clipRect(r);
  c->drawPicture(pic, &m, &p);
  c->restore();
}

void ArrTimeline::drawClip(SkCanvas* c, const Ctx& x, int ti, int ci, float y, float h) {
  const Theme& th = x.th;
  const song::Track& t = fS->fSong->tracks[ti];
  const song::Clip& k = t.clips[ci];
  ++clipsDrawn;
  SkRect r = SkRect::MakeLTRB(xOf(k.start) + 0.5f, y + 1.5f, xOf(k.start + k.len) - 0.5f, y + h - 1.5f);
  const bool dim = (t.mute && !mixHidden()) || k.mute, seld = fS->sel.count(k.id) > 0;
  // repeats are drawn as one clip (Ilja, 24 Dec 2026: RL1): one strip and one name, a notch at the top and the bottom where it
  // starts again, how many at the end. Every repeat draws its own piece of that, so only what shows is drawn
  const bool chained = k.chain >= 0 && k.repN > 1, later = chained && k.repI > 0, more = chained && k.repI + 1 < k.repN;
  const float dpr = std::max(1.f, pixelScale());
  SkRect whole = r;
  const song::Clip* head = &k;
  double from = k.start, to = k.start + k.len;
  ClipInfo info;  // the facts at the end of the name strip; a repeated clip is one clip, so all its pieces draw the same line
  info.open = seld || fHover.clipId == k.id;
  if (chained) {
    for (const song::Clip& q : t.clips) {
      if (q.chain != k.chain) continue;
      info.open |= fHover.clipId == q.id;
      if (q.repI == 0) { head = &q; from = q.start; }
      if (q.repI + 1 == q.repN) to = q.start + q.len;
      info.pass(q.repI, q.len / std::max(1e-6, q.rgL));
    }
    whole.fLeft = xOf(from) + 0.5f;
    whole.fRight = xOf(to) - 0.5f;
    if (later) r.fLeft = std::round(xOf(k.start) * dpr) / dpr;  // seams on whole pixels: the pieces touch
    if (more) r.fRight = std::round(xOf(k.start + k.len) * dpr) / dpr;
  }
  // task WLP5d: the old page's clip (drawClip + dsClipEdge, 8264f85b): a see-through tint of the track colour over a 30% dark
  // wash (the grid shows through), a 1.5 pt line of the full colour on top, the name in a light tint of the colour (500 weight),
  // the clip's facts on the right when there is room (clip_info.h), a chain mark on linked copies, a thin darker edge
  const SkColor base = clipBase(th, t, k);
  const float CR = th.lk ? th.lkRadius : 3;
  SkPath piece;  // a repeat: round at the clip's own ends, half a notch at each seam
  if (chained) {
    float n = std::min(5.f, float(k.rgL * fS->fV.ppb) / 5);
    float m = std::min(6.f, r.height() / 6);
    if (n < 1.5f) n = m = 0;
    // a clip hidden under this one would show in the notch: the lane's ground over it first
    if (n > 0 && std::any_of(t.clips.begin(), t.clips.end(), [&](const song::Clip& q) { return q.chain != k.chain && q.start < k.start + k.len - 1e-6 && q.start + q.len > k.start + 1e-6; })) {
      const SkPaint ground = fillP(!th.lk ? pageC(0xff1e2023) : fS->trackShown(ti) ? th.lkSel : th.lkLane);
      for (const bool right : {false, true}) {
        if (!(right ? more : later)) continue;
        const float x0 = right ? r.right() - n : r.left();
        c->drawRect(SkRect::MakeXYWH(x0, r.top(), n, m), ground);
        c->drawRect(SkRect::MakeXYWH(x0, r.bottom() - m, n, m), ground);
      }
    }
    const float a = later ? n : 0, b = more ? n : 0, ma = later ? m : 0, mb = more ? m : 0;
    const float ra = later ? 0 : std::min(CR, r.width() / 2), rb = more ? 0 : std::min(CR, r.width() / 2);
    piece.moveTo(r.left() + a + ra, r.top());
    piece.lineTo(r.right() - b - rb, r.top());
    if (rb > 0) piece.arcTo(r.right(), r.top(), r.right(), r.top() + rb, rb);
    piece.lineTo(r.right(), r.top() + mb);
    piece.lineTo(r.right(), r.bottom() - std::max(mb, rb));
    if (rb > 0) piece.arcTo(r.right(), r.bottom(), r.right() - rb, r.bottom(), rb);
    piece.lineTo(r.right() - b - rb, r.bottom());
    piece.lineTo(r.left() + a + ra, r.bottom());
    if (ra > 0) piece.arcTo(r.left(), r.bottom(), r.left(), r.bottom() - ra, ra);
    piece.lineTo(r.left(), r.bottom() - ma);
    piece.lineTo(r.left(), r.top() + std::max(ma, ra));
    if (ra > 0) piece.arcTo(r.left(), r.top(), r.left() + ra, r.top(), ra);
    piece.close();
  }
  auto fillClip = [&](float corner, const SkPaint& p) { if (chained) c->drawPath(piece, p); else c->drawRRect(rr(r, corner), p); };
  c->save();
  if (chained) c->clipPath(piece, true); else c->clipRRect(rr(r, CR), true);
  const SkRect top = SkRect::MakeLTRB(r.left(), r.top(), r.right(), r.top() + kClipHead);
  // a low clip has no name strip: its content fills it and the name floats over that (headShare). The colours of the strip change
  // within a few points of height, so the name is never long between dark and light
  const float tall = headShare(r), strip = stripShare(r);
  const SkColor nameInk = clipFace(c, th, r, t, k, seld, strip);
  const float bpx = float(4 * fS->fV.ppb);
  if (bpx >= 14)  // the clip's own bar lines, faint
    for (double b = 4 - std::fmod(k.off, 4.0); b < k.len; b += 4) c->drawRect(SkRect::MakeXYWH(std::round(xOf(k.start + b) * dpr) / dpr, bodyTop(r), 1, r.bottom() - bodyTop(r)), fillP(SkColorSetARGB(26, 0, 0, 0)));  // on the song grid's own pixels
  auto nameRow = [&] {
    if (whole.width() <= 24 || r.height() < 8) return;
    // the lit corner shows while the pointer is on the clip: the name steps aside for it
    const bool corners = fTabTrack == ti && fTabClip >= 0 && fTabClip < (int)t.clips.size() && (fTabClip == ci || (chained && t.clips[(size_t)fTabClip].chain == k.chain));
    const float lx = nameLeft(ti, ci, whole) + (corners && whole.left() > -5 ? std::max(0.f, cornerSize(whole) - 4) : 0), ty = r.top() + 9 + 3 * tall;
    std::string nm = (k.mute ? "muted · " : "") + fS->shownName(head->id, head->name);
    float end = whole.right() - 13;  // clear of the corner at the other end
    if (const SkRect note = NoteMarks::has(*head) ? NoteMarks::clipMark(whole) : SkRect::MakeEmpty(); !note.isEmpty()) end = note.left() - 4;
    const float NS = nameSize(r);  // the page's 11 px under its 0.87 interface zoom
    const float nw = utf8::width(x.text.inter(500, NS), nm);
    c->save();
    c->clipRect(SkRect::MakeLTRB(whole.left() + 3, top.top(), whole.right() - 3, top.bottom()));
    const SkColor ground = th.lk ? mix(base, th.lkLane, clipFill(th, dim, seld)) : mix(base, pageC(0xff1e2023), 0.62f);
    drawClipName(c, x, r, nm, lx, whole.right() - 4, nameInk, ground, 1 - 0.35f * (1 - strip) * nameBack(head->id));
    float after = lx + nw + 6;
    if (k.linked && after + 18 < end && r.height() >= 14) {  // linked copy: a small chain on a dark chip
      SkRect chip = SkRect::MakeXYWH(after, r.top() + 2.5f, 14, 11);
      c->drawRRect(rr(chip, 3), fillP(SkColorSetARGB(150, 10, 11, 14)));
      SkPaint lp = lineP(0xffffffff, 1.1f);
      lp.setAntiAlias(true);
      c->save();
      c->rotate(-45, chip.centerX(), chip.centerY());
      c->drawRRect(rr(SkRect::MakeXYWH(chip.centerX() - 5, chip.centerY() - 1.6f, 5.5f, 3.2f), 1.6f), lp);
      c->drawRRect(rr(SkRect::MakeXYWH(chip.centerX() - 0.5f, chip.centerY() - 1.6f, 5.5f, 3.2f), 1.6f), lp);
      c->restore();
      after += 20;
    }
    if (k.groove && after + 14 < end && strip > 0.5f) after += drawGroove(c, x, k, after, SkRect::MakeLTRB(whole.left(), r.top(), end, r.bottom()), nameInk);
    if (!fS->picHas(k.id) && strip > 0) {  // on a low clip only the name
      const bool cut = chained && head->len < head->rgL - 1e-6;  // the first pass is cut short: a whole one begins behind it
      const double one = info.passes > 1 ? (cut ? head->start + head->len : from) : from, till = info.passes > 1 ? one + k.rgL : to;
      info.bars = fS->song() ? fS->song()->sigs.barsIn(one, till) : (till - one) / 4;
      info.times = chained && k.rgL > 0 ? (to - from) / k.rgL : 1;
      info.midi = head->midi;
      if (!head->midi) { info.gain = head->gain; info.warp = head->warpOn; info.rev = head->rev; info.pitch = head->pitchEdit; }
      const bool dark = 0.299f * SkColorGetR(nameInk) + 0.587f * SkColorGetG(nameInk) + 0.114f * SkColorGetB(nameInk) < 110;  // a light strip: selected, or a light colour
      drawClipInfo(c, x, info, end, r.top() + 5.5f + 3 * tall, end - lx - std::max(nw * 1.15f, after - lx) - 4, withAlpha(seld || dark ? nameInk : SkColor(0xffffffff), (seld ? 0.78f : 0.68f) * strip));
    }
    c->restore();
  };
  if (strip >= 1) nameRow();  // in its strip, under everything; else over the notes and the automation, below
  SkRect body = clipBody(r);
  const bool work = !k.midi && fS->clipWork && fS->clipWork->draws(k.id);  // a window draws this clip while it is open
  // the folded automation lines: over the notes and the wave, but behind them on the clip under the pointer, so both read there
  const bool linesBehind = fHover.clipId == k.id;
  if (linesBehind) fHand->drawFolded(c, ti, ci, body, 1);
  if (body.height() > 3 && r.width() > 2 && !fS->latencyActive()) {   // Latency: no waveform / note pictures
    if (k.midi) {  // the page's miniNotes area: 2 pt in from the sides, 3 pt from top and bottom
      // beside the open note editor the notes stand as in it: under its bar ruler, and as tall (over its bar)
      const bool pic = fS->picRow(ti);
      const float grown = !pic ? 0.f : fS->fPicMove.on ? fS->picShade() : 1.f;
      SkRect nb = noteBox(r);
      nb.fTop += 13.5f * grown;
      nb.fBottom += (4.5f - PianoRoll::kClipBar) * grown;
      if (nb.height() > 2) {
        c->save();
        c->clipRect(nb);
        drawNotes(c, k, t.color, th, t.mute && !mixHidden(), xOf(k.start), nb.top(), fS->fV.ppb, nb.height(), [pic](float h) { return pic ? std::clamp(h * 0.05f, 5.f, PrCanvas::kNoteH) : 5.f; });
        c->restore();
      }
    } else if (work) {
      fS->clipWork->drawClip(c, x, k.id, body, xOf(k.start), (float)fS->fV.ppb);
    } else {
      // the page's centre line under the wave (shade(col, -.4))
      c->drawRect(SkRect::MakeXYWH(r.left(), std::round(body.centerY()), r.width(), 1), fillP(mix(base, 0xff000000, 0.6f)));
      drawWarpGrid(c, k, r);
      double turn = 0, ta = 0, tl = 0;
      const bool turned = turning(k, &turn, &ta, &tl);
      sk_sp<SkPicture> pic = wavePicture(ti, ci, th, c->getTotalMatrix().getScaleX());
      SkMatrix m = SkMatrix::Translate(xOf(k.start), body.top());
      m.preScale((float)fS->fV.ppb, body.height());
      if (const float z = waveZoom(k.id); z != 1) m.preConcat(SkMatrix::ScaleTranslate(1, z, 0, 0.5f - 0.5f * z));
      c->save();
      c->clipRect(body);
      if (!turned) c->drawPicture(pic, &m, nullptr);
      else for (int q = 0; q < 2; ++q) {  // rotated in the hand: the picture twice, each with its part of the clip
        const double x0 = ta + (q ? 0 : turn), x1 = ta + (q ? turn : tl);
        SkMatrix mq = m;
        mq.postTranslate(float((q ? turn - tl : turn) * fS->fV.ppb), 0);
        c->save();
        c->clipRect(SkRect::MakeLTRB(xOf(k.start + x0), body.top(), xOf(k.start + x1), body.bottom()));
        c->drawPicture(pic, &mq, nullptr);
        c->restore();
      }
      c->restore();
    }
  }
  if (k.groove && !k.grooveSet.off && !fS->latencyActive()) drawShifts(c, x, k, r);
  if (!k.midi && !work) drawHandles(c, x, k, r, fHover.clipId == k.id && fS->toolShown() == ArrangeScreen::Tool::Pointer);  // fades and gain (hands.cpp)
  // the page's gain read-out at the bottom left of audio clips: a small ramp and "0 dB"
  if (!k.midi && !work && !later && r.height() >= 45 && r.width() > 60) {
    const float lx = std::max(r.left(), 0.f) + 5, by = r.bottom() - 3 - (k.warpOn ? 14 : 0);
    const SkColor ink = dim ? pageC(0xffa9adb5) : mix(base, pageC(0xffffffff), 0.58f);
    c->drawPath(tri({lx, by}, {lx + 8, by}, {lx + 8, by - 7}), fillP(ink));
    char gl[32];
    if (k.gain == 0) std::snprintf(gl, sizeof gl, "0 dB");
    else std::snprintf(gl, sizeof gl, "%+.2f dB", k.gain);
    SkFont gf = x.text.inter(600, 8.7f);
    utf8::draw(c, gl, lx + 11, by - 0.5f, gf, fillP(ink));
  }
  // warp markers (audio clips with warp on); the clip under the warp tool shows the web's warp view (warp_bar_draw.cpp)
  if (!k.midi && !work) drawWarp(c, x, k, r, SkRect::MakeLTRB(r.left(), r.top(), r.right(), bodyTop(r) - 1), clipInk(t.color, th, dim));
  if (!k.midi && !work && measureLook.waves && (seld || fHover.clipId == k.id))
    paintWaveScale(c, x, *fS->fSong, k, body, fS->fV.ppb, bounds().width(), true);
  if (!k.midi && !work && fS->clipDecor) fS->clipDecor(c, x, k.id, body, xOf(k.start), (float)fS->fV.ppb);  // task NGP clipfx: the gain line
  if (!linesBehind) fHand->drawFolded(c, ti, ci, body);
  else fHand->drawFolded(c, ti, ci, body, 2);  // the line under the pointer: bright, in front of the notes
  if (strip < 1) nameRow();
  if (auto ov = fS->fOvers.find(t.id); ov != fS->fOvers.end()) {  // where it clipped
    const auto& B = ov->second;
    for (auto it = std::lower_bound(B.begin(), B.end(), k.start); it != B.end() && *it < k.start + k.len; ++it)
      c->drawRect(SkRect::MakeXYWH(std::floor(xOf(*it)) - 1, r.top(), 3, 5), fillP(th.rec));
  }
  drawMarks(c, k, r);
  if (NoteMarks::has(*head)) NoteMarks::drawMark(c, NoteMarks::clipMark(whole));  // every repeat draws its piece of it
  c->restore();
  // the track plays a launched clip: its song clips are silent, drawn faded until it goes back to the song
  if (fS->fLaunch.state(t.id)) fillClip(th.flat ? CR : 4, fillP(withAlpha(th.flat ? th.lkLane : SkColor(0xff1e2023), 0.68f)));
  if (later && r.height() > 30) c->drawRect(SkRect::MakeLTRB(r.left(), bodyTop(r), r.left() + 1 / dpr, r.bottom() - 6), fillP(withAlpha(nameInk, 0.12f)));  // where it starts again, faint
  c->save();
  if (chained) c->clipPath(piece, true);  // the thin line goes round the whole clip, not round each repeat
  if (th.lk) {
    clipEdge(c, th, whole, base, seld);
  } else if (!seld && fS->fV.ppb >= 8) {  // a thin darker edge; a selected clip has no frame, its light name strip shows it (shade(col, -.45) at 60%)
    SkPaint p = lineP(withAlpha(mix(base, 0xff000000, 0.55f), 0.6f), 1);
    p.setAntiAlias(true);
    c->drawRRect(rr(whole.makeInset(0.5f, 0.5f), CR), p);
  }
  c->restore();
  if (fS->pianoRoll() && fS->pianoRoll()->isBehind(k.id)) {  // shown behind the notes of the open clip
    const SkScalar iv[] = {4, 3};
    SkPaint p = lineP(mix(base, pageC(0xffffffff), 0.35f), 1.5f);
    p.setAntiAlias(true);
    p.setPathEffect(SkDashPathEffect::Make(iv, 0));
    c->drawRRect(rr(r.makeInset(1.25f, 1.25f), CR), p);
  }
  // fade dots on the clip under the pointer (its lit corners and resize lines come after all clips: clip_tabs.cpp)
  if (fHover.clipId == k.id && fS->toolShown() == ArrangeScreen::Tool::Pointer) {
    if (!k.midi && r.width() > 3 * kFadeW) {
      const float cy = fadeDotY(r);  // under the name strip, on a low clip in it
      auto dot = [&](float cx, bool on) {
        SkPaint p = fillP(withAlpha(cy < bodyTop(r) ? nameInk : th.ink, on ? 1.f : 0.6f));
        p.setAntiAlias(true);
        c->drawCircle(cx, cy, 3, p);
      };
      dot(xOf(k.start + k.fi) + kFadeDot, fHover.zone == ArrHit::FadeIn);
      dot(xOf(k.start + k.len - k.fo) - kFadeDot, fHover.zone == ArrHit::FadeOut);
    }
  }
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
  // the lit corners repeat a clip: they go first
  if (tabAt(ti, p, &h)) return h;
  if (blendAt(ti, p, &h)) return h;  // the border of two audio clips, or their crossfade
  // the topmost clip (drawn last) under the pointer
  for (int j = (int)S->tracks[ti].clips.size() - 1; j >= 0; --j) {
    SkRect r = clipRect(ti, j);
    const song::Clip& c = S->tracks[ti].clips[j];
    if (!r.makeOutset(c.midi ? 2 : 2, 0).contains(p.x(), p.y())) continue;
    h.clip = j;
    h.clipId = c.id;
    h.zone = ArrHit::Body;
    if (c.warpOn)
      for (size_t i = 0; i < c.warp.size(); ++i)
        if (std::fabs(p.x() - xOf(c.start + c.warp[i].b - c.off)) < 4.5f && p.y() < r.top() + 14) { h.zone = ArrHit::WarpMarker; h.marker = (int)i; return h; }
    if (!c.midi && std::fabs(p.y() - fadeDotY(r)) < 7 && r.width() > 3 * kFadeW) {
      if (std::fabs(p.x() - (xOf(c.start + c.fi) + kFadeDot)) < kFadeW / 2 + 1 && p.x() > r.left() + kEdge) { h.zone = ArrHit::FadeIn; return h; }
      if (std::fabs(p.x() - (xOf(c.start + c.len - c.fo) - kFadeDot)) < kFadeW / 2 + 1 && p.x() < r.right() - kEdge) { h.zone = ArrHit::FadeOut; return h; }
    }
    if (handleAt(c, r, p, &h.zone)) return h;
    float ew = std::min(kEdge, r.width() / 4);
    // an edge beside the name repeats the clip (as its corner does), the edge below resizes it. A repeated clip is one clip: only
    // its outer edges do that, the seams inside are not edges
    const bool rep = c.chain >= 0, upper = p.y() < r.top() + tabHeight(r) + 2;
    if (p.x() >= r.right() - ew && !(rep && c.repI + 1 < c.repN)) { h.zone = upper ? ArrHit::Repeat : ArrHit::ResizeR; return h; }
    if (p.x() <= r.left() + ew && !(rep && c.repI > 0)) { h.zone = upper ? ArrHit::RepeatL : ArrHit::ResizeL; return h; }
    return h;
  }
  return h;
}

ArrTimeline::ArrTimeline(ArrangeScreen* s) : edge(s, this), fS(s), fHand(std::make_unique<LaneHand>(s, this)) { grow(); clips = true; scrolls = 7; outset = 0; }
ArrTimeline::~ArrTimeline() = default;
void ArrTimeline::hoverChanged() {
  if (hovered()) return;
  fS->box()->line(-1);
  fHand->hover({-1, -1}, ArrHit());
  fHand->nearFolded({-1, -1}, ArrHit());
  int a, b;  // the clip the pointer was on: its edge marks go, its automation lines come back
  if (!fHover.clipId.empty() && fS->fSong && fS->fSong->findClip(fHover.clipId, a, b)) hoverBox(a, b);
  fHover = ArrHit();
  hoverPiece({-1, -1}, 0);
  nameAim("");
  fS->moreHeld(-1);
  waveTargets();
  fS->noteMarks->leave();
}

// The clips in the hand may leave the tracks for the Browser's Stash (ArrangeScreen::onCarryOut). While they are over it they wait
// at home. With Shift a copy stays there: once it is made, the clips in the hand are the ones that go
bool ArrTimeline::carryOut(int phase, SkPoint p) {
  song::Song* S = fS->fSong.get();
  if (!fS->onCarryOut || S->liveOn) return false;
  std::vector<std::string> ids;
  std::vector<song::Song::ClipMove> home;
  for (const Orig& o : fOrig)
    if (std::find(ids.begin(), ids.end(), o.id) == ids.end()) { ids.push_back(o.id); home.push_back({o.id, o.start, o.track}); }
  const SkRect w = winRect();
  const bool was = fOut;
  fOut = fS->onCarryOut(ids, phase, {w.left() + p.x(), w.top() + p.y()}, fCopy && !(phase == 2 && fCopied));
  if (fOut && !was && phase == 1) {
    fGhost = -1;
    S->moveClips(home, false, true);
    fS->liveEdited();
    invalidate();
  }
  return fOut;
}

bool ArrTimeline::press(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->fSong.get();
  if (!S) return e.kind == PointerEvent::Down;
  if (e.kind == PointerEvent::Down || e.kind == PointerEvent::Up) { fHeld = e.kind == PointerEvent::Down; waveTargets(); }
  const bool free = e.mods & kAlt;  // no snap while it is held
  if (e.kind == PointerEvent::Up) fS->noteMarks->release(this, p);  // a click on a note's corner opens it; the click still selects its clip
  if (e.kind != PointerEvent::Down && fHand->active()) return fHand->pointer(e, p, ArrHit(), nullptr);
  if (e.kind == PointerEvent::Move) {
    const bool tool = fS->toolShown() == ArrangeScreen::Tool::Marquee && !S->liveOn && p.x() >= xOf(0);
    fS->box()->line(tool && (fG == G::None || fG == G::Range) && !fRangeG && !fS->box()->held() ? p.x() : -1);
    if (fG == G::None && fS->box()->lines()) fS->box()->walk();
  }
  if (fG == G::None && !(fOwnHand && e.kind == PointerEvent::Down) && edge.pointer(e, p)) return true;  // the hand-back notches at the song start
  if (e.kind == PointerEvent::Move && fG == G::None && (!window() || window()->captured() != this)) {
    hoverPiece(p, e.mods);
    ArrHit h = hitAt(p);
    const bool onClip = h.clip >= 0 && h.zone != ArrHit::Lane && NoteMarks::has(S->tracks[h.track].clips[h.clip]);
    fS->noteMarks->move(this, false, onClip ? h.clipId : "", onClip ? wholeRect(h.track, h.clip) : SkRect::MakeEmpty(), p);
    const bool take = h.zone == ArrHit::Lane && h.track >= 0 && h.lane >= 0 && S->tracks[h.track].lanes[h.lane].take >= 0;
    fHand->hover(take ? SkPoint{-1, -1} : p, take ? ArrHit() : h);
    nameAim(nameNear(p));
    fHand->nearFolded(p, h);  // a folded line under the pointer goes bright, the track's others faint
    if (h.zone != fHover.zone || h.clipId != fHover.clipId || h.marker != fHover.marker) {
      // the clip that was under the pointer may be gone (Delete with the pointer on it)
      auto inval = [&](const ArrHit& x) { if (x.track >= 0 && x.track < (int)S->tracks.size() && x.clip >= 0 && x.clip < (int)S->tracks[(size_t)x.track].clips.size() && x.zone != ArrHit::Lane) hoverBox(x.track, x.clip); };
      inval(fHover);
      fHover = h;
      inval(fHover);
      waveTargets();
    }
    return false;
  }
  if (e.kind != PointerEvent::Down && fS->box()->held()) return fS->box()->drag(e, p);
  if (e.kind != PointerEvent::Down && quickDrag(e, p, free)) return true;
  if (fG == G::Playhead) {
    if (e.kind == PointerEvent::Move) fS->dragPlayhead(beatAt(p.x()), e.mods & (kShift | kAlt));
    if (e.kind == PointerEvent::Up) { fG = G::None; fS->dropPlayhead(); }
    if (e.kind != PointerEvent::Down) return true;
  }
  if (fMasterEdge && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    fS->masterDrag(e.kind == PointerEvent::Up ? 2 : 1, fMasterEdge, p.y());
    if (e.kind == PointerEvent::Up) fMasterEdge = 0;
    return true;
  }
  if (fG == G::Take && e.kind != PointerEvent::Down) { takeDrag(e, p); return true; }
  if (e.kind == PointerEvent::Up) fS->snapHold(false);
  if (e.kind == PointerEvent::Down) {
    fS->focus();
    fS->snapHold(false);  // the clip edges are taken when the drag begins: by then it is known what is in the hand
    fP0 = p;
    fMoved = false;
    fCopied = fOut = false;
    fGhost = -1;
    stopGlide();
    fView0 = fS->viewState();
    if (e.button == 2) { fG = G::Pan; handDown(p); return true; }  // the middle button grabs the arrangement anywhere
    if (!S->liveOn && p.x() < xOf(0)) {  // the empty space before bar 1: a drag moves the view, nothing else is there
      if (e.button == 0) { fS->select({}, false); fG = G::Pan; handDown(p); }
      return true;
    }
    if (quickDown(e, p)) return true;
    if (fS->range.on() && !fOwnHand && fS->box()->press(e, p)) return true;  // the handles of a marquee
    fHold = fAllRows = false;
    fHoldP = p;
    const ArrangeScreen::Tool now = fS->toolNow();
    if (e.button == 0 && p.y() < kStrip && !S->liveOn && (now == ArrangeScreen::Tool::Marquee || (now == ArrangeScreen::Tool::Pointer && !e.mods))) {  // the strip along the top: all tracks
      if (!(fRangeAdd = (e.mods & kShift) && fS->addRange())) fS->setRange({});
      fS->select({}, false);
      fAllRows = true;
      fG = G::Range;
      return true;
    }
    if (fS->range.on() && rangeDown(e, p)) return true;  // task W1-C
    if (e.button == 0 && !fOwnHand && (fMasterEdge = fS->masterEdge(p.y()))) { fS->masterDrag(0, fMasterEdge, p.y()); return true; }
    if (fS->toolNow() == ArrangeScreen::Tool::Marquee && e.button == 0) {
      if (e.clicks >= 2 && !e.mods) {  // the whole phrase under the pointer
        int lane = -1;
        const int t = fS->trackAtY(p.y() + fS->fV.y0, &lane);
        ArrangeScreen::Range r;
        fG = G::None;
        if (t >= 0 && fS->phraseAt(beatAt(p.x()), t, lane, r.a, r.b)) {
          r.top = r.bottom = S->tracks[(size_t)t].id + "|" + (lane >= 0 ? S->tracks[(size_t)t].lanes[(size_t)lane].key : "");
          fS->setRange(r);
          fS->box()->drawn();
        } else if (window()) window()->notify("It is silent here: double-click on a sound, a melody or a curve to take the whole phrase.", 0);
        return true;
      }
      fRangeAdd = (e.mods & kShift) && fS->addRange();  // Shift: one more beside the ranges there are
      fS->select({}, false);
      fG = G::Range;
      return true;
    }
    if (now == ArrangeScreen::Tool::Lasso && e.button == 0) {
      fS->select({}, false);
      fLasso = {p};
      fG = G::Lasso;
      return true;
    }
    ArrHit h = hitAt(p);
    {
      const bool on = e.button == 0 && !e.mods && fS->toolNow() == ArrangeScreen::Tool::Pointer && h.clip >= 0 && h.zone != ArrHit::Lane && NoteMarks::has(S->tracks[h.track].clips[h.clip]);
      fS->noteMarks->press(this, false, on ? h.clipId : "", on ? wholeRect(h.track, h.clip) : SkRect::MakeEmpty(), p);
    }
    // while the note editor is open inside a clip, Shift-click on another clip (notes or sound) shows it behind the notes
    fPick.clear();
    if (PianoRoll* R = fS->pianoRoll(); R && e.button == 0 && h.clip >= 0 && h.zone != ArrHit::Lane && fS->toolNow() == ArrangeScreen::Tool::Pointer &&
        (e.mods & kShift) && !(e.mods & kPrimary) && ((e.mods & kAlt) ? R->canPick(h.clipId) : R->canPick(h.clipId) || R->canJoin(h.clipId))) {
      fPick = h.clipId;
      fPickSel = fS->sel;
      fPickBehind = (e.mods & kAlt) || !R->canJoin(h.clipId);
    }
    const int clicks = fPick.empty() && !slipKey(e.mods) && !(stretchKey(e.mods) && edgeZone(h.zone)) ? e.clicks : 1;  // two quick drags are no double-click
    // beside the note editor's window Shift selects as always, and every clip picked like that gets a tab in it
    fTabPick.clear();
    if (PianoRoll* R = fS->pianoRoll(); R && e.button == 0 && h.clip >= 0 && h.zone != ArrHit::Lane && fS->toolNow() == ArrangeScreen::Tool::Pointer && (e.mods & kShift) && !(e.mods & (kPrimary | kAlt)) &&
        !R->inClip && R->canTab(h.clipId)) fTabPick = h.clipId;
    // a double-click on one of several picked clips opens all of them: its first click leaves only that one picked
    if (e.clicks <= 1 && e.button == 0) fPickedAll = h.clip >= 0 && fS->sel.size() > 1 && fS->sel.count(h.clipId) && !(e.mods & (kShift | kPrimary)) ? fS->sel : std::set<std::string>{};
    // the playhead's line can be grabbed anywhere in the tracks (within 7 points; on automation the point wins), as
    // in the web app: the song pauses while it is held
    const bool added = fS->fMoreDown >= 0 && now != ArrangeScreen::Tool::Pointer;  // asked for by its key or button: it comes first
    if (e.button == 0 && !added && fPick.empty() && h.zone != ArrHit::Lane && std::fabs(p.x() - float((fS->fBeat - fS->fV.x0) * fS->fV.ppb)) < 7) {
      fG = G::Playhead;
      fS->grabPlayhead(beatAt(p.x()), e.mods & (kShift | kAlt));
      return true;
    }
    fHover = h;
    fGroupOn = false;
    const bool rangePress = e.button == 1 && (e.mods & (kCtrl | kPrimary | kShift | kAlt));  // right-drag with a key: a time range, over lanes too
    if (h.clip >= 0 && h.zone != ArrHit::Lane && fPick.empty()) {  // the background never selects a track
      fS->selectTrack(h.track); fS->fHeaders->invalidate(); }
    if (h.zone == ArrHit::Lane && h.track >= 0 && h.lane >= 0 && S->tracks[h.track].lanes[h.lane].take >= 0 && e.button != 2) return takePointer(e, p, h.track, h.lane);
    bool pan = false;
    if ((!rangePress || fHand->onDot(p, h)) && fHand->pointer(e, p, h, &pan)) {  // a lane; its empty background is dragged like paper
      fG = pan ? G::Hand : G::None;
      if (pan) handDown(p);
      return true;
    }
    // the warp view: a right-drag picks the markers under it (Shift adds), a right click still opens the menu
    fWarpBox = e.button == 1 && !(e.mods & ~kShift) && fS->toolNow() == ArrangeScreen::Tool::Warp && h.clip >= 0 && h.zone != ArrHit::Lane && fS->warpBar() &&
               fS->warpBar()->has(S->tracks[h.track].clips[h.clip].id) && ((e.mods & kShift) || std::fabs(p.x() - float((fS->fBeat - fS->fV.x0) * fS->fV.ppb)) >= 3);
    if (fWarpBox) {
      fG = G::RightPress;
      fClipId = h.clipId;
      fDotS = warpMarkerAt(S->tracks[h.track].clips[h.clip], h, p.x());
      fPick0 = (e.mods & kShift) ? fS->warpPicks : std::vector<double>{};
      fBox = SkRect::MakeEmpty();
      return true;
    }
    if (e.button == 1 && !rangePress) {  // right-click on the playhead's line (on a clip: right on it)
      const float d = std::fabs(p.x() - float((fS->fBeat - fS->fV.x0) * fS->fV.ppb));
      if (d < (h.clip >= 0 ? 3.f : 6.f)) { fS->playheadMenu({winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
    }
    if (toolDown(e, p, h, free)) return true;
    if (e.button == 1) {  // right: a press, then a marquee if it moves, else the menu
      fG = G::RightPress;
      fClipId = h.clipId;
      fDotS = h.clip >= 0 ? warpMarkerAt(S->tracks[h.track].clips[h.clip], h, p.x()) : -1;
      return true;
    }
    if (fS->toolNow() == ArrangeScreen::Tool::Scissors) {  // a line to pull over the tracks; letting go cuts
      fG = G::Cut;
      fS->snapHold(true);
      fCutY1 = p.y();
      fCutBeat = std::max(0.0, fS->snapBeat(beatAt(p.x()), free));
      cutLine(p, free);
      return true;
    }
    if (h.clip < 0) {  // empty space: a click clears the selection, a drag moves the view, a double-click makes something
      if (!(e.mods & (kShift | kPrimary))) fS->select({}, false);
      fG = G::None;
      if (e.clicks >= 2) { emptyDouble(p); return true; }
      fG = G::Hand;
      handDown(p);
      return true;
    }
    const song::Clip& c = S->tracks[h.track].clips[h.clip];
    const std::string cid0 = c.id;  // the edit makes the clips anew: c is gone after it
    const bool open = !c.held;  // a locked clip: the tools that change it leave it alone
    if (open && !c.midi && fPick.empty() && fS->clipDraw && fS->clipDraw(0, cid0, p, clipBody(clipRect(h.track, h.clip)), e.mods, e.clicks)) {
      fClipId = cid0;
      if (!fS->sel.count(cid0)) fS->select({cid0}, false);
      fG = G::Line;
      return true;
    }
    fClipId = c.id;
    fB0 = beatAt(p.x());
    // task NGP8: a tool from outside (the Pitch tool) takes the press on a clip
    if (open && (fS->toolNow() == ArrangeScreen::Tool::Pitch || fS->editingIn(c.id)) && fS->toolGesture && fS->toolGesture(0, c.id, p, clipRect(h.track, h.clip), e.mods, e.clicks)) {
      fG = G::Hook;
      return true;
    }
    // task NGP7: the warp tool: a press on an audio clip turns its warp on (markers on its hits) and drags the marker under it, or a new one
    if (open && fS->toolNow() == ArrangeScreen::Tool::Warp && !c.midi && !c.buf.empty() && e.clicks >= 2 && c.warpOn) {
      // task WLP5b: in the warp view a double-click puts a new marker there (what a double-click on a warped clip did)
      // on a marker: that one goes
      fG = G::None;
      if (const double m = warpMarkerAt(c, h, p.x()); m >= 0 && fS->deleteWarpMarker(cid0, m)) return true;
      double cb = beatAt(p.x()) - c.start + c.off;
      std::vector<song::WarpPt> w = c.warp;
      double s = 0;
      for (size_t i = 1; i < w.size(); ++i)
        if (cb <= w[i].b) { s = w[i - 1].s + (w[i].s - w[i - 1].s) * (cb - w[i - 1].b) / std::max(1e-9, w[i].b - w[i - 1].b); break; }
      w.push_back({s, cb});
      if (S->setWarp(cid0, true, &w, false)) fS->edited();
      return true;
    }
    if (open && fS->toolNow() == ArrangeScreen::Tool::Warp && !c.midi && !c.buf.empty()) {
      const std::string cid = c.id;
      if (WarpBar* B = fS->warpBar(); B && (e.mods & kPrimary) && !B->clipId().empty() && B->clipId() != cid) {  // in or out of the ones warped together
        fG = G::None;
        fS->warpToggle(cid);
        return true;
      }
      if (fS->warpClip != cid) { fS->warpClip = cid; if (fS->warpBar()) fS->warpBar()->sync(); }  // task WLP: its warp view
      if (!c.warpOn && S->setWarp(cid, true, nullptr, false)) fS->edited();
      int ti, ci;
      if (!S->findClip(cid, ti, ci) || S->tracks[ti].clips[ci].warp.empty()) { fG = G::None; return true; }
      const song::Clip& w = S->tracks[ti].clips[ci];
      if (const WarpPiece q = warpPieceAt(p, e.mods); q.k >= 0) {
        fPiece = q;
        fWarp0 = w.warp;
        fDotIdx = -1;
        fS->warpPicks.clear();
        invalidate();
        fG = G::WarpPiece;
        if (w.warp.size() < 3) {
          fG = G::None;
          if (window()) window()->notify("Add a marker first (double-click), then hold Shift and drag between markers to slide that piece.", 0);
        }
        return true;
      }
      const double cb = beatAt(p.x()) - w.start + w.off;
      // the marker under the pointer, within 8 pt (an inner one before the clip's ends)
      const int n = (int)w.warp.size();
      auto inner = [n](int i) { return i > 0 && i < n - 1; };
      int best = -1;
      double bd = 8;
      for (int i = 0; i < n; ++i) {
        const double d = std::fabs(w.warp[(size_t)i].b - cb) * fS->fV.ppb;
        if (d < 8 && (best < 0 || (inner(i) && !inner(best)) || (inner(i) == inner(best) && d < bd))) { best = i; bd = d; }
      }
      fWarp0 = w.warp;
      fDotIdx = best;
      fWarpNew = cb;
      if (best < 0) {  // no marker here: a drag sets one under the pointer and moves that, a click only lets the picked ones go
        fPickClick = -1;
        fS->warpPicks.clear();
        invalidate();
        fG = cb > w.warp.front().b && cb < w.warp.back().b ? G::Warp : G::None;
        return true;
      }
      const double at = w.warp[(size_t)best].s;
      const bool on = inner(best);
      fPickClick = on && (e.mods & (kShift | kPrimary)) ? at : -1;
      if (fPickClick < 0 && !(on && fS->warpPicked(w, at))) fS->pickWarp(w, at, false);  // taken: Delete removes it (the clip's ends stay)
      invalidate();
      fG = G::Warp;
      return true;
    }
    if (open && h.zone == ArrHit::WarpMarker && !slipKey(e.mods)) {
      fPickClick = -1;
      fWarp0 = c.warp;
      fDotIdx = h.marker;
      fG = G::Warp;
      return true;
    }
    if (clicks >= 2 && resetHandle(h)) { fG = G::None; return true; }
    if (clicks >= 2 && c.midi) {  // double-click a MIDI clip: the piano roll (stage 10)
      const std::string id = c.id;
      if (fPickedAll.count(id)) fS->select({fPickedAll.begin(), fPickedAll.end()}, false);
      fS->openPianoRoll(id);
      fG = G::None;
      return true;
    }
    if (e.clicks >= 2 && fS->toolNow() == ArrangeScreen::Tool::Pointer && !(e.mods & (kShift | kPrimary | kAlt)) && fS->fAudioBar->open(c.id)) {
      fG = G::None;  // double-click an audio clip: edit it in place (a new warp marker: a double-click in the warp view)
      return true;
    }
    if (open && clicks >= 2 && c.warpOn) {  // double-click a warped clip: a new warp marker there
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
    fStretchSel = fS->sel.count(c.id) > 0;
    if (e.mods & (kShift | kPrimary)) {
      // task NGP7: Shift on a selected clip waits for the release (a Shift-drag copies the selection)
      if (fS->sel.count(c.id)) { if (e.mods & kShift) fShiftOff = c.id; else fS->deselect(c.id); }
      else fS->select({c.id}, true);
    } else if (!fS->sel.count(c.id)) fS->select({c.id}, false);
    fOrig.clear();
    for (const std::string& id : fS->sel) {
      int a, b;
      if (S->findClip(id, a, b)) { const song::Clip& k = S->tracks[a].clips[b]; fOrig.push_back({id, k.start, k.len, k.fi, k.fo, a}); }
    }
    fOrig.push_back({c.id, c.start, c.len, c.fi, c.fo, h.track});  // the pressed one last (edges use it)
    fRow0 = h.track;
    fCopy = e.mods & kShift;  // Shift-drag copies, with Cmd/Ctrl it links; Alt alone = no snap, or a cut when it does not move
    fLink = (e.mods & kPrimary) && (e.mods & kShift);
    fCopyIds.clear();
    fCopySrc.clear();
    fSteps0 = S->history().undoSteps().size();
    if (c.held && (h.zone != ArrHit::Body || slipKey(e.mods))) { fG = G::Held; return true; }  // locked: a drag says why nothing moves
    if (slipKey(e.mods)) {  // what is in it moves, the clip stays; with Cmd / Ctrl at the press it goes round
      fG = turnKey(e.mods) ? G::Turn : G::Slip;
      fSlipRange = fSlipOpen = false;
      return true;
    }
    if (stretchKey(e.mods) && edgeZone(h.zone)) {  // Shift on an edge: longer or shorter with everything in it, as in Live
      const bool left = h.zone == ArrHit::ResizeL || h.zone == ArrHit::RepeatL;
      fEdge0 = left ? c.start : c.start + c.len;
      fG = S->openStretch(fStretchSel ? fS->selected() : std::vector<std::string>{c.id}, fStretch) ? left ? G::StretchL : G::StretchR : G::None;
      return true;
    }
    if (h.zone != ArrHit::Repeat && h.zone != ArrHit::RepeatL && h.zone != ArrHit::Body) groupOpen(c.id);
    fGain0 = c.gain;
    switch (h.zone) {
      case ArrHit::Blend: case ArrHit::BlendL: case ArrHit::BlendR: case ArrHit::BlendMid: case ArrHit::BlendCurve:
        fG = h.zone == ArrHit::BlendMid && (e.mods & (kShift | kPrimary)) ? G::Move : blendDown(h) ? G::Blend : G::None;  // with a key it is the clip's body
        break;
      case ArrHit::Repeat:
      case ArrHit::RepeatL: fG = S->openRepeats(c.id, fRep) ? h.zone == ArrHit::Repeat ? G::Repeat : G::RepeatL : G::None; break;
      case ArrHit::ResizeR:
      case ArrHit::ResizeL:
        fG = h.zone == ArrHit::ResizeR ? G::ResizeR : G::ResizeL;
        if (c.chain >= 0 && S->openRepeats(c.id, fRep)) { fG = fG == G::ResizeR ? G::ChainR : G::ChainL; fRep0 = fRep; }  // every repeat gets the new length
        break;
      case ArrHit::FadeIn: fG = G::FadeIn; break;
      case ArrHit::FadeOut: fG = G::FadeOut; break;
      case ArrHit::Gain: fG = G::Gain; break;
      case ArrHit::FadeInCurve:
      case ArrHit::FadeOutCurve:
        fG = G::FadeCurve;
        fCurveIn = h.zone == ArrHit::FadeInCurve;
        fCurve0 = fCurveIn ? c.fic : c.foc;
        break;
      default: fG = G::Move;
    }
    return true;
  }

  if (e.kind == PointerEvent::Move) {
    if (fG == G::Pan || fG == G::Hand) { handDrag(p); return true; }
    if (fG == G::Cut) { cutLine(p, free); return true; }
    if (fG == G::Slide) { slideTo(p); return true; }
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) >= 3) {
      fS->snapHold(true);
      if (int a, bb; fG == G::Move && fOrig.size() == 2 && S->findClip(fClipId, a, bb)) fHandHit = fS->firstHitOf(S->tracks[a].clips[bb]);  // one clip in the hand
      else fHandHit = -1;
    }
    fS->snapHand(handTrack(p), fHandHit);
    if (fRangeG) {
    const bool r = rangeDrag(e, p);
    if (!fRangeG) fS->box()->changed();  // let go: its numbers come back
    return r;
  }
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
    if (!fMoved && fG == G::Move && !fCopy && S->held(fClipId)) fG = G::Held;
    if (!fMoved && fG == G::Held) fS->heldNote();
    fMoved = true;
    if (fG == G::Line) {
      int a, bb;
      if (S->findClip(fClipId, a, bb)) fS->clipDraw(1, fClipId, p, clipBody(clipRect(a, bb)), e.mods, 0);
      return true;
    }
    const double b = beatAt(p.x());
    if (fG == G::RightPress && fWarpBox) {
      int a, bb;
      if (!S->findClip(fClipId, a, bb)) return true;
      const SkRect r = clipRect(a, bb), old = fBox;
      const float x0 = std::clamp(fP0.x(), r.left(), r.right()), x1 = std::clamp(p.x(), r.left(), r.right());
      fBox = SkRect::MakeLTRB(std::min(x0, x1), r.top(), std::max(x0, x1), r.bottom());
      fS->pickWarpBetween(S->tracks[a].clips[bb], beatAt(fBox.left()), beatAt(fBox.right()), fPick0);
      invalidate(old.makeOutset(2, 2));
      invalidate(fBox.makeOutset(2, 2));
      return true;
    }
    if (fG == G::RightPress) fRight = true;
    if (fRight && (fG == G::RightPress || fG == G::Marquee || fG == G::Range)) {  // the right drag: the key decides, live
      const bool rg = e.mods & (kCtrl | kPrimary | kShift | kAlt);
      if (rg && fG != G::Range) { invalidate(fBox.makeOutset(2, 2)); fBox = SkRect::MakeEmpty(); fS->select({}, false); fG = G::Range; fRangeAdd = (e.mods & kShift) && fS->addRange(); if (!fRangeAdd) fS->setRange({}); }
      if (!rg && fG == G::Range) { if (std::exchange(fRangeAdd, false)) fS->dropRange(); else fS->setRange({}); fG = G::Marquee; }
    }
    if (fG == G::Range || fG == G::Marquee || fG == G::Lasso) holdMove(p);
    if (fG == G::Range) { drawRange(p, e.mods); return true; }
    if (fG == G::Lasso) {
      if (!fHold && std::hypot(p.x() - fLasso.back().x(), p.y() - fLasso.back().y()) >= 2) fLasso.push_back(p);
      invalidate();
      fS->box()->walk();
      return true;
    }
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
        if (carryOut(1, p)) return true;  // over the Browser's Stash
        const Orig& me = fOrig.back();
        double d = fS->snapMove(me.start, b - fB0, me.len, free) - me.start;
        double lo = 1e300;
        for (const Orig& o : fOrig) lo = std::min(lo, o.start);
        d = std::max(d, -lo);  // the whole block stops at the song start
        int row = fS->trackAtY(p.y() + fS->fV.y0);
        int dt = row < 0 ? 0 : row - fRow0;
        fGhost = ghostRow(p);
        if (fGhost >= 0) dt = 0;  // the clips wait on their own track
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
          copiesOfHeld(m);
        }
        S->moveClips(m, false, true);
        fS->liveEdited();
        return true;
      }
      case G::ResizeR: {
        const Orig& o = fOrig.back();
        if (fGroupOn) { S->groupEdges(fGroup, fS->snapBeat(b, free) - o.start - o.len, false, true); fS->liveEdited(); return true; }
        S->setClipEdges(fClipId, o.start, std::max(free ? 1 / 16.0 : std::max(fS->snapStep(), 1 / 16.0), fS->snapBeat(b, free) - o.start), true);
        fS->liveEdited();
        return true;
      }
      case G::ResizeL: {
        const Orig& o = fOrig.back();
        if (fGroupOn) { S->groupEdges(fGroup, fS->snapBeat(b, free) - o.start, true, true); fS->liveEdited(); return true; }
        double ns = std::min(fS->snapBeat(b, free), o.start + o.len - 1 / 16.0);
        S->setClipEdges(fClipId, ns, o.start + o.len - ns, true);
        fS->liveEdited();
        return true;
      }
      case G::StretchR:
      case G::StretchL: {
        const bool left = fG == G::StretchL;
        const double stay = left ? fStretch.b : fStretch.a, to = fS->snapBeat(fEdge0 + b - fB0, free || (e.mods & kPrimary));
        S->stretchClips(fStretch, (to - stay) / (fEdge0 - stay), left, true);
        fS->liveEdited();
        return true;
      }
      case G::Slip: {
        if (!fSlipOpen && !slipOpen()) return true;
        const double s = fS->snapStep(), d = b - fB0;
        S->slipClips(fSlip, (e.mods & kPrimary) || s <= 0 ? d : std::round(d / s) * s, true);
        fS->liveEdited();
        return true;
      }
      case G::Turn: turnTo(b - fB0); return true;
      case G::Blend: blendDrag(p, free); return true;
      case G::ChainR:
      case G::ChainL: {
        const bool left = fG == G::ChainL;
        const double n = (fRep0.b - fRep0.a) / fRep0.l, d = b - fB0;  // how many repeats: stays
        double L = left ? (fRep0.b - (fRep0.a + d)) / n : (fRep0.b + d - fRep0.a) / n;  // one repeat's length, on the grid
        L = left ? fRep0.b - fS->snapBeat(fRep0.b - L, free) : fS->snapBeat(fRep0.a + L, free) - fRep0.a;
        if (fGroupOn) S->groupEdges(fGroup, (left ? fRep0.l - L : L - fRep0.l) * n, left, true);
        else S->resizeRepeats(fRep0, fRep, std::max(free ? 1 / 16.0 : std::max(fS->snapStep(), 1 / 16.0), L), left, true);
        fS->liveEdited();
        return true;
      }
      case G::Repeat:
      case G::RepeatL: {
        const double d = b - fB0;
        if (fG == G::Repeat) S->layRepeats(fRep, fRep.a, fS->snapBeat(fRep.b + d, free), true);
        else S->layRepeats(fRep, std::clamp(fS->snapBeat(fRep.a + d, free), 0.0, fRep.b - .25), fRep.b, true);
        if (fS->sel.count(fClipId)) for (int i = 0; i < fRep.n; ++i) fS->sel.insert(fRep.ids[(size_t)i]);  // new repeats look like the rest
        fS->liveEdited();
        return true;
      }
      case G::FadeIn:
      case G::FadeOut: {
        const Orig& o = fOrig.back();
        double fi = o.fi, fo = o.fo;
        const double dot = kFadeDot / fS->fV.ppb;  // the dot sits that far inside the fade's end
        if (fG == G::FadeIn) fi = std::max(0.0, b - dot - o.start);
        else fo = std::max(0.0, o.start + o.len - (b + dot));
        if (fGroupOn) S->groupFades(fGroup, fG == G::FadeIn ? fi - o.fi : fo - o.fo, fG == G::FadeIn, true);
        else S->setFades(fClipId, fi, fo, true);
        fS->liveEdited();
        return true;
      }
      case G::FadeCurve: {
        double v = std::clamp(fCurve0 + (fP0.y() - p.y()) / 45, -1.0, 1.0);
        if (std::fabs(v) < 0.06) v = 0;  // straight again
        if (fGroupOn) S->groupCurve(fGroup, v - fCurve0, fCurveIn, true);
        else S->setFadeCurve(fClipId, fCurveIn, v, true);
        fS->liveEdited();
        return true;
      }
      case G::Gain: {
        int a, bb;
        if (!S->findClip(fClipId, a, bb)) return true;
        const double db = gainAt(clipRect(a, bb), p.y());
        if (fGroupOn) S->groupGain(fGroup, db - fGain0, true);
        else S->setClipGain(fClipId, db, true);
        fS->liveEdited();
        return true;
      }
      case G::Warp: {
        int a, bb;
        if (!S->findClip(fClipId, a, bb)) return true;
        const song::Clip& c = S->tracks[a].clips[bb];
        if (fDotIdx < 0) {  // pressed between markers: the new one, where the recording was under the pointer
          size_t i = 1;
          while (i + 1 < fWarp0.size() && fWarp0[i].b < fWarpNew) ++i;
          if (i >= fWarp0.size()) return true;
          const song::WarpPt l = fWarp0[i - 1], r = fWarp0[i];
          fWarp0.insert(fWarp0.begin() + (long)i, song::WarpPt{l.s + (r.s - l.s) * (fWarpNew - l.b) / std::max(1e-9, r.b - l.b), fWarpNew});
          fDotIdx = (int)i;
          fS->warpPicks = {fWarp0[i].s - c.wgO};
        }
        std::vector<song::WarpPt> w = fWarp0;
        if (fDotIdx >= (int)w.size()) return true;
        // task WLP5e: the warp bar's Snap; Cmd or Alt (or Shift, as before) while dragging = no snap
        double nb = fS->wzSnapBeat(b, free || (e.mods & (kPrimary | kAlt)), fClipId) - c.start + c.off;
        double lo = fDotIdx > 0 ? w[fDotIdx - 1].b + 1 / 64.0 : -1e9, hi = fDotIdx + 1 < (int)w.size() ? w[fDotIdx + 1].b - 1 / 64.0 : 1e9;
        // several are picked and this is one of them: all of them slide, up to the next one that is not
        std::vector<size_t> all{(size_t)fDotIdx};
        if (fS->tool == ArrangeScreen::Tool::Warp && fS->warpPicks.size() > 1 && fS->warpPicked(c, w[(size_t)fDotIdx].s)) {
          all.clear();
          for (size_t i = 1; i + 1 < w.size(); ++i) if (fS->warpPicked(c, w[i].s)) all.push_back(i);
        }
        double d = nb - w[(size_t)fDotIdx].b;
        if (all.size() > 1) {
          lo = -1e9; hi = 1e9;
          for (size_t i : all) {
            if (!fS->warpPicked(c, w[i - 1].s)) lo = std::max(lo, std::min(0.0, w[i - 1].b + 1 / 64.0 - w[i].b));
            if (!fS->warpPicked(c, w[i + 1].s)) hi = std::min(hi, std::max(0.0, w[i + 1].b - 1 / 64.0 - w[i].b));
          }
          d = std::clamp(d, lo, hi);
        } else d = std::clamp(nb, lo, hi) - w[(size_t)fDotIdx].b;
        for (size_t i : all) {
          w[i].b += d;
          w[i].o = NAN;  // the user's own from here on: not Quantize's, not Sensitivity's
          w[i].hit = false;
        }
        S->setWarp(fClipId, true, &w, true);
        fS->liveEdited();
        return true;
      }
      case G::WarpPiece: {
        int a, bb;
        if (!S->findClip(fClipId, a, bb)) return true;
        const song::Clip& c = S->tracks[a].clips[bb];
        std::vector<song::WarpPt> w = fWarp0;
        const int n = (int)w.size(), l = std::max(1, fPiece.k), r = std::min(n - 2, fPiece.k + 1);  // the clip's ends stay
        if (l > r) return true;
        const double og = c.start - c.off, from = og + w[(size_t)l].b;
        double d = fS->wzSnapBeat(from + beatAt(p.x()) - fB0, free || (e.mods & kPrimary), fClipId) - from;
        d = std::clamp(d, std::min(0.0, w[(size_t)l - 1].b + 1 / 64.0 - w[(size_t)l].b), std::max(0.0, w[(size_t)r + 1].b - 1 / 64.0 - w[(size_t)r].b));
        for (int i = l; i <= r; ++i) { w[(size_t)i].b += d; w[(size_t)i].o = NAN; w[(size_t)i].hit = false; }
        S->setWarp(fClipId, true, &w, true);
        fS->liveEdited();
        return true;
      }
      default: return true;
    }
  }

  if (e.kind == PointerEvent::Up) {
    if (fRangeG) {
    const bool r = rangeDrag(e, p);
    if (!fRangeG) fS->box()->changed();  // let go: its numbers come back
    return r;
  }
    G g = fG;
    fG = G::None;
    if (g == G::WarpPiece) hoverPiece(p, e.mods);
    if (g == G::Blend && !fMoved && fBlendZone == ArrHit::BlendMid) g = G::Move;  // a click there is a click on the clip
    if (g == G::Line) { fS->clipDraw(2, fClipId, p, {}, e.mods, 0); return true; }
    if (g == G::Pan || g == G::Hand) { handUp(); return true; }
    if (g == G::Cut) { invalidate(cutRect().makeOutset(4, 4)); cutNow(); return true; }
    if (g == G::Slide) { slideEnd(); return true; }
    fRight = false;
    if (!fTabPick.empty()) {
      const std::string id = std::exchange(fTabPick, {});
      if (PianoRoll* R = fS->pianoRoll(); R && !fMoved) R->addTab(id);
    }
    if (!fPick.empty()) {
      const std::string id = std::move(fPick);
      fPick.clear();
      if (!fMoved) {  // the selection and the keys stay with the editor
        fShiftOff.clear();
        fS->select({fPickSel.begin(), fPickSel.end()}, false);
        if (PianoRoll* R = fS->pianoRoll()) {
          if (fPickBehind) R->pickBehind(id);
          else R->joinClip(id);
          if (R->isOpen()) R->canvas()->focus();
        }
        return true;
      }
    }
    if (g == G::Lasso) { lassoEnd(); fS->box()->walk(); return true; }
    if (g == G::Range) {  // a click with the Range tool: no range
      const bool added = std::exchange(fRangeAdd, false);
      if (added && (!fMoved || !fS->range.on() || fS->rangeNarrow())) fS->dropRange();  // nothing drawn: the others stay as they were
      else if (!fMoved) fS->setRange({});
      else if (fS->rangeNarrow()) fS->rangeCut();  // drawn straight down: a cutting line
      fS->box()->drawn();
      fS->box()->changed();  // it stands: its handles and its numbers come
      return true;
    }
    if (g == G::Hook) {
      int a, bb;
      if (fS->toolGesture && S->findClip(fClipId, a, bb)) fS->toolGesture(2, fClipId, p, clipRect(a, bb), e.mods, 0);
      return true;
    }
    if (g == G::RightPress && fWarpBox && fMoved) {
      invalidate(fBox.makeOutset(2, 2));
      fBox = SkRect::MakeEmpty();
      return true;
    }
    if (g == G::Warp && !fMoved && fPickClick >= 0) {
      if (int a, bb; S->findClip(fClipId, a, bb)) fS->pickWarp(S->tracks[a].clips[bb], fPickClick, true);
      return true;
    }
    if (g == G::RightPress && !fMoved) {  // a right click: the clip's menu (or the track's on empty space)
      SkRect wr = winRect();
      SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
      if (!fClipId.empty()) fS->clipMenu(fClipId, at, fDotS);
      else {
        int t = fS->trackAtY(p.y() + fS->fV.y0);
        if (t >= 0) fS->trackMenu(t, at, std::max(0.0, beatAt(p.x())));
        else if (p.y() + fS->fV.y0 >= fS->contentHeight()) fS->emptyMenu(at);  // under the Master row
        else if (p.y() + fS->fV.y0 < fS->masterTop() + ArrangeScreen::kAddH) fS->emptyMenu(at);  // the add-track rows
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
    if (g == G::Move && fOut) {
      S->endGesture();
      if (carryOut(2, p)) S->squashSince(fSteps0, S->undoLabel());  // one undo step
      fOut = false;
      if (!fCopyIds.empty()) fS->select(fCopyIds, false);  // a copy: what stays in the song is still selected
      return true;
    }
    if ((g == G::StretchR || g == G::StretchL) && fMoved) {
      S->endGesture();
      if (!fStretchSel) fS->select(S->chainOf(fClipId), false);
      const song::Song::Stretch s = std::move(fStretch);
      fStretch = {};
      std::vector<std::string> fresh;
      for (const std::string& id : s.fresh) if (int a, bb; S->findClip(id, a, bb) && S->tracks[a].clips[bb].warpOn) fresh.push_back(id);
      if (!fresh.empty() && fS->onStretched) { fS->onStretched(fresh); S->squashSince(fSteps0, "Stretch clips"); }
      fS->edited(true);
      return true;
    }
    if (g == G::Slip && fMoved) { slipDrop(); return true; }
    if (g == G::Turn && fMoved) { turnDrop(); return true; }
    if (g == G::Held && fMoved) return true;
    if ((g == G::Move || g == G::StretchR || g == G::StretchL || g == G::Slip || g == G::Turn || g == G::Held) && !fMoved && !fShiftOff.empty()) {  // Shift-click on a selected clip: it leaves the selection
      fS->deselect(fShiftOff);
      fShiftOff.clear();
      return true;
    }
    if (g == G::Move && fMoved && fGhost >= 0) { dropGhost(); return true; }
    if (g == G::Move && fMoved) {
      dropped();
      const bool toAudio = fS->onMidiOnAudio && std::any_of(fOrig.begin(), fOrig.end(), [&](const Orig& o) {  // they go home and come back as audio
        int a, b;
        return S->findClip(o.id, a, b) && S->tracks[a].clips[b].midi && S->tracks[a].kind == "audio" && S->tracks[o.track].kind != "audio";
      });
      if (!toAudio) landed();
    }
    if (g == G::Move && fMoved && fCopied && fLink && fCopySrc.size() == fCopyIds.size()) {  // linked copies (one undo step)
      S->endGesture();
      if (S->linkClips(fCopySrc, fCopyIds)) S->squashSince(fSteps0, "Linked copy");
      fS->edited(true);
      return true;
    }
    if (g == G::Move && !fMoved && (e.mods & kAlt) && !(e.mods & (kShift | kPrimary))) {  // Alt-click: cut there
      if (S->splitClips(fS->sel.count(fClipId) ? fS->selected() : std::vector<std::string>{fClipId}, fS->snapBeat(beatAt(p.x()), false))) fS->edited();
      return true;
    }
    if (g == G::Move && fMoved && fCopied && !fLink) {  // a plain copy (the clips in the hand) of a linked clip is unique
      S->endGesture();
      if (S->unlinkClips(fCopySrc)) S->squashSince(fSteps0, "Copy clips");
    }
    if (g == G::Move && !fMoved && !(e.mods & (kShift | kPrimary))) {  // a click on a selected clip: only it
      int a, b;
      if (S->findClip(fClipId, a, b)) {
        fS->select({fClipId}, false);
        // task WLP5c: with the note editor inside a clip, a click on another MIDI clip edits that one (the page's PIC)
        if (fS->editingAudio() && !S->tracks[a].clips[b].midi) fS->fAudioBar->open(fClipId);
        PianoRoll* R = fS->pianoRoll();
        if (R && R->inClip && R->isOpen() && R->clipId != fClipId && S->tracks[a].clips[b].midi) fS->openPianoRoll(fClipId);
      }
      return true;
    }
    if (g == G::Move && fMoved && fS->onMidiOnAudio) {  // task NGP7: MIDI clips that landed on an audio track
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
        S->moveClips(back, false, true);  // still part of the drag: their automation goes home as it was
        S->endGesture();
        fS->edited(true);
        for (size_t i = 0; i < drop.size() && i < at.size(); ++i) fS->onMidiOnAudio(drop[i].first, drop[i].second, at[i].second);
        return true;
      }
      S->endGesture();
      fS->edited(true);
      return true;
    }
    if (!fGroupOn && (g == G::Repeat || g == G::RepeatL || g == G::ChainR || g == G::ChainL) && fMoved) {  // the whole chain is selected
      const std::vector<std::string> ids(fRep.ids.begin(), fRep.ids.begin() + std::min<long>(fRep.n, (long)fRep.ids.size()));
      fS->select(ids, false);
      static bool told = false;
      if (fRep.n > 1 && !told && window()) {
        told = true;
        window()->notify("One clip with " + std::to_string(fRep.n) + " repeats: they move together and share notes and automation. Right-click a repeat to make it a single clip.", 1);
      }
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
  if (isThin(t)) { const SkRect r = thin(t).pan; return r.isEmpty() ? SkRect::MakeXYWH(-4000, 0, 51, 15) : r; }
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
  const float h = fS->rowHeight(t);
  return SkRect::MakeXYWH(fS->fSong->tracks[t].depth * 14.f + 2, h < 38 ? y + h / 2 - 7 : y + 22, 14, 14);
}
// a lane's trim fader: under its name, left of the buttons; its number at the right end (lane_trim.cpp)
SkRect ArrHeaders::trimRect(int t, int lane) const {
  if (fS->laneHeight(t, lane) < 30 || fS->fTimeline->hand().trimPid(t, lane).empty()) return SkRect::MakeEmpty();
  const float x = fS->fSong->tracks[t].depth * 14.f + 24, y = laneTopV(t, lane) + laneLine2(t, lane) + 1;
  return SkRect::MakeLTRB(x, y, bounds().width() - (lane ? 54 : 76), y + 14);
}
SkRect ArrHeaders::trimNumber(int t, int lane) const {
  const SkRect r = trimRect(t, lane);
  return r.width() < 70 ? r : SkRect::MakeLTRB(r.right() - 48, r.top(), r.right(), r.bottom());
}
void ArrHeaders::paintTrim(SkCanvas* c, const Ctx& x, int t, int lane) {
  const SkRect r = trimRect(t, lane);
  if (r.isEmpty()) return;
  const Theme& th = x.th;
  const LaneHand& H = fS->timeline()->hand();
  const std::string pid = H.trimPid(t, lane);
  const song::AutoTrim& a = H.trimAt(pid);
  const bool held = H.trimHeld() == pid, off = fS->fSong->tracks[t].lanes[lane].off;
  const SkColor col = off ? th.dis : th.warn;
  const float rad = markCorner(2);
  c->drawRRect(SkRRect::MakeRectXY(r, rad, rad), fillP(th.well));
  const SkRect n = trimNumber(t, lane);
  if (n.left() > r.left()) {  // the travel: from the middle to where it stands; at 0 only its middle mark, as every control that does nothing
    const float l = r.left() + 4, e = n.left() - 2, m = (l + e) / 2;
    const float at = m + float(std::clamp(a.level / song::trimFader(pid), -1.0, 1.0)) * (e - l) / 2;
    if (std::fabs(at - m) > 0.5f) c->drawRect(SkRect::MakeLTRB(std::min(at, m), r.top() + 2, std::max(at, m), r.bottom() - 2), fillP(withAlpha(col, 0.45f)));
    c->drawRect(SkRect::MakeLTRB(m - 0.5f, r.top() + 4, m + 0.5f, r.bottom() - 4), fillP(th.mut));
    c->drawRect(SkRect::MakeLTRB(at - 1, r.top() + 2, at + 1, r.bottom() - 2), fillP(off ? th.dis : held ? th.ink : a.level == 0 ? th.mut : th.lab));
  }
  const std::string s = song::trimText(a.level, song::trimInDb(pid));
  textAt(c, x, s, n.right() - 5 - textW(x, s, 10, true), n.top() + 10.5f, 10, a.level == 0 && !held ? th.mut : off ? th.dis : th.ink, true);
}
bool ArrHeaders::trimPointer(const PointerEvent& e, SkPoint p) {
  LaneHand& H = fS->timeline()->hand();
  if (e.kind == PointerEvent::Down) {
    if (e.button != 0) return false;
    int lane = -1;
    const int t = fS->trackAtY(p.y() + fS->fV.y0, &lane);
    if (t < 0 || lane < 0 || t >= (int)fS->fSong->tracks.size() || !trimRect(t, lane).contains(p.x(), p.y())) return false;
    const std::string pid = H.trimPid(t, lane);
    fTrimT = t, fTrimL = lane;
    fP0 = p;
    fTrimMoved = false;
    if (e.clicks >= 2) { H.trimSet(t, lane, 0); fTrimT = -1; return true; }  // back to 0, the trim line's dots stay
    fTrimV0 = H.trimAt(pid).level;
    return true;
  }
  if (fTrimT < 0) return false;
  const std::string pid = H.trimPid(fTrimT, fTrimL);
  if (e.kind == PointerEvent::Move) {
    if (!fTrimMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 3) return true;
    if (!fTrimMoved) { fTrimMoved = true; fP0 = p; if (!H.trimHold(fTrimT, fTrimL)) { fTrimT = -1; return true; } }
    const bool db = song::trimInDb(pid);
    const double F = song::trimFader(pid), k = db ? 10 : 100;  // tenths of a dB, whole percent
    double v = fTrimV0 + ((p.x() - fP0.x()) - (p.y() - fP0.y())) / 90.0 * F * (e.mods & kShift ? 0.1 : 1);
    if (!(e.mods & kShift) && std::fabs(v) < F * 0.025) v = 0;  // it holds a little at 0
    H.trimTo(std::round(std::clamp(v, std::min(-F, fTrimV0), std::max(F, fTrimV0)) * k) / k);
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    const int t = fTrimT, l = fTrimL;
    fTrimT = -1;
    if (fTrimMoved) H.trimDrop("Trim automation");
    else if (trimNumber(t, l).contains(p.x(), p.y())) typeTrim(t, l);
    laneChanged(t, l);
  }
  return true;
}
void ArrHeaders::typeTrim(int t, int lane) {
  LaneHand& H = fS->timeline()->hand();
  const std::string pid = H.trimPid(t, lane);
  if (pid.empty()) return;
  const std::string track = fS->fSong->tracks[t].id;
  typeOver(this, trimNumber(t, lane), song::trimText(H.trimAt(pid).level, song::trimInDb(pid)), [this, track, pid](const std::string& s) {
    const TypedNumber n = readNumber(s);
    const int ti = fS->fSong ? fS->fSong->trackIndex(track) : -1;
    if (ti < 0 || !n.ok) return;
    for (size_t l = 0; l < fS->fSong->tracks[ti].lanes.size(); ++l)
      if (fS->fSong->tracks[ti].lanes[l].key == "p:" + pid) fS->timeline()->hand().trimSet(ti, (int)l, song::trimInDb(pid) ? n.v : n.v / 100);
  });
}
void ArrHeaders::typeVolume(int t) {
  if (t < 0 || t >= (int)fS->fSong->tracks.size()) return;
  const std::string track = fS->fSong->tracks[t].id;
  const double vol = fS->volNow(fS->fSong->tracks[t]);
  char now[24];
  std::snprintf(now, sizeof now, vol > 1e-3 ? "%.1f dB" : "-inf dB", 20 * std::log10(std::max(1e-6, vol)));
  typeOver(this, volRect(t), now, [this, track](const std::string& s) {
    const TypedNumber n = readNumber(s);
    const int ti = fS->fSong ? fS->fSong->trackIndex(track) : -1;
    if (ti < 0 || !n.ok) return;
    const double v = n.v <= -60 ? 0 : std::pow(10, std::min(n.v, 6.0) / 20);
    fS->withStart(ti, "vol", fS->fSong->tracks[ti].vol);  // several selected: all of them, as with the hand
    fS->touchParam(ti, "vol", v, 0);
    fS->withMove(v);
    fS->touchParam(ti, "vol", v, 2);
    fS->withEnd();
    invalidate();
  });
}

SkRect ArrHeaders::laneButton(int t, int lane, int which) const {
  float y = laneTopV(t, lane);
  return SkRect::MakeXYWH(bounds().width() - 46 + which * 22, y + laneLine2(t, lane), 19, 16);
}
// the name has the first line for itself, the value and the buttons are under it; a very low lane has one line
float ArrHeaders::laneLine2(int t, int l) const { const float h = fS->laneHeight(t, l); return h < 30 ? (h - 16) / 2 : std::min(20.f, h - 18); }
std::string ArrHeaders::laneName(int t, int lane) const {
  const song::Track& T = fS->fSong->tracks[t];
  const std::string own = T.name + " \xC2\xB7 ", &l = T.lanes[lane].label;  // the lane is under its track: without the track's name
  return l.rfind(own, 0) == 0 ? l.substr(own.size()) : l;
}

// task WLP2: the track picture in a header's box, chosen from the name (and kind) like the web app's icons
void drawTrackIcon(SkCanvas* c, const song::Track& t, SkRect box, SkColor col, float line) {
  std::string n = t.name;
  for (char& ch : n) ch = (char)std::tolower((unsigned char)ch);
  auto has = [&](const char* k) { return n.find(k) != std::string::npos; };
  const float cx = box.centerX(), cy = box.centerY();
  SkPaint p = lineP(col, line);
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

constexpr SkColor kMuteLit = 0xffe0a03b, kSoloLit = 0xff3b78e0, kArmLit = 0xffd8404a, kReadLit = 0xff2f9e57, kLaneLit = 0xff4c6fd8;
// a small grey button (web .zw buttons): face, rim, text or a picture
static void hdrButton(Lit& lit, SkCanvas* c, const Ctx& x, SkRect r, const char* label, bool on, SkColor onFace, SkColor onInk, bool off = false) {
  lit.button(r, {.on = on, .onColor = onFace, .radius = 3});
  if (label && *label) {
    SkColor ink = on ? onInk : x.th.flat ? (off ? x.th.dis : label[1] ? x.th.ink : x.th.lab) : (off ? pageC(0xff6c7079) : pageC(0xffd9dce2));
    textAt(c, x, label, r.centerX() - textW(x, label, 10.5f) / 2, r.centerY() + 3.8f, 10.5f, ink, false, true);
  }
}

// the sign on such a button: white on a lit face, otherwise the label grey in the flat look
static SkColor signInk(const Theme& th, bool on, SkColor own) { return !th.flat ? pageC(own) : on ? SK_ColorWHITE : th.lab; }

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

double ArrangeScreen::volNow(const song::Track& t) const { return autoNow(t, song::Knob::Vol, "vol", t.vol); }
double ArrangeScreen::panNow(const song::Track& t) const { return autoNow(t, song::Knob::Pan, "pan", t.pan); }
double ArrangeScreen::autoNow(const song::Track& t, song::Knob::Kind kind, const char* key, double stored) const {
  const std::string pid = "t:" + t.id + ":" + key;
  if (double v; liveKnob(pid, v)) { song::Knob k; k.kind = kind; return k.real(v); }
  const auto it = fSong->pauto.find(pid);
  if (it == fSong->pauto.end() || it->second.empty() || fSong->laneOff(pid)) {
    return mixValue(pid, stored);  // between two sections' mixes it glides
  }
  song::Knob k;
  k.kind = kind;
  return k.real(song::ptsAtPass(it->second, fBeat, 0, fSong->pass, pid));  // the lane's points are the fader's travel, not the gain
}

HdrState ArrangeScreen::hdrState(int ti, int part) const {
  HdrState s;
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return s;
  const song::Track& t = fSong->tracks[ti];
  const bool bus = t.group || t.bus, ret = t.kind == "return";
  s.name = shownName(t.id, t.name);
  s.color = window() ? window()->theme().clipCol(t.color) : t.color;
  s.mute = t.mute;
  s.group = flatLook() ? t.group : bus;  // a group has its count and fold arrow where a track has its number
  s.frozen = t.frozen;
  if (!fHeaders->signInPicture(ti)) s.sign = trackSign(t.id);
  s.lanes = (int)t.lanes.size();
  auto raw = [&] { return fSong->value().get("tracks").at((size_t)ti); };
  switch (part) {
    case HpStrip: s.number = std::to_string(ti + 1); if (const HdrLayout* L = hdrGrid(ti)) s.right = L->side == 'R'; break;
    case HpIcon: s.icon = [t = &t, col = flatLook() ? pageTheme().lab : bus ? s.color : SkColor(0xff9a9ea7)](SkCanvas* c, SkRect r) { drawTrackIcon(c, *t, r, col); };
      s.picSign = trackSign(t.id);
      if (const TrackSign g = s.picSign; g.on) s.icon = [g](SkCanvas* c, SkRect r) { drawSignPicture(c, r, g); };
      break;
    case HpMute: s.on = t.mute; break;
    case HpSolo: s.on = t.solo; break;
    case HpVol: s.vol = volNow(t); break;
    case HpPan: s.pan = panNow(t); s.split = t.split; if (t.split) s.sides = sidesNow(t); s.held = fHeaders->fSplit.held(ti); break;
    case HpArm: s.na = bus; s.on = armed(t.id); break;
    case HpMon: { const int m = monitorOf ? monitorOf(ti) : -1; s.gone = m < 0; s.on = m == 2 || (m == 1 && monitorHears && monitorHears(ti)); s.half = m == 1; break; }
    case HpRead: s.on = t.read; break;
    case HpWrite: s.on = t.autoArm; break;
    case HpLanes: s.on = !t.lanes.empty(); s.arrow = fHeaders->laneArrow(ti); break;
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

static void drawFold(SkCanvas* c, SkColor ink, const SkRect& f, bool closed) {  // the flat look's fold arrow: an open one, like every other arrow
  SkPaint p = lineP(ink, 1.3f);
  p.setAntiAlias(true);
  p.setStrokeCap(SkPaint::kRound_Cap);
  drawArrow(c, {f.centerX(), f.centerY()}, 1.25f, closed ? 0.f : 1.f, p);
}

static std::string volText(double vol) {
  const double db = vol > 1e-6 ? 20 * std::log10(vol) : -99;
  char d[16];
  std::snprintf(d, sizeof d, db <= -60 ? "-inf" : "%.1f", db);
  return d;
}
std::string ArrHeaders::dragNumber(int t, bool volumeShown) const {
  if (fVolTrack == t && !volumeShown) return volText(fS->hdrState(t, HpVol).vol);
  if (const SplitPan::Part h = fSplit.held(t); h != SplitPan::None) {
    const SplitPan::Sides s = fS->hdrState(t, HpPan).sides;
    return panNumber(h == SplitPan::Left ? s.l : h == SplitPan::Right ? s.r : (s.l + s.r) / 2);
  }
  if (fPanTrack == t) return panNumber(fS->hdrState(t, HpPan).pan);
  return "";
}

static constexpr float kSelLift = 0.13f;  // Classic: how much lighter the selected track's header is

SkColor ArrHeaders::rowGround(const Theme& th, SkColor tc, bool group) {
  if (glassCard) return withAlpha(tc, group ? 0.34f : 0.26f);  // a wash of its colour over the glass
  if (th.flat) return tc;  // full colour (Ilja, 26 Dec 2026)
  return group ? mix(tc, shaded(pageC(0xff17191c)), 0.20f) : shaded(pageC(0xff1b1d20));
}

// a row in its track's colour: the picture is drawn in that row's light ink, not in the page's grey
void dressIcon(HdrState& s, const song::Track& t, const Theme& th) {
  if (!th.onTrack) return;
  if (const TrackSign g = s.picSign; g.on) s.icon = [g, ink = th.ink](SkCanvas* c, SkRect r) { drawSignPicture(c, r, g, ink); };
  else s.icon = [&t, ink = th.lab](SkCanvas* c, SkRect r) { drawTrackIcon(c, t, r, ink); };
}

static std::string cutTo(const Ctx& x, std::string s, float room, float size) {
  if (textW(x, s, size) <= room) return s;
  while (!s.empty() && textW(x, s + "\xE2\x80\xA6", size) > room) utf8::pop(s);
  return s.empty() ? s : s + "\xE2\x80\xA6";
}

void ArrHeaders::paintGridRow(SkCanvas* c, const Ctx& x, int i, const HdrLayout& L, Lit& lit) {
  const song::Track& t = fS->fSong->tracks[i];
  const float y = fS->fRowY[i] - fS->fV.y0, h = fS->rowHeight(i);
  const HdrGrid g = HdrGrid::of(L, SkRect::MakeXYWH(0, y, bounds().width(), h), t.depth * 14.f);
  const bool sideStrip = g.side == 'L' || g.side == 'R';
  for (int k = 0; k < HpCount; ++k) {
    SkRect r = g.rect(L, k);
    if (r.isEmpty() || !L.on[k]) continue;
    if (k == HpTitle) r.fRight -= versionRoom(i);
    HdrState s = fS->hdrState(i, k);
    if (k == HpTitle && t.group && !sideStrip) s.indent = 14;
    if (k == HpIcon) dressIcon(s, t, x.th);
    if (k == HpTitle)
      if (std::string n = dragNumber(i, !g.small); !n.empty()) s.name = std::move(n);  // in the name's place while it is dragged
    drawHdrPart(c, x, k, r, s, L.pan, g.small, &lit);
    if (k != HpStrip || !sideStrip) continue;
    const SkColor ink = x.th.flat ? x.th.plateInk : SkColor(0xff15161a);
    if (!t.group && !t.bus) { if (h >= 40) drawKind(c, t.kind == "audio", r.left() + 3, y + 20, ink); continue; }
    if (h < 40) continue;
    if (!x.th.flat) drawTrackIcon(c, t, SkRect::MakeXYWH(r.left() + 1, y + 3, 16, 14), ink);
    if (!t.group) continue;
    int n = 0;
    const auto& T = fS->fSong->tracks;
    for (size_t j = i + 1; j < T.size() && T[j].depth > t.depth; ++j) n += T[j].depth == t.depth + 1;
    const std::string cs = std::to_string(n);
    if (x.th.flat) textAt(c, x, cs, r.centerX() - textW(x, cs, 11) / 2, y + 14, 11, ink, false, true);  // where a track has its number
    else textAt(c, x, cs, r.centerX() - textW(x, cs, 12) / 2, y + h - 7, 12, ink, false, true);
  }
  if (t.group && x.th.flat) {
    drawFold(c, sideStrip ? x.th.plateInk : x.th.lab, foldRect(i), t.fold);
  } else if (t.group) {
    const SkRect f = foldRect(i);
    c->drawPath(t.fold ? tri({f.left() + 5, f.top() + 3}, {f.right() - 4, f.centerY()}, {f.left() + 5, f.bottom() - 3})
                       : tri({f.left() + 3, f.top() + 4}, {f.right() - 3, f.top() + 4}, {f.centerX(), f.bottom() - 3}),
                fillP(sideStrip ? SkColor(pageC(0xff15161a)) : SkColor(pageC(0xffd9dce2))));
  }
}

void ArrHeaders::paintThin(SkCanvas* c, const Ctx& x, int i, Lit& lit) {
  const Thin T = thin(i);
  static constexpr int kBtn[8] = {HpMute, HpSolo, HpArm, HpEdit, -1, -1, HpLanes, HpMon};
  if (!T.icon.isEmpty()) {
    HdrState s = fS->hdrState(i, HpIcon);
    dressIcon(s, fS->fSong->tracks[(size_t)i], x.th);
    drawHdrPart(c, x, HpIcon, T.icon, s, 0, true, &lit);
  }
  HdrState title = fS->hdrState(i, HpTitle);
  if (std::string n = dragNumber(i, T.vol.width() >= 64); !n.empty()) title.name = std::move(n);  // no room for it elsewhere: in the name's place while it is dragged
  SkRect name = T.name;
  name.fRight -= versionRoom(i);
  drawHdrPart(c, x, HpTitle, name, title, 0, true, &lit);
  if (!T.vol.isEmpty()) {
    const HdrState s = fS->hdrState(i, HpVol);
    SkRect r = T.vol;
    if (r.width() >= 64) {  // the number in front of its slider
      textAt(c, x, volText(s.vol), r.left() + 1, r.centerY() + 3.4f, 9.5f, x.th.onTrack ? x.th.lab : pageC(0xffb9bdc6), true);
      r.fLeft += std::ceil(textW(x, "-00.0", 9.5f, true)) + 5;  // the same start on every row, clear of the longest number
    }
    drawHdrPart(c, x, HpVol, r, s, 0, true, &lit);
  }
  drawHdrPart(c, x, HpPan, T.pan, fS->hdrState(i, HpPan), 0, true, &lit);
  for (int b = 0; b < 8; ++b)
    if (kBtn[b] >= 0 && !T.btn[b].isEmpty()) drawHdrPart(c, x, kBtn[b], T.btn[b], fS->hdrState(i, kBtn[b]), 0, true, &lit);
}

// where the track goes, at the end of the row of small signs: an arrow and the name of its group, another track or the Master
void ArrHeaders::paintOut(SkCanvas* c, const Ctx& x, int i, const SkRect& r) {
  const std::string to = cutTo(x, fS->outputOf(i), r.width() - 13, 10.5f);
  const float l = r.right() - textW(x, to, 10.5f), cy = r.centerY();
  SkPaint p = lineP(x.th.mut, 1.1f);
  p.setAntiAlias(true);
  c->drawLine(l - 12, cy, l - 5, cy, p);
  c->drawLine(l - 7.5f, cy - 2.5f, l - 5, cy, p);
  c->drawLine(l - 7.5f, cy + 2.5f, l - 5, cy, p);
  textAt(c, x, to, l, cy + 3.7f, 10.5f, x.th.mut);
}

// the highest level since Play over the bars, in whole dB; over 0 dB on red until it is taken away
void ArrHeaders::paintPeakNumber(SkCanvas* c, const Ctx& x, int i) {
  const SkRect r = numberRect(i);
  if (r.isEmpty()) return;
  const std::string n = peakShort(i);
  if (n.empty()) return;
  const bool over = fOver.count(fS->fSong->tracks[(size_t)i].id) > 0;
  if (over) c->drawRect(r, fillP(x.th.meter[3]));
  textAt(c, x, n, r.centerX() - textW(x, n, 8.5f) / 2, r.centerY() + 3.1f, 8.5f, x.th.ink, false, true);
}

// The selected tracks: one thin white frame. Neighbours share it, a track that stands apart has its own (Ilja, 26 Dec 2026).
bool ArrangeScreen::trackPicked(int i) const {
  if (!fSong || i < 0 || i >= (int)fSong->tracks.size()) return false;
  return trackSel.empty() ? trackShown(i) : trackSel.count(fSong->tracks[(size_t)i].id) > 0;
}

std::vector<ArrHeaders::Run> ArrHeaders::selectedRuns() const {
  std::vector<Run> v;
  if (!fS->fSong) return v;
  bool open = false;
  for (int i = 0, last = -1; i < (int)fS->fSong->tracks.size(); ++i) {
    if (!fS->rowShown(i)) continue;  // in a folded group: the rows above and under it are neighbours
    if (!fS->trackPicked(i)) { open = false; continue; }
    const float up = fS->shiftOf(i) - fS->fV.y0, ind = fS->fSong->tracks[(size_t)i].depth * 14.f;
    const SkRect r = SkRect::MakeLTRB(ind, fS->fRowY[(size_t)i] + up + TrackLook::kGap, bounds().width(), std::max(fS->fRowY[(size_t)i] + up + 4, fS->rowEndShown(i) - fS->fV.y0 - TrackLook::kGap));
    if (open && fS->shiftOf(i) == fS->shiftOf(last)) {  // rows that slide apart have a frame each until they stand
      v.back().last = i;
      v.back().r = SkRect::MakeLTRB(std::min(v.back().r.left(), ind), v.back().r.top(), r.right(), r.bottom());
    } else {
      v.push_back({i, i, r});
    }
    open = true;
    last = i;
  }
  return v;
}

// The selection changed: the selected headers light up softly once and settle. Nothing moves after that.
void ArrHeaders::swell() {
  if (!flatLook() || Tween::instant) return;
  fSwell.w.jump(1);
  fSwell.to = 1;
  fSwell.aim(0, 0.22);  // snappy (Ilja, 26 Dec 2026)
  animate();
}

bool ArrHeaders::swellStep(double t) {
  if (!swelling()) return false;
  const bool on = fSwell.step(t);
  if (!on) fSwell.end();
  for (const Run& q : selectedRuns()) invalidate(q.r);
  return on;
}

void ArrHeaders::hoverRow(int t) {
  if (!flatLook()) t = -1;
  if (t == fRowOver) return;
  for (int k : {fRowOver, t}) if (k >= 0 && fS->fSong && k < (int)fS->fSong->tracks.size()) invalidate(faceRect(k));
  fRowOver = t;
}

void ArrHeaders::paintSelection(SkCanvas* c, const SkRect& clip) {
  if (const int t = fRowOver; t >= 0 && t < (int)fS->fSong->tracks.size() && fS->rowShown(t) && !fS->trackPicked(t) && !dragging()) {
    SkPaint q = lineP(withAlpha(SK_ColorWHITE, 0.44f), 1);
    q.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(faceRect(t).makeOffset(0, fS->shiftOf(t)).makeInset(0.5f, 0.5f), 1, 1), q);
  }
  SkPaint p = lineP(SK_ColorWHITE, 1);
  p.setAntiAlias(true);
  const float glow = 0.135f * fSwell.at(window() ? window()->now() : 0);  // just selected: a soft light that settles (swell)
  for (const Run& q : selectedRuns()) {
    if (q.r.bottom() < clip.top() || q.r.top() > clip.bottom()) continue;
    const float k = TrackLook::kCorner - 0.5f;
    const SkVector on{k, k}, off{0, 0}, corners[4] = {on, off, off, on};
    SkRRect rr;
    rr.setRectRadii(q.r.makeInset(0.5f, 0.5f), corners);
    if (glow > 0.002f) c->drawRRect(rr, fillP(withAlpha(SK_ColorWHITE, glow)));
    c->drawRRect(rr, p);
  }
}

// ---- the tracks float over the arrangement: a card for each track with its lanes, and one for the Master
SkRect ArrHeaders::card(int t) const {
  const float up = fS->fV.y0 - fS->shiftOf(t);
  return SkRect::MakeLTRB(fS->fSong->tracks[t].depth * 14.f, fS->fRowY[t] - up + cardGap(), bounds().width(), std::max(fS->fRowY[t] - up + cardGap(), fS->rowEndShown(t) - fS->fV.y0 - cardGap()));
}

// the track whose note's corner is at this point (-1 = none)
int ArrHeaders::noteAt(SkPoint p) const {
  const song::Song* S = fS->fSong.get();
  if (!S || !area().contains(p.x(), p.y())) return -1;
  for (size_t i = 0; i < S->tracks.size(); ++i)
    if (!S->tracks[i].note.empty() && fS->rowShown((int)i) && NoteMarks::fold(card((int)i)).contains(p.x(), p.y())) return (int)i;
  return -1;
}

void ArrHeaders::eachCard(const std::function<void(const SkRect& r, float radius)>& f) const {
  const song::Song* S = fS->fSong.get();
  if (!S) return;
  const float h = area().bottom(), top = area().top();
  auto put = [&](SkRect r, float rad) {  // cut off at the top bar
    r.fTop = std::max(r.fTop, top);
    if (r.height() > 0 && r.top() < h) f(r, rad);
  };
  for (size_t i = 0; i < S->tracks.size(); ++i) if (fS->rowShown((int)i)) put(card((int)i), cardR());
  put(masterRect(0), masterR());
  for (int b = 8; b <= 10; ++b) put(masterRect(b), 4);
}

bool ArrHeaders::hitSelf(SkPoint p) const {
  const song::Song* S = fS->fSong.get();
  if (!S) return false;
  const float y = p.y() + fS->fV.y0;
  if (fS->masterEdge(p.y()) || masterRect(0).contains(p.x(), p.y())) return true;
  if (masterRect(5).contains(p.x(), p.y())) return true;  // the whole add-track row: crossing its edges must not close "+ Add track"
  return !S->tracks.empty() && y >= fS->fRowY[0] - 3 && y < fS->fRowY[S->tracks.size()] + 3;
}

void ArrHeaders::covers(std::vector<SkRRect>& out) const {
  const SkRect w = winRect();
  const float s = winScale();
  eachCard([&](const SkRect& r, float rad) {
    SkRect q = SkRect::MakeXYWH(w.left() + r.left() * s, w.top() + r.top() * s, r.width() * s, r.height() * s);
    if (q.intersect(winArea())) out.push_back(SkRRect::MakeRectXY(q, rad * s, rad * s));
  });
}

bool ArrHeaders::hides(const SkRect& win) const {
  const SkRect w = winRect();
  const float s = winScale();
  bool in = false;
  eachCard([&](const SkRect& r, float rad) {
    const float k = rad * 0.3f;  // inside the round corners
    in = in || SkRect::MakeXYWH(w.left() + r.left() * s, w.top() + r.top() * s, r.width() * s, r.height() * s).makeInset(k * s, k * s).contains(win);
  });
  return in && !fS->laneSlide && fS->heldRow < 0;
}

// One track's header, without its lanes. In the flat look it is painted in the track's own theme (track_look.h).
void ArrHeaders::paintRow(SkCanvas* c, const Ctx& page, int i, Lit& lit) {
  const song::Song* S = fS->fSong.get();
  const song::Track& t = S->tracks[(size_t)i];
  const Theme& th = trackTheme(page.th, t.color, t.mute, fS->trackPicked(i));
  const Ctx x{th, page.text, page.now};
  std::optional<ScreenColours> white;  // pageC() answers with light writing in a light theme too
  if (th.flat && page.th.light) white.emplace();
  lit.dress(th.onTrack ? &th : nullptr);
  const float w = bounds().width(), y = fS->fRowY[(size_t)i] - fS->fV.y0, h = fS->rowHeight(i), ind = t.depth * 14.f;
  const SkRect row = SkRect::MakeXYWH(0, y, w, h);
  const SkColor tc = page.th.clipCol(t.color), rowLine = pageC(0xff0f1012);
  const bool grp = t.group || t.bus;
  const HdrLayout* grid = fS->hdrGrid(i);
  SkAutoCanvasRestore keep(c, true);
  if (MeterView* m = i < (int)fMeters.size() ? fMeters[(size_t)i] : nullptr; m && th.flat) m->setOwn(th.accent);
  else if (m && m->own()) { m->setLook(0, 0, 0, MeterView::Gradient); m->bare = false; m->arrow = true; }  // back to Classic
  if (th.flat) {  // full colour: the ground, the darker number strip, and from the row of small signs down one step darker
    if (!glassCard) c->drawRect(row, fillP(th.bg));
    const float see = glassCard ? 0.68f : 1;  // Everything glass: the song shows through the colour, not through the controls
    const SkRect face = faceRect(i);
    const SkVector q{TrackLook::kCorner, TrackLook::kCorner}, none{0, 0}, corners[4] = {q, none, none, q};
    SkRRect rr;
    rr.setRectRadii(face, corners);
    c->clipRRect(rr, true);
    c->drawRect(SkRect::MakeLTRB(face.left(), face.top(), face.right(), std::min(face.bottom(), bandTop(i))), fillP(withAlpha(th.panel, see)));
    if (!grid) c->drawRect(stripRect(i), fillP(th.plate));
    if (const float at = bandTop(i); at < face.bottom()) c->drawRect(SkRect::MakeLTRB(face.left(), at, face.right(), face.bottom()), fillP(withAlpha(th.panel2, see)));
  } else {
    c->drawRect(row, fillP(rowGround(th, tc, grp)));  // groups tinted with their colour, tracks dark
  }
  if (grp && !th.flat) {  // the tint fades to the right like the web's group card
    SkPoint pts[2] = {{0, y}, {w, y}};
    SkColor cols[2] = {withAlpha(tc, 0.12f), withAlpha(tc, 0.0f)};
    SkPaint g;
    g.setShader(SkGradientShader::MakeLinear(pts, cols, nullptr, 2, SkTileMode::kClamp));
    c->drawRect(row, g);
  }
  const bool shown = fS->trackShown(i);
  if (shown && !th.flat) c->drawRect(row, fillP(withAlpha(pageC(0xffffffff), kSelLift)));  // the flat look: paintSelection
  lit.halo(SkRect::MakeLTRB(ind + 18, y, w, y + h));
  if (!th.flat && fS->trackSel.count(t.id)) c->drawRect(row, fillP(withAlpha(th.accent, 0.22f)));  // one of several selected tracks
  if (grid) {  // moved by hand in Track controls
    paintGridRow(c, x, i, *grid, lit);
    if (!th.flat) c->drawLine(0, std::floor(y + h) - 0.5f, w, std::floor(y + h) - 0.5f, lineP(rowLine));
  } else {  // the look Fortuan starts with (not indented)
  // the colour column: number + kind for tracks; folder, fold arrow and count for groups
  const SkRect col = SkRect::MakeXYWH(ind, y, TrackLook::kStrip, h);
  // OLED care: a thin edge in the track's colour and the number in it, instead of a bright block that never moves
  const bool calm = !th.flat && staticBright < 1 && !t.mute;
  if (!th.flat) c->drawRect(calm ? SkRect::MakeXYWH(ind, y, 3, h) : col, fillP(t.mute ? th.dis : calmC(tc)));
  const SkColor colInk = th.flat ? th.plateInk : calm ? calmC(mix(tc, SK_ColorWHITE, 0.5f)) : pageC(0xff15161a);
  if (grp) {
    SkRect ic = SkRect::MakeXYWH(col.left() + 1, y + 3, 16, 14);
    if (!th.flat && (h >= 38 || !t.group)) drawTrackIcon(c, t, ic, colInk);  // a thin group shows its arrow only
    if (t.group) {
      SkRect f = foldRect(i);
      SkPath arrow = t.fold ? tri({f.left() + 5, f.top() + 3}, {f.right() - 4, f.centerY()}, {f.left() + 5, f.bottom() - 3})
                            : tri({f.left() + 3, f.top() + 4}, {f.right() - 3, f.top() + 4}, {f.centerX(), f.bottom() - 3});
      if (th.flat) drawFold(c, th.plateInk, f, t.fold);
      else c->drawPath(arrow, fillP(colInk));
      int n = 0;
      for (size_t j = (size_t)i + 1; j < S->tracks.size() && S->tracks[j].depth > t.depth; ++j) if (S->tracks[j].depth == t.depth + 1) ++n;
      std::string cs = std::to_string(n);
      if (th.flat) { if (h >= 38) textAt(c, x, cs, col.centerX() - textW(x, cs, 11) / 2, y + 14, 11, colInk, false, true); }  // where a track has its number
      else if (h >= 52) textAt(c, x, cs, col.centerX() - textW(x, cs, 12) / 2, y + h - 7, 12, colInk, false, true);
    }
  }
  if (!grp || (th.flat && !t.group)) {  // the flat look numbers a return too: its picture stands in the box beside it
    std::string num = std::to_string(i + 1);
    textAt(c, x, num, col.centerX() - textW(x, num, 11) / 2, h < 34 ? y + h / 2 + 3.5f : y + 14, 11, colInk, false, true);
    if (h >= 34 && !grp) drawKind(c, t.kind == "audio", col.left() + 3, y + 20, colInk);  // MIDI keys / audio wave under the number
  }
  if (isThin(i)) {
    paintThin(c, x, i, lit);
    if (!th.flat) c->drawLine(0, std::floor(y + h) - 0.5f, w, std::floor(y + h) - 0.5f, lineP(rowLine));
    if (!fS->fMarkTrack.empty() && t.id == fS->fMarkTrack) drawMark(c, row, MarkOn);
  } else {
  // the picture box
  SkRect ib = iconRect(i);
  if (th.flat) {
    c->drawRRect(SkRRect::MakeRectXY(ib, th.radius + 1, th.radius + 1), fillP(th.strip));
    lit.edge(ib, th.radius + 1);
    if (const auto g = fS->trackSign(t.id); g.on) drawSignPicture(c, ib, g, th.ink);
    else drawTrackIcon(c, t, ib, th.lab);
  } else {
    SkPoint pts[2] = {{0, ib.top()}, {0, ib.bottom()}};
    SkColor cols[2] = {pageC(0xff2b2e33), pageC(0xff1d1f23)};
    SkPaint g;
    g.setShader(SkGradientShader::MakeLinear(pts, cols, nullptr, 2, SkTileMode::kClamp));
    g.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(ib, 5, 5), g);
    SkPaint rim = lineP(pageC(0xff41454c));
    rim.setAntiAlias(true);
    c->drawRRect(SkRRect::MakeRectXY(ib.makeInset(0.5f, 0.5f), 5, 5), rim);
    lit.edge(ib, 5);
    if (const auto g = fS->trackSign(t.id); g.on) drawSignPicture(c, ib, g);
    else drawTrackIcon(c, t, ib, grp ? tc : pageC(0xff9a9ea7));
  }
  // the name
  SkRect mb = buttonRect(i, 0);
  c->save();
  float nx = nameRect(i).left() + 2;
  if (t.frozen) {  // a frozen track: the snowflake before its name
    SkPaint fp = lineP(th.onTrack ? th.ink : pageC(0xff7fd0ff), 1.4f);
    fp.setAntiAlias(true);
    const float cx = nx + 5, cy = y + 14.5f;
    for (int q = 0; q < 3; ++q) { const float a = 1.5707963f + q * 1.0471976f, dx = std::cos(a) * 5, dy = std::sin(a) * 5; c->drawLine(cx - dx, cy - dy, cx + dx, cy + dy, fp); }
    nx += 15;
  }
  if (const auto g = fS->trackSign(t.id); g.on && !signInPicture(i)) nx += signBefore(c, nx, nameRect(i), g, th.onTrack ? th.ink : 0);
  c->clipRect(SkRect::MakeLTRB(nx - 2, y, mb.left() - 3, y + h));
  std::string nm = fS->shownName(t.id, t.name);
  if (textW(x, nm, 13) > mb.left() - 5 - nx) {  // cut with an ellipsis like the web (Kick & B...)
    while (!nm.empty() && textW(x, nm + "...", 13) > mb.left() - 5 - nx) utf8::pop(nm);
    nm += "...";
  }
  if (const float at = nx + textW(x, nm, 13) + 6, room = mb.left() - 6 - at; th.flat && room >= 20)  // what plays, where the name leaves room for it
    if (std::string in = fS->instrumentOf(i); !in.empty() && in != nm && (room >= 44 || textW(x, in, 10.5f) <= room)) textAt(c, x, cutTo(x, std::move(in), room, 10.5f), at, y + 18.5f, 10.5f, th.mut);
  textAt(c, x, nm, nx, y + 19, 13, t.mute ? (th.flat ? th.lab : th.dis) : pageC(0xfff1f2f5), false, true);
  c->restore();
  // M S record
  hdrButton(lit, c, x, buttonRect(i, 0), "M", t.mute, kMuteLit, 0xff101114);
  hdrButton(lit, c, x, buttonRect(i, 1), "S", t.solo, kSoloLit, 0xffffffff);
  {
    SkRect rb = buttonRect(i, 2);
    bool armed = !grp && fS->armed(t.id);
    hdrButton(lit, c, x, rb, "", armed, kArmLit, 0xffffffff);
    c->drawCircle(rb.centerX(), rb.centerY(), 3.6f, fillP(grp ? (th.flat ? th.dis : pageC(0xff55585f)) : signInk(th, armed, armed ? 0xffffffff : 0xffd9dce2)));
  }
  // volume box: number on the left (on the right while the handle stands there), the handle where the fader sits
  {
    SkRect vr = volRect(i);
    hdrWell(c, th, vr);
    lit.screen(vr, markCorner(3));
    const double vol = fS->volNow(t);
    double db = vol > 1e-6 ? 20 * std::log10(vol) : -99;
    char dv[16];
    std::snprintf(dv, sizeof dv, db <= -60 ? "-inf" : "%.1f", db);
    float hx = vr.left() + 4 + float(std::clamp(vol, 0.0, 1.0)) * (vr.width() - 8);
    const float dw = textW(x, dv, 12, true);
    const bool right = hx - 2 < vr.left() + 7 + dw && hx + 2 < vr.right() + 2 - dw;  // the handle stands on the number: it moves to the free side (a minus sign may touch it)
    textAt(c, x, dv, right ? vr.right() - 5 - dw : vr.left() + 7, vr.centerY() + 4.2f, 12, pageC(0xffeef0f3), true);
    SkPath hnd;  // the web's Y-shaped fader handle
    hnd.moveTo(hx - 4.5f, vr.top() + 2); hnd.lineTo(hx + 4.5f, vr.top() + 2); hnd.lineTo(hx + 1, vr.top() + 7);
    hnd.lineTo(hx + 1, vr.bottom() - 2); hnd.lineTo(hx - 1, vr.bottom() - 2); hnd.lineTo(hx - 1, vr.top() + 7); hnd.close();
    c->drawPath(hnd, fillP(th.flat ? th.lab : pageC(0xfff4f5f7)));
    float zx = vr.left() + 4 + 0.82f * (vr.width() - 8);  // 0 dB mark
    if (std::fabs(zx - hx) > 4 && !right) c->drawLine(zx, vr.top() + 4, zx, vr.bottom() - 4, lineP(th.onTrack ? th.dis : pageC(0xff4a4e56)));
  }
  // pan box: a line where the sound sits, centred = middle
  {
    SkRect pr = panRect(i);
    hdrWell(c, th, pr);
    lit.screen(pr, markCorner(3));
    if (t.split) SplitPan::draw(c, x, pr, fS->sidesNow(t), fSplit.held(i));
    else {
    const double pan = fS->panNow(t);
    float mid = pr.centerX(), px = mid + float(std::clamp(pan, -1.0, 1.0)) * (pr.width() / 2 - 4);
    if (std::fabs(pan) > 0.01) c->drawRect(SkRect::MakeLTRB(std::min(mid, px), pr.top() + 5, std::max(mid, px), pr.bottom() - 5), fillP(th.flat ? th.dis : withAlpha(th.accent, 0.55f)));
    c->drawRect(SkRect::MakeXYWH(px - 0.75f, pr.top() + 3, 1.5f, pr.height() - 6), fillP(pageC(0xfff4f5f7)));
    if (fPanTrack == i) {  // its number, only while it is dragged, on the free side of the line
      const std::string s = panNumber(pan);
      textAt(c, x, s, px < mid ? pr.right() - 4 - textW(x, s, 9, true) : pr.left() + 4, pr.centerY() + 3.2f, 9, pageC(0xffb9bdc6), true);
    }
    }
  }
  // e R automation lanes
  if (th.flat) {  // signs without a box; what is on shows in its colour (hdrBare)
    for (int b = 3; b <= 6; ++b) {
      static constexpr int kPart[] = {HpEdit, HpRead, HpWrite, HpLanes};
      HdrState s = fS->hdrState(i, kPart[b - 3]);
      s.lanes = (int)std::count_if(t.lanes.begin(), t.lanes.end(), [](const song::Lane& L) { return L.take < 0; });
      drawHdrPart(c, x, kPart[b - 3], buttonRect(i, b), s, 0, false, &lit);
    }
  } else {
  hdrButton(lit, c, x, buttonRect(i, 3), "e", false, 0, 0);
  hdrButton(lit, c, x, buttonRect(i, 4), "R", t.read, kReadLit, 0xffffffff);
  {
    SkRect ar = buttonRect(i, 5);
    hdrButton(lit, c, x, ar, "", t.autoArm, kArmLit, 0xffffffff);
    SkPaint lp = lineP(pageC(0xffd9dce2), 1.3f);
    lp.setAntiAlias(true);
    SkPath z;
    z.moveTo(ar.left() + 3, ar.bottom() - 4); z.lineTo(ar.left() + 6.5f, ar.top() + 8); z.lineTo(ar.left() + 8.5f, ar.top() + 9.5f);
    z.lineTo(ar.right() - 3, ar.top() + 4);
    c->drawPath(z, lp);
  }
  {
    SkRect lr = buttonRect(i, 6);
    hdrButton(lit, c, x, lr, "", !t.lanes.empty(), kLaneLit, 0xffffffff);
    SkPaint lp = lineP(pageC(0xffd9dce2), 1.3f);
    lp.setAntiAlias(true);
    SkPath z;  // the web's node-curve picture, the lane count, a chevron
    z.moveTo(lr.left() + 4, lr.bottom() - 4); z.lineTo(lr.left() + 8, lr.top() + 5); z.lineTo(lr.left() + 11, lr.top() + 9); z.lineTo(lr.left() + 15, lr.top() + 4);
    c->drawPath(z, lp);
    for (SkPoint q : {SkPoint{lr.left() + 4, lr.bottom() - 4}, SkPoint{lr.left() + 8, lr.top() + 5}, SkPoint{lr.left() + 15, lr.top() + 4}}) c->drawCircle(q, 1.4f, fillP(pageC(0xffd9dce2)));
    int autos = 0;
    for (const song::Lane& L : t.lanes) autos += L.take < 0;
    if (autos) { std::string n = std::to_string(autos); textAt(c, x, n, lr.left() + 18, lr.centerY() + 4, 10.5f, pageC(0xffd9dce2), false, true); }
    drawArrow(c, {lr.right() - 5.75f, lr.centerY()}, 1, laneArrow(i), lp);
  }
  }
  drawHdrPart(c, x, HpMon, buttonRect(i, 7), fS->hdrState(i, HpMon), 0, false, &lit);
  // the meter's well (the MeterView child draws the levels)
  const SkRect box = levelBox(i);
  c->drawRRect(SkRRect::MakeRectXY(box, markCorner(2), markCorner(2)), fillP(th.flat ? th.well : pageC(0xff0b0c0e)));
  lit.screen(box, markCorner(2));
  if (th.flat) paintPeakNumber(c, x, i);
  if (const SkRect o = outRect(i); !o.isEmpty()) paintOut(c, x, i, o);
  if (!th.flat) c->drawLine(0, std::floor(y + h) - 0.5f, w, std::floor(y + h) - 0.5f, lineP(rowLine));
  if (!fS->fMarkTrack.empty() && t.id == fS->fMarkTrack) drawMark(c, row, MarkOn);
  }
  }
  paintVersions(c, x, i, lit);
  lit.dress(nullptr);
}

void ArrHeaders::paint(SkCanvas* c, const Ctx& x) {
  const SkRect all = area();
  c->clipRect(all);
  const Theme& th = x.th;
  song::Song* S = fS->fSong.get();
  if (!S) return;
  const SkRect area = c->getLocalClipBounds(), &clip = area;
  const float w = bounds().width();
  const SkColor rowLine = th.flat ? th.bg : pageC(0xff0f1012);  // between two rows
  if (mixHidden()) {  // the Mixer's Blind test: the headers would show each mix's volumes, pans, mutes and solos (mixer/blind.h)
    Lit(this, c, x).ready();  // no lamp of a mute or a solo stays lit on what stands beside it
    bool said = false;
    for (size_t i = 0; i < S->tracks.size(); ++i) {
      if (!fS->rowShown((int)i)) continue;
      const SkRect r = card((int)i);
      if (r.bottom() < clip.top() || r.top() > clip.bottom() || r.height() < 2) continue;
      const song::Track& t = S->tracks[i];
      SkAutoCanvasRestore keep(c, true);
      c->clipRRect(SkRRect::MakeRectXY(r, cardR(), cardR()), true);
      c->drawRect(r, fillP(rowGround(th, th.clipCol(t.color), t.group || t.bus)));
      if (!th.flat) c->drawRect(SkRect::MakeLTRB(r.left(), r.top(), r.left() + 3, r.bottom()), fillP(th.trackCol(t.color)));
      std::string nm = t.name;
      const float room = r.width() - 20;
      if (textW(x, nm, 13) > room) {
        while (!nm.empty() && textW(x, nm + "...", 13) > room) utf8::pop(nm);
        nm += "...";
      }
      if (r.height() >= 20) textAt(c, x, nm, r.left() + 11, r.top() + 18, 13, th.flat ? SK_ColorWHITE : pageC(0xfff1f2f5), false, true);
      if (!said && r.height() >= 38 && r.top() >= View::area().top()) {
        said = true;
        textAt(c, x, "Blind test: covered until you switch it off", r.left() + 11, r.top() + 33, 10, th.flat ? withAlpha(SK_ColorWHITE, 0.8f) : pageC(0xff8a8e9b));
      }
    }
    return;
  }
  // task LGT: the lit buttons of every row on screen are lamps: M, S, record, R, automation write, the lanes button and the lanes' switches
  Lit lit(this, c, x);
  for (size_t i = 0; i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (!fS->rowShown((int)i) || fS->fRowY[i] - fS->fV.y0 > View::area().bottom() || fS->fRowY[i + 1] - fS->fV.y0 < View::area().top()) continue;
    const int k = (int)i;
    if (t.mute) lit.lamp(buttonRect(k, 0), kMuteLit);
    if (t.solo) lit.lamp(buttonRect(k, 1), kSoloLit);
    if (fS->monitorHears && fS->monitorHears(k)) lit.lamp(buttonRect(k, 7), 0xfff0962f);
    if (!t.group && !t.bus && fS->armed(t.id)) lit.lamp(buttonRect(k, 2), kArmLit);
    for (size_t l = 0; l < fS->lanesShown(k); ++l) {
      const song::Lane& L = t.lanes[l];
      if (L.take < 0 && !L.off && !th.flat) lit.lamp(laneButton(k, (int)l, 0), kReadLit);
    }
    if (t.read && !hdrBare(th, HpRead, true)) lit.lamp(buttonRect(k, 4), kReadLit);  // the lamp follows the button's own state (it stayed lit with R off)
    if (t.autoArm) lit.lamp(buttonRect(k, 5), kArmLit);
    if (const Versions v = versionRects(k); !v.chip.empty()) lit.lamp(v.chip[v.one ? 0 : (size_t)t.version], kLaneLit);
    if (!t.lanes.empty() && !hdrBare(th, HpLanes, true)) lit.lamp(buttonRect(k, 6), kLaneLit);
    if (const HdrLayout* L = fS->hdrGrid(k)) {  // the extra buttons only a grid layout has (Ilja, 23 Dec 2026: phase was drawn on without its light)
      const HdrGrid g = HdrGrid::of(*L, SkRect::MakeXYWH(0, fS->fRowY[i] - fS->fV.y0, w, fS->rowHeight(k)), t.depth * 14.f);
      for (int part : {HpFreeze, HpByp, HpOut, HpSends, HpPhase, HpMono}) {
        if (!L->on[part]) continue;
        const SkRect r = g.rect(*L, part);
        if (r.isEmpty()) continue;
        const HdrState s = fS->hdrState(k, part);
        if (s.on && !s.na && !hdrBare(th, part, true)) lit.lamp(r, hdrOnColor(part));
      }
    }
  }
  if (fS->masterSelected()) lit.lamp(masterRect(2), kLaneLit);
  if (fS->fMixer && !fS->fMixer->hidden()) lit.lamp(masterRect(3), kLaneLit);
  if (fS->autoRec != ArrangeScreen::AutoRec::Off) lit.lamp(masterRect(8), kArmLit);
  if (fS->allLanesOn() && !hdrBare(th, HpLanes, true)) lit.lamp(masterRect(9), kLaneLit);
  lit.ready();
  for (size_t q = 0; q < S->tracks.size(); ++q) {
    const size_t i = (size_t)fS->drawRow((int)q);
    const song::Track& t = S->tracks[i];
    if (!fS->rowShown((int)i)) continue;
    const SkColor tc = th.clipCol(t.color);  // the track's colour as the theme shows it
    SkAutoCanvasRestore moved(c, true);
    c->translate(0, fS->shiftOf((int)i));
    const SkRect clip = area.makeOffset(0, -fS->shiftOf((int)i));
    float y = fS->fRowY[i] - fS->fV.y0, h = fS->rowHeight((int)i);
    if ((int)i == fS->heldRow) {  // the rows in the hand float over the others
      const SkRect held = SkRect::MakeLTRB(0, y, w, fS->fRowY[i + fS->heldRows] - fS->fV.y0);
      for (int k = 1; k <= 5; ++k) c->drawRect(held.makeOutset(0, k * 2.f).makeOffset(0, 2), fillP(0x22000000));
    }
    const float yEnd = fS->rowEndShown((int)i) - fS->fV.y0 - fS->shiftOf((int)i);
    if (y > clip.bottom() || yEnd < clip.top()) continue;
    const float ind = t.depth * 14.f;
    c->clipRRect(SkRRect::MakeRectXY(card((int)i).makeOffset(0, -fS->shiftOf((int)i)), cardR(), cardR()), true);
    if (glassCard && (fS->laneSlide || fS->heldRow >= 0 || fS->shiftOf((int)i) != 0)) window()->glassAgain(this, c, x, SkRect::MakeLTRB(0, y, w, yEnd));  // it slides over other rows: they do not show through it
    paintRow(c, x, (int)i, lit);
    // lanes: name, live value, on/off, ✕
    auto leaving = fS->lanesLeaving.find(t.id);  // just closed: they show until the rows below cover them
    const std::vector<song::Lane>& lanes = leaving != fS->lanesLeaving.end() ? leaving->second : t.lanes;
    if (fS->laneSlide && !lanes.empty()) c->clipRect(SkRect::MakeLTRB(0, y + h, w, std::max(y + h, yEnd)));
    for (size_t l = 0; l < lanes.size() && !fS->rowGone((int)i); ++l) {
      const song::Lane& L = lanes[l];
      float ly = laneTopV((int)i, (int)l), lh = fS->laneHeight((int)i, (int)l);
      if (th.flat && !glassCard) c->drawRect(SkRect::MakeXYWH(0, ly, ind, lh), fillP(th.bg));
      c->drawRect(SkRect::MakeLTRB(th.flat ? ind : 0, ly, w, ly + lh), fillP(glassCard ? SK_ColorTRANSPARENT : th.flat ? shaded(th.panel) : pageC(0xff15171a)));
      if (th.flat) c->drawRect(SkRect::MakeXYWH(ind, ly, 3, lh), fillP(t.mute ? th.dis : tc));  // the track's bar runs on
      else c->drawRect(SkRect::MakeXYWH(ind, ly, 18, lh), fillP(withAlpha(tc, 0.55f)));
      if (L.take < 0) c->drawRect(SkRect::MakeXYWH(ind + 15, ly, 3, lh), fillP(L.off ? th.dis : fS->timeline()->hand().colour(t.id, L.key)));  // the colour of its line
      lit.halo(SkRect::MakeLTRB(ind + 18, ly, w, ly + lh));
      c->save();
      const bool two = lh >= 30 && L.take < 0;
      const float line2 = laneLine2((int)i, (int)l), left = w - (l ? 50 : 72);  // where the buttons begin
      c->clipRect(SkRect::MakeLTRB(ind + 22, ly, two ? w - 4 : left, ly + lh));
      const float fs = std::clamp(lh * 0.62f, 8.f, 11.f), mid = ly + lh / 2 + fs * 0.36f;  // a low lane: its one line in the middle, smaller
      const std::string own = t.name + " \xC2\xB7 ";  // the lane is under its track: without the track's name
      if (L.take >= 0) {  // a take: a record dot and its name; a click plays all of it
        SkPaint ring = lineP(pageC(0xffff6b6b), 1.5f);
        ring.setAntiAlias(true);
        c->drawCircle(ind + 31, ly + lh / 2, std::min(5.f, lh / 2 - 2.5f), ring);
        c->drawCircle(ind + 31, ly + lh / 2, 1.8f, fillP(pageC(0xffff6b6b)));
        textAt(c, x, L.label, ind + 43, mid, fs, th.lab);
      } else {
        std::string nm = L.label.rfind(own, 0) == 0 ? L.label.substr(own.size()) : L.label;
        // with a trim fader on its second line the value stands at the end of the name's line
        const SkRect fader = trimRect((int)i, (int)l);
        std::string val;
        if (auto it = fS->liveValues.find(t.id + "|" + L.key); !fader.isEmpty() && it != fS->liveValues.end())
          if (const song::Knob k = song::findKnob(S->shown().get("tracks"), song::laneKnob(L.key.substr(2)))) val = k.text(it->second);
        const float vw = val.empty() ? 0 : textW(x, val, 10, true) + 8;
        if (!val.empty()) textAt(c, x, val, w - 6 - vw + 8, ly + std::min(15.f, line2 - 1.5f), 10, L.off ? th.dis : th.unit, true);
        const float room = (two ? w - 6 : left) - (ind + 24) - vw;
        if (textW(x, nm, fs) > room) {  // still too long: the hint line at the top has all of it
          while (!nm.empty() && textW(x, nm + "\xE2\x80\xA6", fs) > room) utf8::pop(nm);
          nm += "\xE2\x80\xA6";
        }
        textAt(c, x, nm, ind + 24, two ? ly + std::min(15.f, line2 - 1.5f) : mid, fs, L.off ? th.dis : th.lab);
      }
      if (two) c->clipRect(SkRect::MakeLTRB(ind + 22, ly, left, ly + lh));
      auto it = fS->liveValues.find(t.id + "|" + L.key);
      if (!trimRect((int)i, (int)l).isEmpty()) paintTrim(c, x, (int)i, (int)l);
      else if (it != fS->liveValues.end() && two) {
        const song::Knob k = L.param ? song::findKnob(S->shown().get("tracks"), song::laneKnob(L.key.substr(2))) : song::Knob();
        textAt(c, x, k ? k.text(it->second) : pct(it->second), ind + 24, ly + line2 + 11.5f, 10, th.unit, true);
      }
      c->restore();
      auto sign = [&](SkRect r, const char* s) { textAt(c, x, s, r.centerX() - textW(x, s, 13) / 2, r.centerY() + 4.6f, 13, th.lab, false, true); };  // the flat look: no boxes
      if (l == 0 && th.flat) sign(laneButton((int)i, 0, -1), "+");
      else if (l == 0) {  // adds a lane: a brown face of its own, not a button that is on, so no lamp
        const SkRect r = laneButton((int)i, 0, -1);
        flatFace(c, th, r, {.on = true, .lamp = LightEngine::power > 0, .onColor = 0xff6b5f33, .radius = 3});
        lit.edge(r, 3, true);
        textAt(c, x, "+", r.centerX() - textW(x, "+", 10.5f) / 2, r.centerY() + 3.8f, 10.5f, 0xffffe08a, false, true);
      }
      for (int b = 0; b < 2 && L.take < 0; ++b) {
        SkRect br = laneButton((int)i, (int)l, b);
        bool laneOn = b == 0 && !L.off;
        if (th.flat) {  // on = a green dot, off = an empty ring
          SkPaint ring = lineP(th.lab, 1.3f);
          ring.setAntiAlias(true);
          if (b == 1) sign(br, "\xC3\x97");
          else if (laneOn) c->drawCircle(br.centerX(), br.centerY(), 3.6f, fillP(th.ok));
          else c->drawCircle(br.centerX(), br.centerY(), 3.2f, ring);
          continue;
        }
        hdrButton(lit, c, x, br, b == 0 ? "" : "×", laneOn, kReadLit, 0xffffffff);
        if (b == 0) c->drawCircle(br.centerX(), br.centerY(), 3, fillP(laneOn ? pageC(0xffffffff) : pageC(0xffd9dce2)));
      }
      c->drawLine(0, std::floor(ly + lh) - 0.5f, w, std::floor(ly + lh) - 0.5f, lineP(rowLine));
    }
  }
  // task WLP2: the add-track row over the Master (the web's + Audio / + Instrument)
  {
    SkRect ar = masterRect(5);
    if (ar.top() < clip.bottom() && ar.bottom() > clip.top()) {
      // The ground is drawn here because the arrangement leaves out what a card covers (eachCard).
      auto ground = [&](int b, const SkRect& r) {
        SkPaint g = fillP(b == fAddHover ? th.strip : th.bg);
        g.setAntiAlias(true);
        c->drawRRect(SkRRect::MakeRectXY(r, ctlCorner(4), ctlCorner(4)), g);
      };
      // One "+ Add track" in a faint box of its own (Ilja, 26 Dec 2026: without one it floated too much). Near the pointer the
      // box stays where it is and only what is in it changes: a line grows from its middle and parts it into "+ Audio" and
      // "+ Instrument", the first plus never moves, the words fade into one another. The half under the pointer is lighter.
      {
        const float t = fAddOpen, one = std::clamp(1 - t / 0.45f, 0.f, 1.f), two = std::clamp((t - 0.3f) / 0.7f, 0.f, 1.f);
        const SkRect box = masterRect(10), a = masterRect(6), i = masterRect(7);
        const float cy = box.centerY(), slide = -6 * (1 - two), rad = ctlCorner(4);
        const SkRRect rr = SkRRect::MakeRectXY(box, rad, rad);
        SkPaint body = fillP(mix(th.strip, th.bg, 0.42f + 0.14f * t));
        body.setAntiAlias(true);
        c->drawRRect(rr, body);
        if (two > 0 && (fAddHover == 6 || fAddHover == 7)) {
          SkAutoCanvasRestore keep(c, true);
          c->clipRRect(rr, true);
          c->drawRect(fAddHover == 6 ? a : i, fillP(withAlpha(th.strip, two)));
        }
        SkPaint edge = lineP(withAlpha(th.line, 0.75f + 0.25f * t), 1);
        edge.setAntiAlias(true);
        c->drawRRect(SkRRect::MakeRectXY(box.makeInset(0.5f, 0.5f), rad, rad), edge);
        if (t > 0) {
          const float half = (box.height() / 2 - 1) * std::min(1.f, t * 1.4f);
          c->drawRect(SkRect::MakeLTRB(a.right() - 0.5f, cy - half, a.right() + 0.5f, cy + half), fillP(withAlpha(th.line, std::min(1.f, t * 1.4f))));
        }
        const SkFont f = x.text.inter(400, 11.5f);
        auto plus = [&](int b, float px, float k) {
          SkPaint pl = lineP(withAlpha(b == fAddHover ? th.ink : th.lab, k), 1.3f);
          pl.setAntiAlias(true);
          c->drawLine(px - 4, cy, px + 4, cy, pl);
          c->drawLine(px, cy - 4, px, cy + 4, pl);
        };
        auto word = [&](int b, const char* w, float px, float k) {
          if (k > 0) utf8::draw(c, w, px, cy + 4.1f, f, fillP(withAlpha(!b || b == fAddHover ? th.ink : mix(th.ink, th.lab, 0.55f), k)));
        };
        plus(6, a.left() + 11, 1);
        word(0, "Add track", a.left() + 20, one);
        word(6, "Audio", a.left() + 20, two);
        if (two > 0) plus(7, i.left() + 11 + slide, two);
        word(7, "Instrument", i.left() + 20 + slide, two);
      }
      // the page's Write and Lanes buttons, for every track at once: as a track's own signs, Write is a solid button while it is on
      for (int b = 8; b <= 9; ++b) {
        const SkRect r = masterRect(b);
        const bool on = b == 8 ? fS->autoRec != ArrangeScreen::AutoRec::Off : fS->allLanesOn();
        const bool face = on && !hdrBare(th, b == 8 ? HpWrite : HpLanes, true);
        if (face) hdrButton(lit, c, x, r, "", true, b == 8 ? kArmLit : kLaneLit, 0xffffffff);
        else ground(b, r);
        const SkColor ink = face ? signInk(th, true, 0xffd9dce2) : on ? th.accent : b == fAddHover ? th.ink : th.lab;
        SkPaint lp = lineP(ink, 1.4f);
        lp.setAntiAlias(true);
        SkPath z;
        const float l = r.centerX() - 7, t = r.centerY() - 5.5f;
        if (b == 8) {
          z.moveTo(l, t + 10); z.lineTo(l + 4, t + 6); z.lineTo(l + 7, t + 8); z.lineTo(l + 14, t + 1);
        } else {
          z.moveTo(l, t + 10); z.lineTo(l + 4, t + 4); z.lineTo(l + 8, t + 8); z.lineTo(l + 14, t + 1);
          for (SkPoint q : {SkPoint{l + 4, t + 4}, SkPoint{l + 8, t + 8}}) c->drawCircle(q, 1.5f, fillP(ink));
        }
        c->drawPath(z, lp);
      }
    }
  }
  for (size_t i = 0; i < S->tracks.size(); ++i) {  // the folded corner of a track with a note
    if (S->tracks[i].note.empty() || !fS->rowShown((int)i)) continue;
    const SkRect r = card((int)i);
    if (r.bottom() < clip.top() || r.top() > clip.bottom()) continue;
    SkAutoCanvasRestore keep(c, true);
    c->clipRRect(SkRRect::MakeRectXY(r, cardR(), cardR()), true);
    NoteMarks::draw(c, r);
  }
  // task WLP2: the Master row (the web's .mhdr): speaker column, MASTER and its level, the master gain box, FX / Mixer / Map
  {
    SkRect mr = masterRect(0);
    if (mr.top() < clip.bottom() && mr.bottom() > clip.top()) {
      SkAutoCanvasRestore card(c, true);
      c->clipRRect(SkRRect::MakeRectXY(mr, masterR(), masterR()), true);
      if (glassCard && (fS->laneSlide || fS->heldRow >= 0)) window()->glassAgain(this, c, x, mr);
      c->drawRect(mr, fillP(glassCard ? SK_ColorTRANSPARENT : th.flat ? shaded(th.panel) : pageC(0xff1a1c1f)));
      if (fS->masterSelected()) c->drawRect(mr, fillP(withAlpha(pageC(0xffffffff), 0.05f)));
      lit.halo(SkRect::MakeLTRB(18, mr.top(), w, mr.bottom()));
      if (!th.flat) c->drawRect(SkRect::MakeXYWH(0, mr.top(), 18, mr.height()), fillP(pageC(0xff2a2d32)));
      {  // the speaker / output picture
        const SkColor ink = th.flat ? th.lab : pageC(0xffc9ccd3);
        SkPaint sp = lineP(ink, 1.3f);
        sp.setAntiAlias(true);
        float cx = 9, cy = mr.top() + 14;
        c->drawCircle(cx, cy, 1.8f, fillP(ink));
        c->drawArc(SkRect::MakeLTRB(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f), 135, 90, false, sp);
        c->drawArc(SkRect::MakeLTRB(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f), -45, 90, false, sp);
        c->drawArc(SkRect::MakeLTRB(cx - 7.5f, cy - 7.5f, cx + 7.5f, cy + 7.5f), 135, 90, false, sp);
        c->drawArc(SkRect::MakeLTRB(cx - 7.5f, cy - 7.5f, cx + 7.5f, cy + 7.5f), -45, 90, false, sp);
      }
      {
        labelAt(c, x, "Master", 26, mr.top() + 16, 12, th.flat ? th.ink : pageC(0xffc9ccd3));
        float lv = fS->masterLv;
        char d[16];
        std::snprintf(d, sizeof d, lv > 1e-5f ? "%.1f" : "-inf", lv > 1e-5f ? 20 * std::log10(lv) : 0.f);
        textAt(c, x, d, w - 22 - textW(x, d, 10.5f, true), mr.top() + 16, 10.5f, th.flat ? th.lab : pageC(0xff9a9ea7), true);
      }
      {  // the master gain box (drag sideways; -60 dB = off .. +6 dB)
        SkRect gr = masterRect(1);
        hdrWell(c, th, gr);
        lit.screen(gr, markCorner(3));
        const double db = fS->fSong->masterDb;
        const float pos = float(std::clamp((db + 60) / 66, 0.0, 1.0));
        c->drawRect(SkRect::MakeLTRB(gr.left() + 2, gr.top() + 2, gr.left() + 2 + pos * (gr.width() - 4), gr.bottom() - 2), fillP(th.flat ? th.accentFill : withAlpha(pageC(0xff4c7fe0), 0.75f)));
        char d[16];
        std::snprintf(d, sizeof d, db <= -60 ? "-inf" : "%.1f", db);
        textAt(c, x, std::string(d) + " dB", gr.left() + 6, gr.centerY() + 4, 11, pageC(0xffeef0f3), true);
        float hx = gr.left() + 2 + pos * (gr.width() - 4);
        c->drawRect(SkRect::MakeXYWH(hx - 1, gr.top() + 1, 2, gr.height() - 2), fillP(pageC(0xfff4f5f7)));
      }
      hdrButton(lit, c, x, masterRect(2), "FX", fS->masterSelected(), kLaneLit, 0xffffffff);
      hdrButton(lit, c, x, masterRect(3), "Mixer", fS->fMixer && !fS->fMixer->hidden(), kLaneLit, 0xffffffff);
      {
        SkRect mb = masterRect(4);
        hdrButton(lit, c, x, mb, "", false, 0, 0);
        textAt(c, x, "Map", mb.left() + 12, mb.centerY() + 3.8f, 10.5f, th.flat ? th.ink : pageC(0xffd9dce2), false, true);
        SkPaint cp = lineP(signInk(th, false, 0xffd9dce2), 1.2f);
        cp.setAntiAlias(true);
        SkPath ch;
        ch.moveTo(mb.right() - 15, mb.centerY() - 1.5f); ch.lineTo(mb.right() - 12, mb.centerY() + 1.5f); ch.lineTo(mb.right() - 9, mb.centerY() - 1.5f);
        c->drawPath(ch, cp);
      }
      c->drawLine(0, std::floor(mr.bottom()) - 0.5f, w, std::floor(mr.bottom()) - 0.5f, lineP(rowLine));
    }
  }
  // the group frames: a rounded line in the group's colour around the group's row and every row inside it. In the flat look the
  // rows in full colour show a group by their indent alone
  for (size_t i = 0; !th.flat && i < S->tracks.size(); ++i) {
    const song::Track& t = S->tracks[i];
    if (!t.group || t.hidden) continue;
    size_t e = i + 1;
    while (e < S->tracks.size() && S->tracks[e].depth > t.depth) ++e;
    const bool held = fS->isHeld((int)i);
    float y0 = fS->fRowY[i] - fS->fV.y0 + fS->shiftOf((int)i);
    float y1 = fS->laneSlide ? fS->rowEndShown((int)e - 1) - fS->fV.y0 : fS->fRowY[e] - fS->fV.y0 + (held ? fS->shiftOf((int)i) : fS->isHeld((int)e - 1) ? 0 : fS->shiftOf((int)e - 1));
    if (y0 > clip.bottom() || y1 < clip.top()) continue;
    SkPaint fp = lineP(withAlpha(t.color, 0.95f), 1.5f);
    fp.setAntiAlias(true);
    const float l = t.depth * 14.f + 0.75f;
    c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeLTRB(l, y0 + 0.75f, w - 1.5f, y1 - 0.75f), 8, 8), fp);
  }
  if (th.flat) paintSelection(c, clip);
  if (const float sh = fS->picShade(); sh > 0) {  // notes open in a clip: the other tracks a little darker, as beside the clip
    SkPaint p = fillP(withAlpha(SK_ColorBLACK, (th.light ? 0.12f : 0.26f) * sh));
    p.setAntiAlias(true);
    for (size_t i = 0; i < S->tracks.size(); ++i)
      if (const SkRect r = card((int)i); fS->rowShown((int)i) && !fS->picRow((int)i) && SkRect::Intersects(r, clip)) c->drawRRect(SkRRect::MakeRectXY(r, cardR(), cardR()), p);
    c->drawRRect(SkRRect::MakeRectXY(masterRect(0), masterR(), masterR()), p);
  }
  if (const SkRect slot = fS->autoSlot(); !slot.isEmpty()) {  // the Automation editor on a lane: its controls go on under the lane's header, the other tracks are darker
    const float ly = laneTopV(fS->fAutoT, fS->fAutoL), lb = ly + fS->laneHeight(fS->fAutoT, fS->fAutoL);
    const SkPaint body = fillP(winBody(th.panel2)), line = fillP(winEdge(th.line));
    c->drawRect(SkRect::MakeLTRB(0, slot.top(), w, ly), body);
    c->drawRect(SkRect::MakeLTRB(0, lb, w, slot.bottom()), body);
    c->drawRect(SkRect::MakeXYWH(0, slot.top(), w, 1), line);
    c->drawRect(SkRect::MakeXYWH(0, slot.bottom() - 1, w, 1), line);
    if (fS->autoEd && fS->autoEd->alpha >= 1)  // what each of its rows is about
      for (const auto& [y, n] : fS->autoEd->names()) textAt(c, x, n, w - 12 - textW(x, n, 11.5f), slot.top() + y + 4, 11.5f, th.lab);
    SkPaint p = fillP(withAlpha(SK_ColorBLACK, (th.light ? 0.12f : 0.26f) * fS->autoShade()));
    p.setAntiAlias(true);
    for (size_t i = 0; i < S->tracks.size(); ++i)
      if (const SkRect r = card((int)i); (int)i != fS->fAutoT && fS->rowShown((int)i) && SkRect::Intersects(r, clip)) c->drawRRect(SkRRect::MakeRectXY(r, cardR(), cardR()), p);
    c->drawRRect(SkRRect::MakeRectXY(masterRect(0), masterR(), masterR()), p);
  }
  paintPeak(c, x);
  if (fEdgeHover) c->drawRect(SkRect::MakeXYWH(0, fEdgeY - 1, w, 2), fillP(th.accent));  // an edge to drag
  if (fS->heldRow >= 0 && fS->heldRow + fS->heldRows < (int)fS->fRowY.size()) {
    const float off = fS->shiftOf(fS->heldRow) - fS->fV.y0;
    c->drawRect(SkRect::MakeLTRB(0.5f, fS->fRowY[fS->heldRow] + off + 0.5f, w - 0.5f, fS->fRowY[fS->heldRow + fS->heldRows] + off - 0.5f), lineP(0x55ffffff));
  }
}

void ArrHeaders::addHover(int button, bool open) {
  if (button != fAddHover) { fAddHover = button; invalidate(masterRect(5)); }
  if (fAddGlide.aim(open ? 1.f : 0.f, open ? 0.24 : 0.3)) animate();
}

// "+ Add track" opens or closes (at once with Fewer animations)
bool ArrHeaders::addStep(double t) {
  const bool runs = fAddGlide.step(t);
  if (const float v = fAddGlide.at(t); v != fAddOpen) { fAddOpen = v; invalidate(masterRect(5)); }
  return runs;
}

bool ArrHeaders::pointer(const PointerEvent& e, SkPoint p) {
  song::Song* S = fS->fSong.get();
  if (!S) return e.kind == PointerEvent::Down;
  if (mixHidden()) return e.kind == PointerEvent::Down;  // covered during the Mixer's Blind test
  if (e.kind != PointerEvent::Down && trimPointer(e, p)) return true;
  if (e.kind == PointerEvent::Move && window() && window()->captured() != this) {  // the edges light up
    int ti = -1, l = -1;
    const int g = edgeAt(p, &ti, &l);
    const float y = !g ? 0 : (l < 0 ? fS->fRowY[ti] + (g > 0 ? fS->rowHeight(ti) : 0) : fS->laneTop(ti, l) + (g > 0 ? fS->laneHeight(ti, l) : 0)) - fS->fV.y0;
    if (g != fEdgeHover || y != fEdgeY) { fEdgeHover = g; fEdgeY = y; invalidate(); }
    hoverLevel(g ? -1 : levelAt(p));
    int lane = -1;
    const int row = masterRect(0).contains(p.x(), p.y()) ? -1 : fS->trackAtY(p.y() + fS->fV.y0, &lane);
    hoverRow(lane < 0 ? row : -1);
    int over = 0;
    for (int b = 6; b <= 9; ++b) if (masterRect(b).contains(p.x(), p.y())) over = b;
    addHover(over, addZone().contains(p.x(), p.y()));  // it opens a little before the pointer is on it
    const int n = noteAt(p);
    fS->noteMarks->move(this, true, n >= 0 ? S->tracks[n].id : "", n >= 0 ? card(n) : SkRect::MakeEmpty(), p);
    return false;
  }
  if (e.kind == PointerEvent::Up && fNotePress) { fNotePress = false; fS->noteMarks->release(this, p); return true; }
  if (fSizeSide && e.kind == PointerEvent::Move) { sizeDrag(p); fEdgeHover = 0; return true; }
  if (fSizeSide && e.kind == PointerEvent::Up) { fSizeSide = 0; return true; }
  if (e.kind == PointerEvent::Down) {
    fS->focus();
    fS->fTimeline->stopGlide();
    fMoved = false;
    fDragTrack = -1;
    int lane = -1;
    if (e.button == 0 && (fMasterEdge = fS->masterEdge(p.y()))) { fS->masterDrag(0, fMasterEdge, p.y()); return true; }
    if (masterRect(5).contains(p.x(), p.y())) {  // task WLP2: + Audio / + Instrument
      if (masterRect(8).makeOutset(1, 1).contains(p.x(), p.y())) {
        fS->setAutoRec(fS->autoRec == ArrangeScreen::AutoRec::Off ? fS->autoMode : ArrangeScreen::AutoRec::Off);
        fS->frameStateChanged();
        invalidate();
        return true;
      }
      if (masterRect(9).makeOutset(1, 1).contains(p.x(), p.y())) { fS->allLanes(e.button == 1); return true; }
      if (fS->onCommand && e.button == 0) {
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
      if (masterRect(2).makeOutset(1, 1).contains(p.x(), p.y())) {  // the Master's effects in the devices dock, and back
        fS->selectMaster(!fS->masterSelected());
        if (fS->masterSelected() && fS->onEditTrack) fS->onEditTrack(-1);
        invalidate();
        return true;
      }
      if (masterRect(3).makeOutset(1, 1).contains(p.x(), p.y())) {
        if (fS->fMixer && fS->fMixer->hidden()) fS->toggleMixer();
        invalidate();
        return true;
      }
      if (masterRect(4).makeOutset(1, 1).contains(p.x(), p.y())) {
        const SkRect r = masterRect(4);
        fS->masterMenu({wr.left() + r.left(), wr.top() + r.bottom() + 2});
        return true;
      }
      if (e.button == 0) fS->selectMaster();
      if (e.clicks >= 2) fS->showInMixer(-1);
      return true;
    }
    if (const int n = e.button == 0 ? levelAt(p) : -1; n >= 0 && n < (int)fMeters.size() && fMeters[(size_t)n]->over()) {  // the red mark: away with it
      clearOver(e.mods & kAlt ? -1 : n);
      return true;
    }
    if (const int n = e.button == 0 && !e.mods ? noteAt(p) : -1; n >= 0) {  // the note's corner: a click opens it
      fS->noteMarks->press(this, true, S->tracks[n].id, card(n), p);
      fNotePress = true;
      return true;
    }
    if (e.button == 0 && sizeDown(p)) { fP0 = p; return true; }
    int ti = fS->trackAtY(p.y() + fS->fV.y0, &lane);
    SkRect wr = winRect();
    SkPoint at{wr.left() + p.x(), wr.top() + p.y()};
    if (ti < 0 || ti >= (int)S->tracks.size()) { if (e.button == 1) fS->emptyMenu(at); return true; }
    if (lane >= 0) {
      if (trimPointer(e, p)) return true;
      if (lane == 0 && laneButton(ti, 0, -1).makeOutset(1, 2).contains(p.x(), p.y())) {
        const SkRect r = laneButton(ti, 0, -1);
        if (e.button == 1) fS->laneMenu(ti, 0, at);
        else openLaneList(fS, ti, {wr.left() + r.right(), wr.top() + r.bottom() + 3});
        return true;
      }
      if (const int k = S->tracks[ti].lanes[lane].take; k >= 0) {
        if (e.button == 1) fS->takeLaneMenu(ti, k, fS->fCursor, at);
        else fS->useTake(ti, k, fS->fCursor, -1e9, 1e9);
        return true;
      }
      if (laneButton(ti, lane, 0).makeOutset(2, 2).contains(p.x(), p.y())) {
        const song::Lane& L = S->tracks[ti].lanes[lane];
        if (S->setLaneOff(ti, L.key, !L.off)) { fS->edited(false); fS->autoChanged(); }
      } else if (laneButton(ti, lane, 1).makeOutset(2, 2).contains(p.x(), p.y()) || e.button == 1) {
        if (e.button == 1) fS->laneMenu(ti, lane, at);
        else fS->laneRemoveAsk(ti, lane, at);
      }
      return true;
    }
    if (const int v = versionAt(ti, p); v >= 0) {
      const Versions r = versionRects(ti);
      if (e.button == 1 || r.one) {
        std::vector<MenuItem> items;
        fS->versionsMenu(ti, items);
        const SkRect& q = r.chip[(size_t)v];
        openMenu(*window(), std::move(items), e.button == 1 ? at : SkPoint{wr.left() + q.left(), wr.top() + q.bottom() + 2});
      } else if (e.button == 0) fS->useVersion(ti, v);
      return true;
    }
    if (e.button == 1) {
      const song::Track& T = S->tracks[ti];
      const int hb = buttonAt(ti, p);
      auto on = [&](int b) { return hb == b; };
      if (on(5) || on(6)) fS->lanesMenu(ti, at);
      else if (fS->onArmMenu && !T.group && !T.bus && on(2)) fS->onArmMenu(ti, at);
      else if (fS->onMonitorMenu && on(7)) fS->onMonitorMenu(ti, at);
      else if (!T.bus && panRect(ti).contains(p.x(), p.y())) { if (!fS->trackSel.count(T.id)) fS->selectTrack(ti); invalidate(); fS->panMenu(ti, at); }
      else if (e.clicks >= 2) fS->showInMixer(ti);
      else { if (!fS->trackSel.count(T.id)) fS->selectTrack(ti); invalidate(); fS->trackMenu(ti, at); }
      return true;
    }
    const int hb = buttonAt(ti, p);
    const std::vector<int> several = fS->severalTracks(ti);
    if (hb >= 0 && hb <= 2) {  // Mute, Solo and record: on one of several selected tracks all of them (Shift, and Cmd on Mute: only this one)
      using Flag = ArrangeScreen::Flag;
      const std::vector<int> ts = several.empty() || (e.mods & (hb == 0 ? kPrimary | kShift : kShift)) ? std::vector<int>{ti} : several;
      const Flag what = hb == 0 ? Flag::Mute : hb == 1 ? Flag::Solo : Flag::Arm;
      if (what == Flag::Arm && (S->tracks[ti].group || S->tracks[ti].bus)) return true;
      if (what == Flag::Arm && ts.size() == 1) fS->selectTrack(ti);
      fSwipeTrack = ti;  // held and moved on, the other tracks follow (many_tracks.cpp)
      fSwipeBtn = hb;
      fP0 = fSwipeP = p;
      if (what == Flag::Solo && (e.mods & kAlt)) { if (fS->soloOnly(ts, true)) fS->swipeStart(what, ts, true); }
      else fS->pressFlag(what, ts, e.mods & kPrimary, true);
      return true;
    }
    if (const SkRect o = outRect(ti); !o.isEmpty() && o.contains(p.x(), p.y())) {  // where it goes
      if (fS->onHdrPart && !fS->hdrState(ti, HpOut).na) fS->onHdrPart(ti, HpOut, {wr.left() + o.left(), wr.top() + o.bottom() + 2});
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
    {  // task WLP2: record arm, e (devices), R (read automation), automation (volume lane), lanes
      const song::Track& T = S->tracks[ti];
      const bool grp = T.group || T.bus;
      if (fS->onMonitor && hb == 7) { fS->onMonitor(ti); invalidate(); return true; }
      if (hb == 3) {
        fS->selectTrack(ti);
        if (fS->onEditTrack) fS->onEditTrack(ti);
        invalidate();
        return true;
      }
      if (hb == 4) {
        const bool on = !T.read;  // the track's lanes and envelopes play, or are kept and not played
        S->setTrackFlag(ti, "read", on);
        fS->edited(true);
        fS->autoChanged();
        if (window()) window()->notify(on ? "Automation on this track plays again (Read on)." : "Automation on this track is ignored (Read off).");
        invalidate();
        return true;
      }
      if (hb == 5) {  // the pencil: write this track's moves
        S->setTrackFlag(ti, "autoArm", !T.autoArm);
        fS->edited(false);
        return true;
      }
      if (hb == 6) {  // the lanes button: open / close the lanes
        if (S->toggleLanes(ti)) fS->edited(false);
        return true;
      }
      if (!grp && volRect(ti).contains(p.x(), p.y())) {  // the volume box: drag sideways (or up), double click = 0 dB
        fVolTrack = ti;
        fVolMoved = false;
        fVolTwice = e.clicks >= 2;
        fP0 = p;
        fVolV0 = e.clicks >= 2 ? 1.0 : T.vol;
        fS->withStart((e.mods & kPrimary) ? -1 : ti, "vol", T.vol);  // several selected: all of them (Cmd: only this one)
        fS->touchParam(ti, "vol", fVolV0, 0);
        if (e.clicks >= 2) fS->withMove(fVolV0);
        return true;
      }
    }
    if (S->tracks[ti].group && foldRect(ti).makeOutset(3, 3).contains(p.x(), p.y())) {
      fold(ti, !S->tracks[ti].fold);
      return true;
    }
    if (!S->tracks[ti].bus && panRect(ti).contains(p.x(), p.y())) {  // the pan arc: drag up/right = right (a knob: Touch/Latch record it)
      if (S->tracks[ti].split) { fSplit.down(fS, ti, panRect(ti), p, e); invalidate(); return true; }
      fPanTrack = ti;
      fP0 = p;
      fPanV0 = e.clicks >= 2 ? 0.5 : (S->tracks[ti].pan + 1) / 2;
      fS->withStart((e.mods & kPrimary) ? -1 : ti, "pan", (S->tracks[ti].pan + 1) / 2, e.clicks >= 2);
      fS->touchParam(ti, "pan", fPanV0, 0);
      if (e.clicks >= 2) fS->withMove(fPanV0);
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
    if (e.clicks >= 2) {  // its devices; with Alt its name
      if (e.mods & kAlt) { if (fS->runCmd) fS->runCmd("track.rename"); }
      else if (fS->onEditTrack) fS->onEditTrack(ti);
      return true;
    }
    fDragTrack = ti;
    fStripPress = e.button == 0 && e.clicks == 1 && !e.mods && stripRect(ti).contains(p.x(), p.y());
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
    if (fS->fMixer) fS->fMixer->live("@master", "gain", song::masterGainAt(db));
    invalidate();
    return true;
  }
  if (fVolTrack >= 0 && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    if (std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) >= 3) fVolMoved = true;
    const float span = std::max(60.f, volRect(fVolTrack).width() - 8);  // a short slider on a thin track stays easy to set
    double v = fVolV0 + ((p.x() - fP0.x()) - (p.y() - fP0.y())) / span * ((e.mods & kShift) ? 0.2 : 1.0);
    fS->withMove(std::clamp(v, 0.0, 2.0));
    fS->touchParam(fVolTrack, "vol", v, e.kind == PointerEvent::Up ? 2 : 1);
    invalidate();
    if (e.kind == PointerEvent::Up) {
      const int t = fVolTrack;
      fVolTrack = -1;
      fS->withEnd();
      if (!fVolMoved && !fVolTwice) typeVolume(t);  // a click on the number: type it
    }
    return true;
  }
  if (fSplit.held()) { fSplit.drag(e, p); invalidate(); return true; }
  if (fPanTrack >= 0 && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    double v = fPanV0 + ((p.x() - fP0.x()) - (p.y() - fP0.y())) / 120.0;
    fS->withMove(std::clamp(v, 0.0, 1.0));
    fS->touchParam(fPanTrack, "pan", v, e.kind == PointerEvent::Up ? 2 : 1);
    invalidate();
    if (e.kind == PointerEvent::Up) { fPanTrack = -1; fS->withEnd(); }
    return true;
  }
  if (fSwipeTrack >= 0 && (e.kind == PointerEvent::Move || e.kind == PointerEvent::Up)) {
    swipeAt(p);
    if (e.kind == PointerEvent::Up) { fSwipeTrack = -1; fS->swipeEnd(); }
    return true;
  }
  if (e.kind == PointerEvent::Move && fDragTrack >= 0 && window() && window()->captured() == this) {
    if (!fMoved && std::hypot(p.x() - fP0.x(), p.y() - fP0.y()) < 6) return true;
    if (!fMoved) dragStart(p);
    dragTo(p);
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    const int strip = fStripPress && !fMoved ? fDragTrack : -1;
    fStripPress = false;
    if (dragging()) dragEnd(true);
    fDragTrack = -1;
    if (strip >= 0 && strip < (int)S->tracks.size()) {  // a click on the number strip: the track's colour
      const SkRect w = winRect(), r = stripRect(strip);
      fS->trackColor(strip, {w.left() + r.right() + 4, w.top() + std::max(r.top(), View::area().top())});
    }
    invalidate();
    return true;
  }
  return false;
}

// ============================================================================================ ruler: locate + loop drawing

bool ArrRuler::pointer(const PointerEvent& e, SkPoint p) {
  // the web app's ruler (tasks LPD, LGL, MPH): over the playhead you grab it; a loop edge (8 points) moves that edge;
  // the loop band (top half) is a button (click = looping on / off) and moves the loop when dragged; anywhere else a
  // sideways drag draws a new loop (after 2 points, the snap step at least), up or down zooms around that spot, a click
  // locates and a double-click plays from there. Right-click: on the playhead its menu (quick actions, how the view follows,
  // its look), on the band loop off
  // (again: the loop is removed), elsewhere the Snap menu. Shift or Alt = no snap.
  song::Song* S = fS->fSong.get();
  if (fScrubs) {
    if (e.kind == PointerEvent::Move) fS->scrubTo(std::max(0.0, fS->fV.x0 + p.x() / fS->fV.ppb));
    if (e.kind == PointerEvent::Up) { fScrubs = false; fS->scrubEnd(); }
    return true;
  }
  if (S && e.kind == PointerEvent::Down && e.button == 0 && fS->tool == ArrangeScreen::Tool::Listen) {
    fScrubs = true;
    fS->scrubStart(std::max(0.0, fS->fV.x0 + p.x() / fS->fV.ppb));
    return true;
  }
  if (phPointer(e, p)) { if (fHand.d == LoopHand::D::None) glowAt(0); fKept.hover(this, fS, -1); return true; }  // the quick actions beside the marker, the pointer to a playhead out of sight
  if (S && !fPhDrag && fHand.d == LoopHand::D::None && !fZoom && std::fabs(p.x() - float((fS->fBeat - fS->fV.x0) * fS->fV.ppb)) >= 6 && e.kind == PointerEvent::Down && p.x() < float(-fS->fV.x0 * fS->fV.ppb)) return true;  // before bar 1 there is no song to locate to
  ArrView& v = fS->fV;
  const double b = v.x0 + p.x() / v.ppb;
  const bool free = e.mods & (kShift | kAlt);
  const float phx = float((fS->fBeat - v.x0) * v.ppb);
  double la = 0, lb = 0;
  const bool parts = fS->liveSpan(la, lb);  // Live: the band is the part that plays; it is chosen, not dragged
  const LoopSpan L = parts ? LoopSpan{} : loopSpan(fS, v.x0, v.ppb);  // an open clip's own loop, else the song's
  auto loopAt = [&](const LoopSpan& s) { const int end = LoopHand::edgeAt(s, p.x()); return end ? end : p.y() < kRowA + 2 && LoopHand::inBand(s, p.x()) ? 3 : 0; };
  if (e.kind == PointerEvent::Move && fHand.d == LoopHand::D::None && !fZoom && !fPhDrag) {  // hover: the loop's ends light up
    glowAt(std::fabs(p.x() - phx) < 6 ? 0 : loopAt(L));
    fKept.hover(this, fS, std::fabs(p.x() - phx) < 6 ? -1 : keptAt(fS, p));
    return false;
  }
  if (e.kind == PointerEvent::Leave) { glowAt(fHand.hot()); fKept.hover(this, fS, -1); return false; }
  if (e.kind == PointerEvent::Down) {
    if (!S) return true;
    const bool onPh = std::fabs(p.x() - phx) < 6;
    const int kept = onPh ? -1 : keptAt(fS, p);
    fKept.hover(this, fS, -1);  // no name over it while it is in the hand
    if (e.button == 1) {
      if (onPh) { fS->playheadMenu({winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
      if (p.y() >= kRowB) { fS->sectionMenu(S->sectionAt(b), b, {winRect().left() + p.x(), winRect().top() + p.y()}); return true; }  // next to the sections
      if (kept >= 0 && !keptIsLoop(fS, kept)) { fS->keptMenu(S->loops[(size_t)kept].id, {winRect().left() + p.x(), winRect().top() + p.y()}); return true; }
      if (p.y() < kRowA + 2 && LoopHand::inBand(L, p.x())) { LoopHand::off(fS); return true; }  // the band: off, then removed
      if (p.y() >= kRowA && b >= S->skipA && b < S->skipB) {  // task RST-A: the skipped part's own menu
        openMenu(*window(), fS->skipItems(), {winRect().left() + p.x(), winRect().top() + p.y()});
        return true;
      }
      fS->snapMenu({winRect().left() + p.x(), winRect().top() + p.y()});  // at the pointer
      return true;
    }
    if (e.button != 0) return true;
    const bool names = !onPh && (e.mods & kPrimary) && loopAt(L) == 3;  // Cmd / Ctrl + click on the loop: it is kept by name
    if (e.clicks >= 2 && !names) {  // play from there (the first click has just put the playhead under the pointer) (on the grid when it is close, else 1/16)
      const double gb = fS->snapBeat(b, free);
      fS->play(std::max(0.0, free || std::fabs(gb - b) * v.ppb < 5 ? gb : std::round(b * 16) / 16));
      fHand.d = LoopHand::D::None;
      return true;
    }
    if (onPh) { fPhDrag = true; fS->grabPlayhead(b, free); return true; }
    fY0 = p.y(); fPpb0 = v.ppb; fZoom = false;
    fHand.down(L, p.x(), b, p.y() < kRowA + 2, true);
    fKept.down(fS, p, names);
    glowAt(fHand.hot());
    return true;
  }
  if (fPhDrag) {
    if (e.kind == PointerEvent::Move) fS->dragPlayhead(b, free);
    if (e.kind == PointerEvent::Up) { fPhDrag = false; fS->dropPlayhead(); }
    return true;
  }
  if ((fHand.d == LoopHand::D::None && !fZoom) || !S) return false;
  if (e.kind == PointerEvent::Move) {
    const float dx = p.x() - fHand.x0, dy = p.y() - fY0;
    if (fHand.d == LoopHand::D::Pending) {
      if (parts && std::fabs(dx) > 2 && std::fabs(dx) > std::fabs(dy)) return true;  // no new loop in Live
      if (std::fabs(dx) > 2 && std::fabs(dx) > std::fabs(dy)) fHand.newLoop(fS);
      else if (std::fabs(dy) > 5) { fHand.d = LoopHand::D::None; fZoom = true; }
      else return true;
    }
    if (fZoom) {  // up = out, down = in, around the spot pressed
      const bool before = v.x0 < 0;
      ScrollEvent keys;
      keys.mods = e.mods;
      fS->zoomView(fPpb0 * std::exp(dy * 0.012) / v.ppb, fHand.x0 + dx, 0, fS->zoomTall(fS->zoomBy(keys)));
      if (before) fS->roam();
      v.x0 = fHand.beat0 - fHand.x0 / v.ppb - dx / v.ppb;
      fS->viewChanged();
      return true;
    }
    fHand.drag(fS, p.x(), v.ppb, b, [&](double at) { return fS->snapBeat(at, free); }, std::max(fS->snapStep(), 1 / 16.0));
    glowAt(fHand.hot());
    return true;
  }
  if (e.kind == PointerEvent::Up) {
    if (fZoom) { fZoom = false; return true; }
    if (fKept.up(fS, fHand.moved || fHand.d == LoopHand::D::NewLoop)) { fHand.d = LoopHand::D::None; glowAt(0); return true; }
    if (fHand.up(fS) == LoopHand::D::Pending) fS->locate(fS->snapBeat(fHand.beat0, free));  // a click locates
    glowAt(hovered() && !parts ? loopAt(loopSpan(fS, v.x0, v.ppb)) : 0);
    return true;
  }
  return false;
}

}  // namespace fn::ui

// ============================================================================================ automation recording
namespace fn::ui {

void ArrangeScreen::setAutoRec(AutoRec m) {
  if (fRec.active) recEnd(fBeat);
  autoRec = m;
  if (m != AutoRec::Off) autoMode = m;
  if (fRecBtn) fRecBtn->setOn(m != AutoRec::Off);
  frameStateChanged();
}

void ArrangeScreen::touchParam(int ti, const std::string& k, double v, int phase) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return;
  const bool vol = k == "vol";
  v = std::clamp(v, 0.0, vol ? 2.0 : 1.0);
  if (clipWrite(ti, k, v, phase)) return;
  const std::string id = "t:" + fSong->tracks[ti].id + ":" + k;
  const double n = vol ? song::gainPos(v) : v;  // a lane draws the fader's travel, the song keeps the gain
  const Touched t = touchKnob(id, n, phase);
  if (t == Touched::Written) return;
  fMixer->alongBegin(ti);  // a sound in the Stage's room goes along
  fSong->setTrackValue(ti, k.c_str(), vol ? v : v * 2 - 1, true);
  fMixer->along(ti, vol ? v : -9, vol ? -9 : fSong->tracks[ti].panMid(), 1);
  if (t == Touched::Free) sendKnob(song::findKnob(fSong->shown().get("tracks"), id), n);
  fHeaders->invalidate();
  if (onNumbers) onNumbers();  // the track strip beside the devices
  if (vol && masterTop() - fV.y0 < fTimeline->area().height()) fTimeline->invalidate(SkRect::MakeXYWH(fTimeline->area().left(), masterTop() - fV.y0 + kAddH, fTimeline->area().width(), fV.masterH - kAddH));  // the Master lane follows the fader
  if (phase == 2) { fMixer->alongEnd(ti); fSong->endGesture(); refreshButtons(); pushAuto(); if (onMix) onMix(); }
}

namespace {
// the hand on a Web's knot (song/web.h): a number that jumps, and is 0 wherever nothing is written
bool isHand(const std::string& pid) { return pid.size() > 3 && pid.compare(0, 2, "m:") == 0 && pid.compare(pid.size() - 3, 3, ":gk") == 0; }
}  // namespace

bool ArrangeScreen::pullKnobs(const std::vector<std::string>& pids) {
  fPull = {pids.begin(), pids.end()};
  if (!fSong || pids.empty() || !playing()) return false;
  const song::Knob k = song::findKnob(fSong->shown().get("tracks"), pids[0]);
  return k && writesAuto(k.ti);
}

ArrangeScreen::Touched ArrangeScreen::touchKnob(const std::string& id, double v, int phase) {
  if (!fSong) return Touched::Free;
  if (touchPartKnob(id, v, phase)) return Touched::Written;
  const song::Knob k = song::findKnob(fSong->shown().get("tracks"), id);
  if (!k) return Touched::Free;
  v = std::clamp(v, 0.0, 1.0);
  macroTouched(k, v, phase);
  noteKnob(id);
  if (fPartPlay.on() && playing()) liveLog.turned(id, v, phase);
  const std::string lane = "p:" + id;
  const int ti = k.ti;
  if (phase == 0) fHeldKnob = id;
  const bool mine = recTo(id), along = fPull.count(id) > 0;
  const bool start = phase == 0 || phase == 3 || (phase == 1 && (along ? !mine : fHeldKnob == id && !fRec.active) && (autoMode != AutoRec::Write || std::fabs(v - fRecStill) > 1e-4));  // 1: held on over the loop's end
  if (phase == 2) { fHeldKnob.clear(); fPull.erase(id); }
  if (phase == 2 && fMixHeld == id) { fMixHeld.clear(); fMixPush = true; wake(); }  // the caller writes the value first
  if (start && playing() && writesAuto(ti)) {
    if (fRec.active && fRec.id != id) {
      if (fPull.count(id) && fPull.count(fRec.id)) { fRecAlong.push_back(std::move(fRec)); fRec = Rec{}; }
      else recEnd(fBeat);
    }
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
      if (fRec.old.empty() && isHand(id)) fRec.old.push_back(song::Pt());
      if (!fRec.old.empty()) {  // punch in from the old line
        song::Pt a; a.b = std::max(0.0, fRec.b0 - 1e-3); a.v = song::ptsAt(fRec.old, a.b, v);
        fRec.pts.push_back(a);
      }
      fSong->showLane(ti, lane, true);
      if (fSong->laneOff(id)) fSong->setLaneOff(ti, lane, false);
      edited(false);
    }
    fRec.held = true;
    fRec.letGo = phase == 3 ? now() + 0.4 : 0;
    fRecStill = v;
    recStep(fBeat, true);
  } else if (phase == 0 || phase == 3) {
    // not recording: moving an automated knob turns its automation off (the page's override)
    auto it = fSong->pauto.find(id);
    if (it != fSong->pauto.end() && !it->second.empty() && !fSong->laneOff(id)) {
      fSong->setLaneOff(ti, lane, true);
      edited(false);
      autoChanged();
    }
  }
  if (fRec.active && fRec.id == id) {
    fRec.last = v;
    sendKnob(k, v);
    if (autoMode == AutoRec::Write && phase != 2 && (phase != 1 || std::fabs(v - fRecStill) > 1e-4)) { fRecStill = v; fRecMoved = fBeat; fRec.letGo = now() + 0.35; }
    if (phase == 2) { fRec.held = false; if (autoMode != AutoRec::Latch && std::none_of(fRecAlong.begin(), fRecAlong.end(), [](const Rec& r) { return r.held; })) recEnd(autoMode == AutoRec::Write ? fRecMoved : fBeat); }
    return Touched::Written;
  }
  if (phase == 2 && fMixPush) return Touched::Free;
  if (fSong->sectionRuled(id)) {  // the mix of a section takes it (Song::putMix)
    if (phase == 3) fMixPush = true;
    else if (phase != 2) holdMix(id, v);
    if (phase == 3) wake();
    return Touched::Free;
  }
  if (std::find(fAutoPids.begin(), fAutoPids.end(), id) == fAutoPids.end()) return Touched::Free;
  sendKnob(k, v);
  return Touched::Moved;
}

bool ArrangeScreen::recTo(const std::string& id) {
  if (!fRec.active || fRec.id == id) return fRec.active;
  for (Rec& r : fRecAlong) if (r.id == id) { std::swap(r, fRec); return true; }
  return false;
}
void ArrangeScreen::recEnd(double beat) {
  const bool many = !fRecAlong.empty();
  if (many) fSong->endGesture();
  std::vector<Rec> rest;
  rest.swap(fRecAlong);
  fRecMany = many;
  recFinish(beat);
  for (Rec& r : rest) { fRec = std::move(r); recFinish(beat); }
  fRecMany = false;
  if (many) fSong->endGesture();
}

void ArrangeScreen::recStep(double beat, bool force) {
  if (!fRec.active || !fSong) return;
  if (!fRec.pts.empty() && beat < fRec.pts.back().b - 0.05) { recEnd(fRec.pts.back().b); return; }  // the loop jumped back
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
  while (autoMode == AutoRec::Write && fRec.pts.size() > 1 && fRec.pts.back().b > beat + 1e-9) fRec.pts.pop_back();  // Write: up to the last move
  song::Pt p; p.b = std::max(beat, fRec.pts.empty() ? beat : fRec.pts.back().b); p.v = fRec.last;
  fRec.pts.push_back(p);
  std::vector<song::Pt> pts = autoSimplify ? song::fitPts(fRec.pts, -1e9, 1e9, 0.01) : fRec.pts;
  double gEnd = p.b;
  if (!fRec.old.empty()) {  // glide back to the old line
    song::Pt g; g.b = p.b + (isHand(fRec.id) ? 1 : autoMode == AutoRec::Touch ? autoGlideMs : 0) / 1000.0 * fSong->bpm / 60.0; g.v = song::ptsAt(fRec.old, g.b, p.v);
    pts.push_back(g);
    gEnd = g.b;
  }
  const double a = fRec.b0 - 1e-3;
  std::vector<song::Pt> q;
  for (const song::Pt& o : fRec.old) if (o.b < a || o.b > gEnd + 1e-9) q.push_back(o);
  q.insert(q.end(), pts.begin(), pts.end());
  fSong->setPoints(fRec.track, "p:" + fRec.id, "", q, fRecMany, "Record automation");
  fRec = Rec{};
  edited(false);  // the devices and the Mixer show the lane again
  autoChanged();
}

void ArrangeScreen::prepareWarps() {
  if (!fSong) return;
  // until a new render is there the clip plays the one from before, not the unwarped recording
  const auto last = std::exchange(fSong->warpWav, {});
  auto meanwhile = [&](const song::Clip& c) {
    if (auto l = last.find(c.id); *fWarpPending > 0 && l != last.end() && fWarpBuf[c.id] == c.buf) fSong->warpWav[c.id] = l->second;
  };
  const std::string dir = fWorkDir + "/warp";
  std::error_code ec;
  std::vector<const song::Clip*> all;  // the song's clips and the launcher's
  for (const song::Track& t : fSong->tracks) for (const song::Clip& c : t.clips) all.push_back(&c);
  for (const auto& [track, row] : fSong->ses.slots) for (const auto& [scene, c] : row) all.push_back(&c);
  for (const song::Clip* pc : all) {
      const song::Clip& c = *pc;
      std::string key;
      if (fSong->warpJob(c, fWorkDir + "/audio", "", key).empty()) continue;
      const std::string h = song::Song::warpName(key), wav = dir + "/" + h + ".wav", raw = dir + "/" + h + ".raw";
      if (std::filesystem::exists(wav, ec)) { fSong->warpWav[c.id] = wav; fWarpBuf[c.id] = c.buf; continue; }
      if (!fWarpTried.insert(h).second) { meanwhile(c); continue; }  // rendering, or it failed once: plays unwarped
      std::filesystem::create_directories(dir, ec);
      const std::string job = fSong->warpJob(c, fWorkDir + "/audio", raw, key);
      const double secs = std::strtod(key.c_str() + key.rfind(',') + 1, nullptr);
      auto au = fSong->audio.find(c.buf);
      const int sr = au != fSong->audio.end() ? (int)std::lround(au->second.sr) : 48000;
      ++*fWarpPending;
      meanwhile(c);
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
  Lit lit(this, c, x);
  if (fS->autoZoom) lit.lamp(button(0), 0xff3b6fd8);
  if (fS->collapsed) lit.lamp(button(1), 0xff3b6fd8);
  if (fS->sectionRowOn) lit.lamp(button(2), 0xff3b6fd8);
  lit.ready();
  for (int b = 0; b < 4; ++b) {
    SkRect r = button(b);
    bool on = b == 0 ? fS->autoZoom : b == 1 ? fS->collapsed : b == 2 && fS->sectionRowOn;
    hdrButton(lit, c, x, r, "", on, 0xff3b6fd8, 0xffffffff);
    const SkColor ink = signInk(x.th, on, 0xffe6e8ec);
    SkPaint ip = lineP(ink, 1.3f);
    ip.setAntiAlias(true);
    const float l = r.left() + 7, rr2 = r.right() - 7;
    if (b == 0) {  // one tall row among thin ones
      c->drawRoundRect(SkRect::MakeLTRB(l, r.top() + 4, rr2, r.top() + 11), 1.5f, 1.5f, ip);
      c->drawLine(l, r.top() + 14, rr2, r.top() + 14, ip);
    } else if (b == 2) {  // a flag over a bar (task W1-C: the sections row, as in the web app)
      c->drawLine(l, r.top() + 14, rr2, r.top() + 14, ip);
      c->drawLine(l + 2, r.top() + 3.5f, l + 2, r.top() + 11.5f, ip);
      SkPath f;
      f.moveTo(l + 2, r.top() + 3.5f);
      f.lineTo(rr2 - 1, r.top() + 6);
      f.lineTo(l + 2, r.top() + 8.5f);
      f.close();
      c->drawPath(f, fillP(ink));
    } else if (b == 3) {  // a list: every named place
      for (int q = 0; q < 3; ++q) {
        const float y = r.top() + 6 + q * 4;
        c->drawLine(l, y, l + 2, y, ip);
        c->drawLine(l + 4, y, rr2, y, ip);
      }
    } else {  // thin strips
      for (int q = 0; q < 3; ++q) c->drawLine(l, r.top() + 5.5f + q * 4, rr2, r.top() + 5.5f + q * 4, ip);
    }
  }
}

bool ArrCorner::hitSelf(SkPoint p) const {
  for (const SkRect& r : {button(0), button(1), button(2), button(3)}) if (r.makeOutset(1, 1).contains(p.x(), p.y())) return true;
  return false;
}
void ArrCorner::covers(std::vector<SkRRect>& out) const {
  const SkRect w = winRect();
  for (const SkRect& r : {button(0), button(1), button(2), button(3)}) out.push_back(SkRRect::MakeRectXY(r.makeOffset(w.left(), w.top()), 4, 4));
}

bool ArrCorner::pointer(const PointerEvent& e, SkPoint p) {
  if (e.kind != PointerEvent::Down || e.button != 0) return e.kind == PointerEvent::Down;
  if (button(0).makeOutset(2, 2).contains(p.x(), p.y())) { fS->setAutoZoom(!fS->autoZoom); fS->viewChanged(); invalidate(); }
  else if (button(1).makeOutset(2, 2).contains(p.x(), p.y())) { fS->setCollapsed(!fS->collapsed); invalidate(); }
  else if (button(2).makeOutset(2, 2).contains(p.x(), p.y())) { if (fS->onCommand) fS->onCommand("view.sections"); invalidate(); }
  else if (button(3).makeOutset(2, 2).contains(p.x(), p.y())) fS->openPlaces();
  return true;
}
}  // namespace fn::ui

namespace fn::ui {
// ---- the Master lane (task RST-A)
int ArrangeScreen::masterEdge(float y) const {
  if (!fSong) return 0;
  const float top = masterTop() - fV.y0 + kAddH, h = fV.masterH - kAddH;
  return std::fabs(y - top) <= 3 ? 1 : std::fabs(y - top - h) <= 4 ? 2 : 0;
}

void ArrangeScreen::masterDrag(int phase, int edge, float y) {
  if (phase == 0) { fMasterSize = {edge, y, fV.masterH - kAddH, fV.y0}; return; }
  const float d = edge == 1 ? fMasterSize.y0 - y : y - fMasterSize.y0;
  const float h = std::clamp(fMasterSize.h0 + d, 64.f, 260.f), unit = std::max(1.f, fV.rowH * fV.scale * 0.5f);
  if (h != fV.masterH - kAddH) setMasterScale(h / unit);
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

bool ArrangeScreen::takesReference(SkPoint p) const {
  if (!onReference || !fSong) return false;
  auto over = [&](const View* v) {
    if (!v || !v->window()) return false;
    for (const View* q = v; q; q = q->parent()) if (q->hidden()) return false;
    return v->winRect().contains(p.x(), p.y());
  };
  if (over(fMixer)) return true;
  for (const ArrMapPanel* m : fMaps) if (over(m)) return true;
  for (const View* v : {(const View*)fTimeline, (const View*)fHeaders})
    if (over(v)) return p.y() - v->winRect().top() >= masterTop() - fV.y0 + kAddH && p.y() - v->winRect().top() < masterTop() - fV.y0 + fV.masterH;
  return false;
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
  v.push_back({"Clear live loudness", [this] { master.clearHeard(); redrawOverviews(); fTimeline->invalidate(); }});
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
  MenuItem l;
  l.label = "Thin line in the Map";
  l.sub = "its spectrum behind yours";
  l.check = true;
  l.checked = fMap && fMap->refLine;
  l.run = cmd("ref.line");
  v.push_back(l);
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
