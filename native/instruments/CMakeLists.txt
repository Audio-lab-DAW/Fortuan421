# The native instruments (task NB2): Kick, Drum kit, Psy Bass, Acid, Analog. Builds on its own (no sound card, no
# SDK, no cargo):  cmake -S native/instruments -B build-inst && cmake --build build-inst && build-inst/inst_check
# The engine (task NB) links the object library al_instruments (every instrument registers itself by preset key).
cmake_minimum_required(VERSION 3.20)
project(audiolab_instruments LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(AL_NATIVE ${CMAKE_CURRENT_SOURCE_DIR}/..)
# an OBJECT library, so the linker keeps every instrument's registration
add_library(al_instruments OBJECT kick.cpp drumkit.cpp analog.cpp psybass.cpp acid.cpp
  plant.cpp quasar.cpp sfx.cpp pzdrums.cpp sbass.cpp perc.cpp sampler.cpp venom.cpp wtab.cpp growl.cpp fractal.cpp particle_fm.cpp bounce.cpp emit.cpp vgrain.cpp grid.cpp fm6.cpp vx_synth.cpp vx_kit.cpp xs_inst.cpp
  acen.cpp)   # task NI: the rest of the app's instruments; task AS3: Proxima Centauri (acen)
# the Kick's hit (engine/core/inst_kick.h) uses the browser's maths functions: LLVM libc, header only (as al_jsmath)
target_include_directories(al_instruments PUBLIC ${AL_NATIVE}/third_party/llvm-libc ${AL_NATIVE}/third_party/llvm-libc/include)
target_compile_definitions(al_instruments PUBLIC LIBC_NAMESPACE=__llvm_libc_al)
if(MSVC)   # task NB W1: clang-cl (the rule comes from the parent's /clang: options; -Wall would mean every warning there)
  target_compile_options(al_instruments PRIVATE /clang:-ffp-contract=off /clang:-fno-fast-math)
else()
  target_compile_options(al_instruments PRIVATE -ffp-contract=off -fno-fast-math -Wall -Wextra -Wno-unused-parameter)
endif()
add_executable(inst_check tests/inst_check.cpp $<TARGET_OBJECTS:al_instruments>)
target_include_directories(inst_check PRIVATE ${AL_NATIVE}/third_party/llvm-libc ${AL_NATIVE}/third_party/llvm-libc/include)
target_compile_definitions(inst_check PRIVATE LIBC_NAMESPACE=__llvm_libc_al)
# task QS2: Quasar's own checks (chirp, spin, clicks, Fates, rates, CPU)
add_executable(quasar_check tests/quasar_check.cpp $<TARGET_OBJECTS:al_instruments>)
target_include_directories(quasar_check PRIVATE ${AL_NATIVE}/third_party/llvm-libc ${AL_NATIVE}/third_party/llvm-libc/include)
target_compile_definitions(quasar_check PRIVATE LIBC_NAMESPACE=__llvm_libc_al)
# task AS3: Proxima Centauri's own checks (pattern, Pulse hits, the Reactor's knobs, mono, clicks, rates, CPU)
add_executable(acen_check tests/acen_check.cpp $<TARGET_OBJECTS:al_instruments>)
target_include_directories(acen_check PRIVATE ${AL_NATIVE}/third_party/llvm-libc ${AL_NATIVE}/third_party/llvm-libc/include)
target_compile_definitions(acen_check PRIVATE LIBC_NAMESPACE=__llvm_libc_al)
