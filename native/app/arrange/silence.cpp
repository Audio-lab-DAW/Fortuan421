// Fortuan Native: the Insert silence window. See silence.h.
#include "arrange/silence.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "arrange/arrange.h"

namespace fn::ui {

namespace {
constexpr double kMostBeats = 16384;

std::string num(double v, int most = 3) {  // 4, 2.5, 0.125
  char b[40];
  std::snprintf(b, sizeof b, "%.*f", most, v);
  std::string t = b;
  if (t.find('.') != std::string::npos) {
    while (t.back() == '0') t.pop_back();
    if (t.back() == '.') t.pop_back();
  }
  return t;
}
std::string many(double v, const char* one, const char* more, int most = 3) {
  const std::string t = num(v, most);
  return t + " " + (t == "1" ? one : more);
}
// the gap keeps the time signature and the tempo of what comes before it (Song::relayTime)
double barLenAt(const song::Song& s, double at) { return s.sigs.at(std::max(0.0, at - 1e-6)).barLen(); }
double bpmAt(const song::Song& s, double at) { return std::max(1.0, s.tempo.on() ? s.tempo.bpmAt(std::max(0.0, at - 1e-7)) : s.bpm); }
}  // namespace

double SilenceView::amount(const std::string& text, Unit u) {
  double part[2] = {0, 0};
  int n = 0, digits = 0;
  double place = 0;  // 0 = before the point
  for (char ch : text) {
    if (ch == ' ') continue;
    if (ch >= '0' && ch <= '9') {
      ++digits;
      if (place == 0) part[n] = part[n] * 10 + (ch - '0');
      else { part[n] += (ch - '0') * place; place /= 10; }
    } else if ((ch == '.' || ch == ',') && place == 0) place = 0.1;
    else if (ch == ':' && u == Seconds && n == 0 && place == 0) { ++n; }
    else return 0;
    if (part[n] > 1e9) return 0;
  }
  if (!digits) return 0;
  return n ? part[0] * 60 + part[1] : part[0];
}

SilenceView::SilenceView(ArrangeScreen* s, double beat, const std::string& place) : Box(Box::Panel2, kWindowCorner, true), fS(s) {
  question = true;
  width(372).padding(16).gap(10);
  outset = 12;
  add<Label>("Insert silence", 4, Label::Ink, 600);

  View* r = add<View>();
  r->row().alignItems(1).gap(8);
  field = r->add<TextField>("4", "How much", 84.f);
  field->tip = "Type how much. Seconds can be 1:30 too";
  field->onChange = [this](const std::string&) { fSameOn = -1; light(); };
  field->onEnter = [this](const std::string&) { insert(); };
  View* u = r->add<ChoiceBox>(2);
  const char* names[] = {"Bars", "Beats", "Seconds"};
  for (int i = 0; i < 3; ++i) fUnits[i] = u->add<FaceButton>(FaceButton::Choice, "", names[i], [this, i] { setUnit((Unit)i); });

  View* q = add<View>();
  q->row();
  q = q->add<ChoiceBox>(2);
  for (const char* t : {"1", "2", "4", "8", "16", "32"})
    fQuick.push_back({t, q->add<FaceButton>(FaceButton::Choice, "", t, [this, t = std::string(t)] { type(t); })});

  // as long as something that is there already
  const song::Song* S = fS->song();
  std::vector<std::pair<std::string, double>> like;
  double a, b;
  const bool range = fS->timeRange(a, b);
  if (range) like.push_back({"Range", b - a});
  double lo = 1e18, hi = -1;
  for (const song::Track& t : S->tracks)
    for (const song::Clip& c : t.clips) if (fS->sel.count(c.id)) { lo = std::min(lo, c.start); hi = std::max(hi, c.start + c.len); }
  if (hi > lo) like.push_back({"Selected clips", hi - lo});
  if (S->loopB > S->loopA) like.push_back({"Loop", S->loopB - S->loopA});
  if (!like.empty()) {
    View* l = add<View>();
    l->row().alignItems(1).gap(8);
    l->add<Label>("As long as", 2, Label::Lab)->oneLine();
    l = l->add<ChoiceBox>(2);
    for (size_t i = 0; i < like.size(); ++i)
      fSame.push_back({like[i].second, l->add<FaceButton>(FaceButton::Choice, "", like[i].first, [this, i] { same((int)i); })});
  }

  View* w = add<View>();
  w->row().alignItems(1).gap(8);
  w->add<Label>("Where", 2, Label::Lab)->oneLine();
  w = w->add<ChoiceBox>(2);
  auto spot = [&](const std::string& name, double at) {
    for (const Place& p : fPlaces) if (std::fabs(p.beat - at) < 1e-6) return;
    const int i = (int)fPlaces.size();
    fPlaces.push_back({name, at, w->add<FaceButton>(FaceButton::Choice, "", name, [this, i] { setPlace(i); })});
  };
  spot(place, std::max(0.0, beat));
  if (range) spot("Range", a);
  spot("Start of the song", 0);

  says = add<Label>("", 2, Label::Lab);
  says->lines(2);
  View* e = add<View>();
  e->row().justify(2).gap(8);
  e->add<Button>("Cancel", [this] { close(); });
  e->add<Button>("Insert", [this] { insert(); })->setOn(true);
  light();
}

double SilenceView::length() const {
  const song::Song* S = fS->song();
  if (!S) return 0;
  double v;
  if (fSameOn >= 0) v = fSame[fSameOn].beats;
  else {
    v = amount(field->value(), fUnit);
    if (fUnit == Bars) v *= barLenAt(*S, at());
    else if (fUnit == Beats) v *= 4.0 / S->sigs.at(std::max(0.0, at() - 1e-6)).d;  // the beat of the time signature
    else v *= bpmAt(*S, at()) / 60;
  }
  return v > 1e-4 && v <= kMostBeats ? v : 0;
}

void SilenceView::type(const std::string& t) {
  fSameOn = -1;
  field->setValue(t);
  light();
  ready();
}

void SilenceView::same(int i) {
  fSameOn = i;
  light();
  ready();
}

void SilenceView::setUnit(Unit u) {  // the number stays: "10", then Seconds, is ten seconds
  fUnit = u;
  light();
  ready();
}

void SilenceView::setPlace(int i) {
  fPlace = i;
  light();
  ready();
}

// after a press on any choice Enter inserts, and what is typed replaces the number
void SilenceView::ready() {
  if (!window()) return;
  window()->focus(field);
  field->selectAll();
}

void SilenceView::light() {
  const song::Song* S = fS->song();
  if (!S) return;
  const double len = length(), here = at(), bar = barLenAt(*S, here), beat = 4.0 / S->sigs.at(std::max(0.0, here - 1e-6)).d;
  const double sec = len * 60 / bpmAt(*S, here);
  if (fSameOn >= 0) {  // the field shows that length in the unit that is on
    const int on = fSameOn;
    field->setValue(num(fUnit == Bars ? len / bar : fUnit == Beats ? len / beat : sec));
    fSameOn = on;
  }
  for (int i = 0; i < 3; ++i) fUnits[i]->setOn(i == fUnit);
  for (auto& [t, b] : fQuick) b->setOn(fSameOn < 0 && field->value() == t);
  for (size_t i = 0; i < fSame.size(); ++i) fSame[i].b->setOn((int)i == fSameOn);
  for (size_t i = 0; i < fPlaces.size(); ++i) fPlaces[i].b->setOn((int)i == fPlace);
  if (len <= 0) {
    says->setText(fUnit == Seconds ? "Type how much, such as 10 or 1:30." : "Type how much, such as 4 or 0.5.");
    return;
  }
  const std::string what = fUnit == Bars ? many(len / bar, "bar", "bars") + " (" + many(sec, "second", "seconds", 1) + ")"
                         : fUnit == Beats ? many(len / beat, "beat", "beats") + " (" + many(sec, "second", "seconds", 1) + ")"
                                          : many(sec, "second", "seconds") + " (" + many(len / bar, "bar", "bars", 2) + ")";
  says->setText(what + " of silence at bar " + S->sigs.barBeat(here + 1e-6) + ". Everything after it moves later, on every track.");
}

void SilenceView::insert() {
  const double len = length(), here = at();
  if (len <= 0) { ready(); return; }
  ArrangeScreen* s = fS;
  Window* w = window();
  close();  // this view is gone from here on
  if (!s->song()) return;
  if (s->song()->editTime(0, here, here + len)) s->edited(true);
  else w->notify("There is nothing in the song to move yet", 0);
}

void SilenceView::close() { window()->closeLayer(this); }

bool SilenceView::key(const KeyEvent& e) {
  if (e.key != Key::Escape && e.key != Key::Enter) return false;
  if (e.key == Key::Enter) insert(); else close();
  return true;
}

void ArrangeScreen::askSilence(double beat, const std::string& place) {
  if (!fSong || !window()) return;
  auto v = std::make_unique<SilenceView>(this, beat, place);
  TextField* f = v->field;
  window()->openLayer(std::move(v), {0, 0}, true);
  window()->focus(f);
  f->selectAll();  // typing replaces the number that stands there
}

void ArrangeScreen::askSilence() {
  if (!fSong) return;
  double a, b;
  if (timeRange(a, b)) askSilence(a, "Range");
  else askSilence(playing() ? barNear(beatNow()) : cursor(), "Playhead");
}

}  // namespace fn::ui
