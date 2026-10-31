/* Screenshot helpers shared by HGL_GL.DLL and the HGL_CAP.DLL capture proxy. */
#ifndef HGL_CAPTURE_H
#define HGL_CAPTURE_H
#include <windows.h>
#include <stdint.h>

/* write a 24-bit BMP from bottom-up RGBA8 rows */
int cap_write_bmp(const char *path, const uint8_t *rgba, int w, int h);
/* grab the client area of hwnd from the screen (what is actually shown) into a BMP */
int cap_grab_window(HWND hwnd, const char *path);
/* parse "100,200,300" or "100-1000/100" lists; returns 1 if n is in the list */
int cap_in_list(const char *list, unsigned n);

#endif
