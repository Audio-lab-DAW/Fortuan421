# Black Hole: a plain-language guide

Black Hole is an effect that makes long sounds short. A pad or a long reverb tail does not just get cut off: it falls into the hole. It gets quieter, sinks in pitch and darkens, but keeps its texture while it goes. It works only in 421Thalamus, the engine of the app, and sits in the group "Space & time".

(Source of every number below: docs/black-hole-device.md, the contract. The recipes are starting points to tune by ear, not final presets.)

## In Fortuan (the native app, from 1.851)
- The picture shows one hit and what becomes of it. Its 24 bands stand one above the other, low at the foot and high at the top. They stay for **Stable orbit**, then fall towards the dashed horizon: lower, darker and softer. The hole is as large as **Mass**: drag its top up and down.
- Drag the horizon sideways for **Horizon** (with a note value it goes from note to note), the highest band's end for **Tilt**, the ring at the start for **Stable orbit**, the ring in the middle of the fall for **Redshift**.
- The lower part shows how loud it is on the way. Drag the ring on the line for **Plunge** (up and down) and **Edge** (sideways), its end for **Depth**. The points at the foot are off: pull one up for **Capture** (the loop in orbit, sideways its period) or **Radiation** (what comes back). With **Orbits** the first copy of the attack can be dragged for **Gap** and **Fade**.
- Click the words "Black hole" to turn it into a white one: the picture then runs the other way, into the next hit.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. Each hit or note in the sound is a trigger. Black Hole listens for them.
2. After a short moment (Stable orbit) the sound starts to fall: it fades out over a time you set (Horizon).
3. While it falls, you can bend it: lower the pitch (Redshift), spread the tails in time (Tidal), circle them around the stereo picture (Spin), add warm noise (Disk), repeat the fall in a shrinking loop (Orbit), or turn what was swallowed into a quiet ghost (Hawking).
4. A reverb called Space can be added before it, after it, or only on the ghost.

Tip: start with only Mass and Horizon. Add one section at a time.

## What each knob does, in sound terms

**Mass** (the pull)
- Mass: how strongly the sound is pulled in. At 0 nothing falls. Around 60 (default) the tail goes far down. Above 100 the sound starts to fall almost at once.
- Depth: how quiet the tail may get (default -90 dB, so nearly silent).
- Sense: how big a jump in level counts as a new hit. Small = reacts to everything, large = only to loud hits.
- Stable orbit: how long the sound stays whole before it falls (0 to 500 ms).
- Texture: 100 % keeps the inner movement of the sound while it fades. 0 % flattens it, which also removes tremolo and room wash.

**Horizon** (how short)
- Horizon: the length of the fall, 5 ms (a click) to 4 seconds. This is the main "make it shorter" knob. Can follow the tempo with Sync.
- Plunge: the shape of the fade. 0 = smooth exponential, 50 = straight line, 100 = slow start then faster and faster, like real falling.
- Edge: how sharp the very end is.
- Trigger: what starts a fall. Onsets (the sound's own hits), Grid (a steady note value), Sidechain (another track, like a kick, is the black hole), or Both.
- Polarity: Black = falls away. White = the reverse: every hit swells out of nothing and stops dead.

**Freeze**
- Hang: holds the very end of the sound as a quiet hanging grain. At -90 it is off.
- Linger: how long that grain lasts (0.1 to 20 s). The sound "never quite arrives".

**Redshift** (pitch and time)
- Redshift: how far the falling part drops in pitch, up to 36 semitones. It also slows down, as an outside watcher would see it.
- Bend: how late in the fall the pitch starts to drop.
- Dim: makes the falling part darker as it goes.
- Dilate: how much the tail may lag behind. More = longer, slower, stranger tails.
- Blueshift: switch. The fall goes up in pitch instead of down.

**Tidal** (spaghettification)
- Tilt: which part falls first. Positive: highs first. Negative: lows first.
- Stretch: how different the speeds are, from the fastest band to the slowest, in octaves of time.
- Smear: strings the falling part out in time, a soft blur.
- Tear: slightly detunes neighbouring bands against each other for an eerie, thin sound.

**Spin** (stereo)
- Spin: how much the falling part circles in the stereo picture. 0 = off.
- Rate: how fast it circles. Kepler: speeds up as it falls deeper.
- Doppler: one side brighter, the other duller, like something passing.
- Width and Direction: how wide, and left, right or both ways.

**Disk** (the sound itself)
- Grain: how many bands the sound is split into (8 to 256). Fewer is rougher, more is more detailed.
- Heat and Turbulence: add warm shimmer and restless movement.
- Quality: Live has no delay. Deep is smoother but adds a small delay (the app corrects for it).

**Photon ring** (the attack)
- Ring: emphasis of the first moment of each hit.
- Orbits: 0 to 6 quick extra copies of the attack, each fainter. Gap: the time between them. Fade: how much quieter each one is. Glow: a thin high shimmer on the copies.

**Hawking** (the ghost)
- Radiation: brings back a quiet version of what was swallowed (off at -90).
- Temperature: small mass is hotter, so a thinner, brighter ghost.
- Delay: the ghost comes back later (up to 2 s, can follow the tempo).
- To output 2: sends the ghost to a second output, so it can go to its own track.

**Orbit** (the loop)
- Capture: how much of the falling sound is caught in a loop.
- Period: the loop length. Decay: how much quieter each turn is.
- Inspiral: the loop shrinks each turn, so the repeats chirp upward and vanish.

**Space** (the reverb)
- Space: how much reverb. Place: Before (a huge gated space), After (the stabs ring in a huge space), Hawking (only the ghost gets the space).
- Curve: positive = ordinary reverb, from short and dense to long. Negative = reverse reverb that swells and stops.
- Expanse: room size. Light delay: pre-delay. Low and High: shape the tail. Resonance, Drift and Drift rate: colour and slow movement.
- Loop: feeds the reverb back (100 = never ends). Hold freezes the tail. Mute lets it ring out without new input.

**Global**
- Listen: hear All, only the Kept part, or only the Swallowed part. Useful to understand what you are doing.
- Mix and Level: dry/wet and output volume.
- Morph and State B: one knob that moves every knob toward a second set of settings. Best knob to automate.

## Five quick recipes (starting points)

1. **Pad into a stab.** Trigger Onsets. Horizon 150 ms, Plunge 70, Stable orbit 20, Mass 80, Texture 80. A long pad now ends in a short, soft, textured stab.
2. **Reverb tail into the hole.** Put it after a reverb. Horizon 300 ms, Plunge 100, Mass 100, Texture 50. The wash drops away right after each hit and leaves a dry-sounding hit.
3. **Sinking drum tail.** Horizon 400 ms, Redshift 12, Dim 60, Dilate 40. Each hit falls down in pitch and gets dark, like going down a drain.
4. **Kick makes the hole.** Trigger Sidechain with the kick as key, Horizon 1/8 with Sync on, Mass 100. A pad is swallowed on every kick and comes back between kicks.
5. **Ghost in a big room.** Horizon 120 ms, Hawking Radiation -12 dB, Delay 1/4 note, Space 40 %, Place Hawking, Curve 70, Expanse 80. The hit stays dry and short, a faint ghost floats away in a huge space. For a reversed feel try Curve -60.

## If it does not sound right
- Nothing happens: Mass is 0, or Trigger is Grid or Sidechain and no key arrives.
- Too choppy: raise Horizon, lower Sense, or lower Grain.
- Too thin or watery: raise Texture, lower Tear and Smear.
- A tail returns after you stop: check Space Loop, Hold and Freeze Hang.
