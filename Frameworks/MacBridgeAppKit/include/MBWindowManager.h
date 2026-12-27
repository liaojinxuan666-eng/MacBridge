#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#import "NSWindow.h"
#import "NSMenu.h"

NS_ASSUME_NONNULL_BEGIN

@protocol MBWindowManagerObserver <NSObject>
@optional
- (void)windowManagerDidUpdateWindows:(NSArray<NSWindow *> *)windows activeWindow:(nullable NSWindow *)activeWindow;
- (void)windowManagerDidUpdateMainMenu:(nullable NSMenu *)mainMenu;
@end

/// UIKit-backed macOS Window Server hosting floating, draggable, resizable NSWindows on iOS/iPadOS.
@interface MBWindowManager : NSObject

+ (instancetype)sharedManager;

@property (nonatomic, weak, nullable) UIView *desktopCanvasView;
@property (nonatomic, weak, nullable) UIViewController *presentingViewController;
@property (nonatomic, weak, nullable) id<MBWindowManagerObserver> observer;
@property (nonatomic, readonly) NSArray<NSWindow *> *managedWindows;
@property (nonatomic, weak, readonly, nullable) NSWindow *activeWindow;

- (void)attachWindow:(NSWindow *)window;
- (void)detachWindow:(NSWindow *)window;
- (void)bringWindowToFront:(NSWindow *)window;
- (void)notifyMenuChanged:(nullable NSMenu *)menu;
- (void)closeAllWindows;

@end

NS_ASSUME_NONNULL_END
