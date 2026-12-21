# Native app: analysis and AI (stage 15)

Code in `native/app/ai/`. `AppCore` owns one `ai::AiServices`, which registers the commands and opens the panels.

| Part | Files | What it does |
|---|---|---|
| Jobs | `net.h/.cpp` | Two worker threads; `run(work, done)` runs `done` on the UI thread. A zero-size view wakes the window every 0.1 s only while jobs run (no timer of its own). |
| HTTP + keys | `net_mac.mm` (NSURLSession, Keychain), `net_win.cpp` (WinHTTP, Credential Manager), `net_none.cpp` (Linux/web: no HTTP, keys in memory) | Assistant calls, model downloads. |
| ONNX Runtime | `onnx.h/.cpp`, header in `native/third_party/onnxruntime/` | 1.22.0 C API, loaded with dlopen/LoadLibrary. The library is downloaded on first use (`ModelStore`, SHA-256 pinned per platform) into `<settings>/models/`. fp16 models are converted at the edges. |
| Models | `models.h/.cpp` | `ModelStore` (download to `.part`, check SHA, unpack a member of a .tgz/.zip), `CortexStore` (the `cortex-models` release manifest, port of desktop/cortex-models.js). |
| Stems | `stems.h/.cpp` | The page's six models: HTDemucs 4 and 6 (chunks of 343980 with 25% crossfade), Kim vocals, BS-RoFormer SW, karaoke (RoFormer STFT in/out), and Quick (built-in HPSS + bands). Stems go to `<settings>/stems/<name>-<model>/`. Adding them as tracks waits on arrangement editing. |
| Listening | `listen.h/.cpp` | Sample library: `aj_listen.h` features, chroma, key, words; Find similar (z-scored weights), Fits this song (key + tempo). Listens only when idle, saved to `samples.json`. |
| Mix check | `mix.h/.cpp`, `measureSong` in `ai.cpp` | Peak, BS.1770 gated LUFS, crest, 9 bands, low end, centroid, width, mono loss; findings for hot/quiet tracks, high-pass, mono, low clashes, headroom. Measures audio clips; MIDI tracks once the engine can bounce. |
| Generate | `generate.h/.cpp` | 11 genres from the page's gnx block: Euclid kit, chords (voice-led), bass, melody, transforms, key/chord fit. Writes a clip into the song (`writeNotesClip`) and a .mid file. |
| Sing | `singToNotes` in `ai.cpp` | `aj_pitch.h` a2m pitch track to notes. |
| Assistant | `assistant.h/.cpp`, `skills.cpp` | axolotl chat: Claude, Gemini, Groq, OpenRouter, Ollama, OpenAI, your own (OpenAI-compatible). One Skills registry (song, mix, music, devices, commands, teach); local answers for the chips without a key; up to 8 tool rounds; monthly cost stop; per-answer undo. |
| Screens | `screens.cpp` | Assistant (panel #101116, bubbles #1c1f28, "Hi, I'm axolotl."), Generate, Split into stems, Samples, Cortex models, mix answers. |

Check: `build/fortuan_native_ai_test --out DIR [--song F]` (archives, SHA, STFT round trip, stems with stand-in ONNX-shaped models, listening,
mix, generate, sing, assistant against a fake AI, screenshots of every panel, idle = no frames). A real model run:
`FN_ORT_LIB=libonnxruntime.so FN_STEM_MODEL=htdemucs.onnx FN_STEM_WAV=song.wav`.

Written notes (Generate, the assistant's beats/chords/melodies) become a new MIDI clip on the selected instrument track after its last clip, one undo step. The axolotl picture is the page's baked crops (C on open, D once the chat talks), embedded as WebP.

Stage 15b: split stems become new audio tracks (SongBridge::addAudio in AppCore: Song::addAudio + addAudioClip per stem
on a new track at beat 0, Song::amendNext() merges them into one undo step; saved as FLAC parts at the next save).
AI voices (ai/voice.{h,cpp}, window "AI voices", command audio.voiceAi): OpenVoice V2 (MIT) ref_encoder + converter ONNX,
downloaded once (pinned SHA-256, <settings>/models/openvoice-v2-fp16); spectrogram/noise/4 s chunks as desktop/voice-ai-worker.js;
three built-in blends (VocalSet colours), "Make a voice from an example" (saved in <settings>/voice-ai/voices/<id>.json),
"Sing with this voice" converts a WAV and adds the take as a new audio track. Not ported: the page's pitch fitting
(colours per semitone, probe runs), choir layers, the Voice device's note-following render.

Not done yet: Synapse/Cortex rendering inside the engine (they are engine devices), Mac/Windows HTTP only tested by CI compile,
a real OpenVoice run (only stand-in graphs in CI).
