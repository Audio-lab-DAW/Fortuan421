// Split stereo pan (24 Dec 2026): a track's left and right channel have a place each between the speakers, as in Live and
// Logic. In the song: "split": {"on", "l", "r"} beside the track's "pan", which then moves both. In the engine: panl, panr.
#include <cmath>

#include "scene.h"
#include "song/knobs.h"
#include "song/song.h"

namespace fn::song {
using fm::Seg;
using fm::Value;

bool Song::panRuled(int ti) const {
  if (ti < 0 || ti >= (int)tracks.size()) return false;
  const Track& t = tracks[(size_t)ti];
  const std::string pid = "t:" + t.id + ":pan";
  if (const auto it = pauto.find(pid); it != pauto.end() && !it->second.empty() && !laneOff(pid)) return true;
  if (const auto it = t.envP.find("pan"); it != t.envP.end() && !it->second.empty()) return true;
  for (const std::string& m : modulatedPids(value().get("tracks"))) if (m == pid) return true;
  return false;
}

Song::SplitAt Song::splitTurned(int ti, bool on) const {
  const Track& t = tracks[(size_t)ti];
  SplitAt a{ti, on, t.panL, t.panR, t.pan};
  if (on == t.split) return a;
  const bool ruled = panRuled(ti);
  if (on) {
    if (ruled) { a.l = -1; a.r = 1; return a; }  // the pan goes on moving, over the whole width
    const bool had = value().get("tracks").at((size_t)ti).get("split").isObj();
    if (!had || std::fabs((t.panL + t.panR) / 2 - t.pan) > .005) { a.l = panSide(-1, t.pan); a.r = panSide(1, t.pan); }  // else: as it was split last
    a.pan = 0;
  } else if (!ruled) {
    a.l = panSide(t.panL, t.pan);
    a.r = panSide(t.panR, t.pan);
    a.pan = (a.l + a.r) / 2;
  }
  return a;
}

bool Song::setSplit(const std::vector<SplitAt>& to, const char* label, bool live) {
  if (to.empty()) return false;
  auto n = [](double v) { return Value::num(std::round(std::clamp(v, -1.0, 1.0) * 1e4) / 1e4); };
  fm::Tx x = tx(label, live);
  for (const SplitAt& a : to) {
    if (a.track < 0 || a.track >= (int)tracks.size()) continue;
    fm::ObjBuilder o;
    o.set(fm::key("on"), Value::boolean(a.on));
    o.set(fm::key("l"), n(a.l));
    o.set(fm::key("r"), n(a.r));
    const Seg T = Seg::key(fm::key("tracks")), i = Seg::idx((uint32_t)a.track);
    x.set({T, i, Seg::key(fm::key("split"))}, o.build());
    x.set({T, i, Seg::key(fm::key("pan"))}, n(a.pan));
  }
  return done(x, live);
}

}  // namespace fn::song
