#import "NSWindow.h"
#import "NSToolbar.h"
#import "NSApplication.h"
#import "MBWindowManager.h"

static const CGFloat kMBTitleBarHeight = 34.0;
static const CGFloat kMBToolbarHeight  = 40.0;

@interface NSWindow ()
@property (nonatomic, assign, readwrite) NSRect frame;
@property (nonatomic, assign, readwrite, getter=isVisible) BOOL visible;
@property (nonatomic, assign, readwrite, getter=isKeyWindow) BOOL keyWindow;
@property (nonatomic, assign, readwrite, getter=isMiniaturized) BOOL miniaturized;
@property (nonatomic, strong, readwrite) UIView *mb_chromeContainerView;
@property (nonatomic, strong) UIView *titleBarView;
@property (nonatomic, strong) UILabel *titleLabel;
@property (nonatomic, strong, nullable) UIView *toolbarStripView;
@property (nonatomic, strong) UIView *contentHostView;
@property (nonatomic, assign) CGRect savedNormalFrame;
@property (nonatomic, assign) BOOL zoomed;
@end

@implementation NSWindow

- (instancetype)initWithContentRect:(NSRect)contentRect
                          styleMask:(NSWindowStyleMask)style
                            backing:(NSBackingStoreType)backingStoreType
                              defer:(BOOL)flag
{
    (void)backingStoreType; (void)flag;
    self = [super init];
    if (self) {
        _styleMask = style;
        _title = @"Window";
        _releasedWhenClosed = YES;

        BOOL hasTitleBar = (style & NSWindowStyleMaskTitled) != 0;
        CGFloat tbH = hasTitleBar ? kMBTitleBarHeight : 0.0;
        CGFloat w = MAX(220.0, contentRect.size.width);
        CGFloat h = MAX(140.0, contentRect.size.height + tbH);
        _frame = NSMakeRect(MAX(16.0, contentRect.origin.x), MAX(16.0, contentRect.origin.y), w, h);

        /* Root floating chrome container */
        UIView *chrome = [[UIView alloc] initWithFrame:_frame];
        chrome.backgroundColor = [UIColor secondarySystemBackgroundColor];
        chrome.layer.cornerRadius = 12.0;
        chrome.layer.borderWidth = 0.5;
        chrome.layer.borderColor = [UIColor separatorColor].CGColor;
        chrome.layer.shadowColor = [UIColor blackColor].CGColor;
        chrome.layer.shadowOpacity = 0.28f;
        chrome.layer.shadowRadius = 14.0;
        chrome.layer.shadowOffset = CGSizeMake(0, 6);
        _mb_chromeContainerView = chrome;

        /* Tap anywhere on window brings it to front */
        UITapGestureRecognizer *focusTap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(mb_focusTapped)];
        focusTap.cancelsTouchesInView = NO;
        [chrome addGestureRecognizer:focusTap];

        /* Title bar with macOS traffic lights */
        if (hasTitleBar) {
            UIView *tb = [[UIView alloc] initWithFrame:CGRectMake(0, 0, w, tbH)];
            tb.autoresizingMask = UIViewAutoresizingFlexibleWidth;
            tb.backgroundColor = [UIColor tertiarySystemBackgroundColor];
            tb.layer.cornerRadius = 12.0;
            tb.layer.maskedCorners = kCALayerMinXMinYCorner | kCALayerMaxXMinYCorner;
            _titleBarView = tb;

            UIView *sep = [[UIView alloc] initWithFrame:CGRectMake(0, tbH - 0.5, w, 0.5)];
            sep.autoresizingMask = UIViewAutoresizingFlexibleWidth;
            sep.backgroundColor = [UIColor separatorColor];
            [tb addSubview:sep];

            /* Traffic light buttons: Red (Close), Yellow (Minimize), Green (Zoom) */
            NSArray<UIColor *> *colors = @[
                [UIColor colorWithRed:1.0 green:0.37 blue:0.34 alpha:1.0],
                [UIColor colorWithRed:1.0 green:0.74 blue:0.18 alpha:1.0],
                [UIColor colorWithRed:0.16 green:0.78 blue:0.25 alpha:1.0]
            ];
            SEL selectors[3] = { @selector(performClose:), @selector(miniaturize:), @selector(zoom:) };
            for (NSUInteger i = 0; i < 3; ++i) {
                UIButton *dot = [UIButton buttonWithType:UIButtonTypeCustom];
                dot.frame = CGRectMake(12.0 + (CGFloat)i * 20.0, (tbH - 12.0) / 2.0, 12.0, 12.0);
                dot.backgroundColor = colors[i];
                dot.layer.cornerRadius = 6.0;
                [dot addTarget:self action:selectors[i] forControlEvents:UIControlEventTouchUpInside];
                [tb addSubview:dot];
            }

            UILabel *lbl = [[UILabel alloc] initWithFrame:CGRectMake(76.0, 0, MAX(40.0, w - 152.0), tbH)];
            lbl.autoresizingMask = UIViewAutoresizingFlexibleWidth;
            lbl.textAlignment = NSTextAlignmentCenter;
            lbl.font = [UIFont systemFontOfSize:13.0 weight:UIFontWeightSemibold];
            lbl.textColor = [UIColor labelColor];
            lbl.text = _title;
            _titleLabel = lbl;
            [tb addSubview:lbl];

            UIPanGestureRecognizer *drag = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(mb_handleTitleDrag:)];
            [tb addGestureRecognizer:drag];
            [chrome addSubview:tb];
        }

        /* Content container host */
        UIView *host = [[UIView alloc] initWithFrame:CGRectMake(0, tbH, w, h - tbH)];
        host.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        host.clipsToBounds = YES;
        host.layer.cornerRadius = 12.0;
        host.layer.maskedCorners = hasTitleBar
            ? (kCALayerMinXMaxYCorner | kCALayerMaxXMaxYCorner)
            : (kCALayerMinXMinYCorner | kCALayerMaxXMinYCorner | kCALayerMinXMaxYCorner | kCALayerMaxXMaxYCorner);
        _contentHostView = host;
        [chrome addSubview:host];

        /* Bottom-right resize grip when resizable */
        if ((style & NSWindowStyleMaskResizable) != 0) {
            UIView *grip = [[UIView alloc] initWithFrame:CGRectMake(w - 22.0, h - 22.0, 22.0, 22.0)];
            grip.autoresizingMask = UIViewAutoresizingFlexibleLeftMargin | UIViewAutoresizingFlexibleTopMargin;
            grip.backgroundColor = [UIColor clearColor];
            UIPanGestureRecognizer *resizePan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(mb_handleResizePan:)];
            [grip addGestureRecognizer:resizePan];
            [chrome addSubview:grip];
        }

        NSView *defaultContent = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, w, h - tbH)];
        self.contentView = defaultContent;
        [[NSApplication sharedApplication] mb_registerWindow:self];
    }
    return self;
}

- (void)setTitle:(NSString *)title {
    _title = [title copy] ?: @"";
    self.titleLabel.text = _title;
}

- (void)setToolbar:(NSToolbar *)toolbar {
    _toolbar = toolbar;
    [self.toolbarStripView removeFromSuperview];
    self.toolbarStripView = nil;

    BOOL hasTitleBar = (self.styleMask & NSWindowStyleMaskTitled) != 0;
    CGFloat tbH = hasTitleBar ? kMBTitleBarHeight : 0.0;
    CGFloat w = self.mb_chromeContainerView.bounds.size.width;
    CGFloat h = self.mb_chromeContainerView.bounds.size.height;

    if (toolbar && toolbar.visible) {
        UIView *strip = [toolbar mb_buildToolbarStripViewWithWidth:w];
        strip.frame = CGRectMake(0, tbH, w, kMBToolbarHeight);
        [self.mb_chromeContainerView addSubview:strip];
        self.toolbarStripView = strip;
        self.contentHostView.frame = CGRectMake(0, tbH + kMBToolbarHeight, w, MAX(40.0, h - tbH - kMBToolbarHeight));
    } else {
        self.contentHostView.frame = CGRectMake(0, tbH, w, MAX(40.0, h - tbH));
    }
    if (self.contentView) {
        self.contentView.mb_uiView.frame = self.contentHostView.bounds;
    }
}

- (void)setContentView:(NSView *)contentView {
    if (_contentView == contentView) return;
    [_contentView.mb_uiView removeFromSuperview];
    _contentView = contentView;
    if (contentView) {
        contentView.window = self;
        contentView.nextResponder = self;
        contentView.mb_uiView.frame = self.contentHostView.bounds;
        contentView.mb_uiView.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
        [self.contentHostView addSubview:contentView.mb_uiView];
    }
}

- (void)setContentViewController:(NSViewController *)contentViewController {
    _contentViewController = contentViewController;
    if (contentViewController) {
        self.contentView = contentViewController.view;
        if (contentViewController.title.length > 0) {
            self.title = contentViewController.title;
        }
    }
}

- (void)setBackgroundColor:(NSColor *)backgroundColor {
    _backgroundColor = backgroundColor;
    self.mb_chromeContainerView.backgroundColor = backgroundColor.mb_uiColor;
}

- (void)setFrame:(NSRect)frameRect display:(BOOL)flag {
    (void)flag;
    self.frame = frameRect;
    self.mb_chromeContainerView.frame = frameRect;
    [self.contentView mb_syncUIKitGeometry];
}

- (void)setContentSize:(NSSize)size {
    CGFloat tbH = (self.styleMask & NSWindowStyleMaskTitled) ? kMBTitleBarHeight : 0.0;
    NSRect f = self.frame;
    f.size = NSMakeSize(size.width, size.height + tbH);
    [self setFrame:f display:YES];
}

- (void)center {
    UIView *canvas = [MBWindowManager sharedManager].desktopCanvasView;
    CGRect bounds = canvas ? canvas.bounds : [UIScreen mainScreen].bounds;
    NSRect f = self.frame;
    f.origin.x = MAX(8.0, (bounds.size.width - f.size.width) / 2.0);
    f.origin.y = MAX(8.0, (bounds.size.height - f.size.height) / 2.0);
    [self setFrame:f display:YES];
}

- (void)makeKeyAndOrderFront:(nullable id)sender {
    (void)sender;
    self.visible = YES;
    self.miniaturized = NO;
    self.mb_chromeContainerView.hidden = NO;
    [[MBWindowManager sharedManager] attachWindow:self];
    self.keyWindow = YES;
    NSNotification *note = [NSNotification notificationWithName:NSWindowDidBecomeKeyNotification object:self];
    if ([self.delegate respondsToSelector:@selector(windowDidBecomeKey:)]) {
        [self.delegate windowDidBecomeKey:note];
    }
    [[NSNotificationCenter defaultCenter] postNotification:note];
}

- (void)orderFront:(nullable id)sender {
    [self makeKeyAndOrderFront:sender];
}

- (void)orderOut:(nullable id)sender {
    (void)sender;
    self.visible = NO;
    self.mb_chromeContainerView.hidden = YES;
}

- (void)performClose:(nullable id)sender {
    (void)sender;
    if ([self.delegate respondsToSelector:@selector(windowShouldClose:)]) {
        if (![self.delegate windowShouldClose:self]) return;
    }
    [self close];
}

- (void)close {
    NSNotification *note = [NSNotification notificationWithName:NSWindowWillCloseNotification object:self];
    if ([self.delegate respondsToSelector:@selector(windowWillClose:)]) {
        [self.delegate windowWillClose:note];
    }
    [[NSNotificationCenter defaultCenter] postNotification:note];

    self.visible = NO;
    self.keyWindow = NO;
    [[MBWindowManager sharedManager] detachWindow:self];
    [[NSApplication sharedApplication] mb_unregisterWindow:self];
}

- (void)miniaturize:(nullable id)sender {
    (void)sender;
    self.miniaturized = YES;
    self.mb_chromeContainerView.hidden = YES;
}

- (void)deminiaturize:(nullable id)sender {
    (void)sender;
    self.miniaturized = NO;
    self.mb_chromeContainerView.hidden = NO;
    [[MBWindowManager sharedManager] bringWindowToFront:self];
}

- (void)zoom:(nullable id)sender {
    (void)sender;
    UIView *canvas = [MBWindowManager sharedManager].desktopCanvasView;
    if (!canvas) return;
    if (!self.zoomed) {
        self.savedNormalFrame = self.mb_chromeContainerView.frame;
        CGRect target = CGRectInset(canvas.bounds, 10.0, 10.0);
        [self setFrame:target display:YES];
        self.zoomed = YES;
    } else {
        [self setFrame:self.savedNormalFrame display:YES];
        self.zoomed = NO;
    }
}

- (void)mb_focusTapped {
    [[MBWindowManager sharedManager] bringWindowToFront:self];
}

- (void)mb_handleTitleDrag:(UIPanGestureRecognizer *)pan {
    UIView *superview = self.mb_chromeContainerView.superview;
    if (!superview) return;
    if (pan.state == UIGestureRecognizerStateBegan) {
        [[MBWindowManager sharedManager] bringWindowToFront:self];
    }
    CGPoint delta = [pan translationInView:superview];
    CGRect f = self.mb_chromeContainerView.frame;
    f.origin.x += delta.x;
    f.origin.y = MAX(0.0, f.origin.y + delta.y);
    self.mb_chromeContainerView.frame = f;
    self.frame = f;
    [pan setTranslation:CGPointZero inView:superview];
}

- (void)mb_handleResizePan:(UIPanGestureRecognizer *)pan {
    UIView *superview = self.mb_chromeContainerView.superview;
    if (!superview) return;
    CGPoint delta = [pan translationInView:superview];
    CGRect f = self.mb_chromeContainerView.frame;
    f.size.width = MAX(240.0, f.size.width + delta.x);
    f.size.height = MAX(180.0, f.size.height + delta.y);
    self.mb_chromeContainerView.frame = f;
    self.frame = f;
    [pan setTranslation:CGPointZero inView:superview];

    NSNotification *note = [NSNotification notificationWithName:NSWindowDidResizeNotification object:self];
    if ([self.delegate respondsToSelector:@selector(windowDidResize:)]) {
        [self.delegate windowDidResize:note];
    }
    [[NSNotificationCenter defaultCenter] postNotification:note];
}

- (void)mb_updateFrameFromChrome:(CGRect)chromeFrame {
    self.frame = chromeFrame;
}

@end

@implementation NSPanel
@end

@implementation NSWindowController

- (instancetype)initWithWindow:(nullable NSWindow *)window {
    self = [super init];
    if (self) {
        _window = window;
    }
    return self;
}

- (void)showWindow:(nullable id)sender {
    [self.window makeKeyAndOrderFront:sender];
}

- (void)close {
    [self.window close];
}

@end
