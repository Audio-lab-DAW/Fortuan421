// Fortuan Native: the menu bar. ONE list for the Mac's menu bar and the Windows menu (Alt): File, Edit, Create, Track, Clip,
// Transport, Mix, View, Window, Help, laid out like other DAWs. Every line is a command of the registry (its id), or one of
// the few fixed Commands that need the focused field (Undo, Copy, Save...). The menus only show commands: a key is never
// set here (ease/keys.cpp), and the item shows the key its command has now.
//
// Adding a command to the menu bar = ONE line in kBar, in the menu where a musician would look for it.
// With no song open an item is grey, unless worksWithout() in core/no_song.cpp lists its command.
// tests/ease_test.cpp checks that every id exists, and docs/menu-bar.md is written from this list (--menus).
#include <algorithm>

#include "core/app_core.h"
#include "core/live_parts.h"
#include <functional>

namespace fn {

namespace {

enum class Row : uint8_t { Menu, Item, Fixed, Sub, End, Line };
struct BarLine {
  Row row;
  const char* title = nullptr;
  const char* id = nullptr;       // Item: the registry command
  Command cmd = Command::None;    // Fixed
  Key key = Key::Unknown;         // Fixed: the key of a fresh install (the registry's key replaces it in menusNow)
  bool shift = false;
};
constexpr BarLine menu(const char* t) { return {Row::Menu, t}; }
constexpr BarLine item(const char* t, const char* id) { return {Row::Item, t, id}; }
constexpr BarLine fixed(const char* t, Command c, Key k = Key::Unknown, bool shift = false) { return {Row::Fixed, t, nullptr, c, k, shift}; }
constexpr BarLine sub(const char* t) { return {Row::Sub, t}; }  // a submenu, up to the next end()
constexpr BarLine end() { return {Row::End}; }
constexpr BarLine line() { return {Row::Line}; }

const BarLine kBar[] = {
    // ---------------------------------------------------------------- File: the song as a file
    menu("File"),
    item("New Song", "project.newDefault"),
    item("New Project…", "project.new"),
    item("Start Me a Loop", "project.startLoop"),
    fixed("Start Screen…", Command::StartScreen, Key::N),
    fixed("Open…", Command::OpenFile, Key::O),
    item("Open a Backup…", "project.openBackup"),
    fixed("Unsaved Songs…", Command::BringBack),
    item("Close Song", "project.close"),
    line(),
    fixed("Save", Command::Save, Key::S),
    fixed("Save As…", Command::SaveAs, Key::S, true),
    item("Save a Copy…", "project.saveCopy"),
    fixed("Save as Template…", Command::SaveTemplate),
    line(),
    sub("Import"),
    fixed("Audio File at the Playhead…", Command::ImportAudio),
    item("MIDI File…", "file.importMidi"),
    item("DAWproject (Bitwig, Studio One, Cubase)…", "file.importDawproject"),
    item("Projects from the Old Fortuan App", "file.importElectron"),
    end(),
    sub("Export"),
    fixed("Export…", Command::Export, Key::R, true),
    item("Export Again (the Next Version)", "file.exportAgain"),
    line(),
    item("Quick Mixdown", "file.quickMix"),
    item("Quick Stems", "file.quickStems"),
    item("Stems…", "file.exportStems"),
    item("Stems, One File per Track…", "file.exportStemsOnly"),
    item("Stems by Group…", "export.groupStems"),
    line(),
    item("MIDI (Selected Clip, or the Whole Song)", "project.exportMidi"),
    item("Selected Track as a MIDI File", "track.exportMidi"),
    item("DAWproject (Bitwig, Studio One, Cubase)…", "file.exportDawproject"),
    item("Send Bundle and Notes per Bar", "file.bundle"),
    line(),
    item("Mastering Page (Album Sequence)…", "album.page"),
    item("Export the Album…", "album.export"),
    line(),
    item("Export Settings…", "settings.export"),
    item("Sign the Files I Save", "share.sign"),
    end(),
    line(),
    fixed("Time Machine…", Command::TimeMachine, Key::H, true),
    item("Keep This Version Now", "project.snapshot"),
    line(),
    sub("Song"),
    item("Song Info…", "project.songInfo"),
    item("Rename the Song…", "project.rename"),
    item("Duplicate the Song in a New Tab", "project.duplicate"),
    line(),
    item("Collect All Samples", "project.collectSamples"),
    item("Find Missing Samples…", "project.missingSamples"),
    item("Check File…", "project.checkFile"),
    end(),
    sub("Sample Folders"),
    item("Add a Sample Folder…", "smp.addFolder"),
    item("Look for New Samples", "smp.rescan"),
    end(),
    line(),
    fixed("Settings…", Command::Settings, Key::Comma),  // the Mac shows it in the app's own menu, where Mac apps have it

    // ---------------------------------------------------------------- Edit: undo, the clipboard, time, tools
    menu("Edit"),
    fixed("Undo", Command::Undo, Key::Z),
    fixed("Redo", Command::Redo, Key::Z, true),
    item("Do That Again", "edit.again"),
    item("Undo History…", "edit.undoHistory"),
    line(),
    fixed("Cut", Command::Cut, Key::X),
    fixed("Copy", Command::Copy, Key::C),
    fixed("Paste", Command::Paste, Key::V),
    item("Paste as Audio", "edit.pasteAudio"),
    fixed("Duplicate", Command::Duplicate, Key::D),
    fixed("Delete", Command::Delete),
    fixed("Select All", Command::SelectAll, Key::A),
    item("Rename", "edit.rename"),
    item("Deactivate (Mute) the Selection", "edit.deactivate"),
    line(),
    fixed("Split", Command::SplitAtPlayhead, Key::E),
    sub("Chop into Equal Pieces"),
    item("2 Pieces", "clip.chop2"),
    item("3 Pieces", "clip.chop3"),
    item("4 Pieces", "clip.chop4"),
    item("6 Pieces", "clip.chop6"),
    item("8 Pieces", "clip.chop8"),
    item("16 Pieces", "clip.chop16"),
    end(),
    fixed("Join Clips and Fill the Gaps", Command::Glue, Key::J),
    item("Bounce", "edit.bounce"),
    line(),
    item("Song Key…", "song.key"),
    sub("Time"),
    item("Insert Silence (as Long as the Range)", "time.insert"),
    item("Delete Time (the Range, Closing the Gap)", "time.delete"),
    item("Duplicate Time (the Range, on Every Track)", "time.duplicate"),
    item("Cut Time", "time.cut"),
    item("Copy Time", "time.copy"),
    item("Paste Time", "time.paste"),
    line(),
    item("Insert an Empty Bar at the Playhead", "arr.insertBars"),
    item("Insert Several Bars at the Playhead…", "arr.insertSeveral"),
    end(),
    sub("Range"),
    item("Loop the Range or the Selected Clips", "time.loop"),
    item("Mute or Unmute Inside the Range", "range.mute"),
    item("Split Clips at the Range's Edges", "range.split"),
    item("Crop the Clips to the Range", "clip.crop"),
    item("Select What Is in the Loop", "loop.select"),
    end(),
    sub("Snap"),
    item("Snap", "snap.toggle"),
    item("Next Snap Step", "snap.next"),
    item("Snap and Grid…", "snap.menu"),
    line(),
    item("Narrower Grid", "grid.narrow"),
    item("Wider Grid", "grid.widen"),
    item("Triplet Grid", "grid.triplet"),
    item("Adaptive Grid", "grid.adaptive"),
    end(),
    sub("Tools"),
    item("Mouse Tools: Left and Right Button…", "tools.menu"),
    item("Pointer Tool", "tool.pointer"),
    item("Draw Tool (Pencil)", "tool.pencil"),
    item("Eraser Tool", "tool.eraser"),
    item("Fade Tool", "tool.fade"),
    item("Marquee Tool (Time Range)", "tool.range"),
    item("Lasso Tool", "tool.lasso"),
    item("Scissors Tool", "tool.scissors"),
    item("Listen Tool", "tool.listen"),
    item("Warp Tool", "wz.tool"),
    item("Pitch Tool", "cpt.tool"),
    end(),
    line(),
    item("MIDI Learn", "ctl.learn"),
    sub("Controllers and MIDI"),
    item("Controllers and MIDI Mappings…", "ctl.mappings"),
    item("Stop All Controllers", "ctl.stopAll"),
    line(),
    item("MPE Input", "midi.mpe"),
    item("Pad and Key Pressure", "midi.pressure"),
    end(),

    // ---------------------------------------------------------------- Create: put something new into the song
    menu("Create"),
    item("New Audio Track", "track.newAudio"),
    item("New Instrument Track", "track.newInstrument"),
    item("New Return Track", "track.newReturn"),
    line(),
    item("Insert Silence…", "time.silence"),
    item("Insert an Empty Bar at the Playhead", "arr.insertBars"),
    item("Insert an Empty MIDI Clip", "clip.newMidi"),
    fixed("Audio File at the Playhead…", Command::ImportAudio),
    line(),
    item("Add a Marker at the Playhead", "arr.marker"),
    item("Add a Section at the Playhead…", "arr.secAdd"),
    item("Add a Tempo Change at the Playhead", "arrange.addTempo"),

    // ---------------------------------------------------------------- Track: make tracks, and what is done to the selected one
    menu("Track"),
    item("New Audio Track", "track.newAudio"),
    item("New Instrument Track", "track.newInstrument"),
    item("New Return Track", "track.newReturn"),
    sub("New Track With"),
    item("Cortex", "inst.cortex.add"),
    item("Filament", "inst.fila.add"),
    item("Lattice", "inst.latt.add"),
    item("Monolith", "inst.mlth.add"),
    item("Proxima Centauri", "inst.acen.add"),
    item("Quasar", "inst.quasar.add"),
    item("Resonant Matter", "inst.rmat.add"),
    item("Starlings", "inst.starl.add"), item("Butterfly", "inst.bfly.add"), item("Throat", "inst.thrt.add"), item("Canvas", "inst.canvs.add"), item("Carousel", "inst.carou.add"), item("Rosetta", "inst.meldo.add"), item("Electrum", "inst.etrum.add"),
    item("Topograph", "inst.topo.add"),
    end(),
    item("Track Presets…", "track.presets"),
    line(),
    item("Duplicate Track", "track.duplicate"),
    item("Rename Track", "track.rename"),
    item("Note on the Track…", "track.note"),
    item("Track Colour…", "track.colour"),
    item("Split Stereo Pan", "track.splitPan"),
    line(),
    item("Group Tracks", "track.group"),
    item("Ungroup", "track.ungroup"),
    item("Fold or Unfold", "track.fold"),
    item("Fold or Unfold Every Group", "track.foldAll"),
    line(),
    item("Mute", "track.mute"),
    item("Solo", "track.solo"),
    item("Solo: Add This Track", "track.soloOther"),
    item("Solo Only This, and Back", "track.soloOnly"),
    item("Clear Every Solo", "track.clearSolos"),
    item("Arm for Recording", "rec.arm"),
    item("Disarm All Tracks", "rec.disarmAll"),
    line(),
    item("Freeze or Unfreeze", "track.freeze"),
    item("Bounce to a New Audio Track", "track.bounce"),
    line(),
    sub("Add Effect"),
    item("Effects Browser", "view.effectsBrowser"),
    item("Plug-in…", "plugins.add"),
    line(),
    item("Black Hole", "fx.blackHole.add"),
    item("Filament", "fx.fila.add"),
    item("Lattice", "fx.latt.add"),
    item("Prism", "fx.prism.add"),
    item("Synapse", "fx.snps.add"),
    item("Tide", "fx.tide.add"),
    item("Abacus", "fx.abac.add"),  // creative devices, group Time
    item("Colibri", "fx.colib.add"),
    item("Bad Signal", "fx.bsig.add"),
    item("Punch Card", "fx.pcard.add"),
    item("Ceiba", "fx.ceiba.add"),  // creative devices, group Ringing and feedback
    item("Crystal Forest", "fx.obsid.add"),
    item("Serpent", "fx.serp.add"),
    item("Throat", "fx.thrt.add"),  // group G5
    line(),
    item("Device from a File…", "device.import"),
    end(),
    sub("Effect Rack"),
    item("Put the Track's Effects in a Rack", "fx.rack"),
    item("Add a Saved Rack", "fx.rackPreset"),
    item("Chains, Devices and Macros…", "fx.rackPanel"),
    end(),
    sub("Similar Sounds"),
    item("Swap for the Next Similar Sound", "similar.next"),
    item("Swap Back to the Previous Similar Sound", "similar.prev"),
    item("Back to the First Sound", "similar.first"),
    item("Keep This as the First Sound", "similar.keep"),
    line(),
    item("Drum Kit: Swap the Selected Pad", "similar.pad.next"),
    item("Drum Kit: Selected Pad One Sound Back", "similar.pad.prev"),
    item("Drum Kit: Selected Pad Back to Its First Sound", "similar.pad.first"),
    item("Drum Kit: Lock the Selected Pad", "similar.pad.lock"),
    end(),
    sub("Automation"),
    item("Automation Mode (Every Track's Lanes)", "auto.mode"),
    item("Show Automation Lanes", "view.automation"),
    item("Show the Automation of the Last Knob Touched", "auto.lastKnob"),
    line(),
    item("Draw over the Range (Fade, Swell, Dip, Hold)", "auto.range"),
    item("Repeat, Stretch, Cut or Copy the Range's Piece", "auto.piece"),
    item("Scale, Tilt or Stretch the Range's Curve", "auto.curve"),
    item("Box around the Selected Dots", "auto.box"),
    item("Random Range of the Selected Dots", "auto.random"),
    item("Simplify (Fewer Dots)", "auto.simplify"),
    line(),
    item("Lock Automation to the Song", "auto.stay"),
    item("Back to Automation", "auto.back"),
    end(),
    line(),
    item("Colour the Tracks with the Theme's Colours", "track.lookColors"),

    // ---------------------------------------------------------------- Clip: the selected clip
    menu("Clip"),
    item("Rename Clip", "clip.rename"),
    item("Note on the Clip…", "clip.note"),
    item("Mute or Unmute Clip", "clip.mute"),
    line(),
    item("Double the Clip", "clip.double"),
    item("Duplicate as Linked Copy", "clip.linkedDup"),
    item("Make Unique (Break the Link)", "clip.unique"),
    item("Join Clips and Fill the Gaps", "clip.glue"),
    item("Tie Clips Together or Untie", "clip.tie"),
    item("Lock or Unlock Clip", "clip.lock"),
    line(),
    item("Quantize (1/16)", "clip.quantize16"),
    item("Extract Groove", "groove.extract"),
    item("Groove Window", "groove.window"),
    item("Make the Tempo Follow This Clip…", "clip.tempoFollow"),
    item("Line Up with the Lead…", "clip.lineUp"),
    item("Create Fade or Crossfade", "clip.fade"),
    item("Delete Fades", "clip.fadesOff"),
    item("Crossfade Selected Clips", "clip.xfade"),
    item("Reverse", "clip.reverse"),
    item("Insert an Empty MIDI Clip", "clip.newMidi"),
    line(),
    sub("Move"),
    item("Later by a Step", "clip.nudge"),
    item("Later by a Bigger Step", "clip.nudgeBig"),
    item("Later by the Finest Step", "clip.nudgeFine"),
    item("To the Track Above", "clip.trackUp"),
    item("To the Track Below", "clip.trackDown"),
    line(),
    item("Rotate Its Content Later", "clip.rotateLater"),
    item("Rotate Its Content Earlier", "clip.rotateEarlier"),
    end(),
    line(),
    sub("Audio"),
    item("Audio Clip Device", "clip.device"),
    item("Spectrum View", "audio.spectral"),
    line(),
    item("Remove Silence…", "clip.stripSilence"),
    item("Slice…", "smp.slice"),
    item("Slice to Drum Pads", "clip.toDrumPads"),
    item("Consolidate…", "clip.consolidate"),
    item("Bounce in Place…", "clip.bounce"),
    line(),
    item("Split into Stems…", "audio.splitStems"),
    item("Sing with Another Voice…", "audio.voiceAi"),
    end(),
    sub("Notes"),
    item("Note Editor", "view.noteEditor"),
    item("Open in the Piano Roll", "view.pianoRoll"),
    line(),
    item("Generate Notes…", "note.generate"),
    item("Sing to Notes…", "note.sing"),
    item("Split into Tracks (by Voice or Drum)…", "clip.splitVoices"),
    item("Chance, Ratchet and Condition…", "note.chance"),
    item("Slide and Pressure…", "note.expr"),
    line(),
    item("Quantize the Notes", "note.quantize"),
    item("Quantize Window…", "note.quantizeWindow"),
    item("Fold: Only the Key's Rows and the Rows That Hold Notes", "note.fold"),
    line(),
    item("Draw Mode", "note.drawMode"),
    item("Mute the Selected Notes", "note.mute"),
    item("Invert the Selection", "note.invert"),
    item("Select the Next Note", "note.selNext"),
    item("Select the Previous Note", "note.selPrev"),
    item("Louder", "note.velUp"),
    item("Softer", "note.velDown"),
    end(),
    sub("Step Sequencer"),
    item("New Step Sequencer Clip", "clip.newSteps"),
    item("Edit the Steps", "clip.editSteps"),
    item("Make Step Sequencer Clip", "clip.toSteps"),
    item("Make Normal MIDI Clip", "clip.toNotes"),
    end(),
    sub("Clip Launcher"),
    item("Clip Launcher…", "ses.panel"),
    item("Back to Arrangement", "ses.back"),
    item("Stop All Clips", "ses.stopAll"),
    item("Record to Arrangement", "ses.record"),
    line(),
    item("Scenes from the Sections", "ses.fromSections"),
    item("Capture the Selection as a Scene", "ses.capture"),
    item("Lay Out All Scenes as a Song", "ses.layOut"),
    end(),

    // ---------------------------------------------------------------- Transport: playing, looping, recording, moving in the song
    menu("Transport"),
    item("Play or Stop", "transport.play"),
    item("Play On from Where It Stopped", "transport.continue"),
    item("Stop", "transport.stop"),
    item("Record", "transport.record"),
    line(),
    item("Go to Start", "transport.home"),
    item("Go to Bar…", "transport.goToBar"),
    item("Next Section or Marker", "transport.nextMark"),
    item("Previous Section or Marker", "transport.prevMark"),
    item("Next Section", "arr.secNext"),
    item("Previous Section", "arr.secPrev"),
    item("List of Sections, Markers and Kept Loops…", "arr.places"),
    item("Next Hit, Clip Edge or Marker", "nav.hitNext"),
    item("Previous Hit, Clip Edge or Marker", "nav.hitPrev"),
    line(),
    sub("Live"),
    item("Live", "live.on"),
    line(),
    item("Next Part", "live.next"),
    item("Previous Part", "live.prev"),
    item("Stay in This Part", "live.cancel"),
    line(),
    item("Set List…", "set.list"),
    item("Next Song of the Set", "set.next"),
    item("Previous Song of the Set", "set.prev"),
    line(),
    item("Hold the Selected Track in Its Part", "live.hold"),
    item("Let Go of Every Held Track", "live.release"),
    line(),
    item("Copy This Part Beside the Song", "live.copy"),
    item("New Part of 4 Bars", "live.new.4"),
    item("New Part of 8 Bars", "live.new.8"),
    item("New Part of 16 Bars", "live.new.16"),
    end(),
    item("Cycle (Loop)", "transport.loop"),
    item("Loop the Selection", "loop.selection"),
    item("Loop the Section at the Playhead", "arr.secLoop"),
    item("Loop Selected Section", "arr.secLoopSel"),
    item("Keep Loop…", "loop.keep"),
    item("Skip the Loop Range When Playing", "arrange.skip"),
    line(),
    item("Metronome", "transport.metronome"),
    item("Count-in", "transport.countIn"),
    item("Tap Tempo", "transport.tapTempo"),
    line(),
    sub("Recording"),
    item("Punch In and Out", "rec.punch"),
    item("Fixed Length Recording", "rec.fixed"),
    item("Quantize Notes While Recording", "rec.quantize"),
    item("Loop Recording of Notes: Take Lanes or One Take", "rec.midiTakes"),
    line(),
    item("Record Computer Audio", "rec.computer"),
    item("Song Plays While Recording Computer Audio", "rec.computerSong"),
    line(),
    item("Record Settings…", "rec.menu"),
    end(),
    sub("Capture"),
    item("Capture What You Just Played", "transport.capture"),
    item("Keep What Was Just Played or Sung (Audio)", "rec.keepPlayed"),
    item("Capture Panel", "capture.window"),
    item("Capture History", "capture.history"),
    item("Capture Settings…", "capture.menu"),
    item("Forget the Notes Played So Far", "capture.forget"),
    end(),
    sub("Sections, Markers and Tempo"),
    item("Add a Marker at the Playhead", "arr.marker"),
    item("Add a Section at the Playhead…", "arr.secAdd"),
    item("Rename the Section at the Playhead…", "arr.secRename"),
    item("Rename Selected Section…", "arr.secRenameSel"),
    item("Duplicate the Section at the Playhead", "arr.secDup"),
    item("Delete the Section and Close the Gap", "arr.secDelete"),
    line(),
    item("Add a Tempo Change at the Playhead", "arrange.addTempo"),
    item("Phrases and DJ Check", "arr.phrases"),
    item("Build Designer…", "arr.build"),
    end(),
    line(),
    item("MIDI Clock and Time Code…", "midi.sync"),
    item("Stop All Sound (Panic)", "transport.panic"),
    item("Restart the Audio Engine", "audio.restart"),

    // ---------------------------------------------------------------- Mix: the Mixer, checks, references
    menu("Mix"),
    item("Mixer", "view.mixer"),
    item("Customise the Mixer's Channels…", "mixer.customise"),
    item("Performance Impact", "mixer.impact"),
    line(),
    item("Mix Snapshots", "mix.snaps"),
    item("VCA Faders", "mix.vca"),
    item("Routing Map", "mix.routing"),
    line(),
    item("Check My Mix", "ni.mixCheck"),
    sub("Checks"),
    item("Gain Staging", "ni.gainStaging"),
    item("Clashes Between Tracks", "ni.clashes"),
    item("Mono Loss Map", "ni.monoLoss"),
    item("High-pass Hints", "ni.hpHints"),
    item("Level Journey of the Selected Track", "ni.levelJourney"),
    item("Frequency Map of the Whole Song", "ni.freqMap"),
    item("Kick and Bass Lab", "ni.kickBass"),
    line(),
    item("Why Is This Clipping?", "ni.clipExplain"),
    item("Where It Clipped…", "mix.whereClipped"),
    item("Clear the Clip Log", "mix.clearClips"),
    item("Fit to Headroom", "mix.mfit"),
    end(),
    sub("Reference"),
    item("Reference Tracks…", "ref.panel"),
    item("Load a Reference Song…", "ref.add"),
    item("Remove the Reference", "ref.remove"),
    line(),
    item("Flip Between Mix and Reference", "ref.flip"),
    item("Next Listening Mode", "ref.mode"),
    item("Thin Line in the Map", "ref.line"),
    item("Loop the Loudest 8 Bars", "ref.loopLoud"),
    end(),
    item("Difference: Only What the Last Effect Changes", "fx.difference"),
    sub("Fair Compare"),
    item("The Track's Last Effect Off and On", "fx.fair"),
    item("End Fair Compare", "fx.fairOff"),
    end(),
    line(),
    item("Master Loudness", "view.loudness"),
    item("Spectrum Overlay", "view.spectrum"),
    item("Spectrum Overlay of the Selected Track", "view.spectrumOverlay"),
    item("Visualizer", "view.visualizer"),
    line(),
    item("Headroom Guard", "mix.guardToggle"),
    item("Headroom Guard: Reset to 0 dB", "mix.guardReset"),
    item("Reduced Latency When Monitoring", "mx.dualPath"),
    sub("Channel Delay"),
    item("Selected Channel Earlier (1 ms)", "lt.nudgeEarly"),
    item("Selected Channel Later (1 ms)", "lt.nudgeLate"),
    item("Reset for the Selected Channel", "lt.nudgeReset"),
    end(),
    sub("Sound Quality"),
    item("High Quality Everywhere in This Song", "sq.cleanAll"),
    item("High Quality Off Everywhere in This Song", "sq.classicAll"),
    end(),

    // ---------------------------------------------------------------- View: what the main window shows, and how it looks
    menu("View"),
    fixed("Arrangement", Command::ShowArrangement),
    item("Clips View", "view.clips"),
    item("Live View", "view.live"),
    item("Mixer", "view.mixer"),
    item("Devices", "view.devices"),
    item("Note Editor", "view.noteEditor"),
    item("Map", "view.map"),
    item("Browser", "view.browser"),
    item("Presets", "view.presets"),
    item("Favourites", "view.favourites"),
    item("Samples", "view.samples"),
    item("Stash", "view.stash"),
    item("Search in the Browser", "browser.search"),
    item("Instrument Browser", "view.instrumentBrowser"),
    item("Keyboard Piano", "view.keyboard"),
    item("Play Notes with the Computer Keyboard", "keyboard.play"),
    line(),
    sub("Show"),
    item("Automation Lanes", "view.automation"),
    item("Chord Lane", "view.chordLane"),
    item("Sections and Markers", "view.sections"),
    item("Tempo and Time Signature Lane", "view.tempoLane"),
    item("Song Overview", "view.overview"),
    item("Song Picture in the Map", "view.mapOverview"),
    item("Hide the Map", "view.mapHide"),
    line(),
    item("Energy Arc", "ni.energyArc"),
    item("Draw Your Energy Line", "ni.drawArc"),
    item("Harmonic Ruler", "ni.harmonicRuler"),
    item("MIDI In / Out Display", "view.midiio"),
    end(),
    sub("Track Headers"),
    item("Picture", "hdr.picture"),
    item("Volume", "hdr.volume"),
    item("Pan", "hdr.pan"),
    item("Button Row", "hdr.buttons"),
    line(),
    item("Arrange the Parts of Every Track…", "hdr.window"),
    item("Back to the Default Layout", "hdr.reset"),
    end(),
    sub("Zoom"),
    item("Zoom to the Selection", "view.zoomSel"),
    item("Zoom Back", "view.zoomBack"),
    item("Fit the Song's Width", "view.fitWidth"),
    item("Fit All Tracks in the Height", "view.fitHeight"),
    line(),
    item("Zoom In on Time", "view.zoomTimeIn"),
    item("Zoom Out on Time", "view.zoomTimeOut"),
    item("Taller Tracks", "track.taller"),
    item("Lower Tracks", "track.lower"),
    end(),
    sub("Screens"),
    item("Screen 1", "view.screen1"),
    item("Screen 2", "view.screen2"),
    item("Screen 3", "view.screen3"),
    item("Screen 4", "view.screen4"),
    item("Screen 5", "view.screen5"),
    item("Screen 6", "view.screen6"),
    item("Screen 7", "view.screen7"),
    item("Screen 8", "view.screen8"),
    item("Screen 9", "view.screen9"),
    line(),
    item("Keep, Name or Remove a Screen…", "view.screens"),
    end(),
    item("Follow the Playhead", "view.follow"),
    item("Auto Track Zoom", "view.autozoom"),
    line(),
    item("Focus", "view.focus"),
    item("Night", "view.night"),
    item("Light Mode", "view.lightMode"),
    sub("Theme"),
    fixed("Next Theme", Command::NextTheme),
    item("Choose a Theme…", "view.themePick"),
    line(),
    item("Save My Look as a Theme File", "theme.saveFile"),
    item("Open a Theme File", "theme.openFile"),
    end(),
    line(),
    fixed("Bigger Interface", Command::ZoomIn, Key::Plus),
    fixed("Smaller Interface", Command::ZoomOut, Key::Minus),
    fixed("Actual Size", Command::ZoomReset, Key::Num0),
    fixed("Full Screen", Command::FullScreen),
    line(),
    sub("Customise"),
    item("Customise the Buttons…", "view.controls"),
    item("Customise Transport Bar", "view.moveButtons"),
    item("Bring All Buttons Back", "view.controlsReset"),
    line(),
    item("Save My Customisations as One File", "customise.save"),
    item("Open a Customisations File", "customise.open"),
    item("Reset My Customisations…", "customise.reset"),
    item("Bring My Customisations Back", "customise.bringBack"),
    end(),
    fixed("Command Palette…", Command::Palette, Key::K),

    // ---------------------------------------------------------------- Window: the floating windows
    menu("Window"),
    item("Close All Floating Windows", "view.closeWindows"),
    item("Next Song Tab", "project.nextTab"),
    line(),
    item("Push", "view.push"),
    item("Live Setup for the Push", "push.liveSetup"),
    item("Push Editor", "ctl.pushEditor"),
    item("Chord Match", "view.chordMemory"),
    item("Chord Match on the Push Pads", "ctl.chordMatchPush"),
    item("Chord Match Presets", "browser.chords"),
    item("Hint the Next Chords", "chordMatch.hints"),
    item("Chord Track and Progressions…", "chord.track"),
    line(),
    item("Sample Browser…", "smp.panel"),
    item("Sampler Zones and Round Robin…", "smp.zones"),
    item("Plug-ins…", "plugins.list"),
    item("Cortex Models…", "inst.cortex.models"),
    item("Tempo Orbit", "view.tempoOrbit"),
    item("OSC Remote Control…", "osc.panel"),
    line(),
    item("Notifications…", "view.notifications"),
    item("Workshop: Every Setting by Its Id", "view.workshop"),
    item("Workshop: Commands, Macros and My Toolbar", "view.commandsTab"),
    item("What Is Changed", "view.whatIsChanged"),

    // ---------------------------------------------------------------- Help: learning, the performance test, repairs
    menu("Help"),
    item("Tutorials…", "help.lessons"),
    item("Look Around", "help.tour"),
    item("Point at Things", "help.tutorial"),
    item("Tips…", "help.tips"),
    item("Learn the Push…", "push.learn"),
    item("Assistant", "help.assistant"),
    line(),
    item("Key Sheet (Every Shortcut at a Glance)", "help.keySheet"),
    item("Keyboard Shortcuts…", "help.shortcuts"),
    item("What Is New", "help.whatsNew"),
    line(),
    fixed("Run the Performance Test…", Command::Benchmark),
    sub("Performance"),
    fixed("Performance…", Command::Performance),
    item("Performance Settings…", "settings.performance"),
    line(),
    item("Performance Test, Light Only…", "help.benchmarkLight"),
    fixed("Performance Test with an Instruments Trace…", Command::BenchmarkTrace),
    item("Stop the Performance Test", "help.benchmarkStop"),
    line(),
    fixed("Show Frame Rate", Command::ToggleHud),
    item("CPU and Frame Box", "view.cpu"),
    item("CPU per Track and Device", "view.cpuPer"),
    line(),
    item("Extra Light", "xlt.toggle"),
    item("Lightest: Half Resolution", "bma.half"),
    end(),
    line(),
    fixed("Check for Updates…", Command::CheckUpdates),
    item("Revert to Older Version…", "help.revert"),
    sub("Sound Card"),
    item("Interface and DAC…", "settings.audio"),
    item("Look for Sound Cards Again", "audio.refresh"),
    item("Use the Recommended Sound Card Settings", "audio.recommended"),
    item("Test Tone", "audio.tone"),
    item("Test the Input", "audio.testInput"),
    item("Measure the Recording Delay", "audio.measure"),
    end(),
    sub("Repair"),
    item("Show the Settings Folder", "help.showFolder"),
    item("Search Settings…", "edit.settingsSearch"),
    item("Settings Backups…", "settings.backups"),
    item("Back Up Every Setting Now", "settings.backupNow"),
    line(),
    item("Look for New Plug-ins", "plugins.scan"),
    item("Restart Fortuan", "app.restart"),
    item("Restart in Safe Mode…", "help.safeMode"),
    item("Reset Every Setting…", "help.resetAll"),
    end(),
};

// the registry's command behind a fixed Command ("" = it has none: the clipboard keys are the focused field's)
const char* fixedId(Command c) {
  switch (c) {
    case Command::OpenFile: return "file.open";
    case Command::Settings: return "app.settings";
    case Command::Palette: return "app.palette";
    case Command::StartScreen: return "file.start";
    case Command::TimeMachine: return "project.timeMachine";
    case Command::Save: return "project.save";
    case Command::SaveAs: return "file.saveAs";
    case Command::Export: return "file.export";
    case Command::ImportAudio: return "arr.placeAudio";
    case Command::Undo: return "edit.undo";
    case Command::Redo: return "edit.redo";
    case Command::Duplicate: return "clip.duplicate";
    case Command::SplitAtPlayhead: return "clip.split";
    case Command::Glue: return "clip.glue";
    case Command::ToggleHud: return "view.hud";
    case Command::ShowArrangement: return "view.arrangement";
    case Command::NextTheme: return "view.themeNext";
    case Command::ZoomIn: return "view.zoomIn";
    case Command::ZoomOut: return "view.zoomOut";
    case Command::ZoomReset: return "view.zoomReset";
    case Command::FullScreen: return "view.fullScreen";
    case Command::BringBack: return "project.openAutosave";
    case Command::SaveTemplate: return "project.saveTemplate";
    case Command::Performance: return "view.performance";
    case Command::Benchmark: return "help.benchmark";
    case Command::BenchmarkTrace: return "help.benchmarkTrace";
    case Command::CheckUpdates: return "help.checkUpdates";
    case Command::About: return "app.about";
    default: return nullptr;  // cut, copy, paste, select all, delete: fixed keys
  }
}

void eachItem(const std::vector<MenuItem>& items, std::vector<MenuItem>& out) {
  for (const MenuItem& it : items) {
    if (!it.sub.empty()) eachItem(it.sub, out);
    else if (!it.title.empty()) out.push_back(it);
  }
}

// kBar without the lines of the live parts while they are put away (core/live_parts.h): the Clip Launcher submenu, Clips View
// and Live View. The lines themselves stay in kBar.
const std::vector<BarLine>& barLines() {
  static const std::vector<BarLine> lines = [] {
    std::vector<BarLine> v;
    bool skip = false;
    for (const BarLine& l : kBar) {
      if (!liveParts) {
        if (l.row == Row::Sub && std::string(l.title) == "Clip Launcher") { skip = true; continue; }
        if (skip) { skip = l.row != Row::End; continue; }
        if (l.row == Row::Item && (std::string(l.id) == "view.clips" || std::string(l.id) == "view.live")) continue;
      }
      v.push_back(l);
    }
    return v;
  }();
  return lines;
}

}  // namespace

const std::vector<std::string>& AppCore::menuIds() {
  static const std::vector<std::string> ids = [] {
    std::vector<std::string> v;
    for (const BarLine& l : barLines()) if (l.row == Row::Item) v.push_back(l.id);
    return v;
  }();
  return ids;
}

const char* AppCore::menuCommand(Command c) {
  if (c >= Command::FirstById) {
    const size_t i = (size_t)c - (size_t)Command::FirstById;
    return i < menuIds().size() ? menuIds()[i].c_str() : nullptr;
  }
  return fixedId(c);
}

bool AppCore::menuChecked(Command c) const {
  const char* id = menuCommand(c);
  const frame::CommandDef* d = id ? fFrame->cmds.find(id) : nullptr;
  return d && (d->checked ? d->checked() : fFrame->cmds.isOpen(id));
}

std::vector<Menu> AppCore::menus() {
  std::vector<Menu> m;
  std::vector<MenuItem>* into = nullptr;  // the menu's items, or the open submenu's
  int n = (int)Command::FirstById;
  for (const BarLine& l : barLines()) switch (l.row) {
      case Row::Menu: m.push_back({l.title, {}}); into = &m.back().items; break;
      case Row::Item: into->push_back({l.title, Command(n++)}); break;
      case Row::Fixed: into->push_back({l.title, l.cmd, l.key, l.shift}); break;
      case Row::Line: into->push_back({""}); break;
      case Row::Sub: into->push_back({l.title}); into = &m.back().items.back().sub; break;
      case Row::End: into = &m.back().items; break;
    }
  return m;
}

std::vector<MenuItem> AppCore::menuItems(const std::vector<Menu>& m) {
  std::vector<MenuItem> out;
  for (const Menu& x : m) eachItem(x.items, out);
  return out;
}

std::vector<Menu> AppCore::menusNow() const {
  std::vector<Menu> m = menus();
  const frame::Registry& R = fFrame->cmds;
  const bool set = R.keySet && R.keySet() != "fortuan";  // the shortcuts of another DAW: Cmd+D can be another command there
  std::function<void(std::vector<MenuItem>&)> fill = [&](std::vector<MenuItem>& items) {
    for (MenuItem& it : items) {
      if (!it.sub.empty()) { fill(it.sub); continue; }
      const char* id = menuCommand(it.cmd);
      const frame::CommandDef* d = id ? R.find(id) : nullptr;
      if (!d) continue;
      it.keyText = R.keysText(id);
      if (std::string(id).rfind("view.screen", 0) == 0 && std::isdigit((unsigned char)id[11])) it.title = d->title;  // it carries the name the user gave it
      // The Mac's menu bar takes a key before the app sees it, so it gets Cmd keys only, and of the commands added by id
      // only keys that mean one thing everywhere (Cmd+B is Bounce in the arrangement and Duplicate in the note editor:
      // the app decides, the menu keeps out of it).
      bool fits = d->key != Key::Unknown && (d->mods & kPrimary) && !(d->mods & ~(kPrimary | kShift | kAlt));
      if (fits && (set || it.cmd >= Command::FirstById))
        fits = d->where.empty() && std::none_of(R.all().begin(), R.all().end(), [&](const frame::CommandDef& o) {
          return &o != d && o.key == d->key && o.mods == d->mods;
        }) && std::none_of(R.second.begin(), R.second.end(), [&](const frame::SecondKey& o) {
          return !o.where.empty() && o.id != d->id && o.key == d->key && o.mods == d->mods;
        });
      it.key = fits ? d->key : Key::Unknown;
      it.shiftShortcut = fits && (d->mods & kShift);
      it.altShortcut = fits && (d->mods & kAlt);
    }
  };
  for (Menu& x : m) fill(x.items);
  return m;
}

bool AppCore::keyUsed(Key key, uint32_t mods) const {
  const frame::Registry& R = fFrame->cmds;
  auto same = [&](const auto& k) { return k.key == key && k.mods == mods; };
  return std::any_of(R.all().begin(), R.all().end(), same) || std::any_of(R.second.begin(), R.second.end(), same) ||
         std::any_of(R.quiet.begin(), R.quiet.end(), same);
}

}  // namespace fn
