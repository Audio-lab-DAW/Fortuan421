// Fortuan Native: the versions of a track on screen: their numbers in the header (only once there is more than one), the track
// menu's list and the commands. What a version holds and how it is kept: song/track_versions.cpp.
#include <algorithm>

#include "arrange/arrange.h"
#include "arrange/draw_util.h"
#include "arrange/hdr_layout.h"
#include "clips/clips.h"
#include "core/ui/materials.h"
#include "core/ui/theme.h"

namespace fn::ui {

std::string ArrangeScreen::versionName(const song::Track& t, int i) {
  if (i < 0 || i >= (int)t.versions.size() || t.versions[(size_t)i].empty()) return "Version " + std::to_string(i + 1);
  return t.versions[(size_t)i];
}

namespace {
// `f` on this track, or on every selected one when it is one of them; one undo step
bool onEach(ArrangeScreen& a, int track, const std::function<bool(int)>& f) {
  song::Song* s = a.song();
  if (!s) return false;
  std::vector<int> ts = a.severalTracks(track);
  if (ts.empty()) ts = {track};
  const size_t steps = s->history().undoSteps().size();
  bool any = false;
  const char* why = nullptr;
  for (int t : ts) {
    if (const char* w = s->noVersions(t)) { why = w; continue; }
    any = f(t) || any;
  }
  if (!any) {
    if (why && a.window()) a.window()->notify(why, 0);
    return false;
  }
  s->squashSince(steps, s->undoLabel());
  a.select({}, false);
  a.edited(true);
  a.autoChanged();
  return true;
}
}  // namespace

void ArrangeScreen::newVersion(int ti, bool copy) {
  onEach(*this, ti, [&](int t) { return fSong->addVersion(t, copy); });
}

void ArrangeScreen::useVersion(int ti, int i) {
  onEach(*this, ti, [&](int t) { return fSong->useVersion(t, i); });
}

void ArrangeScreen::stepVersion(int ti, int d) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size()) return;
  if (fSong->tracks[(size_t)ti].versions.empty() && severalTracks(ti).empty()) {
    const char* why = fSong->noVersions(ti);
    if (window()) window()->notify(why ? why : "This track has only one version. New ones are in its menu, under Track versions.", 0);
    return;
  }
  onEach(*this, ti, [&](int t) {
    const int n = (int)fSong->tracks[(size_t)t].versions.size();
    return n > 1 && fSong->useVersion(t, ((fSong->tracks[(size_t)t].version + d) % n + n) % n);
  });
}

void ArrangeScreen::askVersionName(int ti, int i) {
  if (!fSong || !window() || ti < 0 || ti >= (int)fSong->tracks.size() || i < 0 || i >= (int)fSong->tracks[(size_t)ti].versions.size()) return;
  const std::string id = fSong->tracks[(size_t)ti].id;
  askText(*window(), "Name of version " + std::to_string(i + 1), fSong->tracks[(size_t)ti].versions[(size_t)i], [this, id, i](const std::string& n) {
    if (fSong && fSong->renameVersion(fSong->trackIndex(id), i, n)) edited(false);
  });
}

void ArrangeScreen::deleteVersion(int ti, int i) {
  if (!fSong || ti < 0 || ti >= (int)fSong->tracks.size() || fSong->tracks[(size_t)ti].versions.empty()) return;
  if (const char* why = fSong->noVersions(ti)) { if (window()) window()->notify(why, 0); return; }
  const std::string name = versionName(fSong->tracks[(size_t)ti], i);
  if (!fSong->deleteVersion(ti, i)) return;
  select({}, false);
  edited(true);
  autoChanged();
  if (window()) window()->notify(name + " is deleted. Undo brings it back.", 0);
}

void ArrangeScreen::versionsMenu(int ti, std::vector<MenuItem>& out) {
  const song::Track& t = fSong->tracks[(size_t)ti];
  const bool no = fSong->noVersions(ti) != nullptr;
  auto add = [&](const std::string& l, std::function<void()> f, const char* sc = "") -> MenuItem& {
    MenuItem m;
    m.label = l;
    m.run = std::move(f);
    m.shortcut = sc;
    m.disabled = no;
    out.push_back(std::move(m));
    return out.back();
  };
  for (int i = 0; i < (int)t.versions.size(); ++i) {
    MenuItem& m = add((t.versions[(size_t)i].empty() ? "" : std::to_string(i + 1) + "  ") + versionName(t, i), [this, ti, i] { useVersion(ti, i); });
    m.check = true;
    m.checked = i == t.version;
  }
  if (!t.versions.empty()) out.push_back({"-"});
  add("New empty version", [this, ti] { newVersion(ti, false); }, "=track.versionNew");
  add("New version as a copy", [this, ti] { newVersion(ti, true); }, "=track.versionCopy");
  if (t.versions.empty()) return;
  out.push_back({"-"});
  const std::string name = versionName(t, t.version);
  add("Rename " + name + "…", [this, ti, i = t.version] { askVersionName(ti, i); }).disabled = false;
  add("Delete " + name, [this, ti, i = t.version] { deleteVersion(ti, i); }).danger = true;
}

// ---------------------------------------------------------------------------------------------------- in the header

ArrHeaders::Versions ArrHeaders::versionRects(int ti) const {
  Versions v;
  const song::Track& t = fS->fSong->tracks[(size_t)ti];
  const int n = (int)t.versions.size();
  if (n < 2) return v;
  if (isThin(ti) || fS->hdrGrid(ti)) {  // no row of its own: one sign at the end of the name
    const SkRect r = nameRect(ti);
    if (r.width() < 60) return v;
    v.one = true;
    const float h = std::min(14.f, r.height());
    v.chip.push_back(SkRect::MakeXYWH(r.right() - 26, r.centerY() - h / 2, 26, h));
    return v;
  }
  const bool buttons = fS->hdrShow[ArrangeScreen::HdrButtons];
  const float y = fS->fRowY[(size_t)ti] - fS->fV.y0 + signsTop(ti), l = buttons ? buttonRect(ti, 6).right() + 6 : contentX(ti) + 1;
  const SkRect mon = buttonRect(ti, 7);
  const float r = mon.left() > 0 ? mon.left() - 4 : bounds().width() - 22;
  constexpr float w = 15, gap = 2;
  if (l + n * (w + gap) - gap <= r) {
    for (int i = 0; i < n; ++i) v.chip.push_back(SkRect::MakeXYWH(l + i * (w + gap), y, w, 15));
  } else if (l + 26 <= r) {
    v.one = true;
    v.chip.push_back(SkRect::MakeXYWH(l, y, 26, 15));
  }
  return v;
}

float ArrHeaders::versionRoom(int ti) const {
  if (!isThin(ti) && !fS->hdrGrid(ti)) return 0;
  return versionRects(ti).chip.empty() ? 0 : 29;
}

int ArrHeaders::versionAt(int ti, SkPoint p) const {
  const Versions v = versionRects(ti);
  for (size_t i = 0; i < v.chip.size(); ++i) if (v.chip[i].makeOutset(1, 2).contains(p.x(), p.y())) return (int)i;
  return -1;
}

void ArrHeaders::paintVersions(SkCanvas* c, const Ctx& x, int ti, Lit& lit) {
  const Versions v = versionRects(ti);
  const song::Track& t = fS->fSong->tracks[(size_t)ti];
  for (size_t i = 0; i < v.chip.size(); ++i) {
    const bool on = v.one || (int)i == t.version;
    const SkRect& r = v.chip[i];
    lit.button(r, {.on = on, .onColor = litColor(x.th, 0xff4c6fd8), .radius = 3});
    const std::string s = v.one ? std::to_string(t.version + 1) + "/" + std::to_string(t.versions.size()) : std::to_string(i + 1);
    textAt(c, x, s, r.centerX() - textW(x, s, 10) / 2, r.centerY() + 3.6f, 10, on ? SK_ColorWHITE : x.th.lab, false, true);
  }
}

}  // namespace fn::ui
