#include <cmath>

#include "frame/settings.h"

namespace fn::frame {
namespace {
using R = SettingRow;

R T(std::string id, std::string label, bool def, std::string hint = "", std::string kw = "") {
  R r; r.kind = R::Toggle; r.id = std::move(id); r.label = std::move(label); r.hint = std::move(hint); r.def = def; r.keywords = std::move(kw);
  return r;
}
R C(std::string id, std::string label, std::string def, std::vector<std::string> opts, std::string hint = "") {
  R r; r.kind = R::Choice; r.id = std::move(id); r.label = std::move(label); r.hint = std::move(hint); r.def = def; r.options = std::move(opts);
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
R A(std::string cmd, std::string label, std::string hint = "") {
  R r; r.kind = R::Action; r.id = std::move(cmd); r.label = std::move(label); r.hint = std::move(hint);
  return r;
}
R H(std::string label) { R r; r.kind = R::Header; r.label = std::move(label); return r; }
R Rs(R r) { r.restart = true; return r; }

std::vector<SettingTab> build() {
  std::vector<SettingTab> t;
  t.push_back({"general", "General", {
    T("general.splash", "Show the Fortuan splash screen at start", true),
    T("general.startScreen", "Show the start screen at start-up", true, "Recent projects, templates, open a file"),
    T("general.confirmClose", "Ask before closing a project with unsaved changes", true),
    T("general.tooltips", "Show tooltips with short explanations when hovering", true),
    T("general.tourButton", "Show the guided tour button (?) in the top bar", true),
    T("general.restoreSession", "Reopen the last project and view at start", true, "Session restore", "session reopen last"),
    T("general.checkUpdates", "Look for new versions by itself", true, "Waits until you are not working"),
    C("general.notifications", "Notifications", "all", {"all|All", "important|Only warnings and errors", "off|Off"}, "What the corner cards show"),
    C("general.updateChannel", "Updates", "stable", {"stable|Tested builds only", "latest|Every build"}),
  }});
  t.push_back({"look", "Look", {
    C("look.theme", "Theme", "orbit", {}, "Colours of the whole app"),
    S("look.zoom", "Interface size", 1.0, 0.75, 1.5, 0.05, " ×", "Cmd/Ctrl + = / - / 0"),
    T("look.reduceMotion", "Fewer animations", false, "Fades and slides become instant", "motion accessibility"),
    T("look.largeText", "Larger text", false, "One step bigger labels", "accessibility"),
    T("look.highContrast", "Stronger outlines", false, "For VoiceOver and low vision users", "accessibility contrast"),
  }});
  t.push_back({"audio", "Audio", {
    X("audio.output", "Output device", "", "Empty = the system's default"),
    X("audio.input", "Input device", "", "Empty = the system's default"),
    C("audio.sampleRate", "Sample rate", "auto", {"auto|Follow the device", "44100|44.1 kHz", "48000|48 kHz", "96000|96 kHz"}),
    C("audio.buffer", "Buffer", "auto", {"auto|Automatic", "64|64", "128|128", "256|256", "512|512", "1024|1024"}, "Samples; smaller = lower latency"),
    T("audio.checkDevice", "Check the output device", true, "Warns about Bluetooth and loopback devices"),
    T("audio.swapLR", "Swap left and right channels", false),
    T("audio.monoCheck", "Mono check: hear the mix in mono", false),
    T("audio.limiter", "Safety limiter on the master", true, "Catches sudden loud peaks"),
    T("audio.fadeIn", "Fade in over 1.5 s for a new or returning device", true),
    S("audio.newDeviceLevel", "A new device starts at", 20, 0, 100, 5, " %"),
    C("audio.unplug", "When the listening device is unplugged", "pause", {"pause|Pause playback", "keep|Keep playing", "ask|Ask"}),
    H("Plug-ins"),
    A("plugins.list", "VST3 plug-ins…", "What was found, what did not load, the song's plug-ins"),
    T("audio.araClips", "Play audio clips through ARA plug-ins (experimental)", false, "Melodyne and other ARA plug-ins first on an audio track play its clips", "melodyne ara"),
  }});
  t.push_back({"midi", "Record and MIDI", {
    T("midi.armSwitch", "Switch to Recording when I arm", false),
    T("midi.push1", "Use a Push 1 when it is connected", true, "", "ableton controller"),
    T("midi.pushSleep", "Push sleeps after 5 minutes of quiet", true),
    C("midi.recQuantize", "Quantize while recording", "off", {"off|Off", "1/16|1/16", "1/8|1/8", "1/4|1/4"}),
    N("midi.preroll", "Count-in", 1, 0, 4, 1, " bars"),
    T("midi.metronomeRec", "Metronome while recording", true),
    T("midi.keyboardPiano", "Computer keys play notes", true, "The keyboard piano"),
    T("midi.thru", "Play through the armed track", true),
    C("midi.capQuantize", "Quantize the capture", "off", {"off|Off: keep my timing", "1/16|1/16 notes", "1/8|1/8 notes", "1/4|1/4 notes"}, "Capture: moves the captured notes onto the grid"),
    C("midi.capPlace", "Place a capture", "played", {"played|Where I played it", "playhead|At the playhead"}),
    N("midi.capGap", "Capture: a phrase ends after a silence of", 10, 2, 60, 1, " s"),
    N("midi.capLookBack", "Capture: look back at most", 5, 1, 30, 1, " min"),
    N("midi.capLength", "Capture window keeps", 60, 30, 300, 30, " s"),
  }});
  t.push_back({"mixer", "Mixer", {
    T("mixer.pinMaster", "Pin the Master strip", true),
    T("mixer.sendsOnOpen", "Show sends when the Mixer opens", false),
    C("mixer.stripWidth", "Strip width", "normal", {"narrow|Narrow", "normal|Normal", "wide|Wide"}),
    T("mixer.levelWells", "Level meters view", false),
    C("mixer.meterBallistics", "Meter fall-back", "normal", {"fast|Fast", "normal|Normal", "slow|Slow"}),
    T("mixer.peakHold", "Hold peaks", true),
    T("mixer.clipFlash", "Flash a strip red where it clipped", true),
    C("mixer.sendMode", "New sends are", "post", {"pre|Pre-fader", "post|Post-fader"}),
  }});
  t.push_back({"arrange", "Arrange", {
    C("arrange.snap", "Snap", "1/16", {"off|Off", "bar|Bar", "1/4|1/4", "1/8|1/8", "1/16|1/16", "auto|Follow zoom"}, "Same as the top bar's Snap"),
    T("arrange.follow", "Follow the playhead", true),
    T("arrange.playheadWave", "Playhead on the wave", true),
    C("arrange.waveStyle", "Waveform style", "body", {"body|Loudness body", "peaks|Peaks", "both|Both"}),
    T("arrange.gridAfterEnd", "Grid after the song end", true),
    T("arrange.autoOverview", "Show the overview when zoomed far out", true),
  }});
  t.push_back({"project", "Project", {
    T("project.autosave", "Save a copy by itself", true, "Quiet save while you work"),
    N("project.autosaveMin", "Every", 2, 1, 30, 1, " min"),
    N("project.backups", "Keep backups", 10, 0, 100, 1, ""),
    X("project.folder", "Projects folder", "", "Empty = Music/Fortuan"),
    T("project.timeMachine", "Time Machine snapshots", true, "A snapshot at each save and every 10 minutes"),
    N("project.timeMachineKeep", "Keep snapshots", 50, 5, 500, 5, ""),
  }});
  t.push_back({"export", "Export", {
    C("export.format", "File format", "wav", {"wav|WAV", "flac|FLAC", "mp3|MP3"}),
    C("export.bitDepth", "Bit depth", "24", {"16|16 bit", "24|24 bit", "32|32 bit float"}),
    C("export.rate", "Sample rate", "project", {"project|Project", "44100|44.1 kHz", "48000|48 kHz", "96000|96 kHz"}),
    T("export.dither", "Dither when lowering the bit depth", true),
    T("export.normalize", "Normalise to the peak", false),
    T("export.truePeak", "True-peak limiter", true),
    T("export.report", "Write a loudness report", true),
    T("export.stems", "Also export stems", false),
  }});
  t.push_back({"performance", "Performance", {
    C("performance.frameLimit", "Frame limit", "display", {"display|Display rate", "60|60 a second", "30|30 a second"}, "The playhead, drags and scrolling are never capped"),
    T("performance.hud", "Frame-rate read-out on screen", false, "Frame time, UI ms, GPU ms"),
    T("performance.halfRes", "Half resolution on a Retina Mac", false, "4 times fewer pixels; from the next start"),
    S("performance.meterRate", "Meters and scopes", 30, 10, 60, 5, " a second"),
    T("performance.lightest", "Lightest look", false, "No glass, shadows, lights or animations"),
    T("performance.extraLight", "Extra light", false),
    C("performance.latency", "CPU saving (Latency mode)", "balanced", {"less|Less", "balanced|Balanced", "more|More", "most|Most"}),
    T("performance.backgroundRest", "Rest when the window is behind others", true),
    A("view.performance", "Performance report…", "CPU of both engines, heaviest tracks, dropouts, Copy report"),
    A("help.benchmark", "Run the benchmark…", "A scripted run with a per-step report"),
  }});
  t.push_back({"developer", "Developer", {
    A("view.workshop", "Workshop: advanced settings by id"),
    A("view.whatIsChanged", "What is changed", "Every customisation, with reset"),
    A("help.safeMode", "Restart in safe mode"),
    T("developer.logging", "Write a log file", false),
    T("developer.crashNotes", "Keep crash notes", true),
    A("help.showFolder", "Show the settings folder"),
    A("help.resetAll", "Reset every setting…"),
  }});
  addMoreSettings(t);  // task NGP: the rest of the page's rows (settings_more.cpp)
  return t;
}

}  // namespace

const std::vector<SettingTab>& settingsSchema() {
  static const std::vector<SettingTab> s = build();
  return s;
}

void defineSettings(Prefs& p) {
  for (auto& t : settingsSchema())
    for (auto& r : t.rows)
      if (r.kind != R::Action && r.kind != R::Header) p.define(r.id, r.def);
}

const SettingRow* findSetting(const std::string& id) {
  for (auto& t : settingsSchema())
    for (auto& r : t.rows) if (r.id == id) return &r;
  return nullptr;
}

}  // namespace fn::frame
