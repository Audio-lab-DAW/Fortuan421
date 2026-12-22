#include <cmath>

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
R A(std::string cmd, std::string label, std::string hint = "", std::string button = "") {
  R r; r.kind = R::Action; if (!button.empty()) r.options = {std::move(button)}; r.id = std::move(cmd); r.label = std::move(label); r.hint = std::move(hint);
  return r;
}
R H(std::string label) { R r; r.kind = R::Header; r.label = std::move(label); return r; }
R Rs(R r) { r.restart = true; return r; }

std::vector<SettingTab> build() {
  std::vector<SettingTab> t;
  t.push_back({"general", "General", {
    T("general.splash", "Show the Fortuan splash screen at start", true),
    T("general.startScreen", "Show the start screen at start-up", false, "Recent projects, templates, open a file"),
    T("general.tooltips", "Show tooltips with short explanations when hovering", true),
    T("general.restoreSession", "Reopen the last song at start", true, "As you left it, unsaved work too", "session reopen last"),
    C("general.notifications", "Notifications", "all", {"all|All", "important|Only warnings and errors", "off|Off"}, "What the corner cards show"),
  }});
  t.push_back({"look", "Look", {
    C("look.theme", "Theme", "orbit", {}, "Colours of the whole app"),
    S("look.zoom", "Interface size", 1.0, 0.5, 2.0, 0.05, " ×", "Cmd/Ctrl + = / - / 0"),
    T("look.reduceMotion", "Fewer animations", false, "Fades and slides become instant", "motion accessibility"),
    T("look.dragChange", "Change while dragging", true, "How far a dial, slider or fader moved from where it started, for levels also as a factor", "delta drag knob slider fader start gain factor measure"),
  }});
  t.push_back({"layout", "Layout", {
    C("layout.order", "Order, from top to bottom", "arr,fx,tr,map", {"arr,fx,tr,map|Classic", "map,arr,fx,tr|Map on top", "tr,map,arr,fx|Transport and Map on top",
      "tr,arr,fx,map|Transport on top", "arr,tr,map,fx|Devices last"}, "Or drag the blocks in the picture", "ableton cubase focus preset transport devices"),
    T("layout.headersRight", "Track headers on the right", false, "", "side left"),
    T("layout.map", "Map (overview of the whole song)", true),
  }});
  t.push_back({"audio", "Audio", {
    H("Sound card"),
    C("audio.output", "Output device", "", {"|System default"}, "", "sound card speakers headphones"),
    C("audio.input", "Input device", "", {"|System default"}, "For recording", "microphone"),
    C("audio.sampleRate", "Sample rate", "auto", {"auto|Follow the device", "44100|44.1 kHz", "48000|48 kHz", "96000|96 kHz"}),
    C("audio.buffer", "Buffer", "auto", {"auto|Automatic", "64|64", "128|128", "256|256", "512|512", "1024|1024"}, "Samples; smaller = lower latency"),
    H("Listening"),
    T("audio.swapLR", "Swap left and right channels", false),
    T("audio.monoCheck", "Mono check: hear the mix in mono", false),
    T("audio.limiter", "Safety limiter on the master", true, "Catches sudden loud peaks"),
    H("Plug-ins"),
    A("plugins.list", "VST3 plug-ins…", "What was found, what did not load, the song's plug-ins"),
    T("audio.araClips", "Play audio clips through ARA plug-ins (experimental)", false, "Melodyne and other ARA plug-ins first on an audio track play its clips", "melodyne ara"),
  }});
  t.push_back({"midi", "Record and MIDI", {
    H("Controllers"),
    T("midi.push1", "Use a Push 1 when it is connected", true, "", "ableton controller"),
    C("midi.padBrightness", "Push pads brightness", "high", {"low|Low", "medium|Medium", "high|High"},
      "Played pads and Chord Match shades keep their own brightness"),
    C("midi.pushHold", "Push hold time (Repeat, Scales, Quantize)", "180", {"100|100 ms", "140|140 ms", "180|180 ms", "250|250 ms", "350|350 ms"},
      "Shorter than this is a tap; longer shows the button's settings"),
    H("Controller windows"),
    A("ctl.mappings", "Controllers and MIDI mappings…", "Turn devices on or off, see what MIDI learn bound"),
    A("view.push", "Push window…", "What the Push 1 shows, and click its pads and buttons"),
    H("Capture"),
    C("midi.capQuantize", "Quantize the capture", "off", {"off|Off: keep my timing", "1/16|1/16 notes", "1/8|1/8 notes", "1/4|1/4 notes"}, "Capture: moves the captured notes onto the grid"),
    C("midi.capPlace", "Place a capture", "played", {"played|Where I played it", "playhead|At the playhead"}),
    N("midi.capGap", "Capture: a phrase ends after a silence of", 10, 2, 60, 1, " s"),
    N("midi.capLookBack", "Capture: look back at most", 5, 1, 30, 1, " min"),
    N("midi.capLength", "Capture window keeps", 60, 30, 300, 30, " s"),
  }});
  t.push_back({"mixer", "Mixer", {
    H("Meters and sends"),
    T("mixer.levelWells", "Level meters view", false),
    C("mixer.meterBallistics", "Meter fall-back", "fast", {"fast|At once", "normal|Normal", "slow|Slow"}),
    T("mixer.peakHold", "Hold peaks", true),
    C("mixer.sendMode", "New sends are", "post", {"pre|Pre-fader", "post|Post-fader"}),
  }});
  t.push_back({"arrange", "Arrange", {
    C("arrange.snap", "Snap", "1/16", {"off|Off", "bar|Bar", "1/4|1/4", "1/8|1/8", "1/16|1/16", "auto|Follow zoom"}, "Same as the top bar's Snap"),
    T("arrange.follow", "Follow the playhead", true),
    C("arrange.followMode", "How it follows", "page", {"center|Keep centred", "stay|Stay in place", "lead|Look ahead", "page|Page by page", "edge|Push at the edge"}, "Also on a right-click on the playhead"),
    T("arrange.followResume", "Follow again 3 s after you scroll", true),
    C("arrange.phStyle", "Playhead look", "logic", {"logic|Logic (marker in the ruler)", "hair|Hairline", "glow|Glow"}),
    C("arrange.phColor", "Playhead colour", "white", {"white|White", "green|Green", "blue|Blue", "yellow|Yellow", "red|Red"}),
    C("arrange.phWidth", "Playhead thickness", "1", {"1|Hairline", "2|2 points", "3|3 points", "4|4 points"}),
    C("arrange.clock", "Time clock shows", "hms", {"hms|Hours, minutes, seconds.milliseconds", "ms|Minutes and seconds.milliseconds", "tc|Timecode, 30 frames a second"}, "Right-click the clock changes it too", "timecode smpte"),
  }});
  t.push_back({"project", "Project", {
    H("Current project"),
    A("project.save", "Save", "", "Save"),
    A("project.saveAs", "Save as…", "Choose a folder and a name for the song", "Save as…"),
    A("project.open", "Open…", "Another .421 song, in its own tab"),
    A("project.saveTemplate", "Save as template…", "Keep this setup to start new projects from", "Save…"),
    A("project.saveCopy", "Save a copy…", "A separate .421; you keep working on this song", "Save…"),
    A("project.openBackup", "Open a backup…", "An earlier save of this song, opened as a new tab"),
    A("project.songInfo", "Song info…", "Title, artist, key, tags, notes and a cover picture, saved in the song"),
    A("project.checkFile", "Check file…", "Reads every part of the song file and checks it", "Check"),
    A("project.collectSamples", "Collect all samples", "Everything inside the song file, so it can be sent", "Collect"),
    A("project.missingSamples", "Find missing samples…", "Samples that were moved or are on another computer", "Find"),
    H("Autosave and backups"),
    T("project.autosave", "Save a copy by itself", true, "Never while the song plays. Closing or changing songs keeps unsaved work in any case", "autosave recover"),
    N("project.autosaveMin", "Every", 2, 1, 30, 1, " min"),
    N("project.backups", "Keep backups", 10, 0, 100, 1, "", "The files earlier saves wrote, in a “song backups” folder beside the song"),
    T("project.saveFile", "Also save the song file itself every 10 minutes", false, "Off: autosave keeps your changes aside, and the song file changes only when you save"),
    T("project.backupsInApp", "Keep the backups in the app's folder", false, "Off: in a “song backups” folder next to the song"),
    T("project.pictures", "Save a picture of the song into the file", true, "For Finder and Explorer: title, BPM, key, length, tracks and cover. Updates when you save"),
    T("project.pngNext", "Also save the picture next to the song as a .png file", false),
    H("Files"),
    X("project.folder", "Projects folder", "", "Where Save As starts for a new song"),
    H("Time Machine"),
    T("project.timeMachine", "Time Machine snapshots", true, "A version at each save and every 10 minutes of work"),
    N("project.timeMachineKeep", "Keep snapshots", 50, 5, 500, 5, ""),
  }});
  t.push_back({"export", "Export", {
    C("export.preset", "Preset", "custom", {"custom|Your own choices", "streaming|Streaming: Spotify, YouTube (-14 LUFS)", "apple|Apple Music and podcasts (-16 LUFS)",
      "club|Club and festival (-9 LUFS)", "cd|CD master (16 bit, 44.1 kHz)", "archive|Archive (32-bit float, no processing)"}, "Sets the rows below"),
    A("export.savePreset", "Save as a preset", "Keeps the export choices below under a name, on this computer", "Save"),
    A("export.deletePreset", "Delete the picked preset", "Your own only", "Delete"),
    H("File"),
    C("export.format", "File format", "wav", {"wav|WAV", "flac|FLAC (smaller, lossless)", "mp3|MP3"}),
    C("export.bitDepth", "Bit depth", "24", {"16|16 bit (CD)", "24|24 bit (studio)", "32|32-bit float (no rounding)"}, "WAV and FLAC; FLAC goes up to 24 bit"),
    C("export.mp3", "MP3 quality", "320", {"320|320 kbit/s", "256|256 kbit/s", "192|192 kbit/s", "128|128 kbit/s"}),
    C("export.rate", "Sample rate", "project", {"project|Same as the engine (48 kHz)", "44100|44.1 kHz", "48000|48 kHz", "88200|88.2 kHz", "96000|96 kHz",
      "176400|176.4 kHz", "192000|192 kHz"}, "MP3: 44.1 or 48 kHz"),
    H("What to export"),
    C("export.range", "Range", "song", {"song|Whole song", "loop|The loop", "playhead|From the playhead to the end"}),
    C("export.tail", "Tail (reverb and delay ring-out)", "2", {"0|None", "1|1 s", "2|2 s", "4|4 s", "8|8 s"}),
    H("Loudness"),
    C("export.loudness", "Loudness target", "off", {"off|Off (keep levels as mixed)", "-16|-16 LUFS (Apple Music, podcasts)", "-14|-14 LUFS (Spotify, YouTube)",
      "-11|-11 LUFS (loud streaming)", "-9|-9 LUFS (club, festival)", "-7|-7 LUFS (very loud)"}),
    C("export.normalize", "Normalize", "off", {"off|Off (keep levels as mixed)", "-1|Peak to -1.0 dBFS", "-0.1|Peak to -0.1 dBFS"}, "Used when the loudness target is off"),
    T("export.truePeak", "Safety limiter on the export", true, "True peak: catches peaks above the ceiling"),
    C("export.ceiling", "True-peak ceiling", "-1", {"-1|-1.0 dBTP", "-1.5|-1.5 dBTP", "-2|-2.0 dBTP", "-0.5|-0.5 dBTP"}),
    C("export.dither", "Dither", "tpdf", {"tpdf|TPDF (recommended)", "shaped|TPDF + noise shaping", "off|Off"}, "When the bit depth goes down"),
    H("Extra files and name"),
    T("export.report", "Write a loudness report beside the file", true),
    T("export.stems", "Also export stems (one file per track)", false),
    T("export.stemsByGroup", "Stems by group: a group and its tracks in one file", false),
    X("export.fileName", "File name", "{song}", "{song} = the song's name, {date} = today"),
    A("file.export", "Export mix", "Shows the wave while it renders", "Export…"),
    A("file.exportStemsOnly", "Export stems (one file per track)", "Named after the tracks, in a folder", "Export…"),
  }});
  t.push_back({"performance", "Performance", {
    H("Drawing"),
    C("performance.frameLimit", "Frame limit", "display", {"display|As fast as the screen", "120|120 a second", "60|60 a second (saves battery)", "30|30 a second"}),
    T("performance.hud", "Frame-rate read-out on screen", false, "Drag it anywhere; double-click switches simple and full", "fps counter hud"),
    C("performance.hudStyle", "Read-out shows", "full", {"simple|Only the frame rate", "full|Everything: frame time, UI ms, GPU ms, graph"}, "", "fps counter simple"),
    T("performance.halfRes", "Half resolution on a Retina Mac", false, "4 times fewer pixels; from the next start"),
    S("performance.meterRate", "Meters and scopes", 30, 10, 60, 5, " a second"),
    T("performance.lightest", "Lightest look", false, "No lights, paper texture or animations; meters 15 a second", "extra light old computer"),
    T("performance.backgroundRest", "Rest when another app is in front", true, "Meters and pictures 8 a second; the sound is not touched"),
    H("Measure"),
    A("view.performance", "Performance report…", "CPU of both engines, heaviest tracks, dropouts, Copy report"),
    A("help.benchmark", "Run the benchmark…", "A scripted run with a per-step report"),
  }});
  t.push_back({"developer", "Developer", {
    A("view.commandsTab", "Workshop: commands, macros and my toolbar…"),
    A("view.whatIsChanged", "What is changed", "Every customisation, with reset"),
    A("help.safeMode", "Restart in safe mode"),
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
