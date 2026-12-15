# Cortex model download store (task CXS, 15 December 2026)

The real-instrument Cortex models are not built into 421Thalamus (docs/cortex-plan.md section 3: models download on first use,
like the stem models). Store v1 = the NSynth v2 set of task CX-L2: Strings, Brass, Flute, Reed, Voice (CC BY 4.0, the credit is
in each model's header, in the manifest and under the panel's list).

| Part | What |
|---|---|
| `tools/cortex-lab/store.json` | the store list: id (what the page puts in ma..md), shown name, note; files come from `models/v2` |
| `tools/cortex-lab/store_manifest.py OUT` | copies `<id>.cortex`, `<id>-light.cortex`, `<id>.perf.cortex` and writes `cortex-models.json` (size, SHA-256, role full/light/perf, licence and arch from the header) |
| `.github/workflows/cortex-models.yml` | on a push to main that changes the list, the script or a v2 model (or by hand): publishes everything on ONE fixed prerelease `cortex-models` (assets replaced). Not an app update: the updater reads only `native-app-<run>` tags |
| `desktop/cortex-models.js` | the shell: manifest (kept on disk for offline), download one model at a time with progress, SHA-256 per file, `.part` folder renamed only when whole; `fillScene` before every scene the engine reads |
| `desktop/preload.js` | `audiolabDesktop.cortexModels`: `status(fresh)`, `get(id)`, `remove(id)`, `onProgress(cb)` |
| index.html, block `task CXS` (`tools/edits/cxs/`) | menus (group Real instruments, "(download, 0.5 MB)" until here), the Real instruments box under Model (Get / progress / ✓ / × / Update), download on first pick and before each song goes to the engine, the song is sent again when a model arrives. Off switch `UI.cxsOn=false` |

**On disk:** `userData/cortex-models/<id>/<id>.cortex` + `<id>.perf.cortex` + `meta.json`, `manifest.json`. On an Intel Mac the
Light decoder is downloaded and saved under the full name (the engine's rule for built-ins; `AL_CRX_FULL=1` keeps full). The
engine finds the performer by its own rule (`/dir/x.cortex` -> `/dir/x.perf.cortex`).

**Engine:** `fillScene` sets `"mafile"`..`"mdfile"` to the absolute path for any installed store id (a file the project already
names wins); scene_load hands absolute paths on as `mapath`..`mdpath` (CX-E1/E3). A model id that is not here: the track is
silent (status -1) until the download ends, then the page resends the song.

**Offline:** installed models never touch the network; the list comes from the kept manifest; a new download answers "you are
offline" and is tried again on the next pick or song send (at most once a minute per model).

**Add a model:** put its three files in `tools/cortex-lab/models/v2`, add a line to `store.json`, add it to `CXSDEF` in the
block (the list shown before the shell answered) and merge: the workflow publishes it.

**Checks:** `node tools/cortex-lab/store_check.js` (shell, local server: 12 checks), `python3 tools/ui-tests/taskCXS.py` (page,
fake bridge: 12 checks; nothing downloads by itself until the engine's caps says cortexV2 (alengine 1.52, CX-E3), since 1.50/1.51 refuse v2 models).
