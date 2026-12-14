# Assistant: transitions, bass lock, variation maker, shared spaces (task ATB)

Block `tools/edits/atb/atb_block.js` (+ `atb_edit.py`, after `end task ASG`), test `tools/ui-tests/taskATB.py`. Off: `UI.atbX=false`. Hooks: `ATB_HOOKS`.
Four skills registered in the shared registry `AIS` (ids `atr`, `abl`, `avm`, `asp`, plus `atbset` for "hear B" / "take B"). Rule and data based: no audio analysis, nothing per frame, no timer, canvas or light.

## How A/B works
Every skill builds three variants as lists of reversible operations (notes, clip envelopes, clips, tracks, props such as sends and parameters). Variant A is applied, B and C wait. `atbSwitch` reverts the current one and applies the next (one undo step). Chips under the chat (`.atbB`) switch without the AI; words: "hear B", "hear off", "take B" (keep), "remove the variants". Undo/redo drop the sets (they hold the old objects). Questions ("why make a B version?") are answered in words and never edit.

## Skills
| Skill | Says | Writes | Variants |
|---|---|---|---|
| Transitions | "add a transition into bar 17", "tape stop and a fill at bar 33", "a 2 bar fill into bar 9" | drum fill (roll and stutter half a bar, tom run a bar) on the drum clip, the crash in the clip that plays on the downbeat (a clip of its own when the place is empty), reverse tail / riser / impact via `add_fx_hit`, filter sweep (clip `cut` envelope), tape-stop style fade (vol + cut envelope; clips have no pitch bend), silence gap (vol envelope) | A fill+crash+reverse, B sweep+gap, C tape+impact. All envelopes return to the clip's own value on the downbeat. |
| Bass lock | "lock the bass to the kick" | reads the kick hits (kick track, or the kick pad of a drum kit), roots from `S.chords` else the key, the notes of the bass line that is there (else `S.chords`, else the key), new clip on the bass track (the old clips in the range are swapped out while a variant is on, never covered) | between the kicks, on the kick (short), pushing into the kick; level-matched by measurement to the old line (clip Volume dot) |
| Variation | "make a B version of this loop" | a B clip right after the clip (or a new track if the place is taken) | rhythm shift, inversion (chords turn over, a line is mirrored in its own notes), octave + fewer notes; mean velocity kept. A drum clip: ghost notes, thinner, turnaround (no hit changes pad) |
| Spaces | "set up shared spaces", "replace the reverbs on every track" | returns Room (reverb), Hall (reverb), Echo (delay) tagged `t.atb`, sends by role (kick and bass dry), optionally bypasses per-track reverbs | tight / roomy / big and slow: decay in beats (room 0.75-2 beats, hall 1-2.5 bars), pre-delay as a note value, echo quarter / dotted 8th / dotted quarter; sends lower for longer tails, then wet-matched by measurement with the return faders |

Tools: `transitions`, `bass_lock`, `variation`, `spaces`, `variant_sets`. `get_song` gets `variant_sets`.

## Not done / ideas
- A real pitch-down tape stop needs a pitch envelope on clips.
- Transitions work on the downbeat bar you name (or the loop end / playhead); section-aware placement can use the arrangement skill's sections later.
- Review ASR2 (docs/assistant/skills-review.md, items 21 to 29): `AIS.ask`, tighter rules, measured level match, drum variations. `atbBass` and `atbSpaces` are async now (they render).
