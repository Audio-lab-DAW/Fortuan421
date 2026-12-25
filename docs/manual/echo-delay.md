# Echo delay: a plain-language guide

Echo delay is a clean, tempo-synced stereo and ping-pong delay with feedback-loop tone filters, progressive **Diffusion**, and automatic **Duck**ing so repeats tuck cleanly behind the original sound. Use it for crisp 1/8 or dotted-1/8 rhythm echoes, wide ping-pong plucks, tight vocal slapback, dub throws that darken on every bounce, or diffused ambient trails. It has **zero latency**, runs in both **421Thalamus** and the **web engine**, and sits under **Space & time** in the track **＋ Add effect** menu (and **Delay & space** in the Effects browser).

*(Want vintage tape machines, wow/flutter, swing, or a custom multi-tap rhythm grid in 421Thalamus? Use [Echo Tape](echo-tape.md).)*

(Source of every name, range, and default below: `FXDEF.delay`, `FXPRE.delay`, `vizDelay`, `delayDown`/`delayMove`, `DVSTART.delay`/`DVDOCK`/`DVPIC.delay`, and `SND-14` (`sndDxCore`/`sndDxDefs`) in `index.html`, plus `nb::Echo` in `native/engine/core/dev_nb.h`. The recipes are starting points to tune by ear.)

## In Fortuan: only a band comes back
**Comes back** can be everything or only a band: the hats, the words of a voice, the crack of a snare. The band has steep sides, so the rest is as good as gone half an octave outside it, and your own sound stays whole. Double-click the tone strip under the echoes to let only the part around the pointer come back, drag its two edges, and double-click again for everything. **Band level** lifts the echoes of the band, because a band alone is quiet beside the whole sound. The preset group **Only a band** has seven to start from.

## The idea in one minute
1. **Drop Echo delay onto a track and pick a starting point.** A newly added Echo delay starts synced to **`1/8`** (`Ping-pong` off, `Feedback: 40%`, `Mix: 25%`, `Low cut: 150 Hz`, `High cut: 7.0 kHz`, `Diffusion: 0%`, `Duck: 0%`). Open the **Preset** menu in the header (or click **`‹` / `›`**) to browse **30 built-in presets** across six styles.
2. **Read the live display:**
   - **Dry bar (far left):** a tall white vertical bar that brightens whenever dry audio arrives.
   - **Echo trail (main area):** a faint 16th-note/beat grid, a dashed amber decay curve, and glowing echo bars that flash in real time as sound passes through. In normal mode, repeats glow warm amber and visually darken/thin across the trail as you tighten the filters. In **Ping-pong** mode, repeats alternate **pink above the centre line (`L`)** and **blue below the centre line (`R`)**.
   - **Filter band strip (bottom):** a `20 Hz` to `20 kHz` logarithmic strip with two white draggable bars showing the band that passes through the feedback loop (`Low cut` on the left, `High cut` on the right).
   - **Header readouts (top of picture):** current timing (`1/8 · 250 ms` when synced, or `250 ms` in free mode) on the left; `feedback …% · mix …%` (plus `· ping-pong` when active) on the right.
3. **Folded by default:** Echo delay opens with its side rail tucked away so the echo trail fills the panel, with a hover-reveal bottom dock and **On-the-picture** control chips (`Time` and `Mix` beside the first echo, `Feedback` beside the second echo, `Low cut` and `High cut` beside the filter handles). Click the **eye** button in the top-right header whenever you want the full side rail (including **Diffusion**, **Duck**, and **Gain**).

Tips:
- **Both filters and Diffusion sit inside the feedback loop:** lowering **High cut**, raising **Low cut**, or turning up **Diffusion** shapes **every repeat more than the one before it**, so echoes naturally sink back and soften into the mix instead of competing with the dry attack.
- **Mix is additive (dry stays at full volume):** `Mix` controls how loud the wet echoes are added on top of the untouched dry sound (`0%` = dry only, `100%` = echoes equal in level to the dry signal). That makes Echo delay effortless as an insert on a vocal, synth, or drum track; if you place it on a return track, remember the dry signal still passes through alongside the echoes.
- **Keep vocals and leads clear with Duck:** raise **Duck** (`35–70%`) whenever long repeats clutter fast notes — the echoes step back automatically while the dry sound plays and bloom back up in the gaps.

## Direct picture handles
- **First echo bar (drag left / right):** sets delay **Time** (`0.02 s` to `2.00 s`) and **snaps to musical note values** (`1/16`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`). Hold **Alt** while dragging to move freely in seconds without snapping.
- **White circle at the top of the first echo (drag up / down):** sets **Mix** (`0%` to `100%`).
- **Anywhere else in the echo trail (drag up / down):** raises or lowers **Feedback** (`0%` to `95%`).
- **Two white vertical bars on the bottom filter strip (drag left / right):** set **Low cut** (`20 Hz` to `2000 Hz`) and **High cut** (`1000 Hz` to `20000 Hz`). Dragging keeps safe room between the two cuts so they never cross.

## What each control does, in sound terms

### Header
- **Preset** (`‹` / `›` arrows and menu): 30 ready-made settings across six categories (**Slapback**, **Rhythmic**, **Ping-pong**, **Tape & dub**, **Ambient**, **Production**). Presets set timing (`Sync`/`Time`), `Ping-pong`, `Feedback`, `Mix`, `Low cut`, and `High cut`, while keeping your current **Diffusion** and **Duck** settings.
- **Time in** and **Ping-pong**: under the Time dial, **Time in** chooses `Milliseconds` (the Time dial sets the time) or a note value (`1/16`, `1/8 triplet`, `1/8`, `1/8 dotted`, `1/4 triplet`, `1/4`, `1/4 dotted`, `1/2`), which then follows the song's tempo and wins over the Time dial. **Ping-pong**, in the Output group, lets the repeats bounce left, right, left. With a note value chosen, dragging the first echo bar on the picture steps through the note values.

### Side-rail sliders (hover the bottom dock or click the eye button)
- **Time** (`0.02 s` to `2.00 s` / `20 ms` to `2000 ms`, default `0.25 s`): space between repeats. Moving this slider switches Echo delay out of tempo sync into **free** time. Under `40 ms` acts as a doubler or stereo widener; `80–120 ms` creates slapback; `250–750 ms` gives distinct musical echoes. Adjusting **Time** glides smoothly in pitch (`60 ms` tape-like glide in 421Thalamus; `20 ms` in the web engine).
- **Feedback** (`0%` to `95%`, default `40%`): how much of each repeat is sent back for the next bounce. `0%` gives one single echo; `30–50%` creates a classic decaying tail; `70–95%` builds long dub washes. In **421Thalamus**, a soft saturator inside the feedback loop (clean below about `−2 dBFS`) keeps high feedback warm and prevents runaway clipping.
- **Mix** (`0%` to `100%`, default `25%`): level of the wet echoes added on top of the dry signal.
- **Low cut** (`20 Hz` to `2000 Hz`, default `150 Hz`): high-pass filter inside the feedback loop. Raise it (`250–500 Hz`) so echoes stay light and never muddy the kick or bass.
- **High cut** (`1000 Hz` to `20000 Hz`, default `7000 Hz`): low-pass filter inside the feedback loop. Lower it (`2500–5000 Hz`) so each repeat grows progressively warmer and darker, like tape or analogue delay.
- **Diffusion** (`0%` to `100%`, default `0%`): feeds each repeat through four staggered stereo allpass diffusers inside the feedback loop. At `0%` (bypassed) repeats stay sharp and rhythmic; at `25–50%` edges soften gently; at `65–100%` echoes blur together into a lush reverb-like cloud.
- **Duck** (`0%` to `100%`, default `0%`): lowers the wet echoes automatically whenever the dry sound plays (`3 ms` attack, `250 ms` release), letting them swell back in the rests. At `0%` it is completely bypassed.
- **Gain** (`−24 dB` to `+24 dB`, default `0 dB`, vertical bar on the far right): final output trim for the whole device (dry + wet). Double-click to reset to `0 dB`.

### Built-in presets (30)
- **Slapback (5):** Rockabilly slap, 1/16 slap, Country slap, Doubler 30 ms, Haas widen *(ping-pong)*.
- **Rhythmic (5):** Clean 1/4, Echo 1/8, Dotted 1/8 (The Edge), Dotted 1/4, Triplet 1/8.
- **Ping-pong (4):** Ping 1/8, Ping 1/4, Ping dotted, Half-bar throw (Queen).
- **Tape & dub (5):** Tape echo, Dub throw, Space echo, Self-oscillating dub, Lo-fi cassette.
- **Ambient (5):** Ambient long *(ping-pong)*, Shoegaze *(ping-pong)*, Wash cascade *(ping-pong)*, Dark ambient *(ping-pong)*, Worship dotted.
- **Production (6):** Vocal throw, Pad widener *(ping-pong)*, Techno echo, Psy dotted *(ping-pong)*, Snare flick, Hat 1/16 trail *(ping-pong)*.

## Four quick recipes (starting points)

1. **Clear ducked vocal echo.** Load **Production > Vocal throw** (`1/4`, `Feedback 25%`, `Mix 22%`, `Low cut 400 Hz`, `High cut 6.5 kHz`), then open the rail and raise **Duck** to **`55%`** and **Diffusion** to **`15%`**. The repeats stay invisible while the singer sings and bloom gently in the breath between lines.
2. **Wide dotted-1/8 psytrance / melodic pluck.** Load **Ping-pong > Ping dotted** (or **Production > Psy dotted**), set **Feedback** to **`50%`**, **Mix** to **`28%`**, **Low cut** to **`300 Hz`**, **High cut** to **`6.0 kHz`**, and **Duck** to **`30%`**. Notes bounce cleanly across left and right in sync with the groove without crowding the main hit.
3. **Dark dub throw.** Load **Tape & dub > Dub throw** (`1/4 dotted`, `Feedback 70%`, `Mix 40%`, `Low cut 400 Hz`, `High cut 3.0 kHz`), then add **Diffusion** **`25%`** and **Duck** **`40%`**. Automate **Mix** up on the last snare or word of a bar for a warm, darkening tail that stays clear of the low end.
4. **Smearing ambient cloud.** Load **Ambient > Dark ambient** (ping-pong, `900 ms`, `Feedback 70%`, `Mix 35%`, `Low cut 200 Hz`, `High cut 2.2 kHz`) and raise **Diffusion** to **`75%`**. Each bounce left and right dissolves further into a soft, dark space without needing a separate reverb.

## If it does not sound right
- **Echoes clutter the vocal or lead:** open the side rail (click the **eye** button) and raise **Duck** (`40–70%`), raise **Low cut** (`300–500 Hz`), and lower **High cut** (`3500–5500 Hz`).
- **Where are Ping-pong and Sync?** **Ping-pong** is a button in the Output group and the note value is the **Time in** choice under the Time dial (since 24 Dec 2026; before that only presets could set them).
- **Switching presets left Diffusion or Duck still turned up:** Echo delay's built-in presets do not overwrite **Diffusion** or **Duck**. Double-click **Diffusion** and **Duck** in the side rail to reset them to `0%`.
- **The echoes sound mono in the web engine when Ping-pong is off:** in **421Thalamus** (desktop app), Echo delay keeps left and right as true independent stereo delay lines when Ping-pong is off (and adds a soft limiter inside the feedback loop); in the **web engine**, non-ping-pong repeats are summed to the centre. Switch to a **Ping-pong** preset for wide stereo repeats in both engines.
- **Turning Mix to 100% still leaves the dry sound audible:** Echo delay adds the wet repeats on top of the dry signal rather than fading dry out. For a 100%-wet-only echo on a return track, use [Echo Tape](echo-tape.md) with **Blend** at `100%`.
