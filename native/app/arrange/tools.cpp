// Fortuan Native: the arrangement's tools beside the pointer, as in the old app. One tool for the left mouse button and one
// for the right; both act on clips in the track rows only (not on lanes, not in the ruler). The right button's "Menu" is the
// right-click menu with the right-drag selection. Also the drag modes: what a dropped clip does to the clips it lands on.
#include <algorithm>
#include <cmath>

#include "arrange/mouse_tools.h"
#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/frame_bars.h"

namespace fn::ui {

using Tool = ArrangeScreen::Tool;

const std::vector<ToolInfo>& arrangeTools() {
  static const std::vector<ToolInfo> t{
      {Tool::Pointer, "pointer", "Pointer", "Select, move and resize, as usual"},
      {Tool::Pencil, "pencil", "Pencil", "On an instrument track: click for a one-bar MIDI clip, drag for a longer one. Drag from a clip: copies, one after another"},
      {Tool::Scissors, "scissors", "Scissors", "Click a clip to cut it there"},
      {Tool::Glue, "glue", "Glue", "Click a clip to join it with the next one, or slide over several clips"},
      {Tool::Eraser, "eraser", "Eraser", "Click a clip to delete it"},
      {Tool::Mute, "mute", "Mute", "Click a clip to mute or unmute it"},
      {Tool::Fade, "fade", "Fade", "Drag on an audio clip: fade in on its first half, fade out on its second"},
      {Tool::Marquee, "marquee", "Marquee", "Drag over tracks and time. Double-click: the whole phrase. Then pull its handles"},
      {Tool::Lasso, "lasso", "Lasso", "Draw a loose shape around notes or automation dots, then pull its handles"},
      {Tool::Warp, "warp", "Warp", "Drag the hits of an audio clip"},
      {Tool::Pitch, "pitch", "Pitch", "Retune the notes of an audio clip"},
      {Tool::Listen, "listen", "Listen", "Press on a clip: hear only that one. Drag on the ruler: hear the song under the pointer"},
      {Tool::Menu, "menu", "Menu", "Right-click menu and right-drag select, as before"},
  };
  return t;
}

const ToolInfo& toolInfo(Tool t) {
  for (auto& i : arrangeTools()) if (i.tool == t) return i;
  return arrangeTools().front();
}

void ArrangeScreen::setToolRight(Tool t) {
  toolRight = t;
  if (setPref) setPref("arrange.toolRight", t == Tool::Menu ? "" : toolInfo(t).id);
  if (fToolR) { fToolR->setOn(t != Tool::Menu); fToolR->tip = std::string("Right-click tool: ") + toolInfo(t).name; }
  frameStateChanged();
}

void ArrangeScreen::setDragMode(int m) {
  dragMode = std::clamp(m, 0, 3);
  static const char* id[4] = {"", "noover", "xfade", "shuffle"};
  static const char* name[4] = {"Overlap", "No overlap", "X-fade", "Shuffle"};
  if (setPref) setPref("arrange.dragMode", id[dragMode]);
  if (fDragBtn) { fDragBtn->setText(name[dragMode]); fDragBtn->setOn(dragMode > 0); }
  frameStateChanged();
}

// the two bar tools as they were at the end of the last run
void ArrangeScreen::loadTools() {
  if (!pref) return;
  const std::string m = pref("arrange.dragMode"), r = pref("arrange.toolRight");
  dragMode = m == "noover" ? 1 : m == "xfade" ? 2 : m == "shuffle" ? 3 : 0;
  setDragMode(dragMode);
  toolRight = Tool::Menu;
  for (auto& i : arrangeTools()) if (r == i.id && i.tool != Tool::Pointer) toolRight = i.tool;
  setToolRight(toolRight);
  setMoreTools(readMouseTools(pref("arrange.mouseTools")));
}

void ArrangeScreen::toolItems(std::vector<MenuItem>& items, bool right) {
  MenuItem h;
  h.label = right ? "Right-click tool" : "Left-click tool";
  h.head = true;
  items.push_back(h);
  auto add = [&](const ToolInfo& i) {
    MenuItem m;
    m.label = i.name;
    m.sub = i.what;
    m.check = true;
    m.checked = (right ? toolRight : tool) == i.tool;
    m.run = [this, right, t = i.tool] {
      if (right) setToolRight(t);
      else if (t == Tool::Warp && runCmd) { runCmd("wz.tool"); frameStateChanged(); }
      else if (t == Tool::Pitch && runCmd) { runCmd("cpt.tool"); frameStateChanged(); }
      else setTool(t);
    };
    placeChips(m, i.tool, right ? 1 : 0);
    items.push_back(m);
  };
  if (right) add(toolInfo(Tool::Menu));
  for (auto& i : arrangeTools()) {
    if (i.tool == Tool::Menu) continue;
    if (right && (i.tool == Tool::Pointer || i.tool == Tool::Warp || i.tool == Tool::Pitch || i.tool == Tool::Listen)) continue;
    add(i);
  }
  if (!runCmd) return;
  items.push_back({"-"});
  MenuItem more;
  more.label = "More mouse tools…";
  more.sub = "One on a key you hold, or on another mouse button";
  more.run = [this] { runCmd("tool.more"); };
  items.push_back(more);
}

void ArrangeScreen::dragModeMenu(View* at) {
  static const char* name[4] = {"Overlap", "No overlap", "X-fade", "Shuffle"};
  static const char* what[4] = {"Clips can lie on top of each other", "A dropped clip cuts away what is under it: no hidden layers",
                                "Audio clips that overlap get a crossfade over the overlap; MIDI clips cut as in No overlap",
                                "A dropped clip slides against the clip before it, later clips move along: no gaps, no overlaps"};
  std::vector<MenuItem> items(1);
  items[0].label = "When a dropped clip lands on another";
  items[0].head = true;
  for (int i = 0; i < 4; ++i) {
    MenuItem m;
    m.label = name[i];
    m.sub = what[i];
    m.check = true;
    m.checked = dragMode == i;
    m.run = [this, i] { setDragMode(i); };
    items.push_back(m);
  }
  const SkRect r = at->winRect();
  openMenu(*window(), std::move(items), {r.left(), r.bottom() + 2});
}

// joins a clip with the next one of its kind on its track
bool ArrangeScreen::glueNext(int track, const std::string& id) {
  int t, i;
  if (!fSong || !fSong->findClip(id, t, i) || t != track) return false;
  const song::Clip& c = fSong->tracks[t].clips[i];
  const song::Clip* next = nullptr;
  for (const song::Clip& k : fSong->tracks[t].clips)
    if (k.id != c.id && k.midi == c.midi && k.start > c.start + 1e-6 && (!next || k.start < next->start)) next = &k;
  if (!next) { if (window()) window()->notify("No clip after this one on its track to join", 0); return false; }
  return glueIds({id, next->id});
}
bool ArrangeScreen::glueIds(const std::vector<std::string>& ids) {
  const song::Song::JoinPlan p = fSong->joinPlan(ids);
  for (const std::string& id : p.ids) if (fSong->held(id)) { heldNote(); return false; }
  if (!p.render.empty() && glueAudio) return glueAudio(p.render, p.ids);  // other recordings, or gaps between them: rendered into one clip
  if (!p.ids.empty() && fSong->glueClips(p.ids)) {
    std::vector<std::string> left;
    int t, i;
    for (auto& id : p.ids) if (fSong->findClip(id, t, i)) left.push_back(id);
    select(left, false);
    edited();
    return true;
  }
  if (window()) window()->notify("Select two or more clips on the same track to join them", 1);
  return false;
}

// ---- the timeline's side

// a press with a tool: true = the tool takes it. h = what lies under the mouse (never a lane)
bool ArrTimeline::toolDown(const PointerEvent& e, SkPoint p, const ArrHit& h, bool free) {
  song::Song* S = fS->song();
  const bool right = e.button == 1;
  const Tool tool = right ? fS->toolRight : fS->toolNow();
  if (tool == Tool::Pointer || tool == Tool::Menu || tool == Tool::Warp || tool == Tool::Pitch || tool == Tool::Listen) return false;
  if (tool == Tool::Scissors && !right) return false;  // the left button's scissors are the timeline's own
  if (tool == Tool::Scissors) {  // the same line to pull over the tracks as the left button's
    fG = G::Cut;
    fS->snapHold(true);
    fCutY1 = p.y();
    fCutBeat = std::max(0.0, fS->snapBeat(beatAt(p.x()), free));
    cutLine(p, free);
    return true;
  }
  fG = G::None;
  if (tool == Tool::Marquee) {
    fS->select({}, false);  // the Marquee tool draws a time range over the tracks (range.cpp)
    fG = G::Range;
    return true;
  }
  if (tool == Tool::Lasso) {
    fS->select({}, false);
    fLasso = {p};
    fG = G::Lasso;
    return true;
  }
  if (tool == Tool::Pencil) {
    pencilDown(h, p, free);
    return true;
  }
  if (h.clip < 0) return true;
  const song::Clip& c = S->tracks[h.track].clips[h.clip];
  const std::string id = c.id;
  switch (tool) {
    case Tool::Eraser:
      if (S->deleteClips(S->tiedTo(id))) { fS->deselect(id); fS->edited(true); }
      return true;
    case Tool::Mute:
      if (S->muteClips(S->tiedTo(id))) fS->edited(true);
      return true;
    case Tool::Glue:
      fSlide = {id};
      fClipId = id;
      fG = G::Slide;
      invalidate();
      return true;
    case Tool::Fade: {
      if (c.midi) {
        if (window()) window()->notify("Fades are for audio clips. This one holds notes.", 0);
        return true;
      }
      if (S->held(id)) { fS->heldNote(); return true; }
      const SkRect r = clipRect(h.track, h.clip);
      fClipId = id;
      fOrig = {{id, c.start, c.len, c.fi, c.fo, h.track}};
      fStretchSel = fS->sel.count(id) > 0;
      groupOpen(id);
      fG = p.x() < r.centerX() ? G::FadeIn : G::FadeOut;
      return true;
    }
    default: return true;
  }
}

// Glue: every clip the pointer passes is marked
void ArrTimeline::slideTo(SkPoint p) {
  const ArrHit h = hitAt(p);
  if (h.clipId.empty() || std::find(fSlide.begin(), fSlide.end(), h.clipId) != fSlide.end()) return;
  fSlide.push_back(h.clipId);
  invalidate();
}

void ArrTimeline::slideEnd() {
  std::vector<std::string> ids = std::move(fSlide);
  fSlide.clear();
  invalidate();
  if (ids.size() == 1) {
    int t, i;
    if (fS->song()->findClip(ids[0], t, i)) fS->glueNext(t, ids[0]);
  } else if (ids.size() > 1) {
    fS->glueIds(ids);
  }
}

void ArrTimeline::paintSlide(SkCanvas* c, const Ctx& x) {
  for (const std::string& id : fSlide) {
    int t, i;
    if (!fS->song()->findClip(id, t, i)) continue;
    const SkRect r = clipRect(t, i);
    c->drawRect(r, fillP(withAlpha(x.th.accent, 0.35f)));
    c->drawRect(r.makeInset(0.5f, 0.5f), lineP(x.th.accent, 1.5f));
  }
}

// the clips a drag moved have landed: the drag mode's work joins the drag's undo step
void ArrTimeline::dropped() {
  if (fS->dragMode == 0) return;
  std::vector<std::string> ids;
  for (const Orig& o : fOrig) if (std::find(ids.begin(), ids.end(), o.id) == ids.end()) ids.push_back(o.id);
  fS->song()->dropClips(ids, fS->dragMode);
}

}  // namespace fn::ui
