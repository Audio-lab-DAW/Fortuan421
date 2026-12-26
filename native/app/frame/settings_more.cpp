// Fortuan Native (task NGP, worker "settings"): the rest of the page's Settings rows (docs/native-ui/parity.md, the
// "Settings ›" lines), added to the schema of settings_schema.cpp as data. Same tab, label, options and default as the
// page (its settings table in index.html: id, l, d). Rows whose native code exists on main are wired in windows_more.cpp
// (installMore) or core/app_settings.cpp. Every row must be read somewhere (tests/settings_test.cpp checks it): a page row
// without native code behind it does not belong here (task WLP, 22 Dec 2026: about 100 of those were removed or wired).
// Left out on purpose: rows that only make sense in the browser ("Pick a folder first when the browser allows it"),
// and scan noise ("saves", the slider "C").
#include <algorithm>
#include <string>
#include <vector>

#include "ease/key_sets.h"
#include "frame/keyboard_pic.h"
#include "frame/settings.h"
#include "mixer/fader_looks.h"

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
std::vector<std::string> faderDesigns() {
  std::vector<std::string> o;
  for (int i = 0; i < ui::kFaderLooks; ++i) if (const int n = ui::faderAt(i); n > 0) o.push_back(std::to_string(n) + "|" + ui::faderLook(n).name);
  return o;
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
void append(std::vector<SettingTab>& t, const std::string& tabId, std::vector<R> rows) {
  SettingTab* x = tab(t, tabId);
  if (!x) return;
  // before the tab's first Action row (actions stay at the bottom)
  auto at = std::find_if(x->rows.begin(), x->rows.end(), [](const R& r) { return r.kind == R::Action; });
  if (at != x->rows.begin() && (at - 1)->kind == R::Header) --at;  // with their header: the new rows are no part of that section
  x->rows.insert(at, rows.begin(), rows.end());
}
// rows at the front of a tab; the page's own table says where a section stands (subDefs, settings_visual.cpp)
void front(std::vector<SettingTab>& t, const std::string& tabId, std::vector<R> rows) {
  if (SettingTab* x = tab(t, tabId)) x->rows.insert(x->rows.begin(), rows.begin(), rows.end());
}
// one row right behind another one, in that one's section
void after(std::vector<SettingTab>& t, const std::string& id, R r) {
  for (auto& x : t)
    for (size_t i = 0; i < x.rows.size(); ++i)
      if (x.rows[i].id == id) { x.rows.insert(x.rows.begin() + (long)i + 1, std::move(r)); return; }
}
#if defined(__APPLE__)
const std::vector<std::string> kModKeys = {"ctrl|Cmd", "alt|Option", "shift|Shift", "ctrl+shift|Cmd + Shift", "alt+shift|Option + Shift", "none|None"};
// Ilja, 23 Dec 2026: one key, not two; Control is the one that is free on a Mac
const std::vector<std::string> kOtherKeys = {"control|Control", "ctrl+shift|Cmd + Shift", "alt+shift|Option + Shift", "none|None"};
const char* const kOtherKey = "control";
#define MODNAME "Cmd"
const char* const kOtherSay = "Hold the key and scroll or pinch: only wider when the style is Like a picture, like a picture when it is Wider only. "
                              "If Control + scroll zooms the whole screen, switch that off in System Settings, Accessibility, Zoom";
#else
const std::vector<std::string> kModKeys = {"ctrl|Ctrl", "alt|Alt", "shift|Shift", "ctrl+shift|Ctrl + Shift", "alt+shift|Alt + Shift", "none|None"};
const std::vector<std::string> kOtherKeys = kModKeys;
const char* const kOtherKey = "ctrl+shift";
#define MODNAME "Ctrl"
const char* const kOtherSay = "Hold the keys and scroll: only wider when the style is Like a picture, like a picture when it is Wider only";
#endif

}  // namespace

void addMoreSettings(std::vector<SettingTab>& t) {
  // ---- Record and MIDI › Recording: count-in and metronome, capture (replaces the first draft's Count-in number and
  // "Metronome while recording")
  front(t, "midi", {
    H("Count-in and metronome"),
    T("midi.metronome", "Metronome on", false, "The click plays with the song", "click tick"),
    T("midi.countIn", "Count-in", false, "Bars of clicks before the song starts", "pre-roll preroll"),
    C("midi.countBars", "Count-in length", "1", {"1|1 bar", "2|2 bars", "3|3 bars", "4|4 bars"}, "", "pre-roll"),
    C("midi.countWhen", "Count-in before", "both", {"both|Playing and recording", "rec|Recording only"}, "", "pre-roll preroll"),
    T("midi.clickPlay", "Click while the song plays", true, "", "metronome"),
    T("midi.clickRec", "Click while recording", true, "", "metronome"),
    T("midi.clickCount", "Click during the count-in", true, "", "metronome"),
    // the metronome's menu (a right-click on the metronome, arrange/metro_pop.cpp) shows the same settings; cmds/metronome.h reads them
    S("midi.clickVolume", "Metronome volume", 70, 0, 100, 1, " %"),
    C("midi.clickSound", "Metronome sound", "click", {"click|Click", "wood|Wood block", "beep|Beep", "sticks|Sticks", "bell|Cowbell"}, "", "click tick"),
    C("midi.clickRhythm", "Clicks between beats", "beat", {"beat|None", "8|Eighths", "8t|Triplets", "16|Sixteenths"}, "Softer clicks between the beats", "subdivision metronome"),
    S("midi.clickAccent", "Accent level", 100, 0, 100, 1, " %", "How loud the first beat of a bar clicks"),
    S("midi.clickBeat", "Beat level", 80, 0, 100, 1, " %", "How loud the other beats click"),
    S("midi.clickBetween", "Level between beats", 50, 0, 100, 1, " %"),
    S("midi.clickPitch", "Click pitch", 0, -12, 12, 1, " st", "Every click higher or lower, in semitones"),
    C("midi.clickMute", "Silent bars", "0", {"0|None", "1|1 bar", "2|2 bars", "4|4 bars"}, "To practise: the click stops for these bars and comes back", "metronome practice gap"),
    C("midi.clickEvery", "Click heard for", "4", {"1|1 bar", "2|2 bars", "4|4 bars", "8|8 bars"}, "Before its silent bars", "metronome practice gap"),
    T("midi.tapWhole", "Tap tempo: whole BPM", true, "Tapping sets a whole number. Off: one decimal", "tap tempo"),
    H("Recording notes"),
    T("midi.recQuantize", "Quantize while recording", false, "Uses the piano roll's Quantize settings. Back to played timing undoes it", "record quantise snap input"),
    T("midi.takesOverdub", "Loop recording adds to one take", false, "On: every pass of the loop goes into the same clip. Off: every pass becomes a take of its own", "overdub takes lanes comp loop"),
    H("Where recording stops"),
    T("rec.punch", "Punch in and out", false, "Record keeps only what lies between the left and the right locator", "record punch range drop in"),
    T("rec.fixed", "Stop by itself", false, "A recording ends after the length below, the song plays on", "fixed length recording bars"),
    C("rec.fixedBars", "After", "4", {"1|1 bar", "2|2 bars", "4|4 bars", "8|8 bars", "16|16 bars", "32|32 bars"}, "The length of a recording that stops by itself", "fixed length recording bars"),
    H("Recording automation"),
    C("automation.mode", "While you move a control", "write", {"write|Write", "touch|Touch", "latch|Latch"},
      "Touch writes while your hand is on the control, then glides back to the old line. Latch goes on with its last value until playback stops", "automation record mode knob"),
    C("automation.glide", "Touch glides back in", "250", {"0|0 ms", "100|100 ms", "250|250 ms", "500|500 ms", "1000|1 s"}, "How long the way back to the old automation takes after you let go", "automation touch return time"),
    T("automation.simplify", "Simplify recorded moves", true, "Fewer dots and bent lines instead of a dot for every small move", "automation thin points dots"),
  });
  // Capture rows come from the Capture window (midiwin/, settings_schema.cpp); here they get the page's labels
  if (R* r = row(t, "midi.capPlace")) r->label = "Place it";
  if (R* r = row(t, "midi.capTempo")) r->label = "Song stopped";
  if (R* r = row(t, "midi.capPhrases")) r->label = "Find phrases";
  if (R* r = row(t, "midi.capGap")) { r->label = "A set silence is"; r->hint = "Capture, with Find phrases on After a set silence"; }
  if (R* r = row(t, "midi.capLookBack")) { r->label = "Look back at most"; r->hint = "Capture"; }
  if (R* r = row(t, "midi.capLength")) { r->label = "Sound buffer keeps"; r->hint = "Capture"; }
  // ---- Mixer (the page's MXSD defaults); the first draft's 3-step strip width becomes the page's slider
  append(t, "mixer", {
    H("Channels"),
    T("mixer.channelNumber", "Channel number", true, "The number in front of each channel name"),
    S("mixer.stripPx", "Strip width", 88, 64, 170, 2, " px", "How wide each channel is"),
    S("mixer.masterPx", "Master strip width", 108, 96, 240, 2, " px"),
    T("mixer.compact", "Compact", false, "Narrow strips, all the same width"),
    N("mixer.faderPx", "Fader height", 0, 0, 320, 4, " px", "0 = automatic: the faders use the room there is. Else the picture takes the rest"),
    C("mixer.names", "Names", "top", {"top|On top", "bottom|At the bottom"}, "Where the name of each channel stands", "label key foot"),
    C("mixer.panControl", "Pan control", "slider", {"slider|Line inside", "under|Slider under", "arc|Arc", "bar|Width bar", "half|Half dial", "full|Full dial", "auto|Automatic"},
      "Sideways: pan. Up and down: how wide the sound is. Automatic: the line, a half dial on thin channels", "width stereo slider dial"),
    C("mixer.panGhost", "Ghost of a moving pan", "flat", {"flat|Flat", "fading|Fading", "colour|Channel colour", "path|Whole path", "off|Off"}, "A faint trace behind the pan while automation or a modulator moves it", "automation lfo trail"),
    T("mixer.pinMaster", "Keep the Master in view", true, "It lets go by itself in a narrow Mixer", "pin master"),
    T("mixer.sendsOnOpen", "Show sends when the Mixer opens", false),
    T("mixer.clipFlash", "Flash a channel red when it clips", true, "", "over clip peak"),
    H("Each channel shows"),
    T("mixer.notes", "Notes", false, "A line under each channel's name for a note to yourself. Click it in the Mixer to write", "note comment memo"),
    T("mixer.clashMarks", "Clash marks", true, "On every picture: the number of the channel that fights this one for the same part of the sound", "clash mask fight frequency"),
    T("mixer.showFx", "Effect slots", true, "The list of the instrument and effects on each channel"),
    T("mixer.showSends", "Sends", false, "The send amounts to return channels"),
    T("mixer.cables", "Cables", false, "Sends, group outputs and sidechains as cables under the channels. Drag from the dot under a channel to make a new one", "routing patch"),
    T("mixer.showOut", "Output", true, "Where the channel goes: Master or a group"),
    C("mixer.picture", "Picture", "0", {"0|None", "9|Tone", "10|Clash", "11|Punch", "12|Ride", "2|Wave", "6|Spectrum", "4|Spectrogram", "8|EQ curve", "1|Stereoscope"},
      "Over the effects of each channel. Tone, Clash, Punch and Ride tell you something about the sound; the others show it. Right-click a channel's picture to give it its own", "stereoscope spectrum waveform spectrogram tone clash punch ride"),
    C("mixer.stereoPicture", "Stereo picture", "cross", {"dots|Dots", "outline|Outline", "rays|Rays", "cross|Cross", "bar|Bar", "curve|Curve", "time|Over time", "pitch|By pitch"},
      "How the stereoscope draws the sound: small in every pan screen, large as the Stereoscope picture", "stereoscope goniometer vectorscope phase width correlation"),
    C("mixer.fader", "Fader and meter design", "7", faderDesigns(), "Also: right-click a fader in the Mixer", "look cap groove led zones vintage neon"),
    C("mixer.levelShows", "Levels show", "both", {"both|Peak and average", "peak|Peak", "rms|Average", "vu|VU", "ppm|PPM", "k14|K-14"},
      "Peak: where it clips. Average: how loud it feels. VU: the slow classic needle. PPM: quick up, slow down. K-14: both, with a mark where a good loudness sits", "rms meter level vu ppm k14 loudness"),
    C("mixer.scaleNumbers", "dB numbers", "faint", {"faint|Faint", "small|Small", "marks|With marks", "three|Only three"}, "The numbers beside each level", "scale"),
    T("mixer.showPan", "Pan", true, "The pan screen above the fader"),
    T("mixer.showValue", "Volume number", true, "The fader setting in dB under the fader"),
    T("mixer.groupBand", "Group colour band", false, "A second colour band on channels that belong to a group"),
    T("mixer.effectSigns", "Live effect signs", true, "A small bar on an effect in a channel while it works: orange turns the sound down, blue shapes or adds, yellow is drive, red is a clipper. The Master's level turns red at the top while its clipper cuts",
      "compressor gate sidechain clipper drive delay reverb dynamic eq activity working"),
    C("mixer.tileLook", "Effect tiles", "tiles", {"tiles|Tiles", "well|Well", "edge|Edge", "picture|Picture", "line|Line"}, "How the effects look in every channel", "slots inserts style"),
    T("mixer.showReduction", "Gain reduction", true, "A thin orange bar beside the fader of a channel with a compressor, limiter, gate or ducker: how far it turns the sound down now", "compressor limiter ducker sidechain meter"),
    T("mixer.showPeak", "Highest peak", true, "A small number over each level. Click it to reset, Shift and click to reset all", "clip over dB"),
    T("mixer.showButtons", "Mute and solo", true, "The buttons at the bottom of each channel"),
    T("mixer.impact", "Performance impact", false, "At the foot of each channel: how much of the processor it needs, which device in it needs the most, and a bar to compare the channels. Click it for the whole list. Also: the arrow beside CPU in the transport bar",
      "cpu load processor heavy performance meter usage freeze"),
    T("mixer.showScale", "dB scale", true, "The numbers beside the fader"),
    H("Master shows"),
    T("mixer.masterLoudness", "Loudness and peak", true, "Short-term loudness in LUFS and the highest true peak", "lufs true peak"),
    T("mixer.masterTruePeak", "True peak", false, "The highest true peak, which is what streaming services check. Click it to reset", "dbtp"),
    T("mixer.masterTarget", "Loudness target", false, "How far the mix is from the loudness target. Click it to choose another", "lufs"),
    T("mixer.masterCorrelation", "Stereo correlation", false, "+1 is mono, 0 is very wide, below 0 can vanish in mono. Needs a tall Mixer", "phase"),
  });
  // ---- Arrange › Zoom and scroll (the page's ZSD); Snap gets the arrangement's own grid values
  if (R* r = row(t, "arrange.snap"))
    r->options = {"auto|Smart: follows the zoom and what is there", "8bar|8 bars", "4bar|4 bars", "2bar|2 bars", "bar|1 bar", "1/2|1/2 bar", "1/4|Beat (1/4)", "1/8|1/8", "1/16|1/16", "1/32|1/32",
                  "1/4T|1/4 triplet", "1/8T|1/8 triplet", "1/16T|1/16 triplet", "tick|Ticks (1/960 beat)", "smp|Samples (finest)", "off|Off: place freely"};
  append(t, "arrange", {
    H("Zoom and scroll"),
    C("arrange.zoomStyle", "Zoom style", "picture", {"picture|Like a picture", "wide|Wider only"}, "Like a picture: clips and tracks grow together. Wider only: the tracks keep their height", "map height tall proportion normal ableton time"),
    T("arrange.overview", "Zooming all the way out opens the song overview", true, "The whole song with its automation and loudness. Off: only Shift+O opens it", "overview far end whole song"),
    C("arrange.zoomKey", "Zoom", "ctrl", kModKeys, "Hold the key and scroll", "wheel modifier"),
    C("arrange.zoomOtherKey", "Zoom the other way", kOtherKey, kOtherKeys, kOtherSay, "wheel modifier style thinner picture"),
    C("arrange.heightKey", "Only taller", "alt", kModKeys, "Hold the key and scroll or pinch: tracks and automation lanes taller or shorter, not wider", "wheel modifier track height"),
    C("arrange.sideKey", "Sideways", "shift", kModKeys, "Hold the key and scroll left and right", "wheel modifier"),
    S("arrange.zoomSpeed", "Zoom speed", 100, 25, 300, 5, " %", "How much one wheel step or swipe zooms"),
    C("arrange.zoomAround", "Zoom around", "mouse", {"mouse|Mouse", "playhead|Playhead"}, "What stays in place while you zoom", "anchor pointer"),
    T("arrange.zoomInvert", "Invert direction", false, "Scrolling up zooms out", "wheel"),
    T("arrange.pinch", "Trackpad pinch zooms", true, "Switch it off if you zoom by accident"),
    T("arrange.pinchFlip", "Reverse the pinch", false, "Off: spread two fingers to zoom in, as on a touch screen. On: the other way round, everywhere in the app", "trackpad touchpad multi-touch gesture invert direction backwards fingers zoom"),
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
  // ---- Help: the new windows have rows too (so Settings search finds them)
  // each where it is looked for (Ilja, 24 Dec 2026; they were the last rows of the Developer tab): the update notes with the updates, the CPU box with the other things that measure
  {
    R b; b.kind = R::Action; b.id = "help.whatsNew"; b.label = "What is new"; b.hint = "The update notes"; b.keywords = "update release notes changes";
    R c; c.kind = R::Action; c.id = "view.cpu"; c.label = "CPU and frame box"; c.hint = "Small live read-out of fps, UI ms and dropped frames"; c.keywords = "cpu load performance";
    after(t, "help.checkUpdates", b);
    after(t, "help.benchmark", c);
  }
  // ---- Ilja, 25 Dec 2026: six things the other DAWs' settings had and Fortuan could not do
  front(t, "arrange", {
    H("Stop, solo and record"),
    C("arrange.stop", "After Stop, Play goes on from", "start", {"start|Where it started", "stay|Where it stopped"},
      "Where it started: every Play begins at the same place until you click somewhere else. Where it stopped: like a pause", "stop return to start pause playhead position resume continue"),
    T("arrange.soloOne", "Solo one track at a time", true, "A click on Solo takes the other solos off. Hold " MODNAME " to keep them. Off: the other way round", "exclusive solo ableton"),
    T("arrange.armOne", "Arm one track at a time", true, "A click on the record button disarms the other tracks. Hold " MODNAME " to keep them armed. Off: the other way round", "exclusive arm record enable ableton"),
    H("New clips"),
    T("arrange.edgeFades", "Short fades at clip edges", true, "A few milliseconds, against clicks where a clip cuts into its recording. For new clips; for older ones: right-click the clip", "auto fade click pop declick crossfade"),
    T("arrange.autoWarp", "New clips warp by themselves", false, "Loops and songs you add follow the song's tempo with their beats on the grid. Sounds without a steady beat stay as they are", "auto warp stretch tempo sync loop"),
  });
  after(t, "rec.early", C("rec.bits", "Bit depth of recordings", "24", {"16|16", "24|24", "32|32 float"},
    "24 suits every sound card. 16 makes small files. 32 float keeps every bit of a sound card that records in floating point, in much larger files", "bit depth resolution quality record float"));
  after(t, "look.noteContrast", C("look.middleC", "Middle C is called", "3", {"3|C3", "4|C4"},
    "Only the names change, never the sound. C3 as in Ableton Live, C4 as in Pro Tools and most music books", "octave note names c3 c4 yamaha roland"));
  // ---- what only a menu or a window had until 25 Dec 2026, when all of Settings was held against the other DAWs' settings
  {
    after(t, "arrange.snap", T("arrange.snapDots", "Snap automation points", true, "Off: a point goes exactly where you drop it", "automation dots magnetic"));
    after(t, "arrange.snap", T("arrange.snapRelative", "Keep a clip's offset from the grid", false, "A moved clip goes by whole steps and stays as early or late as it was. Not with Snap on Smart", "relative snap"));
    after(t, "arrange.snap", T("arrange.snapEdges", "Snap to clip edges and the loop too", false, "Magnetic: other clips' edges and the loop pull as well. Not with Snap on Smart", "magnetic edges"));
    after(t, "layout.viz", T("arrange.tempoLane", "Tempo and time signature lane", false, "Over the tracks: double-click for a tempo change, right-click for a time signature", "bpm meter tempo track"));
    after(t, "layout.viz", T("arrange.sections", "Sections and markers", false, "A strip under the ruler for the parts of the song: intro, verse, chorus", "song parts arrangement markers"));
    after(t, "layout.viz", H("Over the tracks"));
    after(t, "arrange.pinch", T("arrange.autozoom", "The selected track opens tall", false, "The others stay low", "auto track zoom height"));
    after(t, "midi.capTempo", C("capture.sound", "Capture keeps the sound of", "mix", {"mix|The mix", "in|My input", "off|Nothing"}, "Notes are always kept. Nothing: no sound is kept", "capture audio sound buffer input microphone"));
    R s; s.kind = R::Action; s.id = "midi.sync"; s.label = "MIDI clock and time code…"; s.hint = "Send the tempo to other gear, or follow it"; s.keywords = "sync external mtc midi clock drum machine synchronise";
    R o; o.kind = R::Action; o.id = "osc.panel"; o.label = "OSC remote control…"; o.hint = "From a phone, a tablet or another program on the same network"; o.keywords = "osc touchosc remote network";
    // three switches the menus had, which did nothing until 25 Dec 2026 (ctl/hub.cpp, arrange/frame_bars.cpp)
    after(t, "midi.pushHold", T("view.midiio", "MIDI In / Out lights", true, "Two small lights in the transport bar while a MIDI device is on: something came in, something went out", "midi activity display indicator input output monitor"));
    after(t, "midi.pushHold", T("midi.pressure", "Pad and key pressure", true, "Pressing harder on a held pad or key changes its sound", "aftertouch channel polyphonic pressure"));
    after(t, "midi.pushHold", T("midi.mpe", "MPE input", false, "For keyboards and pads on which every finger bends and presses its own note, such as Seaboard, LinnStrument or Osmose. Built-in instruments follow every finger; slide is not played yet", "mpe polyphonic expression roli seaboard linnstrument osmose per note bend"));
    after(t, "ctl.mappings", o);
    after(t, "ctl.mappings", s);
    after(t, "audio.balance", T("browser.listen", "Play a sample when you click it", true, "In the browser, before you put it in the song", "preview audition browser samples listen"));
#ifndef __EMSCRIPTEN__  // the browser preview cannot run its model
    after(t, "browser.listen", T("samples.soundSearch", "Search samples by sound", false, "Finds samples that sound like what you type. Downloads its model once", "browser samples find audio ai listen clap"));
#endif
    R a; a.kind = R::Action; a.id = "help.assistant"; a.label = "Assistant"; a.hint = "Which AI answers, its key and the most it may cost a month are behind the gear in its window"; a.keywords = "ai claude key model cost";
    after(t, "general.tourButton", a);
    front(t, "project", {H("New songs"), C("project.newTemplate", "A new song starts from", "", {"|Empty song"}, "File > New song. File > Save as template… adds your own to this list: its tracks, devices, tempo and mixer", "template default new project tempo")});  // the list: core/templates.cpp
  }
  // ---- Shortcuts (Ilja, 25 Dec 2026: "we do not have a shortcuts tab in the settings"): the keyboard and the list of every
  // command with its keys are under these rows, frame/settings_keys.cpp
  {
    std::vector<std::string> sets, boards;
    for (const ease::KeySet& s : ease::keySets()) sets.push_back(std::string(s.id) + "|" + s.name);
    for (auto& [id, name] : keyboardLayouts()) boards.push_back(id + "|" + name);
    R m; m.kind = R::Action; m.id = "view.commandsTab"; m.label = "Macros and my own toolbar"; m.hint = "Several commands as one, with a key of its own, and buttons of your own in the transport bar";
    m.keywords = "workshop commands macros my toolbar buttons chain"; m.options = {"Open…"};
    R tools; tools.kind = R::Action; tools.id = "tool.more"; tools.label = "Mouse tools…"; tools.options = {"Open"};
    tools.hint = "Beside the left and the right click: a tool on a key you hold, on the middle button or on a side button, as many as you like";
    tools.keywords = "third tool command click middle button scissors marquee pointer eraser left right mouse trackball logitech razer";
    R deck; deck.kind = R::Action; deck.id = "deck.page"; deck.label = "Macro devices…"; deck.options = {"Open"};
    deck.hint = "What the keys and dials of a Stream Deck, a Loupedeck or another macro device do. It is found when you plug it in";
    deck.keywords = "stream deck elgato loupedeck razer stream controller mirabox ajazz logitech mx creative console tourbox contour shuttle x-keys powermate macro pad keypad dial knob";
    t.push_back({"keys", "Shortcuts", {
      H("Your keyboard"),
      C("keys.set", "Shortcuts like", "fortuan", sets, "The keys of the program you know, on the Mac and on Windows. Keys you set yourself stay as they are",
        "keyboard shortcuts keys hotkeys daw other program switch from ableton live bitwig cubase fl studio logic pro tools reaper reason studio one"),
      C("keys.layout", "Keyboard", "", boards, "What is printed on your keys. Choose it here when the picture shows other letters than your keyboard", "keyboard shortcuts layout qwerty azerty qwertz language letters"),
      m,
      // both off: the piano has the keys to itself (Ilja, 26 Dec 2026); drawn with a few words over them, settings_keys.cpp
      T("keyboard.shiftKeys", "Shift + key is a shortcut", false, "Keyboard piano on: A plays or does nothing, Shift + A does what A does without the piano", "keyboard piano shortcuts while playing notes advanced musical typing"),
      X("keyboard.keepKeys", "Keys that stay shortcuts", "", "Keyboard piano on: type the keys one after another, such as AF. They do their shortcut and play no note"),
      H("Mouse tools"),  // Settings > Shortcuts > Mouse tools draws them itself (frame/settings_mouse.cpp)
      tools,
      H("Macro devices"),  // frame/settings_decks.cpp
      deck,
    }});
  }
}

}  // namespace fn::frame
