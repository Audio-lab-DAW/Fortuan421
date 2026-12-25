// Fortuan Native: the automation buttons' right-click menus, entry by entry as in the old app: a track's pencil and lanes
// buttons (Automation · track) and the Record automation button of the top bar. What they switch lives in ArrangeScreen
// (arrange_edit.cpp); the record mode, the glide and Simplify are settings.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/lane_list.h"
#include "song/shape.h"

namespace fn::ui {
namespace {
constexpr struct { ArrangeScreen::AutoRec mode; const char *name, *sub; } kModes[] = {
    {ArrangeScreen::AutoRec::Write, "Write", "Writes while you move a control. When you stop moving, the old line plays again."},
    {ArrangeScreen::AutoRec::Touch, "Touch", "Writes while your hand is on the control. On release it glides back to the old line."},
    {ArrangeScreen::AutoRec::Latch, "Latch", "Starts when you move a control and keeps writing its last value until playback stops."}};
constexpr struct { int ms; const char *name, *chip; } kGlides[] = {{0, "Off (jump back)", "Off"}, {100, "100 ms", "100 ms"}, {250, "250 ms", "250 ms"}, {500, "500 ms", "500 ms"}, {1000, "1 second", "1 s"}};

MenuItem head(std::string l) { MenuItem m; m.label = std::move(l); m.head = true; return m; }
MenuItem item(std::string l, std::function<void()> run, std::string sub = "", bool disabled = false) {
  MenuItem m;
  m.label = std::move(l);
  m.run = std::move(run);
  m.sub = std::move(sub);
  m.disabled = disabled;
  return m;
}
MenuItem chips(std::string l, std::vector<MenuItem> kids) { MenuItem m; m.label = std::move(l); m.chips = true; m.kids = std::move(kids); return m; }
MenuItem chip(std::string l, bool on, std::function<void()> run, bool disabled = false) {
  MenuItem m;
  m.label = std::move(l);
  m.check = true;
  m.checked = on;
  m.run = std::move(run);
  m.disabled = disabled;
  return m;
}
}  // namespace

void ArrangeScreen::setAutoMode(AutoRec m) {
  if (m == AutoRec::Off) return;
  autoMode = m;
  if (autoRec != AutoRec::Off) setAutoRec(m);  // the button shows it
  else if (fRec.active) recFinish(fBeat);
  if (onAutoPrefs) onAutoPrefs();
  frameStateChanged();
}
void ArrangeScreen::setAutoGlide(double ms) {
  autoGlideMs = std::clamp(ms, 0.0, 5000.0);
  if (onAutoPrefs) onAutoPrefs();
}

// the Record automation button of the top bar
std::vector<MenuItem> ArrangeScreen::autoMenuItems() {
  std::vector<MenuItem> v{head("Automation record mode")};
  for (const auto& k : kModes) {
    v.push_back(item(k.name, [this, m = k.mode] { setAutoMode(m); }, k.sub));
    v.back().check = true;
    v.back().checked = autoMode == k.mode;
  }
  v.push_back(head("Glide back after Touch"));
  for (const auto& g : kGlides) {
    v.push_back(item(g.name, [this, ms = g.ms] { setAutoGlide(ms); }));
    v.back().check = true;
    v.back().checked = std::lround(autoGlideMs) == g.ms;
  }
  return v;
}

// a track's pencil and lanes buttons
std::vector<MenuItem> ArrangeScreen::lanesMenuItems(int ti, SkPoint listAt) {
  std::vector<MenuItem> v;
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return v;
  const song::Track& t = fSong->tracks[ti];
  const std::string id = t.id;
  const std::vector<std::string> used = fSong->drawnLanes(ti);
  auto isUsed = [&](const std::string& k) { return std::find(used.begin(), used.end(), k) != used.end(); };
  std::vector<std::string> open, kept;
  int off = 0;
  for (const song::Lane& l : t.lanes) if (l.take < 0) { open.push_back(l.key); off += l.off; if (isUsed(l.key)) kept.push_back(l.key); }
  // the menu can stay open for a while: the track is looked up again when an entry runs
  auto at = [this, id](std::function<void(int)> f) { return [this, id, f] { const int i = fSong ? fSong->trackIndex(id) : -1; if (i >= 0) f(i); }; };
  auto lanes = [this, at](std::vector<std::string> k) { return at([this, k](int i) { if (fSong->setLanes(i, k)) edited(false); }); };
  auto flag = [this, at](const char* key, bool on) { return at([this, key, on](int i) { fSong->setTrackFlag(i, key, on); edited(false); autoChanged(); }); };

  v.push_back(head("Automation \xC2\xB7 " + t.name));
  v.push_back(item("Add automation lane\xE2\x80\xA6", at([this, listAt](int i) { openLaneList(this, i, listAt); }), "Search this track's controls. Same as the + at the top right of its lanes."));
  v.push_back(head("Show lanes"));
  std::vector<std::string> last;  // the lanes that were open before
  { const fm::Value L = fSong->value().get("tracks").at((size_t)ti).get("lanesPrev"); for (size_t i = 0; i < L.size(); ++i) last.push_back(std::string(L.at(i).str())); }
  v.push_back(chips("Show lanes", {
      chip("In use", false, lanes(used), used.empty()),
      chip("Last open", false, lanes(last), last.empty() || !open.empty()),
      chip("No empty", false, lanes(kept), kept.size() == open.size()),
      chip("None", false, lanes({}), open.empty())}));
  v.push_back(head("This track"));
  v.push_back(chips("This track", {
      chip("Read", t.read, at([this](int i) { fSong->setTrackFlag(i, "read", !fSong->tracks[i].read); edited(true); autoChanged(); })),
      chip("Record", t.autoArm, flag("autoArm", !t.autoArm)),
      chip("Clip write", t.clipWrite, flag("aw", !t.clipWrite))}));
  v.push_back(item(off ? "Turn all open lanes on" : "Turn all open lanes off", at([this, on = off > 0](int i) {
    std::vector<std::string> k;
    for (const song::Lane& l : fSong->tracks[i].lanes) if (l.take < 0) k.push_back(l.key);
    const size_t steps = fSong->history().undoSteps().size();
    bool any = false;
    for (const std::string& q : k) any |= fSong->setLaneOff(i, q, !on);
    if (!any) return;
    fSong->squashSince(steps, on ? "Turn lanes on" : "Turn lanes off");
    edited(true);
    autoChanged();
  }), off ? std::to_string(off) + " of " + std::to_string(open.size()) + " open lanes are off" : "Kept, not played. Same as each lane's power button.", open.empty()));
  // the editor: the first open lane with a line, else the first drawn one
  auto dots = [&](const std::string& k) { if (k.rfind("p:", 0) != 0) return size_t(0); auto it = fSong->pauto.find(k.substr(2)); return it == fSong->pauto.end() ? size_t(0) : it->second.size(); };
  std::string ed;
  for (const std::vector<std::string>* L : {(const std::vector<std::string>*)&open, &used}) for (const std::string& k : *L) if (ed.empty() && dots(k) > 1) ed = k;
  std::string edName;
  if (!ed.empty()) if (const song::Knob k = song::findKnob(fSong->shown().get("tracks"), song::laneKnob(ed.substr(2)))) edName = k.name();
  v.push_back(item("Automation editor\xE2\x80\xA6", at([this, ed](int i) {
    if (fSong->showLane(i, ed, true)) edited(false);
    for (size_t l = 0; l < fSong->tracks[i].lanes.size(); ++l) if (fSong->tracks[i].lanes[l].key == ed) { openAutoEditor(i, (int)l, ""); return; }
  }), ed.empty() ? "Needs a parameter lane with dots" : "Shapes, waves and Simplify for " + edName, ed.empty()));
  v.push_back(item("-", {}));
  v.push_back(head("Record mode (all tracks)"));
  std::vector<MenuItem> m;
  for (const auto& k : kModes) m.push_back(chip(k.name, autoMode == k.mode, [this, r = k.mode] { setAutoMode(r); }));
  v.push_back(chips("Record mode (all tracks)", std::move(m)));
  v.push_back(head("Glide back after Touch"));
  m.clear();
  for (const auto& g : kGlides) m.push_back(chip(g.chip, std::lround(autoGlideMs) == g.ms, [this, ms = g.ms] { setAutoGlide(ms); }));
  v.push_back(chips("Glide back after Touch", std::move(m)));
  v.push_back(item("Simplify recorded moves", [this] { autoSimplify = !autoSimplify; if (onAutoPrefs) onAutoPrefs(); }, "Fewer dots, bent lines, after you record a knob"));
  v.back().check = true;
  v.back().checked = autoSimplify;
  v.back().keep = true;
  v.push_back(item("-", {}));
  v.push_back(item("Clear automation on this track\xE2\x80\xA6", at([this, id](int i) {
    if (!window()) return;
    openDialog(*window(), "Remove all automation on \xE2\x80\x9C" + fSong->tracks[i].name + "\xE2\x80\x9D?",
               "Every parameter lane and clip envelope of this track is deleted, so nothing on it is automated any more. Only Undo brings it back.", {"Cancel", "Remove all"}, [this, id](int b) {
      const int k = fSong ? fSong->trackIndex(id) : -1;
      if (b == 1 && k >= 0 && fSong->clearAutomation(k)) { edited(true); autoChanged(); }
    });
  }), "", used.empty()));
  v.back().danger = true;
  return v;
}

void ArrangeScreen::lanesMenu(int ti, SkPoint at) {
  if (fSong && window()) openMenu(*window(), lanesMenuItems(ti, at), at);
}

// ---- Clip write: volume and pan moves go into the envelopes of the clip that plays (the page's awTouch)
bool ArrangeScreen::clipWrite(int ti, const std::string& k, double v, int phase) {
  if (!fSong || !playing() || ti < 0 || !fSong->tracks[ti].clipWrite || (k != "vol" && k != "pan")) { if (phase == 2) clipWriteEnd(); return false; }
  const song::Track& t = fSong->tracks[ti];
  const std::string key = t.id + "|" + k;
  if (fClipW.key != key) { clipWriteEnd(); fClipW.key = key; fClipW.track = t.id; fClipW.k = k; fClipW.base = k == "vol" ? t.vol : t.pan; }
  const song::Clip* c = nullptr;
  for (const song::Clip& q : t.clips) if (fBeat >= q.start && fBeat < q.start + q.len) c = &q;
  // the fader and the sound follow the hand; when the writing ends the track has its own value back (the envelope does it now)
  (k == "vol" ? fSong->tracks[ti].vol : fSong->tracks[ti].pan) = k == "vol" ? v : v * 2 - 1;
  sendKnob(song::findKnob(fSong->shown().get("tracks"), "t:" + t.id + ":" + k), k == "vol" ? song::gainPos(v) : v);
  fHeaders->invalidate();
  if (!c) { if (phase == 2) clipWriteEnd(); return true; }
  if (fClipW.clip != c->id) {  // on into the next clip
    clipWritePut();
    fClipW.clip = c->id;
    fClipW.pts.clear();
  }
  song::Pt p;
  p.b = fBeat - c->start;
  p.v = k == "vol" ? std::clamp(0.75 * std::sqrt(std::max(0.0, v) / std::max(0.001, fClipW.base)), 0.0, 1.0) : std::clamp(v, 0.0, 1.0);
  if (!fClipW.pts.empty() && p.b < fClipW.pts.back().b - 0.05) { clipWritePut(); fClipW.pts.clear(); }  // the loop went back
  if (fClipW.pts.size() > 1 && p.b - fClipW.pts[fClipW.pts.size() - 2].b < 0.05) fClipW.pts.back() = p;  // a dot every 1/20 beat is enough
  else fClipW.pts.push_back(p);
  if (phase == 2) clipWriteEnd();
  return true;
}
// what was written so far into the clip: the dots under the written stretch go. One undo step per clip
void ArrangeScreen::clipWritePut() {
  if (fClipW.pts.empty() || !fSong) return;
  const int ti = fSong->trackIndex(fClipW.track);
  int a, b;
  if (ti < 0 || !fSong->findClip(fClipW.clip, a, b)) return;
  std::vector<song::Pt> q, n = autoSimplify ? song::fitPts(fClipW.pts, -1e9, 1e9, 0.01) : fClipW.pts;
  if (const std::vector<song::Pt>* old = fSong->lanePoints(ti, fClipW.k, fClipW.clip))
    for (const song::Pt& o : *old) if (o.b < n.front().b - 1e-6 || o.b > n.back().b + 1e-3) q.push_back(o);
  q.insert(q.end(), n.begin(), n.end());
  std::stable_sort(q.begin(), q.end(), [](const song::Pt& x, const song::Pt& y) { return x.b < y.b; });
  const size_t steps = fSong->history().undoSteps().size();
  const bool shown = fSong->showLane(ti, fClipW.k, true);
  fSong->setPoints(ti, fClipW.k, fClipW.clip, q, false, "Write into clip");
  if (shown) fSong->squashSince(steps, "Write into clip");
}
void ArrangeScreen::clipWriteEnd() {
  if (fClipW.key.empty()) return;
  const bool wrote = !fClipW.pts.empty();
  clipWritePut();
  if (const int ti = fSong ? fSong->trackIndex(fClipW.track) : -1; ti >= 0) {
    const bool vol = fClipW.k == "vol";
    (vol ? fSong->tracks[ti].vol : fSong->tracks[ti].pan) = fClipW.base;
    sendKnob(song::findKnob(fSong->shown().get("tracks"), "t:" + fClipW.track + ":" + fClipW.k), vol ? song::gainPos(fClipW.base) : (fClipW.base + 1) / 2);
    fHeaders->invalidate();
  }
  fClipW = ClipW{};
  if (wrote) edited(true);
}

}  // namespace fn::ui
