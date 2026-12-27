#import "MBPosixInterpose.h"
#import "MBFishhook.h"
#import "MBVirtualFS.h"
#import "MBProcessBridge.h"
#import <fcntl.h>
#import <stdarg.h>
#import <stdio.h>
#import <stdlib.h>
#import <string.h>
#import <unistd.h>
#import <sys/stat.h>
#import <sys/sysctl.h>
#import <mach-o/dyld.h>

static NSString *g_guestExecPath = nil;
static _Thread_local BOOL g_inInterpose = NO;

/* Original libc pointers preserved by MBFishhook */
static int (*orig_open)(const char *, int, ...) = open;
static FILE *(*orig_fopen)(const char *, const char *) = fopen;
static int (*orig_stat)(const char *, struct stat *) = stat;
static int (*orig_lstat)(const char *, struct stat *) = lstat;
static int (*orig_access)(const char *, int) = access;
static int (*orig_chdir)(const char *) = chdir;
static int (*orig_mkdir)(const char *, mode_t) = mkdir;
static int (*orig_unlink)(const char *) = unlink;
static int (*orig_rename)(const char *, const char *) = rename;
static int (*orig_sysctlbyname)(const char *, void *, size_t *, void *, size_t) = sysctlbyname;
static int (*orig_NSGetExecutablePath)(char *, uint32_t *) = _NSGetExecutablePath;

static const char *mb_map_c_path(const char *path, char *scratch, size_t cap) {
    if (!path || path[0] == '\0' || g_inInterpose) return path;
    g_inInterpose = YES;
    @autoreleasepool {
        NSString *ns = [NSString stringWithUTF8String:path];
        if (ns) {
            NSString *mapped = [[MBVirtualFS sharedFS] resolveMacPathToSandbox:ns];
            if (mapped && mapped.fileSystemRepresentation) {
                snprintf(scratch, cap, "%s", mapped.fileSystemRepresentation);
                g_inInterpose = NO;
                return scratch;
            }
        }
    }
    g_inInterpose = NO;
    return path;
}

/* ---- Interposed libc & dyld functions for guest macOS binaries ---- */

static void mb_hook_exit(int status) {
    MBGuestExit(status);
}

static void mb_hook__exit(int status) {
    MBGuestExit(status);
}

static int mb_hook_open(const char *path, int oflag, ...) {
    mode_t mode = 0;
    if ((oflag & O_CREAT) != 0) {
        va_list ap;
        va_start(ap, oflag);
        mode = (mode_t)va_arg(ap, int);
        va_end(ap);
    }
    char buf[1024];
    const char *p = mb_map_c_path(path, buf, sizeof(buf));
    return (oflag & O_CREAT) ? orig_open(p, oflag, mode) : orig_open(p, oflag);
}

static FILE *mb_hook_fopen(const char *path, const char *mode) {
    char buf[1024];
    const char *p = mb_map_c_path(path, buf, sizeof(buf));
    return orig_fopen(p, mode);
}

static int mb_hook_stat(const char *path, struct stat *st) {
    char buf[1024];
    return orig_stat(mb_map_c_path(path, buf, sizeof(buf)), st);
}

static int mb_hook_lstat(const char *path, struct stat *st) {
    char buf[1024];
    return orig_lstat(mb_map_c_path(path, buf, sizeof(buf)), st);
}

static int mb_hook_access(const char *path, int mode) {
    char buf[1024];
    return orig_access(mb_map_c_path(path, buf, sizeof(buf)), mode);
}

static int mb_hook_chdir(const char *path) {
    char buf[1024];
    return orig_chdir(mb_map_c_path(path, buf, sizeof(buf)));
}

static int mb_hook_mkdir(const char *path, mode_t mode) {
    char buf[1024];
    return orig_mkdir(mb_map_c_path(path, buf, sizeof(buf)), mode);
}

static int mb_hook_unlink(const char *path) {
    char buf[1024];
    return orig_unlink(mb_map_c_path(path, buf, sizeof(buf)));
}

static int mb_hook_rename(const char *oldp, const char *newp) {
    char b1[1024], b2[1024];
    return orig_rename(mb_map_c_path(oldp, b1, sizeof(b1)), mb_map_c_path(newp, b2, sizeof(b2)));
}

static int mb_hook_sysctlbyname(const char *name, void *oldp, size_t *oldlenp, void *newp, size_t newlen) {
    if (name && strcmp(name, "hw.model") == 0) {
        const char *val = "Mac15,3";
        size_t need = strlen(val) + 1;
        if (!oldp && oldlenp) { *oldlenp = need; return 0; }
        if (oldp && oldlenp && *oldlenp >= need) {
            memcpy(oldp, val, need);
            *oldlenp = need;
            return 0;
        }
    }
    if (name && strcmp(name, "kern.osproductversion") == 0) {
        const char *val = "15.2";
        size_t need = strlen(val) + 1;
        if (!oldp && oldlenp) { *oldlenp = need; return 0; }
        if (oldp && oldlenp && *oldlenp >= need) {
            memcpy(oldp, val, need);
            *oldlenp = need;
            return 0;
        }
    }
    return orig_sysctlbyname(name, oldp, oldlenp, newp, newlen);
}

static int mb_hook_NSGetExecutablePath(char *buf, uint32_t *bufsize) {
    if (g_guestExecPath.length > 0 && bufsize) {
        const char *src = g_guestExecPath.fileSystemRepresentation;
        uint32_t need = (uint32_t)strlen(src) + 1u;
        if (!buf || *bufsize < need) {
            *bufsize = need;
            return -1;
        }
        memcpy(buf, src, need);
        *bufsize = need;
        return 0;
    }
    return orig_NSGetExecutablePath(buf, bufsize);
}

static int mb_hook_system(const char *command) {
    if (!command) return 1;
    @autoreleasepool {
        NSString *line = [NSString stringWithUTF8String:command];
        NSArray<NSString *> *parts = [line componentsSeparatedByCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
        NSMutableArray<NSString *> *clean = [NSMutableArray array];
        for (NSString *p in parts) {
            if (p.length > 0) [clean addObject:p];
        }
        if (clean.count == 0) return 0;
        NSString *cmd = clean.firstObject;
        NSArray<NSString *> *args = clean.count > 1 ? [clean subarrayWithRange:NSMakeRange(1, clean.count - 1)] : @[];
        return [[MBProcessBridge sharedBridge] runBuiltinCommand:cmd
                                                       arguments:args
                                                workingDirectory:[MBVirtualFS sharedFS].homeDirectoryPath
                                                   outputHandler:^(NSString *chunk, BOOL isStderr) {
            fputs(chunk.UTF8String, isStderr ? stderr : stdout);
        }];
    }
}

@implementation MBPosixInterpose

+ (void)setActiveGuestExecutablePath:(nullable NSString *)path {
    g_guestExecPath = [path copy];
}

+ (void)installHooksForLoadedImageHeader:(const void *)machHeader slide:(intptr_t)slide {
    if (!machHeader) return;
    mb_rebinding_t hooks[] = {
        { "exit",                 (void *)mb_hook_exit,                NULL },
        { "_exit",                (void *)mb_hook__exit,               NULL },
        { "open",                 (void *)mb_hook_open,                (void **)&orig_open },
        { "fopen",                (void *)mb_hook_fopen,               (void **)&orig_fopen },
        { "stat",                 (void *)mb_hook_stat,                (void **)&orig_stat },
        { "lstat",                (void *)mb_hook_lstat,               (void **)&orig_lstat },
        { "access",               (void *)mb_hook_access,              (void **)&orig_access },
        { "chdir",                (void *)mb_hook_chdir,               (void **)&orig_chdir },
        { "mkdir",                (void *)mb_hook_mkdir,               (void **)&orig_mkdir },
        { "unlink",               (void *)mb_hook_unlink,              (void **)&orig_unlink },
        { "rename",               (void *)mb_hook_rename,              (void **)&orig_rename },
        { "sysctlbyname",         (void *)mb_hook_sysctlbyname,        (void **)&orig_sysctlbyname },
        { "_NSGetExecutablePath", (void *)mb_hook_NSGetExecutablePath, (void **)&orig_NSGetExecutablePath },
        { "system",               (void *)mb_hook_system,              NULL },
    };
    mb_rebind_symbols_image(machHeader, slide, hooks, sizeof(hooks) / sizeof(hooks[0]));
}

@end
