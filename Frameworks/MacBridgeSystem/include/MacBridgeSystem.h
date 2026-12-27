#ifndef MACBRIDGE_SYSTEM_H
#define MACBRIDGE_SYSTEM_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#include <mach/mach.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- CoreGraphics macOS Display Shims ---- */
typedef uint32_t CGDirectDisplayID;

CGDirectDisplayID CGMainDisplayID(void);
size_t CGDisplayPixelsWide(CGDirectDisplayID display);
size_t CGDisplayPixelsHigh(CGDirectDisplayID display);
CGRect CGDisplayBounds(CGDirectDisplayID display);

/* ---- CoreServices / Carbon Gestalt & LaunchServices Shims ---- */
/* OSErr, OSStatus, OSType are already provided by iOS SDK <MacTypes.h> via <Foundation/Foundation.h> */
OSErr Gestalt(OSType selector, int32_t *response);
OSStatus LSOpenCFURLRef(CFURLRef inURL, CFURLRef *outLaunchedURL);

/* ---- IOKit Userspace Registry Shims ---- */
/* mach_port_t and kern_return_t come from <mach/mach.h> */
typedef mach_port_t io_object_t;
typedef io_object_t io_registry_entry_t;
typedef io_object_t io_service_t;

CFMutableDictionaryRef IOServiceMatching(const char *name);
io_service_t IOServiceGetMatchingService(mach_port_t mainPort, CFDictionaryRef matching);
CFTypeRef IORegistryEntryCreateCFProperty(io_registry_entry_t entry, CFStringRef key, CFAllocatorRef allocator, uint32_t options);
kern_return_t IOObjectRelease(io_object_t object);

/* ---- macOS Hardware Info sysctl helper ---- */
int MB_sysctlbyname_compat(const char *name, void *oldp, size_t *oldlenp, void *newp, size_t newlen);

#ifdef __cplusplus
}
#endif

#endif /* MACBRIDGE_SYSTEM_H */
