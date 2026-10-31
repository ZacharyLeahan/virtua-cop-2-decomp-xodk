# M2: our own renderer plug-in for the original PPJ2DD.EXE (HGL_GL.DLL) plus the HGL_CAP.DLL
# screenshot proxy used to compare it with HGL_D3D.DLL. src/render/ is the backend-agnostic core.
set(HGL_CFLAGS -march=i686 -mincoming-stack-boundary=2 -O2 -Wall -Wno-unused-function)

add_library(hgl_gl SHARED
  ${CMAKE_SOURCE_DIR}/src/render/render.c
  ${CMAKE_SOURCE_DIR}/src/render/rgl.c
  hgl_gl.c
  capture.c)
target_compile_options(hgl_gl PRIVATE ${HGL_CFLAGS})
set_target_properties(hgl_gl PROPERTIES PREFIX "" OUTPUT_NAME HGL_GL SUFFIX ".DLL"
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
# --kill-at: the EXE looks up "hFunc"/"hGetDLLName" undecorated
target_link_options(hgl_gl PRIVATE -static-libgcc -Wl,--kill-at -Wl,--image-base,0x62000000)
target_link_libraries(hgl_gl PRIVATE opengl32 gdi32 user32 kernel32)

add_library(hgl_cap SHARED hgl_cap.c capture.c)
target_compile_options(hgl_cap PRIVATE ${HGL_CFLAGS})
set_target_properties(hgl_cap PROPERTIES PREFIX "" OUTPUT_NAME HGL_CAP SUFFIX ".DLL"
  RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})
target_link_options(hgl_cap PRIVATE -static-libgcc -Wl,--kill-at -Wl,--image-base,0x63000000)
target_link_libraries(hgl_cap PRIVATE gdi32 user32 kernel32)
