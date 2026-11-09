/* VC2_PORT: exe-internal CRT routines the game C calls by address (see NATIVE in tools/gen_port_calls.py). Owner: port-core. */
#include <string.h>
void __attribute__((cdecl)) port_crt_ret(void) {}
char *__attribute__((cdecl)) port_crt_strrchr(const char *s, int c) { return strrchr(s, c); }   /* 0x448830 _strrchr */
