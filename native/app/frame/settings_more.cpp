// Fortuan Native (task NGP, worker "settings"): the rest of the page's Settings rows (docs/native-ui/parity.md, the
// "Settings ›" lines), added to the schema of settings_schema.cpp as data. Same tab, label, options and default as the
// page (its settings table in index.html: id, l, d). Rows whose native code exists on main are wired in windows_more.cpp
// (installMore); the others store their value in Prefs until their stage reads it (list in docs/native-ui/app-frame.md).
// Left out on purpose: rows that only make sense in the browser ("Pick a folder first when the browser allows it"),
// and scan noise ("saves", the slider "C").
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

#include "frame/settings.h"

namespace fn::frame {
namespace {
using R = SettingRow;

R T(std::string id, std::string label, bool def, std::string hint = "", std::string kw = "") {
  R r; r.kind = R::Toggle; r.id = std::move(id); r.label = std::move(label); r.hint = std::move(hint); r.def = def; r.keywords = std::move(kw);
  return r;
}
R C(std::string id, std::string label, std::string def, std::vector<std::string> opts, std::string hint = "", std::string kw = "") {
  R r; r.kind = R::Choice; r.id = std::move(id); r.label = std::move(label); r.hint = std::move(hint); r.def = def; r.options = std::move(opts);
  r.keywords = std::move(kw);
  return r;
}
R S(std::string id, std::string label, double def, double lo, double hi, double step, std::string unit, std::string hint = "") {
  R r; r.kind = R::Slider; r.id = std::move(id); r.label = std::move(label); r.hint = std::move(hint); r.def = def; r.lo = lo; r.hi = hi; r.step = step; r.unit = std::move(unit);
  return r;
}
R N(std::string id, std::string label, double def, double lo, double hi, double step, std::string unit, std::string hint = "") {
  R r = S(std::move(id), std::move(label), def, lo, hi, step, std::move(unit), std::move(hint)); r.kind = R::Number;
  return r;
}
R X(std::string id, std::string label, std::string def, std::string hint = "") {
  R r; r.kind = R::Text; r.id = std::move(id); r.label = std::move(label); r.hint = std::move(hint); r.def = def;
  return r;
}
R H(std::string label) { R r; r.kind = R::Header; r.label = std::move(label); return r; }

SettingTab* tab(std::vector<SettingTab>& t, const std::string& id) {
  for (auto& x : t) if (x.id == id) return &x;
  return nullptr;
}
R* row(std::vector<SettingTab>& t, const std::string& id) {
  for (auto& x : t) for (auto& r : x.rows) if (r.id == id) return &r;
  return nullptr;
}
void drop(std::vector<SettingTab>& t, const std::string& id) {
  for (auto& x : t) x.rows.erase(std::remove_if(x.rows.begin(), x.rows.end(), [&](const R& r) { return r.id == id; }), x.rows.end());
}
void append(std::vector<SettingTab>& t, const std::string& tabId, std::vector<R> rows) {
  SettingTab* x = tab(t, tabId);
  if (!x) return;
  // before the tab's first Action row (actions stay at the bottom)
  auto at = std::find_if(x->rows.begin(), x->rows.end(), [](const R& r) { return r.kind == R::Action; });
  x->rows.insert(at, rows.begin(), rows.end());
}
// after a given row of the tab (or at the end)
void insertAfter(std::vector<SettingTab>& t, const std::string& afterId, std::vector<R> rows) {
  for (auto& x : t)
    for (size_t i = 0; i < x.rows.size(); ++i)
      if (x.rows[i].id == afterId) { x.rows.insert(x.rows.begin() + i + 1, rows.begin(), rows.end()); return; }
}

const char* kDrawings[] = {
    "Dipole field, aurora", "Dipole field, energy", "Dipole field, density", "Dipole field, radiation belt",
    "Moons in resonance", "Wave interference", "Lissajous figure", "TRAPPIST-1", "Lorenz attractor", "Phase flow",
    "Poincaré section", "Mandelbrot zoom", "Winding a wave", "Harmonic stack", "Gibbs effect", "Time and frequency",
    "Drum head", "Drum head, first version", "Plucked string", "Plucked string, first version", "Mach cone",
    "Hydrogen atom", "Hydrogen atom, first version", "Gravitational wave", "Light wave", "Rose curves",
    "Fortuan G1: circles and spokes", "Fortuan G2: lowered circles and spokes", "Fortuan G3: fading circles",
    "Fortuan G4: octave circles", "Fortuan G5: lowered circles", "Fortuan G6: moon markers",
    "Fortuan splash W1: moons bend the circles", "Fortuan splash W2: a wave on the circles"};

std::string slug(const std::string& s) {
  std::string o;
  bool dash = false;
  for (unsigned char c : s) {
    if (std::isalnum(c)) { o += (char)std::tolower(c); dash = false; }
    else if (c >= 0x80) continue;  // é
    else if (!dash && !o.empty()) { o += '-'; dash = true; }
  }
  while (!o.empty() && o.back() == '-') o.pop_back();
  return o;
}

const std::vector<std::string> kModKeys = {"ctrl|Ctrl", "alt|Alt", "shift|Shift", "ctrl+shift|Ctrl + Shift", "alt+shift|Alt + Shift", "none|None"};

}  // namespace

void addMoreSettings(std::vector<SettingTab>& t) {
  // ---- General › Start screen drawings (the page's wsDraw: which drawings the start screen may pick from)
  {
    std::vector<R> rows = {H("Start screen drawings")};
    for (const char* d : kDrawings) rows.push_back(T("general.draw." + slug(d), d, true, "", "start screen drawing picture art"));
    append(t, "general", rows);
  }
  // ---- Look › Theme
  append(t, "look", {
    H("Theme"),
    T("look.followSystem", "Follow system appearance", true, "For themes with a light and a dark half: switch with the computer's light or dark setting", "dark light mode"),
    T("look.iconFollows", "Icon follows theme", true, "The app icon takes the theme's colours", "dock icon"),
    T("look.recolourTracks", "Also recolour the tracks in this project", false, "When you pick the look of another DAW", "daw style colours"),
  });
  // ---- Audio › Devices (the page's choices and default for unplugging; arming moved here from Record and MIDI)
  if (R* r = row(t, "audio.unplug")) {
    r->def = std::string("ask");
    r->options = {"ask|Stop and ask (recommended)", "keep|Keep playing on the default output", "wait|Stop and wait for it"};
  }
  if (R* r = row(t, "audio.checkDevice")) r->hint = "Warns about Bluetooth, eqMac and call mode";
  if (R* r = row(t, "audio.monoCheck")) r->keywords = "sum left and right";
  drop(t, "midi.armSwitch");
  insertAfter(t, "audio.checkDevice", {
    C("audio.armSwitch", "Switch to Recording when I arm", "audio",
      {"audio|an audio track (recommended)", "any|any track, also instruments", "never|never: I switch myself"}, "", "record arm"),
  });
  // ---- Record and MIDI › Recording: count-in and metronome, capture (replaces the first draft's Count-in number and
  // "Metronome while recording")
  drop(t, "midi.preroll");
  drop(t, "midi.metronomeRec");
  append(t, "midi", {
    H("Count-in and metronome"),
    T("midi.metronome", "Metronome on", false, "The click plays with the song", "click tick"),
    T("midi.countIn", "Count-in before playing and recording", false, "", "pre-roll preroll"),
    C("midi.countBars", "Count-in length", "1", {"1|1 bar", "2|2 bars", "3|3 bars", "4|4 bars"}, "", "pre-roll"),
    T("midi.clickPlay", "Click while the song plays", true, "", "metronome"),
    T("midi.clickRec", "Click while recording", true, "", "metronome"),
    T("midi.clickCount", "Click during the count-in", true, "", "metronome"),
  });
  // Capture rows come from the Capture window (midiwin/, settings_schema.cpp); here they get the page's labels
  if (R* r = row(t, "midi.capPlace")) r->label = "Place it";
  if (R* r = row(t, "midi.capGap")) { r->label = "A phrase ends after a silence of"; r->hint = "Capture"; }
  if (R* r = row(t, "midi.capLookBack")) { r->label = "Look back at most"; r->hint = "Capture"; }
  if (R* r = row(t, "midi.capLength")) { r->label = "Sound buffer keeps"; r->hint = "Capture"; }
  // ---- Mixer (the page's MXSD defaults); the first draft's 3-step strip width becomes the page's slider
  drop(t, "mixer.stripWidth");
  if (R* r = row(t, "mixer.pinMaster")) { r->label = "Keep the master in view"; r->keywords = "pin master"; }
  append(t, "mixer", {
    H("Channels"),
    T("mixer.channelNumber", "Channel number", true, "The number in front of each channel name"),
    S("mixer.stripPx", "Strip width", 96, 64, 170, 2, " px", "How wide each channel is"),
    S("mixer.masterPx", "Master strip width", 136, 110, 240, 2, " px"),
    N("mixer.faderPx", "Fader height", 0, 0, 320, 4, " px", "0 = automatic: the faders use the room the window gives them"),
    C("mixer.panControl", "Pan control", "half", {"auto|Automatic", "slider|Slider", "half|Half dial", "full|Full dial"}),
    H("Each channel shows"),
    T("mixer.showFx", "Effect slots", true, "The list of the instrument and effects on each channel"),
    T("mixer.showSends", "Sends", true, "The send amounts to return channels"),
    T("mixer.showPicture", "Picture", true, "The waveform, spectrum, meters or stereo picture above the fader"),
    T("mixer.showPan", "Pan", true, "The pan control under the fader"),
    T("mixer.showButtons", "Mute, solo, record", true, "The buttons at the bottom of each channel"),
    T("mixer.showScale", "dB scale", true, "The numbers beside the fader"),
    T("mixer.showValue", "Volume number", true, "The fader setting in dB under the fader"),
    T("mixer.showPeak", "Highest peak", false, "The loudest peak each channel has reached"),
    T("mixer.groupBand", "Group colour band", false, "A second colour band on channels that belong to a group"),
    T("mixer.cables", "Cables", false, "Routing, sends and sidechains drawn as cables", "routing wires"),
    H("Master shows"),
    T("mixer.masterLoudness", "Loudness and peak", true, "Short-term loudness in LUFS and the highest sample peak", "lufs"),
    T("mixer.masterTruePeak", "True peak", true, "The highest true peak, which is what streaming services check", "dbtp"),
    T("mixer.masterTarget", "Loudness target", true, "How far the mix is from the loudness target you chose", "lufs"),
    T("mixer.masterCorrelation", "Stereo correlation", true, "+1 is mono, 0 is very wide, below 0 can vanish in mono", "phase"),
  });
  // ---- Arrange › Zoom and scroll (the page's ZSD); Snap gets the arrangement's own grid values
  if (R* r = row(t, "arrange.snap"))
    r->options = {"off|Off", "bar|1 bar", "1/2|1/2", "1/4|1/4", "1/8|1/8", "1/16|1/16", "1/32|1/32"};
  append(t, "arrange", {
    H("Zoom and scroll"),
    C("arrange.zoomKey", "Zoom", "ctrl", kModKeys, "Hold the key and scroll: time and track height together", "wheel modifier"),
    C("arrange.heightKey", "Track height", "alt", kModKeys, "Hold the key and scroll: all tracks taller or shorter", "wheel modifier"),
    C("arrange.widthKey", "Clip width", "shift", kModKeys, "Hold the key and scroll: only time is zoomed", "wheel modifier"),
    C("arrange.sideKey", "Sideways", "ctrl+shift", kModKeys, "Hold the key and scroll left and right", "wheel modifier"),
    S("arrange.zoomSpeed", "Zoom speed", 100, 25, 300, 5, " %", "How much one wheel step or swipe zooms"),
    T("arrange.zoomInvert", "Invert direction", false, "Scrolling up zooms out", "wheel"),
    T("arrange.pinch", "Trackpad pinch zooms", true, "Switch it off if you zoom by accident"),
  });
  // ---- Project › File
  append(t, "project", {
    H("File"),
    T("project.saveFileToo", "Also save the song file itself every 10 minutes", false, "Off: autosave keeps your changes in a recovery journal"),
    T("project.backupsInApp", "Keep the backups of earlier saves in the app's folder", false, "Off: in a “song backups” folder next to the song"),
    T("project.historyInFile", "Save the undo history and the Time Machine's versions in the song file", true, "Undo and Redo work again after you reopen it"),
    C("project.samples", "Samples from files", "smart",
      {"smart|Smart: link small library samples, keep the rest inside", "embed|Always inside the song file", "link|Linked (send it with Collect all)"}),
    T("project.picture", "Save a picture of the song into the file", true, "Title, BPM, key, length and tracks, for Finder, Explorer and the start screen", "thumbnail preview"),
    C("project.undoKeep", "Undo steps kept in the file", "40", {"20|20", "40|40", "80|80"}),
  });
  // ---- Export (the page's exOpt / ftExp defaults)
  if (R* r = row(t, "export.rate"))
    r->options = {"project|Same as the engine", "44100|44.1 kHz", "48000|48 kHz", "88200|88.2 kHz", "96000|96 kHz", "176400|176.4 kHz", "192000|192 kHz"};
  if (R* r = row(t, "export.bitDepth")) r->options = {"16|16-bit (CD)", "24|24-bit (studio)", "32|32-bit float (no rounding at all)"};
  if (R* r = row(t, "export.dither")) {
    r->kind = R::Choice; r->label = "Dither"; r->def = std::string("tpdf");
    r->options = {"tpdf|TPDF (recommended)", "shaped|TPDF + noise shaping", "off|Off"};
  }
  if (R* r = row(t, "export.normalize")) {
    r->kind = R::Choice; r->label = "Normalize"; r->def = std::string("off");
    r->options = {"off|Off (keep levels as mixed)", "-1|Peak to −1.0 dBFS", "-0.1|Peak to −0.1 dBFS"};
  }
  if (R* r = row(t, "export.truePeak")) r->label = "Safety limiter on the export (true peak: catches peaks above −1 dBTP)";
  insertAfter(t, "export.format", {
    C("export.preset", "Preset", "", {"|Preset: your own choices", "stream|Streaming: Spotify, YouTube (-14 LUFS)", "apple|Apple Music and podcasts (-16 LUFS)",
                                      "club|Club and festival master (-9 LUFS)", "cd|CD master (16-bit, 44.1 kHz)", "archive|Archive (32-bit float, nothing changed)"}),
    X("export.name", "File name", "Fortuan Pro mix"),
  });
  append(t, "export", {
    C("export.lufs", "Loudness target", "off", {"off|Off (keep levels as mixed)", "-16|-16 LUFS (Apple Music, podcasts)", "-14|-14 LUFS (Spotify, YouTube)",
                                                "-11|-11 LUFS (loud streaming master)", "-9|-9 LUFS (club, festival)", "-7|-7 LUFS (very loud)"}),
    C("export.tpCeiling", "True-peak ceiling", "-1", {"-1|-1.0 dBTP", "-1.5|-1.5 dBTP", "-2|-2.0 dBTP", "-0.5|-0.5 dBTP"}),
    C("export.range", "Range", "song", {"song|Whole song", "play|From the playhead to the end"}),
    C("export.tail", "Tail (reverb and delay ring-out)", "2", {"0|None", "1|1 s", "2|2 s", "4|4 s", "8|8 s"}),
    T("export.seedOn", "Fixed seed", true, "Same project + same seed = the same sound every export", "random dice"),
    N("export.seed", "🎲 Fixed seed", 421, 0, 999999, 1, "", "The seed number"),
    T("export.stemsByGroup", "Stems by group", false, "A group, its tracks and their share of the returns in one file"),
  });
  // ---- Performance (the page's Light mode switches; the Extra light parts default on, like UI.xlt<Piece>)
  if (R* r = row(t, "performance.frameLimit")) {
    r->def = std::string("auto");
    r->options = {"auto|Automatic (even frames, as fast as this computer manages)", "display|As fast as the screen (up to 240 fps)",
                  "120|120 fps", "60|60 fps (saves battery)", "30|30 fps"};
  }
  if (R* r = row(t, "performance.latency")) r->label = "CPU saving (Latency)";
  insertAfter(t, "performance.hud", {
    T("performance.liteAuto", "Automatic", true, "Light mode switches itself on when the computer struggles", "light mode auto"),
    T("performance.latencyOn", "Latency", false, "Latency mode: bigger buffers, the CPU saving below", "latency mode"),
  });
  append(t, "performance", {
    T("performance.normalResPictures", "Pictures at normal resolution", false, "Canvases draw 4 times fewer pixels on a Retina screen, at once"),
    T("performance.noteCache", "Note cache", true, "Keeps rendered notes ready"),
    T("performance.fxSleep", "Sleeping tracks", true, "Effects of silent tracks rest"),
    H("Extra light parts"),
    T("performance.xlt.lights", "No leftover lights", true, "The light layers that Lightest leaves standing"),
    T("performance.xlt.fps", "30 screen updates a second", true, "Even frames instead of uneven ones"),
    T("performance.xlt.extras", "No decorative extras", true, "The same extras Live mode leaves out"),
    T("performance.xlt.mixer", "Lighter Mixer", true, "Other strips 15 a second while playing; selected strip and master 30"),
    T("performance.xlt.scopes", "Fewer stereoscopes", true, "Selected track and master only, 15 a second"),
    T("performance.xlt.map", "Map strip 15 a second", true, "Spectrum, levels and the Map wave above the tracks"),
    T("performance.xlt.meters", "Track meters 15 a second", true, "The selected track keeps every frame"),
    T("performance.xlt.devices", "Device displays 15 a second", true, "While playing; full speed while you drag"),
    T("performance.xlt.viz", "Visualizer 10 a second", true),
  });
  // ---- Help: the new windows have rows too (so Settings search finds them)
  if (SettingTab* d = tab(t, "developer")) {
    R a; a.kind = R::Action; a.id = "help.shortcuts"; a.label = "Keyboard shortcuts"; a.hint = "Every key, from the command list"; a.keywords = "keys";
    R b; b.kind = R::Action; b.id = "help.whatsNew"; b.label = "What is new"; b.hint = "The update notes"; b.keywords = "update release notes changes";
    R c; c.kind = R::Action; c.id = "view.cpu"; c.label = "CPU and frame box"; c.hint = "Small live read-out of fps, UI ms and dropped frames"; c.keywords = "cpu load performance";
    d->rows.push_back(a); d->rows.push_back(b); d->rows.push_back(c);
  }
}

}  // namespace fn::frame
