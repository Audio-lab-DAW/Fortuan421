# Echo Tape: a plain-language guide

Echo Tape is a tape and analogue echo effect. Instead of repeating a sound cleanly until it fades away, each repeat passes through a chosen machine: it can warm up, soften in the highs, drift slightly in pitch, and melt into a soft haze as it recedes into the mix. It works only in 421Thalamus (the desktop app's engine; in the web engine the sound passes through untouched), and sits in the "Space & time" / "Delay & space" group.

(Source of every name and range below: the Echo Tape panel in `index.html`, the engine in `native/engine/core/dev_echotape.h`, and `docs/research-echo-tape.md`. The recipes are starting points to tune by ear.)

## In Fortuan (the native app, from 1.851)
- The picture shows the sound and its echoes over the time: what the left side plays stands above the middle line, the right side's part below it. Short times get more room than long ones. Drag the first echo sideways for **Time** (with a note value it takes the note that lies nearest), the second one up and down for **Repeats**, the ring for **Swing**.
- Under it is the tone: the first echo, and thinner the fourth, so you see how fast the repeats get dark. Drag its two points for **Cut low** and **Cut high**.
- **Mode** has five ways: One echo, Two sides, Bounce, Pattern, Eight heads. In Two sides and Bounce the right side has its own point.
- In **Pattern** the picture is the pattern: drag an echo sideways and up or down, double-click an empty place for a new one, double-click an echo to take it away (up to 16). The dashed line is where the pattern starts again: sideways it is the **Length**, up and down the **Repeats**. The preset group **Patterns** has six to start from.
- In **Eight heads** the line in the middle is one loop of tape with eight heads on it. Drag a head sideways for its place and up or down for its level; double-click it to lift it off the tape or put it back. The small ring at a head is its tone (up is thinner, down is darker) and its side (left, right). **Loop length** says how long the loop is, up to 8 beats. **Comes round** says what is recorded again: the whole loop, or only what the heads play. The preset group **Eight heads** has six to start from.
- **Empty the loop** silences what is still going round, useful when Repeats stands above 100 %.
- Controls of the other modes are pale: they do nothing in this one.
- The rest of this guide was written for the old web app; what it says about the panel can look different here.

## The idea in one minute
1. Choose a **Mode** (how the echoes are arranged: one echo, two separate left/right echoes, bouncing left and right, or a drawn pattern of taps).
2. Choose a **Machine** (the character of the echo: clean digital, smooth studio tape, worn drifting tape, dark analogue bucket delay, gritty radio, or hazy space).
3. Set **Time** (or a synced **Note**), **Repeats**, and **Blend** in the bottom dock.
4. Click **More** whenever you want rhythm feel (Swing, Lean, Pulse), stereo width, reverb-like Smear, Ducking under the dry sound, or fine tone and warmth tweaks.

You can also drag straight on the Echo Trail picture: drag the first echo bar sideways to set **Time** (this switches Time to Free), drag the second echo bar up or down to set **Repeats**, and drag the bottom dot sideways to set **Cut high**. In **Pattern** mode, drag each tap sideways to place it in the bar and up or down for its volume.

Tip: pick a Machine first, dial in **Time**, **Repeats** and **Blend**, then add **Warmth**, **Drag** and the cuts before opening **More**.

## The four modes
- **One**: a single stereo echo line. Both left and right keep their stereo image and echo together.
- **Two**: two separate echoes, one left and one right, each with its own time (**Time** / **Note** on the left, **Time right** / **Note right** on the right). Use **Cross feed** to let the two sides feed into each other.
- **Bounce**: ping-pong echo. The input is summed to mono and bounces left, then right, then left again (left uses the main time, right uses the right time).
- **Pattern**: up to 16 taps placed along a loop of 1 to 8 beats. Drag taps directly on the picture; **Repeats** repeats the whole pattern.

## The seven machines
- **Reel**: studio tape. Smooth, gently warm, only a slight darkening and very slow drift.
- **Loop** (default): three-head tape echo. Warm, mid-focused (a gentle dip around 500 Hz), with a slower motor-like pitch glide when you turn **Time**.
- **Worn**: old, tired tape. Darker, wanders randomly in pitch, loses highs quickly on every repeat, and adds audible hiss when **Age** is raised.
- **Bucket**: analogue chip delay. Gets darker automatically the longer the delay time is, with a soft chorus-like swim.
- **Clean**: digital delay. Exact, colourless repeats; changing time crossfades cleanly without a pitch glide.
- **Grit**: lo-fi radio character. Narrow mid-range band (about 400 Hz to 3 kHz), harder clip, stepped random wobble, and heavy hiss if **Age** is up.
- **Haze**: echoes with built-in **Smear** inside the feedback loop, so every repeat melts further into a soft space.

## What each control does, in sound terms

**Top bar**
- **Mode**: One, Two, Bounce, or Pattern.
- **Machine**: chooses one of the seven machines above.
- **Time** (sync selector): **Free** (milliseconds), **Note** (straight musical notes), **Dotted** (1.5x note length), or **Triplet** (2/3 note length).
- **Note**: musical delay time from **1/2** down to **1/64** (shown when Time is not Free and Mode is not Pattern).

**Front dock** (always visible along the bottom)
- **Time**: delay time from 1.5 ms to 3000 ms (default 350 ms). Turning this knob switches Time sync to **Free**. Very short times (under 20 ms) make flange or doubling; 80 to 150 ms gives slapback.
- **Repeats**: how much of the echo feeds back, 0 to 120 % (default 35 %). Above 100 % the echo runs away into a warm, self-oscillating howl kept safely under clipping by a limiter in the loop.
- **Blend**: dry/wet balance, 0 to 100 % (default 25 %). Set to 100 % when used on a return/send track.
- **Warmth**: how strongly the echo saturates, 0 to 100 % (default 35 %). Adds soft compression and harmonics on the echo only; the dry sound stays clean.
- **Drag**: tape wow and flutter, 0 to 100 % (default 25 %). Adds gentle pitch drift and chorus-like movement.
- **Cut low**: removes low rumble from the echo, 20 to 1000 Hz (default 100 Hz). Raise it to keep echoes from muddying the bass.
- **Cut high**: darkens the echo, 1000 to 20000 Hz (default 6000 Hz). Lower it so echoes sit behind a bright vocal or lead.

**More: rhythm, feel and stereo**
- **Swing**: shifts every second repeat later (+1 to +100 %, up to a triplet swing) or earlier (-1 to -100 %, shuffle).
- **Lean**: shifts the whole echo slightly behind the beat (+1 to +100 %, laid back) or ahead of it (-1 to -100 %, rushing), up to a quarter of a beat.
- **Pulse**: accents alternating repeats by up to ±6 dB. Positive emphasises odd echoes (1, 3, 5); negative emphasises even echoes (2, 4, 6).
- **Spread**: stereo width of the echo, 0 to 200 % (default 80 %). 0 % is dead mono; 100 % is normal stereo; above 100 % widens beyond the speakers.
- **Offset**: delays one stereo side slightly against the other, 0 to 25 ms (default 8 ms), for instant width in One mode.
- **Time right** and **Note right**: independent right-channel time for **Two** and **Bounce** modes.
- **Cross feed**: in **Two** mode, feeds each side's echoes into the opposite side (0 to 100 %).
- **Cross bias**: in **Two** mode, leans the cross-feedback toward left (-100 %) or right (+100 %).
- **Unlock**: switch. Nudges left and right times by tiny irregular amounts so echoes do not stack on top of each other and ring.

**More: tone, space and movement**
- **Fade**: how much darker each repeat gets compared to the one before it, 0 to 100 % (default 30 %). Lets echoes sink into the background instead of just getting quieter.
- **Tone**: tilts the echo darker (-6 dB) or brighter (+6 dB).
- **Smear**: reverb-like diffusion that softens sharp repeats into a wash, 0 to 100 %.
- **Smear size**: size of that diffused space, 0 to 100 % (default 50 %).
- **Smear place**: **After** smears every repeat equally; **Loop** puts the smear inside the feedback loop so each repeat gets washier than the last.
- **Drag rate**: speed of the wobble, 0.1 to 12 Hz (default 0.7 Hz).
- **Drag shape**: waveform of the wobble — **Machine** (each machine's own), **Sine**, **Triangle**, **Square** (stepped vibrato), **Walk** (slow random drift), or **Hold** (stepped random).
- **Drag stereo**: 0 % wobbles left and right together; positive values shift their phase apart for wide chorus; negative values run left and right at slightly different speeds.
- **Glide**: how fast the tape pitch glides when you turn **Time**, 0 to 1500 ms. At 0 ms it uses the chosen machine's built-in motor speed (fast on Clean and Bucket, slow and syrupy on Loop).
- **Age**: adds vintage tape hiss into the feedback loop, 0 to 100 % (default 0 %). Builds gently at high Repeats.

**More: saturation, ducking and levels**
- **Warmth type**: overrides the machine's saturation flavour — **Machine** (default), **Tape** (soft, smooth treble compression), **Tube** (richer even harmonics), **Clip** (harder lo-fi bite), or **Pump** (tape with a gentle breathing compressor).
- **Loop heat**: how much of the saturation happens inside the feedback loop (0 to 100 %, default 50 %), so each repeat grows dirtier.
- **Out heat**: extra gentle tape warmth on the final wet output (0 to 100 %, default 0 %).
- **Drive in**: input gain into the echo path only (-12 to +18 dB). Push it to drive **Warmth** harder without changing the dry level.
- **Level out**: output trim for the wet echo (-24 to +12 dB).
- **Duck**: pulls the echo down by up to 12 dB whenever the dry sound is loud (0 to 100 %), so the echoes bloom cleanly in the gaps between words or hits.
- **Duck release**: how fast the echo rises back up after the dry sound stops, 50 to 1000 ms (default 300 ms).
- **Kill loop**: button that empties the feedback loop immediately with a clean 10 ms fade. Handy after pushing **Repeats** past 100 %.

**More: Pattern controls** (for **Pattern** mode)
- **Pattern length**: total length of the tap pattern, 1 to 8 beats (default 2).
- **Pattern shape**: bends the tap levels or spacing automatically — **Flat**, **Decay** (gets quieter), **Rise** (builds up), **Swell** (loudest in the middle), **Dip** (quietest in the middle), or **Cluster** (bunches taps closer toward the start).
- **Pattern pan**: spreads taps across stereo — **Alternate**, **Centre**, **Wide**, **Pairs**, **Sweep right**, **Sweep left**, or **Scatter**.

## Four quick recipes (starting points)

1. **Wide behind-the-beat vocal echo.** Mode **Two**, Machine **Loop**, Time **Note**, Note **1/2**, Note right **1/2**, Repeats **30 %**, Warmth **50 %**, Drag **25 %**, Cut low **140 Hz**, Cut high **5000 Hz**, Blend **28 %**. Open **More**: Lean **+8 %**, Spread **70 %**, Tone **-2 dB**, Duck **35 %**. Warm, dreamy echoes that sit slightly back and step aside while the singer sings.
2. **Tight analogue slapback.** Mode **One**, Machine **Bucket**, Time **Free** at **110 ms**, Repeats **10 %**, Warmth **50 %**, Drag **30 %**, Blend **30 %**. Open **More**: Tone **-3 dB**, Spread **40 %**, Duck **40 %**. Adds thick retro depth to vocals, snares, or guitars without a long tail.
3. **Melting dub wash.** Mode **Bounce**, Machine **Haze**, Time **Note**, Note **1/4**, Note right **1/8**, Repeats **65 %**, Warmth **35 %**, Drag **25 %**, Blend **30 %**. Open **More**: Smear **55 %**, Smear place **Loop**, Fade **55 %**, Duck **60 %**, Spread **100 %**. Every bounce left and right dissolves further into warm ambient haze.
4. **Rhythmic stereo tap groove.** Mode **Pattern**, Machine **Reel**, Pattern length **2** beats, Repeats **25 %**, Blend **25 %**, Cut low **180 Hz**, Cut high **7000 Hz**. Open **More**: Pattern shape **Decay**, Pattern pan **Sweep right**, Swing **+25 %**. Drag 4 to 6 taps on the picture for a swinging rhythmic echo on plucks or percussion.

## If it does not sound right
- **No echo at all**: check that **421Thalamus** is turned on (in the web engine Echo Tape lets the sound pass through), and check that **Blend** is above 0 %.
- **Runaway howl that will not stop**: **Repeats** is above 100 %. Click **More > Kill loop** to clear it at once, then turn **Repeats** below 95 %.
- **Echoes clutter the lead or vocal**: raise **Duck** (30 to 60 %), raise **Cut low** (150 to 300 Hz), and lower **Cut high** (3500 to 5000 Hz).
- **Pitch swoops when automating Time**: switch Machine to **Clean** (crossfaded time changes), or lower **Glide** in **More**.
