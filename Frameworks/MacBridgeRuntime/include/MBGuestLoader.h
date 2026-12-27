#import <Foundation/Foundation.h>
#import "MBProcessBridge.h"

NS_ASSUME_NONNULL_BEGIN

@interface MBGuestLaunchRequest : NSObject
@property (nonatomic, copy) NSString *bundlePath;          /// Path to .mbapp container
@property (nonatomic, copy) NSString *executablePath;      /// Full path to patched MH_DYLIB guest binary
@property (nonatomic, assign) uint64_t entryOffset;        /// Preserved LC_MAIN entryoff (0 = auto-discover)
@property (nonatomic, assign) BOOL isGUIApp;               /// YES for AppKit GUI app, NO for POSIX CLI
@property (nonatomic, copy) NSArray<NSString *> *arguments;
@property (nonatomic, copy) NSDictionary<NSString *, NSString *> *environment;
@end

@interface MBGuestLaunchResult : NSObject
@property (nonatomic, assign) BOOL launched;
@property (nonatomic, assign) int exitCode;
@property (nonatomic, copy, nullable) NSString *errorMessage;
@end

@interface MBGuestLoader : NSObject

+ (instancetype)sharedLoader;

/// Currently active guest bundle (overrides [NSBundle mainBundle] while a guest app is running).
@property (nonatomic, strong, readonly, nullable) NSBundle *activeGuestBundle;

/// Installs NSBundle.mainBundle swizzling so guest macOS apps locate their own Resources & Info.plist.
- (void)installRuntimeHooksIfNeeded;

/// Detects whether JIT / CS_DEBUGGED is currently active on this iOS device (used to choose JIT vs JIT-less flow).
- (BOOL)isJITEnabled;

/// Loads a retargeted macOS ARM64 MH_DYLIB via dlopen(), locates LC_MAIN, and executes it.
- (void)launchGuest:(MBGuestLaunchRequest *)request
      outputHandler:(nullable MBConsoleOutputHandler)outputHandler
         completion:(void (^)(MBGuestLaunchResult *result))completion;

/// Restores host bundle context when guest terminates.
- (void)deactivateCurrentGuest;

@end

NS_ASSUME_NONNULL_END
