# The sound rules for a new device

Every new effect and instrument passes these before it is handed over (Ilja, 25 Dec 2026: "make sure the quality of everything that sounds is world class"). One command measures all its presets and prints one table:

    ninja -C BUILD sound_gate            (BUILD: cmake -S native -B BUILD -G Ninja -DCMAKE_BUILD_TYPE=Release)
    BUILD/sound_gate native/app/devices/catalog.json TYPE [TYPE ...] [--quick] [--not fold,...]

It reads the dials and presets from `catalog.json`, so the device must be in the catalog and in the engine's registry. A `!` stands behind a value past its limit; the name at the end of a line is the dial that clicks. The limits and what each column means are at the top of `tools/native-lab/sound_gate.cpp`.

- `fold` (what the device adds that is no harmonic of the tone) says nothing about a device that moves time or pitch, a reverb or a chorus: leave it out with `--not fold`, and look at the device's own nonlinear part alone.
- `loud` is only a warning. The presets' levels are set by `tools/native-lab/fx_preset_loudness.py`.
- `rest` needs a tail that dies away. A device that is meant to go on for ever (Freeze) says so in its pull request.
- `ms` is measured with nothing else running, at 48 kHz in blocks of 128.
- `block`: the notes end on the same frame at every block size (repaired 25 Dec 2026). Values around -30 dB for an instrument from before that came from the test, not from the instrument.
- It measures, it does not listen. Render the presets with music as well, and look at the spectrum.

What the table cannot see: whether it sounds good, zipper noise under a slow dial, how a device follows the song's position. Check those apart.

## The song's notes in a device

`native/engine/core/song_notes.h` gives a device the notes it may use at a beat: the song's key, an own scale, the chord lane, or the notes of a track. To use it: add the type to `songNotesFx` in `native/model/scene.h`, give it the choices `src`, `root`, `scale` and `srcT` in the catalog as Keystone has them, call `read()` when the settings arrive and `at(beat)` while it plays.
