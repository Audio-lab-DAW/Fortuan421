// Fortuan Native: hear only what an effect changes (Ilja, 24 Dec 2026). The Difference button on an effect's rail plays, in
// place of the song, that effect's sound minus the sound that went into it (421Thalamus, parts/difference.inc). For listening
// only: one effect at a time, never in the song, an export or an undo step. It ends when the button is out of sight (another
// track, the devices or its group folded away, the effect off or gone) and when the song is saved, so nobody keeps on hearing it by mistake.
#include "core/ui/view.h"
#include "devices/dock.h"
#include "devices/panel.h"
#include "devices/song_link.h"
#include "scene.h"
#include "song/fx_groups.h"

namespace fn::dev {

int DevicesDock::diffSlot() const {
  const int t = trackIndex(fDiffTrack);
  if (t < 0) return -1;
  const fm::Value T = fTracks.at((size_t)t), F = T.get("fx");
  for (size_t i = 0; i < F.size(); ++i)
    if (F.at(i).get("id").str() == fDiffFx) return sceneFxIndex(F, (int)i, fm::scene::truthy(T.get("fxByp")));
  return -1;
}

bool DevicesDock::diffFolded(const std::string& track, const std::string& fx) const {
  const int t = trackIndex(track);
  const fm::Value F = t < 0 ? fm::Value() : fTracks.at((size_t)t).get("fx");
  for (size_t i = 0; i < F.size(); ++i)
    if (F.at(i).get("id").str() == fx) { const std::string g = song::fxTag(F.at(i)).id; return !g.empty() && folded(g); }
  return false;
}

void DevicesDock::listenDifference(const std::string& id) {
  if (cur() < 0 || !difference) return;
  flush();
  const std::string tid = trackId(), name = fxTitle(deviceValue(id));
  if (differs(tid, id)) { endDifference(); return; }
  const std::string t0 = std::move(fDiffTrack), f0 = std::move(fDiffFx);
  fDiffTrack = tid;
  fDiffFx = id;
  const int at = diffSlot();
  if (at < 0) {
    fDiffTrack = t0;
    fDiffFx = f0;
    if (window()) window()->notify(name + " is off, so it changes nothing. Switch it on to hear its difference.", 0);
    return;
  }
  if (diffFolded(tid, id)) foldGroup(song::fxTag(deviceValue(id)).id);  // the button that ends it must show
  difference(tid, at, id, true, [this, tid, id, w = std::weak_ptr<int>(fAlive)](bool ok) {
    if (ok || w.expired() || !differs(tid, id)) return;
    fDiffTrack.clear();
    fDiffFx.clear();
    differenceLooks();
    if (window()) window()->notify("The difference of this effect can't be heard right now.", 2);
  });
  differenceLooks();
  if (window()) window()->notify("You hear only what " + name + " changes. Click Difference again to hear the song.", 0);
}

void DevicesDock::endDifference() {
  if (fDiffFx.empty()) return;
  const std::string t = std::move(fDiffTrack), f = std::move(fDiffFx);
  fDiffTrack.clear();
  fDiffFx.clear();
  if (difference) difference(t, -1, f, false, nullptr);
  differenceLooks();
}

void DevicesDock::syncDifference() {
  if (fDiffFx.empty()) return;
  const bool inDock = !hidden() && !fFolded && !fClipOn && fTrack >= 0 && (size_t)fTrack < fTracks.size() && fTracks.at((size_t)fTrack).get("id").str() == fDiffTrack && !diffFolded(fDiffTrack, fDiffFx);
  if ((!inDock && !floatOf(fDiffTrack, fDiffFx)) || diffSlot() < 0) endDifference();
}

void DevicesDock::differenceLooks() {
  for (DevicePanel* p : fChain->panels()) p->setDifference(fTrack >= 0 && (size_t)fTrack < fTracks.size() && differs(std::string(fTracks.at((size_t)fTrack).get("id").str()), p->state().id));
  eachFloat([this](int t, DevicePanel& p) { p.setDifference(t >= 0 && differs(std::string(fTracks.at((size_t)t).get("id").str()), p.state().id)); });
}

}  // namespace fn::dev
