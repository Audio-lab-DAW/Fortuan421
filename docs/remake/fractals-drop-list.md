# Fractals drop: what remake 3 got wrong, and what remake 4 does instead

Task RMK4, 19 December 2026. Ilja on remake 3: "doesn't even remotely sound like the song", "the bass doesn't sound
like psytrance at all". This is the list he asked for: the song analysed again, compared with remake 3, each point with
what was changed. Everything here was measured on the song file; the script is
`tools/remake/examples/fractals_drop/rebuild4.py`.

## Two new ways of listening that made the difference

1. **The song has the kick and bass alone in bars 33-38.** Their average is a clean kick + bass loop with nothing
   else on it. Sound design is fitted to that, not to a stem from a splitter.
2. **Subtracting that loop from each bar of the drop** (sample-exact; the low end cancels by 27 dB) leaves everything
   else: the acid line, hats, clap, effects. No stem splitter, no smearing. Every note below was read from that.

## The list

| # | In the song (measured) | Remake 3 | Remake 4 |
|---|---|---|---|
| 1 | The bass plays **three notes a beat**, on 16th steps 2, 3 and 4 of every beat (kick, bass, bass, bass). The first one starts 104 ms after the kick, under the kick's tail, and is about 12 dB quieter above 120 Hz. | Two notes a beat. The first note was read as part of the kick. This is the rolling psytrance pattern that was missing. | Three notes a beat, the first at a quarter of the level. |
| 2 | The bass is a **saw** whose filter starts wide open (harmonics past 2 kHz at the note's start) and closes in about 40 ms. Harmonics 2 to 5 sit at -5, -9, -13, -18 dB under the fundamental. | "Nearly a sine" was the reading (2nd harmonic -11 dB, 3rd -23 dB), so the bass came out as a thin pulse with a weak fundamental and fixed notches. | Psy Bass as a plain saw, the filter envelope fitted to the song's note: harmonics 1 to 40 in five slices of the note, 360 native renders, mean error 2.6 dB. |
| 3 | The kick's body holds 48 Hz until 185 ms and then stops; its click is a thin broadband tick. | Pitch curve was right; the click was a 1 kHz knock. | Pitch and level curves measured on the bare loop, click type and sweep start chosen against the first 50 ms. |
| 4 | The mid layer is an **acid line on A1** (partials on multiples of 55.0 Hz) with a resonant filter that moves, plus a short G3. Bars 145-148: one stab on the "and" of beats 1 and 3 (filter near 730 Hz) with an echo. Bars 149-175: a two-beat riff (held note, sweep from about 850 to 300 Hz, G3, sweep). Bars 177-190: a second riff. | A held A-minor chord pad and noise bursts that followed the level. No riff, no filter movement. This is the biggest audible gap after the bass. | Four resonant saw voices on Psy Bass, each at its own filter place, playing the riffs as notes, with a dotted-8th echo and a room. |
| 5 | Hats and clap are quiet. Nothing in bars 145-148; closed hats on 16ths and an open hat on the offbeats from bar 149; the open hat 6 dB louder from bar 161; the clap only just above the hats. | Hats present but levels set by a band fit; clap too present. | Each level set from its own slot and band in the song without the loop. |
| 6 | Breaks: bar 160 one soft kick then no low end; bar 168 a kick on every 16th that fades, then a short roll; bar 176 no low end, then a kick roll that rises from beat 3; bars 191-192 the loop thins out through a high-pass. | Low end faded by level only, no rolls. | The rolls and the high-passed bar are written as notes. |
| 7 | The whole track is tuned to A = 440 for the acid line; the bass itself reads 54.2 Hz, 25 cents under. | Tried to match 54.1 Hz and could not (no fine tune). | A1 at 55.0 Hz for both. The 25 cents on the bass are not matched. |
| 8 | Master: -5.5 LUFS, clipped hard, the same low-end level in every bar. | A limiter, which pumped. | A soft clipper to the song's loudness, so the kick keeps its level in every bar. |
| 9 | The listener score (listen.py) rewarded the thin bass. | 64-68 while it sounded wrong. | Reported only. Judged by level per 16th and band against the song, and by spectrogram pictures side by side. |

## Where remake 4 stands, in numbers

Level per 16th of the beat, song / remake, bars 161-166 (dB): 30-120 Hz -6.9 -7.4 -10.6 -10.7 / -5.5 -5.9 -9.3 -8.9;
6-16 kHz -23.2 -26.2 -17.2 -24.8 / -23.3 -25.2 -16.6 -22.1. Level per bar follows the song within 2 dB in the low end
and the highs over all 48 bars, breaks included. Loudness -5.3 against -5.5 LUFS.

## What is still not the song

- The mids between the notes (400-3000 Hz) are 2 to 4 dB under the song on 16th steps 2 and 4: the song has a haze of
  effects and tails there that is not rebuilt.
- The acid line's filter moves per note, not as freely as in the song (some notes glide in pitch; those are plain notes
  here).
- Bars 177-190: something low changes on beat 4.5 in the song (the loop no longer cancels there). It is not rebuilt.
- The fills in the break bars (tom hits in bar 160, the long low note in bar 168) are left out.
- The remake is nearly mono; the song's acid line and hats are wide.

## Remake 5 (20 December 2026)

Ilja on remake 4: "very good, 8 out of 10", "the main acid synth should sound a little bit more acid".
`tools/remake/examples/fractals_drop/rebuild5.py`:

- The riff plays on the Acid instrument: accents on the "and" of beats 1 and 3 (filter from about 900 down to 350 Hz),
  the G3 tied into the next A1 so the pitch slides down, more resonance and drive.
- Echo and room wetter; hats left and right, acid voices left and right. Side level 18 dB under mid (remake 4: 24,
  the song: 12).
- The mids between the notes are now within 1 to 3 dB of the song on the bass steps in bars 149-175.
- The long low note in the bar 168 break is in. Tom hits for bar 160 were tried and left out.

Still open: the second riff (bars 177-190) is 3 dB thin in the mids, the change on beat 4.5 there, the tom fill of
bar 160, the bass's 25 cents, and the rest of the width.

## Remake 6 (20 December 2026)

Ilja on remake 5: 5 out of 10, "the previous version was much better"; the Acid instrument was not what he meant, and he dropped the remark about the synths.
Remake 4 is the base again. `tools/remake/examples/fractals_drop/rebuild6.py` is `rebuild4.py` with one change:
the long low note under the fill in bar 168 (Psy Bass A1 from beat 3.25, velocity .3). The render equals remake 4 in every other bar (difference under -140 dB).
Low end of bar 168 per half beat, song / remake 6: -8.2 -9.9 -12.0 -14.9 -18.8 -25.8 -25.5 -14.9 / -6.5 -8.6 -10.6 -13.3 -15.8 -23.2 -31.1 -15.5 dB (remake 4 had -38.6 and -45.5 in the gap).

## Remake 7: the part after the drop (20 December 2026)

Ilja: "let's add another part of the song ... as long as it connects to what we have now". Added: bars 193-256.
`tools/remake/examples/fractals_drop/rebuild7.py`; the drop (145-192) is remake 6, checked identical in the render.

What the song does there (each bar against the bare loop of bars 33-38, per band):
- Bridge 193-208: the kick and bass loop goes on, 3 dB down. 193-194 through a low-pass that opens; 200-204 through a
  high-pass that climbs (-7.5, -11.8, -13.6, -18.5, -25.8 dB at 30-60 Hz), 205-206 nearly back, 207 thin, 208 no low end.
  Bars 201-208 are the same build as 137-144.
- Over it an acid line on A1 in 16ths (partials on 54.5 Hz multiples); the strongest partial climbs from about 330 Hz
  (bar 194) over 440 (198) and 500-770 (202) to 770-1100 Hz (206). Crashes at 193 and 201, a small one at 197, hats from 201.
- Next drop 209-256: bars 209-224 play the second riff (as 185-190), breaks at 216 (as 168) and 224 (as 176);
  225-256 play the first riff; breaks at 232 (as 168), 239-240 (low end thins, kick roll as 176), 255-256 (as 191-192).

Result, level per bar and band over bars 193-256, mean difference to the song: 1.8 dB (30-120 Hz), 1.4 (120-400),
1.6 (400-3000), 2.6 (6-16 kHz). Open: the bridge has no noise floor in the highs in 194-200 (song: crash tail and noise,
8 to 24 dB more), the falling tone on the last beat of 208 is missing, the hats play through the break bars
(the song thins them: +5 to +9 dB in 216, 224, 232), the second riff is 3-4 dB low in the mids in 221-224.

## Remake 8: the same music as a tidy project (20 December 2026)

Ilja on remake 7's project: "even though it sounds good, it's a wall of clips ... that's not how people make songs", and
"the whole song is in the red". `tools/remake/examples/fractals_drop/rebuild8.py`:
- 13 tracks instead of 27: the eight filtered copies of kick and bass became one pair, "Kick filter" and "Bass filter",
  each with a Filter in high-pass and one in low-pass whose cutoff is automated (bar 192, the bridge, bar 256).
- Every track is cut into 8-bar clips on the phrases, only where it plays (123 clips of 8 bars instead of 27 clips of 112 bars).
- The clipper's output is 6 dB down: peak -6.3 dBFS, the same tone, 6 dB quieter than the original master.
Checked against remake 7's render: every bar that does not use the filter tracks is identical; the filter bars are within
1 dB per band, except bars 201-204 (up to 3 dB more below 90 Hz: the cutoff now climbs smoothly instead of in steps).
