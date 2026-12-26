// Fortuan Native: a mix of its own for a section (song/section_mix.h), the arrangement's side of it: the headers, the Mixer and
// the devices show the mix of the section the playhead is in, a fader in the hand is left alone by the sections' steps and
// writes into that mix, and a standing song sounds as the section it stands in. Nothing here has a clock of its own: it is
// called where the playhead moves (tick, locate) and where the song changes.
#include "arrange/arrange.h"
#include "arrange/sections.h"
#include "arrange/song_overview.h"
#include "include/core/SkCanvas.h"
#include "mixer/mixer.h"
#include "scene.h"
#include "song/section_mix.h"

namespace fn::ui {

void ArrangeScreen::mixFollows() {
  if (!fSong) return;
  if (fMixHeld == "ms" && now() - fMixHeldAt > 0.4 && !(window() && window()->captured())) { fMixHeld.clear(); fMixPush = true; }
  if (fMixPush) { fMixPush = false; pushAuto(); }
  if (fMixWrites != fSong->mixWrites) {
    fMixWrites = fSong->mixWrites;
    const std::string id = fSong->shownMix();
    if (!id.empty() && id != fMixTold && window()) {  // once per visit
      fMixTold = id;
      window()->notify("This changes the mix \"" + fSong->mixName(id) + "\", not the rest of the song", 0);
    }
  }
  // what is in the hand stays: only the playhead itself may be dragged from one mix into the next
  const View* h = window() ? window()->captured() : nullptr;
  const bool scrub = !h || h == fTimeline || h == fRuler || std::find(fOverviews.begin(), fOverviews.end(), h) != fOverviews.end() || h == fSongOv || h == sectionRow;
  if (!scrub || !fTurns.empty() || (!fMixHeld.empty() && fMixHeld == fHeldKnob)) return;
  std::vector<char> was;
  for (const song::Track& t : fSong->tracks) was.push_back(t.mute);
  if (!fSong->showMixAt(fBeat)) return;
  fMixTold.clear();
  for (size_t i = 0; i < was.size(); ++i)
    if (was[i] != (char)fSong->tracks[i].mute) { fTimeline->invalidate(); break; }  // muted clips are dim
  fHeaders->invalidate();
  refreshButtons();
  if (!fMixer->hidden()) fMixer->valuesChanged();
  refreshMaster();
  if (onMix) onMix();
  if (onNumbers) onNumbers();
}

void ArrangeScreen::mixGlide() {
  bool on = false;
  if (fSong->mixesOn() && playing() && !fMixer->hidden()) {
    for (const song::MixPlan::Seg& s : fSong->mixPlan().segs) on = on || (fBeat >= s.b && fBeat < s.b + s.fade);
    if (on || fMixGlides)  // once more at the end
      for (const song::MixPlan::Var& v : fSong->mixPlan().vars)
        if (v.kind == song::MixPlan::Var::Vol || v.kind == song::MixPlan::Var::Pan || v.kind == song::MixPlan::Var::Master) fMixer->stripMoved(v.ti);
  }
  fMixGlides = on;
}

// A lane rests while the song stands, so the knobs the sections move get their values one by one.
void ArrangeScreen::sendSectionMix(bool again) {
  if (!fSong || playing() || fEngine->loading()) return;
  if (const std::string s = fSong->sectionParams(); s != fMixSent || again) {
    fMixSent = s;
    if (!s.empty()) fEngine->params(s);
  }
  sendPartValues(again);
}

void ArrangeScreen::holdMix(const std::string& pid, double v) {
  const bool first = fMixHeld != pid;
  fMixHeld = pid;
  fMixHeldV = v;
  fMixHeldAt = now();
  if (first) pushAuto();
}

void ArrangeScreen::holdMaster(double gain, bool stay) {
  if (!fSong || !fSong->sectionRuled("ms")) return;
  holdMix("ms", gain);
  if (stay) fMixHeldAt = 1e18;  // until the next call or edit
}

bool ArrangeScreen::guardMoved() {
  if (!fSong || !playing() || !fSong->sectionRuled("ms") || fMixHeld == "ms") return false;
  pushAuto();
  return true;
}

double ArrangeScreen::mixValue(const std::string& pid, double stored) const {
  if (double v; liveKnob(pid, v))
    if (const song::Knob k = song::findKnob(fSong->shown().get("tracks"), pid)) return k.real(v);
  if (playing() && fMixHeld != pid && fHeldKnob != pid) fSong->sectionValue(pid, fBeat, stored);
  return stored;
}

// ---------------------------------------------------------------------------------------------------- the section's menu

// it plays with the mix that shows, and no other section does
bool ArrangeScreen::ownMix(int i) const {
  const std::string id = fSong->sectionMix(i);
  if (id.empty() || id != fSong->shownMix()) return false;
  for (int k = 0; k < (int)fSong->sections.size(); ++k) if (k != i && fSong->sectionMix(k) == id) return false;
  return true;
}

void ArrangeScreen::useMixHere(int i) {
  if (!fSong || i < 0 || i >= (int)fSong->sections.size()) return;
  if (ownMix(i)) {
    if (window()) window()->notify("\"" + fSong->sections[i].name + "\" has a mix of its own already. Move the faders while the playhead is in it", 0);
    return;
  }
  if (fSong->newSectionMix(i).empty()) return;
  needSectionRow();
  edited(true);  // a send or an effect's switch may need its place in the engine's scene
  if (window()) window()->notify("\"" + fSong->sections[i].name + "\" has a mix of its own now. Move the faders while the playhead is in it", 1);
}

void ArrangeScreen::tieMix(int i, const std::string& id) {
  if (!fSong || i < 0 || i >= (int)fSong->sections.size() || !fSong->setSectionMix({i}, id)) return;
  edited(true);
}

// the same three faders as the mark on the section
static void fadersIcon(SkCanvas* c, SkPoint at, SkColor ink) {
  SkPaint p;
  p.setAntiAlias(true);
  p.setColor(ink);
  for (int k = 0; k < 3; ++k) {
    const float x = at.x() - 5 + k * 5, y = at.y() + (k == 1 ? 3.f : k == 0 ? -3.f : 0.f);
    c->drawRect(SkRect::MakeXYWH(x - 0.6f, at.y() - 6, 1.2f, 12), p);
    c->drawRect(SkRect::MakeXYWH(x - 2, y - 1.2f, 4, 2.4f), p);
  }
}

std::vector<MenuItem> ArrangeScreen::sectionMixItems(int i) {
  std::vector<MenuItem> o;
  const std::string now = fSong->sectionMix(i);
  MenuItem a;
  const bool shared = !now.empty() && now == fSong->shownMix();
  a.label = now.empty() ? "Use this mix here" : shared ? "Give it a copy of its own" : "Use the mix that shows now instead";
  a.sub = shared ? "Other sections play with this mix too" : "Volume, pan, sends, Mute and effects as they are now, only in this section";
  a.shortcut = "=arr.secMix";
  a.icon = fadersIcon;
  a.run = [this, i] { useMixHere(i); };
  if (!ownMix(i)) o.push_back(std::move(a));
  const fm::Value L = fSong->value().get("snaps");
  MenuItem m;
  m.label = "Mix of this section";
  m.icon = fadersIcon;
  {
    MenuItem k;
    k.label = "The song's own";
    k.check = true;
    k.checked = now.empty();
    k.run = [this, i] { tieMix(i, ""); };
    m.kids.push_back(std::move(k));
  }
  for (size_t n = 0; n < L.size(); ++n) {
    const std::string id = fm::scene::idText(L.at(n).get("id"));
    MenuItem k;
    k.label = fSong->mixName(id);
    k.check = true;
    k.checked = id == now;
    k.run = [this, i, id] { tieMix(i, id); };
    m.kids.push_back(std::move(k));
  }
  o.push_back(std::move(m));
  if (!fSong->mixesOn() && now.empty()) return o;
  MenuItem f;
  f.label = "Fade between mixes";
  static constexpr std::pair<const char*, double> kFades[] = {{"Off", 0}, {"1/16 bar", 1 / 16.0}, {"1/8 bar", 1 / 8.0}, {"1/4 bar", 1 / 4.0}, {"1/2 bar", 1 / 2.0}, {"1 bar", 1}};
  for (auto [name, bars] : kFades) {
    MenuItem k;
    k.label = name;
    k.check = true;
    k.checked = std::fabs(fSong->mixFade() - bars) < 1e-6;
    k.run = [this, bars = bars] { if (fSong && fSong->setMixFade(bars)) edited(false); };
    f.kids.push_back(std::move(k));
  }
  o.push_back(std::move(f));
  return o;
}

}  // namespace fn::ui
