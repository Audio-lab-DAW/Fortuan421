#include "ease/holds.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "ease/daw_util.h"
#include "ease/ease.h"
#include "ease/key_sets.h"
#include "pianoroll/note_ops.h"
#include "pianoroll/piano_roll.h"

namespace fn::ease {

double (*holdClock)() = [] { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); };

namespace {
constexpr double kHeld = 0.5;  // seconds: from here on a tool's key was held, not tapped
constexpr int kPieces[] = {1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64};
constexpr int kSteps = (int)std::size(kPieces);

// where to cut the picked notes for n equal pieces of each
std::vector<pr::Cut> noteCuts(const std::vector<pr::Note>& ns, const std::vector<char>& sel, int n) {
  std::vector<pr::Cut> cuts;
  for (int i = 0; i < (int)ns.size() && i < (int)sel.size(); ++i) {
    const pr::Note& k = ns[(size_t)i];
    if (!sel[(size_t)i] || k.l / n < 1 / 64.0 - 1e-9) continue;  // as short as notes get
    for (int q = n - 1; q > 0; --q) cuts.push_back({i, k.s + k.l * q / n});  // from the end: the note keeps its place in the list
  }
  return cuts;
}

class Holds {
 public:
  explicit Holds(AppCore& app) : fApp(&app), A(app.arrangement()) {}

  // every key first: the release of the one that is held, its repeats, and the arrows of a chop
  bool key(const KeyEvent& e) {
    fNow = e;
    if (fKind == Kind::None) return false;
    if (e.key == fKey) {
      if (e.down && e.repeat) return true;
      if (!e.down) { release(); return true; }
      finish();  // pressed again without a release in between (another window took it)
      return false;
    }
    if (e.down && fKind == Kind::Split && (e.key == Key::Up || e.key == Key::Down)) { chop(e.key == Key::Up ? 1 : -1); return true; }
    if (e.down && (fKind == Kind::Split || fKind == Kind::Zoom) && !e.repeat) finish();  // another command: this one is over
    return false;
  }

  // a key ran into a command: true = it is done here
  bool command(const frame::CommandDef& c) {
    if (!fNow.down || fNow.key == Key::Unknown) return false;
    if (fNow.repeat) return false;
    const std::string id = c.id;
    const bool notes = id.rfind("note.tool", 0) == 0 || id == "note.drawMode";
    if (notes || (id.rfind("tool.", 0) == 0 && id != "tool.next" && id != "tool.prev") || id == "wz.tool" || id == "cpt.tool") {
      if (notes && !A->pianoRoll()->isOpen()) return false;
      if (fKind != Kind::None) finish();
      begin(Kind::Tool);
      fNotes = notes;
      fTool = A->tool;
      fNoteTool = A->pianoRoll()->tool;
      fWarp = A->warpClip;
      fApp->frame().cmds.run(id);
      if (fNotes ? A->pianoRoll()->tool == fNoteTool : A->tool == fTool) fKind = Kind::None;  // the tool it already was
      return true;
    }
    if ((id == "view.zoomSel" || id == "view.zoomToggle") && A->song() && !A->hidden()) {
      if (fKind != Kind::None) finish();
      begin(Kind::Zoom);
      fRun = id;
      A->zoomKey = true;
      fApp->ui().pointerShape();
      return true;
    }
    if (id == "clip.split" && A->song() && !A->hidden()) {
      if (fKind != Kind::None) finish();
      begin(Kind::Split);
      fMods = fNow.mods & (kPrimary | kShift | kAlt | kCtrl);
      fStep = 0;
      ui::PianoRoll* p = A->pianoRoll();
      fNotes = noteEditorHasKeys(*fApp) && p->selCount() > 0;
      if (fNotes) {  // the notes wait: a plain tap cuts at the playhead, as always
        fRun = id;
        fNs = p->notes;
        fSel = p->sel;
      } else {
        fSel0 = A->selected();
        fUndos = A->song()->history().undoSteps().size();
        fApp->frame().cmds.run(id);
        fCut = A->song()->history().undoSteps().size() > fUndos;
        A->chopDrag = [this](int d) { chop(d > 0 ? 1 : -1); };
      }
      fApp->ui().pointerShape();
      return true;
    }
    return false;
  }

  void pointer(const PointerEvent& e, bool after) {
    if (fKind == Kind::None) return;
    if (!after && e.kind == PointerEvent::Down) { fUsed = fDown = true; }
    if (after && e.kind == PointerEvent::Up) {
      fDown = false;
      if (fLetGo) finish();  // the key went up before the mouse did
    }
  }

  void mods(uint32_t m) {  // on a Mac the release of a letter does not arrive while Command is held: letting go of Command ends it too
    if (fKind == Kind::Split && (fMods & kPrimary) && !(m & kPrimary)) release();
  }

 private:
  enum class Kind { None, Tool, Zoom, Split };

  void begin(Kind k) {
    fKind = k;
    fKey = fNow.key;
    fT = holdClock();
    fUsed = fDown = fLetGo = false;
    fCut = false;
  }
  void release() {
    if (fDown) { fLetGo = true; return; }  // the mouse is still at it
    finish();
  }
  void finish() {
    const Kind k = fKind;
    fKind = Kind::None;
    if (k == Kind::Tool && (fUsed || holdClock() - fT >= kHeld)) back();
    if (k == Kind::Zoom) {
      A->zoomKey = false;
      if (!fUsed) {
        if (A->boxShown()) A->zoomBoxBack();
        else fApp->frame().cmds.run(fRun);
      }
    }
    if (k == Kind::Split) endChop();
    fApp->ui().pointerShape();
  }

  void back() {
    if (fNotes) { if (A->pianoRoll()->isOpen()) A->pianoRoll()->setTool(fNoteTool); return; }
    A->setTool(fTool);
    if (int t, c; fTool == ui::ArrangeScreen::Tool::Warp && !fWarp.empty() && A->song() && A->song()->findClip(fWarp, t, c)) A->openWarpView(fWarp);
  }

  // ---- chopping
  void chop(int dir) {
    const int was = fStep;
    if (fNotes) {
      ui::PianoRoll* p = A->pianoRoll();
      if (!p->isOpen()) return;
      fStep = std::clamp(fStep + dir, 0, kSteps - 1);
      if (!was && dir < 0) fStep = 1;  // either arrow begins with two
      const int n = kPieces[fStep];
      const std::vector<pr::Cut> cuts = noteCuts(fNs, fSel, n);
      p->notes = fNs;
      p->sel = fSel;
      if (n > 1 && cuts.empty()) { fStep = was; return; }
      if (!cuts.empty()) pr::cutNotes(p->notes, p->sel, cuts, pr::CutSel::Both);
      p->canvas()->chopN = n;
      p->canvas()->invalidate();
      return;
    }
    song::Song* S = A->song();
    if (!S) return;
    if (!was && !open(S)) return;
    fStep = std::clamp(fStep + dir, 0, kSteps - 1);
    if (!was && dir < 0) fStep = 1;
    while (fStep > 1 && kPieces[fStep] > S->chopMost(A->chop)) --fStep;
    if (fStep == was) return;
    S->chopClips(A->chop, kPieces[fStep], true);
    A->chopN = kPieces[fStep];
    std::vector<std::string> ids;
    for (auto& o : A->chop.was) ids.insert(ids.end(), o.now.begin(), o.now.end());
    A->select(ids, false);
    A->liveEdited();
    A->timeline()->invalidate();
  }

  // the first step: the cut at the playhead goes, the clips are whole again. With a time range the cuts at its edges stay and
  // what lies in it is chopped
  bool open(song::Song* S) {
    if (!A->chop.was.empty()) return true;  // back at one piece, and up again
    std::vector<std::string> ids = fSel0;
    if (double a, b; A->timeRange(a, b)) {
      ids.clear();
      for (const song::RangeSel& r : A->rangeSels())
        for (int t : r.tracks)
          for (const song::Clip& c : S->tracks[(size_t)t].clips) if (c.start > r.a - 1e-6 && c.start + c.len < r.b + 1e-6) ids.push_back(c.id);
    } else {
      if (fCut) S->undo();
      fCut = false;
      if (ids.empty() && A->selTrack >= 0 && A->selTrack < (int)S->tracks.size())  // nothing selected: the track's clip under the playhead
        for (const song::Clip& c : S->tracks[(size_t)A->selTrack].clips)
          if (c.start <= A->cursor() + 1e-6 && c.start + c.len > A->cursor() + 1e-6) ids.push_back(c.id);
    }
    S->endGesture();
    if (S->openChop(ids, A->chop) && S->chopMost(A->chop) > 1) return true;
    A->chop = {};
    say(fApp, "Chop: select a clip first");
    return false;
  }

  void endChop() {
    A->chopDrag = nullptr;
    if (fNotes) {
      ui::PianoRoll* p = A->pianoRoll();
      p->canvas()->chopN = 0;
      if (!p->isOpen()) return;
      if (fStep > 0) p->commit("Chop notes");
      else if (p->notes.size() != fNs.size()) p->canvas()->invalidate();
      else if (!fUsed) fApp->frame().cmds.run(fRun);
      fNs.clear();
      return;
    }
    if (A->chop.was.empty()) return;
    A->chop = {};
    A->chopN = 0;
    if (song::Song* S = A->song()) {
      S->endGesture();
      if (!fStep && S->history().undoSteps().size() == fUndos + 1) S->undo();  // whole again: as if nothing was done
      S->squashSince(fUndos, "Chop into pieces");  // with the cuts at a range's edges
      A->edited(true);
    }
  }

  AppCore* fApp;
  ui::ArrangeScreen* A;
  KeyEvent fNow;
  Kind fKind = Kind::None;
  Key fKey = Key::Unknown;
  uint32_t fMods = 0;
  double fT = 0;
  bool fUsed = false, fDown = false, fLetGo = false;  // the mouse was used, is down; the key is up already
  bool fNotes = false, fCut = false;
  ui::ArrangeScreen::Tool fTool{};
  ui::PianoRoll::Tool fNoteTool{};
  std::string fWarp, fRun;
  int fStep = 0;
  size_t fUndos = 0;
  std::vector<std::string> fSel0;
  std::vector<pr::Note> fNs;
  std::vector<char> fSel;
};
}  // namespace

void chopInto(AppCore* ap, int n) {
  ui::ArrangeScreen* A = ap->arrangement();
  song::Song* S = A->song();
  if (!S) return;
  if (ui::PianoRoll* p = A->pianoRoll(); noteEditorHasKeys(*ap) && p->selCount() > 0) {
    if (pr::cutNotes(p->notes, p->sel, noteCuts(p->notes, p->sel, n), pr::CutSel::Both)) p->commit("Chop notes");
    return;
  }
  song::Song::Chop c;
  if (!S->openChop(A->selected(), c)) { say(ap, "Chop: select a clip first"); return; }
  if (n > S->chopMost(c)) { say(ap, "Chop: the clip is too short for that many pieces"); return; }
  if (!S->chopClips(c, n, false)) return;
  std::vector<std::string> ids;
  for (auto& o : c.was) ids.insert(ids.end(), o.now.begin(), o.now.end());
  A->select(ids, false);
  A->edited(true);
}

void installHolds(AppCore& app) {
  auto h = std::make_shared<Holds>(app);
  app.heldKey = [h](const KeyEvent& e) { return h->key(e); };
  app.heldPointer = [h](const PointerEvent& e, bool after) { h->pointer(e, after); };
  app.heldMods = [h](uint32_t m) { h->mods(m); };
  app.frame().cmds.onKey = [h](const frame::CommandDef& c) { return h->command(c); };
}

}  // namespace fn::ease
