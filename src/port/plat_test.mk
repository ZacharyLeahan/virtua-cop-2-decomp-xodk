# Isolation build of the platform layer (not part of CMakeLists.txt, which port-core owns).
#   make -f src/port/plat_test.mk -C <repo copy> ; run: Xvfb :97 & DISPLAY=:97 SDL_AUDIODRIVER=dummy ./build-plat/plat_test <VCOP2 dir>
CC      ?= gcc
CFLAGS  += -m32 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-misleading-indentation -fno-strict-aliasing -fno-omit-frame-pointer
SDL      = $(shell pkg-config --cflags --libs sdl2 2>/dev/null || echo -I/usr/include/SDL2 -lSDL2)
OUT      = build-plat
SRC      = src/port/plat_test.c src/port/plat_sdl.c src/port/imports_core.c src/port/imports_pe.c src/port/imports_user.c src/port/imports_dialog.c \
           src/port/imports_dinput.c src/port/imports_dsound.c src/port/audio_music.c src/port/plat_overlay.c src/port/plat_autoplay.c src/port/imports_table.c src/render/render.c src/render/rgl.c

$(OUT)/plat_test: $(SRC) $(wildcard src/port/*.h src/render/*.h)
	mkdir -p $(OUT)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(SDL) -lm -ldl
