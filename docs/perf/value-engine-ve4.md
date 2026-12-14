# Value engine, task VE4: the page sends values by handle

14 Dec 2026. Row VE4 of docs/perf/value-engine-design.md, section 4. Code: `tools/edits/ve4/ve4_block.js` (block `task VE4`, appended last
inside the main script, wrappers only), edit script `ve4_edit.py`, defaults script `ve4_defaults.py` (VE1 and VE5 on), test `ve4_test.py` /
`ve4_test.js` (Heavy song, headless, a pretend 421Thalamus that keeps a model of every value it was given). Protocol: docs/native-state-protocol.md section 13.

## Switches (all on by default, Ilja's 14 Dec rule: fully integrated, no half-baked stuff)
- `UI.veNb=false`: emergency fallback to the old path (`params` round trips, the 25 ms knob check through task PW 4a's gate).
- The old path also runs by itself when 421Thalamus is older than 1.42 or the shell has no `al:native-pv` channel (`VE_HOOKS.pv.can()` false),
  while the album player plays, and with `UI.vePv=false` (task VE3's switch).
- Same task: VE1's value versus edit (`UI.veGest`) and VE5's events (`UI.veEvt`) are on by default now (`ve4_defaults.py`, `=false` = fallback).

## How it works
| Part | What |
|---|---|
| Handles | After every project send (`nbSend` resolved, `NBE.loads` moved) and once the engine's status says `pv`: one `pmap`. The list is built from `NBP.vals`, the values that send itself just sent, so every lane's scene wrapper (racks, VCA, fair compare, headroom guard, user devices...) is in it: a handle per volume, pan, send, the master, and per number key of every effect (also the master chain) and every instrument. Heavy song: 1650 handles. Handles the engine does not resolve stay on `params`. A key that appears later gets a new map (at most one a second, 20 per project; the engine takes 64). |
| Values | Every request for the knob send (`changed()`, VE1's held values through `onValue 'nb'`, a program set with no `changed()`: modulators, macros, the Assistant; lanes that call `nbKnobs`) is coalesced into one run in a microtask. The run is the old `nbKnobs` chain (light scene, `nbVals`, PW 4b's mask of the lanes 421Thalamus plays), but the changed numbers go as `pv` (h, base, raw) at once, out of the command queue, no answer. Before: a `params` round trip, one in flight, the next value waiting for it or for the 25 ms check. |
| Rest | Text and on/off settings, keys with no handle: `params` as before, in the command queue. |
| Mute, solo, VCA | Volumes like any other (the scene's volume carries them). |
| base | From the parameter's PAREG entry (`spec.n(get())`), for task VE7's value law; 0 where there is no entry (an instrument knob whose panel was never shown: the PACT gap). The engine applies `raw`. |
| Hold | VE1's gesture begin/end go as `ph` (stored; VE7 reads it). |
| Cross-check | The 25 ms timer (`NBE.knobT`) now runs `veNbTimer`: the old path when the new one cannot run, else every 200 ms one old knob check. What it still finds changed went round every signal: counted in `veStat().ve4.miss` / `missIds` (also `VE_HOOKS.cross('ve4.miss')`) and sent. The once-a-second project check (same structure) is counted the same way, except the lanes 421Thalamus plays itself (PW 4b's keys). |

## Counters `veStat().ve4`
`req`, `flush`, `pv` / `pvVals`, `par` (runs that still used `params`) and `parKeys` (which keys), `maps`, `mapFail`, `handles`, `missing`, `newKeys`,
`nobase`, `chk`, `chkSkip`, `miss` / `missIds`, `holds`, `old` (old-path timer runs), `latAvg` / `latMax` (request to `pv` sent, ms), `err`,
`engine` (the engine's own `pv` status: `values` must follow the page's `pvVals`; `stale`, `unknown`, `bad`, `slow` near 0).

## Test (headless cloud CPU, Heavy song, 64 tracks)
`python3 -I tools/edits/ve4/ve4_test.py index.html heavy`: 14 checks pass. After every step the pretend engine's model equals the page's values
(2320 values). Drag of 40 steps: 40 `pv`, 0 `params`, request to message 2.5 to 5 ms median here (mostly the light scene build on this slow CPU;
the old path waited for round trips). Program set with no `changed()`: `pv` in about 2 ms (before: the next 200 ms check). Playing 4 s, drag,
held values, mute and solo: miss 0. A write round every signal: found and sent by the check. Structure change: new `pmap`, new generation,
nothing stale. Engine without `pv` and `UI.veNb=false`: old path. One knob-send run costs 1.3 to 2.6 ms here (old 1.0 to 1.2), and runs once
per input event instead of every 25 ms during a drag.

## Not done here
- No real 421Thalamus in the page test (the engine's side is task VE3's `nb_pv_check.py` and `ve_latency_probe.py`: one quantum, about 2.6 ms).
  First try on the Mac: watch `veStat().ve4` (miss, par, engine.stale/unknown) after a drag and while playing.
- The run still builds the whole light scene per request (the old knob check did the same every 25 ms during a drag). A per-parameter value
  read is VE9/VE13 work, once every writer goes through the registry.
- No ramp on effect numbers (`ramp:1` would make pv sound different from params; VE7 decides per device).
- VST3 parameters stay on `params` (VE12).
