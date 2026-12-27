#import "MBGuestLoader.h"
#import "MBVirtualFS.h"
#import "MBPosixInterpose.h"
#import <dlfcn.h>
#import <objc/runtime.h>
#import <mach-o/dyld.h>
#import <mach-o/loader.h>
#import <sys/types.h>
#import <unistd.h>

/* CS_DEBUGGED flag from Apple <sys/codesign.h> */
#define MB_CS_OPS_STATUS 0
#define MB_CS_DEBUGGED   0x10000000u

typedef int (*mb_csops_fn)(pid_t pid, unsigned int ops, void *useraddr, size_t usersize);
typedef int (*mb_guest_main_fn)(int argc, char **argv, char **envp, char **apple);

static NSBundle *g_activeGuestBundle = nil;

@interface NSBundle (MacBridgeHook)
+ (NSBundle *)mb_swizzledMainBundle;
@end

@implementation NSBundle (MacBridgeHook)
+ (NSBundle *)mb_swizzledMainBundle {
    if (g_activeGuestBundle != nil) {
        return g_activeGuestBundle;
    }
    /* Calls original +mainBundle due to method exchange */
    return [self mb_swizzledMainBundle];
}
@end

@implementation MBGuestLaunchRequest
@end

@implementation MBGuestLaunchResult
@end

@interface MBGuestLoader ()
@property (nonatomic, assign) BOOL hooksInstalled;
@property (nonatomic, strong, readwrite, nullable) NSBundle *activeGuestBundle;
@property (nonatomic, assign) void *activeHandle;
@end

@implementation MBGuestLoader

+ (instancetype)sharedLoader {
    static MBGuestLoader *loader = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        loader = [[MBGuestLoader alloc] init];
    });
    return loader;
}

- (void)installRuntimeHooksIfNeeded {
    if (self.hooksInstalled) return;
    Class metaBundle = object_getClass([NSBundle class]);
    Method orig = class_getClassMethod([NSBundle class], @selector(mainBundle));
    Method swizzled = class_getClassMethod([NSBundle class], @selector(mb_swizzledMainBundle));
    if (orig && swizzled && metaBundle) {
        method_exchangeImplementations(orig, swizzled);
    }
    self.hooksInstalled = YES;
}

- (BOOL)isJITEnabled {
    mb_csops_fn csops_sym = (mb_csops_fn)dlsym(RTLD_DEFAULT, "csops");
    if (!csops_sym) return NO;
    uint32_t flags = 0;
    if (csops_sym(getpid(), MB_CS_OPS_STATUS, &flags, sizeof(flags)) == 0) {
        return (flags & MB_CS_DEBUGGED) != 0;
    }
    return NO;
}

- (const struct mach_header_64 *)findLoadedHeaderForPath:(NSString *)execPath
                                             outEntryOff:(uint64_t *)outEntryOff
                                                outSlide:(intptr_t *)outSlide {
    const char *target = execPath.fileSystemRepresentation;
    uint32_t count = _dyld_image_count();
    for (uint32_t i = count; i > 0; --i) {
        const char *imgName = _dyld_get_image_name(i - 1);
        if (!imgName) continue;
        if (strcmp(imgName, target) == 0 || strstr(imgName, execPath.lastPathComponent.UTF8String) != NULL) {
            const struct mach_header_64 *hdr = (const struct mach_header_64 *)_dyld_get_image_header(i - 1);
            if (!hdr || hdr->magic != MH_MAGIC_64) continue;
            if (outSlide) *outSlide = _dyld_get_image_vmaddr_slide(i - 1);
            if (outEntryOff) {
                *outEntryOff = 0;
                const uint8_t *cmdPtr = (const uint8_t *)hdr + sizeof(struct mach_header_64);
                for (uint32_t c = 0; c < hdr->ncmds; ++c) {
                    const struct load_command *lc = (const struct load_command *)cmdPtr;
                    if (lc->cmd == LC_MAIN) {
                        const struct entry_point_command *ep = (const struct entry_point_command *)cmdPtr;
                        *outEntryOff = ep->entryoff;
                        break;
                    }
                    cmdPtr += lc->cmdsize;
                }
            }
            return hdr;
        }
    }
    return NULL;
}

- (void)preloadBundledFrameworksInBundle:(NSString *)bundlePath {
    NSString *fwDir = [bundlePath stringByAppendingPathComponent:@"Contents/Frameworks"];
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray<NSString *> *items = [fm contentsOfDirectoryAtPath:fwDir error:nil];
    for (NSString *item in items) {
        NSString *full = [fwDir stringByAppendingPathComponent:item];
        NSString *binPath = nil;
        if ([item hasSuffix:@".dylib"]) {
            binPath = full;
        } else if ([item hasSuffix:@".framework"]) {
            NSString *name = [item stringByDeletingPathExtension];
            NSString *cand = [full stringByAppendingPathComponent:name];
            if ([fm fileExistsAtPath:cand]) binPath = cand;
        }
        if (binPath && dlopen(binPath.fileSystemRepresentation, RTLD_NOW | RTLD_GLOBAL) != NULL) {
            intptr_t libSlide = 0;
            const struct mach_header_64 *libHdr = [self findLoadedHeaderForPath:binPath outEntryOff:NULL outSlide:&libSlide];
            if (libHdr) {
                [MBPosixInterpose installHooksForLoadedImageHeader:libHdr slide:libSlide];
            }
        }
    }
}

- (void)launchGuest:(MBGuestLaunchRequest *)request
      outputHandler:(nullable MBConsoleOutputHandler)outputHandler
         completion:(void (^)(MBGuestLaunchResult *result))completion
{
    [self installRuntimeHooksIfNeeded];

    MBGuestLaunchResult *res = [[MBGuestLaunchResult alloc] init];
    if (!request.executablePath.length) {
        res.launched = NO;
        res.errorMessage = @"Missing guest executable path";
        if (completion) completion(res);
        return;
    }

    /* Switch active NSBundle & _NSGetExecutablePath context for macOS .app resources */
    [MBPosixInterpose setActiveGuestExecutablePath:request.executablePath];
    if (request.bundlePath.length > 0) {
        NSBundle *guestBundle = [NSBundle bundleWithPath:request.bundlePath];
        if (guestBundle) {
            self.activeGuestBundle = guestBundle;
            g_activeGuestBundle = guestBundle;
        }
        [self preloadBundledFrameworksInBundle:request.bundlePath];
    }

    /* Apply guest environment variables */
    NSMutableDictionary<NSString *, NSString *> *mergedEnv =
        [[[MBVirtualFS sharedFS] defaultGuestEnvironment] mutableCopy];
    if (request.environment) {
        [mergedEnv addEntriesFromDictionary:request.environment];
    }
    for (NSString *k in mergedEnv) {
        setenv(k.UTF8String, mergedEnv[k].UTF8String, 1);
    }

    /* dlopen the retargeted ARM64 MH_DYLIB guest image */
    void *handle = dlopen(request.executablePath.fileSystemRepresentation, RTLD_NOW | RTLD_GLOBAL);
    if (!handle) {
        const char *err = dlerror();
        res.launched = NO;
        res.errorMessage = [NSString stringWithFormat:@"dlopen failed: %s", err ? err : "unknown error"];
        [self deactivateCurrentGuest];
        if (completion) completion(res);
        return;
    }
    self.activeHandle = handle;

    /* Resolve guest Mach-O header, slide, and entry point; install fishhook POSIX/exit hooks */
    uint64_t discoveredEntry = 0;
    intptr_t guestSlide = 0;
    const struct mach_header_64 *hdr = [self findLoadedHeaderForPath:request.executablePath
                                                         outEntryOff:&discoveredEntry
                                                            outSlide:&guestSlide];
    if (hdr) {
        [MBPosixInterpose installHooksForLoadedImageHeader:hdr slide:guestSlide];
    }
    uint64_t finalOffset = (request.entryOffset > 0) ? request.entryOffset : discoveredEntry;

    mb_guest_main_fn entryFn = NULL;
    if (hdr && finalOffset > 0) {
        entryFn = (mb_guest_main_fn)((const uint8_t *)hdr + finalOffset);
    } else {
        entryFn = (mb_guest_main_fn)dlsym(handle, "main");
    }

    if (!entryFn) {
        res.launched = NO;
        res.errorMessage = @"Loaded Mach-O image has neither LC_MAIN entryoff nor exported _main symbol";
        [self deactivateCurrentGuest];
        if (completion) completion(res);
        return;
    }

    /* Prepare argc / argv / envp / apple arrays */
    NSMutableArray<NSString *> *fullArgs = [NSMutableArray arrayWithObject:request.executablePath];
    if (request.arguments.count > 0) {
        [fullArgs addObjectsFromArray:request.arguments];
    }

    int argc = (int)fullArgs.count;
    char **argv = (char **)calloc((size_t)argc + 1, sizeof(char *));
    for (int i = 0; i < argc; ++i) {
        argv[i] = strdup(fullArgs[(NSUInteger)i].UTF8String);
    }

    NSArray<NSString *> *envKeys = mergedEnv.allKeys;
    char **envp = (char **)calloc(envKeys.count + 1, sizeof(char *));
    for (NSUInteger i = 0; i < envKeys.count; ++i) {
        NSString *pair = [NSString stringWithFormat:@"%@=%@", envKeys[i], mergedEnv[envKeys[i]]];
        envp[i] = strdup(pair.UTF8String);
    }

    char **apple = (char **)calloc(2, sizeof(char *));
    apple[0] = strdup([[NSString stringWithFormat:@"executable_path=%@", request.executablePath] UTF8String]);

    void (^cleanupArrays)(void) = ^{
        for (int i = 0; i < argc; ++i) free(argv[i]);
        free(argv);
        for (NSUInteger i = 0; i < envKeys.count; ++i) free(envp[i]);
        free(envp);
        free(apple[0]);
        free(apple);
    };

    if (request.isGUIApp) {
        /* AppKit GUI apps run entry on main thread and attach NSWindows to active UIKit WindowScene */
        dispatch_async(dispatch_get_main_queue(), ^{
            int rc = entryFn(argc, argv, envp, apple);
            cleanupArrays();
            res.launched = YES;
            res.exitCode = rc;
            if (completion) completion(res);
        });
    } else {
        /* CLI apps run on worker queue with captured stdout/stderr + sigsetjmp exit trap */
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            MBProcessBridge *bridge = [MBProcessBridge sharedBridge];
            if (outputHandler) {
                [bridge beginConsoleCaptureWithHandler:outputHandler];
            }
            int rc = MBGuestRunWithExitTrap(entryFn, argc, argv, envp, apple);
            if (outputHandler) {
                [bridge endConsoleCapture];
            }
            cleanupArrays();
            res.launched = YES;
            res.exitCode = rc;
            dispatch_async(dispatch_get_main_queue(), ^{
                if (completion) completion(res);
            });
        });
    }
}

- (void)deactivateCurrentGuest {
    self.activeGuestBundle = nil;
    g_activeGuestBundle = nil;
    [MBPosixInterpose setActiveGuestExecutablePath:nil];
}

@end
