# Fortuan 4:2:1

A digital audio workstation for Mac and Windows, written in C++: the UI is drawn with Skia, the sound engine is 421Thalamus.

## What it does
- Arrange, record and mix audio and MIDI tracks, with a clip launcher, a piano roll, automation on every parameter, time stretching and pitch editing.
- Comes with its own instruments and effects (each has a page in [docs/manual](docs/manual/index.md)) and hosts VST3 and CLAP plug-ins, with ARA.
- Works with MIDI controllers, among them the Ableton Push 1.
- Splits songs into stems and checks a mix on your own computer. An AI assistant is optional and uses the service you choose.

## Download
It is free.
- **Windows 10 or 11 (64-bit):** get [Fortuan from the Microsoft Store](https://apps.microsoft.com/detail/9P05V47HX6KB). Microsoft signs that copy, so Windows opens it without a warning, and the Store keeps it up to date.
  - Without the Store: unzip `Fortuan-Native-windows-x64.zip` from the [Releases page](https://github.com/Audio-lab-DAW/Fortuan421/releases/latest) and run `Fortuan Native.exe`. It can be newer than the Store's copy, but it is not signed yet, so Windows asks first: More info > Run anyway.
- **Mac (Apple Silicon and Intel):** unzip `Fortuan-Native-mac-universal.zip` from the [Releases page](https://github.com/Audio-lab-DAW/Fortuan421/releases/latest) and move `Fortuan Native.app` to Applications. The first time, allow it in System Settings > Privacy & Security > Open Anyway.

**To remove it,** uninstall it like any Store app, or delete the folder `Fortuan Native` (Windows, without the Store) or the app (Mac).
Without the Store there is no installer, and settings stay in
`%APPDATA%\Fortuan Native` on Windows and `~/Library/Application Support/Fortuan Native` on the Mac until you delete that folder too.
Your songs are your own files and stay where you saved them.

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

## Code signing policy
See [Code signing policy](docs/code-signing-policy.md) and [Privacy policy](PRIVACY.md).

## Licence
Fortuan is free software under the GNU General Public License v3 or later (`GPL-3.0-or-later`). See [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md) for third-party parts.
