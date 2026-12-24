# The wall of the splash

`native/app/res/splash/wall-torch.jpg`, `wall-lamp.jpg` and `wall-signs.jpg` are one hieroglyph wall in three lights: the
torch alone, what the cartouche adds at its full glow, and what the signs it lights up add. `native/app/frame/wall.cpp`
mixes them live. The wall is clip M1 ("the cartouche wakes", wall T1) that Ilja picked on 24 Dec 2026, drawn sharper: the
same signs at the same places, 1920 x 1080 instead of the clip's 1280 x 720.

Another wall:

    python3 bake.py --tools <hieroglyph art tools> T1 ../../../native/app/res/splash

- The art tools (`engine.py`, `glyphs.py`, `styles.py`) are in the project's files: `splash-wall/` has the ones used here,
  `hieroglyph-art/tools/` the newest. They need numpy, Pillow, the font Noto Sans Egyptian Hieroglyphs (OFL) and the logo's
  SVG; the paths to both are at the top of `glyphs.py`.
- `--layout` is the width at which the signs were chosen (1280 for the clips, 2400 for the stills): the same number gives
  the same signs.
- `wall.cpp` expects the cartouche in the middle and 373/1280 of the wall wide (`kLogoW`). A wall with the logo somewhere
  else needs its own numbers there.
- A wall with a light the three pictures do not have (a beam, waves through the signs) needs more than these files.
