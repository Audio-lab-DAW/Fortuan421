# The Fortuan logo

Ilja chose it on 23 December 2026. It replaces the 4-2-1 rings.

**The logo is the cartouche:** a solid pill with a wave cut out of it, and an end line on its right, like the frame Egyptians
drew around a name. The wave doubles its pitch at each third of the pill and gets quieter as it rises: half a wave, one
wave, two waves, each half as tall as the one before. That is 4 : 2 : 1 twice over.

| Where | Version | File |
|---|---|---|
| Shortcut icon (Dock, desktop, taskbar, Finder, Explorer) | the cartouche with the numbers 4:2:1 above it | `fortuan-app-icon.svg` |
| Icon at 16 to 32 px, and the logo alone | the cartouche | `fortuan-logo.svg` |
| Inside the software | the cartouche with dots under it: four, two, one | `fortuan-logo-dots.svg`; drawn live by `ui::drawFortuanLogo` with `dots = true` (`native/app/arrange/fortuan_logo.h`) |
| Settings button, left end of the transport bar | the pill alone is the whole button; under the pointer it goes a little sideways and the end line comes out in gold, and it stays so while Settings is open | `native/app/arrange/settings_mark.cpp` |

Rules Ilja set:
- The wave is cut out of a solid pill. The pill is never an outline in the main logo.
- Centred by eye, not by measure. With the dots: the pair of dots sits exactly on the middle line, and the cartouche with
  its end line a little to the left of it. The app icon (Ilja, 23 Dec 2026, 02:30): the numbers 4:2:1 are as wide as the
  pill and stand over it edge to edge, the pill a little left of the middle with the end line on its right, and all of it a
  little above the middle (`/mnt/project-files/app-icon/fortuan-logo/tools/mk11.py` has the measures).
- Colours: navy `#2c3284` to `#0f133d`, white `#ffffff` to `#cdd4fa`, gold `#ffe391` to `#e6a730` for the dots of 4:2:1.
- The axolotl is the assistant's picture, not the logo.

Kept for other places, not used yet: the line cartouche and the rope cartouche (a double line), and the golden-ratio
circles (three circles, each 1.618 times smaller than the last).

The icon's files: `python3 tools/native-app/make_icon.py` builds `native/app/res/icon/icon.icns`, `icon.ico` and
`fortuan-app-icon.png` from the two `*-master.png` pictures here; `python3 tools/native-app/check_icon.py` checks them.
