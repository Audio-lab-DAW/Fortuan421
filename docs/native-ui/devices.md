# Fortuan Native: devices and the browser drawer (stage 9)

Code: `native/app/devices/`. Check: `build/fortuan_native_devices_test --out DIR --ids docs/ids-devices.txt` (CI: native-ui.yml, Linux + Windows).

## Device description format (catalog)
- `devices/catalog.json` is made from the page's own tables by `tools/native-ui/devices_dump.py` (headless Chrome over index.html:
  FXDEF, FXPRE, FXSEL, PHY.reg, PRESETS, FBG/IBG, FXDESC) and compiled in (`cmake/Embed.cmake`, name `devices/catalog.json`).
  Re-run it when a device, parameter or preset changes on the page: `AL_CHROME=/usr/bin/google-chrome python3 tools/native-ui/devices_dump.py`.
- `Catalog::get()` gives `DeviceDef`s: params (min, max, default, unit, log, label, dial or slider), choices (lists and on/off),
  tabs -> sections -> params/choices, presets (page folders "Group|Name" become submenus), group + colour, family.
- Tabs: the page's own tabs/sections where it has them (Monolith, Topograph, Lattice, Resonant Matter, Filament, Cortex...);
  otherwise one page, or tabs of at most 8 controls when a device has more than 10.
- `DeviceState` = what a song keeps per device: values by key, choices as text, on, last preset.

## One panel engine (`panel.h`)
- Ilja's standard: picture left (196 x 150, never grows), parameters right, presets top-left of the parameter side (prev, menu,
  next) with the tabs next to them. Header: power, Map button (modulators), fold, remove; device colour line on top.
- Dials sit on the stage 5 dial screens (`DialRow`, 6 per row); choices beside two rows of dials or under one row.
- Values leave through `DeviceHost::changed(state, key)`; the song/engine wiring is the host's job (arrangement screen).
- `DeviceChain`: instrument + effects + "+ Add effect" in one sideways-scrolling row; track tabs above devices off by default.

## Pictures (`pictures.h`)
- Pure functions of the values, one per family (dynamics curve, filter response, echo taps, reverb tail, grains, black hole,
  LFO, drive curve, bit steps, spectrum/tuner/loudness, stereo field, notes, pitch line + formant, modes/string/surface,
  synth wave + ADSR, drum steps, sample). Repainted only when a value changes; no timers or canvases.
- Touch engine (basic): dragging on a picture moves its pair of parameters (`touchPair`), numbers show while touching.

## Browser drawer (`browser.h`)
- Instruments | Effects (Samples and Chord sets are their own drawers, task BTS). Search, groups in colour, cards = the device's
  own picture as thumbnail; click selects, double-click / Add / Enter in search = live add (`onAdd`); Cards = full window (`onCards`).

## Not done yet
- Hooking the chain and drawer into the arrangement screen (needs stage 6's song layer to write device values and the engine).
- Bespoke instrument pictures (Proxima Centauri, Orbit, Element 115...), Pro EQ band editor, modulators tab, preset wheel,
  hide/show motion, live meters inside analysis pictures (meter pass), saved user presets.
