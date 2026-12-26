# Fortuan: licence and third-party notices

Fortuan (the native app in `native/app/` and the 421Thalamus engine in `native/engine/`) is free
software under the **GNU General Public License, version 3 or (at your option) any later version** (`GPL-3.0-or-later`).
The full text is in [LICENSE](LICENSE). Ilja chose this licence on 21 December 2026 so that Fortuan can be fully open source and
can use the ASIO SDK (GPLv3) on Windows.

Parts of this repository and libraries it uses keep their own licences, all compatible with GPLv3:

| Part | Where | Licence |
| --- | --- | --- |
| ARA API (Celemony) | `native/third_party/ara_api/` | Apache-2.0 ([LICENSE.txt](native/third_party/ara_api/LICENSE.txt)) |
| LLVM libc maths | `native/third_party/llvm-libc/` | Apache-2.0 with LLVM exception ([LICENSE.TXT](native/third_party/llvm-libc/LICENSE.TXT)) |
| fdlibm (Sun) | `native/third_party/fdlibm/` | Sun permissive notice ([LICENSE](native/third_party/fdlibm/LICENSE)) |
| miniz 3.0.2 (deflate for `.421` files in the native app) | `native/third_party/miniz/` | MIT ([LICENSE](native/third_party/miniz/LICENSE)) |
| ONNX Runtime 1.22.0 C API header (Microsoft); the runtime library itself is downloaded on first use with a pinned SHA-256 | `native/third_party/onnxruntime/` (stem split, Cortex in the native app) | MIT ([LICENSE](native/third_party/onnxruntime/LICENSE)) |
| VocalSet voice blends (tone colours of the three built-in AI voices, from the page's table); the OpenVoice V2 model itself (MyShell, MIT; ONNX export moonbox-dev, MIT) is downloaded on first use with pinned SHA-256s | `native/app/ai/voice.cpp` | CC BY 4.0 (VocalSet, Wilkins et al. 2018) |
| LAION CLAP `clap-htsat-unfused` (LAION, exported to ONNX and quantized by Xenova), the model behind the sample library's search by sound; downloaded on first use with pinned SHA-256s, not in the repository | `native/app/samples/sound_model.cpp` | Apache-2.0 |
| The RoBERTa word list (`roberta-base`: vocab.json, merges.txt; Meta), downloaded with that model; the few entries the test needs are in the repository | `native/app/samples/sound_model.cpp`, `native/app/tests/sound_words.h` | MIT |
| dr_flac (David Reid, dr_libs) 0.13.x, FLAC decoding of `.421` audio in the native app | `native/third_party/dr_libs/dr_flac.h` | Public domain or MIT-0 (licence text at the end of the file) |
| dr_mp3 (David Reid, dr_libs) 0.7.5, based on minimp3 (lieff, CC0): MP3 decoding in the native app | `native/third_party/dr_libs/dr_mp3.h` | Public domain or MIT-0 (licence text at the end of the file) |
| stb_vorbis 1.25 (Sean Barrett): OGG decoding in the native app | `native/third_party/stb/stb_vorbis.c` | MIT or public domain (licence text at the end of the file) |
| FAAD2 2.11.4 (M. Bakker, Nero AG): AAC decoding of M4A files in the native app. Code from FAAD2 is copyright (c) Nero AG, www.nero.com | `native/third_party/faad2/` | GPL-2.0-or-later ([COPYING](native/third_party/faad2/COPYING)) |
| shine 3.1.1 (MP3 encoder of the native app's export) | `native/third_party/shine/` | LGPL-2.0-or-later ([COPYING](native/third_party/shine/COPYING)) |
| Signalsmith Stretch and Signalsmith Linear (Geraint Luff): time stretching, and the FFT behind `native/dsp/al_fft.h` | `native/third_party/signalsmith/` | MIT ([LICENSE.txt](native/third_party/signalsmith/signalsmith-linear/LICENSE.txt)) |
| RustFFT bridge | `native/third_party/rustfft_ffi/` | BSD-3-Clause (RustFFT itself MIT or Apache-2.0) |
| Salamander Grand Piano V3 by Alexander Holm (recordings of a Yamaha C5): the Piano's studio grand is measured from them, and its knocks, key, damper and pedal noises are taken from them, shortened and processed | `tools/piano-lab/piano.pnm` | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) |
| Versilian Community Sample Library (Versilian Studios): the Piano's concert grand (Steinway B) and upright (Knight) are measured from its recordings | `tools/piano-lab/piano.pnm` | CC0 1.0 |
| MIT KEMAR dummy-head measurements (Bill Gardner and Keith Martin, MIT Media Lab, 1994, Technical Report 280, "HRTF Measurements of a KEMAR Dummy-Head Microphone"): the Stage's headphone filters are made from them by `tools/stage/make_ears.py` | `native/dsp/al_stage_ears.h` | Copyright 1994 by the MIT Media Lab; "provided without any usage restrictions", the authors ask to be cited |
| Piper (the libratbag project): about 40 of the mouse drawings in Settings > Shortcuts > Mouse tools, recoloured and lit here; the other mice there are our own | `native/app/mice/mice_data.cpp` (made by `tools/native-app/mice/make.py`) | GPL-2.0-or-later; the G604 / G602 drawing CC BY-SA 4.0 |
| USB, Bluetooth and receiver numbers of mice from libratbag, OpenRazer, Solaar and the USB ID list (usb.ids); which mice are in use most, from linux-hardware.org (LsUSB) | `native/app/mice/mice_data.cpp` | MIT; GPL-2.0-or-later; GPL-2.0-or-later; BSD-3-Clause or GPL-2.0-or-later; CC BY 4.0 |
| How a Logitech receiver is asked which mouse it belongs to, after Solaar | `native/app/platform/logi_receiver.cpp` | GPL-2.0-or-later |
| How macro devices talk (Settings > Shortcuts > Macro devices), written anew after: node-elgato-stream-deck, node-loupedeck and node-logitech-mx-creative-console (Julian Waller and contributors), loupedeck (foxxyz), mx-creative-console (Shen Shen), tuxbox (AndyCappDev), ShuttleControlUSB (hopejr), xkeys (SuperFly.tv); mirajazz; opendeck-akp03 and opendeck-akp153 (4ndv) | `native/app/decks/proto.cpp`, `native/app/decks/models.cpp` | MIT; MPL-2.0; GPL-3.0 |
| VST3 SDK (Steinberg) | fetched at build time | MIT |
| CLAP 1.2 plug-in interface headers (Alexandre Bique) | `native/third_party/clap/` | MIT ([LICENSE](native/third_party/clap/LICENSE)) |
| Skia (Google), prebuilt by JetBrains skia-pack, with HarfBuzz, ICU, FreeType, libpng, zlib, expat, libwebp, libjpeg-turbo, wuffs | native app (`native/app/`), fetched at build time (`native/app/skia.lock`) | BSD-3-Clause (Skia, libjpeg-turbo, libwebp); MIT (HarfBuzz, expat); Unicode licence (ICU); FreeType licence (FTL); libpng and zlib licences; Apache-2.0 (wuffs, skia-pack scripts) |
| Inter (Rasmus Andersson) and JetBrains Mono (JetBrains) fonts | native app (`native/app/`), every build: compiled into the program at build time (`tools/native-app/fetch_fonts.sh`) | SIL Open Font License 1.1 (texts ship in the web zip) |
| SDL 3.4 (Sam Lantinga and contributors): window, input, clipboard and file dialogs of the Linux app | native app (`native/app/platform/linux/`), fetched at build time (pinned commit) | zlib |
| AppImage type2-runtime (the AppImage project; with squashfuse, libfuse and zstd), the starter at the front of the Linux AppImage | fetched when the package is made (`tools/native-app/linux/package.sh`, pinned SHA-256) | MIT; BSD-2-Clause (squashfuse); LGPL-2.1 (libfuse); BSD-3-Clause (zstd) |
| Yoga (Meta) | native app (`native/app/`), flexbox layout of the view tree, fetched at build time (pinned commit) | MIT |
| Ubuntu 26.04 packages | the system image (`tools/own-system/`), fetched when it is built | each package's own, in the image under `/usr/share/doc/*/copyright` |
| snd_hda_macbookpro (davidjo) and T1Bridge (Standard Agents) | the system image's drivers for the 2017 MacBook Pro, fetched when they are built (pinned commits, `tools/own-system/versions.env`) | GPL-2.0 (the kernel modules), MIT (T1Bridge's programs) |
| Emscripten runtime (JS glue compiled into the browser build) | browser build of the native app | MIT / University of Illinois NCSA |

Downloaded AI models (stem splitting, Cortex, Synapse, voices) carry the licences named where they are downloaded.

New code added to this repository is GPL-3.0-or-later unless its file says otherwise. A new third-party library must have a
GPLv3-compatible licence (MIT, BSD, zlib, Apache-2.0, MPL-2.0, LGPL, GPL) and gets a line in the table above.
