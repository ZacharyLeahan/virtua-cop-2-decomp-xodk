/* Math helpers, 0x404000-0x405100. */
#include "game.h"

/* The angle is a 16-bit binary angle (0x10000 = 360 deg). The sine table has one float per 4 angle
 * units (g_sinTable, 0x492a10); cos reads the same table a quarter turn further on (0x496a10).
 * Linear interpolation between neighbours with the fraction table g_lutFrac[angle & 3].
 * Returns in ST0 at full x87 precision (MSVC float return), hence long double. */
long double __cdecl re_Math_SinLut(short angle)
{
    uint32_t i = ((int)angle & 0xfffc) >> 2;
    return ((long double)g_sinTable[i + 1] - g_sinTable[i]) * g_lutFrac[angle & 3] + g_sinTable[i];
}

long double __cdecl re_Math_CosLut(short angle)
{
    uint32_t i = ((int)angle & 0xfffc) >> 2;
    return ((long double)g_cosTable[i + 1] - g_cosTable[i]) * g_lutFrac[angle & 3] + g_cosTable[i];
}
