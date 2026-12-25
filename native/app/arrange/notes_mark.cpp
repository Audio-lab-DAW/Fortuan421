// Fortuan Native: notes to oneself on tracks and clips, see notes_mark.h. Nothing here runs by itself: the mark is part of
// the picture of its clip or header, the text is a layer that opens once when the pointer comes onto it (docs/perf/cpu-rules.md).
#include "arrange/notes_mark.h"

#include <yoga/Yoga.h>

#include <cmath>

#include "arrange/arrange.h"
#include "core/safe_text.h"
#include "include/core/SkCanvas.h"
#include "include/core/SkPath.h"
#include "include/core/SkRRect.h"
#include "json.h"
#include "mixer/mixer.h"

namespace fn::ui {

namespace {
constexpr float kFold = 9;
constexpr size_t kMost = 400;                 // letters
constexpr SkColor kPaper = 0xffffe08a;        // colour: note paper is yellow in every theme
constexpr SkColor kPaperUnder = 0xffc79a2e;   // colour: the turned-over side of the note paper
constexpr SkColor kPaperInk = 0xff2a2208;     // colour: ink on the note paper

SkPaint solid(SkColor c) { SkPaint p; p.setAntiAlias(true); p.setColor(c); return p; }

class Card : public Box {
 public:
  explicit Card(const std::string& t) : Box(Box::None) {
    padding(6, 9);
    YGNodeStyleSetMaxWidth(node(), 240);
    movable = false;
    question = true;
    add<Label>(t, 1, Label::Custom)->colorFn = [](const Theme&) { return kPaperInk; };
  }
  bool hitSelf(SkPoint) const override { return false; }  // it lies beside the mark and never takes the pointer from it
  void paint(SkCanvas* c, const Ctx&) override { c->drawRRect(SkRRect::MakeRectXY(bounds(), 4, 4), solid(kPaper)); }
};
}  // namespace

SkRect NoteMarks::fold(const SkRect& r) {
  return r.width() < 2 * kFold || r.height() < kFold + 3 ? SkRect::MakeEmpty() : SkRect::MakeXYWH(r.right() - kFold, r.top(), kFold, kFold);
}
SkRect NoteMarks::clipMark(const SkRect& r) {
  if (r.width() < 26 || r.height() < 16) return SkRect::MakeEmpty();
  const float in = r.width() < 40 ? 12 : 19;  // clear of the corner, also of the large one
  return SkRect::MakeXYWH(r.right() - in - kFold, r.top() + 3.5f, kFold, kFold);
}
bool NoteMarks::has(const song::Clip& c) { return !c.note.empty(); }

void NoteMarks::drawMark(SkCanvas* c, const SkRect& m) {
  if (m.isEmpty()) return;
  const float q = 3.5f;  // its turned corner
  SkPath p;
  p.moveTo(m.left(), m.top());
  p.lineTo(m.right() - q, m.top());
  p.lineTo(m.right(), m.top() + q);
  p.lineTo(m.right(), m.bottom());
  p.lineTo(m.left(), m.bottom());
  p.close();
  c->drawPath(p, solid(kPaper));
  SkPath t;
  t.moveTo(m.right() - q, m.top());
  t.lineTo(m.right(), m.top() + q);
  t.lineTo(m.right() - q, m.top() + q);
  t.close();
  c->drawPath(t, solid(kPaperUnder));
}

void NoteMarks::draw(SkCanvas* c, const SkRect& r) {
  const SkRect f = fold(r);
  if (f.isEmpty()) return;
  SkPath p;
  p.moveTo(f.left(), f.top());
  p.lineTo(f.right(), f.top());
  p.lineTo(f.right(), f.bottom());
  p.close();
  c->drawPath(p, solid(kPaper));
  SkPaint e = solid(kPaperUnder);
  e.setStyle(SkPaint::kStroke_Style);
  e.setStrokeWidth(1);
  c->drawLine(f.left(), f.top(), f.right(), f.bottom(), e);
}

std::string NoteMarks::text(bool track, const std::string& id) const {
  const song::Song* S = fA->song();
  int t = -1, c = -1;
  if (!S || id.empty()) return "";
  if (track) return (t = S->trackIndex(id)) < 0 ? "" : S->tracks[t].note;
  return S->findClip(id, t, c) ? S->tracks[t].clips[c].note : "";
}

View* NoteMarks::card() const { return fCard && fA->window() && fA->window()->hasLayer(fCard) ? fCard : nullptr; }

void NoteMarks::leave() {
  if (View* v = card()) fA->window()->closeLayer(v);
  fCard = nullptr;
  fOver.clear();
}

void NoteMarks::move(View* v, bool track, const std::string& id, const SkRect& r, SkPoint p) {
  const SkRect f = id.empty() ? SkRect::MakeEmpty() : track ? fold(r) : clipMark(r);
  const std::string t = !f.isEmpty() && f.makeOutset(2, 2).contains(p.x(), p.y()) ? text(track, id) : "";
  if (t.empty()) { if (!fOver.empty()) leave(); return; }
  if (fOver == id) return;
  leave();
  if (fBox && fA->window()->hasLayer(fBox)) return;  // it is being written
  fOver = id;
  const SkRect w = v->winRect();
  fCard = fA->window()->openLayer(std::make_unique<Card>(t), {w.left() + f.right() + 6, w.top() + f.top()}, false, false);
}

void NoteMarks::press(View* v, bool track, const std::string& id, const SkRect& r, SkPoint p) {
  leave();
  fPress.clear();
  const SkRect f = id.empty() ? SkRect::MakeEmpty() : track ? fold(r) : clipMark(r);
  if (f.isEmpty() || !f.makeOutset(1, 1).contains(p.x(), p.y()) || text(track, id).empty()) return;
  fPress = id;
  fPressTrack = track;
  fAt = p;
  const SkRect w = v->winRect();
  fOpen = {w.left() + f.right() + 6, w.top() + f.top()};
}

bool NoteMarks::release(View*, SkPoint p) {
  const std::string id = std::exchange(fPress, {});
  if (id.empty() || std::hypot(p.x() - fAt.x(), p.y() - fAt.y()) > 3) return false;  // it was a drag from the mark
  return edit(fPressTrack, id, fOpen) != nullptr;
}

View* NoteMarks::edit(bool track, const std::string& id, SkPoint at) {
  Window* w = fA->window();
  song::Song* S = fA->song();
  int t = -1, ci = -1;
  if (!w || !S || (track ? (t = S->trackIndex(id)) < 0 : !S->findClip(id, t, ci))) return nullptr;
  leave();
  if (fBox && w->hasLayer(fBox)) w->closeLayer(fBox);
  const std::string name = track ? S->tracks[t].name : S->tracks[t].clips[ci].name, was = text(track, id);
  auto box = std::make_unique<Box>(Box::Panel, 8, true);
  Box* b = box.get();
  b->padding(10).gap(6).width(320);
  b->question = true;
  b->add<Label>("Note on " + (name.empty() ? std::string(track ? "track" : "clip") : name), 1, Label::Lab)->oneLine();
  TextField* tf = b->add<TextField>(was, "A note to yourself", 300);
  View* row = b->add<View>();
  row->row().justify(2).gap(8);
  auto put = [a = fA, w, b, track, id, was](std::string v) {
    v = utf8::cut(v, track ? 160 : kMost);  // a track's note is the Mixer's, which keeps 160 letters
    if (song::Song* S = a->song(); S && v != was) {
      int t = -1, ci = -1;
      if (track && (t = S->trackIndex(id)) >= 0) {
        S->label("Note on " + S->tracks[t].name);
        S->setNote(t, v);
        a->edited(false);
        if (!a->mixer()->hidden()) a->mixer()->valuesChanged();
      } else if (!track && S->findClip(id, t, ci)) {
        std::vector<std::string> ids = {id};  // a repeated clip is one clip: every repeat keeps the note
        if (const int ch = S->tracks[t].clips[ci].chain; ch >= 0) { ids.clear(); for (const song::Clip& c : S->tracks[t].clips) if (c.chain == ch) ids.push_back(c.id); }
        const size_t steps = S->history().undoSteps().size();
        for (const std::string& k : ids)
          S->editClip(k, v.empty() ? "Remove the note" : "Note on clip", [&](fm::Value& c) {
            c = v.empty() ? fm::objWithout(c, fm::key("note")) : fm::objWith(c, fm::key("note"), fm::Value::str(v));
            return true;
          });
        if (ids.size() > 1) S->squashSince(steps, v.empty() ? "Remove the note" : "Note on clip");
        a->edited(false);
      }
    }
    if (w->hasLayer(b)) w->closeLayer(b);
  };
  if (!was.empty()) row->add<Button>("Remove", [put] { auto f = put; f(""); });
  Button* ok = row->add<Button>("Keep", [put, tf] { auto f = put; f(tf->value()); });
  ok->setOn(true);
  tf->onEnter = [put](const std::string& v) { auto f = put; f(v); };
  fBox = w->openLayer(std::move(box), at, false, true);
  tf->focus();
  return fBox;
}

}  // namespace fn::ui
