# The Windows installer (Fortuan-Windows.exe)

Made with Inno Setup 6.7 from the same folder the update zip carries, so an installed copy and an unzipped one hold the
same files and the app's own updater works on both.

| File | What it is |
| --- | --- |
| `fortuan.iss` | The installer: one page with Install, the folder and two tick boxes behind Options |
| `make_installer.ps1` | Unpacks the zip, fetches Inno Setup at a fixed version and checksum, compiles |
| `test_installer.ps1` | Installs without a window, looks at the PC, runs the installed program's own check, installs over it, removes it. `-Shots` saves pictures of the real pages |
| `make_art.py`, `art/` | The pictures, drawn from the app icon in `docs/brand` |

Rules it keeps:

- **Just for the user who installs** (`%LOCALAPPDATA%\Programs\Fortuan`): Windows never asks for an administrator, and
  the app may write in its own folder, which the updater needs. `/ALLUSERS` on the command line installs for everyone.
- **`AppId` never changes.** Windows knows the installed copy by it; a new installer replaces the old copy through it.
- **Uninstall removes the whole folder**, also what updates added, and leaves settings and songs alone.
- **The shown name is a define** (`/DAppName`). The program file is still `Fortuan Native.exe`: the updater starts it by
  that name, so renaming it is a change to the app, not to the installer.
- **Songs open with a double-click** (`.421`, ProgID `Fortuan.Song`). The app takes the path as its first argument
  (`songArgument` in `platform/win/main_win.cpp`); a copy that is open already gets it through `WM_COPYDATA`, so two
  copies never share the sound card.
- Without a window: `Fortuan-Windows.exe /VERYSILENT /SUPPRESSMSGBOXES`, and `/TASKS=""` for no shortcut and no songs.

Not done yet: the version in the Apps list stays the installed one after the app updates itself; the workflow
`Installers` builds from the newest published zip and does not put the file on the release page.
