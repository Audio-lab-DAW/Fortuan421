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
