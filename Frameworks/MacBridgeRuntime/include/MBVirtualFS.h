#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface MBVirtualFS : NSObject

+ (instancetype)sharedFS;

/// Root directory inside the iOS sandbox Documents folder representing "/" for guest Mac apps.
@property (nonatomic, readonly) NSString *macRootPath;
@property (nonatomic, readonly) NSString *homeDirectoryPath;
@property (nonatomic, readonly) NSString *applicationsDirectoryPath;
@property (nonatomic, readonly) NSString *homebrewPrefixPath;
@property (nonatomic, readonly) NSString *tmpDirectoryPath;

/// Creates /Users/mobile, /Applications, /opt/homebrew, /usr/local, /tmp inside the sandbox.
- (BOOL)bootstrapFilesystem:(NSError * _Nullable * _Nullable)error;

/// Maps macOS paths (/Users/..., /Applications/..., /opt/homebrew/..., /tmp/..., ~...) into the iOS sandbox.
- (NSString *)resolveMacPathToSandbox:(NSString *)macPath;

/// Converts a sandbox path back into a macOS-looking display path for Terminal / Finder.
- (NSString *)displayPathForSandboxPath:(NSString *)sandboxPath;

/// Builds a realistic macOS POSIX environment dictionary for a guest process.
- (NSDictionary<NSString *, NSString *> *)defaultGuestEnvironment;

@end

NS_ASSUME_NONNULL_END
