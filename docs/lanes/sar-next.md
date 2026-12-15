# task SAR: record computer audio (cheat sheet)
Ilja, 15 Dec 2026: record whatever the computer plays (YouTube etc.) into the DAW; nothing external to install.
- Shell: desktop/sar-capture.js (flags() before ready, setup() in main.js whenReady). IPC al:sar-status / al:sar-arm / al:sar-settings / al:sar-relaunch, preload `audiolabDesktop.sar`.
  Windows WASAPI loopback; macOS 14.2+ Core Audio tap (Electron 39+ default); macOS 13-14.1 ScreenCaptureKit (features MacLoopbackAudioForScreenShare, MacSckSystemAudioLoopbackOverride); macOS 12- unsupported (status why 'old-mac').
  'display-capture' is in main.js ALLOWED; only an armed request (8 s) is answered. Info.plist NSAudioCaptureUsageDescription (package.json + make_native_test_pkg.js).
- Page: block `task SAR` (tools/edits/sar/sar_block.js + apply.py, also one filter in NB recStart). t.sar=1 marks a track; virtual input id SAR.ID through getUserMedia; lane J's recorder records it; 421Thalamus skips it; never monitored; ST11 device switch skipped.
- Song quiet while recording (S.master -60, restored at Stop / next start), UI.sarSong=true keeps it audible. After Stop: silent takes dropped, clips trimmed (-60 dB), named "Computer audio HH:MM", 24-bit WAV in OPFS "Computer recordings" = Sample browser folder id 'sarrec'.
- Entry points: track menu "Record computer audio", Record button right-click, command rec.computer. Off: UI.sarX=false; UI.sarLib=false = no Sample browser copy.
- Tests: tools/ui-tests/taskSAR.py (23 checks, fake loopback), tools/native-lab/sar/main.js (bare Electron handler check).
- Only on real machines: real loopback sound, macOS permission prompt + restart, permission kept after an ad hoc signed update, 2017 MacBook on macOS 13.
