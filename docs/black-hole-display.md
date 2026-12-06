# Black Hole display: geometry, drawing and the drop-in function (task BH3 run 3, 6 December 2026)

For lane BH4 (P4). The research, the three looks and why look A won are in docs/black-hole/README.md. This page is what you need to put the drawing into the app.

- **The function:** `tools/bh-lab/bh-display.js` (31 KB, one top-level name: `bhDisplay`). Paste the file as it is into the BH4 block. It is made from the lab page by `node tools/bh-lab/make_dropin.js`; never edit it by hand.
- **The checks:** `node tools/bh-lab/display_test.js` (34 checks on tools/bh-lab/display_test.html, which also opens in a browser).
- **The lab:** tools/bh-lab/display.html (sliders, play modes, the looks B and C that were not chosen).
- Pictures: docs/black-hole/look-a-dark.png, look-a-light.png, look-a-panel-dark.png (560 x 230, the panel's size), look-a-freeze-dark.png.

## 1. How to call it

```js
k = bhDisplay(canvas, report, set, nowMs)
```

| Argument | What |
|---|---|
| canvas | A canvas that belongs to this display alone: a visible one, or an OffscreenCanvas that you copy to the display when k is not 0. Nobody else may draw on it, because a frame repaints only the part that changed. If it was cleared or drawn on, call `bhDisplay.repaint(canvas)` first. |
| report | The 56 numbers (any array). `null` gives the resting picture. Order: 0..23 band levels in dB (lows first), 24..47 band radii r' (1 = in orbit), 48 attack flash 0..1, 49 spin phase 0..1, 50 orbit phase 0..1, 51 orbit level dB, 52 Hawking level dB, 53 freeze 0..1, 54 redshift now in semitones (positive = down), 55 triggers counted. |
| set | One object you keep per display and fill each call (no new object per frame). Size: `w`, `h` in points, `dpr`. The device's values: `mass`, `hor`, `hlabel` (the note text when Horizon is synced, else ''), `shift`, `bend`, `blue`, `sdir`, `dopp`, `orbits`, `pgap`, `pfade`, `pol`. Drawing: `lod` (0 full, 1 cheap), `tok` (colours, section 5) or `theme` 'dark' / 'light', `font`, `incl` (leave out: chosen by the box). `lin: 1` only if numbers 51 and 52 arrive as 0..1 instead of dB. `css: 1` also sets the canvas's style size (the lab uses it; the app should not). |
| nowMs | performance.now() (left out: read inside). |
| returns | 0 nothing was drawn (same report, nothing moving). 1 drawn. 2 drawn and it wants a call on the next frame even without a new report (Hawking dots on their way, ring echoes still to come, a read-out waiting for its turn). |

Other calls: `bhDisplay.stat(canvas)` (draws, skips, swallowed, incl, shadow radius, the band's rows), `bhDisplay.forget(canvas)` when a device is removed, `bhDisplay.repaint(canvas)`, `bhDisplay.rest` (the resting report), `bhDisplay.phys` (the table, for checks).

**How it fits P3's code** (a sketch; the names are yours):

```js
function bhp4Draw(g,w,h,f){
  const cv=g.canvas,s=BHP3.st.get(String(f.id)),now=performance.now(),live=bhNative()&&s&&now-s.at<1500,p=f.p||{};
  let c=BHP3.cache.get(cv);if(!c){c={o:new OffscreenCanvas(1,1),set:{},k:0};BHP3.cache.set(cv,c)}
  const t=c.set;t.w=w;t.h=h;t.dpr=cv.width/Math.max(1,w);
  t.mass=+p.mass;t.hor=+p.hor;t.hlabel=p.hsync==='Free'?'':p.hnote+(p.hsync==='Dotted'?' D':p.hsync==='Triplet'?' T':'');
  t.shift=+p.shift;t.bend=+p.bend;t.blue=p.blue?1:0;t.sdir=p.sdir;t.dopp=+p.dopp;t.orbits=+p.orbits;t.pgap=+p.pgap;t.pfade=+p.pfade;t.pol=p.pol;
  t.lod=bhp4OverBudget()?1:0;t.tok=bhp4Tok();                     /* one kept object, rebuilt only when the theme changes */
  c.k=bhDisplay(c.o,live?s.v:null,t,now);
  g.save();g.setTransform(1,0,0,1,0,0);g.drawImage(c.o,0,0);g.restore();   /* skip the copy too when c.k is 0 and the display canvas kept its pixels */
}
```

Keep frames coming (PX_HOOKS.busy) while reports arrive, as P3 does, and also while the last `k` was 2. The 421Thalamus note for the web engine is drawn by BH4 on the display canvas after the copy, never on the kept canvas. If the display canvas is BH4's own and keeps its pixels, give it to bhDisplay directly and drop the copy: that is the cheapest way (nothing at all on a frame that returns 0).

Two things about the numbers (BH1 run 3 and BH4 P3 agreed them; the function follows):
- **Radii are r'** = 1 - min(Mass, 100 %) x (1 - r): a finished fall ends at 1 - Mass, not at 0. The picture shows q = 1 - (1 - r') / max(Mass, 60 %), limited to 0..1. So from Mass 60 % (the default) upward a finished fall reaches the shadow and counts as swallowed; under 60 % the lanes stop short in proportion (at Mass 30 % half way), which is what one hears.
- **Orbit and Hawking levels are dB**: shown level = (dB + 60) / 54, limited to 0..1. A report of all zeros would therefore show full levels and every band swallowed: send `null` while there is no report.

## 2. Geometry and formulas

Units: M = GM/c^2; Schwarzschild radius r_s = 2 M. Checked numbers (sources in docs/black-hole/README.md): horizon 2 M = 1 r_s; photon sphere 3 M; shadow edge b_c = sqrt(27) M = 2.598 r_s; innermost stable orbit 6 M = 3 r_s.

**Light paths (exact, not an approximation).** With u = 1/r a light ray obeys u'' = -u + 3 u^2 (Luminet 1979). Once per session `bhRays` integrates 380 rays (RK4, 257 angles each, impact parameters packed densely around b_c) and keeps u(b, angle). `bhB(r, gamma)` reads from it the impact parameter of the ray that meets radius r after sweeping the angle gamma (0 to 2 pi), by a search over the rays.

**The picture of an orbit.** View angle `inc` from the disk's axis (90 degrees = edge-on). A disk point at radius r and azimuth phi (phi = 0 is the near side):
- cos(gamma) = sin(inc) cos(phi)
- direction on screen d = (sin phi, -cos(inc) cos(phi)), made length 1
- direct image: centre + b(r, gamma) x d (screen y points down, so the near side lies under the centre and the far side is lifted over the shadow: the hump)
- second image (light from the underside, bent round behind the hole): centre - b(r, 2 pi - gamma) x d

`bhTable(inc)` keeps both for 112 radii (2.0005 M to 220 M, logarithmic) by 128 azimuths. The azimuths are not evenly spaced: phi(t) = 2 pi t + 0.85 sin(2 pi t) puts 12 times more samples on the far side, where lensing stretches the picture; the second image uses phi(t) = 2 pi t - 0.85 sin(2 pi t) (dense on the near side, which it wraps round the top of the shadow). A lane at any radius is read between two rows, so a falling band costs no physics per frame.

**View angle.** 80 degrees for a box up to 2.2 : 1. Wider: 80 + (w/h - 2.2) x 10, rounded, at most 84 (560 x 230 gives 82), so the disk fills a flat box. `set.incl` overrules.

**Scale** (W, H in device pixels, u = dpr):
- half = min(W / 2, 0.82 H); shadow radius in pixels rsh = half x (0.075 + 0.14 x (Mass / 150)^0.7); s = rsh / 5.196 pixels per M. Mass moves only the shadow's size; the read-out says the rest.
- Outer lane R_out: the largest orbit with b(R, pi/2) <= (W/2 - 8u) / s and b(R, pi/2 + inc) <= (H/2 - 18u) / s, at least 8.58 M.
- Band k (0 = lows, 23 = highs) rests at R_k = 6.6 x (R_out / 6.6)^(1 - k/23) M: lows outside, highs inside, just outside the innermost stable orbit.

**A lane per frame** (level L dB, shown depth q):
- radius r = 2 + (R_k - 2) x q (M); table row = 111 x ln(r / 2.0005) / ln(220 / 2.0005)
- brightness a = (0.22 + 0.78 x clamp((L + 60) / 54)) x fade; fade = ((r - 2.6) / 3.4)^0.7 inside 6 M, else 1; not drawn when L <= -60 dB, q <= 0.004 or a < 0.03. So a lane dims inside 3 r_s and is gone at 1.3 r_s, before the photon sphere.
- colour: step round((1 - q)^Bend x min(1, Redshift / 24) x 15) of a 16 step ramp from `ink` to `red` (`blue` with Blueshift); step i is mixed (i / 15)^0.8 of the way.
- second image for bands 17, 20 and 23 only, at half the brightness.
- tracer (the sound on its orbit): azimuth in turns = dir x (spin phase x (1 + floor(k / 8)) + w x (1 - q) x 2.5) + 0.382 k, with dir = -1 for Left (alternating per lane for Both) and w = -1 for White hole. Shown when L > -48 dB. Its tail is four pieces of 0.025 turn, each 0.01 further out in q while the band falls: the tail lies on the inward spiral (2.5 turns from orbit to horizon), outward for White hole.

**The rest:**
- Doppler: a kept veil, a fade toward the background across the disk, 0 on the side that comes toward us up to 0.78 x Doppler on the side that moves away; none for Both. The shadow is cut out of it.
- Photon ring flash: a circle at rsh + 0.5u, width (1 + flash) u, strength flash. Echo i (1 to Orbits) lights i x Gap after an attack (a rise of number 48 by more than 0.25, or a change of number 55), radius rsh x (1 + 0.34 x 0.55^i), strength exp(-t / 0.12 s) x max(0.55, 10^(-Fade / 20))^i. Real sub-rings shrink by e^-pi a ring and could not be seen; ours shrink by 0.55 and this page says so.
- Frozen glow: two circles just inside the shadow's edge (rsh - 2.4u wide and soft, rsh - 1.3u sharp) in the shift colour, strength = freeze.
- Hawking: 14 dots in `blue` (6 when cheap) on golden-angle directions, travelling from rsh + 2u to 0.42 x min(W, H), strength min(1, 1.6 x level) x (1 - travel)^2; speed 0.4 + level.
- Captured sound: a dashed amber orbit at 6 + (R_12 - 6) x level M (it shrinks as the level sinks: the inspiral) and an amber dot with three fading followers at the orbit phase.
- White hole: the disc is filled with the background plus 8 % ink, with 24 ticks pointing outward; tracers and tails run outward; no Hawking, no frozen glow; MASS reads WHITE HOLE and SWALLOWED reads INSIDE.
- Read-outs (label in `mut` capitals, value in `ink`, unit in `unit`): HORIZON n MS or the note, MASS n %, REDSHIFT -n.n ST (BLUESHIFT +n.n), SWALLOWED n/24 (bands with q < 0.05). At the bottom a key: 3 RS dashed amber, 2.6 RS the ring, 1 RS when there is room. Text is 9 points (8 under 150 points of height), the key 6.5.

## 3. Draw order

Still picture (kept canvas): background; equator and axis (grid 16 %); a tick every r_s, every fifth longer (grid 30 %); the shadow; the 24 lanes at rest (grid 13 %); three second images (9 %); 3 r_s dashed in `unit`; the photon ring (ink 55 %, at least 1 pixel); the horizon, dashed, inside the shadow; HORIZON and MASS; the key.

A frame: 1. restore the touched rectangle from the still picture; 2. lit lanes, outside first, each with its second image; 3. tracer tails, then tracer heads; 4. only when the line colour would not show on the shadow (Light): lanes and heads again in the background colour, clipped to the shadow; 5. the veil; 6. frozen glow; 7. ring flash; 8. echoes; 9. Hawking dots; 10. the captured orbit and its dot; 11. the two moving read-outs, in their own boxes, at most 11 times a second.

## 4. What is kept, and what a frame costs

Kept per canvas (rebuilt only when size, dpr, colours, font, Mass, Horizon text, Redshift, Blueshift, Direction, Doppler, Polarity, view angle or detail change; 1.0 to 3.9 ms): the still picture, the veil, the table for the view angle (2 x 112 x 128 x 2 floats, 230 KB), 24 lanes at rest as Path2D with only the points they need (within 0.3 pixel), their boxes, the colour ramp, the fonts. Kept once for the page: the ray fan (390 KB, 5.9 ms the first time a Black Hole is shown).
**Decided: the table is computed, not baked.** 5.9 ms once a session plus 2.9 ms per view angle at first open; a baked table would add about 400 KB of text to index.html for each view angle.

A frame: an unchanged report with nothing moving returns after comparing 56 numbers. Otherwise only the rectangle that this frame and the last one touch is restored and redrawn; everything is drawn in device pixels as 1 pixel lines in one plain colour (ten times cheaper in Chromium than wider or shaded lines); lanes at rest are one kept path each; no objects are made; no layout is read.

Measured in headless Chromium on the cloud machine (2 cores, no graphics card; ms a drawn frame; `node tools/bh-lab/display_bench.js`):

| | script | with drawing work, warm | with drawing work, real 60 Hz frames |
|---|---|---|---|
| 3840x2160 zoom 1.5, 300 x 200, full: pad / drums / gate | 0.17 / 0.21 / 0.13 | 0.22 / 0.27 / 0.23 | 0.61 / 0.50 / 0.44 |
| same, cheap: pad / drums | 0.16 / 0.14 | 0.15 / 0.15 | 0.46 / 0.37 |
| 3840x2160 zoom 1.5, 560 x 230 (the panel), full: pad / drums | 0.16 / 0.17 | 0.35 / 0.36 | 0.77 / 0.73 |
| same, cheap | 0.12 / 0.15 | 0.33 / 0.28 | 0.64 / 0.65 |
| 2194x1139 at 1.75x, 300 x 200, full: pad / drums | 0.16 / 0.16 | 0.28 / 0.34 | 0.61 / 0.68 |
| same, 560 x 230, full: pad / drums | 0.18 / 0.24 | 0.47 / 0.45 | 0.92 / 0.79 |
| unchanged report | 0.0005 to 0.0009 | | |

"Script" is what the page's main thread pays where a graphics card draws (the Mac): **under 0.3 ms everywhere**. "With drawing work" adds Chromium turning the lines into pixels on the processor, which this machine has to do: on target at 300 x 200, above it at the panel's 560 x 230 (0.35 to 0.47 warm). Not measured here: the Mac's graphics card. If BH4 copies an OffscreenCanvas to the display, add that copy (P3 measured 0.003 to 0.009 ms).

**Level of detail rule.** `lod: 0` by default. `lod: 1` while task PX's scheduler is over budget, and always when the canvas is larger than about 700 x 400 device pixels on a machine without a graphics card. Cheap means: 12 lanes (each stands for two bands, the louder one), no tails, no second images, no ring echoes, 6 Hawking dots; the veil, the colours and every read-out stay, so the picture does not jump. Changing `lod` rebuilds the still picture once.

## 5. Colours as tokens (`set.tok`)

| Token | Used for | Dark default | Light default | In the app (as BH4 P3 reads them) |
|---|---|---|---|---|
| bg | background, the veil | #07080c | #FAF6EE | LOOK.tm.display |
| ink | lit lanes, ring, values | #ececf1 | #1B2340 | LOOK.tm.inkD or LOOK.ink |
| mut | labels, key | #9f9fab | #575C72 | LOOK.mut |
| unit | units, 3 r_s, the captured sound | #e8a255 | #9A6B00 | LOOK.unit (amber) |
| red | Redshift ramp, frozen glow | #ff5448 | #C4302B | P3 used rgb(255,96,78) |
| blue | Blueshift ramp, Hawking dots | #5c96ff | #2A62F0 | P3 used rgb(96,168,255) |
| hole | the shadow | #000000 | #1B2340 | #000 (the panel stays dark in light themes) |
| grid | scale, lanes at rest | = ink | = ink | = ink |

Each is '#rgb', '#rrggbb', 'rgb(r,g,b)' or [r, g, b]. Give the same object every call: a change of any value rebuilds the still picture. `set.font` is a CSS font family (default ui-monospace, Menlo, Consolas, monospace). Line widths are whole device pixels by design (section 4), so LOOK.hair is not needed: at any dpr a lane is 1 device pixel.

## 6. Open, for BH4 or the user
- The user can still overrule look A (B: map from above, C: funnel; both stay in the lab page).
- Tracers on lanes that pass in front of the shadow in Light are drawn in the background colour only inside the shadow; fine at every size tried.
- BH3 is complete after this run. Changes: edit look A in tools/bh-lab/display.html (the parts between the dropin marks), run make_dropin.js and display_test.js.
