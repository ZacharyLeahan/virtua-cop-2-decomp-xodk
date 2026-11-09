# vc2port for WebAssembly (M6). Configure with the Emscripten toolchain (emsdk activated):
#   emcmake cmake -G Ninja -S . -B build-wasm -DVC2_WASM=ON ; ninja -C build-wasm
# Same sources as the native port (cmake/port.cmake) compiled with -DVC2_PORT -DVC2_WASM. See docs/port.md "WASM".
set(VC2_WASM_CFLAGS -DVC2_PORT -DVC2_WASM -DRGL_GLES -fno-strict-aliasing -fwrapv -ffp-contract=off -w
    -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-function-pointer-types
    -I${CMAKE_SOURCE_DIR}/src/port/compat -I${CMAKE_SOURCE_DIR}/src/port -I${CMAKE_SOURCE_DIR}/src/generated -sUSE_SDL=2)
file(GLOB VC2W_GAME CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/game/*.c)
file(GLOB VC2W_PORT CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/port/*.c)
list(FILTER VC2W_PORT EXCLUDE REGEX "plat_test\\.c$")   # wasm-replay: core_replay.c is built for wasm too (node replay proof, docs/port.md "wasm-replay")
file(GLOB VC2W_RENDER CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/render/*.c)
set_property(SOURCE ${VC2W_GAME} APPEND PROPERTY COMPILE_OPTIONS "-include;windows.h")
set_source_files_properties(${CMAKE_SOURCE_DIR}/src/port/plat_sdl.c PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_SOURCE_DIR}/src/port/wasm_decls.h")
add_executable(vc2port ${VC2W_GAME} ${VC2W_PORT} ${VC2W_RENDER} ${CMAKE_SOURCE_DIR}/src/generated/port_table.c)
target_compile_options(vc2port PRIVATE ${VC2_WASM_CFLAGS})
# Memory layout: the exe data image lives at linear addresses 0x400000..0x830000 (MEM()/GF() use the original VAs as pointers), so
# static data/stack start above it (--global-base=0x1000000, stack after the data), initial memory is big enough to contain the image.
target_link_options(vc2port PRIVATE -sUSE_SDL=2 -sFULL_ES3=1 -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=268435456 -sSTACK_SIZE=1048576 -Wl,--global-base=16777216
    -sALLOW_TABLE_GROWTH=1 -sEMULATE_FUNCTION_POINTER_CASTS=1 --profiling-funcs -Wl,--wrap=SDL_GL_SetAttribute -Wl,--wrap=LoadLibraryA -Wl,--wrap=GetProcAddress -Wl,--wrap=FreeLibrary -Wl,--wrap=mciSendCommandA -sNO_EXIT_RUNTIME=1 -sASSERTIONS=1 -sERROR_ON_UNDEFINED_SYMBOLS=0 -sWARN_ON_UNDEFINED_SYMBOLS=1
    -sFORCE_FILESYSTEM=1 -lnodefs.js -sENVIRONMENT=web,worker,node -sEXPORTED_FUNCTIONS=_main -sEXPORTED_RUNTIME_METHODS=FS,callMain)
target_link_options(vc2port PRIVATE --pre-js ${CMAKE_SOURCE_DIR}/src/port/wasm_pre.js)   # node: mount $VC2_GAMEDIR_HOST (NODEFS) at /game, forward VC2_* env
set_property(TARGET vc2port APPEND PROPERTY LINK_DEPENDS ${CMAKE_SOURCE_DIR}/src/port/wasm_pre.js)
set_target_properties(vc2port PROPERTIES SUFFIX ".js")
# the page (bring-your-own-files upload) next to the .js/.wasm
add_custom_command(TARGET vc2port POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${CMAKE_SOURCE_DIR}/src/port/wasm_shell.html ${CMAKE_BINARY_DIR}/index.html)
