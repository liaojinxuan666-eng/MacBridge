#include "mb_retarget.h"
#include "test_macho_builder.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

static int g_passed = 0;

#define ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void test_macos_appkit_full_retarget(void) {
    printf("[TEST] macOS AppKit ARM64 executable -> iOS MH_DYLIB full retarget...\n");
    test_macho_spec_t spec;
    test_spec_init_macos_app(&spec);
    spec.dylibs[0] = "/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit";
    spec.dylibs[1] = "/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation";
    spec.dylibs[2] = "/System/Library/Frameworks/CoreServices.framework/Versions/A/CoreServices";
    spec.dylibs[3] = "/opt/homebrew/lib/libpng16.16.dylib";
    spec.dylibs[4] = "/usr/lib/libSystem.B.dylib";
    spec.dylib_count = 5;
    spec.chained_imports[0] = "_NSApplicationMain";
    spec.chained_imports[1] = "_OBJC_CLASS_$_NSWindow";
    spec.chained_imports[2] = "_OBJC_CLASS_$_NSButton";
    spec.chained_imports[3] = "_printf";
    spec.chained_import_count = 4;

    size_t in_sz = 0;
    uint8_t *in_buf = test_build_macho(&spec, &in_sz);

    /* Inspect original */
    mb_inspect_report_t pre;
    ASSERT_TRUE(mb_inspect_buffer(in_buf, in_sz, &pre) == MB_OK);
    ASSERT_TRUE(pre.has_arm64 && !pre.is_fat);
    ASSERT_TRUE(pre.filetype == MB_MH_EXECUTE);
    ASSERT_TRUE(pre.platform == MB_PLATFORM_MACOS);
    ASSERT_TRUE(pre.has_pagezero && pre.pagezero_vmsize == MB_EXEC_TEXT_VMADDR);
    ASSERT_TRUE(pre.has_code_signature);
    ASSERT_TRUE(pre.symbol_count == 4);
    ASSERT_TRUE(pre.unsupported_dylib_count == 0);
    ASSERT_TRUE(pre.compat_score >= 90);
    ASSERT_TRUE(pre.compat_tier == MB_TIER_A_NATIVE_READY);
    mb_inspect_report_free(&pre);

    /* Retarget */
    mb_retarget_options_t opts;
    mb_retarget_options_default(&opts);
    uint8_t *out_buf = NULL;
    size_t out_sz = 0;
    mb_retarget_result_t res;
    ASSERT_TRUE(mb_retarget_buffer(in_buf, in_sz, "MacCalc", &opts, &out_buf, &out_sz, &res) == MB_OK);
    ASSERT_TRUE(res.converted_to_dylib);
    ASSERT_TRUE(res.patched_pagezero);
    ASSERT_TRUE(res.added_id_dylib);
    ASSERT_TRUE(res.patched_platform);
    ASSERT_TRUE(res.injected_runtime);
    ASSERT_TRUE(res.stripped_signature);
    ASSERT_TRUE(res.rewritten_dylib_count == 4); /* AppKit, Foundation, CoreServices, libpng16 */
    ASSERT_TRUE(res.preserved_entryoff == 0x3F00);
    ASSERT_TRUE(out_sz < in_sz); /* Trailing 256B code signature stripped */

    /* Strict iOS dyld4 verification */
    mb_verify_report_t vrep;
    ASSERT_TRUE(mb_verify_ios_buffer(out_buf, out_sz, true, &vrep) == MB_OK);
    ASSERT_TRUE(vrep.passed && vrep.error_count == 0 && vrep.warning_count == 0);

    /* Re-inspect patched output to verify exact paths & fields */
    mb_inspect_report_t post;
    ASSERT_TRUE(mb_inspect_buffer(out_buf, out_sz, &post) == MB_OK);
    ASSERT_TRUE(post.filetype == MB_MH_DYLIB);
    ASSERT_TRUE(post.platform == MB_PLATFORM_IOS);
    ASSERT_TRUE(post.minos == MB_MAKE_VERSION(16, 0, 0));
    ASSERT_TRUE(post.pagezero_vmaddr == MB_PATCHED_PAGEZERO_VMADDR);
    ASSERT_TRUE(post.pagezero_vmsize == MB_PATCHED_PAGEZERO_VMSIZE);
    ASSERT_TRUE(post.has_id_dylib && strcmp(post.id_dylib, "@rpath/MacCalc.dylib") == 0);
    ASSERT_TRUE(!post.has_code_signature);

    bool found_appkit_shim = false, found_flat_foundation = false, found_brew_remap = false, found_runtime = false;
    for (size_t i = 0; i < post.dylib_count; ++i) {
        const char *p = post.dylibs[i].original_path;
        if (strcmp(p, "@rpath/MacBridgeAppKit.framework/MacBridgeAppKit") == 0) found_appkit_shim = true;
        if (strcmp(p, "/System/Library/Frameworks/Foundation.framework/Foundation") == 0) found_flat_foundation = true;
        if (strcmp(p, "@rpath/mac_libs/libpng16.16.dylib") == 0) found_brew_remap = true;
        if (strcmp(p, "@rpath/MacBridgeRuntime.framework/MacBridgeRuntime") == 0) found_runtime = true;
    }
    ASSERT_TRUE(found_appkit_shim && found_flat_foundation && found_brew_remap && found_runtime);

    mb_inspect_report_free(&post);
    free(out_buf);
    free(in_buf);
    g_passed++;
}

static void test_universal_fat_thinning(void) {
    printf("[TEST] Universal FAT (x86_64 + arm64) thinning & retargeting...\n");
    test_macho_spec_t x86_spec, arm_spec;
    test_spec_init_macos_app(&x86_spec);
    x86_spec.cputype = MB_CPU_TYPE_X86_64;
    x86_spec.dylibs[0] = "/usr/lib/libSystem.B.dylib";
    x86_spec.dylib_count = 1;

    test_spec_init_macos_app(&arm_spec);
    arm_spec.dylibs[0] = "/System/Library/Frameworks/Cocoa.framework/Versions/A/Cocoa";
    arm_spec.dylibs[1] = "/usr/lib/libSystem.B.dylib";
    arm_spec.dylib_count = 2;

    size_t sz1 = 0, sz2 = 0, fat_sz = 0;
    uint8_t *b1 = test_build_macho(&x86_spec, &sz1);
    uint8_t *b2 = test_build_macho(&arm_spec, &sz2);
    uint8_t *fat = test_wrap_fat(b1, sz1, MB_CPU_TYPE_X86_64, b2, sz2, MB_CPU_TYPE_ARM64, &fat_sz);

    mb_inspect_report_t insp;
    ASSERT_TRUE(mb_inspect_buffer(fat, fat_sz, &insp) == MB_OK);
    ASSERT_TRUE(insp.is_fat && insp.has_arm64 && insp.has_x86_64);
    mb_inspect_report_free(&insp);

    uint8_t *out = NULL;
    size_t out_sz = 0;
    mb_retarget_result_t res;
    ASSERT_TRUE(mb_retarget_buffer(fat, fat_sz, "FatApp", NULL, &out, &out_sz, &res) == MB_OK);
    ASSERT_TRUE(res.thinned_fat);

    mb_verify_report_t vrep;
    ASSERT_TRUE(mb_verify_ios_buffer(out, out_sz, true, &vrep) == MB_OK);
    ASSERT_TRUE(vrep.passed);

    free(out);
    free(fat);
    free(b1);
    free(b2);
    g_passed++;
}

static void test_x86_only_and_encrypted_rejected(void) {
    printf("[TEST] Reject x86_64-only and FairPlay-encrypted binaries...\n");
    test_macho_spec_t x86;
    test_spec_init_macos_app(&x86);
    x86.cputype = MB_CPU_TYPE_X86_64;
    size_t sz = 0;
    uint8_t *buf = test_build_macho(&x86, &sz);

    uint8_t *out = NULL;
    size_t out_sz = 0;
    ASSERT_TRUE(mb_retarget_buffer(buf, sz, "IntelOnly", NULL, &out, &out_sz, NULL) == MB_ERR_NO_ARM64_SLICE);
    free(buf);

    test_macho_spec_t enc;
    test_spec_init_macos_app(&enc);
    enc.encrypted = true;
    buf = test_build_macho(&enc, &sz);
    ASSERT_TRUE(mb_retarget_buffer(buf, sz, "EncryptedApp", NULL, &out, &out_sz, NULL) == MB_ERR_ENCRYPTED);
    free(buf);
    g_passed++;
}

static void test_legacy_version_min_and_sandbox_blockers(void) {
    printf("[TEST] Legacy LC_VERSION_MIN_MACOSX upgrade & sandbox blocker scoring...\n");
    test_macho_spec_t spec;
    test_spec_init_macos_app(&spec);
    spec.use_legacy_version_min = true;
    spec.minos = MB_MAKE_VERSION(10, 15, 0);
    spec.dylibs[0] = "/usr/lib/libSystem.B.dylib";
    spec.dylib_count = 1;
    spec.undef_symbols[0] = "_fork";
    spec.undef_symbols[1] = "_execve";
    spec.undef_symbols[2] = "_posix_spawn";
    spec.undef_symbol_count = 3;

    size_t sz = 0;
    uint8_t *buf = test_build_macho(&spec, &sz);

    mb_inspect_report_t insp;
    ASSERT_TRUE(mb_inspect_buffer(buf, sz, &insp) == MB_OK);
    ASSERT_TRUE(insp.platform == MB_PLATFORM_MACOS);
    ASSERT_TRUE(insp.unsupported_symbol_count == 2); /* _fork, _execve */
    ASSERT_TRUE(insp.partial_symbol_count == 1);     /* _posix_spawn */
    ASSERT_TRUE(insp.compat_score < 65);
    mb_inspect_report_free(&insp);

    mb_retarget_options_t opts;
    mb_retarget_options_default(&opts);
    opts.target_platform = MB_PLATFORM_IOSSIMULATOR;
    uint8_t *out = NULL;
    size_t out_sz = 0;
    ASSERT_TRUE(mb_retarget_buffer(buf, sz, "LegacyTool", &opts, &out, &out_sz, NULL) == MB_OK);

    mb_verify_report_t vrep;
    ASSERT_TRUE(mb_verify_ios_buffer(out, out_sz, true, &vrep) == MB_OK);
    ASSERT_TRUE(vrep.passed);

    free(out);
    free(buf);
    g_passed++;
}

static void test_homebrew_dylib_and_tight_header_space(void) {
    printf("[TEST] Homebrew embedded MH_DYLIB remapping & header space bounds check...\n");
    test_macho_spec_t dylib;
    test_spec_init_macos_app(&dylib);
    dylib.filetype = MB_MH_DYLIB;
    dylib.include_pagezero = false;
    dylib.include_lc_main = false;
    dylib.id_dylib = "/opt/homebrew/lib/libdemo.1.dylib";
    dylib.dylibs[0] = "/usr/lib/libSystem.B.dylib";
    dylib.dylib_count = 1;

    size_t sz = 0;
    uint8_t *buf = test_build_macho(&dylib, &sz);

    uint8_t *out = NULL;
    size_t out_sz = 0;
    mb_retarget_result_t res;
    ASSERT_TRUE(mb_retarget_buffer(buf, sz, "libdemo", NULL, &out, &out_sz, &res) == MB_OK);
    ASSERT_TRUE(!res.converted_to_dylib);
    ASSERT_TRUE(!res.added_id_dylib);

    mb_inspect_report_t post;
    ASSERT_TRUE(mb_inspect_buffer(out, out_sz, &post) == MB_OK);
    ASSERT_TRUE(strcmp(post.id_dylib, "@rpath/mac_libs/libdemo.1.dylib") == 0);
    mb_inspect_report_free(&post);
    free(out);
    free(buf);

    /* Tight header space that genuinely cannot fit new commands must return MB_ERR_NO_HEADER_SPACE cleanly */
    test_macho_spec_t tight;
    test_spec_init_macos_app(&tight);
    tight.include_code_signature = false;
    tight.text_section_offset = 0x1A0; /* Too small to insert LC_ID_DYLIB + Runtime + RPATHs */
    tight.dylibs[0] = "/usr/lib/libSystem.B.dylib";
    tight.dylib_count = 1;
    buf = test_build_macho(&tight, &sz);
    ASSERT_TRUE(mb_retarget_buffer(buf, sz, "TightBin", NULL, &out, &out_sz, NULL) == MB_ERR_NO_HEADER_SPACE);
    free(buf);
    g_passed++;
}

int main(void) {
    test_macos_appkit_full_retarget();
    test_universal_fat_thinning();
    test_x86_only_and_encrypted_rejected();
    test_legacy_version_min_and_sandbox_blockers();
    test_homebrew_dylib_and_tight_header_space();
    printf("\nALL %d MACHO RETARGETING UNIT TESTS PASSED!\n", g_passed);
    return 0;
}
