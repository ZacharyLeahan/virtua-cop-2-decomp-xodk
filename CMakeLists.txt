cmake_minimum_required(VERSION 3.20)
# Configure with: cmake -G Ninja -B build -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-i686-mingw.cmake
project(vc2re C)

option(VC2_PORT "Build the native Linux i386 port (target vc2port) instead of the mingw hook DLL" OFF)
option(VC2_WASM "Build the Emscripten/WebAssembly port (use with emcmake)" OFF)
if(VC2_WASM)
  include(cmake/port_wasm.cmake)
  return()
endif()
if(VC2_PORT)
  include(cmake/port.cmake)
  return()
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "vc2re must be built for 32-bit x86 (use cmake/toolchain-i686-mingw.cmake)")
endif()
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

# Code generation must stay compatible with the MSVC 4/5 code we are spliced into:
#  - x87 only (no SSE), same float semantics as the original: -mfpmath=387 -mno-sse
#  - the original only keeps 4-byte stack alignment: -mincoming-stack-boundary=2
#  - decompiled code type-puns freely: -fno-strict-aliasing
set(VC2_CFLAGS -march=i686 -mfpmath=387 -mno-sse -mincoming-stack-boundary=2
    -fno-strict-aliasing -fwrapv -Wall -Wno-unused-function)

# every src/game/*.c is part of the replacement DLL (bulk-decomp lanes add files freely)
file(GLOB VC2_GAME_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/game/*.c)

# Lane SYS: the game logic below these functions reads stale stack bytes (e.g. 0x442930, see docs/decomp-sys.md s.6), so
# their frames must not add padding or realignment: MSVC pushes arguments with no alignment. Use a 4-byte preferred stack
# boundary for the SYS files, no coverage probes in the normal build (-DSYS_COVERAGE adds them), and PUSHCALL1 (sys.h)
# / naked dispatchers where the exact call depth matters.
# (not the loaders_*.c files: they call Win32/Wine APIs, which want a 16-byte aligned stack; with the 4-byte boundary
# FindFirstFileA in PgStg_LoadAll found nothing)
file(GLOB VC2_SYS_SOURCES ${CMAKE_SOURCE_DIR}/src/game/mode_*.c ${CMAKE_SOURCE_DIR}/src/game/input_decode.c
     ${CMAKE_SOURCE_DIR}/src/game/task_alloc.c)
set_source_files_properties(${VC2_SYS_SOURCES} PROPERTIES COMPILE_OPTIONS "-mpreferred-stack-boundary=2")
# Lane ACT (actor callbacks): same reason; no sibling-call jumps either, so callees run at the original call depth.
file(GLOB VC2_ACT_SOURCES ${CMAKE_SOURCE_DIR}/src/game/act_*.c)
set_source_files_properties(${VC2_ACT_SOURCES} PROPERTIES COMPILE_OPTIONS "-mpreferred-stack-boundary=2;-fno-optimize-sibling-calls")
# Lane MISC (coverage-driven batch): same stale-stack reasons as SYS/ACT.
file(GLOB VC2_MISC_SOURCES ${CMAKE_SOURCE_DIR}/src/game/misc_*.c)
set_source_files_properties(${VC2_MISC_SOURCES} PROPERTIES COMPILE_OPTIONS "-mpreferred-stack-boundary=2;-fno-optimize-sibling-calls")

add_library(vc2re SHARED
  src/harness/main.c
  src/harness/patch.c
  src/harness/clock.c
  src/harness/input.c
  src/harness/wmcmd.c
  src/harness/poke.c
  src/harness/arena.c
  src/harness/statehash.c
  src/harness/drawhash.c
  src/harness/hooks.c
  src/harness/coverage.c
  ${VC2_GAME_SOURCES})
target_compile_options(vc2re PRIVATE ${VC2_CFLAGS})
set_target_properties(vc2re PROPERTIES PREFIX "" OUTPUT_NAME vc2re)
# fixed image base well away from the EXE (0x400000-0x83f000) and the 0x10000000 plug-ins
target_link_options(vc2re PRIVATE -static-libgcc -Wl,--image-base,0x61000000)
target_link_libraries(vc2re PRIVATE kernel32 user32 winmm)

add_library(dinput_proxy SHARED src/proxy/dinput_proxy.c src/proxy/dinput.def)
target_compile_options(dinput_proxy PRIVATE ${VC2_CFLAGS})
set_target_properties(dinput_proxy PROPERTIES PREFIX "" OUTPUT_NAME dinput)
target_link_options(dinput_proxy PRIVATE -static-libgcc -Wl,--kill-at)
target_link_libraries(dinput_proxy PRIVATE vc2re kernel32 user32)

# M2 renderer plug-in (HGL_GL.DLL) and capture proxy (HGL_CAP.DLL)
add_subdirectory(src/hgl_gl)
