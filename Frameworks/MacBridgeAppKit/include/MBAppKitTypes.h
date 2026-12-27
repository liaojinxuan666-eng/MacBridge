#ifndef MB_APPKIT_TYPES_H
#define MB_APPKIT_TYPES_H

#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <UIKit/UIKit.h>

/* 64-bit ARM64 ABI-identical geometry aliases */
typedef CGPoint NSPoint;
typedef CGSize  NSSize;
typedef CGRect  NSRect;

static inline NSPoint NSMakePoint(CGFloat x, CGFloat y) { return CGPointMake(x, y); }
static inline NSSize  NSMakeSize(CGFloat w, CGFloat h)  { return CGSizeMake(w, h); }
static inline NSRect  NSMakeRect(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return CGRectMake(x, y, w, h); }
#define NSZeroPoint CGPointZero
#define NSZeroSize  CGSizeZero
#define NSZeroRect  CGRectZero

typedef NS_OPTIONS(NSUInteger, NSWindowStyleMask) {
    NSWindowStyleMaskBorderless             = 0,
    NSWindowStyleMaskTitled                 = 1 << 0,
    NSWindowStyleMaskClosable               = 1 << 1,
    NSWindowStyleMaskMiniaturizable         = 1 << 2,
    NSWindowStyleMaskResizable              = 1 << 3,
    NSWindowStyleMaskFullSizeContentView    = 1 << 15
};

typedef NS_ENUM(NSUInteger, NSBackingStoreType) {
    NSBackingStoreRetained     = 0,
    NSBackingStoreNonretained  = 1,
    NSBackingStoreBuffered     = 2
};

typedef NS_OPTIONS(NSUInteger, NSAutoresizingMaskOptions) {
    NSViewNotSizable    NS_SWIFT_NAME(notSizable)    = 0,
    NSViewMinXMargin    NS_SWIFT_NAME(minXMargin)    = 1 << 0,
    NSViewWidthSizable  NS_SWIFT_NAME(widthSizable)  = 1 << 1,
    NSViewMaxXMargin    NS_SWIFT_NAME(maxXMargin)    = 1 << 2,
    NSViewMinYMargin    NS_SWIFT_NAME(minYMargin)    = 1 << 3,
    NSViewHeightSizable NS_SWIFT_NAME(heightSizable) = 1 << 4,
    NSViewMaxYMargin    NS_SWIFT_NAME(maxYMargin)    = 1 << 5
};

typedef NS_ENUM(NSInteger, NSControlStateValue) {
    NSControlStateValueMixed = -1,
    NSControlStateValueOff   = 0,
    NSControlStateValueOn    = 1
};

typedef NS_ENUM(NSUInteger, NSBezelStyle) {
    NSBezelStyleRounded           = 1,
    NSBezelStyleRegularSquare     = 2,
    NSBezelStyleShadowlessSquare  = 6,
    NSBezelStyleCircular          = 7,
    NSBezelStyleTexturedRounded   = 11,
    NSBezelStyleInline            = 15
};

typedef NS_ENUM(NSUInteger, NSButtonType) {
    NSButtonTypeMomentaryLight  = 0,
    NSButtonTypePushOnPushOff   = 1,
    NSButtonTypeToggle          = 2,
    NSButtonTypeSwitch          = 3,
    NSButtonTypeRadio           = 4,
    NSButtonTypeMomentaryChange = 5,
    NSButtonTypeOnOff           = 6,
    NSButtonTypeMomentaryPushIn = 7
};

typedef NS_ENUM(NSInteger, NSUserInterfaceLayoutOrientation) {
    NSUserInterfaceLayoutOrientationHorizontal = 0,
    NSUserInterfaceLayoutOrientationVertical   = 1
};

typedef NS_ENUM(NSUInteger, NSAlertStyle) {
    NSAlertStyleWarning       = 0,
    NSAlertStyleInformational = 1,
    NSAlertStyleCritical      = 2
};

typedef NSInteger NSModalResponse;
static const NSModalResponse NSModalResponseCancel      = 0;
static const NSModalResponse NSModalResponseOK          = 1;
static const NSModalResponse NSAlertFirstButtonReturn   = 1000;
static const NSModalResponse NSAlertSecondButtonReturn  = 1001;
static const NSModalResponse NSAlertThirdButtonReturn   = 1002;

typedef NS_OPTIONS(NSUInteger, NSEventModifierFlags) {
    NSEventModifierFlagCapsLock   = 1 << 16,
    NSEventModifierFlagShift      = 1 << 17,
    NSEventModifierFlagControl    = 1 << 18,
    NSEventModifierFlagOption     = 1 << 19,
    NSEventModifierFlagCommand    = 1 << 20
};

typedef NS_ENUM(NSUInteger, NSApplicationActivationPolicy) {
    NSApplicationActivationPolicyRegular    = 0,
    NSApplicationActivationPolicyAccessory  = 1,
    NSApplicationActivationPolicyProhibited = 2
};

typedef NS_ENUM(NSUInteger, NSApplicationTerminateReply) {
    NSTerminateCancel = 0,
    NSTerminateNow    = 1,
    NSTerminateLater  = 2
};

typedef NSString *NSPasteboardType NS_EXTENSIBLE_STRING_ENUM;
FOUNDATION_EXPORT NSPasteboardType const NSPasteboardTypeString;
FOUNDATION_EXPORT NSPasteboardType const NSPasteboardTypeURL;

typedef NSNotificationName NSWindowNotificationName;
FOUNDATION_EXPORT NSNotificationName const NSApplicationDidFinishLaunchingNotification;
FOUNDATION_EXPORT NSNotificationName const NSApplicationWillTerminateNotification;
FOUNDATION_EXPORT NSNotificationName const NSWindowWillCloseNotification;
FOUNDATION_EXPORT NSNotificationName const NSWindowDidBecomeKeyNotification;
FOUNDATION_EXPORT NSNotificationName const NSWindowDidResizeNotification;

#endif /* MB_APPKIT_TYPES_H */
