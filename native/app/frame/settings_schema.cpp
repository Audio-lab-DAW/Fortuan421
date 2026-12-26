#include <algorithm>
#include <cmath>

#include "frame/settings.h"
#include "core/live_parts.h"
#include "core/ui/glass_windows.h"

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
R S(std::string id, std::string label, double def, double lo, double hi, double step, std::string unit, std::string hint = "", std::string kw = "") {
  R r; r.kind = R::Slider; r.id = std::move(id); r.label = std::move(label); r.hint = std::move(hint); r.def = def; r.lo = lo; r.hi = hi; r.step = step; r.unit = std::move(unit); r.keywords = std::move(kw);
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
R A(std::string cmd, std::string label, std::string hint = "", std::string button = "", std::string kw = "") {
  R r; r.kind = R::Action; if (!button.empty()) r.options = {std::move(button)}; r.id = std::move(cmd); r.label = std::move(label); r.hint = std::move(hint); r.keywords = std::move(kw);
  return r;
}
R I(std::string id, std::string label, std::string kw = "") {
  R r; r.kind = R::Info; r.id = std::move(id); r.label = std::move(label); r.keywords = std::move(kw);
  return r;
}
R H(std::string label) { R r; r.kind = R::Header; r.label = std::move(label); return r; }
R Rs(R r) { r.restart = true; return r; }

std::vector<std::string> hours() {
  std::vector<std::string> v;
  for (int h = 0; h < 24; ++h) v.push_back(std::to_string(h) + "|" + (h < 10 ? "0" : "") + std::to_string(h) + ":00");
  return v;
}

std::vector<SettingTab> build() {
  std::vector<SettingTab> t;
  t.push_back({"general", "General", {
    // the size of everything comes first (Ilja, 24 Dec 2026: "quite an important thing, it should be easy to find"). Live's
    // first tab begins with its zoom and Bitwig's User Interface page with its scaling
    H("Size and motion"),
    S("look.zoom", "Interface size", 1.0, 0.5, 2.0, 0.05, " ×", "Cmd/Ctrl + = / - / 0"),
    C("look.density", "Density", "dense", {"dense|Dense", "today|Medium", "roomy|Roomy"}, "How tall the tracks are. Tracks you made taller or lower yourself keep their height", "track height compact spacing"),
    T("look.reduceMotion", "Fewer animations", false, "Fades and slides become instant", "motion accessibility"),
    T("look.systemMotion", "Follow the computer's Reduce motion and Dim flashing lights", true, "Accessibility settings of the Mac, animation effects on Windows. Off: Fortuan always moves and flashes", "accessibility animation photosensitive"),
    H("When Fortuan starts"),
    T("general.splash", "Show the Fortuan splash screen at start", true),
    T("general.fullScreen", "Always start in full screen", false, "Off: Fortuan opens as you left it, with the same size and place", "fullscreen maximize window start-up"),
    T("general.startScreen", "Show the start screen at start-up", false, "Recent projects, templates, open a file"),
    T("general.restoreSession", "Reopen the last song at start", true, "As you left it, unsaved work too", "session reopen last"),
    H("Help on screen"),
    T("general.tooltips", "Show tooltips with short explanations when hovering", true),
    T("general.hints", "Show in the top bar what the thing under the mouse does", true),
    T("general.tourButton", "Help button in the top bar", true, "The question mark. F1 works without it too", "guided tour help"),
    H("Updates"),
    T("general.checkUpdates", "Look for new versions by itself", true, "Shows them; nothing is installed until you click", "update upgrade version"),
    A("help.checkUpdates", "Check for updates", "Download and install a new version of Fortuan"),
    H("Notifications"),
    C("general.notifications", "Notifications", "all", {"all|All", "important|Only warnings and errors", "off|Off"}, "What the corner cards show"),
    H("Your settings"),
    A("settings.backupNow", "Back up every setting now", "The last 3 backups are kept on this computer. A reset makes one first", "Back up", "backup back up save settings"),
    A("settings.backups", "Settings backups…", "Restore one, see what differs from now, or save it as a file"),
    A("customise.save", "Save my customisations as one file…", "To keep, or for another computer. The sound cards are never in it", "Save…", "export settings"),
    A("customise.open", "Open a customisations file…", "You see what it changes before anything happens"),
    A("view.whatIsChanged", "What is changed", "Every customisation, each with its own way back"),
    A("help.resetAll", "Reset every setting…"),
  }});
  t.push_back({"look", "Look", {
    C("look.theme", "Theme", ui::Theme::kDefault, {}, "Colours of the whole app"),
    T("look.follow", "Follow day and night", false, "One theme while the computer is light, another while it is dark", "automatic system appearance light dark mode"),
    C("look.dayTheme", "Theme for the day", "light", {}, "Used with “Follow day and night”, while the computer is light", "light mode"),
    C("look.nightTheme", "Theme for the night", ui::Theme::kDefault, {}, "Used with “Follow day and night”, while the computer is dark", "dark mode"),
    T("look.stageLive", "Stage in the Live view", false, "The Live view puts on Stage, black with quiet writing. Leaving it brings your theme back", "performance black gig"),
    T("look.safe", "Safe for colour blindness", false, "Mute, Solo, Record and the levels in colours that every kind of eyes can tell apart", "daltonism deuteranopia protanopia accessibility"),
    T("look.accentTrack", "Accent follows the track", false, "Values and lit buttons take the colour of the selected track", "highlight colour hue"),
    T("look.recolourTracks", "Also recolour the tracks in this project", false, "When you pick the colours of another DAW", "daw style colours"),
    A("theme.fromPicture", "Theme from a picture…", "Its lightness, its greys and its strongest colour become a theme. A picture dropped on the Theme page does the same", "Choose…", "image photo cover art colours"),
    H("Glass windows"),  // one switch a window: put in below, from glassGroups()
    H("Clips"),
    C("look.clipFill", "Clip colour", "head", {"head|Strong header", "full|Full colour"}, "A clip's name strip has the full colour of its track, or all of the clip", "clips strong header solid fill track"),
    S("look.clipAlpha", "Clip transparency", 60, 10, 100, 1, " %", "How strong a clip's own colour is. Lower is more see-through", "clips opacity"),
    H("Note editor"),
    C("look.noteContrast", "Note contrast", "soft", {"soft|Soft", "medium|Medium", "strong|Strong"}, "How far notes, names and lines stand out from the ground", "piano roll eyes calm brightness readable"),
    H("Arrangement grid"),
    S("look.gridBright", "Grid lines brightness", 30, 0, 100, 1, " %", "0 hides them", "arrangement lines"),
    T("look.gridTicks", "Thin lines between beats", true, "", "ticks sixteenths grid"),
    T("look.grid4", "Stronger lines every 4 bars", true, "", "bar lines grid"),
    C("arrange.gridAfter", "Grid after the song end", "fade", {"fade|Fade out", "hatch|Fine hatch", "dots|Dots", "bars|Dashed bar lines", "cross|Crosses", "none|Nothing"}, "How the empty space right of the song end is drawn", "outside empty"),
    H("Measuring"),
    T("look.caliper", "Measuring line while dragging", true, "While you drag a clip's edge, a thin line shows its length in bars and seconds and where it starts", "caliper length dimension"),
    T("look.lfoOrbit", "LFO orbit", true, "In the picture of an LFO: a small orbit, its real rate in Hz and, when it follows the song, its phase", "modulator phase degrees hz science"),
    T("look.loudSettle", "Plus-minus on the integrated loudness", true, "How far the number could still move. It turns green when it has settled within 0.1 LU", "loudness lufs settled accuracy"),
    T("look.sunrise", "Sunrise on long jobs", true, "While a song is exported, a sun rises over the horizon, with a tick every 10 percent", "progress render arc"),
    T("look.gridCross", "Grid coordinates on a key", true, "Hold the ` key: every crossing shows its bar and track number. The corner of the arrangement also shows how long a bar is, in seconds", "cross ruler scale bar"),
    T("look.waveScale", "Scale bars on waveforms", false, "On the selected or hovered audio clip: how long a short bar is, and how big 6 dB is", "microscope ms time"),
    T("look.dragChange", "Change while turning a dial", true, "How far it moved from where it started, as a small number inside its ring", "delta drag knob start measure"),
    H("Waveforms and drawings"),
    T("look.waveHover", "Quiet waves grow under the mouse", true, "A quiet recording is drawn taller while the pointer is on its clip. The sound stays as it is", "waveform zoom hover taller"),
    T("look.waveTone", "Low, mid and high in waveforms", true, "A wave is a deeper shade of the track's colour where the sound is low, and a lighter one where it is high", "spectrum frequency colour color bass treble tint"),
    T("look.sketches", "Sketch drawings", true, "The faint drawing on \xEF\xBC\x8B Add effect after the last device", "science drawings wave strip"),
    H("Preset picker"),
    C("picker.size", "Preset picker size", "full", {"full|Full", "compact|Compact"}, "Compact is smaller and shows fewer presets at once", "preset picker wheel small"),
    T("picker.bounce", "Steps glide", true, "The blue bar and the list glide to the next preset, short and quick. Off: they are there at once", "preset picker wheel animation spring"),
    H("Night"),
    T("comfort.night", "Night", false, "The whole picture darker and warmer. The colours stay in step, so everything stays readable", "dark evening blue light warm brightness eyes"),
    S("comfort.brightness", "Brightness", 80, 50, 100, 5, " %", "While Night is on", "night dim"),
    S("comfort.warmth", "Warmth", 40, 0, 100, 5, " %", "Less blue. 0 leaves the colours as they are", "night blue light orange"),
    C("comfort.nightWhen", "When", "always", {"always|All the time", "clock|Between two hours, every day"}, "", "night schedule time clock automatic"),
    C("comfort.nightFrom", "From", "21", hours(), "Used with “Between two hours”", "night schedule start"),
    C("comfort.nightTo", "To", "7", hours(), "Used with “Between two hours”", "night schedule end"),
    H("OLED care"),
    T("comfort.staticDim", "Dim what always stands still", false, "Button signs, track numbers, fader caps and the Map's box at 70 %, so they do not burn in", "oled burn-in screen static"),
    T("comfort.idleDim", "Dim when nothing happens", false, "After 10 minutes without a key, a click or a move. Never while the song plays or records", "oled burn-in idle screen saver"),
    H("Focus"),
    T("comfort.focus", "Focus", false, "Only the arrangement, the transport and the Map. What it closes comes back when you turn it off, here or with View > Focus", "distraction calm hide simple"),
  }});
  t.push_back({"layout", "Layout", {
    C("layout.order", "Order, from top to bottom", "arr,fx,tr,map", {"arr,fx,tr,map|Classic", "map,arr,fx,tr|Map on top", "tr,map,arr,fx|Transport and Map on top",
      "tr,arr,fx,map|Transport on top", "arr,tr,map,fx|Devices last"}, "Or drag the blocks in the picture", "ableton cubase focus preset transport devices"),
    T("layout.headersRight", "Track headers on the right", false, "", "side left"),
    H("Map"),
    T("layout.map", "Map (overview of the whole song)", true),
    C("layout.mapSide", "Where the Map sits", "bottom", {"bottom|Bottom", "top|Top", "left|Left", "right|Right"}, "The same pictures and switches on every side. Also with a right click on the Map: Move the Map", "dock side move left right top bottom visualizer spectrum"),
    T("layout.mapHover", "Hidden Map comes up at its edge", true, "Rest the pointer at the edge of the window where the Map was. It goes away when you leave it", "hover hide show overview"),
    T("layout.mapSeveral", "Several Maps at once", false, "One on each side if you like, each with its own pictures and settings. Right-click a Map > Move the Map to add or remove one", "more second two maps dock"),
    H("Visualizer"),
    T("layout.viz", "Visualizer window", false, "Spectrogram, spectrum, waveform and levels of the master in a window of their own. Also with a right click on the Map", "spectrogram spectrum waveform levels clipping panel analyser"),
    H("Floating extras"),
    T("look.tempoOrbit", "Tempo orbit", false, "A small floating orbit: the inner body goes round once per 4 bars, the outer once per 16, locked to the song position, with the bar and the tempo. Moves only while the song plays.", "bar beat bpm position"),
    H("Top bar and transport bar"),
    A("view.controls", "Customise the buttons", "Hide, rename or move any button of the top bar and the transport bar, and put a part of the transport bar on its left, its centre or its right", "Customise…", "transport bar edit controls hide rename move island left centre right order"),
    A("view.moveButtons", "Customise transport bar", "Drag parts of both bars, add more from a shelf. Right-click a bar, or hold a button, to start", "Move", "transport bar customise rearrange shelf gap"),
    A("view.controlsReset", "Bring all buttons back", "Every button as it came: shown, with its own name, in its old place", "Reset", "transport bar controls hidden"),
    C("look.mixerButton", "Mixer button", "sliders", {"sliders|Three sliders beside the left and right level", "line|Name over the left and right level", "faders|Faders that follow the tracks", "bars|Level bars", "volume|Name and master volume"}, "How the Mixer button in the transport bar looks", "transport bar meter"),
    T("look.barShrink", "Shrink the transport bar on small screens", true, "Its parts take a smaller form when the window is narrow. Off: they keep their size and the bar can be cut off", "transport bar compact"),
    T("look.barIslands", "Bar as three islands", false, "The transport bar. Off: one bar from end to end. On: its left, centre and right part are three islands of glass, and the arrangement shows between them", "transport bar islands full bar floating split"),
    T("look.barMoreTab", "Bar's hover row", false, "Off: Low latency mode stands on the transport bar (and Spectrum, if you put it there with Customise the buttons). On: they leave the bar and come up in a row over its middle while the pointer rests on the faint line there; a click on the line keeps the row", "transport bar second row shelf more buttons loop dock spectrum low latency tab grip hover"),
    H("Track controls"),
    A("hdr.window", "Track controls", "The buttons and sliders on every track: drag them where you want them", "Customise…", "header layout mute solo pan volume picture compact"),
    A("hdr.reset", "Put the track controls back", "The layout they came with. A track's own layout stays in its song", "Reset", "header layout default"),
  }});
  t.push_back({"audio", "Audio", {
    H("Sound card"),
    C("audio.output", "Output device", "", {"|System default"}, "", "sound card speakers headphones"),
    C("audio.outPair", "Output channels", "0", {"0|1 + 2"}, "Which two outputs of the sound card play", "pair headphones 3 4"),
    C("audio.input", "Input device", "", {"|System default"}, "For recording", "microphone"),
    C("audio.inputChannels", "Input channels", "1+2", {"1+2|Stereo: inputs 1 + 2", "1|Input 1 only", "2|Input 2 only"}, "A track can have its own: right-click its record button. One input = one microphone", "mono stereo left right"),
    C("audio.sampleRate", "Sample rate", "auto", {"auto|Follow the device", "44100|44.1 kHz", "48000|48 kHz", "96000|96 kHz"}),
    C("audio.buffer", "Buffer", "auto", {"auto|Automatic", "32|32", "64|64", "128|128", "256|256", "512|512", "1024|1024", "2048|2048", "4096|4096", "8192|8192"}, "Samples; smaller = lower latency, larger = steadier in heavy songs. Automatic takes 1024 for Bluetooth, and 128 while you play or record"),
    T("audio.lowMonitor", "Reduced latency when monitoring", true, "A track that you play or sing on answers as fast as it can: it doesn't wait for slower tracks, and with the buffer on Automatic the sound card takes 128 samples meanwhile", "low delay live play record dual path compensation"),
    A("audio.refresh", "Look for devices again", "New sound cards show up by themselves; this asks the computer once more", "", "refresh find"),
    T("audio.checkDevice", "Check the output device", true, "Says so once when the sound goes through Bluetooth, another program such as eqMac or BlackHole, or a headset in call mode, and offers a better output"),
    H("Recording input"),
    C("rec.early", "Keep sound before Record", "30", {"0|Off", "10|10 seconds", "30|30 seconds", "60|1 minute"}, "Armed audio tracks always keep their last seconds. After a recording, pull the clip's left edge to bring them in", "early pre record buffer retroactive missed take"),
    T("audio.hearInput", "Hear yourself", false, "Armed tracks play their input. Leave it off with direct monitoring; near speakers it can howl", "input monitoring microphone"),
    A("audio.testInput", "Test the input", "Shows for 8 seconds how loud it is. Nothing is recorded"),
    H("Recording delay"),
    A("audio.measure", "Measure the delay", "", "", "round trip latency loopback offset"),
    A("audio.useMeasured", "Use what was measured", "Sets the recording delay below", "", "offset latency"),
    N("audio.recOffset", "Recording delay", 0, -500, 500, 0.1, " ms", "Moves recorded audio earlier by this much; what the sound card itself reports is already made up for"),
    H("Listening and Recording"),
    C("audio.setup", "Setup in use", "listen", {"listen|Listening", "rec|Recording"}, "Each keeps its own output and input: choose them above while the setup is in use", "interface switch role"),
    C("audio.armSetup", "Switch to Recording when I arm", "audio", {"audio|An audio track (recommended)", "any|Any track, also instruments", "off|Never: I switch myself"}, "And back to Listening when no such track is armed any more", "automatic record enable"),
    I("audio.setupUses", "Other setup", "listening recording devices"),
    A("audio.setupAuto", "Fill the Recording setup by itself again", "It takes a connected audio interface, and plays through it too"),
    H("Interface and DAC"),
    I("audio.deviceIs", "This sound card", "model rates bits channels dac converter interface"),
    C("audio.profile", "Device profile", "", {"|Automatic"}, "", "model dac interface scarlett zoom fiio topping chord rme motu"),
    C("audio.deviceMode", "Made for", "auto", {"auto|Automatic", "dac|DAC mode", "int|Interface mode"}, "", "listening recording converter interface"),
    A("audio.recommended", "Recommended settings", "", "", "buffer sample rate dac interface apply"),
    T("audio.keepRate", "Keep the sound card at the chosen sample rate", true, "", "switch follow khz dac"),
    S("audio.deviceVolume", "The sound card's own volume", -1, 0, 100, 1, " %", "", "dac link loud"),
    T("audio.volumeKeys", "Volume keys move Fortuan's level on Bluetooth", true, "On the Mac, with Fortuan in front: no gap at each step. At 100 % louder goes to the speaker itself. Needs the Accessibility permission; if it stops after an update, take Fortuan out of that list and allow it again", "keyboard speaker headphones stutter hiccup accessibility"),
    A("audio.volumeFull", "Its volume at 100 %", "Loud! Turn the amplifier or the knob on the sound card down first", "", "dac full level"),
    I("audio.bitCheck", "Is it bit-perfect now?", "dac lossless converted resampled"),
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
    A("audio.restartEngine", "Restart the audio engine", "When the sound stopped or crackles: the song stays open", "", "reset fix"),
    A("audio.panic", "Stop all sound", "Ends every note, tail and test tone at once", "", "panic hanging note silence"),
    H("Listening"),
    T("audio.swapLR", "Swap left and right channels", false),
    T("audio.monoCheck", "Mono check: hear the mix in mono", false),
    T("audio.limiter", "Safety limiter on the master", true, "Catches sudden loud peaks"),
    C("audio.ceiling", "The limiter holds peaks at", "-0.3", {"-0.3|−0.3 dBFS", "-1|−1 dBFS", "-3|−3 dBFS", "-6|−6 dBFS", "-10|−10 dBFS"}, "Lower protects ears and speakers more; exports are not changed", "safety ceiling volume loud"),
    S("audio.balance", "Balance", 0, -100, 100, 1, "", "Below 0 is left, above 0 is right; exports are not changed"),
    T("audio.dcBlock", "Remove DC offset", false, "Filters what is below hearing (4 Hz) before the sound card", "dc blocker rumble"),
    C("audio.headroom", "Internal headroom", "-6", {"0|0 dB (none)", "-3|−3 dB", "-6|−6 dB (as it comes)", "-12|−12 dB"}, "Room for loud peaks before the master. It changes how loud the song plays and how loud an export is", "gain level master"),
    T("audio.bitPerfect", "Bit-perfect", false, "For a converter that sets the volume itself: no headroom, no limiter, no balance, mono, swap or DC filter. It plays louder: turn the converter down first", "dac lossless hifi headphones"),
    H("Test tone"),
    A("audio.tone", "Test tone", "Checks the speakers, their sides and the level. It ends when this window closes", "", "speaker check sine noise"),
    C("audio.toneKind", "Kind", "sine", {"sine|Sine", "sweep|Sweep 20 Hz to 20 kHz", "pink|Pink noise", "white|White noise", "lr|Left, right, left…"}, "", "test tone"),
    N("audio.toneHz", "Pitch", 447, 20, 20000, 1, " Hz", "For the sine and left, right"),
    S("audio.toneDb", "Level", -24, -60, 0, 1, " dB", "Test tone"),
  }});
  t.push_back({"plugins", "Plug-ins", {
    T("plugins.vst3", "Use VST3 plug-ins", true, "", "vst plugin format"),
    T("plugins.clap", "Use CLAP plug-ins", true, "", "clap plugin format"),
#ifdef __APPLE__
    T("plugins.au", "Use Audio Units", true, "", "au audio unit component plugin format"),
#endif
    T("plugins.scanAtStart", "Look for new plug-ins after each start", true, "Quietly, and only new and updated ones. Never while a song plays", "scan vst rescan plugin folder"),
    T("plugins.windowsFollow", "Open a plug-in's window with its track", true, "Its window opens by itself when its track is shown. One you closed stays closed", "vst window open automatically auto follow track"),
    T("plugins.everyFormat", "Show a plug-in once for each format", false, "Off: one that is there as VST3 and as CLAP or AU shows once, as VST3 first", "duplicate double vst au clap"),
    T("audio.araClips", "ARA plug-ins edit audio clips", true, "Melodyne and other ARA plug-ins on an audio track see its clips, play them and keep their edits in the song. Off: they work as plain effects", "melodyne ara pitch vocalign spectralayers"),
    T("plugins.onlineLogos", "Look online for makers' logos", true, "Fetches a known maker's icon from its web site once, and a newer list of plug-ins from GitHub. Nothing about you is sent. Off: no site is visited", "logo picture image internet web online vst icon"),
    T("plugins.presets", "Show plug-ins' presets in the browser", true, "Each plug-in that lists its presets is opened once, quietly and out of sight. Never while a song plays", "preset vst list bank patch factory"),
    T("plugins.tidyPresets", "Tidy up the names of plug-in presets", true, "BA_FAT_REESE_01 shows as Fat Reese 01. Only the look: the plug-in's own names stay, and a search finds both", "preset title name clean caps underscore rename"),
    A("plugins.list", "All plug-ins…", "Everything that was found, and the plug-ins of this song", "", "vst vst3 list scan"),
  }});
  t.push_back({"midi", "Record and MIDI", {
    H("Capture"),
    C("midi.capQuantize", "Quantize the capture", "off", {"off|Off: keep my timing", "1/16|1/16 notes", "1/8|1/8 notes", "1/4|1/4 notes"}, "Capture: moves the captured notes onto the grid"),
    C("midi.capPlace", "Place a capture", "played", {"played|Where I played it", "playhead|At the playhead"}),
    C("midi.capTempo", "Capture, song stopped", "find", {"find|Find my tempo", "song|Keep the song's tempo"},
      "Find my tempo: notes played while the song stands land on the beat you kept. A song without clips takes your tempo; a song with clips keeps its own"),
    C("midi.capPhrases", "Capture finds phrases", "auto", {"auto|Where I paused", "gap|After a set silence"},
      "Where I paused: a phrase ends when you stop for longer than you had been playing, about a bar. A set silence: the time below"),
    N("midi.capGap", "Capture: a phrase ends after a silence of", 10, 2, 60, 1, " s"),
    N("midi.capLookBack", "Capture: look back at most", 5, 1, 30, 1, " min"),
    N("midi.capLength", "Capture window keeps", 60, 30, 300, 30, " s"),
    H("Controllers"),
    T("midi.push1", "Use a Push 1 when it is connected", true, "", "ableton controller"),
    T("midi.pushWindow", "Push window opens when a Push is switched on", true, "", "ableton controller show"),
    C("midi.padBrightness", "Push pads brightness", "high", {"low|Low", "medium|Medium", "high|High"},
      "Played pads and Chord Match shades keep their own brightness"),
    C("midi.pushHold", "Push hold time (Repeat, Scales, Quantize)", "180", {"100|100 ms", "140|140 ms", "180|180 ms", "250|250 ms", "350|350 ms"},
      "Shorter than this is a tap; longer shows the button's settings"),
    A("ctl.mappings", "Controllers and MIDI mappings…", "Turn devices on or off, see what MIDI learn bound"),
    A("view.push", "Push window…", "What the Push 1 shows, and click its pads and buttons"),
  }});
  t.push_back({"mixer", "Mixer", {
    H("Meters and sends"),
    T("mixer.levelWells", "Level meters view", false),
    C("mixer.meterBallistics", "Level speed", "fast", {"fast|At once", "normal|Normal", "slow|Slow"}, "How fast the levels fall when the sound does", "speed of the levels meter speed fall-back ballistics slow fast"),
    T("mixer.peakHold", "Hold peaks", true),
    C("mixer.sendMode", "New sends are", "post", {"pre|Pre-fader", "post|Post-fader"}),
  }});
  t.push_back({"arrange", "Arrange", {
    H("Grid"),
    C("arrange.snap", "Snap", "auto", {"auto|Smart: follows the zoom and what is there"}, "Same as the Grid button over the tracks"),
    H("Loop"),
    C("arrange.loopColor", "Loop colour", "yellow", {"yellow|Yellow", "grey|Light grey", "blue|Bright blue"}, "The loop in the ruler and its lines through the tracks, the loop button, and the playhead inside the loop", "loop cycle color yellow blue grey gray"),
    H("Following the playhead"),
    T("arrange.follow", "Follow the playhead", true),
    T("arrange.followResume", "Follow again 3 s after you scroll", true),
    C("arrange.followMode", "How it follows", "page", {"center|Keep centred", "stay|Stay in place", "lead|Look ahead", "page|Page by page", "edge|Push at the edge"}, "Also on a right-click on the playhead"),
    H("Live"),
    T("live.zoom", "Zoom to the playing part", false, "While Live is on the view goes to the part that plays, and back when Live goes off. Off: the song stays as it stands", "live part zoom follow stage"),
    T("live.lowLatency", "Low latency while Live is on", false, "Low latency mode goes on and off with Live", "live delay perform stage"),
    // the playhead (Ilja's pick of 23 Dec 2026): Settings > Arrange > Playhead shows these beside a small playhead that
    // does what they say (frame/settings_playhead.cpp); arrange/playhead.h says what each one draws
    H("Playhead marker"),
    C("arrange.phHead", "Marker in the ruler", "shield", {"shield|Clear shield", "outline|Outline", "tint|Tinted", "slim|Slim", "flag|Flag", "none|None"},
      "The clear shield lets the ruler's numbers through. The flag says where the playhead is", "playhead head triangle shield flag marker"),
    C("arrange.phFlag", "The flag says", "bar", {"bar|Bar and beat", "time|Time", "both|Bar and time", "part|Part of the song", "tempo|Tempo", "left|Bars to go"},
      "Bars to go counts down to the loop's end or to the next part of the song", "playhead flag information"),
    C("arrange.phColor", "Playhead colour", "white", {"white|White", "green|Green", "blue|Blue", "yellow|Yellow", "orange|Orange", "red|Red", "pink|Pink", "violet|Violet"},
      "Also on a right-click on the playhead"),
    H("Playhead line"),
    C("arrange.phStyle", "Playhead line", "logic", {"logic|Hairline", "hair|Bold", "glow|Glow"}, "", "playhead look"),
    C("arrange.phWidth", "Playhead thickness", "1", {"1|Hairline", "2|2 points", "3|3 points", "4|4 points"}),
    T("arrange.phClipColor", "The line takes a tint of the clip it crosses", true, "A light tint of each clip's colour, only on that clip", "playhead clip colour"),
    T("arrange.phContrast", "The line stays visible on every colour", true, "Softly darker on light parts and lighter on dark ones, only where it would sink in", "playhead contrast black white visible"),
    T("arrange.phLevels", "Level ticks on the line", true, "A small tick for every track, as long as the track is loud", "playhead level meter"),
    T("arrange.phWash", "Veil over what has played", true, "A faint veil from where Play began to the playhead", "playhead played wash"),
    H("The playhead shows"),
    T("arrange.phPlayLook", "Stopped or playing", true, "Quieter while the song stands, full while it plays", "playhead state"),
    T("arrange.phRecLook", "Recording", true, "Red while a take runs, with a red strip in the ruler over what is recorded", "playhead record red"),
    T("arrange.phLoopLook", "Loop", true, "In the loop's colour inside the loop. The marker shows up at the loop's start just before the jump back", "playhead loop cycle ghost"),
    T("arrange.phStartMark", "Start mark", true, "A small mark where Play starts from", "playhead start position return"),
    T("arrange.phCountIn", "Count-in on the playhead", true, "The beats of the count-in over the marker; the line is dashed until the song starts", "playhead pre-roll"),
    T("arrange.phOffscreen", "Pointer when it is out of sight", true, "At the ruler's edge: which way and how far. A click shows the playhead", "playhead off-screen"),
    H("Playhead and mouse"),
    T("arrange.phReadout", "Read-out while dragging", true, "Bar and time over the marker while you drag it", "playhead drag position"),
    T("arrange.phSkim", "Faint line under the pointer", true, "In the ruler: where a click would put the playhead", "playhead skimmer hover"),
    T("arrange.phActions", "Quick actions on the marker", true, "Rest the pointer on the marker: split, new song part, loop start and end. A right-click on the playhead has them by name", "playhead split loop menu"),
    T("arrange.phStreak", "Streak after a jump", true, "A short streak from the old place to the new one", "playhead jump locate"),
    H("Time clock"),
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
    T("project.askSave", "Ask to save when closing", true, "Off: songs close at once and come back at the next start", "close quit question save popup"),
    A("project.openAutosave", "Unsaved songs…", "Songs closed without saving stay 30 days", "Show", "bring back recover lost restore"),
    N("project.autosaveMin", "Every", 2, 1, 30, 1, " min"),
    N("project.backups", "Keep backups", 10, 0, 100, 1, "", "The files earlier saves wrote, in a “song backups” folder beside the song"),
    T("project.saveFile", "Also save the song file itself every 10 minutes", false, "Off: autosave keeps your changes aside, and the song file changes only when you save"),
    T("project.backupsInApp", "Keep the backups in the app's folder", false, "Off: in a “song backups” folder next to the song"),
    T("project.undoInFile", "Save the undo history and the Time Machine's versions in the song file", true, "Undo and Redo work again after you reopen it"),
    C("project.undoKeep", "Undo steps kept in the file", "40", {"20|20", "40|40", "80|80"}),
    T("project.pictures", "Save a picture of the song into the file", true, "For Finder and Explorer: title, BPM, key, length, tracks and cover. Updates when you save"),
    T("project.pngNext", "Also save the picture next to the song as a .png file", false),
    H("Files"),
    X("project.folder", "Projects folder", "", "Where Save As starts for a new song"),
    H("Time Machine"),
    T("project.timeMachine", "Time Machine snapshots", true, "A version a few seconds after each change and at each save"),
    N("project.timeMachineKeep", "Versions kept of each song", 100, 5, 500, 5, ""),
  }});
  t.push_back({"export", "Export", {
    H("Preset"),
    C("export.preset", "Preset", "custom", {"custom|Your own choices", "streaming|Streaming: Spotify, YouTube (-14 LUFS)", "apple|Apple Music and podcasts (-16 LUFS)",
      "club|Club and festival (-9 LUFS)", "cd|CD master (16 bit, 44.1 kHz)", "archive|Archive (32-bit float, no processing)"}, "Sets the rows below"),
    A("export.savePreset", "Save as a preset", "Keeps the export choices below under a name, on this computer", "Save"),
    A("export.deletePreset", "Delete the picked preset", "Your own only", "Delete"),
    H("File"),
    C("export.format", "File format", "wav", {"wav|WAV", "flac|FLAC (smaller, lossless)", "mp3|MP3"}),
    C("export.bitDepth", "Bit depth", "24", {"16|16 bit (CD)", "24|24 bit (studio)", "32|32-bit float (no rounding)"}, "WAV and FLAC; FLAC goes up to 24 bit"),
    C("export.flac", "FLAC compression", "best", {"best|Best (smaller file)", "fast|Fast"}, "The sound is identical either way", "size"),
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
    H("The same file every time"),
    T("export.seedOn", "Fixed seed", true, "Reverbs and dither use random numbers. On: the same song gives the same file every time. Off: they differ a little each time", "random same sound render bounce"),
    A("export.seed", "Seed", "", "New seed", "random reverb dither"),
    H("Extra files and name"),
    T("export.report", "Write a loudness report beside the file", true),
    T("export.midi", "Also write the song's notes as a MIDI file", false),
    T("export.stems", "Also export stems (one file per track)", false),
    T("export.stemsByGroup", "Stems by group: a group and its tracks in one file", false),
    X("export.fileName", "File name", "{song}", "{song} = the song's name, {date} = today"),
    A("file.export", "Export mix", "Shows the wave while it renders", "Export…"),
    A("file.exportStemsOnly", "Export stems (one file per track)", "Named after the tracks, in a folder", "Export…"),
  }});
  t.push_back({"performance", "Performance", {
    H("Drawing"),
    C("performance.frameLimit", "Frame limit", "display", {"display|As fast as the screen", "120|120 a second", "60|60 a second (saves battery)", "30|30 a second"}),
    C("performance.mixerRate", "Mixer levels and pictures", "display", {"display|As fast as the screen", "120|120 a second", "60|60 a second", "30|30 a second"},
      "How often the Mixer's levels and pictures move. The sound is measured 60 times a second; in between, levels fall and pictures move on", "speed of the levels level speed meter updates smooth mixer frame rate fps scopes"),
    T("performance.hud", "Frame-rate read-out on screen", false, "Drag it anywhere; double-click switches simple and full", "fps counter hud"),
    C("performance.hudStyle", "Read-out shows", "full", {"simple|Only the frame rate", "full|Everything: frame time, UI ms, GPU ms, graph"}, "", "fps counter simple"),
    T("performance.halfRes", "Half resolution on a Retina Mac", false, "4 times fewer pixels; from the next start"),
    T("performance.lightest", "Lightest look", false, "No lights, paper texture or animations; meters 15 a second", "extra light old computer"),
    T("performance.backgroundRest", "Rest when another app is in front", true, "Meters and pictures 8 a second; the sound is not touched"),
    H("Sound engine"),
    C("audio.threads", "Processing threads", "0", {"0|Automatic (recommended)", "1|1", "2|2", "3|3", "4|4", "6|6", "8|8", "10|10", "12|12"}, "How many processor cores may work on the song at once. The sound is the same with any number", "cpu cores multicore performance worker"),
    T("performance.freeze", "Freeze heavy tracks in the background", false, "Tracks nobody edits play from a recording made while nothing plays", "cpu processor load automatic freeze track render cache"),
    H("Measure"),
    A("view.performance", "Performance report…", "CPU of both engines, heaviest tracks, dropouts, Copy report"),
    A("help.benchmark", "Run the benchmark…", "A scripted run with a per-step report"),
  }});
  // task VMN: Ilja's Chord sets page (14 Dec 2026). The sets themselves are drawn under these rows by midiwin (settingsExtra)
  t.push_back({"chords", "Chord sets", {
    C("cmb.padPage", "Hold Note on the Push shows", "groups", {"groups|Groups", "grid|Everything at once"},
      "Groups: one pad row of groups, the sets of the open group under it", "push pads presets chord match"),
    T("cmb.zones", "Push pads in three zones", true, "Two rows of chords, a row that changes the chord you hold, and a melody below that always fits. Off: as many rows of chords as the set has", "push pads chord match layout melody tools hold strum"),
    T("cmb.hint", "Show which chords fit next", true, "The pads of chords that lead on well from the one played are lit", "hints chord match"),
  }});
  t.push_back({"developer", "Developer", {
    H("Workshop"),
    A("view.workshop", "Workshop: every setting by its id…", "Also the ones without a control here"),
    H("Help and repair"),
    A("help.safeMode", "Restart in safe mode"),
    A("help.showFolder", "Show the settings folder"),
  }});
  for (SettingTab& tab : t)  // Look > Theme > Glass windows: a switch for every window, all off as standard
    for (size_t i = 0; i < tab.rows.size(); ++i) {
      if (tab.rows[i].label != "Glass windows") continue;
      std::vector<SettingRow> rows;
      for (const ui::GlassGroup& g : ui::glassGroups())
        for (const ui::GlassWindow& w : g.windows)
          rows.push_back(T(std::string("glass.") + w.id, std::string("Glass: ") + w.name, false, "The song shows softly through this window. Many glass windows at once cost speed"));
      tab.rows.insert(tab.rows.begin() + i + 1, rows.begin(), rows.end());
      break;
    }
  addMoreSettings(t);  // task NGP: the rest of the page's rows (settings_more.cpp)
  // The tabs in the order of the list (Ilja, 24 Dec 2026: rearranged so that things are found): how the app looks, the
  // song's two views, sound in and out, files, the machine. The blocks above stay where they are in this file.
  static const char* const order[] = {"general", "look", "layout", "keys", "arrange", "mixer", "audio", "midi", "chords", "plugins", "project", "export", "performance", "developer"};
  auto place = [](const std::string& id) {
    int n = 0;
    for (const char* o : order) { if (id == o) return n; ++n; }
    return n;  // a tab nobody listed: after the others, in the order it was made
  };
  std::stable_sort(t.begin(), t.end(), [&](const SettingTab& a, const SettingTab& b) { return place(a.id) < place(b.id); });
  if (!liveParts)  // the row of the Live view is put away with it (core/live_parts.h)
    for (SettingTab& tab : t) std::erase_if(tab.rows, [](const SettingRow& r) { return r.id == "look.stageLive"; });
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
