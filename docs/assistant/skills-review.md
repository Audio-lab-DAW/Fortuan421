# Review of the assistant's skills (task ASR, Ilja 14 Dec 2026)

Ilja: "let's have Fable check all the skills, do a little bit of its own research based on it, and improve some things that needs
to be improved or needs to change or aren't how it should be." Every skill was run on real song states in a headless browser and its
numbers were measured, the way a producer would check a plug-in. Test: `tools/ui-tests/taskASR.py`. The numbers the skills use
now are in docs/assistant/production-skills.md.

## What was wrong, and what it does now

| # | Skill | Found (measured) | Now |
|---|---|---|---|
| 1 | Mastering | "Master it for house" (target -8 LUFS) landed at -6.4. The stages before the limiter added about 10 dB by themselves: Compressor +2.6 LU at makeup 0, Saturate +8.5 LU at 5 % drive (a default Saturate is +18 LU). The limiter gain loop started from a wrong level and the saturation did the loudness. | Every stage is level matched by measurement (EQ, compressor, Saturate, Imager each end within 1 LU of the mix). Only the limiter adds level, in up to 5 measured passes: -8.2 LUFS for -8, about 0.8 dB of limiting, PLR 7.9 on the test song. The reply says the limiting and the PLR. |
| 2 | Mastering | Saturate at 8 to 15 % drive was far too much on a full mix. | 4 / 8 / 8 % at mix 40 %, turned down until it costs at most about 1 dB of PLR. |
| 3 | Mastering | Clipper was added whenever the mix was quiet (more than 8 dB of gain needed), which is not what a clipper is for. | Only when peaks would go more than 6 dB into the limiter. |
| 4 | Mastering | Before/after was louder = better. | `level match` (tool `master_level_match`) turns the master down to the mix's loudness; `full loudness` puts it back. |
| 5 | Tonal balance | Octave band SUMS were compared to a -4.5 dB/oct line that only holds per Hz. Ideal -4.5 dB/oct noise read "+14 low, -5 high", so every master got a low cut and a high boost. | Density per Hz is compared. The same noise reads -0.5 / +0.1 dB. |
| 6 | Mix check | Tracks were measured THROUGH the master chain (limiter and all), so a mastered song gave wrong track levels. Peaks at 24 kHz missed inter-sample level and the air band. | Tracks without the master chain; mix bus and master at 48 kHz. |
| 7 | Mix check | "Lost track" and balance used integrated loudness, which punishes parts that play rarely (a crash, a fill). | Loud momentary loudness (95th percentile of 400 ms blocks). |
| 8 | Mix check | "Squashed" used a crest rule (under 4 dB anywhere) that flags every sine bass and 808. | Drums and snare under 6 dB, kick under 3.5 dB, and the mix bus by PLR under 8 dB. |
| 9 | Gain staging | Only measured tracks got the offset (a track resting in the window kept its level: balance changed), and hot tracks got their own cut (balance changed again). | One offset on every track, limited so the hottest stays under -3 dBFS. Names level-dependent devices on groups, returns and master. |
| 10 | Balance | One kick-led profile for every genre; moves of 15 dB happened on a wrong role guess. | Vocal-led profile for pop, R&B, rock, acoustic; moves capped at 6 dB, under 1.5 dB skipped, capped ones named. |
| 11 | EQ carving | Dips sat at the band centre, not where the owner's energy is; 24 dB/oct at 28 to 30 Hz on kick and 808 (phase shift and lost weight on low 808s); boosts in the low mids. | Dip at the measured peak, depth by overlap, 12 dB/oct one octave under the fundamental, boosts only above 1 kHz. |
| 12 | Every skill | Questions edited the song: "what is gain staging?", "how do I master a track?", "why sidechain the bass?" all changed devices; some started an analysis. | Questions get an answer (`AIS.ask`, `APX_FAQ`) and change nothing. A mix check starts only on an explicit ask, never from a question, never while playing by the chat's song card. |
| 13 | Glue A/B | Variants differed by up to 2.5 LU, so the loudest one always won. | Each variant is measured and gets its own Gain offset on the group (master: last device's output): Off / A / B / C within 0.1 LU on the test song. `match levels` re-runs it. Removing or keeping restores or keeps the right Gain. |
| 14 | Sidechain and glue | Fixed thresholds (-24, -20) that hit nothing on a quiet group and crushed a hot one. | Threshold from the measured level: the trigger's own peak for ducking (S1, S12, S16, S17), the group's loud level for bus compression (G1, G2, G3, G14). |
| 15 | Glue | Saturation glue (G5) too hot. | Mid 6 %, high 5 % times the amount. |
| 16 | Glue | No use of the new devices (PR 621). | When the Glue Compressor exists, bus glue and the master use it; when the Drum Bus exists, recipe G16 uses it and a drum group's default set is G2 / G3 / G16. The recipes keep task ASG3's device presets (gentle, punch, master, warm); only the threshold follows the measured level. |
| 17 | Drums | Drill had a trap snare (9 and 16). Writing drums could land on a clip of another part. | Snare on beat 3, then beat 4 of bar two; hats in threes. Drums go to a free kit track or a new "Drums N" track, never over a clip. |
| 18 | Chords | "in a jazz style" was read as the key of A. No minor progressions for "minor" asks. A key question wrote chords. | Fixed; key questions answer with the scale's chords. |
| 19 | Chat | The console prompt told the model to call `analyze_mix` for the Song card. | It reads `last_mix_check`; no analysis unless asked. |
| 20 | Drums, report cards | Since the variation maker (task ATB) the drum card's chip "Another variation" made a B version of another clip, and the report card showed an empty "Applied: gain staging". | A bare "another variation" right after a drum groove is the drum skill's next take again; an action that changed nothing gets no card. |

Rule for words: "can you / could you / please ..." is a polite request and acts; what, why, how, should, is, does ... only answer (`AIS.ask`).

## Checked and left as it is
- Loudness meter: a 1 kHz sine at -23 dBFS reads -22.97 / -22.99 LUFS at 24 / 48 kHz.
- Loudness targets per genre, masking detection, role priorities, sound recipes, arrangement shapes, teaching mode, report cards,
  search drawer, settings.
- CPU: no loop, timer, canvas or meter reading was added; everything runs once, on request (docs/perf/cpu-rules.md).
- The sound engine and every device are untouched.

## Needs Ilja's ears (numbers are right, taste is his)
1. The master's Saturate amount (4 / 8 / 8 %) on a real loud song, and whether the Glue Compressor's 1 to 2 dB feels right.
2. Balance profiles, kick-led and vocal-led.
3. The default A/B/C picks for sidechain and for glue, now that they play at the same loudness.
4. The drill groove.
5. The gentler sub-sonic cuts on kick and 808.

## Left open
- The monthly spending stop is one number for all AIs (`settings.stopUsd` in desktop/as-assistant.js). A stop per AI is a shell
  change (new native build), not done here.
- The report card's Amount slider A/B is not level matched in general (the master has `level match`, compare sets are matched).
- Speed: a master takes five to eight offline renders (about 17 s for 8 bars in the test container; faster on a Mac).

# Wave 2 (task ASR2, 14 Dec 2026): ATB, AMK, ARF, ASG3

The 13 skills that were merged while the first review ran (PRs 643 to 646), checked the same way: every skill run on song states in a
headless browser, its numbers measured. Tests: taskATB, taskAMK, taskARF (extended) and taskASR2. All eleven older assistant tests pass.

| # | Skill | Found (measured) | Now |
|---|---|---|---|
| 21 | Transitions, bass lock, variation (ATB) | Other work was taken for these skills and edited the song: "put the chords into bar 9" and "give the kick more impact" built transitions; "the bass clashes with the kick" and "carve the bass to fit the kick" wrote a new bass line; "add some variation to the hat velocities" made a B clip. | The rules only take sentences that ask for the skill. Questions go through `AIS.ask`. |
| 22 | Transitions | The crash was written at the very end of a drum clip that stops on the downbeat, where it never plays. | It goes into the drum clip that plays on the downbeat; when that place is empty it gets a one-bar clip of its own. Checked by rendering bar 9. |
| 23 | Transitions | "bars before" was used as beats for the fill: every fill was one beat long. | Snare roll and stutter half a bar, tom run one bar, or what is asked ("a 2 bar fill", tool `fill_beats`). |
| 24 | Bass lock | The three variants were 5.6 LU apart (loud moments -23.0, -28.2, -22.6 LUFS; the old line -25.2). "Level matched" was length times velocity, not a measurement. | Each variant is rendered alone and brought to the old line's loud moments with a clip Volume dot (velocities only when more than +2.5 dB is needed): all three and the old line within 0.1 LU on the test song. |
| 25 | Bass lock | It replaced the bass line with the key's root, and laid its clip over the old one (muted underneath, still there after "take B"). | The notes are those of the bass line that is there (same notes, new rhythm; bars without a kick keep their old notes). The old clips in the range are swapped out while a variant is on and come back with "hear off": one clip at a time, nothing underneath. Without a bass line: chord track, else key, as before. |
| 26 | Variation | On a drum clip "inversion" and "octave" moved hits to other pads (kicks and snares became toms and percussion). | A drum clip gets drum variations: ghost notes, thinner, turnaround. No hit changes pad. |
| 27 | Variation | A rhythm shift could put two notes of one pitch on each other. | Doubles are dropped, overlaps cut short. |
| 28 | Spaces | "Level-matched by decay" was a formula. | Measured: the mix is rendered dry and with each variant, and what a variant adds is brought to the same level with the return faders (within 1 dB of each other on the test song; it was already close, 0.2 LU). The reply names returns with a reverb or delay that were already there. |
| 29 | Variant sets | A set kept the objects of a song that had been replaced (another project opened); its buttons then changed nothing. "hear B" always went to an older sidechain or glue compare. | Sets of a replaced song are dropped. "hear B" goes to the set of the skill that ran last. |
| 30 | Measured checks (AMK) | Sentences started a render of the whole mix that nobody asked for: "add a ride cymbal" rode the vocal's volume, "add a narrow cut at 300 Hz" and "put a wide reverb on the snare" ran the width check, "translate this" and "make the kick mono" ran the mono check. | Not taken. "widen the pad", "make the lead narrower", "make the kick mono" set that one track's Width (one undo, no measurement). The mono check runs when it is asked for. |
| 31 | Mono fix | "Add harmonics" put Saturate at its own level on the bass: +8.1 LU, +5.8 dB peak, the low end itself +7.4 dB (sine sub). | Drive on the low band only (10 %, mix 50 %), output set by measurement so the low end keeps its level (0.0 dB on the test song); the level above 150 Hz rises about 18 dB, which is the point. The reply says both numbers. |
| 32 | Width staging | Width scales the side signal, so a pad set to 140 % could lose far more in mono than before; snare and vocal tracks were moved to the centre even when panned on purpose. | The loss in mono after widening is computed first (10·log10(1 + g²·side/mid)); nothing is widened past 2 dB. Only kick, sub and bass are always centred; a snare or vocal panned more than 15 % stays. |
| 33 | Vocal chain | The second compressor's threshold came from the raw take, but it hears the first compressor's output. Narrow cuts could land on the sung notes (a held pitch and its harmonics are narrow peaks too). With no vocal track a synth lead got the chain. | Threshold from a render after the first compressor. Peaks within 4 % of harmonics 1 to 8 of the strongest pitch are left alone, cuts at most 4 dB, and the reply says to check each by ear. A vocal track, or the selected track; otherwise it asks. |
| 34 | Rides | Read after the track's devices, but Volume dots act before them (measured: -12 dB on the clip is -1.6 LU after a hard compressor). | Read before the devices; the spread before and after is still reported as heard. |
| 35 | Export check | Nothing about Spotify's -2 dBTP for loud masters. | A note when the master is louder than -14 LUFS and peaks between -2 and -1 dBTP. |
| 36 | Fix-it list (ARF) | Read the mix check the old way: the Gain move skipped tracks resting in the bars heard (balance changes where they come in), "lost" by integrated loudness, "squashed" by crest under 6 dB also for kicks, the dense mix by crest, masking dips at the band centre. | As the reviewed analyser: every source track, loud moments, peak over loud-part RMS (kick 3.5 dB), peak to loudness under 8 dB, the dip at the measured peak of the track that keeps the band. Level-dependent devices on groups and returns are named. |
| 37 | Reference, energy map | "for reference, what is the tempo?" opened the file picker; "add more energy to this track" measured the whole song. | Not taken. |
| 38 | Reference | The master imager could widen the highs to 140 %. | 125 % at most. |
| 39 | Glue (ASG3) | The Drum Bus recipe had no sentence that reached it ("put a drum bus on the drums" got the help text), and "what does the drum bus do?" got the drum grooves text. | Both work; on and off within 0.1 LU. |

## Checked and left as it is (wave 2)
- Glue and drum group compare with the new devices: Off, bus punch, parallel, Drum Bus within 0.1 LU.
- Kick and bass phase: the render is repeatable (three runs, same numbers); thresholds (1 dB to act, 0.25 / 0.5 dB penalty for a nudge) are sound.
- Melodic variations: A, B, C within 1.5 LU of each other by average velocity; left, since an octave up is meant to sound different.
- Platform table against two current write-ups (Dec 2026): Spotify -14 LUFS / -1 dBTP (turns up only as far as peaks allow), Apple Music -16 (the same, never limits), YouTube, Tidal, Amazon -14 and Deezer -15 (down only). The sources disagree on SoundCloud (no normalisation, or -14 at playback); the table keeps "plays as it is".
- CPU and GPU: nothing was added per frame; no loop, timer, canvas, light or observer. New renders run only inside a bass lock, spaces, harmonics or vocal chain request (3 to 7 short single-track or 8-bar renders).

## Needs Ilja's ears (wave 2)
6. Bass lock with your own bass line: do the three rhythms keep the line's character?
7. Drum variations: ghost note level (28 % velocity) and the turnaround.
8. Harmonics on a sub bass: 10 % drive on a real 808.
9. Fill lengths (half a bar, tom run one bar).

## Left open (wave 2)
- A kick that is an audio clip (no notes) cannot be read by the bass lock yet.
- Returns made by "set up shared spaces" stay when the variants are removed.
- Reference match per section, and "fix all" in one undo (ideas from task ARF).
