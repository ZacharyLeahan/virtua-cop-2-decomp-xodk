# vc2port: native Linux i386 build of the decomp (M5). Configure with
#   cmake -G Ninja -S . -B build-port -DVC2_PORT=ON        (gcc -m32; separate build dir, mingw build untouched)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -m32")
set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -m32")
set(VC2_PORT_CFLAGS -DVC2_PORT -march=i686 -mfpmath=387 -mno-sse -mincoming-stack-boundary=2
    -fno-strict-aliasing -fwrapv -fno-pie -Wall -Wno-unused-function -Wno-unknown-pragmas -Wno-attributes -w
    -fcommon -I${CMAKE_SOURCE_DIR}/src/port/compat -I${CMAKE_SOURCE_DIR}/src/port -I${CMAKE_SOURCE_DIR}/src/generated)
file(GLOB VC2P_GAME CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/game/*.c)
file(GLOB VC2P_PORT CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/port/*.c)
list(FILTER VC2P_PORT EXCLUDE REGEX "plat_test\\.c$")   # port-plat standalone test program has its own main()
file(GLOB VC2P_RENDER CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/render/*.c)
# same per-file flags as the hook build
file(GLOB VC2P_SYS ${CMAKE_SOURCE_DIR}/src/game/mode_*.c ${CMAKE_SOURCE_DIR}/src/game/input_decode.c ${CMAKE_SOURCE_DIR}/src/game/task_alloc.c)
set_source_files_properties(${VC2P_SYS} PROPERTIES COMPILE_OPTIONS "-mpreferred-stack-boundary=2")
file(GLOB VC2P_ACT ${CMAKE_SOURCE_DIR}/src/game/act_*.c ${CMAKE_SOURCE_DIR}/src/game/misc_*.c)
set_source_files_properties(${VC2P_ACT} PROPERTIES COMPILE_OPTIONS "-mpreferred-stack-boundary=2;-fno-optimize-sibling-calls")
set_property(SOURCE ${VC2P_GAME} APPEND PROPERTY COMPILE_OPTIONS "-include;windows.h")
add_executable(vc2port ${VC2P_GAME} ${VC2P_PORT} ${VC2P_RENDER} ${CMAKE_SOURCE_DIR}/src/generated/port_table.c)
target_compile_options(vc2port PRIVATE ${VC2_PORT_CFLAGS})
# keep the low 256 MB free: the exe image lives at 0x400000..0x8xxxxx
target_link_options(vc2port PRIVATE -no-pie -Wl,-Ttext-segment=0x10000000 -Wl,--warn-unresolved-symbols)
target_link_options(vc2port PRIVATE -Wl,--wrap=LoadLibraryA -Wl,--wrap=GetProcAddress -Wl,--wrap=FreeLibrary -Wl,--wrap=mciSendCommandA)   # port-replay: PG_STG placement (core_replay.c)
# SDL2 + GL (32-bit): apt install libsdl2-dev:i386 libgl-dev:i386 (dpkg --add-architecture i386)
find_path(VC2P_SDL_INC SDL2/SDL.h PATHS /usr/include /usr/include/i386-linux-gnu)
target_include_directories(vc2port PRIVATE ${VC2P_SDL_INC})
target_link_libraries(vc2port PRIVATE SDL2 GL dl pthread m)
# ELF has no leading underscore on C symbols; the asm in src/game spells them with one (list made by tools/gen_port_alias.py)
file(STRINGS ${CMAKE_SOURCE_DIR}/cmake/port_alias.txt VC2P_ALIASES)
if(CMAKE_C_FLAGS MATCHES "VC2_PORTNC($| |2)")   # wasm-render: the near-clip C replaces the asm entry, no alias for it
  list(FILTER VC2P_ALIASES EXCLUDE REGEX "^re_R3d_NearClipSubdivide=")
endif()
foreach(a ${VC2P_ALIASES})
  target_link_options(vc2port PRIVATE "-Wl,--defsym,${a}")
endforeach()
