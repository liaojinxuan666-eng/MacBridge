#include "mb_retarget.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t   len;
    size_t   cap;
} mb_bytebuf_t;

static bool bb_append(mb_bytebuf_t *bb, const void *src, size_t n) {
    if (bb->len + n > bb->cap) {
        size_t next = bb->cap ? bb->cap * 2u : 4096u;
        while (next < bb->len + n) next *= 2u;
        uint8_t *p = (uint8_t *)realloc(bb->data, next);
        if (!p) return false;
        bb->data = p;
        bb->cap = next;
    }
    memcpy(bb->data + bb->len, src, n);
    bb->len += n;
    return true;
}

static bool bb_append_dylib_cmd(mb_bytebuf_t *bb, uint32_t cmd, const char *path,
                                uint32_t timestamp, uint32_t cur_ver, uint32_t compat_ver) {
    size_t slen = strlen(path) + 1u;
    uint32_t cmdsize = mb_align8((uint32_t)(sizeof(mb_dylib_command_t) + slen));
    uint8_t *tmp = (uint8_t *)calloc(1, cmdsize);
    if (!tmp) return false;

    mb_dylib_command_t dc;
    dc.cmd = cmd;
    dc.cmdsize = cmdsize;
    dc.dylib.name.offset = (uint32_t)sizeof(mb_dylib_command_t);
    dc.dylib.timestamp = timestamp;
    dc.dylib.current_version = cur_ver;
    dc.dylib.compatibility_version = compat_ver;
    memcpy(tmp, &dc, sizeof(dc));
    memcpy(tmp + sizeof(dc), path, slen);

    bool ok = bb_append(bb, tmp, cmdsize);
    free(tmp);
    return ok;
}

static bool bb_append_rpath_cmd(mb_bytebuf_t *bb, const char *path) {
    size_t slen = strlen(path) + 1u;
    uint32_t cmdsize = mb_align8((uint32_t)(sizeof(mb_rpath_command_t) + slen));
    uint8_t *tmp = (uint8_t *)calloc(1, cmdsize);
    if (!tmp) return false;

    mb_rpath_command_t rc;
    rc.cmd = MB_LC_RPATH;
    rc.cmdsize = cmdsize;
    rc.path.offset = (uint32_t)sizeof(mb_rpath_command_t);
    memcpy(tmp, &rc, sizeof(rc));
    memcpy(tmp + sizeof(rc), path, slen);

    bool ok = bb_append(bb, tmp, cmdsize);
    free(tmp);
    return ok;
}

static bool extract_cmd_string(const uint8_t *cmd_ptr, uint32_t cmdsize, uint32_t off,
                               char *out, size_t cap) {
    if (off >= cmdsize || cap == 0) return false;
    size_t max_len = cmdsize - off;
    const char *s = (const char *)(cmd_ptr + off);
    size_t len = 0;
    while (len < max_len && s[len] != '\0') len++;
    if (len >= cap) len = cap - 1u;
    memcpy(out, s, len);
    out[len] = '\0';
    return true;
}

static bool has_rpath(const uint8_t *slice, const mb_mach_header_64_t *hdr, const char *target) {
    size_t cursor = sizeof(mb_mach_header_64_t);
    size_t end = sizeof(mb_mach_header_64_t) + hdr->sizeofcmds;
    for (uint32_t i = 0; i < hdr->ncmds; ++i) {
        if (cursor + sizeof(mb_load_command_t) > end) break;
        mb_load_command_t lc;
        memcpy(&lc, slice + cursor, sizeof(lc));
        if (lc.cmd == MB_LC_RPATH && lc.cmdsize >= sizeof(mb_rpath_command_t) && cursor + lc.cmdsize <= end) {
            mb_rpath_command_t rc;
            memcpy(&rc, slice + cursor, sizeof(rc));
            char buf[512];
            if (extract_cmd_string(slice + cursor, lc.cmdsize, rc.path.offset, buf, sizeof(buf))) {
                if (strcmp(buf, target) == 0) return true;
            }
        }
        cursor += lc.cmdsize;
    }
    return false;
}

static bool has_loaded_dylib(const uint8_t *cmds_buf, size_t cmds_len, const char *target) {
    size_t cursor = 0;
    while (cursor + sizeof(mb_load_command_t) <= cmds_len) {
        mb_load_command_t lc;
        memcpy(&lc, cmds_buf + cursor, sizeof(lc));
        if (lc.cmdsize < sizeof(mb_load_command_t) || cursor + lc.cmdsize > cmds_len) break;
        if ((lc.cmd == MB_LC_LOAD_DYLIB || lc.cmd == MB_LC_LOAD_WEAK_DYLIB) &&
            lc.cmdsize >= sizeof(mb_dylib_command_t)) {
            mb_dylib_command_t dc;
            memcpy(&dc, cmds_buf + cursor, sizeof(dc));
            char buf[512];
            if (extract_cmd_string(cmds_buf + cursor, lc.cmdsize, dc.dylib.name.offset, buf, sizeof(buf))) {
                if (strcmp(buf, target) == 0) return true;
            }
        }
        cursor += lc.cmdsize;
    }
    return false;
}

void mb_retarget_options_default(mb_retarget_options_t *opts) {
    if (!opts) return;
    memset(opts, 0, sizeof(*opts));
    opts->target_platform       = MB_PLATFORM_IOS;
    opts->target_minos          = MB_MAKE_VERSION(16, 0, 0);
    opts->target_sdk            = MB_MAKE_VERSION(18, 0, 0);
    opts->convert_exec_to_dylib = true;
    opts->inject_runtime_dylib  = true;
    opts->inject_default_rpaths = true;
    opts->strip_code_signature  = true;
    opts->override_id_dylib     = NULL;
    opts->runtime_dylib_path    = "@rpath/MacBridgeRuntime.framework/MacBridgeRuntime";
}

mb_status_t mb_retarget_buffer(
    const uint8_t               *in_data,
    size_t                       in_size,
    const char                  *binary_name,
    const mb_retarget_options_t *opts_in,
    uint8_t                    **out_data,
    size_t                      *out_size,
    mb_retarget_result_t        *result_out)
{
    if (!in_data || !out_data || !out_size) return MB_ERR_INVALID_ARG;
    *out_data = NULL;
    *out_size = 0;

    mb_retarget_options_t opts;
    if (opts_in) {
        opts = *opts_in;
    } else {
        mb_retarget_options_default(&opts);
    }
    if (!opts.runtime_dylib_path) {
        opts.runtime_dylib_path = "@rpath/MacBridgeRuntime.framework/MacBridgeRuntime";
    }

    mb_retarget_result_t res;
    memset(&res, 0, sizeof(res));

    /* Step 1: Inspect input and locate ARM64 slice */
    mb_inspect_report_t report;
    mb_status_t st = mb_inspect_buffer(in_data, in_size, &report);
    if (st != MB_OK) {
        mb_inspect_report_free(&report);
        return st;
    }
    if (!report.has_arm64) {
        mb_inspect_report_free(&report);
        return MB_ERR_NO_ARM64_SLICE;
    }
    if (report.is_encrypted) {
        mb_inspect_report_free(&report);
        return MB_ERR_ENCRYPTED;
    }

    res.thinned_fat = report.is_fat;
    res.preserved_entryoff = report.entryoff;

    const uint8_t *slice_src = in_data + report.arm64_slice_offset;
    size_t slice_size = (size_t)report.arm64_slice_size;
    uint32_t codesig_off = report.codesig_off;
    uint32_t codesig_size = report.codesig_size;
    bool had_codesig = report.has_code_signature;
    bool had_id_dylib = report.has_id_dylib;
    mb_inspect_report_free(&report);

    /* Copy thin ARM64 slice into owned mutable buffer */
    uint8_t *work = (uint8_t *)malloc(slice_size);
    if (!work) return MB_ERR_OOM;
    memcpy(work, slice_src, slice_size);
    size_t work_size = slice_size;

    mb_mach_header_64_t hdr;
    memcpy(&hdr, work, sizeof(hdr));

    /* Determine first section file offset (hard ceiling for load commands!) */
    size_t orig_cmds_end = sizeof(mb_mach_header_64_t) + hdr.sizeofcmds;
    if (orig_cmds_end > work_size) {
        free(work);
        return MB_ERR_MALFORMED;
    }

    uint32_t first_sect_off = UINT32_MAX;
    bool has_build_version = false;
    bool trim_codesig_tail = false;

    /* First pass: locate first section offset and verify whether LC_CODE_SIGNATURE sits at EOF */
    {
        size_t cur = sizeof(mb_mach_header_64_t);
        for (uint32_t i = 0; i < hdr.ncmds; ++i) {
            mb_load_command_t lc;
            memcpy(&lc, work + cur, sizeof(lc));
            if (lc.cmd == MB_LC_SEGMENT_64 && lc.cmdsize >= sizeof(mb_segment_command_64_t)) {
                mb_segment_command_64_t seg;
                memcpy(&seg, work + cur, sizeof(seg));
                for (uint32_t s = 0; s < seg.nsects; ++s) {
                    mb_section_64_t sect;
                    memcpy(&sect, work + cur + sizeof(mb_segment_command_64_t) + (size_t)s * sizeof(mb_section_64_t), sizeof(sect));
                    if (sect.offset > 0 && sect.size > 0 && sect.offset < first_sect_off) {
                        first_sect_off = sect.offset;
                    }
                }
                if (opts.strip_code_signature && had_codesig &&
                    strncmp(seg.segname, "__LINKEDIT", 16) == 0) {
                    uint64_t sig_end = (uint64_t)codesig_off + codesig_size;
                    if (sig_end == work_size && (uint64_t)codesig_off >= seg.fileoff &&
                        sig_end == seg.fileoff + seg.filesize) {
                        trim_codesig_tail = true;
                    }
                }
            } else if (lc.cmd == MB_LC_BUILD_VERSION) {
                has_build_version = true;
            }
            cur += lc.cmdsize;
        }
    }

    /* For object files or minimal binaries without sections, allow up to file size */
    uint32_t header_limit = (first_sect_off != UINT32_MAX) ? first_sect_off : (uint32_t)work_size;

    /* Step 2: Patch Mach-O header filetype */
    bool converting_exec = (opts.convert_exec_to_dylib && hdr.filetype == MB_MH_EXECUTE);
    if (converting_exec) {
        hdr.filetype = MB_MH_DYLIB;
        /* Keep MH_PIE | MH_DYLDLINK | MH_TWOLEVEL; strip execute-only incompatible bits if any */
        res.converted_to_dylib = true;
    }

    /* Step 3: Rebuild & compact all load commands cleanly */
    mb_bytebuf_t new_cmds = {0};
    uint32_t new_ncmds = 0;

    size_t cur = sizeof(mb_mach_header_64_t);
    for (uint32_t i = 0; i < hdr.ncmds; ++i) {
        mb_load_command_t lc;
        memcpy(&lc, work + cur, sizeof(lc));
        const uint8_t *cmd_ptr = work + cur;

        /* Strip invalidated LC_CODE_SIGNATURE (reclaims 16 bytes of header space!) */
        if (lc.cmd == MB_LC_CODE_SIGNATURE && opts.strip_code_signature) {
            res.stripped_signature = true;
            cur += lc.cmdsize;
            continue;
        }

        /* When converting MH_EXECUTE -> MH_DYLIB, LC_LOAD_DYLINKER (/usr/lib/dyld) is
           only used by kernel execve() and unused in dylibs (reclaims 32 bytes!) */
        if (converting_exec && lc.cmd == MB_LC_LOAD_DYLINKER) {
            cur += lc.cmdsize;
            continue;
        }

        /* LC_SOURCE_VERSION is non-functional build metadata (reclaims 16 bytes for tight ld64 headers) */
        if (converting_exec && lc.cmd == MB_LC_SOURCE_VERSION) {
            cur += lc.cmdsize;
            continue;
        }

        /* Patch __PAGEZERO and __LINKEDIT */
        if (lc.cmd == MB_LC_SEGMENT_64 && lc.cmdsize >= sizeof(mb_segment_command_64_t)) {
            uint8_t *seg_copy = (uint8_t *)malloc(lc.cmdsize);
            if (!seg_copy) {
                free(new_cmds.data);
                free(work);
                return MB_ERR_OOM;
            }
            memcpy(seg_copy, cmd_ptr, lc.cmdsize);
            mb_segment_command_64_t seg;
            memcpy(&seg, seg_copy, sizeof(seg));

            if (converting_exec && strncmp(seg.segname, "__PAGEZERO", 16) == 0) {
                /*
                 * LiveContainer proven __PAGEZERO shrink:
                 * Keep __TEXT at 0x100000000 intact while shrinking __PAGEZERO from
                 * 4GB down to a single 16KB guard page [0xFFFFC000, 0x100000000) so
                 * iOS dlopen() can map the binary without exhausting address space.
                 */
                if (seg.vmsize > MB_ARM64_PAGE_SIZE) {
                    uint64_t orig_end = seg.vmaddr + seg.vmsize;
                    if (orig_end >= MB_ARM64_PAGE_SIZE) {
                        seg.vmaddr = orig_end - MB_ARM64_PAGE_SIZE;
                        seg.vmsize = MB_ARM64_PAGE_SIZE;
                    } else {
                        seg.vmaddr = MB_PATCHED_PAGEZERO_VMADDR;
                        seg.vmsize = MB_PATCHED_PAGEZERO_VMSIZE;
                    }
                    seg.fileoff = 0;
                    seg.filesize = 0;
                    seg.maxprot = 0;
                    seg.initprot = 0;
                    memcpy(seg_copy, &seg, sizeof(seg));
                    res.patched_pagezero = true;
                }
            } else if (trim_codesig_tail && strncmp(seg.segname, "__LINKEDIT", 16) == 0) {
                seg.filesize = (uint64_t)codesig_off - seg.fileoff;
                seg.vmsize = mb_align_page(seg.filesize);
                memcpy(seg_copy, &seg, sizeof(seg));
            }

            if (!bb_append(&new_cmds, seg_copy, lc.cmdsize)) {
                free(seg_copy);
                free(new_cmds.data);
                free(work);
                return MB_ERR_OOM;
            }
            free(seg_copy);
            new_ncmds++;
            cur += lc.cmdsize;
            continue;
        }

        /* Retarget LC_BUILD_VERSION: PLATFORM_MACOS -> target iOS platform (strip optional build tool records to save 8B/tool) */
        if (lc.cmd == MB_LC_BUILD_VERSION && lc.cmdsize >= sizeof(mb_build_version_command_t)) {
            mb_build_version_command_t bv;
            memcpy(&bv, cmd_ptr, sizeof(bv));
            bv.cmd = MB_LC_BUILD_VERSION;
            bv.cmdsize = sizeof(mb_build_version_command_t);
            bv.platform = opts.target_platform;
            bv.minos = opts.target_minos;
            bv.sdk = opts.target_sdk;
            bv.ntools = 0;
            if (!bb_append(&new_cmds, &bv, sizeof(bv))) {
                free(new_cmds.data);
                free(work);
                return MB_ERR_OOM;
            }
            res.patched_platform = true;
            new_ncmds++;
            cur += lc.cmdsize;
            continue;
        }

        /* Upgrade legacy LC_VERSION_MIN_MACOSX -> LC_BUILD_VERSION (modern dyld4 preferred) */
        if (lc.cmd == MB_LC_VERSION_MIN_MACOSX && lc.cmdsize >= sizeof(mb_version_min_command_t)) {
            if (!has_build_version) {
                mb_build_version_command_t bv;
                memset(&bv, 0, sizeof(bv));
                bv.cmd = MB_LC_BUILD_VERSION;
                bv.cmdsize = sizeof(mb_build_version_command_t);
                bv.platform = opts.target_platform;
                bv.minos = opts.target_minos;
                bv.sdk = opts.target_sdk;
                bv.ntools = 0;
                if (!bb_append(&new_cmds, &bv, sizeof(bv))) {
                    free(new_cmds.data);
                    free(work);
                    return MB_ERR_OOM;
                }
                has_build_version = true;
                res.patched_platform = true;
                new_ncmds++;
            }
            cur += lc.cmdsize;
            continue;
        }

        /* Rewrite LC_ID_DYLIB if it points to /opt/homebrew or /usr/local */
        if (lc.cmd == MB_LC_ID_DYLIB && lc.cmdsize >= sizeof(mb_dylib_command_t)) {
            mb_dylib_command_t dc;
            memcpy(&dc, cmd_ptr, sizeof(dc));
            char orig_id[512];
            if (extract_cmd_string(cmd_ptr, lc.cmdsize, dc.dylib.name.offset, orig_id, sizeof(orig_id))) {
                mb_dylib_resolution_t id_res;
                bool changed = mb_resolve_dylib_path(orig_id, &id_res);
                const char *final_id = (changed && id_res.classification == MB_DYLIB_CLASS_HOMEBREW_LOCAL)
                    ? id_res.rewritten_path
                    : orig_id;
                if (!bb_append_dylib_cmd(&new_cmds, MB_LC_ID_DYLIB, final_id,
                                         dc.dylib.timestamp,
                                         dc.dylib.current_version,
                                         dc.dylib.compatibility_version)) {
                    free(new_cmds.data);
                    free(work);
                    return MB_ERR_OOM;
                }
                new_ncmds++;
                cur += lc.cmdsize;
                continue;
            }
        }

        /* Rewrite LC_LOAD_DYLIB / WEAK / REEXPORT / UPWARD framework paths */
        if ((lc.cmd == MB_LC_LOAD_DYLIB || lc.cmd == MB_LC_LOAD_WEAK_DYLIB ||
             lc.cmd == MB_LC_REEXPORT_DYLIB || lc.cmd == MB_LC_LOAD_UPWARD_DYLIB) &&
            lc.cmdsize >= sizeof(mb_dylib_command_t)) {
            mb_dylib_command_t dc;
            memcpy(&dc, cmd_ptr, sizeof(dc));
            char orig_path[512];
            if (extract_cmd_string(cmd_ptr, lc.cmdsize, dc.dylib.name.offset, orig_path, sizeof(orig_path))) {
                mb_dylib_resolution_t dylib_res;
                bool changed = mb_resolve_dylib_path(orig_path, &dylib_res);
                const char *final_path = changed ? dylib_res.rewritten_path : orig_path;
                if (changed) {
                    res.rewritten_dylib_count++;
                }
                /* Compact string padding too, reclaiming header bytes when /Versions/X/ is removed */
                if (!bb_append_dylib_cmd(&new_cmds, lc.cmd, final_path,
                                         dc.dylib.timestamp,
                                         dc.dylib.current_version,
                                         dc.dylib.compatibility_version)) {
                    free(new_cmds.data);
                    free(work);
                    return MB_ERR_OOM;
                }
                new_ncmds++;
                cur += lc.cmdsize;
                continue;
            }
        }

        /* Default: preserve load command verbatim */
        if (!bb_append(&new_cmds, cmd_ptr, lc.cmdsize)) {
            free(new_cmds.data);
            free(work);
            return MB_ERR_OOM;
        }
        new_ncmds++;
        cur += lc.cmdsize;
    }

    /* Step 4: If binary had no platform command at all, append LC_BUILD_VERSION */
    if (!has_build_version) {
        mb_build_version_command_t bv;
        memset(&bv, 0, sizeof(bv));
        bv.cmd = MB_LC_BUILD_VERSION;
        bv.cmdsize = sizeof(mb_build_version_command_t);
        bv.platform = opts.target_platform;
        bv.minos = opts.target_minos;
        bv.sdk = opts.target_sdk;
        bv.ntools = 0;
        if (!bb_append(&new_cmds, &bv, sizeof(bv))) {
            free(new_cmds.data);
            free(work);
            return MB_ERR_OOM;
        }
        res.patched_platform = true;
        new_ncmds++;
    }

    /* Reserve 16 bytes for future LC_CODE_SIGNATURE when stripping codesig */
    const size_t codesig_reserve = opts.strip_code_signature ? sizeof(mb_linkedit_data_command_t) : 0u;

    /* Step 5: Ensure LC_ID_DYLIB exists for MH_DYLIB (mandatory for iOS dyld4!) */
    if (hdr.filetype == MB_MH_DYLIB && !had_id_dylib) {
        char id_path[256];
        if (opts.override_id_dylib && opts.override_id_dylib[0] != '\0') {
            snprintf(id_path, sizeof(id_path), "%s", opts.override_id_dylib);
        } else {
            const char *base = (binary_name && binary_name[0]) ? binary_name : "guest";
            snprintf(id_path, sizeof(id_path), "@rpath/%s.dylib", base);
        }
        size_t full_cmd_sz = mb_align8((uint32_t)(sizeof(mb_dylib_command_t) + strlen(id_path) + 1u));
        size_t cur_used = sizeof(mb_mach_header_64_t) + new_cmds.len;
        /* If tight Apple ld64 header cannot fit full name + 16B codesig reserve, fall back to compact "@rpath/m" (32B) */
        if (cur_used + full_cmd_sz + codesig_reserve > header_limit) {
            snprintf(id_path, sizeof(id_path), "@rpath/m");
        }
        if (!bb_append_dylib_cmd(&new_cmds, MB_LC_ID_DYLIB, id_path,
                                 0, MB_MAKE_VERSION(1, 0, 0), MB_MAKE_VERSION(1, 0, 0))) {
            free(new_cmds.data);
            free(work);
            return MB_ERR_OOM;
        }
        res.added_id_dylib = true;
        new_ncmds++;
    }

    /* Validate mandatory commands fit cleanly before first __TEXT section */
    if (sizeof(mb_mach_header_64_t) + new_cmds.len > header_limit) {
        free(new_cmds.data);
        free(work);
        return MB_ERR_NO_HEADER_SPACE;
    }

    /* Step 6: Optionally inject MacBridgeRuntime dylib if header budget allows (host app already links it!) */
    if (opts.inject_runtime_dylib && !has_loaded_dylib(new_cmds.data, new_cmds.len, opts.runtime_dylib_path)) {
        size_t need = mb_align8((uint32_t)(sizeof(mb_dylib_command_t) + strlen(opts.runtime_dylib_path) + 1u));
        if (sizeof(mb_mach_header_64_t) + new_cmds.len + need + codesig_reserve <= header_limit) {
            if (!bb_append_dylib_cmd(&new_cmds, MB_LC_LOAD_DYLIB, opts.runtime_dylib_path,
                                     2, MB_MAKE_VERSION(1, 0, 0), MB_MAKE_VERSION(1, 0, 0))) {
                free(new_cmds.data);
                free(work);
                return MB_ERR_OOM;
            }
            res.injected_runtime = true;
            new_ncmds++;
        }
    }

    /* Step 7: Optionally inject @rpaths as header budget permits (MacBridgeHost already provides @executable_path/Frameworks) */
    if (opts.inject_default_rpaths) {
        const char *rpaths[] = {
            "@executable_path/Frameworks",
            "@loader_path/../Frameworks",
            "@loader_path/Frameworks"
        };
        for (size_t r = 0; r < sizeof(rpaths) / sizeof(rpaths[0]); ++r) {
            if (!has_rpath(work, &hdr, rpaths[r])) {
                size_t need = mb_align8((uint32_t)(sizeof(mb_rpath_command_t) + strlen(rpaths[r]) + 1u));
                if (sizeof(mb_mach_header_64_t) + new_cmds.len + need + codesig_reserve <= header_limit) {
                    if (!bb_append_rpath_cmd(&new_cmds, rpaths[r])) {
                        free(new_cmds.data);
                        free(work);
                        return MB_ERR_OOM;
                    }
                    res.added_rpath_count++;
                    new_ncmds++;
                }
            }
        }
    }

    /* Step 8: Validate that rebuilt load commands fit cleanly before first __TEXT section */
    size_t new_total_header = sizeof(mb_mach_header_64_t) + new_cmds.len;
    if (new_total_header > header_limit) {
        free(new_cmds.data);
        free(work);
        return MB_ERR_NO_HEADER_SPACE;
    }

    /* Zero old load command region + slack up to header_limit, then write updated header & cmds */
    if (orig_cmds_end > sizeof(mb_mach_header_64_t)) {
        memset(work + sizeof(mb_mach_header_64_t), 0, orig_cmds_end - sizeof(mb_mach_header_64_t));
    }
    hdr.ncmds = new_ncmds;
    hdr.sizeofcmds = (uint32_t)new_cmds.len;
    memcpy(work, &hdr, sizeof(hdr));
    memcpy(work + sizeof(mb_mach_header_64_t), new_cmds.data, new_cmds.len);
    free(new_cmds.data);

    /* Step 9: Trim stripped code signature blob at EOF if safe */
    if (trim_codesig_tail) {
        work_size = (size_t)codesig_off;
    }

    res.final_header_slack = (uint32_t)(header_limit - new_total_header);
    snprintf(res.summary, sizeof(res.summary),
             "Retargeted arm64 -> %s (iOS %u.%u): %s, rewritten %zu dylibs, %zu rpaths added, %uB header slack left",
             mb_platform_name(opts.target_platform),
             MB_VER_MAJOR(opts.target_minos), MB_VER_MINOR(opts.target_minos),
             res.converted_to_dylib ? "MH_EXECUTE->MH_DYLIB" : mb_filetype_name(hdr.filetype),
             res.rewritten_dylib_count,
             res.added_rpath_count,
             res.final_header_slack);

    *out_data = work;
    *out_size = work_size;
    if (result_out) *result_out = res;
    return MB_OK;
}

mb_status_t mb_retarget_file(
    const char                  *in_path,
    const char                  *out_path,
    const mb_retarget_options_t *opts,
    mb_retarget_result_t        *result)
{
    if (!in_path || !out_path) return MB_ERR_INVALID_ARG;

    FILE *fin = fopen(in_path, "rb");
    if (!fin) return MB_ERR_IO;
    if (fseek(fin, 0, SEEK_END) != 0) { fclose(fin); return MB_ERR_IO; }
    long sz = ftell(fin);
    if (sz < 0) { fclose(fin); return MB_ERR_IO; }
    rewind(fin);

    uint8_t *in_buf = (uint8_t *)malloc((size_t)sz + 1u);
    if (!in_buf) { fclose(fin); return MB_ERR_OOM; }
    if (fread(in_buf, 1, (size_t)sz, fin) != (size_t)sz) {
        free(in_buf);
        fclose(fin);
        return MB_ERR_IO;
    }
    fclose(fin);

    const char *slash = strrchr(in_path, '/');
    const char *base = slash ? (slash + 1) : in_path;

    uint8_t *out_buf = NULL;
    size_t out_sz = 0;
    mb_status_t st = mb_retarget_buffer(in_buf, (size_t)sz, base, opts, &out_buf, &out_sz, result);
    free(in_buf);
    if (st != MB_OK) return st;

    FILE *fout = fopen(out_path, "wb");
    if (!fout) {
        free(out_buf);
        return MB_ERR_IO;
    }
    size_t written = fwrite(out_buf, 1, out_sz, fout);
    fclose(fout);
    free(out_buf);

    return (written == out_sz) ? MB_OK : MB_ERR_IO;
}
