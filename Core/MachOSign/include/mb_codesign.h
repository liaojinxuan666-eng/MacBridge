#ifndef MB_CODESIGN_H
#define MB_CODESIGN_H

#include "mb_retarget.h"
#include "mb_sha256.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Apple Code Signing Magic Values (stored big-endian inside Mach-O __LINKEDIT) */
#define MB_CSMAGIC_REQUIREMENT              0xFADE0C00u
#define MB_CSMAGIC_REQUIREMENTS             0xFADE0C01u
#define MB_CSMAGIC_CODEDIRECTORY            0xFADE0C02u
#define MB_CSMAGIC_EMBEDDED_SIGNATURE       0xFADE0CC0u
#define MB_CSMAGIC_BLOBWRAPPER              0xFADE0B01u
#define MB_CSMAGIC_EMBEDDED_ENTITLEMENTS    0xFADE7171u

/* SuperBlob slot indices */
#define MB_CSSLOT_CODEDIRECTORY             0x00000000u
#define MB_CSSLOT_INFOSLOT                  0x00000001u
#define MB_CSSLOT_REQUIREMENTS              0x00000002u
#define MB_CSSLOT_ENTITLEMENTS              0x00000005u
#define MB_CSSLOT_SIGNATURESLOT             0x00010000u

/* CodeDirectory flags & version */
#define MB_CS_ADHOC                         0x00000002u
#define MB_CS_LINKER_SIGNED                 0x00020000u
#define MB_CS_EXECSEG_MAIN_BINARY           0x00000001ULL
#define MB_CS_SUPPORTS_EXECSEG              0x00020400u
#define MB_CS_HASHTYPE_SHA256               2u
#define MB_CS_PAGE_SHIFT                    12u /* 4096-byte code signing pages */
#define MB_CS_PAGE_SIZE                     (1u << MB_CS_PAGE_SHIFT)

/*
 * Optional callback to produce a DER-encoded PKCS#7 / CMS signature over the
 * raw CodeDirectory blob (used on iOS via Security.framework / P12 cert for JIT-less signing).
 *
 * When invoked with cd_data == NULL (probe pass), callback should write the expected
 * DER signature byte length into *out_sig_len without generating a signature, or allocate
 * a buffer of exact signature length. When cd_data != NULL, callback allocates (*out_sig)
 * with malloc() containing the DER CMS bytes (caller frees) and sets *out_sig_len.
 * Returns true on success.
 */
typedef bool (*mb_cms_sign_callback_t)(
    const uint8_t *cd_data,
    size_t         cd_len,
    uint8_t      **out_sig,
    size_t        *out_sig_len,
    void          *user_ctx);

typedef struct {
    const char             *identifier;         /* Required bundle/binary identifier, e.g. "com.macbridge.guest.MacCalc" */
    const char             *team_id;            /* Optional Apple Team ID (required for non-adhoc JIT-less signing) */
    const uint8_t          *entitlements_xml;   /* Optional entitlements plist XML bytes */
    size_t                  entitlements_len;
    const uint8_t          *info_plist_bytes;   /* Optional Info.plist bytes hashed into special slot -1 */
    size_t                  info_plist_len;
    bool                    adhoc;              /* true = CS_ADHOC (JIT/Simulator); false = CMS signed via callback */
    mb_cms_sign_callback_t  cms_callback;       /* Required when adhoc == false */
    void                   *cms_user_ctx;
} mb_codesign_options_t;

typedef struct {
    uint32_t code_limit;
    uint32_t code_slots;
    uint32_t special_slots;
    uint32_t superblob_size;
    bool     is_adhoc;
    bool     has_cms_blob;
    bool     has_entitlements;
    uint8_t  cdhash[MB_SHA256_DIGEST_LEN];      /* SHA-256 of CodeDirectory (Apple CDHash) */
} mb_codesign_result_t;

typedef struct {
    bool     valid;
    bool     is_adhoc;
    bool     has_cms_blob;
    bool     has_entitlements;
    uint32_t version;
    uint32_t code_limit;
    uint32_t code_slots;
    uint32_t verified_pages;
    char     identifier[256];
    char     team_id[64];
    uint8_t  cdhash[MB_SHA256_DIGEST_LEN];
    char     error_message[256];
} mb_codesign_verify_t;

void mb_codesign_options_default(mb_codesign_options_t *opts, const char *identifier);

/* Sign a thin 64-bit Mach-O buffer (allocates newly signed buffer in *out_data / *out_size) */
mb_status_t mb_codesign_buffer(
    const uint8_t               *in_data,
    size_t                       in_size,
    const mb_codesign_options_t *opts,
    uint8_t                    **out_data,
    size_t                      *out_size,
    mb_codesign_result_t        *result);

mb_status_t mb_codesign_file(
    const char                  *in_path,
    const char                  *out_path,
    const mb_codesign_options_t *opts,
    mb_codesign_result_t        *result);

/* Cryptographically verify every 4KB CodeDirectory SHA-256 page hash & special slots */
mb_status_t mb_codesign_verify_buffer(
    const uint8_t        *data,
    size_t                size,
    mb_codesign_verify_t *report);

mb_status_t mb_codesign_verify_file(
    const char           *path,
    mb_codesign_verify_t *report);

#ifdef __cplusplus
}
#endif

#endif /* MB_CODESIGN_H */
