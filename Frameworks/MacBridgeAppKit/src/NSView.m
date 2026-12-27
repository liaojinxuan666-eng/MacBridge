#import "NSView.h"
#import "NSWindow.h"

/* Internal UIView subclass that invokes NSView.drawRect: in AppKit coordinate space */
@interface MBBridgeUIView : UIView
@property (nonatomic, weak) NSView *ownerNSView;
@end

@implementation MBBridgeUIView

- (void)drawRect:(CGRect)rect {
    NSView *owner = self.ownerNSView;
    if (!owner) return;
    CGContextRef ctx = UIGraphicsGetCurrentContext();
    if (!ctx) return;
    CGContextSaveGState(ctx);
    if (!owner.isFlipped) {
        /* Flip CoreGraphics context to match AppKit's bottom-left origin */
        CGContextTranslateCTM(ctx, 0.0, self.bounds.size.height);
        CGContextScaleCTM(ctx, 1.0, -1.0);
    }
    [owner drawRect:rect];
    CGContextRestoreGState(ctx);
}

- (void)layoutSubviews {
    [super layoutSubviews];
    NSView *owner = self.ownerNSView;
    if (!owner) return;
    [owner layout];
    for (NSView *sub in owner.subviews) {
        [sub mb_syncUIKitGeometry];
    }
}

@end

@interface NSView ()
@property (nonatomic, strong, readwrite) UIView *mb_uiView;
@property (nonatomic, weak, readwrite, nullable) NSView *superview;
@property (nonatomic, strong) NSMutableArray<NSView *> *mutableSubviews;
@property (nonatomic, assign) NSRect nsFrameStorage;
@end

@implementation NSView

- (instancetype)init {
    return [self initWithFrame:NSZeroRect];
}

- (instancetype)initWithFrame:(NSRect)frameRect {
    MBBridgeUIView *v = [[MBBridgeUIView alloc] initWithFrame:frameRect];
    v.backgroundColor = [UIColor clearColor];
    v.opaque = NO;
    v.ownerNSView = self;
    return [self mb_initWithUIView:v frame:frameRect];
}

- (instancetype)mb_initWithUIView:(UIView *)uiView frame:(NSRect)frameRect {
    self = [super init];
    if (self) {
        _mb_uiView = uiView;
        _nsFrameStorage = frameRect;
        _mutableSubviews = [NSMutableArray array];
        _wantsLayer = YES;
        _mb_uiView.frame = frameRect;
    }
    return self;
}

- (BOOL)isFlipped {
    return NO;
}

- (NSRect)frame {
    return _nsFrameStorage;
}

- (void)setFrame:(NSRect)frame {
    _nsFrameStorage = frame;
    [self mb_syncUIKitGeometry];
    for (NSView *sub in self.mutableSubviews) {
        [sub mb_syncUIKitGeometry];
    }
}

- (void)mb_syncUIKitGeometry {
    if (!self.mb_uiView.translatesAutoresizingMaskIntoConstraints) {
        /* Auto Layout drives the underlying UIView frame */
        return;
    }
    CGRect uiRect = _nsFrameStorage;
    NSView *parent = self.superview;
    if (parent && !parent.isFlipped) {
        CGFloat parentH = parent.mb_uiView.bounds.size.height;
        if (parentH > 0.0) {
            uiRect.origin.y = parentH - _nsFrameStorage.origin.y - _nsFrameStorage.size.height;
        }
    }
    self.mb_uiView.frame = uiRect;
}

- (NSRect)bounds {
    return self.mb_uiView.bounds;
}

- (void)setBounds:(NSRect)bounds {
    self.mb_uiView.bounds = bounds;
}

- (NSArray<NSView *> *)subviews {
    return [self.mutableSubviews copy];
}

- (void)addSubview:(NSView *)view {
    if (!view) return;
    if (view.superview) {
        [view removeFromSuperview];
    }
    view.superview = self;
    view.nextResponder = self;
    view.window = self.window;
    [self.mutableSubviews addObject:view];
    [self.mb_uiView addSubview:view.mb_uiView];
    [view mb_syncUIKitGeometry];
}

- (void)removeFromSuperview {
    if (!self.superview) return;
    [self.superview.mutableSubviews removeObject:self];
    [self.mb_uiView removeFromSuperview];
    self.superview = nil;
    self.nextResponder = nil;
    self.window = nil;
}

- (void)setAutoresizingMask:(NSAutoresizingMaskOptions)mask {
    _autoresizingMask = mask;
    UIViewAutoresizing uiMask = UIViewAutoresizingNone;
    if (mask & NSViewMinXMargin)    uiMask |= UIViewAutoresizingFlexibleLeftMargin;
    if (mask & NSViewWidthSizable)  uiMask |= UIViewAutoresizingFlexibleWidth;
    if (mask & NSViewMaxXMargin)    uiMask |= UIViewAutoresizingFlexibleRightMargin;
    /* Note vertical flip between AppKit bottom-left and UIKit top-left */
    if (mask & NSViewMinYMargin)    uiMask |= UIViewAutoresizingFlexibleBottomMargin;
    if (mask & NSViewHeightSizable) uiMask |= UIViewAutoresizingFlexibleHeight;
    if (mask & NSViewMaxYMargin)    uiMask |= UIViewAutoresizingFlexibleTopMargin;
    self.mb_uiView.autoresizingMask = uiMask;
}

- (BOOL)translatesAutoresizingMaskIntoConstraints {
    return self.mb_uiView.translatesAutoresizingMaskIntoConstraints;
}

- (void)setTranslatesAutoresizingMaskIntoConstraints:(BOOL)flag {
    self.mb_uiView.translatesAutoresizingMaskIntoConstraints = flag;
}

- (BOOL)isHidden { return self.mb_uiView.hidden; }
- (void)setHidden:(BOOL)hidden { self.mb_uiView.hidden = hidden; }

- (CGFloat)alphaValue { return self.mb_uiView.alpha; }
- (void)setAlphaValue:(CGFloat)alphaValue { self.mb_uiView.alpha = alphaValue; }

- (CALayer *)layer { return self.mb_uiView.layer; }
- (void)setLayer:(CALayer *)layer { (void)layer; }

- (void)setNeedsDisplay:(BOOL)needsDisplay {
    _needsDisplay = needsDisplay;
    if (needsDisplay) [self.mb_uiView setNeedsDisplay];
}

- (void)setNeedsLayout:(BOOL)needsLayout {
    _needsLayout = needsLayout;
    if (needsLayout) [self.mb_uiView setNeedsLayout];
}

- (void)drawRect:(NSRect)dirtyRect {
    (void)dirtyRect;
}

- (void)layout {}

/* Auto Layout anchor forwarding */
- (NSLayoutXAxisAnchor *)leadingAnchor  { return self.mb_uiView.leadingAnchor; }
- (NSLayoutXAxisAnchor *)trailingAnchor { return self.mb_uiView.trailingAnchor; }
- (NSLayoutXAxisAnchor *)leftAnchor     { return self.mb_uiView.leftAnchor; }
- (NSLayoutXAxisAnchor *)rightAnchor    { return self.mb_uiView.rightAnchor; }
- (NSLayoutYAxisAnchor *)topAnchor      { return self.mb_uiView.topAnchor; }
- (NSLayoutYAxisAnchor *)bottomAnchor   { return self.mb_uiView.bottomAnchor; }
- (NSLayoutDimension *)widthAnchor      { return self.mb_uiView.widthAnchor; }
- (NSLayoutDimension *)heightAnchor     { return self.mb_uiView.heightAnchor; }
- (NSLayoutXAxisAnchor *)centerXAnchor  { return self.mb_uiView.centerXAnchor; }
- (NSLayoutYAxisAnchor *)centerYAnchor  { return self.mb_uiView.centerYAnchor; }

@end

/* ---------- NSViewController ---------- */

@interface NSViewController () {
    NSView *_view;
    BOOL _viewLoaded;
}
@end

@implementation NSViewController

- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil {
    (void)nibNameOrNil; (void)nibBundleOrNil;
    return [super init];
}

- (NSView *)view {
    if (!_viewLoaded) {
        [self loadView];
        _viewLoaded = YES;
        [self viewDidLoad];
    }
    return _view;
}

- (void)setView:(NSView *)view {
    _view = view;
    _viewLoaded = (view != nil);
}

- (void)loadView {
    if (!_view) {
        NSSize sz = (self.preferredContentSize.width > 0 && self.preferredContentSize.height > 0)
            ? self.preferredContentSize : NSMakeSize(480, 320);
        _view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, sz.width, sz.height)];
    }
}

- (void)viewDidLoad {}
- (void)viewWillAppear {}
- (void)viewDidAppear {}

@end

/* ---------- NSStackView ---------- */

@interface NSStackView ()
@property (nonatomic, strong) UIStackView *uiStack;
@property (nonatomic, strong) NSMutableArray<NSView *> *arrangedStorage;
@end

@implementation NSStackView

- (instancetype)initWithFrame:(NSRect)frameRect {
    UIStackView *sv = [[UIStackView alloc] initWithFrame:frameRect];
    sv.axis = UILayoutConstraintAxisHorizontal;
    sv.spacing = 8.0;
    sv.alignment = UIStackViewAlignmentFill;
    sv.distribution = UIStackViewDistributionFill;
    sv.layoutMarginsRelativeArrangement = YES;
    self = [super mb_initWithUIView:sv frame:frameRect];
    if (self) {
        _uiStack = sv;
        _arrangedStorage = [NSMutableArray array];
    }
    return self;
}

+ (instancetype)stackViewWithViews:(NSArray<NSView *> *)views {
    NSStackView *stack = [[NSStackView alloc] initWithFrame:NSZeroRect];
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    for (NSView *v in views) {
        [stack addArrangedSubview:v];
    }
    return stack;
}

- (BOOL)isFlipped { return YES; }

- (NSUserInterfaceLayoutOrientation)orientation {
    return (self.uiStack.axis == UILayoutConstraintAxisVertical)
        ? NSUserInterfaceLayoutOrientationVertical
        : NSUserInterfaceLayoutOrientationHorizontal;
}

- (void)setOrientation:(NSUserInterfaceLayoutOrientation)orientation {
    self.uiStack.axis = (orientation == NSUserInterfaceLayoutOrientationVertical)
        ? UILayoutConstraintAxisVertical
        : UILayoutConstraintAxisHorizontal;
}

- (CGFloat)spacing { return self.uiStack.spacing; }
- (void)setSpacing:(CGFloat)spacing { self.uiStack.spacing = spacing; }

- (UIEdgeInsets)edgeInsets { return self.uiStack.layoutMargins; }
- (void)setEdgeInsets:(UIEdgeInsets)edgeInsets { self.uiStack.layoutMargins = edgeInsets; }

- (NSArray<NSView *> *)arrangedSubviews { return [self.arrangedStorage copy]; }

- (void)addArrangedSubview:(NSView *)view {
    if (!view) return;
    [self.arrangedStorage addObject:view];
    [self.uiStack addArrangedSubview:view.mb_uiView];
}

- (void)removeArrangedSubview:(NSView *)view {
    if (!view) return;
    [self.arrangedStorage removeObject:view];
    [self.uiStack removeArrangedSubview:view.mb_uiView];
    [view.mb_uiView removeFromSuperview];
}

@end

/* ---------- NSClipView & NSScrollView ---------- */

@implementation NSClipView
- (void)setDocumentView:(NSView *)documentView {
    [_documentView removeFromSuperview];
    _documentView = documentView;
    if (documentView) [self addSubview:documentView];
}
@end

@interface NSScrollView ()
@property (nonatomic, strong) UIScrollView *uiScroll;
@property (nonatomic, strong, readwrite) NSClipView *contentView;
@end

@implementation NSScrollView

- (instancetype)initWithFrame:(NSRect)frameRect {
    UIScrollView *sc = [[UIScrollView alloc] initWithFrame:frameRect];
    sc.alwaysBounceVertical = YES;
    self = [super mb_initWithUIView:sc frame:frameRect];
    if (self) {
        _uiScroll = sc;
        _contentView = [[NSClipView alloc] initWithFrame:NSMakeRect(0, 0, frameRect.size.width, frameRect.size.height)];
        _hasVerticalScroller = YES;
    }
    return self;
}

- (NSView *)documentView { return self.contentView.documentView; }

- (void)setDocumentView:(NSView *)documentView {
    [self.contentView.documentView.mb_uiView removeFromSuperview];
    self.contentView.documentView = documentView;
    if (documentView) {
        [self.uiScroll addSubview:documentView.mb_uiView];
        self.uiScroll.contentSize = documentView.frame.size;
    }
}

- (void)setHasVerticalScroller:(BOOL)flag {
    _hasVerticalScroller = flag;
    self.uiScroll.showsVerticalScrollIndicator = flag;
}

- (void)setHasHorizontalScroller:(BOOL)flag {
    _hasHorizontalScroller = flag;
    self.uiScroll.showsHorizontalScrollIndicator = flag;
}

- (void)setBackgroundColor:(NSColor *)backgroundColor {
    _backgroundColor = backgroundColor;
    self.uiScroll.backgroundColor = backgroundColor.mb_uiColor;
}

@end

/* ---------- NSSplitView & NSBox ---------- */

@implementation NSSplitView

- (void)adjustSubviews {
    NSArray<NSView *> *subs = self.subviews;
    if (subs.count == 0) return;
    CGSize sz = self.mb_uiView.bounds.size;
    if (self.isVertical) {
        CGFloat w = sz.width / (CGFloat)subs.count;
        for (NSUInteger i = 0; i < subs.count; ++i) {
            subs[i].frame = NSMakeRect(w * (CGFloat)i, 0, w, sz.height);
        }
    } else {
        CGFloat h = sz.height / (CGFloat)subs.count;
        for (NSUInteger i = 0; i < subs.count; ++i) {
            subs[i].frame = NSMakeRect(0, h * (CGFloat)i, sz.width, h);
        }
    }
}

@end

@implementation NSBox

- (instancetype)initWithFrame:(NSRect)frameRect {
    self = [super initWithFrame:frameRect];
    if (self) {
        self.mb_uiView.layer.cornerRadius = 8.0;
        self.mb_uiView.layer.borderWidth = 1.0;
        self.mb_uiView.layer.borderColor = [UIColor separatorColor].CGColor;
        _contentView = [[NSView alloc] initWithFrame:NSMakeRect(8, 8, MAX(0, frameRect.size.width - 16), MAX(0, frameRect.size.height - 16))];
        [self addSubview:_contentView];
    }
    return self;
}

@end
