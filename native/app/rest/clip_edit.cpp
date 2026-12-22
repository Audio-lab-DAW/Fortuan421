// Fortuan Native: audio clips edited in place. A double-click on an audio clip fits it into the view, its track grows, and a
// round bar under it switches between Clip, Warp, Pitch, Slices and Spectral; a second bar holds the mode's tools. It stays
// open while the view scrolls, zooms or a drag goes on; a click on another audio clip moves it there; Escape or ✕ leaves.
// The Warp and Pitch tools (W, the tool menu) are the same tools as here: switched elsewhere, the bar follows.
// Nothing here ticks or draws by itself: the bars and the pictures change with the song, the selection and the view.
// Also here: To Sampler (slices, a sample of the browser, on a new Sampler track).
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/warp_bar.h"
#include "clipfx/panel.h"
#include "clipfx/pipeline.h"
#include "clipfx/settings.h"
#include "clipfx/slices.h"
#include "clipfx/tools.h"
#include "cmds/more_commands.h"
#include "edits.h"
#include "frame/frame.h"
#include "pianoroll/pic_look.h"
#include "rest/rest.h"
#include "rest/rest_util.h"
#include "spectral/view.h"
#include "yoga/Yoga.h"

namespace fn::rest {
using fm::Value;

namespace {
using ui::Ic;
using ui::PicPill;
constexpr float kBar = 30, kGap = 5;
const char* const kModes[5][2] = {{"clip", "Clip"}, {"warp", "Warp"}, {"pitch", "Pitch"}, {"slices", "Slices"}, {"spectral", "Spectral"}};

// one round bar: pills, fields and labels in a row; its width is known before the layout runs, so it can be placed at once
class Strip : public ui::PicBar {
 public:
  Strip() { height(kBar); YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute); outset = 6; setHidden(true); }
  PicPill* pill(const char* text, std::function<void()> f, const char* tip, bool drop = false, Ic ic = Ic::None) {
    PicPill* b = add<PicPill>(ic, text, drop, std::move(f));
    b->tip = tip;
    pills.push_back(b);
    return b;
  }
  void sep() { add<ui::PicSep>(); fixed += 7; ++n; }
  ui::NumberField* field(const char* name, float labelW, double v, double lo, double hi, const char* unit, int dec, double step, const char* tip, std::function<void(double)> f) {
    add<ui::Label>(name, 1, ui::Label::Mut)->width(labelW);
    ui::NumberField* nf = add<ui::NumberField>(v, lo, hi, unit, dec);
    nf->width(62);
    nf->step = step;
    nf->tip = tip;
    nf->onChange = std::move(f);
    fixed += labelW + 62;
    n += 2;
    return nf;
  }
  ui::Label* text(float w) { fixed += w; ++n; ui::Label* l = add<ui::Label>("", 1, ui::Label::Mut); l->width(w); l->lines(1); return l; }
  float want() const {
    float w = 13 + fixed;
    int k = n;
    for (PicPill* p : pills) if (!p->hidden()) { w += p->wantW(); ++k; }
    return w + 4.f * std::max(0, k - 1);
  }
  std::vector<PicPill*> pills;
  float fixed = 0;
  int n = 0;
};

class ClipEditor {
 public:
  explicit ClipEditor(AppCore& app) : fApp(app), A(app.arrangement()) {
    fOver = A->add<ui::View>();
    YGNodeStyleSetPositionType(fOver->node(), YGPositionTypeAbsolute);
    fOver->clips = true;
    fOver->setHidden(true);
    build();
  }
  const std::string& clip() const { return fId; }
  std::string mode() const { return fId.empty() ? "" : kModes[fMode][0]; }

  bool open(const std::string& id, const std::string& mode) {
    int ti, ci, m = -1;
    song::Song* S = songOf(fApp);
    for (int i = 0; i < 5; ++i) if (mode == kModes[i][0]) m = i;
    if (!S || !S->findClip(id, ti, ci) || S->tracks[ti].clips[ci].midi || S->tracks[ti].clips[ci].buf.empty()) return false;
    if (m < 0) m = fMode;
    fBusy = true;
    if (fId.empty()) { fX0 = A->view().x0; fPpb = A->view().ppb; fY0 = A->view().y0; }
    const bool other = id != fId;
    fId = id;
    if (A->sel.size() != 1 || !A->sel.count(id)) A->select({id}, false);
    A->selectTrack(ti);
    fBusy = false;
    setMode(m);
    if (other) fit();
    return true;
  }
  void close() {
    if (fId.empty()) return;
    fBusy = true;
    dropSpec();
    fId.clear();
    fSlot = -1;
    fMode = 0;
    fTop->setHidden(true);
    for (Strip* s : fRows) if (s) s->setHidden(true);
    fOver->setHidden(true);
    A->tallTrack = -1;
    A->warpBarShift = 0;
    if (A->tool == ui::ArrangeScreen::Tool::Warp || A->tool == ui::ArrangeScreen::Tool::Pitch) A->setTool(ui::ArrangeScreen::Tool::Pointer);
    A->view().x0 = fX0;
    A->view().ppb = fPpb;
    A->view().y0 = fY0;
    fBusy = false;
    A->edited(false);
  }
  void setMode(int m) {
    fBusy = true;
    if (m != 4) dropSpec();
    fMode = m;
    fSlot = -1;
    using T = ui::ArrangeScreen::Tool;
    A->warpBarShift = m == 1 ? kBar + kGap : 0;
    if (m == 1) A->warpClip = fId;
    const T t = m == 1 ? T::Warp : m == 2 ? T::Pitch : T::Pointer;
    if (A->tool != t) A->setTool(t);
    if (m == 1) { A->warpClip = fId; A->warpBar()->sync(); }
    fBusy = false;
    if (m == 2) pitchNeedNotes(fApp, fId);
    if (m == 4) spectral();
    sync();
  }
  // the song, the selection or the tool changed
  void sync() {
    if (fBusy || fId.empty()) return;
    song::Song* S = songOf(fApp);
    int ti, ci;
    using T = ui::ArrangeScreen::Tool;
    if (!S) { close(); return; }
    if (A->sel.size() == 1 && *A->sel.begin() != fId && S->findClip(*A->sel.begin(), ti, ci) && !S->tracks[ti].clips[ci].midi && !S->tracks[ti].clips[ci].buf.empty()) {
      const std::string id = *A->sel.begin();
      dropSpec();
      open(id, kModes[fMode][0]);
      return;
    }
    if (!S->findClip(fId, ti, ci)) { close(); return; }
    const int m = A->tool == T::Warp ? 1 : A->tool == T::Pitch ? 2 : fMode == 1 || fMode == 2 ? 0 : fMode;
    if (m != fMode) { setMode(m); return; }
    const song::Clip& c = S->tracks[ti].clips[ci];
    if (A->tallTrack != ti) {
      A->tallTrack = ti;
      A->edited(false);  // rows and view; comes back here once
      return;
    }
    if (fMode == 4) spectral::editorSync(fSpec);
    for (int i = 0; i < 5; ++i) fModeB[i]->setOn(i == fMode);
    fTop->setHidden(false);
    for (int i = 0; i < 5; ++i) if (fRows[i]) fRows[i]->setHidden(i != fMode);
    Value cd = S->clipValue(fId).get("cd");
    fRev->setOn(cd.get("rev").isBool() && cd.get("rev").boolean());
    syncPitch();
    if (fMode == 3) {
      clipfx::ClipJob j = job();
      fSliceOn->setOn(j.sl.on);
      fBy->setText(j.sl.by == "hits" ? "Cut at hits" : j.sl.by == "bars" ? "Every " + std::to_string(j.sl.n) + (j.sl.n == 1 ? " bar" : " bars") : "Grid " + gridName(j.sl.gr));
      const int n = (int)cuts().size();
      if (fSlot >= n) fSlot = -1;
      auto p = clipfx::playOrder(j.sl, n);
      fSRev->setEnabled(fSlot >= 0);
      fSMute->setEnabled(fSlot >= 0);
      fSRev->setOn(fSlot >= 0 && p[fSlot].r);
      fSMute->setOn(fSlot >= 0 && p[fSlot].m);
      fSText->setText(fSlot >= 0 ? "Slice " + std::to_string(fSlot + 1) : std::to_string(n) + (n == 1 ? " slice" : " slices"));
    }
    (void)c;
    A->timeline()->invalidate();
    place();
  }
  // the view moved: the bars and the picture follow the clip
  void place() {
    if (fBusy || fId.empty()) return;
    song::Song* S = songOf(fApp);
    int ti, ci;
    if (!S || !S->findClip(fId, ti, ci) || fTop->hidden()) return;
    const SkRect ar = A->winRect(), tl = A->timeline()->winRect(), r = A->timeline()->clipRect(ti, ci).makeOffset(tl.left(), tl.top());
    const bool two = fMode != 1 && fRows[fMode];
    const float cx = (std::max(r.left(), tl.left()) + std::min(r.right(), tl.right())) / 2, all = kBar * 2 + kGap;
    const bool below = r.bottom() + kGap + all <= tl.bottom() - 4;
    const float y0 = below ? r.bottom() + kGap : std::max(tl.top() + 4 + kBar + kGap, r.top() - kGap - kBar), y1 = below ? y0 + kBar + kGap : y0 - kBar - kGap;
    auto put = [&](Strip* s, float y) {
      const float w = s->want();
      YGNodeStyleSetPosition(s->node(), YGEdgeLeft, std::clamp(cx - w / 2, tl.left() + 4, std::max(tl.left() + 4, tl.right() - w - 4)) - ar.left());
      YGNodeStyleSetPosition(s->node(), YGEdgeTop, y - ar.top());
      s->width(w);
    };
    put(fTop, y0);
    if (two) put(fRows[fMode], y1);
    if (fMode == 4 && fSpec) {
      SkRect b = SkRect::MakeLTRB(r.left(), r.top() + 14, r.right(), r.bottom() - 1), v = b;
      const bool seen = v.intersect(tl) && v.width() > 4 && v.height() > 8;
      if (fOver->hidden() == seen) fOver->setHidden(!seen);
      if (seen) {
        YGNodeStyleSetPosition(fOver->node(), YGEdgeLeft, v.left() - ar.left());
        YGNodeStyleSetPosition(fOver->node(), YGEdgeTop, v.top() - ar.top());
        fOver->width(v.width()).height(v.height());
        const song::Clip& c = S->tracks[ti].clips[ci];
        const double b0 = c.off + (v.left() - b.left()) / A->view().ppb;
        spectral::editorZoom(fSpec, b0, b0 + v.width() / A->view().ppb);
      }
    }
    A->relayout();
  }
  void drawSlices(SkCanvas* cv, const std::string& id, const SkRect& body, float x0, float ppb) {
    if (fMode != 3 || id != fId) return;
    const std::vector<size_t>& C = cuts();
    clipfx::ClipJob j = job();
    const double perBeat = j.spb() * fCutSr;
    for (size_t i = 0; i < C.size(); ++i) {
      const float a = x0 + float(C[i] / perBeat * ppb), b = i + 1 < C.size() ? x0 + float(C[i + 1] / perBeat * ppb) : body.right();
      if (b < 0 || a > cv->getLocalClipBounds().right()) continue;
      if ((int)i == fSlot) cv->drawRect(SkRect::MakeLTRB(a, body.top(), b, body.bottom()), ui::fillP(0x33ffd35a));
      if (i) cv->drawRect(SkRect::MakeXYWH(a - 0.5f, body.top(), 1, body.height()), ui::fillP(0xccffd65a));
    }
  }
  bool press(const std::string& id, double beat, bool body) {
    if (fId != id || fMode != 3 || !body) return false;
    song::Song* S = songOf(fApp);
    int ti, ci;
    if (!S->findClip(id, ti, ci)) return false;
    const double at = (beat - S->tracks[ti].clips[ci].start) * 60.0 / S->bpm;
    const std::vector<size_t>& C = cuts();
    int k = -1;
    for (int i = 0; i < (int)C.size(); ++i) if (C[i] / fCutSr <= at) k = i;
    fSlot = fSlot == k ? -1 : k;
    if (k >= 0) hearSlice(k);
    sync();
    return true;
  }

 private:
  clipfx::ClipFx* fx() const { return clipfx::lastInstalled().lock().get(); }
  clipfx::ClipJob job() const { return clipfx::parseClip(songOf(fApp)->clipValue(fId), songOf(fApp)->bpm); }
  static std::string gridName(double g) { return g >= 4 ? "1 bar" : g >= 2 ? "1/2" : g >= 1 ? "1/4" : g >= 0.5 ? "1/8" : "1/16"; }
  void cmd(const char* id) { fApp.frame().cmds.run(id); }
  void menu(PicPill* b, std::vector<ui::MenuItem> items) {
    const SkRect r = b->winRect();
    if (A->window() && !items.empty()) ui::openMenu(*A->window(), items, {r.left(), r.bottom() + 4});
  }

  void build() {
    fTop = A->add<Strip>();
    for (int i = 0; i < 5; ++i) fModeB[i] = fTop->pill(kModes[i][1], [this, i] { if (i != fMode) setMode(i); }, i == 0 ? "The clip and its commands" : i == 1 ? "Move its hits in time (W)" : i == 2 ? "Retune its notes" : i == 3 ? "Cut it into slices" : "Its spectrum: select and repair sounds");
    fTop->sep();
    fTop->pill("", [this] { close(); }, "Leave the clip editor (Esc)", false, Ic::Close)->danger = true;

    Strip* r = fRows[0] = A->add<Strip>();
    r->pill("Split into stems…", [this] { cmd("audio.splitStems"); }, "Vocals, drums, bass and the rest on tracks of their own");
    fEdit = r->pill("Edit audio", [this] {
      std::vector<ui::MenuItem> items;
      if (auto* F = fx()) F->menuItems(fId, items);
      for (auto& m : items) if (m.label == "Edit audio") { auto kids = m.kids; menu(fEdit, kids); return; }
    }, "Strip silence, slice, bounce, consolidate", true);
    r->pill("Bounce in place…", [this] { openBounce(fApp, {fId}, ""); }, "Write the clip as new audio");
    r->pill("Normalize", [this] { normalize(); }, "The loudest moment to -1 dB (the clip's gain)");
    fRev = r->pill("Reverse", [this] {
      auto* F = fx();
      if (F) clipfx::setCd(F->model(), fId, {{"rev", fRev->on() ? Value() : Value::boolean(true)}}, "Reverse");
    }, "Play it backwards");
    r->pill("Audio Clip device…", [this] { if (auto* F = fx()) F->openPanel(fId); }, "Transpose, fades, gain line, Clip FX");

    r = fRows[2] = A->add<Strip>();
    r->pill("Split", [this] { if (!pitchSplit(fApp, -1)) say("Click a note first; a very short one cannot be split"); }, "Cut the picked note in two, at the playhead or in the middle", false, Ic::Scissors);
    r->pill("Join", [this] { if (!pitchJoin(fApp)) say("Click a note with another one close behind it"); }, "Join the picked note with the next one", false, Ic::Link);
    r->sep();
    fLevel = r->field("Level", 32, 0, -24, 12, "dB", 1, 0.5, "The picked note's level", [this](double v) { if (!fQuiet) pitchField(fApp, "g", v); });
    fForm = r->field("Formant", 48, 0, -12, 12, "st", 1, 0.5, "The picked note's formant: a bigger or smaller voice, same pitch", [this](double v) { if (!fQuiet) pitchField(fApp, "fm", v); });
    fVib = r->field("Vibrato", 44, 100, 0, 300, "%", 0, 5, "The picked note's vibrato: 0 = straight, 100 = as sung", [this](double v) { if (!fQuiet) pitchField(fApp, "vb", v / 100); });
    fNote = r->text(92);

    r = fRows[3] = A->add<Strip>();
    fSliceOn = r->pill("Slice it", [this] { slice("Slice", [](clipfx::SliceSet& s) { s.on = !s.on; }); }, "Play the clip in slices (off = as recorded)");
    fBy = r->pill("Grid 1/4", [this] {
      std::vector<ui::MenuItem> items;
      auto it = [&](const std::string& l, std::function<void(clipfx::SliceSet&)> f) { items.push_back({l, [this, f] { slice("Slice by", [f](clipfx::SliceSet& s) { f(s); s.on = true; }); }}); };
      it("Cut at hits", [](auto& s) { s.by = "hits"; });
      for (double g : {0.25, 0.5, 1.0, 2.0}) it("Grid " + gridName(g), [g](auto& s) { s.by = "grid"; s.gr = g; });
      for (int n : {1, 2, 4}) it("Every " + std::to_string(n) + (n == 1 ? " bar" : " bars"), [n](auto& s) { s.by = "bars"; s.n = n; });
      menu(fBy, items);
    }, "Where the cuts are", true);
    r->pill("Shuffle", [this] {
      slice("Shuffle", [this](clipfx::SliceSet& s) { s.on = true; if (s.amt <= 0) s.amt = 0.5; ++s.seed; s.p = clipfx::shuffled(clipfx::playOrder(s, (int)cuts().size()), s.seed, s.amt); });
    }, "Another order of the slices");
    r->pill("Reset order", [this] { slice("Reset slice order", [](clipfx::SliceSet& s) { s.p.clear(); }); }, "Every slice where it was");
    r->sep();
    fSText = r->text(52);
    fSRev = r->pill("Reverse", [this] { pad([](clipfx::SlicePad& p) { p.r = !p.r; }); }, "The clicked slice backwards");
    fSMute = r->pill("Mute", [this] { pad([](clipfx::SlicePad& p) { p.m = !p.m; }); }, "The clicked slice silent");
    r->sep();
    r->pill("To drum pads", [this] { if (auto* F = fx()) F->toDrumPads(fId); }, "A drum track with a slice on each pad, and a clip that plays them");
    r->pill("To Sampler", [this] { slicesToSampler(fApp, fId); }, "A Sampler track with a slice on each key, and a clip that plays them");

    r = fRows[4] = A->add<Strip>();
    for (auto [k, n] : {std::pair{"time", "Time"}, {"freq", "Frequency"}, {"box", "Box"}, {"harm", "Harmonics"}, {"brush", "Brush"}, {"lasso", "Lasso"}})
      fSpTools.push_back({k, r->pill(n, [this, k = std::string(k)] { spectral::editorSetTool(fSpec, k); }, "Select in the picture with this")});
    r->sep();
    fSpSel.push_back(r->pill("Hear", [this] { spectral::editorHear(fSpec); }, "Only the selected sound"));
    fSpSel.push_back(r->pill("Delete", [this] { if (fSpec) spectral::editorApply(fSpec, spectral::editorDepth(fSpec) >= 60 ? "erase" : "att"); }, "Turn the selected sound down by Depth"));
    fSpSel.push_back(r->pill("Extract", [this] { spectral::editorExtract(fSpec); }, "The selected sound on a new track below"));
    fSpSel.push_back(r->pill("Heal", [this] { spectral::editorApply(fSpec, "heal"); }, "Fill it from the sound around it"));
    r->field("Depth", 36, 40, 6, 60, "dB", 0, 1, "How far Delete turns it down (60 = gone)", [this](double v) { if (fSpec) spectral::editorDepth(fSpec) = v; fDepth = v; });
    r->pill("Window…", [this] { const std::string id = fId; setMode(0); if (auto* m = spectral::installedModel()) spectral::openSpectral(*A->window(), *m, id); }, "The Spectrum window with the list of edits and the repair tools");
  }

  void say(const char* t) { fApp.ui().notify(t, 0); }

  // the clip over 80 % of the width, its row and the bars in view
  void fit() {
    song::Song* S = songOf(fApp);
    int ti, ci;
    if (!S || !S->findClip(fId, ti, ci)) return;
    const song::Clip& c = S->tracks[ti].clips[ci];
    ui::ArrView& v = A->view();
    const float W = A->timelineWidth(), H = A->timeline()->frame().height();
    v.ppb = std::clamp(0.8 * W / std::max(0.01, c.len), 0.5, 400.0);
    v.x0 = std::max(0.0, c.start - 0.1 * W / v.ppb);
    const float top = A->rowTop(ti), need = A->rowHeight(ti) + 2 * (kBar + kGap) + 8;
    if (top < v.y0 || top + need > v.y0 + H) v.y0 = std::max(0.f, top - std::max(0.f, (H - need) / 2));
    A->viewChanged();
  }

  void normalize() {
    song::Song* S = songOf(fApp);
    int ti, ci;
    if (!S->findClip(fId, ti, ci)) return;
    const song::Clip& c = S->tracks[ti].clips[ci];
    auto pk = S->peaks.find(c.buf);
    if (pk == S->peaks.end() || !pk->second.n()) return say("The clip's audio is not ready yet");
    const song::Peaks& P = pk->second;
    const double perBeat = 60.0 / S->bpm * P.sr / P.frames * P.n();
    const int a = std::clamp((int)(c.off * perBeat), 0, P.n() - 1), b = std::clamp((int)std::ceil((c.off + c.len) * perBeat), a + 1, P.n());
    int top = 0;
    for (int i = 2 * a; i < 2 * b; ++i) top = std::max(top, std::abs((int)P.mm[i]));
    if (top < 4) return say("The clip is silent");
    if (S->setClipGain(fId, std::clamp(std::round((-1 - 20 * std::log10(top / 32767.0)) * 10) / 10, -48.0, 24.0))) A->edited(true);
  }

  void syncPitch() {
    const PitchPick& p = pitchPick();
    song::Song* S = songOf(fApp);
    std::vector<PeNote> N;
    if (S && fMode == 2) N = peNotes(S->clipValue(fId));
    const bool on = p.clip == fId && p.note >= 0 && p.note < (int)N.size();
    const PeNote n = on ? N[p.note] : PeNote();
    fQuiet = true;
    fLevel->setValue(n.g);
    fForm->setValue(n.fm);
    fVib->setValue(n.vb * 100);
    fQuiet = false;
    for (ui::NumberField* f : {fLevel, fForm, fVib}) f->setEnabled(on);
    static const char* nm[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const int k = (int)std::lround(n.p + n.d);
    fNote->setText(on ? std::string("Note ") + nm[((k % 12) + 12) % 12] + std::to_string(k / 12 - 1) : N.empty() ? "Finding notes…" : "Click a note");
  }

  // the slices of the clip as it is now (kept until the clip, its cuts or the tempo change)
  const std::vector<size_t>& cuts() {
    clipfx::ClipJob j = job();
    std::string key = j.buf + "|" + std::to_string(j.off) + "|" + std::to_string(j.len) + "|" + j.sl.by + "|" + std::to_string(j.sl.gr) + "|" + std::to_string(j.sl.n) + "|" + std::to_string(j.bpm);
    if (key == fCutKey) return fCuts;
    auto* F = fx();
    auto src = F ? F->model().source(j.buf) : nullptr;
    fCuts.clear();
    if (!src) return fCuts;
    clipfx::Buf u = src->slice((size_t)std::llround(j.off * j.spb() * src->sr), (size_t)std::llround(j.len * j.spb() * src->sr));
    fCutSr = u.sr;
    fCuts = clipfx::sliceCuts(u, j.sl, j.spb());
    fCutKey = key;
    return fCuts;
  }
  void slice(const char* label, const std::function<void(clipfx::SliceSet&)>& f) {
    auto* F = fx();
    if (!F) return;
    clipfx::SliceSet s = job().sl;
    f(s);
    clipfx::setCd(F->model(), fId, {{"sl", clipfx::sliceValue(s)}}, label);
  }
  void pad(const std::function<void(clipfx::SlicePad&)>& f) {
    const int n = (int)cuts().size(), k = fSlot;
    if (k < 0 || k >= n) return;
    slice("Edit a slice", [&](clipfx::SliceSet& s) { s.on = true; s.p = clipfx::playOrder(s, n); f(s.p[k]); });
  }
  void hearSlice(int k) {
    auto* F = fx();
    clipfx::ClipJob j = job();
    auto src = F ? F->model().source(j.buf) : nullptr;
    if (!src || A->playing()) return;
    clipfx::Buf u = src->slice((size_t)std::llround(j.off * j.spb() * src->sr) + fCuts[k], clipfx::sliceLen(fCuts, (size_t)std::llround(j.len * j.spb() * src->sr), k));
    if (!u.frames()) return;
    A->engine().previewStop();
    A->engine().preview(u.ch[0], u.ch.size() > 1 ? u.ch[1] : std::vector<float>(), u.sr);
  }

  void spectral() {
    dropSpec();
    auto* m = spectral::installedModel();
    if (!m) return;
    fSpec = spectral::embedSpectral(fOver, *m, fId, [this] { syncSpec(); });
    fSpView = spectral::editorView(fSpec);
    fSpView->grow();
    spectral::editorDepth(fSpec) = fDepth;
    fOver->setHidden(false);
    syncSpec();
  }
  void syncSpec() {
    if (!fSpec) return;
    for (auto& [k, b] : fSpTools) b->setOn(spectral::editorTool(fSpec) == k);
    for (PicPill* b : fSpSel) b->setEnabled(spectral::editorHasSelection(fSpec));
  }
  void dropSpec() {
    if (!fSpec) return;
    fSpec = nullptr;
    fOver->removeChild(fSpView);
    fSpView = nullptr;
    fOver->setHidden(true);
  }

  AppCore& fApp;
  ui::ArrangeScreen* A;
  std::string fId;
  int fMode = 0, fSlot = -1;
  bool fBusy = false, fQuiet = false;
  double fX0 = 0, fPpb = 12, fDepth = 40;
  float fY0 = 0;
  ui::View *fOver = nullptr, *fSpView = nullptr;
  Strip* fTop = nullptr;
  Strip* fRows[5] = {};
  PicPill* fModeB[5] = {};
  PicPill *fEdit = nullptr, *fRev = nullptr, *fSliceOn = nullptr, *fBy = nullptr, *fSRev = nullptr, *fSMute = nullptr;
  ui::NumberField *fLevel = nullptr, *fForm = nullptr, *fVib = nullptr;
  ui::Label *fNote = nullptr, *fSText = nullptr;
  std::vector<std::pair<std::string, PicPill*>> fSpTools;
  std::vector<PicPill*> fSpSel;
  spectral::SpectralEditor* fSpec = nullptr;
  std::string fCutKey;
  std::vector<size_t> fCuts;
  double fCutSr = 48000;
};
std::weak_ptr<ClipEditor> gEd;
}  // namespace

bool openClipEdit(AppCore&, const std::string& id, const std::string& mode) { auto e = gEd.lock(); return e && e->open(id, mode); }
std::string clipEditMode() { auto e = gEd.lock(); return e ? e->mode() : ""; }
void closeClipEdit() { if (auto e = gEd.lock()) e->close(); }

// ---------------------------------------------------------------- To Sampler
bool newSampler(AppCore& app, const std::vector<Zone>& zones, int srcTrack, const std::string& name, const Value& clips) {
  song::Song* S = songOf(app);
  if (!S || zones.empty()) return false;
  const size_t steps = S->store().undoSteps().size();
  int t = cmds::addInstrumentTrack(app, "sampler");
  if (t < 0) return false;
  std::vector<Value> Z;
  for (const Zone& z : zones) {
    fm::ObjBuilder o;
    o.set(fm::key("f"), Value::str(z.buf));
    o.set(fm::key("lo"), Value::num(z.lo));
    o.set(fm::key("hi"), Value::num(z.hi));
    o.set(fm::key("root"), Value::num(z.root));
    o.set(fm::key("vlo"), Value::num(0));
    o.set(fm::key("vhi"), Value::num(127));
    o.set(fm::key("name"), Value::str(z.name));
    Z.push_back(o.build());
  }
  S->editTrack(t, "To Sampler", [&](Value& v) {
    v = fm::objWith(v, fm::key("name"), Value::str(name));
    v = fm::objWith(v, fm::key("inst"), fm::objWith(v.get("inst"), fm::key("npz"), fm::makeArr(std::move(Z))));
    if (clips.isArr()) v = fm::objWith(v, fm::key("clips"), clips);
    return true;
  });
  const std::string id = S->tracks[t].id;
  if (srcTrack >= 0 && srcTrack < t - 1) S->moveTrack(t, srcTrack + 1, S->tracks[srcTrack].grp);
  S->squashSince(steps, "To Sampler");
  ensureZoneFiles(*S);
  app.arrangement()->edited(true);
  app.arrangement()->selectTrack(S->trackIndex(id));
  return true;
}

bool slicesToSampler(AppCore& app, const std::string& clipId) {
  song::Song* S = songOf(app);
  auto F = clipfx::lastInstalled().lock();
  int ti, ci;
  if (!S || !F || !S->findClip(clipId, ti, ci)) return false;
  clipfx::ClipJob j = clipfx::parseClip(S->clipValue(clipId), S->bpm);
  auto src = F->model().source(j.buf);
  if (!src) { app.ui().notify("This clip's audio is not ready yet", 2); return false; }
  clipfx::Buf u = src->slice((size_t)std::llround(j.off * j.spb() * src->sr), (size_t)std::llround(j.len * j.spb() * src->sr));
  std::vector<size_t> cuts = clipfx::sliceCuts(u, j.sl, j.spb());
  std::vector<Zone> Z;
  std::string err;
  for (int i = 0; i < (int)cuts.size(); ++i) {  // each slice its own sound, one key each from C1 up
    clipfx::Buf s = u.slice(cuts[i], clipfx::sliceLen(cuts, u.frames(), i));
    const std::string b = S->addAudio(s.ch[0], s.ch.size() > 1 ? s.ch[1] : std::vector<float>(), s.sr, err);
    if (b.empty()) { app.ui().notify("Could not add the slices: " + err, 3); return false; }
    Z.push_back({"Slice " + std::to_string(i + 1), b, 36 + i, 36 + i, 36 + i});
  }
  Value clips = clipfx::drumPadsTrack(j, cuts, u.frames(), u.sr, F->model().trackColor(clipId), clipfx::kMaxSlices).get("clips");
  const std::string name = (j.name.empty() ? S->tracks[ti].name : j.name) + " slices";
  if (!newSampler(app, Z, ti, name, clips)) return false;
  app.ui().notify("Sampler with " + std::to_string(Z.size()) + " slices, one on each key from C1, and a clip that plays them", 1);
  return true;
}

void installClipEdit(AppCore& app) {
  ui::ArrangeScreen* A = app.arrangement();
  auto e = std::make_shared<ClipEditor>(app);
  gEd = e;
  AppCore* ap = &app;
  A->onOpenAudioClip = [e](const std::string& id) { return e->open(id, ""); };
  A->onEditSync = [e] { e->sync(); };
  A->onEditPlace = [e] { e->place(); };
  A->onEscape = [e] { if (e->clip().empty()) return false; e->close(); return true; };
  A->onClipPress = [e](const std::string& id, double beat, bool body) { return e->press(id, beat, body); };
  onPitchPick() = [w = std::weak_ptr<ClipEditor>(e)] { if (auto s = w.lock()) s->sync(); };
  auto decor = A->clipDecor;
  A->clipDecor = [e, decor](SkCanvas* c, const std::string& id, const SkRect& body, float x0, float ppb) {
    if (decor) decor(c, id, body, x0, ppb);
    e->drawSlices(c, id, body, x0, ppb);
  };
  auto menu = A->clipMenuExtra;
  A->clipMenuExtra = [ap, menu](const std::string& id, std::vector<ui::MenuItem>& items) {
    song::Song* S = songOf(*ap);
    int ti, ci;
    if (S && S->findClip(id, ti, ci) && !S->tracks[ti].clips[ci].midi) {
      ui::MenuItem m{"Edit in place", nullptr};
      for (auto& k : kModes) m.kids.push_back({k[1], [ap, id, mode = std::string(k[0])] { openClipEdit(*ap, id, mode); }});
      items.push_back(m);
    }
    if (menu) menu(id, items);
  };
  A->onToSampler = [ap](const std::string& name, const std::string& buf) {
    return newSampler(*ap, {{name, buf, 0, 127, 60}}, ap->arrangement()->selTrack, name, Value());
  };
  if (auto F = clipfx::lastInstalled().lock()) F->onSampler = [ap](const std::string& id) { slicesToSampler(*ap, id); };
}

}  // namespace fn::rest
