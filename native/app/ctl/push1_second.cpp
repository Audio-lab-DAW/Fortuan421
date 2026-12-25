// Fortuan Native: the Push 1's pads as a second screen, and the quick ways to things (Ilja's picks of 25 Dec 2026, docs/native-ui/push.md).
// A View lies over what the pads play while a button is held: the map of pages (Select), the map of the song (Session), the bars of
// the loop (Shift + Play), the clip's notes (Clip), what can be deleted (Delete), the history (Undo), how many copies (Duplicate),
// how loud the click is (Metronome), and what a control does (User). Buttons that have a View act when they are let go, so that
// holding one never does anything by itself. Here too: the left dial, a knob that draws what it does, the count-in, recorded sound
// that runs past, sixteen strengths and the shape of a drum step, levels that glide, the light check and the touch strip.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "ctl/push1.h"
#include "ctl/push_help.h"
#include "frame/store.h"
#include "midiwin/midiwin.h"

namespace fn::ctl {
using namespace p1;
namespace hue = pic::hue;

namespace {
constexpr double kViewHold = .25;      // a tap is shorter
constexpr double kDialShow = .9, kTurnShow = 1, kRunStep = .12, kGlideSec = .25;
int padAt(int x, int row) { return (7 - row) * 8 + x; }  // rows from the top
std::string up1(std::string s) { if (!s.empty()) s[0] = (char)std::toupper((unsigned char)s[0]); return s; }
bool hasWord(std::string s, std::initializer_list<const char*> words) {
  for (auto& c : s) c = (char)std::tolower((unsigned char)c);
  for (auto* w : words) if (s.find(w) != std::string::npos) return true;
  return false;
}
}  // namespace

Push1::View Push1::viewOf(const std::string& a) {
  return a == "undo" ? View::History : a == "duplicate" ? View::Copies : a == "delete" ? View::Delete : a == "openpiano" ? View::Notes
       : a == "learn" ? View::Help : a == "m_session" ? View::Song : a == "loop" ? View::Loop : a == "metro" ? View::Click : View::None;
}

void Push1::openView(View v, bool stay) {
  fView = v;
  fViewStay = stay;
  fViewT = fHub.now();
  fEncAcc[900] = fEncAcc[901] = 0;
  fLoopFrom = -1;
  fHelpId.clear();
  if (v == View::Loop) {
    double a = 0, b = 0;
    if (fM.loopRange(&a, &b)) fLoopTop = std::max(0, (fM.barAt(a).bar) / 8 * 8 - 8);
    else fLoopTop = std::max(0, fM.barAt(fM.beat()).bar / 8 * 8 - 8);
  }
  if (v != View::None) { releasePads(); endMotion(); }
}
void Push1::closeView() {
  fView = View::None;
  fViewStay = false;
  fLoopFrom = -1;
}
void Push1::showView(View v) {
  if (fView == v) closeView(); else openView(v, true);
  paint();
  fHub.rewake();
}

// ================================================================ where the Push is
pic::Id Push1::pageNow() const {
  if (fView == View::Loop) return pic::Loop;
  if (fView == View::Help) return pic::Help;
  if (fHub.maps().learnOn()) return pic::User;
  const Page p = page();
  if (p == Page::Pan) return pic::Pan;
  if (p == Page::Hold) return fHoldBtn == p1::Scales ? pic::Scales : fHoldBtn == p1::Repeat ? pic::Repeat : fHoldBtn == p1::Quantize ? pic::Quantize : pic::Fixed;
  const Mode m = mode();
  if (m == Mode::Session && p == Page::Device) return pic::Session;
  return picOf(m, p, p != Page::Device);
}
std::string Push1::pageName() const {
  if (page() == Page::Master && fView == View::None) return "Master";
  return pic::info(pageNow()).name;
}
std::vector<std::string> Push1::switchedOn() const {
  std::vector<std::string> r;
  auto add = [&](bool on, const char* n) { if (on) r.push_back(n); };
  add(fArp.on, "Repeat");
  add(fAccent, "Accent");
  add(fRow == 1, "Mute");
  add(fRow == 2, "Solo");
  bool fixed = false;
  fM.fixedBars(&fixed);
  add(fixed, "Fixed");
  add(fM.loop(), "Loop");
  add(fM.metronome(), "Click");
  add(fM.autoRecording(), "Auto");
  return r;
}

// the display's first line: the page, then what is on
std::string Push1::header(const std::string& name, const std::string& mid) const {
  static const char* nn[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  std::string on;
  const auto all = switchedOn();
  for (auto& s : all) on += (on.empty() ? "" : " ") + (all.size() == 1 ? s : all.size() == 2 ? s.substr(0, 7) : s.substr(0, 16 / all.size() - 1));
  const std::string key = std::string(nn[(fM.keyRoot() % 12 + 12) % 12]) + " " + shortName(fM.scaleName(), 9) + (mode() == Mode::Note || mode() == Mode::Chord ? " " + std::to_string(shownOct()) : "");
  return cells4({shortName(name, 16), shortName(mid, 16), key, on});
}

// one of the sixteen pages, from the map or from the window
void Push1::goPage(pic::Id p) {
  const Now was = now();
  fPictured = false;
  if (fHub.maps().learnOn() && p != pic::User) fHub.maps().learnMode(false);  // its page is left
  closeView();
  closeBrowser();
  if (fSetsStay) { setsEnd(); fSetsStay = false; }
  if (fHoldOpen) { fHoldBtn = -1; fHoldOpen = false; }
  auto pads = [&](Mode m) {
    if (fMode == Mode::Chord && m != Mode::Chord) setChordMatch(false);
    if (fMode == Mode::Mixer && m != Mode::Mixer) { fM.openMixer(false); if (fPage == Page::Volume || fPage == Page::Pan) setPage(Page::Device); }
    if (m == Mode::Chord) setChordMatch(true); else fMode = m;
  };
  const bool overlay = p == pic::Scales || p == pic::Repeat;
  if (!overlay) fScales = fRepeatPage = false;
  switch (p) {
    case pic::Note: case pic::Drum: {
      const auto ts = fM.tracks();
      const int sel = fM.selectedTrack();
      if (sel < 0 || sel >= (int)ts.size() || ts[(size_t)sel].drum != (p == pic::Drum) || !ts[(size_t)sel].inst)
        for (int i = 0; i < (int)ts.size(); i++)
          if (ts[(size_t)i].inst && ts[(size_t)i].drum == (p == pic::Drum)) { fM.selectTrack(i); fDevice = -1; break; }
      pads(Mode::Note);
      setPage(Page::Device);
      if (p == pic::Drum && !drumTrack()) sayLine("No drum track yet. Add Track makes one");
      break;
    }
    case pic::Chord: pads(Mode::Chord); setPage(Page::Device); break;
    case pic::Session:
      if (fLive.can) { if (!(fMode == Mode::Session && fLive.on)) livePress(); }
      else pads(Mode::Session);
      break;
    case pic::Device:
      if (fMode == Mode::Mixer || fMode == Mode::Session) pads(Mode::Note);
      fTrackKnobs = false;
      setPage(Page::Device);
      break;
    case pic::Browse: openBrowser(2); break;
    case pic::Clip: if (fMode == Mode::Mixer) pads(Mode::Note); setPage(Page::Clip); break;
    case pic::Vol: setPage(Page::Volume); if (fMode == Mode::Chord) setChordMatch(false); fMode = Mode::Mixer; fM.openMixer(true); break;
    case pic::Pan: fRet.clear(); setPage(Page::Pan); break;
    case pic::Scales: fScales = fScalesOn = true; fChordTab = false; fRepeatPage = false; break;
    case pic::Repeat: fRepeatPage = true; fScales = false; break;
    case pic::Quantize: fHoldBtn = Quantize; fHoldOpen = true; break;
    case pic::User: fM.runCommand("ctl.learn"); break;
    case pic::Loop: openView(View::Loop, true); break;
    case pic::Metro: fM.setMetronome(!fM.metronome()); break;
    case pic::Help: openView(View::Help, true); break;
    default: break;
  }
  if (p == pic::Loop || p == pic::Help) { door(p); fSweep = fHub.now(); }
  else showChange(was);
  if (!fPictured) door(p);
  paint();
  fHub.rewake();
}

// ================================================================ hold a page's button: a look, and back
void Push1::startPeek(int cc) { fPeek = {cc, fHub.now(), fMode, fPage, fScales, fRepeatPage, fTrackKnobs, fM.mixerOpen(), fDevice}; }
bool Push1::endPeek(int cc) {
  if (fPeek.cc != cc) return false;
  const Peek p = fPeek;
  fPeek.cc = -1;
  if (fHub.now() - p.t < .45 || (fBrKind >= 0 && fBrKind != 2)) return false;
  const Now was = now();
  closeBrowser();
  if (fMode == Mode::Chord && p.md != Mode::Chord) setChordMatch(false);
  if (p.md == Mode::Chord) setChordMatch(true); else fMode = p.md;
  if (fM.mixerOpen() != p.mixer) fM.openMixer(p.mixer);
  setPage(p.pg);
  fScales = p.scales;
  fRepeatPage = p.repeat;
  fTrackKnobs = p.track;
  fDevice = p.device;
  picture(picOf(was.md, was.pg, was.pg != Page::Device), false);
  fSweep = fHub.now();
  return true;
}

// ================================================================ User held: everything only explains itself
void Push1::explain(const std::string& id) { fHelpId = id; }

// ================================================================ the left dial: one job of its own, another one while a button is held
void Push1::leftDial(int dl) {
  const View v = fView != View::None && !fViewStay ? fView : fWait.cc >= 0 ? viewOf(fWait.action) : View::None;
  if (v == View::History || v == View::Copies || v == View::Click) {
    if (fView != v) openView(v, false);
    if (v == View::Click && !fWait.used) fM.setMetronome(true);  // the tap is taken back: you want to hear it
    fWait.used = v != View::Copies || fWait.used;
    if (v == View::History) {
      int& a = fEncAcc[900];
      a += dl;
      for (; a >= 2; a -= 2) { if (fM.redoSteps() != 0) fM.redo(); }
      for (; a <= -2; a += 2) { if (fM.undoSteps() != 0) fM.undo(); }
    } else if (v == View::Copies) {
      int& a = fEncAcc[901];
      a += dl;
      if (std::abs(a) >= 2) { fCopies = std::clamp(fCopies + (a > 0 ? 1 : -1), 1, 8); a = 0; }
    } else {
      fM.setMetroLevel(std::clamp(fM.metroLevel() + dl * .03, 0.0, 1.0));
    }
    return;
  }
  if (fShift) { fM.setBpm(std::clamp(fM.bpm() + dl, 20.0, 999.0)); return; }
  fM.setBeat(std::max(0.0, std::floor(fM.beat() + 1e-6) + dl));
  fDialT = fHub.now();
}

double Push1::barStart(int bar) const {
  double b = 0;
  for (int i = 0; i < bar; i++) b += std::max(.25, fM.barAt(b).len);
  return b;
}

// ================================================================ the views' pads
void Push1::viewPad(int i, bool on, int vel) {
  (void)vel;
  const int x = i % 8, row = 7 - i / 8;
  if (!on) {
    if (fView == View::Loop && fLoopFrom == fLoopTop + row * 8 + x) {  // one bar alone
      const double a = barStart(fLoopFrom);
      fM.setLoopRange(a, a + fM.barAt(a).len);
      fLoopFrom = -1;
    }
    return;
  }
  fHitT[(size_t)i] = fHub.now();
  fHitEnd = fHub.now() + .1;
  switch (fView) {
    case View::Pages: {
      const auto p = (pic::Id)(row / 2 * 4 + x / 2);
      fCc = Select;
      goPage(p);
      if (fSelectHeld && fView == View::None) fSelectT = -1;  // the map is done; Select still down does not open it again
      break;
    }
    case View::Song: {
      fWait.used = true;
      const auto parts = fM.sections();
      if (row < 4) {
        const double len = std::max(1.0, fM.songBeats());
        const int bars = std::max(1, (int)std::ceil((fM.barAt(len - .01).bar + 1) / 32.0));
        const double b = barStart((row * 8 + x) * bars);
        if (b < len) fM.setBeat(b);
      } else {
        const int k = (row - 4) / 2 * 4 + x / 2;
        if (k < (int)parts.size()) {
          if (fLive.can && fLive.on) sayLine(fM.livePart(k)); else fM.setBeat(parts[(size_t)k].start);
        }
      }
      break;
    }
    case View::Loop: {
      const int bar = fLoopTop + row * 8 + x;
      if (fLoopFrom < 0) { fLoopFrom = bar; break; }
      const int a = std::min(bar, fLoopFrom), b = std::max(bar, fLoopFrom);
      const double s = barStart(a), e = barStart(b);
      fM.setLoopRange(s, e + fM.barAt(e).len);
      fLoopFrom = -1;
      break;
    }
    case View::Delete: {
      fWait.used = true;
      const int sel = fM.selectedTrack(), y = i / 8;
      const Mode md = mode();
      if (md == Mode::Drum && y >= 4) {
        fM.setStep(sel, 36 + fDrumSel, fStepPage * kSteps + row * 8 + x, .25, false, 0);
      } else if (md == Mode::Drum) {
        if (const int d = drumIndex(36 + i); d >= 0) { sayLine(fM.clearPitch(sel, 36 + d) ? "Its notes are gone. Undo brings them back" : "Nothing to delete there"); }
      } else if (md == Mode::Note) {
        if (const int p = padPitch(x, y); p >= 0) sayLine(fM.clearPitch(sel, p) ? "Its notes are gone. Undo brings them back" : "Nothing to delete there");
      }
      break;
    }
    case View::History: {
      fWait.used = true;
      const int n = std::max(0, fM.undoSteps()), r = std::max(0, fM.redoSteps()), first = std::max(0, n + r > 63 ? std::min(n - 40, n + r - 63) : 0);
      const int to = first + row * 8 + x;
      for (int k = n; k > to; k--) fM.undo();
      for (int k = n; k < std::min(to, n + r); k++) fM.redo();
      break;
    }
    case View::Copies:
      if (row >= 1 && row != 3 && row <= 5) fCopies = (row >= 4 ? 4 : 0) + x / 2 + 1;
      break;
    case View::Click:
      fWait.used = true;
      fM.setMetroLevel((8 - row) / 8.0);
      break;
    case View::Help: fHelpId = "pad" + std::to_string(36 + i); break;
    default: break;
  }
}

// the song in 32 fields, its parts in their colours; whole = over all the pads, else over the upper half
void Push1::wantSong(Want& w, bool whole) const {
  const auto parts = fM.sections();
  const double len = std::max(1.0, fM.songBeats()), at = fM.beat();
  const int bars = std::max(1, (int)std::ceil((fM.barAt(len - .01).bar + 1) / 32.0));
  double b = 0;
  for (int k = 0; k < 32; k++) {
    const double from = b;
    for (int i = 0; i < bars; i++) b += std::max(.25, fM.barAt(b).len);
    if (from >= len - 1e-6) break;
    uint32_t rgb = hue::White;
    bool here = false;
    for (auto& p : parts)
      if (from + 1e-6 >= p.start && from < p.start + p.len - 1e-6) { rgb = p.rgb; here = at >= p.start && at < p.start + p.len; }
    const bool now = at >= from - 1e-6 && at < b - 1e-6;
    const int step = now ? fLv.flash : here ? fLv.mark : fLv.rest;
    const int x = k % 8, row = k / 8;
    if (now) rgb = hue::White;
    if (whole) {
      lit(w, padAt(x, row * 2), rgb, step);
      lit(w, padAt(x, row * 2 + 1), rgb, now ? step : std::max(1, step / 2));
    } else {
      lit(w, padAt(x, row), rgb, step);
    }
  }
}

void Push1::wantViewPads(Want& w) {
  const double t = fHub.now();
  const bool blink = std::fmod(t, .5) < .25;
  auto clear = [&] { for (int i = 0; i < 64; i++) lit(w, i, 0, 0); };
  auto block = [&](int x, int row, uint32_t rgb, int step) { for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) lit(w, padAt(x + a, row + b), rgb, step); };
  auto put = [&](int x, int y, float l, uint32_t rgb) { lit(w, padAt(x, y), rgb, (int)std::lround(l * fLv.info)); };
  const int sel = fM.selectedTrack();
  switch (fView) {
    case View::Pages: {
      const pic::Id here = pageNow();
      for (int k = 0; k < pic::kPages; k++) {
        const bool on = k == here;
        block(k % 4 * 2, k / 4 * 2, pic::info((pic::Id)k).rgb, on ? (std::fmod(t, 1) < .12 ? 2 : fLv.info) : fLv.rest + ((k + k / 4) & 1));
      }
      break;
    }
    case View::Song: {
      clear();
      wantSong(w, false);
      const auto parts = fM.sections();
      const double at = fM.beat();
      for (int k = 0; k < std::min(8, (int)parts.size()); k++) {
        const auto& p = parts[(size_t)k];
        const bool here = fLive.on ? k == fLive.part : at >= p.start && at < p.start + p.len, wait = fLive.on && k == fLive.wait;
        block(k % 4 * 2, 4 + k / 4 * 2, p.rgb, wait ? (std::fmod(t, .2) < .1 ? fLv.info : 1) : here ? fLv.info : fLv.rest);
      }
      break;
    }
    case View::Loop: {
      double a = 0, b = 0;
      const bool on = fM.loopRange(&a, &b);
      const auto parts = fM.sections();
      const double end = fM.songBeats(), at = fM.beat();
      double s = barStart(fLoopTop);
      for (int k = 0; k < 64; k++) {
        const double e = s + std::max(.25, fM.barAt(s).len);
        const bool in = on && s >= a - 1e-6 && s < b - 1e-6, edge = in && (s < a + 1e-6 || e > b - 1e-6);
        uint32_t rgb = hue::White;
        for (auto& p : parts) if (s + 1e-6 >= p.start && s < p.start + p.len - 1e-6) rgb = p.rgb;
        if (fLoopFrom == fLoopTop + k) lit(w, padAt(k % 8, k / 8), hue::Lime, fLv.flash);
        else if (at >= s && at < e) lit(w, padAt(k % 8, k / 8), hue::White, fLv.flash);
        else if (in) lit(w, padAt(k % 8, k / 8), hue::Lime, edge ? fLv.info : fLv.mark);
        else lit(w, padAt(k % 8, k / 8), rgb, s < end ? 2 : 0);
        s = e;
      }
      break;
    }
    case View::Notes: {
      clear();
      double len = 0, at = -1;
      const auto notes = fM.clipNotes(sel, &len, &at);
      if (notes.empty()) { pic::draw(pic::Clip, .6f, t, put); dim(w, .4f); break; }
      std::set<int> ps;
      for (auto& n : notes) ps.insert(n.pitch);
      const int lo = *ps.begin(), hi = *ps.rbegin();
      auto rowOf = [&](int p) { return ps.size() <= 8 ? 7 - (int)std::distance(ps.begin(), ps.find(p)) : 7 - (int)std::lround((p - lo) * 7.0 / std::max(1, hi - lo)); };
      const auto ts = fM.tracks();
      const uint32_t rgb = sel >= 0 && sel < (int)ts.size() ? ts[(size_t)sel].rgb : hue::Pink;
      const double now = std::max(0.0, at < 0 ? 0 : at), from = std::floor(now * 4) / 4 - .5;  // the playhead stands in the third column
      for (int row = 0; row < 8; row++) lit(w, padAt(2, row), hue::White, 1);
      for (int pass = 0; pass < 2; pass++)  // the clip goes round: its beginning comes after its end
        for (auto& n : notes) {
          const double s = n.start + pass * len;
          for (int x = 0; x < 8; x++) {
            const double c = from + x * .25;
            if (c + .24 < s || c >= s + n.len - 1e-6) continue;
            const bool hit = x == 2, head = c <= s + 1e-6;
            lit(w, padAt(x, rowOf(n.pitch)), hit ? hue::White : rgb, hit ? fLv.flash : head ? fLv.mark : fLv.rest);
          }
        }
      break;
    }
    case View::Delete: {
      dim(w, .25f);
      const Mode md = mode();
      const int step = blink ? fLv.info : fLv.rest;
      if (md == Mode::Drum) {
        const auto pads = fM.drumPads(sel);
        double len = 0, at = 0;
        const auto notes = fM.clipNotes(sel, &len, &at);
        for (int d = 0; d < 16; d++) {
          bool any = false;
          for (auto& n : notes) any |= n.pitch == 36 + d;
          if (any) lit(w, d / 4 * 8 + d % 4, hue::Red, step);
        }
        const auto st = fM.steps(sel, 36 + fDrumSel, kSteps, .25, nullptr, fStepPage * kSteps);
        for (int k = 0; k < (int)st.size(); k++) if (st[(size_t)k]) lit(w, padAt(k % 8, k / 8), hue::Red, step);
      } else if (md == Mode::Note) {
        double len = 0, at = 0;
        std::set<int> ps;
        for (auto& n : fM.clipNotes(sel, &len, &at)) ps.insert(n.pitch);
        for (int i = 0; i < 64; i++) if (ps.count(padPitch(i % 8, i / 8))) lit(w, i, hue::Red, step);
      }
      break;
    }
    case View::History: {
      const int n = std::max(0, fM.undoSteps()), r = std::max(0, fM.redoSteps()), first = std::max(0, n + r > 63 ? std::min(n - 40, n + r - 63) : 0);
      for (int k = 0; k < 64; k++) {
        const int j = first + k;
        lit(w, padAt(k % 8, k / 8), j == n ? hue::White : hue::Violet, j == n ? fLv.flash : j < n ? fLv.mark : j <= n + r ? 2 : 0);
      }
      break;
    }
    case View::Copies:
      clear();
      for (int k = 0; k < 8; k++) block(k % 4 * 2, 1 + k / 4 * 3, hue::Lime, k + 1 == fCopies ? fLv.flash : k < fCopies ? fLv.mark : 1);
      break;
    case View::Click: {
      clear();
      const int h = (int)std::lround(fM.metroLevel() * 8);
      for (int row = 0; row < 8; row++) for (int x = 2; x < 6; x++) lit(w, padAt(x, row), hue::Amber, 8 - row <= h ? (8 - row == h ? fLv.info : fLv.mark) : 1);
      break;
    }
    case View::Help: {
      clear();
      const PushHelp* h = fHelpId.empty() ? nullptr : pushHelpFor(fHelpId);
      pic::draw(h ? h->pic : pic::Help, std::min(1.f, (float)(t - fViewT) * 3), t, put);
      break;
    }
    default: break;
  }
  for (int i = 0; i < 64; i++) if (t - fHitT[(size_t)i] < .099) lit(w, i, hue::White, fLv.flash);
}

void Push1::wantViewScreen(Want& w) const {
  auto& L = w.line;
  const auto parts = fM.sections();
  auto four = [&](const std::vector<std::string>& n, int from, int sel) {
    std::vector<std::string> c;
    for (int k = from; k < std::min((int)n.size(), from + 4); k++) c.push_back(k == sel ? std::string(1, kSelGlyph) + shortName(n[(size_t)k], 15) : shortName(n[(size_t)k], 16));
    return cells4(c);
  };
  const auto pos = fM.barAt(fM.beat());
  const std::string bar = "Bar " + std::to_string(pos.bar + 1);
  switch (fView) {
    case View::Pages: {
      std::vector<std::string> n;
      for (int k = 0; k < pic::kPages; k++) n.push_back(pic::info((pic::Id)k).name);
      for (int r = 0; r < 4; r++) L[(size_t)r] = four(n, r * 4, pageNow());
      w.wide = true;
      return;
    }
    case View::Song: {
      std::vector<std::string> n;
      int here = -1;
      for (auto& p : parts) { if (fM.beat() >= p.start && fM.beat() < p.start + p.len) here = (int)n.size(); n.push_back(p.name); }
      L = {cells4({"Song", bar, parts.empty() ? "No parts yet" : "Press a part", "Let go: back"}), "", four(n, 0, here), four(n, 4, here)};
      w.wide = true;
      return;
    }
    case View::Loop: {
      double a = 0, b = 0;
      const bool on = fM.loopRange(&a, &b);
      const std::string range = on ? "Bars " + std::to_string(fM.barAt(a).bar + 1) + " to " + std::to_string(fM.barAt(std::max(a, b - .01)).bar + 1) : "Loop is off";
      L = {cells4({"Loop", range, bar, fViewStay ? "Note: back" : "Let go: back"}), "",
           fLoopFrom < 0 ? "  Hold the first bar and press the last" : "  Now press the last bar",
           "  Pads: bars " + std::to_string(fLoopTop + 1) + " to " + std::to_string(fLoopTop + 64) + ". Up and Down: more"};
      return;
    }
    case View::Notes: {
      const CClip c = fM.selectedTrack() < 0 ? CClip() : fM.clip(fM.selectedTrack());
      L = {cells4({"Clip", c.id.empty() ? "No clip here" : shortName(c.name.empty() ? "Clip" : c.name, 16), c.lenText, "Let go: back"}), "", "  The notes of the clip run past the bright column", ""};
      return;
    }
    case View::Delete: L = {cells4({"Delete", "", "", "Let go: back"}), "", "  What can go is red. Press it", "  Lower buttons: a whole track"}; return;
    case View::History: {
      std::string last;
      const int n = std::max(0, fM.undoSteps(&last)), r = std::max(0, fM.redoSteps());
      L = {cells4({"History", std::to_string(n) + " back", std::to_string(r) + " forward", "Let go: stays"}), "",
           "  Last: " + (last.empty() ? "nothing yet" : shortName(last, 48)), "  Turn the left dial, or press a pad"};
      return;
    }
    case View::Copies: L = {cells4({"Duplicate", std::to_string(fCopies) + (fCopies == 1 ? " copy" : " copies"), "", "Let go: do it"}), "", "  Turn the left dial, or press a pad", ""}; return;
    case View::Click: L = {cells4({"Metronome", std::to_string((int)std::lround(fM.metroLevel() * 100)) + "%", "", ""}), "", "  How loud it clicks", "  Turn the left dial, or press a pad"}; return;
    case View::Help: {
      if (fHelpId.empty()) { L = {cells4({"Help", "", "", fViewStay ? "User: back" : "Let go: back"}), "", "  Press anything: it only tells what it does", ""}; return; }
      const PushHelp* h = pushHelpFor(fHelpId);
      auto row = [](const char* what, const char* t) { return *t ? std::string("  ") + what + t : std::string(); };
      std::vector<std::string> l = {row("", h->tap), row("Hold: ", h->hold), row("Shift: ", h->shift), row("Left dial: ", h->dial)};
      l.erase(std::remove(l.begin(), l.end(), std::string()), l.end());
      l.resize(3);
      L = {cells4({h->name, "", "", fViewStay ? "User: back" : "Let go: back"}), l[0], l[1], l[2]};
      return;
    }
    default: return;
  }
}

// ================================================================ a knob draws what it does, for a second
void Push1::wantTurned(Want& w) {
  if (fTurned.t < 0 || fHub.now() - fTurned.t > kTurnShow) return;
  if (fTurned.id.rfind("cm:", 0) == 0) {  // Chord Match: its four dials as four columns
    const auto& cm = fM.chordMatch()->cm;
    static constexpr uint32_t col[4] = {hue::Orange, hue::Cyan, hue::Yellow, hue::Violet};
    dim(w, .2f);
    for (int k = 0; k < 4; k++) {
      const int h = 1 + (int)std::lround(cm.zoneValue(k) * 7);
      for (int y = 0; y < 8; y++) lit(w, y * 8 + k * 2, col[k], y < h ? (k == fTurned.k ? fLv.info : fLv.rest) : 1);
    }
    return;
  }
  const CParam p = fM.param(fTurned.id);
  if (!p.valid()) return;
  dim(w, .12f);
  const float v = (float)std::clamp(p.norm, 0.0, 1.0);
  auto curve = [&](const std::function<float(int)>& h, uint32_t rgb) {  // heights from the bottom, the top of each column bright
    for (int x = 0; x < 8; x++) {
      const float q = std::clamp(h(x), 0.f, 8.f);
      for (int y = 0; y < 8; y++) if (y < q) lit(w, y * 8 + x, rgb, y >= q - 1 ? fLv.info : fLv.rest);
    }
  };
  const bool volume = fTurned.id.rfind("hd:", 0) == 0 || fTurned.id == "ms";
  auto isNear = [&](std::initializer_list<const char*> words, float none) {  // the same device's other dial
    for (auto& id : knobParams()) if (const CParam q = fM.param(id); q.valid() && hasWord(q.name, words)) return (float)q.norm;
    return none;
  };
  if (p.bipolar || fTurned.id.rfind("hp:", 0) == 0 || hasWord(p.name, {"pan"})) {
    const int at = (int)std::lround(v * 7);
    for (int x = 0; x < 8; x++) for (int y = 3; y < 5; y++) lit(w, y * 8 + x, hue::Blue, 2);
    const int mid = v < .5f ? 3 : 4;
    for (int x = std::min(at, mid); x <= std::max(at, mid); x++) for (int y = 3; y < 5; y++) lit(w, y * 8 + x, hue::Blue, fLv.mark);
    for (int y = 1; y < 7; y++) lit(w, y * 8 + at, hue::White, fLv.info);
  } else if (volume || hasWord(p.name, {"volume", "level", "gain", "output"})) {
    const int h = (int)std::lround(v * 8);
    for (int y = 0; y < 8; y++) for (int x = 2; x < 6; x++) lit(w, y * 8 + x, hue::Green, y + 1 == h ? fLv.info : y < h ? fLv.mark : 1);
  } else if (hasWord(p.name, {"cutoff", "freq", "filter", "reso"})) {
    const bool res = hasWord(p.name, {"reso"});
    const float cut = 1.5f + (res ? isNear({"cutoff", "freq"}, .6f) : v) * 5.2f, q = res ? v : isNear({"reso"}, .4f);
    curve([&](int x) { return x < cut - 1 ? 4.f : x < cut ? 4 + 3.6f * q : std::max(0.f, 5 - (x - cut) * 3.2f); }, hue::Cyan);
  } else if (hasWord(p.name, {"attack", "decay", "sustain", "release"})) {
    auto of = [&](const char* n, float none) { return hasWord(p.name, {n}) ? v : isNear({n}, none); };
    const float a = .3f + of("attack", .1f) * 2.2f, d = .4f + of("decay", .4f) * 1.8f, s = of("sustain", .6f) * 7 + .6f, r = .4f + of("release", .4f) * 2.6f, off = 7.6f - r;
    curve([&](int x) {
      const float u = x + .5f;
      return u < a ? 8 * u / a : u < a + d ? 8 - (8 - s) * (u - a) / d : u < off ? s : std::max(0.f, s * (1 - (u - off) / r));
    }, hue::Orange);
  } else {
    auto put = [&](int x, int y, float l, uint32_t rgb) { lit(w, padAt(x, y), rgb, (int)std::lround(l * fLv.info)); };
    pic::draw(pic::Device, v * 1.15f, fHub.now(), put);
  }
}

// ================================================================ recorded sound runs past
bool Push1::soundRuns() const {
  if (!fM.recording()) return false;
  const auto ts = fM.tracks();
  const int s = fM.selectedTrack();
  return s >= 0 && s < (int)ts.size() && !ts[(size_t)s].inst && !ts[(size_t)s].group;
}

// ================================================================ drums: sixteen strengths, and the shape of a held step
// the free quarter at the bottom right: x 4..7, y 0..3
void Push1::drumExtra(int x, int y, bool on) {
  const int sel = fM.selectedTrack(), pitch = 36 + fDrumSel, k = x - 4;
  if (fStep.step >= 0) {
    if (!on) return;
    CStep s = fM.step(sel, pitch, fStep.step, .25);
    if (!s.on) return;
    static constexpr double len[4] = {.5, 1, 2, 4}, shift[4] = {-.24, 0, .12, .24};
    if (y >= 2) s.vel = ((y == 3 ? 4 : 0) + k + 1) / 8.f;
    else if (y == 1) s.len = len[k];
    else s.shift = shift[k];
    fM.shapeStep(sel, pitch, fStep.step, .25, s);
    fStep.shaped = true;
    return;
  }
  const int note = 36 + y * 8 + x;
  if (!on) { releasePad(note); return; }
  fStrength = y * 4 + k;
  if (const auto ts = playTracks(); !ts.empty()) pressPad(note, pitch, (fStrength + 1) / 16.f, ts, false);
}

void Push1::wantDrumExtra(Want& w) {
  const int sel = fM.selectedTrack();
  auto at = [&](int k, int y) { return y * 8 + 4 + k; };
  if (fStep.step >= 0) {
    const CStep s = fM.step(sel, 36 + fDrumSel, fStep.step, .25);
    if (!s.on) return;
    const int v = std::clamp((int)std::lround(s.vel * 8), 1, 8), l = s.len < .75 ? 0 : s.len < 1.5 ? 1 : s.len < 3 ? 2 : 3;
    const int h = s.shift < -.1 ? 0 : s.shift < .06 ? 1 : s.shift < .18 ? 2 : 3;
    for (int k = 0; k < 8; k++) lit(w, at(k % 4, k < 4 ? 2 : 3), hue::Orange, k + 1 == v ? fLv.info : k < v ? fLv.mark : 1);
    for (int k = 0; k < 4; k++) {
      lit(w, at(k, 1), hue::Cyan, k == l ? fLv.info : k < l ? fLv.mark : 1);
      lit(w, at(k, 0), hue::Lime, k == h ? fLv.info : 1);
    }
    return;
  }
  for (int k = 0; k < 16; k++) lit(w, at(k % 4, k / 4), hue::Orange, 1 + k * 5 / 15);
  if (fStrength >= 0 && fHeld.count(36 + at(fStrength % 4, fStrength / 4))) lit(w, at(fStrength % 4, fStrength / 4), hue::Green, fLv.flash);
}

// ================================================================ the Mixer: a level glides to the height that was pressed
void Push1::stepGlides(double now) {
  for (size_t i = 0; i < fGlide.size();) {
    Glide& g = fGlide[i];
    const double p = std::clamp((now - g.t) / kGlideSec, 0.0, 1.0);
    fM.setParam(g.id, g.from + (g.to - g.from) * pic::ease((float)p));
    if (p < 1) { i++; continue; }
    fM.gestureEnd(g.id);
    fGlide.erase(fGlide.begin() + (long)i);
  }
}

// ================================================================ the light check
void Push1::startLightCheck() {
  if (!fAttached) return;
  releasePads();
  closeView();
  endMotion();
  fCheck.start((uint32_t)(fHub.now() * 1000));
  paint();
  fHub.rewake();
}
void Push1::stopLightCheck() {
  fCheck.stop();
  paint();
}

void Push1::setHint(const std::vector<int>& buttons, uint64_t pads, uint32_t rgb) {
  if (buttons == fHint && pads == fHintPads && rgb == fHintRgb) return;
  fHint = buttons;
  fHintPads = pads;
  fHintRgb = rgb;
  paint();
  fHub.rewake();
}

void Push1::teach(const std::string& line) {
  std::string l = shortName(line, 68);
  if (!l.empty()) l.resize(68, ' ');
  if (l == fTeach) return;
  fTeach = l;
  paint();
}

std::string Push1::buttonText(int cc) const {
  const auto ts = fM.tracks();
  if (cc >= p1::Row1 && cc < p1::Row1 + 8) {
    const int x = cc - p1::Row1;
    if (partButtons()) {
      const int p = fPartBank + x, n = (int)fLive.parts.size();
      return p < n ? fLive.parts[(size_t)p].name : p == n ? "+ part" : "";
    }
    if (fTrackBank + x >= (int)ts.size()) return "";
    return fRow == 1 ? "mute" : fRow == 2 ? "solo" : "arm";
  }
  if (cc >= p1::Row2 && cc < p1::Row2 + 8) {
    const int t = fTrackBank + cc - p1::Row2;
    return t < (int)ts.size() ? ts[(size_t)t].name : "";
  }
  if (cc >= p1::RateLo && cc <= p1::RateHi) return liveShown() ? (fTrackBank + p1::RateHi - cc < (int)ts.size() ? "hold" : "") : fMode == Mode::Mixer && cc == p1::RateHi ? "Master" : "";
  return "";
}

// ================================================================ the touch strip
// The app draws the strip's 24 lights itself (its free mode), so it also lets the bend go when the finger leaves.
void Push1::stripMsg(float v) {
  fStripV = v;
  if (onStrip && fStripDown) onStrip();
  if (fView == View::Help) { fHelpId = "strip"; return; }
  if (mode() == Mode::Chord && !setsOpen() && fM.chordMatch()->cm.harm() && fStripDown) {  // the strip strums the chord that is held
    const auto n = fM.chordMatch()->strumNotes();  // none = no chord is held: the strip bends
    if (!n.empty()) {
      const int s = std::clamp((int)((v + 1) / 2 * 12), 0, 11);
      if (s != fStripAt) {
        const int from = fStripAt < 0 ? s : fStripAt, d = s > from ? 1 : -1;
        for (int k = fStripAt < 0 ? s : from + d;; k += d) { fM.chordMatch()->strum(k); if (k == s) break; }
        fStripAt = s;
      }
      return;
    }
  }
  for (int t : playTracks()) {
    if (fO.strip == 1) fM.cc(t, 1, (v + 1) / 2);
    else fM.bend(t, v);
  }
}
void Push1::stripLeft() {
  fStripDown = false;
  if (fStripAt >= 0) fM.chordMatch()->strumEnd();
  fStripAt = -1;
  if (fO.strip == 1) return;
  fStripV = 0;
  for (int t : playTracks()) fM.bend(t, 0);
}
void Push1::wantStrip(Want& w) const {
  if (playTracks().empty() && mode() != Mode::Chord) return;
  const float at = (fStripV + 1) / 2;
  const bool strum = mode() == Mode::Chord && !setsOpen() && !fM.chordMatch()->strumNotes().empty();
  for (int i = 0; i < 24; i++) {
    uint8_t& l = w.strip[(size_t)i];
    if (strum) l = i / 2 == fStripAt ? 3 : i % 2 ? 1 : 0;  // twelve strings
    else if (fO.strip == 1) l = i < at * 24 - .01f ? 3 : 0;
    else l = std::fabs(i - at * 23) < 1.1f ? 3 : std::fabs(i - 11.5f) < 1 ? 1 : 0;
  }
}

}  // namespace fn::ctl
