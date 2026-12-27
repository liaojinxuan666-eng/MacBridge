#!/usr/bin/env bash
set -euo pipefail

CLI="${1:-build/macbridge}"
TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT

echo "=== [E2E 1] Compile REAL ARM64 macOS Mach-O object via clang & inspect ==="
cat > "$TMPDIR/real_macos_arm64.c" <<'EOF'
extern int NSApplicationMain(int argc, const char *argv[]);
extern int printf(const char *fmt, ...);
int main(int argc, const char *argv[]) {
    printf("Hello from real LLVM ARM64 macOS Mach-O!\n");
    return NSApplicationMain(argc, argv);
}
EOF
clang -target arm64-apple-macos14.0 -c "$TMPDIR/real_macos_arm64.c" -o "$TMPDIR/maccli_real_arm64.o"
"$CLI" inspect "$TMPDIR/maccli_real_arm64.o"
"$CLI" inspect "$TMPDIR/maccli_real_arm64.o" --json > "$TMPDIR/inspect.json"
grep -q '"has_arm64": true' "$TMPDIR/inspect.json"
grep -q '"platform": "macOS"' "$TMPDIR/inspect.json"
grep -q '"minos": "14.0.0"' "$TMPDIR/inspect.json"
grep -q '"symbols_total": 2' "$TMPDIR/inspect.json"

echo ""
echo "=== [E2E 2] Generate synthetic macOS .app bundle with embedded Homebrew dylib & pack -> .mbapp ==="
cat > "$TMPDIR/gen_bundle.c" <<'EOF'
#include "test_macho_builder.h"
#include <stdio.h>
static void write_bin(const char *p, const uint8_t *d, size_t n) {
    FILE *f = fopen(p, "wb"); fwrite(d, 1, n, f); fclose(f);
}
int main(int argc, char **argv) {
    test_macho_spec_t app;
    test_spec_init_macos_app(&app);
    app.dylibs[0] = "/System/Library/Frameworks/AppKit.framework/Versions/C/AppKit";
    app.dylibs[1] = "/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation";
    app.dylibs[2] = "/System/Library/Frameworks/Metal.framework/Versions/A/Metal";
    app.dylibs[3] = "/opt/homebrew/lib/libhelper.dylib";
    app.dylibs[4] = "/usr/lib/libSystem.B.dylib";
    app.dylib_count = 5;
    app.chained_imports[0] = "_NSApplicationMain";
    app.chained_imports[1] = "_OBJC_CLASS_$_NSWindow";
    app.chained_import_count = 2;
    size_t sz = 0;
    uint8_t *b = test_build_macho(&app, &sz);
    write_bin(argv[1], b, sz);
    free(b);

    test_macho_spec_t lib;
    test_spec_init_macos_app(&lib);
    lib.filetype = MB_MH_DYLIB;
    lib.include_pagezero = false;
    lib.include_lc_main = false;
    lib.id_dylib = "/opt/homebrew/lib/libhelper.dylib";
    lib.dylibs[0] = "/usr/lib/libSystem.B.dylib";
    lib.dylib_count = 1;
    b = test_build_macho(&lib, &sz);
    write_bin(argv[2], b, sz);
    free(b);
    return 0;
}
EOF

clang -std=c11 -I Core/MachORetarget/include -I Tests "$TMPDIR/gen_bundle.c" -o "$TMPDIR/gen_bundle"
mkdir -p "$TMPDIR/SampleMac.app/Contents/MacOS" "$TMPDIR/SampleMac.app/Contents/Frameworks" "$TMPDIR/SampleMac.app/Contents/Resources"
cp Examples/MacCalcApp/Info.plist "$TMPDIR/SampleMac.app/Contents/Info.plist"
echo "sample asset" > "$TMPDIR/SampleMac.app/Contents/Resources/hello.txt"
"$TMPDIR/gen_bundle" "$TMPDIR/SampleMac.app/Contents/MacOS/SampleMac" "$TMPDIR/SampleMac.app/Contents/Frameworks/libhelper.dylib"

"$CLI" inspect "$TMPDIR/SampleMac.app"
"$CLI" pack "$TMPDIR/SampleMac.app" "$TMPDIR/SampleMac.mbapp" --adhoc-sign
"$CLI" verify "$TMPDIR/SampleMac.mbapp/Contents/MacOS/SampleMac"
"$CLI" verify "$TMPDIR/SampleMac.mbapp/Contents/Frameworks/libhelper.dylib"
"$CLI" verify-sig "$TMPDIR/SampleMac.mbapp/Contents/MacOS/SampleMac"
"$CLI" verify-sig "$TMPDIR/SampleMac.mbapp/Contents/Frameworks/libhelper.dylib"

echo ""
echo "=== [E2E 3] Check emitted MacBridgeManifest.json ==="
cat "$TMPDIR/SampleMac.mbapp/MacBridgeManifest.json"
grep -q '"app_kind": "AppKitGUI"' "$TMPDIR/SampleMac.mbapp/MacBridgeManifest.json"
grep -q '"patched_binaries": 2' "$TMPDIR/SampleMac.mbapp/MacBridgeManifest.json"

echo ""
echo "ALL END-TO-END CLI TESTS PASSED!"
