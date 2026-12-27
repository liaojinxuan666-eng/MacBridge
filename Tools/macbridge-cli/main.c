#define _POSIX_C_SOURCE 200809L
#include "mb_retarget.h"
#include "mb_codesign.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>

static void print_usage(void) {
    printf(
        "MacBridge CLI - macOS ARM64 -> Sideloaded iOS Compatibility Retargeter & Code Signer\n\n"
        "Usage:\n"
        "  macbridge inspect    <macho_or_app> [--json]\n"
        "  macbridge patch      <in_macho> <out_macho> [--simulator] [--minos X.Y] [--no-runtime] [--keep-exec]\n"
        "  macbridge verify     <macho> [--exec]\n"
        "  macbridge sign       <in_macho> <out_macho> [--id <identifier>] [--entitlements <plist>]\n"
        "  macbridge verify-sig <macho>\n"
        "  macbridge pack       <App.app_or_binary> <out.mbapp> [--simulator] [--adhoc-sign]\n"
    );
}

static bool is_directory(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool ensure_dir_recursive(const char *path) {
    char tmp[1024];
    snprintf(tmp, sizeof(tmp), "%s", path);
    size_t len = strlen(tmp);
    if (len == 0) return false;
    if (tmp[len - 1] == '/') tmp[len - 1] = '\0';
    for (char *p = tmp + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, 0755) != 0 && errno != EEXIST) return false;
            *p = '/';
        }
    }
    return (mkdir(tmp, 0755) == 0 || errno == EEXIST);
}

static bool copy_file_raw(const char *src, const char *dst) {
    FILE *fi = fopen(src, "rb");
    if (!fi) return false;
    FILE *fo = fopen(dst, "wb");
    if (!fo) { fclose(fi); return false; }
    uint8_t buf[16384];
    size_t n;
    bool ok = true;
    while ((n = fread(buf, 1, sizeof(buf), fi)) > 0) {
        if (fwrite(buf, 1, n, fo) != n) {
            ok = false;
            break;
        }
    }
    fclose(fi);
    fclose(fo);
    return ok;
}

static bool is_macho_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    uint32_t magic = 0;
    bool ok = (fread(&magic, sizeof(magic), 1, f) == 1);
    fclose(f);
    if (!ok) return false;
    return (magic == MB_MH_MAGIC_64 || magic == MB_FAT_MAGIC || magic == MB_FAT_CIGAM ||
            magic == MB_FAT_MAGIC_64 || magic == MB_FAT_CIGAM_64);
}

static void json_escape_print(FILE *f, const char *s) {
    fputc('"', f);
    for (const char *p = s; *p; ++p) {
        if (*p == '"' || *p == '\\') {
            fputc('\\', f);
            fputc(*p, f);
        } else if (*p == '\n') {
            fputs("\\n", f);
        } else {
            fputc(*p, f);
        }
    }
    fputc('"', f);
}

static bool resolve_app_main_binary(const char *input_path, char *out_bin, size_t cap) {
    if (!is_directory(input_path)) {
        snprintf(out_bin, cap, "%s", input_path);
        return true;
    }
    char macos_dir[1024];
    snprintf(macos_dir, sizeof(macos_dir), "%s/Contents/MacOS", input_path);
    DIR *d = opendir(macos_dir);
    if (!d) return false;
    struct dirent *ent;
    bool found = false;
    while ((ent = readdir(d)) != NULL) {
        if (ent->d_name[0] == '.') continue;
        char cand[2048];
        if ((size_t)snprintf(cand, sizeof(cand), "%s/%s", macos_dir, ent->d_name) >= sizeof(cand)) continue;
        if (!is_directory(cand) && is_macho_file(cand)) {
            snprintf(out_bin, cap, "%s", cand);
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

static int cmd_inspect(int argc, char **argv) {
    if (argc < 3) {
        print_usage();
        return 1;
    }
    bool as_json = false;
    for (int i = 3; i < argc; ++i) {
        if (strcmp(argv[i], "--json") == 0) as_json = true;
    }

    char target_bin[1024];
    if (!resolve_app_main_binary(argv[2], target_bin, sizeof(target_bin))) {
        fprintf(stderr, "error: could not locate Mach-O executable in %s\n", argv[2]);
        return 1;
    }

    mb_inspect_report_t rep;
    mb_status_t st = mb_inspect_file(target_bin, &rep);
    if (st != MB_OK && st != MB_ERR_NO_ARM64_SLICE) {
        fprintf(stderr, "error: inspect failed (%s)\n", mb_status_string(st));
        return 1;
    }

    if (as_json) {
        printf("{\n");
        printf("  \"binary\": "); json_escape_print(stdout, target_bin); printf(",\n");
        printf("  \"is_fat\": %s,\n", rep.is_fat ? "true" : "false");
        printf("  \"has_arm64\": %s,\n", rep.has_arm64 ? "true" : "false");
        printf("  \"has_x86_64\": %s,\n", rep.has_x86_64 ? "true" : "false");
        printf("  \"is_encrypted\": %s,\n", rep.is_encrypted ? "true" : "false");
        printf("  \"filetype\": \"%s\",\n", mb_filetype_name(rep.filetype));
        printf("  \"platform\": \"%s\",\n", mb_platform_name(rep.platform));
        printf("  \"minos\": \"%u.%u.%u\",\n", MB_VER_MAJOR(rep.minos), MB_VER_MINOR(rep.minos), MB_VER_PATCH(rep.minos));
        printf("  \"has_lc_main\": %s,\n", rep.has_lc_main ? "true" : "false");
        printf("  \"entryoff\": %llu,\n", (unsigned long long)rep.entryoff);
        printf("  \"header_slack_bytes\": %u,\n", rep.header_slack_bytes);
        printf("  \"compat_score\": %d,\n", rep.compat_score);
        printf("  \"compat_tier\": \"%s\",\n", mb_tier_name(rep.compat_tier));
        printf("  \"dylibs\": [\n");
        for (size_t i = 0; i < rep.dylib_count; ++i) {
            printf("    {\"original\": "); json_escape_print(stdout, rep.dylibs[i].original_path);
            printf(", \"rewritten\": "); json_escape_print(stdout, rep.dylibs[i].rewritten_path);
            printf(", \"class\": \"%s\"}%s\n",
                   mb_dylib_class_name(rep.dylibs[i].classification),
                   (i + 1 < rep.dylib_count) ? "," : "");
        }
        printf("  ],\n");
        printf("  \"symbols_total\": %zu,\n", rep.symbol_count);
        printf("  \"symbols_partial\": %zu,\n", rep.partial_symbol_count);
        printf("  \"symbols_unsupported\": %zu\n", rep.unsupported_symbol_count);
        printf("}\n");
    } else {
        printf("=== MacBridge Compatibility Inspection ===\n");
        printf("Binary:        %s\n", target_bin);
        printf("Architecture:  %s%s%s\n",
               rep.has_arm64 ? (rep.is_arm64e ? "arm64e" : "arm64") : "none",
               rep.has_x86_64 ? " + x86_64" : "",
               rep.is_fat ? " (Universal FAT)" : " (Thin)");
        printf("Filetype:      %s\n", mb_filetype_name(rep.filetype));
        printf("Platform:      %s (min %u.%u.%u, sdk %u.%u.%u)\n",
               mb_platform_name(rep.platform),
               MB_VER_MAJOR(rep.minos), MB_VER_MINOR(rep.minos), MB_VER_PATCH(rep.minos),
               MB_VER_MAJOR(rep.sdk), MB_VER_MINOR(rep.sdk), MB_VER_PATCH(rep.sdk));
        if (rep.has_pagezero) {
            printf("__PAGEZERO:    vmaddr=0x%llx vmsize=0x%llx\n",
                   (unsigned long long)rep.pagezero_vmaddr, (unsigned long long)rep.pagezero_vmsize);
        }
        if (rep.has_lc_main) {
            printf("LC_MAIN:       entryoff=0x%llx\n", (unsigned long long)rep.entryoff);
        }
        printf("CodeSign:      %s\n", rep.has_code_signature ? "Present (will be stripped for iOS re-signing)" : "Absent");
        printf("Header Slack:  %u bytes\n", rep.header_slack_bytes);
        printf("Compat Score:  %d / 100  [%s]\n\n", rep.compat_score, mb_tier_name(rep.compat_tier));

        printf("Linked Libraries (%zu):\n", rep.dylib_count);
        for (size_t i = 0; i < rep.dylib_count; ++i) {
            const mb_dylib_entry_t *d = &rep.dylibs[i];
            printf("  [%-14s] %s\n", mb_dylib_class_name(d->classification), d->original_path);
            if (strcmp(d->original_path, d->rewritten_path) != 0) {
                printf("                   -> %s\n", d->rewritten_path);
            }
        }

        if (rep.symbol_count > 0) {
            printf("\nImported Symbols (%zu total: %zu partial, %zu unsupported):\n",
                   rep.symbol_count, rep.partial_symbol_count, rep.unsupported_symbol_count);
            for (size_t i = 0; i < rep.symbol_count; ++i) {
                const mb_symbol_entry_t *s = &rep.symbols[i];
                if (s->status != MB_SYM_STATUS_SUPPORTED) {
                    printf("  [%-11s] %s (%s)\n", mb_sym_status_name(s->status), s->name, s->reason);
                }
            }
        }
    }

    mb_inspect_report_free(&rep);
    return (st == MB_OK) ? 0 : 2;
}

static int cmd_patch(int argc, char **argv) {
    if (argc < 4) {
        print_usage();
        return 1;
    }
    const char *in_path = argv[2];
    const char *out_path = argv[3];

    mb_retarget_options_t opts;
    mb_retarget_options_default(&opts);

    for (int i = 4; i < argc; ++i) {
        if (strcmp(argv[i], "--simulator") == 0) {
            opts.target_platform = MB_PLATFORM_IOSSIMULATOR;
        } else if (strcmp(argv[i], "--no-runtime") == 0) {
            opts.inject_runtime_dylib = false;
        } else if (strcmp(argv[i], "--keep-exec") == 0) {
            opts.convert_exec_to_dylib = false;
        } else if (strcmp(argv[i], "--minos") == 0 && i + 1 < argc) {
            unsigned maj = 16, min = 0;
            if (sscanf(argv[++i], "%u.%u", &maj, &min) >= 1) {
                opts.target_minos = MB_MAKE_VERSION(maj, min, 0);
            }
        }
    }

    mb_retarget_result_t res;
    mb_status_t st = mb_retarget_file(in_path, out_path, &opts, &res);
    if (st != MB_OK) {
        fprintf(stderr, "error: patch failed: %s\n", mb_status_string(st));
        return 1;
    }
    chmod(out_path, 0755);
    printf("PATCH OK: %s\n", res.summary);
    return 0;
}

static int cmd_verify(int argc, char **argv) {
    if (argc < 3) {
        print_usage();
        return 1;
    }
    bool expect_dylib = true;
    for (int i = 3; i < argc; ++i) {
        if (strcmp(argv[i], "--exec") == 0) expect_dylib = false;
    }

    mb_verify_report_t rep;
    mb_status_t st = mb_verify_ios_file(argv[2], expect_dylib, &rep);
    printf("=== MacBridge iOS dyld4 Preflight Verify ===\n");
    printf("File:     %s\n", argv[2]);
    printf("Status:   %s (errors=%zu, warnings=%zu)\n",
           rep.passed ? "PASS" : "FAIL", rep.error_count, rep.warning_count);
    for (size_t i = 0; i < rep.message_count; ++i) {
        printf("  %s\n", rep.messages[i]);
    }
    return (st == MB_OK) ? 0 : 1;
}

typedef struct {
    mb_retarget_options_t opts;
    size_t patched_binaries;
    size_t copied_files;
    char   main_exec_rel[1024];
    uint64_t main_entryoff;
    bool   is_gui_app;
    bool   adhoc_sign;
} pack_ctx_t;

static void print_hex(const uint8_t *buf, size_t len) {
    for (size_t i = 0; i < len; ++i) printf("%02x", buf[i]);
}

static uint8_t *read_small_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0) { fclose(f); return NULL; }
    rewind(f);
    uint8_t *b = (uint8_t *)malloc((size_t)sz + 1u);
    if (!b) { fclose(f); return NULL; }
    if (fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); fclose(f); return NULL; }
    fclose(f);
    *out_len = (size_t)sz;
    return b;
}

static int cmd_sign(int argc, char **argv) {
    if (argc < 4) {
        print_usage();
        return 1;
    }
    const char *in_path = argv[2];
    const char *out_path = argv[3];
    const char *slash = strrchr(in_path, '/');
    const char *base = slash ? (slash + 1) : in_path;
    char default_id[256];
    snprintf(default_id, sizeof(default_id), "com.macbridge.guest.%s", base);

    mb_codesign_options_t opts;
    mb_codesign_options_default(&opts, default_id);

    uint8_t *ent_buf = NULL;
    size_t ent_len = 0;
    for (int i = 4; i < argc; ++i) {
        if (strcmp(argv[i], "--id") == 0 && i + 1 < argc) {
            opts.identifier = argv[++i];
        } else if (strcmp(argv[i], "--entitlements") == 0 && i + 1 < argc) {
            ent_buf = read_small_file(argv[++i], &ent_len);
            if (!ent_buf) {
                fprintf(stderr, "error: cannot read entitlements file\n");
                return 1;
            }
            opts.entitlements_xml = ent_buf;
            opts.entitlements_len = ent_len;
        }
    }

    mb_codesign_result_t res;
    mb_status_t st = mb_codesign_file(in_path, out_path, &opts, &res);
    free(ent_buf);
    if (st != MB_OK) {
        fprintf(stderr, "error: sign failed: %s\n", mb_status_string(st));
        return 1;
    }
    chmod(out_path, 0755);
    printf("SIGN OK: %s -> %s (id=%s, pages=%u, superblob=%uB, cdhash=",
           in_path, out_path, opts.identifier, res.code_slots, res.superblob_size);
    print_hex(res.cdhash, 20);
    printf(")\n");
    return 0;
}

static int cmd_verify_sig(int argc, char **argv) {
    if (argc < 3) {
        print_usage();
        return 1;
    }
    mb_codesign_verify_t rep;
    mb_status_t st = mb_codesign_verify_file(argv[2], &rep);
    printf("=== MacBridge Code Signature Verification ===\n");
    printf("File:       %s\n", argv[2]);
    printf("Status:     %s\n", rep.valid ? "VALID" : "INVALID");
    if (rep.valid) {
        printf("Identifier: %s\n", rep.identifier);
        printf("Mode:       %s (v0x%x)\n", rep.is_adhoc ? "Ad-Hoc (CS_ADHOC)" : "CMS Signed", rep.version);
        if (rep.team_id[0]) printf("Team ID:    %s\n", rep.team_id);
        printf("Pages:      %u / %u verified (codeLimit=%u)\n", rep.verified_pages, rep.code_slots, rep.code_limit);
        printf("CDHash:     "); print_hex(rep.cdhash, 20); printf("\n");
    } else {
        printf("Reason:     %s\n", rep.error_message);
    }
    return (st == MB_OK) ? 0 : 1;
}

static bool pack_copy_tree(const char *src_dir, const char *dst_dir, const char *rel_prefix, pack_ctx_t *ctx) {
    if (!ensure_dir_recursive(dst_dir)) return false;
    DIR *d = opendir(src_dir);
    if (!d) return false;
    struct dirent *ent;
    bool ok = true;
    while ((ent = readdir(d)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        char sp[2048], dp[2048], rp[1024];
        if ((size_t)snprintf(sp, sizeof(sp), "%s/%s", src_dir, ent->d_name) >= sizeof(sp) ||
            (size_t)snprintf(dp, sizeof(dp), "%s/%s", dst_dir, ent->d_name) >= sizeof(dp)) {
            ok = false;
            break;
        }
        if (rel_prefix[0]) {
            if ((size_t)snprintf(rp, sizeof(rp), "%s/%s", rel_prefix, ent->d_name) >= sizeof(rp)) {
                ok = false;
                break;
            }
        } else {
            if ((size_t)snprintf(rp, sizeof(rp), "%s", ent->d_name) >= sizeof(rp)) {
                ok = false;
                break;
            }
        }

        if (is_directory(sp)) {
            if (!pack_copy_tree(sp, dp, rp, ctx)) {
                ok = false;
                break;
            }
        } else if (is_macho_file(sp)) {
            mb_retarget_options_t local_opts = ctx->opts;
            mb_inspect_report_t insp;
            if (mb_inspect_file(sp, &insp) == MB_OK) {
                for (size_t k = 0; k < insp.dylib_count; ++k) {
                    if (strstr(insp.dylibs[k].original_path, "AppKit") != NULL ||
                        strstr(insp.dylibs[k].original_path, "Cocoa") != NULL) {
                        ctx->is_gui_app = true;
                    }
                }
                /* Embedded dylibs do not need MH_EXECUTE -> MH_DYLIB conversion */
                local_opts.convert_exec_to_dylib = (insp.filetype == MB_MH_EXECUTE);
                mb_inspect_report_free(&insp);

                mb_retarget_result_t r;
                mb_status_t st = mb_retarget_file(sp, dp, &local_opts, &r);
                if (st != MB_OK) {
                    fprintf(stderr, "error: failed to retarget %s: %s\n", sp, mb_status_string(st));
                    ok = false;
                    break;
                }
                chmod(dp, 0755);
                if (ctx->adhoc_sign) {
                    char idbuf[512];
                    snprintf(idbuf, sizeof(idbuf), "com.macbridge.guest.%s", ent->d_name);
                    mb_codesign_options_t sopts;
                    mb_codesign_options_default(&sopts, idbuf);
                    mb_codesign_file(dp, dp, &sopts, NULL);
                    chmod(dp, 0755);
                }
                ctx->patched_binaries++;
                if (r.converted_to_dylib && ctx->main_exec_rel[0] == '\0') {
                    snprintf(ctx->main_exec_rel, sizeof(ctx->main_exec_rel), "%s", rp);
                    ctx->main_entryoff = r.preserved_entryoff;
                }
            } else {
                mb_inspect_report_free(&insp);
                if (!copy_file_raw(sp, dp)) { ok = false; break; }
                ctx->copied_files++;
            }
        } else {
            if (!copy_file_raw(sp, dp)) { ok = false; break; }
            ctx->copied_files++;
        }
    }
    closedir(d);
    return ok;
}

static int cmd_pack(int argc, char **argv) {
    if (argc < 4) {
        print_usage();
        return 1;
    }
    const char *src = argv[2];
    const char *out_mbapp = argv[3];

    pack_ctx_t ctx;
    memset(&ctx, 0, sizeof(ctx));
    mb_retarget_options_default(&ctx.opts);
    for (int i = 4; i < argc; ++i) {
        if (strcmp(argv[i], "--simulator") == 0) {
            ctx.opts.target_platform = MB_PLATFORM_IOSSIMULATOR;
        } else if (strcmp(argv[i], "--adhoc-sign") == 0) {
            ctx.adhoc_sign = true;
        }
    }

    if (!ensure_dir_recursive(out_mbapp)) {
        fprintf(stderr, "error: cannot create %s\n", out_mbapp);
        return 1;
    }

    if (is_directory(src)) {
        if (!pack_copy_tree(src, out_mbapp, "", &ctx)) {
            return 1;
        }
    } else {
        /* Standalone CLI macOS binary */
        const char *slash = strrchr(src, '/');
        const char *base = slash ? (slash + 1) : src;
        char bin_dir[1024], out_bin[1200];
        snprintf(bin_dir, sizeof(bin_dir), "%s/bin", out_mbapp);
        if (!ensure_dir_recursive(bin_dir)) return 1;
        snprintf(out_bin, sizeof(out_bin), "%s/%s", bin_dir, base);

        mb_retarget_result_t r;
        mb_status_t st = mb_retarget_file(src, out_bin, &ctx.opts, &r);
        if (st != MB_OK) {
            fprintf(stderr, "error: failed to retarget %s: %s\n", src, mb_status_string(st));
            return 1;
        }
        chmod(out_bin, 0755);
        if (ctx.adhoc_sign) {
            char idbuf[512];
            snprintf(idbuf, sizeof(idbuf), "com.macbridge.guest.%s", base);
            mb_codesign_options_t sopts;
            mb_codesign_options_default(&sopts, idbuf);
            mb_codesign_file(out_bin, out_bin, &sopts, NULL);
            chmod(out_bin, 0755);
        }
        ctx.patched_binaries = 1;
        snprintf(ctx.main_exec_rel, sizeof(ctx.main_exec_rel), "bin/%s", base);
        ctx.main_entryoff = r.preserved_entryoff;
    }

    /* Emit MacBridgeManifest.json consumed by the iOS host launcher */
    char manifest_path[1200];
    snprintf(manifest_path, sizeof(manifest_path), "%s/MacBridgeManifest.json", out_mbapp);
    FILE *mf = fopen(manifest_path, "wb");
    if (!mf) {
        fprintf(stderr, "error: failed to write %s\n", manifest_path);
        return 1;
    }
    fprintf(mf, "{\n");
    fprintf(mf, "  \"format_version\": 1,\n");
    fprintf(mf, "  \"target_platform\": \"%s\",\n", mb_platform_name(ctx.opts.target_platform));
    fprintf(mf, "  \"app_kind\": \"%s\",\n", ctx.is_gui_app ? "AppKitGUI" : "POSIXCLI");
    fprintf(mf, "  \"main_executable\": "); json_escape_print(mf, ctx.main_exec_rel); fprintf(mf, ",\n");
    fprintf(mf, "  \"entry_offset\": %llu,\n", (unsigned long long)ctx.main_entryoff);
    fprintf(mf, "  \"patched_binaries\": %zu,\n", ctx.patched_binaries);
    fprintf(mf, "  \"copied_assets\": %zu,\n", ctx.copied_files);
    fprintf(mf, "  \"requires_ios_resign\": true\n");
    fprintf(mf, "}\n");
    fclose(mf);

    printf("PACK OK: %s -> %s (%zu Mach-O binaries patched, %zu assets copied, kind=%s)\n",
           src, out_mbapp, ctx.patched_binaries, ctx.copied_files,
           ctx.is_gui_app ? "AppKitGUI" : "POSIXCLI");
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        print_usage();
        return 1;
    }
    if (strcmp(argv[1], "inspect") == 0)    return cmd_inspect(argc, argv);
    if (strcmp(argv[1], "patch") == 0)      return cmd_patch(argc, argv);
    if (strcmp(argv[1], "verify") == 0)     return cmd_verify(argc, argv);
    if (strcmp(argv[1], "sign") == 0)       return cmd_sign(argc, argv);
    if (strcmp(argv[1], "verify-sig") == 0) return cmd_verify_sig(argc, argv);
    if (strcmp(argv[1], "pack") == 0)       return cmd_pack(argc, argv);

    fprintf(stderr, "unknown subcommand: %s\n", argv[1]);
    print_usage();
    return 1;
}
