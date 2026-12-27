#include "mb_retarget.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool read_file_all(const char *path, uint8_t **out_buf, size_t *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long sz = ftell(f);
    if (sz < 0) {
        fclose(f);
        return false;
    }
    rewind(f);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz + 1u);
    if (!buf) {
        fclose(f);
        return false;
    }
    size_t n = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    if (n != (size_t)sz) {
        free(buf);
        return false;
    }
    *out_buf = buf;
    *out_size = (size_t)sz;
    return true;
}

static bool has_symbol_already(const mb_inspect_report_t *report, const char *name) {
    for (size_t i = 0; i < report->symbol_count; ++i) {
        if (strcmp(report->symbols[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

static mb_status_t append_symbol(mb_inspect_report_t *report, const char *name) {
    if (!name || name[0] == '\0') return MB_OK;
    if (has_symbol_already(report, name)) return MB_OK;

    mb_symbol_entry_t *grown = (mb_symbol_entry_t *)realloc(
        report->symbols, (report->symbol_count + 1u) * sizeof(mb_symbol_entry_t));
    if (!grown) return MB_ERR_OOM;
    report->symbols = grown;

    mb_symbol_entry_t *e = &report->symbols[report->symbol_count++];
    memset(e, 0, sizeof(*e));
    snprintf(e->name, sizeof(e->name), "%s", name);
    e->status = mb_classify_symbol(e->name, &e->reason);
    if (e->status == MB_SYM_STATUS_UNSUPPORTED) {
        report->unsupported_symbol_count++;
    } else if (e->status == MB_SYM_STATUS_PARTIAL) {
        report->partial_symbol_count++;
    }
    return MB_OK;
}

static mb_status_t append_dylib(mb_inspect_report_t *report, uint32_t cmd, const char *path) {
    mb_dylib_entry_t *grown = (mb_dylib_entry_t *)realloc(
        report->dylibs, (report->dylib_count + 1u) * sizeof(mb_dylib_entry_t));
    if (!grown) return MB_ERR_OOM;
    report->dylibs = grown;

    mb_dylib_entry_t *e = &report->dylibs[report->dylib_count++];
    memset(e, 0, sizeof(*e));
    e->load_cmd = cmd;
    snprintf(e->original_path, sizeof(e->original_path), "%s", path);

    mb_dylib_resolution_t res;
    mb_resolve_dylib_path(path, &res);
    snprintf(e->rewritten_path, sizeof(e->rewritten_path), "%s", res.rewritten_path);
    e->classification = res.classification;
    e->notes = res.notes;

    switch (res.classification) {
        case MB_DYLIB_CLASS_NATIVE_IOS:
        case MB_DYLIB_CLASS_REWRITE_SHARED:
        case MB_DYLIB_CLASS_BUNDLED_APP:
            report->native_dylib_count++;
            break;
        case MB_DYLIB_CLASS_SHIM_PROVIDED:
        case MB_DYLIB_CLASS_HOMEBREW_LOCAL:
            report->shimmed_dylib_count++;
            break;
        case MB_DYLIB_CLASS_UNSUPPORTED:
            report->unsupported_dylib_count++;
            break;
    }
    return MB_OK;
}

static bool extract_lc_string(const uint8_t *cmd_ptr, uint32_t cmdsize, uint32_t str_offset,
                              char *out, size_t out_cap) {
    if (str_offset >= cmdsize || out_cap == 0) return false;
    size_t max_len = cmdsize - str_offset;
    const char *src = (const char *)(cmd_ptr + str_offset);
    size_t len = 0;
    while (len < max_len && src[len] != '\0') {
        len++;
    }
    if (len >= out_cap) len = out_cap - 1u;
    memcpy(out, src, len);
    out[len] = '\0';
    return true;
}

static void parse_chained_fixups_symbols(const uint8_t *slice, size_t slice_size,
                                         uint32_t dataoff, uint32_t datasize,
                                         mb_inspect_report_t *report) {
    if ((uint64_t)dataoff + datasize > slice_size ||
        datasize < sizeof(mb_dyld_chained_fixups_header_t)) {
        return;
    }
    mb_dyld_chained_fixups_header_t hdr;
    memcpy(&hdr, slice + dataoff, sizeof(hdr));
    if (hdr.symbols_offset >= datasize || hdr.imports_offset >= datasize) {
        return;
    }

    const uint8_t *base = slice + dataoff;
    const char *sym_pool = (const char *)(base + hdr.symbols_offset);
    size_t sym_pool_size = datasize - hdr.symbols_offset;

    for (uint32_t i = 0; i < hdr.imports_count; ++i) {
        uint32_t name_off = 0;
        if (hdr.imports_format == MB_DYLD_CHAINED_IMPORT) {
            size_t off = hdr.imports_offset + (size_t)i * sizeof(mb_dyld_chained_import_t);
            if (off + sizeof(mb_dyld_chained_import_t) > datasize) break;
            mb_dyld_chained_import_t imp;
            memcpy(&imp, base + off, sizeof(imp));
            name_off = (imp.raw >> 9) & 0x007FFFFFu;
        } else if (hdr.imports_format == MB_DYLD_CHAINED_IMPORT_ADDEND) {
            size_t off = hdr.imports_offset + (size_t)i * sizeof(mb_dyld_chained_import_addend_t);
            if (off + sizeof(mb_dyld_chained_import_addend_t) > datasize) break;
            mb_dyld_chained_import_addend_t imp;
            memcpy(&imp, base + off, sizeof(imp));
            name_off = (imp.raw >> 9) & 0x007FFFFFu;
        } else if (hdr.imports_format == MB_DYLD_CHAINED_IMPORT_ADDEND64) {
            size_t off = hdr.imports_offset + (size_t)i * sizeof(mb_dyld_chained_import_addend64_t);
            if (off + sizeof(mb_dyld_chained_import_addend64_t) > datasize) break;
            mb_dyld_chained_import_addend64_t imp;
            memcpy(&imp, base + off, sizeof(imp));
            name_off = (uint32_t)((imp.raw >> 32) & 0xFFFFFFFFULL);
        } else {
            break;
        }

        if (name_off < sym_pool_size) {
            char symbuf[256];
            size_t max_rem = sym_pool_size - name_off;
            size_t len = 0;
            while (len < max_rem && len + 1 < sizeof(symbuf) && sym_pool[name_off + len] != '\0') {
                symbuf[len] = sym_pool[name_off + len];
                len++;
            }
            symbuf[len] = '\0';
            if (len > 0) {
                (void)append_symbol(report, symbuf);
            }
        }
    }
}

static void parse_symtab_undefined(const uint8_t *slice, size_t slice_size,
                                   const mb_symtab_command_t *st,
                                   mb_inspect_report_t *report) {
    if ((uint64_t)st->symoff + (uint64_t)st->nsyms * sizeof(mb_nlist_64_t) > slice_size) return;
    if ((uint64_t)st->stroff + st->strsize > slice_size) return;

    const char *strtab = (const char *)(slice + st->stroff);
    for (uint32_t i = 0; i < st->nsyms; ++i) {
        mb_nlist_64_t nl;
        memcpy(&nl, slice + st->symoff + (size_t)i * sizeof(mb_nlist_64_t), sizeof(nl));
        if ((nl.n_type & MB_N_STAB) != 0) continue;
        if ((nl.n_type & MB_N_TYPE) == MB_N_UNDF && (nl.n_type & MB_N_EXT) != 0) {
            if (nl.n_strx > 0 && nl.n_strx < st->strsize) {
                char symbuf[256];
                size_t max_rem = st->strsize - nl.n_strx;
                size_t len = 0;
                while (len < max_rem && len + 1 < sizeof(symbuf) && strtab[nl.n_strx + len] != '\0') {
                    symbuf[len] = strtab[nl.n_strx + len];
                    len++;
                }
                symbuf[len] = '\0';
                if (len > 0) {
                    (void)append_symbol(report, symbuf);
                }
            }
        }
    }
}

static void compute_compat_score(mb_inspect_report_t *report) {
    if (!report->has_arm64 || report->is_encrypted) {
        report->compat_score = 0;
        report->compat_tier = MB_TIER_D_UNSUPPORTED;
        return;
    }

    int score = 100;
    score -= (int)(report->unsupported_dylib_count * 25);
    score -= (int)(report->unsupported_symbol_count * 18);
    score -= (int)(report->partial_symbol_count * 5);
    /* Shimmed frameworks work but carry a small complexity penalty */
    if (report->shimmed_dylib_count > 0) {
        int shim_penalty = (int)(report->shimmed_dylib_count * 2);
        if (shim_penalty > 10) shim_penalty = 10;
        score -= shim_penalty;
    }

    if (score < 0) score = 0;
    if (score > 100) score = 100;
    report->compat_score = score;

    if (score >= 90 && report->unsupported_dylib_count == 0 && report->unsupported_symbol_count == 0) {
        report->compat_tier = MB_TIER_A_NATIVE_READY;
    } else if (score >= 65) {
        report->compat_tier = MB_TIER_B_PARTIAL_SHIM;
    } else if (score >= 35) {
        report->compat_tier = MB_TIER_C_EXPERIMENTAL;
    } else {
        report->compat_tier = MB_TIER_D_UNSUPPORTED;
    }
}

mb_status_t mb_inspect_buffer(const uint8_t *data, size_t size, mb_inspect_report_t *report) {
    if (!data || !report || size < sizeof(uint32_t)) {
        return MB_ERR_INVALID_ARG;
    }
    memset(report, 0, sizeof(*report));

    uint32_t magic = 0;
    memcpy(&magic, data, sizeof(magic));

    const uint8_t *slice = data;
    size_t slice_size = size;

    if (magic == MB_FAT_CIGAM || magic == MB_FAT_MAGIC) {
        if (size < sizeof(mb_fat_header_t)) return MB_ERR_MALFORMED;
        report->is_fat = true;
        mb_fat_header_t fh;
        memcpy(&fh, data, sizeof(fh));
        bool swap = (magic == MB_FAT_CIGAM);
        uint32_t nfat = swap ? mb_bswap32(fh.nfat_arch) : fh.nfat_arch;
        if (nfat == 0 || sizeof(mb_fat_header_t) + (size_t)nfat * sizeof(mb_fat_arch_t) > size) {
            return MB_ERR_MALFORMED;
        }
        bool found_arm64 = false;
        for (uint32_t i = 0; i < nfat; ++i) {
            mb_fat_arch_t arch;
            memcpy(&arch, data + sizeof(mb_fat_header_t) + (size_t)i * sizeof(mb_fat_arch_t), sizeof(arch));
            uint32_t cpu = swap ? mb_bswap32(arch.cputype) : arch.cputype;
            uint32_t sub = swap ? mb_bswap32(arch.cpusubtype) : arch.cpusubtype;
            uint32_t off = swap ? mb_bswap32(arch.offset) : arch.offset;
            uint32_t sz  = swap ? mb_bswap32(arch.size) : arch.size;
            if (cpu == MB_CPU_TYPE_X86_64) report->has_x86_64 = true;
            if (cpu == MB_CPU_TYPE_ARM64) {
                if ((uint64_t)off + sz > size) return MB_ERR_MALFORMED;
                if (!found_arm64 || (sub & MB_CPU_SUBTYPE_MASK) == MB_CPU_SUBTYPE_ARM64_ALL) {
                    found_arm64 = true;
                    report->has_arm64 = true;
                    report->is_arm64e = ((sub & MB_CPU_SUBTYPE_MASK) == MB_CPU_SUBTYPE_ARM64E);
                    report->arm64_slice_offset = off;
                    report->arm64_slice_size = sz;
                    slice = data + off;
                    slice_size = sz;
                }
            }
        }
        if (!found_arm64) {
            compute_compat_score(report);
            return MB_ERR_NO_ARM64_SLICE;
        }
    } else if (magic == MB_FAT_CIGAM_64 || magic == MB_FAT_MAGIC_64) {
        if (size < sizeof(mb_fat_header_t)) return MB_ERR_MALFORMED;
        report->is_fat = true;
        mb_fat_header_t fh;
        memcpy(&fh, data, sizeof(fh));
        bool swap = (magic == MB_FAT_CIGAM_64);
        uint32_t nfat = swap ? mb_bswap32(fh.nfat_arch) : fh.nfat_arch;
        if (nfat == 0 || sizeof(mb_fat_header_t) + (size_t)nfat * sizeof(mb_fat_arch_64_t) > size) {
            return MB_ERR_MALFORMED;
        }
        bool found_arm64 = false;
        for (uint32_t i = 0; i < nfat; ++i) {
            mb_fat_arch_64_t arch;
            memcpy(&arch, data + sizeof(mb_fat_header_t) + (size_t)i * sizeof(mb_fat_arch_64_t), sizeof(arch));
            uint32_t cpu = swap ? mb_bswap32(arch.cputype) : arch.cputype;
            uint32_t sub = swap ? mb_bswap32(arch.cpusubtype) : arch.cpusubtype;
            uint64_t off = swap ? mb_bswap64(arch.offset) : arch.offset;
            uint64_t sz  = swap ? mb_bswap64(arch.size) : arch.size;
            if (cpu == MB_CPU_TYPE_X86_64) report->has_x86_64 = true;
            if (cpu == MB_CPU_TYPE_ARM64) {
                if (off + sz > size) return MB_ERR_MALFORMED;
                if (!found_arm64 || (sub & MB_CPU_SUBTYPE_MASK) == MB_CPU_SUBTYPE_ARM64_ALL) {
                    found_arm64 = true;
                    report->has_arm64 = true;
                    report->is_arm64e = ((sub & MB_CPU_SUBTYPE_MASK) == MB_CPU_SUBTYPE_ARM64E);
                    report->arm64_slice_offset = off;
                    report->arm64_slice_size = sz;
                    slice = data + off;
                    slice_size = (size_t)sz;
                }
            }
        }
        if (!found_arm64) {
            compute_compat_score(report);
            return MB_ERR_NO_ARM64_SLICE;
        }
    } else if (magic == MB_MH_MAGIC_64) {
        report->arm64_slice_offset = 0;
        report->arm64_slice_size = size;
    } else {
        return MB_ERR_NOT_MACHO;
    }

    if (slice_size < sizeof(mb_mach_header_64_t)) return MB_ERR_MALFORMED;
    mb_mach_header_64_t hdr;
    memcpy(&hdr, slice, sizeof(hdr));
    if (hdr.magic != MB_MH_MAGIC_64) return MB_ERR_NOT_MACHO;

    if (hdr.cputype == MB_CPU_TYPE_ARM64) {
        report->has_arm64 = true;
        report->is_arm64e = ((hdr.cpusubtype & MB_CPU_SUBTYPE_MASK) == MB_CPU_SUBTYPE_ARM64E);
    } else if (hdr.cputype == MB_CPU_TYPE_X86_64) {
        report->has_x86_64 = true;
        compute_compat_score(report);
        return MB_ERR_NO_ARM64_SLICE;
    } else {
        compute_compat_score(report);
        return MB_ERR_NO_ARM64_SLICE;
    }

    report->filetype = hdr.filetype;
    report->flags = hdr.flags;

    size_t cmds_end = sizeof(mb_mach_header_64_t) + (size_t)hdr.sizeofcmds;
    if (cmds_end > slice_size) return MB_ERR_MALFORMED;

    uint32_t first_sect_off = UINT32_MAX;
    size_t cursor = sizeof(mb_mach_header_64_t);

    for (uint32_t i = 0; i < hdr.ncmds; ++i) {
        if (cursor + sizeof(mb_load_command_t) > cmds_end) return MB_ERR_MALFORMED;
        mb_load_command_t lc;
        memcpy(&lc, slice + cursor, sizeof(lc));
        if (lc.cmdsize < sizeof(mb_load_command_t) || cursor + lc.cmdsize > cmds_end) {
            return MB_ERR_MALFORMED;
        }

        const uint8_t *cmd_ptr = slice + cursor;

        switch (lc.cmd) {
            case MB_LC_SEGMENT_64: {
                if (lc.cmdsize < sizeof(mb_segment_command_64_t)) return MB_ERR_MALFORMED;
                mb_segment_command_64_t seg;
                memcpy(&seg, cmd_ptr, sizeof(seg));
                if (strncmp(seg.segname, "__PAGEZERO", 16) == 0) {
                    report->has_pagezero = true;
                    report->pagezero_vmaddr = seg.vmaddr;
                    report->pagezero_vmsize = seg.vmsize;
                }
                size_t expected = sizeof(mb_segment_command_64_t) + (size_t)seg.nsects * sizeof(mb_section_64_t);
                if (expected > lc.cmdsize) return MB_ERR_MALFORMED;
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
                if (lc.cmdsize >= sizeof(mb_build_version_command_t)) {
                    mb_build_version_command_t bv;
                    memcpy(&bv, cmd_ptr, sizeof(bv));
                    report->platform = bv.platform;
                    report->minos = bv.minos;
                    report->sdk = bv.sdk;
                }
                break;
            }
            case MB_LC_VERSION_MIN_MACOSX: {
                if (lc.cmdsize >= sizeof(mb_version_min_command_t)) {
                    mb_version_min_command_t vm;
                    memcpy(&vm, cmd_ptr, sizeof(vm));
                    if (report->platform == MB_PLATFORM_UNKNOWN) {
                        report->platform = MB_PLATFORM_MACOS;
                        report->minos = vm.version;
                        report->sdk = vm.sdk;
                    }
                }
                break;
            }
            case MB_LC_VERSION_MIN_IPHONEOS: {
                if (lc.cmdsize >= sizeof(mb_version_min_command_t)) {
                    mb_version_min_command_t vm;
                    memcpy(&vm, cmd_ptr, sizeof(vm));
                    if (report->platform == MB_PLATFORM_UNKNOWN) {
                        report->platform = MB_PLATFORM_IOS;
                        report->minos = vm.version;
                        report->sdk = vm.sdk;
                    }
                }
                break;
            }
            case MB_LC_MAIN: {
                if (lc.cmdsize >= sizeof(mb_entry_point_command_t)) {
                    mb_entry_point_command_t ep;
                    memcpy(&ep, cmd_ptr, sizeof(ep));
                    report->has_lc_main = true;
                    report->entryoff = ep.entryoff;
                }
                break;
            }
            case MB_LC_ID_DYLIB: {
                if (lc.cmdsize >= sizeof(mb_dylib_command_t)) {
                    mb_dylib_command_t dc;
                    memcpy(&dc, cmd_ptr, sizeof(dc));
                    report->has_id_dylib = true;
                    extract_lc_string(cmd_ptr, lc.cmdsize, dc.dylib.name.offset,
                                      report->id_dylib, sizeof(report->id_dylib));
                }
                break;
            }
            case MB_LC_LOAD_DYLIB:
            case MB_LC_LOAD_WEAK_DYLIB:
            case MB_LC_REEXPORT_DYLIB:
            case MB_LC_LOAD_UPWARD_DYLIB: {
                if (lc.cmdsize >= sizeof(mb_dylib_command_t)) {
                    mb_dylib_command_t dc;
                    memcpy(&dc, cmd_ptr, sizeof(dc));
                    char pathbuf[512];
                    if (extract_lc_string(cmd_ptr, lc.cmdsize, dc.dylib.name.offset,
                                          pathbuf, sizeof(pathbuf))) {
                        mb_status_t st = append_dylib(report, lc.cmd, pathbuf);
                        if (st != MB_OK) {
                            mb_inspect_report_free(report);
                            return st;
                        }
                    }
                }
                break;
            }
            case MB_LC_CODE_SIGNATURE: {
                if (lc.cmdsize >= sizeof(mb_linkedit_data_command_t)) {
                    mb_linkedit_data_command_t ld;
                    memcpy(&ld, cmd_ptr, sizeof(ld));
                    report->has_code_signature = true;
                    report->codesig_off = ld.dataoff;
                    report->codesig_size = ld.datasize;
                }
                break;
            }
            case MB_LC_ENCRYPTION_INFO_64: {
                if (lc.cmdsize >= sizeof(mb_encryption_info_command_64_t)) {
                    mb_encryption_info_command_64_t enc;
                    memcpy(&enc, cmd_ptr, sizeof(enc));
                    if (enc.cryptid != 0) report->is_encrypted = true;
                }
                break;
            }
            case MB_LC_SYMTAB: {
                if (lc.cmdsize >= sizeof(mb_symtab_command_t)) {
                    mb_symtab_command_t st;
                    memcpy(&st, cmd_ptr, sizeof(st));
                    parse_symtab_undefined(slice, slice_size, &st, report);
                }
                break;
            }
            case MB_LC_DYLD_CHAINED_FIXUPS: {
                if (lc.cmdsize >= sizeof(mb_linkedit_data_command_t)) {
                    mb_linkedit_data_command_t ld;
                    memcpy(&ld, cmd_ptr, sizeof(ld));
                    parse_chained_fixups_symbols(slice, slice_size, ld.dataoff, ld.datasize, report);
                }
                break;
            }
            default:
                break;
        }

        cursor += lc.cmdsize;
    }

    if (first_sect_off != UINT32_MAX && first_sect_off >= cmds_end) {
        report->header_slack_bytes = (uint32_t)(first_sect_off - cmds_end);
    }

    compute_compat_score(report);
    return MB_OK;
}

mb_status_t mb_inspect_file(const char *path, mb_inspect_report_t *report) {
    if (!path || !report) return MB_ERR_INVALID_ARG;
    uint8_t *buf = NULL;
    size_t sz = 0;
    if (!read_file_all(path, &buf, &sz)) return MB_ERR_IO;
    mb_status_t st = mb_inspect_buffer(buf, sz, report);
    free(buf);
    return st;
}

void mb_inspect_report_free(mb_inspect_report_t *report) {
    if (!report) return;
    free(report->dylibs);
    free(report->symbols);
    report->dylibs = NULL;
    report->symbols = NULL;
    report->dylib_count = 0;
    report->symbol_count = 0;
}

const char *mb_status_string(mb_status_t st) {
    switch (st) {
        case MB_OK:                 return "OK";
        case MB_ERR_INVALID_ARG:    return "Invalid argument";
        case MB_ERR_IO:             return "I/O error";
        case MB_ERR_NOT_MACHO:      return "Not a 64-bit Mach-O or Universal binary";
        case MB_ERR_NO_ARM64_SLICE: return "No ARM64 slice found (x86_64-only binaries are not natively executable on iOS)";
        case MB_ERR_ENCRYPTED:      return "Binary is FairPlay-encrypted (cryptid != 0)";
        case MB_ERR_MALFORMED:      return "Malformed Mach-O headers or load commands";
        case MB_ERR_NO_HEADER_SPACE:return "Insufficient Mach-O header padding before first __TEXT section";
        case MB_ERR_OOM:            return "Out of memory";
        case MB_ERR_VERIFY_FAILED:  return "dyld4 preflight verification failed";
        default:                    return "Unknown error";
    }
}

const char *mb_platform_name(uint32_t platform) {
    switch (platform) {
        case MB_PLATFORM_MACOS:             return "macOS";
        case MB_PLATFORM_IOS:               return "iOS";
        case MB_PLATFORM_TVOS:              return "tvOS";
        case MB_PLATFORM_WATCHOS:           return "watchOS";
        case MB_PLATFORM_BRIDGEOS:          return "bridgeOS";
        case MB_PLATFORM_MACCATALYST:       return "Mac Catalyst";
        case MB_PLATFORM_IOSSIMULATOR:      return "iOS Simulator";
        case MB_PLATFORM_DRIVERKIT:         return "DriverKit";
        case MB_PLATFORM_VISIONOS:          return "visionOS";
        default:                            return "Unknown";
    }
}

const char *mb_filetype_name(uint32_t filetype) {
    switch (filetype) {
        case MB_MH_OBJECT:  return "MH_OBJECT";
        case MB_MH_EXECUTE: return "MH_EXECUTE";
        case MB_MH_DYLIB:   return "MH_DYLIB";
        case MB_MH_BUNDLE:  return "MH_BUNDLE";
        default:            return "OTHER";
    }
}

const char *mb_tier_name(mb_compat_tier_t tier) {
    switch (tier) {
        case MB_TIER_A_NATIVE_READY: return "Tier A (Native Ready)";
        case MB_TIER_B_PARTIAL_SHIM: return "Tier B (Partial Shim)";
        case MB_TIER_C_EXPERIMENTAL: return "Tier C (Experimental)";
        case MB_TIER_D_UNSUPPORTED:  return "Tier D (Unsupported)";
        default:                     return "Unknown";
    }
}
