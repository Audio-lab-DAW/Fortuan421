# Measured mixing checks (task AMK, 14 Dec 2026)

Six assistant skills that listen (offline render) before they suggest or change anything. Block `tools/edits/amk/amk_block.js`,
test `tools/ui-tests/taskAMK.py`. Checks only measure; a fix runs only when asked in words that are not a question.

| Skill | Ask | What it measures | What a fix does |
|---|---|---|---|
| Kick and bass phase | "check the kick and bass phase", "line up the kick and bass" | Kick and bass rendered alone where both play (up to 8 bars), low-passed at 150 Hz, at the kick hits: sum against the two side by side for as is, bass flipped, bass nudged (±8 ms), both | Flips the bass polarity (`t.phase`) and/or adds a Sample Delay (`sdly`, marked `amk:'ph'`) on the bass; renders again and reports the new sum |
| Mono and translation | "mono check", "how does it sound on a phone" | Mix with the master chain, mono vs stereo loudness and per band; per track mono drop and correlation; stereo below 150 Hz; small speaker = high pass 150 Hz, low pass 12 kHz; share of energy under 60 Hz | "make the lows mono" = master bass mono 120 Hz (`S.bmono`); "add harmonics to the Bass" = Saturate (`amk:'hm'`, low band 10 %, mix 50 %) whose output is set by measurement so the low end keeps its level |
| Vocal chain | "build a vocal chain" | Pitch region, narrow resonances (1/24 octave against one octave), mud, presence, air, sibilance frequency and 5 ms level, peak (10 ms) and phrase (300 ms) levels | Pro EQ (high pass, up to 2 cuts, mud), De-Esser, Compressor 4:1 fast, Compressor 2:1 slow, Pro EQ presence/air whose Output matches the loudness of the take (on/off A/B is fair), a ducked dotted-1/8 delay return and a plate return with sends |
| Stereo width | "check the stereo width", "stage the stereo width" | Width, mono drop, correlation, side below 150 Hz per track | Width by role (kick/sub 0, snare 80, pads 140, ...), lows mono 120 Hz where the lows are stereo, small opposite pans for centred percussion; never widens a track that cancels in mono, never past 2 dB of loss in mono (computed from side against mid), leaves a snare or vocal panned on purpose |
| Rides | "ride the vocal", "ride the lead at 50%" | 400 ms K-weighted loudness every 100 ms | Volume dots on each clip towards the median, smoothed both ways, simplified to 0.5 dB, combined with existing volume dots; a boost above +2.4 dB moves into the track Gain |
| Export check | "export check", "is it ready to bounce" | Whole song at 48 kHz as the Export window is set (tail, safety limiter, normalize): integrated and loudest 3 s LUFS, sample and true peak, clipping, clicks at start/end, cut tails, silence, DC offset, 16-bit without dither; what each platform does with it | "fix the export": limiter ceiling -1 dBTP (or the Export safety limiter on), longer Tail, 20 Hz master high pass for DC, dither on |

Platform table (approximate, from the platforms' public notes, Dec 2026): Spotify -14 LUFS / -1 dBTP (-2 dBTP for masters louder than -14; turns up only as far as peaks allow),
Apple Music -16, YouTube -14 (down only), Tidal -14, Amazon Music -14 / -2 dBTP, Deezer -15, SoundCloud and clubs: no normalisation.

Review ASR2 (14 Dec 2026, docs/assistant/skills-review.md items 30 to 35): one named track ("widen the pad", "make the kick mono") is set without a
measurement; the vocal chain's second compressor is set from a render after the first, narrow cuts skip the sung notes' harmonics; rides are read
before the track's devices. Sources disagree on SoundCloud (no normalisation, or -14 LUFS at playback).
