#ifndef TEST_MACHO_BUILDER_H
#define TEST_MACHO_BUILDER_H

/*
 * Spec-accurate 64-bit Mach-O and Universal (FAT) binary builder for automated tests.
 * Generates valid headers, segments (__PAGEZERO, __TEXT, __DATA, __LINKEDIT),
 * LC_BUILD_VERSION / LC_VERSION_MIN_MACOSX, LC_MAIN, LC_LOAD_DYLIB, LC_ID_DYLIB,
 * LC_DYLD_CHAINED_FIXUPS, LC_SYMTAB, LC_ENCRYPTION_INFO_64, and LC_CODE_SIGNATURE.
 */

#include "mb_macho_defs.h"
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

typedef struct {
    uint32_t cputype;
    uint32_t cpusubtype;
    uint32_t filetype;
    uint32_t platform;
    uint32_t minos;
    uint32_t sdk;
    bool     use_legacy_version_min;
    bool     include_pagezero;
    bool     include_lc_main;
    uint64_t entryoff;
    bool     include_code_signature;
    bool     encrypted;
    uint32_t text_section_offset;   /* Controls header padding slack before __TEXT,__text */
    const char *id_dylib;           /* Optional LC_ID_DYLIB */
    const char *dylibs[16];
    size_t      dylib_count;
    const char *chained_imports[16];
    size_t      chained_import_count;
    const char *undef_symbols[16];
    size_t      undef_symbol_count;
} test_macho_spec_t;

static inline void test_spec_init_macos_app(test_macho_spec_t *s) {
    memset(s, 0, sizeof(*s));
    s->cputype = MB_CPU_TYPE_ARM64;
    s->cpusubtype = MB_CPU_SUBTYPE_ARM64_ALL;
    s->filetype = MB_MH_EXECUTE;
    s->platform = MB_PLATFORM_MACOS;
    s->minos = MB_MAKE_VERSION(14, 0, 0);
    s->sdk = MB_MAKE_VERSION(15, 0, 0);
    s->include_pagezero = true;
    s->include_lc_main = true;
    s->entryoff = 0x3F00;
    s->include_code_signature = true;
    s->text_section_offset = 0x2000; /* 8KB header area (realistic Apple ld64 layout) */
}

static inline void tb_append(uint8_t **buf, size_t *len, size_t *cap, const void *src, size_t n) {
    if (*len + n > *cap) {
        size_t next = *cap ? *cap * 2u : 4096u;
        while (next < *len + n) next *= 2u;
        *buf = (uint8_t *)realloc(*buf, next);
        *cap = next;
    }
    memcpy(*buf + *len, src, n);
    *len += n;
}

static inline void tb_append_dylib(uint8_t **cmds, size_t *clen, size_t *ccap, uint32_t cmd, const char *path) {
    size_t slen = strlen(path) + 1u;
    uint32_t csz = mb_align8((uint32_t)(sizeof(mb_dylib_command_t) + slen));
    uint8_t *tmp = (uint8_t *)calloc(1, csz);
    mb_dylib_command_t dc;
    memset(&dc, 0, sizeof(dc));
    dc.cmd = cmd;
    dc.cmdsize = csz;
    dc.dylib.name.offset = sizeof(mb_dylib_command_t);
    dc.dylib.timestamp = 2;
    dc.dylib.current_version = MB_MAKE_VERSION(1, 0, 0);
    dc.dylib.compatibility_version = MB_MAKE_VERSION(1, 0, 0);
    memcpy(tmp, &dc, sizeof(dc));
    memcpy(tmp + sizeof(dc), path, slen);
    tb_append(cmds, clen, ccap, tmp, csz);
    free(tmp);
}

static inline uint8_t *test_build_macho(const test_macho_spec_t *s, size_t *out_size) {
    uint8_t *cmds = NULL;
    size_t clen = 0, ccap = 0;
    uint32_t ncmds = 0;

    /* Layout:
     * [0x0000 .. text_off): mach_header_64 + load commands + padding
     * [text_off .. 0x4000): __TEXT,__text dummy arm64 code (ret = 0xD65F03C0)
     * [0x4000 .. 0x8000): __LINKEDIT (chained fixups + symtab + strtab + optional codesig)
     */
    uint32_t text_off = s->text_section_offset ? s->text_section_offset : 0x2000u;
    uint32_t text_seg_size = (text_off < 0x4000u) ? 0x4000u : (uint32_t)mb_align_page(text_off + 0x100u);

    /* Build __LINKEDIT payload first so offsets are exact */
    uint8_t *linkedit = NULL;
    size_t le_len = 0, le_cap = 0;

    uint32_t fixups_off = 0, fixups_size = 0;
    if (s->chained_import_count > 0) {
        fixups_off = text_seg_size + (uint32_t)le_len;
        /* symbols pool starts right after header + imports array */
        uint32_t imports_off = sizeof(mb_dyld_chained_fixups_header_t);
        uint32_t symbols_off = imports_off + (uint32_t)(s->chained_import_count * sizeof(mb_dyld_chained_import_t));

        uint8_t *sym_pool = NULL;
        size_t sp_len = 0, sp_cap = 0;
        uint8_t zero = 0;
        tb_append(&sym_pool, &sp_len, &sp_cap, &zero, 1);

        mb_dyld_chained_import_t imports[16];
        for (size_t i = 0; i < s->chained_import_count; ++i) {
            uint32_t name_off = (uint32_t)sp_len;
            tb_append(&sym_pool, &sp_len, &sp_cap, s->chained_imports[i], strlen(s->chained_imports[i]) + 1u);
            imports[i].raw = ((name_off & 0x007FFFFFu) << 9) | 1u; /* ordinal 1 */
        }

        mb_dyld_chained_fixups_header_t fh;
        memset(&fh, 0, sizeof(fh));
        fh.fixups_version = 0;
        fh.starts_offset = 0;
        fh.imports_offset = imports_off;
        fh.symbols_offset = symbols_off;
        fh.imports_count = (uint32_t)s->chained_import_count;
        fh.imports_format = MB_DYLD_CHAINED_IMPORT;
        fh.symbols_format = 0;

        tb_append(&linkedit, &le_len, &le_cap, &fh, sizeof(fh));
        tb_append(&linkedit, &le_len, &le_cap, imports, s->chained_import_count * sizeof(mb_dyld_chained_import_t));
        tb_append(&linkedit, &le_len, &le_cap, sym_pool, sp_len);
        while (le_len % 8u != 0) tb_append(&linkedit, &le_len, &le_cap, &zero, 1);
        fixups_size = (text_seg_size + (uint32_t)le_len) - fixups_off;
        free(sym_pool);
    }

    uint32_t symoff = 0, stroff = 0, strsize = 0;
    if (s->undef_symbol_count > 0) {
        symoff = text_seg_size + (uint32_t)le_len;
        uint8_t *strtab = NULL;
        size_t st_len = 0, st_cap = 0;
        uint8_t zero = 0;
        tb_append(&strtab, &st_len, &st_cap, &zero, 1);

        mb_nlist_64_t nls[16];
        for (size_t i = 0; i < s->undef_symbol_count; ++i) {
            memset(&nls[i], 0, sizeof(nls[i]));
            nls[i].n_strx = (uint32_t)st_len;
            nls[i].n_type = MB_N_UNDF | MB_N_EXT;
            tb_append(&strtab, &st_len, &st_cap, s->undef_symbols[i], strlen(s->undef_symbols[i]) + 1u);
        }
        tb_append(&linkedit, &le_len, &le_cap, nls, s->undef_symbol_count * sizeof(mb_nlist_64_t));
        stroff = text_seg_size + (uint32_t)le_len;
        tb_append(&linkedit, &le_len, &le_cap, strtab, st_len);
        while (le_len % 8u != 0) tb_append(&linkedit, &le_len, &le_cap, &zero, 1);
        strsize = (text_seg_size + (uint32_t)le_len) - stroff;
        free(strtab);
    }

    uint32_t sig_off = 0, sig_size = 0;
    if (s->include_code_signature) {
        uint8_t zero = 0;
        while (le_len % 16u != 0) tb_append(&linkedit, &le_len, &le_cap, &zero, 1);
        sig_off = text_seg_size + (uint32_t)le_len;
        uint8_t dummy_sig[256];
        memset(dummy_sig, 0xCA, sizeof(dummy_sig));
        tb_append(&linkedit, &le_len, &le_cap, dummy_sig, sizeof(dummy_sig));
        sig_size = sizeof(dummy_sig);
    } else if (le_len == 0) {
        uint8_t pad[64] = {0};
        tb_append(&linkedit, &le_len, &le_cap, pad, sizeof(pad));
    }

    /* 1. __PAGEZERO */
    if (s->include_pagezero) {
        mb_segment_command_64_t pz;
        memset(&pz, 0, sizeof(pz));
        pz.cmd = MB_LC_SEGMENT_64;
        pz.cmdsize = sizeof(pz);
        memcpy(pz.segname, "__PAGEZERO", 10);
        pz.vmaddr = 0;
        pz.vmsize = MB_EXEC_TEXT_VMADDR;
        tb_append(&cmds, &clen, &ccap, &pz, sizeof(pz));
        ncmds++;
    }

    /* 2. __TEXT with one __text section */
    {
        struct {
            mb_segment_command_64_t seg;
            mb_section_64_t         sect;
        } text_blk;
        memset(&text_blk, 0, sizeof(text_blk));
        text_blk.seg.cmd = MB_LC_SEGMENT_64;
        text_blk.seg.cmdsize = sizeof(text_blk);
        memcpy(text_blk.seg.segname, "__TEXT", 6);
        text_blk.seg.vmaddr = s->include_pagezero ? MB_EXEC_TEXT_VMADDR : 0;
        text_blk.seg.vmsize = text_seg_size;
        text_blk.seg.fileoff = 0;
        text_blk.seg.filesize = text_seg_size;
        text_blk.seg.maxprot = 5;
        text_blk.seg.initprot = 5;
        text_blk.seg.nsects = 1;

        memcpy(text_blk.sect.sectname, "__text", 6);
        memcpy(text_blk.sect.segname, "__TEXT", 6);
        text_blk.sect.addr = text_blk.seg.vmaddr + text_off;
        text_blk.sect.size = text_seg_size - text_off;
        text_blk.sect.offset = text_off;
        text_blk.sect.align = 2;

        tb_append(&cmds, &clen, &ccap, &text_blk, sizeof(text_blk));
        ncmds++;
    }

    /* 3. __LINKEDIT */
    {
        mb_segment_command_64_t le;
        memset(&le, 0, sizeof(le));
        le.cmd = MB_LC_SEGMENT_64;
        le.cmdsize = sizeof(le);
        memcpy(le.segname, "__LINKEDIT", 10);
        le.vmaddr = (s->include_pagezero ? MB_EXEC_TEXT_VMADDR : 0) + text_seg_size;
        le.vmsize = mb_align_page(le_len);
        le.fileoff = text_seg_size;
        le.filesize = le_len;
        le.maxprot = 1;
        le.initprot = 1;
        tb_append(&cmds, &clen, &ccap, &le, sizeof(le));
        ncmds++;
    }

    /* 4. Optional LC_ID_DYLIB */
    if (s->id_dylib) {
        tb_append_dylib(&cmds, &clen, &ccap, MB_LC_ID_DYLIB, s->id_dylib);
        ncmds++;
    }

    /* 5. Platform command */
    if (s->use_legacy_version_min) {
        mb_version_min_command_t vm;
        memset(&vm, 0, sizeof(vm));
        vm.cmd = MB_LC_VERSION_MIN_MACOSX;
        vm.cmdsize = sizeof(vm);
        vm.version = s->minos;
        vm.sdk = s->sdk;
        tb_append(&cmds, &clen, &ccap, &vm, sizeof(vm));
        ncmds++;
    } else if (s->platform != MB_PLATFORM_UNKNOWN) {
        mb_build_version_command_t bv;
        memset(&bv, 0, sizeof(bv));
        bv.cmd = MB_LC_BUILD_VERSION;
        bv.cmdsize = sizeof(bv);
        bv.platform = s->platform;
        bv.minos = s->minos;
        bv.sdk = s->sdk;
        bv.ntools = 0;
        tb_append(&cmds, &clen, &ccap, &bv, sizeof(bv));
        ncmds++;
    }

    /* 6. LC_MAIN */
    if (s->include_lc_main) {
        mb_entry_point_command_t ep;
        memset(&ep, 0, sizeof(ep));
        ep.cmd = MB_LC_MAIN;
        ep.cmdsize = sizeof(ep);
        ep.entryoff = s->entryoff ? s->entryoff : text_off;
        ep.stacksize = 0;
        tb_append(&cmds, &clen, &ccap, &ep, sizeof(ep));
        ncmds++;
    }

    /* 7. Linked dylibs */
    for (size_t i = 0; i < s->dylib_count; ++i) {
        tb_append_dylib(&cmds, &clen, &ccap, MB_LC_LOAD_DYLIB, s->dylibs[i]);
        ncmds++;
    }

    /* 8. Chained fixups */
    if (fixups_size > 0) {
        mb_linkedit_data_command_t cf;
        cf.cmd = MB_LC_DYLD_CHAINED_FIXUPS;
        cf.cmdsize = sizeof(cf);
        cf.dataoff = fixups_off;
        cf.datasize = fixups_size;
        tb_append(&cmds, &clen, &ccap, &cf, sizeof(cf));
        ncmds++;
    }

    /* 9. Symtab */
    if (s->undef_symbol_count > 0) {
        mb_symtab_command_t st;
        st.cmd = MB_LC_SYMTAB;
        st.cmdsize = sizeof(st);
        st.symoff = symoff;
        st.nsyms = (uint32_t)s->undef_symbol_count;
        st.stroff = stroff;
        st.strsize = strsize;
        tb_append(&cmds, &clen, &ccap, &st, sizeof(st));
        ncmds++;
    }

    /* 10. Optional encryption */
    if (s->encrypted) {
        mb_encryption_info_command_64_t enc;
        memset(&enc, 0, sizeof(enc));
        enc.cmd = MB_LC_ENCRYPTION_INFO_64;
        enc.cmdsize = sizeof(enc);
        enc.cryptoff = text_off;
        enc.cryptsize = 0x100;
        enc.cryptid = 1;
        tb_append(&cmds, &clen, &ccap, &enc, sizeof(enc));
        ncmds++;
    }

    /* 11. Optional LC_CODE_SIGNATURE */
    if (s->include_code_signature) {
        mb_linkedit_data_command_t cs;
        cs.cmd = MB_LC_CODE_SIGNATURE;
        cs.cmdsize = sizeof(cs);
        cs.dataoff = sig_off;
        cs.datasize = sig_size;
        tb_append(&cmds, &clen, &ccap, &cs, sizeof(cs));
        ncmds++;
    }

    size_t total = text_seg_size + le_len;
    uint8_t *img = (uint8_t *)calloc(1, total);

    mb_mach_header_64_t hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = MB_MH_MAGIC_64;
    hdr.cputype = s->cputype;
    hdr.cpusubtype = s->cpusubtype;
    hdr.filetype = s->filetype;
    hdr.ncmds = ncmds;
    hdr.sizeofcmds = (uint32_t)clen;
    hdr.flags = MB_MH_NOUNDEFS | MB_MH_DYLDLINK | MB_MH_TWOLEVEL | MB_MH_PIE;

    memcpy(img, &hdr, sizeof(hdr));
    memcpy(img + sizeof(hdr), cmds, clen);

    /* Write ARM64 `ret` instruction (0xD65F03C0) at __text start */
    uint32_t arm64_ret = 0xD65F03C0u;
    if (text_off + 4u <= text_seg_size) {
        memcpy(img + text_off, &arm64_ret, 4);
    }
    memcpy(img + text_seg_size, linkedit, le_len);

    free(cmds);
    free(linkedit);
    *out_size = total;
    return img;
}

static inline uint8_t *test_wrap_fat(const uint8_t *s1, size_t sz1, uint32_t cpu1,
                                     const uint8_t *s2, size_t sz2, uint32_t cpu2,
                                     size_t *out_size) {
    uint32_t off1 = 0x4000u;
    uint32_t off2 = off1 + (uint32_t)mb_align_page(sz1);
    size_t total = off2 + sz2;
    uint8_t *fat = (uint8_t *)calloc(1, total);

    mb_fat_header_t fh;
    fh.magic = MB_FAT_CIGAM; /* Stored big-endian: 0xCAFEBABE on wire -> 0xBEBAFECA LE */
    fh.nfat_arch = mb_bswap32(2u);
    memcpy(fat, &fh, sizeof(fh));

    mb_fat_arch_t a1, a2;
    a1.cputype = mb_bswap32(cpu1);
    a1.cpusubtype = mb_bswap32(0);
    a1.offset = mb_bswap32(off1);
    a1.size = mb_bswap32((uint32_t)sz1);
    a1.align = mb_bswap32(14u);

    a2.cputype = mb_bswap32(cpu2);
    a2.cpusubtype = mb_bswap32(0);
    a2.offset = mb_bswap32(off2);
    a2.size = mb_bswap32((uint32_t)sz2);
    a2.align = mb_bswap32(14u);

    memcpy(fat + sizeof(fh), &a1, sizeof(a1));
    memcpy(fat + sizeof(fh) + sizeof(a1), &a2, sizeof(a2));
    memcpy(fat + off1, s1, sz1);
    memcpy(fat + off2, s2, sz2);

    *out_size = total;
    return fat;
}

#endif /* TEST_MACHO_BUILDER_H */
