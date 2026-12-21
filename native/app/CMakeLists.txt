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
endif()
project(fortuan_native VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE AND NOT EMSCRIPTEN)
  enable_language(OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OBJCXX_STANDARD 20)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(SKIA_DIR "" CACHE PATH "Unpacked prebuilt Skia (tools/native-app/fetch_skia.sh)")
if(NOT EXISTS "${SKIA_DIR}/include/core/SkCanvas.h")
  message(FATAL_ERROR "SKIA_DIR does not point at a prebuilt Skia; run tools/native-app/fetch_skia.sh first")
endif()
include(cmake/Skia.cmake)

# ---- the platform-free core --------------------------------------------------------------------------------
add_library(fn_core STATIC
  core/app_core.cpp core/hud.cpp core/test_scene.cpp core/text.cpp platform/fontmgr.cpp)
target_include_directories(fn_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(fn_core PUBLIC fn_skia)

# ---- headless: CPU raster, PNGs, checks ----------------------------------------------------------------------
add_executable(fortuan_native_headless platform/headless/main_headless.cpp)
target_link_libraries(fortuan_native_headless PRIVATE fn_core)
enable_testing()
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
  target_link_libraries(fortuan_native PRIVATE fn_core)
  target_link_options(fortuan_native PRIVATE
    "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/platform/web/shell.html"
    "--preload-file=${FN_FONT_DIR}@/fonts"
    "-sEXPORTED_RUNTIME_METHODS=ccall,UTF8ToString"
    "-sEXPORTED_FUNCTIONS=_main,_fn_web_paste,_fn_web_drop,_fn_web_opened,_fn_web_resized,_fn_web_stats")
  # headless in Node: the same checks as on Linux, run on the WASM build (real files through NODERAWFS)
  target_link_options(fortuan_native_headless PRIVATE "-sNODERAWFS=1" "-sENVIRONMENT=node")
elseif(APPLE)
  add_executable(fortuan_native MACOSX_BUNDLE platform/mac/main_mac.mm platform/gpu_selftest.cpp)
  set_source_files_properties(platform/mac/main_mac.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  set_target_properties(fortuan_native PROPERTIES
    OUTPUT_NAME "Fortuan Native"
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/platform/mac/Info.plist.in
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION})
  target_link_libraries(fortuan_native PRIVATE fn_core "-framework Cocoa" "-framework QuartzCore" "-framework Metal"
    "-framework CoreVideo" "-framework UniformTypeIdentifiers")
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
endif()
