// Fortuan Native: Live on the Push (docs/native-ui/controllers.md, "Live on the Push"). Session switches Live on and shows its page:
// the buttons under the display are the parts of the song, their names stand above them; the pads are eight tracks against the
// parts, a column under each name; the button at the right end of a row holds its track. Everything here goes through
// ctl::Model to song::LivePlay, as a click in the app's row of parts does.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "ctl/push1.h"

namespace fn::ctl {
using namespace p1;

void Push1::livePress() {
  const bool here = fMode == Mode::Session && fBrKind < 0 && !fScales && !fRepeatPage;
  closeBrowser();
  fScales = fRepeatPage = false;
  if (fMode == Mode::Chord) setChordMatch(false);
  if (here && fLive.on) { fM.setLive(false); fMode = Mode::Note; return; }
  fMode = Mode::Session;
  if (!fLive.on) fM.setLive(true);
  fLive = fM.live();
  liveShowPart(fLive.wait >= 0 ? fLive.wait : fLive.part);
  if (fLive.parts.empty()) sayLine("The song has no parts yet. The first button makes one");
}

void Push1::liveShowPart(int p) {
  if (p < 0) return;
  if (p < fPartBank) fPartBank = p;
  if (p > fPartBank + 7) fPartBank = p - 7;
}

void Push1::livePart(int x) {
  const int p = fPartBank + x, n = (int)fLive.parts.size();
  if (p > n) return;
  const std::string t = fM.livePart(p, fShift && p == n);
  if (p == n && (int)fM.live().parts.size() > n) liveShowPart(n + 1);  // the new one and the + after it
  if (!t.empty()) sayLine(t);
}

void Push1::livePad(int x, int row) {
  if (fTrackBank + row < (int)fM.tracks().size() && fPartBank + x < (int)fLive.parts.size()) livePart(x);
}

// A pad is lit in its track's colour where the track has something in the part: full where it plays, dim elsewhere, blinking in the
// part that waits. The column of the playing part is grey where a track has nothing in it. A held track is pale in its own part.
void Push1::wantLivePads(Want& w) {
  auto pale = [](uint32_t c) { return ((c >> 1) & 0x7f7f7f) + 0x7f7f7f; };
  const auto ts = fM.tracks();
  const bool up = ((int)std::floor(fHub.now() / 0.3) & 1) != 0;
  fPartBank = std::clamp(fPartBank, 0, std::max(0, (int)fLive.parts.size() - 7));
  for (int row = 0; row < 8 && fTrackBank + row < (int)ts.size(); ++row) {
    const CLiveRow r = fM.liveRow(fTrackBank + row);
    const uint32_t c = ts[(size_t)(fTrackBank + row)].rgb;
    const int in = r.held ? r.heldPart : fLive.part;
    for (int x = 0; x < 8 && fPartBank + x < (int)r.clips.size(); ++x) {
      const int p = fPartBank + x, i = (7 - row) * 8 + x;
      if (r.clips[(size_t)p] != CLiveRow::Sounds) lit(w, i, 0xffffff, r.clips[(size_t)p] == CLiveRow::Muted || p == in ? 1 : 0);
      else if (p == in) lit(w, i, r.held ? pale(c) : c, r.held ? fLv.info : fLv.mark);
      else if (p == fLive.wait && !r.held) lit(w, i, c, up ? fLv.info : 0);
      else lit(w, i, c, fLv.rest);
    }
  }
}

void Push1::wantLiveButtons(Want& w) const {
  const bool up = ((int)std::floor(fHub.now() / 0.3) & 1) != 0;
  const int n = (int)fLive.parts.size(), tracks = (int)fM.tracks().size();
  for (int x = 0; x < 8 && partButtons(); ++x) {
    const int p = fPartBank + x;
    w.btn[Row1 + x] = p > n ? kOff : p == n ? kAmberDim : p == fLive.wait ? (up ? kYellow : kOff) : p == fLive.part ? kGreen : p == fLive.next ? kGreenDim : kAmberDim;
  }
  for (int r = 0; r < 8; ++r) {
    const int t = fTrackBank + r;
    w.btn[RateHi - r] = t >= tracks || !fLive.on ? kOff : fM.liveRow(t).held ? kGreen : kAmberDim;
  }
}

void Push1::wantLiveScreen(Want& w) const {
  auto& L = w.line;
  const auto ts = fM.tracks();
  const int sel = fM.selectedTrack(), n = (int)fLive.parts.size();
  std::vector<std::string> names, parts;
  for (int t = fTrackBank; t < fTrackBank + 8 && t < (int)ts.size(); ++t)
    names.push_back(t == sel ? std::string(1, kSelGlyph) + shortName(ts[(size_t)t].name, 7) : shortName(ts[(size_t)t].name, 8));
  auto name = [&](int p) { return p >= 0 && p < n ? fLive.parts[(size_t)p].name : std::string(); };
  const std::string tracks = ts.empty() ? "" : "Tracks " + std::to_string(fTrackBank + 1) + "-" + std::to_string(std::min((int)ts.size(), fTrackBank + 8));
  std::string round, next;
  if (fLive.on) {
    round = fLive.times > 0 ? std::to_string(std::min(fLive.round, fLive.times)) + " of " + std::to_string(fLive.times) : "goes round";
    next = fLive.wait >= 0 ? ">" + name(fLive.wait) : fLive.stops ? ">Stop" : fLive.next >= 0 ? ">" + name(fLive.next) : "";
    if (!next.empty() && fLive.left >= 0 && fM.playing()) {
      const std::string in = " " + std::to_string((int)std::ceil(fLive.left - 1e-6));
      next = shortName(next, 17 - in.size()) + in;
    }
  }
  L[0] = cells4({fLive.on ? fLive.part >= 0 ? name(fLive.part) : "Live" : "Live is off", round, next, tracks});
  // the dials: what you chose for this part, else the tracks' names over their buttons
  std::vector<std::string> dials, values;
  if (fPage == Page::Device)
    for (int i = 0; i < 8; ++i)
      if (const CParam p = fM.param("lm:" + std::to_string(i)); p.valid()) {
        dials.push_back(shortName(p.name, 8));
        values.push_back(shortName(p.text, 8));
      }
  L[1] = cells8(dials.empty() ? names : dials);
  if (fTouched >= 0 && fTouched < 8 && !dials.empty()) L[2] = cells8(values);
  else if (fLive.song.empty()) L[2] = dials.empty() ? "" : cells8(values);
  else {
    std::string a = "Next song: " + (fLive.songWaits ? ">" + shortName(fLive.song, 20) : shortName(fLive.song, 21));
    a.resize(34, ' ');  // half of the display
    L[2] = a + shortName(fLive.songSays, 17) + (fLive.songSays.empty() ? "" : ", ") + "Shift+Session";
  }
  for (int x = 0; x < 8 && fPartBank + x <= n; ++x) {
    const int p = fPartBank + x;
    parts.push_back(p == n ? "+" : p == fLive.part ? std::string(1, kSelGlyph) + shortName(name(p), 7) : p == fLive.wait ? ">" + shortName(name(p), 7) : shortName(name(p), 8));
  }
  L[3] = partButtons() ? cells8(parts) : cells4({fRow == 1 ? "Buttons: mute" : "Buttons: solo", "", "", ""});
}

}  // namespace fn::ctl
