# Fortuan on Linux

```
sudo apt install g++ ninja-build cmake cargo pkg-config libfontconfig1-dev libasound2-dev libcurl4-openssl-dev libdbus-1-dev \
  libgl-dev libegl-dev libxkbcommon-dev libx11-dev libxext-dev libxcursor-dev libxfixes-dev libxi-dev libxrandr-dev libxss-dev \
  libxtst-dev libwayland-dev wayland-protocols
SK=$(tools/native-app/fetch_skia.sh linux-Release-x64 ~/skia)
cmake -S native/app -B build -G Ninja -DFN_LINUX_APP=ON -DSKIA_DIR="$SK" -DVST3_SDK_ROOT=<Steinberg's vst3sdk>
cmake --build build --target fortuan_native && build/fortuan
tools/native-app/linux/package.sh build dist      # AppImage, .deb, .rpm
```

Without `FN_LINUX_APP` only the checks are built; they need none of these libraries and play on the null device.

| File | What it does |
|---|---|
| `main_linux.cpp` | window, input, frame clock, dialogs (SDL3), drawing (Skia on OpenGL) |
| `x11.cpp` | what only Xlib can answer |
| `midi_linux.cpp` | MIDI through ALSA's sequencer. Ports are named as on Windows, because the controller profiles know those names |
| `net_linux.cpp` | libcurl, and the API keys in `keys.json`, readable by the user only |
| `input_devices_linux.cpp` | the mice and the keyboard, for Settings > Shortcuts |
| `native/common/alsa.cpp` | sound: "System sound" is ALSA's `default` (PipeWire or PulseAudio), the other devices are the cards themselves |
| `native/engine/plug/plug_ui_x11.cpp`, `native/host/run_loop.cpp` | plug-in windows, and the timers and files plug-ins wait for |

- The window is an X11 window, on a Wayland desktop through XWayland: VST3 and CLAP plug-ins on Linux only know how to draw into one. `FORTUAN_WAYLAND=1` gives a Wayland window without plug-in windows.
- `main_thread.h`: work from other threads goes to the main thread with `onMain()`, which wakes the loop.
- Missing: macro devices such as a Stream Deck (`decks/deck_io_none.cpp`), updates by the app itself (`Host::appPath()` is empty, so it never looks).
- The Flatpak and the Snap keep plug-ins and folders behind their walls; the AppImage, the .deb and the .rpm see everything.
- Flathub takes no packaging made with AI, so there is no Flathub entry in this repository. `tools/native-app/linux/flatpak.sh` makes a file to download.
