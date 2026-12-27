#import <Foundation/Foundation.h>
#import "MBAppKitTypes.h"

NS_ASSUME_NONNULL_BEGIN

@class NSMenu;

@interface NSMenuItem : NSObject

@property (nonatomic, copy) NSString *title;
@property (nonatomic, nullable) SEL action;
@property (nonatomic, weak, nullable) id target;
@property (nonatomic, copy) NSString *keyEquivalent;
@property (nonatomic, assign) NSEventModifierFlags keyEquivalentModifierMask;
@property (nonatomic, assign, getter=isEnabled) BOOL enabled;
@property (nonatomic, assign, getter=isHidden) BOOL hidden;
@property (nonatomic, assign) NSControlStateValue state;
@property (nonatomic, assign) NSInteger tag;
@property (nonatomic, strong, nullable) id representedObject;
@property (nonatomic, strong, nullable) NSMenu *submenu;
@property (nonatomic, readonly, getter=isSeparatorItem) BOOL separatorItem;

+ (NSMenuItem *)separatorItem;
- (instancetype)initWithTitle:(NSString *)string action:(nullable SEL)selector keyEquivalent:(NSString *)charCode;

@end

@interface NSMenu : NSObject

@property (nonatomic, copy) NSString *title;
@property (nonatomic, readonly) NSArray<NSMenuItem *> *itemArray;
@property (nonatomic, readonly) NSInteger numberOfItems;

- (instancetype)initWithTitle:(NSString *)title;
- (void)addItem:(NSMenuItem *)newItem;
- (NSMenuItem *)addItemWithTitle:(NSString *)string action:(nullable SEL)selector keyEquivalent:(NSString *)charCode;
- (void)insertItem:(NSMenuItem *)newItem atIndex:(NSInteger)index;
- (void)removeItem:(NSMenuItem *)item;
- (void)removeAllItems;
- (nullable NSMenuItem *)itemAtIndex:(NSInteger)index;
- (nullable NSMenuItem *)itemWithTitle:(NSString *)title;

/// Builds a native UIKit UIMenu representing this NSMenu for the MacBridge top Menu Bar / NSPopUpButton.
- (UIMenu *)mb_buildUIMenu;

@end

NS_ASSUME_NONNULL_END
