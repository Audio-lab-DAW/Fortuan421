# Fortuan Native: controllers (stage 12)

Code: `native/app/ctl/`. Test: `build/fortuan_native_ctl_test --out DIR` (ctest `ctl`, ~70 checks + `push-window.png`).

## Parts
- `midi.h`: `MidiSystem` (ports, open, send; messages and hot-plug delivered on the UI thread). Backends:
  `platform/mac/midi_mac.cpp` (Core MIDI, posts to the main queue), `platform/win/midi_win.cpp` (WinMM, posts to a
  message-only window; hot-plug via RegisterDeviceNotification), `ctl/midi_none.cpp` (Linux, web), `VirtualMidi` (tests).
- `hub.h`: devices (input + output paired by name), profile per device (Push 1 Live Port, else generic MIDI),
  plug-and-play for hardware, never for virtual ports (IAC, Network Session, loopMIDI...), per-device switch in Prefs
  `midi.devices`, MIDI learn (`midi.maps`). Timed work asks the window's frame clock for ONE wake (`wakeAt`), no timers.
- `model.h`: `ctl::Model`, everything a controller sees and does in the app. The song layer implements it;
  `EmptyModel` until a song is open; tests use a fake.
- `push1.*`: Push 1. One state machine; `paint()` computes the wanted screen / pads / buttons and sends only what differs.
  Note (in key / chromatic, fourths / thirds / in a row), Drum (kit colours, 4x4), Session (clips, scenes), Mixer
  (Volume: pad meters, master meter on the rate column), device / volume / pan knobs with banks, touch read-out,
  tempo knob = song position (Shift tempo), swing knob = selected track volume, 9th knob, Scales page, Repeat =
  arpeggiator (`arp.*`), tap vs hold on Repeat / Scales / Quantize (`midi.pushHold`), browser on the display
  (Browse, Add Effect, Add Track, Device twice; Select adds + white pad flash), pressure, touch strip, double / triple Play.
- No MIDI clock goes to the Push 1, so its own pulse/blink channels are never used: pulses, blinks, the metronome glow
  and meters are stepped by the app on the frame clock (only while something moves).
- Pads brightness (`midi.padBrightness`) dims ordinary colours; "raw" lights (held pads, flashes, meters, Chord Match)
  keep their shade. Controllers never sleep (the old "Push sleeps after 5 minutes" setting is gone).
- `push_view.*`: the Push window, the sent state cell for cell; clicks go through the hardware path.
- `controllers.*`: AppCore's owner of the hub; commands `ctl.learn` (Cmd/Ctrl+L), `ctl.stopAll`, `ctl.mappings`,
  `view.push`, `midi.pressure`; the Controllers window.

- **MIDI clock and time code** (task NGP8): F8 / FA / FB / FC, F2 song position, F1 quarter frames and the time code
  full frame SysEx go to `MidiSystem::onSync`, never to `onMessage` (controllers and MIDI learn do not see them); Core
  MIDI and WinMM now keep them instead of dropping real-time bytes, and F1 / F2 keep their data bytes. `send()` may be
  called from the clock sender thread: both backends lock their output table.

## Not done yet
- Song wiring (`ctl::Model` over stage 6's song + engine live notes) lands with the arrangement screen.
- Chord Match on the Push, drum step lane, browser pad picture, MCU / HUI / Launchpad / APC profiles, Linux ALSA MIDI.
