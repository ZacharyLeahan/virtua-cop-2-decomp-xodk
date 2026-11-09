/* VC2_WASM: prototypes that port-audio's plat_sdl.c calls before its own extern block (gcc accepts the implicit declaration, clang errors).
 * Force-included for plat_sdl.c only (cmake/port_wasm.cmake) so that file stays untouched. */
extern void plat_ov_text_draw(int ww, int wh);
extern void plat_ov_shutdown(void);
