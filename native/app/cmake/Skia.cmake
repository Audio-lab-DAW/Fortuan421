# Fortuan Native (task NUI stage 3): the prebuilt Skia as one CMake target, fn_skia.
# skia-pack (native/app/skia.lock) puts the libraries in out/Release-<os>-<arch>/. Every library there is linked (the
# unused ones cost nothing: the linker only pulls what is referenced). The defines must match how Skia was built,
# because some public classes change layout with them (GrBackendRenderTarget with SK_DIRECT3D, for one).
file(GLOB _skia_out LIST_DIRECTORIES true "${SKIA_DIR}/out/Release-*")
list(LENGTH _skia_out _n)
if(NOT _n EQUAL 1)
  message(FATAL_ERROR "expected one out/Release-* folder in ${SKIA_DIR}, found: ${_skia_out}")
endif()
set(SKIA_LIB_DIR "${_skia_out}" CACHE INTERNAL "")
if(WIN32)
  file(GLOB _skia_libs "${SKIA_LIB_DIR}/*.lib")
else()
  file(GLOB _skia_libs "${SKIA_LIB_DIR}/*.a")
endif()
# modules we never use (and that would only add link time)
list(FILTER _skia_libs EXCLUDE REGEX "(dng_sdk|piex|skottie|sksg|svg|skresources|jsonreader)")

add_library(fn_skia INTERFACE)
target_include_directories(fn_skia SYSTEM INTERFACE "${SKIA_DIR}")
target_compile_definitions(fn_skia INTERFACE SK_GANESH SK_SHAPER_HARFBUZZ_AVAILABLE
  SK_SHAPER_UNICODE_AVAILABLE SK_SHAPER_PRIMITIVE_AVAILABLE SK_UNICODE_AVAILABLE)
if(EMSCRIPTEN)
  # skia-pack's WASM build: WebGL 2, wasm longjmp, no exceptions; fonts come bundled (no system font manager)
  target_compile_definitions(fn_skia INTERFACE SK_GL SK_SUPPORT_GPU=1)
  target_compile_options(fn_skia INTERFACE -sSUPPORT_LONGJMP=wasm $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>)
  target_link_libraries(fn_skia INTERFACE ${_skia_libs})
  target_link_options(fn_skia INTERFACE -sSUPPORT_LONGJMP=wasm -sUSE_WEBGL2=1 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -sSTACK_SIZE=1MB)
elseif(APPLE)
  target_compile_definitions(fn_skia INTERFACE SK_METAL SK_GL)
  target_link_libraries(fn_skia INTERFACE ${_skia_libs} "-framework CoreFoundation" "-framework CoreGraphics"
    "-framework CoreText" "-framework CoreServices" "-framework Metal" "-framework OpenGL" "-framework AppKit")
elseif(WIN32)
  target_compile_definitions(fn_skia INTERFACE SK_DIRECT3D SK_GL NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  target_link_libraries(fn_skia INTERFACE ${_skia_libs} d3d12 dxgi d3dcompiler dwrite opengl32 fontsub usp10 user32 gdi32
    ole32 oleaut32 uuid windowscodecs advapi32)
else()
  # skia-pack's Linux build: gcc, old std::string ABI, no RTTI, no exceptions
  target_compile_definitions(fn_skia INTERFACE SK_GL _GLIBCXX_USE_CXX11_ABI=0)
  target_compile_options(fn_skia INTERFACE $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(FONTCONFIG REQUIRED IMPORTED_TARGET fontconfig)
  target_link_libraries(fn_skia INTERFACE -Wl,--start-group ${_skia_libs} -Wl,--end-group PkgConfig::FONTCONFIG
    pthread dl)
endif()
