#ifndef MB_COMPAT_DB_H
#define MB_COMPAT_DB_H

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MB_DYLIB_CLASS_NATIVE_IOS = 0,       /* Exists natively on iOS at exact path */
    MB_DYLIB_CLASS_REWRITE_SHARED = 1,   /* Shared Apple framework whose macOS /Versions/X/ path maps to flat iOS path */
    MB_DYLIB_CLASS_SHIM_PROVIDED = 2,    /* macOS-only framework provided by MacBridge shim (@rpath/MacBridge*.framework) */
    MB_DYLIB_CLASS_BUNDLED_APP = 3,      /* @executable_path / @loader_path / @rpath bundled library */
    MB_DYLIB_CLASS_HOMEBREW_LOCAL = 4,   /* /opt/homebrew or /usr/local library (mapped to @rpath/mac_libs/) */
    MB_DYLIB_CLASS_UNSUPPORTED = 5       /* macOS-only framework/library without shim yet */
} mb_dylib_class_t;

typedef enum {
    MB_SYM_STATUS_SUPPORTED = 0,         /* Present on iOS or implemented by MacBridge shim */
    MB_SYM_STATUS_PARTIAL = 1,           /* Stubbed or limited on sandboxed iOS */
    MB_SYM_STATUS_UNSUPPORTED = 2        /* Known incompatible/missing macOS-only symbol */
} mb_sym_status_t;

typedef struct {
    mb_dylib_class_t classification;
    char             rewritten_path[512];
    const char      *notes;
} mb_dylib_resolution_t;

/*
 * Resolve a macOS LC_LOAD_DYLIB install name to its iOS/MacBridge target.
 * Returns true if the path should be rewritten in the Mach-O header.
 */
bool mb_resolve_dylib_path(const char *macos_path, mb_dylib_resolution_t *out);

/*
 * Classify an external symbol imported by a macOS ARM64 binary.
 */
mb_sym_status_t mb_classify_symbol(const char *symbol_name, const char **out_reason);

/* Human-readable enum names */
const char *mb_dylib_class_name(mb_dylib_class_t cls);
const char *mb_sym_status_name(mb_sym_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* MB_COMPAT_DB_H */
