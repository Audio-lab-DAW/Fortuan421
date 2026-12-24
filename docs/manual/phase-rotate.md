# Phase Rotate: a plain-language guide

Phase Rotate shifts the **phase** (wave alignment angle) of a track at one target frequency **without changing its volume or EQ balance**. Its main job is lining a bassline up with a kick drum so the low end adds together with solid punch instead of cancelling out and sounding thin or hollow — and it pairs directly with Fortuan's **Kick and bass lab**, which can measure the clash and dial in the best angle in one click. You can also use it to tame lopsided waveforms (brass, saw basses, vocals, kicks) so peaks sit lower before a [Clipper](clipper.md), [Compressor](compressor.md), or [Limiter](limiter.md).

Phase Rotate runs identically in both **421Thalamus** and the **web engine** (a single zero-latency stereo all-pass filter), lives under **Stereo & utility** in the left **Effects** browser, and appears in the Mixer's effects rack as **`PhsRot`**.

*(Want to shift a track's arrival time equally across all frequencies in milliseconds or samples? Use [Sample Delay](sample-delay.md). Want to duck the bass volume underneath the kick instead of rotating phase? Use [Ducker](ducker.md) or [Sidechain](sidechain.md).)*

(Source of every name, range, and default below: `ND('ftrot')`, `FTROT_Q`, `ftRotF0`, `ftRotRun`, `ftKbBest`, `ftKbRotate`, and `FTKB_TIP2` in `index.html`, plus `lfosh::PhaseRot` in `native/engine/core/dev_lfosh.h` and `native/engine/core/fx_defaults.h`. The recipes are starting points to tune by ear.)

## The idea in one minute
1. **Drop Phase Rotate onto a track (usually your bass, or click `Rotate the bass` in the Kick and bass lab).** A new Phase Rotate starts at **`Shift: 0°`** and **`Reference: 50 Hz`**, with flat level across every frequency.
2. **Read the phase curve display:**
   - **Header readout:** shows **`PHASE`** followed by **`<Shift>° later at <Reference> Hz, level unchanged`**.
   - **Blue phase curve (`20 Hz` to `1k`):** shows how many degrees later each frequency's wave arrives, from **`0°`** along the top down to **`360°`** along the bottom (grid lines every `90°`, with `0°`, `180°`, and `360°` emphasised).
   - **White marker dot:** sits right on the curve at your **Reference** frequency and **Shift** angle so you can see how the phase bends smoothly around the low end.
3. **Set Reference to the kick's pitch, then sweep Shift while listening.** Set **Reference** to your kick's tail note (commonly `40–65 Hz`), loop the kick and bass together, and slowly turn **Shift** from `0°` to `355°`. Turning either knob glides smoothly (`8 ms` in 421Thalamus, `30 ms` in the web engine) so you can sweep live without clicks until the low end locks in at its fullest.

Tips:
- **Zero latency and flat frequency response:** Phase Rotate uses a single second-order all-pass filter (`Q = 0.5`). Every frequency leaves at the exact same level (`0.00 dB` change) — only the wave timing angle rotates smoothly across frequency (approaching `0°` far below Reference and `360°` well above it).
- **One-click alignment from the Kick and bass lab:** right-click the **Fortuan logo** (or open the Command Palette) and choose **Kick and bass lab…**. The lab measures low-band phase correlation under `120 Hz` while the kick rings, tests every `5°` step from `5°` to `355°` with the exact same all-pass filter, and — whenever rotating would noticeably strengthen the low end (current correlation below `0.3` and gain of at least `+0.15`) — offers a **`Rotate the bass <N>°`** button. Clicking it inserts or updates Phase Rotate on the bass at the kick's exact pitch in one **Undo** (`⌘Z`) step and re-measures automatically.
- **Find the worst spot, then add `180°`:** human ears spot a hollow bass *cancellation* much faster than a slight boost. When tuning by ear, sweep **Shift** until the sub drops out and sounds thinnest, note that angle, and add (or subtract) `180°` for the strongest reinforcement.
- **Check peak headroom, not just tone:** rotating phase on a solo asymmetrical synth bass, kick, or vocal barely changes the perceived tone, yet it can shave `1–3 dB` off lopsided positive or negative waveform peaks — giving a downstream [Clipper](clipper.md) or [Limiter](limiter.md) cleaner headroom.
- **Compatible with Render Ahead:** Phase Rotate is deterministic and zero-latency, so tracks using it stay eligible for automatic background render-ahead.

## What each control does, in sound terms

### Header
- **Power (`⏻`):** bypasses Phase Rotate cleanly so you can A/B the kick-and-bass weight or peak meter reading before and after rotation.
- **Eye button:** folds or reopens the right-hand side rail holding the **Shift** and **Reference** knobs (starts open by default).

### Side rail
- **Shift** (`0°` to `355°`, default `0°`): how many degrees later the sound's phase arrives at the **Reference** frequency.
  - **`0°`**: essentially no low-end shift.
  - **`90°` / `270°`**: quarter-cycle rotation — often enough to rebalance lopsided sawtooth or vocal peaks or nudge a rolling bass into the pocket of a kick tail.
  - **`180°`**: flips the wave completely upside down at the Reference frequency (equivalent to polarity inversion at that frequency, while smoothly tapering back toward `0°` at DC and `360°` higher up).
  - **`355°`**: nearly a full cycle back around to the starting angle.
- **Reference** (`20 Hz` to `250 Hz`, default `50 Hz`): the frequency where **Shift** hits its exact degree angle. Set this to the fundamental frequency of your kick drum's body (for example `46 Hz` for F♯1, `49 Hz` for G1, `55 Hz` for A1, `65 Hz` for C2), or around the fundamental of the bass or vocal whose peaks you want to reshape.

### Built-in presets (12)
The right angle depends on the kick's note and the bass, so these are places to start from: load one, then pull **Shift** by ear while kick and bass play.
- **Kick and bass (8):** Straight, Turned over at F, G or A, A quarter later at F, G or A, Three quarters later at G.
- **Layers (2):** Mid bass over a sub, turned over (100 Hz) or by a quarter (120 Hz).
- **Lopsided waves (2):** Voice, a quarter (180 Hz), and Brass and leads, a third (250 Hz).

## Four quick recipes (starting points)

1. **Auto-align kick and bass in one click.** Right-click the **Fortuan logo** → **Kick and bass lab…** (or search **`Kick and bass lab`** in the Command Palette). Let the lab measure your current bar. If **`Rotate the bass <N>°`** appears, click it to place **Phase Rotate** at the end of your bass chain tuned to the kick's exact note, then toggle **`⏻`** on Phase Rotate while looping the drop to hear the low end lock together. *(If the lab also offers **`Shorten the kick`** or **`Lock the bass to the kick`**, you can combine them cleanly.)*
2. **Dial in kick-and-bass sub punch by ear.** Put **Phase Rotate** at the end of your bass track's chain (after any EQ or filter, since EQs themselves shift phase). Set **Reference** to your kick's root pitch (for example **`50 Hz`** for G1 / **`55 Hz`** for A1). Solo only the kick and bass (ideally check in mono with [Meter](meter.md)), sweep **Shift** slowly until the sub sounds thinnest and hollowest, then move **Shift** **`180°`** away from that spot.
3. **Shave lopsided peaks before clipping or limiting.** Place **Phase Rotate** right before a [Clipper](clipper.md) or [Limiter](limiter.md) on a saw bass, brass horn, or vocal track whose waveform pokes taller on one side than the other. Set **Reference** near the main fundamental (**`80–180 Hz`** for bass/low vocals, **`180–250 Hz`** for brighter leads) and turn **Shift** slowly (**`60°–180°`**) while watching the peak meter or Clipper cut strip — stop where the peak level drops most while the tone stays solid.
4. **Lock a layered sub and mid-bass without moving the groove.** When you layer a clean [Sub](sub.md) underneath a distorted mid-bass, shifting one with [Sample Delay](sample-delay.md) can make the attack feel slightly flammy. Put **Phase Rotate** on the mid-bass layer instead, set **Reference** right around the crossover region (**`90–140 Hz`**), and sweep **Shift** until the low-mid warmth blooms instead of hollowing out.

## If it does not sound right
- **I cannot find Phase Rotate in the track's `＋ Add effect` popup:** open the left **Effects** browser and look under **Stereo & utility** (click or drag it onto the track), or let the **Kick and bass lab** insert it automatically with **`Rotate the bass`**.
- **I hear no change when turning Shift on a solo track:** Phase Rotate keeps every frequency at the exact same level, so on a single isolated track the ear barely notices a tone change. Listen with the **kick and bass playing together** (especially in mono), or watch peak levels into a downstream [Clipper](clipper.md) or [Limiter](limiter.md).
- **Kick and bass lab did not show a `Rotate the bass` button:** the lab only offers rotation when low-band correlation under `120 Hz` is below `0.3` *and* a phase shift improves it by at least `+0.15`. If your kick and bass are already reasonably aligned — or if the clash is caused by an overly long kick tail rather than phase — use **`Shorten the kick`** or **`Lock the bass to the kick`** (or [Ducker](ducker.md)) instead.
- **Clicking `Rotate the bass` gave a surprising angle when a bypassed Phase Rotate was already on the track:** remove any bypassed Phase Rotate on the bass track (or turn it back on) before clicking **`Rotate the bass`**, so the lab starts from the actual audio it just measured rather than adding onto a bypassed knob setting.
- **I added EQ or another filter after Phase Rotate and the kick-bass alignment shifted again:** minimum-phase EQs and filters rotate phase too. Put **Phase Rotate** near the **end** of the bass track's chain (after EQ, filters, and saturation) and re-check alignment after big low-end EQ changes.
- **I want to shift the entire sound earlier or later in time, not rotate phase by frequency:** use [Sample Delay](sample-delay.md) (`±200 ms`, in milliseconds or exact samples) instead.
