#include "mb_compat_db.h"
#include <string.h>
#include <stdio.h>

typedef struct {
    const char *macos_fw_name;
    const char *shim_path;
    const char *notes;
} mb_shim_map_t;

static const mb_shim_map_t kShimFrameworks[] = {
    { "AppKit",              "@rpath/MacBridgeAppKit.framework/MacBridgeAppKit",       "AppKit-on-UIKit compatibility framework" },
    { "Cocoa",               "@rpath/MacBridgeAppKit.framework/MacBridgeAppKit",       "Cocoa umbrella redirected to MacBridgeAppKit" },
    { "Carbon",              "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "Carbon event/key/Gestalt C shim" },
    { "CoreServices",        "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "LaunchServices / FSEvents / CoreServices shim" },
    { "ApplicationServices", "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "HIServices / CoreGraphics desktop bridge" },
    { "IOKit",               "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "IOKit userspace registry/power query shim" },
    { "DiskArbitration",     "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "DiskArbitration virtual volume stub" },
    { "ServiceManagement",   "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "ServiceManagement sandbox stub" },
    { "ScriptingBridge",     "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "ScriptingBridge AppleEvents stub" },
    { "OpenGL",              "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "OpenGL->Metal/ANGLE shim stub" },
    { "CoreWLAN",            "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "CoreWLAN sandboxed stub" },
    { "ExceptionHandling",   "@rpath/MacBridgeSystem.framework/MacBridgeSystem",       "NSExceptionHandler shim" },
};

/* Shared frameworks that exist in iOS dyld_shared_cache with flat paths (/System/Library/Frameworks/<Name>.framework/<Name>) */
static const char *kSharedIOSFrameworks[] = {
    "Accelerate",
    "Accounts",
    "AdSupport",
    "AudioToolbox",
    "AuthenticationServices",
    "AVFAudio",
    "AVFoundation",
    "AVKit",
    "BackgroundTasks",
    "CallKit",
    "CFNetwork",
    "CloudKit",
    "Combine",
    "Contacts",
    "ContactsUI",
    "CoreAudio",
    "CoreAudioTypes",
    "CoreBluetooth",
    "CoreData",
    "CoreFoundation",
    "CoreGraphics",
    "CoreHaptics",
    "CoreImage",
    "CoreLocation",
    "CoreMedia",
    "CoreMIDI",
    "CoreML",
    "CoreMotion",
    "CoreServices", /* handled in shim first if matched, kept after shim table */
    "CoreSpotlight",
    "CoreText",
    "CoreVideo",
    "CryptoKit",
    "DeviceCheck",
    "EventKit",
    "FileProvider",
    "Foundation",
    "GameController",
    "GameKit",
    "GLKit",
    "GSS",
    "HealthKit",
    "ImageIO",
    "Intents",
    "IOSurface",
    "JavaScriptCore",
    "LinkPresentation",
    "LocalAuthentication",
    "MapKit",
    "MediaPlayer",
    "MediaToolbox",
    "Metal",
    "MetalFX",
    "MetalKit",
    "MetalPerformanceShaders",
    "MetalPerformanceShadersGraph",
    "MetricKit",
    "MobileCoreServices",
    "ModelIO",
    "MultipeerConnectivity",
    "NaturalLanguage",
    "Network",
    "NetworkExtension",
    "NotificationCenter",
    "OSLog",
    "PassKit",
    "PDFKit",
    "PencilKit",
    "Photos",
    "PhotosUI",
    "PushKit",
    "QuartzCore",
    "QuickLook",
    "QuickLookThumbnailing",
    "ReplayKit",
    "SafariServices",
    "SceneKit",
    "Security",
    "Social",
    "SoundAnalysis",
    "Speech",
    "SpriteKit",
    "StoreKit",
    "SwiftData",
    "SwiftUI",
    "SystemConfiguration",
    "UniformTypeIdentifiers",
    "UserNotifications",
    "VideoToolbox",
    "Vision",
    "WebKit",
    "WidgetKit",
};

static const char *kNativeUsrLibs[] = {
    "/usr/lib/libSystem.B.dylib",
    "/usr/lib/libobjc.A.dylib",
    "/usr/lib/libc++.1.dylib",
    "/usr/lib/libc++abi.dylib",
    "/usr/lib/libz.1.dylib",
    "/usr/lib/libbz2.1.0.dylib",
    "/usr/lib/liblzma.5.dylib",
    "/usr/lib/libsqlite3.dylib",
    "/usr/lib/libxml2.2.dylib",
    "/usr/lib/libiconv.2.dylib",
    "/usr/lib/libicucore.A.dylib",
    "/usr/lib/libresolv.9.dylib",
    "/usr/lib/libcompression.dylib",
    "/usr/lib/libarchive.2.dylib",
    "/usr/lib/libnetwork.dylib",
    "/usr/lib/libncurses.5.4.dylib",
    "/usr/lib/libedit.3.dylib",
    "/usr/lib/libcharset.1.dylib",
    "/usr/lib/libenergytrace.dylib",
    "/usr/lib/libbsm.0.dylib",
};

static bool starts_with(const char *s, const char *prefix) {
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

static bool extract_system_framework_name(const char *path, char *fw_name, size_t cap, bool *has_versions_dir) {
    const char *prefix = "/System/Library/Frameworks/";
    if (!starts_with(path, prefix)) {
        return false;
    }
    const char *p = path + strlen(prefix);
    const char *dot_fw = strstr(p, ".framework/");
    if (!dot_fw || dot_fw == p) {
        return false;
    }
    size_t n = (size_t)(dot_fw - p);
    if (n >= cap) {
        return false;
    }
    memcpy(fw_name, p, n);
    fw_name[n] = '\0';
    if (has_versions_dir) {
        *has_versions_dir = (strstr(dot_fw, "/Versions/") != NULL);
    }
    return true;
}

static bool is_shared_ios_framework(const char *name) {
    size_t count = sizeof(kSharedIOSFrameworks) / sizeof(kSharedIOSFrameworks[0]);
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(kSharedIOSFrameworks[i], name) == 0) {
            return true;
        }
    }
    return false;
}

static const mb_shim_map_t *find_shim_framework(const char *name) {
    size_t count = sizeof(kShimFrameworks) / sizeof(kShimFrameworks[0]);
    for (size_t i = 0; i < count; ++i) {
        if (strcmp(kShimFrameworks[i].macos_fw_name, name) == 0) {
            return &kShimFrameworks[i];
        }
    }
    return NULL;
}

bool mb_resolve_dylib_path(const char *macos_path, mb_dylib_resolution_t *out) {
    if (!macos_path || !out) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    snprintf(out->rewritten_path, sizeof(out->rewritten_path), "%s", macos_path);

    /* 1. Bundled app relative paths */
    if (starts_with(macos_path, "@rpath/") ||
        starts_with(macos_path, "@executable_path/") ||
        starts_with(macos_path, "@loader_path/")) {
        out->classification = MB_DYLIB_CLASS_BUNDLED_APP;
        out->notes = "App-bundled dylib/framework (patch recursively in bundle)";
        return false;
    }

    /* 2. Native /usr/lib/swift libraries (present in iOS dyld shared cache) */
    if (starts_with(macos_path, "/usr/lib/swift/")) {
        if (strstr(macos_path, "libswiftAppKit.dylib") != NULL) {
            out->classification = MB_DYLIB_CLASS_SHIM_PROVIDED;
            snprintf(out->rewritten_path, sizeof(out->rewritten_path),
                     "@rpath/MacBridgeAppKit.framework/MacBridgeAppKit");
            out->notes = "Swift AppKit overlay redirected to MacBridgeAppKit";
            return true;
        }
        out->classification = MB_DYLIB_CLASS_NATIVE_IOS;
        out->notes = "Swift runtime/overlay present natively in iOS dyld shared cache";
        return false;
    }

    /* 3. Native /usr/lib dylibs */
    size_t lib_count = sizeof(kNativeUsrLibs) / sizeof(kNativeUsrLibs[0]);
    for (size_t i = 0; i < lib_count; ++i) {
        if (strcmp(macos_path, kNativeUsrLibs[i]) == 0) {
            out->classification = MB_DYLIB_CLASS_NATIVE_IOS;
            out->notes = "Native Darwin/iOS system library";
            return false;
        }
    }

    /* 4. /System/Library/Frameworks/<Name>.framework/... */
    char fw_name[128];
    bool has_versions = false;
    if (extract_system_framework_name(macos_path, fw_name, sizeof(fw_name), &has_versions)) {
        /* 4a. Check MacBridge shim table first for macOS-specific frameworks */
        const mb_shim_map_t *shim = find_shim_framework(fw_name);
        if (shim != NULL) {
            out->classification = MB_DYLIB_CLASS_SHIM_PROVIDED;
            snprintf(out->rewritten_path, sizeof(out->rewritten_path), "%s", shim->shim_path);
            out->notes = shim->notes;
            return true;
        }

        /* 4b. Check shared Apple frameworks (strip /Versions/X/ for iOS shallow layout) */
        if (is_shared_ios_framework(fw_name)) {
            char flat_path[512];
            snprintf(flat_path, sizeof(flat_path),
                     "/System/Library/Frameworks/%s.framework/%s", fw_name, fw_name);
            if (strcmp(flat_path, macos_path) != 0) {
                out->classification = MB_DYLIB_CLASS_REWRITE_SHARED;
                snprintf(out->rewritten_path, sizeof(out->rewritten_path), "%s", flat_path);
                out->notes = "Shared Apple framework: flattened macOS /Versions/ path to iOS path";
                return true;
            }
            out->classification = MB_DYLIB_CLASS_NATIVE_IOS;
            out->notes = "Shared Apple framework already in flat iOS path";
            return false;
        }

        /* 4c. Unknown /System/Library/Frameworks/<Name> */
        out->classification = MB_DYLIB_CLASS_UNSUPPORTED;
        out->notes = "macOS-only Apple framework with no MacBridge shim yet";
        return false;
    }

    /* 5. Homebrew / local prefixes -> @rpath/mac_libs/<basename> */
    if (starts_with(macos_path, "/opt/homebrew/") || starts_with(macos_path, "/usr/local/")) {
        const char *base = strrchr(macos_path, '/');
        base = base ? (base + 1) : macos_path;
        out->classification = MB_DYLIB_CLASS_HOMEBREW_LOCAL;
        snprintf(out->rewritten_path, sizeof(out->rewritten_path), "@rpath/mac_libs/%s", base);
        out->notes = "Homebrew/local library remapped to container @rpath/mac_libs/";
        return true;
    }

    /* 6. Unrecognized system or private framework */
    out->classification = MB_DYLIB_CLASS_UNSUPPORTED;
    out->notes = "Unmapped macOS library or PrivateFramework";
    return false;
}

/* Symbol classification for compatibility scoring */
typedef struct {
    const char     *prefix_or_exact;
    bool            is_prefix;
    mb_sym_status_t status;
    const char     *reason;
} mb_sym_rule_t;

static const mb_sym_rule_t kSymbolRules[] = {
    /* Hard sandbox blockers on non-jailbroken iOS */
    { "_fork",                      false, MB_SYM_STATUS_UNSUPPORTED, "fork() is denied by iOS sandbox (use MacBridge in-process bridge)" },
    { "_vfork",                     false, MB_SYM_STATUS_UNSUPPORTED, "vfork() is denied by iOS sandbox" },
    { "_execve",                    false, MB_SYM_STATUS_UNSUPPORTED, "execve() cannot spawn arbitrary binaries on sandboxed iOS" },
    { "_execvp",                    false, MB_SYM_STATUS_UNSUPPORTED, "execvp() cannot spawn arbitrary binaries on sandboxed iOS" },
    { "_execl",                     false, MB_SYM_STATUS_UNSUPPORTED, "execl() cannot spawn arbitrary binaries on sandboxed iOS" },
    { "_ptrace",                    false, MB_SYM_STATUS_UNSUPPORTED, "ptrace() is restricted on non-jailbroken iOS" },
    { "_task_for_pid",              false, MB_SYM_STATUS_UNSUPPORTED, "task_for_pid() requires privileged entitlement" },
    { "_AuthorizationExecuteWithPrivileges", false, MB_SYM_STATUS_UNSUPPORTED, "macOS privilege escalation unavailable on iOS" },
    { "_CGEventTapCreate",          false, MB_SYM_STATUS_UNSUPPORTED, "Global HID event taps unavailable on sandboxed iOS" },
    { "_AXUIElementCreateSystemWide", false, MB_SYM_STATUS_UNSUPPORTED, "macOS Accessibility UI scripting unavailable on iOS" },

    /* Partial / bridged APIs */
    { "_posix_spawn",               false, MB_SYM_STATUS_PARTIAL,     "Intercepted by MacBridgeProcessBridge for known tools only" },
    { "_system",                    false, MB_SYM_STATUS_PARTIAL,     "Intercepted by MacBridgeProcessBridge for built-in shell commands" },
    { "_popen",                     false, MB_SYM_STATUS_PARTIAL,     "Intercepted by MacBridgeProcessBridge" },
    { "_OBJC_CLASS_$_NSTask",       false, MB_SYM_STATUS_PARTIAL,     "NSTask bridged in-process for registered MacBridge tools" },
    { "_OBJC_CLASS_$_NSStatusBar",  false, MB_SYM_STATUS_PARTIAL,     "Rendered inside MacBridge top desktop menu bar" },
    { "_OBJC_CLASS_$_NSDocumentController", false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSDocument",           false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSTableView",          false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSTableColumn",        false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSTableCellView",      false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSOutlineView",        false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSToolbar",            false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSToolbarItem",        false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSTabView",            false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSTabViewItem",        false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSNib",                false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSOpenGL",     true,  MB_SYM_STATUS_PARTIAL,     "OpenGL views require ANGLE/Metal translation layer" },
    { "_gl",                        true,  MB_SYM_STATUS_PARTIAL,     "Legacy OpenGL call; Metal is preferred" },
    { "_IOService",                 true,  MB_SYM_STATUS_PARTIAL,     "Stubbed by MacBridgeSystem IOKit bridge" },
    { "_IORegistry",                true,  MB_SYM_STATUS_PARTIAL,     "Stubbed by MacBridgeSystem IOKit bridge" },
    { "_LSOpen",                    true,  MB_SYM_STATUS_PARTIAL,     "Bridged to UIApplication/NSWorkspace" },
    { "_Gestalt",                   false, MB_SYM_STATUS_PARTIAL,     "Emulated by MacBridgeSystem" },

    /* Supported MacBridgeAppKit classes & entry points */
    { "_NSApplicationMain",         false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_NSApp",                     false, MB_SYM_STATUS_SUPPORTED,   "Exported by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSApplication",false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSWindow",     false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSPanel",      false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSView",       false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSViewController", false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSWindowController", false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSResponder",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSControl",    false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSButton",     false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSTextField",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSTextView",   false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSStackView",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSScrollView", false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSSplitView",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSSlider",     false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSSwitch",     false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSPopUpButton",false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSSegmentedControl", false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSProgressIndicator", false, MB_SYM_STATUS_SUPPORTED, "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSImageView",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSMenu",       false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSMenuItem",   false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSColor",      false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSFont",       false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSImage",      false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSBezierPath", false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSAlert",      false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSOpenPanel",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSSavePanel",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSPasteboard", false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSWorkspace",  false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSScreen",     false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
    { "_OBJC_CLASS_$_NSEvent",      false, MB_SYM_STATUS_SUPPORTED,   "Implemented by MacBridgeAppKit" },
};

mb_sym_status_t mb_classify_symbol(const char *symbol_name, const char **out_reason) {
    if (!symbol_name) {
        if (out_reason) *out_reason = "Invalid symbol";
        return MB_SYM_STATUS_UNSUPPORTED;
    }

    size_t count = sizeof(kSymbolRules) / sizeof(kSymbolRules[0]);
    for (size_t i = 0; i < count; ++i) {
        bool match = kSymbolRules[i].is_prefix
            ? starts_with(symbol_name, kSymbolRules[i].prefix_or_exact)
            : (strcmp(symbol_name, kSymbolRules[i].prefix_or_exact) == 0);
        if (match) {
            if (out_reason) *out_reason = kSymbolRules[i].reason;
            return kSymbolRules[i].status;
        }
    }

    if (out_reason) {
        *out_reason = "Standard Darwin/Foundation/ObjC/Swift symbol";
    }
    return MB_SYM_STATUS_SUPPORTED;
}

const char *mb_dylib_class_name(mb_dylib_class_t cls) {
    switch (cls) {
        case MB_DYLIB_CLASS_NATIVE_IOS:     return "NATIVE_IOS";
        case MB_DYLIB_CLASS_REWRITE_SHARED: return "REWRITE_SHARED";
        case MB_DYLIB_CLASS_SHIM_PROVIDED:  return "SHIM_PROVIDED";
        case MB_DYLIB_CLASS_BUNDLED_APP:    return "BUNDLED_APP";
        case MB_DYLIB_CLASS_HOMEBREW_LOCAL: return "HOMEBREW_LOCAL";
        case MB_DYLIB_CLASS_UNSUPPORTED:    return "UNSUPPORTED";
        default:                            return "UNKNOWN";
    }
}

const char *mb_sym_status_name(mb_sym_status_t status) {
    switch (status) {
        case MB_SYM_STATUS_SUPPORTED:   return "SUPPORTED";
        case MB_SYM_STATUS_PARTIAL:     return "PARTIAL";
        case MB_SYM_STATUS_UNSUPPORTED: return "UNSUPPORTED";
        default:                        return "UNKNOWN";
    }
}
