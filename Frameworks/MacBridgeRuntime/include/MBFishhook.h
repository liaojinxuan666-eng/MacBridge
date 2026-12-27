#ifndef MB_FISHHOOK_H
#define MB_FISHHOOK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *name;        /* C symbol name without leading underscore, e.g. "exit", "open" */
    void       *replacement; /* Replacement function pointer */
    void      **replaced;    /* Optional out-pointer receiving original function pointer */
} mb_rebinding_t;

/*
 * Rebind lazy & non-lazy symbol pointers across all currently loaded Mach-O images
 * and register a dyld add-image callback so newly dlopen()'d guest binaries are hooked too.
 * Returns 0 on success, -1 on failure.
 */
int mb_rebind_symbols(const mb_rebinding_t *rebindings, size_t count);

/*
 * Rebind symbol pointers inside one specific loaded Mach-O image (ideal for scoping hooks
 * strictly to guest .mbapp binaries without touching the iOS host app's own libc calls!).
 */
int mb_rebind_symbols_image(const void *header, intptr_t slide,
                            const mb_rebinding_t *rebindings, size_t count);

#ifdef __cplusplus
}
#endif

#endif /* MB_FISHHOOK_H */
