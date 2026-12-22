# Mix check windows and fair compare

Every window of the old app is there under its own name, menu entry and command. Code: `native/app/rest/`.

| Window | Command | What it shows |
|---|---|---|
| Check my mix | `ni.mixCheck` | everything below as one sorted list, with Show me and a fix as one undo step |
| Gain staging | `ni.gainStaging` | tracks too hot into a device, too quiet or too low at the fader, the master |
| Mono loss | `ni.monoLoss` | per track and band what mono takes away, and pairs that cancel; Hear in mono |
| High-pass hints | `ni.hpHints` | low ends nobody needs, a cut per track |
| Level journey | `ni.levelJourney` | the level after each device of a track |
| Kick and bass lab | `ni.kickBass` | the kick's pitch curve against the bass's notes, one bar |
| Frequency map | `ni.freqMap` | which track owns which band, over time |
| Why is this clipping? | `ni.clipExplain` | what adds up at one peak |
| Clashes, Fit to headroom | `mix.clash`, `mix.mfit` | parts of the list with a window of their own |

## One measuring pass
- `MixStore` (mixstore.h) is the only place that measures. One pass of the engine (`bounce` with `"measure"`,
  `native/dsp/al_mixmeasure.h`) reads level, loudness and spectrum of all tracks, before and after every device.
- It starts only when a window or the assistant asks, never while something plays, records or was just edited, on a
  low-priority thread, and gives up at once when somebody presses Play. An open window at rest costs no frames.
- It never runs beside the playing song, because the two would share the VST3 plug-ins.

## Fair compare (`fair.cpp`)
- Alt + click on an effect's on/off (device or Mixer slot) switches it off and lifts or lowers the track by the level the
  effect was adding. Alt + click or a plain click switches it on again and drops the match. `fx.fairOff` ends it.
- Standing still the track is measured apart over the loop or 8 bars. While the song plays, the engine listens to that one
  device in the playing song (`devwatch`, `Chain::watch`) for 2 to 8 seconds, and the song plays on.
- The match is `Song::fair`: only `sceneJsonLive`, `autoListJson({live})` and `vcaGain` (live fader moves) use it. It is
  not in the file, exports or undo.

Test: `fortuan_native_mix_test --out DIR [--engine]`.
