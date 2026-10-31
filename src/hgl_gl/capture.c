#include "capture.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cap_write_bmp(const char *path, const uint8_t *rgba, int w, int h)
{
    BITMAPFILEHEADER fh;
    BITMAPINFOHEADER ih;
    int stride = (w * 3 + 3) & ~3, x, y;
    uint8_t *row;
    FILE *f = fopen(path, "wb");
    if (!f) return 1;
    memset(&fh, 0, sizeof fh); memset(&ih, 0, sizeof ih);
    fh.bfType = 0x4d42;
    fh.bfOffBits = sizeof fh + sizeof ih;
    fh.bfSize = fh.bfOffBits + (DWORD)stride * h;
    ih.biSize = sizeof ih; ih.biWidth = w; ih.biHeight = h; ih.biPlanes = 1; ih.biBitCount = 24;
    ih.biCompression = BI_RGB; ih.biSizeImage = (DWORD)stride * h;
    fwrite(&fh, sizeof fh, 1, f); fwrite(&ih, sizeof ih, 1, f);
    row = (uint8_t *)calloc(1, stride);
    for (y = 0; y < h; y++) {
        const uint8_t *s = rgba + (size_t)y * w * 4;
        for (x = 0; x < w; x++) { row[x * 3] = s[x * 4 + 2]; row[x * 3 + 1] = s[x * 4 + 1]; row[x * 3 + 2] = s[x * 4]; }
        fwrite(row, stride, 1, f);
    }
    free(row);
    fclose(f);
    return 0;
}

int cap_grab_window(HWND hwnd, const char *path)
{
    RECT rc;
    POINT pt = {0, 0};
    HDC scr, mem;
    HBITMAP bmp, old;
    BITMAPINFO bi;
    uint8_t *bits = NULL, *rgba;
    int w, h, i, ret = 1;
    if (!GetClientRect(hwnd, &rc)) return 1;
    ClientToScreen(hwnd, &pt);
    w = rc.right; h = rc.bottom;
    if (w <= 0 || h <= 0) return 1;
    scr = GetDC(NULL);
    mem = CreateCompatibleDC(scr);
    memset(&bi, 0, sizeof bi);
    bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = h;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    bmp = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
    if (bmp && bits) {
        old = (HBITMAP)SelectObject(mem, bmp);
        BitBlt(mem, 0, 0, w, h, scr, pt.x, pt.y, SRCCOPY);
        GdiFlush();
        rgba = (uint8_t *)malloc((size_t)w * h * 4);
        if (rgba) {   /* DIB is BGRA bottom-up */
            for (i = 0; i < w * h; i++) {
                rgba[i * 4] = bits[i * 4 + 2]; rgba[i * 4 + 1] = bits[i * 4 + 1];
                rgba[i * 4 + 2] = bits[i * 4]; rgba[i * 4 + 3] = 255;
            }
            ret = cap_write_bmp(path, rgba, w, h);
            free(rgba);
        }
        SelectObject(mem, old);
        DeleteObject(bmp);
    }
    DeleteDC(mem);
    ReleaseDC(NULL, scr);
    return ret;
}

int cap_in_list(const char *list, unsigned n)
{
    const char *p = list;
    while (p && *p) {
        char *e;
        unsigned a = (unsigned)strtoul(p, &e, 10), b = a, step = 1;
        if (e == p) { p++; continue; }
        p = e;
        if (*p == '-') { b = (unsigned)strtoul(p + 1, &e, 10); p = e; if (*p == '/') { step = (unsigned)strtoul(p + 1, &e, 10); p = e; } }
        if (step == 0) step = 1;
        if (n >= a && n <= b && (n - a) % step == 0) return 1;
        while (*p == ',' || *p == ' ') p++;
    }
    return 0;
}
