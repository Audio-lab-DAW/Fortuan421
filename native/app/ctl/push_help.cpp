// Fortuan Native: what every control of the Push 1 does (see push_help.h).
#include "ctl/push_help.h"

#include <cctype>

namespace fn::ctl {

const std::vector<PushHelp>& pushHelp() {
  using namespace pic;
  static const std::vector<PushHelp> v = {
      {"pads", "Pads", Note, "Play notes, drums, chords or parts of the song", "Press harder for more pressure", ""},
      {"knobs", "Dials", Device, "Turn what display shows above them", "", "Turns ten times finer"},
      {"encM", "Master dial", Vol, "One more dial of the page you are on", "", "Turns ten times finer"},
      {"encT", "Left dial", Loop, "Moves the song position, one beat a click", "", "Changes tempo"},
      {"encS", "Second left dial", Vol, "Level of chosen track", "", "Level of Master"},
      {"strip", "Touch strip", Pan, "Slide to bend notes, or strum the chord you hold", "", ""},
      {"lcd", "Display", Help, "The first line says where you are and what is on", "", ""},
      {"up", "Upper buttons", Rec, "Arm a track. After Mute or Solo: mute or solo it. In Live: parts", "", ""},
      {"lo", "Lower buttons", Session, "Choose track above it", "", ""},
      {"sc", "Right column", Repeat, "The speed of Repeat. In Live: hold a track in its part", "", ""},
      {"tap", "Tap Tempo", Tap, "Tap in time: the song takes your tempo", "", "One BPM faster"},
      {"metro", "Metronome", Metro, "Click on or off", "", "Count-in before you record", "How loud it clicks"},
      {"undo", "Undo", Undo, "Takes last change back", "Your history on pads", "Redo", "Goes back and forward in time"},
      {"delete", "Delete", Delete, "Deletes what is chosen in song", "What can go turns red: press it", ""},
      {"double", "Double", Double, "Makes the clip twice as long and repeats it", "", ""},
      {"quantize", "Quantize", Quantize, "Pulls notes onto grid", "Choose grid and how much", "The same with your settings"},
      {"fixed", "Fixed Length", Fixed, "A recording ends by itself after some bars", "Choose how many bars", ""},
      {"auto", "Automation", Auto, "Shows automation of tracks", "", "Read, Write, Touch or Latch"},
      {"dup", "Duplicate", Dup, "One more of the chosen clip or track", "Choose how many", "Duplicates section", "How many copies"},
      {"new", "New", New, "A new instrument track", "", "A new audio track"},
      {"rec", "Record", Rec, "Records what you play", "", ""},
      {"play", "Play", Play, "Play or stop. Twice: back to where you began", "", "Loop. Held: choose its bars on the pads"},
      {"master", "Master", Vol, "Opens Mixer", "", "Dials turn Master's effects"},
      {"stop", "Stop", Stop, "Stops song", "", "Stops everything"},
      {"in", "In", Device, "Eight dials before these", "", ""},
      {"out", "Out", Device, "Next eight dials", "", ""},
      {"mute", "Mute", Mute, "Upper buttons mute tracks", "", ""},
      {"solo", "Solo", Solo, "Upper buttons solo tracks", "", ""},
      {"vol", "Volume", Vol, "Levels on the pads: press a height to go there", "Just a look: let go and you are back", ""},
      {"pan", "Pan and Send", Pan, "Dials turn pan, again: sends", "Just a look: let go and you are back", ""},
      {"track", "Track", Device, "Dials turn track's own controls", "Just a look: let go and you are back", ""},
      {"clip", "Clip", Clip, "Opens clip on screen", "Its notes run over pads", "Start, length and repeats"},
      {"device", "Device", Device, "Dials turn the device. Again: add an instrument", "Just a look: let go and you are back", ""},
      {"browse", "Browse", Browse, "Presets of the device, heard while you choose", "", ""},
      {"scales", "Scales", Scales, "Key, scale and how the pads are laid out", "Only while you hold it", ""},
      {"user", "User", User, "MIDI learn on or off", "Press anything: it only explains itself", ""},
      {"repeat", "Repeat", Repeat, "Arpeggiator on or off", "Its settings, only while you hold it", ""},
      {"accent", "Accent", Accent, "Every note at full strength", "", ""},
      {"octdn", "Octave Down", Scales, "Pads play an octave lower", "", ""},
      {"octup", "Octave Up", Scales, "Pads play an octave higher", "", ""},
      {"addfx", "Add Effect", Browse, "Choose an effect on the pads, then Select", "", ""},
      {"addtrk", "Add Track", New, "Choose an instrument on the pads, then Select", "", ""},
      {"note", "Note", Note, "Pads play notes or drums", "Chord Match presets on pads", "Chord Match"},
      {"session", "Session", Session, "Live: parts of your song", "A map of the song: press a part to go there", "Next song of your set"},
      {"select", "Select", Help, "Takes what is chosen in a list", "A map of every page: press one to go there", ""},
      {"shift", "Shift", Lock, "Hold it: only buttons with a second job stay lit", "", ""},
      {"up_", "Arrow Up", Session, "Track above", "", ""},
      {"down", "Arrow Down", Session, "Track below", "", ""},
      {"left", "Arrow Left", Device, "Device before", "", ""},
      {"right", "Arrow Right", Device, "Next device", "", ""}};
  return v;
}

const std::vector<PageTip>& pageTips(pic::Id page) {
  static const std::vector<PageTip> none, v[pic::kPages] = {
      /* Note */ {{"pads", "Play. Every lit pad fits key"}, {"octup", "An octave up or down"}, {"repeat", "Arpeggiator, its speed at right"}, {"accent", "Every hit at full strength"}},
      /* Drum */ {{"pads", "Lower left: the drums. Lower right: 16 strengths"}, {"pads", "Upper half: the steps. Hold one and turn dials 1 to 3"}, {"octup", "Next page of steps"}, {"repeat", "Hold a drum for rolls"}},
      /* Chord */ {{"pads", "Two upper rows: chords. Below: melody that fits"}, {"pads", "White row: change the chord. Yellow: hold it"}, {"knobs", "Spice, width, strum and bass"}, {"strip", "Slide to strum chord"}},
      /* Session */ {{"up", "Choose part that comes next"}, {"sc", "Hold a track in its part"}, {"knobs", "Dials you chose under Live setup"}, {"session", "Held: a map of song"}},
      /* Device */ {{"knobs", "Turn what stands under them"}, {"in", "In and Out: next eight dials"}, {"left", "Left and Right: another device"}, {"browse", "Its presets"}},
      /* Browse */ {{"pads", "Play and hear preset"}, {"up_", "Up and Down: next one"}, {"select", "Keep it"}, {"browse", "Back, sound as it was"}},
      /* Clip */ {{"knobs", "Start, length and repeats"}, {"double", "Twice as long, with its notes"}, {"quantize", "Notes onto grid"}},
      /* Vol */ {{"pads", "A column is a track: press a height"}, {"knobs", "Levels, finer"}, {"mute", "Upper buttons mute"}, {"vol", "Back"}},
      /* Pan */ {{"knobs", "Left and right for every track"}, {"pan", "Again: sends"}},
      /* Scales */ {{"knobs", "Key, scale, layout, chords"}, {"pads", "Try it at once"}, {"scales", "Back"}},
      /* Repeat */ {{"sc", "Speed"}, {"knobs", "Pattern, octaves, length and more"}, {"pads", "Hold a chord"}, {"repeat", "Off"}},
      /* Quantize */ {{"knobs", "Grid, amount and swing"}, {"quantize", "Let go: back"}},
      /* User */ {{"knobs", "Click a knob in Fortuan, then move a control"}, {"user", "Off"}},
      /* Loop */ {{"pads", "One pad is a bar: press the first"}, {"pads", "Hold it and press last"}, {"play", "Shift + Play: loop on or off"}},
      /* Metro */ {{"encT", "Metronome held: how loud"}, {"metro", "On or off, Shift: count-in"}, {"tap", "Tap tempo"}},
      /* Help */ {{"user", "Hold User, press anything: it explains itself"}, {"select", "Hold Select: every page"}}};
  return page >= 0 && page < pic::kPages ? v[page] : none;
}

const PushHelp* pushHelpFor(const std::string& id) {
  std::string k = id;
  const bool n = !id.empty() && std::isdigit((unsigned char)id.back());
  if (id == "up") k = "up_";
  else if (id.rfind("pad", 0) == 0) k = "pads";
  else if (n && id.rfind("enc", 0) == 0) k = "knobs";
  else if (n && (id.rfind("up", 0) == 0 || id.rfind("lo", 0) == 0 || id.rfind("sc", 0) == 0)) k = id.substr(0, 2);
  for (auto& h : pushHelp()) if (k == h.id) return &h;
  return &pushHelp()[0];
}

}  // namespace fn::ctl
