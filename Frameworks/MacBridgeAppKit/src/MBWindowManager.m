#import "MBWindowManager.h"
#import "NSApplication.h"

@interface MBWindowManager ()
@property (nonatomic, strong) NSMutableArray<NSWindow *> *windowsStorage;
@property (nonatomic, weak, readwrite, nullable) NSWindow *activeWindow;
@end

@implementation MBWindowManager

+ (instancetype)sharedManager {
    static MBWindowManager *mgr = nil;
    static dispatch_once_t onceToken;
    dispatch_once(&onceToken, ^{
        mgr = [[MBWindowManager alloc] init];
    });
    return mgr;
}

- (instancetype)init {
    self = [super init];
    if (self) {
        _windowsStorage = [NSMutableArray array];
    }
    return self;
}

- (NSArray<NSWindow *> *)managedWindows {
    return [self.windowsStorage copy];
}

- (void)setDesktopCanvasView:(UIView *)desktopCanvasView {
    _desktopCanvasView = desktopCanvasView;
    /* Re-attach any already-created windows when the SwiftUI desktop canvas mounts */
    for (NSWindow *win in self.windowsStorage) {
        if (win.mb_chromeContainerView.superview != desktopCanvasView) {
            [desktopCanvasView addSubview:win.mb_chromeContainerView];
            [self clampWindowFrameToCanvas:win];
        }
    }
}

- (void)clampWindowFrameToCanvas:(NSWindow *)window {
    UIView *canvas = self.desktopCanvasView;
    if (!canvas || canvas.bounds.size.width <= 1.0 || canvas.bounds.size.height <= 1.0) return;

    CGRect f = window.mb_chromeContainerView.frame;
    CGFloat maxW = MAX(260.0, canvas.bounds.size.width - 16.0);
    CGFloat maxH = MAX(220.0, canvas.bounds.size.height - 16.0);
    if (f.size.width > maxW) f.size.width = maxW;
    if (f.size.height > maxH) f.size.height = maxH;
    if (f.origin.x < 8.0 || f.origin.x + f.size.width > canvas.bounds.size.width - 8.0) {
        f.origin.x = MAX(8.0, (canvas.bounds.size.width - f.size.width) / 2.0);
    }
    if (f.origin.y < 8.0 || f.origin.y + f.size.height > canvas.bounds.size.height - 8.0) {
        f.origin.y = MAX(8.0, (canvas.bounds.size.height - f.size.height) / 2.0);
    }
    window.mb_chromeContainerView.frame = f;
    [window mb_updateFrameFromChrome:f];
}

- (void)attachWindow:(NSWindow *)window {
    if (!window) return;
    if (![self.windowsStorage containsObject:window]) {
        [self.windowsStorage addObject:window];
    }
    if (self.desktopCanvasView && window.mb_chromeContainerView.superview != self.desktopCanvasView) {
        [self.desktopCanvasView addSubview:window.mb_chromeContainerView];
        [self clampWindowFrameToCanvas:window];
    }
    [self bringWindowToFront:window];
}

- (void)detachWindow:(NSWindow *)window {
    if (!window) return;
    [window.mb_chromeContainerView removeFromSuperview];
    [self.windowsStorage removeObject:window];
    if (self.activeWindow == window) {
        self.activeWindow = self.windowsStorage.lastObject;
        [[NSApplication sharedApplication] mb_setKeyWindow:self.activeWindow];
    }
    [self notifyObserver];
}

- (void)bringWindowToFront:(NSWindow *)window {
    if (!window) return;
    if (window.mb_chromeContainerView.superview) {
        [window.mb_chromeContainerView.superview bringSubviewToFront:window.mb_chromeContainerView];
    }
    [self.windowsStorage removeObject:window];
    [self.windowsStorage addObject:window];
    self.activeWindow = window;
    [[NSApplication sharedApplication] mb_setKeyWindow:window];
    [self notifyObserver];
}

- (void)notifyMenuChanged:(nullable NSMenu *)menu {
    if ([self.observer respondsToSelector:@selector(windowManagerDidUpdateMainMenu:)]) {
        dispatch_async(dispatch_get_main_queue(), ^{
            [self.observer windowManagerDidUpdateMainMenu:menu];
        });
    }
}

- (void)closeAllWindows {
    NSArray<NSWindow *> *snapshot = [self.windowsStorage copy];
    for (NSWindow *win in snapshot) {
        [win close];
    }
}

- (void)notifyObserver {
    if ([self.observer respondsToSelector:@selector(windowManagerDidUpdateWindows:activeWindow:)]) {
        NSArray<NSWindow *> *copy = [self.windowsStorage copy];
        NSWindow *active = self.activeWindow;
        dispatch_async(dispatch_get_main_queue(), ^{
            [self.observer windowManagerDidUpdateWindows:copy activeWindow:active];
        });
    }
}

@end
