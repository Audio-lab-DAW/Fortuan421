// Fortuan Native: Chord Match's presets on the Push's pads (the page's cmbBr*, tasks CPS / CPK / CPB / DUO): hold Note, or
// the Chord Match menu. The top two pad rows are the groups in their colours, the rows below the open group's presets, the
// bottom row the loaded preset's first eight chords to try it before letting go. Shift + a preset = favourite. Octave
// scrolls. Knob 1 = the next group, knob 2 = the next preset in it. Nothing moves here: it repaints on events only.
#include <algorithm>

#include "ctl/push1.h"
#include "frame/store.h"
#include "midiwin/midiwin.h"

namespace fn::ctl {

using namespace p1;

namespace {
// a preset's name over two display lines of 8; the chosen one starts both with the Push's arrow
std::pair<std::string, std::string> wrap2(const std::string& name, bool sel) {
  const size_t w = sel ? 7 : 8;
  std::string a = name, b;
  if (a.size() > w) {
    const size_t sp = name.rfind(' ', w);
    const size_t k = sp != std::string::npos && sp > 0 ? sp : name.find(' ');
    if (k == std::string::npos) return {(sel ? std::string(1, kSelGlyph) : "") + shortName(name, w), sel ? std::string(1, kSelGlyph) : ""};
    a = shortName(name.substr(0, k), w);
    b = name.substr(k);
    b.erase(0, b.find_first_not_of(' '));
    b = shortName(b, w);
  }
  const std::string s = sel ? std::string(1, kSelGlyph) : "";
  return {s + a, s + b};
}
}  // namespace

bool Push1::setsOpen() const { return fM.chordMatch() && (fSetsStay || (fHoldOpen && fHoldBtn == Note)); }

bool Push1::setsGrid() const { return fHub.prefs() && fHub.prefs()->text("cmb.padPage") == "grid"; }

int Push1::setsRows() const {  // pad rows that hold presets
  return setsGrid() ? 8 : 6 - (midiwin::padGroupCount() + 7) / 8;
}

void Push1::showSets(bool on) {
  if (!fM.chordMatch() || on == fSetsStay) return;
  if (on) setsBegin(); else setsEnd();
  fSetsStay = on;
  paint();
  fHub.rewake();
}

void Push1::setsBegin() {
  auto* cm = fM.chordMatch();
  // what sounds from the pads stops: they pick presets now
  for (auto& [n, tp] : fHeldPitch) {
    if (fArp.on) fArp.release(tp.first, tp.second);
    else fM.note(tp.first, false, tp.second, 0);
  }
  fHeldPitch.clear();
  if (fMode == Mode::Chord)
    for (int n : fHeld) cm->padUp((n - 36) % 8, (n - 36) / 8);
  fHeld.clear();
  fSetGroup = midiwin::padGroupOf(cm->cm, cm->cm.selected());
  fSetOff = 0;
  fSetTry = -1;
}

void Push1::setsEnd() {
  if (fSetTry >= 0) fM.chordMatch()->padUp(fSetTry, 7);
  fSetTry = -1;
}

void Push1::setsLoad(int set) {
  auto* cm = fM.chordMatch();
  setsEnd();
  cm->cm.load(set);
  cm->saveCmb();
  if (fMode != Mode::Chord) setChordMatch(true);  // picking a preset turns Chord Match on
  cm->cmbChanged();
}

// what pad j (0 = top left, row by row) of the page is
Push1::SetCell Push1::setsCell(int j) const {
  const auto& cm = fM.chordMatch()->cm;
  if (setsGrid()) {
    const auto o = midiwin::padOrder(cm);
    const int k = fSetOff * 8 + j;
    return k < (int)o.size() ? SetCell{SetCell::Set, o[k]} : SetCell{};
  }
  const int groups = midiwin::padGroupCount(), head = (groups + 7) / 8, y = j / 8;
  if (y < head) return j < groups ? SetCell{SetCell::Group, j} : SetCell{};
  if (y == 7) return cm.current().has[j % 8] ? SetCell{SetCell::Try, j % 8} : SetCell{};
  if (y == 6) return {};
  const auto items = midiwin::padGroupItems(cm, fSetGroup);
  const int k = (fSetOff + y - head) * 8 + j % 8;
  return k < (int)items.size() && items[k] >= 0 ? SetCell{SetCell::Set, items[k]} : SetCell{};
}

void Push1::setsScroll(int d) {
  const auto& cm = fM.chordMatch()->cm;
  const int n = (int)(setsGrid() ? midiwin::padOrder(cm) : midiwin::padGroupItems(cm, fSetGroup)).size();
  fSetOff = std::clamp(fSetOff + d, 0, std::max(0, (n + 7) / 8 - setsRows()));
}

void Push1::setsPad(int i, bool on, int vel) {
  auto* cm = fM.chordMatch();
  const int x = i % 8, j = (7 - i / 8) * 8 + x;
  if (!on) {
    if (fSetTry == x && j >= 56) setsEnd();
    return;
  }
  const SetCell c = setsCell(j);
  if (c.kind == SetCell::Group) {
    fSetGroup = c.i;
    fSetOff = 0;
  } else if (c.kind == SetCell::Set) {
    if (fShift) {
      cm->cm.setPin(c.i, !cm->cm.pinned(c.i));
      cm->saveCmb();
      cm->cmbChanged();
      setsScroll(0);
    } else {
      fSetLast[fSetGroup] = c.i;
      setsLoad(c.i);
    }
  } else if (c.kind == SetCell::Try) {
    setsEnd();
    fSetTry = c.i;
    cm->padDown(c.i, 7, fAccent ? 1.f : std::clamp(vel / 127.f, 0.05f, 1.f));
  }
}

void Push1::setsKnob(int k, int dir) {
  if (!dir) return;
  const auto& cm = fM.chordMatch()->cm;
  auto itemsOf = [&](int g) {
    auto a = midiwin::padGroupItems(cm, g);
    a.erase(std::remove(a.begin(), a.end(), -1), a.end());
    return a;
  };
  if (k == 0) {  // the next group that has presets: the one used there last, else its first
    const int n = midiwin::padGroupCount();
    int g = fSetGroup;
    std::vector<int> a;
    for (int t = 0; t < n && a.empty(); t++) {
      g = (g + dir + n) % n;
      a = itemsOf(g);
    }
    if (a.empty()) return;
    fSetGroup = g;
    const auto last = fSetLast.find(g);
    const int to = last != fSetLast.end() && std::count(a.begin(), a.end(), last->second) ? last->second : a[0];
    if (to != cm.selected()) setsLoad(to);
  } else {
    const auto a = itemsOf(fSetGroup);
    if (a.empty()) return;
    const int at = (int)(std::find(a.begin(), a.end(), cm.selected()) - a.begin()), n = (int)a.size();
    const int to = at == n ? a[0] : a[(at + dir + n) % n];
    fSetLast[fSetGroup] = to;
    if (to != cm.selected()) setsLoad(to);
  }
  // the loaded one stays in view
  const auto shown = setsGrid() ? midiwin::padOrder(cm) : midiwin::padGroupItems(cm, fSetGroup);
  const int row = (int)(std::find(shown.begin(), shown.end(), cm.selected()) - shown.begin()) / 8;
  if (row < fSetOff) fSetOff = row;
  else if (row >= fSetOff + setsRows()) fSetOff = row - setsRows() + 1;
  setsScroll(0);
}

void Push1::wantSetPads(Want& w) {
  const auto& cm = fM.chordMatch()->cm;
  const int cur = cm.selected();
  for (int j = 0; j < 64; j++) {
    const int i = (7 - j / 8) * 8 + j % 8;
    const SetCell c = setsCell(j);
    w.padRaw[i] = true;  // Pads brightness must not squeeze "open", "has presets" and "chosen" together
    if (c.kind == SetCell::Group) {
      const uint8_t col = colorOf(midiwin::padGroupColor(c.i) & 0xffffff);
      const auto items = midiwin::padGroupItems(cm, c.i);
      w.pad[i] = c.i == fSetGroup ? col : items.empty() ? 0 : shade(col, 2);
    } else if (c.kind == SetCell::Set) {
      const int g = midiwin::padGroupOf(cm, c.i);
      w.pad[i] = c.i == cur ? kPadGreen : cm.pinned(c.i) ? shade(kPadYellow, 1) : g >= 2 ? shade(colorOf(midiwin::padGroupColor(g) & 0xffffff), 1) : 1;
    } else if (c.kind == SetCell::Try) {
      const uint8_t col = colorOf(midiwin::chordColor(cm.current(), c.i) & 0xffffff);
      w.pad[i] = fSetTry == c.i ? kPadGreen : c.i == cm.cur() ? col : shade(col, 1);
    }
  }
}

std::array<std::string, 64> Push1::padTexts() const {
  std::array<std::string, 64> t;
  if (!fAttached) return t;
  if (setsOpen()) {
    const auto& cm = fM.chordMatch()->cm;
    for (int j = 0; j < 64; j++) {
      const SetCell c = setsCell(j);
      t[(7 - j / 8) * 8 + j % 8] = c.kind == SetCell::Group ? midiwin::padGroupName(c.i) : c.kind == SetCell::Set ? shortName(cm.set(c.i).name, 9)
                                   : c.kind == SetCell::Try ? midiwin::chordName(cm.current().ch[c.i], cm.current().cfg) : "";
    }
  } else if (mode() == Mode::Chord) {
    const auto look = fM.chordMatch()->cm.look();
    for (int i = 0; i < 64; i++) t[i] = look[i].text;
  }
  return t;
}

void Push1::wantSetScreen(Want& w) const {
  const auto& cm = fM.chordMatch()->cm;
  const auto& cur = cm.current();
  auto named = [](const std::string& n, bool sel) { return sel ? std::string(1, kSelGlyph) + shortName(n, 7) : shortName(n, 8); };
  if (setsGrid()) {
    const auto o = midiwin::padOrder(cm);
    for (int r = 0; r < 3; r++) {
      std::vector<std::string> n;
      for (int k = (fSetOff + r) * 8; k < std::min((int)o.size(), (fSetOff + r) * 8 + 8); k++) n.push_back(named(cm.set(o[k]).name, o[k] == cm.selected()));
      w.line[r] = cells8(n);
    }
    w.line[3] = cells4({"Knob 1 Group", midiwin::padGroupName(midiwin::padGroupOf(cm, cm.selected())), "Knob 2 Preset",
                        std::to_string(cm.selected() + 1) + "/" + std::to_string(cm.count())});
    return;
  }
  std::vector<std::string> groups, a, b, chords;
  const int g0 = fSetGroup / 8 * 8;
  for (int g = g0; g < std::min(midiwin::padGroupCount(), g0 + 8); g++) groups.push_back(named(midiwin::padGroupName(g), g == fSetGroup));
  const auto items = midiwin::padGroupItems(cm, fSetGroup);
  int row = fSetOff;  // the pad row that holds the loaded preset, else the first one shown
  const int at = (int)(std::find(items.begin(), items.end(), cm.selected()) - items.begin());
  if (at < (int)items.size() && at / 8 >= fSetOff && at / 8 < fSetOff + setsRows()) row = at / 8;
  for (int k = row * 8; k < std::min((int)items.size(), row * 8 + 8); k++) {
    const auto [l1, l2] = items[k] < 0 ? std::pair<std::string, std::string>() : wrap2(cm.set(items[k]).name, items[k] == cm.selected());
    a.push_back(l1);
    b.push_back(l2);
  }
  for (int x = 0; x < 8; x++) chords.push_back(cur.has[x] ? shortName(midiwin::chordName(cur.ch[x], cur.cfg), 8) : "");
  w.line[0] = cells8(groups);
  w.line[1] = items.empty() ? cells4({"No presets here", fSetGroup == 0 ? "Shift + a pad" : "Change one: it"}) : cells8(a);
  w.line[2] = items.empty() ? cells4({"yet", fSetGroup == 0 ? "makes a favourite" : "becomes yours"}) : cells8(b);
  w.line[3] = cells8(chords);
}

}  // namespace fn::ctl
