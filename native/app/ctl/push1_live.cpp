// Fortuan Native: the Live page on the Push (docs/clips/live-bars-plan.md 3.1, 3.3). While the app shows Live, Session mode shows
// it too: eight tracks as rows, the page from left to right. A pad with clips is lit in the track's colour; while the playhead
// passes it gets brighter, one step for each loop inside it. The upper buttons are the pages, their letters stand above them.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "ctl/push1.h"

namespace fn::ctl {
using namespace p1;

namespace {
// how bright a playing pad is: full, and pale (brighter still) from its second loop on; the palette has no more steps
int playShade(const CLivePad& p) { return p.at > 1 ? -1 : 0; }
}  // namespace

void Push1::wantLivePads(Want& w) {
  const auto ts = fM.tracks();
  const int now = fM.playing() ? (int)std::floor(fM.beat() / fLive.padBeats) : -1;
  for (int row = 0; row < 8 && fTrackBank + row < (int)ts.size(); ++row) {
    const auto pads = fM.livePads(fTrackBank + row);
    const uint8_t c = colorOf(ts[fTrackBank + row].rgb);
    for (int x = 0; x < (int)pads.size() && x < 8; ++x) {
      const int i = (7 - row) * 8 + x;
      const CLivePad& p = pads[x];
      if (p.loops) w.pad[i] = shade(c, x == now ? playShade(p) : 1);
      else w.pad[i] = p.filled || x == now ? 1 : 0;  // muted clips, and where the playhead is
      w.padRaw[i] = !p.loops || x == now;            // resting pads follow Pads brightness
    }
  }
}

void Push1::wantLivePages(Want& w) const {
  for (int x = 0; x < 8; ++x)
    w.btn[Row1 + x] = x == fLive.next ? kYellow : x >= (int)fLive.pages.size() ? kOff : x == fLive.page ? kGreen : kAmberDim;
}

void Push1::wantLiveScreen(Want& w) const {
  auto& L = w.line;
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack(), n = (int)fLive.pages.size();
  std::vector<std::string> names, letters;
  for (int t = fTrackBank; t < fTrackBank + 8 && t < (int)ts.size(); ++t)
    names.push_back(t == sel ? std::string(1, kSelGlyph) + shortName(ts[t].name, 7) : shortName(ts[t].name, 8));
  auto count = [](double v, const char* one, const char* many) {
    char b[24];
    std::snprintf(b, sizeof b, "%g ", v);
    return std::string(b) + (v == 1 ? one : many);
  };
  L[0] = cells8(names);
  L[1] = cells4({"Live", count(fLive.bars, "bar", "bars"), "Pad: " + count(fLive.padBeats, "beat", "beats"),
                 ts.empty() ? "" : "Tracks " + std::to_string(fTrackBank + 1) + "-" + std::to_string(std::min((int)ts.size(), fTrackBank + 8))});
  L[2] = "";
  for (int x = 0; x < 8 && x <= n; ++x) {
    const std::string s = x == n ? "+" : fLive.pages[x];
    letters.push_back(x == fLive.page ? std::string(1, kSelGlyph) + shortName(s, 7) : x == fLive.next ? ">" + shortName(s, 7) : shortName(s, 8));
  }
  L[3] = pageButtons() ? cells8(letters) : cells4({"Page " + fLive.pages[std::clamp(fLive.page, 0, n - 1)], "", fRow == 1 ? "Buttons: mute" : "Buttons: solo", ""});
}

}  // namespace fn::ctl
