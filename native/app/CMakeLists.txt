# Fortuan Native (task NUI stage 3): the native C++ app with Skia. Its own CMake project, separate from the engine lab
# (native/CMakeLists.txt) so a broken preview never touches alengine or the Electron app's builds.
#   tools/native-app/fetch_skia.sh <platform> <dir>       -> prints SKIA_DIR
#   cmake -S native/app -B build-app -DSKIA_DIR=<that dir> [-DCMAKE_OSX_ARCHITECTURES=arm64|x86_64]
#   cmake --build build-app --target fortuan_native fortuan_native_headless
# Targets: fn_core (platform-free app core), fortuan_native (the window app: "Fortuan Native.app" on Mac,
# "Fortuan Native.exe" on Windows), fortuan_native_headless (CPU raster + PNGs + checks; ctest runs it).
cmake_minimum_required(VERSION 3.25)
if(NOT DEFINED CMAKE_OSX_DEPLOYMENT_TARGET)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")
endif()
if(WIN32)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")   # skia-pack's .lib files are built with /MT (libcmt)
  set(SMTG_USE_STATIC_CRT ON CACHE BOOL "" FORCE)    # stage 13: the VST3 SDK (in the engine lab) the same (/MT)
endif()
project(fortuan_native VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE AND NOT EMSCRIPTEN)
  enable_language(OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(WIN32)
  add_compile_definitions(_USE_MATH_DEFINES)   # M_PI
endif()
set(CMAKE_OBJCXX_STANDARD 20)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(SKIA_DIR "" CACHE PATH "Unpacked prebuilt Skia (tools/native-app/fetch_skia.sh)")
if(NOT EXISTS "${SKIA_DIR}/include/core/SkCanvas.h")
  message(FATAL_ERROR "SKIA_DIR does not point at a prebuilt Skia; run tools/native-app/fetch_skia.sh first")
endif()
include(cmake/Skia.cmake)

# ---- Yoga (MIT): flexbox layout for the view tree, pinned by commit; compiled here with our flags --------------
include(FetchContent)
set(FN_YOGA_DIR "" CACHE PATH "A Yoga checkout to use instead of fetching (offline builds)")
if(FN_YOGA_DIR)
  set(_yoga "${FN_YOGA_DIR}")
else()
  FetchContent_Declare(yoga GIT_REPOSITORY https://github.com/facebook/yoga.git
    GIT_TAG 042f5013152eb81c1552dec945b88f7b95ca350f   # v3.2.1
    GIT_SHALLOW FALSE SOURCE_SUBDIR _none_)            # sources only: its own CMake adds -Werror and tests
  FetchContent_MakeAvailable(yoga)
  set(_yoga "${yoga_SOURCE_DIR}")
endif()
file(GLOB_RECURSE _yoga_src "${_yoga}/yoga/*.cpp")
add_library(fn_yoga STATIC ${_yoga_src})
target_include_directories(fn_yoga PUBLIC "${_yoga}")
if(NOT MSVC AND NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_compile_options(fn_yoga PRIVATE -fno-rtti -w)
endif()
if(EMSCRIPTEN)
  target_compile_options(fn_yoga PRIVATE -fno-exceptions)  # the WASM build links without exception support
endif()

# ---- resources compiled in: the page's fonts (Inter, JetBrains Mono) and theme files --------------------------
include(cmake/Embed.cmake)
if(NOT FN_FONT_DIR)
  execute_process(COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/native-app/fetch_fonts.sh" "${CMAKE_BINARY_DIR}/_fonts"
    OUTPUT_VARIABLE _fd OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE _fr)
  if(_fr EQUAL 0)
    set(_fontdir "${_fd}")
  else()
    message(WARNING "fonts could not be fetched: the app falls back to system fonts")
  endif()
else()
  set(_fontdir "${FN_FONT_DIR}")
endif()
set(_embed)
foreach(f Inter-Regular.ttf Inter-SemiBold.ttf Inter-Bold.ttf JetBrainsMono-Regular.ttf)
  list(APPEND _embed "fonts/${f}" "${_fontdir}/${f}")
endforeach()
list(APPEND _embed "notes/update-notes.txt" "${CMAKE_CURRENT_SOURCE_DIR}/res/update-notes.txt")  # task NGP: What is new
list(APPEND _embed "plugins/plug_catalog.txt" "${CMAKE_CURRENT_SOURCE_DIR}/plugins/plug_catalog.txt")  # well-known plug-ins and what they do (devices/plug_marks.h)
list(APPEND _embed "devices/catalog.json" "${CMAKE_CURRENT_SOURCE_DIR}/devices/catalog.json")  # stage 9 device catalog
list(APPEND _embed "devices/inst_presets.json" "${CMAKE_CURRENT_SOURCE_DIR}/devices/inst_presets.json")  # the instruments' presets and start values
list(APPEND _embed "devices/casts.json" "${CMAKE_CURRENT_SOURCE_DIR}/devices/casts.json")  # the recorded sounds that come with Ballistic (devices/cast_sounds.cpp)
# similar sounds: what the app's own presets and drum sounds sound like (made by fortuan_native_similar_test --prints)
list(APPEND _embed "similar/prints.json" "${CMAKE_CURRENT_SOURCE_DIR}/similar/prints.json")
# the splash: the hieroglyph wall in its three lights (frame/wall.h; made by tools/native-app/splash-wall)
foreach(_n torch lamp signs)
  list(APPEND _embed "art/wall-${_n}.jpg" "${CMAKE_CURRENT_SOURCE_DIR}/res/splash/wall-${_n}.jpg")
endforeach()
# the wireframe axolotl of the Settings card, the About window and the assistant (frame/axolotl.cpp; tools/native-app/axolotl/pack_axolotl.py)
list(APPEND _embed "art/axolotl.mesh" "${CMAKE_CURRENT_SOURCE_DIR}/res/axolotl.mesh")
fn_embed("${CMAKE_BINARY_DIR}/fn_resources.cpp" ${_embed})

# ---- the song model (stage 2, native/model/: header-only + miniz) and dr_flac (public domain / MIT-0) for .421 audio --
add_library(fn_model STATIC ../model/deflate.cpp ../third_party/miniz/miniz.c)
target_include_directories(fn_model PUBLIC ../model ../third_party)
target_link_libraries(fn_model PRIVATE fn_skia)   # the same C++ flags (Linux: old std::string ABI, no RTTI)
target_compile_definitions(fn_model PUBLIC MINIZ_NO_ARCHIVE_APIS MINIZ_NO_ZLIB_COMPATIBLE_NAMES MINIZ_NO_STDIO MINIZ_NO_TIME)
if(NOT MSVC AND NOT CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_compile_options(fn_model PRIVATE -w)
endif()

# ---- the platform-free core --------------------------------------------------------------------------------
add_library(fn_core STATIC
  core/app_core.cpp core/menu_bar.cpp core/app_settings.cpp core/shader_cache.cpp core/comfort.cpp core/song_keep.cpp core/save_ask.cpp core/plug_keep.cpp core/ara_keep.cpp core/song_tabs.cpp core/set_list.cpp core/set_window.cpp core/live_setup.cpp core/live_takes.cpp core/no_song.cpp core/window_top.cpp platform/window_place.cpp core/song_versions.cpp core/song_windows.cpp core/templates.cpp core/track_presets.cpp core/library.cpp core/hud.cpp core/test_scene.cpp core/text.cpp platform/fontmgr.cpp
  core/sound_page.cpp
  core/preset_sounds.cpp
  core/device_profiles.cpp
  core/ui/view.cpp core/ui/again.cpp core/ui/widgets.cpp core/ui/type_value.cpp core/ui/dial_ruler.cpp core/ui/glass_windows.cpp core/ui/win_tab.cpp core/ui/menu_icons.cpp core/ui/face_button.cpp core/ui/live_sign.cpp core/ui/theme.cpp core/ui/theme_maker.cpp
  frame/json.cpp frame/store.cpp frame/commands.cpp frame/settings.cpp frame/settings_look.cpp frame/settings_layout.cpp frame/settings_pics.cpp frame/settings_visual.cpp frame/settings_mixer.cpp frame/settings_schema.cpp frame/perf.cpp
  frame/settings_backup.cpp frame/settings_tools.cpp
  frame/updater.cpp frame/panels.cpp frame/notices.cpp frame/frame.cpp frame/splash.cpp frame/wall.cpp frame/axolotl.cpp frame/about.cpp frame/relaunch.cpp
  frame/update_install.cpp core/app_update.cpp
  frame/time_machine.cpp
  core/ui/materials.cpp
  song/song.cpp song/tempo.cpp song/edit.cpp song/env_layers.cpp song/auto_colours.cpp song/notes.cpp song/clip_versions.cpp song/ses.cpp song/launcher.cpp song/engine.cpp song/measure.cpp arrange/arrange.cpp arrange/arrange_edit.cpp arrange/knob_turn.cpp arrange/lane_hand.cpp arrange/lane_box.cpp arrange/lane_trim.cpp arrange/lane_list.cpp arrange/auto_menus.cpp arrange/arrange_clips.cpp arrange/map_box.cpp arrange/hands.cpp arrange/clip_tabs.cpp arrange/clip_name.cpp arrange/clip_info.cpp arrange/clip_groove.cpp arrange/track_drag.cpp arrange/many_tracks.cpp clips/clips.cpp arrange/auto_editor.cpp arrange/auto_room.cpp arrange/auto_tile.cpp arrange/auto_bend.cpp arrange/auto_shapes.cpp arrange/shapes_window.cpp arrange/silence.cpp arrange/clip_bar.cpp arrange/tempo_row.cpp arrange/warp_bar.cpp arrange/warp_bar_draw.cpp arrange/frame_bars.cpp arrange/live_icons.cpp arrange/live_moves.cpp arrange/settings_mark.cpp arrange/fortuan_logo.cpp arrange/loudness.cpp arrange/float_glass.cpp arrange/bar_menus.cpp mixer/mixer.cpp mixer/mixer_tools.cpp
  arrange/tools.cpp arrange/mouse_tools.cpp arrange/quick.cpp
  arrange/master_pop.cpp arrange/metro_pop.cpp arrange/tutorial.cpp
  song/live.cpp song/parts.cpp song/live_play.cpp song/live_log.cpp song/live_take.cpp song/env_loop.cpp arrange/song_edge.cpp arrange/clip_look.cpp arrange/live_page.cpp arrange/takes.cpp arrange/take_lanes.cpp arrange/note_art.cpp clips/slot_rec.cpp clips/slot_menu.cpp
  song/track_ops.cpp song/split_pan.cpp arrange/split_pan.cpp arrange/master_map.cpp arrange/map_peek.cpp arrange/map_docks.cpp arrange/song_overview.cpp arrange/hdr_layout.cpp arrange/hdr_window.cpp
  mixer/fader_looks.cpp mixer/levels.cpp mixer/impact.cpp mixer/console.cpp mixer/cables.cpp mixer/mixer_look.cpp mixer/mixer_menu.cpp
  arrange/song_grid.cpp arrange/measure.cpp
  core/ui/pic_colors.cpp mixer/pic_view.cpp mixer/pic_menu.cpp mixer/compare.cpp mixer/open_strip.cpp mixer/focus.cpp mixer/pan_screen.cpp mixer/row.cpp
  mixer/stage.cpp mixer/stage_panel.cpp mixer/stage_song.cpp
  arrange/analyser.cpp arrange/tempo_orbit.cpp
  arrange/throw.cpp
  arrange/visualizer.cpp
  arrange/controls.cpp
  arrange/bar_plan.cpp
  arrange/bar_move.cpp arrange/bar_pics.cpp
  arrange/mini_mixer.cpp arrange/bar_buttons.cpp arrange/bar_extras.cpp arrange/bar_parts.cpp arrange/bar_place.cpp
  song/song.cpp song/edit.cpp song/engine.cpp arrange/arrange.cpp arrange/arrange_edit.cpp arrange/knob_turn.cpp
  ctl/hub.cpp ctl/maps.cpp ctl/follow.cpp ctl/templates.cpp ctl/mackie.cpp ctl/grid.cpp ctl/learn_view.cpp ctl/ctl_panel.cpp ctl/push1.cpp ctl/arp.cpp ctl/push_view.cpp ctl/controllers.cpp ctl/song_model.cpp
  files/early.cpp arrange/early_sound.cpp devices/difference.cpp devices/corner.cpp devices/catalog.cpp devices/main_dials.cpp devices/dice.cpp devices/dice_window.cpp devices/melt_places.cpp devices/pictures.cpp devices/emblems.cpp devices/fx_cards.cpp devices/panel.cpp devices/add_sketch.cpp devices/preset_wheel.cpp devices/eq.cpp devices/eq_panel.cpp devices/remotes.cpp devices/dev_mods.cpp devices/duck.cpp devices/browser.cpp devices/browser_list.cpp devices/browse_look.cpp devices/browser_columns.cpp devices/browser_preview.cpp devices/overview_plan.cpp devices/tags.cpp
  song/devices_edit.cpp song/fx_groups.cpp song/double_clip.cpp song/join.cpp song/knobs.cpp song/pad_slide.cpp song/plugs.cpp devices/song_link.cpp devices/note_lengths.cpp devices/own_presets.cpp devices/macros.cpp arrange/macro_turn.cpp devices/track_pick.cpp devices/dock.cpp devices/dock_groups.cpp devices/mods.cpp devices/track_strip.cpp  # stage 9 part 2
  devices/family.cpp devices/drag.cpp devices/quick_add.cpp devices/sketch_picker.cpp  # task W2-A
  devices/design.cpp devices/fx_pics.cpp devices/fx_pics2.cpp devices/fx_pics3.cpp devices/fx_pics4.cpp devices/fx_pics5.cpp devices/fx_pics6.cpp devices/fx_pics7.cpp devices/fx_pics8.cpp devices/fx_pics9.cpp devices/fx_pics10.cpp devices/gauge.cpp devices/choice_strip.cpp devices/vol_shape.cpp devices/pic_tools.cpp  # the redesigned devices
  devices/fx_pics_abac.cpp devices/fx_pics_colib.cpp devices/fx_pics_bsig.cpp devices/fx_pics_pcard.cpp  # creative devices, group Time
  devices/fx_pics_play.cpp devices/fx_pics_own.cpp  # creative devices, the notes
  devices/fx_pics_tala.cpp devices/fx_pics_chim.cpp devices/fx_pics_dune.cpp  # creative devices, group Spectrum
  devices/fx_pics_ceiba.cpp devices/fx_pics_obsid.cpp devices/fx_pics_serp.cpp rest/serpent.cpp  # group Ringing and feedback
  devices/inst_pics.cpp devices/inst_pics2.cpp devices/drum_pads.cpp devices/inst_sound.cpp devices/inst_sound_psy.cpp devices/inst_sound_wt.cpp devices/inst_sound_ball.cpp
  devices/inst_pics3.cpp devices/inst_pics4.cpp devices/inst_pics5.cpp devices/inst_pics6.cpp devices/inst_pics7.cpp devices/inst_pics8.cpp devices/inst_pics9.cpp devices/inst_pics_meldo.cpp devices/inst_pics_etrum.cpp devices/wave_stack.cpp devices/mouth_kit.cpp devices/inst_sound_emit.cpp devices/inst_sound_grain.cpp devices/inst_sound_echo.cpp devices/inst_sound_sing.cpp devices/inst_sound_field.cpp devices/inst_sound_topo.cpp
  devices/grid_patch.cpp devices/grid_view.cpp
  ctl/push1_sets.cpp ctl/push1_cues.cpp ctl/push1_chords.cpp ctl/push1_live.cpp ctl/push1_second.cpp
  ctl/push_light.cpp ctl/push_pics.cpp ctl/push_help.cpp ctl/push_learn.cpp
  ctl/push_map.cpp ctl/push_editor.cpp
  ctl/push_list.cpp ctl/focus_box.cpp
  arrange/audio_bar.cpp
  arrange/map_wave.cpp arrange/map_panel.cpp arrange/map_looks.cpp arrange/map_song.cpp
  arrange/playhead.cpp arrange/playhead_live.cpp frame/settings_playhead.cpp frame/settings_mouse.cpp frame/settings_keys.cpp platform/logi_receiver.cpp decks/models.cpp decks/proto.cpp decks/link.cpp decks/actions.cpp decks/draw.cpp decks/decks.cpp frame/settings_decks.cpp frame/keyboard_pic.cpp frame/pick_list.cpp mice/mice.cpp mice/mice_data.cpp frame/settings_theme.cpp frame/settings_glass.cpp
  song/vector_map.cpp devices/vector_map.cpp
  song/sigil.cpp song/weather.cpp song/web.cpp song/morph.cpp song/mod_dials.cpp devices/sigil.cpp devices/weather.cpp devices/web.cpp devices/morph.cpp devices/mods_move.cpp song/tide_mod.cpp devices/tide_mod.cpp devices/mods_tide.cpp
  devices/pic_controls.cpp
  devices/wave_table.cpp devices/cast.cpp devices/cast_sounds.cpp devices/train_box.cpp core/app_train.cpp
  devices/heard.cpp
  plugins/plugins.cpp
  plugins/settings_page.cpp
  plugins/faces.cpp
  plugins/pics.cpp plugins/pic_keeper.cpp plugins/preset_files.cpp plugins/preset_keeper.cpp devices/plug_presets.cpp plugins/logo_net.cpp devices/plug_pics.cpp devices/plug_marks.cpp
  devices/plug_face.cpp
  plugins/ara_host.cpp
  bench/b1.cpp
  pianoroll/note_ops.cpp pianoroll/midi_file.cpp pianoroll/piano_roll.cpp pianoroll/quantize_window.cpp pianoroll/quant_edit.cpp
  pianoroll/extras.cpp pianoroll/piano_roll_more.cpp pianoroll/in_clip.cpp pianoroll/window_host.cpp pianoroll/tools.cpp
  pianoroll/note_moves.cpp pianoroll/moves_window.cpp pianoroll/moves_canvas.cpp
  pianoroll/several_clips.cpp pianoroll/quiet_tools.cpp pianoroll/note_snap.cpp pianoroll/wave_ghost.cpp pianoroll/canvas_look.cpp pianoroll/note_calm.cpp pianoroll/canvas_glide.cpp pianoroll/glide.cpp pianoroll/drum_rows.cpp pianoroll/canvas_drums.cpp pianoroll/canvas_lane.cpp pianoroll/feel.cpp pianoroll/feel_windows.cpp pianoroll/note_bars.cpp pianoroll/note_boxes.cpp pianoroll/select_box.cpp pianoroll/pick_notes.cpp pianoroll/sing.cpp pianoroll/sing_window.cpp pianoroll/chord_lane.cpp pianoroll/chord_window.cpp keyboard/key_piano.cpp keyboard/genie.cpp keyboard/mini_push.cpp
  ai/net.cpp ai/audio.cpp ai/onnx.cpp ai/models.cpp ai/child.cpp ai/train.cpp ai/stems.cpp ai/voice.cpp ai/listen.cpp ai/mix.cpp ai/assistant.cpp ai/generate.cpp
  ai/gen_maker.cpp ai/generate_window.cpp
  ai/skills.cpp ai/screens.cpp ai/ai.cpp
  ai/rx.cpp ai/song_edit.cpp ai/studio.cpp ai/measure.cpp ai/ear.cpp ai/moves.cpp ai/skills_listen.cpp ai/skills_checks.cpp ai/skills_fixit.cpp ai/skills_mix.cpp ai/skills_arrange.cpp ai/skills_write.cpp
  "${CMAKE_BINARY_DIR}/fn_resources.cpp")
# stage 15 (ai/): the platform's network + key store, ONNX Runtime's C API header (the library itself is downloaded on first
# use), the engine's listening maths (native/engine/jobs/aj_listen.h over al::js maths)
if(APPLE AND NOT EMSCRIPTEN)
  target_sources(fn_core PRIVATE ai/net_mac.mm plugins/icon_mac.mm)
  set_source_files_properties(ai/net_mac.mm plugins/icon_mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  target_link_libraries(fn_core PUBLIC "-framework AppKit" "-framework AudioToolbox")
  target_link_libraries(fn_core PUBLIC "-framework Foundation" "-framework Security")
elseif(WIN32)
  target_sources(fn_core PRIVATE ai/net_win.cpp)
  target_link_libraries(fn_core PUBLIC winhttp advapi32)
else()
  target_sources(fn_core PRIVATE ai/net_none.cpp)
endif()
target_include_directories(fn_core PRIVATE ../third_party ../third_party/llvm-libc ../third_party/llvm-libc/include)
target_compile_definitions(fn_core PRIVATE LIBC_NAMESPACE=__llvm_libc_al)
target_link_libraries(fn_core PUBLIC ${CMAKE_DL_LIBS})
# task NGP spectral: repair devices + spectral editor of audio clips (native/app/spectral/)
target_sources(fn_core PRIVATE spectral/dsp.cpp spectral/repair.cpp spectral/edits.cpp spectral/view.cpp spectral/song_model.cpp)
# task NGP (midiwin): Capture and Chord Match
target_sources(fn_core PRIVATE midiwin/capture.cpp midiwin/pulse.cpp midiwin/chordmatch.cpp midiwin/chord_zones.cpp midiwin/sinks.cpp midiwin/midiwin.cpp midiwin/sound.cpp midiwin/windows.cpp midiwin/chord_sets_page.cpp midiwin/capture_window.cpp)
# task NGP samples: sample library (listening via the engine's aj_listen.h over al::js maths), clip log, their screens
target_sources(fn_core PRIVATE samples/library.cpp samples/cliplog.cpp samples/views.cpp samples/install.cpp)
# typed search that finds samples by how they sound (docs/native-ui/sound-search.md)
target_sources(fn_core PRIVATE samples/sound_math.cpp samples/sound_model.cpp samples/sound_search.cpp)
# the Browser's Files tab: the computer's folders, and songs that fold open into their tracks
target_sources(fn_core PRIVATE places/scan.cpp places/files_page.cpp core/app_places.cpp arrange/stash_page.cpp core/app_stash.cpp)
# the Browser's Splice tab: Splice's own connection, the page, the sign-in's way back
target_sources(fn_core PRIVATE splice/client.cpp splice/loopback.cpp splice/page.cpp core/app_splice.cpp)
# the tempo follows a recording, a second voice lined up with the lead (docs/native-ui/tempo-lineup.md)
target_sources(fn_core PRIVATE timing/frames.cpp timing/beats.cpp timing/auto_warp.cpp timing/lineup.cpp timing/timing_util.cpp timing/follow_window.cpp timing/lineup_window.cpp song/tempo_follow.cpp)
# similar sounds (Ilja, 24 Dec 2026): swap a drum pad, a kit, a preset, a sample or a clip for one that sounds alike
target_sources(fn_core PRIVATE similar/prints.cpp similar/sounds.cpp similar/listener.cpp similar/swap.cpp similar/install.cpp)
set_source_files_properties(samples/library.cpp timing/beats.cpp timing/auto_warp.cpp PROPERTIES INCLUDE_DIRECTORIES
  "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/llvm-libc;${CMAKE_CURRENT_SOURCE_DIR}/../third_party/llvm-libc/include"
  COMPILE_DEFINITIONS "LIBC_NAMESPACE=__llvm_libc_al")
# stage 16: files, export, recording (own line so other stages' source lists do not collide)
target_sources(fn_core PRIVATE files/audio.cpp files/files.cpp files/note_rec.cpp files/record.cpp files/live_rec.cpp files/slot_sound.cpp files/song_picture.cpp files/sound_keep.cpp files/voice_in.cpp)
target_sources(fn_core PRIVATE files/ogg.cpp files/m4a.cpp)
# shine 3.1.1 (LGPL-2.0-or-later, native/third_party/shine): the MP3 encoder of the export
file(GLOB _shine_src ../third_party/shine/*.c)
add_library(fn_shine STATIC ${_shine_src})
target_include_directories(fn_shine PUBLIC ../third_party/shine)
if(NOT MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_compile_options(fn_shine PRIVATE -w)
endif()
target_link_libraries(fn_core PUBLIC fn_shine)
# FAAD2 2.11.4 (GPL-2.0-or-later, native/third_party/faad2): AAC sound of M4A files
file(GLOB _faad_src ../third_party/faad2/libfaad/*.c)
add_library(fn_faad STATIC ${_faad_src})
target_include_directories(fn_faad PUBLIC ../third_party/faad2/include PRIVATE ../third_party/faad2/libfaad)
target_compile_definitions(fn_faad PRIVATE HAVE_INTTYPES_H=1 HAVE_MEMCPY=1 HAVE_STRING_H=1 HAVE_LRINTF=1 PACKAGE_VERSION="2.11.4")
if(NOT MSVC AND NOT CMAKE_C_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  target_compile_options(fn_faad PRIVATE -w)
endif()
target_link_libraries(fn_core PRIVATE fn_faad)
# MIDI (stage 12): Core MIDI on Mac, WinMM on Windows, none elsewhere (tests use ctl::VirtualMidi)
if(APPLE AND NOT EMSCRIPTEN)
  target_sources(fn_core PRIVATE platform/mac/midi_mac.cpp platform/mac/input_devices_mac.cpp platform/mac/deck_io_mac.cpp)
  target_link_libraries(fn_core PUBLIC "-framework CoreMIDI" "-framework CoreFoundation" "-framework IOKit" "-framework Carbon")
elseif(WIN32)
  target_sources(fn_core PRIVATE platform/win/midi_win.cpp platform/win/input_devices_win.cpp platform/win/deck_io_win.cpp)
  target_link_libraries(fn_core PUBLIC winmm hid cfgmgr32)
else()
  target_sources(fn_core PRIVATE ctl/midi_none.cpp decks/deck_io_none.cpp)
endif()
# task SPN: the version Fortuan shows (splash, About, Settings card): -DFN_DAW_VERSION=..., else native/app/res/daw-version.txt
# (task NUI16: the web app's desktop/app-version-dev.json is gone; res/daw-version.txt carries its last number on)
set(FN_DAW_VERSION "" CACHE STRING "the version the app shows (empty = native/app/res/daw-version.txt)")
set(_dawv "${FN_DAW_VERSION}")
if(NOT _dawv AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/res/daw-version.txt")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/daw-version.txt")
  file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/res/daw-version.txt" _dawv LIMIT_COUNT 1)
endif()
if(NOT _dawv)
  set(_dawv "${PROJECT_VERSION}")
endif()
# the CI run number (build N in the release name), shown in the window title and the Mac bundle version; empty = local build
set(FN_BUILD_NUMBER "$ENV{GITHUB_RUN_NUMBER}" CACHE STRING "the build number the app shows (CI run number)")
if(FN_BUILD_NUMBER)
  set(_bundlev "${FN_BUILD_NUMBER}")
else()
  set(_bundlev "${_dawv}")
endif()
# the same version in the four numbers of a Windows version resource (platform/win/app.rc): major, minor, build, 0
if("${_dawv}" MATCHES "^([0-9]+)\\.([0-9]+)")
  set(_rcv "${CMAKE_MATCH_1},${CMAKE_MATCH_2}")
else()
  set(_rcv "0,0")
endif()
if("${FN_BUILD_NUMBER}" MATCHES "^[0-9]+$")
  string(APPEND _rcv ",${FN_BUILD_NUMBER},0")
else()
  string(APPEND _rcv ",0,0")
endif()
# task NBM: the benchmark B1 songs (bench/b1) are found here when running from the build tree
target_compile_definitions(fn_core PRIVATE FN_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
if(APPLE)
  set(_plat "mac-arm64")
  if(CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
    set(_plat "mac-x64")
  endif()
elseif(WIN32)
  set(_plat "win-x64")
else()
  set(_plat "linux-x64")
endif()
# the live preview (tools/native-app/preview_mac.sh): a Mac app beside the installed one, with its own name, bundle id,
# settings folder and key store; it never updates itself. FN_PREVIEW_SCRIPT is the follower it starts.
option(FN_PREVIEW "Build Fortuan Preview, the live preview app (Mac)" OFF)
set(FN_PREVIEW_LABEL "" CACHE STRING "what the preview's window title says after the version (the commit)")
set(FN_PREVIEW_SCRIPT "" CACHE STRING "the script the preview starts to follow main")
if(FN_PREVIEW)
  set(_appname "Fortuan Preview")
  set(_bundleid "com.fortuan.421.preview")
  target_compile_definitions(fn_core PUBLIC FN_PREVIEW=1)
else()
  set(_appname "Fortuan Native")
  set(_bundleid "com.fortuan.421.native")
endif()
# versions go through a header, not compiler flags: a new version then recompiles the few files that show it, not the app
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/fn_version.h.in" "${CMAKE_BINARY_DIR}/gen/fn_version.h" @ONLY)
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cmake/fn_preview.h.in" "${CMAKE_BINARY_DIR}/gen/fn_preview.h" @ONLY)
target_include_directories(fn_core PUBLIC "${CMAKE_BINARY_DIR}/gen")
target_include_directories(fn_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(fn_core PUBLIC fn_skia fn_yoga fn_model)
# task NGP clipfx: audio clip devices (render-once pipeline, gain line, Clip FX, Slice & Rearrange, Remove silence, Bounce)
target_sources(fn_core PRIVATE clipfx/audio.cpp clipfx/settings.cpp clipfx/effects.cpp clipfx/pitch.cpp clipfx/slices.cpp
  clipfx/pipeline.cpp clipfx/song_model.cpp clipfx/render.cpp clipfx/tools.cpp clipfx/kind.cpp clipfx/silence.cpp clipfx/silence_win.cpp clipfx/panel.cpp clipfx/dock.cpp clipfx/dock_pics.cpp clipfx/gain_edit.cpp clipfx/install.cpp clipfx/spectral_stages.cpp)
target_include_directories(fn_core PRIVATE ../third_party/signalsmith)

# ---- 421Thalamus in-process (stage 6): the engine lab's library 'thalamus' (native/CMakeLists.txt, needs cargo for
# Chromium's RustFFT wrapper). The window apps link it; the headless checks keep the test clock (SimEngine).
# -DFN_ENGINE=OFF builds a silent app (no cargo needed). The browser build never has it.
if(EMSCRIPTEN)
  set(FN_ENGINE OFF)
else()
  option(FN_ENGINE "Link 421Thalamus into the window app" ON)
endif()
# the window app on Linux needs the headers of ALSA, X11, OpenGL and curl (platform/linux/README.md); the checks need none of them
if(UNIX AND NOT APPLE AND NOT EMSCRIPTEN)
  option(FN_LINUX_APP "Build the Linux window app" OFF)
endif()
if(FN_ENGINE)
  if(NOT APPLE AND NOT WIN32)
    add_compile_definitions(_GLIBCXX_USE_CXX11_ABI=0)   # thalamus.h passes std::string: the same ABI as Skia's Linux build
  endif()
  if(FN_LINUX_APP)
    set(AL_WITH_ALSA ON)
    set(_thal thalamus_alsa)
  else()
    set(_thal thalamus)
  endif()
  add_subdirectory(.. engine-lab EXCLUDE_FROM_ALL)
  add_library(fn_engine STATIC song/thal_engine.cpp)
  target_link_libraries(fn_engine PUBLIC fn_core)
  target_include_directories(fn_engine PRIVATE ../engine/thalamus)
  target_compile_definitions(fn_engine PUBLIC FN_ENGINE=1)
  # whole archive: the instruments register themselves from static objects (al_link_thalamus in the lab)
  target_link_libraries(fn_engine PUBLIC "$<LINK_LIBRARY:WHOLE_ARCHIVE,${_thal}>")
  # the checks: Linux has the null device anyway; on Windows they link the engine with it, because GitHub's Windows
  # machine has no sound card and nothing would ever play (the app itself keeps WASAPI)
  if(WIN32)
    add_library(fn_engine_check STATIC song/thal_engine.cpp)
    target_link_libraries(fn_engine_check PUBLIC fn_core)
    target_include_directories(fn_engine_check PRIVATE ../engine/thalamus)
    target_compile_definitions(fn_engine_check PUBLIC FN_ENGINE=1)
    target_link_libraries(fn_engine_check PUBLIC "$<LINK_LIBRARY:WHOLE_ARCHIVE,thalamus_null>" ole32 avrt)
  elseif(FN_LINUX_APP)  # the app plays through ALSA, the checks on the null device
    add_library(fn_engine_check STATIC song/thal_engine.cpp)
    target_link_libraries(fn_engine_check PUBLIC fn_core)
    target_include_directories(fn_engine_check PRIVATE ../engine/thalamus)
    target_compile_definitions(fn_engine_check PUBLIC FN_ENGINE=1)
    target_link_libraries(fn_engine_check PUBLIC "$<LINK_LIBRARY:WHOLE_ARCHIVE,thalamus>")
  else()
    add_library(fn_engine_check ALIAS fn_engine)
  endif()
  # a song played through the linked engine (null device on Linux CI): load, play, playhead, meters
  add_executable(fortuan_native_play_test tests/play_test.cpp)
  target_link_libraries(fortuan_native_play_test PRIVATE fn_engine_check)
  # task W2-C: a song edited while it plays, only the changed part goes to the engine
  add_executable(fortuan_native_edits_test tests/edits_test.cpp)
  target_link_libraries(fortuan_native_edits_test PRIVATE fn_engine_check)
endif()

# ---- headless: CPU raster, PNGs, checks ----------------------------------------------------------------------
add_executable(fortuan_native_headless platform/headless/main_headless.cpp)
target_link_libraries(fortuan_native_headless PRIVATE fn_core)
# task NGP: the rest of the Settings rows and the small frame windows (keyboard shortcuts, CPU box, What is new)
target_sources(fn_core PRIVATE frame/settings_more.cpp frame/windows_more.cpp)
# task NGP3: the parity list's missing commands (one file over the app's features)
target_sources(fn_core PRIVATE cmds/more_commands.cpp cmds/metronome.cpp cmds/track_menu.cpp rest/spectrum_overlay.cpp)
target_sources(fn_core PRIVATE ease/keys.cpp ease/holds.cpp ease/daw_keys.cpp ease/key_sets.cpp ease/set_commands.cpp ease/cursors.cpp ease/hints.cpp ease/again.cpp ease/screens.cpp)  # task EASE
target_sources(fn_core PRIVATE rest/rest_a.cpp rest/rest_clips.cpp rest/clip_menu.cpp rest/bounce.cpp rest/clip_windows.cpp rest/slice_cuts.cpp rest/clip_modes.cpp rest/groove_window.cpp rest/add_audio.cpp rest/audio_notes.cpp rest/analysis.cpp rest/listen.cpp rest/preset_listen.cpp rest/song_views.cpp rest/dawproject.cpp rest/files_c.cpp rest/racks.cpp rest/pitch_tool.cpp rest/midi_sync.cpp)
target_sources(fn_core PRIVATE cmds/arrange_commands.cpp cmds/live_commands.cpp song/arrange_time.cpp arrange/sections.cpp arrange/swatches.cpp arrange/track_name.cpp song/arrange_range.cpp song/range_shape.cpp arrange/range.cpp arrange/range_box.cpp arrange/marquee_draw.cpp arrange/range_stretch.cpp arrange/snap.cpp arrange/loop_hand.cpp arrange/kept_loops.cpp arrange/places.cpp song/kept_loops.cpp arrange/live_row.cpp arrange/live_screen.cpp arrange/live_paint.cpp song/links.cpp song/warp_group.cpp song/groove.cpp song/stretch.cpp song/lane_carry.cpp song/auto_trim.cpp song/try_clips.cpp song/clip_hold.cpp song/clip_group.cpp song/blend.cpp song/rotate.cpp arrange/clip_marks.cpp arrange/clip_blend.cpp song/pieces.cpp song/track_versions.cpp arrange/track_versions.cpp arrange/rename_many.cpp arrange/notes_mark.cpp)
target_sources(fn_core PRIVATE arrange/track_look.cpp)  # the tracks in full colour
target_sources(fn_core PRIVATE song/song_key.cpp rest/song_key_window.cpp song/voice_split.cpp rest/voice_window.cpp)  # the song to another key, one track per voice
target_sources(fn_core PRIVATE arrange/smart_snap.cpp)  # Smart snap, the sums
target_sources(fn_core PRIVATE song/section_mix.cpp arrange/section_mixes.cpp)  # a mix of its own for a section
target_sources(fn_core PRIVATE song/part_macros.cpp arrange/part_hands.cpp arrange/part_map.cpp arrange/live_stage.cpp)  # Live's Stage window: macros, XY pad and Fill of the parts
target_sources(fn_core PRIVATE rest/rec_computer.cpp rest/mixfind.cpp rest/mixcalc.cpp rest/mixwin.cpp rest/fair.cpp rest/mixstore.cpp rest/autofreeze.cpp rest/mixcheck.cpp rest/references.cpp)
target_sources(fn_core PRIVATE rest/pitch_bar.cpp rest/inst_windows.cpp rest/casts.cpp rest/cast_windows.cpp)
if(WIN32)
  target_link_libraries(fn_core PRIVATE ws2_32)  # task NGP7: OSC over UDP
endif()  # task NGP7: the last parity commands
target_sources(fn_core PRIVATE lessons/lessons.cpp lessons/guide.cpp lessons/hand.cpp lessons/places.cpp lessons/first_steps.cpp lessons/more_steps.cpp lessons/help_menu.cpp)  # Tutorials and the ? menu
target_sources(fn_core PRIVATE tips/tips.cpp tips/stage.cpp tips/demo_song.cpp tips/tips_window.cpp)  # Tips: every function on the real thing
target_sources(fn_core PRIVATE workshop/workshop.cpp)  # task NGP5: Workshop
# app frame checks (settings, palette, start screen, updater, crash guard...); not in the browser build
if(NOT EMSCRIPTEN)
  add_executable(fortuan_native_frame_test tests/frame_test.cpp)
  target_link_libraries(fortuan_native_frame_test PRIVATE fn_core)
  add_executable(fortuan_native_wintab_test tests/wintab_test.cpp)  # task WCN: the window tab on every window
  target_link_libraries(fortuan_native_wintab_test PRIVATE fn_core)
  add_executable(fortuan_native_again_test tests/again_test.cpp)  # a second press closes what the first one opened
  target_link_libraries(fortuan_native_again_test PRIVATE fn_core)
  add_executable(fortuan_native_glass_test tests/glass_test.cpp)  # full glass windows and their switches
  target_link_libraries(fortuan_native_glass_test PRIVATE fn_core)
  add_executable(fortuan_native_windowtop_test tests/windowtop_test.cpp)  # the window's own buttons in the tabs' row, where it opens
  target_link_libraries(fortuan_native_windowtop_test PRIVATE fn_core)
  # task IAU: an update from the zip to the swapped files, with real processes (it links little: no Skia needed at run time)
  add_executable(fortuan_native_update_test tests/update_test.cpp)
  target_link_libraries(fortuan_native_update_test PRIVATE fn_core)
  if(WIN32)
    target_link_libraries(fortuan_native_update_test PRIVATE shell32)
  endif()
  # stage 6: the arrangement with the test clock (open, draw, play, follow, zoom, scroll, mute, dirty areas)
  add_executable(fortuan_native_arrange_test tests/arrange_test.cpp)
  target_link_libraries(fortuan_native_arrange_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_arrange_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_clips_test tests/clips_test.cpp)
  target_link_libraries(fortuan_native_clips_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_clips_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_settings_test tests/settings_test.cpp)
  target_link_libraries(fortuan_native_settings_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_settings_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_ctl_test tests/ctl_test.cpp tests/push_app_test.cpp tests/push_window_test.cpp tests/mini_push_app_test.cpp tests/learn_app_test.cpp tests/surfaces_app_test.cpp tests/midi_app_test.cpp)
  target_link_libraries(fortuan_native_ctl_test PRIVATE fn_core)
  add_executable(fortuan_native_devices_test tests/devices_test.cpp)
  target_link_libraries(fortuan_native_devices_test PRIVATE fn_core)
  # stage 13: plug-ins (scan list, device panel, Remote Controls, editor frame) on a fake engine
  add_executable(fortuan_native_plugins_test tests/plugins_test.cpp)
  target_link_libraries(fortuan_native_plugins_test PRIVATE fn_core)
  add_executable(fortuan_native_plug_pics_test tests/plug_pics_test.cpp)
  target_link_libraries(fortuan_native_plug_pics_test PRIVATE fn_core)
  add_executable(fortuan_native_plug_presets_test tests/plug_presets_test.cpp)
  target_link_libraries(fortuan_native_plug_presets_test PRIVATE fn_core)
  # stage 8: the Mixer with the test clock and made-up meters
  add_executable(fortuan_native_mixer_test tests/mixer_test.cpp)
  if(FN_ENGINE)  # --only engine: the Stage view heard through 421Thalamus
    target_link_libraries(fortuan_native_mixer_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_mixer_test PRIVATE fn_core)
  endif()
  target_compile_definitions(fortuan_native_mixer_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  # task LGT: the light of lit buttons (Mute / Solo on tracks and in the Mixer)
  add_executable(fortuan_native_light_test tests/light_test.cpp)
  target_link_libraries(fortuan_native_light_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_light_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  # task NBM: the benchmark B1 run on the test clock (songs from bench/b1)
  add_executable(fortuan_native_bench_test tests/bench_test.cpp)
  target_link_libraries(fortuan_native_bench_test PRIVATE fn_core)
  # --gpu 1: the benchmark on Skia's GPU backend without a display (docs/native-ui/benchmark.md, "The GPU backend on Linux")
  option(FN_BENCH_GL "bench test: --gpu 1 draws with Skia's GPU backend over EGL" OFF)
  if(FN_BENCH_GL)
    target_compile_definitions(fortuan_native_bench_test PRIVATE FN_BENCH_GL)
    target_link_libraries(fortuan_native_bench_test PRIVATE -Wl,--no-as-needed EGL GL -Wl,--as-needed)  # Skia is static and comes later in the line
  endif()
  if(FN_ENGINE)  # task SPB: --engine 1 measures with the real 421Thalamus
    target_link_libraries(fortuan_native_bench_test PRIVATE fn_engine_check)
  endif()
  if(FN_ENGINE)  # what still moves after Stop moves as smoothly as while the song plays
    add_executable(fortuan_native_fluid_test tests/fluid_test.cpp)
    target_link_libraries(fortuan_native_fluid_test PRIVATE fn_core fn_engine_check)
  endif()
  # stage 15: analysis and AI (stems, listening, mix checks, Generate, assistant with a fake AI, screens)
  add_executable(fortuan_native_ai_test tests/ai_test.cpp)
  target_link_libraries(fortuan_native_ai_test PRIVATE fn_core)
  target_include_directories(fortuan_native_ai_test PRIVATE ../third_party)
  add_executable(fortuan_native_spectral_test tests/spectral_test.cpp)
  target_link_libraries(fortuan_native_spectral_test PRIVATE fn_core)
  # stage 10: the piano roll (note operations, then real pointer / key events on Fractals)
  add_executable(fortuan_native_pianoroll_test tests/pianoroll_test.cpp)
  target_link_libraries(fortuan_native_pianoroll_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_pianoroll_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_midiwin_test tests/midiwin_test.cpp)
  target_link_libraries(fortuan_native_midiwin_test PRIVATE fn_core)
  add_executable(fortuan_native_clipfx_test tests/clipfx_test.cpp)
  if(FN_ENGINE)  # Clip FX renders the engine's devices
    target_link_libraries(fortuan_native_clipfx_test PRIVATE fn_engine_check)
    target_include_directories(fortuan_native_clipfx_test PRIVATE ../engine/thalamus)
  else()
    target_link_libraries(fortuan_native_clipfx_test PRIVATE fn_core)
  endif()
  # the clip's right-click menu, entry by entry, with 421Thalamus when it is built in
  add_executable(fortuan_native_quick_test tests/quick_test.cpp)  # held keys, chop, paint copies, zoom box, listen, scrub
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_quick_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_quick_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_mouse_test tests/mouse_test.cpp)  # more mouse tools, their settings page, the pictures of mice and keyboards
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_mouse_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_mouse_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_decks_test tests/decks_test.cpp)  # macro devices: how they talk, what their keys do, their settings page, on pretend devices
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_decks_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_decks_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_clip_menu_test tests/clip_menu_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_clip_menu_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_clip_menu_test PRIVATE fn_core)
  endif()
  # grooves: read, put on, taken off, seen and heard
  add_executable(fortuan_native_groove_test tests/groove_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_groove_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_groove_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_samples_test tests/samples_test.cpp)
  target_link_libraries(fortuan_native_samples_test PRIVATE fn_core)
  # task NGP2: preview voice, Chord Match live notes, new audio saved in the song (samples, bounces, drops)
  add_executable(fortuan_native_ngp2_test tests/ngp2_test.cpp)
  target_compile_definitions(fortuan_native_ngp2_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_ngp2_test PRIVATE fn_engine_check)
    target_include_directories(fortuan_native_ngp2_test PRIVATE ../engine/thalamus)
  else()
    target_link_libraries(fortuan_native_ngp2_test PRIVATE fn_core)
  endif()
  if(FN_ENGINE)  # the instruments' pictures and presets in the whole app, heard through 421Thalamus
    add_executable(fortuan_native_inst_pics_test tests/inst_pics_test.cpp)
    target_link_libraries(fortuan_native_inst_pics_test PRIVATE fn_engine_check)
    add_executable(fortuan_native_train_test tests/train_test.cpp)  # Cortex's Train page: recordings to a model that plays, with a pretend helper
    target_compile_definitions(fortuan_native_train_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
    target_link_libraries(fortuan_native_train_test PRIVATE fn_engine_check)
    add_executable(fortuan_native_grid_test tests/grid_test.cpp)  # the Grid's modules, cables and big editor, with real clicks
    target_link_libraries(fortuan_native_grid_test PRIVATE fn_engine_check)
    add_executable(fortuan_native_electrum_test tests/electrum_test.cpp)  # two instruments melted into one: its places, windows and dials
    target_link_libraries(fortuan_native_electrum_test PRIVATE fn_engine_check)
    add_executable(fortuan_native_inst_windows_test tests/inst_windows_test.cpp)  # the Sampler's Zones and the wavetable editor, with real clicks
    target_link_libraries(fortuan_native_inst_windows_test PRIVATE fn_engine_check)
    add_executable(fortuan_native_cast_test tests/cast_test.cpp)  # casts: sounds heard, blended, kept in the song, played by Ballistic
    target_link_libraries(fortuan_native_cast_test PRIVATE fn_engine_check)
    add_executable(fortuan_native_cast_app_test tests/cast_app_test.cpp)  # Ballistic's casts in the whole app: the panel's Source, sounds in, the windows
    target_link_libraries(fortuan_native_cast_app_test PRIVATE fn_engine_check)
    add_executable(fortuan_native_inst_moves_test tests/inst_moves_test.cpp)  # the pictures move while the song plays, and stand still after
    target_link_libraries(fortuan_native_inst_moves_test PRIVATE fn_engine_check)
  endif()
  # lanes and modulators for every knob: the list, the dials, Touch / Latch; with the engine: exports are heard
  add_executable(fortuan_native_knobs_test tests/knobs_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_knobs_test PRIVATE fn_engine_check)
    target_compile_definitions(fortuan_native_knobs_test PRIVATE FN_KNOBS_ENGINE=1)
  else()
    target_link_libraries(fortuan_native_knobs_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_split_pan_test tests/split_pan_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_split_pan_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_split_pan_test PRIVATE fn_core)
  endif()
  target_compile_definitions(fortuan_native_split_pan_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  # the channel panel beside the devices: every value, sends, Dry | A | B, the slim panel, its pictures
  add_executable(fortuan_native_channel_panel_test tests/channel_panel_test.cpp)
  target_link_libraries(fortuan_native_channel_panel_test PRIVATE fn_core)
  # the Map: every picture and look, its switches, order, widths, the song's length, the reference line
  add_executable(fortuan_native_map_test tests/map_test.cpp)
  target_link_libraries(fortuan_native_map_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_map_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_overview_test tests/overview_test.cpp)
  target_link_libraries(fortuan_native_overview_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_overview_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_even_test tests/even_test.cpp)
  target_link_libraries(fortuan_native_even_test PRIVATE fn_core)
  add_executable(fortuan_native_master_test tests/master_test.cpp)  # the Master's effects in the devices dock
  target_link_libraries(fortuan_native_master_test PRIVATE fn_core)
  # own presets, track effects on / off, effect menus in the whole app
  add_executable(fortuan_native_extras_test tests/extras_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_extras_test PRIVATE fn_engine_check)
    target_compile_definitions(fortuan_native_extras_test PRIVATE FN_EXTRAS_ENGINE=1)
  else()
    target_link_libraries(fortuan_native_extras_test PRIVATE fn_core)
  endif()
  # the Browser: all presets, favourites, colour tags, samples, in the whole app
  add_executable(fortuan_native_browser_test tests/browser_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_browser_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_browser_test PRIVATE fn_core)
  endif()
  # devices picked and grouped in the chain, the user's library, in the whole app
  add_executable(fortuan_native_groups_test tests/groups_test.cpp)
  target_link_libraries(fortuan_native_groups_test PRIVATE fn_core)
  # the Browser's Files tab: folders, sounds and tracks of other songs dragged into the song, in the whole app
  add_executable(fortuan_native_places_test tests/places_test.cpp)
  target_link_libraries(fortuan_native_places_test PRIVATE fn_core)
  # the Browser's Stash tab: clips out of the song and back, in the whole app
  add_executable(fortuan_native_stash_test tests/stash_test.cpp)
  target_link_libraries(fortuan_native_stash_test PRIVATE fn_core)
  # Live on the screen: the row of parts, Hold, the keys, in the whole app
  add_executable(fortuan_native_live_stage_test tests/live_stage_test.cpp)
  if(FN_ENGINE)  # --engine 1: macros, a glide and the Fill heard through 421Thalamus
    target_link_libraries(fortuan_native_live_stage_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_live_stage_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_live_mix_test tests/live_mix_test.cpp)  # each part with its own mix; --engine 1: a take of it against what was heard
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_live_mix_test PRIVATE fn_engine_check)
    target_include_directories(fortuan_native_live_mix_test PRIVATE ../engine/thalamus)
  else()
    target_link_libraries(fortuan_native_live_mix_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_live_screen_test tests/live_screen_test.cpp)
  target_link_libraries(fortuan_native_live_screen_test PRIVATE fn_core)
  # the set list: the window, the next song beside the one that plays, the change, in the whole app
  add_executable(fortuan_native_set_list_test tests/set_list_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_set_list_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_set_list_test PRIVATE fn_core)
  endif()
  # the Browser's Splice tab, with a stand-in for Splice: sign-in, search, a sound dragged in
  add_executable(fortuan_native_splice_test tests/splice_test.cpp tests/splice_visit.cpp)
  target_link_libraries(fortuan_native_splice_test PRIVATE fn_core)
  # similar sounds: the swap in the whole app, with 421Thalamus listening
  add_executable(fortuan_native_similar_test tests/similar_test.cpp)
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_similar_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_similar_test PRIVATE fn_core)
  endif()
  # typed search by sound: the maths, the search with a stand-in model; the real model with FN_ORT_LIB and FN_CLAP_DIR
  add_executable(fortuan_native_sound_search_test tests/sound_search_test.cpp)
  target_link_libraries(fortuan_native_sound_search_test PRIVATE fn_core)
  # merged devices: the mode switch in the whole app
  add_executable(fortuan_native_family_test tests/family_test.cpp)
  target_link_libraries(fortuan_native_family_test PRIVATE fn_core)
  # the marquee: drawing it, its handles, the lasso, driven with pointer events
  add_executable(fortuan_native_marquee_test tests/marquee_test.cpp)
  target_link_libraries(fortuan_native_marquee_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_marquee_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  # automation by hand: the pencil, dots, bends, trim handle, shapes, clip envelopes, driven with pointer events
  add_executable(fortuan_native_autoed_test tests/auto_editor_test.cpp)
  target_link_libraries(fortuan_native_autoed_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_autoed_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_trim_test tests/trim_test.cpp)
  target_link_libraries(fortuan_native_trim_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_trim_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  add_executable(fortuan_native_lanes_test tests/lanes_test.cpp)
  target_link_libraries(fortuan_native_lanes_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_lanes_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  # task NGP3: the parity list's missing commands through the registry
  add_executable(fortuan_native_workshop_test tests/workshop_test.cpp)
  target_link_libraries(fortuan_native_workshop_test PRIVATE fn_core)
  add_executable(fortuan_native_tips_test tests/tips_test.cpp)
  target_link_libraries(fortuan_native_tips_test PRIVATE fn_core)
  add_executable(fortuan_native_lessons_test tests/lessons_test.cpp)
  target_link_libraries(fortuan_native_lessons_test PRIVATE fn_core)
  if(FN_ENGINE)  # --engine: "Do it for me" with the levels 421Thalamus measures
    target_link_libraries(fortuan_native_lessons_test PRIVATE fn_engine_check)
  endif()
  add_executable(fortuan_native_ease_test tests/ease_test.cpp)  # task EASE: keys, palette, commands.md
  target_link_libraries(fortuan_native_ease_test PRIVATE fn_core)
  add_executable(fortuan_native_keysets_test tests/keysets_test.cpp)  # the shortcuts of other DAWs
  target_link_libraries(fortuan_native_keysets_test PRIVATE fn_core)
  add_executable(fortuan_native_mix_test tests/mix_test.cpp)  # task W1-E: the measurement store and the Mix check window
  target_compile_definitions(fortuan_native_mix_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_mix_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_mix_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_ngp7_test tests/ngp7_test.cpp)  # task NGP7: the last parity commands (rest/)
  target_compile_definitions(fortuan_native_ngp7_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_ngp7_test PRIVATE fn_core)
  if(FN_ENGINE)  # task NGP8: racks, Pitch tool, MIDI clock, computer sound (the engine's own devices are checked too)
    add_executable(fortuan_native_ngp8_test tests/ngp8_test.cpp)
    target_compile_definitions(fortuan_native_ngp8_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
    target_link_libraries(fortuan_native_ngp8_test PRIVATE fn_engine_check)
    # the assistant's listening skills on a song played by the real engine
    add_executable(fortuan_native_listen_test tests/listen_test.cpp)
    target_link_libraries(fortuan_native_listen_test PRIVATE fn_engine_check)
  endif()
  # task RST-A: tempo changes, time signatures, the skipped part (with the engine: heard at the right second)
  add_executable(fortuan_native_tempo_test tests/tempo_test.cpp)
  target_compile_definitions(fortuan_native_tempo_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_compile_definitions(fortuan_native_tempo_test PRIVATE FN_WITH_ENGINE=1)
    target_link_libraries(fortuan_native_tempo_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_tempo_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_section_mix_test tests/section_mix_test.cpp)  # a mix of its own for a section, with sound when the engine is built
  if(FN_ENGINE)
    target_compile_definitions(fortuan_native_section_mix_test PRIVATE FN_WITH_ENGINE=1)
    target_link_libraries(fortuan_native_section_mix_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_section_mix_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_parts_test tests/parts_test.cpp)  # Live with parts: the song model, the commands, the real engine
  target_compile_definitions(fortuan_native_parts_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_parts_test PRIVATE fn_engine_check)
    target_include_directories(fortuan_native_parts_test PRIVATE ../engine/thalamus)
  else()
    target_link_libraries(fortuan_native_parts_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_liverec_test tests/liverec_test.cpp)  # recording while Live plays: a new song, layers
  target_compile_definitions(fortuan_native_liverec_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_liverec_test PRIVATE fn_engine_check)
    target_include_directories(fortuan_native_liverec_test PRIVATE ../engine/thalamus)
  else()
    target_link_libraries(fortuan_native_liverec_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_arrtime_test tests/arrtime_test.cpp)  # task W1-C: song time, sections, markers
  target_compile_definitions(fortuan_native_arrtime_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_arrtime_test PRIVATE fn_core)
  # task RST-A: the track menus, freeze and bounce, the spectrum overlay
  add_executable(fortuan_native_trackmenu_test tests/trackmenu_test.cpp)
  target_compile_definitions(fortuan_native_trackmenu_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_compile_definitions(fortuan_native_trackmenu_test PRIVATE FN_WITH_ENGINE=1)
    target_link_libraries(fortuan_native_trackmenu_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_trackmenu_test PRIVATE fn_core)
  endif()
  # task RST-A: the Track controls window, the headers' grid layout
  add_executable(fortuan_native_headers_test tests/headers_test.cpp)
  target_compile_definitions(fortuan_native_headers_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_headers_test PRIVATE fn_core)
  add_executable(fortuan_native_ngp3_test tests/ngp3_test.cpp)
  target_compile_definitions(fortuan_native_ngp3_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_ngp3_test PRIVATE fn_core)
  # task CTX: text on one line, whole and centred in every control
  add_executable(fortuan_native_layout_test tests/layout_test.cpp)
  target_link_libraries(fortuan_native_layout_test PRIVATE fn_core)
  target_compile_definitions(fortuan_native_layout_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  # task WLP: random clicks over the whole app (run it from a sanitizer build)
  add_executable(fortuan_native_loud_test tests/loud_test.cpp)
  target_compile_definitions(fortuan_native_loud_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_loud_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_loud_test PRIVATE fn_core)
  endif()
  add_executable(fortuan_native_move_test tests/move_test.cpp)
  target_compile_definitions(fortuan_native_move_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_move_test PRIVATE fn_core)
  add_executable(fortuan_native_bar_test tests/bar_test.cpp)
  target_compile_definitions(fortuan_native_bar_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_bar_test PRIVATE fn_core)
  # the metronome's menu and tap tempo (arrange/metro_pop.cpp, cmds/metronome.h)
  add_executable(fortuan_native_metro_test tests/metro_test.cpp)
  target_compile_definitions(fortuan_native_metro_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_metro_test PRIVATE fn_core)
  add_executable(fortuan_native_monkey_test tests/monkey_test.cpp)
  target_link_libraries(fortuan_native_monkey_test PRIVATE fn_core)
  # names full of special characters in every window: text that is cut in the middle of a character ends the app on the Mac
  add_executable(fortuan_native_names_test tests/names_test.cpp)
  target_compile_definitions(fortuan_native_names_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_names_test PRIVATE fn_core)
  # every theme over the whole main window
  add_executable(fortuan_native_theme_test tests/theme_test.cpp)
  target_link_libraries(fortuan_native_theme_test PRIVATE fn_core)
  # Settings > Audio in the running app, with 421Thalamus on its pretend sound card (needs FN_ENGINE)
  if(FN_ENGINE)
    add_executable(fortuan_native_sound_test tests/sound_test.cpp)
    target_link_libraries(fortuan_native_sound_test PRIVATE fn_engine_check)
  endif()
  # recordings that start before Record, and hearing only what an effect changes (test clock)
  add_executable(fortuan_native_early_test tests/early_test.cpp)
  target_compile_definitions(fortuan_native_early_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  target_link_libraries(fortuan_native_early_test PRIVATE fn_core)
  # stage 16: codecs, loudness, export window, stems, Save As, new audio, recording, Electron hand-over
  add_executable(fortuan_native_files_test tests/files_test.cpp)
  target_compile_definitions(fortuan_native_files_test PRIVATE FN_REPO_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
  if(FN_ENGINE)
    target_link_libraries(fortuan_native_files_test PRIVATE fn_engine_check)
  else()
    target_link_libraries(fortuan_native_files_test PRIVATE fn_core)
  endif()
endif()
# the toolkit test screens (widget gallery, shapes test, materials demo): only in the test programs, the headless check
# and the browser check build, never in the app (Ilja 21 Dec 2026). An object library, so its installer always links in.
add_library(fn_testscreens OBJECT core/ui/gallery.cpp core/ui/materials_demo.cpp core/ui/test_screens.cpp)
target_link_libraries(fn_testscreens PRIVATE fn_core)
get_property(_fn_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
foreach(_t IN LISTS _fn_targets)
  if(_t MATCHES "^fortuan_native_.*_test$" OR _t STREQUAL "fortuan_native_headless")
    target_link_libraries(${_t} PRIVATE fn_testscreens)
  endif()
endforeach()
enable_testing()
if(NOT EMSCRIPTEN)
  add_test(NAME frame COMMAND fortuan_native_frame_test --out ${CMAKE_BINARY_DIR}/frame-out)
  add_test(NAME glass COMMAND fortuan_native_glass_test --out ${CMAKE_BINARY_DIR}/glass-out)
  add_test(NAME windowtop COMMAND fortuan_native_windowtop_test --out ${CMAKE_BINARY_DIR}/windowtop-out)
  add_test(NAME again COMMAND fortuan_native_again_test --out ${CMAKE_BINARY_DIR}/again-out)
  add_test(NAME wintab COMMAND fortuan_native_wintab_test --out ${CMAKE_BINARY_DIR}/wintab-out)
  add_test(NAME layout COMMAND fortuan_native_layout_test --out ${CMAKE_BINARY_DIR}/layout-out)
  add_test(NAME arrange COMMAND fortuan_native_arrange_test --out ${CMAKE_BINARY_DIR}/arrange-out)
  add_test(NAME clips COMMAND fortuan_native_clips_test --out ${CMAKE_BINARY_DIR}/clips-out)
  add_test(NAME settings COMMAND fortuan_native_settings_test --out ${CMAKE_BINARY_DIR}/settings-out)
  add_test(NAME ctl COMMAND fortuan_native_ctl_test --out ${CMAKE_BINARY_DIR}/ctl-out)
  add_test(NAME devices COMMAND fortuan_native_devices_test --out ${CMAKE_BINARY_DIR}/devices-out)
  add_test(NAME plugins COMMAND fortuan_native_plugins_test --out ${CMAKE_BINARY_DIR}/plugins-out)
  add_test(NAME plug_pics COMMAND fortuan_native_plug_pics_test --out ${CMAKE_BINARY_DIR}/plug-pics-out)
  add_test(NAME plug_presets COMMAND fortuan_native_plug_presets_test --out ${CMAKE_BINARY_DIR}/plug-presets-out)
  add_test(NAME mixer COMMAND fortuan_native_mixer_test --out ${CMAKE_BINARY_DIR}/mixer-out)
  add_test(NAME light COMMAND fortuan_native_light_test --out ${CMAKE_BINARY_DIR}/light-out)
  add_test(NAME spectral COMMAND fortuan_native_spectral_test --out ${CMAKE_BINARY_DIR}/spectral-out)
  add_test(NAME pianoroll COMMAND fortuan_native_pianoroll_test --out ${CMAKE_BINARY_DIR}/pianoroll-out)
  add_test(NAME midiwin COMMAND fortuan_native_midiwin_test --out ${CMAKE_BINARY_DIR}/midiwin-out)
  add_test(NAME clipfx COMMAND fortuan_native_clipfx_test --out ${CMAKE_BINARY_DIR}/clipfx-out)
  add_test(NAME quick COMMAND fortuan_native_quick_test --out ${CMAKE_BINARY_DIR}/quick-out)
  add_test(NAME mouse COMMAND fortuan_native_mouse_test --out ${CMAKE_BINARY_DIR}/mouse-out)
  add_test(NAME decks COMMAND fortuan_native_decks_test --out ${CMAKE_BINARY_DIR}/decks-out)
  add_test(NAME groove COMMAND fortuan_native_groove_test --out ${CMAKE_BINARY_DIR}/groove-out)
  add_test(NAME clip_menu COMMAND fortuan_native_clip_menu_test --out ${CMAKE_BINARY_DIR}/clip-menu-out)
  add_test(NAME samples COMMAND fortuan_native_samples_test --out ${CMAKE_BINARY_DIR}/samples-out)
  add_test(NAME loud COMMAND fortuan_native_loud_test --out ${CMAKE_BINARY_DIR}/loud-out)
  add_test(NAME move COMMAND fortuan_native_move_test --out ${CMAKE_BINARY_DIR}/move-out)
  add_test(NAME bar COMMAND fortuan_native_bar_test --out ${CMAKE_BINARY_DIR}/bar-out)
  add_test(NAME metro COMMAND fortuan_native_metro_test --out ${CMAKE_BINARY_DIR}/metro-out)
  add_test(NAME theme COMMAND fortuan_native_theme_test --out ${CMAKE_BINARY_DIR}/theme-out)
  add_test(NAME names COMMAND fortuan_native_names_test --out ${CMAKE_BINARY_DIR}/names-out)
  add_test(NAME monkey COMMAND fortuan_native_monkey_test --out ${CMAKE_BINARY_DIR}/monkey-out --steps 400)
  add_test(NAME update COMMAND fortuan_native_update_test --out ${CMAKE_BINARY_DIR}/update-out)
  add_test(NAME files COMMAND fortuan_native_files_test --out ${CMAKE_BINARY_DIR}/files-out)
  add_test(NAME ngp2 COMMAND fortuan_native_ngp2_test --out ${CMAKE_BINARY_DIR}/ngp2-out)
  add_test(NAME tempo COMMAND fortuan_native_tempo_test --out ${CMAKE_BINARY_DIR}/tempo-out)
  add_test(NAME section_mix COMMAND fortuan_native_section_mix_test --out ${CMAKE_BINARY_DIR}/section-mix-out)
  add_test(NAME parts COMMAND fortuan_native_parts_test --out ${CMAKE_BINARY_DIR}/parts-out)
  add_test(NAME liverec COMMAND fortuan_native_liverec_test --out ${CMAKE_BINARY_DIR}/liverec-out)
  add_test(NAME arrtime COMMAND fortuan_native_arrtime_test --out ${CMAKE_BINARY_DIR}/arrtime-out)
  add_test(NAME trackmenu COMMAND fortuan_native_trackmenu_test --out ${CMAKE_BINARY_DIR}/trackmenu-out)
  add_test(NAME headers COMMAND fortuan_native_headers_test --out ${CMAKE_BINARY_DIR}/headers-out)
  add_test(NAME ngp3 COMMAND fortuan_native_ngp3_test --out ${CMAKE_BINARY_DIR}/ngp3-out)
  add_test(NAME early COMMAND fortuan_native_early_test --out ${CMAKE_BINARY_DIR}/early-out)
  add_test(NAME ease COMMAND fortuan_native_ease_test --out ${CMAKE_BINARY_DIR}/ease-out)
  add_test(NAME keysets COMMAND fortuan_native_keysets_test --out ${CMAKE_BINARY_DIR}/keysets-out)
  add_test(NAME mix COMMAND fortuan_native_mix_test --out ${CMAKE_BINARY_DIR}/mix-out)
  add_test(NAME ngp7 COMMAND fortuan_native_ngp7_test --out ${CMAKE_BINARY_DIR}/ngp7-out)
  if(FN_ENGINE)
    add_test(NAME ngp8 COMMAND fortuan_native_ngp8_test --out ${CMAKE_BINARY_DIR}/ngp8-out --engine)
    add_test(NAME listen COMMAND fortuan_native_listen_test --out ${CMAKE_BINARY_DIR}/listen-out)
  endif()
  add_test(NAME knobs COMMAND fortuan_native_knobs_test --out ${CMAKE_BINARY_DIR}/knobs-out)
  add_test(NAME even COMMAND fortuan_native_even_test --out ${CMAKE_BINARY_DIR}/even-out)
  add_test(NAME map COMMAND fortuan_native_map_test --out ${CMAKE_BINARY_DIR}/map-out)
  add_test(NAME overview COMMAND fortuan_native_overview_test --out ${CMAKE_BINARY_DIR}/overview-out)
  add_test(NAME master COMMAND fortuan_native_master_test --out ${CMAKE_BINARY_DIR}/master-out)
  add_test(NAME tips COMMAND fortuan_native_tips_test --out ${CMAKE_BINARY_DIR}/tips-out)
  foreach(PART words,course,mouse,mouseEmpty,mousePiano look alone0,alone1 alone2,alone3 alone4,alone5)
    string(REPLACE "," "-" PART_NAME ${PART})
    add_test(NAME lessons-${PART_NAME} COMMAND fortuan_native_lessons_test --only ${PART} --out ${CMAKE_BINARY_DIR}/lessons-out-${PART_NAME})
  endforeach()
  add_test(NAME workshop COMMAND fortuan_native_workshop_test --out ${CMAKE_BINARY_DIR}/workshop-out)
endif()
add_test(NAME headless COMMAND fortuan_native_headless --out ${CMAKE_BINARY_DIR}/headless-out --frames 120)
if(EMSCRIPTEN)
  set_tests_properties(headless PROPERTIES DISABLED TRUE)  # run it with node (web_preview.sh check)
endif()

# ---- the window app ------------------------------------------------------------------------------------------
if(EMSCRIPTEN)
  # the browser preview: index.html + .js + .wasm + .data (bundled fonts), served by tools/native-app/dev.sh web
  set(FN_FONT_DIR "" CACHE PATH "Fonts to bundle into the browser build (tools/native-app/fetch_fonts.sh)")
  add_executable(fortuan_native platform/web/main_web.cpp)
  set_target_properties(fortuan_native PROPERTIES OUTPUT_NAME "index" SUFFIX ".html")
  target_link_libraries(fortuan_native PRIVATE fn_core fn_testscreens)
  target_link_options(fortuan_native PRIVATE
    "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/platform/web/shell.html"
    "--preload-file=${FN_FONT_DIR}@/fonts"
    "-sEXPORTED_RUNTIME_METHODS=ccall,UTF8ToString,stringToNewUTF8"
    "-sEXPORTED_FUNCTIONS=_main,_fn_web_paste,_fn_web_drop,_fn_web_opened,_fn_web_resized,_fn_web_stats")
  # headless in Node: the same checks as on Linux, run on the WASM build (real files through NODERAWFS)
  target_link_options(fortuan_native_headless PRIVATE "-sNODERAWFS=1" "-sENVIRONMENT=node")
elseif(APPLE)
  # the app icon (the cartouche, docs/brand/README.md, built by tools/native-app/make_icon.py). 16 and 32 px are is32 / il32 pictures: PNGs under icp4 / icp5
  # show as noise inside an .app (tools/native-app/check_icon.py fails on them)
  set(_icns "${CMAKE_CURRENT_SOURCE_DIR}/res/icon/icon.icns")
  set_source_files_properties("${_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
  add_executable(fortuan_native MACOSX_BUNDLE platform/mac/main_mac.mm platform/gpu_selftest.cpp "${_icns}")
  set_source_files_properties(platform/mac/main_mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  set_target_properties(fortuan_native PROPERTIES
    OUTPUT_NAME "${_appname}"
    MACOSX_BUNDLE_BUNDLE_NAME "${_appname}"
    MACOSX_BUNDLE_GUI_IDENTIFIER "${_bundleid}"
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/platform/mac/Info.plist.in
    MACOSX_BUNDLE_BUNDLE_VERSION ${_bundlev}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${_dawv})
  target_link_libraries(fortuan_native PRIVATE fn_core "-framework Cocoa" "-framework QuartzCore" "-framework Metal"
    "-framework CoreVideo" "-framework UniformTypeIdentifiers" "-framework MediaAccessibility" "-framework ColorSync"
    "-framework ApplicationServices" "-framework CoreAudio")
  if(_fontdir)  # the fonts' licence texts ship with the app that embeds them
    add_custom_command(TARGET fortuan_native POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_BUNDLE_CONTENT_DIR:fortuan_native>/Resources/licences"
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_fontdir}/Inter-OFL.txt" "${_fontdir}/JetBrainsMono-OFL.txt"
              "$<TARGET_BUNDLE_CONTENT_DIR:fortuan_native>/Resources/licences/")
  endif()
elseif(WIN32)
  add_executable(fortuan_native WIN32 platform/win/main_win.cpp platform/gpu_selftest.cpp platform/win/app.rc)
  target_link_options(fortuan_native PRIVATE /MANIFEST:NO)   # app.rc embeds our own manifest
  set_target_properties(fortuan_native PROPERTIES OUTPUT_NAME "Fortuan Native")
  target_link_libraries(fortuan_native PRIVATE fn_core shell32 comdlg32 dwmapi shcore imm32)
  # ICU's data file must sit next to the program (Skia's paragraph module loads it at start-up)
  add_custom_command(TARGET fortuan_native POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SKIA_LIB_DIR}/icudtl.dat" "$<TARGET_FILE_DIR:fortuan_native>/icudtl.dat")
  add_custom_command(TARGET fortuan_native_headless POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${SKIA_LIB_DIR}/icudtl.dat" "$<TARGET_FILE_DIR:fortuan_native_headless>/icudtl.dat")
  if(_fontdir)  # the fonts' licence texts ship with the app that embeds them
    add_custom_command(TARGET fortuan_native POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_fontdir}/Inter-OFL.txt" "${_fontdir}/JetBrainsMono-OFL.txt"
              "$<TARGET_FILE_DIR:fortuan_native>/")
  endif()
elseif(FN_LINUX_APP)
  # SDL3 (zlib licence), pinned by commit, linked in: the window, input, clipboard and dialogs of every Linux desktop
  set(FN_SDL_DIR "" CACHE PATH "An SDL3 checkout to use instead of fetching (offline builds)")
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  foreach(_part AUDIO CAMERA GPU HAPTIC HIDAPI JOYSTICK POWER RENDER SENSOR)
    set(SDL_${_part} OFF CACHE BOOL "" FORCE)
  endforeach()
  if(FN_SDL_DIR)
    add_subdirectory("${FN_SDL_DIR}" sdl3 EXCLUDE_FROM_ALL)
  else()
    FetchContent_Declare(sdl3 GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
      GIT_TAG 4efb4a0d95e8187a77f2574d197e6843e483c5bf)   # release-3.4.22
    FetchContent_MakeAvailable(sdl3)
  endif()
  find_package(ALSA REQUIRED)
  find_package(CURL REQUIRED)
  add_executable(fortuan_native platform/linux/main_linux.cpp platform/linux/midi_linux.cpp platform/linux/net_linux.cpp
    platform/linux/input_devices_linux.cpp platform/linux/x11.cpp platform/gpu_selftest.cpp)
  set_target_properties(fortuan_native PROPERTIES OUTPUT_NAME "fortuan")
  target_include_directories(fortuan_native PRIVATE ${CURL_INCLUDE_DIRS})   # libcurl itself is opened when it is needed
  target_link_libraries(fortuan_native PRIVATE fn_core SDL3::SDL3-static ALSA::ALSA X11 dl pthread)
  target_link_libraries(fn_skia INTERFACE GL)   # after Skia's own libraries, which name it
  if(FN_ENGINE)  # sound cards and controllers that come and go: needs kernel modules (native-ui.yml, linux-packages)
    add_executable(fortuan_linux_devices_test tests/linux_devices_test.cpp platform/linux/midi_linux.cpp)
    target_link_libraries(fortuan_linux_devices_test PRIVATE fn_engine ALSA::ALSA)
  endif()
  if(_fontdir)  # the fonts' licence texts ship with the app that embeds them
    add_custom_command(TARGET fortuan_native POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${_fontdir}/Inter-OFL.txt" "${_fontdir}/JetBrainsMono-OFL.txt"
              "$<TARGET_FILE_DIR:fortuan_native>/")
  endif()
endif()

if(FN_ENGINE AND TARGET fortuan_native)
  target_link_libraries(fortuan_native PRIVATE fn_engine)
endif()

# task NBM: the benchmark B1 songs ship with the window app (Mac: Contents/Resources/bench, Windows: bench\ next to the exe)
if(TARGET fortuan_native AND NOT EMSCRIPTEN)
  file(GLOB _b1 "${CMAKE_CURRENT_SOURCE_DIR}/bench/b1/*.421")
  if(APPLE)
    set(_b1dir "$<TARGET_BUNDLE_CONTENT_DIR:fortuan_native>/Resources/bench")
  else()
    set(_b1dir "$<TARGET_FILE_DIR:fortuan_native>/bench")
  endif()
  add_custom_command(TARGET fortuan_native POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${_b1dir}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${_b1} "${_b1dir}/")
endif()
