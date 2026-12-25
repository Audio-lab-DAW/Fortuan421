# Similar sounds: swap a sound for one that sounds alike

Ilja, 24 Dec 2026: "in the drum rack, let's have a feature that Ableton has where you can have a similar sound swap. So you
press the button and then you can swap all the sounds for similar ones. And let's have that similar swap feature implemented in
the whole DAW."

Code: `native/app/similar/`. Test: `fortuan_native_similar_test` (in native-ui.yml, Linux and Windows).

## What the person sees

| Where | What | How |
| --- | --- | --- |
| A pad of the Drum kit | that pad's sound | the swap box that shows on the pad under the pointer (left of M): click = the next similar sound, its left arrow or Shift-click = the one before. Right-click the pad for the menu. |
| The Drum kit as a whole | every pad that is not locked, in one step | the swap button right of the preset arrows; it has a small arrow on either side (back, on), Ilja, 25 Dec 2026 |
| Any other instrument | its preset | the same button: the next preset that sounds most like what the dials give now |
| Sampler, Emit, Vector Grain | the sample | the same button: a sample of the library of the same kind (hit, loop, long) |
| An audio clip | the clip's file | clip menu, "Swap for a similar sample"; with the Clip tab open and clips selected the commands act on them |
| Everywhere | | Track menu, "Similar Sounds": Next, Previous, Back to the first sound, Keep this one as the first sound, and the four for the selected pad. No key is bound; the person gives them keys in the Keyboard shortcuts window. |

Every menu holds: "Next similar sound", "Previous similar sound", "Back to the first sound: NAME", "Keep this as the first
sound", for a pad "Lock this pad", for the kit "Swap all pads for similar sounds", and "Most similar": ten sounds with how
alike they are in percent, the one in use ticked.

The rules are Ableton Live's (Similar Sample Swapping, Live 11.3 and 12):

- Similar is always measured against the **first sound**, the one that was there when the swapping started, never against the
  sound of the last press. So pressing Next ten times walks away from the first sound in order, and does not wander.
- Previous from the first place gives the first sound back exactly as it was (its own dial settings too).
- A locked pad is left alone by the kit's button. The lock is the pad's `lock: true` and is saved with the song.
- A sound changed by hand (another preset picked, a dial turned, a file dropped) becomes the new first sound at the next press.
- Only the first 2 seconds of a sound are listened to.
- One swap is one undo step, also when it changes 16 pads.
- After a swap the new sound is played once (note 0.3 s, a clip's first 4 s), only while the song stands.
- While the song plays the swap is refused with a small notice: listening needs the engine.

A pad keeps its level, pan, mute, choke group and lock; only what makes the sound changes (`padWith`).

## How it listens

`similar/prints.*`: a **print** is the 34 numbers of the sample library's fingerprint (`smp::analyse`: loudness curve, brightness,
noisiness, pitch strength, 24 band levels...) and the length. `rank()` turns the pool into z-scores, weights them with the
library's own weights (`smp::fingerprintWeights`, so samples and synth sounds are judged the same way) and gives a score 0..1.

`similar/sounds.*` lists what can be swapped in: `padChoices()` (389: every pad of every kit preset, every kick `kp` option,
the Kick designer presets) and `presetChoices(def)` (the presets of an instrument, own presets included). A sound's **key** is a
hash of what makes it sound (`padKey`, `instKey`), so two pads with the same settings share one print and a changed dial is a
new sound.

`similar/listener.*` renders sounds through 421Thalamus in the background (`Engine::bounce` with `background`, the same way the
Browser plays a preset) and makes prints from the audio: up to 16 pads in one kit in one render, instruments side by side
(cores - 2, at most 6). It steps aside when the song plays. No timer and no thread of its own: `engineReady` and `wakeAt` drive
it, and it draws nothing.

`similar/prints.json` is **built into the app**: the prints of the app's own 2,086 sounds, so the first press is instant.
A sound that is not in it (a preset that changed, an own preset, own dial settings) is listened to when it is first needed
and kept in `<settings>/similar.json`.

**When instrument presets or kits change, make the file again** (about 80 s):

    build/fortuan_native_similar_test --out /tmp/sim --prints native/app/similar/prints.json

The test prints how many of the app's sounds are in the file and the CI warns below 97 %. Nothing breaks when it is old; the
first press on such a sound waits for the listening.

Library samples use the print the sample library already made (`smp::Library`); nothing is analysed twice.

## Where a swap is kept

`similar/swap.*`. The swapping of one target (a pad, an instrument, a clip) is a **session**: the first sound (its value, name,
print) and what was seen. Sessions are kept with the song in its view value `similar` (not an undo step), so the first sound is
still known after saving and reopening. A library sample that goes onto a pad or into a clip is brought into the song once per
file (`bufs` in the same value).

## Limits

- Samplers with several zones are refused (which zone is meant?). A Sampler made with "To Sampler" (one zone) works.
- A swapped clip plays the new file from its start at the file's own speed: warp marks, grooves and clip devices of the old
  file do not fit a new one and are dropped. Its length is the shorter of the old length and the new file.
- Plug-ins, Sing Synth, Mouth Kit and Cortex have no button: they cannot be listened to in the background.
- The Browser shows similar samples (Find similar) but has no "similar presets" list yet.
