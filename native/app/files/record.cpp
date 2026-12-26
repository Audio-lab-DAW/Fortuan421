// Fortuan Native (task RECB): Record (see files.h). Audio takes come from 421Thalamus as files; notes from the Capture
// path (midiwin::Hub::onNote) into NoteRec. No timer of its own: while recording, one wake of the window's frame clock
// about 20 times a second moves the picture of the take (only the new slice repaints) and follows the loop.
#include <utility>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <set>

#include "arrange/arrange.h"
#include "arrange/bar_parts.h"
#include "arrange/takes.h"
#include "core/parts_live.h"
#include "core/ui/view.h"
#include "core/ui/widgets.h"
#include "files/files.h"
#include "frame/frame.h"
#include "frame/settings.h"
#include "include/core/SkCanvas.h"
#include "midiwin/midiwin.h"
#include "pianoroll/piano_roll.h"
#include "song/engine.h"
#include "song/input_peak.h"
#include "song/song.h"

namespace fn::files {
namespace fs = std::filesystem;
using frame::Json;
using ui::MenuItem;

class FileServices::RecTick : public ui::View {
 public:
  explicit RecTick(FileServices& f) : fF(f) {}
  void wake(double) override { fF.recTick(); }

 private:
  FileServices& fF;
};

namespace {
// a level as the signs show it: 54 dB in steps of a twentieth, so that they are drawn again only when they show something else
float signLevel(double peak) {
  const double db = peak > 1e-6 ? 20 * std::log10(peak) : -120;
  return (float)(std::round(std::clamp((db + 54) / 54, 0.0, 1.0) * 20) / 20);
}
double wallClock() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

bool holdsNotes(const song::Song& s, int ti) {
  const song::Track& t = s.tracks[(size_t)ti];
  if (t.bus || t.group || t.kind == "audio") return false;
  for (auto& c : t.clips) if (c.midi) return true;
  return s.trackValue(ti).get("inst").isObj();
}
bool audioTrack(const song::Song& s, int ti) {
  const song::Track& t = s.tracks[(size_t)ti];
  return !t.bus && !t.group && !holdsNotes(s, ti);
}
std::string plain(const std::string& id) {  // a track id inside a JSON string
  std::string o;
  for (char c : id) if (c != '"' && c != '\\') o += c;
  return o;
}
std::string count(int n, const char* what) { return std::to_string(n) + " " + what + (n == 1 ? "" : "s"); }
}  // namespace

std::string inputChannels(const std::string& in) {
  if (in == "1+2") return "[0,1]";
  const size_t plus = in.find('+');
  const int a = std::max(1, std::atoi(in.c_str()));
  const int b = plus == std::string::npos ? a : std::max(1, std::atoi(in.c_str() + plus + 1));
  return "[" + std::to_string(a - 1) + "," + std::to_string(b - 1) + "]";
}

// ------------------------------------------------------------------------------------------------ the tracks' inputs

bool FileServices::onAudioTrack(int ti) const { const song::Song* s = fArr->song(); return s && audioTrack(*s, ti); }

std::string FileServices::trackInput(int ti) const {
  const song::Song* s = fArr ? fArr->song() : nullptr;
  const fm::Value v = s ? s->trackValue(ti).get("recIn") : fm::Value();
  return v.isStr() && !v.str().empty() ? std::string(v.str()) : inputDefault;
}
std::string FileServices::monitoring(int ti) const {
  const song::Song* s = fArr ? fArr->song() : nullptr;
  const fm::Value v = s ? s->trackValue(ti).get("mon") : fm::Value();
  const std::string m = v.isStr() ? std::string(v.str()) : monitorDefault;
  return m == "auto" || m == "in" ? m : "";
}
void FileServices::setTrackInput(int ti, const std::string& in) {
  song::Song* s = fArr ? fArr->song() : nullptr;
  if (!s || in == trackInput(ti)) return;
  s->editTrack(ti, "Input of a track", [&](fm::Value& t) {
    t = fm::objWith(t, fm::key("recIn"), fm::Value::str(in));
    return true;
  });
  fArr->edited(false);
}
void FileServices::setMonitoring(int ti, const std::string& m) {
  song::Song* s = fArr ? fArr->song() : nullptr;
  if (!s || m == monitoring(ti)) return;
  s->editTrack(ti, "Monitoring", [&](fm::Value& t) {
    t = fm::objWith(t, fm::key("mon"), fm::Value::str(m.empty() ? "off" : m));
    return true;
  });
  fArr->edited(false);
  if (m.empty()) return;
  if (fArr->engine().microphone(true) < 0) { fWin.notify("You can't hear the input. " + recordProblem("\"error\":\"microphone refused\""), 3); return; }
  fWin.notify("You hear the input through this track. With speakers near the microphone it can howl: use headphones.", 2);
}

void FileServices::syncMonitor(bool force) {
  song::Song* s = fArr ? fArr->song() : nullptr;
  if (fVoice) fVoice->songChanged();
  std::string list;
  if (s && recInput.empty())
    for (int i = 0; i < (int)s->tracks.size(); ++i) {
      const std::string& id = s->tracks[(size_t)i].id;
      const bool armed = fArr->armed(id), voice = fVoice && fVoice->listens(id) && !fVoice->waits();  // an instrument that plays what it hears
      const std::string m = voice ? "in" : audioTrack(*s, i) ? monitoring(i) : "";
      if (m.empty()) continue;
      list += std::string(list.empty() ? "" : ",") + "{\"id\":\"" + plain(id) + "\",\"ch\":" + inputChannels(trackInput(i)) + ",\"mode\":\"" +
              m + "\",\"armed\":" + (armed ? "true" : "false") + "}";
    }
  if (!force && list == fMonSent) return;
  if (list.empty() && fMonSent.empty()) return;  // the input stays closed
  auto line = [&](const std::string& l) {
    std::string q;
    fm::json::writeString(q, "[" + l + "]");
    std::string r = "{\"cmd\":\"vxin\",\"tracks\":" + q;
    const std::string uid = fFrame.prefs.text("audio.input");
    if (!uid.empty()) { std::string u; fm::json::writeString(u, uid); r += ",\"uid\":" + u; }
    return r + "}";
  };
  // another device: the input closes first (the engine keeps an open one)
  if (force && !fMonSent.empty() && !list.empty()) fArr->engine().send(line(""), nullptr);
  fMonSent = list;
  hear();
  fArr->engine().send(line(list), [this, some = !list.empty()](const std::string& a) {
    bool ok = false;
    const Json j = Json::parse(a, &ok);
    const Json* o = j.find("ok");
    if (some && ok && o && o->boolean() && fVoice) fVoice->opened(j.getNum("inMs"));
    if (!some || !ok || !o || o->boolean() || !fArr->engine().hasSound()) return;
    if (fVoice && fVoice->any()) fVoice->failed(j.get("error"));
    else fWin.notify("You can't hear the input. " + recordProblem("\"error\":" + Json(j.get("error")).dump()), 3);
  });
}

std::vector<MenuItem> FileServices::inputItems(int ti) {
  std::vector<MenuItem> out;
  auto& chs = frame::inputChannels();
  auto it = chs.find(fFrame.prefs.text("audio.input"));
  const int n = std::clamp(it == chs.end() ? 2 : it->second, 1, 32);
  const std::string cur = trackInput(ti);
  auto add = [&](const std::string& label, const std::string& v) {
    MenuItem m;
    m.label = label; m.check = true; m.checked = cur == v; m.run = [this, ti, v] { setTrackInput(ti, v); };
    out.push_back(m);
  };
  if (n == 1) { add("Input 1", "1+2"); return out; }  // a one-channel microphone: both sides get it
  for (int i = 1; i + 1 <= n; i += 2) add("Inputs " + std::to_string(i) + " + " + std::to_string(i + 1) + " (stereo)", std::to_string(i) + "+" + std::to_string(i + 1));
  out.push_back({"-"});
  for (int i = 1; i <= n; ++i) add("Input " + std::to_string(i), std::to_string(i));
  return out;
}

void FileServices::armMenu(int ti, SkPoint at) {
  song::Song* s = fArr ? fArr->song() : nullptr;
  if (!s || ti < 0 || ti >= (int)s->tracks.size()) return;
  const std::string id = s->tracks[(size_t)ti].id;
  const bool audio = audioTrack(*s, ti);
  std::vector<MenuItem> items;
  auto tick = [](const std::string& label, bool on, std::function<void()> run) {
    MenuItem m;
    m.label = label; m.check = true; m.checked = on; m.run = std::move(run);
    return m;
  };
  items.push_back(tick("Record on this track", fArr->armed(id), [this, id] { fArr->pressFlag(ui::ArrangeScreen::Flag::Arm, {fArr->song()->trackIndex(id)}); }));
  { MenuItem m; m.label = "Record on this track only"; m.run = [this, id] { fArr->disarmAll(); fArr->arm(id, true); }; items.push_back(m); }
  { MenuItem m; m.label = "Record on no track"; m.disabled = fArr->armedTracks().empty(); m.run = [this] { fArr->disarmAll(); }; items.push_back(m); }
  items.push_back({"-"});
  const std::string voice = VoiceIn::kind(*s, ti);
  if (audio || !voice.empty()) {
    MenuItem in;
    in.label = "Input";
    in.kids = inputItems(ti);
    items.push_back(in);
  }
  if (!voice.empty() && fVoice)
    items.push_back(tick(voice == "cortex" ? "Microphone: sing or hum to play it" : "Listen: play it with the microphone", fVoice->listens(id), [this, id] { fVoice->listen(id, !fVoice->listens(id)); }));
  if (audio) {
    MenuItem k;
    k.label = "Keep what was just played or sung"; k.disabled = !fArr->armed(id) || !earlySeconds(); k.run = [this] { keepPlayed(); };
    items.push_back(k);
    MenuItem mon;
    mon.label = "Hear the input (monitoring)";
    const std::string m = monitoring(ti);
    mon.kids = {tick("Off", m.empty(), [this, ti] { setMonitoring(ti, ""); }),
                tick("Auto: while this track is armed or records", m == "auto", [this, ti] { setMonitoring(ti, "auto"); }),
                tick("In: always", m == "in", [this, ti] { setMonitoring(ti, "in"); })};
    items.push_back(mon);
  }
  if (!audio) {
    items.push_back(tick("Quantize while recording", fFrame.prefs.flag("midi.recQuantize"), [this] { fFrame.cmds.run("rec.quantize"); }));
  }
  ui::openMenu(fWin, items, at);
}

// ------------------------------------------------------------------------------------------------ the monitor button
// (task RST-A, the web app's: a click goes Off, Auto, In; a right-click picks)

int FileServices::monitorButton(int ti) const {
  if (!onAudioTrack(ti)) return -1;
  const std::string m = monitoring(ti);
  return m == "in" ? 2 : m == "auto" ? 1 : 0;
}
bool FileServices::monitorHeard(int ti) const {
  const int m = monitorButton(ti);
  if (m <= 0 || !recInput.empty()) return false;
  return m == 2 || (fArr->armed(fArr->song()->tracks[(size_t)ti].id) && (!fArr->playing() || fArr->recordingAudio));
}
void FileServices::pickMonitor(int ti, const std::string& m) {
  song::Song* s = fArr ? fArr->song() : nullptr;
  if (!s || !onAudioTrack(ti)) return;
  setMonitoring(ti, m);
  const song::Track& t = s->tracks[(size_t)ti];
  if (m == "auto" && !fArr->armed(t.id)) fWin.notify(t.name + ": Auto monitoring. Arm the track to hear its input.", 0);
}
void FileServices::monitorMenu(int ti, SkPoint at) {
  const int now = monitorButton(ti);
  if (now < 0) return;
  std::vector<MenuItem> v;
  { MenuItem h; h.label = "Input monitoring of " + fArr->song()->tracks[(size_t)ti].name; h.head = true; v.push_back(h); }
  auto add = [&](const char* label, const char* sub, int k, const char* mode) {
    MenuItem m;
    m.label = label; m.sub = sub; m.check = true; m.checked = now == k;
    m.run = [this, ti, mode] { pickMonitor(ti, mode); };
    v.push_back(m);
  };
  add("Off", "Not heard (use direct monitoring)", 0, "");
  add("Auto", "Heard when armed and stopped or recording, the take on playback", 1, "auto");
  add("In", "Always heard through the track", 2, "in");
  ui::openMenu(fWin, v, at);
}

// ------------------------------------------------------------------------------------------------ install

void FileServices::installRecord() {
  fTick = std::make_unique<RecTick>(*this);
  if (fArr) midiwin::hub().keepInput = [this] { keepPlayed(); };
  if (!fArr) return;
  fVoice = std::make_unique<VoiceIn>(*this, fWin, fFrame, *fArr);
  fLive = std::make_unique<LiveRecorder>(*this, fWin, fFrame, *fArr);
  fArr->onArmed = [this] { fVoice->armed(); syncMonitor(); syncEarly(); };
  fArr->monitorOf = [this](int t) { return monitorButton(t); };
  fArr->onMonitor = [this](int t) { const int m = monitorButton(t); if (m >= 0) pickMonitor(t, m == 0 ? "auto" : m == 1 ? "in" : ""); };
  fArr->onMonitorMenu = [this](int t, SkPoint at) { monitorMenu(t, at); };
  fArr->monitorHears = [this](int t) { return monitorHeard(t); };
  fArr->onMonitorPick = [this](int t, int m) { pickMonitor(t, m == 1 ? "auto" : m == 2 ? "in" : ""); };
  fArr->onArmMenu = [this](int t, SkPoint at) { armMenu(t, at); };
  fArr->inputOf = [this](int t) { return trackInput(t); };
  fArr->onInputMenu = [this](int t, SkPoint at) { ui::openMenu(fWin, inputItems(t), at); };
  fArr->soundStart = [this](const std::string& t, std::function<void(bool)> f) { slotSoundStart(t, std::move(f)); };
  fArr->soundStop = [this](std::function<void(ui::SlotSound&&)> f) { slotSoundStop(std::move(f)); };
  fArr->recordOver = [this](SkCanvas* c, const SkRect& r) { drawTake(c, r); };
  fArr->takeRunning = [this](double& from) {  // the playhead is red over a take, and the ruler shows how far it reaches
    if (fLive->from(from)) return true;
    if (fRec != RecOn || fArr->song() != fRecSong || !fRecSong) return false;
    from = fPass > 0 && fRecSong->loopOn ? fRecSong->loopA : fNotes.from();
    if (fPunch) from = std::max(from, fLoopA);
    return true;
  };
  fArr->takeMenuExtra = [this](std::vector<MenuItem>& out) {
    MenuItem m;
    m.label = "Loop recording of notes: one take lane per pass";
    m.check = true;
    m.checked = !fFrame.prefs.flag("midi.takesOverdub");
    m.run = [this] { fFrame.cmds.run("rec.midiTakes"); };
    out.push_back(m);
  };
  auto before = fArr->onSongChanged;
  fArr->onSongChanged = [this, before] { if (before) before(); syncMonitor(); syncEarly(); };
  midiwin::hub().onNote = [this](const std::string& track, int p, float v, bool on, double beat, int pass) {
    if (fArr->noteTap && fArr->noteTap(track, p, v, on, beat, pass)) return;
    if (fLive->note(track, p, v, on, beat)) return;
    if (fRec != RecOn || std::find(fRecNotes.begin(), fRecNotes.end(), track) == fRecNotes.end()) return;
    if (fFixLen > 0 && std::isfinite(beat) && fixedAt(beat, pass) >= fFixLen) {  // past the fixed length: only what is held ends, there
      if (!on) beat = fixedEnd(&pass);
      else return;
    }
    if (on) fNotes.noteOn(track, p, v, beat, pass); else fNotes.noteOff(track, p, beat, pass);
  };
  fArr->onPlayedExpr = [this](const std::string& track, int p, bool bend, float v, double age) {
    if (fRec != RecOn || std::find(fRecNotes.begin(), fRecNotes.end(), track) == fRecNotes.end()) return;
    auto* sink = midiwin::hub().sink;
    int pass = 0;
    if (sink) { const double beat = sink->heard(age, &pass); fNotes.expr(track, p, bend, v, beat, pass); }
  };
  auto C = [this](const char* id, const char* title, const char* kw, std::function<void()> run, std::function<bool()> on = nullptr) {
    frame::CommandDef d;
    d.id = id; d.title = title; d.group = "Transport"; d.keywords = kw; d.run = std::move(run); d.checked = std::move(on);
    fFrame.cmds.add(std::move(d));
  };
  auto sel = [this] { song::Song* s = fArr->song(); return s && fArr->selTrack >= 0 && fArr->selTrack < (int)s->tracks.size() ? s->tracks[(size_t)fArr->selTrack].id : std::string(); };
  auto arm = [this, sel](bool other) {
      const std::string id = sel();
      song::Song* s = fArr->song();
      if (id.empty() || s->tracks[(size_t)fArr->selTrack].group || s->tracks[(size_t)fArr->selTrack].bus) { fWin.notify("Select an audio or instrument track first", 0); return; }
      const std::vector<int> several = fArr->severalTracks(fArr->selTrack);
      fArr->pressFlag(ui::ArrangeScreen::Flag::Arm, several.empty() ? std::vector<int>{fArr->selTrack} : several, other);
    };
  C("rec.arm", "Arm the selected track for recording", "record arm track input", [arm] { arm(false); }, [this, sel] { return fArr->armed(sel()); });
  C("rec.armOther", "Arm the selected track: add it, or only it", "record arm together several more exclusive opposite", [arm] { arm(true); });
  C("rec.discard", "Stop recording and throw the take away", "record cancel discard abort take delete stop", [this] {
      if (fLive->on()) { fLive->discard(); return; }
      if (fRec != RecOn) { if (fArr->playing()) fArr->stop(); return; }
      fDiscard = true;
      toggleRecord();
      if (fArr->playing()) fArr->stop();
    });
  C("rec.keepPlayed", "Keep what was just played or sung (armed audio tracks)", "record capture before early pre retroactive missed take sound audio input", [this] { keepPlayed(); });
  C("rec.disarmAll", "Disarm all tracks", "record arm off", [this] { fArr->disarmAll(); });
  C("rec.punch", "Punch in and out: record only between the locators", "record punch range drop in", [this] {
      const bool on = !fFrame.prefs.flag("rec.punch");
      fFrame.prefs.set("rec.punch", Json(on));
      fArr->timeline()->invalidate();
      fWin.notify(on ? "Punch is on: Record keeps only what lies between the left and right locator" : "Punch is off", 0);
    }, [this] { return fFrame.prefs.flag("rec.punch"); });
  C("rec.fixed", "Fixed length recording on or off", "record length bars stop by itself push", [this] {
      const bool on = !fFrame.prefs.flag("rec.fixed");
      fFrame.prefs.set("rec.fixed", Json(on));
      const int n = std::max(1, std::atoi(fFrame.prefs.text("rec.fixedBars").c_str()) ? std::atoi(fFrame.prefs.text("rec.fixedBars").c_str()) : 4);
      fWin.notify(on ? "Recordings end by themselves after " + std::to_string(n) + (n == 1 ? " bar" : " bars") + ", the song plays on" : "Recordings end when you stop them", 0);
      fArr->frameStateChanged();
    }, [this] { return fFrame.prefs.flag("rec.fixed"); });
  C("rec.menu", "Record settings", "record punch quantize takes options", [this] {
      std::vector<MenuItem> items;
      auto tick = [&](const char* label, bool on, const char* cmd) {
        MenuItem m;
        m.label = label; m.check = true; m.checked = on; m.run = [this, cmd] { fFrame.cmds.run(cmd); };
        items.push_back(m);
      };
      tick("Punch in and out: only between the locators", fFrame.prefs.flag("rec.punch"), "rec.punch");
      tick("Fixed length: stop recording by itself", fFrame.prefs.flag("rec.fixed"), "rec.fixed");
      tick("Quantize notes while recording", fFrame.prefs.flag("midi.recQuantize"), "rec.quantize");
      tick("Loop recording of notes: one take lane per pass", !fFrame.prefs.flag("midi.takesOverdub"), "rec.midiTakes");
      items.push_back({"-"});
      if (partsLive) {
        { MenuItem h; h.label = "Record while Live is on"; h.head = true; items.push_back(h); }
        const std::string to = fFrame.prefs.text("live.recordTo");
        tick("Layers when a track is armed, else a new song", to.empty() || to == "auto", "live.recordTo.auto");
        tick("Always a new song, with the armed tracks in it", to == "song", "live.recordTo.song");
        tick("Always layers into the part that plays", to == "part", "live.recordTo.part");
        { MenuItem m; m.label = "Make a song of what was just played"; m.disabled = fArr->liveLog.log.empty(); m.run = [this] { fFrame.cmds.run("live.keep"); }; items.push_back(m); }
        items.push_back({"-"});
      }
      MenuItem k;
      k.label = "Keep what was just played or sung"; k.sub = "The last seconds of the armed audio tracks become clips"; k.disabled = armedInputs().empty() || !earlySeconds(); k.run = [this] { keepPlayed(); };
      items.push_back(k);
      MenuItem d;
      d.label = "Disarm all tracks"; d.disabled = fArr->armedTracks().empty(); d.run = [this] { fArr->disarmAll(); };
      items.push_back(d);
      ui::openMenu(fWin, items, fArr->recordMenuAt());
    });
  C("rec.quantize", "Quantize notes while recording on or off", "record quantise input snap", [this] {
      const bool on = !fFrame.prefs.flag("midi.recQuantize");
      fFrame.prefs.set("midi.recQuantize", Json(on));
      fWin.notify(on ? "New notes snap to the grid while you record (the piano roll's Quantize settings)" : "Notes are recorded as you play them", 0);
    }, [this] { return fFrame.prefs.flag("midi.recQuantize"); });
}

void FileServices::uninstallRecord() {
  midiwin::hub().onNote = nullptr;
  midiwin::hub().keepInput = nullptr;
  if (!fArr) return;
  fArr->onArmed = nullptr;
  fArr->onPlayedExpr = nullptr;
  fArr->onArmMenu = nullptr;
  fArr->inputOf = nullptr;
  fArr->onInputMenu = nullptr;
  fArr->recordOver = nullptr;
  fArr->takeRunning = nullptr;
  fArr->soundStart = nullptr;
  fArr->soundStop = nullptr;
  fArr->takeMenuExtra = nullptr;
  fArr->onSongChanged = nullptr;
  fVoice.reset();
  fLive.reset();
}

// ------------------------------------------------------------------------------------------------ record

bool FileServices::punching() const {
  const song::Song* s = fArr ? fArr->song() : nullptr;
  return s && fFrame.prefs.flag("rec.punch") && s->loopB > s->loopA + 1 / 64.0;
}

void FileServices::recChanged() {
  if (onRecording) onRecording();
  if (fArr) fArr->frameStateChanged();  // the Record button
  if (fRec == RecOff && fArr) { fArr->recLevels({}); fInLevel = 0; fLevelAsked = false; }
  if (fRec == RecOff) syncEarly();  // the first recording may have brought the microphone's permission
  hear();
}

void FileServices::resetOptions() {
  recInput.clear(); recTakeName.clear(); recTrim = false; recNewTrack = false;
  if (fArr) fArr->engine().recordInput.clear();
}

double FileServices::fixedAt(double beat, int pass) const {
  const int k = pass - fFixPass;
  return beat - fFixFrom + (fLoopOn && k > 0 ? k * (fLoopB - fLoopA) : 0);
}

double FileServices::fixedEnd(int* pass) const {
  const double end = fFixFrom + fFixLen, L = fLoopB - fLoopA;
  int k = 0;
  if (fLoopOn && L > 1e-6 && fFixFrom < fLoopB) k = std::max(0, (int)std::ceil((end - fLoopB) / L - 1e-6));
  if (pass) *pass = fFixPass + k;
  return end - k * L;
}

double FileServices::fixedSeconds(double from) const {
  const song::TempoMap& m = fArr->song()->tempo;
  int pass = 0;
  const double end = fixedEnd(&pass);
  return m.secOf(end) - m.secOf(from) + (pass - fFixPass) * (m.secOf(fLoopB) - m.secOf(fLoopA));
}

void FileServices::startNotes() {
  song::Song& s = *fArr->song();
  const double from = fArr->playing() ? fArr->beatNow() : fArr->cursor();
  if (!fPiece) { fLoopOn = s.loopOn; fLoopA = s.loopA; fLoopB = s.loopB; }
  fNotes.begin(from, fLoopOn, fLoopA, fLoopB);
  fTakes = 0;
  if (fPunch) fNotes.punch(fLoopA, fLoopB);
  fPass = 0;
  if (fArr->playing()) fArr->engine().heardBeat(0, &fPass);
  fDrawnTo = from;
  // a fixed length counts from the bar line closest to where Record was pressed. Punch has its own end
  fFixFrom = from; fFixPass = fPass; fFixLen = 0; fFixDone = false;
  if (fFrame.prefs.flag("rec.fixed") && !fPunch) {
    const int n = std::atoi(fFrame.prefs.text("rec.fixedBars").c_str()), bar = s.sigs.pos(s.sigs.nearestBar(from) + 1e-6).bar;
    fFixLen = s.sigs.barStart(bar + (n > 0 ? n : 4)) - from;
  }
  fHeardPlay = false;
}

void FileServices::toggleRecord() {
  if (!fArr || !fArr->song()) { fWin.notify("Open a song first", 2); return; }
  if (fRec == RecOff && !fSlotSound && (fLive->on() || (fArr->livePlay().on() && recInput.empty() && !recNewTrack))) { fLive->toggle(); return; }
  song::Engine& e = fArr->engine();
  song::Song& s = *fArr->song();
  if (fRec == RecOn) {
    int pass = 0;
    double now = e.heardBeat(0, &pass);
    if (fVoice) fVoice->recordEnds();
    if (fFixDone) now = fixedEnd(&pass);
    fNotes.write(s, true, now, pass);
    if (fFixDone && !fLoopOn) fNotes.fitClips(s, s.sigs.pos(s.sigs.nearestBar(fFixFrom) + 1e-6).start, now);
    if (!fRecAudio.empty()) {
      fRec = RecStopping;
      e.recordStop([this](bool ok, std::string res) {
        bool parsed = false;
        Json j = Json::parse("{" + res + "}", &parsed);
        int n = 0, first = -1;
        std::string err = ok ? "" : recordProblem(res);
        if (ok && parsed && j.find("takes") && fArr->song() == fRecSong) placeTakes(*j.find("takes"), n, first, err);
        endRecord(n, first, err);
      });
      return;
    }
    endRecord(0, -1, "");
    return;
  }
  if (fRec != RecOff) return;
  if (fSlotSound) { fArr->hSlotRec().end(); return; }  // Record ends the take in the slot

  // where it goes: the armed tracks, else the selected one, else a new audio track (made when the take comes in)
  fRecAudio.clear();
  fRecNotes.clear();
  std::string tracks;
  auto take = [&](int ti) {
    const std::string& id = s.tracks[(size_t)ti].id;
    if (holdsNotes(s, ti)) {
      fRecNotes.push_back(id);
      const std::string to = fVoice ? fVoice->target(s, ti) : "";  // a Mouth Kit that plays another track: the take goes there
      if (!to.empty() && fVoice->listens(id)) fRecNotes.push_back(to);
      return;
    }
    if (!audioTrack(s, ti)) return;
    fRecAudio.push_back(id);
    tracks += std::string(tracks.empty() ? "" : ",") + "{\"id\":\"" + plain(id) + "\",\"ch\":" + inputChannels(recInput.empty() ? trackInput(ti) : "1+2") + (recInput.empty() && earlySeconds() ? ",\"early\":true}" : "}");
  };
  const bool special = !recInput.empty() || recNewTrack;  // the computer's sound: the selected audio track or a new one
  if (!special)
    for (int i = 0; i < (int)s.tracks.size(); ++i) if (fArr->armed(s.tracks[(size_t)i].id)) take(i);
  if (tracks.empty() && fRecNotes.empty() && !recNewTrack && fArr->selTrack >= 0 && fArr->selTrack < (int)s.tracks.size() &&
      !(special && !audioTrack(s, fArr->selTrack)))
    take(fArr->selTrack);
  if (tracks.empty() && fRecNotes.empty()) {
    fRecAudio = {"new"};
    tracks = "{\"id\":\"new\",\"ch\":[0,1]}";
  }
  fRecSong = &s;
  fSound = false;
  fEarly = 0;
  fEarlyClip.clear();
  fWasPlaying = fArr->playing();
  fNotes.quantize = fFrame.prefs.flag("midi.recQuantize");
  fNotes.lanes = !fFrame.prefs.flag("midi.takesOverdub");
  if (fArr->pianoRoll()) { fNotes.q = fArr->pianoRoll()->q; fNotes.snap = fArr->pianoRoll()->snapStep(); }
  e.refreshLatency();
  // punch: only the part between the locators is kept; playing starts before it (a bar, when the cursor is past it)
  fPiece = recInput.empty() && !recNewTrack && fArr->recordPiece(fLoopA, fLoopB);
  fPunch = fPiece || punching();
  if (fPiece) {  // only the marquee: from a bar before it, and the loop waits
    fLoopOn = false;
    fArr->restLoop(true);
    if (!fArr->playing() || fArr->beatNow() >= fLoopA) fArr->locate(std::max(0.0, fLoopA - s.sigs.at(fLoopA).barLen()));
  }
  if (fPunch && !fPiece && !fArr->playing() && fArr->cursor() >= s.loopB - 1e-6) fArr->locate(std::max(0.0, s.loopA - 4));
  auto go = [this] {
    fRec = RecOn;
    startNotes();
    if (!fArr->playing()) fArr->play(fArr->cursor());
    const std::string key = fFrame.cmds.keyText("transport.record");
    fWin.notify(std::string(fPiece ? "Recording only the marquee…" : "Recording…") + (key.empty() ? "" : " press " + key + " again to stop"), 2);
    fWin.wakeAt(fTick.get(), fWin.now() + 0.05);
  };
  if (fRecAudio.empty()) {
    fRec = RecOn;
    recChanged();
    go();
    return;
  }
  std::string dir = (s.audioDir().empty() ? fs::temp_directory_path().string() : fs::path(s.audioDir()).parent_path().string()) + "/takes";
  std::error_code ec;
  fs::create_directories(dir, ec);
  fRec = RecStarting;
  e.recordInput = recInput.empty() ? fFrame.prefs.text("audio.input") : recInput;
  recChanged();
  e.recordStart("[" + tracks + "]", dir, [this, go](bool ok, std::string res) {
    if (!ok) {
      resetOptions();
      const std::string why = recordProblem(res);
      if (!fRecNotes.empty() && fArr->song() == fRecSong) {  // the notes still record
        fRecAudio.clear();
        go();
        fWin.notify("Only notes are recorded. The input did not start: " + why, 3);
        return;
      }
      fRec = RecOff;
      if (std::exchange(fPiece, false)) fArr->restLoop(false);
      recChanged();
      fWin.notify("Recording did not start. " + why, 3);
      if (auto f = std::move(onRecorded)) { onRecorded = nullptr; f(-1); }
      return;
    }
    go();
  });
}

void FileServices::placeTakes(const Json& takes, int& n, int& first, std::string& err) {
  song::Song* s = fArr->song();
  int made = -1;  // the new track of this recording
  for (const Json& t : takes.a) {
    const std::string id = t.get("id");
    const int track = id == "new" ? made : s->trackIndex(id);
    Pcm p;
    if (!readAudio(t.get("path"), p, err)) continue;
    double beat = t.getNum("beat");
    const size_t pre = std::min((size_t)std::max(0.0, t.getNum("pre")), p.frames() ? (size_t)p.frames() - 1 : 0);  // frames from before Record
    const double end = s->tempo.beatOf(s->tempo.secOf(beat) + (p.frames() - pre) / p.sr);
    if (fPunch && (beat >= fLoopB || end <= fLoopA)) continue;  // stopped before the punch
    if (fFixDone && p.sr > 0) {  // it ran on for the input's delay: exactly the fixed length stays
      const size_t n = (size_t)std::max(0.0, std::round(fixedSeconds(beat) * p.sr)) + pre;
      if (n && n < p.L.size()) p.L.resize(n);
      if (n && n < p.R.size()) p.R.resize(n);
    }
    if (recTrim && !p.L.empty()) {  // task NGP8: silence off both ends
      size_t a = 0, b = p.L.size();
      auto loud = [&](size_t i) { return std::fabs(p.L[i]) > 1e-4f || (!p.R.empty() && std::fabs(p.R[i]) > 1e-4f); };
      while (a < b && !loud(a)) ++a;
      while (b > a && !loud(b - 1)) --b;
      if (b <= a) continue;  // nothing but silence
      p.L = std::vector<float>(p.L.begin() + (long)a, p.L.begin() + (long)b);
      if (!p.R.empty()) p.R = std::vector<float>(p.R.begin() + (long)a, p.R.begin() + (long)b);
      beat = s->tempo.beatOf(s->tempo.secOf(beat) + a / p.sr);
    }
    for (size_t i = 0; !fSound && i < p.L.size(); ++i) fSound = p.L[i] != 0 || (!p.R.empty() && p.R[i] != 0);
    const std::string buf = s->addRecording(p.L, p.R, p.sr, err);
    if (buf.empty()) continue;
    ++n;
    int at = -1;
    fNotes.joinUndo(*s);
    const std::string clip = s->addAudioClip(track, buf, beat, recTakeName.empty() ? "Take " + std::to_string(n) : recTakeName, &at);
    fNotes.wrote(*s);
    if (id == "new" && made < 0) made = at;
    if (pre && !clip.empty()) {  // the clip begins where Record was pressed; what is before waits left of its edge
      fNotes.joinUndo(*s);
      hideEarly(clip, pre / p.sr);
      fNotes.wrote(*s);
      if (pre / p.sr > fEarly) { fEarly = pre / p.sr; fEarlyClip = clip; }
    }
    if (fPunch && !clip.empty()) {  // the file keeps all of it: drag the clip's edge to hear what lies outside
      fNotes.joinUndo(*s);
      const double a = std::max(beat, fLoopA), b = fLoopOn ? end : std::min(end, fLoopB);
      s->setClipEdges(clip, a, b - a, false);
      fNotes.wrote(*s);
    }
    // loop passes, and what lay there before, become takes
    const int on = track >= 0 ? track : at;
    if (on >= 0 && !clip.empty()) {
      fNotes.joinUndo(*s);
      fTakes = std::max(fTakes, takes::recorded(*s, on, clip, fLoopOn, fLoopA, fLoopB, "Record takes"));
      fNotes.wrote(*s);
    }
    if (first < 0) first = track >= 0 ? track : at;
  }
}

void FileServices::endRecord(int takes, int first, const std::string& err) {
  fRec = RecOff;
  if (std::exchange(fPiece, false)) fArr->restLoop(false);
  recChanged();
  if (!fWasPlaying && fArr->playing()) { if (fDiscard) fArr->stop(); else fArr->pressStop(); }
  song::Song* s = fArr->song();
  const int notes = s == fRecSong ? fNotes.written() : 0;
  if (s && s == fRecSong) fNotes.finish(*s, takes && notes ? "Record" : takes ? (takes == 1 ? "Record a take" : "Record takes") : "Record notes");
  const bool away = fDiscard && (takes || notes);
  fDiscard = false;
  if (away) { fArr->undo(); first = -1; }  // the whole recording is one undo step: Redo brings it back
  else if (takes || notes) fArr->edited(true);
  else fArr->timeline()->invalidate();
  int et, ec;
  if (!away && fEarly >= 0.5 && s && s->findClip(fEarlyClip, et, ec)) fArr->select({fEarlyClip}, false);  // its early sound shows
  else fEarly = 0;
  resetOptions();
  if (auto f = std::move(onRecorded)) { onRecorded = nullptr; f(first); }
  if (away) { fWin.notify("The recording was thrown away. Redo brings it back", 0); return; }
  const int made = std::max(fTakes, fNotes.takes());
  const std::string what = (takes ? count(takes, "take") : "") + (takes && notes ? " and " : "") + (notes ? count(notes, "note") : "");
  if (!err.empty() && !takes) fWin.notify((notes ? "Recorded " + what + ". " : "") + "Recording stopped. " + err, 3);
  else if (takes && !fSound) fWin.notify("Recorded " + what + ", but the input was silent. Check it in Settings > Audio, and the microphone's own switch.", 2);
  else if (made > 1) fWin.notify("Recorded. The track has " + std::to_string(made) + " takes: drag across a take lane to use that part, click a lane to use all of it", 1);
  else fWin.notify(what.empty() ? "Nothing was recorded" : "Recorded " + what + (fEarly > 0 ? ". The " + std::to_string((int)std::lround(std::max(1.0, fEarly))) + " s before you pressed Record are there too: pull the clip's left edge" : ""), what.empty() ? 2 : 1);
}

// ------------------------------------------------------------------------------------------------ while it runs

void FileServices::writePass(bool) {
  song::Song* s = fArr->song();
  const std::vector<std::string> ids = fNotes.write(*s);
  if (ids.empty()) return;
  fArr->edited(false);
  // the loop's next pass plays them: only these tracks' clips are swapped, nothing reloads
  for (const std::string& id : ids) {
    const std::string node = s->trackClipsJson(id);
    if (!node.empty()) fArr->engine().launch(id, node, fArr->beatNow());
  }
}

// A track that records sound shows the input's level (the loudest channel since the last look), one that records notes its
// own meter. In steps of a twentieth, so a header is drawn again only when it shows something else.
void FileServices::recSigns() {
  const song::Song& s = *fArr->song();
  std::map<std::string, float> now;
  const auto& m = fArr->meters();
  for (const std::string& id : fRecNotes) {
    const int i = s.trackIndex(id);
    if (i >= 0) now[id] = i < (int)m.size() ? signLevel(std::max(m[(size_t)i].l, m[(size_t)i].r)) : 0;
  }
  for (const std::string& id : fRecAudio) if (s.trackIndex(id) >= 0) now[id] = fInLevel;
  fArr->recLevels(std::move(now));
  if (testInput >= 0) { fInLevel = signLevel(testInput); return; }
  if (fRecAudio.empty() || fLevelAsked) return;
  fLevelAsked = true;
  fArr->engine().send("{\"cmd\":\"status\"}", [this](const std::string& answer) {
    fLevelAsked = false;
    bool ok = false;
    const Json j = Json::parse(answer, &ok);
    if (ok && j.find("inPeak")) fInLevel = std::max(signLevel(song::inputPeak(song::InReader::Record, j.getNum("inPeak"))), fInLevel - 0.1f);  // it falls calmly
  });
}

bool FileServices::inputWanted() const {
  return !fMonSent.empty() || (!fEarlySent.empty() && fEarlyWhy.empty()) || midiwin::hub().sound.source() == midiwin::SoundBuffer::Input;
}

void FileServices::heard(float v) {
  fHeard = v;
  if (ui::RecordButton* b = fArr->recordLit()) b->heardAt(v);
}

void FileServices::hear() {
  if (!fArr) return;
  if (recording() || !inputWanted() || (front && !front())) { fHearDue = 0; return heard(-1); }
  if (fHearDue > 0) return;
  fHearDue = wallClock() + 0.1;
  fHost.callLater(0.1);
}

void FileServices::hearLater() {
  if (!(fHearDue > 0) || wallClock() < fHearDue - 0.02) return;  // another one's time
  fHearDue = 0;
  hear();
  if (!(fHearDue > 0)) return;
  if (testInput >= 0) return heard(signLevel(testInput));
  if (fLevelAsked) return;
  fLevelAsked = true;
  fArr->engine().send("{\"cmd\":\"status\"}", [this](const std::string& answer) {
    fLevelAsked = false;
    if (!(fHearDue > 0)) return;
    bool ok = false;
    const Json j = Json::parse(answer, &ok);
    const Json* on = ok ? j.find("inputOn") : nullptr;
    if (!on || !on->boolean()) return heard(-1);  // wanted, but it did not open
    heard(std::max(signLevel(song::inputPeak(song::InReader::Record, j.getNum("inPeak"))), fHeard - 0.1f));  // it falls calmly
  });
}

void FileServices::recTick() {
  fLive->tick();
  if (fRec != RecOn) return;
  song::Song* s = fArr->song();
  if (s != fRecSong) {  // another song was opened: the notes have no place any more
    fNotes.begin(0, false, 0, 0);
    toggleRecord();
    return;
  }
  const bool pl = fArr->playing();
  fHeardPlay |= pl;
  if (fHeardPlay && !pl) { toggleRecord(); return; }  // Stop ends the recording too
  fWin.wakeAt(fTick.get(), fWin.now() + 0.05);
  recSigns();
  int pass = 0;
  const double b = fArr->engine().heardBeat(0, &pass);
  if (!std::isfinite(b)) return;
  if (fPunch && !fLoopOn && s->tempo.span(fLoopB, b) > 0.35) {  // past the punch out (and the input's delay): done, the song plays on
    fWasPlaying = !fPiece || fWasPlaying;
    toggleRecord();
    return;
  }
  if (fFixLen > 0) {  // the fixed length is over (and the input's delay): the song plays on
    const double over = fixedAt(b, pass) - fFixLen;
    if (over >= 0 && (fRecAudio.empty() || s->tempo.span(b - over, b) > 0.35)) {
      fWasPlaying = fFixDone = true;
      toggleRecord();
      return;
    }
  }
  ui::ArrTimeline* tl = fArr->timeline();
  if (pass != fPass) {
    fPass = pass;
    writePass(false);
    fDrawnTo = s->loopA;
    tl->invalidate();
  } else if (s->loopOn && !fPiece && fNotes.pending() && b < s->loopB && s->tempo.span(b, s->loopB) < 0.35) {
    writePass(false);  // in time for the next pass
  }
  // the picture: the slice the playhead went over
  const auto& v = fArr->view();
  const float x0 = float((std::min(fDrawnTo, b) - v.x0) * v.ppb) - 2, x1 = float((b - v.x0) * v.ppb) + 2;
  fDrawnTo = b;
  if (x1 < 0 || x0 > tl->bounds().width()) return;
  auto row = [&](const std::string& id) {
    const int ti = s->trackIndex(id);
    if (ti >= 0 && !s->tracks[(size_t)ti].hidden) tl->invalidate(SkRect::MakeLTRB(x0, fArr->rowTop(ti) - v.y0, x1, fArr->rowTop(ti) - v.y0 + fArr->rowHeight(ti)));
  };
  for (auto& id : fRecAudio) row(id);
  for (auto& id : fRecNotes) row(id);
}

void FileServices::drawTake(SkCanvas* c, const SkRect& area) {
  if (punching() && !fPiece) {  // the punch range: a red line on each side
    SkPaint edge;
    edge.setColor(SkColorSetARGB(200, 255, 90, 90));
    for (double b : {fArr->song()->loopA, fArr->song()->loopB}) {
      const float x = std::floor(float((b - fArr->view().x0) * fArr->view().ppb));
      c->drawRect(SkRect::MakeXYWH(x, area.top(), 1, area.height()), edge);
    }
  }
  fLive->draw(c, area);
  if (fRec != RecOn || fArr->song() != fRecSong) return;
  const song::Song& s = *fRecSong;
  const auto& v = fArr->view();
  double from = fPass > 0 && s.loopOn ? s.loopA : fNotes.from(), to = fDrawnTo;
  if (fPunch) { from = std::max(from, fLoopA); to = std::min(to, fLoopB); }
  if (to <= from) return;
  auto X = [&](double b) { return float((b - v.x0) * v.ppb); };
  SkPaint body, head, ink;
  body.setColor(SkColorSetARGB(60, 216, 64, 74));
  head.setColor(SkColorSetARGB(190, 216, 64, 74));
  ink.setColor(SkColorSetARGB(235, 255, 214, 214));
  auto row = [&](const std::string& id, bool notes) {
    const int ti = s.trackIndex(id);
    if (ti < 0 || s.tracks[(size_t)ti].hidden) return;
    const float y = fArr->rowTop(ti) - v.y0 + 2, h = fArr->rowHeight(ti) - 4;
    if (y > area.bottom() || y + h < 0) return;
    c->drawRect(SkRect::MakeLTRB(X(from), y, X(to), y + h), body);
    c->drawRect(SkRect::MakeLTRB(X(from), y, X(to), y + 3), head);
    if (!notes) return;
    // fixed heights by pitch (seven octaves), so notes drawn before never move
    for (const RecNote& n : fNotes.notes()) {
      if (n.track != id || (fNotes.lanes && n.pass != fPass)) continue;
      const float k = float(std::clamp(n.p, 24, 107) - 24) / 83.f, ny = y + 5 + (1 - k) * (h - 10);
      c->drawRect(SkRect::MakeLTRB(X(n.s), ny, std::max(X(n.open ? to : n.e), X(n.s) + 2), ny + 2.5f), ink);
    }
  };
  for (auto& id : fRecAudio) row(id, false);
  for (auto& id : fRecNotes) row(id, true);
}

}  // namespace fn::files
