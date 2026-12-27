#include "mb_codesign.h"
#include "mb_sha256.h"
#include "test_macho_builder.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_passed = 0;

#define ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void to_hex(const uint8_t *in, size_t n, char *out) {
    static const char hex[] = "0123456789abcdef";
    for (size_t i = 0; i < n; ++i) {
        out[i * 2]     = hex[(in[i] >> 4) & 0xF];
        out[i * 2 + 1] = hex[in[i] & 0xF];
    }
    out[n * 2] = '\0';
}

static void test_nist_sha256_vectors(void) {
    printf("[TEST] NIST FIPS 180-4 SHA-256 test vectors...\n");
    uint8_t digest[32];
    char hex[65];

    /* Empty string */
    mb_sha256_oneshot((const uint8_t *)"", 0, digest);
    to_hex(digest, 32, hex);
    ASSERT_TRUE(strcmp(hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0);

    /* "abc" */
    mb_sha256_oneshot((const uint8_t *)"abc", 3, digest);
    to_hex(digest, 32, hex);
    ASSERT_TRUE(strcmp(hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad") == 0);

    /* Multi-block vector */
    const char *v3 = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    mb_sha256_oneshot((const uint8_t *)v3, strlen(v3), digest);
    to_hex(digest, 32, hex);
    ASSERT_TRUE(strcmp(hex, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1") == 0);
    g_passed++;
}

static void test_retarget_then_adhoc_sign_and_tamper_detect(void) {
    printf("[TEST] Retarget -> Ad-Hoc CodeDirectory v0x20400 sign -> verify -> tamper detect...\n");
    test_macho_spec_t spec;
    test_spec_init_macos_app(&spec);
    spec.dylibs[0] = "/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit";
    spec.dylibs[1] = "/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation";
    spec.dylibs[2] = "/usr/lib/libSystem.B.dylib";
    spec.dylib_count = 3;

    size_t raw_sz = 0;
    uint8_t *raw = test_build_macho(&spec, &raw_sz);

    uint8_t *patched = NULL;
    size_t patched_sz = 0;
    ASSERT_TRUE(mb_retarget_buffer(raw, raw_sz, "MacCalc", NULL, &patched, &patched_sz, NULL) == MB_OK);

    const char *ent_xml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<plist version=\"1.0\"><dict><key>get-task-allow</key><true/></dict></plist>\n";

    mb_codesign_options_t sopts;
    mb_codesign_options_default(&sopts, "com.macbridge.guest.MacCalc");
    sopts.entitlements_xml = (const uint8_t *)ent_xml;
    sopts.entitlements_len = strlen(ent_xml);

    uint8_t *signed_buf = NULL;
    size_t signed_sz = 0;
    mb_codesign_result_t sres;
    ASSERT_TRUE(mb_codesign_buffer(patched, patched_sz, &sopts, &signed_buf, &signed_sz, &sres) == MB_OK);
    ASSERT_TRUE(sres.is_adhoc);
    ASSERT_TRUE(sres.has_entitlements);
    ASSERT_TRUE(sres.code_slots >= 4);
    ASSERT_TRUE(sres.special_slots == 5);

    /* Cryptographic full-page & special-slot verification must pass */
    mb_codesign_verify_t vrep;
    ASSERT_TRUE(mb_codesign_verify_buffer(signed_buf, signed_sz, &vrep) == MB_OK);
    ASSERT_TRUE(vrep.valid);
    ASSERT_TRUE(vrep.is_adhoc);
    ASSERT_TRUE(vrep.has_entitlements);
    ASSERT_TRUE(vrep.version == MB_CS_SUPPORTS_EXECSEG);
    ASSERT_TRUE(vrep.verified_pages == sres.code_slots);
    ASSERT_TRUE(strcmp(vrep.identifier, "com.macbridge.guest.MacCalc") == 0);
    ASSERT_TRUE(memcmp(vrep.cdhash, sres.cdhash, MB_SHA256_DIGEST_LEN) == 0);

    /* Also confirm dyld4 structural verification passes (only informational sig warning) */
    mb_verify_report_t drep;
    ASSERT_TRUE(mb_verify_ios_buffer(signed_buf, signed_sz, true, &drep) == MB_OK);
    ASSERT_TRUE(drep.passed && drep.error_count == 0);

    /* Tamper 1 byte inside __TEXT -> verifier MUST reject with page mismatch */
    signed_buf[0x2000] ^= 0x01u;
    mb_codesign_verify_t bad;
    ASSERT_TRUE(mb_codesign_verify_buffer(signed_buf, signed_sz, &bad) == MB_ERR_VERIFY_FAILED);
    ASSERT_TRUE(!bad.valid);
    ASSERT_TRUE(strstr(bad.error_message, "SHA-256 mismatch") != NULL);

    free(signed_buf);
    free(patched);
    free(raw);
    g_passed++;
}

/* Mock deterministic CMS callback simulating iOS Security.framework P12 signing */
static bool mock_cms_sign(const uint8_t *cd_data, size_t cd_len, uint8_t **out_sig, size_t *out_sig_len, void *ctx) {
    int *calls = (int *)ctx;
    (*calls)++;
    const size_t kCmsLen = 128u;
    if (!cd_data) {
        *out_sig = NULL;
        *out_sig_len = kCmsLen;
        return true;
    }
    uint8_t *sig = (uint8_t *)calloc(1, kCmsLen);
    if (!sig) return false;
    sig[0] = 0x30; /* ASN.1 SEQUENCE tag */
    sig[1] = 0x7E;
    mb_sha256_oneshot(cd_data, cd_len, sig + 2);
    *out_sig = sig;
    *out_sig_len = kCmsLen;
    return true;
}

static void test_cms_jitless_certificate_signing_slot(void) {
    printf("[TEST] Non-adhoc JIT-Less CMS BlobWrapper + Team ID signing...\n");
    test_macho_spec_t spec;
    test_spec_init_macos_app(&spec);
    spec.dylibs[0] = "/usr/lib/libSystem.B.dylib";
    spec.dylib_count = 1;
    size_t raw_sz = 0;
    uint8_t *raw = test_build_macho(&spec, &raw_sz);

    uint8_t *patched = NULL;
    size_t patched_sz = 0;
    ASSERT_TRUE(mb_retarget_buffer(raw, raw_sz, "CLITool", NULL, &patched, &patched_sz, NULL) == MB_OK);

    int cb_calls = 0;
    mb_codesign_options_t sopts;
    mb_codesign_options_default(&sopts, "com.macbridge.guest.CLITool");
    sopts.adhoc = false;
    sopts.team_id = "AB12CD34EF";
    sopts.cms_callback = mock_cms_sign;
    sopts.cms_user_ctx = &cb_calls;

    uint8_t *signed_buf = NULL;
    size_t signed_sz = 0;
    mb_codesign_result_t sres;
    ASSERT_TRUE(mb_codesign_buffer(patched, patched_sz, &sopts, &signed_buf, &signed_sz, &sres) == MB_OK);
    ASSERT_TRUE(cb_calls == 2); /* Pass 1 probe + Pass 2 final sign */
    ASSERT_TRUE(!sres.is_adhoc && sres.has_cms_blob);

    mb_codesign_verify_t vrep;
    ASSERT_TRUE(mb_codesign_verify_buffer(signed_buf, signed_sz, &vrep) == MB_OK);
    ASSERT_TRUE(vrep.valid && !vrep.is_adhoc && vrep.has_cms_blob);
    ASSERT_TRUE(strcmp(vrep.team_id, "AB12CD34EF") == 0);

    free(signed_buf);
    free(patched);
    free(raw);
    g_passed++;
}

int main(void) {
    test_nist_sha256_vectors();
    test_retarget_then_adhoc_sign_and_tamper_detect();
    test_cms_jitless_certificate_signing_slot();
    printf("\nALL %d MACHO CODESIGN UNIT TESTS PASSED!\n", g_passed);
    return 0;
}
