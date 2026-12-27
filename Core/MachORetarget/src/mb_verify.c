#include "mb_retarget.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

static void add_msg(mb_verify_report_t *rep, bool is_error, const char *fmt, ...) {
    if (is_error) rep->error_count++;
    else rep->warning_count++;

    if (rep->message_count < 32u) {
        char body[220];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(body, sizeof(body), fmt, ap);
        va_end(ap);
        snprintf(rep->messages[rep->message_count++], 256u, "%s: %s",
                 is_error ? "ERROR" : "WARN", body);
    }
}

mb_status_t mb_verify_ios_buffer(const uint8_t *data, size_t size, bool expect_dylib, mb_verify_report_t *report) {
    if (!data || !report || size < sizeof(mb_mach_header_64_t)) {
        return MB_ERR_INVALID_ARG;
    }
    memset(report, 0, sizeof(*report));

    mb_mach_header_64_t hdr;
    memcpy(&hdr, data, sizeof(hdr));

    /* 1. Thin ARM64 Mach-O check */
    if (hdr.magic == MB_FAT_CIGAM || hdr.magic == MB_FAT_MAGIC ||
        hdr.magic == MB_FAT_CIGAM_64 || hdr.magic == MB_FAT_MAGIC_64) {
        add_msg(report, true, "Binary is still Universal (FAT); thin to arm64 before iOS dlopen()");
        report->passed = false;
        return MB_ERR_VERIFY_FAILED;
    }
    if (hdr.magic != MB_MH_MAGIC_64) {
        add_msg(report, true, "Header magic 0x%08x is not MH_MAGIC_64", hdr.magic);
        report->passed = false;
        return MB_ERR_VERIFY_FAILED;
    }
    if (hdr.cputype != MB_CPU_TYPE_ARM64) {
        add_msg(report, true, "CPU type 0x%08x is not ARM64", hdr.cputype);
    }

    /* 2. Filetype check */
    if (expect_dylib && hdr.filetype != MB_MH_DYLIB) {
        add_msg(report, true, "Expected MH_DYLIB for dlopen() guest loading, found %s", mb_filetype_name(hdr.filetype));
    }

    size_t cmds_end = sizeof(mb_mach_header_64_t) + hdr.sizeofcmds;
    if (cmds_end > size) {
        add_msg(report, true, "sizeofcmds (%u) exceeds binary size (%zu)", hdr.sizeofcmds, size);
        report->passed = false;
        return MB_ERR_VERIFY_FAILED;
    }

    bool saw_build_version = false;
    bool saw_id_dylib = false;
    bool saw_runtime = false;
    uint32_t first_sect_off = UINT32_MAX;

    size_t cur = sizeof(mb_mach_header_64_t);
    for (uint32_t i = 0; i < hdr.ncmds; ++i) {
        if (cur + sizeof(mb_load_command_t) > cmds_end) {
            add_msg(report, true, "Load command %u truncated past sizeofcmds", i);
            break;
        }
        mb_load_command_t lc;
        memcpy(&lc, data + cur, sizeof(lc));
        if (lc.cmdsize < sizeof(mb_load_command_t) || (lc.cmdsize % 8u) != 0 || cur + lc.cmdsize > cmds_end) {
            add_msg(report, true, "Load command %u (0x%x) has invalid or unaligned cmdsize %u", i, lc.cmd, lc.cmdsize);
            break;
        }

        const uint8_t *cmd_ptr = data + cur;
        switch (lc.cmd) {
            case MB_LC_SEGMENT_64: {
                mb_segment_command_64_t seg;
                memcpy(&seg, cmd_ptr, sizeof(seg));
                if (seg.filesize > 0 && seg.fileoff + seg.filesize > size) {
                    add_msg(report, true, "Segment %.16s exceeds file size (off=%llu len=%llu file=%zu)",
                            seg.segname, (unsigned long long)seg.fileoff, (unsigned long long)seg.filesize, size);
                }
                if (strncmp(seg.segname, "__PAGEZERO", 16) == 0 && expect_dylib) {
                    if (seg.vmsize > MB_ARM64_PAGE_SIZE) {
                        add_msg(report, true, "__PAGEZERO vmsize 0x%llx too large for dlopen() (must be <= 0x4000)",
                                (unsigned long long)seg.vmsize);
                    }
                }
                for (uint32_t s = 0; s < seg.nsects; ++s) {
                    mb_section_64_t sect;
                    memcpy(&sect, cmd_ptr + sizeof(mb_segment_command_64_t) + (size_t)s * sizeof(mb_section_64_t), sizeof(sect));
                    if (sect.offset > 0 && sect.size > 0 && sect.offset < first_sect_off) {
                        first_sect_off = sect.offset;
                    }
                }
                break;
            }
            case MB_LC_BUILD_VERSION: {
                mb_build_version_command_t bv;
                memcpy(&bv, cmd_ptr, sizeof(bv));
                saw_build_version = true;
                if (bv.platform != MB_PLATFORM_IOS && bv.platform != MB_PLATFORM_IOSSIMULATOR) {
                    add_msg(report, true, "LC_BUILD_VERSION platform is %s (must be iOS or iOS Simulator)",
                            mb_platform_name(bv.platform));
                }
                break;
            }
            case MB_LC_VERSION_MIN_MACOSX: {
                add_msg(report, true, "Residual LC_VERSION_MIN_MACOSX present; dyld4 on iOS will reject it");
                break;
            }
            case MB_LC_ID_DYLIB: {
                saw_id_dylib = true;
                break;
            }
            case MB_LC_LOAD_DYLIB:
            case MB_LC_LOAD_WEAK_DYLIB:
            case MB_LC_REEXPORT_DYLIB:
            case MB_LC_LOAD_UPWARD_DYLIB: {
                mb_dylib_command_t dc;
                memcpy(&dc, cmd_ptr, sizeof(dc));
                if (dc.dylib.name.offset < lc.cmdsize) {
                    const char *p = (const char *)(cmd_ptr + dc.dylib.name.offset);
                    if (strstr(p, "MacBridgeRuntime.framework") != NULL) {
                        saw_runtime = true;
                    }
                    if (strstr(p, "/System/Library/Frameworks/") != NULL && strstr(p, "/Versions/") != NULL) {
                        add_msg(report, true, "Unflattened macOS framework path remains: %s", p);
                    }
                    if (strstr(p, "/System/Library/Frameworks/AppKit.framework") != NULL ||
                        strstr(p, "/System/Library/Frameworks/Cocoa.framework") != NULL) {
                        add_msg(report, true, "Unshimmed AppKit/Cocoa reference remains: %s", p);
                    }
                    if (strncmp(p, "/opt/homebrew/", 14) == 0 || strncmp(p, "/usr/local/", 11) == 0) {
                        add_msg(report, false, "Unremapped local library path: %s", p);
                    }
                }
                break;
            }
            case MB_LC_CODE_SIGNATURE: {
                add_msg(report, false, "LC_CODE_SIGNATURE still present (must be re-signed with iOS cert before launch)");
                break;
            }
            default:
                break;
        }
        cur += lc.cmdsize;
    }

    if (cur != cmds_end) {
        add_msg(report, true, "Load commands cursor (%zu) != sizeofcmds end (%zu)", cur, cmds_end);
    }
    if (first_sect_off != UINT32_MAX && cmds_end > first_sect_off) {
        add_msg(report, true, "Load commands (%zu) overlap first section at offset %u", cmds_end, first_sect_off);
    }
    if (!saw_build_version) {
        add_msg(report, true, "Missing LC_BUILD_VERSION for iOS platform");
    }
    if (expect_dylib && !saw_id_dylib) {
        add_msg(report, true, "MH_DYLIB missing required LC_ID_DYLIB command");
    }
    if (!saw_runtime) {
        add_msg(report, false, "MacBridgeRuntime.framework is not injected (POSIX/Bundle hooks inactive)");
    }

    report->passed = (report->error_count == 0);
    return report->passed ? MB_OK : MB_ERR_VERIFY_FAILED;
}

mb_status_t mb_verify_ios_file(const char *path, bool expect_dylib, mb_verify_report_t *report) {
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
    mb_status_t st = mb_verify_ios_buffer(buf, (size_t)sz, expect_dylib, report);
    free(buf);
    return st;
}
