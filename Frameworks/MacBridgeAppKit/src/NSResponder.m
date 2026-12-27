#import "NSResponder.h"

NSPasteboardType const NSPasteboardTypeString = @"public.utf8-plain-text";
NSPasteboardType const NSPasteboardTypeURL    = @"public.file-url";

NSNotificationName const NSApplicationDidFinishLaunchingNotification = @"NSApplicationDidFinishLaunchingNotification";
NSNotificationName const NSApplicationWillTerminateNotification      = @"NSApplicationWillTerminateNotification";
NSNotificationName const NSWindowWillCloseNotification               = @"NSWindowWillCloseNotification";
NSNotificationName const NSWindowDidBecomeKeyNotification            = @"NSWindowDidBecomeKeyNotification";
NSNotificationName const NSWindowDidResizeNotification               = @"NSWindowDidResizeNotification";

@implementation NSResponder

- (BOOL)acceptsFirstResponder {
    return NO;
}

- (BOOL)becomeFirstResponder {
    return YES;
}

- (BOOL)resignFirstResponder {
    return YES;
}

- (BOOL)tryToPerform:(SEL)action with:(nullable id)object {
    if (action && [self respondsToSelector:action]) {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Warc-performSelector-leaks"
        [self performSelector:action withObject:object];
#pragma clang diagnostic pop
        return YES;
    }
    if (self.nextResponder) {
        return [self.nextResponder tryToPerform:action with:object];
    }
    return NO;
}

- (void)mouseDown:(NSEvent *)event {
    [self.nextResponder mouseDown:event];
}

- (void)mouseUp:(NSEvent *)event {
    [self.nextResponder mouseUp:event];
}

- (void)keyDown:(NSEvent *)event {
    [self.nextResponder keyDown:event];
}

- (void)insertText:(id)insertString {
    [self.nextResponder insertText:insertString];
}

@end
