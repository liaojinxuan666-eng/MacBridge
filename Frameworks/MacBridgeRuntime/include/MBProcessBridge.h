#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef void (^MBConsoleOutputHandler)(NSString *chunk, BOOL isStderr);

@interface MBProcessBridge : NSObject

+ (instancetype)sharedBridge;

/// Starts capturing stdout/stderr pipes for CLI guest execution and delivers chunks to the handler.
- (BOOL)beginConsoleCaptureWithHandler:(MBConsoleOutputHandler)handler;

/// Restores original stdout/stderr file descriptors.
- (void)endConsoleCapture;

/// Executes a built-in POSIX/macOS shell utility inside the iOS sandbox (since fork/execve are blocked).
- (int)runBuiltinCommand:(NSString *)command
               arguments:(NSArray<NSString *> *)arguments
       workingDirectory:(NSString *)cwd
          outputHandler:(MBConsoleOutputHandler)handler;

@end

NS_ASSUME_NONNULL_END

/// Thread-local safe guest exit hook so CLI tools calling exit() do not kill the iOS host process.
FOUNDATION_EXPORT void MBGuestSetExitJumpActive(BOOL active);
FOUNDATION_EXPORT int  MBGuestRunWithExitTrap(int (*entry)(int, char **, char **, char **),
                                              int argc, char **argv, char **envp, char **apple);
FOUNDATION_EXPORT void MBGuestExit(int status);
