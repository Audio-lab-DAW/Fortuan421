// The note editor's boxes (see note_bars.h): the clip, the key, the selected notes as typed numbers, the note tools.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "arrange/arrange.h"
#include "core/ui/label_text.h"
#include "include/core/SkRRect.h"
#include "pianoroll/note_bars.h"

// =====================================================================================================================
// what is typed
namespace fn::pr {
namespace {
std::string tidy(const std::string& s) {  // small letters, no spaces, the real sharp and flat as # and b
  std::string o;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s.compare(i, 3, "♯") == 0) { o += '#'; i += 2; continue; }
    if (s.compare(i, 3, "♭") == 0) { o += 'b'; i += 2; continue; }
    if (s.compare(i, 3, "−") == 0) { o += '-'; i += 2; continue; }
    if (s[i] == ' ' || s[i] == '\t') continue;
    o += s[i] == ',' ? '.' : (char)std::tolower((unsigned char)s[i]);
  }
  return o;
}
std::optional<double> number(const std::string& s) {
  if (s.empty() || s.size() > 12 || s.find_first_not_of("0123456789.") != std::string::npos || std::count(s.begin(), s.end(), '.') > 1 || s == ".") return {};
  return std::atof(s.c_str());
}
}  // namespace

std::optional<int> readPitch(const std::string& text, int now) {
  const std::string s = tidy(text);
  if (s.empty()) return {};
  if (std::isdigit((unsigned char)s[0])) {
    const auto n = number(s);
    return n && *n <= 127 && *n == std::floor(*n) ? std::optional<int>((int)*n) : std::nullopt;
  }
  static const int kOf[] = {9, 11, 0, 2, 4, 5, 7};  // a..g
  if (s[0] < 'a' || s[0] > 'g') return {};
  int p = kOf[s[0] - 'a'], oct = noteOctave(now);
  size_t i = 1;
  if (i < s.size() && (s[i] == '#' || s[i] == 'b')) p += s[i++] == '#' ? 1 : -1;
  if (i < s.size()) {
    const bool minus = s[i] == '-';
    const auto n = number(s.substr(i + minus));
    if (!n || *n != std::floor(*n) || *n > 10) return {};
    oct = minus ? -(int)*n : (int)*n;
  }
  p = noteInOctave(p, oct);
  return p >= 0 && p <= 127 ? std::optional<int>(p) : std::nullopt;
}

std::string lengthText(double b) {
  const auto is = [](double a, double c) { return std::fabs(a - c) < 1e-4; };
  char t[32];
  if (b >= 4 - 1e-4 && is(b / 4, std::round(b / 4))) {
    std::snprintf(t, sizeof t, is(b, 4) ? "1/1" : "%d/1", (int)std::lround(b / 4));
    return t;
  }
  for (int d : {2, 4, 8, 16, 32, 64, 128}) {
    const double n = b / 4 * d;
    if (n > 0.5 && n < 16 && is(n * 4 / d, std::round(n) * 4 / d) && std::round(n) > 0) { std::snprintf(t, sizeof t, "%d/%d", (int)std::lround(n), d); return t; }
  }
  for (int d : {2, 4, 8, 16, 32, 64})
    if (is(b * 1.5, 4.0 / d)) { std::snprintf(t, sizeof t, "1/%dT", d); return t; }
  std::snprintf(t, sizeof t, "%.2f", b);
  return t;
}

std::optional<double> readLength(const std::string& text) {
  std::string s = tidy(text);
  double unit = 1;  // a plain number is beats
  for (auto [word, u] : {std::pair{"bars", 4.0}, {"bar", 4.0}, {"beats", 1.0}, {"beat", 1.0}}) {
    const size_t n = std::string(word).size();
    if (s.size() > n && s.compare(s.size() - n, n, word) == 0) { s.resize(s.size() - n); unit = u; break; }
  }
  if (const size_t k = s.find('/'); k != std::string::npos) {
    double by = 1;
    if (s.back() == 't') { by = 2 / 3.0; s.pop_back(); }
    else if (s.back() == 'd' || s.back() == '.') { by = 1.5; s.pop_back(); }
    const auto n = number(s.substr(0, k)), d = number(s.substr(k + 1));
    if (!n || !d || *d <= 0 || *n <= 0) return {};
    return *n / *d * 4 * by;
  }
  const auto n = number(s);
  return n && *n > 0 ? std::optional<double>(*n * unit) : std::nullopt;
}

namespace {
// the clip's bars: the song's bar lines when it starts on one, else bars counted from its own start (as its ruler does)
double barAt(int k, double clipStart, const song::SigMap& sig, double* len, double* beat) {
  const song::SigMap::Pos first = sig.pos(std::max(0.0, clipStart) + 1e-6);
  const bool on = first.in < 1e-4;
  const double a = on ? sig.barStart(first.bar + k) - clipStart : k * first.len;
  const song::SigMap::Pos p = on ? sig.pos(clipStart + a + 1e-6) : first;
  *len = p.len;
  *beat = p.sig ? 4.0 / p.sig->d : 1;
  return a;
}
}  // namespace

std::string startText(double b, double clipStart, const song::SigMap& sig) {
  int bar = 0;
  double len, beat, a = barAt(0, clipStart, sig, &len, &beat);
  if (b < 0) { char t[32]; std::snprintf(t, sizeof t, "-%.2f", -b); return t; }  // hidden before the clip's start
  while (bar < 100000 && b >= a + len - 1e-4) a = barAt(++bar, clipStart, sig, &len, &beat);
  double in = std::max(0.0, b - a) + 1e-5;
  const int bt = (int)(in / beat);
  in -= bt * beat;
  const int six = (int)(in * 4);
  const int rest = (int)std::lround((in - six * 0.25) * 960);
  char t[48];
  if (rest > 0) std::snprintf(t, sizeof t, "%d.%d.%d.%d", bar + 1, bt + 1, six + 1, rest);
  else std::snprintf(t, sizeof t, "%d.%d.%d", bar + 1, bt + 1, six + 1);
  return t;
}

std::optional<double> readStart(const std::string& text, double clipStart, const song::SigMap& sig) {
  const std::string s = tidy(text);
  int v[4] = {1, 1, 1, 0}, n = 0;
  for (size_t i = 0; i <= s.size();) {
    const size_t e = std::min(s.find('.', i), s.size());
    const std::string w = s.substr(i, e - i);
    if (n > 3 || w.empty() || w.size() > 5 || w.find_first_not_of("0123456789") != std::string::npos) return {};
    v[n++] = std::atoi(w.c_str());
    i = e + 1;
  }
  if (!n || v[0] < 1 || v[1] < 1 || v[2] < 1) return {};
  double len, beat;
  const double a = barAt(v[0] - 1, clipStart, sig, &len, &beat);
  return a + (v[1] - 1) * beat + (v[2] - 1) * 0.25 + v[3] / 960.0;
}

std::optional<double> readStep(const std::string& text, bool notes) {
  const std::string s = tidy(text);
  if (s.size() < 2 || (s[0] != '+' && s[0] != '-')) return {};
  const auto v = notes ? readLength(s.substr(1)) : number(s.substr(1));
  return v ? std::optional<double>(s[0] == '-' ? -*v : *v) : std::nullopt;
}
}  // namespace fn::pr

namespace fn::ui {
using fm::Value;

namespace {
constexpr float kIn = 10, kHead = 24, kRow = 24, kRowGap = 5, kKeyH = 22, kBoxGap = 7;
constexpr const char* kFieldName[] = {"Pitch", "Start", "Length", "Velocity", "Name"};
void put(View* v, float l, float t, float w, float h) {
  YGNodeStyleSetPositionType(v->node(), YGPositionTypeAbsolute);
  YGNodeStyleSetPosition(v->node(), YGEdgeLeft, l);
  YGNodeStyleSetPosition(v->node(), YGEdgeTop, t);
  v->width(w);
  v->height(h);
}
SkPoint under(const View* b) { const SkRect r = b->winRect(); return {r.left(), r.bottom() + 4}; }
struct Range { bool any = false; int p0 = 127, p1 = 0; double s0 = 1e18, l0 = 1e18, l1 = 0, v0 = 2, v1 = 0; };
Range rangeOf(const PianoRoll* R) {
  Range r;
  for (int i : R->selected()) {
    const pr::Note& n = R->notes[(size_t)i];
    r.any = true;
    r.p0 = std::min(r.p0, n.p); r.p1 = std::max(r.p1, n.p);
    r.s0 = std::min(r.s0, n.s);
    r.l0 = std::min(r.l0, n.l); r.l1 = std::max(r.l1, n.l);
    r.v0 = std::min(r.v0, n.v); r.v1 = std::max(r.v1, n.v);
  }
  return r;
}
int as127(double v) { return std::clamp((int)std::lround(v * 127), 1, 127); }
std::string span(const std::string& a, const std::string& b) { return a == b ? a : a + " … " + b; }
}  // namespace

// =====================================================================================================================
// a field
NoteField::NoteField(NoteBoxes* b, What w) : TextField("", kFieldName[w], 80), what(w), fB(b) {
  height(kRow - 2);
  static const char* kTips[] = {
      "The lowest selected note: type a name (C#5) or +2, -12; the others move with it",
      "Where the first selected note starts: bar.beat.sixteenth, or +1/8 to move them all",
      "How long the selected notes are: 1/8, 3/16, 1/8T, 2 bars, or +1/16 to make each longer",
      "How hard the selected notes play, 1 to 127, or +10, -10 for each of them", "The clip's name"};
  tip = kTips[w];
  onEnter = [this](const std::string&) { done(); fB->roll()->canvas()->focus(); };
}

std::string NoteField::hintAt(SkPoint) const { return what == Name ? "Enter: done · Esc: back" : "Type a value, +2 or -2 · Up or down: one step · Shift: a big step · Tab: the next one"; }

void NoteField::show(const std::string& t, bool on, float f) {
  if (enabled() != on) setEnabled(on);
  if (f != fFill) { fFill = f; invalidate(); }
  const bool typed = focused() && value() != fShown;
  if (t == fShown && !typed && value() == t) return;
  fShown = t;
  if (typed) return;  // being typed: what is there stays
  setValue(t);
  if (focused()) selectAll();
}

void NoteField::done() {
  if (value() == fShown) return;
  const std::string t = value();
  setValue(fShown);  // what the notes make of it comes back through show()
  fB->take(this, t);
}

void NoteField::focusChanged() {
  if (focused()) selectAll(); else done();
  TextField::focusChanged();
}

bool NoteField::key(const KeyEvent& e) {
  if (e.key == Key::Tab && !(e.mods & (kPrimary | kAlt))) { done(); fB->next(this, e.mods & kShift ? -1 : 1); return true; }
  if (e.key == Key::Escape) { setValue(fShown); fB->roll()->canvas()->focus(); return true; }
  if (what != Name && (e.key == Key::Up || e.key == Key::Down)) { done(); fB->step(this, e.key == Key::Up ? 1 : -1, e.mods & kShift); return true; }
  return TextField::key(e);
}

void NoteField::paint(SkCanvas* c, const Ctx& x) {
  if (focused()) { TextField::paint(c, x); return; }
  const SkRect b = bounds();
  const SkRRect rr = SkRRect::MakeRectXY(b.makeInset(0.5f, 0.5f), cardCorner(5), cardCorner(5));
  c->drawRRect(rr, fillP(pageC(0xff0c0e14)));
  c->save();
  c->clipRRect(rr, true);
  if (fFill >= 0 && enabled()) c->drawRect(SkRect::MakeWH(b.width() * fFill, b.height()), fillP(withAlpha(x.th.accent, 0.42f)));
  c->restore();
  c->drawRRect(rr, picStroke(pageC(hovered() && enabled() ? 0x40ffffff : 0x18ffffff), 1));
  const std::string t = enabled() ? value() : "–";
  float fs = 11;
  while (fs > 8 && textW(x, t, fs, true) > b.width() - 14) fs -= 0.5f;  // a long range is written smaller, never cut
  textAt(c, x, t, 7, b.centerY() + fs * 0.36f, fs, enabled() ? pageC(0xffe3e7f0) : x.th.dis, what != Name);
}

// =====================================================================================================================
// the boxes
NoteKey* NoteBoxes::make(Ic ic, const char* name, bool drop, bool isBare, std::function<void()> f, const std::string& t) {
  // the notes keep the keyboard: Delete after a click here removes notes, never the clip
  NoteKey* k = add<NoteKey>(ic, name, drop, nullptr);
  k->onClick = [this, f = std::move(f)] { fR->canvas()->focus(); if (f) f(); };
  k->bare(isBare);
  k->tip = t;
  return k;
}

NoteBoxes::NoteBoxes(PianoRoll* r, Host h) : fR(r), fHost(h) {
  YGNodeStyleSetPositionType(node(), YGPositionTypeAbsolute);
  outset = 2;
  if (h == Window) {
    fField[NoteField::Name] = add<NoteField>(this, NoteField::Name);
    version = make(Ic::None, "A", false, false, [this] { openMenu(*window(), fR->versionItems(), under(version)); }, "The clip's version: keep other notes for it and switch between them");
    YGNodeStyleSetPadding(version->node(), YGEdgeLeft, 2);
    YGNodeStyleSetPadding(version->node(), YGEdgeRight, 2);
    loop = make(Ic::Loop, "Loop", false, false, [this] { fR->loopClip(); }, "Loop: the song's loop goes around this clip; again switches it off");
    bars = make(Ic::None, "4 bars", true, false, [this] { openMenu(*window(), fR->lengthItems(), under(bars)); }, "How long the clip is");
  }
  if (h == Track) {
    key = make(Ic::Keys, "No key", true, false, [this] { fR->keyMenu(under(key)); }, "The song's key: rows outside it are darker, notes outside it get a mark");
    lock = make(Ic::Lock, "Scale lock", false, true, [this] { fR->scaleLock = !fR->scaleLock; fR->refreshBar(); }, "Scale lock: the keyboard piano plays only notes of the key");
    chord = make(Ic::Chord, "Chords", true, true, [this] { openMenu(*window(), fR->chordItems(), under(chord)); }, "Chords: Draw and Paint write a whole chord, or one key of the keyboard piano plays one");
    foldKey = make(Ic::Fold, "Fold", false, false, [this] { fR->setFold(!fR->foldOn()); }, "Fold: only the rows of the key and the rows that hold notes. Right-click: which rows");
    foldKey->onRightClick = [this] { openMenu(*window(), fR->foldItems(), under(foldKey)); };
    foldKey->cmd = "note.fold";
  }
  for (int i = 0; i < 4; ++i) {
    fNames[i] = add<Label>(kFieldName[i], 2, Label::Lab);
    fNames[i]->oneLine();
    fField[i] = add<NoteField>(this, (NoteField::What)i);
  }
  if (h == Pop) return;
  NoteKey* sh = make(Ic::None, "Shape", false, false, nullptr, "Strum chords, flip pitches, reverse, or move an octave up or down");
  sh->onClick = [this, sh] { fR->canvas()->focus(); openMenu(*window(), fR->shapeItems(), under(sh)); };
  fTools.push_back({-2, sh});
  for (int w : {(int)PianoRoll::WFeel, (int)PianoRoll::WChance, (int)PianoRoll::WSlide, -1, (int)PianoRoll::WSing})
    fTools.push_back({w, make(Ic::None, PianoRoll::winName(w), false, false, [this, w] { fR->openFx(w); }, PianoRoll::winTip(w))});
  for (auto& t : fTools) {  // the name is in the middle of a key half a box wide: no room is kept beside it
    YGNodeStyleSetPadding(t.second->node(), YGEdgeLeft, 2);
    YGNodeStyleSetPadding(t.second->node(), YGEdgeRight, 2);
  }
}

NoteKey* NoteBoxes::note(int w) const {
  for (auto [k, b] : fTools) if (k == w) return b;
  return nullptr;
}

float NoteBoxes::lay(float w, float room) {
  float head = kHead, row = kRow, gap = kRowGap, apart = kBoxGap, foot = kIn, boxH[kBoxes];
  auto sizes = [&] {
    boxH[Clip] = head + row + gap + kKeyH + foot;
    boxH[Keys] = head + 2 * kKeyH + gap + foot;
    boxH[Selected] = head + 4 * row + 3 * gap + foot - 2;
    boxH[NoteTools] = head + 3 * kKeyH + 2 * gap + foot;
  };
  sizes();
  fOn[Clip] = fHost == Window;
  fOn[Keys] = fHost == Track;
  fOn[Selected] = true;
  fOn[NoteTools] = fHost != Pop;
  auto need = [&] { float h = -apart; for (int i = 0; i < kBoxes; ++i) if (fOn[i]) h += boxH[i] + apart; return std::max(0.f, h); };
  const auto close = [&](bool on) { head = on ? 21 : kHead; row = on ? 22 : kRow; gap = on ? 3 : kRowGap; apart = on ? 5 : kBoxGap; foot = on ? 7 : kIn; sizes(); };
  if (need() > room) close(true);  // closer together before one has to go
  for (int i : {(int)NoteTools, (int)Selected, (int)Keys})
    if (need() > room && fHost != Window) fOn[i] = false;  // the window's column scrolls instead
  close(false);
  if (need() > room) close(true);
  float y = 0;
  for (int i = 0; i < kBoxes; ++i) {
    fBox[i] = fOn[i] ? SkRect::MakeXYWH(0, y, w, boxH[i]) : SkRect::MakeEmpty();
    if (fOn[i]) y += boxH[i] + apart;
  }
  const float in = w - 2 * kIn;
  if (fHost == Window) {
    const float t = fBox[Clip].top() + head, lw = loop->keyW();
    put(fField[NoteField::Name], kIn + 18, t, in - 18 - 28, kRow - 2);
    version->label()->center();
    put(version, w - kIn - 24, t, 24, kRow - 2);
    put(loop, kIn, t + row + gap, lw, kKeyH);
    put(bars, kIn + lw + 4, t + row + gap, std::min(in - lw - 4, bars->keyW()), kKeyH);
  }
  if (fHost == Track) {
    for (NoteKey* k : {key, lock, chord, foldKey}) k->setHidden(!fOn[Keys]);
    const float t = fBox[Keys].top() + head, u = t + kKeyH + gap;
    put(key, kIn, t, std::min(in, key->keyW()), kKeyH);
    put(lock, kIn, u, 24, kKeyH);
    put(chord, kIn + 28, u, 34, kKeyH);
    put(foldKey, kIn + 66, u, foldKey->keyW(), kKeyH);
  }
  const float lab = w < 150 ? 50 : 60;
  for (int i = 0; i < 4; ++i) {
    fNames[i]->setHidden(!fOn[Selected]);
    fField[i]->setHidden(!fOn[Selected]);
    const float t = fBox[Selected].top() + head - 2 + i * (row + gap);
    put(fNames[i], kIn, t, lab - 4, kRow - 2);
    put(fField[i], kIn + lab, t, in - lab, kRow - 2);
  }
  const float half = std::floor((in - 5) / 2);
  for (size_t i = 0; i < fTools.size(); ++i) {
    fTools[i].second->setHidden(!fOn[NoteTools]);
    fTools[i].second->label()->center();
    put(fTools[i].second, kIn + (i % 2) * (half + 5), fBox[NoteTools].top() + head + (i / 2) * (kKeyH + gap), half, kKeyH);
  }
  invalidate();
  return std::max(0.f, y - apart);
}

void NoteBoxes::refresh() {
  bool wide = false;
  auto say = [&](NoteKey* k, const std::string& t) { if (k->label()->text() != t) { k->setText(t); wide = true; } };
  if (key) {
    say(key, fR->keyShort());
    lock->setOn(fR->scaleLock);
    chord->setOn(fR->chords || fR->chordMatch || fR->opts.stamp > 0);
    foldKey->setOn(fR->foldOn());
  }
  if (loop) {
    fField[NoteField::Name]->show(fR->clipName(), !fR->clipId.empty());
    loop->setOn(fR->clipLoops());
    loop->setEnabled(!fR->slotClip);
    say(version, fR->versionNow());
    version->setEnabled(!fR->stepClip);
    say(bars, pr::barsName(fR->clipBars()));
  }
  for (auto [w, b] : fTools) if (w >= 0) b->setOn(fR->toolWindow((PianoRoll::Win)w));
  if (wide) fR->barChanged();
}

void NoteBoxes::refreshNotes() {
  const Range r = rangeOf(fR);
  const int n = fR->selCount();
  const std::string t = n ? "Selected · " + std::to_string(n) + (n == 1 ? " note" : " notes") : "Selected · none";
  if (t != fTitle) { fTitle = t; invalidate(); }
  if (!r.any) { for (int i = 0; i < 4; ++i) fField[i]->show("", false); return; }
  const song::SigMap flat, &sig = fR->screen()->song() ? fR->screen()->song()->sigs : flat;
  fField[NoteField::Pitch]->show(span(pr::noteName(r.p0), pr::noteName(r.p1)), true);
  fField[NoteField::Start]->show(pr::startText(r.s0 - fR->selPart().from(), fR->selPart().start, sig), true);
  fField[NoteField::Length]->show(span(pr::lengthText(r.l0), pr::lengthText(r.l1)), true);
  fField[NoteField::Velocity]->show(span(std::to_string(as127(r.v0)), std::to_string(as127(r.v1))), true, (float)r.v1);
}

void NoteBoxes::next(NoteField* f, int dir) {
  if (f->what == NoteField::Name) { fR->canvas()->focus(); return; }
  View* to = fField[(f->what + dir + 4) % 4];
  to->focus();
  bring(to);
}

void NoteBoxes::bring(View* v) {
  if (fHost != Window) return;
  bool mine = false;
  for (View* p = v; p; p = p->parent()) mine |= p == this;
  if (!mine) return;
  const float k = std::max(0.01f, winScale());
  const SkRect in = fR->side()->winRect(), r = v->winRect();
  const float up = (r.top() - in.top()) / k - 4, down = (r.bottom() - in.bottom()) / k + 4;
  if (up < 0) fR->side()->scrollTo(fR->side()->offset() + up);
  else if (down > 0) fR->side()->scrollTo(fR->side()->offset() + down);
}

void NoteBoxes::step(NoteField* f, int dir, bool big) {
  const double g = fR->snapStep() * (big ? 4 : 1);
  switch (f->what) {
    case NoteField::Pitch: fR->typePitch(dir * (big ? 12 : 1)); break;
    case NoteField::Start: fR->typeStart(dir * g); break;
    case NoteField::Length: fR->typeLength(dir * g, true); break;
    case NoteField::Velocity: fR->typeVelocity(dir * (big ? 10 : 1), true); break;
    case NoteField::Name: break;
  }
}

void NoteBoxes::take(NoteField* f, const std::string& text) {
  if (fR->clipId.empty()) return;
  if (f->what == NoteField::Name) { fR->renameClip(text); return; }
  const Range r = rangeOf(fR);
  if (!r.any) return;
  const song::SigMap flat, &sig = fR->screen()->song() ? fR->screen()->song()->sigs : flat;
  bool ok = true;
  switch (f->what) {
    case NoteField::Pitch:
      if (const auto d = pr::readStep(text, false)) fR->typePitch((int)std::lround(*d));
      else if (const auto p = pr::readPitch(text, r.p0)) fR->typePitch(*p - r.p0);
      else ok = false;
      break;
    case NoteField::Start:
      if (const auto d = pr::readStep(text, true)) fR->typeStart(*d);
      else if (const auto s = pr::readStart(text, fR->selPart().start, sig)) fR->typeStart(*s + fR->selPart().from() - r.s0);
      else ok = false;
      break;
    case NoteField::Length:
      if (const auto d = pr::readStep(text, true)) fR->typeLength(*d, true);
      else if (const auto l = pr::readLength(text)) fR->typeLength(*l, false);
      else ok = false;
      break;
    case NoteField::Velocity:
      if (const auto d = pr::readStep(text, false)) fR->typeVelocity(*d, true);
      else {
        char* e = nullptr;
        const double v = std::strtod(text.c_str(), &e);
        if (e != text.c_str() && v >= 0 && v <= 127) fR->typeVelocity(v, false); else ok = false;
      }
      break;
    case NoteField::Name: break;
  }
  if (!ok && window()) window()->notify("“" + text + "” is not a " + (f->what == NoteField::Pitch ? "pitch. Try C5, F#4 or +2." : f->what == NoteField::Start ? "place. Try 3.1.1 or +1/8." : f->what == NoteField::Length ? "length. Try 1/8, 1/8T or 2 bars." : "velocity. Try a number from 1 to 127, or +10."), 0);
}

void NoteBoxes::paint(SkCanvas* c, const Ctx& x) {
  static const char* kTitles[] = {"Clip", "Key", "", "Note tools"};
  if (fHost == Pop) c->drawRRect(SkRRect::MakeRectXY(bounds(), cardCorner(10), cardCorner(10)), fillP(pageC(0xff1a1e28)));
  for (int i = 0; i < kBoxes; ++i) {
    if (!fOn[i]) continue;
    const SkRRect rr = SkRRect::MakeRectXY(fBox[i].makeInset(0.5f, 0.5f), cardCorner(9), cardCorner(9));
    c->drawRRect(rr, fillP(pageC(0x0effffff)));
    c->drawRRect(rr, picStroke(pageC(0x16ffffff), 1));
    labelAt(c, x, i == Selected ? fTitle : kTitles[i], fBox[i].left() + kIn, fBox[i].top() + 15, 10, pageC(0xffa0a8b8), fBox[i].width() - 2 * kIn);
  }
  if (fOn[Clip]) c->drawRRect(SkRRect::MakeRectXY(SkRect::MakeXYWH(kIn, fField[NoteField::Name]->frame().centerY() - 6, 12, 12), 3, 3), fillP(fR->color));
}

// =====================================================================================================================
// what the fields do to the notes; each is one undo step
void PianoRoll::typePitch(int d) {
  int lo = 127, hi = 0;
  const std::vector<int> s = selected();
  for (int i : s) { lo = std::min(lo, notes[i].p); hi = std::max(hi, notes[i].p); }
  if (s.empty()) return;
  d = std::clamp(d, -lo, 127 - hi);  // together, or a chord would lose its shape at the end of the keys
  if (d) transposeSel(d);
}

void PianoRoll::typeStart(double d) {
  const std::vector<int> s = selected();
  if (s.empty()) return;
  double least = -1e18;  // not before the clip
  for (int i : s) least = std::max(least, std::min(0.0, partAt(notes[i].part).from() - notes[i].s));
  d = std::max(d, least);
  if (std::fabs(d) < 1e-6) return;
  for (int i : s) notes[i].s = std::max(partAt(notes[i].part).shift, notes[i].s + d);
  commit("Move notes");
}

void PianoRoll::typeLength(double v, bool add) {
  const std::vector<int> s = selected();
  if (s.empty()) return;
  for (int i : s) notes[i].l = std::clamp(add ? notes[i].l + v : v, 1 / 64.0, 4096.0);
  commit("Note length");
}

void PianoRoll::typeVelocity(double v, bool add) {
  const std::vector<int> s = selected();
  if (s.empty()) return;
  for (int i : s) notes[i].v = std::clamp(add ? notes[i].v + v / 127 : v / 127, 1 / 127.0, 1.0);
  commit("Velocity");
}

// ---- the clip
void PianoRoll::renameClip(const std::string& n) {
  song::Song* S = fS->song();
  if (!S || clipId.empty() || n.empty()) { refreshBoxes(true); return; }
  if (slotClip) S->setSlotName(slotTrack, slotScene, n);
  else S->editClip(clipId, "Rename clip", [&](Value& c) { c = fm::objWith(c, fm::key("name"), Value::str(n)); return true; });
  fS->timeline()->dropPictures();
  fS->edited(!slotClip);
  loadNotes();
  refreshBoxes(true);
}

double PianoRoll::clipBars() const {
  const song::Song* S = fS->song();
  return S ? S->sigs.barsIn(clipStart, clipStart + clipLen) : clipLen / 4;
}

std::vector<MenuItem> PianoRoll::lengthItems() {
  const song::SigMap flat, &sig = fS->song() ? fS->song()->sigs : flat;
  const song::SigMap::Pos at = sig.pos(std::max(0.0, clipStart) + 1e-6);
  auto end = [&](double bars) { return at.in < 1e-4 ? sig.barStart(at.bar + (int)bars) - clipStart : bars * at.len; };
  std::vector<MenuItem> it;
  for (int b : {1, 2, 4, 8, 16, 32}) {
    MenuItem m;
    m.label = pr::barsName(b);
    m.check = true;
    m.checked = std::fabs(clipBars() - b) < 1e-6;
    m.run = [this, len = end(b)] { setClipLen(len); };
    it.push_back(m);
  }
  it.push_back({"-"});
  double z = 0;
  for (const pr::Note& n : notes) if (n.s >= clipOff - 1e-6) z = std::max(z, n.s + n.l - clipOff);
  int fit = 1;
  while (fit < 4096 && end(fit) < z - 1e-4) ++fit;
  MenuItem f{"As long as its notes (" + pr::barsName(fit) + ")", [this, len = end(fit)] { setClipLen(len); }};
  f.disabled = z <= 0;
  it.push_back(std::move(f));
  return it;
}

void PianoRoll::setClipLen(double len) {
  song::Song* S = fS->song();
  if (!S || clipId.empty() || std::fabs(len - clipLen) < 1e-9) return;
  if (slotClip) S->editClip(clipId, "Clip length", [&](Value& c) { c = fm::objWith(c, fm::key("len"), Value::num(len)); return true; });
  else S->setClipEdges(clipId, clipStart, len, false);
  const bool loops = loopRound();
  loadNotes();
  followLoop(loops);
  fS->timeline()->dropPictures();
  fS->edited(!slotClip);
  refreshBoxes(true);
}

bool PianoRoll::clipLoops() const {
  bool on = false;
  double a = 0, b = 0;
  return !slotClip && fS->loopNow(on, a, b) && on && std::fabs(a - clipStart) < 1e-6 && std::fabs(b - clipStart - clipLen) < 1e-6;
}

bool PianoRoll::loopRound() const {
  bool on = false;
  double a = 0, b = 0;
  const auto [from, till] = span();
  return !slotClip && fS->loopNow(on, a, b) && std::fabs(a - from - songOff()) < 1e-6 && std::fabs(b - till - songOff()) < 1e-6;
}

// the clip's ends moved: a loop that stood around it still does, in the same undo step
void PianoRoll::followLoop(bool round) {
  if (!round || slotClip) return;
  bool on = false;
  double a = 0, b = 0;
  fS->loopNow(on, a, b);
  const auto [from, till] = span();
  if (fS->clipLoop() && !fS->picLoopDrawn) { fS->followClip(from + songOff(), till + songOff()); return; }
  if (!fS->clipLoop()) fS->song()->amendNext();
  fS->loopTo(on, from + songOff(), till + songOff());
  fS->song()->amendNext(false);
}

void PianoRoll::loopChanged() {
  if (hidden() || clipId.empty()) return;
  for (PrCanvas* q : canvases()) q->invalidate();
  refreshBoxes(true);
}

void PianoRoll::loopClip() {
  if (slotClip) return;
  fS->loopTo(!clipLoops(), clipStart, clipStart + clipLen);
  refreshBoxes(true);
}

}  // namespace fn::ui

namespace fn::pr {
std::string barsName(double bars) {
  char t[32];
  if (std::fabs(bars - std::round(bars)) < 1e-6) std::snprintf(t, sizeof t, "%d bar%s", (int)std::lround(bars), std::lround(bars) == 1 ? "" : "s");
  else std::snprintf(t, sizeof t, "%.1f bars", bars);
  return t;
}
}  // namespace fn::pr
