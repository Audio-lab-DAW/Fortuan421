# Typed search that finds samples by how they sound

Ilja, 26 Dec 2026: "if you type in car, it will not only show everything that has car in the name, but also sounds like a car,
even though it doesn't is in the name, or maybe car alarm or a beep or anything related."

Code: `native/app/samples/sound_math.*`, `sound_model.*`, `sound_search.*`, and the sound pass in `library.*`. Test:
`fortuan_native_sound_search_test` (in native-ui.yml, Linux and Windows). **State: the engine is done, no view shows it yet.**

## How it works

- **Model**: LAION CLAP `clap-htsat-unfused` (Apache-2.0), two quantized ONNX graphs: one turns 10 s of sound into 512 numbers,
  one does the same with a text, and the two lie close together when the words fit the sound. 162 MB, plus ONNX Runtime
  (8 to 72 MB, shared with the stem splitter), downloaded once when the user switches the search on, SHA-256 checked, into
  `<settings>/models/clap-htsat-unfused/`. Nothing of the user's leaves the computer.
- **Hearing** (`SoundModel::hear`): the first 60 s, mono, 48 kHz, up to four windows of 10 s (`soundWindows`), 64 mel levels each
  (`SoundFront`, the published recipe), the mean of the windows' vectors. Half the cores, at most 4.
- **When**: the library's idle thread, after every sample has its fingerprint, never while the transport plays (asked before
  each file and before each window; a file stopped half-way is heard again later). The audio graph is closed when nothing is left.
- **Words** (`SoundModel::readQuery`): the mean of "This is a sound of W.", "A sound clip of W.", "A recording of W.", "W.".
  Read on a job thread; the last 32 are remembered. The text graph stays open after the first search (about 170 MB of memory).
- **Score** = closeness to the words less `base`, the sample's mean closeness to a bank of 127 sound words (`soundBank`): some
  samples lie close to every text. The bank's mean vector is worked out once and kept as `words.bank` beside the model.
- **Result**: the name matches as ever, then the samples found by sound, best first, down to 0.10 under the best of them
  (`kSoundCut`), at most 150 (`kSoundMost`). All filters hold for both. A model like this cannot tell nonsense from a real
  word, so there is no "nothing sounds like this".

## For the views

`#include "samples/sound_search.h"`; the app's one is `AppCore::samples()->sound` (`smp::SoundSearch&`). UI thread only, every
call returns at once.

| Call | What for |
| --- | --- |
| `SoundResults search(const Query& q)` | instead of `Library::search`. `.list` holds `SoundMatch{Sample s; bool bySound; double score;}`: `.byName` name matches first, then the sounds. `.waiting`: the words are being read, show the names and ask again when told. Works in every state (names only unless Ready). `q.limit` counts names only |
| `int observe(std::function<void()>)`, `unobserve(int)` | told when `state()` changed or the words were read. `Library::version()` has grown then too, so a view that is awake anyway may compare that. A view must `unobserve` before it goes |
| `State state()` | `Unavailable` (browser build; no network layer), `Off`, `Downloading`, `Preparing`, `Ready`, `Failed` |
| `const std::string& error()` | why it is `Failed`; `enable()` tries again |
| `void enable()`, `void disable()`, `bool on()` | the switch. `enable()` starts the download, so the button says how much: `downloadMb()`. `disable()` stops a download, and keeps the files and what was heard |
| `double downloadMb()`, `double downloadFrac()` | MB still to download (while it runs: all of it), and how far it is, 0..1. No observer is called for each step: read it on a `wakeAt` while `Downloading` |
| `Progress progress()` | `{done, total}`: samples heard so far. Read it on a `wakeAt` twice a second while `done < total`, as the browser does with `Library::todo()`. `Library::version()` grows after every 25 samples and at the end |
| `void warm()` | when the search field gets the focus: opens the word model, or the first search after a start takes about 0.4 s |

The switch is the setting `samples.soundSearch` (`smp::kSoundSearchPref`), off by default. A Settings row may simply set it:
the feature follows the setting, and the setting follows `enable()` / `disable()`. If the app was closed during the download,
it goes on at the next start; whole files are not fetched twice.

A test of a view needs no model: set `smp::testSoundModel` to a function that gives a `SoundModel` of your own
(`StandIn` in `tests/sound_search_test.cpp`) before the `AppCore` is made, and call `app.engineReady()` while you wait.

## The side file

`samples.sound` beside `samples.json`, written whole and then renamed, every 300 samples and at the end of a pass. Little-endian:

| Bytes | What |
| --- | --- |
| 8 | `FNSOUND1` |
| 4 | numbers per sound: 512 |
| 4 + n | the model's id, `SoundModel::kId`: another id = the file is not used, everything is heard again |
| 4 | how many samples; then for each: |
| 4 + n | its path (UTF-8) |
| 8, 8 | its size and time as doubles, as in `samples.json`: when one differs the sample is heard again |
| 4 | `base` (float) |
| 512 | the unit vector times 127, signed bytes |

About 55 MB for 100,000 samples. Raise `kId` when the front end, the windows, the texts or the bank change. A sample that could
not be read is not in the file, so the next start tries again.

## Running the test

    build/fortuan_native_sound_search_test --out DIR          # a fresh DIR each time
    FN_ORT_LIB=/path/libonnxruntime.so FN_CLAP_DIR=/path/models FN_ESC_DIR=/path/ESC-50-master build/fortuan_native_sound_search_test --out DIR

`FN_CLAP_DIR` holds `onnx/audio_model_quantized.onnx`, `onnx/text_model_quantized.onnx`, `vocab.json` and `merges.txt`; `FN_ESC_DIR`
is the ESC-50 data set (`audio/`, `meta/esc50.csv`; not for the repository, its licence is non-commercial). CI runs the first
line only. The numbers it holds the port to (`tests/sound_words.h`) come from the Python original.

## Measured (Linux, 4 cores, 26 Dec 2026)

200 ESC-50 recordings, 4 of each of 50 kinds, under names that say nothing, each kind asked by its name:

- hearing: 0.075 s a file (5 s of sound, 2 threads); reading words: 18 ms, the first ones after a start 0.4 s; ready 3.4 s after the download (the word bank, once)
- a search by sound over 100,000 made-up samples: 21 ms, on top of 60 ms for the names
- the first result is right for 47 of 50 kinds; 90 % of the first four are right
- what the cut costs:

| Cut | shown a search | right | of the right ones shown |
| --- | --- | --- | --- |
| 0.05 | 2.4 | 94 % | 56 % |
| **0.10** | 3.3 | 93 % | 76 % |
| 0.15 | 3.9 | 87 % | 86 % |
| 0.20 | 4.8 | 77 % | 92 % |
| 0.25 | 6.1 | 64 % | 98 % |

## Not done

- No view uses it yet: rows by sound, the switch with its download, the progress.
- The files cannot be deleted from inside the app.
- Very short sounds are repeated to fill 10 s, as the model's makers do; how well it hears one-shot drums was not measured.
