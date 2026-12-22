// Fortuan Native: the Mixer's Throw button (the web app's FX throws): hold it on a return and the selected track sends into
// that return at the Throw level (or its own send if that is higher), let go and it is as before. While the song plays the
// throw is written as automation on the track's send lane: a clean step up and down.
#include <algorithm>
#include <cmath>

#include "arrange/arrange.h"
#include "mixer/mixer.h"
#include "song/knobs.h"
#include "song/shape.h"

namespace fn::ui {

namespace {
constexpr double kStep = 1 / 64.0;  // beats a step takes
std::vector<song::Pt> stepped(const std::vector<song::Pt>& old, double b0, double b1, double was, double level, double after) {
  std::vector<song::Pt> q;
  for (const song::Pt& p : old) if (p.b < b0 - 1e-6 || p.b > b1 + kStep + 1e-6) q.push_back(p);
  for (auto [b, v] : {std::pair{b0, was}, {b0 + kStep, level}, {std::max(b1, b0 + kStep), level}, {std::max(b1, b0 + kStep) + kStep, after}}) {
    song::Pt p;
    p.b = b;
    p.v = v;
    q.push_back(p);
  }
  std::stable_sort(q.begin(), q.end(), [](const song::Pt& x, const song::Pt& y) { return x.b < y.b; });
  return q;
}
}  // namespace

bool ArrangeScreen::throwDown(const std::string& ret) {
  if (!fSong || !fThrow.ret.empty()) return false;
  const int r = fSong->trackIndex(ret);
  if (r < 0 || fSong->tracks[(size_t)r].kind != "return") return false;
  const std::string name = fSong->tracks[(size_t)r].name;
  if (selTrack < 0 || selTrack >= (int)fSong->tracks.size() || fSong->tracks[(size_t)selTrack].kind == "return") {
    if (window()) window()->notify("Select a track first, then hold Throw to send it into " + name + ".");
    return false;
  }
  const std::string tid = fSong->tracks[(size_t)selTrack].id, pid = "t:" + tid + ":sd-" + ret;
  const song::Knob k = song::findKnob(fSong->value().get("tracks"), pid);
  if (!k) return false;
  fThrow = {};
  fThrow.ret = ret;
  fThrow.track = tid;
  fThrow.old = std::max(0.0, k.value);
  fThrow.level = std::max(fThrow.old, throwLevel);
  fThrow.b0 = fBeat;
  const bool off = fSong->value().get("pautoOff").get(pid).isBool();
  if (auto it = fSong->pauto.find(pid); it != fSong->pauto.end()) fThrow.pts = it->second;
  fThrow.lane = !off && !fThrow.pts.empty();
  fThrow.write = throwWrite && playing() && !(off && !fThrow.pts.empty());  // a lane that is switched off stays as it is
  fMixer->holdStrips = true;  // the pressed button stays
  fSong->throwSends({{selTrack, ret, fThrow.level, {}}}, "Throw into " + name, false);
  const auto links = fSong->sendLinks();
  const bool open = fLinks.count(pid) > 0;
  if (open) sendKnob(song::findKnob(fSong->value().get("tracks"), pid), fThrow.level);
  if (fThrow.lane && playing()) {  // the lane plays on: until the release it stays up (in the typed copy only)
    fSong->pauto[pid] = stepped(fThrow.pts, fThrow.b0, 1e9, song::ptsAt(fThrow.pts, fThrow.b0, fThrow.old), fThrow.level, fThrow.level);
    autoChanged();
  }
  edited(!open);
  fMixer->valuesChanged();
  return true;
}

void ArrangeScreen::throwUp() {
  if (fThrow.ret.empty()) return;
  const auto T = std::move(fThrow);
  fThrow = {};
  if (!fSong) return;
  const std::string pid = "t:" + T.track + ":sd-" + T.ret;
  const int ti = fSong->trackIndex(T.track), r = fSong->trackIndex(T.ret);
  if (ti >= 0) {
    double b1 = fBeat;
    if (b1 < T.b0 && fSong->loopOn) b1 = std::max(T.b0, fSong->loopB);  // held over the loop's end: up to there
    std::vector<song::Pt> pts;
    if (T.write && b1 - T.b0 > 0.02)
      pts = stepped(T.pts, T.b0, b1, T.lane ? song::ptsAt(T.pts, T.b0, T.old) : T.old, T.level, T.lane ? song::ptsAt(T.pts, b1 + kStep, T.old) : T.old);
    const bool wrote = !pts.empty();
    fSong->throwSends({{ti, T.ret, T.old, std::move(pts)}}, "Throw", true);
    if (!wrote && !T.pts.empty()) fSong->pauto[pid] = T.pts;
    sendKnob(song::findKnob(fSong->value().get("tracks"), pid), T.old);
    fMixer->holdStrips = false;
    edited(false);
    autoChanged();
    const std::string to = r >= 0 ? fSong->tracks[(size_t)r].name : "the return";
    if (window()) window()->notify(wrote ? "Threw into " + to + " and wrote it on the send lane. Undo takes it back."
                                         : "Threw into " + to + (throwWrite && !playing() ? ". Press play first to write it as automation." : "."));
  }
  fMixer->holdStrips = false;
  fMixer->valuesChanged();
}

std::vector<MenuItem> ArrangeScreen::throwMenu() {
  std::vector<MenuItem> o;
  MenuItem h;
  h.head = true;
  h.label = "Throw level";
  o.push_back(h);
  for (double v : {.25, .5, .8, 1.}) {
    MenuItem m;
    m.label = std::to_string((int)std::lround(v * 100)) + " %";
    m.check = true;
    m.checked = std::fabs(throwLevel - v) < .001;
    m.run = [this, v] { throwLevel = v; if (onThrowOpts) onThrowOpts(); };
    o.push_back(std::move(m));
  }
  h.label = "While the song plays";
  o.push_back(h);
  MenuItem w;
  w.label = "Write the throw as automation";
  w.check = true;
  w.checked = throwWrite;
  w.run = [this] { throwWrite = !throwWrite; if (onThrowOpts) onThrowOpts(); };
  o.push_back(std::move(w));
  return o;
}

}  // namespace fn::ui
