# Canvas: a plain-language guide

Canvas is a **sheet you paint sound on**. Left to right is time, up and down is pitch, bright is loud. A line runs over the picture, and every one of its
192 rows is a pure tone of its own. Paint a line and you hear a note; paint a slope and it glides; paint a cloud and it is a cloud.

## In a minute
1. **Play a note.** The line runs over the picture and you hear what it touches. C3 plays the picture as it stands; other keys move it up or down.
2. **Paint** on the sheet with the mouse, also while it plays. Hold **Shift** to wipe, or click **Wipe** under the sheet.
3. Under the sheet are the brush's three sliders: **Size**, **Loud** and **Side** (warm paint sounds left, blue paint right; the deepest notes, below about 80 Hz, stay in the middle whatever you paint).
4. **Rows on** (Chord lane, Song key, Own scale, MIDI track): whatever you paint now lands on the notes of your song.
5. **Drop a photo or a sound file on the sheet**, or use the Photo and Sound buttons.

## The picture
- **Picture**: 28 ready-made ones, from 4:2:1 and Mountains to an Empty sheet. What you painted is called "yours" and is saved with the song and with your own presets.
- **Photo**: a PNG or JPEG becomes the picture. Light is loud. A drawing on white paper is turned round by itself, so the lines sound and the paper is silent.
- **Sound**: your sound lies under the picture and plays as it is. Paint over a place and your paint sounds there instead; wipe a place and it is silent there. **Sound** (`0 to 200 %`) sets how loud it is. The first 24 seconds of a mono file or 12 of a stereo one are used.
- **Reverse**, **Upside down**, **Clear**: the whole sheet at once.

## The line
- **Lasts** (1/4 to 16 bars, or free: then **Length**, `0.05 to 60 s`) and **Speed** (`0.125 to 8 x`): how long it takes over the sheet.
- **Line goes**: left to right, right to left, there and back, or it **stands still** and holds one moment of the picture. **Position** moves where it starts or stands; turn it with an LFO and you play the picture by hand.
- **Begins**: with every note, or with the song, so that it is always at the same place in the bar. **Then**: again and again, or it ends after one time.
- **Keys**: a key **moves the picture** up and down, or the **rows land on the keys you hold** (any picture then plays your chords, and the line goes on when the chord changes), or the keys **only play it** as it is painted.

## The rows
- **Rows on**: Free (every tone, also between the keys), Every semitone, or the notes of the Chord lane, the song's key, a scale of your own or a MIDI track.
- **Lowest note** and **Range**: which notes the sheet reaches from bottom to top. Drag the two dots at the left edge.

## How it is painted
- **Colour** (`0 to 100 %`): every tone gets overtones, from a pure sine to a bright wave. **Tilt** makes high rows louder or softer. **Bright** closes the top.
- **Soft edges**: at 0 a stroke starts within a thousandth of a second; higher, it fades in and out. **Joined lines**: a slope is one gliding tone and not a row of steps.
- **Contrast** drops the faint places. **Focus** keeps only the middle of every thick stroke.
- **Ring** (`0 to 10 s`): tones go on ringing after the line has passed, low ones longer. **Pluck**: every stroke is struck like a string and dies away.
- **Drift**, **Breath**, **Vibrato**: small movements of pitch and loudness, from alive to windy.
- **Even** (`0 to 100 %`): keeps a full sheet about as loud as a single line.
- **Attack**, **Release**, **Width**, **Space**, **Velocity**, **Seed**, **Tune**, **Fine**, **Volume** as you expect them.

## Good to know
- Every dial can be automated, moved by an LFO and learned from a MIDI knob.
- A photo with much black in it sounds clearer than a bright one. Try **Contrast** and **Rows on: Song key**.
- For drums and basses: a short **Length**, **Then: Ends**, and paint thick at the left edge.
