#import "MBProcessBridge.h"
#import "MBVirtualFS.h"
#import <unistd.h>
#import <fcntl.h>
#import <setjmp.h>
#import <sys/utsname.h>

static _Thread_local sigjmp_buf g_guest_exit_jmp;
static _Thread_local BOOL g_guest_exit_active = NO;
static _Thread_local int g_guest_exit_code = 0;

void MBGuestSetExitJumpActive(BOOL active) {
    g_guest_exit_active = active;
}

int MBGuestRunWithExitTrap(int (*entry)(int, char **, char **, char **),
                           int argc, char **argv, char **envp, char **apple) {
    g_guest_exit_code = 0;
    g_guest_exit_active = YES;
    int jumped = sigsetjmp(g_guest_exit_jmp, 1);
    int rc = 0;
    if (jumped == 0) {
        rc = entry(argc, argv, envp, apple);
    } else {
        rc = g_guest_exit_code;
    }
    g_guest_exit_active = NO;
    return rc;
}

void MBGuestExit(int status) {
    if (g_guest_exit_active) {
        g_guest_exit_code = status;
        siglongjmp(g_guest_exit_jmp, 1);
    }
    /* Fallback only when called outside a guest trampoline */
    _exit(status);
}

@interface MBProcessBridge () {
    int _savedStdout;
    int _savedStderr;
    int _stdoutPipe[2];
    int _stderrPipe[2];
    dispatch_source_t _stdoutSource;
    dispatch_source_t _stderrSource;
    dispatch_queue_t _ioQueue;
    BOOL _capturing;
}
@end

@implementation MBProcessBridge

+ (instancetype)sharedBridge {
    static MBProcessBridge *shared = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        shared = [[MBProcessBridge alloc] init];
    });
    return shared;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _savedStdout = -1;
        _savedStderr = -1;
        _stdoutPipe[0] = _stdoutPipe[1] = -1;
        _stderrPipe[0] = _stderrPipe[1] = -1;
        _ioQueue = dispatch_queue_create("com.macbridge.console.io", DISPATCH_QUEUE_SERIAL);
    }
    return self;
}

- (BOOL)beginConsoleCaptureWithHandler:(MBConsoleOutputHandler)handler {
    if (_capturing) {
        [self endConsoleCapture];
    }
    if (pipe(_stdoutPipe) != 0) return NO;
    if (pipe(_stderrPipe) != 0) {
        close(_stdoutPipe[0]); close(_stdoutPipe[1]);
        return NO;
    }

    fflush(stdout);
    fflush(stderr);
    _savedStdout = dup(STDOUT_FILENO);
    _savedStderr = dup(STDERR_FILENO);
    dup2(_stdoutPipe[1], STDOUT_FILENO);
    dup2(_stderrPipe[1], STDERR_FILENO);

    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);

    fcntl(_stdoutPipe[0], F_SETFL, O_NONBLOCK);
    fcntl(_stderrPipe[0], F_SETFL, O_NONBLOCK);

    int outReadFD = _stdoutPipe[0];
    int errReadFD = _stderrPipe[0];

    _stdoutSource = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, (uintptr_t)outReadFD, 0, _ioQueue);
    dispatch_source_set_event_handler(_stdoutSource, ^{
        char buf[4096];
        ssize_t n = read(outReadFD, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            NSString *str = [[NSString alloc] initWithBytes:buf length:(NSUInteger)n encoding:NSUTF8StringEncoding];
            if (str && handler) {
                dispatch_async(dispatch_get_main_queue(), ^{ handler(str, NO); });
            }
        }
    });
    dispatch_resume(_stdoutSource);

    _stderrSource = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, (uintptr_t)errReadFD, 0, _ioQueue);
    dispatch_source_set_event_handler(_stderrSource, ^{
        char buf[4096];
        ssize_t n = read(errReadFD, buf, sizeof(buf) - 1);
        if (n > 0) {
            buf[n] = '\0';
            NSString *str = [[NSString alloc] initWithBytes:buf length:(NSUInteger)n encoding:NSUTF8StringEncoding];
            if (str && handler) {
                dispatch_async(dispatch_get_main_queue(), ^{ handler(str, YES); });
            }
        }
    });
    dispatch_resume(_stderrSource);

    _capturing = YES;
    return YES;
}

- (void)endConsoleCapture {
    if (!_capturing) return;
    fflush(stdout);
    fflush(stderr);

    if (_savedStdout >= 0) {
        dup2(_savedStdout, STDOUT_FILENO);
        close(_savedStdout);
        _savedStdout = -1;
    }
    if (_savedStderr >= 0) {
        dup2(_savedStderr, STDERR_FILENO);
        close(_savedStderr);
        _savedStderr = -1;
    }

    if (_stdoutSource) {
        dispatch_source_cancel(_stdoutSource);
        _stdoutSource = nil;
    }
    if (_stderrSource) {
        dispatch_source_cancel(_stderrSource);
        _stderrSource = nil;
    }
    for (int i = 0; i < 2; ++i) {
        if (_stdoutPipe[i] >= 0) { close(_stdoutPipe[i]); _stdoutPipe[i] = -1; }
        if (_stderrPipe[i] >= 0) { close(_stderrPipe[i]); _stderrPipe[i] = -1; }
    }
    _capturing = NO;
}

- (int)runBuiltinCommand:(NSString *)command
               arguments:(NSArray<NSString *> *)arguments
        workingDirectory:(NSString *)cwd
           outputHandler:(MBConsoleOutputHandler)handler
{
    MBVirtualFS *vfs = [MBVirtualFS sharedFS];
    NSFileManager *fm = [NSFileManager defaultManager];

    if ([command isEqualToString:@"uname"]) {
        struct utsname uts;
        uname(&uts);
        BOOL all = [arguments containsObject:@"-a"];
        NSString *out = all
            ? [NSString stringWithFormat:@"Darwin MacBridge-iOS %s %s arm64 (MacBridge Compat)\n", uts.release, uts.version]
            : @"Darwin\n";
        if (handler) handler(out, NO);
        return 0;
    }

    if ([command isEqualToString:@"sw_vers"]) {
        NSString *out = @"ProductName:\t\tmacOS (MacBridge Compatibility Layer on iOS)\n"
                         "ProductVersion:\t\t15.2\n"
                         "BuildVersion:\t\t24C101\n";
        if (handler) handler(out, NO);
        return 0;
    }

    if ([command isEqualToString:@"whoami"]) {
        if (handler) handler(@"mobile\n", NO);
        return 0;
    }

    if ([command isEqualToString:@"pwd"]) {
        NSString *disp = [vfs displayPathForSandboxPath:cwd ?: vfs.homeDirectoryPath];
        if (handler) handler([disp stringByAppendingString:@"\n"], NO);
        return 0;
    }

    if ([command isEqualToString:@"echo"]) {
        NSString *line = [[arguments componentsJoinedByString:@" "] stringByAppendingString:@"\n"];
        if (handler) handler(line, NO);
        return 0;
    }

    if ([command isEqualToString:@"env"]) {
        NSDictionary<NSString *, NSString *> *env = [vfs defaultGuestEnvironment];
        NSMutableString *buf = [NSMutableString string];
        for (NSString *k in [env.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
            [buf appendFormat:@"%@=%@\n", k, env[k]];
        }
        if (handler) handler(buf, NO);
        return 0;
    }

    if ([command isEqualToString:@"ls"]) {
        NSString *target = arguments.firstObject;
        NSString *resolved = target.length > 0
            ? ([target hasPrefix:@"/"] || [target hasPrefix:@"~"]
               ? [vfs resolveMacPathToSandbox:target]
               : [cwd stringByAppendingPathComponent:target])
            : cwd;
        NSError *err = nil;
        NSArray<NSString *> *items = [fm contentsOfDirectoryAtPath:resolved error:&err];
        if (err) {
            if (handler) handler([NSString stringWithFormat:@"ls: %@\n", err.localizedDescription], YES);
            return 1;
        }
        NSArray<NSString *> *sorted = [items sortedArrayUsingSelector:@selector(compare:)];
        NSMutableString *out = [NSMutableString string];
        for (NSString *item in sorted) {
            BOOL isDir = NO;
            [fm fileExistsAtPath:[resolved stringByAppendingPathComponent:item] isDirectory:&isDir];
            [out appendFormat:@"%@%@\n", item, isDir ? @"/" : @""];
        }
        if (handler) handler(out, NO);
        return 0;
    }

    if ([command isEqualToString:@"cat"]) {
        if (arguments.count == 0) {
            if (handler) handler(@"usage: cat <file>\n", YES);
            return 1;
        }
        NSString *target = arguments.firstObject;
        NSString *resolved = ([target hasPrefix:@"/"] || [target hasPrefix:@"~"])
            ? [vfs resolveMacPathToSandbox:target]
            : [cwd stringByAppendingPathComponent:target];
        NSError *err = nil;
        NSString *content = [NSString stringWithContentsOfFile:resolved encoding:NSUTF8StringEncoding error:&err];
        if (err) {
            if (handler) handler([NSString stringWithFormat:@"cat: %@\n", err.localizedDescription], YES);
            return 1;
        }
        if (handler) handler(content, NO);
        return 0;
    }

    if ([command isEqualToString:@"mkdir"]) {
        if (arguments.count == 0) {
            if (handler) handler(@"usage: mkdir <dir>\n", YES);
            return 1;
        }
        NSString *target = arguments.lastObject;
        NSString *resolved = ([target hasPrefix:@"/"] || [target hasPrefix:@"~"])
            ? [vfs resolveMacPathToSandbox:target]
            : [cwd stringByAppendingPathComponent:target];
        NSError *err = nil;
        if (![fm createDirectoryAtPath:resolved withIntermediateDirectories:YES attributes:nil error:&err]) {
            if (handler) handler([NSString stringWithFormat:@"mkdir: %@\n", err.localizedDescription], YES);
            return 1;
        }
        return 0;
    }

    if ([command isEqualToString:@"help"]) {
        NSString *help =
            @"MacBridge Built-in Shell Commands:\n"
             "  uname [-a]   Show Darwin kernel info\n"
             "  sw_vers      Show macOS compatibility version\n"
             "  pwd / ls / cat / mkdir / echo / env / whoami\n"
             "  run <app>    Execute an imported .mbapp macOS ARM64 CLI binary\n";
        if (handler) handler(help, NO);
        return 0;
    }

    if (handler) {
        handler([NSString stringWithFormat:@"macbridge-sh: %@: command not found (try 'help')\n", command], YES);
    }
    return 127;
}

@end
