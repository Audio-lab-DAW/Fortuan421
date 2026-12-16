# How a glide should look in the piano roll (task GLD, Ilja 16 Dec 2026)

Ilja: "the black L's here, they don't work. It's hard to see." The slide (FT-F14a, `n.nex.ps`) was drawn as a 1.5 px
`rgba(0,0,0,.7)` line inside the note. On short notes (16ths) the first quarter of the note is 3 to 4 px wide, so a
"Drop into the note" became a near-vertical black tick: dark on a dark grid, no start point, no amount, nothing to grab.

## What other DAWs do

| DAW | How a per-note glide is shown | What helps |
|---|---|---|
| Ableton Live 11/12 (MPE) | Pitch envelope drawn **on top of the note** in pitch space (it leaves the note's row); breakpoints appear when the note is clicked; other notes go grey and their envelopes dim; value read-out on hover; hidden in Fold. ([manual](https://www.ableton.com/en/live-manual/12/editing-mpe/)) | real pitch position, selected vs others |
| Bitwig (note expressions / micro-pitch) | Expression line **drawn on the note itself**, points draggable anywhere, curved segments. ([review](https://www.admiralbumblebee.com/music/2017/06/16/bitwig-feature-review-note-expression)) | glide is part of the note |
| Cubase / Nuendo (Note Expression) | Expression curves are an **overlay on the note** in the event display; an opened note gets its own editor. ([manual](https://archive.steinberg.help/nuendo/v13/en/cubase_nuendo/topics/note_expression/note_expression_c.html)) | overlay, editor on demand |
| FL Studio | Slide notes are **marked with a small triangle**; portamento notes with a flag; the pitch travel is not drawn. ([manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll.htm)) | instant "this note slides" cue |
| Logic / Studio One / Reaper | No glide on the note: per-note pitch lives in MIDI Draw / note-controller / CC lanes under the notes. | (lanes are separated from the note) |
| Melodyne / vocal editors | Pitch drift and transitions are a line **connected to the note blob**, same colour. | note + glide read as one shape |

What makes it readable: the line goes where the pitch really goes (rows = semitones); it is in the note's own colour
with a rim, not black; it is thick enough to see at normal zoom; there is a clear end point; selected notes stand out.

## Three options

![options](glide-options.png)

- **A. Tube + tip (recommended, built).** The glide is a tube in the note's colour (half transparent body, solid
  centre line, dark rim) that grows out of the note's edge and goes to the row the pitch really starts or ends on.
  A round tip marks the far end with the amount (+2, −5). Drag the tip up or down to change the range by
  semitones; drag past the note and the slide flips (drop ↔ scoop, fall ↔ lift, up ↔ down). Note and glide read as
  one shape (Bitwig / Melodyne idea, Live's pitch-space placement).
- **B. Wedge.** A filled translucent area between the pitch line and the note's row (Live envelope look). Very
  visible on long notes, but on 16ths it is a sliver, and filled areas from many notes overlap.
- **C. Badge.** An arrow and number on the note (FL Studio). Cheapest and tidy, but you cannot see where the
  pitch goes, and it is hard to read at small row heights.

## Built (option A)

![new](glide-new.png)
![old](glide-old.png)

- Colours: unselected = track colour, selected = selection white (PNF), muted = grey. Dark rim `rgba(0,0,0,.55)` keeps
  it readable on the dark window and on light themes in the clip piano roll.
- Tube width = 45 % of a row (3 to 10 px). Labels only at rows >= 9 px and not in Lightest.
- Pressure: soft light swell along the bottom inside the note (was dark bars).
- Drag: tip hit radius 7 px, `ns-resize` cursor; one undo step; picked notes with the same slide change together.
- Cost: drawn only inside drawPR's own redraw (wrapper of FT-F14a), no loop, timer, canvas or shadow;
  `cpu_rules_check.py` ok. Works in the window and in the clip (same `drawPR`).
- Switch: `UI.gldX=false` (or the "Old glide look" button in the Slide and pressure panel) brings back the black line.
- Code: tools/edits/gld/ (block after "end task CLV"), hook `GLD_HOOKS`. Test: tools/ui-tests/taskGLD.py.
