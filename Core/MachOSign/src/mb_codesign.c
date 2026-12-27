#include "mb_codesign.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Big-endian serialization helpers */
static inline void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24) & 0xFFu);
    p[1] = (uint8_t)((v >> 16) & 0xFFu);
    p[2] = (uint8_t)((v >> 8) & 0xFFu);
    p[3] = (uint8_t)(v & 0xFFu);
}

static inline void put_be64(uint8_t *p, uint64_t v) {
    put_be32(p, (uint32_t)(v >> 32));
    put_be32(p + 4, (uint32_t)(v & 0xFFFFFFFFu));
}

static inline uint32_t get_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           ((uint32_t)p[3]);
}

static inline uint32_t align16(uint32_t v) {
    return (v + 15u) & ~15u;
}

/* Exact size of CS_CodeDirectory header at version 0x20400 (88 bytes) */
#define MB_CD_HEADER_V20400_SIZE 88u

void mb_codesign_options_default(mb_codesign_options_t *opts, const char *identifier) {
    if (!opts) return;
    memset(opts, 0, sizeof(*opts));
    opts->identifier = identifier ? identifier : "com.macbridge.guest";
    opts->adhoc = true;
}

/* Build empty Requirements blob (12 bytes: magic + len=12 + count=0) */
static void build_empty_requirements_blob(uint8_t out[12]) {
    put_be32(out + 0, MB_CSMAGIC_REQUIREMENTS);
    put_be32(out + 4, 12u);
    put_be32(out + 8, 0u);
}

static uint8_t *build_entitlements_blob(const uint8_t *xml, size_t xml_len, uint32_t *out_len) {
    uint32_t total = (uint32_t)(8u + xml_len);
    uint8_t *blob = (uint8_t *)malloc(total);
    if (!blob) return NULL;
    put_be32(blob + 0, MB_CSMAGIC_EMBEDDED_ENTITLEMENTS);
    put_be32(blob + 4, total);
    memcpy(blob + 8, xml, xml_len);
    *out_len = total;
    return blob;
}

static uint8_t *build_codedirectory_blob(
    const uint8_t               *macho_bytes,
    uint32_t                     code_limit,
    uint64_t                     exec_seg_base,
    uint64_t                     exec_seg_limit,
    uint64_t                     exec_seg_flags,
    const mb_codesign_options_t *opts,
    const uint8_t                req_hash[MB_SHA256_DIGEST_LEN],
    const uint8_t               *ent_hash, /* nullable */
    const uint8_t               *info_hash, /* nullable */
    uint32_t                    *out_cd_len,
    uint32_t                    *out_code_slots,
    uint32_t                    *out_special_slots)
{
    const char *ident = (opts->identifier && opts->identifier[0]) ? opts->identifier : "com.macbridge.guest";
    size_t ident_len = strlen(ident) + 1u;
    bool has_team = (!opts->adhoc && opts->team_id && opts->team_id[0] != '\0');
    size_t team_len = has_team ? (strlen(opts->team_id) + 1u) : 0u;

    uint32_t n_special = 2u; /* Slot -2 always carries Requirements hash */
    if (ent_hash != NULL) n_special = 5u;

    uint32_t n_code = (code_limit + MB_CS_PAGE_SIZE - 1u) / MB_CS_PAGE_SIZE;

    uint32_t ident_off = MB_CD_HEADER_V20400_SIZE;
    uint32_t team_off = has_team ? (uint32_t)(ident_off + ident_len) : 0u;
    uint32_t special_start = (uint32_t)(ident_off + ident_len + team_len);
    uint32_t hash_off = special_start + n_special * MB_SHA256_DIGEST_LEN;
    uint32_t total_len = hash_off + n_code * MB_SHA256_DIGEST_LEN;

    uint8_t *cd = (uint8_t *)calloc(1, total_len);
    if (!cd) return NULL;

    /* Serialize v0x20400 CS_CodeDirectory header (big-endian) */
    put_be32(cd + 0,  MB_CSMAGIC_CODEDIRECTORY);
    put_be32(cd + 4,  total_len);
    put_be32(cd + 8,  MB_CS_SUPPORTS_EXECSEG);
    put_be32(cd + 12, opts->adhoc ? MB_CS_ADHOC : 0u);
    put_be32(cd + 16, hash_off);
    put_be32(cd + 20, ident_off);
    put_be32(cd + 24, n_special);
    put_be32(cd + 28, n_code);
    put_be32(cd + 32, code_limit);
    cd[36] = (uint8_t)MB_SHA256_DIGEST_LEN; /* hashSize */
    cd[37] = (uint8_t)MB_CS_HASHTYPE_SHA256; /* hashType */
    cd[38] = 0u;                             /* platform */
    cd[39] = (uint8_t)MB_CS_PAGE_SHIFT;      /* pageSize = log2(4096) = 12 */
    put_be32(cd + 40, 0u);                   /* spare2 */
    put_be32(cd + 44, 0u);                   /* scatterOffset (v0x20100) */
    put_be32(cd + 48, team_off);             /* teamOffset (v0x20200) */
    put_be32(cd + 52, 0u);                   /* spare3 (v0x20300) */
    put_be64(cd + 56, 0ULL);                 /* codeLimit64 (v0x20300) */
    put_be64(cd + 64, exec_seg_base);        /* execSegBase (v0x20400) */
    put_be64(cd + 72, exec_seg_limit);       /* execSegLimit (v0x20400) */
    put_be64(cd + 80, exec_seg_flags);       /* execSegFlags (v0x20400) */

    /* Write identifier & optional teamID */
    memcpy(cd + ident_off, ident, ident_len);
    if (has_team) {
        memcpy(cd + team_off, opts->team_id, team_len);
    }

    /* Special slots sit directly before hash_off: slot -k is at hash_off - k*32 */
    if (info_hash && n_special >= 1u) {
        memcpy(cd + hash_off - 1u * MB_SHA256_DIGEST_LEN, info_hash, MB_SHA256_DIGEST_LEN);
    }
    if (req_hash && n_special >= 2u) {
        memcpy(cd + hash_off - 2u * MB_SHA256_DIGEST_LEN, req_hash, MB_SHA256_DIGEST_LEN);
    }
    if (ent_hash && n_special >= 5u) {
        memcpy(cd + hash_off - 5u * MB_SHA256_DIGEST_LEN, ent_hash, MB_SHA256_DIGEST_LEN);
    }

    /* Hash every 4KB page across [0, code_limit) */
    for (uint32_t p = 0; p < n_code; ++p) {
        uint32_t off = p * MB_CS_PAGE_SIZE;
        uint32_t rem = code_limit - off;
        uint32_t chunk = (rem < MB_CS_PAGE_SIZE) ? rem : MB_CS_PAGE_SIZE;
        mb_sha256_oneshot(macho_bytes + off, chunk, cd + hash_off + p * MB_SHA256_DIGEST_LEN);
    }

    if (out_cd_len) *out_cd_len = total_len;
    if (out_code_slots) *out_code_slots = n_code;
    if (out_special_slots) *out_special_slots = n_special;
    return cd;
}

mb_status_t mb_codesign_buffer(
    const uint8_t               *in_data,
    size_t                       in_size,
    const mb_codesign_options_t *opts,
    uint8_t                    **out_data,
    size_t                      *out_size,
    mb_codesign_result_t        *result_out)
{
    if (!in_data || !opts || !out_data || !out_size || in_size < sizeof(mb_mach_header_64_t)) {
        return MB_ERR_INVALID_ARG;
    }
    if (!opts->adhoc && !opts->cms_callback) {
        return MB_ERR_INVALID_ARG;
    }
    *out_data = NULL;
    *out_size = 0;

    mb_mach_header_64_t hdr;
    memcpy(&hdr, in_data, sizeof(hdr));
    if (hdr.magic != MB_MH_MAGIC_64) return MB_ERR_NOT_MACHO;

    size_t cmds_end = sizeof(mb_mach_header_64_t) + hdr.sizeofcmds;
    if (cmds_end > in_size) return MB_ERR_MALFORMED;

    /* Locate __TEXT, __LINKEDIT, existing LC_CODE_SIGNATURE, and first section offset */
    uint64_t text_fileoff = 0, text_filesize = 0;
    size_t linkedit_cmd_off = 0;
    bool has_linkedit = false;
    mb_segment_command_64_t linkedit_seg;
    memset(&linkedit_seg, 0, sizeof(linkedit_seg));

    size_t codesig_cmd_off = 0;
    bool has_codesig_cmd = false;
    mb_linkedit_data_command_t old_codesig;
    memset(&old_codesig, 0, sizeof(old_codesig));

    uint32_t first_sect_off = UINT32_MAX;
    size_t cur = sizeof(mb_mach_header_64_t);
    for (uint32_t i = 0; i < hdr.ncmds; ++i) {
        if (cur + sizeof(mb_load_command_t) > cmds_end) return MB_ERR_MALFORMED;
        mb_load_command_t lc;
        memcpy(&lc, in_data + cur, sizeof(lc));
        if (lc.cmdsize < sizeof(mb_load_command_t) || cur + lc.cmdsize > cmds_end) return MB_ERR_MALFORMED;

        if (lc.cmd == MB_LC_SEGMENT_64 && lc.cmdsize >= sizeof(mb_segment_command_64_t)) {
            mb_segment_command_64_t seg;
            memcpy(&seg, in_data + cur, sizeof(seg));
            if (strncmp(seg.segname, "__TEXT", 16) == 0) {
                text_fileoff = seg.fileoff;
                text_filesize = seg.filesize;
            } else if (strncmp(seg.segname, "__LINKEDIT", 16) == 0) {
                has_linkedit = true;
                linkedit_cmd_off = cur;
                linkedit_seg = seg;
            }
            for (uint32_t s = 0; s < seg.nsects; ++s) {
                mb_section_64_t sect;
                memcpy(&sect, in_data + cur + sizeof(mb_segment_command_64_t) + (size_t)s * sizeof(mb_section_64_t), sizeof(sect));
                if (sect.offset > 0 && sect.size > 0 && sect.offset < first_sect_off) {
                    first_sect_off = sect.offset;
                }
            }
        } else if (lc.cmd == MB_LC_CODE_SIGNATURE && lc.cmdsize >= sizeof(mb_linkedit_data_command_t)) {
            has_codesig_cmd = true;
            codesig_cmd_off = cur;
            memcpy(&old_codesig, in_data + cur, sizeof(old_codesig));
        }
        cur += lc.cmdsize;
    }

    if (!has_linkedit) return MB_ERR_MALFORMED;

    /* Check header space if we need to append LC_CODE_SIGNATURE (16 bytes) */
    if (!has_codesig_cmd) {
        size_t need_end = cmds_end + sizeof(mb_linkedit_data_command_t);
        if (first_sect_off != UINT32_MAX && need_end > first_sect_off) {
            return MB_ERR_NO_HEADER_SPACE;
        }
    }

    /* Strip any old trailing code signature blob so we sign cleanly at 16-byte aligned EOF */
    size_t base_size = in_size;
    if (has_codesig_cmd &&
        (uint64_t)old_codesig.dataoff + old_codesig.datasize == in_size &&
        old_codesig.dataoff >= linkedit_seg.fileoff) {
        base_size = old_codesig.dataoff;
    }
    uint32_t sig_offset = align16((uint32_t)base_size);

    /* Prepare Requirements, Entitlements, and Info.plist hashes */
    uint8_t req_blob[12];
    build_empty_requirements_blob(req_blob);
    uint8_t req_hash[MB_SHA256_DIGEST_LEN];
    mb_sha256_oneshot(req_blob, sizeof(req_blob), req_hash);

    uint8_t *ent_blob = NULL;
    uint32_t ent_blob_len = 0;
    uint8_t ent_hash[MB_SHA256_DIGEST_LEN];
    bool has_ent = (opts->entitlements_xml && opts->entitlements_len > 0);
    if (has_ent) {
        ent_blob = build_entitlements_blob(opts->entitlements_xml, opts->entitlements_len, &ent_blob_len);
        if (!ent_blob) return MB_ERR_OOM;
        mb_sha256_oneshot(ent_blob, ent_blob_len, ent_hash);
    }

    uint8_t info_hash[MB_SHA256_DIGEST_LEN];
    bool has_info = (opts->info_plist_bytes && opts->info_plist_len > 0);
    if (has_info) {
        mb_sha256_oneshot(opts->info_plist_bytes, opts->info_plist_len, info_hash);
    }

    /* Determine exact CMS blob payload length (0 for ad-hoc, probed via callback for CMS) */
    size_t cms_payload_len = 0;
    if (!opts->adhoc) {
        uint8_t *probe_buf = NULL;
        if (!opts->cms_callback(NULL, 0, &probe_buf, &cms_payload_len, opts->cms_user_ctx)) {
            free(ent_blob);
            return MB_ERR_INVALID_ARG;
        }
        free(probe_buf);
    }

    /* Compute exact CodeDirectory size and total SuperBlob size BEFORE hashing page 0 */
    const char *ident = (opts->identifier && opts->identifier[0]) ? opts->identifier : "com.macbridge.guest";
    size_t ident_len = strlen(ident) + 1u;
    bool has_team = (!opts->adhoc && opts->team_id && opts->team_id[0] != '\0');
    size_t team_len = has_team ? (strlen(opts->team_id) + 1u) : 0u;
    uint32_t n_special = has_ent ? 5u : 2u;
    uint32_t n_code = (sig_offset + MB_CS_PAGE_SIZE - 1u) / MB_CS_PAGE_SIZE;
    uint32_t cd_len = (uint32_t)(MB_CD_HEADER_V20400_SIZE + ident_len + team_len +
                                 (n_special + n_code) * MB_SHA256_DIGEST_LEN);

    uint32_t slot_count = 2u; /* CodeDirectory + Requirements */
    if (has_ent) slot_count++;
    if (!opts->adhoc) slot_count++; /* CMS BlobWrapper */

    uint32_t super_hdr_len = 12u + slot_count * 8u;
    uint32_t cd_off = super_hdr_len;
    uint32_t req_off = cd_off + cd_len;
    uint32_t ent_off = req_off + (uint32_t)sizeof(req_blob);
    uint32_t cms_off = ent_off + (has_ent ? ent_blob_len : 0u);
    uint32_t cms_blob_len = opts->adhoc ? 0u : (uint32_t)(8u + cms_payload_len);
    uint32_t superblob_len = cms_off + cms_blob_len;

    /* Allocate final signed Mach-O image (zero-padded between base_size and sig_offset) */
    size_t final_size = (size_t)sig_offset + superblob_len;
    uint8_t *out = (uint8_t *)calloc(1, final_size);
    if (!out) {
        free(ent_blob);
        return MB_ERR_OOM;
    }
    memcpy(out, in_data, base_size);

    /* Update __LINKEDIT filesize/vmsize and LC_CODE_SIGNATURE BEFORE computing CodeDirectory hashes */
    linkedit_seg.filesize = (uint64_t)final_size - linkedit_seg.fileoff;
    linkedit_seg.vmsize = mb_align_page(linkedit_seg.filesize);
    memcpy(out + linkedit_cmd_off, &linkedit_seg, sizeof(linkedit_seg));

    mb_linkedit_data_command_t new_cs;
    new_cs.cmd = MB_LC_CODE_SIGNATURE;
    new_cs.cmdsize = sizeof(new_cs);
    new_cs.dataoff = sig_offset;
    new_cs.datasize = superblob_len;

    if (has_codesig_cmd) {
        memcpy(out + codesig_cmd_off, &new_cs, sizeof(new_cs));
    } else {
        memcpy(out + cmds_end, &new_cs, sizeof(new_cs));
        hdr.ncmds += 1u;
        hdr.sizeofcmds += sizeof(new_cs);
        memcpy(out, &hdr, sizeof(hdr));
    }

    /* Build final CodeDirectory over finalized bytes [0 .. sig_offset) */
    uint64_t exec_flags = (hdr.filetype == MB_MH_EXECUTE) ? MB_CS_EXECSEG_MAIN_BINARY : 0ULL;
    uint32_t built_cd_len = 0, built_code_slots = 0, built_special_slots = 0;
    uint8_t *cd_blob = build_codedirectory_blob(
        out, sig_offset, text_fileoff, text_filesize, exec_flags, opts,
        req_hash, has_ent ? ent_hash : NULL, has_info ? info_hash : NULL,
        &built_cd_len, &built_code_slots, &built_special_slots);
    if (!cd_blob || built_cd_len != cd_len) {
        free(cd_blob);
        free(ent_blob);
        free(out);
        return MB_ERR_OOM;
    }

    /* Optional CMS PKCS#7 signature over final CodeDirectory blob */
    uint8_t *cms_der = NULL;
    size_t actual_cms_len = 0;
    if (!opts->adhoc) {
        if (!opts->cms_callback(cd_blob, cd_len, &cms_der, &actual_cms_len, opts->cms_user_ctx) ||
            actual_cms_len != cms_payload_len || !cms_der) {
            free(cms_der);
            free(cd_blob);
            free(ent_blob);
            free(out);
            return MB_ERR_VERIFY_FAILED;
        }
    }

    /* Assemble SuperBlob at sig_offset */
    uint8_t *sb = out + sig_offset;
    put_be32(sb + 0, MB_CSMAGIC_EMBEDDED_SIGNATURE);
    put_be32(sb + 4, superblob_len);
    put_be32(sb + 8, slot_count);

    uint32_t idx = 0;
    put_be32(sb + 12u + idx * 8u, MB_CSSLOT_CODEDIRECTORY);
    put_be32(sb + 16u + idx * 8u, cd_off);
    idx++;

    put_be32(sb + 12u + idx * 8u, MB_CSSLOT_REQUIREMENTS);
    put_be32(sb + 16u + idx * 8u, req_off);
    idx++;

    if (has_ent) {
        put_be32(sb + 12u + idx * 8u, MB_CSSLOT_ENTITLEMENTS);
        put_be32(sb + 16u + idx * 8u, ent_off);
        idx++;
    }
    if (!opts->adhoc) {
        put_be32(sb + 12u + idx * 8u, MB_CSSLOT_SIGNATURESLOT);
        put_be32(sb + 16u + idx * 8u, cms_off);
        idx++;
    }

    memcpy(sb + cd_off, cd_blob, cd_len);
    memcpy(sb + req_off, req_blob, sizeof(req_blob));
    if (has_ent) {
        memcpy(sb + ent_off, ent_blob, ent_blob_len);
    }
    if (!opts->adhoc) {
        put_be32(sb + cms_off + 0, MB_CSMAGIC_BLOBWRAPPER);
        put_be32(sb + cms_off + 4, cms_blob_len);
        memcpy(sb + cms_off + 8, cms_der, actual_cms_len);
    }

    if (result_out) {
        memset(result_out, 0, sizeof(*result_out));
        result_out->code_limit = sig_offset;
        result_out->code_slots = built_code_slots;
        result_out->special_slots = built_special_slots;
        result_out->superblob_size = superblob_len;
        result_out->is_adhoc = opts->adhoc;
        result_out->has_cms_blob = !opts->adhoc;
        result_out->has_entitlements = has_ent;
        mb_sha256_oneshot(cd_blob, cd_len, result_out->cdhash);
    }

    free(cms_der);
    free(cd_blob);
    free(ent_blob);
    *out_data = out;
    *out_size = final_size;
    return MB_OK;
}

mb_status_t mb_codesign_file(
    const char                  *in_path,
    const char                  *out_path,
    const mb_codesign_options_t *opts,
    mb_codesign_result_t        *result)
{
    if (!in_path || !out_path || !opts) return MB_ERR_INVALID_ARG;
    FILE *fi = fopen(in_path, "rb");
    if (!fi) return MB_ERR_IO;
    if (fseek(fi, 0, SEEK_END) != 0) { fclose(fi); return MB_ERR_IO; }
    long sz = ftell(fi);
    if (sz < 0) { fclose(fi); return MB_ERR_IO; }
    rewind(fi);

    uint8_t *in_buf = (uint8_t *)malloc((size_t)sz + 1u);
    if (!in_buf) { fclose(fi); return MB_ERR_OOM; }
    if (fread(in_buf, 1, (size_t)sz, fi) != (size_t)sz) {
        free(in_buf);
        fclose(fi);
        return MB_ERR_IO;
    }
    fclose(fi);

    uint8_t *out_buf = NULL;
    size_t out_sz = 0;
    mb_status_t st = mb_codesign_buffer(in_buf, (size_t)sz, opts, &out_buf, &out_sz, result);
    free(in_buf);
    if (st != MB_OK) return st;

    FILE *fo = fopen(out_path, "wb");
    if (!fo) {
        free(out_buf);
        return MB_ERR_IO;
    }
    size_t wr = fwrite(out_buf, 1, out_sz, fo);
    fclose(fo);
    free(out_buf);
    return (wr == out_sz) ? MB_OK : MB_ERR_IO;
}

mb_status_t mb_codesign_verify_buffer(const uint8_t *data, size_t size, mb_codesign_verify_t *report) {
    if (!data || !report || size < sizeof(mb_mach_header_64_t)) return MB_ERR_INVALID_ARG;
    memset(report, 0, sizeof(*report));

    mb_mach_header_64_t hdr;
    memcpy(&hdr, data, sizeof(hdr));
    if (hdr.magic != MB_MH_MAGIC_64) {
        snprintf(report->error_message, sizeof(report->error_message), "Not a 64-bit Mach-O");
        return MB_ERR_NOT_MACHO;
    }

    size_t cmds_end = sizeof(mb_mach_header_64_t) + hdr.sizeofcmds;
    if (cmds_end > size) {
        snprintf(report->error_message, sizeof(report->error_message), "Malformed load commands");
        return MB_ERR_MALFORMED;
    }

    mb_linkedit_data_command_t cs = {0};
    bool found_cs = false;
    size_t cur = sizeof(mb_mach_header_64_t);
    for (uint32_t i = 0; i < hdr.ncmds; ++i) {
        if (cur + sizeof(mb_load_command_t) > cmds_end) return MB_ERR_MALFORMED;
        mb_load_command_t lc;
        memcpy(&lc, data + cur, sizeof(lc));
        if (lc.cmd == MB_LC_CODE_SIGNATURE && lc.cmdsize >= sizeof(cs)) {
            memcpy(&cs, data + cur, sizeof(cs));
            found_cs = true;
            break;
        }
        cur += lc.cmdsize;
    }

    if (!found_cs) {
        snprintf(report->error_message, sizeof(report->error_message), "Missing LC_CODE_SIGNATURE");
        return MB_ERR_VERIFY_FAILED;
    }
    if ((uint64_t)cs.dataoff + cs.datasize > size || cs.datasize < 12u) {
        snprintf(report->error_message, sizeof(report->error_message), "LC_CODE_SIGNATURE out of bounds");
        return MB_ERR_VERIFY_FAILED;
    }

    const uint8_t *sb = data + cs.dataoff;
    if (get_be32(sb) != MB_CSMAGIC_EMBEDDED_SIGNATURE) {
        snprintf(report->error_message, sizeof(report->error_message), "Invalid SuperBlob magic");
        return MB_ERR_VERIFY_FAILED;
    }
    uint32_t sb_len = get_be32(sb + 4);
    uint32_t count = get_be32(sb + 8);
    if (sb_len > cs.datasize || 12u + (uint64_t)count * 8u > sb_len) {
        snprintf(report->error_message, sizeof(report->error_message), "Corrupt SuperBlob index");
        return MB_ERR_VERIFY_FAILED;
    }

    const uint8_t *cd = NULL;
    uint32_t cd_len = 0;
    const uint8_t *ent_ptr = NULL;
    uint32_t ent_len = 0;
    const uint8_t *req_ptr = NULL;
    uint32_t req_len = 0;

    for (uint32_t i = 0; i < count; ++i) {
        uint32_t slot = get_be32(sb + 12u + i * 8u);
        uint32_t off  = get_be32(sb + 16u + i * 8u);
        if (off + 8u > sb_len) return MB_ERR_VERIFY_FAILED;
        uint32_t blen = get_be32(sb + off + 4u);
        if (off + blen > sb_len) return MB_ERR_VERIFY_FAILED;

        if (slot == MB_CSSLOT_CODEDIRECTORY) {
            cd = sb + off;
            cd_len = blen;
        } else if (slot == MB_CSSLOT_REQUIREMENTS) {
            req_ptr = sb + off;
            req_len = blen;
        } else if (slot == MB_CSSLOT_ENTITLEMENTS) {
            ent_ptr = sb + off;
            ent_len = blen;
            report->has_entitlements = true;
        } else if (slot == MB_CSSLOT_SIGNATURESLOT) {
            if (get_be32(sb + off) == MB_CSMAGIC_BLOBWRAPPER && blen > 8u) {
                report->has_cms_blob = true;
            }
        }
    }

    if (!cd || cd_len < 44u || get_be32(cd) != MB_CSMAGIC_CODEDIRECTORY) {
        snprintf(report->error_message, sizeof(report->error_message), "Missing or invalid CodeDirectory");
        return MB_ERR_VERIFY_FAILED;
    }

    report->version    = get_be32(cd + 8);
    uint32_t flags     = get_be32(cd + 12);
    uint32_t hash_off  = get_be32(cd + 16);
    uint32_t ident_off = get_be32(cd + 20);
    uint32_t n_special = get_be32(cd + 24);
    uint32_t n_code    = get_be32(cd + 28);
    uint32_t code_lim  = get_be32(cd + 32);
    uint8_t  hash_size = cd[36];
    uint8_t  hash_type = cd[37];
    uint8_t  page_sh   = cd[39];

    report->is_adhoc   = (flags & MB_CS_ADHOC) != 0;
    report->code_limit = code_lim;
    report->code_slots = n_code;

    if (hash_size != MB_SHA256_DIGEST_LEN || hash_type != MB_CS_HASHTYPE_SHA256 || page_sh != MB_CS_PAGE_SHIFT) {
        snprintf(report->error_message, sizeof(report->error_message), "Unsupported CodeDirectory hash/page parameters");
        return MB_ERR_VERIFY_FAILED;
    }
    if (code_lim > size || hash_off < n_special * MB_SHA256_DIGEST_LEN ||
        (uint64_t)hash_off + (uint64_t)n_code * MB_SHA256_DIGEST_LEN > cd_len) {
        snprintf(report->error_message, sizeof(report->error_message), "CodeDirectory hash table out of bounds");
        return MB_ERR_VERIFY_FAILED;
    }

    if (ident_off < cd_len) {
        size_t maxl = cd_len - ident_off;
        size_t n = 0;
        while (n < maxl && n + 1 < sizeof(report->identifier) && cd[ident_off + n] != 0) {
            report->identifier[n] = (char)cd[ident_off + n];
            n++;
        }
        report->identifier[n] = '\0';
    }
    if (report->version >= 0x20200u && cd_len >= 52u) {
        uint32_t team_off = get_be32(cd + 48);
        if (team_off > 0 && team_off < cd_len) {
            size_t maxl = cd_len - team_off;
            size_t n = 0;
            while (n < maxl && n + 1 < sizeof(report->team_id) && cd[team_off + n] != 0) {
                report->team_id[n] = (char)cd[team_off + n];
                n++;
            }
            report->team_id[n] = '\0';
        }
    }

    /* Verify special slot hashes for Requirements (-2) and Entitlements (-5) */
    if (req_ptr && n_special >= 2u) {
        uint8_t digest[MB_SHA256_DIGEST_LEN];
        mb_sha256_oneshot(req_ptr, req_len, digest);
        if (memcmp(digest, cd + hash_off - 2u * MB_SHA256_DIGEST_LEN, MB_SHA256_DIGEST_LEN) != 0) {
            snprintf(report->error_message, sizeof(report->error_message), "Special slot -2 (Requirements) hash mismatch");
            return MB_ERR_VERIFY_FAILED;
        }
    }
    if (ent_ptr && n_special >= 5u) {
        uint8_t digest[MB_SHA256_DIGEST_LEN];
        mb_sha256_oneshot(ent_ptr, ent_len, digest);
        if (memcmp(digest, cd + hash_off - 5u * MB_SHA256_DIGEST_LEN, MB_SHA256_DIGEST_LEN) != 0) {
            snprintf(report->error_message, sizeof(report->error_message), "Special slot -5 (Entitlements) hash mismatch");
            return MB_ERR_VERIFY_FAILED;
        }
    }

    /* Verify EVERY 4KB code page hash */
    for (uint32_t p = 0; p < n_code; ++p) {
        uint32_t off = p * MB_CS_PAGE_SIZE;
        uint32_t rem = code_lim - off;
        uint32_t chunk = (rem < MB_CS_PAGE_SIZE) ? rem : MB_CS_PAGE_SIZE;
        uint8_t digest[MB_SHA256_DIGEST_LEN];
        mb_sha256_oneshot(data + off, chunk, digest);
        if (memcmp(digest, cd + hash_off + p * MB_SHA256_DIGEST_LEN, MB_SHA256_DIGEST_LEN) != 0) {
            snprintf(report->error_message, sizeof(report->error_message), "Code page %u SHA-256 mismatch (tampered binary)", p);
            return MB_ERR_VERIFY_FAILED;
        }
        report->verified_pages++;
    }

    /* Compute Apple CDHash */
    mb_sha256_oneshot(cd, cd_len, report->cdhash);
    report->valid = true;
    return MB_OK;
}

mb_status_t mb_codesign_verify_file(const char *path, mb_codesign_verify_t *report) {
    if (!path || !report) return MB_ERR_INVALID_ARG;
    FILE *f = fopen(path, "rb");
    if (!f) return MB_ERR_IO;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return MB_ERR_IO; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return MB_ERR_IO; }
    rewind(f);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1u);
    if (!buf) { fclose(f); return MB_ERR_OOM; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return MB_ERR_IO;
    }
    fclose(f);
    mb_status_t st = mb_codesign_verify_buffer(buf, (size_t)sz, report);
    free(buf);
    return st;
}
