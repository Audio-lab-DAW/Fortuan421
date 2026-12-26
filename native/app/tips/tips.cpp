// Fortuan Native: Tips, the list (see stage.h). One entry per function: its words, its keys, and what the hand does on the
// demo song. A new function gets its tip here, in the same change that adds it; tests/tips_test.cpp plays every one of them and
// asks its proof.
#include <algorithm>
#include <cmath>
#include <utility>

#include "arrange/auto_bend.h"
#include "arrange/auto_editor.h"
#include "arrange/quick.h"
#include "arrange/range_box.h"
#include "arrange/lane_hand.h"
#include "arrange/live_row.h"
#include "arrange/live_stage.h"
#include "arrange/notes_mark.h"
#include "arrange/rename_many.h"
#include "arrange/places.h"
#include "arrange/sections.h"
#include "arrange/takes.h"
#include "devices/catalog.h"
#include "devices/dev_mods.h"
#include "devices/corner.h"
#include "devices/dock.h"
#include "devices/quick_add.h"
#include "devices/sigil.h"
#include "devices/song_link.h"
#include "mixer/mixer.h"
#include "pianoroll/note_bars.h"
#include "core/ui/type_value.h"
#include "pianoroll/piano_roll.h"
#include "rest/groove_window.h"
#include "rest/key_voice_windows.h"
#include "song/shape.h"
#include "song/song.h"
#include "song/song_key.h"
#include "tips/demo_song.h"
#include "tips/stage.h"
#include "timing/windows.h"

namespace fn::tips {
namespace {

SkPoint inWin(const ui::View* v, float x, float y) { const SkRect w = v->winRect(); const float k = v->winScale(); return {w.left() + x * k, w.top() + y * k}; }

// a place in clip `ci` of a track: fx, fy = 0 .. 1 of it, dx, dy = points beside that
At clip(int t, int ci, float fx, float fy, float dx = 0, float dy = 0) {
  return [=](Screen& A) {
    if (ci >= (int)A.song()->tracks[(size_t)t].clips.size()) return A.window()->pointerPos();
    const SkRect r = A.timeline()->clipRect(t, ci); 
    return inWin(A.timeline(), r.left() + r.width() * fx + dx, r.top() + r.height() * fy + dy);
  };
}
// from where the hand is now: so far in beats and tracks
At by(double beats, float rows) {
  return [=](Screen& A) { const SkPoint p = A.window()->pointerPos(); return SkPoint{p.x() + float(beats * A.view().ppb), p.y() + rows * A.rowHeight(0)}; };
}
At moved(float dx, float dy) { return [=](Screen& A) { const SkPoint p = A.window()->pointerPos(); return SkPoint{p.x() + dx, p.y() + dy}; }; }
At button(int t, int b) { return [=](Screen& A) { const SkRect r = A.headers()->buttonRect(t, b); return inWin(A.headers(), r.centerX(), r.centerY()); }; }
At volume(int t, float f) { return [=](Screen& A) { const SkRect r = A.headers()->volRect(t); return inWin(A.headers(), r.left() + r.width() * f, r.centerY()); }; }
At panAt(int t, double at) { return [=](Screen& A) { const SkRect r = A.headers()->panRect(t); return inWin(A.headers(), ui::SplitPan::spot(r, at), r.centerY()); }; }
At header(int t) { return [=](Screen& A) { return inWin(A.headers(), 70, A.rowTop(t) - A.view().y0 + 14); }; }

At version(int t, int i) {
  return [=](Screen& A) { const auto v = A.headers()->versionRects(t); if (v.chip.empty()) return A.window()->pointerPos(); const SkRect r = v.chip[v.one ? 0 : (size_t)i]; return inWin(A.headers(), r.centerX(), r.centerY()); };
}
// ---- a volume lane under a track, with a curve; places on it by beat and value
void curve(Screen& A, int t, std::vector<std::pair<double, double>> v) {
  song::Song* S = A.song();
  const std::string pid = "t:" + S->tracks[(size_t)t].id + ":vol";
  std::vector<song::Pt> p;
  for (auto [b, y] : v) { song::Pt q; q.b = b; q.v = y; p.push_back(q); }
  S->setLanes(t, {"p:" + pid});
  S->setPoints(t, "p:" + pid, "", p, false, "Curve");
  A.view().laneH = 96;
  A.edited(false);
  A.autoChanged();
}
const std::vector<song::Pt>& curveOf(Screen& A, int t) { return A.song()->pauto["t:" + A.song()->tracks[(size_t)t].id + ":vol"]; }
At onLane(int t, double beat, double v) {
  return [=](Screen& A) {
    const float top = A.laneTop(t, 0) - A.view().y0;
    return inWin(A.timeline(), float((beat - A.view().x0) * A.view().ppb), ui::LaneHand::yOf(v, top, A.view().laneH, true));
  };
}
// the Automation editor: a part of its range on the bar over the lane, and of its Bend band
At onEdRange(float fx, float dx = 0) {
  return [=](Screen& A) { ui::AutoEditor* E = A.autoEd; return E ? inWin(E, E->laneX(E->r0 + (E->r1 - E->r0) * fx) + dx, ui::AutoEditor::kStrip / 2) : A.window()->pointerPos(); };
}
At onBend(float fx) {
  return [=](Screen& A) { ui::AutoEditor* E = A.autoEd; return E ? inWin(E->band(), E->laneX(E->r0 + (E->r1 - E->r0) * fx), ui::BendBand::kH / 2) : A.window()->pointerPos(); };
}
// the trim of a lane: its fader in the header, the trim line at a beat, the grip beside the playhead
At onTrim(int t, float fx) { return [=](Screen& A) { const SkRect r = A.headers()->trimRect(t, 0); return inWin(A.headers(), r.left() + r.width() * fx, r.centerY()); }; }
At onTrimLine(int t, double beat) {
  return [=](Screen& A) {
    const std::string pid = "t:" + A.song()->tracks[(size_t)t].id + ":vol";
    const float top = A.laneTop(t, 0) - A.view().y0;
    return inWin(A.timeline(), float((beat - A.view().x0) * A.view().ppb), A.timeline()->hand().trimY(A.timeline()->hand().trimAt(pid).at(beat), pid, top, A.view().laneH));
  };
}
double trimOf(Screen& A, int t) { return A.timeline()->hand().trimAt("t:" + A.song()->tracks[(size_t)t].id + ":vol").level; }
At onRange(float fx, float fy, float dx = 0) { return [=](Screen& A) { const SkRect r = A.rangeRect(); return inWin(A.timeline(), r.left() + r.width() * fx + dx, r.top() + r.height() * fy); }; }
At onHandle(float fx, float fy) { return [=](Screen& A) { const SkRect r = A.box()->at(); return inWin(A.timeline(), r.left() + r.width() * fx, r.top() + r.height() * fy); }; }
At onStrip(double beat) { return [=](Screen& A) { return inWin(A.timeline(), float((beat - A.view().x0) * A.view().ppb), 3); }; }
void marquee(Screen& A) { A.setTool(Screen::Tool::Marquee); }
At onBox(float fx, float fy) { return [=](Screen& A) { const SkRect r = A.timeline()->hand().boxRect(); return inWin(A.timeline(), r.left() + r.width() * fx, r.top() + r.height() * fy); }; }

// a note of the clip that is open in the note editor
At note(int i, float fx, float dx = 0) {
  return [=](Screen& A) {
    ui::PianoRoll* P = A.pianoRoll();
    if (i >= (int)P->notes.size()) return A.window()->pointerPos();
    const SkRect r = P->canvas()->noteRect(P->notes[(size_t)i]);
    return inWin(P->canvas(), r.left() + r.width() * fx + dx, r.centerY());
  };
}
At noteUp(float rows, double beats) {
  return [=](Screen& A) { const SkPoint p = A.window()->pointerPos(); const ui::PrCanvas* C = A.pianoRoll()->canvas(); return SkPoint{p.x() + float(beats * C->ppb), p.y() - rows * C->rowH}; };
}
// a button or a menu's entry by its words: the menu in front first, then the rest of the window
const ui::View* wordsIn(const ui::View* v, const std::string& w) {
  if (v->hidden()) return nullptr;
  const std::string d = v->describe();
  if (d.rfind(w, 0) == 0 && (d.size() == w.size() || d[w.size()] == '.' || d[w.size()] == ':') && v->bounds().width() > 4 && v->bounds().height() < 100) return v;
  for (auto& k : v->children()) if (const ui::View* f = wordsIn(k.get(), w)) return f;
  return nullptr;
}
At words(const char* w) {
  return [=](Screen& A) {
    std::vector<ui::View*> in = A.window()->layers();
    std::reverse(in.begin(), in.end());
    if (A.pianoRoll()->isOpen()) in.push_back(A.pianoRoll()->boxes());
    in.push_back(&A);
    for (const ui::View* l : in) if (const ui::View* v = wordsIn(l, w)) { const SkRect r = v->bounds(); return inWin(v, r.width() / 2, r.height() / 2); }
    return A.window()->pointerPos();
  };
}
At onRuler(double beat, float y = 8) {
  return [=](Screen& A) { return inWin(A.ruler(), float((beat - A.view().x0) * A.view().ppb), y); };
}
At rangeEdge(float fy) { return [=](Screen& A) { const SkRect r = A.rangeRect(); return inWin(A.timeline(), r.right(), r.top() + r.height() * fy); }; }
At strip(int t, SkRect (ui::MixerStrip::*part)() const) {
  return [=](Screen& A) { const ui::MixerStrip* m = A.mixer()->strips()[(size_t)t]; const SkRect r = (m->*part)(); return inWin(m, r.centerX(), r.centerY()); };
}

const song::Clip& clipOf(Screen& A, int t, int ci) { return A.song()->tracks[(size_t)t].clips[(size_t)ci]; }
size_t clips(Screen& A, int t) { return A.song()->tracks[(size_t)t].clips.size(); }
bool is(double a, double b) { return std::fabs(a - b) < 1e-3; }
void pick(Screen& A, std::vector<std::pair<int, int>> v) {
  std::vector<std::string> ids;
  for (auto [t, c] : v) ids.push_back(clipOf(A, t, c).id);
  A.select(ids, false);
}

// the real devices of a track, along the bottom of the stage
dev::DevicesDock* gDevices = nullptr;
dev::DevicesDock* devicesOf(Screen& A) { return gDevices && ui::View::alive(gDevices) && gDevices->window() == A.window() ? gDevices : nullptr; }
void openDevices(Screen& A, int t, const std::function<void(dev::DevicesDock&)>& tie = {}) {
  struct Ground : ui::View { void paint(SkCanvas* c, const ui::Ctx& x) override { SkPaint p; p.setColor(x.th.bg); c->drawRect(bounds(), p); } };
  auto g = std::make_unique<Ground>();
  const SkSize w = A.window()->size();
  const float h = 250;
  g->width(w.width()).height(h);
  dev::DevicesDock* D = gDevices = g->add<dev::DevicesDock>();
  A.window()->openLayer(std::move(g), {0, w.height() - h}, false, false);
  if (tie) tie(*D);
  D->setTracks(dev::tracksAndMaster(A.song()->value()));
  D->setTrack(t);
}
// the drums' devices, tied to the song as in the app
void openTied(Screen& A) {
  auto again = [&A] { if (dev::DevicesDock* D = devicesOf(A)) D->setTracks(dev::tracksAndMaster(A.song()->value())); };
  A.onSongChanged = again;
  openDevices(A, kDrums, [&A, again](dev::DevicesDock& D) {
    D.viewValue = [&A](const char* k) { return A.song()->viewValue(k); };
    D.setViewValue = [&A](const char* k, fm::Value x) { A.song()->setViewValue(k, std::move(x)); };
    D.mods = [&A, again](int t, fm::Value x, bool done) { A.modsEdited(t, std::move(x), done); if (done) again(); };
    D.write = [&A, again](int t, const char* k, fm::Value x, bool reload) { if (A.song()->setTrackDevices(t, k, std::move(x), false)) { A.edited(reload); again(); } };
    D.seconds = [&A](double b) { return A.song()->tempo.secOf(b); };
    D.look = [&A](const std::string& pid) {
      const auto k = A.knobLook(pid);
      ui::DialLook l;
      l.lane = k.lane; l.on = k.on; l.v = (float)k.v;
      l.mod = k.mod.any; l.lo = (float)k.mod.lo; l.hi = (float)k.mod.hi; l.live = k.mod.live; l.now = (float)k.mod.now;
      l.shown = k.mod.shown; l.wave = k.mod.wave;
      for (int i = 0; i < ui::DialLook::kWave; ++i) l.w[i] = k.mod.w[i];
      l.color = ui::pageC(0xff4cc9f0);
      return l;
    };
  });
}
// the drums' Drive with these modulators, the first one open; the real devices write into the song as in the app
void openModulators(Screen& A, std::initializer_list<const char*> types) {
  song::Song* S = A.song();
  if (const dev::DeviceDef* d = dev::Catalog::get().fx("drive")) S->addFx(kDrums, dev::newFx(*d, "tips-fx"));
  std::vector<fm::Value> m;
  for (const char* t : types) m.push_back(fm::objWith(dev::ModulatorsView::modNew(t, "tips-fx"), fm::key("id"), fm::Value::str("tips-m" + std::to_string(m.size() + 1))));
  S->setTrackDevices(kDrums, "mods", fm::makeArr(std::move(m)), false);
  A.edited(false);
  fm::ObjBuilder v;
  v.set(fm::key("open"), fm::Value::boolean(true));
  v.set(fm::key("ed"), fm::Value::str("tips-m1"));
  S->setViewValue("devMods", fm::objWith(fm::emptyObj(), fm::key(S->tracks[kDrums].id + "/tips-fx"), v.build()));
  openTied(A);
}
dev::ModulatorsView* openMod(Screen& A) {
  dev::DevicesDock* D = devicesOf(A);
  dev::DevicePanel* p = D ? D->chain()->panel("tips-fx") : nullptr;
  return p && p->modsColumn() ? p->modsColumn()->controls() : nullptr;
}
fm::Value modOf(Screen& A, size_t i) { return A.song()->trackValue(kDrums).get("mods").at(i); }
At modDial(const char* key) {
  return [=](Screen& A) { dev::ModulatorsView* M = openMod(A); const ui::View* d = M ? M->dial(key) : nullptr; return d ? d->winRect().center() : A.window()->pointerPos(); };
}
// a control by the beginning of its help line, inside the view of that name ("" = anywhere)
const ui::View* hinted(const ui::View* v, const std::string& in, const std::string& tip, bool inside) {
  if (v->hidden()) return nullptr;
  inside = inside || in.empty() || v->describe() == in;
  if (inside && v->tip.rfind(tip, 0) == 0 && v->bounds().width() > 4) return v;
  for (auto& k : v->children()) if (const ui::View* f = hinted(k.get(), in, tip, inside)) return f;
  return nullptr;
}
At control(const char* in, const char* tip) {
  return [=](Screen& A) { for (ui::View* l : A.window()->layers()) if (const ui::View* v = hinted(l, in, tip, false)) return v->winRect().center(); return A.window()->pointerPos(); };
}
// a place in the Sigil's picture, -1 .. 1 both ways
At inSigil(double x, double y) {
  return [=](Screen& A) { dev::ModulatorsView* M = openMod(A); return M && M->sigil() ? [&] { const SkPoint p = M->sigil()->toView(x, y); return inWin(M->sigil(), p.x(), p.y()); }() : A.window()->pointerPos(); };
}
At section(int i) { return [=](Screen& A) { const SkRect r = A.sectionRow->sectionRect(i); return inWin(A.sectionRow, r.centerX(), r.centerY()); }; }

// the real Groove window, under a bass with a swing and chords on the straight grid; only these two tracks are there
constexpr int kLoose = 0, kStraight = 1;
rest::GrooveSheet* gGrooves = nullptr;
void openGrooves(Screen& A) {
  song::Song* S = A.song();
  for (int t = kGuitar; t >= 0; --t) S->deleteTrack(t);
  std::vector<song::Song::ENote> bass, chords;
  auto note = [](double s, double l, int p, double v) { song::Song::ENote n; n.s = s; n.l = l; n.p = p; n.v = v; return n; };
  for (int k = 0; k < 16; ++k) {
    const double late = k % 2 ? 0.11 : k % 4 == 2 ? 0.03 : 0;
    bass.push_back(note(k * 0.5 + late, 0.34, k % 8 == 7 ? 45 : k < 8 ? 33 : 29, k % 2 ? 0.5 : 0.95));
    for (int p : {57, 60, 64}) chords.push_back(note(k * 0.5, 0.3, p, 0.8));
  }
  const std::string was = clipOf(A, kStraight, 0).id;
  S->deleteClips({was});
  S->addMidiClip(kStraight, 0, 8);  // both from the start: their left ends stay in sight beside the window
  S->setClipNotes(clipOf(A, kLoose, 0).id, bass, false);
  S->setClipNotes(clipOf(A, kStraight, 0).id, chords, false);
  A.edited(false);
  A.view().ppb = 40;
  A.setTrackScale(0.65f);
  A.viewChanged();
  auto w = rest::grooveWindow({&A, {}, {}});
  gGrooves = w.get();
  A.window()->openLayer(std::move(w), {290, 196}, false, false);
  A.onSelection = A.onSongChanged = [&A] { if (gGrooves && ui::View::alive(gGrooves) && gGrooves->window() == A.window()) gGrooves->refresh(); };
}

// one track with a recording that was played freely, and the real window that finds its beats
void openFollow(Screen& A) {
  song::Song* S = A.song();
  const std::string free = freeDrums(*S);
  for (int t = kChords; t > kDrums; --t) S->deleteTrack(t);
  std::vector<std::string> old;
  for (const song::Clip& c : S->tracks[kDrums].clips) old.push_back(c.id);
  S->deleteClips(old);
  if (!free.empty()) S->addAudioClip(kDrums, free, 0, "Drums, played freely");
  A.edited(false);
  A.view().ppb = 44;
  A.setTrackScale(1.4f);
  A.viewChanged();
  if (clips(A, kDrums)) if (auto w = timing::followWindow(&A, clipOf(A, kDrums, 0).id)) A.window()->openLayer(std::move(w), {250, 200}, false, false);
}
// the vocal and the same words sung a second time under it, and the real window that lines them up
void openLineUp(Screen& A) {
  song::Song* S = A.song();
  const std::string second = secondVocal(*S);
  std::vector<std::string> old;
  for (int t : {kVocal, kGuitar}) for (const song::Clip& c : S->tracks[(size_t)t].clips) if (t == kGuitar || c.start > 3) old.push_back(c.id);
  S->deleteClips(old);
  if (!second.empty()) S->addAudioClip(kGuitar, second, 2, "Second voice");
  S->renameTrack(kGuitar, "Second voice");
  for (int t : {kChords, kBass, kDrums}) S->deleteTrack(t);
  A.edited(false);
  A.view().ppb = 52;
  A.viewChanged();
  if (S->tracks.size() == 2 && clips(A, 1)) if (auto w = timing::lineUpWindow(&A, clipOf(A, 1, 0).id)) A.window()->openLayer(std::move(w), {250, 210}, false, false);
}

// the vocal, recorded three times over the same place: a lane per take
void threeTakes(Screen& A) {
  song::Song* S = A.song();
  const std::string later = clipOf(A, kVocal, 1).id;
  S->deleteClips({later});
  for (int n : {1, 2}) {
    const std::string buf = sungAgain(*S, n);
    if (!buf.empty()) takes::recorded(*S, kVocal, S->addAudioClip(kVocal, buf, 2, "Vocal"), false, 0, 0, "Record");
  }
  A.edited(false);
  A.view().ppb = 34;
  A.viewChanged();
}
// a small melody in the note editor, all of it selected
const int kMelody[8] = {45, 48, 52, 55, 57, 55, 52, 48};
void openMelody(Screen& A) {
  std::vector<song::Song::ENote> m;
  for (int k = 0; k < 8; ++k) { song::Song::ENote n; n.s = k; n.l = 0.7; n.p = kMelody[k]; n.v = 0.85; m.push_back(n); }
  A.song()->setClipNotes(clipOf(A, kBass, 0).id, m, false);
  A.edited(false);
  A.openPianoRoll(clipOf(A, kBass, 0).id);
  A.pianoRoll()->selectAll();
}
At curveDot(float dx, float dy) {
  return [=](Screen& A) { const ui::PrCanvas* C = A.pianoRoll()->canvas(); const SkPoint d = C->curveDot(); return inWin(C, d.x() + dx, d.y() + dy); };
}
// ---- Live: a song of two parts; its Stage window under the first tracks, with their faders in sight
void twoParts(Screen& A) {
  song::Song* S = A.song();
  S->addSection("Verse", 0, 8);
  S->addSection("Chorus", 8, 8);
  S->nameParts();
  A.edited(false);
}
int partNow(Screen& A) { return A.song()->partById(A.livePlay().part()); }
void launch(Screen& A, int part) { A.livePlay().launch(A.song()->sections[(size_t)part].id, A.beatNow()); }
std::string knob(Screen& A, int t, const char* k) { return "t:" + A.song()->tracks[(size_t)t].id + ":" + k; }
void onStage(Screen& A) {
  twoParts(A);
  A.livePlay().setOn(true, 0);
  if (ui::LiveStage* W = ui::openStage(&A)) {
    const SkSize w = A.window()->size();
    W->setSize(ui::LiveStage::kMinW, ui::LiveStage::kMinH);
    A.window()->standLayer(W, {(w.width() - ui::LiveStage::kMinW) / 2, w.height() - ui::LiveStage::kMinH - 6}, false);
  }
}
// a place in one of the Stage window's views
At stagePart(const ui::View* (*of)(const ui::LiveStage&), float fx, float fy) {
  return [=](Screen& A) {
    const ui::LiveStage* W = ui::stageOf(&A);
    if (!W) return A.window()->pointerPos();
    const ui::View* v = of(*W);
    return inWin(v, v->bounds().width() * fx, v->bounds().height() * fy);
  };
}

// types into the field that has the keyboard, letter by letter
void type(Act& a, const char* t) {
  for (const char* c = t; *c; ++c) a.run([l = std::string(1, *c)](Screen& A) { A.window()->text({l}); }).wait(0.12);
}
At noteMark(int t, int ci) {
  return [=](Screen& A) { const SkRect r = ui::NoteMarks::clipMark(A.timeline()->clipRect(t, ci)); return inWin(A.timeline(), r.centerX(), r.centerY()); };
}
void enter(Screen& A) { KeyEvent e; e.key = Key::Enter; A.window()->key(e); }

bool gHeard = false;  // clip.listen: it was the only one while it was held
const SkSize kStage{980, 700}, kTall{1020, 680}, kDevices{960, 520}, kWide{820, 480}, kMid{680, 400}, kSmall{560, 330};
constexpr uint32_t P = kPrimary;
#if defined(__APPLE__)
constexpr Key kDelete = Key::Backspace;  // the key that says delete on a Mac
#else
constexpr Key kDelete = Key::Delete;
#endif

}  // namespace

const std::vector<Tip>& all() {
  static const std::vector<Tip> T = {
      // ---- clips
      {"clip.copy", "Clips", "Copy a clip by dragging it", "Hold Shift and drag a clip: the first one stays, a copy goes along.",
       {{kShift}, {0, Key::Unknown, "drag a clip"}}, kMid, [](Screen& A) { A.view().ppb = 12; },
       [](Act& a) { a.to(clip(kGuitar, 0, 0.4f, 0.6f)).hold(kShift).drag(by(16, 0)).hold(0); },
       [](Screen& A) { return clips(A, kGuitar) == 3; }},
      {"clip.linked", "Clips", "Make a linked copy", "A linked copy follows the first clip: change the notes in one and all of them change.",
       {{kShift}, {P}, {0, Key::Unknown, "drag a clip"}}, kMid, [](Screen& A) { A.view().ppb = 12; },
       [](Act& a) { a.to(clip(kBass, 0, 0.4f, 0.6f)).hold(kShift | P).drag(by(24, 0)).hold(0); },
       [](Screen& A) { return clips(A, kBass) == 3; }},
      {"clip.repeat", "Clips", "Repeat a clip", "Drag an upper corner of a clip outwards: it plays again and again, as far as you pull.",
       {{0, Key::Unknown, "drag an upper corner"}}, kMid, [](Screen& A) { A.view().ppb = 12; },
       [](Act& a) { a.to(clip(kBass, 1, 0.6f, 0.5f)).to(clip(kBass, 1, 1, 0, -4, 4)).drag(by(12, 0), 1.8); },
       [](Screen& A) { return !A.song()->undoLabel().empty() && A.song()->history().undoSteps().size() > demoSteps(); }},
      {"clip.stretch", "Clips", "Stretch a clip", "Hold Shift and drag an edge: everything in the clip gets slower or faster with it, sound and notes.",
       {{kShift}, {0, Key::Unknown, "drag an edge"}}, kMid, {},
       [](Act& a) { a.to(clip(kGuitar, 1, 1, 0.75f, -3)).hold(kShift).drag(by(8, 0), 1.8).hold(0); },
       [](Screen& A) { return is(clipOf(A, kGuitar, 1).len, 16); }},
      {"clip.slip", "Clips", "Slip what is in a clip", "The clip stays where it is, and the sound or the notes in it move left or right.",
       {{kShift}, {kAlt}, {0, Key::Unknown, "drag on a clip"}}, kMid, {},
       [](Act& a) { a.to(clip(kBass, 0, 0.6f, 0.6f)).hold(kShift | kAlt).drag(by(-3, 0), 1.8).hold(0); },
       [](Screen& A) { return is(clipOf(A, kBass, 0).start, 0) && A.song()->history().undoSteps().size() > demoSteps(); }},
      {"clip.cut", "Clips", "Cut with one click", "Hold {Alt} and click on a clip: it is cut there, without the scissors.",
       {{kAlt}, {0, Key::Unknown, "click on a clip"}}, kMid, {},
       [](Act& a) { a.to(clip(kVocal, 0, 0.5f, 0.6f)).hold(kAlt).down().up().wait(0.3).hold(0); },
       [](Screen& A) { return clips(A, kVocal) == 3; }},
      {"clip.join", "Clips", "Join clips and fill the gaps", "Clips with room between them become one clip, with empty space or silence where there was nothing.",
       {{P}, {0, Key::J}}, kMid, {},
       [](Act& a) {
         a.click(clip(kBass, 0, 0.4f, 0.6f)).hold(P).click(clip(kBass, 1, 0.4f, 0.6f)).hold(0).wait(0.3)
             .key(Key::J, P, [](Screen& A) { A.glueSelection(); });
       },
       [](Screen& A) { return clips(A, kBass) == 1; }, "clip.glue"},
      {"clip.chop", "Clips", "Chop a clip into equal pieces", "Hold {Mod} and E, then press Up: 2, 3, 4, 6, 8 pieces. Down for fewer, let go when it is right.",
       {{P}, {0, Key::E}, {0, Key::Up}}, kMid, {},
       [](Act& a) {
         a.click(clip(kGuitar, 0, 0.5f, 0.6f)).wait(0.2).keep(Key::E, P, [](Screen& A) { A.song()->openChop({clipOf(A, kGuitar, 0).id}, A.chop); });
         for (int n : {2, 3, 4}) a.key(Key::Up, P, [n](Screen& A) { A.song()->chopClips(A.chop, n, true); A.chopN = n; A.liveEdited(); }).wait(0.35);
         a.let([](Screen& A) { A.song()->endGesture(); A.chop = {}; A.chopN = 0; A.edited(true); });
       },
       [](Screen& A) { return clips(A, kGuitar) == 5 && is(clipOf(A, kGuitar, 0).len, 2); }},
      {"clip.paint", "Clips", "Paint copies of a clip", "Take the Pencil and drag from a clip: copies follow one after another. On an empty instrument track it draws a new clip.",
       {{0, Key::B}, {0, Key::Unknown, "drag from a clip"}}, kMid, {},
       [](Act& a) { a.key(Key::B, 0, [](Screen& A) { A.setTool(Screen::Tool::Pencil); }).to(clip(kBass, 1, 0.5f, 0.6f)).drag(clip(kBass, 1, 1.5f, 0.6f), 1.5); },
       [](Screen& A) { return clips(A, kBass) == 3 && is(clipOf(A, kBass, 2).start, 20); }},
      {"clip.listen", "Clips", "Hear only one clip", "Hold Y and press a clip: it plays alone from there. Let go and everything is as before.",
       {{0, Key::Y}, {0, Key::Unknown, "press on a clip"}}, kMid, {},
       [](Act& a) {
         a.to(clip(kVocal, 0, 0.2f, 0.6f)).keep(Key::Y, 0, [](Screen& A) { A.setTool(Screen::Tool::Listen); }).down().wait(1.6);
         a.run([](Screen& A) { gHeard = !A.hearing().id.empty() && A.hearing().id == clipOf(A, kVocal, 0).id; }).up().let([](Screen& A) { A.setTool(Screen::Tool::Pointer); });
       },
       [](Screen& A) { return std::exchange(gHeard, false) && A.hearing().id.empty() && A.tool == Screen::Tool::Pointer; }},
      {"clip.many", "Clips", "Change several clips at once", "Select clips and drag the edge, the fade or the gain of one: all of them change by the same amount.",
       {{0, Key::Unknown, "select clips, then drag one edge"}}, kMid, [](Screen& A) { pick(A, {{kDrums, 2}, {kGuitar, 1}}); },
       [](Act& a) { a.to(clip(kGuitar, 1, 1, 0.75f, -3)).drag(by(-4, 0), 1.5); },
       [](Screen& A) { return is(clipOf(A, kGuitar, 1).len, 4) && is(clipOf(A, kDrums, 2).len, 4); }},
      {"clip.carry", "Clips", "Automation goes with the clip", "Drag a clip and its curves go along. The track menu can lock automation to the song instead.",
       {{0, Key::Unknown, "drag a clip"}}, kMid, [](Screen& A) { A.view().ppb = 12; curve(A, kDrums, {{0, 0.5}, {16, 0.5}, {18, 0.8}, {21, 0.3}, {24, 0.5}}); },
       [](Act& a) { a.to(clip(kDrums, 2, 0.3f, 0.6f)).drag(by(4, 0), 1.5); },
       [](Screen& A) { return is(clipOf(A, kDrums, 2).start, 20) && song::ptsAt(curveOf(A, kDrums), 22, -1) > 0.7; }},
      {"clip.crossfade", "Clips", "Crossfade over a border", "Two recordings that touch have a dot on their border: pull it to a side and they blend.",
       {{0, Key::Unknown, "drag the dot between two clips"}}, kSmall, 
       [](Screen& A) {  // both recordings go on past the border: only then is there something to blend
         A.setTrackScale(1.4f);
         song::Song* S = A.song();
         const std::string l = clipOf(A, kDrums, 0).id, r = clipOf(A, kDrums, 1).id;
         S->setClipEdges(l, 0, 6, false);
         S->setClipEdges(r, 10, 6, false);
         S->moveClips({{r, 6, kDrums}}, false, false);
         A.edited(false);
       },
       [](Act& a) { a.to(clip(kDrums, 2, 0, 0, 0, 22)).drag(moved(24, 0), 1.4); },
       [](Screen& A) { return clipOf(A, kDrums, 2).fi > 0; }},
      {"clip.tie", "Clips", "Tie clips together", "Select clips and press the keys: from now on they move, copy and cut as one. Again to untie.",
       {{kShift}, {0, Key::G}}, kMid, [](Screen& A) { pick(A, {{kGuitar, 1}, {kBass, 1}}); },
       [](Act& a) { a.key(Key::G, kShift, [](Screen& A) { A.tieSelection(); A.select({}, false); }).wait(0.3).to(clip(kGuitar, 1, 0.5f, 0.6f)).drag(by(4, 0), 1.4); },
       [](Screen& A) { return is(clipOf(A, kGuitar, 1).start, 20) && is(clipOf(A, kBass, 1).start, 16); }, "clip.tie"},
      {"clip.lock", "Clips", "Lock a clip", "Right-click a clip, Lock: it can't be moved, cut or deleted by accident. Unlock is in the same place.",
       {{0, Key::Unknown, "right-click a clip, Lock"}}, kMid, {},
       [](Act& a) {
         a.click(clip(kGuitar, 0, 0.5f, 0.6f)).wait(0.3).run([](Screen& A) { A.lockSelection(); }).wait(0.8).drag(by(3, 0), 1.2).wait(1.0);
       },
       [](Screen& A) { const song::Clip& c = clipOf(A, kGuitar, 0); return is(c.start, 8) && A.song()->held(c.id); }, "clip.lock"},
      {"take.next", "Clips", "Step through the takes", "Recorded several times over the same place? Select a part and press the keys: the next take plays there.",
       {{P}, {0, Key::Down}}, kMid, threeTakes,
       [](Act& a) {
         a.to(clip(kVocal, 0, 0, 0.5f, 110)).hold(P).drag(moved(170, 0), 1.0, 1).hold(0).wait(0.4);
         for (int i = 0; i < 2; ++i) a.key(Key::Down, P, [](Screen& A) { A.stepTake(1); }).wait(0.9);
       },
       [](Screen& A) { return clips(A, kVocal) >= 3; }, "take.next"},
      {"clip.rotate", "Clips", "Rotate what is in a clip", "Like slipping, but what leaves on one side comes back on the other.",
       {{kShift}, {kAlt}, {P}, {0, Key::Unknown, "drag on a clip"}}, kMid, {},
       [](Act& a) { a.to(clip(kBass, 0, 0.3f, 0.6f)).hold(kShift | kAlt | P).drag(by(2, 0), 1.4).hold(0); },
       [](Screen& A) { return A.song()->history().undoSteps().size() == demoSteps() + 1; }},
      {"clip.note", "Clips", "Notes on clips and tracks", "Right-click a clip or a track, Add a note. A small yellow mark shows there is one: point at it to read it, click it to change it.",
       {{0, Key::Unknown, "point at the mark, or click it"}}, kSmall,
       [](Screen& A) {
         A.setTrackScale(1.4f);
         A.song()->editClip(clipOf(A, kVocal, 0).id, "Note on clip", [](fm::Value& c) { c = fm::objWith(c, fm::key("note"), fm::Value::str("Sing this again, softer")); return true; });
         A.edited(false);
       },
       [](Act& a) {
         a.to(noteMark(kVocal, 0)).wait(1.4).down().up().wait(0.5).key(Key::End, 0, [](Screen& A) { KeyEvent e; e.key = Key::End; A.window()->key(e); });
         type(a, " at the end");
         a.wait(0.5).key(Key::Enter, 0, enter).wait(0.4).to(clip(kVocal, 0, 0.8f, 1.6f)).to(noteMark(kVocal, 0)).wait(0.8).run([](Screen& A) { gHeard = A.noteMarks && A.noteMarks->card(); });
       },
       [](Screen& A) { return std::exchange(gHeard, false) && clipOf(A, kVocal, 0).note == "Sing this again, softer at the end"; }, "clip.note"},
      {"rec.early", "Clips", "Recordings start before Record", "What you played just before Record stands pale on the left of the new clip. Pull its edge to bring it in.",
       {{0, Key::Unknown, "pull the clip's left edge"}}, kMid,
       [](Screen& A) {
         song::Song* S = A.song();
         const std::string id = clipOf(A, kVocal, 1).id;
         S->setClipEdges(id, 24, 6, false);
         S->editClip(id, "Record", [](fm::Value& c) { c = fm::objWith(c, fm::key("early"), fm::Value::num(3)); return true; });
         A.view().x0 = 8;
         A.edited(false);
       },
       [](Act& a) { a.click(clip(kVocal, 1, 0.5f, 0.6f)).wait(1.2).to(clip(kVocal, 1, 0, 0.75f, 3)).drag(by(-5, 0), 1.6); },
       [](Screen& A) { return is(clipOf(A, kVocal, 1).start, 19) && clipOf(A, kVocal, 1).early > 0; }},
      {"clip.fade", "Clips", "Fade a clip in or out", "Drag the dot at its upper corner inwards. The dot on the curve bends the fade.",
       {{0, Key::Unknown, "drag the dot at an upper corner"}}, kSmall, [](Screen& A) { A.setTrackScale(1.4f); },
       [](Act& a) { a.to(clip(kVocal, 0, 0.5f, 0.4f)).to(clip(kVocal, 0, 0, 0, 20, 22)).drag(moved(60, 0), 1.4).wait(0.3).to(clip(kVocal, 0, 1, 0, -20, 22)).drag(moved(-50, 0), 1.2); },
       [](Screen& A) { return clipOf(A, kVocal, 0).fi > 0.5 && clipOf(A, kVocal, 0).fo > 0.5; }},
      {"clip.voices", "Clips", "One track per voice of a chord", "Right-click a clip with chords, Split into tracks: the high, middle and low notes each get a track. Drums split by drum.",
       {{0, Key::Unknown, "right-click a clip, Split into tracks"}}, kMid, [](Screen& A) { A.setTrackScale(0.8f); },
       [](Act& a) {
         a.click(clip(kChords, 0, 0.3f, 0.6f)).run([](Screen& A) { A.window()->openLayer(rest::voiceWindow(&A, {clipOf(A, kChords, 0).id}), {290, 60}, false, false); });
         a.wait(1.2).click(words("Split")).wait(0.6).run([](Screen& A) { A.view().y0 = 1e6f; A.viewChanged(); });
       },
       [](Screen& A) { return A.song()->tracks.size() == 8; }, "clip.splitVoices"},
      {"edit.again", "Clips", "Do that again", "The last edit once more, on what is selected now: a fade, a colour, the gain, Transpose, Reverse and many more.",
       {{kAlt}, {0, Key::R}}, kMid, {},
       [](Act& a) {
         a.to(clip(kGuitar, 0, 0, 0, 20, 22)).drag(by(3, 0), 1.2).wait(0.3).click(clip(kVocal, 0, 0.5f, 0.6f)).wait(0.3);
         a.key(Key::R, kAlt, [](Screen& A) { A.song()->setFades(clipOf(A, kVocal, 0).id, clipOf(A, kGuitar, 0).fi, 0, false); A.edited(false); });
       },
       [](Screen& A) { return clipOf(A, kVocal, 0).fi > 2 && is(clipOf(A, kVocal, 0).fi, clipOf(A, kGuitar, 0).fi); }, "edit.again"},
      {"clip.smartSnap", "Clips", "Let a clip find its place", "It holds to the grid, other clips, the playhead, the loop and markers. A line shows what it found. {Alt} places freely.",
       {{0, Key::Unknown, "drag a clip"}}, kMid,
       [](Screen& A) { A.view().ppb = 26; A.view().x0 = 4; A.song()->setClipEdges(clipOf(A, kVocal, 0).id, 2, 9.3, false); A.snapChanged(); A.edited(false); },
       [](Act& a) { a.to(clip(kGuitar, 1, 0.3f, 0.6f)).drag(by(-4.65, 0), 2.2); },
       [](Screen& A) { return is(clipOf(A, kGuitar, 1).start, 11.3) || is(clipOf(A, kGuitar, 0).start, 11.3); }},
      {"clip.groove", "Clips", "Give a clip the feel of another", "Right-click a clip, Groove, Extract groove: its timing and accents are kept. Then click it for any other clip.",
       {{0, Key::Unknown, "right-click a clip, Groove"}}, kTall, openGrooves,
       [](Act& a) {
         a.click(clip(kLoose, 0, 0, 0.6f, 40)).wait(0.3).click(words("Extract groove")).wait(0.9).click(clip(kStraight, 0, 0, 0.6f, 40)).wait(0.4).click(words("Bass")).wait(0.8);
       },
       [](Screen& A) { const song::Clip& c = clipOf(A, kStraight, 0); return c.groove && c.groove->moves() && c.groove->name == "Bass"; }, "groove.extract"},
      {"clip.grooveAmount", "Clips", "More or less groove", "Drag Timing in the Groove window. Before and After let you compare, and nothing is lost: it comes off again at any time.",
       {{0, Key::Unknown, "right-click a clip, Groove"}}, kTall,
       [](Screen& A) {
         openGrooves(A);
         song::Groove g;
         rest::readGroove(rest::GrooveHost{&A, {}, {}}, clipOf(A, kLoose, 0).id, g);
         rest::putGroove(rest::GrooveHost{&A, {}, {}}, {clipOf(A, kStraight, 0).id}, g);
         pick(A, {{kStraight, 0}});
       },
       [](Act& a) { a.to(words("Slider")).to(moved(28, 0), 0.2).drag(moved(-34, 0), 1.4).wait(0.6).click(words("Before")).wait(1.0).click(words("After")); },
       [](Screen& A) { const song::Clip& c = clipOf(A, kStraight, 0); return c.groove && c.grooveSet.timing < 0.9 && c.grooveSet.timing > 0.1 && !c.grooveSet.off; }, "groove.window"},
      {"clip.lineUp", "Clips", "Line up a second voice", "Right-click it, Line up with the lead: every word goes onto the same word of the lead. How tight is up to you.",
       {{0, Key::Unknown, "right-click a clip, Line up"}}, kTall, openLineUp,
       [](Act& a) { a.wait(1.0).click(words("Line up")).wait(0.9).click(words("Close")).wait(0.8); },
       [](Screen& A) { const song::Clip& c = clipOf(A, 1, 0); return c.warpOn && c.warp.size() > 4; }, "clip.lineUp"},
      // ---- tracks
      {"track.swipe", "Tracks", "Swipe over Mute, Solo or record", "Press one and drag over the other tracks: they all switch the same way, in one undo step.",
       {{0, Key::Unknown, "drag down over the buttons"}}, kMid, {},
       [](Act& a) { a.to(button(1, 0)).drag(button(3, 0), 1.4); },
       [](Screen& A) { auto& t = A.song()->tracks; return !t[0].mute && t[1].mute && t[2].mute && t[3].mute; }},
      {"track.soloOnly", "Tracks", "Solo only this track, and back", "Every other solo goes off. The same click again brings them back.",
       {{kAlt}, {0, Key::Unknown, "click Solo"}}, kMid, [](Screen& A) { for (int t : {kDrums, kBass}) A.toggleTrack(t, "solo"); },
       [](Act& a) { a.to(button(kVocal, 1)).hold(kAlt).down().up().wait(1.4).down().up().wait(0.6).down().up().hold(0); },
       [](Screen& A) { auto& t = A.song()->tracks; return t[kVocal].solo && !t[kDrums].solo && !t[kBass].solo; }, "track.soloOnly"},
      {"track.soloMore", "Tracks", "Solo or arm several tracks", "Solo and the record button take one track at a time. Hold the key to keep the others. Settings, Arrange turns it round.",
       {{P}, {0, Key::Unknown, "click Solo"}}, kMid, {},
       [](Act& a) { a.click(button(1, 1)).wait(0.6).click(button(2, 1)).wait(0.9).to(button(3, 1)).hold(P).down().up().wait(0.6).hold(0); },
       [](Screen& A) { auto& t = A.song()->tracks; return !t[1].solo && t[2].solo && t[3].solo; }, "track.soloOther"},
      {"track.type", "Tracks", "Type a value", "Click the number of a slider, dial or fader and type. {Mod}-click does it anywhere on the control.",
       {{0, Key::Unknown, "click the number"}}, kMid, {},
       [](Act& a) { a.to([](Screen& A) { const SkRect r = A.headers()->volRect(kBass); return inWin(A.headers(), r.centerX(), r.centerY()); }).down().up().wait(1.6).run([](Screen& A) { gHeard = ui::typingOver(A.headers()); if (gHeard) { TextEvent t; t.utf8 = "-6"; A.window()->text(t); } }).wait(0.9).key(Key::Enter, 0, [](Screen& A) { A.window()->key({true, false, Key::Enter, 0}); }); },
       [](Screen& A) { return std::exchange(gHeard, false) && std::fabs(A.song()->tracks[kBass].vol - 0.501) < 0.01; }},
      {"track.together", "Tracks", "Volume and pan of several tracks", "Select tracks, then move the volume or pan of one: the others go along and keep their distance.",
       {{kShift}, {0, Key::Unknown, "click tracks, then drag one volume"}}, kMid, {},
       [](Act& a) { a.click(header(1)).hold(kShift).click(header(3)).hold(0).to(volume(2, 0.75f)).drag(volume(2, 0.35f), 1.6); },
       [](Screen& A) { auto& t = A.song()->tracks; return t[1].vol < 0.7 && t[2].vol < 0.7 && t[3].vol < 0.7 && t[0].vol > 0.7; }},
      {"track.splitPan", "Tracks", "Pan left and right apart", "Right-click a pan and pick Split stereo pan: the left and the right side get a handle each.",
       {{0, Key::Unknown, "drag one of the two handles"}}, kSmall, [](Screen& A) { A.setTrackScale(1.4f); A.splitPan(kDrums, true); },
       [](Act& a) { a.to(panAt(kDrums, -1)).drag(moved(55, 0), 1.2).wait(0.2).to(panAt(kDrums, 1)).drag(moved(-30, 0), 1.0); },
       [](Screen& A) { const song::Track& t = A.song()->tracks[kDrums]; return t.panL > -0.4 && t.panR < 0.8; }},
      {"track.versions", "Tracks", "Versions of a track", "Right-click a track, Track versions. The small numbers in its header switch between them, also while the song plays.",
       {{0, Key::Unknown, "click a number in the header"}}, kMid, [](Screen& A) { A.newVersion(kDrums, false); A.song()->addMidiClip(kDrums, 0, 8); },
       [](Act& a) { a.click(version(kDrums, 0)).wait(0.9).click(version(kDrums, 1)).wait(0.7).click(version(kDrums, 0)); },
       [](Screen& A) { const song::Track& t = A.song()->tracks[kDrums]; return t.versions.size() == 2 && t.version == 0 && t.clips.size() == 3; }},
      {"track.renameMany", "Tracks", "Rename several at once", "Select tracks or clips and press the keys: one name for all with a number behind it, or one word replaced in every name.",
       {{P}, {0, Key::R}}, kMid, {},
       [](Act& a) {
         a.click(header(1)).hold(kShift).click(header(3)).hold(0).wait(0.3).key(Key::R, P, [](Screen& A) { ui::renameSelection(&A, false); }).wait(0.5);
         type(a, "Choir");
         a.wait(0.8).key(Key::Enter, 0, enter);
       },
       [](Screen& A) { auto& t = A.song()->tracks; return t[1].name == "Choir 1" && t[2].name == "Choir 2" && t[3].name == "Choir 3" && t[0].name == "Drums"; }, "edit.rename"},
      {"section.mix", "Tracks", "A mix for every section", "Right-click a section, Use this mix here. Move the faders while the playhead is in it: they change only there.",
       {{0, Key::Unknown, "right-click a section"}}, kMid,
       [](Screen& A) { A.song()->addSection("Verse", 0, 8); A.song()->addSection("Chorus", 8, 8); A.setSectionRow(true); A.locate(2); A.edited(false); },
       [](Act& a) {
         a.to(section(1)).down(1, 1).up().wait(0.7).click(words("Use this mix here")).wait(0.4).click(onRuler(10, 24)).wait(0.3);
         for (int t : {kDrums, kBass}) a.to(volume(t, 0.75f)).drag(volume(t, 0.3f), 1);
         a.wait(0.3).click(onRuler(3, 24)).wait(1).run([](Screen& A) { gHeard = A.song()->tracks[kDrums].vol > 0.7; }).click(onRuler(10, 24)).wait(0.6);
       },
       [](Screen& A) { return std::exchange(gHeard, false) && A.song()->mixesOn() && A.song()->tracks[kDrums].vol < 0.6 && A.song()->tracks[kBass].vol < 0.6 && A.song()->tracks[kVocal].vol > 0.7; }, "arr.secMix"},
      {"live.mix", "Tracks", "A mix for every part of Live", "Right-click a part, Store the mix in this part. Whenever it plays in Live, its levels, pans and Mutes come back.",
       {{0, Key::Unknown, "right-click a part of Live"}}, kWide,
       [](Screen& A) { A.song()->addSection("Verse", 0, 8); A.song()->addSection("Chorus", 8, 8); A.song()->nameParts(); A.edited(false); A.livePlay().setOn(true, 0); A.livePartsChanged(); },
       [](Act& a) {
         a.wait(0.5).to(volume(kDrums, 0.75f)).drag(volume(kDrums, 0.3f), 1).wait(0.3);
         a.to([](Screen& A) { const SkRect r = A.liveRow()->partRect(1); return inWin(A.liveRow(), r.centerX(), r.centerY()); }).down(1, 1).up().wait(0.7).click(words("Store the mix in this part")).wait(1);
       },
       [](Screen& A) { const auto& m = A.song()->partMix(1).snap; return m.size() > 4 && A.song()->partMix(0).snap.empty(); }, "live.mix.store"},
      {"fx.difference", "Tracks", "Hear only what an effect changes", "The triangle on an effect plays just what it adds and takes away. A second click and you hear the song again.",
       {{0, Key::Unknown, "click the triangle on an effect"}}, kWide,
       [](Screen& A) {
         if (const dev::DeviceDef* d = dev::Catalog::get().fx("drive")) A.song()->addFx(kDrums, dev::newFx(*d, "tips-fx"));
         A.edited(false);
         openDevices(A, kDrums);
         if (dev::DevicesDock* D = devicesOf(A)) D->difference = [](const std::string&, int, const std::string&, bool, std::function<void(bool)> done) { if (done) done(true); };
         gHeard = false;
       },
       [](Act& a) { a.to(words("Difference")).down().up().wait(1.6).run([](Screen& A) { if (auto* D = devicesOf(A)) gHeard = D->differs(); }).down().up(); },
       [](Screen& A) { const auto* D = devicesOf(A); return std::exchange(gHeard, false) && D && !D->differs(); }, "fx.difference"},
      {"fx.fold", "Tracks", "Fold a device", "Double-click a device's side strip to fold it, and again to open it. With Alt held, all devices fold.",
       {{0, Key::Unknown, "double-click the side strip"}}, kWide,
       [](Screen& A) {
         if (const dev::DeviceDef* d = dev::Catalog::get().fx("drive")) A.song()->addFx(kDrums, dev::newFx(*d, "tips-fx"));
         A.edited(false);
         openDevices(A, kDrums);
         if (dev::DevicesDock* D = devicesOf(A)) if (dev::DevicePanel* p = D->chain()->panel("tips-fx")) p->setFolded(false);  // the time before left it folded
       },
       [](Act& a) {
         auto strip = [](Screen& A) { dev::DevicesDock* D = devicesOf(A); dev::DevicePanel* p = D ? D->chain()->panel("tips-fx") : nullptr; return p ? inWin(p, 14, 130) : A.window()->pointerPos(); };
         a.wait(0.4).to(strip).down(2).up().wait(1.2).down(2).up().wait(1).down(2).up().wait(0.6);
       },
       [](Screen& A) { dev::DevicesDock* D = devicesOf(A); dev::DevicePanel* p = D ? D->chain()->panel("tips-fx") : nullptr; return p && p->folded(); }, "view.foldDevice"},
      {"fx.quick", "Tracks", "Add an effect by typing", "Click + Add effect and type a few letters. Enter adds the marked one. A double-click beside the devices opens it too.",
       {{0, Key::Unknown, "click + Add effect, type"}, {0, Key::Enter}}, kDevices,
       [](Screen& A) {
         if (const dev::DeviceDef* d = dev::Catalog::get().fx("drive")) A.song()->addFx(kDrums, dev::newFx(*d, "tips-fx"));
         A.edited(false);
         auto again = [&A] { if (dev::DevicesDock* D = devicesOf(A)) D->setTracks(dev::tracksAndMaster(A.song()->value())); };
         A.onSongChanged = again;
         openDevices(A, kDrums, [&A, again](dev::DevicesDock& D) {
           D.write = [&A, again](int t, const char* k, fm::Value x, bool reload) { if (A.song()->setTrackDevices(t, k, std::move(x), false)) { A.edited(reload); again(); } };
         });
       },
       [](Act& a) {
         auto letter = [](const char* s) { return [=](Screen& A) { if (auto* D = devicesOf(A)) if (dev::QuickAdd* q = D->quickWindow()) q->setQuery(s); }; };
         a.click([](Screen& A) { const ui::View* v = devicesOf(A) ? devicesOf(A)->chain()->addSlot() : nullptr; return v ? v->winRect().center() : A.window()->pointerPos(); }).wait(0.7);
         for (const char* s : {"l", "li", "lim", "limi"}) a.run(letter(s)).wait(0.18);
         a.wait(0.7).key(Key::Enter, 0, [](Screen& A) { if (auto* D = devicesOf(A)) if (dev::QuickAdd* q = D->quickWindow()) q->use(-1); }).wait(0.8);
       },
       [](Screen& A) { const fm::Value F = A.song()->trackValue(kDrums).get("fx"); return F.size() > 1 && F.at(F.size() - 1).get("type").str() == "limit"; }},
      {"fx.corner", "Tracks", "Let an effect touch only a part of the sound", "Right-click the Gain in a device's corner: cut the bass out of the effect, or let it work on the sides only.",
       {{0, Key::Unknown, "right-click the numbers in the corner"}}, kStage,
       [](Screen& A) {
         if (const dev::DeviceDef* d = dev::Catalog::get().fx("drive")) A.song()->addFx(kDrums, dev::newFx(*d, "tips-fx"));
         A.edited(false);
         openTied(A);
       },
       [](Act& a) {
         auto numbers = [](Screen& A) { dev::DevicesDock* D = devicesOf(A); dev::DevicePanel* p = D ? D->chain()->panel("tips-fx") : nullptr; return p ? p->gain()->winRect().center() : A.window()->pointerPos(); };
         auto edge = [](Screen& A) { dev::DevicesDock* D = devicesOf(A); dev::CornerCard* c = D ? D->cornerCard() : nullptr; return c ? inWin(c->picture(), 20, 32) : A.window()->pointerPos(); };
         a.wait(0.4).to(numbers).down(1, 1).up().wait(0.7).to(edge).drag(moved(70, 0), 1.3).wait(0.6);
         a.click([](Screen& A) { dev::DevicesDock* D = devicesOf(A); dev::CornerCard* c = D ? D->cornerCard() : nullptr; return c ? c->part("2") : A.window()->pointerPos(); }).wait(1.4);
       },
       [](Screen& A) { const fm::Value p = A.song()->trackValue(kDrums).get("fx").at(A.song()->trackValue(kDrums).get("fx").size() - 1).get("p"); return p.get("olc").num() > 40 && p.get("oms").num() == 2; }},
      // ---- modulators
      {"mod.onMod", "Modulators", "Let one modulator move another", "Click Map on a modulator, then a dial of another one: from now on it moves that dial.",
       {{0, Key::Unknown, "click Map, then a dial"}}, kDevices, [](Screen& A) { openModulators(A, {"lfo", "lfo"}); },
       [](Act& a) { a.wait(0.5).click(control("modulator LFO 2", "Map")).wait(0.4).click(modDial("amt")).wait(0.2).to(moved(-20, 70), 0.5).wait(1.2); },
       [](Screen& A) { const fm::Value r = modOf(A, 1).get("routes"); return r.size() == 1 && r.at(0).get("pid").str().find("tips-m1:amt") != std::string_view::npos; }},
      {"mod.sigilDraw", "Modulators", "Draw a shape for a modulator", "Sigil, Shape, Draw: the line you draw is the way its dot travels. Drag a point to move it.",
       {{0, Key::Unknown, "draw a line in Sigil's picture"}}, kDevices, [](Screen& A) { openModulators(A, {"sigil"}); },
       [](Act& a) {
         a.wait(0.5).click(control("", "The shape, and drawing your own")).wait(0.3).click(control("", "Draw your own shape")).wait(0.3);
         auto x = [](double t) { return 0.55 * std::sin(t) * (1 + 0.5 * std::cos(3 * t)); };
         auto y = [](double t) { return 0.55 * std::cos(t) * (1 + 0.5 * std::cos(3 * t)); };
         a.to(inSigil(x(0) - 0.02, y(0) - 0.13)).down();
         for (int i = 1; i <= 40; ++i) a.to(inSigil(x(i * 0.157) - 0.02, y(i * 0.157) - 0.13), 0.05);
         a.up().wait(0.6).click(control("", "Draw your own shape")).wait(1.6);
       },
       [](Screen& A) { const fm::Value p = modOf(A, 0).get("p"); return p.get("sa").str() == "own" && p.get("da").size() > 16; }},
      // ---- Mixer
      {"mixer.swipe", "Mixer", "Swipe over channels", "Press Mute, Solo or record on one channel and drag sideways over the others.",
       {{0, Key::Unknown, "drag sideways over the buttons"}}, kWide, [](Screen& A) { A.toggleMixer(); },
       [](Act& a) { a.to(strip(0, &ui::MixerStrip::muteRect)).drag(strip(2, &ui::MixerStrip::muteRect), 1.4); },
       [](Screen& A) { auto& t = A.song()->tracks; return t[0].mute && t[1].mute && t[2].mute && !t[3].mute; }},
      // ---- automation
      {"auto.box", "Automation", "Shape a curve with a box", "Select a part of a lane: the box around it scales, tilts and stretches the curve.",
       {{kShift}, {0, Key::Unknown, "drag with the right button, then pull the box"}}, kMid,
       [](Screen& A) { curve(A, kDrums, {{0, 0.45}, {8, 0.4}, {12, 0.62}, {16, 0.4}, {24, 0.45}}); },
       [](Act& a) {
         a.to(onLane(kDrums, 8, 0.75)).hold(kShift).drag(onLane(kDrums, 16, 0.25), 1.0, 1).hold(0).wait(0.3);
         a.to(onBox(0.5f, 0)).drag(moved(0, -20), 1.0).wait(0.3).to(onBox(1, 0.5f)).drag(by(4, 0), 1.0);
       },
       [](Screen& A) { return A.range.on() && is(A.range.b, 20) && song::ptsAt(curveOf(A, kDrums), 14, -1) > 0.75; }, "auto.curve"},
      {"auto.trim", "Automation", "Turn a whole automation up or down", "The fader under a lane's name moves the whole line. Click its number to type, double-click the fader for 0.",
       {{0, Key::Unknown, "drag the fader in the lane's header"}}, kMid,
       [](Screen& A) { curve(A, kDrums, {{0, 0.45}, {8, 0.4}, {12, 0.62}, {16, 0.4}, {24, 0.45}}); },
       [](Act& a) { a.to(onTrim(kDrums, 0.35f)).drag(moved(40, 0), 1.2).wait(0.5).drag(moved(-60, 0), 1.4); },
       [](Screen& A) { return trimOf(A, kDrums) < -0.5 && song::ptsAt(curveOf(A, kDrums), 12, -1) < 0.61; }},
      {"auto.trimLine", "Automation", "Turn it up or down only in one place", "Drag the faint yellow line in a lane: it bends there, and the automation goes along.",
       {{0, Key::Unknown, "drag the faint yellow line"}}, kMid,
       [](Screen& A) { curve(A, kDrums, {{0, 0.35}, {24, 0.35}}); },
       [](Act& a) { a.to(onTrimLine(kDrums, 10)).drag(moved(0, 24), 1.3); },
       [](Screen& A) { return A.timeline()->hand().trimAt("t:" + A.song()->tracks[kDrums].id + ":vol").dots.size() >= 2 && song::ptsAt(curveOf(A, kDrums), 10, -1) < 0.3; }},
      {"auto.trimHead", "Automation", "Set the value at the playhead", "Drag the line beside the playhead: the whole automation goes along, and so does the lane's fader.",
       {{0, Key::Unknown, "drag beside the playhead's dot"}}, kMid,
       [](Screen& A) { curve(A, kDrums, {{0, 0.4}, {8, 0.4}, {12, 0.6}, {24, 0.45}}); A.locate(8); },
       [](Act& a) { a.to([](Screen& A) { SkPoint p = onLane(kDrums, 8, 0.4)(A); p.fX += 13; return p; }).drag(moved(0, -20), 1.3); },
       [](Screen& A) { return trimOf(A, kDrums) > 0.5 && song::ptsAt(curveOf(A, kDrums), 8, -1) > 0.5; }},
      {"auto.range", "Automation", "Move what the Automation editor works on", "The bar over the lane is its range: drag it along or pull its ends. On the playhead it stays with the playhead.",
       {{0, Key::Unknown, "drag the bar over the lane"}}, kWide,
       [](Screen& A) {
         curve(A, kDrums, {{0, 0.45}, {8, 0.4}, {12, 0.62}, {16, 0.4}, {24, 0.45}});
         A.locate(8);
         A.openAutoEditor(kDrums, 0, "");
         if (A.autoEd) { A.autoEd->setRange(ui::AutoEditor::Range::Free); A.autoEd->r0 = 6; A.autoEd->r1 = 20; A.autoEd->lookAt(); A.autoEd->r0 = 12; A.autoEd->r1 = 18; A.autoEd->pickShape("sine"); }  // in view from before the playhead on
       },
       [](Act& a) { a.wait(0.4).to(onEdRange(0.5f)).drag(by(-4, 0), 1.4).wait(0.4).to(onEdRange(1, -4)).drag(by(-2, 0), 1.0); },
       [](Screen& A) { return A.autoEd && is(A.autoEd->r0, 8) && is(A.autoEd->r1, 12) && A.autoEd->range() == ui::AutoEditor::Range::Bars; }},
      {"auto.bend", "Automation", "Bend a curve like an equalizer", "In the Automation editor press on Bend, under the lane, and pull the dot up or down. The wheel makes it wider or narrower.",
       {{0, Key::Unknown, "pull dots in the Bend band"}}, kWide,
       [](Screen& A) {
         curve(A, kDrums, {{0, 0.45}, {24, 0.45}});
         A.openAutoEditor(kDrums, 0, "");
       },
       [](Act& a) { a.wait(0.4).to(onBend(0.3f)).drag(moved(0, -20), 1.0).wait(0.3).to(onBend(0.7f)).drag(moved(0, 18), 1.0); },
       [](Screen& A) { return A.autoEd && A.autoEd->bends.size() == 2 && A.autoEd->bends[0].amt > 0.4 && A.autoEd->bends[1].amt < -0.4; }},
      {"auto.random", "Automation", "Let a dot change by itself", "Hold {Mod} and {Alt} and drag a dot up or down: every time the song passes, it picks another value in that range.",
       {{P}, {kAlt}, {0, Key::Unknown, "drag a dot up or down"}}, kMid,
       [](Screen& A) { curve(A, kDrums, {{0, 0.5}, {8, 0.5}, {16, 0.5}, {24, 0.5}}); },
       [](Act& a) { a.to(onLane(kDrums, 8, 0.5)).hold(P | kAlt).drag(moved(0, -26), 1.2).hold(0).wait(0.2).to(onLane(kDrums, 16, 0.5)).hold(P | kAlt).drag(moved(0, -14), 0.9).hold(0); },
       [](Screen& A) { auto& p = curveOf(A, kDrums); return p.size() == 4 && p[1].r > 0.2 && p[2].r > 0.1; }},
      {"live.lane", "Automation", "Automation that only Live plays", "Show Live automation, in a dial's menu under Live: each part has a line of its own, and it goes round with the part.",
       {{0, Key::Unknown, "draw in the Live lane"}}, kMid,
       [](Screen& A) {
         song::Song* S = A.song();
         S->addSection("Verse", 0, 8);
         S->addSection("Chorus", 8, 8);
         const std::string lane = "p:" + song::kLiveLane + "t:" + S->tracks[kDrums].id + ":vol";
         S->setLanes(kDrums, {lane});
         std::vector<song::Pt> p;
         for (auto [b, v] : {std::pair{0.0, 0.3}, {4.0, 0.8}, {7.9, 0.3}, {8.0, 0.7}, {12.0, 0.4}, {15.9, 0.7}}) { song::Pt q; q.b = b; q.v = v; p.push_back(q); }
         S->setPoints(kDrums, lane, "", p, false, "Curve");
         A.view().laneH = 96;
         A.edited(false);
       },
       [](Act& a) { a.to(onLane(kDrums, 4, 0.8)).drag(moved(0, 40), 1).wait(0.3).to(onLane(kDrums, 12, 0.4)).drag(moved(0, -34), 1); },
       [](Screen& A) { const auto a = A.song()->partLane(0, "t:" + A.song()->tracks[kDrums].id + ":vol"), b = A.song()->partLane(1, "t:" + A.song()->tracks[kDrums].id + ":vol"); return a.size() == 3 && b.size() == 3 && a[1].v < 0.65 && b[1].v > 0.55; }},
      // ---- notes
      {"note.copy", "Notes", "Copy a note by dragging it", "In the note editor hold Shift and drag a note: the first one stays, a copy goes along.",
       {{kShift}, {0, Key::Unknown, "drag a note"}}, kWide, [](Screen& A) { A.openPianoRoll(clipOf(A, kBass, 0).id); },
       [](Act& a) { a.to(note(2, 0.5f)).hold(kShift).drag(noteUp(3, 0), 1.3).hold(0); },
       [](Screen& A) { return A.pianoRoll()->notes.size() == 9; }},
      {"note.velocity", "Notes", "Velocity on the note itself", "In the note editor hold {Mod} and {Alt} and drag a note up or down: louder or softer.",
       {{P}, {kAlt}, {0, Key::Unknown, "drag a note up or down"}}, kWide, [](Screen& A) { A.openPianoRoll(clipOf(A, kBass, 0).id); },
       [](Act& a) { a.to(note(2, 0.5f)).hold(P | kAlt).drag(moved(0, 45), 1.3).hold(0); },
       [](Screen& A) { return A.pianoRoll()->notes[2].v < 0.7; }},
      {"note.arpeggiate", "Notes", "Turn chords into arpeggios", "Shape, Arpeggiate: the chord's notes play one after another. Order, speed and length are in the window.",
       {{0, Key::Unknown, "Shape, then Arpeggiate"}}, kWide, [](Screen& A) { A.openPianoRoll(clipOf(A, kChords, 0).id); },
       [](Act& a) { a.wait(0.7).run([](Screen& A) { A.pianoRoll()->selectAll(); }).wait(0.3).click(words("Shape")).wait(0.4).click(words("Arpeggiate")).wait(1.2); },
       [](Screen& A) { return A.pianoRoll()->notes.size() > 40; }, "note.arpeggiate"},
      {"note.shufflePitch", "Notes", "Shuffle the notes", "Shape, Shuffle: the notes keep their places and swap their pitches. Click Pitches again for another order.",
       {{0, Key::Unknown, "Shape, then Shuffle pitches"}}, kWide, openMelody,
       [](Act& a) { a.wait(0.7).click(words("Shape")).wait(0.4).click(words("Shuffle pitches")).wait(0.9).click(words("Pitches")).wait(0.9).click(words("Pitches")).wait(0.6); },
       [](Screen& A) { int was = 0; auto& n = A.pianoRoll()->notes; for (size_t i = 0; i < n.size(); ++i) was += n[i].p == kMelody[i % 8]; return n.size() == 8 && was < 8; }, "note.shufflePitch"},
      {"note.speed", "Notes", "Let the notes speed up or slow down", "Shape, Speed up: drag the dot of the curve, and the notes get faster or slower towards the end.",
       {{0, Key::Unknown, "Shape, then Speed up"}}, kWide, openMelody,
       [](Act& a) { a.wait(0.7).click(words("Shape")).wait(0.4).click(words("Speed up / slow down")).wait(0.6).to(curveDot(0, 0)).drag(moved(60, 30), 1.6).wait(0.5); },
       [](Screen& A) { auto& n = A.pianoRoll()->notes; return n.size() == 8 && std::fabs(n[4].s - 4) > 0.2; }, "note.speed"},
      {"note.flam", "Notes", "Flams and grace notes", "Shape, Flam: small soft notes right before each note. How many, how early and how soft is in the window.",
       {{0, Key::Unknown, "Shape, then Flam"}}, kWide, openMelody,
       [](Act& a) { a.wait(0.7).click(words("Shape")).wait(0.4).click(words("Flam and grace notes")).wait(0.9).click(words("2 notes")).wait(0.9).click(words("3 notes")).wait(0.6); },
       [](Screen& A) { return A.pianoRoll()->notes.size() > 24; }, "note.flam"},
      {"song.key", "Notes", "The whole song to another key", "Edit, Song Key: drag the number and every note of the ticked tracks goes along. Drums and audio stay.",
       {{0, Key::Unknown, "drag the number"}}, kWide,
       [](Screen& A) {
         fm::ObjBuilder k;
         k.set(fm::key("root"), fm::Value::num(9));
         k.set(fm::key("scale"), fm::Value::str("minor"));
         A.song()->setSongKey("prKey", k.build());
         A.pianoRoll()->setKey(9, "minor");
         A.setTrackScale(1.2f);
         A.window()->openLayer(rest::songKeyWindow(&A), {410, 44}, false, false);
       },
       [](Act& a) { a.to(words("song key number")).drag(moved(0, -42), 1.6).wait(0.8).drag(moved(0, -28), 1.2); },
       [](Screen& A) { return song::keyMoved(A.song()->value()) == 5; }, "song.key"},
      // ---- the marquee (arrange/range_box.h)
      {"marquee.transform", "Marquee", "Transform it like a picture", "Draw it: its handles are there. Sides stretch it, top and bottom make it stronger or weaker, corners tilt it.",
       {{0, Key::Unknown, "pull a handle"}}, kMid, [](Screen& A) { curve(A, kDrums, {{0, 0.4}, {4, 0.7}, {8, 0.4}, {24, 0.4}}); marquee(A); },
       [](Act& a) {
         a.to(clip(kDrums, 0, 0, 0.6f, 2)).drag(onLane(kDrums, 8, 0.3), 1.0).wait(0.4);
         a.to(onHandle(1, 0.5f)).drag(by(4, 0), 1.0).wait(0.2).to(onHandle(0.5f, 0)).drag(moved(0, 24), 1.0);
       },
       [](Screen& A) { return A.range.on() && is(A.range.b, 12) && A.box()->shape().strength() < 0.95; }, "range.transform"},
      {"marquee.slant", "Marquee", "Slant it", "Pull a green diamond: on a side one end goes up, the other down. On the top it leans sideways. Orange ones squeeze an end.",
       {{0, Key::Unknown, "pull a green diamond"}}, kMid, [](Screen& A) { curve(A, kDrums, {{0, 0.4}, {4, 0.7}, {8, 0.4}, {12, 0.7}, {16, 0.4}, {24, 0.4}}); marquee(A); },
       [](Act& a) {
         a.to(onLane(kDrums, 2, 0.8)).drag(onLane(kDrums, 14, 0.3), 1.0).wait(0.3);
         a.to(onBox(1, 0.25f)).drag(moved(0, -22), 1.2).wait(0.3).to(onBox(0.75f, 0)).drag(by(2, 0), 1.0);
       },
       [](Screen& A) { return A.range.on() && A.box()->shape().slant > 0.1 && A.box()->shape().leanT > 0.5; }, "range.transform"},
      {"marquee.bend", "Marquee", "Bend it, or move its middle", "Pull the middle dot up or down: a bend. Sideways: the middle comes earlier or later, the ends stay.",
       {{0, Key::Unknown, "pull the dot in the middle"}}, kMid, [](Screen& A) { curve(A, kDrums, {{0, 0.5}, {4, 0.6}, {8, 0.5}, {12, 0.6}, {16, 0.5}, {24, 0.5}}); marquee(A); },
       [](Act& a) {
         a.to(onLane(kDrums, 2, 0.8)).drag(onLane(kDrums, 14, 0.3), 1.0).wait(0.3);
         a.to(onBox(0.5f, 0.5f)).drag(moved(0, -24), 1.1).wait(0.4).to(onBox(0.5f, 0.5f)).drag(by(2, 0), 1.1);
       },
       [](Screen& A) { return A.range.on() && A.box()->shape().bend > 0.1 && A.box()->shape().mid > 0.55; }, "range.transform"},
      {"marquee.move", "Marquee", "Move it while you draw", "Keep the button down and hold Space: it moves as it is. Let go of Space and it grows again.",
       {{0, Key::Space}, {0, Key::Unknown, "while you draw"}}, kMid, [](Screen& A) { marquee(A); },
       [](Act& a) {
         a.to(clip(kDrums, 0, 0.1f, 0.6f)).down().to(clip(kGuitar, 0, 0.4f, 0.6f), 0.9).keep(Key::Space, 0, [](Screen& A) { A.timeline()->hold(true); }).to(clip(kGuitar, 0, 0.7f, 0.6f), 0.9);
         a.let([](Screen& A) { A.timeline()->hold(false); }).to(clip(kGuitar, 0, 0.9f, 0.6f), 0.7).up();
       },
       [](Screen& A) { return A.range.on() && A.range.a > 1.5; }},
      {"marquee.phrase", "Marquee", "Take a whole phrase", "Double-click a sound, a melody or a curve with the Marquee tool: it goes from one silence to the next.",
       {{0, Key::Num2}, {0, Key::Unknown, "double-click"}}, kMid, {},
       [](Act& a) { a.key(Key::Num2, 0, marquee).click(clip(kVocal, 0, 0.3f, 0.6f), 2); },
       [](Screen& A) { return A.range.on() && A.range.b - A.range.a > 0.3 && A.range.b - A.range.a < clipOf(A, kVocal, 0).len - 0.5; }, "tool.range"},
      {"marquee.all", "Marquee", "All tracks at once", "Drag in the thin strip along the top, right under the bar numbers: the marquee takes every track.",
       {{0, Key::Unknown, "drag in the strip"}}, kMid, [](Screen& A) { marquee(A); },
       [](Act& a) { a.to(onStrip(2)).drag(onStrip(8), 1.4); },
       [](Screen& A) { return A.range.on() && A.rangeRows().size() >= A.song()->tracks.size() - 1; }},
      {"marquee.lasso", "Marquee", "Take single dots or notes", "The Lasso is in the tools menu. Draw round some dots or notes: only they get the handles.",
       {{0, Key::Unknown, "draw round them"}}, kMid, [](Screen& A) { curve(A, kDrums, {{0, 0.4}, {4, 0.7}, {6, 0.55}, {8, 0.7}, {12, 0.4}, {24, 0.4}}); A.setTool(Screen::Tool::Lasso); },
       [](Act& a) {
         a.to(onLane(kDrums, 3, 0.6)).down().to(onLane(kDrums, 4, 0.9), 0.4).to(onLane(kDrums, 8.5, 0.9), 0.6).to(onLane(kDrums, 9, 0.62), 0.4).to(onLane(kDrums, 6, 0.42), 0.5).to(onLane(kDrums, 3.2, 0.58), 0.5).up().wait(0.3);
         a.to(onBox(1, 0.5f)).drag(by(3, 0), 1.1);
       },
       [](Screen& A) { auto& p = curveOf(A, kDrums); return p.size() == 6 && p[1].b > 3.9 && p[1].b < 4.1 && p[3].b + p[4].b > 22.5; }, "tool.lasso"},
      {"marquee.again", "Marquee", "Copy and change again", "Change a marquee, then press {Alt} D: a copy behind it, changed once more. Each press goes one step further.",
       {{kAlt, Key::D}}, kMid, [](Screen& A) { curve(A, kDrums, {{0, 0.3}, {1, 0.8}, {2, 0.3}, {24, 0.3}}); A.setRange({0, 2, A.song()->tracks[kDrums].id + "|p:t:" + A.song()->tracks[kDrums].id + ":vol", A.song()->tracks[kDrums].id + "|p:t:" + A.song()->tracks[kDrums].id + ":vol"}); },
       [](Act& a) {
         a.to(onBox(0.5f, 0)).drag(moved(0, 14), 0.9).wait(0.3);
         for (int i = 0; i < 3; ++i) a.key(Key::D, kAlt, [](Screen& A) { A.box()->again(); }).wait(0.4);
       },
       [](Screen& A) { return A.range.on() && is(A.range.a, 6); }, "range.again"},
      // ---- time
      {"time.range", "Time", "Select time over several tracks", "Hold {Mod} and drag with the right button. Copy, cut, mute and delete then work on just that part.",
       {{P}, {0, Key::Unknown, "drag with the right button"}}, kMid, {},
       [](Act& a) { a.to(clip(kDrums, 0, 0.5f, 0.6f)).hold(P).drag(clip(kGuitar, 0, 0.75f, 0.5f), 1.5, 1).hold(0).wait(0.5).key(kDelete, 0, [](Screen& A) { A.rangeDelete(); }); },
       [](Screen& A) { return clips(A, kDrums) >= 3 && clipOf(A, kDrums, 0).len < 7; }},
      {"time.cutAll", "Time", "Cut several tracks at once", "Take the scissors and drag straight down: every clip on the line is cut.",
       {{0, Key::Num5}, {0, Key::Unknown, "drag down over the tracks"}}, kMid, {},
       [](Act& a) { a.key(Key::Num5, 0, [](Screen& A) { A.setTool(Screen::Tool::Scissors); }).to(clip(kDrums, 1, 0.5f, 0.3f)).drag(clip(kGuitar, 0, 0.5f, 0.8f), 1.4); },
       [](Screen& A) { return clips(A, kDrums) == 4 && clips(A, kGuitar) == 3; }},
      {"time.more", "Time", "Select several times at once", "Hold Shift for the next one: the first stays. Delete, mute and copy work in all of them.",
       {{kShift}, {0, Key::Unknown, "drag with the right button"}}, kMid, {},
       [](Act& a) {
         a.to(clip(kDrums, 0, 0.25f, 0.6f)).hold(P).drag(clip(kVocal, 0, 0.17f, 0.6f), 0.9, 1).hold(0).wait(0.2);
         a.to(clip(kDrums, 1, 0.5f, 0.6f)).hold(kShift).drag(clip(kGuitar, 0, 0.75f, 0.6f), 1.1, 1).hold(0).wait(0.4);
         a.key(kDelete, 0, [](Screen& A) { A.rangeDelete(); });
       },
       [](Screen& A) { return clips(A, kDrums) >= 5; }},
      {"time.stretch", "Time", "Stretch a part of the song", "Select time, then pull the handle in the middle of its side: clips, notes and automation of all its tracks go along.",
       {{0, Key::Unknown, "pull a side of the selected time"}}, kMid, {},
       [](Act& a) {
         a.to(clip(kGuitar, 1, 0, 0.3f, 2)).hold(P).drag(clip(kBass, 1, 1, 0.7f, -1), 1.0, 1).hold(0).wait(0.3);
         a.to(onHandle(1, 0.5f)).drag(by(4, 0), 1.6);
       },
       [](Screen& A) { return A.range.on() && is(A.range.b - A.range.a, 8); }},
      {"time.zoomBox", "Time", "Zoom to a box", "Hold Z and draw a box: it fills the window, in time and in height. X goes back.",
       {{0, Key::Z}, {0, Key::Unknown, "draw a box"}}, kMid, {},
       [](Act& a) {
         a.to(clip(kVocal, 0, 0.1f, -0.1f)).keep(Key::Z, 0, [](Screen& A) { A.zoomKey = true; }).drag(clip(kGuitar, 0, 0.8f, 1.1f), 1.4);
         a.let([](Screen& A) { A.zoomKey = false; }).run([](Screen& A) { gHeard = A.boxShown(); }).wait(1.2).key(Key::X, 0, [](Screen& A) { A.zoomBoxBack(); });
       },
       [](Screen& A) { return std::exchange(gHeard, false) && A.view().ppb == 16; }},
      {"view.screens", "Time", "Screens on the number keys", "{Alt}, Shift and a number keep what the window shows: the zoom, the place, the Mixer. {Alt} and that number bring it back.",
       {{kAlt}, {0, Key::Num1}}, kWide, [](Screen& A) { A.view().ppb = 34; A.view().x0 = 8; A.viewChanged(); },
       [](Act& a) {
         a.wait(0.5).key(Key::Num1, kAlt | kShift, {}).wait(0.8).run([](Screen& A) { A.view().ppb = 12; A.view().x0 = 0; A.viewChanged(); A.toggleMixer(); }).wait(1.4);
         a.key(Key::Num1, kAlt, [](Screen& A) { A.toggleMixer(); A.view().ppb = 34; A.view().x0 = 8; A.viewChanged(); }).wait(0.8);
       },
       [](Screen& A) { return A.view().ppb == 34 && A.view().x0 == 8 && A.mixer()->hidden(); }, "view.screen1"},
      {"time.scrub", "Time", "Pull the song along by hand", "Hold Y and drag on the ruler: you hear the song under the pointer, forwards and backwards.",
       {{0, Key::Y}, {0, Key::Unknown, "drag on the ruler"}}, kMid, {},
       [](Act& a) {
         a.to(onRuler(5)).keep(Key::Y, 0, [](Screen& A) { A.setTool(Screen::Tool::Listen); }).down().to(onRuler(13), 1.6).to(onRuler(8), 1.2);
         a.run([](Screen& A) { gHeard = A.scrubbing().on; }).up().let([](Screen& A) { A.setTool(Screen::Tool::Pointer); });
       },
       [](Screen& A) { return std::exchange(gHeard, false) && !A.scrubbing().on && std::fabs(A.beatNow() - 8) < 0.3; }},
      {"clip.tempoFollow", "Time", "The tempo follows your playing", "Played without a click? Right-click the clip: Fortuan finds the beats and puts its bars onto them. The sound stays.",
       {{0, Key::Unknown, "right-click a clip, Make the tempo follow"}}, kTall, openFollow,
       [](Act& a) { a.wait(1.2).click(words("Keep")).wait(1.4); },
       [](Screen& A) { return A.song()->tempo.pts.size() > 3; }, "clip.tempoFollow"},
      {"time.loop", "Time", "Loop what is selected", "Pick a clip or a stretch of time: one key puts the loop around it.",
       {{P}, {0, Key::L}}, kMid, {},
       [](Act& a) { a.click(clip(kGuitar, 0, 0.5f, 0.6f)).wait(0.3).key(Key::L, P, [](Screen& A) { const song::Clip& c = clipOf(A, kGuitar, 0); A.loopRange(c.start, c.start + c.len); }); },
       [](Screen& A) { const song::Song* s = A.song(); return s->loopOn && is(s->loopA, 8) && is(s->loopB, 16); }, "loop.selection"},
      {"section.go", "Time", "Go to a section, or loop it", "Click a section under the ruler: the playhead goes to its start. Double-click: it goes round. Enter renames it.",
       {{0, Key::Unknown, "click a section"}, {0, Key::Unknown, "double-click it"}}, kMid,
       [](Screen& A) { A.song()->addSection("Verse", 0, 8); A.song()->addSection("Chorus", 8, 8); A.locate(2); A.edited(false); },
       [](Act& a) {
         a.click(section(1)).wait(0.2).run([](Screen& A) { gHeard = is(A.cursor(), 8) && !A.song()->loopOn; }).wait(0.8);
         a.down(1).up().down(2).up().wait(1);
       },
       [](Screen& A) { const song::Song* s = A.song(); return std::exchange(gHeard, false) && s->loopOn && is(s->loopA, 8) && is(s->loopB, 16); }, "arr.secRenameSel"},
      {"time.keepLoop", "Time", "Keep a loop by name", "Hold {Mod} and click the loop, then type a name. A thin bracket stays along the ruler: click it and that loop is back.",
       {{P}, {0, Key::Unknown, "click the loop"}}, kMid, [](Screen& A) { A.loopRange(4, 8); },
       [](Act& a) {
         a.to(onRuler(6.5)).hold(P).down().up().hold(0).wait(0.5).run([](Screen& A) { TextEvent t; t.utf8 = "Hook"; A.window()->text(t); }).wait(0.8).key(Key::Enter, 0, enter).wait(0.4);
         a.to(onRuler(12)).drag(onRuler(16), 1).wait(0.3).click(onRuler(5.5, 3));
       },
       [](Screen& A) { const song::Song* s = A.song(); return s->loops.size() == 1 && s->loops[0].name == "Hook" && s->loopOn && is(s->loopA, 4) && is(s->loopB, 8); }, "loop.keep"},
      {"time.places", "Time", "Go to a named place", "The list button over the track headers shows every section, marker and kept loop. Click a row: the playhead goes there.",
       {{0, Key::Unknown, "click the list button"}}, kMid,
       [](Screen& A) { A.song()->addSection("Verse", 0, 8); A.song()->addSection("Drop", 8, 8); A.song()->addLoop("Hook", 12, 16); A.edited(false); },
       [](Act& a) {
         a.click([](Screen& A) { const SkRect r = A.corner()->button(3); return inWin(A.corner(), r.centerX(), r.centerY()); }).wait(0.6);
         a.click([](Screen& A) {  // the kept loop, the last row
           const auto& L = A.window()->layers();
           if (L.empty() || L.back()->describe() != "Places") return A.window()->pointerPos();
           auto* l = static_cast<ui::PlacesList*>(L.back());
           const SkRect r = l->rowRect((int)l->rows().size() - 1);
           return SkPoint{r.centerX(), r.centerY()};
         }).wait(0.4);
       },
       [](Screen& A) { return is(A.cursor(), 12) && A.song()->loopOn && is(A.song()->loopB, 16); }, "arr.places"},
      {"live.parts", "Live", "Play the parts of your song", "Live lets a part go round until you choose the next one. The number keys play the parts, each from the next bar on.",
       {{kShift}, {0, Key::L}, {0, Key::Unknown, "then a number key"}}, kWide, twoParts,
       [](Act& a) {
         a.wait(0.4).key(Key::L, kShift, [](Screen& A) { A.livePlay().setOn(true, A.beatNow()); }).wait(1);
         a.key(Key::Num1, 0, [](Screen& A) { launch(A, 0); }).wait(1.2).key(Key::Num2, 0, [](Screen& A) { launch(A, 1); }).wait(3.6);
       },
       [](Screen& A) { return A.livePlay().on() && A.playing() && partNow(A) == 1; }},
      {"live.fill", "Live", "Hold a key for the Fill", "Knobs you put on the Fill jump there while you hold 0, and come back when you let go. Here it silences the drums.",
       {{0, Key::Num0}, {0, Key::Unknown, "hold it"}}, kWide,
       [](Screen& A) { twoParts(A); A.song()->setLiveFill({{knob(A, kDrums, "vol"), 0}}, "Fill"); A.livePlay().setOn(true, 0); launch(A, 0); },
       [](Act& a) {
         a.wait(1).keep(Key::Num0, 0, [](Screen& A) { A.setFill(true); }).wait(1.4).run([](Screen& A) { gHeard = A.fillOn() && is(A.volNow(A.song()->tracks[kDrums]), 0); });
         a.let([](Screen& A) { A.setFill(false); }).wait(0.8);
       },
       [](Screen& A) { return std::exchange(gHeard, false) && !A.fillOn() && !is(A.volNow(A.song()->tracks[kDrums]), 0); }, "live.fill"},
      {"live.map", "Live", "One dial for this part only", "In the Stage window press Map under a dial, then click any knob or fader. The dial moves it in that part only.",
       {{0, Key::Unknown, "Map, then click a fader"}}, kStage, onStage,
       [](Act& a) {
         const At map = stagePart([](const ui::LiveStage& W) -> const ui::View* { return W.mapButton(0); }, 0.5f, 0.5f);
         const At dial = stagePart([](const ui::LiveStage& W) -> const ui::View* { return W.dial(0); }, 0.5f, 0.4f);
         a.click(map).wait(0.5).click(volume(kDrums, 0.5f)).wait(0.6).click(map).wait(0.3).to(dial).drag(moved(0, 70), 1.4);
       },
       [](Screen& A) {
         const song::Song* S = A.song();
         const auto m = S->partMacros(0)[0];
         return m.to.size() == 1 && S->partMacros(1)[0].to.empty() && m.to[0].id == knob(A, kDrums, "vol") && A.mapping() < 0 && A.volNow(S->tracks[kDrums]) < S->tracks[kDrums].vol - 0.1;
       }, "live.stage"},
      {"live.pad", "Live", "Two knobs with one hand", "The pad in the Stage window moves what is mapped to its sides together: here the drums' volume and the vocal's pan.",
       {{0, Key::Unknown, "drag on the pad"}}, kStage,
       [](Screen& A) {
         onStage(A);
         for (auto [m, id] : {std::pair<int, std::string>{song::kPadX, knob(A, kVocal, "pan")}, {song::kPadY, knob(A, kDrums, "vol")}}) {
           A.mapPartHand(0, m);
           A.mapKnob(id);
         }
         A.mapPartHand(-1, -1);
       },
       [](Act& a) {
         auto pad = [](float x, float y) { return stagePart([](const ui::LiveStage& W) -> const ui::View* { return W.pad(); }, x, y); };
         a.to(pad(0.5f, 0.3f)).down().to(pad(0.85f, 0.8f), 1.1).to(pad(0.15f, 0.7f), 1.1).to(pad(0.2f, 0.2f), 0.9).wait(0.2).up();
       },
       [](Screen& A) { const auto m = A.song()->partMacros(0); return m[song::kPadX].v < 0.35 && m[song::kPadY].v > 0.65 && A.panNow(A.song()->tracks[kVocal]) < -0.2; }, "live.stage"},
      {"tool.borrow", "Tools", "Borrow a tool", "Hold a tool's key instead of tapping it: you have the tool until you let go, then the one from before.",
       {{0, Key::Num5}, {0, Key::Unknown, "hold it, and click"}}, kMid, {},
       [](Act& a) {
         a.to(clip(kVocal, 0, 0.35f, 0.6f)).keep(Key::Num5, 0, [](Screen& A) { A.setTool(Screen::Tool::Scissors); }).click(clip(kVocal, 0, 0.35f, 0.6f)).wait(0.2);
         a.click(clip(kGuitar, 0, 0.5f, 0.6f)).wait(0.2).let([](Screen& A) { A.setTool(Screen::Tool::Pointer); });
       },
       [](Screen& A) { return clips(A, kVocal) == 3 && clips(A, kGuitar) == 3 && A.tool == Screen::Tool::Pointer; }},
      {"tool.more", "Tools", "One more tool on a held key", "Settings > Shortcuts > Mouse tools: keys you hold and buttons of your mouse get tools of their own. Here {Mod} has the Scissors.",
       {{P}, {0, Key::Unknown, "click"}}, kMid, [](Screen& A) { A.setMoreTools({{{P, 0}, Screen::Tool::Scissors, ""}}); },
       [](Act& a) {
         a.to(clip(kVocal, 0, 0.35f, 0.6f)).hold(P).click(clip(kVocal, 0, 0.35f, 0.6f)).wait(0.2).click(clip(kGuitar, 0, 0.5f, 0.6f)).hold(0).wait(0.2);
         a.click(clip(kGuitar, 1, 0.5f, 0.6f));
       },
       [](Screen& A) { return clips(A, kVocal) == 3 && clips(A, kGuitar) == 3 && A.tool == Screen::Tool::Pointer; }, "tool.more"},
  };
  return T;
}

}  // namespace fn::tips
