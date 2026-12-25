// Fortuan Native: the Browser's Stash tab in the app (arrange/stash_page.h): clips dragged out of the song into it, and where a
// stashed clip lands when it is dragged onto the arrangement.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "arrange/stash_page.h"
#include "core/app_core.h"
#include "devices/dock.h"
#include "devices/drag.h"
#include "mixer/mixer.h"

namespace fn {

struct AppCore::StashTab {
  ui::StashPage* page = nullptr;
  dev::DragMark* mark = nullptr;
  double overSince = -1;  // since when clips are held over the Browser button
};

namespace {
constexpr double kOpenAfter = 0.35;  // s over the Browser button until it opens

bool under(const ui::View* v, const ui::View* top) {
  if (!top) return false;
  for (; v; v = v->parent()) if (v == top) return true;
  return false;
}
std::string clips(size_t n) { return n == 1 ? "the clip" : std::to_string(n) + " clips"; }
}  // namespace

void AppCore::browserStash() {
  fStash = std::make_shared<StashTab>();
  dev::BrowserDrawer* B = fDevices->browser();
  auto page = std::make_unique<ui::StashPage>(fArr);
  ui::StashPage* P = fStash->page = page.get();
  P->onDrag = [this](const std::string& id, int phase, SkPoint win, bool keep) { stashDrag(id, phase, win, keep); };
  B->setStashView(std::move(page), [P] { P->shown(); });
  B->join(dev::BrowserDrawer::Stash, P->viewSwitch(), [P](const dev::BrowseLook& l) { P->setLook(l); });
  B->onSlim(dev::BrowserDrawer::Stash, [P](bool on) { P->setSlim(on); });
  B->stashSearch = [P] { return P->searchField(); };
  fArr->onCarryOut = [this](const std::vector<std::string>& ids, int phase, SkPoint win, bool copy) { return carryToStash(ids, phase, win, copy); };
  fArr->onSongChanged = [this, before = fArr->onSongChanged] {
    if (before) before();
    if (fStash) fStash->page->songChanged();
  };
}

void AppCore::dropBrowserStash() {
  if (!fStash) return;
  stashMark(false);
  fArr->onCarryOut = nullptr;
  fDevices->browser()->dropStashView();  // the page goes before the arrangement it points into
  fStash.reset();
}

ui::StashPage* AppCore::stashPage() const { return fStash ? fStash->page : nullptr; }

// what shows while something is dragged; false = it goes
dev::DragMark* AppCore::stashMark(bool on) {
  if (!fStash) return nullptr;
  dev::DragMark*& m = fStash->mark;
  if (!on) {
    if (m) fUi.closeLayer(m);
    m = nullptr;
  } else if (!m) {
    auto v = std::make_unique<dev::DragMark>();
    v->width(fUi.size().width() - 2 * dev::DragMark::kEdge).height(fUi.size().height() - 2 * dev::DragMark::kEdge);
    m = static_cast<dev::DragMark*>(fUi.openLayer(std::move(v), {0, 0}, false, false));
  }
  return m;
}

int AppCore::stashClips(const std::vector<std::string>& ids, bool copy) {
  song::Song* S = fArr->song();
  if (!S || ids.empty()) return 0;
  const std::vector<std::string> made = S->stashClips(ids, copy);
  if (made.empty()) {
    fUi.notify(ids.size() == 1 ? "This clip is locked. Unlock it first" : "These clips are locked. Unlock them first", 0);
    return 0;
  }
  if (!copy) fArr->select({}, false);
  fArr->edited(!copy);
  if (fStash) fStash->page->select(made[0]);
  return (int)made.size();
}

// clips of the song in the hand: true = they are over the Stash (its page, its tab or the Browser's button)
bool AppCore::carryToStash(const std::vector<std::string>& ids, int phase, SkPoint win, bool copy) {
  if (!fStash) return false;
  dev::BrowserDrawer* B = fDevices->browser();
  const bool open = fDevices->browserShows();
  const ui::View* at = fUi.viewUnder(win, fStash->mark);
  const ui::BarControl* key = fArr->findControl("top.samples");
  const bool tab = open && under(at, B->stashTab());
  const bool page = open && B->tab() == dev::BrowserDrawer::Stash && under(at, fStash->page);
  const bool button = key && key->view && under(at, key->view);
  if (phase == 3 || !(tab || page || button)) {
    fStash->overSince = -1;
    stashMark(false);
    return false;
  }
  if (phase == 2) {
    fStash->overSince = -1;
    stashMark(false);
    const int n = stashClips(ids, copy);
    if (n && !(open && B->tab() == dev::BrowserDrawer::Stash)) fUi.notify(n == 1 ? "The clip is in the Browser's Stash" : std::to_string(n) + " clips are in the Browser's Stash", 1);
    return n > 0;
  }
  if (tab && B->tab() != dev::BrowserDrawer::Stash) B->showTab(dev::BrowserDrawer::Stash);
  if (button && !(open && B->tab() == dev::BrowserDrawer::Stash)) {
    if (fStash->overSince < 0) fStash->overSince = fUi.now();
    else if (fUi.now() - fStash->overSince > kOpenAfter) showBrowserTab(dev::BrowserDrawer::Stash);
  } else if (!button) fStash->overSince = -1;
  const song::Song* S = fArr->song();
  SkColor col = 0xff8a93a6;  // colour: until the clip's track is known
  std::string name = clips(ids.size());
  if (int t, c; S && !ids.empty() && S->findClip(ids[0], t, c)) {
    col = S->tracks[(size_t)t].color;
    if (const std::string& n = S->tracks[(size_t)t].clips[(size_t)c].name; ids.size() == 1 && !n.empty()) name = n;
  }
  const ui::View* zone = page ? (const ui::View*)fStash->page : tab ? (const ui::View*)B->stashTab() : key->view;
  stashMark(true)->show(win, zone->winRect(), false, col, (copy ? "A copy of " : "Stash ") + name + (copy ? " into the Stash" : ""));
  return true;
}

// a stashed clip in the hand: it lands on a track of its kind
void AppCore::stashDrag(const std::string& id, int phase, SkPoint win, bool keep) {
  song::Song* S = fArr ? fArr->song() : nullptr;
  const song::Parked* P = nullptr;
  if (S) for (const song::Parked& p : S->shelf) if (p.id == id) P = &p;
  if (phase == 3 || !P) { stashMark(false); return; }
  int track = -1;
  bool wrong = false;  // over a track that takes no such clip
  double beat = 0;
  SkRect to = SkRect::MakeEmpty();
  ui::ArrTimeline* tl = fArr->timeline();
  const bool mixer = fArr->mixer() && !fArr->mixer()->hidden();
  const ui::View* at = fUi.viewUnder(win, fStash->mark);
  if (tl && !S->liveOn && !fArr->hidden() && !tl->hidden() && !mixer && under(at, tl)) {
    const SkRect t = tl->winRect();
    const auto& V = fArr->view();
    const int i = fArr->trackAtY(win.y() - t.top() + V.y0);
    wrong = i >= 0 && !S->fits(i, P->clip);
    if (i >= 0 && !wrong && win.x() >= t.left()) {
      track = i;
      beat = std::max(0.0, fArr->landBeat(V.x0 + (win.x() - t.left()) / V.ppb));
      const float x = t.left() + (float)((beat - V.x0) * V.ppb), y = t.top() + fArr->rowTop(i) - V.y0;
      const float w = std::max(3.f, (float)(std::max(P->span, P->clip.len) * V.ppb));
      to = SkRect::MakeLTRB(std::max(t.left(), x), std::max(t.top(), y), std::min(t.right(), x + w), std::min(t.bottom(), y + fArr->rowHeight(i)));
    }
  }
  if (phase == 2) {
    stashMark(false);
    if (track < 0) return;
    const std::string made = S->unstash(id, S->tracks[(size_t)track].id, beat, keep);
    if (made.empty()) return;
    fArr->selTrack = track;
    fArr->select(S->chainOf(made), false);
    fArr->edited(true);
    return;
  }
  const int home = S->trackIndex(P->track);
  std::string text = P->clip.name.empty() ? std::string(P->clip.midi ? "MIDI clip" : "Audio clip") : P->clip.name;
  if (track >= 0) text += " \xC2\xB7 on " + S->tracks[(size_t)track].name + (keep ? ", a copy stays in the Stash" : "");
  else if (wrong) text += P->clip.midi ? " \xC2\xB7 needs an instrument track" : " \xC2\xB7 needs an audio track";
  stashMark(true)->show(win, to, false, home >= 0 ? S->tracks[(size_t)home].color : 0xff8a93a6, text);  // colour: its track is gone
}

}  // namespace fn
