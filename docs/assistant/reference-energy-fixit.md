# Assistant skills: fix-it list, reference track match, energy map (task ARF, 14 Dec 2026)

Three skills in the shared registry (window.AIS). All run only when asked, a question never edits, and every edit is one undo step.
The numbers below are the assistant's working rules. They are starting points chosen to be safe, not measurements of taste; change them in
tools/edits/arf/arf_block.js.

## Fix-it list
A mix check (AMX_HOOKS.analyze) turned into numbered items, most urgent first. One item = one move.

| Finding | Shown when | The move |
|---|---|---|
| No headroom | mix peak above -3 dBFS before the master chain (red above -1) | the same Gain on every source track (also one that rests in the bars heard), so the mix peaks near -6 dBFS; faders untouched |
| Master clips | master output at 0 dBFS | Limiter drive down (by ear when there is no limiter) |
| Hot track | a track still above -3 dBFS after the move above | Gain on that track to about -6 dBFS |
| Rumble | more than 15 % of a non-bass track's energy below 60 Hz | 24 dB/oct low cut by role (pad 150, lead 150, pluck 180, hats 350 Hz ...) |
| Masking pair (top 4) | from the mix check | -2 to -4 dB bell, Q 1.4, on the track with the lower priority (vocal, lead, kick, bass win over chords, pad, FX) |
| Lost track | loud moments more than 25 LU under the loudest track's | fader up, at most 6 dB |
| Squashed drums, dense mix | drums and snare: peak under 6 dB over the loud-part RMS (kick 3.5 dB); mix: peak to loudness under 8 dB | by ear (ticks without an edit) |

Tick = applied (one undo step). Untick = plain undo while the item is the newest edit; otherwise only the item's own values are put back.
An undo in the app opens the item again, because "done" is read from the song.

## Reference track match
Joins the Reference tracks panel (its list, band reading, loudness match and Shift+X flip). A file picked or dropped on the chat is added to that list.

- What is compared: 16 bars of the mix after the master chain (the loop range, else the busiest bars) against the loudest stretch of the reference of the same length.
- How: both are measured the same way (third-octave bands of mid and side, 8192 samples, Hann) and each is normalised to its own loudness, so a louder master does not read as "more of everything".
- Shown: loudness (LUFS), peak to loudness, nine tonal groups, side against mid under 140 Hz, 140 Hz to 2.2 kHz and above, and the share of the low end.
- Moves: only for differences of 2 dB or more, and only half of the difference: cuts at most 3 dB, boosts at most 2 dB, wide (Q 0.7 on the master, 1.0 on a track).
  A surplus goes to the track that leads that band by 3 dB or more; otherwise to a Pro EQ at the start of the master. Sub and bass move together, so do the top two groups (shelves).
- Width: lows wider than -18 dB side against mid (and 4 dB wider than the reference) = mono below 120 Hz on the master Stereo Imager. Highs 4 dB narrower = high width 110 to 125 %.
  A mix that is mono up there gets a by-ear item: an imager cannot widen what does not differ between left and right.
- Loudness comes last (after tone and width): master to the reference loudness, kept between -16 and -6 LUFS, -1 dBTP ceiling.
- A/B: the card's button switches the panel to the reference and back; the panel plays it at the loudness of the mix.

## Energy map
Joins the energy arc (loudness, tracks playing and brightness per beat) and reads the clips for who plays in which bar. The song's own sections are used when they cover 80 % of it;
otherwise sections are found from the level in 4 or 8-bar blocks. Levels are on the song's own scale (0 = its quietest bars, 100 = its loudest).

| Finding | Shown when | The fix |
|---|---|---|
| No contrast | under 3 LU between quiet and loud bars and the same number of tracks throughout (32 bars or more) | an 8-bar break near the middle: drums and bass out, downer, 4-bar riser, impact |
| No break for too long | 48 bars or more and over 90 s at full level with the kick | the same break, on a phrase line inside that stretch |
| A later peak lands weaker | 1.5 LU or more under the first peak, or fewer tracks | by ear, naming the parts that are missing |
| A peak nothing announces | no FX clip, no gap in the kick, no rise and no automation in the bars before it | 4-bar riser, drums out for the last bar, impact |
| Filter open too early | a cutoff ramp reaches the top 4 bars or more before the peak | one ramp that ends on the peak's first beat |
| Full start / full ending | first or last section at full level (songs of 48 bars or more) | bass and lead out for the first or last 8 bars (16 from 96 bars) |
| No change for long | 32 bars and 60 s with the same tracks | drums out for one bar, an impact on the next |

Each finding carries its bars; the card's Bar button moves the playhead there, and Energy lane shows the arc under the sections.
