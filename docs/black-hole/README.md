# Black Hole display: research, three looks, and look A finished (task BH3, runs 1 and 2, 6 December 2026)

Prototype: `tools/bh-lab/display.html` (one file, no libraries; open it in a browser). Nothing in index.html, desktop/ or native/ was touched.
The final write-up for lane BH4 (geometry, draw order, tokens, the drop-in function) comes in run 3 as docs/black-hole-display.md.

## 1. What a black hole looks like, and the numbers we draw (G = c = 1, M = GM/c^2, r_s = 2 M)

| Thing | Value | Source |
|---|---|---|
| Event horizon | r = 2 M = 1 r_s | [1] |
| Photon sphere (light can circle here) | r = 3 M = 1.5 r_s | [1], [3] |
| Shadow edge as seen from far away | b_c = sqrt(27) M = 5.196 M = **2.598 r_s** (the contract's "about 2.6" is right) | [2], [3] |
| Innermost stable circular orbit, the disk's inner edge | r = 6 M = **3 r_s** (right) | [1], [4] |
| Photon ring and sub-rings | pile up on the shadow edge; each further half-turn is thinner and fainter by e^-pi = 1/23 (27 dB as amplitude) for a view from above | [3], [5] |
| Inner edge of the disk as seen from above | the orbit at 6 M is seen at 6.93 M, its second image at 5.48 M (our table gives 6.933 and 5.479, matching [3]) | [3] |
| Shape of space (the funnel) | Flamm's paraboloid w(r) = sqrt(8 M (r - 2 M)) | [6] |

The look of a thin disk seen almost edge-on (the hump over the top, the second image under the bottom, the brighter approaching side) is from Luminet 1979 [4] and the NASA visualisations [7]; we used them only to learn the shapes. Everything on screen is our own line drawing computed from the light paths.

**How the lensed lanes are computed (which formula).** Not an approximation: the exact Schwarzschild light paths. With u = 1/r a light ray obeys u'' = -u + 3 u^2 [4]. At start-up the page integrates a fan of 380 rays once (RK4, about 8 ms on the cloud machine, 2 ms for the table) and keeps b(r, gamma): the impact parameter of the ray that meets radius r after sweeping the angle gamma. For a view tilted `inc` from the disk's axis, the disk point (r, phi) has cos(gamma) = sin(inc) cos(phi) and is seen in the direction (sin phi, -cos(inc) cos(phi)) at distance b(r, gamma) from the centre (the direct image), and at -b(r, 2 pi - gamma) (the second image, light from the underside that passed behind the hole). This is Luminet's construction [4] with the elliptic integrals replaced by a table of 112 radii by 72 angles; a lane at any radius is read from the table by interpolation, so a falling band costs no physics per frame.
The closed form of Beloborodov 2002 [8] (1 - cos a = (1 - cos gamma)(1 - 2M/r), b = r sin a / sqrt(1 - 2M/r)) was compared: within 0.9 % up to gamma = 120 degrees, but 9.5 % off on the far side at gamma = 170 degrees, exactly where the hump is, and it has no second image and nothing inside 3 r_s. So the table stays; run 3 decides whether BH4 gets the 10 ms start-up or a baked table.

## 2. The three looks (all read the same faked 56-number report; screenshots 300 x 200 points at 2x)

| | Look | What it shows | Screenshots |
|---|---|---|---|
| **A** | Lensed disk, almost edge-on (view 80 degrees) | the brief's picture: 24 lanes, each the true lensed image of one orbit, far side bent over the top, second image under the shadow, Doppler fade left to right, tracers on the orbits, lanes turn red and shrink into the shadow | look-a-dark.png, look-a-light.png, look-a-wide-dark.png (620 x 300, orbit with inspiral), look-a-drums-dark.png, look-a-white-light.png |
| **B** | Map from above | a polar chart: every orbit a circle at its lensed size, degree ring, three bright arcs per lane that wind inward as it falls; no Doppler (true for this view) | look-b-dark.png, look-b-light.png |
| **C** | Funnel | Flamm's paraboloid as a wire surface, the bands as rings sliding down the throat, labelled 3 r_s, 1.5 r_s, 1 r_s; Hawking dots rise out of the throat | look-c-dark.png, look-c-light.png |

Common to all: shadow radius from Mass, the horizon as a dashed hairline inside it, 3 r_s dashed in amber, photon ring flash with Orbits sub-rings (gaps drawn wider than real, see run 2), frozen glow, Hawking dots, the amber orbit dot on its shrinking path, White hole (hollow disc with outward ticks, lanes run outward), corner read-outs HORIZON, MASS, REDSHIFT, SWALLOWED with amber units. Play modes: pad swallowed, drum loop, grid gate, orbit with inspiral, white hole, sliders only, idle.

**One line for the scheduling chat:** Black Hole display, three looks to pick from: A lensed disk edge-on (the famous picture, recommended), B map from above (polar chart), C funnel (the shape of space); BH3 picks A in run 2 unless the user says otherwise.

## 3. Performance so far

Built in from the start: the still part (background, scale, the 24 resting lanes as kept paths, 3 r_s, shadow, ring, the fixed read-outs) is drawn once into a second canvas and redrawn only when size, theme or a setting changes (0.5 to 1.2 ms). A frame copies it and draws the lit lanes; lanes at rest reuse their kept paths; text is rebuilt only when the shown number changes; no objects are made per frame. An unchanged report returns before any drawing: **0.0003 to 0.0005 ms**.

First numbers, headless Chromium on the cloud machine (software drawing, llvmpipe, no graphics card: an upper bound; the timer steps in 0.1 ms, so these are means over 240 real frames), 3840x2160 zoom 1.5:

| Look | 300 x 200 full | 300 x 200 cheap | 620 x 300 full | 620 x 300 cheap |
|---|---|---|---|---|
| A, pad / drums | 0.27 / 0.24 ms | 0.21 / 0.21 | 0.55 / 0.26 | 0.39 / 0.23 |
| B | 0.19 / 0.19 | 0.25 / 0.17 | 0.42 / 0.22 | 0.49 / 0.22 |
| C | 0.19 / 0.20 | 0.18 / 0.18 | 0.37 / 0.21 | 0.25 / 0.19 |

At 2194x1139, 1.75x, look A: 0.47 / 0.31 full and 0.21 / 0.22 cheap (300 x 200); 0.58 / 0.35 and 0.22 / 0.22 (620 x 300). The numbers are noisy (worst frames 0.5 to 5 ms from the machine). About 0.17 ms of every frame is the full copy of the still picture plus the two moving read-outs. So the target (under 0.3 ms) is met at the device size and missed by look A at the wide size. Run 2: copy and redraw only the rectangle that holds lit lanes, draw the read-outs only when their text changes, fewer points on outer lanes, then measure again.

## 4. Run 2: look A is the one, and it is finished

**Why A.** It is the picture the user asked for (the disk seen almost edge-on, the far side bent over the top), it is the only look that shows Doppler, and it reads at 220 x 140 as well as at 620 x 300. B is a clean chart but looks like any polar plot; C explains the physics best but hides the bands inside the throat. B and C stay in the prototype as run 1 left them, so the user can still overrule.
**One line for the scheduling chat:** Black Hole display: BH3 chose look A (lensed disk edge-on) over B (map from above) and C (funnel) and finished it; say B or C to overrule.

**What changed in the drawing** (functions `bha*` in display.html; screenshots look-a-*.png, all 2x):
- Every lane is a 1 pixel line in one plain colour, drawn in device pixels. Measured: 24 lanes cost 3.2 ms as 1 point wide shaded lines (run 1), 2.0 ms plain, 0.19 ms as 1 pixel plain lines. Wider or shaded lines leave Chromium's fast line path.
- Doppler is a veil: a kept see-through fade toward the background, copied over the lanes (one copy instead of 24 shaded lines). Its strengths are picked at start so the bare background stays exactly its colour.
- A frame restores only the rectangle that last frame and this frame touch, from the kept still picture, then draws: lit lanes, three second images (inner lanes only: bands 17, 20, 23), tracers with tails, veil, frozen glow, ring flash and its echoes, Hawking dots, the captured orbit. The two moving read-outs sit outside that rectangle and are redrawn at most 11 times a second.
- Lanes at rest are kept paths. Each lane keeps only the points it needs (22 to 46 of 96 at 300 x 200, within 0.3 pixel). The table has four times more samples on the far side, where lensing stretches the picture.
- Sub-rings: the photon ring flashes with the report; ring 1 to Orbits light one Gap after another, each fainter by Fade and closer to the edge (real gaps shrink by e^-pi = 1/23 a ring and could not be seen; ours shrink by 0.55 a ring and say so here).
- Tracers: the tail lies on the path the sound came along, so a falling band shows its inward spiral (2.5 turns from orbit to horizon); outward for White hole; Both turns alternate lanes the other way and has no veil.
- A lane fades inside 3 r_s and is gone at 1.3 r_s, before the photon sphere. The dark gap between the shadow and the innermost lit lane is real (nothing orbits inside 3 r_s).
- Read-outs: HORIZON in ms or the note name (`set.hlabel`), MASS (WHITE HOLE when reversed), REDSHIFT or BLUESHIFT in st, SWALLOWED n/24 (INSIDE for White hole); a key at the bottom (3 RS dashed amber, 2.6 RS the ring, 1 RS when wide). Colours come in as tokens (`set.tok`), so a light theme with a dark display works (theme option 'Light page, dark display').
- The draw call returns 0 (nothing drawn: same report, nothing moving), 1 (drawn) or 2 (drawn, call again next frame: Hawking dots, ring echoes or a read-out still due).
- Cheap detail (`lod: 1`): 12 lanes (each stands for two bands, the louder one), no tails, no second images, no ring echoes, 6 Hawking dots; the veil stays so the picture does not jump.

**Frame cost** (headless Chromium, software drawing on the cloud machine with 2 cores and no graphics card; `node tools/bh-lab/display_bench.js`, all numbers in tools/bh-lab/display_run2_numbers.json; ms, noisy by about a third):

| 3840x2160 zoom 1.5 | script, real frames | with drawing work, warm | with drawing work, real frames |
|---|---|---|---|
| 300 x 200 full: pad / drums / gate | 0.19 / 0.21 / 0.15 | 0.21 / 0.25 / 0.31 | 0.70 / 0.69 / 0.61 |
| 300 x 200 cheap: pad / drums | 0.14 / 0.14 | 0.16 / 0.13 | 0.54 / 0.41 |
| 620 x 300 full: pad / drums | 0.21 / 0.27 | 0.43 / 0.42 | 1.29 / 1.24 |
| 620 x 300 cheap: pad / drums | 0.14 / 0.22 | 0.37 / 0.37 | 1.06 / 0.96 |

At 2194x1139, 1.75x: 300 x 200 full 0.20 to 0.23 script, 0.25 to 0.35 warm; cheap 0.15 to 0.18 and 0.16 to 0.24; 620 x 300 full 0.23 to 0.26 and 0.52 to 0.58. An unchanged report: 0.0005 to 0.0008 ms. Rebuilding the still picture (resize, theme, Mass): 1.2 to 3.9 ms.
How to read it: "script" is the time inside the draw call, which is what the page's main thread pays on a machine with a graphics card (the Mac): **under 0.3 ms everywhere**. "With drawing work" also counts Chromium turning the commands into pixels on the processor, which only happens without a graphics card: warm (a tight loop) it is 0.21 to 0.31 ms at the device size, so on target, and 0.43 wide, above it. In real 60 Hz frames on this machine it is 0.6 to 1.3 ms; of that the browser alone takes 0.16 to 0.25 ms for touching the band once (measured with a plain fill), and the idle processor is slow to wake. **Run 1's 0.27 ms was script time only: with the drawing work counted, run 1's look A was 3.8 ms warm, so run 2 is about 15 times cheaper.** Not proven here: the cost on the Mac's graphics card.
Level of detail rule for BH4: full detail by default; `lod: 1` while task PX's scheduler is over budget, and always when the canvas is larger than about 700 x 400 device pixels and the machine draws on the processor.

## 5. Run 3: the write-up and the drop-in function

Everything lane BH4 needs is in **docs/black-hole-display.md** (how to call it, geometry and formulas, draw order, what is kept, colours as tokens, the level-of-detail rule, the numbers). The function is tools/bh-lab/bh-display.js (one name, `bhDisplay`), made from this lab page by make_dropin.js and checked by `node tools/bh-lab/display_test.js` (34 checks).
Changed in the drawing in run 3: radii are read as the engine sends them (r', a finished fall reaches the shadow from Mass 60 % up); orbit and Hawking levels in dB; in Light the lanes passing in front of the dark shadow are drawn in the paper colour; a box wider than 2.2 : 1 gets a flatter view (82 degrees at the panel's 560 x 230, look-a-panel-dark.png); the shadow's top edge is smooth (the second image has its own, denser samples); a read-out waiting for its turn no longer redraws the picture. The table is computed at first open (5.9 ms once, 2.9 ms per view angle), not baked.

## Sources
- [1] NASA, Black Hole Anatomy: https://science.nasa.gov/universe/black-holes/anatomy
- [2] D. Jeffery (UNLV), black hole shadow, 3 sqrt(3)/2 = 2.598 times the horizon: https://www.physics.unlv.edu/~jeffery/astro/black_hole/black_hole_shadow.html
- [3] Gralla, Holz, Wald 2019, Black hole shadows, photon rings, and lensing rings: https://arxiv.org/abs/1906.00873
- [4] J.-P. Luminet 1979, Image of a spherical black hole with thin accretion disk, A&A 75, 228: https://ui.adsabs.harvard.edu/abs/1979A&A....75..228L/abstract ; his own account: https://arxiv.org/abs/1902.11196
- [5] Johnson et al. 2020, Universal interferometric signatures of a black hole's photon ring: https://arxiv.org/abs/1907.04329 (checked in run 2)
- [6] Flamm's paraboloid: https://en.wikipedia.org/wiki/Schwarzschild_metric (checked in run 2: Flamm's paraboloid is described there, without a heading of its own)
- [7] NASA SVS 13326 and 14619, black hole accretion disk visualisations: https://svs.gsfc.nasa.gov/13326/ , https://svs.gsfc.nasa.gov/14619
- [8] A. Beloborodov 2002, Gravitational bending of light near compact objects: https://arxiv.org/abs/astro-ph/0201117
