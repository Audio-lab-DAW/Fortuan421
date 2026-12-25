# AudioLab native Mac: the build, stage by stage

The running list of the native Mac work (task NB). Plan: `docs/native-mac-plan.md`. The user's picks and the reports from their Mac: `docs/native-mac-picks.md`.

## Where it stands

| Stage | What | State |
|---|---|---|
| 0 | The proofs: one effect bit for bit, a VST3 host, the test app | done (task NM1), proven on the user's Mac |
| N1 | Native audio output and device control, as a helper the app can talk to | **done as a helper and proven on the build machine; not yet inside the app**. **N1c** (task NB-N1c, from your reports 6 and 7): `"bits":"deepest"` sets the deepest integer format the DAC offers at its rate and keeps it after a rate change; the status says how deep the wire could be |
| N2 | The bridge: the app sends its sound to the engine, with a switch back | **N2a done**: the path is proven outside the app. **N2b built**: the clock follower, the shell's and the page's side, crash recovery. **N2c done on Linux (task NB, 29 Nov, v0.369): the engine plays the project itself** (not the page's sound): the page sends the project as a scene, the engine renders it on the device and follows the page's Play, Stop, jumps and loop; the web output is muted while it plays; the switch (View menu on the Mac, command palette) is off by default. Proven: live equals the offline render sample for sample; Fractals from the real page; the real desktop app on Linux with the engine on its null device. The Mac proof waits for the packaged app |
| N3 | The engine core, devices ported family by family | **N3a done**: the core's device layer, chains and offline render; the dynamics family (limiter, gate, transient shaper, de-esser) and the Bitcrusher, **119 of 119 cases bit for bit** against the web engine (every preset) on Linux, here and on GitHub's Linux machine; the Apple Silicon run waits for a build machine. **N3b built**: the mixer (track volume, pan, the master, tracks summed) from Chromium's arithmetic, **10 of 10 scenes bit for bit** against the app's own export path on Linux, including the Bitcrusher in a track at 128 and 512 frames. **N3c done**: five more devices (chorus, stereo imager, frequency shifter, vocoder, tape stop), the browser's own maths functions carried by the engine, **240 of 240 cases bit for bit**; the same bits at any buffer size from 1 to 4,096 frames on the web engine's grid (exceptions measured and explained), the export's 512 quantum. Devices native: 13 of 42 after N3g (the sidechain pump). Next: the rest of Fractals' devices (tempo delay, plate reverb, clipper) |
| N3d | The mixer's sends, groups, returns and the master's chain | **done on Linux** (task NB-N3d): groups (also groups in groups), returns fed by sends, delay compensation, the master's gain and devices, muted and soloed tracks, all with the native devices on every track, group, return and the master. **14 of 14 scenes bit for bit** against the app's own render, one of them with every ported device on the buses at once; also under the sanitizers. The Mac job now makes the Mac's own web references (run below) |
| N3e | The Pro EQ: the first device made of browser nodes | **done on Linux** (task NB-N3e): Chromium's BiquadFilterNode ported from its source (with Chromium's own fdlibm), the EQ's graph node for node (slopes, tilt, solo, mid/side, auto gain). **289 of 289 device cases bit for bit**, 47 of them the EQ, including **all 29 distinct EQ settings of Fractals**; **16 of 16 bus scenes** (EQ on mono sources, M/S, on a return and on the master). Devices native: 11 of 42 (the EQ is on 33 of Fractals' tracks). **On Apple Silicon too** (run 46062616472, against the Mac's own Chromium): 289 of 289, buses 16 of 16, N3b's mixer 10 of 10 |
| N3f | The Compressor: Chromium's DynamicsCompressorNode | **done on Linux** (task NB-N3f): the compressor ported from Chromium 158's source (`native/engine/core/dyncomp.h`), the app's `comp` on top (`dev_comp.h`). **49 of 49 compressor cases bit for bit** (every preset, Fractals' three compressors on Kick & Bass, Drums and the master, range ends, values past the browser's ranges) at 1, 7, 33, 64, 128, 512 and 4,096 frames per call; with the export's 512 quantum 172 of 172 (compressor, EQ, limiter, Bitcrusher, chorus); **18 of 18 bus scenes** (new: the compressor on a group, a mono source, a return and the master before its limiter, its 6 ms compensated). 5 to 7 µs per 128 stereo frames. Devices native: 12 of 42. **On Apple Silicon too** (native-ci run 46072672120, against the Mac's own Chromium, every job green): **340 of 340 device cases, 18 of 18 bus scenes**, the mixer identical. Next: the sidechain pump (two more of these compressors, an oscillator, a wave shaper), the clipper (4x oversampled wave shaper), the tempo delay, the plate reverb |
| N3g | The browser's FFT, source nodes, the Sidechain pump, the Soft Clipper and the Drive | **parts 1 and 2** (another NB run, commits 5f58ef5, a78d65d): Chromium's FFT (its RustFFT wrapper, built by cargo), oscillators, constant source, the wave shaper without oversampling, the Sidechain device bit for bit. **Part 3 done on Linux** (task NB-N3g part 3): the wave shaper oversampled 2x and 4x (Chromium's up and down samplers, direct and FFT convolution) and the DelayNode, so **the Soft Clipper (on Fractals' master) and the Drive**: **61 of 61 cases bit for bit** at every call size from 1 to 4,096 frames, 182 of 182 at the export's 512 quantum, 186 of 186 with the chains (Fractals' master: compressor then clipper), **22 of 22 bus scenes**. Calls smaller than 128 frames or off the browser's grid hold one 128-frame block (2.7 ms at 48 kHz, reported for delay compensation). 19 µs per 128 stereo frames. **On Apple Silicon too** (native-ci run 46083204586, every job green: every device case and every bus scene bit for bit against the Mac's own Chromium). Devices native: 15 of 42. Next: the tempo delay and the plate reverb (Fractals' last two) |
| N3h | The tempo delay (`tdelay`, Timeless delay, on 5 of Fractals' tracks) | **done on Linux** (task NB-N3h): a DelayNode feedback loop with its delay time gliding in by `setTargetAtTime` and a wow LFO on it, ported from Chromium 158 (the AudioParam timeline, the Delay's a-rate path, the cycle run one render quantum at a time as Chromium pulls it). **43 of 43 cases bit for bit** (every preset, Fractals' four settings) at 7, 33, 128 and 512 frames per call; **142 of 142** at the export's 512 quantum; **24 of 24 bus scenes**. 9 µs per 128 stereo frames. **On Apple Silicon too** (native-ci run 46086849140, every job green: every device case and every bus scene bit for bit against the Mac's own Chromium, so the ARM path of the delay-time glide is right). Found: the app's ping-pong feeds each side back into itself, so with ping-pong on the right channel stays dry (the web engine's sound, kept; noted for the devices' lane). Devices native: 16 of 42. Fractals' last device not native: the plate reverb |
| N3i | The plate reverb (`reverb`, Space reverb: a ConvolverNode with a generated impulse, Fractals' "Plate reverb" return) | **done on Linux** (task NB-N3i): Chromium 158's ConvolverNode ported (`native/engine/core/convolver.h`: the normalisation scale, the direct and FFT stages up to 8,192 points, their pre- and post-delays, the accumulation buffer) and the app's impulse made by the engine itself from the app's own seeded random numbers (`apprandom.h`, `dev_reverb.h`), so the same seed gives the same impulse. **43 of 43 cases bit for bit** at 7, 33, 128, 512 and 4,096 frames per call; **142 of 142** at the export's 512 quantum (and at 128); **28 of 28 bus scenes** (new: the plate on a return fed by sends, a reverb on a mono track and on a group). Fractals' plate: 46 µs per 128 stereo frames (1.7 % of a core); an 8 s reverb 318 µs. CI_ROW **With this every kind of device in Fractals has a native port.** Devices native: 17 of 42. Not yet: Chromium's tail stop when a source ends (comes with clips as sources); the order in which a whole song draws its random numbers. Next: the song's sources (clips, then the instruments), so Fractals renders wholly native |
| N3j | The song's sources, parts 1 and 2: Chromium's AudioParam timeline, AudioBufferSourceNode, automated GainNode and BiquadFilterNode, and the Kick designer's hit | **parts 1 and 2 done on Linux** (task NB-N3j, 28 November 2026): **172 of 172 node cases bit for bit** (setValueAtTime, linear and exponential ramps, setTarget, value curves, the k-rate path; buffer sources started between frames, with offset, duration, stop, a 44.1 kHz buffer at 48 kHz, playback rate and detune, loops; a gain with the Kick's choke; biquads with automated frequency, Q, gain and detune; at 44.1 and 48 kHz, quanta 128 and 512) and **16 of 16 Kick hits bit for bit** against the app's own kickRender (Fractals' Kick, every click type, drive, key tracking). Math.log (LLVM's libc, vendored) and Math.tanh (the system's) now as V8 computes them, checked on 400,000 arguments each. **On Apple Silicon too** (native-ci run 46134320824, every job green: node cases, Kick hits and the maths probe bit for bit against the Mac's own Chromium). **Found for the next part:** Chromium stops a node once its input has been silent for longer than its tail (a biquad's tail ends where its response is under -90 dB, 1/32768) and freezes its state until sound returns; the compressor and the clipper on Fractals' master do the same between kicks. So Fractals' Kick track alone cannot match until the engine keeps Chromium's silence flags and tails per node (part 3, N3k), then the Kick track from the project data (part 4) |
| R7 | Review fix NB-R7: the state and edit protocol (review A10) | **done on Linux** (task NB-R7): the design (`docs/native-state-protocol.md`) and a working prototype on both sides: the engine keeps an exact copy of the project, the page sends each change as a small numbered edit that carries its own undo, the engine checks every edit and refuses one that does not fit, both sides compare a 64-bit hash. Proven with 1,000 random edits and undos on each built-in song (Fractals, the Psytrance demo, Shrine Legion): page and engine equal after every step, with the app's own undo and with the engine's. Also: edits overtaken by the engine's own change, lost lines, an engine restart, damaged save files. Nothing changes in the app yet; the hook goes in with N2c |
| R5 | Review fix NB-R5: the clock follower's quality | **done on Linux** (task NB-R5): when the engine follows the page's clock it is now flat to 20 kHz at 44.1 kHz (it took 4.2 dB off 20 kHz before), bit for bit at speed 1, learns a clock 1,000 ppm off in about a minute instead of more than five, and holds through a 25 ms stall each second without running empty. The default safety margin is 40 ms (was 30 ms, which those stalls emptied). The status now shows the worst stall and the lowest fill, so the settings page can choose the margin from measurements. Cost 0.6 % of one core's time per block. Only affects the 'follow' clock mode; 'exact' is unchanged |
| R4 | Review fix NB-R4: engine hardening | **R4a done on Linux** (task NB-R4a, `alengine` 0.5): bad samples (NaN, infinity, past full scale) never reach the DAC; the DAC's volume moves in a ramp and never louder than it has been without your yes; a format change from outside restarts the stream; dither off; every number checked; request numbers and a protocol number. Tested on the null device (43 checks, also under the sanitizers). **R4b done on Linux** (task NB-R4b, `alengine` 0.6): the engine keeps taking sound and commands when the app stops reading what it says (before, only 12,032 of 72,064 frames got in over 6 s in that case; now all of them in 1.4 s); a format change no longer waits on the system's listener thread; a race between the format restart and `status` that ThreadSanitizer found is fixed; a file at another rate than the device is refused; the page can no longer confirm a louder DAC volume by itself: the app asks you in its own dialog. 50 checks on the null device in all three builds. The Core Audio format listener is still compiled by no machine (D9) |
| R3 | Review fix NB-R3: the sound path out of the shell's main process | **done, proven with the real Electron shell on Linux** (task NB-R3): the page's sound goes to a small helper process (the feeder) that only writes it into the engine, with a bounded queue and back-pressure; a watchdog replaces a feeder or an engine that stops answering (3 s); with the main process blocked 50 or 250 ms every second every frame arrived bit for bit with no gap, where the old path made gaps; `alengine` 0.4 no longer stalls a source switch on a frozen sender. The Mac waits for D9 |
| R2 | Review fix NB-R2: the rate contract, the source hand-shake, the engine off the Mac | **done on Linux** (task NB-R2): the page must say its rate and the engine refuses any other; a device that changes rate goes silent, tells the page and resumes when the rate comes back; source switching without the 30 ms sleep (review C1, C2, C5); the engine now runs everywhere on a null device and is tested end to end on every push (24 checks, also under ASan, UBSan and TSan). The Mac build of this code waits for a Mac runner (D9) |
| R1 | Review fix NB-R1: native CI on every push | **done on Linux** (task NB-R1): workflow `native-ci.yml` builds every native target normally and with AddressSanitizer + UndefinedBehaviorSanitizer, runs the engine's selftest, the ring under two real threads (also under ThreadSanitizer), the mixer's 10 scenes and all 240 device cases against the web engine (green: 240 of 240, sanitizers 240 of 240 at 128 frames, 239 of 240 at 7 as known), and 27 bridge checks against a stand-in engine. The Apple Silicon part waits for a Mac runner (D9) |
| T1 | The shared DSP toolkit, the instruments in the engine (task NB, 29 Nov 2026, streamline N1) | **done on Linux**: `native/dsp/al_dsp.h` (state-variable filter in every mode, one-pole, ZDF ladder, PolyBLEP oscillator, LFO, 2x halfband up and down sampling, smoothers, ADSR, AR, envelope follower, saturation curves with ADAA, delay line, DC blocker); 38 'does it work' checks (`aldspcheck`). Task NB2's five instruments linked into the engine's bus graph (`albus`: a track's `inst` and MIDI `clips`), their latency compensated; `song_check.py` renders a song of Kick, Psy Bass, Acid, Drum kit and Soft pad through a limiter: every track sounds, no NaN or overs, two renders byte-identical, 60x real time. Licence: all written fresh for AudioLab from textbook methods (Zavalishin, Simper, Valimaki and Huovilainen, Parker et al.), no third-party code |
| T2 | The last X1 effects, written fresh on the toolkit (task NB, 29 Nov 2026, streamline X1, N6) | **done on Linux**: `native/engine/core/dev_nb.h`: the Low-pass filter, the Echo delay (sync or free time, feedback with low and high cut in the loop, ping-pong, a soft limit in the loop so 95 % never runs away), the Ducker (its trigger track's output reaches it through a new key input in the bus graph, which orders the trigger first and compensates the look-ahead), the Utility (gain, pan, width, mono, phase per side; also each track's trim, width and phase). With the 17 devices kept from before, **all ten X1 effects are native** (EQ, Compressor, Limiter, Filter, Delay, Reverb, Drive, Ducker, Gate, Utility). Checks: `tools/native-lab/fx_check.py`, 33 of 33 (knobs act as named, no NaN or runaway, 400 to 1,900x real time), also under the sanitizers; the test song now uses all four. Not yet: the Ducker's 'Spectral' mode listens to the lows; groups and returns are not aligned for device latency. Licence: all AudioLab's own code |
| FX | Every built-in effect in the native engine (the user, 2 Dec 20:45: by the end of the week) | **done (task NB FX, 3 Dec, alengine 0.44)**. Alengine 0.45 (run 49): send automation lanes and lane C's FX throws play in the engine, a send's level is a live value (gliding, no reload). Alengine 0.46 (run 51): lane L's Clouds (granular, `native/engine/core/dev_cld.h`, check build/alcldcheck). Alengine 0.47 (run 53): the Pro EQ's dynamic bands (lane L's SND-5a, `dev_eq.h` Det: band-pass detector on the input or the sidechain key, 30 ms steps, the stage gliding over the block) and the sidechain key for the Compressor (detector on the key, `dyncomp.h`) and the Gate; check build/aleqdyncheck 16/16. Alengine 0.48 (run 54): the Pro EQ's Linear switch (lane L's SND-5b; a 3841-tap linear-phase FIR, 2048 frames late, check build/aleqlincheck). Run 37 (alengine 0.33): **OTT and Multiband Dynamics** (`native/engine/core/dev_mb.h`, lane L's SND-3 written fresh on the toolkit: LR4 three-band split from TPT SVFs, soft-knee down and real upward compression, look-ahead as the web version, sidechain from lane K's row). `fx_check.py` 84/84 (every OTT and Multiband preset renders: finite, not silent, level within 12 dB, no clicks; knobs act as named; bands add back flat; Listen; mid/side; sidechain) also under ASan+UBSan; `almbcheck` 7/7 (knobs glide in 8 ms, 32 = 512-frame blocks, bit-identical renders). Run 38 (alengine 0.34): **Phaser and Blur** (`native/engine/core/dev_fx2.h`: six swept TPT allpass stages with feedback; four wobbling delay lines per channel with a filtered, soft-limited feedback loop, big size jumps crossfaded); `fx_check.py` 124/124 (every Phaser and Blur preset too) also under ASan+UBSan, `alfx2check` 9/9. **Effects native: 25 of 44**; the order of the rest is in docs/lanes/nb-next.md. Run 47 (alengine 0.43): **the analysis devices** Loudness, Spectrum, Tuner and Meter (`dev_tap.h`: the sound passes, the meter lines carry their readings and frames). **Effects native: 42 of 46** (left: chord, arp, mutil, bnotes). Run 48 (alengine 0.44): **the MIDI devices** (`dev_midi.h`: the Chord in the engine for clip notes and played keys, `BusNode::nOn/nOff`, strummed notes on the node's own clock; Arpeggiator, MIDI Toolkit and Bouncy Notes: the page sends each clip's notes after them, the web engine's own `mfxNotes`) lane L's new **Comb and Resonator** (`dev_cmb.h`, SND-18a), the **LFO Shaper** and lane C's **Phase Rotate** (`dev_lfosh.h`; both had been left out of the count). **Effects native: 49 of 49 (every FXDEF effect but the VST3 host itself): native effects complete.** Licence: AudioLab's own code Alengine 0.53 (N2 rest, 4 Dec): lane C's **Multi Shaper** `ftms` (FT-F17) and **Step FX** `ftsf` (FT-F19) in `dev_ftseq.h`, fresh C++ locked to the song's beat; fx_check 347/347. |
| N4 | VST3 in the app | **part 1 done on Linux (task NB, 29 Nov, alengine 0.8)**: the engine hosts VST3 plug-ins in the project it plays (`native/engine/plug/`: a plug-in instrument is an engine instrument, a plug-in effect a device; latency into delay compensation; instances kept by the page's key across project loads, state as base64 in and out; scan in child processes: commands `plugins`, `plugstate`, `pluglist`; the shell allows them). `tools/native-lab/vst3_engine_check.py` 14/14 (Release and ASan; mda JX10, ADelay, AL Strict Synth); native-ci job `vst3`; native-app.yml builds the Mac engine with the SDK (MIT). **Part 2 done (v0.378)**: the page's VST3 sheet, states saved in the project. **Part 3 done on Linux (30 Nov, alengine 0.9, v0.383)**: the plug-in's own window: on the Mac the engine's main thread runs the window loop (`engine/plug/plug_ui_mac.mm`, an accessory process: no Dock icon), plug-ins are made, set, read and let go on that thread; command `editor` {key, action open/close/list}, a floating window per instance, `{"ev":"editor",open:false}` when the user closes it, closed when the plug-in leaves the project and at quit; the page: "In this project" > Open its window, View > Open the Plug-in's Window. A plug-in that says its latency changed (`restartComponent(kLatencyChanged)`) makes the engine reload the project at the same position (instances kept) so delay compensation follows (`{"ev":"pluglatency"}`). vst3_engine_check 21/21 on Linux (window answers 'Mac only' there; the window checks run on the Mac runner). Next: export, then recording. Before: host layer and scanner from stage 0; test app 0.8 (`native-lab-8`) proved Phase Plant, Pigments and HALion 7 sound in the host |
| N7 | Packaging (the test app) | **built (task NB, 29 Nov)**: `native-app.yml` makes the test app (the desktop app with `alengine` in Resources/bin, ad hoc signed, zip). **Fixed 30 Nov (v0.389, native-app-10)**: native-app-1 to 9 went out WITHOUT the bridge (`engine-bridge.js` was never packed: "the bridge is not in this build"), so the native engine never played in any test app. Now `sync-app.js` copies it into `desktop/app/` (every desktop build packs it), native-app.yml first packages the same app for Linux and plays a song through the PACKAGED app (`nb_electron_check.js --packaged`), and on the Mac the packaged app itself must report engine, bridge and feeder (`AL_NATIVE_SELFCHECK`) or the build fails. Name: "AudioLab Pro Native Test <VERSION>" until the user confirms VST3 on his Mac; settings folder unchanged ('<appData>/AudioLab Studio', the same folder AudioLab Pro uses) |
| K1 | Live knobs through the bridge (the user, 30 Nov 05:56) | **done (task NB, 30 Nov, v0.390)**: command `params` (volumes, pans, the master, effects' knobs, instruments' number knobs) applied by the device's thread at its next callback, no reload; volume and pan glide over one quantum. Before: a knob waited for the page's once-a-second check and reloaded the whole project (voices and tails restarted). `nb_params_check.py` |
| K2 | Automation in the engine | **done (task NB, 30 Nov, v0.391, alengine 0.10)**: command `auto`, lanes read every quantum from the play position. `nb_auto_check.py` |
| N6 | Export | **done on Linux (task NB, 30 Nov, v0.394, alengine 0.11)**: command `bounce` renders a fresh copy of the project offline on its own thread (the automation lanes in it, delay compensation's lead cut so the file starts on the beat, 32-bit float WAV, any rate; VST3 at the device's rate, the same instances, playback stopped meanwhile); the page's Export dialog (the mix) uses it while the native engine is on and keeps its own limiter, dither, normalising and encoders. `nb_export_check.py` 19/19 (equal to the offline reference sample for sample, byte-identical twice, 44.1 kHz, lanes, cancel, status answers during it; TSan clean); `nb_electron_check` 23/23 (the real page, Fractals, 8 to 9x real time on the cloud's 2 cores). Not yet: stems, a tempo map (both fall back to the web engine) |
| N5 | Recording | **done on Linux (task NB, 30 Nov, v0.400, alengine 0.12)**: commands `input` (the Mac's input device through its own Core Audio IOProc, `InputStream` in `common/coreaudio.cpp`; it must run at the output's rate) and `record` (armed tracks by id, one input channel for mono or two for stereo; while playing each armed track writes a 32-bit float WAV, one take per play; a take is placed at the beat that was heard when its first sample came in: output and input latency and the delay compensation's lead taken off). The page (task NB's block): while the native engine plays, Record on armed audio tracks records through the engine (Settings' input and Left/Right/Stereo), the takes become clips; MIDI recording as before. `nb_record_check.py` 32/32 (the null device's input is a loop-back cable with a real round trip: takes are what was heard, sample for sample, placed within 0.5 ms; TSan clean); `nb_electron_check` 24/24. **H22 part 1 (1 Dec, v0.416, alengine 0.16; the user's picks R1 R6 R7 R8)**: takes kept on disk while recording (valid WAV every second, sidecar `<take>.json`, `<settings folder>/Recordings/<time>/`, put back after a crash: `recList`/`recLoad`/`recForget`), live peak blocks (`{"ev":"rec"}`) drawn in lane J's take box, R7 counts (output dropouts, slow disk, input stall filled with silence, input lost) on lane J's Record count, recording past the song end, loop takes placed like lane J's; nb_record_check 40/40, nb_electron_check 33/33. **Part 2 (1 Dec, v0.419, alengine 0.17; R3, R4)**: input monitoring per track through the engine (`monitor` command: In / Auto tape style, the track's own devices, rendered while stopped, about 13 to 20 ms on the null device), count-in head start up to 30 s; nb_record_check 45/45, nb_electron_check 34/34. Next: R2 take lanes and pre-roll with lane J's design |
| M1 | Meters from the engine (the user's VST3 test, 30 Nov 17:51) | **done on Linux (task NB, v0.409, alengine 0.14)**: per track (after fader and pan), bus and master: peak and RMS per channel, correlation; master true peak (4x, own windowed-sinc), momentary and short-term LUFS (BS.1770 K-weighting from the published formulas, as libebur128 derives them, MIT; no code copied) and the samples played, 16-bit; one `{"ev":"meters"}` line about 60 times a second from a meter thread (the device's thread only hands over sums: under 1 µs a block; the meter thread about 120 µs a line). The page: the analysers listening to a track or the master answer with the engine's data, so every meter, stereo field, Spectrum, LUFS and true-peak view draws unchanged. `nb_meters_check.py` 19/19, `nb_electron_check` 26/26. Not yet: displays inside devices, one track's spectrum |
| N8 | Polish | not started |

## The chosen output (task NB N0, 4 December 2026; the user, 3 Dec 23:26: "It plays through my main speakers when the Zoom is selected")
- Cause: when 421Brain started, the page sent `open` with only the rate, so the engine opened the Mac's DEFAULT output (the speakers); the choice in Settings > Audio (UI.sink, a browser device id) only reached the web engine through setSinkId. The test sound in Settings plays through the web engine, so it went to the Zoom, the instruments and VST3s (421Brain) did not.
- Fix (alengine 0.50, v0.585; task AK's v0.584 did the page's matching): task AK's block matches the chosen output's name to the engine's list (`akNbDev`, `akMatch`) and reopens on every change (ST10.outChanged, a 1 s watch); task NB's block 'task NB N0' makes every such open `strict` (that device or nowhere), accepts only a same-name or name-inside-name match (`nbOutSure`: no match by a shared word like "Speakers"), sends a chosen device that is not in the list by name so the engine refuses it in one sentence (AK's line then offers the device before, only on a click), follows the Mac's default when System default is the choice, opens the chosen device again when it comes back, waits for the end of a recording or export, and sets the two buffers again on a new device. The engine's `fallback` flag was never used: it does not move to another device by itself.
- Status: `device`, `uid`, `chosenUid`, `followsDefault`, `onChosen`, `defaultUid`, `strictRefusals`. Settings > Audio shows "421Brain plays through <device> at <rate> Hz" under the output choice (UID in its tooltip); task UF1's Performance screen shows `device`.
- Rate: 421Brain sets the chosen device to the page's rate when it can; if not, the engine's own instruments, effects and VST3s still play, only sound made by the page is muted (rate contract). A device held exclusively by another program (the Gryphon, if eqMac or another player hogs it) can refuse 421Brain; the open answer and the Settings line then give the reason.
- Check: tools/native-lab/nb_output_check.py in ci_local (two null outputs, a default change, a rate change, unplug, an unknown device, Chromium labels).

## Native only (task NB N2, 4 December 2026; the user, 3 Dec 22:51: "Electron, I want it to be just a UI from now on")
**Done in N2 (v0.595):** in the Native Test app 421Brain plays always; there is no switch. It starts with the page's sound (first click or key) and
stays on: playback, export, recording, meters, live notes, VST3 and every device go through it. The web engine plays only when 421Brain cannot
start or stops for good: one sentence why and Retry (on the card, the command palette, View > Start 421Brain Again). A chosen output that cannot be
opened keeps 421Brain on and playing nowhere, in one sentence (N0). The Developer Release keeps its switch. Check: nb_electron_check (packaged).

**The rest, in parts:**
1. Live playing outside playback, the computer keyboard and MIDI already go to 421Brain; the page's AudioContext then only feeds the analysers it
   still draws itself. Next: the page starts no worklets in the Native Test app once 421Brain runs (saves CPU), and the meters' last web sources
   (header scopes: a sample snapshot per track, lane E's NB needs) come from the engine.
2. New devices and features from other lanes keep their web version; task NB ports each to 421Brain as it lands (as for 50 effects and 33 instruments).
3. Windows: docs/native-windows-build.md (task NB N3), the same engine on WASAPI and ASIO; then "native only" there too.
4. The web engine stays in the browser version and as the fallback until the user decides to drop it.

**Choices only the user can make (nothing changes without his yes):**
- A. Whether the Native Test app becomes the main app, and when (it would replace the Developer Release on his Mac).
- B. Its name ("Fortuan Pro Native Test" today; "Native Test" stays until VST3 is confirmed by him), bundle id, productName and file names.
- C. Its update feed (native-test-manifest.json, the native-feed branch) and whether the Developer Release's feed ends or points to it.
- D. Whether the browser version keeps a web engine at all, or becomes a UI-only demo.
- E. Whether the web fallback stays in the desktop app for good, or the app simply says 421Brain could not start and offers Retry only.

## Task NP additions to the scene (lane V, the native port; existing messages unchanged)
- NP 29 (7 Dec, alengine 1.14): the count-in's clicks from 421Thalamus. No message changed. NEW: command {"cmd":"cin","hi":b64,
  "lo":b64,"before":"sec:1|2,...","gain":g} (mix/np_cin.h): clicks for the NEXT 'play' only, each sec seconds (0 < sec <= 60)
  before the song's first sound, played in play's head start (inMs) where the metronome's click is added (after the meters and
  the listening stage, never in an export); a click earlier than the head start is counted as missed; a 'play' without a 'cin'
  clears what is left; "on":false drops a set; {"cmd":"cin"} answers armed, sets, taken, fired, missed. 'caps' answers
  "cin":true; the shell's COMMANDS gains 'cin'. Page block 'task NP 29' (npCi*, NPCI): sends 'cin' just before NB's 'play' and
  gives that 'play' the whole head start (play.t0 - now, up to 30 s; the page's old 2 s cap let a long count-in start the song
  early). Check: tools/native-lab/np_cin_check.py (in ci_local.sh); page test tools/ui-tests/taskNP_29.py.
- NP 28 (7 Dec, shell only, no engine change): a MIDI keyboard's keys go to 421Thalamus from the shell, not through the page. No
  message changed, no engine command added: lane J's hidden listening window (desktop/lt-midi.js) sends the existing
  'al:native-live' {n, t:on/off, p: MIDI-24, v: vel/127} itself. NEW shell channel 'al:np-port' (preload: window message
  {npMidiPort:true} with a port; window.audiolabNpMidi): the page names {cfg:{ports, blk, learn, tracks, v}} on it, the window
  answers {ack:v, ins} and {np} for each key sent. The sustain pedal holds key-ups in the window; bend, controllers and the pedal
  itself still go from the page. Page block 'task NP 28' (npFm*). Checks: tools/native-lab/np_fastmidi_check.py (in ci_local.sh,
  plays the sent keys on the engine), tools/ui-tests/taskNP_28.py and taskNP_28_electron.js.
- NP 26 (6 Dec, alengine 0.98): Capture's sound buffer ("keep what you just heard") in 421Thalamus. No message changed. NEW:
  command {"cmd":"retro","sec":0..600,"peaks":B,"out":path,"n":frames} (mix/np_retro.h): sec sets a ring of the last sec seconds
  of what the project plays, taken at the meters' point (after the master chain, before the listening stage and the click; 0 =
  off, the same sec keeps it); peaks answers "p" (B peaks oldest to newest) and "fill"; out writes the last n frames as a 32-bit
  float stereo WAV ("frames", "fileRate"). The shell: COMMANDS gains 'retro' with out and n removed (the page never names a
  file), and the new channel 'al:native-retro' {sec} (preload nativeEngine.retro) writes the file in the project folder, reads it
  back as {L, R, rate} and deletes it. 'caps' answers "retro":true. Page block 'task NP 26' (npRt*). Check:
  tools/native-lab/np_retro_check.py (in ci_local.sh).
  Task RECB (22 Dec): the ring stands still after 1.5 s of silence (mix/np_gate.h). NEW in 'retro': "src":"mix"|"input" (with
  "uid", "c0", "c1"; the input opens for it), "since" + "per" (only the peaks from that value on, per x 128 frames each),
  "end" (the position "out" stops at); answers "w", "live", "gen" and, with "out", "beat" (the song's beat at w).
- NP 25 (6 Dec, alengine 0.89): the Voice device's Live in 421Thalamus. No message changed. NEW: command {"cmd":"vxin","tracks":
  "[{id, ch, mode, armed, gain}]","uid"} = 'monitor' (same list, same answer, same input opening) that also takes mode "add": the
  input (ch: one channel, or two averaged) times gain (0..4) is ADDED to the track's own sound before its chain, on audio and
  instrument tracks alike (an instrument that listens, the Sing Synth, does not get it), crossfaded over 64 frames. 'monitor' skips
  "add" as before. 'caps' answers "voiceIn":true; the shell's command list gains 'vxin'. Page block 'task NP 25' (npVo*: wraps
  nbMonMode and nbMonSync; the list goes through 'vxin' only while a Voice is Live; the web Voice's own output is 0 while the engine
  hears it). Check: tools/native-lab/np_voicein_check.py (in ci_local.sh). The engine uses Settings' audio input (not the Voice's
  own microphone menu).
- NP 2 (4 Dec): a Sampler's `inst` may carry `npz`: [{f: a buffer key (its file comes with the scene's bufs, read as <safe key>.wav,
  the shell's safeKey rule, so the shell is unchanged) | b: '@choir'/'@glass'/'@rain', lo, hi, root, vlo, vhi}] and `zrr` ('cycle' or
  'rand'). scene_load hands zone files to the new `Instrument::setZoneSample(i, L, R)`; the Sampler picks per note (one zone per range,
  round robin), Classic and One-shot only. Check: tools/native-lab/np_zones_check.py (in ci_local.sh).
- NP 3 (4 Dec): a clip note's `nex` (FT-F14a: `ps` pitch path [[t, semitones]], `pp` pressure path [[t, 0..1]], t 0..1 along the note)
  is now read (the page already sent it). Such notes play on up to 4 expression lanes per track (copies of the track's instrument,
  BusNode::NxLane): bend by the new `Instrument::control(4, 0, semitones)` (+-48), loudness pp squared; a clip with its own pb/1/77/73/72
  lane ignores the slide (as the page). Notes without nex stay on the track's instrument (bit for bit). Not on VST3 instruments, no
  Chord device on the lanes. Check: tools/native-lab/np_slides_check.py (in ci_local.sh).
- NP 5 (4 Dec): stems (File > Export > Stems) go through the existing 'bounce' command (no new message, no engine change): the page
  cuts the scene to the stem's track (its node and '<track>~rk' rack nodes, no sends, its output to '@master', the master kept). A
  Ducker or sidechain keyed by a cut track listens to nothing (bounce is lenient). Check: tools/native-lab/np_stems_check.py.
  Found for NB: with an instrument that reports latency (Analog, Kick: 20 frames) in the song, the OTHER tracks of a 'bounce' come out
  that many frames early (a source track's own alone render vs. the same track beside a silent Analog: shift -20); also a Reverb or
  Compressor given only some of its knobs crashes (Reverb {mix} only: std::length_error) or gives NaN (Compressor {th,ratio}).
- NP 6 (4 Dec): Bounce (a MIDI clip, with its tap point), Freeze (all, without effects, up to a device), Bounce to new audio track
  and a MIDI clip dropped on an audio track go through the existing 'bounce' command (no new message, no engine change): a
  one-track scene (the clip moved to beat 0, devices cut at the tap point, the fader only for 'after the fader'), master 1, no
  master devices, auto '[]'. Check: tools/native-lab/np_bounce_check.py.
- NP 7 (4 Dec): a song with a tempo map (bpm changes, ramps) plays, exports, records and makes stems in 421Brain. No new message,
  no engine change: the page puts every beat it sends on the engine's one-tempo line, w(b) = secOf(b)*bpm/60 (scene clips, notes,
  controller points, audio clips' 'at'; play beat, loop a/b, 'auto' points, 'bounce' from/to), and takes coming back ('rec',
  record off, recList) go the other way. Tempo-synced devices follow the first tempo (the engine has one bpm; a per-beat tempo
  in the scene would be the cleaner next step for NB). Check: tools/native-lab/np_tempo_check.py.
- NP 13 (5 Dec, alengine 0.57): NEW message {"cmd":"caps"} answers {"ok":true,"instIn":true} (an older engine says 'unknown
  command'). The existing 'monitor' list may now name an instrument track: an instrument that listens (Instrument::wantsInput, today
  only the Sing Synth 'vxsyn') gets the input (its channel, or the two averaged) right before each block, and inputEnd() when monitoring
  stops; other instruments ignore it and the input never replaces an instrument's sound (audio tracks unchanged). The Sing Synth's
  own tracker (the app's al-vxs YIN, range 'rng' low/mid/high) then plays the voice; the page stops sending cc 102/103 for that
  track (page block 'task NP 13'). Check: tools/native-lab/np_vxin_check.py (in ci_local.sh); inst_check 'vxsyn input'.
- NP 16 (5 Dec, alengine 0.60): user devices (XT-EX4's .audiolabdevice files) play in 421Brain. No message changed: a NEW device
  type "xu" (core/dev_xu.h) in the scene's fx lists; 'caps' also answers "userDev":true. p.g = the file's blocks and wires as JSON
  text (blocks by index; from -1 = input, to -2 = output, a third field names the setting an lfo moves), p.v = every block's settings
  worked out by the page from the file's formulas (the engine runs no user text), p.rs = the Reset safety count. Runs on 128-frame
  blocks (GridDevice); a delay in a feedback loop is at least 128 frames, as in the browser; Chromium's biquad, compressor and
  convolver; the safety stage (XT_SG) ported and always on, meters() gr/nan/trips/muted/held. An older engine skips the device
  (plays dry). Page block 'task NP 16' (npXuFx, nbSkel wrapped). Check: tools/native-lab/np_userdev_check.py (in ci_local.sh).
- NP 13b (5 Dec, alengine 0.61): the Mouth Kit's beatbox detector and classifier in 421Brain. No message changed. NEW: command
  {"cmd":"vxk","track":"<id>","cfg":"<json>"} (thr, D 12/20/30, teach, play, lo/hi velocity range, ex [[class 0-6, 21 features]]);
  event {"ev":"vxk","n":"<id>"} with "m" (input level, 25 a second while monitored) or "h" (a hit: pk, ago ms, D, then cls, conf,
  v, played, or fs {12,20,30} while teaching) or "tl"/"r" (the ring-out 80 ms later); 'caps' also answers "vxk":true; the scene's
  vxkit carries "npvk" (its track id; without it the kit does not listen). The shell's lists gain 'caps' and 'vxk' (commands) and
  'vxk' (events): 'caps' was missing there, so NP 13's Sing Synth input only works from this build on. Null device: AL_NULL_INPUT_HITS=<ms>
  (a boom / ts / tsss pattern) for checks. Page block 'task NP 13b' (npVk*). Check: tools/native-lab/np_vxk_check.py (in ci_local.sh).
- NB scopes (5 Dec, alengine 0.63, task UF3's 'NB needs'): the meter line gains "ts":[[node index, scale, base64 of 256 interleaved
  L R signed bytes]] about 20 times a second for each sounding node (after fader and pan); {"cmd":"meters","scopes":false} leaves
  them out. Page: nbMIn keeps them (NBM.ts), nbMTD hands them to the track's analysers while fresh (160 ms). Check: nb_meters_check.py.
- PW 3 (5 Dec, alengine 0.70, task PW): the displays of Compressor, Limiter, Gate, OTT and Multiband from the engine. No message
  changed, no new event: the existing {"ev":"meters"} line gains an optional "dr":{"<fx id>":[n, v...]} for each such device whose
  scene entry has an id, sent only when the device finished n new report windows since the last line (n at most 16): comp
  [reduction dB, input peak] per 1024 frames, limit [i, o, g] per 1024, gate [lv dB, g, open] per 512, ott/mband [g1 g2 g3 mean gain
  dB, lv1 lv2 lv3 band peaks] per 2048 (the web worklets' own messages). Processor::drRead (core/device.h), read at the meter
  hand-over (no lock, no allocation); ids from BusNode::slotIds copied at load (Eng::drIds). Live only, exports never report.
  'caps' answers "devGr":true. Page block 'task PW 3' (pwgIn: each report into the device's own port.onmessage while the web engine
  rests; pwcWhy's 'display' no longer counts these five). Check: tools/native-lab/pw_devgr_check.py (in ci_local).
- PW 3b (6 Dec, alengine 0.71, task PW): the Ducker's display from the engine. No message changed: "dr" also carries duck
  [k, g] per 512 frames (k the trigger's peak, linear, after its focus filter and gain; g the window's lowest gain), as the web
  worklet posts. 'caps' answers "devDuck":true. Page block 'task PW 3b' (pwdIn; pwcWhy's 'display' no longer counts a Ducker,
  except Focus 'spec'). Check: pw_devgr_check.py's duck case.
- PW 5 (6 Dec, alengine 0.76, task PW): the metronome's click from the engine. No message changed; one NEW command (added to the
  shell's COMMANDS): {"cmd":"click","on":true,"hi":<base64 float32 LE mono>,"lo":<same>,"at":"<beat>:<1|2>,...","gain":g}
  (beats on the engine's beat line, rising; 2 = accent; since alengine 1.78 also 3 = soft and 4 = between the beats with
  their own optional sounds "s3" and "s4" (a level without its sound is silent); samples at the engine's rate, at most 96000), {"cmd":"click","gain":g},
  {"cmd":"click","on":false}; answers {ok, clicks, sets, taken, fired, gain}. engine/mix/pw_click.h: the set goes to the device's
  thread lock-free (next/old); each click starts on its beat's frame (loop wraps and jumps found again), is added after the
  meters' samples and the listening stage, only while the project plays; exports never click; no set = the song bit for bit.
  'caps' answers "click":true. Page block 'task PW 5' (pwk*, PWCK): renders clickSound into an OfflineAudioContext, sends the
  bar pattern / odd-metre beats, leaves its own song clicks out, pwcWhy's 'click' no longer keeps the web engine awake.
  Check: tools/native-lab/pw_click_check.py (in ci_local).
- NP 23 (6 Dec, alengine 0.77): live MPE (FT-F14b played live). No message changed; one NEW command and one NEW shell channel:
  {"cmd":"mpe","n":"<track id>","t":"on"|"off"|"bend"|"press","c":channel 0..15,"p":pitch,"v":velocity, semitones (bend, +-48)
  or pressure 0..1}, fire and forget like 'live' (answered only with "req"), through the same live queue (kinds LV_MON..LV_MPRESS,
  e.a = pitch | channel << 8; the H26 hand-over defers them like live keys). Preload `nativeEngine.mpe(o)` sends ipc
  'al:native-mpe', the shell posts it (not in COMMANDS: no answer wanted). NEW scene key on an instrument node: "npmpe": N (1..8),
  N live lanes (BusNode::NpLv: copies of the instrument like NP 3's, not on VST3 or an instrument that listens); a channel's note
  plays on a free lane (the oldest released), its bend is control kind 4 on that lane, its pressure the lane's gain (squared,
  ~5 ms glide); no free lane or no lanes: the track's own instrument plays it without bend. Lanes released and quiet for 1 s are
  not rendered; Panic clears them; the mod wheel reaches them. 'caps' answers "mpe":true. Page block 'task NP 23' (npMp*, NPMP)
  sends "npmpe": 6 while MPE input is on. Check: np_mpe_check.py.
- EQS S1 (6 Dec, alengine 0.80, task EQS): the Pro EQ's live spectrum from the engine. No message changed; one NEW command (added
  to the shell's COMMANDS) and one NEW meter-line key: {"cmd":"eqspec","ids":"<fx id>,<fx id>","pre":"<fx id>,..."} names the Pro EQs
  whose display the page shows (comma separated; "pre": drawn Pre+Post; asked again at least every 2 s, dropped after 6 s), answers
  {ok, shown, reports, usPerReport}. The page sends each Pro EQ with its id (p._nbid); core/eqs_spec.h: a shown EQ of the playing
  project copies the mono mix of its input and output into a ring (no lock, no allocation, the sound untouched); the meter thread
  analyses every second line (~30 a second) the last 4096 frames (Blackman, one complex FFT for pre and post, |X| / N as the web
  analyser) into 200 log-spaced points 10 Hz..22 kHz and adds "eqs":{"<fx id>":["<post>"(,"<pre>")]} (base64, one byte a point,
  dB = 12 - b / 2) while that EQ plays; nothing when not shown, stopped or in an export. 'caps' answers "eqSpec":true. Page block
  'task EQS S1' (eqs*, EQSN). Checks: build/aleqspeccheck (sound bit for bit, 1 kHz peak, pre vs post, cost) and
  tools/native-lab/eqs_spec_check.py (in ci_local).
- NP 22 (6 Dec, alengine 0.73): MIDI clock and MIDI time code (FT-F39a) in step with 421Brain's sound. No message changed; one NEW
  command (added to the shell's COMMANDS): {"cmd":"where"} answers {"ok":true,"playing":true,"heard":<song second coming out now>,
  "frame","ageUs","latencyFrames","rate"} (heard = (outPub + age x rate - output latency) / rate; graph frames count song seconds
  from 0 with or without a tempo map), "heard":null while stopped, before the first quantum or when the device has not called for
  0.5 s. 'caps' answers "where":true. The page still sends the MIDI itself (Web MIDI time stamps); page block 'task NP 22' (npMc*,
  NPMC) asks 'where' every 100 to 250 ms while 421Brain plays and the clock or time code is sent or followed, keeps the median
  difference to the web clock (folded by the loop) and moves ftF39Perf's time stamps and ftF39Lead by it. Check: np_where_check.py.
- NP 21 (5 Dec, alengine 0.69): the read-outs of user devices ("xu"), script devices ("xs") and script instruments ("xsi") reach
  the page. No message changed; one NEW event (added to the shell's EVENTS): {"ev":"xsg","d":"<sid>","gr","nan","trips","muted",
  "held","off","cpu","voices"[,"sr","w":[512 frames, mid]]}, at most 10 a second when something is to say (a script always: its
  cpu), the 512-frame snapshot about 15 a second while the page draws the display. New keys in the entries: fx p "sid" (the
  device's id) and "tp" (1 = display drawn); instrument "sid" ('i<n>') and "_tp"; tp goes by the live 'params' path. Exports never
  report (the bounce thread is quiet). core/np_sg_out.h (Reporter, queue, drain in the meter thread). 'caps' answers "devRead":true.
  Page block 'task NP 21' (npSg*; wraps npXuFx, npXsiInst, xtuDraw, xsiDraw). Check: np_devread_check.py.
- NP 20 (5 Dec, alengine 0.68): script INSTRUMENTS (XT-EX10, "kind instrument") play in 421Brain. No message changed: a NEW
  instrument preset "xsi" (instruments/xs_inst.cpp) with {c: the script compiled BY THE PAGE (NP 19's stack machine, JSON text
  {nv, np, k, i = note:, b, s, inst:1, mono, voices, tail, pn: knob ids}; op 44 reads freq pitch vel gate age rel), _k0.._k15: knob
  values (numbers: the live 'params' path), _rs: Reset safety count; an automation lane names a knob by its id}. Voices as the
  page's xtSiHost (steal a released or the oldest in 10 ms, pool voices+4, block: every 128 frames, release then tail, NaN ends the
  voice, watchdog), the safety stage always on. The program checker and the machine moved to core/xs_prog.h, the safety stage to
  core/xu_safety.h (dev_xs.h and dev_xu.h include them; effects unchanged, np_script_check still bit-exact). 'caps' answers
  "scriptInst":true. Page block 'task NP 20' (npXsiGen, npXsiInst; wraps niSmpInst and xsiReset). Check: np_scriptinst_check.py.
- NP 19 (5 Dec, alengine 0.66): script devices (XT-EX6, a device file with a "script") play in 421Brain. No message changed: a NEW
  device type "xs" (engine/core/dev_xs.h) with p = {c: the script compiled BY THE PAGE into numbers for a small stack machine (JSON
  text {nv, np, k, i, b, s}), v: knob values, rs: Reset safety count}. The engine checks the program before it runs it (ops,
  operands, stack, forward jumps, loops 1..64 and 3 deep, at most 4000 steps a sample) and runs no user text; a refused program
  passes the sound dry; the safety stage (dev_xu.h's Safety) is always on. 'caps' answers "scriptDev":true. Script instruments
  (XT-EX10) are not in yet. Page block 'task NP 19' (npXsGen, npXsFx; wraps npXuFx and npXuSig). Check: np_script_check.py.
- NP 18 (5 Dec, alengine 0.65): the safety limiter's ceiling in 421Brain. No message changed. NEW: 'listen' takes "ceil": dB -24..0
  (left out or null = off; else refused): the web's safety limiter (Settings > Audio, UI.limiter and UI.ceil) as a soft curve on what
  the project plays, before the listening stage: unity below 82 % of the ceiling (same float), tanh up to the ceiling above it (no
  6 dB table gain as the web's limSet); a change glides (5 ms). 'caps' answers "listenCeil":true. Page block 'task NP 18' (npCl*,
  wraps npLsWant). Check: tools/native-lab/np_ceil_check.py (in ci_local.sh).
- NP 15b (5 Dec, alengine 0.62): the listening stage in 421Brain. No message changed. NEW: command {"cmd":"listen","mode":"stereo|
  mono|side|sub|small","mono":b,"swap":b,"bal":-100..100,"dim":b,"dc":b} (engine/mix/np_listen.h): the master strip's Mono, Swap, Dim,
  the balance and DC blocker (the web's MON) and the Reference panel's modes, on the device's thread after the master's meter samples;
  exports and bounces never pass it; all off = no sample touched; a change dips out and in over 5 ms. 'caps' answers "listen":true;
  the shell's command list gains 'listen'. Page block 'task NP 15b' (npLs*). Check: tools/native-lab/np_listen_check.py (in ci_local.sh).

## Plug-in windows inside the app (task NB N1, 3 December 2026; the user, 22:51 to 22:55 Brussels: "Inside the app, mixer style")

The user: with a VST3 window clicked, the QWERTY keyboard stops playing; he wants the plug-in inside the app, like the mixer's floating
window: no window border, a grab tab to move it, an X on the right, nothing else.

**Why it is not simple.** The plug-in's window belongs to 421Brain (alengine, a process of its own, so a crashing plug-in cannot take
the app down). macOS gives no public way to put one process's view inside another process's window (Chrome's own CALayerHost is
private API), and a child window (addChildWindow) must belong to the same process. Loading plug-ins into Electron's process instead
would undo the crash safety and the audio path, so that is out.

**The way (macOS).**
- 421Brain keeps the plug-in's view, in a borderless panel (NSPanel, non-activating: clicking it does not take the app's focus away,
  the Electron window stays the active one).
- The page draws the frame (the mixer's floating-window look: grab tab, X) with an empty hole the plug-in's size; it sends the hole's
  place in screen points (CSS px x the page zoom, plus the window's content origin) to the engine: `editor` action `frame`
  {key, x, y, w, h, above}. The panel sits exactly in the hole, ordered just above the app's window by its window number
  (`orderWindow:NSWindowAbove relativeTo:`; the number comes from Electron's getMediaSourceId, "window:<number>:0"), not floating
  over other apps any more.
- It follows: the frame dragged by its tab (rects sent each frame), the app window moved or resized (main.js 'move'/'resize'),
  minimised, hidden, full screen or another Space (the panels hide with it). A page menu, dialog or Settings over a hole hides
  that panel (the 'behind' command, used for Settings since 30 Nov, made per window).
- HiDPI: all in points, the plug-in draws at the screen's scale itself. Plug-ins that can resize (IPlugView canResize) get a
  corner grip on the frame later; a plug-in that resizes itself (resizeView) tells the page the new hole size.
- Several plug-ins: one frame and one panel each, clicking a frame raises it and its panel together.
- Keyboard: part 1 (below) sends every key the plug-in does not need for its own text to the page, so the QWERTY piano, the
  transport and the shortcuts work while the plug-in is clicked. With the non-activating panel the app keeps its focus too.

**Windows (N3).** The same frame; the plug-in's HWND is a popup OWNED by the Electron window (its HWND from getNativeWindowHandle
works across processes), so it moves in z-order with the app and hides with it; keys forwarded the same way (a keyboard hook in the
engine's UI thread for the popup).

**Parts.**
1. Keys from a plug-in window to the page (done, alengine 0.49, v0.580): the engine's key monitor sends {ev:'key', down, code, key,
   mods, rep}; text fields of the plug-in keep their keys; every key sent down is sent up (also on losing the keyboard or closing);
   Command-W closes the plug-in window; the page dispatches them as key events on the page (block 'task NB N1 part 1').
2. The engine (done, alengine 0.52, 4 Dec): `editor` `open` with `inapp:true` puts the plug-in in a borderless non-activating
   panel (NSPanel, key only when the plug-in types into a text field), hidden until its first `frame` {key, x, y, w, h, show}
   (screen points, top-left origin; the panel's top-left goes there, its size stays the plug-in's and is answered); a floating
   window that gets a `frame` moves into a panel (the plug-in's view goes with it, still open); `app` {shown} hides and shows the
   panels with the app; Settings' `behind`/`front` too; a plug-in that resizes itself sends {ev:'editor', open:true, inApp, width,
   height}; Command-W closes a panel. Changed from the plan: the panel floats (floating level) while the app is in front and hides
   whenever it is not, instead of ordering above the window number (simpler, the same to the eye, no window number needed).
   The shell (desktop/native-engine.js) turns the page's hole (CSS px, `page:true`) into screen points (content bounds x zoom),
   re-sends it when the app's window moves, resizes or goes full screen, and sends `app` on activate, resign, hide, minimise.
   Not yet: a plug-in's own text field typed into while its panel is not key (custom-drawn fields, not NSTextField) gets no
   keys; hover over a panel while the engine is inactive may not reach plug-ins that track the mouse only in the key window.
3. The page (done, v0.592, block 'task NB N1 parts 2 and 3', mirrored in native/bridge/page-nb.js): "Open its window" opens the
   plug-in with `inapp:true`; the frame has the mixer's tab above its right edge (grip, name, X) and a thin edge; drag by the tab;
   X or Command-W closes; the hole follows the plug-in's own resizes; a frame partly outside the window hides its panel. An
   older engine answers without `inApp` and keeps its floating window. Not yet: page menus and dialogs over a frame (the panel
   stays on top of them; Settings already hides it), raising one panel over another when frames overlap.
4. Resizable plug-ins, several at once, minimise, full screen and Spaces; then the old floating window goes.

**Task VF (5 Dec 2026; the user, 4 Dec 15:17 to 15:20, Serum 2 on a screen at 1.75x with the UI zoom on: "a big black empty space",
"the window moves much more to the right than your mouse does", "make sure you cannot drag it outside the screen").** The cause: the
app's UI zoom is CSS `zoom` on `<html>` (applyScale, ZOOM), so a style px is page px x ZOOM; the frame was sized in style px from the
engine's points (so it came out ZOOM times too big around the plug-in) and dragged by adding pointer px to style px (so it ran ZOOM
times faster than the pointer). Now ONE unit everywhere, page px (the viewport's CSS px: clientX, getBoundingClientRect, innerWidth):
- page: the frame's state is its hole in page px (f.x, f.y, f.w, f.h); nbVfPut draws it once (style px = page px / ZOOM, the 1px edge
  outside the hole); the hole is sent as it is (`page:true`); the drag keeps the grab point (pointer minus hole, page px), so the tab
  stays under the pointer at any zoom and screen scale; no CSS transition on the frame (it would lag behind the panel).
- shell (desktop/native-engine.js): page px x webContents' zoom factor + the content origin = screen points (Windows: then
  dipToScreenPoint); the engine's points / that factor = cssW, cssH (page px). devicePixelRatio is never used: the Mac works in points,
  Windows in DIP (the engine's toDip), and the plug-in draws at the screen's scale itself.
- the tab (grip, name, X) is clamped inside the window while dragging, after a window resize, a display change and a UI zoom change
  (part of the plug-in may pass an edge, never the tab); a double-click on the tab or the command "Bring plug-in windows back"
  (nb.vfback, nbVfBack) puts the windows in the middle.
- the frame follows the plug-in's own resizes (resizeView, as before; now in the right unit) and, for a plug-in that allows it
  (IPlugView canResize, answered as `resizable` by 'open' and 'frame'), a corner grip outside the bottom-right corner sends
  `editor` `size` {key, w, h} (alengine 0.59: checkSizeConstraint, onSize, the panel takes the size; Windows the same in pixels).
- check: tools/native-lab/vf_frame_check.js (a pretend 800 x 500 point view at devicePixelRatio 1.75, UI zoom 1.0 and 1.25).
5. Windows: in docs/native-windows-build.md (N3).

## The build machine (task NB, 2 December 2026; the user: "let's make the Mac Mini the build machine ... we do both")

How it works. `.github/workflows/native-app.yml` has four jobs. **linux-packaged** (GitHub's Linux machine) builds the engine and runs every engine check through `tools/native-lab/ci_local.sh` (task NB runs the same script before every build request, so the two never drift), then packages the app for Linux and plays a song through it. **mac** builds the Mac app on the **Mac mini** (a GitHub Actions self-hosted runner with the labels `self-hosted, macOS, ARM64`, running as a service). **publish** (GitHub's Linux machine) puts the pre-release, `native-test-manifest.json` and the `native-feed` branch up exactly as before, so the in-app updater (H25) is unchanged. **capacity-note** says on the run's page why no build came out. A build starts from a push of `native/app-build-request.txt` to main, a `native-build-*` tag, or Run workflow by hand.

Both ways. The normal build uses the Mac mini. GitHub's hosted Mac (macos-15) is the second way, only when someone clicks Run workflow and picks machine: github; it never holds up the normal build. The run's summary and the release notes say which machine built it.

Safety (the repository is public).
- The workflow never starts from a pull request; the mac job also requires `github.repository_owner == 'Audio-lab-DAW'` (the owner, not the name: it survives a rename, and a fork always has another owner) and an event that is not `pull_request` or `pull_request_target`. No other workflow uses a self-hosted label; the free-text runner inputs of native-ci, native-core and native-engine are now lists of GitHub's hosted Macs only.
- The mac job has read access only; the write token is used by the publish job on GitHub's Linux machine and never reaches the Mac. Third-party actions in this workflow are pinned to commits.
- Set once in the repository's Settings > Actions > General: "Require approval for all external contributors".
- The Mac keeps its files: the job cleans its work folder at the start (checkout clean, old build/out/dist, old VST3 SDK copies in RUNNER_TEMP), keeps its caches inside the runner's work folder (`<work>/al-cache`: npm, Electron, cargo), puts temporary files in RUNNER_TEMP, and writes nothing to /Applications, ~/Library, '<appData>/AudioLab Studio' or the projects. It never installs or opens the built app for real: the packaged app's self-check runs headless (desktop/main.js: a temporary settings folder, no window, no Dock icon, no permission request, no audio device) and quits. No sudo, no keychain (ad hoc signing only), no password, no dialog. The two engine checks that open the audio device and plug-in windows (vst3_engine_check, nb_vst3_late_add_check) are skipped on the Mac mini; they run blocking on Linux in native-ci and on the hosted Mac when that is chosen.
- The compile uses the Mac's cores less two, at a lower priority (renice 10), so the Mac stays usable while it builds. One native Mac build at a time; a newer request replaces a waiting older one, never a running one.

What the Mac needs (once): the runner service, and the tools `xcode-select --install` and `brew install cmake rust python node`. The job's first step checks them and names the missing one with this command.

When a build does not start. The mac job shows *Queued*: the Mac mini is asleep or off, or the runner service is not running; wake it and the job starts by itself (a queued job waits up to a day). linux-packaged failed: a check failed, named with its FAIL line on the run's page; that is a code problem for task NB, not capacity. A red line in the mac job names the check or the missing tool.

Retries (task NB build retry, 4 December 2026; the user: "yes nb retry"). Transient GitHub and download errors retry by themselves (`tools/native-lab/ci_retry.sh`, its own self-test `--selftest`): `npm ci`, the VST 3 SDK download, xvfb and Playwright get 3 tries with 20 s and 60 s pauses, clearing the half-written folder between tries; onnxruntime-node's only download (its CUDA files for Linux, never used by the app) is skipped with `ONNXRUNTIME_NODE_INSTALL=skip`. Every `gh` call of the publish job retries 3 times (10, 30, 60 s) on HTTP 5xx, 429 and network errors only, never on another 4xx; a release half made by a failed try is completed, not made twice. The publish job only downloads the Mac job's kept files (30 days), so after a failed publish click **Re-run failed jobs** (the Mac does not build again), or Run workflow with `publish_from_run` = the run id to publish an earlier run's build.

## Renaming the repository (task NB, 2 December 2026)

The user will rename `Audio-lab-DAW/Audio-Lab-Pro-Alpha` to `Audio-lab-DAW/Fortuan-Pro-4-2-1` himself, after a build and the release gate have passed. GitHub then redirects the old name (web pages, git clone and push, release downloads, `api.github.com` with a 301 that `fetch` and Electron's `net.fetch` follow by default). The old name `Audio-Lab-Beta` already works this way today: installed apps still read `Audio-Lab-Beta` addresses. A redirect breaks only if a NEW repository is ever created under an old name, so neither old name may be reused.

| Place | What uses the name | Works through the redirect | Changed now | To change after the rename |
|---|---|---|---|---|
| `.github/workflows/native-app.yml`, mac job's lock | `github.repository == '…/Audio-Lab-Pro-Alpha'` | **no** (the Mac job would be skipped) | **yes**: `github.repository_owner == 'Audio-lab-DAW'` plus the two event tests | nothing |
| all workflows (native-app publish and native-feed, native-lab, ui-bench, release-gate, release-gate-nightly) | `$GITHUB_REPOSITORY`, `github.repository` | yes (read at run time) | already | nothing |
| `tools/native-lab/native_manifest.js` | `GITHUB_REPOSITORY`, old name only as a local fallback | yes | already | the fallback (cosmetic) |
| `desktop/native-update.js` (and its copy in `desktop/app/`) | `api.github.com/repos/…/Audio-Lab-Pro-Alpha/releases`, `raw.githubusercontent.com/…/native-feed/native-test.json` | yes (API 301, raw redirect) | **no**: baked into installed Native Test apps | yes, in a later build, to the new name (old apps keep the redirect) |
| `desktop/main.js` updater (`UPD_API`, `UPD_RAW`: `release` and `main` branches) | `…/Audio-Lab-Pro-Alpha/` | yes | **no**: baked into installed apps | yes, later build |
| `desktop/main.js` `RELEASES` and the menu's "on GitHub" link | `github.com/…/Audio-Lab-Beta` | yes (web redirect, two hops) | no | yes, later build |
| `desktop/package.json` `build.publish` (electron-builder / electron-updater) | owner `Audio-lab-DAW`, repo `Audio-Lab-Beta` | yes | **no**: baked into installed apps' app-update.yml | yes, later build |
| `index.html` page update check (the update line near 13255, not task NB's) | `api.github.com/…/Audio-Lab-Beta/commits`, `raw…/Audio-Lab-Beta/main/desktop/app-version.json` | yes | no (not task NB's line; served pages already rely on it) | yes, by its owner |
| `native/bridge/page-nb.js` update window's "Release notes" link | `github.com/…/Audio-Lab-Pro-Alpha/releases/tag/<tag>` | yes | no | yes, later build |
| manifests already published (`native-test-manifest.json` per release, `native-feed`) | download `url` with the old name | yes (release downloads redirect) | no (published files) | new builds write the new name by themselves |
| `desktop/app-version.json` `gate` link | a run's address | yes | no (never touched by task NB) | nothing |
| the self-hosted runner on the Mac mini | registered to the repository | yes (GitHub moves it with the repository) | no | check it shows Idle under Settings > Actions > Runners |
| this task's clone and push | `origin` | yes | no | the scheduled prompts may name the new one |

Ready: the only thing that would have broken (the Mac job's lock) is fixed; every other place either reads the name at run time or relies on GitHub's redirect, which installed apps already depend on today.

## Renaming to Fortuan421 (task RN, 5 December 2026)

The user (5 Dec, 03:46 to 03:55 Brussels): the repository becomes **github.com/Audio-lab-DAW/Fortuan421** (the account name stays). He renames it himself, after installing the new app "Fortuan 4:2:1 Alpha" once by hand. This replaces the earlier plan above (Fortuan-Pro-4-2-1).

**What task RN made safe first (step 1):**
| Place | Now |
|---|---|
| `desktop/native-update.js` (the native app's full updater) | `REPOS`: Fortuan421 first, then Audio-Lab-Pro-Alpha and audio-lab-beta, for the releases list and for the raw `native-feed` file; a 404 or error tries the next name |
| `desktop/main.js` (the page updater, both apps) | `RN_REPOS` / `updTries`: every file at Fortuan421 (API, then raw), then the old names; the Help menu's links open Fortuan421 once it answers, else the current name |
| `index.html` (the page's own check, browser and old shells) | `rnGetAny`: the same order (task RN block) |
| `.github/workflows/native-app.yml`, the Mac mini's lock | `github.repository_owner_id == '360039460' && github.repository_id == '1468147080'`: ids survive the rename, a fork never has them |
| other workflows, the release gate, `native_manifest.js` | read `github.repository` / `GITHUB_REPOSITORY` at run time: nothing to change |
| `desktop/package.json` `build.publish` | the current name (GitHub redirects it) |
| installed apps from before task RN | keep reading the old name through GitHub's redirect: never create a new repository called Audio-Lab-Pro-Alpha or Audio-Lab-Beta |

**The click path (the user, once the new app runs on his Mac):** GitHub > the repository > **Settings** > **General** > **Repository name** > type `Fortuan421` > **Rename**.

**What to watch after it:**
1. Settings > Actions > Runners: the Mac mini runner shows **Idle** (GitHub moves it with the repository).
2. Actions: the next native build (`native-app.yml`) runs its mac job (not skipped) and publishes; the next release gate run promotes as before.
3. In the app: Help > Check for Updates says "up to date" or offers the newest build (it reads Fortuan421 now).
4. His local clone: `git remote set-url origin https://github.com/Audio-lab-DAW/Fortuan421` (the old address keeps working through the redirect).
5. Scheduled tasks are scoped to the repository by name: if a task reports "GitHub access to this repository is not enabled", add Fortuan421 to it in a claude.ai chat (the old name keeps redirecting meanwhile).
6. GitHub Pages: a project site moves to `audio-lab-daw.github.io/Fortuan421/` and the old Pages address does not redirect; the app itself does not use Pages.

## One app: Fortuan 4:2:1 Alpha (task RN, 5 December 2026)

The user's choices A to C of 'Native only' are made: the native app (421Brain always on) is THE app.
- Names: shown "Fortuan 4:2:1 Alpha" in the Dock and Finder (CFBundleDisplayName with LSHasLocalizedDisplayName, and InfoPlist.strings written by afterPack.js, because a ':' cannot be in the .app's file name). CFBundleName stays the file-safe "Fortuan 4-2-1 Alpha": Electron finds its helper apps by it (build 79 stopped at start when it was "Fortuan 4:2:1 Alpha"), so the bold menu-bar title may read "Fortuan 4-2-1 Alpha" (to be seen on the Mac); title and About "Fortuan 4:2:1 (VERSION) Alpha" from the running page; productName and files "Fortuan 4-2-1 Alpha" (`Fortuan-4-2-1-Alpha-<V>-arm64.zip` for the updater, `.dmg` to install by hand, `Fortuan-4-2-1-Alpha-Setup-<V>.exe`); bundle id `com.fortuan.421`; desktop/rn-rename.js.
- Settings: `<appData>/Fortuan 4-2-1 Alpha`; on the first start everything in `<appData>/AudioLab Studio` is copied (never moved or deleted; not the caches, locks, the old downloaded page or the recorded takes, which stay readable where they are), once, with the note "Your settings from AudioLab Pro were copied". The Keychain item of the Assistant is read by `security` and needs nothing.
- Feed: `fortuan-manifest.json` (kind `fortuan-alpha`) on the same `native-app-<run>` releases and `fortuan.json` on the native-feed branch; the newest build is the Latest release. Native Test apps installed before read only `native-test-manifest.json`, which new builds no longer publish, so they get no more full updates; their last page shows "Fortuan 4:2:1 Alpha replaces this app" with Download (Releases, Latest) and "Your settings come along", and offers no more page updates.
- The plug-in host (alengine's plug-in windows) names itself "Fortuan 4:2:1 Alpha Plug-in Host" and shows the Fortuan icon (`bin/fortuan-icon.png`); it stays an accessory (no Dock icon).
- desktop.yml (the Developer Release) makes no more releases. The Linux test executable keeps the internal name `audiolab-native-test`.

## Renaming the engine (task NB 421Brain, 3 December 2026)

The engine's shown name is 421Thalamus (the user, 5 Dec 2026, 21:44; earlier 421Brain): scheduled-task prompts that say 421Brain mean the same engine; new visible text says 421Thalamus; code names stay. (task TH: index.html, desktop/ menus and update window, the engine's one shown error text, the native app's release notes; tools/feature-lab/th/th_edit.js.)

The user (3 Dec, 05:01 Brussels): "The engine right now is called alengine and I'd like to change it to 421Brain". Step 1 (done, v0.541): every name the user can see says 421Brain (About and the update window, Settings > Audio lines, device panels, messages, the performance report, the View menu item "Play Through 421Brain", release notes). Step 2 (not done; the user decides): the names below stay `alengine`. A code name cannot start with a digit, so it would be `brain421`.

| Place | Now | What renaming it would break |
|---|---|---|
| The engine's executable `Contents/Resources/bin/alengine` (CMake target `alengine`, `native-app.yml` copies and signs it) | `alengine` | `desktop/native-engine.js` of every installed build looks only for `bin/alengine`: an app whose shell and engine differ in name finds no engine. A full update ships shell and engine together, so it is safe only if the new shell looks for both names |
| `bin/alengine-version.json` in the bundle | file name | installed builds 0.453 and later read it in the DOWNLOADED app before a full update (`bundleEngine`, the check that the download holds the engine the manifest names) and for "Go back to the previous app": without it that check is silently skipped (the install still goes on) and the kept app shows no engine version |
| `engine` field of `native-test-manifest.json` and the `native-feed` branch ("alengine 0.39") | field value | nothing breaks (installed apps read `engineVersion`; the window now shows 421Brain); keep the field NAMES `engine`, `engineVersion` forever |
| Bridge messages and the engine's ready line (JSON `cmd`s, the `alengine` words in its first line) | protocol | a page newer than its engine (PAGE UPDATE) talks to an old engine: a renamed message is not understood. Never rename; add new names only with a protocol bump |
| The self-check (`selfcheck_verify.js`, `native-app.yml` steps `build/alengine selftest`) | paths | only the build; must change in the same commit as the target |
| Crash reports (macOS names the process `alengine`; the page's error lines) | process name | old reports and new ones would carry different names; harmless |
| Folders and checks under `native/` and `tools/native-lab/` (`fake-alengine.js`, `alengine` in comments and test names) | code | nothing for the user; churn for every lane |

Safe order, if the user wants step 2: (1) a build whose shell looks for `bin/brain421` and falls back to `bin/alengine`, and whose updater reads either version file; release it and wait until the user's Mac runs it (that build and later can take the rename); (2) in the next build, ship the engine as `bin/brain421` plus a `brain421-version.json` AND keep `alengine-version.json` (older installed apps check the downloaded app with it); (3) the CMake target and the checks in the same commit as (2); (4) never rename the manifest fields or the bridge messages. Builds 0.453 to the one in (1) can then still full-update to the renamed app.

## The picks folded into the stages (27 November 2026, task NB-N3g)

Your picks that land in this task, and where each one goes (the rest of AE2 is lane J, task LT; AE3 lane K; AE4 lane L; AE1 lane N):

| Pick | What | Stage |
|---|---|---|
| L14 (AE2) | Never play through the bridge: N2's 40 ms ring is for listening; keep playing on the web output until the native engine makes the played track itself | **a rule for N2c now**: the setting says "native output for playback"; while a track is armed or played from the keys the web output stays, until N3 can make that track natively |
| L13 (AE2) | MIDI read in the engine (CoreMIDI), each note placed at its sample | **N3h** (after the remaining Fractals devices): CoreMIDI in `alengine`, host time to sample time with the device clock, the notes into the engine's instruments; then the played track on the live path (L15) |
| L15 (AE2) | Two paths: the live set (armed or selected track, what it feeds, the master) at 32 to 64 frames, everything else computed 23 to 35 ms ahead on workers, the same bits either way | **N3 core design, built as N3i**: the engine already renders any call size with the same bits (N3c, N3f, N3g), which is what lets a track move between the paths without a change in sound |
| L12 (AE2) | The graph in parallel on the performance cores, the threads joined to the device's workgroup (`os_workgroup`), the critical path shown | **N3i** with L15 (run 31, alengine 0.29: the render-ahead thread joins the workgroup while playing; the parallel graph is still to do): the render-ahead workers; the inputs-done order the bus graph already keeps (N3d) is the schedule |
| L16 (AE2) | Live path rules: only devices under 3 ms on the live path while playing; a look-ahead device on the played track is marked and can be bypassed while recording; a send to a reverb keeps that return live | **N3i**, with the latency each device reports (the compressor 288 frames at 48 kHz, the limiter its look-ahead) |
| L17 (AE2) | A "Live" marker and an honest key-to-sound read-out (buffer, device, compensation, a measured loop-back) | **N2c** (the settings page) and **N5** (the loop-back measurement needs an input) |
| X5 (AE3) | Delay compensation for VST3 latency reports and for changes while playing, on every path (returns, sends, sidechain triggers); Aurora reports 1,152 samples on your Mac | **N4**: the bus graph's compensation (N3d) takes each plug-in's `getLatencySamples`, follows `restartComponent(kLatencyChanged)` by re-aligning between blocks, and lane K's MX-2 per-path map (`pdcMap`) is the reference the native one is compared with |
| AE4, AE1 | Lanes L and N add Clean device cores, resampling and export post-processing to the web engine | each logged one is ported **bit for bit** in its turn, as the devices here are (the port list in the table above) |
| Q9 (AE1) | 64-bit summing | **later, native only**: it changes bits, so it comes after the engine has moved, as a setting, measured against today's float sum (about -152 dBFS of difference) |

## What you can try now

Test app 0.8 (task NL8, below): https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/native-lab-8. Choose the Gryphon in the Output menu and tick Exclusive use, load HALion 7 and kHs Phase Distortion, open their windows, play ten seconds each, paste the report. Stages N2b to N3c change nothing you can hear or click yet.

## What you could try with test app 0.2 (stage N1)

**AudioLab VST3 test 0.2**: https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/native-lab-2 (file `AudioLab-VST3-test-mac-arm64.zip`; open it once through System Settings > Privacy & Security > Open Anyway, as before).

New in 0.2, the second row of the window:
1. **Rate**: switches the Gryphon's sample rate from inside the app. Try 44.1, 96 and 192 kHz with a plug-in playing.
2. **Exclusive use of the device**: tick it, then try to play something from another program through the Gryphon. It should stay silent there until you untick it.
3. **Device volume**: the Gryphon's own volume. Move it in the app and watch Audio MIDI Setup; then move it in Audio MIDI Setup and watch the app.
4. Plug the Gryphon (or the AMS-24) out and in while the app is open: the list should update by itself, and if the device in use goes away the app should move to the default output and say so.
5. "Play test pattern" with nothing loaded now says what to do.

Paste the report as before. The lines to look for start with `[rate]`, `[exclusive]`, `[devices]`.

## The user's report on test app 0.2 (27 November 2026, M4, iFi Gryphon)

"Everything works except finding the Zoom AMS-24."

- **Rate:** switched the Gryphon to 192 kHz from inside the app; Serum 2 played at 192 kHz, 0 failed blocks, 0 overloads.
- **Exclusive use:** taken ("held by process 25743, this app is 25743").
- **Plugging:** the Gryphon was pulled out while in use. The app wrote "the device in use is gone; moving to the default output" and went on; when the Gryphon came back the list showed it again and it was opened again.
- **Device volume:** not written into the report (it has no line of its own); the user reports it as working.
- **A fault found in 0.2, fixed in 0.3:** twice the report shows "block lasts 11610 microseconds" while the Gryphon ran at 48 or 192 kHz. 11,610 µs is 512 frames at 44.1 kHz: after the device was plugged in, the app took its rate from a list made a moment earlier, when the device still said 44.1 kHz, and set the plug-in up at that rate. The plug-in then ran at the wrong rate (too high in pitch) until the rate was switched by hand. 0.3 asks the device again at the moment it opens it. The engine helper (`alengine`) always did.
- **Zoom AMS-24:** not in the list in the first five reports, because macOS itself did not see the unit then. It appeared in the next report (below).

**AudioLab VST3 test 0.3**: https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/native-lab-3

## The user's report on test app 0.3 (27 November 2026): the Zoom AMS-24 works

- **The AMS-24 appeared** as "ZOOM AMS-24 Driver" while the app was open, was opened, and played Serum 2: at 44.1 kHz with 512 and 128 frames, at 48 kHz with 128, at 88.2 kHz with 64 frames (0.73 ms). Exclusive use was taken on it. 0 failed blocks, 0 overloads on the Zoom.
- **Pulled out and put back twice** (the Zoom, then a change to the Gryphon): each time the app moved to the default output, said so, and opened the device again when it returned.
- **The 0.3 fix holds:** after each re-plug the block length in the report matches the rate the device was opened at (11,610 µs at 44.1 kHz, 333 µs at 192 kHz and 64 frames).
- **Gryphon at 192 kHz and 64 frames** (0.33 ms): 0 failed blocks. At 48 kHz and 64 frames with exclusive use, the device reported 1 overload in about 38,000 blocks.
- **The Zoom's own line** (from a later start with it connected): "ZOOM AMS-24 Driver" by ZOOM Corporation, USB; 2 outputs and 2 inputs; rates 44.1, 48, 88.2 and 96 kHz, and the rate can be set; buffer 27 to 4096 frames; 24-bit integer on the wire, 16 formats offered; exclusive use can be taken; **no volume the computer can set**.
- **What the two devices differ in**, which the engine and the app's settings must respect: the Gryphon has a volume the computer can set, the Zoom has none (its volume is the knob on the unit, so a "device volume" control must show "this device has none" there, as the test app does). The Gryphon goes to 768 kHz and 32-bit, the Zoom to 96 kHz and 24-bit. The Zoom has 2 inputs, the Gryphon none. The smallest buffer is 15 frames on the Gryphon at 48 kHz and 27 on the Zoom.

## The user's fourth report on test app 0.3 (27 November 2026), and test app 0.4 (task NL4)

The report: `tools/native-lab/reports/2026-11-27-test-app-0.3-report-4.txt`. The user's words: "I opened some VSTs and turned some knobs. I did notice I did not find Phase Plant, I think, next to VST test version, it would be nice for me to have a search function because I have a lot of VSTs."

What the report shows:
- **Phase Plant was found.** The scan lists "Phase Plant by Kilohearts, instrument, version 2.2.1" among 222 plug-ins (253 bundles, 32 that cannot load). The problem was finding it in a list of 254 lines with no search.
- **14 plug-ins loaded, none failed:** Pro-Q 3 and 4, Pro-R, Abyss, Timeless 3, Kick 3, Faturator, kHs Chorus, Melodyne, Neutron 4, OTT, Omnivocal Beta, Pigments, theTapeStop; 12 windows opened (Melodyne twice, at 812 x 600 and 1024 x 800). New figures: Faturator and kHs Chorus have about 2,086 parameters each (Kilohearts lists its MIDI-learn slots), Kick 3 3,087, Abyss 3,158; Faturator reports 38 samples of latency, OTT 2, Pigments 44.
- **Knobs turned, no line about them.** Test app 0.3 counted moves from a plug-in's window (the read-out "moves in its window") but **never wrote them into the report**. So the report could not say whether the moves arrived. That was the app's gap, not proof of a fault in the path. 0.4 logs them, and the build machine now shows the path working: drags in Surge XT's window reached the host as parameter moves (3 moves, 13 gestures begun and ended, last "A Filter Configuration = 0.57 (Dual 2)").
- **Pigments was silent (peak 0.000 over 595 blocks with the test pattern on).** Notes were sent (it was treated as an instrument, with a note input), and nothing in the app differs from the earlier report where Pigments **played at 44.1 kHz** through the same Bose speaker. The difference is the rate: this time the output was "Bose Mini II SoundLink (eqMac)" at **16,000 Hz** (the Bose in Bluetooth call mode, see the end of `docs/settings-research-audiophile.md`). So the silence is very likely Pigments not making sound at 16 kHz, not the app. On the build machine Surge XT and mda JX10 do sound at 16 kHz (peaks -5.6 and -3.7 dB), so silence at that rate is particular to some instruments. This is a likely explanation, not a proven one: it is confirmed only when Pigments sounds again at 44.1 kHz in 0.4.
- **theTapeStop's silence is expected:** it is an effect, and the test pattern was off while it was loaded, so nothing was fed into it.
- **The output ran at 16 kHz** through eqMac's copy of the Bose. Everything played lost all sound above 8 kHz.

What 0.4 changes (everything else as in 0.3):
1. **Search** above the list: filters as you type over name, maker and kind (instrument, effect, "cannot load"), any order of words, capitals and accents ignored (`SÜRGE XT` finds Surge XT). Cmd+F (also Edit > Find Plug-in) jumps to it, Escape clears it, Enter loads the selected match, the down arrow moves into the list. A kind filter (all, instruments, effects, cannot load), sort by name or by maker, or group by maker with a heading and a count per maker. "12 of 222" beside it (plug-ins that can load; the ones that cannot are counted apart). The last 8 plug-ins loaded stay on top, marked "recently loaded", kept between starts. The computer keys only play notes when the search field does not have focus.
2. **Parameter moves:** the host's component handler now counts performEdit, beginEdit, endEdit and restartComponent (and which of those said "all values changed"), and keeps the last parameter moved and its value. The read-out shows "moves in its window: N   notes sent: N". The report gets "[param] Pigments: first move from its window: …" at once, and when a plug-in is replaced or the app quits, "[param] Pigments: 37 moves from its window (gestures begun 12, ended 12), last: Macro 1 = 0.62 (62 %)". Clicks, drags and scrolls in the plug-in's window are counted too, so if the mouse was used there and nothing reached the host, the line says so plainly.
3. **Output warning:** when the chosen output runs at 16 kHz or less, a red line at the top and a `[warning]` line in the report. When the output is a Bluetooth device, or a device named after one (eqMac's copy), the line names call mode and gives the fix: choose another input in System Settings > Sound > Input, or quit the app using the microphone. The app follows the rate by itself when it comes back.
4. **Notes:** "[notes] Pigments: 48 notes sent (46 from the test pattern, 2 from the keys), output peak 0.000: SILENT although the notes reached it …", with the rate named when it is below 44.1 kHz. For an effect: how many blocks of test sound were fed into it, so "silent because nothing was fed" can be told apart from "silent although fed".

Tested on the build machine (virtual M1, macOS 15, run 45998343614, commit e58f1e8: this is the published build). A later commit (52e2af7) only rewords the silent-instrument hint ("some instruments" instead of "many") and lets the self test count drag moves after JUCE delivers them; its two runs were cancelled after 15 minutes without a Mac runner (the runners were busy), so the published zip still has the first wording. The next native-lab run with release on will carry it: the app builds and starts; search "SÜRGE XT" 2 of 2, "instrument" 1 of 2 (Surge XT), "effect" 1 of 2 (Surge XT Effects), "zzzz-nothing" 0 of 2; grouped by maker gives 1 heading; Surge XT loaded, its window opened, 45 notes sent, peak 0.187; the drags reached the host as moves. **Not tested:** anything by hand, the Bluetooth warning (the build machine has no Bluetooth device and runs at 48 kHz), and Pigments, Phase Plant or any paid plug-in.

**AudioLab VST3 test 0.4**: https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/native-lab-4 (a pre-release; the desktop app's latest release stays v0.223.0).

What to try: search for Phase Plant, load it, turn a few knobs in its window, play the pattern, paste the report. Before that, take the Bose out of call mode (or pick the Gryphon), and load Pigments once more to see whether it sounds at 44.1 kHz.

## The user's fifth report on test app 0.4 (27 November 2026, 18:04 Brussels), and test app 0.5 (task NL5)

The report: `tools/native-lab/reports/2026-11-27-test-app-0.4-report-5.txt`.

What it shows:
- **Search works**: Phase Plant was found and loaded (Kilohearts 2.2.1, 2,174 parameters, 251 ms, its window 1259 x 642).
- **Knob moves reach the host**: 1,428 moves from Phase Plant's window, gestures begun and ended 4 and 4, last "Lane 2 > Gain = 0.83 (+3.61 dB)".
- **Phase Plant stayed silent**: peak 0.000 on the iFi Gryphon at 48 kHz (63 notes) and at 44.1 kHz (80, then 113 notes), 0 failed blocks, about 96 microseconds per 512-frame block. Pigments was silent the same way in report 4. So the 16 kHz explanation from report 4 is wrong at least for Phase Plant: the rate was fine here.
- **The Gryphon** was off at the start (not in the [device] list), appeared during the scan and the app switched to it by itself, but 0.4 wrote no [device] line for a device that appears later.
- **32 bundles are Intel-only**: Output's Arcade, Black, Boost, Brass, Clone, Duck, Hatz, Infiltrator, Minipol, PitchMonster, Shaper2, Tantrum, Tapex2, Texture, Transient Master, Vybz, Midnight Mirage, and all 14 RX 9 plug-ins. **One is broken**: helisert_6.0 ("Could not create Bundle").
- **Mojibake**: "12‚ÄØ%" and "‚àí3.26‚ÄØdB" are a narrow no-break space and a minus sign, written as UTF-8 by 0.4 and read as Mac Roman.

### The cause found for the silent instruments (by reading the code against the SDK and JUCE, then measuring)

0.1 to 0.4 set plug-ins up through the VST 3 SDK's helper `PlugProvider`. Checked line by line against JUCE's VST3 host (`juce_VST3PluginFormatImpl.h`) and the SDK's own sources, two things differ, and both matter only for plug-ins whose processor and controller are separate objects that talk to each other, which is how Kilohearts and Arturia build theirs (JUCE-built plug-ins such as Surge XT and Serum share one object, which is why they always sounded):
1. **The controller was never given the processor's state.** `PlugProvider` initialises both halves and connects them, but never calls `IEditController::setComponentState`. JUCE does it right after connecting (`synchroniseStates`). A plug-in whose controller loads the start patch and hands it to the processor on that call never gets a patch into its processor.
2. **Messages between the two halves were dropped unless they came from the main thread.** `PlugProvider` connects them through the SDK's `ConnectionProxy`, whose `notify` says "We discard the message if we are not in the UI main thread". JUCE connects the two directly. A plug-in that prepares its patch on a loader thread and sends it from there loses it.

The bus set-up, process data, events and process context were also checked against the list in the task (arrangements before `setActive`, main output and event input active, aux outputs off but given buffers, `setupProcessing` with the real rate and largest block, `setProcessing(true)` after `setActive(true)`, buffers for every output bus, note-on on channel 0 with velocity 0 to 1 and a matching note-off, offsets inside the block, tempo, time signature, project time and the playing flag, `kSample32`, the main thread's run loop turning): 0.4 already did these, except that it set up the buses before `setupProcessing` (the validator and JUCE do it after), forced stereo on the main buses, and activated only the first event input. 0.5 follows the validator's order and the plug-in's own preferences there too, but nothing found there explains a silent instrument.

**What is proven and what is not.** The two gaps are real (the code shows them). That they are what silences Phase Plant and Pigments is the most likely explanation, not yet proven: neither plug-in is on the build machine (both are paid; Kilohearts' free plug-ins and Phase Plant's trial come only through the Kilohearts Installer with a signed-in account, which a build machine cannot do lawfully). To prove the mechanism, 0.5 brings a small test instrument, **AL Strict Synth**, built to behave the way we suspect: it only sounds after its controller has been given the state and has sent the patch from a loader thread. And to prove it on your Mac, 0.5 measures it there (below).

### Built (0.5)
1. **The host** (`native/host/vst3_format.cpp`): its own set-up instead of `PlugProvider`: component and controller created and initialised, the component handler set, the two connected through counting links that deliver messages from any thread (as JUCE), then `setComponentState` with the processor's state. Then `setupProcessing`, `setBusArrangements` with the arrangements the plug-in prefers (read back and logged), main buses on (aux buses off, still given buffers), every event input on, `setActive(true)`, `setProcessing(true)`. Process context with system time and bar position as well. `HostOptions` holds each of these choices, so each 0.4 behaviour can be switched back one at a time.
2. **Diagnostics** ("Diagnostic lines in the report", on by default): `[diag]` lines per plug-in with the buses it offers (name, main or aux, channels, default on or off), the arrangements it prefers and what it now has, the result of every call (initialise, connect, setComponentState, setupProcessing, setBusArrangements, each activateBus, setActive, setProcessing), the buffers given; and at the summary: blocks in which the plug-in's own main output held sound (measured before the app copies or halves it), other output buses, silence flags it set, process() results, notes handed over and refused, parameter changes, and the messages between its halves (to each side, from other threads, dropped).
3. **"Why silent?"** (and by itself once, when you stop the pattern and an instrument stayed silent): loads the plug-in again in a separate process and plays 2 s of the pattern under nine set-ups: the 0.5 host, the 0.4 host, and 0.5 with one thing changed (no state given to the controller; off-thread messages dropped; buses as in 0.4; unique note ids; every audio bus on; transport stopped; its first factory preset). One `[probe]` line each (sound or silent, peak, blocks with sound, messages) and a one-line conclusion. The same on the command line: `alvst3 diag`.
4. **Factory presets**: the plug-in's program list (through `IUnitInfo` and its program-change parameter) and `.vstpreset` files in the standard folders, in a menu. Phase Plant and Pigments keep their presets in their own windows, so the report says to choose one there; a `[state]` line says when the plug-in's state changed size since loading (a preset was loaded).
5. **`[device] appeared:`** a line with the same details for a device that is switched on or plugged in after the start.
6. **At the end of every report**: `[rosetta]` the Intel-only bundles ("These need Rosetta: a helper comes later") and `[broken]` the ones that could not be read.
7. **`[clap]` and `[au]`**: the CLAP folders (`~/Library/Audio/Plug-Ins/CLAP`, `/Library/Audio/Plug-Ins/CLAP`) and the Audio Units folders (`Components`) listed, not loaded: counts, Apple Silicon or Intel-only, kinds (from the Audio Unit's Info.plist) and names, for decision D5.
8. **The report in ASCII**: narrow and no-break spaces become spaces, the minus sign and dashes a hyphen-minus, and so on; if anything outside ASCII is left (an accented name), the file starts with a UTF-8 byte order mark.
9. Everything else as in 0.4 (search, knob moves, the Bluetooth warning).

Code: `native/host/vst3_format.cpp` (host), `native/host/diag.cpp` (probe, [diag] text, the CLAP and AU listing), `native/host/plugin_api.h`, `native/host/cli.cpp` (`alvst3 diag`), `native/testapp/main.mm` (the app), `native/testapp/strictsynth/` (the test instrument, built only for the tests), `.github/workflows/native-lab.yml`.

### Tested
Build machine: GitHub's `macos-latest` runner (virtual Apple M2 Pro, macOS 26.7.2), run 46041572291 on commit 141af31 (main with this task's commit 0e3bb3a): this is the published build. The `macos-15` run queued for 12 minutes without a machine and was cancelled once `macos-latest` started; the `macos-14` run was cancelled by GitHub at once. Also on Linux here (`alvst3 diag`, normal and under AddressSanitizer + UndefinedBehaviorSanitizer: no errors).
- **AL Strict Synth** (the test instrument) at 48 and 44.1 kHz: 0.5 host SOUND (-8.0 dB, sound in 188 of 188 blocks, 1 message from its loader thread delivered); 0.4 host SILENT (0 of 188); 0.5 without the state given to the controller SILENT; 0.5 with off-thread messages dropped SILENT (1 message dropped); buses as in 0.4, unique note ids, every bus on, transport stopped: all SOUND. Conclusion line: "the 0.4 host's set-up was the cause ... Silent again with: 0.5 without giving the controller the processor's state; 0.5 but messages from other threads dropped". The same in the app itself: loaded, 47 notes, live peak 0.200 ("it sounded"), and the same probe from the app's child process.
- **Surge XT**, **mda JX10**, **Note Expression Synth** (48 and 44.1 kHz): sound under all nine set-ups (nothing broken by the change; Surge's controller answers setComponentState with "not implemented", which is allowed).
- **The app** with Surge XT: search, grouping, load, window, 47 notes, peak 0.192, drags reached the host (3 moves, 13 gestures), [diag] lines, the probe from a child process (all nine set-ups sound), `[state]` line, `[clap]` 2 bundles and `[au]` 2 bundles listed with names and kinds (Surge's CLAP and Audio Unit copied there by the workflow).
- **Report encoding**: the strict-synth report is pure ASCII (no BOM); the Surge report starts with EF BB BF because its self-test search "SÜRGE XT" is written into it.
- Pre-release `native-lab-5` published; the latest release is still v0.223.0 (checked after publishing).

### What only your Mac can prove
Whether Phase Plant and Pigments now sound, and if they still do not, which of the probe's set-ups (if any) makes them sound. The `[probe] ... conclusion:` line says it in one sentence.

**AudioLab VST3 test 0.5**: https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/native-lab-5 (a pre-release; open it once with Open Anyway as before).

What to try: choose the Gryphon at 44.1 kHz, load Phase Plant, open its window, play the pattern ten seconds, stop it; the same with Pigments; if either stays silent, wait for the [probe] lines (10 to 40 s), then choose a preset in its own window and play again. Paste the report.

## The user's sixth report, on test app 0.5 (27 November 2026, 20:12 Brussels): "works well"

The report: `tools/native-lab/reports/2026-11-27-test-app-0.5-report-6.txt`.

What it shows:
- **Pigments sounds now.** Loaded in 3.5 s (4,365 parameters, 128 programs through VST3, latency 44 samples), `setComponentState` = ok, 155 notes from the pattern, sound in 2,854 of 3,468 blocks, peak -13.4 dB, on the Bose and then on the iFi Gryphon at 44.1 kHz. Average 0.69 ms per 11.6 ms block (5.9 %), worst 1.69 ms (14.6 %), 0 failed blocks, 1 overload reported by the device (at the switch to the Gryphon). In reports 4 and 5 it was silent with the 0.4 host: the 0.5 host's set-up (state given to the controller, messages from any thread) is what fixed it. The "Why silent?" probe never had to run.
- **Phase Plant was not played this time** (0 notes sent, its window open, `setComponentState` = not implemented, which is allowed). Whether it sounds is still open.
- **Pigments' knob moves did not reach the host**: 222 drag steps and 2 clicks in its window, 0 parameter moves, 0 gestures begun. In report 5 Phase Plant's moves did arrive (1,428). Not known yet whether the drags were on knobs or in its preset browser, or whether Pigments reports moves in a way the host does not catch.
- **The iFi Gryphon runs at 16-bit integer on the wire** ("format on the wire: 16-bit integer, 2 ch, 44100 Hz", 60 formats offered). macOS turns the float mix into 16 bits before the DAC. Set in Audio MIDI Setup; the native engine should choose the deepest integer format when it opens a device.
- **Devices**: the Bluetooth speaker came back at 44.1 kHz and the app followed ("switched to 44100 Hz from outside this app; following it"); when the eqMac device went away it moved to the default output by itself; the Gryphon was switched on during the run and got a `[device] appeared` line. One blank device appeared for a moment during the Bluetooth reconnect ("(, unknown) ... now 0 Hz").
- Scan: 253 bundles, 221 readable, 222 plug-ins, every bundle in a separate process; 31 Intel-only (Midnight Mirage, Output's Arcade, Black, Boost, Brass, Clone, Duck, Hatz, Infiltrator, Minipol, PitchMonster, Shaper2, Tantrum, Tapex2, Texture, Transient Master, Vybz, 14 RX 9), 1 broken (helisert_6.0). `[au]` 104 Audio Units (96 Apple Silicon, 8 Intel-only), `[clap]` none. The report is ASCII; two empty lines between summaries.

Next: task NL6 (below).

### The user's ninth report (22:30 Brussels): test app 0.7 works

The report: `tools/native-lab/reports/2026-11-27-test-app-0.7-report-9.txt`.
- **The Gryphon now runs at 32-bit integer** on the wire (the user changed it in Audio MIDI Setup); `[format]` confirms the deepest integer format at 44.1 kHz is in use. Exclusive use taken and held.
- **Every plug-in tried sounded, all at or below 0 dBFS, the safety limiter never engaged**: Phase Plant (-0.2 dBFS), Pigments, kHs Phaser, Dawesome Abyss and BABY Audio Atoms (separate controllers, IConnectionPoint, messages delivered), Sinevibes Albedo, iZotope Aurora (latency 1,152 samples = 26.1 ms, to be compensated), Steinberg HALion 7 (33 output buses, only the main one on; program "MIDI Channel 1" loaded).
- **Knob moves** reached the host from all except HALion 7 (37 mouse uses, 0 moves, and the 200 ms poll found no value changed either: the clicks were probably in its browser, not on parameters). No plug-in changed a value without telling the host.
- **Plug-in strings are clean** ("17.1 ms", "90 %"). Aurora writes decimals with a comma ("35,25"): that is the plug-in's own locale, fine.
- **Slowest blocks are explained**: HALion's worst 5.6 ms of 11.6 ms with nothing happening (its own work) and one 1 ms after a click in its window.
- Small things for the next test app: (1) HALion's "blocks with a silence flag" (66,460 to 126,176) exceeds the blocks processed: the count is per bus, not per block; (2) after HALion's window opened, the output moved from the Gryphon back to "Bose Mini II SoundLink (eqMac)" (line 481): find out whether the user chose it or the app moved by itself (it must never leave a device the user picked, unless the device goes away). **Answered by the user (22:32 Brussels): they switched it themselves in the menu**, so it is not a bug; NL8 still logs the reason on every [output] line; (3) the degree sign from report 8 ("21¬inf") was not exercised here: test it with kHs Phase Distortion's Spread.

### The user's eighth report (22:25 Brussels, still test app 0.5)

The report: `tools/native-lab/reports/2026-11-27-test-app-0.5-report-8.txt`. Still 0.5 (the user had not opened 0.7 yet).
- **Effects work**: kHs Phase Distortion, kHs Phaser (Kilohearts, single component) and theFlangerPhaser (Thenatan, a separate controller connected through IConnectionPoint, 1 message delivered) all processed the test sound, and their knob moves reached the host. kHs Phaser cost 0.06 ms per 11.6 ms block.
- **Phase Plant** loaded again and played at -0.3 dBFS this time (its own lane gains turned), 55 and 56 notes.
- **Exclusive use** of the output was taken and held by the app (process 41016).
- **A new string problem**: kHs Phase Distortion's Spread shows "21¬inf": a degree sign (U+00B0) read as Mac Roman ("¬∞") and then the ∞ turned into "inf" by 0.5's clean-up. The next test app must map ° to " deg" (and check other symbols: µ, ±, ×, ∞) before anything else, in plug-in strings too (0.7 cleans plug-in strings; check it handles U+00B0).
- Still one device overload per run, at the device switch.

### The user's seventh report (20:17 Brussels): Phase Plant sounds, and Pigments' knobs do reach the host

The report: `tools/native-lab/reports/2026-11-27-test-app-0.5-report-7.txt` (the same run continued).
- **Phase Plant sounds**: 136 notes, sound in 2,314 of 3,438 blocks; `setComponentState` = not implemented (allowed). With the 0.4 host it was silent (report 5). Both of the user's main instruments now play in the host.
- **Pigments' knob moves do arrive**: 938 moves, 19 gestures begun and ended, last "Wavetable 1 PM Amount = 0.37"; 465 parameter changes handed to the processor; 5 restarts because all values changed (presets loaded). The 0 moves in report 6 were drags outside knobs (preset browser). So NL6 item 1 is not a host fault; the poll check for unreported moves is still worth having. Phase Plant: 98 moves, 98 gestures, 12 restarts.
- **Phase Plant peaked at +27.9 dBFS** inside the plug-in (output peak 1.000 after the app): the patch as the user left it was far over full scale. The app must protect the ears and the DAC: a plug-in output past 0 dBFS should be shown (a [warning] line and a red meter) and the master must never pass full scale (the engine already keeps bad samples and values past full scale from the DAC). NL6 or the next task: add the warning.
- **Worst block 5.4 ms (47 %)** of 11.6 ms with Phase Plant and Pigments while their windows were in use (average 9 % and 6 %); no failed blocks, 1 overload (at the device switch). Log when the worst block happened (window opened, preset loaded, knob moved) so a spike can be tied to its cause.
- **Mojibake again** in strings that come from the plug-in itself ("17.1‚ÄØms": Phase Plant's narrow no-break space): the ASCII clean-up does not reach parameter value texts. NL6: run every plug-in string through the same clean-up.
- Empty lines between summaries still there (NL6 item 4).

**The user's decision (20:20 Brussels): skip test app 0.6 for testing.** NL6 finishes and publishes as planned, but the user only tests the next version: task NL7 builds test app 0.7 on top of NL6 with the three findings above (the warning past 0 dBFS with a red meter, the worst block tied to its cause, plug-in strings cleaned) plus anything from NL6's list not finished, and that is the version the user is given.

### The user's tenth report (28 November, 00:22 Brussels): test app 0.8 works

Report: `tools/native-lab/reports/2026-11-28-test-app-0.8-report-10.txt`. The user: "the test app works well."

- **Six plug-ins sound, none past full scale:** Phase Plant (peak -0.2 dBFS), Pigments (-12.4), Ozone 11 (-0.1), Abyss (-7.0), HALion 7 (-4.5), kHs Phase Distortion (-2.1); the safety limiter engaged 0 times; process() never failed; no notes refused.
- **The output stayed where it was put (NL8 fix 1 works):** the Gryphon was off at the start, appeared during the session (32-bit integer on the wire, 60 formats), was chosen in the menu ("why: chosen in the Output menu with the mouse"), exclusive use taken; when the system's default output changed twice, the app stayed on the Gryphon both times. Device latency 13 + 13 frames.
- **Silence flags counted per block (NL8 fix 2 works):** HALion 7: 1,375 of 5,024 blocks on the main bus (162,143 summed over its 33 buses, shown separately).
- **Plug-in text (NL8 fix 3):** no mojibake anywhere in the report; Ozone writes its own decimal comma ("-2,20"), which is the plug-in's text, not an encoding fault. The degree sign of kHs Phase Distortion's Spread was not moved this time.
- **New finding for NB (not a new test app):** the 200 ms parameter poll is cheap for most plug-ins (0.02 to 0.47 ms) but expensive for Ozone 11: 32.2 ms on average and a worst 509 ms per poll of its 687 values, on the main thread. The worst audio block in the report (5.9 ms, 50.7 % of the block) came during Ozone gestures. The real app must not poll every parameter of every open window: poll only parameters without performEdit history, stop polling a plug-in whose poll takes over 2 ms, and never on a timer while the user drags.
- Abyss: worst block 25.7 % with nothing happening (its own work). Pigments reports 44 samples latency (1.00 ms), to be compensated.

## Test app 0.8 (task NL8, 27 November 2026): built on 0.7 with the three things from report 9

Code: `native/testapp/main.mm` (the output), `native/host/vst3_format.cpp`, `plugin_api.h`, `diag.cpp` (silence flags), `native/host/live_tools.h` (symbols), `native/host/cli.cpp` (`alvst3 nl8`), `native/testapp/strictsynth/` (AL Strict Synth 0.8), `tools/native-lab/nl7/live_tools_test.cpp`, `.github/workflows/native-lab.yml`. Everything else as in 0.7.

### 1. Why the output left the Gryphon in report 9 (line 481), from the code and the log order
In 0.7 an `[output]` line is written only by `startDevice`, and every path into it except one writes its own line first: the device list (`[devices] the list changed` / `the device in use is gone`), a rate change from outside (`[rate] ... from outside this app`), the Rate menu (`[rate] asked for`), Device > Use the deepest format (`[format] ... as you chose`). 0.7 did not act on the default-output, exclusive-use or format notifications at all (they reached `outside:` and fell through), so neither eqMac making itself the default nor HALion's engine could move it. Report 9 has no such line before line 481, and no `[devices]` line anywhere in that stretch. The one path without a line of its own is the **Output menu's action** (`deviceChanged:`): the Bose (eqMac) entry was chosen in the menu, by a click or by a key while the menu had keyboard focus. 0.7 did not record which, and it gave the Gryphon's exclusive use back without a line. So the user (or a stray key) chose it; the app did not move by itself, but 0.7 could not prove it. The user confirmed it at 22:32 Brussels: they switched it themselves in the menu.

### 1. What 0.8 does
- **Every `[output]` line ends with `why: ...`**: "chosen in the Output menu with the mouse" / "with the keyboard (key code N)", "the system's default output, at the start", "the device in use (X) went away; the system's default output; the app goes back to X, which you chose, when it returns", "the device you chose (X) is there again", "the system's default output changed to X (you have not chosen an output...)", "the rate you chose", "its rate was changed from outside this app", "Device > Use the deepest format". Choosing the device already in use says so and changes nothing.
- **A chosen device is never left** unless it goes away. Choosing an output in the menu, or turning on exclusive use, picks it (kept by its UID, which survives a reconnect). The system's default output changing (`[default]` line), another program taking or releasing exclusive use (`[exclusive]` line) and format changes (`[format] ... the output stays on this device`) are logged and never move the output. Only while nothing is chosen does the app follow the default output.
- **Back when it returns**: on a device-list change, and 4 times a second as a safety net (whatever moved the output), the app goes back to the chosen device as soon as it is there with a name and a rate, and takes exclusive use again if it was on (`[exclusive] ... taken again, as you had it on`). Giving exclusive use back when moving away is now logged too.
- The Output menu no longer takes keyboard focus, so typed keys cannot change it.

### 2. Silence flags per block
`blocks with a silence flag set by the plug-in` now counts each block once whatever the number of buses, and splits it: "X of Y (on any of its 33 output buses; on the main bus: M, W of them although the main bus held sound; flags summed over all buses: S)". 0.7 printed S (HALion 7: 126,176 for 3,858 blocks).

### 3. Symbols in plug-in texts
`asciiClean` already mapped U+00B0 to " deg" in 0.7 (report 8's "21¬inf" came from 0.5, whose `stringWithFormat %s` read the UTF-8 bytes C2 B0 as Mac Roman "¬∞" and then turned ∞ into "inf"). 0.8 checks it, with micro, plus-minus, times, infinity, squared and cubed (u, +/-, x, inf, 2, 3), and also repairs these symbols when they arrive already turned into Mac Roman letters ("¬∞" -> " deg", "¬µ", "¬±", "√ó", "‚àû", "¬≤", "¬≥", and U+202F, U+2212, U+00A0 likewise). A unit of "°" becomes "deg".

**AL Strict Synth 0.8** (test instrument, not shipped) adds "Spread" (unit °, value "21°"), "Symbols" (value text with µ ± × ∞ ² ³ °, and at 1.0 the same as Mac Roman mojibake) and a second instrument in the same bundle, **"AL Strict Synth 33 outs"**: 33 stereo output buses like HALion 7 (all main, all off until the host turns them on), silence flags on every bus it leaves silent, and a deliberately wrong flag on the main bus every 50th block.

### Tested
Build machine: GitHub's `macos-latest` runner, run 46072090047 on commit 69cf461, then the published build, run 46074328660 on commit f736ba2 (the same app plus one more device check).
- **Device simulation in the app** (`--devsim`, report `c-devsim`): the self-test makes a test output (an aggregate device around the runner's own, with a fixed UID), and: made it the system's default while nothing was chosen, the app followed and said why; default back, followed back; chose it in the Output menu (the self-test standing in for a click); changed the system's default to another output (Null Audio Device) and back: `[default] ... this app stays on AL test output (NL8), which you chose`, no move; destroyed it as if unplugged: `[devices] ... went away`, `[output] Apple Virtual Sound Device ... why: the device in use (AL test output (NL8)) went away; the system's default output; the app goes back to AL test output (NL8), which you chose, when it returns`; made it again with the same UID: `why: the device you chose (AL test output (NL8)) is there again`. **6 of 6 checks passed.** The aggregate refuses exclusive use ("who?"), so the retake of exclusive use after a return was not provable here. The release run adds a check on BlackHole: chosen with exclusive use, the system's default output changed three times (once to the held device itself): the app stayed and kept exclusive use. **7 of 7 checks passed** there.
- Pre-release `native-lab-8` "AudioLab VST3 test 0.8" (run 46074328660), ad hoc signed, not latest. The latest release afterwards is still v0.270.0, as before this task.
- Every `[output]` line in all six app runs has a reason (0 without).
- `alvst3 nl8` (Mac and Linux): Spread "21 deg", unit "deg"; Symbols "us +/-3 x2 inf m2 m3 21 deg", also from the mojibake text; the 33-bus instrument: 400 blocks, a flag in 400 of them, on the main bus in 47 (the 40 silent ones at the start and 7 wrong flags while it held sound), 12,847 bus-flags summed. In the app (`c-strict33`): "2119 of 2119 (on any of its 33 output buses; on the main bus: 768, 27 of them although the main bus held sound; flags summed over all buses: 68576)".
- `tools/native-lab/nl7` (live_tools.h, 19 checks with the 6 new text checks): all passed normally, under ASan+UBSan and under TSan, on the Mac and on Linux.
- Linux here: `alvst3 nl8`, `alvst3 nl7`, `alvst3 diag` on AL Strict Synth 33 outs (48 and 44.1 kHz) and mda JX10, built with AddressSanitizer + UndefinedBehaviorSanitizer: no errors.
- Surge XT, mda JX10, AL Strict Synth (loud and sneaky modes) as in 0.7.

### Not verified
The Gryphon, HALion 7 and kHs Phase Distortion themselves. Taking exclusive use again after a real unplug and replug (the test device refuses exclusive use). A real Bluetooth reconnect coming back.

### What to try (0.8)
**AudioLab VST3 test 0.8**: https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/native-lab-8 (a pre-release; Open Anyway as before).
1. Choose the Gryphon in the Output menu and tick "Exclusive use of the device".
2. Load HALion 7, Open its window, play the pattern ten seconds, stop.
3. Load kHs Phase Distortion, Open its window, turn Spread, play ten seconds, stop.
4. Paste the report. Every `[output]` line says why; the Gryphon should stay all along. The `[diag]` silence line now reads "X of Y blocks".

## Test app 0.7 (task NL7, 27 November 2026): built on 0.5 with everything from reports 6 and 7

0.6 (task NL6) never ran; the user decided to test only 0.7. Code: `native/host/live_tools.h` (new: text clean-up, safety limiter, event ring, slowest blocks, parameter poll; no window or sound card needed), `native/host/vst3_format.cpp`, `native/host/plugin_api.h`, `native/host/cli.cpp` (`alvst3 nl7`), `native/testapp/main.mm`, `native/testapp/strictsynth/`, `tools/native-lab/nl7/`, `.github/workflows/native-lab.yml`.

### Built
1. **Loud output.** The app measures each plug-in's own output, before its half level. The first time it passes 0 dBFS, the app writes one `[warning]` line naming the plug-in, the peak in dBFS and the time, and turns on a red OVER mark on a new output meter (middle row, right). The mark stays until clicked. After the half level, a **safety limiter on the app's output only** applies: stereo linked, gain set sample by sample (so no sample passes the ceiling), 150 ms release, ceiling -0.18 dBFS, then a hard clip at full scale, and NaN or infinity made silent. Nothing inside the plug-in changes. At the summary, a `[level]` line gives the blocks past 0 dBFS, the peak, the first and last time, how often the limiter engaged and the deepest gain reduction.
2. **What caused the worst block.** A ring of 1,024 recent events (`EventRing`): plug-in loaded; window opened or closed; preset or program loaded by the host; restartComponent with its flags named; state set; gesture began or ended (with the parameter's name); device opened; rate, buffer and format changed; click in the plug-in's window; probe started. The window and the plug-in's own threads write to it with one atomic add each; nobody waits. The audio thread only stamps each block's start with the same lock-free clock and keeps the 3 slowest blocks, at least 100 ms apart. In the `[audio]` summary each of them has its time and what happened in the 100 ms before it and during it, or "nothing happened ... (the plug-in's own work, or the system)".
3. **Plug-in strings.** The mojibake in report 7 ("17.1‚ÄØms") came from `[NSString stringWithFormat:]`. Its `%s` reads a C string as Mac Roman, so the UTF-8 bytes of U+202F became three letters before the 0.5 clean-up could see them. 0.7 formats the report into UTF-8 bytes (`fmt`/`NSF`). Every string a plug-in gives (names, makers, versions, parameter titles, units, value texts, program names, bus names, .vstpreset names) goes through one table, `asciiClean`, which the app's own text also uses. A report that still holds a non-ASCII letter (an accent) starts with a UTF-8 byte order mark.
4. **The DAC's bit depth.** When a device opens, a `[format]` line gives the physical format on the wire and the deepest integer format at the current rate. If the DAC runs at fewer bits than it takes (the Gryphon: 16-bit integer at 44.1 kHz), a `[warning]` says so and how to change it: Audio MIDI Setup > the device > Format. A new menu item, **Device > Use the deepest format**, sets `kAudioStreamPropertyPhysicalFormat` to the deepest integer format at the current rate, with the same mixability. It runs only when the user chooses it, and logs the format before and after (`setPhysicalFormat` from `native/common`, not changed).
5. **Devices.** A device that appears with an empty name or at 0 Hz is asked again every 250 ms for up to 2 s. If it goes away in that time it gets no line; if it is still nameless, its line says "(no name after 2 s)".
6. **Report.** No empty lines between the summaries. "not played: play the pattern to test it" when no notes were sent. `[load]` gives the latency in samples and ms, and says once per report "the app will compensate this later".
7. **Unreported parameter changes.** While the plug-in's window is open, the app reads every parameter with `getParamNormalized` every 200 ms on the main thread. A value counts when it changed without coming through `performEdit`, the host did not set it itself, and the plug-in did not announce a preset with `restartComponent(kParamValuesChanged)`. Read-only parameters (meters) are left out. Live lines "[param] X: changed without telling the host: name" for the first 5 names; the summary gives the count, the first 5 names and the poll's cost.

**AL Strict Synth 0.7** (test instrument, not shipped) adds a "Loud (+20 dBFS)" switch (output peak 10.0) and a "Sneaky drift" switch. With Sneaky drift on, the controller keeps changing "Dérive" without telling the host. It also adds value texts with U+2212, U+202F and U+00A0, an accented parameter title and program name, a program list ("Café Init", "Loud − test") and an empty window of its own. The app's self-test sets parameters by name (`--set-param "name=value"`) and can try the new menu item (`--deepest`).

### Tested
Build machine: GitHub's `macos-latest` runner, run 46059753706 on commit f7081c5. This is the published build.
- `alvst3 nl7` on AL Strict Synth: the plug-in strings carry none of U+202F, U+2212 or U+00A0 ("-8.0 dB", "12.5 ms", "Café Init"; the accent stays). Loud mode: the plug-in at +20.0 dBFS in 140 of 140 blocks, the app's output peak 0.980 (-0.18 dBFS), the limiter engaged once with up to 14.1 dB of reduction. Sneaky mode: 5 changes in "Dérive" found. The host's own changes to Sneaky drift and Level were not counted. The event ring recorded the state set and the preset loaded.
- `tools/native-lab/nl7` (the checks of `live_tools.h`): 13 of 13 passed, normally, under ASan+UBSan and under TSan (the ring with 4 writer threads and a reader). This was on the Mac and on Linux.
- **The app** with AL Strict Synth in loud mode: one `[warning] AL Strict Synth: its own output passed full scale (0 dBFS): peak +20.0 dBFS at 20:13:11.113`. `[level]`: past 0 dBFS in 1,089 of 1,190 blocks, the limiter engaged once (-14.2 dB), the app's output peak 0.980, never past full scale. **Sneaky mode**: the live line "changed without telling the host: Dérive", then 43 changes in 58 polls (0.01 ms per poll). **Surge XT**: no unreported changes (2,855 values polled, 0.42 ms on average, worst 3.3 ms). The slowest block (5.4 ms) is tied to "a plug-in was loaded (30 ms before)"; the others say "nothing happened". The level stayed below 0 dBFS (-7.7 dBFS) and the limiter never engaged. **mda JX10** sounds. Every report has 0 empty lines and starts with a BOM only where an accent remains. The build machine's only device is float ("Apple Virtual Sound Device", 32-bit float), so `[format]` says "none (float only)" and the menu item answers "no integer format at 48000 Hz to choose; nothing changed".
- The nine probe set-ups: AL Strict Synth, Surge XT, mda JX10 and Note Expression Synth behave as in 0.5. All sound under the 0.5 host. The strict synth is silent only without the state, with off-thread messages dropped, and under the 0.4 host. With its new program list, its "first factory preset" set-up now runs ("Café Init": sound).
- Linux here: `alvst3 nl7` and `alvst3 diag` (AL Strict Synth, mda JX10 at 48 and 44.1 kHz) built with AddressSanitizer + UndefinedBehaviorSanitizer: no errors.
- Pre-release `native-lab-7` "AudioLab VST3 test 0.7", ad hoc signed, not latest. The latest release afterwards was v0.270.0, published by the app's own release at 19:53, before this pre-release (20:14); it was v0.223.0 when this task started.

### Not verified
Phase Plant and Pigments themselves. The warning with a real 16-bit DAC, and switching to its deepest format (the build machine has no integer device). The 2 s wait on a real Bluetooth reconnect. The OVER mark and the meter by eye; the screenshots are in the results branch.

### For the native engine lane (not done here: `native/engine` is that lane's)
When `alengine open` is asked for bits/integer (or by default on a device whose physical format is integer), it should choose the deepest integer physical format at the current rate with the same mixability. `listPhysicalFormats` and `setPhysicalFormat` in `native/common/coreaudio.cpp` already do it, as the test app's menu item does. It should also log the format before and after, because macOS otherwise hands a DAC such as the Gryphon only the 16 bits set in Audio MIDI Setup.

### What to try (0.7)
**AudioLab VST3 test 0.7**: https://github.com/Audio-lab-DAW/Audio-Lab-Pro-Alpha/releases/tag/native-lab-7. It is a pre-release; open it once with Open Anyway as before.
1. Set the Gryphon to 32-bit: Audio MIDI Setup > iFi (by AMR) HD USB Audio > Format, 32-bit Integer at 44.1 kHz; or choose the Gryphon in the app and use Device > Use the deepest format.
2. Play Phase Plant ten seconds with its window open, turn a few knobs, then stop. Expect a `[warning]` and the red OVER mark if its patch is still far over full scale.
3. The same with Pigments.
4. Paste the report.

## Stage N1: what was built (27 November 2026)

- **`alengine`** (`native/engine/`, about 500 lines of C++ with the bridge): a native program that owns the audio output. The app starts it as a helper and talks to it in one JSON object per line.
  - `devices`, `formats`: every device with its rates, buffer range, volume, and the formats it offers on the wire.
  - `open` with any of `uid`, `rate`, `buffer`, `exclusive`, `bits`, `integer`: opens a device, or moves to another one while sound plays.
  - `volume`, `mute`, `status`, `close`, `quit`.
  - Things that change outside arrive by themselves: `volume`, `rate`, `buffer`, `exclusive`, `devices`, `default-output`.
  - Sound comes in through a local socket as 32-bit float stereo and is handed to the device untouched (`ring.h`). Two clocks drift, so the ring corrects itself when it runs empty or too full, and counts each time.
  - When the device runs an integer format that the system does not mix, the engine writes the bytes itself (16, 24 and 32 bit, `sample_convert.h`).
- **`native/bridge/engine-bridge.js`**: the app's side, plain Node with nothing from Electron in it, so the desktop app's main process can use it as it is.
- **Test app 0.2**: rate, exclusive use, device volume both ways, device list that follows plugging.

## Stage N1: what was proven, and where

On GitHub's Apple Silicon machine (virtual M1, macOS 15), with the virtual loop-back device BlackHole standing in for the DAC. Run 45939789700, commit d63f144.

| Check | Result |
|---|---|
| Hand-over, fed by a test program | 287,998 of 287,998 samples came out of the device identical to what was sent (3 seconds of the web engine's own renders), no gap, nothing dropped |
| Hand-over, fed by Node through the bridge module in 128-frame pieces | the same: 287,998 of 287,998 identical, no gap. In an earlier run this check showed one gap of 1,456 samples together with one overload reported by the machine; the engine had received and passed on every frame |
| Open a device | 48 to 73 ms |
| Switch device while sound plays | 64 to 124 ms, sound running on the new device within 0.3 s |
| Sample rate | switched 48 to 96 kHz in 124 ms; the engine noticed the change by itself |
| Buffer | 256, 64 and 32 frames accepted |
| Volume | set to 0.5, read back 0.5; set by another program to 0.8, the engine was told at once |
| Exclusive use | taken; a second program could not start the device (system error 35) and got no audio |
| Checks without a sound card | 24-bit values survive unchanged, 16-bit dither is the same twice, full scale clamps, the ring keeps order and counts running empty and dropping; all pass on macOS and Linux |

On the user's Mac (stage 0, see `docs/native-mac-picks.md`): the same Core Audio layer drove Serum 2 through the iFi Gryphon at 32 frames for 170 seconds without a failed block.

## Stage N1: what is not proven

- 0.2's new controls were clicked by the user on the M4 (see the report above); the fix in 0.3 was confirmed in the user's next report.
- **The integer path** (the engine writing the DAC's own bytes) has only its arithmetic tested. No device on the build machine offers a format the system does not mix, so it never ran with sound. Whether the Gryphon's 60 formats include such ones, the engine's `formats` answer will show; the test app does not use that path yet.
- **Bit-perfect to a real DAC** cannot be shown without one. What was shown is that the engine's output equals its input sample for sample on a float loop-back device.
- **Drift over a long time.** The test lasted 3 seconds. Over minutes the two clocks drift; the ring then drops or waits once and counts it. A smooth correction (a resampler that moves by parts per million) is not built; it belongs to N2, where the web engine's clock meets the device's.
- Hot-plug was seen working on the user's Mac in the test app. The engine helper's own handling of it has not run on hardware.
- **Not inside the app.** `index.html` and `desktop/` were not touched. No setting in AudioLab uses the engine yet.

## Assumptions made (change any of them)

- The engine talks JSON lines over its standard input and output, and takes sound over a local socket. Shared memory would be a little faster; the socket needs no native add-on in the desktop app and passed the sample-exact test. It can be swapped later without changing the commands.
- The first hand-over is "exact, with rare corrections" rather than "always smooth": for listening through a DAC, untouched samples matter more than hiding one correction every few minutes.
- Exclusive use is released when the engine moves to another device or closes.
- This work was started in the session where the user said "yes continue" after the tests on their Mac, and is logged as `task NB-N1` so that task NB continues from N2 and does not repeat it.

## Stage N2a: the path from the desktop shell to the engine, proven outside the app (27 November 2026)

The risky part of N2 is not the settings page, it is the road the sound takes: out of the page's audio thread, through the desktop shell, into the engine, in time. That road was built as a small test program (`tools/native-lab/electron-tap/`) that uses the real shell (Electron 45.4.1, Chromium 156, the versions in `desktop/`) and does not touch the app.

How it works: an AudioWorklet in the page hands every 128-frame block to a message port. That port is moved into the worklet, and its other end into the shell's main process, so the blocks go **from the audio thread straight to the main process** and never wait for the page's own thread (which is busy drawing). The main process feeds the engine through `native/bridge/engine-bridge.js`.

Result on the build machine (run 45942655178), 20 seconds of a known signal, recorded at the loop-back device:

| The page's audio clock | Blocks that arrived | Page speed against real time | Ring ran empty | At the device |
|---|---|---|---|---|
| No output device at all (`sinkId: none`) | 7,500 of 7,500 | **0.59** | 79 times | 1,920,000 of 1,920,000 samples identical, in 80 pieces with silence between |
| Silence played into a real device, which gives the clock | 7,500 of 7,500 | **0.998** | 2 times (one is the end) | 1,917,384 of 1,920,000 identical; 5 gaps, with 4 overloads reported by the machine |

What this settles for N2:
- **The road works and keeps every bit.** Nothing was lost or changed between the page and the engine in either run. Moving the port into the worklet worked (the test has a fallback through the page thread; it was not needed).
- **A page with no output device cannot be the clock.** Chromium then runs the page's audio from a timer, and on the build machine that timer ran at 0.59 of real time. Whether it does better on the M4 is not known, and nothing should depend on it.
- **So in N2 the page keeps a real device as its clock** and plays silence into it, while the engine plays the sound on the chosen DAC. If both are the same device and the engine takes exclusive use, the page would stall; the page's clock device must then be another one (the Mac's own speakers are always there). This is a design decision made here; it is written down so it can be changed.
- **Two device clocks drift.** With the page on one virtual device and the engine on another, the ring's fill rose from about 4,900 to 10,000 frames in 18 seconds. Virtual devices on a shared machine say little about real ones, but the direction is the point: N2 needs the smooth correction (a resampler that follows the fill level), or the rare-correction mode with a roomy ring. Both ends are measured by the ring's own counters, which the engine already reports.
- **Sending blocks as transferred buffers does not work into the main process** (they arrive empty); sending them as copies does. A copy of 1 kB 375 times a second is nothing.

Not shown: any of this inside AudioLab, with its real master output, on a real DAC, or for longer than 20 seconds.

## Stage N2b: the clock follower and the bridge's pieces (27 November 2026)

**The clock follower.** N2a showed the page's clock and the DAC's clock drift apart. The engine's ring now has two ways of reading:

| Mode | What reaches the DAC | When |
|---|---|---|
| `exact` (default) | every sample as sent, bit for bit; when the clocks have drifted too far, one counted correction (a drop or a short wait) | the page and the engine share one device (one clock), and for listening to files later |
| `follow` | the sound read between the samples at a speed steered a few parts per million (a 48-tap windowed sinc); no gaps, no drops, not bit-perfect | the page's clock device is another one (with exclusive use on the DAC it must be) |

Measured in the engine's own tests (they run on Linux too): bit for bit at speed 1; error against the ideal -111.7 dB at 997 Hz and -116.8 dB at 15 kHz; over 5 simulated minutes against a sender 250 or 1,000 ppm off, never empty, never dropped, the fill within 20 ms of its 50 ms target, the speed settled on 254 ppm for a 250 ppm sender. The speed moves by up to about 50 ppm with the beat of the two block sizes: under a tenth of a cent, too slow and too small to hear.

**The shell's side** (`desktop/native-engine.js`): starts the engine only when the page asks, forwards its events, takes the sound from the page's audio thread and feeds the engine. If the engine crashes it is started again with the same device and settings (up to 3 times a minute), then the page is told to go back to the web engine. **The page's side** (`native/bridge/page-tap.js`): one function N2c copies into the app unchanged. **The preload** gives the page `audiolabDesktop.nativeEngine`.

Nothing of this is active in the app: the page never calls it yet, and the desktop build does not carry `alengine` yet.

**Proof on the Mac, waiting.** Workflow `native-engine.yml`, four cases with the real shell pieces on the loop-back device: A one clock, exact, bit for bit; B two clocks, follow, a clean sine; C two clocks, exact, as the contrast; D the engine killed while it plays and started again. On 27 November from about 12:36 UTC no macOS build machine was given to any run in the repository (queued 15 minutes then cancelled, or cancelled at once), so these have not run yet.

## Stage N3a: the engine core's first part, and the first family of devices (27 November 2026)

N2c (the hook in the app) still waits for the design chain, so this run started stage 3, which needs no `index.html` work: the native engine making the sound itself.

**What was built** (`native/engine/core/`, `native/engine/alrender.cpp`):
- **The device layer.** A device takes a stereo block of 128 frames and gives one back. Its settings are read with JavaScript's own rules (`p.x||default`, `p.x??default`, `p.x!==false`), from exactly the object the page posts to the web device, so the native side is given what the web side is given (`params.h`, `json_value.h`).
- **The worklet bundle's two hidden rules, repeated around every device** (`device.h`): after more than 3 seconds of exact silence a device stops and outputs zeros until sound returns; every 16 blocks, state values smaller than 1e-30 are set to exactly zero. Both change the output's bits, so a port without them cannot match. The check below proves it: with the silence rule removed 35 cases no longer match, with the tiny-value rule removed 36.
- **JavaScript's number rules** where C++ differs (`jsmath.h`): `Math.max` with NaN and signed zero, `Math.round`, the `>>` operator, the worklets' seeded `Math.random`, float stores into `Float32Array`. Built with `-ffp-contract=off`.
- **Five devices ported statement by statement** (`dev_dynamics.h`, `dev_crush.h`): Limiter (`al-limit`, true-peak look-ahead, three styles), Gate (`al-gate`, gate and expander, look-ahead, listen), Transient shaper (`al-trans`), De-esser (`al-deess`, split, wide, listen), Bitcrusher (`al-crush`). Their meter values are kept in the engine, so the interface can read them later (the engine keeps all state).
- **Chains and offline render** (`graph.h`, `alrender`): devices in series in 128-frame render quanta, the way a track's effects run in the web engine.

**How it was proven:**
- `tools/native-lab/make_ref_core.py` opens the real app (v0.229) in headless Chromium and, for each device, makes it the way the app does (`mkFx`), applies **every preset the app has for it** (98 presets), the settings a new device starts with, and 14 settings no preset uses (every style, mode and the listen switches), and renders a 6.5-second test signal with the app's own worklets: drum hits above full scale, a voice with sibilants and a slow level ride from -50 dB, a tail that fades into values below 1e-30, 3.3 s of exact silence, then hits again. Two chains (gate, transient shaper, crusher, limiter; de-esser, gate, limiter) are rendered too. 119 cases.
- `alrender` renders the same cases natively; `tools/native-lab/compare_core.py` compares every 32-bit sample.

| Where | Result |
|---|---|
| This build machine (Linux, x86-64, Chromium 158) | **119 of 119 bit for bit** |
| GitHub's Linux machine, run 46008664578 (Chromium 159) | **119 of 119 bit for bit**; its web renders are identical to the ones recorded here (119 of 119), so the reference does not depend on the Chromium version |
| The same with fused multiply-add allowed (the control) | 119 of 119 on x86-64 (that machine has no fused instruction by default); the Apple Silicon run will show whether the rule matters there |
| GitHub's Apple Silicon machine | waiting: no macOS machine was given to the run in this session (workflow `native-core.yml`) |

**Cost** on this build machine (a shared 2.1 GHz Xeon core): 2.7 to 7 microseconds per 128-frame block per device (a block lasts 2,667 microseconds at 48 kHz), so each device takes about 0.1 to 0.4 % of one core; the four-device drum chain 17 microseconds. The M4 will be faster; the web engine's cost for the same devices was not measured in this run.

**Not proven yet:** the Mac (Apple's maths library for `exp`, `pow`, `log10`, `sin`, `cos` against Chromium's; Test A in NM1 found them equal for the Bitcrusher); other sample rates than 48 kHz; settings changed while sound plays (the web engine applies them at the next block, the core does the same, but no test moves a dial during a render yet); anything you can hear, because the core is not connected to the output or the app.

**Assumptions:** the core takes the settings the page posts to the worklet (after the device's `sp` mapping), not the app's own device settings; the mapping moves into the engine when the interface starts driving it (N2c and later). A device whose input has no channels at all (the web engine's disconnected input) is treated like silence; the web worklet then leaves its output untouched, which only differs before the 3-second rule takes over, and no track in the app runs a device with no input connected.

## Stage N3b: the mixer, bit for bit (27 November 2026)

What the app's export does with a track after its devices: a volume (Chromium's GainNode), a pan (StereoPannerNode), all tracks added into the master, the master's gain. Ported in `native/dsp/al_mix.h`, put together in `native/engine/mix/` (renderer `almix`), and compared with the app itself: `tools/native-lab/make_mix_ref.py` builds each scene in the real app page exactly as `renderMix` does, `run_mix.py` compares every 32-bit sample.

**10 of 10 scenes identical** on Linux: one track; two; five at pans from hard left to hard right; mono tracks; mono and stereo mixed at 128 frames; a track at volume 0; the Bitcrusher in a track alone, dry, and with another track at 512 frames (the export's size); two dithering Bitcrushers on two tracks at 128.

What it took, found by comparing (each of these changes the last bit, so a port without them is not the same sound):
- The panner has two paths. In the first block (where the value was set) it works in double; after that its gains are stored as float and the products and sums are float.
- On the fixed path the sum `pan + 1` is done in float before it becomes an angle: at pan -0.2 that is 0.800000012 instead of 0.799999997.
- A volume of 0 writes true silence (not "minus zero").
- Chromium always renders whole blocks and cuts the end afterwards; a device that draws random numbers draws them for the frames past the end too, which changes what the next device gets.

**Found on the way: the web engine's own export is not always the same bits.** Rendering the same scene twice in the app gave different results for the five-track scene (10,465 samples differed) and for the two dithering Bitcrushers (17,912). Chromium keeps the connections into a bus in an order that changes between renders; the order decides how float sums round and in which order devices draw random numbers. Every other scene came out the same twice. The native mixer takes the order as a setting, and for each web render there is an order that reproduces it bit for bit (`run_mix.py` finds it). So "the same as the export" is exact for one or two tracks per bus; with three or more tracks, or random-drawing devices on several tracks, the web engine itself differs from render to render at about -140 dB, and the native engine matches one of its renders exactly. The native engine always uses project order, so its own renders are always the same.

Not yet: sends, groups, returns, the master's devices and limiter, volume and pan that move (automation, the 10 ms smoothing in live play), other sample rates. The Mac check is in `native-engine.yml` and waits for a build machine like the others.

## Stage N3c: the modulation and time family, the browser's maths, any buffer size (27 November 2026)

(Two NB runs worked at the same time this afternoon. This part is called N3c; the mixer's next part, sends, groups and returns, which N3b's run named N3c, is **N3d** below.)

**Five more devices ported** (`native/engine/core/dev_modulation.h`): Chorus (`al-chorus`: chorus, flanger, ensemble, dimension, triangle or sine), Stereo imager (`al-imager`: four bands in Linkwitz-Riley filters, width per band, mono bass, solo), Frequency shifter (`al-fshift`: shift up or down, ring, both, LFO, feedback), Vocoder (`al-voc`: 4 to 32 bands, chords, saw, pulse, square or sine carrier, noise, sibilants, formant), Tape stop (`al-tstop`: tape stop, half time, double, reverse, stutter, in time with the transport). **Devices native: 10 of 42; instruments: 0 of 32** (see "Port debt" below).

**What it took to give the browser's bits.** The first comparison gave 231 of 240. The rest were all one cause, found by measuring the browser itself (`tools/native-lab/math_probe.py`, `almathprobe`):
- The browser's `Math.sin`, `Math.cos`, `Math.exp` and `Math.log10` are not the system's. V8 15.8 (Chromium 158) takes them from **LLVM's libc**, correctly rounded. Over 400,000 arguments of the kinds the devices use, glibc's `sin` and `cos` differ from the browser's on 0.15 %, `exp` on 0.07 %, `log10` on **21 %**; Node's older V8 on about 3 %. The engine now carries the same LLVM functions (`native/third_party/llvm-libc/`, header only, 143 files, Apache 2.0 with LLVM exception): **0 differences** on all 400,000.
- `Math.pow` is the exception: V8 handles `x**2` and `x**0.5` itself and otherwise calls the **system's own** `pow`. So the engine does the same (`js::pow`), which on the Mac means Apple's, as in the desktop app there.
- The differences showed up in a way worth knowing: the frequency shifter's feedback dying away in silence gave samples that were 0 in both, with the opposite sign. A first guess (the browser flushes tiny numbers to zero) was wrong: with flushing every device broke, so Chromium's worklets keep them, and the engine must too.

**Any buffer size, the same bits.** The web engine's worklet bundle keeps two rules per render quantum (128 frames): the 3-second silence rule and the tiny-value guard every 16 quanta. Run at the audio device's own buffer (32 or 64 frames), a device would apply them at the wrong frames. `WorkletShell` now keeps them on the web engine's grid in sample time, whatever the call size: silence decided per quantum (if sound arrives inside a quantum that started silent, the silent frames are run through the device first, so its state is exactly the web engine's), the guard after every 16th quantum, `currentTime` of the quantum for the tape stop. No frames are held back, so this adds no latency. This is the review's (RN5) decision D4 and RN1's point 5, settled by measurement:

| Frames per call | Cases bit for bit |
|---|---|
| 128 (the web engine's) | 240 of 240 |
| 1, 7, 32, 64, 100, 512, 4096 | 239 of 240 each (see the export's quantum below for one more case) |

The one exception is `chain-robot` (vocoder, tape stop, Bitcrusher): two devices that draw random numbers in one chain. In the web engine all worklets of a song share **one** random stream (`Math.random` in the worklet scope), handed out in Chromium's render order, quantum by quantum. At other call sizes the two devices take their numbers in a different order. A single device draws the same numbers at any call size. This is the review's blocker A2; its fix (one stream per device, decision D2) needs your yes and a change in the web engine first (below).

**The export's quantum.** The app's export renders in 512-frame quanta (`renderSizeHint`), so the bundle's rules fall on a 512 grid there and the export sounds slightly different from playback in the same places. The grid is now a setting of the render (`RenderContext::quantum`, `"quantum"` in a case file), and `make_ref_core.py` can make references at 512. Measured:
- **156 of the 240 web renders change** between quantum 128 and 512: the quantum is part of the sound, as the review said (A4).
- At quantum 512 called in 512s: **240 of 240 bit for bit.**
- At quantum 512 called in pieces of 128 or 32: 209 of 240. Every difference but the random-stream chain sits in the 256 frames between the start of the quantum and the return of sound after more than 3 s of silence (my test signal; at the 128 grid its sound returns exactly on a quantum boundary, so this showed only at 512). There the web engine computes the silent frames and outputs leftovers of at most 1.5e-12 (236 dB under full scale); a live engine has already sent zeros for them, because it cannot know sound is coming without waiting. From the next frame on the state is the web engine's again.
- So: **an export runs in whole quanta and is exact; live play at any buffer is exact except for those leftovers** (and two random-drawing devices in one song, D2).

**Floating-point state (review A6, A7).** `-ffp-contract=off -fno-fast-math` now hold for the whole native tree, not target by target. Every chain sets the web engine's float state when it starts (round to nearest, tiny numbers kept: FTZ and DAZ off on Intel, FZ off on ARM) and puts the caller's back, so a plug-in that leaves flush-to-zero on cannot change AudioLab's devices.

**Checked by:** `tools/native-lab/make_ref_core.py` (the app in headless Chromium: every preset of the ten devices, extra settings for every mode, four chains; 240 cases), `alrender`, `compare_core.py`; `tools/native-lab/wl_node.js` (runs the app's worklet bundle in Node, to trace a difference statement by statement); workflow `native-core.yml` now also runs the maths probe, call sizes 32 and 64, and the system-maths control. **GitHub's Linux machine, run 46014683118 (Chromium 159): 240 of 240 bit for bit; maths probe 0 differences for all five functions; 239 of 240 at 32 and at 64 frames; 231 with the system's maths; its web renders identical to the ones recorded here.** On the Mac: queued, no machine yet.

## The review (RN5), item by item: which stage takes it, and where it stands (27 November 2026, task NB-R2)

The review has 34 issues (A1 to A15, C1 to C14, P1 to P5) and nine decisions for you (D1 to D9, in `docs/review-native.md` section 5). Blockers first: nothing is built further on a blocker until it is fixed.

| Item | What | Stage that takes it | State |
|---|---|---|---|
| **A1 (blocker)** | no sample-rate contract between the page and the engine | NB-R2 | **fixed** (engine refuses a page rate that is not the device's; rate change pauses, tells, resumes); the page side (context made at the device rate, rebuilt on the event) is two helpers in `page-tap.js` that N2c copies in |
| **A2 (blocker for N3)** | one random generator shared by all worklets | NB-R6 after **D2** | **waiting for D2.** Fixing it changes the web engine's sound once (one stream per device, an `index.html` change, versioned). The task's rule "the sound must not change" and the review's own D2 make this your decision. Until then: single devices and chains with at most one random-drawing device are bit for bit; two in one song match only at 128 frames per call |
| **P1 (blocker)** | nothing native runs on a push; N2b never compiled on macOS | NB-R1, NB-R2 | **fixed for Linux**: `native-ci.yml` on every push, now including the whole engine on the null device. **macOS still not compiled by a machine**: see D9 below |
| A3 | the reference is a chunked render | D3 (yours), then the reference script | open; the engine side is ready (any quantum) |
| A4 | the 128 quantum is part of the sound | N3c | done |
| A5 | what bit identity can promise per family | NB-R11 | open (research) |
| A6, A7 | fused multiply-add, float control state | N3c | done |
| A8 | sound path through Electron's main process | NB-R3 | **fixed** (task NB-R3): utilityProcess feeder, bounded queue with drops counted, back-pressure honoured, watchdog for the feeder and the engine; proven on Linux with Electron 45.4.1 and the null device |
| A9 | bit-perfect versus exclusive use | D1 (yours) | open |
| A10, A11 | state ownership and protocol; project file version | NB-R4, NB-R7, NB-R9 | **protocol part fixed** (NB-R4a: protocol 1 checked at start, request numbers, parse errors answered); ownership and the edit protocol (NB-R7) and the file version (NB-R9) open |
| A12, A13, A14 | plug-in module lifetime, host gaps, scanner hang | NB-R8 (N4) | open |
| A15 | delay compensation | N4 | open |
| **C1** | source switching: a race and a sleep | NB-R2 | **fixed**: the socket thread stops first, the device thread is waited out of render; the new test finds 17 ThreadSanitizer races in the old order and none in the new |
| C2 | sinc table built on the audio thread | NB-R2 | **fixed** (built at start) |
| C3, C4 | follower response and steering | NB-R5 | **fixed** (NB-R5): 128-tap kernel cut at the top frequency, flat to 20 kHz at 44.1 kHz (error about -120 dB), bypass at speed 1; steering 2.5 times faster with a 30 s acquisition phase, the learned clock kept through a gap; tested at the production target with a bursty sender |
| C5 | data races outside the ring | NB-R2 | **fixed** for the device rate, the device id and the steering reset; TSan clean on Linux |
| C6, C7 | output safety; the integer path | NB-R4 | **fixed** (NB-R4a): protect (NaN and infinity to silence, a clip at full scale, both counted, legal samples untouched); device volume ramped, above the loudest level only with a confirmation; format listener and restart; dither off by default; the integer path ran with sound for the first time (null device, 24-bit bit for bit) |
| C8 | latency figure understates | NB-R4 | **fixed** (NB-R4a): `deviceLatencyFrames` and `ringLatencyFrames` with a note; the page's own buffering is named as not included |
| C9 | possible stalls | NB-R4 | **fixed** (NB-R1, NB-R3, NB-R4b): a hung engine is killed at start and after 3 s without an answer; a frozen sender no longer holds a source switch; everything the engine says goes through one writer thread, and the command reader no longer flushes the output on every line, so a shell that stops reading stalls neither the sound nor the commands |
| C10, C11 | bad input; bridge details | NB-R4 | **fixed** (NB-R4a): checked numbers, `\u` escapes, the WAV reader's bounds; request numbers, SIGKILL after an ignored stop |
| C12, C13 | page tap allocates; preload trusts any message | N2c | open |
| C14 | test app's audio thread | test app, later | for the record |
| P2 | proofs are short | NB-R10 | open |
| P3 | no sanitizers | NB-R1 | **done** on Linux (ASan, UBSan, TSan) |
| P4 | references from headless Chromium, not the app's Electron | D3 | open |
| P5 / **D9** | no macOS build machine | yours | **open, and now clearer**: on 27 November `macos-15` jobs waited 15 minutes and were cancelled (runs 46009024051, 46016748702), a `macos-14` job was cancelled at once without a machine (run 46019198450), `macos-latest` waited too (run 46019206859, still queued after 15 minutes). That pattern looks like the account's macOS minutes or spending limit rather than a busy queue: worth a look in the repository's Billing and plans > Actions. A self-hosted runner on the Mac mini costs nothing and ends it |

## Stage N3d: the mixer's buses (27 November 2026)

What the app's export does between a track's devices and the speakers, now in the native engine (`native/engine/mix/bus_graph.h`, renderer `albus`), with the core's devices (N3a, N3c) on every track, group, return and on the master:
- **groups**, also groups inside groups: each member's output goes into the group's input, the group has its own devices, volume and pan;
- **returns fed by sends**: a send is a gain from the track's output (after its pan, as the export does) into the return's input;
- **delay compensation**: a track whose path has less latency than the slowest one is delayed by the difference, as `pdcMap` does (a limiter's look-ahead, a gate's, the vocoder's);
- **the master**: its gain, then its devices;
- **muted, soloed, muted groups**: tracks that are not heard are not built, exactly as in the export.

**Compared with the app itself** (`tools/native-lab/make_bus_ref.py` builds each scene in the real app page the way `renderMix` routes it, with the app's own devices; `run_bus.py` compares every 32-bit sample): **14 of 14 scenes bit for bit**, also under AddressSanitizer + UndefinedBehaviorSanitizer:

| Scene | What |
|---|---|
| group2, groupfx | two tracks in a group; a group with a chorus and a limiter over a track with a Bitcrusher and a mono track |
| nested | a group inside a group, an imager on the inner one, at 128 frames |
| send, send2 | one and two tracks sending to a return with a chorus or a frequency shifter, at 512 and 128 |
| master | two devices on the master (imager, limiter) and its gain |
| pdc, pdcgrp | delay compensation for a limiter on a track, and for a limiter inside a group (144 samples) |
| mute, solo, mutedgroup | a muted track; a soloed track in a group with a return; a muted group |
| song, song128 | seven nodes: two groups, a return with sends from two groups, a transient shaper, gate, chorus, imager and the master limiter; at 512 and 128 |
| wide | every ported device somewhere on the buses (de-esser, tape stop, gate, transient shaper, limiter, frequency shifter, chorus, vocoder, imager, limiter on the master), two levels of groups, two returns, delay compensation |

What it took (each measured against the app):
- An input with one connection passes it on untouched; with two or more it starts from zero and adds them one after another.
- Chromium's DelayNode, used for delay compensation, gives an **exact** copy at a whole number of samples (measured at 1, 7, 96, 240 and 2,048 samples, at 128 and 512 frames), although the delay time it is given (d/48000 s) is not exactly a whole number of samples in its own float. So the native delay is a plain copy.
- **The web engine is not always the same as itself**: with three or more connections into one bus, Chromium sums them in an order of its own that changes between renders (N3b found it for the master). Here `send2`, `song`, `song128` and `wide` came out differently in two web renders of the same scene (up to 26,328 samples, about -140 dB). For each of them one summing order reproduces the web render exactly (`run_bus.py` finds it). The native engine always sums in the order the export connects, so its own renders never change.

**Cost** (Linux Release, this build machine): the ten-device `wide` scene renders 19 times faster than real time on one core, the seven-node `song` 38 times.

**The Mac:** the Mac job now installs Chromium on the Mac and makes the Mac's own web references (review D3: on the Mac the reference is the Mac's browser), then compares. First result (run 46056395016, macOS 26.7, Apple Silicon):
- **the 240 device cases: 240 of 240 bit for bit against Chromium on the Mac.** The ported devices give the Mac's web engine's exact bits on Apple Silicon.
- **the bus scenes: off by about -138 dB from the second render quantum on** (the first matched). Cause: Chromium for arm64 is compiled with floating-point contraction, so the panner's `a + b * g` is one fused multiply-add there. On Intel it is not. The devices are JavaScript in the web engine, so they are not affected; only Chromium's own C++ nodes are. Fixed: the mixer now fuses where the web engine it matches does (on for arm64, `AL_WEB_PAN_FUSED`).
- **CI gate bug found:** the "ALL IDENTICAL" check also matched "NOT ALL IDENTICAL", in N3b's mixer step too, so that run's Mac job was green by mistake. Now exact lines; Linux's results were and are truly identical (checked here).
- Rerun dispatched (46058415128); the Mac job now also makes the Mac's own references for N3b's mixer scenes and gates on devices, mixer and buses.

**Not yet in the native mixer:** clips as sources (the export's clip chain: clip gain, fades, clip envelopes, its own pan), volume, pan and send levels that move (automation; the 10 ms smoothing in live play), the Ducker's sidechain keys (the Ducker is not ported), the export's optional output limiter (a browser compressor), other sample rates. And the devices not yet ported: 32 of 42 and the 32 instruments.

## Stage N1c: the deepest integer format on the wire (27 November 2026)

Your reports 6 and 7 showed the iFi Gryphon at **16-bit integer on the wire** (as set in Audio MIDI Setup), so macOS cut the app's float mix to 16 bits before the DAC. The engine now fixes that when asked:
- **`open` with `"bits":"deepest"`** sets the deepest integer format the device offers at the rate it runs. Without `integer` the system still mixes (other apps keep sounding); with `"integer":true` it is the format the system does not mix, and the engine writes the DAC's own bytes (the bit-perfect path, R4a).
- **Kept after a rate change.** When the rate changes from outside (you in Audio MIDI Setup, another program, the DAC itself), the engine sets the deepest format again at the new rate, from its format worker (never on the system's listener thread), and says so (event `deepest`).
- **The status says how deep the wire could be:** `onTheWire` (what the DAC gets now), `deepestIntegerBits` (what it offers at this rate), `keepsDeepest`. The settings page (N2c) will warn when the wire is shallower than the DAC can take and offer the fix.
- On the Mac, only integer formats are chosen (the older call could take a 32-bit float format when 32 bits were asked), and formats given as a rate range count.

**Proven** on the null device (which now offers 16 and 24 bits mixed and not mixed, like the Gryphon): `tools/native-lab/engine_deepest_test.py`, 7 checks, in the normal build, with AddressSanitizer + UndefinedBehaviorSanitizer and with ThreadSanitizer; the 52 checks of the engine's null-device test still pass. CI now fails when one of those checks fails (before, `tee` hid their exit code). GitHub run 46065297072: green on Linux, ThreadSanitizer and the Mac (where the Core Audio side compiles). **Only your Mac proves the Gryphon:** which integer depths it offers at each rate (the [format] line of test app 0.7 lists them), and that macOS keeps the format we set. Test app 0.7 (task NL7) already has *Device > Use the deepest format*; the app gets it with N2c.

## Stage N3e: the Pro EQ, the first device made of the browser's own nodes (27 November 2026)

Why the EQ now: the built-in song Fractals uses five kinds of device: the Pro EQ (35 times, on 33 tracks), the compressor (4), the sidechain pump (4), the tempo delay (5) and the plate reverb (1), plus a clipper on the master. None of them is a worklet: the web engine builds them from Chromium's own nodes. So "Fractals plays wholly native" goes through these, and the EQ is the most used.

**Built**
- `native/engine/core/biquad.h`: Chromium's BiquadFilterNode, statement by statement from Chromium 158.0.8127.36 (`biquad.cc`, `biquad_filter_handler.cc`; the same on `main` today): frequency, Q and gain stored as floats (AudioParams), `pow10` through `fdlibm::expf` (rounded to float twice), the coefficient formulas for all eight filter types, coefficients worked out at the first quantum and again only when a value changes, the double state fed back through float on Linux and Windows; **on the Mac `vDSP_deq22D` in 1,024-frame slices, as Chromium calls it there**; `getFrequencyResponse` with the complex arithmetic written out as Chromium's C++ library does it.
- `native/third_party/fdlibm/`: Chromium's own copy of fdlibm (its `sin`, `cos`, `exp`; SunPro licence). Chromium's biquad and panner use it, not the system's library.
- `native/engine/core/dev_eq.h`: the Pro EQ (`mkEQ2`) node for node: a band's stages (1, or one per 12 dB/oct of slope with Q 0.707 dB on all but the last), tilt as two half-gain shelves, a soloed band alone as a band-pass, bells and shelves at 0 dB left out until first used (as the app does, so dragging through 0 dB never rebuilds), mid/side through the splitter, the 0.5 and -1 gains and the merger, the auto gain from the response at 48 points, the out gain.
- The core now has two kinds of device: worklets (the bundle's silence and tiny-value rules, denormals kept) and browser-node devices (no worklet rules; **denormals flushed, as Chromium's audio thread runs its own nodes**). A chain keeps a mono input mono through browser-node devices, as the web engine's nodes do.

**Proven** (Linux, this machine; headless Chromium 158, app v0.271):
- **289 of 289 device cases bit for bit** at 128 frames: the earlier 240 and 49 new: 47 EQ cases (every filter type including notch, band-pass and all-pass; slopes 12, 24, 36 and 48 dB/oct with high resonance; bells and shelves to ±24 dB; mid/side and side only; solo; tilt; gain scale; auto gain; frequencies at 1 Hz, 5 Hz and above Nyquist; switched-off bands; and **all 29 distinct EQ settings in Fractals**), and two chains that mix the EQ with worklet devices. At 7, 64 and 512 frames per call 288 of 289 (the known chain with two random-drawing devices, review A2).
- **16 of 16 bus scenes** identical: the new `eqbus` and `eqbus128` put the EQ on a stereo track in a group with a mid/side EQ, on a mono source (kept mono, then panned as mono), mid/side on a mono source (the splitter's right channel is silence), tilt with auto gain on a return, and an EQ before the limiter on the master. N3b's 10 mixer scenes still identical.
- Two things measured on the way: without flushing denormals, the EQ matched everywhere except where the test signal's tail fell under 1.2e-38 (so Chromium's own nodes flush, its worklets do not); and a GainNode at exactly 1 copies (tiny values pass it unchanged).
- Cost: an EQ with four active bells 7.9 µs per 128 frames stereo (338 times real time on one core here); 48 dB/oct high- and low-pass 14.6 µs; Fractals' EQs (mostly flat bands, an out gain) 0.3 to 3.8 µs.

**The Mac and the panner (the N3d rerun, read again):** Chromium is built with `-ffp-contract=off` on every platform (`build/config/compiler/BUILD.gn`), so its C++ never fuses. What rounds once on the Mac is Accelerate: the panner's fixed-value path calls `Vsma`, which on the Mac is `vDSP_vsma` (`vector_math_mac.h`). So the Mac build now calls `vDSP_vsma` itself, the fused form is Mac-only (Linux and Windows on ARM would not fuse), and the first quantum's double path stays unfused (a switch `AL_WEB_PAN_SA_FUSED` is there if the Mac's references ever say otherwise). The pan gains now come from fdlibm, as in Chromium. The Mac job counts every device case (it was fixed at 240).

**On the Mac** (native-ci, macos-latest, macOS 26.7.2, against the Mac's own Chromium): the first run (46060870529) gave the buses **16 of 16** and N3b's mixer **10 of 10** with the Mac's references (so `vDSP_vsma` for the panner and `vDSP_deq22D` for the EQ are right) and the devices 288 of 289: `eq-x-ms` gave +0 where the Mac's Chromium gave -0 (36,654 zeros, nothing else). Cause, from Chromium's source: an input with several connections copies the first one into its (silent) summing bus and adds the rest (`AudioChannel::SumFrom`), so -0 + -0 stays -0; the port started from 0. Fixed in the EQ's mid/side sums and in the buses' inputs. **Second run (46062616472): 289 of 289 device cases, 16 of 16 bus scenes and 10 of 10 mixer scenes bit for bit on Apple Silicon**, the strict gates on.

**Not yet:** (dynamic bands done in alengine 0.47) parameter automation of the EQ; a BiquadFilterNode's tail after its input goes silent (Chromium stops processing it after its tail time: matters when a clip ends, which comes with clips as sources). Next: the compressor (Chromium's DynamicsCompressor), the sidechain pump, the tempo delay, the plate reverb (a convolver: measured, not promised), the clipper; then clips as sources and the instruments.

## Review fix NB-R7: who owns the project, and how an edit travels (27 November 2026)

The review (A10) said the engine cannot grow further without a defined owner of the project and an edit protocol; your picks say the engine keeps all state and the interface is a view on it. The design is in **`docs/native-state-protocol.md`**; in short:

- **The document is the app's project object `S`**, as JSON, exactly what the app already snapshots for undo and saves. The view, the transport and the audio of recordings are not in it.
- **Until the end of stage 3 the page owns it, from N4 the engine.** The protocol is the same; only the side that presses undo moves. So a native view later needs no second move of the state.
- **Edits are differences, not 327 rewritten call sites.** At every `changed()` the page compares `S` with the copy it last sent and sends the difference: `set`, `del`, `ins`, `rm` operations that carry the old value. Each edit is its own undo, and the engine checks the old values, so drift is found at the first edit that touches it.
- **Order:** every change has a number (`seq`); an edit names the one it was made on and is refused as stale if the engine changed meanwhile; one edit in flight, the rest queued per undo step. When the engine changes the project first (its undo, later a plug-in window or a control surface), the page rolls back, takes the engine's change and puts its own on top; at the same place the engine wins. A lost line, a wrong old value or an engine restart: the whole project is sent again.
- **Undo** by step (one `pushUndo` = one step, a whole knob drag); the engine keeps operations, not snapshots, 64 MB, oldest whole steps dropped first.
- **A half-native song:** both engines read the same document; where each track sounds is the engine's decision from its port list, never stored, so moving a track between engines can never leave anything behind.
- **Saving:** atomic (write, flush to disk, `F_FULLFSYNC` on the Mac, rename), five older copies, `minReader` (an older AudioLab refuses rather than half-reads), a hash that finds a damaged file; the newest whole copy opens instead.

**Proven** (Linux, here and on GitHub run 46052350883, green on every job): `aldoc selftest` 22 checks (also under AddressSanitizer + UndefinedBehaviorSanitizer) and `tools/native-lab/doc_sync_test.js` on the three built-in songs:

| Phase | What | Result per song |
|---|---|---|
| A | about 850 random edits of 34 kinds (clips, notes, devices, tracks, names in any script with emoji and broken surrogates, odd numbers, keys that look like numbers, `__proto__`) and about 100 undos by the app's own snapshot restore | engine's hash equal to the page's after **every** step, whole JSON equal every 100 |
| B | the engine's undo and redo (about 210 and 15) sent back to the page | every undo gives exactly the state before its step; undoing all reaches the song as loaded |
| C | 200 times the engine's change overtakes the page's edit | refused, rebased, equal every time; the page's change kept 191 to 197 times, the engine's won the rest (same track) |
| D | a lost line, a stale base, a wrong old value, the engine killed and restarted | found, whole project sent, equal again |
| E | saves: seven in a row, a crash before the rename, a file cut in half, one number changed in a file, a file for a newer AudioLab | the right copy opens every time |
| F | the diff alone on 3,000 arrays moved, reversed, shuffled, filtered, changed | always exact; moving one Fractals track is a 0.7 KB edit |

**Measured (Fractals, 514 KB):** an edit is 176 bytes in the middle (90 % under 1.3 KB, the largest 203 KB when whole tracks come and go); the engine applies one in microseconds and hashes the project in 2 ms; the page needs about 10 ms to compare an unchanged project (the app already spends 3 ms on `JSON.stringify(S)` at every undo point). That 10 ms is fine for clicks and too much for a knob dragged at 240 Hz, so the hook commits once per frame and hot paths will pass a hint where they changed.

**Found and fixed by the sanitizer run:** the history limit could cut an undo step in half (now whole steps only, checked); moving one track resent all tracks (now only the moved one).

**The first Mac machine (D9):** the Mac job of native-ci got a `macos-latest` machine at last (run 46052838752: macOS 26.7.2, Apple clang 21, arm64). `alengine` built and its selftest passed on Apple Silicon, the ring too. The devices and the mixer did not build: the vendored LLVM maths lacked its ARM files. Added (13 files, same LLVM commit) and dispatched again: **run 46054867320, the Mac job green on everything**: every native target builds for arm64 (`alengine`, `alrender`, `almix`, `aldoc`, the maths probe), `alengine selftest` passes (follower flat to 20 kHz, every clock offset steered within 2 ppm, 14.8 us per block), the ring under two threads also with ThreadSanitizer, **the mixer's 10 scenes bit for bit against the web engine on Apple Silicon (ALL IDENTICAL)**, `aldoc selftest` and the protocol test (300 steps per song, PASS), the bridge's 55 checks.

**Not proven yet:** the page side inside the real app and its cost in Chromium (N2c); the 240 device cases on Apple Silicon (the Mac job does not make the web references yet: next NB run adds them).

Mac runs: the D9 row of the review table no longer holds as written; `macos-latest` machines come within a minute now (`macos-15` and `macos-14` still got none earlier today).

## Review fix NB-R5: the clock follower (27 November 2026)

When the page's sound and the DAC run on two different clocks, the engine either hands every sample over untouched and corrects now and then ("exact"), or reads between the samples at a speed steered to the page's clock ("follow", no corrections, not bit-perfect). The review (C3, C4) found the follow mode dull at the top and slow to settle. Both fixed; "exact" is unchanged.

| Measured (selftest) | before (48 taps) | now (128 taps) |
|---|---|---|
| 44.1 kHz: 19 kHz | -0.82 dB | 0.000 dB, error -120 dB |
| 44.1 kHz: 20 kHz | **-4.23 dB** | 0.000 dB, error -120 dB |
| 44.1 kHz: 21 kHz | -12.7 dB | -0.018 dB |
| 48 kHz: 21 kHz | -1.44 dB | 0.000 dB |
| speed exactly 1 | bit for bit except -0.0 | bit for bit, -0.0 too |
| sender 1,000 ppm off, after 5 min | 1,018 ppm, fill 19 ms over target | 1,000.7 ppm, fill within 2 ms |
| sender 1,000 ppm slow, 25 ms stall each second, 40 ms target | ran empty 14 times | never empty, never a drop |
| cost at 48 kHz, one 128-frame block | | 16 us (0.6 %) |

- **The kernel** is 128 taps long, cut at the top frequency. At a whole sample it is the sample itself, so the response changes smoothly as the read position slips (the old one jumped once every half second or so at 50 ppm). One table serves every rate.
- **The steering** is about 2.5 times faster (critically damped, 0.05 rad/s) and three times faster again for its first 30 s, then hands over without a jump. Its speed wobbles 5 to 15 parts per million (worst 37), under 0.07 cent: inaudible. When the ring runs empty or drops, it keeps the clock it learned instead of starting over (starting over made a slow sender run empty again and again).
- **The default margin is 40 ms, not 30.** NB-R3 measured gaps of up to 25 ms between blocks at the shell's feeder under load; with 4 ms of jitter and the device's own block, 30 ms ran empty even with a sender 50 ppm off. 40 ms held in every case with 8 ms to spare. The status now gives `worstGapMs` (the longest wait between arrivals) and `fillMinMs` (the lowest fill), so the settings page (N2c) can offer a lower margin where your Mac shows it is safe. Lowest latency stays the aim: native playback (N3) has no ring at all.

**Tested** here: selftest (the table above, four bursty senders for 4 minutes each), `engine_null_test.py` 52 checks in all three builds (new: the 40 ms default, a 20 ms stall read back from the status: worst wait 20.3 ms, lowest fill 26 ms, never empty), the ring under two threads, bridge 55, the Electron feeder test 13 of 13. **On GitHub:** run 46042034200 green on every Linux job. **Not proven:** the real clocks of the Gryphon and the Zoom (how far off they are, and the gaps on your Mac); the 1-hour run is NB-R10.

## Review fix NB-R4b: the engine never waits on the app (27 November 2026)

`alengine` 0.6. What R4a left, and three gaps found while doing it:

- **The engine never waits on the app (review C9).** Everything the engine says (answers and events) now goes into a queue that one writer thread empties. So the thread that takes the page's sound, the system's listener and the volume ramp never wait if the app is slow to read. Found on the way: the engine's command reader was tied to its output, so every command it read first flushed the output. With the app not reading, the engine **stopped reading commands too**. Measured with the app's reading stopped and the output pipe full: alengine 0.5 let **12,032 of 72,064** frames in over 6 s and took no more commands; 0.6 took **all 72,064 in 1.4 s** and every one of 3,000 commands, and all 3,000 answers arrived once the app read again (events past 4,096 waiting lines are dropped and counted; answers never are).
- **Format changes never wait on the listener.** In 0.5 the system's listener thread waited for the previous restart to finish, which can wait for the command thread. On the Mac that could hang. Now the listener only asks and a worker does the restart: 40 format changes during 40 device opens, every open answered in 0.7 s.
- **A race fixed.** ThreadSanitizer found that the format restart changed the stream while `status` read it (present since 0.5, not reached by the earlier tests). `status` now reads under the device lock.
- **Your yes for a louder DAC, for real.** In 0.5 the engine asked for a confirmation, but the app passed on whatever the page sent, so a page could confirm by itself. Now the app throws away a confirmation from the page and asks you in its own dialog ("Raise the Gryphon's own volume from 40 % to 80 %?"). Only after "Make it louder" does it send the confirmation. With no window to ask in, the answer is no.
- **Files at the wrong rate.** A test file at 44.1 kHz on a device at 48 kHz played too fast and too high. It is now refused, with both rates named.
- The app passes the engine's `format` event to the page, for the settings page in N2c.

**Tested** here: `engine_null_test.py` 50 checks (7 new) in a normal build, under ASan + UBSan and under ThreadSanitizer, each run twice; against 0.5 the new checks fail as they should. Bridge unit tests 55 (5 new: the dialog says yes, no, or is missing; the page's own confirmation never reaches the engine; the format event reaches the page). The real Electron shell with the feeder (NB-R3) 13 of 13. The mixer's 10 scenes identical. **On GitHub**: run 46038950323 (which carries this commit) green on every Linux job; the Mac job waits for a machine (D9).

**Not proven:** anything on Core Audio (D9: no Mac runner has started since NB-R1). Nothing here changes sound: legal samples pass untouched, and the app still plays through the web engine.

## Review fix NB-R4a: the engine hardened (27 November 2026)

What the review asked for (RN5 C6 to C11, A10), and what `alengine` 0.5 now does:

- **Nothing harmful reaches the DAC.** A sample that is not a number or infinite becomes silence, and one past full scale is held at full scale. Both are counted (`protect` in the status). Every legal sample (from -1 to 1) passes untouched, so bit-perfect playback is not affected: the bit-for-bit checks below ran with it on.
- **The DAC's own volume never jumps.** It moves in a ramp (at most 2 % every 5 ms: 0.25 to 0.9 took 56 ms), and the page gets one event at the end, not one per step. It can only go above the loudest level the device has had with a confirmation: the device's level when the engine first opened it, a level the user confirmed, or one set outside the app (Audio MIDI Setup). Without it the answer is `needsConfirm` with that level, so the app must ask you first. That matters because the page arrives through updates that are not signed yet (RN6).
- **Format changes.** If another program, Audio MIDI Setup or a re-plug changes the device's format while the engine plays, the engine starts its stream again in the new format instead of writing the old layout into it. The Core Audio side listens to the stream's formats now. 16-bit dither is off unless asked for, so a 16-bit file reaches a 16-bit DAC bit for bit.
- **The integer path ran with sound for the first time.** The null device now offers 16-bit and 24-bit integer formats the system does not mix, and the engine writes the DAC's bytes itself as it would on the Gryphon in integer mode. 1 s of 24-bit samples came back **bit for bit** (96,000 of 96,000).
- **Latency told honestly.** The status gives the device's part and the ring's part, with a note that the page's own buffering is not included.
- **Numbers checked.** Buffer, device id, bits, rate, volume, the ring's sizes: a negative, huge, fractional or text value is refused by name and nothing happens. `\u` escapes are read as UTF-8, so device names with accents come back as they went in. A WAV file whose header runs past its end is refused.
- **Protocol.** `ready` says `protocol: 1` and the app refuses an engine that speaks another one. Every command carries a request number and its answer carries the same, so a late answer can never be taken for the next one (the review's `status` mix-up), and a line that is not JSON gets an answer instead of a 15-second wait. A helper that ignores the stop signal is killed after 3 s.

**On GitHub** (commit 67a1158): the push run 46033808827 green on every job (the engine null test in Release, sanitizers and TSan; the 240 device cases; bridge 50; the Electron feeder test). A run with the Apple Silicon box ticked (46033821125) finished all Linux jobs green; its Mac job was still waiting for a machine after 7 minutes (D9 as before) and is left queued.

**Tested** here on the null device: `engine_null_test.py` 43 checks (19 new), in a normal build and under ASan + UBSan and ThreadSanitizer; bridge unit tests 50 (5 new: another protocol refused and not left running, a late answer not taken for the next, request numbers on every command, stop); the feeder test (NB-R3) still 13 of 13.

**Not proven:** the Core Audio format listener is written but no machine has compiled it (D9); whether the Gryphon reports a format change the way the null device does, and how it sounds when the engine writes its bytes, only your Mac can show. **Left for NB-R4b:** the socket thread writes two messages (connected, disconnected) that could wait if the app stopped reading the engine's output; the app always reads it, so this is latent.

## Review fix NB-R3: the sound path out of the shell's main process (27 November 2026)

**What was wrong (review A8).** The page's 128-frame blocks went through the desktop shell's main process on their way to the engine. That process also runs the menus, every request from the page (AI voices, the DAC volume, updates) and the updater's downloads and hashing. With 30 ms of sound in hand at the engine, one 30 ms pause there was a gap you hear. The socket's "wait" signal was ignored.

**What changed.**
- **The feeder** (`desktop/native-feeder.js`): a small Electron utilityProcess that does nothing but take the blocks from the page's worklet port and write them into the engine's socket. The shell hands it the port and the socket's address; no block passes the main process any more. If the socket says "wait", blocks go into a queue of 250 ms; when that is full, new blocks are dropped whole and counted (order kept, memory bounded).
- **The watchdog**: once a second, while the engine is wanted, the shell asks the feeder and the engine for an answer. After 3 missed answers the feeder is replaced (event `feeder-restarted`, the page gives the new one a port through `tap.reconnect()`, done by `alNativeWatchFeeder` in `page-tap.js`) or the engine is killed and started again by the crash recovery from N2b (event `engine-hung`, then `restarted`). Three restarts in a minute: `gave-up`, back to the web engine.
- **`alengine` 0.4**: switching the sound source used to wait until the old sender closed its connection; a frozen feeder held the engine's command thread. Now the old connection is shut down at once (found by this task's frozen-feeder test).
- The status's `tap` now says which path carries the sound (`feeder` or `main`) with the feeder's counts (blocks, frames written, back-pressure, largest queue, drops, the longest wait between two blocks).
- `AL_FEED_IN_MAIN=1` keeps the old path, for the comparison only. Nothing changes for the app today: the shell stays idle until the page asks for the native engine (stage N2c).

**Proven** (here, on a 2-core Linux machine, with the real Electron 45.4.1 shell, `native-engine.js`, the feeder, `preload.js`, `page-tap.js`, and the real `alengine` on the null device, which records what it played; production settings: 30 ms prefill, exact clock; `tools/native-lab/feeder_test.py`, 13 checks):

| Case | Main process | Frames bit for bit | Gaps | Ring ran empty |
|---|---|---|---|---|
| A, feeder | blocked 50 ms every second, 20 s | 960,000 of 960,000 | 0 | 0 |
| B, feeder | blocked 250 ms every second, 12 s | 576,000 of 576,000 | 0 | 0 |
| E, feeder | spinning 50 ms every second (using a core) | 960,000 of 960,000 | 0 | 0 |
| C, old path (comparison) | spinning 50 ms every second | 960,000, but with gaps | 2 to 5 per run (up to 152 ms) | 2 to 5 |
| D, feeder frozen at second 4 | blocked 50 ms every second | after the gap, every frame bit for bit to the end | one, 3.7 s (the watchdog's 3 s and the restart) | |

Spread over more runs here: with the main process blocked (waiting) 0 gaps in 9 runs; with it spinning a whole core 2 of 8 runs had one short gap, every time from blocks that reached the feeder up to 74 ms apart, so upstream of the feeder: the spin took half of this 2-core machine from the page's audio thread. On 4 or more cores (GitHub's machines, the user's M4) the test counts that case as strict.

Unit tests (`bridge_unit.js`, 45 checks, 16 new): the port goes on to the feeder and the main process does not listen to it; every frame arrives; a new page port keeps the socket; a frozen feeder is replaced within about 3 s; an engine that does not read: the queue stops at its bound and every frame is written, queued or counted as dropped; an engine that stops answering while it runs is killed and started again with its device and sound. `engine_null_test.py` 26 checks (2 new: a sender that stops sending and never closes does not hold a source switch, 3 ms instead of waiting forever).

**On GitHub** (run 46030650243, commit 4fdbfcb, 4 cores): the new whole run green (all four Linux jobs, including the 240 device cases); the new `electron` job 14 of 14: A, B and the spinning case E (strict on 4 cores) bit for bit with no gap and the blocks at most 11 ms apart at the feeder; the old path 2 gaps (18.7 and 2.7 ms); the frozen feeder replaced, 3.7 s silent, then bit for bit to the end. `node` (bridge unit tests 45 of 45) and `tsan` (the engine on the null device under ThreadSanitizer, with the new frozen-sender check) green.

**Not proven:** the Mac (D9). What only the Mac can show: the same with Core Audio's clock and the app's real main process; that comes with N2c.

## Review fix NB-R2: the rate contract, the source hand-shake, the engine off the Mac (27 November 2026)

**The rate contract (review blocker A1).** Your Mac's default output was eqMac's copy of the Bose at 16 kHz while the Gryphon ran 48 to 384 kHz; the page's AudioContext follows its clock device unless told otherwise, so the engine could have been fed 16 kHz sound and played it at 48 kHz (three times too fast and too high). Now:
- `source` with `type: socket` must carry `pageRate`. Missing, or not the device's rate: refused, and the answer names both rates ("the page renders at 16000 Hz but the device runs 48000 Hz: make the page's AudioContext at 48000 Hz").
- The device changes rate while sound plays (your Rate menu, Audio MIDI Setup, another program): the device plays **silence at once** (never sound at the wrong speed), the engine sends `{ ev: 'rate', value, pageRate, soundPaused: true }`, and counts the frames it threw away (`framesAtWrongRate` in status). When the device comes back to the page's rate, sound resumes by itself (`resumed: true`). Opening a device at another rate checks the contract again.
- The page's side for N2c: `alNativeContext(rate)` makes the AudioContext at the device's rate; `alNativeWatchRate(nativeEngine, rebuild)` calls `rebuild(newRate)` on such an event. The shell and the bridge pass `pageRate` through; crash recovery sends it again (and gives up, back to the web engine, if the device came back at another rate).

**Switching sources safely (review C1, C2, C5).** The engine replaced the ring while the old socket thread could still write into it, guarded by a 30 ms sleep. Now every switch stops the socket thread first and then waits until the device thread has left its render call (a two-flag hand-shake, no timing guess). The follower's table is built when the engine starts, not the first time the device thread needs it. The device rate, the device id and the steering reset are safe across threads.

**The engine runs off the Mac (the null device).** `native/common/nulldevice.cpp` gives the engine the same device layer as Core Audio on any machine: two pretend outputs shaped like your two DACs (one with 16 to 384 kHz, a device volume and exclusive use like the Gryphon; one with 44.1 to 96 kHz and no device volume like the Zoom), a device thread in real time, events from a listener thread, unplugging, another program holding exclusive use, and a recording of what was played. So the whole engine (not only its parts) is now built and tested on every push.

**Proven** (here, and on GitHub's Linux machines, run 46020439496: the same test green in all three builds): `tools/native-lab/engine_null_test.py`, 24 checks with the real engine, in a normal build and under ASan + UBSan and ThreadSanitizer: the refusals above; 2 s sent through the socket came out of the device **bit for bit** (192,000 of 192,000 samples); 48 to 96 kHz while playing: silence, counted, peak 0; back to 48 kHz: resumed with sound; a new source at 96 kHz plays; device volume both ways; "no volume" on the Zoom-like device; exclusive use held by another program named; unplug reported; **300 source switches under load** (socket after socket while the old sender still streams, tone, file, silence, clock flips), every one answered. The same test on the old switching order gives **17 ThreadSanitizer data races in `Ring::init`** (the review's C1), on the new order none. Bridge unit tests 29 of 29 (two new: no page rate, 16 kHz into 96 kHz).

**Not proven.** None of this ran on macOS: the Core Audio side of the same code waits for a Mac runner (above). The real rate-change notification from Core Audio, and how quickly the Gryphon reports it, only your Mac can show.

## Review fix NB-R1: native CI on every push (27 November 2026)

**Built.** `.github/workflows/native-ci.yml`, started by every push that touches `native/`, `desktop/native-engine.js`, `desktop/preload.js`, `tools/native-lab/` (and by hand, with a box for the Apple Silicon job):
- **linux**: every native target in Release and with ASan + UBSan; `alengine selftest` in both; the ring under two real threads (`alringstress`, new, `native/tests/ring_stress.cpp`: a writer and a reader thread with wandering block sizes; exact mode checks that every sample is the next one sent except after a counted drop or underrun, follow mode that no frame is torn); the mixer's 10 scenes; all 240 device cases against the web engine rendered fresh in headless Chromium (Release at 128 frames, sanitizers at 128 and at 7 frames per call).
- **tsan**: the ring stress under ThreadSanitizer, 10 seconds per mode.
- **node**: syntax of every bridge file, and `tools/native-lab/bridge-unit/bridge_unit.js`: the shell's side of the bridge (`desktop/native-engine.js` with `native/bridge/engine-bridge.js`) driven through a fake Electron against a stand-in engine (`fake-alengine.js`, same JSON lines, a real socket). 27 checks: one engine for two starts at once, what the page may not send (`quit`, `source`, `selftest`), options cannot change the command, bad numbers fall back, every frame of 100 worklet blocks reaches the engine, killed three times it comes back with the same device and sound settings, the fourth time `gave-up`, a requested stop is not a crash, quitting the app stops it, an engine that always dies gives up after 3, a hung engine is killed.
- **mac** (by hand): the same build, selftest, ring stress (also under clang's TSan), mixer and bridge checks on Apple Silicon.

**Proven** (run 46016736940, GitHub's Linux machines, all four jobs green): selftest ok in both builds; ring stress ok (exact: 0 wrong samples, 0 torn; follow: 0 torn), no TSan report; mixer 10 of 10 identical in both builds; devices **240 of 240** (Release), **240 of 240** (sanitizers, 128 frames), **239 of 240** (sanitizers, 7 frames: the known pair of devices sharing the worklets' one random stream, D2); bridge 27 of 27.

**Found and fixed on the way.**
- A helper that never says "ready" stayed running behind the app after the start gave up: `engine-bridge.js` now kills it (found by the unit test).
- `run_mix.py` failed with a relative path to `almix` (the renderer runs inside `ref/mix`); `native-engine.yml`'s macOS step had the same fault and would have failed its first Mac run. Both fixed. Summary steps no longer fail when a result file is missing.
- UBSan flags a left shift of a negative number in the vendored LLVM libc (`log_range_reduction.h`): defined behaviour from C++20 and in every compiler used here, so CI leaves that one check out instead of changing vendored code.

**Not proven.** The macOS compile of N2b and its cases A to D: `native-engine.yml` was dispatched again (run 46016748702) and was still waiting for a Mac when this run ended. That is D9 (a Mac to build on): until a runner exists, only your Mac proves the Mac.

## The research and the review, folded into the stages (27 November 2026)

The scheduling chat asked to fold RN2 (Windows), RN3 (lessons), RN4 (native screens) and RN6 (testing, licences, distribution) into the stages, and RN5 (the independent review, `docs/review-native.md`) when it landed. What changes, and what moved:

**Decided and done in this run**
- Block size (RN1 point 5, RN3 D4, RN5 A4/D4): the 128-frame grid in sample time, see N3c. Proven, no latency added.
- The maths library (RN5 A5): the engine carries V8's own functions. **The reference moves when Electron's V8 changes them**: references record the browser version (`web.json`); a change is re-baselined only with a reason line (RN3 RL2).
- Float flags and state (RN5 A6, A7), done.

**Waiting for your decision (each also in `docs/review-native.md` section 5)**
- **D2, one random stream per device.** Without it, devices that draw random numbers (Bitcrusher with dither or jitter, vocoder noise, later the instruments) are bit-identical alone but not with each other, and multicore is ruled out for them. It is one deliberate sound change in the web engine (an `index.html` task, versioned). Until you decide, the engine keeps the shared stream for single-threaded renders, as N3b does.
- **D3, the reference is a single-pass render in the shipped Electron on the Mac,** not headless Chromium 158 on Linux and not the chunked export. The engine side is ready (any quantum, any call size); the reference script needs Electron on the Mac runner.
- **D6, Fractals v10 as the first native build's song (your pick U5b):** RN6 found the vocals are cut from Electric Universe's commercial recording and v7 to v10 take riffs from its stems. **N7 will not put v10 in the DMG until you decide** (QL1): v6 without the original vocals, a new song, or written permission.
- **D9, a Mac to build on.** Every macOS run of this task today waited and was cancelled. A self-hosted runner on your Mac mini (free while it is on) or GitHub's paid larger runners would end that; until then the Mac proofs keep waiting and your test builds are the only Mac evidence.
- **D7, the ASIO agreement (RN2, W0):** send it now if Windows matters; replies take weeks.

**Moved into the stages (from RN3's RL list and RN5's NB-R list)**

| Stage | Now includes |
|---|---|
| N2c (the hook) | the rate contract (NB-R2: the page and the engine agree on the sample rate or refuse), the sound path off the shell's main thread (NB-R3), engine hardening (NB-R4), follower quality (NB-R5), CI on every push for `native/` with sanitizers (NB-R1 **done on Linux**, RN6 QL6); the native engine stays a setting with the web engine as fallback until stage 3 ends (RL6) |
| N3 (engine core) | NB-R6 rules (the grid, float flags and state: done; per-device random streams after D2); the state and edit protocol design (NB-R7) before the bridge carries edits; reference songs compared web against native after every engine change (RL2); a one-hour soak per engine change and a weekly eight-hour one (RL12, NB-R10); RealtimeSanitizer on the audio path when the Mac runner exists (RN1, QL6) |
| N3 order | N3d the mixer's sends, groups, returns and the master's chain (N3b's run); then the remaining worklets (the FFT family: pitch shifter, pitch corrector, resonance suppressor; the delays, voice, ducker, loudness); then the worklet instruments; then the browser-node devices with a measured tolerance each (NB-R11); a check-point after 30 port tasks against the estimate, with a JUCE or Tracktion review if over by half (RL9). Stage 3 is done when "Fractals plays wholly native" holds, not by count (RL9) |
| New, before N4 | **project safety**: `minReader` beside `formatVersion` and a loader that reads it, a placeholder device that keeps a missing plug-in's bytes, atomic saves with rotating backups, start with plug-ins off after a crash (RL1, RL4, NB-R9); **projects out of browser storage** into real files before any change to the desktop app's identity (RL1b). Both need `index.html` work in turn |
| N4 (VST3 in the app) | host hardening (NB-R8: module cache, scanner with a deadline, FPCR saved and restored around every plug-in call), the plug-in corpus run after every host change (RL3, QL8); no second plug-in format until the VST3 corpus and your U3 self test pass twice (RL9) |
| N7 (packaging) | third-party notices including LLVM libc now (QL2), no silent calls to Google Fonts or CDNs (QL3), **signed updates** (Ed25519) before the native build reaches anyone else (QL4), a stable self-signed identity so the microphone permission survives updates, and the App Translocation warning (QL9); the fresh-install song waits for D6 |
| Windows (after the engine has moved) | WASAPI exclusive first, then shared and low latency, ASIO after the agreement; power-throttling and timer opt-out, MMCSS, P-cores; plug-in host defences (RN2 section 9.2, N-W1 to N-W10) |
| Stage 4 | "AppKit with Metal" is superseded until question R2 is asked again (RN5 D8); RN4's route: stay on the web interface, move heavy surfaces to a GPU scene layer that can be ported (U0 to U3), decide at a measured gate. Not NB work; the engine keeps all state for it |

**Bridge parts and when they go (RN3 D5):** the socket, the ring and the page's clock device (N2), the clock follower (N2b) and the page tap: all removed when the native engine makes the whole sound (end of stage 3).

**Port debt (RN3 RL10):** devices native **10 of 42**, instruments **0 of 32**, the mixer: tracks, volume, pan and master (N3b). The rule that every task adding a device to `index.html` also adds it to the port list touches other tasks, so it is yours to set.

## Next: N2c, and why it was not started here

N2c puts the engine under the app: copy `alNativeTap` into `index.html`, Settings > "Native output" (device, rate, buffer, exclusive use, device volume both ways, the switch back to the web engine), `alengine` built into the desktop app. The design chain still has `index.html` work queued and the user's order is design first.

## Earlier note: N2, and why it was not started in N2a

N2 puts the engine under the app: the desktop shell ships `alengine`, the page sends its master output to it, the web engine's own output goes silent, and Settings gets "Native output" with device, rate, buffer, exclusive use and volume. That needs a hook in `index.html` and changes in `desktop/`. Other tasks (the design chain) are working in `index.html`, only one task may edit it at a time, and the user's order was "first finish all the complete new design, and then build the native engine". So N2 is left for task NB, fired in its turn.

## The user's decisions D2 and D6 (28 November 2026, 00:27 Brussels)

- **D2: yes.** One random-number stream per device instance, seeded from the project's export seed and the device's id, as the review recommends. It changes the noise pattern of random-drawing devices once (same level and character), deliberately and versioned (an algorithm version per device, RL2). The web-engine part is lane L's (the worklets in `wlLoad`): step SND-R in docs/sounds-build.md, built before NB ports any random-drawing device; then NB-R6 adds the per-device streams to the native engine and the two-Crusher song test.
- **D6: no song at all.** The user: "Empty, no songs. To start up, you have to choose or open your own project ... there should probably be a splash screen to choose your previous projects, or maybe open a template. And let's use the same scientific style that we have on the actual splash screen." So the native install ships **no demo song** (QL1's concern about the Electric Universe vocals does not reach the DMG), and the app opens with a **start screen**: recent projects, templates, an empty project, open a file, in the splash's scientific style. Built by the new lane Q (task WS, prefix `ws`): WS-0 a pick page with layouts, WS-1 the build after the user's pick. N7 packages no song; U5b is replaced by this answer.

## The user's decision on device sound (28 November 2026, 14:29 Brussels)

The user: "When it comes to effects and instruments for the native engine, they don't have to exactly sound alike. They just have to work well."

- **Bit for bit is no longer required** for the devices still to port (effects and the 32 instruments). What is required: they work well, sound good, are stable and cheap on the CPU, keep the same parameters, presets and saved projects, and land close to the web engine (same level within about 0.5 dB, the same character; checked by measurement and the A/B renders, not by hashes).
- The devices already proven bit for bit stay so; their tests stay. The mixer, timing, delay compensation and the bridge keep their exactness rules (they are not "how a device sounds").
- This frees the native devices to use better DSP where it helps (the Hi-Fi cores of lanes L and N, oversampling, band-limited oscillators) without matching the browser's arithmetic; random-drawing devices no longer depend on D2's stream order for the native port.
- NB: re-plan the remaining N3 device work with this rule (faster: port the algorithm, not Chromium's exact node behaviour), and say in the log which devices are 'exact' and which 'close'.

## The user's decision R0 (28 November 2026, 14:37 Brussels): old projects need not open

The user: "It's really not important that the old projects must still open. We're going to ditch all of them. We are not even going to use the old projects at all."

This overrides every "old projects must still load / keep their sound / render bit-identically" rule in every plan doc (sounds-build, features-build, mixing-build, latency-build, comfort-build, quality-build, devices-display-first, ideas-build, the research docs and the release gate):
- **No migration code and no compatibility paths** for projects saved by earlier versions. A lane may change the saved project format freely; it does not write upgraders, version branches or "if the project is older than..." code. Existing compatibility code may be deleted when a lane next touches that area.
- **The release gate's test songs** (Fractals, Shrine Legion and the others) are test material, not user projects: when a format or sound change breaks one, the lane that made the change re-saves it in the current format (or the gate takes new reference numbers) in the same step. The gate still checks that the current version saves, reopens its own save and plays it.
- **The start screen** (lane Q) lists only projects the current format opens; a file it cannot open gets a short plain message, never a crash.
- **Still kept:** a project saved by the current version reopens with everything; the mixer, timing and sync stay exact; stable ids.
- From the first public release on, compatibility starts again (projects made by released versions must open); until then, none is needed.

## The user on native devices (28 November 2026, 21:43 Brussels): they just need to work

The user: "It's not important that they sound exactly the same. They just need to work. Older projects do not need to work, and it's just important that it works. You don't have to constantly check if the sound is identical. You can improve on the code, on the engine. You can improve on small things. It doesn't need to be exactly the same."
- Native devices no longer have to match the web devices at all (this replaces 'close in level and character' and the web-vs-native 0.5 dB rule of R4). No A/B matching renders.
- A device is done when it **works**: it makes sound, every main knob changes the sound as its name says, no clicks, NaN, denormal stalls or runaway levels, CPU within budget, presets and automation reach it. Write it fresh in clean C++ and improve it freely; it should sound good.
- Two native exports of one song in one version stay byte-identical (the deterministic-render check stays).

## Native streamlining, the user's yes (28 November 2026, 21:45 Brussels): N1 N3 N5 N6 N7 N8 N9
- **N1** port the shared DSP toolkit first (filters, saturation, envelopes, LFOs, oversampling, smoothing); devices then mostly wire it.
- **N3** several devices per build.
- **N5** only 'does it work' checks (sound out, main knobs act as named, no clicks, NaN, denormal stalls or runaway levels, CPU budget); no matching renders.
- **N6** write each device fresh in clean C++, simpler and better, not a line-by-line translation.
- **N7** use proven open-source DSP building blocks where the licence allows (MIT, BSD, ISC, zlib or similar; check each, write the licence next to the code and in docs/native-mac-build.md; no GPL code in the app).
- **N8** develop and test on a fast Linux build of the engine core (no UI), and build on the Mac runner only once per batch.
- **N9** the most-used knobs this week, the fine ones next week.
- This week's devices (X1): about 10 effects (EQ, Compressor, Limiter, Filter, Delay, Reverb, Drive, Ducker, Gate, Gain/Utility) and 5 instruments (Kick, Psy Bass, Acid, Analog, Drum kit), plus VST3 hosting.

- **Keep the work already done (the user, 21:45):** "You don't have to throw away the old work. Keep whatever you have already." The devices already ported (about 17 effects and the Kick hit) and the native code built so far stay as they are; N6 applies only to devices not yet ported, and a ported device is only reworked if it does not work.

## The native instruments (task NB2, 28 November 2026)
`native/instruments/` (builds on its own: `cmake -S native/instruments -B build-inst`, then `build-inst/inst_check`;
workflow `native-instruments.yml`, Mac by hand). The interface and registry are `instrument.h` (by the app's preset
key, settings in the app's keys and units, `setJson` takes the track's `inst` object). **Working: Kick** (NB-N3j's
hit kept), **Drum kit** (16 pads, every pad type), **Analog** (the basic synth presets). Each passes the checks
(sound, no NaN or runaway level, silence after the notes, the same bits at any block size, every main knob acts,
CPU under 0.5 % of a core). **29 Nov: Psy Bass** (2x with a halfband, 24 dB ladder or 12 dB SVF, gate to the 16ths
from the note's length; the roll pattern next week) and **Acid** (two low passes, accent, slide, drive, 2x) work too,
so all five pass; notes may carry their length (`noteOn(off, pitch, vel, len)`) and `latency()` reports 20 frames
for the two oversampled ones. Green on Linux and Apple Silicon (run 46241928364): **native instruments ready**. Licences: no third-party code (textbook methods, written fresh).
