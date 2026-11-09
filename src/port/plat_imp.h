/* Import table record, binary compatible with port.h's PortImport {iat_va, dll, name, fn}. */
#ifndef PLAT_IMP_H
#define PLAT_IMP_H
#include <stdint.h>
typedef struct {
    uint32_t    iat_va;
    const char *dll, *name;
    void       *fn;
} PortImportRec;
typedef struct { uint32_t thunk_va, iat_va; } PortThunk;   /* `jmp [iat_va]` stub at thunk_va in the exe's .text */
extern const PortThunk port_thunks[];
extern const unsigned port_thunks_n;
extern PortImportRec port_imports[];
extern const unsigned port_imports_n;
void plat_log(const char *fmt, ...);
void *plat_import_by_name(const char *dll, const char *name);
#endif
