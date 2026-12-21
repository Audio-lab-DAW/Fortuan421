# Fortuan 4:2:1

A digital audio workstation for Mac and Windows, written in C++: the UI is drawn with Skia, the sound engine is 421Thalamus.

## Where things are
| Folder | What it is |
|---|---|
| `native/app/` | Fortuan Native, the app (UI, files, export, recording, plug-ins, AI tools) |
| `native/engine/` | 421Thalamus, the sound engine (linked into the app as libthalamus) |
| `native/model/` | the song model, undo, and the `.421` song file |
| `native/instruments/` | the built-in instruments |
| `native/pf-thumb/` | song pictures in Finder (Quick Look) and Explorer |
| `docs/native-ui/` | how the app is built, and what is done |
| `tools/` | engine labs, reference data and test songs |

## Build
See `docs/native-ui/app-skeleton.md`. In short: `tools/native-app/fetch_skia.sh <platform> <dir>`, then
`cmake -S native/app -B build -DSKIA_DIR=<dir> && cmake --build build`. CI (`.github/workflows/native-ui.yml`)
builds the Mac (universal) and Windows apps on every change and publishes it as the Latest release (tag `fortuan-<version>-build<run>`).

## From the old app
The web and Electron versions are retired (21 Dec 2026). Fortuan Native brings over the projects the old app handed over
(docs/native-migration.md) on its first start, and opens `.audiolab` and `.421` files directly.

## Licence
Fortuan is free software under the GNU General Public License v3 or later (`GPL-3.0-or-later`). See [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md) for third-party parts.
