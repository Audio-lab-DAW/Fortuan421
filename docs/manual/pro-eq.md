# Pro EQ: a plain-language guide

Pro EQ is a visual parametric equaliser for shaping the tone of any track, clearing muddy low end, taming harsh frequencies, carving space between competing sounds (such as kick and bass or vocal and synths), and polishing a master. A fresh Pro EQ opens with 7 ready bands and lets you expand up to 12 bands, with per-band **Dynamic EQ** (including external **Sidechain** triggering), **Mid/Side** placement, an optional **Linear phase** mode, **Auto gain**, and a live **Pre/Post spectrum analyser**. Under the hood, every band uses analog-matched filters (so high boosts near 12–20 kHz stay full and open instead of drooping) and true Butterworth cuts. It runs in both 421Thalamus and the web engine, and sits in the **Tone & colour** group of the Effects browser.

(Source of every name, range, and default below: the Pro EQ panel and filter core in `index.html`, and the native engine in `native/engine/core/dev_eq.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset or start straight on the graph.** Use the **Presets** menu for 47 starting curves across Init, Vocals, Drums, Bass, Instruments, Master, Creative, and Psytrance — or grab any numbered dot directly on the curve. A fresh Pro EQ starts with 7 bands (Low cut at 30 Hz off, Low shelf at 120 Hz, three Bells at 400 Hz, 1.5 kHz, and 5 kHz, High shelf at 10 kHz, and High cut at 18 kHz off).
2. **Drag dots directly on the curve**: move sideways for **Freq** (pitch/tone) and up/down for **Gain** (boost or cut). **Scroll** on a dot to narrow or widen its **Q** (or step the **Slope** on a Low/High cut).
3. **Add, toggle, or edit bands fast**: **double-click** empty space on the graph to create a new band (Low cut near the left edge, High cut near the right edge, Bell in the middle), **double-click a dot** to turn that band off or back on, or **right-click** a dot for its shape, slope, Mid/Side, Dynamic, Solo, bypass, and delete menu.
4. **Keep the view clean or open the side rail**: by default Pro EQ opens in **On the picture** view — the full graph fills the panel, a small editor capsule follows whichever band dot you click, a one-tap **Spectrum** button sits at the top left, and **More** holds the band strip, analyser options, **Auto**, **Scale**, and **Out**. Click the **eye** button on the right edge whenever you want the full side rail open next to the graph.

Tip: while hovering over empty space on the graph with the spectrum on, Pro EQ highlights the strongest peak under your pointer with its exact frequency (Hz), musical note name, and level (dBFS) — making it easy to spot a ringing resonance before you cut it.

## The eight filter shapes
- **Bell**: lifts or dips a chosen frequency region smoothly around a centre point; **Q** controls how wide (low Q) or surgical (high Q) the bump or dip is.
- **Low shelf**: lifts or lowers everything below a chosen frequency evenly — great for adding sub weight or thinning a boomy low end.
- **High shelf**: lifts or lowers everything above a chosen frequency evenly — ideal for adding airy sparkle or softening bright cymbals.
- **Low cut** (high-pass): removes everything below the chosen frequency cleanly using a true Butterworth slope (**6** to **48 dB/oct**); **Reso** adds a gentle bump right at the cutoff corner if raised above 0.71.
- **High cut** (low-pass): removes everything above the chosen frequency cleanly (**6** to **48 dB/oct**) to tame fizz, push sounds back, or create muffled/underwater effects.
- **Notch**: carves a deep, narrow slice out of one offending frequency (such as hum or metallic ring) without dulling the notes around it.
- **Band pass**: keeps only a window around the chosen frequency and rolls off both lows and highs — classic for telephone, radio, and filtered build-up effects.
- **Tilt shelf**: pivots the entire tonal balance around a centre frequency like a see-saw — raising **Gain** brightens the highs while gently lowering the lows; lowering **Gain** warms the lows while darkening the highs.

## What each control does, in sound terms

### Direct graph gestures
- **Click a dot**: selects that band and opens its editor capsule (or shows it in the side rail). **Shift-click** adds or removes dots from a multi-band selection.
- **Drag a dot**: moves **Freq** (left/right) and **Gain** (up/down). Hold **Shift while dragging** to lock Gain and sweep Frequency only. When multiple dots are selected, dragging any one of them moves all selected bands together.
- **Drag empty space**: draws a selection box to select several bands at once.
- **Scroll on a dot** (or anywhere on the graph with bands selected): widens or narrows **Q** (or steps **Slope** on Low/High cut). Hold **Shift and scroll** on a **Dynamic** band to adjust its **Range**.
- **Double-click empty space**: creates a new band where you clicked (up to 12 bands). **Option/Alt-click** empty space creates and immediately drags a new **Bell** band.
- **Double-click a dot**: bypasses or re-enables that band.
- **Right-click a dot**: opens a quick menu for filter shape, slope (on cuts), **Stereo / Mid only / Side only**, **Make dynamic / static**, **Solo band**, **Bypass / Enable**, and **Delete band**.
- **Right-click empty space**: lets you add any of the 8 filter shapes right at the pointer — and when the analyser is on, gives direct access to the **Analyser display** settings below it.

### Band strip and band editor
- **Band chips (`1` to `12`) and `＋`**: shown in the **More** drawer (or top of the side rail). Click a chip to select that band (**Shift/Cmd-click** to select several), tick its checkbox to turn the band on or off, or click **＋** to add a new Bell band in the widest open gap on the graph.
- **Solo**: lets you hear *only* the frequency slice around the selected band (as a band-pass filter) so you can sweep for harshness, mud, or resonances by ear. Only one band can be soloed at a time.
- **✕ (Delete band)**: removes the selected band.
- **Shape buttons**: the eight filter icons (**Bell**, **Low shelf**, **High shelf**, **Low cut**, **High cut**, **Notch**, **Band pass**, **Tilt shelf**).
- **Freq**: centre or cutoff frequency, **20 Hz to 20 kHz**. The readout also shows the nearest musical note so you can tune cuts and boosts to your song's key.
- **Gain** *(Bell, Low shelf, High shelf, Tilt shelf)*: amount of boost or cut, **-30 to +30 dB** (default **0 dB**).
- **Q** (shown as **Reso** on Low/High cut; hidden on Tilt shelf): width or sharpness of the band, **0.10 to 18.0** (default **1.0** on Bells, **0.70** on shelves/cuts). Higher **Q** makes a narrower, more surgical curve; on cuts, raising **Reso** above 0.71 creates a resonant peak right at the cutoff.
- **Slope** *(Low cut and High cut only)*: steepness of the roll-off — **6, 12, 18, 24, 36, or 48 dB/oct** (default **24 dB/oct** on initial cuts, **12 dB/oct** on newly added cuts). Gentle slopes (6–12 dB/oct) sound natural; steep slopes (24–48 dB/oct) wall off sub rumble sharply.
- **Stereo / Mid / Side**: chooses where the band acts in the stereo field — **Stereo** (left and right equally, default), **Mid** (centre mono content only, marked **M** on the dot), or **Side** (stereo width difference only, marked **S** on the dot).
- **Dynamic** (switch, for Bell, shelves, and Tilt): turns the band into a level-reactive dynamic EQ band. A shaded bar on the dot shows its live movement range.
  - **Range**: maximum extra cut or boost when the band triggers, **-24 to +24 dB** (default **-6 dB**). Negative values duck louder moments (like a de-esser or mud tamer); positive values expand or lift louder hits.
  - **Thresh**: level at which the band starts moving, **-60 to 0 dB** (default **-24 dB**). Lower it to make the band react more easily; raise it so it only moves on the loudest peaks.
- **Multi-band bar** *(when 2 or more bands are selected)*: **Off**, **On**, **Gain 0**, and **Delete** act on all selected bands at once.

### Whole EQ, Analyser, and Sidechain
- **Presets**: 47 ready-made curves grouped by **Init**, **Vocals**, **Drums**, **Bass**, **Instruments**, **Master**, **Creative**, and **Psytrance**.
- **Sidechain** *(in the side rail, below Presets)*: chooses which sound drives any **Dynamic** bands — **Own sound** (default) or another track tapped **After its effects**, **After its fader**, **Before its effects**, or **After** a specific device on that track. Static bands are unaffected; only Dynamic bands listen to the sidechain.
- **Spectrum** *(on-the-picture button)* / **Analyser (`Off` / `Post` / `Pre+Post`)** *(in **More** or the side rail)*: shows the live spectrum of the sound passing through Pro EQ. **Post** (default) shows the EQ'd output; **Pre+Post** overlays the original input in soft grey behind the post-EQ blue curve so you can see exactly what your EQ changed.
- **Analyser display (`…` button next to `Pre+Post`, or right-click empty graph)**:
  - **Analyser speed**: **Slow**, **Medium** (default), **Fast**, or **Very fast** — controls how quickly the spectrum rises and falls.
  - **Resolution**: **Low**, **Medium** (default), **High**, or **Maximum** — smoother curves for broad tonal balance, or sharp spikes for hunting narrow resonances.
  - **Tilt**: **0, 3, 4.5 (default), or 6 dB an octave** around 1 kHz — tilts the display so balanced pink-noise-like music looks roughly flat across the screen (visual only; does not alter the audio).
  - **Range**: **60, 90 (default), or 120 dB** vertical display span.
  - **Peak line**: **Off** (default), **Hold** (slowly falling peak trace), **Freeze** (keeps the highest peak permanently), plus **Reset the peak line**.
- **Auto** *(in **More** or header)*: automatically compensates output volume for the average gain of your EQ curve so boosts don't fool your ears into thinking "louder = better" (and shows the live offset in green at the bottom left of the graph).
- **Linear** *(Linear phase switch)*: switches from standard zero-latency minimum-phase filters to a zero-phase linear-phase filter so bands change levels without bending timing/phase between frequencies — especially clean for mastering and parallel processing. Adds **2048 samples** of latency (about 43 ms at 48 kHz), which the mixer compensates automatically; quick dynamic bands also glide slightly more gently in this mode.
- **Scale** *(in **More** or bottom of the side rail)*: scales every band's static Gain proportionally from **-200 % to +200 %** (default **100 %**). Dial down to 50 % to make an aggressive curve twice as subtle, or go negative to invert boosts into cuts. **Double-click** the slider to reset to **100 %**.
- **Out**: final output trim from **-12 to +12 dB** (default **0.0 dB**). **Double-click** the slider to reset to **0.0 dB**.

## Four quick recipes (starting points)

1. **Clear mud and make room for kick & bass (on synths, pads, or leads).** Turn on Band 1 (**Low cut**) at **120–150 Hz** with **24 dB/oct** (or **300 Hz** on wide pads and FX). Add a gentle **Bell** cut of **-2 to -3 dB** around **250–400 Hz** (Q **1.2**) to remove boxy build-up, and lift a **High shelf** around **10 kHz** by **+1.5 dB** for open top end.
2. **Smooth vocal clarity with dynamic de-essing.** Start from **Vocals > Vocal clarity** (Low cut **90 Hz** at **24 dB/oct**, -3 dB Bell at **300 Hz**, +2.5 dB Bell at **3.2 kHz**, +3 dB High shelf at **11 kHz**). Add one more **Bell** at **6.8 kHz** (Q **2.5**, Gain **0 dB**), switch **Dynamic** on, set **Range** to **-8 dB** and **Thresh** around **-32 dB** so sharp "S" sounds tuck down only when they jump out.
3. **Wide, clean master polish (Mid/Side + Linear phase).** Turn on **Linear** and **Auto**. Add a **Low cut** at **22 Hz** (**48 dB/oct**, **Stereo**) to remove sub-audible rumble, a second **Low cut** at **130 Hz** (**12 dB/oct**, set to **Side**) to keep the bass tight and centred, and a **High shelf** at **9–10 kHz** (**+1.5 dB**, set to **Side**) for wide, airy sparkle without making the centre harsh.
4. **Sidechained pocket for a kick or vocal (Dynamic EQ).** Put Pro EQ on a bass, pad, or guitar track and open the side rail (click the **eye**). Click **Sidechain** and pick the **Kick** or **Vocal** track (**After its effects**). Add a **Bell** at the main clash frequency (for example **60–100 Hz** for kick vs. bass, or **1.5–3 kHz** for vocal vs. synths) with Gain **0 dB**, Q **1.4**, switch **Dynamic** on, **Range** **-5 dB**, and lower **Thresh** until the dot dips cleanly only when the trigger track hits.

## If it does not sound right
- **Moving a band up and down does nothing**: check that the band's checkbox is ticked on (a dashed dot on the graph is bypassed — double-click it to turn it on), and check **More > Scale** is not at **0 %**.
- **A Dynamic band never moves**: lower its **Thresh** knob until the signal crosses it, or check the **Sidechain** selector in the side rail to make sure it is listening to the right track (and that the band is a Bell, Shelf, or Tilt — cuts and notches are static).
- **Noticeable delay while playing live keys or recording**: **Linear** phase adds 2048 samples (~43 ms) of latency. Switch **Linear** off while recording live, and turn it back on during mixing or mastering.
- **The whole track suddenly sounds thin and nasal**: one band has **Solo** switched on (marked with a gold **S** next to its dot). Select that band and click **Solo** again to turn it off.
- **No spectrum curve is moving behind the EQ**: click the **Spectrum** pill on the graph (or open **More** and switch **Analyser** from **Off** to **Post** or **Pre+Post**), and make sure audio is playing through the track.
