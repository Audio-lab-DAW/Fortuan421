// Fortuan Native: the "Add audio" window of the old web app (impAsk, importFiles). Every file dropped on the arrangement or
// picked for it asks: add it as audio, split it into stems, or turn it into notes, and whether the song takes over its tempo.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>

#include "ai/ai.h"
#include "arrange/arrange.h"
#include "core/ui/widgets.h"
#include "files/audio.h"
#include "files/files.h"
#include "include/core/SkCanvas.h"
#include "rest/audio_notes.h"
#include "rest/clip_menu.h"
#include "rest/rest_util.h"
#include "yoga/Yoga.h"

namespace fn::rest {
using ui::Label;

namespace {

struct Ask {
  std::vector<std::string> paths;
  size_t at = 0;
  int track = -1;
  double beat = 0;
  enum Mode { Add, Stems, Midi } mode = Add;
  bool all = false, takeTempo = false;
  int placed = 0;
  std::string stemsOf, midiOf, err;  // the first clip that goes on to its window
};

class ChoiceRow : public ui::View {
 public:
  ChoiceRow(const std::string& title, const std::string& about, std::function<void()> f) : fF(std::move(f)), fTitle(title) {
    padding(8, 12).gap(2);
    YGNodeStyleSetPadding(node(), YGEdgeLeft, 34);
    add<Label>(title, 3, Label::Ink, 600)->lines(1);
    add<Label>(about, 1, Label::Mut)->lines(2);
  }
  void setOn(bool on) { if (on != fOn) { fOn = on; invalidate(); } }
  bool on() const { return fOn; }
  std::string describe() const override { return fTitle; }
  bool pointer(const PointerEvent& e, SkPoint) override {
    if (e.kind == PointerEvent::Down && e.button == 0) { fF(); return true; }
    return e.kind == PointerEvent::Up;
  }
  void paint(SkCanvas* c, const Ctx& x) override {
    SkPaint p;
    p.setAntiAlias(true);
    p.setColor(ui::withAlpha(fOn ? x.th.accentFill : x.th.ink, fOn ? 0.22f : hovered() ? 0.08f : 0.04f));
    c->drawRoundRect(bounds(), x.th.radius, x.th.radius, p);
    p.setStyle(SkPaint::kStroke_Style);
    p.setStrokeWidth(1.5f);
    p.setColor(fOn ? x.th.accent : x.th.mut);
    c->drawCircle(18, bounds().centerY(), 6, p);
    if (!fOn) return;
    p.setStyle(SkPaint::kFill_Style);
    c->drawCircle(18, bounds().centerY(), 3, p);
  }

 private:
  std::function<void()> fF;
  std::string fTitle;
  bool fOn = false;
};

void next(AppCore& app, std::shared_ptr<Ask> q);

std::string stemOf(const std::string& path) { const auto s = std::filesystem::u8path(path).stem().u8string(); return {s.begin(), s.end()}; }

void place(AppCore& app, Ask& q, const files::Pcm& a, double tempo) {
  ui::ArrangeScreen* A = app.arrangement();
  song::Song* S = A->song();
  if (!S) return;
  const size_t steps = S->history().undoSteps().size();
  if (tempo > 0) A->setBpm(tempo);
  std::string id = app.fileServices().placePcm(a, stemOf(q.paths[q.at]), q.track, q.beat, q.err);
  if (id.empty()) return;
  if (tempo > 0) S->squashSince(steps, "Add audio");
  ++q.placed;
  q.track = A->selTrack;  // the next file goes after this one, on the same track
  int t, c;
  q.beat = S->findClip(id, t, c) ? S->tracks[(size_t)t].clips[(size_t)c].start + S->tracks[(size_t)t].clips[(size_t)c].len : q.beat;  // (warped it may be longer or shorter than its file)
  if (q.mode == Ask::Stems && q.stemsOf.empty()) q.stemsOf = id;
  if (q.mode == Ask::Midi && q.midiOf.empty()) q.midiOf = id;
}

void finish(AppCore& app, const Ask& q) {
  song::Song* S = songOf(app);
  if (!q.placed) {
    if (!q.err.empty()) app.ui().notify("Could not add the audio: " + q.err, 3);
    return;
  }
  std::string say = "Placed " + std::to_string(q.placed) + " audio file" + (q.placed == 1 ? "" : "s");
  if (!q.err.empty()) say += ", another one could not be read: " + q.err;
  const bool more = q.placed > 1 && (!q.stemsOf.empty() || !q.midiOf.empty());
  if (more) say += ". For the others: right-click the clip";
  app.ui().notify(say, q.err.empty() ? 1 : 2);
  if (!q.midiOf.empty()) openAudioToMidi(app, q.midiOf);
  int t, c;
  if (!q.stemsOf.empty() && app.ai() && S && S->findClip(q.stemsOf, t, c)) app.ai()->openSplit(S->wavPath(S->tracks[t].clips[c].buf), q.stemsOf);
}

class AddAudio : public Sheet {
 public:
  AddAudio(AppCore& app, std::shared_ptr<Ask> q, files::Pcm a) : Sheet("Add \xE2\x80\x9C" + stemOf(q->paths[q->at]) + "\xE2\x80\x9D", 460), fApp(app), fQ(std::move(q)), fA(std::move(a)) {
    song::Song* S = songOf(app);
    fBpm = guessBpm(fA.L, fA.sr);
    const int secs = (int)(fA.frames() / fA.sr);
    char s[120];
    std::snprintf(s, sizeof s, "%d:%02d  \xC2\xB7  %s  \xC2\xB7  %g kHz", secs / 60, secs % 60, fA.R.empty() ? "mono" : "stereo", std::round(fA.sr / 100) / 10);
    std::string info = s;
    if (fBpm > 0) { std::snprintf(s, sizeof s, "  \xC2\xB7  about %g BPM", fBpm); info += s; }
    body->add<Label>(info, 2, Label::Mut)->lines(1);
    const char* rows[3][2] = {{"Add as audio", "Put it on an audio track as it is."},
                              {"Split into stems", "Drums, bass, vocals and the rest, each on its own track."},
                              {"Convert to MIDI", "Turn the melody, chords or drums into notes you can edit."}};
    for (int i = 0; i < 3; ++i) fRows[i] = body->add<ChoiceRow>(rows[i][0], rows[i][1], [this, i] { pick(i); });
    pick(0);
    auto check = [this](const std::string& text, bool on) {
      View* r = body->add<View>();
      r->row().alignItems(1).gap(8);
      ui::Toggle* t = r->add<ui::Toggle>(on);
      r->add<Label>(text, 2, Label::Lab)->lines(2).shrink(1);
      return t;
    };
    bool clips = false;
    if (S) for (auto& t : S->tracks) clips |= !t.clips.empty();
    if (S && fBpm > 0 && std::fabs(fBpm - S->bpm) > 1e-6) {
      std::snprintf(s, sizeof s, "Set the project tempo to %g BPM (now %g)%s", fBpm, S->bpm, clips ? ". Existing clips keep their bar positions" : "");
      fTempo = check(s, !clips);
    }
    if (fQ->paths.size() > fQ->at + 1) fAll = check("Do the same for the other files I dropped", true);
    View* b = body->add<View>();
    b->row().gap(6).justify(2);
    b->add<ui::Button>("Cancel", [this] { cancel(); });
    b->add<ui::Button>("Continue", [this] { go(); })->setOn(true);
  }
  std::string describe() const override { return "Add audio"; }
  bool canFocus() const override { return true; }
  bool key(const KeyEvent& e) override {
    if (e.key == Key::Enter) { go(); return true; }
    return Sheet::key(e);
  }

 private:
  void pick(int i) {
    fMode = i;
    for (int k = 0; k < 3; ++k) if (fRows[k]) fRows[k]->setOn(k == i);
  }
  // this file is left out, and so are the ones after it
  void cancel() {
    AppCore& app = fApp;
    auto q = fQ;
    close();
    if (q->placed) finish(app, *q);
  }
  void go() {
    AppCore& app = fApp;
    auto q = fQ;
    const files::Pcm a = std::move(fA);
    q->mode = (Ask::Mode)fMode;
    q->all = fAll && fAll->on();
    q->takeTempo = fTempo && fTempo->on();
    const double tempo = q->takeTempo ? fBpm : 0;
    close();
    place(app, *q, a, tempo);
    ++q->at;
    next(app, q);
  }
  AppCore& fApp;
  std::shared_ptr<Ask> fQ;
  files::Pcm fA;
  double fBpm = 0;
  int fMode = 0;
  ChoiceRow* fRows[3] = {};
  ui::Toggle *fTempo = nullptr, *fAll = nullptr;
};

void next(AppCore& app, std::shared_ptr<Ask> q) {
  for (; q->at < q->paths.size(); ++q->at) {
    files::Pcm a;
    std::string err;
    if (!app.fileServices().readForSong(q->paths[q->at], a, err) || a.L.empty()) { q->err = err.empty() ? "it is empty" : err; continue; }
    if (q->all) { place(app, *q, a, 0); continue; }  // the song has one tempo: only the first file sets it
    Sheet* s = openSheet(app, "addAudio", std::make_unique<AddAudio>(app, q, std::move(a)));
    s->focus();
    return;
  }
  finish(app, *q);
}

}  // namespace

void addAudioFiles(AppCore& app, std::vector<std::string> paths, int track, double beat) {
  if (paths.empty()) return;
  if (!songOf(app)) { needSong(app); return; }
  auto q = std::make_shared<Ask>();
  q->paths = std::move(paths);
  q->track = track;
  q->beat = std::max(0.0, beat);
  next(app, q);
}

}  // namespace fn::rest
