#import <Foundation/Foundation.h>
#import "NSResponder.h"
#import "NSView.h"
#import "NSAppearance.h"

NS_ASSUME_NONNULL_BEGIN

@class NSWindow;
@class NSToolbar;

@protocol NSWindowDelegate <NSObject>
@optional
- (BOOL)windowShouldClose:(NSWindow *)sender;
- (void)windowWillClose:(NSNotification *)notification;
- (void)windowDidBecomeKey:(NSNotification *)notification;
- (void)windowDidResize:(NSNotification *)notification;
@end

@interface NSWindow : NSResponder

@property (nonatomic, copy) NSString *title;
@property (nonatomic, strong) NSView *contentView;
@property (nonatomic, strong, nullable) NSViewController *contentViewController;
@property (nonatomic, strong, nullable) NSToolbar *toolbar;
@property (nonatomic, assign) NSWindowStyleMask styleMask;
@property (nonatomic, assign, readonly) NSRect frame;
@property (nonatomic, strong, nullable) NSColor *backgroundColor;
@property (nonatomic, weak, nullable) id<NSWindowDelegate> delegate;
@property (nonatomic, assign, getter=isReleasedWhenClosed) BOOL releasedWhenClosed;
@property (nonatomic, assign, readonly, getter=isVisible) BOOL visible;
@property (nonatomic, assign, readonly, getter=isKeyWindow) BOOL keyWindow;
@property (nonatomic, assign, readonly, getter=isMiniaturized) BOOL miniaturized;
@property (nonatomic, copy, nullable) NSURL *representedURL;

- (instancetype)initWithContentRect:(NSRect)contentRect
                          styleMask:(NSWindowStyleMask)style
                            backing:(NSBackingStoreType)backingStoreType
                              defer:(BOOL)flag;

- (void)setFrame:(NSRect)frameRect display:(BOOL)flag;
- (void)setContentSize:(NSSize)size;
- (void)center;
- (void)makeKeyAndOrderFront:(nullable id)sender;
- (void)orderFront:(nullable id)sender;
- (void)orderOut:(nullable id)sender;
- (void)close;
- (void)performClose:(nullable id)sender;
- (void)miniaturize:(nullable id)sender;
- (void)deminiaturize:(nullable id)sender;
- (void)zoom:(nullable id)sender;

/// Internal bridge to the UIKit floating window container managed by MBWindowManager.
@property (nonatomic, strong, readonly) UIView *mb_chromeContainerView;
- (void)mb_updateFrameFromChrome:(CGRect)chromeFrame;

@end

@interface NSPanel : NSWindow
@property (nonatomic, assign) BOOL floatingPanel;
@end

@interface NSWindowController : NSResponder
@property (nonatomic, strong, nullable) NSWindow *window;
@property (nonatomic, strong, nullable) NSViewController *contentViewController;
- (instancetype)initWithWindow:(nullable NSWindow *)window;
- (void)showWindow:(nullable id)sender;
- (void)close;
@end

NS_ASSUME_NONNULL_END
