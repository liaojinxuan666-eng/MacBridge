#ifndef MB_SHA256_H
#define MB_SHA256_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MB_SHA256_DIGEST_LEN 32u

typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t  data[64];
    size_t   datalen;
} mb_sha256_ctx_t;

void mb_sha256_init(mb_sha256_ctx_t *ctx);
void mb_sha256_update(mb_sha256_ctx_t *ctx, const uint8_t *data, size_t len);
void mb_sha256_final(mb_sha256_ctx_t *ctx, uint8_t out_digest[MB_SHA256_DIGEST_LEN]);
void mb_sha256_oneshot(const uint8_t *data, size_t len, uint8_t out_digest[MB_SHA256_DIGEST_LEN]);

#ifdef __cplusplus
}
#endif

#endif /* MB_SHA256_H */
