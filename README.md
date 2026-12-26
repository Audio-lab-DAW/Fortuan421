![Fortuan](docs/store/0-logo-wall.jpg)

# Fortuan (alpha)

**Fortuan is an open source DAW, now in alpha.** Record, make beats and melodies, mix your song and play it live. Free for Windows, Mac and Linux, written in C++: the UI is drawn with Skia, the sound engine is 421Thalamus.

```
( /\/\/\~~~ ) |
F O R T U A N   -   A L P H A
```

**[Get it from the Microsoft Store](https://apps.microsoft.com/detail/9P05V47HX6KB)** · [Releases for Windows, Mac and Linux](https://github.com/Fortuan-Audio/Fortuan/releases/latest) · [Manual](docs/manual/index.md)

## Features

**Arrange and record**
- Audio and MIDI tracks
- Marquee: stretch, tilt or bend many tracks at once
- Advanced automation with ready shapes
- Time stretching and pitch editing
- Piano roll with quantize and swing

**Sound**
- 49 built-in instruments
- 100 built-in effects and MIDI tools
- Modulators that move any dial
- Your own VST3 and CLAP plug-ins, with ARA

**Mix**
- A Mixer you set up your own way
- Mix in 3D: place every sound in a room around you
- Mix check
- Split a song into vocals, drums and more, on your computer

**Play live**
- Launch clips live
- Ableton Push 1 with 30 short lessons
- Chord memory
- MIDI and MPE controllers
- Stream Deck and Loupedeck support

**Make it yours**
- Shortcuts from nine other DAWs
- A tool on every mouse button
- Themes

**Free and private**
- No account, no ads, no tracking
- Your songs stay on your computer
- Open source (GNU GPL, version 3 or later)

This is an alpha: still in development, so expect rough edges.

The AI assistant is optional. It answers questions and changes your song when you ask, and is off until you connect an AI service with your own key. AI answers can be wrong, and you can undo what an answer changed. Some AI tools download their model the first time you use them.

## Pictures

![Reshape everything at once](docs/store/1-transform-box.jpg)

![Mix in 3D](docs/store/2-mix-in-3d.jpg)

![49 instruments built in](docs/store/3-instruments.jpg)

![Get creative with effects](docs/store/4-effects.jpg)

![Advanced automation tools](docs/store/5-automation.jpg)

![Make the Mixer your own](docs/store/6-mixer.jpg)

![Play your song on a Push](docs/store/7-push-and-lessons.jpg)

![Keep the shortcuts you know](docs/store/8-shortcuts.jpg)

![Put a tool on every mouse button](docs/store/9-mouse-buttons.jpg)

![Your tools on real buttons](docs/store/10-stream-deck-and-loupedeck.jpg)

## Download
It is free. The Windows and Mac downloads on GitHub are not signed yet, so the computer asks once before the first start: [how to answer it](docs/install.md).
- **Windows 10 or 11 (64-bit):** get [Fortuan from the Microsoft Store](https://apps.microsoft.com/detail/9P05V47HX6KB). Microsoft signs that copy, so Windows opens it without a warning, and the Store keeps it up to date.
  - Without the Store: unzip `Fortuan-Native-windows-x64.zip` from the [Releases page](https://github.com/Fortuan-Audio/Fortuan/releases/latest) and run `Fortuan Native.exe`. It can be newer than the Store's copy, but it is not signed yet, so Windows asks first: More info > Run anyway.
- **Mac (Apple Silicon and Intel):** unzip `Fortuan-Native-mac-universal.zip` from the [Releases page](https://github.com/Fortuan-Audio/Fortuan/releases/latest) and move `Fortuan Native.app` to Applications. The first time, allow it in System Settings > Privacy & Security > Open Anyway.
- **Linux (64-bit PC, 2022 or newer):** get one of these from the [Releases page](https://github.com/Fortuan-Audio/Fortuan/releases/latest).
  - `Fortuan-Native-linux-x64.AppImage` runs on every distribution: allow it in its Properties to run as a program, then double-click it.
  - `.deb` for Ubuntu, Debian and Mint, `.rpm` for Fedora and openSUSE: open it to install.
  - `.flatpak` and `.snap`: for those who prefer them. They are kept apart from the rest of the computer, so they find fewer plug-ins.
  - Fortuan does not update itself on Linux yet. Download the new file and open it the same way.

**To remove it,** uninstall it like any Store app, or delete the folder `Fortuan Native` (Windows, without the Store) or the app (Mac).
Without the Store there is no installer, and settings stay in
`%APPDATA%\Fortuan Native` on Windows and `~/Library/Application Support/Fortuan Native` on the Mac and `~/.config/Fortuan Native` on Linux until you delete that folder too.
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
