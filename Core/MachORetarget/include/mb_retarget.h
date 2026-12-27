#ifndef MB_RETARGET_H
#define MB_RETARGET_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "mb_macho_defs.h"
#include "mb_compat_db.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MB_OK = 0,
    MB_ERR_INVALID_ARG = -1,
    MB_ERR_IO = -2,
    MB_ERR_NOT_MACHO = -3,
    MB_ERR_NO_ARM64_SLICE = -4,
    MB_ERR_ENCRYPTED = -5,
    MB_ERR_MALFORMED = -6,
    MB_ERR_NO_HEADER_SPACE = -7,
    MB_ERR_OOM = -8,
    MB_ERR_VERIFY_FAILED = -9
} mb_status_t;

typedef enum {
    MB_TIER_A_NATIVE_READY = 0,   /* 90-100: All dylibs native or shimmed, no hard blockers */
    MB_TIER_B_PARTIAL_SHIM = 1,   /* 65-89: Minor stubs / partial APIs, likely launches */
    MB_TIER_C_EXPERIMENTAL = 2,   /* 35-64: Missing some frameworks/symbols, needs shims */
    MB_TIER_D_UNSUPPORTED = 3     /* <35 or x86_64-only / encrypted */
} mb_compat_tier_t;

typedef struct {
    char             original_path[512];
    char             rewritten_path[512];
    uint32_t         load_cmd;         /* LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB, etc. */
    mb_dylib_class_t classification;
    const char      *notes;
} mb_dylib_entry_t;

typedef struct {
    char            name[256];
    mb_sym_status_t status;
    const char     *reason;
} mb_symbol_entry_t;

typedef struct {
    bool             is_fat;
    bool             has_arm64;
    bool             has_x86_64;
    bool             is_arm64e;
    bool             is_encrypted;
    uint32_t         filetype;
    uint32_t         flags;
    uint32_t         platform;
    uint32_t         minos;
    uint32_t         sdk;
    bool             has_pagezero;
    uint64_t         pagezero_vmaddr;
    uint64_t         pagezero_vmsize;
    bool             has_lc_main;
    uint64_t         entryoff;
    bool             has_id_dylib;
    char             id_dylib[256];
    bool             has_code_signature;
    uint32_t         codesig_off;
    uint32_t         codesig_size;
    uint32_t         header_slack_bytes;
    uint64_t         arm64_slice_offset;
    uint64_t         arm64_slice_size;

    mb_dylib_entry_t  *dylibs;
    size_t             dylib_count;

    mb_symbol_entry_t *symbols;
    size_t             symbol_count;

    size_t             native_dylib_count;
    size_t             shimmed_dylib_count;
    size_t             unsupported_dylib_count;
    size_t             unsupported_symbol_count;
    size_t             partial_symbol_count;
    int                compat_score; /* 0..100 */
    mb_compat_tier_t   compat_tier;
} mb_inspect_report_t;

typedef struct {
    uint32_t    target_platform;        /* Default: MB_PLATFORM_IOS (2) or MB_PLATFORM_IOSSIMULATOR (7) */
    uint32_t    target_minos;           /* Default: iOS 16.0.0 */
    uint32_t    target_sdk;             /* Default: iOS 18.0.0 */
    bool        convert_exec_to_dylib;  /* Convert MH_EXECUTE -> MH_DYLIB + shrink __PAGEZERO + add LC_ID_DYLIB */
    bool        inject_runtime_dylib;   /* Inject LC_LOAD_DYLIB @rpath/MacBridgeRuntime.framework/MacBridgeRuntime */
    bool        inject_default_rpaths;  /* Ensure @executable_path/Frameworks and @loader_path/../Frameworks */
    bool        strip_code_signature;   /* Remove invalidated LC_CODE_SIGNATURE and trim trailing sig blob */
    const char *override_id_dylib;      /* Optional explicit LC_ID_DYLIB name (default: @rpath/<basename>.dylib) */
    const char *runtime_dylib_path;     /* Default: @rpath/MacBridgeRuntime.framework/MacBridgeRuntime */
} mb_retarget_options_t;

typedef struct {
    bool     thinned_fat;
    bool     converted_to_dylib;
    bool     patched_pagezero;
    bool     added_id_dylib;
    bool     patched_platform;
    bool     injected_runtime;
    bool     stripped_signature;
    size_t   rewritten_dylib_count;
    size_t   added_rpath_count;
    uint64_t preserved_entryoff;
    uint32_t final_header_slack;
    char     summary[512];
} mb_retarget_result_t;

typedef struct {
    bool     passed;
    size_t   error_count;
    size_t   warning_count;
    char     messages[32][256];
    size_t   message_count;
} mb_verify_report_t;

/* Initialize options with safe iOS sideloading defaults */
void mb_retarget_options_default(mb_retarget_options_t *opts);

/* Inspect a Mach-O buffer or file (supports FAT & thin arm64 binaries) */
mb_status_t mb_inspect_buffer(const uint8_t *data, size_t size, mb_inspect_report_t *report);
mb_status_t mb_inspect_file(const char *path, mb_inspect_report_t *report);
void        mb_inspect_report_free(mb_inspect_report_t *report);

/* Retarget a Mach-O buffer (allocates new buffer in *out_data / *out_size; caller frees) */
mb_status_t mb_retarget_buffer(
    const uint8_t               *in_data,
    size_t                       in_size,
    const char                  *binary_name,
    const mb_retarget_options_t *opts,
    uint8_t                    **out_data,
    size_t                      *out_size,
    mb_retarget_result_t        *result);

/* Retarget a file on disk to out_path */
mb_status_t mb_retarget_file(
    const char                  *in_path,
    const char                  *out_path,
    const mb_retarget_options_t *opts,
    mb_retarget_result_t        *result);

/* Preflight dyld4 verification on a retargeted iOS Mach-O buffer or file */
mb_status_t mb_verify_ios_buffer(const uint8_t *data, size_t size, bool expect_dylib, mb_verify_report_t *report);
mb_status_t mb_verify_ios_file(const char *path, bool expect_dylib, mb_verify_report_t *report);

/* Utilities */
const char *mb_status_string(mb_status_t st);
const char *mb_platform_name(uint32_t platform);
const char *mb_filetype_name(uint32_t filetype);
const char *mb_tier_name(mb_compat_tier_t tier);

#ifdef __cplusplus
}
#endif

#endif /* MB_RETARGET_H */
