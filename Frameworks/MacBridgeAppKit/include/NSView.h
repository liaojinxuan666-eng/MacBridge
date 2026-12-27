#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import "NSResponder.h"
#import "NSAppearance.h"

NS_ASSUME_NONNULL_BEGIN

@class NSWindow;

@interface NSView : NSResponder

/// Underlying UIKit view rendering this NSView.
@property (nonatomic, strong, readonly) UIView *mb_uiView;

@property (nonatomic, assign) NSRect frame;
@property (nonatomic, assign) NSRect bounds;
@property (nonatomic, weak, readonly, nullable) NSView *superview;
@property (nonatomic, weak, nullable) NSWindow *window;
@property (nonatomic, readonly) NSArray<NSView *> *subviews;
@property (nonatomic, assign) NSAutoresizingMaskOptions autoresizingMask;
@property (nonatomic, assign) BOOL translatesAutoresizingMaskIntoConstraints;
@property (nonatomic, assign, getter=isHidden) BOOL hidden;
@property (nonatomic, assign) CGFloat alphaValue;
@property (nonatomic, assign) BOOL wantsLayer;
@property (nonatomic, strong, nullable) CALayer *layer;
@property (nonatomic, assign) BOOL needsDisplay;
@property (nonatomic, assign) BOOL needsLayout;
@property (nonatomic, readonly, getter=isFlipped) BOOL flipped;

/* Auto Layout anchors forwarded to underlying UIView */
@property (nonatomic, readonly) NSLayoutXAxisAnchor *leadingAnchor;
@property (nonatomic, readonly) NSLayoutXAxisAnchor *trailingAnchor;
@property (nonatomic, readonly) NSLayoutXAxisAnchor *leftAnchor;
@property (nonatomic, readonly) NSLayoutXAxisAnchor *rightAnchor;
@property (nonatomic, readonly) NSLayoutYAxisAnchor *topAnchor;
@property (nonatomic, readonly) NSLayoutYAxisAnchor *bottomAnchor;
@property (nonatomic, readonly) NSLayoutDimension *widthAnchor;
@property (nonatomic, readonly) NSLayoutDimension *heightAnchor;
@property (nonatomic, readonly) NSLayoutXAxisAnchor *centerXAnchor;
@property (nonatomic, readonly) NSLayoutYAxisAnchor *centerYAnchor;

- (instancetype)initWithFrame:(NSRect)frameRect;
- (instancetype)mb_initWithUIView:(UIView *)uiView frame:(NSRect)frameRect NS_METHOD_FAMILY(init);

- (void)addSubview:(NSView *)view;
- (void)removeFromSuperview;
- (void)setNeedsDisplay:(BOOL)needsDisplay;
- (void)drawRect:(NSRect)dirtyRect;
- (void)layout;
- (void)mb_syncUIKitGeometry;

@end

@interface NSViewController : NSResponder
@property (nonatomic, strong) NSView *view;
@property (nonatomic, copy, nullable) NSString *title;
@property (nonatomic, assign) NSSize preferredContentSize;
- (instancetype)initWithNibName:(nullable NSString *)nibNameOrNil bundle:(nullable NSBundle *)nibBundleOrNil;
- (void)loadView;
- (void)viewDidLoad;
- (void)viewWillAppear;
- (void)viewDidAppear;
@end

@interface NSStackView : NSView
@property (nonatomic, assign) NSUserInterfaceLayoutOrientation orientation;
@property (nonatomic, assign) CGFloat spacing;
@property (nonatomic, assign) UIEdgeInsets edgeInsets;
@property (nonatomic, readonly) NSArray<NSView *> *arrangedSubviews;
+ (instancetype)stackViewWithViews:(NSArray<NSView *> *)views;
- (void)addArrangedSubview:(NSView *)view;
- (void)removeArrangedSubview:(NSView *)view;
@end

@interface NSClipView : NSView
@property (nonatomic, strong, nullable) NSView *documentView;
@end

@interface NSScrollView : NSView
@property (nonatomic, strong, nullable) NSView *documentView;
@property (nonatomic, strong, readonly) NSClipView *contentView;
@property (nonatomic, assign) BOOL hasVerticalScroller;
@property (nonatomic, assign) BOOL hasHorizontalScroller;
@property (nonatomic, assign) BOOL drawsBackground;
@property (nonatomic, strong, nullable) NSColor *backgroundColor;
@end

@interface NSSplitView : NSView
@property (nonatomic, assign, getter=isVertical) BOOL vertical;
- (void)adjustSubviews;
@end

@interface NSBox : NSView
@property (nonatomic, copy) NSString *title;
@property (nonatomic, strong) NSView *contentView;
@end

NS_ASSUME_NONNULL_END
