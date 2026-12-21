# Task PFT (bench B1 1.761): poll, style writes, report parts, frame-cap beat

Code: block `task PFT` at the end of the main script block in index.html (inside it: consts like VE and PM1 live there), applied by
`python3 tools/edits/pft/pft_edit.py` (idempotent; block text in `tools/edits/pft/pft_block.js`). Switches, all on: `UI.pft`,
`UI.pftPoll`, `UI.pftAuSig`, `UI.pftSty`, `UI.pftRep`, `UI.pftCap`. Counters: `PFT_HOOKS.n()`.

Done (headless, Heavy B1, software GL, web engine):
- paTick 1.06-1.39 ms a tick playing -> 0.25-0.38; stopped 0.16-0.18 -> 0.03-0.06. Hot/cold poll, list rebuilt every 5 s when no edit.
- Clock grey line: 230 text writes per 12 s -> 24; cssText / hidden / class same-value writes per frame: gone.
- Report: 'other' 43 % -> 9 % of script time in the same headless run (parts mapped when the report is written).
- Latency Maximum at a simulated 240 Hz: cap step 6 gave 20 fps (50 ms steps), step 3 gave 26; now 30 even (33.3 ms) for every step.

Not measured here: the Mac with 421Thalamus (paApply takes the PW 4b branch there). Re-run bench B1 and compare paTick, Layerize, liveMax idle.

Left for others (not changed):
- GPU thread: gmcHdFrame runs every frame (now named in the report); sseTick and glfCands search the page with querySelectorAll per tick;
  gs4Shapes reads boxes inside drawArr; lfHrFeed redraws its canvas every frame.
- Glass thread: Optimised (stop 2) does the same work a second as Full (the glass engine stays on; only the lens goes): it cannot be faster.
- Still per frame, by design: #phFlag `left`, #bPlay box-shadow (playGlow), --lfx on the clock boxes, peakBox title (NI.clipUI against the meter).
- hxTick's ltHxCvs searches the page 4 times a second (about 1 ms each at Heavy).
