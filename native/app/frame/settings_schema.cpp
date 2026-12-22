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
// button: what its button says (none = "Open…")
R A(std::string cmd, std::string label, std::string hint = "", std::string kw = "", std::string button = "") {
  R r; r.kind = R::Action; if (!button.empty()) r.options = {std::move(button)}; r.id = std::move(cmd); r.label = std::move(label); r.hint = std::move(hint); r.keywords = std::move(kw);
  return r;
}
R I(std::string id, std::string label, std::string kw = "") {
  R r; r.kind = R::Info; r.id = std::move(id); r.label = std::move(label); r.keywords = std::move(kw);
  return r;
}
R H(std::string label) { R r; r.kind = R::Header; r.label = std::move(label); return r; }
R Rs(R r) { r.restart = true; return r; }

std::vector<SettingTab> build() {
  std::vector<SettingTab> t;
  t.push_back({"general", "General", {
    T("general.splash", "Show the Fortuan splash screen at start", true),
    T("general.startScreen", "Show the start screen at start-up", false, "Recent projects, templates, open a file"),
    T("general.confirmClose", "Ask before closing a project with unsaved changes", true),
    T("general.tooltips", "Show tooltips with short explanations when hovering", true),
    T("general.restoreSession", "Reopen the last project and view at start", true, "Session restore", "session reopen last"),
    C("general.notifications", "Notifications", "all", {"all|All", "important|Only warnings and errors", "off|Off"}, "What the corner cards show"),
    H("Settings backup and restore"),
    A("settings.backupNow", "Back up every setting now", "The last 3 backups are kept on this computer. A reset makes one first", "backup back up save settings", "Back up"),
    A("settings.backups", "Settings backups…", "Restore one, see what differs from now, or save it as a file"),
    A("customise.save", "Save my customisations as one file…", "To keep, or for another computer. The sound cards are never in it", "export settings", "Save…"),
    A("customise.open", "Open a customisations file…", "You see what it changes before anything happens"),
  }});
  t.push_back({"look", "Look", {
    C("look.theme", "Theme", "orbit", {}, "Colours of the whole app"),
    S("look.zoom", "Interface size", 1.0, 0.5, 2.0, 0.05, " ×", "Cmd/Ctrl + = / - / 0"),
    T("look.reduceMotion", "Fewer animations", false, "Fades and slides become instant", "motion accessibility"),
  }});
  t.push_back({"audio", "Audio", {
    H("Sound card"),
    C("audio.output", "Output device", "", {"|System default"}, "", "sound card speakers headphones"),
    C("audio.input", "Input device", "", {"|System default"}, "For recording", "microphone"),
    C("audio.inputChannels", "Input channels", "1+2", {"1+2|Stereo: inputs 1 + 2", "1|Input 1 only", "2|Input 2 only"}, "For tracks without a choice of their own (right-click a track's record button). One input records a single microphone", "mono stereo left right"),
    T("audio.hearInput", "Hear yourself", false, "Armed audio tracks play their input, with Fortuan's delay. Leave it off when your interface has direct monitoring; with speakers near the microphone it can howl", "input monitoring microphone"),
    A("audio.testInput", "Test the input", "Shows for 8 seconds how loud it is. Nothing is recorded"),
    C("audio.sampleRate", "Sample rate", "auto", {"auto|Follow the device", "44100|44.1 kHz", "48000|48 kHz", "96000|96 kHz"}),
    C("audio.buffer", "Buffer", "auto", {"auto|Automatic", "64|64", "128|128", "256|256", "512|512", "1024|1024"}, "Samples; smaller = lower latency"),
    C("audio.outPair", "Output channels", "0", {"0|1 + 2"}, "Which two outputs of the sound card play", "pair headphones 3 4"),
    A("audio.refresh", "Look for devices again", "New sound cards show up by themselves; this asks the computer once more", "refresh find"),
    T("audio.checkDevice", "Check the output device", true, "Says so when the sound goes through Bluetooth, another program such as eqMac or BlackHole, or a headset in call mode, and offers a better output"),
    H("Listening and Recording"),
    C("audio.setup", "Setup in use", "listen", {"listen|Listening", "rec|Recording"}, "Each keeps its own output and input: choose them above while the setup is in use", "interface switch role"),
    C("audio.armSetup", "Switch to Recording when I arm", "audio", {"audio|An audio track (recommended)", "any|Any track, also instruments", "off|Never: I switch myself"}, "And back to Listening when no such track is armed any more", "automatic record enable"),
    I("audio.setupUses", "The other setup", "listening recording devices"),
    A("audio.setupAuto", "Fill the Recording setup by itself again", "It takes a connected audio interface, and plays through it too"),
    H("Safe volume"),
    T("audio.fadeIn", "Fade in over 1.5 s for a new or returning device", true, "Instead of at once"),
    S("audio.newDeviceLevel", "A new device starts at", 20, 0, 100, 5, " %", "Of Fortuan's own level, until you press Normal level; 100 % is off"),
    A("audio.normalLevel", "Normal level", "Brings a device that started quietly up to the full level"),
    C("audio.unplug", "When the listening device is unplugged", "ask", {"ask|Stop and ask (recommended)", "keep|Keep playing on the default output", "wait|Stop and wait for it"}),
    H("Running now"),
    I("audio.nowDevice", "Plays through", "output device"),
    I("audio.nowRate", "Rate and buffer", "sample rate khz samples"),
    I("audio.nowDelay", "Delay to your ears", "latency ms"),
    I("audio.nowDrops", "Dropouts", "clicks gaps overload"),
    A("audio.restartEngine", "Restart the audio engine", "When the sound stopped or crackles: the song stays open", "reset fix"),
    A("audio.panic", "Stop all sound", "Ends every note, tail and test tone at once", "panic hanging note silence"),
    H("Listening"),
    T("audio.swapLR", "Swap left and right channels", false),
    T("audio.monoCheck", "Mono check: hear the mix in mono", false),
    T("audio.limiter", "Safety limiter on the master", true, "Catches sudden loud peaks"),
    C("audio.ceiling", "The limiter holds peaks at", "-0.3", {"-0.3|−0.3 dBFS", "-1|−1 dBFS", "-3|−3 dBFS", "-6|−6 dBFS", "-10|−10 dBFS"}, "Lower protects ears and speakers more; exports are not changed", "safety ceiling volume loud"),
    S("audio.balance", "Balance", 0, -100, 100, 1, "", "Below 0 is left, above 0 is right; exports are not changed"),
    T("audio.dcBlock", "Remove DC offset", false, "Filters what is below hearing (4 Hz) before the sound card", "dc blocker rumble"),
    H("Test tone"),
    A("audio.tone", "Test tone", "Checks the speakers, their sides and the level. It ends when this window closes", "speaker check sine noise"),
    C("audio.toneKind", "Kind", "sine", {"sine|Sine", "sweep|Sweep 20 Hz to 20 kHz", "pink|Pink noise", "white|White noise", "lr|Left, right, left…"}, "", "test tone"),
    N("audio.toneHz", "Pitch", 447, 20, 20000, 1, " Hz", "For the sine and left, right"),
    S("audio.toneDb", "Level", -24, -60, 0, 1, " dB", "Test tone"),
    H("Recording delay"),
    A("audio.measure", "Measure the delay", "", "round trip latency loopback offset"),
    A("audio.useMeasured", "Use what was measured", "Sets the recording delay below", "offset latency"),
    N("audio.recOffset", "Recording delay", 0, -500, 500, 0.1, " ms", "Moves recorded audio earlier by this much; what the sound card itself reports is already made up for"),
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
  }});
  t.push_back({"project", "Project", {
    H("Autosave and backups"),
    T("project.autosave", "Save a copy by itself", true, "Never while the song plays. File > Open the last autosave brings it back", "autosave recover"),
    N("project.autosaveMin", "Every", 2, 1, 30, 1, " min"),
    N("project.backups", "Keep backups", 10, 0, 100, 1, "", "The files earlier saves wrote, in a “song backups” folder beside the song"),
    H("Files"),
    X("project.folder", "Projects folder", "", "Where Save As starts for a new song"),
    H("Time Machine"),
    T("project.timeMachine", "Time Machine snapshots", true, "A version at each save and every 10 minutes of work"),
    N("project.timeMachineKeep", "Keep snapshots", 50, 5, 500, 5, ""),
  }});
  t.push_back({"export", "Export", {
    C("export.preset", "Preset", "custom", {"custom|Your own choices", "streaming|Streaming: Spotify, YouTube (-14 LUFS)", "apple|Apple Music and podcasts (-16 LUFS)",
      "club|Club and festival (-9 LUFS)", "cd|CD master (16 bit, 44.1 kHz)", "archive|Archive (32-bit float, no processing)"}, "Sets the rows below"),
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
  }});
  t.push_back({"performance", "Performance", {
    H("Drawing"),
    C("performance.frameLimit", "Frame limit", "display", {"display|As fast as the screen", "120|120 a second", "60|60 a second (saves battery)", "30|30 a second"}),
    T("performance.hud", "Frame-rate read-out on screen", false, "Frame time, UI ms, GPU ms"),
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
    A("view.workshop", "Workshop: every setting by its id…", "Also the ones without a control here"),
    A("view.whatIsChanged", "What is changed", "Every customisation, each with its own way back"),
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
      if (hasValue(r)) p.define(r.id, r.def);
}

const SettingRow* findSetting(const std::string& id) {
  for (auto& t : settingsSchema())
    for (auto& r : t.rows) if (r.id == id) return &r;
  return nullptr;
}

}  // namespace fn::frame
