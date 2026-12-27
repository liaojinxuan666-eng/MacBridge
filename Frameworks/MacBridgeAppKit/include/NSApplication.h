#import <Foundation/Foundation.h>
#import "NSResponder.h"
#import "NSWindow.h"
#import "NSMenu.h"

NS_ASSUME_NONNULL_BEGIN

@class NSApplication;

@protocol NSApplicationDelegate <NSObject>
@optional
- (void)applicationWillFinishLaunching:(NSNotification *)notification;
- (void)applicationDidFinishLaunching:(NSNotification *)notification;
- (void)applicationWillTerminate:(NSNotification *)notification;
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender;
- (NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender;
@end

@interface NSApplication : NSResponder

@property (class, strong, readonly) NSApplication *sharedApplication;
@property (nonatomic, weak, nullable) id<NSApplicationDelegate> delegate;
@property (nonatomic, strong, nullable) NSMenu *mainMenu;
@property (nonatomic, readonly) NSArray<NSWindow *> *windows;
@property (nonatomic, weak, readonly, nullable) NSWindow *keyWindow;
@property (nonatomic, weak, readonly, nullable) NSWindow *mainWindow;
@property (nonatomic, assign, readonly, getter=isRunning) BOOL running;

- (BOOL)setActivationPolicy:(NSApplicationActivationPolicy)activationPolicy;
- (void)activateIgnoringOtherApps:(BOOL)flag;
- (void)run;
- (void)terminate:(nullable id)sender;
- (BOOL)sendAction:(SEL)action to:(nullable id)target from:(nullable id)sender;
- (NSModalResponse)runModalForWindow:(NSWindow *)window;
- (void)stopModal;
- (void)stopModalWithCode:(NSModalResponse)returnCode;

/* Internal MacBridge lifecycle hooks */
- (void)mb_registerWindow:(NSWindow *)window;
- (void)mb_unregisterWindow:(NSWindow *)window;
- (void)mb_setKeyWindow:(nullable NSWindow *)window;
- (void)mb_resetForNextGuest;

@end

FOUNDATION_EXPORT NSApplication * _Nullable NSApp;
FOUNDATION_EXPORT int NSApplicationMain(int argc, const char * _Nonnull const * _Nonnull argv);

NS_ASSUME_NONNULL_END
