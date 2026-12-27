#import "MBVirtualFS.h"

@interface MBVirtualFS ()
@property (nonatomic, copy) NSString *macRootPath;
@end

@implementation MBVirtualFS

+ (instancetype)sharedFS {
    static MBVirtualFS *instance = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        instance = [[MBVirtualFS alloc] init];
    });
    return instance;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        NSArray<NSString *> *docs = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES);
        NSString *docsDir = docs.firstObject ?: NSTemporaryDirectory();
        _macRootPath = [docsDir stringByAppendingPathComponent:@"MacRoot"];
    }
    return self;
}

- (NSString *)homeDirectoryPath {
    return [self.macRootPath stringByAppendingPathComponent:@"Users/mobile"];
}

- (NSString *)applicationsDirectoryPath {
    return [self.macRootPath stringByAppendingPathComponent:@"Applications"];
}

- (NSString *)homebrewPrefixPath {
    return [self.macRootPath stringByAppendingPathComponent:@"opt/homebrew"];
}

- (NSString *)tmpDirectoryPath {
    return [self.macRootPath stringByAppendingPathComponent:@"tmp"];
}

- (BOOL)bootstrapFilesystem:(NSError * _Nullable * _Nullable)error {
    NSFileManager *fm = [NSFileManager defaultManager];
    NSArray<NSString *> *dirs = @[
        self.macRootPath,
        self.homeDirectoryPath,
        [self.homeDirectoryPath stringByAppendingPathComponent:@"Desktop"],
        [self.homeDirectoryPath stringByAppendingPathComponent:@"Documents"],
        [self.homeDirectoryPath stringByAppendingPathComponent:@"Downloads"],
        [self.homeDirectoryPath stringByAppendingPathComponent:@"Library/Application Support"],
        [self.homeDirectoryPath stringByAppendingPathComponent:@"Library/Preferences"],
        self.applicationsDirectoryPath,
        [self.homebrewPrefixPath stringByAppendingPathComponent:@"bin"],
        [self.homebrewPrefixPath stringByAppendingPathComponent:@"lib"],
        [self.homebrewPrefixPath stringByAppendingPathComponent:@"etc"],
        [self.macRootPath stringByAppendingPathComponent:@"usr/local/bin"],
        [self.macRootPath stringByAppendingPathComponent:@"usr/local/lib"],
        self.tmpDirectoryPath
    ];

    for (NSString *dir in dirs) {
        if (![fm fileExistsAtPath:dir]) {
            if (![fm createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:error]) {
                return NO;
            }
        }
    }

    /* Seed a helpful README inside ~/Desktop if absent */
    NSString *welcomePath = [self.homeDirectoryPath stringByAppendingPathComponent:@"Desktop/WelcomeToMacBridge.txt"];
    if (![fm fileExistsAtPath:welcomePath]) {
        NSString *msg = @"Welcome to MacBridge Virtual macOS Root!\n"
                         "Home: /Users/mobile\n"
                         "Apps: /Applications\n"
                         "Homebrew libs: /opt/homebrew/lib\n";
        [msg writeToFile:welcomePath atomically:YES encoding:NSUTF8StringEncoding error:nil];
    }

    return YES;
}

- (NSString *)resolveMacPathToSandbox:(NSString *)macPath {
    if (macPath.length == 0) {
        return self.homeDirectoryPath;
    }
    if ([macPath hasPrefix:self.macRootPath]) {
        return macPath;
    }
    if ([macPath isEqualToString:@"~"]) {
        return self.homeDirectoryPath;
    }
    if ([macPath hasPrefix:@"~/"]) {
        return [self.homeDirectoryPath stringByAppendingPathComponent:[macPath substringFromIndex:2]];
    }
    NSArray<NSString *> *virtualRoots = @[
        @"/Users/",
        @"/Applications",
        @"/opt/homebrew",
        @"/usr/local",
        @"/tmp",
        @"/var/tmp",
        @"/Library"
    ];
    for (NSString *prefix in virtualRoots) {
        if ([macPath hasPrefix:prefix]) {
            NSString *rel = [macPath hasPrefix:@"/"] ? [macPath substringFromIndex:1] : macPath;
            return [self.macRootPath stringByAppendingPathComponent:rel];
        }
    }
    return macPath;
}

- (NSString *)displayPathForSandboxPath:(NSString *)sandboxPath {
    if ([sandboxPath hasPrefix:self.homeDirectoryPath]) {
        NSString *tail = [sandboxPath substringFromIndex:self.homeDirectoryPath.length];
        return tail.length == 0 ? @"~" : [@"~" stringByAppendingString:tail];
    }
    if ([sandboxPath hasPrefix:self.macRootPath]) {
        NSString *tail = [sandboxPath substringFromIndex:self.macRootPath.length];
        return tail.length == 0 ? @"/" : tail;
    }
    return sandboxPath;
}

- (NSDictionary<NSString *, NSString *> *)defaultGuestEnvironment {
    NSString *pathEnv = [NSString stringWithFormat:@"%@/bin:%@/usr/local/bin:/usr/bin:/bin",
                         self.homebrewPrefixPath, self.macRootPath];
    return @{
        @"HOME": self.homeDirectoryPath,
        @"USER": @"mobile",
        @"LOGNAME": @"mobile",
        @"TMPDIR": self.tmpDirectoryPath,
        @"SHELL": @"/bin/zsh",
        @"TERM": @"xterm-256color",
        @"LANG": @"en_US.UTF-8",
        @"PATH": pathEnv,
        @"MACBRIDGE_ACTIVE": @"1",
        @"MACBRIDGE_ROOT": self.macRootPath,
        @"DYLD_FALLBACK_LIBRARY_PATH": [self.homebrewPrefixPath stringByAppendingPathComponent:@"lib"]
    };
}

@end
