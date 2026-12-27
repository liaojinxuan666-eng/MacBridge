#import "MacBridgeSystem.h"
#import <UIKit/UIKit.h>
#import <sys/sysctl.h>
#import <string.h>

/* ---- CoreGraphics Display Shims ---- */

CGDirectDisplayID CGMainDisplayID(void) {
    return 1;
}

CGRect CGDisplayBounds(CGDirectDisplayID display) {
    (void)display;
    __block CGRect bounds = CGRectMake(0, 0, 1024, 768);
    if ([NSThread isMainThread]) {
        bounds = [UIScreen mainScreen].bounds;
    } else {
        dispatch_sync(dispatch_get_main_queue(), ^{
            bounds = [UIScreen mainScreen].bounds;
        });
    }
    return bounds;
}

size_t CGDisplayPixelsWide(CGDirectDisplayID display) {
    CGRect b = CGDisplayBounds(display);
    return (size_t)b.size.width;
}

size_t CGDisplayPixelsHigh(CGDirectDisplayID display) {
    CGRect b = CGDisplayBounds(display);
    return (size_t)b.size.height;
}

/* ---- Carbon Gestalt & LaunchServices Shims ---- */

OSErr Gestalt(OSType selector, int32_t *response) {
    if (!response) return -50; /* paramErr */
    switch (selector) {
        case 'sys1': /* gestaltSystemVersionMajor */
            *response = 15;
            return 0;
        case 'sys2': /* gestaltSystemVersionMinor */
            *response = 2;
            return 0;
        case 'sys3': /* gestaltSystemVersionBugFix */
            *response = 0;
            return 0;
        case 'sysv': /* gestaltSystemVersion */
            *response = 0x10F2;
            return 0;
        default:
            *response = 0;
            return -5551; /* gestaltUndefSelectorErr */
    }
}

OSStatus LSOpenCFURLRef(CFURLRef inURL, CFURLRef *outLaunchedURL) {
    if (!inURL) return -50;
    NSURL *url = (__bridge NSURL *)inURL;
    if (outLaunchedURL) {
        *outLaunchedURL = CFRetain(inURL);
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        [[UIApplication sharedApplication] openURL:url options:@{} completionHandler:nil];
    });
    return 0;
}

/* ---- IOKit Registry Shims ---- */

CFMutableDictionaryRef IOServiceMatching(const char *name) {
    CFMutableDictionaryRef dict = CFDictionaryCreateMutable(
        kCFAllocatorDefault, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (dict && name) {
        CFStringRef val = CFStringCreateWithCString(kCFAllocatorDefault, name, kCFStringEncodingUTF8);
        CFDictionarySetValue(dict, CFSTR("IOProviderClass"), val);
        CFRelease(val);
    }
    return dict;
}

io_service_t IOServiceGetMatchingService(mach_port_t mainPort, CFDictionaryRef matching) {
    (void)mainPort;
    if (matching) CFRelease(matching);
    return 1; /* Synthetic IOPlatformExpertDevice handle */
}

CFTypeRef IORegistryEntryCreateCFProperty(io_registry_entry_t entry, CFStringRef key, CFAllocatorRef allocator, uint32_t options) {
    (void)entry; (void)allocator; (void)options;
    if (!key) return NULL;
    NSString *k = (__bridge NSString *)key;
    if ([k isEqualToString:@"IOPlatformSerialNumber"]) {
        return CFBridgingRetain(@"MACBRIDGE-IOS-0001");
    }
    if ([k isEqualToString:@"IOPlatformUUID"]) {
        NSString *uuid = [UIDevice currentDevice].identifierForVendor.UUIDString ?: @"00000000-0000-0000-0000-000000000000";
        return CFBridgingRetain(uuid);
    }
    if ([k isEqualToString:@"model"]) {
        return CFBridgingRetain([@"MacBridge1,1" dataUsingEncoding:NSUTF8StringEncoding]);
    }
    return NULL;
}

kern_return_t IOObjectRelease(io_object_t object) {
    (void)object;
    return 0;
}

/* ---- macOS Hardware Info sysctl shim ---- */

int MB_sysctlbyname_compat(const char *name, void *oldp, size_t *oldlenp, void *newp, size_t newlen) {
    if (name && strcmp(name, "hw.model") == 0) {
        const char *model = "Mac15,3";
        size_t need = strlen(model) + 1;
        if (!oldp && oldlenp) { *oldlenp = need; return 0; }
        if (oldp && oldlenp && *oldlenp >= need) {
            memcpy(oldp, model, need);
            *oldlenp = need;
            return 0;
        }
    }
    if (name && strcmp(name, "kern.osproductversion") == 0) {
        const char *ver = "15.2";
        size_t need = strlen(ver) + 1;
        if (!oldp && oldlenp) { *oldlenp = need; return 0; }
        if (oldp && oldlenp && *oldlenp >= need) {
            memcpy(oldp, ver, need);
            *oldlenp = need;
            return 0;
        }
    }
    return sysctlbyname(name, oldp, oldlenp, newp, newlen);
}
