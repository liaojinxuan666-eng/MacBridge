#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface MBPosixInterpose : NSObject

/// Sets the active guest executable path returned by interposed `_NSGetExecutablePath`.
+ (void)setActiveGuestExecutablePath:(nullable NSString *)path;

/// Installs guest-scoped POSIX, exit(), sysctlbyname(), and _NSGetExecutablePath() hooks
/// directly into a newly dlopen()'d macOS Mach-O image (and its embedded dylibs).
+ (void)installHooksForLoadedImageHeader:(const void *)machHeader slide:(intptr_t)slide;

@end

NS_ASSUME_NONNULL_END
