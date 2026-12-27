#import "NSApplication.h"
#import "MBWindowManager.h"
#import "NSNib.h"

NSApplication *NSApp = nil;

@interface NSApplication ()
@property (nonatomic, strong) NSMutableArray<NSWindow *> *windowStorage;
@property (nonatomic, weak, readwrite, nullable) NSWindow *keyWindow;
@property (nonatomic, weak, readwrite, nullable) NSWindow *mainWindow;
@property (nonatomic, assign, readwrite, getter=isRunning) BOOL running;
@property (nonatomic, assign) BOOL inModalLoop;
@property (nonatomic, assign) NSModalResponse modalCode;
@end

@implementation NSApplication

+ (NSApplication *)sharedApplication {
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        NSApp = [[NSApplication alloc] init];
    });
    return NSApp;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _windowStorage = [NSMutableArray array];
    }
    return self;
}

- (NSArray<NSWindow *> *)windows {
    return [self.windowStorage copy];
}

- (void)setMainMenu:(NSMenu *)mainMenu {
    _mainMenu = mainMenu;
    [[MBWindowManager sharedManager] notifyMenuChanged:mainMenu];
}

- (BOOL)setActivationPolicy:(NSApplicationActivationPolicy)activationPolicy {
    (void)activationPolicy;
    return YES;
}

- (void)activateIgnoringOtherApps:(BOOL)flag {
    (void)flag;
}

- (void)run {
    /*
     * On iOS, UIApplicationMain already owns the main CFRunLoop.
     * Instead of blocking or recursively starting another UIApplicationMain,
     * we transition NSApplication to running state and fire delegate launch callbacks.
     */
    if (self.running) return;
    self.running = YES;

    NSNotification *willNote = [NSNotification notificationWithName:@"NSApplicationWillFinishLaunchingNotification" object:self];
    if ([self.delegate respondsToSelector:@selector(applicationWillFinishLaunching:)]) {
        [self.delegate applicationWillFinishLaunching:willNote];
    }

    NSNotification *didNote = [NSNotification notificationWithName:NSApplicationDidFinishLaunchingNotification object:self];
    if ([self.delegate respondsToSelector:@selector(applicationDidFinishLaunching:)]) {
        [self.delegate applicationDidFinishLaunching:didNote];
    }
    [[NSNotificationCenter defaultCenter] postNotification:didNote];
}

- (void)terminate:(nullable id)sender {
    (void)sender;
    if ([self.delegate respondsToSelector:@selector(applicationShouldTerminate:)]) {
        if ([self.delegate applicationShouldTerminate:self] == NSTerminateCancel) {
            return;
        }
    }
    NSNotification *note = [NSNotification notificationWithName:NSApplicationWillTerminateNotification object:self];
    if ([self.delegate respondsToSelector:@selector(applicationWillTerminate:)]) {
        [self.delegate applicationWillTerminate:note];
    }
    [[NSNotificationCenter defaultCenter] postNotification:note];
    [self mb_resetForNextGuest];
}

- (BOOL)sendAction:(SEL)action to:(nullable id)target from:(nullable id)sender {
    if (!action) return NO;
    if (target != nil) {
        if ([target respondsToSelector:action]) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warc-performSelector-leaks"
            [target performSelector:action withObject:sender];
#pragma clang diagnostic pop
            return YES;
        }
        return NO;
    }

    /* Nil-targeted action walks responder chain: keyWindow -> mainWindow -> NSApp -> delegate */
    if (self.keyWindow && [self.keyWindow tryToPerform:action with:sender]) return YES;
    if (self.mainWindow && self.mainWindow != self.keyWindow && [self.mainWindow tryToPerform:action with:sender]) return YES;
    if ([self tryToPerform:action with:sender]) return YES;
    if (self.delegate && [self.delegate respondsToSelector:action]) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warc-performSelector-leaks"
        [(id)self.delegate performSelector:action withObject:sender];
#pragma clang diagnostic pop
        return YES;
    }
    return NO;
}

- (NSModalResponse)runModalForWindow:(NSWindow *)window {
    [window makeKeyAndOrderFront:self];
    self.inModalLoop = YES;
    self.modalCode = NSModalResponseCancel;
    while (self.inModalLoop) {
        [[NSRunLoop currentRunLoop] runMode:NSDefaultRunLoopMode beforeDate:[NSDate dateWithTimeIntervalSinceNow:0.05]];
    }
    [window orderOut:self];
    return self.modalCode;
}

- (void)stopModal {
    [self stopModalWithCode:NSModalResponseOK];
}

- (void)stopModalWithCode:(NSModalResponse)returnCode {
    self.modalCode = returnCode;
    self.inModalLoop = NO;
}

- (void)mb_registerWindow:(NSWindow *)window {
    if (window && ![self.windowStorage containsObject:window]) {
        [self.windowStorage addObject:window];
    }
}

- (void)mb_unregisterWindow:(NSWindow *)window {
    [self.windowStorage removeObject:window];
    if (self.windowStorage.count == 0 &&
        [self.delegate respondsToSelector:@selector(applicationShouldTerminateAfterLastWindowClosed:)] &&
        [self.delegate applicationShouldTerminateAfterLastWindowClosed:self]) {
        [self terminate:self];
    }
}

- (void)mb_setKeyWindow:(nullable NSWindow *)window {
    self.keyWindow = window;
    self.mainWindow = window;
}

- (void)mb_resetForNextGuest {
    self.running = NO;
    self.inModalLoop = NO;
    [[MBWindowManager sharedManager] closeAllWindows];
    [self.windowStorage removeAllObjects];
    self.mainMenu = nil;
    self.delegate = nil;
}

@end

int NSApplicationMain(int argc, const char * _Nonnull const * _Nonnull argv) {
    (void)argc; (void)argv;
    @autoreleasepool {
        NSDictionary *info = [[NSBundle mainBundle] infoDictionary];
        NSString *principalClassName = info[@"NSPrincipalClass"];
        Class appClass = principalClassName.length > 0 ? NSClassFromString(principalClassName) : nil;
        if (!appClass || ![appClass respondsToSelector:@selector(sharedApplication)]) {
            appClass = [NSApplication class];
        }
        NSApplication *app = [appClass sharedApplication];
        NSApp = app;

        /* Load NSMainNibFile from macOS bundle Info.plist if present */
        NSString *mainNib = info[@"NSMainNibFile"];
        if (mainNib.length > 0) {
            [MBNibLoader loadMainNibNamed:mainNib fromBundle:[NSBundle mainBundle] owner:app];
        }

        /* If Info.plist specifies a custom MacBridge delegate class, instantiate it */
        NSString *delegateName = info[@"MBAppDelegateClass"];
        if (delegateName.length > 0 && !app.delegate) {
            Class delCls = NSClassFromString(delegateName);
            if (delCls) {
                id del = [[delCls alloc] init];
                app.delegate = del;
            }
        }
        [app run];
    }
    return 0;
}
