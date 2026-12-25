// Fortuan Native: the note editor's quieter tools (stage 6, 24 Dec 2026): snapping to another track's hits, step input,
// and the versions of a clip (song/clip_versions.cpp).
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "pianoroll/note_bars.h"
#include "pianoroll/pic_look.h"

namespace fn::ui {

namespace {
MenuItem choice(const std::string& l, bool on, std::function<void()> f) {
  MenuItem m;
  m.label = l;
  m.check = true;
  m.checked = on;
  m.run = std::move(f);
  return m;
}
}  // namespace

// =====================================================================================================================
// Snap to the hits of another track. Which one is kept with the song.

std::string PianoRoll::snapTrack() const {
  const song::Song* S = fS->song();
  if (!S) return {};
  const fm::Value v = S->viewValue("noteSnapHits");
  const std::string id = v.isStr() ? std::string(v.str()) : std::string();
  return id.empty() || id == trackId || S->trackIndex(id) < 0 ? std::string() : id;
}

void PianoRoll::setSnapTrack(const std::string& id) {
  if (song::Song* S = fS->song()) S->setViewValue("noteSnapHits", id.empty() ? fm::Value() : fm::Value::str(id));
  fHits.version = ~0ull;
  refreshBar();
  fCanvas->invalidate();
  drawAll();
}

const std::vector<double>& PianoRoll::snapHits() const {
  static const std::vector<double> none;
  const song::Song* S = fS->song();
  const std::string id = snapTrack();
  if (id.empty() || !isOpen()) return none;
  const double off = songOff();
  if (fHits.version == S->version && fHits.track == id && fHits.off == off) return fHits.at;
  fHits = {S->version, id, off, hitsOf(id)};
  return fHits.at;
}

double PianoRoll::nearestHit(double b) const {
  const std::vector<double>& h = snapHits();
  if (h.empty()) return b;
  const auto up = std::lower_bound(h.begin(), h.end(), b);
  if (up == h.begin()) return h.front();
  if (up == h.end()) return h.back();
  return *up - b < b - *(up - 1) ? *up : *(up - 1);
}

MenuItem PianoRoll::hitsItem() {
  MenuItem m;
  m.label = "Snap to the hits of";
  m.tip = "Notes lock to where another track's notes start, instead of the grid";
  const std::string now = snapTrack();
  m.kids.push_back(choice("No track: the grid", now.empty(), [this] { setSnapTrack({}); }));
  m.kids.push_back({"-"});
  for (const auto& [id, name] : hitTracks()) m.kids.push_back(choice(name, id == now, [this, id = id] { setSnapTrack(id); }));
  if (m.kids.size() == 2) {
    m.kids.pop_back();
    MenuItem no;
    no.label = "No other track has notes";
    no.disabled = true;
    m.kids.push_back(no);
  }
  return m;
}

void PrCanvas::drawHits(SkCanvas* c, float y0, float y1) {  // that track's hits, under the notes, in its colour
  hitsDrawn = 0;
  const std::vector<double>& h = fR->snapHits();
  if (h.empty()) return;
  const song::Song* S = fR->screen()->song();
  const int t = S->trackIndex(fR->snapTrack());
  const SkColor col = t >= 0 ? S->tracks[(size_t)t].color : kAmber;
  const float W = bounds().width();
  const auto [a, z] = shown();
  float last = -9;
  for (auto it = std::lower_bound(h.begin(), h.end(), std::max(beatAt(KEYW), a - 1e-6)); it != h.end() && *it <= z + 1e-6; ++it) {
    const float x = std::floor(xOf(*it));
    if (x > W) break;
    if (x - last < 3) continue;  // seen from afar they would be one block
    last = x;
    ++hitsDrawn;
    c->drawRect(SkRect::MakeLTRB(x, y0, x + 1.5f, y1), fillP(withAlpha(col, 0.55f)));
    c->drawRect(SkRect::MakeLTRB(x, y0, x + std::max(3.f, float(ppb / 8)), y1), fillP(withAlpha(col, 0.08f)));
  }
}

// =====================================================================================================================
// Step input: while it is on, a played note goes in where the playhead stands and the playhead steps on by the grid. Keys
// held together are one chord, one step. The arrows step without a note, Backspace takes the last step back.

double PianoRoll::stepLen() const { return drawLen > 0 ? drawLen : snapStep(); }

double PianoRoll::stepBeat() const {
  const Part& p = partAt(into);
  const double b = fS->beatNow() - songOff();
  const bool grows = !fS->song() || fS->song()->chainOf(p.clipId).size() < 2;  // a repeat never grows: from its start again
  if (b < p.from() - 1e-6 || b > p.from() + p.len + (grows ? 1e-6 : -1e-6)) return p.from();
  return std::max(p.from(), snapB(b, false, true));
}

void PianoRoll::setStepIn(bool on) {
  if (on == fStepIn) return;
  fStepIn = on;
  fStepDown.clear();
  if (on && !fS->playing()) stepTo(stepBeat());
  refreshBar();
  for (PrCanvas* c : canvases()) c->invalidate();
}

void PianoRoll::stepTo(double b) {
  fS->locate(std::max(0.0, b + songOff()));
  for (PrCanvas* c : canvases()) c->invalidate();
}

void PianoRoll::stepNote(int p, float v, bool on) {
  if (!fStepIn || !isOpen() || stepClip) return;
  if (!on) {
    if (!fStepDown.erase(p) || !fStepDown.empty()) return;
    if (song::Song* S = fS->song()) S->endGesture();
    if (!fS->playing()) stepTo(fStepAt + stepLen());
    return;
  }
  if (fS->playing()) return;  // the song runs: that is what Record is for
  song::Song* S = fS->song();
  if (fStepDown.empty()) { fStepAt = stepBeat(); S->endGesture(); }
  if (!fStepDown.insert(p).second) return;
  for (const pr::Note& n : notes) if (n.part == into && n.p == p && std::fabs(n.s - fStepAt) < 1e-6) return;  // it is there already
  pr::Note n;
  n.s = fStepAt;
  n.l = stepLen();
  n.p = p;
  n.v = std::clamp((double)v, 0.05, 1.0);
  n.part = into;
  std::fill(sel.begin(), sel.end(), 0);
  notes.push_back(n);
  sel.push_back(0);
  write("Step input", true);
}

bool PianoRoll::stepKey(const KeyEvent& e) {
  if (!fStepIn || fS->playing() || selCount() || (e.mods & (kPrimary | kAlt | kShift))) return false;
  const Part& p = partAt(into);
  const double at = stepBeat(), st = stepLen();
  switch (e.key) {
    case Key::Right: stepTo(std::min(p.from() + p.len, at + st)); return true;
    case Key::Left: stepTo(std::max(p.from(), at - st)); return true;
    case Key::Backspace:
    case Key::Delete: {
      const double back = std::max(p.from(), at - st);
      if (at <= p.from() + 1e-6) return true;
      const size_t had = notes.size();
      for (size_t i = notes.size(); i-- > 0;)
        if (notes[i].part == into && notes[i].s > back - 1e-6 && notes[i].s < at - 1e-6) { notes.erase(notes.begin() + (long)i); sel.erase(sel.begin() + (long)i); }
      if (notes.size() != had) commit("Step back");
      stepTo(back);
      return true;
    }
    case Key::Escape: setStepIn(false); return true;
    default: return false;
  }
}

void PrCanvas::drawStep(SkCanvas* c, float y0, float y1) {  // where the next note goes
  if (!fR->stepIn() || fR->screen()->playing() || (part >= 0 && part != fR->into)) return;
  const double b = fR->stepBeat();
  const float a = std::max(KEYW, xOf(b)), z = std::min(bounds().width(), xOf(b + fR->stepLen()));
  if (z > a) c->drawRect(SkRect::MakeLTRB(a, y0, z, y1), fillP(withAlpha(pageTheme().accent, 0.25f)));
}

// =====================================================================================================================
// Versions of the clip: A, B, C ...

std::string PianoRoll::versionNow() const {
  std::string now = "A";
  if (const song::Song* S = fS->song(); S && !clipId.empty()) S->clipVersions(clipId, &now);
  return now;
}

std::vector<MenuItem> PianoRoll::versionItems() {
  std::vector<MenuItem> it;
  song::Song* S = fS->song();
  if (!S || clipId.empty()) return it;
  std::string now;
  const std::vector<std::string> all = S->clipVersions(clipId, &now);
  const auto after = [this] {
    songChanged();
    selectAll(false);
    refreshBar();
    fS->timeline()->dropPictures();
    fS->timeline()->invalidate();
    const auto seen = [this](const pr::Note& n) { const SkRect r = fCanvas->noteRect(n); return n.part > 0 || (r.top() >= PrCanvas::RUL && r.bottom() <= fCanvas->gridBottom()); };
    if (!notes.empty() && std::none_of(notes.begin(), notes.end(), seen)) fCanvas->fitRows();  // its notes stand somewhere else
  };
  for (const std::string& v : all) it.push_back(choice("Version " + v, v == now, [this, S, v, now, after] { if (v != now) { S->useClipVersion(clipId, v); after(); } }));
  it.push_back({"-"});
  MenuItem more{"New version from " + now, [this, S, after] { S->newClipVersion(clipId); after(); }}, less{"Delete version " + now, [this, S, now, after] { S->dropClipVersion(clipId, now); after(); }};
  more.tip = "A copy of these notes to change; the old ones stay as version " + now;
  more.disabled = all.size() >= 26;
  less.disabled = all.size() < 2;
  it.push_back(std::move(more));
  it.push_back(std::move(less));
  return it;
}

}  // namespace fn::ui
