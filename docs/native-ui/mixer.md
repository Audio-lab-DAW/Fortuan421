# Fortuan Native, stage 8: the Mixer

Task NUI stage 8 (21 Dec 2026). Code `native/app/mixer/` (`mixer.h/.cpp`, `fx_table.inc`), check `fortuan_native_mixer_test`.

## What is there
- `MixerPanel`: floats over the arrangement (under the top bar and overview), full width. Open/close: top bar **Mixer**
  button or **X**. Header: Level meters, Settings, close. Its **bottom border** drags the height; every pointer move lays
  the strips out again (no rebuild), so it follows smoothly. Strips scroll sideways (wheel/trackpad); the **Master** sits
  outside the scrolling row, pinned on the right.
- `MixerStrip`: ONE view per track that paints itself and hit-tests its parts: colour band, group bridge (the group's
  colour under the members) and folder tab on group strips, name, effect slots (power dot + short name, `+ Add`), sends
  (return name, level bar, **P** = before the fader), output button, pan screen (stereo picture + pan line), fader with
  dB ticks, meter, value, M / S. Only the meter and the stereo picture are child views (`MeterView`), drawn by the
  window's one meter pass, 30 a second.
- Short Mixer: parts drop in this order as the strip gets shorter: sends, effects, output, pan screen. The **Master
  becomes one fader with its levels inside** below a body height of 200 points (Ilja's rule).
- Per-strip width: grip on the strip's right edge (56-260), double-click = the Mixer's width again; saved as `t.mxw`
  like the page. Compact ignores it. Settings pop-up: Effects, Sends, Output, Level meters view, Compact, Strip width
  (Narrow 64 / Normal 84 / Wide 120), Reset strip widths.
- Add-effect grid: tiles by category from the page's `FXCAT` + `SDL_FX` short names (+ the effects FXCAT does not list,
  in their device group); defaults from `native/model/params.json` where known. Rebuild the table with
  `python3 tools/native-app/mixer_fx_table.py`. Slot menu: turn on/off, move up/down, add after, remove.
- Output menu: default (group or Master), Master, any group or return. Send right-click: pre / post.

## Values and the engine
- While a fader, pan or send moves: `Engine::params()` = 421Thalamus' `params` command (`vol`, `pan`, `send`, master
  `gain` with the scene's -6 dB headroom), no new scene. On release the value goes into the song (`Song::setTrackNum`,
  `setSend`...). Effects, outputs, mute/solo, pre/post and a send that did not exist yet send a new scene.
- Meters: the engine's meter line gives per-track peaks, correlation and (while the Mixer is open, `Engine::scopes(true)`)
  the last 256 frames per node (`ts`); the master as id `@master`. The stereo picture uses 64 of the 256 frames.
- `native/model/scene.h` now passes a pre-fader send as `"pre":true` (alengine `sendPre`).

## Numbers (Linux, CPU raster, 1440x900, Fractals 30 tracks, Mixer 420 pt tall)
Full redraw 16-23 ms (CPU raster; GPU is far less). Playing frame median 1.1-1.3 ms, 0.4-0.9 % of the window redrawn
(meters + stereo pictures + playhead strips). Fader drag frame 1.4-2 ms. Width drag / bottom-border drag 12-16 ms
(they move every strip: a full Mixer redraw on CPU raster). Idle with the Mixer open: 0 frames.

## Not done (follow-ups)
Mixer cables (sends/groups/sidechains dragged between channels), VCA faders, mix snapshots, routing map, headroom guard,
loudness/true peak/correlation read-outs, clipping map, the Mixer button screen, device pictures in the strips, the
Master picture, Settings-tab rows for the Mixer (the pop-up holds them for now), undo for Mixer changes (no undo stack
in the native song yet), per-strip pan/fader looks (studio themes), track icons.
