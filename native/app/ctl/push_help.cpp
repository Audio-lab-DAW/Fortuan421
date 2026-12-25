// Fortuan Native: what every control of the Push 1 does (see push_help.h).
#include "ctl/push_help.h"

#include <cctype>

namespace fn::ctl {

const std::vector<PushHelp>& pushHelp() {
  using namespace pic;
  static const std::vector<PushHelp> v = {
      {"pads", "Pads", Note, "Play notes, drums, chords or parts of the song", "Press harder for more pressure", ""},
      {"knobs", "Dials", Device, "Turn what the display shows above them", "", "Turns ten times finer"},
      {"encM", "Master dial", Vol, "One more dial of the page you are on", "", "Turns ten times finer"},
      {"encT", "Left dial", Loop, "Moves the song position, one beat a click", "", "Changes the tempo"},
      {"encS", "Second left dial", Vol, "The level of the chosen track", "", "The level of the Master"},
      {"strip", "Touch strip", Pan, "Slide to bend notes, or strum the chord you hold", "", ""},
      {"lcd", "Display", Help, "The first line says where you are and what is on", "", ""},
      {"up", "Upper buttons", Rec, "Arm a track. After Mute or Solo: mute or solo it. In Live: parts", "", ""},
      {"lo", "Lower buttons", Session, "Choose the track above it", "", ""},
      {"sc", "Right column", Repeat, "The speed of Repeat. In Live: hold a track in its part", "", ""},
      {"tap", "Tap Tempo", Tap, "Tap in time: the song takes your tempo", "", "One BPM faster"},
      {"metro", "Metronome", Metro, "Click on or off", "", "Count-in before you record", "How loud it clicks"},
      {"undo", "Undo", Undo, "Takes the last change back", "Your history on the pads", "Redo", "Goes back and forward in time"},
      {"delete", "Delete", Delete, "Deletes what is chosen in the song", "What can go turns red: press it", ""},
      {"double", "Double", Double, "Makes the clip twice as long and repeats it", "", ""},
      {"quantize", "Quantize", Quantize, "Pulls the notes onto the grid", "Choose the grid and how much", "The same with your settings"},
      {"fixed", "Fixed Length", Fixed, "A recording ends by itself after some bars", "Choose how many bars", ""},
      {"auto", "Automation", Auto, "Shows the automation of the tracks", "", "Read, Write, Touch or Latch"},
      {"dup", "Duplicate", Dup, "One more of the chosen clip or track", "Choose how many", "Duplicates the section", "How many copies"},
      {"new", "New", New, "A new instrument track", "", "A new audio track"},
      {"rec", "Record", Rec, "Records what you play", "", ""},
      {"play", "Play", Play, "Play or stop. Twice: back to where you began", "", "Loop. Held: choose its bars on the pads"},
      {"master", "Master", Vol, "Opens the Mixer", "", "The dials turn the Master's effects"},
      {"stop", "Stop", Stop, "Stops the song", "", "Stops everything"},
      {"in", "In", Device, "The eight dials before these", "", ""},
      {"out", "Out", Device, "The next eight dials", "", ""},
      {"mute", "Mute", Mute, "The upper buttons mute tracks", "", ""},
      {"solo", "Solo", Solo, "The upper buttons solo tracks", "", ""},
      {"vol", "Volume", Vol, "Levels on the pads: press a height to go there", "Just a look: let go and you are back", ""},
      {"pan", "Pan and Send", Pan, "Dials turn pan, again: the sends", "Just a look: let go and you are back", ""},
      {"track", "Track", Device, "Dials turn the track's own controls", "Just a look: let go and you are back", ""},
      {"clip", "Clip", Clip, "Opens the clip on the screen", "Its notes run over the pads", "Start, length and repeats"},
      {"device", "Device", Device, "Dials turn the device. Again: add an instrument", "Just a look: let go and you are back", ""},
      {"browse", "Browse", Browse, "Presets of the device, heard while you choose", "", ""},
      {"scales", "Scales", Scales, "Key, scale and how the pads are laid out", "Only while you hold it", ""},
      {"user", "User", User, "MIDI learn on or off", "Press anything: it only explains itself", ""},
      {"repeat", "Repeat", Repeat, "The arpeggiator on or off", "Its settings, only while you hold it", ""},
      {"accent", "Accent", Accent, "Every note at full strength", "", ""},
      {"octdn", "Octave Down", Scales, "The pads play an octave lower", "", ""},
      {"octup", "Octave Up", Scales, "The pads play an octave higher", "", ""},
      {"addfx", "Add Effect", Browse, "Choose an effect on the pads, then Select", "", ""},
      {"addtrk", "Add Track", New, "Choose an instrument on the pads, then Select", "", ""},
      {"note", "Note", Note, "The pads play notes or drums", "Chord Match presets on the pads", "Chord Match"},
      {"session", "Session", Session, "Live: the parts of your song", "A map of the song: press a part to go there", "The next song of your set"},
      {"select", "Select", Help, "Takes what is chosen in a list", "A map of every page: press one to go there", ""},
      {"shift", "Shift", Lock, "Hold it: only buttons with a second job stay lit", "", ""},
      {"up_", "Arrow Up", Session, "The track above", "", ""},
      {"down", "Arrow Down", Session, "The track below", "", ""},
      {"left", "Arrow Left", Device, "The device before", "", ""},
      {"right", "Arrow Right", Device, "The next device", "", ""}};
  return v;
}

const std::vector<PageTip>& pageTips(pic::Id page) {
  static const std::vector<PageTip> none, v[pic::kPages] = {
      /* Note */ {{"pads", "Play. Every lit pad fits the key"}, {"octup", "An octave up or down"}, {"repeat", "Arpeggiator, its speed at the right"}, {"accent", "Every hit at full strength"}},
      /* Drum */ {{"pads", "Lower left: the drums. Lower right: 16 strengths"}, {"pads", "Upper half: the steps. Hold one and turn dials 1 to 3"}, {"octup", "The next page of steps"}, {"repeat", "Hold a drum for rolls"}},
      /* Chord */ {{"pads", "Two upper rows: chords. Below: melody that fits"}, {"pads", "White row: change the chord. Yellow: hold it"}, {"knobs", "Spice, width, strum and bass"}, {"strip", "Slide to strum the chord"}},
      /* Session */ {{"up", "Choose the part that comes next"}, {"sc", "Hold a track in its part"}, {"knobs", "The dials you chose under Live setup"}, {"session", "Held: a map of the song"}},
      /* Device */ {{"knobs", "Turn what stands under them"}, {"in", "In and Out: the next eight dials"}, {"left", "Left and Right: another device"}, {"browse", "Its presets"}},
      /* Browse */ {{"pads", "Play and hear the preset"}, {"up_", "Up and Down: the next one"}, {"select", "Keep it"}, {"browse", "Back, the sound as it was"}},
      /* Clip */ {{"knobs", "Start, length and repeats"}, {"double", "Twice as long, with its notes"}, {"quantize", "Notes onto the grid"}},
      /* Vol */ {{"pads", "A column is a track: press a height"}, {"knobs", "Levels, finer"}, {"mute", "Upper buttons mute"}, {"vol", "Back"}},
      /* Pan */ {{"knobs", "Left and right for every track"}, {"pan", "Again: the sends"}},
      /* Scales */ {{"knobs", "Key, scale, layout, chords"}, {"pads", "Try it at once"}, {"scales", "Back"}},
      /* Repeat */ {{"sc", "The speed"}, {"knobs", "Pattern, octaves, length and more"}, {"pads", "Hold a chord"}, {"repeat", "Off"}},
      /* Quantize */ {{"knobs", "Grid, amount and swing"}, {"quantize", "Let go: back"}},
      /* User */ {{"knobs", "Click a knob in Fortuan, then move a control"}, {"user", "Off"}},
      /* Loop */ {{"pads", "One pad is a bar: press the first"}, {"pads", "Hold it and press the last"}, {"play", "Shift + Play: loop on or off"}},
      /* Metro */ {{"encT", "Metronome held: how loud"}, {"metro", "On or off, Shift: count-in"}, {"tap", "Tap the tempo"}},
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
