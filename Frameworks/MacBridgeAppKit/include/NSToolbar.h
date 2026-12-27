#import <Foundation/Foundation.h>
#import "NSView.h"
#import "NSAppearance.h"

NS_ASSUME_NONNULL_BEGIN

typedef NSString *NSToolbarIdentifier;
typedef NSString *NSToolbarItemIdentifier;

FOUNDATION_EXPORT NSToolbarItemIdentifier const NSToolbarSpaceItemIdentifier;
FOUNDATION_EXPORT NSToolbarItemIdentifier const NSToolbarFlexibleSpaceItemIdentifier;

typedef NS_ENUM(NSUInteger, NSToolbarDisplayMode) {
    NSToolbarDisplayModeDefault = 0,
    NSToolbarDisplayModeIconAndLabel = 1,
    NSToolbarDisplayModeIconOnly = 2,
    NSToolbarDisplayModeLabelOnly = 3
};

@class NSToolbar;

@interface NSToolbarItem : NSObject
@property (nonatomic, copy, readonly) NSToolbarItemIdentifier itemIdentifier;
@property (nonatomic, copy) NSString *label;
@property (nonatomic, copy) NSString *paletteLabel;
@property (nonatomic, copy, nullable) NSString *toolTip;
@property (nonatomic, strong, nullable) NSImage *image;
@property (nonatomic, strong, nullable) NSView *view;
@property (nonatomic, weak, nullable) id target;
@property (nonatomic, nullable) SEL action;
@property (nonatomic, assign, getter=isEnabled) BOOL enabled;
@property (nonatomic, assign) NSInteger tag;
- (instancetype)initWithItemIdentifier:(NSToolbarItemIdentifier)itemIdentifier;
@end

@protocol NSToolbarDelegate <NSObject>
@optional
- (nullable NSToolbarItem *)toolbar:(NSToolbar *)toolbar itemForItemIdentifier:(NSToolbarItemIdentifier)itemIdentifier willBeInsertedIntoToolbar:(BOOL)flag;
- (NSArray<NSToolbarItemIdentifier> *)toolbarDefaultItemIdentifiers:(NSToolbar *)toolbar;
- (NSArray<NSToolbarItemIdentifier> *)toolbarAllowedItemIdentifiers:(NSToolbar *)toolbar;
@end

@interface NSToolbar : NSObject
@property (nonatomic, copy, readonly) NSToolbarIdentifier identifier;
@property (nonatomic, weak, nullable) id<NSToolbarDelegate> delegate;
@property (nonatomic, readonly) NSArray<NSToolbarItem *> *items;
@property (nonatomic, assign) NSToolbarDisplayMode displayMode;
@property (nonatomic, assign) BOOL allowsUserCustomization;
@property (nonatomic, assign, getter=isVisible) BOOL visible;

- (instancetype)initWithIdentifier:(NSToolbarIdentifier)identifier;
- (void)insertItemWithItemIdentifier:(NSToolbarItemIdentifier)itemIdentifier atIndex:(NSInteger)index;
- (void)removeItemAtIndex:(NSInteger)index;
- (void)validateVisibleItems;

/// Renders the toolbar strip as a UIKit view attached under NSWindow's titlebar.
- (UIView *)mb_buildToolbarStripViewWithWidth:(CGFloat)width;

@end

NS_ASSUME_NONNULL_END
