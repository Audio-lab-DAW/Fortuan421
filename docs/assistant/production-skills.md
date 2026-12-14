# The assistant's production skills (task APX, Ilja 14 Dec 2026)

Ilja asked for seven skills for the Axolotl assistant: gain staging and a mix check, EQ carving, a mastering chain per genre with a
loudness target, drum programming, arrangement, sound design recipes, and a teaching mode. This page is the research behind them
and how each one maps to Fortuan's devices. The code is the block `task APX` (tools/edits/apx/), test tools/ui-tests/taskAPX.py.

Sources are listed at the end. Numbers marked *(own)* are working values chosen here from experience where the sources give a range.

## 0. Shared pieces

**One skill registry (AIS).** Three threads teach the assistant (chords and melodies = task ACM, sidechain and glue, this one), so
they share `window.AIS`:

```
AIS.add({id, title, chips(ctx) -> [text], match(text) -> bool, run(text) -> string | Promise<string> | null,
         tools: [{name, description, inputSchema, run(input)}], sys() -> string})
```
- `run` is the built-in rule (no AI connected). It returns null when the words are not its topic. Skills run in the order added,
  ahead of the older `aiLocal` rules.
- `tools` become AI tools (`AIT[name]` + `AITOOLS`). A tool may return a Promise (the mix analyser renders audio); the assistant
  paths await it.
- `sys()` adds sentences to the system prompt (`AISYS`).
- `chips(ctx)` gives the quick buttons under the chat. ctx is `'pr'` while a clip is open in the piano roll, else `'d'`. AIS owns the
  chip row; ACM is registered as a skill.
- `AIS.teach` (switch `UI.aisTeach`, a "Teach me" toggle in the chat header): when on, skills add a short *Why* paragraph to
  their reply and the AI is told to explain each change with its numbers.

**The assistant's ears (AMX, mix analyser).** Nothing can be mixed blind. On request only it renders the song offline with the
same engine as an export (`renderMix`, one pass per track with `only` and WITHOUT the master chain at 24 kHz, plus the mix bus
and the master at 48 kHz, so peaks and the air band are true; review ASR, docs/assistant/skills-review.md), over a
window of at most 16 bars (the loop range, else the busiest stretch of the song). Per track it measures:
- sample peak (dBFS), integrated loudness (LUFS, K-weighted with the app's `kFilter`, gated like BS.1770), the loud momentary
  loudness (95th percentile of the 400 ms blocks: how loud the part is WHEN it plays, used for balance and lost tracks), crest
  factor (peak minus RMS, dB),
- energy in nine bands: sub 20-60, bass 60-120, low-mid 120-250, mud 250-500, boxy 500-1k, presence 1-2.5k, edge 2.5-5k,
  brilliance 5-10k, air 10-16k (FFT 2048, 4096 above 32 kHz, Hann, averaged power; also the density per Hz of each band and its strongest frequency),
- the strongest low frequency (for kick and bass fundamentals) and the spectral centroid.
It keeps the result until the song changes. Cost: nothing per frame, no timer, no canvas; one short render per track on request.
About 0.3 s per track for 16 bars at 120 BPM on Ilja's Mac mini class machine.

**Roles.** Every track gets a role from its instrument preset, its name and its spectrum: kick, snare, hats, perc, drums (a full kit),
bass, sub, chords, pad, keys, lead, vocal, pluck, fx, return. Roles drive priorities (who keeps a band), balance and arrangement.

## 1. Gain staging and the mix check

Fortuan's engine works in 32-bit float, so nothing clips inside a track; only the master output can clip. Gain staging still matters
because meters, compressors, Saturate, Drive and the limiter react to level, and because a mix that peaks near 0 dBFS leaves the
master chain nothing to work with (Sound On Sound, Houghton 2026; Avid; iZotope).

Working targets:
| What | Target | Why |
|---|---|---|
| Each track, peaks | -12 to -6 dBFS | room for summing; plug-ins see a sensible level |
| Each track, average | about -18 dBFS RMS (0 VU) | the analogue-style reference most devices expect |
| Mix bus (before the master chain), peaks | -6 to -3 dBFS | headroom for mastering (LANDR, MasteringBOX) |
| Mix bus, loudness | about -20 to -14 LUFS | before limiting |
| Master out | never above 0 dBFS; -1 dBTP after the limiter | streaming codecs add overs |

Checks the assistant runs (with severity):
- **Clipping:** master peak at or above 0 dBFS (red). A track at or above 0 dBFS before its fader is not audible clipping in float,
  but it makes drive and dynamics devices behave differently (yellow).
- **Low headroom:** mix peak above -3 dBFS (yellow), above -1 dBFS (red).
- **Hot track:** track peak above -3 dBFS.
- **Lost track:** its loud momentary level is more than 25 LU under the loudest track's (probably forgotten or muted by mistake).
- **Rumble:** a non-bass track with more than 15 % of its energy below 60 Hz (needs a low cut).
- **Squashed:** peak minus loudness under 6 dB on drums or a snare, under 3.5 dB on a kick; peak to loudness ratio (PLR) of the
  mix bus under 8 dB before any mastering (the limiter will have nothing left).
- **Masking:** see section 2.

Fixes:
- **Gain staging** (`fix gain staging`): ONE Gain offset on every track (`t.trim` in dB, after the devices, before the fader), also
  on tracks that rest in the measured window, so the mix peaks at -6 dBFS and the balance cannot change. The offset is limited so the
  hottest track stays under -3 dBFS; no track gets its own cut (that would change the balance). Groups, returns and the master are
  not touched, and the reply names level-dependent devices on them (compressor, saturation, limiter) whose drive changes with the offset.
- **Rough balance** (`balance my mix`, a separate ask, because it changes the balance): faders set so each role sits at a classic
  loudness relative to the kick (or the loudest drum or bass if there is no kick) *(own, from common static-mix practice)*:
  kick 0, snare and clap -2, bass and sub -3, full drum kit 0, lead and vocal -4, chords and keys -7, pluck -7, pad -10, hats -11,
  perc -12, fx -14 LU, measured as loud momentary loudness. With a vocal in a pop, R&B, rock or acoustic song the vocal is the
  anchor instead (vocal 0, kick -2, snare -2, bass -4, chords -8). A fader move is at most 6 dB per run and moves under 1.5 dB are
  skipped; capped moves are named. After that, the Gain offset again.

## 2. EQ carving (masking)

Masking: when two sounds have most of their energy in the same band, the louder one hides the quieter one (LANDR, Boris FX,
Mastering The Mix). Detection per pair of tracks and per band:
- both tracks have the band within 9 dB of their own strongest band (it matters to both),
- their levels in that band are within 8 dB of each other (neither already wins clearly),
- both tracks are playing at the same time in the analysed window.
Score = band weight (sub and bass 1.0, low-mid and mud 0.8, presence and edge 0.9, others 0.5) x closeness. The strongest pairs are reported.

Who keeps the band (priority by role, highest first):
- 20-120 Hz: kick or bass/sub, decided per genre: in trap, drill, hip-hop and dubstep the 808 or bass owns the sub and the kick keeps
  its knock (80-120 Hz) and click; in house, techno, trance, DnB and pop the kick owns 50-80 Hz and the bass sits around it
  (MusicRadar "9 ways to slot kick and bass"; iZotope EQ cheat sheet).
- 1-5 kHz: vocal > lead > snare > pluck > keys > chords > pad.
- 120-500 Hz: bass > kick body > snare body > chords > keys > pad (pads and chords give way first, they are the usual source of mud).

The moves (Pro EQ on the track that gives way, one per conflict, added to an existing Pro EQ when there is one):
| Conflict | Move on the lower-priority track | Optional move on the owner |
|---|---|---|
| kick vs bass (kick owns) | bell -2 to -5 dB (deeper the stronger the overlap), Q 2, at the kick's measured fundamental | none; a sidechain duck is the alternative |
| bass vs kick (bass owns) | bell -3 dB, Q 1.6, at the bass fundamental; keep the kick's 80-120 Hz knock | none |
| lead/vocal vs chords, pads, keys | bell -2.5 dB, Q 1.2, at the lead's presence peak (1.5-4 kHz) | +1 dB, Q 1 at the same place |
| mud (chords, pads, keys vs bass) | bell -3 dB, Q 1.4, 250-400 Hz | none |
| snare vs chords | bell -2 dB, Q 1.4, at the snare body (180-250 Hz) or crack (2-4 kHz) | none |
| hats vs lead | high shelf -1.5 dB above 8 kHz on the lead | none |
Rules: a cut is never deeper than -6 dB; a boost never more than +2 dB; boosts are always smaller than the cut that goes with them
and only happen above 1 kHz. The dip sits at the owner's measured peak frequency in that band, not at the band centre.

Low cuts by role (high-pass, 24 dB/oct; skip if the track's own lowest content is above it) *(iZotope ranges, own picks)*:
pad 150 Hz, chords and keys 120 Hz, lead 150 Hz, pluck 180 Hz, vocal 100 Hz, hats 350 Hz, perc 200 Hz, snare 80 Hz, fx 150 Hz,
reverb/delay returns 250 Hz (with a high cut at 10 kHz). Kick, bass and sub get only a 12 dB/oct cut one octave under their measured
fundamental (at most 24 to 28 Hz), so a low 808 keeps its weight.

## 3. Mastering chain per genre

Order on the master (Fortuan's devices): **Pro EQ** (correction) -> **Compressor** (glue) -> **Saturate** (colour, loud genres only) ->
**Stereo Imager** (mono bass) -> **Limiter** (true peak) -> **Meter** (target shown). This is the classic order in every mastering
guide (iZotope, Sage Audio, LANDR).

| Device | Setting | Why |
|---|---|---|
| Pro EQ | low cut 24 Hz, 12 dB/oct; low shelf 120 Hz and high shelf 10 kHz from the tonal balance (max +/-2 dB); bell 300 Hz -1 to -2 dB if mud is high | correct, don't redesign |
| Compressor (the Glue Compressor when that device exists) | ratio 2:1, attack 30 ms, release 150 ms or auto, knee 6 dB, threshold 3 dB under the measured loud level (1 to 2 dB of reduction), output matched by measurement | glue: transients pass, the body is held together |
| Saturate | drive 4 / 8 / 8 % (low, mid, high) at mix 40 %, turned down until it costs at most about 1 dB of peak to loudness, output matched (EDM, hip-hop, rock, DnB) | density without more limiting |
| Stereo Imager | low band (below 120 Hz) width 0 % = mono; highs 110 % | bass mono for clubs and vinyl; a little air |
| Limiter | ceiling -1.0 dBTP (streaming) or -0.3 (club), true peak on, release 120 ms, lookahead 3 ms; input gain set by measurement | reach the loudness target |
| Meter | target = the chosen LUFS and true peak | the user sees where it landed |

Loudness targets (integrated LUFS / true peak):
| Genre | Loud master | Notes |
|---|---|---|
| Streaming (any genre) | -14 / -1 | Spotify, YouTube, Tidal normalise to -14; Apple -16; anything louder is turned down (Spotify, ROEX) |
| Pop | -9 / -1 | iZotope 2024: chart masters average -8.3 LUFS (range -11 to -6) |
| Hip-hop, trap, drill | -8 / -1 | |
| House, techno, EDM | -8 / -0.3 | club playback; the app's club target is -9 / -0.3 |
| Drum and bass, dubstep | -7 / -0.3 | |
| Psytrance | -7 / -1 | Ilja's reference analyses (app target) |
| Rock, metal | -9 / -1 | |
| R&B, soul | -10 / -1 | |
| Lo-fi | -12 / -1 | |
| Jazz, acoustic, folk | -16 / -1 | ROEX: acoustic around -16 |
| Classical, cinematic, ambient | -18 / -1 | |
The assistant asks nothing: it masters to the genre's value and says how much streaming services will turn it down (or masters to -14
when the user says "for streaming" or "for Spotify").

How it reaches the target (review ASR): every stage before the limiter is level matched by measurement, so only the limiter makes
the master louder (the Compressor and Saturate add level by themselves: a default Saturate is +18 LU, which is how the first version
landed 2 dB over its own target). Then: render the loudest 8 bars through the chain, measure integrated LUFS, change the limiter gain
by the difference, repeat (at most 5 passes) until within 0.3 LU. The Clipper goes before the limiter only when the peaks would
otherwise go more than 6 dB into it. The reply says the landed LUFS, how many dB the limiter takes off and the PLR, and warns when
the limiter works hard. `level match` turns the master's output down to the mix's own loudness for an honest before/after;
`full loudness` puts it back.

Tonal balance: commercial masters fall about 4.5 dB per octave above 100 Hz on an averaged spectrum (that is why Fortuan's Meter slope
defaults to 4.5; iZotope Tonal Balance Control, Sonible). Bass-heavy genres (hip-hop, trap, EDM, DnB, dubstep, reggaeton) sit about
+3 dB above that line below 120 Hz; acoustic and jazz about -2 dB. The analyser compares the DENSITY per Hz of each band against
that line (band sums fall only 1.5 dB per octave; comparing sums to the 4.5 line always read "too much low, too little high") and
sets the shelves (limit +/-2 dB, half the difference: mastering corrects, it does not redesign).

## 4. Drum programming

Step grid: 16 steps per bar, step 1 = beat 1, steps 5, 9 and 13 = beats 2, 3 and 4. Velocity: accents 0.95-1, normal 0.8,
off-beats 0.7, ghosts 0.3-0.45. Swing (MPC style): the even 16ths move later; 50 % = straight, 66 % = a triplet feel. Each pattern is
1 or 2 bars and is written on a drum kit track (Fortuan's kit: kick 36, rim 37, snare 38, clap 39, closed hat 42, pedal hat 44,
open hat 46, conga 47, shaker 48, crash 49, cowbell 50, ride 51, toms 41/43/45; custom kits are mapped by pad type).

| Genre | BPM | Kick | Snare / clap | Hats | Extra | Swing |
|---|---|---|---|---|---|---|
| House | 120-128 | 1 5 9 13 | clap 5 13 | open 3 7 11 15, closed 16ths soft | shaker 16ths | 56 |
| Deep house | 118-124 | 1 5 9 13 | clap 5 13, rim ghosts | open 3 7 11 15 | conga 8 12 | 58 |
| Techno | 125-140 | 1 5 9 13 | clap 5 13 (soft) | closed 16ths, open 3 7 11 15 | rim 4 11 | 52 |
| Trance / psytrance | 138-148 | 1 5 9 13 | clap 13 | open 3 7 11 15, closed 16ths | ride 16ths | 50 |
| Hardstyle | 150-160 | 1 5 9 13 (long) | clap 5 13 | open 3 7 11 15 | | 50 |
| Trap | 130-150 (half time) | 1, 8, 11 (bar 2: 1 4 11) | clap 9 | closed 8ths with 1/32 rolls at steps 7-8 and 15-16 | open hat 16 | 50 |
| Drill | 140-145 | 1 4 11 (bar 2: 3 8 11) | snare 9 (bar 2: 13), the drill signature: beat 3, then beat 4 | hats in threes (1 4 7 9 12 15) with rolls | | 50 |
| Boom bap | 85-95 | 1 4 11 (bar 2: 1 8 11) | 5 13, ghost 16 | closed 8ths | | 60 |
| Lo-fi hip-hop | 70-90 | 1 8 11 | 5 13, ghosts 7 15 | closed 8ths soft, open 15 | shaker | 63 |
| Drum and bass | 170-176 | 1 11 | 5 13, ghosts 8 10 | closed 8ths, ghosts | ride | 52 |
| Jungle / breakbeat | 160-170 | 1 3 11 | 5 13, ghosts 8 10 16 | closed 16ths | | 54 |
| Dubstep | 140 (half time) | 1 11 | snare 9 | closed 8ths, triplets | | 50 |
| UK garage (2-step) | 130-136 | 1 11 (bar 2: 1 8 11) | 5 13 | closed 16ths, open 3 11 | rim 8 | 62 |
| Reggaeton (dembow) | 88-100 | 1 5 9 13 | snare 4 7 12 15 | closed 8ths | | 50 |
| Afrobeats | 100-115 | 1 7 9 15 *(tresillo-ish)* | rim 4 7 12 15, clap 13 | shaker 16ths | conga 3 11 | 55 |
| Amapiano | 110-115 | 1 5 9 13 (soft) | clap 5 13 | shaker 16ths, open 15 | log drum on the bass track | 57 |
| Pop / rock | 90-130 | 1 9 11 | 5 13 | closed 8ths | crash on bar 1 | 50 |
| Funk | 95-110 | 1 3 11 | 5 13, ghosts 8 10 | closed 16ths, open 15 | | 54 |
| Jersey club | 140-145 | 1 5 9 12 15 | clap 5 13 | closed 8ths | | 50 |
(Native Instruments drum patterns guide; Splice genre patterns; EDMProd drums guide; LANDR "10 drum patterns"; Attack Magazine.
The table is in the code as `APX_DR`.)

Fills (last bar of every 4th or 8th bar, by phrase length): replace the last 4 steps (or 8 for a big fill) with a 16th snare roll
(velocity rising 0.5 -> 1.0) or a tom run (high, mid, low), trap = 1/32 and triplet hat rolls instead, techno = a clap flam or rim
roll; a crash on beat 1 of the next phrase. Humanize: +/-8 ms timing and +/-6 % velocity on everything except the kick on the beat.

## 5. Arrangement

Phrases are 8, 16 or 32 bars so DJs can mix them (Berklee, Mixed In Key, MusicRadar). Templates (bars):
| Style | Sections |
|---|---|
| Club (house, techno, tech house) | Intro 16, Groove 16, Breakdown 16, Build 8, Drop 16, Break 8, Drop 2 16, Outro 16 |
| EDM / future bass / big room | Intro 8, Verse 16, Build 8, Drop 16, Break 8, Build 8, Drop 2 16, Outro 8 |
| Dubstep / bass music | Intro 16, Build 8, Drop 16, Break 16, Build 8, Drop 2 16, Outro 8 |
| Drum and bass | Intro 32, Drop 32, Breakdown 16, Build 8, Drop 2 32, Outro 16 |
| Trance / psytrance | Intro 32, Build 16, Breakdown 32, Build 16, Climax 32, Outro 32 |
| Pop / hip-hop / trap song | Intro 8, Verse 16, Hook 8, Verse 16, Hook 8, Bridge 8, Hook 8, Outro 8 |
| Lo-fi / chill | Intro 4, A 16, B 16, A 16, Outro 4 |

Who plays where (roles x section kind): intro = drums without the kick in pop, kick + hats + perc in club styles, a filtered pad or
chords; groove/verse = drums + bass + chords; build = chords + lead hint + snare roll + riser, kick out in the last bar; drop/hook/
climax = everything; breakdown/bridge = chords, pad, lead, no kick or bass; outro = mirror of the intro.

Transitions (Fortuan tools): a riser over the last 8 (or 4) bars of every build (`add_fx_hit` riser); a snare roll on the drum kit
in the build (quarters -> 8ths -> 16ths, velocity rising); a filter sweep on chords and pads through intros and builds (clip
automation of cutoff 0.25 -> 1); a one-beat gap before each drop (everything muted for the last beat); an impact and a crash on beat 1
of each drop; a downer at the start of each breakdown. Second drop: same material plus an extra layer, never a plain copy (the
assistant varies the drums' fill and adds the hook an octave up when there is a lead).

Material: the bars where most tracks play together (or the loop range) are the song's main loop. Each track's clips in that loop are
copied into every section its role plays in. Sections are written to the section lane. One undo step undoes all of it.

## 6. Sound design recipes

Recipes use Fortuan's own instruments: Wavetable (unison up to 5 voices, detune up to 60 cents, stereo width, filter, sub, noise),
Sub (pure sine bass with pitch drop and drive: 808s), Acid, and the basic synth presets, plus effects from the device list.
| Recipe | Instrument and settings | Effects |
|---|---|---|
| Warm pad | Wavetable saw, 5 voices, detune 14, width 80, cutoff 1400, A 0.9 s, R 2.5 s | Chorus 0.3 Hz mix 35; Hall 4.5 s mix 35 low cut 200; Pro EQ low cut 150 |
| Dark pad | Wavetable square-ish, 4 voices, detune 10, cutoff 700, A 1.2 s, R 3 s, noise 4 | Hall 6 s mix 40; Low-pass 2500 |
| Airy strings | Strings preset, cutoff 4000, A 0.4 s, R 1.4 s | Chorus mix 25; Hall 3 s mix 30 |
| Reese bass | Wavetable saw, 2 voices, detune 28, width 0, cutoff 650, reso 2, sustain 1 | Drive 30; Chorus 0.15 Hz mix 20; Stereo Imager lows mono |
| Wobble bass | Reese recipe | Auto Filter LFO 1/4, depth 70 |
| Sub bass | Sub, pure sine, glide 0.04 | Saturate low band 10 % |
| 808 | Sub, pitch drop +12 st over 0.06 s, drive 25, long release 0.5 s | Saturate 20 %, Clipper -3 dB |
| Supersaw lead | Wavetable saw, 5 voices, detune 22, width 100, cutoff 7000 | Chorus mix 30; Hall 2.2 s mix 18; Timeless delay 1/8 dotted mix 15 |
| Pluck | Pluck preset (decay 0.2, no sustain), cutoff 3500, reso 4 | Echo delay 1/8 mix 20; Space reverb mix 20 |
| House stab | Square lead, cutoff 2200, decay 0.15, no sustain | Chord device (minor 7); Space reverb mix 25 |
| Acid line | Acid preset, cut 450, reso 21, env 78, accent 70 | Drive 25; Echo 1/8 dotted mix 15 |
| Lo-fi keys | Soft keys | Bitcrusher 12 bit mix 30; Chorus mix 20; Low-pass 4500 |
| Bell | Basic triangle, decay 1.2, no sustain, cutoff 8000 | Hall 3 s mix 30 |
| Riser | FX track riser over 8 bars | (arrangement tool) |
A recipe either makes a new track (default) or, when the user says "make this one warm" with an instrument track selected, applies
the effect part to that track.

## 7. Teaching mode

Teaching mode makes the assistant say *why* after every change, in one to three plain sentences with the numbers (for example "Cut
3 dB at 60 Hz on Bass: the kick's fundamental lives there, so now the kick punches through and the bass keeps its 100 Hz body").
Every skill keeps a short why next to each action. The toggle is a "Teach me" chip and the setting `UI.aisTeach`; "explain what you
did" lists the last changes and their reasons even with teaching off. The AI path gets one system prompt sentence asking for the same.

## Devices Fortuan is still missing (answered to Ilja 14 Dec)
1. The analyser above (built here). 2. Tonal balance / match EQ (built here as analysis + Pro EQ settings). 3. A dedicated glue (bus)
compressor with auto release (the Compressor stands in; the sidechain and glue thread decides). 4. A drum bus device (Saturate +
Transient Shaper stand in).

## Sources
- iZotope, Mastering trends 2024: https://www.izotope.com/en/learn/mastering-trends
- ROEX, What LUFS should I master at: https://www.roexaudio.com/blog/what-lufs-should-i-master-at
- Sound On Sound, gain stage at -6 or -18 dBFS: https://www.soundonsound.com/sound-advice/q-should-gain-stage-6dbfs-or-18dbfs
- iZotope EQ cheat sheet: https://www.izotope.com/en/learn/eq-cheat-sheet
- LANDR, frequency masking: https://blog.landr.com/frequency-masking
- MusicRadar, 9 ways to slot kick and bass: https://www.musicradar.com/tuition/tech/9-ways-you-can-use-eq-to-slot-your-kick-and-bass-together-639143
- Native Instruments, drum patterns: https://blog.native-instruments.com/drum-patterns/
- Splice, drum patterns for different genres: https://splice.com/blog/drum-patterns-different-genres/
- Mixelite, EDM song structure bar by bar: https://mixelite.com/?p=42865
- iZotope, Tonal Balance Control: https://www.izotope.com/en/learn/leveling-up-your-mastering-workflow-with-tonal-balance-control
- Native Instruments / Attack Magazine reese bass guides: https://blog.native-instruments.com/reese-bass/
