cmake_minimum_required(VERSION 3.20)
# Configure with: cmake -G Ninja -B build -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-i686-mingw.cmake
project(vc2re C)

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

add_library(vc2re SHARED
  src/harness/main.c
  src/harness/patch.c
  src/harness/clock.c
  src/harness/input.c
  src/harness/arena.c
  src/harness/statehash.c
  src/harness/drawhash.c
  src/harness/hooks.c
  ${VC2_GAME_SOURCES})
target_compile_options(vc2re PRIVATE ${VC2_CFLAGS})
set_target_properties(vc2re PROPERTIES PREFIX "" OUTPUT_NAME vc2re)
# fixed image base well away from the EXE (0x400000-0x83f000) and the 0x10000000 plug-ins
target_link_options(vc2re PRIVATE -static-libgcc -Wl,--image-base,0x61000000)
target_link_libraries(vc2re PRIVATE kernel32 user32)

add_library(dinput_proxy SHARED src/proxy/dinput_proxy.c src/proxy/dinput.def)
target_compile_options(dinput_proxy PRIVATE ${VC2_CFLAGS})
set_target_properties(dinput_proxy PROPERTIES PREFIX "" OUTPUT_NAME dinput)
target_link_options(dinput_proxy PRIVATE -static-libgcc -Wl,--kill-at)
target_link_libraries(dinput_proxy PRIVATE vc2re kernel32 user32)

# M2 renderer plug-in (HGL_GL.DLL) and capture proxy (HGL_CAP.DLL)
add_subdirectory(src/hgl_gl)
