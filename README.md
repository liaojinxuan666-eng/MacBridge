# MacBridge — macOS ARM64 Compatibility Layer for Sideloaded iOS

**MacBridge** is a Wine/Darling-inspired compatibility layer that brings **Apple Silicon (ARM64) macOS software** onto **non-jailbroken sideloaded iOS/iPadOS** devices (AltStore / SideStore / LiveContainer model) without emulation or hypervisors.

Because Apple Silicon Macs and iPhone/iPad share the same **ARM64 ISA, Darwin/XNU kernel, Objective-C/Swift runtime, Foundation, Metal, and CoreGraphics**, MacBridge bridges the remaining gaps through four focused layers:

1. **`Core/MachORetarget` (`libmachoretarget`, portable C11)** — Runs both on desktop CLI and on-device inside iOS:
   - Thins Universal (`FAT`) binaries to `arm64`
   - Converts `MH_EXECUTE` → `MH_DYLIB`, shrinks `__PAGEZERO` from 4 GB to a 16 KB guard page (`0xFFFFC000`, `0x4000`), and inserts `LC_ID_DYLIB` so iOS `dyld4` can load the app via `dlopen()`
   - Retargets `LC_BUILD_VERSION` (and upgrades legacy `LC_VERSION_MIN_MACOSX`) from `PLATFORM_MACOS` → `PLATFORM_IOS` / `PLATFORM_IOSSIMULATOR`
   - Flattens shared Apple framework paths (`/System/Library/Frameworks/Foundation.framework/Versions/C/Foundation` → `/System/Library/Frameworks/Foundation.framework/Foundation`)
   - Redirects macOS-only frameworks (`AppKit`, `Cocoa`, `Carbon`, `CoreServices`, `IOKit`, etc.) to `@rpath/MacBridge*.framework` and remaps `/opt/homebrew/lib/*` to `@rpath/mac_libs/*`
   - Strips invalidated macOS `LC_CODE_SIGNATURE` so JIT-less re-signing or JIT bypass succeeds cleanly
   - Parses `LC_SYMTAB` and `LC_DYLD_CHAINED_FIXUPS` to score app compatibility (Tier A–D) and runs a strict `dyld4` preflight verifier

2. **`Core/MachOSign` (`libmachosign`, portable C11)** — Self-contained FIPS 180-4 SHA-256 & Apple Mach-O Code Signer:
   - Generates Apple-compliant `CSMAGIC_EMBEDDED_SIGNATURE` SuperBlobs + v0x20400 `CS_CodeDirectory` (4 KB page hashes, special slot hashes for Requirements/Info.plist/Entitlements, `execSeg` metadata)
   - Supports both Ad-Hoc (`CS_ADHOC`) signing for JIT/Simulator and two-pass deterministic CMS/PKCS#7 `CSMAGIC_BLOBWRAPPER` callbacks for JIT-Less iOS certificate signing
   - Full cryptographic page-by-page verifier (`mb_codesign_verify_buffer` / `macbridge verify-sig`)

3. **`Frameworks/MacBridgeRuntime` & `MacBridgeSystem` (Objective-C/C)** — Guest execution & POSIX virtualization:
   - `MBGuestLoader`: `dlopen()` + `LC_MAIN` entry-point discovery + `NSBundle.mainBundle` swizzling + JIT (`csops`/`CS_DEBUGGED`) detection
   - `MBFishhook` & `MBPosixInterpose`: Mach-O symbol pointer rebinding across `__DATA` / `__DATA_CONST` / `__AUTH_CONST` hooking guest calls to `exit`/`_exit`, `open`, `fopen`, `stat`, `lstat`, `access`, `chdir`, `mkdir`, `unlink`, `rename`, `sysctlbyname`, `_NSGetExecutablePath`, and `system`
   - `MBVirtualFS` & `MBProcessBridge`: Sandboxed virtual MacRoot (`/Users/mobile`, `/Applications`, `/opt/homebrew`, `/tmp`), live `stdout`/`stderr` pipe capture, and `sigsetjmp` safe `exit()` trapping
   - `MacBridgeSystem`: Shims for `CGDisplay*`, `Gestalt`, `LSOpenCFURLRef`, `IOKit` registry, and `sysctl`

4. **`Frameworks/MacBridgeAppKit` (Objective-C)** — AppKit-on-UIKit GUI compatibility framework:
   - Exports authentic macOS Objective-C classes (`NSApplication`, `NSApp`, `NSApplicationMain`, `NSWindow`, `NSPanel`, `NSToolbar`, `NSToolbarItem`, `NSView`, `NSViewController`, `NSStackView`, `NSScrollView`, `NSSplitView`, `NSTabView`, `NSTableView`, `NSOutlineView`, `NSControl`, `NSButton`, `NSTextField`, `NSTextView`, `NSSlider`, `NSSwitch`, `NSPopUpButton`, `NSSegmentedControl`, `NSProgressIndicator`, `NSMenu`, `NSMenuItem`, `NSDocument`, `NSDocumentController`, `NSNib`/`MBNibLoader`, `NSColor`, `NSFont`, `NSImage`, `NSBezierPath`, `NSAlert`, `NSOpenPanel`, `NSSavePanel`, `NSPasteboard`, `NSWorkspace`)
   - Automatically bridges AppKit bottom-left coordinates (`isFlipped == NO`) to UIKit top-left coordinates and loads `Info.plist` `NSMainNibFile` keyed archives
   - `MBWindowManager`: UIKit-backed floating macOS window server with draggable titlebars, red/yellow/green traffic lights, attached `NSToolbar` strips, resize grips, and live Menu Bar synchronization

5. **`HostApp/MacBridgeHost` (SwiftUI + UIKit)** — Sideloadable iOS/iPadOS Desktop Shell:
   - Top macOS Menu Bar + Floating NSWindow Canvas + Dock + Terminal + Virtual Finder + On-Device Retargeter & Code Signer

---

## Build & Verify Locally (Linux or macOS)

```bash
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=gcc -DMACBRIDGE_ENABLE_SANITIZERS=ON
cmake --build build
ctest --test-dir build --output-on-failure
bash Tests/run_cli_e2e.sh build/macbridge
```

## CLI Usage

```bash
# 1. Inspect a macOS ARM64 .app or binary for iOS compatibility
./build/macbridge inspect /Applications/MyApp.app

# 2. Pack an entire .app bundle (recursively retargeting embedded dylibs/frameworks) + sign into .mbapp
./build/macbridge pack /Applications/MyApp.app ./MyApp.mbapp --adhoc-sign

# 3. Verify dyld4 invariants and SHA-256 CodeDirectory signature
./build/macbridge verify ./MyApp.mbapp/Contents/MacOS/MyApp
./build/macbridge verify-sig ./MyApp.mbapp/Contents/MacOS/MyApp
```

## Building the Sideloadable iOS `.ipa` (macOS / GitHub Actions)

Push to GitHub to trigger `.github/workflows/build-ci.yml`, or run locally on macOS with Xcode & XcodeGen:

```bash
xcodegen generate
open MacBridge.xcodeproj
```

Install the resulting `.ipa` onto a non-jailbroken iPhone/iPad via **SideStore**, **AltStore**, or **LiveContainer** (supports both JIT-less P12 certificate re-signing and JIT bypass).
