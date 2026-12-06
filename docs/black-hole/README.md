# Black Hole display, run 1: research and three looks (task BH3, 6 December 2026)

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

## Sources
- [1] NASA, Black Hole Anatomy: https://science.nasa.gov/universe/black-holes/anatomy
- [2] D. Jeffery (UNLV), black hole shadow, 3 sqrt(3)/2 = 2.598 times the horizon: https://www.physics.unlv.edu/~jeffery/astro/black_hole/black_hole_shadow.html
- [3] Gralla, Holz, Wald 2019, Black hole shadows, photon rings, and lensing rings: https://arxiv.org/abs/1906.00873
- [4] J.-P. Luminet 1979, Image of a spherical black hole with thin accretion disk, A&A 75, 228: https://ui.adsabs.harvard.edu/abs/1979A&A....75..228L/abstract ; his own account: https://arxiv.org/abs/1902.11196
- [5] Johnson et al. 2020, Universal interferometric signatures of a black hole's photon ring: https://arxiv.org/abs/1907.04329 [link from memory, check in run 3]
- [6] Flamm's paraboloid: https://en.wikipedia.org/wiki/Schwarzschild_metric#Flamm's_paraboloid [link from memory, check in run 3]
- [7] NASA SVS 13326 and 14619, black hole accretion disk visualisations: https://svs.gsfc.nasa.gov/13326/ , https://svs.gsfc.nasa.gov/14619
- [8] A. Beloborodov 2002, Gravitational bending of light near compact objects: https://arxiv.org/abs/astro-ph/0201117
