# Task RI (5 Dec 2026): the round icon, as big as Orion's

The user (22:04 Brussels): the logo as a full-size circle in the Dock like Orion's, and on Windows a transparent background with the circle
touching the sides. `python3 tools/icon-lab/ri/ri.py` writes it (marks from `tools/icon-lab/fortuan/geom.py` on a navy disc);
`python3 tools/icon-lab/ri/check.py` checks it.
- **Mac, app running:** `dock-icon.png` (desktop/ and here) is the disc, 868 of 1024 px wide, transparent corners (a circle needs about 5 %
  more than the 824 px squircle to look as big). main.js sets it at run time; a picture set at run time is drawn as given.
- **Mac, bundle (Finder, Launchpad, the Dock while closed):** `icon.icns` stays task RN's navy squircle. macOS 26 and 27 draw every bundle
  icon as a squircle and put a round one, shrunk, on a grey plate; Icon Composer offers circles only for watchOS.
- **No Assets.car by default:** main.js sets the Dock picture only when the app has no Assets.car, so `scripts/build-mac-icon.sh` now compiles
  nothing (and deletes an old build/Assets.car) unless `FORTUAN_GLASS_ICON=1`; package.json no longer names Assets.car or CFBundleIconName.
  `mac-icon/AppIcon.icon` is kept for that opt-in.
- **Windows:** `icon.ico` (here and build/: app, taskbar, Start menu, shortcuts, installer, uninstaller) 16 to 256, the disc edge to edge,
  transparent corners, 16 to 32 pixel-fitted. Picker default `fortuan` round too; the other picker icons and `doc.*` unchanged.
- Previews: `tools/icon-lab/ri/previews/`.

# Fortuan 4:2:1 icon assets (task RN, 5 December 2026)

The user (5 Dec, 03:55 Brussels): "we're using this exact logo for all our shortcut icons on Mac and Windows for the app". The reference
picture is `docs/brand/fortuan-app-icon.png` (a navy rounded square #1a1f3f, a gold centre dot #e2c85e inside a white ring, faint grey
middle and outer rings, a white arc on the right half of the middle ring and on the top right quarter of the outer ring).
- The vector: `tools/icon-lab/fortuan/fortuan-icon.svg` (numbers in `geom.py`); `python3 tools/icon-lab/fortuan/ship.py` writes every file
  (icon.icns 16 pt to 512 pt @2x, 16 and 32 pixel-fitted; icon.ico 16 to 256; `fortuan/AppIcon-<n>.png` and `fortuan/full-<n>.png`;
  the DMG background `build/background.png` and @2x; the song file icons `doc.*`; favicons and PWA icons; `fortuan-icon.png` for the
  plug-in host next to 421Brain; the Icon Composer document `mac-icon/AppIcon.icon` with the fill #1a1f3f; the picker's default `fortuan`).
- `python3 tools/icon-lab/fortuan/compare.py` lays the vector over the picture at 1024 px: mean difference 2.7 of 255, 93 % of pixels within
  8 of 255, the white shapes overlap 93.5 %, the gold dot 97 % (the rest is the picture's own blur: it is 141 px wide).
- A choice of icon saved before task RN (v below 3) gives the Fortuan icon; the earlier icons stay choosable in the picker.

# AudioLab Pro icon assets: G3 "Earth and Moon" with the S3e small icon (task IC14, 28 November 2026)

The user's final picks (`docs/app-icon-round-9.md`): main **G3** (E6e-1, the Moon on its orbit in the Earth's flattened field, with
E6c-3's globe grid and both axes) in Orbit night (P2), small **S3e** (S3a with a flatter orbit; the user changed S3a to S3e at 21:14 Brussels) at 32 px and below, **E6d-1** (the magnetosphere) and **E6c-3** (the globe with two axes) in the picker.
Everything is drawn from code: `python3 tools/icon-lab/ic14/ship14.py` (round 9's `designs9.py` and `small9.py`) writes every file below.

| Size | Picture |
|---|---|
| 40 px and up | G3, its own drawing per size (round 6's levels: everything from 128 px, the grid and axes go below) |
| 32 px and below | **S3e**, pixel-fitted per point size; the 2x of 16 and 32 pt is drawn for its point size |

- `icon.icns` 16 and 32 pt (1x, 2x) S3e, 128 pt and up G3 on the Apple grid; `icon.ico` 16 to 32 S3e, 40 to 256 G3; `dock-icon.png`,
  `icon.png` G3 at 1024 on the Apple grid; favicons 16 and 32 S3e, 48 to 512 (apple-touch, PWA) G3.
- `mac-icon/AppIcon.icon`: one layer (G3 full bleed), fill #132044 for default, dark and tinted (Dark stays navy), specular off.
- Picker: group "Dipole field" starts with **Earth and Moon** (`earth-moon`, G3, the default) and **Magnetosphere** (`magnetosphere`,
  E6d-1) and **Globe and Axes** (`globe-axes`, E6c-3, added by the user at 21:08), small versions S3e at 16 and 32 and their own drawing at 48; J3 (`dipole-field`) and the other kept icons stay. The 32 icons
  the user removed in round 5 are under `hidden` in `icons.json`: not shown, files kept, a user who has one chosen keeps it (shown alone
  as "Your icon"). A user who picked J3 by hand keeps J3.

## IC6 (v0.270 to IC14): J3 "Dipole Field" with the S1 small icon

Since IC6 (the user's round 4 picks, `docs/app-icon-round-4.md`): the default app icon stays **J3 in Orbit night (P2)** exactly as
shipped in v0.270 (every picture at 96 px and up is byte for byte the v0.270 file); the small master is **S1 "Thin field"** of round 4
(the W7 crop with IC4's thin rings on the pixel grid plus J9's dipole field as one hairline pair). Everything is drawn from code:
`python3 tools/icon-lab/ic6/ship6.py` writes every file below (it reads `round3/icons3.js` for J3, J4, J6, J8, J10, `round4/icons4.js`
for M3 and M5, and `ic6/small6.js` for the small pictures).

| Size | Picture |
|---|---|
| 128 px and up | J3 (full detail); 96 px J3 at its bold level |
| 64 px and below | **S1** (`tools/icon-lab/ic6/small6.js`): the user picked it for 32 px and below; 40 to 64 px stay on the small master as in IC4 because J3's own drawing there has the fat rings the user rejected. 16 pt and 32 pt at 2x are drawn for their point size (a hair heavier). |

- Picker group "Dipole field" (12): Dipole Field (J3, default), **Dipole Field, Chart Paper** (J3 P8), Field Orbits (J4), **Field to the Edge** (M3 P2), **Field to the Edge, Chart Paper** (M3 P8), **Field Depth** (M5 P2), **Field Depth, Chart Paper** (M5 P8), Porthole Field (J6), Measured Field (J8, P2 and P8), Field Dial (J10, P2 and P8). New in IC6 in bold (`"added": "IC6"` in `icons.json`). Small versions at 16, 32, 48: the ring designs S1 (J6 in its porthole, J8 with its rulers), M3 and M5 an S1-style master of their own at 16 and 32 (orbits 1 to 1.3 px on the pixel grid, M3 with one hairline field pair to the edge) and their bold level at 48; J4 and J10 unchanged. 61 icons in all.
- macOS 26: `mac-icon/AppIcon.icon` unchanged (J3 layer, fill #132044 for default, dark and tinted: Dark stays navy). `Assets.car` is compiled on the Mac runner (desktop build; or Actions › Mac icon check by hand).

## IC4 (v0.270): J3 "Dipole Field"

Since IC4 the app icon is **J3** from round 3 (`docs/app-icon-round-3.md`): the dipole field tilted 10 degrees round the yellow nucleus,
with the thinner W7 rings at 90 % so the field shows through them, in **Orbit night** (P2: tile #132044 to #070910, rings #EAF1FF,
nucleus #FFC43C, electron #4CC9F0, field #6096FF). Everything is drawn from code: `python3 tools/icon-lab/ic4/ship.py` writes every file
below (it reads `tools/icon-lab/round3/icons3.js` and `tools/icon-lab/ic4/small.js`).

| Size | Picture |
|---|---|
| 128 px and up | J3 (full detail); 96 px J3 at its bold level |
| 64 px and below | the **small master** (`tools/icon-lab/ic4/small.js`): the zoomed, tilted W7 crop, thin rings (about 1 px at 16, 1.3 px at 32, 2.3 px at 64) at 90 %, nucleus and electron with whole-pixel sizes on the pixel grid, the ring edges on pixel centres |

- `icon.icns`: 16 pt and 32 pt (1x and 2x) the small master on the Apple grid, 128 to 512 pt J3. `icon.ico`: 16, 20, 24, 32, 40, 48, 64 the small master, 96, 128, 256 J3.
- `dock-icon.png`, `icon.png`: J3 on the Apple grid at 1024. `web-*.png` and the website's favicons: 16, 32, 48 the small master, 180 to 512 J3.
- `mac-icon/AppIcon.icon`: fill #132044 for the default, dark and tinted appearance (Dark stays navy); one layer, the whole J3 picture taken apart against that fill (`mac-icon/make_icon.py`).
- Picker: group "Dipole field" first: Dipole Field (J3, default), Field Orbits (J4), Porthole Field (J6), Measured Field (J8), Measured Field, Chart Paper (J8 P8), Field Dial (J10), Field Dial, Chart Paper (J10 P8). Each has `picker/<id>.png` (512, Apple margin), `thumb/<id>.png` (128) and `small/<id>-{16,32,48}.png` (its own small versions, used in the Windows .ico the app writes for a choice). `icons.json` has `previous_default: ocean-yellow`: a choice of Ocean Yellow saved before IC4 means the default and now gives J3.
- `shortcut/` keeps the W7 files of task AH (v0.219) as a record; nothing ships from there any more.

## Before IC4: Ocean Yellow

Final app icon: the tapered atom with a satellite electron (design code PR4), colour **Ocean Yellow**.
Ocean blue tile `#1450A8`, white rings `#FFFFFF`, yellow nucleus and electron `#FFD23A`.

## Geometry
- Optically centred: the mark's centre of weight sits at (512, 504) on a 1024 canvas, a few px above the true centre.
- Four size tiers, each drawn separately (thin lines vanish at small sizes). Ring width runs from thin side w·(1−taper) to thick side w·(1+taper):

| Tier | Used at | Ring w | Taper (thick:thin) | Nucleus / electron |
|---|---|---|---|---|
| L | 128 px and up | 44 | 0.46 (2.7:1) | 80 / 46 |
| M | 48 to 64 px | 64 | 0.60 (4:1, exaggerated) | 92 / 54 |
| S | 24 to 32 px | 80 | 0.60 (4:1, exaggerated) | 112 / 64 |
| XS | 16 to 20 px | 80 | none (taper cannot show) | 118 / 68 |

`icon.icns`, `icon.ico`, `doc.icns`, `doc.ico` and the `web-*` favicons already contain the right tier at each size.
`source/` has the tier SVG/PNG files (full-bleed `icon-*`, Apple-grid `icon-grid-*`).

## Files
| File | Goes to | Purpose |
|---|---|---|
| icon.icns | desktop/build/icon.icns | Mac app icon (Apple grid: 824 px tile, 100 px margin) |
| icon.ico | desktop/build/icon.ico | Windows app icon (16–256 px) |
| icon.png | desktop/build/icon.png | 1024 px source used by electron-builder |
| dock-icon.png | desktop/dock-icon.png | Mac Dock icon at runtime (main.js) on macOS 15 and older |
| mac-icon/AppIcon.icon | compiled to Assets.car at build time | Icon Composer icon for macOS 26: W7 on the blue in the Default AND the Dark icon style (task IC1, `docs/app-icon-mac-styles.md`). Regenerate with `mac-icon/make_icon.py`; compile with `desktop/scripts/build-mac-icon.sh` |
| doc.icns / doc.ico | desktop/build/doc.* | `.audiolab` project file icon |
| web-16/32/48/180/192/512.png | web app | favicons, apple-touch-icon, manifest |
| mark-black / mark-white / mark-colour | branding | logo without the tile |
| picker/*.png + icons.json | Settings → App icon | 49 choices; default `ocean-yellow` |

## Picker groups (icons.json)
1. **Main logo colours**: Ocean Yellow (default), Ink Electric, Charcoal Ember, Teal Coral, Navy Cream
2. Spirograph & fractal, Realistic 3D, Decades, 1950s illustration, Scientific illustration, Atom models in history (44 alternates, all with plain names; design codes kept only in `design_code`).

## `.audiolab` question-mark fix
electron-builder needs the file type exported, not only associated:
`fileAssociations[0]` keeps `icon: "build/doc"`, and `mac.extendInfo` gets
`UTExportedTypeDeclarations` for `com.audiolab.project` (conforms to `public.data`, extension `audiolab`, icon `doc.icns`)
plus `LSItemContentTypes: ["com.audiolab.project"]` and `LSHandlerRank: "Owner"` in the document type.
