# On-screen wording (Ilja, 26 Dec 2026)

For every text the app shows: menus, buttons, window titles, hints, tooltips, notices, settings.

- Short. Say it in as few words as still read clearly.
- No needless "the": "Customise transport bar", "Add to selected track", "At playhead".
  Keep it only where the sentence needs it: "the same", "the others", "in the room".
- No long sentences. One idea per sentence, about 12 words at most. Cut what the screen already shows.
- A button or menu row: verb and object, 1 to 3 words: "Delete clip". Sentence case, no full stop.
- "…" only when a window follows.
- A menu row's second line only where the name alone is unclear: about 8 words at most, says what happens,
  does not repeat the name.
- An on/off row is named for the thing, not the action: "Spectrum overlay".
- The app keeps British spelling ("Customise", "Colour").

`python3 tools/native-app/check_wording.py` lists short labels that carry a needless "the"; `--fix` shortens
them, in the app and in the tests that press them by name. Long sentences it cannot judge: write those short.
