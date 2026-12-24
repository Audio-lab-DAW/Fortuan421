// The note editor's bar and boxes (pianoroll/note_bars.h): typed values, the clip's box, folding to the key, what fits.
// Called at the end of pianoroll_test.cpp, with a song open.
#pragma once
#include <cmath>
#include <functional>
#include <string>

#include "arrange/arrange.h"
#include "core/app_core.h"
#include "include/core/SkSurface.h"
#include "pianoroll/note_bars.h"

struct NoteBarsRig {
  fn::AppCore& app;
  fn::ui::PianoRoll* R;
  fn::ui::ArrangeScreen* A;
  fn::song::Song* S;
  const std::string& out;
  double& now;
  std::function<void(fn::Key, uint32_t)> key;
  std::function<void(float, float)> click;
  std::function<void()> frame;
  std::function<void(double)> settle;
  std::function<void(const std::string&)> shot2;
  std::function<void(bool, const std::string&)> check;
};

inline void noteBarsReading(const std::function<void(bool, const std::string&)>& check) {
  using namespace fn;
  const auto is = [](std::optional<double> a, double b) { return a && std::fabs(*a - b) < 1e-6; };
  const song::SigMap four;
  check(pr::readPitch("C#3", 0) == 61 && pr::readPitch("db3", 0) == 61 && pr::readPitch("C♯3", 0) == 61 && pr::readPitch("A-1", 60) == 21 && pr::readPitch("61", 0) == 61, "a pitch is read by name, flat or sharp, or number");
  check(pr::readPitch("F", 62) == 65, "a name without its octave stays in the note's octave");
  check(!pr::readPitch("H3", 60) && !pr::readPitch("", 60) && !pr::readPitch("200", 60) && !pr::readPitch("C99", 60), "what is no pitch is not read");
  for (int p = 0; p < 128; ++p) if (pr::readPitch(pr::noteName(p), 0) != p) check(false, "the name " + pr::noteName(p) + " reads back");
  check(is(pr::readLength("1/8"), .5) && is(pr::readLength("3/16"), .75) && is(pr::readLength("1/8T"), 1 / 3.) && is(pr::readLength("1/4d"), 1.5) && is(pr::readLength("2 bars"), 8) && is(pr::readLength("0,5"), .5),
        "a length is read as a note value, triplet, dotted, bars or beats");
  check(!pr::readLength("1/0") && !pr::readLength("0") && !pr::readLength("x"), "what is no length is not read");
  bool back = true;
  for (double b : {.0625, .125, .25, .5, .75, 1., 1.5, 2., 3., 4., 8., 1 / 3., 2 / 3., 1 / 6.}) back &= is(pr::readLength(pr::lengthText(b)), b);
  check(back, "every length shown reads back as itself");
  back = true;
  for (double b : {0., .25, 1.5, 4., 9.75, 31.}) back &= is(pr::readStart(pr::startText(b, 16, four), 16, four), b);
  check(back && pr::startText(0, 16, four) == "1.1.1" && pr::startText(5.25, 16, four) == "2.2.2", "a start is bar.beat.sixteenth from the clip's start and reads back");
  check(is(pr::readStep("+2", false), 2) && is(pr::readStep("-1/16", true), -.25) && !pr::readStep("2", false), "+2 and -1/16 are steps, 2 is not");
}

inline void noteBarsChecks(const NoteBarsRig& t) {
  using namespace fn;
  using ui::NoteField;
  const auto& check = t.check;
  ui::PianoRoll* R = t.R;
  song::Song* S = t.S;
  noteBarsReading(check);
  if (!R->isOpen()) { check(false, "the note editor is open for the checks of its bar"); return; }
  const std::string id = R->clipId;
  const pr::Note a = [] { pr::Note n; n.s = 0; n.l = .25; n.p = 60; n.v = .8; return n; }();
  const auto put = [&] {  // three notes, all selected
    std::vector<pr::Note> v(3, a);
    for (int i = 0; i < 3; ++i) { v[i].s = R->clipOff + i; v[i].p = 60 + 4 * i; }
    S->setClipNotes(id, v, false, "t");
    R->songChanged();
    R->selectIdx({0, 1, 2}, false);
    t.frame();
  };
  const auto type = [&](NoteField::What w, const std::string& s, Key end) {
    NoteField* f = R->boxes()->field(w);
    R->boxes()->bring(f);
    t.frame();
    const SkRect r = f->winRect();
    t.click(r.centerX(), r.centerY());
    check(f->focused(), f->describe() + " takes the keyboard on a click");
    f->selectAll();
    t.app.text({s});
    t.key(end, 0);
  };
  const auto same = [](double x, double y) { return std::fabs(x - y) < 1e-6; };

  // ---- the window
  R->setHost(false);
  t.settle(.4);
  put();
  ui::NoteBoxes* B = R->boxes();
  check(B->field(NoteField::Pitch)->value() == "C3 … G#3" && B->field(NoteField::Length)->value() == "1/16", "the boxes show the range of the selected notes: " + B->field(NoteField::Pitch)->value());
  uint64_t seq = S->store().seq();
  type(NoteField::Pitch, "D3", Key::Enter);
  check(R->notes.size() == 3 && R->notes[0].p == 62 && R->notes[2].p == 70, "a typed pitch moves all of them, the lowest goes there");
  check(!B->field(NoteField::Pitch)->focused() && S->store().seq() > seq, "Enter gives the keyboard back to the notes");
  t.A->undo(); t.settle(.1);
  check(R->notes[0].p == 60 && R->notes[2].p == 68, "one undo takes it back");
  R->selectIdx({0, 1, 2}, false);
  t.frame();
  type(NoteField::Length, "1/8", Key::Tab);
  check(same(R->notes[0].l, .5) && same(R->notes[2].l, .5), "a typed length goes to every note");
  check(B->field(NoteField::Velocity)->focused(), "Tab goes on to the next number");
  B->field(NoteField::Velocity)->selectAll();
  t.app.text({"100"});
  t.key(Key::Tab, 0);
  check(same(std::round(R->notes[1].v * 127), 100) && B->field(NoteField::Pitch)->focused(), "and from the last to the first");
  t.key(Key::Up, 0);
  check(R->notes[0].p == 61 && R->notes[2].p == 69, "the Up arrow is one semitone");
  t.app.text({"zzz"});
  t.key(Key::Escape, 0);
  check(R->notes[0].p == 61 && !B->field(NoteField::Pitch)->focused(), "Escape leaves the notes as they are");
  type(NoteField::Start, "+1/8", Key::Enter);
  check(same(R->notes[0].s, R->clipOff + .5) && same(R->notes[2].s, R->clipOff + 2.5), "+1/8 moves them later together");
  type(NoteField::Pitch, "nonsense", Key::Enter);
  check(R->notes[0].p == 61 && B->field(NoteField::Pitch)->value() == "C#3 … A3", "what cannot be read changes nothing");
  t.shot2("bars-window-selected");

  // the clip's box
  const std::string was = R->clipName();
  type(NoteField::Name, "Lead line", Key::Enter);
  check(R->clipName() == "Lead line", "the clip's name is typed in its box");
  t.A->undo(); t.settle(.1);
  check(R->clipName() == was, "one undo gives the old name back");
  const bool loops = R->clipLoops();
  R->loopClip(); t.frame();
  check(R->clipLoops() != loops && B->loop->on() == R->clipLoops(), "Loop puts the song's loop around the clip");
  R->loopClip(); t.frame();

  // the triplet key
  R->snap = .25; R->refreshBar();
  R->setTriplet(true);
  check(R->isTriplet() && same(R->snap, 1 / 6.), "3 makes the grid a triplet grid");
  R->setTriplet(false);
  check(!R->isTriplet() && same(R->snap, .25), "and back");

  // ---- in the clip: always opened folded
  R->setHost(true);
  t.settle(.5);
  const int sc = R->scale, rt = R->root;
  for (int i = 0; i < (int)pr::scales().size(); ++i) if (std::string(pr::scales()[i].name) == "Major" || std::string(pr::scales()[i].name) == "major") R->scale = i;
  R->root = 0;
  check(R->scale > 0, "there is a major key");
  const auto reopen = [&] {
    R->close(); t.settle(.3);
    R->openClip(id);
    t.settle(.5);
  };
  R->setFoldMode(1); t.settle(.1);
  check(R->fold && R->foldKind == 1, "Fold shows the key's rows");
  t.shot2("bars-clip-folded");
  R->setFoldMode(0);
  reopen();
  check(R->inClip && R->fold && R->foldKind == 1, "a clip always opens folded, with a key to its rows");
  {
    const SkRect f = R->canvas()->foldCorner(), w = R->canvas()->winRect();
    t.click(w.left() + f.centerX(), w.top() + f.centerY());
    check(!R->fold, "the Fold button at the top left shows every row");
    t.click(w.left() + f.centerX(), w.top() + f.centerY());
    check(R->fold, "and folds again");
  }
  R->scale = 0;
  R->setFoldMode(0);
  reopen();
  check(R->fold && R->packed(), "without a key it opens with only the rows that hold notes");
  R->scale = sc; R->root = rt; R->setFoldMode(0); R->refreshBar();

  R->boxes()->refresh();
  for (auto& k : R->boxes()->children())
    if (!k->hidden())
      for (auto& l : k->children())
        if (const ui::Label* n = l->asLabel(); n && !l->hidden() && const_cast<ui::Label*>(n)->measure(1e4f, false, 1e4f, false).width() > l->frame().width() + 1) check(false, "in the track the name \"" + n->text() + "\" is not cut");

  // whatever the width: every control is on the bar, in the track or in More, and nothing is cut
  for (int w : {1440, 1000, 800}) {
    auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(w, 900, SkColorSpace::MakeSRGB()));
    for (int i = 0; i < 24; ++i) t.app.draw(s->getCanvas(), w, 900, 1, t.now += 1 / 60.0, true);
    std::string missing;
    const auto inMore = [&](const std::string& n) {
      std::function<bool(const std::vector<ui::MenuItem>&)> in = [&](const std::vector<ui::MenuItem>& v) {
        for (const ui::MenuItem& m : v) if (m.label.find(n) != std::string::npos || in(m.kids)) return true;
        return false;
      };
      return in(R->moreItems());
    };
    ui::NoteBar* b = R->bar();
    for (auto [v, n] : std::vector<std::pair<ui::View*, std::string>>{{b->capture, "Capture"}, {b->sound, "Hear notes"}, {b->swing, "Swing"}, {b->tool[(int)ui::PianoRoll::Tool::Mute], "Mute"},
                                                                       {b->tool[(int)ui::PianoRoll::Tool::Hand], "Hand"}, {b->tool[(int)ui::PianoRoll::Tool::Zoom], "Zoom"}})
      if (v->hidden() && !inMore(n)) missing += n + " ";
    check(missing.empty(), std::to_string(w) + " wide: what is not on the bar is in More " + missing);
    check(!b->quant->hidden() && !b->adv->hidden() && !b->strength->hidden() && !b->window_->hidden() && !b->shut->hidden(), std::to_string(w) + " wide: Quantize, Strength, Window and the X stay");
  }
  auto s = SkSurfaces::Raster(SkImageInfo::MakeN32Premul(1440, 900, SkColorSpace::MakeSRGB()));
  for (int i = 0; i < 24; ++i) t.app.draw(s->getCanvas(), 1440, 900, 1, t.now += 1 / 60.0, true);
}
