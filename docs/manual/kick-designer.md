# Kick Designer: a plain-language guide

Kick Designer is a synthesized kick drum instrument built to shape everything from tight, laser-sharp psytrance kicks and punchy 909 techno thumps to long, playable 808 basslines and sub drops. Instead of hunting through static drum samples and struggling to tune or shorten them, you sculpt the kick's pitch dive, body length, attack click, and saturation directly on a live waveform graph. It runs in both 421Thalamus and the web engine, sits in the **Drums & percussion** group of the Instrument Browser, and can also be stacked directly inside a **[Drum kit](drum-kit.md)** pad. *(Looking for synthesized snares? See [Snare Designer](snare-designer.md).)*

(Source of every name, range, and default below: the Kick Designer engine and panel in `index.html` and the native implementation in `native/instruments/kick.cpp` and `native/instruments/kick_hit.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Pick a preset** from the title bar (47 presets across Init, Psytrance, Psytrance long body, Trance, Techno, House, EDM, Hard dance, Drum and bass, Hip hop and trap, and FX) — or step through them with **‹** and **›**. A new track starts on **Zap, long body on F#**.
2. **Shape the kick directly on the live graph**: the waveform sits behind the curve, with time across the bottom. Use **Pitch / Amp** in the title bar to switch between dragging the pitch-sweep dots (white curve) and the volume-tail dots (amber curve). Click any empty spot on the graph — or press **▶** — to hear the kick immediately.
3. **Sketch custom shapes with ✎ Draw**: toggle **✎ Draw** in the header to draw your own freehand **Pitch** or **Amp** curve directly on the graph; click **Reset** to clear your drawing and return to the draggable dots.
4. **Pick a Click and add Drive**: choose one of five attack layers (**Tick**, **Snap**, **Knock**, **Noise**, **Zap**, or **No click**) beside the graph, then push **Drive** for warmth or crunch. Every hit is rendered at 4x oversampling and auto-levelled on its body, so adding Drive or Click changes the tone and punch without making the output wildly louder or quieter.

Tip: each new hit cleanly chokes the previous one in 4 ms so fast drum rolls never smear together. To put a full Kick Designer inside a **Drum kit**, click **＋ Kick designer** in the Drum kit header (or set any pad's sound dropdown to **Kick designer**), and the Kick Designer panel opens right beside the pads.

## What each control does, in sound terms

### Title bar and graph
- **Preset menu (‹ / ›)**: loads one of 47 ready-made kicks and clears any hand-drawn curve so you start cleanly from that preset's dots.
- **Show / hide sliders button** (sliders icon next to the title): folds or unfolds the parameter strip if you want to focus on the graph alone.
- **Pitch / Amp** (switch): chooses which curve is shown and edited on the graph:
  - **Pitch** (white curve, 50 Hz to 5 kHz): drag the **top solid dot** up/down for **Punch** (starting height); drag the **bottom solid dot** left/right for **Sweep** (drop speed) and up/down for **Pitch** (resting note, shown in note name and Hz); drag the **middle hollow dot** up/down for **Curve** (how sharply the pitch bends down).
  - **Amp** (amber curve, 0 to 100 %): drag the **middle hollow dot** up/down for **Body** (how full the sustain stays); drag the **right solid dot** left/right for **Length** (total hit duration).
- **✎ Draw** (toggle button): switches the graph into freehand drawing mode for whichever view (**Pitch** or **Amp**) is active. In **Pitch** mode, releasing your stroke locks **Pitch** to the note where your drawn line ends and keeps the rest of the shape relative to it — so turning the **Pitch** knob afterward still transposes your custom curve cleanly.
- **Reset** (button): clears the hand-drawn curve on the currently visible view (**Pitch** or **Amp**) and restores the draggable dots.
- **▶** (play button): auditions the kick at C1.

### Side controls (beside the graph)
- **Click** (dropdown, default **Tick**): chooses the short transient layer blended onto the first few milliseconds of the kick:
  - **Tick** — crisp 3.4 kHz ping plus bright snap; classic psytrance and modern club definition.
  - **Snap** — tighter band-passed noise burst; punchy 909, techno, and drum-and-bass slap.
  - **Knock** — low-mid woody thud sweeping down from 260 Hz; warm 808, deep house, Goa, and boom bap feel.
  - **Noise** — short burst of airy high-passed noise for dusty or organic texture.
  - **Zap** — short FM chirp diving from ~3.6 kHz for sharp electronic and psytrance laser bite.
  - **No click** — pure pitch-swept body with no extra attack layer.
- **Key track** (switch, default **off**): when **off**, every MIDI note plays the exact same kick at your **Pitch** setting. When **on**, notes on the keyboard or piano roll transpose the kick semitone by semitone (**C1** plays your set **Pitch**) — ideal for pitched 808 basslines and melodic tom-like fills.

### Knobs / sliders
*(Defaults shown below are for a fresh Kick Designer track, which opens on **Zap, long body on F#**.)*
- **Pitch**: the note the kick settles on after its pitch drop, **A-1 (27.5 Hz) to A1 (110 Hz)** in semitone steps (default **F#0 / 46 Hz**). Tune this to your song's key — most club kicks sit between **E0 (41 Hz)** and **A0 (55 Hz)**.
- **Punch**: how high the pitch sweep starts at the instant of impact, **80 to 4000 Hz** (default **3000 Hz**). Low values (115–350 Hz) feel soft, deep, or 808-like; mid values (400–900 Hz) give classic house and techno chest punch; high values (1500–3500 Hz) produce the crisp laser snap of psytrance.
- **Sweep**: how long the pitch takes to fall from **Punch** down to **Pitch**, **8 ms to 300 ms** (default **50 ms**). Short sweeps (25–45 ms) sound tight and snappy; longer sweeps (80–150 ms) sound booming or hardstyle-like; 200–300 ms creates sub drops and laser FX.
- **Curve**: how steeply the pitch drops at the start of the sweep, **0 to 100 %** (default **78 %**). Lower values glide down evenly (more audible tonal sweep); higher values plunge quickly out of the highs so the kick locks onto its sub note fast and clean.
- **Length**: total duration of the kick before it fades to silence, **80 ms to 2.00 s** (default **300 ms**). Short hits (95–140 ms) clear the way for fast 16th-note rolling bass; medium hits (240–380 ms) suit house, techno, and offbeat grooves; long hits (1.0–2.0 s) make booming 808s and sub drops.
- **Body**: fullness of the kick's weight after the attack, **0 to 100 %** (default **22 %**). Low values taper quickly into a slim, tight tail; high values hold full volume longer before fading for heavy sub weight.
- **Click**: level of the selected **Click** attack layer, **0 to 100 %** (default **45 %**). Turn up to help the kick cut through dense mixes and stay clear on small speakers; turn to 0 % for a smooth sub thump.
- **Drive**: warm anti-aliased saturation over the whole kick, **0 to 100 %** (default **28 %**). 0–20 % keeps a pure sine sub; 25–55 % thickens the body and adds warmth; 70–100 % pushes into distorted industrial techno, hardstyle, and gabber grit.
- **Level**: overall output level of the kick, **0 to 100 %** (default **90 %**).

## Four quick recipes (starting points)

1. **Tight 145 BPM psytrance kick (clears a rolling bass).** Start from **Full-on, tight on G** (or dial in): Pitch **G0 (49 Hz)**, Punch **2400 Hz**, Sweep **40 ms**, Curve **80 %**, Length **135 ms**, Body **2 %**, Click **50 %** (**Tick**, or switch to **Zap** for extra laser bite), Drive **28 %**, Key track **off**. The tail is 20 dB down before the first 16th-note bass hit at 145 BPM.
2. **Classic punchy 909 techno / house kick.** Pitch **G0 (49 Hz)** or **A0 (55 Hz)**, Punch **420 Hz**, Sweep **40 ms**, Curve **45 %**, Length **300 ms**, Body **25 %**, Click **55 %** (**Snap**), Drive **45 %**, Key track **off**. Shorten **Length** to ~240 ms for faster grooves or push **Drive** to 75–85 % for hard techno.
3. **Playable 808 sub kick (hip hop & trap).** Pitch **F0 (44 Hz)**, Punch **140 Hz**, Sweep **50 ms**, Curve **30 %**, Length **1.50 s**, Body **85 %**, Click **15 %** (**Knock**), Drive **22 %** (or **85 %** for distorted phonk), and switch **Key track** **on**. Play your bass line around **C1** in the piano roll — each new note cleanly chokes the previous 808 tail.
4. **Custom laser or gated kick (freehand drawing).** Start from **Plain sine kick**, select **Pitch**, turn on **✎ Draw**, and sketch a dramatic swoop or stepped drop down to your root note. Then switch to **Amp** and draw a crisp gate or double-bounce envelope. Click **Reset** whenever you want to return that view to the standard dots.

## If it does not sound right
- **Kick and rolling bass fight (muddy low end)**: shorten **Length** (to roughly 105–140 ms at 145 BPM) and lower **Body** (0–15 %), or try a preset in the **Psytrance** group instead of **Psytrance, long body**. Match **Pitch** to your bass's root note.
- **Kick disappears on laptop or phone speakers**: raise **Click** (40–65 %) with **Tick**, **Snap**, or **Zap**, and add 20–40 % **Drive** so the kick has audible midrange harmonics.
- **Every MIDI note plays the same pitch when you want a melodic 808 (or vice versa)**: check the **Key track** switch next to the graph. **Off** locks every note to one drum pitch; **on** transposes around **C1**.
- **The draggable dots are gone from the graph**: a hand-drawn curve is active on that view (**Pitch** or **Amp**). Click **Reset** in the title bar to go back to the smooth dot controls, or turn **✎ Draw** on to keep editing it freehand.
- **Need to shape the kick inside a Drum kit**: select the kick pad and click **＋ Kick designer** (or set the pad's sound menu to **Kick designer**) so the full Kick Designer panel appears next to the pads.
