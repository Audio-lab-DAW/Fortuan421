# Themes

One look, any colours. Every theme has the same flat shapes (design-language.md); what a theme chooses is five numbers,
and every colour of the app is worked out from them. Built 24 December 2026 from Ilja's picks (sliders and saved themes,
the look of seven other programs as colours, a code to share, five extras).

## The five sliders and the code

| Slider | Range | What it does |
| --- | --- | --- |
| Brightness | 0 to 100 | from black to paper. Up to 54 the theme is dark, from 55 it is light; nothing in the middle, where no writing can be read |
| Contrast | 0 to 100 | how far panels, controls, lines and writing stand apart |
| Warmth | -100 to 100 | greys with a hint of blue, or of amber |
| Colour | 0 to 100 | how vivid the track colours are. 100 shows them as they are in the song, less brings them into one band |
| Accent | 0 to 360 | the hue of values and lit buttons |

Each bar runs smoothly, in steps the eye sees as even, and its handle is a light frame with the picked colour inside.
Contrast shows a line on its ground, one grey at the left and black on white at the right. A small mark under Brightness shows where
the theme turns light, one under Warmth its middle.

The theme code is those numbers in a row: `FT-22.50.0.100.262` is Dark. A sixth number is there for a ground the sliders
cannot say (1 the blue of a blueprint, 2 the green of a blackboard, 3 an accent without colour, 4 strong clips: nearly their
full colour on the same greys); the saved themes use it.
`parseThemeCode` refuses what is no code and clamps what is out of range. **The meaning of the numbers is fixed**: codes
are sent around, so a change to the maths must keep an old code looking the same.

## Where things are

- `core/ui/theme_maker.*`: `makeTheme(code, flags)` gives the whole `Theme`; `builtInThemes()` is the list of saved
  themes. The maker keeps its promises for every place of the sliders and `theme_test` measures them: writing 7 to 1 on
  panel, control and ground, quiet writing and the writing on lit buttons 4.5 to 1, a control apart from its panel.
- `core/ui/theme.*`: the `Theme` struct, `Theme::load(id or code)`, `pageC()`, `litColor()`.
- `frame/settings_theme.*`: Settings > Look > Theme: the saved themes, the sliders, the code, themes of one's own
  (setting `look.ownThemes`, a list of name and code), a theme from a picture.
- `frame/frame.cpp`: `applyLook()` decides what the app wears; day and night, Stage in the Live view, the accent of the
  selected track.

The setting `look.theme` holds the id of a saved theme or a code.

## The saved themes

- **Dark** (default), **Bright dark** (Ilja's pick of 25 December 2026, first made for the Microsoft Store pictures: lighter
  panels, a dark song area, clips in nearly their full colour), **Light** (a bright room), **High contrast** (weak eyes, a bad screen, a projector), **Stage**
  (black, dim writing, for a dark room and OLED screens).
- **Like other software**: Live, Logic, FL Studio, Cubase, Bitwig, REAPER, Pro Tools. Colours only, no copied shapes. They
  bring their own colours for new tracks; "Also recolour the tracks" gives them to the tracks that are there.
- **More** (folded away): the colours of the themes from before, under their old ids, so a setting of an earlier version
  still finds its theme.

To add one: a line in `builtInThemes()`. There are few on purpose; a theme needs a practical reason.

## The extras

| Setting | What it does |
| --- | --- |
| `look.follow`, `look.dayTheme`, `look.nightTheme` | a theme for the computer's light mode and one for its dark mode. A theme picked by hand becomes the one of the half that is on |
| `look.stageLive` | the Live view wears Stage, leaving it brings the picked theme back |
| `look.safe` | Mute light yellow, Solo blue, Record magenta, levels from blue over yellow to magenta: apart for the three kinds of colour blindness (`theme_test` measures it) |
| `look.accentTrack` | the accent takes the hue of the selected track, in four short steps, then it rests |
| `theme.fromPicture` | a PNG, JPEG or WebP gives a theme; a picture can also be dropped on the Theme page |

## For drawing code

- Take a colour from `Theme`, never write one (check_colours.py counts). A lit button names its colour through
  `litColor()` (`Face` and the lamps do), so the accent and the colour-blind colours reach it.
- Light or dark is `Theme::light`; `inkOn(face)` gives writing for any solid colour.
- Sizes and corners are the same in every theme, so a change of theme only paints again (`Window::setTheme`); nothing is
  laid out while a slider is dragged.
- The hidden id `classic` is the old look with glass and soft shadows. Only tests of that code use it.
