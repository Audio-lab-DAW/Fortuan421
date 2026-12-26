# AudioLab native lab (task NM1): the first native tests. Not the app.
#   alnative   Core Audio devices and output, and a bit-for-bit port of one of the app's effects (test A)
#   alvst3     a command line VST3 host (test B)
#   AudioLab VST3 test.app   a small window app for the user's Mac (test C, macOS only)
# Configure with -DVST3_SDK_ROOT=/path/to/vst3sdk (Steinberg's VST 3 SDK, MIT licence).
cmake_minimum_required(VERSION 3.25)
if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
endif()
project(audiolab_native_lab LANGUAGES C CXX)
# Everything here must round like JavaScript: no fused multiply-add, no fast-math (review RN5, A6). Targets that
# want the opposite as a control set it themselves (alnative_fused, alrender_fused).
if(MSVC)
  # task NB W1 (421Brain on Windows): clang-cl, LLVM's MSVC-compatible driver (Visual Studio's "ClangCL" toolset). It
  # ignores the GCC spellings below, so the same rule goes through /clang: (checked: plain -ffp-contract=off is dropped
  # and clang-cl would fuse). The 'fused' controls stay unfused on Windows. win_mathfix.h: see the file.
  add_compile_options(/clang:-ffp-contract=off /clang:-fno-fast-math -Wno-unknown-argument -Wno-unused-command-line-argument
    /FI${CMAKE_CURRENT_SOURCE_DIR}/common/win_mathfix.h)
  add_compile_definitions(_USE_MATH_DEFINES NOMINMAX _CRT_SECURE_NO_WARNINGS)
else()
  add_compile_options(-ffp-contract=off -fno-fast-math)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# task NUI1: libthalamus. A program links it WHOLE (al_link_thalamus): the instruments and devices register themselves from static objects that
# nothing names, and a plain archive link would drop them (they would then be 'left out' of every song).
function(al_link_thalamus tgt lib)
  target_link_libraries(${tgt} PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,${lib}>")
endfunction()

# ---- test A: no SDK needed -------------------------------------------------------------------------
if(NOT WIN32)   # task NB W1: Core Audio and the engine's socket; Windows gets them in W1b (pipe, CreateProcess) and W2 (WASAPI)
add_executable(alnative alnative/main.cpp common/coreaudio.cpp)
# The DSP must round exactly like JavaScript: no fused multiply-add, no fast-math.
target_compile_options(alnative PRIVATE -ffp-contract=off)
if(APPLE)
  target_link_libraries(alnative PRIVATE "-framework CoreAudio" "-framework CoreFoundation" objc)
endif()
# The control: the same program with fusing allowed, to show whether the flag matters on this machine.
add_executable(alnative_fused alnative/main.cpp common/coreaudio.cpp)
target_compile_options(alnative_fused PRIVATE -ffp-contract=fast)
if(APPLE)
  target_link_libraries(alnative_fused PRIVATE "-framework CoreAudio" "-framework CoreFoundation" objc)
endif()

# ---- the engine, first part (task NB-N1): owns the audio output, driven by JSON lines -------------------
# task NUI1 (C++ stage 1, 21 Dec 2026): 421Thalamus is the library 'thalamus' (engine/thalamus/, API in thalamus.h); alengine
# is the thin program over it (engine/alengine_main.cpp: the line reader, the parent watch). The native app links 'thalamus'.
add_library(thalamus STATIC engine/thalamus/engine.cpp engine/thalamus/render_fx.cpp common/coreaudio.cpp common/nulldevice.cpp engine/core/devices.cpp)
target_include_directories(thalamus PUBLIC engine/thalamus)
# task NB, the bridge: the engine plays the project with the core's devices and the instruments
target_compile_options(thalamus PRIVATE -ffp-contract=off)
target_link_libraries(thalamus PUBLIC al_jsmath al_fdlibm al_rustfft al_instruments)
if(APPLE)
  target_link_libraries(thalamus PUBLIC "-framework CoreAudio" "-framework CoreFoundation" objc)   # objc: the computer-audio tap (task NGP8)
else()
  target_link_libraries(thalamus PUBLIC pthread)   # the null device stands in for Core Audio (task NB-R2)
endif()
# Linux: the window app plays through ALSA (common/alsa.cpp), the programs above and all the checks on the null device
if(AL_WITH_ALSA)
  find_package(ALSA REQUIRED)
  add_library(thalamus_alsa STATIC engine/thalamus/engine.cpp engine/thalamus/render_fx.cpp common/coreaudio.cpp common/alsa.cpp engine/core/devices.cpp)
  target_include_directories(thalamus_alsa PUBLIC engine/thalamus)
  target_compile_definitions(thalamus_alsa PUBLIC AL_ALSA)
  target_compile_options(thalamus_alsa PRIVATE -ffp-contract=off)
  target_link_libraries(thalamus_alsa PUBLIC al_jsmath al_fdlibm al_rustfft al_instruments pthread dl ALSA::ALSA)
endif()
add_executable(alengine engine/alengine_main.cpp)
target_compile_options(alengine PRIVATE -ffp-contract=off)
al_link_thalamus(alengine thalamus)
# task NUI1: a small program that plays a song through the library in-process (no alengine, no lines on a pipe)
add_executable(thaltest tests/thal_play.cpp)
al_link_thalamus(thaltest thalamus)
# the ring under two real threads (task NB-R1); CI builds it with -fsanitize=thread as well
add_executable(alringstress tests/ring_stress.cpp)
if(NOT APPLE)
  target_link_libraries(alringstress PRIVATE pthread)
endif()
endif()   # NOT WIN32 (task NB W1)
if(WIN32)   # task NB W1b: alengine on Windows with the null device; the sound socket is a named pipe (engine/plat_win.cpp)
# task NB N3 W2: alengine plays through WASAPI (shared mode, common/wasapi.cpp); alengine_null keeps the null device for
# the checks on GitHub's Windows machine (no sound card there)
# task NUI1: two libraries, 'thalamus' (WASAPI) and 'thalamus_null' (the null device); each program is the same thin main
add_library(thalamus STATIC engine/thalamus/engine.cpp engine/thalamus/render_fx.cpp engine/plat_win.cpp common/coreaudio.cpp common/wasapi.cpp engine/core/devices.cpp)
target_include_directories(thalamus PUBLIC engine/thalamus)
target_compile_definitions(thalamus PUBLIC AL_WASAPI)
target_link_libraries(thalamus PUBLIC al_jsmath al_fdlibm al_rustfft al_instruments ole32 avrt)
add_library(thalamus_null STATIC engine/thalamus/engine.cpp engine/thalamus/render_fx.cpp engine/plat_win.cpp common/coreaudio.cpp common/nulldevice.cpp engine/core/devices.cpp)
target_include_directories(thalamus_null PUBLIC engine/thalamus)
target_link_libraries(thalamus_null PUBLIC al_jsmath al_fdlibm al_rustfft al_instruments)
add_executable(alengine engine/alengine_main.cpp)   # plat_win.cpp comes with the library
al_link_thalamus(alengine thalamus)
add_executable(alengine_null engine/alengine_main.cpp)
al_link_thalamus(alengine_null thalamus_null)
add_executable(thaltest tests/thal_play.cpp)   # task NUI1: a song played through the library in-process
al_link_thalamus(thaltest thalamus_null)
endif()

# ---- the engine core (task NB-N3a): ported devices, chains, offline render; no sound card needed ---------
# The browser's maths functions (LLVM libc, header only), so ported devices give the browser's bits everywhere.
add_library(al_jsmath INTERFACE)
target_include_directories(al_jsmath INTERFACE third_party/llvm-libc third_party/llvm-libc/include third_party/signalsmith)   # signalsmith: task CPP stage 3b (Complex warp jobs)
target_compile_definitions(al_jsmath INTERFACE LIBC_NAMESPACE=__llvm_libc_al)
# Chromium's copy of fdlibm (task NB-N3e): the sin, cos and exp its BiquadFilterNode computes coefficients with.
# Always -ffp-contract=off, also in the 'fused' control (it stands for the browser, not for the device code).
add_library(al_fdlibm STATIC third_party/fdlibm/ieee754.cc)
target_compile_options(al_fdlibm PRIVATE -ffp-contract=off)
if(APPLE)
  # Chromium on the Mac runs a biquad with fixed values through Accelerate's vDSP_deq22D; so does the engine there
  target_link_libraries(al_fdlibm PUBLIC "-framework Accelerate")
endif()
# Chromium's FFT (task NB-N3g): since Chromium 158 FFTFrame is the RustFFT crate behind a small Rust wrapper
# (rustfft_ffi.rs). The engine builds that same wrapper and crate version (Cargo.lock) with cargo and links it, so
# the oscillators' tables (and later the convolver and the analyser) are the browser's bits.
find_program(AL_CARGO cargo HINTS $ENV{HOME}/.cargo/bin)
if(NOT AL_CARGO)
  # configuring still works (the test app's targets do not need it); building a target that links al_rustfft fails
  message(WARNING "cargo not found: alrender, albus and alnodes need it (Chromium's FFT, task NB-N3g)")
  set(AL_CARGO cargo)
endif()
find_package(Threads REQUIRED)
set(AL_RUSTFFT_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/rustfft_ffi)
# task CXB (16 Dec 2026): the Intel app cross-built on an Apple Silicon Mac needs the wrapper for x86_64 too (rustup target add x86_64-apple-darwin)
set(AL_RUSTFFT_TARGET_ARG "")
set(AL_RUSTFFT_SUBDIR release)
if(APPLE AND CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64" AND CMAKE_HOST_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
  set(AL_RUSTFFT_TARGET_ARG --target x86_64-apple-darwin)
  set(AL_RUSTFFT_SUBDIR x86_64-apple-darwin/release)
endif()
set(AL_RUSTFFT_LIB ${CMAKE_BINARY_DIR}/cargo/${AL_RUSTFFT_SUBDIR}/${CMAKE_STATIC_LIBRARY_PREFIX}rustfft_ffi${CMAKE_STATIC_LIBRARY_SUFFIX})
add_custom_command(OUTPUT ${AL_RUSTFFT_LIB}
  COMMAND ${CMAKE_COMMAND} -E env MACOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}
          ${AL_CARGO} build --release --locked --quiet ${AL_RUSTFFT_TARGET_ARG} --manifest-path ${AL_RUSTFFT_DIR}/Cargo.toml --target-dir ${CMAKE_BINARY_DIR}/cargo
  DEPENDS ${AL_RUSTFFT_DIR}/src/lib.rs ${AL_RUSTFFT_DIR}/Cargo.toml ${AL_RUSTFFT_DIR}/Cargo.lock
  COMMENT "cargo: Chromium's RustFFT wrapper" VERBATIM)
add_custom_target(al_rustfft_build DEPENDS ${AL_RUSTFFT_LIB})
add_library(al_rustfft STATIC IMPORTED GLOBAL)
set_target_properties(al_rustfft PROPERTIES IMPORTED_LOCATION ${AL_RUSTFFT_LIB})
add_dependencies(al_rustfft al_rustfft_build)
set_property(TARGET al_rustfft APPEND PROPERTY INTERFACE_LINK_LIBRARIES Threads::Threads ${CMAKE_DL_LIBS})
if(WIN32)
  # task NB W1: what Rust's standard library needs from Windows (cargo --print native-static-libs, msvc target)
  set_property(TARGET al_rustfft APPEND PROPERTY INTERFACE_LINK_LIBRARIES kernel32 advapi32 ntdll userenv ws2_32 bcrypt synchronization)
elseif(NOT APPLE)
  set_property(TARGET al_rustfft APPEND PROPERTY INTERFACE_LINK_LIBRARIES m)
endif()
add_executable(alnodes engine/alnodes.cpp)
target_link_libraries(alnodes PRIVATE al_jsmath al_fdlibm al_rustfft)
add_executable(alrender engine/alrender.cpp engine/core/devices.cpp)
target_compile_options(alrender PRIVATE -ffp-contract=off)
target_link_libraries(alrender PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)   # devices.cpp needs Synapse's built-in table (task RV-E1)
add_executable(almathprobe engine/math_probe.cpp)
target_compile_options(almathprobe PRIVATE -ffp-contract=off)
target_link_libraries(almathprobe PRIVATE al_jsmath)
# the control: the system's own maths library instead (shows what the vendored functions change)
add_executable(alrender_sysmath engine/alrender.cpp engine/core/devices.cpp)
target_compile_options(alrender_sysmath PRIVATE -ffp-contract=off)
target_compile_definitions(alrender_sysmath PRIVATE AL_MATH_SYSTEM)
target_link_libraries(alrender_sysmath PRIVATE al_fdlibm al_rustfft al_instruments)
# the control: fusing allowed, to show on each machine whether the rule matters for these devices
add_executable(alrender_fused engine/alrender.cpp engine/core/devices.cpp)
target_compile_options(alrender_fused PRIVATE -ffp-contract=fast)
target_link_libraries(alrender_fused PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
# ---- the mixer (task NB-N3b): tracks, volume, pan and the master as Chromium computes them, whole quanta, offline --
# the mixer's buses with the core's devices: groups, sends, returns, delay compensation, the master's chain (task NB-N3d)
# task NB: the instruments of task NB2 (native/instruments/, its own folder and CMake file) linked into the engine
add_subdirectory(instruments)
add_executable(albus engine/mix/albus.cpp engine/core/devices.cpp)
target_compile_options(albus PRIVATE -ffp-contract=off)
target_link_libraries(albus PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
# the shared DSP toolkit (native/dsp/, task NB, N1): its 'does it work' checks
add_executable(aldspcheck tests/dsp_check.cpp)
# task NB H30: Echo Tape's checks (the research's test signals)
add_executable(aletapecheck tests/echotape_check.cpp)
add_executable(almbcheck tests/mb_check.cpp)
target_link_libraries(almbcheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 38: the Phaser and the Blur (dev_fx2.h)
add_executable(alfx2check tests/fx2_check.cpp)
target_link_libraries(alfx2check PRIVATE al_jsmath al_fdlibm)
# task NB FX run 39: Filter v2 and the Auto Filter (dev_filt.h)
add_executable(alfiltcheck tests/filt_check.cpp)
target_link_libraries(alfiltcheck PRIVATE al_jsmath al_fdlibm)
# Tide and its water (dev_tide.h, water.h)
add_executable(altidecheck tests/tide_check.cpp)
target_link_libraries(altidecheck PRIVATE al_jsmath al_fdlibm)
# task VE3 (the value engine): the parameter table under two reader threads, setNum and the ramp (CI builds it with -fsanitize=thread too)
add_executable(alpvstress tests/pv_stress.cpp)
target_compile_options(alpvstress PRIVATE -ffp-contract=off)
target_link_libraries(alpvstress PRIVATE al_jsmath al_fdlibm)
if(NOT APPLE AND NOT WIN32)
  target_link_libraries(alpvstress PRIVATE pthread)
endif()
# task NB FX run 40: the Hall reverb (dev_hall.h)
add_executable(alhallcheck tests/hall_check.cpp)
target_link_libraries(alhallcheck PRIVATE al_jsmath al_fdlibm)
# the ring the reverbs share (dsp/al_ring.h) and the Space reverb on it (core/dev_reverb.h): docs/reverb-ring.md
add_executable(alringcheck tests/ring_check.cpp)
target_compile_options(alringcheck PRIVATE -ffp-contract=off)
target_link_libraries(alringcheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 41: Fractal (dev_crk.h)
add_executable(alcrkcheck tests/crk_check.cpp)
target_link_libraries(alcrkcheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 43: Saturate and the Drive (dev_sat.h)
add_executable(alsatcheck tests/sat_check.cpp)
target_link_libraries(alsatcheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 44: the Convolution reverb (dev_conv.h)
add_executable(alconvcheck tests/conv_check.cpp)
target_link_libraries(alconvcheck PRIVATE al_jsmath al_fdlibm al_rustfft)
add_dependencies(alconvcheck al_rustfft_build)
# task NB FX run 45: the Resonance Suppressor, Pitch Shifter and Pitch Correction (dev_stft.h)
add_executable(alstftcheck tests/stft_check.cpp)
target_link_libraries(alstftcheck PRIVATE al_jsmath al_fdlibm)
# task NB 1.36: the Vocoder (dev_modulation.h Voc: Chord menu, band report, Band width)
add_executable(alvoccheck tests/voc_check.cpp)
target_link_libraries(alvoccheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 46: the Voice (dev_voice.h)
add_executable(alvoicecheck tests/voice_check.cpp)
target_link_libraries(alvoicecheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 47: the analysis devices (dev_tap.h)
add_executable(altapcheck tests/tap_check.cpp)
target_link_libraries(altapcheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 51: Clouds (dev_cld.h)
add_executable(alcldcheck tests/cld_check.cpp)
target_link_libraries(alcldcheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 53: the Pro EQ's dynamic bands (dev_eq.h)
add_executable(aleqdyncheck tests/eqdyn_check.cpp)
target_link_libraries(aleqdyncheck PRIVATE al_jsmath al_fdlibm)
# the Ducker: the band and the Spectral focus (dev_nb.h)
add_executable(alduckcheck tests/duck_check.cpp)
target_link_libraries(alduckcheck PRIVATE al_jsmath al_fdlibm)
# task NB FX run 54: the Pro EQ's linear-phase mode (dev_eq.h)
add_executable(aleqlincheck tests/eqlin_check.cpp)
target_link_libraries(aleqlincheck PRIVATE al_jsmath al_fdlibm)
# task EQS S1: the Pro EQ's live spectrum (core/eqs_spec.h)
add_executable(aleqspeccheck tests/eqspec_check.cpp)
# task NB 0.84: a device's second output routed to another track (BH2 E3's Hawking 'hout'); nb_aux_check.py in ci_local.sh
add_executable(alauxcheck tests/aux_check.cpp engine/core/devices.cpp)
add_executable(alpathdircheck tests/pathdir_check.cpp)
# the Stage's room (core/dev_stage.h on dsp/al_stage*.h): a placed sound and the room's ring, alone and through the bus graph
add_executable(alstagecheck tests/stage_check.cpp engine/core/devices.cpp)
target_compile_options(alstagecheck PRIVATE -ffp-contract=off)
target_link_libraries(alstagecheck PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
# the note effects (Arpeggiator, MIDI Toolkit, Bouncy Notes): core/dev_midifx.h through the bus graph
add_executable(alnotefxcheck tests/notefx_check.cpp engine/core/devices.cpp)
target_compile_options(alnotefxcheck PRIVATE -ffp-contract=off)
target_link_libraries(alnotefxcheck PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
# the sound rules for new devices, one table (tools/native-lab/sound_gate.cpp); built only when asked for
add_executable(sound_gate EXCLUDE_FROM_ALL ../tools/native-lab/sound_gate.cpp engine/core/devices.cpp)
target_include_directories(sound_gate PRIVATE engine/core)
target_compile_options(sound_gate PRIVATE -ffp-contract=off)
target_link_libraries(sound_gate PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
# Psy Bass's roll through the bus graph
add_executable(alrollcheck tests/roll_check.cpp engine/core/devices.cpp)
target_compile_options(alrollcheck PRIVATE -ffp-contract=off)
target_link_libraries(alrollcheck PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
add_executable(alajob tests/ajob_check.cpp)   # task CPP: one job from the command line (ajob_same_check.js)
target_link_libraries(alajob PRIVATE al_jsmath)
target_compile_options(alauxcheck PRIVATE -ffp-contract=off)
target_link_libraries(alauxcheck PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
target_link_libraries(aleqspeccheck PRIVATE al_jsmath al_fdlibm)
target_link_libraries(aletapecheck PRIVATE al_jsmath al_fdlibm)

# the project document and its edit protocol (task NB-R7): the state the engine will own
add_executable(aldoc engine/doc/aldoc.cpp)   # task NB W1b: Windows saves with FlushFileBuffers and MoveFileEx (doc.h)

add_executable(almix engine/mix/almix.cpp)
target_compile_options(almix PRIVATE -ffp-contract=off)   # the same bits as JavaScript and Chromium: no fused multiply-add
target_link_libraries(almix PRIVATE al_fdlibm)   # the pan gains: fdlibm, as stereo_panner.cc

# ---- tests B and C: need the VST 3 SDK ---------------------------------------------------------------
if(VST3_SDK_ROOT)   # task NB N3 W4: also on Windows (module_win32, the scanner child through CreateProcess)
  if(APPLE)
    enable_language(OBJC OBJCXX)
  endif()
  set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
  if(NOT DEFINED AL_SDK_EXAMPLES)
    set(AL_SDK_EXAMPLES ON)
  endif()
  set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES ${AL_SDK_EXAMPLES} CACHE BOOL "" FORCE)
  if(NOT APPLE)
    set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "" FORCE)
  endif()
  set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
  add_subdirectory(${VST3_SDK_ROOT} vst3sdk EXCLUDE_FROM_ALL)

  set(AL_HOST_SOURCES
    host/vst3_format.cpp
    host/clap_format.cpp   # CLAP headers: third_party/clap (MIT)
    host/scan.cpp
    host/diag.cpp
    ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/plugprovider.cpp
    ${VST3_SDK_ROOT}/public.sdk/source/vst/vstpresetfile.cpp
  ${VST3_SDK_ROOT}/public.sdk/source/common/memorystream.cpp
  )
  if(APPLE)
    list(APPEND AL_HOST_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module_mac.mm)
    set_source_files_properties(${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module_mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    list(APPEND AL_HOST_SOURCES host/au_format.mm)   # Audio Units
    set_source_files_properties(host/au_format.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  elseif(WIN32)   # task NB N3 W4
    list(APPEND AL_HOST_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module_win32.cpp host/proc_win.cpp)
  else()
    list(APPEND AL_HOST_SOURCES ${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/module_linux.cpp host/run_loop.cpp)
  endif()
  add_library(alhost STATIC ${AL_HOST_SOURCES})
  target_include_directories(alhost PUBLIC ${VST3_SDK_ROOT})
  target_link_libraries(alhost PUBLIC sdk_hosting)
  if(APPLE)
    target_link_libraries(alhost PUBLIC "-framework CoreFoundation" "-framework Foundation" "-framework Cocoa" "-framework AudioToolbox" "-framework AVFoundation" "-framework CoreAudioKit")
  elseif(WIN32)   # task NB N3 W4: module_win32 finds the user's folders through the shell
    target_link_libraries(alhost PUBLIC shell32 ole32)
  else()
    target_link_libraries(alhost PUBLIC dl pthread)
  endif()

  # task NL5: a test instrument that only sounds when the host gives its controller the processor's state and delivers
  # the controller's messages from a loader thread (as we suspect Phase Plant and Pigments need). Built only for the tests.
  if(AL_SDK_EXAMPLES)
    add_subdirectory(testapp/strictsynth)
    add_subdirectory(testapp/claptest)
  endif()

  if(NOT WIN32)   # task NB N3 W4: the command line host stays a Mac and Linux tool
  add_executable(alvst3 host/cli.cpp)
  target_link_libraries(alvst3 PRIVATE alhost)
  endif()

  # task NB, N4: VST3 in the app. alengine hosts plug-ins when the SDK is there (engine/plug/vst3_nodes.cpp); without it
  # the engine builds as before and a project's plug-ins are named as left out.
  # (task NUI1: the plug-in host is part of the library 'thalamus', so alengine and the native app both host plug-ins)
  target_sources(thalamus PRIVATE engine/plug/vst3_nodes.cpp engine/plug/ara_link.cpp engine/plug/plug_snap.cpp)   # ara_link: task ARA stage 2
  target_compile_definitions(thalamus PRIVATE AL_WITH_VST3)
  target_link_libraries(thalamus PUBLIC alhost)
  if(WIN32)   # task NB N3 W4: the null-device engine the Windows checks run hosts plug-ins too (windows come in W4 part 2)
    target_sources(thalamus_null PRIVATE engine/plug/vst3_nodes.cpp engine/plug/ara_link.cpp engine/plug/plug_ui_other.cpp engine/plug/plug_snap.cpp engine/plug/plug_snap_win.cpp)
    target_compile_definitions(thalamus_null PRIVATE AL_WITH_VST3)
    target_link_libraries(thalamus_null PUBLIC alhost user32 gdi32)
  endif()
  # task NB, VST3 part 3: the plug-ins' own windows (the main thread runs the window loop on the Mac)
  if(APPLE)
    target_sources(thalamus PRIVATE engine/plug/plug_ui_mac.mm engine/plug/plug_snap_mac.mm)
    set_source_files_properties(engine/plug/plug_ui_mac.mm engine/plug/plug_snap_mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    target_link_libraries(thalamus PUBLIC "-framework Cocoa" "-framework QuartzCore" "-weak_framework ScreenCaptureKit")   # QuartzCore: the mask that cuts the app's menus out of a panel; ScreenCaptureKit: plug_snap_mac.mm, weak (14.4)
  elseif(WIN32)   # task NB N3 W4 part 2: the plug-ins' windows on Windows (the main thread runs the window loop)
    target_sources(thalamus PRIVATE engine/plug/plug_ui_win.cpp engine/plug/plug_snap_win.cpp)
    target_link_libraries(thalamus PUBLIC ole32 user32 gdi32)
  else()
    target_sources(thalamus PRIVATE engine/plug/plug_ui_other.cpp)
    if(AL_WITH_ALSA)
      target_sources(thalamus_alsa PRIVATE engine/plug/vst3_nodes.cpp engine/plug/ara_link.cpp engine/plug/plug_snap.cpp engine/plug/plug_ui_x11.cpp)
      target_compile_definitions(thalamus_alsa PRIVATE AL_WITH_VST3)
      target_link_libraries(thalamus_alsa PUBLIC alhost X11 Xext)
    endif()
  endif()

  if(APPLE)
    set(APPNAME "AudioLab VST3 test")
    add_executable(alvst3app MACOSX_BUNDLE testapp/main.mm common/coreaudio.cpp)
    set_source_files_properties(testapp/main.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    set_target_properties(alvst3app PROPERTIES
      OUTPUT_NAME "${APPNAME}"
      MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/testapp/Info.plist)
    target_link_libraries(alvst3app PRIVATE alhost "-framework Cocoa" "-framework CoreAudio" "-framework CoreFoundation")
  endif()
endif()
# task NB 1.21 (perf row 34): API-39's idle-cost tool (every effect at its defaults: cost after the tail); nb_tailsleep_check.py in ci_local.sh
add_executable(api_fx_idle_cost ${CMAKE_CURRENT_SOURCE_DIR}/../tools/native-lab/api_fx_idle_cost.cpp engine/core/devices.cpp)
target_include_directories(api_fx_idle_cost PRIVATE engine/core)
target_compile_options(api_fx_idle_cost PRIVATE -ffp-contract=off)
target_link_libraries(api_fx_idle_cost PRIVATE al_jsmath al_fdlibm al_rustfft al_instruments)
# task NUI stage 2: the song model for the native app (native/model/, docs/native-ui/song-model.md); doc.h stays as it is
# miniz (MIT, native/third_party/miniz): raw deflate for the .421 file; only its deflate, inflate and CRC parts are used
add_library(fortuan_model STATIC model/deflate.cpp third_party/miniz/miniz.c)
target_include_directories(fortuan_model PUBLIC model)
target_compile_definitions(fortuan_model PUBLIC MINIZ_NO_ARCHIVE_APIS MINIZ_NO_ZLIB_COMPATIBLE_NAMES MINIZ_NO_STDIO MINIZ_NO_TIME)
add_executable(almodel model/tools/almodel.cpp)
target_link_libraries(almodel PRIVATE fortuan_model)
