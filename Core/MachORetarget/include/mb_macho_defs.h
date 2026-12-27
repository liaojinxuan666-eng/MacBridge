#ifndef MB_MACHO_DEFS_H
#define MB_MACHO_DEFS_H

/*
 * Portable Apple Mach-O 64-bit, Universal (FAT), Load Command, Symtab,
 * and Dyld Chained Fixups definitions.
 *
 * Intentionally self-contained (zero <mach-o/loader.h> dependency) so
 * libmachoretarget builds identically on Linux, macOS, and iOS.
 */

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Magic numbers */
#define MB_MH_MAGIC         0xFEEDFACEu
#define MB_MH_CIGAM         0xCEFAEDFEu
#define MB_MH_MAGIC_64      0xFEEDFACFu
#define MB_MH_CIGAM_64      0xCFFAEDFEu

#define MB_FAT_MAGIC        0xCAFEBABEu
#define MB_FAT_CIGAM        0xBEBAFECAu
#define MB_FAT_MAGIC_64     0xCAFEBABFu
#define MB_FAT_CIGAM_64     0xBFBAFECAu

/* CPU types & subtypes */
#define MB_CPU_ARCH_ABI64           0x01000000u
#define MB_CPU_TYPE_X86             7u
#define MB_CPU_TYPE_X86_64          (MB_CPU_TYPE_X86 | MB_CPU_ARCH_ABI64)
#define MB_CPU_TYPE_ARM             12u
#define MB_CPU_TYPE_ARM64           (MB_CPU_TYPE_ARM | MB_CPU_ARCH_ABI64)

#define MB_CPU_SUBTYPE_MASK         0x00FFFFFFu
#define MB_CPU_SUBTYPE_ARM64_ALL    0u
#define MB_CPU_SUBTYPE_ARM64_V8     1u
#define MB_CPU_SUBTYPE_ARM64E       2u

/* Mach-O filetypes */
#define MB_MH_OBJECT        0x1u
#define MB_MH_EXECUTE       0x2u
#define MB_MH_FVMLIB        0x3u
#define MB_MH_CORE          0x4u
#define MB_MH_PRELOAD       0x5u
#define MB_MH_DYLIB         0x6u
#define MB_MH_DYLINKER      0x7u
#define MB_MH_BUNDLE        0x8u
#define MB_MH_DYLIB_STUB    0x9u
#define MB_MH_DSYM          0xAu
#define MB_MH_KEXT_BUNDLE   0xBu

/* Mach-O header flags */
#define MB_MH_NOUNDEFS              0x00000001u
#define MB_MH_DYLDLINK              0x00000004u
#define MB_MH_TWOLEVEL              0x00000080u
#define MB_MH_NO_REEXPORTED_DYLIBS  0x00100000u
#define MB_MH_PIE                   0x00200000u
#define MB_MH_HAS_TLV_DESCRIPTORS   0x00800000u

/* Load command IDs */
#define MB_LC_REQ_DYLD              0x80000000u
#define MB_LC_SEGMENT               0x00000001u
#define MB_LC_SYMTAB                0x00000002u
#define MB_LC_UNIXTHREAD            0x00000005u
#define MB_LC_DYSYMTAB              0x0000000Bu
#define MB_LC_LOAD_DYLIB            0x0000000Cu
#define MB_LC_ID_DYLIB              0x0000000Du
#define MB_LC_LOAD_DYLINKER         0x0000000Eu
#define MB_LC_LOAD_WEAK_DYLIB       (0x18u | MB_LC_REQ_DYLD)
#define MB_LC_SEGMENT_64            0x00000019u
#define MB_LC_UUID                  0x0000001Bu
#define MB_LC_RPATH                 (0x1Cu | MB_LC_REQ_DYLD)
#define MB_LC_CODE_SIGNATURE        0x0000001Du
#define MB_LC_SEGMENT_SPLIT_INFO    0x0000001Eu
#define MB_LC_REEXPORT_DYLIB        (0x1Fu | MB_LC_REQ_DYLD)
#define MB_LC_ENCRYPTION_INFO       0x00000021u
#define MB_LC_DYLD_INFO             0x00000022u
#define MB_LC_DYLD_INFO_ONLY        (0x22u | MB_LC_REQ_DYLD)
#define MB_LC_LOAD_UPWARD_DYLIB     (0x23u | MB_LC_REQ_DYLD)
#define MB_LC_VERSION_MIN_MACOSX    0x00000024u
#define MB_LC_VERSION_MIN_IPHONEOS  0x00000025u
#define MB_LC_FUNCTION_STARTS       0x00000026u
#define MB_LC_MAIN                  (0x28u | MB_LC_REQ_DYLD)
#define MB_LC_DATA_IN_CODE          0x00000029u
#define MB_LC_SOURCE_VERSION        0x0000002Au
#define MB_LC_ENCRYPTION_INFO_64    0x0000002Cu
#define MB_LC_BUILD_VERSION         0x00000032u
#define MB_LC_DYLD_EXPORTS_TRIE     (0x33u | MB_LC_REQ_DYLD)
#define MB_LC_DYLD_CHAINED_FIXUPS   (0x34u | MB_LC_REQ_DYLD)

/* Platform values in LC_BUILD_VERSION */
#define MB_PLATFORM_UNKNOWN             0u
#define MB_PLATFORM_MACOS               1u
#define MB_PLATFORM_IOS                 2u
#define MB_PLATFORM_TVOS                3u
#define MB_PLATFORM_WATCHOS             4u
#define MB_PLATFORM_BRIDGEOS            5u
#define MB_PLATFORM_MACCATALYST         6u
#define MB_PLATFORM_IOSSIMULATOR        7u
#define MB_PLATFORM_TVOSSIMULATOR       8u
#define MB_PLATFORM_WATCHOSSIMULATOR    9u
#define MB_PLATFORM_DRIVERKIT           10u
#define MB_PLATFORM_VISIONOS            11u
#define MB_PLATFORM_VISIONOSSIMULATOR   12u

/* Apple Silicon 16KB page constants for __PAGEZERO shrinking */
#define MB_ARM64_PAGE_SIZE          0x4000ULL
#define MB_EXEC_TEXT_VMADDR         0x100000000ULL
#define MB_PATCHED_PAGEZERO_VMADDR  (MB_EXEC_TEXT_VMADDR - MB_ARM64_PAGE_SIZE)
#define MB_PATCHED_PAGEZERO_VMSIZE  MB_ARM64_PAGE_SIZE

/* Packed Apple version helper: XXXX.YY.ZZ */
#define MB_MAKE_VERSION(maj, min, pat) \
    ((((uint32_t)(maj) & 0xFFFFu) << 16) | (((uint32_t)(min) & 0xFFu) << 8) | ((uint32_t)(pat) & 0xFFu))
#define MB_VER_MAJOR(v) (((v) >> 16) & 0xFFFFu)
#define MB_VER_MINOR(v) (((v) >> 8) & 0xFFu)
#define MB_VER_PATCH(v) ((v) & 0xFFu)

/* Symtab n_type masks */
#define MB_N_STAB  0xE0u
#define MB_N_PEXT  0x10u
#define MB_N_TYPE  0x0Eu
#define MB_N_EXT   0x01u
#define MB_N_UNDF  0x00u

/* Dyld chained fixups import formats */
#define MB_DYLD_CHAINED_IMPORT          1u
#define MB_DYLD_CHAINED_IMPORT_ADDEND   2u
#define MB_DYLD_CHAINED_IMPORT_ADDEND64 3u

/* ---------- Binary on-disk structures ---------- */

typedef struct {
    uint32_t magic;
    uint32_t nfat_arch;
} mb_fat_header_t;

typedef struct {
    uint32_t cputype;
    uint32_t cpusubtype;
    uint32_t offset;
    uint32_t size;
    uint32_t align;
} mb_fat_arch_t;

typedef struct {
    uint32_t cputype;
    uint32_t cpusubtype;
    uint64_t offset;
    uint64_t size;
    uint32_t align;
    uint32_t reserved;
} mb_fat_arch_64_t;

typedef struct {
    uint32_t magic;
    uint32_t cputype;
    uint32_t cpusubtype;
    uint32_t filetype;
    uint32_t ncmds;
    uint32_t sizeofcmds;
    uint32_t flags;
    uint32_t reserved;
} mb_mach_header_64_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
} mb_load_command_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    char     segname[16];
    uint64_t vmaddr;
    uint64_t vmsize;
    uint64_t fileoff;
    uint64_t filesize;
    int32_t  maxprot;
    int32_t  initprot;
    uint32_t nsects;
    uint32_t flags;
} mb_segment_command_64_t;

typedef struct {
    char     sectname[16];
    char     segname[16];
    uint64_t addr;
    uint64_t size;
    uint32_t offset;
    uint32_t align;
    uint32_t reloff;
    uint32_t nreloc;
    uint32_t flags;
    uint32_t reserved1;
    uint32_t reserved2;
    uint32_t reserved3;
} mb_section_64_t;

typedef struct {
    uint32_t offset;
} mb_lc_str_t;

typedef struct {
    mb_lc_str_t name;
    uint32_t    timestamp;
    uint32_t    current_version;
    uint32_t    compatibility_version;
} mb_dylib_t;

typedef struct {
    uint32_t   cmd;
    uint32_t   cmdsize;
    mb_dylib_t dylib;
} mb_dylib_command_t;

typedef struct {
    uint32_t    cmd;
    uint32_t    cmdsize;
    mb_lc_str_t path;
} mb_rpath_command_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t platform;
    uint32_t minos;
    uint32_t sdk;
    uint32_t ntools;
} mb_build_version_command_t;

typedef struct {
    uint32_t tool;
    uint32_t version;
} mb_build_tool_version_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t version;
    uint32_t sdk;
} mb_version_min_command_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint64_t entryoff;
    uint64_t stacksize;
} mb_entry_point_command_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t dataoff;
    uint32_t datasize;
} mb_linkedit_data_command_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t symoff;
    uint32_t nsyms;
    uint32_t stroff;
    uint32_t strsize;
} mb_symtab_command_t;

typedef struct {
    uint32_t n_strx;
    uint8_t  n_type;
    uint8_t  n_sect;
    uint16_t n_desc;
    uint64_t n_value;
} mb_nlist_64_t;

typedef struct {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t cryptoff;
    uint32_t cryptsize;
    uint32_t cryptid;
    uint32_t pad;
} mb_encryption_info_command_64_t;

typedef struct {
    uint32_t fixups_version;
    uint32_t starts_offset;
    uint32_t imports_offset;
    uint32_t symbols_offset;
    uint32_t imports_count;
    uint32_t imports_format;
    uint32_t symbols_format;
} mb_dyld_chained_fixups_header_t;

typedef struct {
    uint32_t raw; /* bit 0..7 lib_ordinal, bit 8 weak_import, bit 9..31 name_offset */
} mb_dyld_chained_import_t;

typedef struct {
    uint32_t raw;
    int32_t  addend;
} mb_dyld_chained_import_addend_t;

typedef struct {
    uint64_t raw; /* bit 0..15 lib_ordinal, bit 16 weak_import, bit 17..31 reserved, bit 32..63 name_offset */
    int64_t  addend;
} mb_dyld_chained_import_addend64_t;

/* Inline big-endian helpers for FAT headers */
static inline uint32_t mb_bswap32(uint32_t v) {
    return ((v & 0x000000FFu) << 24) |
           ((v & 0x0000FF00u) << 8)  |
           ((v & 0x00FF0000u) >> 8)  |
           ((v & 0xFF000000u) >> 24);
}

static inline uint64_t mb_bswap64(uint64_t v) {
    return ((uint64_t)mb_bswap32((uint32_t)(v & 0xFFFFFFFFu)) << 32) |
           (uint64_t)mb_bswap32((uint32_t)(v >> 32));
}

static inline uint32_t mb_align8(uint32_t v) {
    return (v + 7u) & ~7u;
}

static inline uint64_t mb_align_page(uint64_t v) {
    return (v + MB_ARM64_PAGE_SIZE - 1ULL) & ~(MB_ARM64_PAGE_SIZE - 1ULL);
}

#ifdef __cplusplus
}
#endif

#endif /* MB_MACHO_DEFS_H */
