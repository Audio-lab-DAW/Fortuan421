# The release gate

Since 27 November 2026 (task HF1) installed apps only get a build that passed the release gate. v0.250 reached the user's Mac broken: on start the app clicked around by itself (tracks selected, play and stop several times a second, the instrument browser opening, EQ points moving, a track duplicated, quitting froze). The cause was a MIDI loop: the user's Mac has the IAC Driver online with a port called "Ableton Push to Cubase"; from v0.242 AudioLab took any port named "Ableton Push…" as a Push 1, lit its buttons, and IAC sent those light messages straight back, where they read as button presses. No test started the real app with the MIDI ports a real Mac has. The gate does that now, every time.

## How releases reach installed apps (task RG2, 28 Nov 2026: no freeze)

The user (28 Nov, 21:24 Brussels): "We don't have to stop things. We can just keep going." G1 no freeze, G2 on GitHub by itself, G3 in parallel.

- Lanes push to main whenever they like. An ordinary release (`node desktop/scripts/sync-app.js`) writes only `desktop/app-version-dev.json`.
- The gate (`.github/workflows/release-gate.yml`) runs on GitHub's runners at 11:30 and 23:00 Brussels (10:30 and 22:00 UTC; an hour later in summer) and by hand (Actions, Release gate, Run workflow). It tests the **snapshot**: the commit of main the run started on. What lands later waits for the next run.
- **Passed:** `promote.py` puts exactly the tested `index.html` and its manifest on the branch **`release`** (`app-version.json`: version, sha256, size, minShell, the ten newest notes, the native block, `index`, `commit`, `promoted`, `gate`). On main it trims `desktop/update-notes.txt` to ten lines, and writes the same manifest to `desktop/app-version.json` **only when main's index.html is still the tested file**.
- **Failed:** nothing is promoted; a short "task RG" entry in `docs/backlog-log.md` names the failing check and the likely release (the newest release since the reference that names the failing test's task, else the range of releases). The scheduling chat refires that lane. The logs are the run's artifacts (14 days).
- A snapshot whose index.html is already the release is not tested again (the run stops after its first job).
- Nobody pushes to `release` by hand.

**What the shells do**
- **Shells from RG2 on** (the next desktop app build): read `app-version.json` on `release` first and download the file it names from `release`; sha256 checked as before. Only when the branch cannot be read do they use main's manifest and main's index.html. Test: `tools/ui-tests/taskRG2_electron.js`.
- **Shells before RG2** (installed v0.250 apps): read `desktop/app-version.json` on main and download main's `index.html`; they install only when its sha256 matches. They get a promotion only when main still had the tested index.html at promotion time; otherwise they stay on what they have (main's manifest is not touched, so they see "up to date", never a broken file). The way out for them is the next desktop app, which reads `release`.

## Running it

On GitHub (the normal way): it runs by itself. By hand: Actions, Release gate, Run workflow (`promote` off = check only; `force` = test even if already the release).

The parts (16 jobs, in parallel): `core` (a lint, cf frame times, d windows, e export), `smoke-1` to `smoke-4` (the 14 MIDI scenarios), `smoke-mac` (real, none, iac-push on macos-latest, 30 s), `ui-1` to `ui-10` (every tenth UI test each). Then `decide` merges them (`promote.py`); a part that gave no result fails the run.

Locally:
```
python3 tools/release-gate/gate.py                              # every step on origin/main, no promotion
python3 tools/release-gate/gate.py --only b --shard 3/10        # one part (a, b, c, cf, d, e; --scen for c)
python3 tools/release-gate/gate.py --quick                      # smoke scenarios at 20 s, no UI tests, never promotes
python3 tools/release-gate/gate.py --here --skip-ui             # the working copy as it is, never promotes
python3 tools/release-gate/promote.py --results DIR --no-promote   # merge part results (DIR/*/result.json) and decide
```
`gate.py` tests a worktree of `--rev` (default `origin/main`) in `out/new`, never your working copy unless `--here`. The reference is the build installed apps have now: the `release` branch's `commit`, else the release commit of the version in main's `desktop/app-version.json` (`--ref 0.257` picks another). `--freeze` is gone and ignored. Set-up on a runner: `tools/release-gate/ci_setup.sh` (Python Playwright 1.63.0, numpy, scipy, soundfile, soxr, librosa, Chromium, Node Playwright and acorn in `tools/release-gate/.deps`, Electron from `desktop/package-lock.json`, xvfb).

## What it checks

**a) Lint** (`lint.js`)
- A top-level function name declared twice fails. The app's scripts share one scope, so the later declaration silently replaces the first. v0.255 had two `lkSel` functions; every selection outline got an array instead of a colour.
- A function with the same name as a top-level `const`/`let`/`class` fails.
- An element id written twice in the static HTML, or twice in one piece of markup, fails.
- Ids that code creates at run time are checked in the running app (step c).
- A known, harmless duplicate can be listed in `lint-allow.json` with its reason.

**b) Every UI test** in `tools/ui-tests` (`*.py` and `*_electron.js`, without the helpers)
- Each test is run with the new build.
- A failing test is run again on the reference build with the reference's own copy of the test. When it fails there too, it is reported as old, not as a regression.
- A test that fails on the new build but passes on the reference is run once more on the new build. If it passes then, it is reported as flaky, not as a regression. taskAK's reverb clip, for example, uses random numbers and once came out 0.5 dB off.
- A new test must pass, once its release is in the snapshot. **`# for:` (task RG2):** a test names its task in its first 60 lines (`# for: task XT-DL4`, `// for:` in .js, or `# for: v0.320`). It runs only when a commit that changed index.html names that task in its subject (or VERSION is at least the one named); otherwise it is skipped as "not released in this snapshot". A test without the line, added after the reference build, is taken to be for the task in its file name (`taskXT_DL4.py` is XT-DL4). Older tests without either always run; a test with neither that was added after the snapshot's last index.html change is skipped. So a lane may push its test before its release.
- `ui-skip.json` lists the few that are not pass/fail tests or need files that are not in the repository, each with its reason.

**c) The start-up smoke test in the real desktop app** (`smoke_electron.js`)
- Electron with `desktop/main.js`, at the user's size (2194 × 1139 at 1.75×), with the Fractals song open.
- 60 s idle, then the mouse moves over the whole window without clicking.
- Web MIDI is replaced by fakes, one scenario each:

  | Scenario | Ports |
  |---|---|
  | `real` | none faked |
  | `none` | no ports |
  | `keyboard` | a plain keyboard |
  | `push1` | a Push 1 on both ports |
  | `push1-loop` | the same Push 1, echoing back what it gets |
  | `push1-loop-on` | the echoing Push 1, turned on as a surface |
  | `loopback` | an IAC loop-back |
  | `iac-push`, `iac-push-short` | the user's IAC ports, "Ableton Push to Cubase" and "nanoKey2 to Cubase", as they looped |
  | `macnames` | the virtual ports a Mac shows |
  | `mackie-loop`, `mackie-loop-on` | a Mackie surface that echoes |
  | `loopback-maps` | IAC with mappings left by an old MIDI learn |
  | `noise` | a port sending random messages |

- A scenario fails on:
  - any change of a track's solo, mute, arm or record state, the selected track, clip or master, the playhead running, or the master level
  - any synthetic (untrusted) click, key or pointer event
  - any command run or `changed()` call nobody asked for
  - any console error
  - any duplicate element id in the page
  - a MIDI loop that keeps going without the device being stopped
- Frame times of the idle app (p50 and p95, twice each) are compared with the reference build. It fails above 1.25 × p50 + 2 ms or 1.5 × p95 + 10 ms.

**d) Windows**
- Settings, Mixer, Devices, Keyboard shortcuts, Controllers, both browsers, Time Machine, the frequency map, the kick and bass lab, the clip explainer, Export and About are each opened and closed. No errors are allowed.
- The update window is opened with 40 long lines of notes at 2194 × 1139, 1280 × 720 and 900 × 560. At each size:
  - Update and Later must be in view and clickable.
  - The notes must be newest first, at most 8 shown.
  - Later must close the window.

**e) Sound**
- `tools/engine-tests/export_same.py` runs on both builds.
- The Fractals Kick and Bass must be −20.40067 dB (81120f31e32c) and −38.67261 dB (0ee153a55ec1) with the master at −10 dB (since v0.996, task TGV: the Kick & Bass group's 0.8 moved into its tracks; before: −18.46250 and −36.73441 dB).
- Each build renders twice. A line that differs between two renders of the same build is not repeatable, so it is listed and not compared. On 27 Nov 2026 that was Plant, Sampler, Sampler grains and Drum kit, which move by up to 1 dB from run to run on one build because their randomness runs free. The Fractals lines must always be repeatable.
- Every repeatable export line must be bit-identical to the reference build. A release that changes a sound on purpose names that line in `audio-changes.json` with its version and reason.

## What the HF1 fix changed in the app

- A control-surface profile (Push 1, Mackie Control, HUI, Launchpad, APC) takes a port only after the user ticks **Control surface** for it on the Controllers page, or picks it under Works as. Until then the port is a plain device: its notes play, mappings work, and nothing is sent to it. AudioLab says once when a port looks like a surface.
- Mapping feedback goes only to devices turned on as surfaces.
- Every message AudioLab sends is remembered for 50 ms, and the same message coming back within that time is ignored. Two kinds are never dropped:
  - note-offs (dropping one would leave a stuck note)
  - Mackie and HUI motor faders
- A device that keeps returning what it was sent (at least 24 a second, at least 60 % of its messages) is stopped for the session with a notice: "a MIDI loop". So is one that sends over 1500 messages a second. Ticking **Use this device** again retries it.
- **Stop all controllers**, on the Controllers page and in the command list, ignores all MIDI controllers and sends them nothing. It stays that way after a restart (`UI.ctlStop`), until the user starts them again.

## The native block (task MG1)

The live manifest may carry a `native` block: the native AudioLab that Electron shells from MG1 on offer in a centred window (Install now / Later), see `docs/native-migration.md`. Only the gate writes it:

```
python3 tools/release-gate/gate.py --native native-1.0.0.json --native-only --promote --push   # offer a native build (release branch and main); the program version stays
python3 tools/release-gate/gate.py --native native-1.0.0.json --promote --push                 # together with a program promotion
```

- **f) native build** (`native_block.py check --download`): the block is well formed (https URLs, sizes, sha256, platform keys, kinds, the bundle not named `AudioLab Pro.app`), every platform's file is downloaded and its size and sha256 match; with `AL_NATIVE_PUBKEY` set, its Ed25519 signature too.
- `--native-only` changes only the `native` block of `desktop/app-version.json` (`native_block.py write`); nothing else in the manifest moves.
- An ordinary promotion keeps the block that is already live (`sync-app.js` with `AL_PROMOTE=1`; a new one comes in `AL_NATIVE_BLOCK`). The dev manifest never has one.
- Shells before MG1 ignore the block (they read only version, sha256, size, minShell and notes).

## The user's decision R1 (28 November 2026, 14:36 Brussels): one sound, no v1 kept

The user: "Let's have each sound improvement have a new sound for everything. No old songs included. What do you mean by keeping the old V1? I don't think that's necessary either."

What changes, for every lane that improves device sound (L SND, N SQ, and NB when it ports):
- **No v1 kept.** An improvement replaces the old sound, in new and old projects alike. No second code path for the old sound, no per-device algorithm version, no "old projects keep v1 bit-identically". This replaces the "No silent changes" rule at the top of docs/sounds-build.md and the v1/v2 wording in docs/research-engine-sound.md.
- **The Hi-Fi switch stays, with one meaning only:** on = the heavier extras (oversampling, the finer filters), off = lighter and faster for slow computers or big projects. Off is NOT the exact old sound any more. Improvements that cost no extra CPU are simply the sound, with Hi-Fi on or off.
- **Old projects** open with the app's normal Hi-Fi default like any project; the one-time "This song was made before Hi-Fi mode was implemented" note is no longer needed (lane N drops it, or never builds it if not yet released).
- **SND-R** (one random stream per device): no version field; every project uses the new per-device stream.
- **Tests:** drop the "Classic bit-identical" and "v1 unchanged" tests. Keep: CPU per voice, aliasing numbers, no NaN or silence, level close to before (within about 1 dB unless the step means to change level). The release gate's export check takes new reference numbers after each released sound step (docs/release-gate.md): it still catches crashes, silence, clipping and big level jumps.
- **Still kept:** old projects must open with all their tracks, notes, devices and settings; the mixer, timing and sync stay exact; stable ids.
- Work already built with a v1/v2 split may simply delete the v1 path at its next step.

## The user's decision R0 (28 November 2026, 14:37 Brussels): old projects need not open

The user: "It's really not important that the old projects must still open. We're going to ditch all of them. We are not even going to use the old projects at all."

This overrides every "old projects must still load / keep their sound / render bit-identically" rule in every plan doc (sounds-build, features-build, mixing-build, latency-build, comfort-build, quality-build, devices-display-first, ideas-build, the research docs and the release gate):
- **No migration code and no compatibility paths** for projects saved by earlier versions. A lane may change the saved project format freely; it does not write upgraders, version branches or "if the project is older than..." code. Existing compatibility code may be deleted when a lane next touches that area.
- **The release gate's test songs** (Fractals, Shrine Legion and the others) are test material, not user projects: when a format or sound change breaks one, the lane that made the change re-saves it in the current format (or the gate takes new reference numbers) in the same step. The gate still checks that the current version saves, reopens its own save and plays it.
- **The start screen** (lane Q) lists only projects the current format opens; a file it cannot open gets a short plain message, never a crash.
- **Still kept:** a project saved by the current version reopens with everything; the mixer, timing and sync stay exact; stable ids.
- From the first public release on, compatibility starts again (projects made by released versions must open); until then, none is needed.

## R4 parked by the user (28 November 2026, 14:44 Brussels)

The user will rework the bit-identical export rule (R4) personally later. Until then the gate keeps its current export checks, with R1's new reference numbers after each released sound step. Do not change the export comparison on your own.

## R4 decided by the user (28 November 2026, 14:50 Brussels): bit for bit stays

The user answered three questions (this replaces "R4 parked" above):
1. **Between versions: bit for bit.** The gate keeps comparing exported test songs bit for bit with the reference. Any difference fails, unless the released step says it changes the sound on purpose (R1); then the gate takes new reference numbers for that step.
2. **Same song exported twice in the same version: identical.** Two exports in one version must be byte-identical (the deterministic-render check; it catches hidden state, uninitialised buffers and random draws outside SND-R's per-device streams).
3. **Tolerance about 0.5 dB.** Where a comparison is not bit for bit (a sound step that changes the sound on purpose, and web vs native renders per the 28 Nov device decision), the export must stay within about 0.5 dB in loudness of the previous reference, unless the step says it changes level; bigger jumps fail.

## The user's decision on the Fractals song (28 November 2026, 14:55 Brussels)

The user: "The fractal song is only for testing. I will later convert an older version into a new AudioLab."
- **Step WS-F (lane Q, after WS-1 is released):** take the Fractals song data (with the Electric Universe vocals) and any other built-in demo song data out of `index.html` entirely. Move them to `tools/test-songs/` (saved in the current project format, R0) and point the release gate, the native lab and every test that used the built-in copy at those files. The app itself ships no song (D6); the start screen offers empty project, templates and recent projects only. Test: `index.html` holds no song audio or song data, the gate's export and load checks still pass from `tools/test-songs/`, and the app file is smaller.
- The user will convert an older version of the song into the new AudioLab personally later; no task does that.

## R5 decided by the user (28 November 2026, 15:01 Brussels): screens are checked by layout

The user: "Let's just do it by layout. It doesn't have to be pixel by pixel."
- Screenshot checks no longer compare pixel for pixel. They check layout: every control with a stable id is present, visible and inside its panel; nothing overlaps or is clipped; text fits and is readable (contrast); the expected colours and theme tokens are used; Dark and Light both pass. A tolerant image diff may still flag a large visual change for a human look, but it never fails the gate on its own.
- Lanes no longer re-save reference screenshots for small design changes.
- **Done in task WS-F (lane Q):** the song is in `tools/test-songs/` (project, `fractals.json`, ten vocal FLACs). The browser tests serve it next to the page (`alsong(...)` around their `https://app.test/**` route, `tools/test-songs/alsong.py`); the Electron tests give it as `window.AL_TEST_SONGS` (`alsong.js`). A new test that opens the Fractals song needs one of the two.

## The light gate (the user, 28 November 2026, 21:49 Brussels)

The user: "Let's have very quick and simple release checks. If there are bugs in the future, I will tell you which ones and we'll fix them together. It's not crucial that everything works absolutely perfect. Speed is still a priority, but keep it reasonably safe."

What blocks a promotion (about 15 minutes, parallel):
1. **Lint:** no duplicate top-level names or ids, the file parses.
2. **Start-up smoke:** the Electron app starts and plays with no console errors, in 3 scenarios (no MIDI, a keyboard, Push 1 loopback), 20 s each.
3. **Windows:** Settings, About, the update window and the start screen open without errors.
4. **Save and reopen:** a test song saves, reopens and plays.
5. **Export:** the test song exports without silence, NaN or clipping, and two exports in a row are byte-identical.

Only a WARNING, never a block: the bit-for-bit comparison with the previous release (R4; it changes on purpose with sound steps), the full UI test suite (run once a night, failures logged as 'task RG' notes for the lanes), the 14-scenario MIDI run, frame times, layout checks. GT1 builds the workflow this way.

### How the light gate is built (task GT1, 28 Nov 2026)
`.github/workflows/release-gate.yml` runs 3 parallel parts (about 15 min): `lint-save-export` (`gate.py --only a,g`; g = `light_checks.py`: save, reopen in a fresh app and play; export of the test song without silence, NaN or clipping, repeated byte-identical), `smoke` (none, keyboard, push1-loop, 20 s) and `windows`. `promote.py` needs only those; a pass promotes as before. `release-gate-nightly.yml` (02:30 Brussels) runs the full old suite with `promote.py --full --no-promote --log-failure`: failures are 'task RG' notes, never a block.

**f) Themes** (task TM2, lane S): `python3 tools/release-gate/themes_gate.py [index.html]` runs the app's own `tmContrast` over every colour set of the 8 themes (10 sets); exits 1 on a rule failure not in `themes-baseline.json` (empty today). Task RG: call it from `gate.py` as a step of the core part.
